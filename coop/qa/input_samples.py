"""Verify each client's input acknowledgements against actual host reads."""

from math import dist, isfinite
from statistics import median
from struct import pack
from typing import NamedTuple

if __package__:
    from .flag_sync import samples as host_rows
else:
    from flag_sync import samples as host_rows
from net.protocol import frame_key


def _readbacks(samples, logs, players, keys=None):
    seen = set()
    for i in range(1, players + 1):
        path = logs / f"client-{i}.sample.log"
        previous = generation = seat = last = 0
        first, readbacks = {}, {}
        for line in path.read_text(encoding="ascii").splitlines():
            name, *rest = line.split()
            tick, slot, seq = map(int, rest)
            if (name != "SAMPLE" or not 1 <= slot <= players or seat not in (0, slot)
                    or tick <= previous or not seq or seq < last or tick not in samples):
                raise ValueError(f"Unexpected readback {line}")
            gen, consumed = samples[tick][2*slot-2:2*slot]
            if not gen or generation not in (0, gen) or consumed != seq:
                raise ValueError(f"Host and client disagree at {line}")
            first.setdefault(seq, tick)
            readbacks[tick] = seq
            if keys is not None and (tick not in keys or keys[tick][slot-1] != keys[first[seq]][slot-1]):
                raise ValueError(f"Missing or changing host controls at {line}")
            generation, seat, previous, last = gen, slot, tick, seq
        if len(first) < 10 or seat in seen:
            raise ValueError(f"Missing distinct inputs or duplicate seat in {path.name}")
        seen.add(seat)
        yield i, seat, generation, first, readbacks


def check_samples(world, logs, players):
    samples = {}
    with world.open(encoding="ascii") as stream:
        for line in stream:
            if line.startswith("SAMPLES "):
                tick, *values = map(int, line.split()[1:])
                if tick in samples or len(values) != 8:
                    raise ValueError(f"Bad host sample at {tick}")
                samples[tick] = values
    return {seat: len(first) for _, seat, _, first, _ in _readbacks(samples, logs, players)}


class Timeline(NamedTuple):
    client: int
    seat: int
    generation: int
    sent: dict  # (motion epoch, sequence) -> (mask, source tick, guest step)
    returned: dict  # sequence -> first acknowledged host tick
    readbacks: dict  # paired host tick -> actually received sequence
    outstanding: dict  # sequence -> number of newer sends at first return
    metrics: dict


def check_timing(world, logs, players, *, require_controls=False):
    """Measure first returns in a continuous campaign connection across map epochs.

    The local counter counts paired guest control steps. Multiple host updates
    can arrive before another guest step. Newer sends may have been coalesced.
    """
    samples = host_rows(world, host=True, channel=b"SAMPLES")
    keys = host_rows(world, host=True, channel=b"KEYS")
    return {row.seat: row.metrics for row in
            timelines(samples, keys, logs, players, require_controls=require_controls)}


def retired_neutral(samples, keys, seat, sent, first, acknowledged):
    """Classify neutral heartbeats invalidated by a departing peer at shutdown.

    A ROSTER change discards the old motion epoch. SAMPLE still records the
    valid host readback. It must not be reclassified as a local ACK.
    """
    missing = first.keys() - acknowledged.keys()
    if not missing:
        return set()
    commands = {seq: (epoch, mask, source) for (epoch, seq), (mask, source, _) in sent.items()}
    retired = set()
    for seq in missing:
        epoch, mask, source = commands.get(seq, (0, 0, 0))
        tick = first[seq]
        if (mask or not source or not 1 <= tick-source <= 45 or keys[tick][seat-1] or
                not any(n > seq and e > epoch for n, (e, _, _) in commands.items()) or
                any(n > seq and m for n, (_, m, _) in commands.items())):
            continue
        # Our own lease must survive. A different seat had a real sampled
        # lease at send, disappeared by first readback and never returned.
        own = 2*(seat-1)
        if samples[source][own] != samples[tick][own]:
            continue
        for peer in range(0, 8, 2):
            if (peer != own and samples[source][peer] and samples[source][peer+1] and
                    all(not values[peer] and not values[peer+1]
                        for t, values in samples.items() if t >= tick)):
                retired.add(seq)
                break
    return retired


def timelines(samples, keys, logs, players, *, require_controls=False):
    """Validate sends and first returns once, retaining the generation of each seat."""
    for i, seat, generation, first, readbacks in _readbacks(samples, logs, players, keys):
        path = logs / f"client-{i}.prediction.log"
        sent, epochs = {}, set()
        local, host, newer = [], [], {}
        latest = last_tick = last_source = last_epoch = last_step = controls = 0
        for line in path.read_text(encoding="ascii").splitlines():
            kind, *fields = line.split()
            if (kind not in ("SENT", "ACK") or len(fields) != 6 or
                    any(not v.isdigit() or len(v) > 10 or int(v) > 0xffffffff for v in fields)):
                raise ValueError(f"Malformed timing record in {path.name}: {line}")
            seq, a, b, c, epoch, slot = map(int, fields)
            step = c if kind == "SENT" else b
            if (slot != seat or not epoch or epoch < last_epoch or step < last_step
                    or not 1 <= seq <= 0x7fffffff):
                raise ValueError(f"Invalid seat, epoch or step in {path.name}: {line}")
            last_epoch, last_step = epoch, step
            if kind == "SENT":
                mask, source = a, b
                if (seq != latest + 1 or mask > 65535
                        or (source and (source not in samples or source < last_source))):
                    raise ValueError(f"Invalid send in {path.name}: {line}")
                sent[epoch, seq] = (mask, source, step)
                latest = seq
                last_source = source or last_source
                continue
            tick, newest = a, c
            if ((epoch, seq) not in sent or newest != latest or tick <= last_tick
                    or first.get(seq) != tick):
                raise ValueError(f"Unmatched or repeated acknowledgement in {path.name}: {line}")
            mask, source, start = sent[epoch, seq]
            if not source or tick <= last_source or keys[tick][seat-1] != mask:
                raise ValueError(f"Host tick or mask disagrees in {path.name}: {line}")
            local.append(step - start)
            host.append(tick - source)
            newer[seq] = newest - seq
            controls += int(mask != 0)
            epochs.add(epoch)
            last_tick = tick
        retired = retired_neutral(samples, keys, seat, sent, first, newer)
        if len(local) < 10 or len(local)+len(retired) != len(first) or (require_controls and not controls):
            raise ValueError(f"Missing acknowledgements or active controls in {path.name}")
        local.sort()
        metrics = dict(acks=len(local), controls=controls, epochs=len(epochs),
                       local_steps=[local[0], local[-1]], median_local_steps=median(local),
                       p95_local_steps=local[(95*len(local)-1)//100],
                       host_ticks=[min(host), max(host)],
                       newer_sent=[min(newer.values()), max(newer.values())])
        if retired:
            metrics["retired_neutral"] = sorted(retired)
            first = {seq: tick for seq, tick in first.items() if seq not in retired}
        yield Timeline(i, seat, generation, sent, first, readbacks, newer, metrics)


def check_history(world, logs, players, *, require_controls=False):
    """Check optional native history retirements against first paired ACKs.

    Menu, scene, warp and other invalidations may discard commands without
    retiring them. A removal includes the match and any older coalesced sends.
    """
    samples = host_rows(world, host=True, channel=b"SAMPLES")
    keys = host_rows(world, host=True, channel=b"KEYS")
    life = host_rows(world, host=True, channel=b"LIFE")
    scenes = host_rows(world, host=True, channel=b"SCENE")
    gates = host_rows(world, host=True, channel=b"EGATE")
    result = {}
    for row in timelines(samples, keys, logs, players):
        path = logs / f"client-{row.client}.history.log"
        previous = controls = retired = peak = remaining = 0
        epochs = set()
        lines = path.read_text(encoding="ascii").splitlines()
        for line in lines:
            kind, *fields = line.split()
            if (kind != "HISTORY" or len(fields) != 9 or
                    any(not v.isdigit() or len(v) > 10 or int(v) > 0xffffffff for v in fields)):
                raise ValueError(f"Malformed input history in {path.name}: {line}")
            seq, tick, source, step, mask, epoch, seat, removed, pending = map(int, fields)
            sent = row.sent.get((epoch, seq))
            if (seat != row.seat or row.returned.get(seq) != tick or not sent
                    or (mask, source) != sent[:2] or not 1 <= step <= sent[2]
                    or not 1 <= tick-source <= 45 or not 1 <= removed <= seq-previous
                    or removed+pending > 32 or pending > row.outstanding[seq]):
                raise ValueError(f"Unverified input retirement in {path.name}: {line}")
            for frame in range(source, tick+1):
                if (frame not in life or life[frame][0] & (1 << (seat-1))
                        or scenes.get(frame) != (0,) or gates.get(frame) != (0,)):
                    raise ValueError(f"Input retirement crosses blocked tick {frame} in {path.name}")
            previous = seq
            retired += removed
            controls += int(mask != 0)
            peak = max(peak, removed+pending)
            remaining = max(remaining, pending)
            epochs.add(epoch)
        if len(lines) < 10 or (require_controls and not controls):
            raise ValueError(f"Missing retirements or active controls in {path.name}")
        result[row.seat] = dict(matches=len(lines), controls=controls, epochs=len(epochs),
                                retired=retired, coalesced=retired-len(lines),
                                max_at_match=peak, max_remaining=remaining)
    return result


def _targets(world):
    """Extract native single-precision positions for each active seat."""
    seen, targets = set(), {}
    with world.open("rb") as stream:
        for line in stream:
            if not line.startswith((b"STATE ", b"EXTRA ")):
                continue
            key = frame_key(line)
            if not key or key in seen:
                raise ValueError(f"Bad or repeated position record in {world.name}")
            seen.add(key)
            channel, tick = key
            fields = line.split()[2:]
            if channel == b"STATE":
                mask = 3 if fields[3] == b"1" else 0
                offsets = ((1, 0), (2, 4))
            else:
                mask = int(fields[0])
                offsets = ((3, 1), (4, 6))
            for seat, index in offsets:
                if mask & (1 << (seat-1)):
                    targets[tick, seat] = pack("=fff", *map(float, fields[index:index+3]))
    return targets


def check_correction(world, logs, players, *, require_controls=False):
    """Measure actual local placement. Count each host tick once for displacement.

    The before and after points are guest observations. Only the requested
    target must reproduce the native host position. Report residuals separately.
    """
    samples = host_rows(world, host=True, channel=b"SAMPLES")
    keys = host_rows(world, host=True, channel=b"KEYS")
    targets = _targets(world)
    result = {}
    for row in timelines(samples, keys, logs, players):
        path = logs / f"client-{row.client}.correction.log"
        last_tick = last_epoch = last_latest = 0
        last_step = -1
        repeated = pending_ticks = riding_ticks = local_moves = 0
        distances, moving, residuals = [], [], []
        for line in path.read_text(encoding="ascii").splitlines():
            kind, *fields = line.split()
            if (kind != "CORRECTION" or len(fields) != 19 or
                    any(not v.isdigit() or len(v) > 10 or int(v) > 0xffffffff for v in fields[:10])):
                raise ValueError(f"Malformed correction in {path.name}: {line}")
            epoch, tick, step, seat, seq, mask, local, newest, pending, rider = map(int, fields[:10])
            points = list(map(float, fields[10:]))
            before, target, after = points[:3], points[3:6], points[6:]
            latest = row.sent.get((epoch, newest))
            # A paired position can arrive before the first gameplay poll.
            # Permit just the first neutral placement with an actual step-0
            # heartbeat. It cannot establish a prediction or pending input.
            if not step and (mask or local or pending or not latest or latest[0] or
                             latest[2] or not 0 < latest[1] <= tick):
                raise ValueError(f"Invalid startup correction in {path.name}: {line}")
            if (seat != row.seat or step <= last_step or tick < last_tick or epoch < last_epoch
                    or newest < last_latest or not latest or latest[2] > step
                    or row.readbacks.get(tick) != seq or (epoch, seq) not in row.sent
                    or mask != keys[tick][seat-1] or local > 32767 or rider > 1
                    or pending > min(32, newest-seq)
                    or not all(isfinite(x) and abs(x) <= 1e7 for x in points)
                    or targets.get((tick, seat)) != pack("=fff", *target)):
                raise ValueError(f"Unverified local correction in {path.name}: {line}")
            residuals.append(dist(after, target))
            if tick == last_tick:
                repeated += 1
            else:
                distances.append(dist(before, target))
                if mask & 15:
                    moving.append(distances[-1])
                pending_ticks += int(pending > 0)
                riding_ticks += rider
                local_moves += int(bool(local & 15))
            last_tick, last_step, last_epoch, last_latest = tick, step, epoch, newest
        if len(distances) < 10 or (require_controls and not moving):
            raise ValueError(f"Missing correction ticks or movement controls in {path.name}")
        distances.sort()
        result[row.seat] = dict(ticks=len(distances), repeat_steps=repeated, riding_ticks=riding_ticks,
                                pending_ticks=pending_ticks, local_steering=local_moves,
                                host_steering=len(moving), median_before=median(distances),
                                median_steering=median(moving) if moving else None,
                                p95_before=distances[(95*len(distances)-1)//100],
                                max_before=distances[-1], max_after=max(residuals))
    return result
