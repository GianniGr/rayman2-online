"""Private restored Mapmonde probe. Only --record starts a loopback host.

python -B -m qa.sparse_hub --record [--driver 2] [--route replay]
python -B -m qa.sparse_hub --audit CAPTURE
"""
import argparse
import asyncio
import hashlib
import json
import math
import shutil
import tempfile
from pathlib import Path
from unittest.mock import patch

from campaign.compile_events import require
from net import host
from net.server import HOLD_SECONDS, INPUT_AGE
from qa import hub_controls, hub_destination as hub
from qa.map_matrix import MatrixClient, SUBSCRIBE
from qa.parallel_live import HOST, ROOT, host_hash


EVIDENCE = ROOT/"buildlogs/evidence"
SOURCE = EVIDENCE/"upper-scene-bam5o4pv"
CHECKPOINT = EVIDENCE/"five-lum-restored-_rtwzvb6"
ORIGIN = EVIDENCE/"five-lum-l00j6zx2"
DOORS = {d.mode: d for d in (hub.REPLAY, hub.ONWARD)}
LEAVE, SETTLED = 300, 360
SHARED = ("LIFE", "SCENE", "EGATE", "KEYS", "STATE", "EXTRA", "CREDIT", "FLAGS", "CELLS", "WORLD")


def schedule(driver, door):
    """(wire start, duration, seat, mask). Challenge the election before each action."""
    require(driver in (2, 3, 4), "Expected P2, P3 or P4")
    if driver < 4:
        yield 450, 10, driver+1, 32
    for start in range(520, 871, 70):
        yield start, 10, driver, 32
    if driver < 4:
        yield 960, 90, driver+1, 1
        yield 1150, 12, driver+1, 16
    if door == hub.REPLAY:
        yield 1280, 90, driver, 1
    yield 1660, 12, driver, 16


def command(plan, tick, seat):
    return next((key for start, duration, player, key in plan
                 if player == seat and start <= tick < start+duration), 0)


def stage(folder, driver, door, digest):
    files = {}
    for path in SOURCE.glob("campaign.json*"):
        if path.is_file() and not path.name.endswith(".lock"):
            with (folder/path.name).open("xb") as target:
                target.write(path.read_bytes())
            files[path.name] = host_hash(folder/path.name)
    probe = dict(source=SOURCE.name, files=files, synthetic=False, mode="sparse-"+door.mode,
                 driver=driver, host_sha256=digest)
    with (folder/"probe.json").open("x") as stream:
        json.dump(probe, stream)
    provenance(folder, door)
    require(hub.saved(folder, True)[0].revision == 4, "Expected private revision 4")


def provenance(folder, door):
    require(not hub.staged(folder, SOURCE, "sparse-"+door.mode), "Synthetic hub")
    source = hub_controls.earned_source(folder, SOURCE, CHECKPOINT, ORIGIN)
    require(source["exit_tick"] == 18072 and source["scene"] == 12024, "Wrong restored transfer")


def fingerprint(parts):
    # LIFE clocks are recipient-specific. MatrixClient already keeps only the mask.
    return hashlib.sha256(json.dumps([parts.get(k) for k in SHARED],
                                     separators=(",", ":")).encode()).hexdigest()


class Peer(MatrixClient):
    """Keep the per-recipient acknowledgement out of the common snapshot."""
    timed = False
    sample = None

    async def negotiate(self):
        self.writer.write(b"TIMED\nSAMPLES\n"+SUBSCRIBE+b"FLAGS\nCELLS\nCREDITS\n")
        await self.writer.drain()
        require(await super()._line() == b"TIMED 1\n", "Missing TIMED negotiation")
        self.timed = True

    async def _line(self):
        while True:
            line = await super()._line()
            if line.startswith(b"SAMPLE "):
                _, t, seq = line.split()
                self.sample = (int(t), int(seq))
            else:
                return line

    async def submit(self, tick, key, stream):
        require(self.timed and 0 < tick <= self.last.get(b"WORLD", 0), "No timed WORLD source")
        self.seq += 1
        self.writer.write(f"INPUTT {self.seq} {key} {tick}\n".encode("ascii"))
        await self.writer.drain()
        stream.write(json.dumps([self.slot, self.seq, tick, key])+"\n")


async def play(engine, args, folder, scratch, plan, driver):
    clients = []
    sender = None
    current = 0
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in range(1, 5):
            peer = await Peer.connect(f"127.0.0.1:{args.port}", claim=True)
            clients.append(peer)
            require(peer.slot == seat and peer.token, "Unclaimed or unexpected seat")
            await asyncio.wait_for(peer.negotiate(), 3)

        async def heartbeat():
            # The relay needs fresh inputs even between engine processes.
            with (folder/"inputs.jsonl").open("x") as stream:
                while True:
                    for peer in clients[:]:
                        if peer not in clients:
                            continue
                        if not current:
                            # The host waits for all four ready seats before the first WORLD.
                            await peer.send_extended(0)
                        else:
                            await peer.submit(current, command(plan, current, peer.slot), stream)
                    await asyncio.sleep(.05)

        sender = asyncio.create_task(heartbeat())
        neutral = set()
        with (folder/"receipts.jsonl").open("x") as stream:
            for tick in range(1, 2301):
                if sender.done():
                    await sender
                rows = await asyncio.gather(*(p.snapshot() for p in clients))
                require(rows.count(rows[0]) == len(rows), f"Peer disagreement at {tick}")
                t, level, first, roster, ids, parts = rows[0]
                require(t == tick and all(p.sample and p.sample[0] == t for p in clients), f"Gap at {tick}")
                samples = {p.slot: p.sample[1] for p in clients}
                level = level.split("$")[0].lower()
                stream.write(json.dumps([t, level, first, roster, ids, int(parts["ACTIVE"][0]),
                                         samples, fingerprint(parts)])+"\n")
                current = tick
                if tick == LEAVE:
                    leaving = asyncio.get_running_loop().time()
                    departing = clients[:driver-1]
                    del clients[:driver-1]
                    await asyncio.gather(*(p.leave() for p in departing))
                if tick == SETTLED:
                    # OWNERS omits reserved actors. Only the relay's presence record
                    # distinguishes a genuine vacancy from an eight-second hold.
                    presence = list(map(int, (scratch/"presence.txt").read_text().split()))
                    elapsed = asyncio.get_running_loop().time()-leaving
                    (folder/"leave.json").write_text(json.dumps(dict(seats=[p.slot for p in departing],
                        requested=LEAVE, observed=tick, elapsed=elapsed, presence=presence)))
                    vacancy(folder, driver, ids)
                if SETTLED < tick < plan[0][0]:
                    require(parts["KEYS"][:4] == ["0"]*4, "Input before neutral arming")
                    if samples[driver]:
                        neutral.add(samples[driver])
                    if tick == plan[0][0]-1:
                        require(len(neutral) >= 3, "Missing fresh neutral SAMPLE receipts")
                if level != "mapmonde" and tick >= first+59:
                    return
        raise RuntimeError("No native hub departure and common arrival within 2300 ticks")
    finally:
        if sender:
            sender.cancel()
            await asyncio.gather(sender, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in clients), return_exceptions=True)


async def record(driver, door):
    digest = host_hash(HOST)
    folder = Path(tempfile.mkdtemp(prefix=f"sparse-hub-p{driver}-{door.mode}-", dir=EVIDENCE))
    print("Evidence", folder, flush=True)
    stage(folder, driver, door, digest)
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

    with tempfile.TemporaryDirectory(prefix="sparse-hub-") as tmp, host.campaign_writer(save), \
            patch.object(host, "engine_environment", watch), patch.object(host, "next_map", changing):
        scratch, closed = Path(tmp), asyncio.Event()
        engine = asyncio.create_task(host.session(scratch, args, closed))
        try:
            await asyncio.wait_for(play(engine, args, folder, scratch, list(schedule(driver, door)), driver), 150)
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
    print("PASS sparse hub", json.dumps(report), flush=True)


def roster(tick, ids, active, sockets, owners, initial, driver):
    required = 16-(1 << (driver-1))
    expected = 15 if tick <= LEAVE else required
    for mask, values in ((sockets, ids), (active, owners)):
        require(mask & expected == expected and len(values) == 4 and
                all(v == original if expected & (1 << i) else v in (0, original)
                    for i, (v, original) in enumerate(zip(values, initial))),
                f"Lost or replaced seat at {tick}")
        if tick <= LEAVE or tick >= SETTLED:
            require(mask == expected and list(values) == [v if expected & (1 << i) else 0
                    for i, v in enumerate(initial)], f"Wrong vacancy at {tick}")


def vacancy(folder, driver, sparse):
    leave = json.loads((folder/"leave.json").read_text())
    require(leave["seats"] == list(range(1, driver)) and leave["requested"] == LEAVE and
            leave["observed"] == SETTLED and 0 <= leave["elapsed"] < HOLD_SECONDS and
            not any(sparse[:driver-1]) and all(sparse[driver-1:]) and
            leave["presence"] == [16-(1 << (driver-1)), *sparse], "Reserved or replaced relay owner")


def check_guard(lines, native, owners, door):
    require(len(lines) == 7, "Missing or repeated guard")

    def fields(line, prefix):
        parts = line.split()
        require(parts[:len(prefix)] == prefix, "Wrong guard event or native tick")
        pairs = parts[len(prefix):]
        result = dict(pair.split("=", 1) for pair in pairs)
        require(len(result) == len(pairs), "Duplicate guard field")
        return result

    mask = str(sum(1 << i for i, owner in enumerate(owners) if owner))
    verdict = fields(lines[0], ["GUARD", str(native)])
    require(verdict.get("literal", "").lower() in ("-", door.level) and
            all(verdict.get(k) == v for k, v in dict(mode="9", active=mask, combat=mask, dead="0",
                deaths="0", live="0", allow="1", lock="0", autosave="1").items()), "Wrong sparse guard")
    clones = set()
    for seat, owner in enumerate([0, *owners]):
        actor = fields(lines[seat+1], ["ACTOR"])
        bound = int(not seat or bool(owner))
        require(actor["seat"] == str(seat) and actor["owner"] == str(owner) and
                actor["bound"] == actor["matrix"] == str(bound) and actor["main"] == "0" and
                actor["caller"] == str(int(not seat)) and actor["terminal"] == "0" and actor["hp"] == "0/0",
                f"Wrong guard binding P{seat}")
        uid = int(actor["id"])
        if bound:
            require(int(actor["flags"]) & 5 == 4, "Inactive guard actor")
        if not seat:
            require(uid == door.marker and actor["family"] == "11:pastille" and
                    actor["model"] == "12:YAM_Pastille", "Wrong native caller")
        elif owner:
            require(uid in range(65537, 65540) and uid not in clones and
                    actor["family"] == "9:Lums" and actor["model"] == "14:YAM_Lums", "Wrong guest cursor")
            clones.add(uid)
        else:
            require(uid == 0, "Absent seat still bound")
    require(fields(lines[-1], ["RETURN", str(native)]) == {"mode": "6", "changing": "1"},
            "Missing native change-level return")


def marker(frame, door):
    cell, bit = divmod(door.unlock-1, 32)
    require(int(frame[b"CELLS"][cell]) & (1 << bit), "Missing live marker unlock")
    matches = [item.split(b",") for item in frame[b"WORLD"][4:]
               if item.startswith(f"{door.marker},pastille,YAM_Pastille,".encode())]
    require(len(matches) == 1 and int(matches[0][3]) & 5 == 4 and matches[0][4:6] == [b"0", b"0"] and
            math.dist(tuple(map(float, matches[0][6:9])), door.position) < .001, "Wrong live marker")


def wire(folder, rows, stream, boundary, driver, door, counter):
    plan = list(schedule(driver, door))
    inputs = {}
    for line in (folder/"inputs.jsonl").read_text().splitlines():
        seat, seq, source, key = json.loads(line)
        require(1 <= seat <= 4 and seq > 0 and 0 < source <= len(rows) and (seat, seq) not in inputs and
                key == command(plan, source, seat), "Invalid submitted input")
        inputs[seat, seq] = (source, key)
    initial = rows[0][4]
    require(len(set(initial)) == 4 and min(initial) > 0, "Missing initial owners")
    sparse = [0]*(driver-1)+initial[driver-1:]
    vacancy(folder, driver, sparse)
    pulses, positions = [], {}
    previous = None
    neutral = set()
    armed = None
    tick = 0
    credit = False
    for tick, (row, frame) in enumerate(zip(rows, hub.host_frames(stream, 1, len(rows))), 1):
        t, level, first, sockets, ids, active, samples, digest = row
        on_hub = tick <= boundary
        require(t == tick and (level, first) == (("mapmonde", 1) if on_hub else (door.level, boundary+1))
                and set(samples) == {str(i) for i in range(1 if tick <= LEAVE else driver, 5)},
                f"Wrong peer group or level at {tick}")
        owners = list(map(int, frame[b"OWNERS"]))
        roster(tick, ids, active, sockets, owners, initial, driver)
        parts = {k: [v.decode("ascii") for v in frame[k.encode()]] for k in SHARED if k.encode() in frame}
        parts["LIFE"] = parts["LIFE"][:1]
        require(fingerprint(parts) == digest and parts["LIFE"] == ["0"] and
                parts["STATE"][3] == "1" and (LEAVE < tick < SETTLED or int(parts["EXTRA"][0]) == active & 12)
                and (not on_hub or parts["SCENE"] == parts["EGATE"] == ["0"]),
                f"Host disagreement, death or lock at {tick}")
        if tick != boundary or "CELLS" in parts or "FLAGS" in parts:
            flags, cells = list(map(int, parts["FLAGS"])), list(map(int, parts["CELLS"]))
            hub.inventory(flags[3], cells)
            if door == hub.REPLAY:
                require((flags[0], flags[2]) == ((0, 4) if tick < counter else (2, 0))
                        and cells[26] == 384 and cells[43] == 16252928, "Changed replay inventory")
        held = [(i, int(key)) for i, key in enumerate(parts["KEYS"][:4], 1) if int(key)]
        if not on_hub:
            require(not held, "Input crossed the native boundary")
            if door == hub.REPLAY:
                if parts["CREDIT"] == ["5", "0", "5"]:
                    credit = True
                else:
                    require(not credit and parts["CREDIT"] == ["0", "0", "-1"], "Wrong replay credit")
            continue
        # GameEng.c publishes hMainChar's matrix first even with P1 empty.
        # STATE[4:] may just repeat it when P2 is also absent.
        positions[tick] = tuple(map(float, parts["STATE"][:3]))
        if tick > SETTLED and not held and samples[str(driver)]:
            generation, seq = map(int, frame[b"SAMPLES"][2*driver-2:2*driver])
            source, sent = inputs.get((driver, seq), (-1, -1))
            require(generation == sparse[driver-1] and seq == samples[str(driver)] and
                    sent == 0 and 0 < tick-source <= INPUT_AGE, f"Bad neutral receipt at {tick}")
            if source >= SETTLED:
                armed = tick, seq, source
                if tick < plan[0][0]:
                    neutral.add(source)
        if held:
            require(len(held) == 1 and tick > SETTLED, "Unexpected or overlapping input")
            seat, key = held[0]
            generation, seq = map(int, frame[b"SAMPLES"][2*seat-2:2*seat])
            source, sent = inputs.get((seat, seq), (-1, -1))
            require(generation == owners[seat-1] != 0 and samples.get(str(seat)) == seq and
                    sent == key and 0 < tick-source <= INPUT_AGE, f"Unacknowledged input at {tick}")
            if not previous:
                require(len(pulses) < len(plan), "Extra pulse")
                start, duration, player, mask = plan[len(pulses)]
                require((seat, key) == (player, mask) and start <= source < start+duration,
                        f"Unexpected pulse at {tick}")
                if seat == driver:
                    require(len(neutral) >= 3 and max(neutral)-min(neutral) >= 30 and armed and
                            tick-armed[0] <= 15 and seq > armed[1] and source > armed[2],
                            f"Delegate lacks fresh neutral arming at {tick}")
                    armed = None
                pulses.append([tick, tick])
                if key == 32:
                    require(any(i.startswith(b"84,murfy,SDZ_MurfyMM,") for i in frame[b"WORLD"][4:]),
                            "Missing live Murfy")
                if seat == driver and key == 16:
                    marker(frame, door)
            else:
                require(held == previous, "Missing neutral release")
                pulses[-1][1] = tick
        previous = held
    require(len(positions) == boundary and tick == len(rows) >= boundary+60 and
            not previous and len(pulses) == len(plan) and (door != hub.REPLAY or credit),
            "Incomplete inputs, release or arrival")
    return sparse, positions, [(start, end, mask) for (start, end), (_, _, seat, mask) in zip(pulses, plan)
                               if seat == driver]


def native(visit, events, clock, positions, presses, door):
    confirmations = [t for t, _, key in presses if key == 32]
    jump, = [t for t, _, key in presses if key == 16]
    boundary = visit["boundary"]["tick"]
    buttons, calls, text = [], [], []
    for line in events:
        level, local, actor, _, name, value = line.split()
        require(level == "Mapmonde", "Unexpected AI map")
        if name == "eCond_JustPressedBut" and value == "1" and actor in ("84", "34"):
            buttons.append((int(local), int(actor)))
        if name == "eProc_ChangeMap":
            calls.append((int(local), int(actor)))
        if name == "eFunc_TextAffiche" and actor == "84":
            text.append(int(local))
    require(len(confirmations) == 6 and text and min(text) <= clock[confirmations[0]] and
            buttons == [(clock[t], 84) for t in confirmations]+[(clock[jump], 34)],
            "Unmatched native Murfy or Jump edge")
    require(calls == [(clock[boundary], door.marker)], "Wrong native ChangeMap")

    def edges(actor, family, model):
        return [(t, key[5:]) for _, t, key in visit["rows"]
                if t >= clock[SETTLED] and key[1:5] == (actor, family, model, 0)]

    guide = edges(84, 28, 33)
    require(len(guide) >= 2 and guide[0][1] == (3, 4) and guide[0][0] <= clock[confirmations[0]]
            and guide[1] == (clock[confirmations[-1]], (4, 5)), "No native dialogue release")
    cursor, controller = edges(35, 9, 14), edges(34, 12, 13)
    selected = edges(door.marker, 11, 12)
    require(len(controller) >= 2 and controller[-2] == (clock[jump], (2, 4)) and
            controller[-1][1] == (4, 5) and clock[jump] < controller[-1][0] <= clock[boundary] and
            selected and selected[-1][1] == (2, 3) and clock[jump] <= selected[-1][0] <= clock[boundary],
            "Missing controller or marker selection")
    up, release = next(((t, end) for t, end, key in presses if key == 1), (None, None))
    require(all(math.dist(positions[t], hub.ONWARD.position) < .001 for t in range(SETTLED, up or jump+1)),
            "Fixed cursor left marker 14 without authority")
    if door == hub.REPLAY:
        require(up and confirmations[-1] < up < jump and len(controller) == 4 and len(cursor) == 2 and
                all([e for _, e in pair] == [(2, 3), (3, 2)] and
                    clock[up] <= pair[0][0] <= clock[release] and pair[0][0] < pair[1][0] < clock[jump]
                    for pair in (cursor, controller[:2])),
                "Missing fixed 35 or controller 34 navigation")
        require(sum(1 < math.dist(positions[t], hub.ONWARD.position) < 11 for t in range(up, release+1)) >= 3 and
                all(math.dist(positions[t], door.position) < .001 for t in range(jump-1, jump+1)),
                "Missing physical fixed cursor traversal 14->13")
    else:
        require(not up and not cursor and len(controller) == 2, "Unexpected fixed cursor navigation")
    return dict(confirmations=confirmations, up=up, cursor35=cursor, jump=jump, exit_tick=boundary)


def audit(folder):
    probe = json.loads((folder/"probe.json").read_bytes())
    driver, door = probe["driver"], DOORS[probe["mode"].split("-", 1)[1]]
    provenance(folder, door)
    paths, (visit, destination) = hub.visits(folder, door)
    boundary = visit["boundary"]["tick"]
    rows = [json.loads(line) for line in (folder/"receipts.jsonl").read_text().splitlines()]
    clock = hub.clocks(paths, 1, len(rows), boundary, door)
    counter = [(t, k[5:]) for _, t, k in visit["rows"] if k[1:5] == (83, 3, 32, 0)]
    require(counter and counter[:2] == [(counter[0][0], (1, 3)), (counter[0][0], (3, 2))],
            "Missing native counter initialization")
    change = next(t for t in range(2, boundary) if clock[t] == counter[0][0])
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream:
        owners, positions, presses = wire(folder, rows, stream, boundary, driver, door, change)
    with paths[0].with_suffix(".trace.ai").open() as events:
        proof = native(visit, events, clock, positions, presses, door)
    check_guard((folder/"hub.guard.log").read_text().splitlines(), clock[boundary], owners, door)
    before, after = hub.saved(SOURCE, True), hub.saved(folder, door == hub.REPLAY)
    hub.committed(folder, before, after, boundary, door)
    hub.check_receipts(folder, "ENTRY Mapmonde PLAYER", "ENTRY "+after[0].level+" PLAYER",
                       revisit=after[2] if door == hub.REPLAY else None)
    require(destination["rows"][0][1] <= clock[len(rows)], "No native destination frames")
    return dict(source=SOURCE.name, host_sha256=probe["host_sha256"], driver=driver, owners=owners,
                marker=door.marker, unlock=door.unlock, destination=after[0].level, revision=after[0].revision,
                shared_ticks=len(rows), forward_progress=False, **proof)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--driver", type=int, choices=(2, 3, 4))
    cli.add_argument("--route", choices=DOORS)
    args = cli.parse_args()
    if args.audit:
        if args.driver or args.route:
            cli.error("--driver and --route are recording options")
        print(json.dumps(audit(args.audit)))
    else:
        for driver in [args.driver] if args.driver else (2, 3, 4):
            for door in [DOORS[args.route]] if args.route else DOORS.values():
                asyncio.run(record(driver, door))
