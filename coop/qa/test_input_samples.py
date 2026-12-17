"""Synthetic host and guest timing evidence. No game installation required."""
from pathlib import Path
from struct import pack
import tempfile
import unittest

if __package__:
    from .input_samples import _targets, check_correction, check_history, check_samples, check_timing
else:
    from input_samples import _targets, check_correction, check_history, check_samples, check_timing


class InputSamples(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.logs = Path(temp.name)
        self.world = self.logs / "world.log"
        self.timing = self.logs / "client-1.prediction.log"
        self.history = self.logs / "client-1.history.log"
        self.correction = self.logs / "client-1.correction.log"
        self.build()

    def build(self, second_mask=8):
        frames = []
        for tick in range(1, 13):
            seq = min(tick-1, 10)
            samples = f"11 {seq} 12 {seq}" if seq else "0 0 0 0"
            frames.extend((f"LIFE {tick} 0 0", f"SCENE {tick} 0", f"EGATE {tick} 0",
                           f"SAMPLES {tick} {samples} 0 0 0 0",
                           f"KEYS {tick} {int(bool(seq))} {second_mask if seq else 0} 0 0",
                           f"STATE {tick} 1 2 3 1 4 5 6", f"WORLD {tick} 4 5 0 0"))
        self.world.write_text("\n".join(frames) + "\n", encoding="ascii")
        # File order need not match seat order. Tick 12 holds the last input.
        for client, seat, mask in ((1, 2, second_mask), (2, 1, 1)):
            timing = []
            raw = []
            history = []
            corrections = []
            for seq in range(1, 11):
                epoch = 1 if seq <= 5 else 2
                source = 1 if seq == 2 else seq
                timing.append(f"SENT {seq} {mask} {source} {2*seq} {epoch} {seat}")
                if seq == 2:
                    timing.append(f"ACK 1 2 4 2 1 {seat}")
                if seq != 1:
                    timing.append(f"ACK {seq} {seq+1} {2*seq+1} {seq} {epoch} {seat}")
                raw.append(f"SAMPLE {seq+1} {seat} {seq}")
                history.append(f"HISTORY {seq} {seq+1} {source} {2*seq} {mask} "
                               f"{epoch} {seat} 1 {int(seq == 1)}")
                point = "1 2 3" if seat == 1 else "4 5 6"
                before = "1 2 3.25" if seat == 1 else "4 5 6.25"
                corrections.append(f"CORRECTION {epoch} {seq+1} {2*seq+3} {seat} {seq} {mask} "
                                   f"{mask} {max(seq,2)} {int(seq==1)} 0 {before} {point} {point}")
            raw.append(f"SAMPLE 12 {seat} 10")
            for kind, data in (("prediction", timing), ("sample", raw), ("history", history),
                               ("correction", corrections)):
                path = self.logs / f"client-{client}.{kind}.log"
                path.write_text("\n".join(data) + "\n", encoding="ascii")

    def reject(self, path, old, new, check=check_timing):
        data = path.read_text(encoding="ascii")
        self.assertIn(old, data)
        path.write_text(data.replace(old, new, 1), encoding="ascii")
        try:
            with self.assertRaises(ValueError):
                check(self.world, self.logs, 2)
        finally:
            path.write_text(data, encoding="ascii")

    def test_distinct_first_returns_and_newer_submissions(self):
        self.assertEqual(check_samples(self.world, self.logs, 2), {1: 10, 2: 10})
        rows = check_timing(self.world, self.logs, 2, require_controls=True)
        self.assertEqual(rows[1], rows[2])
        self.assertEqual(rows[2], dict(acks=10, controls=10, epochs=2, local_steps=[1, 2],
                                      median_local_steps=1, p95_local_steps=2,
                                      host_ticks=[1, 2], newer_sent=[0, 1]))

    def test_require_controls_checks_every_seat(self):
        self.build(second_mask=0)
        self.assertEqual(check_timing(self.world, self.logs, 2)[2]["controls"], 0)
        with self.assertRaisesRegex(ValueError, "active controls"):
            check_timing(self.world, self.logs, 2, require_controls=True)

    def test_departing_peer_retires_only_in_flight_neutral_at_shutdown(self):
        # An extra P2 heartbeat reached the host just as P1 left. The
        # client logs SAMPLE 11, but the new epoch cannot ACK that send.
        original = self.world.read_text()
        self.world.write_text(original.replace("SAMPLES 12 11 10 12 10", "SAMPLES 12 0 0 12 11")
                              .replace("KEYS 12 1 8", "KEYS 12 0 0"))
        with self.timing.open("a") as out:
            out.write("SENT 11 0 11 22 2 2\nSENT 12 0 12 24 3 2\n")
        for client, replacement in ((1, "SAMPLE 12 2 11\n"), (2, "")):
            path = self.logs / f"client-{client}.sample.log"
            path.write_text(path.read_text().replace(f"SAMPLE 12 {3-client} 10\n", replacement))
        proof = check_timing(self.world, self.logs, 2)[2]
        self.assertEqual((proof["acks"], proof["retired_neutral"]), (10, [11]))
        self.reject(self.world, "SAMPLES 12 0 0", "SAMPLES 12 11 10")
        self.reject(self.world, "KEYS 12 0 0", "KEYS 12 0 4")
        self.reject(self.timing, "SENT 11 0", "SENT 11 8")
        self.reject(self.timing, "SENT 12 0", "SENT 12 8")
        self.reject(self.timing, "SENT 12 0 12 24 3", "SENT 12 0 12 24 2")

    def test_native_history_matches_sample_and_preserves_newer_input(self):
        rows = check_history(self.world, self.logs, 2, require_controls=True)
        self.assertEqual(rows[1], rows[2])
        self.assertEqual(rows[2], dict(matches=10, controls=10, epochs=2, retired=10,
                                       coalesced=0, max_at_match=2, max_remaining=1))
        self.build(second_mask=0)
        with self.assertRaisesRegex(ValueError, "active controls"):
            check_history(self.world, self.logs, 2, require_controls=True)

    def test_native_history_rejects_stale_frames_and_false_removals(self):
        first = "HISTORY 1 2 1 2 8 1 2 1 1"
        for field in range(1, 10):
            fields = first.split()
            fields[field] = str(int(fields[field]) + 1)
            with self.subTest(field=field):
                self.reject(self.history, first, " ".join(fields), check_history)
        self.reject(self.history, first, first+"\n"+first, check_history)
        self.reject(self.world, "LIFE 2 0 0", "LIFE 2 2 4", check_history)
        self.reject(self.world, "SCENE 1 0", "SCENE 1 10", check_history)
        self.reject(self.world, "EGATE 2 0", "EGATE 2 1", check_history)

    def test_placement_matches_host_and_measures_repeated_steps_separately(self):
        with self.correction.open("a", encoding="ascii") as stream:
            stream.write("CORRECTION 2 11 24 2 10 8 8 10 0 0 40 5 6 4 5 6 4 5 6.125\n")
        rows = check_correction(self.world, self.logs, 2, require_controls=True)
        self.assertEqual(rows[1]["max_after"], 0)
        self.assertEqual(rows[2], dict(ticks=10, repeat_steps=1, riding_ticks=0, pending_ticks=1,
                                       local_steering=10, host_steering=10, median_before=.25,
                                       median_steering=.25, p95_before=.25, max_before=.25,
                                       max_after=.125))
        self.build(second_mask=0)
        with self.assertRaisesRegex(ValueError, "movement controls"):
            check_correction(self.world, self.logs, 2, require_controls=True)

    def test_neutral_startup_requires_a_matching_unpolled_heartbeat(self):
        self.build(second_mask=0)
        timing = self.timing.read_text().replace("SENT 1 0 1 2", "SENT 1 0 1 0")
        self.timing.write_text(timing.replace("SENT 2 0 1 4", "SENT 2 0 1 0"))
        start = "CORRECTION 1 2 0 2 1 0 0 2 0 0"
        records = self.correction.read_text().replace("CORRECTION 1 2 5 2 1 0 0 2 1 0", start)
        self.correction.write_text(records)
        self.assertEqual(check_correction(self.world, self.logs, 2)[2]["ticks"], 10)
        for index, value in ((6, 1), (7, 16), (9, 1)):
            fields = start.split()
            fields[index] = str(value)
            self.reject(self.correction, start, " ".join(fields), check_correction)
        self.reject(self.timing, "SENT 2 0 1 0", "SENT 2 0 1 1", check_correction)
        first = records.splitlines()[0]
        self.reject(self.correction, first, first+"\n"+first, check_correction)

    def test_reject_stale_target_wrong_seat_or_nonfinite_position(self):
        first = "CORRECTION 1 2 5 2 1 8 8 2 1 0 4 5 6.25 4 5 6 4 5 6"
        for field, value in ((1, 2), (2, 3), (3, 0), (4, 1), (5, 2), (6, 1),
                             (7, 32768), (8, 1), (9, 2), (10, 2), (11, "nan"),
                             (14, "4.125"), (18, "inf")):
            fields = first.split()
            fields[field] = str(value)
            with self.subTest(field=field):
                self.reject(self.correction, first, " ".join(fields), check_correction)

    def test_native_extra_positions_respect_active_mask(self):
        with self.world.open("a", encoding="ascii") as stream:
            stream.write("EXTRA 2 12 0.1 2 3 4 5 -4 5 6 7 8\n"
                         "EXTRA 3 8 0 0 0 0 0 -7 8 9 10 10\n")
        points = _targets(self.world)
        self.assertEqual(points[2, 3], pack("=fff", .1, 2, 3))
        self.assertEqual(points[2, 4], pack("=fff", -4, 5, 6))
        self.assertNotIn((3, 3), points)
        self.assertEqual(points[3, 4], pack("=fff", -7, 8, 9))

    def test_wrong_epoch_sequence_tick_seat_or_step(self):
        for changed in ("ACK 5 6 11 5 2 2", "ACK 4 6 11 5 1 2", "ACK 5 7 11 5 1 2",
                        "ACK 5 6 11 5 1 1", "ACK 5 6 9 5 1 2", "ACK 5 6 11 6 1 2",
                        "ACK 5 6 11 5 1 2\nACK 5 6 11 5 1 2"):
            with self.subTest(changed=changed):
                self.reject(self.timing, "ACK 5 6 11 5 1 2", changed)
        self.reject(self.timing, "ACK 5 6 11 5 1 2\n", "")
        self.reject(self.timing, "SENT 5 8 5", "SENT 5 8 6")
        self.reject(self.timing, "SENT 5 8 5", "SENT 5 0 5")

    def test_exact_host_and_guest_evidence(self):
        self.reject(self.world, "SAMPLES 6 11 5 12 5", "SAMPLES 6 11 5 12 4")
        self.reject(self.world, "SAMPLES 6 11 5 12 5", "SAMPLES 6 11 5 13 5")
        self.reject(self.world, "KEYS 6 1 8", "KEYS 6 1 0")
        self.reject(self.world, "KEYS 12 1 8", "KEYS 12 1 0")
        self.reject(self.world, "WORLD 6 4 5 0 0\n", "")
        self.reject(self.logs / "client-1.sample.log", "SAMPLE 6 2 5", "SAMPLE 6 2 4")


if __name__ == "__main__":
    unittest.main()
