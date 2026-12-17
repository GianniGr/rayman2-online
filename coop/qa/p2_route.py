"""Replay a Learn_10 P2 approach against native input and prior-position samples.

python -B -m qa.p2_route RECORDING [--require-approach]
No frame is sent to the game. A diagnostic camera bypass never certifies
normal guest steering. This check is independent of rescue and reward proof.
"""
import argparse
import json
import math
from pathlib import Path

from abilities.early_route import FIRST_CAGE, FIRE, verify_tutorial
from qa.grapple_script import require


def measure(frames, release, logs):
    start = frames[release - 1][3][1]
    best = math.dist(start, FIRST_CAGE)
    held = []
    reversals = []
    bank = crossing = attack = None
    clear = 0
    traveled = 0
    for i in range(release, len(frames)):
        tick, level, scene, players, applied, sent = frames[i]
        require(tick == i + 1 and level == "learn_10" and not scene, "Unexpected approach boundary")
        require(all(not applied[j] and not sent[j] for j in (0, 2, 3)), "Non-neutral peer")
        row = logs.get(tick)
        prior = frames[i - 1][3][1]
        require(row and row[2:5] == ["2", "2", "Learn_10"] and int(row[7]) == applied[1] and
                list(map(float, row[11:14])) == prior, "Native P2 input or transform mismatch")
        pos = players[1]
        step = math.dist(prior, pos)
        require(step < 1.5, "P2 discontinuity or respawn")
        traveled += step
        distance = math.dist(pos, FIRST_CAGE)
        best = min(best, distance)
        if bank is None and 12 < pos[0] < 20 and 299 < pos[1] < 306:
            bank = tick
        clear = clear + 1 if pos[0] < 12 else 0
        if crossing is None and clear >= 15:
            crossing = tick - clear + 1
        mask = applied[1]
        if mask & FIRE:
            if distance < 11.5:
                attack = tick
            break
        # Compare disjoint travel vectors while the exact same input is
        # held. This is measured motion, not proof of the camera position.
        if not held or held[-1][0] != mask:
            held = []
        held.append((mask, pos))
        if mask & 15 and len(held) >= 13:
            a, b, c = [held[j][1] for j in (-13, -7, -1)]
            u = (b[0] - a[0], b[1] - a[1])
            v = (c[0] - b[0], c[1] - b[1])
            m, n = math.hypot(*u), math.hypot(*v)
            if min(m, n) > .25 and u[0]*v[0]+u[1]*v[1] < -.5*m*n:
                reversals.append(tick)
                held = []
    return dict(release=release, bank=bank, cleared=crossing, first_fire_in_range=attack,
                closest=round(best, 3), travel=round(traveled, 3), reversals=reversals)


def verify(folder, require_approach=False):
    summary = json.loads((folder / "traversal.json").read_text())
    require(summary["learn_entry"] and summary["p2_rescue"] and not summary["follow"],
            "Expected independent P2 entry")
    release = verify_tutorial(folder)["release"]
    frames = [json.loads(line) for line in (folder / "frames.jsonl").read_text().splitlines()]
    trace, = folder.glob("*.trace")
    logs = {}
    with trace.with_suffix(".movement.log").open() as source:
        for line in source:
            row = line.split()
            if row[:1] == ["MOVE1"] and len(row) == 14 and row[2] == "2":
                tick = int(row[1])
                require(tick not in logs, "Duplicate P2 sample")
                logs[tick] = row
    result = measure(frames, release, logs)
    result["camera_bypass"] = summary.get("camera_bypass", False)
    if require_approach:
        require(not result["camera_bypass"] and result["cleared"] and result["first_fire_in_range"],
                "No normal P2 approach and applied shot")
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--require-approach", action="store_true")
    print(json.dumps(verify(**vars(cli.parse_args())), sort_keys=True))
