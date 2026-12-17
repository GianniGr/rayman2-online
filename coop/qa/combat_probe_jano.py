"""Vulca_20 opening slide and Jano's turn/placement. Only --record launches."""
from argparse import ArgumentParser
import asyncio
from collections import defaultdict
import json
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from qa.enemy_sync import target_choice
from qa.grapple_script import require
from qa.p2_combat_live import Client, ROOT, host


LEVEL = "Vulca_20"
BOSS = "41,jano,OLD_jano_boss,"


def snapshot(parts):
    state, world = parts["STATE"], parts["WORLD"]
    boss = next((v for v in world[4:] if v.startswith(BOSS)), None)
    return dict(p1=list(map(float, state[:3])), p2=list(map(float, state[4:])),
                keys=list(map(int, parts["KEYS"][:2])), hp=list(map(int, world[:2])),
                boss=boss)


async def collect(peer, stream):
    tick, parts = 0, {}
    while True:
        try:
            kind, seq, *fields = (await peer.receive()).split()
        except (ConnectionError, EOFError):
            return
        if int(seq) != tick:
            tick, parts = int(seq), {}
        parts[kind] = fields
        if (kind == "WORLD" and parts.get("ACTIVE") == ["3"] and "KEYS" in parts
                and "STATE" in parts and parts["STATE"][3] == "1"):
            stream[tick] = snapshot(parts)


def controls(tick, row):
    if tick < 90:
        return 0, 0
    # Ride the slide together. At the bottom let the guest approach
    # checkpoint 64 first. Pulse fire against the crystals on the way.
    masks = []
    for seat, limit in (("p1", 293), ("p2", 300)):
        x, y, z = row[seat]
        if y < 155 and z > -40:
            # P1 is held by controller 61 for 508 ticks. P2 can otherwise
            # slide alone before the camera has cleared the opening.
            age = tick - (440 if seat == "p2" else 0)
            if age < 90 or 150 <= age < 240:
                masks.append(0)
            else:
                masks.append(17 if age >= 245 and (age - 245) % 100 < 15 else 1)
        elif -250 < z < -170 and (-409 < x < -394 or -457 < x < -443 or -512 < x < -498):
            # Jump before the crystals and each gap. Once a rider is
            # already over the lip the jump input can be too late.
            masks.append(17)
        elif z > -510:
            masks.append(1 | (32 if tick % 32 < 9 else 0))
        else:
            masks.append(1 if y < limit else 0)
    return masks


async def run(profile, folder, frames):
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=2, capacity=2,
                           campaign=profile / "campaign.json", level=LEVEL,
                           trace_dir=folder, frames=frames, persistent=True,
                           pause_budget=0, record_world=True)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(profile, args, closed))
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
            tasks.append(asyncio.create_task(collect(peer, streams[i])))
        while not server.done():
            for task in tasks:
                if task.done():
                    await task
            tick = next(reversed(streams[0]), 0)
            masks = controls(tick, streams[0].get(tick))
            try:
                await asyncio.gather(*(p.send_extended(m) for p, m in zip(peers, masks)))
            except ConnectionError:
                break
            await asyncio.sleep(.025)
        await server
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        if not server.done():
            server.cancel()
        for task in tasks:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)
        (folder / "peers.json").write_text(json.dumps(streams))


def visit_logger(original):
    # Native AI and targeting ticks restart at one after a wipe; the relay
    # keeps accumulating ticks. Rotate the optional QA log with each launch.
    def trace(env, *args):
        path = original(env, *args)
        env["OSO_TARGET_LOG"] = str(path.with_suffix(".target.log"))
        path.with_suffix(".offset").write_text(env.get("OSO_TICK_BASE", "0"))
        return path
    return trace


def windows(trace, calls, reads):
    """AI log field 4 is rule number, not behavior. Follow intelligence edges."""
    def ordered(tick, first, second):
        nodes = calls.get(tick, ())
        return first in nodes and second in nodes and nodes.index(first) < nodes.index(second)

    phase, turns = None, []
    for line in trace:
        row = line.split()
        if row[0] == "VISIT":
            phase, turns = None, []
            continue
        if row[0] != "EDGE" or row[2:7] != [LEVEL, "41", "15", "18", "0"]:
            continue
        tick, old, new = map(int, (row[1], row[7], row[8]))
        if phase and phase[1] == old:
            # The outgoing behavior can make its final read on the edge tick.
            eligible = sorted(t for t in reads if phase[0] < t <= tick)
            if (old, new) == (7, 2):
                turns = [t for t in eligible if ordered(
                    t, "eFunc_GetAngleAroundZToPerso", "eProc_RotatePersoAroundZ")]
            elif old == 2 and turns:
                for t in eligible:
                    if ordered(t, "eFunc_GenerateObject", "eProc_ChangePersoAnySighting"):
                        yield turns[-1], t
        if (old, new) != (7, 2):
            turns = []
        phase = tick, new


def audit(folder):
    left, right = json.loads((folder / "peers.json").read_text())
    shared = left.keys() & right.keys()
    require(shared and all(left[t] == right[t] for t in shared), "Missing or divergent peer samples")
    world, = folder.glob("*.world.log")
    parts, samples, previous = {}, {}, None
    with world.open() as stream:
        for line in stream:
            kind, tick, *fields = line.split()
            if tick not in shared:
                continue
            if tick != previous:
                previous, parts = tick, {}
            parts[kind] = fields
            if kind == "WORLD":
                require(int(tick) not in samples and "STATE" in parts and "KEYS" in parts
                        and parts["STATE"][3] == "1" and snapshot(parts) == left[tick],
                        f"Host mismatch on {tick}")
                samples[int(tick)] = left[tick]
    require(len(samples) == len(shared), "Missing shared host ticks")
    result = dict(shared=len(shared), lowest_z=[min(s[k][2] for s in samples.values())
                                               for k in ("p1", "p2")],
                  boss_ticks=sum(bool(s["boss"]) for s in samples.values()),
                  paired_reads=0, attacks=[])
    traces = sorted(folder.glob("*.trace"))
    for trace in traces:
        offset = trace.with_suffix(".offset")
        base = int(offset.read_text()) if offset.exists() else 0
        target = trace.with_suffix(".target.log") if offset.exists() else folder / "target.log"
        require(offset.exists() or len(traces) == 1 or not target.exists(),
                "Unpartitioned targeting log across native restarts")
        reads = {}
        for line in target.read_text().splitlines() if target.exists() else []:
            level, tick, actor, family, seat, distances, lookups = target_choice(line)
            if (level, actor, family) != (LEVEL, 41, "jano") or not lookups:
                continue
            require(line.split()[-2:] == ["2", "0"] and distances[2:] == (-1, -1),
                    "Unexpected Jano targeting scope")
            sample = samples.get(base + tick)
            if sample and sample["boss"] and min(sample["hp"]) > 0 and min(distances[:2]) >= 0:
                require(tick not in reads, "Ambiguous Jano reaction")
                reads[tick] = seat
        result["paired_reads"] += len(reads)
        calls = defaultdict(list)
        for line in trace.with_suffix(".trace.ai").read_text().splitlines():
            level, tick, actor, rule, node, value = line.split()
            if (level, actor, rule, value) == (LEVEL, "41", "1", "-1"):
                calls[int(tick)].append(node)
        for turn, spawn in windows(trace.read_text().splitlines(), calls, reads):
            result["attacks"].append(dict(turn=base + turn, placement=base + spawn,
                                          seats=[reads[turn], reads[spawn]]))
    return result


def main():
    parser = ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--capture", type=Path)
    mode.add_argument("--record", action="store_true")
    parser.add_argument("--frames", type=int, default=5400)
    args = parser.parse_args()
    folder = args.capture
    if args.record:
        require(1 <= args.frames <= 18000, "Invalid frame budget")
        root = ROOT / "buildlogs/evidence"
        root.mkdir(parents=True, exist_ok=True)
        folder = Path(tempfile.mkdtemp(prefix="p04-jano-", dir=root))
        print("Evidence", folder, flush=True)
        env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        env["OSO_AI_WATCH"] = "41,17,61,104"
        for name in ("INCOMING", "HURT"):
            env["OSO_" + name + "_LOG"] = str(folder / (name.lower() + ".log"))
        with tempfile.TemporaryDirectory(prefix="p04-jano-") as tmp, patch.dict(os.environ, env, clear=True):
            with patch.object(host, "engine_trace", visit_logger(host.engine_trace)):
                asyncio.run(asyncio.wait_for(run(Path(tmp), folder, args.frames), 90 + args.frames / 20))
    result = audit(folder)
    print(json.dumps(result, indent=2))
    if not any(a["seats"] == [2, 2] for a in result["attacks"]):
        raise SystemExit("Missing paired P2 turn and placement in one Jano attack")


if __name__ == "__main__":
    main()
