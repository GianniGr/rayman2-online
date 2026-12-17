"""Server-owned seat identities shared by the TCP relay and gameplay model."""
from dataclasses import dataclass


@dataclass(frozen=True)
class Lease:
    seat: int
    generation: int


@dataclass(frozen=True)
class Roster:
    epoch: int
    occupied: int
    ready: int
    dead: int

    @property
    def loading(self):
        return self.occupied & ~self.ready

    @property
    def playable(self):
        return self.ready & ~self.dead

    @property
    def wiped(self):
        return bool(self.occupied) and not self.loading and self.dead == self.occupied


class Party:
    """One event loop owns this object. Leases live on server-side connections."""
    def __init__(self, capacity=4):
        if type(capacity) is not int or not 1 <= capacity <= 4:
            raise ValueError("capacity must be 1..4")
        self._slots = [None] * capacity
        self._serial = self._ready = self._dead = 0
        self._epoch = 1

    def snapshot(self):
        occupied = sum(1 << i for i, peer in enumerate(self._slots) if peer is not None)
        return Roster(self._epoch, occupied, self._ready, self._dead)

    def join(self):
        for i, current in enumerate(self._slots):
            if current is None:
                self._serial += 1
                lease = Lease(i + 1, self._serial)
                self._slots[i] = lease
                return lease
        return None  # FULL

    def _bit(self, lease):
        if isinstance(lease, Lease) and type(lease.seat) is int and 1 <= lease.seat <= len(self._slots):
            if self._slots[lease.seat - 1] is lease:
                return 1 << (lease.seat - 1)
        return 0

    def leave(self, lease):
        bit = self._bit(lease)
        if not bit:
            return False
        self._slots[lease.seat - 1] = None
        self._ready &= ~bit
        self._dead &= ~bit
        return True

    def begin_load(self):
        """Start a map transition or restore. Never revive someone on a client ACK."""
        self._epoch += 1
        self._ready = 0
        return self._epoch

    def ready(self, lease, epoch):
        bit = self._bit(lease)
        if not bit or type(epoch) is not int or epoch != self._epoch:
            return False
        self._ready |= bit
        return True

    def set_dead(self, lease, epoch, dead):
        """Only authoritative engine events may change life state."""
        bit = self._bit(lease)
        if not bit or type(epoch) is not int or epoch != self._epoch or type(dead) is not bool:
            return False
        self._dead = self._dead | bit if dead else self._dead & ~bit
        return True

    def accepts_input(self, lease, epoch):
        return (type(epoch) is int and epoch == self._epoch and
                bool(self._bit(lease) & self.snapshot().playable))
