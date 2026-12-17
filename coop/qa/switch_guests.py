"""Verify a native P2 switch hit with two startup guests or one fresh late guest."""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import shutil
import sys
import tempfile
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from qa.rejoin_live import check, launch
from qa.switch_guest_trace import late_binding, verify_late
from qa.switch_live import ACTOR, active_switch, feedback_route, observe, rows, verify_hit


def separation(world, seats, start, end, hit):
    """Measure distance in the ground plane. This does not identify loaded sectors."""
    check(seats in ({3}, {3, 4}) and start <= end and hit <= end, "Invalid separation window")
    frames = {}
    for r in rows(world):
        if r[0] not in ("STATE", "EXTRA", "LIFE", "OWNERS", "WORLD"):
            continue
        t = int(r[1])
        if min(start,hit) <= t <= end:
            frame = frames.setdefault(t, {})
            check(r[0] not in frame, f"Duplicate {r[0]} at {t}")
            frame[r[0]] = r[2:]
    minimum = {s: math.inf for s in seats}
    roster = None
    expected = sum(1 << (s-1) for s in seats)
    for t in range(min(start,hit), end+1):
        f = frames.get(t, {})
        check(len(f) == 5, f"Incomplete separated guest frame at {t}")
        if t >= hit:
            check(active_switch(f["WORLD"]), f"Lost active switch at {t}")
        if t < start:
            # The late guest is still loading. Its new lease may start
            # between the first publication and the first guest commit.
            continue
        extra, state = f["EXTRA"], f["STATE"]
        owners = tuple(map(int, f["OWNERS"]))
        if roster is None:
            roster = owners
        check(len(owners) == 4 and owners == roster and len(set(owners)-{0}) == 2+len(seats)
              and all(owners[s-1] > 0 for s in (*seats, 1, 2)), f"Guest roster changed at {t}")
        check(len(extra) == 11 and len(state) == 7 and int(extra[0]) == expected and state[3] == "1"
              and not int(f["LIFE"][0]) & (expected | 2), f"Missing or dead player at {t}")
        for seat in seats:
            offset = 1 + (seat-3)*5
            coords = tuple(map(float, state[4:7]+extra[offset:offset+3]))
            distance = math.dist(coords[:2], coords[3:5])
            hp, maximum = map(int, extra[offset+3:offset+5])
            check(len(coords) == 6 and all(map(math.isfinite, coords)) and distance >= 20
                  and 0 < hp <= maximum, f"Invalid or nearby P{seat} at {t}")
            minimum[seat] = min(distance, minimum[seat])
    return dict(start=start, end=end, minimum_xy=minimum)


def verify_late_readback(logs, result):
    """Check recovery on the clean build without claiming native guest door edges."""
    world, = logs.glob("*.world.log")
    hit = verify_hit(result)
    joined, applied = late_binding(hit, rows(world), rows(logs/"late.commit"), rows(logs/"late.log"))
    check(len(applied) >= 10, "Insufficient late readbacks")
    return dict(first_wire=hit, first_commit=joined, first_applied=min(applied), samples=len(applied),
                separated=separation(world, {3}, joined, max(applied), hit))


def verify(logs, result, crossing=None):
    world, = logs.glob("*.world.log")
    host = {}
    for r in rows(world):
        if r[0] != "WORLD" or r[5] != "0":
            continue
        for item in r[6:]:
            actor = item.split(",")
            if actor[:3] == ACTOR and len(actor) == 10 and int(actor[-1]) & 1:
                host[int(r[1])] = (int(actor[-1]) >> 1) & 1
    wire = verify_hit(result)
    check(set(host.values()) == {0, 1}, "Missing host switch values")
    shared = set(host)
    seats = set()
    for i in (1, 2):
        ticks = set()
        assigned = set()
        changes = []
        prior = 0
        for r in rows(logs / f"guest-{i}.log"):
            if r[:2] != ["SWITCH_APPLY","Morb_20"] or r[4:6] != ["28","6"]:
                continue
            tick, seat, uid, index, received, before, after = map(int, r[2:])
            check(before in (0, 1) and tick >= prior and host.get(tick) == received == after,
                  f"Guest {seat} disagrees with host at tick {tick}")
            prior = tick
            if before != after:
                changes.append((tick, before, after))
            ticks.add(tick)
            assigned.add(seat)
        check(len(assigned) == 1, "Missing guest switch readback or seat changed")
        check(len(changes) == 1 and changes[0][1:] == (0, 1) and changes[0][0] >= wire,
              f'Expected one native guest switch change, got {changes}')
        seats.update(assigned)
        shared &= ticks
    check(seats == {3, 4}, "Missing guest seats")
    first = min(t for t, value in host.items() if value)
    before = sum(t < first and host[t] == 0 for t in shared)
    after = sum(t >= first and host[t] == 1 for t in shared)
    check(min(before, after) >= 10, "Insufficient paired guest switch samples")
    check(first == wire, 'Host switch publication does not match the confirmed impact')
    start = sorted(t for t in shared if t < first)[-10]
    end = max(shared)
    if crossing:
        check(crossing["hit"] == first, "Mismatched passage")
        for t in (crossing["crossing"], crossing["beyond"]):
            check(any(t-6 <= w < t for w in shared) and any(t < w <= t+6 for w in shared),
                  f"Missing paired switch readback around passage at {t}")
    return dict(native_hit=result['activations'][0]['tick'], first_wire=first, before=before, after=after,
                separated=separation(world, seats, start, end, first))


async def run(folder, logs, late=False, passage=False, readback=False):
    jobs = []
    clean = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    guests = ("late",) if late else ("guest-1", "guest-2")

    async def join(port):
        for name in guests:
            env = dict(clean, OSO_SWITCH_APPLY_LOG=str(logs/f"{name}.log"),
                       OSO_SWITCH_RULE_LOG=str(logs/f"{name}.rules.log"),
                       OSO_SWITCH_EDGE_LOG=str(logs/f"{name}.edges"))
            jobs.append(launch(folder/name, port, env))

    host_env = dict(clean, OSO_AI_WATCH="28", OSO_SHOT_LOG=str(logs/"shot.log"),
                    OSO_IMPACT_LOG=str(logs/"impact.log"), OSO_SWITCH_BITS_LOG=str(logs/"switch-bits.log"))
    try:
        with patch.dict(os.environ, host_env, clear=True):
            route = dict(players=2, on_late=join) if late else dict(players=4, on_connected=join)
            if passage:
                from world.door_passage import Approach, verify_passage
                route["after_hit"] = Approach()
            result = await asyncio.wait_for(feedback_route(logs, folder, **route), 110)
        (logs/"host-result.json").write_text(json.dumps(result, indent=2))
        check(len(jobs) == len(guests), "Missing guest launch. Check the host switch evidence.")
        check(all(job.wait(timeout=80) == 0 for job in jobs), "Guest engine did not finish")
        if late:
            shutil.copyfile(folder/"late"/"commit", logs/"late.commit")
            proof = verify_late_readback(logs, result) if readback else verify_late(logs)
            (logs/"late.json").write_text(json.dumps(proof, indent=2))
            print("PASS separated late P3 readback" if readback else "PASS late P3 switch, door and fan rules", proof)
        else:
            proof = verify(logs, result)
            (logs/"paired.json").write_text(json.dumps(proof, indent=2))
            print("PASS native switch readback",proof)
            if passage:
                crossing = verify_passage(logs, result)
                verify(logs, result, crossing)
                (logs/"passage.json").write_text(json.dumps(crossing, indent=2))
                print("PASS P2 doorway crossing on host", crossing)
    finally:
        for job in jobs:
            if job.poll() is None:
                job.terminate()
                job.wait(timeout=5)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--late", action="store_true",
                     help="Launch a fresh P3 only after P2 sees the switch active. Requires guest rule tracing.")
    mode.add_argument("--passage", action="store_true",
                      help="Drive P2 through the activated doorway and verify the host trajectory.")
    mode.add_argument("--late-readback", action="store_true",
                      help="Verify separated P3 switch recovery without guest rule tracing.")
    cli.add_argument("--check", type=Path, help="Recheck an evidence folder offline. Never launch a game.")
    args = cli.parse_args()
    if args.check:
        world, = args.check.glob("*.world.log")
        result = observe(args.check, world, feedback=True)
        if args.late_readback:
            print(verify_late_readback(args.check, result))
        elif args.late:
            print(verify_late(args.check))
        else:
            from world.door_passage import verify_passage
            crossing = verify_passage(args.check, result) if args.passage else None
            print(verify(args.check, result, crossing))
            if crossing:
                print(crossing)
        sys.exit(0)
    evidence = ROOT/"buildlogs"/"evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    late = args.late or args.late_readback
    prefix = "switch-late-" if late else "switch-passage-" if args.passage else "switch-guests-"
    logs = Path(tempfile.mkdtemp(prefix=prefix, dir=evidence))
    print("Evidence",logs,flush=True)
    from qa.puzzle_capture import capture
    with tempfile.TemporaryDirectory(prefix=prefix) as work, capture(logs, "late" if late else "paired"):
        asyncio.run(run(Path(work),logs,late=late,passage=args.passage,readback=args.late_readback))
