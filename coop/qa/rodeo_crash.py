"""Direct Rodeo_10 shell 19 crash, team wipe and four-seat control recovery.

python -B -m qa.rodeo_crash --record --ticks 3900
python -B -m qa.rodeo_crash --capture PATH [--diagnose]

Only --record starts a private host. Use the west-retreat pilot and its r12
drive (one steering challenge, then coast). After the natural wipe, exercise
all four heroes on the same sockets after the new opening scene.
"""
import argparse
import asyncio
import hashlib
import json
import math
import os
from pathlib import Path
import re
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net.server import life_for_slot
from qa import rodeo_ride as ride
from qa.grapple_script import ROOT, require
from qa.rodeo_ride import MAP, OPEN, START, HEADING, IDLE
from qa.shell_flight import (PLACEMENT_DELAY, WIPE_FRAMES, SEATS, SHARED,
                             host_frames, hp, pose, rows)
from qa.shell_resume import SUBSCRIBE


TICKS = 3900
PULSE = (ride.DOWN, ride.UP, ride.LEFT, ride.RIGHT)
RELEASE = START + 42


def command(pilot, t, frame, base):
    if not base:
        return pilot.command(t, frame)
    return PULSE if START <= t-base < RELEASE and frame["SCENE"] == ["0"] else IDLE


async def stream(peer, folder, ticks):
    """Keep the original claim alive while WORLD stops for the new process."""
    pilot = ride.Approach(ride="r12")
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
        t = base = 0
        frame = {}
        while True:
            try:
                # Only time out between complete frames at startup or wipe.
                line = peer.reader.readline()
                raw = (await asyncio.wait_for(line, .2 if t else .05)
                       if t == base and not frame else await line)
            except asyncio.TimeoutError:
                await send(t)
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            if kind in ("LIFE", "SCENE", "STATE", "VEHICLE", "WORLD"):
                frame[kind] = fields
            if kind == "WORLD":
                t = int(number)
                if frame["LIFE"][0] == "15":
                    base = t
                if t % 3 == 0 and t < ticks:
                    await send(t, command(pilot, t, frame, base)[peer.slot-1])
                frame = {}


async def session(work, folder, ticks):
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
        tasks = [asyncio.create_task(stream(p, folder, ticks)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks+[server]:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record(ticks=TICKS):
    require(3600 <= ticks <= 4500, "Use 3600..4500 ticks")
    checkout = ROOT/"patched"
    game = Path(json.loads((checkout/"local.json").read_bytes())["gog"])
    sna = ride.layout(game.parent/"Data/World/Levels")
    exe = checkout/"build/Release/Rayman2.exe"
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    root = ROOT/"buildlogs/evidence"
    root.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="rodeo-crash-", dir=root))
    print("Evidence", folder, flush=True)
    plan = dict(mode="direct", level=MAP, ticks=ticks, sna=sna, host=digest,
                approach=ride.ROUTE, ride="r12")
    (folder/"route.json").write_text(json.dumps(plan))
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-rodeo-crash-") as tmp:
        env.update(OSO_PROFILE=str(Path(tmp)/"profile"), OSO_AI_WATCH="1,19,32",
                   OSO_INPUT_AUDIT=str(folder))
        with patch.dict(os.environ, env, clear=True):
            asyncio.run(asyncio.wait_for(session(Path(tmp), folder, ticks), 150+ticks/15))
    require(hashlib.sha256(exe.read_bytes()).hexdigest() == digest, "Host changed during probe")
    return folder


def visit(trace, base, life, report):
    """EDGE, AI, BOOL and LIFE are process-local. LEVEL bridges to the wire."""
    events = list(rows(trace))
    require([r for r in events if r[0] == "VISIT"] == [["VISIT", "1", MAP]]
            and not any("TEST" in r[0] or "TEST_EXIT" in r for r in events),
            "Forced or mixed visit")
    # Native frame numbers reset on a wipe. The scene token belongs to
    # the continuous relay clock and must not reuse the previous approval.
    require([r for r in events if r[0] == "APPLIED"] == [
        ["APPLIED", "1", "SCENE", "4", str(base+1)],
        ["APPLIED", str(OPEN), "END_SCENE", "4", str(base+1)]],
        "Missing or stale opening scene token")
    clock, v32 = 0, []
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            clock += 1
            require(r == ["LEVEL", str(base+clock), str(clock), MAP], "Broken native/wire clock")
        elif r[0] == "BOOL" and r[2].startswith(MAP+":19:") and r[3] == "32":
            v32.append(r)
    stop = base+clock
    report["visits"].append((base+1, stop))
    edges = []
    for r in events:
        if r[0] == "EDGE" and r[3] == "19":
            require(r[2:6] == [MAP, "19", "13", "18"] and 1 <= int(r[1]) <= clock,
                    "Wrong shell edge identity or clock")
            if r[6] == "0":
                edges.append((int(r[1]), *map(int, r[7:])))
    require(["EDGE", str(OPEN), MAP, "32", "22", "29", "0", "4", "2"] in events
            and (ride.CHARGE, 3, 5) in edges, "Missing opening handoff or charge")
    boundary = [r for r in events if r[0] == "BOUNDARY"]
    receipts = [r for r in life if r[0] == "DEATH" or (r[0] == "LIFE" and r[2] != "0")]
    swaps, calls, waits, ends = [], [], [], []
    joystick, rotate = set(), set()
    previous = 1
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t = int(local)
        require(level == MAP and previous <= t <= clock+1, "AI outside native visit")
        previous = t
        if node == "eProc_SetMainActor":
            swaps.append((t, actor, rule, value))
        if node.startswith("eProc_PlayerIsDead"):
            calls.append((t, actor, rule, node, value))
        if actor != "19":
            continue
        if rule == "1" and node == "eMetaAction_FrozenWait" and value == "-1":
            waits.append(t)
        if rule == "1" and node == "eCond_CheckActionEnd":
            ends.append((t, value))
        if rule == "2":
            require(not (node == "eCond_JustPressedBut" and value == "1"), "Jump during crash drive")
            if node == "eProc_ReadAnalogJoystick" and value == "-1":
                joystick.add(t)
            if node == "eProc_RotatePersoAroundZ" and value == "-1":
                rotate.add(t)
    if base:
        require(previous >= ride.CHARGE and not (boundary or receipts or swaps or calls or waits or v32)
                and not any(b in (18, 6, 12, 20) for _, a, b in edges)
                and all(1 <= int(r[1]) <= clock for r in life if r[0] == "LIFE"),
                "Unexpected second loss, mount or boundary")
        return stop, set()
    report.update(shell_edges=edges, set_main=swaps, death_calls=calls, life_events=receipts)
    boarding = [edge for edge in edges if edge[1:] in ((4, 18), (11, 18))]
    drives = [t for t, a, b in edges if (a, b) == (18, 6)]
    crashes = [t for t, a, b in edges if (a, b) == (6, 12)]
    require(len(boarding) == len(drives) == len(crashes) == 1,
            "Expected one shell 19 boarding, drive and mounted crash")
    board, drive, crash = boarding[0][0], drives[0], crashes[0]
    death = crash + PLACEMENT_DELAY
    report.update(board=board, mount_edge=drive, crash=crash, death=death, wipe=stop)
    require(any(ride.CHARGE < t <= board and (a, b) == (5, 11) for t, a, b in edges)
            and board < drive and drive+ride.RIDE < crash
            and edges[edges.index(boarding[0]):] ==
                [boarding[0], (drive, 18, 6), (crash, 6, 12), (crash, 12, 20)],
            "Missing exhausted shell boarding, ride or same-step 6 -> 12 -> 20")
    require(v32 == [["BOOL", str(board), MAP+":19:obus:MIC_Obus_Comple", "32", "0", "1", "0"]]
            and swaps == [(board, "19", "1", "-1"), (crash, "19", "1", "-1")]
            and (drive, "1") in ends and any(board < t < drive and v == "0" for t, v in ends),
            "Missing native rider, boarding animation or main handback")
    require(previous == death and waits == list(range(crash+1, death+1))
            and calls == [(death, "19", "1", "eProc_PlayerIsDeadWithPlacement", "-1")],
            "Wrong delayed shell placement callback")
    # DEATH precedes oso_life_tick's increment. The all-dead display then
    # freezes simulation for the remainder of the 90 published frames.
    require(receipts == [["DEATH", str(death-1), "15"], ["LIFE", str(death), "15", "0", "0", "0", "4"]]
            and all(1 <= int(r[1]) <= death and (int(r[1]) == death) == (r[2] == "15")
                    for r in life if r[0] == "LIFE"), "Wrong native party death or LIFE")
    require(stop == death+WIPE_FRAMES-1 and boundary == [["BOUNDARY", str(stop), "WIPE", MAP, "0"]],
            "Missing or mistimed WIPE")
    reads = joystick & rotate
    require(len(reads.intersection(range(drive+1, crash))) >= crash-drive-4,
            "Missing native joystick and rotation during drive")
    return stop, reads


def native(folder, frames, report):
    traces = sorted(folder.glob("*.trace"))
    life = {p: list(rows(p)) for p in folder.glob("*.life.log")}
    report["unowned"] = [(p.name, r[1:]) for p, journal in life.items()
                         for r in journal if r[0] == "UNOWNED"]
    require(not report["unowned"], "UNOWNED native death")
    require(len(traces) == 2, "Expected one wipe and a fresh Rodeo_10 process")
    require(set(life) == {p.with_suffix(".life.log") for p in traces}, "Unmatched native life journal")
    report["visits"] = []
    wipe, reads = visit(traces[0], 0, life[traces[0].with_suffix(".life.log")], report)
    require(wipe+RELEASE+15 <= len(frames), "No playable post-wipe visit and release")
    stop, _ = visit(traces[1], wipe, life[traces[1].with_suffix(".life.log")], report)
    require(stop == len(frames), "Short or overlapping visit")
    return traces, reads


def vehicle(frames, report):
    crash, wipe = report["crash"], report["wipe"]
    # Reuse the normal contact, inherited HP, staging, movement and main
    # checks only up to the crash. The next process starts on foot again.
    ride.vehicle({t: frames[t] for t in range(1, crash+1)}, report)
    require(frames[crash]["VEHICLE"][:7] == ["19", "13", "18", "3", "0", "0", "0"]
            and math.dist(pose(frames[crash-1])[0], pose(frames[crash])[0]) < 1.5,
            "Missing unoccupied shell 19 crash")
    point = report["crash_position"] = pose(frames[crash])[0]
    coast = report["mount_edge"] + ride.RIDE
    require(pose(frames[coast])[0][0]-point[0] > 1.5, "No westward coast into crash")
    for t in range(crash+1, len(frames)+1):
        f = frames[t]
        entity, v = ride.shell(f), f.get("VEHICLE")
        require(entity and not any(e.startswith("1,") for e in f["WORLD"][4:]),
                f"Missing shell 19 or exposed hero at {t}")
        xyz = tuple(map(float, entity[6:9]))
        if t <= wipe:
            require(v == ["0"]*19 and math.dist(xyz, point) < .05,
                    f"Missing next-step handback or displaced shell at {t}")
        elif not int(entity[3]) & 4:
            require(1 < t-wipe < OPEN and not v, f"Inactive gameplay shell at {t}")
        else:
            require(v and v[:7] == ["19", "13", "18", "1", "0", "0", "0"]
                    and v[17:] == entity[4:6] and all(math.isclose(a, float(b), rel_tol=5.1e-6)
                    for a, b in zip(xyz, v[7:10])), f"Wrong reinitialized VEHICLE at {t}")


def party(frames, report):
    wipe, death = report["wipe"], report["death"]
    owners, health = frames[1]["OWNERS"], hp(frames[1])
    require(len(set(owners)) == 4 and min(map(int, owners)) > 0, "Invalid owner leases")
    require(hp(frames[wipe+1]) == health, "Missing healthy restart")
    guests = pose(frames[START])[1:]
    for t, f in frames.items():
        local = t if t <= wipe else t-wipe
        dead = death <= t <= wipe
        h = hp(f)
        require(f["OWNERS"] == owners and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["WORLD"][3] == "0" and f["EGATE"] == ["0"]
                and f["SCENE"] == [str(t-local+1 if local < OPEN else 0)],
                f"Roster, world or scene at {t}")
        require(f["LIFE"] == ["15" if dead else "0", "0", "0", "0", "0"]
                and h[4:] == health[4:], f"Wrong team LIFE or HP limits at {t}")
        if dead:
            require(h[:4] == (0, 0, 0, 0) and not any(map(int, f["SAMPLES"]+f["KEYS"][:4])),
                    f"Alive or controlling during wipe at {t}")
        else:
            require(h[1:4] == health[1:4] and all(0 < h[i] <= h[i+4] for i in range(4)),
                    f"Unexpected HP loss at {t}")
        if START <= t < death:
            require(all(math.dist(a, b) <= .02 for a, b in zip(guests, pose(f)[1:])),
                    f"Guest moved while idle or staged at {t}")
    start = pose(frames[START])[0]
    require(math.dist(start, (42.98, -5.74, -15.25)) < .5
            and math.dist(start, pose(frames[wipe+START])[0]) < .5
            and start[0]-pose(frames[report["board"]])[0][0] > 8, "Missing opening or west approach")
    for base, stop in ((0, report["board"]), (wipe, len(frames))):
        for t in range(base+START+1, stop+1):
            require(all(math.dist(a, b) < 1.6 for a, b in zip(pose(frames[t-1]), pose(frames[t]))),
                    f"Discontinuous control at {t}")
    report["owners"] = owners


def actors(trace, frames, base, stop):
    """Native seat leases are process-local, unlike the relay's owners."""
    leases, steps = {}, [set() for _ in SEATS]
    for channel, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        for row in rows(trace.with_suffix(f".{channel}.log")):
            if row[0] != tag:
                continue
            t, seat, lease = map(int, row[1:4])
            if tag == "MOVE1" and not base:
                require(t <= stop+1, f"Staged guest still stepping at {t}")
            if not START <= t <= stop or tag == "HEADING1" and seat != 1:
                continue
            require(row[4] == MAP and lease > 0 and leases.setdefault(seat, lease) == lease,
                    f"Unstable P{seat} native lease at {t}")
            key = int(row[5])
            if tag == "HEADING1":
                require(int(row[8]) == HEADING and math.dist(tuple(map(float, row[9:])), (-1, 0)) < .001
                        and any(frames[u]["SAMPLES"][:2] == row[6:8] and int(frames[u]["KEYS"][0]) == key
                                for u in range(base+t-1, base+t+2) if u in frames),
                        f"Unbound P1 heading at {t}")
            else:
                require(seat in (2, 3, 4) and int(row[7]) == key and int(row[6]) & key == key
                        and any(int(frames[u]["KEYS"][seat-1]) == key
                                for u in range(base+t-1, base+t+2) if u in frames),
                        f"Wrong guest IPT at {t}")
            if not base or (START+9 <= t < RELEASE-3 and key == PULSE[seat-1]):
                steps[seat-1].add(t)
    counts = list(map(len, steps))
    require(len(set(leases.values())) == 4 and counts[0] >= 12
            and min(counts[1:]) >= (24 if base else stop-START-3), "Missing native seat control")
    return leases


def recovery(frames, report):
    base = report["wipe"]
    moved = []
    for i, mask in enumerate(PULSE):
        held = [t for t in range(1, len(frames)-base+1) if int(frames[base+t]["KEYS"][i])]
        require(held and START < held[0] <= START+9 and RELEASE <= held[-1] < RELEASE+9
                and held == list(range(held[0], held[-1]+1))
                and all(int(frames[base+t]["KEYS"][i]) == mask for t in held),
                f"Missing fresh P{i+1} direction and release")
        distance = math.dist(pose(frames[base+held[0]-1])[i][:2], pose(frames[base+held[-1]])[i][:2])
        require(distance > .5, f"P{i+1} did not move after restart")
        moved.append(distance)
    report["recovered_motion"] = moved


def peer_check(path, seat, frames, commands, wipe):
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
            expected = SHARED | {"ACTIVE", "SAMPLE"} | ({"VEHICLE"} & f.keys())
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
                require(not handshake and seen == expected, f"Incomplete frame at {t}")
                t += 1
                seen.clear()
    sources = [s for _, s in sent.values()]
    require(not seen and t == len(frames)+1 and sent.get(1) == (0, 0)
            and [s for s in sources if s and s != wipe] == [s for s in range(3, len(frames), 3) if s != wipe]
            and (wipe % 3 or wipe in sources), "Incomplete socket or heartbeat timeline")
    return sent


def delivery(folder, frames, sent, report):
    """A restart heartbeat can expire; no pre-wipe command may drive the new visit."""
    wipe, moving = report["wipe"], report["moving"]
    owners = list(map(int, frames[1]["OWNERS"]))
    received, committed = {}, {}
    for kind, ns, seat, lease, seq, key, tick, ref, status in rows(folder/"relay.input.log"):
        i, g, n, mask, t, ref = map(int, (seat, lease, seq, key, tick, ref))
        cid = i, n
        require(i in SEATS and g == owners[i-1], "Foreign relay lease")
        if kind == "RECV":
            require(cid not in received and sent[i][n] == (mask, ref) and ref <= t <= len(frames)
                    and (status == "OK" or status == "STALE" and ref in (0, wipe) and not mask),
                    f"Wrong RECV {cid}")
            received[cid] = t
        else:
            require(kind == "COMMIT", "Unknown input record")
            if ref:
                require(ref == g and status == "OK" and received[cid] <= t and cid not in committed
                        and sent[i][n][0] == mask, f"Wrong COMMIT {cid}")
                committed[cid] = t
            else:
                require(not mask, "Unsigned relay input")
    pending, last, challenge, t = {}, [0]*4, [0]*4, 0
    for kind, ns, *fields in rows(folder/"native.input.log"):
        if kind == "POLL":
            i, n, g, mask, age = map(int, fields[:5])
            require(i in SEATS and len(fields) == 7, "Bad native poll")
            pending[i] = n, g, mask, age, fields[5]
            continue
        t += 1
        require(kind == "FRAME" and fields == [str(t)] and t in frames, "Broken input clock")
        f = frames[t]
        base = wipe if t > wipe else 0
        for i in SEATS:
            gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
            key = int(f["KEYS"][i-1])
            if t-base < START or report["death"] <= t <= wipe:
                require(not key and (seq or not gen), f"Unexpected input at {t}")
                if not seq:
                    continue
            n, g, mask, age, status = pending[i]
            raw, source = sent[i][n]
            require(status == "OK" and 0 <= age < 15 and g == owners[i-1] and n >= last[i-1]
                    and committed[i, n] < t and 0 < t-source <= 9 and source > base and raw == mask,
                    f"Stale or foreign P{i} poll at {t}")
            last[i-1] = n
            staged = not base and t > report["board"] and i != 1
            require((seq, gen, key) == ((0, 0, 0) if staged else (n, g, mask)),
                    f"Wrong P{i} sample at {t}")
            if moving+6 < t < moving+30 and mask == (ride.LEFT, ride.RIGHT, ride.DOWN, ride.UP)[i-1]:
                challenge[i-1] += 1
            if moving+30 <= t < report["death"]:
                require(not mask, f"Non-neutral r12 coast at {t}")
        pending.clear()
    report["challenge_polls"] = challenge
    require(t == len(frames) and min(challenge) >= 9, "Short input clock or missing mounted challenge")


def inspect(folder):
    folder = Path(folder)
    errors = {}
    report = dict(scope="direct Rodeo_10 shell 19 crash and recovery", passed=False, errors=errors)

    def check(label, fn, *args):
        try:
            return fn(*args)
        except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
            errors[label] = str(exc)

    plan = check("route", lambda: json.loads((folder/"route.json").read_bytes()))
    frames = check("host", host_frames, folder)
    if not frames:
        return report
    report["ticks"] = len(frames)
    if not (isinstance(plan, dict) and plan.get("mode") == "direct" and plan.get("level") == MAP
            and plan.get("sna") == ride.SHA and re.fullmatch("[0-9a-f]{64}", str(plan.get("host")))
            and plan.get("approach") == ride.ROUTE and plan.get("ride") == "r12"
            and type(plan.get("ticks")) is int and plan["ticks"] == len(frames)
            and 3600 <= len(frames) <= 4500):
        errors.setdefault("route", "Wrong direct run, retail layout, host, drive or budget")
    result = check("native", native, folder, frames, report)
    if not result:
        return report
    traces, reads = result
    wipe = report["wipe"]
    pilot = ride.Approach(ride="r12")
    commands = {0: IDLE, wipe: IDLE}
    for t in range(3, len(frames), 3):
        commands[t] = command(pilot, t, frames[t], wipe if t > wipe else 0)
    report.update(moving=pilot.moving, retreat=pilot.retreat, close=pilot.close)
    check("vehicle", vehicle, frames, report)
    check("steering", ride.steering, frames, report, reads)
    check("party", party, frames, report)
    report["leases"] = check("approach", actors, traces[0], frames, 0, report["board"])
    report["restored_leases"] = check("restored", actors, traces[1], frames, wipe, len(frames)-wipe)
    check("recovery", recovery, frames, report)
    sent = {i: check(f"p{i}", peer_check, folder/f"p{i}.log", i, frames, commands, wipe) for i in SEATS}
    if all(sent.values()) and pilot.moving:
        check("delivery", delivery, folder, frames, sent, report)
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
    cli.add_argument("--diagnose", action="store_true", help="Report failures without a nonzero exit")
    args = cli.parse_args()
    if args.capture and args.ticks is not None:
        cli.error("--ticks applies only to --record")
    summary = inspect(args.capture or record(TICKS if args.ticks is None else args.ticks))
    print(json.dumps(summary, indent=2))
    if not summary["passed"] and not args.diagnose:
        raise SystemExit(1)
