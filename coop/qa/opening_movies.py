"""Four claimed Story sockets, fresh first-play opening diagnostics only.

python -B -m qa.opening_movies --layout
python -B -m qa.opening_movies --record Helic_10
python -B -m qa.opening_movies --record Batam_20
python -B -m qa.opening_movies --capture PATH [--diagnose]

Only --record starts a private host. No rendered-guest or earned-route credit.
"""
import argparse
import asyncio
from collections import defaultdict, deque
from contextlib import ExitStack, redirect_stdout
from functools import partial
import json
import math
import os
from pathlib import Path
import re
import shutil
import tempfile
from typing import NamedTuple
from unittest.mock import patch

from campaign.opening_prompts_fixture import HASHES, installed
from net import host
from net.server import NO_SKIP, life_for_slot
from qa import health_handoff, ski_ride
from qa.astro_route import mailboxes, relay_inputs
from qa.bonus_finish import applied
from qa.boat_exit import SPAWN
from qa.ending_handoff import (DIAGNOSTIC, FORBIDDEN, ROOT, RULES, committed, digest,
                               inventory, require, transfer)
from qa.guide_guests import observe_votes
from qa.learn30_exit import preserve
from qa.mask_handoff import EXE, VOTE_MASKS, clocks
from qa.opening_holds import unique_fields
from qa.shell_flight import SEATS, host_frames, hp, pose, rows
from qa.ski_entry import BIT, CHANGE, HELD, WAIT
from qa.ski_rescue import MAIL, SWITCH, VALID, WRITE


class Site(NamedTuple):
    level: str
    controller: int
    family: int
    model: int
    lock: int
    entry: int
    wait: int
    captions: range
    holds: tuple
    key: int

    @property
    def speaker(self):
        return self.controller+4

    @property
    def watch(self):
        return f"1,{self.controller},{self.controller+1},{self.controller+2},{self.speaker}"


HELIC = Site("Helic_10", 111, 30, 45, 3, 6, 91, range(205, 215), tuple(range(210, 215)), 1125)
BATAM = Site("Batam_20", 14, 12, 13, 2, 5, 43, range(215, 232),
             (*range(216, 223), *range(224, 228)), 1108)
SITES = {s.level: s for s in (HELIC, BATAM)}
BOAT = "Boat01"
SCOPE = "Fresh Story opening diagnostic; no earned progress or guest rendering credit."
OWNERS = ["1", "2", "3", "4"]
DELAY, TAIL = 18, 90
DIRECTIONS = (1, 2, 4, 8)
TEXT = ("eFunc_TextAffiche", -1)
DIFF = ("eCond_Different", 1)
YES, NO = ("eCond_Equal", 1), ("eCond_Equal", 0)
BIT_WRITE = (CHANGE, -1)
KILL = ("eProc_KillPerso", -1)
EXIT = ("eProc_ChangeMap", -1)
SAVE = [("eProc_SetHitPointsInit", -1), ("eFunc_GetHitPoints", -1)]
MATCH = [("eCond_Greater", 1), ("eCond_Lesser", 1), ("eCond_Et", 1)]
# I4r3: bypass 100..118, take 120..199, write the speaker mailbox.
CAPTION = [TEXT, DIFF, MATCH[0], ("eCond_Lesser", 0), ("eCond_Et", 0), *MATCH, VALID, WRITE]


def layout():
    # P148's Python-only installed reader checks hashes, operand positions,
    # captions, E120/E102 plans (including 216's plan change) and Boat01.
    require(__debug__, "Run the installed checks without -O")
    installed()


def manifest(site, ticks, exe):
    require(type(ticks) is int and 90 <= ticks <= 9000 and re.fullmatch("[0-9a-f]{64}", exe),
            "Expected 90..9000 ticks and a host digest")
    return dict(mode="story-opening-v1", level=site.level, players=4, watch=site.watch,
                ticks=ticks, host=exe, rules=digest(RULES), retail=HASHES)


def wait_change(site, row):
    if row[0] != "BOOL":
        return
    _, tick, label, index, before, after, seat = row
    controller = "OLD_THX" if site == HELIC else "THX_Spielberg"
    for uid, field, model in ((site.speaker, 9, "THX_BlaBla"), (site.controller, site.wait, controller)):
        if label.startswith(f"{site.level}:{uid}:") and index == str(field):
            require(label == f"{site.level}:{uid}:Gen_Cinematique:{model}" and seat == "0"
                    and (before, after) in (("0", "1"), ("1", "0")), "Wrong wait actor or write")
            return int(tick), uid, int(after)


def read_wait(stream, site, through, active):
    """Observe both live waits; never vote from a partial or future write."""
    while True:
        line = stream.readline()
        if not line:
            break
        if not line.endswith(b"\n"):
            stream.seek(-len(line), 1)
            break
        change = wait_change(site, line.decode("ascii").split())
        if change:
            t, uid, up = change
            if t > through:
                stream.seek(-len(line), 1)
                break
            if up:
                active[uid] = t
            else:
                active.pop(uid, None)
    return len(active) == 2 and max(active.values())+DELAY <= through


def command(site, seat, t, released):
    # Challenge the lock, then retire even the timed source before a possible
    # engine change. Only Helic gets a second, post-handback walk challenge.
    if not released:
        if site == BATAM and t >= 60:
            return 0, 0
        walk = 24 <= t < 42
    else:
        walk = site == HELIC and 24 <= t-released < 42
    return t, DIRECTIONS[seat-1] if walk else 0


async def stream(peer, folder, ticks, site, arm, *, work):
    seat = peer.slot
    status = log = None
    voted = seen = copied = False
    released = 0
    frame, active = {}, {}
    with ExitStack() as stack, (folder/f"p{seat}.log").open("xb") as out:
        out.write(f"ID {seat}\n".encode())
        peer.writer.write(ski_ride.SUBSCRIBE+b"FLAGS\nCELLS\nVOTES\n")

        async def send(source=0, mask=0):
            peer.seq += 1
            packet = f"INPUTT {peer.seq} {mask} {source}\n".encode()
            peer.writer.write(packet)
            out.write(packet)
            await peer.writer.drain()

        await send()
        while True:
            try:
                read = peer.reader.readline()
                raw = await read if frame or released else await asyncio.wait_for(read, .2)
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            out.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            require(kind != "TOKEN", "Unexpected new claim")
            if kind == "VOTE":
                status = tuple(map(int, (number, *fields)))
            if kind in ("LIFE", "SCENE", "ACTIVE", "STATE"):
                frame[kind] = fields
            if kind != "WORLD":
                continue
            t = int(number)
            if seat == 2:
                out.write(b"LEASE %d %s\nDRIVERS %d %s\n" % (
                    t, (work/"leases.txt").read_bytes().strip(), t, (work/"drivers.txt").read_bytes().strip()))
                # The relay publishes the generation proof first, then replaces
                # the decision under a guard. Both are cleared on scene teardown.
                if status and status[-1] == 15 and not copied:
                    decision = (work/"skip.txt").read_bytes()
                    if decision != (NO_SKIP+"\n").encode("ascii"):
                        proof = (work/"ski-vote.txt").read_bytes()
                        (folder/"votes/decision.log").write_bytes(decision)
                        (folder/"votes/audience.log").write_bytes(proof)
                        copied = True
            token = int(frame["SCENE"][0])
            if token:
                seen = True
            elif seen and not released:
                released = t
            if released and t >= released+TAIL-1:
                if seat == 1:
                    (work/"stop").touch()
            elif t % 3 == 0 and t < ticks:
                await send(*command(site, seat, t, released))
            if (not voted and token and status and status[0] < t < ticks and
                    status[1:] == (token, 15, VOTE_MASKS[seat-1]) and frame["ACTIVE"] == ["15"]):
                if seat == 4 and log is None:
                    trace, = folder.glob("*.trace")
                    log = stack.enter_context(trace.with_suffix(".interaction.log").open("rb"))
                if seat != 4 or read_wait(log, site, t, active):
                    vote = f"SKIP {t} {token}\n".encode()
                    peer.writer.write(vote)
                    out.write(vote)
                    await peer.writer.drain()
                    voted = True
            frame = {}


def record(level, ticks=6000):
    site = SITES[level]
    plan = manifest(site, ticks, digest(EXE))
    layout()
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix=f"diagnostic-opening-{level}-", dir=base))
    print("Evidence", folder, flush=True)
    (folder/DIAGNOSTIC).write_text(SCOPE+"\n", encoding="ascii")
    (folder/"votes").mkdir()
    save = folder/"campaign.json"
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("R2_", "OSO_"))}
    env["OSO_INPUT_AUDIT"] = str(folder)
    original, change = host.engine_environment, host.next_map

    def watch(args, work, stop, capacity):
        return dict(original(args, work, stop, capacity), OSO_PROFILE=str(work/"profile"),
                    OSO_INPUT_AUDIT=str(folder), OSO_ENTRY_TRACE="1", OSO_AI_WATCH=site.watch)

    def before(work, *args, **kwargs):
        # Preserve the native receipts before the unmodified supervisor consumes them.
        initial = folder/"initial"
        initial.mkdir()
        for name in ("campaign.json", "campaign.json.recovery"):
            shutil.copyfile(folder/name, initial/name)
        preserve(work, folder)
        return change(work, *args, **kwargs)

    with tempfile.TemporaryDirectory(prefix="oso-openings-") as tmp, \
            patch.dict(os.environ, env, clear=True), host.campaign_writer(save), \
            patch.object(host, "engine_environment", watch), patch.object(host, "next_map", before), \
            (folder/"accepted.log").open("x", encoding="ascii") as votes, observe_votes(votes), \
            (folder/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
        work = Path(tmp)
        try:
            run = ski_ride.session(work, folder, ticks, site, "opening", story=save,
                                   stream_fn=partial(stream, work=work))
            asyncio.run(asyncio.wait_for(run, 150+ticks/15))
        finally:
            final = folder/"final"
            preserve(work, final)
            for name in (*FORBIDDEN, "entry-update.log"):
                if (work/name).is_file():
                    dest = folder/"votes" if name == "skip-applied.txt" else final
                    shutil.copyfile(work/name, dest/name)
    require(digest(EXE) == plan["host"] and digest(RULES) == plan["rules"], "Host or rules changed")
    plan["files"] = inventory(folder)
    (folder/"handoff.json").write_text(json.dumps(plan, indent=2), encoding="ascii")
    return folder


def timeline(events, site, ticks, report):
    c, s = site.controller, site.speaker
    actors = {1: (0, 0), c: (site.family, site.model), s: (site.family, site.model+4),
              c+1: (site.family+1, site.model+1), c+2: (site.family+2, site.model+2)}
    require(events[:1] == [["VISIT", "1", site.level]], "Not a fresh native opening")
    edges = defaultdict(list)
    autos, dispatch = [], []
    end = ticks
    prior = 1
    for i, row in enumerate(events[1:], 1):
        t = int(row[1])
        require(prior <= t <= ticks+1, "Broken event clock")
        prior = t
        if row[0] == "BOUNDARY":
            require(site == BATAM and i == len(events)-1 and row[2:] in
                    (["EXIT", BOAT, "0"], ["EXIT", BOAT.lower(), "0"]), "Wrong or forced boundary")
            end = t
            continue
        if row[0] == "AUTO":
            autos.append((t, *row[2:]))
            dispatch.append((t, row[2]))
            if len(autos) == 1:
                require(events[i-1] == ["EDGE", str(site.lock), site.level, str(c), str(site.family),
                                       str(site.model), "0", str(site.entry), "4"], "Detached AUTO")
            continue
        require(row[0] == "EDGE" and row[2] == site.level, "Mixed visit or unreviewed event")
        uid, family, model, ref, a, b = map(int, row[3:])
        require(ref in (0, 1) and a != b and (uid not in actors or
                (actors[uid] == (family, model) and (not ref or uid == 1))), "Wrong cast or channel")
        edges[uid].append((t, a, b))
        if uid in (c, 1):
            dispatch.append((t, uid, ref, a, b))
    report.update(auto=autos, speaker=edges[s], controller=edges[c], hero=edges[1])
    opened = [t for t, a, b in edges[s] if (a, b) == (2, 3)]
    if 0 < len(opened) <= len(site.captions) and edges[s][-1][1:] == (2, 3):
        report["pending_caption"] = dict(page=site.captions[len(opened)-1], opened=opened[-1])
    require(autos[:1] == [(site.lock, "SCENE", str(c), "1")] and
            edges[c+1][:1] == [(site.lock-1, 1, 2)] and
            edges[c+2][:1] == [(1, 1, 3 if site == HELIC else 2)], "Missing native cast or lock")
    start = [(1, c, 0, 1, site.entry), (1, 1, 1, 1, 14),
             (site.lock, c, 0, site.entry, 4), (site.lock, "SCENE")]
    if site == BATAM:
        require(end < ticks and dispatch == start and events[-1][0] == "BOUNDARY",
                "Missing Boat01 departure or premature release")
        finish = end
        released = end+1
    else:
        require(len(autos) == 2 and autos[1][1:] == ("END_SCENE", "111", "1")
                and len(edges[c]) == 3 and len(edges[1]) >= 4, "Missing Helic handback")
        finish = edges[c][-1][0]
        released = autos[1][0]
        returned = edges[1][2][0]
        require(finish <= returned <= released <= finish+1 and
                [e for e in dispatch if e[0] <= released] == start+[
                    (finish, 1, 0, 1, 10), (finish, c, 0, 4, 2),
                    (returned, 1, 0, 10, 2), (returned, 1, 1, 14, 4), (released, "END_SCENE")],
                "Wrong fixed hero return or premature END_SCENE")
        report["returned"] = returned
    require(ticks-released+1 >= TAIL, "Short post-scene window")
    captions = edges[s][1:1+len(site.captions)*2]
    tail = edges[s][1+len(captions):]
    require(edges[s][:1] == [(1, 1, 2)] and [r[1:] for r in captions] ==
            [(2, 3), (3, 2)]*len(site.captions) and site.lock < captions[0][0]
            and all(a[0] < b[0] for a, b in zip(captions, captions[1:]))
            and captions[-1][0] <= finish and tail in ([], [(finish, 2, 1), (finish, 1, 2)]),
            "Incomplete, repeated or out-of-order captions")
    windows = {p: (a[0], b[0]) for p, a, b in zip(site.captions, captions[::2], captions[1::2])}
    report.update(finish=finish, released=released, captions=windows)
    return windows


def contains(ops, pattern):
    return any(ops[i:i+len(pattern)] == pattern for i, op in enumerate(ops) if op == pattern[0])


def native(trace, site, end, report):
    calls = defaultdict(list)
    c, s = site.controller, site.speaker
    receipts, requests, polls = [], [], []
    previous = 1
    for level, stamp, actor, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        t, uid, r, v = map(int, (stamp, actor, rule, value))
        require(level == site.level and previous <= t <= end+1 and
                not name.startswith(("eProc_SetMainActor", "eProc_PlayerIsDead", "ECO_")),
                "Interrupted or foreign AI")
        previous = t
        if name.startswith("eProc_ChangeMap"):
            require((name, v) == EXIT, "Non-autosaving departure")
            requests.append((t, uid, r))
        if t > report["released"]:
            continue
        op = name, v
        ops = calls[t, uid, r]
        ops.append(op)
        if name in (HELD, "eCond_JustPressedBut"):
            require(v in (0, 1) and (not v or (uid, r, name) == (s, 1, HELD)),
                    "Unapproved button or skipped opening")
            if uid == s and name == HELD:
                require(r == 1, "Wrong speaker poll")
                polls.append((t, v))
                if v:
                    receipts.append((t, "answer"))
        if uid == s and r == 2 and name == CHANGE:
            # E2 (215) can also signal a different, superimposed actor.
            if not (site == BATAM and t == report["captions"][215][1] and ops[:3] == [DIFF, NO, YES]):
                receipts.append((t, "signal"))
        if uid == c and r == 3 and ops == [VALID, (BIT, 1), BIT_WRITE]:
            receipts.append((t, "ack"))
    report.update(requests=requests, answers=[t for t, v in polls if v])
    start = calls[site.lock, c, 1]
    require(SWITCH in start, "Missing controller entry")
    if site == HELIC:
        before = calls[2, c, 1]
        require(before[:1] == [(BIT, 1)] and before[-1:] == [WAIT] and start[0] == WAIT,
                "Missing Helic bit 28 and FrozenWait")
    else:
        # #14 evaluates !C124 when I5 starts. The lock is on the *next*
        # invocation, which resumes the same FrozenWait without retesting it.
        before = calls[1, c, 1]
        require(before[:4] == [(BIT, 1), ("eCond_IsInDemoMode", 0),
                               ("eCond_Not", 1), ("eCond_Et", 1)] and
                before[-1:] == [WAIT] and start[0] == WAIT,
                "Missing Batam !C124 or FrozenWait")
    return calls, receipts, polls


def pages(site, intervals, calls, receipts, polls, changes, report):
    """Read E5/E4 equality ladders and both independent BOOL journals.

    TextAffiche logs a call, not its literal result. Require the retail branch
    signatures, mailbox dispatch, page edges, wait writes and ordered clears.
    """
    c, s = site.controller, site.speaker
    require([kind for _, kind in receipts] == ["answer", "signal", "ack"]*len(site.holds),
            "Missing, duplicate or reordered page receipts")
    wait = {uid: [(t, up) for t, who, up in changes if who == uid] for uid in (c, s)}
    require(all([up for _, up in track] == [1, 0]*len(site.holds) for track in wait.values()),
            "Missing or extra speaker/controller wait")
    replies = report["replies"] = []
    expected_polls = []
    for page, (opened, closed) in intervals.items():
        begin = calls[opened, s, 1]
        close = calls[closed, s, 2]
        # Batam's first timed caption ends in E2, all others end in E1.
        close_branch = [DIFF, NO, YES] if page == 215 else [DIFF, YES]
        require(any(contains(calls[t, c, 3], CAPTION) for t in (opened-1, opened)) and
                contains(begin, MAIL) and contains(begin, [YES, SWITCH]) and TEXT in begin
                and close[:len(close_branch)] == close_branch and close[-1:] == [SWITCH],
                f"Missing controller request, speaker receive or completion on {page}")
        if page not in site.holds:
            continue
        i = len(replies)
        held, clear = [t for t, _ in wait[s][2*i:2*i+2]]
        waiting, consumed = [t for t, _ in wait[c][2*i:2*i+2]]
        answer, signal, ack = [t for t, _ in receipts[3*i:3*i+3]]
        following = intervals.get(page+1, (report["finish"],))[0]
        require(opened <= held < answer < signal < closed and opened <= waiting <= answer
                and signal <= ack < following and (clear, consumed) == (answer, ack),
                f"Misplaced hold, reply or acknowledgment on {page}")
        require(calls[held, s, 2] == [DIFF]+[NO]*4+[YES, TEXT] and
                contains(calls[waiting, c, 3], [TEXT, DIFF, *MATCH, NO, NO, YES]) and
                TEXT in calls[signal, s, 1] and
                calls[signal, s, 2] == [DIFF]+[NO]*3+[YES, BIT_WRITE],
                f"Wrong E5/E102/E4 dispatch on {page}")
        blocked = [VALID, (BIT, 0)]
        if site == HELIC:
            blocked *= 2
        require(all(calls[t, c, 3] == blocked for t in range(waiting+1, ack)) and
                calls[ack, c, 3] == [VALID, (BIT, 1), BIT_WRITE]+blocked[2:],
                f"Missing wait or wrong speaker bit-29 branch on {page}")
        expected_polls.extend((t, int(t == answer)) for t in range(held+1, answer+1))
        replies.append(dict(page=page, held=held, waiting=waiting, answer=answer, signal=signal, ack=ack))
    require(polls == expected_polls, "Unexpected, missing or repeated native poll")


def completion(site, calls, report):
    t = report["finish"]
    requests = report["requests"]
    if site == BATAM:
        # A second P86 can be evaluated after the first request. The AI log
        # records evaluation, not acceptance. Validate each caller separately.
        require(requests in ([(t, 14, 3)], [(t, 15, 2)], [(t, 14, 3), (t, 15, 2)]),
                "Missing, repeated or competing Boat01 request")
        for _, uid, r in requests:
            if uid == 14:
                # The E109 test follows 100..108 and 110..112.
                branch = [TEXT, DIFF, *MATCH]+[NO]*12+[
                    YES, ("eCond_IsValidText", 1), *SAVE, ("eProc_SetUsedExitIdentifier", -1), EXIT]
                require(contains(calls[t, uid, r], branch),
                        "Missing E109 text/exit selector")
            else:
                branch = [*MAIL, NO, NO, YES, ("eProc_SetBooleanInArray", -1), *SAVE, EXIT]
                require(contains(calls[t, uid, r], branch), "Missing #15 action 99 and 1108")
        return
    require(not requests, "Unexpected Helic departure")
    ops = calls[t, 111, 3]
    handback = [("eProc_ChangeComport", -1), ("eProc_ChangeComportReflex", -1), BIT_WRITE, BIT_WRITE]
    require(contains(ops, handback) and SWITCH in ops[ops.index(handback[0])+len(handback):] and
            contains(ops[:ops.index(handback[0])], [TEXT, DIFF, *MATCH, NO, NO, NO, NO, YES]) and
            ("eProc_ChangeMyComportAndMyReflex", -1) in calls[report["returned"], 1, 1],
            "Missing E104 and fixed hero recovery")
    # #112 bypasses 11 actions and 75 before selecting 99; the latter
    # has no waypoint placement. P139 is required even if Ray ran first.
    deaths = [tick for (tick, uid, _), seq in calls.items() if uid == 112 and KILL in seq]
    require(len(deaths) == 1, "Missing or duplicate #112 retirement before release")
    retired, = deaths
    dispatch = [*MATCH, ("eCond_IsPersoActive", 1), WRITE]
    # Plan 15 can send E99 after the final held caption, then E104 in
    # the next pass. Bind that earlier kill to the proxy write, following
    # speaker dispatch and exact I2->1->2 cleanup on the handback step.
    if retired == t-1:
        prior = calls[retired, 111, 3]
        require(report["captions"][214][1] < retired and
                report["speaker"][-2:] == [(t, 2, 1), (t, 1, 2)] and
                contains(prior, [*dispatch, ("eCond_Different", 0), ("eKeyWord_FinBoucle", -1),
                                 ("eCond_Ou", 1), *CAPTION]) and
                not contains(ops, dispatch), "Missing final E99 and speaker cleanup")
    else:
        require(t <= retired <= t+1 and contains(ops[:ops.index(handback[0])], dispatch),
                "Missing #112 action 99 dispatch")
    require(report["released"] == max(retired, report["returned"]) and
            calls[retired, 112, 1] == MAIL+[NO]*12+[YES, ("eProc_SendMusicRequest", -1), KILL],
            "Wrong #112 action 99, retirement or release")
    report["retired"] = retired


def flag(frame, key):
    word, bit = divmod(key-1, 32)
    return bool(int(frame["CELLS"][word]) & (1 << bit))


def party(site, frames, report):
    released = report["released"]
    for t, f in frames.items():
        health = hp(f)
        require(f["OWNERS"] == OWNERS and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["LIFE"] == ["0"]*5 and all(0 < health[i] <= health[i+4] for i in range(4))
                and f["WORLD"][3] == "0" and f["EGATE"] == ["0"], f"Lost party at {t}")
        locked = site.lock <= t < released
        require(f["SCENE"] == [str(int(locked))], f"Wrong scene at {t}")
        if locked or t == released and site == HELIC:
            require(f["SAMPLES"] == ["0"]*8 and f["KEYS"][:4] == ["0"]*4,
                    f"Control exposed on movie step {t}")
        if t < report["finish"]:
            require(not flag(f, site.key) and not flag(f, 1188), f"Replay eligibility at {t}")
        if site == HELIC and t > released+1:
            require(flag(f, site.key), "Missing Helic completion bit 1125")
    for reply in report["replies"]:
        f = frames[reply["answer"]]
        for uid, label in ((site.controller, "OLD_THX" if site == HELIC else "THX_Spielberg"),
                           (site.speaker, "THX_BlaBla")):
            require(ski_ride.active(ski_ride.entity(f, uid), ["Gen_Cinematique", label]),
                    f"Inactive or wrong actor #{uid} at reply")


def movement(trace, level, frames, base, stop):
    # MOVE1 samples before stepping the actor. Its input belongs to this
    # frame, its incoming position to the preceding WORLD in the same visit.
    last = {i: 0 for i in SEATS[1:]}
    leases = {}
    for row in rows(trace.with_suffix(".movement.log")):
        if row[0] != "MOVE1":
            continue
        t, seat, lease = map(int, row[1:4])
        require(len(row) == 14 and row[4] == level and seat in last and lease > 0
                and leases.setdefault(seat, lease) == lease, "Replaced guest actor")
        require(t == last[seat]+1 and base+t <= stop and
                row[5] == row[7] == frames[base+t]["KEYS"][seat-1] and
                not int(row[5]) & ~int(row[6]) and
                tuple(map(float, row[11:])) == pose(frames[base+max(1, t-1)])[seat-1],
                f"Missing or mismatched P{seat} movie step at {base+t}")
        last[seat] = t
    require(all(base+t == stop for t in last.values()) and len(set(leases.values())) == 3,
            "Incomplete guest steps or shared actor generation")
    return leases


def story(folder, site, frames, report):
    game = committed(folder)
    before = committed(folder/"initial") if site == BATAM else game
    require(before.revision == 1 and before.level == site.level and before.visited == (site.level,)
            and before.previous is None and before.entry is None and before.campaign_id == game.campaign_id,
            "Not an uninterrupted fresh start")
    expected = [f"Starting {site.level}", f"CAMPAIGN 1 {site.level} 1"]
    final = folder/"final"
    if site == BATAM:
        end = report["finish"]
        expected += ["Changing level Batam_20 -> Boat01", f"CAMPAIGN 2 Boat01 {end+1}"]
        require(game.revision == 2 and game.previous == site.level and game.level == BOAT and
                game.visited == (site.level, BOAT) and game.entry == (0, 0, 0), "Wrong committed Boat01 entry")
        for name, fields in (("exit-proof.txt", [site.level, BOAT, "0"]), ("transition.txt", [BOAT]),
                             ("transition-entry.txt", list(map(str, game.entry)))):
            require((folder/name).read_text(encoding="ascii").lower().split() ==
                    [str(end), *(v.lower() for v in fields)], f"Wrong native {name}")
        recovery = host.recovery_report(folder/"campaign.json", game)
        require(recovery.get("entry") == "primary" and not recovery["pending_ledger"]
                and not recovery["completed"], "Not a clean map-entry transfer")
        raw = transfer(folder, game, end)
        require(raw == (folder/"checkpoint-state.exit").read_bytes() ==
                (final/"checkpoint-state.entry").read_bytes(), "Native World transfer changed")
        lines = (final/"entry-update.log").read_text(encoding="ascii").splitlines()
        applied(lines, BOAT.lower(), raw)
        for field, line in zip(("FLAGS", "CELLS"), lines[4:]):
            require(line.split()[2:] == frames[end+1][field], f"Wrong Boat01 {field}")
        require([r for r in rows(final/"checkpoint.log")
                 if r[0] in ("ENTRY", "RESTORE", "REJECT", "PREVIEW", "REVISIT")] ==
                [["ENTRY", BOAT, "PLAYER"]], "Wrong native entry receipt")
        _, block = health_handoff.decode(raw, BOAT, end)
        health = hp(frames[end])
        require(block.presence == block.continuation == 15 and
                block.rows == tuple((i, health[i-1], health[i+3], 110, 12) for i in SEATS) and
                health == hp(frames[end+1]), "Unbound Boat01 health handoff")
        if (end, 15, 2) in report["requests"]:
            require(flag(frames[end+1], site.key), "Missing #15 bit 1108")
        report.update(entry=game.entry, revision=game.revision, health_epoch=block.epoch)
    log = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    require([s for s in log if s.startswith(("Starting ", "CAMPAIGN ", "Changing level ",
             "Session complete", "Team wipe", "Resuming "))] == expected+["Session complete"] and
            [s.split()[:6] for s in log if s.startswith("Online campaign ")] ==
            [["Online", "campaign", site.level, "visit", "1", "save"]], "Wrong Story sequence")


def socket_log(log, seat, site, frames, report, budget):
    require(next(log) == ["ID", str(seat)], "Wrong socket")
    hello = dict(TIMED=["1"], ROSTER=["15"], GENERATIONS=OWNERS, HEADING=["1"])
    levels = {1: [site.level]}
    released = report["released"]
    if site == BATAM:
        levels[released] = [BOAT, *map(str, report["entry"])]
    sent, votes = {}, []
    for t, f in frames.items():
        row = next(log)
        while row[0] != "LIFE":
            kind, *fields = row
            if kind in ("VOTE", "SKIP"):
                require(int(fields[0]) == t-1, f"Unpaired P{seat} vote")
                votes.append((kind, *map(int, fields)))
            elif kind == "INPUTT":
                n = len(sent)+1
                require(t <= released and fields == [str(n), "0", "0"], "Wrong idle heartbeat")
                sent[n] = (0, 0)
            elif kind == "LEVEL":
                require(fields[0] == str(t) and fields[1:] == levels.pop(t), "Wrong socket visit")
            elif kind != "NAME":
                require(t == 1 and fields == hello.pop(kind), "Wrong roster or subscription")
            else:
                require(t == 1, "Changed roster")
            row = next(log)
        life = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(not hello and t not in levels and sent.get(1) == (0, 0)
                and row == life_for_slot(life, seat).decode().split(), f"P{seat} missing LIFE or header")
        for kind in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                     "ACTIVE", "VEHICLE", "SAMPLE", "STATE", "WORLD"):
            if kind in ("FLAGS", "CELLS", "VEHICLE") and kind not in f:
                continue
            value = (["15"] if kind == "ACTIVE" else [f["SAMPLES"][2*seat-1]]
                     if kind == "SAMPLE" else f[kind])
            require(next(log) == [kind, str(t), *value], f"Divergent P{seat} {kind} at {t}")
        if seat == 2:
            require(next(log) == ["LEASE", str(t), *OWNERS] and
                    next(log) == ["DRIVERS", str(t), "15", *OWNERS, *OWNERS],
                    f"Replaced owner or connection at {t}")
        if t % 3 == 0 and t < min(budget, released+TAIL-1):
            source, mask = command(site, seat, t, released if t >= released else 0)
            n = len(sent)+1
            require(next(log) == ["INPUTT", str(n), str(mask), str(source)],
                    f"Wrong P{seat} command at {t}")
            sent[n] = (source, mask)
    require(not levels and next(log, None) is None, "Trailing socket data or incomplete visit")
    return sent, votes


def ballots(site, logs, accepted, marker, report):
    states = [r for r in logs[1] if r[0] == "VOTE"]
    # Advancing route.first may announce an outgoing reset before LEVEL.
    if site == BATAM and states[-1:] == [("VOTE", report["finish"], 1, 15, 0)]:
        active = states[:-1]
    else:
        active = states
    require(len(accepted) == 4 and [r[2:] for r in active] == [(1, 15, m) for m in VOTE_MASKS]
            and site.lock <= active[0][1] and active[-1][1] < report["released"], "Wrong audience or vote")
    sources = []
    for seat in SEATS:
        tag, *fields = accepted[seat-1]
        at, source, token, voter, generation, owner = map(int, fields)
        require(tag == "ACCEPT" and (token, voter, generation, owner) == (1, seat, seat, seat)
                and active[seat-1][1] < source <= at <= active[seat][1]
                and logs[seat] == states[:seat]+[("SKIP", source, token)]+states[seat:],
                f"Unbound P{seat} vote")
        sources.append(source)
    first = report["replies"][0]
    wait = max(first["held"], first["waiting"])
    answer = first["answer"]
    require(active[3][1] <= wait and wait+DELAY <= sources[-1] and active[-1][1] < answer
            and marker == [[str(answer-1), "1", site.level, "15"]],
            "Missing three-vote hold, delayed fourth vote or native approval")
    report["votes"] = dict(sources=sources, unanimous=active[-1][1], applied=answer-1)


def delivery(folder, site, frames, report, budget):
    writes = {i: deque() for i in SEATS}
    received, commits = relay_inputs(folder, OWNERS, writes=writes)
    polls = mailboxes(folder, len(frames), complete=True, writes=writes)
    logs = {}
    released = report["released"]
    for i in SEATS:
        sent, logs[i] = socket_log(rows(folder/f"p{i}.log", socket=True), i, site, frames, report, budget)
        require(sent == {n: (src, key) for n, (src, key, _) in received[i].items()} and
                all(at <= len(frames) for _, _, at in received[i].values()) and
                any(24 <= src < 42 and commits.get((i, n), (0,))[1:] == (i, DIRECTIONS[i-1])
                    and src <= commits[i, n][0] < 60 for n, (src, _) in sent.items()),
                f"Missing P{i} relay sends or masked challenge")
        last = walked = recovered = 0
        for t, f in frames.items():
            gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
            key = int(f["KEYS"][i-1])
            poll = polls.get((t, i))
            if t <= site.lock:
                require(t == i == 1 and poll is None or isinstance(poll, tuple) and poll[1:] == (0, 0),
                        f"Non-neutral P{i} incoming poll at {t}")
            if site.lock < t < released or (site == HELIC and t == released):
                require(poll is None, f"P{i} movie poll at {t}")
            if t >= released and not seq:
                require(not isinstance(poll, tuple) or poll[1:] == (0, 0),
                        f"Unreported P{i} incoming sample at {t}")
            if seq:
                at, lease, mask = commits[i, seq]
                src, raw = sent[seq]
                require(t >= released and gen == lease == i and last <= seq and poll == (seq, gen, key)
                        and 0 < src <= at < t <= src+15 and raw == mask == key
                        and (site != BATAM or src >= released), f"Unbound P{i} control at {t}")
                last = seq
                recovered += src >= released
                walked += bool(key)
            else:
                require(not gen and not key and t < released+15, f"Missing P{i} recovery at {t}")
        require(recovered >= 60 and (walked >= 9 if site == HELIC else not walked),
                f"Incomplete P{i} control recovery")
    ballots(site, logs, list(rows(folder/"accepted.log")),
            list(rows(folder/"votes/skip-applied.txt")), report)
    decision = f"{report['votes']['unanimous']} 1 {site.level} 15 1 2 3 4"
    require((folder/"votes/decision.log").read_bytes() == (decision+"\n").encode("ascii") and
            (folder/"votes/audience.log").read_bytes() == (decision+" 1 2 3 4\n").encode("ascii"),
            "Missing or stale generation-bound approval")


def verify(folder, site, frames, report, budget):
    traces = sorted(folder.glob("*.trace"))
    require(traces, "Missing source visit")
    trace = traces[0]
    intervals = timeline(list(rows(trace)), site, len(frames), report)
    end = report["finish"] if site == BATAM else len(frames)
    require(len(traces) == (2 if site == BATAM else 1), "Unexpected visit count")
    for i, path in enumerate(traces):
        level, base, stop = (BOAT, end, len(frames)) if i else (site.level, 0, end)
        clocks(path, level, base, stop)
        life = list(rows(path.with_suffix(".life.log")))
        require(life and not any(r[0] in ("DEATH", "WIPE", "UNOWNED") for r in life), "Interrupted life")
    if site == BATAM:
        dest = list(rows(traces[1]))
        require(dest[:1] == [["VISIT", "1", BOAT]] and all(r[0] == "EDGE" and r[2] == BOAT
                and 1 <= int(r[1]) <= len(frames)-end+1 for r in dest[1:]), "Interrupted Boat01 visit")
        require([r[1:] for r in dest[1:] if r[3] == "1"][:4] == [
            [str(t), BOAT, "1", "0", "0", *edge.split()] for t, edge in
            ((1, "1 1 14"), (7, "0 1 46"), (7, "0 46 3"), (7, "1 14 3"))] and
            all(math.dist(xyz, SPAWN[BOAT]) < .02 for xyz in pose(frames[end+1])),
            "Missing Boat01 spawn or fixed hero startup")
    calls, receipts, polls = native(trace, site, end, report)
    changes = [v for row in rows(trace.with_suffix(".interaction.log")) if (v := wait_change(site, row))]
    pages(site, intervals, calls, receipts, polls, changes, report)
    completion(site, calls, report)
    party(site, frames, report)
    report["guest_leases"] = movement(trace, site.level, frames, 0, end)
    if site == BATAM:
        report["arrival_leases"] = movement(traces[1], BOAT, frames, end, len(frames))
    story(folder, site, frames, report)
    delivery(folder, site, frames, report, budget)


def inspect(folder):
    folder = Path(folder)
    report = dict(passed=False, scope=SCOPE)
    try:
        plan = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
        site = SITES[plan["level"]]
        require(plan == dict(manifest(site, plan["ticks"], plan["host"]), files=inventory(folder))
                and (folder/DIAGNOSTIC).read_text(encoding="ascii") == SCOPE+"\n"
                and not (folder/"final/transition.txt").exists()
                and not any((d/name).exists() for d in (folder, folder/"final") for name in
                            (*FORBIDDEN, "restore.txt", "restore-result.txt", "restore-previous.txt")),
                "Changed or interrupted opening capture")
        frames = host_frames(folder)
        report.update(level=site.level, host=plan["host"], ticks=len(frames))
        require(len(frames) <= plan["ticks"], "Exceeded requested budget")
        verify(folder, site, frames, report, plan["ticks"])
        report["passed"] = True
    except (OSError, ValueError, TypeError, KeyError, IndexError, StopIteration) as exc:
        report["error"] = str(exc) or type(exc).__name__
    return report


def audit(folder):
    result = inspect(folder)
    require(result["passed"], result.get("error"))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = cli.add_mutually_exclusive_group(required=True)
    source.add_argument("--capture", "--audit", type=Path)
    source.add_argument("--record", choices=SITES)
    source.add_argument("--layout", action="store_true")
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--diagnose", action="store_true")
    args = cli.parse_args()
    if args.ticks is not None and not args.record:
        cli.error("--ticks requires --record")
    if args.layout:
        layout()
    else:
        result = inspect(args.capture or record(args.record, 6000 if args.ticks is None else args.ticks))
        print(json.dumps(result, indent=2))
        if not result["passed"] and not args.diagnose:
            raise SystemExit(1)
