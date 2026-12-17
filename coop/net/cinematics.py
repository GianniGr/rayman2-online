"""Run one director on the host event loop per session and Party epoch."""


def positive(n):
    return type(n) is int and 0 < n <= 0xffffffff


class Cinematics:
    def __init__(self, party, session):
        self.party = party
        self.session = session
        self.revision = party.snapshot().epoch
        self.serial = self.scene = self.start = self.last_tick = 0
        self.skippable = self.skip = False
        self.acks = {}
        self.votes = {}

    def _roster(self):
        row = self.party.snapshot()
        if row.epoch != self.revision:
            raise RuntimeError("construct a new director after begin_load")
        return row

    def begin(self, scene, serial, *, skippable=False):
        """Host script only. Each occurrence gets a strictly increasing serial."""
        self._roster()
        if (self.scene or not positive(scene) or not positive(serial)
                or not self.serial < serial <= 0x7fffffff
                or type(skippable) is not bool):
            return False
        self.scene, self.serial, self.skippable = scene, serial, skippable
        return True

    def _current(self, revision, serial):
        return (positive(revision) and revision == self.revision
                and self._roster().epoch == revision and self.scene != 0
                and positive(serial) and serial == self.serial)

    def signal(self, lease, revision, serial, action):
        """The relay supplies the connection's actual Lease object."""
        if not self._current(revision, serial) or self.skip:
            return False
        bit = self.party._bit(lease)
        if not (bit & self._roster().ready):
            return False
        if action == "ready":
            self.acks[bit] = lease
        elif (action == "skip" and self.skippable and self.start
              and self.acks.get(bit) is lease):
            self.votes[bit] = lease
        else:
            return False
        return True

    def _mask(self, records):
        return sum(bit for bit, lease in records.items()
                   if self.party._bit(lease) == bit)

    def step(self, tick, *, outer_locked, frame=0):
        """Emit once per WORLD tick. frame is the host's native playhead."""
        row = self._roster()
        if (not positive(tick) or tick <= self.last_tick
                or type(frame) is not int or frame < 0
                or type(outer_locked) is not bool):
            raise ValueError("invalid host sample")
        self.last_tick = tick
        audience = row.occupied if self.scene else 0
        ready = self._mask(self.acks) & row.ready
        votes = self._mask(self.votes) & ready
        if audience and ready == audience:
            if not self.start:
                self.start = tick
            if self.skippable and votes == audience:
                self.skip = True
        phase = ("idle" if not self.scene else "skipping" if self.skip
                 else "playing" if self.start else "waiting")
        return dict(session=self.session, revision=self.revision, tick=tick,
                    scene=self.scene, serial=self.serial, phase=phase,
                    start=self.start, frame=frame if self.start else 0,
                    audience=audience, ready=ready, votes=votes,
                    skippable=self.skippable, held=bool(self.scene),
                    control_epoch=2 * self.serial - int(bool(self.scene)),
                    revive_blocked=bool(self.scene) or outer_locked)

    def accepts_input(self, lease, revision, control_epoch):
        return (not self.scene and type(control_epoch) is int
                and control_epoch == 2 * self.serial and revision == self.revision
                and self.party.accepts_input(lease, revision))

    def finish(self, revision, serial):
        """Host terminal callback only. Never release an encounter token here."""
        if not self._current(revision, serial):
            return False
        self.scene = self.start = 0
        self.skippable = self.skip = False
        self.acks.clear()
        self.votes.clear()
        return True
