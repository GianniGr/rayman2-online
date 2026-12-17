"""Offline tests. Optional original journals are only read, never staged."""
import math
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import teensie_grapple as g


class Contact(unittest.TestCase):
    def test_ordinary_hit_rejected_even_with_owner(self):
        write = "IMPACT Learn_60 100 42 9 21 GWRITE 10 2 1".split()
        read = "IMPACT Learn_60 106 42 9 21 GREAD 10 2 1".split()
        self.assertEqual(g.contact([write, read]), (100, 106))
        for bad in ([write]*3, [write, write, read], [write, read[:-1]+["0"]],
                    [write, read[:-2]+["3", "1"]], [write, read[:2]+["109"]+read[3:]]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                g.contact(bad)

    def test_slot_reuse_and_serial_ambiguity(self):
        alloc = "SHOT Learn_60 80 ALLOC 4 99 0 2 123 1 projectiles Alw_Projectile_".split()
        retire = "SHOT Learn_60 160 RELEASE 4 99 0 2 123 1 _ _".split()
        edges = [(t, ("Learn_60", 65541, 5, 5, 0, a, b)) for t, a, b in
                 [(80, 1, 2), (100, 2, 4), (100, 4, 3), (200, 1, 2)]]
        shot = g.projectile([alloc, retire], edges, 100, 106)
        self.assertEqual((shot["serial"], shot["lease"]), (99, 123))
        other = [r[:4]+["5", "101"]+r[6:] for r in (alloc, retire)]
        for rows, trace in (([alloc, retire[:8]+["124"]+retire[9:]], edges),
                            ([alloc, retire[:2]+["106"]+retire[3:]], edges),
                            ([alloc, other[0], retire, other[1]], edges),
                            ([alloc, retire], edges[:2]), ([alloc, retire], edges[::-1])):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                g.projectile(rows, trace, 100, 106)

    def test_pool_lifetime_and_flight(self):
        shot = dict(launch=10, attach=17, release=50, slot=4, serial=99)
        x, y, z = g.live.ANCHOR
        rows = ["SPAWN 2 17 4 projectiles Alw_Projectile_".split()]
        for t in range(10, 51):
            if t < 17:
                rows.append(f"PLACE 2 17 0 {x+5.9-.5*(t-10)} {y} {z}".split())
            if t == 50:
                rows.append("RETIRE 2 17".split())
            rows.append(f"FRAME 2 {t}".split())
        body = x+7, y, z
        self.assertEqual(g.flight(rows, shot, body)["pool_serial"], 17)
        for bad in (rows[:3]+rows[4:], rows[:-2]+rows[-1:], rows[:5]+[rows[1]]+rows[6:]):
            with self.assertRaises(ValueError):
                g.flight(bad, shot, body)


class Material(unittest.TestCase):
    def test_last_selection_and_native_hold(self):
        live = g.live
        edges = [(t, (live.MAP, 42, 9, 21, c, a, b)) for t, c, a, b in (
            (10, 1, 1, 4), (10, 0, 1, 10), (10, 0, 10, 11), (13, 1, 4, 1), (13, 0, 11, 9),
            (20, 1, 1, 3), (30, 1, 3, 1), (60, 1, 1, 2), (96, 1, 2, 1))]
        ops = []

        def calls(t, r, *items):
            ops.extend((t, r, *(item if isinstance(item, tuple) else (item, -1))) for item in items)

        calls(10, 1, live.ACTION, live.CHANGE, g.REFLEX)
        calls(10, 3, live.EDGE)
        calls(10, 1, live.EDGE)
        calls(13, 1, ("eCond_IsValidWayPoint", 0))
        calls(13, 2, live.DIST, (live.LESS, 1), live.CHANGE, live.ACTION, g.REFLEX, live.EDGE)
        calls(20, 1, live.DIST, (g.GREATER, 1), live.CHANGE, live.ACTION, g.RETURN, g.REFLEX)
        calls(30, 1, live.DIST, (live.LESS, 1), live.CHANGE, live.ACTION, g.RETURN, g.REFLEX)
        calls(60, 1, live.DIST, (g.GREATER, 0))
        calls(60, 2, (g.HIT, 1), ("eCond_IsValidObject", 1), ("eCond_IsInModel", 1),
              "eFunc_TernOp", g.RETURN, g.REFLEX)
        for t in range(66, 96, 6):
            calls(t, 1, ("eCond_Equal", 1), ("eCond_Not", 0))
        calls(96, 1, ("eCond_Equal", 0), ("eCond_Not", 1), g.RETURN, g.REFLEX)
        points = {12: live.ANCHOR, 19: live.SPAWN, 29: live.ANCHOR}
        shot = dict(launch=40, read=60, release=95)
        self.assertEqual(g.material(edges, ops, shot, points)["near"], [13, 30])
        for t, op in ((30, live.LESS), (30, live.ACTION), (60, "eCond_IsInModel"),
                      (78, "eCond_Equal"), (96, "eCond_Not")):
            with self.subTest(t=t, op=op), self.assertRaises(ValueError):
                g.material(edges, [r for r in ops if (r[0], r[2]) != (t, op)], shot, points)
        with self.assertRaises(ValueError):
            g.material(edges, ops, shot, {**points, 29: live.SPAWN})


class Body(unittest.TestCase):
    def test_native_binding_detects_relabelling_and_fixed_seat_alias(self):
        owners = ["1", "23", "7", "8"]
        launch = [["Learn_60", "65", "1", "15", *owners, *owners]]
        survey = [f"OHP1 UNMATCHED Learn_60 0 {s} {owners[s-1]} {s+100}".split() for s in (2, 3, 4)]
        for fixed, second in ((101, 102), (102, 102), (101, 23)):
            records = survey+[f"OHP1 EXIT Learn_60 600 1 1 {fixed}".split()]
            with patch.object(g, "rows", side_effect=[launch, records]):
                leases = {2: second, 3: 103, 4: 104}
                if (fixed, second) == (101, 102):
                    g.bindings(Path("."), owners, leases)
                else:
                    with self.assertRaises(ValueError):
                        g.bindings(Path("."), owners, leases)

    def test_body_lease_is_not_driver_generation(self):
        shot = dict(startup=2, attach=5, release=30, lease=123)
        frames = {t: {"OWNERS": ["1", "23"], "KEYS": ["0", "9"]} for t in range(2, 51)}
        events = [f"V2 {t} {t} hero 2 123 23 9 {15 if t <= 5 else 20 if t <= 30 else 11} 1 1 0".split()
                  for t in frames]
        g.heroes(events, frames, shot, 3)
        for i, v in ((5, "23"), (6, "123"), (7, "0"), (8, "15")):
            bad = [r.copy() for r in events]
            bad[10][i] = v
            with self.subTest(i=i), self.assertRaises(ValueError):
                g.heroes(bad, frames, shot, 3)
        with self.assertRaises(ValueError):
            g.heroes(events[:-1], frames, shot, 3)

    def test_animation_alone_cannot_pass(self):
        x, y, z = g.live.ANCHOR
        points, clips = {}, {}
        for t in range(9, 90):
            angle = (49-t)/30
            points[t] = x+9.6*math.sin(angle), y+7.2*math.sin(angle), z-12*math.cos(angle)
            clips[t] = (66 if t < 75 else 65) << 16 | 1
        clips[30] = 0
        for t in range(90, 111):
            points[t] = tuple(p+v*(t-89) for p, v in zip(points[89], (-.2, -.1, .2)))
            clips[t] = 99 << 16 | 1
        self.assertEqual(g.response(points, clips, 10, 90)["low"], 49)
        for bad in ({t: points[10] for t in points}, {49: (x, y, z-11.9)}, {100: points[99]}):
            with self.assertRaises(ValueError):
                g.response({**points, **bad}, clips, 10, 90)
        with self.assertRaises(ValueError):
            g.response(points, {**clips, 31: 0}, 10, 90)


class Replay(unittest.TestCase):
    def run_path(self, suffix):
        name = "diagnostic-teensie-ly-"+suffix
        for root in (Path.cwd(), g.live.ROOT):
            path = root/"buildlogs/evidence"/name
            if path.exists():
                return path
        self.skipTest(f"{name} unavailable")

    def test_previous_four_ordinary_hits(self):
        with self.assertRaisesRegex(ValueError, "GWRITE"):
            g.audit(self.run_path("1qpw7l9a"))

    def test_real_tether_and_lost_jump_commit(self):
        folder = self.run_path("16yhbxyz")
        path = sorted(folder.glob("*.trace"))[0]
        frames = g.live.host_frames(folder)
        commits = g.live.relay_samples(folder, frames[1]["OWNERS"])
        shot = g.audit(path, frames, commits, lease=2)
        self.assertEqual([shot[k] for k in ("near", "fire", "launch", "attach", "read", "low",
                                            "turn", "jump", "release", "reset")],
                         [[8398, 8682], 9275, 9291, 9313, 9319, 9356, 9391, 9407, 9408, 9409])
        self.assertGreater(shot["rise"], 4)
        with self.assertRaisesRegex(ValueError, "body lease"):
            g.controls(path, frames, commits, dict(shot, lease=999))
        del commits[2, int(frames[shot["jump"]]["SAMPLES"][3])]
        with self.assertRaisesRegex(ValueError, "timed P2 input"):
            g.controls(path, frames, commits, shot)


if __name__ == "__main__":
    unittest.main()
