"""Exercise the native Raycap results screen with 2–4 private peers.

python -B -m qa.recap_live --players 4 [--vacate-first]
Direct map diagnostic. The tally and exit branch belong to controller 12.
"""
import argparse
import asyncio
import json
import math
import tempfile
from pathlib import Path
from unittest.mock import patch

from campaign.compile_events import parse_trace
from net import host
from qa.controls_live import ROOT, check
from qa.map_matrix import MatrixClient, SUBSCRIBE
from qa.parallel_live import HOST, host_hash


async def play(engine, args, folder, count, vacate):
    clients = []
    sender = None
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in range(1, count+1):
            c = await MatrixClient.connect(f"127.0.0.1:{args.port}", claim=True)
            clients.append(c)
            check(c.slot == seat, "Unexpected seat order")
            c.writer.write(SUBSCRIBE)
            await c.writer.drain()
        mask = (1 << count)-1
        owners = initial = health = arrival = target = echoed = None
        driver = 2 if vacate else 1
        negative = []
        confirm_after = 600 if vacate else 720
        # Engine startup and map loads can exceed the relay drop deadline.
        # Refresh the live controls even while WORLD publication is stopped.
        async def heartbeat():
            while True:
                for p in list(clients):
                    if p in clients:
                        # Exercise the guest action first while P1 is still
                        # connected. It must not dismiss the results screen.
                        active = (p.slot == driver and tick > confirm_after or
                                  not vacate and p.slot == 2 and 600 < tick <= 660)
                        await p.send_extended(32 if active and not arrival else 0)
                await asyncio.sleep(.05)

        sender = asyncio.create_task(heartbeat())
        with (folder/"receipts.jsonl").open("x") as stream:
            for tick in range(1, 2401):
                if tick == 401 and vacate:
                    await clients.pop(0).leave()
                if sender.done():
                    await sender
                rows = await asyncio.gather(*(p.snapshot() for p in clients))
                check(rows.count(rows[0]) == len(clients), f"Peer disagreement at {tick}")
                t, level, first, roster, ids, parts = rows[0]
                level = level.split("$", 1)[0]
                check(t == tick and parts["LIFE"] == ["0"], f"Gap or death at {tick}")
                if owners is None:
                    owners = ids
                    check(len(set(ids[:count])) == count and all(ids[:count]), "Invalid owners")
                active = int(parts["ACTIVE"][0])
                expected = mask & ~1 if vacate and tick > 400 else mask
                check(all(ids[p.slot-1] == owners[p.slot-1] for p in clients)
                      and active & expected == expected and roster & expected == expected,
                      f"Lost player at {tick}")
                if vacate and tick > 450:
                    check(not ids[0] and not (active & 1), "P1 did not leave")
                w, s = parts["WORLD"], parts["STATE"]
                keys = tuple(map(int, parts["KEYS"][:4]))
                hp = list(map(int, w[:2]))
                xyz = [list(map(float, pos)) for pos in (s[:3], s[4:7])]
                if count > 2:
                    e = parts["EXTRA"]
                    check(int(e[0]) == mask & 12, "Missing extra seats")
                    for j in range(count-2):
                        hp.append(int(e[4+5*j]))
                        xyz.append(list(map(float, e[1+5*j:4+5*j])))
                stream.write(json.dumps([tick, level, ids, active, keys, hp, xyz])+"\n")
                if level.lower() == "raycap":
                    check(first == 1 and not arrival and parts["SCENE"] == ["0"], "Unexpected scene")
                    if not initial:
                        initial, health = xyz, hp
                    for peer in clients:
                        i = peer.slot-1
                        check(hp[i] == health[i] > 0 and math.dist(initial[i], xyz[i]) < .2,
                              f"P{i+1} fell or took damage at {tick}")
                        if keys[i]:
                            if not vacate and 600 < tick < 700 and peer.slot == 2 and keys[i] == 32:
                                negative.append(tick)
                                continue
                            check(tick > confirm_after and peer.slot == driver and keys[i] == 32,
                                  "Unexpected confirmation input")
                            echoed = echoed or tick
                else:
                    if not arrival:
                        check(echoed and (vacate or len(negative) >= 30) and
                              first == tick and level.lower() in ("bonux", "mapmonde"),
                              "Wrong destination or premature exit")
                        arrival, target = tick, level
                    check(first == arrival and level == target, "Unexpected second transition")
                    if tick >= arrival+59:
                        return dict(players=count, driver=driver, echo=echoed, destination=target,
                                    arrival=arrival, shared_ticks=tick, guest_negative_ticks=len(negative))
        raise RuntimeError("Native recap did not advance")
    finally:
        if sender:
            sender.cancel()
            await asyncio.gather(sender, return_exceptions=True)
        await asyncio.gather(*(c.close() for c in clients), return_exceptions=True)


async def run(count, vacate):
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-recap-", dir=ROOT/"buildlogs/evidence"))
    print("Evidence", folder, flush=True)
    digest = host_hash(HOST)
    save, stop = folder/"campaign.json", folder/"stop"
    args = host.parse_args(["--story", "--level", "Raycap", "--players", str(count),
                            "--capacity", str(count), "--bind", "127.0.0.1", "--port", "0",
                            "--campaign", str(save), "--trace-dir", str(folder),
                            "--record-world", "--stop-file", str(stop)])
    original = host.engine_environment

    def watch(*a, **kw):
        env = original(*a, **kw)
        env["OSO_AI_WATCH"] = "12"
        return env

    with patch.object(host, "engine_environment", watch):
        engine = asyncio.create_task(host.run(args))
        try:
            report = await asyncio.wait_for(play(engine, args, folder, count, vacate), 150)
        finally:
            stop.touch()
            await engine
    src, dst = sorted(folder.glob("*.trace"))
    visit, = parse_trace(src.read_bytes())
    exit_tick = report["arrival"]-1
    boundary = visit["boundary"]
    target = report["destination"].lower()
    check(boundary and boundary["event"] == "EXIT" and boundary["tick"] == exit_tick
          and boundary["target"].lower() == target, "Missing matching native exit")
    check(dst.read_text().lower().split()[:3] == ["visit", "1", target], "Wrong native arrival")
    calls = [r.split() for r in src.with_suffix(".trace.ai").read_text().splitlines()]
    def observed(row, name, value):
        return (row[0].lower() == "raycap" and row[2:4] == ["12","8"] and row[4:] == [name, value]
                and int(row[1]) == exit_tick)
    change, = [i for i, row in enumerate(calls) if observed(row, "eProc_ChangeMap", "-1")]
    check(any(observed(row, "eCond_PressedBut", "1") for row in calls[:change]),
          "No native confirmation before ChangeMap")
    check(not any(row[2:6] == ["12","8","eCond_PressedBut","1"]
                  and int(row[1]) < report["echo"] for row in calls),
          "Unexpected earlier confirmation")
    game = host.Campaign(save, None, inspect=True)
    check(game.level.lower() == target and game.previous.lower() == "raycap" and game.revision == 2,
          "Missing durable recap transfer")
    check(digest == host_hash(HOST), "Host changed during recap")
    report.update(host_sha256=digest, revision=game.revision, exit_tick=exit_tick)
    (folder/"result.json").write_text(json.dumps(report, indent=2))
    print("PASS native recap", report)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--players", type=int, choices=(2, 3, 4), default=4)
    cli.add_argument("--vacate-first", action="store_true", help="P1 leaves before P2 confirms")
    args = cli.parse_args()
    asyncio.run(run(args.players, args.vacate_first))
