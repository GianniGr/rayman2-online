"""Run a paced campaign session using the patched Windows host and a private sandbox."""
import argparse
import asyncio
import ctypes
import hashlib
import ipaddress
import json
import os
import re
import secrets
import time
from concurrent.futures import ThreadPoolExecutor
from functools import partial
from pathlib import Path as Once  # one try: these are read again on the next poll
import signal
import shutil
import subprocess
import sys
import tempfile
from typing import NamedTuple, Optional

if __package__:
    from . import wipe as recovery
    from .server import cut_world, hold_party, release_party
    from .server import PORT, serve, drain_world, drivers_ready, opening_event, SessionStatus, local_server_tag, LauncherLobby
    from .campaign import Campaign, campaign_writer, installed_levels, validated_entry
    from .campaign import _digest, _optional, _unique_keys
    from .checkpoints import Checkpoints, Path, bounded as read_bounded, replace_bytes, valid_entry
    from .progress import Progress
else:
    import wipe as recovery
    from server import cut_world, hold_party, release_party
    from server import PORT, serve, drain_world, drivers_ready, opening_event, SessionStatus, local_server_tag, LauncherLobby
    from campaign import Campaign, campaign_writer, installed_levels, validated_entry
    from campaign import _digest, _optional, _unique_keys
    from checkpoints import Checkpoints, Path, bounded as read_bounded, replace_bytes, valid_entry
    from progress import Progress

ROOT = Path(__file__).resolve().parents[1]
DEMO_FRAMES = 18000
STORY_OPENING = "Jail_10"
STORY_SAVE = ROOT / "coop-saves" / "story.json"
STORY_CREDITS = ("end_10", "staff_10", 1)
STORY_ORIGIN = "rhop_10"
# The Windows regression engine has a signed frame budget and a DWORD
# millisecond wait. Renew this budget at each real map or wipe boundary.
LONG_LEVEL_FRAMES = 24 * 60 * 60 * 60


def frame_budget(args, base=0):
    continuous = bool(getattr(args,"persistent",False) and getattr(args,"frames",None) is None)
    remaining = LONG_LEVEL_FRAMES if continuous else getattr(args,"frames",None)
    if remaining is None:
        remaining = DEMO_FRAMES
    if not 0 <= base < 0xffffffff or remaining <= 0:
        raise ValueError("Invalid host frame range")
    if continuous:
        remaining = min(remaining, 0xffffffff-base)
    if base + remaining > 0xffffffff:
        raise ValueError("Checkpoint exceeds the session tick range")
    return continuous, remaining


def active(folder, capacity=2):
    """Only count seats with recent validated controls, including idle heartbeats."""
    try:
        return sum(int((Once(folder) / f"input{i}.txt").read_bytes().split()[0]) > 0
                   for i in range(1, capacity + 1))
    except (FileNotFoundError, PermissionError):
        return 0


def start_engine(command, creationflags=0, **options):
    """subprocess.Popen inside a Windows job of its own, before its first instruction."""
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    resume = ctypes.WinDLL("ntdll").NtResumeProcess
    pointer = ctypes.c_void_p
    kernel.CreateJobObjectW.argtypes, kernel.CreateJobObjectW.restype = [pointer, pointer], pointer
    kernel.AssignProcessToJobObject.argtypes = [pointer, pointer]
    kernel.IsProcessInJob.argtypes = [pointer, pointer, pointer]
    resume.argtypes, resume.restype = [pointer], ctypes.c_long
    job = kernel.CreateJobObjectW(None, None)
    if not job:
        raise ctypes.WinError(ctypes.get_last_error())
    job = subprocess.Handle(job)  # closes with the process object
    proc = subprocess.Popen(command, creationflags=creationflags | 4, **options)  # CREATE_SUSPENDED
    try:
        handle, inside = int(proc._handle), ctypes.c_int()
        if not (kernel.AssignProcessToJobObject(int(job), handle)
                and kernel.IsProcessInJob(handle, int(job), ctypes.byref(inside)) and inside.value):
            raise OSError(f"The game launcher has no job of its own ({ctypes.get_last_error()})")
        proc.job = job
        status = resume(handle)
        if status:
            raise OSError(f"The game launcher cannot run (0x{status & 0xffffffff:08x})")
    except BaseException:
        proc.kill()  # by the handle from its birth; it has not run and has no children
        proc.wait(timeout=5)
        raise
    return proc


async def stop_engine(proc, stop):
    """Ask the game loop to quit and let runtime.py clean its temporary box."""
    if proc.poll() is not None:
        return
    stop.touch()
    # By the clock: on a busy computer a pause takes longer than it says.
    until = time.monotonic() + 30
    while time.monotonic() < until:
        if proc.poll() is not None:
            return
        await asyncio.sleep(.05)
    if proc.poll() is None:
        # Only what start_engine put into this launch's job, and what that started.
        print("No game exit after 30 s. Stopping this launch's own processes.", file=sys.stderr)
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.TerminateJobObject.argtypes = [ctypes.c_void_p, ctypes.c_uint]
        if not kernel.TerminateJobObject(int(proc.job), 1):
            raise ctypes.WinError(ctypes.get_last_error())
        proc.wait(timeout=5)


class CreditsEntry(NamedTuple):
    tick: int
    source: str
    target: str
    group: int
    earned: int


def credits_permission(rules):
    """Only an explicitly reviewed scene-to-exit edge may start final credits."""
    if not rules:
        return None
    permission = None
    exits = []
    for row in rules.read_bytes().splitlines():
        fields = row.split()
        if fields[:2] == [b"#", b"CREDITS"]:
            match = re.fullmatch(rb"# CREDITS ([A-Za-z0-9_]{1,15}) ([1-9][0-9]{0,8}) ([A-Za-z0-9_]{1,15})", row)
            if not match or permission:
                raise ValueError("Invalid or ambiguous credits permission")
            permission = (match[1].decode().lower(), match[3].decode().lower(), int(match[2]))
        elif len(fields) == 10 and fields[7] == b"SCENE_TO_EXIT" and not row.startswith(b"#"):
            exits.append((fields[0].decode("ascii").lower(), fields[9].decode("ascii").lower(), int(fields[8])))
    if permission and (permission[0] == permission[1] or exits.count(permission) != 1):
        raise ValueError("Credits permission requires exactly one matching SCENE_TO_EXIT")
    return permission


class RazorVisit(NamedTuple):
    """One engine launch, including a same-level restart after a wipe."""
    nonce: str
    first: int
    trace: Optional[Path]

    def matches(self, raw, tick):
        # campaign/oso_razor_victory.h writes binary-mode ASCII, exactly one LF.
        match = re.fullmatch(rb"OSRV1 ([0-9a-f]{32}) Rhop_10 End_10"
                             rb"((?: (?:0|[1-9][0-9]{0,9})){19})\n", raw)
        if not match or match[1].decode("ascii") != self.nonce:
            return False
        fields = tuple(map(int, match[2].split()))
        if max(fields) > 0xffffffff:
            return False
        (first, exit_tick, start, third, arena, cap, life, falls, contacts, branch, before,
         terminal, activate, controller, play, token, flash, wait, request) = fields
        # Intro publication and handoff precede start. Three separate hits
        # follow it; arena two permits at most one loss per frame. Controller
        # transitions can share a frame.
        if not (0 < first == self.first <= exit_tick == tick < 0xffffffff
                and request == tick - first + 1 and start >= 3 and start + 3 <= third < arena
                and arena + falls + contacts <= terminal <= activate <= controller
                and controller <= play <= flash <= wait < request
                and cap in (24, 36, 48, 60) and life and token and falls):
            return False
        # Only the last fall can saturate at one HP. Contacts (15/reflex 4)
        # cost exactly one and can only follow entry via a nonlethal fall.
        pool = 3 * cap // 4
        if branch == 9:
            return (falls >= 2 and before in (1, 2)
                    and 2 * (falls - 1) + contacts + before == pool)
        return branch == 15 and before == 1 and contacts > 0 and 2 * falls + contacts == pool


def prepare_razor(folder, env, route, trace):
    """Arm only this engine; a stale or inaccessible sidecar disables evidence."""
    env.pop("OSO_RAZOR_NONCE", None)
    if route:
        route.razor = None
    try:
        for name in ("razor-victory.txt", "razor-victory.tmp"):
            (folder / name).unlink(missing_ok=True)
    except OSError:
        return
    if not route or route.level.lower() != STORY_ORIGIN or "OSO_TEST_LEVEL_NEXT" in env:
        return
    # A wipe retains Route.first, but the next process uses the wipe tick as base.
    first = max(route.first, route.last_world + 1)
    if env.get("OSO_TICK_BASE", "0") != str(first - 1):
        return
    nonce = secrets.token_hex(16)
    env["OSO_RAZOR_NONCE"] = nonce
    route.razor = RazorVisit(nonce, first, trace)


def record_razor(folder, route, tick):
    visit, route.razor = route.razor, None
    if not visit or not route.confirmed or tick != route.last_world or tick != route.last_state:
        return
    try:
        if (folder / "wipe.txt").exists() or (folder / "razor-victory.tmp").exists():
            return
        path = folder / "razor-victory.txt"
        raw = _optional(path, 272)
        if raw is None or not visit.matches(raw, tick):
            return
        path.unlink()
        if visit.trace is not None:
            # Archive the exact checked bytes, never a reread or the latest glob.
            replace_bytes(visit.trace.with_suffix(".victory.log"), raw)
    except (OSError, ValueError):
        return
    print("Verified OSRV1 combat Rhop_10 -> End_10", tick, flush=True)


def story_departure(folder, route, tick, target, group):
    """Only for a paired natural exit. OSRV1 is observational, not a save credential."""
    if route.level.lower() == STORY_ORIGIN and target.lower() == STORY_CREDITS[0] and group == 0:
        record_razor(folder, route, tick)
        return StoryEnding(tick)
    return None


class StoryEnding(NamedTuple):
    """Original handoff ticks survive later checkpoints and engine restarts."""
    departure: Optional[int]
    credits: Optional[int] = None

    def valid(self, progress):
        current = progress.level.lower()
        previous = (progress.previous or "").lower()
        if current == STORY_CREDITS[0]:
            return (previous == STORY_ORIGIN and self.credits is None
                    and type(self.departure) is int and 0 < self.departure < 0xffffffff)
        if (current != STORY_CREDITS[1] or previous != STORY_CREDITS[0] or progress.revision < 3
                or type(self.credits) is not int or not 0 < self.credits < 0xffffffff):
            return False
        history = tuple(name.lower() for name in progress.visited)
        if len(history) == progress.revision:
            if history[-3:] != (STORY_ORIGIN, *STORY_CREDITS[:2]):
                return False
            # A verified OSE1 credits stamp retained only the second tick.
            # Its predecessor is certain only when no visit has been repeated.
            if self.departure is None:
                return True
        return (STORY_ORIGIN in history and type(self.departure) is int
                and 0 < self.departure < self.credits)

    def pending(self, progress, *, snapshot=None):
        """Bind to the exact committed visit, including entry and transfer digest."""
        if not self.valid(progress) or self.departure is None:
            raise ValueError("Invalid Story ending route")
        raw = progress.snapshot if snapshot is None else snapshot
        digest = _digest((hashlib.sha256(raw).hexdigest(), STORY_CREDITS, STORY_ORIGIN, self))
        return f"OSE2 {self.departure} {self.credits or 0} {digest}\n".encode("ascii")

    @staticmethod
    def journal(before, after):
        # The JSON replacement selects the visit. Keep both independently
        # snapshot-bound stamps until that replacement has succeeded.
        pair = before + after
        return b"OSET1 " + hashlib.sha256(pair).hexdigest().encode("ascii") + b"\n" + pair

    @classmethod
    def select_stamp(cls, progress, raw):
        match = re.fullmatch(rb"OSET1 [0-9a-f]{64}\n"
                             rb"(OSE2 ([1-9][0-9]{0,9}) 0 [0-9a-f]{64}\n)"
                             rb"(OSE2 \2 ([1-9][0-9]{0,9}) [0-9a-f]{64}\n)", raw)
        if (not match or not int(match[2]) < int(match[4]) < 0xffffffff
                or raw != cls.journal(match[1], match[3])):
            return None
        # Never use the journal checksum itself as a credential.
        stamp = match[1] if progress.level.lower() == STORY_CREDITS[0] else match[3]
        return stamp if cls.restore(progress, stamp, 0) else None

    @classmethod
    def restore(cls, progress, raw, legacy_tick):
        # legacy_tick is supplied only after validating the old OSE1 checksum.
        if legacy_tick:
            ending = (cls(legacy_tick) if progress.level.lower() == STORY_CREDITS[0]
                      else cls(None, legacy_tick))
            return ending if ending.valid(progress) else None
        match = re.fullmatch(rb"OSE2 ([1-9][0-9]{0,9}) ([0-9]{1,10}) [0-9a-f]{64}\n", raw)
        if match:
            ending = cls(int(match[1]), int(match[2]) or None)
            if ending.valid(progress) and raw == ending.pending(progress):
                return ending
        return None

    def receipt(self, progress, tick, entry):
        """Reconstruct the only acceptable Story receipt for this final visit."""
        if (not self.valid(progress) or not self.credits
                or type(tick) is not int or not self.credits < tick <= 0xffffffff
                or (entry is not None and not valid_entry(entry, progress.level, self.credits))):
            raise ValueError("Invalid Story completion boundary")
        meta = json.loads(progress.snapshot)
        entry_sha256 = hashlib.sha256(entry).hexdigest() if entry is not None else None
        if (meta.get("campaign_id") != progress.campaign_id
                or meta.get("entry_sha256", entry_sha256) != entry_sha256):
            raise ValueError("Mismatched Story completion visit")
        proof = dict(version=2, campaign_id=progress.campaign_id, revision=progress.revision,
                     level=progress.level, previous=progress.previous, entry_sha256=entry_sha256,
                     snapshot_sha256=hashlib.sha256(progress.snapshot).hexdigest(),
                     origin=STORY_ORIGIN, departure=self.departure, credits=self.credits,
                     tick=tick, group=STORY_CREDITS[2])
        proof["sha256"] = _digest(proof)
        return proof


class Route:
    """Commit a candidate level only after a paired snapshot from its engine."""
    def __init__(self, progress, *, story=False):
        self.progress = progress
        self.story = story
        self.record = None
        self.ending_path = self.permission = None
        self.stage(1, progress.level, progress.entry)

    def ending_stamp(self, tick):
        # Revoking evidence must not change the campaign JSON. Its exact bytes
        # identify the current gameplay checkpoint slot.
        p = self.progress
        context = (p.campaign_id, p.revision, p.level, p.previous, p.entry, self.permission, tick)
        digest = hashlib.sha256(json.dumps(context, separators=(",", ":")).encode("ascii"))
        return f"OSE1 {tick} {digest.hexdigest()}\n".encode("ascii")

    def forget_ending(self):
        self.razor = None
        self.natural_from = self.credits = self.ending = None
        if self.ending_path:
            self.ending_path.unlink(missing_ok=True)

    def resume_ending(self, path, permission, checkpoint, *, inspect=False):
        """Bind to the current campaign. Never infer eligibility from visited maps."""
        self.ending_path = Path(str(path) + ".ending")
        self.permission = permission
        self.stage(checkpoint + 1, self.progress.level, self.progress.entry)
        try:
            raw = _optional(self.ending_path, 256)
        except ValueError:
            raw = b""
        if raw is None:
            return checkpoint
        if permission == STORY_CREDITS and raw.startswith(b"OSET1 "):
            raw = StoryEnding.select_stamp(self.progress, raw)
            if raw and not inspect:
                # Discard the other candidate before a retry (which could
                # produce identical JSON without a reviewed exit).
                self.compact_ending(raw)
        if not raw or len(raw) > 96 or not raw.startswith((b"OSE1 ", b"OSE2 ")):
            # Never replace an unrelated file, redirected path or unselected journal.
            self.ending_path = None
            if not inspect:
                self.check_ending_storage()
            return checkpoint
        match = re.fullmatch(rb"OSE1 ([1-9][0-9]{0,9}) [0-9a-f]{64}\n", raw)
        tick = int(match[1]) if match else 0
        if tick and raw != self.ending_stamp(tick):
            tick = 0
        ending = None
        if permission == STORY_CREDITS:
            ending = StoryEnding.restore(self.progress, raw, tick)
            if ending:
                tick = ending.credits or ending.departure
            elif self.level.lower() != permission[1]:
                tick = 0
        previous = self.progress.previous
        if (not permission or not previous or not 0 < tick < 0xffffffff
                or (checkpoint and checkpoint <= tick)
                or self.level.lower() not in permission[:2]
                or (self.level.lower() == permission[1] and
                    (previous.lower() != permission[0] or self.progress.revision < 3))):
            if not inspect:
                self.forget_ending()
            return checkpoint
        # A later gameplay checkpoint takes precedence. The credits process
        # requires the same base tick in its entry and native clock.
        base = checkpoint or tick
        self.stage(base + 1, self.progress.level, self.progress.entry)
        self.natural_from = previous
        self.ending = ending
        if self.level.lower() == permission[1]:
            # An ambiguous legacy credits handoff can still be dismissed.
            earned = ending is not None if permission == STORY_CREDITS else not self.story
            self.credits = CreditsEntry(base, previous, self.level, permission[2], int(earned))
        return base

    def check_ending_storage(self):
        # A saved route can reach the boss long after resume. Without a usable
        # companion, a live victory would survive only until the next restart.
        if (self.permission == STORY_CREDITS and self.ending_path is None
                and (self.ending or (self.story and self.level.lower() == STORY_ORIGIN))):
            raise ValueError("Cannot save the Story ending. Check the .ending companion before continuing.")

    def prepare_ending(self):
        """Publish earned handoff evidence before Campaign swaps the JSON."""
        self.check_ending_storage()
        entry = self.prepare_entry
        if not (self.ending_path and self.permission == STORY_CREDITS and self.ending):
            return entry

        def prepare(path, state, raw):
            if entry is not None:
                entry(path, state, raw)
            stamp = self.ending.pending(state, snapshot=raw)
            if self.ending.credits:
                before = StoryEnding(self.ending.departure).pending(self.progress)
                stamp = StoryEnding.journal(before, stamp)
            replace_bytes(self.ending_path, stamp)

        # Campaign uses this attribute *before* invoking the callback.
        prepare.entry_sha256 = getattr(entry, "entry_sha256", None)
        return prepare

    def compact_ending(self, stamp):
        try:
            replace_bytes(self.ending_path, stamp)
        except PermissionError:
            # A reader can block replacement after the campaign swap. Only
            # Staff can proceed on the exact journal-selected stamp; End_10
            # must discard the other candidate before any retry.
            if self.progress.level.lower() != STORY_CREDITS[1]:
                raise
            journal = _optional(self.ending_path, 256)
            if not journal or StoryEnding.select_stamp(self.progress, journal) != stamp:
                raise

    def commit_ending(self):
        if not self.ending_path:
            return
        if self.permission == STORY_CREDITS:
            if not self.ending:
                self.ending_path.unlink(missing_ok=True)
            elif self.ending.credits:
                self.compact_ending(self.ending.pending(self.progress))
            return
        if (self.permission and self.natural_from and self.natural_from == self.progress.previous
                and (self.level.lower() == self.permission[0] or
                     (self.credits and self.credits.earned and self.level.lower() == self.permission[1]))):
            replace_bytes(self.ending_path, self.ending_stamp(self.first - 1))
        else:
            self.ending_path.unlink(missing_ok=True)

    def stage(self, first, level, entry):
        self.first = first
        self.wipe_tick = 0
        self.level = self.progress.resolve(level)
        self.entry = entry
        self.prepare_entry = None
        self.pair = None
        self.confirmed = False
        self.last_state = self.last_world = 0
        self.last_life = self.last_owners = None
        self.last_yellow = None
        self.razor = None
        self.last_flags = self.last_cells = 0
        self.cell_row = self.published_cells = None
        self.registered_world = False
        self.completion = None
        self.saved_tick = 0
        self.natural_from = self.credits = self.ending = None

    def observe(self, kind, tick, line):
        if tick < self.first:
            return
        if self.razor and kind in (b"STATE", b"WORLD"):
            # The relay can discard torn rows. Never certify a gap, even if
            # the final pair and the native receipt agree on the exit tick.
            if (tick != max(self.razor.first, self.last_world + 1)
                    or (kind == b"WORLD" and tick != self.last_state)
                    or (kind == b"STATE" and self.last_state != self.last_world)):
                self.razor = None
        # Keep the native death roster independent of socket changes while
        # the supervisor drains this engine. Only same-tick rows can attest it.
        if kind == b"LIFE":
            self.last_life = tick, int(line.split()[2])
        elif kind == b"OWNERS":
            self.last_owners = tick, tuple(map(int, line.split()[2:]))
        elif kind == b"CREDIT":
            self.last_yellow = tick, int(line.split()[4])
        elif kind == b"STATE":
            self.last_state = tick
        elif kind == b"WORLD" and tick == self.last_state:
            self.last_world = tick
            if tick == self.last_flags == self.last_cells:
                self.published_cells = tick, self.cell_row
        # Stream supplies validated host companions before their STATE.
        # Keep one complete frame, not the union of a visit across wipes.
        if kind in (b"FLAGS", b"CELLS"):
            if kind == b"FLAGS":
                self.last_flags = tick
            else:
                self.last_cells = tick
                self.cell_row = line
            self.registered_world |= self.last_flags == self.last_cells
        if not self.confirmed:
            suffix = "" if self.entry is None else " " + " ".join(map(str,self.entry))
            self.record = f"LEVEL {self.first} {self.level}{suffix}\n".encode("ascii")
            if kind == b"STATE":
                self.pair = tick if line.split()[5] == b"1" else None
            if kind == b"WORLD" and tick == self.pair:
                if self.progress.advance(self.level, entry=self.entry, prepare=self.prepare_ending()):
                    self.commit_ending()
                self.confirmed = True
                print("CAMPAIGN", self.progress.revision, self.level, tick, flush=True)

    def departure_options(self, engine_base):
        # ModeChangeLevel can suppress both registrations on the last tick.
        # Never reach back through a wipe, even for a one-frame new process.
        cells = None
        if self.published_cells:
            tick, line = self.published_cells
            if engine_base < tick and tick in (self.last_world, self.last_world - 1):
                cells = tuple(map(int, line.split()[2:]))
        return dict(require_world=self.registered_world, last_yellow=self.last_yellow,
                    published_cells=cells)


def terminal_frame(marker, route):
    data = read_bounded(marker, 48)
    result = re.fullmatch(rb"([1-9][0-9]{0,9}) ([A-Za-z0-9_]{1,15}) ([1-9][0-9]{0,8})\r?\n", data)
    if not result or not route or not route.confirmed:
        raise ValueError("Invalid campaign completion marker")
    tick, level, group = int(result[1]), result[2].decode("ascii"), int(result[3])
    if (level != route.level or tick != route.last_state or tick != route.last_world
            or tick < route.first or tick > 0xffffffff):
        raise ValueError("Completion does not match the final host frame")
    return tick, level, group


def complete_campaign(marker, route, campaign_path=None, *, dismissal=None):
    """Validate terminal host evidence before notifying subscribed clients."""
    tick, level, group = terminal_frame(marker, route)
    if dismissal is not None and dismissal != (tick, level, group):
        raise ValueError("Credits completion and dismissal disagree")
    story = getattr(route, "story", False) or level.lower() in STORY_CREDITS[:2]
    if story:
        entry = getattr(route, "credits", None)
        if (not dismissal or not entry or not entry.earned
                or not route.ending or not route.ending.credits
                or not route.ending.credits <= entry.tick < tick
                or (entry.source.lower(), level.lower(), group) != STORY_CREDITS):
            raise ValueError("Missing earned Story credits dismissal")
    if campaign_path:
        path = Path(str(campaign_path) + ".complete.json")
        if story:
            p = route.progress
            slot = Progress._snapshot(Path(campaign_path), p.revision, p.snapshot)
            proof = route.ending.receipt(p, tick, slot.entry_data(level))
        else:
            proof = dict(revision=route.progress.revision, tick=tick, level=level, group=group)
        replace_bytes(path, json.dumps(proof, sort_keys=True).encode("ascii"))
    route.completion = f"COMPLETE {tick} {level} {group}\n".encode("ascii")
    print("COMPLETE", tick, level, group, flush=True)


def prepare_credits(folder, env, route):
    """Only a live, supervisor-validated transfer can arm its next process."""
    env.pop("OSO_CREDITS_ENTRY", None)
    for name in ("exit-proof.txt", "credits-dismissed.txt", "campaign-complete.txt"):
        (folder / name).unlink(missing_ok=True)
    if route and route.credits and not route.confirmed:
        env["OSO_CREDITS_ENTRY"] = " ".join(map(str, route.credits))


def finish_credits(folder, route, permission, campaign_path=None):
    """Return true for a terminal boundary, including an unearned dismissal."""
    if (folder / "wipe.txt").exists():
        if route:
            route.forget_ending()
        return False
    dismissal = folder / "credits-dismissed.txt"
    finale = folder / "campaign-complete.txt"
    if not dismissal.exists() and not finale.exists():
        return False
    entry = route.credits if route else None
    frame = None
    if dismissal.exists() or entry or (permission and route and route.level.lower() == permission[1]):
        if (not entry or not dismissal.exists() or (folder / "transition.txt").exists()
                or route.first != entry.tick + 1 or route.progress.previous != entry.source
                or permission != (entry.source.lower(), entry.target.lower(), entry.group)):
            raise ValueError("Unverified credits dismissal")
        frame = terminal_frame(dismissal, route)
        if frame[1:] != (entry.target, entry.group) or bool(entry.earned) != finale.exists():
            raise ValueError("Credits dismissal does not match the accepted entry")
        if not entry.earned:
            print("DISMISS", *frame, flush=True)
            return True
    # Other reviewed FINALE events do not pass through a credits process.
    complete_campaign(finale, route, campaign_path, dismissal=frame)
    try:
        route.forget_ending()
    except PermissionError:
        # A committed Story receipt supersedes .ending, just as on a crash
        # between replace and unlink. Keep the relay up for the final HUD.
        if not campaign_path or permission != STORY_CREDITS or not route.completion:
            raise
    return True


def fallen_party(folder, route):
    """Owners in the last frame of a wipe, by that frame's own rows. None: keep the party of now."""
    try:
        raw = read_bounded(folder / recovery.PROOF, recovery.SIZE)
    except (OSError, ValueError):
        return None  # The recovery checks report it.
    if len(raw) != recovery.SIZE or not route.last_owners:
        return None
    active, (tick, owners) = raw[88], route.last_owners
    if (tick != route.last_world or route.last_life != (tick, active)
            or sum(1 << i for i, owner in enumerate(owners) if owner) != active):
        return None
    return owners


def next_map(folder, route, permission=None):
    tick, name = (folder/"transition.txt").read_text().split()
    tick = int(tick)
    level = route.progress.resolve(name)
    if (level == route.level or not route.confirmed or tick != route.last_state
            or tick != route.last_world or not route.first <= tick < 0xffffffff):
        raise ValueError("Unexpected map boundary")
    source = route.level
    natural = credits = ending = None
    proof = folder / "exit-proof.txt"
    if proof.exists():
        match = re.fullmatch(rb"([1-9][0-9]{0,9}) ([A-Za-z0-9_]{1,15}) ([A-Za-z0-9_]{1,15}) (0|[1-9][0-9]{0,8})\r?\n",
                             read_bounded(proof, 64))
        if (not match or int(match[1]) != tick or match[2].decode().lower() != source.lower()
                or match[3].decode().lower() != level.lower()):
            raise ValueError("Natural exit proof does not match the host transition")
        natural = source
        group = int(match[4])
        if permission == (source.lower(), level.lower(), group):
            earned = route.natural_from is not None and route.natural_from == route.progress.previous
            if permission == STORY_CREDITS:
                earned = earned and route.ending is not None
                if earned:
                    ending = route.ending._replace(credits=tick)
            elif route.story or level.lower() in STORY_CREDITS[:2]:
                earned = False
            credits = CreditsEntry(tick, source, level, group, int(earned))
    entry = None
    data = folder/"transition-entry.txt"
    if data.exists():
        boundary, *values = map(int, data.read_text().split())
        if boundary != tick:
            raise ValueError("Invalid map entry")
        entry = validated_entry(values)
        data.unlink()
    if not natural:
        route.forget_ending()
    elif permission == STORY_CREDITS and level.lower() == permission[0]:
        ending = story_departure(folder, route, tick, level, group)
    route.stage(tick+1,level,entry)
    route.natural_from, route.credits, route.ending = natural, credits, ending
    return tick


def campaign_options(args):
    """Resolve paths in the launching directory, before work in private game boxes."""
    rules = getattr(args, "rules", None)
    if rules is not None:
        rules = Path(rules).resolve(strict=True)
        if not rules.is_file() or not rules.stat().st_size:
            raise ValueError("Expected a non-empty campaign rule file")
    trace_dir = getattr(args, "trace_dir", None)
    if getattr(args, "record_world", False) and trace_dir is None:
        raise ValueError("--record-world needs --trace-dir")
    if trace_dir is not None:
        trace_dir = Path(trace_dir).resolve()
        trace_dir.mkdir(parents=True, exist_ok=True)
    return rules, trace_dir


def engine_trace(env, folder, level, rules, trace_dir):
    """Rotate files on every launch, including a wipe on the same map."""
    if rules is not None:
        env["OSO_CAMPAIGN_RULES"] = str(rules)
    if trace_dir is None:
        env.setdefault("OSO_KILL_LOG", str(folder / ("kills-%d.log" % time.time_ns())))
        return None
    with tempfile.NamedTemporaryFile(dir=trace_dir, prefix="%020d-" % time.time_ns(),
                                     suffix=".trace", delete=False) as handle:
        trace = Path(handle.name)
    env["OSO_EVENT_TRACE"] = str(trace)
    for channel in ("KILL", "INTERACTION", "CREDIT", "PICKUP", "LIFE", "MOVEMENT", "POOL", "IMPACT", "HEADING"):
        env["OSO_" + channel + "_LOG"] = str(trace.with_suffix("." + channel.lower() + ".log"))
    print("Recording", level, "in", trace, flush=True)
    return trace


def check_campaign_rules(marker):
    if marker.is_file():
        raise RuntimeError("The engine rejected the campaign rules. Check the reviewed event list.")


def save_world_trace(folder, trace_dir):
    source = folder / "world.txt"
    if not source.is_file():
        return None
    with source.open("rb") as stream, tempfile.NamedTemporaryFile(
            dir=trace_dir, prefix="session-", suffix=".world.log", delete=False) as target:
        shutil.copyfileobj(stream, target)
    return Path(target.name)


def configured_world(path):
    if path is None:
        return {}
    if not __package__ and str(ROOT) not in sys.path:
        sys.path.insert(0,str(ROOT))
    from world.profiles import profile_env
    return profile_env(path)


def inspect_completion(path, progress, entry, checkpoint):
    raw = _optional(Path(str(path) + ".complete.json"), 2048)
    if raw is None:
        return None
    try:
        proof = json.loads(raw.decode("ascii"), object_pairs_hook=_unique_keys)
        if not isinstance(proof, dict):
            raise ValueError
        if set(proof) == {"revision", "tick", "level", "group"}:
            # Old FINALE records have no visit identity. Never grant them
            # completion, or let one strand a party in ineligible credits.
            if progress.level.lower() == STORY_CREDITS[1]:
                route = Route(progress, story=True)
                route.resume_ending(path, STORY_CREDITS, checkpoint or 0, inspect=True)
                if not route.credits:
                    raise ValueError
            return None
        ending = StoryEnding(proof["departure"], proof["credits"])
        expected = ending.receipt(progress, proof["tick"], entry)
        # Compare canonical encodings, including numeric types and field set.
        if _digest(proof) != _digest(expected) or (checkpoint and checkpoint > proof["tick"]):
            raise ValueError
        return expected
    except (ValueError, KeyError, TypeError, RecursionError, OverflowError) as exc:
        raise ValueError("Invalid or mismatched Story completion record") from exc


def recovery_report(path, progress=None):
    """Read the chosen visit without launching, locking, staging or repairing it."""
    path = Path(path)
    if progress is None:
        progress = Campaign(path, None, inspect=True)
    slot = Progress._snapshot(path, progress.revision, progress.snapshot)
    entry = slot.entry_data(progress.level)
    source, record = slot.choice(progress.level, 0xffffffff)
    inspection = Checkpoints(path.parent, progress.level, campaign_path=path,
                             campaign_id=progress.campaign_id, inspect_snapshot=progress.snapshot)
    count = inspection.inspect_ledgers(progress.visited, record[2] if record else entry)
    report = dict(campaign=progress.source, level=progress.level, revision=progress.revision,
                  selected=source, tick=record[0] if record else None, ledgers=count,
                  pending_ledger=bool(inspection.pending_ledger))
    if entry:
        try:
            primary = read_bounded(slot.entry, len(entry))
        except (FileNotFoundError, ValueError):
            primary = None
        report["entry"] = "primary" if primary == entry else "reserve"
    if record is None and any(p.exists() for p in (slot.path, slot.backup, slot.earned)):
        raise ValueError(f"No valid saved checkpoint for {progress.level}. Keep the save directory and restore a matching backup.")
    proof = inspect_completion(path, progress, entry, report["tick"])
    report["completed"] = proof is not None
    if proof:
        # A terminal visit has no checkpoint selected for resumption.
        report.update(selected="complete", tick=None, completion=proof)
    return report


async def periodic_save(pool, slot, folder, level):
    """The host must await each call before using the slot again."""
    loop = asyncio.get_running_loop()
    pending = loop.run_in_executor(pool, slot.save, folder, level)
    cancelled = None
    while not pending.done():
        try:
            await asyncio.shield(pending)
        except asyncio.CancelledError as exc:
            # Cancelling the waiter cannot stop an in-progress file replacement.
            # Drain even under repeated cancellation before teardown can proceed.
            cancelled = exc
        except Exception:
            break  # Propagate the original worker exception via result() below.
    if cancelled is not None:
        # Python 3.8 can lose the cause of CancelledError at a task boundary.
        # Do not let the live PermissionError retry path swallow cancellation.
        failure = pending.exception()
        if failure is not None:
            raise RuntimeError("Checkpoint failed during cancellation") from failure
        raise cancelled
    return pending.result()


async def session(folder, args, closed):
    folder = Path(folder)
    rules, trace_dir = campaign_options(args)
    continuous, remaining = frame_budget(args)
    bounded = continuous and not getattr(args, "record_world",False)
    world_config = configured_world(getattr(args, "world_profile", None))
    capacity = getattr(args, "capacity", 2)
    if capacity not in (2, 3, 4) or not 1 <= args.players <= capacity:
        raise ValueError("Minimum players must fit the configured capacity")
    checkout = (ROOT / "patched").resolve(strict=True)
    exe = (checkout / "build/Release/Rayman2.exe").resolve(strict=True)
    launcher = (ROOT / "runtime.py").resolve(strict=True)
    empty = folder / "empty.txt"
    stop = folder / "stop"
    empty.touch()
    proc = None
    route = None
    level = "Morb_00"
    if (continuous or getattr(args, "campaign", None) or getattr(args, "level", None)
            or rules is not None or trace_dir is not None or world_config):
        config = json.loads((checkout/"local.json").read_text(encoding="utf-8-sig"))
        maps = Path(config["gog"]).parent/"Data/World/Levels"
        progress = Campaign(getattr(args, "campaign", None), installed_levels(maps),
                            getattr(args, "level", None) or level, dedicated=True)
        if getattr(args, "campaign", None):
            report = recovery_report(args.campaign, progress)
            print("Campaign recovery", json.dumps(report, sort_keys=True), flush=True)
            if report["completed"]:
                return "complete"
            progress.confirm_recovery()
        if getattr(args, "story", False):
            print("Online campaign", progress.level, "visit", progress.revision,
                  "save", args.campaign, flush=True)
        route = Route(progress, story=getattr(args, "story", False))
        level = route.level
        if rules is None:
            rules = ROOT / "campaign" / "reviewed.rules"
            if not rules.is_file() or not rules.stat().st_size:
                raise ValueError("Missing bundled campaign rules")
    permission = credits_permission(rules)
    campaign_path = getattr(args, "campaign", None)
    checkpoints = Checkpoints(folder, level, campaign_path=campaign_path,
                              campaign_id=route.progress.campaign_id if route else None)
    slot = None
    slot_revision = None
    cold = None
    initial_tick = 0
    transfer = None
    if campaign_path:
        slot_revision = progress.revision
        slot = Progress.for_campaign(campaign_path, slot_revision)
        checkpoint_tick = checkpoints.request_resume(slot) or 0
        if checkpoint_tick and checkpoints.requested:
            cold = (checkpoint_tick, checkpoints.pending)
        transfer = slot.entry_data(level)
        initial_tick = route.resume_ending(campaign_path, permission, checkpoint_tick)
        if initial_tick:
            continuous, remaining = frame_budget(args, initial_tick)
            print("Resuming host checkpoint" if checkpoint_tick else "Resuming ending",
                  level, initial_tick, flush=True)

    supervisor = None

    def checkpoint_ready(*, final=False):
        """A ticket blocks both normal restore handling and all disk commits."""
        strict = supervisor and supervisor.pending is not None
        if supervisor and not supervisor.confirmed():
            if final:
                raise ValueError("Wipe: missing application acknowledgement")
            return False
        if final or strict:
            requested = checkpoints.requested
            accepted = supervisor.finish() if supervisor else checkpoints.finish()
            if strict and requested and not accepted:
                raise ValueError("Wipe: checkpoint restore failed")
        elif checkpoints.requested and checkpoints.result.exists():
            # Ordinary restores keep their previous-generation/rejection semantics.
            try:
                if checkpoints.result.read_bytes() in (b"OK\n", b"FAIL\n", b"PREVIOUS\n"):
                    supervisor.finish() if supervisor else checkpoints.finish()
            except PermissionError:
                pass
        release_party(relay)  # No ticket is open: show the game who is really here.
        return True

    save_pool = None

    async def persist_checkpoint(*, periodic=False):
        nonlocal save_pool
        nonlocal slot, slot_revision
        if route and route.confirmed:
            checkpoints.commit_departure()
        if not campaign_path or not route.confirmed or checkpoints.requested:
            return
        if slot_revision != progress.revision:
            slot_revision = progress.revision
            slot = Progress.for_campaign(campaign_path, slot_revision)
        try:
            if periodic:
                # The supervisor retains exclusive use of this visit until the
                # save drains. Only relay callbacks and peer I/O run alongside it.
                if save_pool is None:
                    save_pool = ThreadPoolExecutor(max_workers=1, thread_name_prefix="story-save")
                visit = (slot, slot_revision, route.first, route.level)
                committed = await periodic_save(save_pool, slot, folder, route.level)
                if (not route.confirmed or checkpoints.requested or
                        visit != (slot, progress.revision, route.first, route.level)):
                    raise RuntimeError("Checkpoint visit changed during save")
            else:
                # The outgoing engine is stopped. Finish synchronously before
                # the checkpoint can be used for a wipe, transfer or shutdown.
                committed = slot.save(folder, route.level)
            # A restored checkpoint predates this engine. Never announce a
            # restore, a partial native publication or a failed disk write.
            if committed and route.first <= committed <= route.last_world:
                route.saved_tick = max(route.saved_tick, committed)
        except PermissionError:
            # A Windows file share conflict while the engine publishes its
            # two files is transient. Do not mask failures of the final flush.
            if proc is None or proc.poll() is not None:
                raise

    def finish_on_stop():
        # A clean shutdown may race the last relay poll or the drain itself.
        # Only a fully drained, earned dismissal can supersede the saved visit.
        if (campaign_path and permission == STORY_CREDITS and route.credits and route.credits.earned
                and finale.is_file() and (folder / "credits-dismissed.txt").is_file()
                and not wipe.exists() and not transition.exists() and not recovery.has_proof(folder)):
            if finish_credits(folder, route, permission, campaign_path):
                return "complete"

    options = {"route": route} if route else {}
    lobby = None
    if getattr(args, "session_status", False):
        options["status"] = SessionStatus(args.players, capacity, partial(print, flush=True))
        # Both RayTogether entry points supervise with a stop file. Server.cmd
        # has its own on_ready callback and keeps its automatic start policy.
        if (getattr(args, "stop_file", None) and getattr(args, "compatibility", None)
                and not getattr(args, "on_ready", None)):
            lobby = options["lobby"] = LauncherLobby(capacity, args.players)
            options["local_tag"] = local_server_tag(ROOT, args.compatibility)
            if campaign_path:
                options["local_slot"] = {"story.json": 1, "story2.json": 2, "story3.json": 3}.get(
                    campaign_path.name.lower(), 4)
    if continuous:
        options["pause_empty"] = True
    if bounded:
        options.update(bounded_world=True,world_base=initial_tick)
    if capacity != 2:
        options["capacity"] = capacity
    if getattr(args, "compatibility", None) is not None:
        options["compatibility"] = args.compatibility
    if getattr(args, "local_first", False):
        options["local_first"] = True
    if getattr(args, "include_loopback", False):
        options["include_loopback"] = True
    notify = getattr(args, "on_ready", None)
    retain_port = getattr(args, "persistent", False) and args.port == 0
    if notify is not None or retain_port:
        def ready(port):
            # Advertise one endpoint even when the OS chooses the first port.
            if retain_port:
                args.port = port
            if notify is not None:
                notify(port)
        options["ready"] = ready
    relay = asyncio.create_task(serve(folder, args.port, args.bind, **options))
    try:
        print(f"Waiting for {args.players} active player(s) on {args.bind}", flush=True)
        while not closed.is_set():
            if relay.done():
                return relay.result()
            if ((lobby is None or lobby.started) and drivers_ready(relay)
                    and active(folder, capacity) >= args.players):
                break
            await asyncio.sleep(.05)
        if closed.is_set():
            return
        print("Starting", level, flush=True)
        env = engine_environment(args, folder, stop, capacity)
        # An entry-only resume starts this listener at tick zero. Bind just
        # this visit's slot; next_map obtains a new Progress instance.
        if slot and not initial_tick and transfer and transfer[:4] == b"OSP3":
            slot.cold_epoch = int(env["OSO_HEALTH_EPOCH"])
        env.update(world_config)
        env = recovery.clean(env)
        env = {k: v for k, v in env.items() if k.upper() != "OSO_TEAM_WIPE"}
        env.pop("OSO_BOUNDED_WORLD",None)
        env.pop("OSO_LONG_SESSION",None)
        if continuous:
            env["OSO_LONG_SESSION"]="1"
        if bounded:
            env["OSO_BOUNDED_WORLD"]="1"
        for key in ("OSO_METRICS", "OSO_TICK_BASE", "OSO_CAMPAIGN", "OSO_ENTRY"):
            env.pop(key, None)
        # Keep the listener, seats and tick sequence across fresh engine processes.
        if initial_tick:
            env["OSO_TICK_BASE"] = str(initial_tick)
        wipe = folder / "wipe.txt"
        env["OSO_RESTART"] = "1"
        transition = folder / "transition.txt"
        finale = folder / "campaign-complete.txt"
        child = None
        restarted = None  # the visit that has used up its one restart
        while remaining > 0:
            reason = "Team wipe"
            if route:
                env["OSO_CAMPAIGN"]="1"
                env["OSO_HEALTH_TRANSFER"] = "1"
                level = route.level
                env.pop("OSO_ENTRY",None)
                if route.entry is not None:
                    env["OSO_ENTRY"]=" ".join(map(str,route.entry))
            env["OSO_EXPECT_MAP"] = level
            if child is None:
                # First process of this visit, including cold restore.txt resumes.
                supervisor = (recovery.Supervisor(checkpoints, route, env)
                              if route and recovery.supported(level, env) else None)
                child = supervisor.start(env, cold=cold) if supervisor else env.copy()
                cold = None  # never carry a resume across a map change
            # Prepare process-only inputs *after* selecting this launch's pair.
            # Only a matched relay asks its campaign engine for P1 metadata.
            child["OSO_ACTOR_POSES"] = "1" if route and child.get("OSO_ACTOR_POSES", "1") == "1" else "0"
            child["OSO_PENDING_LUMS"] = "1" if route and child.get("OSO_PENDING_LUMS", "1") == "1" else "0"
            child["OSO_GUIDE_WIRE"] = ("1" if route and route.level.lower() == "learn_10"
                                       and child.get("OSO_GUIDE_WIRE", "1") == "1" else "0")
            prepare_credits(folder, child, route)
            if route:
                checkpoints.prepare_health_entry(child, transfer)
            invalid_rules = folder / "campaign-rules-error.txt"
            invalid_rules.unlink(missing_ok=True)
            if trace_dir is None and not os.getenv("OSO_KILL_LOG"):
                child.pop("OSO_KILL_LOG", None)
            trace = engine_trace(child, folder, level, rules, trace_dir)
            prepare_razor(folder, child, route, trace)
            ticketed = "OSO_WIPE_DELTA" in child
            active_timeout = 60 + remaining // 20
            pause_budget = getattr(args, "pause_budget", 3600)
            child.pop("OSO_OPENING_EVENT", None)
            hint = opening_event(relay, base=int(child.get("OSO_TICK_BASE", "0")))
            if hint:
                child["OSO_OPENING_EVENT"] = hint
            proc = start_engine(
                [sys.executable, "-B", str(launcher), str(checkout), str(exe), str(folder / "game.log"),
                 "--dx6", "--level", level, "--frames", str(remaining), "--input", str(empty),
                 "--timeout", str(active_timeout + pause_budget)],
                env=child, stdin=subprocess.DEVNULL, creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
            child = None
            saved_at = 0
            last_seen, last_progress = None, 0.0
            previous = asyncio.get_running_loop().time()
            running = 0.0
            pause_file = Once(folder) / "paused.txt"
            while proc.poll() is None and not closed.is_set():
                check_campaign_rules(invalid_rules)
                if relay.done():
                    if ticketed:
                        relay.result()
                        raise RuntimeError("Snapshot relay stopped during wipe recovery")
                    return relay.result()
                ready_to_save = checkpoint_ready()
                now = asyncio.get_running_loop().time()
                try:
                    frozen = pause_file.read_bytes().strip() == b"1"
                except (FileNotFoundError, PermissionError):
                    frozen = False
                if not frozen:
                    running += now - previous
                if continuous:
                    if route.last_world != last_seen:
                        last_seen, last_progress = route.last_world, running
                    elif running - last_progress > 120:
                        raise RuntimeError("No world progress for 120 unpaused seconds")
                previous = now
                if running > active_timeout:
                    raise RuntimeError("Engine exceeded the active session timeout")
                if ready_to_save and campaign_path and now >= saved_at:
                    await persist_checkpoint(periodic=True)
                    saved_at = now + .5
                await asyncio.sleep(.05)
            if closed.is_set():
                await stop_engine(proc, stop)
                code, proc = proc.returncode, None
                # A stop request can race an engine failure. Only clean exits
                # may flush the child's final checkpoint, including ordinary play.
                if code:
                    host_ended(folder, level, route.last_world if route else None, code)
                    raise RuntimeError(f"Game launcher exited with code {code}")
                if (campaign_path or ticketed) and not invalid_rules.exists():
                    checkpoint_ready(final=True)
                    # The destination may have published its first pair just
                    # before an orderly stop, ahead of the relay's next poll.
                    drained = None
                    if campaign_path and ((route.prepare_entry and not route.confirmed)
                                          or (route.credits and finale.is_file())):
                        drained = await drain_world(folder, relay, timeout=1, stopping=True)
                    await persist_checkpoint()
                    if drained is not None:
                        return finish_on_stop()
                return
            check_campaign_rules(invalid_rules)
            if proc.returncode:
                tick = None
                if (route and route.confirmed and not route.credits and not route.ending
                        and restarted != route.first and checkpoint_ready()
                        and not checkpoints.requested):
                    tick = await cut_world(folder, relay)
                if closed.is_set():
                    return
                if not tick or tick <= max(route.first - 1, int(env.get("OSO_TICK_BASE", "0"))):
                    host_ended(folder, level, tick or (route.last_world if route else None), proc.returncode)
                    raise RuntimeError(f"Game launcher exited with code {proc.returncode}")
                host_ended(folder, level, tick, proc.returncode, ", started again")
                # Go on as after a wipe without a ticket, from the last save on
                # disk. Trust nothing else the stopped game left behind.
                restarted, reason = route.first, "Restart after a stop"
                print(f"Game launcher exited with code {proc.returncode} on {level} at {tick}."
                      " Starting it once more.", flush=True)
                if campaign_path:
                    checkpoints._clear(level)
                # The wipe path itself drops an exit or an ending under way.
                for path in (folder / recovery.PROOF, folder / recovery.ACK):
                    path.unlink(missing_ok=True)
                if tick != route.last_world:
                    route.razor = None
                route.last_state = route.last_world = tick
                wipe.write_bytes(b"%d\n" % tick)
            if not (folder / "world.txt").is_file() or not (folder / "world.txt").stat().st_size:
                raise RuntimeError("The engine did not emit snapshots. Check the patched build.")
            # Finish the outgoing map's last pair before next_map changes the
            # route. Even a one-frame visit must be committed in trace mode.
            await drain_world(folder, relay)
            checkpoint_ready(final=True)
            await persist_checkpoint()
            if closed.is_set():
                return finish_on_stop()
            armed = recovery.has_proof(folder)
            if armed and (not supervisor or not wipe.exists()):
                raise ValueError("Wipe: evidence outside a supervised wipe")
            try:
                if finish_credits(folder, route, permission, campaign_path):
                    break
                switching = route and transition.exists() and not wipe.exists()
                if switching:
                    departure = route.departure_options(int(env.get("OSO_TICK_BASE", "0")))
                    tick = next_map(folder, route, permission)
            except ValueError:
                if route:
                    route.forget_ending()
                raise
            if switching:
                transfer = checkpoints.change_map(route.level, tick, fallback=slot,
                                                  health_epoch=int(env["OSO_HEALTH_EPOCH"]), **departure)
                route.prepare_entry = Progress.prepare_transfer(transfer, checkpoints=checkpoints)
                transition.unlink()
                env.pop("OSO_TEST_LEVEL_NEXT", None)
                print("Changing level", level, "->", route.level, flush=True)
                # drain_world advanced the clock. Let the sole mailbox writer
                # retire old timed controls and publish drops/resumes before
                # the child reads presence for its one-shot health entry.
                deadline = asyncio.get_running_loop().time() + 5
                while not drivers_ready(relay):
                    if relay.done():
                        return relay.result()
                    if asyncio.get_running_loop().time() >= deadline:
                        raise RuntimeError("Timed out publishing seats for the next map")
                    await asyncio.sleep(.01)
                if closed.is_set():
                    return
            elif wipe.exists():
                tick = int(read_bounded(wipe, 12).strip())
                if route and (tick != route.last_state or tick != route.last_world):
                    raise ValueError("Wipe does not match the final host frame")
                if not armed:
                    wipe.unlink()
                    finale.unlink(missing_ok=True)
                    # A wipe wins a simultaneous map change. Do not replay an exit
                    # from the previous engine after the next process finishes.
                    transition.unlink(missing_ok=True)
                    (folder / "transition-entry.txt").unlink(missing_ok=True)
            else:
                break
            elapsed = tick - int(env.get("OSO_TICK_BASE", "0"))
            if elapsed <= 0 or tick > 0xffffffff:
                raise RuntimeError("Invalid engine boundary")
            if continuous:
                continuous, remaining = frame_budget(args, tick)
            else:
                remaining -= elapsed
            env["OSO_TICK_BASE"] = str(tick)
            env.pop("OSO_TEST_CHECKPOINT", None)
            env.pop("OSO_TEST_DEATH", None)
            env.pop("OSO_TEST_WIPE", None)
            if not switching and remaining > 0:
                fallback = (slot if campaign_path and slot_revision == progress.revision
                            and route.confirmed else None)
                if armed:
                    # The verified source owns cleanup and selection. Never retry
                    # a failed ticket as an ordinary checkpoint or map start.
                    # The next process accepts only the party that died. Show it
                    # that one until it confirms, whoever leaves or joins by then.
                    if hold_party(relay, fallen_party(folder, route)):
                        deadline = asyncio.get_running_loop().time() + 5
                        while not drivers_ready(relay):
                            if relay.done():
                                return relay.result()
                            if closed.is_set():
                                return
                            if asyncio.get_running_loop().time() >= deadline:
                                raise RuntimeError("Timed out publishing seats for the restart")
                            await asyncio.sleep(.01)
                    child = supervisor.restart(env, route, fallback)
                else:
                    checkpoints.prepare(tick, fallback=fallback)
                    child = supervisor.rollback(env) if supervisor else env.copy()
                if reason == "Team wipe":
                    child["OSO_TEAM_WIPE"] = "1"
                if route:
                    route.wipe_tick = tick
                if checkpoints.requested:
                    print(f"{reason}. Requesting checkpoint restore on", level, flush=True)
                else:
                    print(f"{reason}. Restarting", level, "from the level start.", flush=True)

        # Let all peers receive the final paced snapshots before disconnecting.
        # A completed campaign displays a 5.5 second banner on the native
        # HUD. Keep the final state readable through the presentation.
        await asyncio.sleep(6 if route and route.completion else .25)
        if relay.done(): return relay.result()
        print("Session complete", flush=True)
        if route and route.completion:
            return "complete"
    finally:
        try:
            if proc is not None:
                await stop_engine(proc, stop)
        finally:
            if save_pool is not None:
                save_pool.shutdown(wait=True)
            relay.cancel()
            await asyncio.gather(relay, return_exceptions=True)
            if getattr(args, "record_world", False):
                capture = save_world_trace(folder, trace_dir)
                if capture:
                    print("Recorded host world", capture, flush=True)


def engine_environment(args, folder, stop, capacity):
    # A player session must not inherit forced exits, fake deaths, unlocks
    # or other diagnostics from an earlier run in the same shell.
    env = recovery.clean(os.environ)
    if getattr(args, "story", False):
        env = {k:v for k,v in env.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env.update(OSO_DIR=str(folder), OSO_PACE="1", OSO_STOP=str(stop), OSO_PLAYERS=str(capacity))
    env["OSO_RESCUE_PLACEMENT"] = "1"
    # One environment per listener, reused across engine changes and wipes.
    env["OSO_HEALTH_EPOCH"] = str(1 + secrets.randbelow((1 << 64) - 1))
    env.pop("OSO_HEALTH_ENTRY", None)
    env.pop("OSO_HEALTH_TRANSFER", None)
    if getattr(args, "local_first", False):
        env["OSO_LOCAL_FIRST"] = "1"
    else:
        env.pop("OSO_LOCAL_FIRST", None)
    return env


def host_ended(folder, level, tick, code, more=""):
    """The game's own last word, before its folder is deleted. See shared/play/hostword.py."""
    why = "no reason written"
    try:
        lines = (Once(folder) / "checkpoint.log").read_bytes()[-8192:].decode("ascii", "replace").splitlines()
        said = re.match(r"REJECT .*?([A-Z_]{3,24})$", lines[-1].strip()) if lines else None
        if said:
            why = "REJECT " + said[1]
    except OSError:
        pass
    try:
        text = (Once(folder) / "game.log").read_bytes()[-16384:].decode("ascii", "replace")
        said = re.findall(r"CRASH: exception [0-9A-Fa-fx]{1,18} at [0-9A-Fa-fx]{1,18}(?:, (?:reading|writing|executing) [0-9A-Fa-fx]{1,18})?"
                          r"(?:, (?:in|called from) [\w.-]{1,40}\+[0-9A-Fa-fx]{1,18})?", text)
        if said and code & 0x80000000:
            why = said[-1]
    except OSError:
        pass
    print("HOST ENDED", time.strftime("%Y-%m-%d %H:%M:%S"), re.sub(r"\W", "", str(level))[:16], int(tick or 0), f"0x{code & 0xffffffff:08x}", why + more, flush=True)


async def watch_stop(path, closed):
    while not closed.is_set():
        if path.is_file():
            closed.set()
            return
        await asyncio.sleep(.2)


async def sessions(args, closed):
    """Reopen only after a clean completion. Campaign saves live outside scratch."""
    while not closed.is_set():
        folder = tempfile.mkdtemp(prefix="oso-")
        try:
            result = await session(Path(folder), args, closed)
        finally:
            for _ in range(20):
                shutil.rmtree(folder, ignore_errors=True)
                if not os.path.exists(folder):
                    break
                await asyncio.sleep(.1)  # Held for a moment. Never end the host over scratch files.
        if result == "complete" and (getattr(args, "story", False) or getattr(args, "campaign", None)):
            print("Campaign complete. Shared progress saved.", flush=True)
            return
        if not getattr(args, "persistent", False) or closed.is_set():
            return
        print("Session ended. Reconnect after the next READY.", flush=True)
        # Allow shutdown to interrupt rollover. A failed launch propagates
        # instead of repeatedly starting an unhealthy game process.
        try:
            await asyncio.wait_for(closed.wait(), 1)
        except asyncio.TimeoutError:
            pass


async def run(args):
    if getattr(args, "recovery_check", False):
        print(json.dumps(recovery_report(args.campaign), indent=2))
        return
    if (ROOT/"checksums.json").exists() or not (ROOT/"private_kit/launch.py").is_file():
        if not getattr(args, "compatibility", None) or not (ROOT/"launch.py").is_file():
            raise ValueError("Missing local mod version. Start from the launcher.")
        import launch
        launch.require_compatibility(ROOT, args.compatibility)
    closed = asyncio.Event()
    loop = asyncio.get_running_loop()
    monitor = asyncio.create_task(watch_stop(args.stop_file, closed)) if getattr(args, "stop_file", None) else None
    previous = signal.signal(signal.SIGINT, lambda *_: loop.call_soon_threadsafe(closed.set))
    try:
        with campaign_writer(getattr(args, "campaign", None)):
            await sessions(args, closed)
    finally:
        signal.signal(signal.SIGINT, previous)
        if monitor:
            monitor.cancel()
            await asyncio.gather(monitor, return_exceptions=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--bind", type=ipaddress.IPv4Address, default="127.0.0.1",
                     help="Default loopback. Use a private LAN or VPN interface for remote players.")
    cli.add_argument("--port", type=int, default=PORT)
    cli.add_argument("--capacity", type=int, choices=(2, 3, 4),
                     help="Native slots. Three and four are experimental and require EXTRA support.")
    cli.add_argument("--players", type=int, choices=(1, 2, 3, 4), default=2,
                     help="Minimum active players before launch, up to --capacity.")
    cli.add_argument("--persistent", action="store_true",
                     help="Reopen after each clean session. Clients must reconnect after READY. "
                          "Use --campaign to resume saved checkpoints across sessions.")
    cli.add_argument("--frames", type=int, help="Explicit total test budget. By default run 18000 frames, or renew on level changes with --persistent.")
    cli.add_argument("--pause-budget", type=int, default=3600,
                     help="Extra wall-clock seconds per engine run for unanimous pauses (0..86400).")
    cli.add_argument("--campaign",type=Path,help="Host progress JSON to create or resume")
    cli.add_argument("--recovery-check", action="store_true",
                     help="Inspect --story or --campaign save choices without changing files or starting a server.")
    cli.add_argument("--story", action="store_true",
                     help="Start at the New Game opening or resume shared progress. Defaults to four slots, "
                          "two required players and coop-saves/story.json. Runs continuously unless --frames is set.")
    cli.add_argument("--level",help="Initial installed map for a new or temporary campaign")
    cli.add_argument("--trace-dir", type=Path, help="Record per-map campaign and gameplay evidence outside the temporary game folder")
    cli.add_argument("--rules", type=Path, help="Use a reviewed campaign event file for this host")
    cli.add_argument("--world-profile", type=Path, help="Reviewed object and collectible mappings shared with clients")
    cli.add_argument("--record-world", action="store_true", help="Keep a copy of the session snapshot stream in --trace-dir")
    cli.add_argument("--stop-file", type=Path, help="Shut down this session when this file appears")
    args = cli.parse_args(argv)
    if args.capacity is None:
        args.capacity = 4 if args.story else 2
    if args.story:
        args.level = args.level or STORY_OPENING
        args.campaign = args.campaign or STORY_SAVE
        if args.frames is None:
            args.persistent = True
    if args.recovery_check and not args.campaign:
        cli.error("--recovery-check requires --story or --campaign PATH")
    if not 0 <= args.pause_budget <= 86400:
        cli.error("--pause-budget must be 0..86400")
    if args.players > args.capacity:
        cli.error("--players cannot exceed --capacity")
    if not 0 <= args.port <= 65535 or (args.frames is not None and not 1 <= args.frames <= 216000):
        cli.error("Use port 0..65535 and 1..216000 frames")
    return args


if __name__ == "__main__":
    args = parse_args()
    if os.name != "nt" and not args.recovery_check:
        sys.exit("This engine launcher requires Windows")
    try:
        asyncio.run(run(args))
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
        sys.exit(str(exc))

