"""Audit Mapmonde controls. Earned runs require a verified source and restore."""
import argparse
import hashlib
from itertools import groupby
import json
import math
from pathlib import Path


def require(ok, message):
    if not ok:
        raise ValueError(message)


def pulse_report(rows, start, end, stop, index, mask, axes, movement):
    """Include coast up to the next command. Use actual KEYS pulse boundaries."""
    seat = index+1
    before = rows[start-1]["points"][index]
    moved = []
    yaws, clips, readings, receipts = set(), set(), set(), set()
    for tick in range(start, stop):
        frame = rows[tick]
        moved.append(math.dist(before, frame["points"][index]))
        if tick > end:
            continue
        yaws.add(frame["KEYS"][4+index])
        clips.add(frame["KEYS"][8+index] >> 16)
        generation, seq = frame["SAMPLES"][2*index:2*index+2]
        if seq:
            require(generation == frame["OWNERS"][index], f"Stale lease at {tick}")
            receipts.add(seq)
        if index:
            entry = movement[tick, seat]
            require(int(entry[5]) == int(entry[7]) == mask and not mask & ~int(entry[6]),
                    f"Clone input mismatch at {tick}")
        for heading in (axes or {}).get((tick, seat), []):
            require(list(map(int, heading[5:8])) == [mask, generation, seq],
                    f"Joystick receipt mismatch at {tick}")
            angle = int(heading[8])
            vector = tuple(map(float, heading[9:11]))
            require(len(vector) == 2 and abs(math.hypot(*vector)-1) < .001,
                    f"Invalid camera axis at {tick}")
            if angle:
                theta = (angle-1)*math.tau/65536
                require(seq and 1 <= angle <= 65536 and
                        math.dist(vector, (math.cos(theta), math.sin(theta))) < .0005,
                        f"Unconfirmed heading at {tick}")
            readings.add(tick)

    def marker(t):
        return next((key for key, pos in rows[t]["markers"].items()
                     if math.dist(pos, rows[t]["points"][index]) < .001), None)

    return dict(seat=seat, mask=mask, ticks=[start, end], held=end-start+1,
                requested_at=rows[start]["request_start"], receipts=len(receipts),
                axis_ticks=len(readings) if axes is not None else None,
                clips=sorted(clips), yaw_count=len(yaws),
                markers=[marker(start-1), marker(stop-1)], peak_travel=round(max(moved), 4))


def dialogue_report(events, pulses, murfy_ticks):
    """Verify the first Mapmonde tutorial using the native prompt edges."""
    starts = {p["ticks"][0] for p in pulses if p["seat"] == 1 and p["mask"] == 32}
    text, accepted, changed = set(), [], set()
    for line in events:
        level, tick, actor, _, name, value = line.split()
        if actor != "84":
            continue
        tick = int(tick)
        require(level == "Mapmonde", "Unexpected dialogue level")
        if name == "eFunc_TextAffiche":
            text.add(tick)
        elif name == "eCond_JustPressedBut" and value == "1":
            require(tick in murfy_ticks and tick in starts, f"Unmatched Murfy input at {tick}")
            accepted.append(tick)
        elif name == "eProc_ChangeMyComport":
            changed.add(tick)
    require(len(accepted) == 6 and accepted == sorted(set(accepted)),
            "Expected six distinct Murfy confirmations")
    require(text and min(text) <= accepted[0] and accepted[-1] in changed,
            "Missing Murfy text or dialogue exit")
    require(any(p["seat"] == 1 and p["mask"] == 1 and p["ticks"][0] > accepted[-1]
                and p["markers"] == [14, 13] and p["peak_travel"] > 12 for p in pulses),
            "No verified P1 14-to-13 UP traversal after dialogue")
    return dict(first_text=min(text), confirmed=accepted, exit=accepted[-1])


def rescue_progress(source, summary, start):
    """Only cage 64 may increase the party's rescue count after this restore."""
    from abilities.early_route_resume import cage_contacts, cage_fields, level_clocks, read_receipts
    rescue = summary["rescue"]
    arrival = summary["arrival"]
    require(start < rescue < summary["playback"] < arrival, "Missing rescue before playback")
    last = arrival-1
    if summary["last_without_flags"] is not None:
        require(summary["last_without_flags"] == last, "Missing progress before exit")
        last -= 1
    rewards = read_receipts(source/"rewards.jsonl")
    require(list(rewards) == list(range(start+1, last+1)), "Incomplete live rescue history")
    rows = [line for path in source.glob("*.interaction.log") for line in path.read_text().splitlines()
            if line.startswith(("LEVEL ", "CAGE_"))]
    clocks = level_clocks(rows, start+1, last)
    require(cage_contacts(rows, clocks, rewards, False) == (None, rescue), "Unexpected cage grant")
    require(cage_fields((source/"checkpoint-state.exit").read_bytes()) == [2, 384],
            "Wrong saved rescue count or bits")


def check_inventory(folder):
    """Compare every peer's complete FLAGS and CELLS records with the same host WORLD."""
    world, = folder.glob("*.world.log")
    with world.open() as stream, (folder/"inventory.jsonl").open() as receipts, \
            (folder/"frames.jsonl").open() as frames:
        previous = None
        last = None
        for line in frames:
            tick, level = json.loads(line)[:2]
            require(last is None or tick == last+1, "Discontinuous inventory")
            last = tick
            row = receipts.readline()
            require(row, f"Missing peer inventory at {tick}")
            received, peers = json.loads(row)
            require(received == tick and len(peers) == 4, f"Wrong inventory tick or party at {tick}")
            records = {}
            for raw in stream:
                kind, stamp, *fields = raw.split()
                require(int(stamp) == tick, f"Host inventory gap at {tick}")
                if kind in ("FLAGS", "CELLS"):
                    require(kind not in records, f"Repeated {kind} at {tick}")
                    records[kind] = list(map(int, fields))
                if kind == "WORLD":
                    break
            else:
                raise ValueError(f"Truncated host inventory at {tick}")
            if previous:
                require(previous == "mapmonde" and level != previous, "Missing inventory outside EXIT")
            previous = None
            if not records:
                # The engine may tear down the World just before a native handoff.
                previous = level
                expected = None
            else:
                require(len(records.get("FLAGS", [])) == 7 and len(records.get("CELLS", [])) == 45,
                        f"Partial host inventory at {tick}")
                expected = [records["FLAGS"], records["CELLS"]]
            require(peers == [expected]*4, f"Host/peer inventory disagreement at {tick}")
        require(last and not previous and not receipts.readline(), "Missing final inventory or extra peer receipt")


def earned_source(folder, source, checkpoint, origin=None):
    """Bind the hub restart to the exact Learn_10 run and its starting checkpoint."""
    from campaign.check_learn_hub import earned_route, fresh_checkpoint, saved_hub, synthetic, transfer
    from campaign.compile_events import parse_trace
    from qa.cage_restart import inputs

    require(not any(synthetic(p) for p in (folder, source, checkpoint, origin) if p),
            "Synthetic evidence cannot prove an earned hub entry")
    probe = json.loads((folder/"probe.json").read_bytes())
    require(probe["synthetic"] is False and probe["source"] == source.name,
            "Wrong hub source")
    files = {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
             for p in source.glob("campaign.json*") if p.is_file() and not p.name.endswith(".lock")}
    require(files and files == probe["files"], "Changed initial hub save")
    summary = json.loads((source/"traversal.json").read_bytes())
    if summary.get("new_game"):
        from qa.new_game_route import audit as new_game
        require(origin is None and checkpoint.resolve() == source.resolve(),
                "Uninterrupted New Game requires the original hub capture as --earned-from")
        return new_game(source)
    if (checkpoint/"traversal.json").is_file() and json.loads(
            (checkpoint/"traversal.json").read_bytes()).get("new_game"):
        from qa.new_game_checkpoint import audit as recovered_game
        require(origin is None, "A fresh Story checkpoint cannot also have a first-cage source")
        return recovered_game(checkpoint, source)
    require(summary["synthetic"] is False and summary["stop"] == "transfer",
            "Missing clean Learn_10 transfer")
    visits = [v for path in sorted(source.glob("*.trace")) for v in parse_trace(path.read_bytes())]
    frames = [json.loads(line) for line in (source/"frames.jsonl").read_text().splitlines()]
    clock = (line for path in source.glob("*.interaction.log")
             for line in path.read_text().splitlines() if line.startswith("LEVEL "))
    status = transfer(visits, frames, summary, clock)
    require(status["path"] == "cinematic" and summary["votes"] == [[status["scene"]]]*4 and
            summary["arrival"] == status["exit_tick"]+1, "Missing unanimous ending or arrival")
    require(saved_hub(source, status)["revision"] == 4, "Expected first hub entry")
    _, record, manifest = inputs(checkpoint, 4, False)
    rescue_progress(source, summary, record[0])
    if origin:
        require((checkpoint/"cage-start.json").exists(), "Expected an actual first-cage restart")
        earned_route(origin, checkpoint, source, status, summary)
    else:
        # A completed fresh route must have all the original contact receipts.
        # Only the sealed, interrupted handoff can lack traversal.json.
        if (checkpoint/"traversal.json").exists():
            fresh_checkpoint(checkpoint, record)
        else:
            require(hashlib.sha256(record[3]).hexdigest() ==
                    "65701f8bd95dfbe97696f69dbfaa64a31db6fff869d88b47b49dfbc5cc3164e7",
                    "Unrecognized handoff checkpoint")
        require(json.loads((source/"cage-start.json").read_bytes()) == manifest,
                "Upper restore manifest mismatch")
        restore = "RESTORE " + record[1].decode("ascii").strip() + " WIPE"
        require((source/"checkpoint.log").read_text().splitlines().count(restore) == 1,
                "Missing native Learn_10 restore")
    return status


def audit(folder, dialogue=None, *, earned=None, origin=None):
    probe = folder/"probe.json"
    if probe.is_file() and json.loads(probe.read_bytes()).get("inventory"):
        check_inventory(folder)
    if earned:
        earned_source(folder, *earned, origin=origin)
        require((folder/"checkpoint.log").read_text().splitlines() == ["ENTRY Mapmonde PLAYER"],
                "Missing native hub entry")
        for path in earned[0].glob("campaign.json*"):
            if path.name == "campaign.json" or path.name.endswith((".entry", ".entry.reserve", ".osl")):
                require(path.read_bytes() == (folder/path.name).read_bytes(), "Hub progress changed")
    else:
        require((folder/"DIAGNOSTIC-SYNTHETIC.txt").is_file(), "Expected synthetic hub evidence")
    world, = folder.glob("*.world.log")
    trace, = folder.glob("*.trace")
    require(trace.read_text().splitlines()[0] == "VISIT 1 Mapmonde", "Wrong map")
    rows, axes, movement, murfy_ticks = {}, {}, {}, set()
    with world.open(encoding="ascii") as stream:
        for line in stream:
            name, number, *fields = line.split()
            tick = int(number)
            row = rows.setdefault(tick, {})
            if name in ("LIFE", "SCENE", "EGATE", "KEYS", "OWNERS", "SAMPLES"):
                require(name not in row, f"Repeated {name} at {tick}")
                row[name] = list(map(int, fields))
            elif name in ("STATE", "EXTRA"):
                require(name not in row, f"Repeated {name} at {tick}")
                row[name] = fields
            elif name == "WORLD":
                require("markers" not in row, f"Repeated WORLD at {tick}")
                if dialogue is not None and any(item.startswith("84,murfy,SDZ_MurfyMM,")
                                                for item in fields[4:]):
                    murfy_ticks.add(tick)
                row["markers"] = {int(f[0]): tuple(map(float, f[6:9]))
                                  for f in map(lambda item: item.split(","), fields[4:])
                                  if f[1:3] == ["pastille", "YAM_Pastille"]}
    for kind, target in (("heading", axes), ("movement", movement)):
        path = trace.with_suffix("."+kind+".log")
        if kind == "heading" and not path.exists():
            # The native logger opens lazily on the first overridden axis.
            axes = None
            continue
        for line in path.read_text().splitlines():
            fields = line.split()
            key = int(fields[1]), int(fields[2])
            require(fields[4] == "Mapmonde" and int(fields[3]) > 0, "Invalid actor")
            if kind == "heading":
                target.setdefault(key, []).append(fields)
            else:
                require(key not in target, "Duplicate clone movement")
                target[key] = fields

    controls, requests = [], []
    for line in (folder/"frames.jsonl").read_text().splitlines():
        tick, level, scene, points, keys, wanted = json.loads(line)
        require(tick == len(controls)+1 and level.lower() == "mapmonde", "Non-contiguous hub visit")
        row = rows[tick]
        state, extra = row["STATE"], row["EXTRA"]
        xyz = [list(map(float, v)) for v in (state[:3], state[4:7], extra[1:4], extra[6:9])]
        require(points == xyz and state[3] == "1" and extra[0] == "12" and
                row["OWNERS"] == rows[1]["OWNERS"] and all(row["OWNERS"]) and
                row["KEYS"][:4] == keys and not scene and not row["LIFE"][0] and
                row["SCENE"] == row["EGATE"] == [0] and "markers" in row,
                f"Unverified playable frame at {tick}")
        row["points"] = points
        controls.append(keys)
        requests.append(wanted)
    pulses = []
    for keys, group in groupby(range(1, len(controls)+1), key=lambda t: controls[t-1]):
        ticks = list(group)
        if any(keys):
            require(sum(bool(v) for v in keys) == 1, "Overlapping controls")
            start = ticks[0]
            requested = next((t for t in range(start, max(0, start-46), -1)
                              if requests[t-1] == keys and (t == 1 or requests[t-2] != keys)), None)
            require(requested and start > 1, f"No preceding request at {start}")
            rows[start]["request_start"] = requested
            index = next(i for i, mask in enumerate(keys) if mask)
            pulses.append((start, ticks[-1], index, keys[index]))
    require(pulses and not any(controls[-1]), "Missing pulses or final release")
    stops = [p[0] for p in pulses[1:]] + [len(controls)+1]
    result = [pulse_report(rows, a, b, stop, i, mask, axes, movement)
              for (a, b, i, mask), stop in zip(pulses, stops)]
    if dialogue is not None:
        with trace.with_suffix(".trace.ai").open() as events:
            dialogue.update(dialogue_report(events, result, murfy_ticks))
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--require-primary", action="store_true")
    parser.add_argument("--earned-from", type=Path, nargs=2, metavar=("HUB_SOURCE", "CHECKPOINT"),
                        help="Verify the saved cinematic exit and exact hub restart")
    parser.add_argument("--first-cage", type=Path, help="Require a complete restored contact chain")
    parser.add_argument("--require-dialogue", action="store_true",
                        help="Check all six P1 confirmations and subsequent 14-to-13 UP travel")
    args = parser.parse_args()
    dialogue = {} if args.require_dialogue else None
    if args.first_cage and not args.earned_from:
        parser.error("--first-cage requires --earned-from")
    result = audit(args.folder, dialogue, earned=args.earned_from, origin=args.first_cage)
    for pulse in result:
        print(json.dumps(pulse))
    if dialogue:
        print(json.dumps(dialogue))
    if args.require_primary:
        require(any(p["seat"] == 1 and p["mask"] == 1 and p["markers"] == [14, 13]
                    and p["peak_travel"] > 12 for p in result), "No verified P1 14-to-13 UP traversal")
