"""Verify one uninterrupted, unskipped End_10 -> Staff_10 recording offline.

python -B -m qa.ending_handoff FOLDER
python -B -m qa.ending_handoff FOLDER --earned-from END_ENTRY_FOLDER

Version 2 requires the committed Story entry and native Rhop_10 departure
receipts. Version 1 is the original archive verdict only. Neither certifies
credits dismissal, campaign completion or the preceding combat.
"""
import argparse
from contextlib import ExitStack
import hashlib
import json
from pathlib import Path
import re
import sys

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from campaign.compile_events import parse_trace
from net import host
from net.campaign import Campaign, _redirected, validated_entry
from net.checkpoints import registered_world, retains_progress, valid_entry
from net.progress import Progress
from net.protocol import frame_key
from qa.opening_holds import OPENINGS, one_file, trace_token, unique_fields
from qa import health_handoff


ROOT = Path(__file__).resolve().parents[1]
RULES = ROOT/"campaign"/"reviewed.rules"
PERMISSION = ("end_10", "staff_10", 1)
FRAMES = 5400
DEPARTURE = ("exit-proof.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit")
DIAGNOSTIC = "DIAGNOSTIC-START.txt"
FORBIDDEN = ("skip-applied.txt", "wipe.txt", "campaign-rules-error.txt",
             "campaign-complete.txt", "credits-dismissed.txt", "campaign.json.complete.json",
             "campaign.json.recovery.pending", "DIAGNOSTIC-SYNTHETIC.txt")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024*1024), b""):
            h.update(block)
    return h.hexdigest()


def inventory(folder):
    """Include the original socket bytes and save companions, not just a verdict."""
    files = {}
    for path in folder.rglob("*"):
        require(not path.is_symlink(), f"redirected evidence: {path.name}")
        if path.is_file() and path != folder/"handoff.json":
            files[path.relative_to(folder).as_posix()] = digest(path)
    return files


def committed(folder):
    path = folder/"campaign.json"
    for name in FORBIDDEN:
        require(not (folder/name).exists(), f"unexpected {name}")
    raw = path.read_bytes()
    game = Campaign(path, None, inspect=True)
    require(game.snapshot == raw and "campaign_id" in json.loads(raw) and
            (folder/"campaign.json.recovery").read_bytes() == game._fingerprint(raw)+raw,
            "missing campaign identity or inconsistent recovery mirror")
    return game


def stamp(game, tick):
    route = host.Route(game)
    route.permission = PERMISSION
    return route.ending_stamp(tick)


def transfer(folder, game, tick):
    slot = Progress.for_campaign(folder/"campaign.json", game.revision)
    data = slot.entry.read_bytes()
    require(valid_entry(data, game.level, tick) and registered_world(data) and
            slot.entry_sha256 == hashlib.sha256(data).hexdigest() and
            slot.entry_reserve.read_bytes() == slot._seal(slot.entry_reserve, data),
            "invalid, unbound or unpaired native World entry")
    return data


def legacy_entry(source):
    """Only for rechecking v1 archives. Never used to start a new capture."""
    require(not source.name.lower().startswith("diagnostic-") and not (source/DIAGNOSTIC).exists(),
            "diagnostic source cannot establish earned entry")
    game = committed(source)
    require(game.level.lower() == "end_10" and game.previous and game.revision > 1 and
            game.visited[0].lower() == "jail_10" and game.entry is not None, "wrong ending origin")
    raw = (source/"campaign.json.ending").read_bytes()
    match = re.fullmatch(rb"OSE1 ([1-9][0-9]{0,9}) [0-9a-f]{64}\n", raw)
    require(match and int(match[1]) <= 0xffffffff-FRAMES, "invalid End_10 stamp")
    base = int(match[1])
    require(raw == stamp(game, base), "unbound End_10 stamp")
    transfer(source, game, base)
    recovery = host.recovery_report(source/"campaign.json", game)
    require(recovery["tick"] is None and not recovery["pending_ledger"], "expected committed map entry")
    return game, base


def companions(folder):
    """Hash all slot generations. Never follow redirected source companions."""
    require(not _redirected(folder.lstat()), "redirected campaign folder")
    files = {}
    for path in folder.glob("campaign.json*"):
        if path.name == "campaign.json.host.lock":
            continue
        require(not _redirected(path.lstat()) and path.is_file(), "invalid campaign companion")
        files[path.name] = digest(path)
    return files


def current_entry(folder, game):
    """Use the host's read-only journal selection, including its revocation checks."""
    path = folder/"campaign.json"
    recovery = host.recovery_report(path, game)
    require(recovery["campaign"] == "campaign" and recovery["selected"] == "entry" and
            recovery.get("entry") == "primary" and recovery["tick"] is None and
            not recovery["pending_ledger"] and not recovery["completed"], "expected clean primary entry")
    route = host.Route(game, story=True)
    tick = route.resume_ending(path, PERMISSION, 0, inspect=True)
    require(tick and route.ending and route.ending.departure and route.natural_from == game.previous and
            (folder/"campaign.json.ending").read_bytes().startswith((b"OSE2 ", b"OSET1 ")),
            "missing current Story ending stamp")
    raw = transfer(folder, game, tick)
    _, block = health_handoff.decode(raw, game.level, tick)
    return route, raw, block


def native_proof(folder, tick, edge):
    """Use the host's single-line proof grammar even when split() would agree."""
    source, target, group = edge
    expected = f"{tick} {source} {target} {group}".encode("ascii")
    require(re.fullmatch(expected+rb"\r?\n", (folder/"exit-proof.txt").read_bytes().lower()),
            f"invalid native {source} exit proof")


def earned_entry(source):
    """Require the actual Story handoff, not a visited map or an OSRV1 summary."""
    source = Path(source)
    require(not source.name.lower().startswith("diagnostic-") and not (source/DIAGNOSTIC).exists(),
            "diagnostic source cannot establish earned entry")
    require(host.credits_permission(RULES) == PERMISSION, "missing reviewed Story credits edge")
    files = companions(source)
    game = committed(source)
    history = tuple(name.lower() for name in game.visited)
    require(game.level == "End_10" and game.previous == "Rhop_10" and game.entry is not None and
            history[0] == "jail_10" and history[-1] == "end_10" and "staff_10" not in history and
            (len(history) < game.revision or history[-2] == host.STORY_ORIGIN), "wrong Story predecessor")
    route, raw, _ = current_entry(source, game)
    base = route.ending.departure
    require(route.ending == host.StoryEnding(base) and route.credits is None and
            0 < base <= 0xffffffff-FRAMES, "wrong ending clock or premature credits")
    for name in DEPARTURE:
        path = source/name
        require(path.is_file() and not _redirected(path.lstat()), f"missing or redirected {name}")
    native_proof(source, base, (host.STORY_ORIGIN, PERMISSION[0], 0))
    require(health_handoff.departure(source, json.loads(game.snapshot), raw) == base and
            files == companions(source), "changed source or wrong Rhop_10 departure")
    return game, base


def verify_save(folder, source, *, current=False):
    before = committed(folder/"before")
    after = committed(folder)
    require(before.level.lower() == "end_10" and after.level.lower() == "staff_10" and
            after.previous == before.level and after.campaign_id == before.campaign_id and
            after.revision == before.revision+1 and after.visited == before.visited+(after.level,),
            "not a single committed End_10 -> Staff_10 visit")
    if source is None:
        require((folder/DIAGNOSTIC).is_file() and before.revision == 1 and
                before.entry is None and not (folder/"before"/"campaign.json.ending").exists()
                and not (folder/"campaign.json.ending").exists(), "invalid direct diagnostic start")
        base = 0
    elif current:
        origin, base = earned_entry(source)
        initial = folder/"before"
        files = companions(source)
        require(not folder.name.lower().startswith("diagnostic-") and not (folder/DIAGNOSTIC).exists()
                and origin.snapshot == before.snapshot and files == companions(initial) and
                all((source/name).read_bytes() == (initial/name).read_bytes() for name in DEPARTURE)
                and earned_entry(initial)[1] == base, "source differs from staged Story entry")
        for name, value in files.items():
            if name not in ("campaign.json", "campaign.json.recovery", "campaign.json.ending"):
                require(digest(folder/name) == value, f"changed prior companion {name}")
    else:
        origin, base = legacy_entry(source)
        require(not folder.name.lower().startswith("diagnostic-") and not (folder/DIAGNOSTIC).exists()
                and origin.snapshot == before.snapshot and
                (folder/"before"/"campaign.json.ending").read_bytes() == stamp(origin, base),
                "earned source does not match recorded start")

    proof = (folder/"exit-proof.txt").read_text(encoding="ascii").lower().split()
    require(len(proof) == 4 and proof[1:] == ["end_10", "staff_10", "1"], "wrong reviewed exit proof")
    end = int(proof[0])
    require(4632 <= end-base <= FRAMES-600, "short ending or credits window")
    require((folder/"transition.txt").read_text(encoding="ascii").lower().split() ==
            [str(end), "staff_10"], "transition does not match natural exit")
    boundary, *entry = map(int, (folder/"transition-entry.txt").read_text(encoding="ascii").split())
    require(boundary == end and after.entry == validated_entry(entry), "wrong committed native entry")
    require((folder/"checkpoint-state.exit").read_bytes() == transfer(folder, after, end),
            "committed World differs from departure")
    if current:
        native_proof(folder, end, PERMISSION)
        route, raw, block = current_entry(folder, after)
        require(route.ending == host.StoryEnding(base, end) and
                route.credits == host.CreditsEntry(end, "End_10", "Staff_10", 1, 1),
                "credits not earned by this departure")
        # Both generations are known on this side of the swap. A valid
        # Staff member alone must not hide an unrelated pre-swap visit.
        journal = (folder/"campaign.json.ending").read_bytes()
        if journal.startswith(b"OSET1 "):
            require(journal == host.StoryEnding.journal(host.StoryEnding(base).pending(before),
                                                        route.ending.pending(after)),
                    "wrong credits journal predecessor")
        incoming = transfer(folder/"before", before, base)
        require(retains_progress(before.level, raw, incoming), "lost Story progress")
        verify_launches(folder, before, after, base, end, incoming, raw, block)
    else:
        recovery = host.recovery_report(folder/"campaign.json", after)
        require(recovery.get("entry") == "primary" and not recovery["pending_ledger"],
                "unconfirmed campaign recovery")
        if source is not None:
            require((folder/"campaign.json.ending").read_bytes() == stamp(after, end),
                    "supervisor did not accept earned credits")
    return before, after, base, end


def verify_launches(folder, before, after, base, end, incoming, outgoing, block):
    """Bind the two actual child environments and native pre-actor readbacks."""
    from qa.bonus_finish import applied
    _, cold = health_handoff.decode(incoming, before.level, base)
    require(cold.epoch != block.epoch and block.presence == block.continuation == 15 and
            tuple(r[0] for r in block.rows) == (1, 2, 3, 4) and block.fixed[:2] == cold.fixed[:2],
            "wrong cold epoch, party or fixed health")
    expected = []
    for game, tick, raw, credits in ((before, base, incoming, None),
                                     (after, end, outgoing, f"{end} End_10 Staff_10 1 1")):
        expected.append([game.level, str(tick), " ".join(map(str, game.entry)),
                         f"{tick}:{raw[-4:][::-1].hex()}", str(block.epoch), credits])
    launches = [json.loads(row) for row in (folder/"launch.log").read_text(encoding="ascii").splitlines()]
    require(launches == expected, "wrong listener, entry, tick base or earned credits launch")
    history = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    startup = [s for s in history if s.startswith(("Online campaign ", "Starting ", "Campaign recovery ",
                                                  "Resuming ", "CAMPAIGN "))]
    recovery = host.recovery_report(folder/"before/campaign.json", before)
    require(len(startup) == 6 and startup[0] == "Campaign recovery "+json.dumps(recovery, sort_keys=True)
            and startup[1].startswith(f"Online campaign End_10 visit {before.revision} save ")
            and startup[1].endswith("campaign.json")
            and startup[2:4] == [f"Resuming ending End_10 {base}", "Starting End_10"],
            "wrong Story recovery or start")
    require((folder/"checkpoint-state.entry").read_bytes() == incoming and
            (folder/"final/checkpoint-state.entry").read_bytes() == outgoing, "wrong staged entry")
    lines = (folder/"final/entry-update.log").read_text(encoding="ascii").splitlines()
    applied(lines[:6], "end_10", incoming)
    applied(lines[6:], "staff_10", outgoing)
    # Native szLevelName can be lower case even when LEVEL uses the installed spelling.
    events = (folder/"final/checkpoint.log").read_text(encoding="ascii").splitlines()
    require(len(events) == 2 and all(re.fullmatch(r"ENTRY (?i:"+level+r") PLAYER", row)
            for row, level in zip(events, PERMISSION[:2])), "wrong native entry history")


def verify_traces(folder, before, after, base, end, world):
    traces = sorted(folder.glob("*.trace"))
    require(len(traces) == 2, "expected exactly two native traces")
    first, second = traces
    visits = [parse_trace(path.read_bytes()) for path in traces]
    require(all(len(v) == 1 for v in visits), "multiple native visits")
    departure, arrival = (v[0] for v in visits)
    boundary = departure["boundary"]
    require(boundary and boundary["event"] == "EXIT" and boundary["tick"] == end and
            boundary["target"].lower() == "staff_10" and not boundary["group"] and
            arrival["boundary"] is None, "wrong native boundary or premature credits exit")
    # EDGE frames are local to the engine. BOUNDARY is on the global host
    # clock. This late edge is absent from the short unanimous-skip probe.
    require([(t, *key[2:]) for _, t, key in departure["rows"] if key[1] == 13] ==
            [(1, 11, 12, 0, 1, 2), (4632, 11, 12, 0, 2, 3)], "missing late ending controller edge")
    require(all(t <= end-base for _, t, _ in departure["rows"]) and
            all(t <= base+FRAMES-end for _, t, _ in arrival["rows"]), "edge outside engine visit")
    require(trace_token(first, "End_10", OPENINGS["End_10"], end-1) == base+1 and
            trace_token(second, "Staff_10", OPENINGS["Staff_10"], 0xffffffff) == end+1,
            "wrong native movie tokens")
    for trace, pause, duration in ((first, 1, end-base), (second, 2, base+FRAMES-end)):
        lines = trace.with_suffix(".life.log").read_text(encoding="ascii").splitlines()
        require(lines and lines[0] == f"PAUSE {pause} 1 0" and
                len(lines)-1 in {(duration-1)//60, duration//60} and
                all(re.fullmatch(fr"LIFE {n*60} 0 0 [0-9]+ [0-9]+ 0", row)
                    for n, row in enumerate(lines[1:], 1)),
                f"native death, respawn or missing life evidence in {trace.name}")

    lines = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    records = [line for line in lines if line.startswith(("CAMPAIGN ", "Changing level ",
               "Session complete", "Team wipe", "COMPLETE ", "DISMISS ", "Resuming "))]
    expected = [f"Resuming ending {before.level} {base}"] if base else []
    expected += [f"CAMPAIGN {before.revision} {before.level} {base+1}",
                 f"Changing level {before.level} -> {after.level}",
                 f"CAMPAIGN {after.revision} {after.level} {end+1}", "Session complete"]
    require(records == expected, "missing or out-of-order supervisor confirmation")
    names = [line.replace("\\", "/").rsplit("/", 1)[-1] for line in lines
             if line.startswith(("Recording ", "Recorded host world "))]
    require(names == [first.name, second.name, world.name], "mismatched supervisor recording paths")


def host_frames(stream, base):
    tick, parts = base+1, {}
    required = {b"LIFE", b"MAXHP", b"SCENE", b"EGATE", b"EXTRA", b"KEYS", b"OWNERS", b"STATE"}
    for raw in stream:
        key = frame_key(raw)
        require(key and key[1] == tick and key[0] not in parts, f"invalid/duplicate host record at {tick}")
        kind = key[0]
        require(b"STATE" not in parts or kind in (b"PLATFORM", b"WORLD"),
                f"late host record after STATE at {tick}")
        parts[kind] = raw.rstrip(b"\r\n")
        if kind == b"WORLD":
            require(required <= parts.keys(), f"incomplete host pair at {tick}")
            yield tick, parts
            tick, parts = tick+1, {}
    require(not parts and tick == base+FRAMES+1, "wrong length or torn final snapshot")


def read_line(stream):
    row = stream.readline(8193)
    require(row.endswith(b"\n") and len(row) <= 8192, f"short or invalid stream {stream.name}")
    return row.rstrip(b"\r\n")


def verify_streams(folder, world, before, after, base, end, *, current=False):
    if current:
        _, block = health_handoff.decode(transfer(folder, after, end), after.level, end)
        applied = (folder/"final/entry-update.log").read_bytes().splitlines()
    with ExitStack() as stack:
        peers = []
        for seat in range(1, 5):
            stream = stack.enter_context((folder/f"peer-{seat}.log").open("rb"))
            require(read_line(stream) == b"ID %d" % seat and read_line(stream) == b"ROSTER 15",
                    f"wrong P{seat} greeting or roster")
            for n in range(1, 5):
                require(read_line(stream) == b"NAME %d Player %d" % (n, n), f"unexpected P{seat} roster")
            require(read_line(stream) == b"GENERATIONS 1 2 3 4", f"wrong P{seat} generations")
            peers.append(stream)

        source = stack.enter_context(world.open("rb"))
        start_hp = None
        registered = False
        for tick, parts in host_frames(source, base):
            game = before if tick <= end else after
            token = base+1 if tick <= end else 0 if tick == end+1 else end+1
            if tick in (base+1, end+1):
                level = f"LEVEL {tick} {game.level}" + "".join(f" {v}" for v in game.entry or ())
                for stream in peers:
                    require(read_line(stream) == level.encode("ascii"), f"wrong LEVEL at {tick}")
            state = parts[b"STATE"].split()[2:]
            extra = parts[b"EXTRA"].split()[2:]
            entities = parts[b"WORLD"].split()[2:]
            require(state[3] == b"1" and extra[0] == b"12" and entities[3] == b"0" and
                    parts[b"OWNERS"].split()[2:] == b"1 2 3 4".split(), f"lost seat/owner or truncated WORLD at {tick}")
            controller = (b"12,Gen_Cinematique,THX_Spielberg," if tick <= end else b"17,Gen_Cinematique,OLD_THX,")
            require(any(e.startswith(controller) for e in entities[4:]), f"missing movie controller at {tick}")
            require(parts[b"SCENE"].split()[2] == str(token).encode() and
                    parts[b"EGATE"].split()[2] == b"0" and not any(map(int, parts[b"KEYS"].split()[2:6])),
                    f"scene, gate or non-neutral input at {tick}")
            hp = tuple(map(int, entities[:2]+[extra[4], extra[9]]))
            caps = tuple(map(int, parts[b"MAXHP"].split()[2:]+[extra[5], extra[10]]))
            if tick == base+1:
                start_hp = hp
                require(base or hp == (12,)*4, "wrong fresh health")
            require(all(0 < h <= m for h, m in zip(hp, caps)) and hp == start_hp and
                    parts[b"LIFE"].split()[2:] == [b"0"]*5, f"HP or LIFE changed at {tick}: {hp}")
            if tick <= end and b"FLAGS" in parts and b"CELLS" in parts:
                registered = True
            # Compare actual wire bytes, including every entity, with the
            # relay's subscribed projection. LIFE has one timer per recipient.
            rows = [b"LIFE %d 0 0" % tick, parts[b"MAXHP"], parts[b"SCENE"], parts[b"EGATE"],
                    parts[b"EXTRA"], parts[b"KEYS"], b"ACTIVE %d 15" % tick, parts[b"STATE"], parts[b"WORLD"]]
            if current:
                actors = [row for row in entities[4:] if row.partition(b",")[0] == controller.partition(b",")[0]]
                require(len(actors) == 1 and int(actors[0].split(b",")[3]) & 5 == 4,
                        f"inactive or ambiguous controller at {tick}")
                require(tuple(zip(hp, caps)) == tuple(row[1:3] for row in block.rows),
                        f"unbound credits health at {tick}")
                inventory_rows = [parts[k] for k in (b"FLAGS", b"CELLS") if k in parts]
                require(len(inventory_rows) == 2 or (tick == end and not inventory_rows),
                        f"missing registered World at {tick}")
                if tick in (base+1, end+1):
                    i = 4 if tick == base+1 else 10
                    require(all(row.split()[2:] == applied[i+j].split()[2:]
                                for j, row in enumerate(inventory_rows)), f"wrong initial World at {tick}")
                rows[1:1] = inventory_rows
                # Staff #17 begins on the second tick. Its scene token is
                # allocated from the prior boundary, not the playback tick.
                movie = b"MOVIE %d %d 17 %d" % (tick, end+1, end+2) if tick >= end+2 else None
                require(parts.get(b"MOVIE") == movie, f"wrong credits movie at {tick}")
                if movie:
                    rows.insert(-2, movie)
            for seat, stream in enumerate(peers, 1):
                for row in rows:
                    require(read_line(stream) == row, f"P{seat} disagrees at {tick} on {row.split()[0].decode()}")
        require(registered, "no registered World on End_10")
        require(all(not stream.read(1) for stream in peers), "extra peer data after final pair")
    return start_hp


def audit(folder, earned_from=None):
    folder = Path(folder)
    source = None if earned_from is None else Path(earned_from)
    mode = "diagnostic-start" if source is None else "ending-resume"
    meta = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
    require(isinstance(meta, dict) and meta.get("mode") == mode and type(meta.get("version")) is int and
            (meta["version"] == 1 or (source is not None and meta["version"] == 2)) and
            re.fullmatch("[0-9a-f]{64}", str(meta.get("host_sha256"))) and
            meta.get("rules_sha256") == digest(RULES) and host.credits_permission(RULES) == PERMISSION,
            "wrong evidence branch, host or reviewed rules")
    require(meta.get("files") == inventory(folder), "recording inventory mismatch")
    current = meta["version"] == 2
    if current:
        require(not folder.samefile(source) and not (folder/"before").samefile(source)
                and not any((folder/"final"/name).exists() for name in (*FORBIDDEN, DIAGNOSTIC)),
                "invalid source or interrupted terminal visit")
    before, after, base, end = verify_save(folder, source, current=current)
    world = one_file(folder, "*.world.log")
    verify_traces(folder, before, after, base, end, world)
    hp = verify_streams(folder, world, before, after, base, end, current=current)
    return dict(mode=mode, players=4, agreed_ticks=FRAMES, exit=end, credits=end+1,
                credits_ticks=base+FRAMES-end, hp=hp, owners=[1, 2, 3, 4], revision=after.revision,
                earned_entry=bool(source), campaign_completion=False, host_sha256=meta["host_sha256"],
                **(dict(verified_earned_handoff=True, departure=base, campaign_id=after.campaign_id,
                        movie_ticks=base+FRAMES-end-1) if current else {}))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--earned-from", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(audit(args.folder, args.earned_from), indent=2))
    except (OSError, ValueError, RuntimeError, TypeError, KeyError, IndexError) as exc:
        print(f"NOT CERTIFIED: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
