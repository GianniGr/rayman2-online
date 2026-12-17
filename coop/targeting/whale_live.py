"""Two loopback seats on Whale_10. P2 swims after the opening while P1 stays idle."""
from argparse import ArgumentParser
import asyncio
from collections import Counter
import json
import math
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from qa.enemy_sync import target_choice
from qa.p2_combat_live import Client, ROOT, host, receive
from qa.grapple_script import require


async def keep_idle(peer):
    while True:
        await peer.send_extended(0)
        await asyncio.sleep(.035)


async def swim(folder, logs, at_start):
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=2 if at_start else 1, capacity=2,
                           campaign=folder / "campaign.json", level="Whale_10",
                           trace_dir=logs, frames=1100, persistent=True, pause_budget=0,
                           record_world=True)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(folder, args, closed))
    peers, tasks, streams = [], [], [{}, {}]
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before connection")
            await asyncio.sleep(.02)
        for i in range(2):
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == i + 1, "Unexpected seat")
            peer.writer.write(b"ACTIVE\nKEYS\nDETAILS\n")
            await peer.writer.drain()
            if not i and not at_start:
                heartbeat = asyncio.create_task(keep_idle(peer))
                try:
                    while int((await peer.receive()).split()[1]) < 20:
                        pass
                finally:
                    heartbeat.cancel()
                    await asyncio.gather(heartbeat, return_exceptions=True)
            tasks.append(asyncio.create_task(receive(
                peer, streams[i], ("20", "piranha", "MIC_PiranhaGobe"),
                active=3, include_primary=True, party_hp=True)))
        while not server.done():
            t = next(reversed(streams[1]), 0)
            mask = 1 if 488 <= t < 696 else 9 if 696 <= t < 726 else 0
            try:
                await asyncio.gather(peers[0].send_extended(0), peers[1].send_extended(mask))
            except ConnectionError:
                break
            await asyncio.sleep(.04)
        await server
    finally:
        closed.set()
        if not server.done():
            server.cancel()
        for task in tasks:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)
        (logs / "peers.json").write_text(json.dumps(streams))


def audit(folder, swim_only=False):
    """Match one full native contact with the next hero step and both peers."""
    left, right = json.loads((folder / "peers.json").read_text())
    common = left.keys() & right.keys()
    require(len(common) >= 950 and all(left[t] == right[t] and not left[t][0] for t in common),
            "Divergent peers or non-idle P1")
    require({left[t][1] for t in common} == {0, 1, 9}, "Missing or unexpected P2 controls")
    require("480" in common and "740" in common and
            math.dist(left["480"][4], left["740"][4]) >= 20, "Missing P2 swim")
    movement, = folder.glob("*.movement.log")
    p2 = {int(row[1]):row for row in map(str.split, movement.read_text().splitlines())
          if row[0] == "MOVE1" and row[2] == "2" and row[4] == "Whale_10"}
    require(p2 and all(t in p2 and int(p2[t][9]) & 2 and p2[t][5] == p2[t][7]
                       for t in range(475, 741)), "Missing native swim flag or input")
    require(len({row[3] for row in p2.values()}) == 1, "Seat replaced")
    require(math.dist(left["480"][4], left["480"][6]) < 1, "P2 missed the opening handoff")
    reads = Counter()
    contact = set()
    for line in (folder / "target.log").read_text().splitlines():
        level, tick, actor, family, seat, distances, lookups = target_choice(line)
        if level != "Whale_10" or actor not in (20, 21) or family != "piranha":
            continue
        if str(tick) not in common or tick < 490 or seat != 2 or min(distances[:2]) < 0:
            continue
        main = int(line.split()[-1])
        if lookups > main and main:
            reads[actor] += 1
            if actor == 20 and main == 4:
                contact.add(tick)
    require(min(reads[20], reads[21]) >= 20, "Insufficient P2 targeting on both fish")
    world, = folder.glob("*.world.log")
    health = {}
    for line in world.read_text().splitlines():
        fields = line.split()
        if fields[0] == "WORLD":
            tick = fields[1]
            require(tick not in health, "Repeated world tick")
            health[tick] = list(map(int, fields[2:4]))
    require(all(health.get(t) == left[t][7] for t in common), "Host and peer HP disagree")
    report = dict(shared_ticks=len(common), p2_first_tick=min(p2), p2_reactions=dict(reads),
                  swim_ticks=266)
    if swim_only:
        return report
    incoming = (folder / "incoming.log").read_text().splitlines()
    hurts = (folder / "hurt.log").read_text().splitlines() if (folder / "hurt.log").exists() else []
    for tick in sorted(contact):
        old, new = str(tick), str(tick + 1)
        if new not in common or health[old] != [12, 12] or health[new] != [12, 9]:
            continue
        if math.dist(left[old][4], left[old][5]) >= 2:
            continue
        reports = [line for line in incoming if line.startswith(f"INCOMING Whale_10 {tick} 2 ")]
        if reports != [f"INCOMING Whale_10 {tick} 2 10 20 piranha MIC_PiranhaGobe 0 0 1"] * 3:
            continue
        # A rebuilt swimmer can occupy a different Always slot in the same lease.
        # Match the hero's own contact reset to its HP update in this step.
        resets = [line.split() for line in incoming if line.startswith(f"INCOMING Whale_10 {new} 2 255 ")]
        if len(resets) != 1 or resets[0][6:] != ["rayman", "YLT_RaymanModel", "2", "1", "1"]:
            continue
        hero = int(resets[0][5])
        if hero <= 65536 or f"HURT Whale_10 {new} 2 12 9 {hero} rayman YLT_RaymanModel" not in hurts:
            continue
        return dict(report, contact=tick, hurt=tick + 1, hero=hero, before=health[old], after=health[new])
    raise ValueError("No matching piranha contact followed by P2's three-point HP loss")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--capture", type=Path, help="Audit a completed run without launching")
    parser.add_argument("--at-start", action="store_true", help="Require P2 present from the first movement tick")
    parser.add_argument("--swim-only", action="store_true", help="Check handoff and pursuit without requiring a bite")
    args = parser.parse_args()
    folder = args.capture
    if folder is None:
        root = ROOT / "buildlogs/evidence"
        root.mkdir(parents=True, exist_ok=True)
        folder = Path(tempfile.mkdtemp(prefix="whale-swim-", dir=root))
        print(folder, flush=True)
        env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        for key in ("TARGET", "INCOMING", "HURT"):
            env["OSO_" + key + "_LOG"] = str(folder / (key.lower() + ".log"))
        env["OSO_AI_WATCH"] = "20"
        with tempfile.TemporaryDirectory(prefix="oso-whale-") as tmp, patch.dict(os.environ, env, clear=True):
            asyncio.run(asyncio.wait_for(swim(Path(tmp), folder, args.at_start), timeout=80))
    result = audit(folder, args.swim_only)
    if args.at_start:
        require(result["p2_first_tick"] == 1, "P2 missed the requested first tick")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
