"""Audit first-visit Helic_30 steering with P2 holding Down after P1's capture.

Run python -B -m campaign.steering buildlogs/evidence/p2-combat-...
Uses existing host traces only. A passing window proves neither a boss kill
nor the direction actually shown on a graphical guest.
"""
import argparse
import json
import math
from pathlib import Path

from .compile_events import parse_trace, require


def audit(rows, life, world):
    # The first visit is aligned to world tick one. Never join a previous
    # life or a restarted engine to an incomplete stretch of movement.
    start = next((tick for _, tick, edge in rows
                  if edge[1:5] == (1, 0, 0, 0) and edge[-1] == 22), None)
    require(start is not None, "No P1 terminal AI22 transition")
    changes, sites, immediate = {}, set(), set()
    for line in life:
        p = line.split()
        if p[:1] == ["HOST_VIEW"]:
            tick, target, mask = map(int, p[1:])
            require(tick not in changes, "Duplicate host view transition")
            changes[tick] = target, mask
        elif p[:1] == ["DEATH_VIEW"] and p[2] == "1" and int(p[1]) >= start:
            site = tuple(map(int, p[3:]))
            sites.add(site)
            if int(p[1]) <= start + 1:
                immediate.add(site)
    samples, target, parts = [], (0, 0), {}
    keys = {"LIFE", "OWNERS", "SCENE", "STATE", "KEYS", "WORLD"}
    for line in world:
        p = line.split()
        if not p or p[0] not in keys:
            continue
        kind, tick = p[0], int(p[1])
        if tick < start:
            continue
        require(tick == start + len(samples), "Non-consecutive host samples")
        require(kind not in parts, "Duplicate host record")
        parts[kind] = p[2:]
        if kind != "WORLD":
            continue
        require(set(parts) == keys, "Incomplete host sample")
        target = changes.get(tick, target)
        held = parts["KEYS"]
        state = parts["STATE"]
        require(parts["OWNERS"] == ["1", "2", "0", "0"] and state[3] == "1",
                "Changed owners or missing P2")
        if (parts["SCENE"] != ["0"] or int(parts["LIFE"][0]) & 2 or
                int(parts["WORLD"][1]) <= 0 or int(held[1]) not in (2, 18)
                or int(held[9]) >> 16 in (140, 141, 142, 143)):
            break
        yaw = int(held[5])
        xy = tuple(map(float, state[4:6]))
        require(1 <= yaw <= 65536 and all(map(math.isfinite, xy)), "Invalid P2 motion")
        samples.append((xy, yaw, target == (2, 2)))
        parts.clear()
        if len(samples) == 240:
            break
    require(len(samples) >= 13, "No uninterrupted P2 steering after P1's terminal transition")
    def turn(i):
        delta = (samples[i][1] - samples[i-12][1] + 32768) % 65536 - 32768
        return abs(delta) * 360 / 65536
    peak = max(range(12, len(samples)), key=turn)
    travel = math.dist(samples[0][0], samples[-1][0])
    guarded = {(22, 0), (22, 5)} <= immediate and bool({(22, 103), (22, 127)} & immediate)
    followed = sum(sample[2] for sample in samples)
    # This route crosses the old camera roughly 15 units from P1. A short
    # walk, repeated circling, or one missing follow interval cannot pass.
    return dict(start=start, ticks=len(samples), p2_follow_ticks=followed,
                guarded_sites=sorted(sites), displacement=round(travel, 3),
                peak_turn_12=round(turn(peak), 2), peak_tick=start+peak,
                passed=guarded and followed == len(samples) and len(samples) >= 180
                and travel >= 16 and turn(peak) < 120)


def inspect(folder):
    traces = sorted(folder.glob("*.trace"))
    worlds = list(folder.glob("*.world.log"))
    require(traces and len(worlds) == 1, "Missing or ambiguous recordings")
    visits = parse_trace(traces[0].read_bytes())
    require(len(visits) == 1 and visits[0]["level"] == "Helic_30", "Expected first Helic_30 visit")
    boundary = visits[0]["boundary"]
    with traces[0].with_suffix(".life.log").open() as life, worlds[0].open() as world:
        rows = (line for line in world if not boundary or int(line.split()[1]) <= boundary["tick"])
        return audit(visits[0]["rows"], life, rows)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    try:
        result = inspect(cli.parse_args().folder)
    except (ValueError, OSError, IndexError) as error:
        cli.error(str(error))
    print(json.dumps(result, indent=2))
    raise SystemExit(0 if result["passed"] else 1)
