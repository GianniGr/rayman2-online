"""Offline Rhop_10 timing context. Positions never establish a collider writer.

python -B -m qa.rebound_chain buildlogs/evidence/diagnostic-razor-xrromda2
The final verdict is the ordinary razor_live audit, including its nonzero exit.
"""
import argparse
from collections import Counter, defaultdict
import math
from pathlib import Path

from campaign.compile_events import require
from qa import razor_live, razor_victory
from qa.projectile_heading import MODEL, records


BOMB = ("Bombe", "Alw_Bombe_Model")
EDGES = {MODEL: (5, 5, 0, 1, 2), BOMB: (13, 15, 0, 1, 3)}


def tracks(folder):
    """Match independent serial namespaces by ordered lifecycle, slot and model."""
    events, allocated, released = [], {}, {}
    for row in records(folder, "shot.log"):
        tag, level, t, action, slot, serial, _, seat, lease, _, family, model = row
        require(tag == "SHOT", "wrong allocation record")
        if level != "Rhop_10":
            continue
        tick, slot, serial = int(t), int(slot), int(serial)
        if action == "ALLOC":
            require(serial not in allocated, "duplicate shot serial")
            allocated[serial] = tick, slot, (family, model), int(seat), int(lease)
            events.append((tick, "SPAWN", serial))
        elif action == "RELEASE":
            require(serial not in released and allocated[serial][1] == slot, "bad release")
            released[serial] = tick
            events.append((tick, "RETIRE", serial))

    expected = Counter((t, 65537+slot, EDGES[model])
                       for t, slot, model, _, _ in allocated.values() if model in EDGES)
    observed = Counter((int(p[1]), int(p[3]), tuple(map(int, p[4:])))
                       for p in records(folder, "*.trace") if p[0] == "EDGE" and
                       p[2] == "Rhop_10" and tuple(map(int, p[4:])) in EDGES.values())
    require(expected == observed, "allocation/behavior edges differ")

    # Menu is revision 1 in these direct starts. FRAME closes the preceding
    # records, and PLACE is only emitted when the sampled position changes.
    pending, active, positions = [], {}, defaultdict(dict)
    index, previous = 0, None
    for kind, revision, *fields in records(folder, "*.pool.log"):
        if revision == "1":
            continue
        require(revision == "2" and kind in ("FRAME", "PLACE", "SPAWN", "RETIRE"),
                "expected one complete post-menu pool visit")
        if kind != "FRAME":
            pending.append((kind, fields))
            continue
        tick = int(fields[0])
        require(previous is None or tick == previous+1, "pool frame gap")
        previous = tick
        for action, (pool_id, *args) in pending:
            if action == "PLACE":
                positions[active[pool_id]][tick] = tuple(map(float, args[1:]))
                continue
            require(index < len(events), "extra pool event")
            t, event, serial = events[index]
            index += 1
            require((t, event) == (tick, action), f"lifecycle mismatch at {tick}")
            if action == "SPAWN":
                require(pool_id not in active and (int(args[0]), tuple(args[1:])) ==
                        allocated[serial][1:3], f"slot/model mismatch at {tick}")
                active[pool_id] = serial
            else:
                require(active.pop(pool_id) == serial, f"retirement mismatch at {tick}")
        pending.clear()
    require(not pending and index == len(events), "unfinished pool history")
    print(f"{len(events)} lifecycle rows, {sum(expected.values())} projectile/bomb edges aligned")
    return allocated, released, positions


def describe(folder, show_all):
    allocated, released, positions = tracks(folder)
    losses = {int(p[2]): p for p in records(folder, "combat.log") if p[3] == "20"}
    writes, reads, receipts = [], {}, {}
    for line in razor_victory.impact_lines(razor_live.one_file(folder, "*.trace")):
        p = line.split()
        if p[0] == "REBOUND":
            receipts[int(p[1])] = line
        elif p[3] == "20" and p[9] == "1":
            if p[6] == "WRITE":
                writes.append(int(p[2]))
            elif p[6] == "READ":
                reads[int(p[2])], writes = writes, []
    for tick, hit in losses.items():
        print(f"{tick}: COMBAT {hit[6]}->{hit[7]} owner={hit[10]}, writes={reads.get(tick)};",
              receipts.get(tick, "missing REBOUND"))

    # Descriptive only: a fast flat step marks a possible turn. List all shot
    # retirements in the two-tick neighborhood, with no best-match selection.
    print("Motion context only (SHOT serials, last common sample; no attribution):")
    for bomb, (start, slot, model, _, _) in allocated.items():
        if model != BOMB:
            continue
        end = released.get(bomb)
        if not show_all and not any(end in reads.get(t, []) for t in losses):
            continue
        path = positions[bomb]
        turn = next((t for t, pos in path.items() if t-1 in path and
                     pos[2] == path[t-1][2] and math.dist(pos, path[t-1]) > .68), None)
        print(f"bomb {bomb} slot={slot} alloc={start} fast_flat_step={turn} release={end}")
        if not turn:
            continue
        for serial, t in released.items():
            born, rank, kind, seat, lease = allocated[serial]
            if kind != MODEL or t not in (turn-1, turn):
                continue
            track = positions[serial]
            if t-1 not in track or t-1 not in path:
                print(f"  shot {serial}: no adjacent samples")
                continue
            distance = math.dist(track[t-1], path[t-1])
            print(f"  shot {serial} slot={rank} P{seat} lease={lease} alloc={born} "
                  f"release={t} separation@{t-1}={distance:.3f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--all", action="store_true", help="include every bomb")
    args = parser.parse_args()
    describe(args.folder, args.all)
    raise SystemExit(razor_live.main(["--capture", str(args.folder)]))
