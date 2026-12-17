"""Read-only PC C2 selectors. python -B -m campaign.razor_intermission_profiles

Behavior and rule numbers are one-based; node and DSG indices are zero-based.
Checks installed scripts and text, never a visit, damage credit or a receipt.
"""
import argparse
from pathlib import Path
import struct

from combat import check_rhop
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes


# StandardGame, UID, family, model, name, I/R counts, DSG count and size.
ACTORS = (
    (0x4081, 18, 15, 17, "SUN_Reactivator2000_Rhop", 0, 3, 2, 5),
    (0x48a9, 20, 16, 19, "SUN_Rhopars", 25, 4, 71, 359),
    (0x1747d, 49, 15, 38, "SUN_THX_BlaBla_C2", 3, 1, 15, 1026),
    (0x1787d, 51, 15, 39, "SUN_THX_C2", 9, 0, 120, 4147),
)


def fixed(data):
    word, ptr = cage_readers(data)
    m = mind(data, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    script = ptr(ptr(m))
    require(word(script + 4) == 46, "Wrong Rayman intelligence")

    def text(table, index):
        start = ptr(table + index * 4)
        return bytes(data[start:data.index(0, start)]).lower()

    movie = [text(0x7514c8, i) for i in range(69, 93)]
    require(movie[0].startswith(b"/e1501:/e1502:/e1503:") and
            sum(row.count(b"/e1501:") for row in movie) == 1 and
            [i for i, row in enumerate(movie) if b"/e104:" in row] == [22] and
            b"/e90:/e104: plan 22" in movie[22], "Unexpected C2 control sequence")
    require([i for i, row in enumerate(movie) if b"/e120:" in row] == [1, 4, 7, 11, 18, 19] and
            all(b"/e5:" not in text(0x74a8b8, i) for i in range(64, 75)) and
            b"/p3000:/e4:/e2:" in text(0x74a8b8, 74), "Unexpected C2 dialogue")
    # Fix Perso literals in a level have an eight-byte relocation bias.
    return word(ptr(0x2e4 + 12) + 4) + 8, word(script) + 23 * 12


def scripts(data, ray):
    word, ptr = cage_readers(data)
    wrappers, objects, tables, memory = {}, {}, {}, {}
    for std, uid, family, model, name, ni, nr, fields, size in ACTORS:
        m = mind(data, ptr, (std, uid, family, model, name))
        wrappers[uid] = word(std + 12)
        objects[uid] = word(ptr(std + 12) + 4)
        for offset, count in ((0, ni), (4, nr)):
            if not count:
                require(not word(ptr(m) + offset) and not word(m + 4 + offset), "Extra table")
                continue
            script = ptr(ptr(m) + offset)
            require(word(script + 4) == count and
                    word(script + 8) == word(ptr(m + 4 + offset) + 8),
                    f"Wrong behavior table #{uid}")
            tables[uid, bool(offset)] = ptr(script), count
        mem = ptr(m + 12)
        desc = ptr(ptr(mem))
        require(data[desc + 12] == fields and word(desc + 8) == size, f"Wrong DSG #{uid}")
        memory[uid] = mem, ptr(desc + 4)

    def field(uid, index, offset, kind, *values):
        mem, desc = memory[uid]
        require(struct.unpack_from("<II", data, desc + 16 * index) == (offset, kind),
                f"Wrong field #{uid}.{index}")
        for slot in ((8,) if uid == 18 else (4, 8)):
            at = ptr(mem + slot) + offset
            fmt = "B" if kind in (0, 2) else "I"
            require(struct.unpack_from("<" + fmt * len(values), data, at) == values,
                    f"Wrong value #{uid}.{index}")

    def rule(uid, behavior, index=1):
        table, count = tables[uid, behavior < 0]
        row = table + 12 * (abs(behavior) - 1)
        require(1 <= abs(behavior) <= count and 1 <= index <= data[row + 8], "Missing rule")
        return ptr(ptr(row) + 4 * (index - 1))

    def edge(at, uid, target):
        table, count = tables[uid, target < 0]
        nodes(data, at, (4, 70 if target < 0 else 69), (28, word(at + 8)))
        require(1 <= abs(target) <= count and ptr(at + 8) == table + (abs(target) - 1) * 12,
                f"Wrong #{uid} transition to {target}")

    # Distinguish the three fixed actors from the shared C1 and outro models.
    require(word(0x48a9 + 20) == 2, "Shell death policy changed")
    field(18, 0, 4, 0, 1)
    field(20, 34, 350, 2, 0)
    field(49, 0, 0, 23, 14, 40, *range(64, 75))
    field(49, 6, 688, 5, 0)
    field(49, 8, 1025, 2, 0)
    field(49, 9, 1024, 0, 0)
    field(51, 1, 88, 8, 0)
    field(51, 5, 104, 9, wrappers[49])
    field(51, 14, 4141, 2, 24)
    field(51, 15, 120, 23, 14, 40, *range(20069, 20093))
    field(51, 44, 2344, 9, wrappers[20])
    field(51, 83, 4128, 2, 0)
    field(51, 96, 2520, 5, 0)
    field(51, 110, 2608, 5, 0)

    # #20's five third-return arms: R3, blocking action, then I24.
    for sub in (0xedbdb, 0xeea7f, 0xf1917, 0xf34c3, 0xf3b43):
        edge(sub + 13 * 8, 20, -3)
        nodes(data, sub + 15 * 8, (5, 1), (24, 0x7e54b98))
        edge(sub + 17 * 8, 20, 24)
    # I20 also has a shortcut to I6. Only I24 clears #18.D0 then waits 100.
    nodes(data, rule(20, 20), (0, 1), (2, 12), (23, objects[18]), (11, 0))
    edge(rule(20, 20) + 7 * 8, 20, 6)
    at = rule(20, 24)
    nodes(data, at, (0, 0), (1, 6), (2, 12), (23, ray[0]), (11, 9), (12, 6), (0, 8),
          (0, 1), (1, 68), (23, ray[0]), (28, ray[1]), (0, 8),
          (2, 11), (2, 12), (23, objects[18]), (11, 0), (12, 0), (5, 0), (12, 100))
    edge(at + 19 * 8, 20, 6)
    nodes(data, rule(18, -1) + 13 * 8, (4, 85), (23, objects[51]), (4, 85), (23, objects[49]))
    edge(rule(18, -1, 2), 18, -2)
    nodes(data, rule(18, -2), (0, 1), (11, 0), (0, 8), (4, 84), (23, objects[51]),
          (4, 85), (0, 11))

    edge(rule(51, 1, 4) + 23 * 8, 51, 6)
    start = rule(51, 6)
    nodes(data, start + 52 * 8, (4, 84), (11, 5))
    edge(start + 157 * 8, 51, 4)
    edge(rule(49, 1) + 24 * 8, 49, 2)
    nodes(data, rule(49, 2), (2, 11), (11, 6), (3, 46), (0, 11))
    nodes(data, rule(49, 2) + 54 * 8, (0, 0), (1, 4), (11, 6), (12, 120), (0, 8))
    edge(rule(49, 2) + 62 * 8, 49, 3)
    nodes(data, rule(49, -1) + 43 * 8, (4, 69), (28, 0x7924dfc), (4, 85), (0, 11))

    play = rule(51, 4, 3)
    nodes(data, play + 23 * 8, (2, 11), (11, 96), (3, 158))
    nodes(data, play + 31 * 8, (2, 26), (11, 15), (11, 83), (11, 95))
    nodes(data, play + 393 * 8, (4, 6), (11, 5), (11, 96))
    nodes(data, play + 880 * 8, (0, 0), (1, 4), (11, 96), (12, 1501), (0, 8),
          (0, 0), (1, 49), (11, 44), (0, 8), (4, 85), (11, 44), (0, 9))
    require([data[play + i * 8 + 6] for i in range(880, 892)] ==
            [8, 9, 10, 10, 8, 9, 10, 11, 9, 10, 11, 8], "Wrong /e1501: guard")
    nodes(data, play + 157 * 8, (0, 0), (1, 4), (11, 96), (12, 104), (0, 8))
    nodes(data, play + 172 * 8, (2, 11), (11, 110), (12, 1), (4, 139), (11, 97))
    nodes(data, play + 181 * 8, (2, 24), (11, 5), (4, 174), (12, 30), (12, 1))
    nodes(data, play + 926 * 8, (0, 0), (1, 4), (11, 110), (12, 1), (0, 8))
    edge(play + 938 * 8, 51, 2)
    # Separate I8 skip path also uses DSG44. It is not the normal C2 proof.
    edge(rule(51, 4, 2) + 98 * 8, 51, 8)
    nodes(data, rule(51, 8, 2) + 861 * 8, (4, 85), (11, 44))
    edge(rule(51, 8, 2) + 913 * 8, 51, 2)
    nodes(data, rule(51, 2, 3), (0, 0), (1, 49), (11, 44), (0, 8), (4, 84), (11, 44))
    nodes(data, rule(51, 2, 6) + 20 * 8, (4, 139), (0, 11))
    nodes(data, rule(20, 6) + 33 * 8, (4, 0), (0, 11), (12, 18), (4, 6), (0, 11), (12, 24))
    nodes(data, rule(20, 6, 2) + 10 * 8, (4, 71), (28, 0x7909c38), (28, 0x79114c0))

    # Both lethal arms use F45 (SubAndGet), not first-arena P5. No direct
    # KillPerso in either table: I12 starts the outro instead.
    for behavior, node, amount in ((9, 125, 2), (-4, 97, 1)):
        at = rule(20, behavior) + node * 8
        nodes(data, at - 16, (0, 0), (1, 6), (3, 45), (0, 11), (12, amount),
              (13, 0x3f800000), (0, 8))
        nodes(data, at + 21 * 8, (4, 71), (28, 0x7909c68), (28, 0x79114cc))
    nodes(data, rule(20, 12) + 19 * 8, (4, 84), (23, 0x7e69308))
    for reflex in (False, True):
        table, count = tables[20, reflex]
        for b in range(1, count + 1):
            for r in range(1, data[table + (b - 1) * 12 + 8] + 1):
                at = rule(20, -b if reflex else b, r)
                while data[at + 6]:
                    require(at < 0xf5e83 and not (data[at + 7] == 4 and word(at) in (85, 139, 140)),
                            f"Unexpected shell removal at {at:#x}")
                    at += 8


def verify(base=None):
    base = levels() if base is None else base
    data = read_level(base, check_rhop.NAME, check_rhop.KNOWN)
    check_rhop.verify(data)
    check_rhop.ending(data, read_level(base, check_rhop.END, check_rhop.KNOWN))
    scripts(data, fixed(read_level(base, "Fix.sna")))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("levels", nargs="?", type=Path)
    verify(parser.parse_args().levels)
    print("PASS installed Rhop_10: #18 R2, #51 C2 /e1501: -> #20 off, #49 dialogue, "
          "#51 I2r3 -> #20 on, I24 -> I6 reset -> I8. Runtime continuity unproved.")
