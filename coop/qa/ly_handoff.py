"""Private four-peer Bast_22 barrel rescue -> Ly -> Learn_60 -> cold restart.

python -B -m qa.ly_handoff --record --observe --after 9000
python -B -m qa.ly_handoff --record --observe --p2-exit
python -B -m qa.ly_handoff --observe --audit FOLDER
python -B -m qa.ly_handoff --record --exit-route 120:1 12:17 60:0
python -B -m qa.ly_handoff --audit FOLDER

The exit example is exploratory. Supply measured P1 ticks:mask steps; P2
uses the measured first throw and feedback resupplies. With no exit recipe
stop at the post-grant pose. --observe reports incomplete captures without
claiming a handoff. A direct, empty Bast_22 campaign proves no prior Story
visit. Only --record starts a host, and it always creates a new directory.
"""
import argparse
import asyncio
from contextlib import ExitStack, redirect_stdout
import json
import math
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from abilities.early_route import CompassGuest
from campaign import staged_profiles
from campaign.compile_events import parse_trace
from net import host
from net.checkpoints import registered_progress
from net.progress import Progress
from net.protocol import frame_key
from qa import ability_live, grapple_script, grapple_unlock, ly_departure
from qa.checkpoint_live import world_fields
from qa.controls_live import Exercise, IDLE
from qa.ending_handoff import (DIAGNOSTIC, FORBIDDEN, ROOT, RULES, committed, digest,
                                inventory, require, transfer)
from qa.flag_sync import samples
from qa.grapple_live import BIT, WORD, step
from qa.grapple_persistence import natural_save
from qa.grapple_resupply import AllPanels, LIMIT, p2_carry
from qa.guide_guests import observe_votes
from qa.mask_handoff import EXE, VOTE_MASKS, clocks
from qa.opening_holds import one_file, unique_fields
from qa.progress_events import FLAGS, WORDS
from qa.progress_reload import restored_values
from qa.story_live import Party
from qa.switch_live import rows
from world import barrel_panels as barrels


SOURCE, TARGET = "Bast_22", "Learn_60"
WATCH = "21,45,48,49,34,43"
PORTAL = (152.50, -262.47, -25.23)
POWER = 1 << BIT
REST = 120
SPEAKER = (49, 29, 39, 0)
LY = (45, 29, 35, 0)
MACHINE = (48, 32, 38, 0)
EXIT = (34, 23, 27, 0)
HELD = "eCond_PressedBut"
CHANGE = "eProc_ChangeOneCustomBit"
SWITCH = "eProc_ChangeMyComport"
CHANNELS = (b"FLAGS", b"CELLS", b"SCENE", b"KEYS", b"ACTIVE")
# #49 DSG0 uses English 180..200, 202..204. 190, 202 and 203 are timed.
BLOCKING = (*range(10), *range(11, 21), 23)


def scripts():
    """Verify the installed DSG49 operand and the staged #34 selector."""
    base = staged_profiles.levels()
    path = "Bast_22/Bast_22.sna"
    grapple_script.rescue(grapple_script.read_level(base, path))
    refs = staged_profiles.fixed(grapple_script.read_level(base, "Fix.sna"))
    header = ROOT/"campaign/oso_staged_teleport.h"
    profile = (0x8ee1, 0xac407, grapple_script.KNOWN[path])
    with patch.dict(staged_profiles.PROFILES, {SOURCE: profile}):
        staged_profiles.verify(base, (SOURCE, "OLP_FinDeMap", "learn_60", 34, 23, 27, 15,
                                      50, 152, 220, 28), staged_profiles.shapes(header.read_text()), refs)


def ai_calls(trace):
    for level, tick, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        require(level == SOURCE, "Mixed native AI visits")
        yield int(tick), int(actor), int(rule), node, int(value)


def transitions(edges, identity):
    return [(e[0], e[5], e[6]) for e in edges if e[1:5] == identity]


def controller_calls(edges, calls):
    """Only #48 I2 polls panel IDs. I3 can run in the same interpreter tick."""
    path = transitions(edges, MACHINE)
    if not path or path[0][1:] != (1, 2):
        return
    stop = path[1][0] if len(path) > 1 else None
    for t, uid, rule, node, value in calls:
        if stop is not None and t > stop:
            break
        if uid != 48 or t < path[0][0]:
            continue
        yield t, rule, node, value
        # A true r4 equality or bit write alone is not a behavior boundary.
        if t == stop and (rule, node, value) == (4, SWITCH, -1):
            break


def rescue(run, trace, edges, calls, cells, end):
    order = [e[1] for e in edges if e[1] in barrels.PANELS and e[2:] == (14, 18, 0, 2, 3)]
    require(len(order) == 3 and set(order) == barrels.PANELS.keys(), "Need three different panel hits")
    proof = barrels.verify_panels(run, order)
    identities = (LY, MACHINE, *((uid, 14, 18, 0) for uid in order))
    actions = [(e[0], e[1], e[5], e[6]) for e in edges if e[1:5] in identities]
    started = transitions(edges, MACHINE)
    require(len(started) >= 2 and started[0][1:] == (1, 2) and started[1][1:] == (2, 3) and
            started[0][0] < proof["hits"][0]["activation"], "Late or bypassed controller startup")
    machine = list(controller_calls(edges, calls))
    before = {t: v for t, v in cells.items() if t < end}
    require(len(before) == end-1, "Missing pre-exit CELLS")
    done, scene, grant = grapple_unlock.verify(before, actions, machine)
    threshold = [(r, name, v) for t, r, name, v in machine if t == done and
                 (name == "eCond_IsValidObject" and r <= 3 or r == 4 and name in ("eCond_Equal", CHANGE))]
    require(threshold == [(r, "eCond_IsValidObject", 0) for r in (1, 2, 3)] +
            [(4, "eCond_Equal", 1), (4, CHANGE, -1)], "Wrong three-invalid threshold pass")
    require(not any(t < done and r == 4 and (name == CHANGE or name == "eCond_Equal" and v)
                    for t, r, name, v in machine), "Premature machine threshold")
    require(cells[grant][WORD] == cells[grant-1][WORD] | POWER, "Ambiguous grant word")
    proof["rescue"] = barrels.award_timeline(trace, edges, proof["hits"], done, scene, grant)
    for rule, panel in enumerate((19, 22, 23), 1):
        retired = proof["rescue"]["retired"][panel]
        require(all(v == (t < retired) for t, r, name, v in machine
                    if r == rule and name == "eCond_IsValidObject"),
                f"Machine {panel} validity disagrees with WORLD retirement")
    return proof


def ballots(run, votes, token, first, answer):
    decisions = list(rows(run/"accepted.log"))
    marker = run/"dialogue/skip-applied.txt"
    if not token:
        require(not votes and not decisions and not marker.exists(), "Vote without a Ly movie")
        return []
    # announce() runs after a complete relay batch, not necessarily on the
    # movie's very first frame.
    require(votes and votes[0][0] >= first and [(s, audience, mask) for _, s, audience, mask in votes] ==
            [(token, 15, mask) for mask in VOTE_MASKS] and len(decisions) == 4,
            "Missing unanimous dialogue vote")
    accepted = []
    for seat, (tag, *fields) in enumerate(decisions, 1):
        last, tick, scene, voter, lease, owner = map(int, fields)
        require(tag == "ACCEPT" and (scene, voter, lease, owner) == (token, seat, seat, seat)
                and first <= tick <= last <= votes[seat][0] and votes[seat-1][0] < tick,
                "Stale vote, wrong audience or lease")
        accepted.append(last)
    applied, = rows(marker)
    require(applied[1:] == [str(token), SOURCE, "15"] and votes[-1][0] <= int(applied[0]) == answer-1,
            "Unbound native dialogue approval")
    return accepted


def dialogue(run, edges, calls, keys, scenes, votes, done, scene):
    """The skip branch I4 -> I8 can also reach the write. Never count it."""
    ly = transitions(edges, LY)
    require(len(ly) >= 3 and ly[0] == (1, 1, 6) and ly[1][1:] == (6, 4)
            and ly[2] == (scene, 4, 2) and done <= ly[1][0] < scene, "Skipped or missing Ly playback")
    start = ly[1][0]
    require((start, 45, 1, "eCond_IsCustomBitSet", 1) in calls, "Missing Ly activation signal")
    require(not any(uid == 45 and node in (HELD, "eCond_JustPressedBut") and value
                    for _, uid, _, node, value in calls), "Native movie skip accepted")
    replies = [t for t, uid, rule, node, v in calls if (uid, rule, node, v) == (49, 1, HELD, 1)]
    require(len(set(replies)) == len(replies) == len(BLOCKING), "Expected 21 distinct Ly subtitle answers")
    token = scenes[replies[0]][0]
    speaker = transitions(edges, SPEAKER)
    playback = [r for r in rows(one_file(run, "*.trace")) if r[0] == "AUTO" or
                (r[0] == "EDGE" and int(r[1]) == scene and int(r[3]) == 49 and r[6] == "0" and "1" in r[7:])]
    expected = ([["AUTO", str(start), "SCENE", "45", str(token)],
                 ["AUTO", str(scene), "END_SCENE", "45", str(token)]] if token else [])
    # The voted movie resets #49 after END_SCENE, on #45's I4 -> I2 tick.
    # This is not a 25th caption. Keep the legacy no-reset recording shape.
    if speaker[-2:] == [(scene, 2, 1), (scene, 1, 2)]:
        reset = [(node, v) for t, uid, r, node, v in calls
                 if (t, uid, r) == (scene, 49, 1) and node in (SWITCH, "eProc_DesactivateObject")]
        require(token and (start, 45, 1, "eProc_ActivateObject", -1) in calls and
                reset == [(SWITCH, -1), ("eProc_DesactivateObject", -1), (SWITCH, -1)],
                "Unbound Ly speaker reset")
        expected.extend(["EDGE", str(scene), SOURCE, *map(str, SPEAKER), str(a), str(b)]
                        for a, b in ((2, 1), (1, 2)))
        speaker = speaker[:-2]
    require(speaker and speaker[0][1:] == (1, 2) and
            [e[1:] for e in speaker[1:]] == [(2, 3), (3, 2)]*24, "Incomplete Ly caption intervals")
    prompts = [(a[0], b[0]) for a, b in zip(speaker[1::2], speaker[2::2])]
    require(all(prompts[i][0] < t < prompts[i][1] for i, t in zip(BLOCKING, replies))
            and start <= prompts[0][0] and prompts[-1][1] <= scene, "Answer outside blocking subtitle")
    require(all(scenes[t] == (token,) for t in range(start, scene)) and scenes[scene] == (0,),
            "Changed dialogue token")
    require(playback == expected, "Wrong dialogue movie owner or reset order")
    approved = ballots(run, votes, token, start, replies[0])
    # A speaker /E4: signal follows the held-action read. The controller
    # consumes bit 29 in I4r3 before the next answer, possibly in the same tick.
    events = iter(calls)
    previous = start
    for i, t in zip(BLOCKING, replies):
        require(scenes[t] == (token,) and keys[t][:4] == (IDLE if token else (32, 0, 0, 0)),
                f"Wrong dialogue input at {t}")
        if not token:
            require(any(keys[k][:4] == IDLE for k in range(previous+1, t)), "Space never released")
        require(any(row == (t, 49, 1, HELD, 1) for row in events), "Overlapping answers")
        signal = next((row[0] for row in events if row[1:] == (49, 2, CHANGE, -1)), None)
        require(signal is not None and signal <= prompts[i][1], "Missing speaker signal")
        ack = next((k for k, uid, r, name, v in events if
                    (uid, r, name, v) == (45, 3, "eCond_IsCustomBitSet", 1)), None)
        limit = prompts[i+1][0] if i+1 < len(prompts) else scene
        require(ack is not None and ack <= limit and
                any(row == (ack, 45, 3, CHANGE, -1) for row in events), "Missing Ly acknowledgment")
        previous = t
    return dict(answers=replies, votes=approved)


def native_exit(trace, edges, calls, keys, grant, result):
    visit, = parse_trace(trace.read_bytes())
    boundary = visit["boundary"]
    require(boundary and boundary["event"] == "EXIT" and boundary["target"].lower() == TARGET.lower()
            and not boundary["group"], "Expected native EXIT learn_60 0")
    end = boundary["tick"]
    path = transitions(edges, EXIT)
    require([e[1:] for e in path] == [(1, 3), (3, 5), (5, 4), (4, 2)], "Wrong #34 transit path")
    trigger, spawn, finish = [e[0] for e in path[1:]]
    guest = any(keys[t][1] for t in range(grant+1, trigger+1))
    require(grant+30 < trigger <= spawn < finish <= end and
            any(keys[t][int(guest)] & 15 for t in range(grant+1, trigger+1)), "Missing departure")
    changes = [row for row in calls if row[3].startswith("eProc_ChangeMap")]
    require(changes == [(end, 34, 28, "eProc_ChangeMap", -1)], "Wrong native Learn_60 requester")
    def selected(tick, rule, names):
        return [(n, v) for t, uid, r, n, v in calls if (t, uid, r) == (tick, 34, rule) and n in names]
    require(selected(trigger, 1, ("eFunc_DistanceToPerso", "eCond_Lesser")) ==
            [("eFunc_DistanceToPerso", -1), ("eCond_Lesser", 1)] and
            selected(spawn, 1, ("eFunc_GenerateObject", "eCond_Alw_IsMine"))[:2] ==
            [("eFunc_GenerateObject", -1), ("eCond_Alw_IsMine", 1)] and
            selected(finish, 1, ("eCond_Alw_IsMine", "eCond_Equal"))[:2] ==
            [("eCond_Alw_IsMine", 1), ("eCond_Equal", 1)] and
            selected(end, 1, ("eProc_SetUsedExitIdentifier",)) == [("eProc_SetUsedExitIdentifier", -1)] and
            selected(end, 28, ("eCond_Equal",)) == [("eCond_Equal", 1)], "Unconfirmed #34 range/ride/selector")
    if guest:
        result["departure"] = ly_departure.verify_departure(
            trace, edges, calls, keys, grant, trigger, spawn, finish)
    else:
        require(any(math.dist(PORTAL, tuple(map(float, r[2:5]))) < 50
                    for r in rows(one_file(trace.parent, "*.world.log"))
                    if r[0] == "STATE" and int(r[1]) in (trigger-1, trigger)), "P1 outside #34 range")
    return end


def world_values(state):
    fields = world_fields(state)
    require(registered_progress(state) is True and set(fields) == set(FLAGS+WORDS),
            "Missing saved 1095 or incomplete World")
    return tuple(int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS)


def rescue_save(run, original, end, grant, world):
    before = committed(original)
    require((before.level, before.revision, before.previous, before.entry, before.visited) ==
            (SOURCE, 1, None, None, (SOURCE,)), "Not a clean Bast_22 start")
    source = Progress.for_campaign(original/"campaign.json", 1)
    label, record = source.choice(SOURCE, end)
    require(label == "primary" and record and not source.entry.exists() and not source.entry_reserve.exists()
            and not (original/"checkpoint-state.entry").exists() and not (original/"entry-update.log").exists(),
            "Missing primary rescue checkpoint or preloaded entry")
    tick, row, state, raw = record
    require(tick >= grant, f"Primary rescue checkpoint at {tick} predates grant at {grant}")
    require(tick < end and world[tick] == world_values(state) and
            (run/source.path.name).read_bytes() == raw and (original/"checkpoint.txt").read_bytes() == row
            and (original/"checkpoint-state.bin").read_bytes() == state, "Changed rescue checkpoint")
    return before, natural_save(run, {}, grant, tick)


def saved(run, end, grant, world):
    before, automatic = rescue_save(run, run/"before", end, grant, world)
    game = committed(run)
    require(before.campaign_id == game.campaign_id and
            (game.previous, game.level, game.revision, game.visited) == (SOURCE, TARGET, 2, (SOURCE, TARGET)),
            "Not a single clean Bast_22 -> Learn_60 campaign")
    require((run/"exit-proof.txt").read_text().lower().split() ==
            [str(end), SOURCE.lower(), TARGET.lower(), "0"] and
            (run/"transition.txt").read_text().lower().split() == [str(end), TARGET.lower()],
            "Missing native transition proof")
    at, previous, exit_id, counter = map(int, (run/"transition-entry.txt").read_text().split())
    require((at, previous, exit_id) == (end, 152, 1) and game.entry == (152, 1, counter),
            "Wrong committed entry bytes")
    entry = transfer(run, game, end)
    require((run/"checkpoint-state.exit").read_bytes() == entry and
            world[end-1] == world_values(entry) == world[end+1], "World changed across transfer")
    return game, entry, automatic


def application(run, entry, record=None):
    require((run/"checkpoint-state.entry").read_bytes() == entry, "Changed staged entry")
    events = [s for s in (run/"checkpoint.log").read_text().splitlines()
              if s.startswith(("RESTORE ", "ENTRY ", "REJECT ", "REVISIT "))]
    if record:
        tick, row, state, _ = record
        applied = [r for r in rows(run/"checkpoint-state.log") if r[0] == "APPLIED"]
        require(events == ["RESTORE "+row.decode("ascii").strip()+" WIPE"] and len(applied) == 1
                and applied[0][1:3] == [TARGET, str(tick)] and applied[0][-1] == state[-4:][::-1].hex()
                and restored_values(run/"survey.log", TARGET) == world_values(state),
                "Wrong native Learn_60 checkpoint restore")
        return
    data = (run/"entry-update.log").read_bytes().splitlines(keepends=True)
    require(events == [f"ENTRY {TARGET} PLAYER"] and len(data) == 6 and
            data[0].strip() == b"ENTRY Learn_60" and data[3].strip() == b"APPLIED 1" and
            all(frame_key(data[i+j]) == (kind, phase) for phase, i in ((1, 1), (2, 4))
                for j, kind in enumerate((b"FLAGS", b"CELLS"))) and
            not int(data[2].split()[WORD+2]) & POWER and
            tuple(map(int, data[4].split()[2:]+data[5].split()[2:])) == world_values(entry),
            "Missing exact native Learn_60 entry application")


def host_channels(run):
    path = one_file(run, "*.world.log")
    return {kind: samples(path, host=True, channel=kind) for kind in (*CHANNELS[:-1], b"OWNERS", b"LIFE")}


def wire(run, channels, first, last, game, end=None, *, rescue_restart=False):
    """Compare socket bytes by tick. A boundary alone may lack World progress."""
    levels = []
    if rescue_restart:
        require(game is None and end is None and first > 1, "Invalid rescue restart timeline")
        levels.append([b"LEVEL", str(first).encode(), SOURCE.encode()])
    if game:
        levels.append([b"LEVEL", str(end+1 if end else first).encode(), TARGET.encode(),
                       *(str(x).encode() for x in game.entry)])
    if end:
        levels.insert(0, [b"LEVEL", b"1", SOURCE.encode()])
    votes = None
    world = {}
    for t in range(first, last+1):
        require(channels[b"OWNERS"].get(t) == (1, 2, 3, 4) and channels[b"LIFE"][t][0] == 0,
                f"Lost or dead seat at {t}")
        if t != end or t in channels[b"CELLS"]:
            world[t] = channels[b"FLAGS"][t] + channels[b"CELLS"][t]
            require(end and t < end or channels[b"CELLS"][t][WORD] & POWER, f"Lost 1095 at {t}")
    for seat in range(1, 5):
        stream = {k: {} for k in CHANNELS}
        seen, statuses = [], []
        with (run/f"peer-{seat}.log").open("rb") as source:
            for raw in source:
                if raw.startswith(b"LEVEL "):
                    seen.append(raw.split())
                elif raw.startswith(b"VOTE "):
                    statuses.append(tuple(map(int, raw.split()[1:])))
                else:
                    key = frame_key(raw)
                    require(key and key[0] in stream, f"Malformed P{seat} snapshot")
                    kind, tick = key
                    require(tick not in stream[kind], f"Duplicate P{seat} {kind!r}")
                    stream[kind][tick] = tuple(map(int, raw.split()[2:]))
        require(seen == levels and (votes is None or statuses == votes), f"Wrong P{seat} visit or votes")
        votes = statuses
        for t in range(first, last+1):
            require(stream[b"ACTIVE"].get(t) == (15,) and all(
                stream[k].get(t) == channels[k].get(t) and
                (t in stream[k] or t == end and k in (b"CELLS", b"FLAGS")) for k in CHANNELS[:-1]),
                f"P{seat} mismatch at {t}")
    return world, [row for row in votes if not end or row[0] < end]


def arrival(folder, base, stop):
    trace = one_file(folder, "*.trace")
    visit, = parse_trace(trace.read_bytes())
    require(trace.read_bytes().splitlines()[0] == b"VISIT 1 Learn_60" and
            visit["level"] == TARGET and not visit["boundary"], "Interrupted Learn_60 arrival")
    clocks(trace, TARGET, base, stop)


def supervisor(run, expected, level):
    meta = json.loads((run/"route.json").read_bytes(), object_pairs_hook=unique_fields)
    require(meta["level"] == level and meta["seat"] == 2 and meta["watch"] == WATCH and
            not {"synthetic_grapple_bit", "grapple_unlocked", "test_checkpoint", "error"} & meta.keys(),
            "Synthetic or failed route")
    events = [line for line in (run/"host.log").read_text(encoding="utf-8").splitlines()
              if line.startswith(("CAMPAIGN ", "Changing level ", "Team wipe", "Resuming "))]
    require(events == expected, "Unexpected campaign sequence")


def verify_play(run):
    trace = one_file(run, "*.trace")
    edges = barrels.visit_edges(trace)
    calls = list(ai_calls(trace))
    channels = host_channels(run)
    cells, keys = channels[b"CELLS"], channels[b"KEYS"]
    boundary = barrels.only((r for r in rows(trace) if r[0] == "BOUNDARY"), "natural Bast_22 boundary")
    end = int(boundary[1])
    supervisor(run, ["CAMPAIGN 1 Bast_22 1", "Changing level Bast_22 -> Learn_60",
                     f"CAMPAIGN 2 Learn_60 {end+1}"], SOURCE)
    clocks(trace, SOURCE, 0, end)
    proof = rescue(run, trace, edges, calls, cells, end)
    result = proof["rescue"]
    grant = result["world_bit_1095"]
    require(native_exit(trace, edges, calls, keys, grant, result) == end, "Changed boundary")
    arrival(run/"arrival", end, max(channels[b"OWNERS"]))
    world, votes = wire(run, channels, min(134, proof["hits"][0]["contact"]), end+REST, committed(run), end)
    talk = dialogue(run, edges, calls, keys, channels[b"SCENE"], votes,
                    result["controller_completed"], result["ly_behavior_2"])
    game, entry, automatic = saved(run, end, grant, world)
    application(run, entry)
    return game, entry, dict(**result, panels=proof["panels"], dialogue=talk, exit=end,
                             save=automatic, destination=game.level, revision=game.revision)


def companions(run):
    return {p.name: digest(p) for p in run.glob("campaign.json*") if not p.name.endswith(".lock")}


def verify_restart(folder, game, entry, end):
    play, run = folder/"play", folder/"restart"
    require(json.loads((run/"initial.json").read_bytes(), object_pairs_hook=unique_fields) == companions(play)
            and committed(run).snapshot == game.snapshot and transfer(run, game, end) == entry,
            "Restart differs from stopped campaign")
    recovery = host.recovery_report(play/"campaign.json", game)
    require(recovery["entry"] == "primary" and recovery["selected"] in ("entry", "primary")
            and not recovery["pending_ledger"] and not recovery["completed"], "Fallback or pending restart")
    record = Progress.for_campaign(play/"campaign.json", 2).candidate(TARGET, 0xffffffff)
    base = record[0] if record else 0
    supervisor(run, ([f"Resuming host checkpoint Learn_60 {base}"] if base else []) +
               [f"CAMPAIGN 2 Learn_60 {base+1}"], TARGET)
    application(run, entry, record)
    channels = host_channels(run)
    arrival(run, base, max(channels[b"OWNERS"]))
    world, votes = wire(run, channels, base+1, base+REST, game)
    require(world[base+1] == world_values(record[2] if record else entry) and
            not any(v[-1] for v in votes), "Changed World or voted on restart")
    return recovery["selected"]


def checked_manifest(folder):
    folder = Path(folder)
    meta = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
    require(meta.keys() == {"version", "mode", "host_sha256", "rules_sha256", "watch", "files"} and
            meta["version"] == 1 and meta["mode"] == "diagnostic-start" and meta["watch"] == WATCH and
            re.fullmatch("[0-9a-f]{64}", meta["host_sha256"]) and (folder/DIAGNOSTIC).is_file()
            and meta["rules_sha256"] == digest(RULES) and inventory(folder) == meta["files"],
            "Invalid or changed diagnostic capture")
    return meta


def audit(folder):
    folder = Path(folder)
    checked_manifest(folder)
    game, entry, result = verify_play(folder/"play")
    result["restart"] = verify_restart(folder, game, entry, result["exit"])
    return dict(diagnostic=True, peers=4, restart_ticks=REST, **result)


def partial_rescue(run, trace, report):
    """Localize the first failed proof even if no exit recipe exists yet."""
    supervisor(run, ["CAMPAIGN 1 Bast_22 1"], SOURCE)
    channels = host_channels(run)
    last = max(channels[b"OWNERS"])
    clocks(trace, SOURCE, 0, last)
    edges, calls = barrels.visit_edges(trace), list(ai_calls(trace))
    proof = rescue(run, trace, edges, calls, channels[b"CELLS"], last+1)
    result = proof["rescue"]
    grant = result["world_bit_1095"]
    world, votes = wire(run, channels, min(134, proof["hits"][0]["contact"]), grant+30, None, last+1)
    report["shared_through"] = grant+30
    report["dialogue"] = dialogue(run, edges, calls, channels[b"KEYS"], channels[b"SCENE"], votes,
                                  result["controller_completed"], result["ly_behavior_2"])
    report["rescue"] = result
    # Automatic capture may be later than the minimum peer proof window.
    world.update({t: channels[b"FLAGS"][t]+channels[b"CELLS"][t] for t in range(grant+31, last+1)})
    _, report["primary_save"] = rescue_save(run, run, last+1, grant, world)


def diagnose(folder):
    """Usable before a manifest, an exit, or even a third pickup exists."""
    run = folder/"play" if (folder/"play").is_dir() else folder
    traces = sorted(run.glob("*.trace"))
    report = dict(verified=False, traces=len(traces), restart=(folder/"restart").is_dir())
    if (run/"route.json").exists():
        meta = json.loads((run/"route.json").read_bytes())
        report.update({k: meta[k] for k in ("approach", "resupply", "returns", "panel_wait",
                                           "exit_inputs", "exit_p2", "error")
                       if k in meta})
    if not traces:
        return report
    trace = traces[0]
    interesting = set(barrels.PANELS) | {21, 33, 34, 43, 45, 48, 49}
    edges = barrels.visit_edges(trace)
    report["edges"] = [(e[0], e[1], e[5], e[6]) for e in edges
                       if e[1] in interesting and not e[4]]
    report["lum_43_reflex"] = [(e[0], e[5], e[6]) for e in edges if e[1:5] == (43, 9, 33, 1)]
    report["boundary"] = [r[1:] for r in rows(trace) if r[0] == "BOUNDARY"]
    if trace.with_suffix(".trace.ai").exists():
        calls = list(ai_calls(trace))
        report["portal_34_seats"] = [(t, v) for t, uid, r, name, v in calls
                                     if (uid, r, name) == (34, 1, "PORTAL_RANGE_SEAT")]
        polls = [(t, v) for t, uid, r, name, v in calls if (uid, r, name) == (49, 1, HELD)]
        validity = dict.fromkeys((1, 2, 3))
        for t, rule, node, value in controller_calls(edges, calls):
            if rule in validity and node == "eCond_IsValidObject":
                validity[rule] = (t, value)
        report.update(validity=validity,
                      speaker_polls=len(polls), last_poll=polls[-1:] or None,
                      answers=[t for t, v in polls if v],
                      writes=[(t, uid, r) for t, uid, r, name, _ in calls if name == "eProc_SetBooleanInArray"],
                      map_calls=[row for row in calls if row[3].startswith("eProc_ChangeMap")])
    life = trace.with_suffix(".life.log")
    if life.exists():
        report["save"] = [r[1:] for r in rows(life) if r[0] == "GRAPPLE_SAVE"]
    if (run/"accepted.log").exists():
        report["votes"] = list(rows(run/"accepted.log"))
    if list(run.glob("*.world.log")):
        report.update(first_1095=None, retired={}, scene_changes=[], host_p2_carry=[])
        last_scene = None
        boundary = int(report["boundary"][0][0]) if report["boundary"] else None
        for kind, tick, *fields in rows(one_file(run, "*.world.log")):
            t = int(tick)
            if boundary and t > boundary:
                break
            if kind == "CELLS" and not report["first_1095"] and int(fields[WORD]) & POWER:
                report["first_1095"] = t
            elif kind == "SCENE" and fields[0] != last_scene:
                last_scene = fields[0]
                report["scene_changes"].append((t, last_scene))
            elif kind == "STATE":
                point = tuple(round(float(x), 2) for x in fields[:3])
                report.update(last_tick=t, p1=point)
                if fields[3] == "1":
                    report.update(last_p2_tick=t, p2=tuple(round(float(x), 2) for x in fields[4:7]))
                if report["first_1095"]:
                    report["nearest_34"] = min(report.get("nearest_34", (math.inf,)),
                                               (round(math.dist(point, PORTAL), 2), t, point))
            elif kind == "WORLD":
                # The host can show a carry even if the steering peer did
                # not receive DETAILS. Keep gaps and separate pickups visible.
                if p2_carry(fields):
                    spans = report["host_p2_carry"]
                    if spans and spans[-1][1] == t-1:
                        spans[-1][1] = t
                    else:
                        spans.append([t, t])
                if len(report["retired"]) == 3:
                    continue
                for item in fields[4:]:
                    actor = item.split(",")
                    if actor[1:3] == ["sparadrap_metal", "STN_sparadrap_m"] and int(actor[3]) & 5 == 1:
                        report["retired"].setdefault(actor[0], t)
        if not boundary and report["first_1095"]:
            try:
                partial_rescue(run, trace, report)
            except (OSError, ValueError, RuntimeError, KeyError, TypeError, IndexError) as exc:
                report["incomplete_rescue"] = str(exc)
    return report


class WireClient(CompassGuest):
    """Keep actual relay projections, including LEVEL (consumed by Client)."""
    token_status = None
    scene = grant = 0

    @classmethod
    async def connect(cls, *args, **kwargs):
        client = await super().connect(*args, **kwargs)
        client.log = cls.stack.enter_context((cls.run/f"peer-{client.slot}.log").open("xb"))
        client.writer.write(b"FLAGS\nCELLS\nSCENES\nVOTES\n")
        await client.writer.drain()
        return client

    async def _line(self):
        while True:
            raw = await super()._line()
            kind = raw.partition(b" ")[0]
            if kind in (*CHANNELS, b"LEVEL", b"VOTE"):
                self.log.write(raw)
            if kind == b"VOTE":
                self.token_status = tuple(map(int, raw.split()[1:]))
                continue  # vote changes are not ordinary numbered snapshots
            if kind == b"SCENE":
                self.scene = int(raw.split()[2])
            if kind == b"CELLS" and not self.grant and int(raw.split()[WORD+2]) & POWER:
                self.grant = int(raw.split()[1])
            return raw


class Prompt:
    """Follow only native #49 held-action waits. Never turn a timer into a reply."""
    def __init__(self):
        self.pending = self.press = self.release = self.sent = 0

    def update(self, stream, through):
        while True:
            start = stream.tell()
            raw = stream.readline()
            if not raw.endswith(b"\n"):
                stream.seek(start)
                return
            level, tick, uid, rule, name, value = raw.split()
            if int(tick) > through:
                # The engine may have flushed one or more AI frames before
                # the slowest relay peer has received its paired WORLD.
                stream.seek(start)
                return
            if (level, uid, rule, name) == (b"Bast_22", b"49", b"1", b"eCond_PressedBut"):
                self.pending = int(tick) if value == b"0" else 0

    def command(self, t, token, mode):
        if self.press and (t-self.press >= 8 or not self.pending or token):
            self.release, self.press = t, 0
        if not self.pending or not 0 <= t-self.pending <= 5:
            return 0
        if token:
            return "vote" if mode == "auto" and self.sent < 4 else 0
        if not self.press and t-self.release >= 10:
            self.press = t
        return 32 if self.press else 0


class Pilot(AllPanels):
    alive = Party.alive
    send = Exercise.send  # P2 barrels, then independent P1 dialogue/travel

    async def panels_retired(self, report):
        """Stay neutral through the last animation; WORLD is not a #48 receipt."""
        legs = report.get("returns", [])
        if len(legs) != 2 or legs[-1]["reason"] != "Completed the third throw input":
            return False
        # 85gh_pr1: input finished at 5369, #19 retired at 5672. The
        # initial 150 neutral ticks alone cannot distinguish a hit from a miss.
        deadline = legs[-1]["end"] + 480
        while True:
            t = min(self.ticks())
            active, _ = self.tracker.at(t)
            if active == () or t >= deadline:
                report["panel_wait"] = dict(tick=t, active=active)
                return active == ()
            await self.wait(lambda: min(self.ticks()) > t, "Final panel stalled", 5)

    async def primary(self, mask):
        if self.inputs[0] != mask:
            self.inputs = (mask, 0, 0, 0)
            await self.peers[0].client.send_extended(mask)

    async def answer(self, stream, after, mode):
        prompt = Prompt()
        clients = [p.client for p in self.peers]
        t = min(self.ticks())
        limit = t+after
        while t < limit:
            await self.wait(lambda: min(self.ticks()) > t, "Dialogue stalled", 10)
            t = min(self.ticks())
            prompt.update(stream, t)
            token = clients[0].scene
            if all(p.grant and t >= p.grant+180 and not p.scene for p in clients):
                return True
            command = prompt.command(t, token, mode)
            if command != "vote":
                await self.primary(command)
                continue
            # Wait for the previous ballot on all four sockets; use a fresh,
            # fully paired tick for each lease. Never vote on an opening.
            status = clients[0].token_status
            if (status and status[1:] == (token, 15, VOTE_MASKS[prompt.sent]) and t > status[0]
                    and all(p.token_status == status and p.scene == token and p.level == SOURCE for p in clients)):
                voter = clients[prompt.sent]
                voter.writer.write(f"SKIP {t} {token}\n".encode("ascii"))
                await voter.writer.drain()
                prompt.sent += 1
        return False

    async def depart(self, report, route):
        # As in grapple_entry.Departure, release the single-level pose decoder
        # before travel. Keep the four validated clients and heartbeat alive.
        for task in self.tasks[1:]:
            task.cancel()
        await asyncio.gather(*self.tasks[1:], return_exceptions=True)
        async def watch(client):
            while True:
                await client.receive()
        self.tasks[1:] = [asyncio.create_task(watch(peer.client)) for peer in self.peers]
        def crossing():
            return any(p.client.level != SOURCE for p in self.peers)
        report["exit_inputs"] = []
        for duration, mask in route:
            if crossing():
                break
            start = max(self.ticks())
            await self.primary(mask)
            await self.wait(lambda: crossing() or min(self.ticks()) >= start+duration,
                            "P1 route stalled", 35+duration/30)
            report["exit_inputs"].append((start, min(self.ticks()), mask))
        await self.primary(0)
        stop = max(self.ticks())+900
        await self.wait(lambda: crossing() or min(self.ticks()) >= stop, "Exit stalled", 65)
        if crossing():
            arrival_tick = max(self.ticks())
            await self.wait(lambda: min(self.ticks()) >= arrival_tick+REST, "Arrival stalled", 35)


async def session(scratch, run, args, report, options, restart):
    closed = asyncio.Event()
    engine = asyncio.create_task(host.session(scratch, args, closed))
    pilot = Pilot(engine, [], rest=150)
    try:
        await pilot.wait(lambda: args.port, "Listener unavailable", 20)
        address = f"127.0.0.1:{args.port}"
        if restart:
            await ability_live.Ability.play(pilot, address, report)
        else:
            await pilot.play(address, report)
            if not await pilot.panels_retired(report):
                return
            path = one_file(run, "*.trace.ai")
            with path.open("rb") as stream:
                ready = await pilot.answer(stream, options.after, options.dialogue)
            await pilot.primary(0)
            if ready and options.p2_exit:
                await ly_departure.drive(pilot, report, REST)
            elif ready and options.exit_route:
                await pilot.depart(report, options.exit_route)
    finally:
        closed.set()
        try:
            await engine
        finally:
            await pilot.close()


def copy_slot(source, target):
    for name in companions(source):
        shutil.copyfile(source/name, target/name)
    require(companions(source) == companions(target), "Campaign changed during copy")


def capture(run, options, *, restart=False, rescue_restart=False):
    require(not rescue_restart or restart, "A rescue restart needs an existing campaign")
    level = TARGET if restart and not rescue_restart else SOURCE
    route = [(REST, 0)] if restart else grapple_unlock.FIRST_PANEL
    if rescue_restart:
        route = [(REST, 0), (12, 16), (120, 0)]
    report = dict(level=level, seat=2, watch=WATCH, handoff=1 if restart else 134,
                  join_ticks=[0, 0, 0] if restart else [15, 30, 45], trials=[], natural_return=False,
                  route=[(duration, mask, 0, 0) for duration, mask in route])
    budget = 600 if restart else (sum(n for n, _ in route) + 2*LIMIT + options.after +
                                  (ly_departure.LIMIT if options.p2_exit else 0) +
                                  sum(n for n, _ in options.exit_route) + 3000)
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4 if restart else 1, capacity=4,
                           level=None if restart else SOURCE, campaign=run/"campaign.json", rules=RULES,
                           trace_dir=run, persistent=True, frames=budget, record_world=True, pause_budget=15)
    native_trace, next_map = host.engine_trace, host.next_map

    def trace(env, box, name, rules, directory):
        # Keep the one-source-visit barrel replayer scoped without rewriting
        # any event, clock, lease, or snapshot in the shared WORLD recording.
        if not restart and name != SOURCE:
            directory = run/"arrival"
            directory.mkdir()
        env["OSO_SHOT_LOG"] = str(directory/"shot.log")
        return native_trace(env, box, name, rules, directory)

    def departure(box, *args):
        before = run/"before"
        before.mkdir()
        copy_slot(run, before)
        for dest, files in ((before, ("checkpoint.txt", "checkpoint-state.bin", "checkpoint-state.entry",
                                      "entry-update.log")),
                            (run, ("exit-proof.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit"))):
            for name in files:
                if (box/name).is_file():
                    shutil.copyfile(box/name, dest/name)
        return next_map(box, *args)

    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-ly-") as tmp, ExitStack() as stack:
        box = Path(tmp)
        for key in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "TMPDIR"):
            clean[key] = tmp
        clean.update(OSO_ENTRY_TRACE="1", OSO_AI_WATCH=WATCH, OSO_PROFILE=str(box/"profile"))
        if restart:
            clean["OSO_SAVE_SURVEY"] = str(run/"survey.log")
            (run/"initial.json").write_text(json.dumps(companions(run)))
        else:
            require(not companions(run), "Expected an empty private campaign")
        class Recorder(WireClient):
            pass
        Recorder.stack, Recorder.run = stack, run
        with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", trace), \
                patch.object(host, "next_map", departure), patch.object(ability_live, "Client", Recorder), \
                host.campaign_writer(args.campaign), (run/"host.log").open("x", encoding="utf-8") as log, \
                redirect_stdout(log), (run/"accepted.log").open("x") as votes, observe_votes(votes):
            try:
                job = session(box, run, args, report, options, restart)
                asyncio.run(asyncio.wait_for(job, 180+budget/20))
            except BaseException as exc:
                report["error"] = repr(exc)
                raise
            finally:
                (run/"route.json").write_text(json.dumps(report, indent=2))
                for name in (*FORBIDDEN, "checkpoint.log", "checkpoint-state.log", "entry-update.log",
                             "checkpoint-state.entry", "checkpoint.txt", "checkpoint-state.bin"):
                    if (box/name).is_file():
                        dest = run
                        if name == "skip-applied.txt" and not restart:
                            dest = run/"dialogue"
                            dest.mkdir()
                        shutil.copyfile(box/name, dest/name)


def record(folder, options):
    scripts()
    binary, rules = digest(EXE), digest(RULES)
    play, restart = folder/"play", folder/"restart"
    play.mkdir()
    (folder/DIAGNOSTIC).write_text("Direct empty Bast_22 start. No upstream Story credit.\n")
    capture(play, options)
    if (play/"arrival").is_dir() and committed(play).level == TARGET:
        restart.mkdir()
        copy_slot(play, restart)
        capture(restart, options, restart=True)
    require((binary, rules) == (digest(EXE), digest(RULES)), "Host or rules changed")
    meta = dict(version=1, mode="diagnostic-start", watch=WATCH, host_sha256=binary,
                rules_sha256=rules, files=inventory(folder))
    (folder/"handoff.json").write_text(json.dumps(meta, indent=2))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--audit", type=Path, help="Recheck an existing directory offline")
    mode.add_argument("--record", action="store_true", help="New private diagnostic campaign")
    parser.add_argument("--observe", action="store_true", help="Report partial observations only")
    parser.add_argument("--after", type=int, help="Dialogue budget after P2 resupply (default 9000)")
    parser.add_argument("--dialogue", choices=("auto", "space"),
                        help="Auto votes only on a paired movie wait; space never votes")
    travel = parser.add_mutually_exclusive_group()
    travel.add_argument("--exit-route", nargs="+", type=step, metavar="TICKS:MASK")
    travel.add_argument("--p2-exit", action="store_true", help="Try P2 feedback travel after Ly releases")
    args = parser.parse_args(argv)
    if args.audit and (args.p2_exit or any(v is not None for v in
                                          (args.after, args.dialogue, args.exit_route))):
        parser.error("Input options require --record")
    if args.after is not None and not 1 <= args.after <= 30000:
        parser.error("--after requires 1..30000 ticks")
    args.after = args.after or 9000
    args.dialogue = args.dialogue or "auto"
    args.exit_route = args.exit_route or []
    if sum(n for n, _ in args.exit_route) > 30000:
        parser.error("Exit route exceeds 30000 ticks")
    folder = args.audit
    try:
        if args.record:
            require(os.name == "nt", "Recording requires Windows")
            base = ROOT/"buildlogs/evidence"
            base.mkdir(parents=True, exist_ok=True)
            folder = Path(tempfile.mkdtemp(prefix="diagnostic-ly-", dir=base))
            print("Ly evidence", folder, flush=True)
            try:
                record(folder, args)
            finally:
                print("Observations", json.dumps(diagnose(folder)), flush=True)
        elif args.observe:
            print("Observations", json.dumps(diagnose(folder)))
        if not args.observe:
            print("PASS diagnostic Ly handoff", json.dumps(audit(folder)))
        return 0
    except (OSError, EOFError, ValueError, RuntimeError, TypeError, KeyError, IndexError, asyncio.TimeoutError) as exc:
        print("NOT VERIFIED:", exc, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
