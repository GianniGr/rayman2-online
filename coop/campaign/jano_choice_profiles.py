"""Offline installed PC verification. Run python -B -m campaign.jano_choice_profiles."""
import re
import struct
from pathlib import Path

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import destination, levels, mind, nodes
from qa.ski_profiles import Script


NAME = "Vulca_20/Vulca_20.sna"
DIGEST = "00417e0635841d7a7d3ba28ac2578929c2871fb574d9a4689374757383c2c9ad"
CAST = (
    (0xb9d1, 41, 15, 18, "OLD_jano_boss_I1", 0xceadf, 24, 179, 30),
    (0x1262d, 61, 19, 24, "MOM_OLD_THX", 0xdd5a3, 9, 4147, 120),
    (0x128d9, 62, 20, 25, "MOM_Ray_Vulca12", 0xe73b3, 2, 40, 6),
    (0x1352d, 63, 21, 26, "MOM_JanoC_Vulca12", 0xe7e17, 2, 60, 15),
    (0x157d1, 65, 19, 24, "MOM_OLD_THX2", 0xdd5a3, 9, 4147, 120),
    (0x159d9, 66, 19, 27, "MOM_THX_BlaBla", 0xec3bb, 3, 1026, 15),
    (0x15be5, 67, 21, 26, "MOM_JanoC_Vulca14", 0xe7e17, 2, 60, 15),
    (0x18221, 75, 19, 27, "MOM_THX_BlaBla2", 0xec3bb, 3, 1026, 15),
    (0x18405, 76, 23, 30, "MOM_Choix", 0xf3213, 5, 160, 12),
)


def fixed(data):
    word, ptr = cage_readers(data)
    mind(data, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    world = mind(data, ptr, (0x13ae4, 3, 2, 2, "global"))
    mem = ptr(world+12)
    field = ptr(ptr(ptr(mem))+4)+42*16
    require(word(ptr(0x13ae4+12)+4)+8 == 0x1b5ad8 and
            struct.unpack_from("<3I", data, field) == (144, 21, 128) and
            struct.unpack_from("<2I", data, ptr(mem+8)+144) == (5, 45), "World d42")
    for index, address, codes in (
            (2, 0x19905c, [0xf006, 0xc8]), (3, 0x199074, [0xf006, 0xd0]),
            (9, 0x199104, [0xf002, 0xf002, 0xf006, 0x1c, 0xf006, 0x39, 0xf01a, 0, 10]),
            (20, 0x19920c, [0xf006, 0x1c]),
            (21, 0x199224, [0xf002, 0xf002, 0xf006, 0x39, 0xf006, 0x4f, 0xf01a, 0, 10])):
        entry = ptr(0x6d23d1)+index*24
        require(word(0x6d23d1)+8+index*24 == address and
                [word(ptr(entry+4)+8*i) for i in range(word(entry))] == codes, f"IPT {index}")

    def text(table, index):
        at = ptr(table+4*index)
        return bytes(data[at:data.index(0, at)]).lower()

    for i, colors in enumerate(((400, 0), (0, 400))):
        require(text(0x74a8b8, 137+i) ==
                b"/o%d:i want the treasure!/l:/o%d:no treasure for me!/e1:" % colors, "Choice caption")
    require(all(b"/e5:" not in text(0x74a8b8, i) for i in range(133, 137)), "#75 timed captions")
    plans = {i: text(0x7514c8, i-20000) for i in range(20193, 20210)}
    events = {k: [int(x) for x in re.findall(rb"/e(\d+):", v)] for k, v in plans.items()}
    require(events[20203][-5:] == [1320, 1401, 107, 102, 113] and
            events[20204][-1] == events[20206][-1] == 110 and b"the end" in plans[20205] and
            events[20205][-6:] == [1495, 1320, 1401, 1301, 1414, 911] and
            all(97 not in events[i] for i in range(20193, 20207)) and
            events[20207][-1] == 97 and events[20209] == [97, 104], "Native choice timeline")
    return word(0x2e4+12)


def scripts(data, ray):
    word, ptr = cage_readers(data)
    actors, handles = {}, {1: ray}
    for std, uid, family, model, name, table, count, size, fields in CAST:
        s = Script(data, (std, uid, family, model, name), count, size, fields)
        require(s.table == table, f"Wrong script #{uid}")
        if uid in (75, 76):
            require(word(std+36) == 0x201001 and data[std+41] == 10,
                    f"Wrong unseen-freeze flags #{uid}")
        actors[uid], handles[uid] = s, word(std+12)

    def value(uid, index, offset, kind, expected):
        s = actors[uid]
        s.field(index, offset, kind)
        for slot in (4, 8):
            at = ptr(s.mem+slot)+offset
            if isinstance(expected, tuple):
                actual = struct.unpack_from(f"<{len(expected)}I", data, at)
            else:
                actual = data[at] if kind in (0, 2) else word(at)
            require(actual == expected, f"Wrong #{uid} d{index} slot {slot}")

    for uid, index, offset, target in (
            (61, 4, 100, 62), (61, 5, 104, 66), (62, 5, 36, 67),
            (65, 3, 96, 1), (65, 4, 100, 62), (65, 5, 104, 75), (65, 44, 2344, 41),
            (67, 6, 24, 65), (67, 7, 28, 62), (67, 8, 32, 76)):
        value(uid, index, offset, 9, handles[target])
    value(61, 0, 0, 18, (9, 20, handles[62], handles[63], *([0]*18)))
    value(61, 49, 2384, 5, 1119)
    value(63, 8, 32, 9, 0)
    value(65, 0, 0, 18, (9, 20, handles[67], *([0]*18), handles[76]))
    value(65, 6, 108, 7, 0x41200000)
    value(65, 14, 4141, 2, 15)
    value(65, 15, 120, 23, (14, 40, *range(20193, 20208), *([0]*25)))
    value(65, 48, 2356, 23, (14, 5, 20209, 0, 0, 0, 0))
    value(65, 49, 2384, 5, 1120)
    for i, off, kind in ((65, 2444, 9), (83, 4128, 2), (84, 4127, 2), (91, 4120, 0), (96, 2520, 5)):
        value(65, i, off, kind, 0)
    value(75, 0, 0, 23, (14, 40, 133, 134, 135, 136, *([0]*36)))
    value(76, 0, 0, 23, (14, 3, 137, 138, 0))
    value(76, 1, 20, 5, 2)
    value(76, 2, 24, 21, (5, 3, 12, 14, 0))
    value(76, 3, 44, 5, 0)
    movie, menu = actors[65], actors[76]
    for s, rules in ((movie, (4, 6, 1, 6, 2, 1, 0, 5, 1)), (menu, (1, 1, 1, 5, 1)),
                     (actors[62], (1, 2))):
        require(tuple(data[s.table+12*i+8] for i in range(len(rules))) == rules, "Wrong rule counts")
    for s, b, r, pos, to in ((movie, 1, 4, 18, 3), (movie, 3, 1, 283, 4),
                              (movie, 4, 2, 98, 8), (movie, 4, 2, 263, 8),
                              (menu, 2, 1, 49, 3), (menu, 3, 1, 64, 4),
                              (menu, 4, 4, 20, 5), (menu, 5, 1, 54, 2)):
        nodes(data, s.rule(b, r)+pos*8, (4, 69), (28, s.target(to)))
    nodes(data, movie.rule(3), (0, 3), (1, 6), (2, 24), (11, 3), (3, 17), (11, 1), (11, 6))
    for i in (8, 106):
        nodes(data, movie.rule(4, 2)+8*i, (1, 45), (14, 0x19920c))
    t = movie.rule(4, 3)
    for i in (25, 38):
        nodes(data, t+8*i, (3, 158), (11, 97))
        nodes(data, t+8*(i+6), (2, 26), (11, 15), (11, 83), (11, 95))
    nodes(data, t+86*8, (0, 0), (1, 4), (11, 96), (12, 102), (0, 8), (2, 11), (11, 91), (12, 1))
    nodes(data, t+346*8, (0, 0), (1, 4), (11, 96), (12, 113), (0, 8), (2, 11),
          (11, 65), (2, 26), (11, 0), (11, 84))
    nodes(data, t+368*8, (2, 11), (11, 83), (2, 1), (3, 43), (11, 65), (12, 2),
          (2, 11), (11, 50), (12, 1))
    nodes(data, t+697*8, (2, 11), (11, 83), (2, 1), (11, 96), (12, 902))
    nodes(data, t+810*8, (4, 6), (11, 4), (11, 96))
    nodes(data, t+823*8, (2, 11), (11, 84), (2, 1), (11, 96), (12, 1301))
    nodes(data, t+834*8, (2, 11), (11, 65), (2, 26), (11, 0), (11, 84))
    nodes(data, t+864*8, (2, 6), (11, 96), (12, 1400), (4, 6), (11, 65), (11, 96))
    nodes(data, t+956*8, (0, 0), (1, 6), (11, 83), (2, 1), (11, 14), (12, 1),
          (0, 8), (2, 5), (11, 83), (12, 1))
    nodes(data, t+1080*8, (2, 24), (11, 65), (1, 75), (12, 29), (0, 8),
          (2, 24), (11, 65), (4, 174), (12, 29), (12, 0), (2, 11), (11, 91), (12, 0))
    nodes(data, actors[67].rule(2)+565*8, (0, 0), (1, 4), (11, 0), (12, 95), (0, 8), (4, 84), (11, 8))
    nodes(data, menu.rule(2)+7*8, (1, 4), (3, 46), (0, 11), (12, 1))
    nodes(data, menu.rule(3)+60*8, (4, 64), (14, 0x19920c))
    nodes(data, menu.rule(4)+20*8, (1, 7), (9, 13), (13, 0), (1, 6), (11, 3), (2, 1), (11, 1), (12, 1))
    nodes(data, menu.rule(4)+38*8, (2, 9), (11, 3))
    nodes(data, menu.rule(4, 2)+2*8, (1, 6), (9, 13), (13, 0), (1, 7), (11, 3), (13, 0))
    nodes(data, menu.rule(4, 2)+18*8, (2, 10), (11, 3))
    nodes(data, menu.rule(4, 3)+12*8, (2, 26), (11, 0), (11, 3))
    nodes(data, menu.rule(4, 4), (0, 0), (1, 45), (14, 0x199104), (0, 8))
    nodes(data, menu.rule(5)+41*8, (4, 0), (0, 11), (2, 26), (11, 2), (11, 3),
          (2, 11), (11, 6), (0, 13), (4, 174), (12, 29), (12, 1), (4, 65), (14, 0x19920c))
    proxy = actors[62].rule(2)
    nodes(data, proxy, (2, 11), (11, 0), (3, 46), (0, 11))
    nodes(data, proxy+137*8, (0, 0), (1, 4), (11, 0), (12, 97), (0, 8))
    nodes(data, proxy+148*8, (4, 351), (2, 12), (23, 0x1b5ad8), (11, 42), (12, 1120), (12, 1))
    destination(data, ptr, proxy+170*8, "Ski_10")
    boss = actors[41].rule(23)
    nodes(data, boss+16, (4, 343), (12, 135), (12, 1))
    destination(data, ptr, boss+48, "Mapmonde")


def verify(base=None):
    base = levels() if base is None else Path(base)
    scripts(read_level(base, NAME, {NAME: DIGEST}), fixed(read_level(base, "Fix.sna")))


if __name__ == "__main__":
    verify()
    print("PASS Vulca_20 PC: #65 -> #76 vertical field 13 + IPT9; HP12 loop / HP14 -> #62 97, 1120, ski_10")
