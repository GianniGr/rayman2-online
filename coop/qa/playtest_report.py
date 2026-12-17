"""Summarize one interactive guest's camera.log and apply.log offline."""
import argparse
from collections import Counter
import json
from pathlib import Path
import sys

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from net.protocol import frame_key


MODES = ("wait", "local", "follow", "scene", "wipe")


def _records(path, kind, size):
    if not path.exists():
        return
    with path.open("rb") as stream:
        for number, line in enumerate(stream, 1):
            fields = line.split()
            if (not line.endswith(b"\n") or len(fields) != size+1 or fields[0] != kind
                    or any(v != b"-1" and (not v.isdigit() or len(v) > 10 or int(v) > 0xffffffff)
                           for v in fields[1:])):
                raise ValueError(f"Malformed {kind.decode()} record at line {number}")
            yield number, tuple(map(int, fields[1:]))


def _host(world):
    """Keep only HP for complete host pairs. EXTRA seats require active metadata."""
    health = {}
    state = extra_tick = owners_tick = previous = 0
    with world.open("rb") as stream:
        for number, line in enumerate(stream, 1):
            if not line.startswith((b"STATE ", b"WORLD ", b"EXTRA ", b"OWNERS ")):
                continue
            key = frame_key(line)
            if not key:
                raise ValueError(f"Malformed host record at line {number}")
            kind, tick = key
            if kind == b"STATE":
                if state or tick <= previous:
                    raise ValueError(f"Unexpected host STATE at line {number}")
                state = tick
            elif kind == b"EXTRA":
                fields = line.split()
                extra_tick = tick
                extra = [int(fields[i]) if int(fields[2]) & bit and int(fields[i+1]) else -1
                         for i, bit in ((6, 4), (11, 8))]
            elif kind == b"OWNERS":
                owners_tick = tick
                owners = tuple(map(int, line.split()[2:]))
            else:
                if state != tick:
                    raise ValueError(f"Unpaired host WORLD at line {number}")
                hp = list(map(int, line.split(maxsplit=4)[2:4]))
                hp.extend(extra if extra_tick == tick else (-1, -1))
                if owners_tick == tick:
                    hp = [value if owner else -1 for value, owner in zip(hp, owners)]
                health[tick] = hp
                previous, state = tick, 0
    if state or not health:
        raise ValueError("Expected complete host STATE and WORLD pairs")
    return health


def _tick(run, tick):
    previous = run.get("last_tick")
    run.setdefault("first_tick", tick)
    run["last_tick"] = tick
    gap = max(0, tick-previous-1) if previous is not None else 0
    run["distinct_ticks"] = run.get("distinct_ticks", 0) + int(previous != tick)
    run["repeat_rows"] = run.get("repeat_rows", 0) + int(previous == tick)
    run["unobserved_ticks"] = run.get("unobserved_ticks", 0) + gap
    run["largest_gap"] = max(run.get("largest_gap", 0), gap)


def _camera(folder, host):
    epochs = []
    for number, values in _records(folder / "camera.log", b"CAMERA", 8):
        epoch, tick, seat, roster, dead, placed, mode, target = values
        if (min(epoch, tick) < 1 or not 1 <= seat <= 4 or not 0 <= target <= 4
                or not 0 <= mode < len(MODES) or not 0 <= (roster | dead | placed) <= 15):
            raise ValueError(f"Invalid CAMERA fields at line {number}")
        if not epochs or epochs[-1]["motion_epoch"] != epoch:
            epochs.append(dict(motion_epoch=epoch, seat=seat, mode_rows=Counter(),
                               follow_rows=Counter(), invalid_targets=0))
        item = epochs[-1]
        if seat != item["seat"] or tick < item.get("last_tick", 0):
            raise ValueError(f"Seat or tick changed unexpectedly within an epoch at line {number}")
        if host is not None and tick != item.get("last_tick"):
            item["ticks_in_host"] = item.get("ticks_in_host", 0) + int(tick in host)
        _tick(item, tick)
        item["mode_rows"][MODES[mode]] += 1
        live = roster & placed & ~dead
        eligible = target and live & (1 << (target-1))
        if mode == 1:
            valid = eligible and target == seat
        elif mode == 2:
            valid = eligible and target != seat and dead & (1 << (seat-1))
            if valid:
                item["follow_rows"][f"P{target}"] += 1
        else:
            valid = target == 0
        item["invalid_targets"] += int(not valid)
    return epochs


def _health(stats, hp, expected):
    stats["last"] = hp if hp >= 0 else None
    if hp < 0:
        stats["unavailable"] = stats.get("unavailable", 0) + 1
    else:
        stats["min"] = min(stats.get("min", hp), hp)
        stats["max"] = max(stats.get("max", hp), hp)
    if expected is not None:
        comparable = hp >= 0 and expected >= 0
        stats["compared_rows"] = stats.get("compared_rows", 0) + int(comparable)
        stats["different_rows"] = stats.get("different_rows", 0) + int(comparable and hp != expected)


def _apply(folder, host):
    runs = []
    for number, values in _records(folder / "apply.log", b"APPLY", 9):
        tick, seat, local, other, count, mapped, placed, changed, removed = values
        if (tick < 1 or not 1 <= seat <= 4 or max(local, other) > 255 or not 0 <= count <= 192
                or min(mapped, placed, changed, removed) < 0 or placed+removed > mapped):
            raise ValueError(f"Invalid APPLY fields at line {number}")
        # APPLY has no epoch. Its second actor is P1 on P2's client and
        # P2 on every other client, including P3 and P4.
        if not runs or seat != runs[-1]["seat"] or tick < runs[-1]["last_tick"]:
            runs.append(dict(seat=seat, other_seat=1 if seat == 2 else 2,
                             local_hp={}, other_hp={}, rows_with_entity_placements=0))
        item = runs[-1]
        expected = [None]*4
        if host is not None:
            if tick != item.get("last_tick"):
                item["ticks_in_host"] = item.get("ticks_in_host", 0) + int(tick in host)
            expected = host.get(tick, [-1]*4)
        _tick(item, tick)
        item["rows_with_entity_placements"] += int(placed > 0)
        _health(item["local_hp"], local, expected[seat-1])
        _health(item["other_hp"], other, expected[item["other_seat"]-1])
    return runs


def report(folder, world=None):
    host = _host(world) if world is not None else None
    camera = _camera(folder, host)
    applied = _apply(folder, host)
    if not camera and not applied:
        raise ValueError("No camera or application records in this guest directory")
    notes = ["Motion epochs may change on map, roster or connection resets. Map names are unavailable.",
             "APPLY has no epoch. A new run starts on a seat change or a backwards tick.",
             "Gaps are unobserved ticks. These logs alone cannot establish packet loss or campaign completion."]
    if not camera or not applied:
        notes.append("Missing or empty " + ("camera.log" if not camera else "apply.log"))
    if host is not None:
        notes.append("Host comparisons use tick and seat only. Supply the same session's world log.")
        if not any(item["ticks_in_host"] for item in camera + applied):
            notes.append("No guest ticks overlap the supplied host log.")
    return dict(camera_epochs=camera, apply_runs=applied, notes=notes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("guest", type=Path, help="One guest directory printed by play.py --trace-dir")
    parser.add_argument("--world", type=Path, help="Matching host session .world.log")
    args = parser.parse_args()
    try:
        print(json.dumps(report(args.guest, args.world), indent=2))
    except OSError:
        parser.error("Cannot read the requested playtest logs")
    except ValueError as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
