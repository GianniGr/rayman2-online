"""Direct Astro_10 Join Game diagnostic with two to four hidden WGL clients.

python -B -m qa.shell_view --record [--players 4] [--ticks 330] [--require-remount]
python -B -m qa.shell_view --verify DIRECTORY

The host waits for all clients. Check the moving shell matrix and borrowed
camera subject on the same snapshots. This does not measure steering or prove
pixel visibility of a particular model. Only --record starts any processes.
"""
import argparse
import asyncio
from contextlib import redirect_stdout
import json
import math
import os
from pathlib import Path
import shutil
import struct
import tempfile
from typing import NamedTuple
from unittest.mock import patch

from net import host
from net.protocol import frame_key
from qa import wgl_checkpoint as wgl
from qa.private_live import check_join
from qa.shell_flight import MAP, ROOT, require, rows


class Ride(NamedTuple):
    uid: int
    phase: int
    pilot: int
    members: int
    owner: int
    xyz: tuple


async def session(folder, work, players, ticks):
    args = host.parse_args(["--bind", "127.0.0.1", "--port", "0", "--persistent",
                            "--level", MAP, "--players", str(players), "--capacity", str(players),
                            "--frames", str(ticks), "--pause-budget", "0",
                            "--record-world", "--trace-dir", str(folder/"logs")])
    clean = {k: v for k, v in os.environ.items()
             if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    closed = asyncio.Event()
    jobs = []
    with patch.dict(os.environ, dict(clean, OSO_PROFILE=str(work/"host.profile")), clear=True), \
            (folder/"host.txt").open("x") as log, redirect_stdout(log):
        task = asyncio.create_task(host.session(work, args, closed))
        try:
            while not args.port:
                if task.done():
                    await task
                    raise RuntimeError("Host stopped before listen")
                await asyncio.sleep(.05)
            for i in range(1, players+1):
                # The WGL launcher writes a private profile under its own
                # directory. Keep that directory and the host IPC disposable.
                guest = work/str(i)
                env = dict(clean, OSO_CAMERA_LOG=str(guest/"camera.log"),
                           OSO_MENU_TRACE=str(guest/"menu"), OSO_STOP=str(work/"stop"))
                jobs.append(wgl.launch(guest, args.port, env, False, MAP, players))
            while not task.done():
                require(all(job.poll() in (None, 0) for job in jobs), "WGL client failed")
                await asyncio.sleep(.1)
            await task
            while any(job.poll() is None for job in jobs):
                await asyncio.sleep(.1)
            require(all(job.returncode == 0 for job in jobs), "Unclean WGL client exit")
        finally:
            closed.set()
            task.cancel()
            await asyncio.gather(task, return_exceptions=True)
            for job in jobs:
                if job.poll() is None:
                    await host.stop_engine(job, work/"stop")
            for i in range(1, len(jobs)+1):
                guest, out = work/str(i), folder/str(i)
                out.mkdir()
                for name in ("menu", "frames", "commit.log", "view.log", "camera.log",
                             "gl.log", "shot-*.bmp"):
                    for path in guest.glob(name):
                        shutil.move(str(path), str(out/path.name))
    (folder/"run.json").write_text(json.dumps(dict(level=MAP, players=players,
                                                   ticks=ticks, port=args.port)))


def record(players, ticks):
    require(os.name == "nt", "Recording requires Windows WGL builds")
    require(players in (2, 3, 4) and 120 <= ticks <= 720, "Use 2..4 players and 120..720 ticks")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="shell-view-", dir=base))
    print("Evidence", folder, flush=True)
    with tempfile.TemporaryDirectory(prefix="oso-shell-view-") as work:
        asyncio.run(asyncio.wait_for(session(folder, Path(work), players, ticks), 140))
    return folder


def host_ride(path, players, ticks):
    """Only WORLD closes a pair. The two-seat host omits EXTRA."""
    ride, parts = {}, {}
    owners = None
    expected = 1
    mask = (1 << players)-1
    start, previous, wiped = 1, None, False
    with path.open("rb") as stream:
        for raw in stream:
            key = frame_key(raw)
            require(key, f"Malformed host row at {expected}")
            kind, tick = key[0].decode(), key[1]
            require(tick == expected and kind not in parts, f"Unexpected {kind} at {tick}")
            if kind == "STATE":
                require("VEHICLE" in parts, f"Missing VEHICLE before STATE at {tick}")
            parts[kind] = raw.decode("ascii").split()[2:]
            if kind != "WORLD":
                continue
            f, parts = parts, {}
            expected += 1
            require({"OWNERS", "STATE", "MAXHP", "LIFE", "SCENE", "EGATE"} <= f.keys()
                    and f["WORLD"][3] == "0", f"Incomplete host pair at {tick}")
            v = f["VEHICLE"]
            uid, family, model, phase, pilot, owner, passengers = map(int, v[:7])
            require(not phase or (uid, family, model) == (14, 11, 13),
                    f"Wrong Astro shell at {tick}")
            ids = tuple(map(int, f["OWNERS"]))
            require(owners in (None, ids) and len(set(ids[:players])) == players
                    and all(ids[:players]) and not any(ids[players:]), f"Wrong owner at {tick}")
            owners = ids
            dead = int(f["LIFE"][0])
            if wiped and not dead:
                # The host clock is continuous, but the next native process
                # must start from a new pair of unoccupied mount frames.
                start, previous, wiped = tick, None, False
            if tick < start+2:
                require(phase == 1 and not dead, f"Missing pre-mount at {tick}")
            elif previous in (1, 2):
                require(phase == 2 or (previous == 2 and phase == 3),
                        f"Interrupted mount at {tick}")
            else:
                require(phase == 0, f"Unconfirmed remount at {tick}")
            previous = phase
            if phase != 2:
                require(not any((pilot, owner, passengers)) and
                        (not dead or (phase == 0 and dead == mask)), f"Invalid release at {tick}")
                wiped = dead == mask
                continue
            require((pilot, owner, passengers) == (1, ids[0], mask-1),
                    f"Wrong owner, pilot or passengers at {tick}")
            extra = f.get("EXTRA", ["0"])
            require(f["STATE"][3] == "1" and int(f["WORLD"][1]) > 0
                    and int(extra[0]) == (mask & 12)
                    and all(int(extra[4+5*i]) > 0 for i in range(players-2))
                    and f["LIFE"][0] == "0" and f["SCENE"] == f["EGATE"] == ["0"],
                    f"Missing or disabled rider at {tick}")
            xyz = tuple(map(float, v[7:10]))
            require(xyz == tuple(map(float, f["STATE"][:3])) and int(v[17]) > 0
                    and v[17:] == [f["WORLD"][0], f["MAXHP"][0]]
                    and not any(e.startswith(("1,", "14,")) for e in f["WORLD"][4:]),
                    f"VEHICLE disagrees with STATE/WORLD at {tick}")
            ride[tick] = Ride(uid, phase, pilot, passengers | (1 << (pilot-1)), owner, xyz)
    require(ride and not parts and expected == ticks+1, "Short or incomplete host flight")
    return ride


def client_view(folder, seat, ride):
    # VIEW's ordinal is a render counter, not a host clock. Only SHELL_VIEW
    # carries the paired snapshot tick and the actual shell matrix readback.
    seen = set()
    last = 0
    peak = 0.
    for kind, *fields in rows(folder/"view.log"):
        if kind in ("VIEW", "VIEW_EXTRA"):
            continue
        if kind == "DRAW":
            # Ordinary heroes reappear after the shell releases them. DRAW
            # uses the local render ordinal, never a paired shell tick.
            require(len(fields) == 2 and int(fields[0]) > 0 and 1 <= int(fields[1]) <= 4,
                    "Malformed hero draw")
            continue
        require(kind == "SHELL_VIEW" and len(fields) == 9, "Malformed shell view")
        tick, local, phase, pilot, members, owner = map(int, fields[:6])
        frame = ride.get(tick)
        require(tick >= last and frame and local == seat and phase == frame.phase
                and pilot == frame.pilot and members == frame.members and owner == frame.owner,
                f"Wrong P{seat} shell snapshot at {tick}")
        error = math.dist(tuple(map(float, fields[6:])), frame.xyz)
        require(error < .01, f"P{seat} shell position differs at {tick}")
        seen.add(tick)
        last, peak = tick, max(peak, error)

    cameras = set()
    pending = None
    last = 0
    for kind, *fields in rows(folder/"camera.log"):
        if kind == "CAMERA":
            require(pending is None, f"P{seat} missed shell camera at {pending}")
            epoch, tick, local, roster, dead, placed, mode, target = map(int, fields)
            require(local == seat and tick >= last, f"P{seat} camera changed seat or rewound")
            last = tick
            if tick in ride and mode == 1:
                require(epoch and roster == ride[tick].members and not dead and target == seat
                        and placed & (1 << (seat-1)), f"Invalid P{seat} local camera at {tick}")
                pending = tick
            continue
        require(kind == "SHELL_CAMERA" and len(fields) == 4, "Malformed shell camera")
        tick, local, target, uid = map(int, fields)
        require(tick == pending and tick in seen and local == target == seat
                and uid == ride[tick].uid, f"Unpaired P{seat} shell camera at {tick}")
        cameras.add(tick)
        pending = None
    require(pending is None and len(cameras) >= 30, f"Insufficient P{seat} shell cameras")
    return cameras, dict(views=len(seen), cameras=len(cameras), peak_error=peak,
                         first=min(cameras), last=max(cameras))


def graphical_join(folder, port, ticks):
    check_join((folder/"menu").read_text(), port)
    seat, last = None, 0
    for kind, stamp, local, level, retry in rows(folder/"commit.log"):
        tick, local = int(stamp), int(local)
        require(kind == "COMMIT" and last < tick <= ticks and seat in (None, local)
                and level == MAP and retry == "0", "Wrong native seat, map or reconnect")
        seat, last = local, tick
    require(seat, "Missing native commit")
    with (folder/"frames").open() as stream:
        require(sum(f" mode=9 lvl={MAP} " in line for line in stream) >= 30,
                f"P{seat} missing native gameplay")
    image, = folder.glob("shot-*.bmp")
    data = image.read_bytes()
    require(len(data) > 54 and data[:2] == b"BM", "Missing WGL framebuffer")
    width, height = struct.unpack_from("<ii", data, 18)
    flip = int(image.stem.split("-")[-1])
    require(width > 0 and height > 0 and len(data) == 54+4*width*height
            and len(set(data[54::97])) >= 16 and any(
                line.startswith(f"Frame {flip} context=") and line.endswith(f" dimensions={width}x{height}")
                for line in (folder/"gl.log").read_text().splitlines()),
            f"P{seat} missing or blank WGL capture")
    return seat


def verify(folder, *, require_remount=False):
    folder = Path(folder)
    plan = json.loads((folder/"run.json").read_text())
    players, ticks, port = plan["players"], plan["ticks"], plan["port"]
    require(plan["level"] == MAP and players in (2, 3, 4) and 120 <= ticks <= 720
            and 1 <= port <= 65535, "Invalid shell view run")
    world, = (folder/"logs").glob("*.world.log")
    ride = host_ride(world, players, ticks)
    shared, seats = set(ride), {}
    for index in range(1, players+1):
        guest = folder/str(index)
        seat = graphical_join(guest, port, ticks)
        require(1 <= seat <= players and seat not in seats, "Missing or duplicate native seat")
        observed, seats[seat] = client_view(guest, seat, ride)
        shared.intersection_update(observed)
    # Never count the jump back to spawn as travel or reuse observations
    # from before a wipe to satisfy the camera requirement after it.
    starts = [t for t in ride if t-1 not in ride]
    require(not require_remount or len(starts) >= 2, "No confirmed remount")
    flights = []
    for first, stop in zip(starts, starts[1:]+[ticks+1]):
        common = [t for t in shared if first <= t < stop]
        require(len(common) >= 20, f"Only {len(common)} shared shell camera ticks from {first}")
        origin = ride[min(common)].xyz
        distance = max(math.dist(origin, ride[t].xyz) for t in common)
        require(distance > 3, f"No shared shell travel from {first}")
        flights.append(dict(mount=first, shared_ticks=len(common), travel=distance))
    return dict(level=MAP, pilot=1, mounted_ticks=len(ride), seats=seats,
                shared_ticks=len(shared), travel=sum(f["travel"] for f in flights), flights=flights)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--verify", "--capture", type=Path)
    cli.add_argument("--players", type=int, choices=(2, 3, 4))
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--require-remount", action="store_true")
    args = cli.parse_args()
    if args.verify and (args.players is not None or args.ticks is not None):
        cli.error("--players and --ticks apply only to --record")
    folder = args.verify or record(args.players or 2, 330 if args.ticks is None else args.ticks)
    print(json.dumps(verify(folder, require_remount=args.require_remount), indent=2))
