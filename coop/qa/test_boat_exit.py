"""Offline protocol and ECO audit tests. No host, executable or playable save."""
import asyncio
from collections import defaultdict
import contextlib
import io
import json
import math
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from qa import boat_exit as boat
from qa.grapple_script import matches
from qa.temple_route import relay_samples


IDS = "11 12 13 14"
PIN, RELEASE, AGAIN, END = 480, 493, 524, 548
R17 = boat.ROOT/"buildlogs/evidence/diagnostic-boat-p3jx7i_p"
R19 = boat.ROOT/"buildlogs/evidence/diagnostic-boat-hbpda1la"
R20 = boat.ROOT/"buildlogs/evidence/diagnostic-boat-ej3xevc6"
UPHILL = boat.ROOT/"buildlogs/evidence/diagnostic-boat-y1g299ux"
HOVER = boat.ROOT/"buildlogs/evidence/diagnostic-boat-8b8ufyrx"
STAGGER = boat.ROOT/"buildlogs/evidence/diagnostic-boat-s2t9d4i3"
GLIDE = boat.ROOT/"buildlogs/evidence/diagnostic-boat-jid0pszs"
INSET = boat.ROOT/"buildlogs/evidence/diagnostic-boat-28k1jhjf"
PACE = boat.ROOT/"buildlogs/evidence/diagnostic-boat-qx1nhdx2"
SPRINT = boat.ROOT/"buildlogs/evidence/diagnostic-boat-2rmfnsh0"
SPLIT = boat.ROOT/"buildlogs/evidence/diagnostic-boat-4igtrab5"
LEAD = boat.ROOT/"buildlogs/evidence/diagnostic-boat-interrupt-d1f40ecd"
TRIM = boat.ROOT/"buildlogs/evidence/diagnostic-boat-interrupt-cef0ecea"
ARC = boat.ROOT/"buildlogs/evidence/diagnostic-boat-interrupt-1d163e3a"


def history(level="Boat01", retreat=True):
    """Interpreter order, including skipped If4/If8, immediate restarts and r1 HP."""
    uid, family, model = (23, 15, 17) if level == "Boat01" else (87, 21, 26)
    ops, edges = [], []

    def call(t, name, value=-1, rule=1):
        ops.append((t, rule, name, value))

    def edge(t, old, new, r=1):
        call(t, "eProc_ChangeMyComport", rule=r)
        edges.append((t, uid, family, model, 0, old, new))

    def pin(t):
        call(t, "eFunc_DistanceToPerso")
        call(t, "eCond_Lesser", 1)
        call(t, "eProc_SetBrainComputeFrequency")
        call(t, "eProc_TransparentDisplay")
        call(t, "eCond_IsCustomBitSet", 0)
        edge(t, 3, 2)
        call(t, boat.OWNER, 3)

    def fade(start, end):
        for t in range(start, end+1):
            call(t, "eFunc_DistanceToPerso")
            call(t, "eProc_SetTransparency")
            if t % 4 == 0:
                call(t, "eCond_Lesser", int(t == END))
            if t % 8 == 5:
                call(t, "eCond_Greater", int(t == RELEASE), 2)

    for t in range(8, 27):
        call(t, "eMetaAction_FrozenWait")
    call(26, "eProc_SetBrainComputeFrequency")
    edge(26, 1, 3)
    call(26, "eFunc_DistanceToPerso")
    call(26, "eCond_Lesser", 0)
    if retreat:
        pin(PIN)
        fade(PIN, RELEASE)
        for op in ("eProc_SetTransparency", "eProc_TransparentDisplay", "eProc_SetBrainComputeFrequency"):
            call(RELEASE, op, rule=2)
        edge(RELEASE, 2, 3, 2)
        call(RELEASE, boat.RETREAT, 3, 2)
        call(RELEASE, "eFunc_DistanceToPerso")
        call(RELEASE, "eCond_Lesser", 0)
    pin(AGAIN)
    fade(AGAIN, END)
    edge(END, 2, 4)
    call(END, "eProc_SetHitPointsInit")
    call(END, "eFunc_GetHitPoints")
    rule = 1 if level == "Boat01" else 2
    call(END, "eCond_Equal", int(rule == 1))
    if rule == 2:
        call(END, "eCond_Equal", 1, 2)
    call(END, "eProc_ChangeMap", rule=rule)
    call(END, boat.EXIT, 3, rule)
    return ops, edges


def xyz(values):
    return " ".join(map(str, values))


def point(t, seat):
    if t > END:
        return boat.SPAWN["Boat02"]
    start = boat.SPAWN["Boat01"]
    x, y, z = boat.GATE["Boat01"]
    if seat != 3:
        return start[0], start[1]+max(0, t-90)*.2, start[2]
    if t <= PIN:
        f = max(0, t-30)/(PIN-30)
        return tuple(a+f*(b-a) for a, b in zip(start, (x, y-47, z)))
    distance = 47-(t-PIN) if t <= 485 else min(58, 42+t-485, 47+AGAIN-t)
    return x, y-distance, z


def journal(folder):
    """Disposable raw parser fixture. Persistence is tested separately."""
    logs = defaultdict(list)
    plan = boat.manifest("Boat01", 3, True, 900, "c"*64)
    (folder/"route.json").write_text(json.dumps(plan))
    (folder/boat.MARKER).touch()
    (folder/"final").mkdir()
    for t in (1, END+1):
        (folder/f"drivers-{t}.txt").write_text(f"15 {IDS} {IDS}\n")
    (folder/"transition.txt").write_text(f"{END} boat02\n")
    ops, edges = history()
    logs["a.trace"] = ["VISIT 1 Boat01"] + [f"EDGE {t} Boat01 {xyz(rest)}" for t, *rest in edges]
    logs["a.trace"].append(f"BOUNDARY {END} EXIT boat02 0")
    logs["a.trace.ai"] = [f"Boat01 {t} 23 {r} {op} {v}" for t, r, op, v in ops]
    logs["b.trace"] = ["VISIT 1 Boat02"]
    (folder/"b.trace.ai").touch()
    pilots = {s: boat.Pilot(plan, s) for s in boat.SEATS}
    for seat in boat.SEATS:
        logs[f"p{seat}.log"] = [f"ID {seat}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1",
                                "ROSTER 15", "GENERATIONS "+IDS, "LEVEL 1 Boat01"]
        for kind in ("RECV", "COMMIT"):
            logs["relay.input.log"].append(f"{kind} 0 {seat} {10+seat} 1 0 0 0 STALE")
    keys = [0]*4
    for t in range(1, END+boat.ARRIVAL+1):
        source = t <= END
        prefix, level, n = ("a", "Boat01", t) if source else ("b", "Boat02", t-END)
        logs[prefix+".interaction.log"].append(f"LEVEL {t} {n} {level}")
        if n == 1:
            keys = [0]*4
            logs[prefix+".life.log"].append("PAUSE 1 1 0")
        p = [xyz(point(t, seat)) for seat in boat.SEATS]
        frame = dict(CREDIT="0 0 -1", FLAGS=xyz([0]*7), CELLS=xyz([0]*45), MAXHP="30 30",
                     SCENE="0", EGATE="0", EXTRA=f"12 {p[2]} 12 30 {p[3]} 12 30",
                     KEYS=xyz(keys+[0]*8), STATE=f"{p[0]} 1 {p[1]}", WORLD="12 12 0 0")
        f = {k: v.split() for k, v in frame.items()}
        f["LIFE"] = ["0"]*5
        samples = []
        for seat in boat.SEATS:
            log = logs[f"p{seat}.log"]
            if t == END+1:
                log.append(f"LEVEL {t} Boat02 0 0 7")
            key, gen, lease = keys[seat-1], 10+seat, 2**40+seat
            seq = (t-1)//3+1
            sample = seq if (seq-1)*3 > (0 if source else END) else 0
            samples.extend([gen, seq] if sample else [0, 0])
            if sample:
                logs["native.input.log"].append(f"POLL {t} {seat} {seq} {gen} {key} 0 OK 0")
            if source and seat != 1:
                logs["a.movement.log"].append(
                    f"MOVE1 {t} {seat} {lease} Boat01 {key} 29439 {key} 767 1 0 {xyz(point(t-1, seat))}")
            if key:
                logs["a.heading.log"].append(
                    f"HEADING1 {t} {seat} {lease} Boat01 {key} {gen} {seq} 16385 0 1")
            log.append(f"LIFE {t} 0 0")
            for k, v in frame.items():
                if k == "STATE":
                    log.extend([f"ACTIVE {t} 15", f"SAMPLE {t} {sample}"])
                log.append(f"{k} {t} {v}")
            if t % 3 == 0:
                mask = keys[seat-1] = pilots[seat].command(t, f) if source else 0
                log.append(f"INPUTT {seq+1} {mask} {t} 16385")
                logs["relay.input.log"].extend([f"RECV {t} {seat} {gen} {seq+1} {mask} {t} {t} OK",
                                               f"COMMIT {t} {seat} {gen} {seq+1} {mask} {t} {gen} OK"])
        logs["native.input.log"].append(f"FRAME {t} {t}")
        logs["host.world.log"].extend([f"OWNERS {t} {IDS}", f"SAMPLES {t} {xyz(samples)}",
                                       f"LIFE {t} 0 0 0 0 0"])
        logs["host.world.log"].extend(f"{k} {t} {v}" for k, v in frame.items())
    # The recorder can send a loading heartbeat while waiting for EOF.
    logs["p1.log"].append(f"INPUTT {seq+1} 0 0")
    for kind in ("RECV", "COMMIT"):
        logs["relay.input.log"].append(f"{kind} {t} 1 11 {seq+1} 0 {t} 0 STALE")
    for name, lines in logs.items():
        (folder/name).write_text("\n".join(lines)+"\n", encoding="ascii")


class Boat(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        journal(cls.folder)

    def reject(self, name, old, new, reason):
        path = self.folder/name
        before = path.read_bytes()
        text = path.read_text()
        self.assertIn(old, text)
        try:
            path.write_text(text.replace(old, new, 1))
            with patch.object(boat, "save", return_value={"entry": [0, 0, 7]}):
                with self.assertRaisesRegex(ValueError, reason):
                    boat.audit(self.folder)
        finally:
            path.write_bytes(before)

    def test_second_bank_steers_for_momentum_before_crossing_centre(self):
        # P3 r17 483 -> 486. Still east at x=7.99 but already sliding too
        # fast to the west. At the same position with no drift, turn west.
        point = (7.988, -188.331, 200.881)
        self.assertEqual(boat.second_bank(point, (8.634, -190.100, 201.901)), 6)
        self.assertEqual(boat.second_bank(point, (7.988, -190.100, 201.901)), 10)
        self.assertEqual(boat.second_bank((-1.3, -131.6), (-.87, -133.4)), 2)

    def test_hover_needs_lift_and_release_and_leaves_lip_jump_armed(self):
        plan = boat.manifest("Boat01", 3, False, 5400, "a"*64, "hover")
        for level, launch in (("Boat02", "hover"), ("Boat01", "unknown")):
            with self.assertRaisesRegex(ValueError, "launch"):
                boat.manifest(level, 3, False, 5400, "a"*64, launch)
        p = boat.Pilot(plan, 1)

        def command(t, z=328, held=0, y=-384):
            f = dict(SCENE=["0"], EGATE=["0"], LIFE=["0"], STATE=[-15.8, y, z, 1, 0, 0, 0],
                     EXTRA=[12, 0, 0, 0, 12, 30, 0, 0, 0, 12, 30],
                     WORLD=[12, 12], MAXHP=[30, 30], KEYS=[held, 0, 0, 0])
            return p.command(t, f)

        self.assertEqual(command(30, 324), boat.UP | boat.JUMP)
        self.assertEqual(command(45), boat.UP)
        self.assertEqual(command(66, held=boat.JUMP), 0)
        self.assertEqual(command(69, 324), 0)
        self.assertEqual(command(72), boat.JUMP)
        self.assertEqual(command(81, held=boat.JUMP), boat.JUMP)
        self.assertEqual(command(84), 0)
        self.assertEqual(command(108), 0)
        self.assertEqual(command(162, 322, y=-380), boat.DOWN)
        self.assertTrue(command(285, 307, y=-352) & boat.JUMP)
        self.assertEqual(p.jumps, {1: 285})
        p = boat.Pilot(plan, 1)
        self.assertEqual(command(78), 0)  # too late to initiate
        self.assertEqual(command(195), boat.DOWN)

    def test_stagger_requires_actual_host_descent_and_fresh_press(self):
        plan = boat.manifest("Boat01", 2, False, 5400, "a"*64, "stagger")
        host, lead, follower = [boat.Pilot(plan, s) for s in (1, 2, 4)]

        def commands(t, z, held=0):
            p = [-15.8, -384, z]
            f = dict(SCENE=["0"], EGATE=["0"], LIFE=["0"], STATE=[*p, 1, *p],
                     EXTRA=[12, *p, 12, 30, *p, 12, 30],
                     WORLD=[12, 12], MAXHP=[30, 30], KEYS=[held]*4)
            return [pilot.command(t, f) for pilot in (host, lead, follower)]

        self.assertEqual(commands(30, 324.22), [boat.UP | boat.JUMP]*3)
        self.assertEqual(commands(45, 326.56), [boat.UP]*3)
        # 8b8ufyrx elevations; model released keys for the delayed P1 tap.
        self.assertEqual(commands(66, 328.418), [boat.UP, boat.UP, boat.JUMP])
        self.assertEqual(commands(69, 328.375), [boat.UP, boat.UP, boat.JUMP])
        self.assertEqual(commands(72, 328.232), [boat.JUMP, boat.UP, boat.JUMP])
        self.assertEqual(commands(78, 327.645), [boat.JUMP, boat.UP, 0])
        self.assertEqual(commands(84, 326.659), [0, boat.UP, 0])
        host = boat.Pilot(plan, 1)
        commands(66, 328.418)
        self.assertEqual(commands(72, 328.232, boat.JUMP)[0], 0)
        self.assertEqual(commands(75, 324)[0], 0)
        self.assertIsNone(host.hover)
        with patch.object(boat, "record", return_value={"passed": False}) as record, \
                contextlib.redirect_stdout(io.StringIO()):
            for level, seat in (("Boat01", 2), ("Boat02", 3)):
                boat.main(["--record", "--level", level])
                record.assert_called_with(level, seat, False, 5400)

    def test_installed_slide_to_helicopter_gate(self):
        if not (boat.ROOT/"patched/local.json").exists() or not (boat.retail.levels()/"Fix.sna").exists():
            self.skipTest("Retail Fix not installed")
        fix = boat.read_level(boat.retail.levels(), "Fix.sna")
        word, ptr = boat.cage_readers(fix)
        # I39 jump, I39-specific speed guard (NormSpeed > DSG5),
        # falling I3 -> JustPressed(Jump) -> !DSG92 || DSG100 -> I5.
        matches(fix, 0x6bf481, (1, 45), (14, 0x199114))
        matches(fix, 0x6c0349, (39, 0x2291658))
        matches(fix, 0x6c72b1, (28, 0x2280da8), (0, 8), (0, 0), (1, 7), (9, 3),
                (11, 5), (0, 8), (2, 11), (11, 92), (1, 4), (11, 100), (12, 0))
        self.assertEqual(word(ptr(ptr(0x6b1a65+12)+4)+12), 0x41700000)  # 15.0
        matches(fix, 0x6b3ddd, (39, 0x2291618))
        # I27 has the same Jump read after the conditional change to I3.
        matches(fix, 0x6baff9, (4, 71), (28, 0x2280bf8), (28, 0x22901b8))
        matches(fix, 0x6bb021, (39, 0x2291618))
        matches(fix, 0x6c6469, (1, 45), (14, 0x199114))
        matches(fix, 0x6c64e9, (39, 0x2291610))
        matches(fix, 0x6c60dd, (1, 1), (1, 2), (11, 92), (11, 100))
        matches(fix, 0x6c642d, (4, 71), (28, 0x2280c10), (28, 0x22901b8))

    def test_slide_leads_landing_and_bend_without_archive(self):
        def commands(points, guest=3):
            pilot = boat.Pilot(dict(level="Boat01", guest=guest, retreat=False), 3)
            for t, (x, y, z) in enumerate(points, 30):
                frame = dict(SCENE=["0"], EGATE=["0"], LIFE=["0"], STATE=["0"]*7,
                             EXTRA=[12, x, y, z, 12, 30, 0, 0, 0, 12, 30],
                             WORLD=[12, 12], MAXHP=[30, 30])
                yield pilot.command(3*t, frame)

        # Same place over the third crossing; change only the incoming drift.
        for dx, mask in ((-.05, 26), (-.6, 18), (-1, 22)):
            before, press, crossing = commands([(0, 379, -113), (-3-dx, 388, -115),
                                                 (-3, 390, -116)])
            self.assertFalse(before & boat.JUMP)
            self.assertTrue(press & boat.JUMP)
            self.assertEqual(crossing, mask)
        # Don't carry eastward momentum into the long west bend. Near the
        # gate only the guest continues; the downhill followers must brake.
        self.assertEqual(list(commands([(-9.45, 543, -213), (-9, 545, -215)]))[-1], boat.RIGHT)
        approach = [(-137.2, 658, -327), (-139, 659, -328)]
        self.assertEqual(list(commands(approach))[-1], boat.DOWN)
        self.assertEqual(list(commands(approach, guest=2))[-1],
                         boat.steer(boat.GATE["Boat01"], approach[-1]))

    def test_boat01_indexed_slide_sections(self):
        name = "Boat01/Boat01.sna"
        if not (boat.ROOT/"patched/local.json").exists() or not (boat.retail.levels()/name).exists():
            self.skipTest("Retail Boat01 not installed")
        data = boat.read_level(boat.retail.levels(), name, {name: boat.retail.IMAGES["Boat01"][0]})
        word, ptr = boat.cage_readers(data)
        sections = []
        for mesh, element, pairs in (
                (0x163dc, 2, [(0, 1), (7, 5), (4, 6), (13, 14), (26, 27)]),
                (0x3ce58, 2, [(8, 9), (5, 4), (1, 0)]),
                (0x376c4, 4, [(29, 28), (5, 3), (4, 1), (0, 2), (15, 13), (12, 14),
                              (23, 21), (20, 22), (32, 33), (54, 55)]),
                (0x3bb08, 2, [(8, 6)])):
            face = ptr(ptr(mesh+20)+4*element)
            self.assertEqual(word(face), 0x7a7661c)  # same slide material
            count, = struct.unpack_from("<H", data, face+4)
            triangles = [struct.unpack_from("<3H", data, ptr(face+8)+6*i) for i in range(count)]
            for i, pair in enumerate(pairs):
                self.assertTrue(any(set(pair).issubset(tri) for tri in triangles))
                edge = tuple(struct.unpack_from("<3f", data, ptr(mesh)+12*j) for j in pair)
                if sections and not i:
                    # The Y=483 join differs by 0.001092 across the two meshes.
                    for a, b in zip(sections[-1], edge):
                        self.assertLess(math.dist(a, b), .002)
                else:
                    sections.append(edge)
        course = boat.LANES["Boat01"][17:]
        self.assertEqual(len(sections), len(course))
        for (a, b), target in zip(sections, course):
            middle = tuple((u+v)/2 for u, v in zip(a[:2], b[:2]))
            self.assertLess(math.dist(middle, target), .01)
        # The offset used across the kink still leaves room to the east.
        self.assertGreater(sections[4][1][0]-(course[4][0]+4), 3.9)

    def replay_inputs(self, folder, seat, frames, commits, polls, end):
        """Bind the old wire to the archived native controls, then compare the new pilot."""
        sent = {int(r[1]): (int(r[3]), int(r[2])) for r in boat.rows(folder/f"p{seat}.log")
                if r[0] == "INPUTT" and 0 < int(r[3]) <= end}
        i = seat-1
        for t in range(30, end+1):
            gen, seq = map(int, frames[t]["SAMPLES"][2*i:2*i+2])
            src, key, committed = commits[seat, seq]
            self.assertEqual(sent[seq], (src, key))
            self.assertTrue(src <= committed < t <= src+45)
            self.assertEqual(polls[t, seat], (seq, gen, int(frames[t]["KEYS"][i])))
            self.assertEqual(int(frames[t]["KEYS"][i]), key)
        pilot = boat.Pilot(json.loads((folder/"route.json").read_bytes()), seat)
        replay = {t: pilot.command(t, frames[t]) for t in range(3, end+1, 3)}
        return dict(sent.values()), replay, pilot.jumps

    @unittest.skipUnless((R17/"route.json").exists(), "Archived r17 Boat01 wipe unavailable")
    def test_r17_four_seat_bank_and_first_wipe(self):
        result = boat.inspect(R17)
        self.assertFalse(result["passed"])
        self.assertEqual(result["errors"], ["ValueError: Boat01 WIPE at 805"])
        self.assertEqual((result["stage"], result["visits"], result["route_end"]), ("no_owner", 12, 716))
        frames = boat.host_frames(R17)
        commits = relay_samples(R17, frames[1]["OWNERS"])
        polls = boat.mailboxes(R17, len(frames), complete=True)
        for seat, damage in enumerate((612, 609, 611, 612), 1):
            with self.subTest(seat=seat):
                player = result["players"][seat]
                self.assertEqual(player["damage"][0], damage)
                self.assertEqual([t for t, _ in player["applied_jumps"]], [182, 551])
                old, replay, jumps = self.replay_inputs(R17, seat, frames, commits, polls, 609)
                self.assertTrue(all(replay[t] == old[t] for t in range(3, 459, 3)))
                self.assertEqual(jumps, {1: 180, 7: 549})
                # Check responses to recorded positions, not simulated landings.
                self.assertEqual(old[489], 10)
                self.assertEqual(replay[489], 6)
                self.assertEqual(replay[519], 6)
                self.assertEqual(replay[549], 22)
                self.assertFalse(any(int(frames[t]["KEYS"][seat-1]) & boat.JUMP for t in range(806, 1263)))

    @unittest.skipUnless((R19/"route.json").exists(), "Archived r19 Boat01 wipe unavailable")
    def test_r19_ground_loss_precedes_third_press_and_late_damage(self):
        result = boat.inspect(R19)
        self.assertFalse(result["passed"])
        self.assertEqual(result["errors"], ["ValueError: Boat01 WIPE at 1927"])
        self.assertEqual((result["stage"], result["visits"], result["route_end"]), ("no_owner", 2, 1838))
        self.assertEqual(result["calls"], [])
        self.assertEqual(result["ai"]["eCond_Lesser"], 68)
        frames = boat.host_frames(R19)
        commits = relay_samples(R19, frames[1]["OWNERS"])
        polls = boat.mailboxes(R19, len(frames), complete=True)
        trace = sorted(R19.glob("*.trace"))[0]
        moves = {(int(r[1]), int(r[2])): r for r in boat.rows(trace.with_suffix(".movement.log"))
                 if r[0] == "MOVE1"}
        headings = {(int(r[1]), int(r[2])): r for r in boat.rows(trace.with_suffix(".heading.log"))
                    if r[0] == "HEADING1"}
        edges = [int(r[1]) for r in boat.rows(trace) if r[0] == "EDGE" and
                 r[3:] == "1 0 0 0 39 25".split()]
        self.assertEqual(edges, [182, 551, 1438, 1574])
        for seat, jump, damage, death in ((1, 1472, 1726, 1820), (2, 1490, 1535, 1639),
                                          (3, 1487, 1739, 1833), (4, 1493, 1744, 1838)):
            with self.subTest(seat=seat):
                player = result["players"][seat]
                self.assertEqual([t for t, _ in player["applied_jumps"]], [182, 551, jump])
                self.assertEqual((player["damage"][0], player["death"][0]), (damage, death))
                self.assertEqual(boat.hp(frames[damage])[seat-1], 7 if seat == 2 else 8)
                key = frames[jump]["KEYS"][seat-1]
                sample = frames[jump]["SAMPLES"][2*seat-2:2*seat]
                self.assertEqual(headings[jump, seat][5:9], [key, *sample, str(boat.AXIS)])
                if seat != 1:
                    changes = boat.changes((t, int(moves[t, seat][9])) for t in range(1320, damage+1))
                    self.assertEqual(changes, {2: [(1320, 1), (1440, 0)],
                                               3: [(1320, 1), (1454, 0), (1529, 1), (1588, 0)],
                                               4: [(1320, 1), (1454, 0), (1525, 1), (1603, 0)]}[seat])
                    move = moves[jump, seat]
                    self.assertEqual((move[5], move[7], move[9]), (key, key, "0"))
                    for t, _ in changes[1:]:
                        start = tuple(map(float, moves[t, seat][11:]))
                        self.assertLess(math.dist(start, boat.pose(frames[t-1])[seat-1]), .02)
                old, replay, jumps = self.replay_inputs(R19, seat, frames, commits, polls, damage)
                self.assertTrue(all(old[t] == replay[t] for t in range(3, 1365, 3)))
                self.assertEqual((old[1392], replay[1392]), (10, 6))
                third = next(t for t in replay if boat.pose(frames[t])[seat-1][1] >= 380)
                self.assertEqual(jumps, {1: 180, 7: 549, 20: third})
                self.assertEqual((old[third], replay[third]), (2, 22))
                if seat != 2:
                    for y, masks in ((440, (6, 4)), (535, (2, 10))):
                        t = next(t for t in replay if boat.pose(frames[t])[seat-1][1] >= y)
                        self.assertEqual((old[t], replay[t]), masks)

    @unittest.skipUnless(all((d/"route.json").exists() for d in (R20, UPHILL)), "r20 Boat archives unavailable")
    def test_r20_exact_pilots_p1_transfer_and_guest_rejection(self):
        for folder, pin, end, outer, inner in (
                (R20, 2059, 2101, [2055, 2094, 2093, 2080], [2097, None, None, None]),
                (UPHILL, 2084, 2126, [2081, 2081, 2085, 2081], [2123, 2123, 2120, 2123])):
            with self.subTest(folder=folder.name), patch.object(boat, "record", side_effect=AssertionError):
                with self.assertRaisesRegex(ValueError, f"ECO_OWNER_SEAT at {pin}"):
                    boat.audit(folder)
                out = io.StringIO()
                with contextlib.redirect_stdout(out):
                    self.assertEqual(boat.main(["--audit-p1", str(folder)]), 0, out.getvalue())
                result = json.loads(out.getvalue())
                self.assertFalse(result["passed"])
                self.assertTrue(result["p1_verified"])
                self.assertEqual(result["guest"], 3)
                self.assertEqual(result["eco"]["owner"], 1)
                self.assertEqual(result["eco"]["pins"], [pin])
                self.assertEqual(result["eco"]["exit"], end)
                self.assertEqual(result["selection"]["comparisons"], 141)
                self.assertEqual(result["save"]["revision"], 2)
                self.assertEqual(result["arrival"], end+1)
                self.assertEqual([p["shutdown"] for p in result["peers"].values()], [5]*4)
                frames = boat.host_frames(folder)
                distances = [[math.dist(q, boat.GATE["Boat01"]) for q in boat.pose(frames[t])]
                             for t in range(1, end+1)]
                for radius, expected in ((48, outer), (25, inner)):
                    self.assertEqual([next((t for t, ds in enumerate(distances, 1) if ds[i] < radius), None)
                                      for i in range(4)], expected)
                self.assertEqual(result["selection"]["before_pin"], distances[pin-2])
                self.assertEqual(result["motion"]["exit_distances"], distances[-1])

    @unittest.skipUnless((UPHILL/"route.json").exists(), "r20 uphill archive unavailable")
    def test_uphill_replay_changes_only_followers_at_the_measured_apex(self):
        frames = boat.host_frames(UPHILL)
        plan = json.loads((UPHILL/"route.json").read_bytes())
        for seat in boat.SEATS:
            old = boat.Pilot(plan, seat)
            new = boat.Pilot(dict(plan, launch="hover"), seat)
            keys = {t: (old.command(t, frames[t]), new.command(t, frames[t]))
                    for t in range(3, 2127, 3)}
            changed = [t for t, (a, b) in keys.items() if a != b]
            if seat == 3:
                self.assertFalse(changed)
                continue
            track = {t: boat.pose(frames[t])[seat-1] for t in range(1, 201)}
            self.assertEqual(max(track, key=lambda t: track[t][2]), 66)
            self.assertLess(60*math.dist(track[30], track[31]), 15)
            self.assertEqual(changed[0], 66)
            self.assertEqual(keys[66], (boat.UP, boat.JUMP))
            self.assertEqual(keys[78], (boat.UP, 0))
            self.assertEqual(new.jumps, old.jumps)

    def test_p1_selection_checks_ties_distances_and_pin_persistence(self):
        def frame(*distances):
            x, y, z = boat.GATE["Boat01"]
            a, b, c, d = [(x, y-delta, z) for delta in distances]
            return dict(STATE=[*a, 1, *b], EXTRA=[12, *c, 12, 30, *d, 12, 30])

        ops = [(40, 1, "eCond_Lesser", 1), (40, 1, boat.OWNER, 1),
               (44, 1, "eCond_Lesser", 0), (48, 1, "eCond_Lesser", 1)]
        frames = {39: frame(46, 46, 49, 46), 43: frame(26, 26, 23, 26), 47: frame(24, 24, 20, 24)}
        self.assertEqual(boat.p1_selection(frames, ops, 40, 3)["comparisons"], 3)
        for t, bad in ((39, frame(46, 45, 49, 46)), (39, frame(46, 46, 47, 46)),
                       (43, frame(24, 26, 23, 26)), (47, frame(25, 24, 20, 24))):
            with self.assertRaisesRegex(ValueError, "P1"):
                boat.p1_selection({**frames, t: bad}, ops, 40, 3)

    def test_both_dispatches_and_optional_retreat(self):
        for level, literal, rule in (("Boat01", "boat02", 1), ("Boat02", "astro_00", 2)):
            for retreat in (False, True):
                ops, edges = history(level, retreat)
                result = boat.controller(level, 3, retreat, END, ops, edges)
                self.assertEqual((result["selector"], result["literal"]), (rule, literal))
                self.assertEqual(result["pins"], [PIN, AGAIN] if retreat else [AGAIN])
                with self.assertRaisesRegex(ValueError, "retreat"):
                    boat.controller(level, 3, not retreat, END, ops, edges)
                with self.assertRaisesRegex(ValueError, "OWNER"):
                    boat.controller(level, 1, retreat, END, ops, edges)

    def test_second_selector_requires_first_rule_hp_and_miss_same_tick(self):
        ops, edges = history("Boat02")
        for index, row in ((-6, None), (-5, None), (-4, (END, 1, "eCond_Equal", 1)),
                           (-3, (END, 1, "eCond_Equal", 1)), (-3, (END+1, 2, "eCond_Equal", 1)),
                           (-2, (END, 2, "eProc_ChangeMapNoAutosave", -1)),
                           (-1, (END, 2, boat.EXIT, 0))):
            replaced = ops.copy()
            if row:
                replaced[index] = row
            else:
                replaced.pop(index)
            with self.subTest(index=index, row=row), self.assertRaises(ValueError):
                boat.controller("Boat02", 3, True, END, replaced, edges)

    def test_guest_must_release_then_reenter(self):
        for old, new, reason in (
                ("ECO_RETREAT_SEAT 3", "ECO_RETREAT_SEAT 4", "RETREAT"),
                ("eCond_Greater 1", "eCond_Greater 0", "DistanceToPerso"),
                ("eCond_IsCustomBitSet 0", "eCond_IsCustomBitSet 1", "IsCustom"),
                ("eProc_SetTransparency", "eProc_TransparentDisplay", "Transparency"),
                ("Boat01 481 23 1 eFunc_DistanceToPerso -1\nBoat01 481 23 1 eProc_SetTransparency -1\n",
                 "", "radial"),
                ("Boat01 524 23 1 ECO_OWNER_SEAT 3", "Boat01 524 23 1 ECO_OWNER_SEAT 1", "OWNER"),
                ("Boat01 548 23 1 ECO_EXIT_SEAT 3", "Boat01 548 87 1 ECO_EXIT_SEAT 3", "Foreign"),
                ("ECO_EXIT_SEAT 3", "ECO_EXIT_SEAT 3\nBoat01 548 23 1 eProc_ChangeMap -1", "Repeated"),
                ("eProc_SetHitPointsInit", "eProc_SetUsedExitIdentifier", "SetHitPointsInit")):
            with self.subTest(new=new):
                self.reject("a.trace.ai", old, new, reason)
        self.reject("a.trace", "23 15 17 0 2 3", "23 15 18 0 2 3", "edges")
        self.reject("a.trace", "EXIT boat02", "TEST_EXIT boat02", "natural EXIT")
        self.reject("a.trace", "EXIT boat02", "EXIT astro_00", "natural EXIT")
        self.reject("b.interaction.log", "LEVEL 549 1", "LEVEL 549 2", "clock")

    def test_four_wires_and_native_controls(self):
        with patch.object(boat, "save", return_value={"entry": [0, 0, 7]}):
            result = boat.audit(self.folder)
        self.assertEqual(result["eco"]["retreats"], [RELEASE])
        self.assertEqual(result["arrival"], END+1)
        self.assertEqual(result["motion"]["leases"][3], 2**40+3)
        self.assertEqual(result["peers"][3]["turn"], 483)
        self.assertEqual(result["peers"][1]["shutdown"], 1)
        self.reject("p4.log", "LEVEL 549 Boat02", "LEVEL 549 Astro_00", "LEVEL")
        self.reject("p2.log", "WORLD 550 12", "WORLD 550 10", "WORLD")
        self.reject("p3.log", " 483 16385\n", " 483 1\n", "timed command")
        self.reject("p1.log", "ACTIVE 100 15", "ACTIVE 100 14", "ACTIVE")
        self.reject("drivers-549.txt", "15 "+IDS, "15 11 12 23 14", "bindings")
        self.reject("native.input.log", "POLL 480 3 160 13", "POLL 480 3 160 12", "unbound")
        self.reject("relay.input.log", "COMMIT 480 3 13", "COMMIT 480 3 14", "owner")
        self.reject("p1.log", "INPUTT 214 0 0", "INPUTT 214 2 0", "shutdown")
        self.reject("p1.log", "INPUTT 214 0 0\n", "", "relay timeline")
        self.reject("relay.input.log", "COMMIT 638 1 11 214 0 638 0 STALE\n", "", "shutdown")
        self.reject("a.movement.log", f"MOVE1 480 3 {2**40+3}", "MOVE1 480 3 3", "lease")
        self.reject("a.heading.log", " 16385 0 1", " 16385 1 0", "heading")
        self.reject("host.world.log", "LIFE 523 0", "LIFE 523 1", "party")

    def test_motion_needs_applied_reverse_not_just_growing_distance(self):
        plan = json.loads((self.folder/"route.json").read_text())
        frames = boat.host_frames(self.folder)
        received, _ = boat.relay_inputs(self.folder, IDS.split())
        proof = boat.native(self.folder/"a.trace", plan, END, {})
        for seq, (src, key, tick) in received[3].items():
            if 483 <= src <= RELEASE:
                received[3][seq] = (src, 2, tick)
        with self.assertRaisesRegex(ValueError, "outward"):
            boat.motion(self.folder/"a.trace", frames, "Boat01", proof, {"turn": 483, "clear": 495}, received[3])

    def test_guest_requires_isolation_both_at_pin_and_at_exit(self):
        plan = json.loads((self.folder/"route.json").read_text())
        proof = boat.native(self.folder/"a.trace", plan, END, {})
        received, _ = boat.relay_inputs(self.folder, IDS.split())
        frames = boat.host_frames(self.folder)
        for gap, reason in ((0, "not isolated"), (20, "Competing seat")):
            for t in range(1, END+1):
                x, y, z = point(t, 3)
                frames[t]["STATE"][:3] = [x, y-gap*(t-1)/END, z]
            with self.assertRaisesRegex(ValueError, reason):
                boat.motion(self.folder/"a.trace", frames, "Boat01", proof,
                            {"turn": 483, "clear": 495}, received[3])

    def test_summary_cannot_replace_missing_primary_save(self):
        (self.folder/"diagnostic.json").write_text('{"passed":true}')
        result = boat.inspect(self.folder)
        self.assertFalse(result["passed"])
        self.assertEqual(result["stage"], "arrived")
        self.assertTrue(result["errors"])
        with patch.object(boat, "record", side_effect=AssertionError), contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(boat.main(["--audit", str(self.folder)]), 1)

    def test_transfer_requires_exit_bytes_player_receipt_and_wire_readback(self):
        # Inert placeholders: no campaign is created, advanced or offered to a host.
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            final = folder/"final"
            final.mkdir()
            (folder/"transition.txt").write_text("548 astro_00\n")
            (folder/"transition-entry.txt").write_text("548 0 0 7\n")
            (folder/"exit-proof.txt").write_text("548 Boat02 astro_00 0\n")
            (folder/"checkpoint-state.exit").write_bytes(b"test")
            (final/"checkpoint-state.entry").write_bytes(b"test")
            (final/"entry-update.log").write_text("a\nb\nc\nd\nFLAGS 2 0\nCELLS 2 1\n")
            (final/"checkpoint.log").write_text("ENTRY Astro_00 PLAYER\n")
            before = SimpleNamespace(level="Boat02", visited=("Boat02",), revision=1, entry=None,
                                     previous=None, campaign_id="unit")
            after = SimpleNamespace(level="Astro_00", visited=("Boat02", "Astro_00"), revision=2,
                                    entry=(0, 0, 7), previous="Boat02", campaign_id="unit")
            info = dict(campaign="campaign", entry="primary", pending_ledger=False, completed=False)
            frames = {t: dict(FLAGS=["0"], CELLS=["1"]) for t in (END, END+1)}

            def check():
                with patch.object(boat, "committed", side_effect=[before, after]), \
                        patch.object(boat.host, "recovery_report", return_value=info), \
                        patch.object(boat, "transfer", return_value=b"test"), patch.object(boat, "applied"):
                    return boat.save(folder, "Boat02", END, frames)

            self.assertEqual(check()["target"], "Astro_00")
            for name, text, reason in (("transition-entry.txt", "548 0 1 7", "Boat entry"),
                                       ("exit-proof.txt", "548 Boat02 astro_00 1", "natural"),
                                       ("checkpoint-state.exit", "wrong", "mismatch"),
                                       ("final/checkpoint.log", "REJECT Astro_00 PLAYER\n", "PLAYER")):
                path = folder/name
                original = path.read_bytes()
                path.write_text(text)
                with self.assertRaisesRegex(ValueError, reason):
                    check()
                path.write_bytes(original)
            frames[END+1]["CELLS"] = ["0"]
            with self.assertRaisesRegex(ValueError, "CELLS"):
                check()
            info["entry"] = "reserve"
            with self.assertRaisesRegex(ValueError, "primary"):
                check()

    def test_failure_retains_scratch_and_audit_is_read_only(self):
        async def fail(work, folder, plan):
            (work/"game.log").write_text("interrupted")
            raise RuntimeError("interrupted")

        with tempfile.TemporaryDirectory() as tmp, patch.object(boat, "ROOT", Path(tmp)), \
                patch.object(boat, "host_hash", return_value="a"*64), patch.object(boat, "layout"), \
                patch.object(boat, "session", fail), contextlib.redirect_stdout(io.StringIO()):
            with self.assertRaisesRegex(RuntimeError, "interrupted"):
                boat.record("Boat02", 2, False, 180)
            folder, = (Path(tmp)/"buildlogs/evidence").iterdir()
            self.assertEqual((folder/"final/game.log").read_text(), "interrupted")
            self.assertIn("interrupted", (folder/"failure.txt").read_text())
            summary = (folder/"diagnostic.json").read_bytes()
            self.assertFalse(json.loads(summary)["passed"])
            self.assertEqual(boat.main(["--audit", str(folder)]), 1)
            self.assertEqual((folder/"diagnostic.json").read_bytes(), summary)

    def test_only_shared_frames_drive_buttons_and_destination_goes_neutral(self):
        class Peer:
            slot, seq = 3, 0

            def __init__(self):
                self.writer, self.sent = self, []
                self.lines = iter([b"LEVEL 1 Boat01\n", b"LIFE 30 0 0\n", b"SCENE 30 0\n", b"EGATE 30 0\n",
                                   b"MAXHP 30 30 30\n", b"STATE 30 0 0 0 1 0 0 0\n",
                                   b"EXTRA 30 12 -16 -386 324 12 30 0 0 0 12 30\n",
                                   b"WORLD 30 12 12 0 0\n", b"LEVEL 31 Boat02 0 0 7\n",
                                   b"WORLD 33 12 12 0 0\n", b""])

            def write(self, data):
                self.sent.append(data)

            async def drain(self):
                pass

            async def _line(self):
                return next(self.lines)

        with tempfile.TemporaryDirectory() as tmp:
            peer = Peer()
            plan = boat.manifest("Boat01", 3, False, 180, "f"*64)
            asyncio.run(boat.stream(peer, Path(tmp), Path(tmp), plan))
            self.assertEqual(peer.sent, [boat.SUBSCRIBE, b"INPUTT 1 0 0\n",
                                         b"INPUTT 2 2 30 16385\n", b"INPUTT 3 0 33 16385\n"])

    def test_same_level_wipe_stops_without_driving_restart(self):
        # A same-map restart has no second LEVEL on the r17 sockets.
        lines = iter([b"LEVEL 1 Boat01\n", b"LIFE 716 15 0\n", b"WORLD 716 0 0 0 0\n",
                      b"LIFE 805 15 0\n", b"WORLD 805 0 0 0 0\n", b"LIFE 806 0 0\n",
                      b"WORLD 806 12 12 0 0\n", b"LIFE 807 0 0\n", b"WORLD 807 12 12 0 0\n", b""])
        with tempfile.TemporaryDirectory() as tmp:
            folder, sent = Path(tmp), []
            stop = folder/"stop"

            async def read():
                line = next(lines)
                if line.startswith(b"LIFE 806"):
                    self.assertFalse(stop.exists())
                return line

            async def drain():
                pass

            peer = SimpleNamespace(slot=1, seq=0, _line=read,
                                   writer=SimpleNamespace(write=sent.append, drain=drain))
            plan = boat.manifest("Boat01", 3, False, 5400, "f"*64)
            asyncio.run(boat.stream(peer, folder, folder, plan))
            self.assertTrue(stop.exists())
            self.assertEqual(sent[-1], b"INPUTT 2 0 807 16385\n")


@unittest.skipUnless((HOVER/"route.json").exists(), "Archived r21 hover unavailable")
class Survivor(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = boat.host_frames(HOVER)
        cls.trace, _ = sorted(HOVER.glob("*.trace"))
        cls.life = list(boat.rows(cls.trace.with_suffix(".life.log")))
        cls.plan = json.loads((HOVER/"route.json").read_bytes())
        cls.end, cls.deaths = 2263, {1: 462, 3: 691}
        cls.proof = boat.native(cls.trace, cls.plan, cls.end, {}, survivor_frames=cls.frames)

    def test_independent_native_guest_and_two_recoveries_never_pass_clean(self):
        with patch.object(boat, "record", side_effect=AssertionError):
            for mode in ("--audit", "--audit-p1", "--audit-survivor"):
                out = io.StringIO()
                with contextlib.redirect_stdout(out):
                    rc = boat.main([mode, str(HOVER)])
                result = json.loads(out.getvalue())
                self.assertFalse(result["passed"])
                if mode != "--audit-survivor":
                    self.assertEqual(rc, 1)
                    self.assertEqual(result["errors"], ["ValueError: Interrupted Boat01 life"])
                    continue
                self.assertEqual(rc, 0, result["errors"])
                self.assertTrue(result["survivor_verified"])
                self.assertEqual((result["guest"], result["eco"]["guest"]), (3, 2))
                self.assertEqual((result["eco"]["pins"], result["eco"]["exit"]), ([2222], 2263))
                self.assertEqual(result["selection"]["comparisons"], 142)
                self.assertEqual(result["selection"]["tied"], [2, 4])
                self.assertEqual(result["selection"]["competing_at_exit"], [4])
                self.assertEqual(result["hp"], [0, 12, 0, 12])
                self.assertEqual(result["recovery"]["arrival_hp"], [7, 12, 7, 12])
                self.assertEqual((result["arrival"], result["ticks"]), (2264, 2353))
                self.assertEqual(result["save"]["revision"], 2)
                self.assertEqual([p["samples"] for p in result["peers"].values()], [457, 2257, 686, 2257])
                self.assertEqual([p["arrival_samples"] for p in result["peers"].values()], [86]*4)

    def test_live_tie_is_ordered_and_inner_check_is_pinned_before_step(self):
        ops = [(int(t), int(r), node, int(v)) for _, t, _, r, node, v
               in boat.rows(self.trace.with_suffix(".trace.ai"))]
        for owner in (3, 4):  # dead planned lead; tied but higher surviving seat
            with self.assertRaisesRegex(ValueError, "surviving guest"):
                boat.survivor_selection(self.frames, ops, dict(self.proof, owner=owner), self.deaths)
        with self.assertRaisesRegex(ValueError, "schedule"):
            boat.survivor_selection(self.frames, [op for op in ops if op[0] != 2218], self.proof, self.deaths)
        # At 2218 pre-step P2 is outside and post-step P2 is inside.
        # At 2263 keep P4 inside but move pinned P2 back one frame.
        for t, other in ((2217, 2218), (2262, 2261)):
            frames = self.frames.copy()
            frames[t] = dict(frames[t], STATE=frames[other]["STATE"])
            with self.assertRaisesRegex(ValueError, "comparison mismatch"):
                boat.survivor_selection(frames, ops, self.proof, self.deaths)

    def test_death_marks_views_timers_and_positive_hp_are_required(self):
        for missing in (["DEATH", "461", "1"], ["DEATH_VIEW", "587", "3", "22", "5"],
                        ["LIFE", "691", "5", "7", "0", "0", "1"]):
            life = self.life.copy()
            life.remove(missing)
            with self.assertRaises(ValueError):
                boat.casualties(life, self.frames, self.end)
        for t, key, index, value in ((461, "WORLD", 0, "12"), (691, "EXTRA", 4, "7"),
                                     (751, "LIFE", 3, "10"), (2263, "STATE", 0, "0")):
            frames = self.frames.copy()
            frames[t] = dict(frames[t], **{key: list(frames[t][key])})
            frames[t][key][index] = value
            with self.assertRaises(ValueError):
                boat.casualties(self.life, frames, self.end)

    def test_validly_checksummed_wrong_recovery_and_late_arrival_damage(self):
        raw = (HOVER/"checkpoint-state.exit").read_bytes()
        # Mask, P3 owner, H, C and baseline. Keep the payload structurally valid.
        for offset, value in ((5, 11), (36, 9), (40, 12), (41, 31), (43, 7)):
            bad = bytearray(raw)
            bad[1520+offset] = value
            struct.pack_into("<I", bad, len(bad)-4, boat.health_handoff.checksum(bad[:-4]))
            with self.assertRaisesRegex(ValueError, "survivor OHP1"):
                boat.recovery(bytes(bad), self.frames, self.end, self.deaths)
        frames = self.frames.copy()
        frames[2353] = dict(frames[2353], EXTRA=list(frames[2353]["EXTRA"]))
        frames[2353]["EXTRA"][4] = "6"
        with self.assertRaisesRegex(ValueError, "arrival HP"):
            boat.recovery(raw, frames, self.end, self.deaths)

    def test_terminal_poll_is_bound_even_when_world_sample_is_zero(self):
        polls = boat.mailboxes(HOVER, len(self.frames), complete=True)
        recv, commits = boat.relay_inputs(HOVER, self.frames[1]["OWNERS"])
        self.assertEqual(self.frames[691]["SAMPLES"][4:6], ["0", "0"])
        self.assertEqual(polls[691, 3], (252, 3, 10))
        polls[691, 3] = (252, 3, 0)
        with self.assertRaisesRegex(ValueError, "terminal poll"):
            boat.socket_proof(HOVER, 3, self.frames, self.plan, self.end, [0, 0, 0],
                              polls, recv[3], commits, death=691)
        with self.assertRaisesRegex(ValueError, "movement at 691"):
            boat.motion(self.trace, self.frames, "Boat01", self.proof, {}, recv[2],
                        deaths=self.deaths, polls=polls)

    @unittest.skipUnless((UPHILL/"route.json").exists(), "Archived uphill unavailable")
    def test_stagger_reuses_measured_uphill_lead_and_slow_follower_lines(self):
        plan = dict(self.plan, launch="stagger", guest=2)
        for folder, seat, frames, end in ((HOVER, 4, self.frames, self.end),
                                          (UPHILL, 2, boat.host_frames(UPHILL), 2126)):
            pilot = boat.Pilot(plan, seat)
            sent = {int(r[3]): int(r[2]) for r in boat.rows(folder/f"p{seat}.log") if r[0] == "INPUTT"}
            changed = [t for t in range(3, end+1, 3) if pilot.command(t, frames[t]) != sent[t]]
            first = next(t for t in range(1, end+1)
                         if math.dist(boat.pose(frames[t])[seat-1], boat.GATE["Boat01"]) < 48)
            if seat == 4:
                self.assertEqual((changed, first), ([], 2218))
            else:
                self.assertEqual((changed[0], first), (2046, 2081))
                self.assertEqual(sent[2046], boat.UP | boat.LEFT)
        p1 = boat.Pilot(plan, 1)
        for t in range(3, 216, 3):
            p1.command(t, self.frames[t])
        self.assertEqual(p1.command(216, self.frames[216]), boat.DOWN | boat.LEFT)
        self.assertEqual(self.frames[216]["KEYS"][0], str(boat.DOWN))
        p3 = boat.Pilot(plan, 3)
        self.assertEqual(p3.command(414, self.frames[414]), boat.DOWN)
        self.assertEqual(p3.command(417, self.frames[417]), boat.DOWN | boat.RIGHT)
        self.assertEqual(self.frames[417]["KEYS"][2], str(boat.DOWN))


@unittest.skipUnless((STAGGER/"route.json").exists(), "Archived stagger unavailable")
class Stagger(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = boat.host_frames(STAGGER)
        route = json.loads((STAGGER/"route.json").read_bytes())
        cls.plan = boat.manifest("Boat01", 2, False, 5400, route["host"], "glide")

    def test_p3_transfer_is_neither_isolated_nor_clean(self):
        for options in ({}, {"p1": True}):
            rejected = boat.inspect(STAGGER, **options)
            self.assertFalse(rejected["passed"])
            self.assertEqual(rejected["errors"], ["ValueError: Interrupted Boat01 life"])
        r = boat.inspect(STAGGER, survivor=True)
        self.assertTrue(r["survivor_verified"], r["errors"])
        self.assertFalse(r["passed"])
        self.assertEqual((r["guest"], r["eco"]["owner"], r["eco"]["pins"], r["eco"]["exit"]),
                         (2, 3, [2233], 2275))
        self.assertEqual(r["selection"]["tied"], [3, 4])
        self.assertEqual(r["selection"]["competing_at_exit"], [4])
        self.assertEqual(r["selection"]["comparisons"], 141)
        self.assertEqual(r["deaths"], {1: 458, 2: 463})
        self.assertEqual(r["hp"], (0, 0, 12, 12))
        self.assertEqual(r["recovery"]["arrival_hp"], (7, 7, 12, 12))
        self.assertEqual((r["arrival"], r["ticks"], r["save"]["revision"]), (2276, 2365, 2))
        for t in range(1, 2276):
            f = self.frames[t]
            self.assertEqual(boat.pose(f)[2], boat.pose(f)[3])
            self.assertEqual(f["KEYS"][2], f["KEYS"][3])

    def test_glide_requires_released_rising_host_before_the_edge(self):
        old = boat.Pilot(dict(self.plan, launch="stagger"), 1)
        new = boat.Pilot(self.plan, 1)
        for t in range(3, 87, 3):
            old.command(t, self.frames[t])
            new.command(t, self.frames[t])
        self.assertEqual((old.hover, new.hover), (72, 60))
        self.assertEqual(int(self.frames[74]["KEYS"][0]), boat.JUMP)
        self.assertEqual([int(self.frames[74]["KEYS"][8+i]) >> 16 for i in range(4)],
                         [81, 81, 21, 21])
        for key, clip, z in ((boat.UP | boat.JUMP, 81, 328), (0, 81, 328),
                             (boat.UP, 80, 328), (boat.UP, 81, 324)):
            pilot = boat.Pilot(self.plan, 1)
            for t in (60, 63):
                f = self.frames[t]
                frame = dict(f, KEYS=list(f["KEYS"]), STATE=list(f["STATE"]))
                frame["KEYS"][0], frame["KEYS"][8], frame["STATE"][2] = key, clip << 16, z
                self.assertFalse(pilot.command(t, frame) & boat.JUMP)
            self.assertEqual(pilot.command(66, self.frames[66]), 0)
            self.assertIsNone(pilot.hover)
        with self.assertRaisesRegex(ValueError, "launch"):
            boat.manifest("Boat02", 2, False, 5400, self.plan["host"], "glide")

    def test_glide_fast_drift_then_straight_touchdown(self):
        for seat, first, turn in ((1, 225, 267), (2, 219, 273)):
            pilot = boat.Pilot(self.plan, seat)
            cmds = {t: pilot.command(t, self.frames[t]) for t in range(3, 286, 3)}
            sent = {int(r[3]): int(r[2]) for r in boat.rows(STAGGER/f"p{seat}.log") if r[0] == "INPUTT"}
            self.assertEqual(cmds[first], boat.DOWN | boat.LEFT)
            self.assertEqual(sent[first], boat.DOWN)  # P1's preceding 6 still applied at 225
            self.assertTrue(all(cmds[t] == boat.DOWN for t in range(turn, 285, 3)))
            self.assertEqual(int(self.frames[282]["KEYS"][seat-1]), boat.DOWN | boat.LEFT)
            self.assertEqual(cmds[285], boat.DOWN | boat.LEFT)
        # Changing the recorded launch cannot silently replay the old stream.
        polls = boat.mailboxes(STAGGER, len(self.frames), complete=True)
        recv, commits = boat.relay_inputs(STAGGER, self.frames[1]["OWNERS"])
        self.assertEqual(polls[109, 2], (59, 0, 0))
        self.assertEqual(polls[463, 2], (178, 2, 6))
        with self.assertRaisesRegex(ValueError, "wrong timed command at 219"):
            boat.socket_proof(STAGGER, 2, self.frames, self.plan, 2275, [0, 0, 0],
                              polls, recv[2], commits, death=463)

    @unittest.skipUnless((UPHILL/"route.json").exists(), "Archived uphill unavailable")
    def test_glide_preserves_both_followers_and_clean_uphill_approach(self):
        for folder, frames, seat, end in ((STAGGER, self.frames, 3, 2275), (STAGGER, self.frames, 4, 2275),
                                          (UPHILL, boat.host_frames(UPHILL), 2, 2043)):
            pilot = boat.Pilot(self.plan, seat)
            sent = {int(r[3]): int(r[2]) for r in boat.rows(folder/f"p{seat}.log") if r[0] == "INPUTT"}
            for t in range(3, end+1, 3):
                self.assertEqual(pilot.command(t, frames[t]), sent[t], (seat, t))
            if seat == 2:
                self.assertNotEqual(pilot.command(2046, frames[2046]), sent[2046])


@unittest.skipUnless((GLIDE/"route.json").exists(), "Archived glide unavailable")
class Glide(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = boat.host_frames(GLIDE)
        cls.trace, _ = sorted(GLIDE.glob("*.trace"))
        cls.plan = json.loads((GLIDE/"route.json").read_bytes())
        cls.polls = boat.mailboxes(GLIDE, len(cls.frames), complete=True)
        cls.recv, cls.commits = boat.relay_inputs(GLIDE, cls.frames[1]["OWNERS"])
        cls.end, cls.deaths = 2100, {3: 1135, 4: 1136}

    def test_isolated_guest_with_losses_never_passes_clean(self):
        r = boat.inspect(GLIDE, survivor=True)
        self.assertTrue(r["survivor_verified"], r["errors"])
        self.assertFalse(r["passed"])
        self.assertEqual((r["guest"], r["eco"]["owner"], r["eco"]["pins"], r["eco"]["exit"]),
                         (2, 2, [2066], 2100))
        self.assertEqual((r["selection"]["tied"], r["selection"]["competing_at_exit"]), ([2], []))
        self.assertEqual(r["motion"]["inert_exit_rows"], [3, 4])
        self.assertAlmostEqual(r["motion"]["exit_distances"][0], 48.07914, places=4)
        self.assertEqual(r["deaths"], self.deaths)
        self.assertEqual((r["hp"], r["recovery"]["arrival_hp"]), ((12, 12, 0, 0), (12, 12, 7, 7)))
        self.assertEqual((r["arrival"], r["ticks"]), (2101, 2192))
        for peer in r["peers"].values():
            self.assertEqual((peer["shutdown"], peer["local_only"]), (5, 784))
        for p1 in (False, True):
            self.assertEqual(boat.inspect(GLIDE, p1=p1)["errors"], ["ValueError: Interrupted Boat01 life"])

    def test_life_clock_requires_actual_change_and_all_prior_rows(self):
        life = list(boat.rows(self.trace.with_suffix(".life.log")))
        with self.assertRaisesRegex(ValueError, "Native LIFE"):
            boat.casualties(life, self.frames, self.end)
        self.assertEqual(life[-1][:2], ["LIFE", "2040"])
        for bad in (life[:-1], life+[["LIFE", "2100", "12", "0", "0", "0", "1"]]):
            with self.assertRaisesRegex(ValueError, "Native LIFE"):
                boat.casualties(bad, self.frames, self.end, changing=True)
        frames = dict(self.frames)
        frames[2100] = dict(frames[2100], LIFE=["0"]*5)
        with self.assertRaisesRegex(ValueError, "cooldown at 2100"):
            boat.casualties(life, frames, self.end, changing=True)
        game = list(boat.rows(GLIDE/"game.log"))
        for index, field, value in ((-1, 2, "mode=9"), (-2, 2, "mode=6"), (-5, 0, "0")):
            broken = [r[:] for r in game]
            broken[index][field] = value
            with patch.object(boat, "rows", return_value=broken), self.assertRaisesRegex(ValueError, "engine"):
                boat.boat_change(GLIDE/"game.log", self.end)

    def test_only_inert_exit_step_is_allowed(self):
        path = self.trace.with_suffix(".movement.log")
        moves = list(boat.rows(path))
        self.assertEqual(moves[-2][:3], ["MOVE1", "2100", "3"])
        for index, value in ((1, "2099"), (5, "2"), (7, "2"), (9, "1"), (10, "1"), (11, "-55.62")):
            bad = [row[:] for row in moves]
            bad[-2][index] = value
            with patch.object(boat, "rows", return_value=bad), self.assertRaisesRegex(ValueError, "P3"):
                boat.motion(self.trace, self.frames, "Boat01", dict(owner=2, exit=2100), {}, self.recv[2],
                            deaths=self.deaths, polls=self.polls, changing=True)

    def test_local_close_does_not_cover_timed_relay_gaps(self):
        def verify(received, commits, survivor=True):
            return boat.socket_proof(GLIDE, 3, self.frames, self.plan, 2100, [0, 0, 0], self.polls,
                                     received, commits, death=1135, survivor=survivor)

        with self.assertRaisesRegex(ValueError, "shutdown"):
            verify(self.recv[3], self.commits, False)
        for n in (778, 783):  # last timed command, then last proven STALE
            with self.assertRaises(ValueError):
                verify({k: v for k, v in self.recv[3].items() if k != n},
                       {k: v for k, v in self.commits.items() if k != (3, n)})
        read = boat.rows

        def missing_tail(path, **kw):
            for row in read(path, **kw):
                if path.name != "p3.log" or row != ["INPUTT", "784", "0", "0"]:
                    yield row

        with patch.object(boat, "rows", missing_tail):
            self.assertEqual(boat.inspect(GLIDE, survivor=True)["errors"],
                             ["ValueError: Asymmetric local shutdown input"])

    def test_inset_changes_only_endangered_lines_before_ground_loss(self):
        plan = boat.manifest("Boat01", 2, False, 5400, self.plan["host"], "inset")
        for seat in boat.SEATS:
            pilot = boat.Pilot(plan, seat)
            sent = {int(r[3]): int(r[2]) for r in boat.rows(GLIDE/f"p{seat}.log") if r[0] == "INPUTT"}
            cmds = {t: pilot.command(t, self.frames[t]) for t in range(3, self.end+1, 3)}
            changed = [t for t in cmds if cmds[t] != sent[t]]
            if seat <= 2:
                self.assertEqual(changed, [])
                continue
            self.assertEqual((changed[0], changed[-1], len(changed)), (813, 849, 12))
            self.assertTrue(all(sent[t] == boat.DOWN and cmds[t] == boat.DOWN | boat.LEFT for t in changed))
            self.assertEqual(pilot.jumps, {1: 309, 7: 666})
            moves = {int(r[1]): r for r in boat.rows(self.trace.with_suffix(".movement.log")) if int(r[2]) == seat}
            self.assertEqual([moves[t][9] for t in (864, 865)], ["1", "0"])
            self.assertFalse(any(int(moves[t][5]) & boat.JUMP for t in range(685, 1031)))
        with self.assertRaisesRegex(ValueError, "launch"):
            boat.manifest("Boat02", 2, False, 5400, self.plan["host"], "inset")

    def test_indexed_west_edge_and_previous_safe_crossings(self):
        name = "Boat01/Boat01.sna"
        if not (boat.ROOT/"patched/local.json").exists() or not (boat.retail.levels()/name).exists():
            self.skipTest("Retail Boat01 not installed")
        data = boat.read_level(boat.retail.levels(), name, {name: boat.retail.IMAGES["Boat01"][0]})
        _, ptr = boat.cage_readers(data)
        mesh = 0x299f8
        face = ptr(ptr(mesh+20))
        self.assertEqual(struct.unpack_from("<3H", data, ptr(face+8)+18), (6, 7, 8))
        a, b = [struct.unpack_from("<3f", data, ptr(mesh)+12*j) for j in (6, 8)]
        for t, expected in ((854, .0844), (855, -.0564)):
            x, y, _ = boat.pose(self.frames[t])[2]
            self.assertAlmostEqual(x-a[0]-(y-a[1])*(b[0]-a[0])/(b[1]-a[1]), expected, places=4)
        for folder in (STAGGER, HOVER, R20, UPHILL, R19):
            if not (folder/"route.json").exists():
                continue
            f = boat.host_frames(folder)
            for t in range(600, 930, 3):
                for now, prev in zip(boat.pose(f[t]), boat.pose(f[t-3])):
                    if -60 <= now[1] < -7:
                        self.assertFalse(boat.west_edge(now, prev), (folder.name, t))


class Clearance(unittest.TestCase):
    def test_exact_radius_or_brief_mid_fade_overlap_is_not_isolation(self):
        x, y, z = boat.GATE["Boat01"]
        other = (x, y-49, z)
        positions = {t: [other, (x, y-47+t, z), other, other] for t in range(1, 26)}
        proof = dict(owner=2, pins=[2], exit=25)
        self.assertTrue(boat.separation(positions, proof)["isolated"])
        for t in (1, 2, 12, 24, 25):
            positions[t][0] = (x, y-48, z)
            result = boat.separation(positions, proof)
            self.assertFalse(result["isolated"])
            self.assertEqual(result["first_competing"][1], t)
            positions[t][0] = other

    def test_reverse_tracks_lane_and_yields_to_recovery(self):
        def direction(x, dy, brake):
            return boat.late_bank([(0, 500), (0, 600)], 1, 60, (x, 540), (x, 540-dy), brake=brake)

        self.assertEqual(direction(0, 1.6, True), boat.UP)
        self.assertEqual(direction(2, 1.6, True), boat.UP | boat.RIGHT)
        self.assertEqual(direction(-2, 1.6, True), boat.UP | boat.LEFT)
        for x, dy in ((3, 1.6), (-3, 1.6), (0, .8)):
            self.assertEqual(direction(x, dy, True), direction(x, dy, False))


@unittest.skipUnless((INSET/"route.json").exists(), "Archived inset unavailable")
class Inset(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = boat.host_frames(INSET)
        cls.trace, _ = sorted(INSET.glob("*.trace"))
        cls.plan = json.loads((INSET/"route.json").read_bytes())

    def test_all_alive_guest_transfer_still_fails_strict_audit(self):
        output = io.StringIO()
        with patch.object(boat, "record", side_effect=AssertionError), contextlib.redirect_stdout(output):
            self.assertEqual(boat.main(["--audit", str(INSET)]), 1)
        r = json.loads(output.getvalue())
        self.assertEqual(r["errors"], ["ValueError: Competing seat at guest exit"])
        self.assertFalse(r["passed"])
        self.assertTrue(r["guest_transfer_verified"])
        self.assertEqual((r["eco"]["owner"], r["eco"]["pins"], r["eco"]["exit"]), (2, [2076], 2110))
        self.assertEqual((r["arrival"], r["ticks"], r["save"]["revision"]), (2111, 2202, 2))
        self.assertEqual((r["life"], r["health"], r["handoff"]["arrival_hp"]),
                         ([[1, "0"]], [[1, [12]*4]], [12]*4))
        s = r["selection"]
        self.assertEqual((s["comparisons"], s["tied"], s["competing_at_exit"]), (138, [2], [1]))
        self.assertGreater(s["before_pin"][0], 48)
        self.assertLess(s["before_exit"][1], 25)
        self.assertFalse(r["isolation"]["isolated"])
        self.assertEqual(r["isolation"]["first_competing"], {"1": 2077, "3": None, "4": None})
        self.assertAlmostEqual(r["isolation"]["min_clearance"]["1"], -17.73056, places=4)
        for mode in ("p1", "survivor"):
            self.assertFalse(boat.inspect(INSET, **{mode: True})[mode+"_verified"])

    def test_native_receipts_pre_step_winner_and_life_required(self):
        read = boat.rows

        def corrupt(path, **kw):
            for r in read(path, **kw):
                if path == self.trace.with_suffix(".trace.ai") and r[4] == node:
                    yield [*r[:-1], "1"]
                elif not (node == "LIFE" and path == self.trace.with_suffix(".life.log") and r[1] == "2100"):
                    yield r

        for node in (boat.OWNER, boat.EXIT, "LIFE"):
            with patch.object(boat, "rows", corrupt):
                result = boat.inspect(INSET)
            self.assertIn(node, result["errors"][0])
            self.assertNotIn("guest_transfer_verified", result)
        frames = dict(self.frames)
        # A tie on the preceding WORLD would make P1 win despite plan and receipts.
        state = frames[2075]["STATE"][:]
        state[:3] = state[4:7]
        frames[2075] = dict(frames[2075], STATE=state)
        with self.assertRaisesRegex(ValueError, "guest selection"):
            boat.native(self.trace, self.plan, 2110, {}, guest_frames=frames)
        frames[2075] = self.frames[2075]
        frames[2105] = self.frames[2106]
        with self.assertRaisesRegex(ValueError, "comparison mismatch at 2106"):
            boat.native(self.trace, self.plan, 2110, {}, guest_frames=frames)

    def test_pace_preserves_guests_and_every_jump(self):
        plan = boat.manifest("Boat01", 2, False, 5400, self.plan["host"], "pace")
        for seat in boat.SEATS:
            pilot = boat.Pilot(plan, seat)
            glide = boat.Pilot(dict(plan, launch="glide"), seat)
            sent = {int(r[3]): int(r[2]) for r in boat.rows(INSET/f"p{seat}.log")
                    if r[0] == "INPUTT" and 0 < int(r[3]) <= 2110}
            self.assertEqual(len(sent), 703)
            self.assertEqual(sent, {t: glide.command(t, self.frames[t]) for t in sent})
            candidate = {t: pilot.command(t, self.frames[t]) for t in sent}
            delta = [t for t in sent if sent[t] != candidate[t]]
            self.assertEqual(pilot.jumps, glide.jumps)
            if seat == 1:
                self.assertEqual(delta, list(range(1638, 2040, 3)))
                self.assertEqual((sent[1638], candidate[1638]), (6, 5))
                self.assertFalse(any((sent[t] | candidate[t]) & boat.JUMP for t in delta))
            else:
                self.assertEqual(delta, [])
        with self.assertRaisesRegex(ValueError, "launch"):
            boat.manifest("Boat02", 2, False, 5400, self.plan["host"], "pace")

    def test_pace_releases_for_clear_lead_and_follows_selected_guest(self):
        def steer(guest, advance):
            pilot = boat.Pilot(dict(self.plan, launch="pace", guest=guest), 1)
            for t in range(3, 1638, 3):
                pilot.command(t, self.frames[t])
            f = self.frames[1638]
            state = f["STATE"][:]
            state[4:7] = self.frames[1638+advance]["STATE"][4:7]
            return pilot.command(1638, dict(f, STATE=state))

        self.assertEqual(steer(2, 0), boat.UP | boat.LEFT)
        self.assertEqual(steer(2, 90), boat.DOWN | boat.LEFT)
        self.assertEqual(steer(3, 90), boat.UP | boat.LEFT)

    def test_relabeling_archived_inputs_cannot_verify_pace(self):
        read = Path.read_bytes

        def relabeled(path):
            if path == INSET/"route.json":
                return json.dumps(dict(self.plan, launch="pace")).encode()
            return read(path)

        with patch.object(Path, "read_bytes", relabeled):
            r = boat.inspect(INSET)
        self.assertEqual(r["errors"], ["ValueError: P1 wrong timed command at 1638"])
        self.assertNotIn("guest_transfer_verified", r)


class Sprint(unittest.TestCase):
    def test_world_sets_linked_slide_threshold_to_zero(self):
        name = "Boat01/Boat01.sna"
        if not (boat.ROOT/"patched/local.json").exists() or not (boat.retail.levels()/name).exists():
            self.skipTest("Retail Boat01 not installed")
        data = boat.read_level(boat.retail.levels(), name, {name: boat.retail.IMAGES["Boat01"][0]})
        fixed = boat.read_level(boat.retail.levels(), "Fix.sna")
        hero = boat.retail.hero_ref(fixed)+boat.retail.IMAGES["Boat01"][2]
        # World #13 -> wrapper -> object -> brain -> mind -> model -> I1 r1.
        word, ptr = boat.cage_readers(data)
        at = 0x18b9
        self.assertEqual(word(at+8)+1, 13)
        self.assertTrue(data.startswith(b"World\0", at+80))
        for offset in (12, 4, 12, 0, 0, 0, 0, 0, 0):
            at = ptr(at+offset)
        self.assertEqual(at, 0x6289f)
        matches(data, at+30*8, (2, 11), (2, 12), (23, hero), (11, 5), (13, 0),
                (2, 11), (2, 12), (23, hero), (11, 100), (12, 0))
        self.assertEqual([data[off+6] for off in (0x6298f, 0x629b7)], [1, 1])
        matches(fixed, 0x6c72e9, (2, 11), (11, 92), (1, 4), (11, 100), (12, 0))

    def test_only_direct_boat01_p2_can_select_sprint(self):
        for level, guest, retreat in (("Boat02", 2, False), ("Boat01", 3, False), ("Boat01", 2, True)):
            with self.assertRaisesRegex(ValueError, "launch"):
                boat.manifest(level, guest, retreat, 5400, "a"*64, "sprint")

    def test_sprint_skips_bad_lines_and_airborne_represses(self):
        for x, y, vx, vy, lip in ((-19.7, 465, .09, .67, 23), (-19.4, 568, -.27, .49, 27),
                                  (-71, 625.5, -.52, .254, 30)):
            p = (x, y)
            prev = (x-3*vx, y-3*vy)
            self.assertEqual(boat.sprint_lip(p, prev, 216), lip)
            self.assertIsNone(boat.sprint_lip(p, p, 216))
            for clip in (0, 8, 21, 80, 81, 82):
                self.assertIsNone(boat.sprint_lip(p, prev, clip))
        # Inside the velocity windows, but coasting off the intended chord.
        self.assertIsNone(boat.sprint_lip((-14, 568), (-13.31, 566.44), 85))
        self.assertIsNone(boat.sprint_lip((-71, 631), (-69.5, 630.1), 154))

    def test_sprint_needs_fresh_motion_close_chaser_and_released_jump(self):
        def commands(start=1602, held=0, close=True):
            pilot = boat.Pilot(boat.manifest("Boat01", 2, False, 5400, "a"*64, "sprint"), 2)

            def sample(t, x, y, clip, key=0):
                q = [x, y, -160]
                other = q if close else boat.SPAWN["Boat01"]
                f = dict(SCENE=["0"], EGATE=["0"], LIFE=["0"], STATE=[*other, 1, *q],
                         EXTRA=[12, *other, 12, 30, *other, 12, 30], WORLD=[12, 12],
                         MAXHP=[30, 30], KEYS=[0, key]+[0]*7+[clip << 16, 0, 0])
                return pilot.command(t, f)

            sample(1488, 0, 381, 85)
            sample(start, -19.96, 463, 216)
            launch = sample(1605, -19.69, 465, 216, held)
            sample(1641, -13.6, 489, 81)
            return launch, sample(1644, -13.1, 491, 81), sample(1647, -13, 493, 81)

        self.assertEqual(commands(), (boat.DOWN | boat.LEFT | boat.JUMP, boat.DOWN | boat.RIGHT, boat.DOWN))
        for skipped in (commands(start=1599), commands(held=boat.JUMP), commands(close=False)):
            self.assertFalse(skipped[0] & boat.JUMP)


@unittest.skipUnless((PACE/"route.json").exists(), "Archived pace unavailable")
class Pace(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = boat.host_frames(PACE)
        cls.plan = json.loads((PACE/"route.json").read_bytes())
        cls.sprint = boat.manifest("Boat01", 2, False, 5400, cls.plan["host"], "sprint")

    def test_pace_p2_transfer_is_not_a_pass(self):
        out = io.StringIO()
        with patch.object(boat, "record", side_effect=AssertionError), contextlib.redirect_stdout(out):
            self.assertEqual(boat.main(["--audit", str(PACE)]), 1)
        result = json.loads(out.getvalue())
        self.assertEqual(result["errors"], ["ValueError: Competing seat at guest exit"])
        self.assertFalse(result["passed"])
        self.assertTrue(result["guest_transfer_verified"])
        self.assertEqual((result["eco"]["owner"], result["eco"]["pins"], result["eco"]["exit"]),
                         (2, [2094], 2128))
        self.assertEqual(result["selection"]["comparisons"], 138)
        self.assertEqual(result["isolation"]["first_competing"], {"1": 2095, "3": None, "4": None})
        self.assertAlmostEqual(result["isolation"]["min_clearance"]["1"], -16.55152, places=4)
        self.assertEqual((result["life"], result["health"], result["handoff"]["arrival_hp"]),
                         ([[1, "0"]], [[1, [12]*4]], [12]*4))
        self.assertEqual((result["arrival"], result["ticks"], result["save"]["revision"]), (2129, 2219, 2))

    def test_all_pace_wires_and_lead_only_post_lava_delta(self):
        for seat in boat.SEATS:
            old = boat.Pilot(self.plan, seat)
            new = boat.Pilot(self.sprint, seat)
            sent = {int(r[3]): int(r[2]) for r in boat.rows(PACE/f"p{seat}.log")
                    if r[0] == "INPUTT" and 0 < int(r[3]) <= 2128}
            self.assertEqual(len(sent), 709)
            self.assertEqual(sent, {t: old.command(t, self.frames[t]) for t in sent})
            candidate = {t: new.command(t, self.frames[t]) for t in sent}
            if seat != 2:
                self.assertEqual(candidate, sent)
                self.assertEqual(new.jumps, old.jumps)
                continue
            self.assertEqual(new.jumps, {1: 201, 7: 558, 20: 1488, 23: 1605, 27: 1791, 30: 1929})
            delta = [t for t in sent if candidate[t] != sent[t]]
            self.assertEqual(delta, [t for s in (1605, 1791, 1929) for t in range(s, s+15, 3)])
            self.assertTrue(all(candidate[t] & boat.JUMP and not sent[t] & boat.JUMP for t in delta))
            trace = sorted(PACE.glob("*.trace"))[0]
            ground = {int(r[1]): r[9] for r in boat.rows(trace.with_suffix(".movement.log"))
                      if r[0] == "MOVE1" and r[2] == "2"}
            self.assertTrue(all(ground[t] == "1" for t in range(1582, 2129)))

    def test_pace_cannot_be_relabeled_as_sprint(self):
        read = Path.read_bytes

        def relabeled(path):
            return json.dumps(self.sprint).encode() if path == PACE/"route.json" else read(path)

        with patch.object(Path, "read_bytes", relabeled):
            result = boat.inspect(PACE)
        self.assertEqual(result["errors"], ["ValueError: P2 wrong timed command at 1605"])
        self.assertNotIn("guest_transfer_verified", result)

    def test_split_rejoins_ground_line_through_bend_then_leads_last_turn(self):
        lead = boat.Pilot(dict(self.plan, launch="split"), 2)
        old = boat.Pilot(self.plan, 2)
        keys = {t: lead.command(t, self.frames[t]) for t in range(3, 2129, 3)}
        pace = {t: old.command(t, self.frames[t]) for t in keys}
        self.assertEqual(lead.jumps, {1: 201, 7: 558, 16: 1242, 20: 1488, 30: 1929})
        self.assertTrue(all(keys[t] == pace[t] for t in range(1380, 1929, 3)))
        self.assertTrue(all(keys[t] & boat.JUMP for t in range(1929, 1944, 3)))
        self.assertEqual((keys[1998], pace[1998]), (boat.DOWN, boat.DOWN | boat.RIGHT))
        self.assertTrue(all(keys[t] == pace[t] for t in range(2055, 2129, 3)))


class Split(unittest.TestCase):
    def setUp(self):
        self.plan = boat.manifest("Boat01", 2, False, 3400, "a"*64, "split")

    def frame(self, point, clip, key=0, far=False):
        other = boat.SPAWN["Boat01"] if far else point
        return dict(SCENE=["0"], EGATE=["0"], LIFE=["0"], STATE=[*other, 1, *point],
                    EXTRA=[12, *other, 12, 30, *other, 12, 30], WORLD=[12, 12],
                    MAXHP=[30, 30], KEYS=[key, key]+[0]*6+[clip << 16]*4)

    def test_split_requires_direct_boat01_p2(self):
        for level, seat, retreat in (("Boat02", 2, False), ("Boat01", 2, True), ("Boat01", 4, False)):
            with self.assertRaisesRegex(ValueError, "launch"):
                boat.manifest(level, seat, retreat, 3400, "a"*64, "split")

    def test_rebound_once_only_after_host_touchdown_before_first_lip(self):
        for t, y, clip, mask in ((99, -382, 216, 0), (102, -382, 81, 0), (102, -382, 21, 0),
                                 (102, -382, 216, boat.JUMP), (105, -379, 216, 0), (114, -382, 216, 0)):
            host = boat.Pilot(self.plan, 1)
            host.command(t, self.frame((-15, y, 323), clip, mask))
            self.assertIsNone(host.rebound)
        host = boat.Pilot(self.plan, 1)
        landing = self.frame((-15.8, -382, 323), 216)
        self.assertEqual([host.command(t, landing) for t in range(102, 120, 3)],
                         [boat.UP | boat.JUMP]*5+[boat.UP])
        self.assertEqual(host.rebound, 102)
        self.assertTrue(host.command(222, self.frame((-15, -352, 308), 85)) & boat.JUMP)
        self.assertEqual(host.jumps, {1: 222})

    def test_straight_requires_recent_motion_release_and_close_chaser(self):
        def commands(start=1197, key=0, far=False, clip=152, x=-9):
            p = boat.Pilot(self.plan, 2)
            p.command(555, self.frame((1, -151, 180), 85))
            p.command(start, self.frame((x-.54, 239.29, -32), 152))
            return [p.command(t, self.frame((x+.54*j, 241+1.71*j, -33), clip, key, far))
                    for j, t in enumerate(range(1200, 1218, 3))]

        self.assertEqual([bool(v & boat.JUMP) for v in commands()], [True]*5+[False])
        for skipped in (commands(1194), commands(key=boat.JUMP), commands(far=True),
                        commands(clip=81), commands(x=-12.1)):
            self.assertFalse(skipped[0] & boat.JUMP)
        # Inside the velocity windows but drifting off the intended lines.
        self.assertIsNone(boat.split_lip((-7.1, 241), (-7.78, 239.36), 152, {7: 1}))
        self.assertIsNone(boat.split_lip((-71, 631), (-69.5, 630.1), 154, {20: 1}))
        for q, prev in (((-19.7, 465), (-19.97, 462.99)), ((-19.4, 568), (-18.59, 566.53))):
            self.assertIn(boat.sprint_lip(q, prev, 216), (23, 27))
            self.assertIsNone(boat.split_lip(q, prev, 216, {20: 1}))


@unittest.skipUnless((SPRINT/"route.json").exists(), "Archived sprint unavailable")
class SprintLoss(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = boat.host_frames(SPRINT)
        cls.plan = json.loads((SPRINT/"route.json").read_bytes())
        cls.split = boat.manifest("Boat01", 2, False, 3400, cls.plan["host"], "split")

    def test_only_23_fired_ground_return_then_uncommanded_fall(self):
        tr = sorted(SPRINT.glob("*.trace"))[0]
        moves = {int(r[1]): r for r in boat.rows(tr.with_suffix(".movement.log"))
                 if r[0] == "MOVE1" and r[2] == "2"}
        self.assertEqual(boat.changes((t, int(moves[t][9])) for t in range(1586, 1934)),
                         [(1586, 1), (1611, 0), (1704, 1), (1821, 0)])
        self.assertEqual(boat.changes((t, int(moves[t][5]) & boat.JUMP) for t in range(1586, 1934)),
                         [(1586, 0), (1610, 16), (1626, 0)])
        self.assertEqual([int(self.frames[t]["KEYS"][9]) >> 16 for t in (1703, 1820, 1839, 1862)],
                         [216, 80, 126, 125])
        self.assertEqual(moves[1821][5:10:2], ["2", "2", "0"])
        self.assertEqual([boat.hp(self.frames[t])[1] for t in (1838, 1839, 1932, 1933, 2122, 2123)],
                         [12, 8, 8, 0, 0, 8])

    def test_both_rims_crossed_before_ground_loss(self):
        name = "Boat01/Boat01.sna"
        if not (boat.ROOT/"patched/local.json").exists() or not (boat.retail.levels()/name).exists():
            self.skipTest("Retail Boat01 not installed")
        data = boat.read_level(boat.retail.levels(), name, {name: boat.retail.IMAGES["Boat01"][0]})
        _, ptr = boat.cage_readers(data)

        def offset(t, i, j):
            x, y, _ = boat.pose(self.frames[t])[1]
            (a, c), (u, v) = [struct.unpack_from("<2f", data, ptr(0x376c4)+12*k) for k in (i, j)]
            self.assertTrue(c < y < v)
            return x-(a+(u-a)*(y-c)/(v-c))

        self.assertLess(offset(1784, 2, 13), 0)
        self.assertGreater(offset(1785, 2, 13), 0)
        self.assertAlmostEqual(offset(1795, 2, 13), .7961, places=4)
        self.assertGreater(offset(1815, 0, 15), 0)
        self.assertLess(offset(1816, 0, 15), 0)
        self.assertAlmostEqual(offset(1820, 0, 15), -4.0489, places=4)

    def test_sprint_wires_split_deltas_and_no_relabel(self):
        owners = self.frames[1]["OWNERS"]
        received, commits = boat.relay_inputs(SPRINT, owners)
        polls = boat.mailboxes(SPRINT, len(self.frames), complete=True)
        for seat in boat.SEATS:
            args = (2122, [0, 0, 0], polls, received[seat], commits)
            opts = dict(death=1933 if seat == 2 else None, survivor=True)
            peer = boat.socket_proof(SPRINT, seat, self.frames, self.plan, *args, **opts)
            self.assertEqual(peer["samples"], 1928 if seat == 2 else 2118)
            self.assertEqual(peer["arrival_samples"], 82)
            p = boat.Pilot(self.split, seat)
            sent = {int(r[3]): int(r[2]) for r in boat.rows(SPRINT/f"p{seat}.log")
                    if r[0] == "INPUTT" and 0 < int(r[3]) <= 2122}
            self.assertEqual(len(sent), 707)
            new = {t: p.command(t, self.frames[t]) for t in sent}
            if seat > 2:
                self.assertEqual(new, sent)
                continue
            first = 102 if seat == 1 else 30
            with self.assertRaisesRegex(ValueError, f"P{seat} wrong timed command at {first}"):
                boat.socket_proof(SPRINT, seat, self.frames, self.split, *args, **opts)
            if seat == 1:
                self.assertEqual([t for t in sent if sent[t] != new[t]], list(range(102, 168, 3)))
                self.assertEqual(p.jumps, peer["jumps"])
            else:
                self.assertEqual(peer["jumps"], {1: 207, 7: 573, 20: 1491, 23: 1608})
                self.assertEqual(p.jumps, {1: 207, 7: 573, 16: 1248, 20: 1491})
                self.assertEqual((new[30], new[45], new[1248], new[1608]), (18, 2, 18, 4))

    def test_p1_exit_with_p2_casualty_fails(self):
        result = boat.inspect(SPRINT)
        self.assertFalse(result["passed"])
        self.assertEqual(result["errors"], ["ValueError: Interrupted Boat01 life"])
        self.assertEqual(result["life"], [(1, "0"), (1933, "2"), (2123, "0")])
        self.assertEqual([(t, k, v) for t, _, _, k, v in result["calls"] if k.startswith("ECO_")],
                         [(2079, boat.OWNER, 1), (2122, boat.EXIT, 1)])
        self.assertNotIn("guest_transfer_verified", result)


class Trim(unittest.TestCase):
    def setUp(self):
        self.plan = boat.manifest("Boat01", 2, False, 3400, "a"*64, "trim")

    def test_only_direct_boat01_p2(self):
        for level, seat, retreat in (("Boat02", 2, False), ("Boat01", 3, False), ("Boat01", 2, True)):
            with self.assertRaisesRegex(ValueError, "launch"):
                boat.manifest(level, seat, retreat, 3400, "a"*64, "trim")

    def test_release_depends_on_both_axes_and_preserves_west_recovery(self):
        east = boat.DOWN | boat.LEFT
        west = boat.DOWN | boat.RIGHT
        point = (5.74, -238.68)
        self.assertEqual(boat.trim_east(point, (5.29, -240.33), east), boat.DOWN)
        for prev in ((5.29, -240.6), (5.44, -240.33), (6.2, -240.33), point):
            self.assertEqual(boat.trim_east(point, prev, east), east)
        self.assertEqual(boat.trim_east(point, (5.29, -240.33), west), west)

    def test_projected_touchdown_splits_inside_the_strip_then_rejoins(self):
        # Same central line, opposite corrections. Do not stay east on rollout.
        point, prev = (-2, -130), (-1.64, -132.1)
        self.assertEqual(boat.trim_landing(point, prev, True), boat.DOWN | boat.LEFT)
        self.assertEqual(boat.trim_landing(point, prev, False), boat.DOWN | boat.RIGHT)
        for prev in ((-1.1, -132.1), (-2.3, -132.1)):
            self.assertEqual(boat.trim_landing(point, prev, True), boat.trim_landing(point, prev, False))
        for point in ((-4.7, -109), (-6.3, -109), (2, -152)):
            prev = (point[0]+.33, point[1]-2)
            for lead in (True, False):
                self.assertEqual(boat.trim_landing(point, prev, lead), boat.second_bank(point, prev))

    def replay(self, folder, seat, frames, end):
        sent = {int(r[3]): int(r[2]) for r in boat.rows(folder/f"p{seat}.log")
                if r[0] == "INPUTT" and 0 < int(r[3]) <= end}
        self.assertEqual(list(sent), list(range(3, end+1, 3)))
        old = boat.Pilot(json.loads((folder/"route.json").read_bytes()), seat)
        if folder == LEAD and seat == 2:
            old.split = True  # original pace launch + 16/30, as in boat_interrupt
        self.assertEqual({t: old.command(t, frames[t]) for t in sent}, sent)
        new = boat.Pilot(self.plan, seat)
        keys = {t: new.command(t, frames[t]) for t in sent}
        return sent, keys, new

    @unittest.skipUnless((SPLIT/"route.json").exists(), "Archived split unavailable")
    def test_split_rebound_and_early_host_release_before_uncommanded_takeoff(self):
        frames = boat.host_frames(SPLIT)
        sent, keys, host = self.replay(SPLIT, 1, frames, 2149)
        self.assertEqual((host.rebound, host.jumps), (102, {1: 222, 7: 567}))
        self.assertEqual([t for t in sent if sent[t] != keys[t]], list(range(429, 444, 3)))
        self.assertEqual((sent[429], keys[429]), (6, 2))
        self.assertEqual(int(frames[509]["KEYS"][8]) >> 16, 80)
        self.assertEqual(int(frames[509]["KEYS"][0]), 10)
        self.assertEqual(boat.hp(frames[592])[0], 7)
        for seat in (2, 3, 4):
            sent, keys, pilot = self.replay(SPLIT, seat, frames, 2149)
            self.assertEqual(set(pilot.jumps), {1, 7, 20})
            self.assertEqual([t for t in keys if keys[t] & boat.JUMP and t >= 170],
                             [t+j for t in pilot.jumps.values() for j in range(0, 15, 3)])
            self.assertTrue(all(keys[t] == sent[t] for t in keys if t >= 750))
        self.assertEqual(boat.inspect(SPLIT)["errors"], ["ValueError: Interrupted Boat01 life"])

    @unittest.skipUnless((LEAD/"route.json").exists(), "Archived interruption unavailable")
    def test_both_guests_release_before_ground_loss_and_p2_keeps_straights(self):
        frames = boat.host_frames(LEAD)
        path = next(LEAD.glob("*.movement.log"))
        for seat in (3, 4):
            sent, keys, pilot = self.replay(LEAD, seat, frames, 2073)
            self.assertEqual([t for t in sent if sent[t] != keys[t]], list(range(531, 552, 3)))
            self.assertEqual((sent[531], keys[531]), (6, 2))
            self.assertEqual(pilot.jumps, {1: 324, 7: 675})
            moves = [r for r in boat.rows(path) if r[0] == "MOVE1" and int(r[2]) == seat]
            self.assertEqual(boat.changes((int(r[1]), int(r[9])) for r in moves if 407 <= int(r[1]) <= 677),
                             [(407, 1), (608, 0)])
            self.assertEqual([int(frames[t]["KEYS"][seat-1]) for t in (607, 677)], [10, 26])
        sent, keys, lead = self.replay(LEAD, 2, frames, 2067)
        self.assertEqual(lead.jumps, {1: 198, 7: 558, 16: 1245, 20: 1473, 30: 1914})
        self.assertTrue(all(keys[t] == sent[t] for t in keys if t >= 615))
        self.assertEqual((sent[567], keys[567]), (18, 22))

    @unittest.skipUnless((R20/"route.json").exists(), "Archived rolling launch unavailable")
    def test_roll_into_first_lip_with_no_opening_pulse(self):
        sent, keys, lead = self.replay(R20, 2, boat.host_frames(R20), 552)
        self.assertEqual(lead.jumps, {1: 180, 7: 552})
        self.assertTrue(all(keys[t] == boat.DOWN for t in range(30, 180, 3)))
        self.assertTrue(all(sent[t] == keys[t] for t in range(66, 553, 3)))

    @unittest.skipUnless((PACE/"route.json").exists(), "Archived pace unavailable")
    def test_all_live_pace_cannot_be_relabeled_trim(self):
        read = Path.read_bytes
        plan = dict(json.loads((PACE/"route.json").read_bytes()), launch="trim")

        def relabeled(path):
            return json.dumps(plan).encode() if path == PACE/"route.json" else read(path)

        with patch.object(Path, "read_bytes", relabeled):
            result = boat.inspect(PACE)
        self.assertFalse(result["passed"])
        self.assertEqual(result["errors"], ["ValueError: P1 wrong timed command at 102"])


class Arc(unittest.TestCase):
    def test_opt_in_only_for_direct_boat01_p2(self):
        for level, seat, retreat in (("Boat02", 2, False), ("Boat01", 3, False), ("Boat01", 2, True)):
            with self.assertRaisesRegex(ValueError, "launch"):
                boat.manifest(level, seat, retreat, 3000, "a"*64, "arc")
        for launch in ("trim", "arc"):
            plan = boat.manifest("Boat01", 2, False, 3000, "a"*64, launch)
            self.assertEqual([s for s in boat.SEATS if boat.Pilot(plan, s).arc],
                             [1] if launch == "arc" else [])

    def test_lead_the_outer_corner_without_cutting_the_inner_bank(self):
        point = (-122, 653)
        # Approaching 33 too high, on line, or sliding off the outside.
        self.assertEqual(boat.final_arc(point, (-120.5, 651.8)), boat.RIGHT)
        self.assertEqual(boat.final_arc(point, (-120.5, 652.3)), boat.DOWN | boat.RIGHT)
        self.assertEqual(boat.final_arc(point, (-120.5, 652.7)), boat.DOWN)
        self.assertEqual(boat.final_arc((-140, 659), (-138.5, 658.3)), boat.DOWN)
        self.assertEqual(boat.final_arc((-140, 659), (-138.5, 657.8)), boat.DOWN | boat.RIGHT)
        for point in ((-110, 648), (-159, 665), (-150, 672)):
            self.assertIsNone(boat.final_arc(point, (point[0]+1.6, point[1]-.6)))
        self.assertIsNone(boat.final_arc((-140, 659), (-140, 658)))

    @unittest.skipUnless((TRIM/"route.json").exists(), "Archived trim interruption unavailable")
    def test_only_host_changes_between_last_landing_and_ground_loss(self):
        from qa import boat_interrupt as q
        frames = boat.host_frames(TRIM)
        plan = json.loads((TRIM/"route.json").read_bytes())
        arc = dict(plan, launch="arc")
        for seat, fresh in ((1, False), (2, False), (3, False), (4, False), (2, True)):
            log = "fresh-p2.log" if fresh else f"p{seat}.log"
            sent = {int(r[3]): int(r[2]) for r in boat.rows(TRIM/log) if r[0] == "INPUTT" and int(r[3])}
            self.assertEqual(list(sent), list(range(2082 if fresh else 3,
                                                     2037 if seat == 2 and not fresh else 3000, 3)))
            old, new = q.Pilot(plan, seat, fresh), q.Pilot(arc, seat, fresh)
            self.assertEqual({t: old.command(t, frames[t]) for t in sent}, sent)
            keys = {t: new.command(t, frames[t]) for t in sent}
            self.assertEqual(old.route.jumps, new.route.jumps)
            if seat != 1:
                self.assertEqual(keys, sent)
                if fresh:
                    self.assertEqual(set(keys.values()), {0})
                continue
            self.assertEqual(new.route.jumps, {1: 222, 7: 582, 20: 1494})
            self.assertTrue(new.route.lead)
            self.assertFalse(new.route.pace)
            self.assertEqual([t for t in keys if sent[t] != keys[t]],
                             [t for start, stop in ((2013, 2040), (2046, 2055), (2061, 2082))
                              for t in range(start, stop, 3)])
            self.assertEqual(boat.changes((t, keys[t]) for t in keys if 2013 <= t < 2082),
                             [(2013, boat.DOWN | boat.RIGHT), (2037, boat.DOWN)])
        self.assertEqual(frames[2022]["SAMPLES"][:2], ["1", "696"])
        self.assertEqual(frames[2022]["KEYS"][0], str(boat.UP))
        with self.assertRaisesRegex(ValueError, "Unpaired close or late replacement"):
            q.turnover(TRIM, frames)

    @unittest.skipUnless((TRIM/"route.json").exists(), "Archived trim interruption unavailable")
    def test_replacement_started_from_the_outside_line(self):
        frames = boat.host_frames(TRIM)
        self.assertEqual(boat.hp(frames[2053])[:4], (12, 12, 12, 12))
        self.assertEqual(frames[2079]["OWNERS"][1], "0")
        x, y, z = boat.pose(frames[2079])[0]
        # Segment 32->54 at the last host position before replacement.
        self.assertLess(y, 654.428+(-144.555-x)*10.546/12.235)
        moves = [r for r in boat.rows(next(TRIM.glob("*.movement.log")))
                 if r[0] == "MOVE1" and r[2] == "2" and 2080 <= int(r[1]) <= 2094]
        self.assertEqual(moves[0][3], "5")
        self.assertLess(math.dist(tuple(map(float, moves[0][-3:])), (x, y, z)), .001)
        self.assertEqual(boat.changes((int(r[1]), int(r[9])) for r in moves), [(2080, 1), (2087, 0)])
        self.assertEqual([int(v) >> 16 for v in frames[2086]["KEYS"][8:10]], [80, 80])
        self.assertEqual([boat.hp(frames[t])[:2] for t in (2080, 2094, 2188)], [(12, 30), (8, 26), (0, 0)])
        self.assertEqual([r[1:] for r in boat.rows(next(TRIM.glob("*.life.log"))) if r[0] == "DEATH"],
                         [["2187", "1"], ["2187", "2"]])


class Order(unittest.TestCase):
    def setUp(self):
        self.plan = boat.manifest("Boat01", 2, False, 3000, "a"*64, "order")

    def test_only_direct_boat01_p2(self):
        for level, seat, retreat in (("Boat02", 2, False), ("Boat01", 3, False), ("Boat01", 2, True)):
            with self.assertRaisesRegex(ValueError, "launch"):
                boat.manifest(level, seat, retreat, 3000, "a"*64, "order")

    def test_west_release_depends_on_projected_line(self):
        west = boat.DOWN | boat.RIGHT
        point = (-35, 30)
        self.assertEqual(boat.trim_west(point, (-34.7, 28.5), west), boat.DOWN)
        for prev in ((-34.7, 28), (-34.8, 28.5), (-35.3, 28.5), point):
            self.assertEqual(boat.trim_west(point, prev, west), west)
        east = boat.DOWN | boat.LEFT
        self.assertEqual(boat.trim_west(point, (-34.7, 28.5), east), east)

    def test_host_yields_only_with_room_then_leads_through_replacement(self):
        from qa import boat_interrupt as q
        host = q.Pilot(self.plan, 1)

        def frame(guest, hp=12):
            return dict(SCENE=["0"], EGATE=["0"], LIFE=["0"], WORLD=["12", str(hp)],
                        STATE=[-140, 659, -329, 1, *guest], EXTRA=[12]*11, MAXHP=[30, 30])

        def turn(f, prev=(-138.5, 657.8, -328)):
            host.route.previous = (2097, prev)
            return host.command(2100, f)

        close = frame((-141, 660, -330))
        normal = boat.DOWN | boat.RIGHT
        self.assertEqual(turn(frame((-154, 674, -340))), normal)
        self.assertEqual(turn(close), boat.RIGHT)
        self.assertEqual(turn(close, (-138.5, 658.5, -328)), boat.DOWN)  # low: protect rim
        self.assertEqual(turn(frame((-140, 659, -329), 0)), normal)
        self.assertEqual(turn(frame((-140, 659, -329), -1)), boat.DOWN)
        self.assertEqual(turn(frame((-141, 660, -330), 30)), boat.DOWN)
        self.assertEqual(q.Pilot(self.plan, 2, fresh=True).command(2100, close), 0)

    @unittest.skipUnless((ARC/"route.json").exists(), "Archived arc interruption unavailable")
    def test_arc_p2_releases_before_ground_loss_without_a_jump(self):
        from qa import boat_interrupt as q
        frames = boat.host_frames(ARC)
        plan = json.loads((ARC/"route.json").read_bytes())
        for s in boat.SEATS:
            sent = {int(r[3]): int(r[2]) for r in boat.rows(ARC/f"p{s}.log")
                    if r[0] == "INPUTT" and int(r[3])}
            self.assertEqual(list(sent), list(range(3, 2130 if s == 2 else 2133, 3)))
            old, new = q.Pilot(plan, s), q.Pilot(dict(plan, launch="order"), s)
            self.assertEqual({t: old.command(t, frames[t]) for t in sent}, sent)
            keys = {t: new.command(t, frames[t]) for t in sent}
            self.assertEqual(old.route.jumps, new.route.jumps)
            if s != 2:
                self.assertEqual(keys, sent)
                continue
            self.assertEqual(new.route.jumps, {1: 180, 7: 552})
            changed = [t for t in sent if keys[t] != sent[t]]
            self.assertEqual(changed, list(range(846, 870, 3)))
            self.assertEqual({(sent[t], keys[t]) for t in changed}, {(10, 2)})
        self.assertEqual(frames[848]["SAMPLES"][2:4], ["2", "307"])
        self.assertEqual(int(frames[891]["KEYS"][9]) >> 16, 80)
        moves = boat.rows(next(ARC.glob("*.movement.log")))
        self.assertEqual([(r[1], r[5], r[9]) for r in moves if r[0] == "MOVE1" and r[2] == "2"
                          and r[1] in ("891", "892")], [("891", "2", "1"), ("892", "2", "0")])
        self.assertEqual([boat.hp(frames[t])[1] for t in (1018, 1019, 1123)], [12, 7, 0])
        self.assertEqual(q.inspect(ARC)["errors"], ["ValueError: Missing original P2 close"])

    @unittest.skipUnless((PACE/"route.json").exists(), "Archived close finish unavailable")
    def test_close_finish_changes_the_host_line_only(self):
        frames = boat.host_frames(PACE)
        for s in boat.SEATS:
            arc, order = boat.Pilot(dict(self.plan, launch="arc"), s), boat.Pilot(self.plan, s)
            delta = []
            for t in range(3, 2095, 3):
                old, new = arc.command(t, frames[t]), order.command(t, frames[t])
                if old != new:
                    delta.append((t, old, new))
            self.assertEqual(delta, [(t, 10, 8) for t in range(2043, 2058, 3)] if s == 1 else [])


if __name__ == "__main__":
    unittest.main()
