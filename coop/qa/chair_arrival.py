"""Offline Seat_11 single-rider arrival check. Run either or both captures:

python -B -m qa.chair_arrival buildlogs/map-matrix-NEW
python -B -m qa.chair_arrival buildlogs/evidence/intro-Seat_11-NEW

The idle matrix proves survival and placement. Only intro_live supplies
four-peer motion windows for checking independent input recovery.
"""
import argparse
import json
import math
from pathlib import Path
import sys

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from qa.controls_live import DIRECTIONS, Frame, IDLE, motion
from qa.opening_holds import IDLE_SCOPE, frames, invalid_number, one_file, unique_fields


LEVEL = "Seat_11"
LANDING = (189.446, -420.448, -218.919)
IDENTITIES = {1: (0, 0), 44: (28, 35), 50: (30, 39), 51: (30, 40)}
LABELS = {44: ["Gen_VIM", "VIM_Cine_fin_se"],
          50: ["new_chaise_russ", "BNT_SupportDuSi"],
          51: ["new_chaise_russ", "YLT_SiegeRusse"]}
# Native changes grouped by traversal, restricted to these four actors.
# Landing in AI 2/reflex 4 does not release the camera or the guests.
PATH = (
    ((1, 1, 1, 14), (44, 0, 1, 4)),
    ((1, 0, 1, 10), (1, 0, 10, 11), (1, 1, 14, 2)),
    ((51, 0, 1, 4), (1, 1, 2, 14), (1, 0, 11, 10), (51, 0, 4, 2),
     (1, 0, 10, 26), (1, 1, 14, 12), (50, 0, 1, 2)),
    ((44, 0, 4, 2),), ((50, 0, 2, 3),), ((51, 0, 2, 3),),
    ((1, 0, 26, 10), (1, 1, 12, 14), (1, 0, 10, 4), (1, 1, 14, 5), (1, 0, 4, 27)),
    ((1, 0, 27, 3), (1, 1, 5, 3)),
    ((1, 0, 3, 41), (1, 1, 3, 1), (1, 0, 41, 2), (1, 1, 1, 4)),
    ((44, 0, 2, 5),), ((44, 0, 5, 6),), ((44, 0, 6, 7),), ((44, 0, 7, 3),),
)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def chair_path(trace):
    changes = {}
    with trace.open(encoding="ascii") as stream:
        require(stream.readline().split() == ["VISIT", "1", LEVEL], "Expected VISIT 1 Seat_11")
        previous = 1
        for line in stream:
            kind, seq, level, *values = line.split()
            tick = int(seq)
            require(kind == "EDGE" and level == LEVEL and tick >= previous,
                    f"Unexpected visit, event or frame order: {line.strip()}")
            previous = tick
            actor, family, model, channel, start, end = map(int, values)
            if actor not in IDENTITIES or (actor == 1 and len(changes) == len(PATH) and tick not in changes):
                continue
            require((family, model) == IDENTITIES[actor], f"Wrong actor {actor} at {tick}")
            changes.setdefault(tick, []).append((actor, channel, start, end))
    require(tuple(map(tuple, changes.values())) == PATH, "Incomplete or different chair path")
    ticks = list(changes)
    require(ticks[:2] == [1, 2] and 548 <= ticks[-1] <= 720, f"Wrong arrival timing: {ticks}")
    return dict(ride_start=ticks[1], moving=ticks[2], support_end=ticks[4], chair_end=ticks[5],
                launch=ticks[6], landing=ticks[8], camera_end=ticks[-1])


def ride(t, row, xyz, path):
    entities = {int(v[0]): v for v in (s.split(",") for s in row["WORLD"][4:])}
    for uid, labels in LABELS.items():
        require(uid in entities and entities[uid][1:3] == labels, f"Wrong WORLD actor {uid} at {t}")
    riders = {}
    for entry in row.get("PLATFORM", [])[1:]:
        fields = entry.split(",")
        if fields[-1].startswith("R"):
            riders[int(fields[0])] = int(fields[-1][1:])
    aboard = path["ride_start"] <= t < path["launch"]
    require(not any(mask for uid, mask in riders.items() if uid != 51) and
            riders.get(51, 0) == int(aboard), f"Wrong chair passenger mask at {t}")
    if aboard:
        chair, support = (tuple(map(float, entities[i][6:9])) for i in (51, 50))
        require(all(int(entities[i][3]) & 5 == 4 for i in (50, 51)) and
                math.dist(chair, support) < 5 and math.dist(chair, xyz) < 1,
                f"Missing physical chair ride at {t}")
    if path["landing"] <= t:
        require(math.dist(xyz, LANDING) < .5, f"P1 missed the landing at {t}")


def life(path, timeline, release, idle, markers):
    """Native LIFE: simulation tick, dead, timer, grounded, safe neighbor, action."""
    ticks = len(timeline)
    samples, saved = {}, set()
    for line in path.read_text(encoding="ascii").splitlines():
        tag, seq, *values = line.split()
        # Checkpoint receipts share this log but put the map before the
        # publish key. These direct map starts have no prior tick offset.
        if tag == "MARKER_SAVE":
            require(seq == LEVEL and len(values) == 11, f"Malformed MARKER_SAVE: {line}")
            tick, actor, seat, mask, resumed = map(int, values[:5])
            anchor, prior = tuple(map(float, values[5:8])), tuple(map(float, values[8:]))
            require(tick > 0 and 1 <= actor <= 65536 and 1 <= seat <= 4 and mask == 15
                    and resumed == 0 and all(math.isfinite(x) for x in anchor + prior),
                    f"Invalid MARKER_SAVE: {line}")
            if tick > ticks:
                continue
            marker = markers.get((tick, actor))
            require(tick >= release and tick not in saved and marker is not None
                    and math.dist(anchor, marker) < .01
                    and math.dist(anchor, timeline[tick].xyz[seat-1]) <= 1.50001
                    and any(math.dist(prior, timeline[t].xyz[seat-1]) < .01
                            for t in range(max(release, tick-89), tick+1)),
                    f"Unmatched MARKER_SAVE at {tick}")
            saved.add(tick)
            continue
        require(seq.isdigit(), f"Unexpected native life event: {line}")
        tick = int(seq)
        if tick > ticks:
            continue
        require(tag == "LIFE" and tick not in samples, f"Unexpected native life event: {line}")
        dead, timer, ground, safe, action = map(int, values)
        require(not (dead or timer or action) and 0 <= ground <= 15 and not safe & ~ground,
                f"Death or recovery at {tick}")
        samples[tick] = safe
    require(list(samples) == list(range(60, ticks+1, 60)), "Missing native LIFE coverage")
    last = (release-1)//60*60
    require(samples.get(last, 0) & 1, f"No safe P1 floor at {last}")
    if idle:
        require(any(mask == 15 for t, mask in samples.items() if t >= release+12),
                "No supported party after release")
    return last


def read_world(path, ticks, route, idle, handoff):
    timeline, owners, joined, origins = {}, [0]*4, [0]*4, [None]*4
    markers = {}
    release = None
    for t, row in frames(path, ticks):
        state, extra, world = (row[k] for k in ("STATE", "EXTRA", "WORLD"))
        keys = tuple(map(int, row["KEYS"]))
        require(len(keys) == 12 and world[3] == "0", f"Incomplete frame at {t}")
        require(row["EGATE"] == row["SCENE"] == ["0"] and row["LIFE"] == ["0"]*5,
                f"Death, scene or encounter at {t}")
        xyz = tuple(tuple(map(float, v)) for v in (state[:3], state[4:], extra[1:4], extra[6:9]))
        timeline[t] = Frame(t, xyz, keys[:4], keys[4:8])
        hp = list(map(int, world[:2] + [extra[4], extra[9]]))
        maximum = list(map(int, row["MAXHP"] + [extra[5], extra[10]]))
        for i, owner in enumerate(map(int, row["OWNERS"])):
            if owner and not owners[i]:
                require(owner not in owners, f"Shared owner P{i+1} at {t}")
                require(math.dist(xyz[0], xyz[i]) < 1, f"Wrong arrival origin P{i+1} at {t}")
                owners[i], joined[i], origins[i] = owner, t, xyz[i]
            require(owner == owners[i], f"Owner changed P{i+1} at {t}")
            if owner:
                require((hp[i], maximum[i]) == (12, 30), f"HP changed P{i+1} at {t}")
        require(owners[0] and (not owners[1] or state[3] == "1") and
                int(extra[0]) == sum(1 << i for i in (2, 3) if owners[i]),
                f"Missing player at {t}")
        if idle or t <= handoff:
            require(keys[:4] == IDLE, f"Non-neutral arrival at {t}")
        if t <= route["camera_end"]:
            ride(t, row, xyz[0], route)
            if t > 1:
                require(math.dist(xyz[0], timeline[t-1].xyz[0]) < 2, f"P1 warp at {t}")
        if not release and t > route["camera_end"] and all(
                math.dist(p, xyz[0]) < .25 for p in xyz[1:]):
            release = t
            require(t <= handoff and all(math.dist(xyz[0], timeline[k].xyz[0]) <= .05
                                         for k in range(t-12, t)), f"Unstable handoff at {t}")
        if not release:
            for i in range(1, 4):
                if owners[i]:
                    require(math.dist(xyz[i], origins[i]) <= .25, f"P{i+1} fell or moved early at {t}")
        elif idle or t <= handoff:
            require(all(math.dist(p, LANDING) < .5 for p in xyz), f"Off landing at {t}")
        elif any(math.dist(a, b) >= 2 for a, b in zip(timeline[t-1].xyz, xyz)):
            raise ValueError(f"Warp after handoff at {t}")
        if release:
            for entry in world[4:]:
                fields = entry.split(",")
                # Active fixed actor, neither Always nor disabled.
                if fields[1:3] == ["GenCheckpoint", "CHR_CheckP"] and int(fields[3]) & (4 | 16 | 1) == 4:
                    markers[t, int(fields[0])] = tuple(map(float, fields[6:9]))
    require(release and release >= 549 and all(owners), "No four-seat handoff after camera release")
    require(math.dist(timeline[2].xyz[0], timeline[route["chair_end"]].xyz[0]) > 35,
            "Stationary chair")
    return timeline, owners, joined, release, markers


def movement(path, timeline, joined, release):
    """MOVE1 is pre-mechanics; WORLD is post-mechanics. Crossing the gap
    between frames is allowed only at the verified refresh."""
    leases, grounded = {}, {}
    previous = {i: joined[i]-1 for i in range(1, 4)}
    for line in path.read_text(encoding="ascii").splitlines():
        tag, seq, seat, gen, level, wanted, bound, active, _, flags, _, x, y, z = line.split()
        t, i, lease = int(seq), int(seat)-1, int(gen)
        if t > len(timeline):
            continue
        require(tag == "MOVE1" and level == LEVEL and i in previous and t == previous[i]+1,
                f"Missing or duplicate MOVE1 P{i+1} at {t}")
        previous[i] = t
        require(0 < lease < 2**64 and leases.setdefault(i, lease) == lease,
                f"Lease changed P{i+1} at {t}")
        mask = timeline[t].held[i]
        require(int(wanted) == int(active) == mask and int(bound) & mask == mask,
                f"IPT mismatch P{i+1} at {t}")
        pos = tuple(map(float, (x, y, z)))
        anchor = timeline[t-1].xyz[i] if t > joined[i] and t != release else timeline[t].xyz[i]
        require(math.dist(pos, anchor) < .25 and not int(flags) & 16,
                f"Guest parent or position mismatch P{i+1} at {t}")
        if t >= release and int(flags) == 1 and math.dist(pos, LANDING) < .5:
            grounded.setdefault(i, t)
    require(all(t == len(timeline) for t in previous.values()) and len(set(leases.values())) == 3,
            "Missing guest steps or shared leases")
    require(len(grounded) == 3 and max(grounded.values()) <= release+12,
            "Guests did not regain ground after handoff")
    return [leases[i] for i in range(1, 4)], [grounded[i] for i in range(1, 4)]


def controls(report, timeline):
    previous = report["handoff"]
    recovered = []
    for i, trials in enumerate(report["motion"]):
        require(1 <= len(trials) <= 4, f"Missing P{i+1} motion")
        for offset, trial in enumerate(trials):
            first, last = trial["ticks"]
            mask = DIRECTIONS[(i+offset) % 4]
            require(first >= previous+25 and last == first+23 and last <= len(timeline),
                    f"Overlapping or short P{i+1} trial")
            samples = [timeline[t] for t in range(first, last+1)]
            expected = tuple(mask if j == i else 0 for j in range(4))
            require(all(f.held == expected for f in samples), f"Wrong solo input at {first}")
            actual = motion(samples, i)
            require(all(trial[key] == actual[key] for key in ("seat", "ticks", "mask", "moved")) and
                    all(trial[key] == list(actual[key]) for key in ("start", "end")) and
                    (not i or trial["pad_samples"] == 18), f"Motion report mismatch at {first}")
            previous = last
        require(actual["moved"], f"No independent P{i+1} movement")
        recovered.append(dict(seat=i+1, ticks=actual["ticks"], xy=round(actual["distance_xy"], 4)))
    require(timeline[len(timeline)].held == IDLE, "Missing final neutral release")
    return recovered


def verify(source):
    folder = Path(source)
    if folder.name in ("result.json", "intro.json") or (folder.name == LEVEL and
                                                        (folder.parent/"result.json").exists()):
        folder = folder.parent
    idle = not (folder/"intro.json").exists()
    path = folder/("result.json" if idle else "intro.json")
    report = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_fields,
                        parse_constant=invalid_number)
    if idle:
        ticks = handoff = report["ticks"]
        require(report["idle"] is True and report["scope"] == IDLE_SCOPE and "error" not in report
                and report["requested"].count(LEVEL) == 1 and 600 <= ticks <= 3600,
                "Expected Seat_11 --idle-trace with at least 600 ticks")
        folder = folder/LEVEL
        case = report["results"][LEVEL]
    else:
        handoff = report["handoff"]
        require(report["level"] == LEVEL and 549 <= handoff <= 9999 and len(report["motion"]) == 4,
                "Expected Seat_11 intro with a post-camera control probe")
        ticks = report["motion"][-1][-1]["ticks"][-1]+12
    trace = one_file(folder, "*.trace")
    route = chair_path(trace)
    timeline, owners, joined, release, markers = read_world(
        one_file(folder, "*.world.log"), ticks, route, idle, handoff)
    support = life(trace.with_suffix(".life.log"), timeline, release, idle, markers)
    leases, grounded = movement(trace.with_suffix(".movement.log"), timeline, joined, release)
    result = dict(mode="idle" if idle else "intro", ticks=ticks, path=route, support=support,
                  joined=joined, owners=owners, guest_leases=leases, release=release,
                  guest_grounded=grounded, hp=[12]*4)
    if idle:
        require(joined == [1]*4 and case["generations"] == owners and
                case["status"] == "idle_observed" and case["reason"] is None and
                all(case[k] == ticks for k in ("agreed_ticks", "owned_ticks", "neutral_ticks")) and
                not any(k in case for k in ("boundary", "divergence", "error", "incomplete", "missing_actor"))
                and len(case["seats"]) == 4,
                "Missing idle four-peer agreement")
        for i, seat in enumerate(case["seats"]):
            heights = [f.xyz[i][2] for f in timeline.values()]
            require(seat["seat"] == i+1 and seat["last_hp"] == 12 and
                    (seat["start_z"], seat["min_z"], seat["last_z"]) ==
                    (heights[0], min(heights), heights[-1]) and
                    not (seat["deaths"] or seat["dead_ticks"] or seat["ownership_lost_ticks"]) and
                    not any(k in seat for k in ("first_damage", "first_dead", "first_lost")),
                    f"Inconsistent idle summary P{i+1}")
    else:
        targets = report["join_ticks"]
        require(report["joined"] == joined and joined[0] == 1 and
                ((targets == [0]*3 and joined == [1]*4) or
                 (targets == [18, 36, 54] and joined[1] < joined[2] < joined[3] < route["moving"]
                  and all(t >= target for t, target in zip(joined[1:], targets)))),
                f"Wrong early joins: {joined}")
        result["motion"] = controls(report, timeline)
        require(report["passed"] is True and "error" not in report, "intro_live did not pass")
    return result


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("captures", nargs="+", type=Path)
    failed = False
    for capture in cli.parse_args().captures:
        try:
            result = dict(status="passed", **verify(capture))
        except (OSError, ValueError, TypeError, IndexError, KeyError) as error:
            result = dict(status="failed", error=str(error))
            failed = True
        print(json.dumps(dict(capture=str(capture), **result), indent=2))
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
