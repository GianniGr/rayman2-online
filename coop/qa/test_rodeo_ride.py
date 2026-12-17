"""Offline synthetic journals. python -B -m unittest qa.test_rodeo_ride"""
import asyncio
import json
import math
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from qa import rodeo_ride as ride


BOARD, EDGE, END = 2010, 2121, 2160


def capture(dismount=False, turn=2.6, crash=False):
    """One direct entry. Inactive cinematic shell, chase, contact and P1 ride."""
    end = 2352 if dismount else END
    plan = dict(mode="direct", level="Rodeo_10", ticks=end, host="a"*64, sna=ride.SHA,
                approach=ride.ROUTE, ride="dismount" if dismount else "steer")
    journals = {
        "route.json": [json.dumps(plan)],
        "01.trace": ["VISIT 1 Rodeo_10", "EDGE 1328 Rodeo_10 32 22 29 0 4 2",
                     "EDGE 1361 Rodeo_10 19 13 18 0 3 5", "EDGE 1992 Rodeo_10 19 13 18 0 5 11",
                     "EDGE 2010 Rodeo_10 19 13 18 0 11 18", f"EDGE {EDGE} Rodeo_10 19 13 18 0 18 6"],
        "01.life.log": ["PAUSE 1 1 0", "PAUSE 1328 0 0"],
        "01.trace.ai": ["Rodeo_10 2010 19 1 eProc_SetMainActor -1"],
        "01.interaction.log": [], "01.heading.log": [], "01.movement.log": [],
        "relay.input.log": [], "native.input.log": [], "session.world.log": [],
    }
    for i in range(1, 5):
        journals[f"p{i}.log"] = [f"ID {i}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1",
                                 "ROSTER 15", "GENERATIONS 1 2 3 4", "LEVEL 1 Rodeo_10"]
    keys = [0]*4
    sx, sy, yaw = 6.6, -3.4, math.radians(163)
    off = None
    for t in range(1, end+1):
        seq = (t-1)//3+1
        scene, mounted = int(t < 1328), t > BOARD and off is None
        staged = mounted or off is not None and t < off+60
        journals["01.interaction.log"].append(f"LEVEL {t} {t} Rodeo_10")
        if t == BOARD:
            journals["01.interaction.log"].append("BOOL 2010 Rodeo_10:19:obus:MIC_Obus_Comple 32 0 1 0")
        if BOARD < t <= EDGE:
            journals["01.trace.ai"].append(f"Rodeo_10 {t} 19 1 eCond_CheckActionEnd {int(t == EDGE)}")
        if mounted and t > EDGE:
            journals["01.trace.ai"].extend([f"Rodeo_10 {t} 19 2 eProc_ReadAnalogJoystick -1",
                                            f"Rodeo_10 {t} 19 2 eProc_RotatePersoAroundZ -1"])
            if keys[0] == ride.JUMP:
                off = t
                journals["01.trace.ai"].extend([f"Rodeo_10 {t} 19 2 eCond_JustPressedBut 1",
                                                f"Rodeo_10 {t} 19 2 eProc_SetMainActor -1"])
                if crash:
                    journals["01.trace"].extend([f"EDGE {t} Rodeo_10 19 13 18 0 6 12",
                                                 f"EDGE {t} Rodeo_10 19 13 18 0 12 20"])
                    journals["01.life.log"].append(f"UNOWNED {t+32}")
                else:
                    journals["01.trace"].append(f"EDGE {t} Rodeo_10 19 13 18 0 6 7")
                    journals["01.trace"].append(f"EDGE {t+90} Rodeo_10 19 13 18 0 7 12")
        # Idle until the charge is close, retreat west, coast and walk in.
        elapsed = max(t-1704, 0)
        x = 43-.15*(min(elapsed, 222)+max(0, min(t, 1998)-1965))+.15*max(t-1998, 0)
        y = round(min(-3.4, -5.74+.1*elapsed), 3)
        z = -15.25
        a = 103.78-49.78*max(t-1362, 0)/342 if t < 1704 else 54-.155*elapsed
        basis = "32767 0 0 0 32767 0"
        if t > BOARD:
            if t > EDGE:
                sx += .23*math.cos(yaw)
                sy += .23*math.sin(yaw)
                if keys[0] == ride.LEFT:
                    yaw += math.radians(turn)
            c, s = round(32767*math.cos(yaw)), round(32767*math.sin(yaw))
            basis = f"{-s} {c} 0 {-c} {-s} 0"
            x = a = sx
            y = round(sy, 3)
            if not mounted:
                x -= .2*(t-off)
        clip = 309 if 1361 <= t < 1992 else 1
        x, a = round(x, 3), round(a, 3)
        flags = 40 if 3 <= t < 602 else 46
        entity = "0 0" if mounted else f"1 0 19,obus,MIC_Obus_Comple,{flags},0,0,{a},{y},-15.25"
        vehicle = [] if flags == 40 else [
            f"VEHICLE {t} 19 13 18 " + ("2 1 1 14" if mounted else "1 0 0 0") +
            f" {a} {y} -15.25 {basis} {clip*65536+2} " + ("12 30" if mounted else "0 0")]
        if staged and not mounted:
            vehicle = [f"VEHICLE {t} " + " ".join(["0"]*19)]
        common = [f"EXTRA {t} 12 43 -6 -15 12 30 43 -6 -15 12 30", f"MAXHP {t} 30 30",
                  f"SCENE {t} {scene}", f"EGATE {t} 0", f"KEYS {t} {keys[0]} 0 0 0 1 2 3 4 0 0 0 0"]
        pair = [f"STATE {t} {x} {y} {z} 1 43 -6 -15", f"WORLD {t} 12 12 {entity}"]
        samples = []
        # The journals are produced independently from the auditor. Reuse
        # the live feedback controller only to issue the next socket sends.
        if t == 1:
            pilot = ride.Approach(ride=plan["ride"])
        if t % 3 == 0 and t < end:
            frame = {line.split()[0]: line.split()[2:] for line in common+vehicle+pair}
            new = pilot.command(t, frame)
        for i in range(1, 5):
            applied = t > 1328 and (i == 1 or not staged)
            samples.extend([i, seq] if applied else [0, 0])
            if t > 1328:
                journals["native.input.log"].append(f"POLL {t} {i} {seq} {i} {keys[i-1]} 0 OK 0")
            if 1362 <= t <= BOARD or (off and not staged and i != 1):
                if i == 1:
                    journals["01.heading.log"].append(
                        f"HEADING1 {t} 1 11 Rodeo_10 {keys[0]} 1 {seq} 32769 -1 0")
                else:
                    journals["01.movement.log"].append(
                        f"MOVE1 {t} {i} {10+i} Rodeo_10 0 29439 0 767 1 12 43 -6 -15")
            peer = journals[f"p{i}.log"]
            peer.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", *vehicle,
                         f"SAMPLE {t} {seq if applied else 0}", *pair])
            if t % 3 == 0 and t < end:
                key = new[i-1]
                peer.append(f"INPUTT {seq+1} {key} {t}" + (" 32769" if i == 1 else ""))
                journals["relay.input.log"].extend([
                    f"RECV {t} {i} {i} {seq+1} {key} {t} {t} OK",
                    f"COMMIT {t} {i} {i} {seq+1} {key} {t} {i} OK"])
        if t % 3 == 0 and t < end:
            keys = new
        journals["native.input.log"].append(f"FRAME {t} {t}")
        journals["session.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *common, *vehicle,
                f"OWNERS {t} 1 2 3 4", f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
    return {name: "\n".join(lines)+"\n" for name, lines in journals.items()}


class RodeoTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.logs = capture()

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)

    def inspect(self, edits=None, *, reject=False):
        for file, text in self.logs.items():
            for before, after in (edits or {}).get(file, []):
                self.assertIn(before, text)
                text = text.replace(before, after)
            (self.folder/file).write_text(text, encoding="ascii")
        result = ride.inspect(self.folder)
        self.assertEqual(result["passed"], not (edits or reject), result["errors"])
        return result

    def test_native_mount_delivery_and_challenge(self):
        report = self.inspect()
        self.assertEqual(report["actor_leases"], {i: 10+i for i in range(1, 5)})
        self.assertEqual(report["vehicle"]["first"], BOARD+1)
        self.assertEqual(report["mount_edge"], EDGE)
        self.assertEqual(report["handoff"]["edge_delay"], 111)
        self.assertEqual(report["handoff"]["action_end"], [(2011, 0), (EDGE, 1)])
        self.assertAlmostEqual(report["steering"]["yaw"], 39, places=2)
        self.assertEqual(report["steering"]["native_turns"], 15)
        self.assertEqual(report["retreat"], 1704)
        self.assertEqual(report["close"], 1998)
        self.assertGreater(report["westward"], 35)
        self.assertEqual(report["challenge_polls"], [15]*4)
        self.assertEqual(report["set_main"], [(2010, "19")])

    def test_feedback_waits_evades_then_closes_without_jump(self):
        pilot = ride.Approach()

        def action(t, x, target, y=-3.5, clip=309):
            return pilot.command(t, {"SCENE": ["0"], "STATE": [x, y, -15],
                "VEHICLE": ["19", "13", "18", "1"]+["0"]*12+[str(clip << 16)],
                "WORLD": [12, 12, 1, 0, f"19,obus,MIC_Obus_Comple,46,0,0,{target},{y},-15"]})

        self.assertEqual(action(1362, 43, 104), ride.IDLE)
        self.assertEqual(action(1551, 43, 76), ride.IDLE)
        self.assertEqual(action(1704, 43, 54, -5.74), (6, 0, 0, 0))
        self.assertEqual(action(1758, 36, 46), (2, 0, 0, 0))
        self.assertEqual(action(1851, 21, 32), (2, 0, 0, 0))
        self.assertEqual(action(1932, 9, 18), ride.IDLE)
        self.assertEqual(action(1998, 6, 11), (2, 0, 0, 0))
        self.assertEqual(action(2001, 6, 11, clip=0), (2, 0, 0, 0))
        self.assertEqual(action(2004, 6, 11, clip=310), (1, 0, 0, 0))
        self.assertEqual(action(2022, 9, 9.2, clip=310), ride.IDLE)
        self.assertFalse(pilot.jumps)

    def test_r12_replay_retains_original_approach(self):
        pilot = ride.Approach(legacy=True)
        frame = {"SCENE": ["0"], "STATE": [72.2, -7.1, -16.2],
                 "WORLD": [12, 12, 1, 0, "19,obus,MIC_Obus_Comple,46,0,0,77.8,-7.7,-16.3"]}
        self.assertEqual(pilot.command(1551, frame), (17, 0, 0, 0))

    def test_queue_or_crash_not_a_mount(self):
        result = self.inspect({"01.trace": [("0 18 6", "0 5 12")]})
        self.assertIn("18 -> 6", result["errors"]["native"])
        self.assertIn("vehicle", result["errors"])
        self.assertRaises(ValueError, ride.audit, self.folder)

    def test_straight_coast_or_wrong_turn_with_valid_inputs(self):
        result = self.inspect({"01.trace.ai": [("eProc_ReadAnalogJoystick", "eProc_Other")]})
        self.assertIn("joystick", result["errors"]["steering"])
        for rate in (0, -2.6):
            with self.subTest(rate=rate):
                self.logs = capture(turn=rate)
                result = self.inspect(reject=True)
                self.assertEqual(set(result["errors"]), {"steering"})
                self.assertEqual(result["challenge_polls"], [15]*4)

    def test_jump_return_then_loose_shell_crash_and_guest_refresh(self):
        self.logs = capture(dismount=True)
        result = self.inspect()
        self.assertEqual(result["exit"], "normal dismount")
        self.assertEqual(result["free_shell_crash"], result["dismount"]+90)
        self.assertEqual(result["guest_resume"], result["dismount"]+60)
        self.assertEqual(result["restored_leases"], {2: 12, 3: 13, 4: 14})
        result = self.inspect({"01.trace.ai": [("eCond_JustPressedBut 1", "eCond_JustPressedBut 0")]})
        self.assertIn("Unproven Jump", result["errors"]["native"])
        self.assertNotEqual(result["exit"], "normal dismount")
        result = self.inspect({"session.world.log": [("WORLD 2340 12 12 ", "WORLD 2340 12 11 ")]})
        self.assertIn("Guest HP", result["errors"]["party"])
        result = self.inspect({"01.movement.log": [("MOVE1 2340 3 13", "MOVE1 2340 3 14")]})
        self.assertIn("lease", result["errors"]["landing"])

    def test_crash_after_good_turn_is_not_normal_return(self):
        self.logs = capture(dismount=True, crash=True)
        result = self.inspect(reject=True)
        self.assertEqual(result["exit"], "crash before normal dismount")
        self.assertIn("Shell crash", result["errors"]["native"])
        self.assertNotIn("steering", result["errors"])
        self.assertEqual(result["mount_edge"], EDGE)
        self.assertIn("landing", result["errors"])

    def test_unanimous_main_disagreement_and_lease_replacement(self):
        edit = [("STATE 2030 6.6 ", "STATE 2030 6.7 ")]
        result = self.inspect({f: edit for f in ("session.world.log", "p1.log", "p2.log", "p3.log", "p4.log")})
        self.assertEqual(set(result["errors"]), {"vehicle"})
        self.assertIn("main", result["errors"]["vehicle"])
        result = self.inspect({"session.world.log": [("OWNERS 2030 1 2 3 4", "OWNERS 2030 1 2 3 9")]})
        self.assertIn("party", result["errors"])

    def test_missing_native_main_or_boolean(self):
        for file, before, after in [("01.trace.ai", "2010 19", "2010 1"),
                                    ("01.interaction.log", "32 0 1 0", "32 1 0 0"),
                                    ("01.trace", "VISIT 1", "TEST_EXIT 1\nVISIT 1")]:
            with self.subTest(file=file):
                self.assertIn("native", self.inspect({file: [(before, after)]})["errors"])

    def test_delayed_edge_without_vehicle_reports_next_step(self):
        row = next(r for r in self.logs["p1.log"].splitlines() if r.startswith("VEHICLE 2011 "))
        result = self.inspect({f: [(row+"\n", "")] for f in
                               ("session.world.log", "p1.log", "p2.log", "p3.log", "p4.log")})
        self.assertEqual(set(result["errors"]), {"vehicle"})
        self.assertEqual(result["handoff"]["edge_delay"], 111)
        self.assertIsNone(result["handoff"]["next_vehicle"])
        self.assertEqual(result["handoff"]["next_state"], (6.6, -3.4, -15.25))
        self.assertEqual(result["vehicle"]["missing_active"], [2011])

    def test_guest_motion_wrong_lease_and_divergent_sockets(self):
        result = self.inspect({
            "session.world.log": [("EXTRA 2030 12 43", "EXTRA 2030 12 44"),
                                  ("VEHICLE 2011 19 13 18 2 1 1 14", "VEHICLE 2011 19 13 18 2 1 9 14")],
            "p1.log": [("ACTIVE 8 15", "ACTIVE 8 7")],
            "p2.log": [("SAMPLE 2020 0", "SAMPLE 2020 1")],
            "p3.log": [("VEHICLE 602 ", "VEHICLE 603 ")],
            "p4.log": [("WORLD 2160 12 12 0 0\n", "")]})
        self.assertEqual(set(result["errors"]), {"vehicle", "party", "p1", "p2", "p3", "p4"})
        self.assertIn("Guest drift", result["errors"]["party"])

    def test_unanimous_teleport_and_premount_vehicle_disagreement(self):
        edit = [("STATE 1500 43.0 ", "STATE 1500 53.0 "),
                ("VEHICLE 1 19 13 18 1 0 0 0 103.78", "VEHICLE 1 19 13 18 1 0 0 0 108.78")]
        result = self.inspect({f: edit for f in ("session.world.log", "p1.log", "p2.log", "p3.log", "p4.log")})
        self.assertIn("continuous", result["errors"]["party"])
        self.assertIn("pre-mount", result["errors"]["vehicle"])

    def test_echoes_do_not_prove_native_delivery_or_stable_actor(self):
        result = self.inspect({
            "01.movement.log": [("MOVE1 1850 4 14", "MOVE1 1850 4 99")],
            "native.input.log": [("POLL 2131 3 711 3 2", "POLL 2131 3 711 4 2")]})
        self.assertIn("lease", result["errors"]["party"])
        self.assertIn("poll", result["errors"]["delivery"])
        result = self.inspect({
            "01.heading.log": [("32769 -1 0", "32769 1 0")],
            "relay.input.log": [("COMMIT 2130 1 1 711 4 2130 1 OK\n", "")]})
        self.assertEqual(set(result["errors"]), {"party", "delivery"})

    def test_unanimous_invalid_basis_and_missing_socket_vehicle(self):
        result = self.inspect({"session.world.log": [("32767 0 0 0 32767 0", "32767 0 0 32767 0 0")]})
        self.assertIn("VEHICLE", result["errors"]["host"])
        row = next(r for r in self.logs["p4.log"].splitlines() if r.startswith("VEHICLE 2012 "))
        self.assertIn("VEHICLE", self.inspect({"p4.log": [(row+"\n", "")]})["errors"]["p4"])

    def test_only_timed_socket_commands_and_no_token(self):
        writer = Mock(drain=AsyncMock())
        reader = Mock(readline=AsyncMock(side_effect=[
            b"SCENE 1362 0\n", b"STATE 1362 43 -5.74 -15 1 43 -6 -15\n",
            b"WORLD 1362 12 12 1 0 19,obus,MIC_Obus_Comple,46,0,0,103,-9,-12\n", b""]))
        peer = SimpleNamespace(slot=1, seq=0, reader=reader, writer=writer, token=b"secret")
        asyncio.run(ride.stream(peer, self.folder, 2400))
        writes = [c.args[0] for c in writer.write.call_args_list]
        self.assertIn(b"VEHICLE\n", writes[0])
        self.assertEqual(writes[1:], [b"INPUTT 1 0 0\n", b"INPUTT 2 0 1362 32769\n"])
        self.assertNotIn(b"secret", (self.folder/"p1.log").read_bytes())

    def test_record_sandbox_scrubs_inherited_environment(self):
        checkout = self.folder/"patched"
        exe = checkout/"build/Release/Rayman2.exe"
        exe.parent.mkdir(parents=True)
        exe.write_bytes(b"fixture")
        (checkout/"local.json").write_text('{"gog":"retail/Rayman2.exe"}')
        original = self.folder/"save"
        original.write_bytes(b"keep")

        async def fake(work, folder, ticks, mode):
            self.assertEqual(mode, "steer")
            self.assertEqual(Path(os.environ["OSO_PROFILE"]), work/"profile")
            self.assertFalse(any(k in os.environ for k in ("OSO_TEST_EXIT", "R2_REGRESS_INPUT", "R2_RUN_BOX")))
            self.assertEqual(list(work.iterdir()), [])
            self.assertEqual(Path(os.environ["OSO_INPUT_AUDIT"]), folder)

        with patch.object(ride, "ROOT", self.folder), patch.object(ride, "layout", return_value=ride.SHA), \
                patch.object(ride, "session", fake), patch.dict(os.environ, OSO_PROFILE=str(original),
                OSO_TEST_EXIT="1", R2_REGRESS_INPUT="forced", R2_RUN_BOX=str(original)):
            path = ride.record(2400)
            self.assertEqual(os.environ["OSO_PROFILE"], str(original))
            self.assertEqual(json.loads((path/"route.json").read_text())["mode"], "direct")
            self.assertEqual(json.loads((path/"route.json").read_text())["approach"], ride.ROUTE)
            self.assertEqual(original.read_bytes(), b"keep")


if __name__ == "__main__":
    unittest.main()
