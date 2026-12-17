"""Offline control, retail geometry and capture checks. No sockets or launches."""
import contextlib
import hashlib
import io
import json
import math
import struct
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from net.test_progress import world_snapshot
from qa import learn31_route as route
from qa.cage_profiles import LEVELS
from qa.controls_live import Frame, IDLE, ROOT
from qa.first_cage import cage_readers
from qa.grapple_script import matches, read_level
from qa.mask_profiles import levels, mind
from qa.ski_profiles import Script, node


R15 = ROOT/"buildlogs/evidence/diagnostic-learn31-route-fnliyjcx"
R16_P1 = ROOT/"buildlogs/evidence/learn31-route-ti0x_yme"
R16_P2 = ROOT/"buildlogs/evidence/learn31-route-tdor18b0"


def frame(t, pos, mask=0, yaw=32769):
    return Frame(t, (pos,)*4, (mask, 0, 0, 0), (yaw,)*4)


def starting_at(name, pos, *, onward=False):
    pilot = route.Pilot(1, onward=onward)
    pilot.started = 1
    pilot.previous = pos
    pilot.leg = next(i for i, point in enumerate(pilot.course) if point[0] == name)
    return pilot


class Controls(unittest.TestCase):
    def test_explicit_mode_and_bounded_controls(self):
        opts = route.parse_args(["--arrival", "exit", "--seat", "2", "--onward"])
        self.assertTrue(opts.onward)
        self.assertEqual((opts.arrival, opts.direct, opts.seat), (Path("exit"), False, 2))
        for invalid in ([], ["--arrival", "exit", "--direct"], ["--direct", "--seat", "3"],
                        ["--direct", "--limit", "0"], ["--direct", "--limit", "12001"],
                        ["--audit", "file", "--direct"], ["--audit", "file", "--seat", "1"],
                        ["--audit", "file", "--onward"]):
            with self.subTest(invalid=invalid), contextlib.redirect_stderr(io.StringIO()), \
                    self.assertRaises(SystemExit):
                route.parse_args(invalid)

    def test_fall_and_free_landing_before_p2_input(self):
        pilot = route.Pilot(2)
        floor = (*route.SPAWN[:2], 14.6)
        for t in range(1, 101):
            sample = frame(t, route.SPAWN if t < 50 else floor)
            self.assertEqual(pilot.step(route.LEVEL, sample, t < 50, IDLE), IDLE)
        for t in range(101, 101+route.hub.SETTLE):
            command = pilot.step(route.LEVEL, frame(t, floor), True, IDLE)
        self.assertEqual((pilot.started, command), (145, (0, 2, 0, 0)))
        self.assertEqual(pilot.step(route.LEVEL, frame(146, floor), False, IDLE), IDLE)
        self.assertEqual(pilot.stop, "lost_control")
        with self.assertRaisesRegex(RuntimeError, "opening"):
            route.Pilot(1).step(route.LEVEL, frame(1, (-153, 525, 18)), True, IDLE)

    def test_grab_needs_echo_then_climb_pose_and_stalled_tree_aborts(self):
        run = route.APPROACH[-1][1:]
        for echo in (False, True):
            pilot = starting_at("runup", run)
            mask = pilot.step(route.LEVEL, frame(1, run), True, IDLE)[0]
            self.assertTrue(mask & route.JUMP)
            for t in range(2, 14):
                cmd = pilot.step(route.LEVEL, frame(t, run, mask if echo and t >= 4 else 0), True, IDLE)
            if not echo:
                self.assertEqual((cmd, pilot.stop), (IDLE, "unapplied_grab"))
                continue
            for t in range(14, 24):
                pos = (-202.7, 369.5+(t-13)*.38, 24.7+(t-13)*.55)
                cmd = pilot.step(route.LEVEL, frame(t, pos, mask), True, [80 << 16]*4)
                self.assertEqual(bool(cmd[0] & route.JUMP), t < 21)
            self.assertNotIn("grab", pilot.reached)
            cmd = pilot.step(route.LEVEL, frame(24, pos), True, [30 << 16]*4)
            self.assertEqual((pilot.reached["grab"], cmd), (24, (route.UP, 0, 0, 0)))
            for t in range(25, 151):
                cmd = pilot.step(route.LEVEL, frame(t, pos, route.UP), True, [31 << 16]*4)
            self.assertEqual((pilot.stop, cmd), ("stalled_climb_lower", IDLE))
            self.assertNotIn("lower", pilot.reached)

    def test_wall_basis_corrects_reversed_camera_and_drops_on_detach(self):
        pos = (-202, 374, 41)
        pilot = starting_at("south", pos)
        pilot.high = pilot.bend_z = pos[2]
        pilot.last_gain = 1
        for t in range(2, 13):
            p = (pos[0]-.05*t, *pos[1:])
            cmd = pilot.step(route.LEVEL, frame(t, p, route.RIGHT), True, [32 << 16]*4)
        self.assertEqual(pilot.reversals, [12])
        self.assertTrue(cmd[0] & route.LEFT)
        self.assertEqual(pilot.step(route.LEVEL, frame(13, p), True, [8 << 16]*4), IDLE)
        self.assertEqual(pilot.stop, "lost_tree_south")

    @unittest.skipUnless((R15/"frames.jsonl").exists(), "r15 diagnostic unavailable")
    def test_r15_replays_old_stop_and_new_pilot_continues_up(self):
        proof = route.audit(R15)
        self.assertEqual((proof["mode"], proof["complete"], proof["route_complete"]), ("direct", False, False))
        self.assertEqual((proof["reached"]["grab"], proof["shared_ticks"], proof["last_clip"], proof["stop"]),
                         (548, 553, 36, "lost_tree_lower"))
        pilot = route.Pilot(1)
        with (R15/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                sample = Frame(row["tick"], row["xyz"], tuple(row["held"]), row["yaw"])
                command = pilot.step(row["level"], sample, not row["scene"] and not row["gate"], row["pose"])
                if sample.tick < 553:
                    self.assertEqual(list(command), row["sent"])
        self.assertEqual(command, (route.UP, 0, 0, 0))
        self.assertEqual(pilot.wall_transitions, {"36": 553})
        self.assertEqual(pilot.reached, proof["reached"])
        self.assertIsNone(pilot.stop)

    def replay_r16(self, folder, seat, stop, last, change):
        with contextlib.redirect_stdout(io.StringIO()):
            proof = route.audit(folder)
        self.assertEqual((proof["mode"], proof["seat"], proof["stop"], proof["shared_ticks"]),
                         ("earned", seat, stop, last))
        self.assertFalse(proof["complete"] or proof["route_complete"])
        pilot = route.Pilot(seat)
        with (folder/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                sample = Frame(row["tick"], row["xyz"], tuple(row["held"]), row["yaw"])
                cmd = pilot.step(row["level"], sample, not row["scene"] and not row["gate"], row["pose"])
                if list(cmd) != row["sent"]:
                    break
        self.assertEqual(sample.tick, change)
        self.assertEqual(pilot.reached, proof["reached"])
        self.assertIsNone(pilot.stop)
        return pilot, sample, cmd

    @unittest.skipUnless((R16_P2/"frames.jsonl").exists(), "r16 P2 capture unavailable")
    def test_guest_turns_on_the_new_face_before_backsliding(self):
        pilot, sample, cmd = self.replay_r16(R16_P2, 2, "stalled_climb_north", 1037, 870)
        self.assertEqual((pilot.guest_turn, pilot.reversals), (870, [870]))
        self.assertEqual(cmd, (0, route.LEFT | route.UP, 0, 0))
        # Two outstanding RIGHT samples, then steady travel on the new face.
        x, y, z = sample.xyz[1]
        for n in range(1, 16):
            mask = route.UP | (route.RIGHT if n < 3 else route.LEFT)
            p = (x-.02*n, y+.06*max(0, n-2), z+.065*n)
            step = Frame(870+n, (p,)*4, (0, mask, 0, 0), sample.yaw)
            cmd = pilot.step(route.LEVEL, step, True, [0, 34 << 16, 0, 0])
            self.assertTrue(cmd[1] & route.LEFT)
        self.assertEqual(pilot.reversals, [870])

    @unittest.skipUnless((R16_P1/"frames.jsonl").exists(), "r16 P1 capture unavailable")
    def test_hero_keeps_camera_wrap_and_jumps_before_riser(self):
        pilot, sample, cmd = self.replay_r16(R16_P1, 1, "blocked_wood", 1700, 1299)
        self.assertIsNone(pilot.guest_turn)
        self.assertEqual((cmd, pilot.jumps["wood"]), ((route.RIGHT | route.JUMP, 0, 0, 0), {"request": 1299}))
        self.assertTrue(-213 < sample.xyz[0][0] <= route.WOOD_RUN)
        self.assertIn(1299, route.native_support(next(R16_P1.glob("*.trace")), 1, 1700))

    def test_wood_requires_a_fresh_echo_flight_release_and_supported_landing(self):
        start = (-212.6, 378.3, 62.5)
        pilot = starting_at("wood", start)
        for t in range(1, 14):
            cmd = pilot.step(route.LEVEL, frame(t, start, route.RIGHT), True, [2 << 16]*4)
        self.assertEqual((pilot.stop, cmd), ("unapplied_wood", IDLE))
        pilot = starting_at("wood", start)
        frames, rows, axes, ground = {}, {}, set(), {1, 2}
        for t in range(1, 65):
            frac = max(0, min(1, (t-3)/56))
            x, y, z = [a+(b-a)*frac for a, b in zip(start, route.WOOD[1:])]
            pos = x, y, z+3.4*math.sin(math.pi*frac)
            clip = 4 if 3 <= t < 59 else 2
            mask = (route.RIGHT if t < 50 else 0) | (route.JUMP if 3 <= t < 21 else 0)
            frames[t] = frame(t, pos, mask)
            rows[t] = dict(pose=[clip << 16]*4)
            if mask & route.RIGHT:
                axes.add(t)
            if t >= 59:
                ground.add(t)
            cmd = pilot.step(route.LEVEL, frames[t], True, rows[t]["pose"])
            if t <= 20:
                self.assertEqual(bool(cmd[0] & route.JUMP), t < 20)
            if "wood" in pilot.reached:
                break
        self.assertEqual((pilot.target[0], pilot.jumps["wood"]),
                         ("lip", dict(request=1, applied=3, released=21)))
        args = (pilot, "wood", frames, rows, axes, ground, pilot.reached["wood"])
        self.assertGreater(route.jump_proof(*args), 3)
        ground.remove(1)
        with self.assertRaisesRegex(RuntimeError, "supported jump"):
            route.jump_proof(*args)
        ground.add(1)
        axes.clear()
        with self.assertRaisesRegex(RuntimeError, "driven flight"):
            route.jump_proof(*args)

    def test_blends_preserve_steering_but_cannot_earn_a_bend_or_hide_a_stall(self):
        pos = (-202, 375, 36.5)
        pilot = starting_at("lower", pos)
        pilot.high = pilot.bend_z = pos[2]
        pilot.last_gain = 1
        for t in range(2, 15):
            point = (*pos[:2], pos[2]+(t-2)*.08)
            cmd = pilot.step(route.LEVEL, frame(t, point, route.UP), True, [36 << 16]*4)
            self.assertNotIn("lower", pilot.reached)
        self.assertEqual(cmd, IDLE)
        pilot.step(route.LEVEL, frame(15, point), True, [30 << 16]*4)
        self.assertEqual(pilot.reached["lower"], 15)
        for t in range(16, 150):
            cmd = pilot.step(route.LEVEL, frame(t, point), True, [39 << 16]*4)
            if pilot.stop:
                break
        self.assertEqual((pilot.stop, cmd), ("stalled_climb_south", IDLE))
        self.assertNotIn("south", pilot.reached)
        with self.assertRaisesRegex(RuntimeError, "revision"):
            route.Pilot(1, revision=999)

    def test_slide_passage_rejects_wrong_floor_and_outside_lane(self):
        for pos, expected in (((-240, 396, 58.8), "bend"), ((-241, 396, 46), "off_slide_west"),
                              ((-252, 396, 58.5), "off_slide_west")):
            pilot = starting_at("west", pos)
            cmd = pilot.step(route.LEVEL, frame(10, pos), True, [85 << 16]*4)
            self.assertEqual(pilot.stop or pilot.target[0], expected)
            self.assertEqual(cmd == IDLE, bool(pilot.stop))

    def test_marker_hold_needs_continuous_release_and_is_not_traversal(self):
        pilot = starting_at("marker", route.CHECKPOINT)
        for t in range(1, 101):
            cmd = pilot.step(route.LEVEL, frame(t, route.CHECKPOINT, 4 if t == 40 else 0), True, IDLE)
            self.assertEqual(cmd, IDLE)
            self.assertEqual(bool(pilot.stop), t == 100)
        with self.assertRaisesRegex(RuntimeError, "Incomplete tree"):
            route.native_course(pilot, {}, {}, set(), set(), {}, {})

    def test_onward_waits_for_marker_release_and_requires_new_grab(self):
        with self.assertRaisesRegex(RuntimeError, "onward"):
            route.Pilot(1, 2, onward=True)
        pilot = starting_at("marker", route.CHECKPOINT, onward=True)
        for t in range(1, 61):
            self.assertEqual(pilot.step(route.LEVEL, frame(t, route.CHECKPOINT), True, IDLE), IDLE)
        self.assertEqual((pilot.reached["marker"], pilot.target[0], pilot.stop), (60, "vines", None))
        cmd = pilot.step(route.LEVEL, frame(61, route.CHECKPOINT), True, IDLE)
        self.assertEqual(cmd, (route.UP | route.JUMP, 0, 0, 0))
        for t in range(62, 103):
            pos = tuple(a+(b-a)*(t-61)/41 for a, b in zip(route.CHECKPOINT, route.LAKE[0][1:]))
            mask = route.UP | (route.JUMP if t <= 80 else 0)
            pilot.step(route.LEVEL, frame(t, pos, mask), True, [(80 if t < 100 else 43) << 16]*4)
            self.assertNotIn("vines", pilot.reached)
        pilot.step(route.LEVEL, frame(103, pos), True, [30 << 16]*4)
        self.assertEqual(pilot.reached["vines"], 103)
        self.assertIsNone(pilot.stop)
        with self.assertRaisesRegex(RuntimeError, "Incomplete lake"):
            route.native_lake(pilot, {}, {}, set(), set(), {}, {})

    def test_lake_descent_uses_down_and_cannot_advance_off_wall(self):
        pos = (-122.6, 482.2, 19.5)
        pilot = starting_at("descent", pos, onward=True)
        cmd = pilot.step(route.LEVEL, frame(1, pos), True, [31 << 16]*4)
        self.assertEqual(cmd[0], route.DOWN)
        for t in range(2, 32):
            p = (*pos[:2], pos[2]-.1*(t-1))
            pilot.step(route.LEVEL, frame(t, p, route.DOWN), True, [36 << 16]*4)
        self.assertNotIn("descent", pilot.reached)
        pilot.step(route.LEVEL, frame(32, p, route.DOWN), True, [8 << 16]*4)
        self.assertEqual(pilot.stop, "lost_wall_descent")

    def test_native_passage_requires_wall_and_slide_evidence_in_their_windows(self):
        pilot = route.Pilot(1)
        pilot.started = 1
        pilot.stop = "observation_end"
        pilot.reached = {point[0]: 60*i for i, point in enumerate(route.COURSE[:-1], 1)}
        pilot.arrived = 60*len(route.COURSE)
        reached = pilot.reached
        frames, rows, axes, ground = {}, {}, set(), set()
        for t in range(1, pilot.arrived+1):
            wall = reached["grab"] <= t <= reached["crown"]
            slide = reached["chute"] <= t <= reached["bottom"]
            if not wall:
                axes.add(t)
                ground.add(t)
            rows[t] = dict(pose=[(31 if wall else 152 if slide else 2) << 16]*4)
            frames[t] = frame(t, (0, t*.12, 30+(t-reached["grab"])*.07 if wall else 0), 1 if wall else 2)
        for name, first in (("grab", reached["runup"]), ("branch", reached["crown"]),
                            ("wood", reached["branch"]+5)):
            pilot.jumps[name] = dict(request=first, applied=first+2, released=first+20)
            for t in range(first+2, first+45):
                ground.discard(t)
                rows[t]["pose"][0] = 4 << 16
                pos = (0, t*.12, frames[first].xyz[0][2]+4*math.sin(math.pi*(t-first)/45))
                frames[t] = frame(t, pos, (route.JUMP if t < first+20 else 0) | 2)
        visit = dict(rows=[(0, t, (route.LEVEL, 1, 0, 0, channel, old, target))
                           for t, channel, old, target in ((reached["grab"], 0, 3, 28),
                                                          (reached["grab"], 1, 3, 9),
                                                          (reached["chute"], 0, 41, 39),
                                                          (reached["chute"], 1, 1, 15))])
        args = (pilot, frames, rows, axes, ground, visit, {t: t for t in frames})
        self.assertGreater(route.native_course(*args)["climb_gain"], 30)
        ground.remove(reached["wood"])
        with self.assertRaisesRegex(RuntimeError, "wood landing"):
            route.native_course(*args)
        ground.add(reached["wood"])
        for t in range(reached["grab"]+1, reached["lower"]+1):
            rows[t]["pose"][0] = 36 << 16
        with self.assertRaisesRegex(RuntimeError, "owned travel to lower"):
            route.native_course(*args)
        for t in range(reached["grab"]+1, reached["lower"]+1):
            rows[t]["pose"][0] = 31 << 16
        visit["rows"].pop()
        with self.assertRaisesRegex(RuntimeError, "hero mode"):
            route.native_course(*args)
        for t in range(reached["chute"], reached["bottom"]+1):
            rows[t]["pose"][0] = 8 << 16
        with self.assertRaisesRegex(RuntimeError, "driven slide"):
            route.native_course(*args)
        for t in range(reached["grab"]+1, reached["lower"]+1):
            frames[t] = frame(t, frames[t].xyz[0], route.RIGHT)
        with self.assertRaisesRegex(RuntimeError, "driven ascent"):
            route.native_course(*args)


class Evidence(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)

    def test_direct_is_sealed_out_of_earned_chain(self):
        manifest, before = route.stage(route.parse_args(["--direct"]), self.folder)
        self.assertEqual(manifest, dict(mode="direct", base=0))
        self.assertIsNone(route.verify_entry(self.folder, before))
        with self.assertRaisesRegex(RuntimeError, "Diagnostic source"):
            route.source_proof(self.folder)
        (self.folder/"campaign.json").write_text("{}")
        with self.assertRaisesRegex(RuntimeError, "Direct diagnostic"):
            route.verify_entry(self.folder, before)

    def test_stages_only_fresh_audited_primary_not_summary_or_later_cp(self):
        source, copy = self.folder/"exit", self.folder/"copy"
        (source/"final").mkdir(parents=True)
        copy.mkdir()
        args = route.parse_args(["--arrival", str(source)])
        entry = world_snapshot(route.MAP, 7012, player=True)
        (source/"final/checkpoint-state.entry").write_bytes(entry)
        (source/"campaign.json").write_bytes(b"campaign")
        (source/"campaign.json.visit.entry").write_bytes(entry)
        (source/"summary.json").write_text('{"complete":true}')
        proof = dict(complete=False, revision=6, seat=1, exit_tick=7012, arrival=7013,
                     exit=dict(actor=73, seat=1), stop="observation_end")
        game = SimpleNamespace(level=route.MAP, previous="Learn_30", revision=6, entry=(10, 1, 0))
        with patch.object(route.exit30, "audit", return_value=proof) as audit, \
                patch.object(route.hub, "saved", return_value=(game, entry, None, None)) as saved:
            with self.assertRaisesRegex(RuntimeError, "Incomplete Learn_30"):
                route.stage(args, copy)
            audit.assert_called_once_with(source)
            proof["complete"] = True
            game.entry = (70, 1, 0)
            with self.assertRaisesRegex(RuntimeError, "10/1"):
                route.stage(args, copy)
            game.entry = (10, 1, 0)
            saved.return_value = (game, entry, None, (7100,))
            with self.assertRaisesRegex(RuntimeError, "fresh committed"):
                route.stage(args, copy)
            self.assertFalse(list(copy.iterdir()))
            saved.return_value = (game, entry, None, None)
            start, _ = route.stage(args, copy)
            self.assertEqual((start["base"], start["exit_tick"], start["entry"]), (0, 7012, [10, 1, 0]))
            self.assertEqual(route.route.hashes(copy), route.route.hashes(source))
            self.assertFalse((copy/"summary.json").exists())
            (copy/"campaign.json").write_text("new")
            self.assertEqual((source/"campaign.json").read_bytes(), b"campaign")

    def test_direct_replay_recomputes_commands_and_never_uses_summary(self):
        p = self.folder
        manifest, _ = route.stage(route.parse_args(["--direct"]), p)
        manifest.update(seat=1, limit=120, revision=route.REVISION)
        (p/"start.json").write_text(json.dumps(manifest))
        (p/"summary.json").write_text('{"complete":true}')
        (p/"a.trace").write_text("VISIT 1 Learn_31\nEDGE 2 Learn_31 20 2 19 0 1 2\n")
        (p/"a.trace.ai").write_text("Learn_31 2 20 1 eProc_GetUsedExitIdentifier -1\n")
        (p/"a.interaction.log").write_text("".join(f"LEVEL {t} {t} Learn_31\n" for t in range(1, 121)))
        (p/"a.life.log").touch()
        (p/"inputs.jsonl").write_text("".join(json.dumps([i, 1, mode])+"\n"
            for i in range(1, 5) for mode in ("TIMED", "HEADING")))
        xyz = " ".join(map(str, route.SPAWN))
        rows = []
        with (p/"session-a.world.log").open("w") as stream:
            for t in range(1, 121):
                world = f"WORLD {t} 12 12 0 0"
                digest = hashlib.sha256(world.encode()).hexdigest()
                stream.write(f"LIFE {t} 0 0 0 0 0\nCREDIT {t} 0 0 -1\nOWNERS {t} 1 2 3 4\n"
                             f"EXTRA {t} 12 {xyz} 12 30 {xyz} 12 30\nSTATE {t} {xyz} 1 {xyz}\n"
                             f"KEYS {t}"+12*" 0"+f"\nFLAGS {t}"+7*" 0"+f"\nCELLS {t}"+45*" 0"+
                             f"\nSAMPLES {t}"+8*" 0"+f"\nEGATE {t} 0\nSCENE {t} 0\n{world}\n")
                rows.append(dict(tick=t, level=route.LEVEL, scene=0, gate=0, xyz=[route.SPAWN]*4,
                                 held=IDLE, yaw=IDLE, pose=IDLE, sent=IDLE, hp=[12]*4, credit=[0, 0, -1],
                                 flags=[0]*7, cells=[0]*45, world_sha256=[digest]*4))
        frames = p/"frames.jsonl"
        frames.write_text("\n".join(map(json.dumps, rows)))
        result = route.audit(p)
        self.assertEqual((result["stop"], result["complete"], result["entry_read"]), ("limit", False, 2))
        rows[70]["sent"] = [2, 0, 0, 0]
        frames.write_text("\n".join(map(json.dumps, rows)))
        with self.assertRaisesRegex(RuntimeError, "pilot command"):
            route.audit(p)
        rows[70]["world_sha256"][0] = "other"
        frames.write_text("\n".join(map(json.dumps, rows)))
        with self.assertRaisesRegex(RuntimeError, "disagreement"):
            route.audit(p)

    def test_checkpoint_binds_support_owner_world_and_durable_pair(self):
        p = self.folder
        xyz = " ".join(map(str, route.CHECKPOINT))
        state = world_snapshot(route.MAP, 100)
        row = "CP2 Learn_31 100"+(" "+xyz)*4
        (p/"checkpoint.txt").write_bytes((row+"\n").encode())
        (p/"checkpoint-state.bin").write_bytes(state)
        (p/"checkpoint.log").write_text(f"CAPTURE {row} OVERLAP\n")
        (p/"session-test.world.log").write_text(
            f"LIFE 100 0 0\nOWNERS 100 11 12 13 14\nSTATE 100 {xyz} 1 0 0 0\n"
            f"EXTRA 100 12 0 0 0 12 30 0 0 0 12 30\n"
            f"WORLD 100 12 12 1 0 38,GenCheckpoint,CHR_CheckP,14,0,0,{xyz.replace(' ', ',')}\n")
        pilot = route.Pilot(1)
        pilot.reached["shore"] = 70
        fields = route.world_fields(state)
        rows = {100: dict(flags=[0]*7, cells=[int.from_bytes(fields[k][-1], "little") for k in route.WORDS],
                          credit=[0, 0, -1], xyz=[route.CHECKPOINT]*4)}
        args = (p, pilot, rows, {100}, {100})
        with self.assertRaisesRegex(RuntimeError, "owned checkpoint"):
            route.checkpoint(*args, None, None)
        (p/"a.life.log").write_text(f"MARKER_SAVE Learn_31 100 38 1 15 0 {xyz} {xyz}\n")
        proof = route.checkpoint(*args, None, None)
        self.assertEqual(proof["trigger"]["actor"], 38)
        pilot.index = 1
        with self.assertRaisesRegex(RuntimeError, "owned checkpoint"):
            route.checkpoint(*args, None, None)
        pilot.index = 0
        before = (None, world_snapshot(route.MAP, 50, player=True))
        with self.assertRaisesRegex(RuntimeError, "durable"):
            route.checkpoint(*args, before, None)
        record = (100, (row+"\n").encode(), state, None)
        self.assertEqual(route.checkpoint(*args, before, record), proof)
        rows[100]["cells"][1] ^= 1
        with self.assertRaisesRegex(RuntimeError, "saved World"):
            route.checkpoint(*args, before, record)


@unittest.skipUnless((ROOT/"patched/local.json").is_file(), "No configured retail data")
class Retail(unittest.TestCase):
    def test_checkpoint_binding_and_slide_floor_pairs(self):
        name = "Learn_31/Learn_31.sna"
        if not (levels()/name).exists():
            self.skipTest("Learn_31 unavailable")
        data = read_level(levels(), name, {name: LEVELS[route.MAP]})
        word, ptr = cage_readers(data)
        actor = (0xc735, 38, 23, 30, "JCP_CHR_CheckP_I4")
        brain = mind(data, ptr, actor)
        storage = ptr(brain+12)
        self.assertEqual([word(ptr(storage+k)) for k in (4, 8)], [0x21515a0]*2)
        self.assertLess(math.dist(struct.unpack_from("<3f", data, ptr(ptr(actor[0]+12)+36)+4),
                                  route.CHECKPOINT), .001)
        rule = ptr(ptr(ptr(ptr(ptr(brain)))+12))
        matches(data, rule, (0, 0), (1, 10), (0, 11), (12, 1), (11, 0), (0, 8),
                (2, 11), (2, 12), (23, 0x1b5ad8), (11, 29))
        pairs = [(0x77db0, i) for i in (7, 2, 15)]+[(0x7ac8c, i) for i in range(8, 33, 6)]
        pairs += [(0x7db74, i) for i in (0, 6)]
        self.assertEqual(len(route.SLIDE), len(pairs))
        for (start, i), (label, *target) in zip(pairs, route.SLIDE):
            points = struct.unpack_from("<6f", data, start+12*i)
            center = [(x+y)/2 for x, y in zip(points[:3], points[3:])]
            self.assertLess(math.dist(center, target), .1, label)

    def test_wood_step_bank_and_shelf_are_on_retail_faces(self):
        name = "Learn_31/Learn_31.sna"
        if not (levels()/name).exists():
            self.skipTest("Learn_31 unavailable")
        data = read_level(levels(), name, {name: LEVELS[route.MAP]})
        word, ptr = cage_readers(data)
        self.assertEqual(struct.unpack_from("<3H", data, ptr(0x3c244+8)+60), (8, 9, 7))
        normal = struct.unpack_from("<3f", data, ptr(0x3c244+16)+120)
        self.assertGreater(normal[0], .98)
        self.assertLess(normal[2], .12)
        self.assertTrue(route.LIMB[0][1] > route.WOOD_RUN > -213.9)
        for verts, mesh, n, point in ((0x3c14c, 0x3c244, 1, route.WOOD),
                                      (0x7dfe8, 0x7e1b8, 2, route.BANK[0]),
                                      (0x48e94, 0x4a1f0, 6, route.SHELF)):
            ids = struct.unpack_from("<3H", data, ptr(mesh+8)+6*n)
            a, b, c = [struct.unpack_from("<3f", data, verts+12*i) for i in ids]
            _, x, y, z = point
            for u, v in ((a, b), (b, c), (c, a)):
                self.assertGreater((v[0]-u[0])*(y-u[1])-(v[1]-u[1])*(x-u[0]), 0, point)
            normal = struct.unpack_from("<3f", data, ptr(mesh+16)+12*n)
            self.assertLess(abs(sum((p-q)*s for p, q, s in zip((x, y, z), a, normal))), .05)
        for mesh, material in ((0x4e9f4, 0x40), (0x4ec1c, 0x40), (0x4f010, 0x8040)):
            self.assertEqual(word(ptr(ptr(mesh)+12)) >> 16, material)
        portal = struct.unpack_from("<3f", data, ptr(ptr(0x11bf9+12)+36)+4)
        self.assertGreater(math.dist(portal, route.SHELF[1:]), 6+1.5)

    def test_native_wall_and_slide_controllers(self):
        if not (levels()/"Fix.sna").exists():
            self.skipTest("Fix unavailable")
        data = read_level(levels(), "Fix.sna")
        hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
        matches(data, hero.macro(29)+16, (1, 62), (17, 64), (1, 2), (1, 62), (17, 32768))
        matches(data, hero.macro(21)+23*8, (4, 71), (28, hero.target(28)), (28, 0x2290200))
        def clip(state):
            return hero.word(hero.ptr(state+4)+24) & 65535

        matches(data, hero.rule(41)+52*8, (4, 71), (28, hero.target(39)), (28, 0x2290248))
        for behavior, clips in ((28, route.CLIMB), (39, route.SLIDING)):
            actions = {}
            at = hero.rule(behavior)
            while node(data, at)[0]:
                if node(data, at)[1] == 24:
                    state = hero.ptr(at)
                    actions[clip(state)] = state
                at += 8
            self.assertTrue(set(clips) <= actions.keys())
            if behavior == 39:
                for n, expected in zip((444, 456, 468), route.SLIDING):
                    at = hero.rule(39)+n*8
                    self.assertEqual(node(data, at-8)[1:], (4, 72))
                    self.assertEqual(clip(hero.ptr(at)), expected)
            if behavior == 28:
                # State.h: transition list at +8, target/via at +4/+8;
                # next state and linked mechanics at +32/+36 respectively.
                transitions = {}
                for source in clips:
                    state = actions[source]
                    link = hero.ptr(state+8)
                    while True:
                        target = hero.ptr(link+4)
                        if target in actions.values() and clip(target) in clips:
                            via = hero.ptr(link+8)
                            self.assertEqual(hero.ptr(via+32), target)
                            self.assertEqual(hero.word(via+36), hero.word(actions[30]+36))
                            transitions[source, clip(target)] = clip(via)
                        if not hero.word(link):
                            break
                        link = hero.ptr(link)
                self.assertEqual(transitions[32, 30], 36)
                self.assertEqual(set(transitions.values()), set(route.WALL_TRANSITIONS))


if __name__ == "__main__":
    unittest.main()
