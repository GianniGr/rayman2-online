"""Check synchronized position and rotation after placement in native guest engines."""
from collections import defaultdict
from itertools import groupby
from math import isclose, dist
from pathlib import Path

RIDERS = frozenset(f"R{i}" for i in range(16))


def check_platforms(host, clients):
    if len(set(map(Path, clients))) < 2:
        raise ValueError("Two different guest traces required")
    poses, pending = {}, {}
    with Path(host).open() as source:
        for line in source:
            if line.startswith("PLATFORM "):
                _, tick, count, *items = line.split()
                if pending:
                    raise ValueError("Unpaired platform record")
                occupied = 0
                for item in items:
                    fields = item.split(",")
                    if len(fields) == 8:
                        tag = fields.pop()
                        if tag not in RIDERS or occupied & int(tag[1:]):
                            raise ValueError("Invalid platform riders")
                        occupied |= int(tag[1:])
                    uid, *axes = map(int, fields)
                    if len(axes) != 6 or max(map(abs, axes)) > 32767:
                        raise ValueError("Bad platform basis")
                    pending[int(tick), uid] = axes
                if len(pending) != int(count) or not pending:
                    raise ValueError("Bad platform count")
            elif pending and line.startswith("WORLD "):
                _, tick, _, _, _, _, *items = line.split()
                for item in items:
                    uid, family, model, _, _, _, x, y, z, *_ = item.split(",")
                    key = int(tick), int(uid)
                    if key in pending:
                        if key in poses:
                            raise ValueError("Repeated host tick")
                        poses[key] = (family, model), tuple(map(float, (x, y, z))), pending.pop(key)
                if pending:
                    raise ValueError("Platform missing in matching WORLD")
    if pending:
        raise ValueError("Unpaired platform record at EOF")
    shared = set(poses)
    for client in clients:
        seen = set()
        with Path(client).open() as source:
            for line in source:
                tick, uid, x, y, z, *axes = line.split()
                key = int(tick), int(uid)
                if key not in poses:
                    raise ValueError(f"{client} unexpected platform {key}")
                _, expected, basis = poses[key]
                if not all(isclose(a, float(b), abs_tol=1e-4, rel_tol=2e-7)
                           for a, b in zip(expected, (x, y, z))):
                    raise ValueError(f"{client} position mismatch {key}")
                if len(axes) != 6 or any(abs(a-int(b)) > 3 for a, b in zip(basis, axes)):
                    raise ValueError(f"{client} rotation mismatch {key}")
                seen.add(key)
        shared &= seen
    group = defaultdict(list)
    for tick, uid in sorted(shared):
        name, position, axes = poses[tick, uid]
        group[(uid, *name)].append((position, axes))
    moving = []
    for (uid, family, model), samples in group.items():
        if len(samples) < 20:
            continue
        start, _ = samples[0]
        travel = max(dist(start, point) for point, _ in samples)
        change = max(max(v)-min(v) for v in zip(*(axes for _, axes in samples)))
        if travel > .01 and change > 300:
            moving.append(dict(id=uid, family=family, model=model, ticks=len(samples),
                               displacement=round(travel, 4), axis_change=change))
    if not moving:
        raise ValueError("Need translation and rotation for one platform over 20 shared ticks")
    return moving


def check_barrel(host, clients, *, owner=1):
    """Match one uninterrupted lease and its own release in two guest engines."""
    if owner not in range(1, 5):
        raise ValueError("Expected a player seat")
    clients = list(map(Path, clients))
    if len(clients) != 2 or len(set(clients)) != 2:
        raise ValueError("Two distinct guest traces required")
    target = ("23", "tonneau_boum", "BNT_TonneauFuse")
    reference = {}
    with Path(host).open() as source:
        for line in source:
            if not line.startswith("WORLD "):
                continue
            _, tick, _, _, _, truncated, *items = line.split()
            if truncated != "0":
                raise ValueError("Truncated barrel frame")
            for item in items:
                parts = item.split(",")
                if len(parts) != 10 or tuple(parts[:3]) != target:
                    continue
                tag = int(parts[9]) >> 4
                if tag in (1, 2, 3, 4, 8):
                    if int(tick) in reference:
                        raise ValueError("Repeated host barrel tick")
                    reference[int(tick)] = (tag, tuple(map(float, parts[6:9])))
    common = set(reference)
    for client in clients:
        ticks = set()
        with Path(client).open() as source:
            for line in source:
                event, tick, uid, carrier, family, model, x, y, z = line.split()
                if (uid, family, model) != target:
                    continue
                tick = int(tick)
                if event != "CARRY" or tick not in reference:
                    raise ValueError(f"Unexpected barrel trace {tick}")
                tag, position = reference[tick]
                if int(carrier) != tag or any(not isclose(a, float(b), abs_tol=1e-4, rel_tol=2e-7)
                                                for a, b in zip(position, (x, y, z))):
                    raise ValueError(f"Wrong barrel owner or transform at {tick}")
                ticks.add(tick)
        common &= ticks
    # Guests may skip frames, so segment the complete host timeline first.
    # A previous throw or a different player's release cannot prove this carry.
    previous = []
    for (tag, _), group in groupby(enumerate(sorted(reference)),
                                    key=lambda pair: (reference[pair[1]][0], pair[1]-pair[0])):
        ticks = [tick for _, tick in group]
        if tag == 8 and previous and ticks[0] == previous[-1] + 1:
            held = [t for t in previous if t in common]
            thrown = [t for t in ticks if t in common]
            if len(held) >= 20 and len(thrown) >= 3:
                travel = max(dist(reference[held[-1]][1], reference[t][1]) for t in thrown)
                if travel > .25:
                    return dict(id=23, carrier=owner, held=len(held), released=len(thrown),
                                last_held=held[-1], first_release=thrown[0], displacement=round(travel, 4))
        previous = ticks if tag == owner else []
    raise ValueError(f"Need sustained P{owner} carry and matching moving release")
