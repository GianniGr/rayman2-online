"""Compile trusted host captures offline. Only validated JSON is read at startup.

Run python -m world.profiles compile --world FILE --interaction FILE --level MAP
to list observed transitions. Review their meaning in game, then repeat with
--switch ID:INDEX or --dialogue ID:INDEX and --output PROFILE. To certify a
new counter add --credit FILE --pickup FILE --yellow-total N. Use the actual
remaining count before the first verified reaction of this visit. Use only a single host run per invocation.
Combine reviewed maps with python -m world.profiles bundle --output MAPS.json
FIRST.json SECOND.json. A bundle embeds each profile and never follows paths.
"""
import argparse
import json
import re
from pathlib import Path


def require(ok, message="invalid interaction profile"):
    if not ok:
        raise ValueError(message)


def number(n, low=1, high=1000000):
    require(type(n) is int and low <= n <= high)
    return n


def label(s, limit=15):
    require(type(s) is str and 0 < len(s) <= limit and s != "_"
            and re.fullmatch(r"[a-zA-Z0-9_-]+", s))
    return s


def unique(pairs):
    out = {}
    for key, value in pairs:
        require(key not in out, "duplicate JSON key")
        out[key] = value
    return out


def map_environment(data):
    require(type(data) is dict and set(data) == {"version", "level", "bindings", "yellow"})
    number(data["version"], 1, 1)
    level = label(data["level"], 63)
    require(type(data["bindings"]) is list and len(data["bindings"]) <= 128)
    result = {"OSO_SWITCHES": [], "OSO_DIALOGUES": [], "OSO_YELLOW_RULES": [],
              "OSO_INTERACTIONS": []}
    seen, names = set(), {}
    for row in data["bindings"]:
        require(type(row) is list and len(row) == 7)
        kind, uid, family, model, index, tick, state = row
        require(kind in ("switch", "dialogue"))
        number(uid, 1, 65536)
        label(family)
        label(model)
        number(index, 0, 254)
        number(tick, 0, 4294967295)
        number(state, 0, 1)
        require(family not in ("World", "Lums", "Cage"))
        require((uid, index) not in seen and (kind, uid) not in seen, "conflicting binding")
        require(names.setdefault(uid, (family, model)) == (family, model))
        seen.update(((uid, index), (kind, uid)))
        key = "OSO_SWITCHES" if kind == "switch" else "OSO_DIALOGUES"
        result[key].append(f"{level}:{uid}:{family}:{model}:{index}")
    yellow = data["yellow"]
    if yellow is not None:
        require(type(yellow) is dict and set(yellow) == {"world", "total", "samples"})
        world, total = number(yellow["world"], 1, 65536), number(yellow["total"], 1, 127)
        require(world not in names)
        if level.lower() in ("water_10", "nave_10", "bast_09", "bast_10"):
            require(world == 3 and total <= 50)
        rows = yellow["samples"]
        require(type(rows) is list and 1 <= len(rows) <= total)
        used, previous, remaining = set(), -1, total
        for row in rows:
            require(type(row) is list and len(row) in (5, 7))
            tick, uid, seat, before, after, *ordinal = row
            number(tick, 0, 4294967295)
            number(uid, 1, 65536)
            number(seat, 1, 4)
            number(before, 1, 255)
            number(after, 0, 254)
            require(tick >= previous and uid != world and uid not in used and uid not in names)
            if ordinal:
                start, end = (number(v, 0, 255) for v in ordinal)
                require(end == (start + 5) % 256, "invalid bundle ordinal")
            require(before == remaining and after == before - (5 if ordinal else 1),
                    "discontinuous yellow count")
            previous, remaining = tick, after
            used.add(uid)
        result["OSO_YELLOW_RULES"].append(f"{level}:{world}:{total}")
    require(yellow or data["bindings"], "no certified bindings")
    return {key: ",".join(value) for key, value in result.items()}


def environment(data):
    maps = [data]
    if type(data) is dict and "profiles" in data:
        require(set(data) == {"version", "profiles"})
        number(data["version"], 1, 1)
        maps = data["profiles"]
        require(type(maps) is list and 1 <= len(maps) <= 256, "invalid map list")
    combined, levels = {}, set()
    for entry in maps:
        fields = map_environment(entry)
        key = entry["level"].casefold()
        require(key not in levels, "duplicate level profile")
        levels.add(key)
        for field, value in fields.items():
            values = combined.setdefault(field, [])
            if value:
                values.append(value)
    env = {field: ",".join(values) for field, values in combined.items()}
    require(all(len(value) <= 8191 for value in env.values()) and
            sum(map(len, env.values())) <= 24000, "campaign environment too large")
    return env


def read_profile(path):
    """Read one bounded, local, explicitly supplied file. No embedded paths."""
    try:
        path = Path(path)
        require(path.is_file() and not path.is_symlink(), "expected a regular profile file")
        with path.open("rb") as stream:
            raw = stream.read(65537)
        require(len(raw) <= 65536, "profile exceeds 64 KiB")
        return json.loads(raw.decode("utf-8"), object_pairs_hook=unique)
    except (OSError, TypeError, RecursionError) as exc:
        raise ValueError("unreadable interaction profile") from exc


def profile_env(path):
    return environment(read_profile(path))


def lines(path):
    with Path(path).open("rb") as stream:
        while True:
            line = stream.readline(8193)
            if not line:
                return
            require(len(line) <= 8192 and line.endswith(b"\n"), "oversized or partial QA line")
            yield line


def compile_capture(world, interaction, level, switches=(), dialogues=(),
                    credit=None, pickup=None, total=None):
    from net.protocol import frame_key
    level = label(level, 63)
    frames, events, actors = {}, {}, {}
    latest = 0
    for raw in lines(interaction):
        row = raw.decode("ascii").split()
        if row[:1] == ["LEVEL"]:
            _, tick, game, name = row
            tick = number(int(tick), 1, 4294967295)
            require(tick > latest, "out-of-order WORLD tick or mixed runs")
            latest = tick
            frames[tick] = (name, number(int(game), 0, 4294967295))
        elif row[:1] == ["BOOL"]:
            _, tick, record, index, old, new, seat = row
            name, uid, family, model = record.split(":")
            if name == level:
                require((old, new) in (("0", "1"), ("1", "0")))
                number(int(seat), 0, 4)
                events.setdefault((int(uid), int(index)), []).append(
                    (family, model, int(tick), int(new), int(seat)))
    # Native frame numbers restart on level entry. Never use a min/max
    # interval to associate a reaction with a different visit or actor.
    observed = {}
    previous = 0
    for raw in lines(world):
        if not raw.startswith(b"WORLD "):
            continue
        key = frame_key(raw)
        require(key, "invalid WORLD snapshot")
        tick = key[1]
        require(tick > previous, "duplicate or out-of-order WORLD snapshot")
        previous = tick
        if tick not in frames or frames[tick][0] != level:
            continue
        game = frames[tick][1]
        require(game not in observed, "ambiguous native tick, split captures by visit")
        _, _, _, _, _, partial, *records = raw.decode("ascii").split()
        present = observed[game] = set()
        for record in records:
            uid, family, model, *_ = record.split(",")
            require(actors.setdefault(int(uid), (family, model)) == (family, model),
                    "actor identity changed during capture")
            if partial == "0":
                present.add(int(uid))
    require(observed, "no matching host LEVEL and WORLD records")
    bindings = []
    for kind, choices in (("switch", switches), ("dialogue", dialogues)):
        for choice in choices:
            uid, index = map(int, choice.split(":"))
            samples = events.get((uid, index))
            require(samples, "no captured typed transition for " + choice)
            owner, last_tick, last_state = None, -1, None
            for family, model, tick, state, seat in samples:
                require(actors.get(uid) == (family, model) and uid in observed.get(tick, ()),
                        "transition outside matching WORLD capture")
                require(tick > last_tick and state != last_state, "discontinuous Boolean trace")
                last_tick, last_state = tick, state
                if kind == "dialogue":
                    if state:
                        require(seat, "dialogue started without a player read")
                        owner = seat
                    else:
                        require(owner and seat in (0, owner), "dialogue owner mismatch")
                        owner = None
            require(any(sample[4] for sample in samples), "no player interaction observed")
            require(owner is None, "dialogue never completed")
            bindings.append([kind, uid, family, model, index, tick, state])
    yellow = None
    if total is not None:
        require(credit and pickup, "yellow calibration needs both credit and pickup traces")
        contacts, taken, samples = {}, {}, []
        for raw in lines(pickup):
            row = raw.decode("ascii").split()
            if row[:1] != ["TAKEN_OR_DEAD"] or row[1:2] != [level]:
                continue
            _, _, tick, uid, family, seat, reads, _ = row
            if family == "Lums" and int(reads) > 0:
                require((int(tick), int(uid)) not in taken, "duplicate pickup evidence")
                taken[int(tick), int(uid)] = int(seat)
        for raw in lines(credit):
            row = raw.decode("ascii").split()
            if row[1:2] != [level]:
                continue
            if row[0] == "CONTACT" and row[4] == "1" and row[6] == "1":
                require((int(row[2]), int(row[3])) not in contacts, "duplicate credit evidence")
                contacts[int(row[2]), int(row[3])] = int(row[5])
            elif row[0] in ("YELLOW", "BUNDLE"):
                require(len(row) == (9 if row[0] == "BUNDLE" else 7))
                samples.append(tuple(map(int, row[2:])))
        require(samples, "no verified yellow samples")
        wid = samples[0][2]
        require(actors.get(wid) == ("World", "GlobalActorMode"), "World actor mismatch")
        yellow = dict(world=wid, total=total, samples=[])
        for tick, uid, actor, before, after, *ordinal in samples:
            seat = contacts.get((tick, uid))
            require({wid, uid}.issubset(observed.get(tick, ()))
                    and actor == wid and seat and taken.get((tick, uid)) == seat
                    and (actors.get(uid) == ("Lums", "Alw_Lums_Model") or
                         (not ordinal and actors.get(uid) == ("Lums", "CHR_lums_basic"))),
                    "uncorroborated yellow sample")
            yellow["samples"].append([tick, uid, seat, before, after, *ordinal])
    if not bindings and not yellow:
        return {"review_only": sorted(f"{uid}:{index}" for uid, index in events)}
    data = dict(version=1, level=level, bindings=bindings, yellow=yellow)
    environment(data)
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="command", required=True)
    modes.add_parser("check").add_argument("profile", type=Path)
    bundle = modes.add_parser("bundle")
    bundle.add_argument("inputs", nargs="+", type=Path)
    bundle.add_argument("--output", required=True, type=Path)
    build = modes.add_parser("compile")
    for key in ("world", "interaction", "level", "credit", "pickup", "output"):
        build.add_argument("--" + key, required=key in ("world", "interaction", "level"))
    build.add_argument("--yellow-total", type=int)
    build.add_argument("--switch", action="append", default=[])
    build.add_argument("--dialogue", action="append", default=[])
    args = parser.parse_args()
    try:
        if args.command == "check":
            print(json.dumps(profile_env(args.profile), indent=2))
            return
        if args.command == "bundle":
            require(len(args.inputs) <= 256, "too many inputs")
            data = {"version": 1, "profiles": [read_profile(p) for p in args.inputs]}
            environment(data)
        else:
            data = compile_capture(args.world, args.interaction, args.level, args.switch,
                                   args.dialogue, args.credit, args.pickup, args.yellow_total)
        encoded = json.dumps(data, separators=(",", ":"))
        if args.output:
            require("review_only" not in data, "review candidates before exporting")
            require(len(encoded) + 2 <= 65536, "profile exceeds 64 KiB")
            with Path(args.output).open("x", encoding="utf-8") as stream:
                stream.write(encoded + "\n")
        else:
            print(encoded)
    except (ValueError, OSError, IndexError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
