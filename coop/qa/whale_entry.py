"""Compare Whale_05 water entry with P1 ashore and diving, in separate sessions.

python -B -m qa.whale_entry --record
python -B -m qa.whale_entry --capture buildlogs/evidence/whale-entry-...

Use --walk with --record for a separate no-jump control. Add --require-swim
to require both entries and a sustained dive instead of just comparing them.
"""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net import host
from net.client import Client
from qa.grapple_script import require


ROOT = Path(__file__).resolve().parents[1]
END = 720
AXIS = 49153  # camera down = (0,-1), independently of P1's camera


def controls(tick, dive, walk):
    # P2's bank approach from whale05-pair-eylgrkp_. Keep the heading fixed
    # even after P1 starts swimming. Both seats can dive after the landing.
    if tick < 105:
        return 0, 0
    p1 = (1 if tick < 475 else 513) if dive else 0
    p2 = (1 if tick < 151 else 5 if tick < 184 else 8 if tick < 219
          else 9 if tick < 254 else 1 if tick < 475 else 513)
    if not walk and 333 <= tick < 348:
        p2 |= 16
    return p1, p2


async def observe(peer, frames, dive, walk):
    """Send from observed WORLD ticks. The native logs decide when input ran."""
    parts = {}
    tick = 0
    while True:
        try:
            kind, current, *values = (await peer.receive()).split()
            if int(current) != tick:
                tick, parts = int(current), {}
            parts[kind] = values
            if kind != "WORLD":
                continue
            p1, p2 = controls(tick, dive, walk)
            # Use the normal 20 Hz heartbeat plus immediate input edges.
            # Publishing an unchanged mailbox every frame adds file contention.
            if tick % 3 == 0 or (p1, p2) != controls(tick-1, dive, walk):
                if peer.slot == 1:
                    await peer.send_extended(p1)
                else:
                    peer.seq += 1
                    peer.writer.write(f"INPUTT {peer.seq} {p2} {tick} {AXIS}\n".encode("ascii"))
                    await peer.writer.drain()
            if tick < 100 or parts.get("ACTIVE") != ["3"]:
                continue
            state, keys = parts["STATE"], parts["KEYS"]
            require(state[3] == "1", "Missing P2")
            frames[tick] = [*map(int, keys[:2]), list(map(float, state[:3])),
                            list(map(float, state[4:7])), list(map(int, values[:2])),
                            [int(k) >> 16 for k in keys[8:10]]]
        except (ConnectionError, EOFError):
            return


async def run(folder, logs, dive, walk):
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=2, capacity=2,
                           level="Whale_05", campaign=folder / "campaign.json",
                           trace_dir=logs, frames=END, persistent=True,
                           record_world=True, pause_budget=0)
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
            if i:
                # Neither seat is ready yet, so no simulation data can race
                # the two protocol acknowledgements.
                peer.writer.write(b"TIMED\nHEADING\n")
                await peer.writer.drain()
                for ack in (b"TIMED 1\n", b"HEADING 1\n"):
                    require(await peer.reader.readline() == ack, "Missing heading handshake")
        for i, peer in enumerate(peers):
            await peer.send_extended(0)
            tasks.append(asyncio.create_task(observe(peer, streams[i], dive, walk)))
        # Keep both seats ready while the engine loads its first frame.
        while not server.done() and not any(p.last.get(b"WORLD") for p in peers):
            await asyncio.sleep(.04)
            for peer in peers:
                if not peer.last.get(b"WORLD") and not server.done():
                    await peer.send_extended(0)
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in [server, *tasks]:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)
        (logs / "peers.json").write_text(json.dumps(streams))


def record(walk):
    root = ROOT / "buildlogs/evidence"
    root.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="whale-entry-", dir=root))
    print("Evidence", folder, flush=True)
    (folder / "route.json").write_text(json.dumps({"walk": walk, "axis": AXIS}))
    for dive, name in enumerate(("ashore", "dive")):
        logs = folder / name
        logs.mkdir()
        env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        with tempfile.TemporaryDirectory(prefix="oso-whale-entry-") as tmp:
            env.update(OSO_WATER_TRACE="1", OSO_PROFILE=str(Path(tmp) / "profile"),
                       OSO_BANK_SWIM_LOG=str(logs / "bank.log"), OSO_INPUT_AUDIT=str(logs))
            with patch.dict(os.environ, env, clear=True):
                asyncio.run(asyncio.wait_for(run(Path(tmp), logs, dive, walk), 90))
    return folder


def rows(folder, channel, tag):
    path, = folder.glob(f"*.{channel}.log")
    for line in path.read_text().splitlines():
        if line.startswith(tag + " "):
            yield line.split()


def edges(masks):
    return [(t, mask) for t, mask in masks.items() if masks.get(t-1) != mask]


def audit(folder, dive, walk):
    left, right = json.loads((folder / "peers.json").read_text())
    ticks = range(100, END)
    require(all(str(t) in left and left[str(t)] == right.get(str(t)) for t in ticks),
            "Missing or divergent peer snapshots")
    frames = {t:left[str(t)] for t in ticks}
    movement = [r for r in rows(folder, "movement", "MOVE1") if r[2] == "2"]
    move = {int(r[1]):r for r in movement}
    require(len(move) == len(movement) and len({r[3] for r in movement}) == 1 and
            all(r[4] == "Whale_05" for r in movement), "P2 lease, tick or map changed")
    for t, f in frames.items():
        # MOVE1 runs at actor entry; its transform precedes this tick's update.
        require(t in move and t+1 in move and int(move[t][5]) == int(move[t][7]) == f[1]
                and list(map(float, move[t+1][11:])) == f[3] and min(f[4]) > 0,
                f"Missing or inconsistent P2 movement at {t}")
    applied = []
    for i in range(2):
        actual = edges({t:f[i] for t,f in frames.items()})
        plan = edges({t:controls(t, dive, walk)[i] for t in ticks})
        require(len(actual) == len(plan) and all(m == want and 0 <= t-start <= 6
                for (t,m),(start,want) in zip(actual, plan)), f"P{i+1} controls: {actual}")
        applied.append(actual)
    axes = [r for r in rows(folder, "heading", "HEADING1")
            if r[2] == "2" and 110 <= int(r[1]) <= 400]
    require(len({r[1] for r in axes}) >= 260 and all(
        r[4] == "Whale_05" and int(r[6]) and int(r[7]) and int(r[8]) == AXIS and
        math.dist(tuple(map(float, r[9:])), (0,-1)) < .0001 for r in axes),
        "Missing or incorrect P2 camera axis")
    water = {}
    for r in rows(folder, "life", "WATER1"):
        t, seat, reflex, swim, wet, grounded, ground_hit, normal, report = map(int, r[1:])
        require((t,seat) not in water and seat in (1,2) and set(r[3:]) <= {"0","1"}
                and (report or not (wet or ground_hit)), "Invalid water tick")
        water[t,seat] = (reflex, swim, wet, grounded, ground_hit, normal, report)
    require(all((t,i) in water for t in ticks for i in (1,2)), "Incomplete OSO_WATER_TRACE")
    require(all((int(move[t+1][9]) & 3) == (water[t,2][3] | (water[t,2][1] << 1))
                for t in ticks), "Native P2 ground/swim modes disagree with movement")
    p1_swim = [t for t in ticks if water[t,1][:2] == (1,1)]
    if dive:
        require(p1_swim and min(p1_swim) < 330 and
                any(frames[t][2][2] < -30 for t in p1_swim), "P1 did not dive")
    else:
        require(not p1_swim and all(not any(water[t,1][:3]) and
                math.dist(f[2], frames[100][2]) < .1 for t,f in frames.items()),
                "P1 did not stay ashore")
    contacts = [t for t in ticks if water[t,2][2]]
    swims = [t for t in ticks if water[t,2][:2] == (1,1)]
    require(contacts or swims, "P2 never reached water")
    entry = min(contacts + swims)
    require(entry > 300 and (not dive or water[entry,1][:2] == (1,1)),
            "Unexpected approach or P1 no longer swimming on P2 entry")
    bank = folder / "bank.log"
    enabled = None
    if bank.exists():
        event, = bank.read_text().splitlines()
        tag, tick, seat, field, value = event.split()
        enabled = int(tick)
        require((tag,seat,field,value) == ("BANK1","2","85","1") and 1 < enabled < entry,
                "Unexpected bank permission transfer")
    submerged_walk = [t for t in ticks if t >= entry and frames[t][3][2] < -30
                      and water[t,2][3] and not any(water[t,2][:2])]
    deep, longest = 0, 0
    for t in ticks:
        diving = (frames[t][1] == 513 and frames[t][3][2] < -30 and
                  water[t,2][:2] == (1,1) and not water[t,2][3])
        deep = deep+1 if diving else 0
        longest = max(longest, deep)
    summary = dict(p1_first_swim=next(iter(p1_swim), None), p2_edges=applied[1],
                   bank_enabled=enabled,
                   first_water=entry, position=frames[entry][3], clip=frames[entry][5][1],
                   first_contact=next(iter(contacts), None), contact_ticks=len(contacts),
                   ground_and_water=sum(water[t,2][4] for t in contacts),
                   grounded_at_contact=sum(water[t,2][3] for t in contacts),
                   first_swim=next(iter(swims), None), swim_ticks=len(swims), deep_swim_run=longest,
                   first_deep_ground=next(iter(submerged_walk), None),
                   deep_ground_ticks=len(submerged_walk))
    return summary, frames


def compare(folder, require_swim=False):
    route = json.loads((folder / "route.json").read_text())
    require(type(route["walk"]) is bool and route["axis"] == AXIS, "Unknown route")
    a, left = audit(folder / "ashore", False, route["walk"])
    b, right = audit(folder / "dive", True, route["walk"])
    skew = max(abs(t-u) for (t,_),(u,_) in zip(a["p2_edges"], b["p2_edges"]))
    # Do not reject a real divergence *after* either actor touches water.
    before = range(100, min(a["first_water"], b["first_water"]))
    gap = max(math.dist(left[t][3], right[t][3]) for t in before)
    result = dict(ashore=a, dive=b, max_p2_edge_skew=skew, max_approach_gap=gap,
                  exact_p2_inputs=skew == 0)
    print(json.dumps(result, indent=2))
    require(skew <= 2 and gap <= 1, "Unmatched P2 approaches; inconclusive")
    if require_swim:
        for name, arm in (("ashore",a), ("dive",b)):
            require(arm["first_contact"] is not None and arm["first_swim"] is not None
                    and 0 <= arm["first_swim"] - arm["first_contact"] <= 90
                    and arm["deep_swim_run"] >= 45 and not arm["deep_ground_ticks"],
                    f"{name}: P2 missed native water entry or sustained dive")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--capture", type=Path)
    mode.add_argument("--record", action="store_true")
    parser.add_argument("--walk", action="store_true")
    parser.add_argument("--require-swim", action="store_true")
    options = parser.parse_args()
    if options.capture and options.walk:
        parser.error("--walk applies only to --record")
    compare(options.capture or record(options.walk), options.require_swim)
