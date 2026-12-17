"""Pilot 12: synthetic wire observations, no native session."""
from contextlib import redirect_stdout
from io import StringIO
import os
import unittest
from unittest.mock import patch

from qa import razor_live as live
from qa.test_razor_live import mounted


def tube():
    f = mounted()
    f[b"VEHICLE"][7:16] = b"-70 -9 -436 -32767 0 0 0 -32767 0".split()
    f[b"STATE"][:3] = f[b"VEHICLE"][7:10]
    f[b"WORLD"][4:] = [
        b"20,Rhop,SUN_Rhop_MK1,110,5,60,-66,131,-309",
        b"21,gen_shoot_zde,OLD_shoot_zde,46,0,0,-37,132,-285",
        b"22,gen_shoot_zde,OLD_shoot_zde,46,0,0,-94,130,-286",
        b"25,boule_magique,OLD_boule_energ,46,3,3,-70,-9,-436",
        b"30,placlave,FRH_Plaque_lave,46,124,124,-61,224,-443"]
    return f


class Slalom(unittest.TestCase):
    def test_return_is_p1_only_and_needs_an_active_tide(self):
        for active in (True, False):
            f = tube()
            if not active:
                f[b"WORLD"].pop()
            ends = []
            for rev in (live.CLIMB, live.SLALOM):
                p = live.FlightPilot(rev)
                for t in range(31002, 31020, 3):
                    self.assertEqual(live.command(t, 1, f, rev, p), (0, 1))
                for seat in (2, 3, 4):
                    self.assertEqual(live.command(31020, seat, f, rev, p), (0, 1))
                ends.append(live.command(31020, 1, f, rev, p)[0])
            if active:
                self.assertEqual(ends, [live.RIGHT | live.DOWN, live.RIGHT])
            else:
                self.assertEqual(ends[0], ends[1])

    def test_turn_does_not_override_sample_rearm_or_mount_gate(self):
        f, p = tube(), live.FlightPilot(live.SLALOM)
        p.observe(f, 80)
        for t in range(31002, 31023, 3):
            mask, _ = live.command(t, 1, f, p.revision, p)
        self.assertTrue(mask)
        p.observe(f, 0)
        for t, seq, key in ((31023, 80, 0), (31026, 81, mask)):
            f[b"KEYS"][0] = b"%d" % key
            p.observe(f, seq)
            self.assertEqual(live.command(t, 1, f, p.revision, p), (0, 1))
        f[b"KEYS"][0] = b"0"
        p.observe(f, 82)
        self.assertEqual(live.command(31029, 1, f, p.revision, p), (mask, 1))
        f[b"VEHICLE"][6] = b"6"
        self.assertEqual(live.command(31032, 1, f, p.revision, p), (0, 1))

    def test_falling_shell_must_settle_before_dive_pulses(self):
        f, p = tube(), live.FlightPilot(live.SLALOM)
        for t in range(31002, 31023, 3):
            live.command(t, 1, f, p.revision, p)
        p.pulse = 30720
        # Point vertically down at #20, then cross the -390 exit height
        # again. Stay in the shaft and track the moving lava surface.
        f[b"VEHICLE"][10:16] = b"-32767 0 0 0 0 32767".split()
        f[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,5,60,-66,131,-425"
        for t, z in ((31023, -389), (31026, -391), (31029, -393)):
            pos = b"-66 131 %d" % z
            f[b"VEHICLE"][7:10] = f[b"STATE"][:3] = pos.split()
            f[b"WORLD"][7] = b"25,boule_magique,OLD_boule_energ,46,3,3,"+pos.replace(b" ", b",")
            if t == 31029:
                f[b"WORLD"][4] = f[b"WORLD"][4].replace(b"-425", b"-443")
            mask, _ = live.command(t, 1, f, p.revision, p)
            self.assertEqual(bool(mask & live.FIRE), t == 31029)

    @unittest.skipUnless(os.name == "nt", "record CLI requires Windows")
    def test_cli_is_opt_in(self):
        with patch.object(live, "record", return_value="offline") as record, \
                patch.object(live, "audit", return_value=dict(victory=False)), redirect_stdout(StringIO()):
            for switch, rev in (("--pilot-climb", 11), ("--pilot-slalom", 12)):
                self.assertEqual(live.main(["--record", switch, "--frames", "52000",
                                            "--require-departure"]), 1)
                record.assert_called_with(52000, rev)
