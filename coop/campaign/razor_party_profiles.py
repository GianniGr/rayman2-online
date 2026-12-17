"""Read-only PC Rhop_10 selectors. python -B -m campaign.razor_party_profiles [--capture DIR]

--capture checks the specific four-peer a5svf0jd prefix, not a later flight.
Script behavior/rule numbers are one-based; node and DSG indices are zero-based.
"""
import argparse
from pathlib import Path
import re
import struct

from combat import check_rhop
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes


ACTORS = (
    (0x4081, 18, 15, 17, "SUN_Reactivator2000_Rhop"),
    (0x48a9, 20, 16, 19, "SUN_Rhopars"),
    (0x6eb5, 21, 14, 20, "OLD_shoot_zde_maing"),
    (0x74a1, 22, 14, 20, "OLD_shoot_zde_maind"),
    (0x7e2d, 24, 17, 22, "OLD_MIC_Obus_Complexe_I1"),
    (0x9ce9, 25, 18, 23, "OLD_boule_energie_I1"),
    (0xa53d, 26, 14, 24, "FRH_ouestu_I1"),
    (0xa811, 27, 14, 24, "FRH_ouestu_I2"),
    (0xaa81, 28, 14, 25, "FRH_DS1_teleport_I1"),
    (0xb209, 30, 19, 26, "FRH_Plaque_lave_I1"),
    (0xb87d, 31, 14, 25, "FRH_retourPS"),
    (0xf6f5, 37, 24, 31, "SUN_RayDummy_C2"),
    (0x1747d, 49, 15, 38, "SUN_THX_BlaBla_C2"),
    (0x1787d, 51, 15, 39, "SUN_THX_C2"),
    (0x17a6d, 52, 31, 40, "SUN_Obus_Cine_C2"),
    (0x19541, 55, 15, 39, "THX_Fin"),
    (0x1bac1, 64, 15, 38, "SUN_THX_BlaBla_Fin"),
)


def fixed(data):
    word, ptr = cage_readers(data)
    m = mind(data, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    require(word(ptr(ptr(m))) == 0x2280be0 and word(ptr(ptr(m)+4)) == 0x22901a0,
            "Wrong Ray tables")
    for index, operand, key_node, scan in ((10, 0x19911c, 3, 0x1e),
                                           (11, 0x199134, 3, 0x39),
                                           (13, 0x199164, 3, 0x1d),
                                           (20, 0x19920c, 1, 0x1c),
                                           (21, 0x199224, 3, 0x39)):
        entry = ptr(0x6d23d1)+24*index
        code = ptr(entry+4)+key_node*8
        require(word(0x6d23d1)+24*index+8 == operand and word(entry) > key_node and
                word(code-8) == 0xf006 and word(code) == scan, f"Wrong action {index}")

    def text(table, index):
        x = ptr(table+4*index)
        return bytes(data[x:data.index(0, x)]).lower()

    # /E5: on the controller timeline is a dummy signal, not THX_BlaBla's
    # blocking /E5:. Only the latter writes the speaker's d9.
    pages = [text(0x74a8b8, i) for i in range(64, 77)]
    require(not any(b"/e5:" in s for s in pages) and
            all(b"/e1:" in s for s in pages[:5]) and
            all(b"/p3000:/e3:" in s for s in pages[5:10]) and
            b"/p3000:/e4:/e2:" in pages[10] and b"/e2:" in pages[11],
            "Unexpected English C2/finish caption protocol")
    plan = {i: text(0x7514c8, i) for i in range(68, 104)}
    require(plan[69].startswith(b"/e1501:/e1502:/e1503:") and b"/e5:" in plan[77] and
            [i for i in range(69, 92) if b"/e120:" in plan[i]] == [70, 73, 76, 80, 87, 88] and
            b"/p29500:" in plan[88] and b"/e102:" in plan[88] and
            b"/e90:" in plan[87] and b"/e90:/e104:" in plan[91] and
            b"/e90:" in plan[68] and b"/e104:" in plan[68] and
            b"/e120:" in plan[97] and b"/e104:" in plan[103], "Wrong THX timeline")
    waits = [sum(map(int, re.findall(rb"/p(\d+):", plan[i]))) for i in range(69, 92)]
    require(waits[88-69] == 54300, "Unexpected plan 20088 waits")
    print("C2 English /P totals through E104 (ms), not frame predictions:", sum(waits))
    return word(0x2e4+12), word(ptr(0x2e4+12)+4)+8


def scripts(data, ray):
    word, ptr = cage_readers(data)
    wrapper, obj, minds = {1: ray[0]}, {1: ray[1]}, {}
    for actor in ACTORS:
        std, uid = actor[:2]
        minds[uid] = mind(data, ptr, actor)
        wrapper[uid] = word(std+12)
        obj[uid] = word(ptr(std+12)+4)
    for uid, count, fields, size in ((20, 25, 71, 359), (51, 9, 120, 4147), (49, 3, 15, 1026),
                                     (24, 21, 46, 190), (25, 4, 13, 57), (37, 2, 17, 73)):
        m = minds[uid]
        desc = ptr(ptr(ptr(m+12)))
        require(word(ptr(ptr(m))+4) == count and data[desc+12] == fields and word(desc+8) == size,
                f"Wrong schema #{uid}")

    def field(uid, slot, offset, kind):
        mem = ptr(minds[uid]+12)
        desc = ptr(ptr(mem))
        require(slot < data[desc+12] and
                struct.unpack_from("<II", data, ptr(desc+4)+slot*16) == (offset, kind),
                f"Wrong DSG #{uid}.{slot}")
        buffers = [ptr(mem+i)+offset for i in (4, 8) if word(mem+i)]
        require(buffers, f"Missing DSG #{uid}.{slot}")
        return buffers

    def check(uid, slot, offset, kind, value):
        at = field(uid, slot, offset, kind)
        require(all((data[x] if kind in (0, 2) else word(x)) == value for x in at),
                f"Wrong value #{uid}.{slot}")

    def rule(uid, behavior, index=1):
        table = ptr(ptr(minds[uid])+(4 if behavior < 0 else 0))
        row = ptr(table)+12*(abs(behavior)-1)
        require(index <= data[row+8], f"Missing rule #{uid} {behavior}r{index}")
        return ptr(ptr(row)+4*(index-1))

    def at(uid, behavior, index, n, *expected):
        nodes(data, rule(uid, behavior, index)+8*n, *expected)

    for uid, slot, offset, target in (
            (51, 2, 92, 51), (51, 3, 96, 1), (51, 4, 100, 37), (51, 5, 104, 49),
            (51, 44, 2344, 20), (51, 45, 2348, 24), (51, 46, 2352, 25),
            (37, 7, 28, 51), (55, 3, 96, 24), (55, 5, 104, 64), (55, 44, 2344, 20),
            (55, 45, 2348, 25),
            (20, 53, 264, 22), (20, 54, 268, 21), (20, 55, 272, 26), (20, 56, 276, 27),
            (20, 60, 284, 24), (20, 61, 288, 30), (24, 10, 40, 30), (25, 0, 0, 24),
            (26, 0, 0, 1), (27, 0, 0, 1), (28, 4, 4, 24), (31, 4, 4, 24), (31, 5, 8, 25)):
        check(uid, slot, offset, 9, wrapper[target])
    for uid, slot, offset, length, first, count in (
            (51, 15, 120, 40, 20069, 24), (51, 48, 2356, 5, 20068, 1),
            (49, 0, 0, 40, 64, 11), (55, 15, 120, 40, 20094, 10), (64, 0, 0, 40, 75, 2)):
        for x in field(uid, slot, offset, 23):
            require(struct.unpack_from(f"<{count+2}I", data, x) ==
                    (14, length, *range(first, first+count)), f"Wrong texts #{uid}.{slot}")
    check(51, 49, 2384, 5, 1145)
    check(51, 14, 4141, 2, 24)
    check(49, 9, 1024, 0, 0)
    check(64, 9, 1024, 0, 0)
    for x in field(51, 0, 0, 18):
        require(word(x+8+8*4) == wrapper[52], "Wrong cinematic vehicle")

    # Fixed Ray guards the transition. The FrozenWait(100) can already
    # have started before the first C2 plan deactivates #20.
    hero = (23, obj[1])
    at(18, -1, 1, 0, (2, 24), (23, obj[24]), (4, 174), (12, 30), (12, 1))
    at(18, -2, 1, 0, (0, 1), (11, 0), (0, 8), (4, 84), (23, obj[51]), (4, 85), (0, 11))
    at(18, -3, 1, 0, (0, 0), (1, 48), (11, 1), (12, 150), (0, 8), (4, 139), (0, 11),
       (0, 9), (4, 200), hero, (2, 24), (23, obj[24]), (3, 0))
    at(20, 24, 1, 0, (0, 0), (1, 6), (2, 12), hero, (11, 9), (12, 6), (0, 8),
       (0, 1), (1, 68), hero, (28, 0x2280cf4), (0, 8), (2, 11), (2, 12),
       (23, obj[18]), (11, 0), (12, 0), (5, 0), (12, 100), (4, 69), (28, 0x7909c20))
    # I9 is a separate proximity/Space entry, not a continuation of I4.
    for uid in (51, 55):
        check(uid, 1, 88, 8, 0)
        at(uid, 1, 4, 0, (0, 0), (1, 50), (11, 1))
        at(uid, 1, 4, 15, (4, 69), (28, 0x7929bb8))
        at(uid, 1, 4, 20, (0, 9), (4, 88), (12, 1), (4, 69), (28, 0x7929b94))
        at(uid, 9, 1, 8, (1, 45), (14, 0x199224))
    at(51, 4, 3, 0, (0, 1), (11, 91), (0, 8))
    at(51, 6, 1, 157, (4, 69), (28, 0x7929b7c))
    for n, bit in ((104, 14), (109, 17)):
        at(51, 6, 1, n, (2, 24), (11, 3), (4, 174), (12, bit), (12, 1))
        at(51, 4, 3, n+121, (2, 24), (11, 3), (4, 174), (12, bit), (12, 0))
    for n in (8, 106):
        at(51, 4, 2, n, (1, 45), (14, 0x19920c))
    at(51, 4, 3, 87, (1, 4), (11, 96), (12, 102), (0, 8), (2, 11), (11, 91), (12, 1))
    at(51, 4, 3, 393, (4, 6), (11, 5), (11, 96))
    at(51, 4, 3, 1062, (2, 24), (11, 5), (1, 75), (12, 29), (0, 8), (2, 24),
       (11, 5), (4, 174), (12, 29), (12, 0), (2, 11), (11, 91), (12, 0))
    at(49, 2, 1, 54, (0, 0), (1, 4), (11, 6), (12, 120))
    at(49, 3, 1, 0, (0, 1), (11, 9), (0, 8))
    at(49, 3, 1, 35, (0, 9), (0, 0), (1, 44), (14, 0x199224), (0, 8),
       (2, 11), (11, 9), (12, 0))
    at(49, 3, 2, 70, (1, 4), (11, 6), (12, 3), (0, 8), (2, 9), (11, 8))
    at(49, 3, 2, 122, (1, 4), (11, 6), (12, 4), (0, 8), (4, 174), (12, 29), (12, 1),
       (0, 9), (0, 0), (1, 4), (11, 6), (12, 5), (0, 8), (2, 11), (11, 9), (12, 1))

    # E90 -> #37.d6; E104 releases Ray, then I2 copies the proxy's
    # current transform. This is distinct from #24's authored position.
    at(51, 4, 3, 810, (4, 6), (11, 4), (11, 96))
    at(51, 4, 3, 158, (1, 4), (11, 96), (12, 104))
    at(37, 2, 1, 183, (1, 4), (11, 0), (12, 90), (0, 8), (0, 0), (1, 50),
       (11, 6), (0, 8), (4, 200), (0, 11), (3, 18), (11, 6))
    check(37, 6, 24, 8, 0x793dba4)
    at(51, 4, 3, 217, (4, 84), (11, 3), (4, 67), hero, (28, 0x2280c4c),
       (4, 68), hero, (28, 0x229023c))
    at(51, 4, 3, 938, (4, 69), (28, 0x7929b64))
    at(51, 2, 1, 30, (4, 200), (11, 3), (2, 24), (11, 4), (3, 0), (2, 24),
       (11, 3), (4, 433), (2, 24), (11, 4), (3, 163))
    for i in range(3):
        at(51, 4, 3, 881+12*i, (1, 4), (11, 96), (12, 1501+i), (0, 8),
           (0, 0), (1, 49), (11, 44+i), (0, 8), (4, 85), (11, 44+i))
        at(51, 2, 3+i, 0, (0, 0), (1, 49), (11, 44+i), (0, 8), (4, 84), (11, 44+i))
    at(20, 6, 1, 30, (2, 11), (11, 7), (26, 0x793e084))
    at(20, 6, 1, 43, (4, 200), (0, 11), (3, 18), (11, 7))
    for name, pos in (("Ray dummy E90", ptr(field(37, 6, 24, 8)[0])),
                      ("#24 authored", ptr(ptr(0x7e2d+12)+36)+4),
                      ("#52 film prop", ptr(ptr(0x17a6d+12)+36)+4),
                      ("#20 I6", ptr(rule(20, 6)+32*8))):
        print(name, tuple(round(v, 5) for v in struct.unpack_from("<3f", data, pos)))

    # #24's automatic boarding macro invokes the common mount macro.
    for slot, offset, value in ((1, 188, 1), (17, 185, 1), (32, 183, 0)):
        check(24, slot, offset, 0, value)
    at(24, 1, 2, 17, (0, 0), (11, 1), (0, 8), (0, 0), (1, 75), (12, 28),
       (0, 8), (4, 69), (28, 0x7913648), (39, 0x7916e70))
    at(24, 21, 1, 0, (0, 0), (1, 0), (1, 68), hero, (28, 0x2280be0),
       (2, 12), hero, (11, 24), (0, 8), (39, 0x7916e70))
    launch = ptr(ptr(ptr(rule(24, 1, 2)+26*8)))
    nodes(data, launch+34*8, (39, 0x7916e00), (4, 174), (12, 28), (12, 1))
    nodes(data, launch+43*8, (0, 0), (11, 17), (0, 8))
    nodes(data, launch+60*8, (4, 71), (28, 0x79135e8), (28, 0x7916c1c))
    mount = ptr(ptr(ptr(launch+34*8)))
    nodes(data, mount, (2, 11), (2, 12), hero, (11, 8), (12, 9), (4, 68), hero,
          (28, 0x22901ac), (4, 67), hero, (28, 0x2280c4c), (4, 83), (0, 11))
    nodes(data, mount+22*8, (2, 11), (11, 32), (12, 1), (2, 11), (11, 24), (12, 0),
          (4, 200), hero, (9, 0), (2, 24), hero, (4, 433), (3, 163),
          (4, 0), (0, 11), (3, 43), hero, (4, 6), (0, 11), (3, 46), hero)
    at(24, 13, 1, 4, (4, 200), hero, (9, 0), (2, 24), hero, (4, 433), (3, 163))
    at(24, 13, 3, 9, (39, 0x7916e60))
    steer = ptr(ptr(ptr(rule(24, 13, 3)+9*8)))
    for n, axis in ((20, 13), (38, 12), (52, 14)):
        nodes(data, steer+n*8, (9, axis))
    nodes(data, steer+57*8, (1, 44), (14, 0x199164), (1, 44), (14, 0x19911c))
    at(24, 12, 1, 38, (0, 0), (11, 32), (0, 8), (4, 84), hero, (4, 83), hero,
       (4, 200), hero, (9, 0), (2, 24), hero, (4, 232), (12, 10), (12, 5))

    # The optional outbound gate has a held-input branch. Its return
    # partner has d3=0. Both move the existing pair, never a guest array.
    for uid, gate in ((28, 1), (31, 0)):
        check(uid, 3, 42, 0, gate)
        at(uid, 1, 1, 48, (1, 6), (3, 10), hero, (11, 1), (0, 8), (0, 1), (11, 3))
        at(uid, 1, 1, 62, (1, 2), (2, 24), (11, 4), (1, 75), (12, 12),
           (1, 44), (14, 0x19911c), (1, 44), (14, 0x199134))
        at(uid, 4, 2, 0, (4, 200), hero, (3, 18), (11, 0))
        at(uid, 4, 2, 15, (4, 200), (11, 4), (3, 18), (11, 0))

    # Energy actor, not the current main, reads fire. Its shot asks
    # native sighting for a target; no script assigns it to a human.
    check(25, 11, 48, 7, 0x41000000)
    at(25, 4, 1, 13, (2, 11), (11, 1), (12, 5))
    at(25, 2, 1, 1, (1, 6), (3, 10), (11, 0), (11, 11))
    at(25, 3, 1, 0, (4, 200), (0, 11), (2, 12), (11, 0), (9, 0))
    at(25, 3, 1, 8, (1, 45), (14, 0x199134), (1, 7), (11, 1), (13, 0),
       (1, 48), (11, 12), (12, 200), (0, 8), (2, 11), (11, 2), (3, 66), (23, 0x7e513d4))
    at(25, 3, 1, 36, (2, 11), (2, 12), (2, 25), (35, 0x790102c), (11, 2), (11, 0), (12, 6))
    require(ptr(rule(25, 3)+20*8) == 0x14b5 and ptr(0x14b9) == 0x160d and
            data.startswith(b"ALW_SUN_basic_I1\0", 0x165d), "Wrong energy projectile")
    nodes(data, 0xe5077, (1, 4), (11, 0), (12, 6), (0, 8), (4, 72), (24, 0x1b7874),
          (2, 11), (11, 2), (2, 20), (3, 163), (2, 11), (11, 1), (3, 112),
          (12, 32), (12, 20), (12, 2), (12, 1), (11, 2))
    nodes(data, 0xe5f9f+19*8, (2, 24), (11, 1), (4, 232), (12, 100), (12, 0))
    at(21, 2, 1, 4, (0, 0), (1, 66), (0, 8), (4, 115), (30, 0x7751168),
       (4, 174), (12, 30), (12, 1), (4, 174), (12, 6), (12, 0))
    at(20, -1, 3, 22, (2, 24), (11, 54), (1, 75), (12, 30),
       (2, 24), (11, 53), (1, 75), (12, 30))
    at(20, -1, 3, 121, (4, 71), (28, 0x7909c44), (28, 0x79114cc))
    at(20, 21, 1, 28, (2, 11), (2, 12), (2, 25), (35, 0x790102c), (11, 10), (11, 0), (12, 7))
    at(20, 21, 1, 46, (2, 11), (2, 12), (2, 25), (35, 0x790102c), (11, 10), (11, 1), (23, obj[24]))
    at(20, 15, 2, 1, (1, 6), (3, 10), (11, 60), (13, 0x41180000), (0, 8),
       (2, 24), (11, 60), (4, 232), (12, 100), (12, 0))


def capture(folder):
    trace, = folder.glob("*.trace")
    world, = folder.glob("*.world.log")
    movement, = folder.glob("*.movement.log")
    rows = [line.split() for line in trace.read_text().splitlines() if line.startswith("EDGE ")]
    edges = [(int(t), *map(int, (a, f, m, r, x, y))) for _, t, level, a, f, m, r, x, y in rows
             if level == "Rhop_10" and int(t) >= 9508 and int(a) in (1, 20, 24, 25, 49, 51)]
    require(edges == [(9508, 20, 16, 19, 0, 19, 24), (9508, 51, 15, 39, 0, 1, 6),
                      (9509, 51, 15, 39, 0, 6, 4), (9510, 49, 15, 38, 0, 1, 2),
                      *(edge for t in (9982, 10396, 10824, 11431) for edge in
                        ((t, 49, 15, 38, 0, 2, 3), (t+2, 49, 15, 38, 0, 3, 2)))],
            "Unexpected C2 prefix")
    fixed_rows = {"OWNERS": "1 2 3 4", "LIFE": "0 0 0 0 0", "SCENE": "0",
                  "KEYS": "0 0 0 0", "WORLD": "3 6", "STATE": "-5.89422035 118.72625 -0.781460702",
                  "EXTRA": "12 5.8840518 117.153145 -0.781463981 6 30 -10.3950415 113.228119 -0.781457067 9 30"}
    next_tick = dict.fromkeys(fixed_rows, 9508)
    changes, previous = [], None
    with world.open(encoding="ascii") as stream:
        for line in stream:
            kind, stamp, body = line.split(maxsplit=2)
            t = int(stamp)
            if t < 9508 or kind not in fixed_rows:
                continue
            fields = body.split()
            if kind == "STATE":
                if fields[:3] != previous:
                    changes.append(t)
                    previous = fields[:3]
                fields = fields[4:]
            elif kind in ("KEYS", "WORLD"):
                fields = fields[:4 if kind == "KEYS" else 2]
            require(t == next_tick[kind] and fields == fixed_rows[kind].split(),
                    f"Unexpected {kind} at {t}")
            next_tick[kind] += 1
    require(set(next_tick.values()) == {12001} and changes == [9508, 9510, 10558, 10824, 11163, 11785],
            "Unexpected coverage or Ray motion")
    visits = {seat: [] for seat in (2, 3, 4)}
    with movement.open(encoding="ascii") as stream:
        for line in stream:
            kind, stamp, seat, lease, level, *rest = line.split()
            if int(stamp) >= 9508:
                require(kind == "MOVE1" and level == "Rhop_10" and lease == seat, "Guest identity")
                visits[int(seat)].append(int(stamp))
    require(all(ticks == list(range(9508, 12001)) for ticks in visits.values()), "Missing guest pad steps")
    print("a5svf0jd: 2493 guest pad entries each; no C2 scene token or mounted handoff through 12000")


def verify(base=None):
    base = levels() if base is None else base
    data = read_level(base, check_rhop.NAME, check_rhop.KNOWN)
    check_rhop.verify(data)
    scripts(data, fixed(read_level(base, "Fix.sna")))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--capture", type=Path)
    args = cli.parse_args()
    verify()
    if args.capture:
        capture(args.capture)
    print("PASS Rhop_10 PC party selectors; no live arena-two verdict.")
