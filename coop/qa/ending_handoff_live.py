"""Private Windows recorder; never run by the offline ending audit or tests.

python -B -m qa.ending_handoff_live --record
python -B -m qa.ending_handoff_live --record --earned-from END_ENTRY_FOLDER

Wait out the original movie without a vote. Earned recordings require the
unmodified Story slot and native Rhop_10 departure receipts. Only the copy runs.
"""
import argparse
import asyncio
from contextlib import redirect_stdout
import json
import os
from pathlib import Path
import shutil
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net import host
from qa.ending_handoff import (DEPARTURE, DIAGNOSTIC, FORBIDDEN, FRAMES, ROOT, RULES,
                               audit, companions, digest, earned_entry, inventory, require)


SUBSCRIBE = b"ROSTER\nGENERATIONS\nACTIVE\nSCENES\nGATES\nEXTRA\nKEYS\nHEALTH\nDETAILS\n"


async def receive(reader, greeting, path):
    with path.open("xb") as out:
        out.write(greeting)
        while True:
            data = await reader.read(65536)
            if not data:
                return
            out.write(data)


async def pump(peers):
    seq = 0
    while not any(reader.at_eof() for reader, _, _ in peers):
        seq += 1
        for _, writer, _ in peers:
            writer.write(f"INPUTX {seq} 0\n".encode("ascii"))
        await asyncio.gather(*(writer.drain() for _, writer, _ in peers))
        await asyncio.sleep(.05)


async def run(scratch, folder, *, earned=False):
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4,
                           campaign=folder/"campaign.json", level=None if earned else "End_10",
                           story=earned, rules=RULES,
                           trace_dir=folder, record_world=True, persistent=True,
                           pause_budget=15, frames=FRAMES)
    closed = asyncio.Event()
    session = asyncio.create_task(host.session(scratch, args, closed))
    peers, tasks = [], [session]
    try:
        while not args.port:
            if session.done():
                await session
                raise RuntimeError("Host stopped before READY")
            await asyncio.sleep(.02)
        # All greetings precede subscription. No initial partial rosters,
        # replay baselines, reconnects or resume credentials in the capture.
        for seat in range(1, 5):
            reader, writer = await asyncio.open_connection(args.bind, args.port)
            writer.write(b"JOIN\n")
            await writer.drain()
            greeting = await reader.readline()
            peers.append((reader, writer, greeting))
            require(greeting == b"ID %d\n" % seat, f"wrong greeting on P{seat}")
        for seat, (reader, writer, greeting) in enumerate(peers, 1):
            writer.write(SUBSCRIBE + (b"FLAGS\nCELLS\nMOVIES\n" if earned else b""))
            await writer.drain()
            tasks.append(asyncio.create_task(receive(reader, greeting, folder/f"peer-{seat}.log")))
        tasks.append(asyncio.create_task(pump(peers)))
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            if not task.done():
                task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for _, writer, _ in peers:
            writer.close()
        await asyncio.gather(*(w.wait_closed() for _, w, _ in peers), return_exceptions=True)


def stage(source, folder):
    """Keep the original generation, including any interrupted OSET1, for replay."""
    origin, base = earned_entry(source)
    files = companions(source)
    before = folder/"before"
    before.mkdir()
    for name in (*files, *DEPARTURE):
        shutil.copyfile(source/name, before/name)
    game, tick = earned_entry(before)
    require(game.snapshot == origin.snapshot and tick == base and
            companions(before) == files == companions(source), "campaign changed during staging")
    for name in files:
        shutil.copyfile(before/name, folder/name)
    require(companions(folder) == files, "incomplete Story copy")


def observe_launch(folder, env, level):
    require(env["OSO_EXPECT_MAP"] == level and env["OSO_HEALTH_TRANSFER"] == "1"
            and env["OSO_PLAYERS"] == "4" and not any(k.startswith("OSO_TEST_") for k in env),
            "wrong host profile")
    base = env["OSO_TICK_BASE"]
    credits = None if level == "End_10" else f"{base} End_10 Staff_10 1 1"
    require(level in ("End_10", "Staff_10") and env.get("OSO_CREDITS_ENTRY") == credits,
            "unexpected or unearned credits child")
    row = [level, env["OSO_TICK_BASE"], env["OSO_ENTRY"], env["OSO_HEALTH_ENTRY"],
           env["OSO_HEALTH_EPOCH"], env.get("OSO_CREDITS_ENTRY")]
    with (folder/"launch.log").open("a", encoding="ascii") as log:
        print(json.dumps(row), file=log)


def record(source):
    if source is not None:
        source = Path(source)
        earned_entry(source)
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    binary, rules = digest(exe), digest(RULES)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    mode = "ending-resume" if source is not None else "diagnostic-start"
    folder = Path(tempfile.mkdtemp(prefix=mode+"-handoff-", dir=base))
    print("Ending evidence", folder, flush=True)
    if source is None:
        (folder/DIAGNOSTIC).write_text("Private direct End_10 start; no earned credit.\n", encoding="ascii")
    else:
        stage(source, folder)

    original = host.next_map
    trace = host.engine_trace

    def observe_engine(env, root, level, *args):
        if source is not None:
            observe_launch(folder, env, level)
            env["OSO_ENTRY_TRACE"] = "1"
        return trace(env, root, level, *args)

    def observe(root, route, permission=None):
        # next_map consumes transition-entry; the following engine clears
        # exit-proof. Copy their native bytes before either operation.
        if source is None:
            before = folder/"before"
            before.mkdir()
            for name in ("campaign.json", "campaign.json.recovery", "campaign.json.ending"):
                if (folder/name).exists():
                    shutil.copyfile(folder/name, before/name)
        else:
            shutil.copyfile(root/"checkpoint-state.entry", folder/"checkpoint-state.entry")
        for name in DEPARTURE:
            if (root/name).exists():
                shutil.copyfile(root/name, folder/name)
        return original(root, route, permission)

    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-ending-") as tmp:
        scratch = Path(tmp)
        for key in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "TMPDIR"):
            clean[key] = tmp
        with patch.dict(os.environ, clean, clear=True), patch.object(host, "next_map", observe), \
                patch.object(host, "engine_trace", observe_engine), \
                host.campaign_writer(folder/"campaign.json"), \
                (folder/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
            try:
                asyncio.run(asyncio.wait_for(run(scratch, folder, earned=source is not None), 390))
            finally:
                for name in FORBIDDEN:
                    if (scratch/name).is_file():
                        shutil.copyfile(scratch/name, folder/name)
                if source is not None:
                    final = folder/"final"
                    final.mkdir()
                    for name in ("checkpoint-state.entry", "checkpoint.log", "entry-update.log"):
                        if (scratch/name).is_file():
                            shutil.copyfile(scratch/name, final/name)
    require((binary, rules) == (digest(exe), digest(RULES)), "host or rules changed during recording")
    meta = dict(version=2 if source is not None else 1, mode=mode, host_sha256=binary,
                rules_sha256=rules, files=inventory(folder))
    (folder/"handoff.json").write_text(json.dumps(meta, indent=2), encoding="utf-8")
    print(json.dumps(audit(folder, source), indent=2))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("--record", action="store_true", required=True)
    cli.add_argument("--earned-from", type=Path)
    options = cli.parse_args()
    if os.name != "nt":
        cli.error("requires the Windows native host")
    record(options.earned_from)
