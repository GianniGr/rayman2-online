"""Claimed P1 drops mid-Murfy on a private restored Mapmonde campaign.

python -B -m qa.hub_reservation --record [--case resume|expire]
python -B -m qa.hub_reservation --audit CAPTURE
"""
import argparse
import asyncio
import json
import shutil
import tempfile
import time
from pathlib import Path
from unittest.mock import patch

from campaign.compile_events import require
from net import host
from net.server import HOLD_SECONDS, INPUT_AGE
from qa import hub_destination as hub, sparse_hub as sparse
from qa.map_matrix import MatrixClient, SUBSCRIBE
from qa.parallel_live import HOST, host_hash


DROP, HELD, RETURN = 510, 540, 810
CASES = {"resume": 1, "expire": 2}
DOOR = hub.REPLAY


def schedule(case, resolved=None):
    """Keep the original prompt open across the drop. Never predict expiry from FPS."""
    yield 460, 12, 1, 32
    for seat in (2, 3, 4):
        yield 570+40*(seat-2), 12, seat, 32
    yield 690, 45, 2, 1
    yield 760, 12, 2, 16
    if resolved is not None:
        driver = CASES[case]
        yield resolved+75, 12, driver+1, 32
        for i in range(5):
            yield resolved+145+70*i, 12, driver, 32
        yield resolved+540, 90, driver, 1
        yield resolved+900, 12, driver, 16


async def resume(peer, ticket):
    """A running relay may publish LEVEL and an unsubscribed pair before TIMED 1."""
    require(peer.slot == 1 and peer.token and peer.token != ticket, "Missing P1 token rotation")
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
            require(line.startswith((b"STATE ", b"WORLD ")), "Unexpected P1 resume handshake")
    if level:
        peer.buffered.appendleft(level)
    peer.timed = True
    await peer.send_extended(0)  # Make the resumed lease ready before the first playable WORLD.
    while True:
        row = await peer.snapshot()
        if peer.sample and peer.sample[0] == row[0]:
            return row


async def expired(address, ticket):
    try:
        peer = await sparse.Peer.connect(address, resume=ticket)
    except ConnectionRefusedError as exc:
        # A refused TCP connection is not the protocol's FULL response.
        if str(exc) != "All player slots are occupied":
            raise
        return
    await peer.close()
    raise ValueError("Expired P1 ticket was accepted")


async def play(engine, args, folder, scratch, case):
    clients, sender = [], None
    current, pending, resolved = 0, None, None
    plan = list(schedule(case))
    record = dict(case=case, drop=DROP)
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        address = f"127.0.0.1:{args.port}"
        for seat in range(1, 5):
            peer = await sparse.Peer.connect(address, claim=True)
            clients.append(peer)
            require(peer.slot == seat and peer.token, "Expected four claimed seats")
            await asyncio.wait_for(peer.negotiate(), 3)

        async def heartbeat():
            with (folder/"inputs.jsonl").open("x") as stream:
                while True:
                    for peer in clients[:]:
                        if peer not in clients or peer is pending:
                            continue
                        if current:
                            await peer.submit(current, sparse.command(plan, current, peer.slot), stream)
                        else:
                            await peer.send_extended(0)
                    await asyncio.sleep(.05)

        sender = asyncio.create_task(heartbeat())
        with (folder/"receipts.jsonl").open("x") as stream:
            for tick in range(1, 2701):
                if sender.done():
                    await sender
                group = [p for p in clients if p is not pending]
                rows = await asyncio.gather(*(p.snapshot() for p in group))
                if pending and tick == first_row[0]:
                    group.append(pending)
                    rows.append(first_row)
                    pending = None
                require(rows.count(rows[0]) == len(rows), f"Peer disagreement at {tick}")
                t, level, first, roster, ids, parts = rows[0]
                require(t == tick and all(p.sample and p.sample[0] == t for p in group), f"Gap at {tick}")
                samples = {p.slot: p.sample[1] for p in group}
                level = level.split("$")[0].lower()
                presence, elapsed = None, None
                if tick >= DROP:
                    presence = list(map(int, (scratch/"presence.txt").read_text().split()))
                    elapsed = time.monotonic()-start if tick > DROP else 0
                stream.write(json.dumps([t, level, first, roster, ids, int(parts["ACTIVE"][0]),
                                         samples, sparse.fingerprint(parts), elapsed, presence])+"\n")
                current = tick
                if tick == DROP:
                    original = list(ids)
                    old = clients.pop(0)
                    ticket = old.token
                    start = time.monotonic()
                    await old.close()  # Transport loss, never LEAVE.
                if HELD <= tick <= RETURN:
                    require(presence == [14, *original] and elapsed < HOLD_SECONDS, "Lost P1 reservation")
                if tick == RETURN and case == "resume":
                    pending = await sparse.Peer.connect(address, resume=ticket)
                    clients.append(pending)
                    first_row = await asyncio.wait_for(resume(pending, ticket), 3)
                    require(first_row[0] > tick, "Stale P1 snapshot")
                    record.update(joined=first_row[0], rotated=True)
                if tick > RETURN and resolved is None:
                    if case == "resume" and presence == [15, *original] and pending is None:
                        require(elapsed < HOLD_SECONDS, "P1 returned too late")
                        resolved = tick
                    elif case == "expire" and presence == [14, 0, *original[1:]]:
                        require(elapsed >= HOLD_SECONDS, "Premature P1 expiry")
                        await expired(address, ticket)
                        record.update(expired_rejected=True)
                        resolved = tick
                    if resolved:
                        record.update(resolved=resolved)
                        (folder/"reservation.json").write_text(json.dumps(record))
                        plan = list(schedule(case, resolved))
                    else:
                        require(elapsed < HOLD_SECONDS+3, "P1 hold never resolved")
                if level != "mapmonde" and tick >= first+59:
                    return
        raise RuntimeError("Missing common native arrival")
    finally:
        if sender:
            sender.cancel()
            await asyncio.gather(sender, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in clients), return_exceptions=True)


def reservation(rows, record):
    """Distinguish occupied identity, socket generation and actor readiness."""
    case, resolved = record["case"], record["resolved"]
    initial = rows[0][4]
    require(case in CASES and record["drop"] == DROP and RETURN < resolved < len(rows)-30 and
            len(initial) == len(set(initial)) == 4 and min(initial) > 0, "Invalid reservation history")
    vacant = [0, *initial[1:]]
    joined = record.get("joined")
    if case == "resume":
        require(record.get("rotated") is True and joined and RETURN < joined <= resolved,
                "Missing authenticated P1 return")
        leases = rows[resolved+29][4]
        require(leases[0] > max(initial) and leases[1:] == initial[1:], "Unrotated P1 lease")
    else:
        require(joined is None and record.get("expired_rejected") is True, "Missing expired ticket rejection")
        leases = vacant
    last = 0
    for tick, row in enumerate(rows, 1):
        t, _, _, roster, ids, active, samples, _, elapsed, presence = row
        connected = tick <= DROP or (joined and tick >= joined)
        require(t == tick and set(samples) == set("1234" if connected else "234") and
                active in (14, 15) and ids[1:] == initial[1:] and roster == (15 if ids[0] else 14),
                f"Lost peer at {tick}")
        if tick <= DROP:
            require(ids == initial and active == 15, "Not a live four-player start")
            if tick == DROP:
                require(presence == [15, *initial] and elapsed == 0, "Wrong P1 at drop")
            continue
        require(last <= elapsed and presence[2:] == initial[1:], "Invalid hold clock or guest ownership")
        last = elapsed
        if tick < HELD:
            require(ids[0] in (0, initial[0]) and presence in ([15, *initial], [14, *initial]),
                    "Unclaimed disconnect")
        elif tick <= RETURN or case == "expire":
            require(ids == vacant and active == 14, "P1 active during hold")
            if tick < resolved:
                require(presence == [14, *initial] and (tick > RETURN or elapsed < HOLD_SECONDS),
                        "Missing retained P1 identity")
            else:
                require(presence == [14, *vacant] and elapsed >= HOLD_SECONDS, "Early or false expiry")
        else:
            require(ids[0] in (0, leases[0]) and presence in ([14, *initial], [15, *initial]),
                    "P1 replacement instead of resume")
            if tick >= resolved:
                require(presence == [15, *initial], "P1 lost after return")
            if tick >= resolved+30:
                require(ids == leases and active == 15, "No stable resumed P1")
    if case == "expire":
        require(HOLD_SECONDS-.5 <= rows[resolved-2][8] <= rows[resolved-1][8] <= HOLD_SECONDS+1,
                "No observed eight-second expiry boundary")
    else:
        require(rows[resolved-1][8] < HOLD_SECONDS, "Late P1 resume")
    return initial, leases


def controls(rows, frames, record, boundary, counter, commands):
    initial, leases = reservation(rows, record)
    case, resolved = record["case"], record["resolved"]
    driver = CASES[case]
    owners = initial if driver == 1 else [0, *initial[1:]]
    plan = list(schedule(case, resolved))
    inputs = {}
    for seat, seq, source, key in commands:
        # Client sequence numbers restart on RESUME; the native owner does not.
        generation = (initial if source <= DROP else leases)[seat-1]
        require(1 <= seat <= 4 and generation and seq > 0 and 0 < source <= len(rows) and
                (seat != 1 or source <= DROP or source >= record["joined"]) and
                (generation, seq) not in inputs and key == sparse.command(plan, source, seat),
                "Invalid timed input")
        inputs[generation, seq] = (source, key)
    positions, pulses, neutral = {}, [], {}
    previous, credit, tick = None, False, 0
    for tick, (row, frame) in enumerate(zip(rows, frames), 1):
        _, level, first, _, ids, active, samples, digest, _, _ = row
        on_hub = tick <= boundary
        actual = list(map(int, frame[b"OWNERS"]))
        require(actual[1:] == initial[1:] and actual[0] in (0, initial[0]), "Changed native owner")
        if tick <= DROP or HELD <= tick <= RETURN or tick >= resolved+30 or (driver == 2 and tick >= HELD):
            require(actual == ([initial[0] if active == 15 else 0]+initial[1:]), "Wrong native presence")
        parts = {k: [v.decode("ascii") for v in frame[k.encode()]] for k in sparse.SHARED if k.encode() in frame}
        parts["LIFE"] = parts["LIFE"][:1]
        require((level, first) == (("mapmonde", 1) if on_hub else (DOOR.level, boundary+1)) and
                digest == sparse.fingerprint(parts) and parts["LIFE"] == ["0"] and parts["STATE"][3] == "1"
                and parts["EXTRA"][0] == "12" and (not on_hub or parts["SCENE"] == parts["EGATE"] == ["0"]),
                f"Disagreement, lock or death at {tick}")
        if tick != boundary or "CELLS" in parts or "FLAGS" in parts:
            flags, cells = list(map(int, parts["FLAGS"])), list(map(int, parts["CELLS"]))
            hub.inventory(flags[3], cells)
            require((flags[0], flags[2]) == ((0, 4) if tick < counter else (2, 0))
                    and cells[26] == 384 and cells[43] == 16252928, "Changed replay inventory")
        keys = list(map(int, parts["KEYS"][:4]))
        if not on_hub:
            require(not any(keys), "Input crossed the native boundary")
            if parts["CREDIT"] == ["5", "0", "5"]:
                credit = True
            else:
                require(not credit and parts["CREDIT"] == ["0", "0", "-1"], "Wrong replay credit")
            continue
        positions[tick] = tuple(map(float, parts["STATE"][:3]))
        if not any(keys):
            previous = None
            for seat in (1, 2, 3, 4):
                if not samples.get(str(seat)):
                    continue
                generation, seq = map(int, frame[b"SAMPLES"][2*seat-2:2*seat])
                source, sent = inputs.get((generation, seq), (-1, -1))
                if (seq == samples[str(seat)] and generation == ids[seat-1] and
                        sent == 0 and 0 < tick-source <= INPUT_AGE):
                    neutral.setdefault(generation, []).append((tick, seq, source))
            continue
        require(sum(bool(key) for key in keys) == 1, "Overlapping controls")
        index = next(i for i, key in enumerate(keys) if key)
        seat, key = index+1, keys[index]
        generation, seq = map(int, frame[b"SAMPLES"][2*index:2*index+2])
        source, sent = inputs.get((generation, seq), (-1, -1))
        require(generation == ids[index] != 0 and actual[index] == initial[index] and
                samples.get(str(seat)) == seq and sent == key and 0 < tick-source <= INPUT_AGE,
                f"Unacknowledged or stale input at {tick}")
        if previous:
            require(previous == keys, "Missing neutral release")
            pulses[-1][1] = tick
            continue
        require(len(pulses) < len(plan), "Extra pulse")
        start, duration, player, mask = plan[len(pulses)]
        require((player, mask) == (seat, key) and start <= source < start+duration, "Wrong seat or pulse")
        armed = neutral.pop(generation, [])
        require(armed and tick-armed[-1][0] <= 15 and seq > armed[-1][1] and source > armed[-1][2],
                f"No fresh timed neutral before P{seat} at {tick}")
        if start == resolved+145:
            fresh = {s for _, _, s in armed if s > resolved}
            require(len(fresh) >= 3 and max(fresh)-min(fresh) >= 30, "Missing post-handoff neutral period")
        if key == 32:
            require(any(i.startswith(b"84,murfy,SDZ_MurfyMM,") for i in frame[b"WORLD"][4:]),
                    "Missing live Murfy")
        if start == resolved+900:
            sparse.marker(frame, DOOR)
        pulses.append([tick, tick, key])
        previous = keys
    require(tick == len(rows) >= boundary+60 and credit and not previous and len(pulses) == len(plan)
            and pulses[0][1] < DROP and pulses[5][1] < RETURN, "Incomplete challenge or arrival")
    # First Space belongs to P1. Five held-period probes and one post-handoff
    # challenger must be rejected; the final seven pulses belong to the driver.
    return owners, positions, [pulses[0], *pulses[7:]], pulses[1:7]


def native(visit, events, clock, positions, accepted, rejected):
    false_edges = set()

    def observe():
        for line in events:
            _, stamp, actor, _, name, value = line.split()
            if name == "eCond_JustPressedBut" and value == "0":
                false_edges.add((int(stamp), int(actor)))
            yield line

    proof = sparse.native(visit, observe(), clock, positions, accepted, DOOR)
    require(proof["confirmations"][0] < DROP < RETURN < proof["confirmations"][1],
            "Drop outside the dialogue")
    for tick, _, key in rejected:
        if key in (32, 16):
            require((clock[tick], 84 if key == 32 else 34) in false_edges,
                    f"Missing native refusal at {tick}")
    return proof


def audit(folder):
    sparse.provenance(folder, DOOR)
    probe = json.loads((folder/"probe.json").read_bytes())
    record = json.loads((folder/"reservation.json").read_bytes())
    case = record["case"]
    require(probe["driver"] == CASES[case], "Wrong final driver")
    paths, (visit, destination) = hub.visits(folder, DOOR)
    boundary = visit["boundary"]["tick"]
    rows = [json.loads(line) for line in (folder/"receipts.jsonl").read_text().splitlines()]
    clock = hub.clocks(paths, 1, len(rows), boundary, DOOR)
    counter = [(t, k[5:]) for _, t, k in visit["rows"] if k[1:5] == (83, 3, 32, 0)]
    require(counter and counter[:2] == [(counter[0][0], (1, 3)), (counter[0][0], (3, 2))],
            "Missing native counter initialization")
    change = next(t for t in range(2, boundary) if clock[t] == counter[0][0])
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream, (folder/"inputs.jsonl").open() as inputs:
        owners, positions, accepted, rejected = controls(rows, hub.host_frames(stream, 1, len(rows)),
            record, boundary, change, map(json.loads, inputs))
    with paths[0].with_suffix(".trace.ai").open() as events:
        proof = native(visit, events, clock, positions, accepted, rejected)
    guard = folder/"hub.guard.log"
    if case == "resume":
        require(hub.guard(guard, clock[boundary], owners, DOOR), "Missing full-party guard")
    else:
        sparse.check_guard(guard.read_text().splitlines(), clock[boundary], owners, DOOR)
    before, after = hub.saved(sparse.SOURCE, True), hub.saved(folder, True)
    hub.committed(folder, before, after, boundary, DOOR)
    hub.check_receipts(folder, "ENTRY Mapmonde PLAYER", "ENTRY "+after[0].level+" PLAYER", revisit=after[2])
    require(destination["rows"][0][1] <= clock[len(rows)], "No native destination frames")
    return dict(case=case, source=sparse.SOURCE.name, host_sha256=probe["host_sha256"],
                driver=CASES[case], owners=owners, generations=rows[-1][4], rejected=rejected,
                drop=DROP, resolved=record["resolved"], elapsed=rows[record["resolved"]-1][8],
                marker=DOOR.marker, unlock=DOOR.unlock, destination=after[0].level,
                revision=after[0].revision, shared_ticks=len(rows), forward_progress=False, **proof)


async def record(case):
    digest = host_hash(HOST)
    folder = Path(tempfile.mkdtemp(prefix=f"hub-reservation-{case}-", dir=sparse.EVIDENCE))
    print("Evidence", folder, flush=True)
    sparse.stage(folder, CASES[case], DOOR, digest)
    save = folder/"campaign.json"
    args = host.parse_args(["--story", "--players", "4", "--capacity", "4", "--bind", "127.0.0.1",
                            "--port", "0", "--campaign", str(save), "--record-world",
                            "--trace-dir", str(folder)])
    original_env, original_map = host.engine_environment, host.next_map

    def watch(*a, **kw):
        env = original_env(*a, **kw)
        env.update(OSO_AI_WATCH="13,14,34,35,83,84,96", OSO_HUB_GUARD_LOG=str(folder/"hub.guard.log"))
        return env

    def changing(box, *a, **kw):
        for name in ("checkpoint-state.entry", "checkpoint-state.exit", "transition.txt",
                     "transition-entry.txt", "exit-proof.txt"):
            shutil.copyfile(box/name, folder/name)
        return original_map(box, *a, **kw)

    with tempfile.TemporaryDirectory(prefix="hub-reservation-") as tmp, host.campaign_writer(save), \
            patch.object(host, "engine_environment", watch), patch.object(host, "next_map", changing):
        scratch, closed = Path(tmp), asyncio.Event()
        engine = asyncio.create_task(host.session(scratch, args, closed))
        try:
            await asyncio.wait_for(play(engine, args, folder, scratch, case), 150)
        finally:
            closed.set()
            try:
                await engine
            finally:
                for name in ("checkpoint.log", "collectibles.entry", "wipe.txt", "campaign-rules-error.txt"):
                    if (scratch/name).exists():
                        shutil.copyfile(scratch/name, folder/name)
    require(host_hash(HOST) == digest, "Host changed during probe")
    report = audit(folder)
    (folder/"result.json").write_text(json.dumps(report, indent=2))
    print("PASS hub reservation", json.dumps(report), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--case", choices=CASES)
    args = cli.parse_args()
    if args.audit:
        if args.case:
            cli.error("--case requires --record")
        print(json.dumps(audit(args.audit)))
    else:
        for case in [args.case] if args.case else CASES:
            asyncio.run(record(case))
