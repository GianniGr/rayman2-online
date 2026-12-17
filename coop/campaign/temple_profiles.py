"""Read-only Water_20 PC script checks: python -B -m campaign.temple_profiles.

Validate the native sites used by oso_temple_fight.h. A matching image is
not evidence of an arena visit, controlled release, exit or mask award.
"""
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import image, levels, mind


BODY = (0x2d3d, 23, 13, 16, "STN_ouodeugwod")
ICE = (0x8025, 38, 10, 22, "STN_Aglagla")
ENTRY = (0xe49, 13, 2, 12, "World")
KEY = 1158


def fixed(data):
    word, ptr = cage_readers(data)
    hero = mind(data, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    world = mind(data, ptr, (0x13ae4, 3, 2, 2, "global"))
    model = ptr(hero)
    require((word(ptr(model)+4), word(ptr(model+4)+4)) == (46, 16),
            "Unknown hero intelligence/reflex tables")
    mem = ptr(world+12)
    field = ptr(ptr(ptr(mem))+4) + 42*16
    require(struct.unpack_from("<3I", data, field) == (144, 21, 0x80)
            and struct.unpack_from("<2I", data, ptr(mem+4)+144) == (5, 45),
            "Expected registered player-saved IntegerArray[45] on World 3")
    # Level PersoRefs have an eight-byte bias relative to the Fix image.
    return (word(ptr(0x2e4+12)+4)+8, word(ptr(0x13ae4+12)+4)+8,
            word(ptr(model)), word(ptr(model+4)))


def verify_script(data, refs):
    hero, world, intel, reflex = refs
    word, ptr = cage_readers(data)
    tables = {}

    def actor(profile, table, count, initial):
        m = mind(data, ptr, profile)
        script = ptr(ptr(m))
        require(ptr(script) == table and word(script+4) == count
                and ptr(script+8) == ptr(ptr(m+4)+8) == table+12*(initial-1),
                f"Wrong behavior table or initial behavior for {profile[1]}")
        tables[profile[1]] = table
        return m

    actor(ENTRY, 0xcbeaf, 5, 1)
    body = actor(BODY, 0xce76b, 9, 1)
    ice = actor(ICE, 0xe36cb, 6, 2)
    require(word(BODY[0]+20) == 3 and word(ICE[0]+20) == 1
            and data[BODY[0]+33:BODY[0]+36] == b"\x03\x03\x03"
            and not word(BODY[0]+36), "Wrong init policy, health or initial custom bits")

    def values(m, slot, kind):
        mem = ptr(m+12)
        model = ptr(ptr(mem))
        field = ptr(model+4) + 16*slot
        require(slot < data[model+12] and word(field+4) == kind
                and word(field)+4 <= word(model+8), f"Invalid DSG slot {slot}")
        return [ptr(mem+i)+word(field) for i in (4, 8)]

    for m, slot, target in ((ice, 1, BODY), (body, 3, ICE)):
        for value in values(m, slot, 9):
            require(ptr(ptr(ptr(value)+4)+4) == target[0], "Wrong guardian/ice binding")
    for value in values(ice, 0, 7):
        require(struct.unpack_from("<f", data, value)[0] == 17, "Wrong miss threshold")

    def rule(uid, behavior, index=1):
        c = tables[uid]+12*(behavior-1)
        require(0 < index <= data[c+8], f"Missing rule {uid}/{behavior}/{index}")
        return ptr(ptr(c)+4*(index-1))

    def check(root, index, *nodes):
        for i, (depth, kind, value) in enumerate(nodes, index):
            at = root+8*i
            operand, _, level, tag = struct.unpack_from("<IHBB", data, at)
            require((level, tag, operand) == (depth, kind, value),
                    f"Unexpected temple script node at {at:#x}")

    def edge(uid, behavior, branch, index, target, depth):
        root = rule(uid, behavior, branch)
        at = root+8*(index+1)
        check(root, index, (depth, 4, 69), (depth+1, 28, word(at)))
        require(ptr(at) == tables[uid]+12*(target-1), f"Wrong {uid} B{behavior} target")

    # Behavior/rule one-based; node indices zero-based. The ice miss and
    # the normal shooting loop are distinct from the contact/defeat path.
    for args in (
        (13, 1, 2, 58, 3, 2),
        (23, 1, 1, 82, 6, 1), (23, 6, 1, 127, 7, 2), (23, 7, 1, 75, 8, 2),
        (23, 8, 1, 218, 3, 2), (23, 3, 3, 25, 4, 2), (23, 4, 2, 4, 3, 1),
        (23, 3, 1, 56, 9, 2), (23, 9, 1, 136, 2, 2), (23, 2, 3, 84, 5, 2),
        (38, 2, 2, 6, 6, 1), (38, 6, 1, 27, 1, 2), (38, 1, 1, 13, 5, 2),
        (38, 5, 1, 33, 3, 2), (38, 1, 2, 72, 4, 2),
    ):
        edge(*args)

    key = ((3, 2, 12), (4, 23, world), (4, 11, 42), (3, 12, KEY))
    entry = rule(13, 1, 2)
    check(entry, 0, (1, 0, 0), (2, 3, 248), *key, (1, 0, 8),
          (2, 4, 85), (3, 23, word(ptr(ICE[0]+12)+4)))
    check(entry, 24, (2, 4, 139), (3, 23, word(ptr(BODY[0]+12)+4)))
    check(entry, 45, (1, 0, 9))
    for behavior, index in ((6, 97), (9, 98)):
        check(rule(23, behavior), index, (2, 4, 67), (3, 23, hero), (3, 28, intel+240),
              (2, 4, 68), (3, 23, hero), (3, 28, reflex+12))
    for behavior, index in ((8, 198), (5, 13)):
        check(rule(23, behavior), index, (2, 4, 67), (3, 23, hero), (3, 28, intel+12),
              (2, 4, 68), (3, 23, hero), (3, 28, reflex+36))
    check(rule(23, 8), 211, (2, 4, 174), (3, 12, 31), (3, 12, 1),
          (2, 5, 0), (3, 12, 1500))
    check(rule(38, 6), 0, (1, 0, 0), (2, 1, 66), (1, 0, 8))
    check(rule(38, 1), 0, (1, 0, 0), (2, 1, 6), (3, 3, 7), (4, 11, 1),
          (3, 13, 0x41000000), (1, 0, 8), (2, 2, 24), (3, 11, 1),
          (3, 4, 174), (4, 12, 29), (4, 12, 1))
    check(rule(23, 3), 0, (1, 0, 0), (2, 1, 75), (3, 12, 29), (1, 0, 8))
    check(rule(23, 9), 1, (2, 1, 1), (3, 1, 68), (4, 23, hero), (4, 28, intel+84),
          (3, 2, 24), (4, 23, hero), (4, 1, 27), (1, 0, 8))
    fade = rule(23, 2, 2)
    check(fade, 1, (2, 1, 4), (3, 11, 11), (3, 12, 150), (1, 0, 8))
    check(fade, 22, (2, 4, 85), (3, 11, 3))
    check(fade, 40, (2, 4, 174), (3, 12, 29), (3, 12, 0))
    final = rule(23, 5)
    check(final, 1, (2, 1, 1), (3, 2, 24), (4, 23, hero), (4, 1, 77),
          (3, 1, 48), (4, 11, 11), (4, 12, 3000), (1, 0, 8))
    for index, slot in ((19, 16), (24, 99)):
        check(final, index, (2, 2, 11), (3, 2, 12), (4, 23, hero), (4, 11, slot), (3, 12, 1))
    check(final, 36, (2, 4, 351), *key, (3, 12, 1), (2, 4, 139), (3, 0, 11), (0, 8, 0))
    require((final+36*8, final+42*8) == (0xcf997, 0xcf9c7), "Wrong B5 setter/kill sites")


def verify(base=None):
    base = levels() if base is None else base
    verify_script(image(base, "Water_20"), fixed(read_level(base, "Fix.sna")))


if __name__ == "__main__":
    verify()
    print("PASS Water_20 PC: cold entry, 23/38 rules, contact, hero 2/4, World 1158 and KillPerso")
