"""Verify fixed PC Cask handoffs: python -B -m world.cask_profiles."""
from actors.check_carry import FILES, ITEMS, hero, item
from qa.grapple_script import matches, read_level, require
from qa.mask_profiles import levels
from world.plum_key_profiles import Script


# Per row: StandardGame, UID, instance, dispenser StandardGame/UID/name, d1.
MAPS = {
    "Cask_10": (
        ((0x7ad5, 40, "TonoFin", 0x6c3d, 36, "GeneratorFin", 30000),
         (0x8a7d, 41, "TonoPoto", 0x63c1, 34, "GeneratorPoto", 32000),
         (0x9059, 42, "TonoDebut", 0x68cd, 35, "ZOR_GeneratorDebut", 38000)),
        ((0x9635, 43, "FlammePoto"), (0x9cd1, 44, "FlammeFin"), (0x9f29, 45, "ZOR_FlammeDebut")),
        (0x7119, 37, 18, 25, "GerbeTono")),
    "Cask_30": (
        ((0x50d1, 23, "ZOR_TonoDebut", 0x6c35, 26, "ZOR_GenerTono_Debut", 13000),
         (0x6081, 24, "TonoRepaire", 0x7641, 27, "ZOR_GenerTono_Repaire", 17200),
         (0x665d, 25, "TonoFin", 0x14a35, 70, "ZOR_GenerTono_Fin", 4000)),
         ((0x4591, 20, "Flamme1"), (0x4c29, 21, "Flamme2"), (0x4e7d, 22, "Flamme3")),
         (0x79b5, 28, 17, 22, "GENGerbeTonneau")),
    "Morb_10": (
        ((0x154ad, 71, "XAP_BNT_TonneauFusee_I1", 0x14a99, 70, "XAP_SUN_Tono_Generator_I2", 10000),),
        ((0x2d8ed, 200, "XAP_BNT_EnferDeDante_I1"),), None),
}
# Barrel model base; generator and flame (family, model, I table, I2).
LAYOUT = {
    "Cask_10": (0xbe94f, (17, 24, 0xbc44f, 0xbc597), (20, 29, 0xc12a3, 0xc134b)),
    "Cask_30": (0xe92e7, (16, 21, 0xebc2b, 0xebd73), (14, 19, 0xe8a7b, 0xe8b23)),
    "Morb_10": (0x15ba0b, (26, 34, 0x15b4cb, 0x15b613), (20, 25, 0x14c46f, 0x14c517)),
}
RAY = (23, 0x1a22d8)


def fixed(data):
    hero(data)
    h = Script(data, (0x2e4, 1, 0, 0, "Rayman"))
    for i, offset, kind in ((9, 519, 2), (59, 260, 9), (80, 500, 2)):
        h.field(115, 523, i, offset, kind, 0)
    rule = h.rule(h.table(0, 46, 0x6b2621), 20, 0x6ba021)
    reflex = h.rule(h.table(4, 16, 0x6c1be1), 11, 0x6c29e9)
    exit_body = h.ptr(h.ptr(h.ptr(h.ptr(h.brain+12))+61*8))
    exit_macro = h.macro(65, 62, exit_body)
    matches(data, rule+10*8, (1, 2), (1, 49), (11, 59), (0, 8), (39, exit_macro))
    matches(data, rule+73*8, (2, 11), (11, 9), (12, 19))
    matches(data, reflex+20*8, (0, 0), (1, 49), (11, 59), (0, 8), (2, 24),
            (11, 59), (4, 174), (12, 31), (12, 1))
    matches(data, exit_body+10*8, (0, 0), (1, 49), (11, 59), (0, 8),
            (2, 24), (11, 59), (4, 174), (12, 8), (12, 1), (2, 11), (11, 59), (0, 13))
    return h.word(h.ptr(h.brain)), h.word(h.ptr(h.brain+4))


def entrance(data):
    """Cask_10's metal and wood are separate KillPerso targets."""
    wood = Script(data, (0x47e5, 30, 14, 20, "ZOR_PorteBoisDebut"))
    metal = Script(data, (0x4b4d, 31, 15, 21, "ZOR_SparadrapPorteDebut"))
    p, w = wood.ptr, wood.word
    for pos, name in ((0x4865, b"porte_bois"), (0x488d, b"CEB_porte_bois"),
                      (0x4bd1, b"sparadrap_metal"), (0x4bfd, b"STN_sparadrap_metal")):
        require(data.startswith(name+b"\0", pos), f"Cask_10 WORLD label at {pos:#x}")
    for std in (0x47e5, 0x4b4d):
        require((w(std+16), w(std+20), data[std+40], data[std+41]) == (5, 3, 0, 10),
                "Cask_10 entrance reset")
    # I2 -> M6 -> explosion #11, type 5 and real[0] = 5.
    matches(data, 0xc063b+16*8, (2, 11), (11, 7), (3, 66))
    template = p(0xc063b+19*8)
    std = p(template+4)
    require(w(std+8) == 10 and data.startswith(b"alw_explosion\0", std+80), "Cask explosion")
    brain = p(p(p(template+12)))
    table = p(p(brain))
    effect = p(p(table+36))
    matches(data, effect+105*8, (2, 24), (11, 5), (4, 232), (12, 100), (12, 5),
            (2, 24), (11, 5), (4, 233), (12, 100), (12, 0), (11, 6),
            (2, 24), (11, 5), (4, 234), (12, 100), (12, 0), (13, 0x40a00000))
    mt = metal.table(0, 3, 0xb8b57)
    matches(data, metal.rule(mt, 2, 0xb8bd3)+5*8, (1, 9), (3, 207), (12, 0),
            (13, 0x40a00000), (1, 4), (3, 205), (12, 5), (0, 8),
            (4, 175), (12, 0x8004020), (12, 0x8000000))
    matches(data, metal.rule(mt, 3, 0xb8cd3)+40*8, (4, 139), (0, 11))
    wood.field(1, 4, 0, 0, 9, w(0x4b4d+12))
    dt = wood.table(0, 3, 0xb87d3)
    matches(data, wood.rule(dt, 2, 0xb886f), (0, 3), (2, 24), (11, 0), (1, 75),
            (12, 28), (0, 8), (4, 69), (28, w(p(wood.brain))+24))
    schedule = p(p(dt+28))
    matches(data, schedule+16, (5, 0), (12, 1000))
    matches(data, schedule+13*8, (4, 139), (0, 11))


def verify(level, data, fix):
    first = level == "Cask_10"
    if first:
        entrance(data)
    barrels, flames, spray = MAPS[level]
    base, generator, flame = LAYOUT[level]
    offset = base-0xbe94f
    hi, hr = fix
    for std, uid, name, gs, gid, gen, fuel in barrels:
        types = (11, 35) if uid == 71 else (19, 28) if first else (15, 20)
        b = Script(data, (std, uid, *types, name))
        p, w = b.ptr, b.word
        spec, = (spec for spec in ITEMS if spec[:2] == (level, uid))
        item(data, *spec)
        require((w(std+16), w(std+20), data[std+40]) == (5, 3 if uid in (40, 71) else 2, int(uid != 40)),
                f"#{uid} fixed reset")
        for i, off, kind, value in ((0, 40, 2, 0), (1, 0, 5, fuel), (6, 28, 5, 0)):
            b.field(9, 41, i, off, kind, value)
        it = b.table(0, 9, 0xbe94f+offset)
        rt = b.table(4, 6, 0xbf5c3+offset)
        if uid == 23:
            # The first drop already reaches I6/R5. Only the dispenser
            # takes the I7 detour; both paths land through the same I5.
            b.table(0, 9, it, 1)
            b.table(4, 6, rt, 1)
            drop = b.macro(7, 2, 0xeab37)
            matches(data, b.rule(it, 1, 0xe9363), (39, drop))
            matches(data, 0xeab37, (0, 0), (11, 0), (0, 8))
            matches(data, 0xeab37+15*8, (0, 9), (4, 174), (12, 7), (12, 1),
                    (4, 70), (28, w(p(b.brain+4))+4*12))
            for root, index in ((b.rule(it, 1, 0xe93e7, 2), 3), (b.rule(it, 7, 0xe9c9b, 2), 15)):
                matches(data, root+index*8, (4, 69), (28, w(p(b.brain))+4*12))
            matches(data, b.rule(it, 5, 0xe9b43)+11*8, (4, 69), (28, w(p(b.brain))+5*12))
        g = Script(data, (gs, gid, *generator[:2], gen))
        g.field(2, 16, 0, 0, 9, w(std+12))
        reset = g.rule(g.table(0, 2, generator[2]), 2, generator[3])
        matches(data, reset, (0, 0), (1, 0), (1, 2), (1, 76), (11, 0), (1, 49), (11, 0), (0, 8))
        matches(data, reset+23*8, (4, 68), (11, 0), (28, w(p(b.brain+4))+4*12),
                (4, 67), (11, 0), (28, w(p(b.brain))+6*12))
        matches(data, reset+29*8, (4, 84), (11, 0))
        module = b.macro(7, 4, 0xc0407+offset)
        contact = b.macro(7, 6, 0xc0517+offset)
        detach = b.macro(7, 3, 0xc0263+offset)
        end = b.macro(7, 7, 0xc063b+offset)
        if first:
            matches(data, b.rule(it, 2, 0xbea8f), (0, 0), (1, 1), (1, 2), (1, 29),
                    (1, 48), (11, 6), (12, 2000), (0, 8), (39, end))
        catch = b.rule(rt, 1, 0xbf617+offset)
        matches(data, catch, (39, contact), (39, b.macro(7, 5, 0xc044b+offset)))
        if level in ("Cask_10", "Cask_30"):
            # I2/R1 can still be current after I29 clears Collectable:
            # If2(1), then IfNot(TestCustomBit(8)) -> I4/R2.
            b.check(catch, 2, (1, 0, 2), (2, 12, 1), (1, 0, 8), (2, 0, 1),
                    (3, 1, 75), (4, 12, 8), (2, 0, 8))
            matches(data, catch+18*8, (4, 71), (28, w(p(b.brain))+3*12), (28, w(p(b.brain+4))+12))
        matches(data, 0xc044b+offset+6*8, (1, 15), (0, 11), (12, 1), RAY, (12, 2), (0, 8),
                (2, 11), (2, 12), RAY, (11, 80), (12, 1),
                (2, 11), (2, 12), RAY, (11, 59), (0, 11))
        # R5: If8 (DistanceToPerso(Ray) < 3 AND IsInComport(Me, I6)).
        # The native rule changes to R6; proximity alone never requests a take.
        approach = b.rule(rt, 5, 0xbfd2b+offset)
        b.check(approach, 0, (1, 0, 4), (2, 1, 0), (3, 1, 6), (4, 3, 3),
                (5, *RAY), (4, 13, 0x40400000), (3, 1, 68), (4, 0, 11),
                (4, 28, w(p(b.brain))+5*12), (1, 0, 8), (2, 4, 174),
                (3, 12, 16), (3, 12, 0), (2, 4, 157), (3, 9, 0),
                (2, 4, 70), (3, 28, w(p(b.brain+4))+5*12), (0, 8, 0))
        matches(data, b.rule(rt, 6, 0xbfdcb+offset)+24, (39, contact))
        take = b.rule(rt, 6, 0xbfdf7+offset, 2)
        require((p(take+96), p(take+104)) == (it+36, rt+12), "take I4/R2")
        throw = b.rule(rt, 2, 0xbf783+offset)
        matches(data, throw, (0, 0), (1, 75), (12, 8))
        matches(data, throw+10*8, (4, 433), (2, 24), RAY, (3, 163))
        matches(data, throw+40*8, (0, 0), (1, 0), (1, 0), (1, 5), (2, 12), RAY, (11, 9))
        matches(data, throw+73*8, (0, 9), (2, 11), (11, 7), (0, 11))
        matches(data, throw+90*8, (4, 176), (11, 5), (2, 11), (11, 6), (3, 60))
        matches(data, throw+103*8, (5, 0), (12, 1), (4, 337), (12, 0), (4, 71))
        require((p(throw+108*8),p(throw+109*8)) == (it+12, rt), "ordinary I2/R1")
        launch = b.rule(it, 4, 0xbed13+offset)
        matches(data, launch, (39, module), (0, 0), (1, 66), (0, 8), (0, 0), (1, 5),
                (2, 12), RAY, (11, 9), (12, 8), (0, 8), (0, 0), (1, 4), (3, 205), (12, 3), (0, 8), (4, 115))
        matches(data, launch+97*8, (0, 0), (1, 50), (3, 114), (11, 2), (12, 0), (0, 8),
                (2, 24), RAY, (4, 161))
        b.check(launch, 112, (5, 5, 0), (6, 12, 1), (5, 2, 11), (6, 11, 8), (6, 12, 1),
                (4, 0, 9), (5, 2, 11), (6, 11, 8), (6, 12, 0), (4, 4, 68))
        matches(data, launch+121*8, (4, 68), RAY, (28, hr+10*12), (4, 67), RAY, (28, hi+19*12),
                (2, 24), RAY, (4, 72), (24, 0x1a7400), (2, 11), (2, 12), RAY, (11, 26),
                (12, 0), (2, 11), (11, 6), (11, 1))
        require((p(launch+142*8), p(launch+143*8)) == (it+24, rt+24), "I3/R3")
        flight = p(p(it+28))
        require(flight == 0xbeb27+offset and not data[it+32], "I3 schedule")
        matches(data, flight, (2, 6), (11, 6), (3, 62), (0, 0), (1, 75), (12, 8), (0, 8),
                (4, 178), (13, 0xc1a00000), (0, 9), (39, module))
        matches(data, flight+20*8, (2, 24), RAY, (4, 72))
        matches(data, flight+43*8, (0, 2), (1, 6), (11, 6), (13, 0), (0, 8), (0, 0),
                (1, 75), (12, 8), (0, 8), (39, end), (0, 9), (39, detach), (39, end))
        matches(data, 0xc0263+offset+43*8, (4, 68), RAY, (28, hr+12), (4, 67), RAY, (28, hi+9*12))
        impact = b.rule(rt, 3, 0xbfb07+offset)
        matches(data, impact+4*8, (1, 75), (12, 31), (0, 8), (0, 1), (1, 75), (12, 8),
                (0, 8), (2, 24), RAY, (4, 171))
        for j, proc in ((23, 232), (48, 233), (54, 234)):
            matches(data, impact+j*8, (2, 24), RAY, (4, proc), (12, 10))
        matches(data, impact+65*8, (39, end))
        matches(data, 0xc063b+offset+61*8, (4, 85), (0, 11))
    for std, uid, name in flames:
        f = Script(data, (std, uid, *flame[:2], name))
        obj = p(p(std+12)+4)
        bits, radius = ((0x201000, 50) if uid == 200 else (0x6c1000, 40) if uid == 45
                        else (0x201000, 70) if first else (0x1000, 70))
        require(w(std+36) == w(std+44) == bits and data[std+40:std+44] == bytes((0, 10, radius, radius+10))
                and not w(obj+8) and w(obj+20) and not w(f.mind+8) and w(p(obj+32))
                and (uid != 200 or (p(obj+20) == 0x2d969 and p(p(obj+32)) == 0x44898)),
                f"#{uid} unseen flame")
        init = f.rule(f.table(0, 2, flame[2]), 1, flame[2]+36)
        matches(data, init+16, (4, 174), (12, 17), (1, 2), (11, 0), (4, 341), (12, 4))
        require(p(init+13*8) == flame[2]+12, f"#{uid} flame I2")
        # Flame lists have a current buffer only, unlike the barrel.
        mem = p(f.mind+12)
        schema = p(p(mem))
        d2 = p(schema+4)+32
        require(schema==p(f.brain+8) and not w(mem+4) and
                (data[schema+12], w(schema+8), w(d2), w(d2+4), w(d2+8), w(p(mem+8)+8))
                == (3, 13, 8, 9, 0, 0), "flame list recipient")
        fire = f.rule(f.table(0, 2, flame[2]), 2, flame[3])
        matches(data, fire, (0, 0), (1, 49), (2, 12), RAY, (11, 59), (0, 8), (0, 0),
                (1, 6), (3, 3), (2, 12), RAY, (11, 59), (13, 0x3fe66666))
        matches(data, fire+24*8, (2, 11), (11, 2), (3, 50), (11, 1), (12, 0),
                (0, 0), (1, 49), (11, 2), (0, 8), (2, 24), (11, 2), (4, 232), (12, 20),
                (12, 3), (2, 24), (11, 2), (4, 233), (12, 20), (12, 0), (16, 0), (13, 0),
                (13, 0), (13, 0x41200000), (2, 24), (11, 2), (4, 234), (12, 20), (12, 0), (13, 0x40400000))
    if spray is None:
        return
    s = Script(data, spray)
    s.field(5, 28, 1, 4, 7, 0x42200000 if first else 0x41a00000)
    s.field(5, 28, 4, 24, 9, 0)
    table = s.table(0, 3, 0xbcc97 if first else 0xec2bf)
    follow = s.rule(table, 2, 0xbcd9b if first else 0xec3c3)
    for j in (3, 56, 92, 117, 128, 144):
        matches(data, follow+j*8, RAY)
    matches(data, follow+128*8, RAY, (11, 9), (12, 19))
    matches(data, follow+141*8, (2, 11), (11, 4), (2, 12), RAY, (11, 59))
    matches(data, follow+151*8, (11, 4), (11, 6), (13, 0x44480000), (0, 8), (2, 6))
    matches(data, follow+159*8, (11, 4), (11, 6), (12, 800), (0, 9), (2, 11))
    matches(data, follow+167*8, (11, 4), (11, 6), (12, 0))
    hit = s.rule(table, 3, 0xbd327 if first else 0xec94f)
    matches(data, hit+1*8, (2, 24), RAY, (4, 157), (11, 3),
            (2, 24), RAY, (4, 232), (12, 255), (12, 51),
            (2, 24), RAY, (4, 234), (12, 255), (12, 0), (13, 0x40a00000),
            (2, 24), RAY, (4, 233), (12, 255), (12, 1))


if __name__ == "__main__":
    root = levels()
    fix = fixed(read_level(root, "Fix.sna"))
    for name in MAPS:
        verify(name, read_level(root, f"{name}/{name}.sna", FILES), fix)
        print("PASS", name, "dispensers, barrels, flames, native waits, R3 and M2/M6",
              "and gerbe" if MAPS[name][2] else "")
