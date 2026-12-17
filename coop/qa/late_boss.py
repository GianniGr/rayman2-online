"""Hidden dedicated host with two combatants and a later diagnostic peer."""
import asyncio
from contextlib import suppress
import json
import os
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from net import host
from net.client import Client
from net.protocol import frame_key
from qa.enemy_sync import guardian_rules, guardian_targets, target_choice


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def snapshot(parts):
    required = {b"ACTIVE", b"EXTRA", b"LIFE", b"EGATE", b"STATE", b"WORLD"}
    if not required <= parts.keys():
        return None
    guardian = next((e.split(b",") for e in parts[b"WORLD"][4:]
                     if e.startswith(b"14,garde_tfeu,STN_fayagwod,")), None)
    if not guardian:
        return None
    extra = parts[b"EXTRA"]
    mask, seconds = map(int, parts[b"LIFE"])
    return (int(parts[b"ACTIVE"][0]), mask, seconds, int(parts[b"EGATE"][0]),
            int(extra[0]), int(extra[4]), int(guardian[4]), int(guardian[5]))


async def consume(client, frames):
    tick, parts = None, {}
    while True:
        line = await client.reader.readline()
        if not line:
            return
        if line.startswith((b"ROSTER ", b"LEVEL ", b"NAME ")):
            continue
        key = frame_key(line)
        check(key, f"Invalid diagnostic record type {line.split()[:1]}")
        kind, current = key
        if current != tick:
            tick, parts = current, {}
        parts[kind] = line.split()[2:]
        if kind == b"WORLD":
            row = snapshot(parts)
            if row:
                frames[tick] = row


async def controls(client):
    try:
        while True:
            await client.send(1 if client.slot==3 else 0)
            await asyncio.sleep(.05)
    except ConnectionError:
        pass


def verify(frames, after):
    common = sorted(set.intersection(*(set(f) for f in frames)))
    rows = []
    for tick in common:
        if tick <= after or (not rows and frames[0][tick][0] != 7):
            continue
        group = [f[tick] for f in frames]
        check(all(row==group[0] for row in group), f"Peer mismatch at {tick}: {group}")
        # ACTIVE, LIFE mask and countdown, EGATE, EXTRA mask and P3 HP,
        # exact guardian HP and maximum. The diagnostic input must not play.
        check(group[0]==(7,4,0,0,4,0,45,45), f"Late spectator mismatch at {tick}: {group[0]}")
        rows.append(tick)
    check(len(rows)>=40, f"Only {len(rows)} aligned late-join ticks, expected at least 40")
    return dict(pre_join=after, first=rows[0], last=rows[-1], common_ticks=len(rows),
                active=7, dead=4, remaining=0, p3_hp=0, guardian_hp=45, guardian_max=45)


async def session(folder, logs):
    args = SimpleNamespace(port=0,bind="127.0.0.1",players=2,capacity=4,
                           campaign=folder/"campaign.json",level="Helic_30",
                           rules=guardian_rules(ROOT,folder),trace_dir=logs,
                           persistent=True,frames=1020,pause_budget=0,record_world=True)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(folder,args,closed))
    peers, tasks, frames = [], [], [{},{},{}]

    async def join(slot):
        peer = await Client.connect(f"127.0.0.1:{args.port}")
        peers.append(peer)
        check(peer.slot==slot,f"Expected seat {slot}, got {peer.slot}")
        peer.writer.write(b"ROSTER\nACTIVE\nEXTRA\nGATES\nDETAILS\n")
        await peer.writer.drain()
        tasks.extend((asyncio.create_task(consume(peer,frames[slot-1])),
                      asyncio.create_task(controls(peer))))

    def alive():
        for task in [server]+tasks:
            if task.done():
                task.result()
                raise RuntimeError("Host or peer stopped before diagnostic join")

    try:
        while not args.port:
            alive()
            await asyncio.sleep(.02)
        await join(1)
        await join(2)
        while True:
            alive()
            recent = sorted(frames[0].keys() & frames[1].keys())[-8:]
            if len(recent)==8 and all(frames[0][t]==frames[1][t]==(3,0,0,0,0,0,45,45)
                                      for t in recent):
                if any(b" BOSS " in f.read_bytes() for f in logs.glob("*.trace")):
                    break
            await asyncio.sleep(.025)
        after = recent[-1]
        print("Two living participants at",after,"adding seat 3",flush=True)
        await join(3)
        await server
        for task in tasks:
            if task.done():
                task.result()
    finally:
        closed.set()
        if not server.done():
            server.cancel()
            with suppress(asyncio.CancelledError):
                await server
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks,return_exceptions=True)
        for peer in peers:
            with suppress(ConnectionError,asyncio.TimeoutError):
                await asyncio.wait_for(peer.close(),1)
        (logs/"late-samples.json").write_text(json.dumps(frames))
    result=verify(frames,after)
    target=logs/"target.log"
    result["targeting"]=guardian_targets(target,True)
    result["post_join_lookups"]=0
    for line in target.read_text().splitlines():
        _, frame, uid, _, slot, distances, reads=target_choice(line)
        if uid==14 and frame>=result["first"]:
            check(slot!=3 and distances[2]==-1, f"Spectator targeted at {frame}")
            result["post_join_lookups"]+=reads
    check(result["post_join_lookups"]>0,"No target reads after third seat joined")
    (logs/"results.json").write_text(json.dumps(result,indent=2))
    print("PASS late boss",json.dumps(result),flush=True)


def main():
    directory = ROOT/"buildlogs"/"evidence"
    directory.mkdir(parents=True,exist_ok=True)
    logs=Path(tempfile.mkdtemp(prefix="late-boss-",dir=directory))
    print("Evidence",logs,flush=True)
    env={k:v for k,v in os.environ.items() if not k.startswith(("OSO_","R2_REGRESS_"))}
    env["OSO_TARGET_LOG"]=str(logs/"target.log")
    with tempfile.TemporaryDirectory(prefix="late-boss-") as work, patch.dict(os.environ,env,clear=True):
        asyncio.run(asyncio.wait_for(session(Path(work),logs),90))
    return 0


if __name__=="__main__":
    raise SystemExit(main())
