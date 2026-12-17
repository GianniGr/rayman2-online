"""Offline Learn_60 #42 proof. Requires the #42 AI watch and V2 hero journal.

python -B -m qa.teensie_grapple buildlogs/evidence/diagnostic-teensie-ly-16yhbxyz

The action's material follows from the installed Learn script and CollSet;
neither a material number nor a probe mask is logged by the host.
"""
import argparse
import json
import math
from pathlib import Path

from qa import teensie_live as live
from qa.astro_route import INPUT_LIFETIME
from qa.grapple_script import require
from qa.shell_flight import pose, rows


REFLEX = "eProc_ChangeMyComportReflex"
RETURN = "eProc_SetActionReturn"
HIT = "eCond_HitByCollider"
GREATER = "eCond_Greater"
SWING = (66, 65)
TAIL = 20


def contact(events):
    """GWRITE is common to the one-field grapple and three-field ordinary hit."""
    events = [r for r in events if r[3] == "42" or r[6].startswith("G")]
    require(len(events) == 2, "Expected one #42 GWRITE and one accepted GREAD")
    for r, op in zip(events, ("GWRITE", "GREAD")):
        require(r[:2] == ["IMPACT", live.MAP] and r[3:] == ["42", "9", "21", op, "10", "2", "1"],
                "Foreign, rejected or reordered #42 contact")
    write, read = (int(r[2]) for r in events)
    require(0 <= read-write <= 7, "Stale #42 collider")
    return write, read


def projectile(events, edges, write, read):
    # IMPACT has no serial. Require an unambiguous live projectile and
    # correlate its slot for this lifetime only (the cage reuses it).
    active, seen, shots = {}, set(), []
    clock = 0
    for tag, level, stamp, op, rank, serial, parent, seat, lease, direct, family, model in events:
        if level != live.MAP:
            continue
        t, slot, n = map(int, (stamp, rank, serial))
        require(tag == "SHOT" and clock <= t and 0 <= slot < 65536 and 0 < n < 2**64,
                "Bad shot clock or identity")
        clock = t
        identity = n, parent, seat, lease, direct
        if op == "ALLOC":
            require(slot not in active and n not in seen, "Reused live slot or serial")
            seen.add(n)
            active[slot] = t, identity, (family, model)
            continue
        require(op == "RELEASE" and slot in active and (family, model) == ("_", "_"),
                "Unpaired shot release")
        start, original, kind = active.pop(slot)
        require(identity == original, "Changed projectile identity or lease")
        if kind == live.MODEL and start <= write <= t:
            require((parent, seat, direct) == ("0", "2", "1") and 0 < int(lease) < 2**64
                    and start < write <= read < t and 30 <= t-write <= 140,
                    "Not a live direct P2 tether")
            shots.append((start, slot, n, int(lease), t))
    require(all(kind != live.MODEL for _, _, kind in active.values()), "Unretired projectile")
    launch, slot, serial, lease, release = live.single(shots, "live grapple shot")
    flight = [(t, *e[2:]) for t, e in edges if e[1] == 65537+slot and launch <= t <= release]
    require(flight == [(launch, 5, 5, 0, 1, 2), (write, 5, 5, 0, 2, 4), (write, 5, 5, 0, 4, 3)],
            "Missing owned flight -> attach -> swing")
    return dict(launch=launch, slot=slot, serial=serial, lease=lease, attach=write, read=read, release=release)


def flight(events, shot, body):
    """Pool serials are independent. Join by slot, model and FRAME, not serial."""
    launch, attach, release = (shot[k] for k in ("launch", "attach", "release"))
    pending, track = [], []
    key = retired = None
    clock = launch-1
    for op, visit, *fields in events:
        if op != "FRAME":
            pending.append((op, visit, fields))
            continue
        t, = map(int, fields)
        if t < launch:
            pending.clear()
            continue
        require(t == clock+1, "Missing pool frame")
        clock = t
        for action, origin, r in pending:
            require(origin == visit and action in ("SPAWN", "PLACE", "RETIRE"), "Invalid pool event")
            if action == "SPAWN" and int(r[1]) == shot["slot"]:
                require(t == launch and key is None and tuple(r[2:]) == live.MODEL, "Replaced pool slot")
                key = origin, r[0]
            elif (origin, r[0]) == key:
                if action == "RETIRE":
                    require(retired is None and t == release, "Wrong pool retirement")
                    retired = t
                else:
                    require(action == "PLACE" and len(r) == 5 and r[1] == "0" and t == launch+len(track)
                            and t < attach, "Carried, stale or interrupted flight")
                    track.append(tuple(map(float, r[2:])))
        pending.clear()
        if t == release:
            break
    distances = [math.dist(p, live.ANCHOR) for p in track]
    require(retired == release and len(track) == attach-launch >= 3 and math.dist(body, track[0]) < 4
            and distances[0] > 5 and distances[-1] < 3.2 and all(
                .25 < a-b < .75 for a, b in zip(distances, distances[1:])), "No P2 flight toward #42")
    return dict(pool_serial=int(key[1]), samples=len(track), last_distance=distances[-1])


def material(edges, ops, shot, points):
    """Replay the stationary I9 path, including every intervening far selection."""
    anchor = [(t, *e[2:]) for t, e in edges if e[1] == 42]
    require(anchor and all((f, m) == (9, 21) for _, f, m, *_ in anchor), "Wrong #42 identity")
    startup = anchor[0][0]
    intelligence = [(t, a, b) for t, _, _, c, a, b in anchor if not c]
    reflex = [(t, a, b) for t, _, _, c, a, b in anchor if c == 1]
    require(len(reflex) >= 4 and len(intelligence)+len(reflex) == len(anchor)
            and reflex[0] == (startup, 1, 4)
            and intelligence == [(startup, 1, 10), (startup, 10, 11), (reflex[1][0], 11, 9)]
            and [t for t, _, op, _ in ops if op == REFLEX] == [t for t, _, _ in reflex]
            and [(t, r) for t, r, op, _ in ops if op == live.EDGE] ==
            [(startup, 3), (startup, 1), (reflex[1][0], 2)],
            "Missing #42 stationary startup or unmatched reflex")
    live.chain(ops, startup, 1, live.ACTION, live.CHANGE, REFLEX)
    live.chain(ops, reflex[1][0], 1, ("eCond_IsValidWayPoint", 0))
    actions, near, far = [startup], [], []
    state, reset = 4, None
    for t, a, b in reflex[1:]:
        require(a == state and t > actions[-1], "Discontinuous #42 reflex")
        state = b
        if (a, b) == (1, 2):
            require(t == shot["read"] and reset is None and near and near[-1] < shot["launch"],
                    "Unselected or stale #42 hit")
            live.chain(ops, t, 1, live.DIST, (GREATER, 0))
            live.chain(ops, t, 2, (HIT, 1), ("eCond_IsValidObject", 1), ("eCond_IsInModel", 1),
                       "eFunc_TernOp", RETURN, REFLEX)
        elif (a, b) == (2, 1):
            require(shot["release"] < t <= shot["release"]+6, "Early or late #42 reset")
            reset = t
        else:
            require((a, b) in ((4, 1), (4, 3), (3, 1), (1, 3)), "Unexpected #42 state")
            condition = (GREATER, 1) if a == 1 else (live.LESS, int(b == 1))
            tail = [REFLEX, live.EDGE] if a == 4 else [RETURN, REFLEX]
            live.chain(ops, t, 2 if a == 4 else 1, live.DIST, condition, live.CHANGE, live.ACTION, *tail)
            require((math.dist(points[t-1], live.ANCHOR) < 40) == (b == 1), "Wrong #42 range")
            (near if b == 1 else far).append(t)
            actions.append(t)
    require(reset and [t for t, _, op, _ in ops if op in (live.ACTION, live.FORCE)] == actions
            and [(t, r, v) for t, r, op, v in ops if op == HIT and v] == [(shot["read"], 2, 1)],
            "Missing reset, extra action or foreign hit")
    # Native R2 polls every six ticks here. Do not credit a reset alone.
    polls = list(range(shot["read"]+6, reset+1, 6))
    expected = []
    for t in polls:
        expected.extend([(t, 1, "eCond_Equal", int(t < reset)), (t, 1, "eCond_Not", int(t == reset))])
    expected.extend([(reset, 1, RETURN, -1), (reset, 1, REFLEX, -1)])
    require(polls and polls[-1] == reset and [r for r in ops if shot["read"] < r[0] <= reset] == expected,
            "Broken #42 hold or release predicate")
    return dict(startup=startup, near=near, far=far, reset=reset, holds=len(polls)-1)


def heroes(events, frames, shot, fire):
    """V2 records the live byte after intelligence; changes lag the wire clip."""
    seen = []
    for tag, stamp, engine, op, *data in events:
        t = int(stamp)
        if not shot["startup"] <= t <= shot["release"]+TAIL:
            continue
        require(tag == "V2" and int(engine) == t and (t < fire or op != "add"),
                "Clock mismatch or competing lift")
        if op != "hero" or data[0] != "2":
            continue
        f = frames[t]
        require(len(data) == 8 and data[1:4] == [str(shot["lease"]), f["OWNERS"][1], f["KEYS"][1]],
                f"Unbound P2 hero at {t}")
        if t >= fire:
            d9 = 15 if t <= shot["attach"] else 20 if t <= shot["release"] else 11
            require(int(data[4]) == d9, f"Wrong P2 d9 at {t}")
        seen.append(t)
    require(seen == list(range(shot["startup"], shot["release"]+TAIL+1)), "Missing or duplicate P2 hero")


def bindings(folder, owners, leases):
    """Cross-check even a consistently relabelled shot/MOVE1/V2 sequence."""
    leases = leases.copy()
    launch = live.single([r for r in rows(folder/"launch.log") if r[0] == live.MAP], "Learn launch")
    require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0
            and launch[2:] == ["1", "15", *owners, *owners], "Invalid driver roster")
    cold = []
    for r in rows(folder/"survey.log"):
        if r[0] != "OHP1" or r[2] != live.MAP or r[4] == "0":
            continue
        t, seat, owner, lease = map(int, r[3:7])
        require(1 <= seat <= 4 and owner == int(owners[seat-1]) and 0 < lease < 2**64
                and leases.setdefault(seat, lease) == lease, "Changed survey lease")
        if not t:
            require(r[1] == "UNMATCHED", "Wrong cold guest binding")
            cold.append(seat)
    require(cold == [2, 3, 4] and len(set(leases.values())) == 4, "Missing or aliased native lease")


def controls(path, frames, commits, shot):
    """Driver generations and body leases are separate namespaces; V2 binds both."""
    launch, attach, release = (shot[k] for k in ("launch", "attach", "release"))
    owners = frames[1]["OWNERS"]
    window = range(shot["startup"], release+TAIL+1)
    leases, steps = {}, {}
    for row in rows(path.with_suffix(".movement.log")):
        if row[0] != "MOVE1":
            continue
        t, seat, lease = map(int, row[1:4])
        require(seat in (2, 3, 4) and row[4] == live.MAP and 0 < lease < 2**64
                and leases.setdefault(seat, lease) == lease, "Changed body lease")
        if seat == 2 and t in window:
            require(t not in steps, "Duplicate P2 movement")
            steps[t] = row
    require(len(set(leases.values())) == 3 and leases[2] == shot["lease"] and len(steps) == len(window),
            "Missing or aliased P2 body lease")
    bindings(path.parent, owners, leases)
    sent, clock = {}, 0
    for row in rows(path.parent/"p2.log"):
        if row[0] == "WORLD":
            clock = int(row[1])
        elif row[0] == "INPUTT":
            seq, key, src, *axis = map(int, row[1:])
            require(seq == len(sent)+1 and (not src or src == clock and axis == [live.AXIS]), "Bad P2 send")
            sent[seq] = src, key
    polls = live.mailboxes(path.parent, len(frames), complete=True)
    last, max_offset = 0, 0
    presses = {live.FIRE: [], live.JUMP: []}
    for t in window:
        f, prev, row = frames[t], frames[t-1], steps[t]
        gen, seq = map(int, f["SAMPLES"][2:4])
        key = int(f["KEYS"][1])
        src, raw, commit = commits.get((2, seq), (0, 0, 0))
        require(f["OWNERS"] == owners and gen == int(owners[1]) and seq >= last and
                0 < src <= commit < t <= src+INPUT_LIFETIME and sent.get(seq) == (src, key)
                and polls.get((t, 2)) == (seq, gen, key) and raw == key == int(row[5]) == int(row[7])
                and not key & ~int(row[6]), f"Unbound timed P2 input at {t}")
        last = seq
        # MOVE1 samples before dispatch. Only during the proven tether can
        # this differ measurably from the preceding post-step wire pose.
        delta = math.dist(tuple(map(float, row[11:])), pose(prev)[1])
        limit = .055 if t == attach+1 else .03 if attach+1 < t < release else .02
        require(delta < limit and int(row[10]) == int(prev["KEYS"][9]), f"Unbound P2 pose at {t}")
        max_offset = max(max_offset, delta)
        if t >= launch-20:
            require(int(row[9]) == 0, "Not airborne during grapple")
            for bit in presses:
                if key & bit and not int(prev["KEYS"][1]) & bit:
                    presses[bit].append(t)
    fire = live.single(presses[live.FIRE], "fresh P2 Fire")
    jump = live.single(presses[live.JUMP], "fresh P2 Jump")
    require(launch-20 < fire <= launch and release-4 <= jump <= release
            and int(frames[release]["KEYS"][1]) & live.JUMP, "Untimed Fire or release Jump")
    heroes(rows(path.with_suffix(".vent.log")), frames, shot, fire)
    return dict(fire=fire, jump=jump, owner=int(owners[1]), max_pose_offset=max_offset)


def response(points, clips, attach, release):
    """Demand an actual taut crossing and ballistic departure, independent of AI."""
    swing = range(attach, release)
    turn = next((t for t in swing if clips[t] >> 16 == 65), None)
    require(turn and clips[attach] >> 16 == 66 and clips[release-1] >> 16 == 65
            and sum(not clips[t] for t in swing) <= len(swing)//10
            and all((clips[t] >> 16 == (66 if t < turn else 65)) if clips[t]
                    else clips[t-1] and clips[t+1] for t in swing), "Interrupted P2 swing clips")
    low = min(swing, key=lambda t: points[t][2])
    start, bottom, end = points[attach], points[low], points[release-1]
    radius = {t: math.dist(points[t], live.ANCHOR) for t in swing}
    taut = next((t for t in swing if abs(radius[t]-12) < .02), None)
    require(taut and taut < low < turn and release-taut >= 24
            and all(11.98 <= radius[t] <= 12.02 for t in range(taut, release))
            and all(radius[t] <= radius[t-1]+.02 for t in range(attach+1, taut))
            and math.dist(bottom[:2], live.ANCHOR[:2]) < 1 and start[2]-bottom[2] > 3
            and end[2]-bottom[2] > 5 and math.dist(start[:2], end[:2]) > 8
            and all(start[i] > live.ANCHOR[i] > end[i] for i in (0, 1))
            and all(math.dist(points[t-1], points[t]) < 1.1 for t in range(attach, release+TAIL+1)),
            "Missing continuous #42 tether arc")
    rise = points[release+TAIL][2]-points[release][2]
    require(all(clips[t] >> 16 == 99 for t in range(release, release+TAIL+1))
            and rise > 3 and math.dist(points[release+TAIL], live.ANCHOR) > 14
            and all(points[t][2] > points[t-1][2] for t in range(release+1, release+TAIL+1)),
            "No physical P2 jump away from tether")
    return dict(taut=taut, low=low, low_z=bottom[2], turn=turn, rise=rise,
                travel_xy=math.dist(start[:2], end[:2]))


def audit(path, frames=None, commits=None, lease=None):
    """Accept an evidence folder or the first trace and existing host/relay replay."""
    path = Path(path)
    if path.is_dir():
        path = sorted(path.glob("*.trace"))[0]
    folder = path.parent
    write, read = contact(rows(path.with_suffix(".impact.log")))
    if frames is None:
        frames = live.host_frames(folder)
    if commits is None:
        commits = live.relay_samples(folder, frames[1]["OWNERS"])
    transition = folder/"transition.txt"
    end = int(transition.read_text().split()[0]) if transition.exists() else len(frames)
    visit = live.boat_exit.visit(path, live.MAP, 1, end)
    require(not visit["applied"] and not visit["releases"], "Director intervention")
    edges = [(t, e) for _, t, e in visit["rows"]]
    shot = projectile(rows(folder/"shot.log"), edges, write, read)
    require((lease is None or lease == shot["lease"]) and shot["release"]+TAIL < end,
            "Wrong expected P2 lease or short departure")
    ops = [(t, r, op, v) for t, actor, r, op, v in live.watched(path, live.MAP, end, 5) if actor == 42]
    points = {t: pose(frames[t])[1] for t in range(1, end+1)}
    shot.update(material(edges, ops, shot, points))
    shot["flight"] = flight(rows(path.with_suffix(".pool.log")), shot, points[shot["launch"]])
    clips = {}
    stop = max([shot["release"]+TAIL, *shot["far"], *shot["near"]])
    for t in range(1, end+1):
        f = frames[t]
        clips[t] = int(f["KEYS"][9])
        require(all(i == 1 and write <= t < shot["release"] or int(c) >> 16 not in SWING
                    for i, c in enumerate(f["KEYS"][8:])), "Foreign or mistimed swing")
        if shot["startup"]-1 <= t <= stop:
            a = live.single([v.split(",") for v in f["WORLD"][4:] if v.startswith("42,")], "Lum #42")
            require(a[1:3] == ["Lums", "BNT_grappinable"] and int(a[3]) & 5 == 4
                    and math.dist(tuple(map(float, a[6:9])), live.ANCHOR) < .002 and int(f["CELLS"][34]) & 64
                    and f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["WORLD"][3] == "0"
                    and f["LIFE"] == ["0"]*5 and f["SCENE"] == f["EGATE"] == ["0"]
                    and all(not int(f["KEYS"][i]) and math.dist(pose(f)[i], live.SPAWN) < 4
                            for i in (0, 2, 3)), f"Invalid #42, power or party at {t}")
    shot.update(controls(path, frames, commits, shot))
    shot.update(response(points, clips, write, shot["release"]))
    return shot


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(audit(args.folder), indent=2))
    except (OSError, ValueError, IndexError, KeyError) as exc:
        parser.exit(1, f"#42 rejected: {exc}\n")
