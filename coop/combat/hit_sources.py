"""Audit scalar damage on one or more completed P2 combat captures.

Rhop_10 REBOUND shares the impact stream but is not a scalar OPERAND.
qa.razor_live and qa.razor_victory check its linked native evidence.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
import json
from pathlib import Path

from combat.kill_counter import read_counts


def _rebound_key(line, path):
    """Validate the native record, retaining only the frame to exclude."""
    row = line.split()
    if (len(row) != 13 or row[0] != b"REBOUND" or line != b" ".join(row) + b"\n"
            or any(not v.isdigit() or len(v) > 20 or v.startswith(b"0") for v in row[1:])):
        raise ValueError(f"Malformed REBOUND in {path}")
    read, actor, seat, lease, shot, bomb, written, turned, delivered, phase, before, after = map(int, row[1:])
    if not (actor == 20 and 1 <= seat <= 4 and max(lease, shot, bomb) < 2**64 and shot != bomb
            and written <= turned < delivered <= read < 2**32
            and turned - written <= 1 and read - delivered <= 1
            and phase in (2, 4, 13, 18, 19) and before == after + 2 <= 255):
        raise ValueError(f"Invalid REBOUND in {path}")
    return "Rhop_10", str(read), "20"


def audit(folder):
    """Keep ambiguous frames unclassified. Never infer a cause from timing alone."""
    events = defaultdict(lambda: defaultdict(list))
    rebounds = set()
    for pattern, kind, size in (("*impact.log", "IMPACT", 10), ("combat.log", "COMBAT", 11),
                                ("source.log", "SOURCE", 12), ("*kill.log", "KILL", 10)):
        for path in folder.glob(pattern):
            if kind == "KILL":
                read_counts(path)
            for line in path.read_bytes().splitlines(keepends=True):
                if kind == "IMPACT" and line.startswith(b"REBOUND"):
                    rebounds.add(_rebound_key(line, path))
                    continue
                if not line.endswith(b"\n"):
                    break
                row = line.decode("ascii").split()
                if len(row) != size or row[0] != kind:
                    raise ValueError(f"Malformed record in {path}")
                if kind == "IMPACT" and row[6] != "OPERAND":
                    continue
                events[tuple(row[1:4])][kind].append(row)

    for (level, frame, actor), rows in events.items():
        if (level, frame, actor) in rebounds or len(rows["COMBAT"]) != 1 or len(rows["IMPACT"]) != 1:
            continue
        combat, impact = rows["COMBAT"][0], rows["IMPACT"][0]
        life, before, after, damage, defeated, owner = map(int, combat[5:])
        if not (1 <= owner <= 4 and 0 <= after < before <= 255 and damage == before - after
                and defeated == int(after == 0) and life > 0 and impact[8:] == [str(owner), "1"]
                and 0 < int(impact[7]) <= 255):
            continue
        cause, lease, kill = None, None, None
        if rows["SOURCE"]:
            if len(rows["SOURCE"]) != 1:
                continue
            src = rows["SOURCE"][0]
            seat, lease, cause, priority, prior, current = map(int, src[6:])
            if not (src[4:6] == impact[4:6] and seat == owner and cause in (1, 2)
                    and 0 < lease < 2**64 and priority == int(impact[7])
                    and (prior, current) == (before, after)):
                continue
        if rows["KILL"]:
            if not defeated or len(rows["KILL"]) != 1:
                continue
            life_id, seat, ticket, kill = map(int, rows["KILL"][0][4:8])
            if (life_id, seat) != (life, owner) or (cause and (ticket, kill) != (lease, cause)):
                continue
        yield dict(map=level, frame=int(frame), actor=int(actor), family=combat[4], seat=owner,
                   before=before, after=after, source={1:"direct", 2:"generated"}.get(cause,"unknown"),
                   kill={1:"direct", 2:"generated"}.get(kill))


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path, nargs="+")
    parser.add_argument("--require", choices=("direct", "generated"))
    args = parser.parse_args()
    totals = defaultdict(Counter)
    for folder in dict.fromkeys(path.resolve() for path in args.captures):
        if not folder.is_dir():
            parser.error(f"Missing capture {folder}")
        for hit in audit(folder):
            group = totals["{map} {actor} {family} P{seat}".format(**hit)]
            group[hit["source"]] += 1
            if hit["kill"]:
                group[hit["kill"] + "_kills"] += 1
    print(json.dumps(totals, indent=2, sort_keys=True))
    return 0 if any(not args.require or counts[args.require] for counts in totals.values()) else 1


if __name__ == "__main__":
    raise SystemExit(main())
