"""Offline synthetic native and socket journals. python -B -m unittest qa.test_ski_ride"""
import asyncio
import json
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from qa import ski_ride as ride


SOCKETS = ("p1.log", "p2.log", "p3.log", "p4.log")
RELEASE = " ".join(["0"]*19)


def installed(t, x, y, z, identity="36 20 26"):
    # Body HP deliberately differs from the adult's 30/30.
    return f"VEHICLE {t} {identity} 2 1 1 14 {x} {y} {z} 32767 0 0 0 32767 0 65537 0 0"


def journals(profile, arm, ticks, handback=None, turn=None):
    """Direct visit. The staged guests still receive mailbox writes, not samples."""
    level = profile.level
    snake, skier = profile.serpent[1], profile.skier[1]
    gate = level == "Ski_10"
    start = 36 if gate else 1
    board = start+2
    off = 54 if handback else ticks+1
    resume = off+18
    pulse = 42 if gate else 9
    if turn is None:
        turn = {"left": 1, "right": -1}.get(arm, 0)
    trace = [f"VISIT 1 {level}"]
    ai = []

    def edge(t, actor, a, b, reflex=0):
        uid, family, model = actor
        trace.append(f"EDGE {t} {level} {uid} {family} {model} {reflex} {a} {b}")

    hero = (1, 0, 0)
    if gate:
        edge(1, profile.serpent[1:4], 1, 3)
        ai.extend([f"{level} {start} {snake} 1 eCond_HitByCollider 1",
                   f"{level} {start} {snake} 1 eCond_SeePerso 1"])
    edge(start, profile.serpent[1:4], 3 if gate else 1, 2)
    edge(start+1, hero, 14, 2, 1)
    edge(start+1, hero, 1, 10)
    edge(start+1, profile.serpent[1:4], 2, 4)
    edge(start+1, hero, 10, 11)
    edge(board, profile.skier[1:4], 1, 2)
    edge(board+14, profile.skier[1:4], 2, 3)
    edge(board+27, profile.skier[1:4], 3, 10)
    ai.append(f"{level} {board} {skier} 1 eProc_SetMainActor -1")
    if handback:
        edge(off-1, profile.skier[1:4], 10, handback)
        edge(off, hero, 11, 10)
        edge(off+3, hero, 10, 2)
        edge(off+3, hero, 2, 4, 1)
    files = {"01.trace": trace, "01.trace.ai": ai, "01.life.log": ["PAUSE 1 1 0"],
             "01.interaction.log": [], "01.movement.log": [], "session.world.log": [],
             "relay.input.log": [], "native.input.log": []}
    for i in ride.SEATS:
        files[f"p{i}.log"] = [f"ID {i}", "INPUTT 1 0 0", "TIMED 1", "ROSTER 15",
                              "GENERATIONS 1 2 3 4", "HEADING 1", f"LEVEL 1 {level}"]
    keys = ride.IDLE
    for t in range(1, ticks+1):
        files["01.interaction.log"].append(f"LEVEL {t} {t} {level}")
        if board < t < off:
            node = "eProc_ReadAnalogJoystick" if t < board+27 else "eProc_ChangeAction"
            ai.append(f"{level} {t} {skier} 2 {node} -1")
        elif t == off:
            caller = f"{level} {t} {skier} {2 if handback == 11 else 1}"
            ai.append(f"{caller} eProc_SetMainActor -1")
            ai.extend([f"{caller} eProc_FixePositionPerso -1"]*(1 if handback == 9 else 2))
        # A constant-speed tow and a separate, signed lateral response.
        elapsed = max(0, min(t, off)-board)
        x = round(.04*turn*max(0, min(15, t-pulse)), 3)
        y = round(-.36*elapsed, 3)
        z = -40 if t == off and handback in (11, 14) else 0
        vehicle = []
        if t < start or t > off:
            vehicle = [f"VEHICLE {t} {RELEASE}"]
        elif board < t <= off:
            vehicle = [installed(t, x, y, z, "27 14 18" if gate else "36 20 26")]
        entries = [f"{snake},serpent_ski,MIC_NewSerpentS,46,0,0,0,{y-8},-2"]
        if t <= board or t > off:
            health = "30,30" if t >= board else "0,0"
            entries.append(f"{skier},Rayman_ski,MIC_NewRaymanSk,46,{health},0,0,0")
        guest_y = y if t >= resume else 0
        shared = [f"EXTRA {t} 12 0 {guest_y} 0 30 30 0 {guest_y} 0 30 30", f"MAXHP {t} 30 30",
                  f"SCENE {t} 0", f"EGATE {t} 0", f"KEYS {t} {keys[0]} 0 0 0 1 2 3 4 0 0 0 0"]
        pair = [f"STATE {t} {x} {y} {z} 1 0 {guest_y} 0", f"WORLD {t} 30 30 {len(entries)} 0 "
                + " ".join(entries)]
        if t % 3 == 0 and t < ticks:
            command = ride.PULSES[arm] if pulse <= t < pulse+15 else ride.IDLE
            heading = ""
            if gate and 12 <= t < board:
                # Already on the bank, one fire pulse at tick 36.
                command = (32 if t == 36 else 0, 0, 0, 0)
                heading = " 16385"
        samples = []
        seq = (t-1)//3+1
        for i in ride.SEATS:
            staged = i > 1 and start < t < resume
            applied = seq > 1 and not staged
            samples.extend([i, seq] if applied else [0, 0])
            if seq > 1:
                files["native.input.log"].append(f"POLL {t} {i} {seq} {i} {keys[i-1]} 0 OK 0")
            if i > 1 and not staged:
                files["01.movement.log"].append(
                    f"MOVE1 {t} {i} {i+10} {level} 0 29439 0 767 1 12 0 {guest_y} 0")
            peer = files[f"p{i}.log"]
            peer.extend([f"LIFE {t} 0 0", *shared, f"ACTIVE {t} 15", *vehicle,
                         f"SAMPLE {t} {seq if applied else 0}", *pair])
            if t % 3 == 0 and t < ticks:
                k = command[i-1]
                peer.append(f"INPUTT {seq+1} {k} {t}" + (heading if i == 1 else ""))
                files["relay.input.log"].extend([
                    f"RECV {t} {i} {i} {seq+1} {k} {t} {t} OK",
                    f"COMMIT {t} {i} {i} {seq+1} {k} {t} {i} OK"])
        if t % 3 == 0 and t < ticks:
            keys = command
        files["native.input.log"].append(f"FRAME {t} {t}")
        files["session.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *shared, *vehicle,
                f"OWNERS {t} 1 2 3 4", f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
    return {name: "\n".join(lines)+"\n" for name, lines in files.items()}


class SkiRideTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)

    def capture(self, mode="smoke", level="Ski_60", handback=None, turns=None):
        p = ride.PROFILES[level]
        ticks = 96 if level == "Ski_10" or handback else 60
        plan = dict(mode="direct", level=level, test=mode, ticks=ticks, sna=p.digest, host="a"*64)
        (self.folder/"route.json").write_text(json.dumps(plan))
        for name in ride.MODES[mode]:
            path = self.folder/name
            path.mkdir(exist_ok=True)
            for file, text in journals(p, name, ticks, handback, (turns or {}).get(name)).items():
                (path/file).write_text(text, encoding="ascii")

    def edit(self, file, before, after, arm="neutral"):
        path = self.folder/arm/file
        text = path.read_text()
        self.assertTrue(before in text, f"{file}: missing fixture row {before!r}")
        path.write_text(text.replace(before, after))

    def unanimous(self, before, after):
        for file in ("session.world.log", *SOCKETS):
            self.edit(file, before, after)

    def reject(self, *labels):
        result = ride.inspect(self.folder)
        self.assertFalse(result["passed"])
        for label in labels:
            self.assertIn(label, result["errors"], result["errors"])
        return result

    def test_auto_swap_and_opposing_interventions_with_vehicle(self):
        self.capture("steer")
        arms = ride.audit(self.folder)["arms"]
        self.assertEqual(arms["neutral"]["set_main"], [(3, 36, 1)])
        vehicle = arms["neutral"]["vehicle"]
        self.assertEqual((vehicle["first"], vehicle["last"], vehicle["mounted_ticks"]), (4, 60, 57))
        self.assertEqual(vehicle["headers"], [(4, "36 20 26 2 1 1 14".split())])
        self.assertEqual(vehicle["adult_hp"], ("30", "30"))
        self.assertEqual(vehicle["skier_hp"], [(4, ["0", "0"])])
        self.assertEqual(arms["left"]["held"], (10, 24))
        self.assertEqual(arms["right"]["held_reads"], 15)
        self.assertAlmostEqual(arms["left"]["cross_track"], .6)
        self.assertAlmostEqual(arms["right"]["cross_track"], -.6)
        self.assertEqual(arms["guests"]["max_gap"], 0)
        self.assertIn((10, (0, 4, 20, 68)), arms["guests"]["mailboxes"])

    def test_ski10_requires_real_gate(self):
        self.capture(level="Ski_10")
        arm = ride.audit(self.folder)["arms"]["neutral"]
        self.assertEqual(arm["board"], 38)
        self.assertEqual(arm["pulse"], 42)
        self.assertEqual(arm["vehicle"]["headers"], [(1, ["0"]*7), (39, "27 14 18 2 1 1 14".split())])
        self.edit("01.trace.ai", "eCond_SeePerso 1", "eCond_SeePerso 0")
        self.reject("neutral/native")
        self.capture(level="Ski_10")
        self.edit("01.trace", "21 12 15 0 3 2", "21 12 15 0 1 2")
        self.reject("neutral/native")

    def test_missing_early_late_or_wrong_actor_edges(self):
        for name, before, after in (
                ("01.trace", "37 21 27 0 2 4", "37 21 27 1 2 4"),
                ("01.trace", "36 20 26 0 1 2", "36 20 25 0 1 2"),
                ("01.trace", "EDGE 3 Ski_60", "EDGE 4 Ski_60"),
                ("01.trace", "1 0 0 0 10 11", "1 0 0 0 10 12"),
                ("01.trace", "1 0 0 1 14 2", "1 0 0 1 14 3"),
                ("01.trace", "EDGE 17", "EDGE 8 Ski_60 1 0 0 0 11 2\nEDGE 17"),
                ("01.trace", "0 3 10", "0 3 9"),
                ("01.trace.ai", "3 36 1 eProc_SetMainActor", "3 37 1 eProc_SetMainActor"),
                ("01.trace.ai", "3 36 1 eProc_SetMainActor", "4 36 1 eProc_SetMainActor"),
                ("01.interaction.log", "LEVEL 5 5", "LEVEL 5 4"),
                ("01.trace", "VISIT 1", "TEST_EXIT 1\nVISIT 1")):
            with self.subTest(before=before):
                self.capture()
                self.edit(name, before, after)
                self.reject("neutral/native")

    def test_queued_swap_does_not_prove_installed_main(self):
        self.capture()
        self.unanimous("STATE 4 0.0 ", "STATE 4 22.0 ")
        result = self.reject("neutral/ride", "neutral/vehicle")
        self.assertEqual(result["arms"]["neutral"]["board_frames"][1]["main"][0], 22)
        self.assertRaises(ValueError, ride.audit, self.folder)

    def test_unanimous_wrong_vehicle_or_owner_cannot_pass(self):
        for header in ("27 14 18 2 1 1 14", "36 20 26 2 2 2 13",
                       "36 20 26 2 1 9 14", "36 20 26 2 1 1 6"):
            with self.subTest(header=header):
                self.capture()
                self.unanimous("VEHICLE 20 36 20 26 2 1 1 14", f"VEHICLE 20 {header}")
                self.reject("neutral/vehicle")
        self.capture(level="Ski_10")
        self.unanimous("VEHICLE 39 27 14 18", "VEHICLE 39 36 20 26")
        self.reject("neutral/vehicle")

    def test_missing_early_or_interrupted_vehicle(self):
        self.capture()
        self.unanimous(installed(4, 0.0, -.36, 0)+"\n", "")
        result = self.reject("neutral/vehicle")
        self.assertIsNone(result["arms"]["neutral"]["board_frames"][1]["vehicle"])
        self.capture()
        self.unanimous("STATE 3 ", installed(3, 0, 0, 0)+"\nSTATE 3 ")
        self.reject("neutral/vehicle")
        self.capture()
        self.unanimous(installed(20, 0.0, -6.12, 0), f"VEHICLE 20 {RELEASE}")
        self.reject("neutral/vehicle")

    def test_late_snake_pairing_and_adult_hp_are_independent_of_vehicle_hp(self):
        for flags in (8, 47, 62):  # inactive, tombstone, Always
            with self.subTest(flags=flags):
                self.capture()
                prefix = "WORLD 55 30 30 1 0 37,serpent_ski,MIC_NewSerpentS,"
                self.unanimous(prefix+"46,", prefix+f"{flags},")
                self.reject("neutral/vehicle")
        self.capture()
        self.unanimous("WORLD 55 30 30 1 0 37,", "WORLD 55 30 30 1 0 21,")
        self.reject("neutral/vehicle")
        self.capture()
        self.unanimous("WORLD 52 30 30 ", "WORLD 52 29 30 ")
        self.reject("neutral/vehicle")

    def test_vehicle_is_complete_and_ordered_on_each_socket(self):
        self.capture()
        line = installed(20, 0.0, -6.12, 0)+"\n"
        self.edit("p1.log", line, "")
        self.edit("p2.log", line, line.replace(" 65537 ", " 65538 "))
        self.edit("p3.log", "ACTIVE 20 15\n"+line, line+"ACTIVE 20 15\n")
        self.edit("p4.log", line, line+line)
        self.reject(*(f"neutral/p{i}" for i in ride.SEATS))

    def test_exposed_hero_wrong_world_model_and_staged_clone(self):
        self.capture()
        self.edit("session.world.log", "WORLD 4 30 30 1 0 ", "WORLD 4 30 30 2 0 "
                  "1,rayman,YLT_RaymanModel,46,30,30,0,0,0 ")
        self.edit("01.movement.log", "MOVE1 1 2 ", "MOVE1 20 2 ")
        self.reject("neutral/ride", "neutral/party")
        self.capture()
        self.edit("session.world.log", "MIC_NewSerpentS", "MIC_NewRaymanSk")
        self.edit("session.world.log", "EXTRA 20 12 0 ", "EXTRA 20 12 1 ")
        self.reject("neutral/ride", "neutral/party")

    def test_intervening_actor_attributes_and_post_release_polls(self):
        self.capture()
        self.unanimous("36,Rayman_ski,MIC_NewRaymanSk,46,0,0",
                       "36,Rayman_ski,MIC_NewRaymanSk,8,0,0")
        self.edit("native.input.log", "POLL 41 2 14 2 0 0", "POLL 41 2 14 2 0 15")
        self.reject("neutral/ride", "neutral/delivery")
        self.capture()
        self.edit("session.world.log", "WORLD 4 30 30", "WORLD 4 29 30")
        self.reject("neutral/vehicle")

    def test_native_joystick_and_position_both_required(self):
        self.capture("steer", turns={"left": 0, "guests": 1})
        self.edit("01.trace.ai", "36 2 eProc_ReadAnalogJoystick", "1 2 eProc_ReadAnalogJoystick",
                  arm="right")
        self.reject("right/joystick", "left/compare", "guests/compare", "steering")
        self.capture("steer", turns={"left": -1})
        self.reject("steering")

    def test_signed_native_delivery_not_just_socket_echo(self):
        for name, before, after in (
                ("native.input.log", "POLL 13 3 5 3 20", "POLL 13 3 5 9 20"),
                ("native.input.log", "POLL 13 3 5 3 20 0", "POLL 13 3 5 3 20 15"),
                ("relay.input.log", "COMMIT 12 3 3 5 20 12 3 OK\n", ""),
                ("relay.input.log", "RECV 12 3 3 5 20 12 12 OK", "RECV 12 3 3 5 20 12 12 STALE"),
                ("session.world.log", "SAMPLES 13 1 5", "SAMPLES 13 0 0")):
            with self.subTest(before=before):
                self.capture("steer")
                self.edit(name, before, after, "guests")
                if name == "session.world.log":
                    self.edit("p1.log", "SAMPLE 13 5", "SAMPLE 13 0", "guests")
                self.reject("guests/delivery")

    def test_ownership_samples_and_socket_agreement(self):
        self.capture()
        self.edit("session.world.log", "OWNERS 21 1 2 3 4", "OWNERS 21 1 2 3 7")
        self.edit("p1.log", "ACTIVE 33 15", "ACTIVE 33 7")
        self.edit("p2.log", "SAMPLE 20 0", "SAMPLE 20 7")
        self.edit("p3.log", "INPUTT 5 0 12", "INPUTT 5 0 11")
        self.edit("p4.log", "STATE 14 0.0", "STATE 14 9.0")
        self.reject("neutral/party", "neutral/p1", "neutral/p2", "neutral/p3", "neutral/p4")
        self.capture()
        self.edit("session.world.log", "SAMPLES 13 1 5 0 0", "SAMPLES 13 1 5 2 5")
        self.reject("neutral/party")

    def test_native_handback_sites_and_landing(self):
        for state in (9, 11, 14):
            with self.subTest(state=state):
                self.capture("recovery", handback=state)
                report = ride.audit(self.folder)["arms"]["neutral"]
                self.assertEqual(report["return_behavior"], state)
                self.assertEqual(report["vehicle"]["last"], 54)
                self.assertEqual(report["vehicle"]["release"], 55)
                self.assertEqual(report["guest_resume"], 72)
                self.assertEqual(report["restored_leases"], {2: 12, 3: 13, 4: 14})
        self.capture("recovery", handback=8)
        self.reject("neutral/native")
        self.capture("recovery")
        self.reject("neutral/party")

    def test_phase_zero_only_after_handback_and_through_guest_resume(self):
        for t in (55, 72, 96):
            with self.subTest(t=t):
                self.capture("recovery", handback=9)
                self.unanimous(f"VEHICLE {t} {RELEASE}\n", "")
                self.reject("neutral/vehicle")
        self.capture("recovery", handback=9)
        self.unanimous(installed(54, 0.0, -18.36, 0), f"VEHICLE 54 {RELEASE}")
        self.reject("neutral/vehicle")
        self.capture("recovery", handback=9)
        self.unanimous("MAXHP 55 30 30", "MAXHP 55 31 30")
        self.reject("neutral/vehicle")
        self.capture("recovery", handback=9)
        self.edit("p4.log", f"VEHICLE 55 {RELEASE}\n", "")
        self.reject("neutral/p4")

    def test_death_delayed_return_and_unstable_recovery(self):
        self.capture("recovery", handback=11)
        self.edit("01.trace", "EDGE 54 Ski_60 1", "EDGE 56 Ski_60 1")
        self.edit("01.movement.log", "MOVE1 90 3 13", "MOVE1 90 3 14")
        self.reject("neutral/native", "neutral/party")
        self.capture("recovery", handback=9)
        self.edit("01.life.log", "PAUSE", "UNOWNED 55\nPAUSE")
        self.edit("session.world.log", "STATE 55 0.0 ", "STATE 55 8.0 ")
        result = self.reject("neutral/native", "neutral/party")
        self.assertEqual(result["arms"]["neutral"]["life_events"], [["UNOWNED", "55"]])

    def test_stream_only_uses_timed_input_after_complete_world(self):
        writer = Mock(drain=AsyncMock())
        lines = []
        for t in (3, 4, 6, 9):
            lines.append(f"SCENE {t} 0\n")
            if t > 3:
                lines.append(installed(t, 0, 0, 0)+"\n")
            lines.extend([f"STATE {t} 0 0 0 1 0 0 0\n",
                          "WORLD 3 30 30 1 0 36,Rayman_ski,MIC_NewRaymanSk,46,30,30,0,0,0\n"
                          if t == 3 else f"WORLD {t} 30 30 0 0\n"])
        reader = Mock(readline=AsyncMock(side_effect=[r.encode() for r in lines]+[b""]))
        peer = SimpleNamespace(slot=3, seq=0, reader=reader, writer=writer, token=b"secret")
        asyncio.run(ride.stream(peer, self.folder, 60, ride.PROFILES["Ski_60"], "guests"))
        writes = [c.args[0] for c in writer.write.call_args_list]
        self.assertTrue(writes[0].startswith(b"TIMED\nSAMPLES\n"))
        self.assertIn(b"VEHICLE\n", writes[0])
        self.assertEqual(writes[1:], [b"INPUTT 1 0 0\n", b"INPUTT 2 0 3\n",
                                      b"INPUTT 3 0 6\n", b"INPUTT 4 20 9\n"])
        self.assertNotIn(b"secret", (self.folder/"p3.log").read_bytes())

    def test_record_arms_are_private_and_isolated(self):
        exe = self.folder/"patched/build/Release/Rayman2.exe"
        exe.parent.mkdir(parents=True)
        exe.write_bytes(b"fixture")
        workdirs = set()

        async def fake(work, folder, ticks, profile, arm):
            self.assertNotIn(work, workdirs)
            workdirs.add(work)
            self.assertEqual(folder.name, arm)
            self.assertEqual(list(work.iterdir()), [])
            self.assertEqual(Path(os.environ["OSO_PROFILE"]), work/"profile")
            self.assertEqual(Path(os.environ["OSO_INPUT_AUDIT"]), folder)
            self.assertEqual(os.environ["OSO_AI_WATCH"], "1,37,36")
            self.assertFalse(any(k in os.environ for k in ("OSO_TEST_EXIT", "R2_REGRESS_INPUT", "R2_RUN_BOX")))

        with patch.object(ride, "ROOT", self.folder), patch.object(ride, "layout"), \
                patch.object(ride, "session", fake), patch.dict(os.environ, OSO_PROFILE="original",
                OSO_TEST_EXIT="1", R2_REGRESS_INPUT="forced", R2_RUN_BOX="original"):
            folder = ride.record()
            self.assertEqual(os.environ["OSO_PROFILE"], "original")
            self.assertEqual(json.loads((folder/"route.json").read_text())["mode"], "direct")
            self.assertEqual(len(workdirs), 4)
            self.assertTrue(all(not w.exists() for w in workdirs))


if __name__ == "__main__":
    unittest.main()
