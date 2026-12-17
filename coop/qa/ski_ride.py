"""Four claimed loopback seats, one native ski visit per intervention.

python -B -m qa.ski_ride --record [--smoke | --recovery] [--ticks N]
python -B -m qa.ski_ride --record --level Ski_10 --smoke
python -B -m qa.ski_ride --capture PATH [--diagnose]

Default: compare neutral, P1 left/right and a passenger-only challenge.
Smoke checks the installed VEHICLE and paired WORLD tow. Recovery extends neutral until a
natural handback and requires live guest steps after landing. Ski_10 is an
experimental approach to the collider gate. Only --record starts a host.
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
from qa import ski_profiles as ski
from qa.grapple_script import ROOT, read_level, require
from qa.learn30_route import steer
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows


PROFILES = {p.level: p for p in ski.PROFILES}
MAP = "Ski_60"
SUBSCRIBE = (b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\nEXTRA\n"
             b"KEYS\nHEALTH\nSCENES\nGATES\nVEHICLE\nHEADING\n")
HEADING = 16385  # camera down +Y; used only on foot in Ski_10
LEFT, RIGHT, JUMP, FIRE, PULL = 4, 8, 16, 32, 64
IDLE = (0, 0, 0, 0)
PULSES = {"neutral": IDLE, "left": (LEFT, 0, 0, 0), "right": (RIGHT, 0, 0, 0),
          "guests": (0, LEFT, LEFT | JUMP, LEFT | PULL)}
MODES = {"steer": tuple(PULSES), "smoke": ("neutral",), "recovery": ("neutral",)}
HOLD, RIDE = 15, 42
# These are WORLD family/model labels, not the personal names in the SNA.
SKIER = ["Rayman_ski", "MIC_NewRaymanSk"]
SERPENT = ["serpent_ski", "MIC_NewSerpentS"]


def entity(frame, uid):
    return next((e.split(",") for e in frame["WORLD"][4:] if e.startswith(f"{uid},")), None)


def xyz(actor):
    return tuple(map(float, actor[6:9]))


def active(actor, labels):
    # Match the guest view: active, not an Always clone or a tombstone.
    return actor and actor[1:3] == labels and int(actor[3]) & 0x15 == 4


class Approach:
    """Same feedback on each socket and in offline command replay."""

    def __init__(self, profile, arm):
        self.profile, self.arm = profile, arm
        self.installed = [*map(str, profile.skier[1:4]), "2"]
        self.pulse = None

    def command(self, t, frame):
        if not self.pulse and frame.get("VEHICLE", [])[:4] == self.installed:
            # First complete installed frame, plus a short idle lead.
            self.pulse = (t+5)//3*3
        if frame["SCENE"] != ["0"]:
            return IDLE, 0
        if self.pulse and self.pulse <= t < self.pulse+HOLD:
            return PULSES[self.arm], 0
        if self.pulse or self.profile.level == MAP or t < 12:
            return IDLE, 0
        skier = entity(frame, self.profile.skier[1])
        if active(skier, SKIER) and int(skier[4]):
            return IDLE, 0
        # Approach from the positive-Y bank, then face south and fire.
        # The collider, visibility and height tests remain the game's.
        snake = entity(frame, self.profile.serpent[1])
        if not snake:
            return IDLE, 0
        x, y, z = map(float, frame["STATE"][:3])
        a, b, c = xyz(snake)
        bank = a, b+7
        mask = steer((x, y), bank) if math.dist((x, y), bank) > 1 else 0
        if abs(x-a) < 3 and 3 < y-b < 14:
            if t % 36 < 9:
                mask |= FIRE
            if z <= c+1 and t % 72 < 15:
                mask |= JUMP
        return (mask, 0, 0, 0), HEADING


async def stream(peer, folder, ticks, profile, arm):
    pilot = Approach(profile, arm)
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE)

        async def send(t, keys=IDLE, heading=0):
            peer.seq += 1
            axis = f" {heading}" if heading and peer.slot == 1 else ""
            row = f"INPUTT {peer.seq} {keys[peer.slot-1]} {t}{axis}\n".encode()
            peer.writer.write(row)
            await peer.writer.drain()
            out.write(row)

        await send(0)
        started, frame = False, {}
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
                command = pilot.command(t, frame)
                if t % 3 == 0 and t < ticks:
                    await send(t, *command)
                frame = {}


async def session(work, folder, ticks, profile, arm, *, story=None, stream_fn=None):
    from net import host
    from net.client import Client

    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4,
                           level=profile.level, campaign=story, story=story is not None, trace_dir=folder, frames=ticks,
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
        run = stream_fn or stream
        tasks = [asyncio.create_task(run(p, folder, ticks, profile, arm)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks + [server]:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def layout(profile):
    base = ski.levels()
    ski.fixed_script(read_level(base, "Fix.sna"))
    data = ski.image(base, profile)
    ski.skier_script(data, profile)
    # Macro 9 reads the joystick in rule 2 of I2/I3, before I10.
    s = ski.Script(data, profile.skier, 14, 59, 15)
    at = s.macro(9, (s.rule(2, 2), 1), (s.rule(3, 2), 1))
    ski.check(data, at, (1, 2, 24), (2, 23, 0x1b4e54), (2, 4, 346))
    ski.check(data, at+26*8, (2, 1, 7), (3, 9, 12), (3, 13, 0))
    # After copying the hero position, I11 and I14 move the skier down 40.
    for at, depth in ((s.rule(11, 2)+62*8, 1), (s.rule(14)+66*8, 2)):
        ski.check(data, at, (depth, 4, 200), (depth+1, 0, 11), (depth+1, 2, 16),
                  (depth+2, 9, 0), (depth+2, 16, 0), (depth+3, 13, 0),
                  (depth+3, 13, 0), (depth+3, 13, 0xc2200000))


def record(ticks=None, level=MAP, mode="steer"):
    profile = PROFILES[level]
    if ticks is None:
        ticks = (96 if mode != "recovery" else 900) + (1800 if level == "Ski_10" else 0)
    require(48 <= ticks <= 9000 and mode in MODES, "Use 48..9000 ticks and a known mode")
    layout(profile)
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="ski-ride-", dir=base))
    print("Evidence", folder, flush=True)
    plan = dict(mode="direct", level=level, test=mode, ticks=ticks, sna=profile.digest, host=digest)
    (folder/"route.json").write_text(json.dumps(plan))
    for arm in MODES[mode]:
        require(hashlib.sha256(exe.read_bytes()).hexdigest() == digest, "Host changed")
        logs = folder/arm
        logs.mkdir()
        env = {k: v for k, v in os.environ.items()
               if not k.startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
        with tempfile.TemporaryDirectory(prefix="oso-ski-") as tmp:
            env.update(OSO_PROFILE=str(Path(tmp)/"profile"), OSO_INPUT_AUDIT=str(logs),
                       OSO_AI_WATCH=f"1,{profile.serpent[1]},{profile.skier[1]}")
            with patch.dict(os.environ, env, clear=True):
                run = session(Path(tmp), logs, ticks, profile, arm)
                asyncio.run(asyncio.wait_for(run, 120+ticks/15))
    return folder


def peer_check(path, seat, level, frames, commands, *, ballots=None, heading_seat=1):
    log = rows(path, socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    handshake = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"],
                     GENERATIONS=frames[1]["OWNERS"], LEVEL=["1", level])
    common = SHARED | {"ACTIVE", "SAMPLE"}
    seen, sent, t = set(), {}, 1
    for kind, *fields in log:
        if kind == "INPUTT":
            seq, key, source, *axis = map(int, fields)
            keys, heading = commands[source]
            require(seq == len(sent)+1 and source == t-1 and not seen
                    and key == keys[seat-1] and axis == ([heading] if seat == heading_seat and heading else []),
                    f"Wrong timed command at {source}")
            sent[seq] = key, source
        elif ballots is not None and kind in ("VOTE", "SKIP"):
            require(not seen and 0 < int(fields[0]) == t-1 and len(fields) == (4 if kind == "VOTE" else 2),
                    f"Unpaired P{seat} {kind}")
            ballots.append((kind, *map(int, fields)))
        elif kind in handshake:
            require(t == 1 and fields == handshake.pop(kind), f"Invalid {kind}")
        elif kind != "NAME":
            require(t in frames and int(fields[0]) == t and kind not in seen,
                    f"Extra or stale {kind} at {t}")
            f = frames[t]
            expected = common | {"VEHICLE"} if "VEHICLE" in f else common
            require(kind in expected, f"Unexpected {kind} at {t}")
            if kind == "VEHICLE":
                require("ACTIVE" in seen and "STATE" not in seen, f"Misordered VEHICLE at {t}")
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
            seen.add(kind)
            if kind == "WORLD":
                require(not handshake and seen == expected, f"Missing {sorted(expected-seen)} at {t}")
                if ballots is not None and seat == 2:
                    # The Story observer samples the relay's atomic identities
                    # and socket generations immediately after this WORLD.
                    owners = f["OWNERS"]
                    require(next(log, None) == ["LEASE", str(t), *owners] and
                            next(log, None) == ["DRIVERS", str(t), "15", *owners, *owners],
                            f"Unbound Story driver at {t}")
                t += 1
                seen.clear()
    require(not seen and t == len(frames)+1 and sent.get(1) == (0, 0)
            and [s for _, s in sent.values() if s] == list(range(3, len(frames), 3)),
            "Incomplete socket or heartbeat timeline")
    return sent


def delivery(folder, frames, sent, report, arm):
    """Link signed sends to the last native poll, including suppressed guests."""
    owners = list(map(int, frames[1]["OWNERS"]))
    received, committed = {}, {}
    for kind, ns, seat, gen, seq, key, tick, ref, reason in rows(folder/"relay.input.log"):
        i, g, n, mask, t, ref = map(int, (seat, gen, seq, key, tick, ref))
        cid = i, n
        require(i in SEATS and g == owners[i-1], f"Foreign relay lease {cid}")
        if kind == "RECV":
            require(cid not in received and sent[i].get(n) == (mask, ref) and ref <= t <= len(frames)
                    and (reason == "OK" or not ref and reason == "STALE"), f"Wrong RECV {cid}")
            received[cid] = t
        elif kind == "COMMIT" and ref:
            require(ref == g and reason == "OK" and received.get(cid, t+1) <= t
                    and cid not in committed and sent[i][n][0] == mask, f"Wrong COMMIT {cid}")
            committed[cid] = t
        else:
            require(kind == "COMMIT" and not mask, "Unsigned or unknown relay command")

    pulse = report["pulse"]
    pending, last, t = {}, [0]*4, 0
    polls = {}
    for kind, ns, *fields in rows(folder/"native.input.log"):
        if kind == "POLL":
            i, n, g, mask, age = map(int, fields[:5])
            require(i in SEATS and len(fields) == 7, "Bad native poll")
            pending[i] = n, g, mask, age, fields[5]
            continue
        t += 1
        require(kind == "FRAME" and fields == [str(t)] and t in frames, "Broken native input clock")
        f = frames[t]
        keys = []
        for i in SEATS:
            gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
            key = int(f["KEYS"][i-1])
            require(not key or (i == 1 and seq), f"Untrusted P{i} keys at {t}")
            # The first heartbeat has source 0. Only signed commands after
            # completed WORLD frames count, even for an idle comparison.
            mounted = pulse and pulse <= t <= report.get("return", len(frames))
            if not seq and not mounted and not (pulse and i == 1 and t >= pulse):
                continue
            n, g, mask, age, status = pending.get(i, (0, 0, 0, 0, "missing"))
            raw, source = sent[i].get(n, (None, 0))
            require(status == "OK" and 0 <= age < 15 and g == owners[i-1] and n >= last[i-1]
                    and committed.get((i, n), t) < t and source and 0 < t-source <= 9 and raw == mask,
                    f"Unbound P{i} poll at {t}: {pending.get(i)} source={source}")
            last[i-1] = n
            if seq or i == 1:
                require((seq, gen, key) == (n, g, mask), f"Wrong applied P{i} sample at {t}")
            keys.append(mask)
        if len(keys) == 4:
            polls[t] = tuple(keys)
        pending.clear()
    require(t == len(frames), "Short native input timeline")
    require(pulse and pulse+HOLD+9 <= t, "No complete mounted challenge window")
    window = range(pulse, pulse+HOLD+10)
    report["mailboxes"] = changes((u, polls[u]) for u in window)
    held = [u for u in window if polls[u] == PULSES[arm]]
    if arm == "neutral":
        require(len(held) == len(window), "Non-neutral control")
        held = list(range(pulse+1, pulse+HOLD+1))
    else:
        require(len(held) >= 9 and pulse < held[0] <= pulse+6
                and pulse+HOLD <= held[-1] < pulse+HOLD+6
                and held == list(range(held[0], held[-1]+1))
                and all(polls[u] == IDLE for u in window if u == pulse or u >= pulse+HOLD+6),
                f"Missing sustained {arm} challenge or release")
    report["held"] = held[0], held[-1]


def native(folder, profile, frames, report, reads):
    traces = sorted(folder.glob("*.trace"))
    report["visits"] = [p.name for p in traces]
    require(traces, "No native trace")
    trace = traces[0]
    level = profile.level
    skier, serpent = profile.skier[1], profile.serpent[1]
    ids = {1: (0, 0), skier: profile.skier[2:4], serpent: profile.serpent[2:4]}
    events = list(rows(trace))
    edges = []
    for r in events:
        if r[0] != "EDGE" or int(r[3]) not in ids:
            continue
        t, uid, family, model, reflex, a, b = map(int, [r[1], *r[3:]])
        require(r[2] == level and ids[uid] == (family, model) and reflex in (0, 1)
                and (edges[-1][0] if edges else 1) <= t <= len(frames)+1, f"Wrong native edge {r}")
        edges.append((t, uid, reflex, a, b))
    snake = [(t, a, b) for t, i, r, a, b in edges if i == serpent and not r]
    ski_edges = [(t, a, b) for t, i, r, a, b in edges if i == skier and not r]
    hero = [(t, r, a, b) for t, i, r, a, b in edges if i == 1]
    report.update(serpent_edges=snake[:30], skier_edges=ski_edges[:40], hero_edges=hero[-24:])
    swaps, gate, deaths, ai = [], [], [], set()
    positioning = []
    last = 1
    for name, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t, i = int(local), int(actor)
        require(name == level and last <= t <= len(frames)+1, "AI outside visit or reordered")
        last = t
        if i == skier:
            ai.add(t)
            if rule == "2" and node == "eProc_ReadAnalogJoystick" and value == "-1":
                reads.add(t)
        if i == serpent and node in ("eCond_HitByCollider", "eCond_SeePerso") and value == "1":
            gate.append((t, node))
        if node == "eProc_SetMainActor":
            require(value == "-1", "Invalid SetMainActor procedure")
            swaps.append((t, i, int(rule)))
        if (node == "eProc_FixePositionPerso" and value == "-1" and swaps
                and (t, i, int(rule)) == swaps[-1]):
            positioning.append(t)
        if node.startswith("eProc_PlayerIsDead"):
            deaths.append((t, i, node))
    life = [r for r in rows(trace.with_suffix(".life.log")) if r[0] in ("DEATH", "UNOWNED")]
    report.update(set_main=swaps, swap_positioning=positioning, joystick_ticks=len(reads),
                  first_reads=sorted(reads)[:24],
                  gate_hits=gate[-20:], life_events=life[:12], death_calls=deaths[:12])
    starts = [(t, a) for t, a, b in snake if b == 2]
    launches = [t for t, a, b in snake if (a, b) == (2, 4)]
    boards = [t for t, a, b in ski_edges if (a, b) == (1, 2)]
    if starts:
        report["start"] = starts[0][0]
    if boards:
        report["board"] = boards[0]
    if len(swaps) >= 2:
        report["return"] = swaps[1][0]
    for label in ("board", "return"):
        if label in report:
            report[label+"_frames"] = [
                dict(t=t, main=pose(frames[t])[0], skier=entity(frames[t], skier),
                     serpent=entity(frames[t], serpent), vehicle=frames[t].get("VEHICLE"),
                     samples=frames[t]["SAMPLES"])
                for t in (report[label], report[label]+1) if t in frames]
    require(len(traces) == 1 and [r for r in events if r[0] == "VISIT"] == [["VISIT", "1", level]]
            and not any("TEST" in r[0] or r[0] == "BOUNDARY" for r in events),
            "Mixed, forced or interrupted visit")
    clock = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(len(clock) == len(frames) and all(r == ["LEVEL", str(t), str(t), level]
            for t, r in enumerate(clock, 1)), "Broken native/wire clock")
    require(len(starts) == 1 and len(launches) == 1 and len(boards) == 1,
            "Missing unique serpent start -> I2 -> I4 or skier I1 -> I2")
    (start, source), launch, board = starts[0], launches[0], boards[0]
    report["launch"] = launch
    if source == 3:
        require((start, "eCond_HitByCollider") in gate and (start, "eCond_SeePerso") in gate,
                "Uncorroborated serpent collider/visibility gate")
    else:
        require(level == MAP and source == 1 and start == 1, "Invalid serpent auto-start")
    require(0 <= launch-start <= 1 and 0 <= board-launch <= 1
            and snake.index((start, source, 2)) < snake.index((launch, 2, 4))
            and edges.index((launch, serpent, 0, 2, 4)) < edges.index((board, skier, 0, 1, 2))
            and swaps[:1] == [(board, skier, 1)], "Wrong launch or SetMainActor(Me) timing/caller")
    end = report.get("return", len(frames)+1)
    require(any(launch <= t <= board and (r, a, b) == (0, 10, 11) for t, r, a, b in hero)
            and all(next((b for t, r, _, b in reversed(hero) if r == kind and t <= board), None) == dest
                    for kind, dest in ((0, 11), (1, 2)))
            and not any(board < t < end for t, *_ in hero), "Missing or interrupted Rayman I11/R2 hold")
    require(len(ski_edges) >= 3 and ski_edges[0] == (board, 1, 2)
            and ski_edges[1][1:] == (2, 3) and ski_edges[2][1:] == (3, 10)
            and board < ski_edges[1][0] < ski_edges[2][0] < end
            and all(b == c for (_, _, b), (_, c, _) in zip(ski_edges, ski_edges[1:]))
            and not any(t <= board+RIDE and b not in (2, 3, 4, 5, 6, 7, 8, 10)
                        for t, _, b in ski_edges),
            "Missing or disconnected skier I2 -> I3 -> I10")
    require(end > board+RIDE and len(ai.intersection(range(board+1, board+RIDE+1))) >= RIDE-2,
            "Short or interrupted skier AI")
    if len(swaps) > 1:
        state = next(b for t, _, b in reversed(ski_edges) if t <= end)
        report["return_behavior"] = state
        require(len(swaps) == 2 and state in (9, 11, 14)
                and swaps[1] == (end, skier, 2 if state == 11 else 1)
                and positioning.count(end) == (1 if state == 9 else 2)
                and any(end <= t <= end+1 and (r, a, b) == (0, 11, 10) for t, r, a, b in hero),
                "Unproven native I9/I11/I14 handback to Rayman")
    require(not deaths and not life, f"Life interrupted: {life[:3]} {deaths[:3]}")


def vehicle(frames, profile, report):
    """Audit the installed main against both swap edges, independent of input."""
    records = {t: f["VEHICLE"] for t, f in frames.items() if "VEHICLE" in f}
    mounted = [t for t, v in records.items() if v[3] == "2"]
    stats = report["vehicle"] = dict(
        headers=changes((t, v[:7]) for t, v in records.items())[:20],
        skier_hp=changes((t, v[17:]) for t, v in records.items() if v[3] == "2")[:20],
        first=mounted[0] if mounted else None, last=mounted[-1] if mounted else None,
        mounted_ticks=len(mounted))
    start, board, off = report.get("start"), report.get("board"), report.get("return")
    require(start in frames and board in frames and board+1 in frames,
            "Missing native start or installed frame after skier swap")
    owner = frames[start]["OWNERS"][0]
    header = [*map(str, profile.skier[1:4]), "2", "1", owner, "14"]
    adult = stats["adult_hp"] = (frames[start]["WORLD"][0], frames[start]["MAXHP"][0])
    for t, f in frames.items():
        v = records.get(t)
        # WORLD/MAXHP follow the adult, even if the skier has no HP pool.
        if t >= start:
            require((f["WORLD"][0], f["MAXHP"][0]) == adult, f"Adult HP or limit changed at {t}")
        if t < start or (off and t > off):
            require(v == ["0"]*19, f"Missing phase 0 with adult main at {t}")
            continue
        if t <= board:
            # START, QUEUED and PENDING do not publish an installed actor.
            require(v is None, f"Premature VEHICLE at {t}")
            continue
        require(v and v[:7] == header and f["OWNERS"][0] == owner and int(owner),
                f"Expected VEHICLE {header} at {t}, got {v and v[:7]}")
        require(tuple(map(float, v[7:10])) == pose(f)[0], f"VEHICLE disagrees with STATE at {t}")
        require(active(entity(f, profile.serpent[1]), SERPENT)
                and not entity(f, profile.skier[1]) and not entity(f, 1),
                f"Missing active paired serpent or duplicate main in WORLD at {t}")
    if off:
        require(off+1 in frames, "No phase 0 after queued return")
        stats["release"] = off+1


def ride(frames, profile, report):
    board = report.get("board")
    require(board and board+RIDE <= len(frames), "No sustained post-swap window")
    end = report.get("return", len(frames))
    for t in range(report["start"], board+1):
        f = frames[t]
        snake = entity(f, profile.serpent[1])
        require(active(snake, SERPENT) and not entity(f, 1),
                f"Wrong serpent or exposed hero during launch at {t}")
        if t >= report["launch"]:
            skier = entity(f, profile.skier[1])
            require(active(skier, SKIER),
                    f"Missing active linked skier during launch at {t}")
    queued = entity(frames[board], profile.skier[1])
    require(math.dist(xyz(queued), pose(frames[board])[0]) < 1.5,
            "No active skier at the boarding position")
    require(report["pulse"] and board < report["pulse"] <= board+6,
            "No next-frame switch after queued main")
    points = [xyz(queued)]
    tow = []
    for t in range(board+1, end+1):
        f = frames[t]
        snake = entity(f, profile.serpent[1])
        require(not entity(f, profile.skier[1]) and not entity(f, 1),
                f"Skier still in WORLD or exposed fixed hero at {t}")
        points.append(pose(f)[0])
        if t <= board+RIDE:
            require(active(snake, SERPENT),
                    f"Missing active serpent at {t}")
            tow.append(xyz(snake))
    steps = [math.dist(a, b) for a, b in zip(points, points[1:])]
    gaps = [math.dist(a, b) for a, b in zip(points[1:], tow)]
    report.update(peak_step=max(steps), travel=sum(steps), tow_gap=[min(gaps), max(gaps)],
                  tow_travel=math.dist(tow[0], tow[-1]))
    moving = steps[:-1] if "return" in report else steps
    require(max(moving) < 1.5 and sum(s > .04 for s in steps[:RIDE]) >= RIDE//2
            and math.dist(points[1][:2], points[RIDE][:2]) > 3
            and report["tow_travel"] > 3 and 1 < min(gaps) <= max(gaps) < 30,
            "Discontinuous switch, stalled skier or detached tow")


def party(folder, frames, profile, report, recovery):
    owners = frames[1]["OWNERS"]
    require(len(set(owners)) == 4 and min(map(int, owners)) > 0, "Invalid owner leases")
    start = report.get("start")
    off = report.get("return")
    require(start in frames, "No staged party start")
    health = hp(frames[start])
    guests = pose(frames[start])[1:]
    resume = next((t for t, f in frames.items() if off and t > off
                   and any(map(int, f["SAMPLES"][2:]))), None)
    report.update(guest_resume=resume, staged_positions=guests)
    for t, f in frames.items():
        h = hp(f)
        require(f["OWNERS"] == owners and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["WORLD"][3] == "0" and f["LIFE"] == ["0"]*5 and f["EGATE"] == ["0"]
                and (t < start or f["SCENE"] == ["0"]), f"Roster, world, life or scene at {t}")
        require(0 < h[0] <= h[4] and all(0 < h[i] <= h[i+4] and h[i] == health[i]
                and h[i+4] == health[i+4] for i in (1, 2, 3)), f"Invalid rider or guest HP at {t}")
        require(not any(map(int, f["KEYS"][1:4])), f"Guest keys leaked at {t}")
        if start < t and (not resume or t < resume):
            require(not any(map(int, f["SAMPLES"][2:])) and all(
                    math.dist(a, b) <= .02 for a, b in zip(guests, pose(f)[1:])),
                    f"Staged guest applied input or drifted at {t}")
    movement, = folder.glob("*.trace")
    movement = movement.with_suffix(".movement.log")
    leases, steps = {}, set()
    # A tick-one auto-start can suppress every clone before the file opens.
    for row in rows(movement) if movement.exists() else ():
        if row[0] != "MOVE1":
            continue
        t, seat, lease = map(int, row[1:4])
        require(seat in (2, 3, 4) and row[4] == profile.level and row[5] == row[7] == "0",
                f"Unexpected guest step at {t}")
        require(t <= start or (resume and t >= resume), f"Staged clone still stepping at {t}")
        if resume and t > resume:
            require(lease > 0 and leases.setdefault(seat, lease) == lease, f"Unstable P{seat} lease at {t}")
            steps.add((t, seat))
    if not recovery and not off:
        return
    require(off and off+1 in frames, "No native return before budget")
    x, y, z = pose(frames[off])[0]
    if report.get("return_behavior") in (11, 14):
        z += 40
    require(math.dist(pose(frames[off-1])[0], (x, y, z)) < 1.5
            and math.dist((x, y, z), pose(frames[off+1])[0]) < 1.5
            and not entity(frames[off+1], 1), "Wrong next-step Rayman handback position")
    require(resume and off+12 <= resume <= len(frames)-12, "Early or stuck landing: need 12 stable steps")
    require(all(next((b for t, r, _, b in reversed(report["hero_edges"]) if r == kind and t < resume),
                     None) == dest for kind, dest in ((0, 2), (1, 4)))
            and not any(resume-12 < t < resume for t, *_ in report["hero_edges"]),
            "No sustained grounded Rayman I2/R4")
    floor = pose(frames[resume-12])[0]
    require(all(math.dist(pose(frames[t])[0], floor) <= .051 and hp(frames[t])[0] == hp(frames[resume-12])[0]
                for t in range(resume-11, resume)),
            "Unstable landing before guest release")
    report["restored_leases"] = leases
    require(len(set(leases.values())) == 3 and all(all(map(int, frames[t]["SAMPLES"][2:]))
            and all((t, i) in steps for i in (2, 3, 4)) for t in range(resume+1, len(frames)+1)),
            "Missing sustained guest samples or native steps after return")


def compare(reference, trial, baseline, report):
    """Signed cross-track relative to the neutral tow, not distance from spawn."""
    first, last = report["held"]
    # Ski_10's real-input approach need not take the same number of ticks.
    offset = baseline["board"]-report["board"]
    x, y, _ = pose(reference[first-1+offset])[0]
    u, v, _ = pose(reference[last+offset])[0]
    length = math.hypot(u-x, v-y)
    require(length > .5, "No neutral horizontal course")
    lateral, gaps = [], []
    for t in range(report["board"], last+7):
        a, b, c = pose(reference[t+offset])[0]
        d, e, f = pose(trial[t])[0]
        gaps.append(math.dist((a, b, c), (d, e, f)))
        if first <= t <= last:
            lateral.append(((u-x)*(e-b)-(v-y)*(d-a))/length)
    steps = [b-a for a, b in zip([0]+lateral, lateral)]
    report.update(pre_gap=max(gaps[:first-report["board"]]), max_gap=max(gaps),
                  cross_track=lateral[-1], response=sum(abs(d) > .035 for d in lateral),
                  turn_steps=sum(abs(d) > .002 and d*lateral[-1] > 0 for d in steps))
    require(report["pre_gap"] < .03, "Diverged before input")
    if report["arm"] == "guests":
        require(report["max_gap"] < .05, "Passenger input changed the skier path")
    else:
        require(abs(lateral[-1]) > .08 and report["response"] >= 4 and report["turn_steps"] >= 5,
                "No sustained lateral response")


def inspect(folder):
    folder = Path(folder)
    errors, reports, arms = {}, {}, {}
    result = dict(passed=False, errors=errors, arms=reports)

    def check(label, fn, *args):
        try:
            return fn(*args)
        except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
            errors[label] = str(exc)

    plan = check("route", lambda: json.loads((folder/"route.json").read_bytes()))
    if not (isinstance(plan, dict) and plan.get("mode") == "direct"
            and str(plan.get("level")) in PROFILES and str(plan.get("test")) in MODES
            and plan.get("sna") == PROFILES[plan["level"]].digest
            and re.fullmatch("[0-9a-f]{64}", str(plan.get("host")))
            and type(plan.get("ticks")) is int and 48 <= plan["ticks"] <= 9000):
        errors.setdefault("route", "Invalid direct run, retail profile, host or budget")
        return result
    level, mode = plan["level"], plan["test"]
    profile = PROFILES[level]
    result.update(level=level, test=mode)
    for name in MODES[mode]:
        path = folder/name
        report = reports[name] = dict(arm=name)
        frames = check(name+"/host", host_frames, path)
        if not frames:
            continue
        arms[name] = frames
        if len(frames) != plan["ticks"]:
            errors[name+"/budget"] = f"Expected {plan['ticks']} frames, found {len(frames)}"
        pilot = Approach(profile, name)
        commands, gaps, actors = {0: (IDLE, 0)}, [], []
        for t, f in frames.items():
            command = pilot.command(t, f)
            if t % 3 == 0 and t < len(frames):
                commands[t] = command
            s, k = entity(f, profile.serpent[1]), entity(f, profile.skier[1])
            if s and not pilot.pulse:
                gaps.append((math.dist(pose(f)[0], xyz(s)), t, pose(f)[0], xyz(s)))
            actors.append((t, [a[1:6] if a else None for a in (s, k, entity(f, 1))]))
        report.update(ticks=len(frames), pulse=pilot.pulse, closest=min(gaps, default=None),
                      actors=changes(actors)[:24], first=pose(frames[1])[0], last=pose(frames[len(frames)])[0],
                      owners=changes((t, f["OWNERS"]) for t, f in frames.items())[:12],
                      hp=changes((t, hp(f)) for t, f in frames.items())[:20],
                      life=changes((t, f["LIFE"][0]) for t, f in frames.items())[:12],
                      keys=changes((t, f["KEYS"][:4]) for t, f in frames.items())[:40])
        reads = set()
        check(name+"/native", native, path, profile, frames, report, reads)
        check(name+"/vehicle", vehicle, frames, profile, report)
        check(name+"/ride", ride, frames, profile, report)
        check(name+"/party", party, path, frames, profile, report, mode == "recovery")
        sent = {i: check(f"{name}/p{i}", peer_check, path/f"p{i}.log", i, level, frames, commands)
                for i in SEATS}
        if all(sent.values()):
            check(name+"/delivery", delivery, path, frames, sent, report, name)
        if "held" in report:
            first, last = report["held"]
            count = report["held_reads"] = len(reads.intersection(range(first, last+1)))
            if count < last-first-1:
                errors[name+"/joystick"] = f"Only {count} skier rule 2 joystick reads during pulse"
            if name != "neutral" and "neutral" in arms:
                check(name+"/compare", compare, arms["neutral"], frames, reports["neutral"], report)
    if mode == "steer" and reports["left"].get("cross_track", 0)*reports["right"].get("cross_track", 0) >= 0:
        errors["steering"] = "Missing opposing pilot responses against neutral"
    result["passed"] = not errors
    return result


def audit(folder):
    result = inspect(folder)
    require(result["passed"], json.dumps(result["errors"]))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = cli.add_mutually_exclusive_group(required=True)
    source.add_argument("--record", action="store_true")
    source.add_argument("--capture", type=Path)
    cli.add_argument("--level", choices=PROFILES)
    cli.add_argument("--ticks", type=int)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--smoke", action="store_true")
    mode.add_argument("--recovery", action="store_true")
    cli.add_argument("--diagnose", action="store_true", help="Print failures without a nonzero exit")
    args = cli.parse_args()
    if args.capture and (args.level or args.ticks is not None or args.smoke or args.recovery):
        cli.error("Level, budget and test selection apply only to --record")
    test = "smoke" if args.smoke else "recovery" if args.recovery else "steer"
    result = inspect(args.capture or record(args.ticks, args.level or MAP, test))
    print(json.dumps(result, indent=2))
    if not result["passed"] and not args.diagnose:
        raise SystemExit(1)
