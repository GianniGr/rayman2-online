"""Pilot 14 regressions using only published observations and INPUTT."""
from contextlib import redirect_stdout
from io import BytesIO, StringIO
import os
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import razor_live as live
from qa.test_razor_guard import close
from qa.test_razor_slalom import tube


def west():
    # _enh91mg return, before the catch. No projectile sidecar on the wire.
    f = tube()
    f[b"VEHICLE"][7:16] = (
        b"-180.720551 105.572792 -432.991211 -3957 13701 29501 -32362 1335 -4961").split()
    f[b"STATE"][:3] = f[b"VEHICLE"][7:10]
    f[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,9,60,-66.0298,131.037,-308.737"
    f[b"WORLD"][7] = b"25,boule_magique,OLD_boule_energ,46,3,3,-180.721,105.573,-432.991,96"
    return f


def mounted(f, revision, seat=1):
    p = live.FlightPilot(revision)
    masks = [live.command(t, seat, f, revision, p)[0] for t in range(34428, 34447, 3)]
    return p, masks


class Bank(unittest.TestCase):
    def test_return_requires_a_pursued_rise_and_a_carried_pickup(self):
        f = west()
        self.assertEqual(mounted(f, live.GUARD)[1], [0]*7)
        p, masks = mounted(f, live.BANK)
        self.assertEqual(masks, [0]*6+[live.DOWN | live.RIGHT])
        for seat in (2, 3, 4):
            self.assertEqual(mounted(f, live.BANK, seat)[1], [0]*7)
        for i, old, new in ((4, b",9,60", b",17,60"), (8, b"-443", b"-464"),
                            (7, b"-180.721", b"-234.644")):
            g = west()
            g[b"WORLD"][i] = g[b"WORLD"][i].replace(old, new)
            self.assertEqual(mounted(g, live.BANK)[1], mounted(g, live.GUARD)[1])
        self.assertEqual(mounted(tube(), live.BANK)[1], mounted(tube(), live.GUARD)[1])
        self.assertEqual(live.command(15930, 3, close(), live.BANK), (live.UP,
                         live.command(15930, 3, close(), live.GUARD)[1]))

    def test_lost_sample_still_requires_fresh_neutral_and_exact_mount(self):
        f = west()
        p, masks = mounted(f, live.BANK)
        p.observe(f, 80)
        for t, seq, key in ((34449, 0, 0), (34452, 80, 0), (34455, 81, masks[-1])):
            f[b"KEYS"][0] = b"%d" % key
            p.observe(f, seq)
            self.assertEqual(live.command(t, 1, f, live.BANK, p), (0, 1))
        f[b"KEYS"][0] = b"0"
        p.observe(f, 82)
        self.assertEqual(live.command(34458, 1, f, live.BANK, p), (masks[-1], 1))
        f[b"VEHICLE"][6] = b"12"
        self.assertEqual(live.command(34461, 1, f, live.BANK, p), (0, 1))

    def test_west_exit_keeps_dive_aim_and_waits_for_settlement(self):
        f = west()
        p, _ = mounted(f, live.BANK)
        p.pulse = 34401
        f[b"VEHICLE"][10:16] = b"-32767 0 0 0 0 32767".split()
        for t, z, boss in ((34449, -389, -425), (34452, -391, -425), (34455, -393, -443)):
            pos = b"-110 105 %d" % z
            f[b"VEHICLE"][7:10] = f[b"STATE"][:3] = pos.split()
            f[b"WORLD"][7] = b"25,boule_magique,OLD_boule_energ,46,3,3,"+pos.replace(b" ", b",")
            f[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,9,60,-110,105,%d" % boss
            mask, _ = live.command(t, 1, f, live.BANK, p)
            self.assertEqual(bool(mask & live.FIRE), t == 34455)

    def test_old_steering_cannot_pass_new_packet_replay(self):
        stream = BytesIO(b"\n".join((b"ID 1", *live.HELLO, b"INPUTT 1 0 0 1",
                                     b"LEVEL 1 Rhop_10"))+b"\n")
        stream.name = "peer-1.log"
        peer = live.Peer(stream, 1, live.BANK)
        f = west()
        for seq, tick in enumerate(range(34428, 34446, 3), 2):
            peer.input(b"INPUTT %d 0 %d 1" % (seq, tick), tick, f)
        with self.assertRaisesRegex(ValueError, "unexpected P1 command at 34446"):
            peer.input(b"INPUTT 8 0 34446 1", 34446, f)

    @unittest.skipUnless(os.name == "nt", "record CLI requires Windows")
    def test_opt_in_preserves_audits_and_needs_victory(self):
        args = Path("work"), Path("logs")
        env = live.environment(*args, live.BANK)
        self.assertEqual(env, live.environment(*args, live.GUARD))
        self.assertEqual(env["OSO_INPUT_AUDIT"], "logs")
        with patch.object(live, "record", return_value="offline") as record, \
                patch.object(live, "audit", return_value=dict(victory=False)), redirect_stdout(StringIO()):
            self.assertEqual(live.main(["--record", "--pilot-bank", "--frames", "52000",
                                        "--require-departure"]), 1)
            record.assert_called_once_with(52000, 14)
