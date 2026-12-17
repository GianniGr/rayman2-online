"""Hidden Windows host with four independent diagnostic peers on loopback.

Run from the kit with python -B qa/controls_live.py [--level Water_10].
Requires a rebuilt host and game data. Does not launch graphical clients.
"""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import re
import subprocess as sp
import sys
import tempfile
import time
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from net.client import Client

IDLE = (0, 0, 0, 0)
DIRECTIONS = (1, 2, 4, 8)
PAUSE = 32768


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


class Frame(NamedTuple):
    tick: int
    xyz: tuple
    held: tuple
    yaw: tuple


def decode(tick, parts):
    """Client.receive already validates each wire record against net.protocol."""
    if not {"ACTIVE", "EXTRA", "KEYS", "STATE"}.issubset(parts):
        return None
    state, extra = parts["STATE"], parts["EXTRA"]
    if parts["ACTIVE"] != ["15"] or state[3] != "1" or extra[0] != "12":
        return None
    xyz = tuple(tuple(map(float, p)) for p in
                (state[:3], state[4:7], extra[1:4], extra[6:9]))
    keys = tuple(map(int, parts["KEYS"]))
    return Frame(tick, xyz, keys[:4], keys[4:8])


class Peer:
    def __init__(self, client, level):
        self.client = client
        self.level = level
        self.frames = {}
        self.pause_count = 0
        self.resumes = 0
        self.on_world = None

    async def receive(self):
        parts = {}
        current = None
        while True:
            fields = (await self.client.receive()).split()
            kind, tick = fields[0], int(fields[1])
            if kind == "PAUSE":
                if self.client.paused:
                    self.pause_count += 1
                else:
                    self.resumes += 1
                continue
            if self.client.level is not None:
                check(self.client.level.lower() == self.level.lower(), "Unexpected level change")
            if tick != current:
                current, parts = tick, {}
            if kind == "WORLD":
                frame = decode(tick, parts)
                if frame:
                    self.frames[tick] = frame
                    if self.on_world is not None:
                        self.on_world(tick,fields[2:])
                parts = {}
            else:
                parts[kind] = fields[2:]


def motion(samples, index):
    """Compare horizontal travel, excluding gravity and abrupt repositioning."""
    begin, end = samples[0], samples[-1]
    travel = [math.dist(a[:2], b[:2]) for a, b in zip(begin.xyz, end.xyz)]
    peak = max(math.dist(a.xyz[index], b.xyz[index]) for a, b in zip(samples, samples[1:]))
    moving_steps = sum(math.dist(a.xyz[index][:2], b.xyz[index][:2]) > .001
                       for a, b in zip(samples, samples[1:]))
    idle = max(d for i, d in enumerate(travel) if i != index)
    return dict(seat=index+1, mask=end.held[index], ticks=[begin.tick, end.tick],
                start=begin.xyz[index], end=end.xyz[index],
                yaw=[s.yaw[index] if s.yaw else None for s in (begin, end)],
                distance_xy=travel[index], max_idle_xy=idle, max_step=peak,
                moving_steps=moving_steps,
                moved=moving_steps >= 3 and travel[index] > max(0.05, 2*idle + 0.02)
                and peak < 2.0)


class Exercise:
    def __init__(self, host, peers):
        self.host = host
        self.peers = peers
        self.inputs = IDLE
        self.tasks = []

    async def send(self):
        while True:
            commands = self.inputs
            await asyncio.gather(*(peer.client.send_extended(mask)
                                   for peer, mask in zip(self.peers, commands)))
            await asyncio.sleep(.05)

    def alive(self):
        check(self.host.poll() is None, "Host exited before the controls check finished")
        for task in self.tasks:
            if task.done():
                task.result()
                raise RuntimeError("Unexpected end of diagnostic connection")

    def ticks(self, kind=b"WORLD"):
        return tuple(p.client.last.get(kind, 0) for p in self.peers)

    async def wait(self, predicate, reason, seconds):
        deadline = time.monotonic() + seconds
        while not predicate():
            self.alive()
            check(time.monotonic() < deadline, f"{reason}, ticks={self.ticks()}")
            await asyncio.sleep(.015)
        self.alive()

    async def hold(self, commands, count, seconds=5):
        """Require a continuous, identical window on all four sockets."""
        self.inputs = commands
        expected = tuple(0 if mask & PAUSE else mask for mask in commands)
        cursor = max(self.ticks())
        samples = []
        last_seen = None

        def enough():
            nonlocal cursor, last_seen
            while cursor < min(self.ticks()):
                cursor += 1
                group = [p.frames.get(cursor) for p in self.peers]
                if None in group:
                    samples.clear()
                    continue
                last_seen = group[0]
                check(all(s == last_seen for s in group), f"Peer divergence at tick {cursor}")
                if last_seen.held != expected:
                    samples.clear()
                    continue
                samples.append(last_seen)
                if len(samples) >= count:
                    return True
            return False

        try:
            await self.wait(enough, f"Missing aligned host masks {expected}", seconds)
        except RuntimeError as err:
            raise RuntimeError(f"{err}, last full frame={last_seen}") from err
        return samples

    async def pause_test(self):
        # Three pause votes must leave the fourth seat in control. Include
        # movement on the paused inputs to detect leaked button states.
        partial = (PAUSE | 1, PAUSE | 2, PAUSE | 4, 8)
        running = await self.hold(partial, 12)
        check(all(not p.client.paused and not p.pause_count for p in self.peers),
              "A partial vote paused the game")
        prior = [p.resumes for p in self.peers]
        self.inputs = (PAUSE,) * 4
        await self.wait(lambda: all(p.client.paused for p in self.peers),
                        "Missing unanimous PAUSE 1", 4)
        # Drain the last already-published frames, then insist on a quiet
        # simulation clock through another live relay heartbeat.
        await asyncio.sleep(.35)
        frozen = self.ticks()
        check(len(set(frozen)) == 1 and frozen == self.ticks(b"STATE"),
              f"Unaligned freeze at ticks {frozen}")
        started = time.monotonic()
        await self.wait(lambda: all(p.pause_count >= 2 for p in self.peers)
                        and time.monotonic() - started >= 1.0, "No pause heartbeat", 5)
        check(frozen == self.ticks() == self.ticks(b"STATE") and
              all(p.client.paused and p.resumes == n for p, n in zip(self.peers, prior)),
              "Simulation advanced or resumed during unanimous pause")
        elapsed = time.monotonic() - started
        self.inputs = IDLE
        await self.wait(lambda: all(not p.client.paused and p.resumes > n
                                    for p, n in zip(self.peers, prior)),
                        "Missing PAUSE 0 on resume", 4)
        resumed = await self.hold(IDLE, 18)
        check(resumed[0].tick > frozen[0], "Host did not advance after resume")
        return dict(partial_ticks=[running[0].tick, running[-1].tick],
                    frozen_tick=frozen[0], observed_seconds=round(elapsed, 3),
                    resumed_tick=resumed[-1].tick)

    async def run(self):
        self.tasks = [asyncio.create_task(p.receive()) for p in self.peers]
        self.tasks.append(asyncio.create_task(self.send()))
        try:
            await self.hold(IDLE, 90, 45)
            result = []
            for index in range(4):
                attempts = []
                # A wall can block the first direction at the spawn point.
                # Measure the other axes independently before declaring failure.
                for offset in range(4):
                    await self.hold(IDLE, 24)
                    mask = DIRECTIONS[(index + offset) % 4]
                    commands = tuple(mask if seat == index else 0 for seat in range(4))
                    trial = motion(await self.hold(commands, 24), index)
                    attempts.append(trial)
                    if trial["moved"]:
                        break
                check(trial["moved"], f"No independent movement for seat {index+1}: {attempts}")
                result.append(trial)
            simultaneous = await self.hold(DIRECTIONS, 12)
            pause = await self.pause_test()
            # Cross more than eight 64-frame segments while all four peers
            # consume the same snapshot stream in persistent mode.
            rollover = await self.hold(IDLE, 520, 20)
            check(rollover[-1].tick - rollover[0].tick == 519, "Missing ring segment")
            return dict(level=self.peers[0].level, motion=result, pause=pause,
                        continuous_window=[rollover[0].tick,rollover[-1].tick],
                        simultaneous_masks=simultaneous[-1].held,
                        simultaneous_ticks=[simultaneous[0].tick, simultaneous[-1].tick])
        finally:
            for task in self.tasks:
                task.cancel()
            await asyncio.gather(*self.tasks, return_exceptions=True)


async def main(folder, level):
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    stop, log = folder / "stop", folder / "host.log"
    peers = []
    with log.open("wb") as stream:
        host = sp.Popen([sys.executable, "-B", "net/host.py", "--bind", "127.0.0.1",
                         "--port", "0", "--players", "4", "--capacity", "4",
                         "--level", level, "--persistent", "--pause-budget", "15",
                         "--stop-file", str(stop)], cwd=ROOT, env=env, stdin=sp.DEVNULL,
                        stdout=stream, stderr=sp.STDOUT, creationflags=sp.CREATE_NO_WINDOW)

    async def exercise():
        while True:
            check(host.poll() is None, "Host exited before READY")
            ready = re.search(rb"^READY (\d+)\r?$", log.read_bytes(), re.M)
            if ready:
                break
            await asyncio.sleep(.05)
        for _ in range(4):
            client = await Client.connect("127.0.0.1:%d" % int(ready[1]))
            peers.append(Peer(client, level))
            client.writer.write(b"ACTIVE\nEXTRA\nKEYS\nPAUSE\n")
            await client.writer.drain()
        peers.sort(key=lambda p: p.client.slot)
        check([p.client.slot for p in peers] == [1, 2, 3, 4], "Wrong seat assignments")
        return await Exercise(host, peers).run()

    try:
        try:
            result = await asyncio.wait_for(exercise(), 105)
        finally:
            stop.touch()
            for peer in peers:
                peer.client.writer.close()
            deadline = time.monotonic() + 25
            while host.poll() is None and time.monotonic() < deadline:
                await asyncio.sleep(.1)
            if host.poll() is None:
                sp.run(["taskkill.exe", "/PID", str(host.pid), "/T", "/F"],
                       creationflags=sp.CREATE_NO_WINDOW, timeout=6, check=False)
                host.wait(timeout=3)
                raise RuntimeError("Host exceeded the clean shutdown deadline")
        check(host.returncode == 0, f"Host exit code {host.returncode}")
    except Exception:
        print(log.read_text(errors="replace")[-2000:], file=sys.stderr, flush=True)
        raise
    print("PASS controls", json.dumps(result, sort_keys=True, allow_nan=False), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--level", default="Morb_00", help="Installed map with room to move")
    args = parser.parse_args()
    check(os.name == "nt", "Windows native build required")
    with tempfile.TemporaryDirectory(prefix="oso-controls-") as directory:
        asyncio.run(main(Path(directory), args.level))
