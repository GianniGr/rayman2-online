"""Direct four-peer Mine_10 flight diagnostic. Only --record starts a host.

python -B -m qa.mine_docks --record --ticks 18000
python -B -m qa.mine_docks --audit buildlogs/evidence/diagnostic-mine-...

Replay the boarding challenge, fly the ship and wait for native Poloc_40.
A short run reports observations but fails. No campaign or mask credit.
"""
import argparse
from collections import deque
import json
import math
from pathlib import Path
import re
import shutil
from unittest.mock import patch

from net.campaign import validated_entry
from net.protocol import frame_key
from qa import mask_handoff, mask_profiles, mine_board as board
from qa.ending_handoff import DIAGNOSTIC, FORBIDDEN, RULES, committed, digest, inventory, require, transfer
from qa.learn30_route import ai_watch
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows
from qa.ski_ride import FIRE, HEADING, LEFT, RIGHT


MAP, TARGET = board.MAP, "Poloc_40"
DOCKS = {23: (44.78, -310.31, 30.92), 27: (698.93, -16.12, 8.34),
         26: (251.77, 559.41, 1.55), 25: (-41.78, 202.92, 18.57)}
FINISH = (-153.80, 67.98, 40.96)
BASTIONS = ((282.28, -68), (1.59, 154.04), (455.32, 492.29), (733.38, 81.76))
IDS = {**board.IDS, **dict.fromkeys(DOCKS, (16, 22)), 41: (20, 28), 42: (23, 31), 46: (21, 29)}
# Eight is the interpreter limit. EDGE already covers the docks and #41.
WATCH = ai_watch(19, 37, 38, 39, 42, 44, 46, 49)
ARRIVAL_WATCH = ai_watch(12, 13, 14)
BIT, CHANGE = "eProc_ChangeOneCustomBit", "eProc_ChangeMyComport"
WRITE, REQUEST = "eProc_SetBooleanInArray", "eProc_ChangeMap"
READ = "eProc_ReadAnalogJoystick"


def berth(uid):
    x, y, z = DOCKS[uid]
    return x, y, z-10


def steer(vehicle, destination):
    """Local -Y is forward. Aim above the dock; capture uses XY only."""
    x, y, z = map(float, vehicle[7:10])
    dx, dy, dz = (a-b for a, b in zip(destination, (x, y, z)))
    u, v, w = (-int(n) for n in vehicle[13:16])
    yaw = math.atan2(u*dy-v*dx, u*dx+v*dy)
    pitch = math.atan2(dz, max(35, math.hypot(dx, dy))) - math.atan2(w, math.hypot(u, v))
    # A small dead band for in-flight INPUTTs and keyboard inertia.
    turn = LEFT if yaw > .065 else RIGHT if yaw < -.065 else 0
    lift = 2 if pitch > .035 else 1 if pitch < -.035 else 0
    fire = FIRE if any(math.dist((x, y), b) < 150 for b in BASTIONS) else 0
    return turn | lift | fire


class Pilot(board.Pilot):
    """Only socket data. A berth dwell changes the aim, never the audit count."""
    def __init__(self, stage="control"):
        super().__init__(stage)
        self.dwells = {}
        self.waiting = None
        self.outro = None

    def step(self, t, f):
        key = super().step(t, f)
        if not self.pulse or t < self.pulse+120 or self.stop:
            return key
        if f["SCENE"] != ["0"]:
            self.outro = self.outro or t
        v = f.get("VEHICLE", [])
        if self.outro or v[:7] != board.SHIP+["1", "1", "14"] or int(v[17]) <= 0:
            return 0
        p = tuple(map(float, v[7:10]))
        for uid, target in DOCKS.items():
            if uid in self.dwells or math.dist(p[:2], target[:2]) >= 35:
                continue
            if math.dist(p, berth(uid)) < 3:
                self.waiting = self.waiting or t
                if t-self.waiting >= 18:
                    self.dwells[uid] = t
                    self.waiting = None
            else:
                self.waiting = None
            return 0
        self.waiting = None
        # Remain neutral through the native rescue wait. The ship resumes
        # forward motion by itself, even before the next arrow is pressed.
        if self.dwells and math.dist(p, berth(next(reversed(self.dwells)))) < 5:
            return 0
        if len(self.dwells) == 4:
            return 0 if math.dist(p, FINISH) < 32 else steer(v, FINISH)
        x, y, _ = next(point for uid, point in DOCKS.items() if uid not in self.dwells)
        return steer(v, (x, y, 39))


def layout():
    base = mask_profiles.levels()
    data = mask_profiles.image(base, MAP)
    # Retail I4r1: ++d11, change action, set return, change behavior.
    mask_profiles.nodes(data, 0x125d67+17*8, (2, 9), (11, 11), (4, 117))
    mask_profiles.nodes(data, 0x125ae3+5*8, (1, 4), (11, 11), (12, 4), (0, 8), (4, 200))
    mask_profiles.nodes(data, 0x1410c7+9*8, (1, 4), (2, 12), (23, 0x7e545bc),
                        (11, 11), (12, 4), (0, 8), (4, 174), (12, 28), (12, 1), (4, 139))
    mask_profiles.scene_script(mask_profiles.image(base, TARGET), mask_profiles.MASKS[-1])


def record(ticks, delay):
    """Reuse the isolated recorder, its four subscribers, ballot and finally seal."""
    layout()
    session, next_map, engine_trace = board.session, board.host.next_map, board.host.engine_trace

    async def capture(work, folder, plan):
        plan.update(version=2, mission="docks", target=TARGET, arrival_watch=ARRIVAL_WATCH,
                    target_sna=mask_profiles.DIGESTS[TARGET])

        def departure(root, route, permission=None):
            # next_map and Checkpoints.change_map consume the originals.
            before = folder/"before"
            before.mkdir()
            for name in ("campaign.json", "campaign.json.recovery"):
                shutil.copyfile(folder/name, before/name)
            for name in ("exit-proof.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit"):
                if (root/name).is_file():
                    shutil.copyfile(root/name, folder/name)
            return next_map(root, route, permission)

        def watch(env, root, level, rules, traces):
            if level.lower() == TARGET.lower():
                env["OSO_AI_WATCH"] = ARRIVAL_WATCH
            return engine_trace(env, root, level, rules, traces)

        with patch.object(board.host, "next_map", departure), patch.object(board.host, "engine_trace", watch):
            try:
                await session(work, folder, plan)
            except (OSError, RuntimeError, ValueError, TimeoutError) as exc:
                plan["interrupted"] = f"{type(exc).__name__}: {exc}"
            finally:
                # Preserve a torn departure even if the supervisor never
                # reached next_map, before the recorder removes its scratch.
                for name in ("game.log", "transition-entry.txt", "checkpoint-state.exit"):
                    if (work/name).is_file() and not (folder/name).exists():
                        shutil.copyfile(work/name, folder/name)

    with patch.object(board, "WATCH", WATCH), patch.object(board, "Pilot", Pilot), \
            patch.object(board, "session", capture):
        return board.record("control", ticks, delay)


def describe(frames, report):
    pilot = Pilot()
    commands = {0: (0, 0)}
    closest = {}
    for t, f in frames.items():
        key = pilot.step(t, f)
        if t % 3 == 0 and t < len(frames):
            commands[t] = key, HEADING if key and not pilot.installed else 0
        if f.get("VEHICLE", [])[:4] == board.SHIP:
            point = pose(f)[0]
            for uid, target in (*DOCKS.items(), (42, FINISH)):
                n = 3 if uid == 42 else 2
                sample = (round(math.dist(point[:n], target[:n]), 3), t, point)
                closest[uid] = min(closest.get(uid, sample), sample)
    report.update(ticks=len(frames), pilot=vars(pilot), last=pose(frames[len(frames)])[0],
                  closest=closest, scenes=changes((t, f["SCENE"][0]) for t, f in frames.items())[:12],
                  ship_hp=changes((t, f["VEHICLE"][17]) for t, f in frames.items() if "VEHICLE" in f)[:30],
                  flags={k: changes((t, board.key(f, k) if "CELLS" in f else None)
                                    for t, f in frames.items())[:12] for k in (1115, 1116, 1117)})
    return pilot, commands


def native(trace, stop, report):
    """Mine's boarding release is a flush, not an EDGE-attached END_SCENE."""
    edges = report["edges"] = {uid: [] for uid in IDS}
    report.update(entry=[], movies=[], ending=[], boarding_range_hits=[], requests=[], boundary=None,
                  trigger_kills=[], first_full_ship=None)
    events = rows(trace)
    require(next(events, None) == ["VISIT", "1", MAP], "Wrong initial visit")
    previous, last = None, 1
    for kind, tick, *fields in events:
        t = int(tick)
        require(not report["boundary"] and last <= t <= stop+1, "Broken Mine event clock")
        last = t
        if kind == "EDGE":
            level, *numbers = fields
            uid, family, model, reflex, a, b = map(int, numbers)
            require(level == MAP and reflex in (0, 1), "Foreign edge")
            if uid in IDS:
                require((family, model) == IDS[uid], f"Wrong actor #{uid}")
                edges[uid].append((t, reflex, a, b))
            previous = t, uid, reflex, a, b
            continue
        if kind == "ENTRY":
            require(fields in (["BEGIN", "35"], ["END", "35"]) and
                    previous == ((t, 35, 0, 4, 2) if fields[0] == "BEGIN" else (t, 1, 1, 14, 4)),
                    "Unbound #35 opening")
            report["entry"].append((t, fields[0]))
        elif kind == "AUTO":
            action, actor, token = fields
            require(actor in ("38", "41") and int(token) > 0 and action in ("SCENE", "END_SCENE")
                    and (action != "SCENE" or previous == (t, int(actor), 0, 3 if actor == "38" else 6, 4)),
                    "Unbound movie")
            report["movies" if actor == "38" else "ending"].append((t, action, int(token)))
        elif kind == "BOUNDARY":
            require(t == stop and [s.lower() for s in fields] == ["exit", TARGET.lower(), "0"],
                    "Wrong or forced Mine boundary")
            report["boundary"] = t
        else:
            raise ValueError(f"Unexpected Mine event {kind}")
        previous = None
    mask_handoff.clocks(trace, MAP, 0, stop)
    ground, calls = {}, {}
    report["life_events"] = []
    for r in rows(trace.with_suffix(".life.log")):
        if r[0] == "WATER1" and r[2] == "1":
            ground[int(r[1])] = r[6] == r[9] == "1"
        elif r[0] in ("DEATH", "UNOWNED", "WIPE", "MARKER_SAVE"):
            report["life_events"].append(r)
    previous, last = None, 1
    trigger, receiver = deque(maxlen=6), deque(maxlen=12)
    watched = set(map(int, WATCH.split(",")))
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t, uid, r, v = map(int, (local, actor, rule, value))
        require(level == MAP and last <= t <= stop+1 and uid in watched
                and not node.startswith("eProc_PlayerIsDead"), "Foreign AI, clock or death")
        last = t
        event = t, uid, r, node, v
        if previous == (t, 38, 1, "eFunc_DistanceToWP", -1) and event == (t, 38, 1, "eCond_Lesser", 1):
            report["boarding_range_hits"].append(t)
        if node.startswith(REQUEST):
            report["requests"].append(event)
        if uid == 42:
            trigger.append((t, r, node, v))
            if node == "eProc_KillPerso":
                report["trigger_kills"].append(t)
        if uid == 46:
            receiver.append((t, r, node, v))
        # I2r2 n5..11: d11==4 -> position fixed Ray. M3's ceiling clamp
        # also calls P200, but after a bit change, never this comparison.
        if previous == (t, 19, 2, "eCond_Equal", 1) and event == (t, 19, 2, "eProc_FixePositionPerso", -1):
            report["first_full_ship"] = report["first_full_ship"] or t
        if node in (READ, BIT, CHANGE, board.HELD, board.ZONE, WRITE, "eCond_CollideWithGround",
                    "eCond_JustPressedBut", "eProc_SetMainActor", "eProc_DesactivateObject",
                    "eProc_FixePositionPerso", "eProc_ActivateBut", "eProc_RelativeMovePerso",
                    "eFunc_GenerateObject", "eProc_ActivateObject"):
            calls.setdefault(event[1:], []).append(t)
        previous = event
    report["trigger_tail"] = list(trigger)
    report["receiver_tail"] = list(receiver)
    return calls, ground


def relay(folder, end):
    """A transfer can retire a previously committed sequence with a STALE zero."""
    sent = {s: {} for s in SEATS}
    commits = {}
    last = 0
    for kind, ns, slot, lease, number, key, clock, field, reason in rows(folder/"relay.input.log"):
        seat, seq, mask, tick, ref = map(int, (slot, number, key, clock, field))
        require(seat in sent and lease == slot and last <= tick, "Wrong relay owner or clock")
        last = tick
        if kind == "RECV":
            require(seq == len(sent[seat])+1 and 0 <= ref <= tick and
                    ((reason == "OK" and ref) or (reason == "STALE" and not mask and ref in (0, end))),
                    "Invalid timed receive")
            sent[seat][seq] = ref, mask, tick, reason
        elif kind == "COMMIT" and ref:
            src, raw, at, status = sent[seat][seq]
            require(0 < src <= at <= tick and seq == len(sent[seat]) and (seat, seq) not in commits
                    and ref == seat and raw == mask and reason == status == "OK", "Invalid relay commit")
            commits[seat, seq] = tick
        else:
            require(kind == "COMMIT" and not mask and
                    ((reason == "STALE" and seq in sent[seat]) or (not seq and reason == "EXPIRED")),
                    "Unsigned relay input")
    return sent, commits


def peer(folder, seat, frames, pilot, commands, delay, polls, journal, end, entry):
    """Check all paired projections, timed inputs and the single boarding ballot."""
    sent, commits = journal
    log = rows(folder/f"p{seat}.log", socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=frames[1]["OWNERS"])
    votes, saved, passive, sources = [], [], [], []
    decision = None
    last = acks = 0
    for t, f in frames.items():
        while True:
            row = next(log)
            kind, *fields = row
            if kind == "INPUTT":
                n, mask, src, *axis = map(int, fields)
                expected, heading = commands[src]
                require(n == len(sources)+1 and src == t-1 and mask == (expected if seat == 1 else 0)
                        and axis == ([heading] if seat == 1 and heading else [])
                        and sent[seat][n][:2] == (src, mask), f"P{seat} wrong timed command at {t}")
                sources.append(src)
            elif kind in hello:
                require(t == 1 and fields == hello.pop(kind), "Wrong handshake")
            elif kind == "NAME":
                require(t == 1 and fields == [fields[0], "Player", fields[0]], "Unexpected name")
            elif kind == "SAVED":
                stamp, level = fields
                require(level == MAP and (saved[-1] if saved else 0) < int(stamp) < t <= end+1,
                        "Invalid checkpoint echo")
                saved.append(int(stamp))
            elif kind == "VOTE":
                stamp, token, roster, yes = map(int, fields)
                require(stamp == t-1 and token == int(frames[stamp]["SCENE"][0]) > 0 and roster == 15,
                        "Stale vote")
                if pilot.scene and stamp <= end and token == pilot.scene[1]:
                    require(yes == board.VOTE_MASKS[len(votes)], "Wrong vote progression")
                    votes.append((stamp, token, roster, yes))
                else:
                    require(not yes, "Unexpected outro or Poloc votes")
                    passive.append((stamp, token))
            elif kind == "SKIP":
                stamp, token = map(int, fields)
                require(not decision and t-1 == stamp < end and votes and
                        board.ballot("control", seat, pilot, votes[-1], stamp, token, delay)
                        and frames[stamp]["SCENE"] == [str(token)], "Unexpected SKIP")
                decision = stamp, token
            else:
                break
        if t in (1, end+1):
            level = [MAP] if t == 1 else [TARGET, *map(str, entry)]
            require(row == ["LEVEL", str(t), *level], f"P{seat} wrong LEVEL at {t}")
            row = next(log)
        require(not hello and row == ["LIFE", str(t), "0", "0"], f"P{seat} wrong LIFE at {t}")
        gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
        mask = int(f["KEYS"][seat-1])
        if seq:
            src, raw, _, _ = sent[seat][seq]
            require(seq <= len(sources) and last <= seq and gen == seat and raw == mask
                    and (0 if t <= end else end) < src <= commits.get((seat, seq), -1) < t <= src+15
                    and polls.get((t, seat)) == (seq, gen, mask), f"P{seat} unbound SAMPLE at {t}")
            last, acks = seq, acks+1
        else:
            require(not gen and not mask, "Unsampled input")
        projection = dict(ACTIVE=["15"], SAMPLE=[str(seq)])
        for kind in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                     "ACTIVE", "VEHICLE", "SAMPLE", "STATE", "WORLD"):
            if kind in projection or kind in f:
                require(next(log) == [kind, str(t), *projection.get(kind, f.get(kind))],
                        f"P{seat} divergent {kind} at {t}")
    require(next(log, None) is None and sources and not sources[0] and len(sources) == len(sent[seat])
            and [s for s in sources if s] == list(range(3, len(frames), 3)) and acks >= 12,
            f"P{seat} incomplete stream")
    return dict(votes=votes, saved=saved, passive=passive, decision=decision, acknowledgements=acks)


def party(folder, frames, pilot, commands, delay, end, entry, report):
    for t, f in frames.items():
        health = hp(f)
        require(f["OWNERS"] == ["1", "2", "3", "4"] and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["LIFE"] == ["0"]*5 and all(0 < health[i] <= health[i+4] for i in range(4))
                and f["WORLD"][3] == "0" and f["EGATE"] == ["0"] and f["KEYS"][1:4] == ["0"]*3,
                f"Lost owner, interrupted life, guest input or incomplete World at {t}")
        if t == end < len(frames) and not {"FLAGS", "CELLS"}.intersection(f):
            continue  # Registration can close on the last outgoing pair.
        require("FLAGS" in f and "CELLS" in f, f"Missing World at {t}")
        if t <= end:
            require(not board.key(f, 1115) and (not board.key(f, 1117) or t == end)
                    and (not board.key(f, 1116) or pilot.inside and t > pilot.inside),
                    f"Premature Mine award at {t}")
    require(not any(r[0] in ("DEATH", "UNOWNED", "WIPE") for r in report["life_events"]),
            "Interrupted life")
    polls = board.mailboxes(folder, len(frames), complete=True)
    journal = relay(folder, end)
    peers = report["peers"] = {}
    for seat in SEATS:
        peers[seat] = peer(folder, seat, frames, pilot, commands, delay, polls, journal, end, entry)
        require(all(peers[1][k] == peers[seat][k] for k in ("votes", "passive", "saved")),
                "Peer votes or checkpoints disagree")


def counters(folder, report):
    """Optional passive post-increment hook. Never infer measured bytes from edges."""
    path = folder/"mine.log"
    report["d11"] = None
    if path.exists():
        report["d11"] = []
        for tag, level, local, ship, dock, before, after in rows(path):
            require((tag, level, ship) == ("DOCK1", MAP, "19"), "Foreign d11 observation")
            report["d11"].append(tuple(map(int, (local, dock, before, after))))


def flight(frames, calls, report):
    """Pair a native, applied steering response with travel on each leg."""
    reads = set(calls.get((19, 2, READ, -1), []))
    start = report["pilot"]["pulse"]+120
    stop = len(frames)
    for t in range(report["launch"]["installed"]+1, stop+1):
        require(math.dist(pose(frames[t])[0], pose(frames[t-1])[0]) < 4, f"Ship discontinuity at {t}")
    legs = report["legs"] = []
    for dock in [*report["docks"], dict(uid=42, capture=report["trigger"])]:
        uid, end = dock["uid"], dock["capture"]
        aim = FINISH if uid == 42 else DOCKS[uid]
        driven = aligned = 0
        for t in range(start+1, end):
            if t not in reads:
                continue
            prev, now = (frames[u]["VEHICLE"] for u in (t-1, t))
            a, b = pose(frames[t-1])[0], pose(frames[t])[0]
            if math.dist(a, b) <= .02:
                continue
            if (int(frames[t]["KEYS"][0]) & 15 and
                    math.dist(tuple(map(int, prev[13:16])), tuple(map(int, now[13:16]))) > 8):
                driven += 1
            forward = sum((x-y)*int(axis) for x, y, axis in zip(a, b, now[13:16])) / 32767
            if forward > .5*math.dist(a, b) and math.dist(b[:2], aim[:2]) < math.dist(a[:2], aim[:2]):
                aligned += 1
        require(start < end <= stop+1 and driven >= 3 and aligned >= 12 and
                math.dist(pose(frames[start])[0][:2], aim[:2]) > 60, f"No physical steering to #{uid}")
        legs.append(dict(uid=uid, start=start, end=end, steering_reads=driven, aligned=aligned))
        start = dock.get("release", end)


def rescues(frames, calls, report):
    """One dock-only I7 and one ship-only I4->2 per complete rescue."""
    completed = report["docks"] = []
    ship = board.intelligence(report, 19)
    require(ship[:1] == [(report["launch"]["swap"], 1, 2)], "Wrong ship startup")
    state, last = 2, report["launch"]["installed"]
    cycles = []
    for t, a, b in ship[1:]:
        require(last <= t <= len(frames) and a == state and
                (a, b) in ((2, 7), (7, 2), (2, 3), (3, 4), (4, 2)), "Broken ship or loss")
        if (a, b) == (2, 3):
            cycles.append([t])
        elif a in (3, 4):
            cycles[-1].append(t)
        state, last = b, t
    captures = sorted((t, uid) for uid in DOCKS for t, a, b in board.intelligence(report, uid)
                      if (a, b) == (2, 3))
    previous = report["launch"]["installed"]
    for i, (capture, uid) in enumerate(captures):
        dock = board.intelligence(report, uid)
        path = [(a, b) for _, a, b in dock]
        waits = path.count((5, 6))
        require(waits >= 5 and path == [(1, 2), (2, 3), (3, 5)] + [(5, 6), (6, 5)]*waits +
                [(5, 4), (4, 7)] and all(x[0] <= y[0] for x, y in zip(dock, dock[1:])),
                f"Missing or repeated native rescue cycle at #{uid}")
        require(i < len(cycles) and len(cycles[i]) == 3, f"Missing ship release at #{uid}")
        claim, settled, release = cycles[i]
        freeing, done = dock[2][0], dock[-1][0]
        require(previous < capture <= claim <= capture+1 and claim < settled <= freeing <= settled+1
                and freeing < dock[-2][0] < done <= release <= done+1
                and all(calls.get((19, 1, name, -1), ()).count(release) == 1 for name in (BIT, CHANGE)),
                f"Unpaired dock/ship cycle at #{uid}")
        require(min(math.dist(pose(frames[t])[0][:2], DOCKS[uid][:2]) for t in (capture-1, capture)) < 35
                and min(math.dist(pose(frames[t])[0], berth(uid)) for t in (settled-1, settled)) < 2.1
                and all(math.dist(pose(frames[t])[0], berth(uid)) < 3 for t in range(freeing, done+1)),
                f"Wrong ship at #{uid}")
        if report["d11"] is not None:
            require(report["d11"][i:i+1] == [(release, uid, i, i+1)], f"Wrong #19.d11 at #{uid}")
        completed.append(dict(uid=uid, capture=capture, settled=settled, waits=waits, done=done, release=release))
        previous = release
    require(state == 2 and len(cycles) == len(completed) == 4 and {d["uid"] for d in completed} == set(DOCKS),
            "Need four distinct completed docks")
    require(report["d11"] is None or len(report["d11"]) == 4, "Extra #19.d11 changes")


def finish(frames, calls, report):
    kills = report["trigger_kills"]
    require(len(kills) == 1, "Missing or duplicate #42 kill")
    t = kills[0]
    sequence = [("eFunc_DistanceToWP", -1), ("eCond_Lesser", 1), ("eCond_Equal", 1),
                (BIT, -1), ("eProc_KillPerso", -1)]
    ready = board.intelligence(report, 42)
    full = report["first_full_ship"]
    require(len(ready) == 1 and ready[0][1:] == (1, 2) and ready[0][0] <= t
            and full and report["docks"][-1]["release"] <= full <= t <= len(frames)+1
            and calls.get((42, 1, BIT, -1)) == [t]
            and report["trigger_tail"][-5:] == [(t, 1, node, value) for node, value in sequence]
            and min(math.dist(pose(frames[u])[0], FINISH) for u in (t-1, t) if u in frames) < 32,
            "Missing native full-ship #42 sphere, equality, bit or kill")
    report["trigger"] = t
    flight(frames, calls, report)


def outro(frames, end, calls, report):
    require(len(report["ending"]) == 1, "Missing or interrupted #41 scene")
    start, action, token = report["ending"][0]
    movie = board.intelligence(report, 41)
    require(action == "SCENE" and token != report["movies"][0][2]
            and movie[:2] == [(1, 1, 6), (start, 6, 4)] and report["trigger"] <= start < end
            and [(a, b) for _, a, b in movie[2:]] in ([], [(4, 2)])
            and all(frames[t]["SCENE"] == [str(token)] and (t == start or frames[t]["KEYS"][:4] == ["0"]*4)
                    for t in range(start, end+1)), "Wrong, skipped or unlocked Mine outro")
    partner = board.intelligence(report, 46)
    require(len(partner) == 1 and partner[0][1:] == (1, 2) and partner[0][0] <= end
            and len(report["requests"]) == 1, "Missing #46 startup or unique ChangeMap")
    request, *identity = report["requests"][0]
    # One autosaving branch on this exact actor has these seven failed
    # comparisons followed by signal 10, the 1117 setter and ChangeMap.
    selector = [("eCond_Equal", 0)]*7 + [("eCond_Equal", 1), (WRITE, -1), (REQUEST, -1)]
    require(identity == [46, 1, REQUEST, -1] and end <= request <= end+1
            and calls.get((46, 1, WRITE, -1)) == [request] and not calls.get((39, 1, WRITE, -1))
            and report["receiver_tail"][-10:] == [(request, 1, node, v) for node, v in selector],
            "Missing paired #46 signal selector, 1117 write and Poloc request")
    for t in range(start, end+1):
        f = frames[t]
        if "CELLS" in f:
            require(board.key(f, 1116) and board.key(f, 1117) == (t >= request), "Wrong Mine exit flags")
        v = f.get("VEHICLE")
        require(not v or v[:7] == board.SHIP+["1", "1", "14"] and int(v[17]) > 0,
                "Unexpected outro vehicle or handback")
    report["outro"] = dict(start=start, token=token, request=request)


def handoff(folder, frames, trace, end, entry, report):
    require(report["boundary"] == end and len(frames) >= end+4, "No native Poloc handoff")
    for name, expected in (("exit-proof.txt", [str(end), MAP.lower(), TARGET.lower(), "0"]),
                           ("transition.txt", [str(end), TARGET.lower()])):
        require((folder/name).read_text(encoding="ascii").lower().split() == expected, "Wrong "+name)
    before = committed(folder/"before")
    game = board.Campaign(folder/"campaign.json", None, inspect=True)
    require(before.level == MAP and before.revision == 1 and before.previous is before.entry is None
            and before.visited == (MAP,) and before.campaign_id == game.campaign_id
            and game.revision == 2 and game.previous == MAP and game.level == TARGET and game.entry == entry
            and game.visited == (MAP, TARGET) and game.snapshot == (folder/"campaign.json").read_bytes()
            and (folder/"campaign.json.recovery").read_bytes() == game._fingerprint(game.snapshot)+game.snapshot,
            "Wrong campaign handoff")
    log = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    require([s for s in log if s.startswith(("CAMPAIGN ", "Changing level ", "Session complete", "Team wipe",
                                             "Resuming "))] ==
            [f"CAMPAIGN 1 {MAP} 1", f"Changing level {MAP} -> {TARGET}", f"CAMPAIGN 2 {TARGET} {end+1}",
             "Session complete"], "Wrong supervisor sequence")
    raw = transfer(folder, game, end)
    require(raw == (folder/"checkpoint-state.exit").read_bytes() == (folder/"checkpoint-state.entry").read_bytes(),
            "Changed registered World handoff")
    fields = board.world_fields(raw)
    values = [int.from_bytes(fields[k][-1], "little") for k in board.FLAGS+board.WORDS]
    arrival = frames[end+1]
    require(values == list(map(int, arrival["FLAGS"]+arrival["CELLS"])) and
            all(board.key(arrival, k) for k in (1116, 1117)) and not board.key(arrival, 1115),
            "Wrong Poloc arrival World or pre-owned mask")
    updates = (folder/"entry-update.log").read_bytes().splitlines(keepends=True)
    require(len(updates) == 6 and updates[0].lower().split() == [b"entry", b"poloc_40"]
            and updates[3].split() == [b"APPLIED", b"1"]
            and all(frame_key(updates[i]) == (kind, phase) for i, kind, phase in
                    ((1, b"FLAGS", 1), (2, b"CELLS", 1), (4, b"FLAGS", 2), (5, b"CELLS", 2)))
            and list(map(int, updates[4].split()[2:]+updates[5].split()[2:])) == values,
            "Missing pre-actor Poloc World application")
    checkpoints = list(rows(folder/"checkpoint.log"))
    require([[s.lower() for s in r] for r in checkpoints if r[0] != "CAPTURE"] == [["entry", "poloc_40", "player"]]
            and all(r[1:3] == ["CP2", MAP] and r[-1] in ("OVERLAP", "SAI") for r in checkpoints
                    if r[0] == "CAPTURE"), "Wrong entry or forced checkpoint")
    mask_handoff.clocks(trace, TARGET, end, len(frames))
    source = trace.read_bytes()
    visit, = mask_handoff.parse_trace(source)
    edges = [(t, *key[1:]) for _, t, key in visit["rows"]]
    scenes = [(t, key[1:], visit["automatic"][line]) for line, t, key in visit["rows"]
              if line in visit["automatic"]]
    require(source.splitlines()[0].lower() == b"visit 1 poloc_40" and not visit["boundary"]
            and all(1 <= row[0] <= len(frames)-end+1 for row in edges)
            and not visit["applied"] and (1, 12, 10, 11, 0, 1, 6) in edges
            and (3, 13, 11, 12, 0, 1, 2) in edges
            and scenes == [(3, (12, 10, 11, 0, 6, 4), ("SCENE", 12, end+1))],
            "Missing fresh native Poloc movie")
    ai = mask_handoff.calls(trace, mask_profiles.MASKS[-1])
    require(not ai["changes"] and not ai["answers"] and ai["writes"] == [(4, 13, 1)],
            "Wrong Poloc writer, skip or exit")
    for t in range(end+1, len(frames)+1):
        f = frames[t]
        require(f["SCENE"] == [str(end+1 if t >= end+3 else 0)] and f["KEYS"][:4] == ["0"]*4
                and "VEHICLE" not in f and board.key(f, 1115) == (t >= end+4)
                and board.key(f, 1116) and board.key(f, 1117), f"Wrong Poloc playback or grant at {t}")
    report["handoff"] = dict(exit=end, arrival=end+1, scene=end+3, grant=end+4)


def inspect(folder):
    folder = Path(folder)
    report = dict(diagnostic=True, campaign_credit=False, passed=False, verified=[])
    try:
        plan = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=board.unique_fields)
        require(plan["version"] == 2 and plan["mode"] == "diagnostic-start" and plan["mission"] == "docks"
                and plan["stage"] == "control" and plan["level"] == MAP and plan["target"] == TARGET
                and plan["players"] == 4 and plan["watch"] == WATCH and plan["arrival_watch"] == ARRIVAL_WATCH
                and plan["sna"] == mask_profiles.DIGESTS[MAP] and plan["target_sna"] == mask_profiles.DIGESTS[TARGET]
                and type(plan["ticks"]) is int and 360 <= plan["ticks"] <= 36000
                and type(plan["delay"]) is int and 30 <= plan["delay"] <= 6000
                and re.fullmatch("[0-9a-f]{64}", plan["host"]) and plan["rules"] == digest(RULES)
                and (folder/DIAGNOSTIC).is_file() and plan["files"] == inventory(folder),
                "Invalid diagnostic manifest or changed evidence")
        traces = sorted(folder.glob("*.trace"))
        report.update(host=plan["host"], interrupted=plan.get("interrupted"), visits=[p.name for p in traces])
        frames = host_frames(folder)
        pilot, commands = describe(frames, report)
        counters(folder, report)
        end, entry = len(frames), None
        if (folder/"transition-entry.txt").exists():
            end, *values = map(int, (folder/"transition-entry.txt").read_text(encoding="ascii").split())
            entry = validated_entry(values)
        calls, ground = native(traces[0], end, report)
        require(1 <= end <= len(frames) and len(traces) == 1+int(end < len(frames)) and
                not any((folder/name).exists() for name in (*FORBIDDEN[1:], "restore.txt")),
                "Interrupted, synthetic or extra visit")
        party(folder, frames, pilot, commands, plan["delay"], end, entry, report)
        report["verified"].append("inputs")
        start = report["ending"][0][0] if report["ending"] else end+1
        flight_frames = {t: f for t, f in frames.items() if t < start}
        for name, check in (
                ("approach", lambda: board.approach(traces[0], flight_frames, pilot, calls, ground, report)),
                ("arrival", lambda: board.arrival(flight_frames, pilot, calls, report)),
                ("dialogue", lambda: board.dialogue(folder, flight_frames, calls, report)),
                ("launch", lambda: board.launch(flight_frames, calls, report)),
                ("control", lambda: board.control(flight_frames, pilot, {
                    k: [t for t in ts if t <= (pilot.pulse or 0)+117] for k, ts in calls.items()}, report)),
                ("docks", lambda: rescues(flight_frames, calls, report)),
                ("finish", lambda: finish(flight_frames, calls, report)),
                ("outro", lambda: outro(frames, end, calls, report))):
            check()
            report["verified"].append(name)
        require(len(traces) == 2 and entry and len(frames) == plan["ticks"] and "interrupted" not in plan,
                "Short capture or missing Poloc visit")
        handoff(folder, frames, traces[1], end, entry, report)
        report["verified"].append(TARGET)
        report["passed"] = True
    except (OSError, ValueError, RuntimeError, TypeError, KeyError, IndexError, StopIteration, OverflowError) as exc:
        report["error"] = str(exc) or type(exc).__name__
    return report


def audit(folder):
    report = inspect(folder)
    require(report["passed"], report.get("error"))
    return report


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--audit", type=Path)
    mode.add_argument("--record", action="store_true")
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--vote-delay", type=int)
    args = cli.parse_args(argv)
    if args.audit and (args.ticks is not None or args.vote_delay is not None):
        cli.error("Budget and delay are recording options")
    if args.ticks is not None and not 360 <= args.ticks <= 36000:
        cli.error("Use 360..36000 ticks")
    if args.vote_delay is not None and not 30 <= args.vote_delay <= 6000:
        cli.error("Use 30..6000 ticks for the P4 delay")
    folder = args.audit or record(args.ticks or 18000, args.vote_delay or 600)
    result = inspect(folder)
    print(json.dumps(result, indent=2))
    return int(not result["passed"])


if __name__ == "__main__":
    raise SystemExit(main())
