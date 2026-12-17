"""Private Rodeo_60 -> Raycap diagnostic. No Story slot or earned credit.

python -B -m qa.rodeo_departure --record [--ticks 6500] [--vote]
python -B -m qa.rodeo_departure --audit DIRECTORY

Only --record launches the host. P1 uses arrows, P2..4 stay neutral. --vote
requires the native alternate branch; an ineligible run cannot pass as a skip.
"""
import argparse
import asyncio
from collections import defaultdict
from contextlib import redirect_stdout
import json
import math
import os
from pathlib import Path
import shutil
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from campaign import mounted_finish_profiles as retail
from campaign.compile_events import parse_trace, require
from net import host
from net.client import Client
from net.server import life_for_slot
from qa import health_handoff
from qa.astro_route import EXIT_FILES, mailboxes
from qa.ending_handoff import DIAGNOSTIC, FORBIDDEN, RULES, digest, inventory
from qa.grapple_script import KNOWN
from qa.guide_guests import observe_votes
from qa.health_route import listener
from qa.learn30_route import steer
from qa.mask_handoff import EXE, VOTE_MASKS, clocks
from qa.nego_route import applications
from qa.opening_holds import OPENINGS, trace_token, unique_fields
from qa.rodeo_mushroom import HEADING
from qa.rodeo_ride import LEFT, RIGHT, angle, bearing
from qa.shell_flight import SEATS, host_frames, hp, pose, rows
from qa.shell_resume import SUBSCRIBE
from qa.temple_route import relay_samples


MAP, TARGET, ENTRY = "Rodeo_60", "Raycap", (65, 1, 0)
SNA = "Rodeo_60/Rodeo_60.sna"
HASHES = {"Fix.sna": KNOWN["Fix.sna"], SNA: retail.HASH[SNA]}
SHELL = ["15", "11", "14"]
MOUNT = SHELL + ["2", "1", "1", "14"]
CAST = {15: (11, 14), 61: (21, 28), 62: (22, 29)}
EXIT = (345.574158, 10.972259, 51.045845)  # #62 d3 at 0x903db
# Rodeo_60 #15 general animation IDs. I5r1 selects 299 at d7 expiry;
# it chains to 300. I11r2 selects 302 -> 301 on the way to I4.
WINDUP, CHARGE, CRASH = 304, 298, 310
TIRED = (299, 300, 302, 301)
MODE = "diagnostic-direct-rodeo60"

# Ground corridor from retail ZDRs 1dd18, 1e22c, 1e024, 1e63c, 1ea4c,
# 1e844 and 1ee5c. On 1e024 pass below #17, then above #16 and #21
# in world Y. The raised stones project onto the slope before their origins.
LOW_BEND = (195.25, -6.4)
APRON = (206.1, 5.45)
LANE = ((16, 8), (32, 9), (57, 9.5), (60, 9.3), (67, 7.5), (73.6, 7.5),
        (79.5, 11.95), (83.5, 11.95), (90, 11.1), (96, 11.1),
        (113, 9), (128, 9), (143, 14.2), (150, 14.2), (159, 10),
        (170, 6), (179, 3.6), LOW_BEND, (207, 9.2),
        (256, 9.2), (265, 8), (285, 10), (299, 9),
        (314, 10), (336, 10), EXIT[:2])


def eligible(f):
    word, bit = divmod(1188-1, 32)
    return "CELLS" in f and bool(int(f["CELLS"][word]) & (1 << bit))


class Pilot:
    """Socket feedback only. Replay the same policy when auditing sends."""

    def __init__(self):
        self.yaw = None
        self.phase = "wake"
        self.mounted = self.stopped = False

    def approach(self, p, v):
        shell = tuple(map(float, v[7:9]))
        clip = int(v[16]) >> 16
        gap = math.dist(p, shell)
        if clip == CRASH:
            self.stopped = True  # Never approach the respawning shell.
            return 0
        # #15 settles >2 units from its SNA spawn during #36 entry. Only the
        # actual charge opens this attempt; clip 0 is an animation sample gap.
        if self.phase == "wake" and clip == WINDUP:
            self.phase = "alert"
        if self.phase in ("wake", "alert") and clip == CHARGE:
            self.phase = "hold"
        if self.phase in ("hold", "run") and clip in TIRED:
            self.phase = "board"
        if self.phase == "board":
            if clip and clip not in TIRED:
                return 0
            return steer(p, shell) if gap > .42 else 0
        if self.phase == "wake":
            return steer(p, (-4, 7)) if p[1] < 6 else 0
        # Let the charge come south to the west edge of the meadow. Latch
        # the turn so opening a gap can't reverse P1 back into the charge.
        if self.phase == "hold" and gap <= 10:
            self.phase = "run"
        if self.phase == "run":
            goal = (18, 8.5) if p[0] < 16 else (31, 9)
        else:
            goal = (-4, 3)
        return steer(p, goal) if math.dist(p, goal) > .8 else 0

    def command(self, t, f):
        if f["SCENE"] != ["0"] or f["LIFE"][0] != "0" or f["EGATE"] != ["0"]:
            self.stopped = True
        if self.stopped or t < 195:  # #36 releases at 189 on direct entry.
            return 0
        v = f.get("VEHICLE", [])
        p = tuple(map(float, f["STATE"][:2]))
        if v[:7] == MOUNT:
            self.mounted = True
            x, y = p
            if x >= 337:
                return 0  # coast through contact with a neutral mailbox
            # On the 57-degree climb seven world X units span nearly
            # thirteen along the road, cutting across both menhirs. Use a
            # shorter sight line from the approach and project -J onto
            # the uphill tangent and world Y (ZDR 1e024).
            if 53 <= x < 93.4:
                dx, dz = (.8, .6) if x < 57.2 else (.544, .839)
                jx, jy, jz = map(int, v[13:16])
                yaw = math.atan2(-jy, -jx*dx-jz*dz)
                reach, damping, deadband = 5, .7, 3.5
            else:
                yaw = bearing(f)
                dx, damping, deadband = 1, 1, 3
                reach = 6 if 170 <= x < 215 else 7
            ahead = x + reach*dx
            if ahead >= LOW_BEND[0] and x < APRON[0] and y < 4:
                # #45 falls across the centerline from (200.43, 2.32).
                # Round its base on the low side, aiming through the apron
                # just before the bridge lip (206.77, 5.60). A rolling goal
                # cuts this corner. Start straightening before reaching it.
                reach, goal = APRON[0]-x, APRON[1]
            else:
                a, b = next((a, b) for a, b in zip(LANE, LANE[1:]) if b[0] >= ahead)
                goal = a[1]+max(0, ahead-a[0])*(b[1]-a[1])/(b[0]-a[0])
            turn = angle(yaw-self.yaw) if self.yaw is not None else 0
            self.yaw = yaw
            error = angle(math.atan2(goal-y, reach)-yaw)-damping*turn
            return LEFT if error > deadband else RIGHT if error < -deadband else 0
        if self.mounted or v[:4] != SHELL+["1"]:
            return 0
        return self.approach(p, v)


async def stream(peer, folder, count, vote):
    seat = peer.slot
    driver = Pilot()
    with (folder/f"p{seat}.log").open("xb") as log:
        log.write(f"ID {seat}\n".encode())
        peer.writer.write(SUBSCRIBE+b"HEADING\nFLAGS\nCELLS\nVOTES\n")

        def send(t=0, mask=0):
            peer.seq += 1
            axis = f" {HEADING}" if t else ""
            row = f"INPUTT {peer.seq} {mask} {t}{axis}\n".encode()
            peer.writer.write(row)
            log.write(row)

        send()
        await peer.writer.drain()
        current = voted = False
        turn = None
        frame = {}
        while True:
            try:
                raw = await peer._line() if frame else await asyncio.wait_for(peer._line(), .2)
            except asyncio.TimeoutError:
                send()
                await peer.writer.drain()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            log.write(raw)
            kind, stamp, *fields = raw.decode("ascii").split()
            if kind == "LEVEL":
                current = stamp == "1" and fields == [MAP]
                turn = None
            elif kind == "VOTE":
                turn = fields[0] if fields[1:] == ["15", str(VOTE_MASKS[seat-1])] else None
            elif kind in ("LIFE", "EGATE", "SCENE", "ACTIVE", "VEHICLE", "STATE", "KEYS", "CELLS", "WORLD"):
                frame[kind] = fields
            if kind != "WORLD":
                continue
            t = int(stamp)
            if (vote and current and not voted and turn and turn != "0" and frame["SCENE"] == [turn]
                    and frame["ACTIVE"] == ["15"] and frame["LIFE"][0] == "0"
                    and frame["KEYS"][:4] == ["0"]*4 and eligible(frame)):
                row = f"SKIP {t} {turn}\n".encode()
                peer.writer.write(row)
                log.write(row)
                voted = True
            if t % 3 == 0 and t < count:
                send(t, driver.command(t, frame) if current and seat == 1 else 0)
            await peer.writer.drain()
            frame = {}


async def session(work, folder, count, vote):
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4, level=MAP,
                           campaign=None, persistent=True, rules=RULES, trace_dir=folder,
                           frames=count, record_world=True, pause_budget=0)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], [server]
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in SEATS:
            peer = await Client.connect(f"{args.bind}:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Wrong seat or missing claim")
        tasks.extend(asyncio.create_task(stream(p, folder, count, vote)) for p in peers)
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record(count, vote):
    retail.fixed()
    list(retail.check(SNA, retail.ACTORS[2:]))
    binary, rules = digest(EXE), digest(RULES)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-rodeo60-")).resolve()
    print("Private diagnostic", folder, flush=True)
    (folder/DIAGNOSTIC).write_text("Direct Rodeo_60. Exclude from campaign credit.\n")
    trace, change = host.engine_trace, host.next_map

    def watch(env, box, level, rules, directory):
        if level == MAP:
            require("OSO_ENTRY" not in env and not (box/"checkpoint-state.entry").exists(),
                    "Not a direct start")
        with (folder/"engines.jsonl").open("a", encoding="ascii") as log:
            print(json.dumps([level, int(env["OSO_HEALTH_EPOCH"])]), file=log)
        return trace(env, box, level, rules, directory)

    def observe(box, route, permission=None):
        # Preserve the engine's original bytes before ordinary supervisor cleanup.
        for name in EXIT_FILES:
            if (box/name).is_file():
                shutil.copyfile(box/name, folder/name)
        return change(box, route, permission)

    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-rodeo60-") as tmp:
        work = Path(tmp)
        for key in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TEMP", "TMP", "TMPDIR"):
            env[key] = tmp
        env.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH="15,61,62",
                   OSO_ENTRY_TRACE="1", OSO_INPUT_AUDIT=str(folder))
        with patch.dict(os.environ, env, clear=True), patch.object(host, "engine_trace", watch), \
                patch.object(host, "next_map", observe), (folder/"host.log").open("x", encoding="utf-8") as log, \
                redirect_stdout(log), (folder/"accepted.log").open("x") as votes, observe_votes(votes):
            try:
                asyncio.run(asyncio.wait_for(session(work, folder, count, vote), 150+count/15))
            finally:
                for name in (*FORBIDDEN, "checkpoint.log", "checkpoint-state.entry", "entry-update.log"):
                    if (work/name).is_file():
                        shutil.copyfile(work/name, folder/name)
    require((binary, rules) == (digest(EXE), digest(RULES)), "Host or rules changed")
    meta = dict(mode=MODE, ticks=count, vote=vote, host=binary, rules=rules,
                retail=HASHES, files=inventory(folder))
    (folder/"handoff.json").write_text(json.dumps(meta, indent=2), encoding="ascii")
    return folder


def playback(raw, vote):
    """P149 binds the otherwise unlogged native operands, lease and final GAM return."""
    require(raw.splitlines()[0].split() == [b"VISIT", b"1", MAP.encode()], "Wrong source visit")
    visit, = parse_trace(raw)
    exit_row, boundary = visit.get("rodeo_exit"), visit["boundary"]
    require(exit_row and boundary and boundary["event"] == "EXIT" and not boundary["group"]
            and boundary["target"].lower() == TARGET.lower() and boundary["tick"] == exit_row["tick"]
            and not visit["applied"] and not visit["placements"], "Missing natural mounted Raycap exit")
    caller, track = (62, 20123) if vote else (61, 20125)
    require((exit_row["caller"], exit_row["track"], exit_row["pilot"]) == (caller, track, 1),
            f"Need P1 native #{caller} track {track}; observed {exit_row}")
    end = boundary["tick"]
    edges = defaultdict(list)
    for line, t, (_, uid, family, model, channel, old, new) in visit["rows"]:
        require(1 <= t <= end, "Edge outside source clock")
        if uid in CAST:
            require((family, model) == CAST[uid], f"Wrong #{uid} cast")
            if not channel:
                edges[uid].append((t, old, new, line))
    arm, opening, *tail = edges[62]
    start = opening[0]
    require(arm[1:3] == (1, 3) and opening[1:3] == (3, 4) and arm[0] < start < end
            and visit["automatic"] == {opening[3]: ("SCENE", 62, exit_row["token"])},
            "Missing unique #62 playback")
    # The parser checks I4->6 vs optional I4->2, and forbids END_SCENE.
    branch = tail[0][0] if tail else None
    require(not branch or start < branch <= end, "Bad native movie branch time")
    chase, = [t for t, a, b, _ in edges[15] if (a, b) == (3, 5)]
    board, = [t for t, a, b, _ in edges[15] if a in (4, 11) and b == 18]
    mount, = [t for t, a, b, _ in edges[15] if (a, b) == (18, 6)]
    require(any(chase < t < board and (a, b) == (5, 11) for t, a, b, _ in edges[15])
            and board < mount < start and not any(b in (7, 12) for _, _, b, _ in edges[15]),
            "Missing #15 exhaustion, boarding or uninterrupted mount")
    return dict(exit_row, start=start, chase=chase, board=board, mount=mount, branch=branch)


TEXT, SEND = "eFunc_TextAffiche", "eProc_SetHitPointsMax"
ON, OFF, CHANGE = "eProc_ActivateObject", "eProc_DesactivateObject", "eProc_ChangeMyComport"
ENTER, PAIR, TRAVEL = "eCond_JustPressedBut", "eProc_SetUsedExitIdentifier", "eProc_ChangeMap"
SAVE = ["eProc_SetHitPointsInit", "eFunc_GetHitPoints"]


def ordered(seq, expected):
    it = iter(seq)
    return all(node in it for node in expected)


def native(records, proof):
    """Correlate the actual interpreter traversal with the director receipt."""
    start, end, branch = proof["start"], proof["tick"], proof["branch"]
    calls = defaultdict(list)
    swaps, changes, presses, sends = [], [], [], []
    reads, turns = set(), set()
    previous, receive = 1, None
    for index, (level, stamp, actor, rule, name, result) in enumerate(records):
        t, uid, r = map(int, (stamp, actor, rule))
        require(level == MAP and previous <= t <= end+1 and uid in CAST, "Foreign or reversed AI")
        previous = t
        node = name if result == "-1" else name+":"+result
        if name.startswith(TRAVEL):
            changes.append((t, uid, r, node))
        if name == "eProc_SetMainActor":
            swaps.append((t, uid))
        if uid == 15:
            require(name != "eProc_PlayerIsDeadWithPlacement", "Shell loss")
            if r == 2 and name == "eProc_ReadAnalogJoystick":
                reads.add(t)
            if r == 2 and name == "eProc_RotatePersoAroundZ":
                turns.add(t)
            continue
        if uid == 62 and name == ENTER and result == "1":
            presses.append((t, r))
        if uid == 62 and r == 3 and node == SEND and end-1 <= t <= end:
            sends.append((t, index))
        if uid == 61 and r == 1 and node == "eFunc_GetHitPointsMax" and t == end:
            receive = index
        if t in (start, branch, end-1, end):
            calls[t, uid, r].append(node)
    require(swaps == [(proof["board"], 15)] and changes ==
            [(end, proof["caller"], 1 if proof["caller"] == 61 else 2, TRAVEL)],
            "Wrong SetMainActor or native map requester")
    require(ordered(calls[start, 62, 1], ["eFunc_DistanceToWP", "eCond_Lesser:1",
            "eCond_CollideWithGround:1", ON, OFF, CHANGE]), "Missing grounded #15 handoff")
    if proof["track"] == 20125:
        tail = ["eFunc_GetHitPointsMax", "eCond_Different:1", SEND, "eCond_Equal:0",
                "eCond_Equal:0", "eCond_Equal:1", OFF, "eProc_ChangeOneCustomBit", PAIR, *SAVE, TRAVEL]
        require(not presses and len(sends) == 1 and calls[end, 61, 1][-len(tail):] == tail,
                "Missing #61 E99 mailbox, clear, pair or pilot HP")
        t, index = sends[0]
        require(receive is not None and index < receive and ordered(calls[t, 62, 3], [TEXT, SEND]),
                "Unpaired E99 sender")
        if branch:
            require(t == branch and ordered(calls[t, 62, 3],
                    [SEND, TEXT, "eProc_KillPerso", ON, CHANGE]), "Missing adjacent E104 cleanup")
    else:
        require(presses == [(branch, 2)] and ordered(calls[branch, 62, 2],
                [ENTER+":1", "eCond_IsTimeElapsed:1", CHANGE]) and
                ordered(calls[end, 62, 2], [TEXT, *SAVE, PAIR, TRAVEL]), "Missing native E109 skip")
    return reads & turns


def timeline(frames, proof, reads):
    board, mount, start, end = (proof[k] for k in ("board", "mount", "start", "tick"))
    contact = frames[board].get("VEHICLE", [])
    require(contact[:4] == SHELL+["1"] and math.dist(pose(frames[board])[0],
            tuple(map(float, contact[7:10]))) < 1.6, "Missing physical #15 boarding")
    require(math.dist(pose(frames[board+1])[0], tuple(map(float, contact[7:10]))) < .5
            and hp(frames[board+1]) == hp(frames[board]), "Wrong handoff or inherited health")
    distance = 0
    driven = walking = 0
    for t, f in frames.items():
        keys = list(map(int, f["KEYS"][:4]))
        health = hp(f)
        require(f["OWNERS"] == ["1", "2", "3", "4"] and f["LIFE"] == ["0"]*5
                and f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["EGATE"] == ["0"]
                and all(0 < h <= m for h, m in zip(health[:4], health[4:]))
                and not any(keys[1:]) and (t < start or not keys[0]),
                f"Interrupted party, health or controls at {t}")
        require(f["SCENE"] == [str(proof["token"] if start <= t <= end else 0)],
                f"Wrong shared scene at {t}")
        v = f.get("VEHICLE", [])
        if t >= start:
            require(not v, f"Shell returned during movie or Raycap at {t}")
        elif t <= board:
            require(not v or v == ["0"]*19 or v[:7] == SHELL+["1", "0", "0", "0"],
                    f"Unexpected prior mount at {t}")
            if t > proof["chase"]:
                step = math.dist(pose(f)[0], pose(frames[t-1])[0])
                require(step < 1.5, f"Discontinuous approach at {t}")
                walking += bool(keys[0]) and step > .01
        else:
            xyz = pose(f)[0]
            step = math.dist(xyz, pose(frames[t-1])[0])
            require(v[:7] == MOUNT and tuple(map(float, v[7:10])) == xyz and step < 1.5
                    and tuple(map(int, v[17:])) == (health[0], health[4])
                    and not any(map(int, f["SAMPLES"][2:])), f"Lost installed P1 #15 at {t}")
            if t > mount:
                distance += step
                driven += t in reads and keys[0] in (LEFT, RIGHT) and step > .04
        if proof["track"] == 20123 and t == proof["branch"]:
            require(eligible(f), "Skip without World[1188]")
    require(walking >= 30 and driven >= 6 and distance > 310 and
            math.dist(pose(frames[start-1])[0], EXIT) < 6.5, "Short or unsteered shell approach")
    return dict(distance=round(distance, 2), turns=driven)


def socket(log, seat, frames, proof, commits, polls):
    """Compare the complete per-seat projection, then bind each applied sample."""
    end, token = proof["tick"], str(proof["token"])
    require(next(log) == ["ID", str(seat)], "Wrong socket")
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=["1", "2", "3", "4"])
    levels = {1: ["1", MAP], end+1: [str(end+1), TARGET, *map(str, ENTRY)]}
    sent, votes, ballot = {}, [], None
    pilot = Pilot()
    last = 0
    sampled = False
    for t, f in frames.items():
        row = next(log)
        while row[0] != "LIFE":
            kind, *fields = row
            if kind == "INPUTT":
                require(fields == [str(len(sent)+1), "0", "0"], "Unexpected loading input")
                sent[len(sent)+1] = (0, 0)
            elif kind == "LEVEL":
                require(fields == levels.pop(t, None), f"Wrong P{seat} LEVEL")
            elif kind == "NAME":
                require(t == 1, "Roster changed")
            elif kind == "VOTE":
                reset = t == end+1 and len(votes) == 5
                require(proof["start"] <= t-1 <= end and (len(votes) < 5 or reset)
                        and fields == [str(t-1), token, "15", str(0 if reset else VOTE_MASKS[len(votes)])],
                        f"Unexpected P{seat} vote")
                votes.append(t-1)
            else:
                require(t == 1 and fields == hello.pop(kind, None), f"Unexpected P{seat} {kind}")
            row = next(log)
        life = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(sent and not hello and t not in levels and row == life_for_slot(life, seat).decode().split(),
                f"Missing P{seat} roster or LIFE at {t}")
        gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
        key = int(f["KEYS"][seat-1])
        if seq:
            src, mask, commit = commits.get((seat, seq), (0, 0, 0))
            require(gen == seat and seq >= last and sent.get(seq) == (src, key) and mask == key
                    and (1 if t <= end else end+1) <= src <= commit < t <= src+45
                    and polls.get((t, seat)) == (seq, gen, key), f"P{seat} unbound input at {t}")
            last = seq
            sampled |= t <= proof["board"]
        else:
            require(not gen and not key and not (seat == 1 and t == proof["start"]-1),
                    f"Unsampled P{seat} input at {t}")
        for kind in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                     "ACTIVE", "VEHICLE", "SAMPLE", "STATE", "WORLD"):
            if kind not in f and (kind == "VEHICLE" or (t == end and kind in ("FLAGS", "CELLS"))):
                continue
            data = ["15"] if kind == "ACTIVE" else [str(seq)] if kind == "SAMPLE" else f[kind]
            require(next(log) == [kind, str(t), *data], f"P{seat} divergent {kind} at {t}")
        if (proof["track"] == 20123 and len(votes) == seat and not ballot
                and f["SCENE"] == [token] and eligible(f)):
            require(next(log) == ["SKIP", str(t), token], "Missing current scene vote")
            ballot = t
        if t % 3 == 0 and t < len(frames):
            mask = pilot.command(t, f) if seat == 1 and t <= end else 0
            n = len(sent)+1
            require(next(log) == ["INPUTT", *map(str, (n, mask, t, HEADING))], f"Wrong P{seat} input at {t}")
            sent[n] = t, mask
    require(sampled and not levels and next(log, None) is None and sent[1] == (0, 0)
            and all(sent.get(n) == (src, mask) for (slot, n), (src, mask, _) in commits.items()
                    if slot == seat), f"Incomplete P{seat} recording or unsent relay commit")
    return votes, ballot


def approvals(proof, observations, receipts, marker):
    """The four independently replayed rounds must agree with the accepted leases."""
    skip = proof["track"] == 20123
    require(len(observations) == 4 and len(receipts) == (4 if skip else 0), "Unexpected vote count")
    common = None
    for seat, (votes, send) in enumerate(observations, 1):
        require((common is None or common == votes) and votes and votes[0] == proof["start"],
                "Missing or divergent shared ballot")
        common = votes
        if skip:
            tag, *fields = receipts[seat-1]
            last, tick, token, voter, lease, owner = map(int, fields)
            require(tag == "ACCEPT" and (token, voter, lease, owner) == (proof["token"], seat, seat, seat)
                    and len(votes) >= 5 and votes[seat-1] < tick == send <= last <= votes[seat],
                    f"Stale or reassigned P{seat} vote")
    if skip:
        require(marker and len(marker) == 1, "Missing or repeated native approval")
        approval, = marker
        require(approval[1:] == [str(proof["token"]), MAP, "15"]
                and common[4] <= int(approval[0]) == proof["branch"]-1, "Unbound skip approval")
        return common[:5]
    require(len(common) == 1 and marker is None and not any(s for _, s in observations),
            "Unexpected skip on normal playback")
    return []


def peers(folder, frames, proof):
    commits = relay_samples(folder, frames[1]["OWNERS"])
    polls = mailboxes(folder, len(frames), complete=True)
    observations = [socket(rows(folder/f"p{i}.log", socket=True), i, frames, proof, commits, polls)
                    for i in SEATS]
    marker = folder/"skip-applied.txt"
    return approvals(proof, observations, list(rows(folder/"accepted.log")),
                     list(rows(marker)) if marker.exists() else None)


def continuity(block, epoch, frames, end):
    vitals = tuple(r[i] for i in (1, 2) for r in block.rows)
    require(block.epoch == epoch and block.presence == block.continuation == 15
            and [r[0] for r in block.rows] == [1, 2, 3, 4] and block.fixed[0] == block.fixed[3]
            and all(hp(frames[t]) == vitals for t in (end-1, end, end+1)),
            "Unbound pilot HP or party transfer")
    return vitals


def transfer(folder, frames, end):
    epoch = listener(folder, (MAP, TARGET))
    lines = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    require([s for s in lines if s.startswith(("CAMPAIGN ", "Changing level ", "Session complete",
            "Team wipe", "Resuming "))] == [f"CAMPAIGN 1 {MAP} 1", f"Changing level {MAP} -> {TARGET}",
            f"CAMPAIGN 2 {TARGET} {end+1}", "Session complete"], "Unexpected supervisor sequence")
    raw = (folder/"checkpoint-state.entry").read_bytes()
    meta = dict(previous=MAP, level=TARGET, entry=list(ENTRY))
    require(health_handoff.departure(folder, meta, raw) == end, "Wrong Raycap departure tick")
    applications(folder, [(TARGET, raw)])
    _, block = health_handoff.decode(raw, TARGET, end)
    return continuity(block, epoch, frames, end)


def audit(folder):
    meta = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
    count = meta["ticks"]
    require(meta["mode"] == MODE and type(count) is int and 1 <= count <= 15000
            and type(meta["vote"]) is bool and meta["host"] == digest(EXE)
            and meta["retail"] == HASHES and meta["rules"] == digest(RULES)
            and meta["files"] == inventory(folder) and (folder/DIAGNOSTIC).is_file()
            and not any(folder.glob("campaign.json*"))
            and not any((folder/n).exists() for n in FORBIDDEN if n != "skip-applied.txt"),
            "Changed, mixed or non-diagnostic recording")
    frames = host_frames(folder)
    require(len(frames) == count, "Wrong host frame count")
    paths = sorted(folder.glob("*.trace"))
    if len(paths) != 2:
        mounted = [t for t, f in frames.items() if f.get("VEHICLE", [])[:7] == MOUNT]
        last = frames[count]
        recent = [r for p in paths for r in rows(p)
                  if r[0] != "EDGE" or int(r[3]) in CAST][-10:]
        raise ValueError(f"{len(paths)} visits; P1 {pose(last)[0]}, mounted ticks {len(mounted)}, "
                         f"scene {last['SCENE']}, closest mounted distance "
                         f"{min((math.dist(pose(frames[t])[0], EXIT) for t in mounted), default=None)}, "
                         f"recent events {recent}")
    source, target = paths
    proof = playback(source.read_bytes(), meta["vote"])
    end = proof["tick"]
    recap, = parse_trace(target.read_bytes())
    require(count-end >= 60 and recap["level"] == TARGET and not recap["boundary"]
            and not recap["automatic"] and not recap["applied"], "Missing uninterrupted Raycap tally")
    trace_token(target, TARGET, OPENINGS[TARGET], 52)
    clocks(source, MAP, 0, end)
    clocks(target, TARGET, end, count)
    reads = native(rows(source.with_suffix(".trace.ai")), proof)
    ride = timeline(frames, proof, reads)
    votes = peers(folder, frames, proof)
    vitals = transfer(folder, frames, end)
    return dict(diagnostic=True, earned=False, level=MAP, players=4, arrival=end+1, votes=votes,
                movie=62, signal=109 if meta["vote"] else 99,
                target=TARGET, entry=ENTRY, raycap_ticks=count-end, vitals=vitals, **proof, **ride)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    parser.add_argument("--ticks", type=int)
    parser.add_argument("--vote", action="store_true")
    args = parser.parse_args(argv)
    if not args.record and (args.vote or args.ticks is not None):
        parser.error("--vote and --ticks require --record")
    if args.record and (os.name != "nt" or args.ticks is not None and not 1 <= args.ticks <= 15000):
        parser.error("--record requires Windows and 1..15000 ticks")
    try:
        result = audit(record(args.ticks or 6500, args.vote) if args.record else args.audit)
    except (OSError, RuntimeError, ValueError, TypeError, IndexError, KeyError, StopIteration, asyncio.TimeoutError) as exc:
        print(f"NOT VERIFIED: {exc}")
        return 1
    print("PASS diagnostic Rodeo departure", json.dumps(result))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
