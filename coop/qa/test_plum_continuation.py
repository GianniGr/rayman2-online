"""Replay real socket observations; counterfactual commands earn no progress."""
import math
import os
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import plum_relocation as m


ROOT = Path(os.environ.get("T106_EVIDENCE", m.ROOT/"buildlogs/evidence"))
EIGHT = ROOT/"diagnostic-plum-relocation-3z82jist"
FIVE = ROOT/"diagnostic-plum-relocation-r5gl5bsn"


def pilots(revision=9):
    return [m.Pilot(s, revision=revision) for s in m.SEATS]


def send(bots, t, f):
    return [b.command(t, f) for b in bots]


def riders(f, actor, mask):
    entries = [x.rsplit(",R", 1)[0]+f",R{mask}" if x.startswith(f"{actor},") else x
               for x in f["PLATFORM"]]
    return dict(f, PLATFORM=entries)


class PairEight(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = m.host_frames(EIGHT)
        cls.trace = min(EIGHT.glob("*.trace"))

    def test_partial_eco_on_a_live_rider_is_not_a_pass(self):
        r = m.inspect(EIGHT)
        self.assertFalse(r["passed"])
        self.assertEqual(r["errors"], ["ValueError: Party wipe and checkpoint restore"])
        self.assertEqual(r["host"], "833e662324aa995a26c3d94ea384ba597b3070d64f15215f1747aa7972d13f9b")
        self.assertEqual(r["revision"], 8)
        self.assertEqual(r["pilot"]["events"]["coast119"], 4071)
        self.assertEqual(r["pilot"]["events"]["stop"], 4140)
        self.assertNotIn("exit119", r["pilot"]["events"])
        self.assertEqual(r["link_observation"], dict(tick=4149, arrived=13, still119=2))
        self.assertEqual(r["life"][1:], [(4314, "2"), (4769, "3"), (4770, "15"), (4860, "0")])
        self.assertEqual(r["p2_health"][1:3], [(4210, 7), (4314, 0)])
        self.assertEqual([row for row in m.rows(self.trace) if row[0].endswith("PLACED")],
                         [["PLACED", "4149", "15", "13"]])
        ops = [(int(t), actor, op, v) for _, t, actor, _, op, v in m.rows(self.trace.with_suffix(".trace.ai"))
               if op.startswith("ECO_") or op == "eProc_KillPerso" and actor == "143"]
        self.assertEqual(ops, [(4147, "223", "ECO_OWNER_SEAT", "2"), (4149, "223", "ECO_EXIT_SEAT", "2"),
                               (4641, "143", "eProc_KillPerso", "-1")])
        self.assertTrue(all(m.rider_mask(self.frames[t], 119) == 2 for t in range(4149, 4210)))
        self.assertTrue(all(m.rider_mask(self.frames[t], 143) == 13 for t in range(4312, 4641)))
        self.assertEqual([row[4] for row in m.rows(EIGHT/"support.log")
                          if row[:4] == ["SUPPORT", "4149", "0", "119"]], ["1", "2"])
        move, = (r for r in m.rows(self.trace.with_suffix(".movement.log")) if r[1:3] == ["4149", "2"])
        self.assertEqual(move[9], "25")
        self.assertLess(math.dist(tuple(map(float, move[11:])), m.pose(self.frames[4149])[1]), .002)

    def test_actual_sends_then_earlier_jump_or_timeout(self):
        old, new = pilots(8), pilots()
        sent = [{int(r[3]): int(r[2]) for r in m.rows(EIGHT/f"p{s}.log") if r[0] == "INPUTT"}
                for s in m.SEATS]
        for t in range(3, 4152, 3):
            f = self.frames[t]
            actual = send(old, t, f)
            self.assertEqual(actual, [data[t] for data in sent])
            proposed = send(new, t, f)
            if t < 4134:
                self.assertEqual(actual, proposed)
            elif t < 4143:
                self.assertEqual(proposed, [m.JUMP, m.JUMP, 0, 0])
            if t > 4071:
                self.assertFalse(any(actual))
        # Replaying the old unresponsive bodies must never claim a release.
        for bot in new:
            self.assertEqual(bot.events["exit119"], 4134)
            self.assertEqual(bot.events["stop"], 4146)
            self.assertNotIn("free119", bot.events)
            self.assertNotIn("link", bot.events)

    def test_dry_pocket_and_poll_margin(self):
        # Inside the 0x4f720 region sampled from 3f498, beyond 50848.
        for t in range(4134, 4141):
            for x, y, z in m.pose(self.frames[t])[:2]:
                self.assertTrue(15 < x < 28 and -103 < y < -95)
                self.assertGreater(math.dist((x, y, z), m.ECO), 13.7)
        f = self.frames[4134]
        q, prev, pair = m.fruit(f, 119), m.fruit(self.frames[4131], 119), m.pose(f)[:2]
        self.assertTrue(m.launch119(q, prev, pair))
        # Same position, but no deadline on a slow descent; no extrapolation
        # from a missing observation or rebound, or over the hazardous lip.
        slow = tuple(a+.2*(b-a) for a, b in zip(q, prev))
        for past in (None, q, slow, (q[0], q[1], q[2]-1)):
            self.assertFalse(m.launch119(q, past, pair))
        self.assertFalse(m.launch119(q, prev, [pair[0], (24, -93.8, -472)]))

    def test_short_jump_steers_after_release_but_never_follows_a_split(self):
        # Hypothetical R0 response to the new jump. Keep the two riders at
        # the departure XY, then inject the actual partial placement.
        bots = pilots()
        for t in range(3, 4135, 3):
            send(bots, t, self.frames[t])
        free = riders(self.frames[4134], 119, 0)
        for age in range(3, 40, 3):
            keys = send(bots, 4134+age, free)
            self.assertEqual(keys, [m.JUMP if age < 15 or age >= 36 else 0,
                                    m.JUMP if age < 9 else 0 if age < 18 else m.DOWN | m.LEFT, 0, 0])
        self.assertFalse(any(send(bots, 4176, self.frames[4149])))
        self.assertTrue(all(b.events["stop"] == 4176 and "link" not in b.events for b in bots))


class PairFive(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = m.host_frames(FIVE)
        cls.points = {t: m.pose(f) for t, f in cls.frames.items()}
        cls.keys = {t: list(map(int, f["KEYS"][:4])) for t, f in cls.frames.items()}
        cls.report = m.inspect(FIVE)
        cls.samples = m.inputs(next(FIVE.glob("*.trace")), cls.frames, cls.keys, cls.report)

    def test_old_good_line_and_new_walk_gate(self):
        self.assertFalse(self.report["passed"])
        self.assertEqual(self.report["link_observation"], dict(tick=4239, arrived=15, still119=0))
        old, new = pilots(8), pilots()
        for t in range(3, 6502, 3):
            self.assertEqual(send(old, t, self.frames[t]), send(new, t, self.frames[t]), t)
        e = new[1].events
        self.assertEqual([e[k] for k in ("exit119", "free119", "link", "ride143", "full143",
                                         "exit143", "free143", "warp", "release", "stop")],
                         [4167, 4170, 4239, 4401, 4404, 5985, 5988, 6174, 6249, 6501])
        self.assertNotIn("jump46", e)
        result = dict(self.report, revision=9)
        # Actual rev7 commands are NOT the new walk trials. Exercise both
        # authenticated dismounts up to that mismatch, never a full pass.
        with self.assertRaisesRegex(ValueError, "isolated press"):
            m.crossing(self.frames, self.points, self.keys, e, *self.samples, result)
        self.assertEqual(result["joint_exit"]["presses"], [[4168, 4204], [4168]])

    def test_missing_glide_recontact_and_stale_ground(self):
        floor = self.samples[2]
        e = dict(self.report["pilot"]["events"], free119=4170)
        args = self.frames, self.points, self.keys, e, floor, 4239, 4239
        for table, edits, why in (
                (self.keys, {t: [0]*4 for t in range(4204, 4239)}, "P1"),
                (floor, {(4220, 2): True}, "P2"),
                (self.frames, {4220: riders(self.frames[4220], 119, 2)}, "release"),
                (e, {"free119": 4239}, "release")):
            with self.subTest(why=why), patch.dict(table, edits), self.assertRaisesRegex(ValueError, why):
                m.joint_exit(*args)

    def test_missing_passenger_or_early_warp_stops_the_run(self):
        for bad, frame in ((4440, riders(self.frames[4440], 143, 7)),
                           (5994, riders(self.frames[5994], 143, 15)),
                           (5988, riders(self.frames[6174], 143, 15))):
            bot = m.Pilot(2, revision=9)
            for t in range(3, bad, 3):
                bot.command(t, self.frames[t])
            self.assertEqual(bot.command(bad, frame), 0)
            self.assertEqual(bot.events["stop"], bad)
            self.assertNotIn("warp", bot.events)

    def test_inherited_run_up_take_and_enemy_gate_in_isolation(self):
        # Test only the post-trial method on the real key approach. The
        # archived trial failure above still blocks the actual command path.
        bot = m.Pilot(2, revision=9)
        bot.events["release"] = 6249
        for t in range(6501, 7048, 3):
            key = bot.key_run(t, self.points[t][1], self.frames[t])
            if 6900 <= t < 7047:
                self.assertEqual(key, 0)
        self.assertEqual([bot.events[k] for k in ("jump46", "held46", "carry46")], [6591, 6900, 7047])
        self.assertEqual(key, m.RIGHT)
        # Rev7 did not actually walk east; it cannot pass a rev9 audit.
        with self.assertRaisesRegex(ValueError, "Incomplete #46"):
            m.key_contact(self.frames, self.points, self.keys, bot.events, *self.samples,
                          dict(self.report, revision=9))
