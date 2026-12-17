"""Per-seat recovery for an authenticated, size-limited transport.

Bind each stream to a server-issued Scope. Recreate both streams on a
new map, lease or input generation, including death and input suspension.
The host must also check playability and input freshness. Digests detect
drift. Authenticate the sender separately. Keep the snapshot rate low
enough for round trips to fit in HISTORY. Resend the initial full image
while waiting for confirmation. Request full=True while needs_full.

State contains JSON objects named movement (local prediction only),
actors, world, roster and scene. Additional top-level records are allowed.
Encode IDs as strings, including spawn generation for recycled actor IDs.
The adapter owns the game-specific schema and supplies complete records.
"""

from copy import deepcopy
from dataclasses import dataclass
from hashlib import sha256
import json
import math


WINDOW = 32
HISTORY = 8
MAX_SERIAL = 2 ** 32 - 1
MAX_BYTES = 256 * 1024
SECTIONS = ("movement", "actors", "world", "roster", "scene")


def _int(value, low=1, high=2 ** 64 - 1):
    return type(value) is int and low <= value <= high


@dataclass(frozen=True)
class Scope:
    session: int
    map_revision: int
    seat: int
    generation: int
    input_generation: int

    def __post_init__(self):
        if not all(map(_int, self.wire())) or self.seat > 4:
            raise ValueError("invalid scope")

    def wire(self):
        return [self.session, self.map_revision, self.seat,
                self.generation, self.input_generation]

    def matches(self, values):
        return (type(values) is list and len(values) == 5
                and all(map(_int, values)) and values == self.wire())


def _check_json(value, depth=0):
    if depth > 24:
        raise ValueError("deep record")
    if type(value) is dict:
        for key, child in value.items():
            if type(key) is not str:
                raise ValueError("record key")
            _check_json(child, depth + 1)
    elif type(value) is list:
        for child in value:
            _check_json(child, depth + 1)
    elif type(value) is float:
        if not math.isfinite(value):
            raise ValueError("nonfinite value")
    elif type(value) is int:
        if not _int(value, -(2 ** 63)):
            raise ValueError("integer range")
    elif value is not None and type(value) not in (str, bool):
        raise ValueError("non-JSON value")


def _encode(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"),
                      allow_nan=False).encode("ascii")


def _digest(scope, tick, ack, state):
    if type(state) is not dict or any(type(state.get(k)) is not dict
                                      for k in SECTIONS):
        raise ValueError("incomplete state")
    _check_json(state)
    data = _encode([scope.wire(), tick, ack, state])
    if len(data) > MAX_BYTES:
        raise ValueError("oversized state")
    return sha256(data).hexdigest()


def _remember(history, tick, value):
    history[tick] = value
    if len(history) > HISTORY:
        del history[next(iter(history))]


def _sample(scope, cmd):
    return (type(cmd) is dict
            and cmd.keys() == {"scope", "serial", "buttons", "x", "y"}
            and scope.matches(cmd["scope"])
            and _int(cmd["serial"], 1, MAX_SERIAL)
            and _int(cmd["buttons"], 0, 1023)
            and _int(cmd["x"], -127, 127) and _int(cmd["y"], -127, 127))


class HostStream:
    def __init__(self, scope):
        self.scope = scope
        self.ack = self._step = self._tick = self._base = 0
        self._queue = {}
        self._sent = {}
        self._confirmed = None

    def receive(self, cmd):
        """Queue a request, never a client position or authoritative event."""
        if self._confirmed is None or not _sample(self.scope, cmd):
            return False
        serial = cmd["serial"]
        if not self.ack < serial <= self.ack + WINDOW or serial in self._queue:
            return False
        self._queue[serial] = deepcopy(cmd)
        return True

    def consume(self, tick, apply):
        """Call before snapshot. Only advance after actual host consumption."""
        if not _int(tick) or tick <= max(self._step, self._tick):
            return False
        self._step = tick
        serial = self.ack + 1
        if serial not in self._queue or apply(deepcopy(self._queue[serial])) is not True:
            return False
        del self._queue[serial]
        self.ack = serial
        return True

    def snapshot(self, tick, state, full=False):
        """Use full=True on a resync request. Base zero means full replacement."""
        if not _int(tick) or tick <= self._tick or tick < self._step:
            raise ValueError("stale snapshot")
        digest = _digest(self.scope, tick, self.ack, state)
        state = deepcopy(state)
        base = 0 if full else self._base
        old = self._confirmed if base else {}
        # Python equality alone conflates False, 0 and 0.0.
        changed = {k: v for k, v in state.items()
                   if k not in old or _encode(old[k]) != _encode(v)}
        removed = sorted(old.keys() - state.keys())
        packet = dict(scope=self.scope.wire(), tick=tick, ack=self.ack,
                      base=base, changed=changed, removed=removed, digest=digest)
        if base and len(_encode(packet)) > MAX_BYTES + 1024:
            packet.update(base=0, changed=state, removed=[])
        self._tick = tick
        _remember(self._sent, tick, (digest, state))
        return deepcopy(packet)

    def confirm(self, receipt):
        """Only a cached host image may become the next delta base."""
        if (type(receipt) is not dict or receipt.keys() != {"scope", "tick", "digest"}
                or not self.scope.matches(receipt["scope"])):
            return False
        tick = receipt["tick"]
        if not _int(tick) or tick <= self._base or tick not in self._sent:
            return False
        digest, state = self._sent[tick]
        if receipt["digest"] != digest:
            return False
        self._base, self._confirmed = tick, state
        return True


class ClientStream:
    def __init__(self, scope, move):
        """move(movement, sample) returns local movement without side effects."""
        self.scope, self._move = scope, move
        self.tick = self.ack = self._serial = 0
        self._pending, self._history = {}, {}
        self._digest = None
        self.needs_full = True
        self.diverged = False
        self.predicted = None

    @property
    def state(self):
        return deepcopy(self._history.get(self.tick))

    def queue(self, buttons, x=0, y=0):
        """Queue every transition in order, even a release in the same frame."""
        if self.needs_full:
            raise RuntimeError("waiting for full snapshot")
        if len(self._pending) >= WINDOW or self._serial == MAX_SERIAL:
            raise BufferError("retry after ack or rotate input generation")
        cmd = dict(scope=self.scope.wire(), serial=self._serial + 1,
                   buttons=buttons, x=x, y=y)
        if not _sample(self.scope, cmd):
            raise ValueError("invalid controls")
        self.predicted = self._move(deepcopy(self.predicted), deepcopy(cmd))
        self._serial += 1
        self._pending[self._serial] = cmd
        return deepcopy(cmd)

    def pending(self):
        """Retransmit in ascending serial order until acknowledged."""
        return deepcopy(list(self._pending.values()))

    def receipt(self):
        if self.needs_full:
            return None
        return dict(scope=self.scope.wire(), tick=self.tick, digest=self._digest)

    def _rebuild(self, packet):
        if packet.keys() != {"scope", "tick", "ack", "base", "changed",
                             "removed", "digest"}:
            raise ValueError("incomplete snapshot")
        tick, ack, base = packet["tick"], packet["ack"], packet["base"]
        changed, removed = packet["changed"], packet["removed"]
        if not _int(ack, self.ack, self._serial) or not _int(base, 0, tick - 1):
            raise ValueError("invalid ack or base")
        if base and (self.needs_full or base not in self._history):
            raise ValueError("missing base")
        if (type(changed) is not dict or type(removed) is not list
                or not all(type(k) is str for k in removed)
                or len(set(removed)) != len(removed)
                or not changed.keys().isdisjoint(removed)):
            raise ValueError("invalid records")
        state = dict(self._history[base]) if base else {}
        for key in removed:
            del state[key]
        state.update(changed)
        digest = _digest(self.scope, tick, ack, state)
        if packet["digest"] != digest:
            self.diverged = True
            raise ValueError("divergent state")
        return deepcopy(state)

    def accept(self, packet):
        """Commit a complete verified snapshot and replay only unconsumed input."""
        if (type(packet) is not dict or not self.scope.matches(packet.get("scope"))
                or not _int(packet.get("tick")) or packet["tick"] <= self.tick):
            return False
        try:
            state = self._rebuild(packet)
        except (ValueError, KeyError):
            self.needs_full = True
            return False
        ack = packet["ack"]
        pending = {n: cmd for n, cmd in self._pending.items() if n > ack}
        predicted = deepcopy(state["movement"])
        for cmd in pending.values():
            predicted = self._move(predicted, deepcopy(cmd))
        self.tick, self.ack = packet["tick"], ack
        self._pending, self.predicted = pending, predicted
        self._digest = packet["digest"]
        _remember(self._history, self.tick, state)
        self.needs_full = self.diverged = False
        return True
