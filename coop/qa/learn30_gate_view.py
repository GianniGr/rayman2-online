"""Replay the r12 Learn_30 gate capture through four hidden native WGL observers.

python -B -m qa.learn30_gate_view --record
python -B -m qa.learn30_gate_view --verify DIRECTORY
python -B -m qa.learn30_gate_view --check-source

Only --record launches clients. This measures native actor and World readback
during graphical replay, not pixel visibility, live party input or passage.
"""
import argparse
import asyncio
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import struct
import tempfile
from unittest.mock import patch

from net import host, server
from qa import hub_destination as hub, wgl_checkpoint as wgl
from qa.grapple_script import ROOT, require
from qa.passenger_replay import Replay
from qa.private_live import check_join
from world.learn30_gate import compare, readbacks


SOURCE = ROOT/"buildlogs/evidence/learn30-gate-he8v9mib"
WORLD = SOURCE/"session-mln_wr1z.world.log"
PUZZLE = SOURCE/"host.puzzle.log"
WORLD_SHA = "552351e84fe9124303323003beb26d61f28abd243fff5625aea1c7f5a289c3cf"
PUZZLE_SHA = "df00d1348e4b425b750d5eae8b79f43569c1286a5d3c5f308f424a4a50be1740"
# Twenty seconds within the WGL Join Game budget, including ample load time
# before P2 fires. Keep the recorded wire numbers, even for the first pair.
FIRST, LAST = 3401, 4600
HIT, MOVED, KEY = 3922, 3940, 4137
SEATS = range(1, 5)


class GateReplay(Replay):
    level = "Learn_30"


def source_bytes():
    data = WORLD.read_bytes()
    require(sha256(data).hexdigest() == WORLD_SHA and
            sha256(PUZZLE.read_bytes()).hexdigest() == PUZZLE_SHA, "Changed r12 gate capture")
    return data


def recording():
    """Pin the reviewed journals, not the route summary or a reconstructed WORLD."""
    data = source_bytes()
    trace, = SOURCE.glob("*.trace")
    clock = hub.clocks([trace], 1, LAST, 0, hub.ONWARD)
    frames, cells = [], None
    packet = bytearray()
    with (SOURCE/"frames.jsonl").open() as receipts:
        for line in data.splitlines(keepends=True):
            kind, stamp, body = line.split(b" ", 2)
            tick = int(stamp)
            if tick < FIRST:
                if kind == b"WORLD":
                    next(receipts)
                continue
            require(tick == FIRST+len(frames) and clock[tick] == tick, "Wrong native replay clock")
            packet.extend(line)
            if kind == b"CELLS":
                cells = list(map(int, body.split()))
            if kind != b"WORLD":
                continue
            peer = json.loads(next(receipts))
            require(peer["tick"] == tick and peer["level"] == "learn_30" and peer["cells"] == cells
                    and peer["world_sha256"] == [sha256(line.rstrip()).hexdigest()]*4,
                    f"Missing four-peer gate pair at {tick}")
            frames.append(((clock[tick]-clock[FIRST])/60, bytes(packet)))
            packet.clear()
            cells = None
            if tick == LAST:
                break
    require(len(frames) == LAST-FIRST+1, "Short replay")
    return frames


def description():
    return dict(mode="native_wgl_replay", source=SOURCE.name, world_sha256=WORLD_SHA,
                level=GateReplay.level, first=FIRST, last=LAST, hz=60, observers=4,
                switch_tick=HIT, grille_motion_tick=MOVED, world_956_tick=KEY)


async def replay(work, folder, frames):
    loop = asyncio.get_running_loop()
    ready = loop.create_future()
    relay = asyncio.create_task(server.serve(work, 0, ready=ready.set_result, capacity=4,
                                             route=GateReplay(FIRST)))
    jobs = []
    clean = {k: v for k, v in os.environ.items()
             if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}

    def running():
        if relay.done():
            relay.result()
            raise RuntimeError("Gate relay stopped")
        require(all(job.poll() is None for job in jobs), "Observer exited during replay")

    try:
        port = await asyncio.wait_for(ready, 5)
        for i in SEATS:
            guest = work/str(i)
            env = dict(clean, OSO_MENU_TRACE=str(guest/"menu"), OSO_STOP=str(work/"stop"))
            jobs.append(wgl.launch(guest, port, env, False, GateReplay.level, 4))
        while True:
            running()
            presence = (work/"presence.txt").read_bytes().split()
            if presence and presence[0] == b"15":
                require(presence[1:] == [b"1", b"2", b"3", b"4"], "Recorded OWNERS unavailable")
                break
            await asyncio.sleep(.04)
        # As in the original host, pace to absolute 60 Hz deadlines. No
        # regenerated OWNERS, SAMPLES, switch state, cells or placements.
        with (work/"world.txt").open("ab", buffering=0) as out:
            start = loop.time()
            for offset, packet in frames:
                await asyncio.sleep(max(0, start+offset-loop.time()))
                running()
                out.write(packet)
        require(await server.drain_world(work, relay) == LAST, "Incomplete relay replay")
        # End the feed together, before staggered client exits can change
        # the roster epoch on a repeated render of the last snapshot.
        relay.cancel()
        await asyncio.gather(relay, return_exceptions=True)
        while any(job.poll() is None for job in jobs):
            await asyncio.sleep(.1)
        require(all(job.returncode == 0 for job in jobs), "WGL observer failed")
        (folder/"run.json").write_text(json.dumps(dict(port=port, **description()), indent=2))
    finally:
        relay.cancel()
        await asyncio.gather(relay, return_exceptions=True)
        for job in jobs:
            if job.poll() is None:
                await host.stop_engine(job, work/"stop")
        for i in SEATS:
            guest, saved = work/str(i), folder/str(i)
            saved.mkdir()
            for name in ("menu", "frames", "commit.log", "gl.log", "shot-*.bmp", "puzzle.log", "CELLS"):
                for path in guest.glob(name):
                    shutil.move(str(path), str(saved/path.name))


def graphical_join(guest, port, seat):
    check_join((guest/"menu").read_text(), port)
    commits = []
    for row in (guest/"commit.log").read_text().splitlines():
        kind, stamp, local, level, retry = row.split()
        tick = int(stamp)
        require(kind == "COMMIT" and int(local) == seat and level == GateReplay.level and retry == "0"
                and FIRST <= tick <= LAST and (not commits or tick > commits[-1]),
                "Wrong observer, level, clock or reconnect")
        commits.append(tick)
    require(commits and commits[0] < HIT and commits[-1] > KEY, "Commits do not span gate replay")
    image, = guest.glob("shot-*.bmp")
    flip = int(image.stem.split("-")[-1])
    data = image.read_bytes()
    require(len(data) > 54 and data[:2] == b"BM", "Missing WGL capture")
    width, height = struct.unpack_from("<ii", data, 18)
    require(width > 0 and height > 0 and len(data) == 54+4*width*height
            and len(set(data[54::97])) >= 16 and any(
                line.startswith(f"Frame {flip} context=") and line.endswith(f" dimensions={width}x{height}")
                for line in (guest/"gl.log").read_text().splitlines()), "Blank or unmatched WGL capture")
    with (guest/"frames").open() as stream:
        require(any(line.startswith(f"{flip} ") and " mode=9 lvl=Learn_30 " in line
                    and " actor.matrix=" in line for line in stream), "No Learn_30 gameplay at capture")


def shared_gate(host_rows, shared):
    """Count only distinct, same-tick active matrices validated by compare on every seat."""
    before, switched, travel, opened = [], [], [], []
    for tick in sorted(shared):
        row = host_rows[tick]
        require(int(row[14]) == (tick >= HIT) and int(row[17]) == (tick >= KEY),
                "Expected fresh switch 32 then World 956")
        if tick < HIT:
            before.append(tick)
        elif tick < KEY:
            switched.append(tick)
            if row[7] == "4":
                travel.append(tick)
        else:
            opened.append(tick)
    require(len(before) >= 10 and len(travel) >= 20 and len(opened) >= 10,
            "Insufficient shared closed, moving or keyed gate reads")
    require(HIT-before[-1] <= 15 and switched[0]-HIT <= 15 and KEY-travel[-1] <= 15
            and opened[0]-KEY <= 15, "Missing shared reads around switch or World 956 edge")
    heights = [float(host_rows[t][11]) for t in travel]
    rise = heights[-1]-heights[0]
    require(rise > 5 and all(b > a for a, b in zip(heights, heights[1:]))
            and float(host_rows[opened[0]][11])-float(host_rows[before[-1]][11]) > 7,
            "No sustained grille 31 lift")
    return dict(closed=len(before), switched_before_key=len(switched), moving=len(travel),
                keyed=len(opened), moving_rise=rise, switch_bracket=[before[-1], switched[0]],
                key_bracket=[travel[-1], opened[0]])


def verify(folder):
    source_bytes()
    plan = json.loads((folder/"run.json").read_text())
    port = plan.pop("port")
    require(plan == description() and 1 <= port <= 65535, "Wrong replay source or window")
    host_rows = readbacks(PUZZLE)
    shared = set(range(FIRST, LAST+1))
    seats = {}
    for i in SEATS:
        guest = folder/str(i)
        puzzle = guest/"puzzle.log"
        result = compare(WORLD, PUZZLE, puzzle, guest/"CELLS")
        seat = result["seat"]
        require(seat not in seats, "Duplicate observer seat")
        graphical_join(guest, port, seat)
        rows = readbacks(puzzle)
        require(list(rows) == sorted(rows) and FIRST <= min(rows) <= max(rows) <= LAST,
                "Observer outside replay clock")
        shared.intersection_update(t for t, row in rows.items()
                                   if int(row[6]) & int(host_rows[t][6]) & 4)
        seats[seat] = result
    return dict(**plan, seats=seats, shared=shared_gate(host_rows, shared))


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--verify", type=Path)
    mode.add_argument("--check-source", action="store_true")
    args = cli.parse_args()
    if args.check_source:
        print(json.dumps(dict(**description(), packets=len(recording())), indent=2))
        return
    folder = args.verify
    if args.record:
        require(os.name == "nt", "Recording requires Windows WGL clients")
        frames = recording()
        folder = Path(tempfile.mkdtemp(prefix="learn30-gate-view-", dir=SOURCE.parent))
        print("Evidence", folder, flush=True)
        # serve() otherwise inherits a caller's output directory for input audits.
        with tempfile.TemporaryDirectory(prefix="oso-gate-view-") as work, \
                patch.dict(os.environ, OSO_INPUT_AUDIT=""):
            asyncio.run(asyncio.wait_for(replay(Path(work), folder, frames), 135))
    result = json.dumps(verify(folder), indent=2, allow_nan=False)
    if args.record:
        (folder/"result.json").write_text(result)
    print(result)


if __name__ == "__main__":
    main()
