"""Direct Rodeo_40 diagnostic: P1 approach, four votes, native Clark -> Mapmonde.

python -B -m qa.clark_retreat --record [--ticks 15000]
python -B -m qa.clark_retreat --audit FOLDER

Only --record launches a private host. No entry override or earned credit.
"""
import argparse
import asyncio
from collections import defaultdict
from contextlib import redirect_stdout
import json
import math
import os
from pathlib import Path
import re
import shutil
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from abilities.early_route import FIRE, JUMP, LEFT, RIGHT
from campaign import clark_movie_profiles as retail
from campaign.compile_events import parse_trace, require
from net import host
from net.client import Client
from net.progress import Progress
from net.server import life_for_slot
from qa.astro_route import EXIT_FILES, mailboxes
from qa.ending_handoff import DIAGNOSTIC, FORBIDDEN, ROOT, RULES, committed, digest, inventory, transfer
from qa.grapple_script import KNOWN
from qa.guide_guests import observe_votes
from qa.learn30_route import steer
from qa.mask_handoff import EXE, VOTE_MASKS, clocks
from qa.nego_route import applications, copy_campaign, primary, values
from qa.opening_holds import unique_fields
from qa.rodeo_mushroom import HEADING, SPAWN
from qa.rodeo_ride import angle, bearing
from qa.shell_flight import SEATS, host_frames, hp, pose, rows
from qa.shell_resume import SUBSCRIBE
from qa.temple_route import relay_samples


MAP, HUB = "Rodeo_40", "Mapmonde"
ENTRY = (60, 1, 0)
WATCH = (34, 101, 102, 103, 104, 105, 107, 109)
HASHES = {"Fix.sna": KNOWN["Fix.sna"], **retail.DIGESTS}
KEY = 1101
QUEST = (966, 976, KEY, 1102, 1120, 1122, 1123, 1171, 1172, 1189)
PORTAL = (-1609.9, -18227.1, -8045)
MOVIE = "103,Gen_Cinematique,OLD_THX,"


def quest(cells):
    return {k for k in QUEST if int(cells[(k-1)//32]) & (1 << ((k-1) % 32))}


# XY in the level frame with Y translated by +18000. Follow the rolling
# bridge (0x5b55c), not the red-Lum detour, then round both banked elbows
# (0x61a7c, 0x69e18) and head up the center of the bastion ramp.
COURSE = ((-2191, 12), (-2162, 14), (-2138, 14), (-2118, 14), (-2096, 13),
          (-2069, 15), (-2037, 19), (-2017, 22), (-1985, 24), (-1954, 23),
          (-1939, 18), (-1927, 15), (-1907, 13), (-1889, 16), (-1871, 13),
          (-1848, 14), (-1810, 15), (-1795, 13), (-1785, 10), (-1778, 4),
          (-1775, -5), (-1774, -23), (-1774, -40), (-1770, -53), (-1762, -63),
          (-1752, -67), (-1720, -67), (-1706, -69), (-1698, -74), (-1693, -82),
          (-1691, -97), (-1691, -140), (-1691, -175), (-1692, -212))


class Pilot:
    """Use only the driver's completed socket snapshots. No log or save reads."""

    def __init__(self):
        self.phase = "ramp"
        self.chase = self.dismount = None
        self.leg = 0
        self.previous_yaw = None

    def mount(self, t, p, frame):
        if self.phase == "ramp":
            if p[0] < -2217:
                return steer(p, (-2214, 10))
            self.phase = "wake"
        vehicle = frame.get("VEHICLE", [])
        if vehicle[:4] == ["34", "16", "22", "1"]:
            shell = float(vehicle[7]), float(vehicle[8])+18000
            clip = int(vehicle[16]) >> 16
        else:
            actor = next((a.split(",") for a in frame["WORLD"][4:]
                          if a.startswith("34,obus,MIC_Obus_Comple,")), None)
            if not actor:
                return 0
            shell, clip = (float(actor[6]), float(actor[7])+18000), 0
        gap = math.dist(p, shell)
        if self.phase == "wake":
            if gap > 14.5 and math.dist(shell, (-2182.42, -15.6)) < .3:
                return steer(p, (-2185, -9))
            self.chase, self.phase = t, "kite"
        # #34 d7 = 6000 ms. Draw the charge away from the mushroom, turn
        # back across the open meadow, then walk into the tired shell.
        if self.phase == "board" or (t-self.chase >= (365 if clip else 396) and clip != 309):
            self.phase = "board"
            return steer(p, shell) if gap > .42 else 0
        if self.phase == "kite" and p[0] < -2212:
            self.phase = "turn"
        if self.phase == "turn" and p[1] > 11:
            self.phase = "east"
        goal = {"kite": (-2214, 1), "turn": (-2213, 14), "east": (-2190, 14)}[self.phase]
        return steer(p, goal) if gap < 11 and math.dist(p, goal) > 1 else 0

    def ride(self, t, p, frame):
        self.phase = "ride"
        # Project onto the current segment; use a short lookahead and the
        # observed turn rate to compensate for the timed input round trip.
        while self.leg < len(COURSE)-1:
            a, b = COURSE[self.leg:self.leg+2]
            length = math.dist(a, b)
            unit = [(y-x)/length for x, y in zip(a, b)]
            left = sum((x-y)*d for x, y, d in zip(b, p, unit))
            if left > 2 or self.leg == len(COURSE)-2:
                break
            self.leg += 1
        aim = [x-max(left-7, 0)*d for x, d in zip(b, unit)]
        if self.leg == 0 and p[0] < a[0]:
            aim = a
        yaw = bearing(frame)
        turn = angle(yaw-self.previous_yaw) if self.previous_yaw is not None else 0
        self.previous_yaw = yaw
        error = angle(math.atan2(aim[1]-p[1], aim[0]-p[0])-yaw)-turn
        mask = LEFT if error > 4 else RIGHT if error < -4 else 0
        if p[1] < -196:
            self.dismount = self.dismount or t
            if (t-self.dismount) % 30 < 9:
                mask |= JUMP
        return mask

    def command(self, t, f):
        if f["SCENE"] != ["0"]:
            self.phase = "dialogue"
        if (self.phase == "dialogue" or f["EGATE"] != ["0"] or f["LIFE"][0] != "0"
                or t < 156 or min(hp(f)[:4]) <= 0):
            return 0
        x, y, z = pose(f)[0]
        p = x, y+18000
        v = f.get("VEHICLE")
        if v and v[3] == "2":
            if v[:6] != ["34", "16", "22", "2", "1", "1"]:
                return 0
            return self.ride(t, p, f)
        if y < -18260:
            # Native #101 handoff: the new corridor bends south at x=-1642.
            self.phase = "corridor"
            if y < -18296:
                return 0
            return steer(p, (-1642, -274) if x < -1644 else (-1641.6, -299))
        if self.phase != "ride" and self.phase != "bastion":
            return self.mount(t, p, f)
        if y > -18155:
            return 0  # lost the ride before the ramp
        self.phase = "bastion"
        if math.dist((x, y, z), PORTAL) < 24:
            return 0
        # Upper gallery to switch #119, doorway #60, then #101. Fresh
        # fire pulses only while facing the switch from the south.
        if x < -1685:
            return steer(p, (-1692, -222) if y > -18219 else (-1680, -223))
        if x < -1640:
            return steer(p, (-1638, -223))
        if y < -18219 and z > -8042:
            return steer(p, (-1632, -206)) | (FIRE if t % 30 < 9 else 0)
        return steer(p, (-1618, -218))


async def stream(peer, folder, count):
    """Record both directions after CLAIM. SKIP is the relay's scene ballot."""
    seat = peer.slot
    driver = Pilot() if seat == 1 else None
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
        current = turn = voted = False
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
                turn = False
            elif kind == "VOTE":
                turn = fields == ["1", "15", str(VOTE_MASKS[seat-1])]
            elif kind in ("LIFE", "SCENE", "EGATE", "KEYS", "STATE", "EXTRA", "MAXHP",
                          "ACTIVE", "VEHICLE", "CELLS", "WORLD"):
                frame[kind] = fields
            if kind != "WORLD":
                continue
            t = int(stamp)
            if (current and turn and not voted and frame["SCENE"] == ["1"]
                    and frame["ACTIVE"] == ["15"] and frame["LIFE"][0] == "0"
                    and frame["KEYS"][:4] == ["0"]*4 and "CELLS" in frame and not quest(frame["CELLS"])
                    and any(a.startswith(MOVIE) for a in fields[4:])):
                vote = f"SKIP {t} 1\n".encode()
                peer.writer.write(vote)
                log.write(vote)
                voted = True
            if t % 3 == 0 and t < count:
                send(t, driver.command(t, frame) if driver and current else 0)
            await peer.writer.drain()
            frame = {}


async def session(work, folder, count):
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4, persistent=True,
                           level=MAP, campaign=folder/"campaign.json", trace_dir=folder,
                           rules=RULES, record_world=True, pause_budget=0, frames=count)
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
            require(peer.slot == seat and peer.token, "Unexpected seat or missing claim")
        tasks.extend(asyncio.create_task(stream(p, folder, count)) for p in peers)
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record(count):
    retail.verify()
    binary, rules = digest(EXE), digest(RULES)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-clark-", dir=base))
    print("Clark evidence", folder, flush=True)
    (folder/DIAGNOSTIC).write_text("Direct Rodeo_40 start; exclude from earned progress.\n")
    original = host.next_map

    def observe(work, route, permission=None):
        # Copy receipts before the unmodified supervisor consumes them.
        before = folder/"before"
        before.mkdir()
        copy_campaign(folder, before)
        if (work/"checkpoint-state.entry").exists():
            shutil.copyfile(work/"checkpoint-state.entry", before/"checkpoint-state.entry")
        for name in EXIT_FILES:
            if (work/name).is_file():
                shutil.copyfile(work/name, folder/name)
        return original(work, route, permission)

    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-clark-") as tmp:
        work = Path(tmp)
        for key in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "TMPDIR"):
            env[key] = tmp
        env.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH=",".join(map(str, WATCH)),
                   OSO_ENTRY_TRACE="1", OSO_MAP_LOG="1", OSO_INPUT_AUDIT=str(folder))
        with patch.dict(os.environ, env, clear=True), patch.object(host, "next_map", observe), \
                host.campaign_writer(folder/"campaign.json"), \
                (folder/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log), \
                (folder/"accepted.log").open("x", encoding="ascii") as votes, observe_votes(votes):
            try:
                asyncio.run(asyncio.wait_for(session(work, folder, count), 150+count/15))
            finally:
                for name in (*FORBIDDEN, "maps.txt", "checkpoint.log", "checkpoint-state.entry", "entry-update.log"):
                    if (work/name).is_file():
                        target = "approval.txt" if name == "skip-applied.txt" else name
                        shutil.copyfile(work/name, folder/target)
    require((binary, rules) == (digest(EXE), digest(RULES)), "Host or rules changed")
    meta = dict(version=1, mode="diagnostic-start", ticks=count, host=binary, rules=rules,
                retail=HASHES, files=inventory(folder))
    (folder/"handoff.json").write_text(json.dumps(meta, indent=2), encoding="ascii")
    return folder


MAIL = ["eFunc_GetHitPointsMax", "eCond_Different:1", "eProc_SetHitPointsMax"]
NO, YES = "eCond_Equal:0", "eCond_Equal:1"
CHANGE = "eProc_ChangeOneCustomBit"
WRITE = "eProc_SetBooleanInArray"
EXIT = "eProc_ChangeMap"
PAIR = "eProc_SetUsedExitIdentifier"
HELD = "eCond_PressedBut"
ENTER = "eCond_JustPressedBut"


def playback(visit, end):
    cast = {row[1]: row[2:4] for row in retail.ACTORS[MAP]}
    cast[34] = (16, 22)
    cast[101] = (13, 18)
    edges = defaultdict(list)
    events = []
    for line, t, key in visit["rows"]:
        _, uid, family, model, channel, old, new = key
        require(1 <= t <= end+1, "Edge outside Rodeo visit")
        if uid in cast:
            require((family, model) == cast[uid], f"Wrong actor #{uid}")
        if not channel:
            edges[uid].append((t, old, new))
        if line in visit["automatic"]:
            events.append((t, uid, channel, old, new, *visit["automatic"][line]))
    require(not visit["applied"] and len(events) in (1, 2)
            and events[0][1:] == (103, 0, 6, 4, "SCENE", 103, 1),
            "Missing accepted initial #103 movie")
    start = events[0][0]
    # The normal final plan can reach #107 before the director closes.
    # A missing END_SCENE is only legal with an open I4 through the EXIT.
    release = events[1][0] if len(events) == 2 else end+1
    require(start < release <= end+1 and (len(events) == 1 or
            events[1][1:] == (103, 0, 4, 2, "END_SCENE", 103, 1)), "Wrong movie release")
    movie = edges[103]
    require(movie and movie[0][1:] == (1, 6) and movie[0][0] <= start and
            movie[1:] == [(start, 6, 4)]+([(release, 4, 2)] if len(events) == 2 else [])
            and [e[1:] for e in edges[104]] in ([], [(1, 6)])
            and [e[1:] for e in edges[105]] in ([], [(1, 2)]),
            "Skipped, replayed or competing Clark movie")
    for uid in (109, 106, 107):
        require(len(edges[uid]) == 1 and edges[uid][0][1:] == (1, 2), f"Missing #{uid} startup")
    # I6 may activate the proxy in the same traversal as the movie edge.
    require(edges[109][0][0] <= start and all(edges[uid][0][0] < release for uid in (106, 107)),
            "Late Clark cast")
    speaker = edges[102]
    if len(events) == 2 and speaker[-2:] == [(release, 2, 1), (release, 1, 2)]:
        speaker = speaker[:-2]
    require(speaker and speaker[0][1:] == (1, 2)
            and [e[1:] for e in speaker[1:]] == [(2, 3), (3, 2)]*12, "Incomplete #102 captions")
    pages = [(a[0], b[0]) for a, b in zip(speaker[1::2], speaker[2::2])]
    require(all(start <= a < b <= release for a, b in pages)
            and all(a[1] < b[0] for a, b in zip(pages, pages[1:])), "Overlapping captions")
    return start, release, pages, edges


def native(trace, visit, end):
    """Reconstruct script branches from actor/rule-specific interpreter calls."""
    start, release, pages, edges = playback(visit, end)
    calls = defaultdict(list)
    previous = 1
    buttons, changes, writes, sends, bit_events, swaps = [], [], [], [], [], []
    for level, stamp, actor, rule, name, result in rows(trace.with_suffix(".trace.ai")):
        t, uid, r = map(int, (stamp, actor, rule))
        require(level.lower() == MAP.lower() and previous <= t <= end+1
                and (uid in WATCH or name.startswith(EXIT)), "Mixed or reversed AI visit")
        previous = t
        node = name if result == "-1" else name+":"+result
        if name.startswith(EXIT):
            changes.append((t, uid, r, node))
        if name == WRITE:
            writes.append((t, uid, r, node))
        if uid == 34 and node == "eProc_SetMainActor":
            swaps.append(t)
        if uid == 34 and node == ENTER+":1":
            calls[t, uid, r].append(node)
        if uid in (104, 105) and name in (ENTER, HELD, "eFunc_TextAffiche"):
            raise ValueError("Return movie active")
        if uid in (102, 103) and name in (ENTER, HELD):
            require(result in ("0", "1"), "Invalid button result")
            buttons.append((t, uid, r, name, int(result)))
        if uid == 103 and r == 3 and node == MAIL[2] and len(changes) == 1:
            sends.append(t)
        if (uid, r) in ((102, 2), (103, 3)) and node in (CHANGE, "eCond_IsCustomBitSet:1"):
            bit_events.append((t, uid, node))
        # Do not keep the thousands of unrelated camera/plan operations.
        if uid in (101, 102, 107, 109) or uid == 103 and t == start:
            calls[t, uid, r].append(node)

    enable = [t for (t, uid, r), seq in calls.items() if (uid, r) == (109, 5) and
              seq == ["eCond_IsValidObject:1", CHANGE]]
    require(len(enable) == 1 and edges[109][0][0] <= enable[0] <= start
            and calls[enable[0], 109, 1].count("eFunc_GetBooleanInArray") == 1
            and calls[enable[0], 109, 6] == ["eProc_KillPerso"]
            and "eCond_IsCustomBitSet:1" in calls[start, 103, 1], "Missing first Clark selector")
    require(buttons and any(uid == 103 for _, uid, *_ in buttons)
            and all(start <= t <= release and ((uid, r, name, ok) == (103, 2, ENTER, 0)
                    or (uid, r, name) == (102, 1, HELD)) for t, uid, r, name, ok in buttons),
            "Unexpected native movie skip or button")
    answers = [t for t, _, _, _, ok in buttons if ok]
    require(len(set(answers)) == len(answers) == 5, "Need five distinct held answers")
    held = [t for t, uid, *_ in buttons if uid == 102]
    require(all(any(a < t < b for a, b in pages[4:9]) for t in held), "Held poll on timed page")
    statuses = [t for (t, uid, r), seq in calls.items() if (uid, r) == (102, 2)
                and seq[:6] == ["eCond_Different:1", NO, NO, NO, NO, YES]]
    require(len(statuses) == 5 and sum(uid == 102 and op == CHANGE for _, uid, op in bit_events) == 5,
            "Missing native /E5 waits or extra speaker signals")
    for i, (a, b) in enumerate(pages):
        opening = calls[a, 102, 1]
        require(MAIL[0] in opening and opening[opening.index(MAIL[0]):][:3] == MAIL
                and "eProc_ChangeMyComport" in opening
                and calls[b, 102, 2][:3] == ["eCond_Different:1", YES, "eProc_ChangeMyComport"]
                and any("eFunc_TextAffiche" in calls[t, 102, 1] for t in range(a, b)),
                f"Missing native text for {232+i}")
        if 4 <= i < 9:
            wait, reply = statuses[i-4], answers[i-4]
            require(a <= wait < reply < b and [t for t in held if a < t < b] == list(range(wait+1, reply+1)),
                    f"Wrong hold for {232+i}")
            signals = [t for t in range(reply+1, b) if calls[t, 102, 2][:6] ==
                       ["eCond_Different:1", NO, NO, NO, YES, CHANGE]]
            require(len(signals) == 1, f"Missing /E4 signal for {232+i}")
            signal = signals[0]
            index = bit_events.index((signal, 102, CHANGE))
            ack = bit_events[index+1:index+3]
            require(len(ack) == 2 and signal <= ack[0][0] <= pages[i+1][0]
                    and ack == [(ack[0][0], 103, "eCond_IsCustomBitSet:1"), (ack[0][0], 103, CHANGE)],
                    f"Missing /E4 acknowledgment for {232+i}")

    require(len(changes) == 2 and changes[0][1:] == (101, 10, EXIT)
            and changes[1][1:] == (107, 1, EXIT), "Wrong submap or retreat requester")
    submap, request = (row[0] for row in changes)
    require([e[1:] for e in edges[101]] == [(1, 3), (3, 5), (5, 4), (4, 2)]
            and edges[101][-1][0] <= submap <= enable[0] and PAIR in calls[submap, 101, 1]
            and calls[submap, 101, 10] == [YES, EXIT], "Missing native #101 submap")
    _, trigger, spawn, finish = (e[0] for e in edges[101])
    require(trigger <= spawn < finish and "PORTAL_RANGE_SEAT:1" in calls[trigger, 101, 1]
            and "eFunc_GenerateObject" in calls[spawn, 101, 1]
            and "eCond_Alw_IsMine:1" in calls[spawn, 101, 1]
            and "eCond_Alw_IsMine:1" in calls[finish, 101, 1] and YES in calls[finish, 101, 1],
            "Unowned #101 range or transit child")
    entries = visit["entries"]
    require(len(entries) == 2 and entries[0][1:] == ("BEGIN", 36) and entries[1][1:] == ("END", 36)
            and entries[0][0] < entries[1][0] < trigger, "Missing direct #36 entry")
    require(len(swaps) == 2 and entries[1][0] < swaps[0] < swaps[1] < trigger,
            "Missing native shell handbacks")
    board, off = swaps
    require(any(t <= board and (a, b) == (5, 11) for t, a, b in edges[34])
            and any(t == board and a in (4, 11) and b == 18 for t, a, b in edges[34])
            and any(board < t < off and (a, b) == (18, 6) for t, a, b in edges[34])
            and (off, 6, 7) in edges[34] and ENTER+":1" in calls[off, 34, 2],
            "Missing #34 exhaustion, boarding or jump")
    require(visit["placements"] == [(submap, 15, 15)], "Missing full submap placement")
    require(end <= request <= end+1 and pages[-1][1] < request
            and any(request-1 <= t <= request for t in sends), "Unbound #103 final signal")
    # Installed I2r1 compares 1,3,...,44,75,98 before 99. A true test
    # alone is ambiguous. d4 (Clark) can already be invalid at this point.
    prefix = MAIL+[NO]*22+[YES]
    tail = ["eProc_SetHitPointsInit", "eFunc_GetHitPoints", PAIR, WRITE, EXIT]
    require(calls[request, 107, 1] in (prefix+["eCond_IsValidObject:0"]+tail,
            prefix+["eCond_IsValidObject:1", "eProc_ActivateObject"]+tail),
            "Wrong #107 signal 99, pair, write or map order")
    require(writes in ([(request, 107, 1, WRITE)],
                       [(release, 103, 1, WRITE), (request, 107, 1, WRITE)]) and
            (len(writes) == 1 or release <= request and len(edges[103]) == 3),
            "Unexpected World writer")
    return dict(start=start, release=release, captions=pages, answers=answers, submap=submap,
                board=board, dismount=off, trigger=trigger,
                request=request, writer=writes[0][0], exit=end)


def save(folder, end):
    before, game = committed(folder/"before"), primary(folder)
    slot = Progress.for_campaign(folder/"before/campaign.json", 1)
    require((before.level, before.revision, before.visited, before.previous, before.entry)
            == (MAP, 1, (MAP,), None, None) and before.campaign_id == game.campaign_id
            and not slot.entry_sha256 and not slot.entry.exists() and not slot.entry_reserve.exists()
            and not (folder/"before/checkpoint-state.entry").exists(), "Not a direct start")
    require((game.previous, game.level, game.revision, game.visited, game.entry)
            == (MAP, HUB, 2, (MAP, HUB), ENTRY), "Wrong committed Mapmonde entry")
    for name, fields in zip(EXIT_FILES, ((MAP, HUB, 0), (HUB,), ENTRY)):
        require((folder/name).read_text(encoding="ascii").lower().split()
                == [str(end), *(str(x).lower() for x in fields)], f"Wrong native {name}")
    raw = transfer(folder, game, end)
    require(raw == (folder/"checkpoint-state.exit").read_bytes() ==
            (folder/"checkpoint-state.entry").read_bytes(), "Changed native transfer")
    applications(folder, [(HUB, raw)])
    saved = values(raw)
    initial = (folder/"entry-update.log").read_bytes().splitlines()[2].split()[2:]
    require(not quest(initial) and quest(saved[7:]) == {KEY}, "Wrong transferred Clark quest")
    log = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    require([s for s in log if s.startswith(("CAMPAIGN ", "Changing level ", "Session complete",
            "Team wipe", "Resuming "))] == [f"CAMPAIGN 1 {MAP} 1", f"Changing level {MAP} -> {HUB}",
            f"CAMPAIGN 2 {HUB} {end+1}", "Session complete"], "Unexpected supervisor sequence")
    return saved


def timeline(frames, proof, saved):
    """Compare the live World with the native departure, including a last-step grant."""
    end = proof["exit"]
    require(math.dist(pose(frames[1])[0], SPAWN) < .1, "Wrong direct spawn")
    driven = [0, 0, 0]
    board, off, trigger = proof["board"], proof["dismount"], proof["trigger"]
    vehicle = frames[board].get("VEHICLE", [])
    require(vehicle[:4] == ["34", "16", "22", "1"] and off-board >= 30
            and math.dist(pose(frames[board])[0], tuple(map(float, vehicle[7:10]))) < 1.6
            and int(frames[off]["KEYS"][0]) & JUMP, "Missing physical boarding or dismount")
    landing = pose(frames[proof["submap"]])
    require(any(math.dist(pose(frames[t])[0], PORTAL) < 25 for t in (trigger-1, trigger))
            and landing[0][1] < -18260 and all(math.dist(p, landing[0]) < .1 for p in landing[1:]),
            "Missing physical #101 approach or arrival")
    for t, f in frames.items():
        require(f["OWNERS"] == ["1", "2", "3", "4"] and f["LIFE"] == ["0"]*5
                and f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["EGATE"] == ["0"]
                and f["SCENE"] == [str(int(proof["start"] <= t < proof["release"]))],
                f"Interrupted party or movie at {t}")
        keys = list(map(int, f["KEYS"][:4]))
        require(not any(keys[1:]) and (t < proof["start"] or not keys[0]), f"Unexpected controls at {t}")
        health = hp(f)
        if t <= end:
            require(all(0 < h <= m for h, m in zip(health[:4], health[4:])), f"Invalid party HP at {t}")
            if 1 < t < trigger:
                # Check travel independently of the pilot's waypoint choices.
                # The native cut and same-map gather can move actors abruptly
                # only after the staged controller takes over.
                distance = math.dist(pose(f)[0], pose(frames[t-1])[0])
                require(distance < 2, f"Discontinuous approach at {t}")
                if keys[0] & 15 and distance > .01:
                    driven[0 if t <= board else 1 if t <= off else 2] += 1
            v = f.get("VEHICLE", [])
            if board < t <= off:
                require(v[:7] == ["34", "16", "22", "2", "1", "1", "14"]
                        and tuple(map(float, v[7:10])) == pose(f)[0]
                        and tuple(map(int, v[17:])) == (health[0], health[4])
                        and not any(map(int, f["SAMPLES"][2:])), f"Invalid installed shell at {t}")
            else:
                require(v[3:4] != ["2"], "Unexpected mounted interval")
        else:
            require(health == (0,)*8 and f["WORLD"][3] == "0" and "VEHICLE" not in f
                    and any(a.startswith("12,World,LevelMapmonde,") for a in f["WORLD"][4:]),
                    f"Wrong live hub at {t}")
        # Registration may close on EXIT, before the final CELLS snapshot.
        if t == end and not {"FLAGS", "CELLS"} & f.keys():
            continue
        require({"FLAGS", "CELLS"} <= f.keys() and quest(f["CELLS"]) ==
                ({KEY} if t >= proof["writer"] or t > end else set()), f"Wrong Clark progress at {t}")
        if t in (end-1, end, end+1):
            live = list(map(int, f["FLAGS"]+f["CELLS"]))
            if t < proof["writer"] and t <= end:
                live[7+(KEY-1)//32] |= 1 << ((KEY-1) % 32)
            require(live == saved, f"Changed World across retreat at {t}")
    require(min(driven) >= 30 and math.dist(pose(frames[board])[0], pose(frames[off])[0]) > 400,
            "Missing controlled approach, ride or walk to #101")


def socket(folder, seat, frames, proof, commits, polls):
    """Derive each expected subscription from the host, never from another peer."""
    end = proof["exit"]
    log = iter(rows(folder/f"p{seat}.log", socket=True))
    require(next(log) == ["ID", str(seat)], "Wrong socket ID")
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=["1", "2", "3", "4"])
    levels = {1: ["1", MAP], end+1: [str(end+1), HUB, *map(str, ENTRY)]}
    votes, sent, ballot = [], {}, []
    samples = arrival_samples = last = 0
    for t, f in frames.items():
        row = next(log)
        while row[0] != "LIFE":
            kind, *fields = row
            if kind == "INPUTT":
                require(fields == [str(len(sent)+1), "0", "0"], "Non-neutral loading heartbeat")
                sent[len(sent)+1] = (0, 0)
            elif kind == "LEVEL":
                require(fields == levels.pop(t, None), f"Wrong P{seat} LEVEL")
            elif kind == "VOTE":
                require(fields[:3] == [str(t-1), "1", "15"] and proof["start"] <= t-1 < proof["release"],
                        f"Unpaired P{seat} vote")
                # The relay can reset the outgoing ballot as route.first advances.
                if len(votes) == 5 and t == end+1 and fields[3:] == ["0"]:
                    votes.append((t-1, 0))
                else:
                    require(len(fields) == 4 and len(votes) < 5
                            and fields[3] == str(VOTE_MASKS[len(votes)]), "Wrong vote progression")
                    votes.append((t-1, int(fields[3])))
            elif kind == "NAME":
                require(t == 1, "Roster changed")
            else:
                require(t == 1 and fields == hello.pop(kind, None), f"Unexpected P{seat} {kind}")
            row = next(log)
        life = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(not hello and t not in levels and row == life_for_slot(life, seat).decode().split(),
                f"Missing P{seat} roster or LIFE at {t}")
        gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
        key = int(f["KEYS"][seat-1])
        if seq:
            src, mask, commit = commits.get((seat, seq), (0, 0, 0))
            require(gen == seat and seq >= last and sent.get(seq) == (src, key) and mask == key
                    and (1 if t <= end else end+1) <= src <= commit < t <= src+45
                    and polls.get((t, seat)) == (seq, gen, key), f"P{seat} unbound input at {t}")
            last = seq
            samples += t <= proof["board"]
            arrival_samples += t > end
        else:
            require(not key and not gen, f"Unsampled P{seat} input")
        for kind in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                     "ACTIVE", "VEHICLE", "SAMPLE", "STATE", "WORLD"):
            if kind in ("FLAGS", "CELLS", "VEHICLE") and kind not in f:
                continue
            data = ["15"] if kind == "ACTIVE" else [str(seq)] if kind == "SAMPLE" else f[kind]
            require(next(log) == [kind, str(t), *data], f"P{seat} divergent {kind} at {t}")
        if len(votes) == seat and not ballot and f["SCENE"] == ["1"] and f["KEYS"][:4] == ["0"]*4 \
                and "CELLS" in f and not quest(f["CELLS"]) and any(a.startswith(MOVIE) for a in f["WORLD"][4:]):
            require(next(log) == ["SKIP", str(t), "1"], f"Missing P{seat} vote on paired scene")
            ballot.append(t)
        if t % 3 == 0 and t < len(frames):
            tag, n, key, src, heading = next(log)
            mask = int(key)
            require(tag == "INPUTT" and [n, src, heading] == [str(len(sent)+1), str(t), str(HEADING)]
                    and 0 <= mask < 64 and (not mask or seat == 1 and t < proof["start"]),
                    f"Unexpected P{seat} timed input")
            sent[int(n)] = t, mask
    require(not levels and next(log, None) is None and sent.get(1) == (0, 0)
            # Staged passengers and movie locks can suppress gameplay samples.
            and samples >= 30 and arrival_samples >= 12
            and len(votes) >= 5 and len(ballot) == 1, f"Incomplete P{seat} recording")
    require(all(sent.get(n) == (src, mask) for (slot, n), (src, mask, _) in commits.items()
                if slot == seat), f"Unsent P{seat} relay commit")
    return votes, ballot[0]


def ballots(folder, frames, proof):
    commits = relay_samples(folder, frames[1]["OWNERS"])
    polls = mailboxes(folder, len(frames), complete=True)
    receipts = list(rows(folder/"accepted.log"))
    require(len(receipts) == 4, "Missing relay approvals")
    common = None
    for seat, row in enumerate(receipts, 1):
        votes, send = socket(folder, seat, frames, proof, commits, polls)
        require(common is None or common == votes, "Divergent vote broadcasts")
        common = votes
        tag, *fields = row
        last, tick, token, voter, lease, owner = map(int, fields)
        require(tag == "ACCEPT" and (token, voter, lease, owner) == (1, seat, seat, seat)
                and votes[seat-1][0] < send == tick <= last <= votes[seat][0],
                f"Stale or reassigned P{seat} ballot")
    marker, = rows(folder/"approval.txt")
    require(marker[1:] == ["1", MAP, "15"] and common[4][0] <= int(marker[0]) == proof["answers"][0]-1,
            "Unbound native approval")
    return [t for t, _ in common[:5]]


def audit(folder):
    folder = Path(folder)
    meta = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
    count = meta["ticks"]
    require(meta["version"] == 1 and meta["mode"] == "diagnostic-start" and (folder/DIAGNOSTIC).is_file()
            and type(count) is int and 1 <= count <= 30000 and re.fullmatch("[a-f0-9]{64}", meta["host"])
            and meta["rules"] == digest(RULES) and meta["retail"] == HASHES and meta["files"] == inventory(folder),
            "Invalid or changed diagnostic recording")
    paths = sorted(folder.glob("*.trace"))
    require(paths, "Missing Rodeo trace")
    raw = paths[0].read_bytes()
    require(raw.splitlines()[0].split() == [b"VISIT", b"1", MAP.encode()], "Wrong source visit")
    visit, = parse_trace(raw)
    boundary = visit["boundary"]
    if not boundary:
        frames = host_frames(folder)
        last = frames[len(frames)]
        raise ValueError(f"No native EXIT by {len(frames)}: P1 {pose(last)[0]}, scene {last['SCENE']}, "
                         f"last watched edges {[(t, k[1], *k[5:]) for _, t, k in visit['rows'] if k[1] in WATCH][-8:]}")
    end = boundary["tick"]
    require(visit["level"] == MAP and boundary["event"] == "EXIT" and not boundary["group"]
            and boundary["target"].lower() == HUB.lower() and len(paths) == 2 and end+60 <= count,
            "Need one native retreat and 60 live hub ticks")
    require(list(rows(folder/"maps.txt")) == [["1", MAP], [str(end+1), HUB]], "Wrong engine visits")
    raw = paths[1].read_bytes()
    require(raw.splitlines()[0].split() == [b"VISIT", b"1", HUB.encode()], "Wrong destination visit")
    hub, = parse_trace(raw)
    require(hub["level"] == HUB and not hub["boundary"] and not hub["applied"] and not hub["automatic"]
            and any(1 <= t <= count-end and k[1:] == (12, 2, 11, 0, 1, 2)
                    for _, t, k in hub["rows"]), "Wrong hub controller")
    clocks(paths[0], MAP, 0, end)
    clocks(paths[1], HUB, end, count)
    proof = native(paths[0], visit, end)
    saved = save(folder, end)
    frames = host_frames(folder)
    require(len(frames) == count, "Wrong host frame count")
    timeline(frames, proof, saved)
    votes = ballots(folder, frames, proof)
    return dict(diagnostic=True, earned=False, players=4, map=MAP, movie=103, speaker=102,
                votes=votes, signal=99, receiver=107, key=KEY, arrival=end+1, destination=HUB,
                revision=2, entry=ENTRY, hub_ticks=count-end, **proof)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    parser.add_argument("--ticks", type=int)
    args = parser.parse_args(argv)
    if args.ticks is not None and (not args.record or not 1 <= args.ticks <= 30000):
        parser.error("--ticks requires --record and 1..30000")
    if args.record and os.name != "nt":
        parser.error("--record requires the Windows host")
    try:
        result = audit(record(args.ticks or 15000) if args.record else args.audit)
    except (OSError, RuntimeError, ValueError, TypeError, IndexError, KeyError, StopIteration, asyncio.TimeoutError) as exc:
        print(f"NOT VERIFIED: {exc}")
        return 1
    print("PASS diagnostic Clark retreat", json.dumps(result))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
