"""Replay the diagnostic Ly/Teensie route, then confirm the native Raycap tally.

python -B -m qa.teensie_recap --check-source buildlogs/evidence/diagnostic-teensie-ly-16yhbxyz
python -B -m qa.teensie_recap --record buildlogs/evidence/diagnostic-teensie-ly-16yhbxyz
python -B -m qa.teensie_recap --audit buildlogs/evidence/diagnostic-teensie-recap-...

Only --record launches. Keep both upstream recordings beside the new one.
The direct Bast_22 start never establishes an earned Story visit.
"""
import argparse
from collections import defaultdict, deque
import json
import math
from pathlib import Path
import tempfile
from unittest.mock import patch

from net import checkpoints
from net.progress import Progress
from qa import astro_route, health_handoff, ly_handoff as ly, teensie_cold as cold
from qa import teensie_from_ly as route, teensie_live as live
from qa.ending_handoff import DIAGNOSTIC, committed, digest, inventory, require, transfer
from qa.opening_holds import one_file
from qa.shell_flight import SEATS, SHARED, host_frames, hp, pose, rows
from qa.teensie_cold import ENTRY, LABELS, LEVEL, SOURCE


HUB = "Mapmonde"
MARKER = f"Native recap from {SOURCE} (direct Bast_22). No Story credit.\n"
WATCH = "12,15"  # Raycap generator; hub World and the 220/1 pastille
NEGATIVE, RELEASE, CONFIRM, TICKS = 600, 660, 720, 840
ACTION = 32
ARROW = cold.command
R24_HOST = "e626e1dd74920bb15f9209f71791b91b3ada9cbf85fd0c9e44aded782c4937bc"


def command(t):
    if NEGATIVE <= t < RELEASE:
        return 2, ACTION
    if t == CONFIRM:  # exactly one timed send; all subsequent packets are neutral
        return 1, ACTION
    return ARROW(t)


def plan(source, binary):
    require(binary in (source.lineage["host"], R24_HOST), "Expected transfer or staged r24 host")
    return dict(cold.plan(source), mode="diagnostic-teensie-recap", host=binary, watch=WATCH,
                ticks=TICKS, guest=[2, NEGATIVE, RELEASE, ACTION], confirm=[1, CONFIRM, ACTION])


def record(folder):
    source = cold.origin(folder)
    options = plan(source, digest(live.HOST))
    run = Path(tempfile.mkdtemp(prefix="diagnostic-teensie-recap-", dir=source.play.parent))
    print("Evidence", run, flush=True)
    try:
        (run/DIAGNOSTIC).write_text(MARKER)
        (run/"route.json").write_text(json.dumps(options, indent=2))
        route.stage(source, run)
        cold.check_copy(run, source)
        # Reuse the sanitized, no-level restart and actual four-claim timed
        # sender. capture uses live.WATCH for maps other than Learn_60.
        with patch.object(live, "WATCH", WATCH), patch.object(live, "stream", cold.stream), \
                patch.object(cold, "command", command):
            route.capture(run, options)
        require(digest(live.HOST) == options["host"] and digest(ly.RULES) == source.lineage["ly"]["rules"],
                "Changed host or rules")
    except BaseException as exc:
        (run/"failure.txt").write_text(repr(exc), encoding="utf-8")
        raise
    finally:
        (run/"handoff.json").write_text(json.dumps(inventory(run), indent=2))
    return run


def receipts(run, source, paths, files):
    initial = {k[8:]: v for k, v in files.items() if k.startswith("initial/")}
    require(initial == source.files, "Wrong pre-launch campaign")
    recovery = cold.check_copy(run/"initial", source)
    slot = Progress.for_campaign(run/"campaign.json", 4)
    native = {"checkpoint.log", "checkpoint-state.entry", "entry-update.log", "maps.txt", "game.log"}
    expected = {*source.files, slot.entry.name, slot.entry_reserve.name, *native, *astro_route.EXIT_FILES,
                *(f"initial/{k}" for k in initial), *(f"final/{k}" for k in native),
                "campaign.json.host.lock", DIAGNOSTIC, "route.json", "host.log", "launch.log", "entries.log",
                "shot.log", "survey.log", "relay.input.log", "native.input.log", one_file(run, "*.world.log").name,
                *(f"p{s}.log" for s in SEATS)}
    for path in paths:
        expected.add(path.name)
        expected.update(path.with_suffix("."+s).name for s in
                        ("trace.ai", "interaction.log", "movement.log", "life.log", "pool.log"))
    expected.add(paths[0].with_suffix(".heading.log").name)
    require(files.keys() == expected, f"Unexpected or missing receipts: {sorted(files.keys() ^ expected)}")
    require(all(files[k] == v for k, v in initial.items() if k not in ("campaign.json", "campaign.json.recovery")),
            "Changed upstream slot companion")
    return recovery


def supervisor(run, source, paths, recovery, end, raw):
    lines = (run/"host.log").read_text(encoding="utf-8").splitlines()
    require(len(lines) == 12 and lines[0] == "Campaign recovery "+json.dumps(recovery, sort_keys=True)
            and lines[1].startswith("Online campaign Raycap visit 3 save ") and lines[1].endswith("campaign.json")
            and lines[2] == "Waiting for 4 active player(s) on 127.0.0.1"
            and lines[3].startswith("READY ") and 0 < int(lines[3][6:]) <= 65535
            and lines[4] == "Starting Raycap" and lines[5].startswith("Recording Raycap in ")
            and lines[5].endswith(paths[0].name)
            and lines[6:8] == ["CAMPAIGN 3 Raycap 1", "Changing level Raycap -> Mapmonde"]
            and lines[8].startswith("Recording Mapmonde in ") and lines[8].endswith(paths[1].name)
            and lines[9:11] == [f"CAMPAIGN 4 Mapmonde {end+1}", "Session complete"]
            and lines[11].startswith("Recorded host world ") and lines[11].endswith(one_file(run, "*.world.log").name),
            "Unexpected supervisor history")
    launches = list(rows(run/"launch.log"))
    epoch = int(launches[0][1])
    require(0 < epoch < 2**64 and epoch not in (source.block.epoch, source.lineage["ly"]["epoch"])
            and launches == [[name, str(epoch), "1", "15", *LABELS, *LABELS] for name in (LEVEL, HUB)]
            and list(rows(run/"entries.log")) == [route.binding(LEVEL, 0, ENTRY, source.entry),
                                                  route.binding(HUB, end, ENTRY, raw)],
            "Wrong listener, driver bindings or OSP3 identity")
    final = run/"final"
    for name, first, last in (("maps.txt", ["1", LEVEL], [str(end+1), HUB]),
                              ("checkpoint.log", ["ENTRY", LEVEL, "PLAYER"], ["ENTRY", HUB, "PLAYER"])):
        require(list(rows(run/name)) == [first] and list(rows(final/name)) == [first, last],
                "Wrong native map history or PLAYER entry")
    first = (run/"entry-update.log").read_text().splitlines()
    both = (final/"entry-update.log").read_text().splitlines()
    live.applied(first, LEVEL.lower(), source.entry)
    live.applied(both[6:], HUB.lower(), raw)
    require(first == both[:6] == (source.play/"final/entry-update.log").read_text().splitlines()[-6:]
            and both[7:9] == first[1:3], "Wrong clean pre-actor World")
    return epoch


def survey(run, source, end, block):
    # Compare registrations, all World values and the three fixed actor
    # readings to the pinned Raycap arrival. The hub main actor is a cursor.
    upstream = list(rows(source.play/"survey.log"))
    body = upstream[upstream.index(["SURVEY", LEVEL, "ENTRY"])+1:]
    fixed = list(map(str, block.fixed))
    expected = [["OHP1", "ENTRY", LEVEL, "0", "0", "0", "0", *fixed]]
    expected += [["OHP1", "UNMATCHED", LEVEL, "0", s, s, s, "0", "0", "0", "0"] for s in LABELS[1:]]
    for phase in ("ENTRY", "DEPARTURE"):
        expected += [["SURVEY", LEVEL, phase], *body]
    # The promoted ChangeMap frame publishes the input; the last completed
    # simulation sampled by OHP1 is the preceding frame.
    expected += [["OHP1", "EXIT", LEVEL, str(end-1), s, s, s, *fixed] for s in ["0", *LABELS]]
    expected += [["OHP1", "ENTRY", HUB, "0", "0", "0", "0", *fixed]]
    expected += [["OHP1", "HELD", HUB, "0", s, s, s, *fixed] for s in LABELS[1:]]
    expected += [["SURVEY", HUB, "ENTRY"]]
    expected += [r for r in body if r[0] != "HEALTH"]
    require(list(rows(run/"survey.log")) == expected, "Wrong cold, departure or held hub health/World survey")


def save(run, source, paths, recovery, end):
    game = committed(run)
    require(game.campaign_id == source.lineage["ly"]["campaign"] and game.revision == 4
            and game.level == HUB and game.previous == LEVEL and game.entry == ENTRY
            and game.visited == ("Bast_22", "Learn_60", LEVEL, HUB), "Wrong Mapmonde campaign or 220/1 dispatch")
    info = route.primary(run, game)
    require(not info["ledgers"] and info["tick"] is None, "Unexpected ledger or checkpoint")
    raw = transfer(run, game, end)
    require(health_handoff.departure(run, route.read(run/"campaign.json"), raw) == end
            and (run/"checkpoint-state.entry").read_bytes() == source.entry
            and (run/"final/checkpoint-state.entry").read_bytes() == raw, "Wrong native transfer")
    epoch = supervisor(run, source, paths, recovery, end, raw)
    _, block = health_handoff.decode(raw, HUB, end)
    require(block.epoch == epoch and block.presence == block.continuation == 15
            and block.fixed == source.block.fixed and block.rows == source.block.rows
            and ly.world_values(raw) == ly.world_values(source.entry)
            and checkpoints.registered_awards(raw) == {848, 1095}, "Changed OSP3 World, awards or owners")
    survey(run, source, end, block)
    return epoch, dict(revision=game.revision, level=game.level, entry=list(game.entry), recovery=info["selected"],
                       entry_sha256=digest(run/"checkpoint-state.exit"), awards=[848, 1095],
                       fixed=block.fixed, held=[2, 3, 4])


def visit(path, level, base, duration):
    item = live.boat_exit.visit(path, level, base+1, base+duration)
    require(not any(item[k] for k in ("applied", "automatic", "releases", "placements"))
            and all(r[0] in ("VISIT", "EDGE", "BOUNDARY") for r in rows(path))
            and list(rows(path.with_suffix(".life.log"))) ==
            [["LIFE", str(t), "0", "0", "0", "0", "0"] for t in range(60, duration+1, 60)]
            and all(r[0] in ("LEVEL", "BOOL") for r in rows(path.with_suffix(".interaction.log"))),
            f"Interrupted {level} or extra intervention")
    game = iter(rows(path.parent/("game.log" if not base else "final/game.log")))
    require(next((r for r in game if r[0] == "#"), None) == ["#", "level", level], "Wrong native baseline")
    for t in range(duration+1):
        r = next(game, [])
        if not t:
            start = int(r[0])
        mode = "mode=6" if not base and t == duration else "mode=9"
        require(r and r[0] == str(start+t) and r[2:4] == [mode, "lvl="+level],
                f"Wrong engine mode at {level} {t}")
    require(next(game, None) is None, "Extra native frames")
    return item


def watched(path, name, duration):
    actors = defaultdict(list)
    last = 0
    for level, stamp, uid, rule, node, value in rows(path.with_suffix(".trace.ai")):
        t, actor, r, v = map(int, (stamp, uid, rule, value))
        require(level == name and max(last, 1) <= t <= duration and r > 0
                and (actor == 12 or name == HUB and actor == 15)
                and (v in (0, 1) if node.startswith("eCond_") else v == -1)
                and (node != "eProc_ChangeMap" or name == LEVEL and t == duration and r == 8),
                f"Foreign AI call or premature ChangeMap at {t}")
        actors[actor].append((t, r, node, v))
        last = t
    return actors


def tally(path, end):
    item = visit(path, LEVEL, 0, end)
    require(item["boundary"] == dict(tick=end, event="EXIT", target="mapmonde", group=0),
            "Missing native Raycap EXIT")
    live.trace_token(path, LEVEL, live.OPENINGS[LEVEL], end-1)
    ops = watched(path, LEVEL, end)[12]
    require({t for t, *_ in ops} == set(range(2, end+1))
            and [(t, r) for t, r, op, _ in ops if op == "eProc_ChangeMyComport"] == [(2, 1), (52, 1)]
            and [(t, r) for t, r, op, _ in ops if op == "eProc_GetUsedExitIdentifier"] == [(2, 1), (end, 8)],
            "Incomplete tally generator")
    live.chain(ops, 184, 4, "eProc_IntToText", "eProc_IntToText", "eProc_FormateTexte",
               "eProc_FormateTexte", "eProc_JffTxt_Affiche")
    live.chain(ops, 184, 6, "eFunc_GenerateObject", ("eCond_Alw_IsMine", 1))
    require([t for t, r, op, _ in ops if r == 7 and op == "eProc_JffTxt_Affiche"] == list(range(185, end+1))
            and [(t, r, v) for t, r, op, v in ops if op == "eCond_PressedBut" and (t >= 185 or v)] ==
            [(t, 8, int(t == end)) for t in range(185, end+1)], "Missing display or premature confirmation")
    live.chain(ops, end, 8, ("eCond_PressedBut", 1), ("eCond_Equal", 1), ("eCond_Et", 1),
               "eProc_GetUsedExitIdentifier", "eProc_SetUsedExitIdentifier", "eProc_SetHitPointsInit",
               "eFunc_GetHitPoints")
    require(ops[-2:] == [(end, 8, "eCond_Ou", 0), (end, 8, "eProc_ChangeMap", -1)]
            and sum(op == "eProc_ChangeMap" for _, _, op, _ in ops) == 1, "Wrong Mapmonde branch")


def hub(path, end):
    duration = TICKS-end
    item = visit(path, HUB, end, duration)
    edges = [(t, key[1:]) for _, t, key in item["rows"] if key[1] in (12, 13, 15)]
    require(not item["boundary"] and edges == [(2, (12, 2, 11, 0, 1, 2)), (4, (13, 11, 12, 0, 1, 2)),
                                              (4, (15, 11, 12, 0, 1, 2))], "Wrong hub marker progression")
    calls = watched(path, HUB, duration)
    setter = "eProc_SetBooleanInArray"
    live.chain(calls[12], 2, 1, "eProc_GetUsedExitIdentifier", "eProc_SetUsedExitIdentifier", setter)
    live.chain(calls[15], 3, 1, "eFunc_GetBooleanInArray", ("eCond_Equal", 1), ("eCond_Equal", 1),
               ("eCond_Et", 1), setter)
    require(sorted((t, uid) for uid, ops in calls.items() for t, _, op, _ in ops if op == setter)
            == [(2, 12), (3, 15)], "Unexpected hub World writer")
    # This one-cage route takes the direct 1 -> 3 -> 4 branch. #83 isn't
    # AI-watched: use its native edges and the LEVEL clock verified by visit().
    counter = [(line, t, key[2:]) for line, t, key in item["rows"] if key[1] == 83]
    require(len(counter) == 2, "Missing or extra hub counter edge")
    line, local, _ = counter[0]
    require(4 < local < duration and counter == [
        (line, local, (3, 32, 0, 1, 3)), (line+1, local, (3, 32, 0, 3, 4))],
        "Wrong native hub counter initialization")
    return end+local


def party(frames, source, end, counter):
    expected = list(ly.world_values(source.entry))
    require(len(frames) == TICKS and not expected[7+29] & (1 << 31) and not expected[7+30] & 8,
            "Short timeline or pre-owned hub marker")
    require((expected[0], expected[2], expected[3]) == (0, 255, 1), "Wrong entry counter or cage count")
    for t, f in frames.items():
        full = SHARED | {"OWNERS", "SAMPLES", "CREDIT", "HEADING", "FLAGS", "CELLS"}
        if t == end and "FLAGS" not in f:
            full -= {"FLAGS", "CELLS"}
        require(f.keys() == full and f["OWNERS"] == LABELS and f["STATE"][3] == "1"
                and f["EXTRA"][0] == "12" and f["LIFE"] == ["0"]*5 and f["HEADING"] == ["1"]
                and f["SCENE"] == f["EGATE"] == ["0"] and f["CREDIT"] == ["0", "0", "-1"]
                and f["WORLD"][3] == "0", f"Interrupted party at {t}")
        actors = f["WORLD"][4:]
        if t <= end:
            require(hp(f) == (12,)*4+(30,)*4 and all(math.dist(p, live.RAYCAP_SPAWN) < .2 for p in pose(f))
                    and sum(a.startswith("12,Gen_NIK,NIK_Gen_Raycap,") for a in actors) == 1,
                    f"Wrong Raycap actor or health at {t}")
        else:
            hero, = [a.split(",") for a in actors if a.startswith("1,rayman,YLT_RaymanModel,")]
            require(hero[4:6] == ["12", "30"] and hp(f) == (0,)*8 and f["KEYS"][:4] == ["0"]*4
                    and any(a.startswith("12,World,LevelMapmonde,") for a in actors)
                    and any(a.startswith("15,pastille,YAM_Pastille,") for a in actors),
                    f"Wrong hub hero, cursor or marker at {t}")
            # Live observations only, after the revision-4 entry.
            if t == end+2:
                expected[7+29] |= 1 << 31  # World #12, key 960
            if t == end+3:
                expected[7+30] |= 8        # pastille #15, 960+4
            # From the pastille write onward, require a single continuous
            # counter actor with the flag change exactly on the native edge.
            if t >= end+3:
                status = "46" if t < counter else "43"
                actor = [a.split(",")[1:4] for a in actors if a.startswith("83,")]
                require(actor == [["Gen_YAM", "YAM_GenCompteur", status]], f"Wrong hub counter actor at {t}")
            if t == counter:
                # World[6] and [45] change together; [46] and the award words stay fixed.
                expected[0], expected[2] = 1, 0
        if "FLAGS" in f:
            require(route.world(f) == tuple(expected), f"Wrong World progression at {t}")


def movement(path, frames, base, stop, level):
    log = iter(rows(path.with_suffix(".movement.log")))
    for t in range(base+1, stop+1):
        for seat in SEATS[1:]:
            r = next(log, [])
            key = frames[t]["KEYS"][seat-1]
            require(len(r) == 14 and r[:6] == ["MOVE1", str(t-base), str(seat), str(seat), level, key]
                    and r[7] == key and not int(key) & ~int(r[6])
                    and math.dist(tuple(map(float, r[11:])), pose(frames[max(base+1, t-1)])[seat-1]) < .02,
                    f"Wrong P{seat} native movement or lease at {t}")
    require(next(log, None) is None, "Extra guest movement")


def feedback(src, dst, frames, guest):
    seen = defaultdict(set)
    for tag, tick, slot, lease, level, key, owner, seq, axis, x, y in rows(src.with_suffix(".heading.log")):
        t, seat = int(tick), int(slot)
        f = frames[t]
        require(tag == "HEADING1" and level == LEVEL and seat in SEATS and lease == slot
                and f["KEYS"][seat-1] == key and f["SAMPLES"][2*seat-2:2*seat] == [owner, seq]
                and int(axis) == (live.AXIS if int(seq) else 0)
                and math.isfinite(float(x)) and math.isfinite(float(y)), "Wrong native heading sample")
        if int(key) & 15:
            seen[seat].add(t)
    require(all(len(seen[s]) >= 15 for s in SEATS[1:]), "Missing native guest headings")

    # Menu cursors and tally text share the generated actor pool. Join the
    # guest's actual shot to its lease, rather than counting UI allocations.
    logs = list(rows(src.parent/"shot.log"))
    require(all(len(r) == 12 and r[0] == "SHOT" and r[1] in ("Menu", LEVEL, HUB)
                and r[3] in ("ALLOC", "RELEASE") for r in logs), "Malformed allocation log")
    for path, name in ((src, LEVEL), (dst, HUB)):
        allocations = [r for r in logs if r[1] == name and r[3] == "ALLOC"]
        spawns = [r[2:] for r in rows(path.with_suffix(".pool.log")) if r[:2] == ["SPAWN", "2"]]
        require(spawns == [[r[5], r[4], *r[10:]] for r in allocations] and allocations,
                "Unpaired generated actors")
        if name == LEVEL:
            text, shot = allocations
            require(text == "SHOT Raycap 184 ALLOC 3 2 0 0 0 0 alphabet CHG_TexteMenu".split()
                    and guest[0] <= int(shot[2]) <= guest[1]
                    and shot[6:] == "0 2 2 1 projectiles Alw_Projectile_".split(),
                    "Wrong tally text or guest action")
        else:
            require(all(r[9] == "0" and r[10] in ("fleche", "alphabet") for r in allocations),
                    "Unexpected hub action")


def controls(run, frames, end):
    native = list(rows(run/"native.input.log"))
    clock = [(r[0], r[2]) for r in native]
    expected = []
    for t in frames:
        expected.extend(("POLL", s) for s in LABELS if s != "1" or t not in (1, end+1))
        expected.append(("FRAME", str(t)))
    require(clock in (expected, expected+[("POLL", "1")]), "Unexpected native polling order")
    writes = defaultdict(deque)
    received, relay = astro_route.relay_inputs(run, LABELS, writes=writes, terminal=(TICKS, int(native[-1][1])))
    polls = astro_route.mailboxes(run, TICKS, complete=True, writes=writes, paired=frames)
    commits = {(s, n): (received[s][n][0], key, tick) for (s, n), (tick, owner, key) in relay.items() if owner}
    commands = {t: command(t) for t in range(0, TICKS, 3)}
    levels = {1: ["1", LEVEL, *map(str, ENTRY)], end+1: [str(end+1), HUB, *map(str, ENTRY)]}
    peers = {}
    for seat in SEATS:
        proof = live.peer_check(run, seat, frames, levels, commands, polls, commits, None, None)
        sent, names = {}, []
        for r in rows(run/f"p{seat}.log"):
            if r[0] == "NAME":
                names.append(r)
            elif r[0] == "INPUTT":
                sent[int(r[1])] = int(r[3]), int(r[2])
        require(names == [["NAME", s, "Player", s] for s in LABELS]
                and sent == {n: (src, key) for n, (src, key, _) in received[seat].items()},
                f"P{seat} wrong names or unpaired sends")
        pulses, action, fresh = [], [], set()
        start, arrow = cold.PULSES[seat]
        for t, f in frames.items():
            seq = int(f["SAMPLES"][2*seat-1])
            local = t if t <= end else t-end
            poll = polls.get((t, seat))
            if not seq:
                require(poll == "OPEN" or (local <= astro_route.INPUT_LIFETIME and
                        (poll is None or isinstance(poll, tuple) and poll[1:] == (0, 0))),
                        f"P{seat} missing owned sample at {t}")
                continue
            src, key = sent[seq]
            require(0 < t-src <= astro_route.INPUT_LIFETIME, f"Stale P{seat} control at {t}")
            if t > end:
                fresh.add(seq)
            if key == arrow:
                pulses.append(t)
            elif key:
                require(key == ACTION, "Crossed arrow")
                action.append(t)
        require(proof["samples"] >= TICKS*.9 and len(fresh) >= 20 and len(pulses) >= 20
                and start < pulses[0] and pulses[-1] <= start+cold.WIDTH+15
                and pulses == list(range(pulses[0], pulses[-1]+1)), f"P{seat} incomplete arrow or hub control")
        if seat == 2:
            require(len(action) >= 40 and NEGATIVE < action[0] <= NEGATIVE+15
                    and RELEASE <= action[-1] <= RELEASE+15 and action == list(range(action[0], action[-1]+1)),
                    "Missing guest negative control or release")
        else:
            require(action == ([end] if seat == 1 else []), "Missing unique P1 exit sample")
        peers[seat] = dict(samples=proof["samples"], arrow=[pulses[0], pulses[-1]], hub_sequences=len(fresh),
                           action=[action[0], action[-1]] if action else [])
    return peers


def audit(run):
    run = Path(run).resolve(strict=True)
    files = inventory(run)
    require(files == route.read(run/"handoff.json"), "Changed recap inventory")
    source = cold.origin(run.parent/SOURCE)
    options = route.read(run/"route.json")
    binary = options["host"]
    require((run/DIAGNOSTIC).read_text() == MARKER and
            json.dumps(options, sort_keys=True) == json.dumps(plan(source, binary), sort_keys=True),
            "Changed diagnostic plan or linkage")
    src, dst = sorted(run.glob("*.trace"))
    recovery = receipts(run, source, (src, dst), files)
    end = int((run/"transition.txt").read_text().split()[0])
    require(CONFIRM < end <= CONFIRM+astro_route.INPUT_LIFETIME, "Exit outside P1 control window")
    epoch, saved = save(run, source, (src, dst), recovery, end)
    frames = host_frames(run)
    counter = hub(dst, end)
    party(frames, source, end, counter)
    peers = controls(run, frames, end)
    movement(src, frames, 0, end, LEVEL)
    movement(dst, frames, end, TICKS, HUB)
    feedback(src, dst, frames, peers[2]["action"])
    tally(src, end)
    return dict(passed=True, diagnostic=True, earned=False, campaign_credit=False, lineage=source.lineage,
                host=binary, same_build=binary == source.lineage["host"], campaign=source.lineage["ly"]["campaign"],
                epoch=epoch, owners=list(SEATS), unmatched=[2, 3, 4], peers=peers, shared_ticks=TICKS,
                driver=1, exit=end, arrival=end+1, save=saved, live_only={"960": end+2, "964": end+3},
                hub_counter=dict(actor=83, tick=counter, local=counter-end, world6=[0, 1], world45=[255, 0]))


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter,
                                  allow_abbrev=False)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check-source", type=Path)
    mode.add_argument("--record", type=Path, metavar="TRANSFER")
    mode.add_argument("--audit", type=Path, metavar="RUN")
    args = cli.parse_args(argv)
    try:
        if args.check_source:
            print("Verified diagnostic source only", json.dumps(cold.origin(args.check_source).lineage))
        else:
            print(json.dumps(audit(args.audit or record(args.record)), indent=2, allow_nan=False))
        return 0
    except route.ERRORS as exc:
        print("NOT VERIFIED:", exc)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
