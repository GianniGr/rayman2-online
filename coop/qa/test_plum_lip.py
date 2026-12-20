"""Pair 23 replay, controlled responses and a static throw screen. No host."""
from itertools import product
import math
import struct
import unittest
from unittest.mock import patch

from qa import plum_relocation as m, test_plum_shelf as shelf
from qa.earned_drop import intersections
from world import plum_key_profiles as profiles


PAIR = shelf.ROOT/"diagnostic-plum-relocation-qf1tuj2a"


class Pad(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames, cls.points, cls.keys, cls.report, cls.samples = shelf.measurements(PAIR)

    def test_native_receipts_and_static_east_press(self):
        r = self.report
        self.assertTrue(r["peer_agreement"])
        self.assertFalse(r["passed"] or any(r["unacked"].values()))
        self.assertEqual(r["errors"], ["ValueError: P1 did not independently walk"])
        self.assertEqual(r["host"], "d6d79d96454fa9d1dfa1648a5a75482ae543f3f959e7c3b1c3c4c4166dbc1e15")
        self.assertEqual(r["placements"], [("PLACED", 4273, 15, 15), ("PLUM_PLACED", 6225, 250, 247, 2, 13, 13)])
        self.assertEqual(r["pad_hop"], dict(press=6263, lift=6270, settled=6348))
        self.assertEqual([r["controls"][s]["passed"] for s in m.SEATS], [False, True, True, True])
        self.assertEqual(r["pilot"]["events"]["stop"], 6600)
        self.assertEqual(r["key_edges"], [])
        self.assertEqual(r["key_tags"][-1], (6182, 101))
        self.assertTrue(all(self.keys[t] == (8, 0, 0, 0) and self.frames[t]["KEYS"][4] == "16383"
                            and int(self.frames[t]["KEYS"][8]) >> 16 == 70 for t in range(6519, 6537)))
        self.assertTrue(all((t, 1) in self.samples[1] for t in range(6520, 6537)))
        self.assertTrue(all(self.points[t][0] == self.points[6348][0] for t in range(6348, 7801)))
        self.assertTrue(all(int(self.frames[t]["KEYS"][8]) >> 16 == 0 for t in range(6462, 6486)))

    def test_four_socket_transcripts(self):
        for seat in m.SEATS:
            old, new = (m.Pilot(seat, revision=r) for r in (13, 14))
            edits, last = [], 0
            for kind, *args in m.rows(PAIR/f"p{seat}.log", socket=True):
                if kind == "INPUTT" and args[2] != "0":
                    seq, key, src, axis = map(int, args)
                    self.assertEqual((src, stamp, axis, old.command(src, f)), (last+3, src, m.AXIS, key), seq)
                    proposed = new.command(src, f)
                    if proposed != key:
                        edits.append((src, key, proposed))
                    last = src
                elif kind in ("LIFE", "SCENE", "EGATE", "KEYS", "STATE", "PLATFORM", "WORLD", "MAXHP", "EXTRA"):
                    if kind == "LIFE":
                        f, stamp = {}, int(args[0])
                    self.assertEqual(int(args[0]), stamp)
                    self.assertNotIn(kind, f)
                    f[kind] = args[1:]
            self.assertEqual(last, 7797)
            windows = {1: [(6462, 0, 9), (6516, 8, 0)], 4: [(6462, 5, 0), (6516, 0, 5)]}
            self.assertEqual(edits, [(t+i, a, b) for t, a, b in windows.get(seat, []) for i in range(0, 18, 3)])
            # No matching applied P1 turn on the unmodified archive.
            self.assertEqual(new.events["stop"], 6600)
            self.assertNotIn("static1", new.events)

    def responses(self, motion, mask=9, delayed=True):
        """Move P4's recorded pulse one period later and simulate only P1."""
        bot = m.Pilot(2, revision=14)
        bot.events.update(warp=6183, release=6255, walks=6348)
        bot.last = self.points[6348]
        pts, keys = self.points.copy(), self.keys.copy()
        steps, axes, floor, ground = (x.copy() for x in self.samples)
        for t in range(6349, 6601):
            u = t if t < 6457 else max(6456, t-54) if delayed else 6456
            press = 6465 <= t < 6483
            p = tuple(a+b*min(18, max(0, t-6464)) for a, b in zip(bot.last[0], motion))
            pts[t] = (p, *self.points[t][1:3], self.points[u][3])
            keys[t] = (mask if press else 0, *self.keys[t][1:3], self.keys[u][3])
            steps[t, 4] = self.samples[0][u, 4]
            for s in (1, 4):
                axes.discard((t, s))
            if press:
                axes.add((t, 1))
            if (u, 4) in self.samples[1]:
                axes.add((t, 4))
            if t % 3 == 0:
                f = self.frames[t]
                cmd = bot.command(t, dict(f, STATE=list(map(str, p))+f["STATE"][3:],
                                         EXTRA=self.frames[u]["EXTRA"] if t >= 6457 else f["EXTRA"],
                                         KEYS=list(map(str, keys[t]))+f["KEYS"][4:]))
        return cmd, (self.frames, pts, keys, bot.events, steps, axes, floor, ground)

    def test_static_p1_diagnostic_never_passes(self):
        cmd, args = self.responses((0, 0, 0))
        self.assertEqual(cmd, m.RIGHT | m.UP)
        self.assertEqual(args[3]["static1"], 6600)
        r = dict(self.report, revision=14)
        failures = m.probes(*args[1:3], 6348, *args[4:7], r)
        self.assertEqual(failures, ["P1 did not independently walk"])
        with patch.object(m, "key_contact") as measured, self.assertRaisesRegex(ValueError, "P1 did not"):
            m.finish_route(*args, r, failures)
        measured.assert_called_once()
        with self.assertRaisesRegex(ValueError, "P1 did not.*Missing native #46"):
            m.finish_route(*args, r, failures)
        with self.assertRaisesRegex(ValueError, "Unbound stationary"):
            m.finish_route(*args, r, [])

    def test_earned_turn_and_other_failures(self):
        cmd, args = self.responses((.06, .06, 0))
        self.assertEqual(cmd, m.RIGHT | m.UP)
        self.assertNotIn("static1", args[3])
        self.assertEqual(m.probes(*args[1:3], 6348, *args[4:7], dict(revision=14)), [])
        for motion, mask, delayed in (((0, 0, 0), 0, True), ((0, 0, 0), 8, True),
                                      ((0, 0, 0), 9, False), ((-.04, .04, 0), 9, True),
                                      ((.01, .01, 0), 9, True)):
            cmd, args = self.responses(motion, mask, delayed)
            self.assertEqual(cmd, 0)
            self.assertEqual(args[3]["stop"], 6600)
            self.assertNotIn("static1", args[3])


class Lip(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        shelf.Shelf.setUpClass()
        cls.testbed = shelf.Shelf()
        frames = m.host_frames(PAIR)
        cls.enemy = {t: next(a for a in f["WORLD"] if a.startswith("55,"))
                     for t, f in frames.items() if t >= 7047}

    def simulate(self, speed, lag, gain):
        # Isolated hypothesis: old real #46 take, pair 23 patrol, then
        # simulated P2 travel on the collision mesh, not a joined capture.
        old = self.testbed
        bot = m.Pilot(2, revision=14)
        bot.events.update(warp=6174, release=6249, walks=6249)
        for t in range(6504, 7047, 3):
            self.assertEqual(bot.command(t, old.frames[t]) if t >= 6900 else
                             bot.command(t, old.frames[t]) & m.FIRE, 0)
        frames, pts, keys = old.frames.copy(), old.points.copy(), old.keys.copy()
        steps, axes, floor, ground = (x.copy() for x in old.samples)
        yaw, velocity = m.facing(int(frames[7047]["KEYS"][5])), 0
        queue, cmd = [0]*(lag-1), 0
        for t in range(7047, 7801):
            queue.append(cmd)
            key = queue.pop(0)
            if key:
                diff = ({8: 0, 9: 45, 10: -45}[key]-yaw+180) % 360-180
                if gain == 1 or abs(diff) > 4:
                    yaw += gain*diff
                velocity = min(speed, velocity+.012) if gain < 1 else speed
                axes.add((t, 2))
            else:
                velocity = max(0, velocity-.035) if gain < 1 else 0
            prev = pts[t-1][1]
            x = prev[0]+velocity*math.cos(math.radians(yaw))
            y = prev[1]+velocity*math.sin(math.radians(yaw))
            pos = old.surface(x, y) if velocity else prev
            base = old.frames[min(t, 7200)]
            updates = {"55": self.enemy[t]}
            if t > 7053:
                updates["46"] = f"46,boule_magique,SUN_magic_key,14,0,0,{x},{y},{pos[2]+1.6},45"
            wire = list(base["KEYS"])
            wire[1], wire[5] = str(key), str(round((yaw+90)*65536/360) % 65536+1)
            frames[t] = dict(shelf.actors(base, **updates), KEYS=wire,
                             STATE=base["STATE"][:4]+list(map(str, pos)))
            pts[t], keys[t] = m.pose(frames[t]), (0, key, 0, 0)
            steps[t, 2] = 1, prev
            ground.add(t)
            for s in (1, 3, 4):
                floor[t, s] = True
            if t % 3 == 0:
                cmd = bot.command(t, frames[t])
        return frames, pts, keys, bot.events, steps, axes, floor, ground

    def test_stage_latency_and_turn_response(self):
        for params in product((.04, .055, .085, .105), (1, 2, 4), (1, .125, .18, .25)):
            with self.subTest(params=params):
                args = self.simulate(*params)
                self.assertEqual([args[3][k] for k in ("jump46", "held46", "carry46")], [6591, 6900, 7053])
                r = dict(self.testbed.report, revision=14)
                m.key_contact(*args, r)
                self.assertFalse(r["stage73"]["throw"])
                self.assertTrue(25 <= r["stage73"]["yaw"] <= 46)

    def test_no_credit_for_wrong_facing_or_release(self):
        args = self.simulate(.055, 2, .18)
        frames, pts, keys, e = args[:4]
        for table, edits in ((e, {"diagonal46": e["park46"]}),
                             (keys, {e["park46"]-2: (0, m.FIRE, 0, 0)}),
                             (frames, {7800: shelf.actors(frames[7800], **{"46": "74,wrong"})}),
                             (frames[7800], {"KEYS": frames[7800]["KEYS"][:5]+["32769"]+frames[7800]["KEYS"][6:]})):
            with patch.dict(table, edits), self.assertRaises(ValueError):
                m.key_contact(*args, dict(self.testbed.report, revision=14))

    def test_retail_pairs_and_throw_branches(self):
        self.assertEqual(profiles.verify(), [(46, 73, 0), (74, 35, 2)])
        fix = m.read_level(m.mask_profiles.levels(), "Fix.sna")
        w, p = m.cage_readers(fix)
        self.assertEqual([w(p(p(0x6bb999+8*i)+4)+24) for i in (110, 132)], [30, 57])
        data = m.mask_profiles.image(m.mask_profiles.levels(), m.MAP)
        b = profiles.Script(data, profiles.PAIRS[0][0])
        root = b.rule(b.table(4, 3, 0x1a85db, 3), 2, 0x1a86e7)
        b.check(root, 36, (4, 1, 5), (5, 2, 14), (6, 11, 13), (5, 13, 0), (3, 0, 8),
                (4, 2, 7), (5, 11, 13), (5, 13, 0x3f19999a), (4, 2, 7),
                (5, 2, 15), (6, 11, 13), (5, 12, 2))
        state = b.ptr(root+12*8)
        card = b.ptr(state+36)
        self.assertEqual(struct.unpack_from("<IIfff", data, card), (1, 0x1a06, 25, 1, 0))
        faces = [f for f in self.testbed.faces if f[0][0] == 0xd8364]

        def projects_to_island(angle, xy, vz):
            # Fixed-step centerline only. No contacts, aim override, emitters,
            # actor radius or animation travel are inferred from this screen.
            x, y, z = m.LIP
            z += 1.6
            while z > m.ISLAND[2]:
                vz -= 25/60
                z += vz/60
                x += xy*math.cos(math.radians(angle))/60
                y += xy*math.sin(math.radians(angle))/60
            return bool(list(intersections(faces, (x, y, -91), (x, y, -95))))

        for angle in range(25, 47):
            self.assertTrue(projects_to_island(angle, 30*.6, 12*.6*2))
            self.assertFalse(projects_to_island(angle, 30, 12))
        for angle in (0, 50, 90):
            self.assertFalse(projects_to_island(angle, 18, 14.4))
