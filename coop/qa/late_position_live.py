"""Join P2 after P1 leaves the Water_10 start, then move P2 independently.

python -B qa/late_position_live.py --mode airborne
python -B qa/late_position_live.py --mode walking
python -B qa/late_position_live.py --mode settled

One private loopback host, two diagnostic clients and normal pad inputs.
No checkpoint, teleport or forced actor state. Each attempt keeps its own logs.
"""
import argparse
import asyncio
import hashlib
import json
import math
from pathlib import Path
import tempfile

if __package__:
    from .controls_live import Client, Frame, IDLE, ROOT, check
    from .intro_live import Intro, run_private
    from .projectile_heading import records
else:
    from controls_live import Client, Frame, IDLE, ROOT, check
    from intro_live import Intro, run_private
    from projectile_heading import records


class PositionPeer:
    """A two-seat host omits EXTRA and reports a placeholder for absent P2."""
    def __init__(self, client):
        self.client = client
        self.frames = {}

    async def receive(self):
        current, parts = None, {}
        while True:
            kind, tick, *values = (await self.client.receive()).split()
            check(self.client.level == "Water_10", "Unexpected map")
            t = int(tick)
            if t != current:
                current, parts = t, {}
            parts[kind] = values
            if kind != "WORLD" or not {"ACTIVE", "KEYS", "STATE"}.issubset(parts):
                continue
            active = int(parts["ACTIVE"][0])
            state = parts["STATE"]
            if active not in (1, 3) or state[3] != "1":
                continue
            positions = (xyz(state[:3]),)
            if active == 3:
                positions += (xyz(state[4:7]),)
            keys = tuple(map(int, parts["KEYS"]))
            self.frames[t] = Frame(t, positions, keys[:4], keys[4:8])


class LatePosition(Intro):
    async def join(self, slot):
        client = await Client.connect(self.address)
        peer = PositionPeer(client)
        self.peers.append(peer)
        check(client.slot == slot, f"Unexpected P{slot} allocation")
        client.writer.write(b"ACTIVE\nKEYS\n")
        await client.writer.drain()
        self.tasks.append(asyncio.create_task(peer.receive()))

    async def window(self, name, commands=IDLE, count=18, seconds=6):
        rows = await self.hold(commands, count, seconds)
        self.report["windows"].append(dict(name=name, ticks=[rows[0].tick, rows[-1].tick]))
        return rows

    async def play(self, address, report):
        self.address, self.report = address, report
        self.tasks.append(asyncio.create_task(self.send()))
        await self.join(1)
        intro = await self.window("opening", count=245, seconds=50)
        report["start"] = intro[-1].tick
        await self.window("walk inland", (1, 0, 0, 0), count=65)
        if report["mode"] != "walking":
            rest = await self.window("stand", count=22)
            report["stand"] = rest[-1].tick
        if report["mode"] == "airborne":
            await self.window("jump", (16, 0, 0, 0), count=12)
        await self.join(2)
        if report["mode"] == "walking":
            await self.window("keep walking", (1, 0, 0, 0), count=6)
        await self.window("idle guest", count=100 if report["mode"] == "airborne" else 30)
        move = await self.window("P2 left", (0, 4, 0, 0), count=22)
        rest = await self.window("release", count=24)
        report.update(move=move[0].tick, end=rest[-1].tick)
        primary, guest = (p.frames for p in self.peers)
        joined = next(t for t, s in primary.items() if len(s.xyz) == 2)
        report.update(joined=joined, first_pose=primary[joined].xyz)
        for t in range(joined, report["end"] + 1):
            sample = primary.get(t)
            check(sample and len(sample.xyz) == 2 and guest.get(t) == sample,
                  f"Missing or divergent peer sample at tick {t}")
        report["common"] = report["end"] - joined + 1


def xyz(values):
    point = tuple(map(float, values))
    check(len(point) == 3 and all(map(math.isfinite, point)), "Invalid actor coordinates")
    return point


def audit(folder, report):
    """Compare the first guest motion to P1 before activation, never absent P2's placeholder."""
    start, join, move, end = (report[k] for k in ("start", "joined", "move", "end"))
    check(start + 60 < join and join + 12 < move and move + 22 <= end, "Incomplete late-join route")
    frames = {}
    channels = {"STATE", "KEYS", "OWNERS", "LIFE", "SCENE", "WORLD"}
    for kind, tick, *values in records(folder, "*.world.log"):
        t = int(tick)
        if kind in channels and start <= t <= end:
            frame = frames.setdefault(t, {})
            check(kind not in frame, f"Duplicate {kind} at tick {t}")
            frame[kind] = values
    check(all(frames.get(t, {}).keys() == channels for t in range(start, end + 1)),
          "Incomplete world recording")
    owners = frames[join]["OWNERS"]
    check(len(set(owners[:2])) == 2 and "0" not in owners[:2] and owners[2:] == ["0","0"],
          "Expected two distinct leases")
    for t, frame in frames.items():
        expected = owners if t >= join else [owners[0], "0", "0", "0"]
        check(frame["OWNERS"] == expected, f"Unexpected lease change at {t}")
        check(frame["SCENE"] == ["0"] and int(frame["LIFE"][0]) == 0 and
              frame["STATE"][3] == "1" and all(int(v)>0 for v in frame["WORLD"][:2 if t>=join else 1]),
              f"Scene, death or absent pose at {t}")

    def host(t):
        return xyz(frames[t]["STATE"][:3])

    def guest(t):
        return xyz(frames[t]["STATE"][4:7])

    mode = report["mode"]
    previous = host(join - 1)
    target = previous
    if mode != "walking":
        stand = report["stand"]
        target = host(stand)
        check(stand < join and all(math.dist(host(t), target) < .01 for t in range(stand-11, stand+1)),
              "Missing stable P1 stand before join")
    if mode == "airborne":
        check(previous[2] - target[2] > 1 and math.dist(previous[:2], target[:2]) < .1 and
              any(int(frames[t]["KEYS"][0]) & 16 for t in range(stand, join)),
              "P2 missed P1's vertical jump")
    elif mode == "walking":
        check(math.dist(host(join), previous) > .05 and frames[join]["KEYS"][0] == "1",
              "P1 stopped before P2 joined")
    else:
        check(math.dist(previous, target) < .01, "P1 moved before the settled join")
    walked = math.dist(host(start)[:2], target[:2])
    check(walked > 6, "P1 did not walk away from the opening")
    check(len(report["first_pose"]) == 2 and
          all(math.dist(xyz(p), q) < .01 for p, q in zip(report["first_pose"], (host(join), guest(join)))),
          "First peer positions disagree with native STATE")

    moves = [r for r in records(folder, "*.movement.log") if r[:1] == ["MOVE1"] and r[2] == "2"]
    check(moves and moves[0][1:5] == [str(join), "2", owners[1], "Water_10"],
          "First guest movement does not match the joining lease")
    initial = xyz(moves[0][-3:])
    error = math.dist(initial, target)
    report.update(host_travel=walked, host_previous=previous, expected=target,
                  initial=initial, error_distance=error, lease=int(owners[1]))
    check(error < .01, f"P2 joined {error:.3f} units from the expected ground position")
    check(math.dist(guest(join), target) < .01, "First guest STATE disagrees with placement")
    check(all(math.dist(guest(t), target) < .05 for t in range(join, move)),
          "Idle P2 drifted from the join position")
    check(all(r[1:5] == [str(t), "2", owners[1], "Water_10"] and r[9] == "1"
              for t,r in enumerate(moves[:12], join)) and len(moves) >= 12,
          "P2 did not stay grounded for the first 12 ticks")
    places = [r for r in records(folder, "*.life.log") if r[0] == "JOINPLACE" and r[2] == "2"]
    if places or report.get("require_marker"):
        kind = "FLOOR" if mode == "airborne" else "CURRENT"
        check(len(places) == 1 and places[0][1:5] == [str(join), "2", owners[1], kind]
              and math.dist(xyz(places[0][5:]), target) < .01, "Missing or inconsistent JOINPLACE")
        report["placement"] = kind
    travel = math.dist(guest(end)[:2], guest(move-1)[:2])
    check(travel > .75 and math.dist(host(end), host(move-1)) < .1 and
          all(frames[t]["KEYS"][:2] == ["0","4"] for t in range(move, move+22)),
          "P2 did not move independently after joining")
    report["guest_travel"] = travel


async def probe(mode, require_marker=False):
    root = ROOT / "buildlogs" / "evidence"
    root.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="late-position-", dir=root))
    print("Late position evidence", folder, flush=True)
    binary = ROOT / "patched/build/Release/Rayman2.exe"
    report = dict(level="Water_10", capacity=2, mode=mode, windows=[], passed=False, require_marker=require_marker,
                  sha256=hashlib.sha256(binary.read_bytes()).hexdigest())
    try:
        await run_private(folder, "Water_10", LatePosition, report, 1150, 80, capacity=2)
        check(hashlib.sha256(binary.read_bytes()).hexdigest() == report["sha256"],
              "Build changed during the late-join test")
        audit(folder, report)
        report["passed"] = True
        print("PASS", mode, "join", report["joined"], "distance", report["error_distance"])
    except Exception as error:
        report["error"] = str(error)
        print("FAIL", mode, str(error), flush=True)
    finally:
        (folder/"late-position.json").write_text(json.dumps(report, indent=2, allow_nan=False))
    return report["passed"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("settled", "walking", "airborne"), default="settled")
    parser.add_argument("--require-marker", action="store_true", help="Require a native JOINPLACE record")
    args = parser.parse_args()
    raise SystemExit(0 if asyncio.run(probe(args.mode, args.require_marker)) else 1)
