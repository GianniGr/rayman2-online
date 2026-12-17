"""Strict, read-only SKI1 sidecar checks for a direct four-seat Ski_60 visit."""
from typing import NamedTuple

from qa.grapple_script import require


IDLE, START, QUEUED, PENDING, RIDING, RETURN, LANDING = range(7)


class Seat(NamedTuple):
    owner: int
    connection: int
    lease: int
    visible: int
    boarding_owner: int
    boarding_lease: int
    sector: int
    location: int


class Step(NamedTuple):
    before: int
    after: int
    pilot: int
    roster: int
    ready: int
    contact: int
    sector: int
    stable: int
    batch: int
    refreshed: int
    applied: int
    allocated: int
    restored: int
    paused: int
    seats: tuple


def read(folder, traces, ticks):
    require(len(traces) == 1 and list(folder.glob("*.ski.log")) == [traces[0].with_suffix(".trace.ski.log")],
            "Expected one SKI1 journal paired with the sole native trace")
    steps = {}
    with traces[0].with_suffix(".trace.ski.log").open("rb") as source:
        for t in range(1, ticks+1):
            raw = source.readline(1024)
            fields = raw[:-1].split(b" ")
            require(raw.endswith(b"\n") and len(fields) == 52
                    and fields[:3] == [b"SKI1", str(t).encode(), b"Ski_60"],
                    f"Missing, mixed or incomplete SKI1 row at {t}")
            numbers = tuple(map(int, fields[3:]))
            require(all(str(n).encode() == token and -2 <= n < 2**64
                        for n, token in zip(numbers, fields[3:])), f"Invalid SKI1 field at {t}")
            require(numbers[:3] == (t, t, t), f"Actor/life/apply clock mismatch at {t}")
            seats = tuple(Seat(*numbers[i:i+8]) for i in range(17, 49, 8))
            steps[t] = Step(*numbers[3:17], seats)
        require(not source.read(1), "Extra SKI1 data after final WORLD")
    return steps


def phases(t, off, release):
    if t <= 3:
        return ((IDLE, START), (START, QUEUED), (QUEUED, PENDING))[t-1]
    if t <= off:
        return RIDING, RETURN if t == off else RIDING
    return (LANDING if t <= release else IDLE, LANDING if t < release else IDLE)


def verify(steps, frames, epochs, report, contacts):
    """Join native actors to independently proven T80 clocks, not a relay snapshot at t+1."""
    water, life = contacts
    grounded = {t: g for t, g, _ in life}
    owners = epochs[0]
    off, release = report["return"], report["release"]
    leases = report["actor_leases"]
    require(steps.keys() == frames.keys() and 3 < off < release-12 and release <= len(frames)-120,
            "Incomplete SKI1 landing or recovery")
    require(len(set(leases.values())) == 4 and min(leases.values()) > 0, "Invalid native leases")
    previous = stable = 0
    for t, f in frames.items():
        j = steps[t]
        delegated = len(epochs) == 3 and t >= report["failover"]
        connection = epochs[0] if not delegated else epochs[1 if t < report["rejoin"] else 2]
        roster = 15 if connection[0] else 14
        pilot = (2 if delegated else 1) if 4 <= t < release else 0
        # Native P1 remains the clone template even when vacant. Boarding
        # starts in AI after apply; LANDING holds only P1 and the pilot.
        ready = 15 if t == 1 or t >= release else 3 if pilot == 2 else 1
        require((j.before, j.after) == phases(t, off, release)
                and (j.pilot, j.roster, j.ready, j.paused) == (pilot, roster, ready, int(t < release)),
                f"Wrong ski phase, pilot or hold at {t}")
        if 4 <= t <= off:
            require(f["VEHICLE"][4:6] == [str(pilot), str(owners[pilot-1])],
                    f"Unbound vehicle pilot at {t}")
        refresh = 14 if t == release else 0
        require((j.batch, j.refreshed, j.applied, j.allocated, j.restored) ==
                (int(t == release), refresh, 1, 14 if t == 1 else refresh, refresh),
                f"Failed, partial or unexpected ski batch at {t}")
        # prepare consumes the previous life report. A reset to one can
        # start a new stationary interval, never continue the old one.
        if j.stable:
            require(off < t <= release and j.contact == t-1 and 1 <= j.sector <= 128
                    and j.sector == steps[t-1].seats[0].location
                    and 1 <= j.stable <= 12 and water[t-1, 1][:5] == (0, 0, 0, 1, 1)
                    and (j.stable == 1 or (j.sector == previous and j.stable == stable+1)),
                    f"Stale or discontinuous native floor at {t}")
        else:
            require(not (j.contact or j.sector), f"Stale native sector at {t}")
        require((j.stable == 12) == (t == release), f"Wrong native stability threshold at {t}")
        previous, stable = j.sector, j.stable
        mask = 0
        for i, seat in enumerate(j.seats):
            present = bool(roster & (1 << i))
            owner, lease = owners[i], leases[i+1]
            boarding = (owner, lease) if t < release else (0, 0)
            require(seat[:6] == (owner, connection[i], lease, lease if present else 0, *boarding)
                    and max(owner, connection[i]) < 2**32
                    and int(f["OWNERS"][i]) == (owner if present else 0)
                    and int(f["SAMPLES"][2*i]) in (0, connection[i]),
                    f"Wrong native P{i+1} owner, connection or actor lease at {t}")
            require(0 <= seat.location <= 128 and (present or not seat.location),
                    f"Invalid P{i+1} sector at {t}")
            if seat.sector:
                require(t >= release and seat.sector == seat.location and water[t, i+1][3],
                        f"Uncorroborated P{i+1} support at {t}")
                mask |= 1 << i
        if t == release:
            require(j.seats[0].sector == j.sector, "P1 left the validated floor on release")
        require(mask == grounded.get(t, mask) and (t <= len(frames)-30 or mask == 15),
                f"Missing native recovery support at {t}")
    return dict(ticks=len(steps), sector=steps[release].sector, refresh=release,
                guests=steps[release].restored, connections=[s.connection for s in steps[release].seats])
