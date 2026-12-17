"""Transfer assertions use the actual assigned seat, independently of launch order."""
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest

if __package__:
    from .input_transfer import audit_transfer
else:
    from input_transfer import audit_transfer


class TransferAudit(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.logs = Path(tmp.name)
        self.row = SimpleNamespace(client=1, seat=3, generation=27, sent={
            (4,101):(0,10,5), (5,102):(0,11,8), (5,103):(32,13,9)})
        (self.logs/"client-1.edges.log").write_text(
            "EDGE 5 0 16 10 4 3\nEDGE 6 16 0 10 4 3\nEDGE 9 0 32 13 5 3\n")
        self.relay = self.logs / "relay.input.log"
        self.relay.write_text(
            "RECV 450 3 27 101 0 10 10 STALE\nCOMMIT 460 3 27 101 0 10 0 STALE\n"
            "RECV 500 3 27 102 0 11 11 OK\nCOMMIT 510 3 27 102 0 11 27 OK\n"
            "RECV 600 3 27 103 32 13 13 OK\nCOMMIT 610 3 27 103 32 13 27 OK\n")
        self.native = self.logs/"native.input.log"
        self.native.write_text(
            "FRAME 400 10\nPOLL 470 3 101 0 0 0 OK 0\nFRAME 490 11\n"
            "POLL 520 3 102 27 0 0 OK 0\nFRAME 530 12\nFRAME 580 13\n"
            "POLL 620 3 103 27 32 0 OK 0\nFRAME 630 14\n")
        self.keys = {t:(0,0,32 if t==14 else 0,0) for t in range(11,15)}
        self.samples = {t:(0,0,0,0,27,102,0,0) for t in range(12,14)}
        self.samples.update({11:(0,)*8, 14:(0,0,0,0,27,103,0,0)})

    def audit(self):
        return audit_transfer(self.logs, self.row, self.keys, self.samples, 10, 4)

    def test_inert_generation_zero_then_fresh_input(self):
        self.assertEqual(self.audit(), dict(first_active=14, first_receipt=12,
                                             neutral_polls=2, stale_commits=1))

    def test_unsampled_guest_action_during_loading(self):
        self.row.sent[4,101] = (32,10,5)
        with self.assertRaisesRegex(ValueError, "early guest"):
            self.audit()

    def test_no_stale_neutral_receipt_even_if_unacknowledged(self):
        self.samples[11] = (0,0,0,0,27,101,0,0)
        with self.assertRaisesRegex(ValueError, "unverified host"):
            self.audit()

    def test_host_direction_without_receipt(self):
        self.keys[11] = (0,0,8,0)
        with self.assertRaisesRegex(ValueError, "unverified host"):
            self.audit()

    def test_relay_must_strip_stale_generation(self):
        self.relay.write_text(self.relay.read_text().replace("10 0 STALE","10 27 STALE"))
        with self.assertRaisesRegex(ValueError, "stale mailbox"):
            self.audit()

    def test_raw_poll_rejects_stale_action_even_if_keys_suppress_it(self):
        self.native.write_text(self.native.read_text().replace("101 0 0", "101 0 32"))
        with self.assertRaisesRegex(ValueError, "cross-map native"):
            self.audit()

    def test_missing_native_frame(self):
        self.native.write_text(self.native.read_text().replace("FRAME 580 13\n",""))
        with self.assertRaisesRegex(ValueError, "discontinuous"):
            self.audit()

    def test_early_native_action_cannot_use_later_receipt(self):
        self.native.write_text(self.native.read_text().replace("101 0 0", "103 27 32"))
        with self.assertRaisesRegex(ValueError, "early raw"):
            self.audit()

    def test_missing_new_map_relay_write(self):
        self.relay.write_text(self.relay.read_text().split("COMMIT 610")[0])
        with self.assertRaisesRegex(ValueError, "uncommitted"):
            self.audit()

    def test_missing_fresh_neutral_write(self):
        self.relay.write_text(self.relay.read_text().replace("COMMIT 510 3 27 102 0 11 27 OK\n",""))
        with self.assertRaisesRegex(ValueError, "missing fresh neutral"):
            self.audit()

    def test_stale_neutral_poll_cannot_replace_fresh_poll(self):
        self.native.write_text(self.native.read_text().replace("102 27 0", "101 0 0"))
        with self.assertRaisesRegex(ValueError, "missing neutral or first"):
            self.audit()

    def test_absent_journals_do_not_downgrade_the_check(self):
        self.relay.unlink()
        with self.assertRaisesRegex(ValueError, "missing relay"):
            self.audit()


if __name__ == "__main__":
    unittest.main()
