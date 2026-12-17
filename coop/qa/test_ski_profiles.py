"""python -B -m unittest qa.test_ski_profiles"""
import struct
import unittest

from qa import ski_profiles as ski
from qa.grapple_script import ROOT, read_level


class InstalledSki(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (ROOT / "patched/local.json").is_file():
            raise unittest.SkipTest("No configured PC installation")
        base = ski.levels()
        if not (base / "Fix.sna").is_file():
            raise unittest.SkipTest("PC level data unavailable")
        cls.fixed = read_level(base, "Fix.sna")
        cls.maps = [(p, ski.image(base, p)) for p in ski.PROFILES]

    def test_retail_scripts(self):
        ski.fixed_script(self.fixed)
        for profile, data in self.maps:
            with self.subTest(level=profile.level):
                ski.skier_script(data, profile)
        ski.finish_script(self.maps[0][1])

    def test_mismatched_entry_and_hold(self):
        for at in (0x6b0aaa + 24, 0x6b0b82 + 24, 0x6b75d1 + 335*8, 0x6b8155 + 13*8):
            with self.subTest(offset=hex(at)):
                data = self.fixed.copy()
                data[at] ^= 1
                with self.assertRaises(ValueError):
                    ski.fixed_script(data)

    def test_serpent_requires_actual_subject_and_both_gates(self):
        p, original = self.maps[0]
        snake = ski.Script(original, p.serpent, 6, 83, 17)
        for at in (snake.ptr(snake.mem + 4) + 82, snake.ptr(snake.mem + 8) + 4,
                   *(snake.rule(3) + i*8 for i in (7, 9, 24, 28, 30, 71)),
                   snake.macro(3) + 49*8):
            with self.subTest(offset=hex(at)):
                data = original.copy()
                data[at] ^= 1
                with self.assertRaises(ValueError):
                    ski.skier_script(data, p)

    def test_native_swaps_and_input_calls_are_not_interchangeable(self):
        for p, original in self.maps:
            s = ski.Script(original, p.skier, 14, 59, 15)
            for at in (p.swap + 8, s.rule(9) + 25*8, s.macro(14) + 9*8,
                       s.rule(11, 2) + 11*8, s.rule(14) + 20*8,
                       s.macro(13) + 16, s.rule(4, 2) + 48):
                with self.subTest(level=p.level, offset=hex(at)):
                    data = original.copy()
                    data[at] ^= 1
                    with self.assertRaises(ValueError):
                        ski.skier_script(data, p)

    def test_finish_is_strictly_serpent_based(self):
        p, original = self.maps[0]
        f = ski.Script(original, ski.FINISH, 3, 15, 6)
        for at, value in ((f.ptr(f.mem + 4), f.word(p.skier[0] + 12)),
                          (f.rule(3) + 5*8, 8), (f.rule(2) + 16*8, 966),
                          (f.rule(2) + 18*8 + 6, 1)):
            with self.subTest(offset=hex(at)):
                data = original.copy()
                if at == f.rule(2) + 18*8 + 6:
                    data[at] = value  # hoist the request outside its selector branch
                else:
                    struct.pack_into("<I", data, at, value)
                with self.assertRaises(ValueError):
                    ski.finish_script(data)


if __name__ == "__main__":
    unittest.main()
