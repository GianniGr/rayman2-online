"""Direct Astro_10 diagnostic. Run from the kit with python -B -m qa.shell_flight.

--record [--ticks 720] [--guests]    New private host for each intervention.
--capture PATH [--diagnose]          Offline only; re-read journals, not a verdict.

Strict credit requires the native P1 flight and matching VEHICLE -> STATE ->
WORLD frames on all four sockets. Optional guest-only arms test whether
another socket can steer P1. Only a controller transfer and destination
readback count as an exit. A finite budget is not an exit or a death.
For a natural Astro crash, follow the shell's handback, delayed placement
callback, team wipe and fresh mount on the same four sockets.
"""
import argparse
import asyncio
from collections import Counter
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net.protocol import frame_key
from qa.grapple_script import ROOT, matches, read_level, require


MAP = "Astro_10"
SNA = "Astro_10/Astro_10.sna"
SHA = "992470c3228f6532c720b5288c46824652a67c9c3420ff350c632437e429473a"
SHELL = "14,obus,MIC_Obus_Comple,"
HERO = "1,rayman,YLT_RaymanModel,"
SEATS = range(1, 5)
SHARED = {"STATE", "WORLD", "EXTRA", "KEYS", "MAXHP", "SCENE", "EGATE", "LIFE"}
ARMS = {"neutral": (0, 0), "left": (1, 4), "right": (1, 8)}
START, HOLD = 60, 24
END = START + HOLD + 24
PLACEMENT_DELAY = 33  # Behavior 20's frozen wait after the 13 -> 12 -> 20 edge.
WIPE_FRAMES = 90      # oso_world includes the first all-dead frame.


def layout(levels):
    """Pin the Boolean's descriptor, not just its ordinal in a BOOL event."""
    data = read_level(levels, SNA, {SNA: SHA})
    require(struct.unpack_from("<3I", data, 0x194D) == (11, 13, 13)
            and data.startswith(b"MIC_Obus_Complexe\0", 0x19ED)
            and struct.unpack_from("<IB", data, 0x96FFB) == (190, 46)
            and struct.unpack_from("<4I", data, 0x970CB + 32*16) == (183, 0, 0, 4)
            and struct.unpack_from("<3I", data, 0x60C1) == (12, 19, 34)
            and data.startswith(b"MIC_FinDeMap_Simple\0", 0x6145),
            "Unrecognized shell, v32 or exit controller")
    # Mount macro: SetMainActor(Me), then write true to Boolean 32.
    matches(data, 0x9B5DF, (4, 83), (0, 11))
    matches(data, 0x9B637, (2, 11), (11, 32), (12, 1))
    # PC DefFild.h: pad vertical (13), then horizontal (12). The generic
    # interpreter watch logs the calls/comparisons but not field operands.
    for offset, axis in ((0x9CA37, 13), (0x9CAC7, 12)):
        matches(data, offset, (1, 7), (3, 31), (9, axis), (13, 0))
    return SHA


def arms(guests):
    result = ARMS.copy()
    if guests:
        result.update({f"p{i}": (i, 4) for i in (2, 3, 4)})
    return result


def command(arm, seat, tick):
    driver, mask = arm
    return mask if seat == driver and START <= tick < START + HOLD else 0


async def stream(peer, logs, arm):
    # Keep the actual per-recipient records, including SAMPLE, not a copy of
    # the host world. Never persist CLAIM tokens. Only subscribe after all join.
    with (logs / f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\n"
                          b"EXTRA\nVEHICLE\nKEYS\nHEALTH\nSCENES\nGATES\n")

        async def send(tick):
            peer.seq += 1
            mask = command(arm, peer.slot, tick)
            row = f"INPUTT {peer.seq} {mask} {tick}\n".encode()
            peer.writer.write(row)
            await peer.writer.drain()
            out.write(row)

        await send(0)
        tick = 0
        while True:
            try:
                # WORLD also stops while the supervisor replaces the native
                # process after a wipe. Keep the claim alive on that same
                # socket, using the last actual tick (neutral after flight).
                raw = await asyncio.wait_for(peer.reader.readline(), .25 if tick else .05)
            except asyncio.TimeoutError:
                await send(tick)
                continue
            if not raw:
                return
            out.write(raw)
            if raw.startswith(b"WORLD "):
                tick = int(raw.split()[1])
                if tick % 3 == 0:
                    await send(tick)


async def session(work, logs, ticks, arm):
    from net import host
    from net.client import Client

    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4,
                           level=MAP, campaign=None, trace_dir=logs, frames=ticks,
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
            require(peer.slot == seat, "Unexpected seat assignment")
        tasks = [asyncio.create_task(stream(p, logs, arm)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks + [server]:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record(ticks, guests):
    require(END <= ticks <= 18000, f"Use {END}..18000 ticks")
    checkout = ROOT / "patched"
    game = Path(json.loads((checkout / "local.json").read_bytes())["gog"])
    data = layout(game.parent / "Data/World/Levels")
    exe = checkout / "build/Release/Rayman2.exe"
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    base = ROOT / "buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="shell-flight-", dir=base))
    print("Evidence", folder, flush=True)
    plan = dict(mode="direct", level=MAP, ticks=ticks, guests=guests, sna=data, host=digest)
    (folder / "route.json").write_text(json.dumps(plan))
    for name, arm in arms(guests).items():
        require(hashlib.sha256(exe.read_bytes()).hexdigest() == digest, "Host changed")
        logs = folder / name
        logs.mkdir()
        env = {k: v for k, v in os.environ.items()
               if not k.startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
        with tempfile.TemporaryDirectory(prefix="oso-flight-") as tmp:
            env.update(OSO_PROFILE=str(Path(tmp) / "profile"), OSO_AI_WATCH="1,14,35",
                       OSO_INPUT_AUDIT=str(logs))
            with patch.dict(os.environ, env, clear=True):
                asyncio.run(asyncio.wait_for(session(Path(tmp), logs, ticks, arm), 120+ticks/15))
    return folder


def rows(path, *, socket=False):
    with path.open(encoding="ascii") as source:
        for n, line in enumerate(source, 1):
            require(line.endswith("\n") and line.strip(), f"{path.name}:{n}: incomplete row")
            if socket and line.lstrip().startswith("VEHICLE"):
                require(frame_key(line.encode("ascii")), f"{path.name}:{n}: invalid VEHICLE")
            yield line.split()


def host_frames(folder):
    path, = folder.glob("*.world.log")
    frames, parts = {}, {}
    with path.open("rb") as source:
        for raw in source:
            key = frame_key(raw)
            require(key, f"Invalid host row after {len(frames)}: {raw[:100]!r}")
            kind, tick = key[0].decode(), key[1]
            require(tick == len(frames)+1 and kind not in parts,
                    f"Missing, reordered or duplicate {kind} at {tick}")
            require(kind != "VEHICLE" or "STATE" not in parts, f"VEHICLE after STATE at {tick}")
            parts[kind] = raw.decode("ascii").split()[2:]
            if kind == "WORLD":
                missing = (SHARED | {"OWNERS", "SAMPLES"}) - parts.keys()
                require(not missing, f"Missing {sorted(missing)} in host frame {tick}")
                require(len(parts["KEYS"]) == 12 and len(parts["LIFE"]) == 5,
                        f"Incomplete four-seat KEYS or LIFE at {tick}")
                frames[tick], parts = parts, {}
    require(frames and not parts, "Empty or partial host timeline")
    return frames


def pose(frame):
    s, e = frame["STATE"], frame["EXTRA"]
    return tuple(tuple(map(float, p)) for p in (s[:3], s[4:], e[1:4], e[6:9]))


def hp(frame):
    e = frame["EXTRA"]
    return tuple(map(int, [*frame["WORLD"][:2], e[4], e[9], *frame["MAXHP"], e[5], e[10]]))


def changes(values):
    result = []
    for t, value in values:
        if not result or value != result[-1][1]:
            result.append((t, value))
    return result


def peer_check(path, seat, arm, frames, levels, polls):
    """Bind the seat's own timed command to its returned native sequence."""
    from net.server import life_for_slot

    log = rows(path, socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket ID")
    seen, sent, visits = set(), {}, []
    tick, last, acknowledgements = 1, 0, 0
    owners = frames[1]["OWNERS"]
    for kind, *fields in log:
        if kind == "INPUTT":
            seq, mask, source = map(int, fields)
            require(seq == len(sent)+1 and source == tick-1 and
                    mask == command(arm, seat, source), f"Wrong send at {source}")
            sent[seq] = (mask, source)
        elif kind == "LEVEL":
            require(int(fields[0]) == tick and seen <= {"TIMED", "GENERATIONS", "ROSTER"},
                    "Out-of-order LEVEL")
            visits.append((tick, fields[1]))
            if tick == 1:
                require(fields == ["1", MAP], "Expected direct entry")
        elif kind == "NAME":
            continue
        elif kind in ("TIMED", "GENERATIONS", "ROSTER"):
            expected = {"TIMED": ["1"], "GENERATIONS": owners, "ROSTER": ["15"]}
            require(tick == 1 and fields == expected[kind] and kind not in seen,
                    f"Changed {kind} at {tick}")
            seen.add(kind)
        else:
            require(tick in frames and int(fields[0]) == tick and kind not in seen,
                    f"Stale, extra or duplicate {kind} at {tick}")
            frame = frames[tick]
            if kind == "SAMPLE":
                gen, seq = map(int, frame["SAMPLES"][2*seat-2:2*seat])
                require(fields[1:] == [str(seq)], f"Native SAMPLE mismatch at {tick}")
                if seq:
                    require(gen == int(owners[seat-1]) and seq >= last and seq in sent
                            and 0 < tick-sent[seq][1] <= 45 and sent[seq][1] > 0
                            and sent[seq][0] == int(frame["KEYS"][seat-1]),
                            f"Unmatched sampled input at {tick}")
                    last = seq
                    acknowledgements += 1
                elif START-6 <= tick <= END and seat == 1:
                    raise ValueError(f"No sampled pilot command at {tick}")
            elif kind == "LIFE":
                life = f"LIFE {tick} {' '.join(frame['LIFE'])}\n".encode()
                require(fields[1:] == life_for_slot(life, seat).decode().split()[2:],
                        f"Divergent LIFE at {tick}")
            elif kind == "ACTIVE":
                require(fields[1:] == ["15"], f"Inactive seat at {tick}")
            elif kind == "VEHICLE":
                require("ACTIVE" in seen and "STATE" not in seen,
                        f"Expected ACTIVE before VEHICLE before STATE at {tick}")
                require(fields[1:] == frame.get("VEHICLE"), f"Divergent VEHICLE at {tick}")
            else:
                require(kind in SHARED and fields[1:] == frame[kind],
                        f"Divergent {kind} at {tick}")
            seen.add(kind)
            if kind == "WORLD":
                expected = SHARED | {"SAMPLE", "ACTIVE"}
                if "VEHICLE" in frame:
                    expected.add("VEHICLE")
                if tick == 1:
                    expected |= {"TIMED", "GENERATIONS", "ROSTER"}
                require(seen == expected, f"Missing {sorted(expected-seen)} in socket tick {tick}")
                tick += 1
                seen.clear()
    require(not seen and tick == len(frames)+1 and visits == levels,
            "Short socket timeline or wrong destination")
    # Staged passengers must have SAMPLE 0. Require their own timed
    # sends to reach the native mailbox, not an applied command on a clone.
    previous = 0
    for t in range(START-6, END+1):
        seq, generation, raw = polls[t, seat]
        require(generation == int(owners[seat-1]) and seq in sent and seq >= previous
                and sent[seq][0] == raw and 0 < t-sent[seq][1] <= 9,
                f"Wrong mailbox owner or stale command at {t}")
        previous = seq
        if seat == 1:
            require(seq == int(frames[t]["SAMPLES"][1]), f"Pilot poll mismatch at {t}")
    return acknowledgements


def mailbox(folder, report):
    pending, polls, tick = {}, {}, 0
    for kind, ns, *fields in rows(folder / "native.input.log"):
        if kind == "FRAME":
            tick += 1
            require(fields == [str(tick)], "Invalid native input clock")
            for seat, sample in pending.items():
                polls[tick, seat] = sample
            pending.clear()
            if tick == END:
                break
        else:
            require(kind == "POLL" and len(fields) == 7, "Bad native input row")
            seat, seq, generation, mask, age = map(int, fields[:5])
            pending.pop(seat, None)
            if fields[5] == "OK" and 0 <= age < 15:
                pending[seat] = seq, generation, mask
    report["mailboxes"] = changes(
        (t, tuple(polls.get((t, i), (0, 0, None))[2] for i in SEATS)) for t in range(1, tick+1))
    require(tick == END, "Short native input timeline")
    return polls


def visit_ai(trace, length, report):
    shell_ticks, reads, controller, operations = set(), {}, [], Counter()
    recent = []
    swaps, calls = [], []
    previous = 1
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t = int(local)
        require(level == MAP and previous <= t <= length+1, "AI outside native visit or reordered")
        previous = t
        if actor == "14":
            shell_ticks.add(t)
            operations[node] += 1
            # With no vertical input the first comparison is false, so
            # nothing intervenes before the horizontal test. The result is
            # unsigned; the two signed trajectory responses are checked later.
            recent = recent[-3:] + [(t, rule, node, value)]
            if (node == "eCond_Greater" and value in ("0", "1") and recent[:3] == [
                    (t, rule, "eFunc_AbsoluteValue", "-1"), (t, rule, "eCond_Greater", "0"),
                    (t, rule, "eFunc_AbsoluteValue", "-1")]):
                reads[t] = int(value)
        if node == "eProc_SetMainActor":
            require(rule == "1" and value == "-1", "Invalid main-actor procedure")
            swaps.append((t, actor))
        if node.startswith("eProc_PlayerIsDead"):
            calls.append((t, actor, rule, node, value))
        if actor == "35" and node in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave") and value == "-1":
            controller.append(t)
    report.update(shell_ai_ticks=len(shell_ticks), axis_tests=len(reads),
                  horizontal_edges=changes(reads.items())[:30],
                  shell_operations=operations.most_common(24), controller35=controller,
                  set_main=swaps, death_calls=calls)
    return shell_ticks, reads


def natural_crash(frames, first, stop, crash, life, visit):
    """AI, EDGE and LIFE use local clocks. BOUNDARY and sockets use wire ticks."""
    local = crash + PLACEMENT_DELAY
    death = first + local - 1
    due = death <= stop
    require(visit["set_main"] == [(2, "14"), (crash, "14")] and not visit["controller35"],
            "Missing shell handback or mixed exit")
    call = (local, "14", "1", "eProc_PlayerIsDeadWithPlacement", "-1")
    require(visit["death_calls"] == ([call] if due else []), "Wrong shell placement callback")
    # The traversal logs DEATH before oso_life_tick increments oso_sim.
    # No more simulation steps run during the all-dead display interval.
    receipts = [r for r in life if r[0] == "DEATH" or (r[0] == "LIFE" and r[2] != "0")]
    expected = [["DEATH", str(local-1), "15"], ["LIFE", str(local), "15", "0", "0", "0", "4"]]
    require(receipts == (expected if due else []), "Wrong native shell death or team LIFE")
    require(not any(r[0] == "LIFE" and int(r[1]) > local for r in life),
            "Native life advanced during wipe")
    for t in range(first, stop+1):
        f = frames[t]
        require(f["LIFE"] == ["15" if t >= death else "0", "0", "0", "0", "0"],
                f"Wrong team LIFE at {t}")
        if t >= death:
            require(hp(f)[:4] == (0, 0, 0, 0) and not any(map(int, f["SAMPLES"])),
                    f"Live seat during wipe at {t}")
    visit["crash"] = first + crash - 1
    if due:
        require(visit["outcome"] == "wipe" and stop == death + WIPE_FRAMES - 1,
                "Missing or mistimed shell wipe and restart")
        visit.update(death=death, wipe=stop)
    else:
        # A finite last visit can end inside behavior 20's wait.
        require(visit["outcome"] == "budget", "Boundary before shell death")


def native_visit(trace, frames, span, target, journal, visit):
    first, stop, _ = span
    events, v32 = journal
    life = list(rows(trace.with_suffix(".life.log")))
    length = stop-first+1
    edges = [r for r in events if r[0] == "EDGE" and r[3] in ("1", "14", "35")]
    boundary = [r for r in events if r[0] == "BOUNDARY"]
    deaths = [r for r in life if r[0] in ("DEATH", "UNOWNED")]
    visit.update(edges=edges[:40], boundary=boundary, deaths=deaths, v32=v32)
    shell_ticks, reads = visit_ai(trace, length, visit)
    require(not any(r[0] == "UNOWNED" for r in deaths), "Unowned native death")
    for r in life:
        if r[0] == "LIFE":
            t = first + int(r[1]) - 1
            require(first <= t <= stop and r[2] == frames[t]["LIFE"][0],
                    f"Native LIFE disagrees with host at {t}")
    masks = changes((t, int(frames[t]["LIFE"][0])) for t in range(first, stop+1))
    require(length >= 3 and masks[0] == (first, 0), "Missing live mount after restart")
    outcome = "death" if len(masks) > 1 else "budget"
    if target == MAP:
        require(boundary == [["BOUNDARY", str(stop), "WIPE", MAP, "0"]]
                and masks[-1][1] == 15 and frames[stop+1]["LIFE"][0] == "0",
                "Restart without a team wipe")
        outcome = "wipe"
    elif target:
        require(boundary == [["BOUNDARY", str(stop), "EXIT", target, "0"]]
                and any(length-2 <= t <= length+1 for t in visit["controller35"])
                and len(masks) == 1, "Uncorroborated controller 35 exit")
        outcome = "exit"
    else:
        require(not boundary and all(m != 15 for _, m in masks), "Unconfirmed boundary or wipe")
    visit["outcome"] = outcome
    shell = [r for r in edges if r[3] == "14" and r[6] == "0"]
    require(shell[:2] == [
        ["EDGE", "1", MAP, "14", "11", "13", "0", "1", "21"],
        ["EDGE", "2", MAP, "14", "11", "13", "0", "21", "13"]],
        "Missing native shell 1->21->13")
    require(v32 == [["BOOL", "2", MAP+":14:obus:MIC_Obus_Comple", "32", "0", "1", "0"]],
            "Wrong shell v32 transition")
    require(visit["set_main"][:1] == [(2, "14")]
            and ["EDGE", "2", MAP, "1", "0", "0", "0", "10", "11"] in edges,
            "Missing native main-actor handoff")
    crash = None
    if shell[2:]:
        crash = int(shell[2][1])
        require(3 < crash <= length and shell[2][2:] == [MAP, "14", "11", "13", "0", "13", "12"],
                "Unexpected native shell transition")
    if shell[3:]:
        require(shell[3:] == [["EDGE", str(crash), MAP, "14", "11", "13", "0", "12", "20"]],
                "Wrong native crash sequence")
        natural_crash(frames, first, stop, crash, life, visit)
    else:
        # The earlier pilot-only path cannot explain a shell placement call,
        # a second SetMainActor or a party DEATH, even with matching sockets.
        require(not visit["death_calls"] and visit["set_main"] == [(2, "14")],
                "Missing shell 13->12->20")
        if len(masks) > 1:
            tick, mask = masks[1]
            local = tick-first+1
            require(crash in (local-1, local) and len(masks) == 2
                    and mask == (15 if outcome == "wipe" else 1)
                    and len(deaths) == 1 and deaths[0][2:] == ["1"]
                    and int(deaths[0][1]) in (local-1, local),
                    "Missing native pilot death or unrelated death")
        else:
            require(not deaths, "Death missing from LIFE")
    end = min(END, (crash or length+1)-1)
    require(len(shell_ticks.intersection(range(3, end+1))) >= min(end*.8, end-2),
            "No sustained native shell AI")
    if first != 1:
        return
    require(end == END and (len(masks) == 1 or masks[1][0] > END), "Short or interrupted flight")
    held = [t for t in range(1, END+1) if int(frames[t]["KEYS"][0])]
    onset = held[0] if held else START+1
    test = held if held else range(START+1, START+HOLD+1)
    require(all(reads.get(t) == 0 for t in range(onset-6, onset))
            and sum(reads.get(t) == int(bool(held)) for t in test) >= HOLD//2
            and (held or not any(reads.get(t) for t in range(START, END+1))),
            "Shell horizontal-axis tests do not corroborate pilot input")


def native(folder, frames, report):
    """Match native clocks per process. Never concatenate flight across a wipe."""
    traces = sorted(folder.glob("*.trace"))
    require(traces, "No native trace")
    levels, visits, journals = [(1, MAP)], [], []
    crashes, handbacks = [], []
    for path in traces:
        interactions = list(rows(path.with_suffix(".interaction.log")))
        clock = [r for r in interactions if r[0] == "LEVEL"]
        require(clock, "Missing visit clock")
        first, level = int(clock[0][1]), clock[0][3]
        require(first == (visits[-1][1]+1 if visits else 1)
                and all(r == ["LEVEL", str(first+i), str(i+1), level] for i, r in enumerate(clock)),
                "Broken native/wire clock")
        visits.append((first, first+len(clock)-1, level))
        if level != levels[-1][1]:
            levels.append((first, level))
        events = list(rows(path))
        require([r for r in events if r[0] == "VISIT"] == [["VISIT", "1", level]]
                and not any("TEST" in r[0] or "TEST_EXIT" in r for r in events),
                "Forced or mixed visit")
        v32 = [r for r in interactions if r[0] == "BOOL" and r[2].startswith(MAP+":14:") and r[3] == "32"]
        journals.append((events, v32))
        for r in events:
            if level == MAP and r[0] == "EDGE" and r[2:7] == [MAP, "14", "11", "13", "0"]:
                require(1 <= int(r[1]) <= len(clock), "Shell edge outside native visit")
                if r[7:] == ["13", "12"]:
                    crashes.append(first+int(r[1])-1)
                elif r[7:] == ["12", "20"]:
                    handbacks.append(first+int(r[1])-1)
    report.update(visits=visits, crash_edges=crashes, handbacks=handbacks, rides=[])
    require(visits[0][2] == MAP and visits[-1][1] == len(frames), "Wrong visit span")
    for i, (start, stop, level) in enumerate(visits):
        target = visits[i+1][2] if i+1 < len(visits) else None
        if level != MAP:
            path = traces[i].with_suffix(".life.log")
            require(not target and not any(r[0] == "BOUNDARY" for r in journals[i][0])
                    and not any(int(frames[t]["LIFE"][0]) for t in range(start, stop+1))
                    and not (path.exists() and any(r[0] in ("UNOWNED", "DEATH") for r in rows(path))),
                    "Unexpected death or boundary after exit")
            continue
        visit = report if not i else {}
        try:
            native_visit(traces[i], frames, visits[i], target, journals[i], visit)
        except ValueError as exc:
            raise ValueError(f"Visit {i+1} ({start}..{stop}): {exc}") from exc
        ride = {k: visit[k] for k in ("outcome", "crash", "death", "wipe") if k in visit}
        report["rides"].append(dict(mount=start+2, **ride))
    return levels


def vehicle(frames, report):
    """Audit the publisher independently, so legacy captures still diagnose controls."""
    visits = report.get("visits", [(1, len(frames), MAP)])
    records = {t: f["VEHICLE"] for t, f in frames.items() if "VEHICLE" in f}
    missing = [t for start, stop, level in visits if level == MAP
               for t in range(start, stop+1) if t not in records]
    # frame_key checks both quantised axes (unit length and orthogonality),
    # finite coordinates, animation, byte HP and the all-zero inactive form.
    stats = report["vehicle"] = dict(
        records=len(records), missing=len(missing), first_missing=missing[:12],
        headers=changes((t, list(map(int, v[:7]))) for t, v in records.items())[:30],
        health=changes((t, list(map(int, v[17:]))) for t, v in records.items())[:30],
        bases=len({tuple(map(int, v[10:16])) for v in records.values() if v[3] == "2"}),
        clips=changes((t, int(v[16]) >> 16) for t, v in records.items())[:30],
        flights=[])
    require(not missing, f"Missing VEHICLE on {len(missing)} Astro_10 ticks: {missing[:12]}")
    crashes = set(report.get("crash_edges", []))
    handbacks = set(report.get("handbacks", []))
    for start, stop, level in visits:
        if level != MAP:
            require(level == "Rodeo_10" or not any(t in records for t in range(start, stop+1)),
                    f"Unexpected VEHICLE on {level}")
            continue
        # A wipe starts a fresh local mount. Never borrow the first process's
        # crash or a later process's movement to complete the steering proof.
        expected = 1
        steps = []
        for t in range(start, stop+1):
            f, v = frames[t], records[t]
            uid, family, model, phase, pilot, owner, guests = map(int, v[:7])
            if t == start+2:
                expected = 2
            if t in crashes:
                require(expected == 2, f"Crash outside mounted flight at {t}")
                expected = 3
            elif t-1 in handbacks:
                # SetMainActor queues the change for the *next* update. The
                # displaced shell must reappear in WORLD at the crash pose.
                expected = 0
                released = [e.split(",") for e in f["WORLD"][4:] if e.startswith(SHELL)]
                require(len(released) == 1 and not any(e.startswith("1,") for e in f["WORLD"][4:])
                        and math.dist(tuple(map(float, released[0][6:9])), pose(frames[t-1])[0]) < .05,
                        f"Missing Rayman handback at {t}")
            require(phase == expected, f"Expected VEHICLE phase {expected}, got {phase} at {t}")
            if not phase:
                continue
            require((uid, family, model) == (14, 11, 13), f"Wrong VEHICLE identity at {t}")
            xyz = tuple(map(float, v[7:10]))
            health = tuple(map(int, v[17:]))
            if phase == 1:
                # WORLD uses %.6g for entities; VEHICLE and STATE use %.9g.
                shell = next((e.split(",") for e in f["WORLD"][4:] if e.startswith(SHELL)), None)
                require(shell and tuple(map(int, shell[4:6])) == health
                        and all(math.isclose(a, float(b), rel_tol=5.1e-6)
                                for a, b in zip(xyz, shell[6:9])),
                        f"Unmatched pre-mount VEHICLE at {t}")
                continue
            positions = pose(f)
            require(xyz == positions[0]
                    and health == (int(f["WORLD"][0]), int(f["MAXHP"][0])),
                    f"VEHICLE disagrees with main position or HP at {t}")
            require(not any(e.startswith(("1,", "14,")) for e in f["WORLD"][4:]),
                    f"Duplicated hero or mounted VEHICLE in WORLD at {t}")
            if phase == 3:
                require(not pilot, f"Occupied crashed VEHICLE at {t}")
                continue
            require((pilot, owner, guests) == (1, int(f["OWNERS"][0]), 14)
                    and f["LIFE"][0] == "0" and health[0] > 0,
                    f"Wrong VEHICLE pilot, owner, passengers or HP at {t}")
            previous = pose(frames[t-1])
            if t == start+2:
                staged = previous[1:]
            require(not any(map(int, f["SAMPLES"][2:])) and
                    all(math.dist(a, b) <= .02 for a, b in zip(staged, positions[1:])),
                    f"Guest moved or applied input while staged at {t}")
            steps.append(math.dist(previous[0], xyz))
            require(steps[-1] < 1.5, f"Discontinuous VEHICLE motion at {t}")
        if steps:
            moving = sum(s > .04 for s in steps)
            stats["flights"].append(dict(start=start+2, ticks=len(steps), moving=moving,
                                         path_length=sum(steps), peak_step=max(steps)))
            require(moving >= .9*len(steps), f"Stalled VEHICLE in visit starting at {start}")


def flight(frames, arm, report, polls):
    owners = frames[1]["OWNERS"]
    health = hp(frames[1])
    require(len(set(owners)) == 4 and min(map(int, owners)) > 0, "Invalid ownership")
    for t, f in frames.items():
        require(f["OWNERS"] == owners and f["STATE"][3] == "1" and f["EXTRA"][0] == "12",
                f"Lost actor or changed ownership at {t}")
        require(f["WORLD"][3] == "0", f"Truncated WORLD at {t}")
    for start, stop, level in report.get("visits", [(1, len(frames), MAP)]):
        if level != MAP:
            continue
        require(stop >= start+2 and hp(frames[start]) == health, f"Missing healthy restart at {start}")
        for t in range(start, stop+1):
            f = frames[t]
            h = hp(f)
            dead = int(f["LIFE"][0])
            if dead != 15:
                require(not dead & 14 and all(0 < h[i] <= h[i+4] and h[i] == health[i]
                        and h[i+4] == health[i+4] for i in (1, 2, 3)), f"Guest HP/death at {t}")
            if not dead & 1:
                require(0 < h[0] <= h[4], f"Unresolved pilot HP at {t}")
            if t <= END or t <= start+2:
                require(not dead and f["SCENE"] == f["EGATE"] == ["0"], f"Disabled pilot at {t}")
                entities = f["WORLD"][4:]
                # WORLD excludes both the engine main and all bound seats.
                shells = [e for e in entities if e.startswith("14,")]
                require(not any(e.startswith("1,") for e in entities) and
                        (len(shells) == 1 and shells[0].startswith(SHELL) if t < start+2 else not shells),
                        f"Missing pinned hero/shell swap at {t}")
                if t == start+1:
                    xyz = list(map(float, shells[0].split(",")[6:9]))
                    require(math.dist(pose(f)[0], xyz) < .05, f"Pilot did not board the shell at {t}")
    driver, mask = arm
    active = [t for t in range(START-6, END+1) if any(polls[t, i][2] for i in SEATS)]
    for t, f in frames.items():
        expected = mask if driver == 1 and t in active else 0
        require(list(map(int, f["KEYS"][:4])) == [expected, 0, 0, 0],
                f"Wrong applied pilot or unstaged guest at {t}")
    if driver:
        require(active and START < active[0] <= START+6 and START+HOLD <= active[-1] < START+HOLD+6
                and active == list(range(active[0], active[-1]+1))
                and all([polls[t, i][2] for i in SEATS] ==
                        [mask if i == driver else 0 for i in SEATS] for t in active),
                "Wrong seat, timing, held mask or release")
    else:
        require(not active, "Neutral control moved a key")
    points = [pose(frames[t])[0] for t in range(4, END+1)]
    steps = [math.dist(a, b) for a, b in zip(points, points[1:])]
    report.update(held=[active[0], active[-1]] if active else None,
                  distance=math.dist(points[0], points[-1]), peak_step=max(steps))
    require(max(steps) < 1.5 and sum(.04 < s for s in steps) >= .9*len(steps)
            and report["distance"] > 15 and math.dist(points[0][:2], points[-1][:2]) > 2,
            "No sustained continuous pilot flight")


def comparison(reference, trial, held):
    first, last = held
    # Signed cross-track relative to the neutral trajectory, not distance
    # from spawn. Speed changes or falling faster are not left/right steering.
    def pos(frames, t):
        return pose(frames[t])[0]

    gap = max(math.dist(pos(reference, t), pos(trial, t)) for t in range(1, first))
    x, y, _ = pos(reference, first-1)
    u, v, _ = pos(reference, last)
    length = math.hypot(u-x, v-y)
    require(length > .25, "No neutral horizontal heading")
    lateral = []
    for t in range(first, last+1):
        a, b, _ = pos(reference, t)
        c, d, _ = pos(trial, t)
        lateral.append(((u-x)*(d-b) - (v-y)*(c-a))/length)
    lateral_steps = [b-a for a, b in zip([0]+lateral, lateral)]
    return dict(pre_gap=gap, cross_track=lateral[-1], max_gap=max(
                    math.dist(pos(reference, t), pos(trial, t)) for t in range(first, END+1)),
                response_ticks=sum(abs(d) > .05 and d*lateral[-1] > 0 for d in lateral),
                turning_steps=sum(abs(d) > .002 and d*lateral[-1] > 0 for d in lateral_steps),
                peak_lateral_step=max(map(abs, lateral_steps)))


def inspect(folder):
    """Collect independent failures so an incomplete arm still has useful data."""
    folder = Path(folder)
    errors, reports, frames = {}, {}, {}
    result = dict(scope="direct Astro_10 native P1 steering", arms=reports, errors=errors,
                  steering={}, passed=False)

    def check(label, fn, *args):
        try:
            return fn(*args)
        except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
            errors[label] = str(exc)

    plan = check("route", lambda: json.loads((folder / "route.json").read_text()))
    if not isinstance(plan, dict) or not (plan.get("mode") == "direct" and plan.get("level") == MAP
            and plan.get("sna") == SHA and type(plan.get("guests")) is bool
            and type(plan.get("ticks")) is int and END <= plan["ticks"] <= 18000):
        errors.setdefault("route", "Missing direct run, retail layout or frame budget")
        plan = {}
    for name, arm in arms(plan.get("guests")).items():
        path = folder / name
        report = reports[name] = {}
        data = check(name+"/host", host_frames, path)
        if not data:
            continue
        frames[name] = data
        positions = [pose(f) for f in data.values()]
        report.update(ticks=len(data), owners=changes((t, f["OWNERS"]) for t, f in data.items())[:20],
                      hp=changes((t, hp(f)) for t, f in data.items())[:30],
                      life=changes((t, f["LIFE"][0]) for t, f in data.items())[:30],
                      keys=changes((t, f["KEYS"][:4]) for t, f in data.items())[:30],
                      first=positions[0], last=positions[-1],
                      peak_steps=[max((math.dist(a[i], b[i]) for a, b in zip(positions, positions[1:])),
                                      default=0) for i in range(4)],
                      clips=changes((t, [int(v) >> 16 for v in f["KEYS"][8:]])
                                    for t, f in data.items())[:30],
                      disabled_ticks=sum(f["SCENE"] != ["0"] or f["EGATE"] != ["0"]
                                         for f in data.values()),
                      world_swap=changes((t, [e.split(",")[0] for e in f["WORLD"][4:]
                                              if e.startswith((HERO, SHELL))])
                                         for t, f in data.items())[:20])
        if len(data) != plan.get("ticks"):
            errors[name+"/budget"] = "Host frame count does not match the requested budget"
        levels = check(name+"/native", native, path, data, report)
        check(name+"/vehicle", vehicle, data, report)
        polls = check(name+"/mailbox", mailbox, path, report) or {}
        report["samples"] = [check(f"{name}/p{i}", peer_check, path/f"p{i}.log", i, arm,
                                   data, levels or [(1, MAP)], polls) for i in SEATS]
        check(name+"/flight", flight, data, arm, report, polls)
    if "neutral" in frames:
        for name, report in reports.items():
            if not report.get("held"):
                continue
            metric = check(name+"/match", comparison, frames["neutral"], frames[name], report["held"])
            if not metric:
                continue
            result["steering"][name] = metric
            if metric["pre_gap"] > .02:
                errors[name+"/approach"] = "Pilot diverged before input"
            if name.startswith("p"):
                if metric["max_gap"] > .05:
                    errors[name+"/leak"] = "Guest input affected pilot"
            elif (abs(metric["cross_track"]) < .15 or metric["response_ticks"] < 6
                  or metric["turning_steps"] < 6
                  or metric["peak_lateral_step"] > .25):
                errors[name+"/response"] = "No sustained lateral steering response"
    if math.prod(result["steering"].get(k, {}).get("cross_track", 0) for k in ("left", "right")) >= 0:
        errors["steering"] = "Missing opposing pilot responses against neutral"
    result["passed"] = not errors
    return result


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
    cli.add_argument("--guests", action="store_true")
    cli.add_argument("--diagnose", action="store_true", help="Report failures without a nonzero exit")
    args = cli.parse_args()
    if args.capture and (args.guests or args.ticks is not None):
        cli.error("--guests and --ticks apply only to --record")
    capture = args.capture or record(720 if args.ticks is None else args.ticks, args.guests)
    summary = inspect(capture)
    print(json.dumps(summary, indent=2))
    if not summary["passed"] and not args.diagnose:
        raise SystemExit(1)
