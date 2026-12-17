"""Replay the read-only T175 capture and alter individual observations in memory."""
from copy import copy
import os
from pathlib import Path
import unittest

from qa import razor_flight as flight


CAPTURE = Path(os.environ.get("T175_CAPTURE", "buildlogs/evidence/diagnostic-razor-h____0r0"))
STOP, HAND, NEXT, DEATH = 28784, 28786, 28787, 28819


@unittest.skipUnless(CAPTURE.is_dir(), "T175 capture absent")
class Handback(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        r = cls.r = flight.recording(CAPTURE)
        r.death = next(t for t, f in r.frames.items() if f.dead == 15)
        timeline = flight.ri.timeline(r)
        cls.ride = {}
        cls.args = flight.branch(r, timeline["left_playback"], timeline["phase8"], cls.ride)

    def replay(self, *, frames=None, ops=None, visit=None, args=None):
        # Share the full parsed capture. Replace only selected observations.
        from collections import ChainMap
        r = copy(self.r)
        r.frames = ChainMap(frames or {}, r.frames)
        r.ops = ChainMap(ops or {}, r.ops)
        if visit:
            r.visit = dict(r.visit, **visit)
        out = self.ride.copy()
        flight.outcome(r, *(args or self.args), out)
        return r.lava_clamp, out

    def test_paired_crash_geometry_only(self):
        clamp, ride = self.replay()
        self.assertEqual(clamp, dict(rise=28425, stop=STOP, hand=HAND, displaced=NEXT, z=-439.994873046875))
        self.assertEqual((ride["ray_main"], ride["callback"], ride["loss"], ride["wipe"]),
                         (NEXT, 24, DEATH, 28908))
        self.assertEqual(ride["default_placement"], dict(wait=NEXT, milliseconds=500, accepted=DEATH))
        self.assertNotIn("release", ride)

    def test_missing_stale_or_forged_plate(self):
        frames = self.r.frames
        for t, value in ((28424, None), (28500, frames[28501].lava), (HAND, None),
                         (NEXT, frames[STOP-1].lava), (NEXT+1, None),
                         (NEXT, frames[NEXT].lava.replace(b",46,", b",42,")),
                         (NEXT, frames[NEXT].lava.replace(b"placlave", b"other")),
                         (NEXT, frames[NEXT].lava.replace(b"-439.995", b"-439.994"))):
            with self.subTest(t=t, plate=value), self.assertRaisesRegex(ValueError, "#30 plate"):
                self.replay(frames={t: frames[t]._replace(lava=value)})
        with self.assertRaisesRegex(ValueError, "#30 I3"):
            self.replay(visit={"rows": [row for row in self.r.visit["rows"] if row[2][1] != 30]})

    def test_mismatched_shell_or_ray(self):
        f = self.r.frames
        for t, change in (
                (NEXT, dict(shell=None)), (NEXT+1, dict(shell=None)),
                (HAND, dict(shell=f[NEXT].shell)), (NEXT, dict(vehicle=flight.ZERO)),
                (NEXT, dict(xyz=(*f[NEXT].xyz[:2], -439.995))),
                (NEXT+1, dict(xyz=f[HAND].xyz)), (HAND, dict(xyz=(*f[HAND].xyz[:2], -440.2))),
                (HAND, dict(xyz=(*f[HAND].xyz[:2], -470))),
                (HAND-1, dict(xyz=(*f[HAND-1].xyz[:2], -439.5)))):
            with self.subTest(t=t, change=change), self.assertRaises(ValueError):
                self.replay(frames={t: f[t]._replace(**change)})
        # Even two identical fabricated WORLD rows must fail at wire precision.
        for index, value in ((0, b"52"), (2, b"other"), (3, b"10"), (4, b"5"),
                             (6, b"-195.627"), (7, b"114.952"), (8, b"-439.996")):
            shell = f[NEXT].shell.copy()
            shell[index] = value
            with self.subTest(index=index), self.assertRaises(ValueError):
                self.replay(frames={t: f[t]._replace(shell=shell) for t in (NEXT, NEXT+1)})

    def test_wrong_branch_dispatch_and_wait(self):
        for t, name in ((STOP, "eProc_ChangeOneCustomBit"), (HAND, "eCond_HitByCollider"),
                        (HAND, "eProc_SetMainActor"), (HAND, "eProc_FixePositionPerso"),
                        (NEXT, "RAZOR_LOSS_WAIT"), (NEXT+5, "eMetaAction_FrozenWait"),
                        (DEATH, "RAZOR_NULL_P92")):
            altered = [op for op in self.r.ops[t, 24] if op[1] != name]
            with self.subTest(t=t, name=name), self.assertRaises(ValueError):
                self.replay(ops={(t, 24): altered})
        phases, flags, swaps = self.args
        for route, changes in (
                ([(STOP, 13, 6), (HAND, 6, 5)], flags+[(HAND, 1, 0)]),
                ([(HAND, 13, 12), (HAND, 12, 20)], flags),
                ([(STOP, 13, 15), (HAND-1, 15, 12), (HAND, 12, 20)], flags),
                (phases+[(HAND+1, 20, 19)], flags), (phases, flags+[(HAND, 1, 0)])):
            with self.subTest(route=route), self.assertRaises(ValueError):
                self.replay(args=(route, changes, swaps))
        with self.assertRaisesRegex(ValueError, "Ray queue"):
            self.replay(args=(phases, flags, swaps[:-1]))


@unittest.skipUnless(CAPTURE.is_dir(), "T175 capture absent")
class InputGates(unittest.TestCase):
    def test_recorded_failures_stay_blocking(self):
        for strict, error in ((False, "missing or stale pilot sample at 21778"),
                              (True, "P4 POLL disagrees with latest COMMIT at 27982")):
            with self.subTest(strict=strict):
                result = flight.audit(CAPTURE, input_audit=strict)
                self.assertEqual(result["missing"], [error])
                self.assertTrue(result["partial"])
                self.assertFalse(any(result[k] for k in ("flight_verified", "handback_verified",
                    "loss_verified", "mounted_pilot_verified", "shared_verified", "victory")))
                if not strict:
                    self.assertEqual(result["life"]["lava_clamp"]["displaced"], NEXT)


if __name__ == "__main__":
    unittest.main()
