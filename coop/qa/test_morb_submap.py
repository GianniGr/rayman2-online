"""Offline only: python -B -m unittest qa.test_morb_submap."""
import contextlib
import hashlib
import io
import json
import math
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from qa import morb_submap as route


OWNERS = "21 22 23 24"
LAST = 384
WORLD = "session-a.world.log"
# Independent regression-field values for 02/00, 03/01 and 03/00.
CHOICES = {128: (4, "979ae9e7"), 129: (7, "6d71253f"), 130: (6, "71986f7e")}


def fixture(uid=130, frozen=0, follow=0):
    """120 wire == 127 native. Step east from 12.35 away to 5.10,
    then cross inside the strict radius during the native update."""
    rule, checksum = CHOICES[uid]
    plan = dict(mode="direct", level="Morb_10", players=4, ticks=LAST, axis=16385,
                watch="128,129,130", sna=route.retail.SHA256, host="a"*64)
    files = {"route.json": [json.dumps(plan)], "game.log": ["# level Morb_10"],
             "a.trace": ["VISIT 8 Morb_10", f"EDGE 127 Morb_10 {uid} 35 51 0 1 2", "PLACED 127 15 15"],
             "a.interaction.log": [], "a.life.log": [], "a.heading.log": [], "a.movement.log": [],
             "native.input.log": [], "relay.input.log": [], WORLD: []}
    files["a.trace.ai"] = [f"Morb_10 127 {uid} {op}" for op in (
        "1 eFunc_DistanceToPerso -1", "1 MORB_RANGE_SEAT 2", "1 eCond_Lesser 1",
        "1 eProc_ChangeMyComport -1", "2 eProc_SetHitPointsInit -1", "2 eCond_Equal 0",
        f"{rule} eCond_Equal 1", f"{rule} eProc_ChangeMap -1", f"{rule} MORB_REQUEST_SEAT 2")]
    for seat in route.SEATS:
        files[f"p{seat}.log"] = [f"ID {seat}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1",
                                 "ROSTER 15", "GENERATIONS "+OWNERS, "LEVEL 1 Morb_10"]
    keys, prev = [0]*4, None
    for t in range(1, LAST+1):
        level = "Morb_10" if t < 120 else "morb_10"
        sub = "4b95f515" if t < 120 else checksum
        files["game.log"].append(f"{t+58} 0123456789abcdef mode=9 lvl={level} "
                                 f"tmr.trame={route.digest(t+8)} eng.submap={sub}")
        files["a.interaction.log"].append(f"LEVEL {t} {t+7} {level}")
        xyz = []
        for seat, (dx, dy) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0)), 1):
            if t < 120:
                x, y, z = route.SWITCH[uid]
                x -= 12.35
                if seat == 2:
                    x += max(0, t-90)*.25
            else:
                x, y, z = route.LINK[uid]
                distance = min(24, max(0, t-150-(seat-1)*54))*.1 if seat != frozen else 0
                x += distance*dx
                y += distance*dy
                if seat == follow:
                    y -= min(24, max(0, t-150))*.1
            xyz.append(f"{x:.3f} {y:.3f} {z:.3f}")
        common = [f"MAXHP {t} 30 30", f"SCENE {t} 0", f"EGATE {t} 0",
                  f"EXTRA {t} 12 {xyz[2]} 12 30 {xyz[3]} 12 30",
                  f"KEYS {t} "+" ".join(map(str, keys))+" 1 2 3 4 0 0 0 0"]
        pair = [f"STATE {t} {xyz[0]} 1 {xyz[1]}", f"WORLD {t} 12 12 0 0"]
        seq = (t-1)//3+1
        samples = []
        for seat in route.SEATS:
            i = seat-1
            key = keys[i]
            applied = seq if t > 3 else 0
            samples.extend([20+seat, applied] if applied else [0, 0])
            if applied:
                files["native.input.log"].append(f"POLL {t} {seat} {seq} {20+seat} {key} 0 OK 0")
            if seat > 1 and prev:
                files["a.movement.log"].append(
                    f"MOVE1 {t} {seat} {100+seat} {level} {key} 29439 {key} 767 1 0 {prev[i]}")
            if key:
                files["a.heading.log"].append(
                    f"HEADING1 {t} {seat} {100+seat} {level} {key} {20+seat} {seq} 16385 0 1")
            lines = files[f"p{seat}.log"]
            lines.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", f"SAMPLE {t} {applied}", *pair])
            if t % 3 == 0 and t < LAST:
                mask = 4 if seat == 2 and 90 <= t < 120 else 0
                if 0 <= t-150-i*54 < 24:
                    mask = (1, 4, 2, 8)[i]
                keys[i] = mask
                lines.append(f"INPUTT {seq+1} {mask} {t} 16385")
                files["relay.input.log"].extend([
                    f"RECV {t} {seat} {20+seat} {seq+1} {mask} {t} {t} OK",
                    f"COMMIT {t} {seat} {20+seat} {seq+1} {mask} {t} {20+seat} OK"])
        files[WORLD].extend([f"LIFE {t} 0 0 0 0 0", *common, f"OWNERS {t} {OWNERS}",
                             f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
        files["native.input.log"].append(f"FRAME {t} {t}")
        prev = xyz
    return {name: "".join(row+"\n" for row in lines) for name, lines in files.items()}


def frame(point, *actors):
    return dict(STATE=[*point, 1, *point], EXTRA=[12, *point, 12, 30, *point, 12, 30],
                WORLD=[12, 12, len(actors), 0, *actors], MAXHP=[30, 30],
                SCENE=["0"], EGATE=["0"], LIFE=["0"]*5, KEYS=["0"]*12)


def dock_frame(point, *decks, key=0, clip=2):
    f = frame(point, *(f"{uid},tonneau_vase,OLD_tonneau_{'vas' if uid in (21, 28, 56) else 'res'},46,0,0,{x},{y},{z}"
                       for uid, (x, y, z) in decks))
    f["KEYS"][1] = str(key)
    f["KEYS"][9] = str(clip << 16)
    return f


def platforms(f, *masks):
    f["PLATFORM"] = [str(len(masks)), *(f"{uid},32767,0,0,0,32767,0,R{mask}" for uid, mask in masks)]
    return f


def pontoon_frame(p, rider=0, key=0, clip=2):
    f = dock_frame(p, *route.LOWER.items(), key=key, clip=clip)
    for uid, (x, y, z) in route.POSTS.items():
        f["WORLD"].append(f"{uid},ponton,OLD_ponton,14,0,0,{x},{y},{z}")
    f["WORLD"][2] = len(f["WORLD"])-4
    return platforms(f, *((uid, 2 if rider == uid else 0) for uid in (*route.POSTS, *route.LOWER)))


def gate_frame(point, height, *, shooter=(-13956, 4799.5, 13356.1), yaw=16385):
    f = dock_frame(point, (22, route.DOCK[22]))
    f["WORLD"].append("53,engrenage,SUN_engrenage,46,0,0,-13944.8,4799.54,13355.5")
    if height is not None:
        f["WORLD"].append(f"54,grille,SUN_grillio,46,0,0,-13934.7,4824.78,{height}")
    f["WORLD"][2] = len(f["WORLD"])-4
    f["EXTRA"][1:4] = shooter
    f["KEYS"][6] = str(yaw)
    return f


class EntranceTest(unittest.TestCase):
    def test_r15_raw_replay(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-8z_ckhes"
        if not folder.is_dir():
            self.skipTest("r15 capture not installed")
        report = route.inspect(folder)
        self.assertEqual(report["revision"], 1)
        self.assertEqual(report["errors"], ["ValueError: Lost hero or owner at 281"])
        self.assertEqual(report["attempts"], [])
        self.assertEqual(report["p2_health"][1][:2], (177, 7))
        self.assertAlmostEqual(report["p2_health"][1][2][2], 13350.785, places=2)
        self.assertTrue(report["peer_agreement"])
        frames = route.host_frames(folder)
        pilot = route.Pilot(report["revision"])
        new = route.Pilot()
        self.assertEqual(new.command(90, frames[90]), (2, 0))
        self.assertEqual(new.command(126, frames[126]), (2, 2))
        self.assertEqual(pilot.command(126, frames[126]), (2, 4))

    def test_r19_raw_replay(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-5ujfoapa"
        if not folder.is_dir():
            self.skipTest("r19 capture not installed")
        report = route.inspect(folder)
        self.assertEqual((report["revision"], report["ticks"]), (2, 7200))
        self.assertFalse(report["passed"])
        self.assertTrue(report["peer_agreement"])
        self.assertEqual(report["errors"], ["ValueError: Lost hero or owner at 755"])
        self.assertEqual(report["entrance"][0][:3], (417, "jump", 22))
        self.assertEqual(report["p2_jump_presses"], [419, 458])
        gate = report["grille"]
        self.assertEqual((gate["stall"], gate["peak"][0]), (532, 13348.7))
        self.assertIsNone(gate["first_fire"])
        self.assertIsNone(gate["crossing"])
        self.assertEqual(report["p2_health"][1][:2], (651, 7))
        self.assertEqual(report["barrel_ai"][22]["checks"], 7198)
        self.assertIsNone(report["barrel_ai"][22]["first_true"])
        deck = report["decks"][22]
        self.assertEqual(deck["level"][0], 578)
        self.assertAlmostEqual(deck["level"][1], 5.315, places=3)
        self.assertIsNone(deck["grounded"])
        self.assertIsNone(deck["ride"])
        # Feed the exact closed-gate approach to the new controller.
        pilot = route.Pilot()
        frames = route.host_frames(folder)
        keys = {t: pilot.inputs(t, frames[t]) for t in range(90, 418, 3)}
        self.assertEqual(keys[126], (2, 2, 1, 0))
        self.assertEqual(keys[417][1], 0)
        self.assertFalse(pilot.entrance.events)

    def test_r20_raw_replay(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-ln_p954s"
        if not folder.is_dir():
            self.skipTest("r20 capture not installed")
        report = route.inspect(folder)
        self.assertEqual((report["revision"], report["ticks"]), (3, 7200))
        self.assertFalse(report["passed"])
        self.assertTrue(report["peer_agreement"])
        self.assertEqual(report["errors"], ["ValueError: Missing unique native switch edge"])
        self.assertEqual(report["grille_ai"]["accepted"], [407, 439, 459, 495, 515, 547, 567, 603])
        gate = report["grille"]
        self.assertEqual((gate["shots"][0], gate["first_lift"], gate["first_clear"],
                          gate["crossing"][0]), ((380, 3), 412, 514, 707))
        self.assertEqual(report["p2_jump_presses"], [580, 619])
        self.assertEqual([event[:3] for event in report["entrance"]], [(579, "jump", 22)])
        self.assertEqual(report["barrel_ai"][22]["through"], 1543)
        deck = report["decks"][22]
        self.assertEqual((deck["level"][0], deck["latch"], deck["grounded"]), (779, 781, 804))
        self.assertEqual(deck["ride"][:2], (804, 830))
        self.assertAlmostEqual(deck["ride"][2], 2.042, places=3)
        self.assertEqual(deck["linked_steps"], 6419)
        self.assertIsNone(report["decks"][20]["ride"])
        for key in ("attempts", "switch_edges", "calls", "placements"):
            self.assertEqual(report[key], [])

        # Compare only the identical prefix: r20 cannot predict the outcome
        # of the first new movement command.
        frames = route.host_frames(folder)
        old, new = route.Pilot(3), route.Pilot(4)
        for t in range(3, 1575, 3):
            self.assertEqual(old.inputs(t, frames[t]), new.inputs(t, frames[t]), t)
        self.assertEqual(new.entrance.events[-1][:3], (807, "ride", 22))
        self.assertEqual(old.inputs(1575, frames[1575]), (0, 0, 0, 0))
        self.assertEqual(new.inputs(1575, frames[1575]), (0, 6, 0, 0))

    def test_r20_transfer_replay_and_detachment(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-6oninrcj"
        if not folder.is_dir():
            self.skipTest("r20 transfer capture not installed")
        report = route.inspect(folder)
        self.assertEqual((report["revision"], report["ticks"]), (4, 7200))
        self.assertTrue(report["peer_agreement"])
        self.assertFalse(report["passed"])
        self.assertEqual(report["errors"], ["ValueError: Lost hero or owner at 1873"])
        self.assertEqual(report["p2_jump_presses"], [586, 626, 1595, 1633])
        self.assertEqual(report["departures"], [(1596, 22)])
        self.assertEqual(report["decks"][22]["linked_steps"], 815)
        self.assertEqual(report["decks"][22]["riders"], [(90, 0), (779, 2), (1596, 0)])
        middle = report["decks"][21]
        self.assertEqual(middle["level"][0], 1732)
        self.assertLess(middle["level"][1], .2)
        self.assertEqual(middle["riders"], [(90, None), (1134, 0)])
        self.assertIsNone(middle["first_display"])
        self.assertIsNone(middle["grounded"])
        self.assertNotIn(21, report["barrel_ai"])
        self.assertEqual(report["p2_health"][1][:2], (1769, 7))
        self.assertEqual(report["switch_edges"], [])

        frames = route.host_frames(folder)
        trace, = folder.glob("*.trace")
        points = {t: route.pose(f) for t, f in frames.items()}
        moves = [r for r in route.rows(trace.with_suffix(".movement.log"))
                 if r[0] == "MOVE1" and r[2] == "2" and (781 <= int(r[1]) <= 829 or 1594 <= int(r[1]) <= 1597)]
        with patch.object(route, "rows", return_value=moves):
            route.movement(trace, frames, points, 1598, report)
            for row, col, bad in ((-2, 9, "25"), (-2, 9, "8"), (-2, 7, "6"), (-2, 10, "0"),
                                  (-2, 12, "4808.55"), (-2, 3, "7"), (-1, 9, "24"), (-3, 9, "1")):
                old = moves[row][col]
                moves[row][col] = bad
                with self.assertRaises(ValueError, msg=(row, col)):
                    route.movement(trace, frames, points, 1598, report)
                moves[row][col] = old
            for t, mask in ((1595, 1), (1596, 2), (1596, None)):
                saved = frames[t]["PLATFORM"]
                if mask is None:
                    del frames[t]["PLATFORM"]
                else:
                    platforms(frames[t], (22, mask))
                with self.assertRaisesRegex(ValueError, "unmatched native movement"):
                    route.movement(trace, frames, points, 1598, report)
                frames[t]["PLATFORM"] = saved
            # Same departure with another passenger left on #22.
            with patch.dict(frames, {t: platforms(dict(frames[t]), (22, 3 if t < 1596 else 1))
                                     for t in range(1593, 1598)}):
                route.movement(trace, frames, points, 1598, report)
                self.assertEqual(report["departures"], [(1596, 22)])
            moves.pop(-2)
            with self.assertRaisesRegex(ValueError, "Missing native P2 departure"):
                route.movement(trace, frames, points, 1598, report)

        # Feed the unmodified visibility and rider observations at the bend.
        # Even a geometrically perfect approach cannot use the sleeping #21.
        pilot = route.Pilot()
        for t in range(3, 1596, 3):
            commands = pilot.inputs(t, frames[t])
            if t >= 1575:
                self.assertEqual(commands[1], 0)
        self.assertEqual(pilot.entrance.events[-1][:3], (807, "ride", 22))

    def test_r21_crossing_and_departures(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-e92n7w2e"
        if not folder.is_dir():
            self.skipTest("r21 crossing capture not installed")
        report = route.inspect(folder)
        self.assertEqual((report["revision"], report["ticks"]), (5, 7200))
        self.assertTrue(report["peer_agreement"])
        self.assertFalse(report["passed"])
        self.assertEqual(report["errors"], ["ValueError: Lost hero or owner at 4029",
                                             "ValueError: P2 unmatched native movement at 4029"])
        self.assertEqual(report["transfer_prefix_through"], 4028)
        self.assertEqual(report["middle_init"], 1210)
        self.assertIsNone(report["barrel_ai"][21]["first_true"])
        self.assertEqual(report["middle_support"], list(range(1725, 1768)))
        self.assertEqual(report["follow"], dict(crossing=736, boarding=819, middle_landing=1747))
        self.assertEqual(report["departures"], [(1577, 22), (1768, 21), (2379, 20)])
        self.assertEqual([report["decks"][u]["linked_steps"] for u in (22, 20)], [803, 484])
        self.assertEqual(report["p2_health"][1][:2], (3925, 7))
        self.assertEqual(report["switch_edges"], [])
        for uid, first in ((26, 3040), (27, 3242)):
            deck = report["crossing_decks"][uid]
            self.assertEqual(deck["riders"], [(90, None), (first, 0)])
            self.assertIsNone(deck["first_display"])
            self.assertFalse(any(row[1] == uid for row in report["platform_edges"]))

        frames = route.host_frames(folder)
        old, new = route.Pilot(5), route.Pilot()
        for t in range(3, 3435, 3):
            self.assertEqual(old.inputs(t, frames[t]), new.inputs(t, frames[t]), t)
        self.assertEqual(old.inputs(3435, frames[3435]), (0, 20, 0, 0))
        self.assertEqual(new.inputs(3435, frames[3435]), (0, 4, 0, 0))
        trace, = folder.glob("*.trace")
        points = {t: route.pose(f) for t, f in frames.items()}
        moves = {int(r[1]): r for r in route.rows(trace.with_suffix(".movement.log"))
                 if r[0] == "MOVE1" and r[2] == "2" and 773 <= int(r[1]) <= 2380}

        def verify():
            with patch.object(route, "rows", return_value=moves.values()):
                route.movement(trace, frames, points, 2381, report)

        verify()
        for t, col, bad in ((1577, 9, "24"), (1577, 10, "131086"), (1577, 11, "-13798.71"),
                            (1578, 9, "25"), (1578, 10, "0"), (2379, 9, "1"),
                            (2379, 7, "10"), (2379, 12, "4925.30"), (2379, 3, "17")):
            row = moves[t].copy()
            row[col] = bad
            with patch.dict(moves, {t: row}), self.assertRaises(ValueError, msg=(t, col)):
                verify()
        for t, uid, bad in ((1577, 22, 0), (1577, 22, 3), (2379, 20, 2)):
            with patch.dict(frames, {t: platforms(dict(frames[t]), (uid, bad))}), self.assertRaises(ValueError):
                verify()
        with patch.dict(points, {1578: points[1577]}), self.assertRaisesRegex(ValueError, "at 1577"):
            verify()
        with patch.dict(report, entrance=[]), self.assertRaisesRegex(ValueError, "at 1577"):
            verify()
        del moves[1500]
        with self.assertRaisesRegex(ValueError, "Broken P2 support"):
            verify()

    def test_r22_bridge_control(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-u47h7e40"
        if not folder.is_dir():
            self.skipTest("r22 revision 6 capture not installed")
        report = route.inspect(folder)
        self.assertEqual((report["revision"], report["ticks"]), (6, 7200))
        self.assertTrue(report["peer_agreement"])
        self.assertFalse(report["passed"])
        self.assertEqual(report["errors"], ["ValueError: Lost hero or owner at 4163"])
        self.assertEqual(report["transfer_prefix_through"], 4162)
        self.assertEqual(report["departures"], [(1584, 22), (1774, 21), (2387, 20)])
        self.assertEqual(report["middle_support"], list(range(1733, 1774)))
        self.assertEqual(report["follow"]["middle_landing"], 1755)
        self.assertEqual(report["passage"], dict(wall_contact=2512, upper=2679, shot=2936,
                                                writes=[2952], hit=2955, opened=2957, crossed=3027))
        self.assertEqual(report["ramp"], dict(command=3558, jump=3560, glide=3599, next_contact=None,
                                             position=(-13697.0693, 4930.94043, 13342.4561)))
        self.assertEqual(report["bridge_landings"], {})
        self.assertEqual(report["plank_support"], {26: [], 27: []})
        self.assertEqual(report["platform_edges"], [(1218, 21, 15, 20, 0, 1, 3), (3243, 29, 15, 19, 0, 2, 3)])
        for u, first, near in ((26, 3042, 3447), (27, 3243, 3539), (28, 3243, 3730), (56, 3243, None)):
            deck = report["crossing_decks"][u]
            self.assertEqual((deck["samples"], deck["last"], deck["first_inside_40"]), (4163-first, 4162, near))
            self.assertEqual(deck["flags"], [(first, 14)])
            self.assertEqual(deck["riders"], [(90, None), (first, 0)])
            self.assertIsNone(deck["first_display"])
        self.assertEqual([x[:2] for x in report["p2_health"]], [(1, 12), (4059, 7), (4163, 0), (4763, 7)])
        self.assertEqual((report["switch_edges"], report["calls"], report["placements"]), ([], [], []))
        frames = route.host_frames(folder)
        old, new = route.Pilot(6), route.Pilot(7)
        for t in range(3, len(frames), 3):
            self.assertEqual(old.inputs(t, frames[t]), new.inputs(t, frames[t]), t)
        self.assertEqual(new.crossing.events, report["crossing"])
        self.assertEqual(new.crossing.stage, "jump")
        trace, = folder.glob("*.trace")
        points = {t: route.pose(f) for t, f in frames.items()}
        self.assertEqual(points[3839][1], (-13679.6035, 4920.07764, 13332.8359))
        self.assertEqual(points[3840][1], (-13679.6035, 4920.07764, 13332.7695))
        self.assertEqual(points[4058][1], (-13679.6035, 4920.07764, 13318.3076))
        self.assertTrue(all(int(frames[t]["KEYS"][9]) >> 16 == 22 for t in (3839, 3840)))
        axes = {(int(r[1]), int(r[2])) for r in route.rows(trace.with_suffix(".heading.log")) if int(r[5]) & 15}
        moves = [r for r in route.rows(trace.with_suffix(".movement.log")) if r[2] == "2"]

        def verify(complete=False):
            with patch.object(route, "rows", return_value=moves):
                route.bridge_checks(trace, frames, points, axes, 4163, report, complete=complete)

        with self.assertRaisesRegex(ValueError, "Incomplete"):
            verify(True)
        for field, value in (("impacts", report["impacts"][:-1]), ("barrier_edges", []),
                             ("barrier_flags", [(2957, 0, 1, 0)]), ("p2_shots", [(2936, 4)]),
                             ("press_sources", {3560: 3555})):
            with patch.dict(report, {field: value}), self.assertRaises(ValueError, msg=field):
                verify()
        for t in (2679, 3560):
            row = moves[t-1]
            self.assertEqual(row[1], str(t))
            row[9] = "0"
            with self.assertRaises(ValueError, msg=t):
                verify()
            row[9] = "1"
        # A fabricated landing cue and I2 edge cannot turn the uninterrupted
        # descent into a native landing.
        with patch.dict(report, crossing=report["crossing"]+[(3852, "ride", 26, points[3852][1])],
                        platform_edges=[(3500, 26, 19, 24, 0, 1, 2)]), self.assertRaisesRegex(ValueError, "#26"):
            verify()

    def test_r22_bridge_seven_late_idle_is_still_a_failure(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-k91_6cav"
        if not folder.is_dir():
            self.skipTest("r22 revision 7 capture not installed")
        report = route.inspect(folder)
        self.assertEqual((report["revision"], report["ticks"]), (7, 7200))
        self.assertFalse(report["passed"] or report["peer_agreement"])
        self.assertEqual(report["errors"], [
            "ValueError: Lost hero or owner at 4223",
            *[f"ValueError: P{i} unbound input at 1306" for i in (1, 2, 3)],
            "ValueError: P4 unbound input at 1406", "ValueError: Invalid native expiry at 1303"])
        late = report["late_samples"]
        self.assertEqual([len(late[i]) for i in route.SEATS], [17, 16, 16, 15])
        self.assertEqual(late[1][:2], [(1306, 491, 0, 1290, 1290, 16), (1406, 492, 0, 1293, 1298, 113)])
        self.assertTrue(all(not row[2] for records in late.values() for row in records))
        for field in ("transfer_prefix_through", "bridge_landings", "passage", "ramp"):
            self.assertNotIn(field, report)
        raw = report["unverified_motion"]
        self.assertEqual(raw["passage"], dict(wall_contact=2529, upper=2697, first_ground=2698,
                                             shot=2985, writes=[2993], hit=2994, opened=2996, crossed=3065))
        self.assertEqual(raw["ramp"], dict(command=3624, jump=3626, glide=3666, next_contact=4119,
                                          position=(-13697.1514, 4931.02539, 13342.4736)))
        self.assertEqual(raw["bridge_landings"], {})
        self.assertEqual(raw["plank_support"], {26: [], 27: []})
        for u, first, near, init in ((26, 3086, 3513, []), (27, 3299, 3605, []), (28, 3299, 3791, [3792])):
            deck = report["crossing_decks"][u]
            self.assertEqual((deck["init"], deck["first_r2"], deck["first_inside_40"]), (init, None, near))
            self.assertEqual(deck["flags"], [(first, 14)])
            self.assertEqual(deck["riders"], [(90, None), (first, 0)])
        self.assertEqual([event[:2] for event in report["p2_health"]], [(1, 12), (4119, 7), (4223, 0), (4823, 7)])
        self.assertEqual((report["switch_edges"], report["calls"], report["placements"]), ([], [], []))
        frames = route.host_frames(folder)
        old, new = route.Pilot(7), route.Pilot(8)
        for t in range(3, len(frames), 3):
            self.assertEqual(old.inputs(t, frames[t]), new.inputs(t, frames[t]), t)
        self.assertEqual((old.crossing.stage, new.crossing.stage), ("jump", "miss"))
        points = {t: route.pose(f) for t, f in frames.items()}
        self.assertEqual(points[3898][1], (-13679.5195, 4920.14697, 13332.8457))
        self.assertEqual(points[3899][1], (-13679.5195, 4920.14697, 13332.7793))
        self.assertEqual(points[4118][1], (-13679.5195, 4920.14697, 13318.3076))
        trace, = folder.glob("*.trace")
        moves = {int(r[1]): int(r[9]) for r in route.rows(trace.with_suffix(".movement.log"))
                 if r[0] == "MOVE1" and r[2] == "2"}
        self.assertTrue(all(moves[t] == 0 for t in range(3627, 4119)))
        self.assertEqual(moves[4119], 1)
        axes = {(2960, 2), (2985, 2), (3065, 2)}
        diag = dict(report, departures=raw["departures"], actor_leases={2: 2})

        def verify():
            route.wall_and_barrier(frames, points, moves, axes, diag)

        verify()
        for t in (2698, 2709):
            with patch.dict(moves, {t: 0}), self.assertRaisesRegex(ValueError, "wall clearance"):
                verify()
        with patch.dict(diag, p2_releases=[(2960, 3058)]), self.assertRaisesRegex(ValueError, "impact"):
            verify()
        with patch.dict(frames, {2697: dock_frame(points[2697][1], clip=0)}), self.assertRaisesRegex(
                ValueError, "wall clearance"):
            verify()

    def test_r24_guest_bridge_replay_and_rejections(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-snsm2r7l"
        if not folder.is_dir():
            self.skipTest("r24 revision 8 capture not installed")
        report = route.inspect(folder)
        self.assertEqual((report["revision"], report["ticks"]), (8, 5400))
        self.assertTrue(report["peer_agreement"])
        self.assertFalse(report["passed"])
        self.assertEqual((report["switch_edges"], report["calls"], report["placements"]), ([], [], []))
        self.assertEqual(report["errors"], ["ValueError: Missing unique native switch edge"])
        self.assertEqual(report["transfer_prefix_through"], 5400)
        self.assertEqual(report["passage"], dict(wall_contact=2496, upper=2664, first_ground=2665,
                                                last_fire=2913, shot=2914, writes=[2930], hit=2934,
                                                opened=2936, crossed=3001))
        self.assertEqual(report["impacts"], [(2930, "SWRITE")]*3 + [(2934, "SREAD"), (2934, "SIGHT")])
        self.assertEqual([x[:5] for x in report["barrier_flights"]], [(2914, 2930, 6, 14, 2)])
        self.assertEqual(report["plank_support"], {26: list(range(3781, 3827)), 27: list(range(4020, 4067))})
        self.assertEqual(report["ferry_latch"], [(4749, 2)])
        self.assertEqual(report["ferry_steps"], list(range(4750, 5401)))
        self.assertEqual(report["bridge_landings"], {
            u: dict(init=init, jump=jump, board=board, settled=stop) for u, init, jump, board, stop in (
                (26, 3406, 3519, 3779, 3807), (27, 3499, 3827, 4018, 4047),
                (28, 3682, 4066, 4314, 4341), (56, 3890, 4466, 4594, 4611), (29, 3221, 4637, 4748, 4776))})
        frames = route.host_frames(folder)
        old, new = route.Pilot(8), route.Pilot(9)
        for t in range(3, len(frames), 3):
            self.assertEqual(old.inputs(t, frames[t]), new.inputs(t, frames[t]), t)
        self.assertEqual((new.crossing.uid, new.crossing.stage, new.crossing.stride), (29, "ride", None))
        trace, = folder.glob("*.trace")
        points = {t: route.pose(f) for t, f in frames.items()}
        diag = dict(report)
        axes = {(int(r[1]), int(r[2])) for r in route.rows(trace.with_suffix(".heading.log")) if int(r[5]) & 15}
        moves = [r for r in route.rows(trace.with_suffix(".movement.log")) if r[0] == "MOVE1" and r[2] == "2"]
        by_tick = {int(r[1]): r for r in moves}

        def verify(headings=axes, complete=False):
            with patch.object(route, "rows", return_value=moves):
                route.bridge_checks(trace, frames, points, headings, 5401, diag, complete=complete)

        verify()
        with self.assertRaisesRegex(ValueError, "Incomplete"):
            verify(complete=True)
        for field, value in (("actor_leases", {2: 3}), ("p2_releases", [(2914, 2931)]),
                             ("p2_releases", [(2914, 2930), (2913, 2930)]), ("barrier_flights", []),
                             ("impacts", report["impacts"][1:]), ("impacts", report["impacts"][:-1]),
                             ("impacts", [(2930, "conflict")]+report["impacts"]),
                             ("impacts", [(2929, "SWRITE")]+report["impacts"][1:])):
            with patch.dict(diag, {field: value}), self.assertRaisesRegex(ValueError, "impact", msg=field):
                verify()
        for t in (2908, 2913, 2914):
            with self.assertRaisesRegex(ValueError, "impact"):
                verify(axes-{(t, 2)})
        for tick, channel, i, value in ((2913, "KEYS", 1, "4"), (2914, "KEYS", 9, "0"),
                                        (2914, "SAMPLES", 3, "1017")):
            fields = frames[tick][channel][:]
            fields[i] = value
            # Keep the next pre-step pose consistent to isolate the shot check.
            following = by_tick[tick+1]
            saved = following[10]
            if channel == "KEYS" and i == 9:
                following[10] = value
            with patch.dict(frames[tick], {channel: fields}), self.assertRaisesRegex(ValueError, "impact"):
                verify()
            following[10] = saved
        for t in (3780, 3827, 4019, 4067, 4595, 4749):
            row = by_tick[t]
            row[9], saved = "0", row[9]
            with self.assertRaises(ValueError, msg=t):
                verify()
            row[9] = saved
        for uid, tick in ((26, 3785), (27, 4042)):
            edges = [r for r in report["platform_edges"] if r[1] != uid]
            with patch.dict(diag, platform_edges=edges), self.assertRaisesRegex(ValueError, f"#{uid}"):
                verify()
            f = frames[tick]
            masks = [v for v in f["PLATFORM"] if not v.startswith(f"{uid},")]
            with patch.dict(f, PLATFORM=masks), self.assertRaisesRegex(ValueError, f"#{uid}"):
                verify()
        with patch.dict(report["press_sources"], {3866: 3825}), self.assertRaisesRegex(ValueError, "glide"):
            verify()

    def test_r24_shore_motion_is_not_an_input_pass(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-u3xgvu1o"
        if not folder.is_dir():
            self.skipTest("r24 revision 9 capture not installed")
        report = route.inspect(folder)
        self.assertEqual((report["revision"], report["ticks"]), (9, 9700))
        self.assertFalse(report["passed"])
        self.assertTrue(report["peer_agreement"])
        self.assertEqual(report["errors"], ["ValueError: Missing unique native switch edge",
                                            "ValueError: Invalid mailbox open failure at 5602",
                                            "ValueError: Unbound bridge sample at 4551"])
        self.assertEqual(report["bridge_sample_gaps"], [4551, 4552, 4553])
        self.assertFalse({"transfer_prefix_through", "bridge_landings", "passage"} & report.keys())
        raw = report["unverified_motion"]
        self.assertEqual(raw["departures"], [(1583, 22), (1689, 21), (2279, 20)])
        self.assertEqual(raw["passage"]["wall_contact"], 2430)
        self.assertEqual(raw["passage"]["crossed"], 2946)
        self.assertEqual(raw["ferry_steps"], list(range(4729, 5442)))
        self.assertEqual(list(raw["bridge_landings"]), list(route.NET_BRIDGE))
        self.assertEqual(raw["bridge_landings"]["net"], dict(jump=5441, catch=5493,
                                                            climb_steps=32, lateral_steps=114))
        self.assertEqual(raw["bridge_landings"]["shore"], dict(jump=5752, settled=5967))
        self.assertEqual(report["cask"]["owners"], [(90, None), (4443, 0)])
        frames = route.host_frames(folder)
        old, new = route.Pilot(9), route.Pilot(10)
        for t in range(3, len(frames), 3):
            self.assertEqual(old.inputs(t, frames[t]), new.inputs(t, frames[t]), t)
        self.assertEqual((new.carry, new.powered, new.pipe.detach, new.target), (None,)*4)
        trace, = folder.glob("*.trace")
        points = {t: route.pose(f) for t, f in frames.items()}
        moves = [r for r in route.rows(trace.with_suffix(".movement.log")) if r[0] == "MOVE1" and r[2] == "2"]
        by_tick = {int(r[1]): r for r in moves}
        linked = {20: {1796, 1797}}

        def brake(t=1798):
            return route.carrier_step(t, by_tick[t], frames, points, report, linked)

        self.assertEqual(brake(), 20)
        self.assertIsNone(brake(1799))
        linked[20].add(1798)
        self.assertEqual(brake(1799), 20)
        with patch.dict(report, revision=8):
            self.assertIsNone(brake())
        for field, value in (("PLATFORM", []), ("SAMPLES", ["1", "651", "2", "650"]),
                             ("KEYS", frames[1798]["KEYS"][:9]+["0"])):
            with patch.dict(frames[1798], {field: value}):
                self.assertIsNone(brake(), field)
        x, y, z = points[1798][1]
        for wrong in ((x-.08, y, z), (x+.04, y+.05, z), (x, y, z+.02)):
            with patch.dict(points, {1798: (points[1798][0], wrong)}):
                self.assertIsNone(brake())

        axes = {(int(r[1]), int(r[2])) for r in route.rows(trace.with_suffix(".heading.log")) if int(r[5]) & 15}
        self.assertFalse(any((t, 2) in axes for t in range(5493, 5752)))
        diag = dict(report, **raw, actor_leases={2: 2})

        def check():
            with patch.object(route, "rows", return_value=moves):
                route.bridge_checks(trace, frames, points, axes, 9701, diag, complete=True)

        check()
        for t, error in ((2475, "wall clearance"), (5602, "net traverse")):
            with patch.dict(frames[t], SAMPLES=["1", "1", "0", "0"]), self.assertRaisesRegex(ValueError, error):
                check()
        for t in (5500, 5602, 5966):
            row = by_tick[t]
            row[9], saved = "25", row[9]
            with self.assertRaises(ValueError, msg=t):
                check()
            row[9] = saved
        axes.remove((5441, 2))
        with self.assertRaisesRegex(ValueError, "#29 ride"):
            check()

    def test_pipe1_primary_control_against_own_socket(self):
        folder = route.ROOT/"buildlogs/evidence/diagnostic-charge-e1j3cimw"
        if not folder.is_dir():
            self.skipTest("r24 PIPE1 control not installed")
        frames = route.host_frames(folder)
        sent = {int(r[3]): int(r[2]) for r in route.rows(folder/"p1.log", socket=True) if r[0] == "INPUTT"}
        primary, guest = route.PipeGuide(1), route.PipeGuide(2)
        for t in range(6111, 6536, 3):
            self.assertEqual(primary.step(t, frames[t]), sent[t], t)
            self.assertEqual(guest.step(t, frames[t]), 0, t)
        self.assertEqual((primary.detach, primary.ejected, primary.free, primary.aim), (6411, 6420, 6426, 6426))
        self.assertIsNone(guest.detach)

    def test_guest_pipe_needs_vector_echo_release_and_live_selector(self):
        pilot = route.Pilot(10)
        x, y, z = route.PIPE

        def step(t, dy, owner=2, key=0, clip=92, selector="Gen_XAP"):
            p = (x, y+dy, z+2)
            f = frame(p, f"128,{selector},DS1_Change_Map,14,0,0,-13592.4,4975.73,13326.8")
            if owner is not None:
                f["WORLD"].append(f"71,tonneau_boum,BNT_TonneauFuse,14,0,0,{x},{y+dy},{z+3},{owner << 4}")
            f["WORLD"][:4] = ["12", "12", str(len(f["WORLD"])-4), "0"]
            f["KEYS"][1], f["KEYS"][9] = str(key), str(clip << 16)
            return pilot.onward(t, p, f)

        self.assertEqual(step(300, -3, owner=1), 0)
        self.assertIsNone(pilot.powered)
        self.assertEqual(step(303, -2), 0)
        self.assertEqual(step(306, -1, owner=None), 0)
        self.assertEqual(step(309, 0), 0)
        self.assertEqual(step(315, 1), 0)  # missing previous observation
        self.assertEqual(step(318, 2), route.JUMP)
        self.assertEqual(step(321, 3, 8, clip=98), 0)
        self.assertIsNone(pilot.pipe.ejected)
        self.assertEqual(step(324, 3, 8, key=route.JUMP, clip=98), 0)
        self.assertEqual(step(327, 3, None, clip=98), 0)
        self.assertEqual(step(330, 3, 8), 0)
        self.assertIsNone(pilot.pipe.free)
        self.assertEqual(step(333, 3, 8, clip=98, selector="Other"), 0)
        self.assertIsNone(pilot.target)
        self.assertEqual(step(336, 3, 8, clip=98), route.DOWN)
        self.assertEqual(pilot.attempts, [(336, 128)])
        self.assertIsNone(pilot.arrived)

    def test_net1_scout_decisions_only(self):
        # Use the primary's published coordinates only as steering probes.
        # The real #71 owner tag stays 1. Never audit P1 as P2.
        from qa.charge_live import scout_view
        folder = route.ROOT/"buildlogs/evidence/diagnostic-charge-i6iuzd6a"
        if not folder.is_dir():
            self.skipTest("r24 NET1 control not installed")
        frames = route.host_frames(folder)
        pilot = route.Pilot(9)
        pilot.leg = 6
        pilot.crossing.stage, pilot.crossing.uid = "ride", 29
        commands = {t: pilot.inputs(t, scout_view(frames[t])) for t in range(7602, 8457, 3)}
        self.assertTrue(all(commands[t] == (0, 0, 0, 0) for t in range(7602, 7689, 3)))
        for t, key in ((7689, 5), (7707, 21), (7758, 1), (7983, 22), (8202, 2), (8310, 4), (8454, 0)):
            self.assertEqual(commands[t], (0, key, 0, 0), t)
        self.assertEqual([e[:3] for e in pilot.crossing.events], [
            (7707, "jump", "net"), (7758, "climb", "net"), (7983, "jump", "shore"), (8202, "ride", "shore")])
        self.assertEqual((pilot.leg, pilot.carry, pilot.powered, pilot.target), (12, None, None, None))

    def test_net_waits_for_stop_and_rechecks_parent(self):
        pilot = route.Crossing(9)
        pilot.stage, pilot.uid = "ride", 29
        at = route.STOP
        edge = (at[0]+.9, at[1]-.7, at[2])

        def step(t, p=at, rider=2, key=0, clip=2):
            f = platforms(dock_frame(p, (29, at), key=key, clip=clip), (29, rider))
            return pilot.step(t, p, f)

        for t in (300, 303, 306, 312, 315, 318):
            self.assertEqual(step(t), 0)
        self.assertEqual(step(321, (at[0]+.03, *at[1:])), 0)
        for t in (324, 327, 330):
            self.assertEqual(step(t), 0)
        self.assertEqual(step(333), 5)
        self.assertEqual(step(336, edge, rider=0, key=5), 0)
        self.assertEqual(step(339, edge, key=5), 0)
        self.assertEqual(pilot.stage, "ride")
        for t in (342, 345, 348, 351):
            step(t)
        self.assertEqual(step(354, edge, key=5), 21)
        self.assertEqual(step(369, edge, rider=0, key=21, clip=80), 0)
        self.assertEqual(pilot.stage, "miss")

    def test_net_departure_is_not_a_post_jump_or_free_translation(self):
        x, y, z = route.STOP
        edge = (x+.8, y-.8, z)
        frames = {t: platforms(dock_frame(edge, (29, route.STOP), key=5 if t == 99 else 21,
                                          clip=2 if t == 99 else 80), (29, 2 if t == 99 else 0))
                  for t in (99, 100, 101)}
        points = {t: route.pose(f) for t, f in frames.items()}
        lifted = (x+.9, y-.9, z+.2)
        points[101] = (edge, lifted)
        report = dict(revision=9, crossing=[(99, "jump", "net", edge)],
                      ferry_latch=[(12, 2)], p2_jump_presses=[100])
        row = "MOVE1 100 2 2 Morb_10 21 29439 21 767 25 131072".split()+list(map(str, edge))

        def verify():
            return route.ferry_step(100, row, frames, points, report, {99})

        self.assertTrue(verify())
        with patch.dict(report, revision=8):
            self.assertFalse(verify())
        with patch.dict(report, crossing=[(99, "jump", "post", edge)]):
            self.assertFalse(verify())
        with patch.dict(points, {101: points[100]}):
            self.assertFalse(verify())
        with patch.dict(frames[100], PLATFORM=[]):
            self.assertFalse(verify())

    def test_cask_needs_guest_owner_and_powered_clip(self):
        pilot = route.Pilot(9)
        p = (-13578.75, 4858.27, 13325.28)

        def step(t, tag, clip):
            f = frame(p, f"71,tonneau_boum,BNT_TonneauFuse,14,0,0,-13578.7,4858,13327,{tag}",
                      "200,flamme,BNT_EnferDeDant,14,0,0,-13579.7,4862.28,13327.4")
            f["WORLD"][:4] = ["12", "12", "2", "0"]
            f["KEYS"][9] = str(clip << 16)
            return pilot.onward(t, p, f)

        self.assertEqual(step(300, 16, 96), 0)
        self.assertIsNone(pilot.powered)
        self.assertEqual(step(303, 32, 133), 0)
        self.assertEqual(step(336, 32, 89), route.RIGHT)
        self.assertIsNone(pilot.powered)
        self.assertEqual(step(339, 32, 96), 0)
        self.assertEqual(pilot.powered, 339)
        self.assertIsNone(pilot.target)

    def test_guarded_plank_needs_release_and_current_support(self):
        lip, aim = (-13697, 4931, 13342.4), route.PLANKS[26]
        for release in (False, True):
            pilot = route.Crossing(8)
            self.assertEqual(pilot.step(150, lip, pontoon_frame(lip)), 21)
            pilot.step(153, lip, pontoon_frame(lip, key=21, clip=80))
            high = (-13692, 4928, 13346)
            pilot.step(180, high, pontoon_frame(high, key=5 if release else 21, clip=82))
            for t in (345, 348):
                mask = pilot.step(t, aim, pontoon_frame(aim, 26, key=0 if release else 16))
            self.assertEqual(pilot.stage, "ride" if release else "jump")
            self.assertEqual(mask, 5 if release else 0)
        for p, rider, clip in ((aim, 0, 2), (aim, 26, 22), ((*aim[:2], aim[2]-2), 26, 2)):
            self.assertEqual(pilot.step(351, p, pontoon_frame(p, rider, clip=clip)), 0)
        pilot = route.Crossing(8)
        pilot.step(150, lip, pontoon_frame(lip))
        self.assertEqual(pilot.step(165, lip, pontoon_frame(lip, key=21)), 0)
        self.assertEqual(pilot.stage, "miss")

    def test_guarded_barrel_stride_requires_rising_beam(self):
        start = route.LOWER[28]
        pilot = route.Crossing(8)
        pilot.stage, pilot.uid = "ride", 28

        def step(t, z, p=start, rider=28, key=0, clip=2):
            frame = pontoon_frame(p, rider, key, clip)
            if z is not None:
                frame["WORLD"].append(f"97,boite_laser,MIC_BoiteDisco,14,3,3,-13678.8,4875,{z}")
            frame["WORLD"][2:4] = [str(len(frame["WORLD"])-4), "0"]
            return pilot.step(t, p, frame)

        for t, z in ((300, 13327), (303, 13326.8), (306, None), (309, 13326.9), (312, 13327.1)):
            self.assertEqual(step(t, z, rider=0 if t == 312 else 28), 0)
        self.assertEqual(step(315, 13326.1), 0)
        self.assertEqual(step(318, 13326.2), 1)
        stride = (start[0], start[1]-1.96, start[2])
        self.assertEqual(step(321, 13326.3, stride, key=1), 1)
        stance = (start[0], start[1]-2.35, start[2])
        self.assertEqual(step(324, 13326.4, stance, key=1) & route.JUMP, route.JUMP)
        self.assertEqual(pilot.uid, 56)
        step(327, None, stance, rider=0, key=17, clip=80)
        high = (*stance[:2], stance[2]+3)
        self.assertFalse(step(348, None, high, rider=0, key=1, clip=6) & route.JUMP)
        self.assertTrue(step(354, None, high, rider=0, key=1, clip=6) & route.JUMP)

    def test_crossing_needs_riders_not_xy_or_elapsed_time(self):
        pilot = route.Crossing()
        lip = (-13697, 4931, 13342.4)
        self.assertEqual(pilot.step(150, lip, platforms(pontoon_frame(lip))), 0)
        self.assertEqual(pilot.step(153, lip, pontoon_frame(lip)), 21)
        pilot.step(156, lip, pontoon_frame(lip, key=21, clip=80))
        high = (-13692, 4928, 13346)
        pilot.step(180, high, pontoon_frame(high, key=5, clip=82))
        self.assertEqual(pilot.step(192, high, pontoon_frame(high, key=5, clip=81)), 21)
        aim = route.PLANKS[26]
        for t in range(213, 345, 3):
            p = (*aim[:2], 13341)
            self.assertFalse(pilot.step(t, p, pontoon_frame(p, key=5, clip=22)) & route.JUMP)
        for t in (345, 348, 351):
            self.assertEqual(pilot.step(t, aim, pontoon_frame(aim, 27)), 0)
        self.assertEqual((pilot.stage, pilot.uid), ("jump", 26))
        for t in (354, 357):
            mask = pilot.step(t, aim, pontoon_frame(aim, 26))
        self.assertEqual(mask, 5)
        launch = (-13678, 4917.8, 13332.7)
        self.assertEqual(pilot.step(375, launch, pontoon_frame(launch, 26, key=5)), 21)
        self.assertEqual((pilot.stage, pilot.uid), ("jump", 27))
        pilot.step(378, launch, pontoon_frame(launch, key=21, clip=80))
        for t in (525, 528):
            pilot.step(t, route.PLANKS[27], pontoon_frame(route.PLANKS[27], 27))
        self.assertEqual((pilot.stage, pilot.uid), ("ride", 27))
        p = (-13670, 4904, 13328.8)
        self.assertTrue(pilot.step(543, p, pontoon_frame(p, 27, key=5)) & route.JUMP)
        self.assertEqual(pilot.uid, 28)

    def test_pontoon_landing_needs_native_support_and_initialization(self):
        events = [(100, "jump", 26, ()), (210, "ride", 26, ()),
                  (225, "jump", 27, ()), (360, "ride", 27, ())]
        report = dict(crossing=events, revision=6, decks={},
                      platform_edges=[(92, 26, 19, 24, 0, 1, 2), (94, 27, 19, 24, 0, 1, 2)])
        frames, keys, moves = {}, {}, []
        axes = {(102, 2), (227, 2)}
        for t in range(89, 362):
            uid = 26 if t < 227 else 27
            rider = uid if 207 <= t < 227 or t >= 357 else 0
            mask = 21 if (t, 2) in axes else 0
            keys[t] = (0, mask, 0, 0)
            frames[t] = pontoon_frame(route.PLANKS[uid], rider, mask)
            if t > 89:
                pos = " ".join(map(str, route.pose(frames[t-1])[1]))
                flags = 25 if rider else 0
                moves.append(f"MOVE1 {t} 2 17 Morb_10 {mask} 767 {mask} 767 {flags} 131072 {pos}".split())
        points = {t: route.pose(f) for t, f in frames.items()}

        def verify():
            with patch.object(route, "rows", return_value=moves):
                _, steps = route.movement(Path("a.trace"), frames, points, 361, report)
            route.pontoon_transfers(keys, axes, steps, 361, report)

        verify()
        with patch.dict(report, platform_edges=report["platform_edges"][:1]), self.assertRaisesRegex(ValueError, "#27"):
            verify()
        with patch.dict(frames, {209: pontoon_frame(route.PLANKS[26])}), self.assertRaisesRegex(ValueError, "#26"):
            verify()
        moves[359-90][9] = "24"
        with self.assertRaisesRegex(ValueError, "#27"):
            verify()

    def test_bridge_short_runups_need_current_rider(self):
        pilot = route.Crossing(7)
        pilot.stage, pilot.uid = "ride", 26
        for i, (src, dst, start, target) in enumerate((
                (26, 27, route.PLANKS[26], (-13671, 4906.5, 13329.1)),
                (27, 28, (-13671, 4906.5, 13329.1), route.LOWER[28]),
                (28, 56, route.LOWER[28], route.LOWER[56]),
                (56, 29, route.LOWER[56], route.LOWER[29]))):
            t = 150+i*210
            self.assertEqual(pilot.step(t, start, pontoon_frame(start)), 0)
            p = start
            for step in range(6):
                t += 3
                mask = pilot.step(t, p, pontoon_frame(p, src))
                if mask & route.JUMP:
                    break
                self.assertTrue(mask & 15)
                distance = math.dist(p[:2], target[:2])
                p = (*(a+.44*(b-a)/distance for a, b in zip(p[:2], target[:2])), p[2])
            self.assertTrue(mask & route.JUMP)
            self.assertLess(math.dist(start, p), 2)
            self.assertEqual((pilot.uid, pilot.aim), (dst, target))
            pilot.step(t+3, p, pontoon_frame(p, key=mask, clip=80))
            pilot.step(t+165, target, pontoon_frame(target, dst))
            pilot.step(t+168, target, pontoon_frame(target, dst))
            self.assertEqual((pilot.uid, pilot.stage), (dst, "ride"))

    def test_bridge_waits_for_ferry_and_static_landings(self):
        pilot = route.Crossing(7)
        pilot.stage, pilot.uid = "ride", 29
        end = (*route.DOCK_END, 13321.85)

        def step(t, p, deck=end, rider=0, key=0, clip=2):
            f = platforms(dock_frame(p, (29, deck), key=key, clip=clip), (29, rider))
            return pilot.step(t, p, f)

        # Old X-only exit led directly into the water toward #62.
        early = (-13603, 4835, 13321.85)
        self.assertEqual(step(300, early, early, 2), 0)
        self.assertEqual(step(303, end), 0)
        self.assertEqual(step(306, end, rider=2), 4)
        takeoff = (end[0]+1.65, end[1]+.3, end[2])
        self.assertTrue(step(318, takeoff, rider=2, key=4) & route.JUMP)
        self.assertEqual(pilot.uid, "post")
        step(321, takeoff, key=20, clip=80)
        post = route.FOOTING["post"]
        for t in (369, 372):
            self.assertIsNotNone(step(t, (*post[:2], 13318.2)))
        self.assertEqual(pilot.stage, "jump")
        step(375, post)
        self.assertTrue(step(378, post) & route.JUMP)
        self.assertEqual(pilot.uid, "shore")
        step(381, post, key=22, clip=4)
        self.assertEqual(step(504, route.FOOTING["shore"]), 0)
        self.assertIsNone(step(507, route.FOOTING["shore"]))

    def test_ferry_translation_needs_latch_parent_and_native_step(self):
        old = route.LOWER[29]
        new = (old[0]+.1, old[1]-.12, old[2])
        frames = {t: platforms(dock_frame(p, (29, p), clip=0), (29, 2)) for t, p in ((99, old), (100, new))}
        points = {t: route.pose(f) for t, f in frames.items()}
        row = "MOVE1 100 2 2 Morb_10 0 29439 0 767 25 0".split()+list(map(str, new))
        report = dict(ferry_latch=[(99, 2)], p2_jump_presses=[])

        def check():
            return route.ferry_step(100, row, frames, points, report, set())

        self.assertTrue(check())
        for latch in ([], [(99, 1)], [(90, 2)], [(99, 2), (99, 1)]):
            with patch.dict(report, ferry_latch=latch):
                self.assertFalse(check())
        with patch.dict(frames, {99: platforms(dict(frames[99]), (29, 1))}):
            self.assertFalse(check())
        for index, value in ((9, "24"), (10, "1"), (12, str(new[1]+.06))):
            before, row[index] = row[index], value
            self.assertFalse(check())
            row[index] = before

    def test_follow_and_live_transfer_cues(self):
        pilot = route.Pilot()
        pilot.entrance.bank = pilot.passenger.bank = len(route.BANK)
        lip = (-13947, 4837.5, 13357.4)
        f = gate_frame(lip, 13368)
        f["STATE"][:3] = (-13955, 4838, 13357)
        f["KEYS"][1] = "4"
        self.assertEqual(pilot.inputs(360, f)[:2], (4, 20))
        f["STATE"][:3] = lip
        f["STATE"][4:] = (-13944, 4837.5, 13361)
        f["KEYS"][1], f["KEYS"][9] = "20", str(80 << 16)
        # P2's echo/clip must not suppress P1's own takeoff.
        self.assertEqual(pilot.inputs(378, f)[:2], (20, 20))
        f["KEYS"][0] = "20"
        pilot.inputs(381, f)
        dock = (22, route.DOCK[22])
        for t in (570, 573):
            self.assertEqual(pilot.inputs(t, platforms(dock_frame(dock[1], dock), (22, 3))), (0,)*4)
        self.assertEqual(pilot.passenger.stage, "ride")
        self.assertEqual(pilot.entrance.stage, "ride")
        end = (22, (-13800.4, 4807.83, 13353.4))
        middle, last = (21, route.DOCK[21]), (20, route.DOCK[20])
        f = dock_frame(end[1], end, middle)
        active = f["WORLD"][-1]
        f["WORLD"][-1] = active.replace(",46,", ",14,")
        self.assertEqual(pilot.inputs(1302, platforms(f, (22, 3), (21, 0))), (0,)*4)
        f["WORLD"][-1] = active
        self.assertEqual(pilot.inputs(1305, platforms(f, (22, 2), (21, 0))), (0,)*4)
        self.assertEqual(pilot.inputs(1308, platforms(f, (22, 3))), (0,)*4)
        self.assertEqual(pilot.inputs(1311, platforms(f, (22, 3), (21, 0))), (0, 6, 0, 0))
        launch = (-13799.4, 4808.9, 13353.4)
        f = platforms(dock_frame(launch, end, middle, key=6), (22, 3), (21, 0))
        self.assertEqual(pilot.inputs(1323, f), (0, 22, 0, 0))
        pilot.inputs(1326, dock_frame(launch, middle, key=22))
        # Reaching the deck centre, even in a ground clip, isn't boarding.
        for t in (1452, 1455):
            pilot.inputs(t, platforms(dock_frame(middle[1], middle), (21, 0)))
        self.assertEqual(pilot.entrance.stage, "jump")
        for t in (1458, 1461):
            pilot.inputs(t, platforms(dock_frame(middle[1], middle), (21, 2)))
        self.assertEqual(pilot.entrance.stage, "ride")
        f = platforms(dock_frame(middle[1], middle, last), (21, 2), (20, 0))
        self.assertEqual(pilot.inputs(1464, f), (0, 2, 0, 0))
        launch = (-13793.9, 4818.3, 13352.4)
        f = platforms(dock_frame(launch, middle, last, key=2), (21, 2), (20, 0))
        self.assertEqual(pilot.inputs(1476, f), (0, 18, 0, 0))

    def test_passenger_and_transfer_proof_rejects_splices(self):
        frames, points, keys = {}, {}, {}
        axes = {(106, 1), (151, 2), (181, 2)}
        steps = {(t, 2) for t in range(90, 225)}
        for t in range(1, 226):
            x = min(-13930.5, route.GRILLE[0]+(t-115)*.4)
            passenger = (x, 4837, 13353)
            p = (x, 4837, 13356 if t in (155, 185) else 13353)
            f = gate_frame(p, 13368)
            f["STATE"][:3] = passenger
            f["WORLD"].append("21,tonneau_vase,OLD_tonneau_vas,46,0,0,-13793.9,4816.9,13352.4")
            r22 = 0 if t < 124 else 2 if t < 130 else 3 if t < 153 else 1
            frames[t] = platforms(f, (22, r22), (21, 2 if 170 <= t < 183 else 0), (20, 2 if t >= 201 else 0))
            points[t] = route.pose(f)
            keys[t] = (20 if t == 106 else 0, 18 if t in (151, 181) else 0, 0, 0)
        report = dict(entrance=[(t, "jump", uid, ()) for t, uid in ((96, 22), (150, 21), (180, 20))],
                      passenger=[(105, "jump", 22, ())], grille=dict(crossing=(110,)),
                      decks={22: dict(latch=125), 21: dict(grounded=170), 20: dict(latch=201, ride=(202, 220))},
                      barrel_ai={21: dict(checks=8)}, middle_init=138, middle_support=list(range(171, 181)),
                      departures=[(153, 22), (183, 21)])

        def verify():
            route.transfers(frames, points, keys, axes, steps, 225, report)

        verify()
        self.assertEqual(report["follow"], dict(crossing=115, boarding=130, middle_landing=170))
        for t, uid, bad in ((125, 22, 3), (140, 22, 2), (175, 21, 1), (211, 20, 0)):
            original = frames[t]["PLATFORM"]
            frames[t]["PLATFORM"] = [s[:-1]+str(bad) if s.startswith(f"{uid},") else s for s in original]
            with self.assertRaises(ValueError):
                verify()
            frames[t]["PLATFORM"] = original
        with patch.dict(keys, {165: (4, 0, 0, 0)}), self.assertRaisesRegex(ValueError, "P1 follow"):
            verify()
        with patch.dict(report, middle_support=[171, 180]), self.assertRaisesRegex(ValueError, "P2 landing"):
            verify()
        with patch.dict(report, middle_init=None), self.assertRaisesRegex(ValueError, "P2 landing"):
            verify()
        with patch.dict(report, departures=[(153, 22)]), self.assertRaisesRegex(ValueError, "from #21"):
            verify()
        steps.remove((155, 2))
        with self.assertRaisesRegex(ValueError, "P2 transfer"):
            verify()

    def test_cooperative_runway_requires_current_clearance(self):
        pilot = route.Pilot()
        pilot.entrance.bank = len(route.BANK)
        pilot.passenger.bank = len(route.BANK)
        pilot.entrance.gear.bank = len(route.SOUTH)
        wait = (-13955, 4838, 13357)
        self.assertFalse(pilot.inputs(360, gate_frame(wait, 13348.7, yaw=49153))[2] & route.FIRE)
        self.assertEqual(pilot.inputs(363, gate_frame(wait, 13348.7)), (0, 0, 32, 0))
        self.assertEqual(pilot.inputs(372, gate_frame(wait, 13356)), (0, 0, 0, 0))
        self.assertEqual(pilot.inputs(390, gate_frame(wait, 13367)), (0, 4, 32, 0))
        lip = (-13947, 4837.5, 13357.4)
        for t, z in ((435, None), (438, 13355)):
            self.assertEqual(pilot.inputs(t, gate_frame(lip, z))[1], 0)
        self.assertEqual(pilot.inputs(444, gate_frame(lip, 13368)), (0, 20, 0, 0))
        self.assertEqual(pilot.inputs(447, gate_frame(lip, 13368))[2], 0)
        f = gate_frame(wait, 13368)
        f["LIFE"][0] = "4"
        self.assertEqual(pilot.inputs(450, f), (0, 0, 0, 0))
        self.assertEqual(pilot.inputs(453, gate_frame(wait, 13368)), (0, 0, 0, 0))

    def test_ride_needs_native_seat_latch_and_continuous_joint_motion(self):
        for hit, seat, follows, missing, expected in (
                (None, 2, True, False, False), (90, 1, True, False, False), (91, 2, True, False, False),
                (90, 2, False, False, False), (90, 2, True, True, False), (90, 2, True, False, True)):
            frames = {}
            for t in range(1, 107):
                d = (t-90)*.15
                p = (-13930.5+(d if follows else 0), 4837, 13355.5)
                frames[t] = dock_frame(p) if missing and t == 98 else dock_frame(
                    p, (22, (-13930.5+d, 4837, 13353.1)))
            flags = [["97", "Morb_10:22:tonneau_vase:OLD_tonneau_res", "15", "0", "1", str(seat)]]
            report = dict(revision=2, barrel_ai={22: dict(first_true=hit)}, barrel_flags=flags, switch_edges=[])
            route.approach(None, frames, {t: route.pose(f) for t, f in frames.items()}, {97: 90}, report)
            self.assertEqual(bool(report["decks"][22]["ride"]), expected)

    def test_installed_runway(self):
        config = route.ROOT/"patched/local.json"
        if not config.is_file():
            self.skipTest("local game path not configured")
        levels = Path(json.loads(config.read_text(encoding="utf-8-sig"))["gog"]).parent/"Data/World/Levels"
        if not (levels/route.retail.NAME).is_file():
            self.skipTest("retail level not installed")
        data = route.read_level(levels, route.retail.NAME, {route.retail.NAME: route.retail.SHA256})
        with patch.object(route, "read_level", return_value=data):
            route.layout()
        word, ptr = route.cage_readers(data)
        mesh = ptr(ptr(0x41df0+4)+64)
        self.assertEqual(mesh, 0x52bb0)
        element = ptr(ptr(mesh+20)+5*4)
        faces = []
        for j in range(word(element+4) & 65535):
            indices = struct.unpack_from("<3H", data, ptr(element+8)+6*j)
            faces.append([struct.unpack_from("<3f", data, ptr(mesh)+12*i) for i in indices])

        def floor(x, y):
            for a, b, c in faces:
                weights = [(v[0]-u[0])*(y-u[1])-(v[1]-u[1])*(x-u[0])
                           for u, v in ((b, c), (c, a), (a, b))]
                if min(weights) >= 0:
                    return sum(v[2]*w for v, w in zip((a, b, c), weights))/sum(weights)

        self.assertIsNone(floor(-13964.25, 4821.18))
        # Sweep plausible button delays and running speeds over the actual
        # floor triangles. This checks the steering line, not native physics.
        for delay, speed in ((1, .16), (2, .164), (3, .15), (3, .164)):
            pilot = route.Pilot()
            runners = [[-13974.19, 4820.42] for _ in range(3)]
            pending = [(0, 0, 0)]*delay
            yaw = 17477
            fire = None
            launches = {}
            applied = (0, 0, 0)
            for t in range(126, 750):
                positions = [(*r, floor(*r)) for r in runners]
                for i, pos in enumerate(positions):
                    if i not in launches:
                        self.assertIsNotNone(pos[2], (t, pos))
                if t % 3 == 0:
                    height = 13368 if fire and t >= fire+150 else 13348.7
                    f = gate_frame(positions[1], height, shooter=positions[2], yaw=yaw)
                    f["STATE"][:3] = positions[0]
                    f["KEYS"][:3] = list(map(str, applied))
                    masks = pilot.inputs(t, f)
                    self.assertEqual(masks[3], 0)
                pending.append(masks[:3])
                applied = pending.pop(0)
                if applied[2] & route.FIRE:
                    self.assertLess(math.dist(positions[2], route.GEAR), 13)
                    fire = fire or t
                for i, mask in enumerate(applied):
                    if i in launches:
                        continue
                    if mask & route.JUMP:
                        self.assertTrue(fire and t > fire+150)
                        x, y = runners[i]
                        self.assertTrue(-13947.4 < x < -13946.35)
                        self.assertTrue(4836.8 < y < 4839.5)
                        launches[i] = t
                        continue
                    dx = bool(mask & 4)-bool(mask & 8)
                    dy = bool(mask & 2)-bool(mask & 1)
                    if i == 2 and (dx or dy):
                        yaw = (round(math.atan2(dy, dx)*65536/math.tau)+16384) % 65536+1
                    runners[i][0] += speed*dx/max(1, math.hypot(dx, dy))
                    runners[i][1] += speed*dy/max(1, math.hypot(dx, dy))
                if len(launches) == 2:
                    self.assertTrue(9 <= launches[0]-launches[1] <= 30)
                    break
            else:
                self.fail("no takeoff")

    def test_installed_ramp_and_planks(self):
        config = route.ROOT/"patched/local.json"
        if not config.is_file():
            self.skipTest("local game path not configured")
        levels = Path(json.loads(config.read_text(encoding="utf-8-sig"))["gog"]).parent/"Data/World/Levels"
        path = (levels/route.retail.NAME).with_suffix(".gpt")
        if not path.is_file():
            self.skipTest("retail animation stacks not installed")
        gpt = path.read_bytes()
        self.assertEqual(hashlib.sha256(gpt).hexdigest(),
                         "b93693c3429333747a8c098ad7359f013d61525884e0723ada995a00ff9cfd10")
        data = route.read_level(levels, route.retail.NAME, {route.retail.NAME: route.retail.SHA256})
        word, ptr = route.cage_readers(data)

        def surface(mesh, element, point, transform=lambda v: v, expected=None):
            el = ptr(ptr(mesh+20)+4*element)
            x, y = point[:2]
            for i in range(word(el+4) & 65535):
                tri = struct.unpack_from("<3H", data, ptr(el+8)+6*i)
                a, b, c = [transform(struct.unpack_from("<3f", data, ptr(mesh)+j*12)) for j in tri]
                weights = [(v[0]-u[0])*(y-u[1])-(v[1]-u[1])*(x-u[0])
                           for u, v in ((b, c), (c, a), (a, b))]
                if min(weights) >= 0:
                    if expected:
                        self.assertEqual(tri, expected)
                        self.assertGreater(min(weights)/sum(weights), .1)
                    return sum(v[2]*w for v, w in zip((a, b, c), weights))/sum(weights)

        # GAM/Initeng.c, A3d.h: clip 332 channel 3 (far, rotated
        # 180 degrees) and 4 (near), frame-zero translation = vector*dist.
        first = struct.unpack_from("<H", gpt, 0x102c+56*(332-289)+48)[0]

        def plank(st, channel):
            matrix = ptr(ptr(st+12)+36)
            origin = struct.unpack_from("<3f", data, matrix+4)
            basis = [struct.unpack_from("<3f", data, matrix+16+12*i) for i in range(3)]
            ch = 0x3bb58+16*(first+channel-2-2509)
            self.assertEqual(struct.unpack_from("<2H", gpt, ch), (1, channel))
            key = 0x686fc+36*(struct.unpack_from("<H", gpt, ch+12)[0]-23344)
            dist = struct.unpack_from("<f", gpt, key+12)[0]
            index = struct.unpack_from("<H", gpt, key+26)[0]
            offset = struct.unpack_from("<3f", gpt, 0x3214+12*(index-23596))

            def transform(v):
                local = [x*dist+(-y if channel == 3 and j < 2 else y)
                         for j, (x, y) in enumerate(zip(offset, v))]
                return [p+sum(x*y for x, y in zip(row, local)) for p, row in zip(origin, zip(*basis))]
            return transform

        for uid, st in ((26, 0x7201), (27, 0x7b8d)):
            x, y, z = route.PLANKS[uid]
            far = plank(st, 3)
            for dx, dy in ((0, 0), (2, 0), (-2, 0), (0, 2), (0, -2)):
                self.assertAlmostEqual(surface(0xf522c, 0, (x+dx, y+dy), far), z, delta=.45)
        near = plank(0x7201, 4)
        for x, y, z, above in ((-13684.89, 4920.58, 13333.01, True), (-13684.82, 4920.53, 13332.76, False)):
            self.assertEqual(z > surface(0xf522c, 0, (x, y), near), above)
        self.assertAlmostEqual(surface(0x66468, 0, (-13681.2061, 4917.61035)), 13318.3076, delta=.002)
        # r22: crossing is well inside the far plank, unlike r21's seam.
        xy = (-13679.6035, 4920.07764)
        z = surface(0xf522c, 0, xy, plank(0x7201, 3), (4, 1, 5))
        self.assertTrue(13332.7695 < z < 13332.8359)
        self.assertAlmostEqual(surface(0x66468, 0, xy, expected=(5, 4, 0)), 13318.3076, delta=.001)
        # r22 revision 7: an independent approach, same two triangles.
        xy = (-13679.5195, 4920.14697)
        z = surface(0xf522c, 0, xy, plank(0x7201, 3), (4, 1, 5))
        self.assertTrue(13332.7793 < z < 13332.8457)
        self.assertAlmostEqual(surface(0x66468, 0, xy, expected=(5, 4, 0)), 13318.3076, delta=.001)
        for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
            self.assertAlmostEqual(surface(0xf522c, 0, (-13671+dx, 4906.5+dy), plank(0x7b8d, 3)),
                                   13329.1, delta=.35)
        from qa.earned_drop import intersections, triangles
        for name, ipo in (("post", 0x44488), ("shore", 0x44aa0)):
            faces = list(triangles(data, ptr, ipo))
            x, y, z = route.FOOTING[name]
            for dx, dy in ((0, 0), (.65, 0), (-.65, 0), (0, .65), (0, -.65)):
                a, b = (x+dx, y+dy, z+1), (x+dx, y+dy, z-1)
                self.assertAlmostEqual(min(intersections(faces, a, b))[2][2], z, delta=.05)

        # Sweep the grounded part only, starting at r21's last common
        # command. The first jump must still have runway when applied.
        for delay, speed in ((1, .145), (2, .16), (3, .164), (4, .17)):
            x, y = -13717.52, 4934.54
            pending, active = [4]*delay, 4
            pilot = route.Crossing()
            for t in range(270):
                p = (x, y, surface(0x636f4, 2, (x, y)))
                self.assertIsNotNone(p[2])
                if not t % 3:
                    mask = pilot.step(t, p, pontoon_frame(p, key=active))
                pending.append(mask)
                active = pending.pop(0)
                if active & route.JUMP:
                    self.assertEqual(active, 21)
                    self.assertTrue(-13697.5 < x < -13696)
                    self.assertTrue(4930 < y < 4933)
                    break
                self.assertIn(active, (4, 5))
                x += speed if active == 4 else speed/math.sqrt(2)
                y -= 0 if active == 4 else speed/math.sqrt(2)
            else:
                self.fail("no ramp launch")

    def test_release_lift_and_echo_required_for_glide(self):
        for echo, rise, release in ((True, True, True), (False, True, True),
                                    (True, False, True), (True, True, False)):
            pilot = route.Pilot()
            pilot.entrance.bank = len(route.BANK)
            commands = []
            for t in range(360, 424, 3):
                age = t-360
                p = (-13947+age*.12, 4837.5, 13357.4+min(4, age*.15)*rise)
                held = 16 if echo and age >= 6 and (age < 24 or not release) else 0
                f = dock_frame(p, (22, route.DOCK[22]), key=held, clip=81) if age else gate_frame(p, 13368)
                commands.append(pilot.command(t, f)[1])
            self.assertEqual(commands[0], 20)
            self.assertFalse(any(k & 16 for k in commands[8:14]))
            self.assertEqual(bool(commands[14] & 16), echo and rise and release)

    def test_ride_and_transfer_only_on_observed_decks(self):
        pilot = route.Pilot(3)  # archived mesh-height controls
        pilot.entrance.bank = len(route.BANK)
        dock = (22, route.DOCK[22])
        lip = (-13947, 4837.5, 13357.4)
        self.assertEqual(pilot.command(357, dock_frame(lip)), (2, 0))
        self.assertEqual(pilot.command(360, gate_frame(lip, 13368)), (2, 20))
        pilot.command(363, dock_frame(lip, dock, key=20))
        pilot.command(387, dock_frame((-13944, 4837.5, 13361), dock, key=4, clip=82))
        x, y, z = dock[1]
        for t in (483, 486):
            pilot.command(t, dock_frame((x, y, z+4), dock, clip=22))
        self.assertEqual(pilot.entrance.stage, "jump")
        for t in (519, 522, 525):
            self.assertEqual(pilot.command(t, dock_frame((x, y, z+2.4), dock)), (2, 0))
        self.assertEqual(pilot.entrance.stage, "ride")
        for t in (900, 903):
            self.assertEqual(pilot.command(t, dock_frame((-13877, 4825, 13357),
                                                        (22, (-13877, 4825, 13354.6)))), (2, 0))
        p = (-13807, 4809, 13357.7)
        end = (22, (-13808.8, 4808, 13355.3))
        self.assertEqual(pilot.command(1101, dock_frame(p, end)), (2, 0))
        self.assertEqual(pilot.command(1104, dock_frame(p, end, (21, route.DOCK[21]))), (2, 22))
        self.assertEqual(pilot.entrance.uid, 21)
        self.assertEqual(pilot.command(1107, dock_frame(p, key=22)), (2, 22))
        deck = (21, route.DOCK[21])
        p = (-13793.8, 4817.9, 13354.8)
        pilot.command(1242, dock_frame(p, deck))
        self.assertEqual(pilot.command(1245, dock_frame(p, deck, (20, route.DOCK[20]))), (2, 18))
        pilot.command(1248, dock_frame(p, key=18))
        for t in (1380, 1383):
            pilot.command(t, dock_frame((-13791.5, 4829.8, 13355.1), (20, route.DOCK[20])))
        p = (-13795, 4925.6, 13340)
        end = (20, (-13795, 4925.6, 13337.6))
        self.assertEqual(pilot.command(2001, dock_frame(p, end)), (2, 26))
        pilot.command(2004, dock_frame(p, end, key=26))
        self.assertEqual(pilot.command(2124, dock_frame((-13801, 4933, 13342), clip=30)), (2, 1))
        for i, position in enumerate(route.RIM):
            pilot.command(2310+i*60, dock_frame((*position, 13349.4)))
        self.assertEqual(pilot.leg, 4)
        self.assertIsNone(pilot.target)

    def test_wire_height_and_short_runups_between_live_decks(self):
        pilot = route.Pilot(4)
        pilot.entrance.bank = len(route.BANK)
        self.assertEqual(pilot.command(360, gate_frame((-13947, 4837.5, 13357.4), 13368)), (2, 20))
        dock = (22, route.DOCK[22])
        x, y, z = dock[1]
        pilot.command(363, dock_frame((-13946, 4837.5, 13357.6), dock, key=20))
        for t, dz, clip in ((510, 2.41, 0), (513, 2.2, 0), (543, .1, 22), (552, 0, 123), (570, .1, 0)):
            pilot.command(t, dock_frame((x, y, z+dz), dock, clip=clip))
            self.assertEqual(pilot.entrance.stage, "jump")
        pilot.command(573, dock_frame((x, y, z+.1), dock, clip=0))
        self.assertEqual(pilot.entrance.stage, "ride")
        bend = (22, (-13808, 4809, 13352.5))
        end = (22, (-13800.4, 4807.83, 13353.4))
        middle = (21, route.DOCK[21])
        last = (20, route.DOCK[20])
        self.assertEqual(pilot.command(1302, dock_frame(bend[1], bend, middle)), (2, 0))
        self.assertEqual(pilot.command(1350, dock_frame(end[1], end)), (2, 0))
        self.assertEqual(pilot.command(1353, dock_frame(end[1], end, middle, clip=70)), (2, 0))
        self.assertEqual(pilot.command(1356, dock_frame(end[1], end, middle)), (2, 6))
        launch = (-13799.4, 4808.9, 13353.4)
        self.assertEqual(pilot.command(1359, dock_frame(end[1], end, middle, key=6, clip=12)), (2, 6))
        self.assertEqual(pilot.command(1365, dock_frame(launch, end, middle, key=6, clip=159)), (2, 6))
        self.assertEqual(pilot.command(1368, dock_frame(launch, end, middle, key=6)), (2, 22))
        pilot.command(1371, dock_frame(launch, middle, key=22))
        for t in (1512, 1515):
            self.assertEqual(pilot.command(t, dock_frame(middle[1], middle)), (2, 0))
        self.assertEqual(pilot.command(1518, dock_frame(middle[1], middle, last)), (2, 2))
        launch = (-13793.9, 4818.3, 13352.4)
        self.assertEqual(pilot.command(1530, dock_frame(launch, middle, last, key=2)), (2, 18))
        pilot.command(1533, dock_frame(launch, last, key=18))
        for t in (1662, 1665):
            self.assertEqual(pilot.command(t, dock_frame(last[1], last)), (2, 0))
        end = (20, (-13795, 4925.6, 13337.6))
        self.assertEqual(pilot.command(2352, dock_frame(end[1], end)), (2, 26))

    def test_parent_motion_needs_continuous_hierarchy_and_bound_moves(self):
        for uid in (22, 20):
            x, y, z = route.DOCK[uid]
            frames, moves = {}, []
            for t in range(1, 107):
                p = (x+max(0, t-90)*.15, y, z)
                frames[t] = platforms(dock_frame(p, (uid, (round(p[0], 1), y, z)), clip=0), (uid, 2))
                if t >= 90:
                    flags = 24 if t == 90 else 25
                    moves.append(f"MOVE1 {t} 2 17 Morb_10 0 767 0 767 {flags} 0 {p[0]} {y} {z}".split())
            points = {t: route.pose(f) for t, f in frames.items()}
            flags = [["97", f"Morb_10:{uid}:tonneau_vase:OLD_tonneau_res", "15", "0", "1", "2"]]
            report = dict(revision=4, barrel_ai={uid: dict(first_true=90, through=103)},
                          barrel_flags=flags, switch_edges=[])
            with tempfile.TemporaryDirectory() as tmp:
                trace = Path(tmp)/"a.trace"
                route.approach(trace, frames, points, {97: 90}, report)
                self.assertIsNone(report["decks"][uid]["ride"])
                report["barrel_ai"][uid]["through"] = 106
                route.approach(trace, frames, points, {97: 90}, report)
                self.assertIsNotNone(report["decks"][uid]["ride"])
                with patch.object(route, "rows", return_value=moves):
                    route.movement(trace, frames, points, 107, report)
                    for column, value in ((9, "1"), (10, "7"), (12, str(y+.25)), (7, "4"), (3, "18")):
                        saved = moves[6][column]
                        moves[6][column] = value
                        with self.assertRaises(ValueError):
                            route.movement(trace, frames, points, 107, report)
                        moves[6][column] = saved
                    moves.pop(6)
                    with self.assertRaisesRegex(ValueError, "Missing native P2 support"):
                        route.movement(trace, frames, points, 107, report)


class MorbTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.write(fixture())

    def write(self, files):
        for name, data in files.items():
            (self.folder/name).write_text(data, encoding="ascii")

    def reject(self, name, before, after, reason):
        path = self.folder/name
        original = path.read_text()
        self.assertIn(before, original)
        path.write_text(original.replace(before, after, 1))
        try:
            with self.assertRaisesRegex(ValueError, reason):
                route.audit(self.folder)
        finally:
            path.write_text(original)

    def test_native_variants_and_repeated_veto(self):
        for uid, expected in ((128, 0x20000), (129, 0x30001), (130, 0x30000)):
            with self.subTest(uid=uid):
                files = fixture(uid)
                rule = CHOICES[uid][0]
                files["a.trace.ai"] += (f"morb_10 128 {uid} {rule} eProc_ChangeMap -1\n"
                                        f"morb_10 128 {uid} {rule} MORB_REQUEST_SEAT 0\n")
                self.write(files)
                report = route.audit(self.folder)
                self.assertEqual(report["submaps"], [(8, 0), (127, expected)])
                self.assertEqual(report["attempts"], [(90, uid)])
                self.assertEqual(report["tick"], 120)
                self.assertEqual(set(report["controls"]), {1, 2, 3, 4})
                self.assertTrue(report["peer_agreement"])

    def test_navigation_excludes_inactive_and_retries_blocked(self):
        pilot = route.Pilot()
        f = frame((-13544.73, 4950.835, 13324.37))
        self.assertEqual(pilot.command(87, f), (None, 0))
        self.assertEqual(pilot.command(90, f), (2, 4))
        self.assertEqual(pilot.target, 130)
        for t in range(93, 334, 3):
            pilot.command(t, f)
        self.assertEqual(pilot.target, 128)
        pilot = route.Pilot()
        f["WORLD"].append("130,gen,change,2,0,0,-13532,4949,13322")
        pilot.command(90, f)
        self.assertEqual(pilot.target, 128)
        spawn = frame((-13974.2, 4820.42, 13356.1),
                      *(f"{uid},gen,change,2,0,0,0,0,0" for uid in CHOICES))
        pilot = route.Pilot()
        self.assertEqual(pilot.command(90, spawn)[0], 2)
        self.assertEqual(pilot.leg, 0)
        spawn["SCENE"] = ["123"]
        self.assertEqual(pilot.command(93, spawn), (None, 0))

    def test_dispatch_or_wrong_branch_not_selection(self):
        for field, replacement in (("MORB_RANGE_SEAT 2", "MORB_RANGE_SEAT 1"),
                                   ("MORB_REQUEST_SEAT 2", "MORB_REQUEST_SEAT 0"),
                                   ("6 eProc_ChangeMap", "7 eProc_ChangeMap"),
                                   ("127 130 6 MORB", "128 130 6 MORB"),
                                   ("eCond_Lesser 1", "eCond_Lesser 0")):
            self.reject("a.trace.ai", field, replacement, "matching request")
        self.reject("a.trace", "35 51 0", "35 52 0", "switch edge")
        self.reject("a.trace", "PLACED", "EXIT 127 morb_20\nPLACED", "interrupted")
        self.reject("a.interaction.log", "LEVEL 120 127", "LEVEL 120 126", "clock")

    def test_placement_is_not_submap_proof(self):
        for bad in ("4b95f515", "6d71253f", "ffffffff"):
            self.reject("game.log", "eng.submap=71986f7e", "eng.submap="+bad, "submap/entry")
        self.reject("game.log", "tmr.trame="+route.digest(128), "tmr.trame="+route.digest(127), "clock")
        self.reject("a.trace", "127 15 15", "127 15 7", "partial")
        self.reject("a.trace", "127 15 15", "128 15 15", "partial")
        self.reject(WORLD, "EXTRA 120 12 -13524.370", "EXTRA 120 12 -13534.370", "left behind")
        path = self.folder/"game.log"
        path.write_text(path.read_text().replace("eng.submap=4b95f515", "eng.submap=6d71253f"))
        with self.assertRaisesRegex(ValueError, "submap/entry"):
            route.audit(self.folder)

    def test_idle_primary_inside_trigger_invalidates_guest_proof(self):
        for name in (WORLD, "p1.log", "p2.log", "p3.log", "p4.log"):
            path = self.folder/name
            path.write_text(path.read_text().replace("STATE 119 -13544.342", "STATE 119 -13532.000"))
        with self.assertRaisesRegex(ValueError, "isolated P2"):
            route.audit(self.folder)

    def test_four_real_inputs_and_consensus(self):
        self.reject("p4.log", "STATE 120 -13524", "STATE 120 -13525", "divergent")
        self.reject("p1.log", "INPUTT 31 0 90", "INPUTT 31 4 90", "wrong command")
        self.reject("native.input.log", "POLL 91 2 31 22", "POLL 91 2 31 23", "unbound input")
        self.reject("relay.input.log", "COMMIT 90 2 22", "COMMIT 90 2 23", "relay lease")
        self.reject("a.movement.log", "MOVE1 95 2 102", "MOVE1 95 2 107", "movement lease")
        self.reject("a.heading.log", "16385 0 1", "16385 1 0", "heading")
        self.reject(WORLD, "LIFE 240 0", "LIFE 240 2", "Lost hero")

    def test_passenger_wire_must_match_on_every_socket(self):
        files = fixture()
        plan = json.loads(files["route.json"])
        plan.update(revision=5, watch=route.WATCH)
        files["route.json"] = json.dumps(plan)
        row = "PLATFORM 94 1 22,32767,0,0,0,32767,0,R2\n"
        for name in (WORLD, "p1.log", "p2.log", "p3.log", "p4.log"):
            files[name] = files[name].replace("WORLD 94 ", row+"WORLD 94 ")
        self.write(files)
        report = route.inspect(self.folder)
        self.assertTrue(report["peer_agreement"])
        self.assertFalse(report["passed"])
        self.reject("p1.log", row, row.replace("R2", "R3"), "divergent PLATFORM")
        self.reject("p4.log", row, "", "incomplete")

    def test_inputs_alone_and_group_motion_do_not_count(self):
        for options in (dict(frozen=4), dict(follow=3)):
            self.write(fixture(**options))
            with self.assertRaisesRegex(ValueError, "independently resume"):
                route.audit(self.folder)

    def test_no_contact_retains_approach(self):
        (self.folder/"a.trace").write_text("VISIT 8 Morb_10\n")
        (self.folder/"a.trace.ai").write_text("Morb_10 126 130 1 MORB_RANGE_SEAT 0\n")
        report = route.inspect(self.folder)
        self.assertFalse(report["passed"])
        self.assertEqual(report["closest"][130][1], 119)
        self.assertEqual(report["attempts"], [(90, 130)])
        self.assertEqual(report["placements"], [])
        self.assertTrue(report["peer_agreement"])
        self.reject("p3.log", "INPUTT 31 0 90", "INPUTT 31 32 90", "wrong command")

    def test_gear_trace_requires_same_native_type_zero_branch(self):
        plan = json.loads((self.folder/"route.json").read_bytes())
        plan.update(revision=3, watch="128,129,130,22,21,20,53,54")
        self.write({"route.json": json.dumps(plan),
                    "a.trace": "VISIT 8 Morb_10\n",
                    "a.trace.ai": "Morb_10 97 53 1 eCond_HitByCollider 1\n"
                                  "Morb_10 97 53 1 eFunc_GetColliderType -1\n"
                                  "Morb_10 97 53 1 eCond_Equal 0\n"
                                  "Morb_10 98 53 1 eCond_HitByCollider 1\n"
                                  "Morb_10 99 53 1 eFunc_GetColliderType -1\n"
                                  "Morb_10 99 53 1 eCond_Equal 1\n"
                                  "Morb_10 101 53 1 eCond_HitByCollider 1\n"
                                  "Morb_10 101 53 1 eFunc_GetColliderType -1\n"
                                  "Morb_10 101 53 1 eCond_Equal 1\n"
                                  "Morb_10 102 54 1 eProc_SetPersoAbsolutePosition -1\n",
                    "shot.log": "SHOT Morb_10 98 ALLOC 1 4 0 3 103 1 projectiles Alw_Projectile_\n"})
        report = route.inspect(self.folder)
        self.assertFalse(report["passed"])
        self.assertEqual(report["grille_ai"], dict(checks=3, hits=[90, 91, 94],
                                                    accepted=[94], first_position=95))
        self.assertEqual(report["grille"]["shots"], [(91, 103)])
        self.assertIsNone(report["grille"]["first_lift"])

    def test_revision_and_barrel_observations(self):
        path = self.folder/"route.json"
        plan = json.loads(path.read_bytes())
        plan["revision"] = 2
        path.write_text(json.dumps(plan))
        with self.assertRaisesRegex(ValueError, "manifest"):
            route.audit(self.folder)
        plan["watch"] = "128,129,130,22,21,20"
        path.write_text(json.dumps(plan))
        ai = self.folder/"a.trace.ai"
        ai.write_text("Morb_10 95 22 1 eCond_HierIsSonOfActor 0\n"
                      "Morb_10 98 22 1 eCond_HierIsSonOfActor 1\n"+ai.read_text())
        report = route.audit(self.folder)
        self.assertEqual(report["barrel_ai"][22],
                         dict(node="eCond_HierIsSonOfActor", checks=2, first_true=91))
        self.assertEqual(report["tick"], 120)
        plan["revision"] = 3
        path.write_text(json.dumps(plan))
        with self.assertRaisesRegex(ValueError, "manifest"):
            route.audit(self.folder)
        plan["watch"] += ",53,54"
        path.write_text(json.dumps(plan))
        with self.assertRaisesRegex(ValueError, "Missing gear hit"):
            route.audit(self.folder)

    def test_exception_preserves_private_diagnostics(self):
        async def fail(work, folder, ticks):
            self.assertNotIn("OSO_ENTRY", os.environ)
            self.assertNotIn("OSO_TEST_WIPE", os.environ)
            self.assertEqual(os.environ["OSO_AI_WATCH"], "128,129,130,22,21,20,53,54")
            self.assertEqual(os.environ["OSO_SHOT_LOG"], str(folder/"shot.log"))
            (folder/"p2.log").write_text("ID 2\n")
            (work/"game.log").write_text("partial")
            (work/"world.txt").write_text("partial world")
            raise RuntimeError("interrupted host")

        with patch.object(route, "ROOT", self.folder), patch.object(route, "layout"), \
                patch.object(route, "host_hash", return_value="b"*64), patch.object(route, "session", fail), \
                patch.dict(os.environ, OSO_ENTRY="1", OSO_TEST_WIPE="1"), contextlib.redirect_stdout(io.StringIO()):
            with self.assertRaisesRegex(RuntimeError, "interrupted host"):
                route.record(400)
        folder, = (self.folder/"buildlogs/evidence").iterdir()
        self.assertEqual((folder/"game.log").read_text(), "partial")
        self.assertEqual((folder/"world.txt").read_text(), "partial world")
        self.assertEqual((folder/"p2.log").read_text(), "ID 2\n")
        self.assertIn("interrupted host", (folder/"failure.txt").read_text())
        self.assertFalse(json.loads((folder/"diagnostic.json").read_bytes())["passed"])


if __name__ == "__main__":
    unittest.main()
