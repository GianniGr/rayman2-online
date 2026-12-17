"""Read-only launch controls and offline steering checks. No sockets or native host."""
import contextlib
import io
import json
import unittest
from unittest.mock import patch

from qa import learn30_gate_route as gate
from qa.controls_live import Frame, IDLE, ROOT


EVIDENCE = ROOT/"buildlogs/evidence"
CONTROL = EVIDENCE/"learn30-route-z6u9l_wn"
GUEST = EVIDENCE/"learn30-route-j9a1m1o0"
R12 = EVIDENCE/"learn30-gate-n99awvcj"
EAST = EVIDENCE/"learn30-gate-icy7t31x"
SOURCE = ["--arrival", "selection", "--hub", "hub", "--earned-from", "earned"]


def sample(t, point, seat=1, held=0, yaw=32769):
    xyz = [(0, 0, 0)]*4
    xyz[seat-1] = point
    return Frame(t, xyz, tuple(held if j == seat else 0 for j in range(1, 5)), (yaw,)*4)


class Controls(unittest.TestCase):
    def test_gate_watch_covers_mandatory_actors_within_host_limit(self):
        ids = list(map(int, gate.GATE_WATCH.split(",")))
        self.assertTrue({17, 32, 31, 47, 48} <= set(ids))
        self.assertEqual(len(ids), len(set(ids)))
        self.assertLessEqual(len(ids), 8)

    def test_only_bounded_earned_visits(self):
        args = gate.parse_args(SOURCE)
        self.assertFalse(args.direct)
        self.assertEqual(args.seat, 1)
        self.assertEqual(gate.parse_args(SOURCE+["--seat", "2"]).seat, 2)
        for opts in ([], ["--direct"], SOURCE[:4], SOURCE+["--direct"], SOURCE+["--seat", "3"],
                     SOURCE+["--limit", "6001"], ["--audit", "capture", "--hub", "hub"]):
            with self.subTest(opts=opts), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                gate.parse_args(opts)

    @unittest.skipUnless((CONTROL/"frames.jsonl").exists(), "archived P1 control unavailable")
    def test_raw_earned_p1_control_is_only_a_launch(self):
        proof = gate.audit(CONTROL)
        self.assertEqual((proof["response_tick"], proof["recipient"], proof["ceiling_tick"]), (638, 1, 665))
        self.assertEqual(proof["rider_windows"], [[637, 637, 1]])
        self.assertEqual(proof["outcome"], "native_launch")
        self.assertTrue(proof["movement"]["moved"])
        self.assertFalse(proof["branch_movement"]["moved"])
        self.assertFalse(proof["complete"])
        for key in ("switch_tick", "key_tick", "grille_motion_tick", "upper_tick"):
            self.assertIsNone(proof[key])
        self.assertNotIn("checkpoint", proof)
        with self.assertRaisesRegex(RuntimeError, "competing"):
            gate.writes(CONTROL, 2)

    @unittest.skipUnless((CONTROL/"frames.jsonl").exists(), "archived P1 control unavailable")
    def test_missing_timed_write_invalidates_real_held_keys(self):
        start = json.loads((CONTROL/"start.json").read_bytes())
        with patch.object(gate, "writes", return_value={}), self.assertRaisesRegex(RuntimeError, "timed input"):
            gate.replay(CONTROL, start, gate.Pilot(1))

    @unittest.skipUnless((GUEST/"frames.jsonl").exists(), "archived P2 control unavailable")
    def test_guest_riding_without_native_launch_cannot_continue(self):
        proof = gate.audit(GUEST)
        self.assertEqual(proof["seat"], 2)
        self.assertEqual(proof["outcome"], "rider_no_launch")
        self.assertIsNone(proof["recipient"])
        self.assertIsNone(proof["ceiling_tick"])
        self.assertFalse(proof["complete"])

    @unittest.skipUnless((R12/"frames.jsonl").exists(), "archived P2 gate run unavailable")
    def test_r12_replays_its_original_failed_transfer(self):
        proof = gate.audit(R12)
        self.assertEqual((proof["response_tick"], proof["recipient"], proof["ceiling_tick"]), (644, 2, 671))
        self.assertEqual((proof["tip_tick"], proof["shared_ticks"]), (1620, 1860))
        self.assertEqual(proof["stop"], "upper_transfer_blocked")
        self.assertAlmostEqual(proof["branch_movement"]["distance_xy"], 38.34, places=2)
        self.assertAlmostEqual(proof["last_xyz"][2], 2.75, places=2)
        self.assertFalse(proof["complete"])
        for key in ("switch_tick", "key_tick", "grille_motion_tick", "upper_tick"):
            self.assertIsNone(proof[key])
        self.assertNotIn("handoff47", proof)
        self.assertNotIn("checkpoint", proof)

    @unittest.skipUnless((R12/"frames.jsonl").exists(), "archived P2 gate run unavailable")
    def test_new_commands_diverge_at_ground_pose_not_at_tip_or_in_air(self):
        old, pilot = gate.Pilot(2, 1), gate.Pilot(2)
        with (R12/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                frame = Frame(row["tick"], row["xyz"], tuple(row["held"]), row["yaw"])
                args = frame, not row["scene"] and not row["gate"], row["pose"]
                before, after = old.step(*args), pilot.step(*args)
                if frame.tick < 1698:
                    self.assertEqual(before, after)
                else:
                    # Feed the archived miss as a steering counterfactual only.
                    self.assertEqual(after, (0, 4, 0, 0))
        self.assertEqual(pilot.floor, 1698)
        self.assertIsNone(pilot.stop)
        self.assertIsNone(pilot.upper)
        self.assertEqual(pilot.shots, 0)

    @unittest.skipUnless((EAST/"frames.jsonl").exists(), "archived P2 east run unavailable")
    def test_east_save_is_real_but_missing_native_launch_evidence_fails_audit(self):
        with self.assertRaisesRegex(RuntimeError, r"Missing mandatory .*\.trace\.ai"):
            gate.audit(EAST)
        start = json.loads((EAST/"start.json").read_bytes())
        pilot = gate.Pilot(2, start["gate_revision"])
        signals = gate.replay(EAST, start, pilot)
        self.assertEqual((pilot.stop, pilot.frames[-1].tick), ("crossing_blocked", 2398))
        self.assertIsNone(pilot.takeoff)
        self.assertEqual(pilot.crossing, 0)
        self.assertIsNone(signals["switch_tick"])
        self.assertIsNone(signals["key_tick"])
        self.assertIsNone(signals["grille_motion_tick"])
        receipt = gate.checkpoint(EAST, 2, pilot.floor, 2398, actor=47)
        self.assertEqual(receipt["checkpoint"], 2149)
        with self.assertRaisesRegex(RuntimeError, "checkpoint 48"):
            gate.checkpoint(EAST, 2, pilot.floor, 2398)
        with self.assertRaisesRegex(RuntimeError, "checkpoint 47"):
            gate.checkpoint(EAST, 1, pilot.floor, 2398, actor=47)

    @unittest.skipUnless((EAST/"frames.jsonl").exists(), "archived P2 east run unavailable")
    def test_new_runup_arms_before_the_observed_stone_contact(self):
        old, pilot = gate.Pilot(2, 2), gate.Pilot(2)
        with (EAST/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                frame = Frame(row["tick"], row["xyz"], tuple(row["held"]), row["yaw"])
                args = frame, not row["scene"] and not row["gate"], row["pose"]
                before, after = old.step(*args), pilot.step(*args)
                if frame.tick < 2158:
                    self.assertEqual(before, after)
                elif frame.tick == 2158:
                    self.assertEqual((before[1], after[1]), (4, 5))
                elif pilot.takeoff:
                    # Counterfactual commands on recorded input, not a jump receipt.
                    self.assertEqual(after, (0, 5 | gate.JUMP, 0, 0))
                    self.assertIsNone(old.takeoff)
                    self.assertIsNone(pilot.jump_tick)
                    break
        self.assertEqual(pilot.takeoff, 2196)

    @unittest.skipUnless((CONTROL/"frames.jsonl").exists(), "archived P1 control unavailable")
    def test_steers_from_actual_ceiling_contact_without_a_second_jump(self):
        pilot = gate.Pilot(1)
        original = gate.route.Pilot(1)
        with (CONTROL/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                t = row["tick"]
                frame = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
                free = not row["scene"] and not row["gate"]
                command = pilot.step(frame, free, row["pose"])
                if t < 665:
                    self.assertEqual(command, original.step(frame, free, row["pose"]))
                else:
                    self.assertEqual(command, (4, 0, 0, 0))
        self.assertEqual(pilot.grab, 665)
        self.assertIsNone(pilot.stop)
        self.assertEqual(len(pilot.frames), 770)


class Continuation(unittest.TestCase):
    def test_unknown_revision_is_not_replayed_as_current(self):
        with self.assertRaisesRegex(RuntimeError, "revision"):
            gate.Pilot(2, 999)

    def test_dropped_seat_needs_ground_and_cannot_repeat_jump_at_tip(self):
        pilot = gate.Pilot(2)
        pilot.grab, pilot.ready = 10, 50
        pilot.waypoint, pilot.tip = len(gate.CEILING), 100
        floor = (-65.3, 227.4, -1.94)
        for t in range(165, 190):
            cmd = pilot.step(sample(t, floor, 2), True, (0, 6 << 16, 0, 0))
            self.assertFalse(cmd[1] & (gate.JUMP | gate.FIRE))
            self.assertIsNone(pilot.floor)
        for t in range(190, 450):
            cmd = pilot.step(sample(t, floor, 2), True, (0, 215 << 16, 0, 0))
            if pilot.stop:
                break
            self.assertEqual(cmd, (0, 4, 0, 0))
        self.assertEqual(pilot.stop, "lower_corridor_blocked")
        self.assertEqual(cmd, IDLE)

    def test_low_corridor_leads_to_47_then_a_separate_jump_and_glide(self):
        pilot = gate.Pilot(2)
        pilot.grab, pilot.ready = 10, 50
        pilot.waypoint, pilot.tip = len(gate.CEILING), 100

        def move(t, pos, clip=2, held=0):
            return pilot.step(sample(t, pos, 2, held), True, (0, clip << 16, 0, 0))

        self.assertEqual(move(180, (-65.3, 227.4, -1.94), 215), (0, 4, 0, 0))
        for t, xy in enumerate(gate.LOWER[:-1], 181):
            cmd = move(t, (*xy, -2.5))
            self.assertTrue(cmd[1] & 15)
            self.assertFalse(cmd[1] & (gate.JUMP | gate.FIRE))
        marker_floor = (-28.1, 224.2, -4.2)
        self.assertEqual(move(200, marker_floor), IDLE)
        self.assertEqual(move(210, marker_floor), IDLE)
        self.assertTrue(move(224, marker_floor)[1] & 4)
        self.assertIsNone(pilot.arrived)
        self.assertIsNone(pilot.opened)
        self.assertTrue(move(270, (-24.5, 222, -5.2))[1] & gate.JUMP)
        self.assertTrue(move(273, (-24.2, 221.7, -5.2), 80, 5 | gate.JUMP)[1] & gate.JUMP)
        self.assertFalse(move(290, (-19, 219, -1.6), 82)[1] & gate.JUMP)
        self.assertFalse(move(308, (-19, 217, -.3), 81)[1] & gate.JUMP)
        self.assertTrue(move(310, (-19, 216.8, -.3), 81)[1] & gate.JUMP)
        for t in range(335, 342):
            self.assertEqual(move(t, (-18.8, 213.1, -6.9), 81), IDLE)
        self.assertEqual(pilot.crossing, 0)
        for t in range(342, 347):
            move(t, (-18.8, 213.1, -7.17), 215)
        self.assertEqual(pilot.crossing, 1)
        self.assertIsNone(pilot.takeoff)
        self.assertIsNone(pilot.stop)
        self.assertEqual(move(350, (-17, 212, -8.4)), IDLE)
        self.assertEqual(pilot.stop, "lost_branch")

    def test_no_blind_glide_after_missing_press_or_stalled_takeoff(self):
        for held, reason in ((5, "crossing_jump_unapplied"), (5 | gate.JUMP, "crossing_no_lift")):
            pilot = gate.Pilot(2)
            pilot.grab, pilot.ready = 10, 50
            pilot.waypoint, pilot.tip = len(gate.CEILING), 100
            pilot.leg, pilot.floor, pilot.leg_start = len(gate.LOWER), 180, 200
            for t in range(220, 260):
                frame = sample(t, (-24, 221.8, -5.2), 2, held if 223 <= t < 240 else 5)
                command = pilot.step(frame, True, (0, 2 << 16, 0, 0))
                if pilot.stop:
                    break
            self.assertEqual(pilot.stop, reason)
            self.assertEqual(command, IDLE)
            self.assertEqual(pilot.crossing, 0)

    def test_only_grabbing_seat_moves_and_locks_interrupt(self):
        for seat in (1, 2):
            pilot = gate.Pilot(seat)
            pilot.started, pilot.ready = True, 50
            pilot.passed, pilot.approach, pilot.pad_press = 1, 15, 10
            pos = (*gate.route.MUSHROOM[:2], 1.8)
            pose = tuple(15 << 16 if j == seat else 0 for j in range(1, 5))
            self.assertEqual(pilot.step(sample(97, pos, seat), True, IDLE), IDLE)
            self.assertIsNone(pilot.grab)
            self.assertEqual(pilot.step(sample(98, pos, seat), True, pose), pilot.command(4))
            self.assertEqual(pilot.step(sample(99, pos, seat), False, pose), IDLE)
            self.assertEqual(pilot.step(sample(100, pos, seat), True, pose), IDLE)

    def test_upper_fire_is_bounded_and_does_not_authorize_return(self):
        pilot = gate.Pilot(2)
        pilot.grab, pilot.ready = 10, 50
        point = (gate.SWITCH[0], gate.SWITCH[1]-8, 14)
        self.assertFalse(pilot.step(sample(30, (*point[:2], 3), 2), True, IDLE)[1] & gate.FIRE)
        self.assertFalse(pilot.step(sample(31, point, 2, yaw=1), True, IDLE)[1] & gate.FIRE)
        pulses = []
        for t in range(32, 400):
            command = pilot.step(sample(t, point, 2), True, IDLE)
            if command != IDLE:
                self.assertEqual(command, (0, gate.FIRE, 0, 0))
                pulses.append(t)
            if pilot.stop:
                break
        self.assertTrue(pulses)
        self.assertLess(len(pulses), 50)
        self.assertEqual(pilot.stop, "switch_unconfirmed")
        self.assertIsNone(pilot.opened)

    def test_ceiling_tip_cannot_loop_or_fire_from_below(self):
        pilot = gate.Pilot(1)
        pilot.grab, pilot.ready = 10, 50
        for t, xy in enumerate(gate.CEILING, 100):
            pilot.step(sample(t, (*xy, 4)), True, IDLE)
        for t in range(104, 400):
            command = pilot.step(sample(t, (*xy, 4)), True, IDLE)
            self.assertFalse(command[0] & gate.FIRE)
            if pilot.stop:
                break
        self.assertEqual(pilot.stop, "upper_transfer_blocked")
        self.assertEqual(command, IDLE)
        self.assertIsNone(pilot.upper)

    def test_key_only_or_proximity_does_not_trigger_gate_credit(self):
        pilot = gate.Pilot(1)
        pilot.grab, pilot.ready, pilot.key = 10, 50, True
        self.assertEqual(pilot.step(sample(100, gate.SWITCH), True, IDLE), IDLE)
        self.assertEqual(pilot.stop, "unexpected_key")
        self.assertIsNone(pilot.opened)
        self.assertEqual((gate.CELL, gate.MASK), (29, 1 << 27))
        self.assertIsNone(gate.passage([sample(100, gate.GRILLE), sample(101, gate.CHECKPOINT)], 0, 99))

    def test_grille_needs_continuous_driven_walk_after_opening(self):
        x, y = gate.GRILLE[:2]
        walk = [sample(t, (x, y-3+.15*t, 4.4), 2, 2) for t in range(1, 45)]
        self.assertIsNotNone(gate.passage(walk, 1, 0))
        self.assertIsNone(gate.passage(walk, 0, 0))
        self.assertIsNone(gate.passage(walk, 1, 18))
        self.assertIsNone(gate.passage([f._replace(held=IDLE) for f in walk], 1, 0))
        self.assertIsNone(gate.passage([sample(t, (x+4, y-3+.15*t, 4.4), 2, 2)
                                       for t in range(1, 45)], 1, 0))
        with self.assertRaisesRegex(RuntimeError, "Discontinuous"):
            gate.passage(walk[:14]+walk[22:], 1, 0)


if __name__ == "__main__":
    unittest.main()
