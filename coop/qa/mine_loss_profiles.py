"""Read-only PC Mine_10 loss-site proof. Run python -B -m qa.mine_loss_profiles."""
from qa.mask_profiles import image, levels
from qa.ski_loss_profiles import calls
from qa.ski_profiles import HERO, WORLD, Script, check, read_level, require


SHIP = (0x47f5, 19, 14, 18, "MIC_NefVolee")
CHECKPOINTS = ((0x86b5, 34, 18, 26, "MIC_CheckPoint"),
               (0x8ee1, 37, 18, 26, "MIC_CheckP_Debut"))
END = (0, 8, 0)


def fixed_loss(fix):
    hero = Script(fix, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    world = Script(fix, (0x13ae4, 3, 2, 2, "global"), 2, 770, 68)
    # External Fix PersoRef values in this level have an eight-byte bias.
    # World.d29 belongs to #3 global, not the level's #18 World controller.
    for script, std, operand in ((hero, 0x2e4, HERO), (world, 0x13ae4, WORLD)):
        require(script.word(script.ptr(std + 12) + 4) + 8 == operand,
                "Unexpected external Fix actor reference")
    world.field(29, 80, 9)
    world.field(42, 144, 21)
    return hero.word(0x2e4 + 12)


def loss_profile(data, ray_wrapper):
    ship = Script(data, SHIP, 8, 87, 20)
    ship.field(10, 86, 2)
    ship.field(17, 72, 5)
    require(ship.word(ship.ptr(ship.model + 12) + 4) == 12 and
            [data[ship.table + i*12 + 8] for i in range(8)] == [2, 2, 2, 2, 1, 2, 2, 1],
            "Unexpected Mine ship rule/macro counts")
    for actor in CHECKPOINTS:
        cp = Script(data, actor, 6, 33, 9)
        cp.field(0, 0, 9)
        require(cp.word(cp.ptr(cp.mem + 8)) == ray_wrapper, "Wrong checkpoint subject")
        check(data, cp.rule(2), (1, 0, 0), (2, 1, 10), (3, 0, 11), (3, 12, 1),
              (3, 11, 0), (1, 0, 8), (2, 2, 11), (3, 2, 12), (4, 23, WORLD),
              (4, 11, 29), (3, 0, 11), (2, 4, 365))

    launch = ship.macro(4, (ship.rule(1, 2) + 21*8, 1))
    check(data, launch, (1, 4, 83), (2, 0, 11), END)
    damage = ship.macro(10, (ship.rule(2, 2) + 8, 1))
    # Collision and collider paths share the timer, increment and lethal edge.
    for cooldown, start, d in ((27, 38, 4), (74, 81, 3)):
        check(data, damage + cooldown*8,
              (d-1, 0, 0), (d, 1, 48), (d+1, 11, 17), (d+1, 12, 2000), (d-1, 0, 8))
        check(data, damage + start*8, (d, 2, 11), (d+1, 11, 17), (d+1, 3, 60),
              (d, 2, 5), (d+1, 11, 10), (d+1, 12, 6), (d, 4, 0), (d+1, 0, 11),
              (d+1, 2, 1), (d+2, 12, 60), (d+2, 11, 10), (d, 0, 0), (d+1, 1, 9),
              (d+2, 11, 10), (d+2, 13, 0x42700000), (d, 0, 8), (d+1, 4, 88),
              (d+2, 12, 1), (d+1, 4, 69), (d+2, 28, ship.target(5)))
    check(data, ship.rule(5) + 41*8, (1, 4, 88), (2, 12, 1), (1, 4, 69),
          (2, 28, ship.target(6)), END)

    loss = ship.rule(6)
    hand = ship.macro(5, (loss + 16, 1))
    require(calls(data, 83) == [launch, hand + 24] == [0x126bb7, 0x126bfb],
            "Unexpected main actor handback")
    check(data, hand, (1, 4, 200), (2, 23, HERO), (2, 9, 0), (1, 4, 83), (2, 23, HERO), END)
    check(data, loss, (1, 5, 0), (2, 12, 1000))
    check(data, loss + 24, (1, 4, 5), (2, 23, HERO), (2, 12, 3), (1, 2, 11),
          (2, 11, 4), (2, 3, 249), (3, 2, 12), (4, 23, WORLD), (4, 11, 42),
          (3, 12, 962), (3, 12, 963), (1, 0, 0), (2, 11, 4), (1, 0, 8),
          (2, 0, 0), (3, 1, 4), (4, 11, 4), (4, 12, 2), (2, 0, 8))
    check(data, loss + 28*8, (2, 0, 9), (3, 0, 0), (4, 3, 248), (5, 2, 12),
          (6, 23, WORLD), (6, 11, 42), (5, 12, 963), (3, 0, 8))
    check(data, loss + 42*8, (3, 0, 9))
    for i, d, key, value in ((22, 3, 963, 0), (36, 4, 963, 0), (43, 4, 962, 0), (49, 4, 963, 1)):
        check(data, loss + i*8, (d, 4, 351), (d+1, 2, 12), (d+2, 23, WORLD),
              (d+2, 11, 42), (d+1, 12, key), (d+1, 12, value))
    check(data, ship.rule(6, 2), (1, 4, 69), (2, 28, ship.target(8)), END)

    death = ship.rule(8)
    require(calls(data, 92) == [death + 8*8] == [0x1263eb] and
            calls(data, 79) == [death + 16*8] == [0x12642b], "Unexpected Mine death site")
    check(data, death, (1, 5, 0), (2, 12, 200), (1, 0, 0), (2, 1, 7), (3, 3, 43),
          (4, 23, HERO), (3, 13, 0), (1, 0, 8), (2, 4, 92), (3, 2, 12),
          (4, 23, WORLD), (4, 11, 29), (3, 2, 12), (4, 23, WORLD), (4, 11, 29),
          (1, 0, 9), (2, 4, 79), END)


def verify(base):
    loss_profile(image(base, "Mine_10"), fixed_loss(read_level(base, "Fix.sna")))


if __name__ == "__main__":
    verify(levels())
    print("Verified PC Mine_10 lethal paths, handback, HP/inventory and delayed death sites")
