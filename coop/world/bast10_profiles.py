"""Read-only PC audit. python -B -m world.bast10_profiles [--fixture DIR]"""
import argparse
from pathlib import Path
import re
import struct

from net.protocol import valid_world
from net.server import legacy_world
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels
from world.plum_key_profiles import Script


NAME = "Bast_10/Bast_10.sna"
HASH = "a3e827572787b11a79baf057fba2029d64e5b6c49c82346203b4ad7825996618"
SWITCHES = ((0x13f09, 61, 4), (0x1416d, 62, 3), (0x143d1, 63, 2), (0x136c1, 60, 1))
HERO = 0x1a22d8


def verify(data, fix):
    hero = Script(fix, (0x2e4, 1, 0, 0, "Rayman"))
    hero.field(115, 523, 16, 515, 0, 1)
    hero.table(0, 46, 0x6b2621)
    hero.table(4, 16, 0x6c1be1)
    intel = hero.word(hero.ptr(hero.brain))
    reflex = hero.word(hero.ptr(hero.brain+4))
    require((intel, reflex, hero.obj) == (0x2280be0, 0x22901a0, HERO-8), "Fix Ray tables")
    require(not any(fix[0x6b2711:0x6b2711+12]), "I21 must be an empty hold")
    hero.check(hero.rule(0x6c1be1, 2, 0x6c1cad), 0, (1, 39, 36247016), (1, 39, 36246928),
               (1, 39, 36247048), (0, 8, 0))
    state = hero.ptr(0x7fd0)
    anim = hero.ptr(state+4)
    require(hero.word(0x7fd0)+8 == 0x1aa16c and state == 0x8020 and
            struct.unpack_from("<HB", fix, anim) == (50, 30) and
            hero.word(anim+24) & 65535 == 163, "Fix Ray forced action")
    light = Script(data, (0x15229, 67, 27, 37, "JEZ_lumiere_01"))
    door = Script(data, (0x73fd, 21, 15, 20, "OLP_Grosse_Porte"))
    w, p = light.word, light.ptr

    def display(st, channels, hp, bits):
        obj = p(p(st+12)+4)
        require(w(st+16) == 5 and w(st+20) == 3 and w(st+36) == bits and
                data[st+33:st+36] == bytes([hp])*3 and w(p(obj)+0x94) == channels,
                f"actor flags/mesh at {st:#x}")
        return p(obj)

    def clip(link, number, length):
        state = p(link)
        anim = p(state+4)
        require(w(anim+24) & 65535 == number and w(anim) & 65535 == length and
                not any(data[anim+8:anim+24]), f"display clip {number}")
        return state

    for field, (st, uid, suffix) in enumerate(SWITCHES, 1):
        s = Script(data, (st, uid, 26, 35, f"JEZ_Switch_{suffix:03d}"))
        start = display(st, 10, 3, 0x200001)
        light.field(9, 38, field, field*4, 9, w(st+12))
        mem = p(s.mind+12)
        schema = p(p(mem))
        # All four switches have only the current buffer, unlike #67.
        require(not w(mem+4) and data[schema+12] == 4 and w(schema+8) == 13 and
                struct.unpack_from("<3I", data, p(schema+4)) == (12, 0, 0) and
                not data[p(mem+8)+12], f"#{uid} transient Boolean")
        table = s.table(0, 3, 0x14481b)
        s.check(s.rule(table, 1, 0x14484f), 8, (1, 0, 0), (2, 1, 66), (1, 0, 8), (2, 4, 66))
        s.check(s.rule(table, 1, 0x1448bb, 2), 0, (1, 0, 0), (2, 11, 0), (1, 0, 8),
                (2, 4, 174), (3, 12, 28), (3, 12, 1), (2, 4, 72), (3, 24, 0x7e63728))
        s.check(0x1448bb, 11, (1, 0, 9), (2, 4, 341), (3, 12, 8), (2, 4, 69),
                (3, 28, 0x7923d28))
        hit = s.rule(table, 2, 0x14494f)
        s.check(hit, 0, (1, 0, 0), (2, 1, 66), (1, 0, 8))
        s.check(hit, 13, (2, 2, 11), (3, 11, 0), (3, 12, 1), (2, 4, 174),
                (3, 12, 28), (3, 12, 1))
        s.check(hit, 23, (2, 4, 72), (3, 24, 0x7e63728), (2, 4, 69),
                (3, 28, 0x7923d34), (0, 8, 0))
        s.check(s.rule(table, 3, 0x144a3b), 7, (2, 4, 174), (3, 12, 17), (3, 12, 1))
        clip(clip(start, 393, 13)+32, 392, 1)
        clip(clip(hit+24*8, 390, 13)+32, 391, 3)

    clip(display(0x15229, 4, 3, 1), 398, 1)
    light.field(9, 38, 5, 37, 2, 0)
    light.field(9, 38, 6, 36, 2, 0)
    table = light.table(0, 7, 0x146d93)
    m0, m1, m2, m3 = 0x1476f7, 0x1477c3, 0x14799f, 0x147d9b
    macros = [light.macro(5, i+1, a) for i, a in enumerate((m0, m1, m2, m3, 0x1481f7))]
    light.check(light.rule(table, 1, 0x146df3), 0, (1, 4, 73), (2, 24, 0x7e65234),
                (1, 5, 0), (2, 12, 500))
    light.check(light.rule(table, 5, 0x147573), 0, (1, 39, macros[3]),
                (1, 4, 69), (2, 28, 0x79262d0))
    light.check(light.rule(table, 6, 0x14759f), 0, (1, 0, 0), (2, 1, 4), (3, 11, 6),
                (3, 12, 4), (1, 0, 8), (2, 4, 174), (3, 12, 28), (3, 12, 1),
                (2, 4, 174), (3, 12, 17), (3, 12, 1), (1, 0, 9), (2, 2, 11),
                (3, 11, 5), (3, 12, 0), *((2, 39, macros[j]) for j in (1, 2, 0)),
                (2, 4, 69), (3, 28, 0x79262a0))
    world = ((1, 0, 1), (2, 2, 24), (3, 23, 0x1b5ad8), (3, 1, 75), (4, 12, 30), (1, 0, 8))
    light.check(light.rule(table, 2, 0x1471d7), 0, *world, (2, 39, macros[2]), (2, 39, macros[0]))
    light.check(light.rule(table, 7, 0x147653), 0, *world, (2, 39, macros[4]), (2, 4, 88),
                (3, 12, 1), (2, 4, 69), (3, 28, 0x79262a0))
    light.check(m0, 0, (1, 0, 1), (2, 11, 5), (1, 0, 8))
    light.check(m0, 8, (3, 4, 174), (4, 12, 28), (4, 12, 1), (3, 4, 88),
                (4, 12, 1), (3, 4, 69), (4, 28, 0x79262ac))
    for i in range(4):
        field = (4, 11, i+1)
        light.check(m1, 14*i+3, (1, 0, 0), (2, 1, 49), (3, 11, i+1),
                    (1, 0, 8), (2, 2, 9), (3, 11, 5), (2, 4, 103), (3, 18, i))
        for root, stride in ((m2, 31), (m3, 34)):
            light.check(root, stride*i, (1, 0, 0), (2, 1, 0), (3, 1, 49), field,
                        (3, 2, 24), field, (4, 1, 75), (5, 12, 28), (1, 0, 8))
        clear = ((2, 2, 11), (3, 11, i+1), (3, 0, 13))
        inc = ((2, 2, 11), (3, 11, 6), (3, 2, 0), (4, 11, 6), (4, 12, 1))
        light.check(m2, 31*i+9, (2, 2, 10), (3, 11, 5), *clear, (2, 4, 102), (3, 18, i))
        light.check(m3, 34*i+9, *(inc+clear if i == 3 else clear+inc), (2, 4, 102), (3, 18, i))

    lock, release = light.rule(table, 3, 0x1473d3), light.rule(table, 4, 0x1474b7)
    ray = (3, 23, HERO)
    for root, a, r, value, offset in ((lock, 21, 2, 0, 7), (release, 2, 4, 1, 5)):
        light.check(root, offset, (2, 2, 11), (3, 2, 12), (4, 23, HERO), (4, 11, 16),
                    (3, 12, value))
        light.check(root, 12, (2, 4, 67), ray, (3, 28, intel+12*(a-1)),
                    (2, 4, 68), ray, (3, 28, reflex+12*(r-1)))
    light.check(lock, 0, (1, 0, 0), (2, 1, 69), ray, (3, 28, reflex+36), (1, 0, 8))
    light.check(lock, 18, (2, 2, 24), ray, (3, 4, 72), (4, 24, 0x1aa16c),
                (2, 4, 88), (3, 12, 1), (2, 4, 69), (3, 28, 0x79262b8), (0, 8, 0))
    light.check(release, 0, (1, 0, 0), (2, 2, 24), ray, (3, 1, 106), (1, 0, 8))
    light.check(release, 10, (2, 5, 0), (3, 12, 100))
    light.check(release, 18, (2, 4, 174), (3, 12, 17), (3, 12, 1), (0, 8, 0))
    start = display(0x73fd, 3, 0, 0x80012)
    door.field(8, 26, 0, 0, 9, w(0x15229+12))
    door.field(8, 26, 2, 25, 0, 1)
    dt = door.table(0, 12, 0x1341c7, 5)
    door.check(door.rule(dt, 5, 0x1345c3), 5, (1, 4, 69), (2, 28, 0x7913704))
    dr = door.rule(dt, 6, 0x13460f)
    door.check(dr, 0, (1, 0, 0), (2, 2, 24), (3, 11, 0), (3, 1, 75),
               (4, 12, 28), (1, 0, 8), (2, 0, 0), (3, 11, 2))
    door.check(dr, 15, (3, 2, 11), (4, 11, 2), (4, 12, 0), (3, 5, 1),
               (4, 24, 0x7e575a4), (3, 4, 72), (4, 24, 0x7e57554))
    state = clip(clip(start, 356, 1), 357, 20)
    require(w(state) == w(dr+21*8) and w(clip(state, 358, 1)) == w(dr+19*8), "door order")
    clip(dr+19*8, 359, 20)
    rows = " ".join(f"{uid},interrupteur,STN_SaveSwitch,78,3,3,1,2,3,15" for _, uid, _ in SWITCHES)
    for tag in (5, 7, 13, 15):
        line = (f"WORLD 123 12 12 6 0 {rows} 67,lumiere,JEZ_lumiere,78,3,3,1,2,3,7 "
                f"21,porte,CHR_Porte,206,0,0,1,2,3,{tag}\n").encode()
        require(valid_world(line.split()[2:]) and valid_world(legacy_world(line).split()[2:]),
                "DETAILS relay failed")


def fixture(data, path):
    # Export numeric operands only for the standalone interpreter-boundary test.
    with (path / "bast10_nodes.inc").open("w") as out:
        for name, addr, n in (("hit", 0x14494f, 28), ("lock", 0x1473d3, 27), ("release", 0x1474b7, 22)):
            print(f"static AI_tdstNodeInterpret {name}[]={{", file=out)
            for value, _, depth, kind in struct.iter_unpack("<IHBB", data[addr:addr+8*n]):
                print(f"    {{{depth},{kind},{{.lValue={value}}}}},", file=out)
            print("};", file=out)
    # Exercise the actual generator lease / collider receipts, including the
    # distinct OLD switch path. Stub unrelated encounter and actor services.
    src = (Path(__file__).resolve().parents[1] / "combat/oso_impact.h").read_text(encoding="latin1")
    pieces = [src[src.index("typedef struct {"):src.index("static struct { void *actor; OsoImpact report;")]]
    for fn in ("oso_impact_find", "oso_report_current", "oso_impact_matches", "oso_live_shooter",
               "oso_impact_write", "oso_impact_consume"):
        block, = re.findall(r"^(?:static |int )[^\n;]*\b" + fn + r"\([^;]+?\n\{.*?^\}", src, re.M | re.S)
        pieces.append(block)
    (path / "bast10_impact.inc").write_text("\n".join(pieces)+"\n")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--fixture", type=Path)
    args = cli.parse_args()
    data = read_level(levels(), NAME, {NAME: HASH})
    fix = read_level(levels(), "Fix.sna")
    verify(data, fix)
    for address in (0x136c1, 0x14494f+8, 0x1477c3+8*8, 0x14799f+31*8+3*8,
                    0x147d9b+117*8, 0x14759f+3*8, 0x1476f7+14*8, 0x1473d3+19*8,
                    0x1474b7+11*8, 0x13460f+4*8, 0x13460f+21*8):
        data[address] ^= 1
        try:
            verify(data, fix)
        except ValueError:
            pass
        else:
            raise AssertionError(f"accepted corruption {address:#x}")
        data[address] ^= 1
    if args.fixture:
        fixture(data, args.fixture)
    print("PASS Bast_10: PC inputs, M0..3, I3/4, I5/6 door, display, relay, 11 corruptions")
