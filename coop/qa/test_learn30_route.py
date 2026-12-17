"""Offline save, peer, steering and native-clock fixtures. No sockets or engine."""
import asyncio
import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from qa import learn30_route as route
from qa.controls_live import Frame, IDLE
from qa.test_hub_destination import SELECT, campaign


SPAWN = (-94.21, 171.32, -6.18)
PAD = route.MUSHROOM


def frame(tick, point, held=IDLE, primary=SPAWN):
    return Frame(tick, (primary, point, SPAWN, SPAWN), held, (0, 0, 0, 0))


def arc(recipient=2, jump=False, snap=False, fall=False):
    result = []
    for t in range(1, 63):
        rise = min(12, max(0, t-12)) * (-.4 if fall else .4)
        p1 = SPAWN if recipient != 1 or t < 12 else (*PAD[:2], PAD[2]+2+rise)
        p2 = (*PAD[:2], PAD[2]+(rise if recipient == 2 else 0))
        if snap and t >= 13:
            p2 = (*PAD[:2], PAD[2]+9)
        result.append(frame(t, p2, (0, 16, 0, 0) if jump and t == 9 else IDLE, p1))
    return result


def ai(actor=17, tick=112):
    return [f"Learn_30 {tick} {actor} 1 eCond_HierIsSonOfActor 1\n"] + [
        f"Learn_30 {tick} {actor} 1 eProc_{name} -1\n"
        for name in ("FixePositionPerso", "ChangeComport", "ChangeComportReflex", "ChangeActionForce")]


def world(folder, frames, rider=2):
    with (folder/"a.world.log").open("w") as stream:
        for f in frames:
            p1, p2, p3, p4 = (" ".join(map(str, xyz)) for xyz in f.xyz)
            stream.write(f"LIFE {f.tick} 0 0\nOWNERS {f.tick} 1 2 3 4\n")
            stream.write(f"KEYS {f.tick} "+" ".join(map(str, f.held))+"\n")
            stream.write(f"EXTRA {f.tick} 12 {p3} 12 30 {p4} 12 30\nSTATE {f.tick} {p1} 1 {p2}\n")
            stream.write(f"PLATFORM {f.tick} 1 17,32767,0,0,0,32767,0,R{rider if f.tick==12 else 0}\n")
            stream.write(f"WORLD {f.tick} 12 12 0 0\n")


class Approach(unittest.TestCase):
    def test_only_selected_seat_and_one_jump_after_span(self):
        self.assertEqual(route.steer(PAD, route.LUM23), 4)
        for seat in range(1, 5):
            pilot = route.Pilot(seat)
            for t in range(1, 47):
                self.assertEqual(pilot.step(frame(t, SPAWN), True, (125 << 16, 0, 0, 0)), IDLE)
            for t in range(47, 91):
                self.assertEqual(pilot.step(frame(t, SPAWN), True, IDLE), IDLE)
            cmd = pilot.step(frame(91, SPAWN), True, IDLE)
            self.assertEqual(cmd[seat-1], 2)
            self.assertEqual(sum(cmd), 2)
            self.assertEqual(pilot.step(frame(92, SPAWN), False, IDLE), IDLE)

        pilot = route.Pilot(2)
        cmd = IDLE
        jumps = []
        x, y, z = SPAWN
        for tick in range(1, 650):
            cmd = pilot.step(frame(tick, (x, y, z), cmd), True, IDLE)
            self.assertEqual((cmd[0], cmd[2], cmd[3]), (0, 0, 0))
            if cmd[1] & 16:
                self.assertGreater(y, 211)
                jumps.append(tick)
            x += .12*((cmd[1] & 4 != 0)-(cmd[1] & 8 != 0))
            y += .12*((cmd[1] & 2 != 0)-(cmd[1] & 1 != 0))
            if 182.5 <= y <= 204.31:
                self.assertTrue(-106.5 < x < -101.6)
            if pilot.stop:
                break
        self.assertTrue(pilot.move["moved"])
        self.assertTrue(pilot.passed < pilot.aligned < pilot.span_end < pilot.approach)
        self.assertIsNone(pilot.fallback)
        self.assertEqual(jumps, list(range(pilot.pad_press, pilot.pad_press+17)))
        self.assertEqual(tick, pilot.pad_press+195)
        self.assertLess(abs(x-PAD[0])+abs(y-PAD[1]), 1.1)

    def test_south_lip_straight_entry_and_single_recovery(self):
        pilot = route.Pilot(2)
        pilot.passed, pilot.ready = 309, 300
        # Observed r6 diagonal at the drop. Keep north even before the
        # airborne clip, and do not jump on ordinary water entry.
        for t, pos, clip in ((350, (-95.873, 184.064, -7.038), 0),
                             (360, (-96.119, 185.377, -7.526), 208),
                             (368, (-96.372, 186.026, -7.993), 6),
                             (370, (-97.804, 185.763, -8.813), 20)):
            cmd = pilot.step(frame(t, pos, (0, 10, 0, 0)), True, (0, clip << 16, 0, 0))
            self.assertEqual(cmd, (0, 2, 0, 0))
        jumps = []
        for t in range(371, 550):
            cmd = pilot.step(frame(t, pos, cmd), True, (0, (20 if t < 408 else 19) << 16, 0, 0))
            if cmd[1] & 16:
                jumps.append(t)
            if pilot.stop:
                break
        self.assertEqual(jumps, list(range(417, 432)))
        self.assertEqual(pilot.stop, "water_entry_blocked")
        self.assertEqual(cmd, IDLE)

    def test_south_lip_swim_entry_does_not_consume_exit_attempts(self):
        pilot = route.Pilot(2)
        pilot.passed, pilot.ready = 309, 300
        cmd = (0, 2, 0, 0)
        for t in range(371, 470):
            cmd = pilot.step(frame(t, (-96.525, 186.472, -9.756), cmd), True, (0, 69 << 16, 0, 0))
            self.assertEqual(cmd, (0, 2, 0, 0))
        self.assertIsNone(pilot.entry_press)
        self.assertEqual(pilot.bank_tries, 0)
        self.assertIsNone(pilot.stop)

    def test_no_repeat_jump_while_pinned_to_wall(self):
        pilot = route.Pilot(2)
        bank = (-101.641, 200.618, -9.535)
        swim = (0, 51 << 16, 0, 0)
        pilot.passed, pilot.ready = 92, 250
        self.assertFalse(pilot.step(frame(347, bank), True, IDLE)[1] & 16)
        cmd = IDLE
        for t in range(348, 750):
            cmd = pilot.step(frame(t, bank, cmd), True, swim)
            self.assertEqual((cmd[0], cmd[2], cmd[3]), (0, 0, 0))
            self.assertFalse(cmd[1] & 16)
            if pilot.stop:
                break
            self.assertTrue(cmd[1] & 1)
        self.assertEqual(pilot.stop, "swim_exit_blocked")
        self.assertEqual(pilot.bank_tries, 0)

    def test_failed_swim_jump_requires_retreat_then_new_forward_approach(self):
        pilot = route.Pilot(2)
        pilot.passed, pilot.ready = 92, 250

        def swim(t, x, y, clip=51):
            return pilot.step(frame(t, (x, y, -9.49)), True, (0, clip << 16, 0, 0))[1]

        self.assertFalse(swim(579, -100.182, 198.648) & 16)
        for n, lane in enumerate(route.BANK_LANES):
            t = 600+160*n
            for i in range(3):
                self.assertFalse(swim(t-3+i, lane, 198.3+.14*i) & 16)
            for i in range(17):
                self.assertEqual(swim(t+i, lane, 198.78, 51 if not i else 4), 18)
            if n < 2:
                self.assertTrue(swim(t+30, lane, 200.5, 69) & 1)
                self.assertTrue(swim(t+90, lane, 199.1) & 1)
                self.assertFalse(swim(t+110, lane, 194.3) & 16)
        self.assertEqual(swim(t+90, lane, 200.5), 0)
        self.assertEqual(pilot.stop, "swim_exit_blocked")

    def test_jump_release_separated_from_mushroom(self):
        pilot = route.Pilot(2)
        pilot.passed, pilot.ready = 92, 250
        for t in range(338, 341):
            cmd = pilot.step(frame(t, (-99, 198.5+(t-338)*.15, -9.49)), True, (0, 51 << 16, 0, 0))
        self.assertTrue(cmd[1] & 16)
        coast = (-103, 207.5, -6.8)
        self.assertEqual(pilot.step(frame(341, coast, cmd), True, IDLE), IDLE)
        self.assertEqual(pilot.step(frame(404, coast), True, IDLE), IDLE)
        self.assertEqual(pilot.step(frame(407, coast), True, IDLE)[1], 2)
        self.assertEqual(pilot.step(frame(470, PAD), True, IDLE), IDLE)

    def test_actor_17_requires_complete_same_frame_native_branch(self):
        clock = {t: t+100 for t in range(1, 63)}
        self.assertEqual(route.mushroom(ai(), clock)["events"], [12])
        negative = ["Learn_30 112 17 1 eCond_HierIsSonOfActor 0\n"]+ai()[1:]
        self.assertEqual(route.mushroom(negative, clock), dict(attachment_checks=1, attached_ticks=[], events=[]))
        for rows in (ai(34), ai()[1:], ai()[:-1], ai()[::-1], ai()[:1]+ai(tick=113)[1:], ai(tick=12)):
            self.assertEqual(route.mushroom(rows, clock)["events"], [])

    def test_rise_alone_is_not_an_attributed_launch(self):
        for frames, events, expected in (
                (arc(), [12], "native_launch"), (arc(1), [12], "wrong_recipient"),
                (arc(), [], "unconfirmed_rise"), (arc(jump=True), [12], "manual_jump"),
                (arc(fall=True), [12], "fall"), (arc(snap=True), [12], "no_launch"),
                (arc(0), [12], "no_launch"), ([frame(1, SPAWN)], [1], "no_approach"),
                ([frame(1, SPAWN), frame(2, (*SPAWN[:2], -16))], [], "fall")):
            with self.subTest(expected=expected):
                self.assertEqual(route.classify(frames, 2, events)["outcome"], expected)
        wrong = route.classify(arc(1), 2, [12])
        self.assertEqual(wrong["recipient"], 1)
        self.assertEqual(route.classify(arc(), 2, [12])["recipient"], 2)
        self.assertIsNone(route.classify(arc(jump=True), 2, [12])["recipient"])
        self.assertEqual(wrong["rising"], [1])
        self.assertEqual(wrong["snapped"], [1])
        earlier = [frame(t, (*PAD[:2], PAD[2]+min(0, t-12)*.4)) for t in range(1, 63)]
        self.assertEqual(route.classify(earlier, 2, [13])["outcome"], "no_launch")

    def test_completed_approach_jump_needs_rider_and_distinct_native_response(self):
        samples = []
        for t in range(1, 101):
            height = min(5, (t-1)*.25, 2+max(0, 40-t)*.2)
            samples.append(frame(t, (*PAD[:2], PAD[2]+height), (0, 18, 0, 0) if t <= 15 else IDLE))
        riders = [(40, 2)]
        stationary = route.classify(samples, 2, [], riders)
        self.assertEqual(stationary["outcome"], "rider_no_launch")
        self.assertTrue(stationary["landing"])
        self.assertIsNone(stationary["recipient"])
        for t in range(41, 101):
            z = PAD[2]+2+min(t-40, 20)*.3
            samples[t-1] = frame(t, (*PAD[:2], z))
        launch = route.classify(samples, 2, [41], riders)
        self.assertEqual((launch["outcome"], launch["recipient"]), ("native_launch", 2))
        self.assertEqual(launch["response_dz"], [0, 6, 0, 0])
        for wrong in ([], [(40, 1)], [(39, 2)]):
            self.assertEqual(route.classify(samples, 2, [41], wrong)["outcome"], "manual_jump")
        samples[40] = samples[40]._replace(held=(0, 16, 0, 0))
        self.assertEqual(route.classify(samples, 2, [41], riders)["outcome"], "manual_jump")

    def test_native_clock_is_not_assumed_to_be_wire_tick(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            (folder/"a.trace").touch()
            (folder/"a.trace.ai").write_text("".join(ai()))
            (folder/"a.interaction.log").write_text("".join(
                f"LEVEL {t} {100+t} Learn_30\n" for t in range(1, 63)))
            (folder/"a.heading.log").write_text("HEADING1 2 2 2 Learn_30 2 2 3 16385 0 1\n")
            pilot = route.Pilot(2)
            pilot.frames = arc()
            world(folder, pilot.frames)
            report = route.analyze(folder, pilot)
            self.assertEqual(report["rider_windows"], [[12, 12, 2]])
            self.assertEqual(report["events"], [12])
            self.assertEqual(report["heading_samples"], 1)
            self.assertEqual(report["outcome"], "native_launch")
            (folder/"a.interaction.log").write_text("LEVEL 1 101 Learn_30\n")
            with self.assertRaises(ValueError):
                route.analyze(folder, pilot)

    def test_missing_ai_only_allowed_away_from_pad_riders_and_gate(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            (folder/"a.trace").touch()
            (folder/"a.interaction.log").write_text("".join(
                f"LEVEL {t} {100+t} Learn_30\n" for t in range(1, 63)))
            pilot = route.Pilot(2)
            pilot.frames = [frame(t, SPAWN) for t in range(1, 63)]
            world(folder, pilot.frames, rider=0)
            report = route.analyze(folder, pilot)
            self.assertTrue(report["ai_missing"])
            self.assertEqual(report["outcome"], "no_approach")
            self.assertEqual(report["events"], [])
            self.assertIsNone(report["recipient"])
            with self.assertRaisesRegex(RuntimeError, r"mandatory a\.trace\.ai"):
                route.analyze(folder, pilot, gate_activity=True)
            (folder/"a.trace.ai").touch()
            with self.assertRaisesRegex(RuntimeError, "mandatory"):
                route.analyze(folder, pilot, gate_activity=True)
            (folder/"a.trace.ai").unlink()
            world(folder, pilot.frames, rider=1)
            with self.assertRaisesRegex(RuntimeError, "mandatory"):
                route.analyze(folder, pilot)
            pilot.frames = arc()
            world(folder, pilot.frames, rider=0)
            (folder/"other.trace.ai").write_text("".join(ai()))
            with self.assertRaisesRegex(RuntimeError, "mandatory"):
                route.analyze(folder, pilot)
            for content in ("".join(ai(32)), "".join(ai(tick=6))):
                (folder/"a.trace.ai").write_text(content)
                with self.assertRaisesRegex(RuntimeError, "actor 17"):
                    route.analyze(folder, pilot)

    def test_watch_list_respects_native_parser(self):
        self.assertEqual(route.ai_watch(17, 32), "17,32")
        for ids in ((), (17, 17), (0,), (65537,), tuple(range(1, 10))):
            with self.subTest(ids=ids), self.assertRaisesRegex(RuntimeError, "OSO_AI_WATCH"):
                route.ai_watch(*ids)

    def test_contact_only_is_not_swimming(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            (folder/"a.trace").touch()
            (folder/"a.trace.ai").write_text("Learn_30 2 17 1 eCond_HierIsSonOfActor 0\n")
            (folder/"a.interaction.log").write_text("".join(
                f"LEVEL {t} {t} Learn_30\n" for t in range(1, 61)))
            (folder/"a.life.log").write_text("SWIM 15 3 1 1 0\n"+"".join(
                f"SWIM {t} 2 0 0 1\n" for t in (15, 30, 45, 60)))
            movement = folder/"a.movement.log"
            movement.write_text("".join(
                f"MOVE1 {t} 2 2 Learn_30 2 29439 2 767 0 1245197 -97.804 185.763 -8.813\n"
                for t in range(1, 62)))
            pilot = route.Pilot(2)
            pilot.frames = [frame(t, (-97.804, 185.763, -8.813)) for t in range(1, 61)]
            world(folder, pilot.frames)
            report = route.analyze(folder, pilot)
            self.assertEqual(report["outcome"], "water_contact_without_swim")
            self.assertEqual(report["contact_only"]["samples"], 4)
            self.assertNotIn("swim", report)
            self.assertIsNone(report["recipient"])


class Evidence(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.source = self.root/"arrival"
        self.folder = self.root/"private"
        self.source.mkdir()
        self.folder.mkdir()
        self.args = route.parse_args(["--arrival", str(self.source), "--hub", "hub", "--earned-from", "earned"])
        self.proof = dict(forward_progress=True, synthetic=False, destination="Learn_30", revision=5)

    def test_stage_hashes_the_whole_visit_and_leaves_source_alone(self):
        for path, data in campaign(SELECT)[0].items():
            (self.source/path.name).write_bytes(data)
        (self.source/"campaign.json.host.lock").touch()
        (self.source/"campaign.json.other.bak").write_bytes(b"other visit")
        with patch.object(route.hub, "audit", return_value=self.proof) as audit:
            manifest = route.stage(self.args, self.folder)
        audit.assert_called_once_with(self.source, Path("hub"), checkpoint=Path("earned"), origin=None)
        self.assertEqual(manifest["files"], route.hashes(self.source))
        self.assertEqual(manifest["receipt"], "ENTRY Learn_30 PLAYER")
        self.assertEqual((self.folder/"campaign.json.other.bak").read_bytes(), b"other visit")
        self.assertFalse((self.folder/"campaign.json.host.lock").exists())
        (self.folder/"campaign.json").write_text("changed")
        self.assertEqual(manifest["files"], route.hashes(self.source))

    def test_reject_synthetic_or_changing_source(self):
        path = self.source/"campaign.json"
        path.write_text("before")
        for bad in (dict(synthetic=True), dict(forward_progress=False), dict(destination="Learn_10")):
            with patch.object(route.hub, "audit", return_value=dict(self.proof, **bad)):
                with self.assertRaises(RuntimeError):
                    route.stage(self.args, self.folder)
        self.assertFalse(list(self.folder.iterdir()))

        def changed(*args, **kwargs):
            path.write_text("after")
            return self.proof

        with patch.object(route.hub, "audit", side_effect=changed):
            with self.assertRaisesRegex(RuntimeError, "changed"):
                route.stage(self.args, self.folder)

    def test_direct_is_separate_and_bounds_are_compulsory(self):
        args = route.parse_args(["--direct"])
        self.assertEqual(args.seat, 2)
        self.assertEqual(route.stage(args, self.folder), {"mode": "direct", "base": 0})
        self.assertTrue((self.folder/"DIAGNOSTIC-DIRECT.txt").is_file())
        self.assertFalse(route.hashes(self.folder))
        for opts in ([], ["--arrival", "x"], ["--direct", "--hub", "x"], ["--direct", "--arrival", "x"],
                     ["--direct", "--seat", "5"], ["--direct", "--limit", "2401"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                route.parse_args(opts)

    def test_log_only_written_inputs_and_detect_fourth_peer_pose_disagreement(self):
        stream = io.StringIO()
        client = SimpleNamespace(writer=io.BytesIO(), slot=2, last={b"WORLD": 8})
        writer = route.LoggedWriter(client, stream)
        writer.write(b"ACTIVE\nSCENES\n")
        writer.write(b"INPUTT 4 2 8 16385\n")
        writer.write(b"SKIP 8 91\n")
        self.assertEqual([json.loads(line) for line in stream.getvalue().splitlines()],
                         [[2, 8, "INPUTT 4 2 8 16385"], [2, 8, "SKIP 8 91"]])
        sample = frame(8, PAD)
        details = ((4, 5, 6, 7), 0, (12,)*4, (0, 0, -1), "world")
        peers = [SimpleNamespace(samples={8: ("learn_30", 0, sample)}, inventory={8: ([0]*7, [0]*45)},
                                 client=SimpleNamespace(details={8: details})) for _ in range(4)]
        out = io.StringIO()
        self.assertEqual(route.common(peers, 8, out)[:2], (sample, True))
        self.assertEqual(json.loads(out.getvalue())["pose"], [4, 5, 6, 7])
        peers[3].client.details[8] = ((4, 5, 6, 8), *details[1:])
        with self.assertRaisesRegex(RuntimeError, "divergent"):
            route.common(peers, 8, out)
        self.assertIn("disagreement", out.getvalue())

    def test_wire_pose_and_gate_are_bound_to_the_same_world(self):
        async def replay():
            reader = asyncio.StreamReader()
            client = route.Guest(reader, io.BytesIO(), 2)
            client.fix_axis()
            reader.feed_data(b"TIMED 1\nHEADING 1\nLEVEL 1 Learn_30\n"
                             b"EXTRA 1 12 1 2 3 10 30 4 5 6 9 30\nEGATE 1 1\n"
                             b"KEYS 1 0 2 0 0 7 8 9 10 101 102 103 104\nWORLD 1 12 11 0 0\n"
                             b"EXTRA 2 12 1 2 3 10 30 4 5 6 9 30\nEGATE 2 0\nWORLD 2 12 11 0 0\n")
            reader.feed_eof()
            for _ in range(4):
                await client.receive()
            self.assertTrue(client.heading_ack)
            self.assertEqual(client.details[1][:3], ((101, 102, 103, 104), 1, (12, 11, 10, 9)))
            with self.assertRaisesRegex(RuntimeError, "Incomplete seat data"):
                for _ in range(3):
                    await client.receive()

        asyncio.run(replay())

    def test_interruption_preserves_incomplete_summary(self):
        async def fail(args, folder, pilot, base):
            pilot.frames.append(frame(1, SPAWN))
            (folder/"inputs.jsonl").write_text("partial")
            raise TimeoutError("fixture")

        with patch.object(route, "ROOT", self.root), patch.object(route, "host_hash", return_value="hash"), \
                patch.object(route, "attempt", fail), contextlib.redirect_stdout(io.StringIO()):
            with self.assertRaises(TimeoutError):
                asyncio.run(route.record(route.parse_args(["--direct"])))
        folder, = (self.root/"buildlogs/evidence").iterdir()
        summary = json.loads((folder/"summary.json").read_text())
        self.assertFalse(summary["complete"])
        self.assertEqual(summary["shared_ticks"], 1)
        self.assertIn("fixture", summary["error"])
        self.assertEqual((folder/"inputs.jsonl").read_text(), "partial")
