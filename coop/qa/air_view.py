"""Optional WGL replay of T96's native Whale_05 host journal.

python -B -m qa.air_view --source T96_DIRECTORY --check-source
python -B -m qa.air_view --source T96_DIRECTORY --record
python -B -m qa.air_view --source T96_DIRECTORY --verify VIEW_DIRECTORY

Only --record starts two hidden Join Game clients and a loopback relay. No
host, fabricated companions, save, game input or simulated refill on replay.
"""
from __future__ import annotations

import argparse
import asyncio
from contextlib import redirect_stdout
from dataclasses import dataclass
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from unittest.mock import patch

from net import host, server
from qa import air_pixels
from qa.grapple_script import require
from qa.peer_check import CODE, fingerprint
from qa.private_live import ROOT, check_join, join_keys
from qa.shell_flight import rows


MAP = "Whale_05"
SEATS = (1, 2)
LEVEL = b"LEVEL 1 Whale_05\n"
TAGS = {b"ID", b"AIRHUD", b"TIMED", b"GENERATIONS", b"LEVEL", b"LIFE", b"MAXHP",
        b"ACTIVE", b"SCENE", b"EGATE", b"AIR", b"AIRDATA", b"STATE", b"WORLD", b"WREF"}


def published(frame, points):
    """Dry P1, cold P2 owner=2/socket=2. Full means no companion, not zero."""
    expected = None
    if points < 300:
        expected = ["0"]*4 + ["2", "2", str(int(points)), "300"] + ["0"]*8
    return (0 <= points <= 300 and frame.get("AIRDATA") == expected and
            (not expected or list(frame).index("AIRDATA") < list(frame).index("STATE")))


@dataclass(frozen=True)
class Replay:
    packets: dict
    frames: dict
    air: dict
    meta: dict

    def phase(self, t):
        if t < self.meta["begin"]:
            return "transient" if t in self.air else "dry"
        if t < self.meta["full"]:
            return "dive"
        if t < self.meta["again"]:
            return "clear"
        return "low" if t >= self.meta["low"] else "again"

    def captures(self):
        # Sample across both dives; these are flips, never network timestamps.
        return sorted(set(range(1200, 2110, 32)) |
                      set(range(self.meta["low"]+600, self.meta["last"]+1250, 40)))


def display_window(bank, frames, water, events, visit):
    """Select the living display prefix from a fully audited T96 bank visit."""
    entry, surface, full, again = (visit[k] for k in ("entry", "surface", "full", "again"))
    changes = {e.t: e for e in events if e.seat == 2 and e.op in ("F106", "P382_SURFACE")}
    dives = [t for t, e in changes.items() if e.op == "F106"]
    # The first icon step after swim entry debits once. Its real reading
    # belongs on the wire, but cannot count as a sustained dive or clear.
    transient = entry+1
    refill = changes.get(transient+1)
    require(len(dives) >= 2 and dives[0] == transient and refill and
            refill.op == "P382_SURFACE" and refill.a < refill.c == 300,
            "Missing P2 entry debit or immediate refill")
    begin = dives[1]
    low = next((t for t in dives if 0 < changes[t].c < 50), None)
    require(low and 475 <= begin < 615 < surface <= full < 925 < again < low
            and full < again-60, "Missing Whale_05 dive, surface, clear gap or second dive")
    last = low+140  # stop while alive, before depletion damage
    require(last < visit["depletion"] and last <= len(frames) and
            all(bank.swimming(water, t, 2) for t in range(entry, last+1)) and
            [t for t in dives if t <= last] == [transient, *range(begin, surface), *range(again, last+1)]
            and [t for t, e in changes.items() if e.op == "P382_SURFACE" and e.c > e.a and t <= last]
            == [transient+1, *range(surface, full+1)], "Interrupted P2 dive or refill")
    require([(e.t, e.c) for e in events if e.seat == 2 and e.op == "F102_LOW" and e.t <= last]
            == [(t, changes[t].c) for t in range(low, last+1)], "Mistimed or missing P2 LOW AIR")
    points, air = 300, {}
    for t in range(1, last+1):
        f = frames[t]
        if t in changes:
            points = changes[t].c
        require(f["LIFE"] == ["0", "0"] and min(map(int, f["WORLD"][:2])) > 0 and
                (t < 105 or not any(water[t, 1][:3]) and
                 math.dist(bank.xyz(f, 1), bank.xyz(frames[105], 1)) < .1) and f["KEYS"][0] == "0" and
                published(f, points), f"Invalid or missing private AIRDATA at {t}")
        if points < 300:
            air[t] = int(points)
    dives = set(dives)
    require(set(air) == {transient} | set(range(begin, full)) | set(range(again, last+1)) and
            min(air.values()) > 0 and
            sum(bank.swimming(water, t, 2) and bank.xyz(frames[t], 2)[2] < -32
                and frames[t]["KEYS"][1] == "513" and t in dives for t in range(begin, 616)) >= 30
            and sum(frames[t]["KEYS"][1] == "17" for t in range(615, full)) >= 50,
            "Unproven P2 dive or controlled ascent")
    return air, dict(entry=entry, transient=transient, begin=begin, surface=surface, full=full,
                     again=again, low=low, last=last)


def source(base):
    # Import only on the opt-in path. Re-audit raw input, leases, actor steps
    # and native arithmetic; neither a T96 summary nor a HUD fixture suffices.
    try:
        from qa import whale_air as bank
    except ImportError as exc:
        raise RuntimeError("Install T96 qa.whale_air and its dependencies first") from exc
    folder = base/MAP
    world, = folder.glob("*.world.log")
    digest = sha256(world.read_bytes()).hexdigest()
    ledger = sha256((folder/"air.log").read_bytes()).hexdigest()
    trace, frames, release = bank.timeline(folder, MAP)
    axes = bank.sockets(folder, MAP, frames)
    leases, water, deaths, life = bank.mechanics(trace, MAP, frames, axes)
    bank.handoff(folder, MAP, frames, water, release)
    events = bank.ledger(rows(folder/"air.log"), MAP, leases, frames)
    bank.publications(frames, events)
    # Round 2 binds both BANK1 rows to release+1 and proven placement+1,
    # including the second permission beyond the prefix we actually replay.
    visit = bank.bank(trace, frames, water, events, deaths, life, leases[2])
    require(1 < release+1 < visit["wet"], "Missing permission before P2 water entry")
    air, window = display_window(bank, frames, water, events, visit)
    last = window["last"]
    raw = world.read_bytes()
    require(sha256(raw).hexdigest() == digest and sha256((folder/"air.log").read_bytes()).hexdigest() == ledger,
            "Host journal changed during audit")
    packets, packet = {}, bytearray()
    for line in raw.splitlines(keepends=True):
        packet.extend(line)
        if line.startswith(b"WORLD "):
            packets[len(packets)+1] = bytes(packet)
            packet.clear()
            if len(packets) == last:
                break
    build = (folder/"host.sha256").read_text().strip()
    require(len(packets) == last and re.fullmatch("[0-9a-f]{64}", build), "Short replay or missing build")
    meta = dict(host=build, world=digest, air=ledger, lease=leases[2], wet=visit["wet"],
                permissions=[release+1, visit["returned"]+1], **window)
    return Replay(packets, frames, air, meta)


def observe(outputs):
    """Tap actual transport writes *after* batching. Never retain tickets or names."""
    original = server.Peer.connection_made

    def connect(peer, transport):
        class Tee:
            def __getattr__(self, name):
                return getattr(transport, name)

            def write(self, data):
                transport.write(data)
                for line in data.splitlines(keepends=True):
                    if line.split(None, 1)[0] in TAGS:
                        outputs[peer.slot].extend(line)
        original(peer, Tee())
    return patch.object(server.Peer, "connection_made", connect)


def wire(path, seat, replay):
    """Bind the negotiated private line to each ordered pair, including delta bases."""
    stream = iter(path.read_bytes().splitlines(keepends=True))
    require(next(stream, None) == b"ID %d\n" % seat, "Wrong relay seat")
    hello, generations = [], []
    for line in stream:
        if line == LEVEL:
            break
        if line.startswith(b"GENERATIONS "):
            generations.append(line)
        else:
            require(generations, "Missing generation before negotiation")
            hello.append(line)
    else:
        raise ValueError("Missing Whale_05 LEVEL")
    require((generations == [b"GENERATIONS 1 2 0 0\n"] or seat == 1 and
             generations == [b"GENERATIONS 1 0 0 0\n", b"GENERATIONS 1 2 0 0\n"]) and
            hello == [b"TIMED 1\n", b"AIRHUD 1 %d %d\n" % (seat, seat)], "Bad AIRHUD negotiation")
    previous, counts = None, 0
    readings = {}
    for t, packet in replay.packets.items():
        parts = {r.split()[0]: r for r in packet.splitlines(keepends=True)}
        expected = [parts[k] for k in (b"LIFE", b"MAXHP", b"SCENE", b"EGATE")]
        expected.append(b"ACTIVE %d 3\n" % t)
        if seat == 2 and t in replay.air:
            expected.append(b"AIR %d 2 2 2 %d 300\n" % (t, replay.air[t]))
        world = parts[b"WORLD"]
        end = server.world_reference(previous, world) if previous and t % 60 else world
        counts += end.startswith(b"WREF ")
        expected.extend((parts[b"STATE"], end))
        value = None
        for row in expected:
            actual = next(stream, None)
            require(actual == row, f"P{seat} missing, leaked or wrong {row.split()[0]!r} at {t}")
            if actual.startswith(b"AIR "):
                value = int(actual.split()[5])
        readings[t] = value
        previous = world
    require(next(stream, None) is None, "Trailing guest data")
    return readings, counts


def label(points):
    return ("LOW " if points < 50 else "") + f"AIR {points} OF 300"


@dataclass
class Draw:
    tick: int
    points: int | None
    camera: bool = False
    view: bool = False
    frame: int = 0
    box: tuple | None = None


def passes(lines, seat, frames, readings):
    """One append stream, in native call order. GameEng flips the *previous*
    backbuffer after the next APPLY/VIEW/CAMERA and before drawing its HUD.
    HUD ordinals, guest pass numbers, flips and host ticks are separate clocks.
    """
    current = previous = viewport = epoch = None
    draws, shots = [], {}
    ordinal = captured = 0
    gl = False
    for row in lines:
        kind = row[0]
        if kind == "GliGL3:":
            require(not gl and "OpenGL" in row, "Invalid GL context")
            gl = True
        elif kind == "APPLY":
            t, local, hp, other, count, *_ = map(int, row[1:])
            require(len(row) == 10 and local == seat and t in readings and
                    (not current or current.camera and current.tick <= t), "Unpaired guest APPLY")
            health = list(map(int, frames[t]["WORLD"][:3]))
            require([hp, other, count] == [health[seat-1], health[2-seat], health[2]],
                    f"P{seat} wrong native world at {t}")
            previous, current = current, Draw(t, readings[t])
            draws.append(current)
        elif kind == "VIEW":
            require(current and not current.view and len(row) == 12 and
                    row[1:3] == [str(len(draws)), str(seat)] and row[4:6] == ["1", "1"],
                    "Unpaired or missing local/remote placement")
            state = frames[current.tick]["STATE"]
            require(math.dist(tuple(map(float, row[6:])), tuple(map(float, state[:3]+state[4:]))) < .01,
                    "Guest STATE differs from applied WORLD")
            current.view = True
        elif kind == "CAMERA":
            visit, t, local, mask, dead, placed, mode, target = map(int, row[1:])
            require(current and current.view and not current.camera and visit > 0 and epoch in (None, visit)
                    and (t, local, mask, dead, placed, mode, target) == (current.tick, seat, 3, 0, 3, 1, seat),
                    f"P{seat} wrong camera or stale pair at {t}")
            epoch, current.camera = visit, True
        elif kind == "VIEWPORT":
            require(viewport is None and row[1] == "1", "Changed HUD viewport")
            viewport = tuple(map(int, row[2:]))
            require(len(viewport) == 2 and min(viewport) >= 240, "Bad viewport")
        elif kind == "HUD":
            frame, slot, hp, maximum, x, y, w, h = map(int, row[1:9])
            require(len(row) >= 10 and viewport, "Bad HUD record")
            if not any("AIR" in word.upper() for word in row[9:]):
                continue
            require(current and current.camera and current.points is not None and not current.box
                    and frame > ordinal and (slot, hp, maximum) == (0, -1, 0)
                    and row[9:] == label(current.points).split(), f"P{seat} leaked, stale or wrong air HUD")
            width, height = viewport
            require(0 <= x < x+w <= width and height//5+2 <= y < y+h <= height and
                    abs(x+w//2-.18*width) <= 1 and abs(y+h//2-.25*height) <= 1,
                    "Clipped or misplaced air HUD")
            require(not previous or previous.points is None or frame == previous.frame+1,
                    "Discontinuous air HUD passes")
            ordinal = current.frame = frame
            current.box = (x, y, w, h)
        elif kind == "Frame":
            flip = int(row[1])
            require(gl and len(row) == 4 and flip not in shots and
                    re.fullmatch(r"context=[0-9a-fA-F]+", row[2]) and int(row[2][8:], 16)
                    and re.fullmatch(r"dimensions=\d+x\d+", row[3]), "Invalid WGL flip")
            dims = tuple(map(int, row[3][11:].split("x")))
            # Only a flip between two real native passes can witness a draw.
            eligible = (current and current.camera and not current.box and previous and viewport
                        and len(draws) != captured)
            captured = len(draws)
            if current and current.tick < max(readings) and len(draws) > 1:
                require(eligible, "WGL capture outside native flip boundary")
            shots[flip] = (previous if eligible else None, dims)
    require(current and current.camera and viewport, "No complete guest frames")
    for draw in draws:
        require(bool(draw.box) == (draw.points is not None), f"P{seat} absent or stale air at {draw.tick}")
    return draws, shots, viewport


def graphics(guest, seat, replay, shots, viewport):
    require(list(shots) == replay.captures() and
            {p.name for p in guest.glob("shot-*.bmp")} == {f"shot-{f:04d}.bmp" for f in shots},
            "Missing or unexpected GL captures")
    gameplay = set()
    for n, row in enumerate(rows(guest/"frames")):
        require(int(row[0]) == n, "Broken guest frame clock")
        if row[2:4] == ["mode=9", f"lvl={MAP}"] and any(
                k.startswith("actor.matrix=") and k != "actor.matrix=-" for k in row):
            gameplay.add(n)
    evidence, bodies = [], set()
    for flip, (draw, dims) in shots.items():
        if not draw or flip not in gameplay:
            continue
        data = (guest/f"shot-{flip:04d}.bmp").read_bytes()
        body = air_pixels.bitmap(data, *dims)
        if draw.box:
            size = min(52, max(18, int(.035*viewport[1]*.8)))
            air_pixels.check_text(data, dims, viewport, draw.box, label(draw.points), size)
        else:
            air_pixels.check_clear(data, dims)
        phase = replay.phase(draw.tick)
        if phase == "dive" and seat == 2:
            bodies.add(body)
        evidence.append(dict(phase=phase, tick=draw.tick, flip=flip, hud=draw.frame, points=draw.points))
    for phase in ("dive", "clear", "again", "low"):
        samples = [e for e in evidence if e["phase"] == phase]
        key = "tick" if seat == 1 or phase == "clear" else "points"
        require(len({e[key] for e in samples}) >= (1 if phase == "again" else 2),
                f"P{seat} missing distinct {phase} backbuffers")
    require(seat == 1 or len(bodies) >= 2, "Static dive scene")
    return evidence


def verify(folder, replay):
    run = json.loads((folder/"run.json").read_bytes())
    require(run["source"] == replay.meta and CODE.fullmatch(run["build"])
            and 0 < run["port"] < 65536, "Wrong recording or source")
    seats, shared = {}, set(replay.packets)
    for i in SEATS:
        guest = folder/str(i)
        check_join((guest/"menu").read_text(), run["port"])
        commits = list(rows(guest/"commit.log"))
        seat = int(commits[0][2])
        require(seat in SEATS and seat not in seats and commits == [
            ["COMMIT", str(t), str(seat), MAP, "0"] for t in replay.packets if t == 1 or t % 15 == 0],
            "Missing native commit, repeated seat or reconnect")
        readings, refs = wire(folder/f"p{seat}.wire", seat, replay)
        draws, shots, viewport = passes(rows(guest/"render.log"), seat, replay.frames, readings)
        shared.intersection_update(d.tick for d in draws)
        seats[seat] = dict(window=i, wref=refs, pairs=len(readings),
                           air_ticks=len({d.tick for d in draws if d.box}),
                           frames=graphics(guest, seat, replay, shots, viewport))
    for phase in ("dive", "clear", "again", "low"):
        ticks = [t for t in replay.packets if replay.phase(t) == phase]
        seen = sorted(shared.intersection(ticks))
        require(len(seen) >= len(ticks)//5 and
                max(b-a for a, b in zip([ticks[0]-1]+seen, seen+[ticks[-1]+1])) <= 20,
                f"Insufficient shared guest pairs during {phase}")
    return dict(**run, shared_ticks=len(shared), seats=seats)


def launch(guest, work, port, replay):
    guest.mkdir()
    (guest/"keys").write_text(join_keys(port))
    env = dict(os.environ, R2_REGRESS_ADVSET="1", OSO_DEMO_WINDOW="1", OSO_PACE="1",
               OSO_STOP=str(work/"stop"),
               OSO_AIR_HUD="1", OSO_PROFILE=str(work/(guest.name+".profile")),
               OSO_MENU_TRACE=str(guest/"menu"), OSO_COMMIT_LOG=str(guest/"commit.log"),
               OSO_FRAME_BMP=str(guest/"shot"), OSO_CAPTURE_AT=",".join(map(str, replay.captures())))
    for channel in ("GL", "APPLY", "VIEW", "CAMERA", "HUD"):
        env[f"OSO_{channel}_LOG"] = str(guest/"render.log")
    return subprocess.Popen([sys.executable, "-B", "runtime.py", "client",
        "client/build/Release/Rayman2.exe", str(guest/"frames"), "--gl3",
        "--level", "-", "--input", str(guest/"keys"), "--frames", str(replay.meta["last"]+1650),
        "--timeout", "170", "--present", "1", "--ini", "LanguageChosen=0"],
        cwd=ROOT, env=env, creationflags=subprocess.CREATE_NO_WINDOW)


class Visit:
    first, level, record = 1, MAP, LEVEL

    def observe(self, kind, tick, line):
        pass  # single already-audited direct-map visit


async def session(folder, work, replay):
    loop = asyncio.get_running_loop()
    ready, jobs = loop.create_future(), []
    relay = asyncio.create_task(server.serve(work, 0, ready=ready.set_result, route=Visit()))

    def running():
        if relay.done():
            relay.result()
            raise RuntimeError("Relay stopped early")
        require(all(j.poll() is None for j in jobs), "Window exited early")

    try:
        await asyncio.wait((relay, ready), return_when=asyncio.FIRST_COMPLETED)
        running()
        port = ready.result()
        for i in SEATS:
            jobs.append(launch(folder/str(i), work, port, replay))
        while (work/"drivers.txt").read_bytes().split() != b"3 1 2 0 0 1 2 0 0".split():
            running()
            await asyncio.sleep(.04)
        with (work/"world.txt").open("xb", buffering=0) as out:
            start = loop.time()
            for t, packet in replay.packets.items():
                await asyncio.sleep(max(0, start+(t-1)/60-loop.time()))
                running()
                require(out.write(packet) == len(packet), "Short host replay write")
        require(await server.drain_world(work, relay) == len(replay.packets), "Short relay replay")
        await asyncio.sleep(.2)
        running()
        relay.cancel()
        await asyncio.gather(relay, return_exceptions=True)
        while any(j.poll() is None for j in jobs):
            await asyncio.sleep(.1)
        require(all(j.returncode == 0 for j in jobs), "WGL client failed")
        return port
    finally:
        relay.cancel()
        await asyncio.gather(relay, return_exceptions=True)
        for job in jobs:
            if job.poll() is None:
                await host.stop_engine(job, work/"stop")


def record(replay):
    require(os.name == "nt", "Need Windows WGL")
    code = fingerprint("guest")
    require(code == fingerprint("host") and replay.meta["host"] == sha256(
            (ROOT/"patched/build/Release/Rayman2.exe").read_bytes()).hexdigest(), "Mismatched builds")
    parent = ROOT/"buildlogs/evidence"
    parent.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="whale-air-view-", dir=parent))
    print("Evidence", folder, flush=True)
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    outputs = {s: bytearray() for s in SEATS}
    with tempfile.TemporaryDirectory(prefix="oso-air-view-") as work, \
            patch.dict(os.environ, clean, clear=True), observe(outputs), \
            (folder/"relay.log").open("x") as log, redirect_stdout(log):
        port = asyncio.run(asyncio.wait_for(session(folder, Path(work), replay), 195))
    for seat, data in outputs.items():
        (folder/f"p{seat}.wire").write_bytes(data)
    (folder/"run.json").write_text(json.dumps(dict(source=replay.meta, build=code, port=port)))
    return folder


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("--source", required=True, type=Path)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check-source", action="store_true")
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--verify", type=Path)
    args = cli.parse_args()
    replay = source(args.source)
    if args.check_source:
        result = dict(source=replay.meta, windows_checked=0)
    else:
        folder = args.verify or record(replay)
        result = verify(folder, replay)
        if args.record:
            (folder/"result.json").write_text(json.dumps(result, indent=2))
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
