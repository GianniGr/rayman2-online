"""Cold diagnostic continuation of diagnostic-ly-nocdu32g, never Story credit.

python -B -m qa.teensie_from_ly --check-source buildlogs/evidence/diagnostic-ly-nocdu32g
python -B -m qa.teensie_from_ly --record buildlogs/evidence/diagnostic-ly-nocdu32g --ticks 12000
python -B -m qa.teensie_from_ly --audit buildlogs/evidence/diagnostic-teensie-ly-...

Only --record launches. Keep both sibling directories for offline re-audit.
"""
import argparse
import asyncio
from contextlib import redirect_stdout
from dataclasses import dataclass
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import struct
import tempfile
from unittest.mock import patch

from net import checkpoints, host
from net.progress import Progress
from qa import astro_route, health_handoff, ly_handoff as ly, teensie_live as live
from qa.ending_handoff import DIAGNOSTIC, FORBIDDEN, committed, digest, inventory, require, transfer
from qa.opening_holds import unique_fields
from qa.shell_flight import SEATS, hp, pose, rows
from qa.teensie_live import MAP, TARGET


SOURCE = "diagnostic-ly-nocdu32g"
MANIFEST = "3bff4a3bca356beb9c5627b1726b3a5e6a87306561cf58aeb1b5e459465ad4cd"
MARKER = "Cold continuation of diagnostic-ly-nocdu32g (direct Bast_22). No Story credit.\n"
LABELS = [str(s) for s in SEATS]
REJECT = (*FORBIDDEN, "restore.txt", "restore-result.txt", "restore-previous.txt",
          "checkpoint-state.previous", "collectibles.entry", "transition.tmp", live.MARKER, "failure.txt")


def read(path):
    return json.loads(path.read_bytes(), object_pairs_hook=unique_fields)


@dataclass(frozen=True)
class Origin:
    play: Path
    files: dict
    entry: bytes
    block: health_handoff.Health
    lineage: dict


def primary(folder, game):
    info = host.recovery_report(folder/"campaign.json", game)
    require(info["campaign"] == "campaign" and info["selected"] == "entry" and
            info.get("entry") == "primary" and not info["pending_ledger"] and not info["completed"],
            f"Not a clean primary {game.level} entry")
    return info


def origin(folder):
    """Pin the complete upstream recording, not its name, a verdict or a lone OSP."""
    folder = Path(folder).resolve(strict=True)
    path = folder/"handoff.json"
    require(folder.name == SOURCE and not path.is_symlink() and digest(path) == MANIFEST,
            "Expected the original diagnostic-ly-nocdu32g manifest")
    result = ly.audit(folder)
    meta = read(path)
    play = folder/"play"
    game = committed(play)
    tick = result["exit"]
    entry = transfer(play, game, tick)
    _, block = health_handoff.decode(entry, MAP, tick)
    require(result["diagnostic"] and result["peers"] == 4 and result["restart"] == "entry" and
            result["departure"]["seat"] == 2 and result["save"]["source"] == "GRAPPLE" and
            result["world_bit_1095"] <= result["save"]["tick"] < result["departure"]["attached"] <
            result["departure"]["release"] < tick and game.entry == (152, 1, 0) and
            game.visited == (ly.SOURCE, MAP) and game.revision == 2 and
            checkpoints.registered_awards(entry) == {1095} and not primary(play, game)["ledgers"] and
            block.presence == block.continuation == 15 and [str(r[0]) for r in block.rows] == LABELS,
            "Expected the four-player native Ly grant, grapple and clean Learn_60 entry")
    files = ly.companions(play)
    require(files == ly.companions(folder/"restart") and digest(path) == MANIFEST and
            all(meta["files"]["play/"+name] == value for name, value in files.items()),
            "Changed upstream slot")
    lineage = dict(source=SOURCE, manifest=MANIFEST, host=meta["host_sha256"], rules=meta["rules_sha256"],
                   campaign=game.campaign_id, grant=result["world_bit_1095"], exit=tick,
                   entry_sha256=hashlib.sha256(entry).hexdigest(), epoch=block.epoch)
    return Origin(play, files, entry, block, lineage)


def plan_for(source, ticks, revision, binary):
    # The original Ly host is part of the pinned lineage. A later staged
    # build may run the continuation, but cannot take credit for the grant.
    plan = live.manifest(ticks, binary, revision)
    require(revision >= 3, "Need a vent-capable pilot")
    return dict(plan, mode="diagnostic-ly-entry", lineage=source.lineage)


def stage(source, run):
    """Snapshot every companion before the host can rotate or repair anything."""
    initial = run/"initial"
    initial.mkdir()
    ly.copy_slot(source.play, initial)
    require(ly.companions(initial) == source.files and
            transfer(initial, committed(initial), source.lineage["exit"]) == source.entry,
            "Source changed while staging")
    ly.copy_slot(initial, run)
    primary(run, committed(run))


def preserve(work, dest):
    live.preserve(work, dest)
    for name in (*FORBIDDEN, "entry-update.log", "maps.txt"):
        if (work/name).is_file():
            shutil.copyfile(work/name, dest/name)


def capture(run, plan, *, vent_log=False):
    trace, change = host.engine_trace, host.next_map

    def launch(env, box, level, *args):
        # Observe the supervisor's choice; never inject an entry, power or epoch.
        env.update(OSO_PROFILE=str(box/"profile"), OSO_INPUT_AUDIT=str(run), OSO_ENTRY_TRACE="1",
                   OSO_MAP_LOG="1", OSO_AI_WATCH=plan["watch"] if level == MAP else live.WATCH,
                   OSO_SHOT_LOG=str(run/"shot.log"), OSO_SAVE_SURVEY=str(run/"survey.log"))
        with (run/"launch.log").open("a", encoding="ascii") as log:
            print(level, env["OSO_HEALTH_EPOCH"], env["OSO_HEALTH_TRANSFER"],
                  (box/"drivers.txt").read_text().strip(), file=log)
        with (run/"entries.log").open("a", encoding="ascii") as log:
            print(level, env.get("OSO_TICK_BASE", "0"), env["OSO_ENTRY"], env["OSO_HEALTH_ENTRY"], file=log)
        path = trace(env, box, level, *args)
        if (vent_log or plan["revision"] >= 5) and level == MAP and path:
            env["OSO_VENT_LOG"] = str(path.with_suffix(".vent.log"))
        return path

    def depart(box, *args):
        preserve(box, run)
        return change(box, *args)

    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-teensie-ly-") as tmp:
        work = Path(tmp)
        clean.update({k: tmp for k in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "TMPDIR")})
        clean["OSO_INPUT_AUDIT"] = str(run)

        def stream(peer, folder, restart):
            require(restart, "Expected cold claims")
            return live.stream(peer, folder, work, plan)

        # The existing restart listener supplies no --level and makes four
        # independent fresh claims. Only the timed socket pilot supplies keys.
        with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", launch), \
                patch.object(host, "next_map", depart), patch.object(astro_route, "stream", stream), \
                host.campaign_writer(run/"campaign.json"), (run/"host.log").open("x", encoding="utf-8") as log, \
                redirect_stdout(log):
            try:
                job = astro_route.session(work, run, plan["ticks"], restart=True)
                asyncio.run(asyncio.wait_for(job, 150+plan["ticks"]/15))
            finally:
                preserve(work, run/"final")
                if not (run/"transition.txt").exists():
                    preserve(work, run)


def record(folder, ticks, *, vent_log=False):
    source = origin(folder)
    plan = plan_for(source, ticks, live.REVISION, digest(live.HOST))
    live.layout()
    run = Path(tempfile.mkdtemp(prefix="diagnostic-teensie-ly-", dir=source.play.parent.parent))
    print("Evidence", run, flush=True)
    (run/DIAGNOSTIC).write_text(MARKER)
    (run/"route.json").write_text(json.dumps(plan, indent=2))
    try:
        stage(source, run)
        capture(run, plan, vent_log=vent_log)
        require(digest(live.HOST) == plan["host"] and digest(ly.RULES) == source.lineage["rules"],
                "Changed host or rules")
    except BaseException as exc:
        (run/"failure.txt").write_text(repr(exc), encoding="utf-8")
        raise
    finally:
        (run/"handoff.json").write_text(json.dumps(inventory(run), indent=2))
    return run


def world(frame):
    return tuple(map(int, frame["FLAGS"]+frame["CELLS"]))


def binding(level, base, entry, raw):
    tick = int.from_bytes(raw[36:40], "little")
    return [level, str(base), *map(str, entry), f"{tick}:{raw[-4:][::-1].hex()}"]


def cold(run, source, frames, end):
    initial = run/"initial"
    before = committed(initial)
    require(ly.companions(initial) == source.files and
            transfer(initial, before, source.lineage["exit"]) == source.entry and
            primary(initial, before)["revision"] == 2, "Unrelated or incomplete initial campaign")
    for name, value in source.files.items():
        if name not in ("campaign.json", "campaign.json.recovery"):
            require(digest(run/name) == value, f"Lost upstream companion {name}")
    ly.application(run, source.entry)
    first = frames[1]
    require(first["OWNERS"] == LABELS and world(first) == ly.world_values(source.entry) and
            (hp(first)[0], hp(first)[4]) == source.block.fixed[:2] and
            not int(first["CELLS"][live.WORD]) & (live.BIT | live.BIT >> 1),
            "Wrong initial party, World or cage")
    for t, frame in frames.items():
        require(frame["OWNERS"] == LABELS, f"Changed player identities at {t}")
        if t == end and "CELLS" not in frame and "FLAGS" not in frame:
            continue
        require(int(frame["CELLS"][ly.WORD]) & ly.POWER, f"Lost grapple 1095 at {t}")
    launches = list(rows(run/"launch.log"))
    epoch = int(launches[0][1])
    require(0 < epoch < 2**64 and epoch != source.block.epoch and
            launches[0] == [MAP, str(epoch), "1", "15", *LABELS, *LABELS] and
            next(rows(run/"entries.log")) == binding(MAP, 0, before.entry, source.entry),
            "Wrong cold listener, bindings or OSP3 identity")
    survey = [r for r in rows(run/"survey.log") if r[0] == "OHP1"]
    expected = [["OHP1", "ENTRY", MAP, "0", "0", "0", "0", *map(str, source.block.fixed)]]
    expected += [["OHP1", "UNMATCHED", MAP, "0", s, s, s, "0", "0", "0", "0"] for s in LABELS[1:]]
    require(survey[:4] == expected, "Missing fixed health or inherited guest HP")
    return before, epoch, survey[4:]


def health(data, frames, captures, blocks, end, epoch, leases):
    """Check all native capture groups after the four cold zero-step rows."""
    events = iter(data)
    for t in [*captures, end]:
        h = hp(frames[t])
        # EXIT is promoted after ChangeMap. If its wire row omits World
        # inventory, the health survey still uses the last completed oso_sim.
        native = t
        if t == end and not {"FLAGS", "CELLS"} & frames[t].keys():
            native -= 1
            require(native > max(captures) and {"FLAGS","CELLS"} <= frames[native].keys()
                    and hp(frames[native]) == h and frames[native]["OWNERS"] == frames[t]["OWNERS"]
                    and frames[native]["LIFE"] == frames[t]["LIFE"] == ["0"]*5,
                    "Unpaired health at promoted EXIT")
        values = []
        for seat in range(5):
            tag, phase, level, *fields = next(events, [])
            clock, slot, owner, lease, cur, cap, limit, base = map(int, fields)
            require((tag, phase, level, clock, slot, owner) == ("OHP1", "EXIT", MAP, native, seat, seat)
                    and (not lease if not seat else 0 < lease < 2**64 and leases.setdefault(seat, lease) == lease)
                    and 0 < cur <= cap <= limit == 110 and 0 <= base <= cap, "Wrong native health exit")
            values.append((cur, cap, limit, base))
        require(values[0] == values[1] and len(set(leases.values())) == 4, "Missing fixed or distinct leases")
        if t in blocks:
            b = blocks[t]
            require(b.epoch == epoch and b.presence == b.continuation == 15 and
                    [b.fixed, *(r[1:] for r in b.rows)] == values and
                    all(r[:3] == (i+1, h[i], h[i+4]) for i, r in enumerate(b.rows)),
                    f"Wrong persisted health or owner at {t}")
    outgoing = blocks[end]
    require(outgoing.rows[1][4] == hp(frames[end])[1], "P2 restart HP missing at dispatch")
    held, bound = set(), {}
    for tag, phase, level, *fields in events:
        clock, seat, owner, lease, *values = map(int, fields)
        require((tag, level, clock, owner) == ("OHP1", TARGET, 0, seat) and seat in (0, 2, 3, 4)
                and seat not in bound and tuple(values) == (outgoing.rows[seat-1][1:] if seat else outgoing.fixed),
                "Wrong Raycap early health")
        if phase == "HELD":
            require(seat and seat not in held and not lease, "Repeated or invalid HELD")
            held.add(seat)
        else:
            require(phase == ("BIND" if seat in held else "ENTRY") and
                    (0 < lease < 2**64 if seat else not lease), "Wrong early health binding")
            bound[seat] = lease
    require(len(bound) == len(set(bound.values())) == 4, "Missing Raycap health binding")


def save(run, trace, frames, end, award, before, epoch, data, leases):
    game, final = committed(run), run/"final"
    require(game.campaign_id == before.campaign_id and game.revision == 3 and game.previous == MAP
            and game.level == TARGET and game.visited == (*before.visited, TARGET), "Wrong Raycap lineage")
    primary(run, game)
    tick, *entry = map(int, (run/"transition-entry.txt").read_text().split())
    require(tick == end and entry[:2] == [220, 1] and tuple(entry) == game.entry
            and (run/"transition.txt").read_text().lower().split() == [str(end), "raycap"]
            and (run/"exit-proof.txt").read_text().lower().split() == [str(end), "learn_60", "raycap", "0"],
            "Wrong 220/1 Raycap dispatch")
    events = (run/"host.log").read_text(encoding="utf-8").splitlines()
    require([s for s in events if s.startswith(("CAMPAIGN ", "Changing level ", "Team wipe", "Resuming "))] ==
            ["CAMPAIGN 2 Learn_60 1", "Changing level Learn_60 -> Raycap", f"CAMPAIGN 3 Raycap {end+1}"],
            "Unexpected supervisor history")
    captures = {}
    log = list(rows(run/"checkpoint.log"))
    require(log[0] == ["ENTRY", MAP, "PLAYER"] and
            list(rows(final/"checkpoint.log")) == log+[["ENTRY", TARGET, "PLAYER"]],
            "Missing unique native PLAYER entries")
    for row in log[1:]:
        require(len(row) == 17 and row[:3] == ["CAPTURE", "CP2", MAP] and "TEST" not in row
                and max(captures, default=0) < int(row[3]) < end, "Invalid native CP2 history")
        captures[int(row[3])] = row
    require(captures[award["saved"]][-1] == award["source"], "Missing rescue capture")
    state_log = list(rows(run/"checkpoint-state.log"))
    saves = [r for r in state_log if r[0] == "SAVED"]
    require(state_log == list(rows(final/"checkpoint-state.log")) and
            all(r[0] in ("CAPTURE", "SAVED", "SAVED_ITEM") and r[1] == MAP for r in state_log) and
            [int(r[2]) for r in state_log if r[0] == "CAPTURE"] == list(captures) ==
            [int(r[2]) for r in saves if len(r) == 9 and r[3] == "OSC8"] and len(saves) == len(captures),
            "Missing OSC8 receipt or checkpoint intervention")
    hashes = {int(r[2]): r[-1] for r in saves}
    # Resolve the original revision's slot before any departure ledger.
    # A cage can retire after the automatic rescue checkpoint.
    initial = Progress.for_campaign(run/"initial/campaign.json", before.revision)
    slot = Progress(run/initial.path.name)
    slot.entry_sha256 = initial.entry_sha256
    label, record = slot.choice(MAP, 0xffffffff)
    reserve = slot._earned_record(MAP)
    require(label == "primary" and reserve and record[1] == (run/"checkpoint.txt").read_bytes()
            and record[2] == (run/"checkpoint-state.bin").read_bytes(), "Missing primary or rescue reserve")
    blocks = {}
    for t, row, state, _ in (record, reserve):
        require(award["saved"] <= t < end and captures[t][1:-1] == row.decode("ascii").split()
                and hashes[t] == state[-4:][::-1].hex()
                and state[:4] == b"OSC8" and checkpoints.local_awards(MAP, state) == {848}
                and ly.world_values(state) == world(frames[t]), "Unbound OSC8 or lost grapple/cage")
        block = health_handoff.health(state[-60:-4])
        require(blocks.setdefault(t, block) == block, "Conflicting health generations")
    raw = transfer(run, game, end)
    require(raw == (run/"checkpoint-state.exit").read_bytes() == (final/"checkpoint-state.entry").read_bytes()
            and list(rows(run/"entries.log")) == [binding(MAP, 0, before.entry, slot.entry.read_bytes()),
                                                  binding(TARGET, end, entry, raw)], "Mismatched OSP3 handoff")
    lines = (final/"entry-update.log").read_text().splitlines()
    require(lines[:6] == (run/"entry-update.log").read_text().splitlines(), "Changed Learn_60 application")
    live.applied(lines[6:], TARGET.lower(), raw)
    require(checkpoints.local_awards(MAP, raw) == {848} and
            ly.world_values(raw) == world(frames[end-1]) == world(frames[end+1]) and
            ("CELLS" not in frames[end] or world(frames[end]) == world(frames[end+1])),
            "Changed World at Raycap boundary")
    _, blocks[end] = health_handoff.decode(raw, TARGET, end)
    health(data, frames, captures, blocks, end, epoch, leases)
    path = run/"collectibles.exit"
    ledger = path.read_bytes() if path.exists() else None
    require(checkpoints.read_ledger(run/"campaign.json", game.campaign_id, MAP) == ledger, "Ledger mismatch")
    live.credits(trace, frames, end, award["grant"], ledger)
    return dict(revision=game.revision, entry=entry, checkpoint=record[0], reserve=reserve[0],
                entry_sha256=hashlib.sha256(raw).hexdigest(), awards=[848, 1095])


def sockets(run, frames, end, before, entry, commands, commits, *, journal=None):
    ticks = len(frames)
    levels = {1: ["1", MAP, *map(str, before.entry)]}
    if entry:
        levels[end+1] = [str(end+1), TARGET, *map(str, entry)]
    polls = live.mailboxes(run, ticks, complete=True)
    peers = {}
    for seat in SEATS:
        proof = live.peer_check(run, seat, frames, levels, commands, polls, commits, None, None)
        sent, names = {}, []
        world_tick = 0
        for r in rows(run/f"p{seat}.log"):
            if r[0] == "NAME":
                names.append(r)
            elif r[0] == "WORLD":
                world_tick = int(r[1])
            elif r[0] == "INPUTT":
                sent[int(r[1])] = int(r[3]), int(r[2])
                if journal is not None:
                    journal[seat, int(r[1])] = (*sent[int(r[1])], world_tick)
        require(names == [["NAME", s, "Player", s] for s in LABELS], f"Wrong P{seat} player labels")
        require(all(sent.get(n) == (src, key) for (slot, n), (src, key, _) in commits.items() if slot == seat)
                and proof["samples"] >= ticks*.8, f"Unsent or missing P{seat} timed control")
        if entry:
            require(sum(bool(int(frames[t]["SAMPLES"][2*seat-1])) for t in range(end+1, ticks+1)) >= 12,
                    f"Insufficient P{seat} Raycap samples")
        peers[seat] = proof
    return peers


def verify(run, source, report):
    plan = read(run/"route.json")
    ticks, revision = plan["ticks"], plan["revision"]
    require((run/DIAGNOSTIC).read_text() == MARKER and plan == plan_for(source, ticks, revision, plan["host"]) and
            all(type(plan[k]) is int for k in ("base", "players", "guest", "axis")) and not any(
                (folder/name).exists() for folder in (run, run/"initial", run/"final") for name in REJECT),
            "Changed diagnostic plan, failed run, forced restore or extra visit")
    frames = live.host_frames(run)
    paths = sorted(run.glob("*.trace"))
    transition = run/"transition.txt"
    end = int(transition.read_text().split()[0]) if transition.exists() else len(frames)
    require(1 <= end <= len(frames) and paths, "Invalid departure clock or missing trace")
    pilot = live.Pilot(revision)
    commands = {0: (0, 0)}
    for t in range(3, len(frames), 3):
        commands[t] = (2, pilot.command(t, frames[t]) if t <= end else 0)
    points = {t: pose(frames[t])[1] for t in range(1, end+1)}
    report.update(lineage=source.lineage, host=plan["host"], same_build=source.lineage["host"] == plan["host"],
                  ticks=len(frames), revision=revision, phase=pilot.phase,
                  reached=pilot.reached, aim=pilot.aim, last=points[end], shaft=live.shaft_samples(points),
                  closest={uid: min((math.dist(p, goal), t, p) for t, p in points.items())
                           for uid, goal in ((43, live.CAGE), (46, live.NPC), (47, live.PORTAL))},
                  updraft=live.wind_samples(points, frames), cage_bit=live.changes(
                      (t, bool(int(frames[t]["CELLS"][live.WORD]) & live.BIT))
                      for t in points if "CELLS" in frames[t]))
    before, epoch, data = cold(run, source, frames, end if transition.exists() else None)
    report.update(epoch=epoch, stage="cold-entry", entry=list(before.entry), grapple_1095=True)
    commits = live.relay_samples(run, frames[1]["OWNERS"])
    if not transition.exists() and len(paths) == 1 and len(frames) == ticks:
        # A miss is still useful for debugging shared persistence and steering.
        # Never pass this run without the complete native exit and save below.
        journal = {} if paths[0].with_suffix(".vent.log").exists() else None
        report["peers"] = sockets(run, frames, end, before, None, commands, commits, journal=journal)
        if journal is not None:
            from qa import teensie_vent
            report["vent"] = teensie_vent.audit(paths[0], frames, report["peers"], journal)
    cage = live.native(paths[0], end, report, frames)
    require(len(paths) == 2 and len(frames) == ticks and ticks-end >= live.ARRIVAL
            and not (run/"final/transition.txt").exists(), "Missing or interrupted Raycap")
    for path in paths:
        require(not any(r[0] == "GRAPPLE_SAVE" for r in rows(path.with_suffix(".life.log"))),
                "Unexpected grapple re-grant")
    arrival = live.boat_exit.visit(paths[1], TARGET, end+1, ticks)
    require(not arrival["boundary"] and not arrival["applied"] and not arrival["releases"], "Raycap override")
    live.trace_token(paths[1], TARGET, live.OPENINGS[TARGET], 52)
    live.watched(paths[1], TARGET, ticks-end)
    require(live.party(run, frames, end) == epoch and pilot.phase == "portal" and pilot.dancing,
            "Wrong listener or incomplete pilot")
    motion = report["motion"] = live.travel(paths[0], frames, report["controller"], commits, revision)
    award = report["rescue"] = live.rescue(paths[0], frames, report["edges"][43], cage,
                                          report["controller"]["owner"], motion["leases"][2])
    saved = report["save"] = save(run, paths[0], frames, end, award, before, epoch, data, motion["leases"])
    report["peers"] = sockets(run, frames, end, before, saved["entry"], commands, commits)
    report.update(stage="transferred", arrival=end+1, passed=True)


ERRORS = (OSError, EOFError, ValueError, TypeError, IndexError, KeyError, StopIteration, struct.error,
          RuntimeError, OverflowError, asyncio.TimeoutError)


def inspect(run):
    report = dict(diagnostic=True, earned=False, passed=False, stage="incomplete", errors=[])
    try:
        run = Path(run).resolve(strict=True)
        require(inventory(run) == read(run/"handoff.json"), "Changed continuation inventory")
        verify(run, origin(run.parent/SOURCE), report)
    except ERRORS as exc:
        report["errors"].append(f"{type(exc).__name__}: {exc}")
    return report


def audit(run):
    report = inspect(run)
    require(report["passed"], "; ".join(report["errors"]))
    return report


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter,
                                  allow_abbrev=False)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check-source", type=Path)
    mode.add_argument("--record", type=Path, metavar="LY")
    mode.add_argument("--audit", type=Path, metavar="RUN")
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--vent-log", action="store_true", help="Record native Learn_60 vent receipts")
    args = cli.parse_args(argv)
    if args.ticks is not None and not args.record:
        cli.error("--ticks requires --record")
    if args.vent_log and not args.record:
        cli.error("--vent-log requires --record")
    try:
        if args.check_source:
            print("Verified diagnostic source only", json.dumps(origin(args.check_source).lineage))
            return 0
        run = args.audit or record(args.record, 12000 if args.ticks is None else args.ticks, vent_log=args.vent_log)
        result = inspect(run)
        print(json.dumps(result, indent=2, allow_nan=False))
        return 0 if result["passed"] else 1
    except ERRORS as exc:
        print("NOT VERIFIED:", exc)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
