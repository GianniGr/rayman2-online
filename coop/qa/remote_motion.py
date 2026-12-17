"""Reconstruct remote clone placements using the two-seat jitter host journal."""
import math
from pathlib import Path


def replay(world, trace, remote):
    states = {}
    offset = {1: 2, 2: 6}[remote]
    with world.open(encoding="ascii") as source:
        for line in source:
            if line.startswith("STATE "):
                row = line.split()
                states[int(row[1])] = tuple(map(float, row[offset:offset+3]))
    previous = None
    renders = blended = moving = coalesced = draining = 0
    peak = max_error = 0.
    for number, line in enumerate(trace.read_text(encoding="ascii").splitlines(), 1):
        fields = line.split()

        def verify(ok, reason):
            if not ok:
                raise RuntimeError(f"{trace.name} line {number}: {reason}")

        verify(len(fields) == 19 and fields[0] == "REMOTE", "Malformed remote pose")
        epoch, tick, seat, generation, clock, lag, eligible, count = map(int, fields[1:9])
        target = tuple(map(float, fields[9:12]))
        shown = tuple(map(float, fields[12:15]))
        yaw, facing, start, end = map(int, fields[15:])
        verify(seat == remote and epoch > 0 and tick in states, "Unpaired host or wrong seat")
        verify(0 <= yaw <= 65536 and 0 <= facing <= 65536 and 0 <= count <= 9 and
               eligible in (0, 1) and 0 <= lag <= 8000, "Invalid remote bounds")
        verify(math.dist(target, states[tick]) < .0001, "Host position mismatch")
        error = math.dist(target, shown)
        verify(error <= 4.0001, "Remote placement exceeded four units")
        verify(abs(target[2]-shown[2]) <= .4501, "Airborne reconciliation exceeded vertical bound")
        peak = max(peak, error)
        if lag:
            verify(previous and generation and eligible and count >= 2 and
                   previous[:2] == (epoch, generation), "Interpolation crossed identity or guard")
            _, _, last, old_lag, at = previous
            verify(0 <= tick-last <= 8 and lag <= old_lag + (tick-last)*1000 and
                   (clock-at) % (1 << 32) < 9000, "Remote clock reversed or stalled")
            verify(start in states and end in states and start < end <= tick and
                   end-start <= 4 and tick-start <= 12, "Invalid host segment")
            a, b = states[start], states[end]
            weight = ((tick-start)*1000-lag)/((end-start)*1000)
            verify(0 <= weight <= 1 and math.dist(a, b) <= 8.0001,
                   "Extrapolation or interpolation across a warp")
            expected = tuple(x + (y-x)*weight for x, y in zip(a, b))
            residual = math.dist(expected, shown)
            verify(residual <= max(.0001, max(map(abs, expected))*2e-7),
                   "Placement differs from recorded host path")
            max_error = max(max_error, residual)
            blended += 1
            moving += error > .0001
            coalesced += tick-last > 1
            draining += tick == last and old_lag > lag
        else:
            verify(start == end == tick and target == shown and yaw == facing,
                   "Snap changed the host pose")
        renders += 1
        previous = epoch, generation, tick, lag, clock
    if not renders:
        raise RuntimeError(f"No remote placements in {trace.name}")
    return dict(renders=renders, blended=blended, moving=moving, coalesced=coalesced,
                draining=draining, peak_units=peak, max_replay_error=max_error)


if __name__ == "__main__":
    import argparse
    import json
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    folder = parser.parse_args().logs
    world, = folder.glob("*.world.log")
    seats = json.loads((folder/"jitter.json").read_text())["jitter"]["seats"]
    for seat, data in seats.items():
        path = folder / ("client-%d.remote.log" % data["client"])
        proof = replay(world, path, 3-int(seat))
        if not proof["moving"] or not proof["coalesced"]:
            raise SystemExit(f"{path.name} lacks moving or coalesced placements")
        print(path.name, proof)
