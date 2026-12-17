"""Verify native guest-facing axes against the paired host position and HP."""
import argparse
from collections import defaultdict
import json
import math
from pathlib import Path

from qa.enemy_sync import _readback, _wire, check_enemy_sync


def axes(values):
    pair = tuple(map(int, values))
    if len(pair) != 6 or max(map(abs, pair)) > 32767:
        raise ValueError("Malformed rotation")
    x, y = pair[:3], pair[3:]
    if (abs(math.hypot(*x)-32767) > 2 or abs(math.hypot(*y)-32767) > 2
            or abs(sum(a*b for a, b in zip(x, y))) > 65534):
        raise ValueError("Invalid rotation axes")
    return pair


def check_facing(world, guests):
    """Each guest supplies its own ENEMY and FACING logs for one map visit."""
    if not 2 <= len(guests) <= 4 or len({Path(p).resolve() for pair in guests for p in pair}) != 2*len(guests):
        raise ValueError("Need separate enemy and facing logs for each guest")
    check_enemy_sync(world, [p for p, _ in guests])
    expected, pending = {}, {}
    with Path(world).open("rb") as stream:
        for raw in stream:
            if raw.startswith(b"PLATFORM "):
                if pending or not _wire.frame_key(raw):
                    raise ValueError("Unpaired or invalid companion")
                _, t, _, *rows = raw.split()
                for row in rows:
                    uid, *values = row.split(b",")
                    if len(values) == 6:
                        pending[int(t), int(uid)] = axes(values)
            elif pending and raw.startswith(b"WORLD "):
                _, t, _, _, _, _, *rows = raw.split()
                for row in rows:
                    uid, family, model, flags, hp, maximum, *_ = row.split(b",")
                    key = int(t), int(uid)
                    if key not in pending:
                        continue
                    basis = pending.pop(key)
                    if int(flags) & 21 == 4 and 0 < int(hp) <= int(maximum):
                        expected[key + (family, model)] = basis
                if pending:
                    raise ValueError("Companion omitted from matching WORLD")
    if pending:
        raise ValueError("Missing WORLD")
    shared = set(expected)
    for enemy, facing in guests:
        observed, matched = set(), set()
        with Path(enemy).open("rb") as stream:
            for record in stream:
                key, identity, _, hp = _readback(record, enemy)
                if hp:
                    observed.add(key + identity)
        with Path(facing).open("rb") as stream:
            for record in stream:
                fields = record.split()
                if len(fields) != 11 or fields[0] != b"FACING" or not record.endswith(b"\n"):
                    raise ValueError("Malformed FACING")
                key = (int(fields[1]), int(fields[2]), fields[3], fields[4])
                if key not in expected or key not in observed:
                    raise ValueError("No matching host and guest enemy pose")
                if any(abs(a-b)>3 for a, b in zip(expected[key], axes(fields[5:]))):
                    raise ValueError("Guest facing diverged")
                matched.add(key)
        shared &= matched
    actors = defaultdict(list)
    for key in sorted(shared):
        actors[key[1:]].append(expected[key])
    result = []
    for (uid, family, model), rows in actors.items():
        change = max(max(col)-min(col) for col in zip(*rows))
        if len(rows) >= 20 and change > 300:
            result.append(dict(id=uid, family=family.decode(), model=model.decode(),
                               ticks=len(rows), axis_change=change))
    if not result:
        raise ValueError("Need 20 common ticks of a turning enemy")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("world", type=Path)
    parser.add_argument("--guest", nargs=2, action="append", required=True, metavar=("ENEMY","FACING"))
    args = parser.parse_args()
    print(json.dumps(check_facing(args.world, args.guest), indent=2))
