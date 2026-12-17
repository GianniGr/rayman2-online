"""Synthetic archived journals only; no host, client or socket needed."""
from pathlib import Path
import tempfile
import unittest

from qa.relay_timing import analyze


class RelayTiming(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)

    def capture(self, relay, native, samples=None, **options):
        world = []
        for line in native:
            if line.startswith("FRAME "):
                tick = int(line.split()[-1])
                sample, keys = (samples or {}).get(tick, ("0 0 0 0", "0 0"))
                world.extend([f"OWNERS {tick} 11 22 33 44",
                              f"SAMPLES {tick} {sample} 0 0 0 0",
                              f"KEYS {tick} {keys} 0 0"])
        for name, rows in (("relay.input.log", relay), ("native.input.log", native),
                           ("session-test.world.log", world)):
            (self.folder/name).write_text("\n".join(rows)+"\n", encoding="ascii")
        return analyze(self.folder, **options)

    def test_exact_nearest_rank_on_same_commands_not_sum_of_percentiles(self):
        relay, native, samples = [], ["FRAME 100 1"], {}
        for seq in range(1, 21):
            start = 100*seq+1
            relay.extend([f"RECV {start} 1 11 {seq} 4 {seq} {seq} OK",
                          f"COMMIT {start+seq} 1 11 {seq} 4 {seq} 11 OK"])
            native.extend([f"POLL {start+21} 1 {seq} 11 4 0 OK 0", f"FRAME {start+99} {seq+1}"])
            samples[seq+1] = (f"11 {seq} 0 0", "4 0")
        result = self.capture(relay, native, samples)
        self.assertEqual(result["sampled"], dict(
            n=20, recv_commit_ns=dict(p50=10, p95=19), commit_poll_ns=dict(p50=10, p95=19),
            recv_poll_ns=dict(p50=21, p95=21), source_poll_ticks=dict(p50=1, p95=1)))
        # Select by source, not the later native frame.
        tail = analyze(self.folder, first=20, last=20)
        self.assertEqual(tail["sampled"]["commit_poll_ns"], dict(p50=1, p95=1))

    def test_each_sequence_once_recovered_poll_and_staged_guest(self):
        result = self.capture([
            "RECV 101 1 11 1 16 1 1 OK", "RECV 102 2 22 1 8 1 1 OK",
            "RECV 103 1 11 1 16 1 1 OK", "COMMIT 105 1 11 1 16 1 11 EDGE",
            "COMMIT 106 1 11 1 16 1 11 EDGE", "COMMIT 107 2 22 1 8 1 22 OK",
            "RECV 108 1 11 2 16 1 1 OK"],
            ["FRAME 100 1", "POLL 120 1 1 11 16 0 OK 13", "POLL 125 2 1 22 8 0 OK 0",
             "POLL 135 1 1 11 16 1 OK 0", "FRAME 140 2", "POLL 155 1 1 11 16 2 OK 0",
             "FRAME 160 3"], {2: ("11 1 0 0", "16 0"), 3: ("11 1 0 0", "16 0")})
        self.assertEqual(result["active"], 2)
        self.assertEqual(result["polled"]["n"], 2)
        self.assertEqual(result["sampled_by_seat"], {1: 1})
        self.assertEqual(result["sampled"]["recv_commit_ns"]["p50"], 4)
        self.assertEqual(result["sampled"]["commit_poll_ns"]["p50"], 15)
        self.assertEqual(result["dropped"]["polled_not_sampled"], 1)
        self.assertEqual(result["journal"]["poll_recovered"], 1)

    def test_no_commit_overwritten_mailbox_and_expiry_are_distinct(self):
        result = self.capture([
            "RECV 110 1 11 1 4 1 1 OK", "RECV 111 1 11 2 2 1 1 OK",
            "COMMIT 112 1 11 2 2 1 11 OK", "RECV 120 1 11 3 0 1 1 OK",
            "COMMIT 121 1 11 3 0 1 11 OK", "COMMIT 500000000 1 11 0 0 2 0 EXPIRED"],
            ["FRAME 100 1", "POLL 123 1 2 11 2 0 OK 0", "FRAME 150 2",
             "POLL 170 1 3 11 0 15 EXPIRED 0", "POLL 500000010 1 0 0 0 0 RELEASE 0",
             "FRAME 500000020 3"], {2: ("11 2 0 0", "2 0")})
        self.assertEqual(result["dropped"], dict(no_commit=1, no_first_poll=1, polled_not_sampled=0))
        self.assertEqual(result["published"]["n"], 1)
        self.assertEqual(result["excluded"]["poll_outside_commit"], 1)
        for event in ("recv_neutral", "commit_expired", "poll_expired", "poll_release"):
            self.assertEqual(result["journal"][event], 1)

    def test_neutral_stale_foreign_and_malformed_do_not_supply_timings(self):
        result = self.capture([
            "RECV 22 1 11 1 0 0 0 STALE", "COMMIT 23 1 11 1 0 0 0 STALE",
            "RECV 110 1 11 2 0 1 1 OK", "COMMIT 112 1 11 2 0 1 11 OK",
            "RECV 120 1 99 3 4 1 1 OK", "COMMIT 125 1 99 3 4 1 99 OK",
            "RECV 130 1 11 3 4 1 1 UNKNOWN", "RECV 131 1 11 4 4 1 0 OK",
            "RECV 132 1 11 5 -1 1 1 OK", "RECV 133 1 11 6 4 1 2 OK",
            "RECV 0 1 11 7 4 1 1 OK", "garbage"],
            ["FRAME 100 1", "POLL 113 1 2 11 0 0 OK 0", "POLL 145 1 3 99 4 0 OK 0",
             "FRAME 150 2"], {2: ("99 3 0 0", "4 0")})
        self.assertEqual(result["active"], 0)
        self.assertEqual(result["excluded"]["foreign_relay"], 2)
        self.assertEqual(result["sampled"]["recv_poll_ns"], dict(p50=None, p95=None))

    def test_replacement_lease_invalidates_old_mailbox_even_if_owners_are_reserved(self):
        result = self.capture([
            "RECV 110 1 11 1 4 1 1 OK", "COMMIT 120 1 11 1 4 1 11 OK",
            "RECV 121 1 99 1 4 1 1 OK", "COMMIT 122 1 99 1 4 1 99 OK"],
            ["FRAME 100 1", "POLL 130 1 1 11 4 0 OK 0", "FRAME 150 2"],
            {2: ("11 1 0 0", "4 0")})
        self.assertEqual(result["published"]["n"], 1)
        self.assertEqual(result["polled"]["n"], 0)
        self.assertEqual(result["sampled"]["n"], 0)

    def test_no_negative_times_or_unverified_first_polls(self):
        recv, commit = "RECV 110 1 11 1 4 1 1 OK", "COMMIT 120 1 11 1 4 1 11 OK"
        poll = "POLL 130 1 1 11 4 0 OK 0"
        for bad in ("POLL 115 1 1 11 4 0 OK 0", "POLL 121 1 1 11 4 0 OK 7",
                    "POLL 130 1 1 12 4 0 OK 0", "POLL 130 1 1 11 4 1 OK 0",
                    "POLL 130 1 1 11 4 15 EXPIRED 0", "POLL 130 1 1 11 2 0 OK 0",
                    "POLL 130 1 1 11 4 0 UNKNOWN 0", "POLL 130 1 1 11 4 0 OK"):
            with self.subTest(bad=bad):
                result = self.capture([recv, commit], ["FRAME 100 1", bad, "FRAME 150 2", poll],
                                      {2: ("11 1 0 0", "4 0")})
                self.assertEqual(result["polled"]["n"], 0)
        for rows in ([recv, commit.replace("120", "105")], [recv.replace("110", "99"), commit],
                     [recv, commit.replace("11 OK", "12 OK")], [recv, commit.replace("4 1", "8 1")]):
            result = self.capture(rows, ["FRAME 100 1", poll, "FRAME 150 2"])
            self.assertEqual(result["published"]["n"], 0)

    def test_requires_final_poll_and_exact_same_frame_sample_and_keys(self):
        for sample, keys, extra in (("11 1 0 0", "4 0", ["POLL 140 1 0 0 0 1 OPEN 13"]),
                                    ("12 1 0 0", "4 0", []), ("11 1 0 0", "8 0", []),
                                    ("11 2 0 0", "4 0", []), ("11 bad 0 0", "4 0", [])):
            with self.subTest(sample=sample, keys=keys, extra=extra):
                result = self.capture(["RECV 110 1 11 1 4 1 1 OK", "COMMIT 120 1 11 1 4 1 11 OK"],
                                      ["FRAME 100 1", "POLL 130 1 1 11 4 0 OK 0", *extra,
                                       "FRAME 150 2", "FRAME 155 3"],
                                      {2: (sample, keys), 3: ("11 1 0 0", "4 0")})
                self.assertEqual(result["polled"]["n"], 1)
                self.assertEqual(result["sampled"]["n"], 0)


if __name__ == "__main__":
    unittest.main()
