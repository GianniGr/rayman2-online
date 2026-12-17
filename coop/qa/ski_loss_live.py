"""Four claimed seats, one native Ski_60 timeout and a playable remount.

python -B -m qa.ski_loss_live --record [--ticks 1700]
python -B -m qa.ski_loss_live --capture PATH [--diagnose]

Only --record starts a private host. Coast through the first ride, then
challenge P1 and all three staged mailboxes after the wipe. An ordinary
Rayman death, unowned timeout or short budget fails.
"""
import argparse
import asyncio
from collections import defaultdict, deque
import hashlib
import json
import math
import os
from pathlib import Path
import re
import tempfile
from unittest.mock import patch

from net.server import life_for_slot
from qa import ski_loss_profiles, ski_ride as ride
from qa.astro_route import mailboxes, relay_inputs
from qa.grapple_script import ROOT, require
from qa.shell_flight import WIPE_FRAMES, SEATS, changes, host_frames, hp, pose, rows
from qa.ski_ride import MAP, HOLD, IDLE, LEFT, RIGHT


PROFILE = ride.PROFILES[MAP]
TICKS = 1700
# Measured neutral direct visit. Local clocks reset on the fresh launch.
PICKUP, RETURN, FALL, TIMER, SOLO = 795, 814, 834, 861, 938
CHALLENGE = (LEFT, RIGHT, RIGHT | ride.JUMP, RIGHT | ride.PULL)
SUBSCRIBE = ride.SUBSCRIBE + b"CREDITS\nFLAGS\nCELLS\n"
# Channel 1 in the regression host: Basic.c accumulates the *truncated*
# milliseconds per 60 Hz step. Never use this count to trigger an action.
TIMEOUT = 10000 // 16
DEATH = TIMER+TIMEOUT
WIPE = DEATH+WIPE_FRAMES-1
# The adapter emits each observation synchronously inside the matching procedure.
RECEIPTS = [
    (RETURN, 36, 2, "SKI_LOSS_SWAP", 1, "eProc_SetMainActor"),
    (TIMER, 37, 1, "SKI_LOSS_TIMER", 1, "eProc_ChangeMyComport"),
    (SOLO, 1, 1, "SKI_LOSS_FALL", 1, "eProc_PlayerIsDead"),
    (DEATH, 37, 2, "SKI_LOSS_CALLBACK", 1, "eProc_PlayerIsDead"),
]


class Pilot:
    """Identical feedback on each socket and in offline command replay."""

    def __init__(self):
        self.base = 0
        self.approach = ride.Approach(PROFILE, "neutral")

    def command(self, t, frame):
        if frame["LIFE"][0] == "15":
            if not self.base:
                self.approach = ride.Approach(PROFILE, "left")
            self.base = t
            return IDLE
        local = t-self.base
        keys, _ = self.approach.command(local, frame)
        if frame.get("VEHICLE", [])[:4] != self.approach.installed or frame["SCENE"] != ["0"]:
            return IDLE
        return CHALLENGE if keys[0] else IDLE


async def stream(peer, folder, ticks, profile, arm):
    """Keep the original claim while the supervisor replaces the process."""
    pilot = Pilot()
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE)

        async def send(source=0, keys=IDLE):
            peer.seq += 1
            row = f"INPUTT {peer.seq} {keys[peer.slot-1]} {source}\n".encode()
            peer.writer.write(row)
            await peer.writer.drain()
            out.write(row)

        await send()
        t, frame = 0, {}
        while True:
            try:
                line = peer.reader.readline()
                raw = (await asyncio.wait_for(line, .2 if t else .05)
                       if t == pilot.base and not frame else await line)
            except asyncio.TimeoutError:
                # Source zero keeps the lease alive but cannot be sampled
                # by the next engine as a command from a playable frame.
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, tick, *fields = raw.decode("ascii").split()
            if kind in ("LIFE", "SCENE", "VEHICLE", "WORLD"):
                frame[kind] = fields
            if kind == "WORLD":
                t = int(tick)
                keys = pilot.command(t, frame)
                if t < ticks and (t if t == pilot.base else t-pilot.base) % 3 == 0:
                    await send(0 if t == pilot.base else t, keys)
                frame = {}


def record(ticks=TICKS):
    require(type(ticks) is int and WIPE+3+ride.RIDE <= ticks <= 2050,
            f"Use {WIPE+3+ride.RIDE}..2050 ticks")
    ride.layout(PROFILE)
    ski_loss_profiles.loss_profile(ride.ski.image(ride.ski.levels(), PROFILE), PROFILE)
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    root = ROOT/"buildlogs/evidence"
    root.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="ski-loss-", dir=root))
    print("Evidence", folder, flush=True)
    plan = dict(mode="direct", level=MAP, test="scripted-loss", drive="neutral",
                ticks=ticks, sna=PROFILE.digest, host=digest)
    (folder/"route.json").write_text(json.dumps(plan))
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-ski-loss-") as tmp:
        env.update(OSO_PROFILE=str(Path(tmp)/"profile"), OSO_INPUT_AUDIT=str(folder),
                   OSO_AI_WATCH="1,37,36")
        # Reuse the four-claim session, replacing only its client recorder.
        with patch.dict(os.environ, env, clear=True), patch.object(ride, "stream", stream):
            run = ride.session(Path(tmp), folder, ticks, PROFILE, "neutral")
            asyncio.run(asyncio.wait_for(run, 150+ticks/15))
    require(hashlib.sha256(exe.read_bytes()).hexdigest() == digest, "Host changed")
    return folder


def visit(trace, base, stop, report):
    """EDGE/AI/LIFE use local steps. LEVEL and BOUNDARY bind them to WORLD."""
    length = stop-base
    clock = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(len(clock) == length and all(r == ["LEVEL", str(base+i), str(i), MAP]
            for i, r in enumerate(clock, 1)), "Broken native/wire clock")
    events = list(rows(trace))
    require(events[:1] == [["VISIT", "1", MAP]], "Missing direct Ski_60 visit")
    report["boundary"] = [r for r in events if r[0] == "BOUNDARY"]
    if not base and report["boundary"]:
        require(events.pop() == ["BOUNDARY", str(stop), "WIPE", MAP, "0"], "Wrong wipe boundary")
    # WORLD advances during a wipe, but the actor simulation is frozen.
    # An unowned r15 timeout has no boundary and continues running scripts.
    last_step = DEATH if report["boundary"] and not base else length+1
    edges = []
    ids = {1: (0, 0), 36: PROFILE.skier[2:4], 37: PROFILE.serpent[2:4]}
    previous = 1
    for r in events[1:]:
        require(len(r) == 9 and r[0] == "EDGE" and r[2] == MAP, "Forced, mixed or extra event")
        t, actor, family, model, reflex, a, b = map(int, [r[1], *r[3:]])
        require(previous <= t <= last_step and reflex in (0, 1), "Reordered or late edge")
        previous = t
        if actor in ids:
            require(ids[actor] == (family, model), f"Foreign native actor {actor}")
            edges.append((t, actor, reflex, a, b))
    snake = [(t, a, b) for t, i, r, a, b in edges if i == 37 and not r]
    skier = [(t, a, b) for t, i, r, a, b in edges if i == 36 and not r]
    hero = [(t, r, a, b) for t, i, r, a, b in edges if i == 1]
    report.update(serpent_edges=snake[:24], skier_edges=skier[:40], hero_edges=hero[-20:])
    calls, swaps, reads, ai = [], [], set(), set()
    observed = {}
    receipts, prior = [], None
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t, i, rule, value = map(int, (local, actor, rule, value))
        require(level == MAP and (prior[0] if prior else 1) <= t <= last_step,
                "AI outside native visit or reordered")
        event = t, i, rule, node, value
        if node.startswith("SKI_LOSS_"):
            caller = prior[3] if prior and prior[:3] == event[:3] and prior[4] == -1 else None
            receipts.append((*event, caller))
            prior = event
            continue
        prior = event
        require(not node.startswith("eProc_ChangeMap"), "Unexpected map request")
        if node.startswith("eProc_PlayerIsDead"):
            calls.append(event)
        if node == "eProc_SetMainActor":
            swaps.append((t, i, rule, value))
        if i == 36:
            ai.add(t)
            if (rule, node, value) == (2, "eProc_ReadAnalogJoystick", -1):
                reads.add(t)
        if i in (36, 37):
            observed.setdefault((t, i, rule), []).append((node, value))
    life = [r for r in rows(trace.with_suffix(".life.log")) if r[0] not in ("DEATH_VIEW", "HOST_VIEW")]
    report.update(set_main=swaps, death_calls=calls[:12], callback_count=len(calls), receipts=receipts[:12],
                  life_events=[r for r in life if r[0] in ("DEATH", "UNOWNED")][:12])
    require(snake[:2] == [(1, 1, 2), (2, 2, 4)]
            and skier[:3] == [(3, 1, 2), (17, 2, 3), (30, 3, 10)]
            and all(b == c for (_, _, b), (_, c, _) in zip(skier, skier[1:]))
            and swaps[:1] == [(3, 36, 1, -1)], "Missing native auto-start, skier or mount")
    report.update(start=1, launch=2, board=3)
    end = swaps[1][0] if len(swaps) > 1 else length+1
    require(end > 3+ride.RIDE and len(ai.intersection(range(4, 4+ride.RIDE))) >= ride.RIDE-2
            and [r for r in hero if r[0] < end] == [
                (1, 1, 1, 14), (2, 1, 14, 2), (2, 0, 1, 10), (2, 0, 10, 11)]
            and all(b in (2, 3, 4, 5, 6, 7, 8, 10) for _, _, b in (skier if base else skier[:-1])),
            "Interrupted native tow or Rayman I11/R2 hold")
    movement = trace.with_suffix(".movement.log")
    if movement.exists():
        for r in rows(movement):
            if r[0] == "MOVE1":
                require(r[1] == "1" and r[2] in ("2", "3", "4") and r[4] == MAP
                        and r[5] == r[7] == "0", "Staged guest still stepping")
    expected = [["PAUSE", "1", "1", "0"]]
    if base:
        require(not receipts and not calls and len(swaps) == 1 and len(snake) == 2, "Interrupted remount")
        death = length+1
    else:
        require(swaps[1:] == [(RETURN, 36, 2, -1)]
                and skier[3:] == [(68, 10, 4), (RETURN-1, 4, 11)]
                and [r for r in hero if r[0] >= end and not r[1]] == [
                    (end, 0, 11, 10), (end+1, 0, 10, 3), (829, 0, 3, 10),
                    (830, 0, 10, 11), (FALL, 0, 11, 15), (FALL, 0, 15, 22)],
                "Missing skier I11 rule 2 handback")
        report["return"] = end
        hand = observed[end, 36, 2]
        at = hand.index(("eProc_SetMainActor", -1))
        require(hand[at+1] == ("eProc_FixePositionPerso", -1)
                and hand.count(("eProc_FixePositionPerso", -1)) == 1
                and hand[-2:] == [("eProc_ChangeOneCustomBit", -1), ("eMetaAction_FrozenWait", -1)]
                and observed.get((end+1, 36, 2), [])[:2] == [
                    ("eMetaAction_FrozenWait", -1), ("eProc_FixePositionPerso", -1)],
                "Missing I11 copy, frozen wait or skier removal")
        require(snake[2:] == [(end+1, 4, 6), (end+1, 6, 5), (TIMER, 5, 3)],
                "Missing native serpent I4 -> I6 -> I5 -> I3")
        report.update(timer_start=TIMER, fall=FALL)
        require(observed.get((end+1, 37, 4)) == [
                    ("eCond_IsValidObject", 1), ("eCond_Not", 0), ("eCond_IsCustomBitSet", 1),
                    ("eCond_Ou", 1), ("eProc_ChangeMyComport", -1)]
                and observed.get((TIMER, 37, 1), [])[-3:] == [
                    ("eFunc_GetTime", -1), ("eProc_SetActionReturn", -1), ("eProc_ChangeMyComport", -1)],
                "Missing loss bit or native GetTime")
        require(calls[:2] == [(SOLO, 1, 1, "eProc_PlayerIsDead", -1),
                              (DEATH, 37, 2, "eProc_PlayerIsDead", -1)],
                "Missing solo Rayman death then serpent rule 2 delayed callback")
        report["solo"], death = calls[0][0], calls[1][0]
        report["death"] = death
        for t in range(TIMER+1, death+1):
            due = int(t == death)
            test = [("eCond_IsTimeElapsed", due), ("eCond_Et", due)]
            if due:
                test.append(("eProc_PlayerIsDead", -1))
            require(observed.get((t, 37, 2)) == test, f"Broken serpent timeout at {t}")
        require(len(calls) == 2 and not any(r[0] == "UNOWNED" for r in life),
                "Repeated or UNOWNED native callback")
        require(receipts == RECEIPTS, "Missing, misplaced or rejected native SKI_LOSS receipt")
        require(report["boundary"] and stop == WIPE,
                "Missing or mistimed shared wipe")
    expected.extend(["LIFE", str(t), "0", "0", "0", "0", "0"]
                    for t in range(60, death if base else SOLO, 60))
    if not base:
        # The callback runs before oso_life_tick increments oso_sim.
        expected.extend([["DEATH", str(SOLO-1), "1"], ["LIFE", str(SOLO), "1", "10", "0", "0", "1"]])
        expected.extend(["LIFE", str(t), "1", "10", "0", "0", "1"]
                        for t in range((SOLO//60+1)*60, death, 60))
        expected.extend([["DEATH", str(death-1), "15"], ["LIFE", str(death), "15", "0", "0", "0", "4"]])
    require(life == expected, "Wrong native party death, pause or life accounting")
    return reads


def party(frames, report):
    owners, health = frames[1]["OWNERS"], hp(frames[1])
    report.update(owners=owners, restored_owners=frames[WIPE+1]["OWNERS"], health=health)
    require(len(set(owners)) == 4 and min(map(int, owners)) > 0
            and health == (12,)*4+(30,)*4, "Invalid direct-entry seats or HP")
    x, y, z = pose(frames[RETURN])[0]
    removed = ride.entity(frames[RETURN+1], 36)
    require(ride.active(removed, ride.SKIER) and math.dist(ride.xyz(removed), (x, y, z-40)) < .05
            and math.dist(pose(frames[RETURN-1])[0], (x, y, z)) < 1.5
            and math.dist(pose(frames[RETURN+1])[0], (x, y, z)) < 1.5,
            "Missing next-step adult handback or displaced skier")
    guests = pose(frames[1])[1:]
    for t, f in frames.items():
        dead, solo = DEATH <= t <= WIPE, SOLO <= t < DEATH
        require(f["OWNERS"] == owners and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["WORLD"][3] == "0" and not ride.entity(f, 1)
                and f["SCENE"] == f["EGATE"] == ["0"], f"Wrong party, scene or world at {t}")
        mask = ["15", "0"] if dead else ["1", "10"] if solo else ["0", "0"]
        adult = 0 if solo or dead else 10 if FALL <= t < SOLO else 12
        require(f["LIFE"] == mask+["0"]*3 and hp(f) == (adult,)+(0 if dead else 12,)*3+health[4:],
                f"Wrong HP or LIFE at {t}")
        skip = 0 if solo or dead else 1
        require(not any(map(int, f["SAMPLES"][2*skip:]+f["KEYS"][skip:4]))
                and all(math.dist(a, b) <= .02 for a, b in zip(guests, pose(f)[1:])),
                f"Staged or dead control at {t}")
        if RETURN < t <= WIPE:
            require(f.get("VEHICLE") == ["0"]*19 and ride.active(ride.entity(f, 37), ride.SERPENT),
                    f"Missing handback or serpent at {t}")
        if dead:
            require(pose(f) == pose(frames[DEATH]), f"Moving during wipe at {t}")
    report["wipe_frames"] = WIPE-DEATH+1


def accounting(traces, frames, report):
    """Direct entry has no prior ledger. The unpublished pickup rolls back on wipe."""
    credit = list(rows(traces[0].with_suffix(".credit.log")))
    report["accounting"] = dict(credit=changes((t, f["CREDIT"]) for t, f in frames.items())[:12],
                                receipts=[r for r in credit if r[0] not in ("TYPES", "VAR")][:12])
    require([r for r in credit if r[0] not in ("TYPES", "VAR")] == [
        "BUNDLE Ski_60 795 53 3 50 45 255 4".split(),
        "CONTACT Ski_60 795 53 1 1 1 1 0 5".split(),
        "KEYBIT 71 2 0 1984".split()], "Missing unique native five-Lum award for #53")
    require([r for r in credit if r[0] == "VAR" and r[1:3] in
             (["0", "3"], ["0", "4"], ["0", "5"], ["3", "43"], ["3", "45"])] == [
        "VAR 0 3 4 0 71 71".split(), "VAR 0 4 1 0 1 1".split(), "VAR 0 5 1 0 0 5".split(),
        "VAR 3 43 1 0 50 45".split(), "VAR 3 45 1 128 255 4".split()],
        "Wrong key, grant, remaining count or ordinal")
    require(list(rows(traces[0].with_suffix(".pickup.log"))) == [
        "TAKEN_OR_DEAD Ski_60 795 53 Lums 1 1 3".split()], "Missing native pickup or extra removal")
    for path in traces[1:]:
        for suffix in (".credit.log", ".pickup.log"):
            log = path.with_suffix(suffix)
            require(not log.exists() or not log.stat().st_size, "Repeated award on remount")
    labels = ["Lums", "CHR_lums_basic"]
    require(ride.active(ride.entity(frames[PICKUP-1], 53), labels), "No prior active Lum #53")
    empty = ["0"]*32+["12", "12"]+["0"]*11
    earned = empty.copy()
    earned[2] = "1984"  # keys 71..75
    for t, f in frames.items():
        taken = PICKUP <= t <= WIPE
        require(f["CREDIT"] == (["1", "0", "5"] if taken else ["0", "0", "-1"])
                and f["FLAGS"] == ["0", "0", "4" if taken else "255", "0", "0", "0", "0"]
                and f["CELLS"] == (earned if taken else empty), f"Wrong World accounting at {t}")
        if taken:
            actor = ride.entity(f, 53)
            require(actor and actor[1:3] == labels and int(actor[3]) & 5 == 1, f"Live Lum #53 at {t}")


def peer_check(path, seat, frames, commands):
    log = rows(path, socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    handshake = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"],
                     GENERATIONS=frames[1]["OWNERS"], LEVEL=["1", MAP])
    sent = {}
    for t, f in frames.items():
        row = next(log, None)
        while row and (row[0] == "INPUTT" or t == 1 and row[0] in (*handshake, "NAME")):
            if row[0] == "INPUTT":
                seq, key, source = map(int, row[1:])
                require(seq == len(sent)+1 and not key and not source and t in (1, WIPE+1),
                        f"Unexpected heartbeat at {t}")
                sent[seq] = key, source
            elif row[0] != "NAME":
                require(row[1:] == handshake.pop(row[0]), f"Wrong {row[0]}")
            row = next(log, None)
        life = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(not handshake and row == life_for_slot(life, seat).decode().split(),
                f"Missing handshake or wrong LIFE at {t}")
        for kind in ("CREDIT", "FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                     "ACTIVE", "VEHICLE", "SAMPLE", "STATE", "WORLD"):
            if kind == "VEHICLE" and kind not in f:
                continue
            value = (["15"] if kind == "ACTIVE" else [f["SAMPLES"][2*seat-1]]
                     if kind == "SAMPLE" else f[kind])
            require(next(log, None) == [kind, str(t), *value], f"Divergent or missing {kind} at {t}")
        if t in commands:
            seq = len(sent)+1
            key, source = commands[t][seat-1], 0 if DEATH <= t <= WIPE else t
            require(next(log, None) == ["INPUTT", str(seq), str(key), str(source)],
                    f"Wrong timed command at {t}")
            sent[seq] = key, source
    require(sent.get(1) == (0, 0) and next(log, None) is None, "Missing first send or extra socket data")
    return sent


def delivery(folder, frames, sent, visits, reads):
    """Bind the final native poll to a signed write and a completed source frame."""
    owners = frames[1]["OWNERS"]
    writes = defaultdict(deque)
    received, _ = relay_inputs(folder, owners, writes=writes)
    for i in SEATS:
        require(len(received[i]) == len(sent[i]) and all(
            sent[i][n] == (mask, source) and t <= len(frames)
            for n, (source, mask, t) in received[i].items()), f"Unmatched P{i} relay receives")
        require(writes[i] and writes[i][-1][1] <= len(frames), f"Invalid P{i} commit timeline")
    # Use the shared performance counter, not just the relay's last WORLD
    # tick: the latter alone cannot prove the write preceded the native read.
    polls = mailboxes(folder, len(frames), complete=True, writes=writes)
    last = [0]*4
    for j, (base, stop) in enumerate(((0, DEATH-1), (WIPE, len(frames)))):
        report = visits[j]
        pulse = report["pulse"]
        counts = [set() for _ in SEATS]
        for t in range(base+1, stop+1):
            f = frames[t]
            for i in SEATS:
                gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
                key = int(f["KEYS"][i-1])
                poll = polls.get((t, i))
                if t < base+pulse and not (gen or seq or key) and (
                        poll is None or isinstance(poll, tuple) and poll[1:] == (0, 0)):
                    continue
                require(isinstance(poll, tuple), f"Missing fresh P{i} poll at {t}")
                n, g, mask = poll
                raw, source = sent[i][n]
                require(g == int(owners[i-1]) and last[i-1] <= n
                        and base < source < t <= source+9 and raw == mask,
                        f"Unbound or stale P{i} poll at {t}")
                applied = i == 1 and (base > 0 or t < SOLO)
                require((seq, gen, key) == ((n, g, mask) if applied else (0, 0, 0)),
                        f"Wrong applied P{i} sample at {t}")
                last[i-1] = n
                counts[i-1].add(n)
        report["signed_commands"] = list(map(len, counts))
        if j:
            overlap = set(range(pulse+1, pulse+HOLD+6))
            for i in SEATS:
                held = [t for t in range(pulse, stop-base+1) if polls[base+t, i][2]]
                require(len(held) >= 9 and pulse < held[0] <= pulse+6
                        and pulse+HOLD <= held[-1] < pulse+HOLD+6
                        and held == list(range(held[0], held[-1]+1))
                        and all(polls[base+t, i][2] == CHALLENGE[i-1] for t in held),
                        f"Missing P{i} remount challenge or release")
                if i == 1:
                    report["held"] = held[0], held[-1]
                overlap.intersection_update(held)
            require(len(overlap) >= 9, "No sustained simultaneous remount challenge")
            report["challenge_frames"] = len(overlap)
        else:
            report["held"] = pulse+1, pulse+HOLD
        first, last_tick = report["held"]
        count = report["held_reads"] = len(reads[j].intersection(range(first, last_tick+1)))
        require(count >= last_tick-first-1, "Missing native skier joystick reads")


def inspect(folder):
    folder = Path(folder)
    errors = {}
    visits = [dict(arm="neutral"), dict(arm="left")]
    report = dict(level=MAP, passed=False, errors=errors, visits=visits)

    def check(label, fn, *args):
        try:
            return fn(*args)
        except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
            errors[label] = str(exc)

    plan = check("route", lambda: json.loads((folder/"route.json").read_bytes()))
    if not (isinstance(plan, dict) and plan.get("mode") == "direct" and plan.get("level") == MAP
            and plan.get("test") == "scripted-loss" and plan.get("drive") == "neutral"
            and plan.get("sna") == PROFILE.digest and isinstance(plan.get("host"), str)
            and re.fullmatch("[0-9a-f]{64}", plan["host"])
            and type(plan.get("ticks")) is int and WIPE+3+ride.RIDE <= plan["ticks"] <= 2050):
        errors.setdefault("route", "Wrong direct run, retail profile, drive, host or budget")
    frames = check("host", host_frames, folder)
    if not frames:
        return report
    report.update(ticks=len(frames),
                  life=changes((t, f["LIFE"][0]) for t, f in frames.items())[:12])
    if "route" not in errors and len(frames) != plan["ticks"]:
        errors["budget"] = f"Expected {plan['ticks']} frames"
    traces = sorted(folder.glob("*.trace"))
    if len(traces) != 2:
        errors["visits"] = f"Expected two processes, found {len(traces)}"
    if not traces:
        return report
    check("accounting", accounting, traces, frames, report)
    wipe = report["wipe"] = max((t for t, f in frames.items() if f["LIFE"][0] == "15"), default=0)
    reads = [check("loss", visit, traces[0], 0, wipe or len(frames), visits[0])]
    if wipe != WIPE or len(traces) != 2 or wipe+3+ride.RIDE > len(frames):
        errors["remount"] = "No complete new ride after wipe"
        return report
    reads.append(check("remount", visit, traces[1], wipe, len(frames), visits[1]))
    if None in reads:
        return report
    report["death"] = visits[0]["death"]
    check("party", party, frames, report)
    pilot = Pilot()
    commands = {}
    for t, f in frames.items():
        keys = pilot.command(t, f)
        if t < len(frames) and (t-(wipe if t > wipe else 0)) % 3 == 0:
            commands[t] = keys
        if t in (DEATH-1, len(frames)):
            visits[int(t > wipe)]["pulse"] = pilot.approach.pulse
    first = {t: frames[t] for t in range(1, RETURN+2)}
    second = {t-wipe: f for t, f in frames.items() if t > wipe}
    for name, local, stats in zip(("loss", "remount"), (first, second), visits):
        check(name+"/vehicle", ride.vehicle, local, PROFILE, stats)
        check(name+"/ride", ride.ride, local, PROFILE, stats)
    sent = {i: check(f"p{i}", peer_check, folder/f"p{i}.log", i, frames, commands)
            for i in SEATS}
    if not all(v["pulse"] for v in visits):
        errors["delivery"] = "Missing mounted control window"
    elif all(sent.values()):
        check("delivery", delivery, folder, frames, sent, visits, reads)
        if "held" in visits[1]:
            check("response", ride.compare, first, second, *visits)
            if "response" not in errors and visits[1]["cross_track"] <= 0:
                errors["response"] = "Steered right against P1's left input"
    report["passed"] = not errors
    return report


def audit(folder):
    result = inspect(folder)
    require(result["passed"], json.dumps(result["errors"]))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = cli.add_mutually_exclusive_group(required=True)
    source.add_argument("--record", action="store_true")
    source.add_argument("--capture", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--diagnose", action="store_true", help="Print failures without a nonzero exit")
    args = cli.parse_args()
    if args.capture and args.ticks is not None:
        cli.error("--ticks applies only to --record")
    result = inspect(args.capture or record(TICKS if args.ticks is None else args.ticks))
    print(json.dumps(result, indent=2))
    if not result["passed"] and not args.diagnose:
        raise SystemExit(1)
