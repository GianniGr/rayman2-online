"""Live Morb_00 two-seat regression. Requires the patched Windows null-renderer build.

python -B qa/live.py                      # idle, P1 only, P2 only, both
python -B qa/live.py --level Boat01 --frames 600 --pair 33 0 --pulse
python -B qa/live.py --level Water_10 --frames 600 --pair 1 1

Single-pair runs check delivery and report observations, not input isolation.
No synthetic snapshots are used. Preserve qa/run-*/summary.json for comparison.
"""
import argparse
import asyncio
import collections
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from net.protocol import frame_key


def require(value, message):
    if not value:
        raise ValueError(message)


def xyz(fields):
    point = tuple(map(float, fields))
    require(len(point) == 3 and all(map(math.isfinite, point)), "Invalid position")
    return point


def diagnostic_records(data):
    """Probe clients subscribe to CREDITS and HEALTH. ROSTER and LIFE remain disabled."""
    return [line for line in data.splitlines() if not line.startswith((b"LIFE ", b"SCENE ", b"EGATE ", b"FLAGS ", b"CELLS ", b"PLATFORM "))]


def parse(data, life_events=None):
    """Keep ordered states and per-tick world summaries. Reject gaps and invalid entities."""
    require(data.endswith(b"\n"), "Engine output incomplete")
    states, worlds = {}, {}
    lifecycle = data.startswith(b"LIFE ")
    pending = False
    last_life = None
    last_credit = last_hp = 0
    optional = {}
    for raw in data.splitlines():
        require(0 < len(raw) <= 8192, "Bad line length")
        kind, seq, *fields = raw.decode("ascii").split()
        tick = int(seq)
        if kind == "LIFE":
            require(lifecycle and not pending and tick == len(states) + 1 == len(worlds) + 1
                    and re.fullmatch(rb"LIFE [1-9][0-9]* [0-3] (?:[0-9]|10)", raw),
                    f"Malformed or out-of-order LIFE record at {tick}")
            life = tuple(map(int, fields))
            if life_events is not None and life != last_life:
                life_events.append([tick, *life])
            last_life = life
            pending = True
            continue
        if kind == "PLATFORM":
            require(tick == len(states) == len(worlds)+1 and optional.get(kind, 0) < tick
                    and frame_key(raw+b"\n") == (b"PLATFORM",tick), f"Invalid {kind} at {tick}")
            optional[kind] = tick
            continue
        if kind in ("EGATE", "SCENE", "FLAGS", "CELLS"):
            require(pending and tick == len(states)+1 and optional.get(kind, 0) < tick
                    and frame_key(raw+b"\n") == (kind.encode("ascii"), tick), f"Invalid {kind} at {tick}")
            optional[kind] = tick
            continue
        if kind == "MAXHP":
            require(pending and tick == len(states)+1 and last_hp < tick and len(fields)==2
                    and all(0<=int(v)<=255 for v in fields), "Invalid MAXHP at tick %d" % tick)
            last_hp = tick
            continue
        if kind == "CREDIT":
            require(pending and tick == len(states)+1 and last_credit < tick and len(fields)==3,
                    f"Credit without its snapshot at {tick}")
            lums, cages, yellow = map(int, fields)
            require(0<=lums<=1000000 and 0<=cages<=1000000 and -1<=yellow<=1000, "Invalid credit")
            last_credit = tick
            continue
        if kind == "STATE":
            require(pending == lifecycle and len(states) == len(worlds), f"Missing packet before STATE {tick}")
            pending = False
            require(tick == len(states) + 1 and len(fields) == 7, f"Bad state at {tick}")
            require(fields[3] in ("0", "1"), "Bad presence token")
            p1, p2 = xyz(fields[:3]), xyz(fields[4:])
            states[tick] = p1, (p2 if fields[3] == "1" else None)
            continue
        require(kind == "WORLD" and tick == len(worlds) + 1 == len(states), f"Unexpected {kind} {tick}")
        hp1, hp2, count, truncated = map(int, fields[:4])
        require(count == len(fields) - 4 and truncated in (0, 1)
                and frame_key(raw+b"\n") == (b"WORLD", tick), f"Invalid WORLD {tick}")
        entities = {}
        for token in fields[4:]:
            ident, family, model, flags, hp, maximum, x, y, z, *detail = token.split(",")
            ident = int(ident)
            require(ident > 0 and ident not in entities, f"Invalid ID {ident} at {tick}")
            require(all(re.fullmatch(r"[a-zA-Z0-9_-]{1,15}", s) for s in (family, model)),
                    f"Malformed model or family at {tick}")
            entities[ident] = (family, model, int(flags), int(hp), int(maximum), xyz((x, y, z)))
        worlds[tick] = (hp1, hp2, truncated, entities)
    require(states and not pending and states.keys() == worlds.keys(), "Missing matching STATE/WORLD records")
    return states, worlds


def analyze(data, log, level, frames):
    life_events = []
    states, worlds = parse(data, life_events)
    rows = [r.split() for r in log.splitlines() if r.strip() and not r.startswith(b"#")]
    require(len(rows) == len(states) >= frames, "Engine log and state count differ")
    for index, row in enumerate(rows[-frames:], len(rows) - frames):
        require(int(row[0]) == index and re.fullmatch(rb"[0-9a-fA-F]{16}", row[1])
                and b"mode=9" in row and ("lvl=" + level).lower().encode() in row_lower(row)
                and any(re.fullmatch(rb"actor.matrix=[0-9a-fA-F]{8}", f) for f in row),
                f"Expected active {level} gameplay at frame {index}")
    ticks = range(len(states) - frames + 1, len(states) + 1)
    track = [states[i] for i in ticks]
    samples = [worlds[i] for i in ticks]
    families = collections.Counter()
    changes = collections.Counter()
    previous = {}
    events = []
    last_hp = None
    for tick, (hp1, hp2, _, entities) in zip(ticks, samples):
        if last_hp != (hp1, hp2):
            events.append([tick, "hero_hp", hp1, hp2])
            last_hp = hp1, hp2
        for ident, (family, model, flags, hp, _, pos) in entities.items():
            families[family] += 1
            # Always pool IDs can be recycled. Do not compare them across ticks.
            old = previous.get(ident)
            if ident >= 65537 or not old or old[:2] != (family, model):
                continue
            if hp >= 0 and old[3] >= 0 and hp != old[3]:
                changes[f"{family} HP change"] += 1
                events.append([tick, family, ident, "hp", old[3], hp])
            if (flags & 1) and not (old[2] & 1):
                changes[f"{family} deactivation"] += 1
                events.append([tick, family, ident, "deactivated"])
            if old[5] != pos:
                changes[f"{family} movement"] += 1
        previous = entities
    require(families, "No live world entities reported")
    return track, {
        "ticks": len(states), "gameplay": frames, "life_events": life_events,
        "p2_present_frames": sum(b is not None for a, b in track),
        "p2_distinct_frames": sum(b is not None and math.dist(a, b) > .001 for a, b in track),
        "hp_values": [sorted({sample[slot] for sample in samples}) for slot in (0, 1)],
        "truncated_frames": sum(s[2] for s in samples),
        "families": sorted(families), "observations": dict(changes), "events": events,
    }


def row_lower(row):
    return (field.lower() for field in row)


def compare(tracks):
    """Compare trajectories against the scripted intro and passive motion present at idle."""
    idle, one, two, both = tracks
    require(len(idle) >= 60 and all(len(t) == len(idle) for t in tracks), "Incomparable runs")
    require(all(all(p2 is not None for _, p2 in t[-60:]) for t in tracks),
            "P2 not continuously present during the final 60 gameplay frames")

    def peak(active, slot):
        return max(math.dist(a[slot], b[slot]) for a, b in zip(active[-60:], idle[-60:]))

    peaks = [[peak(t, i) for i in (0, 1)] for t in (one, two, both)]
    ok = (peaks[0][0] > .1 and peaks[0][1] <= .02 and peaks[1][1] > .1
          and peaks[1][0] <= .02 and min(peaks[2]) > .1)
    return {"peak_delta_vs_idle_final_60": dict(zip(("p1_only", "p2_only", "both"), peaks)),
            "movement_isolated": ok}


def read_script(path):
    if path is None:
        return []
    mapping = {"UP": 1, "DOWN": 2, "LEFT": 4, "RIGHT": 8, "A": 16, "SPACE": 32}
    commands = []
    for line in path.read_text().splitlines():
        content = line.partition("#")[0].strip()
        if not content:
            continue
        first, last, keys = content.split()
        bits = 0
        for key in keys.split(","):
            bits |= mapping[key]
        commands.append((int(first), int(last), bits))
    return commands


def pad_trace(raw):
    records = []
    for line in raw.splitlines():
        kind, *items = line.split()
        require(kind == b"PAD" and len(items) == 6, "Invalid pad trace")
        records.append(tuple(map(int, items)))
    require(records, "Empty actor trace")
    mismatch = sum(before != after or requested != effective
                   for _, before, requested, effective, after, generated in records)
    require(not mismatch, f"Input ownership failed on {mismatch} actor steps")
    return {"trace_records": len(records), "trace_mismatched_masks": mismatch,
            "p2_generated_count_max": max(row[-1] for row in records)}


async def send(writer, mask, pulse, status, script):
    seq = 0
    while True:
        seq += 1
        keys = mask & ~32 if pulse and status[0] % 60 >= 10 else mask
        # Approximate level frame at 20 Hz. First 60 engine ticks are the menu.
        for first, last, bits in script:
            if first <= status[0] - 60 <= last:
                keys |= bits
        writer.write(f"INPUT {seq} {keys}\n".encode())
        await writer.drain()
        await asyncio.sleep(.05)


async def receive(reader, status, records):
    while True:
        line = await reader.readline()
        require(line.endswith(b"\n"), "Client disconnected or partial line")
        if line.startswith(b"STATE "):
            status[0] = int(line.split()[1])
        records.append(line.rstrip(b"\r\n"))


async def wait_until(check, server, tasks):
    async def poll():
        while True:
            require(server.returncode is None, "Network server exited")
            for task in tasks:
                if task.done():
                    task.result()
                    raise ValueError("Client stopped early")
            try:
                if check():
                    return
            except (FileNotFoundError, PermissionError):
                pass
            await asyncio.sleep(.01)
    await asyncio.wait_for(poll(), 8)


async def run(folder, args, pair):
    data = folder / "oso"
    data.mkdir(parents=True)
    empty = folder / "empty.txt"
    empty.touch()
    game = folder / "game.log"
    launch = [sys.executable, "-B"]
    server = await asyncio.create_subprocess_exec(
        *launch, str(ROOT / "net/server.py"), str(data), "0", "--bind", "127.0.0.1",
        stdout=asyncio.subprocess.PIPE)
    tasks, writers, clients = [], [], []
    try:
        intro = await asyncio.wait_for(server.stdout.readline(), 8)
        require(re.fullmatch(rb"READY [0-9]+\r?\n", intro), f"Bad server greeting {intro!r}")
        port = int(intro.split()[1])
        for slot, mask in enumerate(pair, 1):
            reader, writer = await asyncio.wait_for(asyncio.open_connection("127.0.0.1", port), 5)
            writers.append(writer)
            identity = await asyncio.wait_for(reader.readline(), 5)
            require(identity.rstrip() == f"ID {slot}".encode(), f"Wrong ID {identity!r}")
            writer.write(b"CREDITS\nHEALTH\nDETAILS\n")
            status, records = [0], []
            clients.append(records)
            tasks.extend([asyncio.create_task(send(writer, mask, args.pulse, status, args.scripts[slot - 1])),
                          asyncio.create_task(receive(reader, status, records))])
            path = data / f"input{slot}.txt"
            def accepted():
                seq, value = map(int, path.read_bytes().split())
                return seq > 0 and value == mask
            await wait_until(accepted, server, tasks)

        timeout = max(30, args.frames // 30 + 15)
        env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        env.update(OSO_DIR=str(data), OSO_PACE="0" if args.fast else "1", OSO_TRACE_ACTORS="1", OSO_PICKUP_LOG=str(folder / "pickups.log"),
                   OSO_CREDIT_LOG=str(folder / "credit.log"))
        with (folder / "host.log").open("wb") as output:
            host = await asyncio.create_subprocess_exec(
                *launch, str(ROOT / "runtime.py"), str(args.checkout), str(args.exe), str(game),
                "--dx6", "--level", args.level, "--frames", str(args.frames), "--input",
                str(empty), "--timeout", str(timeout),
                env=env,
                stdout=output, stderr=asyncio.subprocess.STDOUT)
            require(await host.wait() == 0, f"Engine failed. See {folder / 'host.log'}")
        raw = (data / "world.txt").read_bytes()
        expected = diagnostic_records(raw)
        await wait_until(lambda: all(len(records) >= len(expected) for records in clients),
                         server, tasks)
        for slot, records in enumerate(clients, 1):
            require(records == expected, f"Client {slot} differs from engine")
        track, stats = analyze(raw, game.read_bytes(), args.level, args.frames)
        stats.update(pad_trace((data / "actors.txt").read_bytes()))
        stats.update(pair=pair, clients_matched=2, world_sha256=hashlib.sha256(raw).hexdigest())
        return track, stats
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for writer in writers:
            writer.close()
            await writer.wait_closed()
        if server.returncode is None:
            server.kill()
        await server.wait()


async def main(args):
    args.checkout = args.checkout.resolve(strict=True)
    args.exe = (args.checkout / "build/Release/Rayman2.exe").resolve(strict=True)
    scratch = Path(tempfile.mkdtemp(prefix="run-", dir=str(HERE)))
    print(scratch, flush=True)
    # This null-renderer build is self-contained. Freeze it while other builds continue.
    with tempfile.TemporaryDirectory(dir=str(scratch)) as temp:
        args.exe = Path(shutil.copyfile(args.exe, Path(temp) / "Rayman2.exe"))
        await matrix(args, scratch)


async def matrix(args, scratch):
    summary = {"level": args.level, "scripts": args.scripts, "paced": not args.fast, "pulse_shoot": args.pulse,
               "exe_sha256": hashlib.sha256(args.exe.read_bytes()).hexdigest(), "runs": []}
    tracks = []
    try:
        for pair in ([args.pair] if args.pair else [(0, 0), (4, 0), (0, 8), (4, 8)]):
            require(hashlib.sha256(args.exe.read_bytes()).hexdigest() == summary["exe_sha256"],
                    "Executable changed during test matrix. Re-run with a consistent build.")
            track, stats = await run(scratch / ("%d-%d" % tuple(pair)), args, pair)
            require(hashlib.sha256(args.exe.read_bytes()).hexdigest() == summary["exe_sha256"],
                    "Executable changed during live run. Re-run with a consistent build.")
            tracks.append(track)
            summary["runs"].append(stats)
            print(json.dumps({k: v for k, v in stats.items() if k != "families"}), flush=True)
        if not args.pair:
            summary.update(compare(tracks))
            print(summary["peak_delta_vs_idle_final_60"])
            require(summary["movement_isolated"], "Independent movement did not pass")
            print("PASS isolated movement and matching engine snapshots")
        else:
            print("PASS delivery of engine snapshots only. No movement or interaction claim.")
    except Exception as exc:
        summary["failure"] = repr(exc)
        raise
    finally:
        (scratch / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--checkout", type=Path, default=ROOT / "patched")
    parser.add_argument("--level", default="Morb_00")
    parser.add_argument("--frames", type=int, default=320)
    parser.add_argument("--pair", nargs=2, type=int, metavar=("MASK1", "MASK2"))
    parser.add_argument("--pulse", action="store_true", help="Hold shoot 10 of every 60 ticks")
    parser.add_argument("--fast", action="store_true", help="Unpaced, diagnostic runs only")
    parser.add_argument("--script1", type=Path, help="Send additional P1 keys from an upstream play.txt script")
    parser.add_argument("--script2", type=Path, help="Send additional P2 keys from an upstream play.txt script")
    options = parser.parse_args()
    options.scripts = [read_script(path) for path in (options.script1, options.script2)]
    if any(options.scripts) and not options.pair:
        parser.error("Use --pair with custom scripts")
    if (options.frames <= 0 or not re.fullmatch(r"[a-zA-Z0-9_]{1,32}", options.level)
            or any(not 0 <= n <= 63 for n in options.pair or [])):
        parser.error("Expected positive frames, simple level name and masks in 0..63")
    asyncio.run(main(options))
