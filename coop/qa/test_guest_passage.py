"""Exercise guest-local presentation and native puzzle rule readback offline."""
from pathlib import Path
import tempfile
import unittest

from qa.test_puzzle_lifecycle import paired_fixture
from world.guest_passage import guest, on_trail, verify


class GuestPassage(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.logs = Path(tmp.name)
        paired_fixture(self.logs)
        for i in (1,2):
            samples = []
            for t in range(560,641):
                y = 3838.27+(max(580,t-i)-600)*.25
                samples.append(f"SWITCH_RULE Morb_20 {t} {t-559} {i+2} 7 {int(t>=580)} "
                               f"{3 if t<583 else 4} 46 {1 if t<585 else 2} 14 1 -19305.5 {y:.2f} 12646.3\n")
            (self.logs/f"guest-{i}.rules.log").write_text("".join(samples))

    def test_two_independent_guest_transforms_and_sectors(self):
        proof = verify(self.logs, sectors=True)
        self.assertEqual([g["clone_crossing"] for g in proof["guest_rules"]], [601,602])
        self.assertEqual([g["clone_clear"] for g in proof["guest_rules"]], [617,618])
        p = self.logs/"guest-1.rules.log"
        p.write_text(p.read_text().replace("2 14 1 -19305", "2 14 -1 -19305"))
        proof = verify(self.logs)
        self.assertGreater(proof["guest_rules"][0]["unknown_sector_ticks"],0)
        with self.assertRaisesRegex(ValueError, "separate guest sector"):
            verify(self.logs, sectors=True)

    def test_host_passage_cannot_supply_guest_rules_or_motion(self):
        path = self.logs/"guest-2.rules.log"
        good = path.read_text()
        for old,new in (("4 7 1 4 46", "4 8 1 4 46"), ("2 14 1", "1 14 1"),
                        ("4 46 2 14", "4 10 2 14"), ("3 46 1 14", "0 0 1 14"),
                        ("3838.27 12646.3", "3834.27 12646.3"), ("4 7 1 4 46", "4 7 0 4 46")):
            self.assertIn(old,good)
            path.write_text(good.replace(old,new))
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(self.logs)

    def test_fresh_guest_waits_on_door_even_if_fan_started_first(self):
        path = self.logs/"late.rules.log"
        (self.logs/"late.log").write_text("".join(
            f"SWITCH_APPLY Morb_20 {t} 3 28 6 1 {int(t>810)} 1\n" for t in range(810,850)))
        path.write_text("".join(f"SWITCH_RULE Morb_20 {t} {t-809} 3 5 1 "
                                f"{3 if t<832 else 4} 46 {1 if t<811 else 2} 14 -1 0 0 0\n"
                                for t in range(810,850)))
        proof = guest(self.logs, "late", 700, {}, None)
        self.assertEqual((proof["fan"],proof["door"]), (811,832))
        self.assertNotIn("clone_crossing", proof)
        self.assertEqual(proof["distinct_sector_ticks"],0)
        path.write_text(path.read_text().replace("3 46","4 46"))
        with self.assertRaisesRegex(ValueError, "Missing guest door wait"):
            guest(self.logs, "late", 700, {}, None)

    def test_presented_clone_requires_recent_host_segment(self):
        history = {70:(0,0,0), 74:(4,0,0), 80:(7,0,0)}
        self.assertTrue(on_trail(history,74,(1.7,0,0)))
        self.assertFalse(on_trail(history,74,(1.7,1,0)))
        self.assertFalse(on_trail(history,80,(1.7,0,0)))
        self.assertFalse(on_trail(history,80,(6,0,0)))
