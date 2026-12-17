"""Ski_10 Story diagnostic: interrupt #55 between held replies 173 and 174.

python -B -m qa.ski_audience --record [--ticks 5400]
python -B -m qa.ski_audience --capture PATH

Only --record starts a private host. P4 closes a claimed socket, waits for
the next held page, then resumes the reservation. No earned transfer credit.
"""
import argparse
import asyncio
from collections import defaultdict, deque
from contextlib import ExitStack
import json
import os
from pathlib import Path
import re
import shutil
import tempfile
from unittest.mock import patch

from net import host, server
from net.campaign import Campaign, campaign_writer
from net.client import Client
from qa import ski_entry as entry, ski_rescue as rescue, ski_ride as ride
from qa.ending_handoff import DIAGNOSTIC, FORBIDDEN, RULES, digest, inventory
from qa.grapple_script import ROOT, require
from qa.guide_guests import observe_votes
from qa.mask_handoff import EXE, VOTE_MASKS
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows
from qa.ski_entry import MAP, PROFILE
from qa.ski_landing import movie_input, native_polls


MODE = "story-ski-audience"
SCOPE = "Fresh Ski_10 Story diagnostic: P4 reserved resume and reapproval through #21."
OWNERS = (1, 2, 3, 4)
AWAY = (1, 2, 3, 0)
BACK = (1, 2, 3, 5)
EPOCHS = (OWNERS, AWAY, BACK)
HOLD = 30  # #58 can start polling well before #55 reaches its blocking branch.
MINORITY = 15


def observe_markers(log):
    """Journal only successful atomic publications, including the revocations."""
    original = server.publish
    tracking = False

    async def publish(path, *args, **kwargs):
        nonlocal tracking
        wrote = await original(path, *args, **kwargs)
        if wrote and (path.name in ("ski-vote.txt", "skip.txt")
                      or tracking and path.name == "drivers.txt"):
            print(path.name, args[0], file=log, flush=True)
            if path.name == "ski-vote.txt":
                tracking = True
        return wrote

    return patch.object(server, "publish", publish)


class Audience:
    def __init__(self, work):
        self.work = work
        self.resume = asyncio.Event()
        self.request = None

    async def play(self, peer, folder, ticks, profile, arm):
        if peer.slot != 4:
            try:
                await self.stream(peer, folder, ticks)
            finally:
                if peer.slot == 2:
                    self.resume.set()  # also finish a failed, stalled visit
            return
        address, port = peer.writer.get_extra_info("peername")
        if not await self.stream(peer, folder, ticks):
            return
        await peer.close()  # no LEAVE: keep the original reservation
        await self.resume.wait()
        if self.request is None:
            return
        require(peer.token, "Missing P4 reservation")
        fresh = await Client.connect(f"{address}:{port}", resume=peer.token)
        try:
            require(fresh.slot == 4 and fresh.token and fresh.token != peer.token, "Wrong P4 resume")
            await self.stream(fresh, folder, ticks, returning=True)
        finally:
            await fresh.close()

    async def stream(self, peer, folder, ticks, returning=False):
        seat = peer.slot
        pilot = entry.Approach(revision=7)
        status = ai = None
        voted = timed = started = reset = False
        waiting, frame = set(), {}
        name = "p4-return.log" if returning else f"p{seat}.log"
        with ExitStack() as stack, (folder/name).open("xb") as out:
            out.write(f"ID {seat}\n".encode())
            peer.writer.write(ride.SUBSCRIBE + b"VOTES\n")

            async def send(t=0, keys=ride.IDLE, heading=0):
                peer.seq += 1
                axis = f" {heading}" if seat == 1 and heading else ""
                row = f"INPUTT {peer.seq} {keys[seat-1]} {t}{axis}\n".encode()
                peer.writer.write(row)
                out.write(row)
                await peer.writer.drain()

            await send()
            while True:
                try:
                    line = peer._line()
                    raw = await line if started else await asyncio.wait_for(line, .05)
                except asyncio.TimeoutError:
                    await send()
                    continue
                if not raw:
                    return False
                require(not raw.startswith(b"TOKEN "), "Unexpected token after handshake")
                out.write(raw)
                kind, stamp, *fields = raw.decode("ascii").split()
                timed |= raw == b"TIMED 1\n"
                if kind == "VOTE":
                    status = tuple(map(int, (stamp, *fields)))
                    if status[2:] == (7, 0):
                        voted = False
                        reset = True
                if not timed or kind not in SHARED | {"VEHICLE"}:
                    continue
                frame[kind] = fields
                if kind != "WORLD":
                    continue
                started = True
                t = int(stamp)
                if seat == 2:
                    drivers = (self.work/"drivers.txt").read_bytes().strip()
                    out.write(b"DRIVERS %d %s\n" % (t, drivers))
                if (seat == 4 and not returning) or (seat == 2 and not self.resume.is_set()):
                    if ai is None:
                        trace, = folder.glob("*.trace.ai")
                        ai = stack.enter_context(trace.open("rb"))
                    entry.read_prompts(ai, t, waiting)
                if seat == 4 and not returning and voted and status[2:] == (15, 15):
                    # The native marker is written only at the actual held
                    # press. Allow E4 and the first-branch clear to follow.
                    path = self.work/"skip-applied.txt"
                    if path.exists():
                        applied = path.read_bytes().split()
                        if applied and t >= int(applied[0])+5:
                            out.write(f"CLOSE {t}\n".encode())
                            return True
                if (seat == 2 and not self.resume.is_set() and status and status[2:] == (7, 0)
                        and drivers.split()[0] == b"7" and t >= status[0]+HOLD
                        and all(n in waiting for n in range(t-HOLD+1, t+1))):
                    out.write(f"RESUME_AT {t}\n".encode())
                    self.request = t
                    self.resume.set()
                command = pilot.command(t, frame) if seat == 1 else (ride.IDLE, 0)
                if t % 3 == 0 and t < ticks:
                    await send(t, *command)
                if not voted and t < ticks and status:
                    if returning:
                        ready = (status[2:] == (15, 7) and t >= status[0]+MINORITY
                                 and frame["SCENE"] == [str(status[1])] and status[1] > 0)
                    else:
                        ready = rescue.ballot(seat, t, frame, status, waiting)
                        # The relay can announce the reset to P1 at the last
                        # pre-resume WORLD. Let P4 receive its own paired zero.
                        if seat == 1 and reset:
                            ready = ready and t >= status[0]+6
                    if ready:
                        row = f"SKIP {t} {status[1]}\n".encode()
                        peer.writer.write(row)
                        out.write(row)
                        await peer.writer.drain()
                        voted = True
                frame = {}


def record(ticks=5400):
    require(type(ticks) is int and 48 <= ticks <= 9000, "Use 48..9000 ticks")
    rescue.layout()
    plan = dict(mode=MODE, level=MAP, entry_revision=7, ticks=ticks, players=4, watch=rescue.WATCH,
                host=digest(EXE), rules=digest(RULES), sna=PROFILE.digest)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-ski-audience-", dir=base))
    print(SCOPE, folder, flush=True)
    (folder/DIAGNOSTIC).write_text(SCOPE+"\n", encoding="ascii")
    save = folder/"campaign.json"
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    original = host.engine_environment

    def watch(*args, **kwargs):
        child = original(*args, **kwargs)
        child.update(OSO_INPUT_AUDIT=str(folder), OSO_AI_WATCH=rescue.WATCH,
                     OSO_SHOT_LOG=str(folder/"shot.log"))
        return child

    async def run(work):
        await ride.session(work, folder, ticks, PROFILE, "neutral", story=save,
                           stream_fn=Audience(work).play)

    with tempfile.TemporaryDirectory(prefix="oso-ski-audience-") as tmp:
        work = Path(tmp)
        env.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder))
        with patch.dict(os.environ, env, clear=True), campaign_writer(save), \
                patch.object(host, "engine_environment", watch), \
                (folder/"accepted.log").open("x", encoding="ascii") as votes, observe_votes(votes), \
                (folder/"markers.log").open("x", encoding="ascii") as log, observe_markers(log):
            asyncio.run(asyncio.wait_for(run(work), 120+ticks/15))
        for name in FORBIDDEN:
            if (work/name).is_file():
                shutil.copyfile(work/name, folder/name)
    require(digest(EXE) == plan["host"], "Host changed")
    plan["files"] = inventory(folder)
    (folder/"handoff.json").write_text(json.dumps(plan, indent=2), encoding="ascii")
    return folder


def audience(folder, frames, report):
    """Compare socket absence, reserved driver identity and native absence separately."""
    drivers, requests = [], []
    for row in rows(folder/"p2.log"):
        if row[0] == "DRIVERS":
            require(int(row[1]) == len(drivers)+1, "Broken driver clock")
            drivers.append(tuple(map(int, row[2:])))
        elif row[0] == "RESUME_AT":
            requests.append(int(row[1]))
    closes = [int(r[1]) for r in rows(folder/"p4.log") if r[0] == "CLOSE"]
    require(len(closes) == len(requests) == 1, "Expected one P4 reserved close and resume")
    close, request = closes[0], requests[0]
    epochs = changes(enumerate(drivers, 1))
    roster = changes((t, tuple(map(int, f["OWNERS"]))) for t, f in frames.items())
    report.update(drivers=epochs, owners=roster, close=close, request=request)
    require(len(drivers) == len(frames) and [v for _, v in epochs] ==
            [(15, *OWNERS, *OWNERS), (7, *OWNERS, *AWAY), (15, *OWNERS, *BACK)]
            and [v for _, v in roster] == [OWNERS, AWAY, OWNERS], "Wrong P4 reservation or rotation")
    first, stop, _ = report["scene"]
    require(first < close < request < stop and all(
        close < seq[1][0] <= close+6 and request < seq[2][0] <= request+6
        for seq in (epochs, roster)) and all(abs(epochs[i][0]-roster[i][0]) <= 2 for i in (1, 2)),
        "Unbound P4 absence or return")
    report.update(absent=roster[1][0], restored=roster[2][0])


def peer_check(path, seat, frames, commands, report, sent, returning=False):
    log = rows(path, socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    drop = seat == 4 and not returning
    end = report["close"] if drop else len(frames)
    request = report["request"]
    expected = EPOCHS[-1:] if returning else EPOCHS[:1] if drop else EPOCHS
    generation = expected[0][seat-1]
    hello = dict(TIMED=["1"], HEADING=["1"], LEVEL=["1", MAP])
    masks, sockets, votes = [], [], []
    last = seq = 0
    for kind, *fields in log:
        if kind == "INPUTT":
            seq += 1
            require(not last and fields == [str(seq), "0", "0"], "Wrong loading heartbeat")
            sent[seat, generation, seq] = (0, 0)
        elif kind in hello:
            require(not last and fields == hello.pop(kind), f"Invalid {kind}")
        elif kind == "ROSTER":
            mask, = map(int, fields)
            masks.append((last, mask))
        elif kind == "GENERATIONS":
            sockets.append((last, tuple(map(int, fields))))
        elif kind == "NAME":
            require(int(fields[0]) in SEATS, "Wrong player name")
        elif returning and "TIMED" in hello and kind in ("STATE", "WORLD"):
            require(request <= int(fields[0]) <= request+6, "Stale pre-subscription frame")
        elif kind in ("VOTE", "SKIP"):
            require(last and int(fields[0]) == last and len(fields) == (4 if kind == "VOTE" else 2),
                    f"Unpaired P{seat} {kind}")
            votes.append((kind, *map(int, fields)))
        else:
            t = int(fields[0])
            require(kind == "LIFE" and seq and masks and sockets and not hello and t <= end
                    and (t == last+1 if last or not returning else request < t <= request+6),
                    f"Broken P{seat} pair at {t}")
            f = frames[t]
            life = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
            require([kind, *fields] == server.life_for_slot(life, seat).decode().split(), "Wrong LIFE")
            active = masks[-1][1] & (15 if f["OWNERS"][3] != "0" else 7)
            for key in ("MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS", "ACTIVE",
                        "VEHICLE", "SAMPLE", "STATE", "WORLD"):
                if key == "VEHICLE" and key not in f:
                    continue
                value = ([str(active)] if key == "ACTIVE" else [f["SAMPLES"][2*seat-1]]
                         if key == "SAMPLE" else f[key])
                require(next(log, None) == [key, str(t), *value], f"Divergent P{seat} {key} at {t}")
            if seat == 2:
                require(next(log, [])[:2] == ["DRIVERS", str(t)], "Misplaced driver snapshot")
                if t == request:
                    require(next(log, None) == ["RESUME_AT", str(t)], "Misplaced resume")
            if t < end and t % 3 == 0:
                seq += 1
                keys, heading = commands[t]
                key = keys[seat-1]
                axis = [str(heading)] if seat == 1 and heading else []
                require(next(log, None) == ["INPUTT", str(seq), str(key), str(t), *axis],
                        f"Wrong P{seat} command at {t}")
                sent[seat, generation, seq] = key, t
            last = t
            if t == end and drop:
                require(next(log, None) == ["CLOSE", str(t)] and next(log, None) is None,
                        "Missing reserved close or extra P4 traffic")
    require(last == end and tuple(g for _, g in sockets) == expected
            and masks == [(t, 15 if g[3] else 7) for t, g in sockets] and masks[0][0] == 0
            and (seat == 4 or report["close"] <= masks[1][0] <= report["close"]+6
                 and request <= masks[2][0] <= request+6), f"Short P{seat} feed or wrong socket epochs")
    return votes


def delivery(folder, frames, report, sent):
    """Sequence numbers restart at 1 on the new P4 socket, not on its owner ID."""
    history = defaultdict(deque)
    received, commits, seq = {}, {}, defaultdict(int)
    ns = tick = closed = 0
    for kind, stamp, seat, gen, n, key, at, field, reason in rows(folder/"relay.input.log"):
        clock, i, g, n, key, at, ref = map(int, (stamp, seat, gen, n, key, at, field))
        cid = i, g, n
        require(clock >= ns and tick <= at <= len(frames) and i in SEATS
                and (g == i and (i != 4 or not closed)
                     or i == 4 and g == 5 and closed and at >= report["request"]),
                "Foreign socket or reversed relay clock")
        ns, tick = clock, at
        if kind == "RECV":
            seq[i, g] += 1
            require(n == seq[i, g] and sent.get(cid) == (key, ref)
                    and (reason == "OK" and 0 < ref <= at or reason == "STALE" and key == 0
                         and (not ref or g == 5 and ref < report["restored"])),
                    f"Invalid RECV {cid}")
            received[cid] = reason
        elif kind == "COMMIT" and n:
            require(n == seq[i, g] and received.get(cid) == reason and cid not in commits
                    and key == sent[cid][0] and ref == (g if reason == "OK" else 0),
                    f"Invalid COMMIT {cid}")
            commits[cid] = at
        else:
            require(kind == "COMMIT" and not (key or ref) and
                    (at == len(frames) and reason in ("EXPIRED", "CLOSED")
                     or i == g == 4 and reason == "CLOSED" and report["close"] <= at <= report["close"]+6),
                    "Unexpected relay release")
            if i == g == 4:
                closed = at
        if kind == "COMMIT":
            history[i].append((ns, tick, (n, ref, key)))
    require(closed and sent.keys() == received.keys(), "Missing P4 release or unbound sends")
    require(any(i == 4 and g == 5 and report["restored"] <= sent[i, g, n][1] <= at
                < report["votes"][1]["sources"][3] and received[i, g, n] == "OK"
                for (i, g, n), at in commits.items()), "Missing fresh P4 heartbeat before reapproval")
    polls = native_polls(folder, len(frames), history, report)
    first, stop, _ = report["scene"]
    for t in range(1, report["start"]+1):
        f = frames[t]
        for i in SEATS:
            gen, n = map(int, f["SAMPLES"][2*i-2:2*i])
            actual = n, gen, int(f["KEYS"][i-1])
            poll = polls.get((t, i))
            if movie_input(t, report["scene"], poll, actual):
                continue
            if not isinstance(poll, tuple) or not poll[1]:
                require(t < 10 and actual == (0, 0, 0) and
                        (t == i == 1 and poll is None or isinstance(poll, tuple) and not poll[2]),
                        f"Missing P{i} read at {t}")
                continue
            n, g, key = poll
            cid = i, g, n
            mask, source = sent[cid]
            require(g == (BACK if t > stop else OWNERS)[i-1] and key == mask
                    and 0 < source <= commits[cid] < t <= source+9 and (t == first or actual == poll),
                    f"Wrong P{i} sample at {t}")


def approvals(folder, frames, report, logs, no, blocked):
    first, stop, token = report["scene"]
    close, request = report["close"], report["request"]
    status = [r for r in logs[1] if r[0] == "VOTE"]
    full = [(token, 15, mask) for mask in VOTE_MASKS]
    require([r[2:] for r in status] == full+[(token, 7, 0)]+full
            and all(a[1] <= b[1] for a, b in zip(status, status[1:]))
            and first <= status[0][1] and close <= status[5][1] <= close+6
            and request <= status[6][1] <= request+6 and status[-1][1] < stop,
            "Missing approval, vacancy reset or fresh audience")
    accepted = list(rows(folder/"accepted.log"))
    require(len(accepted) == 8, "Expected two independent sets of accepted votes")
    expected = {i: [] for i in logs}
    markers = [["skip.txt", *server.NO_SKIP.split()]]
    applied, rounds = [], []
    waiting = set(no)
    held = waiting.intersection(blocked)
    pages = report["entry"]["dialogue"]["speaker"]
    for k, generations in enumerate((OWNERS, BACK)):
        epoch = status[k*6:k*6+5]
        sources = []
        for i in SEATS:
            tag, *fields = accepted[k*4+i-1]
            at, source, scene, seat, gen, owner = map(int, fields)
            require(tag == "ACCEPT" and (scene, seat, gen, owner) == (token, i, generations[i-1], i)
                    and epoch[i-1][1] < source <= at <= epoch[i][1]
                    and rescue.ballot(i, source, frames[source], epoch[i-1][1:], waiting),
                    f"Unbound P{i} approval on page {173+k}")
            sources.append(source)
            log = expected[gen]
            if k and i != 4:
                log.append(status[5])
            log.extend(epoch[:i]+[("SKIP", source, token)]+epoch[i:])
        enter = pages[11+2*k][0]
        answer = report["replies"][k]["answer"]
        unanimous = epoch[-1][1]
        require(enter < sources[-1] <= unanimous < answer
                and any(max(enter, epoch[3][1]) < t < sources[-1] for t in held),
                f"No blocked minority on page {173+k}")
        if k:
            zero = logs[5][0]
            require(zero[0] == "VOTE" and zero[2:] == (token, 15, 0)
                    and request < zero[1] < sources[0] and zero[1] >= epoch[0][1],
                    "Missing resumed P4 zero before reapproval")
            expected[5][0] = zero
            require(sources[0] >= max(report["restored"], epoch[0][1]+6)
                    and sources[-1] >= epoch[3][1]+MINORITY
                    and all(t in held for t in range(report["restored"], sources[-1]+1)),
                    "No restored minority hold before fresh unanimity")
        decision = [str(unanimous), str(token), MAP, "15", *map(str, OWNERS)]
        markers.extend([["ski-vote.txt", *decision, *map(str, generations)],
                        ["skip.txt", *decision]])
        if not k:
            markers.append(["drivers.txt", "7", *map(str, OWNERS+AWAY)])
        markers.extend([["ski-vote.txt", *server.NO_SKIP.split()],
                        ["skip.txt", *server.NO_SKIP.split()]])
        if not k:
            markers.append(["drivers.txt", "15", *map(str, OWNERS+BACK)])
        applied.append([str(answer-1), str(token), MAP, "15"])
        rounds.append(dict(page=173+k, sources=sources, unanimous=unanimous, applied=answer-1))
    require(logs == expected, "Divergent socket votes or stale SKIP")
    require(report["replies"][0]["ack"] <= close < request and pages[13][0] < request-HOLD+1
            and close >= report["replies"][0]["answer"]+4
            and report["absent"] <= request-HOLD+1 and status[5][1]+HOLD <= request
            and all(t in waiting for t in range(request-HOLD+1, request+1))
            and all(t in held for t in range(request-4, report["restored"])),
            "No interrupted native page 174 hold")
    markers.extend([["skip.txt", *server.NO_SKIP.split()], ["drivers.txt", *(["0"]*9)]])
    require(list(rows(folder/"markers.log")) == markers,
            "Stale or missing generation-bound publication")
    require(list(rows(folder/"skip-applied.txt")) == applied, "Wrong native reapproval")
    report["votes"] = rounds


def party(trace, frames, report):
    first, stop, token = report["scene"]
    absent, restored = report["absent"], report["restored"]
    rescue.party({t: f for t, f in frames.items() if not absent <= t < restored}, report)
    for t in range(absent, restored):
        f = frames[t]
        health = hp(f)
        snake = ride.entity(f, 21)
        require(f["SCENE"] == [str(token)] and f["EXTRA"][0] == "4" and f["EXTRA"][6:] == ["0"]*5
                and f["STATE"][3] == "1" and f["LIFE"] == ["0"]*5 and f["WORLD"][3] == "0"
                and f["EGATE"] == ["0"] and f.get("VEHICLE") == ["0"]*19
                and all(0 < health[i] <= health[i+4] for i in range(3))
                and f["KEYS"][:4] == ["0"]*4 and f["SAMPLES"] == ["0"]*8
                and int(f["CELLS"][26]) & (1 << 19) and snake and snake[1:3] == ride.SERPENT
                and not ride.active(snake, ride.SERPENT), f"Invalid vacant party at {t}")
    parked = pose(frames[first])
    leases, steps, recovered = {}, set(), set()
    for row in rows(trace.with_suffix(".movement.log")):
        if row[0] != "MOVE1":
            continue
        t, seat, lease = map(int, row[1:4])
        if t > report["start"]:
            break
        require(seat in (2, 3, 4) and row[4] == MAP and row[5] == row[7] == "0" and lease > 0
                and not (seat == 4 and absent <= t < restored), f"Unexpected guest step at {t}")
        if t < report["entry"]["cage"]["hit"]:
            leases[seat] = lease
        require(leases.get(seat) == lease, f"Replaced P{seat} native lease at {t}")
        if first < t <= stop:
            xyz = tuple(map(float, row[11:]))
            # Reserved actors are freed during vacancy and re-created at the
            # template, not necessarily at the pre-disconnect coordinates.
            require((t, seat) not in steps and xyz == pose(frames[t])[seat-1]
                    and (seat == 4 and t >= restored or row[9] == "1" and xyz == parked[seat-1]),
                    f"Divergent P{seat} movement at {t}")
            steps.add((t, seat))
        elif t > stop:
            recovered.add(seat)
    require(len(set(leases.values())) == 3 and recovered == {2, 3, 4} and all(
        (t, i) in steps for t in range(first+1, stop+1) for i in (2, 3, 4)
        if i != 4 or t < absent or t > restored), "Missing guest lease, movie step or handback")
    report["guest_leases"] = leases


def verify(folder, frames, report):
    trace, = folder.glob("*.trace")
    events, edges = rescue.timeline(trace, frames, report)
    entry.entry(folder, frames, report, revision=7, shared=True)
    report["scene"] = rescue.scene(events, edges, report)
    no, blocked = rescue.native(trace, report)
    audience(folder, frames, report)
    party(trace, frames, report)
    clock = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(clock == [["LEVEL", str(t), str(t), MAP] for t in frames], "Broken native/wire clock")
    pilot = entry.Approach(revision=7)
    commands = {t: pilot.command(t, f) for t, f in frames.items()}
    sent = {}
    logs = {i: peer_check(folder/f"p{i}.log", i, frames, commands, report, sent) for i in SEATS}
    logs[5] = peer_check(folder/"p4-return.log", 4, frames, commands, report, sent, returning=True)
    approvals(folder, frames, report, logs, no, blocked)
    delivery(folder, frames, report, sent)


def inspect(folder):
    folder = Path(folder)
    report = dict(passed=False, scope=SCOPE)
    try:
        plan = json.loads((folder/"handoff.json").read_bytes())
        require(isinstance(plan, dict) and plan["mode"] == MODE and plan["level"] == MAP
                and plan["entry_revision"] == 7 and plan["watch"] == rescue.WATCH and plan["players"] == 4
                and plan["sna"] == PROFILE.digest and plan["rules"] == digest(RULES)
                and re.fullmatch("[0-9a-f]{64}", plan["host"])
                and type(plan["ticks"]) is int and 48 <= plan["ticks"] <= 9000
                and (folder/DIAGNOSTIC).read_text(encoding="ascii") == SCOPE+"\n"
                and not any((folder/name).exists() for name in FORBIDDEN[1:])
                and plan["files"] == inventory(folder), "Invalid or modified Ski_10 audience capture")
        game = Campaign(folder/"campaign.json", None, inspect=True)
        require(game.campaign_id and game.level == MAP and game.revision == 1 and not game.previous
                and not game.entry and game.visited == (MAP,), "Not a fresh campaign diagnostic")
        frames = host_frames(folder)
        require(len(frames) == plan["ticks"], "Incomplete capture")
        verify(folder, frames, report)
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
    cli.add_argument("--ticks", type=int)
    args = cli.parse_args()
    if args.ticks is not None and not args.record:
        cli.error("--ticks requires --record")
    result = inspect(args.capture or (record() if args.ticks is None else record(args.ticks)))
    print(json.dumps(result, indent=2))
    if not result["passed"]:
        raise SystemExit(1)
