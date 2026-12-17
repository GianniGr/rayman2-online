"""Host-side coordination for one map epoch, independent of the wire format."""
from net.party import Party
from net.flow import Flow
from .combat import Combat, Health, Roster, Stamp
from .recovery import HostStream, Scope


class Session:
    def __init__(self, session, level, exits, capacity=4):
        self.party = Party(capacity)
        self.flow = Flow(self.party, session, level, exits)
        self.session = session
        self.authority = object()
        self.combat = Combat(session, self.revision, self.authority)
        self.leases = {}
        self.streams = {}
        self.paused = self.watching = self.rejoin = self.tick = self.seq = 0
        self.control = 0
        self.regroup = 0
        self.collected = {}
        self.unlocks = set()
        self.yellow = 0
        self._checkpoint = None

    @property
    def revision(self):
        return self.party.snapshot().epoch

    def _active(self, lease):
        return self.party._bit(lease) if self.flow.director.revision == self.revision else 0

    def join(self):
        if self.flow.pending or self.revision != self.flow.director.revision:
            return None
        lease = self.party.join()
        if lease:
            self.leases[lease.seat] = lease
            if self.flow.token:
                self.watching |= self._active(lease)
        return lease

    def leave(self, lease):
        bit = self._active(lease)
        if not bit or not self.party.leave(lease):
            return False
        self.leases.pop(lease.seat)
        self.streams.pop(lease.seat, None)
        self.paused &= ~bit
        self.watching &= ~bit
        self.rejoin &= ~bit
        self.regroup &= ~bit
        return True

    def ready(self, lease, revision):
        return bool(self._active(lease)) and self.party.ready(lease, revision)

    def pause(self, lease, revision, enabled):
        bit = self._active(lease)
        if (revision != self.revision or not bit or type(enabled) is not bool
                or not bit & self.party.snapshot().ready):
            return False
        self.paused = self.paused | bit if enabled else self.paused & ~bit
        self.streams.pop(lease.seat, None)
        return True

    def death(self, lease):
        # Native host callback only. A spectator has no killable avatar.
        bit = self._active(lease)
        if not bit or bit & (self.watching | self.rejoin):
            return False
        self.regroup &= ~bit
        self.streams.pop(lease.seat, None)
        return self.party.set_dead(lease, self.revision, True)

    def revived(self, lease):
        # After confirmed placement, never on a client ready packet.
        bit = self._active(lease)
        if (not bit or self.flow.token or self.flow.director.scene or self.flow.pending
                or self._wiped() or not self.party.snapshot().ready & bit):
            return False
        self.rejoin &= ~bit
        return self.party.set_dead(lease, self.revision, False)

    def begin_boss(self, token):
        row = self.party.snapshot()
        if row.loading or not row.playable or self.rejoin or self._wiped():
            return False
        if not self.flow.begin(row.epoch, 2, token):
            return False
        self.regroup = row.playable
        self.streams.clear()
        return True

    def placed(self, lease, token):
        bit = self._active(lease)
        if not bit & self.regroup or token != self.flow.token:
            return False
        self.regroup &= ~bit
        return True

    def _wiped(self):
        row = self.party.snapshot()
        participants = row.occupied & ~(self.watching | self.rejoin)
        # A late joiner has no avatar until the encounter ends. If every
        # participant disconnects, no one can finish it for the spectators.
        if self.flow.token and self.watching and not participants:
            return True
        return bool(participants) and (participants & row.dead) == participants

    def phase(self, token, sequence, phase, finished=False):
        # A terminal event may arrive during the outro. The scene still
        # blocks control and placement until its own finish callback.
        if self.regroup or self._wiped():
            return False
        if not self.flow.encounter(self.revision, token, sequence, phase, finished=finished):
            return False
        if finished:
            self.rejoin |= self.watching
            self.watching = 0
        return True

    def exit(self, lease, destination, entry):
        # Triggered by an observed portal crossing, never a packet destination.
        bit = self._active(lease)
        if (not bit & self.party.snapshot().playable or self._wiped()
                or bit & (self.watching | self.rejoin | self.paused)):
            return False
        return self.flow.exit(self.revision, destination, entry)

    def sample(self, tick, frame=0):
        row = self.party.snapshot()
        if self._wiped():
            self.flow.pending = ("restore", self.flow.level, None)
            self.flow.terminal = None
        result = self.flow.sample(tick, frame)
        self.tick = tick
        paused = bool(row.occupied and row.occupied == self.paused)
        enabled = result["playable"] & ~(self.paused | self.watching | self.rejoin)
        if self.regroup or paused:
            enabled = 0
        result.update(playable=enabled, paused=self.paused, frozen=paused,
                      watching=self.watching,
                      place=0 if result["scene"]["revive_blocked"] else self.rejoin,
                      regroup=self.regroup)
        # Discard queued controls at a control boundary. The fresh stream
        # requires a new baseline and cannot consume pre-scene input.
        for seat, lease in self.leases.items():
            if not enabled & (1 << (seat-1)):
                self.streams.pop(seat, None)
            elif seat not in self.streams:
                self.control += 1
                scope = Scope(self.session, row.epoch, seat, lease.generation, self.control)
                self.streams[seat] = HostStream(scope)
        # Existing dead participants retain their difficulty share. Joining
        # spectators take part only after the outer fight has ended.
        gens = tuple(self.leases[i].generation if i in self.leases and
                     not self.watching & (1 << (i-1)) else 0 for i in range(1,5))
        self.seq += 1
        ack = self.combat.apply(self.authority, Stamp(self.session,row.epoch,tick,self.seq),
                                Roster(gens, bool(self.flow.token)))
        if ack is None:
            raise RuntimeError("combat and session rosters disagree")
        return result

    def observe_combat(self, event):
        row = self.party.snapshot()
        if (not self.tick or self.flow.pending or isinstance(event, Roster)
                or not row.occupied or self.paused == row.occupied or self._wiped()):
            return None
        self.seq += 1
        return self.combat.apply(self.authority,
            Stamp(self.session,self.revision,self.tick,self.seq), event)

    def _accepts_contact(self, lease):
        bit = self._active(lease)
        return bool(self.tick and not self.flow.pending and not self.regroup
                    and not self.flow.director.scene and bit & self.party.snapshot().playable
                    and not bit & (self.paused | self.watching | self.rejoin))

    def pickup(self, lease, uid, kind, value=1):
        """Only for confirmed server contacts, ordered by host event sequence.
        Feed the resulting state to native setters once. Never count the same
        contact again through an independent native credit path.
        """
        if (not self._accepts_contact(lease) or type(uid) is not int
                or not 1 <= uid <= 65536 or uid in self.collected):
            return False
        if kind == "red":
            state = self.combat.snapshot()
            life = next((v for v in state.lives if v.actor.seat == lease.seat and
                         v.actor.generation == lease.generation), None) if state else None
            if (not life or not 0 < life.hp < life.maximum or
                    type(value) is not int or not 1 <= value <= 255):
                return False
            if not self.observe_combat(Health(life.actor, life.hp,
                                              min(life.maximum, life.hp + value))):
                return False
        elif kind == "yellow":
            if type(value) is not int or not 1 <= value <= 1000:
                return False
            self.yellow += value
        elif kind in ("ability", "mask"):
            if type(value) is not str or not value or len(value) > 64:
                return False
            self.unlocks.add((kind, value))
        else:
            return False
        self.collected[uid] = kind
        return True

    def checkpoint(self, lease, marker):
        if not self._accepts_contact(lease) or type(marker) is not int or marker <= 0:
            return False
        self._checkpoint = (marker, self.yellow, self.collected.copy(), self.unlocks.copy())
        return True

    def recover_rewards(self, marker):
        """Called only after the native restore acknowledges the same marker."""
        if (self.flow.pending != ("restore", self.flow.level, None)
                or not self._checkpoint or self._checkpoint[0] != marker):
            return False
        _, self.yellow, items, unlocks = self._checkpoint
        self.collected, self.unlocks = items.copy(), unlocks.copy()
        return True

    def rewards(self):
        return dict(yellow=self.yellow, items={str(k): v for k,v in self.collected.items()},
                    unlocks=[list(pair) for pair in sorted(self.unlocks)])
