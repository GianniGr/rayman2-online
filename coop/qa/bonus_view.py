"""Direct Bonux start with four hidden Join Game WGL clients.

python -B -m qa.bonus_view --record
python -B -m qa.bonus_view --verify DIRECTORY

Only --record launches processes. The two readbacks measure the verified
runner after correction and after native camera management. Neither measures
viewport aim, framing or pixel visibility. No campaign or finish credit.
"""
import argparse
import asyncio
from contextlib import redirect_stdout
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from unittest.mock import patch

from campaign.compile_events import parse_trace
from net import host
from qa.private_live import check_join, join_keys
from qa.shell_flight import ROOT, SEATS, host_frames, hp, pose, require, rows


MAP = "Bonux"
TICKS, CLIENT_FRAMES = 1450, 3500
CAST = {15: ("Pirate_lunette", "MIC_LunetteBonu"), 21: ("ludiv", "MIC_LudiBonux")}


def keyboard(port):
    # Menu-relative regression frames are not wire ticks. Drive all four
    # keyboards identically: connection order determines which one gets P1.
    keys = join_keys(port)
    for t in range(1180, 1450, 45):
        keys += f"{t} {t+7} SPACE\n"
    for i, t in enumerate(range(1900, 2850, 12)):
        keys += f"{t} {t+6} {('RIGHT', 'LEFT')[i % 2]}\n"
    return keys


def launch(folder, profile, port, clean):
    folder.mkdir()
    (folder/"keys").write_text(keyboard(port))
    env = dict(clean, R2_REGRESS_ADVSET="1", OSO_DEMO_WINDOW="1", OSO_PACE="1",
               OSO_PROFILE=str(profile), OSO_STOP=str(profile.parent/"stop"),
               OSO_INPUT_SAMPLES="1", OSO_MENU_TRACE=str(folder/"menu"),
               OSO_CAPTURE_AT="2060", OSO_FRAME_BMP=str(folder/"shot"))
    for channel in ("GL", "COMMIT", "APPLY", "CAMERA"):
        env[f"OSO_{channel}_LOG"] = str(folder/(channel.lower()+".log"))
    return subprocess.Popen([sys.executable, "-B", "runtime.py", "client",
        "client/build/Release/Rayman2.exe", str(folder/"frames"), "--gl3",
        "--level", "-", "--input", str(folder/"keys"), "--frames", str(CLIENT_FRAMES),
        "--timeout", "155", "--present", "1", "--ini", "LanguageChosen=0"],
        cwd=ROOT, env=env, creationflags=subprocess.CREATE_NO_WINDOW)


async def session(folder, work):
    args = host.parse_args(["--bind", "127.0.0.1", "--port", "0", "--persistent",
                            "--level", MAP, "--players", "4", "--capacity", "4",
                            "--frames", str(TICKS), "--pause-budget", "0",
                            "--trace-dir", str(folder/"logs"), "--record-world"])
    clean = {k: v for k, v in os.environ.items()
             if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    server = dict(clean, OSO_PROFILE=str(work/"host.profile"), OSO_AI_WATCH="12,13")
    closed, jobs = asyncio.Event(), []
    with patch.dict(os.environ, server, clear=True), (folder/"host.txt").open("x") as log, \
            redirect_stdout(log):
        task = asyncio.create_task(host.session(work, args, closed))
        try:
            while not args.port:
                if task.done():
                    await task
                    raise RuntimeError("Host stopped before listen")
                await asyncio.sleep(.05)
            for i in SEATS:
                jobs.append(launch(folder/str(i), work/f"{i}.profile", args.port, clean))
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
    (folder/"run.json").write_text(json.dumps(dict(level=MAP, players=4, ticks=TICKS, port=args.port)))


def record():
    require(os.name == "nt", "Recording requires Windows WGL builds")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="bonus-view-", dir=base))
    print("Evidence", folder, flush=True)
    with tempfile.TemporaryDirectory(prefix="oso-bonus-view-") as work:
        asyncio.run(asyncio.wait_for(session(folder, Path(work)), 185))
    return folder


def native_race(logs, frames):
    """Map native AI time to the wire, including the queued first-step swap."""
    trace, = logs.glob("*.trace")
    visit, = parse_trace(trace.read_bytes())
    require(visit["level"].lower() == "bonux" and not visit["boundary"], "Wrong Bonux visit")
    clock = {}
    last = 0
    for kind, *fields in rows(trace.with_suffix(".interaction.log")):
        if kind == "LEVEL":
            wire, local, name = fields
            require(int(wire) == len(clock)+1 and int(local) > last and name.lower() == "bonux",
                    "Wrong native clock or replay")
            last = int(local)
            clock[last] = int(wire)
    require(len(clock) == len(frames), "Incomplete Bonux clock")
    starts = [clock.get(t) for _, t, key in visit["rows"] if key[1:] == (12, 2, 11, 0, 3, 4)]
    runners = [clock.get(t) for _, t, key in visit["rows"] if key[1:] == (13, 10, 12, 0, 1, 4)]
    require(len(starts) == len(runners) == 1 and starts[0] and runners[0] and
            1 < starts[0] <= runners[0] and frames[starts[0]]["KEYS"][0] in ("4", "8"),
            "Missing native race start")
    swaps, hits, strokes = [], set(), set()
    last = 0
    for level, local, actor, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        t = clock.get(int(local))
        require(level.lower() == "bonux" and t and t >= last, "Unpaired Bonux AI")
        last = t
        if name == "eProc_SetMainActor":
            swaps.append((t, actor, rule))
        if actor == "13" and name == "eCond_JustPressedBut" and value == "1":
            hits.add(t)
        # As in bonus_finish, MinimumReal is in the accepted stroke macro.
        if actor == "13" and name == "eFunc_MinimumReal" and value == "-1":
            strokes.add(t)
    require(swaps == [(1, "12", "2")], "Missing or repeated native substitution")
    accepted = [t for t in sorted(hits & strokes) if t >= runners[0] and
                frames[t]["KEYS"][0] in ("4", "8") and
                frames[t]["KEYS"][0] != frames[t-1]["KEYS"][0]]
    require(len(accepted) >= 4 and len({frames[t]["KEYS"][0] for t in accepted}) == 2,
            "Missing accepted P1 runner strokes")
    return accepted


def host_race(logs, ticks):
    frames = host_frames(logs)
    require(len(frames) == ticks and ticks >= 2, "Short Bonux timeline")
    owners = frames[1]["OWNERS"]
    require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0, "Invalid owners")
    parked, initial = pose(frames[1])[1:], hp(frames[1])
    require(min(initial[:4]) > 3, "Missing initial adults")
    runner = {}
    for t, f in frames.items():
        health, xyz, world = hp(f), pose(f), f["WORLD"]
        require(f["OWNERS"] == owners and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["LIFE"][0] == "0" and f["SCENE"] == f["EGATE"] == ["0"]
                and world[3] == "0", f"Seat loss, hold or partial WORLD at {t}")
        require(health[1:4] == initial[1:4] and health[5:] == initial[5:] and
                all(math.dist(a, b) < .2 for a, b in zip(parked, xyz[1:])),
                f"Adult guest moved or lost health at {t}")
        entities = {int(e[0]): e for e in (s.split(",") for s in world[4:])}
        for uid, labels in CAST.items():
            e = entities.get(uid)
            # Same Active / Always / DesactivateAtAll mask as oso_bonus_view_world.
            require(e and tuple(e[1:3]) == labels and (int(e[3]) & (4 | 16 | 1)) == 4,
                    f"Unverified Bonux cast at {t}")
        if t == 1:
            baby = entities.get(13)
            require(baby and baby[1:3] == ["bebe_globox", "MIC_Bebe_Bonux"] and
                    baby[4:6] == ["3", "3"], "Missing pre-swap baby")
            spawn = tuple(map(float, baby[6:9]))
            continue
        require(13 not in entities and health[0] == health[4] == 3,
                f"Wrong shared runner at {t}")
        runner[t] = xyz[0]
        if t == 2:
            require(math.dist(xyz[0], spawn) < .01, "STATE did not switch to the native baby")
        else:
            require(math.dist(xyz[0], runner[t-1]) < 2, f"Runner discontinuity at {t}")
    return runner, native_race(logs, frames)


def graphical_join(guest, port, ticks):
    check_join((guest/"menu").read_text(), port)
    seat, last = None, 0
    for kind, stamp, local, level, retry in rows(guest/"commit.log"):
        t, local = int(stamp), int(local)
        require(kind == "COMMIT" and last < t <= ticks and local in SEATS and
                seat in (None, local) and level == MAP and retry == "0",
                "Wrong native seat, map or reconnect")
        seat, last = local, t
    require(seat, "Missing native commit")
    with (guest/"frames").open() as stream:
        require(sum(" mode=9 lvl=Bonux " in line and " actor.matrix=" in line
                    for line in stream) >= 30, f"P{seat} missing native Bonux gameplay")
    image, = guest.glob("shot-*.bmp")
    data = image.read_bytes()
    require(data[:2] == b"BM" and len(data) > 54, "Missing WGL framebuffer")
    width, height = struct.unpack_from("<ii", data, 18)
    flip = int(image.stem.split("-")[-1])
    require(width > 0 and height > 0 and len(data) == 54+4*width*height and
            len(set(data[54::97])) >= 16 and any(
                line.startswith(f"Frame {flip} context=") and line.endswith(f" dimensions={width}x{height}")
                for line in (guest/"gl.log").read_text().splitlines()),
            f"P{seat} blank or unpaired WGL capture")
    return seat


def client_view(guest, seat, runner):
    # BONUS_VIEW immediately precedes APPLY. The first local step can still
    # be on the adult, even when the first received host tick is well past 1.
    pending = adult = None
    views = []
    last, end = 1, max(runner)
    for kind, stamp, local, *fields in rows(guest/"apply.log"):
        t = int(stamp)
        require(last <= t <= end, f"P{seat} stale APPLY at {t}")
        require(int(local) == seat, f"Wrong P{seat} APPLY seat at {t}")
        last = t
        if kind == "BONUS_VIEW":
            uid, health, *xyz = fields
            require(not pending and t in runner and uid == "13" and len(xyz) == 3,
                    f"Wrong P{seat} BONUS_VIEW at {t}")
            require(3 < int(health) <= 255 and adult in (None, int(health)),
                    f"P{seat} parked adult HP changed at {t}")
            adult = int(health)
            pending = (t, tuple(map(float, xyz)))
            continue
        require(kind == "APPLY" and len(fields) == 7, "Malformed APPLY")
        if pending or views:
            require(pending and pending[0] == t and fields[0] == "3",
                    f"Missing P{seat} runner correction at {t}")
            views.append(pending)
            pending = None
    require(views and not pending, f"P{seat} missing or incomplete BONUS_VIEW")

    # CAMERA precedes the native pass. WAIT with no placed seats releases
    # the co-op override; BONUS_CAMERA identifies the actual main afterwards.
    epoch = pending = None
    matched, peak, last = set(), 0., 1
    count = 0
    for kind, *fields in rows(guest/"camera.log"):
        if kind == "CAMERA":
            visit, t, local, mask, dead, placed, mode, target = map(int, fields)
            require(not (count and pending) and last <= t <= end and local == seat
                    and visit > 0 and epoch in (None, visit) and mask == 15
                    and not any((dead, placed, mode, target)), f"Invalid P{seat} camera at {t}")
            epoch, last, pending = visit, t, t
            continue
        require(kind == "BONUS_CAMERA" and len(fields) == 6, "Malformed BONUS_CAMERA")
        t, local, uid = map(int, fields[:3])
        require(t == pending and local == seat and uid == 13 and count < len(views)
                and views[count][0] == t, f"Unpaired P{seat} BONUS_CAMERA at {t}")
        before, after = views[count][1], tuple(map(float, fields[3:]))
        for xyz in (before, after):
            error = math.dist(xyz, runner[t])
            require(error < .01, f"P{seat} runner differs from STATE at {t}")
            peak = max(peak, error)
        require(math.dist(before, after) < .01, f"P{seat} main changed during camera pass at {t}")
        matched.add(t)
        count += 1
        pending = None
    require(count == len(views) and pending is None, f"P{seat} missing native camera pass")
    return matched, dict(passes=count, paired_ticks=len(matched), adult_hp=adult, peak_error=peak)


def verify(folder):
    folder = Path(folder)
    plan = json.loads((folder/"run.json").read_text())
    ticks, port = plan["ticks"], plan["port"]
    require(plan["level"] == MAP and plan["players"] == 4 and type(ticks) is int
            and type(port) is int and 1 <= port <= 65535, "Invalid Bonux view run")
    runner, strokes = host_race(folder/"logs", ticks)
    shared, seats = set(runner), {}
    for i in SEATS:
        guest = folder/str(i)
        seat = graphical_join(guest, port, ticks)
        require(seat not in seats, f"Duplicate native seat P{seat}")
        observed, seats[seat] = client_view(guest, seat, runner)
        shared.intersection_update(observed)
    # Count distinct, overlapping ticks under real runner motion. Exclude
    # both the initial adult -> baby jump and stationary intro/menu frames.
    moving = sorted(t for t in shared if t >= strokes[0] and math.dist(runner[t-1], runner[t]) > .001)
    require(len(moving) >= 20, f"Only {len(moving)} shared moving runner ticks")
    travel = max(math.dist(runner[moving[0]], runner[t]) for t in moving)
    require(travel > 3, "Insufficient shared runner travel")
    return dict(level=MAP, runner=13, players=4, accepted_strokes=len(strokes), seats=seats,
                shared_ticks=len(shared), moving_ticks=len(moving), travel=travel,
                first_moving=moving[0], last_moving=moving[-1],
                camera_evidence="native main position after camera management")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--verify", "--audit", type=Path)
    args = cli.parse_args()
    print(json.dumps(verify(args.verify or record()), indent=2))
