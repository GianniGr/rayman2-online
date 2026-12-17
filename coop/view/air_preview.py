"""Verify delayed jumps against independent host and client journals."""
import argparse
import json
import math
from pathlib import Path
from struct import unpack

from qa.flag_sync import samples
from qa.input_samples import _targets, check_correction, check_history, timelines
from qa.rejoin_live import check, replay_preview


def audit_air(world, logs, row, keys, *, require_jump=True):
    """Run after validating timelines, correction records and input retirement."""
    heights = {tick: unpack("=fff", xyz)[2] for (tick, seat), xyz in _targets(world).items()
               if seat == row.seat}
    prefix = f"client-{row.client}"
    history, corrections, points = {}, {}, {}
    for line in (logs / f"{prefix}.history.log").read_text().splitlines():
        seq, _, _, step, _, epoch, *_ = map(int, line.split()[1:])
        history[epoch, seq] = step
    for line in (logs / f"{prefix}.correction.log").read_text().splitlines():
        fields = line.split()
        epoch, tick, step, seat, seq, _, local, _, _, rider = map(int, fields[1:11])
        if not rider and fields[14:17] == fields[17:20]:
            corrections[step] = (epoch, tick, seat, seq, local, float(fields[13]))
            points[step] = tuple(map(float, fields[11:14])), tuple(map(float, fields[14:17]))
    last_step, offset, previous_z = 0, None, 0.
    peak = max_error = peak_lag = 0.
    previous = anchor = None
    presented, steering, rises = set(), set(), set()
    falls, fall_pairs = set(), set()
    passes = []
    for line in (logs / f"{prefix}.preview.log").read_text().splitlines():
        kind, *fields = line.split()
        if kind in ("PREVIEW", "BRAKE"):
            previous = offset = anchor = None
            continue
        if kind == "PRESENT":
            check(offset is None and fields[-1] == "1", "Unexpected ground pass")
            continue
        paced = len(fields) == 15 and fields[12] == "ASCENT"
        if kind == "AIR_PREVIEW" and (len(fields) == 14 or paced):
            epoch, tick, step, seat, seq, ack, mask, count, first = map(int, fields[:9])
            x, y = map(float, fields[9:11])
            z, rise = map(float, fields[-2:])
            actual, prior = corrections.get(step), corrections.get(step-1)
            check(step > last_step and actual and prior and seat == row.seat and
                  actual[:5] == (epoch, tick, seat, seq, mask) and prior[0] == epoch and
                  history.get((epoch, seq)) == ack and ack < first <= step <= ack + 12 and
                  step-first+1 == count and keys[tick][seat+7] >> 16 in (4, 6, 7, 8) and
                  keys[tick][seat+7] & 65535 and mask < 32 and
                  .001 <= math.hypot(x, y, z) and abs(x)+abs(y) <= .500001,
                  f"Unverified jump preview on P{seat} at step {step}")
            projected = replay_preview(points, corrections, previous, epoch, first, step,
                                       int(fields[11]), airborne=True)
            error = math.dist(projected, (x, y))
            check(error < .0002, f"Bad air steering correction at step {step}")
            max_error = max(max_error, error)
            previous = epoch, step, x, y
            host = heights[tick] - heights[prior[1]]
            native = actual[5] - heights[prior[1]]
            # A new anchor has no host slope until the next distinct tick.
            # A second local step may already show horizontal steering.
            identity = (epoch, tick, first)
            if step != last_step+1 and count == 1 and fields[11] == "0":
                anchor = identity if tick == prior[1] and rise == z == 0 else None
            elif step != last_step+1 or anchor != identity or tick != prior[1]:
                anchor = None
            reanchor = anchor == identity and rise == z == 0
            check(abs(rise) <= .25001 and abs(native) <= .25001 and abs(host) <= .50001,
                  f"Invalid jump segment at step {step}")
            slope = heights[tick]-heights[tick-1]
            if rise < 0:
                # The last two complete host frames must be descending.
                # A repeated display of either tick cannot start a second delay.
                check(tick >= prior[1]+2 and host < 0 and native < 0 and
                      abs(slope-rise) < .0001 and all(
                          -.25001 <= heights[t]-heights[t-1] < 0 and
                          keys[t][seat+7] >> 16 in (6, 8) and keys[t][seat+7] & 65535
                          for t in (tick-1, tick)),
                      f"Unconfirmed descent at step {step}")
                cap = expected = min(.2, -host*.5, -slope)
            else:
                ascent = 0. if keys[tick][seat+7] >> 16 == 8 else max(0., slope)
                check(reanchor or abs(rise-ascent) < .0001, f"Invalid ascent at step {step}")
                cap = max(0., min(native, rise)) if host >= 0 else 0.
                carry = 0.
                if offset and last_step == step-1 and last_step in rises and all(
                        heights[t] > heights[t-1] for t in range(prior[1]+1, tick+1)):
                    carry = max(0., previous_z+native-host)
                expected = min(cap, (cap+carry)*.5)
            if paced:
                excess = host - max(native, rise)
                check(rise > 0 and tick >= prior[1]+2 and expected > .00799 and excess > .00199,
                      f"Unconfirmed ascent burst at step {step}")
                expected = max(expected*.25, expected-excess*.5)
            check(0 <= z <= cap+.0001 and abs(z-expected) < .0001,
                  f"Height correction disagrees at step {step}")
            last_step, previous_z, offset = step, z, (x, y, z)
            passes = []
            if rise < 0:
                peak_lag = max(peak_lag, z)
                falls.add(step)
            elif z > .001:
                peak = max(peak, z)
                rises.add(step)
        elif kind == "AIR_PRESENT" and len(fields) == 6:
            render, step = map(int, fields[:2])
            applied = tuple(map(float, fields[2:5]))
            check(offset and step == last_step and render in (1, 2) and fields[5] == "1"
                  and math.dist(applied, offset) < .001,
                  f"Incorrect jump pass or restoration at step {step}")
            passes.append(render)
            if passes == [1, 2] and step in falls:
                fall_pairs.add(step)
            if passes == [1, 2] and step in rises:
                presented.add(step)
                if mask & 15 and math.hypot(x, y) > .001:
                    steering.add(step)
        else:
            raise RuntimeError(f"Bad jump record in {prefix}")
    if require_jump:
        check(len(presented) >= 2 and steering,
              f"P{row.seat} needs rising camera and viewport pairs plus steering, got "
              f"{len(presented)} of {len(rises)} rises and {len(steering)} steered")
    else:
        check(presented or fall_pairs, f"Missing air presentation on P{row.seat}")
    check(any(step > max(presented | fall_pairs) and not local and keys[tick][row.seat-1] == 0 and
              keys[tick][row.seat+7] >> 16 not in (4, 6, 7, 8) and
              heights[tick] == heights.get(tick-1) for step, (_, tick, _, _, local, _) in corrections.items()),
          "No confirmed neutral level pose after jump")
    return dict(rises=len(rises), paired=len(presented), steering=len(steering),
                peak_units=peak, max_steering_error=max_error, neutral_after=True,
                falls=len(falls), fall_pairs=len(fall_pairs), max_descent_lag=peak_lag)


def replay(logs):
    world, = logs.glob("*.world.log")
    host = samples(world, host=True, channel=b"SAMPLES")
    keys = samples(world, host=True, channel=b"KEYS")
    check_history(world, logs, 2, require_controls=True)
    check_correction(world, logs, 2, require_controls=True)
    return {row.seat: audit_air(world, logs, row, keys)
            for row in timelines(host, keys, logs, 2, require_controls=True)}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    print(json.dumps(replay(parser.parse_args().logs), indent=2))
