from pathlib import Path
import tempfile
import unittest
from .remote_motion import replay


class RemoteReplay(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.world = Path(folder.name)/"host.world.log"
        self.trace = Path(folder.name)/"client-1.remote.log"
        self.world.write_text("STATE 1 4 5 6 1 0 0 0\nSTATE 2 4 5 6 1 1 0 0\n"
                              "STATE 3 4 5 6 1 1 1 0\n")
        self.rows = ("REMOTE 2 1 2 91 4294967096 0 0 1 0 0 0 0 0 0 7 7 1 1\n"
                     "REMOTE 2 3 2 91 300 1500 1 3 1 1 0 .5 0 0 9 8 1 2\n"
                     "REMOTE 2 3 2 91 1300 500 1 3 1 1 0 1 .5 0 9 9 2 3\n"
                     "REMOTE 2 3 2 91 2300 0 1 3 1 1 0 1 1 0 9 9 3 3\n")

    def test_turn_drain_and_snap(self):
        self.trace.write_text(self.rows)
        summary = replay(self.world, self.trace, 2)
        self.assertEqual((summary["renders"], summary["coalesced"], summary["moving"],
                          summary["draining"], summary["max_replay_error"]), (4, 1, 2, 1, 0.))

    def test_reject_unsafe_and_fabricated_poses(self):
        for src, replacement, reason in [
                ("91 300", "92 300", "identity"),
                ("2 3 2 91 300", "3 3 2 91 300", "identity"),
                ("1500 1 3", "1500 0 3", "guard"),
                ("1500 1 3", "2300 1 3", "clock"),
                ("1 1 0 .5", "1 1 0 .25", "host path"),
                ("1 1 0 .5", "1 1 0 7", "four units"),
                (".5 0 0 9 8", ".5 0 .5 9 8", "vertical bound"),
                ("1 1 0 .5", "1 2 0 .5", "Host position"),
                ("9 9 3 3", "9 7 3 3", "Snap")]:
            with self.subTest(reason=reason):
                self.trace.write_text(self.rows.replace(src, replacement, 1))
                with self.assertRaisesRegex(RuntimeError, reason):
                    replay(self.world, self.trace, 2)
