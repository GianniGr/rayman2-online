"""Compare host WORLD positions with post-placement OSO_ENEMY_LOG readbacks.

Use one capture per run. A repeated render can yield several ENEMY rows
for one tick and entity. Validate every row, count each observation once.
"""
import argparse
from collections import defaultdict
import hashlib
import importlib.util
import json
import math
from pathlib import Path


# Load the kit's protocol by path so direct CLI use and unittest discovery
# agree, even when the working directory is outside this kit.
_spec = importlib.util.spec_from_file_location(
    "_enemy_wire", Path(__file__).resolve().parents[1] / "net" / "protocol.py")
_wire = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_wire)

# The reference is the transmitted decimal value. A client parses it as
# float32 and logs nine significant digits. Allow a few float32 rounding
# steps at large coordinates and a small absolute error near the origin.
ABS_TOL = 1e-4
REL_TOL = 2e-7


def _readback(raw, source):
    fields = raw.split()
    if (len(raw) > _wire.MAX_LINE or not raw.endswith(b"\n") or
            len(fields) not in (8, 10) or fields[0] != b"ENEMY"):
        raise ValueError(f"{source}: malformed ENEMY line")
    _, tick, uid, family, model, *xyz = fields[:8]
    hp = fields[8:]
    if any(not v.isdigit() or len(v) > 3 or int(v) > 255 for v in hp):
        raise ValueError(f"{source}: invalid enemy health")
    if not (tick.isdigit() and len(tick) <= 10 and 1 <= int(tick) <= 0xffffffff
            and uid.isdigit() and len(uid) <= 7 and 1 <= int(uid) <= 1000000
            and _wire.NAME.fullmatch(family) and _wire.NAME.fullmatch(model)):
        raise ValueError(f"{source}: invalid tick or enemy identity")
    try:
        valid = _wire.coordinates(xyz, 1e6)
    except ValueError:
        valid = False
    if not valid:
        raise ValueError(f"{source}: invalid enemy coordinates")
    return (int(tick), int(uid)), (family, model), tuple(map(float, xyz)), tuple(map(int, hp))


def check_enemy_sync(world_path, client_paths):
    """Return JSON-safe counts. Raise ValueError for invalid or divergent data.

    The host file may interleave other frame types. Client files are dedicated
    ENEMY logs. Empty client logs are valid when no known enemy was placed.
    A missing file is a capture failure and propagates as FileNotFoundError.
    """
    world = Path(world_path)
    paths = [Path(p) for p in client_paths]
    if not paths or len({p.resolve() for p in paths}) != len(paths):
        raise ValueError("supply a distinct ENEMY log for each client")
    pending = defaultdict(list)
    clients, common = [], None
    for path in paths:
        keys, rows, health_rows = set(), 0, 0
        with path.open("rb") as file:
            for line, raw in enumerate(file, 1):
                if not raw.strip():
                    continue
                source = f"{path}:{line}"
                key, identity, point, hp = _readback(raw, source)
                pending[key].append((source, identity, point, hp))
                health_rows += bool(hp)
                keys.add(key)
                rows += 1
        clients.append(dict(path=str(path), rows=rows, samples=len(keys), health_rows=health_rows,
                            duplicates=rows-len(keys), ticks=len({k[0] for k in keys})))
        if common is None:
            common = keys
        else:
            common.intersection_update(keys)

    if len(paths) < 2:
        common.clear()  # A single client cannot establish cross-client overlap.
    by_actor, tier_origins = {}, {}
    unique = len(pending)
    ticks = {}
    duplicates = entities = truncated = 0
    worst = 0.0
    with world.open("rb") as file:
        for line, raw in enumerate(file, 1):
            if raw.split(None, 1)[:1] != [b"WORLD"]:
                continue
            frame = _wire.frame_key(raw)
            if frame is None or frame[0] != b"WORLD":
                raise ValueError(f"{world}:{line}: invalid WORLD frame")
            tick = frame[1]
            digest = hashlib.sha256(raw.rstrip(b"\r\n")).digest()
            if tick in ticks:
                if ticks[tick] != digest:
                    raise ValueError(f"{world}:{line}: conflicting WORLD tick {tick}")
                duplicates += 1
                continue
            ticks[tick] = digest
            fields = raw.split()
            truncated += int(fields[5])
            entities += len(fields) - 6
            for entry in fields[6:]:
                values = entry.split(b",")
                uid = int(values[0])
                samples = pending.pop((tick, uid), None)
                if not samples:
                    continue
                identity = tuple(values[1:3])
                target = tuple(map(float, values[6:9]))  # optional detail follows z
                if (tick, uid) in common:
                    actor = by_actor.setdefault((uid, identity), dict(
                        id=uid, family=identity[0].decode("ascii"), model=identity[1].decode("ascii"),
                        first_tick=tick, last_tick=tick, common_ticks=0, origin=target, max_distance=0.0))
                    actor["common_ticks"] += 1
                    actor["last_tick"] = tick
                    actor["max_distance"] = max(actor["max_distance"], math.dist(actor["origin"], target))
                health = tuple(map(int, values[4:6]))
                if (tick, uid) in common and all(sample[3] for sample in samples):
                    actor["health_ticks"] = actor.get("health_ticks", 0) + 1
                    tiers = actor.setdefault("health_tiers", {})
                    tier = "%d/%d" % health
                    tiers[tier] = tiers.get(tier, 0) + 1
                    # A moving intro cannot prove that the initialized
                    # combat actor kept moving on every peer.
                    first = tier_origins.setdefault((uid, identity, tier), target)
                    distances = actor.setdefault("tier_distance", {})
                    distances[tier] = max(distances.get(tier, 0.0), math.dist(first, target))
                for source, actual_id, point, actual_hp in samples:
                    context = f"{source}: tick {tick}, enemy {uid}"
                    if actual_id != identity:
                        raise ValueError(f"{context}: family/model mismatch "
                                         f"{actual_id!r} vs WORLD {identity!r}")
                    if actual_hp and actual_hp != health:
                        raise ValueError(f"{context}: HP mismatch {actual_hp} vs WORLD {health}")
                    for axis, got, want in zip("xyz", point, target):
                        worst = max(worst, abs(got - want))
                        if not math.isclose(got, want, abs_tol=ABS_TOL, rel_tol=REL_TOL):
                            raise ValueError(f"{context}: {axis} mismatch "
                                             f"{got:.9g} vs WORLD {want:.9g}")
    if pending:
        (tick, uid), samples = next(iter(pending.items()))
        missing = "enemy absent from WORLD" if tick in ticks else "missing WORLD tick"
        raise ValueError(f"{samples[0][0]}: {missing} {tick}, enemy {uid} "
                         f"({len(pending)} unmatched samples)")

    status = "matched" if common else ("no_common_samples" if unique else "no_evidence")
    return dict(status=status, clients=clients, world_ticks=len(ticks),
                common_actors=list(by_actor.values()),
                duplicate_world_ticks=duplicates, truncated_world_ticks=truncated,
                world_entities=entities, unique_samples=unique,
                matched_samples=sum(c["samples"] for c in clients),
                checked_rows=sum(c["rows"] for c in clients),
                common_samples=len(common), common_ticks=len({k[0] for k in common}),
                max_abs_error=worst if unique else None,
                abs_tol=ABS_TOL, rel_tol=REL_TOL)


def target_choice(line):
    """Validate the native nearest-living rule, including ties and missing seats."""
    fields = line.split()
    if len(fields) == 13:
        reads, mode, main_reads = map(int, fields[-3:])
        if (mode not in (0, 1, 2, 3) or not 0 <= main_reads <= reads or
                (mode == 2 and main_reads) or (mode == 0) != (fields[5] == "0")):
            raise ValueError(f"Invalid targeting scope {line}")
        fields = fields[:-2]
    if len(fields) not in (9, 11) or fields[0] != "TARGET":
        raise ValueError(f"Malformed target record {line}")
    _, level, frame, uid, family, slot, *data = fields
    frame, uid, slot, reads = map(int, (frame, uid, slot, data[-1]))
    distances = tuple(map(float, data[:-1]))
    if (frame < 0 or uid <= 0 or reads < 0 or (not slot and reads)
            or not all(d == -1 or 0 <= d <= 1e14 for d in distances)):
        raise ValueError(f"Invalid target data {line}")
    expected = min(((d, i) for i, d in enumerate(distances, 1) if d >= 0),
                   default=(0, 0))[1]
    if slot != expected:
        raise ValueError(f"Expected target {expected}, got {line}")
    return level, frame, uid, family, slot, distances, reads


def check_target_log(path, players):
    totals = dict(choices=0, full_roster=0, lookups=0, changes=0)
    previous = {}
    with Path(path).open(encoding="ascii") as file:
        for line in file:
            level, _, uid, _, slot, distances, reads = target_choice(line)
            if len(distances) < players or any(d >= 0 for d in distances[players:]):
                raise ValueError(f"Unexpected seat coverage {line}")
            totals["choices"] += 1
            totals["full_roster"] += all(d >= 0 for d in distances[:players])
            totals["lookups"] += reads
            key = level, uid
            if reads:
                totals["changes"] += key in previous and previous[key] != slot
                previous[key] = slot
    if not totals["full_roster"]:
        raise ValueError(f"No {players}-player targeting evidence in {path}")
    return totals


# QA only. Select the first pursuit after the opening and arena landing.
# These can repeat inside a fight, so none of them is a terminal signal.
TEST_ENCOUNTERS = {
    "Helic_30": ("14 11 13 0 1 2", 660),
    "Rhop_10": ("20 16 19 0 17 2", 5050),
}


def guardian_rules(root, folder, level="Helic_30"):
    """Write a private test lock, never modifying the reviewed rules."""
    rules = (root/"campaign"/"reviewed.rules").read_text(encoding="ascii")
    edge = level + " " + TEST_ENCOUNTERS[level][0] + " "
    existing = [row for row in rules.splitlines() if row.startswith(edge)]
    if not existing:
        rules = rules.rstrip()+"\n"+edge+"BOSS 9001\n"
    elif len(existing) != 1 or not existing[0].startswith(edge+"BOSS "):
        raise ValueError("The reviewed activation edge has a different purpose")
    path = folder/"guardian-test-only.rules"
    path.write_text(rules,encoding="ascii")
    print("DIAGNOSTIC encounter lock ends at test shutdown only",flush=True)
    return path


def guardian_targets(path, test_lock):
    """Distinguish spatial queries from direct reads of the scoped MainActor."""
    result = dict(lookups=0, locked=0, main_reads=0)
    for line in Path(path).read_text(encoding="ascii").splitlines():
        level, _, uid, family, _, _, reads = target_choice(line)
        if (level, uid, family) != ("Helic_30", 14, "garde_tfeu"):
            continue
        result["lookups"] += reads
        parts = line.split()
        if len(parts)==13 and parts[-2]=="3":
            result["locked"] += reads
            result["main_reads"] += int(parts[-1])
    if not result["lookups"] or (test_lock and not result["main_reads"]):
        raise ValueError(f"No qualifying guardian targeting reads in {path}")
    return result


def require_boss(audit, players, level):
    """Match the exact scripted boss. No phase or defeat inference."""
    expected = {"Morb_20": (16, "Clark", "SUN_Clarky"),
                "Helic_30": (14, "garde_tfeu", "STN_fayagwod"),
                "Rhop_10": (20, "Rhop", "SUN_Rhop_MK1")}.get(level)
    if not expected or players not in (2, 4) or len(audit["clients"]) != players:
        raise ValueError(f"Need both or all four client logs for a reviewed boss on {level}")
    actor = next((a for a in audit["common_actors"] if
                  (a["id"], a["family"], a["model"]) == expected), None)
    hp = (12 if level=="Rhop_10" else 15) * (players + 1)
    if not actor or actor.get("health_tiers", {}).get(f"{hp}/{hp}", 0) < 20:
        raise ValueError(f"Need 20 common {level} ticks at {hp}/{hp} for {expected}")
    if level=="Helic_30" and (actor["max_distance"]<=.01 or not actor["health_tiers"].get("0/0")):
        raise ValueError("Need shared guardian movement and the initial 0/0 interval")
    if level=="Rhop_10" and actor.get("tier_distance",{}).get(f"{hp}/{hp}",0)<=.01:
        raise ValueError("Need shared movement after the Rhop movie")
    return actor


def require_water_enemies(audit, players):
    """Idle Water_10. Each exact enemy must sustain the expected full-party tier."""
    if players not in (2, 4) or len(audit["clients"]) != players:
        raise ValueError("Need both or all four client logs for Water_10")
    for uid, family, model, base in ((86, "crab", "MIC_Krab", 3),
                                     (89, "crab", "MIC_Krab", 3),
                                     (24, "pirate_sbire", "FRH_sbire_gnak", 6)):
        actor = next((a for a in audit["common_actors"] if
                      (a["id"], a["family"], a["model"]) == (uid, family, model)), None)
        if not actor or actor["common_ticks"] < 20:
            raise ValueError(f"Need 20 common Water_10 ticks for {model} {uid}")
        if family == "crab" and actor["max_distance"] <= .01:
            raise ValueError(f"No shared movement for Water_10 crab {uid}")
        hp = (base * (players+1) + 1) // 2
        if actor.get("health_tiers", {}).get(f"{hp}/{hp}", 0) < 20:
            raise ValueError(f"Need 20 common Water_10 ticks at {hp}/{hp} for {model} {uid}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("world", type=Path)
    parser.add_argument("clients", nargs="+", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(check_enemy_sync(args.world, args.clients), indent=2))
    except (OSError, ValueError) as error:
        parser.error(str(error))
