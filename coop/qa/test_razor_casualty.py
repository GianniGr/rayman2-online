"""Read-only direct-run regression. Corrupt only private in-memory variants."""
from copy import copy
import os
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import razor_flight as flight, razor_intermission as ri


CAPTURE = Path(os.environ.get("RAZOR_CASUALTY_CAPTURE", flight.live.ROOT /
                              "buildlogs/evidence/diagnostic-razor-8gr74ny9"))


@unittest.skipUnless(CAPTURE.is_dir(), "set RAZOR_CASUALTY_CAPTURE to the pair4 recording")
class Casualty(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.r = flight.recording(CAPTURE)
        with patch.object(flight, "recording", return_value=cls.r):
            cls.report = flight.audit(CAPTURE, shared_required=True)
        cls.h = cls.report["observed"]
        cls.start = cls.h["movie"]["play"]-1

    def changed(self, t, **fields):
        r = copy(self.r)
        r.frames = dict(r.frames)
        r.frames[t] = r.frames[t]._replace(**fields)
        return r

    def ledger(self, old, new):
        r = copy(self.r)
        r.ledger = list(r.ledger)
        r.ledger[r.ledger.index(old)] = new
        return r

    def test_native_casualty_crash_is_not_piloted_flight(self):
        out = self.report
        self.assertIn("casualty_crash", out, out["missing"])
        c = out["casualty_crash"]
        self.assertEqual((c["zero_hp"], c["i44"], c["i45"], c["dead"], c["pause"], c["seconds"]),
                         (9849, 9953, 10293, 10355, 10474, 9))
        self.assertEqual((c["survivor"]["returned"], c["survivor"]["support_seat"]), (9611, 2))
        self.assertEqual((c["crash"], c["wipe"]), (18305, 18427))
        self.assertEqual(c["placement"], dict(wait=18306, milliseconds=500, accepted=18338))
        ride = out["flight"]
        self.assertEqual((ride["passengers"], ride["mounted_ticks"], ride["analog_reads"],
                          ride["rotation_ticks"], ride["directional_ticks"]), (12, 268, 268, 0, 0))
        self.assertTrue(out["native_second_arena"] and out["native_mount_verified"])
        self.assertTrue(out["partial"])
        self.assertFalse(any(out[k] for k in ("shared_verified", "flight_verified", "loss_verified",
                         "mounted_pilot_verified", "intermission_verified", "victory")))
        self.assertIn("directional", " ".join(out["missing"]))

    def test_mask_and_zero_do_not_prove_native_death(self):
        for old, new in [
                ("DEATH_VIEW 9953 2 44 7", "DEATH_VIEW 9954 2 44 7"),
                ("DEATH_VIEW 10293 2 45 21", "DEATH_VIEW 10293 1 45 21"),
                ("DEATH 10354 2", "DEATH 10355 2"),
                ("RECOVER 9611 1 45 106 106", "RECOVER 9611 2 45 106 106"),
                ("PAUSE 10474 1 0", "PAUSE 10475 1 0"),
                ("LIFE 10380 2 10 13 13 1", "LIFE 10380 2 9 13 13 1")]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                flight.casualty(self.ledger(old, new), self.start, self.r.casualty["survivor"])
        for t, change in [(9848, dict(health=(30, 0, 6, 3))), (10354, dict(dead=2)),
                          (9011, dict(xyz=self.r.frames[9010].xyz)),
                          (10355, dict(guests=self.r.frames[10354].guests)),
                          (10414, dict(seconds=(0, 9, 0, 0))), (10415, dict(seconds=(0, 10, 0, 0))),
                          (10473, dict(samples=(1, 3531, 2, 3531, 3, 3531, 4, 3531))),
                          (10475, dict(dead=0)), (18100, dict(seconds=(0, 8, 0, 0))),
                          (18337, dict(health=(25, 0, 0, 3)))]:
            with self.subTest(t=t), self.assertRaises(ValueError):
                flight.casualty(self.changed(t, **change), self.start, self.r.casualty["survivor"])

    def test_no_forged_hit_or_guest_pad(self):
        original = ri.lines
        for name, old, new in [
                ("hurt.log", "9849 2 3 0 65537", "9849 2 3 0 65538"),
                ("incoming.log", "9849 2 100 20", "9849 2 100 25"),
                ("movement.log", "MOVE1 10355 2 2", "MOVE1 10356 2 2"),
                ("movement.log", "MOVE1 10474 3 3", "MOVE1 10474 3 2")]:
            def changed(path):
                rows = original(path)
                return [s.replace(old, new) for s in rows] if path.name.endswith(name) else rows
            with self.subTest(old=old), patch.object(ri, "lines", changed), self.assertRaises(ValueError):
                if name == "movement.log":
                    flight.movement(self.r, self.start, None)
                else:
                    flight.guest_damage(self.r)

    def test_no_survivor_or_movie_bypass(self):
        for bad in (self.ledger("RAZOR_M7 8609 1 1 2147483650 8", "RAZOR_M7 8609 1 2 2147483650 8"),
                    self.changed(10475, keys=(1, 0, 0, 0)),
                    self.changed(18031, samples=(0, 0, 0, 0, 3, 6050, 0, 0)),
                    self.changed(12000, vehicle=flight.ZERO)):
            with self.assertRaises(ValueError):
                ri.check_timeline(bad, dict(self.h), bad.death, shared_required=True)

    def test_no_relaxation_of_mount_or_delayed_wipe(self):
        wrong = self.changed(18033, vehicle=flight.live.MOUNT+self.r.frames[18033].vehicle[7:])
        with self.assertRaisesRegex(ValueError, "mounted"):
            flight.host_mount(wrong, self.report["native"]["events"], {})
        for bad in (wrong, self.ledger("LIFE 10500 2 9 0 0 1", "LIFE 10500 2 9 0 0 0"),
                    self.ledger("DEATH 18337 15", "DEATH 18337 13"),
                    self.changed(18306, health=(27, 0, 3, 3)),
                    self.changed(18427, keys=(0, 0, 1, 0))):
            with self.assertRaises(ValueError):
                ri.check_life(bad, self.h)
        for t in (18306, 18316, 18338):
            bad = copy(self.r)
            bad.ops = dict(self.r.ops)
            bad.ops[t, 24] = bad.ops[t, 24][:-1]
            with self.subTest(t=t), self.assertRaises(ValueError):
                ri.check_life(bad, self.h)


if __name__ == "__main__":
    unittest.main()
