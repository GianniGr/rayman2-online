"""Synthetic interactive guest observations. No game or socket required."""
import json
from pathlib import Path
import tempfile
import unittest

if __package__:
    from .playtest_report import report
else:
    from playtest_report import report


class PlaytestReport(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.camera = self.folder / "camera.log"
        self.apply = self.folder / "apply.log"
        self.world = self.folder / "session.world.log"

    def test_motion_epochs_gaps_follow_and_return(self):
        self.camera.write_text(
            "CAMERA 2 10 2 15 0 15 1 2\n"
            "CAMERA 2 11 2 15 2 15 2 3\n"
            "CAMERA 2 11 2 15 2 15 2 4\n"
            "CAMERA 2 15 2 15 0 15 1 2\n"
            "CAMERA 3 16 2 7 0 0 3 0\n"
            "CAMERA 3 17 2 7 7 0 4 0\n"
            "CAMERA 5 1 1 1 0 0 0 0\n")
        observed = report(self.folder)
        a, b, c = observed["camera_epochs"]
        self.assertEqual((a["motion_epoch"], a["seat"], a["distinct_ticks"]), (2, 2, 3))
        self.assertEqual((a["unobserved_ticks"], a["largest_gap"], a["repeat_rows"]), (3, 3, 1))
        self.assertEqual(a["mode_rows"], {"local": 2, "follow": 2})
        self.assertEqual(a["follow_rows"], {"P3": 1, "P4": 1})
        self.assertEqual(b["mode_rows"], {"scene": 1, "wipe": 1})
        self.assertEqual(c["mode_rows"], {"wait": 1})
        self.assertFalse(any(item["invalid_targets"] for item in (a, b, c)))
        self.assertEqual(observed["apply_runs"], [])
        self.assertIn("apply.log", observed["notes"][-1])

    def test_dead_self_unplaced_or_own_follow_target(self):
        self.camera.write_text(
            "CAMERA 2 1 1 3 1 3 1 1\n"
            "CAMERA 2 2 1 3 1 1 2 2\n"
            "CAMERA 2 3 1 3 1 3 2 1\n")
        item = report(self.folder)["camera_epochs"][0]
        self.assertEqual(item["invalid_targets"], 3)
        self.assertEqual(item["follow_rows"], {})

    def test_guest_roles_match_host_extra_and_world(self):
        self.world.write_text(
            "OWNERS 7 91 32 7 11\n"
            "EXTRA 7 12 0 0 0 13 30 0 0 0 14 30\n"
            "STATE 7 1 2 3 1 4 5 6\nWORLD 7 11 12 0 0\n")
        self.camera.write_text("CAMERA 4 7 1 15 0 15 1 1\nCAMERA 4 8 1 15 0 15 1 1\n")
        self.apply.write_text(
            "APPLY 7 1 11 12 0 0 0 0 0\n"
            "APPLY 7 2 12 11 0 0 0 0 0\n"
            "APPLY 7 3 13 12 0 0 0 0 0\n"
            "APPLY 7 4 14 12 0 0 0 0 0\n"
            "APPLY 7 4 13 12 0 0 0 0 0\n"
            "APPLY 10 4 0 -1 2 1 1 0 0\n")
        observed = report(self.folder, self.world)
        self.assertEqual(observed["camera_epochs"][0]["ticks_in_host"], 1)
        runs = observed["apply_runs"]
        self.assertEqual([r["other_seat"] for r in runs], [2, 1, 2, 2])
        self.assertEqual([r["local_hp"]["different_rows"] for r in runs], [0, 0, 0, 1])
        self.assertTrue(all(r["other_hp"]["different_rows"] == 0 for r in runs))
        last = runs[-1]
        self.assertEqual(last["local_hp"], dict(min=0, max=14, last=0,
                                                compared_rows=2, different_rows=1))
        self.assertEqual(last["other_hp"]["unavailable"], 1)
        self.assertIsNone(last["other_hp"]["last"])
        self.assertEqual((last["distinct_ticks"], last["ticks_in_host"]), (2, 1))
        self.assertEqual((last["repeat_rows"], last["unobserved_ticks"]), (1, 2))
        self.assertEqual(last["rows_with_entity_placements"], 1)
        self.assertNotIn(str(self.folder), json.dumps(observed))

    def test_unavailable_host_seat_and_absent_extra_are_not_zero_hp(self):
        self.world.write_text(
            "OWNERS 8 1 0 0 4\nSTATE 8 1 2 3 1 4 5 6\nWORLD 8 11 12 0 0\n")
        self.apply.write_text("APPLY 8 4 0 12 0 0 0 0 0\n")
        item = report(self.folder, self.world)["apply_runs"][0]
        for field in ("local_hp", "other_hp"):
            self.assertEqual(item[field]["compared_rows"], 0)
            self.assertEqual(item[field]["different_rows"], 0)

    def test_apply_tick_reset_starts_another_run(self):
        self.apply.write_text("APPLY 12 2 12 0 0 0 0 0 0\nAPPLY 1 2 30 30 0 0 0 0 0\n")
        runs = report(self.folder)["apply_runs"]
        self.assertEqual([r["first_tick"] for r in runs], [12, 1])
        self.assertNotIn("compared_rows", runs[0]["local_hp"])

    def test_unrelated_host_ticks_produce_no_comparisons(self):
        self.apply.write_text("APPLY 3 2 12 12 0 0 0 0 0\n")
        self.world.write_text("STATE 8 1 2 3 1 4 5 6\nWORLD 8 11 12 0 0\n")
        observed = report(self.folder, self.world)
        self.assertIn("No guest ticks overlap", observed["notes"][-1])
        self.assertEqual(observed["apply_runs"][0]["local_hp"]["compared_rows"], 0)

    def test_missing_or_malformed_records_are_not_echoed(self):
        with self.assertRaises(ValueError):
            report(self.folder)
        for line in ("TOKEN PRIVATE", "CAMERA 1 1 0 3 0 0 0 0",
                     "CAMERA 1 1 1 3 0 0 5 0", "CAMERA 1 4294967296 1 3 0 0 0 0"):
            self.camera.write_text(line+"\n")
            with self.assertRaises(ValueError) as caught:
                report(self.folder)
            self.assertNotIn("PRIVATE", str(caught.exception))
        self.camera.write_text("")
        self.apply.write_text("APPLY 1 2 256 30 0 0 0 0 0\n")
        with self.assertRaises(ValueError):
            report(self.folder)
        self.apply.write_text("APPLY 1 2 30 30 0 0 0 0 0\n")
        self.world.write_text("WORLD 1 30 30 0 0\n")
        with self.assertRaisesRegex(ValueError, "Unpaired"):
            report(self.folder, self.world)


if __name__ == "__main__":
    unittest.main()
