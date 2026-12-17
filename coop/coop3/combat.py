"""One host simulation loop per map revision. No network input."""
from dataclasses import dataclass
from fractions import Fraction
from math import ceil, isfinite
from typing import NamedTuple, Optional


def positive(n):
    return type(n) is int and n > 0


def vector(v):
    return (type(v) is tuple and len(v) == 3 and
            all(type(x) in (float, int) and -3.4e38 <= x <= 3.4e38
                and isfinite(x) for x in v))


class Stamp(NamedTuple):
    session: int
    revision: int
    tick: int
    sequence: int


@dataclass(frozen=True, order=True)
class Actor:
    uid: int
    spawn: int
    seat: int = 0
    generation: int = 0

    def __post_init__(self):
        if not (positive(self.uid) and positive(self.spawn)
                and type(self.seat) is int and 0 <= self.seat <= 4
                and type(self.generation) is int and self.generation >= 0
                and bool(self.seat) == bool(self.generation)):
            raise ValueError("invalid actor or seat generation")


class Roster(NamedTuple):
    # Four lease generations in seat order. Zero means absent.
    generations: tuple
    locked: bool = False


class Enter(NamedTuple):
    actor: Actor
    caps: tuple  # one player maximum or four enemy maxima by party size
    hp: Optional[int] = None


class Shot(NamedTuple):
    actor: Actor
    owner: Actor
    target: Optional[Actor]
    position: tuple
    velocity: tuple


class Move(NamedTuple):
    actor: Actor
    position: tuple
    velocity: tuple


class Despawn(NamedTuple):
    actor: Actor


class Health(NamedTuple):
    victim: Actor
    before: int
    after: int
    source: Optional[Actor] = None  # direct actor, shot, or unknown


class Life(NamedTuple):
    actor: Actor
    hp: int
    maximum: int


class Result(NamedTuple):
    stamp: Stamp
    owner: Optional[Actor] = None
    damage: int = 0
    defeated: bool = False
    reward: Optional[tuple] = None


class Frame(NamedTuple):
    stamp: Stamp
    participants: int
    lives: tuple
    shots: tuple


class Combat:
    def __init__(self, session, revision, authority):
        if not (positive(session) and positive(revision) and type(authority) is object):
            raise ValueError("use positive IDs and a private object()")
        self._authority = authority
        self._scope = (session, revision)
        self._stamp = None
        self._leases = (0,) * 4
        self._peak = self._leases
        self._locked = False
        self._size = 1
        self._latest = {}
        self._active = {}
        self._lives = {}
        self._caps = {}
        self._fractions = {}
        self._shots = {}

    def snapshot(self):
        if self._stamp is None:
            return None
        mask = sum(1 << i for i, g in enumerate(self._leases) if g)
        return Frame(self._stamp, mask, tuple(sorted(self._lives.values())),
                     tuple(sorted(self._shots.values())))

    def apply(self, authority, stamp, event):
        """Return Result for accepted events. A host sequence is consumed once."""
        if (authority is not self._authority or type(stamp) is not Stamp
                or not all(map(positive, stamp)) or stamp[:2] != self._scope):
            return None
        if self._stamp and (stamp.tick < self._stamp.tick
                            or stamp.sequence <= self._stamp.sequence):
            return None
        self._stamp = stamp
        if type(event) is Health:
            return self._health(event)
        if type(event) is Roster:
            ok = self._roster(event)
        elif type(event) in (Enter, Shot, Move, Despawn) and type(event.actor) is Actor:
            ok = self._entity(event)
        else:
            return None
        return Result(stamp) if ok else None

    def _roster(self, event):
        gs = event.generations
        if (type(gs) is not tuple or len(gs) != 4 or type(event.locked) is not bool
                or any(type(g) is not int or g < 0 for g in gs)):
            return False
        for g, current, peak in zip(gs, self._leases, self._peak):
            if g and g != current and (g <= peak or (self._locked and event.locked)):
                return False
        for a in list(self._lives):
            if a.seat and gs[a.seat - 1] != a.generation:
                self._remove(a)
        self._peak = tuple(map(max, gs, self._peak))
        self._leases, self._locked = gs, event.locked
        self._size = max(1, sum(bool(g) for g in gs))
        for a in self._lives:
            if not a.seat:
                maximum = self._caps[a][self._size - 1]
                # Always round from the last real HP observation.
                hp = ceil(self._fractions[a] * maximum)
                self._lives[a] = Life(a, hp, maximum)
        return True

    def _alive(self, a):
        return type(a) is Actor and a in self._lives and self._lives[a].hp > 0

    def _clear_shots(self, a):
        for key, shot in list(self._shots.items()):
            if a in (shot.owner, shot.target):
                self._remove(key)

    def _remove(self, a):
        del self._active[a.uid]
        if a in self._shots:
            del self._shots[a]
        else:
            self._clear_shots(a)
            del self._lives[a], self._caps[a], self._fractions[a]

    def _entity(self, event):
        a = event.actor
        if type(event) is Despawn:
            if self._active.get(a.uid) != a:
                return False
            self._remove(a)
            return True
        if type(event) in (Move, Shot):
            if not (vector(event.position) and vector(event.velocity)):
                return False
        if type(event) is Move:
            shot = self._shots.get(a)
            if shot is None:
                return False
            self._shots[a] = shot._replace(position=event.position, velocity=event.velocity)
            return True
        if a.uid in self._active or a.spawn <= self._latest.get(a.uid, 0):
            return False
        if type(event) is Shot:
            if a.seat or not self._alive(event.owner):
                return False
            if event.target is not None and not self.allows(event.owner, event.target):
                return False
            self._shots[a] = event
        else:
            caps = event.caps
            if (type(caps) is not tuple or len(caps) != (1 if a.seat else 4)
                    or not all(positive(n) and n <= 255 for n in caps)
                    or tuple(sorted(caps)) != caps):
                return False
            if a.seat and (self._leases[a.seat - 1] != a.generation
                           or any(x.seat == a.seat for x in self._lives)):
                return False
            maximum = caps[0 if a.seat else self._size - 1]
            hp = maximum if event.hp is None else event.hp
            if not positive(hp) or hp > maximum:
                return False
            self._lives[a] = Life(a, hp, maximum)
            self._caps[a] = caps
            self._fractions[a] = Fraction(hp, maximum)
        self._active[a.uid] = a
        self._latest[a.uid] = a.spawn
        return True

    def allows(self, source, victim):
        """Check before a native combat reaction. Never infer an attacker from aim."""
        if type(source) is not Actor or not self._alive(victim):
            return False
        shot = self._shots.get(source)
        if shot and shot.target is not None and shot.target != victim:
            return False
        owner = shot.owner if shot else source
        return self._alive(owner) and bool(owner.seat) != bool(victim.seat)

    def _health(self, event):
        victim, before, after, source = event
        if not self._alive(victim):
            return None
        life = self._lives[victim]
        if (not positive(before) or before != life.hp or type(after) is not int
                or not 0 <= after <= life.maximum or after == before):
            return None
        owner = reward = None
        if after > before:
            if source is not None:
                return None
        elif source is None:
            if victim.seat:
                return None
        else:
            if not self.allows(source, victim):
                return None
            shot = self._shots.get(source)
            owner = shot.owner if shot else source
            if shot:
                self._remove(source)
        self._lives[victim] = Life(victim, after, life.maximum)
        self._fractions[victim] = Fraction(after, life.maximum)
        if after == 0:
            self._clear_shots(victim)
            if owner and owner.seat:
                reward = self._scope + (victim.uid, victim.spawn)
        return Result(self._stamp, owner, max(0, before - after), after == 0, reward)
