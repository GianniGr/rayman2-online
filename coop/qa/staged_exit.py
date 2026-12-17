"""Four real input peers: earned Learn_30 marker 48 -> P2 at #73 -> Learn_31.

python -B -m qa.staged_exit --record
python -B -m qa.staged_exit --audit buildlogs/evidence/staged-exit-...

Only --record launches a private host. Use the existing four-seat CP2, not a
map override or a synthetic spawn. The pilot sees only shared socket frames.
An audit replays the pilot and reads the native receipts, never summary.json.
"""
import argparse
import asyncio
import json
import math
import os
import tempfile
from pathlib import Path
from unittest.mock import patch

from qa import learn30_exit as forest
from qa.controls_live import Frame, IDLE, ROOT, check
from qa.parallel_live import HOST, host_hash


EVIDENCE = ROOT / "buildlogs/evidence"
GATE = EVIDENCE / "learn30-gate-l391ylxm"
LIMIT = 4800
PROFILE = (73, 27, 38, 0)


def controller(visit, path, clock, frames, trigger):
    """Resolve actor-local EDGE and AI times using only the source LEVEL clock."""
    end = visit["boundary"]["tick"]
    wire = {clock[t]: t for t in frames}
    # forest.native_exit already checked I1 -> I3 -> I5 -> I4 -> I2,
    # unique active contact, the P2 receipt, selector and sole map request.
    edges = [local for _, local, key in visit["rows"] if key[1:5] == PROFILE]
    check(len(edges) == 4 and all(local in wire for local in edges), "Wrong #73 clock")
    init, entry, spawn, finish = (wire[local] for local in edges)
    check(init <= entry == trigger <= spawn < finish <= end, "Out-of-order staged exit")
    events = {}
    owners = []
    with path.with_suffix(".trace.ai").open() as stream:
        for line in stream:
            level, local, actor, rule, node, value = line.split()
            check(level.lower() == forest.SOURCE, "Mixed AI visits")
            if actor == "73":
                t = wire.get(int(local))
                check(t is not None, "Unbound controller clock")
                if node == "PORTAL_RANGE_SEAT":
                    owners.append((t, rule, value))
                events.setdefault((t, int(rule)), []).append((node, int(value)))

    def select(t, *names):
        return [(name, value) for name, value in events.get((t, 1), ()) if name in names]

    check(owners == [(trigger, "1", "2")], "Missing unique P2 range receipt")
    expected = [("eCond_Ou", 1), ("eFunc_GenerateObject", -1), ("eCond_Alw_IsMine", 1),
                ("eProc_ChangeComport", -1), ("eProc_ChangeComportReflex", -1)]
    check(select(spawn, *(op for op, _ in expected)) == expected, "Missing eligible owned launch")
    for t in range(spawn+1, finish+1):
        check(select(t, "eCond_Alw_IsMine") == [("eCond_Alw_IsMine", 1)],
              f"Lost or unobserved child at {t}")
    check(select(finish, "eCond_Equal", "eProc_ChangeMyComport")[:2] ==
          [("eCond_Equal", 1), ("eProc_ChangeMyComport", -1)], "Missing I4 completion test")
    check(select(end, "eProc_SetUsedExitIdentifier", "eProc_SetHitPointsInit") ==
          [("eProc_SetUsedExitIdentifier", -1), ("eProc_SetHitPointsInit", -1)],
          "Wrong exit or HP prefix")
    return spawn, finish


def child_track(path, visit, clock, spawn, finish):
    """Unroll delta PLACE samples; a recycled rank is not the same child."""
    serial = rank = position = None
    track = {}
    with path.with_suffix(".pool.log").open() as stream:
        for line in stream:
            kind, revision, *fields = line.split()
            if revision == "1" and serial is None:  # bootstrap Menu
                continue
            check(revision == "2" and kind in ("SPAWN", "PLACE", "FRAME", "RETIRE"), "Incomplete pool")
            if kind == "SPAWN":
                uid, slot, family, model = fields
                if (family, model) == ("rayman", "ARG_Rayseau"):
                    check(serial is None and int(uid) > 0 and 0 <= int(slot) < 1024, "Ambiguous ride")
                    serial, rank = uid, int(slot)
                elif serial:
                    check(uid != serial and int(slot) != rank, "Reused ride slot")
            elif kind == "FRAME":
                t = int(fields[0])
                check((t < spawn) == (serial is None), "Child allocated outside I5")
                if t >= spawn:
                    check(position and t == spawn+len(track), "Missing ride sample")
                    track[t] = position
                    if t == finish:
                        break
            elif kind == "PLACE" and fields[0] == serial:
                position = tuple(map(float, fields[2:]))
                check(fields[1] == "0" and len(position) == 3 and all(map(math.isfinite, position)),
                      "Invalid child placement")
            elif kind == "RETIRE" and fields[0] == serial:
                raise RuntimeError("Retired ride child")
    check(finish in track, "Truncated ride")
    actor = 65537+rank
    edges = [(line, key[2:]) for line, local, key in visit["rows"]
             if key[1] == actor and clock[spawn] <= local <= clock[finish] and not key[4]]
    controller_end, = [line for line, _, key in visit["rows"] if key[1:] == (*PROFILE, 4, 2)]
    # ALW_Rayseau1, Learn_30 I3: the DSG4=true assignment at 0xddd03
    # immediately precedes I3 -> I9. Reject the controller's loss fallback.
    check(edges and edges[0][1][-2] == 1 and all(edge[:3] == (0, 11, 0) for _, edge in edges)
          and all(a[-1] == b[-2] for (_, a), (_, b) in zip(edges, edges[1:]))
          and edges[-1][1][-2:] == (3, 9) and edges[-1][0] < controller_end,
          "Missing Rayseau completion")
    return int(serial), actor, track


def ride(frames, track):
    """Controller can run before or after the child; only allow one step of lag."""
    spawn, finish = min(track), max(track)
    origin = track[spawn]
    check(min(math.dist(origin, frames[t].xyz[1]) for t in (spawn-1, spawn)) < .6,
          "Child did not start at P2")
    moving = 0
    for t in range(spawn+1, finish+1):
        frame = frames[t]
        check(all(math.dist(frame.xyz[j], track[t]) > 10 for j in (0, 2, 3)), "Wrong rider")
        check(min(math.dist(frame.xyz[1], track[k]) for k in (t-1, t)) < .12,
              f"P2 detached from Rayseau at {t}")
        if t >= spawn+8:
            check(frame.held == IDLE, "Manual input during ride")
            moving += math.dist(frame.xyz[1], frames[t-1].xyz[1]) > .01
    check(moving >= 8 and math.dist(origin, frames[finish].xyz[1]) > 5,
          "No sustained native travel")
    return moving


def lease(path, frames, clock, start, finish):
    """MOVE1 records the actual clone generation before mechanics, not the socket ID."""
    actor = None
    expected = start
    wire = {clock[t]: t for t in range(start, finish+1)}
    with path.with_suffix(".movement.log").open() as stream:
        for line in stream:
            fields = line.split()
            t = wire.get(int(fields[1]))
            if fields[2] != "2" or t is None:
                continue
            generation = int(fields[3])
            check(fields[0] == "MOVE1" and t == expected and fields[4].lower() == forest.SOURCE
                  and generation > 0 and actor in (None, generation)
                  and int(fields[5]) == int(fields[7]) == frames[t].held[1],
                  f"Lost P2 lease or controls at {t}")
            actor = generation
            expected += 1
    check(expected == finish+1, "Incomplete P2 lease")
    return actor


def analyze(folder, start, before):
    # Replay every timed input against the four-peer/host timeline. This also
    # checks the primary CP2 restore, actual movement through the course,
    # native request and EXIT, next-tick arrival, destination controls and
    # reopened revision 6 (entry bytes, source ledger and retained progress).
    check(start["seat"] == start["marker_seat"] == 2, "Expected P2 marker and driver")
    result = forest.analyze(folder, start, before)
    if not result["exit_tick"]:
        check(not result["complete"], "Completion without EXIT")
        return result
    first, end = start["base"]+1, result["exit_tick"]
    check(result["seat"] == result["exit"]["seat"] == 2 and result["exit"]["actor"] == 73
          and result["revision"] == 6 and result["arrival"] == end+1
          and not result["death"] and not result["placement"], "Wrong P2 handoff or commit")
    paths, visit, boundary, clock = forest.visits(folder, first, first+result["shared_ticks"]-1)
    check(boundary == end, "Changed departure")
    frames = {}
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), first):
            if t > end:
                break
            check(row["tick"] == t and row["level"] == forest.SOURCE, "Broken source timeline")
            frames[t] = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
    trigger = result["exit"]["trigger"]
    spawn, finish = controller(visit, paths[0], clock, frames, trigger)
    serial, actor, track = child_track(paths[0], visit, clock, spawn, finish)
    check(all(frames[t].held == IDLE for t in range(finish, end+1)), "Input at handoff")
    result.update(spawn=spawn, finish=finish, child=actor, serial=serial,
                  actor_generation=lease(paths[0], frames, clock, result["movement"]["ticks"][0],
                                         max(finish, end-1)),
                  ride_steps=ride(frames, track))
    return result


def audit(folder):
    start = json.loads((folder/"start.json").read_bytes())
    check(start["source"] == GATE.name and start["seat"] == 2 and start["limit"] == LIMIT,
          "Wrong staged exit manifest")
    manifest, before = forest.source_proof(folder.parent/GATE.name)
    check(all(start.get(k) == v for k, v in manifest.items()) and manifest["marker_seat"] == 2,
          "Changed marker provenance")
    return analyze(folder, start, before)


async def record():
    folder = Path(tempfile.mkdtemp(prefix="staged-exit-", dir=EVIDENCE))
    print("Evidence", folder, flush=True)
    pilot = forest.Pilot(2)
    result = dict(complete=False)
    try:
        start, before = forest.stage(GATE, folder)
        check(start["marker_seat"] == 2, "Expected P2 marker 48")
        start.update(seat=2, limit=LIMIT, host_sha256=host_hash(HOST))
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        with patch.dict(os.environ, clean, clear=True):
            await forest.attempt(folder, start, pilot)
        check(host_hash(HOST) == start["host_sha256"] and forest.route.hashes(GATE) == start["files"],
              "Host or source changed")
        result.update(analyze(folder, start, before))
        check(result["complete"], "Incomplete P2 staged exit")
    except BaseException as exc:
        result.update(complete=False, error=repr(exc), stop=pilot.stop, reached=pilot.reached,
                      target=pilot.course[pilot.leg][0], contact=pilot.contact, arrival=pilot.arrival)
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    return cli.parse_args(argv)


if __name__ == "__main__":
    args = parse_args()
    if args.record:
        asyncio.run(record())
    else:
        report = audit(args.audit)
        print(json.dumps(report, indent=2, allow_nan=False))
        check(report["complete"], "Incomplete P2 staged exit")
