"""Private diagnostic Bonux start: P1 leaves; P2 drives the shared runner.

python -B -m qa.bonus_delegate --record [--resume]
python -B -m qa.bonus_delegate --audit CAPTURE
"""
import argparse
import asyncio
import json
import math
import os
import shutil
import tempfile
import time
from pathlib import Path
from unittest.mock import patch

from campaign.compile_events import parse_trace, require
from net import host
from net.server import HOLD_SECONDS, INPUT_AGE
from qa import bonus_live as bonus, sparse_hub as sparse
from qa.bonus_finish import BONUX_SHA
from qa.bonus_live import DOWN, Q, RIGHT, SPACE, STROKES
from qa.hub_destination import host_frames
from qa.map_matrix import MatrixClient, REQUIRED, SUBSCRIBE
from qa.parallel_live import HOST, ROOT, host_hash


LEAVE, SETTLED = 24, 36
# Pilot election is sticky. After P2 returns, rotate P3 out and back as well:
# this re-elects P2 while Q is still held, then restores all three guests.
RETURNS = ((2, 300, 360), (3, 420, 480))
INTRO, START, MENU, CONFIRM = 56, 790, 994, 1088
HEARTBEAT = .08


def schedule(resume):
    """Source tick, duration, seat, mask. Only the two inherited Qs bypass arming."""
    yield 8, 34, 2, Q
    yield INTRO, 8, 2, SPACE
    if resume:
        yield 360, 86, 2, Q  # First playable input through P3's departure.
    yield 680, 10, 3, RIGHT
    yield 725, 10, 4, Q
    for i, key in enumerate(STROKES):
        yield START+14*i, 7, 2, key
    yield 970, 8, 3, RIGHT  # Now the runner, rather than the controller, polls arrows.
    yield MENU, 10, 2, Q
    yield 1020, 7, 3, DOWN
    yield 1040, 8, 2, DOWN
    yield 1064, 7, 4, SPACE
    yield CONFIRM, 12, 2, SPACE  # Stop on the first echo.


async def authenticate(peer, seat, token):
    """LEVEL and a bare pair can precede the subscription on a running relay."""
    require(peer.slot == seat and token and peer.token and peer.token != token, f"Missing P{seat} token rotation")
    peer.writer.write(b"TIMED\nSAMPLES\n"+SUBSCRIBE+b"FLAGS\nCELLS\nCREDITS\n")
    await peer.writer.drain()
    level = None
    while True:
        line = await MatrixClient._line(peer)
        if line == b"TIMED 1\n":
            break
        if line.startswith(b"LEVEL ") and level is None:
            level = line
        else:
            require(line.startswith((b"STATE ", b"WORLD ")), f"Unexpected P{seat} handshake")
    if level:
        peer.buffered.appendleft(level)
    peer.timed = True
    await peer.send_extended(0)  # Ready only. Never count this as a timed neutral.
    while True:
        row = await peer.snapshot()
        if peer.sample and peer.sample[0] == row[0]:
            return row


def inherited(seat, key, tick):
    return seat == 2 and key == Q and tick < MENU


def orders(plan, tick, active, keys, acks, confirmed):
    """Send only from this seat's latest paired, playable WORLD."""
    for seat in sorted(acks):
        if not active & (1 << (seat-1)):
            continue
        key = 0 if confirmed else sparse.command(plan, tick, seat)
        if key and not inherited(seat, key, tick) and not sparse.command(plan, tick-1, seat):
            require(acks[seat] and not keys[seat-1], f"No confirmed neutral before P{seat} at {tick}")
        yield seat, key


async def snapshots(group, record):
    """Keep the original reads pending across startup and the process change."""
    startup = not record["tick"]
    if not startup and not (record.get("confirm") and record["level"] == "bonux"):
        return await asyncio.gather(*(p.snapshot() for p in group))

    reads = {asyncio.create_task(p.snapshot()): p for p in group}
    pending = set(reads)
    try:
        while pending:
            done, pending = await asyncio.wait(pending, timeout=HEARTBEAT, return_when=asyncio.FIRST_EXCEPTION)
            for task in done:
                task.result()  # Surface disconnects before sending another heartbeat.
            for task in pending:
                if task.done():
                    continue
                peer = reads[task]
                require(peer.timed and peer.token, f"Unauthenticated heartbeat on P{peer.slot}")
                # There is no playable source in the new engine yet. Like initial
                # readiness, INPUTX 0 updates the socket timer only. Never replay a
                # Bonux INPUTT or credit a keepalive as a neutral SAMPLE.
                await peer.send_extended(0)
                if not startup:
                    counts = record["restart_heartbeats"]
                    counts[peer.slot] = counts.get(peer.slot, 0)+1
        return [task.result() for task in reads]
    finally:
        for task in pending:
            task.cancel()
        await asyncio.gather(*reads, return_exceptions=True)


async def play(engine, args, folder, scratch, resume):
    peers, pending = {}, None
    plan = list(schedule(resume))
    record = dict(resume=resume, leave=LEAVE, drivers={}, returns=[], tick=0, restart_heartbeats={})
    drops = {drop: seat for seat, drop, back in RETURNS} if resume else {}
    returns = {back: seat for seat, drop, back in RETURNS} if resume else {}
    checks = {LEAVE, SETTLED, START, CONFIRM, *returns, *(back+30 for back in returns)}
    confirmed = False
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        address = f"127.0.0.1:{args.port}"
        for seat in range(1, 5):
            peer = await sparse.Peer.connect(address, claim=True)
            peers[seat] = peer
            require(peer.slot == seat and peer.token, "Expected four claimed seats")
            await asyncio.wait_for(peer.negotiate(), 3)

        with (folder/"receipts.jsonl").open("x") as stream, (folder/"inputs.jsonl").open("x") as inputs:
            for tick in range(1, 1401):
                group = [p for p in peers.values() if p is not pending]
                rows = await snapshots(group, record)
                if pending and tick == first_row[0]:
                    group.append(pending)
                    rows.append(first_row)
                    pending = None
                require(rows.count(rows[0]) == len(rows), f"Peer disagreement at {tick}")
                t, level, first, roster, ids, parts = rows[0]
                require(t == tick and REQUIRED <= parts.keys() and parts["STATE"][3] == "1" and
                        all(p.sample and p.sample[0] == t for p in group), f"Gap at {tick}")
                acks = {p.slot: p.sample[1] for p in group}
                level = level.split("$")[0].lower()
                active = int(parts["ACTIVE"][0])
                keys = list(map(int, parts["KEYS"][:4]))
                stream.write(json.dumps([t, level, first, roster, ids, active, acks,
                                         sparse.fingerprint(parts)])+"\n")
                record.update(tick=t, level=level)
                if tick in checks:
                    record["drivers"][tick] = list(map(int, (scratch/"drivers.txt").read_text().split()))
                if tick == LEAVE:
                    leaving = time.monotonic()
                    await peers.pop(1).leave()
                elif tick == SETTLED:
                    record["leave_elapsed"] = time.monotonic()-leaving
                elif tick in drops:
                    old = peers.pop(drops[tick])
                    token, dropped = old.token, time.monotonic()
                    await old.close()  # No LEAVE: retain the original actor identity.
                elif tick in returns:
                    seat = returns[tick]
                    pending = peers[seat] = await sparse.Peer.connect(address, resume=token)
                    first_row = await asyncio.wait_for(authenticate(pending, seat, token), 3)
                    require(tick < first_row[0] < tick+20, f"Late or stale P{seat} return")
                    record["returns"].append(dict(seat=seat, joined=first_row[0], rotated=True,
                                                  elapsed=time.monotonic()-dropped))
                if not confirmed and tick >= CONFIRM and keys[1] == SPACE:
                    confirmed = True
                    record["confirm"] = tick
                    departure = time.monotonic()
                if confirmed and level == "mapmonde" and tick == first:
                    record.update(arrival=tick, restart_seconds=time.monotonic()-departure)
                for seat, key in orders(plan, tick, active, keys, acks, confirmed):
                    if seat in peers:
                        await peers[seat].submit(tick, key, inputs)
                if level == "mapmonde" and tick >= first+bonus.HUB_FRAMES-1:
                    return
        raise RuntimeError("Missing common Mapmonde arrival")
    except BaseException as exc:
        record["error"] = type(exc).__name__
        if confirmed and "arrival" not in record:
            record["restart_seconds"] = time.monotonic()-departure
        raise
    finally:
        try:
            (folder/"handoff.json").write_text(json.dumps(record, indent=2))
        finally:
            await asyncio.gather(*(p.close() for p in peers.values()), return_exceptions=True)


def bindings(record, initial):
    """drivers.txt includes both retained identities and connected generations."""
    require(len(initial) == len(set(initial)) == 4 and min(initial) > 0 and
            record["leave"] == LEAVE and 0 <= record["leave_elapsed"] < HOLD_SECONDS,
            "Invalid initial seats or late P1 vacancy")
    vacant = [0, *initial[1:]]
    final = vacant[:]
    checks = {str(LEAVE): [15, *initial, *initial], str(SETTLED): [14, *vacant, *vacant]}
    require(len(record["returns"]) == (len(RETURNS) if record["resume"] else 0), "Wrong return count")
    for (seat, _, back), event in zip(RETURNS, record["returns"]):
        require(event["seat"] == seat and event.get("rotated") is True and back < event["joined"] < back+20
                and 0 < event["elapsed"] < HOLD_SECONDS, f"Missing authenticated P{seat} return")
        disconnected = final[:]
        disconnected[seat-1] = 0
        checks[str(back)] = [14 ^ (1 << (seat-1)), *vacant, *disconnected]
        generation = record["drivers"][str(back+30)][4+seat]
        require(generation > max(initial+final), f"Unrotated P{seat} generation")
        final[seat-1] = generation
        checks[str(back+30)] = [14, *vacant, *final]
    checks[str(START)] = checks[str(CONFIRM)] = [14, *vacant, *final]
    require(record["drivers"] == checks, "Wrong P1 vacancy, P2 reservation or driver binding")
    return final


def membership(t, record, initial, final, roster, ids, active, owners, acks):
    group = {1, 2, 3, 4} if t <= LEAVE else {2, 3, 4}
    generations = initial[:]
    # ROSTER can precede native removal/creation by a few buffered frames.
    allowed = {15} if t <= LEAVE else {14}
    if LEAVE < t < SETTLED:
        allowed.add(15)
    for (seat, drop, back), event in zip(RETURNS, record["returns"]):
        if drop < t < event["joined"]:
            group.remove(seat)
        if t > back:
            generations[seat-1] = final[seat-1]
        if drop < t < back+20:
            away = 14 ^ (1 << (seat-1))
            allowed = {away} if drop+12 <= t <= back else {14, away}
    require(set(acks) == group, f"Missing peer at {t}")
    owner_mask = sum(1 << i for i, v in enumerate(owners) if v)
    require(len(ids) == len(owners) == 4 and roster in allowed and active in allowed and owner_mask in allowed
            and sum(1 << i for i, v in enumerate(ids) if v) == roster and
            active & owner_mask == active and active & roster == active and
            all(v == 0 or v == generations[i] for i, v in enumerate(ids)) and
            all(v == 0 or v == initial[i] for i, v in enumerate(owners)), f"Wrong owner or lease at {t}")


def wire(rows, frames, commands, record):
    """Replay the actual submissions, including neutral and rejected guest inputs."""
    probe = bonus.Probe()
    probe.owners = rows[0][4]
    final = bindings(record, probe.owners)
    plan = list(schedule(record["resume"]))
    departures = {LEAVE: 1}
    if record["resume"]:
        departures.update({drop: seat for seat, drop, _ in RETURNS})
    sent, last_ack, last_sent, neutral = {}, {}, {}, {}
    previous, pulses = None, []
    confirmed = False
    for t, (row, frame) in enumerate(zip(rows, frames), 1):
        tick, level, first, roster, ids, active, samples, digest = row
        acks = {int(k): v for k, v in samples.items()}
        owners = list(map(int, frame[b"OWNERS"]))
        membership(t, record, probe.owners, final, roster, ids, active, owners, acks)
        parts = {k: [v.decode("ascii") for v in frame[k.encode()]] for k in sparse.SHARED if k.encode() in frame}
        parts["LIFE"] = parts["LIFE"][:1]
        require(t == tick and digest == sparse.fingerprint(parts) and parts["STATE"][3] == "1"
                and int(parts["EXTRA"][0]) == sum(1 << i for i in (2, 3) if owners[i])
                and all(parts[k] == ["0"] for k in ("LIFE", "SCENE", "EGATE")),
                f"Host disagreement, lock or death at {t}")
        probe.tick = t
        state, extra, world = parts["STATE"], parts["EXTRA"], parts["WORLD"]
        keys = list(map(int, parts["KEYS"][:4]))
        if level == "mapmonde":
            probe.arrival = probe.arrival or t
            require(confirmed and first == probe.arrival and not any(keys), "Wrong or nonneutral hub arrival")
        else:
            require(level == "bonux" and first == 1 and not probe.arrival and world[3] == "0",
                    f"Unexpected visit or truncated world at {t}")
            hp = tuple(map(int, (world[1], extra[4], extra[9])))
            xyz = [tuple(map(float, p)) for p in (state[4:], extra[1:4], extra[6:9])]
            if t == 1:
                probe.health, probe.guests = hp, xyz
                require(min(hp) > 3 and int(world[0]) > 3, "Missing initial adults")
            else:
                require(world[0] == "3" and not any(v.startswith("13,") for v in world[4:]),
                        f"Missing or duplicate shared runner at {t}")
            for i in range(3):
                if owners[i+1]:
                    require(hp[i] == probe.health[i] and math.dist(xyz[i], probe.guests[i]) < .2,
                            f"Unparked or damaged P{i+2} at {t}")
            probe.positions[t] = tuple(map(float, state[:3]))

        echoed = list(map(int, frame[b"SAMPLES"]))
        held = []
        for i, key in enumerate(keys):
            seat = i+1
            gen, seq = echoed[2*i:2*i+2]
            ack = acks.get(seat, 0)
            if not (key or ack or seq):
                continue
            source, mask = sent.get((gen, seq), (0, None))
            # A departing socket can leave a final neutral in the host's read queue.
            retired = seat not in acks and not key and gen == probe.owners[i] and any(
                who == seat and drop < t < drop+12 for drop, who in departures.items())
            require(owners[i] and (retired or (seq == ack and ids[i] == gen and active & (1 << i)))
                    and seq >= last_ack.get(gen, 0) and mask == key and first <= source < t
                    and t-source <= min(INPUT_AGE, 15), f"Stale or unacknowledged P{seat} input at {t}")
            last_ack[gen] = seq
            if not key:
                neutral[gen] = t, seq, source
            elif previous is None and not inherited(seat, key, t):
                armed, prior, origin = neutral.get(gen, (0, 0, 0))
                require(armed == t-1 and seq > prior and source > origin,
                        f"Missing fresh timed neutral before P{seat} echo at {t}")
            if key:
                held.append((seat, key, source))
        require(len(held) <= 1, f"Overlapping inputs at {t}")
        if held:
            seat, key, source = held[0]
            if previous is None:
                require(len(pulses) < len(plan), "Extra pulse")
                start, duration, player, mask = plan[len(pulses)]
                require((seat, key) == (player, mask) and start <= source < start+duration,
                        f"Wrong pulse at {t}")
                pulses.append([t, t, seat, key])
                if seat == 2 and not inherited(seat, key, start):
                    probe.pulses.append((t, key))
                confirmed |= start == CONFIRM
            else:
                require((seat, key) == previous, f"Missing neutral release at {t}")
                pulses[-1][1] = t
            previous = seat, key
        elif previous:
            seat, key = previous
            if not probe.arrival:
                require(acks.get(seat), f"Untimed release at {t}")
            if seat == 2 and key == Q and t > MENU:
                probe.release = t
            previous = None
        for seat, key in orders(plan, t, active, keys, acks, confirmed):
            if departures.get(t) == seat:
                continue
            player, seq, source, mask = next(commands, (0, 0, 0, 0))
            gen = ids[seat-1]
            require((player, source, mask) == (seat, t, key) and seq > last_sent.get(gen, 0),
                    f"Wrong timed submission at {t}")
            last_sent[gen] = seq
            sent[gen, seq] = (t, key)
    require(probe.tick == len(rows) and probe.arrival and probe.tick >= probe.arrival+bonus.HUB_FRAMES-1
            and len(pulses) == len(plan) and next(commands, None) is None, "Incomplete race or hub capture")
    require(last_ack.keys() == last_sent.keys(), "Missing generation acknowledgements")
    require(all(neutral.get(gen, (0,))[0] > probe.arrival for gen in final if gen),
            "Missing fresh Mapmonde neutral acknowledgement")
    require(pulses[0][0] < LEAVE and pulses[0][1] >= SETTLED, "Q not held across P1 leave")
    if record["resume"]:
        require(record["returns"][0]["joined"] < pulses[2][0] <= 390 and pulses[2][1] >= 432,
                "Missing resumed held Q across P3 departure")
    rejected = [p for p in pulses if p[2] != 2 or inherited(p[2], p[3], p[0])]
    return probe, rejected, final


def native(probe, rejected, visit, events, clock):
    negatives, hits, strokes = set(), set(), set()

    def observe():
        for line in events:
            _, stamp, actor, rule, name, value = line.split()
            t = int(stamp)
            if name in ("eCond_JustPressedBut", "eCond_PressedBut") and value == "0":
                negatives.add((t, int(actor), int(rule), name))
            if actor == "13":
                if name == "eCond_JustPressedBut" and value == "1":
                    hits.add(t)
                if name == "eFunc_MinimumReal" and value == "-1":
                    strokes.add(t)
            yield line

    report = bonus.native(probe, visit, observe(), clock)
    require(hits == strokes == {clock[t] for t in report["runner_buttons"]},
            "Unmatched native runner press or stroke")
    for start, end, seat, key in rejected:
        actor = 13 if key == RIGHT and start > START else 12
        test = "eCond_PressedBut" if key == RIGHT and actor == 12 else "eCond_JustPressedBut"
        rule = 2 if key == DOWN else 1
        require(all((clock[t], actor, rule, test) in negatives for t in range(start, end+1)),
                f"Missing native refusal of P{seat} at {start}")
    return dict(report, rejected=rejected)


def audit(folder):
    record = json.loads((folder/"handoff.json").read_bytes())
    require("error" not in record, f"Incomplete capture at tick {record.get('tick')}: {record.get('error')}")
    identity = {}
    if (folder/"probe.json").exists():  # Earlier r13 captures predate the manifest.
        manifest = json.loads((folder/"probe.json").read_bytes())
        identity = {key: manifest[key] for key in ("host_sha256", "bonux_sha256", "script_sha256")}
        require(identity["bonux_sha256"] == BONUX_SHA and manifest["resume"] == record["resume"],
                "Wrong Bonux scripts or diagnostic case")
    rows = [json.loads(line) for line in (folder/"receipts.jsonl").read_text().splitlines()]
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream, (folder/"inputs.jsonl").open() as inputs:
        probe, rejected, final = wire(rows, host_frames(stream, 1, len(rows)), map(json.loads, inputs), record)
    src, dst = sorted(folder.glob("*.trace"))
    visit, = parse_trace(src.read_bytes())
    hub, = parse_trace(dst.read_bytes())
    require(hub["level"].lower() == "mapmonde" and not hub["boundary"], "Wrong native destination")
    clock = {}
    for path, level in ((src, "bonux"), (dst, "mapmonde")):
        last = 0
        with path.with_suffix(".interaction.log").open() as stream:
            for line in stream:
                if not line.startswith("LEVEL "):
                    continue
                _, wire_tick, local, name = line.split()
                tick, local = int(wire_tick), int(local)
                if tick > probe.tick:
                    break
                require(tick == len(clock)+1 and local > last and name.lower() == level
                        and (tick < probe.arrival) == (path == src), f"Wrong native clock at {tick}")
                clock[tick] = last = local
    require(len(clock) == probe.tick, "Truncated native clocks")
    with src.with_suffix(".trace.ai").open() as events:
        report = native(probe, rejected, visit, events, clock)
    game = host.Campaign(folder/"campaign.json", None, inspect=True)
    require(game.revision == 2 and tuple(v.lower() for v in game.visited) == ("bonux", "mapmonde")
            and game.previous.lower() == "bonux" and game.level.lower() == "mapmonde",
            "Missing diagnostic Bonux transfer")
    return dict(report, **identity, diagnostic=True, driver=2, players=4, revision=game.revision,
                restart_heartbeats=record.get("restart_heartbeats"), restart_seconds=record.get("restart_seconds"),
                leave=LEAVE, resumed=record["resume"], returns=record["returns"], generations=final)


async def record(resume):
    config = json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    retail = Path(config["gog"]).parent/"Data/World/Levels/Bonux/Bonux.sna"
    evidence = ROOT/"buildlogs/evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-bonux-delegate-", dir=evidence))
    print("Evidence", folder, flush=True)
    identity = dict(host_sha256=host_hash(HOST), bonux_sha256=host_hash(retail),
                    script_sha256=host_hash(Path(__file__)), resume=resume)
    (folder/"probe.json").write_text(json.dumps(identity, indent=2))
    require(identity["bonux_sha256"] == BONUX_SHA, "Unrecognized Bonux scripts")
    args = host.parse_args(["--story", "--level", "Bonux", "--players", "4", "--capacity", "4",
                            "--bind", "127.0.0.1", "--port", "0", "--campaign", str(folder/"campaign.json"),
                            "--trace-dir", str(folder), "--record-world"])
    original = host.engine_environment

    def watch(*a, **kw):
        return dict(original(*a, **kw), OSO_AI_WATCH="12,13", OSO_PROFILE=str(scratch/"profile"),
                    OSO_INPUT_AUDIT=str(folder))

    with tempfile.TemporaryDirectory(prefix="bonux-scratch-") as tmp, host.campaign_writer(args.campaign), \
            patch.object(host, "engine_environment", watch), patch.dict(os.environ, OSO_INPUT_AUDIT=str(folder)):
        scratch, closed = Path(tmp), asyncio.Event()
        engine = asyncio.create_task(host.session(scratch, args, closed))
        try:
            await asyncio.wait_for(play(engine, args, folder, scratch, resume), 150)
        finally:
            closed.set()
            try:
                await engine
            finally:
                for name in ("game.log", "campaign-rules-error.txt", "drivers.txt", "presence.txt", "exit-proof.txt"):
                    if (scratch/name).is_file():
                        shutil.copyfile(scratch/name, folder/name)
    require(host_hash(HOST) == identity["host_sha256"] and host_hash(retail) == BONUX_SHA and
            host_hash(Path(__file__)) == identity["script_sha256"], "Host or scripts changed during diagnostic")
    report = audit(folder)
    (folder/"result.json").write_text(json.dumps(report, indent=2))
    print("PASS Bonux delegation", json.dumps(report))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--resume", action="store_true", help="Also rotate P2 then P3 during the intro")
    args = cli.parse_args()
    if args.audit:
        if args.resume:
            cli.error("--resume requires --record")
        print(json.dumps(audit(args.audit), indent=2))
    else:
        asyncio.run(record(args.resume))
