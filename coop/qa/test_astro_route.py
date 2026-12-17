"""Offline geometry, controls and fail-closed journal tests. No game process."""
import asyncio
from collections import defaultdict, deque
import itertools
import json
import math
from pathlib import Path
import shutil
import struct
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import astro_route as route
from qa.astro_route import add, cross, dot, sub


R12 = route.ROOT/"buildlogs/evidence/astro-route-5_wo0nqu"
R12_EXIT = route.ROOT/"buildlogs/evidence/astro-route-4nwdn9m4"
R15_EXIT = route.ROOT/"buildlogs/evidence/astro-route-0in8nrqn"


def rotate(a, b, angle):
    s, c = math.sin(angle), math.cos(angle)
    return (tuple(c*x+s*y for x, y in zip(a, b)),
            tuple(c*y-s*x for x, y in zip(a, b)))


class Model:
    """Approximate PC input response for route design, never exit evidence."""
    def __init__(self):
        self.i = (-.990117, -.017283, .139173)
        self.j = (.139925, -.188396, .972074)
        self.k = cross(self.i, self.j)
        self.p = add((82.788055, -217.538818, 116.795), self.k, 1.5)
        self.x = self.y = 0

    def vehicle(self):
        return ["14", "11", "13", "2", "1", "1", "14",
                *map(str, add(self.p, self.k, -1.5)),
                *(str(round(x*32767)) for x in self.i+self.j+self.k)]

    def step(self, mask):
        # Procedur.c: diagonal normalization, 60% previous keyboard value,
        # immediate reset on neutral. Pitch then roll then yaw.
        h = bool(mask & 4)-bool(mask & 8)
        v = bool(mask & 1)-bool(mask & 2)
        scale = 40/math.hypot(h, v) if mask else 0
        self.x = .6*self.x + h*scale if mask else 0
        self.y = .6*self.y + v*scale if mask else 0
        turn = math.radians(.01848)
        self.p = add(self.p, self.j, -11/30)
        self.j, self.k = rotate(self.j, self.k, int(self.y)*turn)
        self.i, self.k = rotate(self.i, self.k, -int(self.x)*turn)
        self.i, self.j = rotate(self.i, self.j, int(self.x)*turn)


def simulate(delay=2):
    plane = Model()
    pilot = route.Pilot()
    pending = [0]*delay
    for t in range(3, 4000):
        plane.step(pending.pop(0))
        key = pilot.steer(plane.vehicle(), delay)
        pending.append(key)
        yield t, pilot.leg, plane.p, key
        if math.dist(plane.p, route.EXIT) < 10:
            break


def triangles(data):
    """Indexed geometry for the flight tubes, excluding other level branches."""
    def ptr(offset):
        value, = struct.unpack_from("<I", data, offset)
        if 0x7A70020 <= value < 0x7AEB5CC:
            return value-0x7A70020+0x19D08

    # HIE static superobjects: linked physical object, father sector and
    # indexed triangle mesh. The distant side chamber (0x1e518, 0x1e824)
    # overlaps the post tunnel in world coordinates, not in its sector.
    for obj in range(0x1A10C, 0x1FC74, 4):
        if struct.unpack_from("<I", data, obj)[0] != 32 or not ptr(obj+4):
            continue
        if ptr(obj+28) in (0x1E518, 0x1E824):
            continue
        mesh = ptr(ptr(obj+4)+0x40)
        n, m = struct.unpack_from("<HH", data, mesh+44)
        if data[ptr(mesh+16):ptr(mesh+16)+2*m] != b"\1\0"*m:
            raise ValueError(f"Unexpected primitive at {mesh:#x}")
        vertices = [struct.unpack_from("<3f", data, ptr(mesh)+12*i) for i in range(n)]
        for i in range(m):
            element = ptr(ptr(mesh+20)+4*i)
            count, = struct.unpack_from("<H", data, element+4)
            for j in range(count):
                indices = struct.unpack_from("<3H", data, ptr(element+8)+6*j)
                yield mesh, tuple(vertices[k] for k in indices)


def clearance(point, triangle):
    a, b, c = triangle
    normal = cross(sub(b, a), sub(c, a))
    result = math.inf
    inside = True
    for x, y in ((a, b), (b, c), (c, a)):
        edge, v = sub(y, x), sub(point, x)
        if dot(cross(edge, v), normal) < 0:
            inside = False
        k = min(1, max(0, dot(edge, v)/max(dot(edge, edge), 1e-10)))
        result = min(result, math.dist(point, add(x, edge, k)))
    if inside and dot(normal, normal):
        return abs(dot(sub(point, a), normal))/math.hypot(*normal)
    return result


def nearby(data):
    grid = defaultdict(list)
    for mesh, tri in triangles(data):
        ranges = [range(math.floor((min(a)-3)/6), math.floor((max(a)+3)/6)+1)
                  for a in zip(*tri)]
        for cell in itertools.product(*ranges):
            grid[cell].append((mesh, tri))
    return grid


def distances(grid, path):
    for t, leg, p, mask in path:
        cell = tuple(math.floor(x/6) for x in p)
        for mesh, tri in grid.get(cell, ()):
            yield clearance(p, tri), hex(mesh), t, leg, tuple(round(v, 2) for v in p)


class SteeringTests(unittest.TestCase):
    def test_r11_controls_and_crashes(self):
        root = route.ROOT/"buildlogs/evidence/shell-flight-uuy5g8l8"
        if not root.is_dir():
            self.skipTest("r11 journals not installed")
        for arm, crash in (("neutral", 153), ("left", 165), ("right", 161)):
            with self.subTest(arm=arm):
                frames = route.flight.host_frames(root/arm)
                report = {}
                commands = route.trajectory(frames, report)
                self.assertEqual(report["last_flight_tick"], crash-1)
                self.assertEqual(frames[crash]["VEHICLE"][3], "3")
                # The two pulses have already rolled the local basis by
                # the pull-up point; the same world turn needs different keys.
                self.assertEqual(next(k for k in commands.values() if k),
                                 {"neutral": route.DOWN, "left": route.RIGHT, "right": route.LEFT}[arm])
                self.assertRaises(ValueError, route.visits, root/arm, frames, {})
                model = Model()
                for t in range(3, crash-1):
                    model.step(int(frames[t]["KEYS"][0]))
                    recorded = frames[t]["VEHICLE"]
                    predicted = model.vehicle()
                    self.assertLess(math.dist(list(map(float, recorded[7:10])),
                                              list(map(float, predicted[7:10]))), .25)
                    self.assertLess(max(abs(int(a)-int(b)) for a, b in
                                        zip(recorded[10:16], predicted[10:16])), 50)

    def test_closed_loop_pulls_out_and_handles_input_delay(self):
        for delay in range(1, 7):
            with self.subTest(delay=delay):
                path = list(simulate(delay))
                self.assertGreater(path[147][2][1], -195)
                self.assertGreater(path[147][2][2], 75)
                self.assertTrue({2, 5, 6, 9, 10} <= {mask for _, _, _, mask in path})
                self.assertEqual({leg for _, leg, _, _ in path}, set(range(len(route.COURSE)-1)))
                self.assertLess(math.dist(path[-1][2], route.EXIT), route.RADIUS)
                self.assertLess(path[-1][0], route.TICKS-30)

    @unittest.skipUnless(R12.is_dir(), "r12 journals not installed")
    def test_r12_backlog_and_wipes_are_diagnostics_only(self):
        result = route.inspect(R12)
        self.assertFalse(result["passed"])
        self.assertIn("natural", result["error"])
        self.assertEqual(len(result["wipe_ticks"]), 11)
        self.assertEqual(len(result["attempts"]), 12)
        first, second = result["attempts"][:2]
        self.assertEqual(result["last_flight_tick"], 354)
        self.assertEqual((result["best_mount"], first["crash_tick"], second["mount"]), (3, 355, 480))
        self.assertEqual((first["nearest_leg"], first["max_input_age"]), (6, 42))
        self.assertAlmostEqual(first["cross_track"], 8.25, delta=.02)
        self.assertAlmostEqual(first["furthest_along"], 107.49, delta=.02)
        self.assertAlmostEqual(first["percent"], 9.05, delta=.02)
        self.assertLess(second["percent"], 3)
        self.assertNotIn("crash_tick", result["attempts"][-1])

    @unittest.skipUnless(R12.is_dir(), "r12 journals not installed")
    def test_r12_sample_schedule_through_first_impact(self):
        # Replay the actual holds and skipped sequences, including a 42-tick
        # backlog. The model uses new decisions, not the recorded key masks.
        frames = route.flight.host_frames(R12)
        sources = {r[1]: int(r[3]) for r in route.rows(R12/"p1.log") if r[0] == "INPUTT"}
        pilot, plane = route.Pilot(), Model()
        keys = {0: 0, 1: 0, 2: 0}
        for t in range(3, 356):
            source = sources.get(frames[t]["SAMPLES"][1], 0)
            plane.step(keys[source])
            keys[t] = pilot.steer(plane.vehicle(), t-source if source else 3)
        self.assertEqual(frames[355]["VEHICLE"][3], "3")
        self.assertLess(route.basis(frames[354]["VEHICLE"])[0][2], 53)
        self.assertGreater(plane.p[2], 58)
        self.assertGreater(plane.p[1], -125)
        self.assertLess(route.nearest_course(plane.p)[0], 4)

    def test_buffered_frames_and_fresh_mount(self):
        # In-memory peer, including repeated acknowledgements. A single
        # socket can see multiple mounts without a new LEVEL announcement.
        lines, expected = [], []
        for duration in (300, 100):
            plane, pilot = Model(), route.Pilot()
            for local in range(duration):
                t = len(expected)+1
                delay = 2 + local % 4
                ack = t-delay+1 if local >= delay else 0
                plane.step(expected[ack-2] if ack else 0)
                v = plane.vehicle()
                if not local:
                    v[3:5] = ["1", "0"]
                expected.append(pilot.steer(v, delay))
                lines.extend((f"VEHICLE {t} {' '.join(v)}\n".encode(), f"SAMPLE {t} {ack}\n".encode(),
                              f"WORLD {t} 12 12 0 0\n".encode()))
        self.assertIn(route.DOWN, expected[300:])
        with TemporaryDirectory() as tmp:
            for seat in route.SEATS:
                raw = iter(lines + [b""])

                async def read():
                    line = next(raw)
                    if seat != 1 and line.startswith(b"SAMPLE "):
                        return line.rsplit(b" ", 1)[0]+b" 0\n"
                    return line

                writer = SimpleNamespace(write=Mock(), drain=AsyncMock())
                peer = SimpleNamespace(slot=seat, seq=0, writer=writer, _line=read)
                asyncio.run(route.stream(peer, Path(tmp)))
                sends = [(int(r[3]), int(r[2])) for r in route.rows(Path(tmp)/f"p{seat}.log")
                         if r[0] == "INPUTT"]
                self.assertEqual(sends[0], (0, 0))
                if seat == 1:
                    self.assertEqual(sends[1:], list(enumerate(expected, 1)))
                else:
                    self.assertTrue(all(not key for _, key in sends))
                    self.assertLessEqual(max(b[0]-a[0] for a, b in zip(sends, sends[1:])), 6)

    def test_retail_tubes_and_bars(self):
        local = route.ROOT/"patched/local.json"
        if not local.exists():
            self.skipTest("Local game path not configured")
        levels = Path(json.loads(local.read_bytes())["gog"]).parent/"Data/World/Levels"
        if not (levels/route.SNA).exists():
            self.skipTest("Retail Astro_10 not installed")
        route.layout(levels)
        grid = nearby(route.read_level(levels, route.SNA, {route.SNA: route.SHA}))
        # Sample the pivot every ~0.73 units after clearing the spawn tube.
        # This is a static clearance regression, not the native collision test.
        for delay in (1, 3, 6):
            nearest = min(distances(grid, list(simulate(delay))[40::2]))
            self.assertGreater(nearest[0], 1.9, nearest)


class ProofTests(unittest.TestCase):
    """Read-only capture regression and isolated rejection cases."""
    @unittest.skipUnless(R15_EXIT.is_dir(), "r15 Story exit not installed")
    def test_r15_timeout_releases_and_durable_exit(self):
        result = route.inspect(R15_EXIT, require_durable=True)
        self.assertTrue(result["passed"] and result["durable"], result.get("error"))
        self.assertEqual(result["wipe_ticks"], [])
        self.assertEqual((result["last_flight_tick"], result["controller35"], result["pilot_sample"]),
                         (3338, 3339, 3367))
        self.assertEqual(result["neutral_polls"], {"RELEASE": 61, "OPEN": 2, "EXPIRED": 11})
        self.assertEqual(result["world_1005"], dict(before=0, restored=4096, first_tick=3340))
        story = result["story"]
        self.assertEqual((story["revision"], story["world_1005"], story["restart_ticks"]), (2, 4096, 120))
        self.assertEqual(story["owners"], [1, 2, 3, 4])
        self.assertEqual([(p["mask"], p["first"], p["released"]) for p in story["pulses"]],
                         [(1, 43, 75), (2, 43, 75), (4, 46, 75), (8, 48, 77)])

    def test_relay_timeout_is_not_a_command_or_a_sample(self):
        initial = ["RECV 100 1 11 1 2 20 20 OK", "COMMIT 200 1 11 1 2 20 11 OK"]
        release = "COMMIT 400000000 1 11 0 0 23 0 EXPIRED"
        resumed = ["RECV 410000000 1 11 2 4 25 25 OK", "COMMIT 420000000 1 11 2 4 25 11 OK"]

        def verify(lines):
            writes = defaultdict(deque)
            with patch.object(route, "rows", return_value=[s.split() for s in lines]):
                received, commits = route.relay_inputs(Path("."), "11 22 33 44".split(), writes=writes)
            return writes, received[1], commits

        writes, received, commits = verify(initial+[release]+resumed)
        self.assertEqual(list(received), [1, 2])
        self.assertEqual(list(commits), [(1, 1), (1, 2)])
        # A buffered native frame still reads the old command before the
        # release is published, even though its tick exceeds the relay clock.
        self.assertEqual(route.story_poll(writes, 390000000, 24, 1, 1, 11, 2, 3, "OK", "0"), (1, 11, 2))
        self.assertEqual(route.story_poll(writes, 405000000, 25, 1, 0, 0, 0, 0, "RELEASE", "0"), "RELEASE")
        with self.assertRaises(ValueError):
            route.story_poll(writes, 406000000, 25, 1, 1, 11, 2, 4, "OK", "0")
        self.assertEqual(route.story_poll(writes, 430000000, 26, 1, 2, 11, 4, 0, "OK", "0"), (2, 11, 4))
        with self.assertRaises(ValueError):
            route.story_poll(writes, 440000000, 27, 1, 0, 0, 0, 1, "RELEASE", "0")
        for bad in ([release], initial+[release]*2, initial+[release.replace("400000000", "300000000")],
                    initial+[release.replace("11 0 0", "11 0 1")], initial+[release.replace("23 0", "23 11")],
                    initial+[release.replace("EXPIRED", "CLOSED")], initial+[release.replace("EXPIRED", "OK")],
                    initial+[release.replace("1 11", "1 22")], initial+[resumed[1]]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                verify(bad)

    def test_single_guest_open_gap_is_neutral_and_requires_next_read(self):
        data = ("POLL 15 2 7 2 2 2 OK 0\nFRAME 16 1\n"
                "POLL 21 2 0 0 0 3 OPEN 13\nFRAME 22 2\n"
                "POLL 30 2 8 2 2 0 OK 0\nFRAME 31 3\n")
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            def replay(raw, key="0"):
                (path/"native.input.log").write_text(raw)
                frames = {2: dict(KEYS=["0",key], SAMPLES=["1","7","0","0"], OWNERS=["1","2"])}
                writes = {2: deque([(10,0,(7,2,2)), (25,1,(8,2,2))])}
                return route.mailboxes(path, 3, writes=writes, paired=frames)
            self.assertEqual(replay(data)[2,2], "OPEN")
            for old, new in (("3 OPEN", "2 OPEN"), ("21 2", "26 2"), ("2 8 2", "2 7 2"),
                             ("OPEN 13", "OPEN 2"), ("2 0 OK", "2 1 OK")):
                with self.assertRaises(ValueError):
                    replay(data.replace(old,new))
            with self.assertRaises(ValueError):
                replay(data, "2")

    def test_story_neutral_poll_requires_explicit_native_evidence(self):
        writes = {1: deque([(10, 5, (8, 0, 0))])}
        self.assertEqual(route.story_poll(writes, 20, 6, 1, 0, 0, 0, 1, "OPEN", "13"), "OPEN")
        self.assertEqual(route.story_poll(writes, 30, 21, 1, 8, 0, 0, 15, "EXPIRED", "0"), "EXPIRED")
        for fields in ((0, 0, 0, 0, "RELEASE", "0"), (0, 0, 0, 1, "OPEN", "2"),
                       (0, 0, 1, 1, "OPEN", "13"), (0, 0, 0, 3, "OPEN", "13"),
                       (8, 0, 0, 14, "EXPIRED", "0"), (8, 0, 0, 15, "OK", "0"),
                       (8, 0, 0, 0, "INVALID", "0")):
            with self.subTest(fields=fields), self.assertRaises(ValueError):
                route.story_poll(writes, 40, 22, 1, *fields)

    @unittest.skipUnless(R12_EXIT.is_dir(), "r12 mounted exit not installed")
    def test_r12_real_mounted_departure(self):
        result = route.inspect(R12_EXIT)
        self.assertTrue(result["passed"], result.get("error"))
        self.assertFalse(result["durable"])
        self.assertFalse(route.inspect(R12_EXIT, require_durable=True)["passed"])
        self.assertEqual(result["wipe_ticks"], [])
        self.assertEqual(len(result["reactions"]), 8)
        self.assertEqual(result["legs_flown"], 76)
        self.assertEqual(result["vehicle"]["flights"][0]["moving"], 3349)
        self.assertEqual((result["approach"], result["last_flight_tick"],
                          result["controller35"], result["departure_tick"]), (3079, 3351, 3352, 3352))
        self.assertAlmostEqual(result["contact_distance"], 11.864, places=3)
        self.assertAlmostEqual(result["departure_distance"], 11.501, places=3)
        self.assertEqual(result["entry"], (240, 1, 0))
        self.assertEqual(result["hub_ticks"], 68)
        self.assertEqual(result["world_1005"], dict(before=0, restored=4096, first_tick=3353))
        self.assertEqual(result["owners"], [1, 2, 3, 4])
        self.assertEqual((result["pilot_sample"], result["pilot_mask"]), (3378, route.RIGHT))

    @unittest.skipUnless(R12_EXIT.is_dir(), "r12 mounted exit not installed")
    def test_r12_no_earlier_gap_or_passenger_lease_substitution(self):
        frames = route.flight.host_frames(R12_EXIT)
        report = {"controller35": 3352, "legs_flown": 76, "leg": 75}
        missing = dict(frames[3351])
        del missing["VEHICLE"]
        with self.assertRaisesRegex(ValueError, "Missing VEHICLE"):
            route.world({**frames, 3351: missing}, range(3351), 3352, report)
        replaced = dict(frames[3352], OWNERS=["1", "5", "3", "4"])
        with self.assertRaisesRegex(ValueError, "Missing seat"):
            route.world({**frames, 3352: replaced}, range(3351), 3352, report)
        relay = route.relay_inputs(R12_EXIT, frames[1]["OWNERS"])
        polls = route.mailboxes(R12_EXIT, 3352)
        seq, generation, raw = polls[1476, 2]
        self.assertEqual((generation, raw), (0, 0))
        polls[1476, 2] = (seq, 3, raw)
        with self.assertRaisesRegex(ValueError, "P2 native mailbox mismatch"):
            route.peer_check(R12_EXIT, 2, frames, 3352, {}, polls, relay)

    def test_shell_reactions_must_recover_with_matched_reflex(self):
        edges = [s.split() for s in (
            "EDGE 1 Astro_10 14 11 13 0 1 21", "EDGE 2 Astro_10 1 0 0 0 1 10",
            "EDGE 2 Astro_10 14 11 13 0 21 13", "EDGE 2 Astro_10 14 11 13 1 1 3",
            "EDGE 2 Astro_10 1 0 0 0 10 11", "EDGE 20 Astro_10 14 11 13 0 13 6",
            "EDGE 20 Astro_10 14 11 13 1 3 1", "EDGE 50 Astro_10 14 11 13 0 6 13",
            "EDGE 50 Astro_10 14 11 13 1 1 3")]
        self.assertEqual(route.mounted_edges(edges, 200), [(20, 50)])
        for invalid in (edges[:-2], edges[:-1], edges[:5]+edges[7:],
                        edges[:5]+["EDGE 20 Astro_10 14 11 13 0 13 12".split()]+edges[6:],
                        edges[:-1]+["EDGE 51 Astro_10 14 11 13 1 1 3".split()]):
            self.assertRaises(ValueError, route.mounted_edges, invalid, 200)

    def test_controller_requires_ordered_native_predicate_and_write(self):
        frames = {t: {"KEYS": ["6" if t < 120 else "0"]} for t in range(3, 201)}
        events = ["Astro_10 2 14 1 eProc_SetMainActor -1"]
        for t in range(3, 201):
            events.append(f"Astro_10 {t} 14 3 eProc_ReadAnalogJoystick -1")
            if t < 120:
                events.extend(f"Astro_10 {t} 14 3 eProc_RotatePersoAround{axis}withOffset -1"
                              for axis in "XZ")
            if t == 198:
                events.append("Astro_10 198 35 1 eProc_ChangeMyComport -1")
            if t == 199:
                events.extend(("Astro_10 199 35 1 eFunc_DistanceToPerso -1",
                               "Astro_10 199 35 1 eCond_Lesser 0"))
        events.extend("Astro_10 200 35 "+call for call in (
            "1 eFunc_DistanceToPerso -1", "1 eCond_Lesser 1", "1 eProc_ChangeOneCustomBit -1",
            "1 eProc_ChangeMyComport -1", "1 eProc_SetHitPointsInit -1", "1 eFunc_GetHitPoints -1",
            "1 eProc_SetUsedExitIdentifier -1", "1 eCond_Equal 0",
            "2 eCond_Equal 1", "2 eProc_SetBooleanInArray -1", "2 eProc_ChangeMap -1"))
        events.extend(f"Astro_10 200 35 {rule} eCond_Equal 0" for rule in range(3, 9))

        def verify(lines):
            with patch.object(route, "rows", return_value=(r.split() for r in lines)):
                route.native_ai(Path("example.trace"), frames, 198, 200, {"reactions": []})

        verify(events)
        for before, after in (("35 2 eProc_ChangeMap", "36 2 eProc_ChangeMap"),
                              ("eCond_Lesser 1", "eCond_Lesser 0"),
                              ("eCond_Lesser 0", "eCond_Lesser 1"),
                              ("200 35 2 eProc_SetBooleanInArray", "200 35 1 eProc_SetBooleanInArray"),
                              ("eProc_SetUsedExitIdentifier", "eProc_GetUsedExitIdentifier"),
                              ("200 14 3 eProc_ReadAnalogJoystick", "200 14 2 eProc_ReadAnalogJoystick"),
                              ("AroundXwithOffset", "AroundYwithOffset"),
                              ("AroundZwithOffset", "AroundYwithOffset")):
            with self.subTest(before=before):
                self.assertRaises(ValueError, verify, [r.replace(before, after) for r in events])
        self.assertRaises(ValueError, verify, events[:-8]+events[-8:-6][::-1]+events[-6:])
        self.assertRaises(ValueError, verify, events[:-7]+events[-8:])
        self.assertRaises(ValueError, verify,
                          events[:-7]+["Astro_10 200 14 2 eCond_HitByCollider 0"]+events[-7:])

    def test_budget_wipe_and_forced_exit_are_not_proof(self):
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder/"02.trace").write_text("VISIT 1 Mapmonde\n")
            for boundary in ("", "BOUNDARY 200 TEST_EXIT mapmonde 0\n",
                             "BOUNDARY 200 WIPE Astro_10 0\n", "BOUNDARY 200 EXIT Bonux 0\n"):
                (folder/"01.trace").write_text("VISIT 1 Astro_10\n"+boundary)
                with self.assertRaisesRegex(ValueError, "natural"):
                    route.visits(folder, range(260), {})

    def test_recovered_poll_is_valid_but_not_expiry_or_open_error(self):
        log = ["POLL 1 1 2 1 6 0 OK 13", "POLL 2 2 3 2 0 15 EXPIRED 0",
               "POLL 3 3 4 3 0 1 OK 0", "POLL 4 3 4 3 0 1 OPEN 13", "FRAME 5 1"]
        with patch.object(route, "rows", return_value=[s.split() for s in log]):
            self.assertEqual(route.mailboxes(Path("."), 1), {(1, 1): (2, 1, 6)})

    def test_socket_requires_correct_source_sample_and_destination(self):
        # A small slice spanning a map change. No runnable capture is produced.
        frames = {}
        log = ["ID 1", "INPUTT 1 0 0", "TIMED 1", "ROSTER 15", "GENERATIONS 1 2 3 4",
               "LEVEL 1 Astro_10"]
        for t in (1, 2, 3):
            seq = 2 if t == 2 else 0
            mask = 6 if t == 2 else 0
            frames[t] = dict(OWNERS="1 2 3 4".split(), LIFE=["0"]*5,
                             SAMPLES=[str(int(bool(seq))), str(seq)]+["0"]*6,
                             KEYS=[str(mask)]+["0"]*3, STATE="0 0 0 1 1 2 3".split(),
                             WORLD="12 12 0 0".split())
            if t == 3:
                log.append("LEVEL 3 Mapmonde 240 1 0")
            log.extend((f"LIFE {t} 0 0", f"KEYS {t} {mask} 0 0 0", f"ACTIVE {t} 15",
                        f"SAMPLE {t} {seq}", f"STATE {t} 0 0 0 1 1 2 3", f"WORLD {t} 12 12 0 0",
                        f"INPUTT {t+1} {6 if t == 1 else 0} {t}"))

        relay = ({1: {1: (0, 0, 0), 2: (1, 6, 1), 3: (2, 0, 2), 4: (3, 0, 3)}},
                 {(1, 2): (1, 1, 6)})

        def verify(lines):
            with patch.object(route, "rows", return_value=[s.split() for s in lines]):
                return route.peer_check(Path("."), 1, frames, 2, {1: 6, 2: 0}, {}, relay)

        self.assertEqual(verify(log), (240, 1, 0))
        for before, after in (("INPUTT 2 6 1", "INPUTT 2 2 1"), ("SAMPLE 2 2", "SAMPLE 2 0"),
                              ("ACTIVE 2 15", "ACTIVE 2 7"), ("Mapmonde", "Astro_10"),
                              ("240 1 0", "240 2 0"),
                              ("WORLD 3 12", "WORLD 3 11")):
            with self.subTest(before=before):
                self.assertRaises(ValueError, verify, [r.replace(before, after) for r in log])
        relay[1][1, 2] = (1, 0, 0)
        self.assertRaises(ValueError, verify, log)

    def test_idle_heartbeat_cannot_supply_input_or_lease(self):
        def verify(recv, commit):
            events = [("RECV 1 2 2 1 "+recv).split(), ("COMMIT 2 2 2 1 "+commit).split()]
            with patch.object(route, "rows", return_value=events):
                return route.relay_inputs(Path("."), "1 2 3 4".split())

        neutral = "0 1474 0 STALE"
        self.assertEqual(verify(neutral, neutral)[1][2, 1], (1474, 0, 0))
        for invalid in ("8 1474 0 STALE", "0 1474 2 STALE", "0 1474 0 OK"):
            self.assertRaises(ValueError, verify, invalid, neutral)
            self.assertRaises(ValueError, verify, neutral, invalid)

    def test_departure_requires_last_mounted_pose_and_staged_passengers(self):
        def frame(distance):
            p = add(route.EXIT, (0, 0, -1), distance)
            return dict(OWNERS="1 2 3 4".split(), SAMPLES=["1", "12"]+["0"]*6, KEYS=["0"]*4,
                        STATE=[*map(str, p), "1", "0", "0", "0"], WORLD="12 12 0 0".split(),
                        MAXHP=["30", "30"], EXTRA="12 0 0 0 12 30 0 0 0 12 30".split())

        before, end = frame(11.9), frame(11.53)
        before["VEHICLE"] = ["0"]*13 + ["0", "0", "-32767"]

        def verify(final):
            route.departure({2: frame(100), 198: frame(12.27), 199: before, 200: final},
                            200, {"controller35": 200})

        verify(end)
        for changed in (frame(12), frame(5), dict(end, SAMPLES=["0"]*8),
                        dict(end, SAMPLES="1 12 2 7 0 0 0 0".split()),
                        dict(end, EXTRA="12 0 0 1 12 30 0 0 0 12 30".split()),
                        dict(end, CELLS=["0"]*45), dict(end, WORLD=["12", "12", "1", "0", "14,obus"])):
            self.assertRaises(ValueError, verify, changed)

    def test_saved_world_changes_only_1005_at_arrival(self):
        def frame(word, other="12"):
            cells = ["0"]*45
            cells[31:33] = [str(word), other]
            return dict(CELLS=cells, FLAGS=["0"]*7)

        data = {1: frame(2), 2: frame(2), 3: {}, 4: frame(4098), 5: frame(4098, "13")}
        route.saved_world(data, 3, {})
        for tick, changed in ((1, frame(4098)), (2, frame(4098)), (3, frame(2)),
                              (4, frame(4096)), (4, frame(4098, "99")), (5, frame(2))):
            self.assertRaises(ValueError, route.saved_world, {**data, tick: changed}, 3, {})


class StoryTests(unittest.TestCase):
    """Isolated Story codec and restart journals. Never launch a host."""

    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.play, self.cold = self.root/"play", self.root/"restart"
        self.play.mkdir()
        self.cold.mkdir()
        before = self.play/"before"
        before.mkdir()
        path = self.play/"campaign.json"
        game = Campaign(path, ("Astro_10", "Mapmonde"), "Astro_10", dedicated=True)
        for src in self.play.glob("campaign.json*"):
            shutil.copyfile(src, before/src.name)
        initial = route.host.recovery_report(path)
        self.raw = world_snapshot("Mapmonde", 3352, player=True, keys=(1005,))
        game.advance("Mapmonde", (240, 1, 0), prepare=Progress.prepare_transfer(self.raw))
        for src in self.play.glob("campaign.json*"):
            shutil.copyfile(src, self.cold/src.name)
        (self.play/"checkpoint-state.exit").write_bytes(self.raw)
        (self.play/"exit-proof.txt").write_text("3352 Astro_10 mapmonde 0\n")
        (self.play/"transition.txt").write_text("3352 mapmonde\n")
        (self.play/"transition-entry.txt").write_text("3352 240 1 0\n")
        self.cells = list(map(str, world_padding()))
        self.cells[31] = "2147487744"
        for run, info, history in (
                (self.play, initial, "Starting Astro_10\nCAMPAIGN 1 Astro_10 1\n"
                 "Changing level Astro_10 -> Mapmonde\nCAMPAIGN 2 Mapmonde 3353\n"),
                (self.cold, route.host.recovery_report(path), "Starting Mapmonde\nCAMPAIGN 2 Mapmonde 1\n")):
            (run/"host.log").write_text(f"Campaign recovery {json.dumps(info)}\n"
                f"Online campaign {info['level']} visit {info['revision']} save campaign.json\n"
                +history+"Session complete\n")
            (run/"checkpoint-state.entry").write_bytes(self.raw)
            (run/"checkpoint.log").write_text("ENTRY Mapmonde PLAYER\n")
            (run/"entry-update.log").write_text(
                "ENTRY Mapmonde\nFLAGS 1 0 0 0 0 0 0 0\nCELLS 1 "+" ".join(["0"]*45)+
                "\nAPPLIED 1\nFLAGS 2 0 0 0 0 0 0 0\nCELLS 2 "+" ".join(self.cells)+"\n")
        self.restart_journals()
        self.arrival = {3353: route.flight.host_frames(self.cold)[1]}

    def restart_journals(self):
        """One frame of transport delay. Each peer sees only its own SAMPLE."""
        logs = defaultdict(list)
        logs["hub.trace"] = ["VISIT 1 Mapmonde", "EDGE 2 Mapmonde 12 2 11 0 1 2"]
        logs["hub.life.log"] = ["LIFE 60 0 0 0 0 0", "LIFE 120 0 0 0 0 0"]
        relay, native = logs["relay.input.log"], logs["native.input.log"]
        owned = "11 22 33 44"
        pending = {}
        for seat in range(1, 5):
            logs[f"p{seat}.log"] = [f"ID {seat}", "INPUTT 1 0 0", "TIMED 1", "ROSTER 15",
                                  "GENERATIONS "+owned, "LEVEL 1 Mapmonde 240 1 0"]
            relay.append(f"RECV 1 {seat} {11*seat} 1 0 0 0 STALE")
            pending[seat] = (1, 0)
        for t in range(1, 121):
            logs["hub.interaction.log"].append(f"LEVEL {t} {t} Mapmonde")
            masks, samples = [], []
            for seat, (seq, mask) in pending.items():
                masks.append(str(mask))
                samples.extend((str(11*seat), str(seq)) if seq > 1 else ("0", "0"))
                if seq > 1:
                    native.append(f"POLL {10*t} {seat} {seq} {11*seat} {mask} 0 OK 0")
                if seat > 1:
                    logs["hub.movement.log"].append(
                        f"MOVE1 {t} {seat} {11*seat} Mapmonde {mask} 15 {mask} 0 0 0 0 0 0")
            native.append(f"FRAME {10*t+1} {t}")
            shared = [f"FLAGS {t} 0 0 0 0 0 0 0", f"CELLS {t} "+" ".join(self.cells),
                      f"MAXHP {t} 0 0", f"SCENE {t} 0", f"EGATE {t} 0",
                      f"EXTRA {t} 12 0 0 0 0 0 0 0 0 0 0",
                      f"KEYS {t} "+" ".join(masks)+" 0 0 0 0 0 0 0 0"]
            pair = [f"STATE {t} 0 0 0 1 0 0 0", f"WORLD {t} 0 0 1 0 12,World,LevelMapmonde,78,0,0,0,0,0"]
            logs["host.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *shared, f"OWNERS {t} {owned}",
                                           f"SAMPLES {t} "+" ".join(samples), *pair])
            for seat in range(1, 5):
                peer = logs[f"p{seat}.log"]
                peer.extend([f"LIFE {t} 0 0", *shared, f"ACTIVE {t} 15",
                             f"SAMPLE {t} {samples[2*seat-1]}", *pair])
                if seat == 1 or t % 6 == 2*(seat-2):
                    mask = 1 << (seat-1) if 42 <= t < 72 else 0
                    seq = pending[seat][0]+1
                    pending[seat] = seq, mask
                    peer.append(f"INPUTT {seq} {mask} {t}")
                    ns = 10*t+2*seat
                    relay.extend([f"RECV {ns} {seat} {11*seat} {seq} {mask} {t} {t} OK",
                                  f"COMMIT {ns+1} {seat} {11*seat} {seq} {mask} {t} {11*seat} OK"])
        for name, lines in logs.items():
            (self.cold/name).write_text("\n".join(lines)+"\n", encoding="ascii")

    def audit(self):
        return route.durable_replay(self.root, self.arrival, 3352)

    def test_committed_osp_and_four_cold_controls(self):
        before = route.inventory(self.root)
        result = self.audit()
        self.assertEqual((result["revision"], result["world_1005"], result["restart_ticks"]),
                         (2, 2147487744, 120))
        self.assertEqual(result["owners"], [11, 22, 33, 44])
        self.assertEqual([(p["mask"], p["first"], p["released"]) for p in result["pulses"]],
                         [(1, 43, 73), (2, 43, 73), (4, 45, 75), (8, 47, 77)])
        self.assertEqual(route.inventory(self.root), before)

    def test_recorder_isolates_story_and_reconnects_without_forcing_hub(self):
        boxes, sockets = [], []

        async def host_session(work, args, closed):
            self.assertTrue(args.story and args.record_world and args.players == args.capacity == 4)
            self.assertEqual(list(work.iterdir()), [])
            boxes.append(work)
            env = route.host.engine_environment(args, work, work/"stop", 4)
            self.assertNotIn("OSO_TEST_LEVEL_NEXT", env)
            self.assertEqual((env["OSO_ENTRY_TRACE"], env["OSO_INPUT_AUDIT"]), ("1", str(args.trace_dir)))
            if len(boxes) == 1:
                self.assertEqual((args.level, args.frames), ("Astro_10", 3420))
                self.assertFalse(args.campaign.exists())
                game = Campaign(args.campaign, ("Astro_10", "Mapmonde"), args.level, dedicated=True)
                visit = route.host.Route(game, story=True)
                visit.confirmed = True
                visit.last_state = visit.last_world = 3352
                for name in route.EXIT_FILES:
                    shutil.copyfile(self.play/name, work/name)
                self.assertEqual(route.host.next_map(work, visit), 3352)
                self.assertFalse((work/"transition-entry.txt").exists())
                game.advance(visit.level, visit.entry, prepare=Progress.prepare_transfer(self.raw))
            else:
                self.assertEqual((args.level, args.frames), (None, 120))
                self.assertFalse(boxes[0].exists())
                self.assertEqual(route.host.recovery_report(args.campaign)["selected"], "entry")
                self.assertFalse((args.trace_dir/"checkpoint-state.entry").exists())
            (work/"checkpoint-state.entry").write_bytes(self.raw)
            args.port = 12345

        async def connect(address, *, claim):
            self.assertTrue(claim)
            seat = len(sockets) % 4 + 1
            peer = SimpleNamespace(slot=seat, token=b"private", seq=0, close=AsyncMock(),
                                   writer=SimpleNamespace(write=Mock(), drain=AsyncMock()),
                                   _line=AsyncMock(side_effect=[b"WORLD 48 0 0 0 0\n", b""]))
            sockets.append(peer)
            return peer

        patched = self.root/"patched"
        binary = patched/"build/Release/Rayman2.exe"
        binary.parent.mkdir(parents=True)
        binary.write_bytes(b"fixture")
        (patched/"local.json").write_text('{"gog":"fixture"}')
        with patch.object(route, "ROOT", self.root), patch.object(route, "layout"), \
                patch.object(route.host, "session", host_session), patch("net.client.Client.connect", connect), \
                patch.dict(route.os.environ, OSO_TEST_LEVEL_NEXT="Mapmonde"), patch("builtins.print"):
            result = route.record()
        self.assertEqual(len(set(boxes)), 2)
        self.assertEqual(len(sockets), 8)
        self.assertEqual((result/"play/transition-entry.txt").read_bytes(),
                         (self.play/"transition-entry.txt").read_bytes())
        self.assertEqual((result/"restart/checkpoint-state.entry").read_bytes(), self.raw)
        self.assertIn(b"INPUTT 2 2 48", (result/"restart/p2.log").read_bytes())
        self.assertNotIn(b"private", (result/"restart/p2.log").read_bytes())
        self.assertEqual(json.loads((result/"route.json").read_bytes())["files"], route.inventory(result))
        (result/"restart/checkpoint-state.entry").unlink()
        self.assertIn("Changed Story evidence", route.inspect(result)["error"])

    def test_refuse_torn_unrelated_or_wrong_tick_entry(self):
        for file in (self.play/"campaign.json.recovery", self.cold/"campaign.json",
                     next(self.cold.glob("*.entry.reserve")), next(self.play.glob("*.osc.entry")),
                     self.play/"checkpoint-state.exit", self.cold/"checkpoint-state.entry"):
            with self.subTest(file=file):
                data = file.read_bytes()
                file.write_bytes(data[:-1])
                with self.assertRaises((ValueError, OSError)):
                    self.audit()
                file.write_bytes(data)
        with self.assertRaises(ValueError):
            route.story_save(self.play, 3351)
        # A self-consistent primary, mirror, transfer and reserve from another host.
        path = self.cold/"campaign.json"
        path.unlink()
        (self.cold/"campaign.json.recovery").unlink()
        for p in self.cold.glob("*.osc.*"):
            p.unlink()
        game = Campaign(path, ("Astro_10", "Mapmonde"), "Astro_10", dedicated=True)
        game.advance("Mapmonde", route.HUB_ENTRY, prepare=Progress.prepare_transfer(self.raw))
        with self.assertRaisesRegex(ValueError, "different save"):
            self.audit()

    def test_refuse_forged_departure_application_restart_and_leases(self):
        for name, old, new in (
                ("play/exit-proof.txt", "3352", "3351"),
                ("play/transition-entry.txt", "240 1", "240 2"),
                ("play/host.log", "Mapmonde 3353", "Mapmonde 3352"),
                ("play/entry-update.log", "APPLIED 1", "APPLIED 0"),
                ("restart/host.log", "Starting Mapmonde", "Starting Astro_10"),
                ("restart/checkpoint.log", "ENTRY", "RESTORE"),
                ("restart/entry-update.log", "CELLS 1 "+"0 "*32, "CELLS 1 "+"0 "*31+"4096 "),
                ("restart/entry-update.log", "2147487744", "4096"),
                ("restart/entry-update.log", "FLAGS 2 0", "FLAGS 2 1"),
                ("restart/hub.trace", "VISIT 1", "VISIT 3353"),
                ("restart/hub.interaction.log", "LEVEL 1 1", "LEVEL 3353 1"),
                ("restart/hub.life.log", "LIFE 60", "UNOWNED 60"),
                ("restart/host.world.log", "2147487744", "2147483648"),
                ("restart/host.world.log", "OWNERS 90 11", "OWNERS 90 55"),
                ("restart/host.world.log", "SCENE 95 0", "SCENE 95 1"),
                ("restart/hub.movement.log", "MOVE1 60 4 44", "MOVE1 60 4 33"),
                ("restart/p4.log", "Mapmonde 240 1", "Mapmonde 240 2"),
                ("restart/p2.log", "INPUTT 8 2 42", "INPUTT 8 4 42"),
                ("restart/p3.log", "FLAGS 6 0", "FLAGS 6 1"),
                ("restart/p1.log", "SAMPLE 75 75", "SAMPLE 75 74"),
                ("restart/p2.log", "2147487744", "2147483648"),
                ("restart/native.input.log", "POLL 430 2 8 22", "POLL 430 2 8 33"),
                ("restart/relay.input.log", "COMMIT 425 2 22", "COMMIT 425 2 44")):
            with self.subTest(file=name, old=old):
                path = self.root/name
                original = path.read_text()
                self.assertIn(old, original)
                path.write_text(original.replace(old, new, 1))
                with self.assertRaises(ValueError):
                    self.audit()
                path.write_text(original)


if __name__ == "__main__":
    unittest.main()
