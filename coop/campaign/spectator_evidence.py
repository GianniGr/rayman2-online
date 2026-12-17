"""Audit one spectator in the first native boss visit of a capture.

python -B -m campaign.spectator_evidence FOLDER --seat 4
Use --require-release to require END_BOSS, native release and same-life placement.
A diagnostic fight, phase change, wipe or actor removal never proves release.
"""
import argparse
import json
from pathlib import Path

from campaign.compile_events import parse_trace, require
from qa.enemy_sync import TEST_ENCOUNTERS


def frames(lines, stop):
    """Emit complete host frames. The boss probes start at world tick one."""
    expected, parts = 1, {}
    channels = {"LIFE", "EGATE", "SCENE", "OWNERS", "WORLD", "EXTRA", "STATE"}
    for line in lines:
        kind, stamp, *fields = line.split()
        if kind not in channels:
            continue
        tick = int(stamp)
        require(tick == expected and kind not in parts, "duplicate or missing host tick")
        parts[kind] = fields
        if kind != "WORLD":
            continue
        require(channels - {"EXTRA"} <= parts.keys(), "incomplete host frame")
        ids = tuple(map(int, parts["OWNERS"]))
        require(len(ids) == 4 and len(set(ids) - {0}) == sum(bool(uid) for uid in ids)
                and all(uid >= 0 for uid in ids), "invalid owners")
        active = sum(1 << i for i, uid in enumerate(ids) if uid)
        extra = parts.get("EXTRA", [0] * 11)
        require(len(extra) == 11 and int(extra[0]) == active & 12, "wrong extra seats")
        hp = tuple(map(int, [fields[0], fields[1], extra[4], extra[9]]))
        dead = int(parts["LIFE"][0])
        require(0 <= dead <= 15 and len(parts["STATE"]) >= 7, "invalid life or state")
        yield tick, ids, hp, dead, int(parts["SCENE"][0]), int(parts["EGATE"][0])
        if tick == stop:
            return
        expected, parts = tick + 1, {}
    require(not parts and not stop, "truncated host stream")


def encounter(visit, rules):
    """Match actual native transitions and tokens. Never infer them from HP."""
    level = visit["level"]
    require(level in TEST_ENCOUNTERS, "no known pursuit edge for this level")
    start = end = token = group = None
    phases = []
    approved = {tuple(row.lower().split()) for row in rules.splitlines() if row and row[0] != "#"}
    for line, tick, key in visit["rows"]:
        observed = " ".join(map(str, key[1:]))
        event, g, serial = visit["applied"].get(line, (None, None, None))
        if not start and observed == TEST_ENCOUNTERS[level][0]:
            require(event == "BOSS", "missing lock on first pursuit")
        if event not in {"BOSS", "PHASE", "END_BOSS"}:
            continue
        if event == "BOSS":
            require(start is None and observed == TEST_ENCOUNTERS[level][0], "wrong pursuit")
            start, group, token = tick, g, serial
        else:
            require(start and tick > start and not end and (g, serial) == (group, token),
                    "orphan or changed encounter token")
            if event == "PHASE":
                phases.append(tick)
            else:
                end = tick
        # The temporary diagnostic rule can lock a visit but has no release.
        if group == 9001:
            require(event == "BOSS", "diagnostic lock cannot prove a phase or release")
        else:
            signature = tuple(f"{level} {observed} {event} {g}".lower().split())
            require(signature in approved, "unreviewed encounter transition")
    require(start, "no boss activation")
    return start, phases, end, group, token


def audit(trace, life, world, seat, rules):
    require(1 <= seat <= 4, "invalid spectator seat")
    visits = parse_trace(trace)
    require(len(visits) == 1 and trace.startswith(b"VISIT 1 "), "expected a fresh first visit")
    visit = visits[0]
    start, phases, end, group, token = encounter(visit, rules)
    release = next((r for r in visit["releases"]
                    if (r["group"], r["token"]) == (group, token)), None)
    released = release and release["frame"]
    boundary = visit["boundary"] or {}
    deaths, placements = set(), {}
    index, bit = seat - 1, 1 << (seat - 1)
    for line in life:
        p = line.split()
        if p[:1] == ["DEATH"] and int(p[2]) == bit:
            deaths.add(int(p[1]))
        if p[:1] == ["LIFE"] and len(p) == 7 and p[6] == "2":
            require(int(p[1]) not in placements, "duplicate native return")
            placements[int(p[1])] = tuple(map(int, p[2:6]))
    first = owner = returned = origin = fighters = None
    interrupted = False
    last = 0
    for tick, ids, hp, dead, scene, gate in frames(world, boundary.get("tick")):
        interrupted |= bool(gate)
        if tick < start:
            continue
        last = tick
        if tick == start:
            origin = ids[index]
            fighters = ids
        if tick == released:
            eligible = sum(1 << i for i, uid in enumerate(ids)
                           if uid and uid == fighters[i] and hp[i] > 0 and not dead & (1 << i))
            require(not scene and not gate and not release["fighters"] & ~eligible,
                    "release without an available original fighter")
        if not first:
            if not ids[index]:
                require(not origin, "fighter left before death")
                continue
            if origin:
                require(ids[index] == origin, "fighter replaced before death")
                if not dead & bit:
                    continue
                require(tick - 1 in deaths and tick > start, "no native fighter death")
            require(dead & bit and (not released or tick <= released), "missing spectator lock")
            first, owner = tick, ids[index]
        require(ids[index] == owner, "spectator identity changed")
        if dead & bit:
            require(not returned and hp[index] == 0, "spectator gained HP or died again")
            continue
        if not returned:
            require(released and tick > released and not scene and not gate, "early spectator release")
            row = placements.get(tick)
            living = sum(1 << i for i, uid in enumerate(ids)
                         if i != index and uid and hp[i] > 0 and not dead & (1 << i))
            require(row and row[0] == dead and row[2] & row[3] & living,
                    "no same-tick supported return beside a survivor")
            returned = tick
        require(hp[index] > 0, "missing post-release health")
    require(first and last >= max([start, end or 0, released or 0] + phases),
            "missing spectator evidence")
    wiped = boundary.get("event") == "WIPE"
    verified = bool(returned and not wiped and not interrupted and last - returned >= 29)
    return dict(level=visit["level"], seat=seat, group=group, token=token,
                activation=start, phases=phases, terminal=end, release_tick=released,
                observed_through=last,
                cause="death" if origin else "late_join", spectator_from=first,
                placement=returned, wiped=wiped, interrupted=interrupted, verified_release=verified)


def inspect(folder, seat):
    traces = sorted(folder.glob("*.trace"))
    worlds = list(folder.glob("*.world.log"))
    require(traces and len(worlds) == 1, "missing trace or ambiguous world recording")
    rules = Path(__file__).with_name("reviewed.rules").read_text(encoding="ascii")
    with traces[0].with_suffix(".life.log").open() as life, worlds[0].open() as world:
        return audit(traces[0].read_bytes(), life, world, seat, rules)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--seat", type=int, choices=range(1, 5), required=True)
    cli.add_argument("--require-release", action="store_true")
    args = cli.parse_args()
    try:
        result = inspect(args.folder, args.seat)
    except (OSError, ValueError, IndexError) as error:
        cli.error(str(error))
    print(json.dumps(result, indent=2))
    if args.require_release and not result["verified_release"]:
        raise SystemExit("No verified in-visit spectator release")
