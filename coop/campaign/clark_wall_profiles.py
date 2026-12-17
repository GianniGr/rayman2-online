"""Installed PC return path: python -B -m campaign.clark_wall_profiles.

The verifier decodes Fix and Rodeo_40 in memory. Actor IDs, behaviors and
rules are one-based; node indices, graph links and DSG fields are zero-based.
"""
import re
import struct
from pathlib import Path

from campaign import clark_movie_profiles as movie
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes
from qa.ski_profiles import HERO, WORLD, Script, check, node


SWITCH = (0x2246d, 117, 42, 55, "OLP_Switch_Porte")
GRILLE = (0x1b88d, 89, 34, 44, "OLP_Grille_Clark")
WALLS = ((55, 5, 1171), (62, 7, 1172))


def plans(data):
    ray = movie.fixed(data)
    _, ptr = cage_readers(data)
    messages = {}
    for i in range(20334, 20346):
        start = ptr(0x7514c8+4*(i-20000))
        events = [int(x) for x in re.findall(rb"/e(\d+):", data[start:data.index(0, start)].lower())]
        messages[i] = [v-1400 for j, v in enumerate(events) if j and events[j-1] == 1301 and 1400 <= v < 1500]
    require([v for i in range(20334, 20345) for v in messages[i]] ==
            [11, 12, 13, 15, 16, 18, 19, 20, 21, 98] and messages[20343] == [20, 21] and
            messages[20344] == [98] and messages[20345] == [75], "return vs skip plans")
    return ray


def graph(data, s, proxy):
    w, ptr = cage_readers(data)
    for i, layout in enumerate(((0, 17), (4, 8), (8, 11), (20, 5), (24, 5), (28, 7), (32, 16))):
        s.field(i, *layout)
        require(not w(s.fields+16*i+8), "saved escort variable")
    d = ptr(s.mem+4)
    require(data[d+4:d+36] == bytes(32) and data[d:d+36] == data[ptr(s.mem+8):ptr(s.mem+8)+36],
            "cold Clark")
    g = ptr(d)
    require(g == 0x17a163 and w(g+8) == 7 and data.startswith(b"OLP_Chemin_Clark\0", g+24),
            "escort graph")
    link = ptr(g)
    for i, (wp, radius, caps) in enumerate((
            (0x794f574, 3, 2), (0x794f5a4, 3, 2), (0x794f58c, 3, 0x4000),
            (0x794f55c, 2, 2), (0x794f544, 3, 4), (0x794f514, 4, 0x4000), (0x794f46c, 2, 0))):
        require(ptr(link+8) == g and w(link+12) == wp and
                struct.unpack_from("<f", data, ptr(link+12)+12)[0] == radius, f"node {i}")
        arcs = ptr(link+24)
        if not i:
            require(w(ptr(proxy.mem+4)+4) == wp == w(ptr(proxy.mem+8)+4), "return d1")
        if caps:
            arc = ptr(arcs)
            require(w(arcs+8) == 1 and ptr(arcs+4) == arc and ptr(arc+12) == ptr(link) and
                    w(arc+16) == w(arc+20) == caps, f"edge {i}")
            link = ptr(link)
        else:
            require(not w(arcs+8) and not w(link) and ptr(g+4) == link, "graph end")


def verify(base=None):
    base = levels() if base is None else Path(base)
    ray = plans(read_level(base, "Fix.sna"))
    data = read_level(base, "Rodeo_40/Rodeo_40.sna", movie.DIGESTS)
    header = Path(__file__).with_name("oso_clark_movie.h").read_text(encoding="ascii")
    movie.scripts(data, "Rodeo_40", ray, header)
    w, ptr = cage_readers(data)
    actors = {row[1]: row[:5] for row in movie.ACTORS["Rodeo_40"]}
    actors.update({117: SWITCH, 89: GRILLE})
    scripts = {uid: Script(data, actors[uid], count, size, fields) for uid, count, size, fields in (
        (53, 6, 36, 7), (55, 2, 12, 3), (62, 2, 12, 3), (107, 2, 20, 5),
        (109, 4, 48, 12), (117, 6, 22, 7), (89, 5, 36, 7))}

    def at(uid, behavior, index, *tokens, rule=1):
        nodes(data, scripts[uid].rule(behavior, rule)+index*8, *tokens)

    def field(uid, i, offset, kind, value):
        s = scripts[uid]
        s.field(i, offset, kind)
        require(all(w(ptr(s.mem+slot)+offset) == value for slot in (4, 8)), f"#{uid}.d{i}")

    for uid, flags in ((53, 0x40), (55, 0x8012), (62, 0x12), (117, 0x8020)):
        std = actors[uid][0]
        m = mind(data, ptr, actors[uid])
        ai = ptr(m+4)
        require(w(std+36) == flags and data[std+41] == 10 and (w(std+16), w(std+20)) == (5, 3)
                and not w(m+8) and ptr(ai+8) == ptr(ai+12) == scripts[uid].table, f"cold #{uid}")
    graph(data, scripts[53], scripts[107])
    # #109's completed route kills d8. The 1171-only branch kills the FX
    # controller but keeps Clark. Neither branch requires a fresh THX.
    at(109, 2, 62, (0, 0), (1, 49), (11, 8), (0, 8), (4, 139), (11, 8), (4, 139), (0, 11))
    at(109, 2, 123, (4, 139), (11, 2), (4, 139), (0, 11))
    at(107, 1, 6, (4, 69), (28, scripts[107].target(2)))
    at(107, 2, 0, (2, 11), (11, 0), (3, 46), (0, 11), (0, 0), (1, 5), (11, 0),
       (12, 0), (0, 8), (4, 6), (0, 11), (12, 0))
    at(107, 2, 76, (1, 4), (11, 0), (12, 11), (0, 8), (4, 117), (30, 139133072),
       (0, 0), (1, 49), (11, 4), (0, 8), (4, 85), (11, 4))
    at(107, 2, 161, (0, 0), (1, 4), (11, 0), (12, 21), (0, 8), (0, 0), (1, 0),
       (1, 49), (11, 2), (1, 49), (11, 4), (0, 8), (4, 200), (11, 4), (2, 12), (11, 2), (9, 0))
    at(107, 2, 242, (2, 24), (11, 2), (4, 72), (24, 0x7e63398),
       (2, 24), (11, 2), (4, 174), (12, 17), (12, 1))
    for index in (259, 281):
        at(107, 2, index, (4, 200), (11, 4), (3, 18), (11, 1), (4, 84), (11, 4))

    c = scripts[53]
    at(53, 1, 2, (4, 174), (12, 1), (12, 1))
    at(53, 1, 11, (4, 174), (12, 13), (12, 0))
    at(53, 1, 18, (2, 11), (11, 1), (3, 114), (11, 0), (12, 0), (2, 11), (11, 4),
       (3, 122), (11, 0), (11, 1))
    at(53, 1, 40, (4, 69), (28, c.target(4)), (0, 9), (4, 139), (0, 11))
    at(53, 2, 2, (2, 11), (11, 6), (3, 133), (3, 126), (2, 11), (11, 3), (3, 130),
       (12, 1), (2, 11), (11, 1), (3, 132), (11, 3), (0, 1), (1, 50), (11, 1),
       (0, 8), (4, 139), (0, 11))
    for rule, bit, index, dest in ((2, 0, 9, 6), (3, 1, 9, 4), (4, 2, 11, 3), (5, 14, 12, 5)):
        at(53, 2, 1, (1, 109), (11, 6), (12, bit), rule=rule)
        at(53, 2, index, (4, 69), (28, c.target(dest)), rule=rule)
    for phase, rule, index in ((3, 2, 1), (4, 1, 19), (6, 2, 136)):
        at(53, phase, index, (1, 74), (0, 11), (11, 1), (0, 8),
           (4, 88), (12, 1), (4, 69), (28, c.target(2)), rule=rule)
    at(53, 4, 0, (0, 0), (1, 0), (1, 7), (3, 3), (0, 12), (13, 0x40c00000),
       (1, 7), (2, 0), (3, 3), (23, HERO), (12, 5), (2, 24), (23, HERO), (3, 17), (11, 1))
    for phase, index in ((3, 1), (4, 28)):
        at(53, phase, index, (1, 75), (12, 12), (0, 8), (0, 2), (12, 1), (0, 8),
           (2, 11), (11, 2), (2, 17), (3, 18), (11, 1), (9, 0), (4, 433), (11, 2))
    at(53, 2, 9, (4, 174), (12, 13), (12, 1), rule=5)
    at(53, 5, 0, (0, 0), (1, 75), (12, 28), (0, 8), (4, 174), (12, 13), (12, 0),
       (4, 174), (12, 28), (12, 0), rule=2)
    at(53, 5, 14, (4, 69), (28, c.target(4)), rule=2)

    # Type-4 switch takes the actual collision + visibility branch. The
    # grille reads #117 itself; Clark receives its separate d5 signal.
    for i, offset, kind, value in ((0, 0, 5, 4), (1, 4, 5, 0), (3, 8, 7, 0x40400000),
                                    (4, 12, 9, 0), (5, 16, 9, w(actors[53][0]+12))):
        field(117, i, offset, kind, value)
    switch = scripts[117]
    switch.field(2, 21, 0)
    switch.field(6, 20, 0)
    require(all(data[ptr(switch.mem+i)+20:ptr(switch.mem+i)+22] == b"\0\1" for i in (4, 8))
            and tuple(data[switch.table+12*i+8] for i in range(6)) == (4, 1, 1, 3, 1, 2), "switch type")
    require(data.startswith(b"interrupteur\0", 0x224ed) and data.startswith(b"OLD_interrupteur\0", 0x22519)
            and scripts[117].table == 0x16fc43, "switch impact identity")
    at(117, 5, 36, (4, 69), (28, scripts[117].target(2)))
    at(117, 2, 5, (0, 0), (1, 0), (1, 66), (1, 2), (1, 75), (12, 12), (0, 8))
    at(117, 2, 20, (4, 174), (12, 28), (12, 1), (0, 0), (1, 49), (11, 5),
       (0, 8), (2, 24), (11, 5), (4, 174), (12, 28), (12, 1))
    field(89, 2, 8, 9, w(SWITCH[0]+12))
    at(89, 2, 1, (2, 24), (11, 2), (1, 75), (12, 28))

    for uid, radius, key in WALLS:
        _, _, family, model, name = actors[uid]
        row = '{{%d,%d,%d,"%s"},%d,%d}' % (uid, family, model, name, radius, key)
        require(row in header, f"runtime wall #{uid}")
        s = scripts[uid]
        check(data, s.rule(1)+11*8, (1, 0, 0), (2, 3, 248), (3, 2, 12), (4, 23, WORLD),
              (4, 11, 42), (3, 11, 2), (1, 0, 8), (2, 4, 73), (3, 24, 0x7e63398),
              (2, 4, 174), (3, 12, 17), (3, 12, 1), (1, 0, 9), (2, 4, 73), (3, 24, 0x7e63348),
              (0, 8, 0))
        at(uid, 1, 4, (4, 69), (28, s.target(2)), rule=2)
        require(s.rule(2) == 0x14b9cb and node(data, s.rule(2)+75*8) == (0, 8, 0), "contact tree")
        at(uid, 2, 14, (4, 72), (24, 0x7e63398))
        at(uid, 2, 72, (4, 174), (12, 17), (12, 1))
    print("PASS Rodeo_40 #104/#107 normal 21/98 vs skip 75; #53 seven nodes, #117/#89; "
          "#55 <5 / 1171 and #62 <7 / 1172, independent guest startup tails")


if __name__ == "__main__":
    verify()
