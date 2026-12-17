"""On-foot Mine_10 recovery diagnostic. Only --record launches anything.

python -B -m qa.wipe_live --archives
python -B -m qa.wipe_live --record unequal
python -B -m qa.wipe_live --audit DIRECTORY
python -B -m qa.wipe_live --audit OLD_DIRECTORY --r20-control

Fresh loopback campaign, no supplied save. The opening earns marker #37.
The low-bank jump is the failed grapple line from the original Mine journal.
This tests local gameplay, not progression to Mine or a charge expenditure.
"""
import argparse
import asyncio
from collections import deque
from contextlib import contextmanager
from dataclasses import dataclass
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from net import host
from net.client import Client
from net.server import INPUT_AGE
from qa import health_handoff as survey
from qa.astro_route import INPUT_LIFETIME, mailboxes, relay_inputs
from qa.health_handoff import require
from qa.learn30_route import steer
from qa.shell_flight import SEATS, host_frames, hp, pose, rows
from qa.ski_ride import FIRE, HEADING, IDLE, JUMP, LEFT, SUBSCRIBE


MAP = "Mine_10"
MARKER = (-85.8813553, 92.9990692, 41.2140388)
LIP = ((-78, 95), (-75, 96), (-70, 80))
FIRST_RUN = 393
BANK_PROFILE = "BANK2"
SOLOS = {"party": 0, "unequal": 1, "mixed": 2}
OWNERS = ["1", "2", "3", "4"]
CHANNELS = ("LIFE", "CREDIT", "FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA",
            "KEYS", "ACTIVE", "VEHICLE", "SAMPLE", "STATE", "WORLD")
PAIR = ("checkpoint.txt", "checkpoint-state.bin")
WATCH = "1,35,37"
HEALTH_LOG = "health-receipts.log"
BEFORE_RESTART = "proof/health-before-restart.log"
AT_ACK = "proof/health-at-ack.log"
# Reviewed pre-P108 host builds only. Never take the allowlist from the recording.
R20_HOSTS = {"801da9dd433c1085ffb234ae12cb8da4b70ff714bdfc86e00b9627ef9b7787bd"}


def budget(mode, *, r20_control=False):
    # The zero-HP I44/I45 sequence can leave barely 540 ticks for the
    # restart probes even on a short walk-off. Allow a full-length jump too.
    return 1800 + SOLOS[mode]*1080 + (180 if mode == "mixed" and not r20_control else 0)


class Pilot:
    """Uses only completed socket frames. Each socket runs its own copy."""
    def __init__(self, mode, *, r20_control=False, legacy_opening=False):
        self.west_takeoff = 1.65 if r20_control else 2.85
        self.opening_takeoff = 1.65 if legacy_opening else self.west_takeoff
        self.remaining = SOLOS[mode]
        self.start = FIRST_RUN
        self.restart = self.previous = 0
        self.legs = [0]*4
        self.jumps = [None]*4

    def step(self, t, frame):
        mask = int(frame["LIFE"][0])
        if self.previous == 15 and not mask:
            self.restart = t
        elif self.previous == 1 and not mask and self.remaining:
            self.remaining -= 1
            self.start = t+90
            self.legs, self.jumps = [0]*4, [None]*4
        self.previous = mask
        if mask == 15 or frame["SCENE"] != ["0"] or frame["EGATE"] != ["0"]:
            return IDLE
        if self.restart:
            age = t-self.restart
            return tuple(LEFT if 360+45*i <= age < 378+45*i else 0 for i in range(4))
        if t < self.start:
            return IDLE
        result = []
        for i, pos in enumerate(pose(frame)):
            if mask & (1 << i) or (i and self.remaining):
                result.append(0)
                continue
            # Guests finish the opening west of P1. Rejoin on foot, including
            # after an actual survivor placement, before taking the low bank.
            if self.legs[i] == 0:
                if math.dist(pos[:2], MARKER[:2]) > 1.15:
                    result.append(steer(pos, MARKER))
                    continue
                self.legs[i] = 1
            if self.legs[i] == 1 and math.dist(pos[:2], LIP[0]) <= 1.65:
                self.legs[i] = 2
            # Even standing-start P1 can lose support before the next send
            # plus transit. Use the west run-up's 2.85 gate on every approach;
            # only historical replays retain the late opening pulse.
            takeoff = self.opening_takeoff if i == 0 and self.start == FIRST_RUN else self.west_takeoff
            if self.legs[i] == 2 and math.dist(pos[:2], LIP[1]) <= takeoff:
                self.legs[i] += 1
            age = t-self.start
            key = steer(pos, LIP[self.legs[i]-1])
            if age < 24 and age % 12 >= 9:
                key = 0
            if self.legs[i] == 3:
                self.jumps[i] = self.jumps[i] or t
                air = t-self.jumps[i]
                key |= (JUMP if air < 18 else 0) | (FIRE if 9 <= air < 60 else 0)
            result.append(key)
        return tuple(result)


async def stream(peer, folder, mode):
    pilot = Pilot(mode)
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE+b"FLAGS\nCELLS\nCREDITS\nSAVED\n")

        async def send(tick, key):
            peer.seq += 1
            axis = f" {HEADING}" if key else ""
            line = f"INPUTT {peer.seq} {key} {tick}{axis}\n".encode()
            out.write(line)
            peer.writer.write(line)
            await peer.writer.drain()

        await send(0, 0)
        t, frame = 0, {}
        while True:
            try:
                raw = (await peer._line() if t == budget(mode) else
                       await asyncio.wait_for(peer._line(), .25 if t else .08))
            except asyncio.TimeoutError:
                # Keep the original claim through process replacement. Source
                # zero is a neutral heartbeat and cannot be a gameplay read.
                await send(0, 0)
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Replaced socket")
            out.write(raw)
            kind, stamp, *fields = raw.decode("ascii").split()
            if kind in CHANNELS:
                frame[kind] = fields
            if kind == "WORLD":
                t = int(stamp)
                keys = pilot.step(t, frame)
                if t % 3 == 0 and t < budget(mode):
                    await send(t, keys[peer.slot-1])
                frame = {}


@contextmanager
def observe(folder):
    """Tee P91's real file reads before cleanup, never synthesize an echo."""
    cp = host.recovery.cp
    read, trace, finish = cp.bounded, host.engine_trace, cp.Checkpoints.finish
    proof = folder/"proof"
    proof.mkdir()

    def log(*event):
        with (proof/"events.jsonl").open("a") as out:
            print(json.dumps(event), file=out)

    def snapshot(name):
        # OHR1 appends across processes. Freeze the old child's prefix and
        # the bytes already present when the supervisor reads the real echo.
        if (folder/HEALTH_LOG).is_file():
            shutil.copyfile(folder/HEALTH_LOG, folder/name)

    def tee(path, limit):
        raw = read(path, limit)
        if path == folder/"wipe-applied.bin":
            snapshot(AT_ACK)
        if path.parent == folder and path.name in ("wipe.txt", "wipe-evidence.bin", "wipe-applied.bin",
                                                   "presence.txt", "restore-result.txt"):
            # OK is read once by confirmed() and again by finish().
            dest = proof/path.name
            if dest.exists():
                require(dest.read_bytes() == raw, "Changed supervisor receipt")
            else:
                dest.write_bytes(raw)
            log(path.name)
        return raw

    def launch(env, box, level, rules, directory):
        require(box == folder and level == MAP and env["OSO_EXPECT_MAP"] == MAP
                and all(env[k] == "1" for k in ("OSO_CAMPAIGN", "OSO_RESTART", "OSO_HEALTH_TRANSFER"))
                and not any(k.upper().startswith("OSO_TEST_") for k in env)
                and not {"OSO_ENTRY", "OSO_HEALTH_ENTRY"} & env.keys(), "Unexpected launch")
        path = trace(env, box, level, rules, directory)
        env.update(OSO_SAVE_SURVEY=str(path.with_suffix(".survey.log")), OSO_AI_WATCH=WATCH,
                   OSO_HEALTH_RECEIPTS="1",
                   OSO_MAP_LOG="1", OSO_INPUT_AUDIT=str(folder), OSO_PROFILE=str(folder/"profile"))
        ticket = env.get("OSO_WIPE_DELTA")
        log("engine", path.name, env["OSO_HEALTH_EPOCH"], env.get("OSO_TICK_BASE", "0"),
            env["OSO_WIPE_RUN"], ticket)
        if ticket:
            snapshot(BEFORE_RESTART)
            for name in (*PAIR, "restore.txt", "campaign.json"):
                shutil.copyfile(box/name, proof/name)
            slot, = box.glob("campaign.json.*.osc")
            shutil.copyfile(slot, proof/slot.name)
        return path

    def finished(checks):
        requested = checks.requested
        answer = finish(checks)
        if requested:
            log("finish", answer)
        return answer

    with patch.object(host, "engine_trace", launch), patch.object(cp, "bounded", tee), \
            patch.object(cp.Checkpoints, "finish", finished):
        yield


async def session(folder, mode):
    args = host.parse_args(["--story", "--level", MAP, "--players", "4", "--port", "0", "--persistent",
                            "--campaign", str(folder/"campaign.json"), "--trace-dir", str(folder),
                            "--record-world", "--frames", str(budget(mode)), "--pause-budget", "0"])
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(folder, args, closed))
    tasks, peers = [server], []
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in SEATS:
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Unexpected seat")
        tasks.extend(asyncio.create_task(stream(peer, folder, mode)) for peer in peers)
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)


def record(mode):
    require(hasattr(host, "recovery"), "Need staged recovery host with P108")
    exe = host.ROOT/"patched/build/Release/Rayman2.exe"
    digest = sha256(exe.read_bytes()).hexdigest()
    survey.EVIDENCE.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-wipe-", dir=survey.EVIDENCE))
    print("Evidence", folder, flush=True)
    (folder/"DIAGNOSTIC-START.txt").write_text(f"{MAP} {mode} {digest} OHR1 {BANK_PROFILE}\n")
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    clean["OSO_INPUT_AUDIT"] = str(folder)
    with patch.dict(os.environ, clean, clear=True), host.campaign_writer(folder/"campaign.json"), observe(folder):
        asyncio.run(asyncio.wait_for(session(folder, mode), 120+budget(mode)/15))
    require(sha256(exe.read_bytes()).hexdigest() == digest, "Changed host")
    result = audit(folder)
    (folder/"result.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    return result


@dataclass(frozen=True)
class Anchor:
    key: int
    digest: bytes
    positions: tuple
    block: survey.Health
    world: tuple
    checksum: int


def osc8(row, state):
    """Independent, deliberately narrow reader: itemless Mine #37, 3 SAI, 52 World."""
    require(len(state) == 1628 and state[:4] == b"OSC8", "Expected itemless Mine OSC8")
    fields = row.decode("ascii").split()
    require(len(fields) == 15 and fields[:2] == ["CP2", MAP] and
            row == (" ".join(fields)+"\n").encode() and fields[2].isdecimal(), "Invalid CP2")
    key = int(fields[2])
    coords = tuple(map(float, fields[3:]))
    checksum = survey.checksum(state[:-4])
    require(0 < key <= 0xffffffff and all(abs(x) < 1e6 for x in coords)
            and state[4:36] == MAP.encode().ljust(32, b"\0")
            and struct.unpack_from("<IIIiII", state, 36) == (key, 0, 0, -1, 0, 3)
            and struct.unpack_from("<III", state, 96) == (0, 0, 52)
            and not any(state[-64:-60]) and int.from_bytes(state[-4:], "little") == checksum,
            "Wrong safe header, ledger or FNV")
    block = survey.health(state[-60:-4])
    require(block.presence == block.continuation == 15 and
            all(r[:4] == (seat, 12, 30, 110) for seat, r in enumerate(block.rows, 1))
            and list(struct.iter_unpack("<HBBQ", state[60:96])) ==
            [(0x1084, 1, 0, h) for h in reversed(block.fixed[:3])], "Wrong initial health or SAI")
    expected = {(k, 0): v for k, v in survey.FIELDS.items()}
    expected.update({(42, k): 21 for k in range(1, 46)})
    values = {}
    for uid, family, model, field, width, kind, flags, memory, cell, raw in survey.SCRIPT.iter_unpack(state[108:-64]):
        require((uid, family, model, flags, memory) == (3, 2, 2, 0x5084, 1)
                and expected.pop((field, cell), None) == kind and width == (4 if kind in (5, 21) else 1)
                and not any(raw[width:]), "Unexpected Mine World registration")
        values[field, cell] = int.from_bytes(raw, "little")
    world = tuple(values[k, 0] for k in survey.FIELDS) + tuple(values[42, k] for k in range(1, 46))
    require(world == (0, 0, 255, 0, 1, 1, 0) + (0,)*32 + (12, 12) + (0,)*11,
            "Expected untouched direct Mine inventory")
    return Anchor(key, sha256(row+state).digest(), tuple(coords[i:i+3] for i in range(0, 12, 3)),
                  block, world, checksum)


def selected(folder):
    proof = folder/"proof"
    row, state = ((proof/name).read_bytes() for name in PAIR)
    anchor = osc8(row, state)
    raw = (folder/"campaign.json").read_bytes()
    meta = json.loads(raw, object_pairs_hook=survey.unique)
    signature = meta.pop("sha256")
    identity = meta["campaign_id"], meta["revision"]
    require(signature == sha256(json.dumps(meta, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
            and re.fullmatch("[0-9a-f]{32}", identity[0]) and identity[1] == 1
            and meta["level"] == MAP and meta["visited"] == [MAP] and meta["previous"] is meta["entry"] is None
            and not meta.get("entry_sha256") and (proof/"campaign.json").read_bytes() == raw
            and (folder/"campaign.json.recovery").read_bytes() == survey.sealed(folder/"campaign.json", raw),
            "Not a single fresh campaign")
    tag = sha256(repr(identity).encode()+raw).hexdigest()[:20]
    slot = f"campaign.json.{tag}.osc"
    for where in (folder, proof):
        require([f.name for f in where.glob("campaign.json.*.osc*")] == [slot]
                and (where/slot).read_bytes() == anchor.digest+row+state
                and (where/PAIR[0]).read_bytes() == row and (where/PAIR[1]).read_bytes() == state,
                "Changed primary or staged checkpoint")
    text = row.decode().strip()
    label = f"{MAP} {anchor.key}"
    saved = f"{label} OSC8 3 0 0 52 {anchor.checksum:08x}"
    require((proof/"restore.txt").read_bytes() == row
            and (folder/"checkpoint.log").read_text().splitlines() ==
            [f"CAPTURE {text} OVERLAP", f"RESTORE {text} WIPE"]
            and (folder/"checkpoint-state.log").read_text().splitlines() ==
            [f"CAPTURE {label} 0 0 0 -1", "SAVED "+saved, f"RESTORE {label} 0 0 0 -1", "APPLIED "+saved],
            "Unexpected capture, fallback or application")
    return anchor


def tickets(proof, traces, anchor, boundary, deaths):
    """Reconstruct both complete envelopes from external inputs, never net.wipe."""
    events = [json.loads(line) for line in (proof/"events.jsonl").read_text().splitlines()]
    require(len(events) == 9 and len(events[0]) == len(events[4]) == 6 and
            events[1:4] == [["wipe.txt"], ["wipe-evidence.bin"], ["presence.txt"]] and
            events[5:8] == [["wipe-applied.bin"], ["restore-result.txt"], ["restore-result.txt"]]
            and events[-1] == ["finish", True] and events[-1][1] is True,
            "Missing or out-of-order supervisor receipts")
    old, new = events[0], events[4]
    epoch = anchor.block.epoch
    require(old[:4] == ["engine", traces[0].name, str(epoch), "0"] and old[5] is None
            and new[:4] == ["engine", traces[1].name, str(epoch), str(boundary)]
            and old[4] != new[4] and all(re.fullmatch("[0-9a-f]{32}", e[4]) for e in (old, new))
            and (proof/"wipe.txt").read_bytes() in (f"{boundary}\n".encode(), f"{boundary}\r\n".encode())
            and (proof/"presence.txt").read_bytes() == b"15 1 2 3 4\n"
            and (proof/"restore-result.txt").read_bytes() == b"OK\n", "Wrong launch, presence or primary OK")
    zero = sum(1 << i for i, hclb in enumerate(deaths) if not hclb[0])
    # This route starts at zero charge and never changes it. Even a coherent
    # nonempty loss chain would be foreign evidence.
    common = struct.pack("<Q16sII4s32sBB6x", epoch, MAP.encode(), anchor.key, boundary,
                         b"OSC8", anchor.digest, 15, zero)
    recovered = []
    for seat, (h, c, limit, b) in enumerate(deaths, 1):
        require((c, limit) == anchor.block.rows[seat-1][2:4] and 0 <= b <= c and 0 < (h or b) <= c,
                "Invalid pre-zero sample")
        recovered.append((h or b, c, limit, b))
        common += struct.pack("<I4B", seat, *recovered[-1])
    for tag, launch, name in ((b"OWE1", old, "wipe-evidence.bin"), (b"OWD1", new, "wipe-applied.bin")):
        body = tag+bytes.fromhex(launch[4])+common
        expected = body+survey.checksum(body).to_bytes(4, "little")
        require(len(expected) == 132 and (proof/name).read_bytes() == expected, "Wrong "+name)
        if tag == b"OWD1":
            require(new[5] == expected.hex(), "Ack differs from actual child delta")
    return tuple(recovered)


def socket(folder, seat, frames, commands, polls, relay, saved, boundary):
    log = rows(folder/f"p{seat}.log", socket=True)
    require(next(log) == ["ID", str(seat)], "Wrong socket")
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=OWNERS, LEVEL=["1", MAP])
    received, commits = relay
    sent, saves = {}, []
    t, pos, last = 1, 0, 0
    for kind, *fields in log:
        if kind == "INPUTT":
            seq, key, src, *axis = map(int, fields)
            require(seq == len(sent)+1 and seq in received[seat] and src in commands and (not src or src == t-1)
                    and key == commands[src][seat-1] and axis == ([HEADING] if key else [])
                    and received[seat][seq][:2] == (src, key), f"P{seat} wrong sent control {seq}")
            if src:
                received_at = received[seat][seq][2]
                at = commits[seat, seq][0] if (seat, seq) in commits else received_at
                require(src <= received_at <= at <= min(len(frames), src+INPUT_AGE)
                        and (src > boundary or at <= boundary), f"P{seat} stale relay control {seq}")
            sent[seq] = src, key
        elif kind in hello:
            require(t == 1 and fields == hello.pop(kind), "Wrong handshake")
        elif kind == "NAME":
            require(t == 1 and fields == [fields[0], "Player", fields[0]], "Unexpected rename")
        elif kind == "SAVED":
            require(not pos and int(fields[0]) < t <= boundary and fields[1:] == [MAP], "Late SAVED")
            saves.append(int(fields[0]))
        else:
            require(not hello and t in frames and kind == CHANNELS[pos] and fields[0] == str(t),
                    f"P{seat} missing or unexpected {kind} at {t}")
            f = frames[t]
            if kind == "LIFE":
                dead = int(f[kind][0])
                # The dead see their own timer. Living peers follow the
                # lowest dead seat. Check this independently of the relay.
                target = seat if dead & (1 << (seat-1)) else (dead & -dead).bit_length()
                expected = [str(dead), f[kind][target] if target else "0"]
            elif kind == "ACTIVE":
                expected = ["15"]
            elif kind == "SAMPLE":
                owner, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
                expected = [str(seq)]
                mask = int(f["KEYS"][seat-1])
                if seq:
                    require(seq in sent and (seat, seq) in commits, f"P{seat} missing commit at {t}")
                    src, key = sent[seq]
                    at, lease, committed = commits[seat, seq]
                    require(last <= seq and owner == lease == seat and key == committed == mask
                            and 0 < src <= at < t <= src+INPUT_LIFETIME and polls.get((t, seat)) == (seq, owner, key)
                            and (t <= boundary or src > boundary),
                            f"P{seat} unmatched native input at {t}")
                    last = seq
                else:
                    require(not mask and not owner, "Unacknowledged movement")
            else:
                expected = f[kind]
            require(fields[1:] == expected, f"P{seat} divergent {kind} at {t}")
            pos += 1
            if kind == "WORLD":
                t, pos = t+1, 0
    require(not pos and t == len(frames)+1 and sent.get(1) == (0, 0) and saves == [saved]
            and len(sent) == len(received[seat])
            and [s for s, _ in sent.values() if s] == list(range(3, len(frames), 3)),
            f"P{seat} incomplete feed or checkpoint")


def clock(trace, base, stop):
    native = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(len(native) == stop-base and all(r == ["LEVEL", str(base+i), str(i), MAP]
            for i, r in enumerate(native, 1)), "Broken native/wire clock")
    events = list(rows(trace))
    require([r for r in events if r[0] == "VISIT"] == [["VISIT", "1", MAP]]
            and all(r[0] in ("VISIT", "EDGE", "ENTRY", "BOUNDARY") for r in events)
            and [r for r in events if r[0] == "BOUNDARY"] ==
            ([] if base else [["BOUNDARY", str(stop), "WIPE", MAP, "0"]]), "Wrong native boundary")
    return events


def life_log(trace, *, restart=False):
    log = list(rows(trace.with_suffix(".life.log")))
    rejected = {"HP_SETUP", "UNOWNED", "TEST"}
    if restart:
        rejected.update(("DEATH", "MARKER_SAVE"))
    require(log and not any(r[0] in rejected for r in log), "Extra death, setup or capture")
    return log


def marker(events, life, frames, key, positions):
    receipt, = [r for r in life if r[0] == "MARKER_SAVE"]
    point, = [item.split(",") for item in frames[key]["WORLD"][4:] if item.startswith("37,")]
    touch, = [int(r[1]) for r in events if r[0] == "EDGE" and r[2:] == [MAP, "37", "18", "26", "0", "2", "3"]]
    hero = pose(frames[key])[0]
    require([r[2:] for r in events if r[0] == "ENTRY"] == [["BEGIN", "35"], ["END", "35"]]
            and int(next(r[1] for r in events if r[:1] == ["ENTRY"] and r[2] == "END")) < key < touch < 393
            and receipt[:7] == ["MARKER_SAVE", MAP, str(key), "37", "1", "15", "0"]
            and point[1:3] == ["GenCheckpoint", "CHR_CheckP"] and int(point[3]) & 0x15 == 4
            and math.dist(MARKER, tuple(map(float, point[6:9]))) < .01
            and math.dist(MARKER, tuple(map(float, receipt[7:10]))) < .001
            and math.dist(hero, MARKER) <= 1.50001 and positions[0] == hero
            and positions[1:] == (tuple(map(float, receipt[10:])),)*3
            and any(pose(frames[t])[0] == positions[1] for t in range(key-89, key-2))
            and hp(frames[key]) == (12,)*4+(30,)*4 and frames[key]["LIFE"] == ["0"]*5,
            "Unproven on-foot overlap or support")


def samples(trace):
    result = []
    for kind, *fields in rows(trace.with_suffix(".survey.log")):
        if kind != "OHP1":
            continue
        phase, level, *numbers = fields
        step, seat, owner, lease, h, c, limit, b = map(int, numbers)
        require(level == MAP and seat == owner and 0 <= seat <= 4 and
                (0 < lease < 2**64 if seat else not lease), "Wrong OHP1 owner or lease")
        result.append((phase, step, seat, lease, (h, c, limit, b)))
    return result


def readback(trace, anchor, fixed):
    """RESTORED surveys read live fixed bytes and the registered World after commit."""
    data = list(rows(trace.with_suffix(".survey.log")))
    start, = [i for i, r in enumerate(data) if r == ["SURVEY", MAP, "RESTORED"]]
    require(len([r for r in data[:start] if r[0] == "OHP1"]) == 4, "Late health commitment")
    group = []
    for row in data[start+1:]:
        if row[0] == "SURVEY":
            break
        group.append(row)
    cells = [tuple(map(int, r[1:])) for r in group if r[0] == "CELL"]
    live = [tuple(map(int, r[1:])) for r in group if r[0] == "HEALTH" and r[2] == "1"]
    require(cells == list(enumerate(anchor.world[7:])) and len({r[0] for r in live}) == 3
            and sorted(r[2:] for r in live) == [(i, *fixed[:3]) for i in range(3)],
            "Wrong post-commit World or fixed health")


def headings(trace, frames, base, leases):
    applied = {seat: set() for seat in SEATS}
    for kind, step, seat, lease, level, key, owner, seq, axis, x, y in rows(trace.with_suffix(".heading.log")):
        t, slot = base+int(step), int(seat)
        require(kind == "HEADING1" and level == MAP and slot in SEATS, "Wrong heading visit")
        if int(axis) != HEADING or t not in frames:
            continue
        require(leases.setdefault(slot, int(lease)) == int(lease) > 0, "Changed actor lease")
        f = frames[t]
        if (f["SAMPLES"][2*slot-2:2*slot] == [owner, seq] and owner == seat
                and f["KEYS"][slot-1] == key and int(key) & 15
                and math.dist((float(x), float(y)), (0, 1)) < .001):
            applied[slot].add(t)
    require(len(set(leases.values())) == 4, "Missing or aliased actor")
    return applied


def fall(frames, seat, start, end, raw, applied, *, r20_control=False):
    """Prove falling motion and actual damage *before* a new LIFE bit."""
    i = seat-1
    shot = [t for t in range(start, end) if int(frames[t]["KEYS"][i]) & JUMP]
    require(shot and shot[0] > start and len([t for t in applied if start <= t < shot[0]]) >= 6,
            f"P{seat} no approach or jump")
    jump = shot[0]
    require(any(math.dist(pose(frames[t])[i], MARKER) < 1.6 for t in range(start, jump))
            and math.dist(pose(frames[jump])[i][:2], LIP[1]) < 3
            and all(math.dist(pose(frames[t-1])[i], pose(frames[t])[i]) < 2 for t in range(start+1, end)),
            f"P{seat} discontinuous approach")
    hit = next((t for t in range(jump, end) if hp(frames[t])[i] < hp(frames[jump-1])[i]), None)
    require(hit and jump < hit < end-1, f"P{seat} missing delayed damage before {end}")
    bank = pose(frames[hit])[i]
    peak = max(pose(frames[t])[i][2] for t in range(jump, hit))
    distance = math.dist(bank, (-73.55, 87.97, 37.98))
    # The r20 near-bank line was a walk-off. Never count it as a new jump.
    # Guests enter clip 143; P1's zero-HP variant continues through I44/I45.
    near = (r20_control and 10 <= hit-jump <= 50
            and math.dist(bank, (-75.2, 93.5, 37.97)) < 1.5 and abs(bank[2]-37.97) < .02
            and 39 <= pose(frames[jump])[i][2] < 40
            and all(pose(frames[t])[i][2] <= pose(frames[t-1])[i][2]+.001 for t in range(jump, hit+1))
            and len(frames[hit]["KEYS"]) == 12
            and ((seat != 1 and end-hit == 104 and int(frames[hit]["KEYS"][8+i]) >> 16 == 143)
                 or (seat == 1 and not raw[0] and end-hit == 707 and int(frames[hit]["KEYS"][8]) >> 16 == 145))
            and all(pose(frames[t])[i] == bank for t in range(hit, end)))
    require((peak > 42 and distance < 5) or near,
            f"P{seat} failed bank jump {jump}: peak {peak:.3f}, hit {hit} distance {distance:.3f}")
    require(all(hp(frames[t])[i] == raw[0] for t in range(hit, end))
            and not int(frames[end-1]["LIFE"][0]) & (1 << i) and hp(frames[end])[i] == 0
            and int(frames[end]["LIFE"][0]) & (1 << i), f"P{seat} unproven pre-zero fall")
    return hit


def health_logs(folder, digest, version, r20_control):
    """Only an explicitly pinned pre-OHR1 recording can use the weaker audit."""
    log, old, ack = (folder/name for name in (HEALTH_LOG, BEFORE_RESTART, AT_ACK))
    if r20_control:
        require(not version and digest in R20_HOSTS and not any(p.exists() for p in (log, old, ack)),
                "Expected a receipt-free r20 control with the pinned host hash")
        return None, None
    require(version in (["OHR1"], ["OHR1", BANK_PROFILE]) and digest not in R20_HOSTS
            and all(p.is_file() for p in (log, old, ack)),
            "Missing OHR1 evidence or pre-P108 host")
    data, prefix = log.read_bytes(), old.read_bytes()
    require(data == ack.read_bytes() and data.startswith(prefix), "Changed OHR1 child or echo evidence")

    def parse(chunk):
        require(chunk.endswith(b"\n"), "Empty or partial OHR1 child")
        return [line.split(" ") for line in chunk[:-1].decode("ascii").split("\n")]

    return parse(prefix), parse(data[len(prefix):])


def receipt(row, phase, sim, tick, seat, lease, frame, actors):
    """Bind the entire OHR1 identity in this child. Pool IDs can recur after restart."""
    owner = frame["OWNERS"][seat-1]
    require(len(row) >= 9 and row[:8] == ["OHR1", phase, MAP, str(sim), str(tick), str(seat), owner, str(lease)]
            and owner == str(seat) and 0 < lease < 2**64 and re.fullmatch("[1-9][0-9]{0,9}", row[8]),
            f"Wrong OHR1 {phase} binding at {tick} P{seat}")
    actor = int(row[8])
    require((actor == 1 if seat == 1 else 65537 <= actor <= 0xffffffff)
            and actors.setdefault(seat, actor) == actor and len(set(actors.values())) == len(actors),
            f"Wrong OHR1 {phase} actor at {tick} P{seat}")
    return row[9:]


def death_receipts(log, records, life, frames, opcodes, long_zero):
    # T57's clock() excludes held publications. Each AI step emits all
    # MARKs in LIFE notice order, then RAWs in post-AI OHP1 capture order.
    samples = {(t, seat): (lease, values) for phase, t, seat, lease, values in records
               if phase in ("DEATH_POSITIVE", "DEATH_ZERO")}
    marks = [(int(r[1])+1, int(r[2]).bit_length()) for r in life if r[0] == "DEATH"]
    expected = [(t, "MARK", seat) for t, seat in marks] + [(t, "RAW", seat) for t, seat in samples]
    expected.sort(key=lambda item: item[:2])
    require(len(log) == len(expected) and sorted(marks) == sorted(samples)
            and marks == sorted(marks, key=lambda mark: mark[0]), "Unpaired OHR1 death evidence")
    actors = {}
    for row, (t, phase, seat) in zip(log, expected):
        lease, values = samples[t, seat]
        fields = receipt(row, phase, t-1 if phase == "MARK" else t, t, seat, lease, frames[t], actors)
        if phase == "MARK":
            if seat == 1 and t in long_zero:
                require(fields == ["I45", "1", "M58", "27", "P92"], f"Wrong OHR1 I45 site at {t}")
            else:
                require(len(fields) == 5 and fields[:3] == ["I22", "1", "M7"] and fields[3] in ("32", "36")
                        and fields[4] in ("P79", "P92") and (seat != 1 or fields[4] == opcodes[t]),
                        f"Wrong OHR1 delayed death site or opcode at {t} P{seat}")
        else:
            # H is the actual sample (including zero), never inferred from
            # the opcode, the life-written wire zero or the recovered H.
            require(fields == list(map(str, values)), f"Wrong OHR1 RAW sample at {t} P{seat}")


def placed_receipts(log, first, frame, anchor, leases, recovered):
    require(len(log) == len(SEATS), "Missing or duplicate OHR1 PLACED seat")
    actors = {}
    positions, health, keys = pose(frame), hp(frame), frame["KEYS"]
    for i, row in enumerate(log):
        seat = i+1
        fields = receipt(row, "PLACED", 1, first, seat, leases[seat], frame, actors)
        require(len(fields) == 14 and fields[:2] == [str(anchor.key), "WIPE"]
                and fields[7:] == list(map(str, recovered[i]+recovered[0][:3]))
                and (health[i], health[4+i]) == recovered[i][:2], f"Wrong OHR1 PLACED health or source P{seat}")
        xyz = tuple(map(float, fields[2:5]))
        yaw, anim = int(keys[4+i]), int(keys[8+i])
        require(fields[2:5] == [format(v, ".9g") for v in xyz] and xyz == positions[i]
                and math.dist(xyz, anchor.positions[i]) < .01 and 1 <= yaw <= 65536
                and 0 < anim <= 0xffffffff and anim & 0xffff and fields[5:7] == [str(yaw), str(anim)],
                f"Wrong OHR1 PLACED pose P{seat}")


def zero_tail(tail, ops, hit, end, frames, action_ends):
    """Mine's true-zero I22 exit reads H before I44, not at I45's M58."""
    read, write = "eFunc_GetHitPoints", "eProc_SetHitPoints"
    # A full jump can enter clip 147 before 145/146, adding 66 ticks
    # inside I22 only. Bind this route to the wire and both AI action ends.
    keys = frames[hit]["KEYS"]
    extended = len(keys) == 12 and int(keys[8]) >> 16 == 147
    turn = hit + (371 if extended else 305)
    finish = turn+340
    require(end == finish+62 and tail == [(turn, "22", "44"), (finish, "44", "45")],
            "Wrong I45 zero tail transitions")
    if extended:
        require([t for t in action_ends if hit <= t <= turn] == [hit+267, turn]
                and ops.get(hit+267) == [write, read]
                and all(len(frames[hit+n]["KEYS"]) == 12 and int(frames[hit+n]["KEYS"][8]) >> 16 == clip
                        for n, clip in ((68, 145), (102, 146), (267, 143))),
                "Unbound I45 clip 147 sequence")
    require(ops.get(turn) == [write, read, read, write] and ops.get(finish) == [write, write]
            and all(write in ops.get(t, ()) for t in range(hit, end))
            and ops.get(end) == [write, "eProc_FixePositionPerso", "eProc_PlayerIsDeadWithPlacement"],
            "Unbound Mine zero fall HP/death call")


def deaths(trace, life, frames, anchor, boundary, mode, *, receipts=None, r20_control=False):
    require(not r20_control or receipts is None, "Cannot mix OHR1 and r20 control falls")
    records = samples(trace)
    leases = {seat: lease for _, _, seat, lease, _ in records[:5] if seat}
    require(set(leases) == set(SEATS) and records[:5] ==
            [("EXIT", anchor.key, 0, 0, anchor.block.fixed)] +
            [("EXIT", anchor.key, seat, leases[seat], anchor.block.rows[seat-1][1:]) for seat in SEATS],
            "Missing native capture rows")
    applied = headings(trace, frames, 0, leases)
    raw = {}
    previous_step = anchor.key
    for phase, t, seat, lease, values in records[5:]:
        require(phase in ("DEATH_POSITIVE", "DEATH_ZERO", "PLACEMENT") and previous_step <= t <= boundary
                and seat and lease == leases[seat] and (t, seat) not in raw
                and (phase == "DEATH_ZERO") == (values[0] == 0)
                and values[1:3] == (30, 110) and all(0 <= v <= 30 for v in (values[0], values[3])),
                "Invalid native death sample")
        previous_step = t
        raw[t, seat] = phase, values
    calls, direct, ops, opcodes, long_zero = [], set(), {}, {}, set()
    action_ends = []
    edges = [(int(r[1]), r[7], r[8]) for r in rows(trace) if r[0] == "EDGE" and
             len(r) == 9 and r[2:7] == [MAP, "1", "0", "0", "0"]]
    require(all(a[0] <= b[0] for a, b in zip(edges, edges[1:])), "Out-of-order Mine transitions")
    previous_step = 0
    for level, t, uid, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        require(level == MAP and not name.startswith("eProc_ChangeMap"), "Unexpected map or transition")
        t = int(t)
        require(previous_step <= t <= boundary, "Out-of-order Mine AI call")
        previous_step = t
        if (uid, rule, name, value) == ("1", "1", "eCond_CheckActionEnd", "1"):
            action_ends.append(t)
        if (uid, rule, value) == ("1", "1", "-1") and name in (
                "eFunc_GetHitPoints", "eProc_SetHitPoints", "eProc_FixePositionPerso",
                "eProc_PlayerIsDeadWithPlacement", "eProc_PlayerIsDead"):
            ops.setdefault(t, []).append(name)
        if name == "eProc_SubHitPoints" or name.startswith("eProc_PlayerIsDead"):
            require((uid, rule, value) == ("1", "1", "-1"), "Unbound native HP/death call")
            require(name in ("eProc_SubHitPoints", "eProc_PlayerIsDeadWithPlacement", "eProc_PlayerIsDead"),
                    "Unknown death call")
            # A script call proves the source, not whether H reached zero.
            calls.append((t, "hit" if name == "eProc_SubHitPoints" else "death"))
            if name.startswith("eProc_PlayerIsDead"):
                opcodes[t] = "P79" if name == "eProc_PlayerIsDead" else "P92"
                if "eFunc_GetHitPoints" in ops[t]:
                    direct.add(t)
    expected, notices, rounds = [], [], []
    final, changes = {}, {}
    start = anchor.key
    for t in range(anchor.key+1, boundary+1):
        before, now = (int(frames[k]["LIFE"][0]) for k in (t-1, t))
        if before & ~now:
            require(before == 1 and not now and set(final) == {1} and len(rounds) < SOLOS[mode],
                    "Unplanned revival")
            dead, value = final[1]
            require(t == dead+600 and raw.pop((t, 1), None) == ("PLACEMENT", value)
                    and any(r[:4] == ["RECOVER", str(t), "1", "22"] for r in life)
                    and any(r[:3] == ["LIFE", str(t), "0"] and r[-1] == "2" for r in life)
                    and hp(frames[t])[:4] == (value[0], 12, 12, 12)
                    and math.dist(*pose(frames[t])[:2]) < .5, "Incorrect survivor placement")
            rounds.append(dict(death=dead, placement=t, health=value))
            changes[t, 1] = value[0]
            final.clear()
            start = t
        for seat in SEATS:
            bit = 1 << (seat-1)
            if not now & bit or before & bit:
                continue
            phase, value = raw.pop((t, seat), ("", None))
            require(phase in ("DEATH_ZERO", "DEATH_POSITIVE"), "No pre-zero proof")
            hit = fall(frames, seat, start, t, value, applied[seat], r20_control=r20_control)
            notices.append((t-1, bit))
            changes[hit, seat], changes[t, seat] = value[0], 0
            if seat == 1:
                hazard = [edge for edge in edges if hit <= edge[0] <= t]
                terminal = (hit, "15", "22")
                require(hazard.count(terminal) == 1, "P1 did not enter the delayed Mine hazard")
                tail = hazard[hazard.index(terminal)+1:]
                if tail:
                    require(mode == "mixed" and phase == "DEATH_ZERO", "P1 left I22 before the delayed death")
                    zero_tail(tail, ops, hit, t, frames, action_ends)
                    long_zero.add(t)
                else:
                    require(t in direct, "Unbound native HP/death call")
                expected.extend([(hit, "hit"), (t, "death")])
            final[seat] = t, value
        timers = [max(0, 10-(t-final[s][0])//60) if now != 15 and s in final else 0 for s in SEATS]
        require(list(map(int, frames[t]["LIFE"][1:])) == timers, f"Wrong spectator clocks at {t}")
    require(not raw and len(rounds) == SOLOS[mode] and set(final) == set(SEATS) and calls == expected
            and sorted(tuple(map(int, r[1:])) for r in life if r[0] == "DEATH") == sorted(notices)
            and any(r[:3] == ["LIFE", str(boundary-89), "15"] and r[-1] == "4" for r in life)
            and max(t for t, _ in final.values()) == boundary-89, "Unmatched native death, action or wipe")
    current = [12]*4
    for t in range(anchor.key, boundary+1):
        for i in range(4):
            current[i] = changes.get((t, i+1), current[i])
        require(hp(frames[t])[:4] == tuple(current), f"Unexplained health change at {t}")
    result = tuple(final[s][1] for s in SEATS)
    require(all(v[0] > 0 for v in result[1:]) and (result[0][0] == 0) == (mode == "mixed")
            and (mode == "party" or result[0][0] < min(v[0] for v in result[1:])),
            "Did not achieve requested pre-zero case")
    if receipts is not None:
        death_receipts(receipts, records[5:], life, frames, opcodes, long_zero)
    return result, rounds, [final[s][0] for s in SEATS]


def placement(trace, frames, anchor, boundary, recovered, *, receipts=None):
    entries = samples(trace)
    leases = {seat: lease for _, _, seat, lease, _ in entries if seat}
    require(set(leases) == {2, 3, 4} and entries == [("ENTRY", 1, 0, 0, recovered[0])] +
            [("ENTRY", 1, seat, leases[seat], recovered[seat-1]) for seat in (2, 3, 4)],
            "Wrong immediate fixed/guest commit")
    readback(trace, anchor, recovered[0])
    first = boundary+1
    require(len(frames) >= first+540 and all(math.dist(a, b) < .01 for a, b in
            zip(anchor.positions, pose(frames[first]))), "Missing first-frame CP2 placement")
    expected = tuple(r[0] for r in recovered)+(30,)*4
    require(all(hp(frames[t]) == expected and frames[t]["LIFE"] == ["0"]*5
                for t in range(first, len(frames)+1)), "Recovery health or life drift")
    require(trace.with_suffix(".heading.log").is_file(), "Missing restart headings")
    applied = headings(trace, frames, boundary, leases)
    if receipts is not None:
        # ENTRY uses seat zero for fixed; headings supplies P1's new lease.
        placed_receipts(receipts, first, frames[first], anchor, leases, recovered)
    moves = []
    for i, seat in enumerate(SEATS):
        begin = first+360+45*i
        active = [t for t in range(begin, begin+36) if int(frames[t]["KEYS"][i]) == LEFT]
        require(len(set(active) & applied[seat]) >= 6 and
                all(sum(map(int, frames[t]["KEYS"][:4])) == LEFT for t in active)
                and frames[begin+36]["KEYS"][:4] == ["0"]*4, f"P{seat} missing independent pulse")
        delta = [math.dist(a[:2], b[:2]) for a, b in zip(pose(frames[active[0]]), pose(frames[active[-1]]))]
        require(delta[i] > .05 and max(delta[:i]+delta[i+1:]) < .05, f"P{seat} no independent motion")
        moves.append(delta[i])
    return moves


def audit(folder, *, r20_control=False):
    level, mode, digest, *version = (folder/"DIAGNOSTIC-START.txt").read_text().split()
    require(level == MAP and mode in SOLOS and re.fullmatch("[a-f0-9]{64}", digest)
            and not any((folder/name).exists() for name in (
                "DIAGNOSTIC-SYNTHETIC.txt", "checkpoint-state.entry", "checkpoint-state.exit",
                "restore.txt", "restore-result.txt", "restore-previous.txt", "wipe.txt",
                "wipe-evidence.bin", "wipe-applied.bin", "transition.txt", "campaign-rules-error.txt")),
            "Unexpected entry, exit or pending recovery")
    old, new = health_logs(folder, digest, version, r20_control)
    anchor = selected(folder)
    boundary = int((folder/"proof/wipe.txt").read_bytes())
    frames = host_frames(folder)
    require(len(frames) == budget(mode, r20_control=r20_control) and 90 < anchor.key < FIRST_RUN < boundary < len(frames)
            and list(rows(folder/"maps.txt")) == [["1", MAP], [str(boundary+1), MAP]], "Wrong session clocks")
    first, second = sorted(folder.glob("*.trace"))
    events = clock(first, 0, boundary)
    clock(second, boundary, len(frames))
    life = life_log(first)
    life_log(second, restart=True)
    marker(events, life, frames, anchor.key, anchor.positions)
    # Select one exact input replay from the header; never retry a mismatch.
    pilot = Pilot(mode, r20_control=r20_control, legacy_opening=version == ["OHR1"])
    commands = {0: IDLE}
    for t, f in frames.items():
        health, mask = hp(f), int(f["LIFE"][0])
        require(f["OWNERS"] == OWNERS and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["EGATE"] == f["SCENE"] == ["0"] and not any(map(int, f["VEHICLE"]))
                and f["CREDIT"] == ["0", "0", "-1"] and f["WORLD"][3] == "0"
                and tuple(map(int, f["FLAGS"]+f["CELLS"])) == anchor.world and health[4:] == (30,)*4
                and all(health[i] == 0 and f["KEYS"][i] == "0" and f["SAMPLES"][2*i:2*i+2] == ["0", "0"]
                        for i in range(4) if mask & (1 << i))
                and (mask == 15) == (boundary-89 <= t <= boundary)
                and (t > anchor.key or (not mask and health[:4] == (12,)*4)), f"Host mismatch at {t}")
        keys = pilot.step(t, f)
        if t % 3 == 0:
            commands[t] = keys
    raw, rounds, ticks = deaths(first, life, frames, anchor, boundary, mode, receipts=old, r20_control=r20_control)
    recovered = tickets(folder/"proof", (first, second), anchor, boundary, raw)
    moves = placement(second, frames, anchor, boundary, recovered, receipts=new)
    # Bind native polls to the latest mailbox write on the shared clock.
    # A prior matching seq in the same child is insufficient after release.
    writes = {seat: deque() for seat in SEATS}
    relay = relay_inputs(folder, OWNERS, writes=writes)
    polls = mailboxes(folder, len(frames), complete=True, writes=writes)
    for seat in SEATS:
        socket(folder, seat, frames, commands, polls, relay, anchor.key, boundary)
    return dict(diagnostic=True, campaign_credit=False, mode=mode, host_sha256=digest, level=MAP,
                evidence="r20-control-only" if old is None else "OHR1", native_health=old is not None,
                receipt_pairs=0 if old is None else len(old)//2, placed_rows=0 if new is None else len(new),
                marker=37, checkpoint=anchor.key, generation=anchor.digest.hex(), solo=rounds,
                deaths=ticks, pre_zero=raw, wipe=boundary, restored=boundary+1, health=recovered,
                moves=moves, shared_ticks=len(frames))


def archives():
    """Recorded controls: one fall, a ride wipe, an earned marker and an HP setup."""
    folder = survey.EVIDENCE/"diagnostic-mine-2jur7fii"
    frames = host_frames(folder)
    trace, = folder.glob("*.trace")
    life = life_log(trace)
    row, state = next(folder.glob("*.osc.bak")).read_bytes()[32:].split(b"\n", 1)
    positions = tuple(tuple(map(float, row.split()[i:i+3])) for i in range(3, 15, 3))
    marker(list(rows(trace)), life, frames, 267, positions)
    pilot = Pilot("unequal", legacy_opening=True)
    expected = {t: pilot.step(t, frames[t]) for t in range(1, 1265)}
    for seat in SEATS:
        sends = [(int(s), int(k), axis) for kind, _, k, s, *axis in
                 (r for r in rows(folder/f"p{seat}.log") if r[0] == "INPUTT") if 0 < int(s) <= 1264]
        require(sends == [(t, key, [str(HEADING)] if key else []) for t in range(3, 1265, 3)
                          for key in (expected[t][seat-1],)], "Changed archived approach")
    leases = {int(r[2]): int(r[3]) for r in rows(trace.with_suffix(".movement.log"))
              if r[0] == "MOVE1" and r[1] == "267"}
    hit = fall(frames, 1, 267, 664, (7,), headings(trace, frames, 0, leases)[1])
    require(hit == 560 and ["DEATH", "663", "1"] in life and hp(frames[1264])[0] == 30
            and state[:4] == b"OSC5" and not any(f["LIFE"][0] == "15" for f in frames.values()),
            "Expected legacy max-fill, no wipe")
    ride = survey.EVIDENCE/"astro-route-5_wo0nqu"
    old = sorted(ride.glob("*.trace"))[0]
    require(["BOUNDARY", "477", "WIPE", "Astro_10", "0"] in list(rows(old)) and
            ["DEATH", "387", "15"] in list(rows(old.with_suffix(".life.log"))), "Missing ride control")
    earned = survey.EVIDENCE/"traversal-nrgq795r"
    from qa.marker_receipt import verify
    require(verify(earned)["trigger"] == dict(actor=65, seat=2, after_restore=False), "Missing P2 control")
    low = survey.EVIDENCE/"ability-jl3m93cc"
    setup, = low.glob("*.life.log")
    controls = list(rows(setup))
    require(["HP_SETUP", "420", "2", "2"] in controls and ["DEATH", "817", "2"] in controls
            and ["RECOVER", "1418", "2", "22", "106", "106"] in controls, "Missing low-HP control")
    for path in (folder, ride, earned, low):
        require(not (path/"proof/wipe-applied.bin").exists(), "Unexpected recovery acknowledgement")
    return dict(mine_hit=hit, mine_death=664, legacy_return=1264, ride_wipe=477,
                learn_marker=65, excluded_setup=420, verified_wipes=0)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    group = cli.add_mutually_exclusive_group(required=True)
    group.add_argument("--archives", action="store_true")
    group.add_argument("--audit", type=Path)
    group.add_argument("--record", choices=tuple(SOLOS))
    cli.add_argument("--r20-control", action="store_true",
                     help="Only with --audit: weaker receipt-free control pinned to a trusted r20 host digest")
    args = cli.parse_args()
    if args.r20_control and not args.audit:
        cli.error("--r20-control requires --audit")
    print(json.dumps(archives() if args.archives else audit(args.audit, r20_control=args.r20_control)
                     if args.audit else record(args.record),
                     indent=2))
