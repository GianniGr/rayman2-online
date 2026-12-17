"""Offline proof of unseen #21 support with P1 parked, ending at the wall.

python -B -m qa.morb_parked --capture buildlogs/evidence/diagnostic-morb-...

Revision 4 pilot, explicit PLATFORM/RIDERS wire contract. This never grants
the Morb switch, submap, placement, or recovery verdict.
"""
import argparse
from collections import deque
import json
import math
from pathlib import Path
import re

from qa import morb_submap as m
from qa.astro_route import relay_inputs
from qa.grapple_script import require


def sockets(folder, frames, report):
    owners = frames[1]["OWNERS"]
    require(len(owners) == len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0,
            "Invalid parked owners")
    pilot = m.Pilot(4)
    commands = {0: (0,)*4}
    for t in range(3, len(frames), 3):
        commands[t] = pilot.inputs(t, frames[t])
    writes = {seat: deque() for seat in m.SEATS}
    received, _ = relay_inputs(folder, owners, writes=writes)
    polls = m.mailboxes(folder, len(frames), complete=True, writes=writes)
    commits = m.relay_samples(folder, owners)
    peers = {}
    for seat in m.SEATS:
        sent = m.peer_check(folder, seat, frames, commands, polls, commits, 4, rider_feed=True)
        require(sent == {seq: data[:2] for seq, data in received[seat].items()},
                f"P{seat} relay does not match socket")
        releases = []
        i = seat-1
        for t, f in frames.items():
            gen, seq = map(int, f["SAMPLES"][2*i:2*i+2])
            if not seq:
                # The only neutral gaps after startup must be real relay
                # expiry writes and native RELEASE polls. Never count them
                # as sampled inputs or a new owner.
                poll = polls.get((t, seat))
                if t <= 3:
                    require(not gen and ((t == seat == 1 and poll is None) or
                            isinstance(poll, tuple) and poll[1:] == (0, 0)), "Bad idle heartbeat")
                else:
                    require(not gen and poll == "RELEASE", f"P{seat} unbound neutral at {t}")
                    releases.append(t)
        peers[seat] = dict(owner=int(owners[i]), sends=len(sent), releases=releases,
                           applied=sum(int(f["KEYS"][i]) != 0 for f in frames.values()))
    report["press_sources"] = {t: commits[2, int(frames[t]["SAMPLES"][3])][0]
                               for t in report["p2_jump_presses"]}
    report.update(peers=peers, entrance=pilot.entrance.events, peer_agreement=True)


def unseen(trace, frames, points, clock, report):
    samples = []
    for t, f in frames.items():
        require(f["SCENE"] == f["EGATE"] == ["0"] and f["WORLD"][3] == "0"
                and m.hp(f) == m.hp(frames[1]) and not int(f["KEYS"][0]) and not int(f["KEYS"][3])
                and all(math.dist(points[t][i][:2], points[1][i][:2]) < .05 for i in (0, 3)),
                f"Interrupted or unparked at {t}")
        platform = f["PLATFORM"]
        ids = [int(item.split(",")[0]) for item in platform[1:]]
        masks = [m.riders(f, u) for u in ids]
        require(int(platform[0]) == len(ids) == len(set(ids)) and masks.count(2) <= 1
                and all(mask in (0, 2) and (not mask or uid in m.DOCK) for uid, mask in zip(ids, masks)),
                f"Invalid parked riders at {t}")
        items = [s.split(",") for s in f["WORLD"][4:] if s.startswith("21,")]
        if items:
            require(len(items) == 1 and items[0][1:4] == ["tonneau_vase", "OLD_tonneau_vas", "14"] and 21 in ids
                    and math.dist(m.entrance_actors(f)[21], m.DOCK[21]) < .1,
                    f"Displayed, missing or shifted #21 at {t}")
            samples.append(t)
        else:
            require(21 not in ids, f"Unidentified #21 at {t}")
    require(samples and samples == list(range(samples[0], samples[-1]+1)), "Broken #21 observations")
    distances = [min(math.dist(xyz[i], m.DOCK[21]) for xyz in points.values()) for i in range(4)]
    near = next((t for t, xyz in points.items() if math.dist(xyz[1], m.DOCK[21]) < 70), None)
    init = report["middle_init"]
    require(near and init == near+1 and samples[0] < near and min(distances[0], *distances[2:]) > 80
            and m.riders(frames[near], 22) == m.riders(frames[init], 22) == 2
            and all(int(frames[t]["SAMPLES"][3]) for t in (near, init))
            and [e for e in report["platform_edges"] if e[1] == 21] == [(init, 21, 15, 20, 0, 1, 3)],
            "Missing isolated #21 initialization")
    # The fixed-Rayman list test remains false even during the guest ride.
    checks = [(clock[int(n)], int(rule), node, int(value))
              for _, n, uid, rule, node, value in m.rows(trace.with_suffix(".trace.ai"))
              if uid == "21" and node in ("eProc_HierListOfSon", "eCond_IsPersoInList")]
    require(checks == [(t, 1, op, v) for t in range(init, samples[-1]+1)
                       for op, v in (("eProc_HierListOfSon", -1), ("eCond_IsPersoInList", 0))],
            "Broken unseen #21 I3 sequence")
    report["unseen"] = dict(first=samples[0], last=samples[-1], samples=len(samples), minimum_distance=distances,
                            first_inside=near, initialized=init, false_checks=len(checks)//2)


def intervals(frames, points, report):
    """First unbroken seat-2 ride on each deck; late contacts aren't rides."""
    rides = {}
    for uid in (22, 21, 20):
        start = next((t for t, f in frames.items() if m.riders(f, uid) == 2), None)
        require(start and start > 1 and m.riders(frames[start-1], uid) == 0, f"Missing boarding #{uid}")
        end = next((t for t in range(start+1, len(frames)+1) if m.riders(frames[t], uid) != 2), None)
        require(end and end-start >= 12 and m.riders(frames[end], uid) == 0
                and all(m.on_deck(points[t][1], m.entrance_actors(frames[t])[uid], uid == 21)
                        for t in range(start, end)), f"Broken P2 support #{uid}")
        deck = report["decks"][uid]
        # Rev 4's height-only approach hints include earlier flyovers.
        # Report actual supported samples separately from those hints.
        settled = next((t for t in range(start, end) if int(frames[t]["KEYS"][9]) >> 16 in m.GROUND), None)
        require(settled and settled < end-3, f"Missing settled P2 pose #{uid}")
        deck["settled_rider"] = settled
        if uid != 20:
            require(not any(m.riders(frames[t], uid) == 2 for t in range(end, len(frames)+1)),
                    f"Split ride #{uid}")
        if uid == 21:
            require(not deck["latch"] and not deck["ride"] and start < settled
                    and all(int(frames[t]["SAMPLES"][3]) for t in range(start, end+1))
                    and report["middle_init"] < start and end <= report["unseen"]["last"],
                    "Missing unseen P2 landing")
        else:
            require(deck["latch"] == start+1 and deck["ride"] and start < deck["ride"][0]
                    < deck["ride"][1] < end, f"Missing native seat-2 latch or joint ride #{uid}")
        rides[uid] = (start, end)
    require(rides[22][1] < rides[21][0] < rides[21][1] < rides[20][0],
            "Out-of-order transfers")
    return rides


def movement(trace, frames, points, rides, report):
    leases, moves = {}, {}
    linked = {22: set(), 20: set()}
    for row in m.rows(trace.with_suffix(".movement.log")):
        kind, stamp, slot, actor, level, wanted, mapped, active, _, flags, anim, *xyz = row
        t, seat, lease = map(int, (stamp, slot, actor))
        # Detachment can change the order in which the three clones run.
        require(kind == "MOVE1" and level == m.MAP and lease > 0 and leases.setdefault(seat, lease) == lease
                and seat in (2, 3, 4) and (t, seat) not in moves and t == len(moves)//3+1,
                f"Bad movement stream at {t}")
        f, prev = frames[t], frames[max(1, t-1)]
        key = int(f["KEYS"][seat-1])
        before, sample = points[max(1, t-1)][seat-1], tuple(map(float, xyz))
        require(key == int(wanted) == int(active) and not key & ~int(mapped)
                and anim == prev["KEYS"][seat+7] and math.dist(before, points[t][seat-1]) < 1,
                f"P{seat} unmatched native input or pose at {t}")
        moves[t, seat] = int(flags), sample
        uid = next((u for u in linked if rides[u][0]+2 <= t <= rides[u][1]), None)
        if seat == 2 and uid:
            if t < rides[uid][1]:
                require(flags == "25" and m.carrier_step(t, row, frames, points, report, linked) == uid,
                        f"Broken carrier #{uid} at {t}")
                linked[uid].add(t)
            else:
                # Exactly one removal step. No P1 passenger to corroborate
                # translation: also check continuity with the last parent step.
                last = moves[t-1, 2][1]
                delta = tuple(x-y for x, y in zip(sample, before))
                prior = tuple(x-y for x, y in zip(last, points[t-2][1]))
                require(t-1 in linked[uid] and math.dist(delta, prior) < .02
                        and math.dist(sample, points[t][1]) < .4
                        and m.carrier_delta(sample, before, m.entrance_actors(prev)[uid], m.entrance_actors(f)[uid]),
                        f"Unmatched carrier removal #{uid} at {t}")
        else:
            require(math.dist(sample, before) < .02, f"P{seat} unmatched position at {t}")
    require(len(moves) == len(frames)*3 and len(set(leases.values())) == 3, "Missing or aliased clone leases")
    axes, seen = set(), set()
    for kind, stamp, slot, actor, level, mask, owner, seq, axis, x, y in m.rows(trace.with_suffix(".heading.log")):
        t, seat = int(stamp), int(slot)
        f = frames[t]
        require(kind == "HEADING1" and level == m.MAP and seat in (2, 3) and int(actor) == leases[seat]
                and (t, seat) not in seen and mask == f["KEYS"][seat-1]
                and [owner, seq] == f["SAMPLES"][2*seat-2:2*seat], f"Unbound heading at {t}")
        seen.add((t, seat))
        if int(seq):
            require(int(axis) == m.AXIS and math.dist((float(x), float(y)), (0, 1)) < .001,
                    f"Wrong applied axis at {t}")
            if int(mask) & 15:
                axes.add((t, seat))
        else:
            require(owner == mask == axis == "0" and t in report["peers"][seat]["releases"],
                    f"Non-neutral released heading at {t}")
    report.update(clone_leases=leases, movements=len(moves), headings=len(axes))
    return moves, axes


def transfers(frames, points, rides, moves, axes, report):
    presses = report["p2_jump_presses"]
    commands = [(t, uid) for t, stage, uid, _ in report["entrance"] if stage in ("jump", "wall")]
    require(len(presses) == 8 and [u for _, u in commands] == [22, 21, 20, 20], "Incomplete parked route")
    gate, ai = report["grille"], report["grille_ai"]
    cross, position, height = gate["crossing"]
    require(ai["accepted"] and gate["first_fire"] <= ai["accepted"][0] <= ai["first_position"]
            <= gate["first_lift"] <= gate["first_clear"] <= commands[0][0] < cross < rides[22][0]
            and height > position[2]+2 and 4833 < position[1] < 4842
            and any(lease == report["clone_leases"][3] and 0 <= ai["accepted"][0]-shot <= 90
                    and any(int(frames[t]["KEYS"][2]) & m.FIRE and math.dist(points[t][2], m.GEAR) < 14
                            for t in range(max(1, shot-16), shot+1)) for shot, lease in gate["shots"]),
            "Missing P3 gear shot or grille passage")
    for i, (start, _) in enumerate(commands):
        jump, glide = presses[2*i:2*i+2]
        heading = next((t for t in range(jump, jump+4) if (t, 2) in axes), None)
        require(report["press_sources"][jump] == start < jump <= start+12
                and jump < report["press_sources"][glide] < glide
                and heading and frames[heading]["SAMPLES"][2:4] ==
                frames[jump]["SAMPLES"][2:4] and (glide, 2) in axes and jump+30 < glide < jump+50
                and int(frames[jump-1]["KEYS"][9]) >> 16 in m.GROUND
                and int(frames[jump]["KEYS"][9]) >> 16 == (4 if i == 3 else 80)
                and int(frames[glide]["KEYS"][9]) >> 16 == 21
                and points[glide][1][2] > points[jump][1][2]+2, f"Unbound launch at {start}")
    support = {}
    previous = presses[0]
    for i, (uid, (land, off)) in enumerate(rides.items()):
        jump = presses[2*i+2]
        require(presses[2*i+1] < land < jump <= off <= jump+1
                and all(moves[t, 2][0] == 0 for t in range(previous+1, land+1))
                and moves[land+1, 2][0] == 24 and all(moves[t, 2][0] == 25 for t in range(land+2, off))
                and all(int(frames[t]["SAMPLES"][3]) for t in range(jump, off+2))
                and moves[off, 2][0] == (25 if jump == off else 24) and moves[off+1, 2][0] == 0
                and int(frames[off+1]["KEYS"][1]) & m.JUMP
                and .1 < points[jump+1][1][2]-moves[jump+1, 2][1][2] < .3,
                f"Broken native landing or jump #{uid}")
        previous = off
        support[uid] = dict(board=land, grounded_steps=off-land-2, jump=jump, removed=off,
                            first_ground_clip=report["decks"][uid]["settled_rider"],
                            jump_sample=frames[jump]["SAMPLES"][2:4])
    off = rides[20][1]
    wall = next((t for t in range(presses[-1]+1, len(frames)+1)
                 if int(frames[t]["KEYS"][9]) >> 16 in range(30, 35)
                 and math.dist(points[t][1][:2], m.WALL) < 1), None)
    require(wall and off < presses[-1] and all(moves[t, 2][0] == 0 for t in range(off+1, wall+1)),
            "Missing airborne approach to the wall")
    report.update(support=support, wall_contact=wall,
                  late_contacts=[t for t in range(wall, len(frames)+1) if m.riders(frames[t], 20) == 2])


def audit(folder):
    folder = Path(folder)
    plan = json.loads((folder/"route.json").read_bytes())
    frames = m.host_frames(folder)
    traces = list(folder.glob("*.trace"))
    require(plan["level"] == m.MAP and plan["mode"] == "direct" and plan["players"] == 4
            and type(plan["revision"]) is int and plan["revision"] == 4 and plan["axis"] == m.AXIS
            and plan["watch"] == m.WATCHES[4] and plan["sna"] == m.retail.SHA256
            and re.fullmatch("[0-9a-f]{64}", plan["host"]) and type(plan["ticks"]) is int
            and 360 <= plan["ticks"] == len(frames) <= 18000 and len(traces) == 1
            and not (folder/"failure.txt").exists(), "Invalid parked manifest or interrupted capture")
    trace, = traces
    life = list(m.rows(trace.with_suffix(".life.log")))
    require([int(r[1]) for r in life if r[0] == "LIFE"] == list(range(60, len(frames)+1, 60))
            and not any(r[0] in ("DEATH", "WIPE", "UNOWNED") for r in life), "Interrupted native life")
    report = dict(scope="Morb_10 parked #21 support only", revision=4, host=plan["host"],
                  ticks=len(frames), submap_proven=False)
    points = {t: m.pose(f) for t, f in frames.items()}
    clock, _, _ = m.native_approach(trace, points, report, frames)
    require(not report["switch_edges"] and not report["calls"] and not report["placements"],
            "Unexpected transition in parked run")
    sockets(folder, frames, report)
    unseen(trace, frames, points, clock, report)
    rides = intervals(frames, points, report)
    moves, axes = movement(trace, frames, points, rides, report)
    transfers(frames, points, rides, moves, axes, report)
    report["parked_support"] = True
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--capture", type=Path, required=True)
    print(json.dumps(audit(parser.parse_args().capture), indent=2))
