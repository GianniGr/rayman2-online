"""Read-only inventory of retail PC yellow Lum sources (not earned progress).

Run python -B -m world.lum_inventory from the kit. Use --maps for submaps or
--json for every source, key, gate and image digest. No game or save is opened.
"""
import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import require
from qa.mask_profiles import levels, nodes
from qa.unlock_profiles import DOORS, negotiation


GATE_KEYS = set(range(1, 801)) | set(range(1201, 1401))
BASIC = "CHR_lums_basic"
ALW = "Alw_Lums_Model"
CAGE = "ARG_CageLums"
MANIFEST = "1247cd06f9f42ed0a684c1a90cfbb37eed3d2a65cf7541a6f54615985293c4c6"
# Credit policy snapshot: see buildlogs/r20-lums.md. Report drift separately
# so new headers don't silently inherit this audit's eligibility estimates.
POLICY = {
    "oso_credit.h": "38994c21d1a177fd",
    "oso_credit_ledger.h": "64b16f9e4154842b",
    "oso_pickup_policy.h": "3052790de4ecda31",
}
# The four exceptions to the d6 == 0 requirement (oso_learn_basic_radius2).
IDLE_OK = {(22, 1397), (23, 1396), (24, 1398), (47, 1400)}
LAYOUTS = {
    BASIC: (22, [(0, 5), (4, 7), (8, 9), (12, 5), (21, 0), (20, 2), (16, 5)]),
    ALW: (51, [(50, 2), (0, 7), (4, 9), (8, 5), (49, 0), (12, 11),
               (24, 11), (48, 2), (36, 7), (40, 7), (44, 7)]),
    CAGE: (33, [(0, 5), (32, 2), (4, 7), (8, 5), (12, 5), (16, 5),
                (20, 7), (24, 9), (28, 5)]),
}


def images(base):
    """Same cipher as qa.grapple_script.read_level. Reuse the common prefix."""
    paths = sorted(base.glob("*/*.sna"), key=lambda f: f.parent.name.casefold())
    require(paths, f"No level SNAs in {base}")
    stream = bytearray(4)
    state = None
    for path in [base / "Fix.sna", *paths]:
        raw = path.read_bytes()
        seed, = struct.unpack_from("<I", raw)
        if state is None:
            common = state = seed
        require(seed == common, f"Unexpected SNA seed: {path}")
        for _ in range(len(stream), len(raw)):
            stream.append((state >> 8) & 255)
            state ^= 0x075BD924
            state = (state * 16807 - (state // 127773) * 0x7fffffff) & 0xffffffff
        bits = int.from_bytes(raw, "little") ^ int.from_bytes(stream[:len(raw)], "little")
        level = "Fix" if path.parent == base else path.parent.name
        require(level.casefold() == path.stem.casefold(), f"Unexpected level name: {path}")
        yield level, bits.to_bytes(len(raw), "little"), hashlib.sha256(raw).hexdigest()


@dataclass(frozen=True)
class Actor:
    std: int
    uid: int
    family: int
    model: int
    name: str


def actors(data):
    """The personal type entry follows StandardGame. Model entries occur once."""
    w, p = cage_readers(data)
    labels = {}
    roster = []
    for match in re.finditer(rb"\xf8\x68\x60\x00", data):
        a = match.start() - 64
        if a < 0 or w(a + 52) != 6 or w(a + 72) != 1:
            continue
        require(p(a + 68) == a + 80, f"Invalid personal name pointer at {a:#x}")
        family, model, personal = struct.unpack_from("<3I", data, a)
        name = data[a+80:data.index(b"\0", a+80)].decode("latin1")
        roster.append(Actor(a, personal+1, family, model, name))
        end = a + 76 + 4*w(a + 76)
        if w(end + 12) == 0x6068e0:  # newly introduced family
            end += 24 + 4*w(end + 24)
        if w(end + 12) == 0x6068ec:
            require(p(end + 16) == end + 28, f"Invalid model pointer at {end:#x}")
            labels[model] = data[end+28:data.index(b"\0", end+28)].decode("latin1")
    require(sorted(a.uid for a in roster) == list(range(11, 11+len(roster)))
            and all(a.model in labels for a in roster), "Incomplete local type list")
    return roster, labels


class Script:
    def __init__(self, data, actor, template=None):
        self.data = data
        w, p = self.w, self.p = cage_readers(data)
        a = actor.std
        obj = p(p(a+12)+4) if template is None else template
        require(p(obj+4) == a, f"Invalid object link: {actor}")
        mind = p(p(obj+12))
        self.model = p(mind)
        self.table = p(p(self.model))
        schema = p(self.model+8)
        fields = p(schema+4)
        self.size = w(schema+8)
        self.fields = [struct.unpack_from("<3I", data, fields+16*i)
                       for i in range(data[schema+12])]
        if template is None:
            mem = p(mind+12)
            self.buf = p(mem+4)
            initial = p(mem+8)
            require(p(p(mem)) == schema and
                    data[self.buf:self.buf+self.size] == data[initial:initial+self.size],
                    f"DSG model/buffer mismatch: {actor}")

    def layout(self, model):
        size, fields = LAYOUTS[model]
        require(self.size == size and self.fields == [(o, t, 0) for o, t in fields],
                f"Unknown {model} layout")

    def rule(self, behavior, index=1):
        entry = self.table + 12*(behavior-1)
        require(index <= self.data[entry+8], f"Missing rule {behavior}:{index}")
        return self.p(self.p(entry)+4*(index-1))


def stage_range(data):
    """World[43] = count - CountBooleanInArray(World[42], first, first+count-1)."""
    found = []
    for match in re.finditer(rb"\x0b\0\0\0...\x02\x0c\0\0\0...\x02.......\x17"
                             rb"\x2b\0\0\0...\x0b\x01\0\0\0...\x02", data, re.S):
        a = match.start()
        world, count, first = (struct.unpack_from("<I", data, a+8*i)[0] for i in (2, 5, 10))
        require(world in (0x1b5ad0, 0x1b5ad8), "Unrecognized World operand")
        nodes(data, a, (2, 11), (2, 12), (23, world), (11, 43), (2, 1),
              (12, count), (3, 249), (2, 12), (23, world), (11, 42), (12, first),
              (2, 1), (2, 0), (12, first), (12, count), (12, 1))
        found.append((first, first+count-1))
    require(len(found) <= 1, "Ambiguous World count")
    return found[0] if found else None


def check_pickup(s, model):
    """Check I2's yellow grant, including the native exception for key 1014."""
    basic = model == BASIC
    take = s.rule(2)
    start, loop = (29, 5) if basic else (54, 7)
    nodes(s.data, take, (0, 0), (1, 6), (2, 24), (0, 12), (3, 10), (0, 11))
    nodes(s.data, take+8*(8 if basic else 33), (0, 0), (1, 4), (11, 0), (12, 1), (0, 8))
    world = s.w(take+8*(start+10))
    require(world in (0x1b5ad0, 0x1b5ad8), "Wrong grant target")
    ref = ((2, 12), (23, world))
    nodes(s.data, take+8*start, (0, 0), (11, 4), (0, 8), (2, 11), (11, loop), (12, 0),
          (4, 76), (12, 5), (4, 351), *ref, (11, 42), (2, 0), (11, 3), (11, loop),
          (12, 1), (2, 9), (11, loop), (4, 77), (2, 5), *ref, (11, 45), (12, 5),
          (2, 6), *ref, (11, 43), (12, 5), (0, 9), (4, 351), *ref, (11, 42),
          (11, 3), (12, 1))
    if basic:
        nodes(s.data, take+65*8, (0, 0), (1, 4), (11, 3), (12, 1014), (0, 8))
        nodes(s.data, take+97*8, (0, 9), (2, 9), *ref, (11, 45), (2, 10), *ref, (11, 43))
        nodes(s.data, take+233*8, (1, 48), (11, 6), (12, 7000))
        nodes(s.data, take+239*8, (2, 11), (11, 6), (2, 0), (3, 60), (3, 20),
              (12, 3000), (12, 5000))
    else:
        nodes(s.data, take+90*8, (2, 9), *ref, (11, 45), (2, 10), *ref, (11, 43))


def cage_child(s, roster, labels):
    """I1 starts d8 at d5. I3 spawns d4 keys as fives followed by singles."""
    nodes(s.data, s.rule(1)+3*8, (2, 11), (11, 8), (11, 5))
    r = s.rule(3)
    nodes(s.data, r+10*8, (4, 76), (2, 3), (11, 4), (12, 5))
    obj = s.p(r+24*8)
    actor, = (a for a in roster if a.std == s.p(obj+4))
    require(labels[actor.model] == ALW and actor.family == 9 and
            s.data[actor.std+41] & 0x10 and not s.w(actor.std+12), "Wrong cage child")
    child = Script(s.data, actor, obj)
    child.layout(ALW)
    check_pickup(child, ALW)
    setter = ((2, 11), (2, 12), (2, 25), (35, s.w(r+51*8)), (11, 7))
    require(s.p(r+51*8) == child.model, "Wrong generated Lum model")
    for i in (0, 76):
        nodes(s.data, r+(23+i)*8, (3, 66), (23, s.w(r+24*8)))
        nodes(s.data, r+(55+i)*8, *setter, (11, 0), (12, 1), *setter, (11, 3), (11, 8))
    nodes(s.data, r+69*8, *setter, (11, 4), (12, 1), (2, 5), (11, 8), (12, 5),
          (2, 6), (11, 4), (12, 5), (4, 77))
    nodes(s.data, r+88*8, (4, 76), (11, 4))
    nodes(s.data, r+145*8, (2, 9), (11, 8), (4, 77))
    return actor.model


def sources(level, data, roster, labels, excluded):
    """Each generated row identifies its fixed parent, never a fictional pool ID."""
    w, _ = cage_readers(data)
    checked = {}
    for a in roster:
        label = labels[a.model]
        if label not in LAYOUTS or not w(a.std+12):
            if a.family == 9:
                excluded[label + (" template" if not w(a.std+12) else "")] += 1
            continue
        s = Script(data, a)
        s.layout(label)
        b, reset = s.buf, w(a.std+20)
        require(not data[a.std+41] & 0x10 and a.uid <= 65536, "Not a fixed source")
        row = dict(level=level, uid=a.uid, name=a.name, std=hex(a.std), family=a.family,
                   model_id=a.model, source=label, reset=reset)
        if label == CAGE:
            count, key = w(b+12), w(b+16)
            if not count:
                excluded["empty cage"] += 1
                continue
            if s.model not in checked:
                checked[s.model] = cage_child(s, roster, labels)
            require(count in (1, 2, 3, 4, 5, 10), "Unknown cage count")
            weight = 5 if count >= 5 else 1
            for offset in range(0, count, weight):
                yield dict(row, model=ALW, child_model_id=checked[s.model], cage_key=w(b),
                           key=key+offset, weight=weight, policy="pool")
            continue
        require(a.family == 9 and reset != 1, "Wrong fixed Lum family/reset")
        basic = label == BASIC
        subtype = w(b) if basic else data[b+50]
        if subtype != 1:
            excluded[f"{label} d0={subtype}"] += 1
            continue
        if s.model not in checked:
            check_pickup(s, label)
            checked[s.model] = True
        key = w(b+12 if basic else b+8)
        bundle = data[b+(21 if basic else 49)]
        require(bundle in (0, 1) and not data[b+(20 if basic else 48)]
                and (not basic or not w(b+16)), "Unexpected grant or timer state")
        if basic and key == 1014 and not bundle:
            excluded[f"{level} #{a.uid} special 1014"] += 1
            continue
        policy = "candidate"
        if basic and bundle:
            policy = "basic5"
        elif basic and not (level == "Learn_10" and a.model == 19 and reset == 3
                            and (a.uid, key) in IDLE_OK):
            policy = "needs_d6_zero"
        yield dict(row, model=label, key=key, weight=5 if bundle else 1, policy=policy)


def hub_order(data, roster, labels):
    """Traverse Mapmonde's forward d10 links and list d11 spurs separately."""
    markers = {a.uid: a for a in roster if labels[a.model] == "YAM_Pastille"}
    w, _ = cage_readers(data)
    ids = {w(a.std+12): a.uid for a in markers.values()}
    ids[0] = 0
    uid, visited = 13, set()
    while uid:
        a = markers[uid]
        s = Script(data, a)
        first, last = struct.unpack_from("<II", data, s.buf+12)
        next_id, side = (ids[w(s.buf+4*i)] for i in (10, 11))
        require(uid not in visited, "Loop in hub markers")
        visited.add(uid)
        if first:
            yield uid, a.name.split("_", 2)[2], (first, last), False, w(s.buf+8)
        if side:
            branch = Script(data, markers[side])
            bounds = struct.unpack_from("<II", data, branch.buf+12)
            yield side, markers[side].name.split("_", 2)[2], bounds, True, None
        uid = next_id


def summary(rows):
    """Collapse overlapping W42 bits, never contacts, when estimating capacity."""
    keys = defaultdict(set)
    counts = Counter()
    for r in rows:
        code = "G" if r["policy"] == "pool" else "B" if r["model"] == BASIC else "A"
        counts[code+str(r["weight"])] += 1
        keys[r["policy"]].update(range(r["key"], r["key"]+r["weight"]))
    distinct = set().union(*keys.values())
    return dict({code: counts[code] for code in ("B1", "B5", "A1", "A5", "G1", "G5")},
                keys=len(distinct), candidate=len(keys["candidate"]),
                d6_zero=len(keys["needs_d6_zero"]), basic5=len(keys["basic5"]),
                pooled=len(keys["pool"]))


def inventory(base):
    hashes, maps, rows, excluded = {}, {}, [], Counter()
    for level, data, digest in images(base):
        hashes[level] = digest
        if level == "Fix":
            world = Script(data, Actor(0x13ae4, 3, 2, 2, "global"))
            require(data.startswith(b"Lums\0", 0x1b69c) and world.w(0x1b620) == 9 and
                    [world.fields[i] for i in (42, 43, 45)] ==
                    [(144, 21, 128), (756, 1, 0), (754, 2, 128)] and
                    struct.unpack_from("<II", data, world.buf+144) == (5, 45), "Wrong Fix data")
            continue
        roster, labels = actors(data)
        if level == "Mapmonde":
            order = list(hub_order(data, roster, labels))
        if level == "Nego_10":
            negotiation(data)
        bounds = stage_range(data)
        local = list(sources(level, data, roster, labels, excluded))
        for r in local:
            require(bounds and bounds[0] <= r["key"] <= r["key"]+r["weight"]-1 <= bounds[1],
                    f"Pickup outside stage range: {r}")
        maps[level] = dict(bounds=bounds, **summary(local))
        rows.extend(local)
    manifest = hashlib.sha256("".join(f"{k}:{v}\n" for k, v in hashes.items()).encode()).hexdigest()
    require(manifest == MANIFEST, f"Unrecognized or incomplete PC SNA set: {manifest}")
    owners = defaultdict(list)
    for r in rows:
        for key in range(r["key"], r["key"]+r["weight"]):
            owners[key].append(f'{r["level"]}#{r["uid"]}')
    gates, stages, main, previous = [], [], [], []
    for uid, name, bounds, side, exit_id in order:
        for door, need, bit, target, _ in DOORS:
            if exit_id == door:
                gates.append(dict(target=target, need=need, bit=bit, main=summary(main),
                                  with_spurs=summary(previous)))
        members = [level for level, m in maps.items() if m["bounds"] == bounds]
        group = [r for r in rows if r["level"] in members]
        stats = summary(group)
        require(stats["keys"] == bounds[1]-bounds[0]+1, f"Missing keys: {name}")
        stages.append(dict(marker=uid, name=name, spur=side, bounds=bounds, maps=members, **stats))
        previous.extend(group)
        if not side:
            main.extend(group)
    require(len(gates) == 4 and len(previous) == len(rows) and owners.keys() <= GATE_KEYS,
            "Incomplete hub coverage")
    changed = [name for name, prefix in POLICY.items()
               if not hashlib.sha256(Path(__file__).with_name(name).read_text(encoding="utf-8")
                                     .encode()).hexdigest().startswith(prefix)]
    return dict(manifest=manifest, policy="R20", changed_headers=changed,
                sha256=hashes, maps=maps, stages=stages, gates=gates,
                totals=summary(rows), excluded=dict(excluded), missing=sorted(GATE_KEYS-owners.keys()),
                shared={k: v for k, v in sorted(owners.items()) if len(v)>1}, sources=rows)


def report(result, by_map):
    print("Static R20 policy. B=basic A=fixed Alw G=cage-generated Alw; 1/5 columns count pickups.")
    if result["changed_headers"]:
        print("Policy snapshot predates changes to:", ", ".join(result["changed_headers"]))
    print("stage/map         B1  B5  A1  A5  G1  G5  keys  candidate d6=0 basic5 pooled")

    def line(label, row):
        print(f"{label:16} {row['B1']:3} {row['B5']:3} {row['A1']:3} {row['A5']:3} "
              f"{row['G1']:3} {row['G5']:3} {row['keys']:5} {row['candidate']:10} "
              f"{row['d6_zero']:4} {row['basic5']:6} {row['pooled']:6}")
    if by_map:
        for name, row in result["maps"].items():
            line(name, row)
    else:
        for row in result["stages"]:
            line(f"{row['marker']} {row['name']}" + ("*" if row["spur"] else ""), row)
    line("All (dedup keys)", result["totals"])
    print("Shared:", list(result["shared"]), "Unassigned:", result["missing"])
    print("Before gate: native keys / fixed ceiling if d6=0 / candidates independent of d6")
    for gate in result["gates"]:
        print(gate["need"], gate["target"], end="")
        for name in ("main", "with_spurs"):
            r = gate[name]
            print(f"  {name} {r['keys']}/{r['candidate']+r['d6_zero']}/{r['candidate']}", end="")
        print()
    print("* d11 spur; topology does not establish access or earned credit.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--levels", type=Path, help="Data/World/Levels (default: patched/local.json)")
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--maps", action="store_true")
    output.add_argument("--json", action="store_true")
    args = parser.parse_args()
    result = inventory(args.levels or levels())
    if args.json:
        print(json.dumps(result, indent=2))
    else:
        report(result, args.maps)
