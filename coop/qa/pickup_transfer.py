"""Verify World progress across Water_10 pickup, forced exit and native restart."""
import argparse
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
sys.path.insert(0, str(ROOT))
from net import host
from net.checkpoints import valid_entry, validate
from net.client import Client
from net.progress import Progress
from net.protocol import frame_key
from qa.checkpoint_live import controls, lines, require, world_fields
from qa.flag_sync import check_flags, check_pickup, check_pickup_cell, samples

EXIT = 970
DESTINATION = "Morb_00"


def check_first_update(path, saved, early=True):
    """Compare live reads before the first actor pass with the validated OSP2."""
    rows = path.read_bytes().splitlines(keepends=True)
    require(len(rows) == 6 and rows[0].strip() == f"ENTRY {DESTINATION}".encode()
            and rows[3].strip() == f"APPLIED {int(early)}".encode(),
            "Missing, repeated or unexpected early player entry")
    keys = [6, 20, 45, 46, 49, 50, 67] + [f"42[{i}]" for i in range(45)]
    expected = tuple(int.from_bytes(saved[key][-1], "little") for key in keys)
    reads = []
    for phase, (flags, cells) in enumerate(((rows[1], rows[2]), (rows[4], rows[5])), 1):
        require(frame_key(flags) == (b"FLAGS", phase) and frame_key(cells) == (b"CELLS", phase),
                "Incomplete first-update World sample")
        reads.append(tuple(map(int, flags.split()[2:] + cells.split()[2:])))
    before, visible = reads
    counter, bitset = keys.index(45), keys.index("42[5]")
    require(before[counter] != expected[counter] and before[bitset] != expected[bitset],
            "Destination already had the pickup, unable to distinguish timing")
    require(visible == (expected if early else before), "Unexpected pre-actor World values")
    return dict(applied=early, fields=len(visible), field_45=[before[counter], visible[counter]],
                cell_5=[before[bitset], visible[bitset]], matches_entry=visible == expected)


async def receive(peer, path):
    with path.open("wb") as out:
        try:
            while True:
                row = await peer.reader.readline()
                if not row:
                    return
                if row.startswith(b"FLAGS "):
                    out.write(row)
        except ConnectionError:
            return


async def visit(root, folder, restart):
    folder.mkdir()
    logs = folder / "logs"
    if not restart:
        play = ROOT / "patched" / "tools" / "regress" / "play.txt"
        (folder / "empty.txt").write_bytes(play.read_bytes())
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=2, capacity=2,
                           level="Water_10", campaign=root / "progress.json",
                           trace_dir=logs, record_world=True, persistent=True,
                           frames=360 if restart else 1370, pause_budget=0)
    closed = asyncio.Event()
    peers, tasks = [], []
    paths = [folder / f"peer-{slot}.flags" for slot in (1, 2)]
    server = asyncio.create_task(host.session(folder, args, closed))
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before opening its listener")
            await asyncio.sleep(.02)
        for path in paths:
            peer = await Client.connect(f"127.0.0.1:{args.port}")
            peers.append(peer)
            peer.writer.write(b"FLAGS\nCREDITS\n")
            await peer.writer.drain()
            tasks.extend([asyncio.create_task(controls(peer)),
                          asyncio.create_task(receive(peer, path))])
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
        await asyncio.gather(*tasks, return_exceptions=True)
        for peer in peers:
            with suppress(ConnectionError, asyncio.TimeoutError):
                await asyncio.wait_for(peer.close(), 1)
    events = lines(folder / "checkpoint.log")
    require(events.count(f"ENTRY {DESTINATION} PLAYER") == 1 and
            not any(row.startswith("REJECT ") for row in events), "Missing native player entry")
    world, = logs.glob("*.world.log")
    report = check_flags(world, paths)
    report["flags_evidence"] = "Host and two diagnostic relay peers"
    report["cells_evidence"] = "Native host snapshots only. Diagnostic peers subscribe to FLAGS."
    if not restart:
        credit, = [p for p in logs.glob("*.credit.log") if b"YELLOW Water_10 " in p.read_bytes()]
        report["pickup"] = check_pickup(world, paths, credit)
        report["pickup"]["world_42"] = check_pickup_cell(world, report["pickup"]["tick"])
    reference = samples(world, host=True)
    after = {t for t in reference if t > (0 if restart else EXIT)}
    for path in paths:
        after.intersection_update(samples(path))
    require(len(after) >= 20, "Missing shared destination frames")
    report["destination_ticks"] = len(after)
    report["field_45"] = sorted({reference[t][2] for t in after})
    cells = samples(world, host=True, channel=b"CELLS")
    require(all(t in cells and cells[t][5] == 32 for t in after),
            "Destination World[42][5] did not retain the observed pickup")
    return report


async def run(root, *, early=True):
    campaign = root / "progress.json"
    first, second = root / "route", root / "restart"
    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    clean["OSO_ENTRY_TRACE"] = "1"
    if not early:
        clean["OSO_TEST_LATE_ENTRY"] = "1"
    with patch.dict(os.environ, dict(clean, OSO_TEST_LEVEL_NEXT=DESTINATION,
                                     OSO_TEST_LEVEL_AT=str(EXIT)), clear=True):
        route = await visit(root, first, False)
    meta = json.loads(campaign.read_text())
    require((meta["level"], meta["previous"], meta["revision"]) == (DESTINATION, "Water_10", 2),
            "Missing Water_10 departure")
    raw = Progress.for_campaign(campaign, 2).entry.read_bytes()
    require(valid_entry(raw, DESTINATION, EXIT) and raw == (first / "checkpoint-state.entry").read_bytes(),
            "Missing durable destination entry")
    saved = world_fields(raw)
    field = saved[45]
    cells = [f"42[{i}]" for i in range(45)]
    require(all(key in saved for key in cells), "Missing registered World array members")
    require(int.from_bytes(saved["42[5]"][-1], "little") == route["pickup"]["world_42"]["after"],
            "Changed pickup array cell missing from durable entry")
    changed = route["pickup"]["after"]
    require(field == (1, 2, 0x5084, 1, 0, bytes((changed, 0, 0, 0))) and
            route["field_45"] == [changed], "Destination lost the observed World field 45 change")
    route["first_update"] = check_first_update(first / "entry-update.log", saved, early)
    print("Transfer with two diagnostic FLAGS peers and host CELLS", route, flush=True)
    with patch.dict(os.environ, dict(clean, OSO_TEST_CHECKPOINT="2"), clear=True):
        fresh = await visit(root, second, True)
    row, state = (second / "checkpoint.txt").read_bytes(), (second / "checkpoint-state.bin").read_bytes()
    recovered = world_fields(state)
    require(validate(row, state, DESTINATION, 360) and recovered[45] == field and
            fresh["field_45"] == [changed], "Fresh native host lost the transferred field")
    require(all(saved[key] == recovered.get(key) for key in cells),
            "World array differs on fresh native host")
    fresh["first_update"] = check_first_update(second / "entry-update.log", saved, early)
    result = dict(exit=EXIT, route=route, restart=fresh, recovered_world_cells=len(cells))
    (root / "results.json").write_text(json.dumps(result, indent=2))
    print("PASS native host pickup transfer and restart", result, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--late-entry", "--first-update", action="store_false", dest="early",
                      help="diagnostic control with player replay after the first actor pass")
    mode.add_argument("--early-entry", action="store_true", dest="early",
                      help="check the normal pre-actor replay (default)")
    cli.set_defaults(early=True)
    args = cli.parse_args()
    evidence = ROOT / "buildlogs" / "evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    output = Path(tempfile.mkdtemp(prefix="pickup-transfer-", dir=evidence))
    print("Evidence", output, flush=True)
    asyncio.run(asyncio.wait_for(run(output, early=args.early), 120))
