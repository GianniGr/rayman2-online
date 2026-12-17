"""Verify exact row selection, ordering and per-seat output bounds."""
from pathlib import Path
import tempfile
import time
import unittest
from unittest.mock import Mock

from net.server import announce_roster
from qa.world_load import audience, replay

SHELL = b"1,Ray,Shell,0,2,3,4,5,6,16"
LIFT = b"2,Auto,Lift,0,3,3,4,5,6"


def frame(tick, obj=SHELL):
    return [b"STATE %d 1 2 3 1 4 5 6\n" % tick,
            b"WORLD %d 1 2 2 0 %s %s\n" % (tick, obj, LIFT)]


def send(peer, tick, obj=SHELL):
    peer.link.output.clear()
    for raw in frame(tick, obj):
        peer.send(raw.split()[0], tick, raw)
    return bytes(peer.link.output).splitlines(keepends=True)[-1]


class WorldLoad(unittest.TestCase):
    def test_explicit_opt_in_and_detail_fallback(self):
        guest, old = audience(2, False)
        old.details = False
        for n in (1, 2):
            self.assertEqual(send(guest, n), frame(n)[-1])
            self.assertEqual(send(old, n), frame(n)[-1].replace(b",16 ", b" "))
        guest.last = guest.window = time.monotonic()
        guest.received = 0
        guest.data_received(b"WREF\n")
        self.assertEqual(send(guest, 3), frame(3)[-1])
        self.assertEqual(send(guest, 4), b"WREF 4 3 1 2 2 0 . .\n")
        self.assertTrue(send(old, 4).startswith(b"WORLD "))

    def test_custody_and_pose_changes_are_literal(self):
        guest, _ = audience(2, True)
        send(guest, 1)
        for tick, detail in enumerate((b"32", b"48", b"64", b"128"), 2):
            changed = SHELL[:-2]+detail
            self.assertEqual(send(guest, tick, changed),
                             b"WREF %d %d 1 2 2 0 %s .\n" % (tick, tick-1, changed))
        moved = changed.replace(b",4,5,", b",4.0001,5,")
        self.assertEqual(send(guest, 6, moved), b"WREF 6 5 1 2 2 0 "+moved+b" .\n")

    def test_full_refresh_after_transfer_gap_wipe_or_ownership_change(self):
        guest, other = audience(2, True)
        send(guest, 58)
        self.assertTrue(send(guest, 59).startswith(b"WREF "))
        self.assertEqual(send(guest, 60), frame(60)[-1])
        self.assertEqual(send(guest, 63), frame(63)[-1])
        for n in (64, 65):
            guest.level_record = b"LEVEL %d Water_10\n" % n
            self.assertEqual(send(guest, n), frame(n)[-1])
        guest.send(b"OWNERS", 66, b"OWNERS 66 8 2 0 0\n")
        self.assertEqual(send(guest, 66), frame(66)[-1])
        self.assertEqual(send(guest, 67), frame(67)[-1])
        self.assertTrue(send(guest, 68).startswith(b"WREF "))
        guest.generations = (1, 7, 0, 0)
        announce_roster({1:guest, 2:other})
        self.assertEqual(send(guest, 69), frame(69)[-1])

    def test_batch_is_bounded_and_votes_flush_after_state(self):
        peer, slow = audience(2, True)
        slow.link = Mock()
        slow.link.is_closing.return_value = False
        slow.link.get_write_buffer_size.return_value = 256*1024
        blocks = [b"LEVEL 1 Water_10\n", *frame(1), b"x"*8192, b"y"*8192]
        for guest in (peer, slow):
            guest.batch = bytearray()
            for block in blocks:
                guest.write(block)
            guest.flush_batch()
        peer.write(b"VOTE 1 7 3 1\n")
        self.assertEqual(peer.link.output, b"".join(blocks)+b"VOTE 1 7 3 1\n")
        self.assertEqual(peer.link.calls, 3)
        slow.link.abort.assert_called()
        slow.link.write.assert_not_called()

    def test_capture_counts_each_seat_and_uses_transfer_boundary(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"session.world.log"
            path.write_bytes(b"".join(row for n in range(1,5) for row in
                                       (b"OWNERS %d 1 2 3 4\n" % n, *frame(n))))
            result = replay(path, [3])
        self.assertEqual(result["references"], 8)
        self.assertLess(result["bytes_after"], result["bytes_before"])
        self.assertEqual((result["writes_after"],result["writes_before"]), (16,48))
