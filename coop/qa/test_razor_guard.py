"""Offline pilot 13 regressions. Use only frames and input packets."""
from contextlib import redirect_stdout
from io import BytesIO, StringIO
import math
import os
import unittest
from unittest.mock import patch

from qa import razor_live as live
from qa.test_razor_live import frame
from qa.test_razor_slalom import tube


def close():
    # mkzqtvmn 15930; P3 still alive and on foot, in the path of #20.
    f = frame(15930, 56, 60)
    f[b"EXTRA"][1:5] = b"3.91255808 123.702652 -0.781463981 3".split()
    f[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,56,60,-2.1503,136.745,-0.490875"
    f[b"KEYS"] = b"0 0 0 0 32307 13981 32135 30947 14 8323073 0 524289".split()
    return f


class Guard(unittest.TestCase):
    def test_p4_waits_for_run_then_releases_inside_the_original_drain(self):
        f = frame(5046, 60, 60)
        f[b"KEYS"] += [b"0"]*4
        f[b"EXTRA"][6:9] = b"1.92560267 174.930115 -0.781463981".split()
        f[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,60,60,1.63,106.4,0"
        for t, clip, held, fire in (
                (5046, 59, 1, False), (5049, 59, 1, False), (5049, 2, 1, True),
                (5052, 2, 1, True), (5052, 192, 33, True), (5052, 192, 1, False),
                (5055, 192, 33, True), (5058, 2, 1, False), (5076, 2, 1, False)):
            f[b"KEYS"][3] = b"%d" % held
            f[b"KEYS"][11] = b"%d" % ((clip << 16)+1)
            mask, heading = live.command(t, 4, f, live.GUARD)
            self.assertEqual(mask, live.UP | (live.FIRE if fire else 0))
            self.assertEqual(heading, live.command(t, 4, f, live.SLALOM)[1])
        for seat in (1, 2, 3):
            for t in range(5013, 5079, 3):
                self.assertEqual(live.command(t, seat, f, live.GUARD),
                                 live.command(t, seat, f, live.SLALOM))
        f[b"KEYS"][7] = b"32769"  # facing away
        self.assertEqual(live.command(5049, 4, f, live.GUARD)[0], live.UP)
        f[b"KEYS"] = [b"1"]*8  # no published animation
        self.assertEqual(live.command(5049, 4, f, live.GUARD)[0], live.UP)

    def test_escape_moves_away_and_off_axis_on_either_side(self):
        for sign in (-1, 1):
            f = close()
            f[b"EXTRA"][1:3] = [b"%d" % (2+sign*4), b"120"]
            f[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,56,60,2,135,0"
            mask, heading = live.command(15930, 3, f, live.GUARD)
            self.assertEqual(mask, live.UP)
            theta = (heading-1)*math.tau/65536
            self.assertGreater(-sign*math.cos(theta), .75)
            self.assertLess(-math.sin(theta), 0)

    def test_escape_respects_live_seat_mount_phase_and_boundary(self):
        f = close()
        self.assertEqual(live.command(15930, 3, f, live.SLALOM)[0], 0)
        self.assertEqual(live.command(15930, 3, f, live.GUARD)[0], live.UP)
        for k, i, v in ((b"LIFE", 0, b"4"), (b"ACTIVE", 0, b"7"), (b"EGATE", 0, b"1"),
                        (b"SCENE", 0, b"1"), (b"EXTRA", 4, b"0"), (b"EXTRA", 3, b"194"),
                        (b"WORLD", 4, f[b"WORLD"][4].replace(b",56,", b",54,"))):
            g = close()
            g[k][i] = v
            self.assertEqual(live.command(15930, 3, g, live.GUARD), (0, 1))
        f[b"VEHICLE"] = tube()[b"VEHICLE"]
        self.assertEqual(live.command(15930, 3, f, live.GUARD), (0, 1))
        for k, i, v in ((b"EXTRA", 4, b"6"), (b"EXTRA", 2, b"86"),
                        (b"EXTRA", 1, b"31"), (b"WORLD", 4, f[b"WORLD"][4].replace(b",56,", b",58,"))):
            g = close()
            g[k][i] = v
            self.assertEqual(live.command(15930, 3, g, live.GUARD),
                             live.command(15930, 3, g, live.SLALOM))

    def test_peer_rejects_stale_policy_even_with_valid_sequence(self):
        stream = BytesIO(b"\n".join((b"ID 3", *live.HELLO, b"INPUTT 1 0 0 1",
                                     b"LEVEL 1 Rhop_10"))+b"\n")
        stream.name = "peer-3.log"
        peer = live.Peer(stream, 3, live.GUARD)
        old = live.packet(2, 15930, 3, close(), live.SLALOM).rstrip()
        with self.assertRaisesRegex(ValueError, "unexpected P3 command"):
            peer.input(old, 15930, close())
        self.assertEqual(live.OPENING_CYCLES[live.GUARD], 2)

    def test_new_revision_still_uses_slalom_and_sample_rearm(self):
        f = tube()
        p = live.FlightPilot(live.GUARD)
        for t in range(31002, 31020, 3):
            self.assertEqual(live.command(t, 1, f, p.revision, p), (0, 1))
        self.assertEqual(live.command(31020, 1, f, p.revision, p), (live.RIGHT, 1))
        p.observe(f, 0)
        self.assertEqual(live.command(31023, 1, f, p.revision, p), (0, 1))

    @unittest.skipUnless(os.name == "nt", "record CLI requires Windows")
    def test_guard_opt_in_still_fails_without_departure(self):
        with patch.object(live, "record", return_value="offline") as record, \
                patch.object(live, "audit", return_value=dict(victory=False)), redirect_stdout(StringIO()):
            self.assertEqual(live.main(["--record", "--pilot-guard", "--frames", "52000",
                                        "--require-departure"]), 1)
            record.assert_called_once_with(52000, 13)
