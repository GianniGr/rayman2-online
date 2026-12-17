"""Verify the fixed Water_10 dispenser and breakables: python -B -m world.water_barrel_profiles."""
from actors.check_carry import FILES, hero
from qa.grapple_script import matches, read_level, require
from qa.mask_profiles import levels
from world.plum_key_profiles import Script


ACTORS = (
    (0x4385, 20, 2, 19, "World"),
    (0x9b7d, 30, 21, 27, "STH_STN_sparadrap_metal_I4"),
    (0x9f55, 31, 22, 28, "STH_CEB_porte_bois_a_peter"),
    (0xa331, 32, 23, 29, "STH_SUN_Tono_Generator_I1"),
    (0xaeb5, 33, 11, 30, "STH_BNT_TonneauFusee_I1"),
    (0xb9b5, 35, 22, 28, "STH_CEB_porte_bois_I3"),
    (0xbc0d, 36, 21, 27, "STH_STN_sparadrap_metal_I5"),
    (0x1e9b1, 106, 14, 49, "DS1_GEN_PTC_CodeActif_Tono"),
    (0x1ebd5, 107, 14, 47, "DS1_GEN_PTC_Action_Tono"),
)


def verify(data):
    a = {row[1]: Script(data, row) for row in ACTORS}
    b = a[33]
    p, w = b.ptr, b.word
    link = {uid: w(std+12) for std, uid, *_ in ACTORS}
    for pos, name in ((0x18a9, b"tonneau_boum"), (0xaf39, b"BNT_TonneauFusee"),
                      (0x9c05, b"sparadrap_metal"), (0x9c31, b"STN_sparadrap_metal"),
                      (0x9fdd, b"porte_bois"), (0xa005, b"CEB_porte_bois")):
        require(data.startswith(name+b"\0", pos), f"unexpected WORLD name at {pos:#x}")
    for std, uid, *_ in ACTORS:
        if uid in (30, 31, 33, 35, 36):
            require((w(std+16), w(std+20), data[std+40], data[std+41]) ==
                    (5, 2 if uid == 33 else 3, int(uid == 33), 10), f"#{uid}: reset/platform")
    # #32 starts NoAI. The code/action pair owns its enable, not pickup.
    require(w(0xa331+36) == w(0xa331+44) == 1 << 16, "generator NoAI")
    pad, action, gen = a[106], a[107], a[32]
    # PC current and reset images of CodeActif differ, including d2.
    mem = p(pad.mind+12)
    field = p(p(p(mem))+4)+2*16
    require((w(field), w(field+4), w(p(mem+4)+812), w(p(mem+8)+812)) == (812, 5, 5, 1),
            "CodeActif d2")
    for i, off, kind, value in ((4, 1024, 5, 0),
                                (6, 1032, 9, link[107]), (7, 1036, 5, 10)):
        pad.field(9, 3044, i, off, kind, value)
    for i, off, kind, value in ((0, 0, 5, 10), (1, 4, 9, link[32]), (2, 8, 5, 17),
                                (3, 39, 0, 0), (12, 28, 5, 0)):
        action.field(13, 40, i, off, kind, value)
    matches(data, pad.rule(pad.table(0, 2, 0x12841f), 2, 0x1284ab),
            (0, 0), (1, 4), (11, 2), (11, 4), (0, 8), (2, 5), (2, 12), (2, 25),
            (35, 0x7934c80), (11, 6), (11, 12), (11, 7), (2, 24), (11, 6),
            (4, 174), (12, 17), (12, 0))
    matches(data, action.rule(action.table(0, 1, 0x126477), 1, 0x126493),
            (0, 0), (1, 9), (11, 12), (11, 0), (0, 8), (0, 0), (11, 2),
            (0, 8), (2, 24), (11, 1), (4, 174), (11, 2), (11, 3))
    gen.field(2, 16, 0, 0, 9, link[33])
    b.field(9, 41, 0, 40, 2, 0)
    it, rt = b.table(0, 9, 0x10847b), b.table(4, 6, 0x1090ef)
    reset = gen.rule(gen.table(0, 2, 0x107f3b), 2, 0x108083)
    matches(data, reset, (0, 0), (1, 0), (1, 2), (1, 76), (11, 0), (1, 49), (11, 0),
            (0, 8), (4, 200), (11, 0), (11, 1))
    matches(data, reset+23*8, (4, 68), (11, 0), (28, 0x7917aa4), (4, 67), (11, 0),
            (28, 0x7916e48), (4, 84), (11, 0))
    require(p(reset+25*8) == rt+4*12 and p(reset+28*8) == it+6*12, "reset R5 then I7")

    ray, me = (23, 0x1a22d8), (0, 11)
    matches(data, b.rule(it, 5, 0x108cd7)+11*8, (4, 69), (28, 0x7916e3c))
    matches(data, b.rule(rt, 5, 0x109857)+16, (1, 6), (3, 3), ray, (13, 0x40400000),
            (1, 68), me, (28, 0x7916e3c))
    matches(data, 0x109857+15*8, (4, 70), (28, 0x7917ab0))
    touch = b.macro(7, 6, 0x10a043)
    matches(data, b.rule(rt, 6, 0x1098f7)+24, (39, touch))
    matches(data, 0x10a043+6*8, (1, 15), me, (12, 1), ray, (12, 1), (1, 2),
            (2, 24), ray, (1, 104), me, (0, 8), (2, 11), (2, 12), ray, (11, 80),
            (12, 2), (2, 11), (2, 12), ray, (11, 59), me, (0, 9), (2, 11), (2, 12),
            ray, (11, 80), (12, 0))
    take = b.rule(rt, 6, 0x109923, 2)
    matches(data, take+24, (0, 1), (1, 75), (12, 8))
    require(p(take+12*8) == it+3*12 and p(take+13*8) == rt+12, "take I4/R2")
    matches(data, b.rule(it, 4, 0x10883f), (39, b.macro(7, 4, 0x109f33)))
    matches(data, 0x109f33, (4, 158), ray, (18, 14))
    throw = b.rule(rt, 2, 0x1092af)
    matches(data, throw, (0, 0), (1, 75), (12, 8))
    matches(data, throw+80, (4, 433), (2, 24), ray, (3, 163), (2, 11), (11, 5),
            (3, 52), (3, 206), (12, 0))
    matches(data, throw+50*8, (1, 6), (2, 24), ray, (3, 3), (11, 7), (13, 0x41f00000))
    matches(data, throw+90*8, (4, 176), (11, 5), (2, 11), (11, 6), (3, 60))
    matches(data, throw+107*8, (4, 71), (28, 0x7916e0c), (28, 0x7917a74))
    blast = b.macro(7, 7, 0x10a167)
    matches(data, b.rule(it, 2, 0x1085bb), (0, 0), (1, 1), (1, 2), (1, 29), (1, 48),
            (11, 6), (12, 2000), (0, 8), (39, blast))
    matches(data, 0x10a167+16*8, (2, 11), (11, 7), (3, 66), (23, 0x7e505c8), (9, 0),
            (0, 0), (1, 57), (11, 7), (0, 8), (2, 11), (2, 12), (2, 25),
            (35, 0x7901608), (11, 7), (11, 1), (12, 1))
    matches(data, 0x10a167+61*8, (4, 85), me)
    template = p(0x10a167+19*8)
    std = p(template+4)
    require(w(std+8) == 11 and data.startswith(b"alw_explosion\0", std+80), "effect #12")
    brain = p(p(p(template+12)))
    table = p(p(brain))
    effect = p(p(table+36))
    matches(data, p(p(table))+12*8, (0, 0), (11, 1), (0, 8), (2, 11), (11, 3), (3, 60))
    matches(data, effect, (0, 1), (1, 48), (11, 3), (12, 500), (0, 8))
    matches(data, effect+105*8, (2, 24), (11, 5), (4, 232), (12, 100), (12, 5),
            (2, 24), (11, 5), (4, 233), (12, 100), (12, 0), (11, 6),
            (2, 24), (11, 5), (4, 234), (12, 100), (12, 0), (13, 0x40a00000))
    for metal, wood in ((30, 31), (36, 35)):
        m, door = a[metal], a[wood]
        door.field(1, 4, 0, 0, 9, link[metal])
        mt = m.table(0, 3, 0x107693)
        matches(data, m.rule(mt, 2, 0x10770f)+5*8, (1, 9), (3, 207), (12, 0),
                (13, 0x40a00000), (1, 4), (3, 205), (12, 5), (0, 8),
                (4, 175), (12, 0x8004020), (12, 0x8000000))
        matches(data, m.rule(mt, 3, 0x10780f)+40*8, (4, 139), me)
        dt = door.table(0, 3, 0x107ba7)
        matches(data, door.rule(dt, 2, 0x107c43), (0, 3), (2, 24), (11, 0),
                (1, 75), (12, 28), (0, 8), (4, 69), (28, 0x7916544))
        schedule = p(p(dt+24+4))
        matches(data, schedule+16, (5, 0), (12, 1000))
        matches(data, schedule+13*8, (4, 139), me)
    world = a[20]
    matches(data, world.rule(world.table(0, 2, 0xfb7db), 2, 0xfb973), (0, 0), (1, 0),
            (1, 2), (1, 49), (23, a[31].obj), (1, 2), (1, 49), (23, a[35].obj),
            (0, 8), (0, 0), (1, 49), (23, b.obj), (0, 8), (4, 139), (23, b.obj),
            (4, 139), me)


if __name__ == "__main__":
    root = levels()
    hero(read_level(root, "Fix.sna"))
    verify(read_level(root, "Water_10/Water_10.sna", FILES))
    print("PASS Water_10 PC: #106/107 -> #32/33 -> effect #12; #30/31, #36/35; World #20")
