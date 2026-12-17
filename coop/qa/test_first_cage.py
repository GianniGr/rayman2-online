"""Synthetic single-visit host proof, never a gameplay capture."""
import json
from pathlib import Path
import tempfile
import unittest

from qa.first_cage import verify_capture


class FirstCage(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.rules = self.folder / "run.interaction.log"
        self.impacts = self.folder / "run.impact.log"
        self.frames = self.folder / "frames.jsonl"

    def fixture(self, owner=3):
        self.impacts.write_text(
            f"IMPACT Learn_10 12 78 27 36 CWRITE 10 {owner} 1\n"
            f"IMPACT Learn_10 13 78 27 36 CREAD 10 {owner} 1\n")
        timeline = {
            10: "CAGE_RULE Learn_10 10 78 1 2 0 0",
            11: "CAGE_RULE Learn_10 11 78 2 6 0 0",
            12: "CAGE_RULE Learn_10 12 78 6 2 0 1",
            13: f"CAGE_RULE Learn_10 13 78 2 3 {owner} 1",
            15: "CAGE_RULE Learn_10 15 78 3 7 0 0",
            16: "CAGE_RULE Learn_10 16 78 7 8 0 0\nCAGE_GRANT Learn_10 16 78 840 1 129 0 1",
        }
        self.rules.write_text("".join(
            f"{timeline.get(tick, '')}\nLEVEL {tick - 9} {tick} Learn_10\n" for tick in range(10, 18)))
        self.frames.write_text("".join(json.dumps([step, "learn_10", 0, [],
            [32 if seat == owner and step == 2 else 0 for seat in range(1, 5)], []]) + "\n"
            for step in range(1, 9)))

    def test_owner_and_native_award(self):
        for owner in range(1, 5):
            self.fixture(owner)
            self.assertEqual(verify_capture(self.folder), {
                "seat": owner, "fire": 2, "impact": 3, "break": 4,
                "grant": 7, "key": 840, "count": 1})

    def test_unrelated_or_incomplete_capture(self):
        for path, old, new in (
            (self.rules, "840", "808"),
            (self.rules, "1 129 0 1", "129 129 0 1"),
            (self.rules, "1 129 0 1", "1 131 0 1"),
            (self.rules, "1 129 0 1", "1 129 1 1"),
            (self.rules, "78 3 7", "78 3 4"),
            (self.rules, "CAGE_GRANT Learn_10 16", "CAGE_GRANT Learn_10 17"),
            (self.rules, "78 2 3 3", "78 2 3 0"),
            (self.rules, "LEVEL 4 13", "LEVEL 1 10"),
            (self.impacts, "CWRITE 10 3", "CWRITE 10 2"),
            (self.impacts, "CREAD 10 3 1", "CREAD 10 3 0"),
            (self.impacts, "CREAD 10 3", "CREAD 12 3"),
            (self.impacts, "13 78", "12 78"),
            (self.frames, "32", "0"),
        ):
            with self.subTest(old=old, new=new):
                self.fixture()
                path.write_text(path.read_text().replace(old, new))
                with self.assertRaises(ValueError):
                    verify_capture(self.folder)

    def test_never_mix_runs(self):
        self.fixture()
        self.impacts.rename(self.folder / "another.impact.log")
        with self.assertRaises(ValueError):
            verify_capture(self.folder)

    def test_second_rescue_has_a_separate_key_and_shooter(self):
        self.fixture(owner=2)
        self.rules.write_text(self.rules.read_text().replace(" 78 ", " 64 ").replace(
            "840 1 129 0 1", "841 128 384 1 2"))
        with self.assertRaises(ValueError):
            verify_capture(self.folder, actor=64)
        self.impacts.write_text(self.impacts.read_text().replace(" 78 ", " 64 "))
        self.assertEqual(verify_capture(self.folder, actor=64)["key"], 841)
        with self.assertRaises(ValueError):
            verify_capture(self.folder)

    def test_native_chain_in_one_reaction(self):
        self.fixture()
        self.rules.write_text("".join(
            f"LEVEL {t - 9} {t} Learn_10\n" for t in range(10, 18)) +
            "CAGE_RULE Learn_10 13 78 5 4 3 0\n")
        trace = self.folder / "run.trace"
        trace.write_text("VISIT 1 Learn_10\n" + "".join(
            f"EDGE 13 Learn_10 78 27 36 0 {a} {b}\n"
            for a, b in ((5, 3), (3, 7), (7, 8), (8, 4))))
        self.assertEqual(verify_capture(self.folder, break_only=True)["break"], 4)
        with self.assertRaises(ValueError):
            verify_capture(self.folder)
        with self.rules.open("a") as out:
            out.write("CAGE_GRANT Learn_10 13 78 840 1 129 0 1\n")
        self.assertEqual(verify_capture(self.folder)["grant"], 4)
        trace.write_text(trace.read_text().replace("0 3 7", "0 2 7"))
        with self.assertRaises(ValueError):
            verify_capture(self.folder)


if __name__ == "__main__":
    unittest.main()
