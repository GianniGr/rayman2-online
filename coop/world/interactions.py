"""One host loop owns a World for the current map. Python 3.8+."""


def natural(n):
    return type(n) is int and n >= 0


def mask(n):
    return natural(n) and n <= 15


class World:
    def __init__(self, session, map_revision, switches, plates, doors, awards,
                 earned=()):
        # Trusted map data. Each door requires all its named inputs.
        if not ((type(session) is str and session) or
                (type(session) is int and session > 0)) or not natural(map_revision):
            raise ValueError("invalid scope")
        self.session, self.revision, self.tick = session, map_revision, -1
        self.switches = dict(switches)  # initial absolute states
        self.minimum = dict(plates)     # distinct living seats per plate
        self.plates = dict.fromkeys(self.minimum, 0)
        self.rules = {d: tuple(ids) for d, ids in doors.items()}
        self.awards = dict(awards)     # door -> campaign unlock ID
        self.unlocks = set(earned)
        inputs = self.switches.keys() | self.plates.keys()
        if (self.switches.keys() & self.plates.keys()
                or any(type(v) is not bool for v in self.switches.values())
                or any(not natural(n) or not 1 <= n <= 4 for n in self.minimum.values())
                or any(not ids or set(ids) - inputs for ids in self.rules.values())
                or self.awards.keys() - self.rules.keys()
                or any(type(k) is not str or not k for k in
                       inputs | self.rules.keys() | set(self.awards.values()) | self.unlocks)):
            raise ValueError("invalid map rules")
        self.checkpoint()

    def _doors(self):
        active = {k for k, on in self.switches.items() if on}
        active.update(k for k, bits in self.plates.items()
                      if bin(bits).count("1") >= self.minimum[k])
        return {k: all(i in active for i in ids) for k, ids in self.rules.items()}

    def step(self, session, map_revision, tick, playable, changes, contacts):
        """One host sample. Return new unlocks, or None for a stale frame."""
        if (session != self.session or not natural(map_revision)
                or map_revision != self.revision or not natural(tick)
                or tick <= self.tick):
            return None
        if (not mask(playable) or contacts.keys() != self.plates.keys()
                or not all(mask(v) for v in contacts.values())
                or changes.keys() - self.switches.keys()):
            raise ValueError("bad host sample")
        # Host resolves competing uses before this call. Never toggle on retry.
        updated = self.switches.copy()
        for key, (seat, on) in changes.items():
            if not natural(seat) or not 1 <= seat <= 4 or type(on) is not bool:
                raise ValueError("bad switch event")
            if playable & (1 << (seat - 1)):
                updated[key] = on
        occupied = {k: bits & playable for k, bits in contacts.items()}
        self.tick, self.switches, self.plates = tick, updated, occupied
        opened = self._doors()
        new = {item for d, item in self.awards.items() if opened[d]} - self.unlocks
        self.unlocks.update(new)
        return sorted(new)

    def checkpoint(self):
        self._saved = self.switches.copy()

    def rollback(self, map_revision, tick):
        if not natural(map_revision) or map_revision <= self.revision or not natural(tick):
            raise ValueError("restore requires a new map revision")
        self.revision, self.tick = map_revision, tick
        self.switches = self._saved.copy()
        self.plates = dict.fromkeys(self.minimum, 0)

    def baseline(self):
        if self.tick < 0:
            raise RuntimeError("wait for the first complete host sample")
        return dict(session=self.session, map_revision=self.revision, tick=self.tick,
                    switches=self.switches.copy(), plates=self.plates.copy(),
                    doors=self._doors(), unlocks=sorted(self.unlocks))
