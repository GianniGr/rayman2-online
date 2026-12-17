"""One host event loop. Leases stay on the server. Times are monotonic seconds."""
from dataclasses import dataclass, field
from hashlib import sha256
import json
from secrets import compare_digest, token_bytes
from time import monotonic

if __package__:
    from .party import Lease, Party
else:
    from party import Lease, Party


class LiveBaseline:
    """Keep one complete frame and one candidate from the validated host stream."""
    def __init__(self, route=None):
        self.route = route
        self.level = None
        self.tick = self.pending_tick = 0
        self.pending = {}
        self.rows = ()

    def observe(self, kind, tick, line):
        level = self.route.record if self.route else None
        if level != self.level:
            self.level = level
            self.rows = ()
            self.pending.clear()
        if tick < self.pending_tick:
            return
        if tick != self.pending_tick:
            self.pending.clear()
            self.pending_tick = tick
        if kind != b"WORLD":
            self.pending[kind] = line
            return
        # A truncated entity list cannot stand in for a complete baseline.
        if b"STATE" in self.pending and line.split(None, 6)[5] == b"0":
            self.tick = tick
            self.rows = tuple(self.pending.items()) + ((kind, line),)
        else:
            self.rows = ()
        self.pending.clear()

    def replay(self, peer):
        if not self.rows or peer.state_tick >= self.tick:
            return
        first = getattr(self.route, "first", 0)
        if type(first) is int and self.tick < first:
            return
        if self.route and self.level != self.route.record:
            return
        if self.level and self.level != peer.level_record:
            peer.level_record = self.level
            peer.write(self.level)
        for kind, line in self.rows:
            peer.send(kind, self.tick, line)


class _Roster(Party):
    def reserve(self, lease):
        # The only dependency on Party internals. Keep the dead and occupied bits.
        bit = self._bit(lease)
        if not bit:
            raise ValueError("stale lease")
        self._ready &= ~bit
        self._serial += 1
        fresh = Lease(lease.seat, self._serial)
        self._slots[lease.seat - 1] = fresh
        return fresh


@dataclass
class _Slot:
    lease: Lease
    token: bytes = field(repr=False)
    deadline: float
    held: bool = False
    expected: bytes = None


class Recovery:
    def __init__(self, session, revision, capacity=4, *, clock=monotonic,
                 mint=token_bytes, on_release=None):
        if not ((type(session) is str and session) or
                (type(session) is int and session > 0)):
            raise ValueError("session")
        if type(revision) is not int or revision < 0:
            raise ValueError("map revision")
        self.session, self.revision = session, revision
        self._party, self._slots = _Roster(capacity), {}
        self._clock, self._mint = clock, mint
        self._serial, self._tick = 0, -1
        self._on_release = on_release

    def expire(self):
        now = self._clock()
        released = []
        for seat, slot in list(self._slots.items()):
            if now >= slot.deadline:
                self._party.leave(slot.lease)
                del self._slots[seat]
                released.append(seat)
                if self._on_release:
                    self._on_release(seat)
        return released

    def snapshot(self):
        return self._party.snapshot()

    def join(self):
        self.expire()
        lease = self._party.join()
        if lease is None:
            return None
        slot = _Slot(lease, self._mint(32), self._clock() + 30)
        self._slots[lease.seat] = slot
        return lease, slot.token

    def _active(self, lease):
        self.expire()
        for slot in self._slots.values():
            if slot.lease is lease and not slot.held:
                return slot

    def drop(self, lease):
        slot = self._active(lease)
        if not slot:
            return False
        slot.lease = self._party.reserve(lease)
        slot.held, slot.expected = True, None
        slot.deadline = min(slot.deadline, self._clock() + 30)
        return True

    def resume(self, token):
        self.expire()
        if type(token) is bytes and len(token) == 32:
            for slot in self._slots.values():
                if slot.held and compare_digest(token, slot.token):
                    slot.token, slot.held = self._mint(32), False
                    return slot.lease, slot.token
        return None

    def begin_load(self, revision):
        if type(revision) is not int or revision <= self.revision:
            raise ValueError("map revision must advance")
        self.expire()
        self.revision, self._tick = revision, -1
        for slot in self._slots.values():
            slot.expected = None
            slot.deadline = min(slot.deadline, self._clock() + 30)
        return self._party.begin_load()

    def set_dead(self, seat, epoch, dead):
        # Native host events only, including for a reserved seat.
        slot = self._slots.get(seat) if type(seat) is int else None
        return bool(slot and self._party.set_dead(slot.lease, epoch, dead))

    def baseline(self, lease, world, actors, scene):
        slot = self._active(lease)
        roster = self.snapshot()
        if not slot or not roster.loading & (1 << (lease.seat - 1)):
            return None
        tick = world.get("tick")
        seats = {i + 1 for i in range(4) if roster.occupied & (1 << i)}
        if (world.get("session") != self.session or
                type(world.get("map_revision")) is not int or
                world["map_revision"] != self.revision or
                type(tick) is not int or tick < max(0, self._tick) or
                not {"switches", "doors", "plates", "unlocks"} <= world.keys() or
                any(type(i) is not int for i in actors) or set(actors) != seats or
                not all(actors.values()) or not scene):
            raise ValueError("stale or incomplete host baseline")
        self._serial += 1
        frame = dict(full=True, serial=self._serial, seat=lease.seat,
                     generation=lease.generation, roster=vars(roster),
                     world=world, actors=actors, scene=scene)
        data = json.dumps(frame, sort_keys=True, allow_nan=False).encode()
        self._tick, slot.expected = tick, sha256(data).digest()
        return data

    def ack(self, lease, epoch, digest):
        slot = self._active(lease)
        if (not slot or slot.expected is None or type(digest) is not bytes or
                len(digest) != 32 or not compare_digest(slot.expected, digest)
                or not self._party.ready(lease, epoch)):
            return False
        slot.deadline, slot.expected = float("inf"), None
        return True

    def accepts_input(self, lease, epoch):
        return self._party.accepts_input(lease, epoch)
