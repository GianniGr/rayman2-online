"""Verify archived two-player story receipts without launching the game.

python -B -m qa.story_receipt buildlogs/evidence/private-EXAMPLE
Use --checkpoint to demand a confirmed primary restore. A level visit can
restart at tick 1 with no position checkpoint. APPLY records establish both
guests received live HP snapshots after the restart. They do not prove
collectible credit, exact positions or a transferred World array. Use
qa.pickup_recovery for the archived Water_10 pickup and ledger comparison.
"""
import argparse
import json
from pathlib import Path
import re

from qa.playtest_report import _records


def receipt(root, checkpoint=False):
    fresh = (root / "fresh/host.txt").read_text()
    resumed = (root / "resume/host.txt").read_text()
    builds = re.findall(r"^Build (\S+)$", fresh, re.M)
    if len(builds) != 1 or builds != re.findall(r"^Build (\S+)$", resumed, re.M):
        raise ValueError("Mismatched or missing build")
    if ("CAMPAIGN 1 Jail_10 1\n" not in fresh or "Changing level Jail_10 -> Jail_20\n" not in fresh
            or not re.search(r"^CAMPAIGN 2 Jail_20 [1-9]\d*$", fresh, re.M)
            or "Online campaign Jail_20 visit 2 save " not in resumed):
        raise ValueError("Missing story transfer or restart")
    requested = re.findall(r"^Resuming host checkpoint Jail_20 (\d+)$", resumed, re.M)
    ack = re.findall(r"^Checkpoint Jail_20 (.*)$", resumed, re.M)
    if requested or ack or checkpoint:
        if len(requested) != 1 or int(requested[0]) < 1 or ack != ["restored"]:
            raise ValueError("Missing primary checkpoint confirmation")
    base = int(requested[0]) if requested else 0
    if re.findall(r"^CAMPAIGN 2 Jail_20 (\d+)$", resumed, re.M) != [str(base + 1)]:
        raise ValueError("Invalid first host pair")
    shared = guest_hp(root / "resume", base + 1)
    return dict(build=builds[0], checkpoint=base or None, first=min(shared),
                last=max(shared), shared_hp_ticks=len(shared))


def guest_hp(folder, first, *, allow_earlier=False):
    """Compare both seats by host tick, regardless of which client joined first."""
    seats = {}
    for guest in ("1", "2"):
        observed = {}
        slot = None
        for _, row in _records(folder / guest / "apply.log", b"APPLY", 9):
            tick, seat, local, other = row[:4]
            if tick < first and allow_earlier:
                continue
            if tick < first or seat not in (1, 2) or slot not in (None, seat):
                raise ValueError("Stale tick or changing seat")
            slot = seat
            if 0 < min(local, other) <= max(local, other) <= 255:
                hp = (local, other) if seat == 1 else (other, local)
                if observed.setdefault(tick, hp) != hp:
                    raise ValueError("Conflicting repeated snapshot")
        if not observed or slot in seats:
            raise ValueError("Missing guest snapshots or duplicate seat")
        seats[slot] = observed
    shared = seats[1].keys() & seats[2].keys()
    if len(shared) < 200 or any(seats[1][t] != seats[2][t] for t in shared):
        raise ValueError("Insufficient or divergent guest HP snapshots")
    return shared


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("--checkpoint", action="store_true")
    args = cli.parse_args()
    print(json.dumps(receipt(args.source, args.checkpoint)))
