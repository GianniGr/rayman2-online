"""Read-only PC ship/seat script checks: python -B -m qa.mine_ride_profiles.

The checks pin the native handoffs and input sites, not a played rescue.
Behavior and rule numbers are one-based; macro and DSG indices are zero-based.
"""
from qa.grapple_script import read_level, require
from qa.mask_profiles import image, levels
from qa.ski_loss_profiles import calls
from qa.ski_profiles import HERO, WORLD, Script, check


SHIP = (0x47f5, 19, 14, 18, "MIC_NefVolee")
DOCKS = ((0x6761, 23, 16, 22, "MIC_Quai_Debut"),
         (0x73d9, 25, 16, 22, "MIC_Quai_2"),
         (0x75b9, 26, 16, 22, "MIC_Quai_3"),
         (0x7799, 27, 16, 22, "MIC_Quai_4"))
TURN = (0x84a5, 33, 16, 25, "MIC_Testnef")
FIRE = 0x199134


def fixed_script(data):
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    hero.field(9, 519, 2)
    # External Perso and button references have an eight-byte Fix bias.
    require(hero.word(0x61d2a3) == HERO - 8 and
            hero.ptr(hero.ptr(0x61d2a3) + 4) == 0x2e4 and
            hero.target(11) == 0x2280c58 and
            hero.word(hero.ptr(hero.model + 4)) + 12 == 0x22901ac,
            "Wrong fixed hero or I11/R2 binding")
    check(data, hero.rule(11), (1, 0, 0), (2, 1, 5), (3, 11, 9), (3, 12, 100), (1, 0, 8))
    check(data, hero.rule(11) + 9*8, (2, 4, 70), (3, 28, 0x22901ac),
          (2, 2, 11), (3, 11, 9), (3, 12, 100))
    check(data, 0x6b495d, (3, 14, FIRE - 8))
    entry = hero.ptr(0x6b495d)
    keys = hero.ptr(entry + 4)
    require(entry == 0x6afd82 and hero.word(entry) >= 4 and
            hero.word(keys + 16) & 255 == 6 and hero.word(keys + 24) == 0x39,
            "Mine fire must use the Space entry")


def automatic(data, ship):
    # The controllers write bit 28/29 before I2r1 can switch behavior.
    for actor in (*DOCKS, TURN):
        turn = actor == TURN
        schema = (2, 8, 2) if turn else (7, 70, 17)
        ctrl = Script(data, actor, *schema)
        ctrl.field(0, 0, 9)
        if not turn:
            ctrl.field(4, 16, 7)
        for slot in (4, 8):
            buf = ctrl.ptr(ctrl.mem + slot)
            require(ctrl.word(buf) == ship.word(SHIP[0] + 12), "Wrong ship wrapper in DSG0")
            if not turn:
                require(ctrl.word(buf + 16) == 0x420c0000, "Wrong dock capture radius")
        if turn:
            check(data, ctrl.rule(2) + 17*8, (6, 35, ship.model_address), (6, 11, 0),
                  (5, 11, 11), (4, 12, 4))
            check(data, ctrl.rule(2) + 36*8, (3, 2, 24), (4, 11, 0), (4, 4, 174),
                  (5, 12, 29), (5, 12, 1))
        else:
            check(data, ctrl.rule(2) + 2*8, (2, 1, 6), (3, 11, 15), (3, 11, 4),
                  (1, 0, 8), (2, 2, 24), (3, 11, 0), (3, 4, 174), (4, 12, 28),
                  (4, 12, 1), (2, 2, 11), (3, 2, 12), (4, 2, 25),
                  (5, 35, ship.model_address), (5, 11, 0), (4, 11, 3), (3, 0, 11))
    for bit, gate, edge, target in ((28, 6, 25, 3), (29, 28, 59, 7)):
        check(data, ship.rule(2) + gate*8, (3, 1, 75), (4, 12, bit), (2, 0, 8))
        check(data, ship.rule(2) + edge*8, (3, 4, 69), (4, 28, ship.target(target)))
    check(data, ship.rule(3) + 41*8, (2, 4, 174), (3, 12, 28), (3, 12, 0))
    check(data, ship.rule(3) + 48*8, (2, 4, 69), (3, 28, ship.target(4)))
    check(data, ship.rule(4) + 3*8, (2, 1, 75), (3, 12, 28), (1, 0, 8),
          (2, 4, 174), (3, 12, 28), (3, 12, 0))
    check(data, ship.rule(4) + 17*8, (2, 2, 9), (3, 11, 11))
    check(data, ship.rule(7) + 21*8, (2, 4, 174), (3, 12, 29), (3, 12, 0))
    for behavior, edge in ((4, 23), (7, 37)):
        check(data, ship.rule(behavior) + edge*8, (2, 4, 69), (3, 28, ship.target(2)))


def ship_script(data):
    s = Script(data, SHIP, 8, 87, 20)
    require(s.word(SHIP[0] + 12) == 0x7b1e2e0 and
            s.word(s.ptr(SHIP[0] + 12) + 4) == 0x7e545bc and
            not s.word(s.model + 4) and s.word(s.ptr(s.model + 12) + 4) == 12 and
            data[s.table + 8] == data[s.table + 5*12 + 8] == 2,
            "Wrong Mine ship, reflex, macros or swap rule count")
    for field in ((0, 0, 7), (1, 4, 7), (2, 8, 8), (3, 12, 9), (4, 16, 5),
                  (9, 36, 7), (10, 86, 2), (11, 85, 2), (17, 72, 5)):
        s.field(*field)
    for slot in (4, 8):
        buf = s.ptr(s.mem + slot)
        require(s.word(buf) == 0x41c80000 and s.word(buf + 4) == 0x40800000 and
                data[buf + 85:buf + 87] == b"\0\x06", "Wrong initial speed or ship counters")

    start = s.rule(1, 2)
    check(data, start + 3*8, (1, 2, 11), (2, 2, 12), (3, 23, HERO), (3, 11, 9),
          (2, 12, 9), (1, 4, 68), (2, 23, HERO), (2, 28, 0x22901ac),
          (1, 4, 67), (2, 23, HERO), (2, 28, 0x2280c58), (1, 5, 0), (2, 12, 1),
          (1, 2, 24), (2, 23, HERO), (2, 4, 174), (3, 12, 17), (3, 12, 1))
    board = s.macro(4, (start + 21*8, 1))
    check(data, board, (1, 4, 83), (2, 0, 11), (0, 8, 0))
    check(data, start + 22*8, (1, 4, 0), (2, 0, 11), (2, 12, 60),
          (1, 4, 6), (2, 0, 11), (2, 12, 60), (1, 2, 11), (2, 11, 10), (2, 12, 0))
    check(data, start + 120*8, (1, 4, 69), (2, 28, s.target(2)))
    automatic(data, s)

    flight = s.macro(3, (s.rule(2, 2) + 16, 1))
    check(data, flight, (1, 0, 2), (2, 12, 1), (1, 0, 8), (2, 0, 0), (3, 1, 0),
          (4, 1, 44), (5, 14, FIRE), (4, 1, 48), (5, 11, 4), (5, 12, 300), (2, 0, 8))
    check(data, flight + 49*8, (2, 2, 24), (3, 23, 0x1b4e54), (3, 4, 346))
    for at, field in ((69, 13), (80, 12)):
        check(data, flight + at*8, (5, 9, field))
    check(data, flight + 159*8, (1, 4, 178), (2, 2, 4), (3, 11, 0))

    damage = s.macro(10, (s.rule(2, 2) + 8, 1))
    for at, h in ((41, 4), (84, 3)):
        check(data, damage + at*8, (h, 2, 5), (h+1, 11, 10), (h+1, 12, 6),
              (h, 4, 0), (h+1, 0, 11), (h+1, 2, 1), (h+2, 12, 60), (h+2, 11, 10),
              (h, 0, 0), (h+1, 1, 9), (h+2, 11, 10), (h+2, 13, 0x42700000))
        check(data, damage + (at+15)*8, (h+1, 4, 69), (h+2, 28, s.target(5)))
    check(data, s.rule(5) + 43*8, (1, 4, 69), (2, 28, s.target(6)))
    check(data, s.rule(6), (1, 5, 0), (2, 12, 1000))
    back = s.macro(5, (s.rule(6) + 16, 1))
    check(data, back, (1, 4, 200), (2, 23, HERO), (2, 9, 0), (1, 4, 83), (2, 23, HERO))
    require(calls(data, 83) == [board, back + 24], "Unexpected Mine main actor swap")
    check(data, s.rule(6) + 24, (1, 4, 5), (2, 23, HERO), (2, 12, 3))
    check(data, s.rule(6, 2), (1, 4, 69), (2, 28, s.target(8)))
    check(data, s.rule(8), (1, 5, 0), (2, 12, 200), (1, 0, 0), (2, 1, 7),
          (3, 3, 43), (4, 23, HERO), (3, 13, 0), (1, 0, 8), (2, 4, 92),
          (3, 2, 12), (4, 23, WORLD), (4, 11, 29), (3, 2, 12), (4, 23, WORLD),
          (4, 11, 29), (1, 0, 9), (2, 4, 79))


def verify(base):
    fixed_script(read_level(base, "Fix.sna"))
    ship_script(image(base, "Mine_10"))


if __name__ == "__main__":
    verify(levels())
    print("Verified PC Mine_10 ship, main swaps, controls, docks, automatic turn and loss handback")
