"""Verify the installed PC Rhop_10 charge and hand paths, read-only.

python -B -m combat.razor_charge_profiles [path/to/Data/World/Levels]
Actors, behaviors and rules are one-based; DSG fields and nodes zero-based.
"""
import argparse
from pathlib import Path
import struct

from campaign.razor_party_profiles import ACTORS
from combat import check_rhop
from qa.first_cage import cage_readers
from qa.grapple_script import matches, read_level, require
from qa.mask_profiles import levels, mind


def verify(base=None):
    base = levels() if base is None else base
    fix = read_level(base, "Fix.sna")
    word, ptr = cage_readers(fix)
    entry = ptr(0x6d23d1) + 24 * 11
    key = ptr(entry + 4) + 3 * 8
    require(word(0x6d23d1) + 24 * 11 + 8 == 0x199134 and word(entry) > 3 and
            word(key - 8) == 0xf006 and word(key) == 0x39, "Expected Space at entry 11")

    data = read_level(base, check_rhop.NAME, check_rhop.KNOWN)
    word, ptr = cage_readers(data)
    actors = {a[1]: a for a in ACTORS if a[1] in (20, 21, 22, 24, 25)}
    minds = {uid: mind(data, ptr, a) for uid, a in actors.items()}

    def rule(uid, behavior, index, count):
        table = ptr(ptr(minds[uid]) + (4 if behavior < 0 else 0))
        require(0 < abs(behavior) <= word(table + 4), "Behavior outside table")
        row = ptr(table) + 12 * (abs(behavior) - 1)
        require(data[row + 8] == count and index <= count, f"Rule table #{uid} {behavior}")
        return ptr(ptr(row) + 4 * (index - 1))

    def schema(uid, behaviors, variables, size, fields):
        m = minds[uid]
        mem = ptr(m + 12)
        desc = ptr(ptr(mem))
        require(word(ptr(ptr(m)) + 4) == behaviors and data[desc + 12] == variables and
                word(desc + 8) == size, f"Mind #{uid}")
        for i, offset, kind, target in fields:
            require(struct.unpack_from("<II", data, ptr(desc + 4) + i * 16) == (offset, kind),
                    f"DSG #{uid}.d{i}")
            if target:
                links = [word(ptr(mem + k) + offset) for k in (4, 8) if word(mem + k)]
                require(links and set(links) == {word(actors[target][0] + 12)},
                        f"Link #{uid}.d{i} -> #{target}")

    def end(start, length):
        require(all(data[start + 8*i + 6] for i in range(length)) and
                data[start + 8*length + 6:start + 8*length + 8] == b"\0\x08",
                f"Unexpected rule length at {start:#x}")

    schema(25, 4, 13, 57, [(0, 0, 9, 24), (1, 4, 7, None), (2, 8, 9, None)])
    energy = rule(25, 3, 1, 1)
    end(energy, 75)
    matches(data, energy + 5*8, (0, 0), (1, 0), (1, 0), (1, 45), (14, 0x199134),
            (1, 7), (11, 1), (13, 0), (1, 48), (11, 12), (12, 200), (0, 8),
            (2, 11), (11, 2), (3, 66), (23, 0x7e513d4), (9, 0),
            (0, 0), (1, 49), (11, 2), (0, 8))
    # F66 returns at n22; it is too early to require mode 6 there.
    model = ptr(energy + 20*8)
    std = ptr(model + 4)
    require(struct.unpack_from("<III", data, std) == (6, 12, 12) and
            data.startswith(b"ALW_SUN_basic_I1\0", std + 80), "Wrong Always model")
    minds[13] = ptr(ptr(model + 12))
    schema(13, 6, 18, 130, [(0, 0, 5, None), (1, 4, 9, None)])
    matches(data, energy + 36*8, (2, 11), (2, 12), (2, 25), (35, word(minds[13])),
            (11, 2), (11, 0), (12, 6))
    init = rule(13, 1, 1, 1)
    matches(data, init + 83*8, (1, 4), (11, 0), (12, 6), (0, 8), (4, 72), (24, 0x1b7874),
            (2, 11), (11, 2), (2, 20), (3, 163), (2, 11), (11, 1), (3, 112),
            (12, 32), (12, 20), (12, 2), (12, 1), (11, 2))
    matches(data, init + 186*8, (4, 69), (28, word(ptr(ptr(minds[13]))) + 3*12))
    # One mailbox: type 0, real[0]=3, vector[0], vector[1]. d1 is then
    # reused for a separate effect before the projectile is killed.
    impact = rule(13, 4, 1, 2)
    end(impact, 69)
    matches(data, impact + 15*8, (0, 0), (1, 49), (11, 1), (0, 8),
            (2, 24), (11, 1), (4, 232), (12, 100), (12, 0),
            (2, 24), (11, 1), (4, 234), (12, 100), (12, 0), (13, 0x40400000),
            (2, 24), (11, 1), (4, 233), (12, 100), (12, 0), (2, 18), (3, 151),
            (11, 2), (12, 4), (2, 24), (11, 1), (4, 233), (12, 100), (12, 1),
            (11, 10), (2, 11), (11, 1), (3, 66), (23, 0x7e50b38), (11, 10), (0, 9))
    matches(data, impact + 67*8, (4, 139), (0, 11))
    for uid in (21, 22):
        schema(uid, 2, 4, 13, [])
        # I1 also polls C66. Only I2r1's hit latches the hand.
        matches(data, rule(uid, 1, 1, 2) + 2*8, (4, 174), (12, 30), (12, 0),
                (4, 174), (12, 6), (12, 1), (4, 341), (12, 4), (0, 0), (1, 66))
        hand = rule(uid, 2, 1, 1)
        end(hand, 35)
        matches(data, hand, (0, 1), (1, 75), (12, 30), (0, 8), (0, 0), (1, 66),
                (0, 8), (4, 115), (30, 0x7751168), (4, 174), (12, 30), (12, 1),
                (4, 174), (12, 6), (12, 0))

    schema(20, 25, 71, 359, [(53, 264, 9, 22), (54, 268, 9, 21), (60, 284, 9, 24)])
    require(word(ptr(ptr(minds[20]) + 4) + 4) == 4, "Boss reflex table")
    # I8 -> I21 -> I22 -> I8 keeps R1. P71 changes I then R; R1r3
    # has a blocking ExecuteAction between the AND and that change.
    for behavior, r, count, n, dest in ((8, 4, 5, 92, 21), (21, 3, 3, 2, 22), (22, 1, 1, 6, 8)):
        matches(data, rule(20, behavior, r, count) + n*8, (4, 69), (28, 0x7909be4 + 12*(dest-1)))
    fall = rule(20, -1, 3, 3)
    end(fall, 124)
    matches(data, fall + 20*8, (0, 2), (1, 0), (2, 24), (11, 54), (1, 75), (12, 30),
            (2, 24), (11, 53), (1, 75), (12, 30), (0, 8))
    require(all(data[fall + n*8 + 6] > 1 for n in range(31, 124)), "Outside AND branch")
    matches(data, fall + 106*8, (5, 1), (24, 0x7e5588c))
    matches(data, fall + 121*8, (4, 71), (28, 0x7909c44), (28, 0x79114cc))
    matches(data, rule(20, 9, 1, 1) + 125*8, (3, 45), (0, 11), (12, 2))
    # R4 reads the type into d21 but does not compare it before F45.
    # The 1 at n99 is the literal loss, not the projectile type.
    contact = rule(20, -4, 1, 1)
    end(contact, 121)
    matches(data, contact + 11*8, (0, 2), (1, 66), (0, 8), (2, 11), (11, 21), (3, 205))
    matches(data, contact + 95*8, (0, 0), (1, 6), (3, 45), (0, 11), (12, 1),
            (13, 0x3f800000), (0, 8))
    require(all(data[contact + n*8 + 6] > 1 for n in range(14, 121)) and
            all((data[contact + n*8 + 7], word(contact + n*8)) != (11, 21)
                for n in range(17, 100)), "Unexpected type gate before R4 subtraction")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("levels", type=Path, nargs="?")
    verify(parser.parse_args().levels)
    print("PASS PC #25 -> mode 6 -> four writes; hand I2, #20 R1r3 -> I9/R2 and R4r1 contact.")
