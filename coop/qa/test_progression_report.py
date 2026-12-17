"""Regression checks for the evidence boundaries in the paired QA report."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa import progression_report as audit


class ReportTests(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.root = Path(private.name)
        for name in ("fresh", "resume", "route", "restart"):
            (self.root / name).mkdir()
        (self.root / "fresh/host.txt").write_text(
            "Build abc\nCAMPAIGN 1 Jail_10 1\nChanging level Jail_10 -> Jail_20\nCAMPAIGN 2 Jail_20 199\n")
        for phase in ("fresh", "resume"):
            for idx in (1, 2):
                guest = self.root / phase / str(idx)
                guest.mkdir()
                seat = idx if phase == "fresh" else 3-idx
                hp = "11 12" if seat == 1 else "12 11"
                (guest / "apply.log").write_text("".join(
                    f"APPLY {tick} {seat} {hp} 2 2 2 0 0\n" for tick in range(1, 401)))

    def test_map_restart_is_separate_from_a_confirmed_primary(self):
        log = self.root / "resume/host.txt"
        intro = "Build abc\nOnline campaign Jail_20 visit 2 save story.json\n"
        with patch.object(audit, "verify_guests") as graphics:
            log.write_text(intro + "CAMPAIGN 2 Jail_20 1\n")
            result = audit.story_summary(self.root)
            self.assertEqual(graphics.call_count, 2)
            self.assertEqual(result["resume_mode"], "map_entry")
            self.assertEqual(result["fresh_destination_shared_hp_ticks"], 202)
            self.assertEqual(result["resume_shared_hp_ticks"], 400)
            self.assertIsNone(result["acknowledged_checkpoint_tick"])
            log.write_text(intro + "Resuming host checkpoint Jail_20 5\n"
                           "CAMPAIGN 2 Jail_20 6\nCheckpoint Jail_20 restored\n")
            for path in (self.root / "resume").glob("*/apply.log"):
                path.write_bytes(b"".join(path.read_bytes().splitlines(keepends=True)[5:]))
            result = audit.story_summary(self.root)
            self.assertEqual(result["resume_mode"], "primary_checkpoint")
            self.assertEqual(result["acknowledged_checkpoint_tick"], 5)
            self.assertFalse(result["exact_spawn_positions_verified"])

    def test_pickup_checkpoint_capture_cannot_be_scored_as_native_restore(self):
        entry = "ENTRY Morb_00 PLAYER\n"
        row = "CP1 Morb_00 2 0 0 0 1 1 1"
        (self.root / "route/checkpoint.log").write_text(entry)
        (self.root / "restart/checkpoint.txt").write_text(row + "\n")
        log = self.root / "restart/checkpoint.log"
        capture = "CAPTURE " + row + " TEST\n"
        verified = dict(pickup_tick=771, route_ticks=400, restart_ticks=360,
                        fields=52, checkpoint=2, write_interruptions=4)
        with patch.object(audit, "verify_recording", return_value=verified):
            log.write_text(entry + capture)
            result = audit.pickup_summary(self.root)
            self.assertFalse(result["native_position_restore_verified"])
            self.assertEqual(result["test_checkpoint_captured_after_restart"], 2)
            self.assertEqual((result["host_world_fields"], result["flags_per_peer"],
                              result["peer_array_fields_verified"]), (52, 7, 0))
            for invalid in (entry, entry + capture * 2, "RESTORE wrong\n" + entry + capture,
                            entry + capture.replace(" TEST", " PLACEMENT")):
                log.write_text(invalid)
                with self.assertRaises(ValueError):
                    audit.pickup_summary(self.root)
