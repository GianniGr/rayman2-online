"""Offline only: python -B -m unittest qa.test_ski_entry"""
import asyncio
import io
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock

from qa import ski_entry as entry, ski_ride as ride


R15 = entry.ROOT/"buildlogs/evidence/ski-ride-x5rqc13z"
R20 = entry.ROOT/"buildlogs/evidence/ski-entry-uqwllq7o"
R20_NET = entry.ROOT/"buildlogs/evidence/ski-entry-oq09zq5k"
R21 = entry.ROOT/"buildlogs/evidence/ski-entry-ar2jdhqb"
R21_NET = entry.ROOT/"buildlogs/evidence/ski-entry-megmdopu"
R21_DOCK = entry.ROOT/"buildlogs/evidence/ski-entry-0tyjrnx0"
R22 = entry.ROOT/"buildlogs/evidence/ski-entry-oq8yxqkv"
BANK = (8.8, -18.3, -27.75)


def frame(point=BANK, *, clip=2, held=0, awake=False, scene=0, yaw=1):
    snake = f"21,serpent_ski,MIC_NewSerpentS,{14 if awake else 8},0,0,8.92946,-28.4749,-28.8467"
    cage = "54,Cage,ARG_CageLums,142,2,0,8.71073,-32.0649,-27.0276"
    return dict(SCENE=[str(int(scene))], EGATE=["0"], STATE=[*map(str, point), "1", "0", "0", "0"],
                EXTRA=["12"]+["0"]*10, WORLD=["12", "12", "2", "0", snake, cage],
                KEYS=[str(held), "0", "0", "0", str(yaw), "1", "1", "1", str(clip << 16),
                      "0", "0", "0"], VEHICLE=["0"]*19, OWNERS=["1", "2", "3", "4"],
                SAMPLES=["1", "5", "2", "5", "3", "5", "4", "5"])


def playback(held=0):
    f = frame(held=held, clip=105)
    f["WORLD"][5] = "54,Cage,ARG_CageLums,46,0,0,8.71073,-32.0649,-27.0276"
    f["WORLD"].extend(["55,Gen_Cinematique,Old_thx,46,0,0,3,-23,-28",
                       "58,Gen_Cinematique,THX_BlaBla,46,0,0,3,-23,-28"])
    return f


class Controls(unittest.TestCase):
    def test_r15_south_lip_and_recovery(self):
        pilot = entry.Approach()
        spawn = frame((-65.317, 7.246, -23.296), clip=125)
        self.assertEqual(pilot.command(183, spawn), ((6, 0, 0, 0), ride.HEADING))
        landing = frame((-56.445, 11.399, -23.224), clip=215)
        self.assertFalse(pilot.command(222, landing)[0][0] & entry.UP)
        lip = frame((-54.96, 10.43, -23.48))
        self.assertEqual(pilot.command(231, lip)[0][0], ride.LEFT | entry.DOWN)
        hang = frame((-52.97, 9.68, -25.41), clip=19)
        self.assertEqual(pilot.command(285, hang)[0][0], entry.DOWN)
        self.assertNotIn("lip", pilot.reached)

    def test_revision_two_jump_release_hover_and_wall_camera_reversal(self):
        pilot = entry.Approach(revision=2)
        lip = frame((-36, 8.4, -26))
        self.assertTrue(pilot.command(300, lip)[0][0] & ride.JUMP)
        air = frame((-32, 6, -23), held=ride.JUMP, clip=6)
        pilot.command(303, air)
        self.assertFalse(pilot.command(321, air)[0][0] & ride.JUMP)
        self.assertFalse(pilot.command(339, air)[0][0] & ride.JUMP)
        air["KEYS"][0] = "0"
        self.assertFalse(pilot.command(342, air)[0][0] & ride.JUMP)
        self.assertTrue(pilot.command(345, air)[0][0] & ride.JUMP)
        turn = frame((-29, 2.6, -24), held=ride.JUMP, clip=22)
        self.assertEqual(pilot.command(384, turn)[0][0], entry.UP | ride.JUMP)
        net = frame((-28, .5, -26.2), held=ride.JUMP, clip=22)
        self.assertEqual(pilot.command(414, net)[0][0], entry.UP | ride.RIGHT | ride.JUMP)
        self.assertEqual(pilot.command(429, frame((-28, -.4, -26.5), clip=30))[0][0],
                         ride.RIGHT | entry.UP)
        pilot.command(432, frame((-28, -.4, -22), clip=31, held=ride.RIGHT))
        self.assertEqual(pilot.command(444, frame((-28.5, -.4, -22), clip=36,
                                                 held=ride.RIGHT))[0][0], ride.LEFT)
        self.assertNotIn("bend", pilot.reached)

    def test_net_measures_only_echoed_side_and_handles_stall_and_reversal(self):
        pilot = entry.Approach()
        pilot.reached["lip"] = 100

        def move(t, x, z, held, clip=31):
            return pilot.command(t, frame((x, .1, z), clip=clip, held=held))[0][0]

        self.assertEqual(move(200, -28, -27.9, ride.JUMP | 9), entry.UP)
        self.assertEqual(move(235, -28.2, -24.46, 1), entry.UP)
        self.assertEqual(move(236, -28.2, -24.36, 1, 0), ride.LEFT)
        self.assertEqual(move(237, -28.2, -24.36, 1, 0), 0)
        for t in range(238, 268):
            self.assertEqual(move(t, -28.2, -24.5, 9), ride.LEFT)
        for t in range(268, 292):
            self.assertEqual(move(t, -28.2, -24.5, ride.LEFT, 36), ride.LEFT)
        self.assertEqual(move(292, -28.2, -24.5, ride.LEFT), ride.RIGHT)
        self.assertEqual(move(293, -28.2, -24.5, ride.LEFT), ride.RIGHT)
        for t in range(294, 325):
            self.assertEqual(move(t, -28.2+(t-294)*.07, -24.5, ride.RIGHT), ride.RIGHT)
        self.assertEqual(move(335, -26.6, -24.5, ride.RIGHT), ride.LEFT)
        self.assertNotIn("bend", pilot.reached)

    def test_hover_tracks_descent_after_echo_not_clip_or_absolute_time(self):
        pilot = entry.Approach()
        pilot.reached.update(lip=700, jump=702)

        def jump(t, z, held=5):
            return bool(pilot.command(t, frame((-33, 6, z), clip=81, held=held))[0][0] & ride.JUMP)

        self.assertFalse(jump(727, -21.62, 21))
        self.assertFalse(jump(728, -21.71, 21))  # release not yet echoed
        self.assertFalse(jump(729, -21.75))
        self.assertTrue(jump(730, -21.82))
        self.assertTrue(jump(732, -21.83))  # next send, even if dz eased
        self.assertTrue(jump(735, -22.03, 21))
        self.assertEqual((pilot.reached["release"], pilot.reached["hover"]), (729, 730))
        self.assertFalse(jump(857, -30, 21))

    def test_vertical_stall_cannot_lock_out_side_or_promote_blend_to_bend(self):
        pilot = entry.Approach()
        pilot.reached["lip"] = 100
        low = frame((-28, 0, -24.7), clip=31, held=entry.UP)
        self.assertEqual(pilot.command(210, low)[0][0], entry.UP)
        self.assertEqual(pilot.command(225, low)[0][0], ride.LEFT)
        corner = (-6.4, -17.8, -24.5)
        pilot.command(540, frame(corner, clip=38, held=ride.LEFT))
        self.assertNotIn("bend", pilot.reached)
        pilot.command(541, frame(corner, clip=33, held=ride.LEFT))
        self.assertEqual(pilot.reached["bend"], 541)
        far = frame((4.7, -11.1, -24.3), clip=33, held=ride.LEFT)
        self.assertEqual(pilot.command(690, far)[0][0], entry.UP)
        self.assertNotIn("detach", pilot.reached)

    def test_revision_four_wall_jump_survives_blend_and_hover_waits_for_applied_release(self):
        pilot = entry.Approach(revision=4)
        pilot.reached.update(lip=100, wall=180, bend=540)
        launch = (5.4, -10.6, -23.1)
        pilot.command(700, frame(launch, clip=39))
        self.assertNotIn("detach", pilot.reached)
        for t, clip in ((701, 33), (702, 36), (705, 0)):
            self.assertEqual(pilot.command(t, frame(launch, clip=clip))[0][0],
                             ride.JUMP | entry.DOWN | ride.LEFT)
        applied = frame((5.6, -10.5, -22.9), clip=4, held=ride.JUMP)
        self.assertEqual(pilot.command(707, applied)[0][0], ride.JUMP | entry.DOWN)
        self.assertTrue(pilot.command(723, applied)[0][0] & ride.JUMP)
        self.assertFalse(pilot.command(724, applied)[0][0] & ride.JUMP)
        self.assertFalse(pilot.command(743, applied)[0][0] & ride.JUMP)
        clear = frame((9.4, -6.9, -18.2), clip=6)
        self.assertEqual(pilot.command(744, clear)[0][0], ride.JUMP | ride.LEFT)
        turn = frame((12.1, -7, -19), clip=21, held=ride.JUMP)
        self.assertEqual(pilot.command(780, turn)[0][0], ride.JUMP | entry.UP)
        above = frame((13.5, -14.1, -25), clip=22, held=ride.JUMP)
        self.assertEqual(pilot.command(855, above)[0], ride.IDLE)
        self.assertNotIn("dock", pilot.reached)
        land = frame((13.5, -14.1, -27.75))
        pilot.command(897, land)
        pilot.command(898, land)
        self.assertEqual(pilot.reached["dock"], 898)

    def test_dock_arc_holds_through_empty_pose_and_releases_once_inside(self):
        pilot = entry.Approach()
        pilot.reached.update(lip=90, wall=180, bend=540, detach=701, wall_jump=704, wall_release=724)

        def move(t, x, y, z, clip=22):
            return pilot.command(t, frame((x, y, z), clip=clip, held=20))[0][0]

        self.assertEqual(move(739, 5.9, -7.5, -18), 6)
        self.assertEqual(move(740, 5.9, -7.4, -18), 22)
        self.assertEqual(move(775, 8.2, -6.5, -19), 20)
        self.assertEqual(move(782, 8.8, -6.4, -19), 21)
        self.assertEqual(move(785, 8.9, -6.8, -19, 0), 21)
        self.assertEqual(move(835, 12, -8, -22), 17)
        self.assertEqual(move(885, 13.2, -11, -25, 0), 17)  # age >180
        self.assertEqual(move(898, 13.3, -12.7, -26.4), 17)  # within old radius
        self.assertFalse(move(910, 13.4, -13.0, -27) & ride.JUMP)
        self.assertFalse(move(913, 13.4, -12.8, -27.2) & ride.JUMP)
        move(920, 13.4, -14, -27.75, 0)
        move(921, 13.4, -14, -27.75, 0)
        self.assertNotIn("dock", pilot.reached)
        idle = frame((13.4, -14, -27.75), clip=0)
        idle["KEYS"][8] = "1"  # idle animation, first frame
        self.assertEqual(pilot.command(922, idle)[0], ride.IDLE)
        self.assertEqual(pilot.reached["dock"], 922)

    def test_r20_launch_is_too_far_north(self):
        old, new = entry.Approach(revision=1), entry.Approach()
        for t, point in ((330, (-40.134, 11.708, -25.162)), (357, (-35.956, 10.852, -25.757))):
            before, after = [p.command(t, frame(point))[0][0] for p in (old, new)]
            self.assertEqual((before, after), (ride.LEFT, ride.LEFT | entry.UP) if t == 330
                             else (ride.LEFT | entry.UP | ride.JUMP, entry.UP))
        self.assertNotIn("lip", new.reached)

    def test_east_run_turns_on_position_and_absorbs_a_small_late_overshoot(self):
        # Move the r22 prefix to another heartbeat. Continue at the last
        # measured east velocity rather than replaying the old turn.
        pilot = entry.Approach()
        for i in range(10):
            point = (-43.11460+i*.17393, 12.95469-i*.01096, -24.74224-i*.02302)
            keys, heading = pilot.command(600+i, frame(point, held=ride.LEFT))
            if i % 3 == 0:
                self.assertEqual(keys, (4 if i < 6 else 5, 0, 0, 0))
                self.assertEqual(heading, ride.HEADING)
        # Just inside the rim band: keep the diagonal, but still recover
        # a genuinely northward approach and wait for a ground pose.
        for point, clip, mask in (((-37.1, 10.1, -25.6), 2, 1),
                                  ((-37.1, 9.84, -25.6), 2, 5),
                                  ((-36.1, 8.6, -25.8), 81, 0),
                                  ((-36.0, 8.5, -25.9), 2, 21)):
            self.assertEqual(pilot.command(651, frame(point, held=5, clip=clip))[0][0], mask)
        self.assertNotIn("jump", pilot.reached)  # send is not an applied jump

    def test_distinct_stationary_shots_and_release_during_swap(self):
        pilot = entry.Approach()
        pilot.reached["dock"] = 20
        self.assertEqual(pilot.command(21, frame(yaw=16385))[0][0], entry.UP)
        for t in range(22, 30):
            self.assertEqual(pilot.command(t, frame())[0], ride.IDLE)
        self.assertEqual(pilot.command(30, frame())[0][0], ride.FIRE)
        self.assertEqual(pilot.command(33, frame(scene=1)), (ride.IDLE, 0))
        for t in range(34, 52):
            low = frame((8.8, -18.3, -27.9), awake=True)
            self.assertEqual(pilot.command(t, low)[0], ride.IDLE)
        for t in range(52, 63):
            pilot.command(t, frame(awake=True))
        self.assertEqual(pilot.command(63, frame(awake=True))[0][0], ride.FIRE)
        self.assertEqual(pilot.reached["fire_21"], 63)
        pending = frame(awake=True)
        del pending["VEHICLE"]
        self.assertEqual(pilot.command(64, pending), (ride.IDLE, 0))
        pending["VEHICLE"] = ["27", "14", "18", "2"]
        self.assertEqual(pilot.command(65, pending), (ride.IDLE, 0))
        self.assertEqual(pilot.pulse, 69)

    def test_socket_waits_for_world_and_passes_keys_and_egate(self):
        writer = Mock(drain=AsyncMock())
        lines = []
        for t, clip in ((12, 19), (15, 2)):
            sample = frame((-52.97, 9.68, -25.41), clip=clip)
            sample["EGATE"] = [str(int(t == 15))]
            for kind in ("KEYS", "SCENE", "EGATE", "VEHICLE", "STATE", "WORLD"):
                lines.append(f"{kind} {t} {' '.join(sample[kind])}\n".encode())
        peer = SimpleNamespace(slot=1, seq=0, writer=writer,
                               reader=Mock(readline=AsyncMock(side_effect=lines+[b""])))
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp)/"one.trace.ai").touch()
            asyncio.run(entry.stream(peer, Path(tmp), 30, entry.PROFILE, "neutral"))
        self.assertEqual([call.args[0] for call in writer.write.call_args_list],
                          [ride.SUBSCRIBE, b"INPUTT 1 0 0\n", b"INPUTT 2 2 12 16385\n", b"INPUTT 3 0 15\n"])

    def test_caption_cursor_ignores_future_partial_and_unrelated_reads(self):
        wait = b"Ski_10 90 58 1 eCond_PressedBut 0\r\n"
        log = io.BytesIO(wait.replace(b"58", b"55")+wait.replace(b"58 1", b"58 2")+
                         wait+wait.replace(b"90", b"91").replace(b"But 0", b"But 1")+
                         wait.replace(b"90", b"96")[:-2])
        waiting = set()
        entry.read_prompts(log, 89, waiting)
        self.assertFalse(waiting)
        entry.read_prompts(log, 96, waiting)
        self.assertEqual(waiting, {90})
        pos = log.tell()
        log.seek(0, 2)
        log.write(b"\r\n")
        log.seek(pos)
        entry.read_prompts(log, 96, waiting)
        self.assertEqual(waiting, {90, 96})

    def test_only_current_speaker_wait_with_frozen_hero_can_request_space(self):
        pilot = entry.Approach(waiting={90})
        pilot.reached.update(dock=30, fire_54=51)
        self.assertEqual(pilot.command(89, playback())[0], ride.IDLE)
        self.assertEqual(pilot.command(90, playback())[0], (32, 0, 0, 0))
        self.assertEqual(pilot.command(91, playback(32))[0], ride.IDLE)
        for field, index, value in (("EGATE", 0, "1"), ("SCENE", 0, "1"), ("WORLD", 0, "0"),
                                    ("WORLD", 4, frame(awake=True)["WORLD"][4]),
                                    ("WORLD", 5, frame()["WORLD"][5]), ("WORLD", 7, "58,X,Y,46"),
                                    ("KEYS", 8, "0")):
            f = playback()
            f[field][index] = value
            self.assertEqual(pilot.command(90, f)[0], ride.IDLE)
        self.assertIn("58", entry.WATCH.split(","))
        self.assertLessEqual(len(entry.WATCH.split(",")), 8)


class Evidence(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)

    def test_native_clock_and_original_neutral_window_both_required(self):
        frames, relay, native = {}, [], []
        sent = {i: {} for i in ride.SEATS}
        for t in range(1, 37):
            source = (t-1)//3*3
            n = source//3+1
            f = frames[t] = frame()
            f.update(LIFE=["0"]*5, SAMPLES=[])
            if t == source+1:
                status = "OK" if source else "STALE"
                for i in ride.SEATS:
                    sent[i][n] = 0, source
                    stamp = source*100+i*2
                    relay.extend([f"RECV {stamp} {i} {i} {n} 0 {source} {source} {status}",
                                  f"COMMIT {stamp+1} {i} {i} {n} 0 {source} {i if source else 0} {status}"])
            for i in ride.SEATS:
                f["SAMPLES"].extend([str(i), str(n)] if source and (i == 1 or t <= 6) else ["0", "0"])
                if t == i == 1:
                    continue
                age = t-source-1-int(i == 1 and not source)
                native.append(f"POLL {100*t-10+i} {i} {n} {i if source else 0} 0 {age} OK 0")
            native.append(f"FRAME {100*t} {t}")
        files = {"relay": "\n".join(relay)+"\n", "native": "\n".join(native)+"\n"}

        def replay(**edits):
            for name, text in {**files, **edits}.items():
                (self.path/(name+".input.log")).write_text(text)
            report = dict(pulse=9, start=6)
            entry.clocked_delivery(self.path, frames, sent, report, "neutral", verify=ride.delivery)
            return report

        self.assertEqual(replay()["held"], (10, 24))
        with self.assertRaisesRegex(ValueError, "native age"):
            replay(native=files["native"].replace("393 3 2 3 0 0", "393 3 2 3 0 1"))
        with self.assertRaisesRegex(ValueError, "disagrees"):
            replay(native=files["native"].replace("693 3 3 3 0 0", "693 3 2 3 0 3"))
        with self.assertRaisesRegex(ValueError, "Unbound"):
            replay(relay=files["relay"].replace("RECV 302", "RECV 298").replace("COMMIT 303", "COMMIT 299"))
        with self.assertRaisesRegex(ValueError, "owner"):
            replay(relay=files["relay"].replace("COMMIT 307 3 3", "COMMIT 307 3 9"))
        frames[5]["SAMPLES"][4:6] = ["0", "0"]
        with self.assertRaisesRegex(ValueError, "Wrong P3 reply"):
            replay()

    @unittest.skipUnless((R15/"route.json").exists(), "archived run unavailable")
    def test_legacy_replay_attributes_failure_before_any_shot(self):
        old = ride.Approach
        result = entry.inspect(R15)
        self.assertIs(old, ride.Approach)
        self.assertFalse(result["passed"])
        self.assertFalse(any(k.startswith("neutral/p") and k[-1].isdigit() for k in result["errors"]))
        arm = result["arms"]["neutral"]
        stats = arm["entry"]
        self.assertEqual((stats["hang"], stats["last_motion"], stats["stationary_tail"]), (246, 246, 1650))
        self.assertEqual((stats["fire_ticks"], stats["active_serpent"]), (0, None))
        self.assertEqual(arm["serpent_edges"], [(1, 1, 3)])
        self.assertAlmostEqual(arm["closest"][0], 72.797, places=3)

    @unittest.skipUnless((R20/"route.json").exists(), "archived run unavailable")
    def test_revision_one_replays_original_inputs_and_reports_missed_net(self):
        result = entry.inspect(R20)
        self.assertFalse(result["passed"])
        self.assertFalse(any(f"neutral/p{i}" in result["errors"] for i in ride.SEATS))
        self.assertEqual(result["errors"]["neutral/delivery"], "No complete mounted challenge window")
        self.assertIn("Missed first climb", result["errors"]["neutral/entry"])
        stats = result["arms"]["neutral"]["entry"]
        self.assertEqual(stats["reached"], dict(bridge=233, lip=357, jump=358, release=376))
        leap = stats["crossing"]
        self.assertEqual((leap["repress"], leap["piranha_near"], leap["hp_loss"]), (395, 529, 534))
        self.assertEqual(leap["below_foot"]["tick"], 501)
        self.assertAlmostEqual(leap["below_foot"]["plane_gap"], 2.562, places=3)
        self.assertEqual(stats["glide_edges"], [395])
        self.assertEqual((stats["grab_edges"], stats["fire_ticks"], stats["activate"]), ([], 0, []))

    @unittest.skipUnless((R20_NET/"route.json").exists(), "archived run unavailable")
    def test_revision_two_grab_stalls_at_near_post_before_first_side_only_input(self):
        result = entry.inspect(R20_NET)
        self.assertFalse(result["passed"])
        self.assertFalse(any(f"neutral/p{i}" in result["errors"] for i in ride.SEATS))
        self.assertEqual(result["errors"]["neutral/delivery"], "No complete mounted challenge window")
        self.assertIn("no eastward progress", result["errors"]["neutral/entry"])
        stats = result["arms"]["neutral"]["entry"]
        self.assertEqual(stats["reached"], dict(bridge=233, lip=359, jump=362, release=382, wall=476))
        self.assertEqual(stats["glide_edges"], [406])
        self.assertEqual(stats["grab_edges"], [(474, 0, 28), (474, 1, 9)])
        self.assertEqual((stats["last_motion"], stats["stationary_tail"]), (535, 3065))
        climb = stats["climb"]
        self.assertAlmostEqual(climb["peak_z"], -22.765358)
        self.assertEqual((climb["east"], climb["side_before"], climb["side_after"]), (0, 0, 0))
        self.assertEqual((stats["wall_launch_edges"], stats["fire_ticks"], stats["activate"]), ([], 0, []))

        old, new = entry.Approach(revision=2), entry.Approach(revision=3)
        frames = entry.host_frames(R20_NET/"neutral")
        changed = []
        for t in range(1, 537):
            a, b = old.command(t, frames[t]), new.command(t, frames[t])
            if t % 3 == 0 and a != b:
                changed.append((t, a[0][0], b[0][0]))
        self.assertEqual(changed[0], (477, 9, entry.UP))
        self.assertIn((513, 0, ride.LEFT), changed)
        self.assertEqual(changed[-1], (534, 9, ride.LEFT))
        self.assertNotIn("bend", new.reached)
        self.assertEqual(stats["climb_probes"], [(474, 0)])

    @unittest.skipUnless((R21/"route.json").exists(), "archived run unavailable")
    def test_revision_three_null_probes_and_bound_but_late_guest_reads(self):
        delivery = ride.delivery
        result = entry.inspect(R21)
        self.assertIs(ride.delivery, delivery)
        self.assertFalse(result["passed"])
        self.assertFalse(any(f"neutral/p{i}" in result["errors"] for i in ride.SEATS))
        self.assertIn("Missed first climb", result["errors"]["neutral/entry"])
        self.assertIn("Unbound P3 poll at 4243", result["errors"]["neutral/delivery"])
        arm = result["arms"]["neutral"]
        stats = arm["entry"]
        self.assertEqual(stats["revision"], 3)
        self.assertEqual(stats["reached"], dict(bridge=233, lip=360, jump=361, release=380))
        leap = stats["crossing"]
        self.assertEqual((leap["apex"], leap["repress"], leap["hp_loss"]), (385, 406, 494))
        self.assertEqual(stats["climb_probes"], [(t, 1) for t in (475, 476, 479, 488, 489)])
        self.assertEqual((stats["glide_edges"], stats["grab_edges"], stats["fire_ticks"]), ([406], [], 0))
        self.assertEqual(arm["input_clock"], dict(bound=True, max_trip=10, max_committed=9, max_age=7,
                         over_nine=[dict(tick=4243, seat=i, sequence=1501, source=4233,
                                         receive=4234, commit=4234, age=6) for i in (3, 4)]))

    @unittest.skipUnless(all((p/"route.json").exists() for p in (R20_NET, R21)), "archives unavailable")
    def test_two_measured_crests_change_first_hover_send_before_fast_fall(self):
        for folder, revision, request in ((R20_NET, 2, 393), (R21, 3, 391)):
            frames = entry.host_frames(folder/"neutral")
            old, new = entry.Approach(revision=revision), entry.Approach()
            for t in range(1, 394):
                a, b = old.command(t, frames[t]), new.command(t, frames[t])
                if t % 3 == 0 and t < 393:
                    self.assertEqual(a, b)
            self.assertEqual((a[0][0], b[0][0]), (5, 21))
            self.assertEqual(new.reached["hover"], request)
            self.assertNotIn("wall", new.reached)

    @unittest.skipUnless((R21_NET/"route.json").exists(), "archived run unavailable")
    def test_revision_four_traverses_net_then_cancels_glide_north_of_dock(self):
        result = entry.inspect(R21_NET)
        self.assertFalse(result["passed"])
        self.assertFalse(any(f"neutral/p{i}" in result["errors"] for i in ride.SEATS))
        self.assertEqual(result["errors"]["neutral/entry"], "Entry stopped before dock")
        self.assertIn("Unbound P1 poll at 4258", result["errors"]["neutral/delivery"])
        arm = result["arms"]["neutral"]
        clock = arm["input_clock"]
        self.assertTrue(clock["bound"])
        self.assertEqual((clock["max_trip"], clock["max_committed"], clock["max_age"]), (12, 12, 10))
        self.assertEqual([(r["tick"], r["seat"]) for r in clock["over_nine"]],
                         [(t, i) for t in range(4258, 4262) for i in ride.SEATS])
        stats = arm["entry"]
        self.assertEqual((stats["revision"], stats["climb_probes"], stats["glide_edges"]),
                         (4, [(485, 0)], [395, 1036]))
        self.assertEqual(stats["reached"], dict(bridge=233, lip=360, jump=361, release=380,
                         hover=391, wall=509, lane=525, bend=815, loft=958, detach=995,
                         wall_jump=998, wall_release=1018))
        self.assertEqual(stats["wall_launch_edges"], [(998, 0), (998, 1)])
        self.assertEqual(stats["glide_exits"], [485, 1170])
        self.assertEqual((stats["climb"]["side_before"], stats["climb"]["side_after"]), (262, 128))
        flight = stats["dock_flight"]
        self.assertEqual((flight["repress"], flight["south"], flight["release"], flight["retap"],
                          flight["deck_height"]["tick"], flight["hp_loss"]),
                         (1036, 1118, 1167, 1170, 1189, 1202))
        self.assertNotIn("diagonal", flight)
        self.assertAlmostEqual(flight["deck_height"]["point"][1], -9.95986, places=5)

        frames = entry.host_frames(R21_NET/"neutral")
        old, new = entry.Approach(revision=4), entry.Approach()
        for t in range(1, 1190):
            a, b = old.command(t, frames[t]), new.command(t, frames[t])
            if t < 1071 and t % 3 == 0:
                self.assertEqual(a, b)
            if t in (1071, 1164, 1179):
                self.assertEqual((a[0][0], b[0][0]), (20, 21) if t == 1071 else (1, 17))
        self.assertNotIn("dock", new.reached)
        self.assertNotIn("over_deck", new.reached)
        self.assertEqual(new.reached["glide_end"], 1189)
        self.assertFalse(new.command(1907, frames[1907])[0][0] & ride.JUMP)

    @unittest.skipUnless((R21_DOCK/"route.json").exists(), "archived run unavailable")
    def test_revision_five_dock_break_and_unanswered_sixth_page(self):
        result = entry.inspect(R21_DOCK)
        self.assertFalse(result["passed"])
        self.assertFalse(any(f"neutral/p{i}" in result["errors"] for i in ride.SEATS))
        self.assertEqual(result["errors"]["neutral/entry"], "Missing cage scene -> #56 activation -> #21 gate")
        self.assertEqual(result["errors"]["neutral/delivery"], "No complete mounted challenge window")
        arm = result["arms"]["neutral"]
        self.assertEqual(arm["input_clock"], dict(bound=True, max_trip=6, max_committed=5,
                                                  max_age=4, over_nine=[]))
        stats = arm["entry"]
        self.assertEqual((stats["revision"], stats["climb_probes"], stats["glide_edges"]),
                         (5, [(482, 0)], [398, 1027]))
        self.assertEqual([stats["reached"][key] for key in ("wall_jump", "over_deck", "dock", "fire_54")],
                         [989, 1191, 1204, 1278])
        self.assertEqual(stats["colliders"], [(1315, 54, 3), (1417, 54, 3)])
        self.assertEqual(stats["cage"], dict(fire=1387, launch=1392, release=1414, hit=1417, serial=4))
        scene = stats["dialogue"]
        self.assertEqual((scene["cage_bit"], scene["opened"], scene["ended"]), (1418, [1419], []))
        self.assertEqual(scene["speaker"][-1], (2680, 2, 3))
        self.assertEqual((scene["first_blocked"], scene["last_blocked"], scene["blocked_ticks"]),
                         (2744, 3600, 857))
        self.assertEqual((scene["first_poll"], scene["answers"], stats["activate"]), (None, [], []))
        # Rev5 did not watch #58. The old recording alone must never elicit an answer.
        path = R21_DOCK/"neutral"
        frames = entry.host_frames(path)
        old, new = entry.Approach(revision=5), entry.Approach(revision=6, waiting=entry.prompt_ticks(path))
        for t, f in frames.items():
            self.assertEqual(old.command(t, f), new.command(t, f))
        events = [r for r in entry.rows(path/"shot.log") if r[:2] == ["SHOT", entry.MAP]]
        first = entry.shot(frames, events, entry.trajectories(path), 54, 1278, 1315)
        self.assertEqual(first, dict(fire=1287, launch=1292, release=1314, hit=1315, serial=3))

    @unittest.skipUnless((R22/"route.json").exists(), "archived run unavailable")
    def test_revision_six_lip_deflection_and_five_null_material_probes(self):
        result = entry.inspect(R22)
        self.assertFalse(result["passed"])
        self.assertFalse(any(f"neutral/p{i}" in result["errors"] for i in ride.SEATS))
        self.assertIn("Missed first climb", result["errors"]["neutral/entry"])
        self.assertEqual(result["errors"]["neutral/delivery"], "No complete mounted challenge window")
        arm = result["arms"]["neutral"]
        self.assertEqual(arm["input_clock"], dict(bound=True, max_trip=8, max_committed=7,
                                                  max_age=6, over_nine=[]))
        stats = arm["entry"]
        self.assertEqual(stats["revision"], 6)
        self.assertEqual(stats["reached"], dict(bridge=233, lip=369, jump=370, release=388, hover=401))
        self.assertEqual((stats["glide_edges"], stats["glide_exits"]), ([403], [517]))
        self.assertEqual(stats["climb_probes"], [(t, 1) for t in (505, 514, 515, 516, 517)])
        self.assertEqual((stats["crossing"]["below_foot"]["tick"], stats["crossing"]["hp_loss"]),
                         (488, 522))
        self.assertEqual((stats["grab_edges"], stats["colliders"], stats["activate"]), ([], [], []))
        self.assertEqual((arm["serpent_edges"], arm["skier_edges"]), ([(1, 1, 3)], []))
        path = R22/"neutral"
        self.assertEqual(entry.prompt_ticks(path), set())
        frames = entry.host_frames(path)
        self.assertAlmostEqual(entry.pose(frames[373])[0][1]-entry.pose(frames[372])[0][1], .5016, places=4)
        old, new = entry.Approach(revision=6), entry.Approach()
        for t in range(1, 310):
            a, b = old.command(t, frames[t]), new.command(t, frames[t])
            if t % 3 == 0 and t < 309:
                self.assertEqual(a, b)
        self.assertEqual((a[0][0], b[0][0]), (5, 4))

    @unittest.skipUnless((R21_DOCK/"route.json").exists(), "archived run unavailable")
    def test_p1_stream_answers_only_a_synthetic_native_prompt_on_the_recorded_prefix(self):
        # Replay the socket, not a game. No speaker polls were recorded in rev5.
        # Synthetic lines exist only in this test's temporary file.
        path = R21_DOCK/"neutral"
        log = self.path/"fixture.trace.ai"
        log.write_text("Ski_10 2736 58 1 eCond_PressedBut 0\n"
                       "Ski_10 2737 58 1 eCond_PressedBut 0\n"
                       "Ski_10 2738 58 1 eCond_PressedBut 1\n")
        source = (path/"p1.log").read_bytes().splitlines(keepends=True)
        expected = {int(r[3]): int(r[2]) for r in map(bytes.split, source) if r[0] == b"INPUTT"}
        lines = iter(r for r in source if not r.startswith((b"ID ", b"INPUTT ")))

        async def receive():
            return next(lines, b"")

        writer = Mock(drain=AsyncMock())
        peer = SimpleNamespace(slot=1, seq=0, writer=writer, reader=SimpleNamespace(readline=receive))
        asyncio.run(entry.stream(peer, self.path, 3600, entry.PROFILE, "neutral"))
        actual = [call.args[0].split() for call in writer.write.call_args_list[1:]]
        self.assertEqual([int(row[3]) for row in actual], list(range(0, 3600, 3)))
        self.assertEqual([(int(r[3]), int(r[2])) for r in actual if expected[int(r[3])] != int(r[2])],
                         [(2736, 32)])
        self.assertEqual(entry.prompt_ticks(self.path), {2736, 2737})

    def test_wrong_profile_or_revision_fails_closed(self):
        for level, revision in (("Ski_60", 1), ("Ski_10", entry.REVISION+1), ("Ski_10", True)):
            (self.path/"route.json").write_text(json.dumps(dict(level=level, test="smoke",
                                                               entry_revision=revision)))
            with self.assertRaisesRegex(ValueError, "route"):
                entry.audit(self.path)

    def journals(self):
        # Two separate native recipients. Reuse pool slot 3 with distinct
        # projectile serials; the pool's own serial numbers are unrelated.
        (self.path/"one.trace").write_text("""VISIT 1 Ski_10
EDGE 1 Ski_10 55 23 31 0 1 6
EDGE 1 Ski_10 54 18 22 0 1 2
EDGE 1 Ski_10 54 18 22 0 2 6
EDGE 1 Ski_10 56 24 32 0 1 2
EDGE 24 Ski_10 1 0 0 0 37 25
EDGE 24 Ski_10 1 0 0 1 4 16
EDGE 67 Ski_10 1 0 0 0 27 5
EDGE 68 Ski_10 1 0 0 0 5 28
EDGE 68 Ski_10 1 0 0 1 3 9
EDGE 93 Ski_10 1 0 0 0 28 25
EDGE 93 Ski_10 1 0 0 1 9 16
EDGE 130 Ski_10 1 0 0 0 3 5
EDGE 145 Ski_10 54 18 22 0 6 2
EDGE 146 Ski_10 1 0 0 0 5 3
EDGE 185 Ski_10 54 18 22 0 2 3
EDGE 186 Ski_10 55 23 31 0 6 3
""")
        (self.path/"one.trace.ai").write_text("""Ski_10 1 56 1 eProc_DesactivateObject -1
Ski_10 68 1 1 eFunc_GetCollisionPointMaterial -1
Ski_10 68 1 1 eFunc_GetNormalCollideVector2 -1
Ski_10 68 1 1 eCond_IsNullVector 0
Ski_10 146 83 2 eCond_CollideWithGround 1
Ski_10 146 83 2 eCond_IsInComport 1
Ski_10 146 83 2 eProc_ChangeManyCustomBits -1
Ski_10 185 54 3 eCond_HitByCollider 1
Ski_10 186 55 1 eCond_IsCustomBitSet 1
Ski_10 215 56 1 eProc_ActivateObject -1
Ski_10 255 21 1 eCond_HitByCollider 1
Ski_10 255 21 1 eCond_SeePerso 1
Ski_10 255 21 1 eCond_Et 1
Ski_10 255 21 1 eFunc_GetPersoAbsolutePosition -1
Ski_10 255 21 1 eCond_Greater 1
Ski_10 255 21 1 eFunc_DistanceYToPerso -1
Ski_10 255 21 1 eCond_Greater 1
Ski_10 255 21 1 eCond_Et 1
Ski_10 255 21 1 eProc_ChangeMyComport -1
""")
        shots, pool = [], []
        for launch, end, serial in ((163, 184, 4), (236, 253, 8)):
            shots.extend([f"SHOT Ski_10 {launch} ALLOC 3 {serial} 0 1 1 1 projectiles Alw_Projectile_",
                          f"SHOT Ski_10 {end} RELEASE 3 {serial} 0 1 1 1 _ _"])
            pool.append(f"SPAWN 2 {serial+1} 3 projectiles Alw_Projectile_")
            for t in range(launch, end):
                pool.extend([f"PLACE 2 {serial+1} 0 8.8 {-19-.55*(t-launch)} -27.2", f"FRAME 2 {t}"])
            pool.append(f"RETIRE 2 {serial+1}")
        (self.path/"shot.log").write_text("\n".join(shots)+"\n")
        (self.path/"one.pool.log").write_text("\n".join(pool)+"\n")
        points = [(1, (-65, 7, -23)), (12, (-55, 13, -23)), (23, (-36, 8.4, -26)),
                  (69, (-28, -.45, -26)), (84, (-6, -18, -22)), (92, (5.5, -10, -22)),
                  (129, (7.9, -6, -18)), (137, (12, -8, -21)),
                  (146, (13.5, -14.1, -27.75)), (147, (13.5, -14.1, -27.75)),
                  (151, BANK), (255, BANK)]
        frames = {}
        for (start, a), (stop, b) in zip(points, points[1:]):
            for t in range(start, stop+1):
                pos = tuple(x+(y-x)*(t-start)/(stop-start) for x, y in zip(a, b))
                clip = 32 if 69 <= t <= 92 else 6 if 93 <= t < 130 else 22 if 130 <= t < 146 else 2
                held = (entry.UP if t < 75 else ride.LEFT) if clip == 32 else 0
                if 24 <= t < 41 or 67 <= t < 69 or 93 <= t < 110:
                    held = ride.JUMP
                if 130 <= t < 146:
                    held = 20 if t < 132 else 21 if t < 139 else 17
                if 162 <= t < 166 or 226 <= t < 235:
                    held = ride.FIRE
                frames[t] = frame(pos, clip=clip, held=held, awake=t >= 215, scene=186 <= t < 215)
        return frames

    def proof(self, frames):
        arm = dict(start=255, serpent_edges=[(1, 1, 3), (255, 3, 2)])
        entry.entry(self.path, frames, arm, revision=5)
        return arm["entry"]

    def movie_journals(self):
        """Insert a compact twelve-caption I4 between the two historical shots."""
        frames = self.journals()
        for name in ("shot.log", "one.pool.log", "one.trace.ai"):
            path = self.path/name
            lines = []
            for line in path.read_text().splitlines():
                fields = line.split()
                index = {"SHOT": 2, "FRAME": 2, "Ski_10": 1}.get(fields[0])
                if index and int(fields[index]) >= 215:
                    fields[index] = str(int(fields[index])+150)
                lines.append(" ".join(fields))
            path.write_text("\n".join(lines)+"\n")
        for t in range(255, 214, -1):
            frames[t+150] = frames[t]
        for t in range(186, 365):
            frames[t] = playback()
        path = self.path/"one.trace"
        edges = path.read_text().splitlines()[:-1]
        edges.insert(1, "EDGE 1 Ski_10 58 23 34 0 1 2")
        edges.append("EDGE 187 Ski_10 55 23 31 0 6 4")
        ops = ["Ski_10 186 55 1 eMetaAction_FrozenWait -1", "Ski_10 187 55 1 eMetaAction_FrozenWait -1",
               "Ski_10 187 55 1 eProc_ChangeMyComport -1"]
        for i in range(12):
            t = 192+12*i
            edges.extend([f"EDGE {t} Ski_10 58 23 34 0 2 3", f"EDGE {t+6} Ski_10 58 23 34 0 3 2"])
            if 5 <= i <= 10:
                for u in range(t+1, t+4):
                    frames[u] = playback(32)
                ops.extend([f"Ski_10 {t} 58 1 eCond_PressedBut 0",
                            f"Ski_10 {t+1} 58 1 eCond_PressedBut 1",
                            f"Ski_10 {t+2} 58 2 eProc_ChangeOneCustomBit -1",
                            f"Ski_10 {t+3} 55 3 eCond_IsValidObject 1",
                            f"Ski_10 {t+3} 55 3 eCond_IsCustomBitSet 1",
                            f"Ski_10 {t+3} 55 3 eProc_ChangeOneCustomBit -1"])
        edges.append("EDGE 365 Ski_10 55 23 31 0 4 2")
        path.write_text("\n".join(edges)+"\n")
        ai = self.path/"one.trace.ai"
        ai.write_text(ai.read_text().replace("Ski_10 365", "\n".join(ops)+"\nSki_10 365"))
        return dict(sorted(frames.items()))

    def movie_proof(self, frames, revision=entry.REVISION):
        arm = dict(start=405, serpent_edges=[(1, 1, 3), (405, 3, 2)])
        entry.entry(self.path, frames, arm, revision=revision)
        return arm["entry"]

    def test_rejected_serpent_hit_is_visible_without_start_and_cannot_pass(self):
        frames = self.movie_journals()
        ai = self.path/"one.trace.ai"
        ai.write_text(ai.read_text().split("Ski_10 405")[0] +
                      "Ski_10 397 21 1 eCond_HitByCollider 0\n"
                      "Ski_10 405 21 1 eCond_HitByCollider 1\n"
                      "Ski_10 405 21 1 eCond_SeePerso 0\n")
        arm = dict(serpent_edges=[(1, 1, 3)])
        with self.assertRaisesRegex(ValueError, "post-dialogue #21 gate"):
            entry.entry(self.path, frames, arm)
        gate = arm["entry"]["tow_gate"]
        self.assertEqual((gate["first_poll"], gate["poll_count"]), (397, 2))
        self.assertEqual(gate["hits"], [dict(tick=405, predicates=[
            ("eCond_HitByCollider", 1), ("eCond_SeePerso", 0)])])
        self.assertNotIn("tow", arm["entry"])

    def test_signed_pages_require_speaker_signal_and_controller_consumption(self):
        frames = self.movie_journals()
        proof = self.movie_proof(frames)
        prior = self.movie_proof(frames, revision=6)
        for key in ("dialogue", "cage", "tow"):
            self.assertEqual(proof[key], prior[key])
        self.assertEqual(proof["tow_gate"]["hits"][0]["predicates"][-3:],
                         [("eCond_Greater", 1), ("eFunc_DistanceYToPerso", -1), ("eCond_Greater", 1)])
        self.assertEqual(proof["reached"]["prompt"], 252)
        self.assertEqual((proof["dialogue_space_ticks"], proof["fire_ticks"]), (18, 13))
        self.assertEqual(proof["dialogue"]["answers"], list(range(253, 314, 12)))
        self.assertEqual((proof["cage"]["serial"], proof["tow"]["serial"]), (4, 8))
        for file, old, new in (("one.trace", "187 Ski_10", "188 Ski_10"),
                               ("one.trace", "58 23 34", "58 23 35"),
                               ("shot.log", "386 ALLOC", "253 ALLOC"),
                               ("one.trace.ai", "186 55 1 eMetaAction", "186 55 2 eMetaAction"),
                               ("one.trace.ai", "252 58 1", "252 55 1"),
                               ("one.trace.ai", "253 58 1", "253 55 1"),
                               ("one.trace.ai", "254 58 2", "254 58 1"),
                               ("one.trace.ai", "255 55 3 eCond_IsCustomBitSet 1",
                                "255 55 3 eCond_IsCustomBitSet 0\nSki_10 255 55 3 eCond_IsValidObject 1\n"
                                "Ski_10 255 55 3 eCond_IsCustomBitSet 1"),
                               ("one.trace.ai", "255 55 3 eCond_IsCustomBitSet 1",
                                "255 55 3 eCond_IsCustomBitSet 0"),
                               ("one.trace.ai", "365 56 1", "365 55 1")):
            with self.subTest(old=old):
                path = self.path/file
                original = path.read_text()
                self.assertIn(old, original)
                path.write_text(original.replace(old, new, 1))
                with self.assertRaises(ValueError):
                    self.movie_proof(frames)
                path.write_text(original)
        frames[253]["SAMPLES"][:2] = ["0", "0"]
        with self.assertRaisesRegex(ValueError, "Unsigned"):
            self.movie_proof(frames)

    def test_requires_both_recipients_and_native_inequalities(self):
        frames = self.journals()
        proof = self.proof(frames)
        self.assertEqual((proof["cage"]["serial"], proof["tow"]["serial"]), (4, 8))
        for old, new in (("185 54 3", "185 54 1"), ("215 56 1", "215 55 1"),
                         ("eCond_IsInComport 1", "eCond_IsInComport 0"),
                         ("255 21 1 eCond_SeePerso 1", "254 21 1 eCond_SeePerso 1"),
                         ("eCond_Greater 1", "eCond_Greater 0"),
                         ("eFunc_DistanceYToPerso", "eFunc_DistanceToPerso")):
            with self.subTest(old=old):
                path = self.path/"one.trace.ai"
                text = path.read_text()
                path.write_text(text.replace(old, new, 1))
                with self.assertRaises(ValueError):
                    self.proof(frames)
                path.write_text(text)

    def test_clip_alone_proves_neither_approach_nor_native_grab(self):
        frames = self.journals()
        for t in (67, 68):
            frames[t]["KEYS"][0] = "0"
        with self.assertRaisesRegex(ValueError, "re-press"):
            self.proof(frames)
        frames = self.journals()
        path = self.path/"one.trace"
        original = path.read_text()
        path.write_text(original.replace("67 Ski_10 1 0 0 0 27 5", "66 Ski_10 1 0 0 0 27 5"))
        with self.assertRaisesRegex(ValueError, "I5 glide"):
            self.proof(frames)
        path.write_text(original.replace("68 Ski_10 1 0 0 1 3 9", "85 Ski_10 1 0 0 1 3 9"))
        with self.assertRaisesRegex(ValueError, "I28/R9"):
            self.proof(frames)

    def test_requires_applied_travel_on_both_spans_and_native_wall_jump(self):
        for start, end in ((75, 84), (84, 93)):
            frames = self.journals()
            for t in range(start, end):
                frames[t]["KEYS"][0] = "9"
            with self.assertRaisesRegex(ValueError, "both net spans"):
                self.proof(frames)
        frames = self.journals()
        frames[93]["KEYS"][0] = "0"
        with self.assertRaisesRegex(ValueError, "wall jump"):
            self.proof(frames)
        frames = self.journals()
        path = self.path/"one.trace"
        path.write_text(path.read_text().replace("1 9 16", "1 9 3"))
        with self.assertRaisesRegex(ValueError, "wall jump"):
            self.proof(frames)

    def test_needs_same_tick_material_hit_and_both_grab_edges(self):
        for file, old, new in (("one.trace.ai", "IsNullVector 0", "IsNullVector 1"),
                               ("one.trace.ai", "68 1 1 eFunc", "67 1 1 eFunc"),
                               ("one.trace", "68 Ski_10 1 0 0 1", "69 Ski_10 1 0 0 1"),
                               ("one.trace", "24 Ski_10 1 0 0 0", "25 Ski_10 1 0 0 0")):
            with self.subTest(old=old):
                frames = self.journals()
                path = self.path/file
                path.write_text(path.read_text().replace(old, new))
                with self.assertRaisesRegex(ValueError, "material probe|bridge takeoff"):
                    self.proof(frames)

    def test_silence_cannot_prove_release_or_dock_turns(self):
        for t in (41, 110, 130, 132, 139, 146):
            frames = self.journals()
            frames[t]["SAMPLES"][:2] = ["0", "0"]
            with self.assertRaisesRegex(ValueError, "Unsigned P1"):
                self.proof(frames)

    def test_requires_native_second_glide_and_uninterrupted_applied_arc(self):
        for a, b, mask in ((132, 139, 20), (139, 146, 21), (140, 141, 1)):
            frames = self.journals()
            for t in range(a, b):
                frames[t]["KEYS"][0] = str(mask)
            with self.assertRaisesRegex(ValueError, "dock turns"):
                self.proof(frames)
        frames = self.journals()
        path = self.path/"one.trace"
        original = path.read_text()
        for old, new in (("130 Ski_10", "131 Ski_10"), ("146 Ski_10", "143 Ski_10")):
            path.write_text(original.replace(old, new))
            with self.assertRaisesRegex(ValueError, "dock turns"):
                self.proof(frames)

    def test_last_unpublished_cage_step_requires_native_contact(self):
        impact = self.path/"one.impact.log"
        path = [(1421, (0, 4.46, 0)), (1422, (0, 4.05, 0))]
        def proof():
            return entry.cage_contact(path, 1423, 1425, (0, 0, 0), impact)
        write = "IMPACT Ski_10 1423 54 18 22 CWRITE 10 1 1\n"
        read = "IMPACT Ski_10 1425 54 18 22 CREAD 10 1 1\n"
        self.assertFalse(proof())
        for bad in (read, write, read+write, write+read.replace("1425", "1424"),
                    write+read.replace("10 1 1", "10 2 2"), write+write.replace("18 22", "18 23")+read):
            impact.write_text(bad)
            self.assertFalse(proof())
        impact.write_text(write*3+read)
        self.assertTrue(proof())
        path[-1] = (1422, (0, 4.4, 0))
        self.assertFalse(proof())

    def test_rejects_unapplied_fire_wrong_lease_recycled_slot_and_missing_travel(self):
        for file, old, new in (("shot.log", "236 ALLOC 3 8 0 1 1", "236 ALLOC 3 8 0 1 9"),
                               ("shot.log", "184 RELEASE", "178 RELEASE"),
                               ("shot.log", "253 RELEASE 3 8", "253 RELEASE 3 4"),
                               ("one.pool.log", "SPAWN 2 9 3", "SPAWN 2 9 4"),
                               ("one.pool.log", "PLACE 2 9 0 8.8", "PLACE 2 9 0 20")):
            with self.subTest(old=old):
                frames = self.journals()
                path = self.path/file
                path.write_text(path.read_text().replace(old, new))
                with self.assertRaises(ValueError):
                    self.proof(frames)
        frames = self.journals()
        for t in range(226, 235):
            frames[t]["SAMPLES"][1] = "0"
        with self.assertRaisesRegex(ValueError, "shot for #21"):
            self.proof(frames)


if __name__ == "__main__":
    unittest.main()
