"""Compare trusted host snapshots against native guest readbacks."""
from pathlib import Path
import sys

ROOT = str(Path(__file__).resolve().parents[1])
if ROOT not in sys.path:
    sys.path.insert(0, ROOT)
from net.protocol import frame_key


def samples(path, *, host=False, channel=b"FLAGS"):
    rows = {}
    states, worlds = set(), set()
    with path.open("rb") as source:
        for line in source:
            if host and line.startswith((b"STATE ", b"WORLD ")):
                kind, tick, _ = line.split(b" ", 2)
                (states if kind == b"STATE" else worlds).add(int(tick))
            if host and not line.startswith(channel + b" "):
                continue
            key = frame_key(line)
            if not key or key[0] != channel or key[1] in rows:
                raise ValueError(f"Malformed or repeated {channel!r} in {path.name}")
            rows[key[1]] = tuple(map(int, line.split()[2:]))
    if host and not rows.keys() <= states & worlds:
        raise ValueError(f"Host {channel!r} without matching state and world")
    return rows


def check_flags(world, clients, minimum=20, *, channel=b"FLAGS"):
    reference = samples(world, host=True, channel=channel)
    if not clients or not reference:
        raise ValueError("No registered player fields to compare")
    common = set(reference)
    counts = []
    for path in clients:
        observed = samples(path, channel=channel)
        for tick, values in observed.items():
            if reference.get(tick) != values:
                raise ValueError(f"World field mismatch in {path.name} at tick {tick}")
        common.intersection_update(observed)
        counts.append(len(observed))
    if len(common) < minimum:
        raise ValueError(f"Only {len(common)} shared {channel!r} ticks, per-client counts {counts}")
    return dict(host_ticks=len(reference), client_ticks=counts, common_ticks=len(common),
                distinct_values=len({reference[t] for t in common}))


def check_pickup(world, clients, credit, minimum=10):
    """Require a genuine ID 44 reaction and both sides of that change on both guests."""
    events = [line.split() for line in credit.read_text().splitlines()]
    awards = [i for i, row in enumerate(events) if row[:2] == ["YELLOW", "Water_10"]
              and row[3:] == ["44", "3", "50", "49"]]
    if len(awards) != 1 or len(clients) != 2:
        raise ValueError("Expected one Water_10 yellow Lum 44 and two guests")
    i = awards[0]
    fields = []
    for row in events[i+1:]:
        if row[:1] == ["CONTACT"] and row[1:4] != events[i][1:4]:
            break
        if row[:5] == ["VAR", "3", "45", "1", "128"]:
            fields.append(tuple(map(int, row[5:])))
    if len(fields) != 1:
        raise ValueError("Missing or repeated World field 45 reaction")
    before, after = fields[0]
    if (before + 1) % 256 != after:
        raise ValueError("Unexpected World field 45 increment")
    reference = samples(world, host=True)
    common = set(reference)
    for client in clients:
        observed = samples(client)
        common.intersection_update(t for t, value in observed.items() if reference.get(t) == value)
    credits = {}
    with world.open("rb") as source:
        for line in source:
            if line.startswith(b"CREDIT "):
                tick, lums, cages, yellow = map(int, line.split()[1:])
                credits[tick] = lums, cages, yellow
    change = min(t for t in credits if credits[t] == (1, 0, 1))
    pre = sum(t < change and reference[t][2] == before and credits[t][0] == 0 for t in common)
    post = sum(t >= change and reference[t][2] == after and credits[t] == (1, 0, 1) for t in common)
    if min(pre, post) < minimum:
        raise ValueError(f"Too few matching guest ticks around Lum 44 ({pre} before, {post} after)")
    return dict(id=44, tick=change, field=45, before=before, after=after,
                common_before=pre, common_after=post)


def check_pickup_cell(world, tick, clients=()):
    """Verify the observed Water_10 Lum 44 reaction, without generalizing its key to other maps."""
    host = samples(world, host=True, channel=b"CELLS")
    if tick not in host or tick - 1 not in host:
        raise ValueError("Missing World array pair at Lum 44")
    old, new = host[tick - 1][5], host[tick][5]
    if (old, new) != (0, 32):
        raise ValueError(f"Unexpected World[42][5] change at Lum 44 ({old} to {new})")
    before = after = None
    for path in clients:
        observed = samples(path, channel=b"CELLS")
        pre = {t for t, row in observed.items() if t < tick and row[5] == old and host.get(t) == row}
        post = {t for t, row in observed.items() if t >= tick and row[5] == new and host.get(t) == row}
        before = pre if before is None else before & pre
        after = post if after is None else after & post
    if clients and min(len(before), len(after)) < 10:
        raise ValueError("Guests did not retain the observed World array change")
    result = dict(index=5, before=old, after=new)
    if clients:
        result.update(common_before=len(before), common_after=len(after))
    return result
