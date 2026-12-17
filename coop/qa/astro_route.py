"""Direct four-seat Astro_10 flight, Story commit and cold Mapmonde restart.

python -B -m qa.astro_route --record
python -B -m qa.astro_route --capture PATH --require-durable
python -B -m qa.astro_route --capture PATH   # also accepts legacy flight-only journals

Private diagnostic start, using only timed directional keys. No prior route credit.
"""
import argparse
import asyncio
from collections import Counter, defaultdict, deque
from contextlib import redirect_stdout
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net import host
from net.campaign import validated_entry
from net.protocol import frame_key
from net.server import RELEASE_AFTER, life_for_slot
from qa import shell_flight as flight
from qa.checkpoint_live import world_fields
from qa.ending_handoff import FORBIDDEN, RULES, committed, digest, transfer
from qa.grapple_script import ROOT, matches, read_level, require
from qa.opening_holds import unique_fields
from qa.progress_events import FLAGS, WORDS
from qa.shell_flight import MAP, SEATS, SHA, SNA, rows
from qa.shell_resume import SUBSCRIBE


EXIT = (-61.557644, -147.659286, 232.995605)
RADIUS = 12
HUB = "Mapmonde"
HUB_ENTRY = (240, 1, 0)  # PreviousLevel, UsedExitIdentifier, LevelGlobalCounter
CELL, BIT = divmod(1005-1, 32)
UP, DOWN, LEFT, RIGHT = 1, 2, 4, 8
TICKS = 3420
RESTART = 120
PULSE, RELEASE = 42, 72
STORY_MODE = "direct-input-story"
LOOKAHEAD = 6
MAX_LEAD = 6
GUEST_INTERVAL = 6
INPUT_LIFETIME = 15


def layout(levels):
    """Retail PC, x86 SNA offsets. No writes to the level or to the game."""
    data = read_level(levels, SNA, {SNA: SHA})
    require(math.dist(struct.unpack_from("<3f", data, 0x90DAC), EXIT) < .00001
            and data.startswith(b"MIC_FinDeMap_Normale\0", 0x6111)
            and struct.unpack_from("<If", data, 0xA1A63) == (0x7AE60D0, RADIUS)
            and data[0xA1A71] == 145 and data.startswith(b"mapmonde\0", 0xA1CC7),
            "Wrong controller 35 placement, shell link, radius or selector")
    # Flight macro: negative delta-time scale; pitch about local X, then
    # coupled roll/yaw about Y/Z. All three pivot at (0,0,1.5).
    matches(data, 0x9769F, (2, 7), (11, 6), (13, 3115123674))
    matches(data, 0x9CA6F, (4, 168), (2, 2), (2, 2), (3, 62), (11, 6), (9, 13))
    matches(data, 0x9CB97, (4, 169), (2, 4), (11, 45))
    matches(data, 0x9CBCF, (4, 170), (11, 45))
    # DistanceToPerso(shell) < 12 -> behavior 2; selector 145 writes
    # World[42][1005] immediately before the literal mapmonde request.
    matches(data, 0xA1FEB, (2, 11), (11, 5), (3, 3), (11, 0),
            (0, 0), (1, 6), (11, 5), (11, 1))
    matches(data, 0xA1C53, (0, 0), (1, 4), (11, 2), (12, 145), (0, 8),
            (4, 351), (2, 12), (23, 0x1B5AD8), (11, 42), (12, 1005),
            (12, 1), (4, 86), (20, 0x790CA1C))


# World-space steering targets for the *pivot*, not the origin of the
# rotating mesh. Based on the cross-sections of the installed indexed
# triangles, not a straight line between the Lum pickups.
COURSE = (
    # Clear the drop tube, pull out above the r11 crash at z=63.64.
    (79, -210, 105), (77, -208, 90), (77, -205, 83), (78, -198, 79),
    (82, -184, 77), (94, -151, 60), (95, -139, 60), (95, -110, 61),
    # Clear the post at y=-117, duck the triangular sail and bank over the
    # diagonal bulkhead into the first 8-unit-high opening (0x29e88).
    (83, -90, 69), (80, -73, 70), (74, -56, 83), (67, -39, 91),
    (63, -29, 89), (58, -22, 83), (49, -18, 78), (32, -18, 78),
    (21, -18, 78), (5, -17, 78),
    # The sloped grate has a notch at y=-15..-6. Get under the low
    # ceiling at x=-76..-85 before climbing the far lip (0x37c5c).
    (-14, -13, 77), (-34, -9, 74), (-53, -10, 69), (-65, -10, 66),
    (-77, -10, 65.5), (-86, -10, 64.7), (-93, -12, 68),
    (-104, -18, 86), (-119, -20, 98), (-132, -20, 109),
    (-149, -20, 124), (-163, -20, 131), (-170, -20, 129),
    (-185, -20, 112), (-194, -20, 104), (-205, -19, 102),
    # Horizontal bars across the westbound tube (0x45d10..0x47d20).
    (-232, -19, 101), (-242, -19, 100), (-256, -18, 101),
    (-266, -18, 106), (-274, -18, 104.4), (-285, -17, 108.5),
    (-292, -16, 105), (-303, -13, 100.5),
    # Left elbow and alternating vertical posts in the southbound tube.
    (-311, -12.7, 102.5), (-320, -15.5, 102), (-324, -23, 100),
    (-326, -33, 100), (-326, -45, 99), (-327, -63, 99),
    (-315, -81, 99), (-320, -94, 99), (-322, -100, 99),
    (-320, -115, 98), (-325, -127, 98), (-323, -137, 98),
    (-318, -145, 98), (-310, -150, 98), (-299, -149, 99),
    # Long return corridor past the projecting fins and up the elbow.
    (-246, -151, 100), (-215, -143, 100), (-184, -138, 100),
    (-142, -152, 100), (-110, -149, 99), (-94, -149, 99),
    (-83, -149, 97), (-74, -150, 100), (-69, -151, 110),
    # Final vertical slalom (0x5d82c..0x61408), then controller 35.
    (-68, -153, 125), (-66, -153, 136), (-66, -152, 145),
    (-69, -150, 155), (-72, -149, 163), (-75, -146, 172),
    (-72, -143, 180), (-63, -144, 190), (-62, -144, 203),
    (-62, -146, 213), EXIT,
)
LENGTHS = tuple(math.dist(a, b) for a, b in zip(COURSE, COURSE[1:]))
COURSE_LENGTH = sum(LENGTHS)


def dot(a, b):
    return sum(x*y for x, y in zip(a, b))


def sub(a, b):
    return tuple(x-y for x, y in zip(a, b))


def add(a, b, scale):
    return tuple(x+scale*y for x, y in zip(a, b))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y*w-z*v, z*u-x*w, x*v-y*u


def basis(vehicle):
    left = tuple(int(v)/32767 for v in vehicle[10:13])
    back = tuple(int(v)/32767 for v in vehicle[13:16])
    up = cross(left, back)
    return add(map(float, vehicle[7:10]), up, 1.5), left, up


class Pilot:
    """Follow the local course, even when inverted. Never skip to a later loop."""
    def __init__(self):
        self.leg = 0
        self.pending = deque([(0, 0)], maxlen=MAX_LEAD)

    def steer(self, vehicle, delay=3):
        if not vehicle or vehicle[3:5] != ["2", "1"]:
            # A wipe can restart the shell on the same connection.
            self.leg = 0
            self.pending.clear()
            self.pending.append((0, 0))
            return 0
        pivot, left, up = basis(vehicle)
        # Advance only through consecutive segments. Use a short lookahead
        # for the chicanes and the full-rate, ~11.5-unit radius elbows.
        while self.leg < len(COURSE)-2:
            a, b = COURSE[self.leg:self.leg+2]
            if dot(sub(pivot, b), sub(b, a)) < 0:
                break
            self.leg += 1
        if self.leg == 0:
            return 0
        aim, extra = COURSE[-1], LOOKAHEAD
        for i in range(self.leg, len(COURSE)-1):
            a, b = COURSE[i:i+2]
            line = sub(b, a)
            k = dot(sub(pivot, a), line)/dot(line, line) if i == self.leg else 0
            k += extra/LENGTHS[i]
            if k <= 1:
                aim = add(a, line, k)
                break
            extra = (k-1)*LENGTHS[i]
        delta = sub(aim, pivot)
        x, y = dot(delta, left), dot(delta, up)
        # SAMPLE acknowledges a previous command. Anticipate the newer
        # requests still in flight, not the turn already visible in VEHICLE.
        # Bound this small-angle estimate even if the socket falls far behind.
        for i, (dx, dy) in enumerate(reversed(self.pending)):
            if i >= delay-1:
                break
            x -= dx
            y -= dy
        threshold = max(.16, .40*max(abs(x), abs(y)))
        h = 1 if x > threshold else -1 if x < -threshold else 0
        v = 1 if y > threshold else -1 if y < -threshold else 0
        if h or v:
            # Keyboard response: 60% retained, 40 units per fresh press.
            gain = LOOKAHEAD * math.radians(.01848) * 40 / math.hypot(h, v)
            dx, dy = self.pending[-1]
            self.pending.append((.6*dx + gain*h, .6*dy + gain*v))
        else:
            self.pending.append((0, 0))
        return ((LEFT if h > 0 else RIGHT if h < 0 else 0)
                | (DOWN if v > 0 else UP if v < 0 else 0))


def transmit(seat, tick):
    # Keep P1 at frame rate; stagger the three neutral mailbox writes.
    return seat == 1 or tick % GUEST_INTERVAL == 2*(seat-2)


def restart_mask(seat, tick):
    # Distinct arrows make crossed seats visible. No confirm or map selection.
    return (UP, DOWN, LEFT, RIGHT)[seat-1] if PULSE <= tick < RELEASE else 0


async def stream(peer, folder, restart=False):
    """Only steer from this client's completed frames. Never log claim tokens."""
    pilot = Pilot()
    vehicle = None
    sources = {}
    sample = 0
    loop = asyncio.get_running_loop()
    with (folder/f"p{peer.slot}.log").open("xb", buffering=262144) as log:
        log.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE+b"FLAGS\nCELLS\n")

        def send(tick, mask=0):
            nonlocal last_send
            peer.seq += 1
            row = f"INPUTT {peer.seq} {mask} {tick}\n".encode()
            peer.writer.write(row)
            log.write(row)
            sources[peer.seq] = tick
            last_send = loop.time()

        # One idle timer per socket. wait_for on *every line* yielded dozens
        # of times per frame in r12, queuing turns behind already-buffered data.
        def heartbeat():
            nonlocal timer
            if loop.time()-last_send >= .18:
                send(0)
            timer = loop.call_at(last_send+.2, heartbeat)

        last_send = loop.time()
        send(0)
        timer = loop.call_later(.2, heartbeat)
        try:
            while True:
                raw = await peer._line()
                if not raw:
                    return
                require(not raw.startswith(b"TOKEN "), "Unexpected token")
                log.write(raw)
                if raw.startswith(b"VEHICLE "):
                    vehicle = raw.decode("ascii").split()[2:]
                elif raw.startswith(b"SAMPLE "):
                    sample = int(raw.split()[2])
                elif raw.startswith(b"WORLD "):
                    tick = int(raw.split(None, 2)[1])
                    if transmit(peer.slot, tick):
                        delay = tick-sources[sample] if sample else 3
                        mask = restart_mask(peer.slot, tick) if restart else (
                            pilot.steer(vehicle, delay) if peer.slot == 1 else 0)
                        send(tick, mask)
                        await peer.writer.drain()
                    vehicle, sample = None, 0
        finally:
            timer.cancel()


async def session(work, folder, ticks, restart=False):
    from net.client import Client

    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4,
                           level=None if restart else MAP, story=True,
                           campaign=folder/"campaign.json", trace_dir=folder, frames=ticks,
                           persistent=True, record_world=True, pause_budget=0)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], []
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in SEATS:
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Unexpected seat or missing claim")
        tasks = [asyncio.create_task(stream(peer, folder, restart)) for peer in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks+[server]:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)


EXIT_FILES = ("exit-proof.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit")


def capture(run, ticks, restart=False):
    """Keep the original departure before the supervisor consumes its files."""
    next_map, environment = host.next_map, host.engine_environment

    def observe(work, route, permission=None):
        require(not restart, "Unexpected transition after cold restart")
        before = run/"before"
        before.mkdir()
        for name in ("campaign.json", "campaign.json.recovery"):
            shutil.copyfile(run/name, before/name)
        for name in EXIT_FILES:
            if (work/name).is_file():
                shutil.copyfile(work/name, run/name)
        return next_map(work, route, permission)

    def watch(args, work, stop, capacity):
        # Story sanitizes inherited OSO_* options. Add only private diagnostics.
        return dict(environment(args, work, stop, capacity), OSO_PROFILE=str(work/"profile"),
                    OSO_AI_WATCH="1,14,35", OSO_ENTRY_TRACE="1", OSO_INPUT_AUDIT=str(run))

    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    env["OSO_INPUT_AUDIT"] = str(run)
    with tempfile.TemporaryDirectory(prefix="oso-astro-") as tmp, \
            patch.dict(os.environ, env, clear=True), patch.object(host, "next_map", observe), \
            patch.object(host, "engine_environment", watch), host.campaign_writer(run/"campaign.json"), \
            (run/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
        work = Path(tmp)
        try:
            asyncio.run(asyncio.wait_for(session(work, run, ticks, restart), 150+ticks/15))
        finally:
            for name in (*FORBIDDEN, "checkpoint.log", "entry-update.log", "checkpoint-state.entry"):
                if (work/name).is_file():
                    shutil.copyfile(work/name, run/name)


def inventory(folder):
    files = {}
    for path in folder.rglob("*"):
        require(not path.is_symlink(), "Redirected Astro evidence")
        if path.is_file() and path != folder/"route.json":
            files[path.relative_to(folder).as_posix()] = digest(path)
    return files


def story_files(run):
    files = {}
    for path in run.glob("campaign.json*"):
        if not path.name.endswith(".lock"):
            require(path.is_file() and not path.is_symlink(), "Invalid Story companion")
            files[path.name] = digest(path)
    return files


def record(ticks=TICKS):
    require(150 <= ticks <= 6000, "Use 150..6000 ticks")
    checkout = ROOT/"patched"
    game = Path(json.loads((checkout/"local.json").read_bytes())["gog"])
    layout(game.parent/"Data/World/Levels")
    exe = checkout/"build/Release/Rayman2.exe"
    binary, rules = digest(exe), digest(RULES)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="astro-route-", dir=base))
    print("Evidence", folder, flush=True)
    plan = dict(mode=STORY_MODE, level=MAP, ticks=ticks, players=4, sna=SHA, host=binary,
                rules=rules, restart_ticks=RESTART)
    play, restart = folder/"play", folder/"restart"
    play.mkdir()
    capture(play, ticks)
    if (play/"exit-proof.txt").is_file() and committed(play).level == HUB:
        # No world, input, scratch or profile is carried into the new host.
        restart.mkdir()
        for name in story_files(play):
            shutil.copyfile(play/name, restart/name)
        require((digest(exe), digest(RULES)) == (binary, rules), "Host or rules changed")
        capture(restart, RESTART, True)
    require((digest(exe), digest(RULES)) == (binary, rules), "Host or rules changed")
    plan["files"] = inventory(folder)
    (folder/"route.json").write_text(json.dumps(plan, indent=2), encoding="ascii")
    return folder


def mounted_edges(edges, stop):
    """Only allow complete, paired intelligence/reflex hit reactions in flight."""
    shell = [(int(r[1]), *map(int, r[4:])) for r in edges if r[3] == "14"]
    require(shell[:3] == [(1, 11, 13, 0, 1, 21), (2, 11, 13, 0, 21, 13),
                          (2, 11, 13, 1, 1, 3)]
            and [r for r in edges if r[3] == "1" and r[6] == "0"] == [
                ["EDGE", "2", MAP, "1", "0", "0", "0", "1", "10"],
                ["EDGE", "2", MAP, "1", "0", "0", "0", "10", "11"]],
            "Missing mount or hero handback")
    reactions = []
    previous = 2
    for i in range(3, len(shell), 4):
        group = shell[i:i+4]
        require(len(group) == 4, "Unfinished shell reaction or dismount")
        hit, back = group[0][0], group[2][0]
        require(previous < hit < back < stop and group == [
            (hit, 11, 13, 0, 13, 6), (hit, 11, 13, 1, 3, 1),
            (back, 11, 13, 0, 6, 13), (back, 11, 13, 1, 1, 3)],
            f"Crash, dismount or unpaired shell reaction at {hit}")
        reactions.append((hit, back))
        previous = back
    return reactions


def native_visit(path, first, last, name, boundary=None):
    trace = list(rows(path))
    require(trace and trace[0] == ["VISIT", "1", name]
            and (boundary is None or trace[-1] == boundary), "Forced or mixed visit")
    previous = 1
    for r in trace[1:-1 if boundary else None]:
        require(len(r) == 9 and r[0] == "EDGE" and r[2] == name
                and previous <= int(r[1]) <= last-first+2, "Forced or mixed visit")
        previous = int(r[1])
    journal = list(rows(path.with_suffix(".interaction.log")))
    require([r for r in journal if r[0] == "LEVEL"] ==
            [["LEVEL", str(t), str(t-first+1), name] for t in range(first, last+1)],
            f"Broken clock on {name}")
    if name == MAP:
        require([r for r in journal if r[0] == "BOOL" and r[2].startswith(MAP+":14:")
                 and r[3] == "32"] ==
                [["BOOL", "2", MAP+":14:obus:MIC_Obus_Comple", "32", "0", "1", "0"]],
                "Missing mount or released shell")
    life = list(rows(path.with_suffix(".life.log")))
    require(life and not any(r[0] in ("DEATH", "UNOWNED", "WIPE") for r in life),
            f"Invalid life on {name}")
    return trace


def visits(folder, frames, report):
    traces = sorted(folder.glob("*.trace"))
    require(traces, "Missing native trace")
    events = list(rows(traces[0]))
    boundary = [r for r in events if r[0] == "BOUNDARY"]
    report["boundary"] = boundary
    report["wipe_ticks"] = [int(r[1]) for path in traces for r in rows(path)
                            if r[0] == "BOUNDARY" and r[2] == "WIPE"]
    require(len(traces) == 2 and len(boundary) == 1
            and boundary[0][2:] == ["EXIT", "mapmonde", "0"],
            "Expected one natural Astro_10 -> Mapmonde exit")
    stop = int(boundary[0][1])
    require(150 < stop <= len(frames)-30, "Missing sustained hub readback")
    spans = [(1, stop, MAP), (stop+1, len(frames), HUB)]
    report["visits"] = spans
    native_visit(traces[0], *spans[0], boundary[0])
    native_visit(traces[1], *spans[1])
    edges = [r for r in events if r[0] == "EDGE"]
    require([int(r[1]) for r in edges] == sorted(int(r[1]) for r in edges)
            and int(edges[-1][1]) <= stop, "Out-of-order source edges")
    report["reactions"] = mounted_edges(edges, stop)
    controller = [r for r in edges if r[3] == "35"]
    require(len(controller) == 2 and [r[4:] for r in controller] == [
        ["12", "19", "0", "1", "3"], ["12", "19", "0", "3", "2"]],
        "Missing controller 35 approach and contact")
    start, contact = (int(r[1]) for r in controller)
    require(2 < start < contact == stop, "Contact outside exit")
    native_ai(traces[0], frames, start, contact, report)
    return stop


def native_ai(trace, frames, start, contact, report):
    shell = defaultdict(list)
    controller = defaultdict(list)
    swaps, requests, writes, hits, changes, reads = [], [], [], [], [], []
    previous, preceding = 0, None
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t = int(local)
        require(level == MAP and actor in ("1", "14", "35") and max(1, previous) <= t <= contact,
                "Wrong AI visit or clock")
        previous = t
        if node == "eProc_SetMainActor":
            swaps.append((t, actor, rule, value))
        if node.startswith("eProc_ChangeMap"):
            require(preceding == (t, "35", "2", "eProc_SetBooleanInArray", "-1"),
                    "Unpaired map request")
            requests.append((t, actor, rule, node, value))
        preceding = (t, actor, rule, node, value)
        if node == "eProc_SetBooleanInArray":
            writes.append((t, actor, rule, value))
        if actor == "14" and t >= 3:
            if node == "eCond_HitByCollider" and value == "1":
                hits.append(t)
            if node == "eProc_ChangeMyComportAndMyReflex":
                changes.append((t, rule, value))
            if node == "eProc_ReadAnalogJoystick":
                reads.append((t, rule, value))
        if actor == "14" and rule == "3" and value == "-1":
            shell[t].append(node)
        if actor == "35":
            controller[t].append((rule, node, value))
    require(swaps == [(2, "14", "1", "-1")], "Missing native pilot handoff")
    reactions = report["reactions"]
    recovering = {t for hit, back in reactions for t in range(hit+1, back+1)}
    require(hits == [hit for hit, _ in reactions]
            and changes == [(t, "2", "-1") for pair in reactions for t in pair],
            "Uncorroborated shell reaction")
    require(reads == [(t, "2" if t in recovering else "3", "-1")
                      for t in range(3, contact+1) if t not in hits],
            "Missing mounted joystick read")
    # Controller 35 evaluates the previous published shell position. The
    # native guard consumes the successful setter at the immediately following
    # map request; neither an isolated AI call nor a boundary is authorization.
    distance = ("1", "eFunc_DistanceToPerso", "-1")
    require(list(controller) == list(range(start, contact+1))
            and controller[start][-1] == ("1", "eProc_ChangeMyComport", "-1")
            and all(controller[t][:2] == [distance, ("1", "eCond_Lesser", "0")]
                    for t in range(start+1, contact)), "Broken controller 35 approach")
    require(writes == [(contact, "35", "2", "-1")]
            and requests == [(contact, "35", "2", "eProc_ChangeMap", "-1")]
            and controller[contact] == [
                distance, ("1", "eCond_Lesser", "1"), ("1", "eProc_ChangeOneCustomBit", "-1"),
                ("1", "eProc_ChangeMyComport", "-1"), ("1", "eProc_SetHitPointsInit", "-1"),
                ("1", "eFunc_GetHitPoints", "-1"), ("1", "eProc_SetUsedExitIdentifier", "-1"),
                ("1", "eCond_Equal", "0"), ("2", "eCond_Equal", "1"),
                ("2", "eProc_SetBooleanInArray", "-1"), ("2", "eProc_ChangeMap", "-1"),
                *((str(i), "eCond_Equal", "0") for i in range(3, 9))],
            "Missing paired controller 35 authorization")
    pitch, diagonal = [], []
    for t in range(3, contact+1):
        mask = int(frames[t]["KEYS"][0])
        calls = shell[t]
        if mask & 3 and "eProc_ReadAnalogJoystick" in calls and "eProc_RotatePersoAroundXwithOffset" in calls:
            pitch.append(t)
            if mask & 12 and "eProc_RotatePersoAroundZwithOffset" in calls:
                diagonal.append(t)
    require(sum(t < 150 and int(frames[t]["KEYS"][0]) & DOWN != 0 for t in pitch) >= 12
            and len(diagonal) >= 12, "Uncorroborated pull-up or diagonal steering")
    report.update(approach=start, controller35=contact, pitch_ticks=len(pitch),
                  diagonal_ticks=len(diagonal))


def nearest_course(pivot):
    """Closest point on a finite course segment; leg numbers are zero-based."""
    best = None
    start = 0
    for leg, length in enumerate(LENGTHS):
        a = COURSE[leg]
        line = sub(COURSE[leg+1], a)
        fraction = min(1, max(0, dot(sub(pivot, a), line)/(length*length)))
        point = add(a, line, fraction)
        candidate = math.dist(pivot, point), leg, start+fraction*length, point
        if best is None or candidate < best:
            best = candidate
        start += length
    return best


def progress(frames, sources, report):
    """Describe each mounted stretch independently, including failed retries."""
    attempts = report["attempts"] = []
    report["course_length"] = round(COURSE_LENGTH, 2)
    attempt = None
    for t, frame in frames.items():
        vehicle = frame.get("VEHICLE")
        if not vehicle or vehicle[3] != "2":
            if attempt and vehicle and vehicle[3] == "3":
                attempt["crash_tick"] = t
            attempt = None
            continue
        if attempt is None:
            attempt = dict(mount=t)
            attempts.append(attempt)
            furthest = -1
        pivot = basis(vehicle)[0]
        offset, leg, along, _ = nearest_course(pivot)
        attempt.update(last_tick=t, nearest_leg=leg, along=round(along, 2),
                       cross_track=round(offset, 2))
        if along > furthest:
            furthest = along
            attempt.update(furthest_tick=t, furthest_along=round(along, 2),
                           percent=round(100*along/COURSE_LENGTH, 2))
        source = sources.get(int(frame["SAMPLES"][1]))
        if source and t-source > attempt.get("max_input_age", 0):
            attempt.update(max_input_age=t-source, oldest_at=t)
    if attempts:
        best = max(attempts, key=lambda a: a["furthest_along"])
        report["best_mount"] = best["mount"]
        end = basis(frames[best["last_tick"]]["VEHICLE"])[0]
        report["last_pivot_of_best"] = tuple(round(v, 2) for v in end)
        report["nearest_point_of_best"] = tuple(round(v, 2) for v in nearest_course(end)[3])


def trajectory(frames, report, sources=None):
    """Replay only the uninterrupted first flight for proof."""
    sources = sources or {}
    progress(frames, sources, report)
    pilot = Pilot()
    commands = {}
    legs = set()
    closest = math.inf
    for t, frame in frames.items():
        vehicle = frame.get("VEHICLE")
        if t >= 3 and (not vehicle or vehicle[3] != "2"):
            break
        source = sources.get(int(frame["SAMPLES"][1]))
        commands[t] = pilot.steer(vehicle, t-source if source else 3)
        legs.add(pilot.leg)
        pos = flight.pose(frame)[0]
        closest = min(closest, math.dist(pos, EXIT))
        report.update(last_flight_tick=t, last_position=pos, leg=pilot.leg,
                      next_target=COURSE[pilot.leg+1], closest=closest)
    report["legs_flown"] = len(legs)
    return commands


def departure(frames, stop, report):
    """Audit the final pair even when the map change retired optional records."""
    before, final = frames[stop-1], frames[stop]
    prev, end = flight.pose(before)[0], flight.pose(final)[0]
    require(report["controller35"] == stop and math.dist(flight.pose(frames[stop-2])[0], EXIT) >= RADIUS
            and math.dist(prev, EXIT) < RADIUS
            and math.dist(end, EXIT) < math.dist(prev, EXIT), "Shell outside controller sphere")
    # One physical update along -J (11/30 units), with a small allowance
    # for the mesh origin rotating around the 1.5-unit pivot.
    back = tuple(int(x)/32767 for x in before["VEHICLE"][13:16])
    require(math.dist(add(prev, back, -11/30), end) < .08
            and flight.hp(final) == flight.hp(before)
            and not any(e.startswith(("1,", "14,")) for e in final["WORLD"][4:]),
            "Discontinuous shell departure")
    require(all(math.dist(a, b) <= .02 for a, b in
                zip(flight.pose(frames[2])[1:], flight.pose(final)[1:]))
            and final["SAMPLES"][0] == final["OWNERS"][0] and int(final["SAMPLES"][1])
            and not any(map(int, final["SAMPLES"][2:])), "Unowned or unstaged departure")
    if "VEHICLE" not in final:
        require("CELLS" not in final and "FLAGS" not in final,
                "Missing VEHICLE outside native teardown")
    report.update(departure_tick=stop, departure_position=end, owners=list(map(int, final["OWNERS"])),
                  pilot_sample=int(final["SAMPLES"][1]), pilot_mask=int(final["KEYS"][0]),
                  contact_distance=math.dist(prev, EXIT), departure_distance=math.dist(end, EXIT))


def saved_world(frames, stop, report):
    """The first hub frame must restore the departing World plus exactly 1005."""
    before, final, arrival = frames[stop-1], frames[stop], frames[stop+1]
    cells = before["CELLS"].copy()
    word = int(cells[CELL])
    cells[CELL] = str(word | (1 << BIT))
    for t, frame in frames.items():
        if t == stop:
            continue
        value = int(frame["CELLS"][CELL])
        if t < stop:
            require(not value & (1 << BIT), f"Pre-earned World key 1005 at {t}")
        else:
            require(value & (1 << BIT), f"Missing World key 1005 at {t}")
    require(arrival["CELLS"] == cells and arrival["FLAGS"] == before["FLAGS"]
            and (not {"CELLS", "FLAGS"}.intersection(final)
                 or (final["CELLS"] == cells and final["FLAGS"] == before["FLAGS"])),
            "Incorrect saved World transfer")
    report["world_1005"] = dict(before=word, restored=int(cells[CELL]), first_tick=stop+1)


def world(frames, commands, stop, report):
    # Do not synthesize a VEHICLE or trim the source/peer clocks. Only the
    # optional vehicle publisher can end one frame before the EXIT boundary.
    last = stop if "VEHICLE" in frames[stop] else stop-1
    audit = dict(visits=[(1, last, MAP), (stop+1, len(frames), HUB)])
    flight.vehicle(frames, audit)
    report["vehicle"] = audit["vehicle"]
    owners = frames[1]["OWNERS"]
    require(len(set(owners)) == 4 and min(map(int, owners)) > 0, "Invalid boarding owners")
    require(len(commands) == last and report["leg"] == len(COURSE)-2
            and report["legs_flown"] == len(LENGTHS),
            "Incomplete mounted course")
    departure(frames, stop, report)
    saved_world(frames, stop, report)
    require(math.dist(flight.pose(frames[2])[0], (82.788, -217.539, 116.795)) < .05
            and flight.pose(frames[150])[0][1] > -196, "Wrong spawn or no pull-up")
    for t, frame in frames.items():
        require(frame["OWNERS"] == owners and frame["STATE"][3] == "1"
                and frame["EXTRA"][0] == "12" and frame["WORLD"][3] == "0"
                and frame["LIFE"][0] == "0", f"Missing seat, death or partial WORLD at {t}")
        if t <= stop:
            require(frame["SCENE"] == frame["EGATE"] == ["0"]
                    and not any(map(int, frame["KEYS"][1:4])), f"Disabled or guest input at {t}")
            hp = flight.hp(frame)
            require(all(0 < hp[i] <= hp[i+4] for i in range(4)), f"Invalid HP at {t}")
        else:
            require(not any(map(int, frame["KEYS"][:4])), f"Input leaked to hub at {t}")


def story_poll(writes, ns, tick, seat, seq, gen, mask, age, status, error):
    """Join by the shared performance counter: the relay's WORLD tick can lag.
    A status string records a neutral poll, never an input or a lease."""
    history = writes[seat]
    while len(history) > 1 and history[1][0] <= ns:
        history.popleft()
    require(history and history[0][0] <= ns, f"P{seat} poll before relay write at {tick}")
    _, committed, published = history[0]
    if status == "OPEN":
        # A sharing violation can outlast the native reopen attempts.
        require(seat == 1 and error == "13" and seq == gen == mask == 0 and 1 <= age <= 2,
                f"Invalid mailbox open failure at {tick}")
        return status
    require(error in ("0", "13") and (seq, gen, mask) == published and committed < tick,
            f"P{seat} poll disagrees with relay at {tick}")
    if status == "EXPIRED":
        # Only a generationless idle heartbeat may age out during hub startup.
        require(seq > 0 and gen == mask == 0 and age == INPUT_LIFETIME
                and tick-committed > INPUT_LIFETIME, f"Invalid native expiry at {tick}")
        return status
    require(0 <= age < INPUT_LIFETIME, f"Invalid P{seat} input age at {tick}")
    if status == "RELEASE":
        require(seq == gen == mask == 0 and tick-committed <= INPUT_LIFETIME,
                f"Unmatched P{seat} release at {tick}")
        return status
    require(status == "OK" and seq > 0, f"Invalid P{seat} poll at {tick}")
    return seq, gen, mask


def mailboxes(folder, stop, *, complete=False, writes=None, paired=None):
    """Track the final poll before each native FRAME, including staged seats."""
    polls, pending, tick = {}, {}, 0
    previous = 0
    last_read, missed = {}, {}
    for kind, ns, *fields in rows(folder/"native.input.log"):
        if writes is not None:
            require(int(ns) >= previous, "Reversed native input clock")
            previous = int(ns)
        if kind == "FRAME":
            tick += 1
            require(fields == [str(tick)], "Invalid native mailbox clock")
            for seat, sample in pending.items():
                polls[tick, seat] = sample
            pending.clear()
            if tick == stop and not complete:
                break
        else:
            require(kind == "POLL" and len(fields) == 7, "Invalid native input record")
            seat, seq, gen, mask, age = map(int, fields[:5])
            if writes is not None:
                require(seat in SEATS, "Wrong native seat")
                if paired is not None and seat > 1 and fields[5] == "OPEN":
                    # A Windows replace can overlap the last reopen. Prove a
                    # single missed step, not an accepted command: require
                    # the prior read, a pending replacement and a clean read
                    # of that exact replacement on the following tick.
                    prev = last_read.get(seat)
                    history = writes[seat]
                    f = paired[tick+1]
                    i = seat-1
                    require(seat not in pending and seat not in missed and prev and prev[0] == tick
                            and fields[6] == "13" and seq == gen == mask == 0
                            and age == prev[1]+1 < INPUT_LIFETIME and len(history) >= 2
                            and history[0][2] == prev[2] and history[0][0] < previous < history[1][0]
                            and history[1][1] == tick and history[1][2][0] == prev[2][0]+1
                            and history[1][2][1] == prev[2][1] == int(f["OWNERS"][i]) > 0
                            and f["SAMPLES"][2*i:2*i+2] == ["0","0"] and f["KEYS"][i] == "0",
                            f"Invalid guest mailbox gap at {tick+1}")
                    missed[seat] = tick+2, history[1][2]
                    pending[seat] = "OPEN"
                    continue
                pending[seat] = story_poll(writes, previous, tick+1, seat, seq, gen, mask, age, *fields[5:])
                if paired is not None:
                    if seat in missed:
                        require(missed.pop(seat) == (tick+1, pending[seat]) and age == 0,
                                f"Unmatched guest mailbox recovery at {tick+1}")
                    if isinstance(pending[seat], tuple):
                        last_read[seat] = tick+1, age, pending[seat]
                continue
            pending.pop(seat, None)
            # oso_poll_input also reports OK 13 after a successful Windows
            # sharing-violation retry. OPEN/INVALID/EXPIRED are not reads.
            if fields[5] == "OK" and fields[6] in ("0", "13") and 0 <= age < INPUT_LIFETIME:
                pending[seat] = seq, gen, mask
    require(tick == stop, "Short mailbox timeline")
    require(not missed, "Unresolved guest mailbox gap")
    return polls


def relay_inputs(folder, owners, *, writes=None, terminal=None):
    """Bind each mailbox write to an actual timed send on the same lease."""
    received = {seat: {} for seat in SEATS}
    commits = {}
    last_recv, last_commit = {}, {}
    ended = set()
    previous_ns = previous_tick = 0
    for kind, ns, slot, lease, number, key, clock, field, status in rows(folder/"relay.input.log"):
        seat, owner, seq, mask, tick, value = map(int, (slot, lease, number, key, clock, field))
        require(seat in SEATS and lease == owners[seat-1] and seat not in ended, "Wrong relay owner")
        ns = int(ns)
        require(ns >= previous_ns and tick >= previous_tick, "Reversed relay input clock")
        previous_ns, previous_tick = ns, tick
        if kind == "RECV":
            # Source zero is the recorder's idle heartbeat. The server
            # explicitly rejects it as a gameplay sample.
            require(seq == len(received[seat])+1 and
                    ((status == "OK" and 0 < value <= tick)
                     or (status == "STALE" and value == mask == 0)), "Invalid timed receive")
            received[seat][seq] = (value, mask, tick)
            last_recv[seat] = ns
            continue
        require(kind == "COMMIT", "Invalid relay record")
        if seq == 0:
            # Peer.publish_input writes (0, 0) itself after a timeout. It has
            # no client sequence and must never enter the acknowledgement map.
            # Windows monotonic() can be coarser than QPC (server._input_clock).
            # Only the final neutral-to-zero cleanup, after the last native
            # poll, may use one Windows timer quantum of tolerance.
            cleanup = terminal is not None and tick == terminal[0]
            if cleanup:
                require(ns > terminal[1] and last_commit.get(seat) == len(received[seat]) > 0
                        and received[seat][last_commit[seat]][0] > 0
                        and not received[seat][last_commit[seat]][1], "Invalid terminal release")
                ended.add(seat)
            require(status == "EXPIRED" and mask == value == 0 and last_commit.get(seat)
                    and ns-last_recv[seat] >= RELEASE_AFTER*1_000_000_000 - (16_000_000 if cleanup else 0),
                    f"Invalid P{seat} timeout release at {tick}")
        else:
            require(seq in received[seat], f"P{seat} commit without receive at {seq}")
            source, sent, at = received[seat][seq]
            require((seat, seq) not in commits and tick >= at and seq == len(received[seat])
                    and mask == sent and value == (owner if source else 0)
                    and status == ("OK" if source else "STALE"), "Invalid relay commit")
            commits[seat, seq] = (tick, value, mask)
        last_commit[seat] = seq
        if writes is not None:
            writes[seat].append((ns, tick, (seq, value, mask)))
    return received, commits


def peer_check(folder, seat, frames, stop, commands, polls, relay, *, story=False):
    """Reconstruct this socket's ordered feed and bind sends to native reads."""
    log = iter(rows(folder/f"p{seat}.log", socket=True))
    require(next(log) == ["ID", str(seat)], "Wrong socket")
    owners = frames[1]["OWNERS"]
    owner = int(owners[seat-1])
    received, commits = relay
    sent = {}
    restart = story and stop == 0
    entry = None

    def send(row, t):
        mask = restart_mask(seat, t) if restart else (commands.get(t, 0) if seat == 1 else 0)
        require(row == ["INPUTT", str(len(sent)+1), str(mask), str(t)],
                f"P{seat} unexpected command after {t}")
        seq = len(sent)+1
        sent[seq] = (t, int(row[2]))
        require(received[seat][seq][:2] == sent[seq], f"P{seat} relay disagrees at {seq}")

    metadata = {"TIMED": ["1"], "ROSTER": ["15"], "GENERATIONS": owners}
    for row in log:
        if row[0] == "INPUTT":
            send(row, 0)
        elif row[0] == "NAME":
            continue
        elif row[0] == "LEVEL":
            initial = [HUB, *map(str, HUB_ENTRY)] if restart else [MAP]
            require(not metadata and sent and row == ["LEVEL", "1", *initial], "Wrong initial roster/level")
            if restart:
                entry = HUB_ENTRY
            break
        else:
            require(row[1:] == metadata.pop(row[0]), "Wrong subscription")
    else:
        raise ValueError("No direct entry")

    last = last_poll = last_owned = 0
    gap_limit = INPUT_LIFETIME
    hub_owned = False
    for t, frame in frames.items():
        row = next(log)
        while row[0] == "INPUTT":
            # A slow pair can trigger a real neutral idle send mid-flight.
            # It cannot replace a required per-frame command or a sample.
            send(row, 0)
            row = next(log)
        if not restart and t == stop+1:
            require(row[:3] == ["LEVEL", str(t), HUB] and len(row) == 6, "Missing hub entry")
            entry = validated_entry(list(map(int, row[3:])))
            require(entry == HUB_ENTRY, "Wrong Astro_10 hub entry")
            row = next(log)
        # net.server.BEFORE_STATE order, with OWNERS -> ACTIVE and
        # SAMPLES -> the seat's own acknowledgement, not the host tuple.
        gen, seq = map(int, frame["SAMPLES"][2*seat-2:2*seat])
        mask = int(frame["KEYS"][seat-1])
        life = f"LIFE {t} {' '.join(frame['LIFE'])}\n".encode()
        require(row == life_for_slot(life, seat).decode().split(), f"P{seat} divergent LIFE at {t}")
        expected = []
        for key in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS"):
            if key == "FLAGS" and not story:
                continue
            if key in frame:
                expected.append([key, str(t), *frame[key]])
        expected.append(["ACTIVE", str(t), "15"])
        if "VEHICLE" in frame:
            expected.append(["VEHICLE", str(t), *frame["VEHICLE"]])
        expected.extend([["SAMPLE", str(t), str(seq)], ["STATE", str(t), *frame["STATE"]],
                         ["WORLD", str(t), *frame["WORLD"]]])
        for row in expected:
            require(next(log) == row, f"P{seat} divergent or missing {row[0]} at {t}")
        reading = polls.get((t, seat))
        if seq:
            require((seat, seq) in commits, f"P{seat} uncommitted sample at {t}")
            committed, generation, raw = commits[seat, seq]
            require(gen == owner and seq in sent and last <= seq and sent[seq][1] == mask
                    and committed < t and generation == owner and raw == mask
                    and 0 < sent[seq][0] < t <= sent[seq][0]+INPUT_LIFETIME
                    and (t <= stop or sent[seq][0] > stop), f"P{seat} stale sample at {t}")
            last = seq
            if story and t > stop:
                require(reading == (seq, owner, mask), f"P{seat} hub mailbox mismatch at {t}")
                hub_owned = True
        else:
            require(not (gen or mask), f"P{seat} unsampled keys at {t}")
            if story and t > stop:
                # The outgoing idle heartbeat can expire while the new engine
                # starts. Allow one staggered send interval to replace it, only
                # before the first hub sample and never on the cold restart.
                # P1's first keyboard poll is on the second engine frame.
                local = t-stop
                idle = isinstance(reading, tuple) and reading[1:] == (0, 0)
                grace = not restart and (
                    (seat == 1 and idle and local == INPUT_LIFETIME+1)
                    or (reading == "EXPIRED" and INPUT_LIFETIME < local <= INPUT_LIFETIME+GUEST_INTERVAL))
                require(not hub_owned and (grace or
                        (local <= INPUT_LIFETIME and (reading is None or idle))),
                        f"P{seat} missing hub control at {t}")
        if INPUT_LIFETIME < t <= stop and story and reading in ("OPEN", "RELEASE"):
            # Only a verified relay timeout can extend a staged passenger's
            # neutral interval by the wait for its next staggered send.
            if reading == "RELEASE" and seat != 1:
                gap_limit = INPUT_LIFETIME + GUEST_INTERVAL
            require(not (seq or mask) and last_owned and t < stop
                    and t-last_owned < gap_limit and (reading != "OPEN" or t-last_owned <= 2),
                    f"P{seat} unbounded or applied mailbox gap at {t}")
        elif INPUT_LIFETIME < t <= stop:
            require(isinstance(reading, tuple), f"P{seat} missing native mailbox at {t}")
            poll, generation, raw = reading
            require((seat, poll) in commits and poll in sent, f"P{seat} uncommitted poll at {t}")
            committed, lease, held = commits[seat, poll]
            source, key = sent[poll]
            # STALE is a sequenced, neutral heartbeat. It never acknowledges
            # input, even when a pilot poll hits it between owned commands.
            require(last_poll <= poll and 0 < t-committed <= INPUT_LIFETIME
                    and raw == key == held and generation == lease
                    and ((generation == owner and source and 0 < t-source <= INPUT_LIFETIME
                          and (poll == seq if seat == 1 else not (seq or raw)))
                         or ((story or seat != 1) and generation == source == raw == seq == 0
                             and 0 < t-last_owned < gap_limit and t < stop)),
                    f"P{seat} native mailbox mismatch at {t}")
            last_poll = poll
            if generation:
                last_owned = t
                gap_limit = INPUT_LIFETIME
        if transmit(seat, t):
            send(next(log), t)
    for row in log:
        send(row, 0)
    require(len(sent) == len(received[seat]), f"P{seat} missing sends")
    return entry


def controls(run, frames, stop, commands, story):
    writes = defaultdict(deque) if story else None
    relay = relay_inputs(run, frames[1]["OWNERS"], writes=writes)
    polls = mailboxes(run, len(frames) if story else stop, complete=story, writes=writes)
    for seat in SEATS:
        require(peer_check(run, seat, frames, stop, commands, polls, relay, story=story) == HUB_ENTRY,
                f"Wrong P{seat} hub entry")
    return Counter(v for v in polls.values() if isinstance(v, str))


def story_save(run, stop, restart=False):
    """Only a committed, primary map-entry recovery is eligible for this replay."""
    game = committed(run)
    require((game.revision, game.previous, game.level, game.visited, game.entry) ==
            (2, MAP, HUB, (MAP, HUB), HUB_ENTRY), "Wrong Astro Story visit")
    recovery = host.recovery_report(run/"campaign.json", game)
    require(recovery["selected"] == "entry" and recovery.get("entry") == "primary"
            and not recovery["pending_ledger"] and recovery["tick"] is None
            and not recovery["completed"], "Not a clean Story entry")
    raw = transfer(run, game, stop)
    require((run/"checkpoint-state.entry").read_bytes() == raw, "Wrong staged Story entry")
    if restart:
        require(not any((run/name).exists() for name in EXIT_FILES), "Exit during restart")
    else:
        before = committed(run/"before")
        require(before.campaign_id == game.campaign_id and before.level == MAP
                and before.revision == 1 and before.visited == (MAP,) and before.entry is None,
                "Not the original fresh Astro Story")
        for name, fields in zip(EXIT_FILES[:3], ((MAP, HUB, 0), (HUB,), HUB_ENTRY)):
            require((run/name).read_text(encoding="ascii").lower().split() ==
                    [str(stop), *(str(v).lower() for v in fields)], f"Wrong native {name}")
        require((run/"checkpoint-state.exit").read_bytes() == raw, "Changed native departure")

    log = (run/"host.log").read_text(encoding="utf-8").splitlines()
    startup = recovery if restart else host.recovery_report(run/"before"/"campaign.json", before)
    prefix = "Campaign recovery "
    initial, = [json.loads(s[len(prefix):], object_pairs_hook=unique_fields)
                for s in log if s.startswith(prefix)]
    require(initial == startup and startup["selected"] == ("entry" if restart else "map start")
            and [s.split()[:6] for s in log if s.startswith("Online campaign ")] ==
            [["Online", "campaign", startup["level"], "visit", str(startup["revision"]), "save"]],
            "Wrong Story startup")
    expected = [f"Starting {HUB}"] if restart else [
        f"Starting {MAP}", f"CAMPAIGN 1 {MAP} 1", f"Changing level {MAP} -> {HUB}"]
    expected += [f"CAMPAIGN 2 {HUB} {1 if restart else stop+1}", "Session complete"]
    require([s for s in log if s.startswith(("Starting ", "CAMPAIGN ", "Changing level ",
             "Session complete", "Team wipe", "Resuming "))] == expected, "Wrong Story sequence")
    require([r for r in rows(run/"checkpoint.log")
             if r[0] in ("ENTRY", "REJECT", "RESTORE", "REVISIT", "PREVIEW")] ==
            [["ENTRY", HUB, "PLAYER"]], "Unexpected native restore path")
    return game, raw


def hub_readback(run, frames, base, raw):
    """Join OSP2 to pre-actor application, then the live hub, on both launches."""
    lines = (run/"entry-update.log").read_bytes().splitlines(keepends=True)
    require(len(lines) == 6 and lines[0].split() == [b"ENTRY", HUB.encode()]
            and lines[3].split() == [b"APPLIED", b"1"], "Missing pre-actor World application")
    for i, phase in ((1, 1), (4, 2)):
        require(frame_key(lines[i]) == (b"FLAGS", phase) and frame_key(lines[i+1]) == (b"CELLS", phase),
                "Incomplete pre-actor World")
    fields = world_fields(raw)
    saved = [str(int.from_bytes(fields[k][-1], "little")) for k in FLAGS+WORDS]
    first = frames[base+1]
    require(not int(lines[2].split()[2+CELL]) & (1 << BIT)
            and saved == (lines[4].decode().split()[2:] + lines[5].decode().split()[2:])
            == first["FLAGS"]+first["CELLS"], "Pre-owned key or changed Story World")
    owners = first["OWNERS"]
    require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0, "Invalid hub owners")
    require(first["SAMPLES"] == ["0"]*8, "Inherited input at hub start")
    for t in range(base+1, len(frames)+1):
        frame = frames[t]
        require(frame["OWNERS"] == owners and frame["LIFE"] == ["0"]*5
                and frame["SCENE"] == frame["EGATE"] == ["0"] and "VEHICLE" not in frame
                and frame["STATE"][3] == "1" and frame["EXTRA"][0] == "12"
                and frame["WORLD"][3] == "0" and len(frame["FLAGS"]) == 7
                and any(s.startswith("12,World,LevelMapmonde,") for s in frame["WORLD"][4:])
                and int(frame["CELLS"][CELL]) & (1 << BIT), f"Invalid hub or lost key 1005 at {t}")
    return int(first["CELLS"][CELL])


def restart_controls(run, frames):
    """Each seat must apply fresh neutral, its own arrow, and a fresh release."""
    moves = set()
    trace, = run.glob("*.trace")
    for row in rows(trace.with_suffix(".movement.log")):
        require(len(row) == 14 and row[0] == "MOVE1" and row[4] == HUB, "Wrong clone visit")
        t, seat, owner, held, mapped, active = map(int, row[1:4]+row[5:8])
        require(t in frames and 2 <= seat <= 4 and (t, seat) not in moves
                and owner == int(frames[t]["OWNERS"][seat-1])
                and held == active == int(frames[t]["KEYS"][seat-1])
                and not held & ~mapped, f"Wrong clone controls at {t}")
        moves.add((t, seat))
    require(len(moves) == len(frames)*3, "Incomplete clone controls")
    pulses = []
    for seat in SEATS:
        arrow = restart_mask(seat, PULSE)
        applied = [t for t, f in frames.items() if int(f["KEYS"][seat-1])]
        require(applied and PULSE < applied[0] <= PULSE+15 and RELEASE <= applied[-1] < RELEASE+15
                and applied == list(range(applied[0], applied[-1]+1))
                and all(int(frames[t]["KEYS"][seat-1]) == arrow for t in applied),
                f"Missing or crossed P{seat} pulse")
        for window in (range(16, PULSE), applied, range(applied[-1]+1, len(frames)+1)):
            samples = {frames[t]["SAMPLES"][2*seat-1] for t in window}
            require(len(samples-{"0"}) >= 2, f"No fresh P{seat} control")
        pulses.append(dict(seat=seat, mask=arrow, first=applied[0], released=applied[-1]+1))
    return pulses


def durable_replay(folder, frames, stop):
    play, restart = folder/"play", folder/"restart"
    game, raw = story_save(play, stop)
    word = hub_readback(play, frames, stop, raw)
    fresh, restored = story_save(restart, stop, True)
    require(game.snapshot == fresh.snapshot and raw == restored and story_files(play) == story_files(restart),
            "Restart used a different save")
    cold = flight.host_frames(restart)
    require(len(cold) == RESTART, "Incomplete cold restart")
    trace, = restart.glob("*.trace")
    events = native_visit(trace, 1, RESTART, HUB)
    require(["EDGE", "2", HUB, "12", "2", "11", "0", "1", "2"] in events,
            "Missing cold Mapmonde controller")
    require(hub_readback(restart, cold, 0, raw) == word, "Different cold World")
    controls(restart, cold, 0, {}, True)
    return dict(revision=game.revision, entry_sha256=hashlib.sha256(raw).hexdigest(),
                restart_ticks=len(cold), world_1005=word, owners=list(map(int, cold[1]["OWNERS"])),
                pulses=restart_controls(restart, cold))


def inspect(folder, *, require_durable=False):
    folder = Path(folder)
    report = dict(passed=False, durable=False, scope="direct four-seat Astro_10 to Mapmonde")
    try:
        plan = json.loads((folder/"route.json").read_bytes(), object_pairs_hook=unique_fields)
        require(isinstance(plan, dict) and plan.get("mode") in ("direct-input", STORY_MODE)
                and plan.get("level") == MAP and plan.get("players") == 4 and plan.get("sna") == SHA
                and type(plan.get("ticks")) is int and 150 <= plan["ticks"] <= 6000
                and re.fullmatch("[0-9a-f]{64}", plan.get("host", "")), "Invalid run manifest")
        story = plan["mode"] == STORY_MODE
        require(story or not require_durable, "Legacy flight has no durable Story proof")
        if story:
            require(plan["restart_ticks"] == RESTART and plan["rules"] == digest(RULES)
                    and plan["files"] == inventory(folder), "Changed Story evidence or rules")
        run = folder/"play" if story else folder
        frames = flight.host_frames(run)
        # peer_check independently validates every sequence, source tick and
        # recomputed mask against the ordered socket, host and native reads.
        sources = {}
        if (run/"p1.log").exists():
            sources = {int(r[1]): int(r[3]) for r in rows(run/"p1.log") if r[0] == "INPUTT"}
        commands = trajectory(frames, report, sources)
        require(len(frames) == plan["ticks"], "Wrong frame budget")
        stop = visits(run, frames, report)
        world(frames, commands, stop, report)
        gaps = controls(run, frames, stop, commands, story)
        if story:
            report["neutral_polls"] = gaps
            report["story"] = durable_replay(folder, frames, stop)
        report.update(passed=True, durable=story, entry=HUB_ENTRY, hub_ticks=len(frames)-stop, host=plan["host"])
    except KeyError as error:
        report["error"] = f"Missing evidence for {error}"
    except (ValueError, TypeError, IndexError, OSError, StopIteration, RuntimeError,
            struct.error, OverflowError) as error:
        report["error"] = str(error) or "Truncated journal"
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--require-durable", action="store_true", help="Reject flight-only captures")
    args = cli.parse_args()
    if args.capture and args.ticks is not None:
        cli.error("--ticks is for --record only")
    result = inspect(args.capture or record(TICKS if args.ticks is None else args.ticks),
                     require_durable=args.record or args.require_durable)
    print(json.dumps(result, indent=2))
    if not result["passed"]:
        raise SystemExit(1)
