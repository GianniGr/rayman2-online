"""Read one host process's append-only OSO_KILL_LOG. No gameplay mutations."""
from argparse import ArgumentParser
from pathlib import Path


def read_counts(path):
    """Return {(seat, lease): cumulative kills}. Ignore a partial final write."""
    totals = {}
    seen = {}
    try:
        log = Path(path).open("rb")
    except FileNotFoundError:
        return totals
    with log:
        for index, line in enumerate(log, 1):
            if not line.endswith(b"\n"):
                break
            parts = line.split()
            if (len(parts) != 10 or parts[0] != b"KILL"
                    or any(not v.isdigit() or len(v) > 20 for v in parts[2:])):
                raise ValueError("Malformed native kill record at line %d" % index)
            frame, actor, life, seat, lease, cause, seq, total = map(int, parts[2:])
            if not (0 <= frame < 2**32 and 0 < actor < 2**31 and 0 < life < 2**32
                    and 1 <= seat <= 4 and 0 < lease < 2**64 and cause in (1, 2)
                    and 0 < total <= seq < 2**64):
                raise ValueError("Invalid native kill record at line %d" % index)
            if seq in seen and seen[seq] != parts:
                raise ValueError("Conflicting native kill sequence %d" % seq)
            seen[seq] = parts
            key = seat, lease
            # Replays and reordered writes cannot increase cumulative totals.
            totals[key] = max(totals.get(key, 0), total)
    return totals


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("log", type=Path)
    for (seat, lease), count in sorted(read_counts(cli.parse_args().log).items()):
        print("seat=%d lease=%d defeats=%d" % (seat, lease, count))
