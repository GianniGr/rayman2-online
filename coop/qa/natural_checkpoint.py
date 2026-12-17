"""Morb_00 native marker traversal and recovery, on a private Windows null renderer.

Only the deaths are injected. The game receives ordinary directional input,
and the mod detects overlap with the actual checkpoint object. This tests the
mod's proximity rule, not an original-game checkpoint script callback.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import live
from sync_live import stream
from net.checkpoints import Checkpoints

ROOT = Path(__file__).resolve().parents[1]
LEVEL = "Morb_00"
check = live.require


def run(checkout, executable):
    folder = Path(tempfile.mkdtemp(prefix="oso-marker-"))
    print("Probe directory", folder, flush=True)
    exe = Path(shutil.copyfile(executable, folder / "Rayman2.exe"))
    manager = Checkpoints(folder, LEVEL)
    route = folder / "route.txt"
    route.write_text("40 750 LEFT\n750 850 DOWN\n", encoding="ascii")
    empty = folder / "empty.txt"
    empty.touch()

    def launch(tag, script, frames, **options):
        env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        env.update(OSO_DIR=str(folder), OSO_CAMPAIGN="1", OSO_EXPECT_MAP=LEVEL,
                   OSO_LIFE_LOG=str(folder / "life.log"), OSO_RESTART="1", **options)
        subprocess.run([sys.executable, "-B", str(ROOT / "runtime.py"), str(checkout),
                        str(exe), str(folder / (tag + ".frames")), "--dx6", "--level", LEVEL,
                        "--input", str(script), "--frames", str(frames), "--timeout", "60"],
                       env=env, stdin=subprocess.DEVNULL, check=True)

    launch("route", route, 1400, OSO_TEST_DEATH="2", OSO_TEST_WIPE="1", OSO_TEST_WIPE_AT="1150")
    boundary = int((folder / "wipe.txt").read_text())
    states, worlds, life, _ = stream(folder)
    check(boundary == len(states) and life[boundary] == 3, "Missing wipe")
    check(manager.prepare(boundary), "Server rejected checkpoint")
    event = (folder / "checkpoint.log").read_text().splitlines()[-1].split()
    check(event[:3] == ["CAPTURE", "CP1", LEVEL] and event[-1] == "OVERLAP",
          "Expected an overlap checkpoint")
    saved = int(event[3])
    coords = tuple(map(float, event[4:10]))
    check(saved < min(t for t, mask in life.items() if mask), "Captured after a death")
    check(math.dist(states[saved][0], coords[:3]) < .01, "Saved location differs from hero")
    markers = [(math.dist(entity[5], coords[:3]), uid)
               for uid, entity in worlds[saved][3].items()
               if entity[:2] == ("GenCheckpoint", "CHR_CheckP")]
    check(markers and min(markers)[0] <= 1.501, "Live checkpoint object absent or too far")
    distance, ident = min(markers)
    check(any(math.dist(states[t][0], coords[3:]) < .01 for t in range(max(saved - 90, 1), saved)),
          "Second spawn not on the traversed path")
    launch("restore", empty, 360, OSO_TICK_BASE=str(boundary))
    check(manager.finish(), "Missing successful restore acknowledgement")
    states, worlds, life, _ = stream(folder)
    ticks = [t for t, (_, b) in states.items() if t > boundary and b is not None
             and life[t] == 0 and min(worlds[t][:2]) > 0]
    check(len(ticks) >= 300, "Both heroes must survive at least 300 ticks")
    first = ticks[0]
    error = math.dist(states[first][0] + states[first][1], coords)
    check(error < .01, "Restore pose mismatch")
    result = dict(exe_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(), level=LEVEL,
                  input=route.read_text().splitlines(), source="OVERLAP", checkpoint_id=ident,
                  distance=distance, capture_tick=saved, wipe_tick=boundary, restored_tick=first,
                  pair_error=error, alive_ticks=len(ticks), deaths_injected=True)
    (folder / "results.json").write_text(json.dumps(result, indent=2))
    print("PASS", result)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--checkout", type=Path, default=ROOT / "patched")
    cli.add_argument("--exe", type=Path, help="Override with a matching null renderer executable")
    args = cli.parse_args()
    run(args.checkout.resolve(), args.exe or args.checkout / "build/Release/Rayman2.exe")
