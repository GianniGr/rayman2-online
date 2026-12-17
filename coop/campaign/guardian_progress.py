"""Audit one fresh Helic_30 pursuit without installing rules or starting a game.

python -B -m campaign.guardian_progress FOLDER [--seat 2] [--require-return] [--require-outro]
Only the first native visit is considered. EXIT is a transfer observation.
A verified return always requires an in-visit spectator placement.
GUARDIAN receipts describe the native fight, independently of reviewed
APPLIED rules. A terminal receipt can precede release or end in a wipe.
"""
import argparse
import json
import math
from pathlib import Path

from campaign import spectator_evidence
from campaign.compile_events import parse_trace, require
from net.protocol import frame_key
from qa import boss_evidence
from targeting.guardian_route import deactivation


# Positions of the upper arrow, lower distance camera and outro controller.
# Distances are observations only. They are never used as script triggers.
LANDMARKS = {"arrow":(-7.584,-42.931,-39.027), "shaft":(-7.147,-43.737,-90.579),
             "controller":(-3.711,-81.288,-91.384)}


def aftermath(visit, setup, calls, lines, hits, pairs):
    """Keep combat, free movement, playback and departure as independent evidence."""
    report = dict(deactivated=None, fade_updates=0, script_finished=False,
                  closest={}, first_published={}, playback=None, scripted_exit=False)
    if (len(hits)!=3 or len(pairs)!=2 or
            not all(h["comparisons"]==[(n,3,n==3)] for n,h in enumerate(hits,1)) or
            [(r["tick"],r["edge"][1]) for r in setup["guardian_reactions"]]!=
            [(h["tick"],7 if n==3 else 5) for n,h in enumerate(hits,1)]):
        return report
    third = hits[-1]["tick"]
    if len(visit["guardian"]) >= 2:
        # Already cross-checked against the host body and key. The recording
        # can end between KillPerso and the separate World controller write.
        last = visit["guardian"][1]["frame"]
    else:
        body = deactivation(lines,third,hits[-1],visit["controller_bits"])
        if not body:
            return report
        last = body["frame"]
    report["deactivated"] = last
    events = []
    for row in calls:
        name,stamp,actor,rule,op,result = row.split()
        if name=="Helic_30" and actor=="14" and third<=int(stamp)<=last and result=="-1":
            events.append((int(stamp),rule,op))
    fade = [t for t,rule,op in events if (rule,op)==("3","eProc_SetTransparency")]
    report["fade_updates"] = len(fade)
    tail = [(last,"4","eProc_SetBooleanInArray"),(last,"4","eProc_KillPerso")]
    report["script_finished"] = (len(fade)==25 and fade==sorted(set(fade)) and
        fade[-1]==last and events[-2:]==tail and events.count(tail[0])==1 and
        not any(third<t<=last and key[1:5]==(14,11,13,0) for _,t,key in visit["rows"]))
    if not report["script_finished"] or not visit["controller_bits"]:
        return report
    start = visit["controller_bits"][0]["frame"]
    stop = setup["paired"]
    report["control_stop"] = start
    labels = {"24":("cam_cine","SUN_CamAnim_THX"), "25":("Gen_Cinematique","OLD_THX"),
              "27":("Ray_Helic30","NIK_Ray_Helic30")}
    current = None
    published = {}
    for row in lines:
        if not row.startswith(("STATE ","WORLD ","SCENE ","LIFE ","OWNERS ")):
            continue
        kind,stamp,*fields = row.split()
        t = int(stamp)
        if t<start or t>stop:
            continue
        if kind=="STATE":
            current = (t,fields)
        elif kind=="SCENE":
            scene = int(fields[0])
            if scene:
                published.setdefault(scene,t)
        elif kind=="LIFE":
            dead = int(fields[0])
        elif kind=="OWNERS":
            owners = tuple(map(int,fields))
        elif kind=="WORLD":
            require(current and current[0]==t, "missing post-fight positions")
            for item in fields[4:]:
                values = item.split(",")
                if values[0] in labels and tuple(values[1:3])==labels[values[0]]:
                    report["first_published"].setdefault(values[0],t)
            for seat in (1,2):
                if (scene or not owners[seat-1] or int(fields[seat-1])<=0 or
                        dead & (1<<(seat-1))):
                    continue
                offset = 4*(seat-1)
                pos = tuple(map(float,current[1][offset:offset+3]))
                nearest = report["closest"].setdefault(str(seat),{})
                for label,point in LANDMARKS.items():
                    distance = round(math.dist(pos,point),3)
                    if label not in nearest or distance<nearest[label][0]:
                        nearest[label] = (distance,t)
    edges = [(t,key[1:],visit["applied"].get(line) or visit["automatic"].get(line))
             for line,t,key in visit["rows"] if start<=t<=stop]
    entering = [t for t,key,_ in edges if key==(25,16,20,0,1,6)]
    playing = [t for t,key,_ in edges if key==(25,16,20,0,6,4)]
    ray = [t for t,key,_ in edges if key==(27,18,22,0,1,2)]
    report["controller_edges"] = [(t,*key[4:]) for t,key,_ in edges if key[:4]==(25,16,20,0)]
    report["cinematic_actor"] = ray
    for t,key,tag in edges:
        if (tag and tag[0] in ("SCENE","SCENE_TO_EXIT") and
                (key==(25,16,20,0,6,4) or (tag[1]==25 and key[:4]==(1,0,0,1) and key[-1]==14)) and
                len(entering)==len(playing)==1 and entering[0]<=playing[0]<=t and
                published.get(tag[2])==t):
            report["playback"] = dict(frame=t,token=tag[2])
    boundary = visit["boundary"] or {}
    requests = [int(stamp) for row in calls for name,stamp,actor,rule,op,result in [row.split()]
                if name=="Helic_30" and actor=="27" and op=="eProc_ChangeMap" and result=="-1"]
    report["scripted_exit"] = bool(report["playback"] and len(ray)==1 and
        entering[0]<=ray[0]<=stop and boundary.get("event")=="EXIT" and
        boundary["target"].lower()=="poloc_30" and setup["final_map_requests"]==[27]
        and requests==[stop])
    return report


def damage(setup, combat, pools, *, drops=None, calls=()):
    """Keep ambiguous HP transitions visible but out of the verified chain."""
    events = {}
    for row in combat:
        p = row.split()
        if p[:2] != ["COMBAT", "Helic_30"] or p[3:5] != ["14", "garde_tfeu"]:
            continue
        require(len(p) == 11, "malformed guardian damage")
        events.setdefault(int(p[2]), []).append(tuple(map(int, p[5:])))
    if drops:
        # The legacy helper only recognizes positive, fixed-maximum drops.
        # A roster change can rescale the pool before an attack and the last
        # subtraction can saturate at zero. Use actual COMBAT operands here.
        watched = {tick: [] for tick in drops}
        for row in calls:
            _, stamp, actor, rule, node, result = row.split()
            if actor == "14" and int(stamp) in watched:
                watched[int(stamp)].append((rule,node,result))
        reactions = []
        for tick,(edge, expected, hp, maximum) in drops.items():
            rows = events.get(tick, [])
            require(len(rows) == 1 and rows[0][1:5] == (expected,hp,expected-hp,int(not hp)),
                    "guardian combat does not match observed drop")
            reactions.append(dict(tick=tick, edge=edge, world_ticks=(tick-1,tick),
                                  before=rows[0][1], after=hp, maximum=maximum,
                                  damage_branch=boss_evidence.guardian_damage_branch(watched[tick]),
                                  operands=boss_evidence.guardian_operands(watched[tick])))
        setup["guardian_reactions"] = reactions
    verified = []
    for hit in setup["guardian_reactions"]:
        tick = hit["tick"]
        rows = events.get(tick, [])
        operands = hit["operands"] or {}
        if len(rows) != 1 or operands.get("self_custom_bit") != 29 or not hit["damage_branch"]:
            continue
        life, before, after, amount, killed, owner = rows[0]
        if (life > 0 and 0 <= owner <= 4 and
                (before, after, amount, killed) ==
                (hit["before"], hit["after"], min(13,hit["before"]), int(not hit["after"]))):
            verified.append(dict(tick=tick, life=life, owner=owner, before=before, after=after,
                                 maximum=hit["maximum"], comparisons=operands["integer_equalities"]))
    pairs = []
    for a, b in zip(verified, verified[1:]):
        # Party scaling can change the initial 30 HP pool to 45 before the
        # first hit. Compare the observed maxima across the hit interval.
        # native_body already checked every intervening scaled sample.
        continuous = bool(drops) or (
            a["after"] == b["before"] and a["maximum"] == b["maximum"] and
            all(pools.get(t) == (a["after"], a["maximum"]) for t in range(a["tick"], b["tick"])))
        if a["life"] == b["life"] and a["tick"] < b["tick"] and continuous:
            pairs.append((a["tick"], b["tick"]))
    return verified, pairs


def native_body(visit, setup, lines):
    """Verify key 1159 and actor 14 from the host, independent of the trace receipts."""
    records = visit["guardian"]
    start = records[0]["frame"]
    removed = records[1]["frame"] if len(records) > 1 else None
    end = records[-1]["frame"]
    progress = setup["candidate_bit_1159"]
    require(progress and not progress["initial"] and
            (progress["changes"] == [(removed, True)] if removed else
             not any(t <= start for t,_ in progress["changes"])), "unverified guardian key 1159")
    edges = {t:k[5:] for _,t,k in visit["rows"] if k[1:5] == (14,11,13,0) and k[-1] in (5,7)}
    drops = {}
    cells = None
    # Scaling preserves the last damage fraction across roster changes.
    hp, maximum = None, None
    for row in lines:
        if row.startswith("CELLS "):
            key = frame_key((row + "\n").encode("ascii"))
            require(key and cells is None, "invalid guardian cell snapshot")
            cells = key[1]
        if not row.startswith("WORLD "):
            continue
        fields = row.split()
        tick = int(fields[1])
        require(cells == tick, "missing or misaligned guardian cells")
        cells = None
        if tick < start:
            continue
        body = [e.split(",") for e in fields[6:] if e.startswith("14,")]
        require(len(body) == 1 and len(body[0]) >= 9 and int(fields[4]) == len(fields)-6,
                "missing or ambiguous guardian body")
        flags, current, cap = map(int, body[0][3:6])
        require(cap in (30,45,60,75) and flags & 23 == (3 if removed and tick >= removed else 6),
                "guardian activation/deactivation mismatch")
        if tick == start:
            require(current == cap, "guardian pursuit without full pool")
            hp, maximum = current, cap
        expected = max(1, (hp*cap + maximum//2)//maximum) if hp else 0
        if tick in edges:
            require(expected and current == max(0, expected-13) and (current or edges[tick][1] == 7),
                    "incorrect guardian drop")
            drops[tick] = edges[tick], expected, current, cap
            hp, maximum = current, cap
        else:
            require(current == expected, "unexplained guardian pool change")
        if tick == end:
            return drops
    raise ValueError("guardian marker outside recording")


def party(stream, stop, start, released, native_frames=None):
    """Detect a stationary two-player tail with no healthy hero, never infer a wipe."""
    poses, pools = {}, {}

    def rows():
        for row in stream:
            p = row.split()
            if p[0] == "STATE":
                poses[int(p[1])] = tuple(p[2:9])
            if p[0] == "WORLD":
                tick = int(p[1])
                body = [e.split(",") for e in p[6:] if e.startswith("14,")]
                require(len(body) <= 1, "duplicate guardian in world")
                if body:
                    record, = body
                    require(len(record) >= 9, "incomplete guardian")
                    flags, hp, maximum = map(int, record[3:6])
                    if flags & 4 and not flags & 1:
                        pools[tick] = hp, maximum
                    poses[tick] += tuple(record[3:9])
            yield row

    stationary = stalled = 0
    previous = original = None
    eligible = 0
    for tick, ids, hp, dead, scene, gate in spectator_evidence.frames(rows(), stop):
        alive = sum(1 << i for i, uid in enumerate(ids) if uid and hp[i] > 0 and not dead & (1 << i))
        if tick == start:
            original = ids
            eligible = alive
            if native_frames is not None:
                require(alive and not scene and not gate, "no active guardian fighter at pursuit")
        if native_frames is not None:
            native_frames.append((tick, ids, hp, dead, scene, gate))
            if original:
                for i, uid in enumerate(ids):
                    if (uid and uid != original[i]) or dead & (1 << i):
                        eligible &= ~(1 << i)
        if released and tick == released["frame"]:
            original_mask = sum(1 << i for i, uid in enumerate(ids) if uid and uid == original[i])
            if native_frames is not None:
                original_mask &= eligible
            require(not scene and not gate and not released["fighters"] & ~(alive & original_mask),
                    "release lacks a living original fighter")
        pose = poses.pop(tick)
        # STATE carries only the first two positions. A third or fourth owner
        # makes this stationary-tail diagnosis inconclusive.
        valid = (tick >= start and not scene and not gate and all(ids[:2])
                 and not any(ids[2:]) and tick in pools and pools[tick][0] > 0)
        sample = (ids, pose) if valid else None
        stationary = stationary + 1 if sample and sample == previous else int(valid)
        stalled = min(stationary, stalled + 1) if hp[:2] == (0, 0) else 0
        previous = sample
    return dict(last=tick, owners=ids, hp=hp, dead=dead, alive=alive, guardian=pools.get(tick),
                stationary_frames=stationary, no_healthy_stationary_frames=stalled), pools


def native_spectator(visit, frames, seat, life, release):
    """Require actual LIFE placement; never manufacture BOSS/END_BOSS for the rule auditor."""
    require(1 <= seat <= 4, "invalid spectator seat")
    records = visit["guardian"]
    start = records[0]["frame"]
    released = release and release["frame"]
    index, bit = seat-1, 1 << (seat-1)
    deaths, placements = set(), {}
    for row in life:
        p = row.split()
        if p[:1] == ["DEATH"] and len(p) == 3 and int(p[2]) == bit:
            deaths.add(int(p[1]))
        if p[:1] == ["LIFE"] and len(p) == 7 and p[6] == "2":
            tick = int(p[1])
            require(tick not in placements, "duplicate native return")
            placement = tuple(map(int,p[2:6]))
            require(all(0 <= placement[i] <= 15 for i in (0,2,3)), "invalid placement mask")
            placements[tick] = placement
    origin = frames[start-1][1][index]
    owner = origin
    first = returned = None
    for tick, ids, hp, dead, scene, gate in frames[start-1:]:
        if not owner and not ids[index]:
            continue
        owner = owner or ids[index]
        require(ids[index] == owner, "spectator identity changed")
        if not first:
            if origin and not dead & bit:
                continue
            require(dead & bit and (not released or tick <= released), "missing spectator lock")
            require(not origin or (tick > start and tick-1 in deaths), "no native fighter death")
            first = tick
        if dead & bit:
            require(not returned and hp[index] == 0, "spectator gained HP or died again")
            continue
        if not returned:
            require(released and tick > released and not scene and not gate, "early spectator release")
            row = placements.get(tick)
            living = sum(1 << i for i, uid in enumerate(ids)
                         if i != index and uid and hp[i] > 0 and not dead & (1 << i))
            require(row and row[0] == dead and row[2] & row[3] & living,
                    "no same-tick supported return beside a survivor")
            returned = tick
        require(hp[index] > 0, "missing post-release health")
    require(first, "missing spectator evidence")
    interrupted = any(row[-1] for row in frames)
    wiped = (visit["boundary"] or {}).get("event") == "WIPE"
    last = frames[-1][0]
    return dict(level=visit["level"], seat=seat, group=records[0]["group"], token=records[0]["token"],
                activation=start, phases=[], terminal=records[2]["frame"] if len(records)==3 else None,
                release_tick=released, observed_through=last, cause="death" if origin else "late_join",
                spectator_from=first, placement=returned, wiped=wiped, interrupted=interrupted,
                verified_release=bool(returned and not interrupted and not wiped and last-returned >= 29))


def review_positive_exit(setup, removed, bits, pools, hits, pairs):
    """Flag a complete sequence for manual review only. Never grant a kill."""
    if (len(removed) != 1 or len(bits) != 1 or setup["retired"] or
            (setup["boundary"] or {}).get("event") != "EXIT" or
            len(setup["final_map_requests"]) != 1 or not 1 <= setup["final_map_requests"][0] <= 65536
            or len(hits) != 3 or len(pairs) != 2):
        return False
    body = removed[0]
    tick = body["frame"]
    expected = body["hp"], body["maximum"]
    return (all((n, 3, n == 3) in hit["comparisons"] for n, hit in enumerate(hits, 1))
            and hits[-1]["tick"] < tick <= bits[0]["frame"]
            and (hits[-1]["after"], hits[-1]["maximum"]) == expected
            and pools.get(tick - 1) == expected
            and not any(t > tick for t in pools))


def audit(trace, calls, world, combat, life, rules, seat=None):
    """All inputs belong to one host. Never count records from the next map."""
    visits = parse_trace(trace)
    require(len(visits) == 1 and trace.splitlines()[:1] == [b"VISIT 1 Helic_30"],
            "need one fresh Helic_30 visit")
    visit = visits[0]
    boundary = visit["boundary"] or {}
    event = boundary.get("event")
    stop = boundary.get("tick")
    tags = {"BOSS", "PHASE", "END_BOSS"}
    locked = any(e in tags for e, _, _ in visit["applied"].values())
    native = visit["guardian"]
    start = end = group = token = released = None
    phases = []
    if native:
        start, group, token = native[0]["frame"], native[0]["group"], native[0]["token"]
        if native[-1]["event"] == "END":
            end = native[-1]["frame"]
        released = next(iter(visit["releases"]), None)
    elif locked:
        start, phases, end, group, token = spectator_evidence.encounter(visit, rules)
        released = next((r for r in visit["releases"]
                         if (r["group"], r["token"]) == (group, token)), None)
    calls = list(calls)
    setup = boss_evidence.audit(visit, calls, world.splitlines(True), include_encounters=locked)
    require(setup["edge"] == (1, 2) and (start is None or start == setup["activation"]),
            "first pursuit mismatch")
    start = setup["activation"]
    last = setup["paired"]
    require(all(t <= last for _, t, _ in visit["rows"]) and
            all(r["frame"] <= last for key in ("guardian", "controller_bits", "retired", "removed", "releases")
                for r in visit[key]), "evidence outside visit")
    lines = world.decode("ascii").splitlines()
    native_frames = [] if native else None
    drops = native_body(visit, setup, lines) if native else None
    final, pools = party(lines, stop, start, released, native_frames)
    require(last == final["last"], "world and native frame mismatch")
    confirmed, pairs = damage(setup, combat, pools, drops=drops, calls=calls)
    post = aftermath(visit,setup,calls,lines,confirmed,pairs)
    if len(native) >= 2:
        require(post["script_finished"] and post["deactivated"] == native[1]["frame"],
                "guardian deactivation lacks matching hit and script evidence")
    removed = [r for r in visit["removed"] if (r["actor"], r["family"], r["model"])
               == (14, 11, 13)]
    review_exit = review_positive_exit(setup, removed, visit["controller_bits"], pools,
                                       confirmed, pairs)
    outcome = {"EXIT": "natural_exit", "TEST_EXIT": "forced_exit", "WIPE": "wipe"}.get(event)
    if not outcome:
        if event:
            outcome = event.lower()
        elif final["no_healthy_stationary_frames"] >= 60:
            outcome = "stopped_party"
        elif released:
            outcome = "released_in_visit"
        else:
            outcome = "bounded"
    spectator = None
    if seat and native:
        spectator = native_spectator(visit, native_frames, seat, life, released)
    elif seat and locked:
        spectator = spectator_evidence.audit(trace, life, lines, seat, rules)
    verified = bool(spectator and spectator["verified_release"] and outcome in
                    ("natural_exit", "released_in_visit") and final["alive"])
    return dict(outcome=outcome, boundary=boundary or None, activation=start, final=final,
                guardian=native, aftermath=post,
                reactions=setup["guardian_reactions"], confirmed_hits=confirmed,
                repeated_damage_pairs=pairs, controller=setup["guardian_controller"],
                candidate_bit_1159=setup["candidate_bit_1159"],
                controller_bits=visit["controller_bits"], retired=setup["retired"],
                removed=removed, final_map_requests=setup["final_map_requests"],
                review_positive_removal_and_exit=review_exit,
                review_retirement_and_exit=setup["review_retirement_and_exit"],
                group=group, token=token, phases=phases, terminal=end, release=released,
                spectator=spectator, verified_spectator_return=verified)


def inspect(folder, seat=None):
    traces = sorted(folder.glob("*.trace"))
    worlds = list(folder.glob("*.world.log"))
    require(traces and len(worlds) == 1, "missing trace or ambiguous world recording")
    path = traces[0]
    combat = folder / "combat.log"
    rules = Path(__file__).with_name("reviewed.rules").read_text(encoding="ascii")
    with path.with_suffix(".trace.ai").open() as calls:
        return audit(path.read_bytes(), calls, worlds[0].read_bytes(),
                     combat.read_text().splitlines() if combat.exists() else [],
                     path.with_suffix(".life.log").read_text().splitlines() if seat else [],
                     rules, seat)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--seat", type=int, choices=range(1, 5))
    cli.add_argument("--require-return", action="store_true")
    cli.add_argument("--require-outro", action="store_true",
                     help="Demand the scripted guardian departure, cinematic and native Poloc_30 exit")
    args = cli.parse_args()
    if args.require_return and not args.seat:
        cli.error("--require-return needs --seat")
    try:
        result = inspect(args.folder, args.seat)
    except (OSError, ValueError, IndexError, KeyError) as error:
        cli.error(str(error))
    print(json.dumps(result, indent=2))
    if args.require_return and not result["verified_spectator_return"]:
        raise SystemExit("No verified in-visit spectator return")
    if args.require_outro and not result["aftermath"]["scripted_exit"]:
        raise SystemExit("No confirmed post-guardian cinematic exit")
