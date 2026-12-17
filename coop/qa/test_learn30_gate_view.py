"""Offline journals only. python -B -m unittest qa.test_learn30_gate_view"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from qa import learn30_gate_view as view


class Recording(unittest.TestCase):
    def test_only_guest_render_culling_may_change_during_a_repeat(self):
        row = "LEARN_GATE Learn_30 3661 1 6 31 46 1 0 -112 250 7 32 46 0 0 956 0\n"
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"repeat.log"
            path.write_text(row + row.replace("46", "14"))
            self.assertEqual(len(view.readbacks(path)), 1)
            for original, duplicate in (
                    (row, row.replace("46", "42")),
                    (row, row.replace("250 7", "250 8")),
                    (row.replace("3661 1 6", "3661 0 0"),
                     row.replace("3661 1 6", "3661 0 0").replace("46", "14"))):
                path.write_text(original + duplicate)
                with self.assertRaisesRegex(ValueError, "Conflicting gate tick"):
                    view.readbacks(path)

    @unittest.skipUnless(view.WORLD.is_file(), "private r12 capture unavailable")
    def test_original_four_peer_bytes_and_native_clock(self):
        packets = view.recording()
        self.assertEqual(len(packets), 1200)
        self.assertEqual(view.GateReplay(3401).record, b"LEVEL 3401 Learn_30\n")
        original = view.WORLD.read_bytes()
        window = original[original.index(b"LIFE 3401 "):original.index(b"LIFE 4601 ")]
        self.assertEqual(b"".join(packet for _, packet in packets), window)
        for i, (offset, packet) in enumerate(packets):
            self.assertAlmostEqual(offset, i/60)
            self.assertIn(b"OWNERS %d 1 2 3 4" % (3401+i), packet)
        host = view.readbacks(view.PUZZLE)
        phases = view.shared_gate(host, range(3401, 4601))
        self.assertEqual(phases["switch_bracket"], [3921, 3922])
        self.assertEqual(phases["moving"], 212)
        self.assertEqual(phases["key_bracket"], [4136, 4137])
        self.assertGreater(phases["moving_rise"], 7)


class GateView(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.world, self.host = self.root/"world", self.root/"host"
        self.capture()

    def capture(self, *, key_only=False, stationary=False):
        wire, host, cells = [], [], []
        for t in range(3890, 4171):
            hit = int(t >= 3922 and not key_only)
            key = int(t >= 4137)
            rule = 3 if key else 4 if t >= 3925 else 2
            z = 7 if stationary else 7+max(0, min(212, t-3924))/30
            values = [0]*45
            values[29] = (1 << 31) | (key << 27)
            cells.append(f"CELLS {t} "+" ".join(map(str, values))+"\n")
            wire.extend([cells[-1], f"STATE {t} 0 0 0 1 1 1 1\n",
                         f"WORLD {t} 12 12 2 0 31,Cage,SUN_Grille_Cage,46,0,0,1,2,{z} "
                         f"32,interrupteur,OLD_interrupteu,14,0,0,4,5,6,{1+2*hit}\n"])
            host.append(f"LEARN_GATE Learn_30 {t} 0 0 31 46 {rule} {key} 1 2 {z} "
                        f"32 14 {hit} {hit or key} 956 {key}\n")
        self.world.write_text("".join(wire))
        self.host.write_text("".join(host))
        for i, seat in enumerate((3, 1, 4, 2), 1):
            guest = self.root/str(i)
            guest.mkdir(exist_ok=True)
            (guest/"menu").write_text("0 OSO:JoinGame 1\n1 join-title 1\n2 OSO:Join 127.0.0.1 50001 OK\n")
            (guest/"commit.log").write_text(f"COMMIT 3900 {seat} Learn_30 0\nCOMMIT 4155 {seat} Learn_30 0\n")
            (guest/"frames").write_text("1370 hash mode=9 lvl=Learn_30 actor.matrix=abcd\n")
            (guest/"gl.log").write_text("Frame 1370 context=1 dimensions=32x32\n")
            bmp = bytearray(54)
            bmp[:2] = b"BM"
            struct.pack_into("<ii", bmp, 18, 32, 32)
            (guest/"shot-1370.bmp").write_bytes(bmp+bytes(range(256))*16)
            (guest/"CELLS").write_text("".join(cells))
            # Observers miss different snapshots and their local AI rule need
            # not equal the host's. The matrix and signal must still match.
            rows = [r.replace(" 0 0 31 46 ", f" {seat} 9 31 14 ").replace("31 14 4 ", "31 14 2 ")
                    for j, r in enumerate(host) if j % 10 != seat]
            (guest/"puzzle.log").write_text("".join(rows))

    def verify(self):
        with patch.multiple(view, WORLD=self.world, PUZZLE=self.host,
                            WORLD_SHA=sha256(self.world.read_bytes()).hexdigest(),
                            PUZZLE_SHA=sha256(self.host.read_bytes()).hexdigest()):
            (self.root/"run.json").write_text(json.dumps(dict(port=50001, **view.description())))
            return view.verify(self.root)

    def test_four_graphical_observers_share_actual_travel_and_latch(self):
        result = self.verify()
        self.assertEqual(result["mode"], "native_wgl_replay")
        self.assertEqual(set(result["seats"]), {1, 2, 3, 4})
        self.assertGreater(result["shared"]["moving"], 100)
        self.assertGreater(result["shared"]["moving_rise"], 6)
        self.assertGreater(result["shared"]["keyed"], 10)

    def test_rejects_restored_signal_or_static_matrix_even_with_matching_cells(self):
        self.capture(key_only=True)
        with self.assertRaisesRegex(ValueError, "fresh switch"):
            self.verify()
        self.capture(stationary=True)
        with self.assertRaisesRegex(ValueError, "lift"):
            self.verify()

    def test_one_bad_observer_invalidates_the_result(self):
        for name, old, new, reason in (
                ("puzzle.log", "32 14 1 1 956 0", "32 14 0 0 956 0", "signal mismatch"),
                ("puzzle.log", "4000 3 9 31 14 2 0 1 2", "4000 3 9 31 14 2 0 4 2", "pose mismatch"),
                ("puzzle.log", "4000 3 9", "4000 3 10", "visit changed"),
                ("CELLS", "2281701376", "2147483648", "CELLS mismatch"),
                ("commit.log", "4155 3 Learn_30 0", "4155 3 Learn_30 1", "reconnect"),
                ("commit.log", "3900 3 Learn_30", "3900 1 Learn_30", "observer"),
                ("gl.log", "Frame 1370", "Frame 1371", "WGL"),
                ("frames", "lvl=Learn_30", "lvl=Menu", "gameplay")):
            path = self.root/"1"/name
            original = path.read_text()
            with self.subTest(name=name, old=old):
                self.assertIn(old, original)
                path.write_text(original.replace(old, new, 1))
                try:
                    with self.assertRaisesRegex(ValueError, reason):
                        self.verify()
                finally:
                    path.write_text(original)

    def test_distinct_seats_and_shared_active_ticks_required(self):
        first = self.root/"1"/"puzzle.log"
        original = first.read_text()
        first.write_text(original.replace(" 3 9 31 ", " 1 9 31 "))
        (self.root/"1"/"commit.log").write_text((self.root/"2"/"commit.log").read_text())
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            self.verify()
        self.capture()
        # Matching switch and cells on an inactive grille don't prove travel.
        first.write_text("".join(r.replace(" 31 14 ", " 31 10 ") if 3925 <= int(r.split()[2]) < 4137
                                 else r for r in original.splitlines(keepends=True)))
        with self.assertRaisesRegex(ValueError, "Insufficient shared"):
            self.verify()
        # Repeated render samples cannot substitute for missing wire ticks.
        first.write_text("".join(r*30 if int(r.split()[2]) == 4000 else r
                                 for r in original.splitlines(keepends=True)
                                 if not 3925 <= int(r.split()[2]) < 4137 or int(r.split()[2]) == 4000))
        with self.assertRaisesRegex(ValueError, "Insufficient shared"):
            self.verify()


if __name__ == "__main__":
    unittest.main()
