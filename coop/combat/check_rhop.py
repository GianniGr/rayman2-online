"""Verify the shell's contact, phase reset and ending on the local PC maps."""
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require


NAME = "Rhop_10/Rhop_10.sna"
KNOWN = {NAME: "080499cbbf93fd032ede7d0de362706c3903103ffe3a5ff8efb923bdfa109e94"}
END = "End_10/End_10.sna"
KNOWN[END] = "65db022b63999eab34719867e90dc0517a744addd55bcd7ce541be57761ad9be"


def verify(data):
    def word(at):
        return struct.unpack_from("<I", data, at)[0]

    def script(pointer):
        offset = pointer - 0x7909430 + 0xECF0B
        require(0xECF0B <= offset < 0xF5E83, "Unexpected script reference")
        return offset

    require(struct.unpack_from("<III", data, 0x48A9) == (16, 19, 19) and
            data.startswith(b"SUN_Rhopars\0", 0x48F9) and
            data.startswith(b"Rhop\0", 0x4921) and data.startswith(b"SUN_Rhop_MK1\0", 0x4945),
            "Unexpected shell identity")
    for offset, pointer in ((0x4755, 0x7E547C8), (0x475D, 0x7E56314), (0x63F5, 0x7909430),
                            (0xECF0B, 0x7909448), (0xECF23, 0x7909BD0), (0xECF27, 0x79114AC)):
        require(word(offset) == pointer, f"Unexpected Rhop reference at {offset:#x}")
    # Check every MainActor read in the intelligence and reflex tables.
    # All eight contact blocks have two position reads and three writes.
    main = (0, 12)
    for table, count, expected in ((0xED6AB, 25, {2, 3, 13, 14, 16, 17, 19}), (0xF4F87, 4, {3})):
        entries = script(word(table))
        require(word(table + 4) == count, "Unexpected Rhop behavior count")
        found = set()
        for ordinal in range(1, count + 1):
            entry = entries + (ordinal - 1) * 12
            sites = []
            for index in range(word(entry + 8)):
                node = script(word(script(word(entry)) + 4 * index))
                while data[node + 6]:
                    require(node < 0xF5E83, "Unterminated Rhop rule")
                    if (data[node + 7], word(node)) == main:
                        sites.append(node)
                    node += 8
            if not sites:
                continue
            found.add(ordinal)
            a = sites[0]
            axis = count == 25 and ordinal != 14
            first = a + (0x160 if axis else 0x118)
            require(sites == [a, a + 0xF0, first, first + 0x28, first + 0x58],
                    f"Unexpected MainActor references in behavior {ordinal}")
            for at in sites[:2]:
                matches(data, at - 8, (2, 12), main, (9, 0))
            if axis:
                matches(data, a + 0x110, (0, 0), (1, 7), (3, 31), (2, 24),
                        (23, 0x1A22D8), (3, 4), (0, 11), (13, 0x3FC00000), (0, 8))
            matches(data, first - 8, (2, 24), main, (4, 232), (12, 100), (12, 1),
                    (2, 24), main, (4, 234), (12, 100), (12, 0), (13, 0x40400000),
                    (2, 24), main, (4, 234), (12, 100), (12, 1), (13, 0x40400000))
        require(found == expected, "Unexpected first-arena contact behaviors")
    # Behavior 20 initializes 24/24 and can start 17. Five branches
    # subtract two and increment the same counter before testing > 2.
    matches(data, 0xF43B7, (4, 0), (0, 11), (12, 24), (4, 6), (0, 11), (12, 24))
    matches(data, 0xF4777, (4, 69), (28, 0x7909CA4))
    for at in (0xEDBDB, 0xEEA7F, 0xF1917, 0xF34C3, 0xF3B43):
        matches(data, at, (4, 5), (0, 11), (12, 2), (2, 9), (11, 34),
                (0, 0), (1, 7), (11, 34), (13, 0x40000000), (0, 8))
        matches(data, at + 0x88, (4, 69), (28, 0x7909CF8))
    # 24 can change to 6. This is a new arena, not the end of the fight.
    matches(data, 0xF4ECF, (4, 69), (28, 0x7909C20))
    matches(data, 0xEF387, (4, 0), (0, 11), (12, 18), (4, 6), (0, 11), (12, 24))


def ending(data, destination):
    # Distinguish the five type-1 branches in arena one from arena
    # two's environmental fall. The latter has no collider requirement.
    for at in (0xED8A3, 0xEE747, 0xF15DF, 0xF318B, 0xF380B):
        matches(data, at, (1, 66), (0, 8), (2, 11), (11, 21), (3, 205),
                (0, 0), (1, 4), (11, 21), (12, 1), (0, 8))
    for offset, ai, reflex in ((0xEF64B, 8, 1), (0xF56F7, 9, 2), (0xF103F, 15, 4),
                                (0xF2943, 10, 2), (0xF13B7, 8, 1),
                                (0xF0F1F, 12, 2), (0xF5E5F, 12, 2)):
        matches(data, offset, (4, 71), (28, 0x7909BE4 + 12*(ai-1)),
                (28, 0x79114C0 + 12*(reflex-1)))
    matches(data, 0xF5B07, (0, 2), (1, 66), (0, 8), (2, 11), (11, 21), (3, 205))
    for at, amount in ((0xF0E67, 2), (0xF5DA7, 1)):
        matches(data, at, (0, 0), (1, 6), (3, 45), (0, 11), (12, amount), (13, 0x3F800000), (0, 8))
    # Behavior 12 activates actor 55. The final change request comes
    # from a different actor after a wait in its second behavior.
    matches(data, 0xF1557, (4, 84), (23, 0x7E69308))
    require(struct.unpack_from("<III", data, 0x19541) == (15, 39, 54) and
            data.startswith(b"THX_Fin\0", 0x19591), "Unexpected ending controller")
    require(struct.unpack_from("<III", data, 0x1AE35) == (35, 44, 60) and
            data.startswith(b"SUN_Flash_Cine_Fin\0", 0x1AE85), "Unexpected ending actor")
    for offset, pointer in ((0x193ED, 0x7E69460), (0x1ACE1, 0x7E6AD54),
                            (0x1ACE9, 0x7E6B078), (0x1B159, 0x7939C10),
                            (0x11D6EB, 0x7939C28), (0x11D703, 0x7939C88),
                            (0x11D763, 0x7939C9C), (0x11D767, 2),
                            (0x11D783, 0x7939CEC), (0x11D7C7, 0x7939CF4)):
        require(struct.unpack_from("<I", data, offset)[0] == pointer,
                f"Unexpected ending pointer at {offset:#x}")
    matches(data, 0x11D7AB, (4, 69), (28, 0x7939CA8))
    matches(data, 0x11D7CF, (5, 2), (5, 0), (12, 500), (4, 86), (20, 0x7939D38), (4, 139), (0, 11))
    require(data.startswith(b"end_10\0", 0x11D813) and
            struct.unpack_from("<I", destination, 0x2B1)[0] == 10 and
            destination.startswith(b"World\0", 0x2F9) and
            destination.startswith(b"levelEnd_10\0", 0x31D), "Unexpected ending destination")


if __name__ == "__main__":
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    levels = Path(config["gog"]).parent / "Data/World/Levels"
    data = read_level(levels, NAME, KNOWN)
    verify(data)
    ending(data, read_level(levels, END, KNOWN))
    print("Rhop_10 shell 20 contacts, both arenas and the End_10 request verified on disk.")
    print("A live fight is required to demonstrate contact, the second arena and an exit.")
