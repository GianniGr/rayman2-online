"""Replay guest taps against native KEYS, including coalesced and stale samples."""
from pathlib import Path
import tempfile
import unittest

if __package__:
    from .input_edges import check_edges, transfer_boundary
else:
    from input_edges import check_edges, transfer_boundary


class InputEdges(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.logs = Path(temp.name)
        self.world = self.logs / "session.world.log"
        # File order differs from seat order. The two seats share sequence
        # numbers, but neither a generation nor a steering direction.
        self.edges = self.logs / "client-1.edges.log"
        self.prediction = self.logs / "client-1.prediction.log"
        self.samples = self.logs / "client-1.sample.log"
        host = []
        for seq in range(14):
            tick = seq + 1
            pairs = f"71 {seq} 53 {seq}" if seq else "0 0 0 0"
            jump = 16 if seq in (3, 6, 9, 10) else 0
            host.extend((f"SAMPLES {tick} {pairs} 0 0 0 0",
                         f"KEYS {tick} {jump + 1} {jump + 2} 0 0",
                         f"STATE {tick} 1 2 3 1 4 5 6", f"WORLD {tick} 4 5 0 0"))
        self.world.write_text("\n".join(host) + "\n", encoding="ascii")
        for client, seat in ((1, 2), (2, 1)):
            timing, returns, edges = [], [], [f"EDGE 1 0 {seat} 1 1 {seat}"]
            for seq in range(1, 14):
                epoch = 1 if seq < 6 else 2
                mask = seat + (16 if seq in (3, 6, 9, 10) else 0)
                step = 2 * seq
                timing.append(f"SENT {seq} {mask} {seq} {step} {epoch} {seat}")
                timing.append(f"ACK {seq} {seq+1} {step} {seq} {epoch} {seat}")
                returns.append(f"SAMPLE {seq+1} {seat} {seq}")
                if seq in (3, 6, 9):
                    # Two one-step taps across a reset and one longer hold.
                    start = 0 if seq == 6 else seat
                    end = step + (3 if seq == 9 else 1)
                    edges.extend((f"EDGE {step} {start} {mask} {seq} {epoch} {seat}",
                                  f"EDGE {end} {mask} {seat} {seq+1} {epoch} {seat}"))
            for kind, lines in (("prediction", timing), ("sample", returns), ("edges", edges)):
                path = self.logs / f"client-{client}.{kind}.log"
                path.write_text("\n".join(lines) + "\n", encoding="ascii")

    def change(self, file, old, new):
        data = file.read_text(encoding="ascii")
        self.assertIn(old, data)
        file.write_text(data.replace(old, new, 1), encoding="ascii")

    def drop_return(self, seq):
        self.change(self.samples, f"SAMPLE {seq+1} 2 {seq}\n", "")
        epoch = 1 if seq < 6 else 2
        self.change(self.prediction, f"ACK {seq} {seq+1} {seq*2} {seq} {epoch} 2\n", "")

    def verify_loss(self, **expected):
        observed = check_edges(self.world, self.logs, 2)
        self.assertEqual(observed[1]["delivered"], 2)
        for key, value in expected.items():
            self.assertEqual(observed[2][key], value, key)
        with self.assertRaisesRegex(ValueError, "delivery for P2"):
            check_edges(self.world, self.logs, 2, require_delivery=True)

    def test_taps_across_reset_exclude_long_holds(self):
        result = check_edges(self.world, self.logs, 2, require_delivery=True)
        for seat, generation in ((1, 71), (2, 53)):
            self.assertEqual(result[seat], dict(
                generation=generation, captured=2, sent=2, sampled=2, acknowledged=2,
                longer_holds=1, rising_edges=2, unmatched_rises=0, delivered=2,
                lost_before_send=0, lost_before_host=0, lost_before_ack=0))

    def test_tap_between_sends(self):
        self.change(self.edges, "EDGE 6 ", "EDGE 3 2 18 2 1 2\nEDGE 4 18 2 2 1 2\nEDGE 6 ")
        self.verify_loss(captured=3, sent=2, lost_before_send=1)

    def transfer(self):
        (self.logs / "first.trace").write_text("BOUNDARY 3 TEST_EXIT Water_10 0\n")
        for i, seat in ((1, 2), (2, 1)):
            path = self.logs / f"client-{i}.prediction.log"
            for seq in (3, 9, 10):
                self.change(path, f"SENT {seq} {16+seat} ", f"SENT {seq} {seat} ")
            path = self.logs / f"client-{i}.edges.log"
            path.write_text("".join(path.read_text().splitlines(keepends=True)[:5]))
        for tick in (4, 10, 11):
            self.change(self.world, f"KEYS {tick} 17 18", f"KEYS {tick} 1 2")
        return transfer_boundary(self.logs, "Water_10")

    def test_loading_taps_need_an_actual_reset_and_clean_next_map(self):
        tick = self.transfer()
        proof = check_edges(self.world, self.logs, 2, require_delivery=True, transfer_tick=tick)
        for row in proof.values():
            self.assertEqual((row["blocked_loading"], row["delivered"]), (1, 1))
        self.change(self.world, "KEYS 4 1 2", "KEYS 4 1 18")
        self.change(self.prediction, "SENT 3 2 ", "SENT 3 18 ")
        with self.assertRaisesRegex(ValueError, "non-neutral jump"):
            check_edges(self.world, self.logs, 2, transfer_tick=tick)

    def test_sent_loading_press_rejected_even_without_any_receipt(self):
        tick = self.transfer()
        self.drop_return(3)
        self.change(self.world, "SAMPLES 4 71 3 53 3", "SAMPLES 4 71 3 0 0")
        self.change(self.prediction, "SENT 3 2 ", "SENT 3 18 ")
        with self.assertRaisesRegex(ValueError, "sent a loading jump"):
            check_edges(self.world, self.logs, 2, transfer_tick=tick)

    def test_wrong_transfer_and_missing_reset_do_not_excuse_losses(self):
        self.transfer()
        with self.assertRaisesRegex(ValueError, "Missing unique"):
            transfer_boundary(self.logs, "Morb_00")
        with self.assertRaisesRegex(ValueError, "distinct loading"):
            check_edges(self.world, self.logs, 2, transfer_tick=2)

    def test_sent_but_coalesced_before_host(self):
        self.drop_return(3)
        self.change(self.world, "SAMPLES 4 71 3 53 3", "SAMPLES 4 71 3 53 2")
        self.change(self.world, "KEYS 4 17 18", "KEYS 4 17 2")
        self.verify_loss(sent=2, sampled=1, lost_before_host=1, rising_edges=1)

    def test_missing_press_window_uses_claim_and_slot(self):
        (self.logs / "relay.input.log").write_text(
            "RECV 100 2 53 3 18 3 3 OK\nCOMMIT 120 2 53 3 18 3 53 EDGE\n"
            "COMMIT 130 2 71 3 18 3 71 EDGE\nCOMMIT 21000120 2 53 4 2 6 53 OK\n")
        (self.logs / "native.input.log").write_text(
            "POLL 121 1 3 71 17 0 OK 0\nPOLL 195 2 2 53 2 1 OK 0\nFRAME 200 4\n"
            "POLL 21000120 2 4 53 2 0 OK 0\n")
        self.drop_return(3)
        self.change(self.world, "SAMPLES 4 71 3 53 3", "SAMPLES 4 71 3 53 2")
        self.change(self.world, "KEYS 4 17 18", "KEYS 4 17 2")
        missed, = check_edges(self.world, self.logs, 2)[2]["missed"]
        self.assertEqual((missed["mailbox_ms"], missed["next_tick"], missed["next_seq"]), (21.,6,4))
        self.assertEqual(missed["polls_between_commits"], [(2,53,"OK")])

    def test_same_sequence_and_mask_under_another_generation(self):
        self.drop_return(3)
        self.change(self.world, "SAMPLES 4 71 3 53 3", "SAMPLES 4 71 3 71 3")
        self.verify_loss(sampled=1, lost_before_host=1, rising_edges=1)

    def test_sampled_without_return(self):
        self.drop_return(3)
        self.verify_loss(sampled=2, acknowledged=1, lost_before_ack=1, rising_edges=2)

    def test_return_may_be_later_than_the_rising_sample(self):
        self.drop_return(3)
        self.change(self.world, "SAMPLES 5 71 4 53 4", "SAMPLES 5 71 4 53 3")
        self.change(self.world, "KEYS 5 1 2", "KEYS 5 1 18")
        self.change(self.samples, "SAMPLE 5 2 4", "SAMPLE 5 2 3")
        self.change(self.prediction, "ACK 4 5 8 4 1 2", "ACK 3 5 8 4 1 2")
        self.assertEqual(check_edges(self.world, self.logs, 2, require_delivery=True)[2]["delivered"], 2)

    def test_return_cannot_confirm_a_later_reuse_of_the_same_sequence(self):
        self.drop_return(5)
        self.drop_return(8)
        self.change(self.world, "SAMPLES 6 71 5 53 5", "SAMPLES 6 71 5 71 5")
        self.change(self.world, "KEYS 6 1 2", "KEYS 6 1 18")
        self.change(self.world, "SAMPLES 9 71 8 53 8", "SAMPLES 9 71 8 53 6")
        self.change(self.world, "KEYS 9 1 2", "KEYS 9 1 18")
        self.verify_loss(acknowledged=2, rising_edges=2, delivered=1)

    def test_two_sampled_taps_but_no_release_between_them(self):
        for seq in (4, 5):
            self.drop_return(seq)
            self.change(self.world, f"SAMPLES {seq+1} 71 {seq} 53 {seq}",
                        f"SAMPLES {seq+1} 71 {seq} 53 3")
            self.change(self.world, f"KEYS {seq+1} 1 2", f"KEYS {seq+1} 1 18")
        self.verify_loss(sampled=2, acknowledged=2, rising_edges=1, delivered=1)

    def test_heartbeat_ack_cannot_replace_the_rising_sequence(self):
        self.drop_return(3)
        self.change(self.prediction, "SENT 4 2 4 8", "SENT 4 18 4 6")
        self.change(self.world, "KEYS 5 1 2", "KEYS 5 1 18")
        self.verify_loss(acknowledged=2, rising_edges=2, delivered=1)

    def test_repeated_rise_cannot_replace_a_missing_rise(self):
        self.drop_return(5)
        self.change(self.world, "SAMPLES 6 71 5 53 5", "SAMPLES 6 71 5 53 3")
        self.change(self.world, "KEYS 6 1 2", "KEYS 6 1 18")
        self.verify_loss(rising_edges=2, delivered=0)

    def test_unattributed_jump_fails_even_with_all_taps_delivered(self):
        self.drop_return(1)
        self.change(self.world, "SAMPLES 2 71 1 53 1", "SAMPLES 2 71 1 0 0")
        self.change(self.world, "KEYS 2 1 2", "KEYS 2 1 18")
        self.verify_loss(unmatched_rises=1, delivered=2)

    def test_no_assumed_neutral_when_previous_keys_are_missing(self):
        self.drop_return(2)
        self.change(self.logs / "client-2.sample.log", "SAMPLE 3 1 2\n", "")
        self.change(self.logs / "client-2.prediction.log", "ACK 2 3 4 2 1 1\n", "")
        self.change(self.world, "KEYS 3 1 2 0 0\n", "")
        result = check_edges(self.world, self.logs, 2)
        self.assertEqual([row["rising_edges"] for row in result.values()], [1, 1])
        with self.assertRaisesRegex(ValueError, "delivery for P2"):
            check_edges(self.world, self.logs, 2, require_delivery=True)

    def test_inconsistent_capture_or_return_is_invalid_even_in_observation_mode(self):
        self.change(self.edges, "EDGE 6 2 18", "EDGE 6 2 17")
        with self.assertRaises(ValueError):
            check_edges(self.world, self.logs, 2)
        self.change(self.edges, "EDGE 6 2 17", "EDGE 6 2 18")
        self.change(self.world, "SAMPLES 4 71 3 53 3", "SAMPLES 4 71 3 71 3")
        with self.assertRaises(ValueError):
            check_edges(self.world, self.logs, 2)


if __name__ == "__main__":
    unittest.main()
