"""Unit checks for QA assertions. These use tiny synthetic records, never gameplay."""
import unittest
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import live
import check_session
import tempfile

SNAP = (b"STATE 1 1 2 3 1 4 5 6\n"
        b"WORLD 1 9 10 1 0 12,Family,Model,2,4,5,1.9,-0,2e+2\n")
LOG = b"0 0123456789abcdef mode=9 lvl=Morb_00 actor.matrix=fedcba98\n"


class Oracle(unittest.TestCase):
    def test_native_scene_and_detail_order(self):
        prefix = b"LIFE 1 0 0\nSCENE 1 0\n"
        detail = SNAP[:-1] + b",16\n"
        self.assertEqual(live.parse(prefix + detail), live.parse(SNAP))
        self.assertEqual(live.diagnostic_records(prefix + detail), detail.splitlines())
        for bad in (prefix + b"SCENE 1 0\n" + SNAP, prefix.replace(b"SCENE 1", b"SCENE 2") + SNAP,
                    prefix + detail.replace(b",16\n", b",80\n")):
            with self.assertRaises(ValueError):
                live.parse(bad)

    def test_valid(self):
        track, stats = live.analyze(SNAP, LOG, "Morb_00", 1)
        self.assertEqual(track, [((1, 2, 3), (4, 5, 6))])
        self.assertEqual(stats["families"], ["Family"])
        self.assertEqual(stats["hp_values"], [[9], [10]])

    def test_bad_streams(self):
        for bad in (SNAP[:-1], SNAP + SNAP, SNAP.splitlines(keepends=True)[0],
                    SNAP.replace(b"WORLD 1 ", b"WORLD 2 "), SNAP.replace(b" 4 5 ", b" nan 5 "),
                    SNAP.replace(b" 3 1 4", b" 3 2 4"), SNAP.replace(b"2e+2", b"2e999"),
                    SNAP.replace(b"10 1 0", b"10 2 0"),
                    SNAP.replace(b"10 1 0", b"10 2 0")[:-1] + b" " + SNAP.split()[-1] + b"\n"):
            with self.subTest(data=bad), self.assertRaises(ValueError):
                live.parse(bad)

    def test_bad_mode_level(self):
        for bad in (LOG.replace(b"mode=9", b"mode=5"), LOG.replace(b"Morb", b"Fake")):
            with self.assertRaises(ValueError):
                live.analyze(SNAP, bad, "Morb_00", 1)

    def test_pad_trace(self):
        self.assertEqual(live.pad_trace(b"PAD 17 2 32 32 2 1")["p2_generated_count_max"], 1)
        for trace in (b"", b"PAD 17 2 32 0 2 1", b"PAD 17 2 32 32 32 1"):
            with self.assertRaises(ValueError):
                live.pad_trace(trace)

    def test_reversed_slot_labels(self):
        names = {2: "Gianni", 1: "Coop Friend"}
        track = {110: ((1, 2, 3, 4, 5, 6), (12, 12), 0)}
        with tempfile.TemporaryDirectory(dir=str(Path(__file__).parent)) as tmp:
            d = Path(tmp)
            for local, remote, point, count in ((2, 1, "1 2 3", 10), (1, 2, "4 5 6", 6)):
                (d / "net.txt").write_text(f"ROSTER {local} 3 [Coop Friend] [Gianni]")
                (d / "labels.txt").write_text(f"LABEL {remote} {point} 0 0 0 0 {count}")
                client = {"seat": local}
                check_session.labels(d, names, client, track)
                self.assertEqual(client["complete_labels"], 1)
                with self.assertRaises(ValueError):
                    check_session.labels(d, {1: "Gianni", 2: "Coop Friend"}, client, track)

    def test_isolation(self):
        def track(a, b):
            return [((1 + i * a, 2, 3), (4 + i * b, 5, 6)) for i in range(60)]
        idle, a, b, both = [track(*p) for p in ((0, 0), (1, 0), (0, 1), (1, 1))]
        self.assertTrue(live.compare([idle, a, b, both])["movement_isolated"])
        for bad in ([idle, a, idle, both], [idle, both, b, both],
                    [idle, a, b, a], [idle, b, a, both]):
            self.assertFalse(live.compare(bad)["movement_isolated"])
        with self.assertRaises(ValueError):
            live.compare([idle, a, b, [((1, 1, 1), None)] * 60])


if __name__ == "__main__":
    unittest.main()
