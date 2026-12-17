"""Read-only controls, retail surfaces, and parser vectors. No host."""
import contextlib
import io
import math
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import earned_drop as d


ARCHIVE = d.ROOT/"buildlogs/evidence/learn30-gate-sirot5z9"


class Approach(unittest.TestCase):
    def test_only_bounded_earned_entry(self):
        source = ["--arrival", "A", "--hub", "H", "--earned-from", "E"]
        args = d.parse_args(source)
        self.assertFalse(args.direct)
        for bad in (source[:4], source+["--direct"], source+["--limit", "8001"],
                    ["--audit", "A", "--limit", "120"], ["--checkpoint", "B"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                d.parse_args(bad)

    @unittest.skipUnless((ARCHIVE/"frames.jsonl").exists(), "archived gate unavailable")
    def test_earned_prefix_ends_on_supported_westbound_turn(self):
        report = d.prefix(ARCHIVE)
        self.assertEqual([report[k] for k in ("switch", "key956", "awake", "branch", "changed")],
                         [3886, 4101, 4196, 4376, 4393])
        self.assertEqual((report["old"][0], report["new"][0]), (10, 8))
        self.assertFalse(report["complete"] or report["pulses"] or report["drop_bit"])
        with self.assertRaises(RuntimeError):
            d.audit(ARCHIVE)

    def test_wake_grant_and_drop_are_distinct(self):
        pilot = d.Pilot()
        pilot.branch = 1
        pilot.reached = {name: i for i, (name, *_) in enumerate(d.BRANCH, 2)}
        pos = (-139.9, 184.65, 24.76)

        def step(t, hp, rescue=0, drop=0):
            cells = [0]*45
            cells[26], cells[0] = 384 | rescue, drop
            world = [b""]*4+[f"24,Cage,ARG_CageLums,46,{hp},0,-141.181,178.221,29.2345".encode()]
            pilot.observe(dict(tick=t, cells=cells), world)
            return pilot.return_step(d.Frame(t, [pos]*4, d.IDLE, [1]*4), pos)

        self.assertEqual(step(10, 0), d.IDLE)
        self.assertEqual(step(11, 2), (32, 0, 0, 0))
        self.assertEqual(step(25, 1), d.IDLE)
        self.assertEqual(step(76, 1), (32, 0, 0, 0))
        self.assertEqual(step(98, 0, d.RESCUE), d.IDLE)
        self.assertIsNone(pilot.contact)
        self.assertEqual(step(140, 0, d.RESCUE, d.DROP), d.IDLE)
        step(184, 0, d.RESCUE, d.DROP)
        self.assertIsNone(pilot.stop)
        step(185, 0, d.RESCUE, d.DROP)
        self.assertEqual(pilot.stop, "observation_end")
        with self.assertRaisesRegex(RuntimeError, "Unexpected key"):
            d.Pilot().observe(dict(tick=1, cells=[d.DROP]+[0]*44), [])


@unittest.skipUnless((d.ROOT/"patched/local.json").exists(), "PC data unavailable")
class Retail(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.faces, cls.links = d.retail()

    def test_branch_support_and_counterexample_on_adjacent_wall(self):
        with patch.object(d, "retail", return_value=(self.faces, self.links)):
            report = d.geometry()
        self.assertEqual(report["support"][-4:], ["0x5ee98:24", "0x5ee98:18", "0x5ee98:29", "0x5ee98:19"])
        self.assertAlmostEqual(report["horizontal_miss"], 2.237, places=3)
        self.assertTrue(d.lined_up(report["turn"], 270))
        # A closer point also on face 19 looks good in XY but is occluded.
        idx, pos = d.floor(self.faces, -141, 183.65)
        self.assertEqual(idx, (0x5ee98, 19))
        self.assertFalse(d.lined_up(pos, d.bearing(pos, d.CENTER)))
        hits = sorted(d.intersections(self.faces, d.add(pos, (0, 0, 1), 1.64), d.CENTER))
        self.assertEqual([face for _, face, _ in hits], [(0x534c8, 107), (0x534c8, 113)])
        self.assertGreater(math.dist(hits[0][2], d.CENTER), 2.7)

    def test_steering_with_delayed_heading_on_decoded_branch(self):
        # Sensitivity check only: integrate compass requests from the archived
        # turn, projecting each step onto retail support. No simulated credit.
        for delay in (1, 2, 3):
            pilot = d.Pilot()
            pilot.branch, pilot.hp = 4393, 2
            x, y = -106.934952, 216.240952
            yaw = d.facing(48451)
            pending = [8]*delay
            for t in range(4393, 5100):
                _, pos = d.floor(self.faces, x, y)
                basis = round((yaw+90)%360/360*65536)+1
                frame = d.Frame(t, [pos]*4, d.IDLE, [basis]*4)
                command = pilot.return_step(frame, pos)
                if command[0] & d.FIRE:
                    break
                pending.append(command[0])
                direction = pending.pop(0)
                if direction:
                    target = d.route.COMPASS.index(direction)*45-90
                    yaw = (yaw+.21*((target-yaw+180)%360-180))%360
                    x += .135*math.cos(math.radians(yaw))
                    y += .135*math.sin(math.radians(yaw))
            self.assertEqual(pilot.pulses, [t])
            self.assertIsNone(pilot.contact)
            start = d.add(pos, (0, 0, 1), 1.64)
            self.assertFalse(list(d.intersections(self.faces, start, d.CENTER)))


class Receipts(unittest.TestCase):
    def setUp(self):
        self.wire = {t: 100+t for t in range(1, 86)}
        self.rescue = dict(fire=112, hit=126, grant=126, delta=[384, 1408, 2, 3])
        self.lines = [r.split() for r in (
            "YELLOW Learn_30 2 34 3 50 49", "CONTACT Learn_30 2 34 1 1 1 1 0 1", "KEYBIT 7 0 0 64",
            "YELLOW Learn_30 9 23 3 49 48", "CONTACT Learn_30 9 23 1 1 1 2 0 2", "KEYBIT 8 0 64 192",
            "CONTACT Learn_30 26 24 2 1 1 2 1 2", "GLUM Learn_30 40 1 27 3 24 843 12 1 48 47 2 3 3 3")]
        self.samples = {}
        for t in self.wire.values():
            cells = [0]*45
            cells[0] = 0 if t < 102 else 64 if t < 109 else 192 if t < 140 else 2240
            cells[26] = 384 if t < 126 else 1408
            cells[29] = 0 if t < 107 else 1 << 27
            n = sum(t >= time for time in (102, 109, 140))
            self.samples[t] = dict(cells=cells, flags=[2, 0, n, 2+int(t >= 126), 0, 0, 0],
                                   credit=[n, int(t >= 126), n or -1], held=[32 if t == 112 else 0, 0, 0, 0],
                                   xyz=[(-140, 184, 25)]*4)
        self.baseline = self.samples[101]["flags"], self.samples[101]["cells"]

    def verify(self):
        return d.awards(self.lines, self.wire, self.samples, self.baseline, 107, self.rescue, 27)

    def test_fixed_then_generated_credit_and_tail(self):
        self.assertEqual(self.verify(), dict(tick=140, serial=3, key=12, remaining=47, lums=3, yellow=3))
        self.samples.pop(185)
        with self.assertRaisesRegex(RuntimeError, "sustained"):
            self.verify()

    def test_pool_requires_both_birth_at_24_and_retirement_near_p1(self):
        log = ["FRAME 2 125", "SPAWN 2 72 9 Lums Alw_Lums_Model", "PLACE 2 72 0 -141 178 29"]
        log += [f"FRAME 2 {t}" for t in range(126, 139)]
        log += ["PLACE 2 72 0 -140 183 26", "FRAME 2 139", "RETIRE 2 72", "FRAME 2 140"]
        d.physical(map(str.split, log), self.samples, self.rescue, self.verify())
        for i, bad in ((2, "PLACE 2 72 0 -130 201 -24"), (-4, "PLACE 2 72 0 -141 178 29"),
                       (-2, "RETIRE 2 3")):
            changed = log.copy()
            changed[i] = bad
            with self.subTest(line=i), self.assertRaisesRegex(RuntimeError, "physical"):
                d.physical(map(str.split, changed), self.samples, self.rescue, self.verify())

    def test_changed_lease_parent_weight_tick_or_counters(self):
        good = self.lines[-1]
        for i, new in enumerate("CONTACT Learn_31 26 2 28 0 52 842 1 5 49 46 3 4 2 1".split()):
            self.lines[-1] = good[:i]+[new]+good[i+1:]
            with self.subTest(field=i), self.assertRaises(RuntimeError):
                self.verify()
        self.lines[-1] = good
        self.lines.append(good)
        with self.assertRaisesRegex(RuntimeError, "duplicate"):
            self.verify()
        del self.lines[-2:]
        with self.assertRaisesRegex(RuntimeError, "World or CREDIT"):
            self.verify()

    def test_fixed_contact_preownership_or_tail_drift_cannot_supply_key(self):
        for t, field, i in ((101, "cells", 0), (139, "cells", 0), (126, "flags", 3),
                            (140, "credit", 2), (185, "cells", 26), (184, "cells", 36)):
            self.samples[t][field][i] ^= 2048
            with self.subTest(t=t), self.assertRaises(RuntimeError):
                self.verify()
            self.samples[t][field][i] ^= 2048
        self.lines[5][-1] = "2240"
        with self.assertRaisesRegex(RuntimeError, "fixed contact"):
            self.verify()

    def test_native_break_needs_its_own_shot_and_i7(self):
        visit = dict(rows=[(i, 26, ("Learn_30", 24, 17, 22, 0, a, b))
                           for i, (a, b) in enumerate(((5, 3), (3, 7), (7, 8), (8, 4)))])
        logs = {
            "run.interaction.log": ["CAGE_RULE Learn_30 3 52 1 2 0 0", "CAGE_RULE Learn_30 26 24 5 4 1 1",
                                    "CAGE_GRANT Learn_30 26 24 843 384 1408 2 3"],
            "run.impact.log": ["IMPACT Learn_30 24 24 17 22 CWRITE 10 1 1", "IMPACT Learn_30 26 24 17 22 CREAD 10 1 1"],
            "shot.log": ["SHOT Learn_30 18 ALLOC 1 33 0 1 27 1 projectiles Alw_Projectile_",
                         "SHOT Learn_30 24 RELEASE 1 33 0 1 27 1 _ _"],
        }

        def verify(lease=27):
            with patch.object(d, "rows", lambda path: map(str.split, logs[path.name])):
                return d.owned_break(Path("run.trace"), visit, self.wire, self.samples, lease)

        self.assertEqual(verify(), dict(self.rescue, launch=118, impact=124))
        with self.assertRaisesRegex(RuntimeError, "leased"):
            verify(3)
        self.samples[112]["held"][0] = 0
        with self.assertRaisesRegex(RuntimeError, "FIRE"):
            verify()
        self.samples[112]["held"][0] = 32
        visit["rows"].pop(1)
        with self.assertRaisesRegex(RuntimeError, "I7"):
            verify()


if __name__ == "__main__":
    unittest.main()
