"""Read-only PC ski script checks: python -B -m qa.ski_profiles.

Checks the installed scripts, not the reachability of a mount or an exit.
All behavior numbers are one-based; macro and DSG indices are zero-based.
"""
from dataclasses import dataclass
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind


@dataclass(frozen=True)
class Ski:
    level: str
    digest: str
    skier: tuple
    serpent: tuple
    swap: int


PROFILES = (
    Ski("Ski_10", "36bcc4da76713cbe69f79f7626032490f97c5c11163405fbdcc4bdee193cf6d4",
        (0x42e9, 27, 14, 18, "MIC_Ski_Rayman"), (0x2721, 21, 12, 15, "MIC_Ski_Serpent"), 0xdb25b),
    Ski("Ski_60", "09428e6ac19d28bded987b6f823501d62cbc2372e8cad36ca1e32f727d099a7f",
        (0x8561, 36, 20, 26, "MIC_Ski_Rayman"), (0x9945, 37, 21, 27, "MIC_Ski_Serpent"), 0xbab23),
)


def image(base, profile):
    name = f"{profile.level}/{profile.level}.sna"
    return read_level(base, name, {name: profile.digest})


def node(data, at):
    value, _, depth, tag = struct.unpack_from("<IHBB", data, at)
    return depth, tag, value


def check(data, at, *expected):
    for i, token in enumerate(expected):
        pos = at + 8*i
        require(node(data, pos) == token, f"Unexpected ski script node at {pos:#x}")


class Script:
    def __init__(self, data, actor, behaviors, size, count):
        self.data = data
        w, ptr = self.word, self.ptr = cage_readers(data)
        m = mind(data, ptr, actor)
        self.model_address = w(m)
        self.model = ptr(m)
        self.intel = ptr(self.model)
        self.table = ptr(self.intel)
        self.mem = ptr(m + 12)
        schema = ptr(ptr(self.mem))
        self.fields = ptr(schema + 4)
        require(w(self.intel + 4) == behaviors and w(schema + 8) == size and
                data[schema + 12] == count, f"Unexpected {actor[-1]} schema")

    def field(self, index, offset, kind):
        require(struct.unpack_from("<II", self.data, self.fields + 16*index) == (offset, kind),
                f"Unexpected DSG{index} layout")

    def rule(self, behavior, index=1):
        entry = self.table + 12*(behavior - 1)
        require(0 < index <= self.data[entry + 8], "Missing rule")
        return self.ptr(self.ptr(entry) + 4*(index - 1))

    def target(self, behavior):
        return self.word(self.intel) + 12*(behavior - 1)

    def macro(self, index, *calls):
        macros = self.ptr(self.model + 12)
        require(index < self.word(macros + 4), "Missing macro")
        for at, depth in calls:
            check(self.data, at, (depth, 39, self.word(macros) + 8*index))
        return self.ptr(self.ptr(self.ptr(macros) + 8*index))


HERO = 0x1a22d8
WORLD = 0x1b5ad8
JUMP = 0x19911c
PULL = 0x199164
FINISH = (0xab91, 41, 19, 25, "MIC_FinDeMap")


def fixed_script(data):
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    hero.field(8, 28, 5)
    hero.field(9, 519, 2)
    # This map's external Fix operands have an eight-byte address bias.
    # The behavior operands, unlike actor and IPT references, are unbiased.
    require(hero.word(0x61d2a3) == HERO - 8 and hero.ptr(0x61d2a3) == 0x18c and
            hero.ptr(0x18c + 4) == 0x2e4 and
            hero.target(10) == 0x2280c4c and
            hero.word(hero.ptr(hero.model + 4)) + 12 == 0x22901ac,
            "Wrong Rayman intelligence/reflex binding")
    enter = hero.rule(10)
    check(data, enter + 332*8, (1, 0, 0), (2, 1, 4), (3, 11, 8), (3, 12, 9), (1, 0, 8))
    check(data, enter + 343*8, (2, 2, 11), (3, 11, 9), (3, 12, 100),
          (2, 4, 71), (3, 28, hero.target(11)), (3, 28, 0x22901ac))
    hold = hero.rule(11)
    check(data, hold, (1, 0, 0), (2, 1, 5), (3, 11, 9), (3, 12, 100), (1, 0, 8))
    check(data, hold + 9*8, (2, 4, 70), (3, 28, 0x22901ac),
          (2, 2, 11), (3, 11, 9), (3, 12, 100))
    for ref, entry, operand, scan in ((0x6b3239, 0x6afd6a, JUMP, 0x1e),
                                      (0x6b31d1, 0x6afdb2, PULL, 0x1d)):
        # Cross-check an actual reference into the Fix entry array.
        require(hero.word(ref) == operand - 8 and hero.ptr(ref) == entry, "Wrong IPT reference")
        keys = hero.ptr(entry + 4)
        require(hero.word(entry) >= 4 and hero.word(keys + 16) & 255 == 6 and
                hero.word(keys + 24) == scan, "Wrong ski action binding")


def serpent_script(data, profile, skier):
    snake = Script(data, profile.serpent, 6, 83, 17)
    snake.field(0, 82, 0)
    snake.field(3, 4, 9)
    for slot in (4, 8):
        buf = snake.ptr(snake.mem + slot)
        require(data[buf + 82] == int(profile.level == "Ski_60") and
                snake.word(buf + 4) == snake.word(profile.skier[0] + 12),
                "Wrong auto-start or serpent-to-skier link")
    check(data, snake.rule(1) + 24, (1, 0, 0), (2, 11, 0), (1, 0, 8))
    check(data, snake.rule(1) + 11*8, (2, 4, 69), (3, 28, snake.target(2)))
    check(data, snake.rule(1, 2) + 16, (1, 4, 69), (2, 28, snake.target(3)))
    gate = snake.rule(3)
    # If4 HitByCollider && SeePerso(Rayman); then Z > me.Z + 1 and
    # Rayman.DistanceYToPerso(me) > 2. Neither operand is MainActor.
    check(data, gate + 5*8, (1, 0, 3), (2, 1, 0), (3, 1, 66), (3, 1, 54),
          (4, 23, HERO), (1, 0, 8), (2, 2, 11), (3, 11, 11), (3, 2, 24),
          (4, 23, HERO), (4, 3, 0), (2, 0, 0), (3, 1, 0), (4, 1, 7),
          (5, 2, 15), (6, 11, 11), (5, 2, 0), (6, 2, 15), (7, 9, 0),
          (6, 12, 1), (4, 1, 7), (5, 2, 24), (6, 23, HERO), (6, 3, 5),
          (7, 0, 11), (5, 13, 0x40000000), (2, 0, 8))
    check(data, gate + 70*8, (3, 4, 69), (4, 28, snake.target(2)))
    # The I2 path setup can fail. The edge alone does not establish links.
    launch = snake.macro(3, (snake.rule(2) + 11*8, 2))
    check(data, launch, (1, 2, 11), (2, 2, 12), (3, 23, HERO), (3, 11, 8),
          (2, 12, 9), (1, 4, 68), (2, 23, HERO), (2, 28, 0x22901ac),
          (1, 4, 67), (2, 23, HERO), (2, 28, 0x2280c4c),
          (1, 2, 24), (2, 11, 3), (2, 4, 175), (3, 12, 0x1a000), (3, 12, 0))
    check(data, launch + 29*8, (1, 4, 67), (2, 11, 3), (2, 28, skier.target(1)))
    check(data, launch + 44*8, (1, 2, 11), (2, 2, 12), (3, 2, 25),
          (4, 35, skier.model_address),
          (4, 11, 3), (3, 11, 0), (2, 0, 11))
    check(data, snake.rule(2, 2) + 18*8, (1, 4, 69), (2, 28, snake.target(4)))


def skier_script(data, profile):
    s = Script(data, profile.skier, 14, 59, 15)
    s.field(0, 0, 9)
    serpent_script(data, profile, s)
    require(s.rule(1) + 48 == profile.swap, "Wrong swap site")
    check(data, profile.swap, (1, 4, 83), (2, 0, 11), (1, 2, 11), (2, 2, 12),
          (3, 23, WORLD), (3, 11, 15), (2, 12, 1))
    check(data, s.rule(1, 3) + 16, (1, 4, 69), (2, 28, s.target(2)))
    check(data, s.rule(2) + 12*8, (2, 4, 69), (3, 28, s.target(3)))
    check(data, s.rule(3) + 11*8, (2, 4, 69), (3, 28, s.target(10)))
    check(data, s.macro(15, (s.rule(1, 2) + 48, 1)), (1, 4, 0), (2, 0, 11),
          (2, 3, 43), (3, 23, HERO), (1, 4, 6), (2, 0, 11), (2, 3, 46), (3, 23, HERO))
    check(data, s.macro(10, (s.rule(4, 2) + 48, 2)) + 48, (4, 1, 44),
          (5, 14, PULL), (3, 1, 45), (4, 14, PULL))
    check(data, s.macro(11, (s.rule(8, 2) + 16, 1)) + 8, (2, 1, 46), (3, 14, PULL))
    check(data, s.macro(12, (s.rule(4, 2) + 40, 2), (s.rule(5, 2), 1)) + 8,
          (2, 1, 45), (3, 14, JUMP))
    check(data, s.macro(13, (s.rule(2, 2) + 8, 1)) + 8, (2, 1, 47), (3, 14, JUMP))
    recovery = s.macro(14, (s.rule(9) + 25*8, 2), (s.rule(9) + 59*8, 3))
    for start, index, depth in ((recovery, 8, 1), (s.rule(11, 2), 10, 1), (s.rule(14), 19, 2)):
        check(data, start + 8*index, (depth, 4, 83), (depth+1, 23, HERO),
              (depth, 4, 200), (depth+1, 23, HERO), (depth+1, 9, 0))
    check(data, s.rule(14) + 48, (1, 0, 0), (2, 1, 6), (3, 3, 184), (4, 2, 17),
          (5, 9, 0), (5, 11, 12), (3, 13, 0x40a00000), (1, 0, 8))


def finish_script(data):
    f = Script(data, FINISH, 3, 15, 6)
    f.field(0, 0, 9)
    f.field(1, 4, 7)
    f.field(2, 14, 2)
    for slot in (4, 8):
        buf = f.ptr(f.mem + slot)
        require(f.word(buf) == f.word(PROFILES[0].serpent[0] + 12) and
                f.word(buf + 4) == 0x40a00000 and data[buf + 14] == 30,
                "Wrong finish subject, radius or selector")
    check(data, f.rule(3), (1, 2, 11), (2, 11, 5), (2, 3, 3), (3, 11, 0),
          (1, 0, 0), (2, 1, 6), (3, 11, 5), (3, 11, 1), (1, 0, 8),
          (2, 2, 24), (3, 23, 0x1b4e54), (3, 4, 174), (4, 12, 17),
          (4, 12, 1), (2, 4, 69), (3, 28, f.target(2)))
    at = f.rule(2)
    check(data, at, (1, 4, 1), (2, 23, HERO), (2, 3, 43), (3, 23, HERO),
          (1, 4, 343), (2, 11, 3), (2, 11, 4), (1, 0, 0), (2, 1, 4),
          (3, 11, 2), (3, 12, 30), (1, 0, 8), (2, 4, 351), (3, 2, 12),
          (4, 23, WORLD), (4, 11, 42), (3, 12, 965), (3, 12, 1), (2, 4, 86))
    require(node(data, at+19*8)[:2] == (3, 20) and
            data.startswith(b"ski_60\0", f.ptr(at+19*8)), "Wrong native destination")


def verify(base):
    fixed_script(read_level(base, "Fix.sna"))
    for profile in PROFILES:
        data = image(base, profile)
        skier_script(data, profile)
        if profile.level == "Ski_10":
            finish_script(data)


if __name__ == "__main__":
    verify(levels())
    print("Verified PC Ski_10/60 serpent starts, skier links, input, main swaps and Ski_10 finish")
