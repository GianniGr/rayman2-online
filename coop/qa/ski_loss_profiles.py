"""Verify the installed PC timeout and its distinct handbacks, read-only.

python -B -m qa.ski_loss_profiles
"""
import re
import struct

from qa.ski_profiles import (HERO, PROFILES, WORLD, Script, check, finish_script,
                             fixed_script, image, levels, read_level, require, skier_script)


def calls(data, proc):
    # Include macros and other controllers, not just the two ski actors.
    pattern = re.escape(struct.pack("<I", proc)) + rb"..[\x01-\xff]\x04"
    return [m.start() for m in re.finditer(pattern, data, re.DOTALL)]


def loss_profile(data, profile):
    skier_script(data, profile)
    ski = Script(data, profile.skier, 14, 59, 15)
    snake = Script(data, profile.serpent, 6, 83, 17)
    snake.field(15, 64, 5)
    first = profile.level == "Ski_10"
    site = 0xd7d8f if first else 0xbdcf3
    require(snake.rule(3, 2) + 56 == site and calls(data, 79) == [site]
            and not calls(data, 92), "Unexpected level-local death call")
    check(data, site - 56, (1, 0, 0), (2, 1, 0), (3, 11, 0), (3, 1, 48),
          (4, 11, 15), (4, 12, 10000), (1, 0, 8), (2, 4, 79), (0, 8, 0))

    # I11 sets bit 28 on the serpent via skier DSG0. Serpent I4 rule 4
    # can also enter I6 on an invalid DSG3, so that edge alone proves less.
    check(data, ski.rule(11, 2) + 50*8, (1, 2, 24), (2, 11, 0), (2, 4, 174),
          (3, 12, 28), (3, 12, 1), (1, 2, 11), (2, 2, 12), (3, 23, WORLD),
          (3, 11, 15), (2, 12, 0))
    check(data, snake.rule(4, 4), (1, 0, 0), (2, 1, 1), (3, 1, 2), (4, 1, 49),
          (5, 11, 3), (3, 1, 75), (4, 12, 28), (1, 0, 8), (2, 4, 69),
          (3, 28, snake.target(6)), (0, 8, 0))
    check(data, snake.rule(6, 2), (1, 4, 88), (2, 12, 1), (1, 4, 69),
          (2, 28, snake.target(5)), (0, 8, 0))
    check(data, snake.rule(5) + 13*8, (2, 2, 11), (3, 11, 15), (3, 3, 60),
          (2, 4, 88), (3, 12, 1), (2, 4, 69), (3, 28, snake.target(3)), (0, 8, 0))

    # The route-bit-4 branch disables the timeout before I13 -> I14.
    check(data, snake.macro(5) + 8*8, (1, 0, 0), (2, 1, 109), (3, 11, 8),
          (3, 12, 4), (1, 0, 8), (2, 2, 11), (3, 11, 0), (3, 12, 0),
          (2, 4, 67), (3, 11, 3), (3, 28, ski.target(13)))
    check(data, ski.rule(13, 2) + 32, (1, 4, 69), (2, 28, ski.target(14)))
    require(calls(data, 83) == [profile.swap, ski.rule(11, 2) + 80,
                                ski.rule(14) + 152, ski.macro(14) + 64],
            "Unexpected main actor handback")
    for start, depth, forward, up in ((ski.rule(11, 2) + 27*8, 1, (12, 0xfffffff6), 5),
                                       (ski.rule(14) + 36*8, 2, (12, 0xfffffff6), 0),
                                       (ski.macro(14) + 17*8, 1, (11, 8), 0)):
        check(data, start, (depth, 4, 67), (depth+1, 23, HERO), (depth+1, 28, 0x2280c4c))
        for i, (field, value) in enumerate(((8, (12, 2)), (26, (12, 0)),
                                             (27, forward), (28, (12, up)))):
            check(data, start + (3+5*i)*8, (depth, 2, 11), (depth+1, 2, 12),
                  (depth+2, 23, HERO), (depth+2, 11, field), (depth+1, *value))
    if first:
        finish_script(data)


def verify(base):
    data = read_level(base, "Fix.sna")
    fixed_script(data)
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    check(data, hero.rule(10) + 120*8, (1, 0, 0), (2, 1, 4), (3, 11, 8),
          (3, 12, 2), (1, 0, 8))
    check(data, hero.rule(10) + 134*8, (2, 4, 71), (3, 28, hero.target(3)),
          (3, 28, hero.word(hero.ptr(hero.model + 4)) + 24))
    for start, index, depth, proc in ((hero.rule(15), 68, 3, 92), (hero.rule(15), 74, 3, 79),
                                      (hero.macro(7), 10, 3, 92), (hero.macro(7), 16, 3, 79),
                                      (hero.macro(58), 6, 1, 92)):
        check(data, start + index*8, (depth, 4, proc))
    for profile in PROFILES:
        loss_profile(image(base, profile), profile)


if __name__ == "__main__":
    verify(levels())
    print("Verified PC ski timeout, handbacks, and separate Rayman death sites")
