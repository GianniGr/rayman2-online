"""Serve exactly one engine run. Start before the game with a fresh private OSO_DIR."""
import argparse
import asyncio
import ipaddress
import os
import re
import secrets
import time
from collections import OrderedDict, deque
from contextlib import suppress
from functools import lru_cache
from pathlib import Path
from typing import NamedTuple

if __package__:
    from .party import Party
    from .protocol import INPUT, INPUTT, INPUTX, MAX_LINE, MAX_SEQ, PORT, SKIP, VEHICLE_MAPS, frame_key
    from .reconnect import LiveBaseline, _Roster
else:
    from party import Party
    from protocol import INPUT, INPUTT, INPUTX, MAX_LINE, MAX_SEQ, PORT, SKIP, VEHICLE_MAPS, frame_key
    from reconnect import LiveBaseline, _Roster

RELEASE_AFTER = .35
INPUT_AGE = 45  # 750 ms of simulation at 60 Hz. A paused world stays current.
DROP_AFTER = 5.0
PUBLISH_ATTEMPTS = 51
BEFORE_STATE = (b"LIFE", b"CREDIT", b"FLAGS", b"CELLS", b"MAXHP", b"SCENE", b"EGATE",
                b"EXTRA", b"KEYS", b"OWNERS", b"VEHICLE", b"HEADING", b"SAMPLES", b"MOVIE",
                b"AIRDATA")
MOVIE_ACTORS = {b"bast_20": (102,), b"learn_10": (51, 57, 67), b"staff_10": (17,), b"vulca_20": (65,),
                b"glob_20": (63,)}
PAUSE_HEARTBEAT = 2.0
MENU = 32768
JUMP = 16
FIRE = 32
NAME = re.compile(rb"NAME ([A-Za-z0-9 _-]+)\r?")
RESUME = re.compile(rb"RESUME ([0-9a-f]{64})\r?\n")
PACKAGE = re.compile(r"[0-9a-f]{12}-[0-9a-f]{24}")
PACKAGE_JOIN = re.compile(rb"(?:JOIN|RESUME ([0-9a-f]{64})) 1 ([0-9a-f]{12})-([0-9a-f]{24})\r?\n")
HOLD_SECONDS = 8.0
GREETING_DELAY = .35
NO_SKIP = "0 0 - 0 0 0 0 0"


@lru_cache(maxsize=1)
def _input_clock():
    # Older Windows Python versions use coarse GetTickCount64 for monotonic()
    # and a process-relative origin for perf_counter(). Native polls use QPC.
    if os.name != "nt":
        return time.monotonic_ns
    import ctypes
    frequency = ctypes.c_longlong()
    kernel = ctypes.windll.kernel32
    if not kernel.QueryPerformanceFrequency(ctypes.byref(frequency)):
        raise ctypes.WinError()

    def counter():
        ticks = ctypes.c_longlong()
        if not kernel.QueryPerformanceCounter(ctypes.byref(ticks)):
            raise ctypes.WinError()
        return ticks.value * 1_000_000_000 // frequency.value

    return counter


def audit_ns():
    """Monotonic nanoseconds shared with the host's optional input audit."""
    return _input_clock()()


class MailboxFence:
    """Windows byte ranges: 1..4 audit ordering, 5..8 in-flight recovery."""
    def __init__(self, file, slot):
        self.file = file
        self.slot = slot
        self.pending = False
        self.clocked = False

    def supports_clock(self):
        # A new session starts with an empty file. Only a native reader
        # that checks QPC on the actual snapshot opts in, outside lock bytes.
        if not self.clocked:
            self.file.seek(16)
            self.clocked = self.file.read(4) == b"QPC1"
        return self.clocked

    def recovery(self, pending):
        import msvcrt
        if pending == self.pending:
            return
        # A hint only: a native probe already in progress wins this race.
        self.file.seek(self.slot + 4)
        try:
            msvcrt.locking(self.file.fileno(), msvcrt.LK_NBLCK if pending else msvcrt.LK_UNLCK, 1)
        except PermissionError:
            if not pending:
                raise
        else:
            self.pending = pending

    def replace(self, tmp, path):
        import msvcrt
        # A rename can already be visible to CreateFile before replace returns.
        # Stage the bytes outside the lock. Never block the event loop on a
        # reader: contention follows the ordinary busy-mailbox retry path.
        self.file.seek(self.slot)
        fd = self.file.fileno()
        msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
        try:
            tmp.replace(path)
            self.stamp = audit_ns()
        finally:
            msvcrt.locking(fd, msvcrt.LK_UNLCK, 1)


class MovieFrame(NamedTuple):
    tick: int
    token: int
    level: bytes
    line: bytes

    def for_viewer(self, cast):
        # Keep the authoritative row intact for other viewers and baseline replay.
        if not cast and b" CAST " in self.line:
            return self.line.partition(b" CAST ")[0] + (b"\r\n" if self.line.endswith(b"\r\n") else b"\n")
        return self.line

    @property
    def choice(self):
        fields = self.line.split()
        if len(fields) == 7 and fields[3] == b"65":
            return self.token, int(fields[4]), int(fields[5])
        return None


class JanoMenu:
    """Socket-local issued prompts, separate from gameplay and unanimous SKIP."""
    command = re.compile(rb"JANO ([1-9]\d{0,9}) ([1-9]\d{0,9}) ([1-9]\d{0,9}) (\d{1,2})\r?")

    def __init__(self):
        self.enabled = False
        self.issued = deque(maxlen=15)
        self.last = 0
        self.sample = None

    def clear(self):
        self.issued.clear()
        self.sample = None

    def live(self, peer, tick, token, start):
        scene = peer.seats.skip
        return (scene.movie and scene.movie.level == peer.level_record == scene.level
                and scene.movie.choice == (token, start, peer.slot)
                and (tick, token, start, scene.audience_revision) in self.issued
                and tick <= peer.world_tick < tick + 15 and peer.current_frame(tick)
                and peer.current_engine(token) and peer.peers.get(peer.slot) is peer
                and (peer.slot, peer.lease.generation) in scene.audience and not peer.paused)

    def receive(self, peer, line):
        match = self.command.fullmatch(line)
        if not (match and self.enabled and peer.timed and isinstance(peer.seats, LiveSeats)):
            return
        tick, token, start, mask = map(int, match.groups())
        if (self.last < tick and (mask == 64 or not mask & ~35)
                and self.live(peer, tick, token, start)):
            self.last = tick
            self.sample = tick, token, start, mask
            if peer.input_wakeup:
                peer.input_wakeup.set()

    async def write(self, peer, path):
        tick, token, start, mask = self.sample
        self.sample = None
        if self.live(peer, tick, token, start):
            row = f"{token} {start} {peer.lease.generation} {tick} {mask}"
            try:
                await publish(path.with_name(f"jano{peer.slot}.txt"), row, None, attempts=1)
            except PermissionError:
                pass  # Drop a busy sample. Never replay a queued confirmation.


class SceneVotes:
    """One audience and one occurrence of an authoritative host scene."""
    def __init__(self):
        self.pending = None
        self.movie = None
        self.learn_movie = None
        self.state = self.first = self.last = self.token = 0
        self.level = None
        self.audience = ()
        self.audience_revision = 0
        # Every revision since this one was a strict departure from
        # an unissued ballot. Joining or rotating a lease moves the boundary.
        self.departures_since = 0
        self.votes = set()
        self.approved = NO_SKIP
        self.issued = False

    def reset_votes(self):
        self.votes.clear()
        self.approved = NO_SKIP
        self.issued = False
        self.first = self.last + 1

    def refresh(self, peers, seats):
        ready = seats.snapshot().ready
        audience = tuple((slot, peer.lease.generation) for slot, peer in sorted(peers.items())
                         if ready & (1 << (slot-1)) and not peer.link.is_closing())
        if audience != self.audience:
            # A pending ballot may lose viewers while the same scene is
            # playing. Keep only the actual votes of uninterrupted sockets.
            # Never reuse an issued decision (the host may have consumed it),
            # an ending ballot, or votes across a join/lease rotation.
            if (self.token and not self.issued and audience
                    and set(audience) < set(self.audience)
                    and self.level.split()[2].lower() not in (b"end_10", b"staff_10")):
                self.votes.intersection_update(audience)
                self.approved = NO_SKIP  # Discard a candidate still waiting for a rename.
            else:
                self.reset_votes()
                self.departures_since = self.audience_revision + 1
            self.audience = audience
            self.audience_revision += 1
            self.movie = None
        return ready

    def observe(self, kind, tick, line, route, *, split_waypoint=None):
        if self.movie and self.movie.tick != tick:
            self.movie = None
        if kind == b"SCENE":
            self.pending = tick, int(line.split()[2])
        elif kind == b"MOVIE" and route and route.record:
            # Direct campaign observers pass an already delimited row.
            # Stream.poll enforces the terminator before this point on disk.
            if frame_key(line if line.endswith(b"\n") else line + b"\n") != (kind, tick):
                return
            fields = line.split()
            token, actor, start = map(int, fields[2:5])
            if actor == 65 and len(fields) != 7:
                return
            _, first, level, *_ = route.record.split()
            if (self.pending == (tick, token) and int(first) <= token <= start <= tick
                    and actor in MOVIE_ACTORS.get(level.lower(), ())):
                self.movie = MovieFrame(tick, token, route.record, line)
        elif kind == b"STATE":
            self.state = tick
        elif kind == b"WORLD":
            record = route.record if route else None
            token = (self.pending[1] if self.pending and self.pending[0] == self.state == tick
                     and record else 0)
            # Keep guide votes separate from the waypoint and both first
            # rescue variants, even if a companion changes under one token.
            learn_movie = split_waypoint if token else None
            if token and self.movie and self.movie[:3] == (tick, token, record):
                fields = self.movie.line.split()
                if record.split()[2].lower() == b"learn_10" and int(fields[3]) in (51, 57, 67):
                    learn_movie = int(fields[3]), int(fields[4])
            if (not token or token != self.token or self.level != record or self.last + 1 != tick
                    or learn_movie != self.learn_movie):
                self.reset_votes()
                self.first = tick
            self.last, self.token, self.level, self.pending = tick, token, record, None
            self.learn_movie = learn_movie

    def vote(self, peer, tick, token):
        self.refresh(peer.peers, peer.seats)
        voter = (peer.slot, peer.lease.generation)
        if (voter in self.audience and peer.peers.get(peer.slot) is peer
                and peer.scenes and token and token == self.token
                and self.first <= tick <= self.last and tick <= peer.sent_scene_tick
                and peer.level_record == self.level):
            self.votes.add(voter)

    def marker(self, peers, seats, route):
        ready = self.refresh(peers, seats)
        first = getattr(route, "first", 0)
        if (not self.token or not route or route.record != self.level
                or (type(first) is int and first > self.last)):
            self.reset_votes()
        elif (self.approved == NO_SKIP and self.audience and self.votes == set(self.audience)
              and ready == sum(1 << (slot-1) for slot, _ in self.audience)):
            name = self.level.split()[2].decode("ascii")
            ids = " ".join(map(str, seats.identities))
            self.approved = f"{self.last} {self.token} {name} {ready} {ids}"
        return self.approved

    def bound_vote(self):
        """Bind movie decisions to their voters, including reserved resumes."""
        if self.approved == NO_SKIP:
            return None
        if not self.learn_movie and self.approved.split()[2].lower() not in (
                "bast_22", "glob_10", "mine_10",
                "ski_10", "helic_10", "batam_20", "glob_20", "end_10", "staff_10",
                "poloc_10", "poloc_20", "poloc_30", "poloc_40"):
            return None
        voters = dict(self.audience)
        return self.approved + " " + " ".join(str(voters.get(n, 0)) for n in range(1, 5))

    def announce(self, peers):
        """Only report accepted votes for the client's current paired scene."""
        audience = sum(1 << (slot-1) for slot, _ in self.audience)
        voted = sum(1 << (slot-1) for slot, _ in self.votes)
        if voted == audience and audience and not self.issued:
            # The closing socket's input file may still need a neutral write
            # before the native roster can shrink. Defer unanimous feedback.
            return
        for peer in peers.values():
            if not peer.vote_status:
                continue
            if (not self.token or not audience or peer.level_record != self.level
                    or (peer.timed and self.last not in peer.playable)
                    or peer.sent_scene_tick != self.last or not audience & (1 << (peer.slot-1))):
                peer.last_vote_status = None
                continue
            state = (self.token, self.first, self.audience, voted)
            if state != peer.last_vote_status:
                peer.write(b"VOTE %d %d %d %d\n" % (self.last, self.token, audience, voted))
                peer.last_vote_status = state


class HeldSeat(NamedTuple):
    deadline: float
    lease: object
    name: bytes
    keys: tuple
    local: bool


class LiveSeats(_Roster):
    """Lease generations rotate on reconnect. Actor identities survive the hold."""
    def __init__(self, capacity, compatibility=None, *, local_first=False):
        super().__init__(capacity)
        if compatibility is not None and (not isinstance(compatibility, str) or
                                          not PACKAGE.fullmatch(compatibility)):
            raise ValueError("Invalid host compatibility code")
        self.compatibility = compatibility.encode("ascii") if compatibility else None
        self.local_first = local_first
        self.lobby = None
        self.held = {}
        self.waiting = set()
        self.identities = [0] * 4
        self.skip = SceneVotes()

    def expire(self):
        now = time.monotonic()
        for seat, held in list(self.held.items()):
            if now >= held.deadline:
                del self.held[seat]
                self.leave(held.lease)
                self.identities[seat - 1] = 0

    def resume(self, token):
        # At most four seats. Both candidates, if present, refer to one
        # reservation. Claiming either consumes the reservation atomically.
        for seat, held in self.held.items():
            if any(secrets.compare_digest(token, key) for key in held.keys):
                del self.held[seat]
                return held.deadline, held.lease, held.name
        return None

    def release(self, peer):
        peer.cancel_handoff()
        peer.fence = None
        if peer.token:
            lease = self.reserve(peer.lease)
            # If the socket died during delivery of the rotated token, the
            # client might still have only its previous proof. A failed
            # exchange must not renew the original eight-second deadline.
            if peer.unconfirmed:
                deadline, previous = peer.unconfirmed
                keys = (peer.token, previous)
            else:
                deadline, keys = time.monotonic() + HOLD_SECONDS, (peer.token,)
            self.held[lease.seat] = HeldSeat(deadline, lease, peer.name, keys, peer.lobby_local)
            self.expire()
        else:
            if not self.leave(peer.lease):
                raise RuntimeError("Lost connection lease")
            self.identities[peer.slot - 1] = 0

    def driver_state(self, peers):
        # A reserved identity keeps its owner but rotates its input lease.
        ready = self.snapshot().ready
        identities = " ".join(map(str, self.identities))
        presence = f"{ready} {identities}"
        generations = (peers[n].lease.generation if n in peers and ready & (1 << (n-1))
                       else 0 for n in range(1, 5))
        return ready, identities, presence, presence + " " + " ".join(map(str, generations))


def announce_roster(peers):
    """Report socket occupancy only to subscribers. Hero presence is independent."""
    occupied = sorted(slot for slot, p in peers.items() if not p.link.is_closing())
    mask = sum(1 << (slot - 1) for slot in occupied)
    generations = tuple(peers[n].lease.generation if n in occupied else 0
                        for n in range(1, 5))
    for slot in occupied:
        peer = peers[slot]
        if peer.generations is not None and peer.generations != generations:
            peer.reference_base = None
            peer.write(b"GENERATIONS %d %d %d %d\n" % generations)
            peer.generations = generations
        if peer.roster is not None and peer.roster != mask:
            # A closing socket can leave the voting audience one poll before
            # ROSTER. The client clears its prompt on ROSTER; repeat the
            # current feedback after it.
            peer.last_vote_status = None
            peer.write(f"ROSTER {mask}\n".encode("ascii"))
            peer.roster = mask
            for seat in occupied:
                peer.write(peers[seat].name_record())


def legacy_world(line, keep_interactions=False):
    """Filter pose extensions before WREF; keep byte interactions for DETAILS viewers."""
    if keep_interactions and b",ptizetre" not in line:
        return line
    end = b"\r\n" if line.endswith(b"\r\n") else b"\n"
    parts = line[:-len(end)].split(b" ")
    for i in range(6, len(parts)):
        if parts[i].count(b",") == 9:
            row, detail = parts[i].rsplit(b",", 1)
            if not keep_interactions or len(detail) > 3:
                parts[i] = row
    return b" ".join(parts) + end


@lru_cache(maxsize=1)
def world_reference(previous, current):
    """Only exact matches at the same row can refer to the prior WORLD.

    Both inputs are complete frame_key-validated host records. The cache
    shares one encoding between seats, never the decision to use that base.
    """
    before, after = previous.split(), current.split()
    if not before[6:] or not after[6:] or int(before[1])+1 != int(after[1]):
        return current
    rows = [b"." if index < len(before) and row == before[index] else row
            for index, row in enumerate(after[6:], 6)]
    if b"." not in rows:
        return current
    end = b"\r\n" if current.endswith(b"\r\n") else b"\n"
    wire = b" ".join([b"WREF", after[1], before[1], *after[2:6], *rows]) + end
    return wire if len(wire) < len(current) else current


def life_for_slot(line, slot):
    """Keep the original client format. Match oso_draw_timer's chosen seat."""
    fields = line.split()
    if len(fields) == 4:
        return line
    _, tick, mask, *times = fields
    dead = int(mask)
    if not dead:
        seconds = b"0"
    elif dead & (1 << (slot - 1)):
        seconds = times[slot - 1]
    else:
        seconds = times[(dead & -dead).bit_length() - 1]
    return b"LIFE %s %s %s\n" % (tick, mask, seconds)


class InputEdge(NamedTuple):
    button: int
    seq: int
    mask: int
    source: int
    lease: object
    frame: int
    deadline: float
    heading: int = 0
    received_ns: int = 0


class InputEdges:
    """A bounded pair of real transitions plus the ordinary latest state."""
    def __init__(self, negotiated):
        self.negotiated = negotiated
        self.pending = self.following = None
        self.ready = self.blocked = self.owners = self.keys = self.samples = 0
        self.mask = self.generation = self.seq = 0
        self.backlog_through = 0
        self.ride = self.vehicle = None
        self.ride_start = 0

    def cancel(self):
        self.pending = self.following = None

    def advance(self):
        self.pending, self.following = self.following, None
        if self.pending:
            self.backlog_through = self.pending.frame

    def observe(self, peer, kind, tick, line):
        # A seat can be alone in the world. Other seats need not subscribe.
        if kind == b"OWNERS":
            owner = int(line.split()[peer.slot + 1])
            if owner and owner == peer.seats.identities[peer.slot - 1]:
                self.owners = tick
                return
        elif kind == b"KEYS":
            self.mask = int(line.split()[peer.slot + 1])
            self.keys = tick
            return
        elif kind == b"SAMPLES":
            index = 2 * peer.slot
            self.generation, self.seq = map(int, line.split()[index:index + 2])
            self.samples = tick
            return
        elif kind == b"VEHICLE":
            # Only the role and vehicle identity matter, not pose or animation.
            identity = tuple(map(int, line.split()[2:9]))
            pilot, _, riders = identity[4:]
            if pilot == peer.slot or riders & (1 << (peer.slot - 1)):
                self.vehicle = tick, identity[:6]
            return
        elif kind in (b"LIFE", b"SCENE", b"EGATE"):
            value = int(line.split()[2])
            if not (value & (1 << (peer.slot - 1)) if kind == b"LIFE" else value):
                return
        elif kind == b"WORLD":
            ride = self.vehicle[1] if self.vehicle and self.vehicle[0] == tick else None
            self.vehicle = None
            if ride != self.ride:
                self.ride, self.ride_start = ride, tick
                self.cancel()
            if ride and (ride[3] != 2 or ride[4] != peer.slot
                         or ride[5] != peer.seats.identities[peer.slot - 1]):
                self.blocked = tick  # crash, passenger or foreign pilot
            if (tick == self.owners == self.keys == self.samples and tick > self.blocked
                    and tick == peer.state_tick and tick != peer.unpaired_tick):
                self.ready = tick
                p = self.pending or self.following
                if (p and self.generation == p.lease.generation and self.seq == p.seq
                        and self.mask == p.mask and peer.published_inputs.get(p.seq) == p.source):
                    self.pending = None
                    # The other half can go straight out as the current
                    # command. Pin it only if a third edge overtakes it.
                    if self.following is p:
                        self.following = None
                    elif self.following and self.following.seq != peer.seq:
                        if peer.mask == self.following.mask:
                            self.following = None  # a newer equivalent state wins
                        else:
                            self.advance()
                elif (p and tick == self.backlog_through + 1 and (self.mask ^ p.mask) & p.button
                      and self.generation == p.lease.generation and 0 < self.seq < p.seq
                      and peer.current_engine(peer.published_inputs.get(self.seq, 0))):
                    # Several queued frames can arrive after the write while
                    # all still report an older command from this same seat.
                    # A gap, unknown sequence or changed lease breaks the chain.
                    self.backlog_through = tick
                return
        else:
            return
        self.cancel()
        self.ready = 0
        self.blocked = tick

    def sampled(self, peer, now):
        return (self.generation == peer.lease.generation
                and peer.current_frame(peer.published_inputs.get(self.seq, 0))
                and not peer.released and now - peer.last < RELEASE_AFTER)

    def submit(self, peer, seq, mask, now, heading=0):
        if (not self.ready or self.ready != peer.world_tick or peer.sample_tick <= self.blocked
                or peer.sample_tick < self.ride_start or mask & MENU):
            self.cancel()
            return
        if not self.pending and self.following:
            self.advance()
        p = self.pending
        if p:
            # Neither a repeat nor the opposite edge restarts the deadline.
            # A release can also press the other action, or end a moving
            # tap entirely. Never hold a new direction or a safety zero.
            changed = mask ^ p.mask
            paired = (self.negotiated and not self.following and changed & p.button
                      and (self.mask ^ p.mask) & p.button and self.sampled(peer, now)
                      and (not changed & ~(JUMP | FIRE)
                           or not mask and not p.mask & ~(15 | p.button)))
            if ((not changed & ~p.button or paired) and self.live(peer, p)
                    and (self.negotiated or (mask != p.mask and p.seq in peer.published_inputs))):
                if self.negotiated and not self.following and mask != p.mask:
                    self.following = InputEdge(changed & (JUMP | FIRE), seq, mask, peer.sample_tick, peer.lease,
                                               self.ready, now + .050, heading, peer.received_ns)
                return
            self.cancel()
        button = (peer.mask ^ mask) & (JUMP | FIRE)
        if not button:
            return
        # Chords and swaps are one original command, never two fabricated
        # presses. Require a proven starting level for both buttons.
        if button == (JUMP | FIRE):
            if not self.negotiated or self.mask != peer.mask or not self.sampled(peer, now):
                return
        elif not mask & button and not (self.mask & button and self.sampled(peer, now)):
            return
        self.pending = InputEdge(button, seq, mask, peer.sample_tick, peer.lease, self.ready,
                                 now + .050, heading, peer.received_ns)
        self.backlog_through = self.ready

    def live(self, peer, press):
        return (self.pending is press and peer.lease is press.lease and not peer.link.is_closing()
                and time.monotonic() < press.deadline
                and (peer.world_tick - press.frame < 3 or peer.world_tick == self.backlog_through)
                and peer.current_frame(press.source) and peer.sample_tick and not peer.paused
                and peer.seats.accepts_input(press.lease, peer.seats.snapshot().epoch))


class Peer(asyncio.Protocol):
    """Each TCP connection owns only the first free slot until reset."""
    def __init__(self, peers, seats, baseline=None, stream=None, input_wakeup=None, audit=None,
                 input_lock=None):
        self.peers = peers
        self.seats = seats
        self.baseline = baseline
        self.stream = stream
        self.input_wakeup = input_wakeup
        self.input_retries = 0
        self.audit = audit
        self.input_lock = input_lock
        self.fence = None
        self.received_ns = 0
        self.released = False
        self.input_reason = "OK"
        self.timed = False
        self.headings = False
        self.heading = 0
        self.input_tick = self.world_tick = 0
        self.samples = False
        self.edges = None
        self.sample_tick = self.last_sample = 0
        self.published_inputs = OrderedDict()
        self.playable = deque(maxlen=INPUT_AGE + 1)
        self.jano = JanoMenu()
        self.catch_up = False
        self.credits_resume = False
        self.keys = self.paused = self.pause_updates = False
        self.last_pause = None
        self.next_pause = 0
        self.lease = None
        self.pending = b""
        self.seq = self.mask = 0
        self.state_tick = 0
        self.level_record = None
        self.roster = None
        self.lobby_ready = False
        self.lobby_local = False
        self.generations = None
        self.frame_owners = None
        self.air_owner = self.air_alive = 0
        self.credits = False
        self.flags = False
        self.cells = False
        self.platforms = False
        self.riders = False
        self.health = False
        self.scenes = False
        self.movies = False
        self.movie = None
        self.vote_status = False
        self.last_vote_status = None
        self.sent_scene_tick = 0
        self.gates = False
        self.extra = False
        self.vehicle = False
        self.stopping = False
        self.token = None
        self.unconfirmed = None
        self.greeting = None
        self.completion = False
        self.save_watermark = None
        self.details = self.active = self.cast_poses = False
        self.references = False
        self.reference_base = None
        self.batch = None
        self.unpaired_tick = 0

    def connection_made(self, transport):
        self.link = transport
        # RESUME may arrive after expiry or even on a restarted listener.
        # Never provisionally admit a stale claimant as a brand-new hero.
        # Explicit JOIN avoids the compatibility delay for silent clients.
        if isinstance(self.seats, LiveSeats):
            if len(self.seats.waiting) >= 16:
                self.reject()
                return
            self.seats.waiting.add(self)
            if self.seats.compatibility:
                # Packaged hosts cannot grant seats to silent or legacy callers.
                self.greeting = asyncio.get_running_loop().call_later(5, self.reject, b"TIMEOUT")
            else:
                self.greeting = asyncio.get_running_loop().call_later(GREETING_DELAY, self.admit)
        else:
            self.admit()

    def cancel_handoff(self):
        if self.fence and self.fence.pending:
            self.fence.recovery(False)

    def connection_lost(self, exc):
        self.cancel_handoff()
        if self.greeting:
            self.greeting.cancel()
            self.seats.waiting.discard(self)

    def reject(self, reason=b"FULL"):
        self.stopping = True
        if getattr(self.seats, "compatibility", None):
            self.link.write(b"ERROR " + reason + b"\n")
        else:
            self.link.write(b"FULL\n")
        self.link.close()

    def admit(self, token=None):
        if self.greeting:
            self.greeting.cancel()
            self.greeting = None
            self.seats.waiting.discard(self)
        if self.link.is_closing():
            return
        if isinstance(self.seats, LiveSeats):
            self.seats.expire()
        if token is not None:
            held = self.seats.resume(token)
            if held is None:
                return self.reject(b"RESUME")
            deadline, self.lease, self.name = held
            self.unconfirmed = (deadline, token)
            self.token = secrets.token_hex(32).encode("ascii")
            route = self.baseline.route if self.baseline else None
            entry = getattr(route, "credits", None)
            self.credits_resume = (getattr(route, "level", "").lower() == "staff_10"
                                   and (getattr(entry, "earned", None) == 1
                                        or isinstance(getattr(route, "completion", None), bytes)))
        else:
            if self.pending:
                return self.reject()
            lobby = getattr(self.seats, "lobby", None)
            if lobby and not lobby.started:
                # Keep the last seat free for the launcher PC, even when
                # friends reach the server before its owner opens the game.
                # A dropped guest can still return without a fresh JOIN.
                # A held local seat already reserves space for the owner.
                guests_held = sum(not seat.local for seat in self.seats.held.values())
                if (not lobby.is_local(self.link) and not lobby.owner(self.peers)
                        and len(self.peers) + guests_held >= lobby.capacity-1):
                    return self.reject()
            # Only menu hosts reserve the first seat for the local game.
            # The supervisor connects to the selected interface itself.
            # Admit late guests normally once P1 has sent its first input.
            if (isinstance(self.seats, LiveSeats) and self.seats.local_first
                    and not self.seats.snapshot().ready & 1
                    and self.link.get_extra_info("peername")[0] != self.link.get_extra_info("sockname")[0]):
                return self.reject()
            self.lease = self.seats.join()
            if self.lease is None:
                return self.reject()
            self.name = f"Player {self.lease.seat}".encode("ascii")
            if isinstance(self.seats, LiveSeats):
                self.seats.identities[self.lease.seat - 1] = self.lease.generation
        slot = self.lease.seat
        self.peers[slot] = self
        if getattr(self.seats, "lobby", None):
            self.lobby_local = self.seats.lobby.is_local(self.link)
        self.slot = slot
        self.fence = MailboxFence(self.input_lock, slot) if self.input_lock else None
        self.last = self.window = time.monotonic()
        self.received = 0
        self.link.write(f"ID {slot}\n".encode("ascii"))
        if self.token:
            self.write(b"TOKEN " + self.token + b"\n")
        announce_roster(self.peers)

    def name_record(self):
        return b"NAME %d %s\n" % (self.slot, self.name)

    def replay_baseline(self):
        if self.movies and isinstance(self.seats, LiveSeats):
            self.seats.skip.refresh(self.peers, self.seats)
        self.baseline.replay(self)
        # The request can arrive between STATE and WORLD on disk.
        self.catch_up = self.baseline.pending_tick > self.state_tick

    def data_received(self, data):
        if self.stopping or self.link.is_closing():
            return
        if self.lease is None:
            package = self.seats.compatibility
            if len(self.pending) + len(data) > (113 if package else 73):
                return self.reject(b"PROTOCOL")
            self.pending += data
            if b"\n" in self.pending:
                if package:
                    match = PACKAGE_JOIN.fullmatch(self.pending)
                    if not match:
                        return self.reject(b"PROTOCOL")
                    if match[2] != package[:12]:
                        return self.reject(b"BUILD")
                    if match[3] != package[13:]:
                        return self.reject(b"DATA")
                    self.pending = b""
                    self.link.write(b"COMPAT 1\n")
                    return self.admit(match[1])
                if self.pending in (b"JOIN\n", b"JOIN\r\n"):
                    self.pending = b""
                    return self.admit()
                match = RESUME.fullmatch(self.pending)
                if not match:
                    return self.reject()
                self.pending = b""
                self.admit(match[1])
            return
        if not self.seq and (self.pending + data).startswith(b"RESUME "):
            return self.reject()
        now = time.monotonic()
        if now - self.window >= 1:
            self.received = 0
            self.window = now
        self.received += len(data)
        if (self.received > 4096 or now - self.last >= DROP_AFTER or
                (self.unconfirmed and now >= self.unconfirmed[0])):
            self.cancel_handoff()
            self.link.abort()
            return
        lines = (self.pending + data).split(b"\n")
        self.pending = lines.pop()
        if len(self.pending) > 64:
            self.link.abort()
            return
        for line in lines:
            if len(line) > 64:
                self.link.abort()
                return
            if line in (b"LOBBY READY", b"LOBBY WAIT", b"LOBBY START"):
                lobby = getattr(self.seats, "lobby", None)
                if lobby and not lobby.started and self.peers.get(self.slot) is self:
                    if line == b"LOBBY START":
                        lobby.start(self, self.peers, self.seats.snapshot().ready)
                    else:
                        self.lobby_ready = line == b"LOBBY READY"
                continue
            if line in (b"ACK", b"ACK\r"):
                self.unconfirmed = None
                continue
            if line in (b"TIMED", b"TIMED\r"):
                if not self.timed:
                    self.timed = True
                    self.write(b"TIMED 1\n")
                continue
            if line in (b"HEADING", b"HEADING\r"):
                if self.timed and not self.headings:
                    self.headings = True
                    self.write(b"HEADING 1\n")
                continue
            if line in (b"AIRHUD 1", b"AIRHUD 1\r"):
                if (not self.air_owner and isinstance(self.seats, LiveSeats) and self.active
                        and self.timed and self.roster and self.generations
                        and self.generations[self.slot-1] == self.lease.generation
                        and self.peers.get(self.slot) is self):
                    self.air_owner = self.seats.identities[self.slot-1]
                    self.write(b"AIRHUD 1 %d %d\n" % (self.air_owner, self.lease.generation))
                continue
            if line in (b"SAMPLES", b"SAMPLES\r"):
                self.samples = True
                continue
            if line in (b"JUMPEDGES", b"JUMPEDGES\r"):
                if self.timed and isinstance(self.seats, LiveSeats):
                    if self.edges is None:
                        self.edges = InputEdges(True)
                    else:
                        self.edges.negotiated = True
                continue
            if line in (b"CLAIM", b"CLAIM\r"):
                if not self.token:
                    self.token = secrets.token_hex(32).encode("ascii")
                    self.write(b"TOKEN " + self.token + b"\n")
                continue
            if line in (b"LEAVE", b"LEAVE\r"):
                self.cancel_handoff()
                self.token = None
                self.stopping = True
                self.link.close()
                return
            if line in (b"COMPLETE", b"COMPLETE\r"):
                self.completion = True
                continue
            if line in (b"SAVED", b"SAVED\r"):
                # Only send new commits on this connection, never a notice
                # from a previous connection replayed with the baseline.
                if self.save_watermark is None:
                    self.save_watermark = self.audit_tick()
                continue
            if line in (b"DETAILS", b"DETAILS\r"):
                self.details = True
                continue
            if line in (b"CAST1", b"CAST1\r"):
                self.cast_poses = True
                self.reference_base = None
                continue
            if line in (b"WREF", b"WREF\r"):
                self.references = True
                self.reference_base = None
                continue
            if line in (b"ACTIVE", b"ACTIVE\r"):
                self.active = True
                continue
            if line in (b"ROSTER", b"ROSTER\r") and self.roster is None:
                # Native clients only subscribe after accepting the token.
                self.unconfirmed = None
                self.roster = 0
                if getattr(self.seats, "lobby", None):
                    self.seats.lobby.heartbeat = 0
                announce_roster(self.peers)
                continue
            if line in (b"CREDITS", b"CREDITS\r"):
                self.credits = True
                continue
            if line in (b"FLAGS", b"FLAGS\r"):
                self.flags = True
                continue
            if line in (b"CELLS", b"CELLS\r"):
                self.cells = True
                continue
            if line in (b"PLATFORMS", b"PLATFORMS\r"):
                self.platforms = True
                continue
            if line in (b"RIDERS", b"RIDERS\r"):
                self.riders = True
                continue
            if line in (b"HEALTH", b"HEALTH\r"):
                self.health = True
                continue
            if line in (b"SCENES", b"SCENES\r"):
                self.scenes = True
                continue
            if line in (b"MOVIES", b"MOVIES\r"):
                self.movies = True
                continue
            if line in (b"VOTES", b"VOTES\r"):
                self.vote_status = True
                continue
            if line in (b"GATES", b"GATES\r"):
                self.gates = True
                continue
            if line in (b"JANO1", b"JANO1\r"):
                self.jano.enabled = True
                continue
            if line.startswith(b"JANO "):
                self.jano.receive(self, line)
                continue
            vote = SKIP.fullmatch(line)
            if vote and isinstance(self.seats, LiveSeats):
                tick = int(vote[1])
                # A restoring socket can have the cached SCENE before its
                # first playable pair. A spectator with an owner still votes.
                if (self.current_engine(tick)
                        and (not self.timed or self.unpaired_tick < tick <= self.world_tick)):
                    self.seats.skip.vote(self, tick, int(vote[2]))
                continue
            if line in (b"EXTRA", b"EXTRA\r"):
                self.extra = True
                continue
            if line in (b"VEHICLE", b"VEHICLE\r"):
                self.vehicle = True
                continue
            if line in (b"KEYS", b"KEYS\r"):
                self.keys = True
                continue
            if line in (b"GENERATIONS", b"GENERATIONS\r") and self.generations is None:
                self.generations = ()
                announce_roster(self.peers)
                continue
            if line in (b"PAUSE", b"PAUSE\r"):
                self.pause_updates = True
                continue
            if line in (b"BASELINE", b"BASELINE\r"):
                if self.baseline:
                    # Native subscriptions precede the first heartbeat. An
                    # inactive replay would consume the only terminal pair.
                    if self.credits_resume and self.active:
                        self.catch_up = True
                    else:
                        self.credits_resume = False
                        self.replay_baseline()
                continue
            rename = NAME.fullmatch(line)
            if rename:
                name = rename[1].strip(b" ")
                if 1 <= len(name) <= 15 and name != self.name:
                    self.name = name
                    for peer in self.peers.values():
                        if peer.roster is not None:
                            peer.write(self.name_record())
                continue
            timed = line.startswith(b"INPUTT ")
            extended = timed or line.startswith(b"INPUTX ")
            if timed:
                match = INPUTT.fullmatch(line) if self.timed else None
            else:
                match = (INPUTX if extended else INPUT).fullmatch(line + b"\n")
            if match:
                seq, mask = int(match[1]), int(match[2])
                if self.seq < seq <= MAX_SEQ and mask <= (65535 if extended else 63):
                    heading = 0
                    if timed and match[4] is not None:
                        heading = int(match[4])
                        if not self.headings or not 1 <= heading <= 65536:
                            continue
                    raw_mask, stale = mask, False
                    if self.timed:
                        # The initial legacy heartbeat may already be in flight
                        # while TIMED 1 travels back to the client. It may make
                        # the seat ready, but cannot move a hero or vote pause.
                        tick = int(match[3]) if timed else 0
                        if tick > 0xffffffff:
                            continue
                        if self.fence:
                            self.received_ns = audit_ns()
                        self.sample_tick = 0
                        if tick < self.input_tick or not self.current_frame(tick):
                            stale = True
                            mask = 0
                        else:
                            self.input_tick = tick
                            if (self.samples or self.edges or self.headings) and not (mask & MENU):
                                self.sample_tick = tick
                        if not self.sample_tick:
                            heading = 0
                            self.cancel_handoff()
                        if self.edges:
                            press = self.edges.pending
                            self.edges.submit(self, seq, mask, now, heading)
                            # Publish transitions without waiting for another
                            # Windows timer quantum. Keep a single writer.
                            if self.input_wakeup and (press is not self.edges.pending
                                                      or (mask ^ self.mask) & (JUMP | FIRE)):
                                self.input_wakeup.set()
                    if not self.seq:
                        if not self.seats.ready(self.lease, self.seats.snapshot().epoch):
                            self.link.abort()
                            return
                        self.unconfirmed = None
                        # A ready join can also leave before the next poll.
                        # Record the new audience before processing more input.
                        if isinstance(self.seats, LiveSeats):
                            self.seats.skip.refresh(self.peers, self.seats)
                        if self.credits_resume:
                            self.credits_resume = False
                            if self.catch_up:
                                self.replay_baseline()
                    elif (timed and not stale and self.input_wakeup
                          and (self.released or now - self.last >= RELEASE_AFTER)):
                        # The mailbox can be zero even if the mask didn't change.
                        # Don't wait another timer quantum to resume a live seat.
                        if self.released and self.fence and self.sample_tick and self.published_inputs:
                            self.fence.recovery(True)
                        self.input_wakeup.set()
                    self.paused = bool(mask & MENU)
                    if self.paused:
                        self.jano.clear()
                    self.heading = heading
                    self.seq, self.mask, self.last = seq, 0 if self.paused else mask, now
                    if self.audit:
                        self.input_reason = ("STALE" if stale
                                             else "PAUSE" if self.paused else "OK")
                        self.audit.write(f"RECV {audit_ns()} {self.slot} {self.lease.generation} "
                                         f"{seq} {raw_mask} {self.audit_tick()} {tick if timed else 0} "
                                         f"{self.input_reason}\n")

    def audit_tick(self):
        # Legacy INPUTX peers do not maintain the timed validation window.
        return self.stream.last.get(b"WORLD", 0) if self.stream else self.world_tick

    def current_engine(self, tick):
        first = getattr(self.baseline.route, "first", 0) if self.baseline else 0
        return (tick and (not self.stream or tick > self.stream.base)
                and (type(first) is not int or tick >= first))

    def current_frame(self, tick):
        """Only accept controls based on a playable pair sent to this seat."""
        return (self.current_engine(tick) and self.world_tick - tick <= INPUT_AGE
                and tick in self.playable)

    async def publish_input(self, path, previous, released):
        # A map change, wipe or missing actor can retire a held command before
        # its next heartbeat. This applies to measured idle samples too.
        if (self.timed and (self.paused or self.mask or self.sample_tick)
                and (not self.current_frame(self.input_tick)
                     or (self.edges and self.edges.negotiated and self.input_tick < self.edges.ride_start))):
            self.mask, self.paused, self.sample_tick, self.heading = 0, False, 0, 0
            self.input_reason = "STALE"
        status = (0, 0) if released else (self.seq, self.mask)
        source = self.sample_tick
        heading = self.heading
        press = self.edges.pending if self.edges else None
        if self.edges and (released or not source):
            self.edges.cancel()
            press = None
        if press:
            if not self.edges.live(self, press):
                self.edges.cancel()
                press = None
            elif not self.edges.negotiated and press.seq != self.seq:
                # The older diagnostic protocol allows vetoing an overwrite,
                # never rewriting or reconstructing a superseded command.
                return previous
            else:
                status, source = (press.seq, press.mask), press.source
                heading = press.heading
        # Never change an older engine's two-field mailbox. A validated
        # SAMPLES row from this engine advertises support for the third field.
        if (not released and source and self.stream
                and self.current_engine(self.stream.last.get(b"SAMPLES", 0))):
            status += (self.lease.generation,)
            # Only the current native engine can opt into a fourth field.
            # The angle belongs to the exact input seq, including held taps.
            if (heading and self.stream.last.get(b"HEADING") == self.stream.last[b"SAMPLES"]):
                status += (heading,)
        if status != previous:
            if self.audit:
                # The next command may arrive during a sharing-violation retry.
                reason = (("CLOSED" if self.link.is_closing() else "EXPIRED") if released
                          else "EDGE" if press and self.edges.negotiated and (
                              press.seq != self.seq or press.button == JUMP and press.mask & JUMP)
                          else self.input_reason)
            # Staging itself can take longer than the silence deadline.
            # Recheck at rename, including ordinary (non-jump) heartbeats.
            last = self.last

            def live():
                return (time.monotonic() - last < RELEASE_AFTER
                        and not self.link.is_closing()
                        and (not press or self.edges.live(self, press)))

            clock_ns = None
            if len(status) >= 3 and self.fence and self.fence.supports_clock():
                clock_ns = press.received_ns if press else self.received_ns
            try:
                committed = await publish(path, *status, guard=None if released else live,
                                          attempts=1, clock_ns=clock_ns,
                                          replace=self.fence.replace if self.audit and self.fence else None)
            except PermissionError:
                # Retry from current controls on the next pass. Never
                # stall the other seats or WORLD delivery for this one.
                self.input_retries += 1
                if self.input_retries >= PUBLISH_ATTEMPTS:
                    raise
                return previous
            if not committed:
                return previous
            if self.audit:
                stamp = self.fence.stamp if self.fence else audit_ns()
                self.audit.write(f"COMMIT {stamp} {self.slot} {self.lease.generation} "
                                 f"{status[0]} {status[1]} {self.audit_tick()} "
                                 f"{status[2] if len(status) >= 3 else 0} {reason}\n")
            # A rename may itself have stalled. Log the actual replacement
            # above but don't admit an expired command for a new receipt.
            if len(status) >= 3 and time.monotonic() - last < RELEASE_AFTER:
                self.published_inputs[status[0]] = source
                if len(self.published_inputs) > 256:
                    self.published_inputs.popitem(last=False)
        self.input_retries = 0
        self.released = released
        return status

    def send_pause(self, frozen, now):
        if self.pause_updates and (self.last_pause != frozen or
                                   (frozen and now >= self.next_pause)):
            self.write(b"PAUSE 1\n" if frozen else b"PAUSE 0\n")
            self.last_pause = frozen
            self.next_pause = now + PAUSE_HEARTBEAT

    def send(self, kind, tick, line):
        if self.movie and self.movie[0].tick != tick:
            self.movie = None  # The previous STATE never acquired a WORLD.
        # Fully measured pilots also use the atomic mailbox, but did not
        # request queuing. Protect a published edge from overwrite only;
        # never publish a superseded command for these older subscribers.
        if (self.edges is None and self.timed and self.samples and self.keys and self.headings
                and isinstance(self.seats, LiveSeats)):
            self.edges = InputEdges(False)
        if self.edges:
            press = self.edges.pending
            self.edges.observe(self, kind, tick, line)
            if self.input_wakeup and press and press is not self.edges.pending:
                # The release may already have arrived in the same TCP read.
                self.input_wakeup.set()
        if kind == b"HEADING":
            return  # Native mailbox capability, never a guest acknowledgement.
        if kind == b"SAMPLES":
            if self.samples:
                # Reservation preserves actor identity, but rotates the input
                # lease. A cached snapshot cannot acknowledge a new connection.
                index = 2 * self.slot
                generation, seq = map(int, line.split()[index:index + 2])
                source = self.published_inputs.get(seq, 0)
                if (generation == self.lease.generation and seq >= self.last_sample
                        and self.current_engine(source) and source < tick
                        and self.unpaired_tick != tick):
                    self.last_sample = seq
                else:
                    seq = 0
                self.write(b"SAMPLE %d %d\n" % (tick, seq))
            return
        if kind == b"OWNERS":
            if isinstance(self.seats, LiveSeats):
                # The frame may predate a disconnect, resume or seat replacement.
                # Never give a newcomer a previous player's cached actor.
                ready = self.seats.snapshot().ready
                owners = tuple(map(int, line.split()[2:]))
                self.frame_owners = (tick, owners)
                mask = sum(1 << i for i, owner in enumerate(owners)
                           if owner and owner == self.seats.identities[i])
                if self.active:
                    self.write(b"ACTIVE %d %d\n" % (tick, mask & ready))
                if not (mask & ready & (1 << (self.slot - 1))):
                    # A frame can race the first subscription round trip.
                    # Legacy parsers also use STATE's presence flag to enter play.
                    self.unpaired_tick = tick
            return
        if kind == b"AIRDATA":
            # Never forward the party row. Revalidate even on baseline replay:
            # a resume rotates generation while a replacement also changes owner.
            if (self.air_owner and self.air_alive == tick and self.unpaired_tick != tick
                    and self.frame_owners and self.frame_owners[0] == tick
                    and self.current_engine(tick) and self.peers.get(self.slot) is self
                    and self.seats.accepts_input(self.lease, self.seats.snapshot().epoch)):
                route = self.baseline.route if self.baseline else None
                if route and (not self.level_record or self.level_record != route.record):
                    return
                i = self.slot - 1
                owner, generation, points, limit = map(int, line.split()[2+4*i:6+4*i])
                if (owner == self.air_owner == self.frame_owners[1][i] == self.seats.identities[i]
                        and generation == self.lease.generation):
                    self.write(b"AIR %d %d %d %d %d %d\n" %
                               (tick, self.slot, owner, generation, points, limit))
            return
        if kind == b"ACTIVE":
            return  # Only the relay derives this value from native identities.
        if kind == b"KEYS":
            if self.keys:
                self.write(line)
            return
        if kind == b"EXTRA":
            if self.extra:
                self.write(line)
            return
        if kind == b"VEHICLE":
            if self.vehicle:
                # The supervisor publishes LEVEL before any rows from a new
                # engine. Check its visit boundary on live and cached sends.
                route = self.baseline.route if self.baseline else None
                fields = line.split()
                if route:
                    if not self.level_record or self.level_record != route.record or not self.current_engine(tick):
                        return
                    _, first, level, *_ = self.level_record.split()
                    profile = VEHICLE_MAPS.get(level.lower())
                    if (tick < int(first) or
                            (int(fields[5]) and tuple(map(int, fields[2:5])) != profile)):
                        return
                # A baseline can be older than a reconnect or replacement.
                # Allow the original owner on a new socket, never a new pilot
                # merely occupying the old seat number.
                if isinstance(self.seats, LiveSeats):
                    pilot, owner, riders = map(int, fields[6:9])
                    if pilot:
                        if not self.frame_owners or self.frame_owners[0] != tick:
                            return
                        owners = self.frame_owners[1]
                        members = riders | (1 << (pilot-1))
                        if (owners[pilot-1] != owner or members & ~self.seats.snapshot().ready or
                                any(not val or val != self.seats.identities[i]
                                    for i, val in enumerate(owners) if members & (1 << i))):
                            return
                self.write(line)
            return
        if kind == b"SCENE":
            if self.scenes:
                self.sent_scene_tick = tick
                self.write(line)
            return
        if kind == b"MOVIE":
            # OWNERS already checked this socket's ready identity. A resumed
            # identity still needs a fresh frame under its new lease generation.
            if (self.movies and self.sent_scene_tick == tick and self.frame_owners
                    and self.frame_owners[0] == tick and self.unpaired_tick != tick):
                scene = self.seats.skip
                movie = scene.movie
                if (movie and movie.line == line and movie.level == self.level_record
                        and (self.slot, self.lease.generation) in scene.audience):
                    self.movie = movie, bytearray()
            return
        if kind == b"EGATE":
            if self.gates:
                self.write(line)
            return
        if kind == b"MAXHP":
            if self.health:
                self.write(line)
            return
        if kind == b"FLAGS":
            if self.flags:
                self.write(line)
            return
        if kind == b"CELLS":
            if self.cells:
                self.write(line)
            return
        if kind == b"CREDIT":
            if self.credits:
                self.write(line)
            return
        if kind == b"LIFE":
            if self.air_owner:
                self.air_alive = 0 if int(line.split()[2]) & (1 << (self.slot-1)) else tick
            if self.roster is not None:
                self.write(life_for_slot(line, self.slot))
            return
        # A player joining mid-frame must see the positions before its entities.
        if kind == b"STATE":
            self.catch_up = False
            self.state_tick = tick
            if self.timed and line.split()[5] != b"1":
                self.unpaired_tick = tick
            if self.unpaired_tick == tick and not self.active:
                fields = line.split(b" ")
                fields[5] = b"0"
                line = b" ".join(fields)
        elif tick != self.state_tick:
            return
        if kind == b"PLATFORM":
            if not self.platforms:
                return
            if not self.riders and b",R" in line:
                # Preserve the original six-axis wire for legacy clients,
                # including their first replayed baseline.
                line = re.sub(rb",R[0-9]{1,2}(?= |\r?\n|$)", b"", line)
        if self.movie:
            # Native companions precede STATE. Hold only this viewer's STATE
            # and optional PLATFORM until the validated WORLD closes the pair.
            movie, rows = self.movie
            if kind != b"WORLD":
                rows.extend(line)
                return
            self.movie = None
            scene = self.seats.skip
            if (scene.movie is movie and scene.last == tick and scene.token == movie.token
                    and movie.level == self.level_record == scene.level
                    and self.current_engine(movie.token) and self.unpaired_tick != tick):
                choice = movie.choice
                if not choice or self.jano.enabled:
                    self.write(movie.for_viewer(self.cast_poses))
                    if choice and choice[2] == self.slot and self.timed and not self.paused:
                        self.jano.issued.append((tick, movie.token, choice[1], scene.audience_revision))
            self.write(rows)
        if kind == b"WORLD":
            if self.timed:
                self.world_tick = tick
                if self.unpaired_tick == tick:
                    self.playable.clear()
                    self.jano.clear()
                    self.cancel_handoff()
                    # A re-created actor may retain the connection's lease,
                    # but cannot confirm commands from its previous lifetime.
                    self.published_inputs.clear()
                else:
                    self.playable.append(tick)
            if not self.details or not self.cast_poses:
                line = legacy_world(line, self.details)
            if self.details and self.references:
                # Never store a delta as a base. The first pair, any changed
                # route/engine, a gap and each 60th tick are self-contained.
                base = self.reference_base
                self.reference_base = None
                if self.unpaired_tick != tick:
                    self.reference_base = tick, self.level_record, line
                    if (base and tick % 60 and base[0]+1 == tick and base[1] == self.level_record
                            and self.current_engine(base[0])):
                        line = world_reference(base[2], line)
        self.write(line)

    def notify_completion(self, route, final_tick):
        # A resumed guest may subscribe before BASELINE. Only send after
        # the matching final pair has left the relay's snapshot batch.
        if (self.completion and final_tick and self.state_tick == final_tick
                and self.batch is None and not self.credits_resume
                and self.level_record == route.record and not self.stopping
                and not self.link.is_closing()):
            self.write(route.completion)
            self.completion = False

    def flush_batch(self):
        block, self.batch = self.batch, None
        if block:
            self.write(bytes(block))

    def write(self, line):
        if self.stopping or self.link.is_closing():
            return
        if self.batch is not None:
            if len(self.batch)+len(line) > 16384:
                self.flush_batch()
                if self.link.is_closing():
                    return
                self.batch = bytearray()
            self.batch.extend(line)
            return
        if self.link.get_write_buffer_size() >= 256 * 1024:
            self.link.abort()
        else:
            self.link.write(line)


async def publish(path, seq=0, mask=0, generation=None, heading=None, *, guard=None,
                  attempts=PUBLISH_ATTEMPTS, replace=None, clock_ns=None):
    """Replace atomically. Windows may temporarily hold the old file open."""
    tmp = path.with_suffix(".tmp")
    row = str(seq) if mask is None else f"{seq} {mask}"
    if generation is not None:
        row += f" {generation}"
        if heading is not None:
            row += f" {heading}"
        if clock_ns is not None:
            row += f"@{clock_ns}"
    tmp.write_bytes((row + "\n").encode("ascii"))
    for attempt in range(attempts):
        if guard and not guard():
            return False  # A newer action or deadline won while the file was busy.
        try:
            if replace is None:
                tmp.replace(path)
            else:
                replace(tmp, path)
            return True
        except PermissionError:
            if attempt + 1 == attempts:
                raise
            await asyncio.sleep(.002)


async def poll_inputs(seats, peers, paths, written):
    """One pass of the single mailbox writer, including lease deadlines."""
    seats.expire()
    retry = False
    for slot, peer in list(peers.items()):
        now = time.monotonic()
        age = now - peer.last
        if age >= DROP_AFTER or (peer.unconfirmed and now >= peer.unconfirmed[0]):
            peer.link.abort()
        closed = peer.link.is_closing()
        released = closed or age >= RELEASE_AFTER
        try:
            if peer.jano.sample is not None:
                if released:
                    peer.jano.clear()
                else:
                    await peer.jano.write(peer, paths[slot])
            written[slot] = await peer.publish_input(paths[slot], written[slot], released)
            # Clear on this very pass whether staging was cancelled or the
            # rename itself crossed the deadline. Don't await another timer.
            if not released and time.monotonic() - peer.last >= RELEASE_AFTER:
                written[slot] = await peer.publish_input(paths[slot], written[slot], True)
        finally:
            # Never keep the reader waiting for a retry or the next heartbeat.
            peer.cancel_handoff()
        if peer.input_retries:
            retry = True
        elif closed:
            # Do not reuse the slot until the old controls are cleared.
            peer.stopping = True
            seats.release(peer)
            del peers[slot]
            announce_roster(peers)
    return retry


class Stream:
    def __init__(self, path, base=0):
        self.path = path
        self.root = path.parent
        self.base = base
        self.world_end = None
        self.offset = path.stat().st_size if path.exists() else 0
        self.skipping = False
        self.last = {}
        self.extras = {}
        self.movie_context = None
        self.ballot_frame = None

    def split_waypoint(self, tick, seats, route):
        """Recover only Learn waypoint/rescue vote identity, never a viewer MovieFrame."""
        scene = seats.skip
        frame, self.ballot_frame = self.ballot_frame, None
        if scene.movie or not frame or not route or not route.record:
            return None
        movie, owners = frame
        stamp, row, context = movie
        if (stamp != tick or not context or context[1:] != self.movie_context[1:]
                or not scene.departures_since <= context[0] < scene.audience_revision
                or not scene.audience or route.record != scene.level):
            return None
        token, actor, start = map(int, row.split()[2:5])
        _, first, level, *_ = route.record.split()
        if (level.lower() != b"learn_10" or actor not in (51, 57, 67) or scene.pending != (tick, token)
                or token <= self.base or not int(first) <= token <= start <= tick):
            return None
        ids = tuple(map(int, owners.split()[2:]))
        if all(ids[i-1] and ids[i-1] == seats.identities[i-1] for i, _ in scene.audience):
            return actor, start
        return None

    def at_end(self):
        # A previous pair followed by a partial or rejected line is not a
        # clean boundary. Require a new complete pair for each engine run.
        return (self.path.is_file() and self.world_end == self.offset == self.path.stat().st_size
                and self.last.get(b"WORLD", 0) > self.base
                and self.last.get(b"STATE") == self.last.get(b"WORLD"))

    def poll(self):
        # A partial read can leave a future companion staged, even across
        # an engine restart. Context[1:] is (stream base, first, level);
        # a change of movie audience alone does not invalidate a vehicle.
        for kind in (b"VEHICLE", b"AIRDATA"):
            staged = self.extras.get(kind)
            if staged and (staged[2] or ())[1:] != (self.movie_context or ())[1:]:
                self.extras.pop(kind)
        try:
            with self.path.open("rb") as src:
                src.seek(self.offset)
                for _ in range(64):
                    raw = src.readline(MAX_LINE + 1)
                    if len(raw) <= MAX_LINE and not raw.endswith(b"\n"):
                        break  # reread partial line next time
                    self.offset = src.tell()
                    if self.skipping or len(raw) > MAX_LINE:
                        self.skipping = not raw.endswith(b"\n")
                        continue
                    key = frame_key(raw)
                    if key and key[1] > self.last.get(key[0], 0):
                        # Only an open STATE can receive axes or close a pair.
                        # An orphan WORLD must not evict the last baseline or
                        # advance our cursor beyond the next legitimate frame.
                        if key[0] in (b"PLATFORM", b"WORLD"):
                            if key[1] != self.last.get(b"STATE") or key[1] <= self.last.get(b"WORLD", 0):
                                continue
                        # Optional data belongs only to its matching state.
                        # Holding one record of each type also bounds memory on bad input.
                        if key[0] in BEFORE_STATE:
                            if (key[1] > self.last.get(b"STATE", 0) and
                                    key[1] > self.extras.get(key[0], (0,))[0]):
                                self.extras[key[0]] = key[1], raw, self.movie_context
                            continue
                        if key[0] == b"STATE":
                            # The disk read can split anywhere among the three
                            # companions. Never join two audiences or engines.
                            movie = self.extras.get(b"MOVIE")
                            # Keep one coherent host triple until WORLD, even
                            # when a departure suppresses MOVIE on the wire.
                            self.ballot_frame = None
                            if (movie and movie[0] == key[1] and movie[2] and self.movie_context
                                    and movie[2][1:] == self.movie_context[1:]
                                    and all(kind in self.extras and self.extras[kind][0] == key[1]
                                            and self.extras[kind][2] == movie[2]
                                            for kind in (b"SCENE", b"OWNERS"))
                                    and raw.split()[5] == b"1"):
                                self.ballot_frame = movie, self.extras[b"OWNERS"][1]
                            if movie and movie[0] == key[1] and any(
                                    kind not in self.extras or self.extras[kind][0] != key[1]
                                    or self.extras[kind][2] != self.movie_context
                                    for kind in (b"SCENE", b"OWNERS", b"MOVIE")):
                                self.extras.pop(b"MOVIE")
                            for kind in BEFORE_STATE:
                                record = self.extras.get(kind)
                                if record and record[0] <= key[1]:
                                    self.extras.pop(kind)
                                    if record[0] == key[1]:
                                        self.last[kind] = key[1]
                                        yield kind, key[1], record[1]
                        self.last[key[0]] = key[1]
                        if key[0] == b"WORLD":
                            self.world_end = self.offset
                        yield key[0], key[1], raw
        except (FileNotFoundError, PermissionError):
            return


class RingStream(Stream):
    """Consume ordered 64-tick segments. Only retire closed files after delivery.

    The producer closes N before opening N+1, and waits for N to disappear
    before starting N+8. Reopening an engine mid-segment appends to the same
    numbered file. Existing sessions and unrelated files are never adopted.
    """
    def __init__(self, root, base):
        if type(base) is not int or not 0 <= base < 0xffffffff:
            raise ValueError("Invalid snapshot tick base")
        self.directory = root / "world-ring"
        self.directory.mkdir(exist_ok=False)
        self.index = base // 64
        super().__init__(self.segment(self.index), base)
        self.root = root

    def segment(self, index):
        return self.directory / ("%d.txt" % index)

    def at_end(self):
        # Check for a successor before checking size. Once it exists, the
        # producer has closed the old file and can never append to it again.
        return not self.segment(self.index + 1).exists() and super().at_end()

    def poll(self):
        yield from super().poll()
        successor = self.segment(self.index + 1)
        if not successor.is_file():
            return
        try:
            if self.offset != self.path.stat().st_size:
                return
            boundary = (self.index + 1) * 64
            if self.last.get(b"WORLD") != boundary or self.last.get(b"STATE") != boundary:
                raise RuntimeError("Missing complete snapshot at world segment boundary")
            self.path.unlink()
        except PermissionError:
            return  # A Windows file share may hold the old segment briefly.
        self.path = successor
        self.index += 1
        self.offset = 0
        self.world_end = None


_streams = {}


def drivers_ready(relay):
    """Check the last complete mailbox publication on the relay's event loop."""
    stream = _streams.get(relay)
    return stream is not None and stream.drivers_ready()


async def drain_world(folder, relay, timeout=5, *, stopping=False):
    """After engine exit, wait for the last frame to reach the relay loop."""
    deadline = asyncio.get_running_loop().time() + timeout
    while True:
        if relay.done():
            relay.result()
            raise RuntimeError("Snapshot relay stopped before drain")
        stream = _streams.get(relay)
        if stream is None or stream.root != Path(folder):
            raise ValueError("Expected this session's world relay")
        try:
            if stream.at_end():
                stream.base = stream.last[b"WORLD"]
                return stream.base
        except PermissionError:
            pass
        if asyncio.get_running_loop().time() >= deadline:
            if stopping:
                # A stop during loading need not produce a destination pair.
                return None
            raise RuntimeError("Timed out draining the final world snapshot")
        await asyncio.sleep(.01)


class SessionStatus:
    """Local operator view. No remote text, addresses or reconnect tokens."""
    def __init__(self, required, capacity, report):
        self.required, self.capacity = required, capacity
        self.report = report
        self.last = None
        self.started = False

    def update(self, peers, held, ready, paused, now):
        states = []
        for seat in range(1, self.capacity + 1):
            peer = peers.get(seat)
            if seat in held:
                status = "reserved for reconnect"
            elif not peer or peer.link.is_closing():
                status = "open"
            elif not (ready & (1 << (seat-1))):
                status = "connecting"
            elif now - peer.last >= RELEASE_AFTER:
                status = "waiting for input"
            elif peer.paused:
                status = "pause requested"
            else:
                status = "ready"
            states.append(status)
        active = sum(state in ("ready", "pause requested") for state in states)
        self.started |= active >= self.required
        key = (tuple(states), paused, self.started)
        if key == self.last:
            return
        self.last = key
        if not self.started:
            summary = f"Waiting for players ({active}/{self.required})"
        elif paused:
            summary = "Session paused"
        else:
            summary = f"Players online ({active}/{self.capacity})"
        row = " | ".join(f"P{i} {state}" for i, state in enumerate(states,1))
        try:
            self.report(f"{summary}   {row}")
        except OSError:
            # A closed console pipe must not terminate the hosted world.
            self.report = lambda _: None


class LauncherLobby:
    """Ready votes belong to live connections, never to reusable seat numbers."""
    def __init__(self, capacity, required):
        self.capacity, self.required = capacity, required
        self.started = False
        self.previous = None
        self.heartbeat = 0

    @staticmethod
    def is_local(link):
        return all(link.get_extra_info(key)[0] == "127.0.0.1" for key in ("peername", "sockname"))

    def owner(self, peers):
        return next((p for p in peers.values() if p.lobby_local and not p.link.is_closing()), None)

    def state(self, peers, active):
        owner = self.owner(peers)
        votes = sum(1 << (i-1) for i,p in peers.items() if p.lobby_ready and not p.link.is_closing())
        occupied = sum(1 << (i-1) for i in peers)
        can_start = (owner is not None and len(peers) >= self.required and votes == occupied == active
                     and time.monotonic() - min(p.last for p in peers.values()) < RELEASE_AFTER)
        return owner.slot if owner else 0, votes, int(can_start)

    def start(self, sender, peers, active):
        if self.owner(peers) is sender and self.state(peers, active)[2]:
            self.started = True

    def update(self, peers, active, now):
        if self.started and self.previous is None:
            return
        state = self.state(peers, active)
        if not self.started and state == self.previous and now < self.heartbeat:
            return
        self.heartbeat = now + 2
        self.previous = None if self.started else state
        record = b"LOBBY GO\n" if self.started else b"LOBBY %d %d %d %d\n" % ((self.capacity,) + state)
        for peer in list(peers.values()):
            if peer.roster is not None:
                peer.write(record)


def local_server_tag(kit, compatibility):
    """Only advertise to clients of this installation in this Windows session."""
    import hashlib
    key = os.path.normcase(str(Path(kit).resolve())) + "\0" + compatibility
    return "Local\\RayTogether-" + hashlib.sha256(key.encode("utf-8")).hexdigest()


def lobby_record(port, capacity, slot, peers, started):
    """Local preview only. Match OsoLobby in menu/oso_host_menu.h."""
    live = {i:p for i,p in peers.items() if not p.link.is_closing()}
    votes = sum(1 << (i-1) for i,p in live.items() if p.lobby_ready)
    header = b"RTL1" + port.to_bytes(2, "little") + bytes((capacity, slot, votes, started))
    return header + b"".join((live[i].name[:15] if i in live else b"").ljust(16, b"\0")
                             for i in range(1, 5))


async def serve(root, port=PORT, bind="127.0.0.1", *, ready=None, route=None, capacity=2,
                bounded_world=False, world_base=0, pause_empty=False, status=None, compatibility=None,
                local_first=False, include_loopback=False, local_tag=None, local_slot=0, lobby=None):
    """Run until cancelled. Capacity is the input count supported by the consumer.

    Native capacities above two require an engine with EXTRA support.
    """
    seats = LiveSeats(capacity, compatibility, local_first=local_first)
    seats.lobby = lobby
    baseline = LiveBaseline(route)
    root = Path(root)
    root.mkdir(exist_ok=True, parents=True)
    stream = RingStream(root, world_base) if bounded_world else Stream(root / "world.txt", world_base)
    peers = {}
    paths = {i: root / f"input{i}.txt" for i in range(1, capacity + 1)}
    written = {i: (0, 0) for i in paths}
    party_path = root / "party.txt"
    roster_path = root / "roster.txt"
    pause_path = root / "paused.txt"
    leases_path = root / "leases.txt"
    presence_path = root / "presence.txt"
    drivers_path = root / "drivers.txt"
    skip_path = root / "skip.txt"
    ski_path = root / "ski-vote.txt"
    ski_active = False
    skip = NO_SKIP
    await publish(skip_path, skip, None)
    identities = "0 0 0 0"
    presence = "0 " + identities
    drivers = presence + " " + identities
    await publish(drivers_path, drivers, None)
    await publish(presence_path, presence, None)
    await publish(leases_path, identities, None)
    paused = False
    had_ready = False
    await publish(pause_path, 0, None)
    roster = 0
    await publish(roster_path, roster, None)
    party = 1
    await publish(party_path, party, None)
    for path in paths.values():
        await publish(path)
    loop = asyncio.get_running_loop()
    input_wakeup = asyncio.Event()
    audit = None
    input_lock = None
    address = str(ipaddress.IPv4Address(bind))
    interfaces = address
    if include_loopback and address != "127.0.0.1":
        if not port or address == "0.0.0.0":
            raise ValueError("Dual listening requires a specific address and port.")
        # asyncio binds the whole set before accepting. A conflict on either
        # interface must fail startup rather than publish a partial READY.
        interfaces = [address, "127.0.0.1"]
    announcement = None
    server = await loop.create_server(lambda: Peer(peers, seats, baseline, stream, input_wakeup, audit,
                                                  input_lock),
                                      interfaces, port, backlog=4)
    try:
        audit_dir = os.getenv("OSO_INPUT_AUDIT")
        if audit_dir:
            audit_ns()  # Initialize the clock before the first command.
            audit = (Path(audit_dir) / "relay.input.log").open("a", encoding="ascii", newline="\n")
        if os.name == "nt":
            input_lock = (root / "input.sync").open("w+b", buffering=0)
        published = None

        def ready_for_child():
            # A socket may change during a Windows rename retry or between
            # the last poll and launch. Do not start with the previous lease.
            return (published == (stream.base, seats.driver_state(peers))
                    and not any(p.link.is_closing() for p in peers.values()))

        stream.drivers_ready = ready_for_child
        _streams[asyncio.current_task()] = stream
        address = server.sockets[0].getsockname()[1]
        # Both RayTogether's original bridge and v1 bind loopback before READY.
        # A Windows mapping disappears on process death, unlike a port file.
        if lobby and local_tag and os.name == "nt" and any(
                sock.getsockname()[:2] == ("127.0.0.1", address) for sock in server.sockets):
            import mmap
            record = lobby_record(address, capacity, local_slot, peers, lobby.started)
            announcement = mmap.mmap(-1, len(record), tagname=local_tag)
            announcement[:] = record
            next_preview = 0
        print("READY", address, flush=True)
        if ready:
            ready(address)
        retry_inputs = False
        while True:
            # A normal poll can be delayed by an entire game frame on
            # Windows. Wake early for a transition or its matching host read,
            # without changing the three-tick or 50 ms exposure bounds.
            timer = loop.call_later(.002 if retry_inputs else .005, input_wakeup.set)
            try:
                await input_wakeup.wait()
            finally:
                timer.cancel()
                input_wakeup.clear()
            input_base, published = stream.base, None
            retry_inputs = await poll_inputs(seats, peers, paths, written)
            # A respawn or idle input never changes party difficulty. A joined
            # seat counts after its first accepted heartbeat, until it leaves.
            current = seats.driver_state(peers)
            ready_mask, current_ids, current_presence, current_drivers = current
            if lobby:
                lobby.update(peers, ready_mask, time.monotonic())
            if announcement is not None and time.monotonic() >= next_preview:
                announcement[:] = lobby_record(address, capacity, local_slot, peers, lobby.started)
                next_preview = time.monotonic() + .2
            # One atomic read for native ownership and eligibility. The
            # separate files remain available to older diagnostic readers.
            if drivers != current_drivers:
                await publish(drivers_path, current_drivers, None)
                drivers = current_drivers
            if current_presence != presence:
                await publish(presence_path, current_presence, None)
                presence = current_presence
            if current_ids != identities:
                await publish(leases_path, current_ids, None)
                identities = current_ids
            now = time.monotonic()
            pause_mask = sum(1 << (seat - 1) for seat, p in peers.items()
                             if p.paused and not p.link.is_closing() and now - p.last < RELEASE_AFTER)
            if ready_mask:
                had_ready = True
            frozen = (pause_mask == ready_mask) if ready_mask else (pause_empty and had_ready)
            if frozen != paused:
                await publish(pause_path, int(frozen), None)
                paused = frozen
            if lobby and not lobby.started:
                listing = tuple((i,p.name,p.lobby_ready) for i,p in peers.items())
                if status is not None and listing != status.last:
                    status.last = listing
                    row = " | ".join(f"P{i} {name.decode('ascii')} {'ready' if vote else 'waiting'}"
                                     for i,name,vote in listing)
                    status.report(f"Lobby ({len(listing)}/{capacity})   {row}")
            elif status is not None:
                status.update(peers, seats.held, ready_mask, paused, now)
            for peer in peers.values():
                peer.send_pause(paused, now)
            if ready_mask != roster:
                await publish(roster_path, ready_mask, None)
                roster = ready_mask
            size = max(1, bin(ready_mask).count("1"))
            if size != party:
                await publish(party_path, size, None)
                party = size
            # There is no await between staging the first record and flushing.
            # Combine the rows already available, without waiting for a future
            # WORLD or delaying votes, transfers or another seat's controls.
            # drain_world also retires a wiped engine when LEVEL and the
            # next scene token are unchanged and WORLD ticks are contiguous.
            if seats.skip.last <= stream.base:
                seats.skip.reset_votes()
            seats.skip.refresh(peers, seats)
            stream.movie_context = (seats.skip.audience_revision, stream.base,
                                    getattr(route, "first", None), getattr(route, "level", None))
            for peer in peers.values():
                peer.batch = bytearray()
            for kind, tick, line in stream.poll():
                # Every peer gets the current host map before its first snapshot,
                # including a late join and the first frame after a transition.
                if route:
                    route.observe(kind, tick, line)
                waypoint = stream.split_waypoint(tick, seats, route) if kind == b"WORLD" else None
                seats.skip.observe(kind, tick, line, route, split_waypoint=waypoint)
                baseline.observe(kind, tick, line)
                for peer in peers.values():
                    if peer.credits_resume:
                        continue  # The final frame can race ID and subscriptions.
                    if kind == b"WORLD" and peer.catch_up and baseline.tick == tick:
                        baseline.replay(peer)
                        continue
                    if route and peer.level_record != route.record:
                        peer.level_record = route.record
                        peer.write(route.record)
                    peer.send(kind, tick, line)
            for peer in peers.values():
                peer.flush_batch()
            current_skip = seats.skip.marker(peers, seats, route)
            if current_skip != skip:
                # Either rename can yield to a disconnect, resume or drain.
                # Bind even ordinary decisions to this exact driver snapshot
                # until publication. A rotated lease can keep its owner ID.
                proof = seats.skip.bound_vote()

                def still_current():
                    return (input_base == stream.base and current == seats.driver_state(peers)
                            and seats.skip.marker(peers, seats, route) == current_skip
                            and seats.skip.bound_vote() == proof)

                if proof:
                    if await publish(ski_path, proof, None, guard=still_current):
                        ski_active = True
                    else:
                        current_skip = NO_SKIP
                elif ski_active:
                    await publish(ski_path, NO_SKIP, None)
                    ski_active = False
                if current_skip != NO_SKIP and not await publish(
                        skip_path, current_skip, None, guard=still_current):
                    current_skip = NO_SKIP
                if current_skip == NO_SKIP:
                    if ski_active:
                        await publish(ski_path, NO_SKIP, None)
                        ski_active = False
                    await publish(skip_path, NO_SKIP, None)
                skip = current_skip
                seats.skip.issued = skip != NO_SKIP
            if not retry_inputs:
                published = input_base, current
            if skip == seats.skip.approved:
                seats.skip.announce(peers)
            saved = getattr(route, "saved_tick", None)
            if type(saved) is int and saved:
                for peer in peers.values():
                    if (peer.save_watermark is not None and
                            peer.save_watermark < saved <= peer.world_tick and
                            peer.current_engine(saved) and peer.playable):
                        peer.write(f"SAVED {saved} {route.level}\n".encode("ascii"))
                        peer.save_watermark = saved
            if isinstance(getattr(route, "completion", None), bytes):
                for peer in peers.values():
                    peer.notify_completion(route, stream.last.get(b"WORLD"))
    finally:
        if announcement is not None:
            announcement.close()
        _streams.pop(asyncio.current_task(), None)
        if audit:
            for peer in peers.values():
                peer.audit = None
            audit.close()
        if input_lock:
            for peer in peers.values():
                peer.fence = None
            input_lock.close()
        server.close()
        waiting = list(seats.waiting)
        for pending in waiting:
            pending.greeting.cancel()
            pending.link.close()
        # Send FIN first. Keep reading in-flight heartbeats to avoid a WinSock
        # reset caused by closing a socket with unread data.
        for peer in peers.values():
            # The supervisor can commit during the final drain and cancel
            # this loop before its next poll. Queue the notice before FIN.
            if isinstance(getattr(route, "completion", None), bytes):
                with suppress(OSError):
                    peer.notify_completion(route, stream.last.get(b"WORLD"))
            peer.stopping = True
            if not peer.link.is_closing() and peer.link.can_write_eof():
                with suppress(OSError):
                    peer.link.write_eof()
        if peers:
            await asyncio.sleep(.1)
        for peer in peers.values():
            peer.link.close()
        # Python 3.12+ also waits for buffered writes to drain. A guest that
        # stopped reading must not hold the host open after engine exit.
        try:
            await asyncio.wait_for(server.wait_closed(), 1)
        except asyncio.TimeoutError:
            for peer in [*waiting, *peers.values()]:
                peer.link.abort()
        # A sharing violation in scratch cleanup must not strand guests.
        await publish(pause_path, 0, None)
        await publish(skip_path, NO_SKIP, None)
        if ski_active:
            await publish(ski_path, NO_SKIP, None)
        await publish(roster_path, 0, None)
        await publish(leases_path, "0 0 0 0", None)
        await publish(presence_path, "0 0 0 0 0", None)
        await publish(drivers_path, "0 0 0 0 0 0 0 0 0", None)
        for path in paths.values():
            await publish(path)
        if party != 1:
            await publish(party_path, 1, None)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("port", type=int, nargs="?", default=PORT)
    parser.add_argument("--capacity", type=int, choices=range(1, 5), default=2,
                        help="Relay slots. Native play above two requires an EXTRA-capable build.")
    parser.add_argument("--bind", type=ipaddress.IPv4Address, default="127.0.0.1",
                        help="Default loopback. Use a private LAN or VPN interface for remote players.")
    args = parser.parse_args()
    if not 0 <= args.port <= 65535:
        parser.error("port must be 0..65535")
    try:
        asyncio.run(serve(args.directory, args.port, args.bind, capacity=args.capacity))
    except KeyboardInterrupt:
        pass
