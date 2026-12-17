"""Synthetic socket/native journals only. python -B -m unittest qa.test_shell_flight"""
import asyncio
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock

from qa import shell_flight as flight


def write(path, lines):
    path.write_text("\n".join(lines)+"\n", encoding="ascii")


def capture(folder, name, outcome="budget", response=None, ticks=126):
    """Emit the wire formats independently of the recorder and its parsers."""
    path = folder / name
    path.mkdir(exist_ok=True)
    seat = int(name[1]) if name.startswith("p") else 1
    mask = 0 if name == "neutral" else 8 if name == "right" else 4
    if response is None:
        response = {"left": -.03, "right": .03}.get(name, 0)
    natural = outcome == "natural"
    host, native = [], []
    peers = {i: [f"ID {i}", "INPUTT 1 0 0", "TIMED 1", "ROSTER 15",
                 "GENERATIONS 1 2 3 4", "LEVEL 1 Astro_10"] for i in range(1, 5)}
    base = visit = 0
    for t in range(1, ticks+1):
        local = t-base
        if local == 1:
            visit += 1
            crash = {"left": 165, "right": 161}.get(name, 153) if visit == 1 else 153
            clock, ai, life = [], [], ["PAUSE 1 1 0"]
            events = ["VISIT 1 Astro_10", "EDGE 1 Astro_10 14 11 13 0 1 21",
                      "EDGE 2 Astro_10 14 11 13 0 21 13", "EDGE 2 Astro_10 14 11 13 1 1 3",
                      "EDGE 2 Astro_10 1 0 0 0 10 11"]
        source = (t-1)//3*3
        seq = 1+source//3
        key = mask if 60 <= source < 84 else 0
        pilot = key if seat == 1 else 0
        if local == 2:
            clock.append("BOOL 2 Astro_10:14:obus:MIC_Obus_Comple 32 0 1 0")
            ai.append("Astro_10 2 14 1 eProc_SetMainActor -1")
        clock.append(f"LEVEL {t} {local} Astro_10")
        if not natural or local < crash:
            for axis in (0, int(bool(pilot))):
                ai.extend([f"Astro_10 {local} 14 1 eFunc_AbsoluteValue -1",
                           f"Astro_10 {local} 14 1 eCond_Greater {axis}"])
        dead = 0
        if natural:
            if local == crash:
                events.extend([f"EDGE {local} Astro_10 14 11 13 0 13 12",
                               f"EDGE {local} Astro_10 14 11 13 0 12 20"])
                ai.append(f"Astro_10 {local} 14 1 eProc_SetMainActor -1")
            if local == crash+33:
                ai.append(f"Astro_10 {local} 14 1 eProc_PlayerIsDeadWithPlacement -1")
                life.extend([f"DEATH {local-1} 15", f"LIFE {local} 15 0 0 0 4"])
            if local >= crash+33:
                dead = 15
            if local == crash+122:
                events.append(f"BOUNDARY {t} WIPE Astro_10 0")
        if 116 <= t and outcome == "death":
            dead = 1
        if 116 <= t <= 120 and outcome == "wipe":
            dead = 15
        if t == 116 and dead:
            life.append("DEATH 115 1")
            events.append("EDGE 115 Astro_10 14 11 13 0 13 12")
        if local % 60 == 0 and not dead:
            life.append(f"LIFE {local} 0 0 0 0 0")
        if t == 120 and outcome == "exit":
            ai.append("Astro_10 120 35 1 eProc_ChangeMap -1")
            events.append("BOUNDARY 120 EXIT Mapmonde 0")
        if t == 120 and outcome == "wipe":
            events.append("BOUNDARY 120 WIPE Astro_10 0")
        x = .3*(min(local, crash) if natural else local)
        y = response*max(0, min(t-60, 24)) if visit == 1 else 0
        sample = seq if source and not dead else 0
        entity = (f"1 0 14,obus,MIC_Obus_Comple,46,12,30,{x:.6g},{y:.6g},100"
                  if local < 3 or (natural and local > crash) else "0 0")
        occupants = "2 1 1 14"
        if local < 3:
            occupants = "1 0 0 0"
        elif (outcome in ("wipe", "death") and local >= 115) or (natural and local == crash):
            occupants = "3 0 0 0"
        vehicle = [] if outcome == "exit" and t > 120 else [
            f"VEHICLE {t} 14 11 13 {occupants} {x} {y} 100 32767 0 0 0 32767 0 65538 12 30"]
        if natural and local > crash:
            vehicle = [f"VEHICLE {t}" + " 0"*19]
        health = 0 if natural and dead else 12
        common = [f"EXTRA {t} 12 0 1 100 {health} 30 0 2 100 {health} 30", f"MAXHP {t} 30 30",
                  f"SCENE {t} 0", f"EGATE {t} 0", f"KEYS {t} {pilot} 0 0 0 1 2 3 4 0 0 0 0"]
        pair = [f"STATE {t} {x} {y} 100 1 0 0 100", f"WORLD {t} {health} {health} {entity}"]
        host += [f"LIFE {t} {dead} 0 0 0 0", *common, *vehicle, f"OWNERS {t} 1 2 3 4",
                 f"SAMPLES {t} {int(bool(sample))} {sample} 0 0 0 0 0 0", *pair]
        for i, peer in peers.items():
            native.append(f"POLL {t} {i} {seq} {i} {key if seat == i else 0} 0 OK 0")
            if t == 121 and outcome == "exit":
                peer.append("LEVEL 121 Mapmonde")
            peer += [f"LIFE {t} {dead} 0", *common, f"ACTIVE {t} 15", *vehicle,
                     f"SAMPLE {t} {sample if i == 1 else 0}", *pair]
            if t % 3 == 0:
                send = mask if seat == i and 60 <= t < 84 else 0
                peer.append(f"INPUTT {seq+1} {send} {t}")
        native.append(f"FRAME {t} {t}")
        if t == ticks or events[-1].startswith("BOUNDARY "):
            if outcome == "exit" and visit == 2:
                events = ["VISIT 1 Mapmonde"]
                clock = [f"LEVEL {n} {n-120} Mapmonde" for n in range(121, ticks+1)]
                ai = ["Mapmonde 1 1 1 eProc_None -1"]
            write(path/f"{visit:02}.trace", events)
            write(path/f"{visit:02}.trace.ai", ai)
            write(path/f"{visit:02}.interaction.log", clock)
            write(path/f"{visit:02}.life.log", life)
            base = t
    write(path/"session.world.log", host)
    write(path/"native.input.log", native)
    for i, peer in peers.items():
        write(path/f"p{i}.log", peer)


class ShellFlightTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.plan = dict(level="Astro_10", mode="direct", ticks=126, guests=False, sna=flight.SHA)
        (self.folder/"route.json").write_text(json.dumps(self.plan))
        for name in ("left", "neutral", "right"):
            capture(self.folder, name)

    def edit(self, relative, before, after):
        path = self.folder / relative
        data = path.read_text()
        self.assertIn(before, data)
        path.write_text(data.replace(before, after))

    def vehicle_row(self, relative, tick, change):
        path = self.folder / relative
        lines = path.read_text().splitlines()
        index = next(i for i, row in enumerate(lines) if row.startswith(f"VEHICLE {tick} "))
        row = lines.pop(index)
        if change == "late":
            index = next(i for i, line in enumerate(lines) if line.startswith(f"STATE {tick} "))+1
            lines.insert(index, row)
        elif change == "duplicate":
            lines[index:index] = [row, row]
        elif change != "missing":
            before, after = change
            self.assertIn(before, row)
            lines.insert(index, row.replace(before, after, 1))
        write(path, lines)

    def reject(self, label):
        result = flight.inspect(self.folder)
        self.assertFalse(result["passed"])
        self.assertIn(label, result["errors"])
        return result

    def test_subscriptions_on_each_recorder_socket(self):
        logs = self.folder/"subscriptions"
        logs.mkdir()
        for i in range(1, 5):
            writer = Mock(drain=AsyncMock())
            peer = SimpleNamespace(slot=i, seq=0, writer=writer,
                                   reader=Mock(readline=AsyncMock(return_value=b"")))
            asyncio.run(flight.stream(peer, logs, (0, 0)))
            commands = b"".join(c.args[0] for c in writer.write.call_args_list).splitlines()
            self.assertLess(commands.index(b"VEHICLE"), commands.index(b"INPUTT 1 0 0"))

    def test_paired_steering_and_staged_passengers(self):
        self.plan["guests"] = True
        (self.folder/"route.json").write_text(json.dumps(self.plan))
        for i in (2, 3, 4):
            capture(self.folder, f"p{i}")
        result = flight.audit(self.folder)
        self.assertEqual(result["arms"]["neutral"]["outcome"], "budget")
        self.assertEqual(result["arms"]["right"]["held"], [61, 84])
        self.assertGreater(result["steering"]["right"]["cross_track"], .5)
        self.assertEqual(result["arms"]["p4"]["samples"][3], 0)
        self.assertEqual(result["arms"]["left"]["vehicle"]["headers"],
                         [(1, [14, 11, 13, 1, 0, 0, 0]), (3, [14, 11, 13, 2, 1, 1, 14])])
        capture(self.folder, "p4", response=.02)
        self.reject("p4/leak")

    def test_death_wipe_and_exit_are_distinct(self):
        for name, outcome in (("neutral", "death"), ("left", "wipe"), ("right", "exit")):
            capture(self.folder, name, outcome)
        result = flight.audit(self.folder)
        self.assertEqual({name: row["outcome"] for name, row in result["arms"].items()},
                         {"neutral": "death", "left": "wipe", "right": "exit"})
        self.edit("right/01.trace.ai", "120 35", "120 36")
        self.edit("neutral/01.life.log", "DEATH 115 1", "UNOWNED 115")
        self.edit("left/01.trace", "WIPE", "TEST_EXIT")
        result = self.reject("right/native")
        self.assertIn("neutral/native", result["errors"])
        self.assertIn("left/native", result["errors"])

    def test_crash_clock_restarts_with_each_mount(self):
        capture(self.folder, "left", "wipe")
        mounted = "EDGE 2 Astro_10 1 0 0 0 10 11"
        self.edit("left/02.trace", mounted, mounted+"\nEDGE 5 Astro_10 14 11 13 0 13 12")
        for log in ["session.world.log", "p1.log", "p2.log", "p3.log", "p4.log"]:
            self.vehicle_row("left/"+log, 125, ("2 1 1 14", "3 0 0 0"))
            self.vehicle_row("left/"+log, 126, ("2 1 1 14", "3 0 0 0"))
        row = flight.audit(self.folder)["arms"]["left"]
        self.assertEqual(row["crash_edges"], [115, 125])
        self.assertEqual([f["start"] for f in row["vehicle"]["flights"]], [3, 123])
        self.edit("left/02.trace", "EDGE 5 ", "EDGE 6 ")
        self.reject("left/vehicle")

    def test_natural_720_two_wipes_then_a_partial_third_crash(self):
        self.plan.update(ticks=720, guests=True)
        (self.folder/"route.json").write_text(json.dumps(self.plan))
        for name in ("neutral", "left", "right", "p2", "p3", "p4"):
            capture(self.folder, name, "natural", ticks=720)
        arms = flight.audit(self.folder)["arms"]
        self.assertEqual(arms["neutral"]["rides"], [
            dict(mount=3, outcome="wipe", crash=153, death=186, wipe=275),
            dict(mount=278, outcome="wipe", crash=428, death=461, wipe=550),
            dict(mount=553, outcome="budget", crash=703)])
        self.assertEqual(arms["left"]["crash_edges"], [165, 440, 715])
        self.assertEqual([f["start"] for f in arms["right"]["vehicle"]["flights"]], [3, 286, 561])
        for name in ("p2", "p3", "p4"):
            self.assertEqual(arms[name]["rides"], arms["neutral"]["rides"])

        # Checks after the first engine must still bind every socket, the
        # live owner, the actual release and the new passenger staging.
        self.edit("neutral/p4.log", "LIFE 461 15 0", "LIFE 461 1 0")
        self.edit("left/session.world.log", "OWNERS 563 1", "OWNERS 563 9")
        self.edit("right/session.world.log", "WORLD 284 12 12", "WORLD 284 0 12")
        self.edit("p2/session.world.log", "WORLD 429 12 12 1 0 14,", "WORLD 429 12 12 1 0 15,")
        self.edit("p3/session.world.log", "EXTRA 554 12 0 1 100", "EXTRA 554 12 0 1 101")
        self.vehicle_row("p4/session.world.log", 553, ("2 1 1 14", "1 0 0 0"))
        errors = self.reject("neutral/p4")["errors"]
        for label in ("left/flight", "right/flight", "p2/vehicle", "p3/vehicle", "p4/vehicle"):
            self.assertIn(label, errors)

    def test_shell_loss_requires_one_exact_native_chain_in_each_process(self):
        capture(self.folder, "neutral", "natural", ticks=720)
        path = self.folder/"neutral"
        frames = flight.host_frames(path)
        for filename, before, after in (
                ("01.trace", "0 12 20", "0 12 19"),
                ("02.trace", "EDGE 153 Astro_10 14 11 13 0 12 20\n", ""),
                ("02.trace.ai", "153 14 1 eProc_SetMainActor", "154 14 1 eProc_SetMainActor"),
                ("02.trace.ai", "186 14 1 eProc_Player", "186 1 1 eProc_Player"),
                ("02.trace.ai", "186 14 1 eProc_Player", "185 14 1 eProc_Player"),
                ("02.trace.ai", "eProc_PlayerIsDeadWithPlacement", "eProc_PlayerIsDead"),
                ("02.life.log", "DEATH 185 15", "UNOWNED 185"),
                ("02.life.log", "DEATH 185 15", "DEATH 185 1"),
                ("02.life.log", "DEATH 185 15", "DEATH 460 15"),
                ("02.life.log", "DEATH 185 15", "DEATH 185 15\nDEATH 185 15"),
                ("02.life.log", "DEATH 185 15", "DEATH 185 2\nDEATH 185 15"),
                ("02.life.log", "LIFE 186 15", "LIFE 186 1"),
                ("02.life.log", "LIFE 186 15", "LIFE 186 0 0 0 0 0\nLIFE 186 15"),
                ("02.trace", "BOUNDARY 550 WIPE", "BOUNDARY 275 WIPE"),
                ("02.trace", "BOUNDARY 550 WIPE Astro_10 0\n", ""),
                ("03.trace", "0 21 13", "0 21 12"),
                ("03.interaction.log", "32 0 1 0", "32 1 0 0"),
                ("03.trace.ai", "2 14 1 eProc_SetMainActor", "2 1 1 eProc_SetMainActor"),
                ("03.life.log", "PAUSE 1 1 0", "UNOWNED 14"),
                ("03.life.log", "PAUSE 1 1 0", "DEATH 155 15")):
            with self.subTest(filename=filename, after=after):
                original = (path/filename).read_bytes()
                self.edit("neutral/"+filename, before, after)
                try:
                    with self.assertRaises(ValueError):
                        flight.native(path, frames, {})
                finally:
                    (path/filename).write_bytes(original)

    def test_shell_loss_rejects_bad_wire_mask_hp_sample_or_missing_remount(self):
        capture(self.folder, "neutral", "natural", ticks=720)
        path = self.folder/"neutral"
        frames = flight.host_frames(path)
        for tick, kind, value in ((185, "LIFE", "15 0 0 0 0"), (186, "LIFE", "0 0 0 0 0"),
                                  (465, "LIFE", "1 0 0 0 0"), (549, "LIFE", "0 0 0 0 0"),
                                  (550, "LIFE", "15 0 0 0 1"), (551, "LIFE", "15 0 0 0 0"),
                                  (470, "SAMPLES", "1 157 0 0 0 0 0 0"),
                                  (471, "WORLD", "0 1 0 0")):
            with self.subTest(tick=tick, kind=kind), self.assertRaises(ValueError):
                altered = {**frames, tick: {**frames[tick], kind: value.split()}}
                flight.native(path, altered, {})
        (path/"03.trace").unlink()
        with self.assertRaisesRegex(ValueError, "Unconfirmed"):
            flight.native(path, {t: f for t, f in frames.items() if t <= 550}, {})

    def test_shell_release_and_wipe_must_occur_on_their_exact_wire_ticks(self):
        capture(self.folder, "neutral", "natural", ticks=300)
        path = self.folder/"neutral"
        frames = flight.host_frames(path)
        report = {}
        flight.native(path, frames, report)
        delayed = {**frames, 154: {**frames[154], "VEHICLE": frames[153]["VEHICLE"]}}
        with self.assertRaisesRegex(ValueError, "phase 0"):
            flight.vehicle(delayed, report)
        # Move the boundary AND both process clocks together, keeping 15->0
        # and a valid fresh mount. The dead interval is now only 89 frames.
        self.edit("neutral/01.trace", "BOUNDARY 275", "BOUNDARY 274")
        self.edit("neutral/01.interaction.log", "LEVEL 275 275 Astro_10\n", "")
        write(path/"02.interaction.log", ["BOOL 2 Astro_10:14:obus:MIC_Obus_Comple 32 0 1 0",
                                        *(f"LEVEL {t} {t-274} Astro_10" for t in range(275, 300))])
        shortened = {t: frames[t if t < 275 else t+1] for t in range(1, 300)}
        with self.assertRaisesRegex(ValueError, "mistimed"):
            flight.native(path, shortened, {})

    def test_no_party_credit_for_an_unrelated_pilot_death(self):
        capture(self.folder, "neutral", "wipe")
        capture(self.folder, "left", "death")
        self.edit("neutral/01.life.log", "DEATH 115 1", "DEATH 115 15")
        self.edit("left/01.life.log", "DEATH 115 1", "DEATH 115 1\nDEATH 115 4")
        self.assertIn("left/native", self.reject("neutral/native")["errors"])

    def test_missing_vehicle_still_diagnoses_direct_flight(self):
        for log in ["session.world.log", "p1.log", "p2.log", "p3.log", "p4.log"]:
            path = self.folder/"neutral"/log
            write(path, [r for r in path.read_text().splitlines() if not r.startswith("VEHICLE ")])
        cmd = [sys.executable, "-B", "-m", "qa.shell_flight", "--capture", str(self.folder)]
        strict = subprocess.run(cmd, capture_output=True, text=True)
        self.assertEqual(strict.returncode, 1, strict.stderr)
        diagnostic = subprocess.run(cmd+["--diagnose"], capture_output=True, text=True, check=True)
        result = json.loads(diagnostic.stdout)
        self.assertEqual(result, json.loads(strict.stdout))
        self.assertFalse(result["passed"])
        self.assertIn("Missing VEHICLE", result["errors"]["neutral/vehicle"])
        self.assertEqual(result["arms"]["neutral"]["vehicle"]["missing"], 126)
        self.assertGreater(result["steering"]["right"]["cross_track"], .5)

    def test_order_and_tick_on_host_and_each_socket(self):
        self.vehicle_row("neutral/session.world.log", 60, "late")
        self.vehicle_row("left/p1.log", 3, "missing")
        self.vehicle_row("left/p2.log", 4, "late")
        self.vehicle_row("left/p3.log", 5, "duplicate")
        self.vehicle_row("left/p4.log", 6, ("VEHICLE 6 ", "VEHICLE 7 "))
        self.vehicle_row("right/p4.log", 112, ("65538", "65539"))
        result = self.reject("neutral/host")
        for label in ["left/p1", "left/p2", "left/p3", "left/p4", "right/p4"]:
            self.assertIn("VEHICLE", result["errors"][label])

    def test_wrong_phase_profile_or_ownership_despite_unanimous_sockets(self):
        for log in ["session.world.log", "p1.log", "p2.log", "p3.log", "p4.log"]:
            self.vehicle_row("neutral/"+log, 3, ("2 1 1 14", "1 0 0 0"))
            self.vehicle_row("left/"+log, 51, ("14 11 13", "19 13 18"))
            self.vehicle_row("right/"+log, 117, ("2 1 1 14", "2 1 9 14"))
        result = self.reject("neutral/vehicle")
        self.assertEqual(set(result["errors"]), {"neutral/vehicle", "left/vehicle", "right/vehicle"})

    def test_pilot_mask_and_unconfirmed_crash(self):
        for name, occupants in [("neutral", "2 2 2 13"), ("left", "2 1 1 6"), ("right", "3 0 0 0")]:
            self.vehicle_row(name+"/session.world.log", 116, ("2 1 1 14", occupants))
        result = self.reject("neutral/vehicle")
        self.assertIn("left/vehicle", result["errors"])
        self.assertIn("right/vehicle", result["errors"])

    def test_physical_main_match_and_geometry(self):
        self.vehicle_row("neutral/session.world.log", 50, ("32767 0 0 0 32767 0", "32767 0 0 32767 0 0"))
        self.vehicle_row("left/session.world.log", 2, ("12 30", "11 30"))
        self.vehicle_row("right/session.world.log", 70, ("21.0", "20.7"))
        result = self.reject("neutral/host")
        self.assertIn("VEHICLE", result["errors"]["neutral/host"])
        self.assertIn("pre-mount", result["errors"]["left/vehicle"])
        self.assertIn("position", result["errors"]["right/vehicle"])

    def test_shell_hp_and_staged_guests_through_end_of_flight(self):
        self.vehicle_row("neutral/session.world.log", 114, ("12 30", "12 31"))
        self.edit("left/session.world.log", "EXTRA 115 12 0 1 100", "EXTRA 115 12 0 1 101")
        self.edit("right/session.world.log", "SAMPLES 115 1 39 0 0", "SAMPLES 115 1 39 2 39")
        self.edit("right/p2.log", "SAMPLE 115 0", "SAMPLE 115 39")
        result = self.reject("neutral/vehicle")
        self.assertIn("HP", result["errors"]["neutral/vehicle"])
        self.assertIn("staged", result["errors"]["left/vehicle"])
        self.assertIn("staged", result["errors"]["right/vehicle"])

    def test_unanimous_teleport_or_stall_after_steering(self):
        for log in ["session.world.log", "p1.log", "p2.log", "p3.log", "p4.log"]:
            self.edit("neutral/"+log, " 36.0 0 100", " 136.0 0 100")
            path = self.folder/"left"/log
            lines = path.read_text().splitlines()
            for i, line in enumerate(lines):
                fields = line.split()
                if fields[0] in ("STATE", "VEHICLE") and int(fields[1]) >= 109:
                    fields[2 if fields[0] == "STATE" else 9] = "32.4"
                    lines[i] = " ".join(fields)
            write(path, lines)
        result = self.reject("neutral/vehicle")
        self.assertIn("Discontinuous", result["errors"]["neutral/vehicle"])
        self.assertIn("Stalled", result["errors"]["left/vehicle"])

    def test_startup_and_motion_do_not_establish_steering(self):
        capture(self.folder, "right", response=0)
        self.reject("steering")
        capture(self.folder, "right", response=-.03)
        self.reject("steering")
        capture(self.folder, "right", response=1.6)
        self.reject("right/flight")

    def test_preexisting_divergence(self):
        for log in ["session.world.log", "p1.log", "p2.log", "p3.log", "p4.log"]:
            self.edit("left/"+log, "STATE 40 12.0 -0.0", "STATE 40 12.0 -0.1")
            self.edit("left/"+log, "14 12.0 -0.0 100", "14 12.0 -0.1 100")
        self.reject("left/approach")

    def test_missing_native_evidence(self):
        self.edit("neutral/01.trace", "14 11 13 0 1 21", "14 11 12 0 1 21")
        self.edit("left/01.interaction.log", "32 0 1 0", "32 1 0 0")
        self.edit("right/01.trace.ai", "eProc_SetMainActor", "eProc_ActivateObject")
        result = self.reject("neutral/native")
        self.assertIn("left/native", result["errors"])
        self.assertIn("right/native", result["errors"])

    def test_old_host_exposes_hero_and_steering_alone_cannot_pass(self):
        self.edit("left/session.world.log", "WORLD 3 12 12 0 0",
                  "WORLD 3 12 12 1 0 1,rayman,YLT_RaymanModel,46,12,30,0,0,0")
        result = self.reject("left/flight")
        self.assertIn((3, ["1"]), result["arms"]["left"]["world_swap"])

    def test_echoes_without_shell_reads_or_mailbox_binding(self):
        self.edit("neutral/01.trace.ai", "eFunc_AbsoluteValue", "eCond_Equal")
        self.edit("left/native.input.log", "POLL 65 1 22 1 4", "POLL 65 1 22 2 4")
        self.edit("right/p1.log", "INPUTT 22 8 63", "INPUTT 22 4 63")
        result = self.reject("neutral/native")
        self.assertIn("left/p1", result["errors"])
        self.assertIn("right/p1", result["errors"])

    def test_motion_without_horizontal_axis_is_not_steering(self):
        self.edit("left/01.trace.ai", "eCond_Greater 1", "eCond_Greater 0")
        result = self.reject("left/native")
        self.assertIn("horizontal-axis", result["errors"]["left/native"])

    def test_loss_of_one_frame_one_lease_or_one_socket(self):
        self.edit("neutral/p3.log", "ACTIVE 116 15\n", "")
        self.edit("left/session.world.log", "OWNERS 112 1 2 3 4", "OWNERS 112 1 2 3 9")
        (self.folder/"right/p2.log").unlink()
        result = self.reject("neutral/p3")
        self.assertIn("left/flight", result["errors"])
        self.assertIn("right/p2", result["errors"])
        self.assertRaises(ValueError, flight.audit, self.folder)

    def test_guest_hp_dip_after_pulse_and_partial_world(self):
        self.edit("right/session.world.log", "EXTRA 119 12 0 1 100 12", "EXTRA 119 12 0 1 100 11")
        self.edit("neutral/session.world.log", "WORLD 5 12 12 0 0", "WORLD 5 12 12 0 1")
        result = self.reject("right/flight")
        self.assertIn("neutral/flight", result["errors"])

    def test_duplicate_or_truncated_frames_fail_closed(self):
        self.edit("neutral/session.world.log", "SCENE 5 0", "SCENE 5 0\nSCENE 5 0")
        self.edit("right/p4.log", "WORLD 126 12 12 0 0\n", "")
        self.edit("left/session.world.log", "STATE 60 18.0", "STATE 60 nan")
        result = self.reject("neutral/host")
        self.assertIn("left/host", result["errors"])
        self.assertIn("right/p4", result["errors"])


if __name__ == "__main__":
    unittest.main()
