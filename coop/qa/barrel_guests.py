"""Verify the P2 barrel route on two native guests, with or without the operand probe."""
import argparse
import asyncio
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from qa.platform_sync import check_barrel
from qa.rejoin_live import launch
from qa.switch_live import rows
from world.barrel_route import drive, verify_route
from world.probe_carry import TARGETS
from world.profiles import require


LEVEL = "Cask_30"
IDENTITY = TARGETS[LEVEL].split(":")
NAMES = ("guest-1", "guest-2")


def verify(logs):
    native = verify_route(logs, LEVEL, IDENTITY, allow_clean=True)
    world, = logs.glob("*.world.log")
    guests = check_barrel(world, [logs/f"{name}.carry" for name in NAMES], owner=2)
    timing, = logs.glob("*.interaction.log")
    wire = {int(r[2]): int(r[1]) for r in rows(timing) if r[0] == "LEVEL"}
    first, release = wire[native["take"]], wire[native["release"]]
    require(first <= guests["last_held"] < release <= guests["first_release"] <= release + 12,
            "Guest samples do not cover the first P2 throw")
    seats = set()
    for name in NAMES:
        observed = set()
        ticks = []
        for row in rows(logs/f"{name}.commit"):
            require(len(row) == 5 and row[0] == "COMMIT" and row[3:] == [LEVEL, "0"],
                    "Expected the original guest visit")
            ticks.append(int(row[1]))
            observed.add(int(row[2]))
        # COMMIT samples every fifteenth tick. CARRY above checks the exact
        # applied ticks. Require independent commits spanning the same throw.
        require(len(observed) == 1 and ticks == sorted(set(ticks)) and
                any(first <= t <= guests["last_held"] for t in ticks) and
                any(guests["first_release"] <= t <= release + 60 for t in ticks),
                "Guest seat or committed throw interval missing")
        seats.update(observed)
    require(seats == {3, 4}, "Two independent native guest seats required")
    return dict(native=native, guests=guests, seats=sorted(seats))


async def capture(folder, logs, death=False):
    clean = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    jobs = []

    async def join(port):
        for name in NAMES:
            env = dict(clean, OSO_CARRY_LOG=str(logs/f"{name}.carry"),
                       OSO_PUZZLE_LOG=str(logs/f"{name}.puzzle"))
            jobs.append(launch(folder/name, port, env))

    try:
        env = dict(clean, OSO_AI_WATCH=IDENTITY[0], OSO_PUZZLE_LOG=str(logs/"host.puzzle"))
        if death:
            # Existing host-only diagnostic. P3 and P4 keep the visit alive
            # when P2 falls on step 120 and P1 dies during the module hold.
            env.update(OSO_TEST_DEATH="2", OSO_TEST_WIPE="1")
        with patch.dict(os.environ, env, clear=True):
            await asyncio.wait_for(drive(folder, logs, LEVEL, IDENTITY, on_connected=join), 110)
        require(len(jobs) == 2 and all(job.wait(timeout=80) == 0 for job in jobs),
                "Guest did not finish")
        for name in NAMES:
            shutil.copyfile(folder/name/"commit", logs/f"{name}.commit")
    finally:
        for job in jobs:
            if job.poll() is None:
                job.terminate()
                job.wait(timeout=5)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--offline", type=Path)
    cli.add_argument("--death", action="store_true", help="Force two deaths and verify P1 barrel recovery")
    args = cli.parse_args()
    folder = args.offline
    if not folder:
        root = ROOT/"buildlogs"/"evidence"
        root.mkdir(parents=True, exist_ok=True)
        folder = Path(tempfile.mkdtemp(prefix="barrel-death-" if args.death else "barrel-guests-", dir=root))
        print("Evidence", folder, flush=True)
        from qa.puzzle_capture import capture as capture_files
        with tempfile.TemporaryDirectory(prefix="barrel-guests-") as work, capture_files(folder, "death" if args.death else "cask"):
            asyncio.run(capture(Path(work), folder, death=args.death))
    if args.death:
        from world.puzzle_replay import verify_death
        print("PASS diagnostic P1 death and two guest dispenser cycles", json.dumps(verify_death(folder,NAMES)))
    else:
        print("PASS P2 throw and two native guest readbacks", json.dumps(verify(folder)))

