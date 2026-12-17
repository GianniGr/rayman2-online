"""Read-only, same-host QPC timing for original-lease four-seat captures.

python -B -m qa.relay_timing buildlogs/evidence/ski-loss-q_wf8y3r
"""
import argparse
from collections import Counter
import json
from pathlib import Path
from typing import NamedTuple

from net.protocol import MAX_SEQ, frame_key


class Receive(NamedTuple):
    ns: int
    mask: int
    source: int


def _host(folder, excluded):
    paths = list(folder.glob("*.world.log"))
    if len(paths) != 1:
        raise ValueError(f"{folder}: expected one *.world.log")
    host = {}
    with paths[0].open("rb") as stream:
        for line in stream:
            if not line.startswith((b"OWNERS ", b"SAMPLES ", b"KEYS ")):
                continue
            key = frame_key(line)
            if not key:
                excluded["malformed_host"] += 1
            elif key in host:
                excluded["ambiguous_host"] += 1
                host[key] = ()
            else:
                host[key] = tuple(map(int, line.split()[2:]))
    owners = host.get((b"OWNERS", 1), ())
    if len(set(owners)) != 4 or 0 in owners:
        raise ValueError(f"{folder}: missing initial four-seat ownership")
    return host, owners


def _rows(path, kinds, excluded):
    """Audit journals are unsigned decimal ASCII, with one status field."""
    with path.open("rb") as stream:
        for line in stream:
            fields = line.rstrip(b"\r\n").split(b" ")
            kind = fields[0]
            if kind not in kinds or len(fields) != (3 if kind == b"FRAME" else 9):
                excluded["unknown_or_malformed"] += 1
                continue
            status = None if kind == b"FRAME" else fields.pop(7 if kind == b"POLL" else 8)
            if (not line.endswith(b"\n") or
                    any(not v.isdigit() or len(v) > 20 for v in fields[1:])):
                excluded["malformed"] += 1
                continue
            ns, *data = map(int, fields[1:])
            if not 0 < ns < 2**64 or max(data) > 0xffffffff:
                excluded["invalid_clock_or_field"] += 1
                continue
            yield kind, ns, data, status


def _native(folder, owners, events, excluded):
    clocks, polls, pending = {}, {}, []
    previous = tick = 0
    for kind, ns, data, status in _rows(folder/"native.input.log", (b"POLL", b"FRAME"), excluded):
        if ns < previous:
            excluded["native_skew"] += 1
            pending.clear()
            continue
        previous = ns
        if kind == b"FRAME":
            # A missing boundary makes attribution to the following frame unsafe.
            if data[0] == tick+1:
                final = {seat: (key, mask) for seat, key, _, mask in pending}
                for seat, key, at, mask in pending:
                    if key is not None and at is not None:
                        polls.setdefault(key, (at, data[0], mask, (key, mask) == final[seat]))
            else:
                excluded["frame_gap"] += 1
            if data[0] > tick:
                tick = data[0]
                clocks[tick] = ns
            pending.clear()
            continue
        seat, seq, gen, mask, age, error = data
        if not 1 <= seat <= 4 or seq > MAX_SEQ or mask > 32767 or age > 15:
            excluded["invalid_poll"] += 1
            continue
        # A later failed/neutral poll still supersedes an earlier frame read.
        key = None
        if gen and gen != owners[seat-1]:
            excluded["foreign_poll"] += 1
        elif status in (b"OPEN", b"IO", b"INVALID") and not (seq or gen or mask):
            events["poll_"+status.decode().lower()] += 1
        elif status == b"RELEASE" and not (seq or gen or mask) and error in (0, 13):
            events["poll_release"] += 1
        elif status == b"EXPIRED" and seq and age == 15 and error in (0, 13):
            events["poll_"+status.decode().lower()] += 1
        elif status != b"OK" or error not in (0, 13) or age == 15 or not seq:
            excluded["invalid_poll"] += 1
        else:
            if error == 13:
                events["poll_recovered"] += 1
            if gen and mask:
                key = seat, gen, seq
        # Only a new mailbox record has age zero. Held polls can confirm
        # the final key in a frame, but cannot supply a missing first read.
        pending.append((seat, key, None if age else ns, mask))
    events["unframed_polls"] = len(pending)
    return clocks, polls


def _relay(folder, owners, clocks, events, excluded):
    received, commits, superseded = {}, {}, {}
    latest, last_seq, last_input = {}, Counter(), {}
    previous = previous_tick = 0
    end = max(clocks, default=0)
    for kind, ns, data, status in _rows(folder/"relay.input.log", (b"RECV", b"COMMIT"), excluded):
        seat, gen, seq, mask, tick, value = data
        if not 1 <= seat <= 4 or seq > MAX_SEQ or mask > 65535:
            excluded["invalid_relay"] += 1
            continue
        if gen != owners[seat-1]:
            excluded["foreign_relay"] += 1
            # A different lease's write cannot contribute a duration, but
            # it still invalidates the old lease's mailbox.
            if kind == b"COMMIT" and seat in latest:
                superseded[latest.pop(seat)] = ns
            continue
        if ns < previous or tick < previous_tick or (tick and (tick not in clocks or ns < clocks[tick])):
            excluded["relay_skew"] += 1
            continue
        previous, previous_tick = ns, tick
        key = seat, gen, seq
        if kind == b"RECV":
            if not seq or seq <= last_seq[seat]:
                excluded["repeated_or_old_recv"] += 1
                continue
            last_seq[seat] = seq
            if status in (b"STALE", b"PAUSE"):
                events["recv_"+status.decode().lower()] += 1
                continue
            if (status != b"OK" or mask > 32767 or not 0 <= tick-value <= 45
                    or value not in clocks or value < last_input.get(seat, (0, 0))[0]):
                excluded["invalid_recv"] += 1
                continue
            if not mask:
                events["recv_neutral"] += 1
            elif last_input.get(seat) == (value, mask):
                excluded["repeated_input"] += 1
            else:
                received[key] = Receive(ns, mask, value)
            last_input[seat] = value, mask
            continue

        if (key in commits and status in (b"OK", b"EDGE") and value == gen
                and mask == received[key].mask):
            excluded["repeated_commit"] += 1
            continue
        # Even a release or neutral write ends the previous mailbox interval.
        if seat in latest:
            superseded[latest.pop(seat)] = ns
        if status in (b"EXPIRED", b"CLOSED") and not (seq or mask or value):
            events["commit_"+status.decode().lower()] += 1
            if status == b"EXPIRED" and tick == end:
                events["expired_at_last_frame"] += 1
        elif status in (b"STALE", b"PAUSE") and seq and not (mask or value):
            events["commit_"+status.decode().lower()] += 1
        elif status == b"OK" and not mask and seq and value == gen:
            events["commit_neutral"] += 1
        elif (status not in (b"OK", b"EDGE") or value != gen or key not in received
              or mask != received[key].mask or tick-received[key].source > 45):
            excluded["invalid_commit"] += 1
        else:
            commits[key] = ns, tick
            latest[seat] = key
    return received, commits, superseded


def _percentiles(values):
    """Exact nearest ranks, no interpolation or unit conversion."""
    ordered = sorted(values)
    return {f"p{p}": ordered[(p*len(ordered)-1)//100] if ordered else None for p in (50, 95)}


def _phases(rows):
    return dict(n=len(rows), recv_commit_ns=_percentiles(r[0] for r in rows),
                commit_poll_ns=_percentiles(r[1] for r in rows),
                recv_poll_ns=_percentiles(r[0]+r[1] for r in rows),
                source_poll_ticks=_percentiles(r[2] for r in rows))


def analyze(folder, first=1, last=None):
    """Limit active commands by inclusive source ticks; journal counts are run-wide."""
    folder = Path(folder)
    events = Counter(commit_expired=0, poll_expired=0, poll_release=0, poll_open=0)
    excluded = Counter()
    host, owners = _host(folder, excluded)
    clocks, polls = _native(folder, owners, events, excluded)
    received, commits, superseded = _relay(folder, owners, clocks, events, excluded)
    if last is None:
        last = max(clocks, default=0)
    if not 1 <= first <= last <= max(clocks, default=0):
        raise ValueError(f"{folder}: invalid or missing frame range")
    published, polled, sampled = [], [], []
    active, confirmed = Counter(), Counter()
    for key, command in received.items():
        seat, gen, seq = key
        if not first <= command.source <= last:
            continue
        if host.get((b"OWNERS", command.source)) != owners:
            excluded["source_ownership"] += 1
            continue
        active[seat] += 1
        if key not in commits:
            continue
        commit, at = commits[key]
        published.append(commit-command.ns)
        if key not in polls:
            continue
        poll, tick, mask, final = polls[key]
        if (mask != command.mask or host.get((b"OWNERS", tick)) != owners
                or not at < tick <= command.source+45):
            excluded["unmatched_poll"] += 1
            continue
        if poll < commit or (key in superseded and poll >= superseded[key]):
            excluded["poll_outside_commit"] += 1
            continue
        timing = commit-command.ns, poll-commit, tick-command.source
        polled.append(timing)
        samples = host.get((b"SAMPLES", tick), ())
        keys = host.get((b"KEYS", tick), ())
        if final and samples[2*seat-2:2*seat] == (gen, seq) and keys and keys[seat-1] == mask:
            sampled.append(timing)
            confirmed[seat] += 1
        elif not samples or not keys or any(samples[2*seat-2:2*seat]) or keys[seat-1]:
            excluded["unconfirmed_sample"] += 1
    return dict(source_ticks=[first, last], active_by_seat=dict(active), active=sum(active.values()),
                sampled_by_seat=dict(confirmed),
                dropped=dict(no_commit=sum(active.values())-len(published),
                             no_first_poll=len(published)-len(polled),
                             polled_not_sampled=len(polled)-len(sampled)),
                published=dict(n=len(published), recv_commit_ns=_percentiles(published)),
                polled=_phases(polled), sampled=_phases(sampled),
                journal=dict(events), excluded=dict(excluded))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders", type=Path, nargs="+")
    parser.add_argument("--first", type=int, default=1, help="first active source tick")
    parser.add_argument("--last", type=int, help="last active source tick (inclusive)")
    args = parser.parse_args()
    print(json.dumps({str(p): analyze(p, args.first, args.last) for p in args.folders}, indent=2))
