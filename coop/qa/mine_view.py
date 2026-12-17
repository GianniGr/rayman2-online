"""Replay a recorded Mine_10 boarding through four native Join Game observers.

python -B -m qa.mine_view --source BOARD --check-source
python -B -m qa.mine_view --source BOARD --record
python -B -m qa.mine_view --source BOARD --verify DIRECTORY

Only --record launches WGL clients. Replay uses original host packets, never
guest controls. The camera receipt identifies its subject, not its aim.
"""
import argparse
import asyncio
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import shutil
import tempfile
from typing import NamedTuple
from unittest.mock import patch

from net import host, server
from qa import mine_board as board, wgl_checkpoint as wgl
from qa.mine_board import MAP, SHIP
from qa.opening_holds import one_file, unique_fields
from qa.passenger_replay import Replay
from qa.shell_flight import ROOT, SEATS, host_frames, hp, pose, require, rows
from qa.ski_view import graphical_join


class MineReplay(Replay):
    level = MAP


class Ride(NamedTuple):
    pilot: int
    owner: int
    targets: tuple
    adults: tuple
    ship_hp: int
    entities: int


def travel(ride, ticks):
    points = [ride[t].targets[0] for t in sorted(ticks) if ride[t].ship_hp]
    require(len(points) >= 20, "Insufficient shared live ship ticks")
    distance = max(math.dist(points[0], p) for p in points)
    require(distance > 3 and sum(math.dist(a, b) > .04 for a, b in zip(points, points[1:])) >= 10,
            "Insufficient shared ship travel")
    return distance


def host_ride(frames, installed):
    """Keep the original ship main position and four independent adult pools."""
    require(1 < installed <= len(frames), "Missing installed Mine ship")
    owners = tuple(map(int, frames[installed]["OWNERS"]))
    require(min(owners) > 0 and len(set(owners)) == 4, "Invalid owner identities")
    before = frames[installed-1]
    adults, parked = hp(before), pose(before)[1:]
    ride = {}
    for t in range(installed, len(frames)+1):
        f = frames[t]
        require(tuple(map(int, f["OWNERS"])) == owners and f["STATE"][3] == "1"
                and f["EXTRA"][0] == "12" and f["LIFE"] == ["0"]*5
                and f["SCENE"] == f["EGATE"] == ["0"] and f["WORLD"][3] == "0"
                and hp(f) == adults and all(0 < adults[i] <= adults[i+4] for i in range(4)),
                f"Changed owner, adult HP, hold or incomplete party at {t}")
        v = f.get("VEHICLE")
        require(v and v[:4] == SHIP, f"Missing or wrong mounted VEHICLE at {t}")
        pilot, owner, passengers = map(int, v[4:7])
        # A fresh, uninterrupted mine_board session elects P1.
        require((pilot, owner, passengers) == (1, owners[0], 14)
                and not any(map(int, f["KEYS"][1:4]+f["SAMPLES"][2:])),
                f"Wrong pilot, owner or passenger input at {t}")
        targets = pose(f)
        require(tuple(map(float, v[7:10])) == targets[0]
                and all(math.dist(a, b) < .02 for a, b in zip(parked, targets[1:]))
                and not any(int(e.split(",", 1)[0]) in (1, 19) for e in f["WORLD"][4:]),
                f"VEHICLE disagrees with STATE, passengers or WORLD at {t}")
        health, maximum = map(int, v[17:])
        # Zero is still a mounted crash pose. It cannot grant pilot input
        # or supply the movement needed to prove an observed flight.
        require(maximum == 60 and 0 <= health <= maximum and (t != installed or health == 60)
                and (health or not int(f["KEYS"][0]))
                and (t == installed or ride[t-1].ship_hp or not health), f"Invalid ship HP at {t}")
        ride[t] = Ride(pilot, owner, targets, adults, health, int(f["WORLD"][2]))
    return ride, owners


def recording(source):
    """Re-audit the private native, socket and host journals on every use."""
    source = Path(source)
    manifest = (source/"handoff.json").read_bytes()
    report = board.audit(source)
    require("dialogue" in report["verified"], "Need a recorded boarding and installation")
    frames = host_frames(source)
    if "launch" not in report["verified"]:
        # A dialogue recording may run through a crash. Prove the same
        # native launch up to installation; board.launch requires positive
        # HP throughout its input, unlike the subsequent camera contract.
        installed = report["dialogue"]["release"]
        require(installed in frames, "No installed Mine ship after dialogue")
        calls, _ = board.native(one_file(source, "*.trace"), frames, report)
        board.launch({t: f for t, f in frames.items() if t <= installed}, calls, report)
    installed = report["launch"]["installed"]
    ride, owners = host_ride(frames, installed)
    require(owners == tuple(SEATS), "Recorded owners unavailable on a fresh relay")

    # Allow loading during the real boarding movie. Replay at most 19 s
    # within the WGL budget, without renumbering ticks or inventing a hold.
    first = max(report["arrival"], installed-240)
    last = min(len(frames), installed+899)
    ride = {t: r for t, r in ride.items() if t <= last}
    require(len(ride) >= 30, "Short mounted source")
    travel(ride, ride)
    world = one_file(source, "*.world.log")
    data = world.read_bytes()
    digest = sha256(data).hexdigest()
    require((source/"handoff.json").read_bytes() == manifest and
            json.loads(manifest, object_pairs_hook=unique_fields)["files"][world.name] == digest,
            "Boarding source changed")
    packets, packet = [], bytearray()
    for line in data.splitlines(keepends=True):
        kind, stamp, _ = line.split(b" ", 2)
        tick = int(stamp)
        if tick < first:
            continue
        require(tick == first+len(packets), "Wrong replay clock")
        packet.extend(line)
        if kind == b"WORLD":
            packets.append(bytes(packet))
            packet.clear()
            if tick == last:
                break
    require(len(packets) == last-first+1, "Incomplete replay packets")
    plan = dict(mode="native_wgl_replay", source_sha256=sha256(manifest).hexdigest(),
                world_sha256=digest, level=MAP, observers=4, owners=list(owners),
                first=first, installed=installed, last=last, hz=60)
    return plan, packets, ride


async def replay(work, folder, plan, packets):
    loop = asyncio.get_running_loop()
    ready = loop.create_future()
    relay = asyncio.create_task(server.serve(work, 0, ready=ready.set_result, capacity=4,
                                             route=MineReplay(plan["first"])))
    jobs = []

    def running():
        if relay.done():
            relay.result()
            raise RuntimeError("Mine relay stopped")
        require(all(job.poll() is None for job in jobs), "Observer exited during replay")

    try:
        port = await asyncio.wait_for(ready, 5)
        for i in SEATS:
            guest = work/str(i)
            env = dict(os.environ, OSO_CAMERA_LOG=str(guest/"camera.log"),
                       OSO_MENU_TRACE=str(guest/"menu"), OSO_STOP=str(work/"stop"))
            jobs.append(wgl.launch(guest, port, env, False, MAP, 4))
        while True:
            running()
            presence = (work/"presence.txt").read_bytes().split()
            if presence and presence[0] == b"15":
                require(list(map(int, presence[1:])) == plan["owners"], "Relay owners changed")
                break
            await asyncio.sleep(.04)
        with (work/"world.txt").open("ab", buffering=0) as out:
            start = loop.time()
            for i, packet in enumerate(packets):
                await asyncio.sleep(max(0, start+i/plan["hz"]-loop.time()))
                running()
                out.write(packet)
        require(await server.drain_world(work, relay) == plan["last"], "Incomplete Mine replay")
        relay.cancel()
        await asyncio.gather(relay, return_exceptions=True)
        while any(job.poll() is None for job in jobs):
            await asyncio.sleep(.1)
        require(all(job.returncode == 0 for job in jobs), "WGL observer failed")
        (folder/"run.json").write_text(json.dumps(dict(plan, port=port), indent=2))
    finally:
        relay.cancel()
        await asyncio.gather(relay, return_exceptions=True)
        for job in jobs:
            if job.poll() is None:
                await host.stop_engine(job, work/"stop")
        for i in SEATS:
            guest, saved = work/str(i), folder/str(i)
            saved.mkdir()
            for name in ("menu", "frames", "commit.log", "apply.log", "camera.log",
                         "view.log", "gl.log", "shot-*.bmp"):
                for path in guest.glob(name):
                    shutil.move(str(path), str(saved/path.name))


def record(source):
    plan, packets, _ = recording(source)
    require(os.name == "nt", "Recording requires Windows WGL clients")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="mine-view-", dir=base))
    print("Evidence", folder, flush=True)
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-mine-view-") as work, \
            patch.dict(os.environ, clean, clear=True):
        asyncio.run(asyncio.wait_for(replay(Path(work), folder, plan, packets), 135))
    return folder


def readbacks(path, seat, ride):
    """Only MINE_VIEW carries the snapshot tick; VIEW uses a render ordinal."""
    seen, peak, ordinal = [], 0., 0
    source = rows(path)
    for kind, *fields in source:
        if kind == "DRAW":
            require(len(fields) == 2 and int(fields[0]) > 0 and int(fields[1]) in SEATS,
                    "Malformed hero draw")
            continue
        require(kind == "MINE_VIEW" and len(fields) == 12, f"Missing P{seat} MINE_VIEW")
        t, local, phase, pilot, members, owner, uid = map(int, fields[:7])
        r = ride.get(t)
        require(r and (not seen or t >= seen[-1]) and
                (local, phase, pilot, members, owner, uid) == (seat, 2, r.pilot, 15, r.owner, 19),
                f"Wrong P{seat} ship identity at {t}")
        require(tuple(map(int, fields[10:])) == (r.ship_hp, 60), f"P{seat} ship HP differs at {t}")
        error = math.dist(tuple(map(float, fields[7:10])), r.targets[0])
        require(error < .01, f"P{seat} ship position differs at {t}")
        peak = max(peak, error)
        view = next(source, [])
        require(len(view) == 12 and view[0] == "VIEW" and int(view[1]) > ordinal
                and int(view[2]) == seat and view[4:6] == ["1", "1"],
                f"Missing P{seat} placement at {t}")
        ordinal = int(view[1])
        targets = [view[6:9], view[9:]]
        for slot in (3, 4):
            extra = next(source, [])
            require(len(extra) == 6 and extra[:3] == ["VIEW_EXTRA", view[1], str(slot)],
                    f"Missing P{slot} target at {t}")
            targets.append(extra[3:])
        require(all(math.dist(tuple(map(float, p)), q) < .01 for p, q in zip(targets, r.targets)),
                f"P{seat} adult target mismatch at {t}")
        seen.append(t)
    return seen, peak


def client_view(guest, seat, ride, first):
    seen, peak = readbacks(guest/"view.log", seat, ride)
    end = max(ride)
    last = first
    applied = []
    for kind, *fields in rows(guest/"apply.log"):
        require(kind == "APPLY" and len(fields) == 9, "Malformed APPLY")
        t, local, health, other, count, *_ = map(int, fields)
        require(local == seat and last <= t <= end, f"Invalid P{seat} APPLY")
        last = t
        if t in ride:
            r = ride[t]
            # oso_actor2 is P1 on P2's client, P2 everywhere else.
            require((health, other) == (r.adults[seat-1], r.adults[0 if seat == 2 else 1])
                    and count == r.entities, f"P{seat} adult HP or WORLD differs at {t}")
            applied.append(t)
    require(applied == seen, f"Unpaired P{seat} APPLY")

    source = rows(guest/"camera.log")
    epoch, last, passes = None, first, 0
    for kind, *fields in source:
        require(kind == "CAMERA" and len(fields) == 8, f"Unpaired P{seat} camera")
        visit, t, local, roster, dead, placed, mode, target = map(int, fields)
        require(visit > 0 and epoch in (None, visit) and last <= t <= end
                and (local, roster, dead) == (seat, 15, 0), f"Invalid P{seat} camera at {t}")
        epoch, last = visit, t
        if t not in ride or (not passes and (placed, mode, target) == (0, 0, 0)):
            continue
        require((placed, mode, target) == (15, 1, seat), f"Invalid P{seat} local camera at {t}")
        require(next(source, None) == ["MINE_CAMERA", str(t), str(seat), str(seat), "19"]
                and passes < len(seen) and seen[passes] == t, f"Unpaired P{seat} MINE_CAMERA at {t}")
        passes += 1
    require(passes == len(seen), f"Missing P{seat} camera pass")
    matched = set(seen)
    require(len(matched) >= 30, f"Insufficient P{seat} distinct ship cameras")
    return matched, dict(epoch=epoch, passes=passes, cameras=len(matched), ship_error=peak,
                         first=min(matched), last=max(matched))


def verify(folder, source):
    folder = Path(folder)
    plan, _, ride = recording(source)
    run = json.loads((folder/"run.json").read_bytes(), object_pairs_hook=unique_fields)
    port = run.pop("port")
    require(run == plan and type(port) is int and 1 <= port <= 65535, "Wrong Mine replay source or window")
    shared, seats = set(ride), {}
    for i in SEATS:
        guest = folder/str(i)
        seat = graphical_join(guest, port, plan["last"], MAP)
        require(seat not in seats, f"Duplicate native seat P{seat}")
        commits = [int(row[1]) for row in rows(guest/"commit.log")]
        require(commits[0] >= plan["first"] and commits[-1] in ride,
                f"P{seat} commits outside mounted replay")
        flip = one_file(guest, "shot-*.bmp").stem.split("-")[-1]
        with (guest/"frames").open() as stream:
            require(any(line.startswith(f"{flip} ") and f" mode=9 lvl={MAP} " in line
                        and " actor.matrix=" in line for line in stream), "No Mine gameplay at WGL capture")
        observed, seats[seat] = client_view(guest, seat, ride, commits[0])
        # Native COMMIT logs the first pair and then every fifteenth tick.
        require(max(observed) < commits[-1]+15, f"P{seat} missing mounted commits")
        shared.intersection_update(observed)
    installed = ride[plan["installed"]]
    return dict(**plan, pilot=installed.pilot, adult_hp=installed.adults[:4],
                adult_maxhp=installed.adults[4:], seats=seats, mounted_ticks=len(ride),
                shared_ticks=len(shared), shared_crash_ticks=sum(not ride[t].ship_hp for t in shared),
                travel=travel(ride, shared))


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("--source", type=Path, required=True, help="Original qa.mine_board recording")
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check-source", action="store_true")
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--verify", "--capture", type=Path)
    args = cli.parse_args(argv)
    if args.check_source:
        plan, packets, ride = recording(args.source)
        result = dict(**plan, packets=len(packets), mounted_ticks=len(ride))
    else:
        result = verify(args.verify or record(args.source), args.source)
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
