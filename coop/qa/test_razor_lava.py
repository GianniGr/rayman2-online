"""Read paired Pilot 11 once, then replace observations in memory only."""
from collections import ChainMap
from copy import copy
import os
from pathlib import Path
import unittest

from qa import razor_flight as flight, razor_lava as lava


CAPTURE = Path(os.environ.get("T176_CAPTURE", "buildlogs/evidence/diagnostic-razor-j3woyial"))
STOP, HAND, NEXT, DEATH = 31786, 31839, 31840, 31872


@unittest.skipUnless(CAPTURE.is_dir(), "T176 capture absent")
class MovingPlate(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        r = cls.r = flight.recording(CAPTURE)
        r.death = next(t for t, f in r.frames.items() if f.dead == 15)
        h = flight.ri.timeline(r)
        cls.ride = {}
        cls.args = flight.branch(r, h["left_playback"], h["phase8"], cls.ride)

    def replay(self, frames=None, ops=None, rows=None, args=None):
        r = copy(self.r)
        r.frames = ChainMap(frames or {}, r.frames)
        r.ops = ChainMap(ops or {}, r.ops)
        if rows is not None:
            r.visit = dict(r.visit, rows=rows)
        out = self.ride.copy()
        flight.outcome(r, *(args or self.args), out)
        return r.lava_clamp, out

    def test_precontact_solution_and_full_hold(self):
        # The independent fit has no access to the crash or later positions.
        r = copy(self.r)
        r.frames = {t: r.frames[t] for t in range(STOP-4, HAND)}
        angle, roll, peak, path = lava.infer(r, STOP, HAND)
        self.assertAlmostEqual(angle, -1.605941, places=5)
        self.assertAlmostEqual(roll, -1.60354, places=5)
        self.assertLess(peak, .0002)
        self.assertLess(path[-1][0], -.82)
        clamp, out = self.replay()
        self.assertEqual((clamp["first_contact"], clamp["paired_heights"], clamp["displaced"]),
                         (HAND, 33, NEXT))
        self.assertEqual(clamp["z"], -429.5926513671875)
        self.assertEqual((out["ray_main"], out["callback"], out["loss"], out["wipe"]),
                         (NEXT, 24, DEATH, DEATH+89))
        self.assertNotIn("release", out)

    def test_wrong_bank_motion_or_pivot(self):
        f = self.r.frames
        # Reverse the transverse axis coherently on the published suffix:
        # same forward speed, opposite bank, impossible observed tumble.
        altered = {}
        for t in range(STOP-3, STOP):
            v = f[t].vehicle.copy()
            v[10:13] = [b"%d" % -int(q) for q in v[10:13]]
            altered[t] = f[t]._replace(vehicle=v)
        with self.assertRaisesRegex(ValueError, "bank replay"):
            self.replay(altered)
        for t in (STOP+1, STOP+29, HAND-1, HAND, NEXT):
            with self.subTest(t=t), self.assertRaises(ValueError):
                x, y, z = f[t].xyz
                self.replay({t: f[t]._replace(xyz=(x+.001, y, z))})
        with self.assertRaisesRegex(ValueError, "first #30 contact"):
            self.replay({HAND: f[HAND]._replace(xyz=(*f[HAND].xyz[:2], -429.592651))})

    def test_paired_contact_cannot_mask_changed_damage(self):
        for t, hp in ((HAND, 28), (NEXT, 30), (DEATH-1, 27)):
            f = self.r.frames[t]
            with self.subTest(t=t), self.assertRaisesRegex(ValueError, "crash HP"):
                self.replay({t: f._replace(health=(hp, *f.health[1:]))})

    def test_wrong_plate_clock_and_truncated_cycle(self):
        f = self.r.frames
        for t in (29879, 30442, 30625, 31001, 31321, STOP+4, HAND, NEXT, DEATH):
            with self.subTest(t=t), self.assertRaisesRegex(ValueError, "#30 step"):
                self.replay({t: f[t]._replace(lava=f[t-1].lava if f[t-1].lava != f[t].lava else None)})
        for t in (30442, 31001, 31321, 31501):
            rows = [row for row in self.r.visit["rows"] if row[1] != t or row[2][1] not in (25, 30)]
            with self.subTest(t=t), self.assertRaises(ValueError):
                self.replay(rows=rows)

    def test_not_current_plate_or_forged_stationary_pose(self):
        f = self.r.frames
        for t in (NEXT, NEXT+15, DEATH-1):
            # Move Ray, #24 and #25 together to the *current* plate.
            following = f[t+1]
            with self.subTest(t=t), self.assertRaisesRegex(ValueError, "displaced #24"):
                self.replay({t: f[t]._replace(xyz=following.xyz, shell=following.shell,
                                             energy=following.energy)})
        shell = f[NEXT].shell.copy()
        shell[8] = b"-429.784"  # would pass an unrestricted stationary XYZ comparison
        with self.assertRaisesRegex(ValueError, "displaced #24"):
            self.replay({NEXT: f[NEXT]._replace(shell=shell)})
        for t in (NEXT, NEXT+20, DEATH, DEATH+89):
            for change in (dict(shell=None), dict(energy=None), dict(lava=None),
                           dict(xyz=(*f[t].xyz[:2], -429.593))):
                with self.subTest(t=t, change=change), self.assertRaises(ValueError):
                    self.replay({t: f[t]._replace(**change)})

    def test_wrong_dispatch_and_callback(self):
        for t, op in ((19268, "eProc_SetMechanicSwim"), (STOP, "eFunc_RandomReal"),
                      (STOP+18, "eProc_RotatePersoAroundYwithOffset"),
                      (HAND, "eProc_RotatePersoAroundXwithOffset"), (HAND, "eCond_HitByCollider"),
                      (HAND, "eProc_SetMainActor"), (HAND, "eProc_SetColliderReal"),
                      (NEXT, "RAZOR_LOSS_WAIT"),
                      (NEXT+17, "eMetaAction_FrozenWait"), (DEATH, "RAZOR_NULL_P92")):
            bad = [row for row in self.r.ops[t, 24] if row[1] != op]
            with self.subTest(t=t, op=op), self.assertRaises(ValueError):
                self.replay(ops={(t, 24): bad})
        phases, flags, swaps = self.args
        with self.assertRaisesRegex(ValueError, "unsupported displaced"):
            self.replay(args=([(STOP+1, 13, 15), *phases[1:]], flags, swaps))
        with self.assertRaisesRegex(ValueError, "Ray queue"):
            self.replay(args=(phases, flags, swaps[:-1]))


if __name__ == "__main__":
    unittest.main()
