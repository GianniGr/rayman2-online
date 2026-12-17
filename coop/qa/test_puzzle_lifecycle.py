"""Replay a synthetic jump, switch hit, opening and passage on one clock."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa.puzzle_capture import capture
from qa.puzzle_lifecycle import audit


def paired_fixture(logs):
    (logs/"host.trace").write_text("VISIT 1 Morb_20\nEDGE 1 Morb_20 19 16 18 0 1 3\n"
                                   "EDGE 581 Morb_20 19 16 18 0 3 4\n")
    (logs/"host.trace.ai").write_text("".join(f"Morb_20 580 28 1 {call}\n" for call in (
        "eCond_HitByCollider 1", "eCond_IsCustomBitSet 0", "eCond_Not 1", "eCond_Et 1",
        "eProc_ForceDesactivationZDE -1", "eProc_ChangeAction -1")))
    (logs/"shot.log").write_text("SHOT Morb_20 567 ALLOC 1 3 0 2 6 1 projectiles Alw_Projectile_\n"
                                 "SHOT Morb_20 578 RELEASE 1 3 0 2 6 1 _ _\n")
    (logs/"impact.log").write_text("".join(f"IMPACT Morb_20 {tick} 28 20 22 {call} 10 2 1\n"
                                           for tick, call in ((578,"SWRITE"), (580,"SREAD"), (580,"SIGHT"))))
    times, moves, frames = [], [], []
    for t in range(1,641):
        times.append(f"LEVEL {t} {t} Morb_20\n")
        key = 16 if 550<=t<561 else 32 if 561<=t<570 else 1 if t>580 else 0
        moves.append(f"MOVE1 {t} 2 6 Morb_20 {key} 255 {key}\n")
        y = 3838.27 + (max(580,t)-600)*.25
        frames.append(f"KEYS {t} 0 {key}\nOWNERS {t} 1 6 3 4\nSCENE {t} 0\nLIFE {t} 0 0 0 0 0\n"
                      f"STATE {t} 0 0 0 1 -19305.5 {y:.2f} 12646.3\n"
                      f"EXTRA {t} 12 -19340 3794 12646 12 30 -19340 3794 12646 12 30\n"
                      f"WORLD {t} 12 12 2 0 28,interrupteur,OLD_interrupteu,14,0,0,1,1,1,{3 if t>=580 else 1} "
                      "19,porte,OLD_porte,46,0,0,-19305.5,3838.27,12646.3\n")
    times.append("BOOL 580 Morb_20:28:interrupteur:OLD_interrupteu 6 0 1\n")
    (logs/"host.interaction.log").write_text("".join(times))
    (logs/"host.movement.log").write_text("".join(moves))
    (logs/"host.world.log").write_text("".join(frames))
    for i in (1,2):
        (logs/f"guest-{i}.log").write_text("".join(
            f"SWITCH_APPLY Morb_20 {t} {i+2} 28 6 {int(t>=580)} {int(t>580)} {int(t>=580)}\n"
            for t in range(560,641)))


class PuzzleLifecycle(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.logs = self.root/"paired"
        self.logs.mkdir()
        self.exe = self.root/"build"
        self.exe.write_bytes(b"fixture")

    def test_paired_passage_requires_raw_consistent_control_and_guests(self):
        paired_fixture(self.logs)
        report = audit(self.logs, None, None)
        self.assertFalse(report["passed"])
        self.assertEqual(report["stages"]["paired"]["host_passage"]["crossing"],600)
        (self.logs/"passage.json").write_text('{"crossing":600}')
        for name, old, new in (("shot.log", "578 RELEASE 1 3", "578 RELEASE 1 4"),
                               ("host.movement.log", "MOVE1 576 2 6", "MOVE1 576 2 8"),
                               ("guest-2.log", "600 4 28 6 1 1 1", "600 4 28 6 0 0 0"),
                               ("host.world.log", "STATE 600 0 0 0 1 -19305", "STATE 600 0 0 0 1 -19300")):
            path = self.logs/name
            data = path.read_text()
            self.assertIn(old,data)
            path.write_text(data.replace(old,new))
            with self.subTest(name=name):
                stage = audit(self.logs, None, None)["stages"]["paired"]
                self.assertFalse(stage["passed"])
                self.assertNotIn("host_passage", stage)
            path.write_text(data)

    def test_capture_changes_and_mixed_builds(self):
        with capture(self.logs, "paired", self.exe):
            paired_fixture(self.logs)
        late, reload = self.root/"late", self.root/"reload"
        for name, folder in (("late",late),("reload",reload)):
            folder.mkdir()
            with capture(folder, name, self.exe):
                (folder/"raw.log").write_text(name)
        with patch("qa.puzzle_lifecycle.late"), patch("qa.puzzle_lifecycle.reload_session"):
            self.assertTrue(audit(self.logs, late, reload)["passed"])
            self.exe.write_bytes(b"different")
            other = self.root/"other"
            other.mkdir()
            with capture(other, "late", self.exe):
                (other/"raw.log").write_text("other")
            self.assertFalse(audit(self.logs, other, reload)["passed"])
            self.assertFalse(audit(self.logs, reload, late)["passed"])
            (self.logs/"guest-2.log").write_text((self.logs/"guest-1.log").read_text())
            proof = audit(self.logs, late, reload)
            self.assertIn("Raw files changed",proof["stages"]["paired"]["error"])
            self.assertFalse(proof["passed"])

    def test_unrelated_guest_proof_cannot_complete_crossing(self):
        paired_fixture(self.logs)
        (self.logs/"guest-2.log").unlink()
        late = self.root/"late"
        late.mkdir()
        paired_fixture(late)
        report = audit(self.logs, late, None)
        self.assertFalse(report["passed"])
        self.assertNotIn("host_passage",report["stages"]["paired"])

    def test_build_change_during_capture_fails_closed(self):
        with capture(self.logs, "paired", self.exe):
            paired_fixture(self.logs)
            self.exe.write_bytes(b"rebuilt")
        stage = audit(self.logs, None, None)["stages"]["paired"]
        self.assertIn("executable changed",stage["error"])
        self.assertNotIn("host_passage",stage)
