"""Direct Rodeo_10 shell 19 mount diagnostic, four real loopback seats.

python -B -m qa.rodeo_ride --record --ticks 2500 --dismount
python -B -m qa.rodeo_ride --capture PATH [--diagnose]

Only --record starts a private host. No campaign, save, placement, scene
vote or scripted event injection. A charge, hit or queued main change
alone is not a ride. Checks steering and, with --dismount, Jump back to
Rayman and guest recovery in the meadow. No door or map progression claim.
"""
import argparse
import asyncio
import hashlib
import json
import math
import os
from pathlib import Path
import re
import struct
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net.server import life_for_slot
from qa.grapple_script import ROOT, matches, read_level, require
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows
from qa.shell_resume import SUBSCRIBE


MAP = "Rodeo_10"
SNA = "Rodeo_10/Rodeo_10.sna"
SHA = "9f0e9d9df2c03bc2dafd4da063551ff4451614209374e814d83f07090497380c"
SHELL = "19,obus,MIC_Obus_Comple,"
OPEN, CHARGE, START = 1328, 1361, 1362
CHASE, RIDE = 630, 36
ROUTE = "west-retreat"
CHARGE_CLIP = 309
UP, DOWN, LEFT, RIGHT, JUMP = 1, 2, 4, 8, 16
HEADING = 32769  # Camera down = -X. UP runs east; LEFT is +Y.
IDLE = (0, 0, 0, 0)


def layout(levels):
    data = read_level(levels, SNA, {SNA: SHA})
    require(struct.unpack_from("<3I", data, 0x3AFD) == (13, 18, 18)
            and data.startswith(b"MIC_Obus_Complexe\0", 0x3B99)
            and struct.unpack_from("<IB", data, 0x9373F) == (190, 46)
            and struct.unpack_from("<4I", data, 0x93A0F) == (183, 0, 0, 4)
            and struct.unpack_from("<I", data, 0x93B03+28) == (10500,),
            "Unrecognized Rodeo shell, v32 or chase timer")
    # 5 tests elapsed(v23,v7); 11 tests distance to linked Rayman < 1.
    matches(data, 0x945DB, (1, 48), (11, 23), (11, 7))
    matches(data, 0x95563, (1, 6), (3, 3), (23, 0x1A22D8), (13, 0x3F800000))
    # Boarding queues SetMainActor(Me), writes v32 and copies the linked
    # hero's HP/max. Behavior 18 waits for CheckActionEnd before entering 6.
    matches(data, 0x97D23, (4, 83), (0, 11))
    matches(data, 0x97D7B, (2, 11), (11, 32), (12, 1))
    matches(data, 0x97DE3, (4, 0), (0, 11), (3, 43), (23, 0x1A22D8),
            (4, 6), (0, 11), (3, 46), (23, 0x1A22D8))
    matches(data, 0x9567B, (4, 69), (28, 126923096))
    matches(data, 0x96F83, (1, 77), (0, 8))
    matches(data, 0x97073, (4, 69), (28, 126922952))
    matches(data, 0x9908F, (9, 12))  # Horizontal pad field in behavior 6.
    # Rule 2, JustPressed(Jump). In Fix.sna the button at 0x19911c
    # includes scan code 57 (Space). No waypoint graph on this instance:
    # v16/v36/v43 false -> return to Rayman, clear v32, free-running 7.
    matches(data, 0x9872B, (1, 45), (14, 0x19911C))
    matches(data, 0x98763, (0, 0), (1, 0), (11, 16))
    matches(data, 0x98813, (0, 1), (1, 0), (11, 36))
    matches(data, 0x98B6B, (4, 83), (23, 0x1A22D8))
    matches(data, 0x98BE3, (2, 11), (11, 32), (12, 0))
    matches(data, 0x98C73, (4, 69), (28, 126922964))
    matches(data, 0x9534F, (0, 0), (1, 48), (11, 23), (11, 9))
    initial = 0x99E97
    require(struct.unpack_from("<I", data, initial+36) == (1500,)
            and not any(data[initial+44:initial+48])
            and not any(data[initial+i] for i in (186, 179, 177)),
            "Unexpected free-run timer, waypoint graph or Jump branch")
    return SHA


def shell(frame):
    return next((e.split(",") for e in frame["WORLD"][4:] if e.startswith(SHELL)), None)


def riding(frame):
    return "VEHICLE" in frame and frame["VEHICLE"][3] == "2"


def bearing(frame):
    # Shell drives along negative local Y, not the hidden hero's KEYS yaw.
    jx, jy = map(int, frame["VEHICLE"][13:15])
    return math.atan2(-jy, -jx)


def angle(delta):
    return math.degrees(math.atan2(math.sin(delta), math.cos(delta)))


class Approach:
    """React only to completed socket snapshots. Replayed identically offline."""

    def __init__(self, legacy=False, ride="steer"):
        self.legacy = legacy
        self.ride = ride
        self.straight = self.jump_off = None
        self.charge = CHARGE
        self.retreat = self.close = None
        self.east = True
        self.jump = -100
        self.boarding = self.moving = self.previous = None
        self.jumps = []

    def command(self, t, frame):
        if t < START or frame["SCENE"] != ["0"]:
            return IDLE
        if riding(frame):
            xy = tuple(map(float, frame["STATE"][:2]))
            if self.boarding is None:
                self.boarding = xy
            if self.moving is None and math.dist(self.boarding, xy) > .15:
                self.moving = t
            # Opposing guest challenges must reach their mailboxes, but
            # only P1 may be applied. Include a release on the same ride.
            if self.moving and 6 <= t-self.moving < 21:
                return LEFT, RIGHT, DOWN, UP
            if self.moving and t-self.moving >= RIDE and self.ride != "r12":
                # r12's straight run hit the west wall after 93 ticks.
                # Finish the left-hand arc toward the open eastern meadow.
                if self.straight is None:
                    if abs(angle(bearing(frame))) > 10:
                        return LEFT, 0, 0, 0
                    self.straight = t
                if self.ride == "dismount" and t-self.straight >= 12:
                    if self.jump_off is None:
                        self.jump_off = t
                    if t-self.jump_off < 6:
                        return JUMP, 0, 0, 0
            return IDLE
        target = shell(frame)
        if self.boarding or not target:
            return IDLE
        x, y, _ = map(float, frame["STATE"][:3])
        point = tuple(map(float, target[6:9]))
        a, b, _ = point
        if self.previous and (self.legacy or a >= 104) and math.dist(self.previous, point) > 25:
            # A failed pass can respawn the shell at the far end. Start
            # another chase clock only once that shell starts moving.
            self.charge = None
            self.retreat = self.close = None
        if self.charge is None and a < 104:
            self.charge = t
        self.previous = point
        dx, dy = a-x, b-y
        gap = math.hypot(dx, dy)
        age = t-self.charge if self.charge is not None else 0
        if not self.legacy:
            # r12 ran onto the damaging surface east of x=75. Stay on
            # the starting meadow: give the shell most of its 10.5s
            # chase, then run away on foot. P1 ~.16/tick, shell ~.15.
            # No second jump: in r12 it engaged hover and halved speed.
            clip = int(frame["VEHICLE"][16]) >> 16 if "VEHICLE" in frame else 0
            if (self.close is None and age >= CHASE+6 and clip != CHARGE_CLIP
                    and (clip or age >= CHASE+36)):
                self.close = t
            if self.close is None:
                if self.retreat is None:
                    if gap > 11:
                        return IDLE
                    self.retreat = t
                # Leave room to coast and turn before the western wall.
                # Keep north of the ramp at y=-6 and south of the guests.
                if x < 10 and gap > 7:
                    return IDLE
                mask = DOWN
                if y < -4.1:
                    mask |= LEFT
                elif y > -2.6:
                    mask |= RIGHT
                return mask, 0, 0, 0
        if self.close is not None or (self.legacy and age >= CHASE+6):
            # Walk into the tired shell; jumping here misses the 3D test.
            if gap < .45:
                return IDLE
            mask = (UP if dx > 0 else DOWN) if abs(dx) > .38*gap else 0
            if abs(dy) > .38*gap:
                mask |= LEFT if dy > 0 else RIGHT
            return mask, 0, 0, 0

        # Replay unversioned r12 journals against their original sends.
        if x >= 94:
            self.east = False
        elif x <= 51:
            self.east = True
        mask = UP if self.east else DOWN
        lane = -5.74 - .065*(x-43)
        if abs(y-lane) > .8:
            mask |= LEFT if y < lane else RIGHT
        closing = (dx > 0) == self.east
        if gap <= (6.4 if closing else 3.4) and t-self.jump >= 54:
            self.jump = t
            self.jumps.append(t)
        if t-self.jump < 15:
            mask |= JUMP
        return mask, 0, 0, 0


async def stream(peer, folder, ticks, ride="steer"):
    pilot = Approach(ride=ride)
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE+b"HEADING\n")

        async def send(t, mask=0):
            peer.seq += 1
            axis = f" {HEADING}" if t and peer.slot == 1 else ""
            row = f"INPUTT {peer.seq} {mask} {t}{axis}\n".encode()
            peer.writer.write(row)
            await peer.writer.drain()
            out.write(row)

        await send(0)
        frame, started = {}, False
        while True:
            try:
                raw = (await peer.reader.readline() if started else
                       await asyncio.wait_for(peer.reader.readline(), .05))
            except asyncio.TimeoutError:
                await send(0)
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected token after handshake")
            out.write(raw)
            kind, tick, *fields = raw.decode("ascii").split()
            if kind in ("STATE", "SCENE", "VEHICLE", "WORLD"):
                frame[kind] = fields
            if kind == "WORLD":
                started = True
                t = int(tick)
                if t % 3 == 0 and t < ticks:
                    await send(t, pilot.command(t, frame)[peer.slot-1])
                frame = {}


async def session(work, folder, ticks, ride):
    from net import host
    from net.client import Client

    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4,
                           level=MAP, campaign=None, trace_dir=folder, frames=ticks,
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
        tasks = [asyncio.create_task(stream(p, folder, ticks, ride)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks + [server]:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record(ticks, dismount=False):
    require(START+CHASE+RIDE <= ticks <= 9000, "Use 2028..9000 ticks")
    checkout = ROOT/"patched"
    game = Path(json.loads((checkout/"local.json").read_bytes())["gog"])
    sna = layout(game.parent/"Data/World/Levels")
    digest = hashlib.sha256((checkout/"build/Release/Rayman2.exe").read_bytes()).hexdigest()
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="rodeo-ride-", dir=base))
    print("Evidence", folder, flush=True)
    ride = "dismount" if dismount else "steer"
    plan = dict(mode="direct", level=MAP, ticks=ticks, sna=sna, host=digest, approach=ROUTE, ride=ride)
    (folder/"route.json").write_text(json.dumps(plan))
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    with tempfile.TemporaryDirectory(prefix="oso-rodeo-") as tmp:
        env.update(OSO_PROFILE=str(Path(tmp)/"profile"), OSO_AI_WATCH="1,19,32",
                   OSO_INPUT_AUDIT=str(folder))
        with patch.dict(os.environ, env, clear=True):
            asyncio.run(asyncio.wait_for(session(Path(tmp), folder, ticks, ride), 120+ticks/15))
    return folder


def native(folder, frames, report, reads):
    trace, = folder.glob("*.trace")
    events = list(rows(trace))
    require([r for r in events if r[0] == "VISIT"] == [["VISIT", "1", MAP]]
            and not any("TEST" in r[0] or r[0] == "BOUNDARY" for r in events),
            "Forced, mixed or interrupted visit")
    edges = [(int(r[1]), int(r[7]), int(r[8])) for r in events
             if r[0] == "EDGE" and r[2:7] == [MAP, "19", "13", "18", "0"]]
    report["shell_edges"] = edges
    clock, v32, swaps, ai = 0, [], [], set()
    action_end, pressed, losses = [], [], []
    joystick, rotate = set(), set()
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            clock += 1
            require(r == ["LEVEL", str(clock), str(clock), MAP], "Broken native/wire clock")
        if r[0] == "BOOL" and r[2:4] == [MAP+":19:obus:MIC_Obus_Comple", "32"]:
            v32.append((int(r[1]), *map(int, r[4:])))
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t = int(local)
        require(level == MAP and 1 <= t <= clock+1, "AI outside visit")
        if actor == "19":
            ai.add(t)
            if node == "eCond_CheckActionEnd":
                action_end.append((t, int(value)))
            if node == "eProc_PlayerIsDeadWithPlacement":
                losses.append(t)
            if rule == "2":
                if node == "eProc_ReadAnalogJoystick":
                    joystick.add(t)
                if node == "eProc_RotatePersoAroundZ":
                    rotate.add(t)
                if node == "eCond_JustPressedBut" and value == "1":
                    pressed.append(t)
        if node == "eProc_SetMainActor" and value == "-1":
            swaps.append((t, actor))
    life = [r for r in rows(trace.with_suffix(".life.log")) if r[0] in ("DEATH", "UNOWNED")]
    boarding = [u for u, a, b in edges if a in (4, 11) and b == 18]
    mount = [u for u, a, b in edges if (a, b) == (18, 6)]
    report.update(set_main=swaps, v32=v32, shell_ai_ticks=len(ai), life_events=life,
                  placement_calls=losses, button_edges=pressed, exit="not boarded",
                  exhaustion=[u for u, a, b in edges if (a, b) == (5, 11)])
    reads.update(joystick & rotate)
    if boarding:
        board = report["board"] = boarding[0]
        # Preserve evidence even when a later life check fails. The r12
        # host lost VEHICLE for 204 frames, then returned main via 12->20.
        if mount:
            report["mount_edge"] = mount[0]
        crash = next((u for u, _, b in edges if u >= board and b == 12), None)
        off = next((u for u, a, b in edges if u >= board and (a, b) == (6, 7)), None)
        report["exit"] = "still mounted" if mount else "boarding"
        if crash and (not off or crash <= off):
            report.update(exit="crash before normal dismount", crash=crash,
                          crash_position=pose(frames[crash])[0] if crash in frames else None)
        elif off:
            report.update(exit="dismount edge", dismount=off, free_shell_crash=crash)
        following = frames.get(board+1)
        report["handoff"] = dict(
            board=board, edge_delay=mount[0]-board if mount else None,
            action_end=changes((t, v) for t, v in action_end if t >= board)[:6],
            next_state=pose(following)[0] if following else None,
            next_vehicle=following.get("VEHICLE") if following else None,
            next_samples=following.get("SAMPLES") if following else None)
    require(clock == len(frames), f"Native clock {clock} != {len(frames)} frames")
    require(["EDGE", str(OPEN), MAP, "32", "22", "29", "0", "4", "2"] in events
            and (CHARGE, 3, 5) in edges, "Missing opening handoff or charge")
    require(len(boarding) == 1, "No unique native boarding from tired shell (4/11 -> 18)")
    require(any(CHARGE < u <= board and (a, b) == (5, 11) for u, a, b in edges)
            and swaps[:1] == [(board, "19")] and v32[:1] == [(board, 0, 1, 0)],
            "Missing exhaustion, SetMainActor(Me) or v32 at boarding")
    require(len(mount) == 1 and board < mount[0], "Expected one real shell 19 mount edge 18 -> 6")
    t = mount[0]
    require((t, 1) in action_end and any(board <= u < t and not v for u, v in action_end),
            "Missing native boarding animation completion")
    if report.get("crash"):
        raise ValueError(f"Shell crash at {crash} before normal dismount; life={life[:4]}")
    require(not life and not losses, f"Native life interrupted: {life[:4]} placement={losses[:4]}")
    require(t+RIDE <= clock and len(ai.intersection(range(t+1, t+RIDE+1))) >= RIDE-3
            and all(u > t+RIDE for u, *_ in swaps[1:]+v32[1:])
            and not any(board <= u <= t+RIDE and b == 12 for u, a, b in edges),
            "Short or interrupted native ride")
    off = report.get("dismount")
    if off:
        # The main actor is excluded from interaction logging; absence of
        # BOOL on the way out is expected. Check the actual Jump and swap.
        sent = report["jump_off"]
        require(sent and sent < off <= sent+9 and off in pressed
                and int(frames[off]["KEYS"][0]) == JUMP
                and swaps == [(board, "19"), (off, "19")]
                and v32[1:] in ([], [(off, 1, 0, 0)]),
                "Unproven Jump / SetMainActor(Rayman) at dismount")
    else:
        require(len(swaps) == len(v32) == 1, "Unexplained main or rider change")


def steering(frames, report, reads):
    """Require the applied turn to change both the shell basis and its path."""
    m = report["moving"]
    edge = report.get("mount_edge")
    require(m and edge and edge < m <= edge+4
            and m+RIDE-1 <= len(frames), "Missing movement after boarding animation")
    window = range(m, m+RIDE)
    require(all(riding(frames[t]) for t in window), "Interrupted steering window")
    held = [t for t in window if frames[t]["KEYS"][0] == str(LEFT)]
    require(len(held) >= 9 and held == list(range(held[0], held[-1]+1))
            and m+6 < held[0] <= m+15 and held[-1] < m+30,
            "No sustained applied left turn followed by release")

    def course(t):
        x, y = pose(frames[t])[0][:2]
        a, b = pose(frames[t+4])[0][:2]
        require(math.hypot(a-x, b-y) > .3, "No forward travel during steering")
        return math.atan2(b-y, a-x)

    before, after = held[0]-1, held[-1]+1
    yaw = angle(bearing(frames[after])-bearing(frames[before]))
    path = angle(course(m+30)-course(m))
    native_turns = len(set(held).intersection(reads))
    report["steering"] = dict(held=[held[0], held[-1]], yaw=yaw, course=path,
                              native_turns=native_turns)
    require(8 < yaw < 85 and 8 < path < 85 and abs(path-yaw) < 12
            and abs(angle(bearing(frames[m])-bearing(frames[before]))) < 5
            and abs(angle(bearing(frames[m+35])-bearing(frames[m+30]))) < 5
            and all(abs(angle(course(t)-bearing(frames[t]))) < 10 for t in (m, m+30)),
            "Applied LEFT did not turn the VEHICLE basis and travel together")
    require(native_turns >= len(held)-2, "Missing shell rule 2 joystick/rotation calls")


def vehicle(frames, report):
    """Audit the installed main independently from the queued script change."""
    records = {t: f["VEHICLE"] for t, f in frames.items() if "VEHICLE" in f}
    mounted = [t for t, v in records.items() if v[3] == "2"]
    stats = report["vehicle"] = dict(
        headers=changes((t, list(map(int, v[:7]))) for t, v in records.items())[:24],
        health=changes((t, v[17:]) for t, v in records.items())[:24],
        clips=changes((t, int(v[16]) >> 16) for t, v in records.items()
                      if t >= CHARGE and int(v[16]) >> 16)[:24],
        mounted_ticks=len(mounted), first=mounted[0] if mounted else None,
        missing_active=[t for t, f in frames.items() if t not in records
                        and (not shell(f) or int(shell(f)[3]) & 4)][:12])
    require(not stats["missing_active"], f"Missing active VEHICLE at {stats['missing_active']}")
    first = stats["first"]
    end = mounted[-1] if mounted else 0
    off = report.get("dismount")
    previous = None
    phase_before = None
    resets = {u for u, a, b in report.get("shell_edges", []) if (a, b) == (12, 9)}
    for t, f in frames.items():
        entity, v = shell(f), records.get(t)
        require(not any(e.startswith("1,") for e in f["WORLD"][4:]), f"Exposed hero at {t}")
        if not v:  # Cinematic or inactive detached shell only.
            require(t < OPEN or (off and t > off and phase_before == 1),
                    f"Missing gameplay VEHICLE at {t}")
            continue
        last, phase = phase_before, int(v[3])
        phase_before = phase
        if not phase:
            require(last in (3, 0) or (last == 2 and off == t-1), f"Early release at {t}")
            continue
        require(v[:3] == ["19", "13", "18"], f"Wrong VEHICLE identity at {t}")
        xyz = tuple(map(float, v[7:10]))
        health = tuple(map(int, v[17:]))
        require(not int(v[16]) or int(v[16]) & 65535, f"Invalid animation frame at {t}")
        if START <= t <= (end or len(frames)):
            require(previous is None or t in resets or math.dist(previous, xyz) < 1.5,
                    f"Discontinuous shell approach at {t}")
            previous = xyz
        if phase == 1:
            require(last in (None, 0, 1),
                    f"Unexpected return to pre-mount at {t}")
            require(entity and int(entity[3]) & 4 and tuple(map(int, entity[4:6])) == health
                    and all(math.isclose(a, float(b), rel_tol=5.1e-6)
                            for a, b in zip(xyz, entity[6:9])), f"Wrong pre-mount shell at {t}")
            continue
        require(not any(e.startswith("19,") for e in f["WORLD"][4:])
                and xyz == pose(f)[0] and health == (int(f["WORLD"][0]), int(f["MAXHP"][0])),
                f"VEHICLE not installed as main or wrong HP at {t}")
        if phase == 3:
            require(last in (2, 3) and first and t > end and v[4:7] == ["0"]*3 and
                    any(u == end+1 and b == 12 for u, a, b in report.get("shell_edges", [])),
                    f"Unconfirmed crash at {t}")
            continue
        require(last in (1, 2) and v[4:7] == ["1", f["OWNERS"][0], "14"] and health[0] > 0
                and not any(map(int, f["SAMPLES"][2:]+f["KEYS"][1:4])),
                f"Wrong pilot, lease, HP or unstaged passenger at {t}")
    edge = report.get("mount_edge")
    require(first and first == report.get("board", -1)+1 and edge and end >= edge+RIDE
            and mounted == list(range(first, end+1)),
            "No sustained VEHICLE main change on the step following boarding")
    require(end == (off or len(frames)) or report.get("crash") == end+1,
            "Mounted timeline ended without a native return")
    require(records[first-1][3] == "1" and math.dist(pose(frames[first-1])[0],
            tuple(map(float, records[first-1][7:10]))) < 1.6, "No physical boarding contact")
    prior = hp(frames[first-1])
    require(tuple(map(int, records[first][17:])) == (prior[0], prior[4]),
            "Shell did not inherit pilot HP and max HP at boarding")
    require(math.dist(tuple(map(float, records[first-1][7:10])), pose(frames[first])[0]) < .5
            and all(math.dist(pose(frames[first])[0], pose(frames[t])[0]) < .5
                    for t in range(first, edge)), "Wrong main during boarding animation")
    points = [pose(frames[t])[0] for t in range(edge+1, end+1)]
    steps = [math.dist(a, b) for a, b in zip(points, points[1:])]
    stats.update(peak_step=max(steps), travel=sum(steps), moving=sum(d > .04 for d in steps))
    require(max(steps) < 1.5 and sum(d > .04 for d in steps[:RIDE-1]) >= RIDE//2
            and math.dist(points[0][:2], points[RIDE-1][:2]) > 2, "Stalled or discontinuous ride")


def landing(folder, frames, report):
    """Distinguish a live hero and loose shell from crash/placement or a stuck landing."""
    off = report.get("dismount")
    require(off, f"No normal 6 -> 7 dismount: {report.get('exit', 'missing trace')}")
    require(off+12 <= len(frames) and frames[off+1].get("VEHICLE") == ["0"]*19,
            "Missing next-step VEHICLE release")
    distances = []
    previous = pose(frames[off])[0]
    for t in range(off+1, off+13):
        hero, entity = pose(frames[t])[0], shell(frames[t])
        require(entity and math.dist(hero, previous) < 1.6, f"Missing shell or hero jump at {t}")
        loose = tuple(map(float, entity[6:9]))
        distances.append(math.dist(hero, loose))
        previous = hero
    require(distances[0] < 1.6 and max(distances) > .6, "Hero never separated from shell")
    # The host can refresh native clones after the landing floor check.
    # Owners and HP must survive; new native handles must then be stable.
    recovery = next((t for t in range(off+1, len(frames)+1)
                     if any(map(int, frames[t]["SAMPLES"][2:]))), None)
    report["guest_resume"] = recovery
    require(recovery and recovery+12 <= len(frames), "Stuck landing: no sustained guest recovery")
    for t in range(recovery+1, len(frames)+1):
        f = frames[t]
        require(all(map(int, f["SAMPLES"][2:])) and not any(map(int, f["KEYS"][1:4]))
                and ("VEHICLE" not in f or f["VEHICLE"][3] == "1"),
                f"Guests still staged or vehicle not released at {t}")
    movement, = folder.glob("*.movement.log")
    leases, steps = {}, set()
    for row in rows(movement):
        if row[0] != "MOVE1" or int(row[1]) < recovery+1:
            continue
        t, i, lease = map(int, row[1:4])
        require(i in (2, 3, 4) and row[4] == MAP and row[5] == row[7] == "0"
                and lease > 0 and leases.setdefault(i, lease) == lease,
                f"Guest input or lease instability after return at {t}")
        steps.add((t, i))
    require(len(set(leases.values())) == 3 and report.get("actor_leases", {}).get(1) not in leases.values()
            and all(
        (t, i) in steps for t in range(len(frames)-8, len(frames)) for i in (2, 3, 4)),
        "Missing restored guest steps")
    report["restored_leases"] = leases
    if "native" not in report["errors"]:
        report["exit"] = "normal dismount"


def party(folder, frames, report):
    owners = frames[1]["OWNERS"]
    require(len(set(owners)) == 4 and min(map(int, owners)) > 0, "Invalid owner leases")
    guests = pose(frames[START])[1:]
    limits = hp(frames[START])
    board = report.get("board", len(frames))
    report.update(owners=owners, guest_hp=limits[1:4], guest_max=limits[5:])
    for t, f in frames.items():
        h = hp(f)
        require(f["OWNERS"] == owners and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["WORLD"][3] == "0" and f["LIFE"] == ["0"]*5 and f["EGATE"] == ["0"]
                and f["SCENE"] == [str(int(t < OPEN))], f"Roster, life, world or scene at {t}")
        require(all(0 < h[i] <= h[i+4] and h[i] == limits[i] and h[i+4] == limits[i+4]
                    for i in (1, 2, 3)), f"Guest HP or limit changed at {t}")
        require(0 < h[0] <= h[4], f"Invalid pilot HP at {t}")
        if START <= t <= report.get("dismount", len(frames)):
            require(all(math.dist(a, b) <= .02 for a, b in zip(guests, pose(f)[1:])),
                    f"Guest drift at {t}")
    points = [pose(frames[t])[0] for t in range(START, min(board+1, len(frames))+1)]
    report.update(start=points[0], peak_step=max(math.dist(a, b) for a, b in zip(points, points[1:])),
                  eastward=max(p[0] for p in points)-points[0][0],
                  westward=points[0][0]-min(p[0] for p in points))
    travel = report["westward"] if report["approach"] == ROUTE else report["eastward"]
    require(math.dist(points[0], (42.98, -5.74, -15.25)) < .5 and travel > 8
            and report["peak_step"] < 1.6, "No continuous input approach from opening")
    # MOVE1 stops for staged clones. HEADING1 supplies the actual native
    # hero lease, independent of the relay's owner and connection numbers.
    trace, = folder.glob("*.trace")
    leases, reads = {}, [set() for _ in SEATS]
    for channel, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        for row in rows(trace.with_suffix(f".{channel}.log")):
            if row[0] != tag:
                continue
            t, seat, lease = map(int, row[1:4])
            if tag == "MOVE1" and board+1 < t <= report.get("dismount", len(frames)) and riding(frames[t]):
                raise ValueError(f"Staged clone still stepping at {t}")
            if not START <= t <= board or (tag == "HEADING1" and seat != 1):
                continue
            require(row[4] == MAP and lease > 0 and leases.setdefault(seat, lease) == lease,
                    f"Changed native P{seat} lease at {t}")
            if tag == "HEADING1":
                key, gen, seq, axis = map(int, row[5:9])
                require(gen == int(owners[0]) and axis == HEADING
                        and math.dist(tuple(map(float, row[9:])), (-1, 0)) < .001
                        and any(frames[u]["SAMPLES"][:2] == [str(gen), str(seq)]
                                and int(frames[u]["KEYS"][0]) == key
                                for u in (t-1, t, t+1) if u in frames),
                        f"Unbound P1 axis at {t}")
            else:
                require(seat in (2, 3, 4) and row[5] == row[7] == "0", "Guest IPT leak")
            reads[seat-1].add(t)
    counts = list(map(len, reads))
    report.update(actor_leases=leases, native_reads=counts)
    require(len(set(leases.values())) == 4 and counts[0] >= 12
            and min(counts[1:]) >= board-START-3, "Missing native leases or joystick reads")


def peer_check(path, seat, frames, commands):
    log = rows(path, socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    handshake = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"],
                     GENERATIONS=frames[1]["OWNERS"], LEVEL=["1", MAP])
    seen, sent, t = set(), {}, 1
    for kind, *fields in log:
        if kind == "INPUTT":
            seq, key, source, *axis = map(int, fields)
            require(seq == len(sent)+1 and source == t-1 and not seen
                    and key == commands[source][seat-1]
                    and axis == ([HEADING] if source and seat == 1 else []),
                    f"Wrong timed command at {source}")
            sent[seq] = key, source
        elif kind in handshake:
            require(t == 1 and fields == handshake.pop(kind), f"Invalid {kind}")
        elif kind != "NAME":
            require(t in frames and int(fields[0]) == t and kind not in seen,
                    f"Extra or stale {kind} at {t}")
            f = frames[t]
            expected = SHARED | {"ACTIVE", "SAMPLE"}
            if "VEHICLE" in f:
                expected.add("VEHICLE")
            require(kind in expected, f"Unexpected {kind} at {t}")
            if kind == "LIFE":
                life = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
                value = life_for_slot(life, seat).decode().split()[2:]
            elif kind == "ACTIVE":
                value = ["15"]
            elif kind == "SAMPLE":
                value = [f["SAMPLES"][2*seat-1]]
            else:
                value = f[kind]
            require(fields[1:] == value, f"Divergent {kind} at {t}")
            if kind == "VEHICLE":
                require("ACTIVE" in seen and "STATE" not in seen, f"Misordered VEHICLE at {t}")
            seen.add(kind)
            if kind == "WORLD":
                require(not handshake and seen == expected, f"Missing {sorted(expected-seen)} at {t}")
                t += 1
                seen.clear()
    require(not seen and t == len(frames)+1 and sent.get(1) == (0, 0)
            and [s for _, s in sent.values() if s] == list(range(3, len(frames), 3)),
            "Incomplete socket or heartbeat timeline")
    return sent


def delivery(folder, frames, sent, report):
    """Bind the final per-frame native poll to a committed timed send and echo."""
    received, committed = {}, {}
    owners = list(map(int, frames[1]["OWNERS"]))
    for kind, ns, seat, gen, seq, key, tick, ref, reason in rows(folder/"relay.input.log"):
        i, g, n, mask, t, ref = map(int, (seat, gen, seq, key, tick, ref))
        cid = i, n
        require(i in SEATS and g == owners[i-1], "Foreign relay lease")
        if kind == "RECV":
            require(cid not in received and sent[i][n] == (mask, ref) and ref <= t <= len(frames)
                    and (reason == "OK" or not ref and reason == "STALE"), f"Wrong RECV {cid}")
            received[cid] = t
        else:
            require(kind == "COMMIT", "Unknown input record")
            if ref:
                require(ref == g and reason == "OK" and received[cid] <= t and cid not in committed
                        and sent[i][n][0] == mask, f"Wrong COMMIT {cid}")
                committed[cid] = t
            else:
                require(not mask, "Unsigned relay input")
    pending, last, t = {}, [0]*4, 0
    first, moving = report["vehicle"]["first"], report["moving"]
    challenge = [0]*4
    for kind, ns, *fields in rows(folder/"native.input.log"):
        if kind == "POLL":
            i, seq, gen, key, age = map(int, fields[:5])
            require(i in SEATS and len(fields) == 7, "Bad native poll")
            pending[i] = (seq, gen, key, age, fields[5])
            continue
        t += 1
        require(kind == "FRAME" and fields == [str(t)] and t in frames, "Broken input clock")
        f = frames[t]
        for i in SEATS:
            gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
            key = int(f["KEYS"][i-1])
            require(not key or (i == 1 and t > START and seq), f"Unexplained input at {t}")
            if t < START and not seq:
                continue
            n, g, mask, age, status = pending[i]
            raw, source = sent[i][n]
            require(status == "OK" and 0 <= age < 15 and g == owners[i-1] and n >= last[i-1]
                    and committed[i, n] < t and 0 < t-source <= 9 and source and raw == mask,
                    f"Stale or foreign P{i} poll at {t}")
            last[i-1] = n
            if seq or i == 1 or t <= report.get("board", len(frames)):
                require((seq, gen, key) == (n, g, mask), f"Wrong P{i} sample at {t}")
            if (riding(f) and moving and moving+6 < t < moving+30
                    and mask == (LEFT, RIGHT, DOWN, UP)[i-1]):
                challenge[i-1] += 1
            if moving and moving+30 <= t < moving+RIDE:
                require(riding(f) and not mask, f"Missing mounted P{i} release")
        pending.clear()
    report["challenge_polls"] = challenge
    require(t == len(frames), "Short native input timeline")
    if first:
        require(min(challenge) >= 9 and moving and moving+RIDE-1 <= len(frames),
                "No sustained mounted pilot/guest input challenge and release")


def inspect(folder):
    folder = Path(folder)
    errors = {}
    report = dict(scope="direct Rodeo_10 P1 shell 19 mount", passed=False, errors=errors)

    def check(label, fn, *args):
        try:
            return fn(*args)
        except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
            errors[label] = str(exc)

    plan = check("route", lambda: json.loads((folder/"route.json").read_bytes()))
    frames = check("host", host_frames, folder)
    if not frames:
        return report
    approach = plan.get("approach", "r12") if isinstance(plan, dict) else None
    ride = plan.get("ride", "r12") if isinstance(plan, dict) else None
    if not (approach in ("r12", ROUTE) and ride in ("r12", "steer", "dismount")
            and plan.get("mode") == "direct" and plan.get("level") == MAP
            and plan.get("sna") == SHA and re.fullmatch("[0-9a-f]{64}", str(plan.get("host")))
            and type(plan.get("ticks")) is int and plan["ticks"] == len(frames)
            and START+CHASE+RIDE <= len(frames) <= 9000):
        errors.setdefault("route", "Wrong direct run, retail layout, host or budget")
    pilot = Approach(legacy=approach == "r12", ride=ride)
    commands = {0: IDLE}
    gaps = []
    for t, f in frames.items():
        if t % 3 == 0 and t < len(frames):
            commands[t] = pilot.command(t, f)
        entity = shell(f)
        if t >= START and entity:
            gaps.append((math.dist(pose(f)[0], tuple(map(float, entity[6:9]))), t))
    report.update(ticks=len(frames), approach=approach, ride=ride, retreat=pilot.retreat, close=pilot.close,
                  straight=pilot.straight, jump_off=pilot.jump_off,
                  jumps=pilot.jumps, moving=pilot.moving,
                  closest=min(gaps, default=None),
                  world_shell=changes((t, bool(shell(f))) for t, f in frames.items())[:24],
                  world_hero=changes((t, any(e.startswith("1,") for e in f["WORLD"][4:]))
                                     for t, f in frames.items())[:24],
                  hp=changes((t, hp(f)) for t, f in frames.items())[:24],
                  keys=changes((t, f["KEYS"][:4]) for t, f in frames.items())[:80])
    reads = set()
    check("native", native, folder, frames, report, reads)
    check("vehicle", vehicle, frames, report)
    check("party", party, folder, frames, report)
    sent = {i: check(f"p{i}", peer_check, folder/f"p{i}.log", i, frames, commands) for i in SEATS}
    if all(sent.values()):
        check("delivery", delivery, folder, frames, sent, report)
    if report.get("vehicle", {}).get("first"):
        check("steering", steering, frames, report, reads)
    if ride == "dismount" or "dismount" in report:
        check("landing", landing, folder, frames, report)
    report["passed"] = not errors
    return report


def audit(folder):
    result = inspect(folder)
    require(result["passed"], json.dumps(result["errors"]))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--dismount", action="store_true", help="Jump off after steering and require guest recovery")
    cli.add_argument("--diagnose", action="store_true", help="Print failures without a nonzero exit")
    args = cli.parse_args()
    if args.capture and (args.ticks is not None or args.dismount):
        cli.error("--ticks and --dismount apply only to --record")
    result = inspect(args.capture or record(2400 if args.ticks is None else args.ticks, args.dismount))
    print(json.dumps(result, indent=2))
    if not result["passed"] and not args.diagnose:
        raise SystemExit(1)
