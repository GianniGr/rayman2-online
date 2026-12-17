"""Verify the first Learn_10 cage's native visibility, hit and reward predicates.

Run python -B -m qa.first_cage on a configured PC source tree for the data
checks, or append a Learn_10 traversal directory to check host evidence.
Neither mode launches the game or certifies guest display or persistence.
"""
import argparse
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require


def cage_readers(data):
    # Resolve typed native pointers against the local image's block table.
    blocks, cursor = [], 4
    while cursor + 23 <= len(data):
        base, _, _, _, length = struct.unpack_from("<5I", data, cursor + 3)
        if base == 0xffffffff:
            cursor += 7
            continue
        cursor += 23
        if length:
            blocks.append((base, cursor, length))
        cursor += length

    def word(offset):
        return struct.unpack_from("<I", data, offset)[0]

    def pointer(offset):
        address = word(offset)
        for base, start, length in blocks:
            if base <= address < base + length:
                return start + address - base
        raise ValueError(f"Unresolved cage pointer at {offset:#x}")

    return word, pointer


def verify_cage_rules(data, word, pointer, table, *, world_ref=0x1b5ad8):
    def script(rule, index=1):
        return pointer(pointer(table + (rule - 1) * 12) + (index - 1) * 4)

    def transition(rule, index, node, target):
        offset = script(rule, index) + node * 8
        matches(data, offset - 8, (4, 69), (28, word(offset)))
        require(pointer(offset) == table + (target - 1) * 12, "Unexpected cage transition")

    # Existing ownership at initialization bypasses the grant.
    world = (23, world_ref)
    matches(data, script(1) + 15 * 8, (3, 248), (2, 12), world, (11, 42), (11, 0))
    transition(1, 1, 191, 4)
    transition(1, 1, 224, 2)
    # Rule 6 can clear a collider without applying damage when waking.
    matches(data, script(6), (0, 1), (1, 75), (12, 12), (0, 8), (0, 0),
            (1, 66), (0, 8), (4, 66))
    transition(6, 1, 9, 2)
    matches(data, script(2, 2), (0, 1), (1, 75), (12, 29), (0, 8),
            (0, 0), (1, 75), (12, 12))
    transition(2, 2, 9, 6)
    # HitByCollider and damage computed from the actual collider value.
    matches(data, script(2, 3), (0, 0), (1, 66), (0, 8), (0, 0), (1, 7),
            (3, 45), (0, 11), (3, 19), (3, 207), (12, 0), (13, 0))
    transition(2, 3, 29, 5)
    transition(2, 3, 128, 3)
    transition(2, 3, 131, 3)
    transition(5, 1, 101, 3)
    transition(3, 3, 1, 7)
    # SetBooleanInArray(World[42], DSG 0, true), ++World[46], ++World[5].
    matches(data, script(7), (4, 351), (2, 12), world, (11, 42), (11, 0), (12, 1),
            (2, 9), (2, 12), world, (11, 46), (2, 9), (2, 12), world, (11, 5))
    transition(7, 2, 8, 8)
    transition(8, 2, 1, 4)
    return world


def verify_script():
    location = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    name = "Learn_10/Learn_10.sna"
    data = read_level(Path(location["gog"]).parent / "Data/World/Levels", name, {
        name: "be385731b944918920719a1cf2df43db1e62904419e321408cedd057a7ea6b16"})
    word, pointer = cage_readers(data)
    standard = 0x129f1
    require(struct.unpack_from("<3I", data, standard) == (27, 36, 77)
            and data.startswith(b"JCP_ARG_CageLums_I2\0", standard + 80)
            and data[standard + 51] == 35, "First cage identity or wake distance changed")
    obj = pointer(pointer(standard + 12) + 4)
    mind = pointer(pointer(obj + 12))
    storage = pointer(mind + 12)
    fields = pointer(pointer(pointer(storage)) + 4)
    require(struct.unpack_from("<3I", data, fields) == (0, 5, 0), "Expected Integer DSG 0")
    key = word(pointer(storage + 4))
    require(key == 840 == word(pointer(storage + 8)), "Cage World key changed")
    table = pointer(pointer(pointer(mind)))
    # The second cage has a different one-based key and the same behavior
    # table. The adjacent grille has separate scripts and is not included.
    second = 0xfb1d
    require(data.startswith(b"JCP_ARG_CageLums_I1\0", second + 80)
            and struct.unpack_from("<3I", data, second) == (27, 36, 63)
            and all(word(st + 20) == 2 for st in (standard, second)),
            "Cage identity or OI_WhenPlayerIsDead policy changed")
    other_mind = pointer(pointer(pointer(pointer(second + 12) + 4) + 12))
    other_storage = pointer(other_mind + 12)
    require(pointer(pointer(pointer(other_mind))) == table and
            pointer(pointer(pointer(other_storage)) + 4) == fields and
            word(pointer(other_storage + 4)) == 841 == word(pointer(other_storage + 8)),
            "Second cage script or key changed")

    world = verify_cage_rules(data, word, pointer, table)
    # The reward and moving grille are distinct from the cage itself.
    # Do not infer either from a rescue bit or the cage's animation.
    def actor_data(st, identity):
        require(struct.unpack_from("<3I", data, st) == identity, "Unexpected linked actor")
        mind = pointer(pointer(pointer(pointer(st + 12) + 4) + 12))
        return pointer(pointer(pointer(mind))), pointer(mind + 12)

    lum_rules, lum = actor_data(0x13061, (9, 13, 80))
    # This Lum enables unseen freezing (one-based bit 13), then turns it
    # off when rule 3 hands off to the native collection behavior.
    matches(data,pointer(pointer(lum_rules))+14*8,(4,174),(12,13),(12,1))
    r3=pointer(pointer(lum_rules+24))
    matches(data,r3+57*8,(4,174),(12,13),(12,0),(4,341),(12,5),(4,69))
    require(pointer(r3+63*8)==lum_rules+12,"Unexpected Lum collection behavior")
    require(data.startswith(b"JCP_Alw_Lums_Model_I1\0", 0x13061+80) and
            all(word(pointer(lum + off) + 8) == 1399 for off in (4,8)),
            "Expected fixed Lum 81 key 1399")
    generator, _ = actor_data(0x12e4d, (3, 41, 79))
    # On a return visit the generator checks the saved Lum before choosing
    # its guide path. The default 4→6→3 path is too late for this branch.
    g1 = pointer(pointer(generator))
    matches(data, g1, (0,0), (3,248), (2,12), world, (11,42), (12,1399))
    matches(data, g1+11*8, (4,174), (12,28), (12,1), (4,88), (12,1), (4,69))
    require(pointer(g1+17*8)==generator+4*12,"Missing completed Lum branch")
    g2 = pointer(pointer(generator + 12))
    matches(data, g2, (0,0), (1,4), (3,248), (2,12), world, (11,42), (12,1399), (12,1))
    matches(data, g2 + 14*8, (4,174), (12,28), (12,1))
    grille, door = actor_data(0x12039, (27, 40, 76))
    require(word(pointer(door + 4)) == 1174 and
            pointer(pointer(door + 4) + 4) == pointer(0x12e4d + 12), "Unexpected grille link")
    saved=pointer(pointer(grille)+4)
    matches(data,saved,(0,0),(3,248),(2,12),world,(11,42),(11,0))
    matches(data,saved+20*8,(2,24),(11,1),(4,174),(12,28),(12,1))
    matches(data, pointer(pointer(grille + 12)), (0,3), (2,24), (11,1), (1,75), (12,28))
    matches(data, pointer(pointer(grille + 36)) + 11*8,
            (4,351), (2,12), world, (11,42), (11,0), (12,1))
    return {"actor": 78, "key": key, "cell": (key - 1) // 32,
            "mask": 1 << ((key - 1) % 32), "world_counter": 46,
            "lum": {"actor": 81, "key": 1399}, "grille": {"actor": 77, "key": 1174},
            "second": {"actor": 64, "key": 841, "cell": 26, "mask": 256}}


def verify_capture(folder, *, break_only=False, actor=78):
    """Require one visit and a matching owner, native break and team grant."""
    expected = {78: 840, 64: 841}[actor]
    mask = 1 << ((expected - 1) % 32)
    target = str(actor)
    traces = list(folder.glob("*.interaction.log"))
    require(len(traces) == 1, "Expected a single Learn_10 interaction log")
    trace = traces[0]
    impact = trace.with_name(trace.name[:-len(".interaction.log")] + ".impact.log")
    require(impact.is_file(), "Missing matching impact log")
    wire, rules, grants = {}, [], []
    for line in trace.read_text().splitlines():
        row = line.split()
        if not row:
            continue
        if row[0] == "LEVEL":
            require(len(row) == 4 and row[3] == "Learn_10", "Unexpected map")
            step, tick = map(int, row[1:3])
            require(step == len(wire) + 1 and tick not in wire and
                    (not wire or tick == next(reversed(wire)) + 1), "Mixed visits or missing tick")
            wire[tick] = step
        elif row[0] in ("CAGE_RULE", "CAGE_GRANT"):
            require(len(row) == (8 if row[0] == "CAGE_RULE" else 9)
                    and row[1] == "Learn_10" and row[3] in ("64", "78"), "Unexpected cage event")
            if row[3] != target:
                continue
            event = (int(row[2]), *map(int, row[4:]))
            (rules if row[0] == "CAGE_RULE" else grants).append(event)
    if not break_only:
        require(len(grants) == 1, "No unique native grant")
        award, key, before, after, old, new = grants[0]
        require(award in wire and key == expected and 0 <= before <= 0xffffffff and
                not (before & mask) and after == before | mask and
                0 <= old <= 255 and new == (old + 1) % 256, "Unconfirmed World reward")
    require(all(t in wire and sight in (0, 1) and 0 <= owner <= 4
                for t, _, _, owner, sight in rules) and
            all(a[0] <= b[0] and a[2] == b[1] for a, b in zip(rules, rules[1:])),
            "Discontinuous cage trace")
    # A whole chain can complete inside one MakeCharacterReact. A 5->4
    # alone is ambiguous: require the actual intermediate native edges.
    detailed = trace.with_name(trace.name[:-len(".interaction.log")] + ".trace")
    if detailed.is_file():
        rows = [line.split() for line in detailed.read_text().splitlines() if line.strip()]
        require([r for r in rows if r[0] == "VISIT"] == [["VISIT", "1", "Learn_10"]],
                "Mixed native visits")
        edges = [(int(r[1]), int(r[7]), int(r[8])) for r in rows if len(r) == 9
                 and r[0] == "EDGE" and r[2:7] == ["Learn_10", target, "27", "36", "0"]]
        expanded = []
        cursor = 0
        for t, a, b, owner, sight in rules:
            while a != b:
                require(cursor < len(edges) and edges[cursor][:2] == (t, a),
                        "Native edge disagrees with host reaction")
                nxt = edges[cursor][2]
                expanded.append((t, a, nxt, owner, sight))
                a = nxt
                cursor += 1
        require(cursor == len(edges), "Unmatched native cage edges")
        rules = expanded
    breaks = [(t, owner) for t, prior, current, owner, _ in rules
              if prior in (2, 5) and current == 3]
    require(len(breaks) == 1, "No unique native break")
    hit, owner = breaks[0]
    if break_only:
        entry = [t for t, a, b, _, _ in rules if (a, b) == (3, 7)]
        require(len(entry) == 1, "Missing rescue script entry")
        award = entry[0]
    rescue = [(t, a, b) for t, a, b, _, _ in rules if hit <= t <= award and a != b]
    require(1 <= owner <= 4 and len(rescue) >= 2 and rescue[1][1:] == (3, 7)
            and rescue[2:] in ([], [(award, 7, 8)], [(award, 7, 8), (award, 8, 4)]),
            "Missing shooter or grant outside the native rescue")
    pending, confirmed, previous = None, [], 0
    for line in impact.read_text().splitlines():
        row = line.split()
        if not row or row[0] != "IMPACT" or len(row) <= 6 or row[6] not in ("CWRITE", "CREAD"):
            continue
        require(len(row) == 10 and row[1] == "Learn_10" and row[3] in ("64", "78")
                and row[4:6] == ["27", "36"],
                "Unexpected impact target")
        if row[3] != target:
            continue
        tick = int(row[2])
        require(tick in wire and tick >= previous, "Mixed impact visits")
        previous = tick
        valid = row[7:] == ["10", str(owner), "1"]
        if row[6] == "CWRITE":
            pending = tick if valid else None
        else:
            if tick == hit and valid and pending is not None and tick - pending <= 4:
                confirmed.append(pending)
            pending = None
    require(len(confirmed) == 1, "Break lacks a unique current write and read")
    start = wire[confirmed[0]]
    shots, last = [], 0
    for line in (folder / "frames.jsonl").read_text().splitlines():
        step, level, scene, _, held, _ = json.loads(line)
        require(step == last + 1 and level == "learn_10" and len(held) == 4, "Mixed traversal frames")
        if not scene and 0 <= start - step <= 120 and held[owner - 1] & 32:
            shots.append(step)
        last = step
    require(shots and last >= wire[award], "Missing applied FIRE or truncated party frames")
    result = {"seat": owner, "fire": shots[-1], "impact": start, "break": wire[hit]}
    if not break_only:
        result.update(grant=wire[award], key=key, count=new)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--break-only", action="store_true", help="No claim about World rewards")
    parser.add_argument("--actor", choices=(78,64), type=int, default=78)
    args = parser.parse_args()
    result = verify_capture(args.folder, break_only=args.break_only, actor=args.actor) if args.folder else verify_script()
    print(json.dumps(result, sort_keys=True))
