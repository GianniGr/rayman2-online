"""Synthetic journals only. python -B -m unittest qa.test_rodeo_crash"""
import asyncio
import json
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from qa import rodeo_crash as crash
from qa import test_rodeo_ride as fixture


CRASH, DEATH, WIPE, END = 2198, 2231, 2320, 3790


def capture():
    # The existing synthetic approach ends just before the second left
    # command. Continue straight instead, with no reset of socket sequences.
    logs = {name: text.splitlines() for name, text in fixture.capture().items()}
    plan = json.loads(logs["route.json"][0])
    plan.update(ticks=END, ride="r12")
    logs["route.json"] = [json.dumps(plan)]
    logs["01.trace"].extend(["EDGE 2198 Rodeo_10 19 13 18 0 6 12",
                             "EDGE 2198 Rodeo_10 19 13 18 1 1 3",
                             "EDGE 2198 Rodeo_10 19 13 18 0 12 20",
                             "BOUNDARY 2320 WIPE Rodeo_10 0"])
    logs["01.life.log"].extend(["DEATH 2230 15", "LIFE 2231 15 0 0 0 4"])
    logs["02.trace"] = ["VISIT 1 Rodeo_10", "EDGE 1328 Rodeo_10 32 22 29 0 4 2",
                        "EDGE 1361 Rodeo_10 19 13 18 0 3 5"]
    for visit, token in (("01.trace", 1), ("02.trace", WIPE+1)):
        logs[visit].insert(1, f"APPLIED 1 SCENE 4 {token}")
        logs[visit].insert(3, f"APPLIED 1328 END_SCENE 4 {token}")
    logs["02.trace.ai"] = ["Rodeo_10 1361 19 1 eProc_ChangeMyComport -1"]
    logs["02.life.log"] = ["PAUSE 1 1 0", "PAUSE 1328 0 0", "LIFE 1380 0 0 15 15 0"]
    logs["02.interaction.log"], logs["02.heading.log"], logs["02.movement.log"] = [], [], []
    seq, keys = fixture.END//3, [0]*4
    for t in range(fixture.END+1, END+1):
        source = t-1
        # Include a stale neutral heartbeat during the supervisor delay.
        if source % 3 == 0 or source == WIPE:
            seq += 1
            keys = [2, 1, 4, 8] if WIPE+1362 <= source < WIPE+1404 else [0]*4
            status = "STALE" if source == WIPE else "OK"
            for i, mask in enumerate(keys, 1):
                logs[f"p{i}.log"].append(f"INPUTT {seq} {mask} {source}" + (" 32769" if i == 1 else ""))
                logs["relay.input.log"].extend([
                    f"RECV {source} {i} {i} {seq} {mask} {source} {source} {status}",
                    f"COMMIT {source} {i} {i} {seq} {mask} {source} {0 if source == WIPE else i} {status}"])

        fresh = t > WIPE
        local = t-WIPE if fresh else t
        visit = "02" if fresh else "01"
        logs[visit+".interaction.log"].append(f"LEVEL {t} {local} Rodeo_10")
        ai = logs["01.trace.ai"]
        if t < CRASH:
            ai.extend([f"Rodeo_10 {t} 19 2 eProc_ReadAnalogJoystick -1",
                       f"Rodeo_10 {t} 19 2 eProc_RotatePersoAroundZ -1"])
        if t == CRASH:
            ai.append("Rodeo_10 2198 19 1 eProc_SetMainActor -1")
        if CRASH < t <= DEATH:
            ai.append(f"Rodeo_10 {t} 19 1 eMetaAction_FrozenWait -1")
        if t == DEATH:
            ai.append("Rodeo_10 2231 19 1 eProc_PlayerIsDeadWithPlacement -1")
        dead = DEATH <= t <= WIPE
        life, health = (15, 0) if dead else (0, 12)
        scene = WIPE+1 if fresh and local < 1328 else 0
        step = min(t, CRASH)-fixture.END
        x, y = round(-1.962-.214*step, 3), round(-4.158-.086*step, 3)
        basis = "12275 -30381 0 30381 12275 0 65538"
        occupants = "2 1 1 14" if t < CRASH else "3 0 0 0"
        vehicle = f"VEHICLE {t} 19 13 18 {occupants} {x} {y} -15.25 {basis} 12 30"
        entity, delta = "0 0", 0
        if CRASH < t <= WIPE:
            vehicle = f"VEHICLE {t}" + " 0"*19
            entity = f"1 0 19,obus,MIC_Obus_Comple,14,12,30,{x},{y},-15.25"
        if fresh:
            delta = round(.1*min(42, max(0, local-1364)), 2)
            x, y = 43-delta, -5.74
            entity = "1 0 19,obus,MIC_Obus_Comple,46,0,0,103,-9,-12"
            vehicle = f"VEHICLE {t} 19 13 18 1 0 0 0 103 -9 -12 {basis} 0 0"
        common = [f"EXTRA {t} 12 43 {-6+delta} -15 {health} 30 43 {-6-delta} -15 {health} 30",
                  f"MAXHP {t} 30 30", f"SCENE {t} {scene}", f"EGATE {t} 0",
                  f"KEYS {t} "+" ".join(map(str, keys))+" 1 2 3 4 0 0 0 0"]
        pair = [f"STATE {t} {x} {y} -15.25 1 {43+delta} -6 -15", f"WORLD {t} {health} {health} {entity}"]
        samples = []
        for i, key in enumerate(keys, 1):
            applied = (fresh and local > 1328) or (not fresh and not dead and i == 1)
            samples.extend([i, seq] if applied else [0, 0])
            if not dead and not scene:
                logs["native.input.log"].append(f"POLL {t} {i} {seq} {i} {key} 0 OK 0")
            if fresh and local > 1328:
                if i == 1 and key:
                    logs["02.heading.log"].append(f"HEADING1 {local} 1 21 Rodeo_10 {key} 1 {seq} 32769 -1 0")
                if i > 1:
                    logs["02.movement.log"].append(
                        f"MOVE1 {local} {i} {20+i} Rodeo_10 {key} 29439 {key} 767 1 12 43 -6 -15")
            logs[f"p{i}.log"].extend([f"LIFE {t} {life} 0", *common, f"ACTIVE {t} 15", vehicle,
                                      f"SAMPLE {t} {seq if applied else 0}", *pair])
        logs["native.input.log"].append(f"FRAME {t} {t}")
        logs["session.world.log"].extend([f"LIFE {t} {life} 0 0 0 0", *common, vehicle,
                                         f"OWNERS {t} 1 2 3 4", f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
    return {name: "\n".join(lines)+"\n" for name, lines in logs.items()}


class RodeoCrashTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        cls.logs = capture()
        for name, text in cls.logs.items():
            (cls.folder/name).write_text(text, encoding="ascii")
        cls.frames = crash.host_frames(cls.folder)

    def change(self, name, old, new):
        path = self.folder/name
        text = self.logs[name]
        self.assertIn(old, text)
        self.addCleanup(path.write_text, text, encoding="ascii")
        path.write_text(text.replace(old, new, 1), encoding="ascii")

    def test_complete_real_control_chain(self):
        report = crash.audit(self.folder)
        self.assertEqual(report["unowned"], [])
        self.assertEqual(report["visits"], [(1, WIPE), (WIPE+1, END)])
        self.assertEqual(report["vehicle"]["first"], fixture.BOARD+1)
        self.assertEqual(report["challenge_polls"], [15]*4)
        self.assertEqual((report["crash"], report["death"], report["wipe"]), (CRASH, DEATH, WIPE))
        self.assertEqual(report["restored_leases"], {i: 20+i for i in range(1, 5)})
        self.assertGreater(min(report["recovered_motion"]), 3)

    def test_only_exact_native_chain_and_clocks(self):
        for name, before, after in (
                ("01.trace", "0 6 12", "0 6 7"),
                ("01.trace", "2198 Rodeo_10 19 13 18 0 12 20", "2199 Rodeo_10 19 13 18 0 12 20"),
                ("01.trace", "19 13 18 0 6 12", "19 11 13 0 6 12"),
                ("01.trace", "BOUNDARY 2320 WIPE", "BOUNDARY 2319 WIPE"),
                ("01.trace", "WIPE", "TEST_EXIT"),
                ("01.trace.ai", "2198 19 1 eProc_Set", "2198 1 1 eProc_Set"),
                ("01.trace.ai", "2201 19 1 eMeta", "2201 19 2 eMeta"),
                ("01.trace.ai", "2231 19 1 eProc_Player", "2230 19 1 eProc_Player"),
                ("01.trace.ai", "2231 19 1 eProc_Player", "2231 1 1 eProc_Player"),
                ("01.trace.ai", "eProc_PlayerIsDeadWithPlacement", "eProc_PlayerIsDead"),
                ("01.interaction.log", "32 0 1 0", "32 1 0 0"),
                ("01.life.log", "DEATH 2230 15", "UNOWNED 2230"),
                ("01.life.log", "DEATH 2230 15", "DEATH 2230 1"),
                ("01.life.log", "DEATH 2230 15", "DEATH 2231 15"),
                ("01.life.log", "DEATH 2230 15", "DEATH 2230 15\nDEATH 2230 15"),
                ("01.life.log", "LIFE 2231 15", "LIFE 2231 1"),
                ("02.life.log", "PAUSE 1", "UNOWNED 1\nPAUSE 1"),
                ("02.life.log", "PAUSE 1", "DEATH 1 15\nPAUSE 1"),
                ("02.trace", "EDGE 1328", "EDGE 3648"),
                ("02.interaction.log", "LEVEL 2321 1 ", "LEVEL 2321 2321 "),
                ("02.trace.ai", "eProc_ChangeMyComport", "eProc_PlayerIsDeadWithPlacement")):
            with self.subTest(name=name, before=before, after=after):
                path = self.folder/name
                self.assertIn(before, self.logs[name])
                path.write_text(self.logs[name].replace(before, after, 1), encoding="ascii")
                try:
                    with self.assertRaises(ValueError):
                        crash.native(self.folder, self.frames, {})
                finally:
                    path.write_text(self.logs[name], encoding="ascii")

    def test_short_wipe_even_with_matching_boundary(self):
        self.change("01.trace", "BOUNDARY 2320", "BOUNDARY 2319")
        self.change("01.interaction.log", "LEVEL 2320 2320 Rodeo_10\n", "")
        with self.assertRaisesRegex(ValueError, "mistimed WIPE"):
            crash.native(self.folder, self.frames, {})

    def test_original_unowned_callback_is_visible_even_without_a_restart(self):
        self.change("01.life.log", "DEATH 2230 15", "UNOWNED 2230")
        second = self.folder/"02.trace"
        second.unlink()
        self.addCleanup(second.write_text, self.logs["02.trace"], encoding="ascii")
        result = crash.inspect(self.folder)
        self.assertFalse(result["passed"])
        self.assertIn("UNOWNED", result["errors"]["native"])

    def test_wire_life_health_ownership_and_vehicle_are_independent(self):
        report = {}
        crash.native(self.folder, self.frames, report)
        for t, kind, value in (
                (2230, "LIFE", "15 0 0 0 0"), (2231, "LIFE", "1 0 0 0 0"),
                (2320, "LIFE", "0 0 0 0 0"), (2321, "LIFE", "15 0 0 0 0"),
                (2319, "SAMPLES", "1 773 0 0 0 0 0 0"), (2319, "WORLD", "0 1 0 0"),
                (2321, "WORLD", "11 12 0 0"), (3500, "OWNERS", "1 2 3 9"),
                (2321, "SCENE", "1"), (3700, "SCENE", "1")):
            altered = {**self.frames, t: {**self.frames[t], kind: value.split()}}
            with self.subTest(t=t, kind=kind), self.assertRaises(ValueError):
                crash.party(altered, report)
        for t, replacement in ((2011, 2010), (2198, 2197), (2199, 2198), (2319, 2321), (2321, 2320)):
            altered = {**self.frames, t: {**self.frames[t], "VEHICLE": self.frames[replacement]["VEHICLE"]}}
            with self.subTest(t=t), self.assertRaises(ValueError):
                crash.vehicle(altered, report)
        for t in (2011, 2198, 2321, 3699):
            vehicle = ["14", "11", "13", *self.frames[t]["VEHICLE"][3:]]
            altered = {**self.frames, t: {**self.frames[t], "VEHICLE": vehicle}}
            with self.subTest(t=t), self.assertRaises(ValueError):
                crash.vehicle(altered, report)

    def test_staged_challenge_and_new_visit_require_real_polls(self):
        self.change("native.input.log", "POLL 2131 3 711 3 2", "POLL 2131 3 711 4 2")
        self.change("02.movement.log", "MOVE1 1380 4 24", "MOVE1 1380 4 25")
        self.assertEqual(set(crash.inspect(self.folder)["errors"]), {"delivery", "restored"})
        self.change("native.input.log", "POLL 3700 2 ", "POLL 3700 3 ")
        self.assertIn("delivery", crash.inspect(self.folder)["errors"])

    def test_echoed_input_without_fresh_relay_commit(self):
        commit = next(row for row in self.logs["relay.input.log"].splitlines()
                      if row.startswith("COMMIT 3699 2 "))
        self.change("relay.input.log", commit+"\n", "")
        self.assertEqual(set(crash.inspect(self.folder)["errors"]), {"delivery"})

    def test_wrong_recipient_or_broken_socket_after_wipe(self):
        self.change("p1.log", "LIFE 2231 15 0", "LIFE 2231 1 0")
        self.change("p2.log", "ACTIVE 2321 15", "ACTIVE 2321 13")
        self.change("p3.log", "VEHICLE 2321 19 13 18", "VEHICLE 2321 14 11 13")
        self.change("p4.log", "SAMPLE 3700 ", "SAMPLE 3701 ")
        self.assertEqual(set(crash.inspect(self.folder)["errors"]), {"p1", "p2", "p3", "p4"})

    def test_released_keys_without_movement_do_not_prove_control(self):
        frozen = {t: {**f, "EXTRA": self.frames[WIPE+1]["EXTRA"]} for t, f in self.frames.items()}
        with self.assertRaisesRegex(ValueError, "P3 did not move"):
            crash.recovery(frozen, {"wipe": WIPE})

    def test_same_socket_heartbeats_and_new_local_command(self):
        with tempfile.TemporaryDirectory() as tmp:
            writer = Mock(drain=AsyncMock())
            reader = Mock(readline=AsyncMock(side_effect=[
                b"LIFE 2319 15 0\n", b"WORLD 2319 0 0 0 0\n", asyncio.TimeoutError(),
                b"LIFE 3681 0 0\n", b"SCENE 3681 0\n", b"WORLD 3681 12 12 0 0\n", b""]))
            peer = SimpleNamespace(slot=1, seq=0, reader=reader, writer=writer, token=b"secret")
            asyncio.run(crash.stream(peer, Path(tmp), END))
            writes = [c.args[0] for c in writer.write.call_args_list]
            self.assertIn(b"VEHICLE\n", writes[0])
            self.assertEqual(writes[1:], [b"INPUTT 1 0 0\n", b"INPUTT 2 0 2319 32769\n",
                                          b"INPUTT 3 0 2319 32769\n", b"INPUTT 4 2 3681 32769\n"])
            self.assertNotIn(b"secret", (Path(tmp)/"p1.log").read_bytes())

    def test_private_record_uses_no_forced_outcome(self):
        async def fake(work, folder, ticks):
            self.assertEqual(Path(os.environ["OSO_PROFILE"]), work/"profile")
            self.assertEqual(Path(os.environ["OSO_INPUT_AUDIT"]), folder)
            self.assertEqual(os.environ["OSO_AI_WATCH"], "1,19,32")
            self.assertFalse(any(k.startswith(("OSO_TEST_", "R2_")) for k in os.environ))

        with tempfile.TemporaryDirectory() as tmp, patch.object(crash, "ROOT", Path(tmp)), \
                patch.object(crash.ride, "layout", return_value=crash.ride.SHA), \
                patch.object(crash, "session", fake), \
                patch.dict(os.environ, OSO_TEST_WIPE="1", R2_REGRESS_INPUT="forced"):
            checkout = Path(tmp)/"patched"
            exe = checkout/"build/Release/Rayman2.exe"
            exe.parent.mkdir(parents=True)
            exe.write_bytes(b"fixture")
            (checkout/"local.json").write_text('{"gog":"retail/Rayman2.exe"}')
            path = crash.record()
            plan = json.loads((path/"route.json").read_text())
            self.assertEqual((plan["approach"], plan["ride"]), ("west-retreat", "r12"))


if __name__ == "__main__":
    unittest.main()
