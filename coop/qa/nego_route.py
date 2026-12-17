"""Four private relay seats, retail Nego_10 dialogue and Mapmonde return.

python -B -m qa.nego_route --retail
python -B -m qa.nego_route --record --direct --frames 5400
python -B -m qa.nego_route --record --from-entry FOLDER [--vote-at 900]
python -B -m qa.nego_route --audit FOLDER

--direct is the no-door control ONLY. For insufficient Lums supply an existing
Mapmonde -> Nego_10 campaign directory at map entry. Only its private copy runs.
No prior-route credit. English captions are timed; an optional real movie vote
tests Enter, never Space. A skipped/incomplete dialogue cannot certify the route.
"""
import argparse
import asyncio
from collections import defaultdict
from contextlib import ExitStack, redirect_stdout
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from campaign.compile_events import parse_trace
from net import host
from net.protocol import frame_key
from qa import unlock_profiles as unlock
from qa.checkpoint_live import world_fields
from qa.ending_handoff import (DIAGNOSTIC, FORBIDDEN, ROOT, RULES, committed, digest,
                               inventory, read_line, require, transfer)
from qa.ending_handoff_live import SUBSCRIBE, pump
from qa.first_cage import cage_readers
from qa.grapple_script import KNOWN, read_level
from qa.mask_handoff import EXE, VOTE_MASKS, clocks
from qa.mask_profiles import destination, levels, mind, nodes
from qa.opening_holds import frames, one_file, unique_fields
from qa.playtest_report import _records
from qa.progress_events import FLAGS, WORDS


MAP, HUB = "Nego_10", "Mapmonde"
SNA, HUB_SNA = "nego_10/nego_10.sna", "Mapmonde/Mapmonde.sna"
HASHES = {SNA: unlock.DIGESTS[SNA], HUB_SNA: unlock.DIGESTS[HUB_SNA], "Fix.sna": KNOWN["Fix.sna"]}
RETURN_IDS = {40: 12, 33: 105, 21: 195, 10: 160}
# Controller -> speaker, timeline, English text array. #17 is the zero-ID
# control (no match, DSG20 still zero); #18 and #15 are actual shortfalls.
MOVIES = {
    17: (23, range(20468, 20481), tuple(range(325, 334))),
    18: (24, range(20489, 20499), (*range(325, 331), 336, 339)),
    15: (14, range(20499, 20504), (341, 336, 339)),
}
ACTORS = {
    12: (0x7d1, 10, 11, "NIK_DS1_ZyvaEnvoieTesLums"),
    13: (0xa8d, 11, 12, "NIK_Ray_Nego_2"),
    14: (0x16ed, 12, 13, "NIK_THX_BlaBla_Nego_2"),
    15: (0x1999, 12, 14, "NIK_THX_Nego_2"),
    17: (0x2bd9, 12, 14, "NIK_THX_Nego_1G"),
    18: (0x2dcd, 12, 14, "NIK_THX_Nego_2G"),
    20: (0x31b5, 12, 13, "NIK_THX_BlaBla_Nego_1"),
    22: (0x36ed, 15, 17, "NIK_Ptizetre_nego_cine"),
    23: (0x41d5, 12, 13, "NIK_THX_BlaBla_Nogo_G1"),
    24: (0x43c1, 12, 13, "NIK_THX_BlaBla_Nego_G2"),
}
EXIT_FILES = ("exit-proof.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit")


def retail(base):
    """Resolve both ends of the selector and the two distinct keyboard polls."""
    fix = read_level(base, "Fix.sna")
    word, ptr = cage_readers(fix)

    def text(index):
        table, offset = (0x7514c8, index-20000) if index >= 20000 else (0x74a8b8, index)
        at = ptr(table+4*offset)
        return bytes(fix[at:fix.index(0, at)]).lower()

    require(text(0x505d) == b"nego_10", "Wrong locked-door label")
    for index, operand, node, scan in ((20, 0x19920c, 1, 0x1c), (21, 0x199224, 3, 0x39)):
        entry = ptr(0x6d23d1)+24*index
        at = ptr(entry+4)+8*node
        require(word(0x6d23d1)+24*index+8 == operand and word(entry) > node
                and word(at-8) == 0xf006 and word(at) == scan, "Wrong Fix input binding")
    for movie, (_, timeline, captions) in MOVIES.items():
        script = b"".join(map(text, timeline))
        require(script.count(b"/e120:") == len(captions) and b"/e4:" in script
                and b"/e1301:/e1499:" in script and (b"/e99:" in script) == (movie != 17)
                and all(b"/e5:" not in text(i) and text(i).endswith(b"/e1:")
                        for i in captions if i != 336), "Unexpected timed dialogue")
    require(not text(336).strip() and all(text(i).endswith(b"/e1:") for i in (338, 345))
            and all(b"/e5:" not in text(i) for i in (335, 338, 344, 345)), "Wrong deficit text")

    hub = read_level(base, HUB_SNA, HASHES)
    unlock.hub(hub)
    word, ptr = cage_readers(hub)
    for i, (door, _, _, _, _) in enumerate(reversed(unlock.DOORS)):
        std = ptr(ptr(0xe65bf+i*0x9c+64)+4)
        obj = ptr(ptr(std+12)+4)
        brain = ptr(ptr(obj+12))
        mem = ptr(brain+12)
        require(ptr(obj+4) == std and ptr(ptr(ptr(brain))) == 0xe73a3
                and word(ptr(ptr(ptr(mem))+4)+32) == 8
                and all(word(ptr(mem+s)+8) == door for s in (4, 8)), "Wrong Pastille DSG2")
    nodes(hub, 0xe7cab, (4, 343), (12, 0), (11, 2))
    nodes(hub, 0xe7dab, (4, 86), (11, 8))

    data = read_level(base, SNA, HASHES)
    unlock.negotiation(data)
    word, ptr = cage_readers(data)
    minds = {uid: mind(data, ptr, (std, uid, *spec)) for uid, (std, *spec) in ACTORS.items()}

    def rule(uid, behavior, index=1):
        table = ptr(ptr(ptr(minds[uid])))
        return ptr(ptr(table+12*(behavior-1))+4*(index-1))

    def field(uid, index, kind, expected):
        mem = ptr(minds[uid]+12)
        desc = ptr(ptr(ptr(mem))+4)+16*index
        require(word(desc+4) == kind and all(data.startswith(expected, ptr(mem+s)+word(desc))
                for s in (4, 8)), f"Wrong #{uid} DSG{index}")

    def link(uid, index, other):
        field(uid, index, 9, struct.pack("<I", word(ACTORS[other][0]+12)))

    gate = rule(12, 4)
    field(12, 2, 7, struct.pack("<f", 20))
    field(12, 20, 5, bytes(4))
    nodes(data, gate, (0, 0), (1, 6), (3, 3), (23, 0x1a22d8), (11, 2), (0, 8),
          (2, 11), (11, 19), (3, 249), *unlock.WORLD, (12, 1), (12, 800),
          (2, 5), (11, 19), (3, 249), *unlock.WORLD, (12, 1201), (12, 1400),
          (4, 344), (11, 26), (11, 27))
    route = rule(22, 2)
    # Bind the false-comparison runs in .trace.ai to the retail order,
    # including signals 96 and 97 in the routing actor but not in Ray's proxy.
    for uid, order in ((13, (*range(1, 14), 99)), (22, (*range(1, 15), 96, 97, 99))):
        cursor = rule(uid, 2)
        signals = []
        while data[cursor+6]:
            if data[cursor+7] == 1 and word(cursor) == 4:
                nodes(data, cursor+8, (11, 0), (12, word(cursor+16)))
                signals.append(word(cursor+16))
                if signals[-1] == 99:
                    break
            cursor += 8
        require(tuple(signals) == order, f"Wrong #{uid} mailbox dispatch")
    nodes(data, route+154*8, (0, 0), (1, 4), (11, 0), (12, 99), (0, 8),
          (2, 11), (2, 12), (23, 0x1b5ad8), (11, 20), (12, 1))
    for i, (door, minimum, *_) in enumerate(unlock.DOORS):
        nodes(data, gate+(25+i*8)*8, (0, 0), (1, 4), (11, 27), (12, door),
              (0, 8), (2, 11), (11, 20), (12, minimum))
        nodes(data, route+(175+i*26)*8, (4, 343), (12, RETURN_IDS[door]), (12, 1))
        at = 0x27eb7+(36+i*23)*8
        nodes(data, at, (4, 243), (27, 336), (2, 1), (12, minimum), (11, 6), (39, word(at+40)))
        nodes(data, ptr(ptr(ptr(at+40))), (0, 0), (1, 4), (2, 12), (23, 0x1b5ad8), (11, 20),
              (12, 1), (0, 8), (4, 430), (27, 344), (27, 336), (27, 337), (4, 430),
              (27, 337), (27, 345), (27, 336), (0, 9), (4, 430), (27, 335), (27, 336),
              (27, 337), (4, 430), (27, 337), (27, 338), (27, 336))
    destination(data, ptr, route+273*8, "mapmonde")  # unmatched ID, no key read
    nodes(data, gate+57*8, (0, 0), (1, 6), (11, 19), (11, 20), (0, 8),
          (2, 11), (11, 18), (12, 0), (0, 1), (2, 12), (23, 0x1b5ad8), (11, 20), (0, 8),
          (2, 24), (11, 12), (4, 174), (12, 17), (12, 0), (0, 9),
          (2, 24), (11, 14), (4, 174), (12, 17), (12, 0), (0, 9), (2, 11), (11, 18),
          (12, 1), (0, 1), (2, 12), (23, 0x1b5ad8), (11, 20), (0, 8), (2, 24), (11, 13),
          (4, 174), (12, 17), (12, 0))
    for index, uid in ((12, 18), (14, 15), (13, 17)):
        link(12, index, uid)
    for uid, (speaker, timeline, captions) in MOVIES.items():
        link(uid, 4, 13)
        link(uid, 5, speaker)
        field(uid, 0, 18, struct.pack("<3I", 9, 20, word(ACTORS[22][0]+12)))
        field(uid, 14, 2, bytes([len(timeline)]))
        field(uid, 49, 5, struct.pack("<I", 1129))
        nodes(data, rule(uid, 2)+15*8, (4, 351), *unlock.WORLD, (11, 49), (12, 1))
        for actor, index, texts in ((uid, 15, timeline), (speaker, 0, captions)):
            field(actor, index, 23, struct.pack(f"<{2+len(texts)}I", 14, 40, *texts))
        for index in (8, 106):
            nodes(data, rule(uid, 4, 2)+index*8, (1, 45), (14, 0x19920c))
        field(speaker, 8, 2, b"\0")
        field(speaker, 9, 0, b"\0")
        nodes(data, rule(speaker, 2)+54*8, (0, 0), (1, 4), (11, 6), (12, 120), (0, 8))
        nodes(data, rule(speaker, 3), (0, 1), (11, 9), (0, 8))
        nodes(data, rule(speaker, 3)+35*8, (0, 9), (0, 0), (1, 44), (14, 0x199224),
              (0, 8), (2, 11), (11, 9), (12, 0))
        nodes(data, rule(speaker, 3, 2), (0, 0), (1, 5), (11, 6), (12, 0), (0, 8),
              (0, 0), (1, 4), (11, 6), (12, 1), (0, 8), (2, 9), (11, 8), (4, 69))
        nodes(data, rule(speaker, 3, 2)+130*8, (0, 0), (1, 4), (11, 6), (12, 5),
              (0, 8), (2, 11), (11, 9), (12, 1))


def progress(cells):
    """One-based inclusive GetNumberOfBooleanInArray, not a HUD/ledger count."""
    words = tuple(map(int, cells))
    require(len(words) == 45 and all(0 <= n <= 0xffffffff for n in words), "Invalid World42")
    bits = sum(n << (32*i) for i, n in enumerate(words))
    mask = (1 << 800)-1 | (((1 << 200)-1) << 1200)
    keys = [key for _, _, key, *_ in unlock.DOORS if bits & (1 << (key-1))]
    return bits & mask, keys


def values(raw):
    fields = world_fields(raw)
    return [int.from_bytes(fields[name][-1], "little") for name in FLAGS+WORDS]


def primary(folder):
    game = committed(folder)
    check = host.recovery_report(folder/"campaign.json", game)
    require(check["selected"] == "entry" and check.get("entry") == "primary"
            and not check["pending_ledger"] and not check["completed"] and check["tick"] is None,
            "Expected clean primary map entry")
    return game


def source(folder):
    game = primary(folder)
    require(game.previous == HUB and game.level == MAP and game.revision > 1 and game.entry
            and len(game.entry) == 3 and game.entry[0] == 0 and game.entry[1] in RETURN_IDS,
            "Need Mapmonde -> Nego_10 entry (0, 10/21/33/40, counter)")
    raw = transfer(folder, game, None)
    saved = values(raw)
    bits, keys = progress(saved[len(FLAGS):])
    door = next(row for row in unlock.DOORS if row[0] == game.entry[1])
    require(door[2] not in keys and bin(bits).count("1") < door[1], "Pre-owned door or sufficient Lums")
    return game, raw, 15 if saved[1] else 18, door


def watch(movie):
    # Native watch list is limited to eight. Include all four shared-model
    # speakers, even the inactive ones. ChangeMap calls are always logged.
    return (12, 13, 22, movie, 14, 20, 23, 24)


def playback(visit, movie, end):
    require(not visit["applied"], "Unexpected directed scene")
    speaker, _, texts = MOVIES[movie]
    edges = defaultdict(list)
    events = []
    for line, tick, key in visit["rows"]:
        _, uid, family, model, channel, old, new = key
        require(1 <= tick <= end+1, "Edge outside Nego visit")
        if uid in ACTORS:
            require((family, model) == ACTORS[uid][1:3], f"Wrong identity #{uid}")
        if not channel:
            edges[uid].append((tick, old, new))
        if line in visit["automatic"]:
            events.append((tick, uid, old, new, *visit["automatic"][line]))
    require(len(events) in (1, 2) and events[0][1:] == (movie, 6, 4, "SCENE", movie, 1),
            "Wrong automatic negotiation movie")
    start = events[0][0]
    release = events[1][0] if len(events) == 2 else end+1
    require(start < release <= end+1 and (len(events) == 1 or events[1][4:] == ("END_SCENE", movie, 1))
            and [e[1:] for e in edges[movie]] in ([(1, 6), (6, 4)], [(1, 6), (6, 4), (4, 2)])
            and edges[movie][0][0] < start and not any(edges[i] for i in (15, 17, 18, 19) if i != movie)
            and any(t <= start and k[1:] == (1, 0, 0, 1, 1, 14) for _, t, k in visit["rows"]),
            "Unpaired movie or hero")
    for uid in (12, 13, 22, 14, 20, 23, 24):
        events = edges[uid]
        require(events and events[0][0] <= start and events[0][1:] == (1, 4 if uid == 12 else 2)
                and (uid == speaker or len(events) == 1), f"Wrong actor startup or competing #{uid}")
    pairs = edges[speaker][1:]
    require([e[1:] for e in pairs] == [(2, 3), (3, 2)]*len(texts), "Incomplete timed captions")
    intervals = [(text, a[0], b[0]) for text, a, b in zip(texts, pairs[::2], pairs[1::2])]
    require(all(start < a < b < release for _, a, b in intervals)
            and all(a[2] < b[1] for a, b in zip(intervals, intervals[1:])), "Overlapping dialogue")
    return start, release, intervals


COUNT = "eFunc_GetNumberOfBooleanInArray"
GET = "eProc_GetUsedExitIdentifier"
MAIL = ["eFunc_GetHitPointsMax", "eCond_Different:1", "eProc_SetHitPointsMax"]
NO, YES = "eCond_Equal:0", "eCond_Equal:1"
CHANGE = "eProc_ChangeMyComport"


def native(path, movie, end, report):
    """Function/procedure results are -1. Infer signals only from ordered comparisons."""
    calls = defaultdict(list)
    buttons, writes, requests, reads = [], [], [], []
    previous = 1
    with path.with_suffix(".trace.ai").open(encoding="ascii") as stream:
        for line in stream:
            name, tick, uid, rule, node, result = line.split()
            tick, uid, rule = int(tick), int(uid), int(rule)
            require(name.lower() == MAP.lower() and previous <= tick <= end+1
                    and (uid in watch(movie) or node.startswith("eProc_ChangeMap")), "Mixed AI visit")
            previous = tick
            if node in ("eCond_PressedBut", "eCond_JustPressedBut"):
                require(result in ("0", "1"), "Invalid button poll")
                buttons.append((tick, uid, rule, node, int(result)))
            if node.startswith("eProc_ChangeMap"):
                requests.append((tick, uid, rule, node, result))
            if node == "eProc_SetBooleanInArray":
                writes.append((tick, uid, rule, result))
            if node == GET:
                reads.append((tick, uid, rule))
            if uid in (14, 20, 23, 24) and node == "eFunc_TextAffiche":
                require(uid == MOVIES[movie][0] and rule == 1, "Competing text speaker")
            if uid in (12, 13, 22, MOVIES[movie][0]):
                calls[tick, uid, rule].append(node if result == "-1" else node+":"+result)
    status5 = [tick for (tick, uid, rule), seq in calls.items() if uid == MOVIES[movie][0] and rule == 2
               and seq[:6] == ["eCond_Different:1", NO, NO, NO, NO, YES]]
    report.update(writes=writes, requests=requests, entry_reads=reads,
                  polls=len(buttons), answers=[row for row in buttons if row[-1]],
                  text_status5_ticks=status5,
                  held_polls=[row for row in buttons if row[3] == "eCond_PressedBut"][:10])
    return calls, buttons


def dialogue(calls, buttons, movie, start, release, intervals):
    speaker = MOVIES[movie][0]
    require(buttons and all(start < t <= release and (actor, rule, node) ==
            (movie, 2, "eCond_JustPressedBut") for t, actor, rule, node, _ in buttons),
            "Unexpected speaker/held action or missing movie Enter poll")
    require([t for t, *_ in buttons] == list(range(start+1, buttons[-1][0]+1))
            and buttons[-1][0] >= release-1, "Broken movie polling clock")
    shown = [t for (t, uid, rule), seq in calls.items() if uid == speaker and rule == 1
             for node in seq if node == "eFunc_TextAffiche"]
    require(shown == [t for _, a, b in intervals for t in range(a, b+1)], "Missing native text display")
    for _, first, last in intervals:
        opening = calls[first, speaker, 1]
        require(opening[-4:-2] == [YES, CHANGE] and MAIL[0] in opening
                and opening[opening.index(MAIL[0]):][:3] == MAIL and
                all(calls[t, speaker, 2] == ["eCond_Different:0"] for t in range(first, last))
                and calls[last, speaker, 2] == ["eCond_Different:1", YES, CHANGE],
                f"Missing signal 120 or non-timed caption at {first}")


def decisions(calls, report, door, start, intervals, end):
    index = unlock.DOORS.index(door) if door else None
    tests = [YES if i == index else NO for i in range(4)]
    count = [COUNT, COUNT, GET]
    reads = report["entry_reads"]
    require([r[1:] for r in reads] == [(12, 1), (13, 1)] + ([(13, 1)] if door else []),
            "Missing gate/negotiation macro reads")
    gate, signal = reads[0][0], reads[1][0]
    require(gate <= start < signal < intervals[-1][1] and len(report["writes"]) <= 1
            and all(row == (report["release"], report["movie"], 1, "-1") for row in report["writes"]),
            "Bad count timing or unexpected Boolean write")
    seq = calls[gate, 12, 1]
    at = seq.index(GET)
    require(seq[at-4:at+6] == ["eFunc_DistanceToPerso", "eCond_Lesser:1", *count, *tests,
            "eCond_Lesser:"+str(int(bool(door)))], "Wrong fixed hero/door/shortfall predicate")
    macro = []
    for test in tests:
        macro.append(test)
        if test == YES:
            macro.extend(["eCond_GreaterOrEqual:0", "eProc_IntToText", YES if report["movie"] == 15 else NO,
                          "eProc_FormateTexte", "eProc_FormateTexte"])
    for i, (tick, _, _) in enumerate(reads[1:]):
        seq = calls[tick, 13, 1]
        expected = MAIL + [NO]*(13 if i else 3) + [YES] + count + macro
        require(seq[:len(expected)] == expected and (not i or seq[len(expected):] == ["eProc_KillPerso"]),
                f"Wrong #13 signal {99 if i else 4} or threshold decision")
    require(len(report["requests"]) == 1, "Expected exactly one native map request")
    request, *identity = report["requests"][0]
    require(identity == [22, 1, "eProc_ChangeMap", "-1"] and end <= request <= end+1
            and intervals[-1][2] < request and (not door or reads[-1][0] == request),
            "Wrong #22 request or closing macro")
    dispatch = MAIL + [NO]*16 + [YES, "eProc_SetHitPointsInit", "eFunc_GetHitPoints"]
    dispatch += [NO]*4 if not door else [NO]*index + [YES, "eProc_SetUsedExitIdentifier",
                                                       "eFunc_GetBooleanInArray"]
    require(calls[request, 22, 1] == dispatch+["eProc_ChangeMap"], "Wrong #22 signal 99 or key branch")
    report.update(gate=gate, signal4=signal, signal99=request, key_read=door[2] if door else None)


def ballots(folder, vote_at, votes, report):
    require((folder/"accepted.log").is_file() and (folder/"sent.log").is_file(), "Missing ballot logs")
    accepted = [row for _, row in _records(folder/"accepted.log", b"ACCEPT", 6)]
    sent = [row for _, row in _records(folder/"sent.log", b"SKIP", 3)]
    marker = folder/"movie-skip-applied.txt"
    report.update(votes=votes, sent=sent, accepted=accepted)
    if not vote_at:
        require(len(votes) == 1 and not (accepted or sent or report["answers"] or marker.exists()),
                "Unexpected movie input")
        return
    require(len(votes) == 5 and len(accepted) == len(sent) == 4, "Missing unanimous vote")
    for seat, (send, receipt) in enumerate(zip(sent, accepted), 1):
        last, tick, token, voter, lease, owner = receipt
        require(send == (seat, tick, 1) and (token, voter, lease, owner) == (1, seat, seat, seat)
                and tick == max(vote_at, votes[seat-1]+1) <= last <= votes[seat],
                "Stale or reassigned movie vote")
    applied, *fields = marker.read_text(encoding="ascii").lower().split()
    applied = int(applied)
    require(fields == ["1", MAP.lower(), "15"] and votes[-1] <= applied and
            report["answers"] == [(applied+1, report["movie"], 2, "eCond_JustPressedBut", 1)],
            "Missing unique native Enter after approval")
    report["approval"] = applied


def streams(folder, before, after, count, end, start, release, initial, arrival, vote_at, report):
    """Reconstruct each socket's subscribed projection, including the exit reset."""
    votes = []
    with ExitStack() as stack:
        peers = []
        for seat in range(1, 5):
            peer = stack.enter_context((folder/f"peer-{seat}.log").open("rb"))
            header = [f"ID {seat}", "ROSTER 15", *(f"NAME {n} Player {n}" for n in range(1, 5)),
                      "GENERATIONS 1 2 3 4"]
            require(all(read_line(peer) == line.encode() for line in header), "Wrong lobby")
            peers.append(peer)
        expected = progress(initial[len(FLAGS):]) if initial else (0, [])
        require(progress(arrival[len(FLAGS):]) == expected and arrival[1] == 1,
                "Changed Lum bits, door key or missing World20 on departure")
        report.update(lums=bin(expected[0]).count("1"), owned_doors=expected[1])
        for t, row in frames(one_file(folder, "*.world.log"), count):
            scene = start <= t < release
            require(row["OWNERS"] == ["1", "2", "3", "4"] and row["STATE"][3] == "1"
                    and row["EXTRA"][0] == "12" and row["LIFE"] == ["0"]*5
                    and row.get("ACTIVE", ["15"]) == ["15"]
                    and row["SCENE"] == [str(int(scene))] and row["EGATE"] == ["0"]
                    and row["KEYS"][:4] == ["0"]*4, f"Lost seat, scene or unexpected input at {t}")
            world, extra = row["WORLD"], row["EXTRA"]
            hp = list(map(int, world[:2]+extra[4::5]))
            caps = list(map(int, row["MAXHP"]+extra[5::5]))
            if t <= end:
                require(all(0 < h <= c <= 110 for h, c in zip(hp, caps)), f"Invalid Nego health at {t}")
            else:
                # Only the verified Mapmonde visit uses 0/0 avatars. LIFE and
                # seat presence still apply, including on the first hub tick.
                require(world[3] == "0" and any(s.startswith("12,World,LevelMapmonde,") for s in world[4:]),
                        f"Missing Mapmonde controller at {t}")
                require(hp == caps == [0]*4, f"Invalid Mapmonde health at {t}")
            if t != end or {"FLAGS", "CELLS"} & row.keys():
                require({"FLAGS", "CELLS"} <= row.keys() and progress(row["CELLS"]) == expected,
                        f"Missing World or changed Lums/door keys at {t}")
                live = list(map(int, row["FLAGS"]+row["CELLS"]))
                if t == 1:
                    require(live == initial if initial else live[1] == 0, "Wrong Nego start")
                if t == end+1:
                    require(live == arrival, "Changed Mapmonde arrival")
            lines = []
            if t in (1, end+1):
                game = before if t == 1 else after
                lines.append(f"LEVEL {t} {game.level}"+"".join(f" {i}" for i in game.entry or ()))
            lines.append(f"LIFE {t} 0 0")
            for kind in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                         "ACTIVE", "STATE", "WORLD"):
                if kind == "ACTIVE":
                    lines.append(f"ACTIVE {t} 15")
                elif kind in row:
                    lines.append(f"{kind} {t} "+" ".join(row[kind]))
            for line in lines:
                encoded = line.encode("ascii")
                for seat, peer in enumerate(peers, 1):
                    require(read_line(peer) == encoded, f"P{seat} divergent {line.split()[0]} at {t}")
            if peers[0].peek(1)[:1] == b"V":
                reset = t == end and scene and len(votes) == 5
                require(scene and (reset or len(votes) < 5), "Unexpected ballot")
                mask = 0 if reset else VOTE_MASKS[len(votes)]
                require(all(read_line(p) == f"VOTE {t} 1 15 {mask}".encode() for p in peers),
                        f"Divergent movie vote at {t}")
                if not reset:
                    votes.append(t)
        require(all(not p.read(1) for p in peers), "Extra socket data")
    require(votes[:1] == [start], "Missing opening movie ballot")
    ballots(folder, vote_at, votes, report)


def applications(folder, entries):
    events = (folder/"checkpoint.log").read_text(encoding="ascii").lower().splitlines()
    require([s for s in events if s.startswith(("entry ", "restore ", "reject ", "revisit ", "preview "))]
            == [f"entry {level.lower()} player" for level, _ in entries], "Wrong native restore")
    lines = (folder/"entry-update.log").read_bytes().splitlines(keepends=True)
    require(len(lines) == 6*len(entries), "Unexpected pre-actor application")
    for i, (level, raw) in enumerate(entries):
        block = lines[6*i:6*i+6]
        require(block[0].lower().split() == [b"entry", level.lower().encode()] and
                block[3].split() == [b"APPLIED", b"1"], "Unapplied entry")
        for at, phase in ((1, 1), (4, 2)):
            require(frame_key(block[at]) == (b"FLAGS", phase) and frame_key(block[at+1]) ==
                    (b"CELLS", phase), "Incomplete pre-actor evidence")
        require(list(map(int, block[4].split()[2:]+block[5].split()[2:])) == values(raw),
                "Pre-actor World differs from transfer")


def handoff(folder, before, incoming, door, end):
    after = primary(folder)
    entry = (RETURN_IDS[door[0]], 1, before.entry[2]) if door else (0, 0, 0)
    history = before.visited if HUB in before.visited else before.visited+(HUB,)
    require(after.previous == MAP and after.level == HUB and after.campaign_id == before.campaign_id
            and after.visited == history and after.revision == before.revision+1
            and after.entry == entry, "Wrong committed route or return identifier")
    for name, fields in zip(EXIT_FILES, ((MAP, HUB, 0), (HUB,), entry)):
        require((folder/name).read_text(encoding="ascii").lower().split() ==
                [str(end), *(str(v).lower() for v in fields)], f"Wrong {name}")
    raw = transfer(folder, after, end)
    require((folder/"checkpoint-state.exit").read_bytes() == raw ==
            (folder/"checkpoint-state.entry").read_bytes(), "Changed Mapmonde transfer")
    entries = []
    if incoming:
        require((folder/"before/checkpoint-state.entry").read_bytes() == incoming, "Wrong Nego transfer")
        entries.append((MAP, incoming))
    else:
        require(not (folder/"before/checkpoint-state.entry").exists(), "Undeclared entry")
    applications(folder, entries+[(HUB, raw)])
    log = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    require([s for s in log if s.startswith(("CAMPAIGN ", "Changing level ", "Session complete",
             "Team wipe", "Resuming "))] == [f"CAMPAIGN {before.revision} {MAP} 1",
             f"Changing level {MAP} -> {HUB}", f"CAMPAIGN {after.revision} {HUB} {end+1}",
             "Session complete"], "Wrong supervisor sequence")
    return after, values(raw)


def audit(folder, report=None):
    report = {} if report is None else report
    meta = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
    count, vote_at = meta["frames"], meta["vote_at"]
    require(meta["version"] == 1 and meta["mode"] in ("direct", "from-entry")
            and type(count) is int and 1 <= count <= 12000
            and type(vote_at) is int and 0 <= vote_at < count
            and (folder/DIAGNOSTIC).is_file() and meta["files"] == inventory(folder)
            and meta["retail"] == HASHES and meta["rules"] == digest(RULES)
            and re.fullmatch("[a-f0-9]{64}", meta["host"]), "Invalid or changed recording")
    paths = sorted(folder.glob("*.trace"))
    require(paths, "No native visit")
    raw = paths[0].read_bytes()
    require(raw.partition(b"\n")[0].rstrip(b"\r").lower() == b"visit 1 nego_10", "Wrong Nego visit")
    first, = parse_trace(raw)
    boundary = first["boundary"]
    end = boundary["tick"] if boundary else count
    prior = folder/"before" if boundary else folder
    if meta["mode"] == "from-entry":
        before, incoming, movie, door = source(prior)
    else:
        before, incoming, movie, door = committed(prior), None, 17, None
        require((before.level, before.revision, before.visited, before.entry, before.previous) ==
                (MAP, 1, (MAP,), None, None), "Not a fresh direct control")
    report.update(diagnostic=True, players=4, mode=meta["mode"], entry=before.entry,
                  movie=movie, speaker=MOVIES[movie][0], door=door, boundary=boundary,
                  speaker_edges=[(t, *k[5:]) for _, t, k in first["rows"] if k[1] == MOVIES[movie][0]])
    if not boundary:
        report["accepted"] = [row for _, row in _records(folder/"accepted.log", b"ACCEPT", 6)]
        for t, frame in frames(one_file(folder, "*.world.log"), count):
            if "CELLS" in frame:
                bits, keys = progress(frame["CELLS"])
                report.update(last_world=t, lums=bin(bits).count("1"), owned_doors=keys)
    calls, buttons = native(paths[0], movie, end, report)
    require(boundary and boundary["event"] == "EXIT" and boundary["target"].lower() == HUB.lower()
            and not boundary["group"] and len(paths) == 2 and 1 < end <= count-60,
            "Need one natural Mapmonde return and 60 hub ticks")
    hub, = parse_trace(paths[1].read_bytes())
    require(hub["level"].lower() == HUB.lower() and not hub["boundary"]
            and any(k[1:] == (12, 2, 11, 0, 1, 2) for _, _, k in hub["rows"]), "Wrong hub visit")
    clocks(paths[0], MAP, 0, end)
    clocks(paths[1], HUB, end, count)
    start, release, intervals = playback(first, movie, end)
    report.update(captions=intervals, scene=start, release=release)
    dialogue(calls, buttons, movie, start, release, intervals)
    decisions(calls, report, door, start, intervals, end)
    after, arrival = handoff(folder, before, incoming, door, end)
    streams(folder, before, after, count, end, start, release, values(incoming) if incoming else None,
            arrival, vote_at, report)
    report.update(insufficient=bool(door), return_entry=after.entry, arrival=end+1,
                  hub_ticks=count-end, shared_ticks=count)
    return report


async def peer(reader, writer, greeting, folder, seat, vote_at, sent):
    here = turn = voted = False
    scene = None
    with (folder/f"peer-{seat}.log").open("xb") as out:
        out.write(greeting)
        while line := await reader.readline():
            out.write(line)
            if not vote_at or voted:
                continue
            if line.startswith(b"LEVEL "):
                here = line.split()[1:3] == [b"1", MAP.encode()]
            elif line.startswith(b"SCENE "):
                _, tick, token = line.split()
                scene = tick if token == b"1" else None
            elif line.startswith(b"VOTE "):
                turn = line.split()[2:] == [b"1", b"15", str(VOTE_MASKS[seat-1]).encode()]
            elif here and turn and line.startswith(b"WORLD ") and line.split()[1] == scene and int(scene) >= vote_at:
                voted = True
                writer.write(b"SKIP "+scene+b" 1\n")
                print("SKIP", seat, int(scene), 1, file=sent, flush=True)
                await writer.drain()


async def session(work, folder, count, vote_at, sent):
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4, persistent=True,
                           campaign=folder/"campaign.json", level=MAP, rules=RULES, frames=count,
                           trace_dir=folder, record_world=True, pause_budget=15)
    closed = asyncio.Event()
    engine = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], [engine]
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before READY")
            await asyncio.sleep(.02)
        for seat in range(1, 5):
            reader, writer = await asyncio.open_connection(args.bind, args.port)
            writer.write(b"JOIN\n")
            await writer.drain()
            greeting = await reader.readline()
            peers.append((reader, writer, greeting))
            require(greeting == b"ID %d\n" % seat, "Wrong seat")
        for seat, (reader, writer, greeting) in enumerate(peers, 1):
            writer.write(SUBSCRIBE+b"FLAGS\nCELLS\nVOTES\n")
            await writer.drain()
            tasks.append(asyncio.create_task(peer(reader, writer, greeting, folder, seat, vote_at, sent)))
        tasks.append(asyncio.create_task(pump(peers)))
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for _, writer, _ in peers:
            writer.close()
        await asyncio.gather(*(w.wait_closed() for _, w, _ in peers), return_exceptions=True)


def copy_campaign(src, dst):
    for path in src.glob("campaign.json*"):
        if not path.name.endswith(".lock"):
            require(path.is_file() and not path.is_symlink(), "Invalid campaign companion")
            shutil.copyfile(path, dst/path.name)


def record(origin, count, vote_at):
    from qa.guide_guests import observe_votes
    retail(levels())
    movie = 17
    if origin:
        original, raw, movie, door = source(origin)
        print("Copied-entry prerequisites", original.entry, "door", door, "Lums",
              bin(progress(values(raw)[len(FLAGS):])[0]).count("1"), flush=True)
    meta = dict(version=1, mode="from-entry" if origin else "direct", frames=count, vote_at=vote_at,
                retail=HASHES, host=digest(EXE), rules=digest(RULES))
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-nego-", dir=base))
    print("Nego evidence", meta["mode"], folder, flush=True)
    (folder/DIAGNOSTIC).write_text(meta["mode"]+"; no campaign credit.\n", encoding="ascii")
    if origin:
        copy_campaign(origin, folder)
        staged, incoming, *_ = source(folder)
        require(staged.snapshot == original.snapshot and incoming == raw, "Source changed while copying")
    next_map = host.next_map

    def observe(work, route, permission=None):
        before = folder/"before"
        before.mkdir()
        copy_campaign(folder, before)
        if (work/"checkpoint-state.entry").exists():
            shutil.copyfile(work/"checkpoint-state.entry", before/"checkpoint-state.entry")
        for name in EXIT_FILES:
            if (work/name).is_file():
                shutil.copyfile(work/name, folder/name)
        return next_map(work, route, permission)

    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-nego-") as tmp:
        work = Path(tmp)
        for key in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "TMPDIR"):
            clean[key] = tmp
        clean.update(OSO_ENTRY_TRACE="1", OSO_AI_WATCH=",".join(map(str, watch(movie))),
                     OSO_PROFILE=str(work/"profile"))
        with patch.dict(os.environ, clean, clear=True), patch.object(host, "next_map", observe), \
                host.campaign_writer(folder/"campaign.json"), \
                (folder/"accepted.log").open("x", encoding="ascii") as accepted, observe_votes(accepted), \
                (folder/"sent.log").open("x", encoding="ascii") as sent, \
                (folder/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
            try:
                asyncio.run(asyncio.wait_for(session(work, folder, count, vote_at, sent), 180+count/20))
            finally:
                for name in (*FORBIDDEN, "checkpoint.log", "entry-update.log", "checkpoint-state.entry"):
                    if (work/name).is_file():
                        target = "movie-skip-applied.txt" if name == "skip-applied.txt" else name
                        shutil.copyfile(work/name, folder/target)
    require((digest(EXE), digest(RULES)) == (meta["host"], meta["rules"]), "Changed host or rules")
    meta["files"] = inventory(folder)
    (folder/"handoff.json").write_text(json.dumps(meta, indent=2), encoding="ascii")
    return folder


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--retail", action="store_true")
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    start = parser.add_mutually_exclusive_group()
    start.add_argument("--direct", action="store_true")
    start.add_argument("--from-entry", type=Path)
    parser.add_argument("--frames", type=int)
    parser.add_argument("--vote-at", type=int, help="first eligible WORLD tick for four ordered SKIP votes")
    args = parser.parse_args(argv)
    if args.record:
        if os.name != "nt" or not (args.direct or args.from_entry):
            parser.error("--record requires Windows and explicit --direct or --from-entry FOLDER")
        count = args.frames if args.frames is not None else 5400
        if not 1 <= count <= 12000 or (args.vote_at is not None and not 1 <= args.vote_at < count):
            parser.error("Use 1..12000 frames and a positive vote tick before the end")
    elif args.direct or args.from_entry or args.frames is not None or args.vote_at is not None:
        parser.error("Start and input options require --record")
    report = {}
    try:
        if args.retail:
            retail(levels())
            print("Verified PC Nego_10 scripts only: timed English captions, Enter movie, Space held,",
                  "Mapmonde doors", unlock.DOORS)
            return 0
        folder = args.audit or record(args.from_entry, count, args.vote_at or 0)
        audit(folder, report)
        print("PASS insufficient Lums" if report["insufficient"] else "PASS no-door control ONLY",
              json.dumps(report))
        return 0
    except (OSError, RuntimeError, ValueError, KeyError, TypeError, IndexError, asyncio.TimeoutError) as exc:
        print("NOT VERIFIED:", exc, json.dumps(report), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

