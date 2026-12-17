"""Per-host, per-epoch orchestration. Called exclusively by the engine adapter."""
from .cinematics import Cinematics


class Flow:
    def __init__(self, party, session, level, exits):
        self.party = party
        self.director = Cinematics(party, session)
        self.level = level
        self.exits = frozenset(exits)
        self.token = self.last_token = self.phase = self.event = 0
        self.kind = 0
        self.pending = None
        self.terminal = None

    def _active(self):
        return (self.party.snapshot().epoch == self.director.revision
                and self.pending is None)

    def begin(self, revision, kind, token):
        if (not self._active() or self.token or kind not in (1, 2)
                or revision != self.director.revision
                or type(token) is not int or not self.last_token < token <= 0xffffffff):
            return False
        self.kind, self.token, self.last_token = kind, token, token
        self.phase = self.event = 0
        return True

    def encounter(self, revision, token, sequence, phase, *, finished=False):
        # A phase can repeat. The event sequence must increase even on a loop.
        if (not self._active() or revision != self.director.revision
                or not self.token or self.token != token
                or type(sequence) is not int or sequence <= self.event
                or type(phase) is not int or phase < 0 or type(finished) is not bool
                or self.party.snapshot().wiped):
            return False
        self.phase, self.event = phase, sequence
        if finished:
            self.terminal = (revision, self.kind, token, sequence)
            self.kind = self.token = 0
        return True

    def exit(self, revision, destination, entry):
        # The installed route and the native exit event must both agree.
        r = self.party.snapshot()
        if (not self._active() or revision != r.epoch or self.token
                or self.director.scene or r.loading or not r.playable
                or type(entry) is not bytes or len(entry) != 3
                or (self.level, destination, entry) not in self.exits):
            return False
        self.pending = ("level", destination, entry)
        return True

    def sample(self, tick, frame=0):
        r = self.party.snapshot()
        if r.epoch != self.director.revision:
            raise RuntimeError("retire Flow after begin_load")
        if r.wiped:
            self.pending = ("restore", self.level, None)
            self.terminal = None
        scene = self.director.step(tick, outer_locked=bool(self.token or self.pending),
                                   frame=frame)
        return dict(scene=scene, kind=self.kind, token=self.token, phase=self.phase,
                    event=self.event, terminal=self.terminal, pending=self.pending,
                    playable=0 if self.pending or scene["held"] else r.playable)

    def transition(self):
        # Allocate the new epoch only once. Build a new Flow after staging.
        if self.pending is None or self.party.snapshot().epoch != self.director.revision:
            return None
        if self.party.snapshot().wiped:
            self.pending = ("restore", self.level, None)
        return self.party.begin_load(), self.pending
