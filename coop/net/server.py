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
    from .protocol import guide_pair, LESSON_SITES, LESSON_LEVELS, ACTOR_POSES
    from .reconnect import LiveBaseline as _LiveBaseline, _Roster
else:
    from party import Party
    from protocol import INPUT, INPUTT, INPUTX, MAX_LINE, MAX_SEQ, PORT, SKIP, VEHICLE_MAPS, frame_key
    from protocol import guide_pair, LESSON_SITES, LESSON_LEVELS, ACTOR_POSES
    from reconnect import LiveBaseline as _LiveBaseline, _Roster

RELEASE_AFTER = .35
INPUT_AGE = 45  # 750 ms of simulation at 60 Hz. A paused world stays current.
DROP_AFTER = 5.0
PUBLISH_ATTEMPTS = 51
BEFORE_STATE = (b"LIFE", b"CREDIT", b"FLAGS", b"CELLS", b"MAXHP", b"SCENE", b"EGATE",
                b"EXTRA", b"KEYS", b"OWNERS", b"VEHICLE", b"HEADING", b"SAMPLES", b"MOVIE",
                b"AIRDATA", b"FIRE1", b"LESSON1", b"JOINUP")
MOVIE_ACTORS = {b"bast_20": (102,), b"learn_10": (51, 57, 67), b"staff_10": (17,), b"vulca_20": (61, 65),
                b"glob_20": (63,), b"ski_10": (55,)}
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
PAGE_ALONE = 3600  # a page that nobody turns, in ticks; see shared/play/voters.py
PAGE_NOBODY = 300  # and with nobody in play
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

    listed = False

    def supports_taps(self):
        # The game says itself that it reads the list under the first row.
        if not self.listed and self.supports_clock():
            self.file.seek(20)
            self.listed = self.file.read(4) == b"TAP1"
        return self.listed

    dated = False

    def supports_roles(self):
        # The game reads the last line, S and the pictures. See shared/play/rolekeys.py.
        if not self.dated and self.supports_clock():
            self.file.seek(24)
            self.dated = self.file.read(4) == b"ROL1"
        return self.dated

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


class RescueRequest:
    """One explicit, short-lived relocation request from this connection."""
    pattern = re.compile(rb"RESCUE ([1-9]\d{0,9}) ([1-9]\d{0,9}) ([0-4]) (0|[1-9]\d{0,9})\r?")

    def __init__(self):
        self.pending = None
        self.last = self.after = self.check = self.source = 0
        self.placement = False
        self.posted = False

    @staticmethod
    def valid(peer, request):
        visit, tick, target, generation = request
        route = peer.baseline.route if peer.baseline else None
        if (not route or not route.record or route.record != peer.level_record or
                route.first != visit or not peer.timed or not peer.current_frame(tick) or
                not peer.generations or not peer.active or peer.stopping or peer.paused or
                peer.seats.skip.token or peer.world_tick - tick > 24 or target == peer.slot or
                (not target and generation) or (target and not generation)):
            return False
        ready = peer.seats.snapshot().ready
        for seat, lease in ((peer.slot, peer.lease.generation), (target, generation)):
            if not seat:
                continue
            p = peer.peers.get(seat)
            if (not p or p.stopping or p.link.is_closing() or not (ready & (1 << (seat-1))) or
                    p.lease.generation != lease or peer.generations[seat-1] != lease or
                    (seat == peer.slot and p is not peer)):
                return False
        return True

    def receive(self, peer, line):
        match = self.pattern.fullmatch(line)
        if not match or not isinstance(peer.seats, LiveSeats):
            return
        request = tuple(map(int, match.groups()))
        tick = request[1]
        now = time.monotonic()
        if self.pending or tick <= self.last or now < self.after:
            return
        self.after = now + 1.0
        if (tick != self.source or now - peer.last >= RELEASE_AFTER or
                max(request) > 0xffffffff or not self.valid(peer, request)):
            peer.write(b"RESCUED %d 0\n" % tick)
            return
        self.last = tick
        self.pending = request
        self.posted = False
        self.check = 0
        if peer.input_wakeup:
            peer.input_wakeup.set()

    @staticmethod
    def retire(seats, mailbox):
        try:
            mailbox.unlink()
        except FileNotFoundError:
            pass
        except OSError:
            seats.rescue_cleanup.add(mailbox)
            return
        seats.rescue_cleanup.discard(mailbox)

    async def poll(self, peer, path, released):
        visit, tick, target, generation = self.pending
        now = time.monotonic()
        prefix = f"{visit} {tick} {peer.lease.generation}"
        mailbox = path.with_name(f"rescue{peer.slot}.txt")
        if released:
            if self.posted:
                self.retire(peer.seats, mailbox)
            self.pending = None
            return
        success = placed = 0
        if not self.posted:
            if self.valid(peer, self.pending) and now < self.after:
                row = f"{prefix} {target} {generation}"
                try:
                    await publish(mailbox, row, None, attempts=1)
                except OSError:
                    pass
                else:
                    peer.seats.rescue_cleanup.discard(mailbox)
                    self.posted = True
                    return
        else:
            if now < self.check:
                return
            self.check = now + .04
            try:
                with path.with_name(f"rescued{peer.slot}.txt").open("rb") as f:
                    ack = f.read(80)
            except OSError:
                ack = b""
            # A matching prefix alone could be a truncated publication.
            # Only the native success record supplies a placement clock.
            route = peer.baseline.route if peer.baseline else None
            if (now < self.after + 1 and route and route.first == visit and
                    route.record and route.record == peer.level_record and not peer.stopping and
                    peer.generations and peer.generations[peer.slot-1] == peer.lease.generation and
                    peer.seats.accepts_input(peer.lease, peer.seats.snapshot().epoch)):
                ok = (prefix + " 1").encode("ascii")
                match = re.fullmatch(ok + rb" ([1-9]\d{0,9})\n", ack)
                if match and tick < int(match[1]) <= min(tick + 32, 0xffffffff):
                    success, placed = 1, int(match[1])
                elif ack == ok + b"\n":
                    success = 1
                elif ack != (prefix + " 0\n").encode("ascii"):
                    return
        if self.posted:
            self.retire(peer.seats, mailbox)
        self.pending = None
        if peer.peers.get(peer.slot) is peer and not peer.link.is_closing():
            if placed and self.placement:
                peer.write(b"RESCUED %d 1 %d %d %d\n" %
                           (tick, placed, visit, peer.lease.generation))
            else:
                peer.write(b"RESCUED %d %d\n" % (tick, success))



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


class Controls:
    """One passenger at a time asks for the controls of a shared ride."""
    command = re.compile(rb"TAKE ([1-9]\d{0,9}) (\d{1,10}) ([01])\r?")
    HOLD, REST, QUIET, ORDER = 420, 900, 60, 90  # ticks

    def __init__(self):
        self.last = self.scene = self.dead = self.since = self.serial = 0
        self.vehicle = self.ride = self.ask = self.order = None
        self.rest = {}
        self.written = "0"

    def reset(self):
        """Another engine. Request numbers go on: the host does each once."""
        self.last = self.scene = self.dead = self.since = 0
        self.vehicle = self.ride = self.ask = self.order = None
        self.rest.clear()

    @staticmethod
    def seat(peers, slot):
        peer = peers.get(slot)
        return peer.lease.generation if peer and peer.lease and not peer.link.is_closing() else 0

    def here(self, peers, seat):
        slot, generation = seat
        return (self.seat(peers, slot) == generation != 0 and not self.dead & (1 << (slot-1))
                and self.ride and self.ride[2] & (1 << (slot-1)))

    def observe(self, kind, tick, line, peers):
        if kind == b"VEHICLE":
            fields = line.split()
            self.vehicle = (tick, *map(int, (fields[2], fields[5], fields[6], fields[8])))
        elif kind == b"SCENE":
            self.scene = int(line.split()[2])
        elif kind == b"LIFE":
            self.dead = int(line.split()[2])
        elif kind == b"WORLD":
            self.last, was, self.ride = tick, self.ride, None
            if self.vehicle and self.vehicle[0] == tick and not self.scene:
                _, uid, phase, pilot, riders = self.vehicle
                if phase == 2 and pilot:
                    self.ride = uid, pilot, riders | (1 << (pilot-1))
            if not self.ride or not was or was[0] != self.ride[0]:
                self.since = tick
            self.check(peers)

    def check(self, peers):
        """A request ends with its ride, its driver or its asker."""
        if self.ask:
            _, asker, driver, _, until = self.ask
            if not (self.ride and self.ride[1] == driver[0] and self.here(peers, driver) and self.here(peers, asker)):
                self.ask = None
            elif self.last >= until:
                self.refuse()
        if self.order:
            _, driver, asker, until = self.order
            if not (self.ride and self.ride[1] == driver[0] and self.here(peers, driver)
                    and self.here(peers, asker) and self.last < until):
                self.order = None

    def refuse(self):
        self.rest[self.ask[3]] = self.last + self.REST
        self.ask = None

    def receive(self, peer, line):
        match = self.command.fullmatch(line)
        peers = peer.peers
        if not (match and peer.takes and peers.get(peer.slot) is peer and not peer.paused):
            return
        tick, number, yes = map(int, match.groups())
        self.check(peers)
        me = peer.slot, self.seat(peers, peer.slot)
        if not (self.ride and self.last - 30 <= tick <= self.last and peer.current_engine(tick) and self.here(peers, me)):
            return
        if number:
            if self.ask and self.ask[0] == number and self.ask[2] == me:
                if yes:
                    self.order = number, me, self.ask[1], self.last + self.ORDER
                    self.ask = None
                else:
                    self.refuse()
            return
        person = peer.seats.identities[peer.slot-1]  # the same after a reconnect
        if (yes and not self.ask and not self.order and me[0] != self.ride[1]
                and self.last >= self.since + self.QUIET and self.last >= self.rest.get(person, 0)):
            driver = self.ride[1], self.seat(peers, self.ride[1])
            if self.here(peers, driver):
                self.serial += 1
                self.ask = self.serial, me, driver, person, self.last + self.HOLD

    def announce(self, peers):
        self.check(peers)
        state = (self.ask[0], self.ask[1][0], self.ask[2][0], self.ask[4]) if self.ask else (0, 0, 0, 0)
        for peer in peers.values():
            if peer.takes and self.last and peer.take_sent != state and (peer.take_sent or state[0]):
                peer.write(b"TAKE %d %d %d %d %d\n" % (self.last, *state))
                peer.take_sent = state

    def row(self):
        if not self.order:
            return "0"
        number, driver, asker, _ = self.order
        return "%d %d %d %d %d" % (number, *driver, *asker)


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
        self.out = 0  # who can't act: marked out by LIFE, or no health left
        self.marked = self.empty = 0
        self.missing = {}  # seat bit: rows running without a body, once it had one
        self.bare = 0  # who has had none for long. See shared/play/nobodyvotes.py
        self.heard = 0  # the last tick somebody who may vote did so, or the party changed
        self.decided = 0
        self.asks = 0, 0  # tick, and the page that waits for the players in it
        self.asking = 0
        self.vote_ticks = {}
        self.reminder = 0
        self.approved = NO_SKIP
        self.issued = False

    def reset_votes(self):
        self.votes.clear()
        self.vote_ticks.clear()
        self.reminder = 0
        self.approved = NO_SKIP
        self.issued = False
        self.decided = 0
        self.first = self.last + 1

    def living(self):
        return {(slot, lease) for slot, lease in self.audience if not self.out & (1 << (slot-1))}

    def bodies(self, seats):
        for bit, there in seats:
            if there:
                self.missing[bit] = 0
            elif bit in self.missing:
                self.missing[bit] += 1
            self.bare = self.bare & ~bit | (bit if self.missing.get(bit, 0) >= 120 else 0)

    def needed(self):
        """Whose votes a scene waits for: those in play, or everybody if nobody is."""
        return self.living() or set(self.audience)

    def able(self, tick, out):
        before, lived, back, self.out = self.needed(), self.living(), self.out & ~out, out
        if back or not self.needed() <= before:
            # Somebody is back in play, or nobody is any more and everybody counts:
            # decide again, not before this tick. The host has the same rule.
            self.withdraw()
            self.decided = max(self.decided, tick - 1)
            self.heard = max(self.heard, tick)
        elif lived and not self.living():
            self.heard = max(self.heard, tick)

    def overdue(self):
        """A page waits and nobody has pressed for long: a film never hangs on anybody."""
        since = max(self.first, self.heard)
        return bool(self.asking and self.audience
                    and self.last - since >= (PAGE_ALONE if self.living() else PAGE_NOBODY))

    def withdraw(self):
        self.approved = NO_SKIP
        self.issued = False

    def refresh(self, peers, seats):
        ready = seats.snapshot().ready
        audience = tuple((slot, peer.lease.generation) for slot, peer in sorted(peers.items())
                         if ready & (1 << (slot-1)) and not peer.link.is_closing())
        if audience != self.audience:
            for slot, _ in set(self.audience) ^ set(audience):  # gone, new, or the seat's new owner
                self.missing.pop(1 << (slot-1), None)
                self.bare &= ~(1 << (slot-1))
            # The party may change while the same scene is playing. Keep
            # the votes of uninterrupted sockets. A decision names the whole
            # party, so it is never reused: marker() makes one with a later
            # tick. An ending ballot starts again.
            departed = not self.issued and audience and set(audience) < set(self.audience)
            if (self.token and audience
                    and self.level.split()[2].lower() not in (b"end_10", b"staff_10")):
                self.votes.intersection_update(audience)
                self.withdraw()
            else:
                self.reset_votes()
                departed = False
            if not departed:
                self.departures_since = self.audience_revision + 1
            self.audience = audience
            self.audience_revision += 1
            self.movie = None
        return ready

    def observe(self, kind, tick, line, route, *, split_waypoint=None):
        if self.movie and self.movie.tick != tick:
            self.movie = None
        if kind == b"LIFE":
            self.marked = int(line.split()[2])
            self.able(tick, self.marked | self.empty | self.bare)
        elif kind == b"EXTRA":
            row = line.split()
            here = int(row[2]) if len(row) == 13 else 0
            self.empty = self.empty & 3 | sum(bit for bit, at in ((4, 6), (8, 11)) if here & bit and row[at] == b"0")
            if len(row) == 13:
                self.bodies((bit, here & bit) for bit in (4, 8))
        elif kind == b"SCENE":
            self.pending = tick, int(line.split()[2])
        elif kind == b"MOVIE" and route and route.record:
            # Direct campaign observers pass an already delimited row.
            # Stream.poll enforces the terminator before this point on disk.
            if frame_key(line if line.endswith(b"\n") else line + b"\n") != (kind, tick):
                return
            fields = line.split()
            token, actor, start = map(int, fields[2:5])
            # #61's row may end in the line being spoken; see shared/play/filmrow.py.
            spoken = actor in (55, 61) and len(fields) == 8 and fields[7].startswith(b"65536,")
            if ((actor == 65 and len(fields) != 7)
                    or (actor in (55, 61) and len(fields) != 5 and not spoken)):
                return
            _, first, level, *_ = route.record.split()
            if len(fields) > 5 and fields[-1].startswith(b"65536,") and self.pending == (tick, token):
                pose = int(fields[-1][6:])
                self.asks = tick, pose if pose >> 31 else 0
            if (self.pending == (tick, token) and int(first) <= token <= start <= tick
                    and (actor == 65536 or actor in MOVIE_ACTORS.get(level.lower(), ()))):
                self.movie = MovieFrame(tick, token, route.record, line)
        elif kind == b"STATE":
            self.state = tick
        elif kind == b"WORLD":
            health = line.split(None, 4)[2:4]
            self.empty = self.empty & 12 | sum(bit for bit, hp in zip((1, 2), health) if hp == b"0")
            self.bodies((bit, hp != b"-1") for bit, hp in zip((1, 2), health))
            self.able(tick, self.marked | self.empty | self.bare)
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
            asking = self.asks[1] if token and self.asks[0] == tick else 0
            if asking != self.asking:
                # One press is for one page: a new vote when it begins to wait,
                # and when it is turned. The host has the same rule; see shared/play/asks.py.
                self.reset_votes()
                self.first = tick
                self.asking = asking
            self.last, self.token, self.level, self.pending = tick, token, record, None
            self.learn_movie = learn_movie

    def vote(self, peer, tick, token):
        self.refresh(peer.peers, peer.seats)
        voter = (peer.slot, peer.lease.generation)
        if (voter in self.needed() and peer.peers.get(peer.slot) is peer
                and peer.scenes and token and token == self.token
                and self.first <= tick <= self.last and tick <= peer.sent_scene_tick
                and peer.level_record == self.level):
            if tick > self.vote_ticks.get(voter, 0):
                self.vote_ticks[voter] = tick
                self.reminder += 1
            self.votes.add(voter)
            self.heard = max(self.heard, self.last)

    def marker(self, peers, seats, route):
        ready = self.refresh(peers, seats)
        first = getattr(route, "first", 0)
        if (not self.token or not route or route.record != self.level
                or (type(first) is int and first > self.last)):
            self.reset_votes()
        elif (self.approved == NO_SKIP and self.audience and (self.needed() <= self.votes or self.overdue()) and self.last > self.decided
              and ready == sum(1 << (slot-1) for slot, _ in self.audience)):
            name = self.level.split()[2].decode("ascii")
            ids = " ".join(map(str, seats.identities))
            self.approved = f"{self.last} {self.token} {name} {ready} {ids}"
            self.decided = self.last
        return self.approved

    def bound_vote(self):
        """Bind movie decisions to their voters, including reserved resumes."""
        if self.approved == NO_SKIP:
            return None
        voters = dict(self.audience)
        return self.approved + " " + " ".join(str(voters.get(n, 0)) for n in range(1, 5))

    def announce(self, peers):
        """Only report accepted votes for the client's current paired scene."""
        needed = self.needed()
        audience = sum(1 << (slot-1) for slot, _ in needed)
        voted = sum(1 << (slot-1) for slot, _ in self.votes & needed)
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
            state = (self.token, self.first, self.audience, audience, voted, self.reminder)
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
        self.connection_revision = 0  # RESUME can reuse a reserved generation.
        self.identities = [0] * 4
        self.issued = set()  # every (seat, identity) of this listener
        self.fixed = None
        self.skip = SceneVotes()
        self.controls = Controls()
        self.rescue_cleanup = set()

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

    def hold(self, peers, owners=None):
        """Show the game one unchanging party. The seats themselves go on as always."""
        self.fixed = None
        ready, _, _, row = self.driver_state(peers)
        ids, sockets = list(self.identities), list(map(int, row.split()[5:]))
        if owners and any(owners) and all(not o or (i, o) in self.issued for i, o in enumerate(owners, 1)):
            ready = sum(1 << i for i, o in enumerate(owners) if o)
            for i, owner in enumerate(owners):
                if not owner:
                    sockets[i] = 0
                elif owner != ids[i] or not sockets[i]:
                    # Dropped or gone. Its own number was its first connection's.
                    ids[i] = sockets[i] = owner
        identities = " ".join(map(str, ids))
        presence = f"{ready} {identities}"
        self.fixed = ready, identities, presence, presence + " " + " ".join(map(str, sockets))

    def release_hold(self):
        self.fixed = None

    def driver_state(self, peers):
        if self.fixed:
            return self.fixed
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


def legacy_world(line, keep_interactions=False, keep_cast=False, keep_poses=False, keep_doors=False, keep_wood=False, keep_hatch=False, keep_markers=False):
    """Filter pose extensions before WREF; keep byte interactions for DETAILS viewers."""
    if keep_interactions and (keep_markers or b",M1:" not in line) and (keep_cast or b",ptizetre" not in line) and (
            (keep_poses and keep_doors and keep_wood and (keep_hatch or b",P1:98:" not in line)) or b",P1:" not in line):
        return line
    end = b"\r\n" if line.endswith(b"\r\n") else b"\n"
    parts = line[:-len(end)].split(b" ")
    if not (keep_interactions and keep_markers) and b",M1:H:" in line:
        parts[6:] = [r for r in parts[6:] if not (b",M1:H:" in r and r.split(b",",4)[3] in (b"10",b"42"))]
        parts[4] = str(len(parts)-6).encode()
    for i in range(6, len(parts)):
        if b",S1:" in parts[i]:
            # What the actor is doing: with the other details, whatever else is subscribed.
            if not keep_interactions:
                parts[i] = parts[i].partition(b",S1:")[0]
            continue
        if b",M1:" in parts[i]:
            if not (keep_interactions and keep_markers):
                parts[i] = parts[i].partition(b",M1:")[0]
            continue
        if b",P1:" in parts[i]:
            wood = b",P1:96:" in parts[i] or b",P1:97:" in parts[i]
            if keep_interactions and keep_poses and (keep_hatch or b",P1:98:" not in parts[i]) and (not wood or (keep_doors and keep_wood)) and (keep_doors or
                    parts[i].split(b",", 2)[1] not in (b"porte", b"interrupteur")):
                continue
            parts[i] = parts[i].partition(b",P1:")[0]
        if parts[i].count(b",") == 9:
            row, detail = parts[i].rsplit(b",", 1)
            if not keep_interactions or (not keep_cast and len(detail) > 3):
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
    # 16 * seat + seconds: lost, but the death isn't reported yet.
    lost = [t for t in times if int(t) > 15]
    if dead & (1 << (slot - 1)) or int(times[slot - 1]) > 15:
        seconds = times[slot - 1]
    elif not dead:
        seconds = lost[0] if lost else b"0"
    else:
        seconds = times[(dead & -dead).bit_length() - 1]
    return b"LIFE %s %s %s\n" % (tick, mask, seconds)


class Taps:
    """The changes of one player's keys in the last 250 ms. See shared/play/taps.py."""
    KEEP = .25
    MOST = 16

    def __init__(self):
        self.rows = []
        self.lags = deque(maxlen=60)

    def note(self, peer, now):
        if not peer.sample_tick or peer.paused:
            self.rows.clear()
            return
        # A row that was held up on its way is as old as if it had come in time:
        # its picture is further back than those of the last second's rows were.
        lag = max(0, peer.world_tick - peer.sample_tick)
        while self.lags and now - self.lags[0][0] > 1:
            self.lags.popleft()
        self.lags.append((now, lag))
        late = (lag - min(n for _, n in self.lags)) / 60
        ns = peer.received_ns - int(late * 1e9) if peer.received_ns else 0
        row = (peer.seq, peer.mask, peer.heading, max(0, ns), peer.sample_tick, now - late)
        if self.rows and self.rows[-1][1] == peer.mask:
            self.rows[-1] = row
        else:
            self.rows.append(row)
            del self.rows[:-self.MOST]

    def before(self, peer, seq, now):
        """What came before this row and can still be played."""
        first = max(peer.edges.blocked + 1, peer.edges.barrier + 1, peer.edges.ride_start) if peer.edges else 0
        self.rows = [r for r in self.rows if now - r[5] < self.KEEP and r[4] >= first and peer.current_frame(r[4])]
        return [r for r in self.rows if r[0] < seq]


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
        self.barrier = 0  # the last film, death or gate; a ride is none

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
            self.barrier = tick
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


class _OpeningEvent:
    """Optional Windows wake hint. Only Stream.poll() accepts a published frame."""
    def __init__(self, wait, wake):
        import ctypes
        import weakref
        self.kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        self.kernel.CreateEventW.restype = ctypes.c_void_p
        self.name = "Local\\RayTogether-World-" + secrets.token_hex(16)
        self.wait, self.wake = wait, wake
        self.empty = {}
        ctypes.set_last_error(0)
        self.handle = ctypes.c_void_p(self.kernel.CreateEventW(None, True, False, self.name))
        status = ctypes.get_last_error()
        if not self.handle:
            raise ctypes.WinError(ctypes.get_last_error())
        self.release = weakref.finalize(self, self.kernel.CloseHandle, self.handle)
        if status == 183:  # Never adopt someone else's event.
            self.release()
            raise FileExistsError("WORLD event already exists")
        self._arm()

    def _arm(self):
        try:
            register = self.wait(self.handle.value).add_done_callback
        except (OSError, RuntimeError, AttributeError, TypeError):
            self.wake = None
            self.release()
            return
        # A registered wait owns the handle until completion.
        register(self._ready)

    def _ready(self, pending):
        ok = not pending.cancelled() and pending.exception() is None and pending.result()
        if self.wake is None or not ok or not self.kernel.ResetEvent(self.handle):
            self.wake = None
            self.release()
            return
        # Coalescing is safe: the reader drains the file after the reset.
        self.wake.set()
        self._arm()

    def reserve(self, paths):
        # A separate, exclusive staging file per seat. No input is selected
        # or written until ordinary authorization and publication.
        for path in paths.values():
            tmp = path.with_suffix(".first")
            try:
                self.empty[path] = tmp.open("xb")
            except OSError:
                pass

    def discard(self):
        while self.empty:
            path, f = self.empty.popitem()
            with suppress(OSError):
                f.close()
            with suppress(OSError):
                path.with_suffix(".first").unlink()

    def stop(self):
        self.discard()
        if self.wake is not None:
            self.wake = None
            # Let the outstanding OS wait finish before releasing the handle.
            self.kernel.SetEvent(self.handle)


def opening_event(relay, *, base=None):
    """Hand the private child a fresh event name; keep polling on every failure."""
    stream = _streams.get(relay)
    if stream is None:
        return None
    stream.retire_opening()
    if os.name != "nt":
        return None
    loop = asyncio.get_running_loop()
    wait = getattr(getattr(loop, "_proactor", None), "wait_for_handle", None)
    if wait is None:
        return None
    try:
        event = _OpeningEvent(wait, stream.opening_wake)
    except (OSError, NotImplementedError, AttributeError):
        return None
    if event.wake is not None:
        stream.opening_event = event
        event.reserve(getattr(stream, "opening_paths", {}))
        stream.opening_limit = (stream.base if base is None else base) + 6
        return event.name
    return None


class OpeningInputs:
    """Shorten the relay's wait for the first playable exchanges of each engine."""
    def __init__(self, stream, wakeup):
        self.stream = stream
        self.wakeup = wakeup
        self.woken = {}
        self.base = self.deadline = None


    split_scope = split_source = None

    def split_receive(self, peer, now):
        # Record the roster at receipt; never complete a round across a join,
        # rotated lease, load or engine boundary. No command queue or timer.
        seats, stream = peer.seats, self.stream
        epoch = seats.snapshot().epoch
        scope = stream.base, epoch, peer.generations, seats._serial, seats.connection_revision
        if scope != self.split_scope:
            self.split_scope, self.split_source = scope, None
        peer.split_sample_scope = scope
        tick = peer.sample_tick
        if (not peer.generations or peer.peers.get(peer.slot) is not peer
                or stream.last.get(b"WORLD", 0) <= tick or self.split_source == tick
                or not peer.current_engine(stream.last.get(b"SAMPLES", 0))):
            return
        # Most receipts are incomplete. Avoid repeated lease and frame
        # validation until all sampled seats agree on the source.
        for other in peer.peers.values():
            if other.timed and (other.samples or other.edges or other.headings) and other.sample_tick != tick:
                return
        published = False
        for slot, other in peer.peers.items():
            if not (other.timed and (other.samples or other.edges or other.headings)):
                continue
            if (other.input_tick != tick
                    or other.split_sample_scope != scope or other.generations != peer.generations
                    or other.opening is not self or other.stream is not stream
                    or other.input_wakeup is not self.wakeup or other.seats is not seats
                    or other.slot != slot or not other.lease or other.lease.seat != slot
                    or other.lease.generation != peer.generations[slot - 1]
                    or not seats.accepts_input(other.lease, epoch)
                    or not other.timed or not other.active or other.stopping or other.unconfirmed
                    or other.paused or other.last_pause or other.released or other.link.is_closing()
                    or now - other.last >= RELEASE_AFTER or not other.current_frame(tick)
                    or (other.edges and other.edges.negotiated and tick < other.edges.ride_start)):
                return
            if other is not peer and next(reversed(other.published_inputs.values()), 0) == tick:
                published = True
        if published:
            self.split_source = tick
            if not self.wakeup.is_set():
                self.wakeup.set()

    def receive(self, peer):
        # A resumed actor has a new lease. Loading zeros, stale commands and
        # menu votes never consume this wake. A slow join can still use it
        # after the fast timer has stopped, without restarting that timer.
        key = self.stream.base, peer.lease.generation
        if (self.woken.get(peer.slot) != key and peer.peers.get(peer.slot) is peer
                and peer.seats.accepts_input(peer.lease, peer.seats.snapshot().epoch)):
            self.woken[peer.slot] = key
            self.wakeup.set()

    def delay(self, peers, paused, retry):
        normal = .002 if retry else .005
        if self.base != self.stream.base:
            self.base, self.deadline = self.stream.base, None
        if self.deadline == 0:
            return normal
        if self.deadline is not None and time.monotonic() >= self.deadline:
            self.deadline = 0
            return normal
        # Only a playable seat on a sample-capable engine needs fast WORLD
        # polling. A drain advances base even for a same-level wipe.
        waiting = False
        for peer in peers.values():
            if (peer.timed and (peer.samples or peer.edges or peer.headings)
                    and not peer.link.is_closing() and peer.current_frame(peer.world_tick)
                    and peer.current_engine(self.stream.last.get(b"SAMPLES", 0))
                    and not peer.current_engine(next(reversed(peer.published_inputs.values()), 0))):
                # MENU cannot publish a sample. Keep the original deadline
                # through a vote, but look for another seat that can play.
                waiting = True
                if self.deadline is None:
                    self.deadline = time.monotonic() + .100
                if not peer.paused:
                    return normal if paused or retry else .001
        if not waiting and self.deadline is not None:
            self.deadline = 0  # Finished. A reconnect or missing actor cannot renew it.
        return normal


if __package__:
    from . import fixed_lums, generated_lums
    from .protocol import drop1, drop_host
else:
    import fixed_lums, generated_lums
    from protocol import drop1, drop_host


_YELLOW_MASK = (1 << 800) - 1 | ((1 << 200) - 1) << 1200
_DROP_REQUIRED = {b"LIFE", b"CREDIT", b"FLAGS", b"CELLS", b"OWNERS", b"SCENE", b"EGATE", b"STATE"}


def _drop_clock():
    try:
        return audit_ns()
    except OSError:
        return 0


def _drop_award(level, previous, current, seen, keys):
    """Mirror oso_lum_edges, including mixed fixed/generated intervals."""
    contacts, yellow, ordinal, old = previous
    total, next_yellow, next_ordinal, new = current
    delta = next_yellow - max(0, yellow)
    added = new & ~old & _YELLOW_MASK
    if (not 0 < delta <= next_yellow <= 127 or total <= contacts or
            (ordinal + delta) % 256 != next_ordinal or
            old & ~new & _YELLOW_MASK or added & seen or bin(added).count("1") != delta):
        return False
    generated = generated_lums.PROFILES[level]
    fixed = dict(fixed_lums.PROFILES[level].values())
    children = set()
    spans = 0
    while added:
        key = (added & -added).bit_length()
        if key in generated:
            weight, rescue = generated[key]
            if not old & new & (1 << (rescue - 1)):
                return False
            children.add(key)
        else:
            weight = fixed.get(key)
            if not weight:
                return False
        mask = ((1 << weight) - 1) << (key - 1)
        if added & mask != mask:
            return False
        added ^= mask
        spans += 1
    # A missing transform may omit that child. No unrelated row may ride along.
    return spans <= total - contacts and keys <= children


class DropJoin:
    """Read-only witness to one native frame and its immediate predecessor."""
    def __init__(self):
        self.reset(None)

    def reset(self, visit):
        self.visit = visit
        self.context = self.previous = None
        self.seen = self.tick = 0
        self.rows = {}
        self.bad = self.tick_open = False
        self.cells = None

    def invalidate(self):
        self.bad = True
        self.rows.clear()

    def feed(self, key, raw, context):
        # Look before Stream filters duplicate, orphan or malformed records.
        if (not context or not context[2] or not context[3] or
                context[3].lower() not in generated_lums.PROFILES):
            if self.visit:
                self.reset(None)
            return
        visit = context[1:]
        if self.visit != visit:
            self.reset(visit)
        if not key:
            self.invalidate()
            return
        kind, at = key
        if kind == b"LIFE" and at > self.tick:
            self.tick, self.started, self.context = at, time.monotonic(), context
            self.rows = {}
            self.bad = (at <= context[1] or at < context[2] or (self.bad and not self.tick_open))
            self.tick_open = True
        if kind == b"CELLS":
            # Also remember ownership from a frame whose optional data failed.
            if self.cells:
                self.seen |= self.cells[1]
            self.cells = at, sum(int(word) << (32*i) for i, word in enumerate(raw.split()[2:]))
        if (self.bad or at != self.tick or self.context != context or kind in self.rows or kind == b"DROP1" or
                (b"STATE" in self.rows and kind not in (b"PLATFORM", b"DROPH1", b"WORLD")) or
                (kind in (b"DROPH1", b"PLATFORM", b"WORLD") and b"STATE" not in self.rows) or
                (b"DROPH1" in self.rows and kind != b"WORLD")):
            self.invalidate()
            return
        self.rows[kind] = raw

    def finish(self, tick, context, last):
        """Only called on an accepted WORLD. Never retain a position for replay."""
        rows, self.rows = self.rows, {}
        prev, self.previous = self.previous, None
        self.bad = self.tick_open = False
        cells, self.cells = self.cells, None
        seen = self.seen
        if cells:
            self.seen |= cells[1]
        if (not cells or cells[0] != tick or tick != self.tick or
                not _DROP_REQUIRED <= rows.keys() or b"WORLD" not in rows or
                self.context != context or any(last.get(k) != tick for k in _DROP_REQUIRED)):
            return
        if (rows[b"WORLD"].split(None, 6)[5] != b"0" or rows[b"STATE"].split()[5] != b"1" or
                b"MOVIE" in rows or any(int(rows[k].split()[2]) for k in (b"SCENE", b"EGATE")) or
                time.monotonic() - self.started > .250):
            return
        contacts, _, yellow = map(int, rows[b"CREDIT"].split()[2:])
        current = contacts, yellow, int(rows[b"FLAGS"].split()[4]), cells[1]
        self.previous = tick, context, self.started, current
        dead = int(rows[b"LIFE"].split()[2])
        extra = int(rows[b"EXTRA"].split()[2]) if b"EXTRA" in rows and last.get(b"EXTRA") == tick else 0
        packet = stamp = None
        if (prev and prev[:2] == (tick - 1, context) and time.monotonic() - prev[2] <= .250 and
                b"DROPH1" in rows):
            _, base, first, level = context
            stamp, wire, (at, start, name, keys) = drop_host(rows[b"DROPH1"])
            if ((at, start, name) == (tick, max(base + 1, first), level.lower()) and
                    _drop_award(name, prev[3], current, seen, keys)):
                packet = wire
        return tick, context, dead, extra, packet, stamp, prev[2] + .250 if packet else None


if __package__:
    from .generated_lums import PROFILES as _pending_profiles
else:
    from generated_lums import PROFILES as _pending_profiles


def _pending_packet(raw, tick, context, cells, seen):
    """Verify against this frame's CELLS, even on the first observation."""
    if not raw or len(raw) > 400 or not raw.endswith(b"\n"):
        return
    fields = (raw[:-2] if raw.endswith(b"\r\n") else raw[:-1]).split(b" ")
    if not 6 <= len(fields) <= 16:
        return
    kind, seq, stamp, first, level, count, *items = fields
    _, base, start, name = context
    if (kind != b"PENDH1" or seq != str(tick).encode() or
            not re.fullmatch(rb"[1-9][0-9]{0,18}", stamp) or int(stamp) > 0x7fffffffffffffff or
            not 1 <= max(base+1, start) <= tick <= 0xffffffff or
            first != str(max(base+1, start)).encode() or count != str(len(items)).encode() or
            level.lower() != name.lower().encode("ascii")):
        return
    profile = _pending_profiles.get(name.lower())
    if not profile:
        return
    previous = 0
    for item in items:
        if not re.fullmatch(rb"[1-9][0-9]{0,3},[15](?:,[0-9a-f]{8}){3}", item):
            return
        key, weight, *xyz = item.split(b",")
        key, weight = int(key), int(weight)
        expected, rescue = profile.get(key, (0, 0))
        if (key <= previous or expected != weight or
                not cells & (1 << (rescue-1)) or seen & (((1 << weight)-1) << (key-1)) or
                any(int(v, 16) & 0x7fffffff > 0x49742400 for v in xyz)):
            return
        previous = key
    return int(stamp), b" ".join((b"PEND1", seq, first, level, count, *items)) + b"\n"


class PendingLums:
    """One optional replacement set alongside the latest complete host pair."""
    required = {b"LIFE", b"OWNERS", b"SCENE", b"EGATE", b"CREDIT", b"FLAGS", b"CELLS", b"STATE"}

    def __init__(self):
        self.tick = self.seen = 0
        self.context = None
        self.invalidate()

    def invalidate(self):
        self.raw = self.complete = self.rows = None

    def packet(self, raw, context):
        if (self.rows is None or self.raw is not None or self.context != context
                or b"STATE" not in self.rows or not raw.startswith(b"PENDH1 ") or len(raw) > 400):
            self.invalidate()
            return
        self.raw = raw

    def observe(self, key, raw, context):
        if not context or not context[2] or (context[3] or "").lower() not in _pending_profiles:
            if self.context is not None:
                self.__init__()
            return
        if not key:
            self.invalidate()
            return
        kind, at = key
        if kind == b"LIFE" and at > self.tick:
            if not self.context or context[1:] != self.context[1:]:
                self.seen = 0
            self.tick, self.context = at, context
            self.invalidate()
            self.rows = {}
        if kind == b"CELLS" and at == self.tick and context == self.context:
            # Retain ownership even if another optional row spoils this frame.
            self.cells = sum(int(v) << (32*i) for i, v in enumerate(raw.split()[2:]))
            self.seen |= self.cells
        if (self.rows is None or at != self.tick or context != self.context or kind in self.rows
                or (kind in (b"PLATFORM", b"DROPH1", b"WORLD") and b"STATE" not in self.rows)
                or kind == b"MOVIE" or (b"STATE" in self.rows and
                    kind not in (b"PLATFORM", b"DROPH1", b"WORLD"))
                or (self.raw and kind not in (b"DROPH1", b"WORLD"))):
            self.invalidate()
            return
        self.rows[kind] = raw

    def finish(self, tick, context, last):
        rows, raw = self.rows, self.raw
        self.invalidate()
        if (not rows or tick != self.tick or self.context != context or
                not self.required <= rows.keys() or b"WORLD" not in rows or
                any(last.get(k) != tick for k in self.required)):
            return
        if (rows[b"WORLD"].split(None, 6)[5] != b"0" or rows[b"STATE"].split()[5] != b"1" or
                any(int(rows[k].split()[2]) for k in (b"SCENE", b"EGATE"))):
            return
        # A rollback in the same visit cannot turn an observed award into a child.
        parsed = _pending_packet(raw, tick, context, self.cells, self.seen)
        if not parsed:
            return
        extra = int(rows[b"EXTRA"].split()[2]) if b"EXTRA" in rows and last.get(b"EXTRA") == tick else 0
        self.complete = (*parsed, int(rows[b"LIFE"].split()[2]), extra)

    def send(self, peer, tick, size):
        # Called from Peer.send on live and LiveBaseline replay, before WREF.
        if not self.complete or self.tick != tick or self.context != peer.stream.movie_context:
            return
        stamp, packet, dead, extra = self.complete
        route, slot = peer.baseline.route, peer.slot
        bit = 1 << (slot-1)
        if (not getattr(route, "confirmed", False) or getattr(route, "completion", None)
                or self.context[1:] != (peer.stream.base, route.first, route.level)
                or not peer.level_record or peer.level_record != route.record
                or not peer.current_engine(tick) or peer.stream.last.get(b"WORLD") != tick
                or peer.state_tick != tick or peer.sent_scene_tick != tick or tick <= peer.world_tick
                or peer.unpaired_tick == tick or peer.stopping or peer.credits_resume or peer.unconfirmed
                or not peer.token or peer.paused or peer.last_pause or peer.released or dead & bit
                or (slot > 2 and not (peer.extra and extra & bit))
                or not peer.roster or not peer.roster & bit or peer.peers.get(slot) is not peer
                or not peer.generations or peer.generations[slot-1] != peer.lease.generation
                or not peer.seats.accepts_input(peer.lease, peer.seats.snapshot().epoch)
                or not peer.frame_owners or peer.frame_owners[0] != tick
                or not peer.frame_owners[1][slot-1] == peer.seats.identities[slot-1] != 0
                or (peer.batch is not None and len(peer.batch)+len(packet)+size > 16384)
                or peer.link.get_write_buffer_size() >= 128*1024):
            return
        try:
            age = audit_ns() - stamp
        except OSError:
            return
        if 0 <= age <= 250_000_000:
            peer.write(packet)


class GuideJoin:
    """One bounded candidate. Detect duplicates before Stream's de-duplication."""
    def __init__(self):
        self.tick = 0
        self.early = 0
        self.context = None
        self.rows = {}
        self.bad = False

    def clear(self):
        self.bad = True
        self.rows = {}

    def feed(self, key, raw, context):
        if key and key[0] in (b"FIRE1", b"LESSON1"):
            return
        if not context or (context[3] or "").lower() != "learn_10":
            if self.rows:
                self.clear()
            return
        if not key:
            self.clear()
            return
        kind, tick = key
        if kind == b"GUIDE" and tick != self.tick:
            # An optional row cannot advance the authoritative stream clock.
            if tick > self.tick:
                self.early = tick
            self.clear()
            return
        if tick > self.tick:
            self.tick, self.context = tick, context
            self.rows.clear()
            self.bad = tick == self.early
        if (tick != self.tick or context != self.context or kind in self.rows or
                not context[2] or tick < context[2] or tick <= context[1] or
                (b"STATE" in self.rows and kind not in (b"GUIDE", b"PLATFORM", b"WORLD")) or
                (kind in (b"GUIDE", b"PLATFORM", b"WORLD") and b"STATE" not in self.rows) or
                (b"GUIDE" in self.rows and kind != b"WORLD")):
            self.clear()
        if self.bad:
            return
        if kind == b"WORLD":
            rows = self.rows
            self.clear()
            if b"GUIDE" in rows:
                guide = guide_pair(tick, rows, raw)
                if guide:
                    return guide, rows
            return
        if kind in (b"SCENE", b"LIFE", b"EGATE", b"OWNERS", b"MOVIE", b"STATE",
                    b"PLATFORM", b"EXTRA", b"GUIDE"):
            self.rows[kind] = raw

PROGRESS_ROWS = (b"CREDIT", b"FLAGS", b"CELLS")


LESSON_POSE = re.compile(rb",P1:(99|10[0-6]):[0-9]+:[0-9]+")


def lesson_world(line, level, speaker):
    """Only frame_key-validated WORLD rows enter Peer.send."""
    def retain(match):
        site = ACTOR_POSES[int(match[1])]
        return match[0] if site[:2] == (level, speaker) else b""
    return LESSON_POSE.sub(retain, line)



def water_row(raw, challenge):
    tag = b"WCH1" if challenge else b"WACK1"
    fields = raw[:-1].split(b" ")  # Python 3.8 too. See shared/play/oldpython.py
    if (not raw.endswith(b"\n") or len(fields) != 9 or fields[0] != tag or
            any(not x.isdigit() or x.startswith(b"0") or len(x) > 20 for x in fields[1:])):
        return
    nums = tuple(map(int, fields[1:]))
    key = nums[1:] if challenge else nums[:-1]
    if (any(n.bit_length() > (64 if i in (0, 2) else 32) for i, n in enumerate(key))
            or key[5] not in (91, 92)):
        return
    if challenge:
        if key[4] <= nums[0] <= 0xffffffff:
            return nums[0], key
    elif nums[-1] in (1, 2):
        return nums[-1], key


def water_scope(p):
    if (not p or p.slot != 1 or p.peers.get(1) is not p or not p.lease or
            not p.token or p.unconfirmed or p.stopping or p.link.is_closing() or
            not p.lesson1 or not p.active or not p.stream or not p.baseline or
            not p.generations or p.generations[0] != p.lease.generation or
            not p.seats.accepts_input(p.lease, p.seats.snapshot().epoch)):
        return
    route = p.baseline.route
    if (route and route.level == "Water_10" and route.first and
            route.record == p.level_record and not getattr(route, "completion", None)):
        return (p.stream, p.stream.base, route.first, route.record, p.lease, p.token,
                p.seats.identities[0], p.lease.generation)


def water_current(p):
    state = getattr(p, "water", None)
    if state and state[0] == water_scope(p) and state[0][4] is p.lease:
        pin = getattr(p.stream, "_lesson_pin", None)
        key = state[1]
        if pin and pin[:3] == ((state[0][1], state[0][2], "Water_10"),
                              key[4], str(key[5]).encode()):
            return state


def water_offer(p, tick, lesson):
    scope = water_scope(p)
    if not scope:
        return
    packet = getattr(p.stream, "water_packet", None)
    if not packet or packet[0] != tick or packet[3] != scope[1:3] + ("Water_10",):
        return
    _, key, raw, _ = packet
    ep, speaker, pages, done = map(int, lesson.split()[2:])
    if (key[1], key[3]) != scope[-2:] or key[4:6] != (ep, speaker):
        return
    state = water_current(p)
    if state and state[1] != key:
        return  # immutable challenge for a published episode
    if not state:
        p.water = state = [scope, key, False, 0, b""]
    if (pages, done) == (8, 1):
        state[2] = True
    p.write(raw)


def water_reply(p, raw):
    item = water_row(raw, False)
    state = water_current(p)
    if not item or not state:
        return
    phase, key = item
    if key == state[1] and phase == state[3] + 1 and (phase == 1 or state[2]):
        state[3:] = phase, raw


def water_sync(stream, peer, *, reset=False):
    state = water_current(peer) if peer else None
    receipt = getattr(stream, "water_consumed", None)
    stream.water_consumed = None
    if (not reset and receipt and state and state[3] == 2 and
          receipt[:2] == (state[0][1:3] + ("Water_10",), state[1])):
        peer.write(receipt[2])
        state[3:] = 3, b""
    payload = state[4] if state else b""
    if reset or getattr(stream, "water_written", None) != payload:
        path = stream.root / "water-ack.txt"
        tmp = path.with_suffix(".tmp")
        try:
            tmp.write_bytes(payload)
            tmp.replace(path)
        except PermissionError:
            if reset:
                raise
            return  # single event-loop writer retries current state next pass
        stream.water_written = payload


def accept_lesson(owner, visit, level, tick, raw):
    """Keep the stream and each replay recipient monotone across missing rows."""
    if frame_key(raw) != (b"LESSON1", tick):
        return False
    _, _, episode, speaker, pages, released = raw.split()
    if LESSON_SITES[speaker][0] != level:
        return False
    ep, count, done = int(episode), int(pages), int(released)
    prior = getattr(owner, "_lesson_pin", None)
    if prior and prior[0] == visit:
        _, old, actor, approved, ended = prior
        if ep < old or (ep == old and (actor != speaker or count < approved or done < ended)):
            return False
    owner._lesson_pin = visit, ep, speaker, count, done
    return True


class LiveBaseline(_LiveBaseline):
    lesson_peers = None
    pending_lesson = cached_lesson = None

    def observe(self, kind, tick, line):
        super().observe(kind, tick, line)
        if tick != self.pending_tick:
            return
        # A held actor identity survives RESUME; its publishing lease does not.
        # Keep the committed row eligible during the next partial frame.
        if kind == b"LESSON1":
            owner = self.lesson_peers.get(1) if self.lesson_peers else None
            self.pending_lesson = None
            if (owner and owner.lease and not owner.link.is_closing() and
                    owner.seats.accepts_input(owner.lease, owner.seats.snapshot().epoch)):
                self.pending_lesson = (line, owner.lease)
        elif kind == b"WORLD":
            stamp = self.pending_lesson
            self.pending_lesson = self.cached_lesson = None
            if stamp and dict(self.rows).get(b"LESSON1") is stamp[0]:
                self.cached_lesson = stamp

    def published_lesson(self, line, lease):
        return any(stamp and stamp[0] is line and stamp[1] is lease
                   for stamp in (self.pending_lesson, self.cached_lesson))

    def committed(self, stream):
        notice = getattr(self.route, "completion", None)
        if self.tick != stream.base or not isinstance(notice, bytes):
            return False
        match = re.fullmatch(rb"COMPLETE ([1-9]\d{0,9}) ([A-Za-z0-9_]{1,15}) [1-9]\d{0,8}\n", notice)
        return bool(match and int(match[1]) == self.tick and self.level and self.level.split()[2] == match[2])

    def terminal(self, peer):
        # Only the supervisor can commit a receipt. Recheck the visit and
        # owner on both live release and replay, including a rotated lease.
        route, tick = self.route, self.tick
        if not (self.rows and route and tick >= route.first and self.level == route.record
                and self.committed(peer.stream)
                and peer.completion and not peer.credits_resume
                and peer.peers.get(peer.slot) is peer and not peer.unconfirmed
                and peer.seats.accepts_input(peer.lease, peer.seats.snapshot().epoch)):
            return False
        rows = dict(self.rows)
        i = peer.slot - 1
        return (rows[b"STATE"].split()[5] == b"1" and b"LIFE" in rows and b"OWNERS" in rows
                and int(rows[b"OWNERS"].split()[2+i]) == peer.seats.identities[i] != 0
                and (i < 2 or (peer.extra and b"EXTRA" in rows
                               and bool(int(rows[b"EXTRA"].split()[2]) & (1 << i)))))

    def replay(self, peer):
        # drain_world advances base even if a wipe preserves LEVEL and first.
        # Only a committed final notice can reopen that exact terminal pair.
        stream = getattr(peer, "stream", None)
        if self.route and stream and self.tick <= stream.base:
            if getattr(peer, "progress1", False):
                if not self.terminal(peer):
                    return
            elif not self.committed(stream):
                return
        elif (getattr(peer, "progress1", False) and self.rows and peer.state_tick < self.tick
              and self.level == self.route.record and self.tick >= self.route.first):
            # Keep the original full, unfiltered rows for other subscribers
            # and a possible final receipt. Never fall back to an older tick.
            if not set(PROGRESS_ROWS) <= dict(self.rows).keys():
                peer.progress_gap(self.tick)
                return
        super().replay(peer)


class Peer(asyncio.Protocol):
    """Each TCP connection owns only the first free slot until reset."""
    def __init__(self, peers, seats, baseline=None, stream=None, input_wakeup=None, audit=None,
                 input_lock=None, *, opening=None):
        self.peers = peers
        self.seats = seats
        self.baseline = baseline
        if isinstance(baseline, LiveBaseline):
            baseline.lesson_peers = peers
        self.stream = stream
        self.input_wakeup = input_wakeup
        self.opening = opening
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
        self.taps = Taps()
        self.playable = deque(maxlen=INPUT_AGE + 1)
        self.rescue = RescueRequest()
        self.jano = JanoMenu()
        self.takes = False
        self.joinups = False
        self.take_sent = None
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
        self.sent_life = self.sent_active = self.sent_world = 0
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
        self.b115 = False
        self.lesson_pose = None
        self.lesson1 = False
        self.progress1 = False
        self.wr1 = False
        self.wipe_sent = 0
        self.sent_credit = self.sent_flags = self.sent_cells = self.sent_extra = self.sent_owner = 0
        self.progress_tail = None
        self.fire1 = False
        self.vehicle = False
        self.stopping = False
        self.token = None
        self.unconfirmed = None
        self.greeting = None
        self.completion = False
        self.first_pose = False
        self.first_fragment = None
        self.first_visit = None
        self.save_watermark = None
        self.drop_enabled = False
        self.drop_since = 0
        self.drop_joined_ns = 0
        self.drop_prior = None
        self.pending_enabled = False
        self.guide_enabled = False
        self.guide_since = 0
        self.guide_join = GuideJoin()
        self.details = self.active = self.cast_poses = self.actor_poses = self.door_poses = self.wood_poses = self.hatch_poses = self.markers = False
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
                self.seats.issued.add((self.lease.seat, self.lease.generation))
        slot = self.lease.seat
        self.peers[slot] = self
        if isinstance(self.seats, LiveSeats):
            self.seats.connection_revision += 1
        self.first_pose = self.first_pose and slot == 1 and self.baseline is not None
        if self.first_pose and self.lesson_visit():
            self.first_visit = self.lesson_visit()
            self.first_until = time.monotonic() + .250
        if getattr(self.seats, "lobby", None):
            self.lobby_local = self.seats.lobby.is_local(self.link)
            # Whoever opened this lobby from the menu has chosen the save already.
            if self.seats.lobby.hosted and self.seats.lobby.owner(self.peers) is self:
                self.lobby_ready = True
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

    def supervised_pairs(self):
        # Native LEVEL clients subscribe to GENERATIONS before TIMED.
        # Cover packaged admission and WREF independently. The older
        # timed-only probes and route-less bridges have no such contract.
        return bool(self.baseline and self.baseline.route and
                    (self.generations is not None or self.references or
                     getattr(self.seats, "compatibility", None)))

    def clear_pair(self):
        self.reference_base = None
        self.playable.clear()
        self.jano.clear()
        self.cancel_handoff()
        # A re-created actor may retain the connection's lease,
        # but cannot confirm commands from its previous lifetime.
        self.published_inputs.clear()

    def reset_progress_input(self):
        self.clear_pair()
        self.mask = self.heading = self.sample_tick = 0
        self.paused = False
        if self.edges:
            self.edges.cancel()
            self.edges.ready = 0

    def progress_gap(self, tick):
        self.unpaired_tick = tick
        self.movie = None
        self.guide_join.clear()
        self.reset_progress_input()

    def lesson_visit(self):
        route = self.baseline.route
        lobby = getattr(self.seats, 'lobby', None)
        if (self.stream and getattr(route, 'level', None) in LESSON_LEVELS
                and route.record and (not lobby or lobby.started)):
            return route.record, route.first, self.stream.base

    def settle_first(self, closed=False):
        # One deadline from admission. Neither retries nor a new prefix extend it.
        if self.first_visit is None:
            return False
        cache = self.baseline
        same = self.first_visit == self.lesson_visit()
        current = (same and cache.rows and cache.level == self.first_visit[0]
                   and self.current_engine(cache.tick) and cache.pending_tick == cache.tick)
        if same and time.monotonic() < self.first_until:
            if not current and not closed and (cache.pending or not cache.pending_tick):
                return True
            if current:
                rows = dict(cache.rows)
                approval = rows.get(b'LESSON1')
                owners = rows.get(b'OWNERS')
                lesson = (approval and self.current_engine(int(approval.split()[2]))
                          and owners and int(owners.split()[2]) == self.seats.identities[0] != 0
                          and rows[b'STATE'].split()[5] == b'1'
                          and LESSON_SITES[approval.split()[3]][0] == cache.route.level.encode())
                if lesson and not (self.seq and self.lesson1 and self.platforms
                                   and (self.b115 or not LESSON_POSE.search(rows[b'WORLD']))
                                   and self.details and self.actor_poses and self.active
                                   and self.timed and self.scenes and self.gates):
                    return True
                # TIMED alone cannot make a pose playable. A newer lesson
                # may replace this ordinary frame before the first input.
                if not self.seq:
                    return True
        self.first_visit = None
        if current:
            self.replay_baseline()
        elif same and cache.pending:
            # Negotiation is over. Never stream a suffix into a peer that
            # missed its prefix: let normal WORLD catch-up replay this tick.
            self.first_fragment = (self.lesson_visit(), cache.pending_tick)
            self.catch_up = True
        return False

    def replay_baseline(self):
        if self.first_pose and not self.credits_resume and self.baseline.pending_tick > self.baseline.tick:
            self.catch_up = bool(self.baseline.pending)
            return
        if self.movies and isinstance(self.seats, LiveSeats):
            self.seats.skip.refresh(self.peers, self.seats)
        self.drop_prior = None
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
                if self.pending.startswith(b"RESUM1 "):
                    self.first_pose = True
                    self.pending = b"RESUME " + self.pending[7:]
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
        if not self.seq and (self.pending + data).startswith((b"RESUME ", b"RESUM1 ")):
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
        if len(self.pending) > (112 if self.pending.startswith(b"WACK1 ") else 64):
            self.link.abort()
            return
        for line in lines:
            if line.startswith(b"WACK1 ") and len(line) <= 112:
                water_reply(self, line + b"\n")
                continue
            if len(line) > 64:
                self.link.abort()
                return
            if line in (b"LOBBY READY", b"LOBBY WAIT", b"LOBBY START", b"LOBBY ALONE"):
                lobby = getattr(self.seats, "lobby", None)
                if lobby and not lobby.started and self.peers.get(self.slot) is self:
                    if line in (b"LOBBY START", b"LOBBY ALONE"):
                        lobby.start(self, self.peers, self.seats.snapshot().ready, line == b"LOBBY ALONE")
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
            if line in (b"DROP1", b"DROP1\r"):
                if (not self.drop_enabled and isinstance(self.seats, LiveSeats) and self.stream and self.baseline and
                        self.baseline.route and self.token and not self.unconfirmed and
                        self.active and self.scenes and self.gates and self.pause_updates and
                        self.credits and self.flags and self.cells and self.timed and self.details and
                        self.roster and self.generations and self.peers.get(self.slot) is self and
                        self.generations[self.slot-1] == self.lease.generation):
                    self.drop_since = max(self.stream.last.get(b"STATE", 0), self.baseline.pending_tick)
                    self.drop_joined_ns = _drop_clock()
                    self.drop_enabled = bool(self.drop_joined_ns)
                continue
            if line in (b"PEND1", b"PEND1\r"):
                if (isinstance(self.seats, LiveSeats) and self.stream and self.baseline
                        and self.baseline.route and self.token and not self.unconfirmed
                        and self.timed and self.active and self.details and self.cells and self.credits
                        and self.flags and self.scenes and self.gates and self.pause_updates
                        and self.roster and self.generations and self.peers.get(self.slot) is self
                        and self.generations[self.slot-1] == self.lease.generation):
                    self.pending_enabled = True
                continue
            if line in (b"GUIDE1", b"GUIDE1\r"):
                if (not self.guide_enabled and isinstance(self.seats, LiveSeats) and self.stream
                        and self.baseline and self.baseline.route and self.scenes and self.details
                        and self.timed and self.active and self.gates and self.pause_updates
                        and self.token and not self.unconfirmed and self.roster and self.generations
                        and self.generations[self.slot-1] == self.lease.generation
                        and self.peers.get(self.slot) is self):
                    self.guide_since = max(self.stream.last.get(b"STATE", 0), self.baseline.pending_tick)
                    self.guide_enabled = True
                    self.write(b"GUIDE1 1\n")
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
                if not self.details:
                    self.reference_base = None
                self.details = True
                continue
            if line in (b"MK1", b"MK1\r"):
                self.markers = True
                self.reference_base = None
                continue
            if line in (b"B115", b"B115\r"):
                self.b115 = True
                self.reference_base = None
                continue
            if line in (b"LID1", b"LID1\r"):
                self.hatch_poses = True
                self.reference_base = None
                continue
            if line in (b"WOOD1", b"WOOD1\r"):
                self.wood_poses = True
                self.reference_base = None
                continue
            if line in (b"DR1", b"DR1\r"):
                self.door_poses = True
                self.reference_base = None
                continue
            if line in (b"POSE1", b"POSE1\r"):
                self.actor_poses = True
                self.reference_base = None
                continue
            if line in (b"WR1", b"WR1\r"):
                if (not self.wr1 and not self.timed and self.stream and self.baseline and self.baseline.route
                        and self.token and self.roster and self.generations
                        and self.generations[self.slot-1] == self.lease.generation
                        and self.peers.get(self.slot) is self):
                    self.wr1 = True
                    self.write(b"WR1 1\n")
                    self.notify_wipe()
                continue
            if line in (b"PROGRESS1", b"PROGRESS1\r"):
                # Additional request after FIRE1, before the first heartbeat.
                # Subscription is per socket; no acknowledgement or new row.
                if (not self.progress1 and self.fire1 and self.stream and self.baseline
                        and self.baseline.route and isinstance(self.seats, LiveSeats)
                        and self.timed and self.active and self.token and self.roster
                        and self.generations and self.generations[self.slot-1] == self.lease.generation
                        and self.peers.get(self.slot) is self):
                    self.progress1 = True
                    self.reset_progress_input()
                continue
            if line in (b"LESSON1", b"LESSON1\r"):
                self.lesson1 = True
                continue
            if line in (b"FIRE1", b"FIRE1\r"):
                self.fire1 = True
                continue
            if line in (b"CAST1", b"CAST1\r"):
                self.cast_poses = True
                self.reference_base = None
                continue
            if line in (b"WREF", b"WREF\r"):
                if self.baseline and self.baseline.route and not self.supervised_pairs():
                    self.clear_pair()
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
            if line in (b"JOINUPS", b"JOINUPS\r"):
                self.joinups = True
                continue
            if line in (b"TAKES", b"TAKES\r"):
                self.takes = True
                continue
            if line.startswith(b"TAKE "):
                if isinstance(self.seats, LiveSeats):
                    self.seats.controls.receive(self, line)
                continue
            if line in (b"PLACED1", b"PLACED1\r"):
                self.rescue.placement = True
                continue
            if line.startswith(b"RESCUE "):
                self.rescue.receive(self, line)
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
                if self.baseline and self.baseline.route and not self.supervised_pairs():
                    self.clear_pair()
                self.generations = ()
                announce_roster(self.peers)
                continue
            if line in (b"PAUSE", b"PAUSE\r"):
                self.pause_updates = True
                continue
            if line in (b"BASELINE", b"BASELINE\r"):
                if self.first_visit is not None:
                    self.settle_first()
                    continue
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
                        advancing = tick > self.input_tick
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
                                                      or mask != self.mask):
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
                    self.rescue.source = tick if timed and not stale and not self.paused else 0
                    if self.paused:
                        self.jano.clear()
                    self.heading = heading
                    self.seq, self.mask, self.last = seq, 0 if self.paused else mask, now
                    self.taps.note(self, now)
                    if self.audit:
                        self.input_reason = ("STALE" if stale
                                             else "PAUSE" if self.paused else "OK")
                        self.audit.write(f"RECV {audit_ns()} {self.slot} {self.lease.generation} "
                                         f"{seq} {raw_mask} {self.audit_tick()} {tick if timed else 0} "
                                         f"{self.input_reason}\n")
                    if self.opening and timed and not stale and not self.paused:
                        self.opening.receive(self)
                        if advancing and self.sample_tick and self.stream:
                            self.opening.split_receive(self, now)

        self.settle_first()

    def audit_tick(self):
        # Legacy INPUTX peers do not maintain the timed validation window.
        return self.stream.last.get(b"WORLD", 0) if self.stream else self.world_tick

    split_sample_scope = None

    def current_engine(self, tick):
        first = getattr(self.baseline.route, "first", 0) if self.baseline else 0
        return (tick and (not self.stream or tick > self.stream.base)
                and (type(first) is not int or tick >= first))

    def current_frame(self, tick):
        """Only accept controls based on a playable pair sent to this seat."""
        return (self.current_engine(tick) and self.world_tick - tick <= INPUT_AGE
                and tick in self.playable)

    def interrupted(self, tick, mask):
        """A key from before the last film, death or gate. (An open menu has the mask 0 here.)"""
        return bool(mask and self.edges and tick <= self.edges.barrier)

    async def publish_input(self, path, previous, released):
        # A map change, wipe or missing actor can retire a held command before
        # its next heartbeat. This applies to measured idle samples too.
        if (self.timed and (self.paused or self.mask or self.sample_tick)
                and (not self.current_frame(self.input_tick) or self.interrupted(self.input_tick, self.mask)
                     or (self.edges and self.edges.negotiated and self.input_tick < self.edges.ride_start))):
            self.mask, self.paused, self.sample_tick, self.heading = 0, False, 0, 0
            self.input_reason = "STALE"
        status = (0, 0) if released else (self.seq, self.mask)
        source = self.sample_tick
        heading = self.heading
        press = self.edges.pending if self.edges else None
        if released or not source:
            self.taps.rows.clear()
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
            earlier = (self.taps.before(self, status[0], time.monotonic())
                       if len(status) >= 3 and self.fence and self.fence.supports_taps() else [])
            pictures = ((source, *(r[4] for r in earlier))
                        if len(status) >= 3 and self.fence and self.fence.supports_roles() else ())
            try:
                event = getattr(self.stream, "opening_event", None)
                staging = {}
                if (event is not None and event.wake is not None and len(status) >= 3
                        and self.stream.opening_limit - 6 < source <= self.stream.opening_limit and path in event.empty):
                    staging["empty"] = event.empty.pop(path)
                committed = await publish(path, *status, guard=None if released else live,
                                          attempts=1, clock_ns=clock_ns, earlier=earlier, pictures=pictures,
                                          replace=self.fence.replace if self.audit and self.fence else None, **staging)
            except PermissionError:
                # Retry from current controls on the next pass. Never
                # stall the other seats or WORLD delivery for this one.
                # However long it is held: the game drops old input itself.
                self.input_retries += 1
                return previous
            if not committed:
                return previous
            if self.audit:
                stamp = self.fence.stamp if self.fence else audit_ns()
                self.audit.write(f"COMMIT {stamp} {self.slot} {self.lease.generation} "
                                 f"{status[0]} {status[1]} {self.audit_tick()} "
                                 f"{status[2] if len(status) >= 3 else 0} {reason}\n")
                for row in earlier:
                    self.audit.write(f"UNDER {stamp} {self.slot} {self.lease.generation} {status[0]} "
                                     f"{row[0]} {row[1]} {row[4]} {row[2]} {row[3]}\n")
            # A rename may itself have stalled. Log the actual replacement
            # above but don't admit an expired command for a new receipt.
            if len(status) >= 3 and time.monotonic() - last < RELEASE_AFTER:
                for row in earlier:
                    self.published_inputs.setdefault(row[0], row[4])
                self.published_inputs[status[0]] = source
                while len(self.published_inputs) > 256:  # up to 17 came in
                    self.published_inputs.popitem(last=False)
        self.input_retries = 0
        self.released = released
        return status

    def send_pause(self, frozen, now):
        if frozen:
            self.drop_prior = None
        if frozen and self.guide_join.rows:
            self.guide_join.clear()
        if self.pause_updates and (self.last_pause != frozen or
                                   (frozen and now >= self.next_pause)):
            self.write(b"PAUSE 1\n" if frozen else b"PAUSE 0\n")
            self.last_pause = frozen
            self.next_pause = now + PAUSE_HEARTBEAT

    def guide_row(self, kind, tick, line):
        route = self.baseline.route if self.baseline else None
        if (not self.guide_enabled or not route or not self.level_record or
                self.level_record != route.record or route.level.lower() != "learn_10" or
                not self.stream or tick <= self.guide_since or not self.current_engine(tick)):
            if self.guide_join.rows:
                self.guide_join.clear()
            return
        scene = self.seats.skip
        context = (scene.audience_revision, self.stream.base, route.first, route.level,
                   self.lease.generation, self.level_record)
        pair = self.guide_join.feed((kind, tick), line, context)
        if not pair:
            return
        guide, rows = pair
        slot = self.slot
        bit = 1 << (slot-1)
        if (self.peers.get(slot) is self and not self.unconfirmed and not self.stopping
                and not self.paused and not self.last_pause and not self.released
                and not getattr(route, "completion", None) and not self.movie
                and self.state_tick == self.sent_scene_tick == scene.last == tick
                and self.unpaired_tick != tick and self.frame_owners and self.frame_owners[0] == tick
                and scene.token == int(guide.split()[2]) and scene.level == self.level_record
                and self.generations and self.generations[slot-1] == self.lease.generation
                and (slot, self.lease.generation) in scene.audience and self.roster & bit
                and self.seats.accepts_input(self.lease, self.seats.snapshot().epoch)
                and self.frame_owners[1][slot-1] == self.seats.identities[slot-1] != 0
                and not int(rows[b"LIFE"].split()[2]) & bit
                and (slot <= 2 or (self.extra and b"EXTRA" in rows and int(rows[b"EXTRA"].split()[2]) & bit))):
            self.write(guide)

    def lum_pair_sent(self, tick):
        return (self.sent_life == self.sent_active == self.sent_owner == tick
                and self.sent_credit == self.sent_flags == self.sent_cells == tick
                and (self.slot <= 2 or self.sent_extra == tick))

    def send_live(self, kind, tick, line):
        # Only the supervised live loop calls this. LiveBaseline calls send().
        if kind == b"WORLD" and self.drop_enabled:
            self.drop_world(tick, len(line))
        self.water_live = kind == b"LESSON1"
        try:
            self.send(kind, tick, line)
        finally:
            self.water_live = False

    def drop_world(self, tick, size):
        prior, self.drop_prior = self.drop_prior, None
        proof = self.stream.drop_live
        route = self.baseline.route
        if (not proof or proof[0] != tick or tick <= self.drop_since or
                not getattr(route, "confirmed", False)):
            return
        _, context, dead, extra, packet, stamp, deadline = proof
        slot = self.slot
        bit = 1 << (slot - 1)
        if (context != self.stream.movie_context or
                context[1:] != (self.stream.base, route.first, route.level) or
                self.stream.last.get(b"WORLD") != tick or not self.current_engine(tick) or
                not self.level_record or self.level_record != route.record or getattr(route, "completion", None) or
                self.stopping or self.catch_up or self.credits_resume or self.unconfirmed or
                not self.token or self.movie or self.paused or self.last_pause or self.released or
                self.state_tick != tick or self.sent_scene_tick != tick or self.unpaired_tick == tick or
                not self.lum_pair_sent(tick) or
                not self.frame_owners or self.frame_owners[0] != tick or dead & bit or
                (slot > 2 and not (self.extra and extra & bit)) or not (self.roster and self.roster & bit) or
                self.peers.get(slot) is not self or not self.generations or
                self.generations[slot-1] != self.lease.generation or
                not self.seats.accepts_input(self.lease, self.seats.snapshot().epoch) or
                not self.frame_owners[1][slot-1] == self.seats.identities[slot-1] != 0):
            return
        identity = context, self.level_record, self.lease.generation, self.seats.identities[slot-1]
        self.drop_prior = tick, identity
        if (packet and time.monotonic() <= deadline and self.drop_joined_ns < stamp and
                0 <= _drop_clock() - stamp <= 250_000_000 and
                prior == (tick-1, identity) and self.world_tick == tick-1 and
                self.batch is not None and len(self.batch) + len(packet) + size <= 16384 and
                self.link.get_write_buffer_size() < 128 * 1024):
            self.write(packet)

    def notify_wipe(self):
        route = self.baseline.route
        end = getattr(route, "wipe_tick", 0)
        if not (self.wipe_sent < end == self.stream.base and route.record
                and route.first <= end < 0xffffffff
                and (not self.timed or self.state_tick <= end)):
            return
        if self.level_record != route.record:
            self.level_record = route.record
            self.write(route.record)
        self.wipe_sent = end
        self.first_fragment = None
        self.first_visit = None
        self.reset_progress_input()
        self.write(b"WIPE %d %d\n" % (route.first, end))

    def send(self, kind, tick, line):
        if kind in (b"DROP1", b"DROPH1"):
            return  # Never accept a cached or directly replayed effect.
        if self.wr1 and self.wipe_sent != self.stream.base:
            self.notify_wipe()
        if kind == b"WORLD" and tick == self.state_tick and self.supervised_pairs():
            # Stream already validated the header. Check before InputEdges,
            # the buffered MOVIE, playable, or either side of WREF.
            if line.split(None, 6)[5] != b"0":
                self.unpaired_tick = tick
                self.movie = None
                self.guide_join.clear()
                self.clear_pair()
                if self.edges:
                    self.edges.observe(self, kind, tick, line)
                return
            if self.progress1:
                # Check sent stamps, not just the host cache: subscriptions
                # can arrive between STATE and WORLD on the first frame.
                if not self.sent_credit == self.sent_flags == self.sent_cells == tick:
                    if not (tick == self.baseline.tick and self.baseline.terminal(self)):
                        # A MOVIE may still own the unsent STATE and PLATFORM.
                        # Preserve only that tail until a receipt or a new STATE.
                        self.progress_tail = bytes(self.movie[1]) if self.movie else None
                        self.progress_gap(tick)
                        if self.edges:
                            self.edges.observe(self, kind, tick, line)
                        return
                if (self.slot > 2 and self.sent_extra != tick
                        or self.peers.get(self.slot) is not self
                        or not self.seats.accepts_input(self.lease, self.seats.snapshot().epoch)):
                    self.unpaired_tick = tick
            # Keep full frames visible to viewers. Only a current frame
            # with both companions on this connection can drive a guest.
            if not self.current_engine(tick) or (self.timed and
                    not (self.sent_life == self.sent_active == tick)):
                self.unpaired_tick = tick
        if kind == b"LESSON1":
            # Only the local P1 hero presents this fixed-Ray lesson.
            self.lesson_pose = None
            remote = self.slot in (2, 3, 4)
            if (((remote and self.b115) or (self.slot == 1 and self.lesson1)) and self.level_record and
                    frame_key(line) == (kind, tick) and
                    self.level_record.split()[2:3] == [LESSON_SITES[line.split()[3]][0]] and
                    self.current_engine(int(line.split()[2])) and tick > self.state_tick and
                    self.active and self.scenes and self.gates and
                    self.frame_owners and self.frame_owners[0] == tick and
                    self.unpaired_tick != tick and self.peers.get(self.slot) is self and
                    self.frame_owners[1][0] == self.seats.identities[0] != 0 and
                    self.frame_owners[1][self.slot-1] == self.seats.identities[self.slot-1] != 0 and
                    self.seats.accepts_input(self.lease, self.seats.snapshot().epoch) and
                    self.baseline and self.baseline.route and
                    self.baseline.route.record == self.level_record and
                    accept_lesson(self, (self.level_record, self.baseline.route.first,
                                  self.stream.base if self.stream else 0),
                                  self.level_record.split()[2], tick, line)):
                # Bast guests still see the departing guide after P1 handback.
                if line.split()[5] == b"0" or (remote and line.split()[3] == b"115"
                                              and self.level_record.split()[2] == b"Bast_20"):
                    # STATE and WORLD can be read in different polls. A reconnect
                    # preserves actor identity while rotating the connection.
                    presenter = self.peers.get(1)
                    if (presenter and presenter.lease and self.lease and
                            (not remote or (self.baseline.published_lesson(line, presenter.lease) and
                             self.seats.accepts_input(presenter.lease, self.seats.snapshot().epoch))) and
                            not presenter.link.is_closing() and not self.link.is_closing()):
                        self.lesson_pose = (tick, self.level_record, line.split()[3],
                                            presenter.lease, self.lease)
                # P2-P4 only show the page; see shared/play/talk.py.
                if self.movie and self.movie[0].tick == tick:
                    self.movie[1].extend(line)
                else:
                    self.write(line)
                    if not remote and getattr(self, "water_live", False):
                        water_offer(self, tick, line)
            return
        if kind == b"FIRE1":
            # Same filter for live and replay. No input, guide or WREF state.
            if self.fire1 and tick > self.state_tick and self.current_engine(tick):
                route = self.baseline.route if self.baseline else None
                if route and (not self.level_record or self.level_record != route.record):
                    return
                if self.movie and self.movie[0].tick == tick:
                    self.movie[1].extend(line)  # Hold with this viewer's STATE.
                else:
                    self.write(line)
            return
        if self.guide_enabled:
            self.guide_row(kind, tick, line)
        if kind == b"GUIDE":
            return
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
                    if mask & ready & (1 << (self.slot - 1)):
                        self.sent_owner = tick
                    self.sent_active = tick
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
                if int(line.split()[2]) & (1 << (self.slot - 1)):
                    self.sent_extra = tick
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
        if kind == b"JOINUP":
            if self.joinups:
                self.write(line)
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
                self.sent_flags = tick
                self.write(line)
            return
        if kind == b"CELLS":
            if self.cells:
                self.sent_cells = tick
                self.write(line)
            return
        if kind == b"CREDIT":
            if self.credits:
                self.sent_credit = tick
                self.write(line)
            return
        if kind == b"LIFE":
            if self.air_owner:
                self.air_alive = 0 if int(line.split()[2]) & (1 << (self.slot-1)) else tick
            if self.roster is not None:
                self.sent_life = tick
                self.write(life_for_slot(line, self.slot))
            return
        # A player joining mid-frame must see the positions before its entities.
        if kind == b"STATE":
            self.catch_up = False
            self.progress_tail = None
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
            self.sent_world = tick
            if self.pending_enabled and self.lum_pair_sent(tick):
                self.stream.pending_lums.send(self,tick,len(line))
            if self.timed:
                self.world_tick = tick
                if self.unpaired_tick == tick:
                    self.clear_pair()
                else:
                    self.playable.append(tick)
            if b",P1:" in line and LESSON_POSE.search(line):
                allowed = (
                    self.b115 and (self.slot in (2, 3, 4) or (self.slot == 1 and self.lesson1)) and self.platforms and
                    self.details and self.actor_poses and self.timed and self.active and
                    self.scenes and self.gates and self.unpaired_tick != tick and
                    self.lesson_pose and self.lesson_pose[:2] == (tick, self.level_record) and
                    self.peers.get(self.slot) is self and self.lease is self.lesson_pose[4] and
                    self.peers.get(1) and self.peers[1].lease is self.lesson_pose[3] and
                    (self.slot == 1 or self.seats.accepts_input(
                        self.lesson_pose[3], self.seats.snapshot().epoch)) and
                    not self.peers[1].link.is_closing() and not self.link.is_closing() and
                    self.frame_owners and self.frame_owners[0] == tick and
                    self.frame_owners[1][0] == self.seats.identities[0] != 0 and
                    self.frame_owners[1][self.slot-1] == self.seats.identities[self.slot-1] != 0 and
                    self.current_engine(tick))
                line = lesson_world(line, self.level_record.split()[2] if allowed else None,
                                    self.lesson_pose[2] if allowed else None)
            if not self.details or not self.cast_poses or not self.actor_poses or not self.door_poses or not self.wood_poses or not self.hatch_poses or (b",M1:" in line and not self.markers):
                line = legacy_world(line, self.details, self.cast_poses, self.actor_poses, self.door_poses, self.wood_poses, self.hatch_poses, self.markers)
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
        if self.progress1:
            if (not self.completion or self.batch is not None or self.stopping or self.link.is_closing()
                    or route is not self.baseline.route or not final_tick or final_tick != self.baseline.tick
                    or not self.baseline.terminal(self)):
                return
            self.reset_progress_input()
            if self.state_tick < final_tick:
                self.replay_baseline()
            if (self.state_tick != final_tick or self.level_record != route.record
                    or not self.sent_life == self.sent_owner == final_tick
                    or (self.slot > 2 and self.sent_extra != final_tick)):
                return
            if self.sent_world != final_tick:
                # Live STATE was already staged. Repeating its prefix would
                # assert a new ACTIVE/lease or duplicate pending companions.
                if self.progress_tail:
                    self.write(self.progress_tail)
                    self.progress_tail = None
                self.send(b"WORLD", final_tick, dict(self.baseline.rows)[b"WORLD"])
        # The ready heartbeat can fall between drain and receipt commit.
        if (self.completion and self.catch_up and not self.credits_resume and
                self.batch is None and final_tick and self.baseline and
                self.state_tick < final_tick == self.baseline.tick):
            self.replay_baseline()
        if (self.completion and final_tick and self.state_tick == self.sent_world == final_tick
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
                  attempts=PUBLISH_ATTEMPTS, replace=None, clock_ns=None, empty=None, earlier=(), pictures=()):
    """Replace atomically. Windows may temporarily hold the old file open."""
    committed = False
    try:
        tmp = path.with_suffix(".tmp")
        row = str(seq) if mask is None else f"{seq} {mask}"
        if generation is not None:
            row += f" {generation}"
            if heading is not None:
                row += f" {heading}"
            if clock_ns is not None:
                row += f"@{clock_ns}"
        payload = (row + "\n" + "".join("%d %d %d %d\n" % r[:4] for r in earlier)
                   + ("S" + "".join(f" {n}" for n in pictures) + "\n" if pictures else "")).encode("ascii")
        if empty is not None:
            # This file was created with exclusive access for this publication.
            # Close it before checking expiry, and retain the same atomic rename.
            tmp = path.with_suffix(".first")
            with empty:
                if empty.write(payload) != len(payload):
                    raise OSError("Incomplete input staging write")
        else:
            tmp.write_bytes(payload)
        for attempt in range(attempts):
            if guard and not guard():
                return False  # A newer action or deadline won while the file was busy.
            try:
                if replace is None:
                    tmp.replace(path)
                else:
                    replace(tmp, path)
                committed = True
                return True
            except PermissionError:
                if attempt + 1 == attempts:
                    raise
                await asyncio.sleep(.002)
    finally:
        if empty is not None and not committed:
            with suppress(OSError):
                empty.close()
            with suppress(OSError):
                path.with_suffix(".first").unlink()


async def insist(path, *row):
    """Before the first and after the last player: up to two seconds."""
    until = time.monotonic() + 2
    while True:
        try:
            return await publish(path, *row, attempts=1)
        except PermissionError:
            if time.monotonic() >= until:
                raise
            await asyncio.sleep(.02)


class Shown:
    """The party files as the game can read them now."""
    def __init__(self):
        self.rows = {}
        self.since = None

    async def show(self, wanted):
        """Put up what changed, in this order. False if a file is held: then the
        old set stays, and the next pass tries again."""
        rows = [(path, row) for path, row in wanted if self.rows.get(path) != row]
        path = None
        try:
            for path, row in rows:
                path.with_suffix(".tmp").write_bytes((row + "\n").encode("ascii"))
            for path, row in rows:
                os.replace(path, path)  # Changes nothing, but fails if it is held.
            for index, (path, row) in enumerate(rows):
                for attempt in range(PUBLISH_ATTEMPTS if index else 1):
                    try:
                        path.with_suffix(".tmp").replace(path)
                        break
                    except PermissionError:
                        if not index or attempt + 1 == PUBLISH_ATTEMPTS:
                            raise
                        await asyncio.sleep(.002)
                self.rows[path] = row
        except PermissionError:
            now = time.monotonic()
            if self.since is None:
                self.since = now
            elif now - self.since >= 1:
                self.since = float("inf")
                print("Waiting for", path.name, "- another program holds it", flush=True)
            return False
        self.since = None
        return True


async def poll_inputs(seats, peers, paths, written):
    """One pass of the single mailbox writer, including lease deadlines."""
    seats.expire()
    retry = False
    for mailbox in tuple(getattr(seats, "rescue_cleanup", ())):
        RescueRequest.retire(seats, mailbox)
    for slot, peer in list(peers.items()):
        now = time.monotonic()
        age = now - peer.last
        if age >= DROP_AFTER or (peer.unconfirmed and now >= peer.unconfirmed[0]):
            peer.link.abort()
        closed = peer.link.is_closing()
        released = closed or age >= RELEASE_AFTER
        try:
            if getattr(peer, 'rescue', None) and peer.rescue.pending:
                await peer.rescue.poll(peer, paths[slot], released)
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
            seats.connection_revision += 1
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
        self.guide_join = GuideJoin()
        self.drop_join = DropJoin()
        self.drop_live = None
        self.pending_lums = PendingLums()
        self.movie_context = None
        self.ballot_frame = None
        self.cut = False

    def cut_tail(self):
        """The game died, perhaps within a frame. Once every whole line is read:
        drop a torn one, and let the last tick begun be the end."""
        if self.skipping:
            return
        try:
            with self.path.open("r+b") as src:
                src.seek(self.offset)
                if b"\n" in src.read():
                    return
                src.truncate(self.offset)
        except (FileNotFoundError, PermissionError):
            return
        self.last[b"STATE"] = self.last[b"WORLD"] = max(
            self.last.get(b"STATE", 0), self.last.get(b"WORLD", 0))
        self.extras.clear()
        self.guide_join.clear()
        self.drop_join.invalidate()
        self.pending_lums.invalidate()
        self.ballot_frame = self.water_staged = self.water_packet = None
        self.world_end = self.offset
        self.cut = False

    opening_reader = opening_event = None

    def retire_opening(self):
        hint, self.opening_event = self.opening_event, None
        if hint is not None:
            hint.stop()
        self.close_opening()

    def close_opening(self):
        if self.opening_reader is not None:
            src, self.opening_reader = self.opening_reader, None
            # No buffered output to lose. Never skip listener cleanup on close failure.
            with suppress(OSError):
                src.close()

    def reader(self):
        from contextlib import nullcontext
        hint = self.opening_event
        if hint is not None and hint.wake is None:
            self.retire_opening()
        if self.opening_event is None:
            return self.path.open("rb")
        if self.opening_reader is None:
            self.opening_reader = self.path.open("rb")
        return nullcontext(self.opening_reader)

    def split_waypoint(self, tick, seats, route):
        """Recover only Learn waypoint/rescue vote identity, never a viewer MovieFrame."""
        scene = seats.skip
        frame, self.ballot_frame = self.ballot_frame, None
        # MOVIE 65536 only says which line is spoken. The scene is still not a movie.
        if ((scene.movie and scene.movie.line.split()[3] != b"65536")
                or not frame or not route or not route.record):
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
        if self.cut:
            self.cut_tail()
        # A partial read can leave a future companion staged, even across
        # an engine restart. Context[1:] is (stream base, first, level);
        # a change of movie audience alone does not invalidate a vehicle.
        for kind in (b"VEHICLE", b"AIRDATA", b"FIRE1", b"LESSON1",
                     b"LIFE", b"OWNERS", b"EXTRA", *PROGRESS_ROWS):
            staged = self.extras.get(kind)
            if staged and (staged[2] or ())[1:] != (self.movie_context or ())[1:]:
                self.extras.pop(kind)
        try:
            with self.reader() as src:
                src.seek(self.offset)
                for _ in range(64):
                    raw = src.readline(MAX_LINE + 1)
                    if len(raw) <= MAX_LINE and not raw.endswith(b"\n"):
                        break  # reread partial line next time
                    self.offset = src.tell()
                    if self.skipping or len(raw) > MAX_LINE:
                        self.drop_join.invalidate()
                        self.pending_lums.invalidate()
                        self.guide_join.clear()
                        self.skipping = not raw.endswith(b"\n")
                        continue
                    if raw.startswith((b"PENDH1", b"PEND1")):
                        self.pending_lums.packet(raw, self.movie_context)
                        continue
                    if raw.startswith(b"WOK1 "):
                        item = water_row(b"WACK1 " + raw[5:], False)
                        if (item and item[0] == 2 and self.movie_context and
                                getattr(self, "water_written", None) == b"WACK1 " + raw[5:]):
                            self.water_consumed = self.movie_context[1:], item[1], raw
                        continue
                    if raw.startswith(b"WCH1"):
                        item = water_row(raw, True)
                        self.water_staged = ((item[0], item[1], raw, self.movie_context[1:])
                                             if item and self.movie_context else None)
                        continue
                    key = frame_key(raw)
                    self.pending_lums.observe(key, raw, self.movie_context)
                    self.drop_join.feed(key, raw, self.movie_context)
                    if raw.startswith((b"DROP1", b"DROPH1")):
                        continue  # never a baseline, input, guide or route event
                    guide = self.guide_join.feed(key, raw, self.movie_context)
                    if key and key[0] == b"GUIDE":
                        continue  # never release before a validated, accepted WORLD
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
                            # Supervised publishers write a contiguous prefix.
                            # A future row before this STATE is out of order;
                            # don't let it shadow the next genuine publication.
                            if self.movie_context and self.movie_context[2] is not None:
                                for kind in PROGRESS_ROWS:
                                    staged = self.extras.get(kind)
                                    if staged and staged[0] > key[1]:
                                        self.extras.pop(kind)
                            self.water_packet = getattr(self, "water_staged", None)
                            self.water_staged = None
                            for kind in BEFORE_STATE:
                                record = self.extras.get(kind)
                                if record and record[0] <= key[1]:
                                    self.extras.pop(kind)
                                    if record[0] == key[1]:
                                        if kind == b"LESSON1" and self.movie_context:
                                            _, base, first, level = self.movie_context
                                            if (not first or not level or int(record[1].split()[2]) < max(first, base+1)
                                                    or not accept_lesson(self, (base, first, level),
                                                                         level.encode(), key[1], record[1])):
                                                continue
                                        self.last[kind] = key[1]
                                        yield kind, key[1], record[1]
                        self.last[key[0]] = key[1]
                        if key[0] == b"WORLD":
                            if guide:
                                yield b"GUIDE", key[1], guide[0]
                            self.pending_lums.finish(key[1], self.movie_context, self.last)
                            self.world_end = self.offset
                            self.drop_live = self.drop_join.finish(key[1], self.movie_context, self.last)
                            try:
                                yield key[0], key[1], raw
                            finally:
                                self.drop_live = None
                        else:
                            yield key[0], key[1], raw
        except (FileNotFoundError, PermissionError):
            self.close_opening()
            return
        finally:
            if self.opening_event is not None and self.last.get(b"WORLD", 0) >= self.opening_limit:
                self.retire_opening()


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

    def cut_tail(self):
        if not self.segment(self.index + 1).exists():
            super().cut_tail()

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
            self.close_opening()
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


def hold_party(relay, owners=None):
    """From a wipe until the new process has confirmed its recovery."""
    stream = _streams.get(relay)
    if stream is None or not hasattr(stream, "hold"):
        return False
    stream.hold(owners)
    return True


def release_party(relay):
    stream = _streams.get(relay)
    if stream is not None and hasattr(stream, "release_hold"):
        stream.release_hold()


async def cut_world(folder, relay, timeout=3):
    """After the game died: its last tick, ready for the next one. None: can't tell."""
    stream = _streams.get(relay)
    if stream is None or stream.root != Path(folder):
        return None
    stream.cut = True
    deadline = asyncio.get_running_loop().time() + timeout
    while stream.cut:
        if relay.done() or asyncio.get_running_loop().time() >= deadline:
            stream.cut = False
            return None
        await asyncio.sleep(.01)
    return stream.last[b"WORLD"]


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
                stream.retire_opening()
                water_sync(stream, None, reset=True)
                stream.water_packet = stream.water_staged = None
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
    # The owner's game asks "Are you sure you want to play alone?". A launcher may ask for one player.
    solo_confirmation = True
    # Started from the game's own menu, over whichever address was chosen there.
    hosted = False

    def __init__(self, capacity, required):
        self.capacity, self.required = capacity, required
        self.started = False
        self.previous = None
        self.heartbeat = 0

    def is_local(self, link):
        peer, here = (link.get_extra_info(key)[0] for key in ("peername", "sockname"))
        return peer == here and (self.hosted or here == "127.0.0.1")

    def owner(self, peers):
        # By seat: a second window on this PC doesn't take over while the first one reconnects.
        return next((p for _,p in sorted(peers.items()) if p.lobby_local and not p.link.is_closing()), None)

    def state(self, peers, active):
        owner = self.owner(peers)
        votes = sum(1 << (i-1) for i,p in peers.items() if p.lobby_ready and not p.link.is_closing())
        occupied = sum(1 << (i-1) for i in peers)
        can_start = (owner is not None and len(peers) >= self.required and votes == occupied == active
                     and time.monotonic() - min(p.last for p in peers.values()) < RELEASE_AFTER)
        return owner.slot if owner else 0, votes, int(can_start)

    def start(self, sender, peers, active, alone=False):
        # A plain START never begins alone, also when the others left while it was on its way. The YES counts for one, not for more.
        if self.owner(peers) is sender and self.state(peers, active)[2] and alone == (len(peers) == 1):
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
    # Installed kits must never enter the source-only diagnostic listener
    # that supports recordings without a package greeting.
    if compatibility is None and (Path(__file__).resolve().parents[1] / "checksums.json").is_file():
        raise ValueError("Missing server mod version. Start the server from the launcher.")
    seats = LiveSeats(capacity, compatibility, local_first=local_first)
    seats.lobby = lobby
    if lobby:
        lobby.hosted = local_first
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
    await insist(skip_path, skip, None)
    take_path = root / "take.txt"
    await insist(take_path, "0", None)
    identities = "0 0 0 0"
    presence = "0 " + identities
    drivers = presence + " " + identities
    paused = False
    had_ready = False
    water_sync(stream, None, reset=True)
    shown = Shown()
    for path, row in ((drivers_path, drivers), (presence_path, presence), (leases_path, identities),
                      (pause_path, "0"), (roster_path, "0"), (party_path, "1")):
        await insist(path, row, None)
        shown.rows[path] = row
    for path in paths.values():
        await insist(path)
    loop = asyncio.get_running_loop()
    input_wakeup = asyncio.Event()
    opening = OpeningInputs(stream, input_wakeup)
    stream.opening_event, stream.opening_wake = None, input_wakeup
    stream.opening_paths = paths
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
                                                  input_lock, opening=opening),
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
        stream.hold = lambda owners: seats.hold(peers, owners)
        stream.release_hold = seats.release_hold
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
            timer = loop.call_later(opening.delay(peers, paused, retry_inputs), input_wakeup.set)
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
            now = time.monotonic()
            pause_mask = sum(1 << (seat - 1) for seat, p in peers.items()
                             if p.paused and not p.link.is_closing() and now - p.last < RELEASE_AFTER)
            if ready_mask:
                had_ready = True
            frozen = (pause_mask == ready_mask) if ready_mask else (pause_empty and had_ready)
            size = max(1, bin(ready_mask).count("1"))
            # One atomic read for native ownership and eligibility. The
            # separate files remain available to older diagnostic readers.
            settled = await shown.show((
                (drivers_path, current_drivers), (presence_path, current_presence),
                (leases_path, current_ids), (pause_path, str(int(frozen))),
                (roster_path, str(ready_mask)), (party_path, str(size))))
            if not settled:
                retry_inputs = True
            paused = shown.rows[pause_path] == "1"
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
            # There is no await between staging the first record and flushing.
            # Combine the rows already available, without waiting for a future
            # WORLD or delaying votes, transfers or another seat's controls.
            # drain_world also retires a wiped engine when LEVEL and the
            # next scene token are unchanged and WORLD ticks are contiguous.
            if seats.skip.last <= stream.base:
                seats.skip.reset_votes()
            if seats.controls.last <= stream.base:
                seats.controls.reset()
            seats.skip.refresh(peers, seats)
            stream.movie_context = (seats.skip.audience_revision, stream.base,
                                    getattr(route, "first", None), getattr(route, "level", None))
            for peer in peers.values():
                if peer.progress1 and peer.playable and not peer.current_engine(peer.world_tick):
                    peer.reset_progress_input()
                peer.batch = bytearray()
                if peer.wr1:
                    peer.notify_wipe()
            for kind, tick, line in stream.poll():
                # Every peer gets the current host map before its first snapshot,
                # including a late join and the first frame after a transition.
                if route:
                    route.observe(kind, tick, line)
                waypoint = stream.split_waypoint(tick, seats, route) if kind == b"WORLD" else None
                seats.skip.observe(kind, tick, line, route, split_waypoint=waypoint)
                seats.controls.observe(kind, tick, line, peers)
                baseline.observe(kind, tick, line)
                for peer in peers.values():
                    if peer.first_visit is not None:
                        if peer.settle_first(kind == b'WORLD') or kind == b'WORLD':
                            continue
                    if peer.first_fragment is not None:
                        if kind != b'WORLD' and peer.first_fragment == (peer.lesson_visit(), tick):
                            continue
                        peer.first_fragment = None
                    if peer.credits_resume:
                        continue  # The final frame can race ID and subscriptions.
                    if kind == b"WORLD" and peer.catch_up and baseline.tick == tick:
                        baseline.replay(peer)
                        continue
                    if route and peer.level_record != route.record:
                        peer.level_record = route.record
                        peer.write(route.record)
                    peer.send_live(kind, tick, line)
            for peer in peers.values():
                peer.settle_first()
                peer.flush_batch()
            water_sync(stream, peers.get(1))
            seats.controls.announce(peers)
            order = seats.controls.row()
            if order != seats.controls.written:
                try:
                    if await publish(take_path, order, None, attempts=3,
                                     guard=lambda: seats.controls.row() == order) is not False:
                        seats.controls.written = order
                except PermissionError:
                    retry_inputs = True
            current_skip = seats.skip.marker(peers, seats, route)
            if settled and current_skip != skip:
                # Either rename can yield to a disconnect, resume or drain.
                # Bind even ordinary decisions to this exact driver snapshot
                # until publication. A rotated lease can keep its owner ID.
                proof = seats.skip.bound_vote()

                def still_current():
                    return (input_base == stream.base and current == seats.driver_state(peers)
                            and seats.skip.marker(peers, seats, route) == current_skip
                            and seats.skip.bound_vote() == proof)

                try:
                    if proof:
                        if await publish(ski_path, proof, None, guard=still_current, attempts=3):
                            ski_active = True
                        else:
                            current_skip = NO_SKIP
                    elif ski_active:
                        await publish(ski_path, NO_SKIP, None, attempts=3)
                        ski_active = False
                    if current_skip != NO_SKIP and not await publish(
                            skip_path, current_skip, None, guard=still_current, attempts=3):
                        current_skip = NO_SKIP
                    if current_skip == NO_SKIP:
                        if ski_active:
                            await publish(ski_path, NO_SKIP, None, attempts=3)
                            ski_active = False
                        await publish(skip_path, NO_SKIP, None, attempts=3)
                    skip = current_skip
                    seats.skip.issued = skip != NO_SKIP
                except PermissionError:
                    retry_inputs = True  # Held. skip.txt is as it was; decide again next pass.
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
        stream.retire_opening()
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
        water_sync(stream, None, reset=True)
        rows = [(pause_path, 0, None), (skip_path, NO_SKIP, None)]
        if ski_active:
            rows.append((ski_path, NO_SKIP, None))
        rows += [(roster_path, 0, None), (leases_path, "0 0 0 0", None),
                 (presence_path, "0 0 0 0 0", None), (drivers_path, "0 0 0 0 0 0 0 0 0", None)]
        rows += [(path,) for path in paths.values()]
        if shown.rows.get(party_path) != "1":
            rows.append((party_path, 1, None))
        for row in rows:
            with suppress(PermissionError):
                await insist(*row)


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
