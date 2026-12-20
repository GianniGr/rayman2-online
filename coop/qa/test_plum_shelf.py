"""Revision 13: read-only evidence and hypothetical controls are separate."""
import math
import os
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import plum_relocation as m
from qa.earned_drop import intersections, triangles


ROOT = Path(os.environ.get("T106_EVIDENCE", m.ROOT/"buildlogs/evidence"))
LATEST = ROOT/"diagnostic-plum-relocation-qozw6a5u"
TAKE = ROOT/"diagnostic-plum-relocation-r5gl5bsn"


def measurements(folder):
    trace, = folder.glob("*.trace")
    frames = m.host_frames(folder)
    points = {t: m.pose(f) for t, f in frames.items()}
    keys = {t: tuple(map(int, f["KEYS"][:4])) for t, f in frames.items()}
    report = m.inspect(folder)
    return frames, points, keys, report, m.inputs(trace, frames, keys, report)


def socket_commands(seat):
    """Reconstruct issued commands, not relay timing or accepted inputs."""
    old, new = (m.Pilot(seat, revision=r) for r in (12, 13))
    edits, last = [], 0
    for kind, *args in m.rows(LATEST/f"p{seat}.log", socket=True):
        if kind == "INPUTT" and args[2] != "0":
            seq, key, src, axis = map(int, args)
            m.require(src == last+3 == stamp and axis == m.AXIS and old.command(src, f) == key,
                      f"Wrong P{seat} send {seq}")
            proposed = new.command(src, f)
            if proposed != key:
                edits.append((src, key, proposed))
            last = src
        elif kind in ("LIFE", "SCENE", "EGATE", "KEYS", "STATE", "PLATFORM", "WORLD", "MAXHP", "EXTRA"):
            if kind == "LIFE":
                f = {}
                stamp = int(args[0])
            m.require(int(args[0]) == stamp and kind not in f, f"Bad P{seat} bundle")
            f[kind] = args[1:]
    m.require(last == 7797, "Short replay")
    return old, new, edits


def actors(f, **updates):
    return dict(f, WORLD=[updates.get(a.partition(",")[0], a) for a in f["WORLD"]])


class Native(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames, cls.points, cls.keys, cls.report, cls.samples = measurements(LATEST)

    def test_receipts_and_unpassed_timing(self):
        r = self.report
        self.assertFalse(r["passed"] or r["peer_agreement"])
        self.assertEqual(r["errors"], ["peers: ValueError: Invalid P2 poll at 1162"])
        self.assertEqual(r["host"], "84db7d3c05e75a89cacf2492752b36847b74c6da5c3f04059d613c457c7faa6b")
        self.assertEqual(r["unacked"], {1: [[1163, 1163]], 2: [[1162, 1163]],
                                       3: [[1162, 1163]], 4: [[1162, 1163]]})
        self.assertEqual(r["placements"], [("PLACED", 4230, 15, 15),
                                           ("PLUM_PLACED", 6196, 250, 247, 2, 13, 13)])
        self.assertEqual(r["relocation"], dict(controller=250, owner=2, target=247, warp=6153,
                                               placed=6196, apparition=6221))
        self.assertEqual(r["eco"]["pins"], [4227])
        self.assertEqual(r["key_edges"], [])
        self.assertEqual(r["key_tags"][-1], (6154, 101))
        self.assertFalse(r["cage"]["rescue"])
        self.assertNotIn("key", r)
        self.assertNotIn("east", r)
        self.assertNotIn("stage73", r)

    def test_four_original_streams_hold_until_release(self):
        for seat in m.SEATS:
            old, new, edits = socket_commands(seat)
            self.assertEqual(old.events["release"], 6228)
            self.assertEqual(old.events["stop"], 6480)
            self.assertEqual(new.events["release"], 6228)
            self.assertEqual(new.events["stop"], 6243)  # recorded P3 moved during the proposed hop
            self.assertNotIn("walks", new.events)
            self.assertNotIn("jump46", new.events)
            if seat == 1:
                self.assertEqual(edits[:3], [(t, 0, m.JUMP) for t in (6234, 6237, 6240)])
            else:
                self.assertTrue(all(not proposed and src >= 6234 for src, _, proposed in edits))

    def test_independent_native_crossing_fails_p1(self):
        # Deliberately run the physical checks in isolation. inspect() must
        # still reject the unverified input history before awarding a pass.
        original, _, _ = socket_commands(1)
        r = dict(self.report, helper=original.summary())
        with self.assertRaisesRegex(ValueError, "^P1 did not independently walk$"):
            m.crossing(self.frames, self.points, self.keys, r["pilot"]["events"], *self.samples, r)
        self.assertEqual(r["joint_exit"], dict(presses=[[4159, 4195], [4159]], both_free=4161,
                                              pin=4227, link=4230))
        self.assertEqual(r["ride143"], dict(all_four=[4393, 5974], remaining=[5975, 6195], guards=113))
        self.assertEqual([r["controls"][s]["passed"] for s in m.SEATS], [False, True, True, True])
        self.assertEqual(r["controls"][1], dict(press=6397, release=6415, forward=0, across=0,
                                                mask=8, heading_steps=0, passed=False))
        self.assertEqual([self.frames[t]["KEYS"][4] for t in (6396, 6414)], ["14427", "15947"])
        self.assertTrue(all((t, 1) in self.samples[1] for t in range(6398, 6415)))
        self.assertEqual(self.points[6228][0], self.points[7800][0])
        self.assertEqual(min((math.dist(m.patrol(self.frames[t])[:2], m.EAST[:2]), t)
                             for t in range(7200, 7801))[1], 7563)
        self.assertLess(math.dist(m.patrol(self.frames[7563])[:2], m.EAST[:2]), .25)
        self.assertGreater(min(math.dist(m.patrol(self.frames[t])[:2], m.LIP[:2])
                               for t in range(7200, 7801)), 2)

    def test_separate_landing_and_four_walks(self):
        # Hypothetical P1 lift, then measured guest trajectories, with a
        # separate simulated east walk. A landing alone cannot open the gate.
        release = 6228
        bots = [m.Pilot(s, revision=13) for s in m.SEATS]
        for bot in bots:
            bot.events.update(warp=6153, release=release)
            bot.last = self.points[release]
        steps, axes, floor, _ = self.samples
        steps, axes, floor = steps.copy(), axes.copy(), floor.copy()
        pts, keys = self.points.copy(), self.keys.copy()
        for age in range(1, 91):
            t = release+age
            z = max(0, .003*(age-9)*(66-age))
            x, y, base = pts[release][0]
            pts[t] = ((x, y, base+z), *pts[release][1:])
            keys[t] = (m.JUMP if 8 <= age < 17 else 0, 0, 0, 0)
            floor[t, 1] = not z
            for i in (1, 2, 3):
                steps[t, i+1] = (1, pts[t-1][i])
            if t % 3 == 0:
                frame = dict(self.frames[release], STATE=list(map(str, pts[t][0]))+self.frames[release]["STATE"][3:])
                self.assertEqual([b.command(t, frame) for b in bots], [16 if 6 <= age < 15 else 0, 0, 0, 0])
        e = bots[1].events
        walks = e["walks"]
        self.assertEqual(walks, release+90)
        self.assertEqual(m.hop_proof(pts, keys, e, steps, floor)["press"], 6236)
        for table, edits in ((keys, {6239: (0, 0, 0, 0)}), (keys, {6264: (0, 8, 0, 0)}),
                             (floor, {(e["lift1"], 1): True}), (floor, {(walks-5, 1): False}),
                             (steps, {(6261, 4): (25, pts[6260][3])})):
            with patch.dict(table, edits), self.assertRaises(ValueError):
                m.hop_proof(pts, keys, e, steps, floor)
        for age in range(1, m.RUN+1):
            t, u = walks+age, release+age
            x, y, z = self.points[u][0]
            pts[t] = ((x+.075*max(0, min(18, age-168)), y, z), *self.points[u][1:])
            keys[t] = self.keys[u]
            for s in m.SEATS:
                floor[t, s] = self.samples[2][u, s]
                if s > 1:
                    steps[t, s] = self.samples[0][u, s]
                axes.discard((t, s))
                if (u, s) in self.samples[1]:
                    axes.add((t, s))
            if t % 3 == 0:
                frame = dict(self.frames[u], STATE=list(map(str, pts[t][0]))+self.frames[u]["STATE"][3:])
                cmd = [b.command(t, frame) for b in bots]
                if age < m.RUN:
                    want = [0]*4
                    if age < 216:
                        i, mask, _, _ = m.TRIALS[age//54]
                        if 6 <= age % 54 < (24 if i in (0, 3) else 21):
                            want[i] = mask
                    self.assertEqual(cmd, want)
        self.assertEqual(cmd, [0, 9, 0, 0])
        self.assertEqual(m.probes(pts, keys, walks, steps, axes, floor, dict(revision=13)), [])
        self.assertEqual(m.probes(pts, keys, walks, steps, {(t,s) for t,s in axes if s != 1},
                                  floor, dict(revision=13)), ["P1 did not independently walk"])

    def test_idle_jump_command_cannot_earn_walks(self):
        bot = m.Pilot(2, revision=13)
        bot.events.update(warp=6153, release=6228)
        bot.last = self.points[6228]
        for t in range(6231, 6600, 3):
            self.assertEqual(bot.command(t, self.frames[6228]), 0)
        self.assertEqual(bot.events["stop"], 6258)
        self.assertNotIn("walks", bot.events)


class Shelf(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames, cls.points, cls.keys, cls.report, cls.samples = measurements(TAKE)
        m.layout()
        data = m.mask_profiles.image(m.mask_profiles.levels(), m.MAP)
        w, p = m.cage_readers(data)
        cls.faces = [face for obj in (0x47cb0, 0x481c4, 0x483cc) for face in triangles(data, p, obj)
                     if face[2][2] > .5 and w(p(p(face[0][0])+12)) == 0x40001]

    def surface(self, x, y):
        _, (elem, _), hit = min(intersections(self.faces, (x, y, -70), (x, y, -100)))
        self.assertIn(elem, (0xd7780, 0xd769c, 0xd53f4, 0xd8364))
        return hit

    def test_retail_pair_stage_and_gap(self):
        self.assertEqual(m.manifest(7800, 0, self.report["host"], 13)["goal"], "carry46-east-stage73")
        self.assertEqual(m.manifest(7800, 0, self.report["host"], 12)["goal"], "carry46-east")
        for x in (271.8, 272.6, 274.45, 275.2):
            for y in (-239.3, -237.45, -236.9):
                self.assertAlmostEqual(self.surface(x, y)[2], m.LIP[2], places=2)
        self.assertAlmostEqual(self.surface(*m.ISLAND[:2])[2], m.ISLAND[2], places=2)
        self.assertFalse(list(intersections(self.faces, (281, -231, -70), (281, -231, -100))))
        self.assertGreater(math.dist(m.LIP, m.SOCKET73), 240)
        self.assertLess(math.dist(m.ISLAND, m.SOCKET73), math.dist(m.LIP, m.SOCKET73))

    def approach(self):
        # Only the #46 leg: r5gl5bsn really failed two of its walk trials.
        bot = m.Pilot(2, revision=13)
        bot.events.update(warp=6174, release=6249, walks=6249)
        for t in range(6504, 7048, 3):
            cmd = bot.command(t, self.frames[t])
            if 6900 <= t < 7047:
                self.assertEqual(cmd, 0)
        self.assertEqual(cmd, m.RIGHT)
        self.assertEqual([bot.events[k] for k in ("jump46", "held46", "carry46")], [6591, 6900, 7047])
        return bot, cmd

    def test_real_take_does_not_prove_travel(self):
        r = self.report
        self.assertFalse(r["passed"])
        self.assertTrue(r["peer_agreement"])
        self.assertEqual(r["key"], dict(actor=46, owner=2, presses=[6593, 6629], take=6900,
                                        held=6900, stationary_through=7200))
        bot, _ = self.approach()
        with self.assertRaisesRegex(ValueError, "shelf pause"):
            m.key_contact(self.frames, self.points, self.keys, bot.events, *self.samples, dict(r, revision=13))

    def test_reject_stale_target_or_late_launch(self):
        f = self.frames[6591]
        for bad in (actors(f, **{"46": "74,wrong"}), self.frames[6900],
                    dict(f, STATE=f["STATE"][:4]+["236.8", "-238.46", "-69.81"]),
                    dict(f, STATE=f["STATE"][:4]+["235.6", "-238.46", "-71"])):
            bot = m.Pilot(2, revision=13)
            bot.events.update(warp=6174, release=6249, walks=6249)
            self.assertEqual(bot.command(6591, bad), 0)
            self.assertEqual(bot.events["stop"], 6591)
            self.assertNotIn("jump46", bot.events)
            self.assertNotIn("held46", bot.events)

    def test_stop_on_lost_key_damage_or_unsafe_patrol(self):
        f = self.frames[7050]
        for bad in (actors(f, **{"46": "46,boule_magique,SUN_magic_key,14,0,0,261,-238,-74,29"}),
                    actors(f, **{"46": "46,boule_magique,SUN_magic_key,14,0,0,270,-238,-74,45"}),
                    actors(f, **{"55": "55,uhnam,ARG_Chenille_Re,14,2,0,262,-238,-78"}),
                    actors(f, **{"55": "55,uhnam,ARG_Chenille_Re,14,2,0,nan,-238,-78"}),
                    dict(f, WORLD=f["WORLD"][:1]+["12"]+f["WORLD"][2:])):
            bot, _ = self.approach()
            self.assertEqual(bot.command(7050, bad), 0)
            self.assertEqual(bot.command(7053, self.frames[7053]), 0)
            self.assertEqual(bot.events["stop"], 7050)

    def synthetic(self, speed, lag, gain=None):
        # Simulate ONLY subsequent P2 movement on the retail surface; keep
        # the historical take and initial hold. No native file is modified.
        bot, cmd = self.approach()
        frames, points, keys = self.frames.copy(), self.points.copy(), self.keys.copy()
        steps, axes, floor, ground = (x.copy() for x in self.samples)
        queue = [0]*(lag-1)
        yaw, velocity = m.facing(int(frames[7047]["KEYS"][5])), 0
        for t in range(7048, 7481):
            queue.append(cmd)
            applied = queue.pop(0)
            old = points[t-1][1]
            if applied:
                target = {8: 0, 9: 45, 10: -45, 1: 90}[applied]
                diff = (target-yaw+180) % 360-180
                if not gain or abs(diff) > 4:
                    yaw += (gain or 1)*diff
                velocity = min(speed, velocity+.012) if gain else speed
            else:
                velocity = max(0, velocity-.035) if gain else 0
            x = old[0]+velocity*math.cos(math.radians(yaw))
            y = old[1]+velocity*math.sin(math.radians(yaw))
            pos = self.surface(x, y)
            f = self.frames[min(t, 7200)]
            tag = f"46,boule_magique,SUN_magic_key,14,0,0,{x},{y},{pos[2]+1.6},45"
            frames[t] = dict(actors(f, **{"46": tag}), STATE=f["STATE"][:4]+list(map(str, pos)))
            points[t] = m.pose(frames[t])
            keys[t] = (0, applied, 0, 0)
            steps[t, 2] = 1, old
            ground.add(t)
            for s in (1, 3, 4):
                floor[t, s] = True
            if applied:
                axes.add((t, 2))
            if t % 3 == 0:
                cmd = bot.command(t, frames[t])
        return frames, points, keys, bot.events, steps, axes, floor, ground

    def test_closed_loop_speed_and_delay(self):
        for gain in (None, .125, .18, .25):
            for speed in (.055, .085, .105):
                for lag in (1, 2, 4):
                    with self.subTest(speed=speed, lag=lag, gain=gain):
                        args = self.synthetic(speed, lag, gain)
                        result = dict(self.report, revision=13)
                        m.key_contact(*args, result)
                        self.assertLess(math.dist(result["east"]["end"], m.EAST), .8)
                        self.assertLess(math.dist(result["stage73"]["end"], m.LIP), .65)
                        self.assertEqual(result["stage73"]["socket"], 73)
                        self.assertGreater(result["stage73"]["distance"], 240)

    def test_reject_spliced_carry_and_false_stop(self):
        args = self.synthetic(.085, 2)
        frames, pts, keys, e, steps, axes, floor, ground = args
        stage = e["stage46"]
        t = stage+6
        for table, edits in ((e, {"stage46": stage-1}), (e, {"park46": len(frames)-12}),
                             (steps, {(t, 2): (25, pts[t-1][1])}), (keys, {t: (0, m.FIRE, 0, 0)}),
                             (keys, {len(frames): (0, m.RIGHT, 0, 0)}), (floor, {(t, 4): False}),
                             (frames, {t: actors(frames[t], **{"46": "74,wrong"})}),
                             (frames, {t: actors(frames[t], **{"55": "55,uhnam,ARG_Chenille_Re,14,2,0,273,-238,-78"})})):
            with patch.dict(table, edits), self.assertRaises(ValueError):
                m.key_contact(*args, dict(self.report, revision=13))
        for u in (7048, stage, t, len(frames)):
            with self.assertRaises(ValueError):
                m.key_contact(*args[:-1], ground-{u}, dict(self.report, revision=13))
        with self.assertRaisesRegex(ValueError, "northeast"):
            m.key_contact(*args[:5], {(u,s) for u,s in axes if u <= stage}, floor, ground,
                          dict(self.report, revision=13))
