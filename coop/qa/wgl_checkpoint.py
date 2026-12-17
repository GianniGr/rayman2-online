"""Two to four hidden WGL clients, one timed checkpoint, two host sessions.

After matching Windows builds, run python -B -m qa.wgl_checkpoint --record.
Use --players 3 or --players 4 for CP2. Add --restore-players 2, 3 or 4
to test a party size change. Sparse seat masks are covered separately in
checkpoint/test_placement.c. Live recording joins consecutive seats only.
Recheck without launching anything using python -B -m qa.wgl_checkpoint --verify DIRECTORY.
Water_10 uses the regression walk only during capture. With --level Learn_10
the host waits for a verified native landing and takes an idle test save at 1700. Neither phase
sets a pickup or supplies player positions. Keep the evidence directory private.

The timed save tests restart on one PC, without a natural checkpoint trigger.
The first host STATE and both guest VIEW targets must match the saved pair
within .01 world units. VIEW records placement success, not actor matrices.
The first correction skips the discontinuity frame. Later corrections measure
each guest's local actor against its host tick. The report separates movement
since spawn from that comparison. Remote matrices and the exact first-frame
guest matrices are unobserved, even when both measured distances are zero.
"""
import argparse
import asyncio
from contextlib import redirect_stdout
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch

from net import host
from net.checkpoints import HEADER, registered_world, validate
from net.progress import Progress
from net.protocol import frame_key
from qa.checkpoint_live import lines, require, verify_restore, world_fields
from qa.flag_sync import check_flags, check_pickup, check_pickup_cell, samples
from qa.peer_check import fingerprint
from qa.playtest_report import _host, _records
from qa.story_receipt import guest_hp

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINTS = {"Water_10":920, "Learn_10":1700}
EPS = .01
CHANNELS = (b"FLAGS", b"CELLS", b"CREDIT")


def frame_budget(level, restoring, players):
    # The network clock starts after the host intro, while both runtime
    # frame budgets also include that intro. Four WGL guests on one machine
    # can sample different subsets of the same host ticks. Give them longer
    # to meet the unchanged 200-tick overlap requirement.
    if level=="Learn_10":
        return (2550,3900) if players>2 else (2250,3550)
    if restoring and players>2:
        return 1000,2650
    return (600,1850) if restoring else (1100,2400)


def launch(folder, port, env, restoring, level="Water_10", players=2):
    folder.mkdir()
    keys = (ROOT / "menu/join.txt").read_text().split("# Type 28772")[0]
    for i, digit in enumerate(str(port)):
        t = 720 + i * 10
        keys += f"{t} {t+2} 0x{'1234567890'.index(digit)+2:02x}\n"
    (folder/"keys").write_text(keys + "800 805 DOWN\n850 855 ENTER\n")
    cfg = dict(env, R2_REGRESS_ADVSET="1", OSO_DEMO_WINDOW="1", OSO_PACE="1",
               OSO_PROFILE=str(folder/"profile"), OSO_CAPTURE_AT="2900" if level=="Learn_10" else "1370",
               OSO_FRAME_BMP=str(folder/"shot"), OSO_INPUT_SAMPLES="1")
    for name in ("GL", "VIEW", "CORRECTION", "APPLY", "COMMIT", "HUD"):
        cfg[f"OSO_{name}_LOG"] = str(folder / (name.lower()+".log"))
    for channel in CHANNELS:
        cfg[f"OSO_CLIENT_{channel.decode()}_LOG"] = str(folder / channel.decode())
    cfg["OSO_GUEST_OWNED_LOG"] = str(folder / "owned.log")
    cfg["OSO_PUZZLE_LOG"] = str(folder / "puzzle.log")
    cfg["OSO_PICKUP_APPLY_LOG"] = str(folder / "retired.log")
    return subprocess.Popen([sys.executable, "-B", "runtime.py", "client",
        "client/build/Release/Rayman2.exe", str(folder/"frames"), "--gl3",
        "--level", "-", "--input", str(folder/"keys"), "--frames",
        str(frame_budget(level, restoring, players)[1]), "--timeout", "110", "--present", "1",
        "--ini", "LanguageChosen=0"], cwd=ROOT, env=cfg,
        creationflags=subprocess.CREATE_NO_WINDOW)


async def phase(root, restoring, players, level, *, story=False):
    folder = root / ("restore" if restoring else "capture")
    folder.mkdir()
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    server_env = env.copy()
    if not restoring:
        server_env["OSO_TEST_CHECKPOINT"] = str(CHECKPOINTS[level])
        if level=="Water_10":
            (folder/"empty.txt").write_bytes((ROOT/"patched/tools/regress/play.txt").read_bytes())
    frames = frame_budget(level, restoring, players)[0]
    # Keep the original basename. Ownership reserves are bound to the
    # campaign filename and revision, including when staged for a restart.
    save=root/("campaign.json" if story else "party.json")
    args = host.parse_args(["--campaign", str(save), "--level", level,
                            "--port", "0", "--persistent", "--capacity", str(players),
                            "--players", str(players), "--frames", str(frames),
                            "--trace-dir", str(folder/"logs"), "--record-world"])
    args.bind = "127.0.0.1"
    closed = asyncio.Event()
    jobs = []
    with patch.dict(os.environ, server_env, clear=True), (folder/"host.txt").open("w") as log, redirect_stdout(log):
        task = asyncio.create_task(host.session(folder, args, closed))
        try:
            while not args.port:
                if task.done():
                    await task
                    raise RuntimeError("Host exited before READY")
                await asyncio.sleep(.05)
            for index in range(1,players+1):
                jobs.append(launch(folder/str(index), args.port, env, restoring, level, players))
            while not task.done():
                require(all(job.poll() in (None, 0) for job in jobs), "WGL guest failed")
                await asyncio.sleep(.1)
            await task
            while any(job.poll() is None for job in jobs):
                await asyncio.sleep(.1)
            require(all(job.returncode == 0 for job in jobs), "WGL guest failed to exit cleanly")
        finally:
            closed.set()
            if not task.done():
                task.cancel()
            await asyncio.gather(task, return_exceptions=True)
            for job in jobs:
                if job.poll() is None:
                    job.terminate()
                    job.wait(timeout=10)


def checkpoint(root, level="Water_10"):
    at = CHECKPOINTS[level]
    folder = root/"capture"
    row = (folder/"checkpoint.txt").read_bytes()
    state = (folder/"checkpoint-state.bin").read_bytes()
    kind = b"CP2" if (folder/"3").is_dir() else b"CP1"
    require(validate(row, state, level, at) and registered_world(state)
            and row.split()[:3] == [kind, level.encode(), str(at).encode()],
            "Expected the timed, complete primary checkpoint")
    require("CAPTURE " + row.decode().strip() + " TEST" in lines(folder/"checkpoint.log"),
            "Unexpected checkpoint source")
    return row, state


async def record(root, players, restoring, level):
    code = fingerprint("host")
    require(code == fingerprint("guest"), "Host and client fingerprints differ")
    (root/"build.txt").write_text(code)
    (root/"level.txt").write_text(level)
    await asyncio.wait_for(phase(root, False, players, level), 130)
    row, state = checkpoint(root, level)
    slot = Progress.for_campaign(root/"party.json", 1)
    primary = slot.candidate(level, 0xffffffff)
    require(primary and primary[1:3] == (row, state) and primary[3] == slot.path.read_bytes(),
            "Durable primary differs from capture")
    await asyncio.wait_for(phase(root, True, restoring, level), 130)


def close(actual, expected, message):
    require(len(actual) == len(expected) and math.dist(actual, expected) < EPS, message)


def positions(world, tick, count=2):
    states, extras, owners = {}, {}, {}
    with world.open("rb") as stream:
        for line in stream:
            if not line.startswith((b"STATE ", b"EXTRA ", b"OWNERS ")):
                continue
            row = line.split()
            t = int(row[1])
            require(frame_key(line) and t > tick, "Invalid restored host timeline")
            if row[0] == b"STATE":
                require(row[5] == b"1" and t not in states, "Invalid restored host roster")
                states[t] = tuple(map(float, row[2:5] + row[6:9]))
            elif row[0] == b"EXTRA":
                require(t not in extras and int(row[2]) == (1 << count)-4, "Missing extra seat")
                extras[t] = tuple(map(float, row[3:6] + row[8:11]))[:3*(count-2)]
            else:
                ids = tuple(map(int, row[2:]))
                require(t not in owners and len(set(ids[:count])) == count and
                        all(ids[:count]) and not any(ids[count:]), "Missing or duplicate owner")
                owners[t] = ids
    require(states and min(states) == tick+1, "Missing first restored host position")
    if owners or count>2:
        require(owners.keys()==states.keys() and len(set(owners.values()))==1,
                "Incomplete or reassigned host roster")
    if count>2:
        require(extras.keys()==states.keys(), "Missing simultaneous EXTRA")
        states = {t: pos+extras[t] for t,pos in states.items()}
    return states


def continuity(states, saved, first):
    # A one-frame placement can be overwritten by the native map opening.
    # This route restores idle, on level ground with no movement input.
    for t in range(first, first+60):
        require(t in states, f"Missing restored tick {t}")
        close(states[t], saved, f"Host checkpoint drift at tick {t}")


def party_hp(world, guests, first):
    health = _host(world)
    shared = set(health)
    seats = {}
    for guest in guests:
        seen, seat = set(), None
        for _, row in _records(guest/"apply.log", b"APPLY", 9):
            tick, local, hp = row[:3]
            require(1<=local<=len(guests) and seat in (None, local) and
                    tick>=first and tick in health and 0<hp==health[tick][local-1],
                    "Stale or mismatched guest HP")
            seat = local
            seen.add(tick)
        require(seat and seat not in seats, "Missing or duplicate guest seat")
        seats[seat] = len(seen)
        shared.intersection_update(seen)
    require(len(shared)>=200, f"Insufficient shared local HP snapshots ({len(shared)}/200), "
            f"per seat {seats}, host ticks {len(health)}")
    return shared


def actor(folder, seat, saved, states):
    # VIEW contains targets and placement-success flags, not matrices.
    rows = [r.split() for r in lines(folder/"view.log") if r.startswith("VIEW")]
    require(rows and rows[0][0]=="VIEW" and rows[0][2] == str(seat) and rows[0][4:6] == ["1", "1"],
            "First visible placement did not contain both players")
    view = tuple(map(float,rows[0][6:]))
    extra = {}
    for r in rows[1:]:
        if r[0]=="VIEW":
            break
        require(r[0]=="VIEW_EXTRA" and r[1]==rows[0][1] and int(r[2]) not in extra,
                "Invalid extra placement")
        extra[int(r[2])] = tuple(map(float,r[3:]))
    require(set(extra)==set(range(3,len(saved)//3+1)), "Missing guest extra placement")
    for slot in sorted(extra):
        view += extra[slot]
    close(view, saved, "First guest placement differed from checkpoint")
    # CORRECTION deliberately skips the discontinuity frame. Its last three
    # numbers are the local actor's world transform after native placement.
    corrected = {}
    offset = 3*(seat-1)
    for line in lines(folder/"correction.log"):
        r = line.split()
        require(len(r) == 20 and r[0] == "CORRECTION" and int(r[4]) == seat,
                "Unexpected correction identity")
        tick = int(r[2])
        require(tick in states, "Guest correction outside restored host timeline")
        xyz = tuple(map(float, r[17:20]))
        close(tuple(map(float, r[14:17])), states[tick][offset:offset+3], "Wrong correction target")
        close(xyz, states[tick][offset:offset+3], "Actor differs from host")
        corrected[tick] = xyz
    require(len(corrected) >= 30, "Insufficient actor readbacks")
    first = min(corrected)
    require(first < min(states)+120, "Late first actor readback")
    return first, math.dist(corrected[first], saved[offset:offset+3]), set(corrected)


def saved_hud(folder, restoring):
    """A relay commit alone does not establish a rendered acknowledgement."""
    rendered = set()
    viewport = None
    for line in lines(folder/"hud.log"):
        row = line.split()
        if row[:1] == ["VIEWPORT"]:
            viewport = tuple(map(int, row[2:4]))
        elif row[:1] == ["HUD"] and row[9:10] == ["CHECKPOINT"]:
            require(row[2] == "0" and row[9:] == ["CHECKPOINT", "SAVED"],
                    "Wrong checkpoint label")
            x, y, w, h = map(int, row[5:9])
            require(viewport and min(x,y) >= 0 and min(w,h) > 0 and
                    x+w <= viewport[0] and y+h <= viewport[1], "Clipped save notice")
            rendered.add(int(row[1]))
    if restoring:
        require(not rendered, "Restored checkpoint announced as a new save")
    else:
        require(len(rendered) >= 5, "No persistent save notice on guest " + folder.name)
    return len(rendered)


def verify(root, *, require_notice=False):
    level = (root/"level.txt").read_text().strip() if (root/"level.txt").exists() else "Water_10"
    at = CHECKPOINTS[level]
    row, state = checkpoint(root, level)
    saved = tuple(map(float, row.split()[3:]))
    source = lines(root/"capture/checkpoint-state.log")
    counters, = [r[8:] for r in source if r.startswith(f"CAPTURE {level} {at} ")]
    folder = root/"restore"
    ack = lines(folder/"host.txt")
    require(f"Resuming host checkpoint {level} {at}" in ack and
            [r for r in ack if r.startswith("Checkpoint ")] == [f"Checkpoint {level} restored"],
            "Missing primary acknowledgement")
    actions = lines(folder/"checkpoint.log")
    require(not any(r.startswith(("REJECT ", "ENTRY ")) for r in actions), "Restore fell back")
    verify_restore(actions, lines(folder/"checkpoint-state.log"), row.decode().strip(), counters, source)
    if level=="Learn_10":
        require(actions.count("OPENING Learn_10 RELEASE")==1, "Missing tutorial handoff")
    saved_credit = HEADER.unpack_from(state)[3:6]
    fields = world_fields(state)
    keys = [6,20,45,46,49,50,67] + [f"42[{i}]" for i in range(45)]
    expected = tuple(int.from_bytes(fields[k][-1], "little") for k in keys)
    report = dict(build=(root/"build.txt").read_text(), checkpoint=at, level=level,
                  sha256=hashlib.sha256(row+state).hexdigest(), actors={})
    for phase_name in ("capture", "restore"):
        folder = root/phase_name
        world, = (folder/"logs").glob("*.world.log")
        guests = [folder/str(i) for i in range(1,5) if (folder/str(i)).is_dir()]
        if require_notice:
            report[phase_name+"_saved_frames"] = [
                saved_hud(g, phase_name == "restore") for g in guests]
        require(len(guests)>=2, "Need at least two WGL clients")
        first = 1 if phase_name == "capture" else at+1
        common = (guest_hp(folder, first) if len(guests)==2 else party_hp(world, guests, first))
        report[phase_name+"_players"] = len(guests)
        host_values = {}
        for channel in CHANNELS:
            paths = [g/channel.decode() for g in guests]
            check_flags(world, paths, channel=channel)
            host_values[channel] = samples(world, host=True, channel=channel)
            for path in paths:
                common.intersection_update(samples(path, channel=channel))
        require(len(common) >= 90, "Insufficient shared flags, cells, credit and HP ticks")
        for guest in guests:
            image, = guest.glob("shot-*.bmp")
            require(len(set(image.read_bytes()[54::97])) >= 16 and
                    any(f"mode=9 lvl={level} " in r for r in lines(guest/"frames")), "No WGL gameplay")
        if phase_name == "capture":
            require(host_values[b"FLAGS"][at]+host_values[b"CELLS"][at]==expected and
                    host_values[b"CREDIT"][at]==saved_credit, "Checkpoint differs from capture")
            if level=="Learn_10":
                continue
            credit, = (folder/"logs").glob("*.credit.log")
            for other in guests[1:]:
                hit = check_pickup(world, [guests[0]/"FLAGS", other/"FLAGS"], credit)
            check_pickup_cell(world, hit["tick"], [g/"CELLS" for g in guests])
            require(hit["tick"] < at and expected[2] == hit["after"] and expected[12] == 32,
                    "Checkpoint predates or loses Lum 44")
            report["pickup_tick"] = hit["tick"]
            continue
        states = positions(world, at, len(guests))
        saved = (saved*2 if len(saved)==6 else saved)[:3*len(guests)]
        continuity(states, saved, at+1)
        report["host_spawn_error"] = math.dist(states[at+1], saved)
        for tick in common | {at+1}:
            require(host_values[b"FLAGS"][tick] + host_values[b"CELLS"][tick] == expected
                    and host_values[b"CREDIT"][tick] == saved_credit, "Lost saved World state")
        report["shared_progress_ticks"] = len(common)
        for guest in guests:
            commits = [r.split() for r in lines(guest/"commit.log")]
            seat, = {int(r[2]) for r in commits}
            require(1<=seat<=len(guests) and seat not in report["actors"] and
                    all(r[3:] == [level, "0"] and int(r[1]) > at for r in commits),
                    "Unexpected commit or reconnect")
            first, error, ticks = actor(guest, seat, saved, states)
            report["actors"][seat] = dict(first_readback=first, distinct_ticks=len(ticks),
                                          distance_from_spawn=error,
                                          first_measured_matches_checkpoint=error < EPS)
            common.intersection_update(ticks)
        require(len(common) >= 20, "Missing simultaneous actor and progression readbacks")
        report["shared_actor_ticks"] = len(common)
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--verify", type=Path)
    mode.add_argument("--record", action="store_true")
    cli.add_argument("--level", choices=CHECKPOINTS, default="Water_10")
    cli.add_argument("--players", type=int, choices=(2,3,4), default=2)
    cli.add_argument("--restore-players", type=int, choices=(2,3,4))
    cli.add_argument("--require-notice", action="store_true",
                     help="Verify guest HUD acknowledgements on a current build")
    args = cli.parse_args()
    root = args.verify
    if args.record:
        if os.name != "nt":
            cli.error("Recording requires a Windows build")
        evidence = ROOT/"buildlogs/evidence"
        evidence.mkdir(parents=True, exist_ok=True)
        root = Path(tempfile.mkdtemp(prefix="wgl-checkpoint-", dir=evidence))
        print("Evidence", root, flush=True)
        asyncio.run(record(root,args.players,args.restore_players or args.players,args.level))
    print(json.dumps(verify(root, require_notice=args.require_notice), indent=2))
