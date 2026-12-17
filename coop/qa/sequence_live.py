"""Repeated scene and return-to-play probe on a private native Water_10 host.

The temporary rules turn an observed recurring actor edge into a diagnostic
scene. They exercise game and relay behavior, without labeling an actual
campaign cinematic or changing any installed event table.
"""
import asyncio
import json
import math
import os
from pathlib import Path
import tempfile

if __package__:
    from .controls_live import Client, DIRECTIONS, IDLE, Peer, ROOT, check, motion
    from .intro_live import Intro, run_private
    from .sparse_live import decode
else:
    from controls_live import Client, DIRECTIONS, IDLE, Peer, ROOT, check, motion
    from intro_live import Intro, run_private
    from sparse_live import decode


LEVEL = "Water_10"
# Recorded in intro-Water_10-psbx5lk7 at ticks 257 and 289. The reverse
# edge at tick 1 is harmless because no corresponding scene is open yet.
RULES = ("Water_10 80 27 38 0 21 20 SCENE 1\n"
         "Water_10 80 27 38 0 20 21 END_SCENE 1\n")


class Viewer(Peer):
    def __init__(self, client):
        super().__init__(client, LEVEL)
        self.samples = {}

    async def receive(self):
        tick, parts = None, {}
        while True:
            row = (await self.client.receive()).split()
            check(self.client.level == LEVEL, "Unexpected level boundary")
            kind, current = row[0], int(row[1])
            if tick != current:
                tick, parts = current, {}
            if kind != "WORLD":
                parts[kind] = row[2:]
                continue
            sample = decode(tick, parts, row)
            if sample and "SCENE" in parts:
                scene = int(parts["SCENE"][0])
                self.samples[tick] = (scene, sample.active, sample.motion)
                # Exercise.hold only consumes complete, shared play frames.
                if not scene and sample.active & (1 << (self.client.slot-1)):
                    self.frames[tick] = sample.motion


class Sequence(Intro):
    async def join(self):
        client = await Client.connect(self.address, claim=True)
        peer = Viewer(client)
        self.peers.append(peer)
        check(client.slot == len(self.peers), f"Unexpected slot P{client.slot}")
        client.writer.write(b"ACTIVE\nEXTRA\nKEYS\nSCENES\n")
        await client.writer.drain()
        self.tasks.append(asyncio.create_task(peer.receive()))

    async def move(self, slot, phase):
        index = slot - 1
        for offset in range(4):
            await self.hold(IDLE, 24)
            # Reverse the first direction on the return trial, so each
            # player stays close to the observed safe starting area.
            direction = DIRECTIONS[((index + offset) % 4) ^ int(phase == "after")]
            commands = tuple(direction if i == index else 0 for i in range(4))
            samples = await self.hold(commands, 16, 8)
            trial = motion(samples, index)
            trial["phase"] = phase
            self.report["motion"].append(trial)
            if trial["moved"]:
                print(phase, f"P{slot}", trial["ticks"], trial["distance_xy"], flush=True)
                return
        raise RuntimeError(f"No independent P{slot} movement {phase}")

    async def join_in_scene(self):
        await self.hold(IDLE, 26)
        cursor = max(self.ticks())
        first = self.peers[0].samples
        opened = None

        def starts():
            nonlocal cursor, opened
            while cursor < min(self.ticks()):
                cursor += 1
                if cursor not in first or cursor-1 not in first:
                    continue
                token = first[cursor][0]
                if token and not first[cursor-1][0]:
                    opened = dict(start=cursor, token=token, join=len(self.peers)+1)
                    return True
            return False

        await self.wait(starts, "No later scene transition", 30)
        self.report["scenes"].append(opened)
        await self.join()
        token, start, slot = opened["token"], opened["start"], opened["join"]
        end = None

        def finished():
            nonlocal cursor, end
            while cursor < min(self.ticks()):
                cursor += 1
                check(cursor in first, "P1 missed a scene snapshot")
                if first[cursor][0] != token:
                    check(not first[cursor][0], "Scene changed without a release")
                    end = cursor
                    return True
            return False

        await self.wait(finished, "Scene never released", 10)
        await self.wait(lambda: min(self.ticks()) > end+5, "No resumed play", 5)
        opened["end"] = end
        full = (1 << slot)-1
        late = self.peers[-1].samples
        aligned = next((t for t in range(start,end) if t in late and late[t][1] == full), None)
        opened["joined"] = aligned
        check(aligned and end-aligned >= 6, f"Late P{slot} missed scene {token}")
        for t in range(start-1,end+6):
            group = self.peers if t >= aligned else self.peers[:-1]
            row = first.get(t)
            check(row and all(p.samples.get(t) == row for p in group),
                  f"Scene, roster or position divergence at {t}")
            scene, active, frame = row
            check(scene == (token if start <= t < end else 0) and frame.held == IDLE,
                  f"Unclean scene boundary at {t}")
            check(active == (full if t >= aligned else full >> 1), f"Incorrect active mask at {t}")
        drift = []
        for i in range(slot-1):
            origin = first[start-1][2].xyz[i]
            peak = max(math.dist(origin,first[t][2].xyz[i]) for t in range(start,end+6))
            drift.append(peak)
        opened["max_drift"] = drift
        check(max(drift) < .25, f"Previously mobile player shifted during scene {opened}")
        print("SCENE", opened, flush=True)

    async def play(self, address, report):
        self.address, self.report = address, report
        self.tasks.append(asyncio.create_task(self.send()))
        await self.join()
        await self.wait(lambda: min(self.ticks()) >= 220, "Opening did not complete", 45)
        await self.join()
        for slot in (1,2):
            await self.move(slot, "before")
        await self.join_in_scene()
        await self.move(3, "between")
        await self.join_in_scene()
        for slot in (4,1,2,3):
            await self.move(slot, "after")
        await self.hold(IDLE, 12)


def audit(folder, report):
    trace, = folder.glob("*.trace")
    world, = folder.glob("*.world.log")
    edges, events = set(), set()
    for fields in map(str.split, trace.read_text().splitlines()):
        if fields[0] == "EDGE":
            edges.add((int(fields[1]), " ".join(fields[2:])))
        if fields[0] == "APPLIED":
            events.add((int(fields[1]), fields[2], int(fields[3]), int(fields[4])))
    scenes, owners, life, keys = {}, {}, {}, {}
    channels = dict(SCENE=scenes, OWNERS=owners, LIFE=life, KEYS=keys)
    with world.open() as stream:
        for line in stream:
            kind, tick, *values = line.split()
            if kind in channels:
                channels[kind][int(tick)] = list(map(int,values))
    selected = report["scenes"]
    check(len(selected) == 2 and selected[0]["token"] != selected[1]["token"],
          "Expected two distinct scene occurrences")
    for item in selected:
        token = item["token"]
        for t, name, rule in zip((item["start"],item["end"]), ("SCENE","END_SCENE"), RULES.splitlines()):
            check((t,rule.rsplit(" ",2)[0]) in edges and (t,name,1,token) in events,
                  f"Missing native edge and {name} for token {token} at {t}")
        check(all(scenes[t] == [token] and keys[t][:4] == list(IDLE)
                  for t in range(item["start"],item["end"])) and scenes[item["end"]] == [0],
              f"Unmatched host scene {token}")
    first, last = report["motion"][0]["ticks"][0], report["motion"][-1]["ticks"][1]
    final = owners[last]
    check(0 not in final and len(set(final)) == 4, "Missing final owners")
    for t in range(first,last+1):
        count = 2 + sum(item["joined"] <= t for item in selected)
        check(not life[t][0] and owners[t] == final[:count] + [0]*(4-count),
              f"Unexpected death or changed ownership at {t}")
    for row in report["motion"]:
        commands = [0]*4
        commands[row["seat"]-1] = row["mask"]
        a,b = row["ticks"]
        check(all(not scenes[t][0] and keys[t][:4] == commands for t in range(a,b+1)),
              f"Unconfirmed gameplay input at {a}-{b}")


async def main():
    root = ROOT / "buildlogs/evidence"
    root.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="sequence-", dir=root))
    print("Sequence evidence", folder, flush=True)
    report = dict(passed=False, rules=RULES.splitlines(), motion=[], scenes=[])
    try:
        await run_private(folder, LEVEL, Sequence, report, 6000, 110, RULES)
        audit(folder, report)
        report["passed"] = True
        print("PASS two mid-level scenes and four mobile seats", flush=True)
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        (folder/"sequence.json").write_text(json.dumps(report, indent=2, allow_nan=False))


if __name__ == "__main__":
    check(os.name == "nt", "Windows native host required")
    asyncio.run(main())
