"""Offline check of four map_matrix --idle-trace openings, not campaign credit.

python -B -m qa.opening_holds buildlogs/map-matrix-NEW
python -B -m qa.opening_holds buildlogs/map-matrix-hlj8jym6  # known falls

Only IdleProbe's result attests to agreement between sockets. Independently
check the host's raw frames and accepted native edges for that exact window.
"""
import argparse
import json
import math
from pathlib import Path
import re
import sys
from typing import NamedTuple

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from net.protocol import frame_key


class Opening(NamedTuple):
    controller: tuple  # native personal ID, family, model
    labels: tuple      # independent WORLD identity
    edges: tuple       # native frame, intelligence from, to
    lock: int
    event: tuple       # trace source, event, group or automatic movie ID


OPENINGS = {
    "Jail_10": Opening((15, 12, 14), ("Gen_Cinematique", "OLD_THX"),
                       ((1, 1, 6), (3, 6, 4)), 3, ("AUTO", "SCENE", 15)),
    "End_10": Opening((12, 10, 11), ("Gen_Cinematique", "THX_Spielberg"),
                      ((1, 1, 5), (2, 5, 4)), 1, ("APPLIED", "SCENE_TO_EXIT", 1)),
    "Staff_10": Opening((17, 12, 16), ("Gen_Cinematique", "OLD_THX"),
                        ((1, 1, 6), (2, 6, 4)), 2, ("AUTO", "SCENE", 17)),
    # Native generator, not a director movie. Never invent a scene vote.
    "Raycap": Opening((12, 10, 11), ("Gen_NIK", "NIK_Gen_Raycap"),
                      ((1, 1, 2), (2, 2, 3), (52, 3, 4)), 1, ()),
}
REQUIRED = {"OWNERS", "STATE", "EXTRA", "KEYS", "LIFE", "MAXHP", "SCENE", "EGATE", "WORLD"}
PRE_LOCK_DISTANCE = .05
IDLE_SCOPE = "Neutral four-peer opening diagnostic only; no movement or campaign credit."


def unique_fields(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON key {key}")
        result[key] = value
    return result


def invalid_number(value):
    raise ValueError(f"non-finite JSON number {value}")


def one_file(folder, pattern):
    paths = list(folder.glob(pattern))
    if not paths:
        raise FileNotFoundError(pattern)
    if len(paths) != 1:
        raise ValueError(f"ambiguous {pattern}: {len(paths)} files")
    return paths[0]


def trace_token(path, name, profile, ticks):
    edges, reflex, token, last = [], [], None, 0
    previous = None
    with path.open(encoding="ascii") as stream:
        for line_no, line in enumerate(stream, 1):
            kind, seq, *fields = line.split()
            tick = int(seq)
            if tick < last or tick < 1:
                raise ValueError(f"out-of-order trace at line {line_no}")
            last = tick
            if line_no == 1:
                if (kind, tick, [s.casefold() for s in fields]) != ("VISIT", 1, [name.casefold()]):
                    raise ValueError("wrong initial VISIT")
                continue
            if tick > ticks:
                continue
            if kind == "EDGE":
                level, *numbers = fields
                uid, fam, mod, ref, start, end = map(int, numbers)
                if level.casefold() != name.casefold() or ref not in (0, 1):
                    raise ValueError(f"wrong map or channel at tick {tick}")
                previous = None
                if uid == profile.controller[0]:
                    if (uid, fam, mod) != profile.controller or ref:
                        raise ValueError(f"wrong native controller at tick {tick}")
                    previous = (tick, start, end)
                    edges.append(previous)
                if uid == 1 and ref:
                    reflex.append((tick, fam, mod, start, end))
            elif kind in ("AUTO", "APPLIED"):
                event, group, serial = fields
                if (token is not None or (kind, event, int(group)) != profile.event or
                        tick != profile.lock or previous not in profile.edges or previous[0] != tick
                        or not 0 < int(serial) <= 0xffffffff):
                    raise ValueError(f"unexpected scene acceptance/release at tick {tick}")
                token = int(serial)
                previous = None
            else:
                raise ValueError(f"unexpected {kind} at tick {tick}")
    if tuple(edges) != profile.edges:
        raise ValueError(f"native opening edges: {edges[:6]}")
    if reflex != ([(1, 0, 0, 1, 14)] if profile.event else []):
        raise ValueError(f"unexpected native hero reflex sequence: {reflex[:4]}")
    if profile.event and token is None:
        raise ValueError("missing accepted scene")
    return token or 0


def frames(path, ticks):
    """WORLD closes a frame. Do not join around a gap or count shutdown ticks."""
    expected, parts = 1, {}
    with path.open("rb") as stream:
        for line_no, raw in enumerate(stream, 1):
            key = frame_key(raw)
            if key is None:
                raise ValueError(f"invalid record at line {line_no} (expected tick {expected})")
            kind, tick = key
            kind = kind.decode("ascii")
            if tick > ticks and expected > ticks:
                continue  # the host can emit extra frames after all four clients close
            if tick != expected or kind in parts:
                raise ValueError(f"unexpected {kind} {tick}, expected unique records for {expected}")
            parts[kind] = raw.decode("ascii").split()[2:]
            if kind == "WORLD":
                missing = REQUIRED - parts.keys()
                if missing:
                    raise ValueError(f"tick {tick} missing {sorted(missing)}")
                yield tick, parts
                expected, parts = expected + 1, {}
    if expected <= ticks:
        raise ValueError(f"short recording: expected tick {expected} through {ticks}")


def inspect_world(path, profile, ticks, token, owners, report):
    issues = report["problems"]
    stats = report["seats"] = [dict(seat=i+1, max_drift=0.) for i in range(4)]
    controller = ",".join((str(profile.controller[0]), *profile.labels)) + ","
    initial = anchor = None
    for tick, row in frames(path, ticks):
        report["world_ticks"] = tick
        state, extra, world, keys = (row[k] for k in ("STATE", "EXTRA", "WORLD", "KEYS"))
        actual = list(map(int, row["OWNERS"]))
        if owners is None:
            owners = actual
        if actual != owners or not all(actual) or len(set(actual)) != 4:
            issues.setdefault("ownership", tick)
        if state[3] != "1" or extra[0] != "12" or row.get("ACTIVE", ["15"]) != ["15"]:
            issues.setdefault("missing_player", tick)
        if world[3] != "0":
            issues.setdefault("truncated_world", tick)
        if not any(entity.startswith(controller) for entity in world[4:]):
            issues.setdefault("controller_identity", tick)
        if any(map(int, keys[:4])):
            issues.setdefault("non_neutral", tick)
        if len(keys) != 12 or int(keys[8]) != 6881281:  # held native clip 105, frame 0
            issues.setdefault("hero_pose", tick)
        if row["EGATE"] != ["0"]:
            issues.setdefault("encounter_gate", tick)
        if token is not None and int(row["SCENE"][0]) != (token if tick >= profile.lock else 0):
            issues.setdefault("scene_token", tick)
        dead, *timers = map(int, row["LIFE"])
        if dead or len(timers) != 4 or any(timers):
            issues.setdefault("life", tick)
        hp = list(map(int, world[:2] + [extra[4], extra[9]]))
        maximum = list(map(int, row["MAXHP"] + [extra[5], extra[10]]))
        xyz = [tuple(map(float, p)) for p in (state[:3], state[4:], extra[1:4], extra[6:9])]
        if tick == 1:
            initial = xyz
        # A WORLD row is post-step. The first locked step must already
        # match the last pre-lock row (or the initial row for frame 1).
        if tick == max(1, profile.lock-1):
            anchor = xyz
        for i, seat in enumerate(stats):
            z = xyz[i][2]
            seat.setdefault("start_z", z)
            seat["min_z"] = min(seat.get("min_z", z), z)
            if hp[i] < seat.get("last_hp", hp[i]):
                seat.setdefault("first_damage", tick)
            seat.update(last_hp=hp[i], last_z=z)
            if hp[i] != 12 or hp[i] > maximum[i]:
                issues.setdefault(f"P{i+1}_hp", tick)
            if dead & (1 << i):
                seat.setdefault("first_dead", tick)
            distance = math.dist(initial[i], xyz[i])
            seat["max_drift"] = max(seat["max_drift"], distance)
            # Only displacement accumulated BEFORE the lock may differ from
            # spawn. Compare every locked sample to one fixed XYZ, not its
            # predecessor; even tiny post-lock steps must fail.
            limit = PRE_LOCK_DISTANCE if i and profile.lock > 1 else 0.
            if (math.dist(initial[0], xyz[i]) > limit or distance > limit or
                    (anchor is not None and xyz[i] != anchor[i])):
                issues.setdefault(f"P{i+1}_xyz", tick)


def check_summary(data, ticks, profile, report):
    issues, missing = report["problems"], report["missing"]
    expected = dict(agreed_ticks=ticks, owned_ticks=ticks, neutral_ticks=ticks,
                    scenes=int(bool(profile.event)), gate_ticks=0,
                    scene_ticks=ticks-profile.lock+1 if profile.event else 0,
                    status="idle_observed", reason=None, releases=[], end_neutral=0)
    for key, value in expected.items():
        if key not in data:
            missing.append(key)
        elif type(data[key]) is not type(value) or data[key] != value:
            issues[key] = data[key]
    for key in ("error", "incomplete", "boundary", "divergence", "missing_actor", "misses"):
        if key in data:
            issues[key] = data[key]
    for key in ("agreed_ticks", "owned_ticks", "neutral_ticks", "scene_ticks"):
        report[key] = data.get(key)
    seats = data.get("seats")
    if not isinstance(seats, list) or len(seats) != 4:
        missing.append("four seat summaries")
    else:
        for i, seat in enumerate(seats, 1):
            if not isinstance(seat, dict):
                issues[f"P{i}_summary"] = "invalid seat"
                continue
            fields = dict(seat=i, trials=0, echoes=0, moved=False, deaths=0, dead_ticks=0,
                          ownership_lost_ticks=0, last_hp=12)
            for key, value in fields.items():
                if key not in seat:
                    missing.append(f"P{i}.{key}")
                elif type(seat[key]) is not type(value) or seat[key] != value:
                    issues[f"P{i}.{key}"] = seat[key]
            for key in ("first_dead", "first_damage", "first_lost", "lost_control"):
                if key in seat:
                    issues[f"P{i}.{key}"] = seat[key]
    owners = data.get("generations")
    if (not isinstance(owners, list) or len(owners) != 4 or
            not all(type(v) is int and 0 < v <= 0xffffffff for v in owners) or len(set(owners)) != 4):
        issues["generations"] = "expected four distinct positive generations"
        return None
    return owners


def inspect_map(folder, name, data, ticks):
    report = dict(problems={}, missing=[], world_ticks=0)
    profile, token, owners = OPENINGS[name], None, None
    if isinstance(data, dict):
        owners = check_summary(data, ticks, profile, report)
    else:
        report["missing"].append("map result")
    for pattern in ("*.trace", "*.world.log"):
        try:
            path = one_file(folder/name, pattern)
            if pattern == "*.trace":
                token = trace_token(path, name, profile, ticks)
                report["scene_token"] = token
            else:
                inspect_world(path, profile, ticks, token, owners, report)
        except FileNotFoundError:
            report["missing"].append(pattern)
        except (ValueError, OSError) as exc:
            report["problems"][pattern] = str(exc)
    if report["world_ticks"] == ticks and isinstance(data, dict) and isinstance(data.get("seats"), list):
        for seat, raw in zip(data["seats"], report["seats"]):
            if isinstance(seat, dict):
                for key in ("start_z", "min_z", "last_z", "last_hp", "first_dead", "first_damage"):
                    if seat.get(key) != raw.get(key):
                        report["problems"][f"P{raw['seat']}_mismatch_{key}"] = raw.get(key)
    report["status"] = status(report)
    return report


def status(report):
    return "failed" if report["problems"] else "missing" if report["missing"] else "passed"


def audit(source):
    source = Path(source)
    path = source if source.name == "result.json" else source/"result.json"
    report = dict(problems={}, missing=[], maps={})
    try:
        batch = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_fields,
                           parse_constant=invalid_number)
        if not isinstance(batch, dict):
            raise ValueError("expected a batch object")
        ticks = batch.get("ticks")
        if type(ticks) is not int or not 600 <= ticks <= 3600:
            raise ValueError("expected 600..3600 requested ticks")
        if batch.get("idle") is not True or batch.get("scope") != IDLE_SCOPE:
            report["problems"]["mode"] = "expected raw --idle-trace batch"
        digest = batch.get("host_sha256")
        if not isinstance(digest, str) or not re.fullmatch("[0-9a-f]{64}", digest):
            report["problems"]["host_sha256"] = "invalid or absent host digest"
        if "error" in batch:
            report["problems"]["batch"] = batch["error"]
        report.update(ticks=ticks, host_sha256=digest)
        requested, results = batch.get("requested"), batch.get("results")
        if not isinstance(requested, list) or not isinstance(results, dict):
            raise ValueError("expected requested maps and results")
        for name in OPENINGS:
            case = inspect_map(path.parent, name, results.get(name), ticks)
            report["maps"][name] = case
            if requested.count(name) != 1:
                if name in results or name in requested:
                    report["problems"][name] = "inconsistent requested maps"
                else:
                    report["missing"].append(name)
            if case["problems"]:
                report["problems"][name] = "see map problems"
            if case["missing"] and name not in report["missing"]:
                report["missing"].append(name)
    except FileNotFoundError:
        report["missing"].append(str(path))
    except (ValueError, OSError) as exc:
        report["problems"]["result.json"] = str(exc)
    report["status"] = status(report)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("batch", type=Path, help="Idle matrix directory or its result.json")
    report = audit(parser.parse_args().batch)
    print(json.dumps(report, indent=2))
    return {"passed": 0, "failed": 1, "missing": 2}[report["status"]]


if __name__ == "__main__":
    sys.exit(main())
