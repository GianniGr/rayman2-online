"""Verify the installed PC Clark route. Run python -B -m campaign.clark_movie_profiles.

One-based actors/intelligences/rules, zero-based DSG fields and tree nodes.
The images are decoded in memory. This checks selectors, not play or saves.
"""
import re
import struct
from pathlib import Path

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import destination, levels, mind, nodes
from qa.ski_profiles import HERO, WORLD, Script


DIGESTS = {
    "Rodeo_40/Rodeo_40.sna": "08ec4bff5d30bde5b7ee9e4aec5d224c563cfaf1b87c188398a5039d45b1f626",
    "Ski_10/Ski_10.sna": "36bcc4da76713cbe69f79f7626032490f97c5c11163405fbdcc4bdee193cf6d4",
}
# StandardGame, actor, family, model, personal name, table, rule counts, DSG bytes/count.
THX = ((4, 6, 1, 6, 2, 1, 0, 5, 1), 4147, 120)
SPEAKER = ((1, 1, 2), 1026, 15)
ACTORS = {
    "Rodeo_40": (
        (0x10b89, 53, 23, 30, "OLP_Clark", 0x14a047, (1, 5, 2, 1, 2, 2), 36, 7),
        (0x13335, 55, 24, 31, "OLP_Mur_Clarkable", 0x14b883, (2, 1), 12, 3),
        (0x16439, 62, 24, 31, "OLP_Mur_Clarkable_2", 0x14b883, (2, 1), 12, 3),
        (0x1da1d, 102, 37, 48, "SDZ_BlaBla_ClarkDeb", 0x15b31b, *SPEAKER),
        (0x1dcc5, 103, 37, 49, "SDZ_THX_ClarkDeb", 0x15f577, *THX),
        (0x1def5, 104, 37, 49, "SDZ_THX_ClarkFin", 0x15f577, *THX),
        (0x1e0ed, 105, 37, 48, "SDZ_BlaBla_ClarkFin", 0x15b31b, *SPEAKER),
        (0x1e2d5, 106, 38, 50, "SDZ_RayDum", 0x16c01b, (1, 1), 12, 3),
        (0x1ef95, 107, 39, 51, "SDZ_ClarkDum", 0x16c86f, (1, 1), 20, 5),
        (0x1fd31, 108, 40, 52, "SDZ_PirateSbire_Cine", 0x16d533, (3, 1), 16, 4),
        (0x208d9, 109, 41, 53, "SDZ_FX_Rodeo40", 0x16e10f, (1, 6, 0, 0), 48, 12),
        (0x20b79, 110, 38, 50, "SDZ_RayDumFin", 0x16c01b, (1, 1), 12, 3),
    ),
    "Ski_10": (
        (0x11bf9, 68, 23, 31, "MOM_OLD_THX", 0xed15b, *THX),
        (0x11dfd, 69, 25, 33, "MOM_RaySki10", 0xf794f, (1, 2), 72, 14),
        (0x12361, 70, 23, 34, "MOM_THX_BlaBla", 0xf8f27, *SPEAKER),
        (0x12545, 71, 28, 37, "MOM_JanoC_ski10", 0xfef7b, (1, 1), 60, 15),
        (0x14379, 72, 29, 38, "MOM_ski10", 0x10091f, (1, 1), 25, 7),
        (0x14611, 73, 25, 33, "MOM_RaySki10bis", 0xf794f, (1, 2), 72, 14),
        (0x14b75, 74, 23, 31, "MOM_OLD_THX2", 0xed15b, *THX),
        (0x14d69, 75, 23, 34, "MOM_THX_BlaBla2", 0xf8f27, *SPEAKER),
        (0x14f4d, 76, 29, 39, "MOM_Jano3", 0x103cbb, (1, 2), 6, 3),
        (0x15169, 77, 23, 31, "MOM_OLD_THX3", 0xed15b, *THX),
        (0x15371, 78, 25, 33, "MOM_RayJano3", 0xf794f, (1, 2), 72, 14),
        (0x158d5, 79, 28, 37, "MOM_JanoC_Jano3", 0xfef7b, (1, 1), 60, 15),
        (0x15df5, 80, 23, 34, "MOM_THX_BlaBla3", 0xf8f27, *SPEAKER),
    ),
}
# Movie, trigger, proxy, speaker, partner, d49, d15 start/count, d0 start/count, holds.
MOVIES = (
    (103, 103, 106, 102, 107, 1101, 20323, 10, 232, 12, 4, 5),
    (104, 104, 110, 105, 107, 1102, 20334, 11, 244, 6, 0, 0),
    (74, 72, 73, 75, 71, 1189, 20162, 9, 119, 8, 1, 6),
    (77, 76, 78, 80, 79, 1123, 20210, 9, 140, 9, 0, 0),
    (68, 72, 69, 70, 71, 1121, 20157, 4, 115, 4, 0, 0),
)


def fixed(data):
    word, ptr = cage_readers(data)
    for std, uid, name, literal in ((0x2e4, 1, "Rayman", HERO), (0x13ae4, 3, "global", WORLD)):
        mind(data, ptr, (std, uid, uid-1, uid-1, name))
        require(word(ptr(std+12)+4)+8 == literal, f"Wrong Fix literal #{uid}")
    for index, value, slot, scan in ((20, 0x19920c, 1, 0x1c), (21, 0x199224, 3, 0x39)):
        entry = ptr(0x6d23d1)+index*24
        codes = ptr(entry+4)
        require(word(0x6d23d1)+index*24+8 == value and word(entry) > slot and
                word(codes+8*(slot-1)) == 0xf006 and word(codes+8*slot) == scan,
                f"Wrong input #{index}")

    def commands(i):
        start = ptr(0x7514c8+4*(i-20000) if i >= 20000 else 0x74a8b8+4*i)
        return [int(x) for x in re.findall(rb"/e(\d+):", data[start:data.index(0, start)].lower())]

    for movie, _, _, speaker, _, _, plan, length, caption, pages, first, holds in MOVIES:
        for i in range(pages):
            events = commands(caption+i)
            end = 2 if movie in (68, 74) and i < pages-1 else 1
            require(events == ([5, 4, end] if first <= i < first+holds else [end]),
                    f"Wrong English #{speaker} page {caption+i}")
        waits = {i: [e for e in commands(i) if e in (120, 102)] for i in range(plan, plan+length+1)}
        # 20164 has two consecutive E120s; requests are not page ordinals.
        expected = {
            103: {20326: [120, 120], 20327: [120], 20328: [120], 20329: [120, 102]*5,
                  20330: [120], 20331: [120], 20332: [120]},
            104: {20336: [120], 20338: [120, 120], 20341: [120], 20342: [120], 20343: [120]},
            74: {20162: [120], 20163: [120], 20164: [120, 102, 120]+[120, 102]*5},
            77: {20214: [120], 20215: [120, 120], 20216: [120], 20217: [120]},
            68: {i: [120] for i in range(20157, 20161)},
        }
        require({i: e for i, e in waits.items() if e} == expected[movie], f"Wrong #{movie} waits")
        for i in (plan+length-1, plan+length):
            require(commands(i)[-1:] == [104], f"Wrong plan end {i}")
    require(commands(20160)[-5:] == [93, 90, 1301, 1451, 104] and
            commands(20161) == [1301, 1451, 93, 90, 104], "Wrong #68 handback")
    for i, signal in ((20332, 1499), (20333, 1499), (20344, 1498), (20345, 1475),
                      (20170, 1498), (20171, 1498), (20218, 1499), (20219, 1499)):
        cmds = commands(i)
        require(any(cmds[j:j+2] == [1301, signal] for j in range(len(cmds))),
                f"Wrong d0[0] signal {i}")
    return word(0x2e4+12)


def scripts(data, level, ray, header):
    word, ptr = cage_readers(data)
    wrappers, scripts_by_id, cast = {1: ray}, {}, {}
    for row in ACTORS[level]:
        std, uid, family, model, name, table, rules, size, fields = row
        s = Script(data, row[:5], len(rules), size, fields)
        ai = ptr(mind(data, ptr, row[:5])+4)
        require(s.table == table == ptr(s.intel+8) == ptr(ai+8) and
                tuple(data[table+12*i+8] for i in range(len(rules))) == rules, f"Wrong AI #{uid}")
        if uid in (70, 72, 75, 76, 80):
            require(word(std+36) == 0x201001 and data[std+41] == (74 if uid in (76, 80) else 10),
                    f"Wrong unseen-freeze profile #{uid}")
        if uid in (53, 102, 103, 104, 105, 74, 77):
            require(not (word(std+36) & 0x1000), f"Unexpected unseen freeze #{uid}")
        wrappers[uid], scripts_by_id[uid] = word(std+12), s
        cast[uid] = f'{{{uid},{family},{model},"{name}"}}'

    def field(uid, i, offset, kind, expected):
        s = scripts_by_id[uid]
        s.field(i, offset, kind)
        for slot in (4, 8):
            at = ptr(s.mem+slot)+offset
            if kind in (18, 23):
                actual = struct.unpack_from(f"<{len(expected)}I", data, at)
            elif kind == 7:
                actual = struct.unpack_from("<f", data, at)[0]
            else:
                actual = data[at] if kind in (0, 2) else word(at)
            require(actual == expected, f"Wrong #{uid}.d{i} at {at:#x}: {actual!r}")

    def check(uid, behavior, index, *tokens, rule=1):
        nodes(data, scripts_by_id[uid].rule(behavior, rule)+index*8, *tokens)

    def edge(uid, behavior, rule, index, target):
        check(uid, behavior, index, (4, 69), (28, scripts_by_id[uid].target(target)), rule=rule)

    def link(uid, index, target):
        field(uid, index, index*4, 9, wrappers[target])

    def world(key):
        return (3, 248), (2, 12), (23, WORLD), (11, 42), (12, key)

    def award(key):
        return (4, 351), *world(key)[1:], (12, 1)

    for uid, gate, proxy, speaker, partner, key, plan, length, caption, pages, first, holds in MOVIES:
        if uid not in scripts_by_id:
            continue
        runtime = ",".join([f'"{level}"', cast[uid], cast[speaker], cast[proxy], cast[partner],
                            *map(str, (key, plan, length, caption, pages, first, holds))])
        require(runtime in "".join(header.split()), f"Header drift #{uid}")
        field(uid, 0, 0, 18, (9, 20, wrappers[partner]))
        for i, v in enumerate((gate, 1, proxy, speaker), 2):
            field(uid, i, 84+4*i, 9, wrappers[v])
        field(uid, 12, 4143, 0, 1)
        field(uid, 14, 4141, 2, length)
        field(uid, 15, 120, 23, (14, 40, *range(plan, plan+length), *([0]*(40-length))))
        field(uid, 48, 2356, 23, (14, 5, plan+length))
        field(uid, 49, 2384, 5, key)
        field(uid, 83, 4128, 2, 0)
        field(uid, 115, 4113, 0, int(uid not in (68, 77)))
        field(speaker, 0, 0, 23, (14, 40, *range(caption, caption+pages), *([0]*(40-pages))))
        field(speaker, 8, 1025, 2, 0)
        field(speaker, 9, 1024, 0, 0)
        check(uid, 1, 0, (0, 0), (1, 50), (11, 1), (0, 8), (0, 0), (1, 0), (3, 248),
              (2, 12), (23, WORLD), (11, 42), (11, 49), (11, 115), rule=4)
        if uid in (68, 74):
            for b, shift, start, lock in ((3, 1, 283, 207), (9, 2, 186, 110)):
                check(uid, b, shift, (1, 6), (2, 24), (11, 3), (3, 17), (11, 1), (11, 6))
                edge(uid, 1, 4, 18 if b == 3 else 15, b)
                edge(uid, b, 1, start, 4)
                check(uid, b, lock, (2, 24), (11, 3), (4, 174), (12, 14), (12, 1),
                      (2, 24), (11, 3), (4, 174), (12, 17), (12, 1))
            check(uid, 9, 8, (1, 45), (14, 0x199224))
            check(uid, 3, 9, (2, 24), (23, HERO), (1, 78), (37, 1))
        else:
            field(uid, 1, 88, 8, 0)
            edge(uid, 1, 4, 23, 6)
            check(uid, 6, 0, (0, 0), (2, 24), (11, 2), (1, 75), (12, 28), (0, 8),
                  (0, 0), (2, 24), (23, HERO), (1, 78), (37, 1))
            check(uid, 6, 104, (2, 24), (11, 3), (4, 174), (12, 14), (12, 1),
                  (2, 24), (11, 3), (4, 174), (12, 17), (12, 1))
            edge(uid, 6, 1, 157, 4)
        for i in (8, 106):
            check(uid, 4, i, (1, 45), (14, 0x19920c), rule=2)
        for i in (98, 263):
            edge(uid, 4, 2, i, 8)
        edge(uid, 4, 3, 938, 2)
        edge(uid, 8, 2, 913, 2)
        check(uid, 2, 15, (4, 351), (2, 12), (23, WORLD), (11, 42), (11, 49), (12, 1))
        check(uid, 4, 31, (2, 26), (11, 15), (11, 83), (11, 95), rule=3)
        check(uid, 4, 86, (0, 0), (1, 4), (11, 96), (12, 102), (0, 8),
              (2, 11), (11, 91), (12, 1), rule=3)
        check(uid, 4, 393, (4, 6), (11, 5), (11, 96), rule=3)
        check(uid, 4, 823, (2, 11), (11, 84), (2, 1), (11, 96), (12, 1301), rule=3)
        check(uid, 4, 834, (2, 11), (11, 65), (2, 26), (11, 0), (11, 84), rule=3)
        check(uid, 4, 864, (2, 6), (11, 96), (12, 1400), (4, 6), (11, 65), (11, 96), rule=3)
        check(uid, 4, 1062, (2, 24), (11, 5), (1, 75), (12, 29), (0, 8), (2, 24),
              (11, 5), (4, 174), (12, 29), (12, 0), (2, 11), (11, 91), (12, 0), rule=3)
        edge(speaker, 1, 1, 24, 2)
        check(speaker, 2, 54, (0, 0), (1, 4), (11, 6), (12, 120), (0, 8))
        edge(speaker, 2, 1, 62, 3)
        check(speaker, 3, 0, (0, 1), (11, 9), (0, 8))
        check(speaker, 3, 35, (0, 9), (0, 0), (1, 44), (14, 0x199224), (0, 8),
              (2, 11), (11, 9), (12, 0))
        for i in (12, 66):
            edge(speaker, 3, 2, i, 2)
        check(speaker, 3, 121, (0, 0), (1, 4), (11, 6), (12, 4), (0, 8), (4, 174),
              (12, 29), (12, 1), (0, 9), (0, 0), (1, 4), (11, 6), (12, 5), (0, 8),
              (2, 11), (11, 9), (12, 1), rule=2)

    if level == "Ski_10":
        for i, target in enumerate((1, 74, 68)):
            link(72, i, target)
        for uid, i, offset, radius in ((72, 4, 16, 25), (74, 1, 88, 15), (68, 1, 88, 15)):
            field(uid, i, offset, 8, 0x7937108)
            field(uid, 3 if uid == 72 else 6, 12 if uid == 72 else 108, 7, radius)
        field(72, 6, 24, 0, 0)
        field(76, 0, 5, 0, 0)
        field(76, 1, 4, 0, 0)
        field(76, 2, 0, 8, 0x7936d90)
        check(72, 1, 0, (2, 11), (11, 6), *world(1101))
        edge(72, 1, 1, 7, 2)
        for index, branch, disabled, enabled in ((2, 1, 2, 1), (30, 0, 1, 2)):
            check(72, 2, index, (1, 6), (2, 24), (11, 0), (3, 17), (11, 4), (11, 3),
                  (1, 4), (11, 6), (12, branch), (0, 8), (4, 174), (12, 28), (12, 1),
                  (2, 24), (11, disabled), (4, 174), (12, 17), (12, 1),
                  (2, 24), (11, enabled), (4, 174), (12, 17), (12, 0), (4, 139), (0, 11))
        require(word(0x11bf9+36) == 0x10000 and not word(0x14b75+36) & 0x10000,
                "Expected #68 initially NoAI, #74 enabled")
        require(ptr(ptr(scripts_by_id[68].mem+4)+88) == 0x10b323 and
                struct.unpack_from("<4I", data, 0x10b323) ==
                (0x42cf24ec, 0x4323d72e, 0x414e24c4, 0x41200000), "Wrong #68 waypoint")
        link(69, 3, 68)
        check(69, 2, 198, (0, 0), (1, 4), (11, 0), (12, 93), (0, 8),
              (4, 200), (0, 11), (3, 18), (11, 7))
        check(69, 2, 140, (0, 0), (1, 4), (11, 0), (12, 90), (0, 8))
        check(69, 2, 151, (4, 139), (0, 11))
        field(68, 11, 4144, 0, 1)
        field(68, 47, 4139, 2, 0)
        field(68, 119, 4112, 0, 0)
        for i, offset in ((93, 2512), (96, 2520), (110, 2608)):
            scripts_by_id[68].field(i, offset, 5)
        check(68, 4, 1, *world(1188), rule=2)
        check(68, 4, 13, *world(1121)[:-1], (11, 49), (11, 11), rule=2)
        check(68, 4, 101, (0, 1), (11, 119), (0, 8), (0, 0), (1, 0), (1, 45),
              (14, 0x19920c), (1, 48), (11, 93), (12, 1000), rule=2)
        for b, r, delta in ((4, 3, 0), (8, 2, 28)):
            check(68, b, 157-delta, (0, 0), (1, 4), (11, 96), (12, 104), rule=r)
            check(68, b, 172-delta, (2, 11), (11, 110), (12, 1), rule=r)
            check(68, b, 217-delta, (4, 84), (11, 3), (4, 67), (23, HERO), (28, 0x2280c4c),
                  (4, 68), (23, HERO), (28, 0x229023c), (2, 24), (11, 3), (4, 174),
                  (12, 14), (12, 0), (2, 24), (11, 3), (4, 174), (12, 17), (12, 0), rule=r)
        link(73, 3, 74)
        link(73, 11, 71)
        link(78, 3, 77)
        link(79, 6, 77)
        check(76, 1, 0, (2, 11), (11, 0), *world(1120), (2, 11), (11, 1), *world(1123))
        edge(76, 1, 1, 14, 2)
        check(76, 2, 0, (0, 0), (1, 0), (1, 4), (11, 0), (12, 1), (1, 4), (11, 1),
              (12, 0), (0, 8), (4, 200), (0, 11), (3, 18), (11, 2), (4, 200), (23, HERO),
              (3, 18), (11, 2), (4, 174), (12, 28), (12, 1))
        check(76, 2, 0, (4, 139), (0, 11), rule=2)
        check(71, 2, 638, (0, 0), (1, 4), (11, 0), (12, 98), (0, 8), *award(966), *award(1122))
        destination(data, ptr, scripts_by_id[71].rule(2)+666*8, "vulca_10")
        return

    for i, target in enumerate((103, 102, 106, 104, 105, 110, 107, 108, 53)):
        link(109, i, target)
    for uid in (103, 104):
        require(word(next(row[0] for row in ACTORS[level] if row[1] == uid)+36) == 0x8010000,
                "Expected self bit 28 and initial NoAI")
    for i, key in ((1, 1123), (8, 1172), (71, 1171)):
        check(109, 2, i, *world(key))
    for rule, index, i in ((1, 143, 3), (5, 4, 0)):
        check(109, 2, index, (2, 24), (11, i), (4, 174), (12, 17), (12, 0), rule=rule)
    for uid in (106, 110):
        link(uid, 2, 107)
    for i, uid in enumerate((55, 62, 53), 2):
        link(107, i, uid)
    for i, signal in ((227, 75), (268, 98), (290, 99)):
        check(107, 2, i, (0, 0), (1, 4), (11, 0), (12, signal), (0, 8))
    check(107, 2, 236, *award(1171))
    for i in (263, 285):
        check(107, 2, i, (4, 84), (11, 4), (4, 139), (0, 11))
    check(107, 2, 305, (4, 343), (12, 60), (12, 1), *award(1101))
    destination(data, ptr, scripts_by_id[107].rule(2)+315*8, "mapmonde")
    check(53, 4, 2, (1, 7), (3, 3), (0, 12), (13, 0x40c00000), (1, 7), (2, 0),
          (3, 3), (23, HERO), (12, 5), (2, 24), (23, HERO), (3, 17), (11, 1))
    check(53, 6, 4, (1, 6), (3, 3), (0, 12), (13, 0x41000000))
    for b, r, i in ((4, 1, 80), (5, 1, 6), (6, 2, 10), (6, 2, 75)):
        check(53, b, i, (3, 2), (0, 12), rule=r)
    for uid, radius, key in ((55, 5, 1171), (62, 7, 1172)):
        field(uid, 0, 0, 7, radius)
        link(uid, 1, 53)
        field(uid, 2, 8, 5, key)
        check(uid, 2, 0, (0, 0), (1, 6), (3, 3), (11, 1), (11, 0), (0, 8),
              (4, 351), (2, 12), (23, WORLD), (11, 42), (11, 2), (12, 1))


def verify(base=None):
    base = levels() if base is None else Path(base)
    ray = fixed(read_level(base, "Fix.sna"))
    header = Path(__file__).with_name("oso_clark_movie.h").read_text(encoding="ascii")
    for level in ACTORS:
        scripts(read_level(base, f"{level}/{level}.sna", DIGESTS), level, ray, header)


if __name__ == "__main__":
    verify()
    print("PASS Rodeo_40 #103/#102 236-240, #104/#105 timed, #53 escort; "
          "Ski_10 #72, #68/#70 timed, #74/#75 120-125, #77/#80 timed; native selectors and handoffs")
