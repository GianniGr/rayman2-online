"""Four-seat Ski_10 Story diagnostic, from fresh entry through the #21 gate.

python -B -m qa.ski_rescue --layout
python -B -m qa.ski_rescue --capture PATH [--diagnose]
python -B -m qa.ski_rescue --record [--ticks 5400]

Only --record starts a private host. This tests a fresh map, not an earned
campaign transfer, guest rendering, or the later mount. Direct runs use ski_entry.
"""
import argparse
import asyncio
from collections import defaultdict, deque
from functools import partial
import json
import os
from pathlib import Path
import re
import shutil
import tempfile
from unittest.mock import patch

from net import host
from net.campaign import Campaign, campaign_writer
from qa import ski_entry as entry, ski_profiles as ski, ski_ride as ride
from qa.astro_route import mailboxes, relay_inputs
from qa.ending_handoff import DIAGNOSTIC, FORBIDDEN, RULES, digest, inventory
from qa.grapple_script import ROOT, require
from qa.guide_guests import observe_votes
from qa.mask_handoff import EXE, VOTE_MASKS
from qa.shell_flight import SEATS, host_frames, hp, pose, rows
from qa.ski_entry import BIT, CHANGE, HELD, MAP, PROFILE
from qa.ski_landing import movie_input


# #57 receives E98. The post-gate #27 skier is outside this proof.
WATCH = "1,21,54,55,56,57,58,83"
MODE = "story-ski-rescue"
SCOPE = "Fresh Ski_10 Story diagnostic through #21; no campaign transfer credit."
VALID = ("eCond_IsValidObject", 1)
WRITE = ("eProc_SetHitPointsMax", -1)
MAIL = [("eFunc_GetHitPointsMax", -1), ("eCond_Different", 1), WRITE]
SWITCH = ("eProc_ChangeMyComport", -1)


def layout():
    entry.layout()
    data = ski.image(ski.levels(), PROFILE)
    proxy = ski.Script(data, (0xe48d, 57, 25, 33, "SDZ_Actor2"), 2, 72, 14)
    partner = ski.Script(data, (0xda9d, 56, 24, 32, "SDZ_SerpentSkiCine"), 2, 28, 7)
    movie = ski.Script(data, (0xd7f5, 55, 23, 31, "SDZ_THX"), 9, 4147, 120)
    for slot in (4, 8):
        require(movie.word(movie.ptr(movie.mem+slot)+100) == movie.word(0xe48d+12), "Wrong #57 proxy")
    # AI logs expose the condition results but not their literal operands.
    for actor, index, misses, action in ((partner, 141, 13, 99), (proxy, 293, 20, 98)):
        rule = actor.rule(2)
        tests = [i for i in range(index+1) if ski.node(data, rule+8*i)[1:] == (1, 4)]
        require(len(tests) == misses+1 and tests[-1] == index and
                ski.node(data, rule+8*(index+2))[1:] == (12, action), "Wrong rescue dispatch")
    ski.check(data, partner.rule(2)+157*8, (16, 4, 139), (17, 0, 11))
    ski.check(data, proxy.rule(2)+297*8, (23, 4, 200), (24, 23, ski.HERO))
    ski.check(data, movie.rule(4, 3)+219*8, (10, 4, 67), (11, 23, ski.HERO), (11, 28, 0x2280c4c),
              (10, 4, 68), (11, 23, ski.HERO), (11, 28, 0x229023c))


def ballot(seat, t, frame, status, waiting):
    """Make the minority interval observable. Only P4 follows the native wait."""
    if not status or not (status[0] < t and status[1] > 0 and frame["SCENE"] == [str(status[1])]
                          and status[2:] == (15, VOTE_MASKS[seat-1])):
        return False
    return seat != 4 or (t in waiting and min(waiting)+15 <= t)


def record(ticks=5400):
    return record_story(ticks, MODE, SCOPE)


def record_story(ticks, mode, scope, **stream_options):
    require(type(ticks) is int and 48 <= ticks <= 9000, "Use 48..9000 ticks")
    layout()
    plan = dict(mode=mode, level=MAP, entry_revision=7, ticks=ticks, players=4, watch=WATCH,
                host=digest(EXE), rules=digest(RULES), sna=PROFILE.digest)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix=f"diagnostic-{mode.partition('story-')[2]}-", dir=base))
    print(scope, folder, flush=True)
    (folder/DIAGNOSTIC).write_text(scope+"\n", encoding="ascii")
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    save = folder/"campaign.json"
    with tempfile.TemporaryDirectory(prefix="oso-ski-rescue-") as tmp:
        work = Path(tmp)
        env.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder))
        # Story strips inherited diagnostics. Attach this visit's passive
        # observers to the sanitized child, preserving its own health epoch.
        original = host.engine_environment

        def watch(*args, **kwargs):
            child = original(*args, **kwargs)
            child.update(OSO_INPUT_AUDIT=str(folder), OSO_AI_WATCH=WATCH,
                         OSO_SHOT_LOG=str(folder/"shot.log"))
            return child

        with patch.dict(os.environ, env, clear=True), campaign_writer(save), \
                patch.object(host, "engine_environment", watch), \
                (folder/"accepted.log").open("x", encoding="ascii") as log, observe_votes(log):
            run = ride.session(work, folder, ticks, PROFILE, "neutral", story=save,
                               stream_fn=partial(entry.stream, ballot=ballot, work=work, **stream_options))
            asyncio.run(asyncio.wait_for(run, 120+ticks/15))
        for name in FORBIDDEN:
            if (work/name).is_file():
                shutil.copyfile(work/name, folder/name)
    require(digest(EXE) == plan["host"], "Host changed")
    plan["files"] = inventory(folder)
    (folder/"handoff.json").write_text(json.dumps(plan, indent=2), encoding="ascii")
    return folder


def timeline(trace, frames, arm):
    """Read the actual #21 edge; the mounted challenge is a separate test."""
    events = list(rows(trace))
    require(events[:1] == [["VISIT", "1", MAP]] and
            all(r[0] in ("EDGE", "AUTO", "REMOVED", "RETIRED") for r in events[1:]),
            "Mixed visit, forced event or unexpected dispatch")
    actors = {1: (0, 0), 21: (12, 15), 54: (18, 22), 55: (23, 31),
              56: (24, 32), 57: (25, 33), 58: (23, 34)}
    edges = defaultdict(list)
    auto = arm["auto"] = []
    last = 1
    for row in events[1:]:
        if row[0] == "AUTO":
            _, stamp, event, owner, token = row
            auto.append((int(stamp), event, int(owner), int(token)))
            continue
        if row[0] != "EDGE":
            continue
        t, uid, family, model, channel, a, b = map(int, [row[1], *row[3:]])
        require(row[2] == MAP and last <= t <= len(frames)+1 and channel in (0, 1)
                and (uid not in actors or actors[uid] == (family, model)), "Wrong native edge")
        last = t
        edges[uid, channel].append((t, a, b))
    snake = arm["serpent_edges"] = edges[21, 0]
    starts = [t for t, a, b in snake if (a, b) == (3, 2)]
    if starts:
        arm["start"] = starts[0]
    return events, edges


def scene(events, edges, arm, *, dock=False):
    proof = arm["entry"]
    dialogue = proof["dialogue"]
    first, = dialogue["opened"]
    end, = dialogue["ended"]
    require(len(arm["auto"]) == 2, "Expected exactly one #55 AUTO pair")
    opened, closed = arm["auto"]
    token, stop = opened[3], closed[0]
    require(0 < token <= first and opened == (first, "SCENE", 55, token)
            and closed == (stop, "END_SCENE", 55, token)
            and first < end <= stop and (dock or stop < proof["reached"]["fire_21"]), "Unpaired #55 movie")
    hit = proof["cage"]["hit"]
    require(edges[55, 0] == [(1, 1, 6), (first, 6, 4), (end, 4, 2)]
            and [e for e in edges[54, 0] if e[0] == hit][-2:] == [(hit, 3, 7), (hit, 7, 8)]
            and edges[56, 0] == [(1, 1, 2)] and edges[57, 0][:1] == [(first-1, 1, 2)]
            and hit < first-1, "Missing #54 award, proxy or normal #55 playback")
    require(len(edges[58, 0]) == 25 or edges[58, 0][25:] == [(end, 2, 1), (end, 1, 2)],
            "Extra speaker cycles")
    require(all(next((b for t, _, b in reversed(edges[1, channel]) if t < first), None) == dest
                for channel, dest in ((0, 2), (1, 4))), "Wrong fixed hero at rescue lock")
    # E104 changes the fixed hero's intelligence and reflex before #55
    # leaves I4. Only that hero's R14 -> R4 dispatches END_SCENE.
    relevant = []
    for i, row in enumerate(events):
        if row[0] == "AUTO":
            relevant.append((int(row[1]), row[2]))
            caller = ["55", "23", "31", "0", "6", "4"] if row[2] == "SCENE" else [
                "1", "0", "0", "1", "14", "4"]
            require(events[i-1] == ["EDGE", row[1], MAP, *caller],
                    "Unbound automatic dispatch")
        if row[0] == "EDGE" and first <= int(row[1]) <= stop and row[3] in ("1", "55"):
            relevant.append((int(row[1]), *map(int, (row[3], *row[6:]))))
    require(relevant == [(first, 55, 0, 6, 4), (first, "SCENE"),
                         (end, 1, 0, 2, 10), (end, 1, 1, 4, 14), (end, 55, 0, 4, 2),
                         (stop, 1, 0, 10, 2), (stop, 1, 1, 14, 4), (stop, "END_SCENE")],
            "Wrong fixed hero I10/R14 handback or premature release")
    require(len([e for e in edges[21, 0] if e[2] == 2]) == (0 if dock else 1), "Unexpected #21 gate")
    return first, stop, token


def native(trace, arm, *, through=None):
    """Keep row order even when answer, E4 and first-branch clear share a tick."""
    proof = arm["entry"]
    dialogue = proof["dialogue"]
    start = through if through is not None else arm["start"]
    end, = dialogue["ended"]
    activated, = proof["activate"]
    ops = defaultdict(list)
    replies, no, blocked = [], [], []
    last = 1
    for level, stamp, actor, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        t, uid, r, v = map(int, (stamp, actor, rule, value))
        require(level == MAP and last <= t, "Reordered or foreign AI")
        last = t
        if t > start:
            break
        require(not name.startswith(("eProc_SetMainActor", "eProc_PlayerIsDead", "eProc_ChangeMap")),
                "Interrupted entry")
        if uid not in (54, 55, 56, 57, 58):
            continue
        call = ops[t, uid, r]
        call.append((name, v))
        if uid == 58 and name == HELD:
            require(r == 1 and v in (0, 1), "Wrong held poll")
            if v:
                replies.append((t, "answer"))
            else:
                no.append(t)
        if uid == 58 and name == CHANGE and r == 2:
            require(v == -1, "Invalid speaker write")
            replies.append((t, "signal"))
        if (uid, r) == (55, 3):
            if call == [VALID, (BIT, 1), (CHANGE, -1)]:
                replies.append((t, "clear"))
            if call == [VALID, (BIT, 0), VALID, (BIT, 0)]:
                blocked.append(t)
    require([kind for _, kind in replies] == ["answer", "signal", "clear"]*6,
            "Expected six ordered held answers, E4 signals and first-branch clears")
    pages = dialogue["speaker"][1:25]
    receipt = []
    for i in range(6):
        enter, leave, following = [e[0] for e in pages[10+i*2:13+i*2]]
        answer, signal, ack = [t for t, _ in replies[3*i:3*i+3]]
        require(enter < answer <= signal <= leave and signal <= ack <= following and
                ops[ack, 55, 3] == [VALID, (BIT, 1), (CHANGE, -1), VALID, (BIT, 0)],
                f"Invalid or ambiguous #55 d5 clear on {173+i}")
        receipt.append(dict(page=173+i, answer=answer, signal=signal, ack=ack))
    arm["replies"] = receipt
    hit = proof["cage"]["hit"]
    require((CHANGE, -1) in ops[hit, 54, 2] and SWITCH in ops[hit, 54, 2]
            and ("eProc_SetBooleanInArray", -1) in ops[hit, 54, 1], "Missing cage award")
    handback = [WRITE, WRITE, ("eProc_ChangeComport", -1), ("eProc_ChangeComportReflex", -1), SWITCH]
    require(activated in (end, end+1) and pages[-1][0] <= end and
            [op for op in ops[end, 55, 3] if op in handback] == handback,
            "Missing tail dispatch or E104 hero recovery")
    # Neither a max-HP write alone nor an arbitrary ActivateObject proves the
    # selected branch. Match each receiver's retail equality ladder.
    def branch(misses):
        return MAIL + [("eCond_Equal", 0)]*misses + [("eCond_Equal", 1)]

    # #56 ends action 99 by retiring its cinematic double (P139 self).
    require(ops[activated, 56, 1] == branch(13) + [VALID, ("eProc_ActivateObject", -1),
                                                 ("eCond_IsValidObject", 0), ("eProc_KillPerso", -1)],
            "Missing #56 action 99")
    placement = branch(20) + [("eProc_FixePositionPerso", -1)]
    placed = [t for t in (end, end+1) if ops[t, 57, 1][:len(placement)] == placement]
    require(len(placed) == 1, "Missing #57 action 98")
    arm["signals"] = {"99": activated, "98": placed[0]}
    return no, blocked


def party(frames, arm, *, dock=False):
    first, stop, token = arm["scene"]
    hit = arm["entry"]["cage"]["hit"]
    awake = arm["entry"]["active_serpent"]
    for t, frame in frames.items():
        if not dock and t > arm["start"]:
            break
        health = hp(frame)
        require(frame["OWNERS"] == ["1", "2", "3", "4"] and frame["STATE"][3] == "1"
                and frame["EXTRA"][0] == "12" and frame["LIFE"] == ["0"]*5
                and all(0 < health[i] <= health[i+4] for i in range(4))
                and frame["WORLD"][3] == "0" and frame["EGATE"] == ["0"]
                and frame["KEYS"][0 if dock else 1] == "0" and frame["KEYS"][2:4] == ["0"]*2
                and frame.get("VEHICLE") == (None if not dock and t == arm["start"] else ["0"]*19),
                f"Invalid party at {t}")
        require(frame["SCENE"] == [str(token if first <= t < stop else 0)], f"Wrong SCENE at {t}")
        if first <= t <= stop:
            require(frame["KEYS"][:4] == ["0"]*4 and frame["SAMPLES"] == ["0"]*8,
                    f"Exposed movie input at {t}")
        require(bool(int(frame["CELLS"][26]) & (1 << 19)) == (t >= hit), "Wrong World cage key 852")
        snake = ride.entity(frame, 21)
        require(snake and snake[1:3] == ride.SERPENT and ride.active(snake, ride.SERPENT) == (t >= awake),
                f"Wrong #21 activation at {t}")


def votes(folder, frames, arm, logs, no, blocked):
    first, stop, token = arm["scene"]
    accepted = list(rows(folder/"accepted.log"))
    require(len(accepted) == 4, "Missing four accepted votes")
    statuses = [row for row in logs[1] if row[0] == "VOTE"]
    require([r[2:] for r in statuses] == [(token, 15, mask) for mask in VOTE_MASKS]
            and first <= statuses[0][1] and statuses[-1][1] < stop, "Missing unanimous vote")
    sources = []
    for seat in SEATS:
        log = logs[seat]
        tag, *fields = accepted[seat-1]
        at, source, movie, voter, generation, owner = map(int, fields)
        require(tag == "ACCEPT" and (movie, voter, generation, owner) == (token, seat, seat, seat)
                and statuses[seat-1][1] < source <= at <= statuses[seat][1]
                and log == statuses[:seat]+[("SKIP", source, token)]+statuses[seat:]
                and ballot(seat, source, frames[source], statuses[seat-1][1:], set(no)),
                f"Divergent votes or unbound P{seat} decision")
        sources.append(source)
    answer = arm["replies"][0]["answer"]
    enter = arm["entry"]["dialogue"]["speaker"][11][0]
    require(any(enter < t < sources[3] and statuses[3][1] <= t and t in blocked for t in no),
            "No blocked #55/#58 hold under three votes")
    require(statuses[-1][1] < answer and list(rows(folder/"skip-applied.txt")) ==
            [[str(answer-1), str(token), MAP, "15"]], "Wrong native approval at first hold")
    arm["votes"] = dict(sources=sources, unanimous=statuses[-1][1], applied=answer-1)


def delivery(folder, frames, arm, *, commands=None, heading_seat=1, through=None):
    if commands is None:
        pilot = entry.Approach(revision=7)
        commands = {0: (ride.IDLE, 0)}
        for t, f in frames.items():
            command = pilot.command(t, f)
            if t % 3 == 0 and t < len(frames):
                commands[t] = command
    writes = {i: deque() for i in SEATS}
    received, commits = relay_inputs(folder, frames[1]["OWNERS"], writes=writes)
    polls = mailboxes(folder, len(frames), complete=True, writes=writes)
    logs = {i: [] for i in SEATS}
    for i in SEATS:
        sent = ride.peer_check(folder/f"p{i}.log", i, MAP, frames, commands, ballots=logs[i],
                               heading_seat=heading_seat)
        require(sent.keys() == received[i].keys() and all(sent[n] == (key, src)
                and at <= len(frames) for n, (src, key, at) in received[i].items()),
                f"Unbound P{i} relay sends")
        for t in range(1, (through if through is not None else arm["start"])+1):
            f = frames[t]
            gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
            actual = seq, gen, int(f["KEYS"][i-1])
            poll = polls.get((t, i))
            if movie_input(t, arm["scene"], poll, actual):
                continue
            if not isinstance(poll, tuple) or not poll[1]:
                require(t < 10 and actual == (0, 0, 0) and
                        (t == i == 1 or isinstance(poll, tuple) and not poll[2]), f"Missing P{i} read at {t}")
                continue
            n, g, key = poll
            at, owner, raw = commits[i, n]
            mask, source = sent[n]
            require(g == owner == i and key == raw == mask and 0 < source <= at < t <= source+9
                    and (t == arm["scene"][0] or actual == poll), f"Wrong P{i} sample at {t}")
    return logs


def verify(folder, frames, arm):
    trace, = folder.glob("*.trace")
    events, edges = timeline(trace, frames, arm)
    entry.entry(folder, frames, arm, shared=True)
    arm["scene"] = scene(events, edges, arm)
    no, blocked = native(trace, arm)
    party(frames, arm)
    leases, resumed = {}, set()
    first, stop, _ = arm["scene"]
    held = {i: first for i in SEATS[1:]}
    parked = pose(frames[first])
    for row in rows(trace.with_suffix(".movement.log")):
        if row[0] != "MOVE1":
            continue
        t, seat, lease = map(int, row[1:4])
        if t > arm["start"]:
            break
        require(seat in held and row[4] == MAP and row[5] == row[7] == "0" and lease > 0,
                f"Unexpected guest step at {t}")
        if t <= first:
            if t >= arm["entry"]["cage"]["hit"]:
                require(leases.get(seat) == lease, f"Replaced P{seat} actor at break")
            leases[seat] = lease
        elif t <= stop:
            # The actors still evaluate idle animation. Require every step
            # to agree with the original ground position, lease and wire.
            require(t == held[seat]+1 and leases.get(seat) == lease and row[9] == "1"
                    and tuple(map(float, row[11:])) == parked[seat-1] == pose(frames[t])[seat-1],
                    f"Displaced or missing P{seat} during movie at {t}")
            held[seat] = t
        else:
            require(leases.get(seat) == lease, f"Replaced P{seat} actor")
            resumed.add(seat)
    require(all(t == stop for t in held.values()), "Missing parked movie steps")
    require(resumed == {2, 3, 4}, "Guests did not recover after the hero")
    arm["guest_leases"] = leases
    clock = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(clock == [["LEVEL", str(t), str(t), MAP] for t in frames], "Broken native/wire clock")
    votes(folder, frames, arm, delivery(folder, frames, arm), no, blocked)


def inspect(folder):
    return inspect_story(folder, MODE, SCOPE, verify)


def inspect_story(folder, mode, scope, check):
    folder = Path(folder)
    report = dict(passed=False, scope=scope)
    try:
        plan = json.loads((folder/"handoff.json").read_bytes())
        require(isinstance(plan, dict) and plan["mode"] == mode and plan["level"] == MAP
                and plan["entry_revision"] == 7 and plan["watch"] == WATCH and plan["players"] == 4
                and plan["sna"] == PROFILE.digest and plan["rules"] == digest(RULES)
                and re.fullmatch("[0-9a-f]{64}", plan["host"])
                and type(plan["ticks"]) is int and 48 <= plan["ticks"] <= 9000
                and (folder/DIAGNOSTIC).read_text(encoding="ascii") == scope+"\n"
                and not any((folder/name).exists() for name in FORBIDDEN[1:])
                and plan["files"] == inventory(folder), "Invalid or modified Ski_10 Story capture")
        game = Campaign(folder/"campaign.json", None, inspect=True)
        require(game.campaign_id and game.level == MAP and game.revision == 1 and not game.previous
                and not game.entry and game.visited == (MAP,), "Not a fresh campaign diagnostic")
        frames = host_frames(folder)
        require(len(frames) == plan["ticks"], "Incomplete capture")
        check(folder, frames, report)
        report["passed"] = True
    except (OSError, ValueError, KeyError, TypeError, IndexError) as exc:
        report["error"] = str(exc)
    return report


def audit(folder):
    result = inspect(folder)
    require(result["passed"], result.get("error"))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = cli.add_mutually_exclusive_group(required=True)
    source.add_argument("--capture", type=Path)
    source.add_argument("--record", action="store_true")
    source.add_argument("--layout", action="store_true")
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--diagnose", action="store_true")
    args = cli.parse_args()
    if args.ticks is not None and not args.record:
        cli.error("--ticks requires --record")
    if args.layout:
        layout()
        print("Verified Ski_10 entry, rescue cast, actions 99/98 and hero return")
    else:
        result = inspect(args.capture or (record() if args.ticks is None else record(args.ticks)))
        print(json.dumps(result, indent=2))
        if not result["passed"] and not args.diagnose:
            raise SystemExit(1)
