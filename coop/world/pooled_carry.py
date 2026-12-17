"""Replay one native OSO_POOL_LOG. No engine handles or WORLD writes.

Usage: python -B -m world.pooled_carry <launch>.pool.log
Use a distinct host launch identifier for every process, including a wipe.
"""
from dataclasses import dataclass, replace
from math import isfinite
from pathlib import Path
from typing import Tuple

from .profiles import label, lines, number, require


@dataclass(frozen=True)
class Item:
    serial: int
    family: str
    model: str
    carrier: int
    position: Tuple[float, ...]


@dataclass(frozen=True)
class Baseline:
    launch: str
    visit: int
    tick: int
    items: Tuple[Item, ...]


def replay(path, launch):
    """Build complete, immutable late-join baselines. Slot numbers stay local."""
    require(type(launch) is str and launch, "missing launch identity")
    slots, items = {}, {}
    previous_visit = serial = tick = 0
    current = None
    dirty = False
    for raw in lines(path):
        kind, revision, *fields = raw.decode("ascii").split()
        visit = number(int(revision), 1, 0xffffffff)
        if current is None:
            require(visit > previous_visit, "stale pool visit")
            current = visit
        require(current == visit, "missing pool teardown")
        dirty = True
        if kind == "SPAWN":
            uid, slot, family, model = fields
            uid = number(int(uid), 1, 0xffffffff)
            slot = number(int(slot), 0, 1023)
            require(uid == serial + 1 and slot not in slots.values(), "missed spawn or slot reuse")
            serial = uid
            items[uid] = Item(uid, label(family), label(model), 0, ())
            slots[uid] = slot
        elif kind == "RETIRE":
            value, = fields
            require(int(value) in items, "unknown retirement")
            del slots[int(value)], items[int(value)]
        elif kind == "PLACE":
            value, owner, x, y, z = fields
            uid = int(value)
            require(uid in items, "stale pooled placement")
            pos = tuple(map(float, (x, y, z)))
            require(all(isfinite(v) and abs(v) <= 1e6 for v in pos), "invalid transform")
            items[uid] = replace(items[uid], carrier=number(int(owner), 0, 4), position=pos)
        elif kind == "FRAME":
            value, = fields
            now = number(int(value), 1, 0xffffffff)
            require(not tick or now == tick + 1, "missing or repeated pool frame")
            require(all(item.position for item in items.values()), "unplaced pool item")
            tick = now
            dirty = False
            yield Baseline(launch, current, tick, tuple(items.values()))
        elif kind == "END":
            require(not fields, "invalid teardown")
            previous_visit, current, tick = current, None, 0
            items.clear()
            slots.clear()
            dirty = False
        else:
            raise ValueError("unusable pool trace: " + kind)
    require(not dirty, "partial pool frame")


class Bindings:
    """Reference receiver. Bind only the local allocation created for a host event.

    Local allocation cookies are (slot, generation). The native allocator must
    increment the generation even for same-model siblings and unrelated spawns.
    No fallback to a nearby actor, model, seat or coincident slot is allowed.
    """
    def __init__(self, launch, visit):
        require(type(launch) is str and launch, "missing launch identity")
        self.launch = launch
        self.visit = number(visit, 1, 0xffffffff)
        self.tick = self.highest = 0
        self.bindings, self.live, self.generations = {}, {}, {}

    def receive(self, frame):
        if (frame.launch, frame.visit) != (self.launch, self.visit) or frame.tick <= self.tick:
            return False
        next_items = {}
        for item in frame.items:
            require(item.serial not in next_items, "duplicate spawn")
            before = self.live.get(item.serial)
            if before is None:
                require(item.serial > self.highest, "retired spawn returned")
            else:
                require((before.family, before.model) == (item.family, item.model),
                        "changed spawn signature")
            next_items[item.serial] = item
        self.bindings = {k: v for k, v in self.bindings.items() if k in next_items}
        self.live = next_items
        self.tick = frame.tick
        self.highest = max(self.highest, max(self.live, default=0))
        return True

    def bind(self, frame, serial, cookie):
        """Called only on successful allocation for this exact host event."""
        if (frame.launch, frame.visit, frame.tick) != (self.launch, self.visit, self.tick):
            return False
        if serial not in self.live or self.live[serial] not in frame.items:
            return False
        slot, generation = cookie
        number(slot, 0, 1023)
        number(generation, 1, 0xffffffff)
        if serial in self.bindings:
            return self.bindings[serial] == cookie
        if (generation <= self.generations.get(slot, 0)
                or any(other[0] == slot for other in self.bindings.values())):
            return False
        self.generations[slot] = generation
        self.bindings[serial] = cookie
        return True

    def retire_local(self, cookie):
        self.bindings = {k: v for k, v in self.bindings.items() if v != cookie}

    def placement(self, serial, current_cookie):
        if current_cookie is None or self.bindings.get(serial) != current_cookie:
            return None
        return self.live.get(serial)


def audit(path):
    """Check a shuffled diagnostic receiver and an empty late join at each frame.

    Only state data comes from native captures. Local cookies here are
    synthetic, to exercise binding without touching gameplay objects.
    """
    from collections import Counter
    counts = dict(frames=0, maximum=0, held=0, siblings=0, retirements=0,
                  spawns=0, reuse=0, late_joins=0, release=0)
    launch = Path(path).name
    receiver = None
    local, generations, occupied = {}, {}, {}
    for raw in lines(path):
        fields = raw.split()
        if fields[0] == b"SPAWN":
            slot = fields[1], fields[3]
            counts["reuse"] += slot in occupied
            occupied[slot] = fields[2]
            counts["spawns"] += 1
        elif fields[0] == b"RETIRE":
            counts["retirements"] += 1
    for frame in replay(path, launch):
        counts["frames"] += 1
        counts["maximum"] = max(counts["maximum"], len(frame.items))
        counts["held"] += sum(bool(i.carrier) for i in frame.items)
        counts["siblings"] += any(n > 1 for n in
                                  Counter((i.family, i.model) for i in frame.items).values())
        if not receiver or frame.visit != receiver.visit:
            receiver = Bindings(launch, frame.visit)
            local.clear()
        previous = receiver.live
        require(receiver.receive(frame), "receiver rejected valid sample")
        for serial in list(local):
            if serial not in receiver.live:
                require(receiver.placement(serial, local.pop(serial)) is None,
                        "retired object still bound")
        late = Bindings(launch, frame.visit)
        require(late.receive(frame), "late join rejected")
        counts["late_joins"] += 1
        used = {slot for slot, generation in local.values()}
        for number_in_frame, item in enumerate(reversed(frame.items)):
            serial = item.serial
            if serial in previous and previous[serial].carrier and not item.carrier:
                counts["release"] += 1
            if serial not in local:
                slot = next(s for s in range(1023, -1, -1) if s not in used)
                used.add(slot)
                generations[slot] = generations.get(slot, 0) + 1
                local[serial] = slot, generations[slot]
                require(receiver.bind(frame, serial, local[serial]), "allocation rejected")
            cookie = number_in_frame, 1
            require(late.bind(frame, serial, cookie), "late allocation rejected")
            require(receiver.placement(serial, local[serial]) == late.placement(serial, cookie) == item,
                    "receiver divergence")
    return counts


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    for path in args.logs:
        print(path.name, audit(path))
