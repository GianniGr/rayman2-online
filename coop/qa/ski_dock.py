"""Fresh Ski_10 Story: P2 alone crosses the net and opens #54; all four vote.

python -B -m qa.ski_dock --record [--ticks 4200]
python -B -m qa.ski_dock --capture PATH [--diagnose]

Only --record starts a private host. No tow shot or campaign transfer.
"""
import argparse
from collections import defaultdict
import json
import math
from pathlib import Path

from qa import ski_entry as entry, ski_rescue as rescue, ski_ride as ride
from qa.grapple_script import require
from qa.shell_flight import pose, rows
from qa.ski_entry import MAP, LOCK, FIRE, JUMP, MODEL, active, entity, xyz


MODE = "story-ski-dock-p2"
SCOPE = "Fresh Ski_10 Story diagnostic: P2 dock through #55 release; no campaign transfer credit."
SEAT = "SKI_DOCK_SEAT"
OPEN = ("eProc_ForceActivationZDE", -1)
UNLOCK = [("eFunc_DistanceToPerso", -1), ("eCond_Lesser", 1), ("eCond_CollideWithGround", 1),
          ("eCond_Et", 1), ("eCond_IsInComport", 1), (SEAT, 2), ("eCond_Et", 1)]
CAGE_POS = (8.71073, -32.0649, -27.0276)


def feedback(frame):
    """Project P2's own XYZ, HP, echo, yaw and pose onto the r7 pilot's inputs."""
    state, world, keys = frame["STATE"], frame["WORLD"], frame["KEYS"].copy()
    keys[0::4], keys[1::4] = keys[1::4], keys[0::4]
    return dict(frame, STATE=state[4:]+state[3:4]+state[:3], WORLD=[world[1], world[0], *world[2:]], KEYS=keys)


class Approach(entry.Approach):
    def __init__(self, profile=entry.PROFILE, arm="neutral", *, waiting=()):
        super().__init__(profile, arm, revision=7, waiting=waiting)

    def command(self, t, frame):
        # Guests settle directly on the bridge. Let the fixed hero finish
        # the automatic entry flight before the guest leaves the spawn.
        if "bridge" not in self.reached:
            hero = int(frame["KEYS"][8])
            if not hero or hero >> 16 not in entry.GROUND or float(frame["STATE"][6]) > -23:
                return ride.IDLE, 0
        cage = entity(frame, 54)
        if (not active(cage, entry.CAGE) or int(cage[4]) <= 0 or frame["SCENE"] != ["0"]
                or frame.get("VEHICLE") != ["0"]*19 or active(entity(frame, 21), ride.SERPENT)):
            return ride.IDLE, 0
        masks, heading = super().command(t, feedback(frame))
        return (0, masks[0], 0, 0), heading


def approach(frames, proof):
    pilot = Approach()
    commands = {0: (ride.IDLE, 0)}
    for t, frame in frames.items():
        command = pilot.command(t, frame)
        if t % 3 == 0 and t < len(frames):
            commands[t] = command
    seen = proof["reached"] = pilot.reached
    guest = {t: feedback(f) for t, f in frames.items()}
    # The geometry helpers use pose()[0]. They do not consume actor #1 AI.
    cross = proof["crossing"] = entry.crossing(guest, seen)
    climb = proof["climb"] = entry.climb_progress(guest, seen)
    flight = proof["dock_flight"] = entry.dock_flight(guest, seen)
    require(all(name in seen for name in ("bridge", "lip", "jump", "release", "wall", "bend", "detach",
                                          "wall_jump", "wall_release", "over_deck", "dock", "fire_54")),
            "Incomplete P2 bridge, wall or dock approach")
    require(seen["bridge"] < seen["lip"] < seen["jump"] < seen["release"] < cross.get("repress", 0)
            < seen["wall"] < seen["bend"] < seen["detach"] < seen["wall_jump"] < seen["wall_release"]
            < flight.get("repress", 0) <= flight.get("diagonal", 0) < flight.get("south", 0)
            <= seen["over_deck"] <= flight.get("release", 0) <= seen["fire_54"]
            and seen["over_deck"] <= seen["dock"] < seen["fire_54"]
            and climb["side_before"] >= 6 and climb["side_after"] >= 4
            and climb["last"][0]-climb["first"][0] > 30 and "retap" not in flight
            and "hp_loss" not in cross and "hp_loss" not in flight, "Missing P2 traversal or glide")
    return commands


def movement(trace, frames, arm):
    """MOVE1 has this step's controller and the previous WORLD transform."""
    leases = arm["guest_leases"] = {}
    last = dict.fromkeys((2, 3, 4), 0)
    ground = {i: set() for i in last}
    for row in rows(trace.with_suffix(".movement.log")):
        tag, stamp, seat, actor, level, mask, mapped, applied, repeated, flags, clip, x, y, z = row
        t, i, lease = map(int, (stamp, seat, actor))
        require(tag == "MOVE1" and level == MAP and i in last and t == last[i]+1 and t in frames
                and lease > 0 and leases.setdefault(i, lease) == lease
                and mask == applied == frames[t]["KEYS"][i-1] and (mapped, repeated) == ("29439", "767"),
                f"Unbound guest movement at {t} P{i}")
        if t > 1:
            prev = frames[t-1]
            require(math.dist(tuple(map(float, (x, y, z))), pose(prev)[i-1]) < .001
                    and clip == prev["KEYS"][i+7], f"Wrong P{i} pre-step pose at {t}")
            if flags == "1":
                ground[i].add(t-1)
        last[i] = t
    require(set(last.values()) == {len(frames)} and len(set(leases.values())) == 3, "Incomplete guest steps")
    seen = arm["entry"]["reached"]
    axes = set()
    for row in rows(trace.with_suffix(".heading.log")):
        tag, stamp, seat, lease, level, key, gen, seq, heading, x, y = row
        t = int(stamp)
        if seat != "2" or not seen["lip"] <= t <= seen["dock"]:
            continue
        f = frames[t]
        require(tag == "HEADING1" and level == MAP and int(lease) == leases[2]
                and key == f["KEYS"][1] and [gen, seq] == f["SAMPLES"][2:4]
                and int(heading) == ride.HEADING and math.dist((float(x), float(y)), (0, 1)) < .001,
                f"Unbound P2 heading at {t}")
        axes.add(t)
    require({seen["jump"]-1, seen["dock"]} <= ground[2], "Missing supported takeoff or landing")
    for start, end in (("jump", "wall"), ("wall_jump", "dock")):
        ticks = range(seen[start], seen[end])
        require(not int(frames[ticks.start-1]["KEYS"][1]) & JUMP and any(
                t in axes and t not in ground[2] and int(frames[t]["KEYS"][1]) & JUMP
                and int(frames[t]["KEYS"][9]) >> 16 in (21, 22) for t in ticks),
                f"Missing driven P2 flight from {start}")
    return ground


def lock(calls, edges, frames, ground, proof):
    # The winning copy of the distance/ground/I2 subtree is evaluated
    # immediately before the seat marker. The outer AND returns afterwards.
    markers, opens = set(), []
    for (t, uid, rule), ops in calls.items():
        if any(name == SEAT for name, _ in ops):
            require((uid, rule) == (83, 2) and [v for name, v in ops if name == SEAT] == [2],
                    "Wrong #83 dock seat")
            i = ops.index((SEAT, 2))-UNLOCK.index((SEAT, 2))
            guard = entity(frames[t], 83)
            require(i >= 0 and ops[i:i+7] == UNLOCK and ops[i+7:] in (
                    [(entry.BIT, 0)], [(entry.BIT, 1), ("eProc_ChangeManyCustomBits", -1), OPEN])
                    and active(guard, ["Gen_MIC", "MIC_SuperCage"]) and math.dist(xyz(guard), LOCK) < .01
                    and t <= proof["hit"] and t in ground and math.dist(pose(frames[t])[1], LOCK) < 10,
                    f"Unbound #83 guest predicate at {t}")
            markers.add(t)
        if (uid, rule) == (83, 2) and OPEN in ops and t <= proof["hit"]:
            require(t in markers, "Unattributed #83 unlock")
            opens.append(t)
    require(opens and len(edges[83, 0]) == 1 and edges[83, 0][0][1:] == (1, 2)
            and edges[83, 0][0][0] <= opens[0] < proof["reached"]["fire_54"], "No native P2 #83 unlock")
    proof["unlocks"] = opens
    wake = [t for t, a, b in edges[54, 0] if (a, b) == (6, 2)]
    require(len(wake) == 1 and opens[0] <= wake[0] <= opens[0]+4 and wake[0] <= proof["reached"]["fire_54"]
            and edges[54, 0] == [(1, 1, 2), (1, 2, 6), (wake[0], 6, 2),
                                 (proof["hit"], 2, 3), (proof["hit"], 3, 7), (proof["hit"], 7, 8)],
            "Wrong protected cage wake or award")
    for t in range(1, proof["hit"]+1):
        points = pose(frames[t])
        require(all(math.dist(points[i], LOCK) > 10 for i in (0, 2, 3))
                and (t == 1 or math.dist(points[1], pose(frames[t-1])[1]) < 2),
                f"Competing hero or discontinuous P2 at {t}")
    return markers


def contacts(trace, frames, calls, proof):
    """Both points of cage HP must be accounted for by native material 10."""
    pending, hits = None, []
    for row in rows(trace.with_suffix(".impact.log")):
        if row[3] != "54":
            continue
        t = int(row[2])
        require(row[:2] == ["IMPACT", MAP] and row[4:6] == ["18", "22"] and row[7:] == ["10", "2", "1"],
                "Foreign #54 material or shooter")
        if row[6] == "CWRITE":
            require(pending in (None, t) and (not hits or t > hits[-1][1]), "Overlapping cage writes")
            pending = t
        else:
            require(row[6] == "CREAD" and pending is not None and 0 <= t-pending <= 4,
                    "No current #54 material write")
            hits.append((pending, t))
            pending = None
    reads = [(t, r) for (t, uid, r), ops in calls.items() if uid == 54
             for op in ops if op == ("eCond_HitByCollider", 1)]
    require(pending is None and len(hits) == 2 and hits[-1][1] == proof["hit"]
            and reads == [(t, 3) for _, t in hits], "Missing unique cage damage and break")
    for n, (_, t) in enumerate(hits):
        ops = calls[t, 54, 3]
        require(ops[:5] == [("eCond_HitByCollider", 1), ("eFunc_SubAndGetHitPoints", -1),
                            ("eFunc_Int", -1), ("eFunc_GetColliderReal", -1), ("eCond_Greater", 1-n)],
                f"Wrong native #54 damage at {t}")
    for t in range(1, proof["hit"]+1):
        cage = entity(frames[t], 54)
        require(active(cage, entry.CAGE) and math.dist(xyz(cage), CAGE_POS) < .01
                and int(cage[4]) == sum(t < hit for _, hit in hits), f"Unexpected #54 HP at {t}")
    return hits


def pool_tracks(folder):
    """Pool serials differ from SHOT serials. Bind by slot and both clock edges."""
    path, = folder.glob("*.pool.log")
    pending, seen, tracks = [], set(), {}
    current = None
    for kind, visit, *fields in rows(path):
        key = (visit, fields[0]) if fields else None
        if kind == "SPAWN" and tuple(fields[2:]) == MODEL:
            require(key not in seen and current is None, "Overlapping or reused projectile")
            seen.add(key)
            current, slot, start, points = key, int(fields[1]), None, []
        elif kind in ("PLACE", "RETIRE") and key in seen:
            require(current == key, "Retired projectile reused")
            pending.append((kind, fields))
        elif kind == "FRAME" and current is not None:
            t = int(fields[0])
            require(visit == current[0] and len(pending) == 1, "Missing or duplicate projectile step")
            event, values = pending.pop()
            if start is None:
                start = t
            if event == "PLACE":
                points.append((t, tuple(map(float, values[2:5]))))
            else:
                tracks[slot, start, t] = points
                current = None
        elif kind == "END":
            require(current is None, "Interrupted projectile visit")
    require(current is None and len({v for v, _ in seen}) == 1, "Incomplete projectile visit")
    return tracks


def shots(folder, frames, events, lease, hits, markers, proof):
    tracks = pool_tracks(folder)
    lifetime = defaultdict(list)
    for row in events:
        require(len(row) == 12 and row[3] in ("ALLOC", "RELEASE"), "Bad shot record")
        lifetime[int(row[5])].append(row)
    signed = [pair for pair in lifetime.values() if any(
        tuple(r[10:]) == MODEL or r[9] == "1" for r in pair)]
    require(len(signed) == len(tracks) == 2, "Expected exactly two direct P2 projectiles")
    proof["shots"] = []
    after = proof["reached"]["fire_54"]
    for pair, (end, hit) in zip(signed, hits):
        alloc, release = pair
        launch, slot, serial = map(int, (alloc[2], alloc[4], alloc[5]))
        require(alloc[3] == "ALLOC" and serial > 0 and tuple(alloc[10:]) == MODEL
                and alloc[6:10] == ["0", "2", str(lease), "1"] and after < launch < end
                and release == ["SHOT", MAP, str(end), "RELEASE", *alloc[4:10], "_", "_"],
                "Wrong P2 projectile owner, lease or lifetime")
        taps = [t for t in range(after, launch+1) if int(frames[t]["KEYS"][1]) == FIRE
                and frames[t-1]["KEYS"][1] == "0" and frames[t]["SAMPLES"][2] == "2"
                and int(frames[t]["SAMPLES"][3]) > 0]
        require(len(taps) == 1 and launch-taps[0] <= 24 and all(
                t in markers for t in range(taps[0]-1, hit)), "Unsigned or unprotected P2 shot")
        path = tracks.get((slot, launch, end), [])
        require(len(path) >= 3 and path[-1][0] == end-1 and all(t == launch+i and all(map(math.isfinite, p))
                for i, (t, p) in enumerate(path)) and math.dist(path[0][1], pose(frames[launch])[1]) < 3
                and all(0 < math.dist(a, b) <= .42 for (_, a), (_, b) in zip(path, path[1:]))
                and math.dist(path[-1][1], CAGE_POS) < 4+math.dist(path[-2][1], path[-1][1])
                and math.dist(path[0][1], CAGE_POS) > math.dist(path[-1][1], CAGE_POS)+2,
                "Missing continuous P2 projectile travel to #54")
        proof["shots"].append(dict(seat=2, lease=lease, fire=taps[0], launch=launch, slot=slot,
                                   serial=serial, release=end, material=10, hit=hit))
        after = hit
    proof["cage"] = proof["shots"][-1]


def verify(folder, frames, arm):
    trace, = folder.glob("*.trace")
    events, edges = rescue.timeline(trace, frames, arm)
    proof = arm["entry"] = dict(revision=7)
    commands = approach(frames, proof)
    ground = movement(trace, frames, arm)
    require(arm["serpent_edges"] == [(1, 1, 3)] and all(
            r[4:7] == ["19", "42", "0"] for r in events if r[0] == "EDGE" and r[3] == "83"),
            "Unexpected tow or wrong #83")
    calls = defaultdict(list)
    for level, stamp, actor, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        t, uid = int(stamp), int(actor)
        require(level == MAP and 1 <= t <= len(frames)+1, "Foreign AI clock")
        if uid in (54, 55, 56, 58, 83) or name == SEAT:
            calls[t, uid, int(rule)].append((name, int(value)))
    proof["cage_edges"] = edges[54, 0]
    proof["dock_seats"] = sorted({v for (_, uid, r), ops in calls.items() if (uid, r) == (83, 2)
                                  for name, v in ops if name == SEAT})
    breaks = [t for t, a, b in edges[54, 0] if (a, b) == (2, 3)]
    require(len(breaks) == 1, "Missing unique #54 break")
    proof["hit"] = broken = breaks[0]
    markers = lock(calls, edges, frames, ground[2], proof)
    hits = contacts(trace, frames, calls, proof)
    projectiles = [r for r in rows(folder/"shot.log") if r[:2] == ["SHOT", MAP]]
    shots(folder, frames, projectiles, arm["guest_leases"][2], hits, markers, proof)
    require(("eProc_DesactivateObject", -1) in calls[1, 56, 1], "Missing #56 deactivation")
    proof["activate"] = [t for (t, uid, r), ops in calls.items()
                         if (uid, r) == (56, 1) and ("eProc_ActivateObject", -1) in ops]
    proof["active_serpent"] = next((t for t, f in frames.items() if active(entity(f, 21), ride.SERPENT)), None)
    movie = [(t, 55, a, b) for t, a, b in edges[55, 0]]
    entry.dialogue(frames, proof, movie, edges[58, 0], calls, broken, None, projectiles, shared=True, tow=False)
    arm["scene"] = rescue.scene(events, edges, arm, dock=True)
    first, stop, _ = arm["scene"]
    require(broken+2 == first and stop+12 <= len(frames), "Missing #55 onset or post-release controls")
    no, blocked = rescue.native(trace, arm, through=len(frames))
    rescue.party(frames, arm, dock=True)
    parked = pose(frames[first])[1:]
    require(all(pose(frames[t])[1:] == parked and all(t in steps for steps in ground.values())
                for t in range(first, stop+1)),
            "Guest moved during #55 playback")
    clock = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(clock == [["LEVEL", str(t), str(t), MAP] for t in frames], "Broken native/wire clock")
    logs = rescue.delivery(folder, frames, arm, commands=commands, heading_seat=2, through=len(frames))
    rescue.votes(folder, frames, arm, logs, no, blocked)
    arm["award"] = dict(key=852, tick=broken)


def record(ticks=4200):
    return rescue.record_story(ticks, MODE, SCOPE, pilot_factory=Approach, heading_seat=2)


def inspect(folder):
    return rescue.inspect_story(folder, MODE, SCOPE, verify)


def audit(folder):
    result = inspect(folder)
    require(result["passed"], result.get("error"))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = cli.add_mutually_exclusive_group(required=True)
    source.add_argument("--capture", type=Path)
    source.add_argument("--record", action="store_true")
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--diagnose", action="store_true")
    args = cli.parse_args()
    if args.ticks is not None and not args.record:
        cli.error("--ticks requires --record")
    report = inspect(args.capture or (record() if args.ticks is None else record(args.ticks)))
    print(json.dumps(report, indent=2))
    if not report["passed"] and not args.diagnose:
        raise SystemExit(1)
