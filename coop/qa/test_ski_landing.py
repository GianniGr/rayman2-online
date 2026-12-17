"""Offline only: python -B -m unittest qa.test_ski_landing

Replay actual inputs/negatives. Small isolated protocol and contact examples
exercise individual predicates; there is no constructed successful visit.
"""
import asyncio
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from qa import ski_landing as landing


EVIDENCE = landing.ROOT/"buildlogs/evidence"
SHORT = EVIDENCE/"ski-ride-gxiwbzio/neutral"
FALL = EVIDENCE/"ski-ride-a0y1wt7h/neutral"
LOSS = EVIDENCE/"ski-loss-q_wf8y3r"
WALL = EVIDENCE/"ski-landing-pw9fulbg"
FISH = EVIDENCE/"ski-landing-f68etzpe"
MOVIE = EVIDENCE/"ski-landing-zolrs_2a"
FINISH = EVIDENCE/"ski-landing-0466zsj4"
RESUME = EVIDENCE/"shell-resume-slsg8ow0/resume"
OWNERS = (1, 2, 3, 4)


def controls(position, guests=None):
    p = list(map(str, position))
    q = list(map(str, guests or position))
    return dict(SCENE=["0"], EGATE=["0"], LIFE=["0"]*5, STATE=[*p, "1", *q],
                EXTRA=["12", *q, "12", "30", *q, "12", "30"], VEHICLE=landing.ZERO)


def sends(folder):
    sent = {}
    for path in folder.glob("p*.log"):
        log = landing.rows(path)
        i = int(next(log)[1])
        gen = 5 if path.name == "p1-return.log" else i
        for r in log:
            if r[0] == "INPUTT":
                sent[i, gen, int(r[1])] = tuple(map(int, r[2:4]))
    return sent


class PC(unittest.TestCase):
    def test_graph_and_only_finish_link(self):
        path = landing.layout()
        self.assertEqual(len(path), 28)
        self.assertAlmostEqual(path[26][0], -2281.027, places=3)
        data = bytearray(landing.ski.image(landing.ski.levels(), landing.PROFILE))
        struct.pack_into("<II", data, 0xd8c53+16, 0x40000000, 0x40000000)
        with self.assertRaisesRegex(ValueError, "arc 27"):
            landing.course(data)

    def test_post_material_and_loss_mask_are_bound(self):
        data = bytearray(landing.ski.image(landing.ski.levels(), landing.PROFILE))
        skier = landing.ski.Script(data, landing.PROFILE.skier, 14, 59, 15)
        for offset, error in ((0x369b0, "tow post"), (skier.macro(2)+24*8, "node")):
            original = skier.word(offset)
            struct.pack_into("<I", data, offset, 1)
            with self.assertRaisesRegex(ValueError, error):
                landing.course(data)
            struct.pack_into("<I", data, offset, original)

    def test_return_attack_is_bound_to_both_fish_and_the_airborne_hit_check(self):
        data = bytearray(landing.ski.image(landing.ski.levels(), landing.PROFILE))
        skier = landing.ski.Script(data, landing.PROFILE.skier, 14, 59, 15)
        for offset, error in ((0xbfe8f, "radius"), (0xd51ef, "radius"),
                              (0xd8ef7+40, "arc 8"), (0xc07cb+16, "node"),
                              (skier.rule(3, 3), "node")):
            original = skier.word(offset)
            struct.pack_into("<I", data, offset, 0)
            with self.subTest(offset=hex(offset)), self.assertRaisesRegex(ValueError, error):
                landing.course(data)
            struct.pack_into("<I", data, offset, original)

    def test_handback_separates_wait_from_removal(self):
        def ops(*names):
            return [(name, 1 if name == "eCond_Lesser" else -1) for name in names]

        swap = ops("eProc_Cam_ChangeTgtPerso", "eFunc_GetVectorNorm", "eCond_Lesser",
                   "eProc_ChangeOneCustomBit", "eProc_SetMainActor", "eProc_FixePositionPerso",
                   "eProc_ChangePersoSighting", "eFunc_GetPersoSighting", "eProc_Cam_ForceTarget",
                   "eProc_ChangeComport", "eMetaAction_FrozenWait")
        remove = ops("eMetaAction_FrozenWait", "eProc_FixePositionPerso", "eProc_ChangeOneCustomBit")
        landing.handback({(9, 36, 1): swap, (10, 36, 1): remove}, 9)
        for a, b in ((swap+remove, []), (swap, remove[1:]), (swap[:5]+swap[6:], remove),
                     (swap[:2]+[("eCond_Lesser", 0)]+swap[3:], remove)):
            with self.assertRaisesRegex(ValueError, "I14"):
                landing.handback({(9, 36, 1): a, (10, 36, 1): b}, 9)

    def test_movie_pc_bindings_include_main_actor_operand_and_proxy(self):
        data = bytearray(landing.ski.image(landing.ski.levels(), landing.PROFILE))
        landing.movie_script(data)
        for at in (0xd7d47+3, 0xcf6c7, 0xc772f+168*8, 0xd082f+97*8):
            data[at] ^= 1
            with self.subTest(at=hex(at)), self.assertRaises(ValueError):
                landing.movie_script(data)
            data[at] ^= 1

    def test_no_accidental_launch_or_empty_pass(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(landing, "run") as run:
            with self.assertRaises(ValueError):
                landing.audit(tmp)
            for args in ((0, 1, 10), (2700, 3, 10), (2700, 1, 99)):
                with self.assertRaises(ValueError):
                    landing.record(*args)
            run.assert_not_called()


@unittest.skipUnless(FALL.exists(), "Archived Ski_60 fall not installed")
class Hazard(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = landing.host_frames(FALL)

    def test_neutral_replay_targets_collision_before_loss(self):
        p = landing.Pilot()
        commands = {t: p.command(t, f) for t, f in self.frames.items()}
        self.assertEqual(p.jumps, {22: 798})
        self.assertEqual([t for t, (m, _) in commands.items() if any(m)], list(range(798, 815)))
        self.assertEqual(commands[798], ((20, 0, 0, 0), 0))
        self.assertEqual(commands[813], ((16, 0, 0, 0), 0))
        self.assertIsNone(p.walk)
        self.assertEqual(landing.entity(self.frames[813], 22)[3], "43")
        earlier = landing.Pilot(lead=12)
        for t in range(770, 813):
            earlier.command(t, self.frames[t])
        self.assertEqual(earlier.jumps, {22: 795})

    def test_p2_needs_elected_live_pilot_and_active_bomb(self):
        p = landing.Pilot(2)
        f = self.frames[798]
        self.assertEqual(p.command(798, f)[0], landing.IDLE)
        bound = dict(f, VEHICLE=[*f["VEHICLE"][:4], "2", "2", "13", *f["VEHICLE"][7:]])
        for bad in (dict(bound, SCENE=["1"]), dict(bound, EGATE=["1"]),
                    dict(bound, LIFE=["1"]), dict(bound, VEHICLE=landing.ZERO),
                    dict(bound, WORLD=[a for a in f["WORLD"] if not a.startswith("22,")])):
            self.assertEqual(p.command(798, bad)[0], landing.IDLE)
        self.assertEqual(p.command(798, bound)[0], (0, 20, 0, 0))
        self.assertEqual(p.command(813, bound)[0], (0, 16, 0, 0))
        self.assertEqual(p.command(825, bound)[0], landing.IDLE)
        self.assertEqual(p.command(900, bound)[0], landing.IDLE)

    def test_real_gate_calls_must_match_previous_world(self):
        path = landing.layout()
        ops = [(r[4], int(r[5])) for r in landing.rows(next(FALL.glob("*.trace.ai")))
               if r[1:4] == ["723", "37", "2"]]
        landing.waypoint(8, ops, self.frames[722], path)
        for bad, t in ((ops, 680), (ops[1:], 722),
                       (ops[:6]+[("eCond_HasTheCapabilityNumber", 1)]+ops[7:], 722)):
            with self.assertRaisesRegex(ValueError, "WP 9"):
                landing.waypoint(8, bad, self.frames[t], path)

    def test_socket_waits_for_world_and_emits_only_timed_controls(self):
        writer = Mock(drain=AsyncMock())
        f = self.frames[798]
        feed = [b"TIMED 1\n"] + [f"{k} 798 {' '.join(f[k])}\n".encode() for k in
                                  ("LIFE", "SCENE", "EGATE", "EXTRA", "VEHICLE", "STATE", "WORLD")]
        for complete in (False, True):
            writer.reset_mock()
            peer = SimpleNamespace(slot=1, seq=0, writer=writer,
                                   _line=AsyncMock(side_effect=(feed if complete else feed[:-1])+[b""]))
            with tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                asyncio.run(landing.stream(peer, root/"p1.log", landing.Pilot(), root, None, 900))
                expected = [landing.ride.SUBSCRIBE, b"INPUTT 1 0 0\n"]
                if complete:
                    expected.append(b"INPUTT 2 20 798\n")
                self.assertEqual([c.args[0] for c in writer.write.call_args_list], expected)

    def test_p2_journals_both_relay_files_after_world(self):
        writer = Mock(drain=AsyncMock())
        f = self.frames[798]
        feed = [b"TIMED 1\n"] + [f"{k} 798 {' '.join(f[k])}\n".encode() for k in
                                  ("LIFE", "SCENE", "EGATE", "EXTRA", "VEHICLE", "STATE", "WORLD")]
        peer = SimpleNamespace(slot=2, seq=0, writer=writer, _line=AsyncMock(side_effect=feed+[b""]))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/"leases.txt").write_text("1 2 3 4\n")
            (root/"drivers.txt").write_text("15 1 2 3 4 5 2 3 4\n")
            asyncio.run(landing.stream(peer, root/"p2.log", landing.Pilot(), root, None, 900))
            self.assertEqual((root/"p2.log").read_text().splitlines()[-3:],
                             ["LEASE 798 1 2 3 4", "DRIVERS 798 15 1 2 3 4 5 2 3 4", "INPUTT 2 0 798"])


@unittest.skipUnless(WALL.exists(), "Archived r20 landing not installed")
class Post(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = landing.failed_visit(WALL, sorted(WALL.glob("*.trace"))[0])

    def test_bad_tail_never_passes_or_hides_native_loss(self):
        result = landing.inspect(WALL)
        self.assertFalse(result["passed"])
        self.assertIn("2065", result["errors"]["host"])
        self.assertIn("visit", result["errors"])
        self.assertIn("844", result["errors"]["native"])
        self.assertEqual(result["diagnostic_ticks"], 1606)
        self.assertEqual(result["revision"], "landing-1")
        self.assertEqual(result["diagnostic_timed_inputs"], {f"p{i}": 535 for i in landing.SEATS})
        self.assertEqual(result["planned_jumps"], {22: 798})
        loss = result["first_loss"]
        self.assertEqual((loss["tick"], loss["edge"]), (844, "#36 I10->I11"))
        self.assertEqual((loss["jump_edge"], loss["tow_redirect"]), (800, 821))
        self.assertEqual(loss["jump_keys"], [24, 0, 0, 0])
        self.assertEqual((loss["CollideWithPerso"], loss["CollideWithWall"]), (0, 1))
        self.assertEqual((loss["wall_mask"], loss["near_post"]), ("0x0800", "0x4ad7c"))
        self.assertGreater(loss["bomb40_xy"], 3)
        self.assertEqual(result["swaps"][-1], (845, 36, 2, -1))
        self.assertIn((1517, 37, 2, "SKI_LOSS_CALLBACK"), result["rejected_callbacks"])
        self.assertEqual(result["boundaries"], [["BOUNDARY", "1606", "WIPE", "Ski_60", "0"]])

    def test_wrong_revision_does_not_replay_r20(self):
        p = landing.Pilot()
        commands = {t: p.command(t, f) for t, f in self.frames.items()}
        with self.assertRaisesRegex(ValueError, "timed input"):
            landing.timed_replay(WALL/"p1.log", 1, commands, len(self.frames))
        with self.assertRaises(ValueError):
            landing.Pilot(revision="landing-4")

    def test_matched_inputs_cannot_excuse_trailing_socket_epoch(self):
        p = landing.Pilot(revision="landing-1")
        commands = {t: p.command(t, f) for t, f in self.frames.items()}
        epochs = landing.ownership(WALL, self.frames, 1, {})
        self.assertEqual(len(landing.peer_check(WALL/"p1.log", 1, self.frames, epochs, commands)), 619)
        with self.assertRaisesRegex(ValueError, "socket epochs"):
            landing.peer_check(WALL/"p2.log", 2, self.frames, epochs, commands)

    def test_bend_steering_uses_live_pose_and_elected_seat(self):
        p = landing.Pilot(2)

        def frame(t, x, y, jx=0, jy=-32767):
            f = self.frames[t]
            v = f["VEHICLE"][:]
            v[4:7] = ["2", "2", "13"]
            v[7:9] = [str(x), str(y)]
            v[13:15] = [str(jx), str(jy)]
            return dict(f, VEHICLE=v, STATE=[*v[7:9], *f["STATE"][2:]])

        self.assertEqual(p.command(798, frame(798, -2696, -4971))[0], (0, 20, 0, 0))
        self.assertEqual(p.command(813, frame(813, -2701, -4966))[0], (0, 16, 0, 0))
        self.assertEqual(p.command(825, frame(825, -2705, -4962))[0], landing.IDLE)
        west = frame(834, -2707, -4960)
        self.assertEqual(p.command(834, frame(834, -2697, -4960))[0], landing.IDLE)
        self.assertEqual(p.command(834, dict(west, LIFE=["1"]))[0], landing.IDLE)
        self.assertEqual(p.command(834, west)[0], (0, 8, 0, 0))
        self.assertEqual(p.command(840, frame(840, -2708, -4956))[0], landing.IDLE)
        self.assertEqual(p.command(870, frame(840, -2709, -4946))[0], (0, 8, 0, 0))
        self.assertEqual(p.command(900, frame(840, -2685, -4930, -32767, 0))[0], landing.IDLE)
        self.assertEqual(p.command(999, frame(840, -2642, -4930))[0], landing.IDLE)

    def test_west_pass_requires_native_turn_and_clearance(self):
        start = 798
        frames = dict(self.frames)
        calls = landing.defaultdict(list)
        calls[837, 36, 2] = [("eProc_ReadAnalogJoystick", -1), ("eProc_RotatePersoAroundZ", -1)]
        frames[837] = dict(frames[837], KEYS=["8", "0", "0", "0"])
        for x, seat, turn in ((-2709, 1, True), (-2702, 1, True), (-2709, 2, True), (-2709, 1, False)):
            frames[844] = dict(frames[844], STATE=[str(x), "-4951", *frames[844]["STATE"][2:]])
            report = {"finish": 845}
            if not turn:
                calls[837, 36, 2].pop()
            if x == -2709 and seat == 1 and turn:
                landing.west_pass(frames, calls, seat, start, report)
                self.assertEqual(report["west_pass"], 844)
            else:
                with self.assertRaisesRegex(ValueError, "countersteer"):
                    landing.west_pass(frames, calls, seat, start, report)


@unittest.skipUnless(FISH.exists(), "Archived r21 SKI1 landing not installed")
class Crossing(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        trace = sorted(FISH.glob("*.trace"))[0]
        cls.frames = landing.failed_visit(FISH, trace)
        cls.calls = landing.defaultdict(list)
        for _, tick, actor, rule, node, value in landing.rows(trace.with_suffix(".trace.ai")):
            cls.calls[int(tick), int(actor), int(rule)].append((node, int(value)))

    def test_west_route_replays_but_second_process_and_journal_fail(self):
        report = landing.inspect(FISH)
        self.assertFalse(report["passed"])
        self.assertEqual(report["revision"], "landing-2")
        self.assertEqual(report["planned_jumps"], {22: 795, 42: 1023})
        self.assertEqual(report["diagnostic_timed_inputs"], {f"p{i}": 657 for i in landing.SEATS})
        self.assertEqual(set(report["errors"]), {"host", "native", "budget", "visit", "ski_journal"})
        self.assertIn("2443", report["errors"]["host"])
        self.assertEqual(report["boundaries"], [["BOUNDARY", "1971", "WIPE", "Ski_60", "0"]])
        self.assertEqual(report["swaps"][-1], (1207, 36, 2, -1))
        loss = report["first_loss"]
        self.assertEqual((loss["tick"], loss["edge"], loss["HitByCollider"]),
                         (1206, "#36 I4->I11", 1))
        self.assertNotIn("wall_mask", loss)
        self.assertIsNone(loss["tow_redirect"])
        self.assertEqual(loss["near_piranha"][0], dict(tick=1205, uid=42, center_distance=2.208))
        self.assertEqual(len(report["waypoints"]), 15)
        path = landing.layout()
        for i, t in enumerate(report["waypoints"]):
            landing.waypoint(i, self.calls[t, 37, 2], self.frames[t-1], path)
        # Bound only the obstacle check to the observed prefix, not a finish.
        prefix = {"finish": loss["tick"]}
        landing.west_pass(self.frames, self.calls, 1, 795, prefix)
        self.assertEqual(prefix["west_pass"], 855)
        p = landing.Pilot(lead=12, revision="landing-2")
        self.assertEqual(landing.jump_receipt(self.frames, p, self.calls, report, 795, 4), 797)
        with self.assertRaisesRegex(ValueError, "sustained"):
            landing.jump_receipt(self.frames, p, self.calls, report, 1197, 8)

    def test_live_south_cut_rearms_for_a_trailing_fish(self):
        p = landing.Pilot(lead=12)
        commands = {t: p.command(t, f) for t, f in self.frames.items()}
        previous = landing.Pilot(lead=12, revision="landing-2")
        old = {t: previous.command(t, f) for t, f in self.frames.items()}
        self.assertEqual(next(t for t in commands if not t % 3 and commands[t] != old[t]), 1167)
        self.assertEqual(p.jumps, {22: 795, 42: 1023})
        self.assertEqual(p.return_jump, 1197)
        self.assertEqual(commands[1167], ((8, 0, 0, 0), 0))
        self.assertEqual(commands[1197], ((24, 0, 0, 0), 0))
        self.assertLess(landing.xyz(landing.entity(self.frames[1197], 42))[0],
                        landing.pose(self.frames[1197])[0][0])
        with self.assertRaisesRegex(ValueError, "timed input"):
            landing.timed_replay(FISH/"p1.log", 1, commands, 1972)

    def test_shifted_p2_attack_requires_real_binding_and_an_active_fish(self):
        f = self.frames[1197]
        v = [*f["VEHICLE"][:4], "2", "2", "13", *f["VEHICLE"][7:]]
        bound = dict(f, VEHICLE=v)
        p = landing.Pilot(2, 12)
        for bad in (f, dict(bound, LIFE=["1"]), dict(bound, SCENE=["1"]),
                    dict(bound, EGATE=["1"]), dict(bound, VEHICLE=landing.ZERO),
                    dict(bound, WORLD=[a for a in f["WORLD"] if not a.startswith("42,")])):
            self.assertEqual(p.command(1500, bad)[0], landing.IDLE)
        self.assertIsNone(p.return_jump)
        self.assertEqual(p.command(1500, bound)[0], (0, 24, 0, 0))
        self.assertEqual(p.command(1503, f)[0], landing.IDLE)
        self.assertEqual(p.command(1503, dict(bound, LIFE=["1"]))[0], landing.IDLE)
        self.assertEqual(p.command(1527, bound)[0], (0, 8, 0, 0))
        p.command(1602, bound)
        self.assertEqual(p.return_jump, 1500)

    def test_late_channel_steering_and_final_neutral(self):
        f = self.frames[1197]
        p = landing.Pilot(lead=12)

        def key(t, x, y, jx, jy, extra=(), tow=None):
            v = f["VEHICLE"][:]
            v[7:9] = [str(x), str(y)]
            v[13:15] = [str(jx), str(jy)]
            world = [*f["WORLD"], *extra]
            if tow:
                world = [f"37,serpent_ski,MIC_NewSerpentS,46,0,0,{tow},-5164,-3505.69"
                         if a.startswith("37,") else a for a in world]
            frame = dict(f, VEHICLE=v, STATE=[*v[7:9], *f["STATE"][2:]], WORLD=world)
            return p.command(t, frame)[0][0]

        self.assertEqual(p.command(1197, f)[0][0], 24)
        self.assertEqual(key(1212, -2538, -4925, -32767, 0), 20)
        self.assertEqual(key(1224, -2535, -4923, -23170, -23170), 0)
        self.assertEqual(key(1290, -2507, -4918, -32767, 0), 8)
        self.assertEqual(key(1530, -2482, -5045, 0, 32767), 4)
        self.assertEqual(key(1602, -2475, -5068, -10000, 31000), 8)
        fish = ["52,piranha,MIC_PiranhaHain,46,3,3,-2365,-5160,-3503"]
        self.assertEqual(key(1950, -2395, -5171, -32767, 0, fish), 8)
        self.assertEqual(key(1998, -2373, -5174, -32767, 0, fish, -2359), 0)
        self.assertEqual(key(2001, -2372, -5173, -32767, 0, fish, -2357), 16)
        self.assertEqual(key(2241, -2282, -5080, 0, -32767, fish), 0)


@unittest.skipUnless(MOVIE.exists(), "Archived landing-3 handback not installed")
class Handback(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = landing.host_frames(MOVIE)
        cls.report = {}
        trace, = MOVIE.glob("*.trace")
        cls.calls, _, _ = landing.native(trace, cls.frames, landing.layout(), cls.report)
        cls.pilot = landing.Pilot(1, 12)
        for t, f in cls.frames.items():
            cls.pilot.command(t, f)

    def test_real_hazard_and_finish_audited_even_without_release(self):
        r = landing.inspect(MOVIE)
        self.assertFalse(r["passed"])
        self.assertEqual(set(r["errors"]), {"support", "ski_journal"})
        self.assertIn("life-clock release", r["errors"]["support"])
        self.assertEqual(r["last_sequences"], {f"P{i}/{i}": 1010 for i in landing.SEATS})
        self.assertEqual((r["jump"], r["west_pass"], r["return_jump"], r["return_water"]),
                         (797, 852, 1198, 1274))
        self.assertEqual(r["carve_right"], list(range(1169, 1178)))
        self.assertEqual(r["counter_left"][0], 1215)
        self.assertEqual(r["skier_edges"][-2:], [(2271, 4, 13), (2271, 13, 14)])
        self.assertEqual((r["return"], r["physical_through"], r["last_hero_ai"]), (2310, 2311, 2311))
        self.assertEqual(r["journal_observed"], dict(ticks=2700, phase=[6, 6], paused=1,
                                                    ready=1, peak_stable=0, batches=[]))
        self.assertIsNone(r["walk"])
        self.assertTrue({"release", "actor_leases", "ski_journal"}.isdisjoint(r))

    def test_tow_rotation_or_keys_alone_cannot_prove_signed_carve(self):
        frames = dict(self.frames)
        calls = self.calls.copy()
        for t in range(1169, 1178):
            frames[t] = dict(frames[t], VEHICLE=frames[1168]["VEHICLE"])
            calls[t, 36, 2] = [op for op in calls[t, 36, 2] if op[0] != "eProc_RotatePersoAroundZ"]
        for f, c in ((frames, self.calls), (self.frames, calls)):
            with self.assertRaisesRegex(ValueError, "signed steering"):
                landing.challenge(f, self.pilot, c, self.report.copy())
        calls = self.calls.copy()
        calls[1206, 36, 3] = [("eCond_HitByCollider", 1)]
        with self.assertRaisesRegex(ValueError, "clean return flight"):
            landing.challenge(self.frames, self.pilot, calls, self.report.copy())

    def test_movie_requires_watched_native_copy_and_exact_prior_proxy(self):
        # Isolated predicate: the old archive lacks #47 watch and a release.
        # The two extra receipts here are test inputs, never a successful visit.
        r = dict(self.report, release=2600, movie_edges={
            46: [(2312, 3, 4)], 47: [(2311, 1, 2)], 48: [(2354, 2, 3)]})
        with self.assertRaisesRegex(ValueError, "native movie"):
            landing.movie_copy(self.frames, r, 2313, [])
        r["proxy_copies"] = [2313, 2354]
        landing.movie_copy(self.frames, r, 2313, [])
        landing.movie_copy(self.frames, r, 2354, [2313])
        late = {**r["movie_edges"], 48: [(2355, 2, 3)]}
        for t, prior, edit in [(2313, [], {"release": 2325}), (2313, [], {"movie_edges": {}}),
                               (2354, [], {}), (2354, [2313, 2354], {}),
                               (2354, [2313], {"movie_edges": late})]:
            with self.subTest(t=t, prior=prior), self.assertRaises(ValueError):
                landing.movie_copy(self.frames, {**r, **edit}, t, prior)
        frames = dict(self.frames)
        frames[2353] = dict(frames[2353], WORLD=frames[2312]["WORLD"])
        with self.assertRaisesRegex(ValueError, "proxy"):
            landing.movie_copy(frames, r, 2354, [2313])

    def test_no_walk_credit_on_a_held_party(self):
        with self.assertRaisesRegex(ValueError, "release-triggered"):
            landing.recovery_walk(self.frames, self.pilot, dict(self.report, release=2500))


@unittest.skipUnless(FINISH.exists(), "Archived 4200-tick handback not installed")
class FullRide(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = landing.host_frames(FINISH)
        cls.trace, = FINISH.glob("*.trace")
        cls.report = {}
        cls.calls, cls.hero, cls.reflex = landing.native(
            cls.trace, cls.frames, landing.layout(), cls.report)
        landing.support(cls.trace, cls.frames, cls.hero, cls.reflex, cls.report)
        cls.pilot = landing.Pilot(1, 12)
        for t, f in cls.frames.items():
            cls.pilot.command(t, f)

    def test_historical_replay_requires_real_four_seat_recovery(self):
        r = landing.audit(FINISH, journal=True)
        self.assertEqual((r["finish"], r["return"], r["release"], r["walk"]), (2271, 2310, 3459, 3489))
        self.assertIsNone(r["movie_scene"])
        self.assertEqual(r["movie_interval"], (2312, 3447))
        self.assertEqual(r["movie_pages"], [2354, 2450, 2803, 3025, 3259])
        self.assertEqual(r["movie_placements"], [2313, 2354])
        self.assertEqual(r["ski_journal"], dict(ticks=4200, sector=11, refresh=3459,
                                                guests=14, connections=[1, 2, 3, 4]))
        self.assertEqual(r["last_support"], (4200, 15, 15))
        self.assertEqual(r["guest_steps"], 2226)
        self.assertEqual(r["walk_headings"], {i: 9 for i in landing.SEATS})
        self.assertEqual([w["signed"] for w in r["walks"]], [.16455, 1.15088, .71435, .40405])

    def test_old_watch_needs_lifecycle_and_proxy_not_just_proximity(self):
        def verify(frames, edges, **extra):
            report = dict(self.report, movie_edges=edges, **extra)
            landing.movie_lifecycle(frames, report, self.calls, self.hero, self.reflex)
            landing.physical(frames, report)

        edges = self.report["movie_edges"]
        for i in (46, 47, 48):
            with self.subTest(actor=i), self.assertRaises(ValueError):
                verify(self.frames, {**edges, i: edges[i][1:]})
        with self.assertRaisesRegex(ValueError, "native movie"):
            verify(self.frames, edges, proxy_copies=[2313])
        for t, edit in [(2353, dict(WORLD=self.frames[2312]["WORLD"])),
                        (2440, dict(STATE=self.frames[2313]["STATE"])),
                        (2490, dict(EGATE=["1"])), (3000, dict(VEHICLE=self.frames[2200]["VEHICLE"]))]:
            with self.subTest(t=t), self.assertRaises(ValueError):
                verify({**self.frames, t: dict(self.frames[t], **edit)}, edges)

    def test_walk_rejects_reversal_false_facing_drift_and_late_motion(self):
        for t, edit in [(3502, dict(STATE=self.frames[3500]["STATE"])),
                        (3501, dict(KEYS=[*self.frames[3501]["KEYS"][:4], "32769",
                                         *self.frames[3501]["KEYS"][5:]])),
                        (3488, dict(EXTRA=self.frames[3500]["EXTRA"])),
                        (4200, dict(STATE=self.frames[3491]["STATE"]))]:
            frames = {**self.frames, t: dict(self.frames[t], **edit)}
            with self.subTest(t=t), self.assertRaises(ValueError):
                landing.recovery_walk(frames, self.pilot, self.report.copy())

    def test_rejects_lost_held_heading_and_wrong_guest_animation(self):
        for t, seat, kind in [(3495, 1, "heading"), (3500, 4, "heading"), (3499, 3, "animation")]:
            with self.subTest(t=t, seat=seat), tempfile.TemporaryDirectory() as tmp:
                trace = Path(tmp)/"test.trace"
                for suffix in (".movement.log", ".heading.log"):
                    lines = self.trace.with_suffix(suffix).read_text().splitlines()
                    if kind == "heading" and suffix == ".heading.log":
                        lines = [line for line in lines if not line.startswith(f"HEADING1 {t} {seat} ")]
                    trace.with_suffix(suffix).write_text("\n".join(lines)+"\n")
                frames = self.frames.copy()
                if kind == "animation":
                    keys = list(frames[t]["KEYS"])
                    keys[seat+7] = "0"
                    frames[t] = dict(frames[t], KEYS=keys)
                with self.assertRaisesRegex(ValueError, "heading|guest step"):
                    landing.movement(trace, frames, self.report.copy())


class Scene(unittest.TestCase):
    def test_optional_token_must_span_the_exact_native_movie(self):
        edges = [(10, 1, 3), (12, 3, 4), (19, 4, 2)]
        auto = [["AUTO", "12", "SCENE", "46", "7"], ["AUTO", "19", "END_SCENE", "46", "7"]]
        frames = {t: dict(SCENE=["7" if 12 <= t < 19 else "0"]) for t in range(1, 22)}
        self.assertEqual(landing.movie_scene(frames, auto, edges), (12, 19, 7))
        for rows in ([], auto[:1], auto+auto, [auto[0], [*auto[1][:4], "8"]],
                     [[*auto[0][:3], "47", "7"], auto[1]]):
            with self.assertRaises(ValueError):
                landing.movie_scene(frames, rows, edges)
        for t in (11, 12, 15, 18, 19):
            bad = {**frames, t: dict(SCENE=["0" if 12 <= t < 19 else "7"])}
            with self.subTest(t=t), self.assertRaises(ValueError):
                landing.movie_scene(bad, auto, edges)

    def test_movie_masks_entry_then_suspends_polls_until_after_exit(self):
        scene, zero, poll = (12, 19, 7), (0, 0, 0), (4, 1, 0)
        self.assertFalse(landing.movie_input(12, scene, poll, zero))
        for t in (13, 18, 19):
            self.assertTrue(landing.movie_input(t, scene, None, zero))
        self.assertFalse(landing.movie_input(20, scene, None, zero))
        self.assertFalse(landing.movie_input(15, None, None, zero))
        for t, p, sample in [(12, None, zero), (12, (4, 1, 8), zero), (13, poll, zero),
                             (17, None, (1, 4, 0)), (19, None, (0, 0, 1))]:
            with self.assertRaises(ValueError):
                landing.movie_input(t, scene, p, sample)


class Recovery(unittest.TestCase):
    def test_only_walk_after_guest_refresh_then_neutral(self):
        p = landing.Pilot()
        staged = controls(landing.TARGET, (-2835, -4803, -3505))
        p.command(3, staged)
        self.assertIsNone(p.walk)
        free = controls(landing.TARGET)
        self.assertEqual(p.command(10, free), (landing.IDLE, 0))
        self.assertEqual(p.command(42, free), ((1, 2, 4, 8), 16385))
        self.assertEqual(p.command(54, free), (landing.IDLE, 0))

    def test_distinct_walk_axes_and_release(self):
        frames = {}
        for t in range(1, 26):
            step = min(12, max(0, t-3))*.05
            keys = ["1", "2", "4", "8"] if 3 < t <= 15 else ["0"]*4
            frames[t] = dict(KEYS=keys, STATE=[0, -step, 0, 1, 0, step, 0],
                             EXTRA=[12, step, 0, 0, 12, 30, -step, 0, 0, 12, 30])
        landing.walks(frames, 3, 1)
        frames[16]["EXTRA"][6] = .6
        with self.assertRaisesRegex(ValueError, "P4 walk direction"):
            landing.walks(frames, 3, 1)
        frames[16]["EXTRA"][6] = -.6
        frames[23]["KEYS"][1] = "2"
        with self.assertRaisesRegex(ValueError, "P2 walk and release"):
            landing.walks(frames, 3, 1)

    def test_support_requires_contiguous_floor_and_four_dry_returns(self):
        frames = {t: controls(landing.TARGET) for t in range(1, 181)}
        lines = ["PAUSE 1 1 0"]
        for t in frames:
            if t == 40:
                lines.append("PAUSE 40 0 0")
            for i in landing.SEATS:
                lines.append(f"WATER1 {t} {i} 0 0 0 1 1 1 1")
            if not t % 60:
                lines.append(f"LIFE {t} 0 0 15 15 0")
        text = "\n".join(lines)+"\n"
        with tempfile.TemporaryDirectory() as tmp:
            trace = Path(tmp)/"floor.trace"

            def check(data):
                trace.with_suffix(".life.log").write_text(data)
                report = {"return": 20}
                landing.support(trace, frames, [(27, 3, 2)], [(27, 3, 4)], report)
                return report["release"]

            self.assertEqual(check(text), 40)
            for old, new in (("WATER1 28 1 0 0 0 1 1 1 1\n", ""),
                             ("WATER1 31 1 0 0 0", "WATER1 31 1 0 0 1"),
                             ("WATER1 175 4 0 0 0 1 1", "WATER1 175 4 0 0 0 1 0"),
                             ("LIFE 180 0 0 15 15", "LIFE 180 0 0 15 7"),
                             ("PAUSE 40", "DEATH 40 1\nPAUSE 40"),
                             ("PAUSE 40 0 0\n", "")):
                with self.subTest(old=old), self.assertRaises(ValueError):
                    check(text.replace(old, new))
            frames[33]["STATE"][0] = "-2270"
            with self.assertRaisesRegex(ValueError, "stationary"):
                check(text)

    def test_ipt_leases_and_signed_axis_are_not_interchangeable(self):
        frames, moves, headings = {}, [], []
        for t in range(1, 10):
            keys = landing.WALK if 4 <= t <= 8 else landing.IDLE
            samples = [str(x) for seat in landing.SEATS for x in (seat+10, t)]
            frames[t] = dict(controls((1, 2, 3)), KEYS=list(map(str, keys))+["0"]*8, SAMPLES=samples)
            for i, key in enumerate(keys, 1):
                if t >= 3 and i > 1:
                    moves.append(f"MOVE1 {t} {i} {i} Ski_60 {key} 29439 {key} 767 1 0 1 2 3")
                if key:
                    headings.append(f"HEADING1 {t} {i} {i} Ski_60 {key} {i+10} {t} 16385 0 1")
        with tempfile.TemporaryDirectory() as tmp:
            trace = Path(tmp)/"ipt.trace"

            def check(m, h):
                trace.with_suffix(".movement.log").write_text("\n".join(m)+"\n")
                trace.with_suffix(".heading.log").write_text("\n".join(h)+"\n")
                report = {"release": 3}
                landing.movement(trace, frames, report)
                return report["actor_leases"]

            self.assertEqual(check(moves, headings), {i: i for i in landing.SEATS})
            for m, h in ((moves[:-1], headings), (moves, headings[:-1]),
                         ([moves[0].replace("MOVE1 3", "MOVE1 2")]+moves, headings),
                         ([moves[0].replace("2 2 Ski", "2 4294967298 Ski")]+moves[1:], headings),
                         (moves, [headings[0].replace("11 4", "11 3")]+headings[1:]),
                         (moves, [headings[0].replace("0 1", "1 0")]+headings[1:])):
                with self.assertRaises(ValueError):
                    check(m, h)


class Authentication(unittest.TestCase):
    def test_lease_is_required_through_last_frame(self):
        frames = {t: {"OWNERS": ["1", "2", "3", "4"]} for t in range(1, 11)}
        lines = [f"LEASE {t} 1 2 3 4\nDRIVERS {t} 15 1 2 3 4 1 2 3 4\n" for t in frames]
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            log = folder/"p2.log"
            log.write_text("".join(lines))
            self.assertEqual(landing.ownership(folder, frames, 1, {}), [OWNERS])
            for tail in ("", lines[-2], lines[-1].replace("3 4\n", "3 5\n", 1),
                         lines[-1].replace("15 1", "15 9"), lines[-1][:-2]+"9\n"):
                log.write_text("".join(lines[:-1])+tail)
                with self.assertRaises(ValueError):
                    landing.ownership(folder, frames, 1, {})

    def test_reserved_owner_is_not_the_new_socket_generation(self):
        frames, lines = {}, []
        for t in range(1, 100):
            first = 0 if 38 <= t < 71 else 1
            frames[t] = {"OWNERS": [str(first), "2", "3", "4"]}
            lines.append(f"LEASE {t} 1 2 3 4\nDRIVERS {t} {14+first} 1 2 3 4 "
                         f"{first if t < 71 else 5} 2 3 4\n")
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            path = folder/"p2.log"
            path.write_text("".join(lines))
            report = {}
            self.assertEqual(landing.ownership(folder, frames, 2, report)[-1], (5, 2, 3, 4))
            self.assertEqual((report["failover"], report["rejoin"]), (38, 71))
            with self.assertRaises(ValueError):
                landing.ownership(folder, frames, 1, {})
            path.write_text("".join(lines).replace("5 2 3 4\n", "1 2 3 4\n"))
            with self.assertRaises(ValueError):
                landing.ownership(folder, frames, 2, {})

    @unittest.skipUnless(SHORT.exists(), "Archived ski smoke not installed")
    def test_real_signed_staged_polls_and_socket_replay(self):
        frames = landing.host_frames(SHORT)
        p = landing.Pilot()
        commands = {t: p.command(t, f) for t, f in frames.items()}
        sent = sends(SHORT)
        for seat in (1, 3, 4):
            observed = landing.peer_check(SHORT/f"p{seat}.log", seat, frames, [OWNERS], commands)
            self.assertEqual(observed, {k: v for k, v in sent.items() if k[0] == seat})
        report = {"release": len(frames)+1}
        landing.delivery(SHORT, frames, [OWNERS], sent, report)
        self.assertEqual(len(report["last_sequences"]), 4)
        wrong = dict(sent)
        wrong[1, 1, int(frames[42]["SAMPLES"][1])] = (16, 39)
        with self.assertRaisesRegex(ValueError, "RECV"):
            landing.delivery(SHORT, frames, [OWNERS], wrong, report)
        frames[42]["SAMPLES"][4:6] = ["3", "1"]
        with self.assertRaisesRegex(ValueError, "P3 sample"):
            landing.delivery(SHORT, frames, [OWNERS], sent, report)

    @unittest.skipUnless(RESUME.exists(), "Archived reserved reconnect not installed")
    def test_actual_reserved_disconnect_rearm_and_long_neutral_poll(self):
        # A shell capture exercises the same relay, not Ski_60 progression.
        frames = landing.host_frames(RESUME)
        epochs = [OWNERS, (0, 2, 3, 4), (5, 2, 3, 4)]
        report = dict(release=len(frames)+1, failover=38, rejoin=71)
        sent = sends(RESUME)
        landing.delivery(RESUME, frames, epochs, sent, report)
        self.assertIn("P1/5", report["last_sequences"])
        frames[80]["SAMPLES"][0] = "1"
        with self.assertRaisesRegex(ValueError, "P1 sample"):
            landing.delivery(RESUME, frames, epochs, sent, report)


class ArchivedNegatives(unittest.TestCase):
    @unittest.skipUnless(FALL.exists(), "Archived I11 fall not installed")
    def test_i11_before_death_is_not_success(self):
        report = landing.inspect(FALL)
        self.assertFalse(report["passed"])
        self.assertEqual(report["skier_edges"][-1], (813, 4, 11))
        self.assertEqual(report["swaps"][-1], (814, 36, 2, -1))
        self.assertIn("I14", report["errors"]["native"])
        self.assertIn("LEASE", report["errors"]["ownership"])

    @unittest.skipUnless(LOSS.exists(), "Archived owned ski wipe not installed")
    def test_delayed_loss_and_remount_are_rejected(self):
        report = landing.inspect(LOSS)
        self.assertFalse(report["passed"])
        self.assertIn("visit", report["errors"])
        self.assertIn((1486, 37, 2, "SKI_LOSS_CALLBACK"), report["rejected_callbacks"])
        self.assertEqual(report["life"][-2:], [(1486, "15"), (1576, "0")])


if __name__ == "__main__":
    unittest.main()
