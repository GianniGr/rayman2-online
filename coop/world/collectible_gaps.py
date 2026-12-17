"""R21 retail script checks. Run python -B -m world.collectible_gaps [--levels PATH].

Reads installed data only. IDs are one-based; node indices are zero-based.
The output describes sources and script effects, not earned credit.
"""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import require
from qa.mask_profiles import levels, nodes
from world.lum_inventory import ALW, BASIC, CAGE, Script, actors, images, inventory


WORLD = ((2, 12), (23, 0x1b5ad8), (11, 42))
HERO = (23, 0x1a22d8)
FILL = ((4, 0), HERO, (3, 46), HERO)
POWER = tuple(node for key in (962, 963)
              for node in ((4, 351), *WORLD, (12, key), (12, 1)))


def fixed(s, actor, row):
    """Verify the approach path separately from R20's I2 grant loop."""
    w, p, data = s.w, s.p, s.data
    mind = p(p(p(p(actor.std+12)+4)+12))
    fields = p(p(s.model+8)+4)
    require(p(p(mind+4)+8) == p(p(s.model)+8) == s.table and
            all(w(fields+16*i+12) == 4 for i in range(11)) and
            w(actor.std+16) == 5 and row["reset"] in (0, 3) and data[actor.std+41] == 10,
            f"Unexpected fixed Alw initialization: {actor}")
    nodes(data, s.rule(1)+40*8, (0, 0), (1, 4), (11, 0), (12, 1), (0, 8),
          (0, 0), (3, 248), *WORLD, (11, 3), (0, 8), (4, 139), (0, 11))
    nodes(data, s.rule(1, 2), (4, 88), (12, 1), (4, 69))
    approach = s.rule(3)
    nodes(data, approach+3*8, (2, 11), (11, 10), (2, 24), (0, 12), (3, 10), (0, 11))
    nodes(data, approach+42*8, (0, 0), (1, 6), (11, 10), (11, 1), (0, 8),
          (4, 174), (12, 31), (12, 1), (0, 0), (1, 75), (12, 31), (0, 8))
    nodes(data, approach+62*8, (4, 69))
    for operand, target in ((s.rule(1, 2)+3*8, 3), (approach+63*8, 2)):
        require(data[operand+7] == 28 and p(operand) == s.table+12*(target-1),
                f"Wrong transition: {actor}")
    nodes(data, s.rule(2)+6*8, (13, 0x40000000), (0, 8))
    nodes(data, s.rule(2)+142*8, (4, 139), (0, 11))
    radius, = struct.unpack_from("<f", data, s.buf)
    return f"#{actor.uid}:{row['key']}x{row['weight']}@{radius:g}"


def special(s, actor):
    s.layout(BASIC)
    require((actor.std, actor.family, actor.model, actor.name) ==
            (0x1a5b5, 9, 34, "ARG_Lum_1001") and
            struct.unpack_from("<II", s.data, actor.std+16) == (5, 3) and
            struct.unpack_from("<IfIiiBB", s.data, s.buf) == (1, 5, 0x21515a0, 1014, 0, 0, 0),
            "Wrong Morb_00 special Lum")
    nodes(s.data, s.rule(1)+29*8, (3, 248), *WORLD, (11, 3), (0, 8), (4, 139), (0, 11))
    take = s.rule(2)
    nodes(s.data, take+59*8, (4, 351), *WORLD, (11, 3), (12, 1),
          (0, 0), (1, 4), (11, 3), (12, 1014), (0, 8))
    nodes(s.data, take+74*8, *FILL)
    for i, index in ((78, 10), (83, 32), (92, 44)):
        nodes(s.data, take+i*8, (2, 11), (2, 12), (23, 0x1b6324), (11, index), (12, 1))
    nodes(s.data, take+97*8, (0, 9), (2, 9), *WORLD[:2], (11, 45),
          (2, 10), *WORLD[:2], (11, 43))
    nodes(s.data, take+210*8, (0, 1), (1, 4), (11, 0), (12, 4), (0, 8), (4, 139), (0, 11))
    print(f"Morb_00 #{actor.uid} I2 {take:#x}: key 1014 + HP, ordinary counters in else")


def totals(level, data):
    if level == "Fix":
        nodes(data, 0x6f25ed, (4, 351), (2, 12), (23, 0x1b5ad0), (11, 42), (12, 1014), (12, 1))
    elif level in ("Menu", "Mapmonde"):
        hub = level == "Mapmonde"
        ref = WORLD if hub else ((2, 12), (23, 0x1b5ad0), (11, 42))
        target = (11, 14 if hub else 85)
        for at in ([0x10241b] if hub else [0x67803, 0x6c9c3, 0x6e7bb, 0x7019b]):
            nodes(data, at-22*8, (2, 11), target, (3, 249), *ref, (12, 1), (12, 800),
                  (2, 5), target, (3, 249), *ref, (12, 1201), (12, 1400),
                  (2, 5), target, (3, 249), *ref, (12, 1014), (12, 1014))
            print(f"{level} count {at-22*8:#x}: gate intervals plus 1014")


def prize(level, data, actor, label):
    w, p = cage_readers(data)
    if label == "ARG_MegaShoot":
        # Some instances serialize only the initial DSG buffer.
        obj = p(p(actor.std+12)+4)
        s = Script(data, actor, obj)
        initial = p(p(p(p(obj+12))+12)+8)
        require(s.fields[1] == (4, 7, 0) and (w(actor.std+16), w(actor.std+20)) == (5, 3),
                f"Wrong MegaShoot d1 or reset: {actor}")
        radius, = struct.unpack_from("<f", data, initial+4)
        take = s.rule(2)
        nodes(data, take+51*8, (0, 3), (1, 6), (3, 3), (0, 12), (11, 1), (0, 8))
        nodes(data, take+73*8, *POWER)
        nodes(data, take+97*8, (4, 139), (0, 11))
        print(f"{level} #{actor.uid} MegaShoot d1={radius:g}, set pair {take+73*8:#x}")
    elif label == "GRP_TimerCourse":
        s = Script(data, actor)
        take = s.rule(7)
        require(s.fields[6] == (222, 0, 0) and data[s.buf+222] == int(level == "Ly_20"),
                "Unexpected race selector")
        nodes(data, take, (0, 0), (2, 24), (11, 1), (1, 75), (12, 29), (0, 8))
        nodes(data, take+10*8, (0, 0), (11, 6), (0, 8), *POWER)
        nodes(data, take+37*8, (0, 9), *FILL)
        print(f"{level} #{actor.uid} I7 {take:#x}: initial d6={data[s.buf+222]}")
    else:
        s = Script(data, actor)
        select, take = s.rule(1, 2), s.rule(4)
        for i, values in ((60, (225, 215, 230)), (95, (103, 41, 85)),
                          (130, (80, 90, 75)), (162, (165, 65, 205))):
            for j, value in enumerate(values):
                nodes(data, select+(i+3*j-2)*8, (1, 4), (11, 8), (12, value))
        for i, index in ((83, 12), (86, 13), (118, 11), (121, 12), (153, 12), (185, 13), (204, 11)):
            nodes(data, select+i*8, (2, 11), (11, index), (12, 1))
        nodes(data, take+72*8, (0, 0), (11, 11), (0, 8), (4, 4), HERO, (2, 0),
              (2, 3), (3, 46), HERO, (12, 2), (12, 1), (0, 0), (11, 12), (0, 8))
        nodes(data, take+120*8, *POWER, (0, 0), (11, 13), (0, 8), *FILL)
        nodes(data, s.rule(10), (4, 1), HERO, (3, 43), HERO)
        print(f"Bonux #{actor.uid} selector {select:#x}, I4 {take:#x}: add / pair / fill")


def verify(base):
    result = inventory(base)
    keys, fixed_rows = defaultdict(set), {}
    for row in result["sources"]:
        keys[row["source"]].update(range(row["key"], row["key"]+row["weight"]))
        if row["source"] == ALW:
            fixed_rows[row["level"], row["uid"]] = row
    require([len(keys[k]) for k in (BASIC, CAGE, ALW)] == [654, 236, 109] and
            result["totals"]["keys"] == 999 and result["missing"] == [1395] and
            set(result["shared"]) == set(range(411, 421)) and
            Counter(r["weight"] for r in fixed_rows.values()) == {1: 54, 5: 13} and
            {k for k, r in fixed_rows.items() if not r["reset"]} ==
            {("Helic_10", 109), ("Helic_20", 46), ("Helic_20", 47)},
            "Unexpected retail source partitions")
    prizes = Counter()
    for level, data, digest in images(base):
        require(result["sha256"][level] == digest, "SNA changed during audit")
        totals(level, data)
        if level == "Fix":
            continue
        roster, labels = actors(data)
        items = defaultdict(list)
        for a in roster:
            label = labels[a.model]
            row = fixed_rows.pop((level, a.uid), None)
            if row:
                s = Script(data, a)
                prefix = f"{level} 9/{a.model} reset {row['reset']} I2 {s.rule(2):#x}"
                items[prefix].append(fixed(s, a, row))
            elif level == "Morb_00" and a.uid == 106:
                special(Script(data, a), a)
                prizes["special"] += 1
            elif label in ("ARG_MegaShoot", "GRP_TimerCourse", "Levelbonux"):
                prize(level, data, a, label)
                prizes[label] += 1
        for prefix, pickups in items.items():
            print(prefix, " ".join(pickups))
    require(not fixed_rows and prizes == {"special": 1, "ARG_MegaShoot": 8,
                                         "GRP_TimerCourse": 2, "Levelbonux": 1}, "Incomplete audit")
    print("67 fixed Alw (#id:key x weight @ approach radius), 109 distinct keys; 999 gate keys.")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--levels", type=Path)
    verify(cli.parse_args().levels or levels())
