"""Learn_30 #48 -> #73 -> Learn_31, with a casualty at ChangeMap.

python -B -m qa.survivor_live --archives
python -B -m qa.survivor_live --record guest [--gate PATH_TO_learn30-gate-pq0bng2d]
python -B -m qa.survivor_live --record fixed
python -B -m qa.survivor_live --audit DIRECTORY

Only --record launches. The old primary is a starting position, not health
evidence. All damage, returns and the actual transfer must happen thereafter
on the same four claimed sockets. No save generation or field overrides.
"""
import argparse
import asyncio
from collections import Counter, deque
from contextlib import contextmanager, redirect_stdout
from dataclasses import asdict
import filecmp
from hashlib import sha256
import io
import json
import math
import os
from pathlib import Path
import re
import shutil
import tempfile
from unittest.mock import patch

from net import host
from net.client import Client
from net.protocol import frame_key
from net.server import INPUT_AGE
from qa import health_handoff as health, learn30_exit as route
from qa.astro_route import INPUT_LIFETIME, relay_inputs, story_poll
from qa.checkpoint_live import world_fields
from qa.controls_live import Frame, IDLE
from qa.health_handoff import require
from qa.learn30_route import hashes
from qa.shell_flight import SEATS, hp, pose, rows


SOURCE, TARGET = "Learn_30", "Learn_31"
GATE = health.EVIDENCE/"learn30-gate-pq0bng2d"
# Hash of the complete, sorted filename -> SHA256 map (not a user manifest).
SEED = "a9b967545ffb97282ea6046a4e9bba6c805d3e1b2807c4b50dd7777c94bafbfa"
# The host debits published ticks across both processes. The launcher also
# counts loading frames. Allow for the long overlapping idle-clip wait after
# P2's second placement (1,150 ticks in the first r20 guest recording).
BASE, LIMIT = 5084, 8400
END = BASE+LIMIT
MIN_ARRIVAL = 400
PULSE_START, PULSE_PERIOD, PULSE_WIDTH = 150, 60, 24
CASUALTY = {"guest": 3, "fixed": 1}
OWNERS = ["1", "2", "3", "4"]
AXIS = 16385
PACED = "paced-v1"
SUBSCRIBE = (b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\nEXTRA\n"
             b"KEYS\nHEALTH\nSCENES\nGATES\nHEADING\nCREDITS\nFLAGS\nCELLS\nVEHICLE\n")
CHANNELS = ("LIFE", "CREDIT", "FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA",
            "KEYS", "ACTIVE", "VEHICLE", "SAMPLE", "STATE", "WORLD")
FORBIDDEN = ("wipe.txt", "wipe-evidence.bin", "wipe-applied.bin", "campaign-rules-error.txt",
             "DIAGNOSTIC-SYNTHETIC.txt", "campaign-complete.txt")


def controls(t, f):
    keys = tuple(map(int, f["KEYS"]))
    return Frame(t, pose(f), keys[:4], keys[4:8]), keys[8:]


class Swamp:
    """Revision one's missed shore, stopping input as soon as the feet sink."""
    def __init__(self, seat, start):
        self.course = route.Pilot(seat, revision=1)
        self.start = start
        self.sunk = False

    def step(self, frame, clips):
        i = self.course.index
        point = frame.xyz[i]
        self.sunk = self.sunk or point[2] < -13
        if frame.tick < self.start or self.sunk:
            return 0
        key = self.course.navigate(frame, point, clips[i] >> 16)
        self.course.previous = point
        return key


class Pilot:
    """Independent per-socket replay. No timers from other players' HUDs."""
    def __init__(self, seat):
        self.seat = seat
        self.climb = route.Pilot(2)
        self.swamps = [Swamp(2, BASE+210)]
        self.returns = []
        self.mask = self.arrival = 0

    def step(self, t, level, f):
        frame, clips = controls(t, f)
        mask = int(f["LIFE"][0])
        free = f["SCENE"] == f["EGATE"] == ["0"]
        if level == TARGET:
            self.arrival = self.arrival or t
            turn, age = divmod(t-self.arrival-PULSE_START, PULSE_PERIOD)
            return tuple(int(free and not mask and i == turn and age < PULSE_WIDTH) for i in range(4))
        require(level == SOURCE and not self.arrival, "Unexpected visit")
        if self.mask == 2 and not mask and len(self.returns) < 2:
            self.returns.append(t)
            if len(self.returns) == 1:
                self.swamps.append(Swamp(2, t+90))
        self.mask = mask
        if not free or mask & 2:
            return IDLE
        if len(self.returns) < 2:
            return (0, self.swamps[-1].step(frame, clips), 0, 0)
        # Two measured losses distinguish the living driver's H from both
        # the template and the single-fall casualty. Let P2 settle at #48.
        if t < self.returns[-1]+60 or self.climb.stop:
            return IDLE
        keys = list(self.climb.step(route.SOURCE, frame, free, clips))
        if "lower_step" in self.climb.reached:
            if len(self.swamps) == 2:
                self.swamps.append(Swamp(self.seat, t))
            if not mask:
                keys[self.seat-1] = self.swamps[-1].step(frame, clips)
        return tuple(keys)

    def send(self, t, level, f, previous, *, paced=False):
        """Return the pilot state and each socket's source tick (None skips a send)."""
        keys = self.step(t, level, f)
        if t >= END:
            return keys, (None,)*4
        # During startup backlog and process replacement use unplayable idle
        # heartbeats. Retire the last sample well before the native switch.
        idle = (t < BASE+165 or (level == TARGET and t < self.arrival+110) or
                (level == SOURCE and self.climb.contact and t >= self.climb.contact+18))
        src = 0 if idle and keys == IDLE else t
        if paced and level == SOURCE and src:
            # The relay writes the four mailboxes serially. A turn shouldn't
            # force three unchanged idle writes. Send each edge immediately,
            # renew held controls every third tick and phase idle renewals.
            sources = []
            for key, old, phase in zip(keys, previous, (1, 0, 2, 4)):
                renew = t % 3 == 0 if key else t % 6 == phase
                sources.append(t if key != old or renew else None)
            return keys, tuple(sources)
        # Original recordings, startup, process replacement and arrival.
        due = t % 3 == 0 or keys != previous
        return keys, (src,)*4 if due else (None,)*4


async def stream(peer, folder, seat):
    pilot = Pilot(seat)
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE)

        async def send(tick, key):
            peer.seq += 1
            axis = f" {AXIS}" if key else ""
            line = f"INPUTT {peer.seq} {key} {tick}{axis}\n".encode()
            out.write(line)
            peer.writer.write(line)
            await peer.writer.drain()

        await send(0, 0)
        t, level, frame, keys = BASE, None, {}, IDLE
        while True:
            try:
                raw = (await peer._line() if frame or t == END else
                       await asyncio.wait_for(peer._line(), .2))
            except asyncio.TimeoutError:
                await send(0, 0)
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Replaced socket")
            out.write(raw)
            kind, stamp, *fields = raw.decode("ascii").split()
            if kind == "LEVEL":
                level = fields[0]
            if kind in CHANNELS:
                frame[kind] = fields
            if kind == "WORLD":
                t = int(stamp)
                keys, sources = pilot.send(t, level, frame, keys, paced=True)
                src = sources[peer.slot-1]
                if src is not None:
                    await send(src, keys[peer.slot-1])
                frame = {}


async def session(folder, seat):
    args = host.parse_args(["--story", "--players", "4", "--capacity", "4", "--bind", "127.0.0.1",
                            "--port", "0", "--persistent", "--frames", str(LIMIT), "--pause-budget", "0",
                            "--campaign", str(folder/"campaign.json"), "--trace-dir", str(folder),
                            "--record-world"])
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(folder, args, closed))
    peers, tasks = [], []
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for s in SEATS:
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == s and peer.token, "Wrong claim")
        tasks = [asyncio.create_task(stream(p, folder, seat)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)
        await server


@contextmanager
def observe(folder):
    trace, change, finish = host.engine_trace, host.next_map, host.Checkpoints.finish
    initial = folder/"initial"

    def launch(env, box, level, rules, directory):
        require(box == folder and env["OSO_EXPECT_MAP"] == level and
                all(env[k] == "1" for k in ("OSO_CAMPAIGN", "OSO_RESTART", "OSO_HEALTH_TRANSFER"))
                and "OSO_WIPE_DELTA" not in env and not any(k.upper().startswith("OSO_TEST_") for k in env),
                "Not a normal campaign launch")
        path = trace(env, box, level, rules, directory)
        env.update(OSO_SAVE_SURVEY=str(folder/"survey.log"), OSO_AI_WATCH=route.WATCH,
                   OSO_MAP_LOG="1", OSO_INPUT_AUDIT=str(folder), OSO_ENTRY_TRACE="1",
                   OSO_PROFILE=str(folder/"profile"))
        with (folder/"launches.jsonl").open("a") as out:
            print(json.dumps([path.name, level, env["OSO_HEALTH_EPOCH"], env["OSO_TICK_BASE"],
                              env["OSO_ENTRY"], env.get("OSO_HEALTH_ENTRY"), env["OSO_WIPE_RUN"]]), file=out)
        if level == SOURCE and not initial.exists():
            route.preserve(box, initial)
        else:
            require(level == TARGET and not (box/"restore.txt").exists(), "Unexpected restart")
            shutil.copyfile(box/"checkpoint-state.entry", folder/"incoming.bin")
        return path

    def preserve(box, *args, **kw):
        require(not (folder/"exit").exists(), "Extra transition")
        route.preserve(box, folder/"exit")
        return change(box, *args, **kw)

    def accepted(checks):
        if checks.requested:
            shutil.copyfile(checks.result, initial/"restore-result.txt")
        return finish(checks)

    with patch.object(host, "engine_trace", launch), patch.object(host, "next_map", preserve), \
            patch.object(host.Checkpoints, "finish", accepted):
        yield


def pinned(folder):
    files = hashes(folder)
    require(sha256(json.dumps(files, sort_keys=True).encode()).hexdigest() == SEED,
            "Expected the exact archived #48 campaign and sidecars")
    return files


def record(mode, gate):
    require(hasattr(host, "recovery"), "Need integrated r20 host")
    files = pinned(gate)
    exe = host.ROOT/"patched/build/Release/Rayman2.exe"
    digest = sha256(exe.read_bytes()).hexdigest()
    health.EVIDENCE.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-survivor-", dir=health.EVIDENCE))
    print("Evidence", folder, flush=True)
    seed = folder/"seed"
    seed.mkdir()
    for name in files:
        shutil.copyfile(gate/name, seed/name)
        shutil.copyfile(seed/name, folder/name)
    require(pinned(seed) == pinned(folder) == pinned(gate), "Source changed")
    (folder/"start.txt").write_text(f"{mode} {digest} {PACED}\n")
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    clean["OSO_INPUT_AUDIT"] = str(folder)
    with patch.dict(os.environ, clean, clear=True), host.campaign_writer(folder/"campaign.json"), observe(folder):
        asyncio.run(asyncio.wait_for(session(folder, CASUALTY[mode]), 120+LIMIT/15))
    require(sha256(exe.read_bytes()).hexdigest() == digest and pinned(gate) == files, "Host or seed changed")
    result = audit(folder)
    (folder/"result.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    return result


def launches(folder, traces, tick, raw, epoch):
    first, second = [json.loads(s) for s in (folder/"launches.jsonl").read_text().splitlines()]
    pin = f"{tick}:{raw[-4:][::-1].hex()}"
    require(first[:-1] == [traces[0].name, SOURCE, str(epoch), str(BASE), "0 1 2", None]
            and second[:-1] == [traces[1].name, TARGET, str(epoch), str(tick), "10 1 2", pin]
            and first[-1] != second[-1] and all(re.fullmatch("[0-9a-f]{32}", s[-1]) for s in (first, second))
            and list(rows(folder/"maps.txt")) == [[str(BASE+1), SOURCE], [str(tick+1), TARGET]],
            "Wrong visit, entry pin, epoch or engine clock")


def campaign(folder):
    seed, initial, proof = folder/"seed", folder/"initial", folder/"exit"
    original_files = pinned(seed)
    prior, original, incoming = health.committed(seed)
    body = original.read_bytes()[32:]
    row, state = body.split(b"\n", 1)
    require((initial/"restore.txt").read_bytes() == row+b"\n" == (initial/"checkpoint.txt").read_bytes()
            and (initial/"checkpoint-state.bin").read_bytes() == state
            and (initial/"checkpoint-state.entry").read_bytes() == incoming
            and (initial/"restore-result.txt").read_bytes() == b"OK\n"
            and (folder/original.name).read_bytes() == original.read_bytes()
            and (proof/"checkpoint-state.bin").read_bytes() == state and
            (proof/"checkpoint.txt").read_bytes() == row+b"\n", "Changed or rejected initial #48")
    for where in (folder, proof, initial):
        require(not any((where/name).exists() for name in FORBIDDEN), "Wipe, test or rules error")
    require(not any((where/name).exists() for where in (folder, proof)
                    for name in ("restore.txt", "restore-result.txt", "restore-previous.txt")),
            "Unexpected restore")
    actions = [f"RESTORE {row.decode()} WIPE"]
    for where in (proof, folder):
        require((where/"checkpoint.log").read_text().splitlines() ==
                actions+([] if where == proof else ["ENTRY Learn_31 PLAYER"]) and
                (where/"checkpoint-state.log").read_text().splitlines() ==
                ["RESTORE Learn_30 5084 1 1 0 -1", "APPLIED Learn_30 5084 OSC5 4 0 0 52 e8e4a7bb",
                 "ITEM Learn_30 5084 34"], "Extra capture, full restore or rejected entry")
    meta, slot, raw = health.committed(folder)
    final_files = hashes(folder)
    require(final_files.keys()-original_files.keys() == {slot.name+".entry", slot.name+".entry.reserve"}
            and all(final_files.get(k) == v for k, v in original_files.items()
                    if k not in ("campaign.json", "campaign.json.recovery")), "Unexpected save or ledger change")
    require(meta["campaign_id"] == prior["campaign_id"] and meta["revision"] == 6 and
            meta["visited"] == prior["visited"]+[TARGET] and meta["previous"] == SOURCE and
            meta["level"] == TARGET and meta["entry"] == [10, 1, 2], "Wrong next revision")
    tick = health.departure(proof, meta, raw)
    _, block = health.decode(raw, TARGET, tick)
    health.staged_entry(folder, TARGET, raw)
    require((folder/"incoming.bin").read_bytes() == raw and not slot.exists(),
            "Wrong launch bytes or full checkpoint")
    require(BASE < tick <= END-MIN_ARRIVAL, "Departure outside the arrival budget")
    selected = host.recovery_report(folder/"campaign.json")
    require(selected["campaign"] == "campaign" and selected["level"] == TARGET and selected["revision"] == 6
            and selected["selected"] == "entry" and selected["entry"] == "primary"
            and selected["ledgers"] == 1 and selected["tick"] is None
            and not selected["completed"] and not selected["pending_ledger"],
            "Supervisor did not select primary entry")
    # This particular line earns no new items or charge. Compare every World
    # scalar and cell, including the key, to the actual archived primary.
    saved = world_fields(state)
    values = {(r[3], r[8]): int.from_bytes(r[-1], "little") for r in health.SCRIPT.iter_unpack(raw[64:1520])}
    require(all(int.from_bytes(saved[f"42[{i-1}]" if i else k][-1], "little") == v
                for (k, i), v in values.items()), "World changed across course")
    flags = [values[k, 0] for k in health.FIELDS]
    cells = [values[42, i] for i in range(1, 46)]
    lines = (folder/"entry-update.log").read_bytes().splitlines(keepends=True)
    require(len(lines) == 6 and lines[0].split() == [b"ENTRY", b"Learn_31"] and lines[3].split() == [b"APPLIED", b"1"]
            and [frame_key(lines[i]) for i in (1, 2, 4, 5)] ==
            [(b"FLAGS", 1), (b"CELLS", 1), (b"FLAGS", 2), (b"CELLS", 2)]
            and list(map(int, lines[4].split()[2:]+lines[5].split()[2:])) == flags+cells,
            "Missing early World commit")
    coords = list(map(float, row.split()[3:]))
    return tick, raw, block, flags+cells, tuple(tuple(coords[i:i+3]) for i in range(0, 12, 3))


def timeline(folder, tick):
    path, = folder.glob("*.world.log")
    require(filecmp.cmp(path, folder/"world.txt", shallow=False), "Native and recorded worlds differ")
    frames, f = {}, {}
    required = (set(CHANNELS)-{"ACTIVE", "SAMPLE", "FLAGS", "CELLS", "VEHICLE"}) | {
        "HEADING", "OWNERS", "SAMPLES"}
    with path.open("rb") as stream:
        for raw in stream:
            key = frame_key(raw)
            require(key and key[1] == BASE+len(frames)+1 and key[0].decode() not in f,
                    "Discontinuous host frames")
            kind, t = key[0].decode(), key[1]
            f[kind] = raw.decode("ascii").split()[2:]
            if kind != "WORLD":
                continue
            end = ["STATE", "PLATFORM", "WORLD"] if "PLATFORM" in f else ["STATE", "WORLD"]
            require(required <= f.keys() <= required | {"FLAGS", "CELLS", "PLATFORM"}
                    and list(f)[-len(end):] == end
                    and f["OWNERS"] == OWNERS and f["HEADING"] == ["1"] and len(f["KEYS"]) == 12
                    and len(f["LIFE"]) == 5 and len(f["SAMPLES"]) == 8
                    and f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["WORLD"][3] == "0"
                    and f["SCENE"] == f["EGATE"] == ["0"]
                    and f["CREDIT"] == (["1", "0", "-1"] if t <= tick else ["0", "0", "-1"])
                    and ("FLAGS" in f) == ("CELLS" in f) and ("FLAGS" in f or t == tick),
                    f"Missing owner, channels or unexpected gameplay at {t}")
            frames[t], f = f, {}
    require(not f, "Partial host frame")
    return frames


def arrival_window(tick, stop):
    require(stop-tick >= MIN_ARRIVAL, f"Short arrival: {stop-tick} published ticks, need {MIN_ARRIVAL}")
    require(stop == END and BASE < tick, "Wrong bounded session length")


def polls(folder, writes, returns=()):
    """Native FRAME uses the global CP2-based tick even after process replacement."""
    result, pending, t = {}, {}, BASE
    clock, ages = {BASE: 0}, {}
    previous = 0
    for kind, ns, *data in rows(folder/"native.input.log"):
        require(int(ns) > 0 and int(ns) >= previous, "Wrong native input clock")
        previous = int(ns)
        if kind == "FRAME":
            t += 1
            require(data == [str(t)], "Wrong poll clock")
            clock[t] = previous
            for seat, sample in pending.items():
                result[t, seat] = sample
            pending.clear()
        else:
            require(kind == "POLL" and len(data) == 7, "Unexpected native input")
            seat, seq, owner, key, age = map(int, data[:5])
            require(seat in SEATS and (seat == 1 or seat not in pending), "Wrong or repeated guest mailbox")
            # oso_recovered_input invalidates the exact old guest sequence
            # at placement. It can only read EXPIRED until a new write.
            placed = next((r for r in returns if seat == 2 and r <= t < r+INPUT_LIFETIME), None)
            if placed and result.get((placed, seat)) == (seq, owner, key):
                history = writes[seat]
                while len(history) > 1 and history[1][0] <= previous:
                    history.popleft()
                require(seq > 0 and owner == seat and key == 0 and age == INPUT_LIFETIME
                        and data[5:] in (["EXPIRED", "0"], ["EXPIRED", "13"])
                        and history and history[0][0] <= previous and history[0][1] < placed
                        and history[0][2] == (seq, owner, key), "Invalid placement expiry")
                pending[seat] = "EXPIRED"
            else:
                pending[seat] = story_poll(writes, previous, t+1, seat, seq, owner, key, age, *data[5:])
                # oso_mailbox_keys counts polls, not time since the client
                # saw WORLD. A failed open ages the last identity in place.
                prior, count = ages.get(seat, (None, 0))
                if pending[seat] == "OPEN":
                    ages[seat] = prior, count+1
                else:
                    identity = seq, owner
                    count = count+1 if identity == prior else 0
                    ages[seat] = identity, count
                    if owner:
                        written, at, _ = writes[seat][0]
                        require(owner == seat and age == count and at in clock and clock[at] <= written,
                                f"Wrong P{seat} native age or commit clock at {t+1}")
    # Keyboard can poll once more after the last published WORLD.
    require(t == END and pending.keys() <= {1} and
            (not pending or isinstance(pending[1], tuple) and pending[1][2] == 0),
            "Truncated or extra poll log")
    return result


def socket(folder, seat, frames, tick, commands, native, relay):
    log = rows(folder/f"p{seat}.log", socket=True)
    require(next(log) == ["ID", str(seat)], "Wrong claim")
    hello = dict(TIMED=["1"], ROSTER=["15"], GENERATIONS=OWNERS, HEADING=["1"])
    names = OWNERS.copy()
    levels = {BASE+1: [SOURCE, "0", "1", "2"], tick+1: [TARGET, "10", "1", "2"]}
    t, last, sent, position = BASE+1, 0, {}, 0
    received, commits = relay
    channels = CHANNELS
    for kind, *data in log:
        if kind == "INPUTT":
            seq, key, src, *axis = map(int, data)
            receipt = received[seat].get(seq)
            require(not position and seq == len(sent)+1 and receipt is not None
                    and receipt[:2] == (src, key) and receipt[2] <= END and axis == ([AXIS] if key else [])
                    and (not src and not key or src == t-1 and src in commands and key == commands[src][seat-1]
                         and src <= receipt[2] <= src+INPUT_AGE and (src > tick or receipt[2] <= tick)),
                    f"P{seat} foreign input")
            sent[seq] = src, key
        elif kind in hello:
            require(t == BASE+1 and data == hello.pop(kind), "Wrong handshake")
        elif kind == "NAME":
            require(t == BASE+1 and names and data == [names[0], "Player", names[0]], "Wrong roster names")
            names.pop(0)
        elif kind == "LEVEL":
            require(not position and t in levels and data == [str(t), *levels.pop(t)], "Wrong LEVEL")
        else:
            require(t in frames, "Extra socket frame")
            f = frames[t]
            if not position:
                channels = tuple(k for k in CHANNELS if k in f or k in ("ACTIVE", "SAMPLE"))
            require(t not in levels and not hello and not names and kind == channels[position] and data[0] == str(t),
                    f"P{seat} unexpected {kind} at {t}")
            if kind == "LIFE":
                mask = int(f["LIFE"][0])
                expected = [str(mask), f["LIFE"][mask.bit_length()] if mask else "0"]
            elif kind == "ACTIVE":
                expected = ["15"]
            elif kind == "SAMPLE":
                owner, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
                expected = [str(seq)]
                key = int(f["KEYS"][seat-1])
                read = native.get((t, seat))
                require(read is not None or (seat == 1 and t in (BASE+1, tick+1)),
                        f"Missing P{seat} native poll at {t}")
                # The native poll precedes AI and placement, SAMPLES follows
                # both. A fresh, eligible idle sample needs a reply too.
                dead = int(f["LIFE"][0])
                if t not in (BASE+1, tick+1):
                    dead |= int(frames[t-1]["LIFE"][0])
                reply = (0, 0, 0)
                if isinstance(read, tuple) and read[1]:
                    number, generation, raw = read
                    require(number in sent and (seat, number) in commits, "Missing input commit")
                    src, sent_key = sent[number]
                    at, lease, committed = commits[seat, number]
                    # The relay accepts delayed WORLD-based commands. Bound
                    # the whole trip by its window, and the committed read
                    # independently by the native lifetime. Arrival probes
                    # still require the short end-to-end response.
                    window = INPUT_AGE if t <= tick else INPUT_LIFETIME
                    require(last <= number and generation == lease == seat and sent_key == committed == raw
                            and BASE < src <= received[seat][number][2] <= at < t <= at+INPUT_LIFETIME
                            and t <= src+window and (t <= tick or src > tick)
                            and (not dead & (1 << (seat-1)) or not raw), f"Unbound P{seat} input at {t}")
                    last = number
                    if not dead & (1 << (seat-1)):
                        reply = read
                require((seq, owner, key) == reply, f"Wrong P{seat} sample reply at {t}")
            else:
                expected = f[kind]
            require(data[1:] == expected, f"P{seat} divergent {kind} at {t}")
            position += 1
            if kind == "WORLD":
                position, t = 0, t+1
    require(not levels and not position and t == END+1 and sent.get(1) == (0, 0)
            and len(sent) == len(received[seat]) and [s for s, _ in sent.values() if s] ==
            [t for t, keys in commands.items() if keys[seat-1] is not None],
            f"P{seat} incomplete stream")


def replay(frames, tick, seat, inventory, spawn, *, paced=False):
    pilot, commands, previous = Pilot(seat), {}, IDLE
    require(pose(frames[BASE+1]) == spawn and hp(frames[BASE+1]) == (30,)*8, "Wrong initial #48")
    for t, f in frames.items():
        if "FLAGS" in f:
            require(list(map(int, f["FLAGS"]+f["CELLS"])) == inventory, f"Inventory changed at {t}")
        previous, sources = pilot.send(t, SOURCE if t <= tick else TARGET, f, previous, paced=paced)
        if t in sources:
            commands[t] = tuple(key if src else None for key, src in zip(previous, sources))
    require(pilot.arrival == tick+1 and len(pilot.swamps) == 3 and pilot.climb.contact
            and not pilot.climb.stop, "Incomplete pilot")
    return pilot, commands


def axes(trace, level, base, stop, frames, contact=None):
    """Local actor leases are independent of relay generations and engine visits."""
    leases = {}
    applied = {s: set() for s in SEATS}

    def binding(kind, step, seat, lease, name):
        t, s, actor = base+int(step), int(seat), int(lease)
        require(name == level and base < t <= stop and s in SEATS and 0 < actor < 2**64 and
                leases.setdefault(s, actor) == actor, f"Wrong {kind} lease at {t}")
        return t, s

    # MOVE1 is produced on entry to each guest AI. A casualty stops on
    # D+1, resumes one tick after placement. #73 switches out of Playing
    # before P3's final dispatch, disabling oso_life_stopped for that row.
    expected = {(t, s) for t in range(base+1, stop+1) for s in (2, 3, 4)
                if t == base+1 or not int(frames[t-1]["LIFE"][0]) & (1 << (s-1))
                or (level == SOURCE and contact and t == stop and s == 3)}
    for row in rows(trace.with_suffix(".movement.log")):
        require(row[0] == "MOVE1" and len(row) == 14, "Wrong movement event")
        t, seat = binding(*row[:5])
        require((t, seat) in expected, "Extra or dead guest step")
        expected.remove((t, seat))
        f = frames[t]
        require(row[5] == row[7] == f["KEYS"][seat-1], f"Wrong P{seat} mechanics input at {t}")
        if t > base+1 and not (seat == 2 and contact and t > contact):
            before = pose(frames[t-1])[seat-1]
            require(math.dist(tuple(map(float, row[11:])), before) < .001, f"Unbound P{seat} movement at {t}")
            if int(frames[t-1]["LIFE"][0]) & (1 << (seat-1)):
                require(f["LIFE"] == frames[t-1]["LIFE"] and row[5] == "0" and f["SAMPLES"][4:6] == ["0", "0"]
                        and hp(f)[2] == 0 and pose(f)[2] == before, "Active casualty at ChangeMap")
    require(not expected, "Missing guest mechanics")
    for row in rows(trace.with_suffix(".heading.log")):
        require(row[0] == "HEADING1", "Wrong heading event")
        t, seat = binding(*row[:5])
        key, owner, seq, axis, x, y = row[5:]
        f = frames[t]
        require(f["KEYS"][seat-1] == key and f["SAMPLES"][2*seat-2:2*seat] == [owner, seq],
                f"Unbound heading at {t}")
        if int(key) & 15:
            require(int(axis) == AXIS and int(owner) == seat and int(seq)
                    and math.dist((float(x), float(y)), (0, 1)) < .001, f"Wrong P{seat} heading at {t}")
            applied[seat].add(t)
    require({2, 3, 4} <= leases.keys() and len(set(leases.values())) == len(leases), "Missing or aliased lease")
    return leases, applied


def portal_visit(trace, visit, frames, pilot):
    """Prove both unloaded approaches before checking the single retail ride."""
    edges = [r for r in visit["rows"] if r[2][1:5] == (73, 27, 38, 0)]
    require([key[5:] for _, _, key in edges] == [(1, 3)]*3+[(3, 5), (5, 4), (4, 2)],
            "Wrong survivor portal path")
    starts = [BASE+r[1] for r in edges[:3]]
    deaths = [r-600 for r in pilot.returns]
    tick = visit["boundary"]["tick"]
    mouths = [a.course.reached["mouth"] for a in pilot.swamps[:2]]+[pilot.climb.reached["mouth"]]
    for mouth, start, end in zip(mouths, starts, deaths+[tick]):
        require(mouth < start < end, "Unbound portal activation")
    # The controller appears on entering its sector, and disappears the
    # frame after each P2 death. A repeated activation is not a second ride.
    visible = {t for t in range(BASE+1, tick+1)
               if route.portal_visible([v.encode("ascii") for v in frames[t]["WORLD"]])}
    require(visible == {t for a, b in zip(starts, deaths+[tick]) for t in range(a, b+1)},
            "Unmatched portal lifetime")
    changes, hits, children = [], [], []
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        if actor != "73":
            continue
        if node == "eProc_ChangeMyComport":
            changes.append((int(local), rule, value))
        elif node == "eCond_Lesser" and value == "1":
            hits.append((int(local), rule))
        elif node == "eFunc_GenerateObject":
            children.append((int(local), rule, value))
    require(changes == [(local, "1", "-1") for _, local, _ in edges]
            and hits == [(edges[3][1], "1")] and children == [(edges[4][1], "1", "-1")],
            "Missing or competing portal activation, range or child")
    # Only the third activation survives into the selector. native_exit
    # still scans the entire AI journal for owners and ChangeMap calls.
    return dict(visit, rows=[r for r in visit["rows"] if r[1] >= edges[2][1]]), visible


def course(trace, visit, clock, frames, pilot, applied):
    """Reuse the reviewed P2 bellows and retail selector checks, including range owner."""
    climb = pilot.climb
    ride, visible = portal_visit(trace, visit, frames, pilot)
    points = {}
    pumps = {name: set() for name in route.BELLOWS}
    for t in range(climb.started-1, visit["boundary"]["tick"]+1):
        f = frames[t]
        points[t] = controls(t, f)[0]
        if climb.started <= t <= climb.contact:
            require(math.dist(points[t-1].xyz[1], points[t].xyz[1]) < 2, "P2 course discontinuity")
        world = [v.encode("ascii") for v in f["WORLD"]]
        for item in world[4:]:
            if not item.startswith((b"93,", b"51,")):
                continue
            actor = item.split(b",")
            name = "lower_pump" if actor[0] == b"93" else "upper_pump"
            if (actor[1:3] == [b"Souf_pti", b"DS1_pti"] and int(actor[3]) & 5 == 4 and
                    math.dist(tuple(map(float, actor[6:9])), route.BELLOWS[name][1:]) < .002):
                pumps[name].add(t)
    _, ground = route.guest_ground(trace, clock, points, climb.started, climb.contact)
    route.course_control(climb, points, applied[2], pumps, ground)
    result = route.native_exit(ride, trace, clock, points, 2, visible)
    n = str(result["native_call"])
    baseline = [r for r in rows(trace.with_suffix(".trace.ai"))
                if r[4] == "eProc_SetHitPointsInit" or
                (r[1:4] == [n, "73", "1"] and r[4] == "eFunc_GetHitPoints")]
    require(baseline == [[SOURCE, n, "73", "1", name, "-1"]
                         for name in ("eProc_SetHitPointsInit", "eFunc_GetHitPoints")]
            and abs(result["trigger"]-climb.contact) <= 3, "Missing portal baseline or contact")
    return result


def fall(frames, attempt, dead, raw, applied, life, base=BASE):
    i, start = attempt.course.index, attempt.start
    mouth = attempt.course.reached.get("mouth")
    require(mouth and start < mouth < dead, "Missing swamp approach")
    hit = next((t for t in range(mouth, dead) if hp(frames[t])[i] != hp(frames[start])[i]), None)
    require(hit and mouth < hit and 90 <= dead-hit <= 115
            and 0 < raw < hp(frames[start])[i] and raw != 12
            and math.dist(pose(frames[start])[i], route.gate.CHECKPOINT) < 4
            and math.dist(pose(frames[mouth])[i], route.TUNNEL[-1][1:]) < 2
            and math.dist(pose(frames[hit])[i], (-132.47, 265.10, -14.30)) < 3
            and pose(frames[hit])[i][2] < -13
            and all(math.dist(pose(frames[t-1])[i], pose(frames[t])[i]) < 2 for t in range(start+1, dead))
            and sum(start < t <= mouth for t in applied) >= 60 and sum(mouth < t < hit for t in applied) >= 6
            and all(hp(frames[t])[i] == raw for t in range(hit, dead))
            and not int(frames[dead-1]["LIFE"][0]) and hp(frames[dead])[i] == 0
            and int(frames[dead]["LIFE"][0]) == 1 << i, f"Unproved P{i+1} swamp fall")
    views = [(int(r[1])+base, r[3], r[4]) for r in life if r[0] == "DEATH_VIEW"
             and r[2] == str(i+1) and hit <= int(r[1])+base <= dead]
    require(views == [(t, "22", index) for t in range(hit+1, dead+1)
                      for index in (("0", "5") if t == dead else ("0", "5", "127"))], "Missing native I22")
    return hit


def readback(folder, seat, block, inventory):
    """Separate live SAI reads from OHP1. Fixed H is still zero at a P1 departure."""
    groups, count = [], 0
    for kind, *data in rows(folder/"survey.log"):
        if kind == "OHP1":
            count += 1
        elif kind == "SURVEY":
            level, phase = data
            groups.append((level, phase, count, [], []))
        elif kind == "CELL":
            groups[-1][3].append(tuple(map(int, data)))
        elif kind == "HEALTH":
            groups[-1][4].append(tuple(map(int, data)))
    # A rejected death-frame checkpoint attempt can survey CAPTURE, but
    # cannot publish a save, an EXIT row, or replace the departure survey.
    require(all(g[:2] == (SOURCE, "CAPTURE") for g in groups[1:-2])
            and len(groups) >= 3, "Unexpected native survey")
    for group, expected in zip((groups[0], *groups[-2:]), (
            (SOURCE, "RESTORED", 0, 12), (SOURCE, "DEPARTURE", 5, 0 if seat == 1 else 30),
            (TARGET, "ENTRY", 14, block.fixed[0]))):
        level, phase, n, cells, live = group
        require((level, phase, n) == expected[:3] and cells == list(enumerate(inventory[7:]))
                and len({r[0] for r in live}) == 3
                and sorted(r[1:] for r in live) == [(1, i, expected[3], 30, 110) for i in range(3)],
                f"Wrong {phase} native World or template readback")


def samples(folder, block, tick, seat, old, new):
    """Demand the complete ordered P81/P99/P78 sequence, not a last matching row."""
    require(block.presence == block.continuation == 15 and tuple(r[0] for r in block.rows) == tuple(SEATS)
            and block.rows[0][1:] == block.fixed and all(r[2:4] == (30, 110) for r in block.rows)
            and all(r[4] == (r[1] if r[0] == 2 else 12) for r in block.rows),
            "Wrong active rows or P2 portal baseline")
    records = [r[1:] for r in rows(folder/"survey.log") if r[0] == "OHP1"]
    require(len(records) == 14, "Extra or missing OHP1")
    deaths = []
    for index, (phase, s) in enumerate((("DEATH_POSITIVE", 2), ("PLACEMENT", 2),
                                        ("DEATH_POSITIVE", 2), ("PLACEMENT", 2),
                                        ("DEATH_POSITIVE", seat))):
        tag, level, *numbers = records[index]
        step, slot, owner, lease, h, c, limit, b = map(int, numbers)
        value = (h, c, limit, b)
        require((tag, level, slot, owner, lease) == (phase, SOURCE, s, s, old[s])
                and (c, limit, b) == (30, 110, 12) and 0 < h < c and h != 12,
                "Unverified death, owner or placement")
        if tag == "PLACEMENT":
            require((step+BASE, value) == (deaths[-1][0]+600, deaths[-1][1]), "Wrong P2 placement")
        else:
            require(BASE < step+BASE < tick and (not deaths or step+BASE > deaths[-1][0]+600),
                    "Wrong death clock")
            deaths.append((step+BASE, value))
    require(deaths[-1][1] == block.rows[seat-1][1:] and deaths[1][1][:3] == block.rows[1][1:4]
            and deaths[1][1][0] < min(deaths[0][1][0], deaths[2][1][0]),
            "Borrowed, reset or indistinguishable casualty/driver")
    # ChangeMap stops life before its increment, unlike the published engine clock.
    # P1 has no MOVE1 and may never turn: its EXIT lease is still mandatory.
    primary = int(records[6][5])
    require(0 < primary < 2**64 and primary == old.get(1, primary)
            and primary not in [old[s] for s in (2, 3, 4)], "Bad fixed actor lease")
    expected = []
    for tag, level, step, seats, leases in (
            ("EXIT", SOURCE, tick-BASE-1, (0, 1, 2, 3, 4), {**old, 1: primary}),
            ("ENTRY", TARGET, 0, (0, 2, 3, 4), new)):
        for s in seats:
            value = block.rows[s-1][1:] if s else block.fixed
            expected.append([tag, level, *map(str, (step, s, s, leases.get(s, 0), *value))])
    require(records[5:] == expected, "Wrong EXIT, late ENTRY or actor replacement")
    return deaths


def casualties(frames, tick, pilot, deaths, life, applied, trigger):
    require(pilot.returns == [t+600 for t, _ in deaths[:2]] and
            pilot.returns[-1] < pilot.climb.started < pilot.swamps[-1].start < deaths[-1][0] < trigger <= tick
            and tick-deaths[-1][0] < 600, "Casualty must precede P2 contact and stay dead")
    notices, placements, changes, timers, result = [], [], {}, {}, []
    for attempt, (dead, value) in zip(pilot.swamps, deaths):
        i = attempt.course.index
        hit = fall(frames, attempt, dead, value[0], applied[i+1], life)
        notices.append(["DEATH", str(dead-BASE-1), str(1 << i)])
        changes[hit, i], changes[dead, i] = value[0], 0
        for t in range(dead, min(tick+1, dead+600)):
            # Last published frame reuses the previous playing life step.
            timers[t] = i, 10-(min(t, tick-1)-dead)//60
        if i == 1:
            returned = dead+600
            changes[returned, i] = value[0]
            placements.append(["RECOVER", str(returned-BASE), "2", "22", "106", "106"])
            require(math.dist(*pose(frames[returned])[:2]) < .5, "P2 did not return to P1")
        result.append(dict(seat=i+1, hit=hit, death=dead, pre_zero=value))
    require([r for r in life if r[0] == "DEATH"] == notices and
            [r for r in life if r[0] == "RECOVER"] == placements, "Wrong native death or placement")
    current, expected_life = [30]*4, []
    for t in range(BASE+1, tick+1):
        f = frames[t]
        clocks = [0]*5
        for i in range(4):
            current[i] = changes.get((t, i), current[i])
        if t in timers:
            i, seconds = timers[t]
            clocks[0], clocks[i+1] = 1 << i, seconds
            require(f["KEYS"][i] == "0" and f["SAMPLES"][2*i:2*i+2] == ["0", "0"], "Active dead seat")
        require(list(map(int, f["LIFE"])) == clocks and hp(f) == tuple(current)+(30,)*4,
                f"Unexplained death, return, timer or HP at {t}")
        if t < tick and ((t-BASE) % 60 == 0 or (t in timers) != (t-1 in timers)):
            action = 1 if t in timers else 2 if t-1 in timers else 0
            expected_life.append((t-BASE, clocks[0], sum(clocks[1:]), action))
    require([(int(r[1]), int(r[2]), int(r[3]), int(r[6])) for r in life if r[0] == "LIFE"] ==
            expected_life, "Native life clock mismatch")
    for r in life:
        if r[0] == "LIFE":
            _, step, mask, _, grounded, safe, action = r
            require(0 <= int(grounded) <= 15 and 0 <= int(safe) <= 15
                    and not int(safe) & ~int(grounded) and not int(grounded) & int(mask)
                    and (action != "2" or int(safe) & 1 and not int(grounded) & 2),
                    f"Invalid native survivor eligibility at {step}")
    return result


def continuity(frames, tick, seat, block):
    expected = tuple(row[1] for row in block.rows)+(30,)*4
    before = list(expected)
    before[seat-1] = 0
    require(all(hp(frames[t]) == tuple(before) and int(frames[t]["LIFE"][0]) == 1 << (seat-1)
                for t in (tick-1, tick)), "Wrong casualties or living HP at departure")
    for t in range(tick+1, END+1):
        require(frames[t]["LIFE"] == ["0"]*5 and hp(frames[t]) == expected,
                f"Lost personal health on destination at {t}")
    return expected[:4]


def landing(trace, frames, first):
    """Learn_31 starts in flight even though SCENE and EGATE are clear."""
    reflex = [(int(r[1]), r[7:]) for r in rows(trace) if r[0] == "EDGE" and
              r[2:7] == [TARGET, "1", "0", "0", "1"]]
    require([edge for _, edge in reflex[:4]] == [["1", "14"], ["14", "3"], ["3", "1"], ["1", "4"]]
            and 1 == reflex[0][0] < reflex[1][0] < reflex[2][0] == reflex[3][0] < PULSE_START
            and all(math.dist(p, (-181.58, 322.65, 25.59)) < .1 for p in pose(frames[first]))
            and all(12 < p[2] < 17 and math.dist(p, q) < .04
                    for t in range(first+PULSE_START-15, first+PULSE_START)
                    for p, q in zip(pose(frames[t]), pose(frames[t-1]))), "Unproved Learn_31 landing")
    watched = set()
    for level, local, actor, rule, name, result in rows(trace.with_suffix(".trace.ai")):
        require(level == TARGET and not name.startswith(("eProc_ChangeMap", "eProc_PlayerIsDead")),
                "Foreign AI, extra transition or destination death")
        if actor == "1":
            watched.add(int(local))
    require(watched == set(range(1, max(frames)-first+2)), "Incomplete Learn_31 fixed AI clock")


def pulses(frames, first, axes_by_seat):
    """Require positive, owned replies for presses AND neutral releases."""
    require(END-first+1 >= MIN_ARRIVAL, "Short arrival for four independent pulses")
    moves = []
    for i in range(4):
        begin = first+PULSE_START+PULSE_PERIOD*i
        active = [t for t in range(first, END+1) if frames[t]["KEYS"][i] != "0"]
        require(len(set(active) & axes_by_seat[i+1]) >= 6
                and begin < active[0] <= begin+INPUT_LIFETIME
                and begin+PULSE_WIDTH <= active[-1] < begin+42
                and active == list(range(active[0], active[-1]+1))
                and all(frames[t]["KEYS"][:4] == ["0"]*i+["1"]+["0"]*(3-i) for t in active)
                and all(frames[t]["KEYS"][:4] == ["0"]*4 for t in range(begin+42, begin+49))
                and all(frames[t]["SAMPLES"][2*i] == str(i+1) and int(frames[t]["SAMPLES"][2*i+1]) > 0
                        for t in range(begin, begin+49)), f"Missing independent P{i+1} arrival pulse or release")
        delta = [math.dist(a[:2], b[:2]) for a, b in zip(pose(frames[active[0]]), pose(frames[active[-1]]))]
        steps = [math.dist(pose(frames[t-1])[i][:2], pose(frames[t])[i][:2]) for t in active]
        require(delta[i] > .1 and max(delta[:i]+delta[i+1:]) < .05 and max(steps) < .5
                and sum(d > .01 for d in steps) >= 5, "Missing arrival motion")
        moves.append(delta[i])
    return moves


def audit(folder):
    mode, digest, *schedule = (folder/"start.txt").read_text().split()
    require(mode in CASUALTY and re.fullmatch("[0-9a-f]{64}", digest) and schedule in ([], [PACED]),
            "Bad start")
    seat = CASUALTY[mode]
    tick, raw, block, inventory, spawn = campaign(folder)
    frames = timeline(folder, tick)
    arrival_window(tick, BASE+len(frames))
    traces, visit, boundary, clock = route.visits(folder, BASE+1, END)
    require(boundary == tick and visit["boundary"]["group"] == 0 and
            all(clock[t] == t-(BASE if t <= tick else tick) for t in range(BASE+1, END+1)),
            "Wrong native boundary or clock")
    launches(folder, traces, tick, raw, block.epoch)
    pilot, commands = replay(frames, tick, seat, inventory, spawn, paced=bool(schedule))
    writes = {s: deque() for s in SEATS}
    relay = relay_inputs(folder, OWNERS, writes=writes)
    native = polls(folder, writes, pilot.returns)
    for s in SEATS:
        socket(folder, s, frames, tick, commands, native, relay)
    src, dst = traces
    life, after = [list(rows(p.with_suffix(".life.log"))) for p in traces]
    require(not any(r[0] in ("TEST", "HP_SETUP", "UNOWNED", "VACANT", "WIPE", "MARKER_SAVE")
                    for r in life+after) and not any(r[0] in ("DEATH", "RECOVER", "DEATH_VIEW") for r in after)
            and [(int(r[1]), r[2:4], r[-1]) for r in after if r[0] == "LIFE"]
            == [(t, ["0", "0"], "0") for t in range(60, END-tick+1, 60)], "Foreign setup, death or recovery")
    old, applied = axes(src, SOURCE, BASE, tick, frames, pilot.climb.contact)
    new, fresh = axes(dst, TARGET, tick, END, frames)
    portal = course(src, visit, clock, frames, pilot, applied)
    deaths = samples(folder, block, tick, seat, old, new)
    readback(folder, seat, block, inventory)
    falls = casualties(frames, tick, pilot, deaths, life, applied, portal["trigger"])
    fixed_script(src, falls[-1] if seat == 1 else None)
    arrival = continuity(frames, tick, seat, block)
    landing(dst, frames, tick+1)
    moves = pulses(frames, tick+1, fresh)
    return dict(diagnostic=True, campaign_credit=False, host_sha256=digest, source=SOURCE, target=TARGET, seed_tick=BASE,
                falls=falls, placements=pilot.returns, casualty=seat, portal=portal, exit=tick,
                entry_sha256=sha256(raw).hexdigest(), health=asdict(block), arrival=tick+1,
                arrival_hp=arrival, arrival_ticks=END-tick, moves=moves, checked_through=END)


def fixed_script(trace, event, base=BASE):
    calls = []
    reads = set()
    for level, local, actor, rule, name, result in rows(trace.with_suffix(".trace.ai")):
        require(level == SOURCE, "Wrong AI visit")
        t = base+int(local)
        if (actor, rule, name, result) == ("1", "1", "eFunc_GetHitPoints", "-1"):
            reads.add(t)
        if name.startswith("eProc_PlayerIsDead") or name == "eProc_SubHitPoints":
            require((actor, rule, result) == ("1", "1", "-1"), "Unbound fixed AI")
            calls.append((t, name))
    edges = [base+int(r[1]) for r in rows(trace) if r[0] == "EDGE" and
             r[2:] == [SOURCE, "1", "0", "0", "0", "15", "22"]]
    if not event:
        require(not calls and not edges, "Unexpected fixed casualty")
        return
    require(calls == [(event["hit"], "eProc_SubHitPoints"),
                      (event["death"], "eProc_PlayerIsDeadWithPlacement")]
            and event["death"] in reads and edges == [event["hit"]+1], "Wrong fixed death script")


def wipe_control(folder):
    """A real P81 return and unequal recovery on Mine_10, but never a map exit."""
    src, dst = sorted(folder.glob("*.trace"))
    survey = list(rows(src.with_suffix(".survey.log")))
    life = list(rows(src.with_suffix(".life.log")))
    require(["OHP1", "DEATH_POSITIVE", "Mine_10", "666", "1", "1", "1", "7", "30", "110", "12"] in survey
            and ["OHP1", "PLACEMENT", "Mine_10", "1266", "1", "1", "1", "7", "30", "110", "12"] in survey
            and ["DEATH", "665", "1"] in life and ["RECOVER", "1266", "1", "22", "106", "106"] in life
            and [r for r in rows(src) if r[0] == "BOUNDARY"] == [["BOUNDARY", "1787", "WIPE", "Mine_10", "0"]]
            and ["OHP1", "ENTRY", "Mine_10", "1", "0", "0", "0", "2", "30", "110", "12"]
            in list(rows(dst.with_suffix(".survey.log"))), "Missing real P81 wipe control")
    return 1787


def inventory_entries(root):
    """Count files, but group duplicate OSP3 generations by bytes. LIFE is
    external to the payload: no matching host frame means unknown, not alive."""
    formats, entries = Counter(), {}
    for path in root.rglob("*.osc.entry"):
        with path.open("rb") as f:
            magic = f.read(4)
            formats[magic.decode("ascii", "replace")] += 1
            if magic != b"OSP3":
                continue
            raw = magic+f.read(1580)
        name = raw[4:36].rstrip(b"\0").decode("ascii")
        t = int.from_bytes(raw[36:40], "little")
        _, block = health.decode(raw, name, t)
        item = entries.setdefault(raw, dict(target=name, tick=t, hp=[r[1] for r in block.rows],
                                            dead=None, arrival_ticks=0))
        # A copied earlier revision, reserve or cold file alone says nothing
        # about who was alive at the original native boundary.
        folder = path.parent
        if item["dead"] is not None or not (folder/"world.txt").exists():
            continue
        if not any(f.read_bytes() == raw for f in folder.rglob("checkpoint-state.exit")):
            continue
        with (folder/"world.txt").open("rb") as log:
            for line in log:
                if line.startswith(f"LIFE {t} ".encode()) and frame_key(line) == (b"LIFE", t):
                    item["dead"] = int(line.split()[2])
                elif item["dead"] is not None and line.startswith(b"WORLD "):
                    if line.startswith(f"WORLD {t} ".encode()):
                        continue
                    if frame_key(line) != (b"WORLD", t+item["arrival_ticks"]+1):
                        break
                    item["arrival_ticks"] += 1
    return formats, list(entries.values())


def archives():
    """Independent controls. Never combine frames into a passing run."""
    pinned(GATE)
    win = health.EVIDENCE/"learn30-exit-7mghm2_1"
    with redirect_stdout(io.StringIO()):
        proof = route.audit(win)
    meta, _, raw = health.committed(win)
    tick = health.departure(win, meta, raw)
    world, _ = health.decode(raw, TARGET, tick, legacy=True)
    _, last, first, _ = health.boundary(win, meta, tick, world)
    require(proof["complete"] and proof["exit"]["seat"] == 2 and tick == 7653
            and proof["exit"]["trigger"] == 7512 and last.hc == ((30, 30),)*4
            and first.hc == ((12, 30),)*4, "Expected living-only OSP2 reset")
    miss = health.EVIDENCE/"learn30-exit-qqpck6hf"
    trace, = miss.glob("*.trace")
    base, dead = 5043, 5721
    frames, f = {}, {}
    for k, t, *data in rows(next(miss.glob("*.world.log"))):
        f[k] = data
        if k == "WORLD":
            frames[int(t)], f = f, {}
    attempt = Swamp(1, 5096)
    with (miss/"frames.jsonl").open() as stream:
        for t in range(base+1, 5615):
            row = json.loads(next(stream))
            require(row["tick"] == t and attempt.step(*controls(t, frames[t])) == row["sent"][0],
                    "Changed legacy swamp commands")
    life = list(rows(trace.with_suffix(".life.log")))
    applied = {base+int(r[1]) for r in rows(trace.with_suffix(".heading.log")) if r[2] == "1"
               and int(r[8]) == AXIS and r[5] == frames[base+int(r[1])]["KEYS"][0]}
    hit = fall(frames, attempt, dead, 28, applied, life, base)
    fixed_script(trace, dict(hit=hit, death=dead), base)
    require(hit == 5616 and ["DEATH", "677", "1"] in life and ["RECOVER", "1278", "1", "22", "106", "106"] in life
            and hp(frames[dead+600])[0] == 30 and not any(r[0] == "BOUNDARY" for r in rows(trace)),
            "Expected solo return without departure")
    delay = dead-attempt.start
    gap = tick-proof["reached"]["lower_step"]-delay
    require(tick-proof["exit"]["trigger"] < gap < 600, "No overlap for a late casualty")
    wipe = health.EVIDENCE/"diagnostic-wipe-38feafar"
    formats, entries = inventory_entries(health.EVIDENCE)
    candidates = [e for e in entries if e["target"].lower() == TARGET.lower()
                  and e["dead"] in (1, 4) and 0 < e["hp"][1] < 30 and e["hp"][1] != 12
                  and e["arrival_ticks"] >= MIN_ARRIVAL and e["tick"]+e["arrival_ticks"] == END]
    return dict(entry_formats=formats, osp3=entries, legacy_osp2=tick, separate_fall=dead, delay=delay,
                projected_dead_ticks=gap, mine_wipe=wipe_control(wipe) if wipe.exists() else None,
                candidates_to_audit=candidates)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    group = cli.add_mutually_exclusive_group(required=True)
    group.add_argument("--archives", action="store_true")
    group.add_argument("--record", choices=tuple(CASUALTY))
    group.add_argument("--audit", type=Path)
    cli.add_argument("--gate", type=Path)
    args = cli.parse_args()
    if args.gate and not args.record:
        cli.error("--gate is only for --record")
    print(json.dumps(archives() if args.archives else audit(args.audit) if args.audit else
                     record(args.record, args.gate or GATE), indent=2))
