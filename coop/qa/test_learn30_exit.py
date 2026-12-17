"""Offline evidence and steering checks. No sockets or native launches."""
import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

from qa import learn30_exit as exit30
from qa.controls_live import Frame, IDLE, ROOT


ROOT_LOGS = ROOT/"buildlogs/evidence"
P2 = ROOT_LOGS/"learn30-gate-l391ylxm"
P1 = ROOT_LOGS/"learn30-gate-sirot5z9"
SHORT = ROOT_LOGS/"learn30-gate-he8v9mib"
ARRIVAL = ROOT_LOGS/"hub-resume-3dnuvgmu"
POOL = ROOT_LOGS/"learn30-exit-qqpck6hf"
ROOF = ROOT_LOGS/"learn30-exit-m7po8tlb"
PUMP = ROOT_LOGS/"learn30-exit-15ma692l"


def frame(t, pos, mask=0):
    return Frame(t, [pos]*4, (mask, 0, 0, 0), IDLE)


def approach(seat, name):
    pilot = exit30.Pilot(seat)
    pilot.started = 1
    pilot.leg = next(i for i, point in enumerate(pilot.course) if point[0] == name)
    return pilot


def steer(pilot, t, pos, clip=0, mask=0):
    xyz = [exit30.gate.CHECKPOINT]*4
    xyz[pilot.index] = pos
    held, poses = list(IDLE), list(IDLE)
    held[pilot.index] = mask
    poses[pilot.index] = clip << 16
    return pilot.step(exit30.SOURCE, Frame(t, xyz, tuple(held), IDLE), True, poses)


class PilotTests(unittest.TestCase):
    def test_only_bounded_source_or_offline_audit(self):
        opts = ["--gate", str(P2)]
        args = exit30.parse_args(opts)
        self.assertEqual((args.gate, args.seat, args.limit), (P2, 1, 6000))
        self.assertEqual(exit30.parse_args(opts+["--seat", "2"]).seat, 2)
        for invalid in ([], ["--direct"], opts+["--seat", "3"], opts+["--limit", "0"],
                        opts+["--limit", "12001"], opts+["--audit", "other"],
                        ["--audit", "capture", "--seat", "1"]):
            with self.subTest(invalid=invalid), contextlib.redirect_stderr(io.StringIO()), \
                    self.assertRaises(SystemExit):
                exit30.parse_args(invalid)

    def test_player_opening_or_locked_party_cannot_start(self):
        pilot = exit30.Pilot(2)
        for t in range(1, 150):
            pos = exit30.gate.CHECKPOINT if t < 100 else (-94, 172, -6)
            sample = frame(t, pos)
            result = pilot.step(exit30.SOURCE, sample, t > 50, [125 << 16 if t < 100 else 0]*4)
            self.assertEqual(result, IDLE)
        self.assertIsNone(pilot.started)

    def test_applied_jump_release_and_landing_above_gallery(self):
        pilot = exit30.Pilot(1)
        pilot.started = 1
        pilot.leg = next(i for i, point in enumerate(exit30.COURSE) if point[0] == "lower_step")
        lower = (-174.6, 295, 7.6)
        upper = (-176.9, 301.9, 11.6)
        first = pilot.step(exit30.SOURCE, frame(1, lower), True, IDLE)
        self.assertTrue(first[0] & exit30.JUMP)
        self.assertEqual(first[1:], IDLE[1:])
        for t in range(2, 21):
            command = pilot.step(exit30.SOURCE, frame(t, lower, first[0] if t >= 4 else 0), True, IDLE)
        self.assertTrue(command[0] & exit30.JUMP)
        command = pilot.step(exit30.SOURCE, frame(21, upper, first[0]), True, [80 << 16]*4)
        self.assertFalse(command[0] & exit30.JUMP)
        for t in range(22, 32):
            pilot.step(exit30.SOURCE, frame(t, (*upper[:2], 7.6)), True, IDLE)
        self.assertNotIn("middle_step", pilot.reached)
        for t in range(32, 36):
            pilot.step(exit30.SOURCE, frame(t, upper), True, IDLE)
        self.assertEqual(pilot.reached["middle_step"], 35)

    def test_entering_radius_releases_controls_but_does_not_prove_exit(self):
        pilot = exit30.Pilot(1)
        pilot.started = 1
        self.assertEqual(pilot.step(exit30.SOURCE, frame(2, (-181, 312, 26)), True, IDLE), IDLE)
        self.assertEqual(pilot.contact, 2)
        self.assertIsNone(pilot.arrival)
        with self.assertRaisesRegex(RuntimeError, "Incomplete route"):
            exit30.course_control(pilot, {}, set())

    def test_v3_root_relative_launch(self):
        pilot = exit30.Pilot(1, revision=3)
        pilot.started = 1
        pilot.leg = next(i for i, point in enumerate(pilot.course) if point[0] == "lower_pump")
        base = (-188.7, 296, 15.1)
        top = (-192.85, 294.92, 20.1)
        command = pilot.step(exit30.SOURCE, frame(1, base), True, IDLE)
        self.assertTrue(command[0] & exit30.JUMP)
        pilot.step(exit30.SOURCE, frame(2, base, command[0]), True, [80 << 16]*4)
        for t in range(3, 60):
            pilot.step(exit30.SOURCE, frame(t, top), True, [81 << 16]*4)
        self.assertFalse(pilot.rides)
        for t in range(60, 75):
            command = pilot.step(exit30.SOURCE, frame(t, top), True, IDLE)
            if command[0] & exit30.JUMP:
                break
        self.assertEqual(pilot.rides["lower_pump"]["landed"], 63)
        self.assertEqual(pilot.course[pilot.leg][0], "upper_pump")
        self.assertEqual(command, (6 | exit30.JUMP, 0, 0, 0))

    def test_clear_south_side_early_west_jump_and_recover_on_roof(self):
        pilot = approach(2, "roof")
        for t, pos in enumerate(((-182.4, 303, 15.7), (-182.4, 300.8, 15.6),
                                 (-182.4, 299.25, 15.5)), 1):
            self.assertEqual(steer(pilot, t, pos), (0, 1, 0, 0))
        self.assertEqual(steer(pilot, 4, (-182.4, 299.1, 15.5)), (0, 9, 0, 0))
        steer(pilot, 5, (-184.5, 297.5, 15.3))
        self.assertEqual(steer(pilot, 6, (-186.4, 296.5, 15.2)), (0, 24, 0, 0))
        steer(pilot, 8, (-186.6, 296.4, 15.2), 80, 24)
        self.assertEqual(steer(pilot, 23, (-188.4, 296, 18.1), 82, 24), (0, 24, 0, 0))
        self.assertEqual(steer(pilot, 25, (-188.6, 296, 18.4), 82, 24), (0, 8, 0, 0))
        self.assertEqual(steer(pilot, 81, (-189, 296, 15.1)), (0, 4, 0, 0))
        self.assertNotIn("takeoff", pilot.reached)
        self.assertEqual(steer(pilot, 125, (-184.5, 296.6, 15.2)), IDLE)
        self.assertEqual(steer(pilot, 165, (-184.5, 296.6, 15.2)), (0, 8, 0, 0))

    def test_no_launch_on_stationary_or_descending_plate(self):
        pilot = approach(1, "lower_pump")
        pilot.press = pilot.jump = 1
        for t in range(45, 225):
            z = 21 if t < 215 else 21-(t-215)*.05
            self.assertEqual(steer(pilot, t, (-191, 296.96, z)), IDLE)
        self.assertFalse(pilot.rides)
        self.assertIsNotNone(pilot.ride)
        # A single large position correction is not a sustained rise.
        for t in range(225, 238):
            self.assertEqual(steer(pilot, t, (-191, 296.96, 21)), IDLE)

    def test_guest_launch_needs_ground_motion_owned_input_and_flight(self):
        pilot = approach(2, "upper_pump")
        pilot.contact = 60
        pilot.rides["lower_pump"] = dict(landed=1, launch=12)
        frames = {}
        for t in range(1, 30):
            age = max(0, t-14)
            pos = (-191, 297+.1*age, 20.1+min(t, 13)//2*.09+.2*age)
            xyz = [exit30.gate.CHECKPOINT]*4
            xyz[1] = pos
            frames[t] = Frame(t, xyz, (0, 18 if t >= 14 else 2, 0, 0), IDLE)
        support = set(range(1, 14))

        def verify(axes, ground):
            exit30.plate_control(pilot, "lower_pump", frames, axes, support, ground)

        with self.assertRaisesRegex(RuntimeError, "owned launch"):
            verify(set(), support)
        with self.assertRaisesRegex(RuntimeError, "rising ground"):
            verify({14}, support-{13})
        with self.assertRaisesRegex(RuntimeError, "flight"):
            verify({14}, set(frames))
        verify({14}, support)
        self.assertEqual(pilot.rides["lower_pump"]["applied"], 14)

    def test_walk_across_upper_plate_wait_for_lift_and_glide(self):
        for seat in (1, 2):
            with self.subTest(seat=seat):
                pilot = approach(seat, "upper_pump")
                pilot.press = pilot.jump = 1
                for t in range(45, 49):
                    cmd = steer(pilot, t, (-189, 302, 22.4))
                self.assertEqual(cmd[pilot.index], 6)
                for t in range(49, 80):
                    cmd = steer(pilot, t, (-189, 302, 25.8), 2)
                    self.assertFalse(cmd[pilot.index] & exit30.JUMP)
                steer(pilot, 80, (-187, 303.5, 24), 2)
                for t in range(81, 113):
                    z = 23.2+(t-81)//2*.14
                    y = min(305.4, 304.6+max(0, t-98)*.1)
                    cmd = steer(pilot, t, (-186, y, z), 12 if t == 100 else 2)
                    if cmd[pilot.index] & exit30.JUMP:
                        break
                self.assertEqual(cmd, (18, 0, 0, 0) if seat == 1 else (0, 18, 0, 0))
                ride = pilot.rides["upper_pump"]
                self.assertGreaterEqual(ride["y"], 305.25)
                self.assertGreaterEqual(ride["z"], 25)
                self.assertLess(ride["across"], ride["launch"])
                steer(pilot, t+2, (-186, 305.6, z), 80, 18)
                self.assertEqual(steer(pilot, t+23, (-186, 308, 28), 82)[pilot.index], 2)
                self.assertEqual(steer(pilot, t+39, (-185.8, 309.7, 29), 81)[pilot.index], 18)
                for k in range(t+60, t+64):
                    cmd = steer(pilot, k, (-185.5, 311.5, 27.14))
                self.assertEqual(cmd[pilot.index], 6)
                self.assertIsNone(pilot.contact)
                self.assertEqual(steer(pilot, t+64, (-184, 312.5, 27.16)), IDLE)
                self.assertEqual(pilot.contact, t+64)

    def test_peer_disagreement_even_with_equal_world_digests(self):
        peers = [SimpleNamespace(samples={7: (exit30.SOURCE, 0, frame(7, exit30.gate.CHECKPOINT))},
                                 inventory={7: None}, client=SimpleNamespace(
                                     details={7: (IDLE, 0, (12,)*4, (1, 0, -1), "digest")}))
                 for _ in range(4)]
        row, _ = exit30.common(peers, 7)
        self.assertIsNone(row["cells"])
        peers[3].samples[7] = (exit30.TARGET, 0, peers[3].samples[7][-1])
        with self.assertRaisesRegex(RuntimeError, "disagreement"):
            exit30.common(peers, 7)


class ArchiveTests(unittest.TestCase):
    @unittest.skipUnless((PUMP/"frames.jsonl").exists() and P2.exists(), "R15 recording unavailable")
    def test_v3_replay_and_r15_plate_turn_clips(self):
        proof = exit30.audit(PUMP)
        self.assertEqual((proof["stop"], proof["reached"]["takeoff"]), ("blocked_lower_pump", 7004))
        self.assertFalse(proof["complete"])
        self.assertFalse(proof["pumps"])
        # Isolate the recorded jump and support samples, independent of the
        # earlier roof takeoff in v4. V3 released movement at clip 12.
        pilot = approach(1, "lower_pump")
        pilot.started = pilot.press = 7004
        peaks = []
        with (PUMP/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                t = row["tick"]
                if t < 7004:
                    continue
                sample = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
                cmd = pilot.step(row["level"], sample, True, row["pose"])
                if t in (7070, 7073):
                    self.assertEqual(row["sent"], list(IDLE))
                    self.assertEqual(cmd, (6, 0, 0, 0))
                    self.assertEqual(pilot.ride["landed"], 7064)
                if t in (7094, 7227, 7360, 7493, 7626):
                    self.assertEqual(cmd, (6, 0, 0, 0))
                    self.assertEqual(pilot.ride["landed"], 7064)
                    peaks.append(sample.xyz[0][2])
        self.assertEqual(len(peaks), 5)
        self.assertGreater(min(peaks), 21)
        self.assertAlmostEqual(pilot.ride["low"], 17.603, places=3)
        self.assertAlmostEqual(pilot.ride["high"], 21.028, places=3)
        self.assertFalse(pilot.rides)  # Actual driver never reached the launch edge.

    @unittest.skipUnless((PUMP/"frames.jsonl").exists(), "R15 recording unavailable")
    def test_both_seats_use_measured_plate_stroke_at_launch_edge(self):
        with (PUMP/"frames.jsonl").open() as stream:
            stroke = [(row["tick"], row["xyz"][0][2]) for row in map(json.loads, stream)
                      if 7100 <= row["tick"] <= 7227]
        for seat in (1, 2):
            pilot = approach(seat, "lower_pump")
            pilot.press = pilot.jump = pilot.started = 7006
            for t, z in stroke:
                # Sample the captured vertical cycle at the new staging XY.
                y = min(297, 296.3+max(0, t-7198)*.1)
                cmd = steer(pilot, t, (-191, y, z))
                if cmd[seat-1] & exit30.JUMP:
                    break
            self.assertEqual(cmd, (18, 0, 0, 0) if seat == 1 else (0, 18, 0, 0))
            self.assertTrue(7205 <= t < 7227)
            self.assertGreaterEqual(pilot.rides["lower_pump"]["z"], 20.5)

    @unittest.skipUnless((ROOF/"summary.json").exists() and P2.exists(), "roof recording unavailable")
    def test_southern_shore_replay_and_new_turn_away_from_overhang(self):
        proof = exit30.audit(ROOF)
        self.assertFalse(proof["complete"])
        self.assertEqual(proof["stop"], "blocked_crown")
        self.assertIsNone(proof["death"])
        self.assertEqual(proof["reached"]["bank"], 6205)
        self.assertEqual(proof["reached"]["upper_step"], 6881)
        pilot = exit30.Pilot(1, revision=3)
        with (ROOF/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                t = row["tick"]
                sample = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
                command = pilot.step(row["level"], sample, not row["scene"] and not row["gate"], row["pose"])
                if t == 6881:
                    self.assertEqual(command, (9, 0, 0, 0))
                    self.assertEqual(pilot.course[pilot.leg][0], "roof")
                    break
                self.assertEqual(list(command), row["sent"])

    @unittest.skipUnless((POOL/"frames.jsonl").exists() and P2.exists(), "pool recording unavailable")
    def test_native_restore_and_later_death_placement_are_distinct(self):
        proof = exit30.audit(POOL)
        self.assertFalse(proof["complete"])
        self.assertEqual((proof["marker_seat"], proof["seat"], proof["restored"]), (2, 1, 5043))
        self.assertEqual((proof["reached"]["mouth"], proof["death"], proof["placement"]),
                         (5539, 5721, 5721))
        self.assertEqual(proof["stop"], "blocked_pool")
        self.assertIsNone(proof["exit_tick"])
        self.assertNotIn("revision", proof)

    @unittest.skipUnless((POOL/"frames.jsonl").exists(), "pool recording unavailable")
    def test_shore_turn_replays_tunnel_and_stops_on_swamp_pose(self):
        pilot = exit30.Pilot(1)
        with (POOL/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                t = row["tick"]
                sample = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
                command = pilot.step(row["level"], sample, not row["scene"] and not row["gate"], row["pose"])
                if t < 5539:
                    self.assertEqual(list(command), row["sent"])
                elif t == 5539:
                    self.assertEqual(row["sent"], [10, 0, 0, 0])
                    self.assertEqual(command, (8, 0, 0, 0))
                    self.assertEqual(pilot.course[pilot.leg][0], "elbow")
                if pilot.stop:
                    break
        self.assertEqual((t, command, pilot.stop), (5617, IDLE, "swamp_fall"))

    @unittest.skipUnless((POOL/"frames.jsonl").exists(), "pool recording unavailable")
    def test_real_controller_is_visible_but_range_never_passes(self):
        with next(POOL.glob("*.world.log")).open("rb") as stream:
            data = next(line.split()[2:] for line in stream if line.startswith(b"WORLD 5585 "))
        self.assertTrue(exit30.portal_visible(data))
        self.assertFalse(exit30.portal_visible([item for item in data if not item.startswith(b"73,")]))
        with self.assertRaisesRegex(RuntimeError, "portal identity"):
            exit30.portal_visible([item.replace(b"STH_teleport", b"other") for item in data])
        paths, visit, boundary, clock = exit30.visits(POOL, 5044, 6321)
        self.assertIsNone(boundary)
        self.assertEqual(clock[5585], 542)
        self.assertEqual([key[5:] for _, _, key in visit["rows"] if key[1] == 73], [(1, 3)])
        self.assertNotIn(" 73 1 eCond_Lesser 1", paths[0].with_suffix(".trace.ai").read_text())

    @unittest.skipUnless((P2/"frames.jsonl").exists(), "P2 capture unavailable")
    def test_main_source_is_owned_primary_and_private_copy(self):
        original = exit30.route.hashes(P2)
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            manifest, before = exit30.stage(P2, folder)
            self.assertEqual((manifest["marker_seat"], manifest["switch"], manifest["passage"],
                              manifest["base"]), (2, 3990, [4839, 4880], 5043))
            self.assertEqual(before[0].revision, 5)
            self.assertEqual(exit30.route.hashes(folder), original)
            self.assertFalse((folder/"checkpoint.txt").exists())
            self.assertEqual(exit30.hub.saved(folder)[3], before[3])
            self.assertEqual(exit30.positions(before[3])[1], [-98.3709641, 269.733032, 2.03426218])
            pilot = exit30.Pilot(1)
            for t in range(5044, 5044+exit30.hub.SETTLE):
                sample = Frame(t, exit30.positions(before[3]), IDLE, IDLE)
                command = pilot.step(exit30.SOURCE, sample, True, IDLE)
            self.assertEqual(command, (4, 0, 0, 0))
            with self.assertRaisesRegex(RuntimeError, "committed Learn_31"):
                exit30.committed(folder, before, 5043)
        self.assertEqual(exit30.route.hashes(P2), original)

    @unittest.skipUnless((P1/"frames.jsonl").exists(), "P1 capture unavailable")
    def test_other_owner_is_taken_from_receipt_not_driver(self):
        proof, before = exit30.source_proof(P1)
        self.assertEqual((proof["marker_seat"], proof["base"]), (1, 4946))
        self.assertEqual(exit30.positions(before[3])[0], [-98.3562546, 269.76059, 2.03251386])

    @unittest.skipUnless((SHORT/"frames.jsonl").exists(), "short capture unavailable")
    def test_open_grille_and_stale_marker_47_cannot_stage(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaisesRegex(RuntimeError, "Incomplete gate"):
                exit30.stage(SHORT, Path(temp))
            self.assertFalse(list(Path(temp).iterdir()))

    @unittest.skipUnless((P2/"frames.jsonl").exists(), "P2 capture unavailable")
    def test_real_guest_ground_is_before_applied_jump_on_native_clock(self):
        # P2's gate run has a real jump on native step 2605. Replay with a
        # wire offset to exercise the post-restore time mapping.
        frames, clock = {}, {}
        with (P2/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                local = row["tick"]
                if 2600 <= local <= 2618:
                    t = 5043+local
                    clock[t] = local
                    frames[t] = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
        path = next(P2.glob("*.trace"))
        first, last = min(frames)+1, max(frames)
        gen, ground = exit30.guest_ground(path, clock, frames, first, last)
        self.assertEqual(gen, 2)
        self.assertEqual(ground, set(range(7643, 7648)))
        frames[7648] = Frame(7648, frames[7648].xyz, IDLE, IDLE)
        with self.assertRaisesRegex(RuntimeError, "P2 generation"):
            exit30.guest_ground(path, clock, frames, first, last)

    @unittest.skipUnless((P2/"frames.jsonl").exists(), "P2 capture unavailable")
    def test_real_applied_sample_rejects_rebinding_and_changed_inventory(self):
        sent = {(2, seq): sample for seq, sample in exit30.gate.writes(P2, 2).items()}
        with (P2/"frames.jsonl").open() as stream:
            row = next(r for r in map(json.loads, stream) if r["tick"] >= 4839 and r["held"][1])
        t = row["tick"]
        row["sent"] = list(IDLE)  # Only the applied echo is checked by host_frame.
        with next(P2.glob("*.world.log")).open("rb") as stream:
            parts = next(p for k, p in enumerate(exit30.hub.host_frames(stream, 1, t), 1) if k == t)
        sample, free, owners = exit30.host_frame(row, parts, None, None, sent)
        self.assertTrue(free and sample.held[1])
        self.assertEqual(len(set(owners)), 4)
        with self.assertRaisesRegex(RuntimeError, "owner"):
            exit30.host_frame(row, parts, owners[::-1], None, sent)
        with self.assertRaisesRegex(RuntimeError, "timed input"):
            exit30.host_frame(row, parts, owners, None, {})
        with self.assertRaisesRegex(RuntimeError, "disagreement"):
            exit30.host_frame(dict(row, world_sha256=["other"]+row["world_sha256"][1:]),
                              parts, owners, None, sent)
        with self.assertRaisesRegex(RuntimeError, "956"):
            exit30.host_frame(dict(row, cells=[0]*45), parts, owners, None, sent)

    @unittest.skipUnless((ARRIVAL/"destination.json").exists(), "real arrival unavailable")
    def test_departure_is_preserved_before_cleanup_and_never_replaced(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            exit30.preserve(ARRIVAL, folder)
            for name in ("transition.txt", "transition-entry.txt", "checkpoint-state.entry",
                         "checkpoint-state.exit", "exit-proof.txt", "checkpoint.log"):
                self.assertEqual((folder/name).read_bytes(), (ARRIVAL/name).read_bytes())
            if P2.exists():
                exit30.preserve(P2, folder)
                self.assertEqual((folder/"checkpoint.log").read_bytes(), (ARRIVAL/"checkpoint.log").read_bytes())

    @unittest.skipUnless((ARRIVAL/"destination.json").exists(), "real arrival unavailable")
    def test_actual_previous_handoff_is_not_a_learn31_exit(self):
        with self.assertRaisesRegex(RuntimeError, "native visit"):
            exit30.visits(ARRIVAL, 1, 2322)
        path = sorted(ARRIVAL.glob("*.trace"))[0]
        visit, = exit30.parse_trace(path.read_bytes())
        with self.assertRaisesRegex(RuntimeError, "teleport path"):
            exit30.native_exit(visit, path, {}, {}, 1, set())

    @unittest.skipUnless((ARRIVAL/"destination.json").exists(), "real arrival unavailable")
    def test_control_windows_reject_missing_guest_and_early_stop(self):
        # Exercise the shared movement criteria on the earlier hub landing.
        facts = json.loads((ARRIVAL/"destination.json").read_bytes())
        with (ARRIVAL/"frames.jsonl").open() as stream:
            samples = [(Frame(t, xyz, tuple(held), IDLE), tuple(command), not scene)
                       for t, _, scene, xyz, held, command in map(json.loads, stream) if t >= facts["arrival"]]
        ticks = {f.tick for f, _, _ in samples if any(f.held)}
        exit30.destination_control(samples, facts["moves"], ticks)
        with self.assertRaisesRegex(RuntimeError, "independent"):
            exit30.destination_control(samples, facts["moves"][:-1], ticks)
        with self.assertRaisesRegex(RuntimeError, "release"):
            exit30.destination_control(samples[:-4], facts["moves"], ticks)
        with self.assertRaisesRegex(RuntimeError, "Unbound"):
            exit30.destination_control(samples, facts["moves"], set())


if __name__ == "__main__":
    unittest.main()
