"""Four private peers through an unskipped Bast_09 exit and Bast_10 handoff.

Run with python -B -m qa.bast_transfer_live on the native Windows kit.
The transfer, saved visit and controls are assertions. The distances between
P1 and the guests during the scripted entrance are separate observations.
Add --follow to test returning to P1's original landing using normal inputs.
"""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import tempfile
from unittest.mock import patch

from .controls_live import Client, DIRECTIONS, IDLE, Peer, ROOT, check, decode, motion
from .story_live import Party
from abilities.early_route import CompassGuest
from net import host


class Observer(Peer):
    async def receive(self):
        self.samples = {}
        current, parts = None, {}
        while True:
            kind, step, *fields = (await self.client.receive()).split()
            tick = int(step)
            if tick != current:
                current, parts = tick, {}
            if kind != "WORLD":
                parts[kind] = fields
                continue
            frame = decode(tick, parts)
            check(frame and "SCENE" in parts, f"Incomplete roster or scene at {tick}")
            level, scene = self.client.level.lower(), int(parts["SCENE"][0])
            self.samples[tick] = (level, scene, frame)
            if level == "bast_10" and not scene:
                self.frames[tick] = frame


class Follower(CompassGuest):
    """Aim the guest's forward key using the negotiated camera heading."""
    heading = 1

    async def send_extended(self, mask):
        if not self.fixed:
            return await super().send_extended(mask)
        self.seq += 1
        tick = self.last[b"WORLD"]
        row = f"INPUTT {self.seq} {mask} {tick} {self.heading}\n"
        self.writer.write(row.encode("ascii"))
        await self.writer.drain()


async def descend(party, entry, folder):
    # P1 can move after a teammate approaches. Keep the original destination.
    samples = party.peers[0].samples
    target = samples[entry + 530][2].xyz[0]
    path = [samples[entry + n][2].xyz[0] for n in range(30, 531, 10)]
    for peer in party.peers[1:]:
        peer.client.fix_axis()
    await party.hold(IDLE, 15)
    start = min(party.ticks())
    while min(party.ticks()) < start + 740:
        tick = min(party.ticks())
        frame = samples[tick][2]
        age = tick - start
        if all(math.dist(p, target) < 3 for p in frame.xyz[1:]):
            break
        buttons = [0]
        for i, p in enumerate(frame.xyz[1:], 1):
            nearest = min(range(len(path)), key=lambda k: math.dist(path[k][:2], p[:2]))
            # P2 walks the recorded path. P3 adds jumps. P4 heads straight there.
            goal = target
            if i != 3:
                goal = next((q for q in path[nearest:] if math.dist(p[:2], q[:2]) > 3), target)
            angle = math.atan2(p[1] - goal[1], p[0] - goal[0])
            party.peers[i].client.heading = round(angle * 65536 / math.tau) % 65536 + 1
            jump = (i == 2 and 54 <= age % 80 <= 72) or (i == 3 and 36 <= age % 84 <= 57)
            buttons.append(0 if math.dist(p[:2], target[:2]) < 1.6 else 17 if jump else 1)
        party.inputs = tuple(buttons)
        await party.wait(lambda: min(party.ticks()) >= tick + 5, "Stalled descent", 8)
    await party.hold(IDLE, 55)
    end = min(party.ticks()) - 1
    track = dict(entry=entry, start=start, end=end,
                 frames=[samples[t][2] for t in range(entry, end + 1)])
    (folder/"route.json").write_text(json.dumps(track, allow_nan=False))


def audit_descent(folder, destination):
    """Match global peer ticks to native controls and ground flags before each step."""
    data = json.loads((folder/"route.json").read_text())
    check([f[0] for f in data["frames"]] == list(range(data["entry"], data["end"] + 1)),
          "Incomplete or out-of-order route")
    frames = data["frames"][data["start"] - data["entry"]:]
    target = data["frames"][530][1][0]
    check(all(not f[2][0] for f in frames), "P1 received movement input")
    native = {}
    with destination.with_suffix(".movement.log").open() as stream:
        for line in stream:
            row = line.split()
            check(row[0] == "MOVE1" and row[4].lower() == "bast_10", "Wrong native map")
            key = int(row[1]) + data["entry"] - 1, int(row[2])
            check(key not in native, "Repeated native movement step")
            native[key] = (*[int(row[n]) for n in (3, 5, 7, 9)], list(map(float, row[11:14])))
    life = destination.with_suffix(".life.log").read_text().splitlines()
    check(any(line.startswith("LIFE ") for line in life), "No native life records")
    check(not any(r[0] in ("DEATH", "WIPE") or r[0] == "LIFE" and int(r[2])
                  for r in map(str.split, life) if r), "Death or wipe during descent")
    guests = []
    for i in range(1, 4):
        seat = i + 1
        samples = [native[f[0], seat] for f in frames]
        check(len({s[0] for s in samples}) == 1 and
              all(s[1] == s[2] == f[2][i] for s, f in zip(samples, frames)),
              f"P{seat} changed identity or lost input")
        # MOVE1 is captured before physics, so positions are one wire tick behind.
        check(all(s[4] == prior[1][i] for s, prior in zip(samples[1:], frames)),
              f"P{seat} native position disagreed with the peer stream")
        initial = math.dist(frames[0][1][i], target)
        masks = sorted({s[2] for s in samples})
        if initial > 3:
            check(1 in masks and set(masks) <= ({0, 1} if i == 1 else {0, 1, 17}),
                  f"Unexpected P{seat} commands")
        peak = max(math.dist(a[1][i], b[1][i]) for a, b in zip(frames, frames[1:]))
        distance = math.dist(frames[-1][1][i], target)
        check(peak < 1.5 and all(s[3] == 1 for s in samples[-12:]) and distance < 3,
              f"P{seat} failed grounded arrival, distance {distance}, peak {peak}")
        guests.append(dict(seat=seat, initial=initial, final=distance, peak_step=peak, masks=masks))
    return dict(target=target, start=data["start"], end=data["end"], guests=guests)


async def play(party, args, folder, follow):
    await party.wait(lambda: args.port, "No listener", 20)
    for seat in range(1, 5):
        kind = Follower if follow and seat > 1 else Client
        client = await kind.connect(f"127.0.0.1:{args.port}", claim=True)
        peer = Observer(client, None)
        party.peers.append(peer)
        check(client.slot == seat, f"Unexpected slot for P{seat}")
        client.writer.write(b"ACTIVE\nSCENES\nEXTRA\nKEYS\n")
        await client.writer.drain()
        party.tasks.append(asyncio.create_task(peer.receive()))
    party.tasks.append(asyncio.create_task(party.send()))
    await party.wait(lambda: all(p.frames for p in party.peers), "No Bast_10 play", 150)
    first = party.peers[0].samples
    entry = next(t for t, (level, _, _) in first.items() if level == "bast_10")
    # Allow for the native entry controller even if no cinematic is active.
    await party.wait(lambda: min(party.ticks()) >= entry + 530, "Stalled entry", 50)
    positions = []
    for offset in (0, 60, 120, 240, 360, 480, 530):
        frame = first[entry + offset][2]
        check(frame.held == IDLE, f"Unexpected input at {frame.tick}")
        positions.append(dict(tick=frame.tick, xyz=frame.xyz,
                              distance_to_host=[math.dist(frame.xyz[0], p) for p in frame.xyz[1:]]))
    print("Settled entry", positions[-1], flush=True)
    if follow:
        await descend(party, entry, folder)
    moves = [] if follow else await independent_moves(party)
    last = min(max(p.samples) for p in party.peers)
    for tick in range(1, last + 1):
        check(tick in first and all(p.samples.get(tick) == first[tick] for p in party.peers),
              f"Missing or divergent peer frame {tick}")
        level, scene, frame = first[tick]
        check(level == ("bast_09" if tick < entry else "bast_10"), f"Wrong map {tick}")
        if tick < entry:
            check(scene == first[1][1] and scene and frame.held == IDLE, f"Lost movie {tick}")
        else:
            check(scene != first[1][1], f"Stale scene at {tick}")
    return dict(entry_tick=entry, shared_ticks=last, entry_positions=positions, moves=moves)


async def independent_moves(party):
    moves = []
    for index in (1, 3, 0, 2):
        for offset in range(4):
            await party.hold(IDLE, 24)
            mask = DIRECTIONS[(index + offset) % 4]
            command = tuple(mask if i == index else 0 for i in range(4))
            trial = motion(await party.hold(command, 24), index)
            if trial["moved"]:
                print("Independent move", trial, flush=True)
                moves.append(trial)
                break
        else:
            raise RuntimeError(f"No independent movement on P{index + 1}")
    await party.hold(IDLE, 12)
    return moves


async def exercise(folder, follow=False):
    with tempfile.TemporaryDirectory(prefix="bast-party-") as work:
        save, stop = Path(work)/"party.json", Path(work)/"stop"
        args = host.parse_args(["--story", "--level", "Bast_09", "--players", "4",
                                "--bind", "127.0.0.1", "--port", "0", "--campaign", str(save),
                                "--trace-dir", str(folder), "--stop-file", str(stop)])
        engine = asyncio.create_task(host.run(args))
        party = Party(engine, [])
        try:
            result = await play(party, args, folder, follow)
        finally:
            stop.touch()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks, return_exceptions=True)
            await asyncio.gather(*(p.client.close() for p in party.peers), return_exceptions=True)
            await engine
        source, destination = sorted(folder.glob("*.trace"))
        boundary = str(result["entry_tick"] - 1)
        check(any(line.lower().split()[:4] == ["boundary", boundary, "exit", "bast_10"]
                  for line in source.read_text().splitlines()), "No native Bast_10 exit")
        check(destination.read_text().lower().split()[:3] == ["visit", "1", "bast_10"],
              "Missing native destination")
        with host.campaign_writer(save):
            resumed = host.Campaign(save, ["Bast_09", "Bast_10"], "Bast_09")
            check((resumed.revision, resumed.level, resumed.previous) == (2, "Bast_10", "Bast_09"),
                  "Save did not reopen at Bast_10")
            result.update(saved_level=resumed.level, revision=resumed.revision)
        if follow:
            result["descent"] = audit_descent(folder, destination)
            print("Descent", result["descent"], flush=True)
        (folder/"transfer.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print("PASS Bast_09 to Bast_10 transfer, save and", "landing" if follow else "controls",
              result["entry_tick"], result["shared_ticks"], flush=True)
        print("Guest distances from P1 before commands",
              result["entry_positions"][-1]["distance_to_host"], flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--follow", action="store_true", help="Drive the guests down to P1's landing")
    options = cli.parse_args()
    root = ROOT/"buildlogs"/"evidence"
    root.mkdir(exist_ok=True, parents=True)
    evidence = Path(tempfile.mkdtemp(prefix="bast-transfer-", dir=root))
    print("Bast evidence", evidence, flush=True)
    clean = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    with patch.dict(os.environ, clean, clear=True):
        asyncio.run(exercise(evidence, options.follow))
