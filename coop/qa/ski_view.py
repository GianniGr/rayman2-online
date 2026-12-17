"""Four hidden Join Game WGL clients on a direct ski visit.

python -B -m qa.ski_view --record [--ticks 240] [--level Ski_60]
python -B -m qa.ski_view --verify DIRECTORY

Only --record launches processes. The neutral recording uses Ski_60's native
auto-start by default. Ski_10 needs its collider gate; an unmounted visit
earns no credit. Check both corrected matrices and the borrowed subject,
not the camera's aim, model visibility or steering.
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
from qa import wgl_checkpoint as wgl
from qa.private_live import check_join
from qa.shell_flight import ROOT, SEATS, host_frames, hp, pose, require, rows
from qa.ski_ride import MAP, PROFILES, SERPENT, xyz


class Ride(NamedTuple):
    owner: int
    skier: int
    serpent: int
    vehicle: tuple
    tow: tuple
    targets: tuple


async def session(folder, work, ticks, level=MAP):
    args = host.parse_args(["--bind", "127.0.0.1", "--port", "0", "--persistent",
                            "--level", level, "--players", "4", "--capacity", "4",
                            "--frames", str(ticks), "--pause-budget", "0",
                            "--record-world", "--trace-dir", str(folder/"logs")])
    clean = {k: v for k, v in os.environ.items()
             if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    closed, jobs = asyncio.Event(), []
    with patch.dict(os.environ, dict(clean, OSO_PROFILE=str(work/"host.profile")), clear=True), \
            (folder/"host.txt").open("x") as log, redirect_stdout(log):
        task = asyncio.create_task(host.session(work, args, closed))
        try:
            while not args.port:
                if task.done():
                    await task
                    raise RuntimeError("Host stopped before listen")
                await asyncio.sleep(.05)
            for i in SEATS:
                guest = work/str(i)
                env = dict(clean, OSO_CAMERA_LOG=str(guest/"camera.log"),
                           OSO_MENU_TRACE=str(guest/"menu"), OSO_STOP=str(work/"stop"))
                jobs.append(wgl.launch(guest, args.port, env, False, level, 4))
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
    (folder/"run.json").write_text(json.dumps(dict(level=level, players=4, ticks=ticks, port=args.port)))


def record(ticks=240, level=MAP):
    require(os.name == "nt", "Recording requires Windows WGL builds")
    require(level in PROFILES and 90 <= ticks <= 720, "Use a ski map and 90..720 ticks")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="ski-view-", dir=base))
    print("Evidence", folder, flush=True)
    with tempfile.TemporaryDirectory(prefix="oso-ski-view-") as work:
        asyncio.run(asyncio.wait_for(session(folder, Path(work), ticks, level), 140))
    return folder


def host_ride(logs, ticks, profile):
    # host_frames checks every wire record (including basis and numeric
    # bounds), VEHICLE-before-STATE, unique IDs and WORLD closing each tick.
    frames = host_frames(logs)
    require(len(frames) == ticks, "Incomplete host timeline")
    owners = tuple(map(int, frames[1]["OWNERS"]))
    require(min(owners) > 0 and len(set(owners)) == 4, "Invalid owner identities")
    skier, serpent = profile.skier[1], profile.serpent[1]
    ride, released = {}, False
    for t, f in frames.items():
        require(tuple(map(int, f["OWNERS"])) == owners, f"Changed owner at {t}")
        health = hp(f)
        require(f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and
                f["LIFE"] == ["0"]*5 and f["SCENE"] == f["EGATE"] == ["0"] and
                all(0 < health[i] <= health[i+4] for i in range(4)),
                f"Missing or disabled adult at {t}")
        v = f.get("VEHICLE")
        if not v:
            # The launch may already be queued while the adult is still main.
            require(not ride, f"Missing VEHICLE after boarding at {t}")
            continue
        uid, family, model, phase, pilot, owner, passengers = map(int, v[:7])
        if not phase:
            released = bool(ride)
            continue
        require(not released and phase == 2 and (uid, family, model) == profile.skier[1:4],
                f"Wrong skier or interrupted ride at {t}")
        require((pilot, owner, passengers) == (1, owners[0], 14) and
                not any(map(int, f["KEYS"][1:4]+f["SAMPLES"][2:])),
                f"Wrong pilot, owner or passenger input at {t}")
        entities = {int(row[0]): row for row in (e.split(",") for e in f["WORLD"][4:])}
        snake = entities.get(serpent)
        require(snake and snake[1:3] == SERPENT and int(snake[3]) & (4 | 16 | 1) == 4,
                f"Missing or invalid active serpent at {t}")
        # STATE still observes the native main. Its HP is independent of
        # the four adult pools in WORLD, MAXHP and EXTRA, and may be zero.
        vehicle, targets = tuple(map(float, v[7:10])), pose(f)
        require(vehicle == targets[0] and skier not in entities and 1 not in entities,
                f"VEHICLE disagrees with STATE/WORLD at {t}")
        ride[t] = Ride(owner, skier, serpent, vehicle, xyz(snake), targets)
    require(ride, "No installed ski VEHICLE")
    return ride, owners


def graphical_join(guest, port, ticks, level):
    check_join((guest/"menu").read_text(), port)
    seat, last = None, 0
    for kind, stamp, local, name, retry in rows(guest/"commit.log"):
        t, local = int(stamp), int(local)
        require(kind == "COMMIT" and last < t <= ticks and local in SEATS and
                seat in (None, local) and name == level and retry == "0",
                "Wrong native seat, map or reconnect")
        seat, last = local, t
    require(seat, "Missing native commit")
    with (guest/"frames").open() as stream:
        require(sum(f" mode=9 lvl={level} " in line and " actor.matrix=" in line
                    for line in stream) >= 30, f"P{seat} missing native gameplay")
    image, = guest.glob("shot-*.bmp")
    data = image.read_bytes()
    require(len(data) > 54 and data[:2] == b"BM", "Missing WGL framebuffer")
    width, height = struct.unpack_from("<ii", data, 18)
    flip = int(image.stem.split("-")[-1])
    require(width > 0 and height > 0 and len(data) == 54+4*width*height and
            len(set(data[54::97])) >= 16 and any(
                line.startswith(f"Frame {flip} context=") and line.endswith(f" dimensions={width}x{height}")
                for line in (guest/"gl.log").read_text().splitlines()),
            f"P{seat} blank or unpaired WGL capture")
    return seat


def readbacks(path, seat, ride):
    """Keep repeats in render order. Only SKI_VIEW carries the wire tick."""
    seen, peak = [], [0., 0.]
    source = rows(path)
    ordinal = 0
    for kind, *fields in source:
        if kind == "DRAW":
            require(len(fields) == 2 and int(fields[0]) > 0 and int(fields[1]) in SEATS,
                    "Malformed hero draw")
            continue
        if kind == "VIEW_EXTRA":
            require(len(fields) == 5 and int(fields[0]) == ordinal and fields[1] in ("3", "4"),
                    "Malformed extra placement")
            continue
        frame = None
        if kind == "SKI_VIEW":
            require(len(fields) == 14, "Malformed SKI_VIEW")
            tick, local, phase, pilot, members, owner, skier = map(int, fields[:7])
            frame = ride.get(tick)
            require(frame and (not seen or tick >= seen[-1]) and
                    (local, phase, pilot, members, owner, skier, int(fields[10])) ==
                    (seat, 2, 1, 15, frame.owner, frame.skier, frame.serpent),
                    f"Wrong P{seat} ski identity at {tick}")
            for i, (name, start, target) in enumerate((("skier", 7, frame.vehicle),
                                                       ("serpent", 11, frame.tow))):
                error = math.dist(tuple(map(float, fields[start:start+3])), target)
                require(error < .01, f"P{seat} {name} differs at {tick}")
                peak[i] = max(peak[i], error)
            seen.append(tick)
            kind, *fields = next(source, [""])
        require(kind == "VIEW" and len(fields) == 11 and int(fields[0]) > ordinal and
                int(fields[1]) == seat, f"Missing or wrong P{seat} VIEW")
        ordinal = int(fields[0])
        if frame:
            # VIEW and VIEW_EXTRA report seat targets, not matrix readbacks.
            require(fields[3:5] == ["1", "1"], f"P{seat} placement failed at {tick}")
            targets = [fields[5:8], fields[8:]]
            for slot in (3, 4):
                extra = next(source, [])
                require(len(extra) == 6 and extra[:3] == ["VIEW_EXTRA", fields[0], str(slot)],
                        f"Missing P{slot} target at {tick}")
                targets.append(extra[3:])
            require(all(math.dist(tuple(map(float, p)), q) < .01 for p, q in zip(targets, frame.targets)),
                    f"P{seat} adult target mismatch at {tick}")
    return seen, peak


def client_view(guest, seat, ride, ticks):
    seen, peak = readbacks(guest/"view.log", seat, ride)
    source = rows(guest/"camera.log")
    epoch, last, passes = None, 0, 0
    for kind, *fields in source:
        require(kind == "CAMERA" and len(fields) == 8, f"Unpaired P{seat} camera")
        visit, t, local, roster, dead, placed, mode, target = map(int, fields)
        require(visit > 0 and epoch in (None, visit) and last <= t <= ticks and t > 0 and
                local == seat and roster == 15 and not dead, f"Invalid P{seat} camera at {t}")
        epoch, last = visit, t
        if t not in ride or (not passes and (placed, mode, target) == (0, 0, 0)):
            continue
        require((placed, mode, target) == (15, 1, seat), f"Invalid P{seat} local camera at {t}")
        expected = ["SKI_CAMERA", str(t), str(seat), str(seat), str(ride[t].skier)]
        require(next(source, None) == expected and passes < len(seen) and seen[passes] == t,
                f"Unpaired P{seat} SKI_CAMERA at {t}")
        passes += 1
    require(passes == len(seen), f"Missing P{seat} camera pass")
    matched = set(seen)
    require(len(matched) >= 30, f"Insufficient P{seat} distinct ski cameras")
    return matched, dict(epoch=epoch, passes=passes, cameras=len(matched),
                         first=min(matched), last=max(matched),
                         skier_error=peak[0], serpent_error=peak[1])


def verify(folder):
    folder = Path(folder)
    plan = json.loads((folder/"run.json").read_text())
    level, ticks, port = plan["level"], plan["ticks"], plan["port"]
    require(level in PROFILES and plan["players"] == 4 and type(ticks) is int and
            90 <= ticks <= 720 and type(port) is int and 1 <= port <= 65535, "Invalid ski view run")
    ride, owners = host_ride(folder/"logs", ticks, PROFILES[level])
    shared, seats = set(ride), {}
    for i in SEATS:
        guest = folder/str(i)
        seat = graphical_join(guest, port, ticks, level)
        require(seat not in seats, f"Duplicate native seat P{seat}")
        observed, seats[seat] = client_view(guest, seat, ride, ticks)
        shared.intersection_update(observed)
    require(len(shared) >= 20, f"Only {len(shared)} shared ski camera ticks")
    common = [ride[t] for t in sorted(shared)]
    travel = {}
    for name, points in (("skier", [r.vehicle for r in common]), ("serpent", [r.tow for r in common])):
        travel[name] = max(math.dist(points[0], p) for p in points)
        require(travel[name] > 3 and sum(math.dist(a, b) > .04 for a, b in zip(points, points[1:])) >= 10,
                f"Insufficient shared {name} travel")
    require(any(math.dist(r.vehicle, r.tow) > 1 for r in common), "Coincident ski bodies")
    return dict(level=level, pilot=1, owners=owners, seats=seats, mounted_ticks=len(ride),
                shared_ticks=len(shared), travel=travel)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--verify", "--capture", type=Path)
    cli.add_argument("--level", choices=PROFILES)
    cli.add_argument("--ticks", type=int)
    args = cli.parse_args()
    if args.verify and (args.level or args.ticks is not None):
        cli.error("--level and --ticks apply only to --record")
    print(json.dumps(verify(args.verify or record(240 if args.ticks is None else args.ticks,
                                                 args.level or MAP)), indent=2))
