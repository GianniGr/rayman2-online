"""Verify one uninterrupted, unskipped End_10 -> Staff_10 recording offline.

python -B -m qa.ending_handoff FOLDER
python -B -m qa.ending_handoff FOLDER --earned-from END_ENTRY_FOLDER

A direct diagnostic start cannot establish an earned ending. The second mode
checks the supplied prior visit and both supervisor ending stamps. Neither
certifies credits dismissal, campaign completion or the preceding gameplay.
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
from net.campaign import Campaign, validated_entry
from net.checkpoints import registered_world, valid_entry
from net.progress import Progress
from net.protocol import frame_key
from qa.opening_holds import OPENINGS, one_file, trace_token, unique_fields


ROOT = Path(__file__).resolve().parents[1]
RULES = ROOT/"campaign"/"reviewed.rules"
PERMISSION = ("end_10", "staff_10", 1)
FRAMES = 5400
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


def earned_entry(source):
    """Inspect only. Route.resume_ending would delete an invalid stamp."""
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


def verify_save(folder, source):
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
    else:
        origin, base = earned_entry(source)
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
    recovery = host.recovery_report(folder/"campaign.json", after)
    require(recovery.get("entry") == "primary" and not recovery["pending_ledger"],
            "unconfirmed campaign recovery")
    if source is not None:
        require((folder/"campaign.json.ending").read_bytes() == stamp(after, end),
                "supervisor did not accept earned credits")
    return before, after, base, end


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


def verify_streams(folder, world, before, after, base, end):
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
    require(isinstance(meta, dict) and meta.get("mode") == mode and meta.get("version") == 1 and
            re.fullmatch("[0-9a-f]{64}", str(meta.get("host_sha256"))) and
            meta.get("rules_sha256") == digest(RULES) and host.credits_permission(RULES) == PERMISSION,
            "wrong evidence branch, host or reviewed rules")
    require(meta.get("files") == inventory(folder), "recording inventory mismatch")
    before, after, base, end = verify_save(folder, source)
    world = one_file(folder, "*.world.log")
    verify_traces(folder, before, after, base, end, world)
    hp = verify_streams(folder, world, before, after, base, end)
    return dict(mode=mode, players=4, agreed_ticks=FRAMES, exit=end, credits=end+1,
                credits_ticks=base+FRAMES-end, hp=hp, owners=[1, 2, 3, 4], revision=after.revision,
                earned_entry=bool(source), campaign_completion=False, host_sha256=meta["host_sha256"])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--earned-from", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(audit(args.folder, args.earned_from), indent=2))
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"NOT CERTIFIED: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
