"""Offline Rhop_10 intermission diagnostic; never a victory or exit proof.

python -B -m qa.razor_intermission FOLDER [FOLDER ...]
python -B -m qa.razor_intermission FOLDER --sidecar PATH
python -B -m qa.razor_intermission FOLDER --shared-required

The direct razor_live recording starts both clocks at 1. OSRI1 actions use
local frames and precede the matching global WORLD flush. Keep publication,
trace observations and native continuity separate, even in a partial run.
"""
import argparse
from collections import defaultdict, namedtuple
from contextlib import ExitStack
import json
from pathlib import Path
import re
import sys
from types import SimpleNamespace

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from campaign.compile_events import parse_trace, require
from qa import razor_live as live, razor_victory as victory


# P61 OSRI1: fields after the sequence, local frame and record type.
Frame = namedtuple("Frame", "tick scene movie skip scan")
Body = namedtuple("Body", "id matches root depth parent same family model flags custom init "
                          "hp maximum intel ni reflex nr life tracked")
# The wire's "finish" field is integer #51.D110: 0 running, 1 end, 2 advance.
C2 = namedtuple("C2", "gate hits page wait dialog index signal finish speaker shell")
Event = namedtuple("Event", "op caller target rule before after hp maximum source same "
                            "intel reflex cursor signal arg")
Edge = namedtuple("Edge", "id reflex old new count same")
Loss = namedtuple("Loss", "life before after damage defeated owner cause same")
ROWS = dict(FRAME=Frame, BODY=Body, C2=C2, EVENT=Event, EDGE=Edge, LOSS=Loss)
ENGINE = {"KILLED", "RETIRED", "INIT", "FORCED_ON", "FORCED_OFF", "CLEAR",
          "INSERT", "DESINIT", "SECTOR_OFF"}
SCRIPT = {"ACTIVATE", "DEACTIVATE", "WAIT", "CHANGE_CALL", "KILL_CALL",
          "SET", "MAX", "SUB", "SUBGET"}
PROFILE = {18: (15, 17, 0, 3), 20: (16, 19, 25, 4), 49: (15, 38, 3, 1),
           51: (15, 39, 9, 0), 55: (15, 39, 9, 0)}
LABELS = {20: (b"Rhop", b"SUN_Rhop_MK1"), 49: (b"Gen_Cinematique", b"THX_BlaBla"),
          51: (b"Gen_Cinematique", b"OLD_THX")}
SETTERS = ("eProc_SetHitPoints", "eProc_SetHitPointsMax")
SUBS = ("eProc_SubHitPoints", "eFunc_SubAndGetHitPoints")
# (one-based rule, advanced cursor) for the five retail two-point sites.
# I18 uses rule 3, unlike the other four. See combat/check_rhop.py.
RETURN_SITE = {2: (1, 107), 4: (1, 118), 13: (1, 117), 18: (3, 107), 19: (1, 107)}
# P69 dispatches (one-based rule and next cursor) on the normal C2 route.
CHANGE_SITE = {(51, 1, 6): (4, (25,)), (51, 6, 4): (1, (159,)), (51, 4, 2): (3, (940,)),
               (49, 1, 2): (1, (26,)), (49, 2, 3): (1, (64,)), (49, 3, 2): (2, (14, 68)),
               (49, 2, 1): (1, (45,))}


def groups(stream):
    """Consume only complete groups. Never resync at a later FRAME."""
    local, actions, flush = 1, [], []
    for seq, raw in enumerate(stream, 1):
        error = f"OSRI1 line {seq}, expected local frame {local}"
        require(raw.endswith(b"\n") and len(raw) <= 512, f"torn/oversize {error}")
        fields = raw[:-1].decode("ascii").split(" ")
        require(fields[:3] == ["OSRI1", str(seq), str(local)] and len(fields) >= 4, error)
        kind, args = fields[3], fields[4:]
        cls = ROWS.get(kind)
        require(cls and len(args) == len(cls._fields), f"bad record/arity: {error}")
        op = []
        if cls is Event:
            op = [args.pop(0)]
            require(op[0] in ENGINE | SCRIPT, f"unknown operation: {error}")
        values = list(map(int, args))
        require(all(str(n) == s and -2**31 <= n < 2**32 for s, n in zip(args, values)),
                f"noncanonical operand: {error}")
        row = cls(*op, *values)
        if cls in (Edge, Event, Loss):
            require(not flush, f"action inside flush: {error}")
            actions.append(row)
            continue
        require(cls is (Frame, Body, Body, Body, C2)[len(flush)], f"wrong flush order: {error}")
        if cls is Body:
            require(row.id == (20, 49, 51)[len(flush)-1], f"wrong BODY order: {error}")
        flush.append(row)
        if cls is C2:
            yield local, actions, *flush
            local, actions, flush = local+1, [], []
    require(local > 1 and not actions and not flush, f"empty or incomplete OSRI1 at {local}")


def lines(path, optional=False):
    if optional and not path.exists():
        return []
    data = path.read_bytes()
    require(data.endswith(b"\n"), f"empty or torn {path.name}")
    return data.decode("ascii").splitlines()


def published(stream, world):
    for raw in stream:
        if raw.startswith(b"WORLD "):
            _, stamp, *fields = raw.split()
            tick = int(stamp)
            require(tick == len(world)+1, f"unexpected WORLD {tick}")
            actors = world[tick] = {}
            for entity in fields[4:]:
                uid, family, model, flags, hp, maximum, *_ = entity.split(b",")
                actor = int(uid)
                if actor in LABELS:
                    require(actor not in actors and LABELS[actor] == (family, model),
                            f"ambiguous WORLD #{actor} at {tick}")
                    actors[actor] = int(flags), int(hp), int(maximum)
        yield raw


def recording(folder):
    """Reuse the actual peer replay, scene verifier and boss setup reader."""
    trace = live.one_file(folder, "*.trace")
    raw = trace.read_bytes()
    # The ride reader understands the optional VEHICLE subscription, mounted
    # commands and WIPE display. It in turn uses this module's OSRI1 parser.
    if b" EXIT " in raw or b" Rhop_10 24 17 22 " in raw or (folder/"wipe.txt").exists():
        from qa import razor_flight as flight
        return flight.recording(folder)  # includes the opening isolation check
    plan = json.loads((folder/"route.json").read_bytes())
    pilot = plan.get("pilot", 1)
    require(plan["level"] == live.LEVEL and plan["players"] == 4 and
            type(pilot) is int and pilot in (1, 2, *live.OPENING_CYCLES) and
            type(plan["frames"]) is int and 5500 <= plan["frames"] <= 216000 and
            plan["rules_sha256"] == live.digest(live.RULES) and
            re.fullmatch("[0-9a-f]{64}", plan["host_sha256"]), "unexpected razor_live route")
    for name in live.FORBIDDEN:
        require(not (folder/name).exists(), f"unexpected {name}")
    visits = parse_trace(raw)
    require(raw.endswith(b"\n") and raw.splitlines()[:1] == [b"VISIT 1 Rhop_10"] and
            len(visits) == 1, "need one complete fresh Rhop_10 trace")
    visit = visits[0]
    require(not visit["applied"] and not visit["releases"] and not visit["entries"],
            "unexpected rule, lock or entry")
    require(not any(r["actor"] == 20 for r in visit["removed"] + visit["retired"]),
            "shell removal/retirement breaks continuity")
    intro = [(t, key[2:], visit["automatic"].get(line)) for line, t, key in visit["rows"]
             if key[1] == 50]
    require(intro == [(1, (15, 39, 0, 1, 6), None),
                      (3, (15, 39, 0, 6, 4), ("SCENE", 50, 1)),
                      (5007, (15, 39, 0, 4, 2), ("END_SCENE", 50, 1))] and
            any(t == 1 and key[1:] == (1, 0, 0, 1, 1, 14) for _, t, key in visit["rows"]),
            "missing native intro")
    ledger = lines(trace.with_suffix(".life.log"))
    calls = lines(trace.with_suffix(".trace.ai"))
    positions, world = {}, {}
    with ExitStack() as stack:
        peers = [live.Peer(stack.enter_context((folder/f"peer-{i}.log").open("rb")), i, pilot)
                 for i in live.SEATS]
        stream = stack.enter_context(live.one_file(folder, "*.world.log").open("rb"))
        wire = live.paired(published(stream, world), peers, positions)
        setup, pools, scenes, _, living = victory.setup_and_pools(visit, calls, wire, 1)
    last = setup["paired"]
    require(setup["handoff"] == 5007 and setup["pool"] == setup["activation"] == 5012 and
            last == len(world) <= plan["frames"] and all(p.fire and min(p.fire) > 5012 for p in peers),
            "wrong startup, frame budget or four-seat fire")
    if visit["boundary"]:
        victory.encounter(raw)
        require([s.lower() for s in lines(folder/"exit-proof.txt")] == [f"{last} rhop_10 end_10 0"]
                and [s.lower() for s in lines(folder/"transition.txt")] == [f"{last} end_10"],
                "mismatched departure receipts")
    else:
        require(last == plan["frames"] and not any((folder/n).exists() for n in live.RECEIPTS),
                "short recording or stale receipt")
    edges = defaultdict(list)
    for _, t, key in visit["rows"]:
        require(1 <= t <= last, f"edge outside visit at {t}")
        _, actor, family, model, reflex, old, new = key
        if actor in PROFILE:
            profile = PROFILE[actor]
            require((family, model) == profile[:2] and reflex in (0, 1) and old != new and
                    1 <= min(old, new) <= max(old, new) <= profile[2+reflex],
                    f"wrong #{actor} edge at {t}")
            edges[t].append(Edge(actor, reflex, old, new, profile[2+reflex], 1))
    ops, previous = defaultdict(list), 0
    for row in calls:
        level, stamp, uid, rule, op, result = row.split()
        t = int(stamp)
        require(level == live.LEVEL and previous <= t <= last and t > 0, f"bad AI clock at {t}")
        ops[t, int(uid)].append((int(rule), op, int(result)))
        previous = t
    shots = lines(folder/"shot.log")
    previous = 0
    for row in shots:
        p = row.split()
        require(len(p) == 12 and p[0] == "SHOT" and p[3] in ("ALLOC", "MARK", "EXPIRE", "RELEASE"),
                "malformed SHOT")
        if p[1] == "Menu" and not previous:
            continue
        t = int(p[2])
        require(p[1] == live.LEVEL and previous <= t <= last and t > 0, f"wrong SHOT timeline at {t}")
        previous = t
    if pilot in (4, *live.FLIGHT_PILOTS):
        live.verify_isolation(visit, shots)
    return SimpleNamespace(folder=folder, plan=plan, visit=visit, calls=calls, setup=setup, last=last,
                           world=world, pools=pools, positions=positions, scenes=scenes, living=living,
                           peers=peers, edges=edges, ops=ops, shots=shots, ledger=ledger,
                           impact=victory.impact_lines(trace, optional=True),
                           combat=lines(folder/"combat.log", True))


def span(rows, t, **data):
    if rows and rows[-1]["last"] == t-1 and all(rows[-1][k] == v for k, v in data.items()):
        rows[-1].update(last=t, ticks=t-rows[-1]["first"]+1)
    else:
        rows.append(dict(first=t, last=t, ticks=1, **data))


def timeline(r):
    """Show trace intervals and publications even when native evidence is missing."""
    shell, controller, dialogue = [], [], []
    for t, edges in r.edges.items():
        for e in edges:
            if not e.reflex and e.id in LABELS:
                {20: shell, 51: controller, 49: dialogue}[e.id].append((t, e.old, e.new))
    entry = next((t for t, _, new in shell if new == 24), None)
    change = next((t for t, old, new in shell if (old, new) == (24, 6)), None)
    ready = next((t for t, old, new in shell if (old, new) == (6, 8)), None)
    play = next((t for t, a, b in controller if (a, b) == (6, 4)), None)
    end = next((t for t, a, _ in controller if a == 4), None)
    setters = [(t, op, v) for (t, actor), rows in r.ops.items() if actor == 20
               for _, op, v in rows if op in SETTERS]
    reset = next((t for t, op, _ in setters if change and t >= change), None)
    last_ai = {uid: max((t for t, actor in r.ops if actor == uid), default=None)
               for uid in (20, 49, 51)}
    view = []
    for t in range(entry or 5012, r.last+1):
        row = r.world[t].get(20)
        status = "absent" if row is None else "active" if t in r.pools else "inactive"
        span(view, t, status=status, flags_hp_max=row)
    return dict(phase24=entry, controller=controller, dialogue=dialogue, last_ai=last_ai, playback=play,
                left_playback=end, playback_ticks=end-play if play and end else None,
                open_playback_window=r.last-play+1 if play and not end else None,
                world=view, handoff=change, setters=setters, reset_candidate=reset,
                phase8=ready, last_shell_edge=shell[-1] if shell else None)


def rebounds(r, history):
    """Check all damage records and run first_arena on the real published prefix.

    The prefix ends at phase 24, before the visibility gap. Never patch a pool,
    shorten the recorded visit on disk or treat the prefix as a complete audit.
    """
    entry, reset = history["phase24"], history["reset_candidate"]
    end = entry or r.last
    if entry and entry not in r.pools:
        end -= 1
    r.hits, r.contacts, returns = victory.damage_rows(
        r.combat, r.impact, r.last, 5012, reset, r.shots, evidence=(r.visit, r.living, r.scenes))
    require(all(t <= end for t in returns), "late return after phase 24")
    prefix = dict(r.visit, rows=[row for row in r.visit["rows"] if row[1] <= end], boundary=None)
    report = live.first_arena(
        prefix, dict(r.setup, paired=end), r.pools, r.scenes, r.living,
        [s for s in r.calls if int(s.split()[1]) <= end],
        [s for s in r.combat if int(s.split()[2]) <= end],
        [s for s in r.impact if int(s.split()[1 if s.startswith("REBOUND ") else 2]) <= end],
        r.peers, r.positions, r.shots)
    r.life = report["life"]
    r.returns = returns
    return report["contacts"]


def check_life(r, h):
    """Distinguish a recovery hold, an unowned callback and a real ride loss."""
    start = next((t for t, a, b in h["controller"] if (a, b) == (1, 6)), None)
    pauses = ["PAUSE 3 1 0", "PAUSE 5007 0 0"]
    death = crash = release = None
    casualty = getattr(r, "casualty", None)
    held = (2, casualty["seconds"], 0, 0, 1) if casualty else (0, 0, 0, 0, 0)
    unowned, samples = [], {}
    if hasattr(r, "ride"):
        from qa import razor_flight as flight
        require(start and h["phase8"], "ride without C2 or arena reset")
        pauses.append(f"PAUSE {start} 1 0")
        vehicles = {t: f.vehicle for t, f in r.frames.items() if f.vehicle is not None}
        deliveries = [p.vehicles for p in r.peers]
        require(deliveries == [len(vehicles)]*4 or
                r.plan.get("pilot") not in live.FLIGHT_PILOTS and deliveries == [0]*4,
                "partial peer VEHICLE delivery")
        phases = [(t, a, b) for t, axis, a, b in r.ride if not axis]
        board = next((t for t, a, b in phases if a in (1, 21) and b == 13), None)
        stop = next((t for t, a, b in phases if a == 13), getattr(r, "ending_start", r.last+1))
        require(board and h["left_playback"] and h["left_playback"] < board and
                max(board+1, h["phase8"]) < stop and
                (board, 1, 1, 3) in r.ride and vehicles.get(start-1) == flight.ZERO and
                not any(t in vehicles for t in range(start, board+1)),
                "missing physical hold or #24 boarding")
        mount = flight.mount_prefix(r)
        for t in range(board+1, stop):
            v = vehicles.get(t)
            require(v and v[:7] == mount and
                    tuple(map(float, v[7:10])) == r.frames[t].xyz and not r.frames[t].shell,
                    f"missing or stale #24 VEHICLE at {t}")
        crash = next((t for t, a, b in phases if (a, b) == (12, 20)), None)
        if crash:
            require([(a, b) for t, a, b in phases if stop <= t <= crash] in (
                    [(13, 12), (12, 20)], [(13, 6), (6, 12), (12, 20)],
                    [(13, 15), (15, 12), (12, 20)]), "unbound #24 crash")
        release = next((t for t in vehicles if t >= stop), None)
        if release:
            require(not crash and release > h["phase8"] and
                    any(stop <= t <= release-12 and a == 6 and b in (5, 7) for t, a, b in phases) and
                    all(vehicles.get(t) == flight.ZERO for t in range(release, r.last+1)),
                    "unbound ride release")
            pauses.append(f"PAUSE {release} 0 0")
        death = next((t for t, f in r.frames.items() if f.dead == 15), None)
        require(bool(death) == (bool(r.visit["boundary"]) and not hasattr(r, "ending_start")), "unpaired ride death/WIPE")
        if death:
            # Only the delayed P92 branch, not the #51 kill or #24 crash,
            # can corroborate a shared DEATH followed by a WIPE display.
            require(crash and h["phase8"] < crash < death, "early ride death")
            r.death = death
            ride = {}
            args = flight.branch(r, h["left_playback"], h["phase8"], ride)
            flight.outcome(r, *args, ride)
            if casualty:
                require(ride.get("default_placement") and ride["callback"] == 24,
                        "missing casualty #24 default placement")
            require(not any(t > death for t, uid in r.ops) and
                    not any(t > death for _, t, _ in r.visit["rows"]) and
                    not any(t >= death for t in r.hits), "native action during WIPE")
        for t in range(start, r.last+1):
            f = r.frames[t]
            if death and t >= death:
                require(f.dead == 15 and not any(f.health+f.samples+f.keys), f"live WIPE at {t}")
            else:
                require(f.dead == held[0], f"unexpected ride death mask at {t}")
    receipts, earlier = [], []
    previous = 0
    for row in r.ledger:
        p = row.split()
        require(len(p) >= 2, "malformed life receipt")
        if p[0] not in ("LIFE", "PAUSE", "DEATH", "UNOWNED", "WIPE"):
            continue
        t = int(p[1])
        require(previous <= t <= (death or r.last) and t > 0, f"stale life receipt at {t}")
        previous = t
        if p[0] == "LIFE":
            require(len(p) == 7 and t not in samples, f"duplicate or malformed LIFE at {t}")
            samples[t] = tuple(map(int, p[2:]))
            if hasattr(r, "ride"):
                require(samples[t][0] == r.frames[t].dead, f"wire LIFE mismatch at {t}")
                if start <= t < (release or death or r.last+1):
                    require(t % 60 == 0 and samples[t] == held,
                            f"unexpected paused LIFE at {t}")
        elif p[0] == "UNOWNED":
            require(crash and crash < t < r.last and not death and len(p) == 2 and
                    (not unowned or t > unowned[-1]), f"unbound UNOWNED at {t}")
            unowned.append(t)
        elif p[0] == "DEATH" and start and t < start-1:
            require(len(p) == 3 and int(p[2]) in (1, 2, 4, 8), f"bad early DEATH at {t}")
            earlier.append((t, int(p[2])))
        elif p[0] in ("WIPE", "DEATH"):
            receipts.append(row)
    require([s for s in r.ledger if s.startswith("PAUSE ")] == pauses, "wrong LIFE pause history")
    require(len(set(earlier)) == len(earlier) and
            all(t+1 in samples and samples[t+1][0] & bit for t, bit in earlier) and
            receipts == ([f"DEATH {death-1} 15"] if death else []) and
            (not death or samples.get(death) == (15, 0, 0, 0, 4)), "unpaired DEATH/LIFE")
    require(all(t in samples for t in range(60, (death or r.last)+1, 60)), "missing periodic LIFE")
    result = dict(pause=start if hasattr(r, "ride") else None, release=release, crash=crash,
                  death=death, unowned=len(unowned), first_unowned=unowned[0] if unowned else None)
    if casualty:
        result["placement"] = ride["default_placement"]
    return result


def tagged_movie(visit):
    return any(actor == 51 for _, actor, _ in visit["automatic"].values())


def movie_window(visit, *, shared_required=False):
    """Local [play, board). AUTO identifies the controller; the close EDGE is #24."""
    tags = visit["automatic"]
    if not tagged_movie(visit):
        require(not shared_required, "missing shared #51 AUTO pair (historical zero-token mode)")
        return None
    rows = visit["rows"]
    pair = [(t, key[1:], tags[line]) for line, t, key in rows
            if line in tags and tags[line][1] == 51]
    require(len(pair) == 2 and not visit["applied"] and not visit["releases"],
            "need exactly one closed group-zero #51 AUTO pair")
    (p, opening, begin), (q, closing, end) = pair
    token = begin[2]
    require(opening == (51, 15, 39, 0, 6, 4) and closing == (24, 17, 22, 1, 1, 3)
            and begin == ("SCENE", 51, token) and end == ("END_SCENE", 51, token)
            and 0 < token <= 0xffffffff and 0 < q-p <= 18000
            and all(actor == 51 or other != token for _, actor, other in tags.values()),
            "wrong #51 playback, token, timeout or #24 handback")
    require(not any(row["frame"] <= q and row["actor"] in (1, 18, 20, 24, 25, 37, 49, 51)
                    for row in visit["removed"] + visit["retired"]), "lost #51 cast before boarding")
    # P140's parser also admits the native I8 skip route. This diagnostic
    # requires normal E104, with the two paired Ray changes on each side.
    controller = [(t, k[4:]) for _, t, k in rows if k[1] == 51]
    finish = controller[-1][0]
    require(controller == [(p-1, (0, 1, 6)), (p, (0, 6, 4)), (finish, (0, 4, 2))]
            and p < finish < q, "skip or mistimed #51 controller")
    ray = [(t, *k[4:]) for _, t, k in rows if k[1] == 1]
    state = {axis: new for t, axis, _, new in ray if t < p}
    during = [edge for edge in ray if p <= edge[0] <= q]
    landing = state == {0: 3, 1: 3}
    mode = 2
    if landing:
        require(len(during) >= 4 and during[2][-1] in (2, 37), "missing survivor landing mode")
        mode = during[2][-1]
        require([e for e in ray if p-1 <= e[0] <= p] == [
            (p-1,0,2,3), (p-1,1,4,3), (p,0,3,41), (p,1,3,1), (p,0,41,mode), (p,1,1,4)],
            "wrong survivor landing into #51")
        during = during[4:]
    require((landing or state == {0: 2, 1: 4}) and len(during) == (8 if mode == 37 else 6),
            "missing locked Ray handoff")
    back = during[2][0]
    recoil = [(back,0,2,37), (back+1,0,37,2)] if mode == 37 else []
    require(finish < back < q-int(bool(recoil)) and during == [
        (finish, 0, mode, 10), (finish, 1, 4, 14), (back, 0, 10, 2), (back, 1, 14, 4),
        *recoil,
        (q, 1, 4, 2), (q, 0, 2, 10)], "mistimed Ray cleanup or mount")
    ride = [(t, *k[4:]) for _, t, k in rows if k[1] == 24 and t <= q]
    via = ride[0][0] if ride and ride[0][1:] == (0, 1, 21) else None
    require(ride == ([(via, 0, 1, 21)] if via else []) +
            [(q, 0, 21 if via else 1, 13), (q, 1, 1, 3)] and back < (via or q),
            "wrong #24 mount sequence")
    result = dict(token=token, play=p, finish=finish, ray_return=back, via=via, board=q)
    if landing:
        result["survivor"] = p-2
    return result


def movie_token(movie, t):
    return movie["token"] if movie and movie["play"] <= t < movie["board"] else 0


def movie_cleanup(movie, marks, calls, watches):
    """OSRI1 omits #24/#25 EVENT targets. Join the ordered watch to the real #20 P84."""
    p, q = movie["play"], movie["board"]
    on = marks["reactivate"]
    require(marks["wait"] == marks["controller_on"] == marks["start"] == p-1
            and marks["speaker_on"] == marks["play"] == p
            and p < marks["deactivate"] < marks["end"] == movie["finish"]
            and movie["ray_return"] < on == marks["controller_killed"] <= (movie["via"] or q)
            and q < marks["handoff"], "unpaired #51 gate, restoration or queue")
    # The AI watch records opcodes, not the target/bit operands. Match the
    # installed script's consecutive writes and the independent Ray edges.
    def dispatched(t, uid, rule, *names):
        ops = watches.get((t, uid), [])
        expected = [(rule, "eProc_"+name, -1) for name in names]
        return any(ops[i:i+len(expected)] == expected for i in range(len(ops)))

    board_rule = 1 if movie["via"] else 2
    bit = "ChangeOneCustomBit"
    require(dispatched(p-1, 18, 1, "ActivateObject") and dispatched(p, 51, 1, bit, bit)
            and dispatched(marks["end"], 51, 3, "ActivateObject", "ChangeComport",
                           "ChangeComportReflex", bit, bit)
            and dispatched(movie["ray_return"], 1, 1, "ChangeMyComportAndMyReflex")
            and dispatched(q, 24, board_rule, "ChangeComportReflex", "ChangeComport", "SetMainActor"),
            "missing #18, Ray lock/cleanup or #24 queue dispatch")
    ordered = []
    for row in calls:
        if "eProc_ActivateObject" in row or "eProc_KillPerso" in row or "eProc_SetMainActor" in row:
            _, stamp, actor, rule, op, value = row.split()
            t, uid = int(stamp), int(actor)
            if (marks["end"] < t <= q and uid == 51 or
                    t <= q and op == "eProc_SetMainActor"):
                ordered.append((t, uid, int(rule), op, int(value)))
    require(ordered == [(on, 51, rule, "eProc_ActivateObject", -1) for rule in (3, 4, 5)] +
            [(on, 51, 6, "eProc_KillPerso", -1),
             (q, 24, board_rule, "eProc_SetMainActor", -1)],
            "wrong #51 P84/kill to #24 main queue order")


def arena_subget(t, hit, contacts, calls, edges, living, event=None):
    """Bind the AI/impact verdict to the exact retail #20 dispatch when available."""
    changes = [(e.old, e.new) for e in edges if e.id == 20 and not e.reflex]
    ops = [(op, v) for _, op, v in calls]
    site = victory.arena_site(t, hit, contacts, ops, changes, living)
    i = ops.index((SUBS[1], -1))
    require(calls[i][0] == calls[i+1][0] == 1 and
            all(rule == 1 for rule, op, _ in calls[:i] if op in
                ("eCond_HitByCollider", "eFunc_GetColliderType", "eFunc_GetColliderVector")),
            f"wrong SUBGET rule at {t}")
    if site[0] == 9 or hit[4]:
        # P71 enters I15/R4 from the fall, or I12/R2 on either lethal arm.
        target = (12, 2) if hit[4] else (15, 4)
        expected = [Edge(20, 0, site[0], target[0], 25, 1)]
        if site[1] != target[1]:
            expected.append(Edge(20, 1, site[1], target[1], 4, 1))
        require([e for e in edges if e.id == 20] == expected and
                (1, "eProc_ChangeMyComportAndMyReflex", -1) in calls[i+2:],
                f"missing arena loss transition at {t}")
    if event is not None:
        require(event.op == "SUBGET" and event.rule == 1 and event.before == -1 and
                event.after & 7 == 6 and
                (event.intel, event.reflex, event.cursor, event.arg) == site,
                f"wrong SUBGET branch at {t}")


def check_timeline(r, h, death=None, *, shared_required=False, ending=None):
    """Reconcile the *whole* recording, including the tail outside first_arena."""
    entry, change, reset, ready = (h[k] for k in ("phase24", "handoff", "reset_candidate", "phase8"))
    require(len(r.returns) == 3, f"need 3 verified returns, found {len(r.returns)}")
    third = max(r.returns)
    rule = RETURN_SITE[r.returns[third].phase][0]
    require(entry and third <= entry, "missing earned intelligence ->24")
    require(any(e.id == 20 and e.reflex and e.new == 3 for e in r.edges[third]),
            f"missing third-return R3 at {third}")
    require((rule, "eProc_ChangeMyComportReflex", -1) in r.ops[third, 20] and
            (rule, "eMetaAction_ExecuteAction", -1) in r.ops[third, 20] and
            (rule, "eProc_ChangeMyComport", -1) in r.ops[entry, 20], "missing third-return action")
    movie = h["movie"] = movie_window(r.visit, shared_required=shared_required)
    r.casualty = None
    if movie:
        require(hasattr(r, "ride") and movie["board"] < r.last and
                (ending or not any(e.id == 55 for edges in r.edges.values() for e in edges)),
                "missing #24 installation window or unexpected ending")
        stop = movie["play"]-1
        if "survivor" in movie or r.frames[stop].dead == 2:
            from qa import razor_survivor as survivor
            event = survivor.life(r, stop)
            if "survivor" in movie:
                require(event.back == movie["survivor"], "wrong survivor placement before #51")
            _, seconds = survivor.peer_rows(r)
            chain = survivor.death_chain(r, stop, seconds, event)
            survivor.masks(event, chain["m7"])
            if r.frames[stop].dead == 2:
                from qa import razor_flight as flight
                r.casualty = flight.casualty(r, stop, chain)
        require(all(not any(r.frames[t].keys + r.frames[t].samples) for t in range(3, 5007)),
                "non-neutral shared intro")
    for t in range(5012, r.last+1):
        token = ending["token"] if ending and t >= ending["playback"] else movie_token(movie, t)
        require(bool(r.living[t]) == (not death or t < death) and r.scenes[t] == token,
                f"wrong survivor state or unexpected scene at {t}")
        if token:
            f = r.frames[t]
            require(not any(f.keys + f.samples) and f.dead == (2 if r.casualty else 0) and f.vehicle is None
                    and t not in r.hits, f"non-neutral, damaged or released #51 lock at {t}")
    expected = [(t, op, -1) for t in (5012, reset) if t for op in SETTERS]
    require(h["setters"] == expected, f"unmatched or unordered setters: {h['setters']}")
    require(not change or entry < change and (not reset or change <= reset <= change+2),
            "wrong 24->6 or reset window")
    require(not ready or reset and reset <= ready, "premature 6->8")
    subtractions, requests = [], []
    for (t, uid), ops in r.ops.items():
        for _, op, value in ops:
            if uid == 20 and op in SUBS:
                subtractions.append((t, op, value))
            if op in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"):
                requests.append((t, uid, op, value))
    require(requests == ([(r.last, 61, "eProc_ChangeMap", -1)] if r.visit["boundary"] and not death else []),
            "unexpected map request")
    require(subtractions == [(t, SUBS[0] if t in r.returns else SUBS[1], -1) for t in r.hits],
            "unpaired subtraction")
    require(all(t in r.hits for t, rows in r.contacts.items() if any(x[0] == "SHELL" for x in rows)),
            "unpaired shell impact")
    for t, (life, before, after, amount, killed, owner) in r.hits.items():
        require(life == r.life and before > after >= 0 and amount == before-after and
                killed == int(after == 0), f"wrong combat life or loss at {t}")
        if t in r.returns:
            continue
        require(ready and t > ready and t > reset+1, f"damage during handoff at {t}")
        arena_subget(t, r.hits[t], r.contacts[t], r.ops[t, 20], r.edges.get(t, ()), r.living[t])
    if reset:
        require(reset < r.last, f"missing post-reset projection at {reset+1}")
    scales = []
    for row in lines(r.folder/"scaling.log"):
        p = row.split()
        require(len(p) == 14 and p[:2] == ["SCALE", live.LEVEL] and 1 <= int(p[2]) <= r.last,
                "malformed or foreign SCALE")
        if int(p[3]) == 20:
            scales.append(row)
    require(scales == [f"SCALE Rhop_10 {t+1} 20 Rhop SUN_Rhop_MK1 4 24 {hp} 24 {scaled} 60 0 0"
                       for t, hp, scaled in ((5012, 24, 60), (reset, 18, 45)) if t],
            f"missing or unexpected shell scaling: {scales}")


def body_check(t, b, phases, world):
    require(b.matches == b.same == 1 and b.root in (1, 2) and (b.depth, b.parent) == (1, 0)
            and (b.family, b.model, b.ni, b.nr) == PROFILE[b.id] and 0 <= b.flags <= 255
            and not b.flags & 16
            and 0 <= b.hp <= 255 and 0 <= b.maximum <= 255 and b.custom >= 0 and b.init >= 0,
            f"unresolved, nested or replaced BODY #{b.id} at {t}: {b}")
    require(b.init == (3 if b.id == 51 else 2) and
             (not b.flags & 1 if b.id == 20 else (b.life, b.tracked, b.hp, b.maximum) == (0, -1, 0, 0)),
            f"bad policy/flags/tracker on #{b.id} at {t}")
    for axis, value, count in ((0, b.intel, b.ni), (1, b.reflex, b.nr)):
        require((1 <= value <= count if count else value == 0) and
                phases.setdefault((b.id, axis), value) == value,
                f"BODY #{b.id} phase disagrees with EDGE at {t}")
    if b.id in world:
        require(world[b.id] == (b.flags, b.hp, b.maximum), f"WORLD/BODY #{b.id} mismatch at {t}")


def event_check(t, e, phases):
    require(e.target in PROFILE and e.same == 1 and e.source == int(e.caller in PROFILE) and
            0 <= e.caller <= 65536 and 0 <= e.rule <= 255 and -1 <= e.cursor <= 65535 and
            -1 <= e.before <= 255 and all(0 <= v <= 255 for v in (e.after, e.hp, e.maximum)) and
            not e.after & 16 and (e.signal == -1 or e.caller == 51 or
                not e.hp and phases.get((20, 0)) == 12 and phases.get((55, 0)) == 4 and
                (e.caller, e.target, e.op, e.intel, e.rule, e.cursor, e.signal) ==
                (55, 20, "DEACTIVATE", 4, 3, 891, 1501)),
            f"invalid EVENT identity or fields at {t}: {e}")
    if e.op in ENGINE:
        require(e.caller == 0 and (e.arg == 0 or e.op in ("INIT", "KILLED", "RETIRED")),
                f"wrong engine EVENT at {t}: {e}")
    if not e.source:
        require((e.rule, e.intel, e.reflex, e.cursor) == (0, 0, 0, -1),
                f"unbound event source at {t}")
    else:
        for axis, value in enumerate((e.intel, e.reflex)):
            count = PROFILE[e.caller][2+axis]
            require((1 <= value <= count if count else value == 0) and
                    phases.setdefault((e.caller, axis), value) == value,
                    f"wrong EVENT caller phase at {t}: {e}")
    if e.target == 20:
        require(e.op not in ("INIT", "KILL_CALL", "KILLED", "RETIRED") and not e.after & 1,
                f"shell {e.op} or death flag at {t}, HP={e.hp}")
    if e.op == "CHANGE_CALL":
        require(e.arg == 69 and e.target == e.caller, f"wrong change dispatch at {t}")


def check_plan(r, t, c, advances):
    """Reconcile raw OSRI1 D83/D96/D110 with #51 I4r3, before the finish test."""
    # Fix 20069..20090 end in /e110:. 20091 ends in /e104:, before
    # the alternate entry 20092. No jumps on this installed playback path.
    pending = advances[-1] if advances and "settled" not in advances[-1] else None
    require((c.signal == 110) == (c.finish == 2) and (c.signal != 104 or c.finish == 1),
            f"wrong #51 D96/D110 at {t}: {c}")
    if not pending and c.finish != 2:
        require(c.index == len(advances), f"unexplained #51 D83 at {t}: {c}")
        return
    ops = [(op, v) for rule, op, v in r.ops.get((t, 51), ()) if rule == 3]
    if not pending:
        # n316..326 set D110=2 and D50=1; n918..930 break, but don't finish.
        require(c.index == len(advances) < 22 and ("eFunc_TextAffiche", -1) in ops and
                ops[-3:] == [("eCond_Different", 1), ("eKeyWord_Break", -1), ("eCond_Equal", 0)],
                f"unbound C2 plan advance at {t}: {c}")
        advances.append(dict(first=t, last=t, index=c.index, signal=c.signal, d110=c.finish))
    elif "increment" in pending:
        require(c.finish == 0 and c.index == pending["index"]+1 and ("eFunc_TextAffiche", -1) in ops,
                f"unsettled C2 plan advance at {t}: {c}")
        pending["settled"] = t
    else:
        require(c.finish == 2, f"lost C2 plan advance at {t}: {c}")
        if pending["index"] == 19 and "ack" not in pending:
            # Only 20088 has /e102:/e110:. D91 gates D50 on a bit-29 reply.
            require(c.index == 19 and ops[:3] == [("eCond_IsValidObject", 1),
                    ("eCond_IsCustomBitSet", 1), ("eProc_ChangeOneCustomBit", -1)],
                    f"unbound C2 acknowledgement at {t}")
            pending["ack"] = t
        else:
            # n941..965 clear D50 and increment D83. D110 is reset only
            # when the text loop runs again, not on this increment frame.
            require(c.index == pending["index"]+1 and ops in (
                    [("eCond_Alw_IsMine", 1), ("eProc_KillPerso", -1), ("eCond_Lesser", 1)],
                    [("eCond_Alw_IsMine", 0), ("eCond_Lesser", 1)]),
                    f"wrong C2 plan increment at {t}: {c}")
            pending["increment"] = t
        pending["last"] = t


class Intermission:
    """Check actions in dispatch order, then inspect the settled frame."""

    def __init__(self, r, history, out):
        self.r, self.history, self.out = r, history, out
        self.phases = {}
        self.marks = out["events"] = {}
        self.off = None
        self.previous = None
        self.sector = None
        self.hp, self.maximum, self.count = 10, 0, 0
        self.falls = out["falls"] = []
        self.third = max(r.returns)
        out.update(membership=[], dialogue_pages=[], losses=[], hierarchy=[], sector_gaps=[])

    def mark(self, name, t, after=None):
        require(name not in self.marks and (not after or after in self.marks),
                f"duplicate/out-of-order {name} at {t}" + (f", need {after}" if after else ""))
        self.marks[name] = t

    def edge(self, t, e):
        key = e.id, e.reflex
        require(self.phases.get(key, e.old) == e.old, f"discontinuous EDGE at {t}: {e}")
        self.phases[key] = e.new
        if e.id == 20 and e.reflex:
            require(not self.off, f"shell reflex changed while off at {t}")
            if t == self.third and e.new == 3:
                self.mark("third_R3", t, "third_loss")
        elif e.id == 20:
            if e.new == 24:
                require(self.marks.get("phase24_call") == t, f"missing I24 dispatch at {t}")
                self.mark("phase24", t, "phase24_call")
            elif e.old == 24 or e.new == 6:
                require((e.old, e.new) == (24, 6) and self.marks.get("handoff_call") == t,
                        f"wrong phase-24 exit at {t}")
                self.mark("handoff", t, "handoff_call")
            elif e.old == 6:
                require(e.new == 8 and (2, "eProc_ChangeMyComportAndMyReflex", -1)
                        in self.r.ops[t, 20], f"wrong phase-6 exit at {t}")
                self.mark("ready", t, "reset_max")
            elif e.new in (8, 9, 15, 12):
                require("ready" in self.marks, f"premature arena two at {t}")
                if e.new == 12:
                    require(t in self.r.hits and self.r.hits[t][4] and not self.hp,
                            f"unpaired phase 12 at {t}")
        elif e.id == 51:
            route = {(1, 6): ("start", "controller_on"), (6, 4): ("play", "speaker_on"),
                     (4, 2): ("end", "finish_call")}
            require((e.old, e.new) in route, f"skip or unexpected #51 route at {t}: {e}")
            name, after = route[e.old, e.new]
            self.mark(name, t, after)
        elif e.id == 18:
            require(t == 1 and (e.old, e.new) == (1, 2), f"unexpected #18 gate edge at {t}")
            self.mark("gate_R2", t)
        elif e.id == 49 and (e.old, e.new) == (1, 2):
            if "speaker_off" in self.marks:
                # The last R1 cleanup continues dispatching I1 after P85.
                # It is not a second invocation of the dialogue.
                require(self.marks["speaker_off"] == self.marks.get("end") == t,
                        f"late #49 cleanup at {t}")
                self.mark("speaker_reset", t, "speaker_off")
            else:
                self.mark("dialogue", t, "speaker_on")
        elif e.id == 49 and (e.old, e.new) == (2, 3):
            require("dialogue" in self.marks and "end" not in self.marks, f"late dialogue at {t}")
            self.marks.setdefault("first_page", t)
        elif e.id == 49:
            require((e.old, e.new) == (3, 2) and "end" not in self.marks or
                    (e.old, e.new) == (2, 1) and self.marks.get("end") == t,
                    f"unexpected #49 edge at {t}")

    def normal_end(self, t, rows, speaker, controller, c):
        """Bind the final 104 arm and the whole same-dispatch #49 shutdown."""
        ops = [(op, v) for rule, op, v in self.r.ops[t, 51] if rule == 3]
        require((c.signal, c.finish, c.page, c.wait, c.dialog) == (104, 1, 0, 0, 0) and
                ("eFunc_TextAffiche", -1) in ops and ops[-6:] == [
                    ("eCond_Different", 1), ("eKeyWord_Break", -1), ("eCond_Equal", 1),
                    ("eProc_ChangeOneCustomBit", -1), ("eProc_SetActionReturn", -1),
                    ("eProc_ChangeMyComport", -1)], f"missing normal 104 finish at {t}")
        flags = speaker.flags
        active = flags | 6
        require(flags in (8, 40) and controller.flags == active and rows == [
            Event("CHANGE_CALL", 51, 51, 3, -1, active, 0, 0, 1, 1, 4, 0, 940, 104, 69),
            Edge(51, 0, 4, 2, 9, 1),
            Event("MAX", 49, 49, 1, -1, active, 0, 0, 1, 1, 2, 1, 40, -1, 0),
            Event("CHANGE_CALL", 49, 49, 1, -1, active, 0, 0, 1, 1, 2, 1, 45, -1, 69),
            Edge(49, 0, 2, 1, 3, 1),
            Event("FORCED_OFF", 0, 49, 0, active, flags, 0, 0, 0, 1, 0, 0, -1, -1, 0),
            Event("DEACTIVATE", 49, 49, 1, active, flags, 0, 0, 1, 1, 1, 1, 47, -1, 0),
            Event("MAX", 49, 49, 1, -1, flags, 0, 0, 1, 1, 1, 1, 21, -1, 0),
            Event("CHANGE_CALL", 49, 49, 1, -1, flags, 0, 0, 1, 1, 1, 1, 26, -1, 69),
            Edge(49, 0, 1, 2, 3, 1)], f"unpaired #49 cleanup at {t}")
        require([(rule, op, v) for rule, op, v in self.r.ops[t, 49]
                 if op in (SETTERS[1], "eProc_ChangeMyComport", "eProc_DesactivateObject")] ==
                [(1, op, -1) for op in (SETTERS[1], "eProc_ChangeMyComport", "eProc_DesactivateObject",
                                        SETTERS[1], "eProc_ChangeMyComport")],
                f"missing #49 cleanup dispatch at {t}")

    def controller(self, t, e):
        op = e.op, e.caller, e.target
        if op == ("CHANGE_CALL", 20, 20) and e.intel == 24:
            require((e.rule, e.cursor) == (1, 21) and
                    (1, "eProc_ChangeMyComport", -1) in self.r.ops[t, 20], f"wrong I6 dispatch at {t}")
            self.mark("handoff_call", t, "reactivate")
        elif op == ("CHANGE_CALL", 20, 20) and t == self.history["phase24"]:
            phase = self.r.returns[self.third].phase
            rule, cursor = RETURN_SITE[phase]
            require((e.intel, e.rule, e.cursor) == (phase, rule, cursor+16),
                    f"wrong third-return I24 dispatch at {t}")
            self.mark("phase24_call", t, "third_R3")
        elif op == ("WAIT", 20, 20) and e.intel == 24:
            require((e.rule, e.cursor, e.arg) == (1, 19, 100) and
                    (1, "eMetaAction_FrozenWait", -1) in self.r.ops[t, 20],
                    f"wrong I24 wait at {t}")
            self.mark("wait", t, "phase24")
        elif op == ("ACTIVATE", 18, 51):
            require("gate_R2" in self.marks and (e.reflex, e.rule, e.cursor, e.arg) == (2, 1, 5, 1)
                    and e.after & 7 == 6, f"wrong gate activation at {t}")
            self.mark("controller_on", t, "wait")
        elif op == ("ACTIVATE", 51, 49):
            require((e.intel, e.rule, e.cursor, e.arg) == (6, 1, 54, 1) and e.after & 7 == 6 and
                    (1, "eProc_ActivateObject", -1) in self.r.ops[t, 51], f"wrong #49 start at {t}")
            self.mark("speaker_on", t, "start")
        elif op == ("CHANGE_CALL", 51, 51) and e.intel == 4:
            require((e.rule, e.cursor, e.signal) == (3, 940, 104) and
                    (3, "eProc_ChangeMyComport", -1) in self.r.ops[t, 51],
                    f"missing normal 104 finish at {t}")
            self.mark("finish_call", t, "deactivate")
        elif op == ("DEACTIVATE", 49, 49):
            require(e.arg == 0 and not e.after & 7 and
                    (e.rule, "eProc_DesactivateObject", -1) in self.r.ops[t, 49],
                    f"wrong #49 cleanup at {t}")
            self.mark("speaker_off", t, "first_page")
        elif op == ("WAIT", 51, 51):
            require((e.intel, e.rule, e.signal, e.cursor, e.arg) in
                    ((2, 1, 104, 46, 30), (2, 1, 104, 50, 10)) and
                    (1, "eMetaAction_FrozenWait", -1) in self.r.ops[t, 51],
                    f"wrong controller wait at {t}")
            self.mark("wait30" if e.arg == 30 else "wait10", t,
                      "speaker_reset" if e.arg == 30 else "wait30")
        elif op == ("WAIT", 20, 20) and e.intel == 6:
            require((e.rule, e.cursor, e.arg) == (1, 75, 2) and
                    (1, "eMetaAction_FrozenWait", -1) in self.r.ops[t, 20],
                    f"wrong I6 wait at {t}")
            self.mark("reset_wait", t, "reset_max")
        elif e.target == 51 and e.op in ("KILL_CALL", "KILLED"):
            if e.op == "KILL_CALL":
                require((e.caller, e.intel, e.rule, e.cursor, e.signal, e.arg) == (51, 2, 6, 22, 104, 139) and
                        self.marks.get("reactivate") == t and
                        (6, "eProc_KillPerso", -1) in self.r.ops[t, 51],
                        f"wrong controller kill call at {t}")
                self.mark("controller_kill", t, "reactivate")
            else:
                require(e.before in (14, 46) and e.after == e.before-3 and
                        (e.hp, e.maximum, e.arg) == (0, 0, 3) and
                        self.marks.get("controller_kill") == t,
                        f"unmatched controller kill at {t}")
                self.mark("controller_killed", t, "controller_kill")
        elif e.target in (18, 49, 51) and e.op in ("KILL_CALL", "KILLED", "INIT", "RETIRED"):
            raise ValueError(f"unexpected {e.op} #{e.target} at {t}")
        elif e.target in (49, 51) and e.op in ("ACTIVATE", "DEACTIVATE"):
            raise ValueError(f"unexpected {e.op} #{e.target} at {t}")

    def toggle(self, t, e, forced):
        on = e.op == "ACTIVATE"
        require(forced and forced.op == ("FORCED_ON" if on else "FORCED_OFF") and
                forced.before == e.before and
                (forced.after, forced.hp, forced.maximum) == (e.after, 54, 60) and
                (e.caller, e.rule, e.intel, e.cursor, e.arg) == (51, 3, 2 if on else 4,
                                                               6 if on else 891, int(on)) and
                (3, "eProc_ActivateObject" if on else "eProc_DesactivateObject", -1)
                in self.r.ops[t, 51] and self.phases[20, 0] == 24 and
                e.before == self.previous.flags and e.before & 7 == (0 if on else 6) and
                e.after == e.before ^ 6 and e.signal == (104 if on else 1501),
                f"unbound #51 {e.op} at {t}: {e}")
        if on:
            require(self.off and self.off < t, f"missing inactive interval before {t}")
            self.mark("reactivate", t, "speaker_reset")
            self.out["off_ticks"] = t-self.off
            self.off = None
        else:
            self.mark("deactivate", t, "play")
            self.off = t
        self.out[e.op.lower()] = e._asdict()

    def mutation(self, t, e):
        require(e.caller == 20 and e.before == -1 and e.after & 7 == 6 and not self.off,
                f"unbound #{e.target} {e.op} at {t}")
        if e.op in ("SET", "MAX"):
            reset = t != 5012
            require(t == (self.history["reset_candidate"] if reset else 5012) and
                    e.intel == (6 if reset else 20) and e.rule == 1 and
                    e.cursor == (36 if reset else 18) + 3*(e.op == "MAX"), f"unexpected setter at {t}")
            prefix = "reset" if reset else "initial"
            if e.op == "SET":
                self.mark(prefix+"_set", t, "handoff" if reset else None)
                self.hp = 18 if reset else 24
                require(e.arg == self.hp, f"wrong SET operand at {t}")
            else:
                self.mark(prefix+"_max", t, prefix+"_set")
                self.maximum = 24
                require(e.arg == 24, f"wrong MAX operand at {t}")
        else:
            hit = self.r.hits.get(t)
            require(hit and hit[1] == self.hp, f"unmatched {e.op} at {t}")
            if e.op == "SUB":
                require(t in self.r.returns and e.intel == self.r.returns[t].phase and e.arg == 2 and
                        (e.rule, e.cursor) == RETURN_SITE[e.intel] and
                        (e.rule, SUBS[0], -1) in self.r.ops[t, 20],
                        f"unmatched first-arena subtraction at {t}")
            else:
                require("ready" in self.marks, f"early SUBGET at {t}")
                arena_subget(t, hit, self.r.contacts[t], self.r.ops[t, 20],
                             self.r.edges.get(t, ()), self.r.living[t], e)
            self.hp = hit[2]

    def actions(self, t, rows):
        require([e for e in rows if isinstance(e, Edge)] == self.r.edges.get(t, []),
                f"OSRI1 EDGE/trace mismatch at {t}")
        if t >= 5012:
            for uid in (49, 51):
                edges = [e for e in rows if isinstance(e, Edge) and e.id == uid]
                calls = [e for e in rows if isinstance(e, Event) and e.target == uid and
                         e.op == "CHANGE_CALL"]
                watch = [(rule, v) for rule, op, v in self.r.ops.get((t, uid), ())
                         if op == "eProc_ChangeMyComport"]
                require(len(calls) == len(edges) and watch == [(e.rule, -1) for e in calls],
                        f"unpaired #{uid} change at {t}")
                for e, edge in zip(calls, edges):
                    rule, cursors = CHANGE_SITE.get((uid, edge.old, edge.new), (None, ()))
                    require(e.rule == rule and e.cursor in cursors and e.intel == edge.old and
                            e.before == -1, f"wrong #{uid} change dispatch at {t}")
        pending, forced, observed = False, None, False
        for i, e in enumerate(rows):
            if pending and t not in self.r.returns:
                require(isinstance(e, Loss), f"interrupted SUBGET at {t}")
            if isinstance(e, Edge):
                self.edge(t, e)
            elif isinstance(e, Loss):
                require(pending and e.same == 1 and self.r.hits.get(t) == e[:6] and
                        e.cause == (2 if e.owner else 0), f"unmatched LOSS at {t}: {e}")
                self.out["losses"].append(dict(frame=t, **e._asdict()))
                pending, observed = False, True
                if t in self.r.returns:
                    self.count += 1
                    if self.count == 3:
                        self.mark("third_loss", t)
            else:
                event_check(t, e, self.phases)
                if t < 5012:
                    require(e.target != 20 or e.op not in ("SUB", "SUBGET", "SET", "MAX"),
                            f"premature shell mutation at {t}")
                    continue
                if e.op in ("FORCED_ON", "FORCED_OFF"):
                    call = rows[i+1] if i+1 < len(rows) else None
                    require(isinstance(call, Event) and call.op == (
                            "ACTIVATE" if e.op == "FORCED_ON" else "DEACTIVATE") and
                            call.target == e.target and call[4:8] == e[4:8],
                            f"unbound forced operation at {t}")
                if e.op in ("ACTIVATE", "DEACTIVATE") and e.target != 20:
                    require(i and isinstance(rows[i-1], Event) and
                            rows[i-1].op in ("FORCED_ON", "FORCED_OFF"),
                            f"missing forced operation on #{e.target} at {t}")
                self.controller(t, e)
                if e.target != 20:
                    continue
                if e.op in ("FORCED_ON", "FORCED_OFF"):
                    require(not forced, f"duplicate forced operation at {t}")
                    forced = e
                elif e.op in ("ACTIVATE", "DEACTIVATE"):
                    self.toggle(t, e, forced)
                    forced = None
                elif e.op in ("CLEAR", "SECTOR_OFF", "DESINIT", "INSERT"):
                    if self.off:
                        require(e.op in ("CLEAR", "SECTOR_OFF") and self.previous.root == 1 and
                                e.before == e.after == self.out["deactivate"]["after"],
                                f"unexpected off-interval {e.op} at {t}")
                    if "phase24" in self.marks and "ready" not in self.marks:
                        self.out["hierarchy"].append(dict(frame=t, op=e.op, before=e.before, after=e.after))
                elif e.op in ("SET", "MAX", "SUB", "SUBGET"):
                    self.mutation(t, e)
                    pending = e.op in ("SUB", "SUBGET")
                require((e.hp, e.maximum) == (self.hp, self.maximum),
                        f"unexpected EVENT pool at {t}: {e}")
        require(not pending and not forced and observed == (t in self.r.hits),
                f"incomplete operation or missing LOSS at {t}")

    def sector_gap(self, t, rows, speaker, controller):
        """Only the paired SECTOR_OFF -> INSERT round trip seen during I4."""
        moves = [e for e in rows if isinstance(e, Event) and e.target in (49, 51)]
        if not self.sector and not any(e.op == "SECTOR_OFF" for e in moves):
            return False
        leaving = self.sector is None
        op, before, after, root = ("SECTOR_OFF", 46, 42, 2) if leaving else ("INSERT", 42, 46, 1)
        require(self.off and controller.intel == 4 and "speaker_off" not in self.marks and
                len(moves) == 2 and {e.target for e in moves} == {49, 51} and
                all((e.op, e.before, e.after) == (op, before, after) for e in moves) and
                all((b.root, b.flags) == (root, after) for b in (speaker, controller)),
                f"unpaired #49/#51 sector {op} at {t}")
        if leaving:
            self.sector = t
        else:
            require(t == self.sector+1, f"late #49/#51 sector INSERT at {t}")
            self.out["sector_gaps"].append(dict(off=self.sector, insert=t))
            self.sector = None
        return leaving

    def fall_counter(self, t, shell):
        """#20 R1r3 n100..106: D34 += 1, GetTime, blocking ExecuteAction.

        This is a native hand-state response, not a charge owner or HP debit.
        Require the actual dispatch and delayed P71, not just a changed D34.
        """
        edge = [e for e in self.r.edges.get(t, ()) if e.id == 20]
        # R1 rules 1 and 2 can still run before the resumed rule 3.
        ops = [a for a in self.r.ops.get((t, 20), ()) if a[0] == 3]
        wait = (3, "eMetaAction_ExecuteAction", -1)
        bit = (3, "eCond_IsCustomBitSet", 1)
        both = ops[6:9] == [bit, bit, (3, "eCond_Et", 1)]
        if self.falls and "transition" not in self.falls[-1]:
            fall = self.falls[-1]
            if edge:
                require(edge == [Edge(20, 0, fall["from_intel"], 9, 25, 1),
                                 Edge(20, 1, 1, 2, 4, 1)] and
                        ops == [wait] + [(3, op, -1) for op in (
                            "eProc_SendSoundRequest", "eProc_ChangeAction",
                            "eProc_SetMechanicGravityFactor", "eProc_ImposeSpeed",
                            "eProc_SetActionReturn", "eProc_ChangeMyComportAndMyReflex")],
                        f"unpaired #20 D34 fall transition at {t}")
                fall["transition"] = t
            else:
                require(ops == [wait], f"interrupted #20 D34 fall wait at {t}")
        elif shell.reflex == 1 and shell.intel in (8, 21, 22) and (both or wait in ops):
            # Require both positive tests in order, and the same dispatch's
            # GetTime/ExecuteAction. Do not infer either hand's hit source.
            expected = [(3, op, -1) for op in (
                "eProc_FixePositionPerso", "eFunc_GetModuleAbsolutePosition",
                "eFunc_VecteurLocalToGlobal")]*2 + [bit, bit, (3, "eCond_Et", 1)]
            def conditional_change(test):
                i = len(expected)
                if i < len(ops) and ops[i] == (3, test, 1):
                    expected.extend(((3, test, 1), (3, "eProc_ChangeOneCustomBit", -1)))
                else:
                    expected.append((3, test, 0))

            conditional_change("eCond_IsCustomBitSet")
            expected.append((3, "eProc_SendSoundRequest", -1))
            conditional_change("eCond_IsCustomBitSet")
            expected.append((3, "eFunc_GenerateObject", -1))
            conditional_change("eCond_IsValidObject")
            expected.extend(((3, "eFunc_GetTime", -1), wait))
            require(not edge and ops == expected,
                    f"unpaired #20 D34 fall start at {t}")
            self.falls.append(dict(start=t, from_intel=shell.intel))
        else:
            require(not any(not e.reflex and e.new == 9 for e in edge),
                    f"missing #20 D34 fall before I9 at {t}")
        return len(self.falls)

    def sample(self, t, rows, frame, shell, speaker, controller, c):
        r = self.r
        movie = self.history.get("movie")
        token = movie_token(movie, t)
        intro = 3 <= t < 5007
        require(frame == Frame(t, 1 if intro else token, 50 if intro else 51 if token else 0, 0, 1)
                and frame.scene == r.scenes[t],
                f"OSRI1 global WORLD, scene, movie, skip or scan mismatch at {t}: {frame}")
        if movie and t == movie["play"]:
            require(controller.custom & (1 << 27) and controller.intel == 4 and
                    controller.flags & 7 == 6 and controller.root == 1 and
                    (shell.intel, shell.reflex, c.hits) == (24, 2, 3),
                    f"unarmed #51 self bit or wrong cast at {t}")
        reset = self.history["reset_candidate"]
        if t == 5013 or reset and t == reset+1:
            require(("initial_max" if t == 5013 else "reset_max") in self.marks,
                    f"missing native setters before scale at {t}")
            self.hp, self.maximum = (60 if t == 5013 else 45), 60
        self.actions(t, rows)
        for b in (shell, speaker, controller):
            body_check(t, b, self.phases, r.world[frame.tick])
        require((shell.hp, shell.maximum) == (self.hp, self.maximum),
                f"unexplained raw shell pool at {t}: {shell.hp}/{shell.maximum}")
        if t >= 5012:
            active = not self.off
            require(shell.flags & 7 == (6 if active else 0) and (not active or shell.root == 1),
                    f"unexplained shell flags/root at {t}: {shell.flags}/{shell.root}")
            if t >= 5013:
                require((shell.life, shell.tracked) == (r.life, self.hp),
                        f"missing or inconsistent combat tracker at {t}: {shell.life}/{shell.tracked}")
            expected = self.count if "reset_set" not in self.marks else 0
            if "ready" in self.marks:
                expected = self.fall_counter(t, shell)
            require(c.hits == expected,
                    f"wrong #20 D34 at {t}: {c.hits}")
        if self.third <= t <= self.marks.get("reactivate", r.last):
            require((c.speaker, c.shell) == (1, 1) and c.gate in (0, 1) and
                    c.wait in (0, 1) and c.finish in (0, 1, 2) and 0 <= c.page <= 255 and
                    0 <= c.index <= 255 and c.signal != -1 and c.dialog != -1,
                    f"unresolved C2 state or links at {t}: {c}")
            require(c.gate == int("wait" not in self.marks), f"wrong #18 gate at {t}")
            require((c.finish == 1) == ("end" in self.marks), f"wrong #51 D110 finish at {t}")
        if c.finish == 2:
            require(self.off and controller.intel == 4 and c.signal == 110 and "end" not in self.marks,
                    f"unbound #51 D110 advance at {t}")
        if self.marks.get("end") == t:
            self.normal_end(t, rows, speaker, controller, c)
            self.ended = c
        elif "end" in self.marks:
            require(c == self.ended._replace(hits=c.hits), f"stale post-finish C2 at {t}")
        if self.marks.get("reactivate") == t:
            require(self.marks.get("controller_killed") == t and
                    (shell.intel, shell.reflex, shell.flags) == (24, 2, self.out["activate"]["after"]) and
                    isinstance(rows[-1], Event) and rows[-1].op == "KILLED" and
                    rows[-1].after == controller.flags and
                    rows[-2] == Event("KILL_CALL", 51, 51, 6, -1, rows[-1].before, 0, 0, 1, 1,
                                      2, 0, 22, 104, 139), f"unpaired controller shutdown at {t}")
        away = self.sector_gap(t, rows, speaker, controller) if self.off or self.sector else False
        if self.off:
            require(self.off == t or not r.ops.get((t, 20)), f"shell AI while off at {t}")
            moves = [e for e in rows if isinstance(e, Event) and e.target == 20 and
                     e.op in ("CLEAR", "SECTOR_OFF")]
            require(len(moves) == shell.root-self.previous.root,
                    f"unexplained shell hierarchy change at {t}")
            require(shell.flags == self.out["deactivate"]["after"] and
                    (shell.intel, shell.reflex) == (24, 2) and
                    (away or controller.flags & 7 == 6 and controller.root == 1)
                    and controller.intel in (4, 2) and (self.off != t or c.index == 0),
                    f"wrong C2 playback at {t}: {c}")
            span(self.out["dialogue_pages"], t, page=c.page, index=c.index, wait=c.wait)
        if "speaker_on" in self.marks and "speaker_off" not in self.marks and not away:
            require(speaker.root == 1 and speaker.flags & 7 == 6, f"inactive #49 during C2 at {t}")
        if "speaker_off" in self.marks:
            require(not speaker.flags & 7 and speaker.intel == 2 and
                    (self.marks["speaker_off"] == t or not r.ops.get((t, 49))),
                    f"unexpected #49 reactivation at {t}")
        if "controller_killed" in self.marks:
            require(controller.flags in (11, 43) and controller.intel == 2 and
                    (self.marks["controller_killed"] == t or not r.ops.get((t, 51))),
                    f"unexpected #51 revival at {t}")
        if self.marks.get("ready") == t:
            require((shell.intel, shell.reflex, shell.hp, shell.maximum) == (8, 1, 45, 60) and
                    Edge(20, 1, 2, 1, 4, 1) in rows,
                    f"missing I8/R1 projected pool at {t}")
        if "phase24" in self.marks and "ready" not in self.marks:
            span(self.out["membership"], t, root=shell.root, flags=shell.flags, hp=shell.hp,
                 maximum=shell.maximum, intel=shell.intel, reflex=shell.reflex, life=shell.life,
                 published=20 in r.world[t])
        self.previous = shell

    def finish(self):
        last = self.out["paired"] = self.r.last
        require(not self.falls or "transition" in self.falls[-1], "incomplete #20 D34 fall")
        if self.off:
            self.out["open_off_window"] = last-self.off+1
        require(not self.sector, f"missing #49/#51 sector INSERT after {self.sector}")
        for key in ("initial_max", "third_R3", "phase24", "wait", "controller_on", "start",
                    "speaker_on", "play", "dialogue", "deactivate", "first_page", "finish_call",
                    "end", "reactivate", "speaker_off", "speaker_reset", "controller_killed", "handoff",
                    "reset_max", "ready"):
            require(key in self.marks, f"missing native {key} through {last}")
        require(self.marks["finish_call"] == self.marks["end"] and
                self.marks["reset_max"] < self.marks["ready"], "unpaired finish or projection")

    def round_trip(self, advances):
        """Closed proof for the direct recording, including the end of I2."""
        m = self.marks
        require(len(advances) == 22 and all("settled" in a for a in advances) and
                advances[-1]["settled"] < m["end"], "incomplete 22-plan C2 playback")
        require(m["end"] < m.get("wait30", 0) < m.get("wait10", 0) < m["reactivate"] <
                m["handoff"] <= m["reset_set"] == m["reset_max"] == m.get("reset_wait") <
                m["ready"], "missing or out-of-order restoration waits/reset")
        require([(rule, op, v) for rule, op, v in self.r.ops[m["reactivate"], 51]
                 if op in ("eProc_ActivateObject", "eProc_KillPerso")] ==
                [(rule, "eProc_ActivateObject", -1) for rule in (3, 4, 5)] + [(6, "eProc_KillPerso", -1)],
                "wrong I2 activation/shutdown order")
        require(all((1, "eMetaAction_FrozenWait", -1) in self.r.ops.get((t, 51), ())
                    for t in range(m["wait30"], m["reactivate"]+1)), "incomplete I2 wait dispatch")
        require(all((1, op, -1) in self.r.ops[m["reset_set"], 20] for op in SETTERS),
                "wrong I6 reset dispatch")
        if hasattr(self.r, "ride"):
            require(any(t >= m["reactivate"] and not axis and new == 13
                        for t, axis, old, new in self.r.ride), "stale #24 boarding")
        if self.history.get("movie"):
            movie_cleanup(self.history["movie"], m, self.r.calls, self.r.ops)
            require(self.ended.index == 22, "missing final plan 22")


def inspect_native(r, path, result):
    """Keep raw milestones visible after a failed proof, never resume verification."""
    history, missing = result["observed"], result["missing"]
    check = None
    if not missing:
        result["native"] = {}
        check = Intermission(r, history, result["native"])
    records = history["osri1_shell_events"] = []
    advances = history["plan_advances"] = []
    last = 0
    with path.open("rb") as stream:
        for group in groups(stream):
            last, actions, frame, shell, speaker, controller, c = group
            require(last <= r.last and frame.tick == last, f"unpaired OSRI1 frame {last}: {frame}")
            for e in actions:
                if isinstance(e, Event) and e.target == 20 and last >= 5012 and e.op in (
                        "ACTIVATE", "DEACTIVATE", "KILL_CALL", "KILLED", "INIT", "RETIRED",
                        "SET", "MAX", "SUB", "SUBGET"):
                    records.append(dict(frame=last, **e._asdict()))
            if check:
                try:
                    if check.off or c.finish == 2 or c.signal == 110:
                        check_plan(r, last, c, advances)
                    check.sample(*group)
                    if "start" in check.marks:
                        for b in (shell, speaker, controller):
                            require((b.id in r.world[last]) == (b.root == 1),
                                    f"missing or stale WORLD #{b.id} at {last}")
                except ValueError as exc:
                    missing.append(str(exc))
                    check = None
    require(last == r.last, f"OSRI1 ends at {last}, WORLD at {r.last}")
    if check:
        check.finish()
        check.round_trip(advances)


def audit(folder, sidecar=None, *, shared_required=False):
    folder = Path(folder)
    # A tagged visit may never fall back to the archival, intermission-only
    # verdict. The ride verifier calls check_timeline and Intermission below.
    if shared_required or any(tagged_movie(v) or (v["boundary"] or {}).get("event") == "EXIT"
                              for v in parse_trace(live.one_file(folder, "*.trace").read_bytes())):
        from qa import razor_flight as flight
        return flight.audit(folder, sidecar, shared_required=True)
    r = recording(folder)
    h = timeline(r)
    result = dict(capture=folder.name, host_sha256=r.plan["host_sha256"], pilot=r.plan.get("pilot", 1),
                  shared_ticks=r.last, diagnostic=True, victory=False, campaign_completion=False,
                  observed=h, verified_returns=[], native=None, intermission_verified=False,
                  shared_verified=False, missing=[])
    missing = result["missing"]
    if sidecar is None:
        files = set(folder.glob("*intermission*.log")) | set(folder.glob("*.osri1"))
        require(len(files) <= 1, "ambiguous OSRI1 files; specify --sidecar")
        sidecar = next(iter(files), None)
    if sidecar is None:
        missing.append("no OSRI1: #51 caller, native #20 identity/pool through WORLD gaps "
                       "and reactivation unverified")
    try:
        result["verified_returns"] = rebounds(r, h)
        result["life"] = check_life(r, h)
        check_timeline(r, h, result["life"]["death"])
    except (ValueError, OSError) as exc:
        missing.append(str(exc))
    if sidecar is not None:
        try:
            inspect_native(r, Path(sidecar), result)
        except (ValueError, OSError) as exc:
            missing.append(str(exc))
    if not h["playback"]:
        missing.append("no #51 6->4 playback")
    elif not h["left_playback"]:
        missing.append(f"no #51 exit from I4 through {r.last}; total C2 duration unknown")
    events = result["native"]["events"] if result["native"] else {}
    if "deactivate" in events and "reactivate" not in events:
        missing.append("no verified #51 I2r3 reactivation of #20")
    if not h["handoff"]:
        missing.append("no #20 24->6")
    if not h["reset_candidate"]:
        missing.append("no #20 reset setter after 24->6")
    if not h["phase8"]:
        missing.append("no #20 6->8 second arena")
    result["intermission_verified"] = not missing
    return result


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("folders", type=Path, nargs="+")
    cli.add_argument("--sidecar", type=Path, help="explicit OSRI1 path for one capture")
    cli.add_argument("--shared-required", action="store_true", help="Require #51 and verified flight")
    args = cli.parse_args(argv)
    if args.sidecar and len(args.folders) != 1:
        cli.error("--sidecar requires one recording")
    failed = False
    for folder in args.folders:
        try:
            result = audit(folder, args.sidecar, shared_required=args.shared_required)
            print(json.dumps(result, indent=2))
            failed |= not result["intermission_verified"]
        except (OSError, ValueError, KeyError, IndexError, TypeError) as exc:
            print(f"{folder.name}: NOT VERIFIED: {exc}", file=sys.stderr)
            failed = True
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
