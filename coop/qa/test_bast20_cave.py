"""Offline control, installed PC layout and earned R18-R21 journal checks."""
import contextlib
import io
import json
import math
import shutil
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from abilities.early_route import DOWN
from campaign import staged_profiles
from campaign.compile_events import parse_trace
from net.progress import Progress
from qa import bast20_cave as cave
from qa.controls_live import Frame, IDLE, ROOT
from qa.direct_teleport_profiles import cage_readers, levels, read_level
from qa.grapple_script import matches
from qa.ski_profiles import Script


ROOT_LOGS = ROOT/"buildlogs/evidence"
EARNED = ROOT_LOGS/cave.SOURCE
NEGATIVE = ROOT_LOGS/"bast20-route-oaakfcnr"
RESUMED = ROOT_LOGS/"bast20-cave-fv1jbp6s"
PASSED = ROOT_LOGS/cave.R19
ISLAND = ROOT_LOGS/"bast20-cave-8uxlyga3"
SAVE75 = ROOT_LOGS/"bast20-cave-9uoe8n2d"
SAVE99 = ROOT_LOGS/"bast20-cave-o7v12r6w"
NOTCH = ROOT_LOGS/"bast20-cave-95_xdkmr"
LOFT = ROOT_LOGS/"bast20-cave-wb4x8ysj"
SAVE76 = ROOT_LOGS/cave.R21
YARD = ROOT_LOGS/"bast20-cave-4jl_xd_u"
MISS79 = ROOT_LOGS/"bast20-cave-f1qlk4el"
SILL = ROOT_LOGS/"bast20-cave-ivk_vyyu"
HANG = ROOT_LOGS/"bast20-cave-bpitahqn"
TOUCH = ROOT_LOGS/"bast20-cave-vcv1ncwe"
SPRING = ROOT_LOGS/"bast20-cave-xmbnd1qb"
WELL = ROOT_LOGS/"bast20-cave-bhkyc7ps"
SNAP = ROOT_LOGS/"bast20-cave-jy_kvf5x"
SHORT = ROOT_LOGS/"bast20-cave-_2wfpqj9"
BLOCK81 = ROOT_LOGS/"bast20-cave-yajjeqy2"
BLOCK27 = ROOT_LOGS/"bast20-cave-w3is_dd1"
ARRIVAL = ROOT_LOGS/"bast20-cave-_d7mk79q"


def frame(t, pos, mask=0):
    return Frame(t, (cave.bast.HERO, pos, cave.bast.GUEST, cave.bast.GUEST), (0, mask, 0, 0), (1,)*4)


class Controls(unittest.TestCase):
    def test_no_direct_start_or_override(self):
        opts = ["--route", str(EARNED)]
        for invalid in ([], ["--direct"], opts+["--seat", "1"], opts+["--limit", "0"],
                        opts+["--origin", "76"], opts+["--revision", "1"], ["--audit", "file", "--limit", "1000"],
                        ["--audit-source", "file"]+opts):
            with self.subTest(invalid=invalid), contextlib.redirect_stderr(io.StringIO()), \
                    self.assertRaises(SystemExit):
                cave.parse_args(invalid)
        with tempfile.TemporaryDirectory() as work, patch.object(cave.bast, "audit") as audit:
            for source in (NEGATIVE, EARNED.parent/cave.bast.SOURCE, Path(work)/cave.SOURCE):
                with self.assertRaises(RuntimeError):
                    cave.stage(source, Path(work))
            audit.assert_not_called()
            self.assertFalse(list(Path(work).iterdir()))
        for revision in (None, True, 0, cave.REVISION+1, 1.0, "2"):
            with self.subTest(revision=revision), self.assertRaisesRegex(RuntimeError, "revision"):
                cave.Pilot(110, revision)

    def test_visit_and_input_guards(self):
        p = cave.Pilot(110)
        f = frame(101, cave.bast.CHECKPOINT)
        with self.assertRaisesRegex(RuntimeError, "arrival"):
            p.step(cave.TARGET, f, True, IDLE)
        with self.assertRaisesRegex(RuntimeError, "competing"):
            p.step(cave.LEVEL, f._replace(held=(0, 0, 0, 1)), True, IDLE)
        for t in range(1, 100):
            self.assertEqual(p.step(cave.LEVEL, f._replace(tick=t), False, IDLE), IDLE)
        self.assertIsNone(p.started)
        # A short false release before the opening lock must not start the timer.
        for t in range(100, 257):
            self.assertEqual(p.step(cave.LEVEL, f._replace(tick=t), t != 150, IDLE), IDLE)
        self.assertEqual(p.step(cave.LEVEL, f._replace(tick=257), True, IDLE), (0, 4, 0, 0))
        self.assertEqual((p.approach.in_range, p.started), (151, 257))
        p.step(cave.LEVEL, frame(258, cave.bast.CAVE), True, IDLE)
        self.assertEqual(p.stop, "discontinuity")

    def test_lip_requires_echo_release_and_correct_landing_storey(self):
        p = cave.Pilot(110)
        p.started, p.landing = 1, 100
        p.previous = pos = cave.CAVE[0][1:]
        command = p.step(cave.LEVEL, frame(101, pos), True, IDLE)
        self.assertEqual(command, (0, cave.UP | cave.JUMP, 0, 0))
        for t in range(102, 114):
            p.step(cave.LEVEL, frame(t, pos), True, IDLE)
        self.assertEqual(p.stop, "unapplied_island")
        self.assertNotIn("island", p.reached)

        # Exercise only button timing, not a purported successful jump.
        p = cave.Pilot(110)
        p.started, p.landing, p.previous = 1, 100, pos
        for t in range(101, 146):
            held = cave.UP | (cave.JUMP if 104 <= t <= 121 else 0)
            command = p.step(cave.LEVEL, frame(t, pos, held), True, (6 << 16,)*4 if t > 101 else IDLE)
            self.assertEqual(bool(command[1] & cave.JUMP), t < 121 or t >= 141)
        self.assertEqual(p.jumps["island"], dict(request=101, applied=104, released=122))
        wrong = (*cave.CAVE[1][1:3], -79.8)
        p.previous = wrong
        for t in range(146, 160):
            p.step(cave.LEVEL, frame(t, wrong), True, IDLE)
        self.assertEqual(p.target[0], "island")

    def test_island_needs_settled_outside_support_before_walk_in(self):
        p = cave.Pilot(110, revision=2)
        p.started, p.landing, p.leg = 1, 100, 1
        p.reached["lip"] = 110
        p.jumps["island"] = dict(request=110, applied=112, released=130)
        p.previous = pos = cave.CAVE[1][1:]
        for t in range(160, 168):
            self.assertEqual(p.step(cave.LEVEL, frame(t, pos, cave.UP if t < 165 else 0), True, IDLE), IDLE)
        self.assertNotIn("island", p.reached)
        self.assertEqual(p.step(cave.LEVEL, frame(168, pos), True, IDLE), (0, cave.UP, 0, 0))
        self.assertEqual(p.reached["island"], 168)
        self.assertEqual(p.target[0], "save75")
        # Inside the sphere but still short of the desired walk-in margin.
        near = (48.5, 43.75, -80.98)
        self.assertLess(math.dist(near, cave.MARKERS[75]), 1.5)
        p.previous = near
        self.assertEqual(p.step(cave.LEVEL, frame(180, near), True, IDLE), (0, cave.UP, 0, 0))
        self.assertEqual(p.idle, 0)

    def test_island_coast_reacquires_only_after_rest_and_keeps_walk_history(self):
        p = cave.Pilot(110)
        p.started, p.landing, p.leg = 1, 100, 1
        p.reached["lip"] = 110
        p.jumps["island"] = dict(request=110, applied=112, released=130)
        p.previous = (49, 45.74, -80.8)
        # Already inside the braking distance. The turn should not restart
        # on neutral echo while still moving, nor advance at rest if short.
        for t, y, held in ((182, 45.62, 1), (183, 45.5, 1), (184, 45.4, 0), (185, 45.36, 0)):
            self.assertEqual(p.step(cave.LEVEL, frame(t, (49, y, -81.07), held), True,
                                    (81 << 16,)*4 if t == 182 else IDLE), IDLE)
        self.assertEqual(p.step(cave.LEVEL, frame(186, (49, 45.36, -81.07)), True, IDLE)[1], cave.UP)
        self.assertNotIn("island", p.reached)
        pos = cave.CAVE[1][1:]
        for t in range(187, 281):
            self.assertEqual(p.step(cave.LEVEL, frame(t, pos, cave.UP if t == 187 else 0), True, IDLE), IDLE)
        self.assertEqual(p.reached["island"], 191)
        self.assertEqual(p.step(cave.LEVEL, frame(281, pos), True, IDLE)[1], cave.UP)
        self.assertEqual(p.idle, 0)

    def test_walk_in_brakes_on_velocity_but_still_requires_full_release(self):
        p = cave.Pilot(110)
        p.started, p.landing, p.leg = 1, 100, 2
        p.reached["island"] = 190
        p.previous = (48.33, 43.85, -80.99)
        for t, y in enumerate((43.70, 43.55, 43.41, 43.32, 43.26, 43.23), 300):
            held = cave.UP if t < 302 else 0
            self.assertEqual(p.step(cave.LEVEL, frame(t, (48.33, y, -80.96), held), True, IDLE), IDLE)
        self.assertEqual(p.idle, 1)
        for t in range(306, 365):
            self.assertFalse(p.stop)
            self.assertEqual(p.step(cave.LEVEL, frame(t, p.previous), True, IDLE), IDLE)
        self.assertEqual((p.stop, p.reached["save75"]), ("observation_end", 364))

    def test_next_leg_reserves_descent_then_brakes_before_launch_run(self):
        p = cave.Pilot(75)
        p.leg, p.started = 3, 50
        p.reached["launch2"] = 100
        p.jumps["rock1"] = dict(request=100, applied=103, released=122)
        p.previous = pos = (48.9, 26, -78)
        for t in (140, 158, 159):
            mask = p.step(cave.LEVEL, frame(t, pos, cave.UP), True, (81 << 16,)*4)[1]
            self.assertEqual(bool(mask & cave.JUMP), t == 159)
        p.previous = (47.8, 24.58, -80)
        for t, y in enumerate((24.5, 24.42, 24.34, 24.27), 180):
            self.assertEqual(p.step(cave.LEVEL, frame(t, (47.8, y, -80), cave.UP if t < 182 else 0),
                                    True, (22 << 16,)*4), IDLE)
        pos = p.target[1:]
        p.previous = pos
        for t in range(210, 214):
            mask = p.step(cave.LEVEL, frame(t, pos), True, IDLE)[1]
        self.assertEqual((p.target[0], mask), ("launch3", cave.UP | cave.LEFT))
        self.assertIsNone(p.stop)

    def test_bank_steers_around_low_east_edge(self):
        p = cave.Pilot(75)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "bank")
        p.started = 50
        p.previous = pos = (53.5, -20.1, -77)
        self.assertEqual(p.step(cave.LEVEL, frame(70, pos), True, IDLE)[1], cave.LEFT | cave.JUMP)
        self.assertFalse(p.around)
        p.previous = pos = (56.9, -20.4, -76)
        self.assertTrue(p.step(cave.LEVEL, frame(71, pos), True, IDLE)[1] & cave.UP)
        self.assertTrue(p.around)

    def test_wall_gap_cannot_cover_detachment_or_earn_a_jump(self):
        for bad in (0, 7, 8 << 16, 43 << 16, 81 << 16):
            with self.subTest(pose=bad):
                p = cave.Pilot(99)
                p.leg = next(i for i, v in enumerate(p.course) if v[0] == "crown")
                p.started, p.last_gain = 1, 100
                p.previous = pos = p.target[1:]
                p.high = pos[2]
                for t, pose in enumerate((39 << 16, 0, bad), 101):
                    cmd = p.step(cave.LEVEL, frame(t, pos, cave.UP), True, (0, pose, 0, 0))
                    self.assertFalse(cmd[1] & cave.JUMP)
                    if t < 103:
                        self.assertIsNone(p.stop)
                self.assertEqual((cmd, p.stop), (IDLE, "lost_wall_crown"))
                self.assertFalse(p.reached or p.jumps)

    def test_notch_defers_lateral_input_and_corrects_wrong_camera_sign(self):
        p = cave.Pilot(99)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "notch")
        p.started, p.last_gain = 1, 100
        p.previous = (60.95, -39.1, -68.1)
        p.high = p.previous[2]
        # Control probes only. First try west above the apron, then
        # measure ten ticks of movement the wrong way on that echo.
        for t in range(101, 118):
            pos = (60.95, -39.1, -68.1+.1*(t-100))
            cmd = p.step(cave.LEVEL, frame(t, pos, cave.UP), True, (31 << 16,)*4)
            self.assertEqual(cmd[1], cave.UP if pos[2] < -66.5 else cave.UP | cave.RIGHT)
        for t in range(118, 129):
            pos = (60.95+.07*(t-117), -39, -66.4+.07*(t-117))
            cmd = p.step(cave.LEVEL, frame(t, pos, cave.UP | cave.RIGHT), True, (31 << 16,)*4)
        self.assertEqual((p.reversals, cmd), ([128], (0, cave.UP | cave.LEFT, 0, 0)))
        self.assertFalse(p.reached or p.stop)

    def test_isolated_blanks_still_require_a_climb_pose_at_the_notch(self):
        p = cave.Pilot(99)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "notch")
        p.started, p.last_gain = 1, 100
        p.previous = pos = (59.3, -38.8, -64.3)
        p.high = pos[2]
        for t, clip in enumerate((31, 0, 39, 0, 31), 101):
            point = (pos[0], pos[1], pos[2]+.1*(t-104))
            cmd = p.step(cave.LEVEL, frame(t, point, cave.UP), True, (clip << 16,)*4)
            self.assertIsNone(p.stop)
            if t < 105:
                self.assertNotIn("notch", p.reached)
        self.assertEqual((p.target[0], cmd), ("west", (0, cave.RIGHT, 0, 0)))

    def test_loft_turn_needs_clearance_full_climb_and_straight_echo(self):
        p = cave.Pilot(99)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "crown")
        p.started, p.last_gain, p.high = 1, 100, -5.84
        p.previous = (51.15, -38.49, -5.84)
        # Already within the usual waypoint tolerance. Correct west,
        # then wait for the echoed side key and remaining drift to clear.
        for t, (x, key, clip) in enumerate(((51.15, cave.UP, 31), (50.98, cave.RIGHT, 32),
                                           (50.93, cave.UP, 31), (50.92, cave.UP, 35),
                                           (50.91, cave.UP, 0), (50.90, cave.UP, 31)), 101):
            cmd = p.step(cave.LEVEL, frame(t, (x, -38.49, -5.84), key), True, (clip << 16,)*4)
            if t == 101:
                self.assertEqual(cmd, (0, cave.UP | cave.RIGHT, 0, 0))
            if t < 106:
                self.assertFalse(cmd[1] & cave.JUMP or p.jumps or p.reached)
        self.assertEqual(cmd, (0, DOWN | cave.LEFT | cave.JUMP, 0, 0))
        self.assertEqual(p.reached, {"crown": 106})
        # Press and glide timing come from the echo, not the request.
        for t in range(107, 147):
            mask = cmd[1] if t >= 109 else cave.UP
            cmd = p.step(cave.LEVEL, frame(t, p.previous, mask), True, (4 << 16,)*4)
            self.assertEqual(bool(cmd[1] & cave.JUMP), t < 126 or t == 146)
        self.assertEqual(p.jumps["loft"], dict(request=106, applied=109, released=127))
        self.assertEqual(p.step(cave.LEVEL, frame(147, p.previous), False, IDLE), IDLE)
        self.assertEqual(p.stop, "lost_control")

    def test_loft_coasts_before_supported_walk_to_switch(self):
        p = cave.Pilot(99)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "loft")
        p.started, p.previous = 1, (57.05, -35.2, -3.49)
        p.reached["crown"] = 100
        p.jumps["loft"] = dict(request=100, applied=102, released=121)
        for t, x in enumerate((57.13, 57.21, 57.29, 57.36, 57.42, 57.47), 180):
            pos = (x, -35.2, -3.49-.06*(t-180))
            held = cave.LEFT if t < 182 else 0
            self.assertEqual(p.step(cave.LEVEL, frame(t, pos, held), True, (22 << 16,)*4), IDLE)
        self.assertEqual(p.coasting, "loft")
        for t in range(186, 190):
            pos = (57.55, -35.2, -3.78)
            self.assertEqual(p.step(cave.LEVEL, frame(t, pos), True, IDLE), IDLE)
        self.assertNotIn("loft", p.reached)
        self.assertEqual(p.step(cave.LEVEL, frame(190, pos), True, IDLE), (0, DOWN, 0, 0))
        self.assertEqual(p.target[0], "aim42")
        self.assertFalse(p.firing)

    def test_contact_needs_full_3d_radius_and_distinct_handoff(self):
        p = cave.Pilot(76)
        p.leg, p.started = len(p.course)-1, 100
        p.previous = pos = (69.65, -66.5, 5.61)
        f = frame(150, cave.bast.GUEST)
        self.assertEqual(p.step(cave.LEVEL, f._replace(xyz=(pos, *f.xyz[1:])), True, IDLE), (1, 0, 0, 0))
        self.assertIsNone(p.contact)
        p.previous = pos = (69.65, -66.5, -3.82)
        f = f._replace(tick=160, xyz=(pos, *f.xyz[1:]))
        self.assertEqual(p.step(cave.LEVEL, f, True, IDLE), IDLE)
        self.assertEqual(p.contact, 160)
        self.assertIsNone(p.arrival)
        p.step(cave.LEVEL, f._replace(tick=881), False, IDLE)
        self.assertEqual(p.stop, "blocked_ride")

    def test_p1_fallback_at_high_marker_cannot_share_writer(self):
        p = cave.Pilot(76, revision=5)
        f = Frame(0, ((94.8, -23.5, 2.5), cave.MARKERS[76], (94.8, -23.5, 2.5),
                      (94.8, -23.5, 2.5)), IDLE, IDLE)
        for t in range(1, 47):
            command = p.step(cave.LEVEL, f._replace(tick=t), True, IDLE)
        self.assertEqual(command, (cave.LEFT, 0, 0, 0))
        with self.assertRaisesRegex(RuntimeError, "competing"):
            p.step(cave.LEVEL, f._replace(tick=47, held=(0, 4, 0, 0)), True, IDLE)


@unittest.skipUnless((EARNED/"frames.jsonl").exists() and (NEGATIVE/"frames.jsonl").exists(),
                     "R18 journals unavailable")
class Journals(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = cave.original(EARNED)
        cls.before = cave.hub.saved(EARNED)
        with (NEGATIVE/"frames.jsonl").open() as stream:
            cls.rows = {r["tick"]: r for r in map(json.loads, stream)}
        cls.path, = NEGATIVE.glob("*.trace")
        cls.visit, = parse_trace(cls.path.read_bytes())
        cls.clock = cave.hub.clocks([cls.path], 1, max(cls.rows), 0,
                                    cave.hub.ONWARD._replace(level=cave.LEVEL))

    def test_real_primary_offline_resume_and_no_unearned_staging(self):
        game, entry, _, record = self.before
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            with patch.object(cave.bast, "audit", return_value={"complete": False}):
                with self.assertRaisesRegex(RuntimeError, "Incomplete R18"):
                    cave.stage(EARNED, folder)
            self.assertFalse(list(folder.iterdir()))
            for name in self.files:
                (folder/name).write_bytes((EARNED/name).read_bytes())
            box = folder/"scratch"
            box.mkdir()
            save = folder/"campaign.json"
            checkpoints = cave.cp.Checkpoints(box, cave.MAP, campaign_path=save, campaign_id=game.campaign_id)
            self.assertEqual(checkpoints.request_resume(Progress.for_campaign(save, 7)), 780)
            self.assertEqual((box/"restore.txt").read_bytes(), record[1])
            self.assertEqual((box/"checkpoint-state.entry").read_bytes(), entry)
            self.assertEqual((box/"checkpoint-state.bin").read_bytes(), record[2])
            self.assertEqual(cave.exit30.positions(record), [[24.4360409, 69.4124222, -60.1521149]]*4)
            self.assertEqual(cave.host.recovery_report(save)["selected"], "primary")
        with self.assertRaisesRegex(RuntimeError, "CP2 roster"):
            cave.first_frame(self.rows[781], record)

    def test_negative_tail_matches_commands_but_has_no_trapdoor(self):
        pilot = cave.Pilot(110, revision=1)
        # The last 46 stationary samples before P2's first onward command.
        for t in range(782, max(self.rows)+1):
            r = self.rows[t]
            f = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
            command = pilot.step(r["level"], f, not r["gate"] and not r["scene"], r["pose"])
            self.assertEqual(list(command), r["sent"], t)
        self.assertEqual((pilot.started, pilot.approach.bait, pilot.stop), (827, 1058, "blocked_trapdoor"))
        self.assertIsNone(pilot.landing)
        native, events = cave.bast.scripts(self.path, self.visit, self.clock)
        self.assertEqual(len(native["barrel_requests"]), 9)
        self.assertEqual((native["panel_writes"], native["door_checks"]), ([], []))
        with self.assertRaisesRegex(RuntimeError, "panel or door"):
            cave.bast.trapdoor(dict(pilot.approach.snapshot(), native=native), events, self.clock, {}, set(), {})

    def test_real_peer_consensus_lease_and_heading(self):
        sent = cave.exit30.writes(NEGATIVE, self.rows)
        world, = NEGATIVE.glob("session-*.world.log")
        with world.open("rb") as stream:
            parts = list(cave.hub.host_frames(stream, 1, 880))[-1]
        r = self.rows[880]
        with patch.object(cave.exit30, "SOURCE", cave.LEVEL):
            f, free, owners = cave.exit30.host_frame(r, parts, None, None, sent)
            self.assertTrue(free and f.held[1])
            self.assertEqual(owners, (1, 2, 3, 4))
            headings = cave.exit30.headings(self.path, cave.LEVEL, self.clock)
            self.assertIn((2, f.held[1], 2, int(parts[b"SAMPLES"][3])), headings[880])
            with self.assertRaisesRegex(RuntimeError, "disagreement"):
                cave.exit30.host_frame(dict(r, world_sha256=r["world_sha256"][:3]), parts, owners, None, sent)
            with self.assertRaisesRegex(RuntimeError, "owner"):
                cave.exit30.host_frame(r, parts, (1, 3, 2, 4), None, sent)
            with self.assertRaisesRegex(RuntimeError, "timed"):
                cave.exit30.host_frame(r, parts, owners, None, {})

    def test_no_rearmed_credit_or_portal_from_prior_recordings(self):
        with self.assertRaisesRegex(RuntimeError, "rearmed"):
            cave.marker_receipt.verify(EARNED, rearmed=True)
        lake = ROOT_LOGS/cave.bast.SOURCE
        path = sorted(lake.glob("*.trace"))[0]
        visit, = parse_trace(path.read_bytes())
        with self.assertRaisesRegex(RuntimeError, "#107"):
            cave.native_exit(visit, path, {}, {}, cave.Pilot(76), set(), set(), set())
        with self.assertRaisesRegex(RuntimeError, "Bast_22"):
            cave.committed(lake, self.before, visit["boundary"]["tick"], {})


@unittest.skipUnless(all((p/"frames.jsonl").exists() for p in (EARNED, RESUMED, PASSED)),
                     "R19 journals unavailable")
class Continuation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.before = cave.hub.saved(EARNED)
        cls.start = json.loads((RESUMED/"start.json").read_bytes())
        with (RESUMED/"frames.jsonl").open() as stream:
            cls.rows = {r["tick"]: r for r in map(json.loads, stream)}

    def test_real_primary_replay_is_still_a_failed_lure(self):
        result = cave.analyze(RESUMED, self.start, self.before)
        self.assertEqual((result["pilot_revision"], result["restored"], result["started"]), (1, 780, 1212))
        self.assertEqual((result["stop"], result["approach"]["bait"]), ("blocked_trapdoor", 1438))
        self.assertFalse(result["complete"] or result["marker_complete"] or result["landing"])
        native = result["native"]
        self.assertEqual((native["panel_writes"], native["door_checks"]), ([], []))
        self.assertEqual(native["p2_throw_reads"], list(range(504, 1753, 156)))
        # The pool's wire 1596 is local 816, not the eighth throw.
        self.assertEqual(len(native["landings"]), 8)
        third = native["landings"][2]
        self.assertEqual([third[k] for k in ("throw", "barrel", "flash", "impact", "active", "last")],
                         [816, 11, 12, 915, 916, 946])
        self.assertLess(third["panel_distance"], .58)
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 1212"):
            cave.analyze(RESUMED, dict(self.start, revision=2), self.before)

    def test_restore_requires_exact_primary_and_both_logs(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            shutil.copytree(RESUMED/"initial", folder/"initial")
            (folder/"final").mkdir()
            for loc in (Path("."), Path("final")):
                for src in (RESUMED/loc).glob("checkpoint*"):
                    shutil.copyfile(src, folder/loc/src.name)
            for name in cave.route.hashes(RESUMED):
                shutil.copyfile(RESUMED/name, folder/name)
            self.assertEqual(cave.restored(folder, self.before, None)[1:3], self.before[3][1:3])
            log = (folder/"checkpoint.log").read_bytes()
            preview = log.replace(b"RESTORE", b"PREVIEW").replace(b"WIPE", b"WORLD")
            state = (folder/"checkpoint-state.log").read_bytes()
            for name, bad in (("initial/restore-result.txt", b"PREVIOUS\n"),
                              ("initial/restore.txt", self.before[3][1].replace(b"780", b"777")),
                              ("checkpoint.log", preview), ("checkpoint.log", preview+log),
                              ("checkpoint.log", log+log), ("final/checkpoint.log", log.replace(b"WIPE", b"PREVIOUS")),
                              ("final/checkpoint.log", log+b"CAPTURE CP2 Bast_20 1234 PLACEMENT\n"),
                              ("checkpoint-state.log", state.replace(b"747c8c52", b"747c8c53")),
                              ("final/checkpoint-state.log", state+state)):
                with self.subTest(name=name, bad=bad):
                    path = folder/name
                    original = path.read_bytes()
                    path.write_bytes(bad)
                    with self.assertRaises(RuntimeError):
                        cave.restored(folder, self.before, None)
                    path.write_bytes(original)

    def test_resumed_range_anchor_and_third_snapshot_budget(self):
        pilot = cave.Pilot(110)
        # Extend only the neutral hold. Compare the archived CP2 walk up to
        # the third aim; stop using it before the old stationary damage.
        for t in range(781, 1597):
            r = self.rows[t if t < 1212 else max(1211, t-62)]
            f = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
            cmd = pilot.step(cave.LEVEL, f, not r["gate"] and not r["scene"], r["pose"])
            self.assertEqual(list(cmd), r["sent"], t)
            if t == 1440:
                self.assertGreater(math.dist(f.xyz[1], cave.bast.PANEL), 8)
        self.assertLess(math.dist(f.xyz[1], cave.bast.PANEL), .9)
        self.assertEqual((pilot.approach.in_range, pilot.started, pilot.approach.bait), (1168, 1274, 1500))
        for t in range(1597, 1606):
            cmd = pilot.step(cave.LEVEL, f._replace(tick=t), True, r["pose"])
        self.assertEqual((pilot.approach.retreat, cmd), (1605, (0, 2, 0, 0)))
        self.assertFalse(pilot.landing or pilot.stop)

    def test_r19_onward_controls_native_dodge_and_lip_handoff(self):
        cave.original(PASSED)
        record = cave.hub.saved(PASSED)[3]
        self.assertEqual(record[0], 777)
        self.assertEqual(cave.state_lines(record[2], captured=True),
                         (PASSED/"checkpoint-state.log").read_text().splitlines())
        with (PASSED/"frames.jsonl").open() as stream:
            rows = {r["tick"]: r for r in map(json.loads, stream)}
        path, = PASSED.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        clock = cave.hub.clocks([path], 1, len(rows), 0, cave.hub.ONWARD._replace(level=cave.LEVEL))
        start = json.loads((PASSED/"start.json").read_bytes())
        result, frames, axes, grounded, visible = cave.bast.replay(PASSED, path, start, rows, clock)
        native, events = cave.bast.scripts(path, visit, clock)
        native["landings"] = cave.landings(path, visit, clock, native)
        # Exercise only the common onward segment from the actual entry
        # release. This recording has no CP2 restore or #75 capture.
        p = cave.Pilot(110)
        p.started = p.approach.started = result["reached"]["marker"]+1
        p.previous = p.approach.previous = frames[p.started-1].xyz[1]
        p.approach.in_range = result["in_range"]
        p.visible = visible
        for t in range(p.started, max(rows)+1):
            self.assertEqual(list(p.step(cave.LEVEL, frames[t], True, rows[t]["pose"])), rows[t]["sent"], t)
        self.assertEqual((p.approach.retreat, p.approach.clear, p.approach.reentry, p.landing),
                         (1198, 1255, 1354, 1530))
        self.assertIsNone(p.stop)
        self.assertEqual(p.step(cave.LEVEL, frames[1530]._replace(tick=1531), True, rows[1530]["pose"]),
                         (0, cave.UP, 0, 0))
        proof = dict(native=native)
        cave.approach_proof(p, frames, axes, grounded, clock, events, proof)
        self.assertEqual(proof["trapdoor"]["explosion"]["throw"], 1180)
        self.assertEqual((proof["driven"]["retreat"], proof["driven"]["return"]), (50, 42))
        with self.assertRaisesRegex(RuntimeError, "unique aimed barrel"):
            cave.approach_proof(p, frames, axes, grounded, clock, events, dict(native=dict(native, p2_throw_reads=[])))
        with self.assertRaisesRegex(RuntimeError, "supported cave landing"):
            cave.approach_proof(p, frames, axes, grounded-{1500}, clock, events, proof)


@unittest.skipUnless(all((p/"frames.jsonl").exists() for p in (ISLAND, PASSED)), "R20 journal unavailable")
class Island(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with (ISLAND/"frames.jsonl").open() as stream:
            cls.rows = {r["tick"]: r for r in map(json.loads, stream)}
        cls.frames = {t: Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]) for t, r in cls.rows.items()}

    def test_revision_two_replays_the_miss_on_supported_floor(self):
        start = json.loads((ISLAND/"start.json").read_bytes())
        proof = cave.analyze(ISLAND, start, cave.hub.saved(PASSED))
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]), (2, "missed_island", 2113))
        self.assertFalse(proof["complete"] or proof["marker_complete"])
        self.assertEqual((proof["trapdoor"]["opened"], proof["landing"]), (917, 1936))
        self.assertEqual(proof["jumps"]["island"], dict(request=1957, applied=1959, released=1978))
        path, = ISLAND.glob("*.trace")
        clock = cave.hub.clocks([path], 778, 2113, 0, cave.hub.ONWARD._replace(level=cave.LEVEL))
        with patch.object(cave.exit30, "SOURCE", cave.LEVEL):
            _, support = cave.exit30.guest_ground(path, clock, self.frames, 779, 2113)
        dry = cave.wall.native_support(path, 2, clock[2113])
        grounded = {t for t in support if clock[t] in dry}
        self.assertTrue({1957, 1958} <= grounded)
        self.assertFalse(grounded.intersection(range(1959, 2030)))
        self.assertTrue(set(range(2030, 2113)) <= grounded)
        orbit = [self.frames[t] for t in range(2030, 2114)]
        self.assertTrue(all(f.held[1] & 15 for f in orbit))
        self.assertTrue(all(.35 < math.dist(f.xyz[1][:2], cave.CAVE[1][1:3]) < .66 for f in orbit))

    def test_same_approach_earlier_release_and_measured_coast_budget(self):
        p = cave.Pilot(110)
        for t in range(778, 1992):
            r = self.rows[t]
            free = not r["gate"] and not r["scene"] and min(r["hp"]) > 0
            cmd = p.step(r["level"], self.frames[t], free, r["pose"])
            if t < 1991:
                self.assertEqual(list(cmd), r["sent"], t)
        self.assertEqual((cmd, r["sent"][1], p.coasting), (IDLE, cave.UP, "island"))
        self.assertEqual((p.started, p.landing, p.reached), (1271, 1936, {"lip": 1957}))
        self.assertIsNone(p.stop)

        # Scale the observed neutral fall by the island approach velocity.
        # This is a braking budget, not a synthetic marker or support proof.
        def xy(t):
            return self.frames[t].xyz[1][:2]

        def coast(t, end):
            self.assertTrue(all(self.frames[k].held == IDLE for k in range(t, end+1)))
            return math.dist(xy(t), xy(end))/math.dist(xy(t-1), xy(t))

        air = coast(1828, 1867)
        self.assertAlmostEqual(air, 6.55, delta=.01)
        for tick in (1499, 1662):
            self.assertAlmostEqual(coast(tick, tick+4), 1.18, delta=.01)
        for echo in (1, 2, 3):
            t = 1991+echo
            projected = tuple(a+air*(a-b) for a, b in zip(xy(t), xy(t-1)))
            self.assertLess(math.dist(projected, cave.CAVE[1][1:3]), .16)
            self.assertGreater(math.dist(projected, cave.MARKERS[75][:2]), 1.5)
        self.assertLess(math.dist(xy(2000), cave.CAVE[1][1:3]), .05)
        self.assertGreater(math.dist(xy(2003), cave.CAVE[1][1:3]), .3)


@unittest.skipUnless(all((p/"frames.jsonl").exists() for p in (PASSED, SAVE75, SAVE99, NOTCH)),
                     "R20 continuation journals unavailable")
class Notch(unittest.TestCase):
    def test_earned_revision_three_handoffs_only(self):
        for parent, folder, marker, tick, release in ((PASSED, SAVE75, 75, 2142, 2212),
                                                      (SAVE75, SAVE99, 99, 3423, 3495)):
            start = json.loads((folder/"start.json").read_bytes())
            proof = cave.analyze(folder, start, cave.hub.saved(parent))
            self.assertEqual((proof["pilot_revision"], proof["marker_release"]), (3, release))
            self.assertEqual(proof["checkpoint"]["trigger"], dict(actor=marker, seat=2, after_restore=True))
            # Isolate the revision gate with the real leg replay above.
            with patch.object(cave, "audit", return_value=proof):
                manifest, before = cave.source_proof(folder)
                self.assertEqual((manifest["revision"], manifest["origin"], manifest["base"], before[3][0]),
                                 (cave.REVISION, marker, tick, tick))
                with self.assertRaisesRegex(RuntimeError, "revision handoff"):
                    cave.source_proof(folder, revision=2)
                for revision in cave.REVISIONS[2:]:
                    with patch.object(cave, "host_hash", return_value="changed"), \
                            self.assertRaisesRegex(RuntimeError, "revision handoff"):
                        cave.source_proof(folder, revision=revision)
            with patch.object(cave, "audit", return_value=dict(proof, pilot_revision=4)), \
                    self.assertRaisesRegex(RuntimeError, "revision handoff"):
                cave.source_proof(folder)
            with patch.object(cave, "audit", return_value=dict(proof, complete=False)), \
                    self.assertRaisesRegex(RuntimeError, "Incomplete cave"):
                cave.source_proof(folder)

    def test_failed_grab_continuation_is_not_a_revision_four_journal(self):
        start = json.loads((NOTCH/"start.json").read_bytes())
        before = cave.hub.saved(SAVE99)
        proof = cave.analyze(NOTCH, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]),
                         (3, "lost_wall_notch", 3599))
        self.assertEqual(proof["reached"], dict(base=3521, grab=3565))
        self.assertFalse(proof["complete"] or proof["marker_complete"] or proof["death"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 3599"):
            cave.analyze(NOTCH, dict(start, revision=4), before)

    def test_r20_climb_loop_zero_and_first_changed_command(self):
        p = cave.Pilot(99)
        with (NOTCH/"frames.jsonl").open() as stream:
            rows = {r["tick"]: r for r in map(json.loads, stream)}
        for t, r in rows.items():
            f = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
            cmd = p.step(r["level"], f, not r["gate"] and not r["scene"] and min(r["hp"]) > 0, r["pose"])
            if t < 3599:
                self.assertEqual(list(cmd), r["sent"], t)
        self.assertEqual((t, cmd, tuple(r["sent"])), (3599, (0, cave.UP, 0, 0), IDLE))
        self.assertEqual(p.jumps["grab"], dict(request=3521, applied=3522, released=3540))
        self.assertEqual([rows[k]["pose"][1] >> 16 for k in (3563, 3564, 3565, 3598, 3599)], [39, 0, 31, 31, 0])
        self.assertEqual(p.reached, dict(base=3521, grab=3565))
        self.assertIsNone(p.stop)
        # The host ran one more owned tick before shutdown. Diagnostic
        # only: never append it to the shared rows or use it for credit.
        world, = NOTCH.glob("session-*.world.log")
        with world.open("rb") as stream:
            tail = list(cave.hub.host_frames(stream, min(rows), t+1))[-1]
        self.assertEqual(tuple(map(int, tail[b"OWNERS"])), (1, 2, 3, 4))
        self.assertEqual(int(tail[b"KEYS"][9]) >> 16, 31)
        self.assertEqual(int(tail[b"KEYS"][1]), cave.UP)
        z = rows[t]["xyz"][1][2]
        for delta in (z-rows[t-1]["xyz"][1][2], float(tail[b"STATE"][-1])-z):
            self.assertAlmostEqual(delta, .09878, delta=.00001)


@unittest.skipUnless(all((p/"frames.jsonl").exists() for p in (SAVE99, LOFT)), "R20 loft unavailable")
class Loft(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with (LOFT/"frames.jsonl").open() as stream:
            cls.rows = {r["tick"]: r for r in map(json.loads, stream)}

    def test_revision_four_discontinuity_and_first_changed_command(self):
        start = json.loads((LOFT/"start.json").read_bytes())
        before = cave.hub.saved(SAVE99)
        proof = cave.analyze(LOFT, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]),
                         (4, "discontinuity", 4331))
        self.assertEqual(proof["jumps"]["loft"], dict(request=4322, applied=4325))
        self.assertFalse(proof["complete"] or proof["marker_complete"] or proof["death"])
        self.assertEqual((proof["owners"], proof["lease"]), ((1, 2, 3, 4), 2))
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 4267"):
            cave.analyze(LOFT, dict(start, revision=5), before)
        p = cave.Pilot(99)
        for t in range(min(self.rows), 4268):
            r = self.rows[t]
            f = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
            cmd = p.step(r["level"], f, not r["gate"] and not r["scene"] and min(r["hp"]) > 0, r["pose"])
        self.assertEqual((p.reached["shaft"], cmd, r["sent"][1]), (3812, (0, cave.UP, 0, 0), cave.UP | cave.LEFT))
        self.assertEqual(p.target[0], "crown")
        self.assertLess(abs(f.xyz[1][0]-p.target[1]), .1)

    def test_native_step_still_rejected_mid_flight(self):
        path, = LOFT.glob("*.trace")
        with path.with_suffix(".movement.log").open() as stream:
            move, = (line.split() for line in stream if line.startswith("MOVE1 908 2 "))
        a, b = self.rows[4330], self.rows[4331]
        self.assertEqual(tuple(map(int, (move[3], move[5], move[7], move[9], move[10]))),
                         (2, 22, 22, 0, a["pose"][1]))
        self.assertEqual(list(map(float, move[11:])), a["xyz"][1])
        self.assertFalse(cave.wall.native_support(path, 2, 908).intersection(range(902, 909)))
        self.assertEqual(a["xyz"][1][2], b["xyz"][1][2])
        self.assertAlmostEqual(math.dist(a["xyz"][1], b["xyz"][1]), 1.543505, places=5)
        p = cave.Pilot(99)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "loft")
        p.started, p.previous = 3476, a["xyz"][1]
        p.reached["crown"] = 4322
        p.jumps["loft"] = dict(request=4322, applied=4325)
        f = Frame(4331, b["xyz"], tuple(b["held"]), b["yaw"])
        self.assertEqual(p.step(b["level"], f, True, b["pose"]), IDLE)
        self.assertEqual(p.stop, "discontinuity")


@unittest.skipUnless(all((p/"frames.jsonl").exists() for p in (SAVE99, SAVE76, YARD)), "R21 unavailable")
class Yard(unittest.TestCase):
    def test_only_pinned_revision_five_primary(self):
        start = json.loads((SAVE76/"start.json").read_bytes())
        proof = cave.analyze(SAVE76, start, cave.hub.saved(SAVE99))
        self.assertEqual((proof["pilot_revision"], proof["marker_release"]), (5, 4977))
        with patch.object(cave, "audit", return_value=proof):
            manifest, before = cave.source_proof(SAVE76)
            self.assertEqual((manifest["revision"], manifest["origin"], manifest["seat"], before[3][0]),
                             (cave.REVISION, 76, 1, 4910))
            self.assertEqual(cave.source_proof(SAVE76, revision=5)[0]["revision"], 5)
            with self.assertRaisesRegex(RuntimeError, "R21 revision"):
                cave.source_proof(SAVE76, revision=4)
            with patch.object(cave, "host_hash", return_value="changed"), \
                    self.assertRaisesRegex(RuntimeError, "R21 revision"):
                cave.source_proof(SAVE76)

    def test_native_lock_before_first_direction_is_not_progress(self):
        start = json.loads((YARD/"start.json").read_bytes())
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(YARD, start, before)
        self.assertEqual((proof["stop"], proof["last_tick"], proof["lease"]), ("blocked_yard", 5323, 1))
        self.assertFalse(proof["complete"] or proof["reached"] or proof["movement"] or proof["death"])
        yard = proof["courtyard"]
        self.assertEqual(yard["edges"], [(4912, (1, 2)), (4918, (2, 3))])
        self.assertEqual((yard["last_active"], yard["direction_ticks"], yard["supported_axes"]), (4917, 359, 358))
        self.assertFalse(yard["key1178"] or yard["presses"] or yard["depart"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 4962"):
            cave.analyze(YARD, dict(start, revision=6), before)


@unittest.skipUnless((MISS79/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(), "R22 unavailable")
class CourtyardMiss(unittest.TestCase):
    def test_revision_seven_replay_and_first_changed_command(self):
        start = json.loads((MISS79/"start.json").read_bytes())
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(MISS79, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]),
                         (7, "missed_telescope", 8868))
        self.assertEqual(proof["reached"]["guard81"], 8767)
        self.assertEqual(proof["jumps"]["telescope"], dict(request=8767, applied=8769, released=8787))
        self.assertFalse(proof["complete"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 8762"):
            cave.analyze(MISS79, dict(start, revision=8), before)

    def test_real_knockback_and_incomplete_extension(self):
        with (MISS79/"frames.jsonl").open() as stream:
            rows = {r["tick"]: r for r in map(json.loads, stream)}
        path, = MISS79.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        panels = [(t+4910, k[5:]) for _, t, k in visit["rows"] if k[1:5] == (79, 31, 45, 0)]
        self.assertEqual(panels[-4:], [(8322, (2, 4)), (8434, (4, 3)), (8502, (3, 5)), (8838, (5, 2))])
        p = cave.Pilot(76)
        with next(MISS79.glob("session-*.world.log")).open("rb") as stream:
            for (t, r), parts in zip(rows.items(), cave.hub.host_frames(stream, min(rows), max(rows))):
                p.observe(r, parts[b"WORLD"])
                if t <= 8762:
                    f = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
                    cmd = p.step(r["level"], f, not r["scene"] and not r["gate"] and min(r["hp"]) > 0, r["pose"])
                    if t == 8762:
                        self.assertEqual((tuple(r["sent"]), cmd), ((cave.FIRE, 0, 0, 0), IDLE))
        self.assertEqual((p.guard_down, p.retired81, p.ready79), (8753, 8827, 8827))
        self.assertEqual(p.firing, {"guard": 8371, "guard81": 8642})
        self.assertGreater(math.dist(rows[8664]["xyz"][0][:2], p.previous[:2]), 6)
        self.assertTrue(all(rows[t]["xyz"][0][1] > -47 for t in range(8767, 8838)))
        # Probe the new decision at the displaced position, not the old flight.
        self.assertEqual(p.step(cave.LEVEL, f._replace(tick=p.active79), True, IDLE),
                         (cave.UP | cave.RIGHT, 0, 0, 0))
        self.assertFalse(p.jumps)
        support = cave.wall.native_support(path, 1, 3958)
        self.assertTrue(all(t-4910 in support and rows[t]["pose"][0] >> 16 in (12, 159)
                            for t in range(8180, 8189)))
        # Even granting every axis, R22's weapon jump has no qualifying
        # driven flight. A held edge with real elevation is insufficient.
        old = cave.Pilot(76, revision=7)
        old.jumps["telescope"] = dict(request=8767, applied=8769, released=8787)
        frames = {t: Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]) for t, r in rows.items() if t >= 8767}
        with self.assertRaisesRegex(RuntimeError, "Missing driven flight"):
            cave.wall.jump_proof(old, "telescope", frames, rows, set(frames), {t+4910 for t in support}, 8837)


@unittest.skipUnless((BLOCK81/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(), "R14 unavailable")
class BlockedGuard(unittest.TestCase):
    def test_revision_fourteen_replay_and_first_divergence(self):
        start = json.loads((BLOCK81/"start.json").read_bytes())
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(BLOCK81, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"], proof["shared_ticks"]),
                         (14, "blocked_guard81", 9143, 4233))
        self.assertEqual((proof["firing"]["guard81"], proof["last_clip"]), (8632, 135))
        self.assertFalse(proof["complete"] or proof["contact"] or proof["jumps"] or proof["death"])
        self.assertNotIn("guard81", proof["reached"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 8991"):
            cave.analyze(BLOCK81, dict(start, revision=15), before)

    def test_simultaneous_defeat_recoil_and_dry_idle(self):
        path, = BLOCK81.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        edges = [(t+4910, k[1:]) for _, t, k in visit["rows"] if not k[4]]
        for edge in ((8917, (81, 18, 25, 0, 10, 8)), (8917, (1, 0, 0, 0, 15, 19)),
                     (8955, (1, 0, 0, 0, 19, 2)), (8999, (79, 31, 45, 0, 5, 2)),
                     (9067, (79, 31, 45, 0, 2, 4))):
            self.assertIn(edge, edges)
        with (BLOCK81/"frames.jsonl").open() as stream:
            rows = {r["tick"]:r for r in map(json.loads, stream)}
        dry = cave.wall.native_support(path, 1, 4233)
        self.assertTrue(all(t-4910 in dry and rows[t]["pose"][0] >> 16 == 135
                            and tuple(rows[t]["held"]) == tuple(rows[t]["sent"]) == IDLE
                            and math.dist(rows[t]["xyz"][0], rows[8955]["xyz"][0]) < .001
                            for t in range(8955, 9144)))
        self.assertNotIn(135, cave.GROUND)
        p = cave.Pilot(76)
        with next(BLOCK81.glob("session-*.world.log")).open("rb") as stream:
            for (t, r), parts in zip(rows.items(), cave.hub.host_frames(stream, min(rows), max(rows))):
                p.observe(r, parts[b"WORLD"])
                f = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
                cmd = p.step(r["level"], f, not r["scene"] and not r["gate"] and min(r["hp"]) > 0, r["pose"])
                if t == 8991:
                    self.assertEqual(cmd, (cave.UP, 0, 0, 0))
                    break
                self.assertEqual(cmd, tuple(r["sent"]), t)
        self.assertEqual((p.guard_live, p.guard_down, p.retired81, p.ready79), (8916, 8917, 8991, 8991))
        self.assertEqual((p.walk81["rest"], p.walk81["request"], p.target[0]), (8955, 8991, "guard81"))
        self.assertFalse(p.jumps)


class Telescope(unittest.TestCase):
    panel = b"79,telescop,STN_pontlevis,46,0,0,143.857,-51.7029,22.3534"
    guard = b"81,pirate_sbire,OLD_SBIRE_shoot,46,1,3,140.009,-53.6196,3.10083"
    down = guard.replace(b",46,1,", b",46,0,")
    retired = down.replace(b",46,", b",43,")

    def setUp(self):
        self.p = cave.Pilot(76)
        self.p.started = self.p.depart = 1
        self.at("guard81", (140.6, -50.7, 3))

    def at(self, name, pos):
        self.p.leg = next(i for i, v in enumerate(self.p.course) if v[0] == name)
        self.p.previous = pos

    def tick(self, t, pos=None, mask=0, clip=0, actor=retired, panel=panel):
        f = Frame(t, (pos or self.p.previous,)*4, (mask, 0, 0, 0), (16385,)*4)
        self.p.observe(dict(tick=t, level=cave.LEVEL), [b"0"]*4+[a for a in (actor, panel) if a])
        cmd = self.p.step(cave.LEVEL, f, True, (clip << 16,)*4)
        self.assertEqual(cmd[1:], (0, 0, 0))
        return cmd[0]

    def test_no_timer_zero_hp_or_stale_root_launch(self):
        self.assertEqual(self.tick(2, actor=self.guard), cave.UP | cave.FIRE)
        self.assertFalse(self.tick(127, actor=self.guard) & cave.JUMP)
        self.assertEqual(self.tick(128, actor=self.down), 0)
        self.assertEqual(self.tick(206, actor=None), 0)
        self.assertEqual(self.tick(207, panel=None), 0)
        self.assertFalse(self.p.reached or self.p.jumps)
        self.assertEqual(self.tick(208), cave.RIGHT)
        with self.assertRaisesRegex(RuntimeError, "#79 identity"):
            self.tick(209, panel=self.panel.replace(b"143.857", b"145.857"))
        with self.assertRaisesRegex(RuntimeError, "#81 identity"):
            self.tick(209, actor=self.guard.replace(b"shoot", b"other"))

    def recoil(self):
        self.tick(2, actor=self.guard)
        self.tick(151, actor=self.down, clip=128)
        for i in range(1, 39):
            self.assertEqual(self.tick(151+i, (140.6+.015*i, -50.7+.16*i, 3), clip=128, actor=self.down), 0)
        for t in range(190, 197):
            self.assertEqual(self.tick(t, clip=135), 0)
        self.assertFalse(self.p.walk81)

    def test_idle_135_alone_cannot_start_walk(self):
        self.tick(2, actor=self.guard)
        self.p.previous = (141.07, -44.36, 3)
        self.tick(151, clip=135, actor=self.down)
        for t in range(152, 165):
            self.assertEqual(self.tick(t, clip=135), 0)
        self.assertFalse(self.p.walk81 or self.p.jumps or self.p.reached)

    def test_stale_retirement_or_missing_panel_cannot_start_walk(self):
        self.recoil()
        self.assertEqual(self.tick(197, clip=135, actor=None), 0)
        self.assertEqual(self.tick(198, clip=135, panel=None), 0)
        self.assertEqual(self.tick(199, clip=135), cave.UP)
        self.assertEqual(self.tick(200, clip=135, panel=None), 0)
        self.assertEqual(self.p.stop, "lost_guard81_recovery")
        self.assertFalse(self.p.jumps or self.p.reached)

    def test_no_echo_cannot_earn_line(self):
        self.recoil()
        for t in range(197, 209):
            self.assertEqual(self.tick(t, clip=135), cave.UP)
        self.assertEqual(self.tick(209, clip=135), 0)
        self.assertEqual(self.p.stop, "unapplied_guard81_recovery")
        self.assertFalse(self.p.reached or self.p.jumps)

    def test_stuck_recovery_cannot_earn_line(self):
        self.recoil()
        self.assertEqual(self.tick(197, clip=135), cave.UP)
        for t in range(198, 223):
            self.assertEqual(self.tick(t, mask=cave.UP, clip=135), cave.UP)
        self.assertEqual(self.tick(223, mask=cave.UP, clip=135), 0)
        self.assertEqual(self.p.stop, "blocked_guard81_recovery")
        self.assertFalse(self.p.reached or self.p.jumps)

    def test_recovery_walk_echo_brake_and_native_proof(self):
        self.recoil()
        frames = {t: Frame(t, (self.p.previous,)*4, IDLE, (64342,)*4) for t in range(190, 199)}
        self.assertEqual(self.tick(197, clip=135), cave.UP)
        self.assertEqual(self.tick(198, clip=135), cave.UP)
        start = self.p.previous
        for t in range(199, 215):
            # Bounded walk fixture, then drain the last two UP samples.
            i = t-199
            clip = 135 if i < 3 else 12 if i < 6 else 159 if i < 10 else 2 if i < 14 else 0
            pos = (start[0], start[1]-.08*max(0, min(i, 13)-2), 3)
            mask = cave.UP if i < 12 else 0
            frames[t] = Frame(t, (pos,)*4, (mask, 0, 0, 0), (64342,)*4)
            cmd = self.tick(t, pos, mask, clip)
            if "guard81" in self.p.reached:
                break
            self.assertEqual(cmd, cave.UP if i < 10 else 0)
        self.assertEqual((self.p.target[0], cmd), ("line79", cave.UP | cave.RIGHT))
        self.assertFalse(self.p.jumps)
        p = self.p
        self.assertEqual((p.walk81["echo"], p.walk81["brake"], p.walk81["release"]), (199, 209, 211))
        clock = {t:t-100 for t in frames}
        native = [(t-100, (1, 0, 0, 0, a, b)) for t,a,b in ((190,19,2), (201,2,37), (213,37,2))]

        def verify(edges=native, dry=set(frames), axes=set(range(202, 211))):
            return cave.recovery_proof(p, frames, axes, dry, edges, clock)

        self.assertEqual(verify()["request"], 197)
        for bad in (dict(edges=native[1:]), dict(edges=native[:1]+native[2:]), dict(edges=native[:-1]),
                    dict(dry=set(frames)-{197}), dict(dry=set(frames)-{209}), dict(axes={209}),
                    dict(axes=set(range(202, 209)))):
            with self.assertRaises(RuntimeError):
                verify(**bad)
        self.assertNotIn("line79", p.reached)
        self.assertEqual(p.ready79, 190)

    def line(self):
        self.tick(2, actor=self.guard)
        self.tick(100, actor=self.down)
        self.tick(174)
        self.p.previous = cave.TELESCOPE[0][1:]
        for t in range(175, 350):
            self.assertEqual(self.tick(t), 0)

    def test_interrupted_wait_and_lost_runup(self):
        self.line()
        self.assertEqual(self.tick(350, panel=None), 0)
        self.assertEqual(self.tick(351), 0)
        self.assertNotIn("line79", self.p.reached)
        self.assertEqual(self.tick(527), cave.LEFT)
        self.assertEqual(self.tick(528, panel=None), 0)
        self.assertEqual(self.p.stop, "lost_runup79")
        self.assertFalse(self.p.jumps)

    def test_running_echo_and_wall_transition_are_distinct(self):
        self.line()
        self.assertEqual(self.tick(350), cave.LEFT)
        for t in range(351, 376):
            clip = 12 if t < 355 else 159 if t < 360 else 2
            cmd = self.tick(t, (135.25+.15*(t-350), -52.25, 3.02), cave.LEFT, clip)
            self.assertEqual(cmd, cave.LEFT | (cave.JUMP if t == 375 else 0))
        for t in range(376, 405):
            mask = cave.LEFT | (cave.JUMP if 377 <= t < 396 else 0)
            pos = (min(142.85, 139+.133*(t-375)), -52.25, 3.02+.16*max(t-377, 0))
            self.tick(t, pos, mask, 80 if t < 403 else 43)
        self.assertEqual(self.p.jumps["telescope"], dict(request=375, applied=377, released=396))
        self.assertNotIn("telescope", self.p.reached)
        self.assertEqual(self.tick(405, mask=cave.UP, clip=31), cave.UP)
        self.assertEqual(self.p.target[0], "extend")
        self.assertEqual(self.tick(406, mask=cave.UP, clip=8), 0)
        self.assertEqual(self.p.stop, "lost_wall_extend")

    def test_completed_lowering_must_survive_until_wall_departure(self):
        # Isolated proof fixture, local AI times distinct from the wire.
        p = self.p
        p.guard_live, p.guard_down, p.retired81, p.ready79 = 199, 200, 274, 274
        p.reached.update(line79=450, launch79=480, telescope=520, extend=640)
        p.jumps.update(telescope=dict(request=480), sill=dict(request=640))
        frames = {t: Frame(t, (target[1:],)*4, (mask, 0, 0, 0), (16385,)*4)
                  for target, t, mask in zip(cave.TELESCOPE, p.reached.values(), (0, cave.LEFT, cave.UP, cave.UP))}
        clock = {t: t-100 for t in range(101, 641)}
        relay = (0, 12, (cave.MAP, 80, 32, 46, 0, 1, 2))
        defeat = (0, 100, (cave.MAP, 81, 18, 25, 0, 3, 8))
        lower = (0, 185, (cave.MAP, 79, 31, 45, 0, 5, 2))
        done = (0, 253, (cave.MAP, 79, 31, 45, 0, 2, 4))
        retract = (0, 400, (cave.MAP, 79, 31, 45, 0, 4, 3))

        def proof(*edges):
            return cave.telescope_proof(p, frames, {480}, {450, 480}, dict(rows=edges), clock)

        self.assertEqual(proof(relay, defeat, lower, done)["extended_local"], 253)
        for missing in ((relay, lower, done), (defeat, lower, done), (relay, defeat, lower),
                        (relay, defeat, lower, done, retract), (relay, defeat, lower, (0, 381, done[2]))):
            with self.assertRaisesRegex(RuntimeError, "#81|#79"):
                proof(*missing)

    def test_off_axis_run_cannot_launch(self):
        self.line()
        self.tick(350)
        self.p.previous = (138.9, -51.3, 3)
        for t in range(351, 356):
            self.assertFalse(self.tick(t, (138.9+.15*(t-350), -51.3, 3), cave.LEFT, 2) & cave.JUMP)
        self.assertEqual(self.p.stop, "missed_runup79")
        self.assertFalse(self.p.jumps)

    def test_wall_return_requires_straight_climb_and_fresh_echo(self):
        self.at("extend", (142.9, -52.45, 18.1))
        self.p.high, self.p.last_gain = 18.1, 100
        self.assertFalse(self.tick(100, mask=cave.LEFT, clip=31) & cave.JUMP)
        self.assertEqual(self.tick(101, mask=cave.UP, clip=31), cave.RIGHT | cave.UP | cave.JUMP)
        for t in range(102, 114):
            self.tick(t, clip=31)
        self.assertEqual(self.p.stop, "unapplied_sill")

    def test_sill_brakes_before_south_crossing(self):
        self.p = cave.Pilot(76, revision=8)
        self.p.started = self.p.depart = 1
        self.at("sill", (137.34, -53.65, 18.4))
        self.p.jumps["sill"] = dict(request=10, applied=12, released=31)
        self.assertEqual(self.tick(80, (137.2, -53.65, 18.3), cave.RIGHT, 8), 0)
        self.assertEqual(self.tick(81, (136.8, -53.65, 17.9), clip=8), 0)
        self.assertEqual(self.tick(82, (136.48, -53.65, 17.73), clip=215), 0)
        for t in range(83, 86):
            self.assertEqual(self.tick(t), 0)
        self.assertEqual(self.tick(86), cave.UP)
        self.assertEqual(self.p.target[0], "threshold")
        self.p.previous = (136.3, -56.3, 17.73)
        self.tick(104, clip=8)
        self.assertNotIn("threshold", self.p.reached)

    def test_spring_requires_low_reversal_and_fires_west(self):
        self.p = cave.Pilot(76, revision=11)
        self.p.started = self.p.depart = 1
        self.at("spring", (136.4, -56.45, 17.73))
        self.assertEqual(self.tick(10), cave.UP)
        self.p.previous = (132, -61.2, 8.5)
        self.assertEqual(self.tick(40, (132, -61.2, 8.2), mask=cave.UP, clip=8), cave.RIGHT)
        self.assertEqual(self.tick(41, (132, -61.2, 7.9), mask=cave.RIGHT, clip=8), cave.RIGHT | cave.FIRE)
        self.p.previous = (131, -61.2, .4)
        self.assertEqual(self.tick(65, (131, -61.2, .06), clip=8), 0)
        self.assertEqual(self.tick(66, (131, -61.2, .22), clip=6), cave.JUMP)
        self.assertEqual(self.p.bounces, [66])
        self.assertEqual(self.tick(80, (131, -61.2, .5), clip=6), 0)
        self.assertFalse(self.p.reached)


@unittest.skipUnless((SILL/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(), "R22 pair 2 unavailable")
class SillMiss(unittest.TestCase):
    def test_revision_eight_and_first_changed_command(self):
        start = json.loads((SILL/"start.json").read_bytes())
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(SILL, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]), (8, "missed_sill", 9589))
        self.assertEqual((proof["reached"]["telescope"], proof["reached"]["extend"]), (9327, 9433))
        self.assertEqual(proof["jumps"]["sill"], dict(request=9433, applied=9435, released=9453))
        self.assertFalse(proof["complete"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 9472"):
            cave.analyze(SILL, dict(start, revision=9), before)

    def test_actual_grip_and_drop(self):
        path, = SILL.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        edges = [(t+4910, k[4:]) for _, t, k in visit["rows"] if k[1:4] == (1, 0, 0) and 4536 <= t <= 4563]
        self.assertEqual(edges, [(9446, (0, 4, 32)), (9446, (1, 5, 6)),
                                 (9473, (0, 32, 3)), (9473, (1, 6, 3))])
        with (SILL/"frames.jsonl").open() as stream:
            rows = {r["tick"]:r for r in map(json.loads, stream) if r["tick"] >= 9432}
        p = cave.Pilot(76)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "sill")
        p.started = p.depart = p.reached["extend"] = 9433
        p.previous = rows[9432]["xyz"][0]
        for t in range(9433, 9473):
            r = rows[t]
            cmd = p.step(cave.LEVEL, Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]), True, r["pose"])
            if t < 9472:
                self.assertEqual(cmd, tuple(r["sent"]))
        self.assertEqual((p.jumps["sill"]["grip"], cmd, r["sent"][0]), (9456, (cave.RIGHT, 0, 0, 0), 24))
        self.assertGreater(rows[9473]["xyz"][0][0]-137.972, 3)
        self.assertLess(rows[9508]["xyz"][0][2], 17.73)
        self.assertGreater(rows[9508]["xyz"][0][0], 137.972)
        self.assertLess(rows[9589]["xyz"][0][2], 3.1)


@unittest.skipUnless((HANG/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(), "R22 R9 unavailable")
class BlockedSill(unittest.TestCase):
    def test_revision_nine_and_first_changed_command(self):
        start = json.loads((HANG/"start.json").read_bytes())
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(HANG, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]), (9, "blocked_sill", 9804))
        self.assertEqual(proof["jumps"]["sill"], dict(request=9443, applied=9444, released=9462, grip=9465))
        self.assertFalse(proof["complete"] or proof["contact"] or proof["death"])
        self.assertNotIn("sill", proof["reached"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 9585"):
            cave.analyze(HANG, dict(start, revision=10), before)

    def test_archived_block_is_in_range_but_not_a_release(self):
        path, = HANG.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        with (HANG/"frames.jsonl").open() as stream:
            rows = {r["tick"]:r for r in map(json.loads, stream) if r["tick"] >= 9442}
        self.assertEqual([(t+4910, k[4:]) for _, t, k in visit["rows"]
                          if k[1:4] == (1, 0, 0) and 4545 <= t <= max(rows)-4910],
                         [(9455, (0, 4, 32)), (9455, (1, 5, 6)), (9587, (0, 32, 31))])
        p = cave.Pilot(76)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "sill")
        p.started = p.depart = p.reached["extend"] = 9443
        p.previous = rows[9442]["xyz"][0]
        for t in range(9443, 9586):
            r = rows[t]
            cmd = p.step(cave.LEVEL, Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]), True, r["pose"])
            self.assertEqual(cmd, tuple(r["sent"]) if t < 9585 else IDLE)
        self.assertEqual(r["sent"][0], DOWN | cave.RIGHT)
        self.assertTrue(cave.over_sill(r["xyz"][0]))
        self.assertTrue(all(rows[t]["held"][0] == 10 and rows[t]["xyz"][0] == r["xyz"][0]
                            for t in range(9587, 9805)))
        # A control probe at the archived pose. Only an echoed neutral
        # pad with the stationary clip can authorize the separate JUMP.
        idle = rows[9587]
        f = Frame(9587, idle["xyz"], tuple(idle["held"]), idle["yaw"])
        self.assertEqual(p.step(cave.LEVEL, f, True, idle["pose"]), IDLE)
        self.assertNotIn("drop", p.jumps["sill"])
        self.assertEqual(p.step(cave.LEVEL, f._replace(tick=9588, held=IDLE), True, idle["pose"]),
                         (cave.JUMP, 0, 0, 0))
        self.assertNotIn("sill", p.reached)


@unittest.skipUnless((TOUCH/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(), "R22 R10 unavailable")
class SillLanding(unittest.TestCase):
    def test_revision_ten_replay_and_first_changed_command(self):
        start = json.loads((TOUCH/"start.json").read_bytes())
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(TOUCH, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]), (10, "missed_sill", 9682))
        self.assertEqual(proof["jumps"]["sill"], dict(request=9418, applied=9419, released=9438, grip=9440,
                                                     drop=9577, detach=9581, off=9583))
        self.assertNotIn("sill", proof["reached"])
        self.assertFalse(proof["complete"] or proof["contact"] or proof["death"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 9604"):
            cave.analyze(TOUCH, dict(start, revision=11), before)

    def test_dry_landing_precedes_the_first_correction_echo(self):
        with (TOUCH/"frames.jsonl").open() as stream:
            rows = {r["tick"]:r for r in map(json.loads, stream) if r["tick"] >= 9417}
        frames = {t:Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]) for t, r in rows.items()}
        clock = {t:t-4910 for t in rows}
        path, = TOUCH.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        dry = cave.wall.native_support(path, 1, clock[max(rows)])
        support = {t for t in frames if clock[t] in dry}
        self.assertEqual({t for t in support if t >= 9581}, set(range(9604, 9683)))
        self.assertEqual(rows[9603]["pose"][0] >> 16, 8)
        self.assertEqual(frames[9603].xyz[0], frames[9604].xyz[0])
        self.assertAlmostEqual(frames[9580].xyz[0][0]-frames[9604].xyz[0][0], .54538, places=4)
        self.assertEqual(frames[9580].xyz[0][1], frames[9604].xyz[0][1])
        self.assertGreater(min(math.dist(frames[t].xyz[0][:2], cave.FORT[7][1:3])
                               for t in range(9604, 9683)), .38)
        self.assertEqual((rows[9604]["sent"][0], frames[9610].held, frames[9611].held[0]),
                         (cave.LEFT, IDLE, cave.LEFT))
        # Probe decisions on observed poses only up to the fourth dry
        # sample. This does not turn the R10 recording into an R11 replay.
        p = cave.Pilot(76)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "sill")
        p.started = p.depart = p.reached["extend"] = 9418
        p.previous = frames[9417].xyz[0]
        for t in range(9418, 9608):
            cmd = p.step(cave.LEVEL, frames[t], True, rows[t]["pose"])
            if t < 9604:
                self.assertEqual(cmd, tuple(rows[t]["sent"]), t)
            elif t < 9607:
                self.assertEqual(cmd, IDLE)
                self.assertNotIn("sill", p.reached)
        self.assertEqual((p.reached["sill"], cmd), (9607, (cave.UP | cave.LEFT, 0, 0, 0)))
        self.assertNotIn("threshold", p.reached)

        def verify(native=visit, grounded=support, end=9607):
            cave.touchdown_proof(frames, rows, grounded, native, clock, 9583, end)

        verify()
        missing = [row for row in visit["rows"] if not (row[1] == 4694 and row[2][1:] == (1, 0, 0, 0, 41, 2))]
        for change in (dict(native=dict(rows=missing)), dict(grounded=support-{9606}), dict(end=9606)):
            with self.assertRaises(RuntimeError):
                verify(**change)
        frames[9592] = frames[9592]._replace(held=(cave.LEFT, 0, 0, 0))
        with self.assertRaisesRegex(RuntimeError, "neutral ceiling"):
            verify()


class Ceiling(unittest.TestCase):
    """Control fixtures only. No synthetic journal is an earned traversal."""
    def setUp(self):
        self.begin(cave.REVISION)

    def begin(self, revision):
        p = self.p = cave.Pilot(76, revision=revision)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "sill")
        p.started = p.depart = p.reached["extend"] = 100
        p.previous = (142.06, -52.72, 20.03)
        p.jumps["sill"] = dict(request=100, applied=102, released=120)
        self.frames, self.rows = {}, {}

    def tick(self, t, pos, clip, mask=0):
        f = self.frames[t] = Frame(t, (pos,)*4, (mask, 0, 0, 0), (49153,)*4)
        r = self.rows[t] = dict(pose=(clip << 16,)*4)
        cmd = self.p.step(cave.LEVEL, f, True, r["pose"])
        self.assertEqual(cmd[1:], (0, 0, 0))
        return cmd[0]

    def traverse(self):
        for t in range(120, 123):
            self.tick(t, self.p.previous, 15, cave.UP | cave.RIGHT)
        for t in range(123, 241):
            x = 142.02-.048*(t-123)
            pos = (x, max(-53.55, -52.75-.03*(t-123)), 20.04+.12*(142.02-x))
            cmd = self.tick(t, pos, 0 if t == 191 else 10, cave.RIGHT)
            self.assertFalse(cmd & cave.JUMP)
            if x > 137.1:
                self.assertTrue(cmd & cave.RIGHT)
        self.assertEqual(cmd, 0)
        self.assertEqual(self.tick(241, pos, 14, cave.RIGHT), 0)
        self.assertEqual(self.tick(242, pos, 14), cave.JUMP)
        return pos

    def test_controlled_drop_landing_and_threshold(self):
        self.begin(10)  # R10's original vertical-drop fixture and proof.
        pos = self.traverse()
        self.assertEqual(self.tick(243, pos, 14), cave.JUMP)
        for t in range(244, 268):
            z = max(17.732, pos[2]-.0056*(t-243)**2)
            self.assertEqual(self.tick(t, (*pos[:2], z), 6, cave.JUMP if t <= 245 else 0), 0)
        for t in range(268, 272):
            cmd = self.tick(t, (*pos[:2], 17.732), 215)
            self.assertEqual(cmd, cave.UP if t == 271 else 0)
        self.assertEqual(self.p.reached["sill"], 271)
        for t in range(272, 290):
            self.tick(t, (136.35, -53.55-.15*(t-271), 17.732), 2, cave.UP)
        self.assertEqual(self.p.target[0], "spring")
        self.assertFalse(self.p.bounces)
        clock = {t:t-100 for t in range(100, 290)}
        dry = {268, 269, 270, 271, self.p.reached["threshold"]}
        edges = [(0, t, (cave.MAP, 1, 0, 0, kind, a, b)) for t, kind, a, b in
                 [(13, 0, 4, 32), (13, 1, 5, 6), (141, 0, 32, 31), (144, 0, 31, 3), (144, 1, 6, 3)]]

        def proof(native=edges, axes=set(self.frames), support=dry):
            return cave.ceiling_proof(self.p, self.frames, self.rows, axes, support, dict(rows=native), clock)

        self.assertEqual(proof()["drop"], 244)
        for change in (dict(native=edges[:-1]), dict(native=edges[:2]+edges[3:]),
                       dict(axes=set()), dict(support=dry-{269}),
                       dict(support=dry-{self.p.reached["threshold"]})):
            with self.assertRaisesRegex(RuntimeError, "ceiling"):
                proof(**change)
        for t, point in ((242, (137, -53.7, 20.7)), (270, (136.35, -53.7, 3.02))):
            original = self.frames[t]
            self.frames[t] = original._replace(xyz=(point,)*4)
            with self.assertRaisesRegex(RuntimeError, "ceiling"):
                proof()
            self.frames[t] = original
        self.frames[200] = self.frames[200]._replace(held=(cave.JUMP, 0, 0, 0))
        with self.assertRaisesRegex(RuntimeError, "fresh ceiling"):
            proof()

    def test_drifting_drop_then_supported_south_turn(self):
        x, y, z = self.traverse()
        for t in range(243, 267):
            dt = t-242
            point = (x-.54*min(dt/23, 1), y, max(17.732, z-.0056*dt**2))
            self.assertEqual(self.tick(t, point, 17 if dt < 10 else 8, cave.JUMP if t <= 244 else 0), 0)
        for t in range(267, 271):
            cmd = self.tick(t, point, 3)
            self.assertEqual(cmd, cave.UP | cave.LEFT if t == 270 else 0)
        self.assertEqual(self.p.reached["sill"], 270)
        for t in range(271, 296):
            delta = t-270
            pos = (min(136.35, point[0]+delta*.04), y-.14*delta, 17.732)
            mask = cmd
            cmd = self.tick(t, pos, 159 if delta < 4 else 2, mask)
            self.assertTrue(cmd & cave.UP)
            if "threshold" in self.p.reached:
                break
        self.assertEqual(self.p.target[0], "spring")
        clock = {k:k-100 for k in range(100, t+1)}
        dry = set(range(267, t+1))
        edges = [(0, local, (cave.MAP, 1, 0, 0, kind, a, b)) for local, kind, a, b in
                 [(13, 0, 4, 32), (13, 1, 5, 6), (141, 0, 32, 31), (143, 0, 31, 3), (143, 1, 6, 3),
                  (167, 0, 3, 41), (167, 1, 3, 1), (167, 0, 41, 2), (167, 1, 1, 4)]]

        def proof(axes=set(self.frames), support=dry):
            return cave.ceiling_proof(self.p, self.frames, self.rows, axes, support, dict(rows=edges), clock)

        self.assertEqual(proof()["drop"], 243)
        for change in (dict(axes=set(range(120, 275))), dict(support=dry-{t}), dict(support=dry-{268})):
            with self.assertRaises(RuntimeError):
                proof(**change)
        for bad in ((point[0], y, 3.02), (135.4, y, 17.732)):
            for k in range(266, 271):
                self.frames[k] = self.frames[k]._replace(xyz=(bad,)*4)
            with self.assertRaisesRegex(RuntimeError, "neutral ceiling"):
                proof()

    def test_no_drop_echo(self):
        pos = self.traverse()
        for t in range(243, 255):
            self.tick(t, pos, 11)
        self.assertEqual(self.p.stop, "unapplied_drop")
        self.assertNotIn("sill", self.p.reached)

    def test_early_block_drains_then_restarts_without_dropping(self):
        pos = self.p.previous = (138, -53.71, 20.52)
        self.tick(123, pos, 10, cave.RIGHT)
        self.assertEqual(self.tick(124, pos, 14, cave.RIGHT), 0)
        self.assertEqual(self.tick(125, pos, 14, cave.RIGHT), 0)
        self.assertEqual(self.tick(126, pos, 14), DOWN | cave.RIGHT)
        self.assertEqual(self.tick(127, pos, 14, DOWN | cave.RIGHT), DOWN | cave.RIGHT)
        self.assertEqual(self.tick(128, (137.96, -53.68, 20.53), 10, DOWN | cave.RIGHT), cave.RIGHT)
        self.assertNotIn("drop", self.p.jumps["sill"])

    def test_no_blind_release_or_fall_credit(self):
        pos = self.p.previous
        self.tick(123, pos, 10, cave.RIGHT)
        self.assertEqual(self.tick(124, pos, 0, cave.RIGHT), cave.UP | cave.RIGHT)
        self.assertEqual(self.tick(125, pos, 0, cave.RIGHT), 0)
        self.assertEqual(self.p.stop, "lost_ceiling")
        self.assertNotIn("drop", self.p.jumps["sill"])

    def test_missing_grip_is_not_a_landing(self):
        self.tick(166, self.p.previous, 15)
        self.assertEqual(self.p.stop, "missed_ceiling")
        self.assertNotIn("sill", self.p.reached)

    def test_drop_must_release_and_land_at_the_upper_level(self):
        pos = self.traverse()
        for t in range(243, 256):
            self.tick(t, pos, 6, cave.JUMP)
        self.assertEqual(self.p.stop, "held_drop")
        self.assertNotIn("sill", self.p.reached)

    def test_below_sill_cannot_advance(self):
        pos = self.traverse()
        self.tick(243, pos, 6, cave.JUMP)
        for t in range(244, 257):
            self.tick(t, (*pos[:2], pos[2]-.26*(t-243)), 8)
        self.assertEqual(self.p.stop, "missed_sill")
        self.assertNotIn("sill", self.p.reached)

    def test_turn_correction_inside_arched_opening(self):
        self.p.leg += 1
        self.p.reached["sill"] = 280
        self.p.previous = (136.25, -53.7, 17.73)
        self.assertEqual(self.tick(281, (136.13, -53.8, 17.73), 2, cave.UP), cave.UP | cave.LEFT)
        self.assertEqual(self.tick(282, (136.13, -53.95, 17.73), 2, cave.UP), cave.UP)
        self.assertNotIn("threshold", self.p.reached)


@unittest.skipUnless((SPRING/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(), "R22 R11 unavailable")
class BlockedSpring(unittest.TestCase):
    def test_revision_eleven_replay_and_first_changed_command(self):
        start = json.loads((SPRING/"start.json").read_bytes())
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(SPRING, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]), (11, "blocked_spring", 10528))
        self.assertEqual((proof["reached"]["sill"], proof["reached"]["threshold"]), (9598, 9627))
        self.assertEqual(len(proof["bounces"]), 11)
        self.assertFalse(proof["complete"] or proof["contact"] or proof["death"])
        self.assertNotIn("spring", proof["reached"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 9795"):
            cave.analyze(SPRING, dict(start, revision=12), before)

    def test_native_launch_versus_damage_and_jump_echo(self):
        with (SPRING/"frames.jsonl").open() as stream:
            rows = {r["tick"]:r for r in map(json.loads, stream) if r["tick"] >= 9626}
        path, = SPRING.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        writes, changes, launches = cave.gate_events(path, True)
        self.assertIn(9693-4910, writes[116])
        self.assertIn(9701-4910, changes)
        native = [t+4910 for t in launches if t >= 4717]
        self.assertEqual(native, [9827, 9892, 10056, 10101, 10277, 10314, 10490])
        p = cave.Pilot(76)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "spring")
        p.started = p.depart = p.reached["threshold"] = 9627
        p.previous = rows[9626]["xyz"][0]
        # Isolated feedback on the archived poses, not an earned R12 run.
        for t in range(9627, 10529):
            r = rows[t]
            cmd = p.step(cave.LEVEL, Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]), True, r["pose"])
            if t < 9795:
                self.assertEqual(cmd, tuple(r["sent"]), t)
            if t == 9795:
                self.assertEqual((r["sent"][0], cmd[0]), (24, cave.RIGHT))
            self.assertFalse(cmd[0] & cave.JUMP)
        self.assertEqual(p.bounces, native)
        self.assertNotIn("spring", p.reached)
        for t in (9795, 10019, 10239, 10459):
            self.assertEqual(rows[t]["pose"][0] >> 16, 127)
            self.assertNotIn(t, native)
        for t in native:
            edges = [key[4:] for _, local, key in visit["rows"] if local == t-4910 and key[1:4] == (1, 0, 0)]
            self.assertEqual(edges[-4:], [(0, 10, 25), (1, 14, 16), (0, 25, 4), (1, 16, 5)])
            echo = next(k for k in range(t, t+6) if rows[k]["held"][0] & cave.JUMP)
            self.assertTrue(any(local == echo-4910 and key[1:] == (1, 0, 0, 0, 27, 5)
                                for _, local, key in visit["rows"]))
            self.assertEqual(rows[echo]["pose"][0] >> 16, 21)
            self.assertAlmostEqual(rows[echo]["xyz"][0][2]-rows[echo-1]["xyz"][0][2], 4/60, places=5)


class Trampoline(unittest.TestCase):
    """Isolated control and rule checks, not a physics simulation."""
    def setUp(self):
        p = self.p = cave.Pilot(76)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "spring")
        p.started = p.depart = p.reached["threshold"] = 100
        p.previous = (131.1, -61.2, 8.5)
        self.frames, self.rows = {}, {}

    def tick(self, t, x, z, clip, mask=0, y=-61.2):
        f = self.frames[t] = Frame(t, ((x, y, z),)*4, (mask, 0, 0, 0), (49153,)*4)
        self.rows[t] = dict(pose=(clip << 16,)*4)
        cmd = self.p.step(cave.LEVEL, f, True, self.rows[t]["pose"])
        self.assertEqual(cmd[1:], (0, 0, 0))
        return cmd[0]

    def test_short_arcs_and_low_recovery_do_not_start_hover(self):
        self.p.previous = (131.1, -61.2, .056)
        self.tick(101, 131.1, .156, 127)
        self.assertFalse(self.p.bounces)
        self.tick(102, 131.1, .056, 127)
        self.assertEqual(self.tick(103, 131.1, .423, 4), 0)
        for n in range(2, 67):
            self.assertEqual(self.tick(102+n, 131.1, .056+n*(22/60-(n-1)/360), 4), 0)
        self.assertEqual(self.p.bounces, [103])
        self.assertIsNone(self.p.glide58)

    def test_native_launch_needs_both_conditions_on_same_tick(self):
        events = ("eCond_CmtIdentifierContainsMask 1", "eCond_CollideWithGround 1",
                  "eProc_ChangeComport -1", "eProc_ChangeComportReflex -1")
        for bad in (events[1:], (events[0], "eCond_CollideWithGround 0", *events[2:]),
                    (*events[:2], *events[2:][::-1])):
            lines = "".join(f"Bast_20 {t} 58 1 {s}\n" for t, ops in ((12, events), (13, bad)) for s in ops)
            with patch.object(Path, "open", return_value=io.StringIO(lines)):
                self.assertEqual(cave.gate_events(Path("probe.trace"), True)[2], [12])
            with patch.object(Path, "open", return_value=io.StringIO(lines)):
                old = cave.gate_events(Path("probe.trace"), False)[2]
                self.assertEqual(old, [12, 13] if bad[-1] == events[-1] else [12])

    def test_high_crossing_and_native_proof(self):
        self.assertEqual(self.tick(100, 131.1, 8.2, 8, cave.RIGHT), cave.RIGHT | cave.FIRE)
        for t in range(101, 122):
            self.tick(t, 131.1, .056+.39*(121-t), 8, cave.RIGHT | cave.FIRE if t == 101 else 0)
        cmd = 0
        for n in range(1, 54):
            z = .056+n*(28/60-(n-1)/360)
            x = 131.1-.09*max(0, n-33)
            cmd = self.tick(121+n, x, z, 4, cmd)
            if z < 17.03:
                self.assertFalse(cmd & cave.JUMP)
            if z >= 15:
                self.assertTrue(cmd & cave.RIGHT)
        self.assertEqual(cmd, cave.RIGHT | cave.JUMP)
        self.assertEqual(self.p.bounces, [122])
        # Feed a hover arc: first echo at +4/60, then a short rise,
        # drift through the opening and settle on the sloped floor.
        vz = 4/60
        for t in range(175, 245):
            x = max(125.5, x-.10)
            floor = 16.8672+.186*(x-127.9737)
            z = max(floor, z+vz)
            vz -= (25 if vz > 0 else 4)/3600
            cmd = self.tick(t, x, z, 21 if z > floor else 3, cmd)
            self.assertFalse(cmd & cave.JUMP)
            if "spring" in self.p.reached:
                break
        self.assertEqual(self.p.target[0], "hall")
        self.assertEqual(self.p.glide58, dict(request=174, echo=175))
        end = self.p.reached["spring"]
        clock = {t:t-99 for t in self.frames}
        dry = {end-1, end}
        edges = [(0, 23, (cave.MAP, 1, 0, 0, *e)) for e in
                 [(0, 10, 25), (1, 14, 16), (0, 25, 4), (1, 16, 5)]]
        signals = {58:[23], 116:5, 32:13}

        def verify(ops=signals, support=dry, headings=set(self.frames), native=edges):
            return cave.spring_proof(self.p, self.frames, self.rows, headings, support, dict(rows=native), clock, ops)

        proof = verify()
        self.assertEqual(proof["launch"], 122)
        for change in (dict(ops={**signals, 58:[22]}), dict(ops={**signals, 58:[23, 24]}),
                       dict(native=edges[:-1]), dict(support={end}), dict(headings=set(self.frames)-{101}),
                       dict(headings={101}), dict(ops={**signals, 32:clock[end]})):
            with self.assertRaises(RuntimeError):
                verify(**change)
        cross = proof["crossing"]
        for change in (dict(headings=set(self.frames)-{cross}),
                       dict(native=edges+[(0, 38, (cave.MAP, 1, 0, 0, 0, 27, 38))])):
            with self.assertRaisesRegex(RuntimeError, "spring crossing"):
                verify(**change)
        for k, bad in ((cross, dict(xyz=((127.9, -61.2, 15),)*4)), (130, dict(held=(cave.JUMP, 0, 0, 0))),
                       (end, dict(xyz=((125, -61.2, .056),)*4))):
            orig = self.frames[k]
            self.frames[k] = orig._replace(**bad)
            with self.assertRaises(RuntimeError):
                verify()
            self.frames[k] = orig


@unittest.skipUnless((WELL/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(), "R24 R12 unavailable")
class MissedWell(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.start = json.loads((WELL/"start.json").read_bytes())
        with (WELL/"frames.jsonl").open() as stream:
            cls.rows = {r["tick"]:r for r in map(json.loads, stream)}

    def test_strict_writer_and_stopped_replay(self):
        with self.assertRaisesRegex(RuntimeError, "Unrequested player input"):
            cave.exit30.writes(WELL, self.rows)
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(WELL, self.start, before)
        self.assertEqual(proof["shutdown"], dict(last=11215, stamp=11217, owner=1, mask=DOWN,
                                                applied=2392, unapplied=2393, neutral=2394))
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"], proof["shared_ticks"]),
                         (12, "missed_well_run", 11215, 6305))
        self.assertEqual((proof["reached"]["spring"], proof["reached"]["aim43"]), (10232, 11194))
        self.assertFalse(proof["complete"] or proof["marker_complete"] or proof["contact"] or proof["death"])
        self.assertNotIn("well", proof["jumps"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 11209"):
            cave.analyze(WELL, dict(self.start, revision=13), before)
        self.assertIs(cave.exit30.writes, cave.lake.exit30.writes)
        with self.assertRaisesRegex(RuntimeError, "Unrequested player input"):
            cave.exit30.writes(WELL, self.rows)

    def test_actual_spring_and_supported_post_fire_stride(self):
        rows = self.rows
        p = cave.Pilot(76, revision=12)
        with patch.multiple(cave.exit30, SOURCE=cave.LEVEL, TARGET=cave.TARGET, writes=cave.stopped_writes), \
                patch.multiple(cave.lake, SOURCE=cave.LEVEL, TARGET=cave.TARGET, visible=cave.visible):
            paths, visit, boundary, clock = cave.exit30.visits(WELL, min(rows), max(rows))
            frames, _, axes, _ = cave.lake.replay(WELL, rows, self.start, p, paths, clock, boundary, None, {})
        dry = cave.wall.native_support(paths[0], 1, clock[max(rows)])
        ground = {t for t in frames if clock[t] in dry}
        writes, changes, kicks = cave.gate_events(paths[0], True)
        signals = {58:kicks, 116:min(writes[116]), 32:min(t for t in changes if t >= min(writes[116]))}
        proof = cave.spring_proof(p, frames, rows, axes, ground, visit, clock, signals)
        self.assertEqual((proof["launch"], proof["crossing"]), (10095, 10169))
        self.assertGreater(proof["west"], 5)
        self.assertIn(clock[11123], writes[43])
        self.assertIn((clock[11136], (21, 14, 20, 0, 4, 3)), [(t, key[1:]) for _, t, key in visit["rows"]])
        self.assertTrue(set(range(11209, 11216)) <= ground & axes)
        armed = cave.Pilot(76, revision=13)
        armed.leg = len(armed.course)-3
        armed.started = armed.depart = armed.reached["aim43"] = 11194
        armed.previous = frames[11193].xyz[0]
        for t in range(11194, 11210):
            cmd = armed.step(cave.LEVEL, frames[t], True, rows[t]["pose"])
            self.assertEqual(cmd, tuple(rows[t]["sent"]) if t < 11209 else (DOWN | cave.JUMP, 0, 0, 0))
        self.assertEqual(armed.jumps["well"], {"request":11209})
        self.assertNotIn("well", armed.reached)

    def test_only_the_unapplied_repeat_can_be_separated(self):
        raw = (WELL/"inputs.jsonl").read_text()
        for old, new in (("2393 2 11217", "2393 18 11217"), ("2393 2 11217", "2392 2 11217"),
                         ("2393 0 11217", "2393 2 11217"), ("2394 0 11217", "2394 2 11217"),
                         ("2393 2 11217 16385", "2393 2 11217 0"), ("11217", "11218"),
                         ("2391 2 11211", "2391 18 11211"), ("2392 2 11214", "2392 0 11214")):
            self.assertIn(old, raw)
            with self.subTest(old=old, new=new), patch.object(Path, "open", return_value=io.StringIO(
                    raw.replace(old, new))), self.assertRaises(RuntimeError):
                cave.stopped_writes(WELL, self.rows)
        with patch.object(Path, "open", return_value=io.StringIO("\n".join(raw.splitlines()[:-4]))), \
                self.assertRaises(RuntimeError):
            cave.stopped_writes(WELL, self.rows)


class Shutdown(unittest.TestCase):
    def test_no_late_application_or_missing_release(self):
        held = (DOWN, 0, 0, 0)
        prior = {b"KEYS":held, b"OWNERS":(1, 2, 3, 4), b"SAMPLES":(1, 7, 2, 7, 3, 7, 4, 7),
                 b"LIFE":(0,)*5, b"EGATE":(0,), b"SCENE":(0,)}
        closed = {b"KEYS":IDLE, b"OWNERS":IDLE, b"SAMPLES":IDLE*2}
        self.assertEqual(cave.shutdown_samples([prior, prior, closed], 1, 7, held), 1)
        for tail in ([prior, prior], [prior, closed], [prior, prior, prior, closed],
                     [prior, prior, closed, prior, closed],
                     [prior, {**prior, b"OWNERS":(2, 1, 3, 4)}, closed],
                     [prior, {**prior, b"EGATE":(1,)}, closed],
                     [prior, {**prior, b"SAMPLES":(1, 8, 2, 7, 3, 7, 4, 7)}, closed],
                     [prior, prior, {**closed, b"SAMPLES":(1, 8)+(0,)*6}, closed]):
            with self.assertRaises(RuntimeError):
                cave.shutdown_samples(tail, 1, 7, held)


@unittest.skipUnless(all((f/"frames.jsonl").exists() for f in (SNAP, SHORT, SAVE76)), "R24 R13 unavailable")
class TwoStops(unittest.TestCase):
    def test_revision_thirteen_and_first_divergence(self):
        before = cave.hub.saved(SAVE76)
        for f, stop, last, first in ((SNAP, "discontinuity", 10196, 10173),
                                     (SHORT, "missed_well_run", 11227, 10153)):
            with self.subTest(folder=f.name):
                start = json.loads((f/"start.json").read_bytes())
                proof = cave.analyze(f, start, before)
                self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"]), (13, stop, last))
                self.assertFalse(proof["complete"] or proof["contact"] or proof["death"] or proof["exit_tick"])
                self.assertNotIn("well", proof["jumps"])
                with self.assertRaisesRegex(RuntimeError, f"Changed pilot command at {first}"):
                    cave.analyze(f, dict(start, revision=14), before)

    def test_grab_is_not_travel(self):
        path, = SNAP.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        self.assertEqual([k[4:] for _, t, k in visit["rows"] if t == 5286 and k[1:4] == (1, 0, 0)],
                         [(0, 27, 38), (1, 5, 14)])
        with (SNAP/"frames.jsonl").open() as stream:
            rows = {r["tick"]:r for r in map(json.loads, stream) if r["tick"] >= 10137}
        p = cave.Pilot(76)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "spring")
        p.started = p.depart = p.reached["threshold"] = 10137
        p.previous = rows[10137]["xyz"][0]
        # Feed archived poses only; the delayed command cannot change this recording.
        commands = {}
        for t in range(10138, 10197):
            r = rows[t]
            commands[t] = p.step(cave.LEVEL, Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]), True, r["pose"])
        self.assertEqual(p.bounces, [10138])
        self.assertTrue(all(commands[t] == IDLE for t in range(10173, 10188)))
        self.assertEqual(commands[10188], (cave.RIGHT, 0, 0, 0))
        a, b = [rows[t]["xyz"][0] for t in (10195, 10196)]
        self.assertEqual(a[2], b[2])
        self.assertGreater(math.dist(a, b), 1)
        self.assertEqual((commands[10196], p.stop), (IDLE, "discontinuity"))

    def test_late_stride_and_unfinished_guard(self):
        path, = SHORT.glob("*.trace")
        visit, = parse_trace(path.read_bytes())
        writes, changes, kicks = cave.gate_events(path, True)
        self.assertNotIn(43, writes)
        self.assertFalse(any(k[1:] == (21, 14, 20, 0, 4, 3) for _, t, k in visit["rows"]))
        self.assertIn(6322, [t for _, t, k in visit["rows"] if k[1:] == (27, 18, 25, 0, 3, 8)])
        with (SHORT/"frames.jsonl").open() as stream:
            rows = {r["tick"]:r for r in map(json.loads, stream) if r["tick"] >= 10808}
        self.assertEqual(max(rows)-4910, 6317)
        p = cave.Pilot(76)
        p.leg = next(i for i, v in enumerate(p.course) if v[0] == "gunner")
        p.started = p.depart = p.reached["foot"] = 10722
        p.reached["gallery"] = 10809
        p.previous = rows[10808]["xyz"][0]
        with next(SHORT.glob("session*.world.log")).open("rb") as stream:
            for line in stream:
                if not line.startswith(b"WORLD "):
                    continue
                cols = line.split()
                t = int(cols[1])
                if 10809 <= t <= 11008:
                    r = rows[t]
                    p.observe(r, cols[2:])
                    cmd = p.step(cave.LEVEL, Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]), True, r["pose"])
                    if t < 11008:
                        self.assertEqual(cmd, tuple(r["sent"]), t)
                    else:
                        self.assertEqual((p.live27, p.down27, p.target[0]), (11008, None, "gunner"))
                        self.assertEqual((r["sent"][0], cmd[0]), (cave.RIGHT, cave.UP | cave.RIGHT | cave.FIRE))
        self.assertEqual(p.firing["gunner"], 10883)
        self.assertTrue(all(rows[t]["xyz"][0][1] > -61.45 for t in range(11212, 11228)))
        self.assertEqual(rows[11227]["pose"][0] >> 16, 193)
        self.assertFalse(any(cave.well_stride(rows[t-1]["xyz"][0], rows[t]["xyz"][0],
                                              rows[t]["pose"][0] >> 16, rows[t]["held"][0])
                             for t in range(11212, 11228)))


@unittest.skipUnless((ARRIVAL/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(),
                     "Earned Bast_22 arrival unavailable")
class Arrival(unittest.TestCase):
    def test_earned_transfer_and_automatic_overlap(self):
        proof = cave.audit(ARRIVAL)
        self.assertTrue(proof["complete"])
        self.assertEqual((proof["exit"]["actor"], proof["exit_tick"], proof["revision"],
                          proof["arrival_checkpoint"], proof["last_tick"]), (107, 11682, 8, 11899, 12270))
        self.assertIsNone(proof["death"])

    def test_unrelated_frame_cannot_bind_primary(self):
        before = cave.hub.saved(SAVE76)
        with (ARRIVAL/"frames.jsonl").open() as stream:
            rows = {r["tick"]: r for r in map(json.loads, stream) if r["tick"] in (11683, 11899)}
        self.assertEqual(cave.committed(ARRIVAL, before, 11682, rows), 8)
        rows[11899]["xyz"] = rows[11683]["xyz"]
        with self.assertRaisesRegex(RuntimeError, "checkpoint overlap"):
            cave.committed(ARRIVAL, before, 11682, rows)


class Gallery(unittest.TestCase):
    live = b"27,pirate_sbire,OLD_SBIRE_shoot,46,1,3,76.1379,-66.2038,5.74301"
    down = live.replace(b",46,1,", b",46,0,")
    retired = down.replace(b",46,", b",43,")

    def setUp(self):
        p = self.p = cave.Pilot(76)
        p.started = p.depart = p.reached["foot"] = 1
        p.reached["gallery"] = 2
        self.at("gunner", (81, -62, 5.61))

    def at(self, name, pos):
        self.p.leg = next(i for i, v in enumerate(self.p.course) if v[0] == name)
        self.p.previous = pos

    def tick(self, t, actor=None, pos=None, mask=0, clip=0, yaw=64215):
        f = Frame(t, (pos or self.p.previous,)*4, (mask, 0, 0, 0), (yaw,)*4)
        self.p.observe(dict(level=cave.LEVEL, tick=t), [b"0"]*4+([actor] if actor else []))
        cmd = self.p.step(cave.LEVEL, f, True, (clip << 16,)*4)
        self.assertEqual(cmd[1:], (0, 0, 0))
        return cmd[0]

    def test_only_live_zero_and_fresh_retirement_can_release(self):
        with self.assertRaisesRegex(RuntimeError, "Changed #27"):
            self.tick(3, self.live.replace(b"76.1379", b"77.1379"))
        self.tick(4, self.down)
        self.tick(130, self.retired)
        self.assertIsNone(self.p.down27)
        self.assertEqual(self.tick(154, self.live), cave.FIRE)
        self.tick(180, self.down)
        self.tick(245, self.retired, mask=cave.FIRE)
        self.tick(246)
        self.assertEqual(self.p.target[0], "gunner")
        self.tick(247, self.retired)
        self.assertEqual(self.p.reached["gunner"], 247)
        self.assertEqual(self.p.target[0], "line43")

    @unittest.skipUnless((BLOCK27/"frames.jsonl").exists() and (SAVE76/"checkpoint.txt").exists(), "R15 unavailable")
    def test_revision_fifteen_replay_and_first_divergence(self):
        start = json.loads((BLOCK27/"start.json").read_bytes())
        before = cave.hub.saved(SAVE76)
        proof = cave.analyze(BLOCK27, start, before)
        self.assertEqual((proof["pilot_revision"], proof["stop"], proof["last_tick"], proof["last_clip"]),
                         (15, "blocked_gunner", 11197, 135))
        self.assertFalse(proof["complete"] or proof["contact"] or proof["death"])
        with self.assertRaisesRegex(RuntimeError, "Changed pilot command at 11031"):
            cave.analyze(BLOCK27, dict(start, revision=16), before)

    def test_gunner_recoil_requires_fresh_retirement_and_west_echo(self):
        self.tick(3, self.live)
        self.tick(4, self.down, clip=128)
        for t in range(5, 13):
            self.assertEqual(self.tick(t, self.down, clip=135), 0)
        self.assertEqual(self.tick(13, self.retired, clip=135), cave.RIGHT)
        self.assertEqual(self.tick(14, self.retired, clip=135), cave.RIGHT)
        self.assertEqual(self.tick(15, self.retired, mask=cave.RIGHT, clip=12), cave.RIGHT)
        for t in range(16, 20):
            pos = (81-.12*(t-15), -62, 5.61)
            self.assertEqual(self.tick(t, self.retired, pos, mask=cave.RIGHT, clip=2),
                             cave.RIGHT if t < 19 else 0)
        self.assertEqual(self.tick(20, self.retired, clip=1), 0)
        self.assertNotIn("gunner", self.p.reached)
        self.tick(21, self.retired, clip=1)
        self.assertEqual(self.p.reached["gunner"], 21)
        self.assertEqual(self.p.target[0], "line43")

    def test_gunner_recovery_rejects_stale_world_or_invented_floor(self):
        self.tick(3, self.live)
        self.tick(4, self.down, clip=128)
        for t in range(5, 12):
            self.assertEqual(self.tick(t, self.retired, clip=135), 0)
        self.assertEqual(self.tick(12, clip=135), 0)
        self.assertEqual(self.tick(13, self.retired, clip=135), cave.RIGHT)
        self.tick(14, clip=135)
        self.assertEqual(self.p.stop, "lost_gunner_recovery")
        self.assertNotIn(135, cave.GROUND)
        self.assertNotIn("gunner", self.p.reached)

    def test_south_turn_and_independent_runup(self):
        self.at("line43", (71.65, -60.95, 5.61))
        self.assertEqual(self.tick(3, mask=cave.RIGHT), 0)
        self.assertEqual(self.tick(4), cave.UP)
        for t in range(5, 20):
            self.assertEqual(self.tick(t, pos=(71.65-.012*(t-4), -60.95-.14*(t-4), 5.61), mask=cave.UP, clip=2),
                             cave.UP if t < 19 else 0)
        self.assertEqual(self.tick(20, pos=(71.46, -63.46, 5.61)), 0)
        self.assertEqual(self.tick(21), cave.FIRE)
        self.assertEqual(self.tick(146, mask=cave.FIRE, clip=168), 0)
        self.assertEqual(self.tick(147), cave.RIGHT | cave.UP)
        self.assertEqual(self.p.target[0], "runup")
        self.p.previous = (69.197, -61.074, 5.61)
        self.assertEqual(self.tick(160, clip=168, mask=cave.FIRE), cave.UP)
        self.assertNotIn("runup", self.p.reached)
        self.p.previous = (69.65, -64.25, 5.61)
        self.assertEqual(self.tick(190, mask=cave.UP), 0)
        self.assertEqual(self.tick(191), DOWN)
        self.assertFalse(self.p.jumps)
        for t in range(192, 204):
            self.assertEqual(self.tick(t, pos=(69.65, -64.25+.15*(t-191), 5.61), mask=DOWN, clip=2), DOWN)
        self.assertEqual(self.tick(204, pos=(69.65, -62.3, 5.61), mask=DOWN, clip=2), DOWN | cave.JUMP)

    def test_no_blind_shot_or_launch(self):
        self.at("aim43", (71.135, -63.45, 5.61))
        self.assertEqual(self.tick(10, yaw=62035), 0)
        self.assertEqual(self.p.stop, "misaligned_aim43")
        self.assertFalse(self.p.firing or self.p.jumps)

    def test_native_gallery_and_supported_alignment_required(self):
        p = self.p
        p.live27, p.down27, p.retired27 = 3, 5, 80
        p.reached.update(gunner=80, line43=160, aim43=325, runup=360)
        p.firing["aim43"] = 200
        p.jumps["well"] = dict(request=380)
        frames = {t: Frame(t, (), (mask, 0, 0, 0), ()) for t in range(80, 361)
                  for mask in [cave.UP if t == 170 else cave.FIRE if t == 202 else 0]}
        clock = {t:t-2 for t in range(3, 381)}
        edges = [(0, 3, (cave.MAP, 27, 18, 25, 0, 3, 8)), (0, 245, (cave.MAP, 21, 14, 20, 0, 4, 3))]

        def verify(native=edges, dry=set(frames), axes={170}, hit=230):
            return cave.gallery_proof(p, frames, axes, dry, dict(rows=native), clock, hit)

        self.assertEqual(verify()["runup"], 360)
        for args in (dict(native=edges[1:]), dict(native=edges[:1]), dict(dry=set(frames)-{360}),
                     dict(dry=set(frames)-{202}), dict(axes=set()), dict(hit=199), dict(hit=250)):
            with self.assertRaises(RuntimeError):
                verify(**args)


class Passage(unittest.TestCase):
    """Local control and rule probes, not a campaign or a checkpoint."""
    def setUp(self):
        self.p = cave.Pilot(76)
        self.p.started = self.p.depart = 1
        self.frames, self.rows = {}, {}

    def tick(self, t, pos, mask, clip):
        f = self.frames[t] = Frame(t, (pos, *((0, 0, 0),)*3), (mask, 0, 0, 0), (16385,)*4)
        self.rows[t] = dict(pose=(clip << 16,)*4)
        return self.p.step(cave.LEVEL, f, True, self.rows[t]["pose"])[0]

    def test_well_does_not_jump_on_recoil_turn_or_stale_echo(self):
        self.p.leg = len(self.p.course)-3
        for clip, mask, dx, dy in ((128, DOWN, 0, .13), (192, DOWN, 0, .13), (0, DOWN, 0, .13),
                                   (193, DOWN | cave.RIGHT, 0, .13), (193, DOWN, .05, .13),
                                   (193, DOWN, .01, .04), (193, DOWN, 0, -.13)):
            self.p.previous = (70-dx, -61.7-dy, 5.61)
            self.assertEqual(self.tick(10, (70, -61.7, 5.61), mask, clip), DOWN)
        self.assertFalse(self.p.jumps)
        self.assertEqual(self.tick(11, (70, -61.04, 5.61), DOWN, 193), DOWN)
        self.assertEqual(self.tick(12, (70, -60.89, 5.61), DOWN, 193), 0)
        self.assertEqual(self.p.stop, "missed_well_run")

    def test_turn_launch_and_return_below_gallery(self):
        self.p = cave.Pilot(76, revision=13)
        self.p.started = self.p.depart = 1
        self.p.leg = len(self.p.course)-4
        pos = self.p.previous = (71.4, -62.5, 5.61)
        self.assertEqual(self.tick(10, pos, cave.RIGHT, 2), cave.UP)
        self.assertEqual(self.tick(11, pos, cave.UP, 2), cave.UP | cave.FIRE)
        self.assertEqual(self.tick(135, pos, 0, 0), DOWN)
        self.assertEqual(self.tick(136, (71.4, -62.39, 5.61), DOWN, 159), DOWN)
        self.assertEqual(self.tick(137, (71.4, -62.25, 5.61), DOWN, 2), DOWN | cave.JUMP)
        for t in range(138, 229):
            elapsed = max(0, t-139)
            y = min(-52, -62.25+.13*(t-137))
            z = max(-3.82, 5.61+.28*elapsed-.0046*elapsed**2)
            mask = (DOWN if y < -52.6 else 0) | (cave.JUMP if 139 <= t < 157 else 0)
            clip = 2 if t < 139 else 215 if z == -3.82 else 6
            x = max(69.65, 71.4-.03*elapsed)
            cmd = self.tick(t, (x, y, z), mask, clip)
            if t >= 156:
                self.assertFalse(cmd & cave.JUMP)
            if "well" in self.p.reached:
                break
        self.assertEqual((self.p.target[0], cmd), ("throat", cave.UP))
        dry = {137, 138, t}
        def verify(axes, support=dry):
            return cave.well_proof(self.p, self.frames, self.rows, axes, support)
        self.assertGreater(verify(set(self.frames)), 5)
        with self.assertRaisesRegex(RuntimeError, "well rim"):
            verify(set(range(137, 165)))
        with self.assertRaisesRegex(RuntimeError, "well rim"):
            verify(set(self.frames), dry-{t})
        with self.assertRaisesRegex(RuntimeError, "supported jump"):
            verify(set(self.frames), dry-{138})
        with self.assertRaisesRegex(RuntimeError, "north well run"):
            verify(set(self.frames)-{137})
        self.rows[137]["pose"] = (193 << 16,)*4
        self.assertGreater(verify(set(self.frames)), 5)
        self.rows[137]["pose"] = (192 << 16,)*4
        with self.assertRaisesRegex(RuntimeError, "north well run"):
            verify(set(self.frames))

    def test_p1_passage_owner_child_and_selector(self):
        p = self.p
        p.leg, p.previous = len(p.course)-2, (69.65, -58.7, -3.82)
        for t in range(101, 151):
            pos = (69.65, -58.85-.15*(min(t, 143)-101), -3.82)
            cmd = self.tick(t, pos, cave.UP if t <= 143 else 0, 2)
            self.assertEqual(cmd, cave.UP if t < 142 else 0)
        self.assertEqual((p.reached["throat"], p.contact, p.arrival), (101, 142, None))
        clock = {t:t-100 for t in self.frames}
        edges = [(0, local, (cave.MAP, 107, 37, 55, 0, old, new))
                 for local, old, new in ((1, 1, 3), (43, 3, 5), (45, 5, 4), (49, 4, 2))]
        edges.insert(3, (0, 48, (cave.MAP, 65540, 0, 16, 0, 3, 9)))
        visit = dict(rows=edges, boundary=dict(tick=150))
        calls = [
            "43 107 1 eFunc_DistanceToPerso -1", "43 107 1 eCond_Lesser 1", "43 107 1 PORTAL_RANGE_SEAT 1",
            "45 107 1 eFunc_GenerateObject -1", "45 107 1 eCond_Alw_IsMine 1",
            *(f"{t} 107 1 {node}" for t in range(46, 50)
              for node in ("eCond_Alw_IsMine 1", "eProc_SetPersoAbsolutePosition -1")),
            "49 107 1 eCond_Equal 1", "50 107 1 eProc_SetUsedExitIdentifier -1",
            "50 107 21 eCond_Equal 1", "50 107 21 eProc_ChangeMap -1"]
        raw = "".join(cave.MAP+" "+line+"\n" for line in calls)
        dry = set(range(101, 143))

        def verify(text=raw, active={142, 143}, support=dry):
            with patch.object(Path, "open", return_value=io.StringIO(text)):
                return cave.native_exit(visit, Path("a.trace"), clock, self.frames, p, active, dry, support)

        self.assertEqual(verify(), dict(actor=107, seat=1, trigger=143, native_call=50, ride_ticks=4))
        for old, new in (("SEAT 1", "SEAT 2"), ("Lesser 1", "Lesser 0"), ("IsMine 1", "IsMine 0"),
                         ("107 21", "107 20"), ("ChangeMap ", "ChangeMapNoAutosave ")):
            with self.subTest(old=old), self.assertRaises(RuntimeError):
                verify(raw.replace(old, new))
        for change in (dict(active=set()), dict(support=dry-{142}), dict(support=dry-set(range(116, 128)))):
            with self.assertRaises(RuntimeError):
                verify(**change)
        original = self.frames[142]
        self.frames[142] = original._replace(xyz=(original.xyz[0],)*4)
        with self.assertRaisesRegex(RuntimeError, "range crossing"):
            verify()
        self.frames[142] = original
        edges.pop(3)
        with self.assertRaisesRegex(RuntimeError, "child"):
            verify()


class Dialogue(unittest.TestCase):
    actor = b"115,murfy,SDZ_MurfyAOJ,46,3,3,99,-23.5,5.3"

    def setUp(self):
        self.p = cave.Pilot(76)
        self.p.started = 1001
        self.p.previous = (95.5, -23.5, 2.5)
        self.frames, self.rows = {}, {}

    def tick(self, t, mask=0, actor=actor, key=False):
        cells = [0]*40
        if key:
            cells[36] = 1 << 25
        f = self.frames[t] = Frame(t, (self.p.previous,)*4, (mask, 0, 0, 0), (13132,)*4)
        row = self.rows[t] = dict(tick=t, level=cave.LEVEL, cells=cells, xyz=f.xyz, yaw=f.yaw)
        self.p.observe(row, [b"0"]*4+([actor] if actor else []))
        return self.p.step(cave.LEVEL, f, True, (70 << 16,)*4)

    def test_no_blind_fire_and_no_timeout_credit(self):
        for t in range(1001, 1020):
            self.assertEqual(self.tick(t, actor=self.actor.replace(b"99,", b"98,")), IDLE)
        for t in range(1020, 1027):
            self.assertEqual(self.tick(t), IDLE)
        self.assertEqual(self.tick(1027, actor=None), IDLE)
        self.assertEqual(self.tick(1028), IDLE)
        self.assertEqual(self.tick(3402, actor=None), IDLE)
        self.assertFalse(self.p.stop)
        self.assertEqual(self.tick(5802, actor=None), IDLE)
        self.assertEqual(self.p.stop, "blocked_murfy")
        self.assertFalse(self.p.presses or self.p.reached)

    def test_unapplied_button_cannot_start(self):
        for t in range(1001, 1022):
            cmd = self.tick(t)
        self.assertEqual((cmd, self.p.stop), (IDLE, "unapplied_murfy"))

    def test_key_alone_cannot_start(self):
        self.assertEqual(self.tick(1001, key=True), IDLE)
        self.assertEqual(self.tick(1002, key=True), IDLE)
        self.assertEqual(self.p.stop, "early_murfy_release")

    def test_flight_diagnostics_exclude_shutdown_and_other_actors(self):
        for t in range(1001, 1005):
            self.tick(t, actor=None)
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"unit.trace"
            path.with_suffix(".trace.ai").write_text(
                "Bast_20 2 115 3 eProc_FixePositionPerso -1\n"
                "Bast_20 3 115 3 eProc_LaunchAGO -1\n"
                "Bast_20 4 50 3 eProc_FixePositionPerso -1\n"
                "Bast_20 5 115 3 eProc_FixePositionPerso -1\n")
            result = cave.courtyard(self.p, path, dict(rows=[]), {t: t-1000 for t in self.frames},
                                    self.frames, self.rows, set(), set())
        self.assertEqual((result["flight_steps"], result["last_step"], result["last_ai"]), (1, 1002, 1003))
        self.assertNotIn("accepted", result)

    def test_only_fresh_accepted_pages_then_native_key_then_left(self):
        # Unit fixture: two-tick echo; first press dismisses text only.
        # No movement, marker or exit credit can be inferred from this.
        fire = (cave.FIRE, 0, 0, 0)
        commands = {}
        for t in range(1001, 1151):
            commands[t] = self.tick(t, commands.get(t-2, IDLE)[0], self.actor if t < 1142 else None, t >= 1149)
        self.assertEqual([t for t, cmd in commands.items() if cmd == fire and commands[t-1] == IDLE],
                         [1009, 1035, 1061, 1087, 1113, 1139])
        self.assertTrue(all(cmd in (IDLE, fire) for cmd in list(commands.values())[:-1]))
        self.assertEqual((commands[1150], self.p.depart), ((cave.LEFT, 0, 0, 0), 1150))
        accepted = [1037, 1063, 1089, 1115, 1141]
        edges = [(1, 1, 2), (2, 2, 3), (3, 3, 4)]
        for t in accepted:
            edges.extend([(t-1005, 4, 11), (t-996, 11, 5) if t == accepted[-1] else (t-1000, 11, 4)])
        edges.append((150, 1, 6))
        visit = dict(rows=[(0, t, (cave.MAP, 115, 39, 58, 0, a, b)) for t, a, b in edges])
        clock = {t: t-1000 for t in self.frames}
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"unit.trace"
            args = (self.p, path, visit, clock, self.frames, self.rows, set(), set(clock))
            log = path.with_suffix(".trace.ai")
            lines = [f"Bast_20 {clock[t]} 115 1 eCond_JustPressedBut 1\n" for t in accepted]
            lines.extend(f"Bast_20 {t} 115 1 eMetaAction_ExecuteAction -1\n" for t in range(141, 146))
            lines.append("Bast_20 149 115 1 eProc_SetBooleanInArray -1\n")
            lines.append("Bast_20 149 115 1 eProc_KillPerso -1\n")
            lines.append("Bast_20 150 115 1 eFunc_GetBooleanInArray -1\n")
            log.write_text("".join(lines))
            self.assertEqual(cave.courtyard(*args)["accepted"], accepted)
            log.write_text("".join(lines[:7]+lines[8:]))
            with self.assertRaisesRegex(RuntimeError, "final Murfy action"):
                cave.courtyard(*args)
            with self.assertRaisesRegex(RuntimeError, "supported travel"):
                cave.travel(self.p, self.frames, set(clock), set(clock), 1001, 1150, "yard")
            log.write_text("".join(lines[1:]))
            with self.assertRaisesRegex(RuntimeError, "Unproven"):
                cave.courtyard(*args)
            log.write_text("".join(lines))
            self.rows[1150]["cells"][36] = 0
            with self.assertRaisesRegex(RuntimeError, "Unproven"):
                cave.courtyard(*args)
            self.rows[1150]["cells"][36] = 1 << 25
            self.frames[1036] = self.frames[1036]._replace(held=fire)
            with self.assertRaisesRegex(RuntimeError, "Unproven"):
                cave.courtyard(*args)
            visit["rows"].pop()
            with self.assertRaisesRegex(RuntimeError, "guide path"):
                cave.courtyard(*args)


@unittest.skipUnless((ROOT/"patched/local.json").exists(), "PC configuration unavailable")
class Retail(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        name = "Bast_20/Bast_20.sna"
        if not (levels()/name).exists():
            raise unittest.SkipTest("No installed Bast_20")
        cls.data = read_level(levels(), name, {name: staged_profiles.PROFILES[cave.MAP][-1]})

    def test_marker_roots_and_exit_selector(self):
        d = self.data
        w, ptr = cage_readers(d)
        for uid, std in ((75, 0x159c1), (99, 0x19669), (76, 0x15d31), (107, 0x1b27d)):
            so = ptr(std+12)
            self.assertEqual(ptr(ptr(so+4)+4), std)
            self.assertEqual(w(std+8)+1, uid)
            self.assertEqual((w(std), w(std+4)), (37, 55) if uid == 107 else (30, 43))
            point = struct.unpack_from("<3f", d, ptr(so+36)+4)
            self.assertLess(math.dist(point, cave.MARKERS.get(uid, cave.PORTAL)), .0001)
        brain = ptr(ptr(ptr(so+4)+12))
        for slot in (4, 8):
            buf = ptr(ptr(brain+12)+slot)
            self.assertEqual(struct.unpack_from("<f", d, buf+4)[0], cave.RADIUS)
            self.assertEqual(d[buf+161:buf+166], bytes((0, 152, 1, 150, 1)))
        table = ptr(ptr(ptr(brain)))
        rule = ptr(ptr(table+12)+20*4)
        self.assertEqual(rule+40, 0x131c57)
        self.assertEqual(w(rule+24), 152)
        self.assertTrue(d.startswith(b"bast_22\0", ptr(rule+48)))
        matches(d, ptr(ptr(table+24)), (0, 2), (1, 6), (3, 3), (0, 12), (11, 2))
        self.assertGreater(math.hypot(-67.8551-cave.PORTAL[1], 5.6096-cave.PORTAL[2]), cave.RADIUS)
        self.assertGreater(math.dist(cave.FORT[-2][1:], cave.PORTAL), cave.RADIUS)
        self.assertLess(math.dist(cave.FORT[-1][1:], cave.PORTAL), cave.RADIUS)

    def test_supported_launches_landings_and_rearm_margin(self):
        d = self.data
        w, ptr = cage_readers(d)

        def surfaces(x, y):
            for verts, element in ((0x80d28, 0x80ee0), (0x83e88, 0x8534c), (0x83e88, 0x848b0),
                                   (0x8a090, 0x8a5f8), (0x8ea64, 0x8f268), (0x48af0, 0x49140),
                                   (0x4f1ec, 0x502ac), (0x541b4, 0x5421c), (0x4f1ec, 0x5112c),
                                   (0x7eb14, 0x7eb7c),
                                   (0x563b0, 0x56c74), (0x7d0a0, 0x7d538),
                                   (0x5b6a0, 0x5c14c), (0x5b6a0, 0x5c33c)):
                for k in range(w(element+4) & 65535):
                    if struct.unpack_from("<f", d, ptr(element+16)+12*k+8)[0] < .8:
                        continue
                    ids = struct.unpack_from("<3H", d, ptr(element+8)+6*k)
                    a, b, c = [struct.unpack_from("<3f", d, verts+12*i) for i in ids]
                    bx, by, bz = [v-u for u, v in zip(a, b)]
                    cx, cy, cz = [v-u for u, v in zip(a, c)]
                    det = bx*cy-by*cx
                    u = ((x-a[0])*cy-(y-a[1])*cx)/det
                    v = ((y-a[1])*bx-(x-a[0])*by)/det
                    if min(u, v, 1-u-v) >= 0:
                        yield a[2]+u*bz+v*cz

        yard = cave.TELESCOPE[:2]+cave.FORT[7:10]+cave.GALLERY+(("mat", 131, -61.2, .06),)
        for x in (137.8, 141.074, 143.5):
            for y in (-50, -46, -44.357, -43):
                self.assertTrue(any(abs(z-3) < .1 for z in surfaces(x, y)))
        for name, x, y, z in cave.CAVE+cave.PADS+cave.TOWER[6:8]+(cave.TOWER[-1],)+yard+cave.FORT[-4:]:
            with self.subTest(name=name):
                self.assertTrue(any(abs(z-floor) < .15 for floor in surfaces(x, y)))
        for dx in (-.25, .25):
            for dy in (-.18, .18):
                self.assertTrue(any(abs(z-17.732) < .01 for z in surfaces(136.35+dx, -53.7+dy)))
        x, y = cave.SILL_FOOT
        for dx in (-.3, .3):
            for dy in (-.3, .3):
                self.assertTrue(any(abs(z-17.732) < .01 for z in surfaces(x+dx, y+dy)))
        for x in (135.55, 136.35, 136.8):
            for y in (-53.71, -54.44, -55.1, -56.45):
                self.assertTrue(any(abs(z-17.732) < .01 for z in surfaces(x, y)))
        self.assertTrue(any(7.5 < z < 8 for z in surfaces(70, -58.1)))
        for x in (67, 69.91, 72.5):
            for y in (-62.3, -61.45):
                self.assertTrue(any(abs(z-5.61) < .01 for z in surfaces(x, y)))
        self.assertFalse(list(surfaces(48.8, 47.4)))
        marker = cave.MARKERS[75]
        island, target = cave.CAVE[1][1:], cave.CAVE[2][1:]
        self.assertGreater(math.dist(island, marker), 1.5)
        self.assertLess(math.dist(target, marker), 1.5)
        self.assertTrue(1 < math.dist(island[:2], target[:2]) < 2)
        self.assertLess(abs(target[2]-island[2]), .15)

        # R20's first supported pose and the braking envelope share the
        # same PC face as the walk-in. Check floor heights, not root Z.
        def island_floor(x, y):
            floor, = (z for z in surfaces(x, y) if -81.2 < z < -80.8)
            return x, y, floor

        self.assertAlmostEqual(island_floor(49.228, 45.327)[2], -81.075, delta=.005)
        end = island_floor(*target[:2])
        self.assertLess(math.dist(end, marker), 1.5)
        for dx in (-.16, .16):
            for dy in (-.16, .16):
                start = island_floor(island[0]+dx, island[1]+dy)
                self.assertGreater(math.dist(start, marker), 1.5)
                # The last support is the first point at least 1 XY
                # behind the current one, not necessarily the start.
                length = math.dist(start[:2], end[:2])
                self.assertGreater(length, 1)
                prior = island_floor(*(a+(b-a)/length for a, b in zip(end[:2], start[:2])))
                self.assertGreater(math.dist(prior, marker), 1.5)
                self.assertLess(abs(prior[2]-end[2]), .15)

    def test_notch_crosses_above_the_missing_west_apron(self):
        d = self.data
        w, ptr = cage_readers(d)
        element = 0x8b954
        self.assertEqual(w(ptr(ptr(element)+12)) >> 16, 0x40)
        faces = [struct.unpack_from("<3H", d, ptr(element+8)+6*i) for i in range(w(element+4) & 65535)]
        self.assertEqual(faces, [(2, 3, 1), (1, 0, 2), (4, 5, 6), (6, 7, 4), (5, 4, 3), (3, 8, 5)])
        points = [struct.unpack_from("<3f", d, 0x8b874+12*i) for i in range(9)]
        self.assertLess(math.dist(points[1], points[4]), .00001)
        self.assertGreater(min(points[i][0] for i in (4, 5, 6, 7)), 56.7)
        self.assertLess(max(points[i][2] for i in (4, 5)), -67.7)
        # At the failed sample P2 is on the low east face; the
        # diagonal and traverse targets are both above its top edge.
        self.assertTrue(points[4][0] < 60.948 < points[5][0])
        self.assertTrue(points[6][2] < -70.404 < points[4][2])
        for _, x, _, z in cave.TOWER[2:4]:
            self.assertTrue(points[0][0] < x < points[8][0])
            self.assertTrue(-66.5 < z-.55 < points[8][2])

    def test_loft_hand_reach_and_native_ledge_alignment(self):
        d = self.data
        w, ptr = cage_readers(d)
        self.assertEqual(w(ptr(ptr(0x8f268)+12)) >> 16, 4)  # hang
        self.assertEqual(struct.unpack_from("<3H", d, ptr(0x8f268+8)+18), (13, 16, 8))
        edge, other = (struct.unpack_from("<3f", d, 0x8ea64+12*i) for i in (16, 13))
        self.assertEqual(edge[0], other[0])
        self.assertEqual(w(ptr(ptr(0x8d564)+12)) >> 16, 64)  # climb
        self.assertEqual(struct.unpack_from("<3f", d, 0x8d2ec+12*3), edge)
        if not (levels()/"Fix.sna").exists():
            self.skipTest("Fix unavailable")
        data = read_level(levels(), "Fix.sna")
        hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
        w, ptr = hero.word, hero.ptr
        link = ptr(ptr(ptr(0x18c+20)+8))
        hands = []
        for i in range(10):
            geo = ptr(link+4)
            sphere = ptr(ptr(geo+20))
            ball = ptr(sphere)
            material = ptr(ball+4)
            if w(material+12) != 0xffffffff and w(ptr(material+12)) >> 16 == 8:
                radius, = struct.unpack_from("<f", data, ball)
                x, y, z = struct.unpack_from("<3f", data, ptr(geo)+12*(w(ball+8) & 65535))
                hands.append((x, y, round(z, 2), radius))
            if i < 9:
                link = ptr(link)
        self.assertCountEqual(hands, [(x, y, 1.9, 1) for x, y in ((2, 0), (-2, 0), (0, 2), (0, -2))])
        reach = max(math.hypot(x, y)+radius for x, y, _, radius in hands)
        self.assertGreater(edge[0]-cave.LOFT_MAX_X, reach+.4)
        self.assertLess(edge[0]-52.54, reach)
        # I4 checks the hand contact via M3. The native snap copies
        # current Z, zeroes speed and writes DSG31 before I38/R14.
        m = hero.macro(3, (hero.rule(4)+51*8, 2))
        macros = hero.word(hero.ptr(hero.model+12))
        matches(data, hero.rule(27)+20*8, (39, macros+3*8))
        matches(data, m+4*8, (1, 34), (17, 8))
        matches(data, m+12*8, (3, 193))
        matches(data, m+80*8, (4, 433))
        matches(data, m+236*8, (2, 11), (2, 15), (11, 31), (2, 15), (9, 0), (4, 181))
        matches(data, m+245*8, (4, 157), (11, 31))
        matches(data, m+299*8, (4, 71), (28, hero.target(38)), (28, 0x229023c))
        offset = sum(struct.unpack_from("<f", data, m+8*i)[0] for i in (127, 147, 207, 227))
        self.assertAlmostEqual(edge[0]-offset, 53.3676872, delta=.003)

    def test_courtyard_literal_lock_pages_and_run_gate(self):
        d = self.data
        g = Script(d, (0x1c4a5, 115, 39, 58, "DS1_Aide_Murfy_Straff"), 11, 675, 42)
        self.assertIn("115", cave.WATCH[76].split(","))
        self.assertTrue(g.word(0x1c4a5+36) & (1 << 28))
        for slot in (4, 8):
            base = g.ptr(g.mem+slot)
            self.assertEqual((d[base+674], g.word(base+96), g.word(base+336)), (5, 13, 1178))
            self.assertEqual(tuple(d[base+i] for i in (673, 672, 671)), (0, 1, 1))
            self.assertEqual(struct.unpack_from("<3f", d, base+136), (20, 5, 3))
            self.assertEqual(struct.unpack_from("<3f", d, base+204), (3.5, 0, 2.799999952316284))
        ray = (23, 0x1a22d8)
        lock = g.rule(2, 2)
        matches(d, lock+6*8, (3, 3), ray, (11, 3), (2, 24), ray, (1, 27))
        matches(d, lock+13*8, (2, 11), (2, 12), ray, (11, 16), (12, 0))
        matches(d, lock+34*8, (1, 75), (12, 29))
        matches(d, lock+213*8, ray, (9, 0), (2, 26), (11, 15), (11, 36))
        matches(d, lock+474*8, (4, 71), (28, g.target(3)))
        matches(d, g.rule(3, 2)+5*8, (11, 25), (13, 0x3e800000))
        matches(d, g.rule(3, 3)+9*8, (4, 200), (0, 11), (11, 24))
        matches(d, g.rule(4)+2*8, (1, 44), (14, 0x199224))
        matches(d, g.rule(4, 2)+56*8, (4, 69), (28, g.target(11)))
        matches(d, g.rule(11)+2*8, (1, 45), (14, 0x199224))
        matches(d, g.rule(11)+18*8, (1, 7), (11, 34), (11, 0))
        matches(d, g.rule(11)+45*8, (2, 11), (2, 12), ray, (11, 16), (12, 1))
        matches(d, g.rule(11)+52*8, (4, 71), (28, g.target(5)))
        matches(d, g.rule(5)+75*8, (4, 351), (2, 12), (23, 0x1b5ad8), (11, 42), (11, 19), (12, 1))
        fix = read_level(levels(), "Fix.sna")
        hero = Script(fix, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
        entry = hero.ptr(0x6d23d1)+21*24
        self.assertEqual(hero.word(0x6d23d1)+21*24+8, 0x199224)
        self.assertEqual(hero.word(hero.ptr(entry+4)+24), 0x39)
        idle = hero.rule(2)
        macros = hero.word(hero.ptr(hero.model+12))
        matches(fix, hero.rule(19)+14*8, (39, macros+18*8))
        matches(fix, hero.macro(18)+47*8, (4, 71), (28, hero.target(2)), (28, 0x22901c4))
        matches(fix, idle+140*8, (1, 0), (11, 10), (11, 16))
        matches(fix, idle+145*8, (1, 7), (9, 14), (11, 75))
        matches(fix, idle+228*8, (4, 69), (28, hero.target(37)))
        matches(fix, idle+271*8, (4, 346))

    def test_ceiling_strip_and_jump_release(self):
        d = self.data
        w, ptr = cage_readers(d)
        self.assertEqual(w(ptr(ptr(0x50614)+12)) >> 16, 0x20)
        ids = struct.unpack_from("<6H", d, ptr(0x50614+8))
        strip = [struct.unpack_from("<3f", d, ptr(0x4f154)+12*i) for i in ids]
        self.assertTrue(all(22 < z < 23.2 for _, _, z in strip))
        self.assertLess(max(x for x, _, _ in strip if x < 140), 136.35)
        self.assertGreater(min(x for x, _, _ in strip if x > 140), 142.5)
        self.assertLess(min(y for _, y, _ in strip), -54.4)
        for i in (0, 1):
            self.assertLess(struct.unpack_from("<f", d, ptr(0x50614+16)+12*i+8)[0], -.99)
        fix = read_level(levels(), "Fix.sna")
        hero = Script(fix, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
        macros = hero.word(hero.ptr(hero.model+12))
        for rule, index in ((31, 130), (32, 75)):
            matches(fix, hero.rule(rule)+index*8, (39, macros+59*8))
        matches(fix, hero.rule(32)+8, (1, 79))  # IsGiBlock
        matches(fix, hero.rule(32)+33*8, (2, 11), (11, 45), (12, 1), (39, macros+49*8))
        matches(fix, hero.macro(49)+8*8, (4, 69), (28, hero.target(31)))
        matches(fix, hero.rule(31)+5*8, (1, 103), (9, 11))  # null pad
        matches(fix, hero.rule(31)+15*8, (2, 11), (11, 45), (12, 0))
        hang = hero.macro(59)
        matches(fix, hang+3*8, (1, 44), (14, 0x199114), (1, 0), (11, 16), (11, 46))
        matches(fix, hang+9*8, (1, 64), (17, 0x20))
        matches(fix, hang+20*8, (39, macros+4*8))
        matches(fix, hang+22*8, (1, 47), (14, 0x199114), (0, 8), (2, 11), (11, 46), (12, 1))
        matches(fix, hero.macro(4)+57*8, (4, 71), (28, hero.target(3)))

    def test_guard_relay_and_telescope_modules(self):
        d = self.data
        w, ptr = cage_readers(d)
        self.assertEqual((w(0x6cf1+8)+1, w(0x6cf1), w(0x6cf1+4)), (27, 18, 25))
        self.assertLess(math.dist(struct.unpack_from("<3f", d, ptr(ptr(0x6cf1+12)+36)+4),
                                  cave.GUARD27), .002)
        self.assertEqual(ptr(ptr(ptr(ptr(ptr(0x6cf1+12)+4)+12))),
                         ptr(ptr(ptr(ptr(ptr(0x16ab9+12)+4)+12))))
        for std, target in ((0x164f9, 0x16819), (0x16819, 0x16ab9)):
            brain = ptr(ptr(ptr(ptr(std+12)+4)+12))
            for slot in (4, 8):
                self.assertEqual(w(ptr(ptr(brain+12)+slot)), w(target+12))
        matches(d, 0x101e5f+352*8, (4, 174), (12, 29), (12, 1), (4, 139))
        matches(d, 0x11d627+5*8, (11, 0), (1, 75), (12, 29), (0, 8), (4, 174), (12, 28), (12, 1))
        matches(d, 0x11d2ab+2*8, (11, 0), (1, 75), (12, 28))
        for index, field in ((1, 1), (23, 2)):
            matches(d, 0x11ceb7+index*8, (1, 6), (11, field), (13, 0x42080000))  # 34 steps
        for index in (5, 12, 32):
            matches(d, 0x11ceb7+index*8, (4, 219), (16, 0), (13, 0xbe4ccccd))  # local X -= .2
        obj = ptr(ptr(0x164f9+12)+4)
        data = ptr(obj)
        self.assertEqual(struct.unpack_from("<9f", d, data+40), (0, 0, 1, 0, 1, 0, -1, 0, 0))
        root = struct.unpack_from("<3f", d, data+28)
        modules = ptr(ptr(data+12)+4)
        for i in range(3):
            mesh = ptr(ptr(ptr(modules+20*i+4)+4)+12)
            face = ptr(ptr(mesh+20)+4)
            self.assertEqual(w(ptr(ptr(face)+12)) >> 16, 0x40)
            self.assertEqual(struct.unpack_from("<3f", d, ptr(face+16)), (0, 0, 1))
            ids = struct.unpack_from("<6H", d, ptr(face+8))
            ys = [root[1]+struct.unpack_from("<f", d, ptr(mesh)+12*j+4)[0] for j in ids]
            for _, _, y, _ in cave.TELESCOPE:
                self.assertTrue(min(ys)+1 < y < max(ys)-1)

    def test_trampoline_floor_and_west_opening(self):
        d = self.data
        _, ptr = cage_readers(d)

        def face(mesh, element, index):
            ids = struct.unpack_from("<3H", d, ptr(element+8)+6*index)
            return [struct.unpack_from("<3f", d, ptr(mesh)+12*i) for i in ids]

        for v in face(0x7d038, 0x7d538, 0):
            self.assertAlmostEqual(v[2], .0561, places=4)
        a, b, c = face(0x56330, 0x56c74, 1)
        x, y, z = cave.SPRING_LIP
        self.assertLess(math.dist(a, (x, -63.2722, z)), .0001)
        self.assertLess(math.dist(b, (x, -59.1789, z)), .0001)
        self.assertTrue(cave.on_ramp(((a[0]+c[0])/2, y, (a[2]+c[2])/2)))
        for v in face(0x56330, 0x56b50, 6):
            self.assertAlmostEqual(v[2], 21.5223, places=4)

    def test_post_shot_run_accepts_jump(self):
        fix = read_level(levels(), "Fix.sna")
        hero = Script(fix, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
        macros = hero.word(hero.ptr(hero.model+12))
        matches(fix, hero.rule(37)+114*8, (1, 45), (14, 0x199114))
        matches(fix, hero.rule(37)+155*8, (39, macros+41*8))
        matches(fix, hero.macro(41)+107*8, (4, 71), (28, hero.target(25)))

    def test_upper_door_links_and_trampoline_literal_hero(self):
        d = self.data
        w, ptr = cage_readers(d)

        def brain(std):
            return ptr(ptr(ptr(ptr(std+12)+4)+12))

        for std, offset, target in ((0x5131, 0, 0xdc41), (0xb741, 0, 0x1ca99),
                                    (0x4d95, 4, 0x1b529), (0x1b529, 0, 0xe005)):
            for slot in (4, 8):
                self.assertEqual(w(ptr(ptr(brain(std)+12)+slot)+offset), w(target+12))
        self.assertEqual(w(0x12e2d+8)+1, 58)
        rule = ptr(ptr(ptr(ptr(ptr(brain(0x12e2d))))))
        self.assertEqual(rule, 0x1179db)
        for slot in (4, 8):
            buf = ptr(ptr(brain(0x12e2d)+12)+slot)
            self.assertEqual(struct.unpack_from("<3f", d, buf), (16, 8, 2))
        self.assertEqual(w(ptr(ptr(0x7d538)+12)) >> 16, 2)
        matches(d, rule+2*8, (1, 65), (2, 24), (0, 12), (3, 196), (17, 2))
        matches(d, rule+11*8, (2, 5), (11, 1), (11, 2))
        matches(d, rule+38*8, (11, 8), (12, 7))
        matches(d, rule+7*8, (2, 24), (23, 0x1a22d8), (1, 27))
        matches(d, rule+40*8, (4, 67), (23, 0x1a22d8))
        matches(d, rule+43*8, (4, 68), (23, 0x1a22d8))
        fix = read_level(levels(), "Fix.sna")
        hero = Script(fix, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
        macros = hero.word(hero.ptr(hero.model+12))
        for rule, index in ((4, 75), (27, 60)):
            matches(fix, hero.rule(rule)+index*8, (39, macros+33*8))
        matches(fix, hero.macro(33)+8, (1, 45), (14, 0x199114))
        matches(fix, hero.macro(33)+17*8, (39, macros+32*8))
        matches(fix, hero.macro(32)+107*8, (4, 71), (28, hero.target(5)))


if __name__ == "__main__":
    unittest.main()
