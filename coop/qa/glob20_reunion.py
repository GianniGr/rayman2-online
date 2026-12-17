"""First GLob_20 reunion. Only --record launches a private four-seat host.

python -B -m qa.glob20_reunion --profile
python -B -m qa.glob20_reunion --record [--ticks 2400]
python -B -m qa.glob20_reunion --audit DIRECTORY

Direct diagnostic only. P2 walks the installed departure graph. After the
normal movie and a neutral interval, P2 jumps once to test control recovery.
The four sockets observe the host; they do not prove four rendered views.
"""
import argparse
import asyncio
from collections import defaultdict, deque
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from abilities.early_route import JUMP
from campaign.glob20_movie_fixture import DIGEST, NAME
from net import host
from net.client import Client
from net.server import life_for_slot
from qa.astro_route import mailboxes, relay_inputs
from qa.boat_exit import visit
from qa.first_cage import cage_readers
from qa.grapple_script import matches, read_level, require
from qa.learn30_route import steer
from qa.mask_profiles import levels
from qa.parallel_live import HOST, host_hash
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows
from qa.shell_resume import SUBSCRIBE
from qa.temple_route import AXIS
from world.lum_inventory import Script, actors


MAP, WATCH = "GLob_20", "41,62,63,64,65,66,67"
SCOPE = "Fresh direct GLob_20 #63 diagnostic; no campaign credit."
DIRECT = "DIAGNOSTIC-DIRECT.txt"
FORBIDDEN = ("checkpoint-state.entry", "checkpoint-state.restore", "transition.txt",
             "wipe.txt", "campaign-rules-error.txt", "skip-applied.txt")
TICKS, START = 2400, 90
# #41 d0 GRP_Depart. The apparent shortcut north hits 0x58890. Pass
# through the aperture at y=-3415.6 before turning east past #68.
PATH = ((16817.551, -3410.596, -18564.955), (16817.613, -3415.594, -18564.867),
        (16819.580, -3418.732, -18564.428), (16825.066, -3418.585, -18563.725),
        (16829.879, -3416.039, -18562.533), (16833.246, -3405.045, -18560.016),
        (16835.359, -3400.886, -18559.834), (16836.334, -3392.616, -18558.301),
        (16833.740, -3384.323, -18557.023))
TARGET = PATH[-1]
GROUND = ("eCond_CollideWithGround", 1)
ON = ("eProc_ActivateObject", -1)
OFF = ("eProc_DesactivateObject", -1)
SWITCH = ("eProc_ChangeMyComport", -1)
TEXT = ("eFunc_TextAffiche", -1)
SEND = ("eProc_SetHitPointsMax", -1)
WRITE = ("eProc_SetBooleanInArray", -1)


def profile():
    """Resolve the actual linked waypoints and their supporting collision faces."""
    data = read_level(levels(), NAME, {NAME: DIGEST})
    word, ptr = cage_readers(data)
    roster = {a.uid: a for a in actors(data)[0]}
    departure, movie, proxy = (Script(data, roster[i]) for i in (41, 63, 66))
    require(roster[41].name == "GRP_ARG_DebutDeMap_I4" and departure.fields[0] == (0, 17, 0)
            and movie.fields[3:5] == [(344, 8, 0), (348, 7, 0)]
            and ptr(movie.buf+344) == 0x11418f and word(movie.buf+348) == 0x40a00000
            and word(movie.buf+360) == word(roster[66].std+12)
            and word(movie.buf+536) == 1109, "Wrong GRP_Depart, gate or proxy")
    matches(data, movie.rule(3)+8, (1, 6), (2, 24), (11, 6), (3, 17), (11, 3),
            (11, 4), (0, 8), (0, 0), (2, 24), (11, 6), (1, 27))
    # This is also a possible forced route for #1. I4 creates ALW_Rayseau1
    # with this graph and selects I11/R2; I2 copies the child back to Ray.
    begin, follow = departure.rule(4, 2), departure.rule(2, 2)
    child = Script(data, roster[17], ptr(begin+13*8))
    require(roster[17].name == "ALW_Rayseau1" and child.fields[4] == (84, 0, 0)
            and ptr(departure.rule(1, 2)+13*8) == departure.table+36
            and ptr(begin+53*8) == departure.table+12, "Wrong #41 entry route")
    matches(data, begin+12*8, (3, 66), (23, word(begin+13*8)), (2, 12), (23, 0x1a22d8), (9, 0))
    matches(data, begin+35*8, (11, 0), (11, 0))
    matches(data, begin+46*8, (4, 67), (23, 0x1a22d8), (28, 0x2280c58),
            (4, 68), (23, 0x1a22d8), (28, 0x22901ac))
    matches(data, follow+9*8, (4, 200), (23, 0x1a22d8), (2, 12), (11, 5), (9, 0))
    matches(data, child.rule(3)+33*8, (2, 11), (11, 4), (12, 1))
    for at, event in zip((13, 49, 57, 65, 75, 83, 91), (1, 2, 3, 4, 5, 6, 99)):
        matches(data, proxy.rule(2)+8*at, (1, 4), (11, 0), (12, event))
    graph = ptr(departure.buf)
    require(graph == 0x116ab3 and word(graph+8) == len(PATH), "Wrong departure graph")
    link = ptr(graph)
    floors = ([(0x53ef8, 0x543dc, 3)]*2 +
              [(0x55604, 0x5607c, i) for i in (9, 11, 6, 0, 2)] +
              [(0x5b614, 0x5bd04, i) for i in (0, 3)])
    for i, (mesh, element, face) in enumerate(floors):
        wp = ptr(link+12)
        point = struct.unpack_from("<3f", data, wp)
        require(ptr(link+8) == graph and math.dist(PATH[i], point) < .001, f"Wrong waypoint {i}")
        arcs = ptr(link+24)
        if i+1 < len(PATH):
            require(word(arcs+8) == 1 and ptr(ptr(arcs)+12) == ptr(link), f"Disconnected graph at {i}")
            link = ptr(link)
        else:
            require(not word(link) and not word(arcs+8) and wp == ptr(movie.buf+344),
                    "Graph does not end at #63 d3")
        ids = struct.unpack_from("<3H", data, ptr(element+8)+6*face)
        tri = [struct.unpack_from("<3f", data, ptr(mesh)+12*j) for j in ids]
        normal = struct.unpack_from("<3f", data, ptr(element+16)+12*face)
        x, y, _ = point
        require(normal[2] > .9 and abs(sum((a-b)*n for a, b, n in zip(point, tri[0], normal))) < .35
                and all((c-a)*(y-b) >= (d-b)*(x-a)
                        for (a, b, _), (c, d, _) in zip(tri, tri[1:]+tri[:1])),
                f"Waypoint {i} off installed floor")
    return dict(level=MAP, sna=DIGEST, waypoints=PATH, radius=5,
                entry="Check #41 I4→2: its #17 runner ends at #63 d3. Neutral input alone cannot park Ray.")


def owned(frame):
    word, bit = divmod(1109-1, 32)
    return bool(int(frame["CELLS"][word]) & (1 << bit))


class Pilot:
    """Decisions at multiples of three from this socket's completed WORLD."""
    def __init__(self):
        self.leg = 1
        self.reached = []
        self.movie = self.release = self.probe = self.stop = None
        self.since = START
        self.park = self.blocked = None

    def command(self, t, f):
        if self.stop or t < START:
            return 0
        if (f["LIFE"][0] != "0" or min(hp(f)[:4]) <= 0 or f["STATE"][3] != "1"
                or f["EXTRA"][0] != "12" or f["EGATE"] != ["0"]):
            self.stop = "interrupted party"
            return 0
        if f["SCENE"] != ["0"]:
            m = f.get("MOVIE", [])
            if (self.release or len(m) != 3 or m[:2] != [*f["SCENE"], "63"]
                    or (self.movie != m if self.movie else not 0 <= t-int(m[2]) < 3)):
                self.stop = "foreign movie"
                return 0
            self.movie = m
            return 0
        if self.movie:
            if not owned(f) or "MOVIE" in f:
                self.stop = "missing clean 1109 handback"
                return 0
            self.release = self.release or t
            if t-self.release >= 30:
                self.probe = self.probe or t
                return JUMP if t-self.probe < 15 else 0
            return 0
        if owned(f):
            self.stop = "already owned 1109"
            return 0
        ray, point, *_ = pose(f)
        self.park = self.park or ray
        # If #41 takes P1 away, abandon the approach. Still observe an
        # automatic movie and probe P2 control after it for diagnosis.
        if self.blocked or math.dist(ray, PATH[0]) >= 6 or math.dist(ray, self.park) >= 1:
            self.blocked = "P1 not parked; inspect #41 scripted entry"
            return 0
        if t-self.since > 360 or point[2] < -18568:
            self.stop = f"blocked at waypoint {self.leg}"
            return 0
        if self.leg == len(PATH)-1 and math.dist(point, TARGET) < 2.8:
            return 0
        if self.leg < len(PATH)-1 and math.dist(point, PATH[self.leg]) < (1 if self.leg <= 2 else 1.6):
            self.reached.append(t)
            self.leg += 1
            self.since = t
        return steer(point, PATH[self.leg])


async def stream(client, folder, ticks):
    seat = client.slot
    pilot = Pilot() if seat == 2 else None
    with (folder/f"p{seat}.log").open("xb") as out:
        out.write(f"ID {seat}\n".encode())
        client.writer.write(SUBSCRIBE+b"HEADING\nCELLS\nMOVIES\n")

        async def send(t=0):
            client.seq += 1
            mask = pilot.command(t, frame) if pilot and t else 0
            axis = f" {AXIS}" if pilot and t else ""
            row = f"INPUTT {client.seq} {mask} {t}{axis}\n".encode()
            client.writer.write(row)
            await client.writer.drain()
            out.write(row)

        tick, frame = 0, {}
        await send()
        while True:
            try:
                raw = await client._line() if tick else await asyncio.wait_for(client._line(), .1)
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, number, *values = raw.decode("ascii").split()
            frame[kind] = values
            if kind == "WORLD":
                tick = int(number)
                if tick % 3 == 0 and tick < ticks:
                    await send(tick)
                frame = {}


async def session(work, folder, ticks):
    args = host.parse_args(["--level", MAP, "--players", "4", "--capacity", "4", "--port", "0",
                            "--frames", str(ticks), "--pause-budget", "0", "--trace-dir", str(folder),
                            "--record-world"])
    ready = asyncio.get_running_loop().create_future()
    args.on_ready = ready.set_result
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], []
    try:
        await asyncio.wait((server, ready), return_when=asyncio.FIRST_COMPLETED)
        if server.done():
            await server
            raise RuntimeError("Host stopped before listen")
        for seat in SEATS:
            client = await Client.connect(f"127.0.0.1:{ready.result()}", claim=True)
            peers.append(client)
            require(client.slot == seat and client.token, "Wrong claim")
        tasks = [asyncio.create_task(stream(c, folder, ticks)) for c in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(c.close() for c in peers), return_exceptions=True)


def record(ticks=TICKS):
    require(180 <= ticks <= 7200, "Use 180..7200 ticks")
    profile()
    binary = host_hash(HOST)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-glob20-")).resolve()
    print("Evidence", folder, flush=True)
    (folder/DIRECT).write_text(SCOPE+"\n")
    plan = dict(level=MAP, mode="direct", players=4, host=binary, ticks=ticks, sna=DIGEST, watch=WATCH, axis=AXIS)
    (folder/"route.json").write_text(json.dumps(plan, indent=2))
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-glob20-") as tmp:
        work = Path(tmp)
        launch = host.engine_trace

        def observe(env, box, level, rules, directory):
            # --level uses the ordinary in-memory Route and bundled rules.
            require(level == MAP and box == work and rules == host.ROOT/"campaign/reviewed.rules"
                    and not any(k in env for k in ("OSO_ENTRY", "OSO_TICK_BASE", "OSO_TEST_LEVEL_NEXT"))
                    and not any((box/name).exists() for name in (*FORBIDDEN, "restore.txt", "checkpoint-state.bin")),
                    "Unexpected entry or restore")
            trace = launch(env, box, level, rules, directory)
            with (folder/"fresh.txt").open("x") as out:
                print(level, trace.name, file=out)
            return trace

        clean.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH=WATCH, OSO_ENTRY_TRACE="1",
                     OSO_MAP_LOG="1", OSO_INPUT_AUDIT=str(folder))
        try:
            with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", observe):
                asyncio.run(asyncio.wait_for(session(work, folder, ticks), 120+ticks/15))
        finally:
            for name in (*FORBIDDEN, "checkpoint.log", "entry-update.log", "game.log", "maps.txt"):
                if (work/name).is_file():
                    shutil.copyfile(work/name, folder/name)
    require(host_hash(HOST) == binary, "Host changed")
    return folder


def ordered(stream, *expected):
    it = iter(stream)
    return all(op in it for op in expected)


def native(trace, frames, report):
    raw = list(rows(trace))
    marks = [r for r in raw if r[0] in ("AUTO", "G20_RETURN")]
    report["receipts"] = marks
    report["entry"] = [r for r in raw if r[0] == "ENTRY"]
    opened = next((int(r[1]) for r in marks if r[0] == "AUTO" and r[2:4] == ["SCENE", "63"]), None)
    approach = range(1, min(len(frames), opened or len(frames))+1)
    near = min(approach, key=lambda t: math.dist(pose(frames[t])[0], TARGET))
    report["p1"] = dict(closest_tick=near, distance=math.dist(pose(frames[near])[0], TARGET),
                        start=pose(frames[1])[0], closest_xyz=pose(frames[near])[0])
    if report["entry"] and (report["p1"]["distance"] <= 10 or report["pilot"]["blocked"]):
        report["missing"].append("Scripted entry moved P1: need a fresh native #41 release with Ray parked "
                                 "away from d3 before #63 I3, then an independent grounded P2 approach")
    if not opened or len(marks) != 3:
        # A trace cut off inside a scene is rightly rejected by parse_trace.
        # Preserve evidence of where it got to without inferring a return.
        report["controller_edges"] = [r for r in raw if r[0] == "EDGE" and r[3] in ("41", "63", "66")]
        stats = defaultdict(int)
        for level, stamp, actor, rule, name, value in rows(trace.with_suffix(".trace.ai")):
            if level == MAP and actor in ("41", "63", "66") and name in (
                    "eFunc_GenerateObject", "eFunc_DistanceToWP", "eCond_Lesser", "eCond_CollideWithGround",
                    "eProc_ActivateObject", "eProc_ChangeAction", "eProc_SetHitPointsMax", "eProc_SetBooleanInArray"):
                stats[f"#{actor} r{rule} {name} {value}"] += 1
        report["partial_watch"] = dict(stats)
    require(opened,
            "Missing #63 I3→4 AUTO; need live I3, P2 F17 <5, C27 ground, active #66 and fixed Ray lock")
    require(len(marks) == 3 and marks[1][0] == "G20_RETURN",
            "Need G20_RETURN and AUTO END_SCENE after #66 E99, E104, Ray I10 and I2 cleanup")
    # visit() runs the production parser. The closing AUTO is attached to
    # G20_RETURN, not necessarily to the last EDGE (either handback order).
    v = visit(trace, MAP, 1, len(frames))
    require(not v["boundary"] and not v["applied"] and not v["dialogue"], "Unexpected directed event or exit")
    if v["entries"]:
        require([r[1:] for r in v["entries"]] == [("BEGIN", 41), ("END", 41)]
                and v["entries"][-1][0] < opened, "Need native #41 entry release before the movie")
        if v["entries"][-1][0] >= START:
            report["missing"].append("Entry still active at the planned P2 departure")
    start, token = int(marks[0][1]), int(marks[0][4])
    stop, control = int(marks[1][1]), int(marks[1][4])
    require(START < start < stop <= len(frames) and 0 < token <= start and control in (2, 39)
            and marks[1][2:4] == [str(token), "4"]
            and marks[2] == ["AUTO", str(stop), "END_SCENE", "63", str(token)]
            and raw[raw.index(marks[1])+1] == marks[2], "Wrong playback track, token or release")
    edges = defaultdict(list)
    for _, t, (_, uid, family, model, reflex, old, new) in v["rows"]:
        if uid in (63, 66):
            require((family, model) == ((35, 47) if uid == 63 else (38, 50)) and not reflex,
                    f"Wrong #{uid} identity")
            edges[uid].append((t, old, new))
    require(len(edges[63]) >= 3 and edges[63][0][1:] == (1, 3) and edges[63][1] == (start, 3, 4)
            and edges[63][2][1:] == (4, 2) and all(new != 4 for _, _, new in edges[63][3:]),
            "Not the first normal #63 path")
    tail = edges[63][2][0]
    require(start < tail <= stop and len(edges[66]) == 1 and edges[66][0][1:] == (1, 2)
            and edges[66][0][0] <= tail, "Missing #66 native I1→2")
    calls = defaultdict(list)
    last = 1
    for level, stamp, actor, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        t, uid, r, val = map(int, (stamp, actor, rule, value))
        require(level == MAP and last <= t <= len(frames)+1 and actor in WATCH.split(",")
                and not name.startswith("eProc_ChangeMap"), "Foreign or unordered AI watch")
        last = t
        if uid in (63, 66):
            require(not (name in ("eCond_JustPressedBut", "eCond_PressedBut") and val), "Movie skip")
            calls[t, uid, r].append((name, val))
    gates = [t for (t, uid, r), seq in calls.items() if (uid, r) == (63, 1) and GROUND in seq]
    require(len(gates) == 1 and gates[0] in (start-1, start), "Missing unique #63 I3r1 C27 on opening")
    gate = gates[0]
    require(ordered(calls[gate, 63, 1], ("eFunc_DistanceToWP", -1), ("eCond_Lesser", 1), GROUND, ON)
            and SWITCH in calls[start, 63, 1], "Missing native F17/C6/C27/activation sequence")
    # Decode the receiver's own I2r1 comparison ladder. The last P6(99)
    # can be followed by deactivation before #66 gets another AI turn.
    received = []
    for (t, uid, r), seq in calls.items():
        if (uid, r) != (66, 1) or ("eCond_Different", 1) not in seq:
            continue
        at = seq.index(("eCond_Different", 1))
        require(at and seq[at-1] == ("eFunc_GetHitPointsMax", -1) and seq[at+1] == SEND,
                "Missing #66 mailbox read and clear")
        pos = at+2
        while seq[pos] == ("eCond_Equal", 0):
            pos += 1
        event = (1, 2, 3, 4, 5, 6, 99)[pos-at-2]
        action = {1: "eProc_ChangeAction", 4: "eProc_FixePositionPerso",
                  3: "eProc_ChangeAction", 99: "eProc_KillPerso"}
        require(event in action and seq[pos] == ("eCond_Equal", 1) and (action[event], -1) in seq[pos+1:]
                and start <= t <= stop and any(ordered(calls[u, 63, 3], TEXT, SEND) for u in (t-1, t)),
                f"Unpaired #66 action at {t}")
        received.append((t, event))
    report["proxy"] = received
    require([e for _, e in received] in ([1, 4, 3], [1, 4, 3, 99])
            and received[0][0] < received[1][0] < received[2][0] <= tail,
            "Missing normal #66 actions 1, 4, 3 (20418, 20421, 20422)")
    ending = [op for t in (tail-1, tail) for op in calls[t, 63, 3]]
    require(ordered(ending, TEXT, SEND, TEXT, ON, ("eProc_ChangeComport", -1), SWITCH),
            "Missing final #63 I4r3 send, E104 reactivation or Ray I10 dispatch")
    writes = [t for (t, uid, r), seq in calls.items() if (uid, r) == (63, 2) and WRITE in seq]
    require(len(writes) == 1 and tail <= writes[0] <= stop and ordered(calls[writes[0], 63, 2], WRITE, OFF)
            and any(ON in calls[t, 63, 6] for t in range(writes[0], stop+1)),
            "Missing #63 I2r2 1109/proxy cleanup or I2r6 Ray activation")
    report.update(start=start, gate=gate, token=token, handback=stop, control=control, award=writes[0])


def approach(frames, report):
    gate = report["gate"]
    points = {t: pose(f) for t, f in frames.items()}
    for t in range(1, gate+1):
        require(all(math.dist(points[t][i], TARGET) > 10 for i in (0, 2, 3)),
                f"P2 not isolated at {t}")
        if t >= START:
            require(math.dist(points[t][0], points[START][0]) < 1 and
                    math.dist(points[t-1][1], points[t][1]) < 1, f"P1 moved or P2 discontinuity at {t}")
    # AI can evaluate before or after this tick's guest movement. C27 is
    # authoritative for support; only P2 can be in reach across this step.
    require(math.dist(points[START][0], PATH[0]) < 6 and math.dist(points[START][1], PATH[0]) < 6
            and min(math.dist(points[t][1], TARGET) for t in (gate-1, gate)) < 5
            and any(int(frames[t]["KEYS"][1]) for t in range(START, gate)),
            "Missing parked spawn or P2-only approach to d3")
    path = iter(points[t][1] for t in range(START, gate+1))
    require(all(any(math.dist(p, goal) < 2 for p in path) for goal in PATH[1:-1]),
            "Missing ordered tunnel, bend or rise")


def journey(trace, frames, report):
    start, stop, token = (report[k] for k in ("start", "handback", "token"))
    points = {t: pose(f) for t, f in frames.items()}
    driven, probes = set(), []
    for t, f in frames.items():
        active = start <= t < stop
        health = hp(f)
        require(f["OWNERS"] == ["1", "2", "3", "4"] and f["LIFE"] == ["0"]*5
                and f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["EGATE"] == ["0"]
                and all(0 < cur <= cap for cur, cap in zip(health[:4], health[4:])),
                f"Interrupted four-seat party at {t}")
        require(f["SCENE"] == [str(token if active else 0)]
                and f.get("MOVIE") == ([str(token), "63", str(start)] if active else None),
                f"Wrong SCENE/MOVIE pairing at {t}")
        require(owned(f) == (t >= report["award"]), f"Early, absent or lost 1109 at {t}")
        a, key, b, c = map(int, f["KEYS"][:4])
        require(not (a or b or c) and (not key or (START < t < start and not key & ~15)
                or (t > stop and key == JUMP)), f"Competing or unexpected input at {t}")
        if key:
            driven.add(t)
            if t > stop:
                probes.append(t)
    moves, leases = set(), set()
    for row in rows(trace.with_suffix(".movement.log")):
        if row[0] != "MOVE1" or row[2] != "2":
            continue
        t = int(row[1])
        if t in driven:
            require(t not in moves and row[4] == MAP and int(row[5]) == int(row[7]) == int(frames[t]["KEYS"][1])
                    and not int(row[5]) & ~int(row[6]) and math.dist(points[t-1][1], tuple(map(float, row[11:]))) < .05,
                    f"Wrong P2 MOVE1 at {t}")
            leases.add(int(row[3]))
            moves.add(t)
    require(len(probes) >= 6 and stop+30 <= probes[0] and probes[-1]+60 <= len(frames),
            "Need independent post-release P2 jump and settling frames")
    require(driven == moves and len(leases) == 1 and 0 < min(leases) < 2**64, "Missing or rotated P2 actor lease")
    base = points[probes[0]-1][1]
    arc = [points[t][1] for t in range(probes[0], probes[-1]+61)]
    require(max(p[2] for p in arc) > base[2]+1 and math.dist(arc[-1], base) < .75
            and all(math.dist(a, b) < 1 for a, b in zip([base]+arc, arc)), "No P2 jump and landing after release")
    report.update(actor_lease=min(leases), jump=probes[0])


def delivery(folder, frames, report):
    """Reconstruct every timed command, including idle movie heartbeats."""
    writes = {i: deque() for i in SEATS}
    received, commits = relay_inputs(folder, frames[1]["OWNERS"], writes=writes)
    polls = mailboxes(folder, len(frames), complete=True, writes=writes, paired=frames)
    start, stop = report["start"], report["handback"]
    for seat in SEATS:
        log = rows(folder/f"p{seat}.log", socket=True)
        require(next(log) == ["ID", str(seat)], "Wrong claim")
        hello = dict(TIMED=["1"], HEADING=["1"], GENERATIONS=frames[1]["OWNERS"],
                     ROSTER=["15"], LEVEL=["1", MAP])
        sent, last = {}, 0
        pilot = Pilot()
        for t, f in frames.items():
            row = next(log)
            while t == 1 and row[0] != "LIFE":
                if row[0] == "INPUTT":
                    require(row[1:] == [str(len(sent)+1), "0", "0"], "Non-neutral load")
                    sent[len(sent)+1] = (0, 0)
                elif row[0] != "NAME":
                    require(row[1:] == hello.pop(row[0], None), f"Wrong P{seat} handshake")
                row = next(log)
            line = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
            require(sent and not hello and row == life_for_slot(line, seat).decode().split(),
                    f"Missing P{seat} LIFE or claim at {t}")
            gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
            key = int(f["KEYS"][seat-1])
            for kind in ("CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS", "ACTIVE",
                         "VEHICLE", "SAMPLE", "MOVIE", "STATE", "WORLD"):
                if kind in ("VEHICLE", "MOVIE") and kind not in f:
                    continue
                value = ["15"] if kind == "ACTIVE" else [str(seq)] if kind == "SAMPLE" else f[kind]
                require(next(log) == [kind, str(t), *value], f"Divergent P{seat} {kind} at {t}")
            poll = polls.get((t, seat))
            if start <= t <= stop:
                # The opening step polls before AI and masks after AI.
                require((seq, gen, key) == (0, 0, 0) and (t == start or poll is None),
                        f"Leaked P{seat} control during movie at {t}")
            elif seq:
                source, mask = sent[seq]
                at, owner, raw = commits[seat, seq]
                require(gen == owner == seat and seq >= last and key == raw == mask
                        and 0 < source <= at < t <= source+15 and poll == (seq, gen, key),
                        f"Unbound P{seat} input at {t}")
                last = seq
            else:
                require(t < START and not key, f"Missing P{seat} sample at {t}")
            if t % 3 == 0 and t < len(frames):
                mask = pilot.command(t, f) if seat == 2 else 0
                axis = [str(AXIS)] if seat == 2 else []
                n = len(sent)+1
                require(next(log) == ["INPUTT", str(n), str(mask), str(t), *axis], f"Wrong P{seat} send at {t}")
                sent[n] = t, mask
        require(next(log, None) is None and sent == {n: (src, key) for n, (src, key, _) in received[seat].items()},
                f"Unpaired P{seat} relay timeline")
    report["sockets"] = 4


def inspect(folder):
    folder = Path(folder)
    report = dict(scope=SCOPE, passed=False, missing=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        require((folder/DIRECT).read_text() == SCOPE+"\n" and plan["mode"] == "direct" and plan["level"] == MAP
                and plan["sna"] == DIGEST and plan["axis"] == AXIS and plan["watch"] == WATCH
                and plan["players"] == 4 and type(plan["ticks"]) is int and 180 <= plan["ticks"] <= 7200
                and re.fullmatch("[0-9a-f]{64}", plan["host"]), "Missing fresh diagnostic manifest")
        checkpoint = folder/"checkpoint.log"
        require(not any((folder/name).exists() for name in FORBIDDEN)
                and not any(s.startswith(("RESTORE", "ENTRY", "REVISIT")) or s.endswith(" TEST")
                            for s in (checkpoint.read_text().splitlines() if checkpoint.exists() else [])),
                "Restored, redirected, skipped or forced visit")
        frames = host_frames(folder)
        trace, = folder.glob("*.trace")
        require((folder/"fresh.txt").read_text().split() == [MAP, trace.name], "Missing direct launch receipt")
        pilot = Pilot()
        for t in range(3, len(frames), 3):
            pilot.command(t, frames[t])
        nearest = min(frames, key=lambda t: math.dist(pose(frames[t])[1], TARGET))
        report.update(ticks=len(frames), pilot=vars(pilot), closest_tick=nearest,
                      closest_xyz=pose(frames[nearest])[1], distance=math.dist(pose(frames[nearest])[1], TARGET),
                      scene=changes((t, f["SCENE"]) for t, f in frames.items()))
        require(len(frames) == plan["ticks"], "Short capture")
        native(trace, frames, report)
        try:
            approach(frames, report)
        except ValueError as exc:
            report["missing"].append(str(exc))
        journey(trace, frames, report)
        delivery(folder, frames, report)
        if not report["missing"]:
            report.update(passed=True, visitor=2)
    except (ValueError, KeyError, TypeError, IndexError, OSError, RuntimeError, StopIteration) as exc:
        report["missing"].append(str(exc) or "Incomplete journal")
    return report


def audit(folder):
    report = inspect(folder)
    require(report["passed"], "; ".join(report["missing"]))
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--profile", action="store_true")
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", "--capture", type=Path)
    cli.add_argument("--ticks", type=int)
    args = cli.parse_args()
    if not args.record and args.ticks is not None:
        cli.error("--ticks is for --record only")
    if args.profile:
        print(json.dumps(profile(), indent=2))
    else:
        folder = args.audit or record(TICKS if args.ticks is None else args.ticks)
        result = inspect(folder)
        text = json.dumps(result, indent=2, allow_nan=False)
        if args.record:
            (folder/"result.json").write_text(text+"\n")
        print(text)
        if not result["passed"]:
            raise SystemExit(1)
