"""Mine_10 direct-start diagnostic, four claimed loopback peers.

python -B -m qa.mine_board --record --stage arrival --ticks 3000
python -B -m qa.mine_board --record --stage arrival --probe-shot --ticks 750
python -B -m qa.mine_board --record --stage control --ticks 6000
python -B -m qa.mine_board --audit buildlogs/evidence/diagnostic-mine-...

The direct start lacks World 1095. --probe-shot measures one ordinary
air shot and turns back; this is always a failed arrival.
Add --synthetic-grapple explicitly to
both --record and --audit for an isolated, unsaved 1095-only control.
This can only return diagnostic_passed, never passed or campaign credit.

Approach checks the opening, #37 and real movement. Arrival waits inside
the boarding radius for #38's own trigger, even without a movie adapter.
Dialogue adds one ballot (delay P4 through the first held-action wait).
Launch checks #39, 1116 and the installed #19; control challenges the pilot.
These are bounded attempts, never an earned entry, rescue or campaign clear.
Only --record launches. A failed stage still prints observations.
"""
import argparse
import asyncio
from contextlib import nullcontext, redirect_stdout
import json
import math
import os
from pathlib import Path
import re
import shutil
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net import checkpoints as cp, host
from net.campaign import Campaign
from net.client import Client
from net.progress import Progress
from net.server import life_for_slot
from qa import grapple_live, mask_profiles
from qa.astro_route import mailboxes, relay_inputs
from qa.checkpoint_live import world_fields
from qa.ending_handoff import DIAGNOSTIC, FORBIDDEN, ROOT, RULES, digest, inventory, require
from qa.grapple_script import matches
from qa.guide_guests import observe_votes
from qa.learn30_route import ai_watch, steer
from qa.mask_handoff import EXE, VOTE_MASKS
from qa.opening_holds import one_file, unique_fields
from qa.projectile_heading import MODEL, bearing, error, facing, trajectories
from qa.progress_events import FLAGS, WORDS
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows
from qa.ski_ride import FIRE, HEADING, JUMP, LEFT, RIGHT, SUBSCRIBE, entity, xyz


MAP = "Mine_10"
WATCH = ai_watch(1, 19, 21, 37, 38, 39, 44, 49)
IDS = {1: (0, 0), 19: (14, 18), 21: (9, 20), 34: (18, 26), 35: (19, 27),
       37: (18, 26), 38: (20, 28), 39: (21, 29), 44: (20, 33), 49: (23, 34)}
STAGES = ("approach", "arrival", "dialogue", "launch", "control")
KEYS = (720, 962, 963, 1095, 1112, 1113, 1114, 1115, 1116, 1117, 1143, 1188)
MARKER = (-85.88, 93., 41.21)
ANCHOR = (-70.2247, 86.9393, 53.7275)
SWING = (65, 66)
GROUND = (0, 1, 2, 3, 215)
HIGH_BANK = "high-bank-21"  # r19 replay
ROUTE = "bank-window-21"
PROBE = "bank-shot-21"
SYNTHETIC = "synthetic-mine-1095"
MARK = "DIAGNOSTIC-SYNTHETIC.txt"
SCOPE = "Synthetic Mine_10 World 1095 only. No campaign, save or earned credit."
BOARD = (-122.89, 43.33, 34.84)  # #38.d1, not the controller's position
SHIP = ["19", "14", "18", "2"]
ZONE = "eCond_CollidePersoZDDNoWithPerso"
HELD = "eCond_PressedBut"
TURN = ((0, 15, LEFT), (27, 42, RIGHT), (54, 108, FIRE))


def layout():
    base = mask_profiles.levels()
    data = mask_profiles.image(base, MAP)
    mask_profiles.source_script(data, mask_profiles.MASKS[-1])
    # Mine #18 sets d49/d50 AFTER the pre-actor entry readback.
    matches(data, 0x124b83+21*8, (2, 11), (2, 12), (23, 0x1b5ad8), (11, 49), (12, 1),
            (2, 11), (2, 12), (23, 0x1b5ad8), (11, 50), (12, 1))
    matches(data, 0x129543, (0, 2), (1, 66), (0, 8), (2, 11), (11, 19), (12, 1))
    matches(data, 0x12f267+8, (1, 10), (0, 11), (12, 1), (11, 0))
    # #37 I2r1 sets bit 28, waits 1000, then clears it before I2->3.
    matches(data, 0x12f267+37*8, (4, 174), (12, 28), (12, 1), (5, 0), (12, 1000),
            (4, 174), (12, 28), (12, 0), (4, 341), (12, 60), (4, 69), (28, 0x791681c))
    matches(data, 0x134653+8, (1, 6), (2, 24), (11, 3), (3, 17), (11, 1), (11, 6))
    matches(data, 0x142e57+37*8, (1, 44), (14, 0x199224))
    matches(data, 0x126bb7, (4, 83), (0, 11))
    matches(data, 0x12662b+5*8, (1, 44), (14, 0x199134), (1, 48), (11, 4), (12, 300))
    matches(data, 0x12662b+51*8, (4, 346))
    # Hero I4, then the projectile's targeting macro and mask-8 probe.
    fix = mask_profiles.read_level(base, "Fix.sna")
    matches(fix, 0x6b4051, (2, 11), (11, 99), (3, 248), (2, 12), (23, 0x1b5ad0), (11, 42), (12, 1095))
    matches(fix, 0x700dc5, (39, 0x22d18b8))
    _, ptr = mask_profiles.cage_readers(fix)
    require(ptr(ptr(ptr(0x700dc5))) == 0x703759, "Wrong projectile targeting macro")
    matches(fix, 0x7037e1, (3, 113), (12, 32))
    matches(fix, 0x7037e1+11*8, (11, 48), (13, 0x420c0000), (13, 0x420c0000))
    matches(fix, 0x701121, (0, 0), (2, 12), (23, 0x1a22d0), (11, 99), (0, 8),
            (4, 22), (11, 19), (12, 1), (17, 8))


# Replay the original direct journals, including the failed low-bank shot.
OLD_BANK = (
    ("shore", -78, 95, 40), ("launch_lip", -75, 96, 40),
    ("swing", -70, 80, 51), ("perch", -70, 77, 52),
    ("beam", -66.5, 61, 52), ("beam_end", -66, 54, 52),
    ("arch", -75, 48, 52), ("arch_end", -84, 44, 51),
)
# 0x5e764:34/33/27 is higher and farther back. The collision mesh
# 0x62160:29/31/30 faces DOWN; aim over the nose at 18/23/22 instead.
# Climb onto 8/9/15/14, then glide from the roof to 0x65f84:18/28/7.
# The remaining run-ups use 0xb0e8c, 0xb22e4, 0xb2b70, 0xb7de4,
# 0x9708c, 0x94e64, 0x93bb0 and 0x9a6f8.
COURSE = (
    ("shore", -84, 102, 41.8), ("launch_lip", -81, 100, 40.9),
    ("swing", -69.7, 77.5, 59.1), ("perch", -67.7, 72.3, 58.5),
    ("roof", -67, 68, 61.8), ("rim", -69, 63.3, 62),
    ("arch", -77.4, 47.4, 52), ("arch_end", -80, 44.8, 50.6),
    ("plank", -84, 28, 44), ("plank_end", -80, 11, 44),
    ("walk", -77.5, 0, 44), ("corner", -73, -20, 44),
    ("opening", -68, -21, 44), ("bend", -73, -37, 42),
    ("tunnel", -103, -42, 39), ("mouth", -117, -38, 39),
    ("lip", -121, -16, 39), ("landing", -125, -6, 37),
    ("cp34", -124, 6.5, 37), ("pier_end", -123.5, 12, 37),
    ("pier", -122.5, 23, 34.5), ("board", -121, 37, 34.5),
)
GAPS = {"swing", "roof", "beam", "arch", "plank", "walk", "landing", "pier"}


def lum(frame):
    actor = entity(frame, 21)
    if (actor and actor[1:3] == ["Lums", "BNT_grappinable"] and int(actor[3]) & 0x17 == 6
            and math.dist(xyz(actor), ANCHOR) < .02):
        return xyz(actor)


def pitch(point, target):
    return math.degrees(math.atan2(target[2]-point[2], math.dist(point[:2], target[:2])))


def aligned(f, pos, target, tolerance):
    yaw, aim = int(f["KEYS"][4]), bearing(pos, target)
    return yaw and aim is not None and error(facing(yaw), aim) < tolerance


class Pilot:
    """Replayed offline from socket-visible frames, never from native logs."""

    def __init__(self, stage):
        self.stage = stage
        self.route = ROUTE
        self.leg = 0
        self.marker = self.depart = self.inside = self.scene = self.installed = self.pulse = None
        self.jump = self.swing = self.release = self.stop = None
        self.applied = self.low = self.fire = self.blocked = None
        self.takeoff = self.fired = None
        self.reached = {}

    @property
    def legacy(self):
        return self.route is None

    @property
    def course(self):
        return OLD_BANK+COURSE[len(OLD_BANK):] if self.legacy else COURSE

    def hook(self, t, f, pos, clip):
        """Shoot on the rise, then wait for the far side of the actual arc."""
        probe = self.route == PROBE
        window = self.route != HIGH_BANK
        target = lum(f)
        if not f.get("CELLS") or not target or (not key(f, 1095) and not probe):
            self.blocked = self.blocked or (t, "World 1095 clear" if target else "missing active #21")
            return 0
        if probe and key(f, 1095):
            self.blocked = self.blocked or (t, "expected locked shot probe")
        if self.blocked:
            return 0
        held = int(f["KEYS"][0])
        if window and self.fire and held & FIRE:
            self.fired = self.fired or t
        if window and self.fire and t-self.fire >= 12 and not self.fired:
            self.blocked = t, "unapplied fire"
            return 0
        if probe and self.fire and t-self.fire >= 12:
            # Reverse before the bank slopes into the lethal pool. No
            # attachment/release path, even if a stray swing clip appears.
            if t-self.fire < 48 and math.dist(pos[:2], self.takeoff[:2]) > 1:
                return steer(pos, self.takeoff)
            self.blocked = t, "World 1095 clear; shot probe only"
            return 0
        nose = COURSE[self.leg][1:]
        if self.release:
            drive = 0 if window and math.dist(pos[:2], nose[:2]) < .85 else steer(pos, nose)
            return drive | (JUMP if t-self.release < 15 else 0)
        if not probe and (self.fired if window else self.fire) and clip in SWING:
            self.swing = self.swing or t
        if self.swing:
            self.low = min(pos[2], self.low if self.low is not None else pos[2])
            direction = steer(pos, nose)
            if (clip in SWING and t-self.swing >= 39 and pos[1] < target[1]-2
                    and pos[2] >= max(target[2]+.5, self.low+5)
                    and (not window or not (t % 3 or held & JUMP))):
                self.release = t
                return direction | JUMP
            return direction
        direction = steer(pos, target)
        self.jump = self.jump or t
        self.takeoff = self.takeoff or pos
        if held & JUMP:
            self.applied = self.applied or t
        if not self.applied:
            if t-self.jump >= 12:
                self.blocked = t, "unapplied jump"
                return 0
            return direction | JUMP
        age = t-self.applied
        # Fix 0x7037e1 tests 35 degrees from the projectile, not Ray's
        # feet. Leave margin for the muzzle offset and the six-tick windup.
        # A sampled mask only goes out every third frame. Don't latch an
        # in-cone observation on a frame that cannot send the shot.
        ready = t % 3 == 0 and not held & (JUMP | FIRE) and pos[2] > self.takeoff[2]+.5
        if (not self.fire and 21 <= age <= 33 and pitch(pos, target) < 32 and (not window or ready)
                and aligned(f, pos, target, 30)):
            self.fire = t
        if age > 75 or (not self.fire and age > 33):
            self.blocked = t, "no #21 swing" if self.fire else "outside shot cone"
            return 0
        return direction | (JUMP if age < 15 else 0) | (FIRE if self.fire and t-self.fire < 12 else 0)

    def step(self, t, f):
        pos = pose(f)[0]
        if int(f["LIFE"][0]) or min(hp(f)[:4]) <= 0 or f["EGATE"] != ["0"]:
            self.stop = self.stop or (t, "life/gate")
        if self.stop:
            return 0
        if self.depart and not self.installed and math.dist(pos, BOARD) < 15:
            self.inside = self.inside or t
        if f["SCENE"] != ["0"]:
            if self.inside:
                self.scene = self.scene or (t, int(f["SCENE"][0]))
            return 0
        if f.get("VEHICLE", [])[:4] == SHIP:
            self.installed = self.installed or t
            if self.stage != "control" or not self.scene or f["VEHICLE"][4:7] != ["1", "1", "14"]:
                return 0
            # Fresh idle after installation, not the final on-foot sample.
            # Only P1 transmits steering. Other sockets see their own
            # (possibly suppressed) SAMPLE, never the pilot's sequence.
            ack = int(f["SAMPLE"][0] if "SAMPLE" in f else f["SAMPLES"][1])
            if not self.pulse and t >= self.installed+16 and ack and f["KEYS"][0] == "0":
                self.pulse = (t+5)//3*3
            if self.pulse:
                return next((key for a, b, key in TURN if a <= t-self.pulse < b), 0)
            return 0
        if self.installed or self.scene or self.inside or t < 327:
            return 0
        if not self.depart:
            if math.dist(pos, MARKER) > 1.15:
                self.marker = None
                return steer(pos, MARKER)
            self.marker = self.marker or t
            if t-self.marker < 66:
                return 0
            self.depart = t
        if pos[2] < 30:
            self.stop = t, "below route"
            return 0
        if self.stage == "approach" and (t-self.depart >= 36 or self.leg >= 1):
            return 0
        clip = int(f["KEYS"][8]) >> 16
        course = self.course
        while self.leg < len(course):
            name, x, y, z = course[self.leg]
            distance = math.dist(pos[:2], (x, y))
            # r19 entered the diagonal at 480. Catch it at full run on
            # 34/33/27, before the downhill drift to the old lip cutoff.
            run_up = (self.route in (ROUTE, PROBE) and name == "launch_lip"
                      and 41.15 <= pos[2] <= 41.7 and clip == 2 and int(f["KEYS"][0]) == steer(pos, ANCHOR)
                      and aligned(f, pos, ANCHOR, 15))
            landing = not self.legacy and name in GAPS
            if (distance > (2.4 if run_up else 1.65) or abs(pos[2]-z) > (1.1 if landing else 3)
                    or landing and (clip not in GROUND or name == "swing" and not self.release)):
                break
            self.reached[name] = t
            self.leg += 1
            self.jump = self.applied = None
        if self.leg == len(course):
            return 0
        if t-next(reversed(self.reached.values()), self.depart) > 420:
            self.stop = t, "stalled at "+name
            return 0
        key = steer(pos, (x, y))
        if t-self.depart < 24 and (t-self.depart) % 12 >= 9:
            return 0
        if name not in GAPS:
            return key
        if not self.legacy:
            if name == "swing":
                return self.hook(t, f, pos, clip)
            # Short roof hop; for the longer gaps re-press A to glide.
            # Release the glide over the landing before arming another jump.
            self.jump = self.jump or t
            if int(f["KEYS"][0]) & JUMP:
                self.applied = self.applied or t
            age = t-(self.applied or self.jump)
            glide = name != "roof" and 37 <= age < 160 and distance > 2.4 and clip not in GROUND
            return (key if distance > .85 else 0) | (JUMP if age < 17 or glide else 0)
        self.jump = self.jump or t
        age = t-self.jump
        if name == "swing":
            if clip in SWING:
                self.swing = self.swing or t
            if self.swing:
                if t-self.swing >= 30 and (pos[1] < 85 or t-self.swing >= 85):
                    self.release = self.release or t
                return key | (JUMP if self.release and t-self.release < 18 else 0)
            return key | (JUMP if age < 18 else 0) | (FIRE if 9 <= age < 60 else 0)
        return key | (JUMP if age < 18 or 37 <= age < 85 else 0)


def ballot(stage, seat, pilot, status, tick, token, delay):
    if stage not in STAGES[2:] or not pilot.scene or not token or not status:
        return False
    start, movie = pilot.scene
    return (token == movie and status[1:] == (movie, 15, VOTE_MASKS[seat-1])
            and status[0] < tick and (seat != 4 or tick >= start+delay))


def pilot_for(plan):
    pilot = Pilot(plan["stage"])
    pilot.route = plan.get("route")
    return pilot


async def stream(peer, folder, plan):
    pilot = pilot_for(plan)
    seat = peer.slot
    with (folder/f"p{seat}.log").open("xb") as out:
        out.write(f"ID {seat}\n".encode())
        peer.writer.write(SUBSCRIBE+b"FLAGS\nCELLS\nSAVED\nVOTES\n")

        async def send(t, key=0):
            peer.seq += 1
            axis = f" {HEADING}" if seat == 1 and key and not pilot.installed else ""
            line = f"INPUTT {peer.seq} {key} {t}{axis}\n".encode()
            peer.writer.write(line)
            out.write(line)
            await peer.writer.drain()

        await send(0)
        t, status, voted, frame = 0, None, False, {}
        while True:
            try:
                line = await peer._line() if t else await asyncio.wait_for(peer._line(), .1)
            except asyncio.TimeoutError:
                await send(0)
                continue
            if not line:
                return
            require(not line.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(line)
            kind, tick, *values = line.decode("ascii").split()
            if kind == "VOTE":
                status = tuple(map(int, [tick, *values]))
            elif kind in ("LIFE", "CELLS", "MAXHP", "SCENE", "EGATE", "KEYS", "SAMPLE", "STATE", "EXTRA", "VEHICLE", "WORLD"):
                frame[kind] = values
            if kind == "WORLD":
                t = int(tick)
                key = pilot.step(t, frame)
                if t < plan["ticks"]:
                    if t % 3 == 0:
                        await send(t, key if seat == 1 else 0)
                    token = int(frame["SCENE"][0])
                    if not voted and ballot(plan["stage"], seat, pilot, status, t, token, plan["delay"]):
                        vote = f"SKIP {t} {token}\n".encode()
                        peer.writer.write(vote)
                        out.write(vote)
                        await peer.writer.drain()
                        voted = True
                frame = {}


def control_entry():
    """Same World-only payload as grapple_live, without opening a campaign slot."""
    records = [cp.SCRIPT.pack(3, 0, 0, i, 4 if kind == 5 else 1, kind, 0x5084, 1, 0,
                              value.to_bytes(4, "little"))
               for (i, kind), value in zip(sorted(cp.WORLD_SCALARS), grapple_live.NATIVE_FLAGS)]
    records.extend(cp.SCRIPT.pack(3, 0, 0, 42, 4, 21, 0x5084, 1, i, value.to_bytes(4, "little"))
                   for i, value in enumerate(grapple_live.CONTROL_WORDS, 1))
    body = (cp.HEADER.pack(b"OSP2", MAP.encode(), 1, 0, 0, 0, 0) + bytes(4)
            + len(records).to_bytes(4, "little") + b"".join(records))
    entry = body + cp.checksum(body).to_bytes(4, "little")
    require(len(records) == 52 and cp.valid_entry(entry, MAP, 1)
            and cp.registered_awards(entry) == {1095}, "Invalid isolated grapple fixture")
    return entry


async def session(work, folder, plan):
    synthetic = plan["mode"] == SYNTHETIC
    if synthetic:
        require(work.name.startswith("oso-mine-control-") and not any(work.iterdir())
                and Path(os.environ["OSO_PROFILE"]) == work/"profile"
                and (folder/MARK).read_text() == SCOPE+"\n", "Expected an empty private grapple control")
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4, persistent=True,
                           level=MAP, campaign=None if synthetic else folder/"campaign.json",
                           rules=RULES, trace_dir=folder,
                           record_world=True, frames=plan["ticks"], pause_budget=0)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], [server]
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        if synthetic:
            # Checkpoints clears the private mailbox before listen. The
            # engine cannot start until all four seats have been claimed.
            with (work/"checkpoint-state.entry").open("xb") as out:
                out.write(control_entry())
        for seat in SEATS:
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Wrong seat or missing claim")
        tasks.extend(asyncio.create_task(stream(p, folder, plan)) for p in peers)
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record(stage, ticks, delay, *, synthetic_grapple=False, probe_shot=False):
    if probe_shot:
        require(stage == "arrival" and not synthetic_grapple, "Shot probe requires a locked direct arrival")
    if synthetic_grapple:
        require(stage in STAGES[1:] and 360 <= ticks <= 18000 and 30 <= delay <= 6000,
                "Synthetic grapple requires arrival or later and bounded settings")
    layout()
    plan = dict(version=1, mode="diagnostic-start", level=MAP, stage=stage, ticks=ticks,
                delay=delay, players=4, route=PROBE if probe_shot else ROUTE, host=digest(EXE), rules=digest(RULES),
                sna=mask_profiles.DIGESTS[MAP], watch=WATCH)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    if synthetic_grapple:
        plan.update(mode=SYNTHETIC, synthetic_grapple_bit=1095)
    prefix = f"diagnostic-{SYNTHETIC}-" if synthetic_grapple else "diagnostic-mine-"
    folder = Path(tempfile.mkdtemp(prefix=prefix, dir=base))
    print(SCOPE if synthetic_grapple else "Mine evidence", folder, flush=True)
    label = SCOPE if synthetic_grapple else "Direct Mine_10. No campaign credit."
    (folder/DIAGNOSTIC).write_text(label+"\n", encoding="ascii")
    if synthetic_grapple:
        (folder/MARK).write_text(SCOPE+"\n", encoding="ascii")
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-mine-control-" if synthetic_grapple else "oso-mine-") as tmp:
        work = Path(tmp)
        for name in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "TMPDIR"):
            clean[name] = tmp
        clean.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder), OSO_AI_WATCH=WATCH,
                     OSO_WATER_TRACE="1", OSO_ENTRY_TRACE="1", OSO_MAP_LOG="1",
                     OSO_MINE_LOG=str(folder/"mine.log"), OSO_SHOT_LOG=str(folder/"shot.log"),
                     OSO_AIM_LOG=str(folder/"aim.log"))
        writer = nullcontext() if synthetic_grapple else host.campaign_writer(folder/"campaign.json")
        try:
            with patch.dict(os.environ, clean, clear=True), writer, \
                    (folder/"accepted.log").open("x", encoding="ascii") as votes, observe_votes(votes), \
                    (folder/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
                asyncio.run(asyncio.wait_for(session(work, folder, plan), 150+ticks/15))
        finally:
            for name in (*FORBIDDEN, "maps.txt", "checkpoint.log", "checkpoint.txt", "checkpoint-state.bin",
                         "checkpoint-state.log", "checkpoint-state.entry", "entry-update.log",
                         "transition.txt", "exit-proof.txt", "restore.txt", "restore-previous.txt", "collectibles.entry"):
                if synthetic_grapple and name in (MARK, "checkpoint-state.bin", "checkpoint.txt"):
                    continue
                if (work/name).is_file():
                    shutil.copyfile(work/name, folder/name)
            plan["files"] = inventory(folder)
            (folder/"handoff.json").write_text(json.dumps(plan, indent=2), encoding="ascii")
    require(plan["host"] == digest(EXE), "Host changed during recording")
    return folder


def key(f, number):
    word, bit = divmod(number-1, 32)
    return bool(int(f["CELLS"][word]) & (1 << bit))


def describe(frames, plan, report):
    pilot = pilot_for(plan)
    commands = {0: (0, 0)}
    for t, f in frames.items():
        mask = pilot.step(t, f)
        if t % 3 == 0 and t < len(frames):
            commands[t] = mask, HEADING if mask and not pilot.installed else 0
    before = pilot.installed or len(frames)+1
    foot = {t: pose(f)[0] for t, f in frames.items() if t < before}
    report.update(ticks=len(frames), pilot=vars(pilot), last=pose(frames[len(frames)])[0],
                  closest={name: min((round(math.dist(p, target), 3), t, p) for t, p in foot.items())
                           for name, target in (("37", MARKER), ("21", ANCHOR),
                                                ("38.d1", BOARD))},
                  path=[(t, p, frames[t]["KEYS"][0], int(frames[t]["KEYS"][8]) >> 16)
                        for t, p in foot.items() if t >= 255 and (t-255) % 30 == 0][:60],
                  world_keys={k: changes((t, key(f, k) if "CELLS" in f else None)
                                         for t, f in frames.items()) for k in KEYS})
    for field in ("OWNERS", "SCENE", "LIFE", "VEHICLE", "KEYS"):
        size = 7 if field == "VEHICLE" else 4 if field == "KEYS" else 5
        report[field.lower()] = changes((t, f.get(field, [])[:size]) for t, f in frames.items())[:50]
    report["hp"] = changes((t, hp(f)) for t, f in frames.items())[:30]
    report["next_target"] = pilot.course[pilot.leg] if pilot.leg < len(pilot.course) and not pilot.inside else None
    report["swing_attempt"] = dict(
        world_1095=report["world_keys"][1095],
        first_jump=next((t for t in foot if int(frames[t]["KEYS"][0]) & JUMP), None),
        first_space=next((t for t in foot if int(frames[t]["KEYS"][0]) & FIRE), None),
        first_clip=next((t for t in foot if int(frames[t]["KEYS"][8]) >> 16 in SWING), None))
    return pilot, commands


def projectiles(trace, frames, report):
    """Keep the first actual projectile separate from P1's closest approach."""
    attempt = report.get("swing_attempt")
    if not attempt or not trace.with_suffix(".pool.log").exists():
        return
    tracks = trajectories(trace.parent)
    for (slot, launch), track in sorted(tracks.items(), key=lambda item: item[0][1]):
        if not attempt["first_space"] or launch < attempt["first_space"] or launch not in frames:
            continue
        point = track[0][1]
        attempt["shot"] = dict(slot=slot, launch=launch, origin=point, last_place=track[-1][0],
                               pitch_to_21=round(pitch(point, ANCHOR), 2),
                               closest=min((round(math.dist(p, ANCHOR), 4), t) for t, p in track),
                               continuous=all(t == u+1 and math.dist(p, q) < 2
                                              for (u, p), (t, q) in zip(track, track[1:])))
        if len(track) > 1:
            heading, aim = bearing(point, track[1][1]), bearing(point, ANCHOR)
            if heading is not None and aim is not None:
                attempt["shot"].update(initial_pitch=round(pitch(point, track[1][1]), 2),
                                       initial_yaw_error=round(error(heading, aim), 2))
        break


def native(trace, frames, report):
    # A single direct visit has no relay offset. Prove that before joining
    # local AI/EDGE times to wire ticks or a last-completed-tick approval.
    clock = 0
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            clock += 1
            require(r == ["LEVEL", str(clock), str(clock), MAP], "Wrong native clock")
    require(clock == len(frames), "Missing native frames")
    edges = report["edges"] = {uid: [] for uid in IDS}
    entries = report["entry"] = []
    movies = report["movies"] = []
    shots = report["projectile_edges"] = []
    events = rows(trace)
    require(next(events, None) == ["VISIT", "1", MAP], "Wrong native visit")
    last = 1
    previous = None
    for kind, tick, *fields in events:
        t = int(tick)
        require(last <= t <= clock+1, "Broken edge clock")
        last = t
        if kind == "EDGE":
            level, *numbers = fields
            uid, family, model, reflex, a, b = map(int, numbers)
            require(level == MAP and reflex in (0, 1), "Wrong map or edge")
            if uid in IDS:
                require((family, model) == IDS[uid], f"Wrong actor #{uid}")
                edges[uid].append((t, reflex, a, b))
            elif uid >= 65537 and (family, model, reflex) == (5, 5, 0):
                shots.append((t, uid-65537, a, b))
            previous = t, uid, reflex, a, b
        elif kind == "ENTRY":
            require(fields in (["BEGIN", "35"], ["END", "35"]), "Wrong opening")
            require(previous == ((t, 35, 0, 4, 2) if fields[0] == "BEGIN" else (t, 1, 1, 14, 4)),
                    "Unbound entry event")
            entries.append((t, fields[0]))
        elif kind == "AUTO":
            event, actor, token = fields
            require(event in ("SCENE", "END_SCENE") and actor == "38" and int(token) > 0,
                    "Unrelated movie")
            require(event != "SCENE" or previous == (t, 38, 0, 3, 4), "Unbound movie")
            movies.append((t, event, int(token)))
        else:
            raise ValueError(f"Unexpected {kind} in direct visit")
    life = report["life_events"] = []
    ground = {}
    for r in rows(trace.with_suffix(".life.log")):
        if r[0] == "WATER1" and r[2] == "1":
            ground[int(r[1])] = r[6] == "1" and r[9] == "1"
        elif r[0] in ("DEATH", "UNOWNED", "WIPE", "PAUSE", "MARKER_SAVE"):
            life.append(r)
    # The observer gives operation names and booleans, not DSG/mailbox
    # values. Keep the entire .trace.ai and identify call sequences only.
    calls = {}
    last = 1
    previous = None
    ranges = report["boarding_range_hits"] = []
    deaths = report["native_deaths"] = []
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t, uid, r, v = map(int, (local, actor, rule, value))
        require(level == MAP and last <= t <= clock+1 and uid in IDS and
                not node.startswith("eProc_ChangeMap"), "Foreign AI or exit")
        if node.startswith("eProc_PlayerIsDead"):
            deaths.append((t, uid, node))
        last = t
        if previous == (t, 38, 1, "eFunc_DistanceToWP", -1) and (uid, r, node, v) == (38, 1, "eCond_Lesser", 1):
            ranges.append(t)
        previous = t, uid, r, node, v
        if (uid in (19, 37, 38, 39, 44, 49) or node == "eProc_SetMainActor"
                or uid == 21 and node == "eCond_HitByCollider"
                or uid == 1 and node == "eFunc_GenerateObject"):
            calls.setdefault((uid, r, node, v), []).append(t)
    report["ai"] = {f"{i}:{r}:{node}:{v}": [len(ts), ts[0], ts[-1]]
                    for (i, r, node, v), ts in calls.items()
                    if node in (HELD, ZONE, "eCond_CollideWithGround", "eFunc_DistanceToWP",
                                "eCond_JustPressedBut", "eProc_ReadAnalogJoystick", "eProc_SetMainActor",
                                "eFunc_GenerateObject", "eProc_SetBooleanInArray", "eProc_ActivateBut",
                                "eProc_ActivateObject", "eProc_DesactivateObject", "eProc_RelativeMovePerso",
                                "eCond_HitByCollider")}
    report["ground"] = changes(ground.items())[:40]
    projectiles(trace, frames, report)
    if deaths:
        raise ValueError(f"Native death {deaths[0]}; World 1095 at start: {key(frames[1], 1095)}")
    return calls, ground


def verify_control(folder, frames, report):
    require((folder/"checkpoint-state.entry").read_bytes() == control_entry()
            and not any(folder.glob("campaign.json*")) and not any(folder.glob("*.osc*"))
            and not any((folder/name).exists() for name in ("checkpoint-state.bin", "checkpoint.txt")),
            "Mixed save or invalid synthetic grapple entry")
    expected = [["ENTRY", MAP]]
    for phase, words in enumerate((grapple_live.NATIVE_WORDS, grapple_live.CONTROL_WORDS), 1):
        if phase == 2:
            expected.append(["APPLIED", "1"])
        expected.extend([["FLAGS", str(phase), *map(str, grapple_live.NATIVE_FLAGS)],
                         ["CELLS", str(phase), *map(str, words)]])
    require(list(rows(folder/"entry-update.log")) == expected, "Expected only World 1095 before actor logic")
    require(tuple(map(int, frames[1]["FLAGS"])) == (0, 0, 255, 0, 1, 1, 0)
            and tuple(map(int, frames[1]["CELLS"])) == grapple_live.CONTROL_WORDS
            and report["world_keys"][1095] == [(1, True)]
            and all(int(f["CELLS"][34]) in (64, 64 | (1 << 27)) for f in frames.values()),
            "Missing or changed synthetic World")


def verify_air_shot(trace, frames, pilot, calls, ground, report):
    """Prove the applied airborne shot independently of any attachment."""
    attempt = report["swing_attempt"]
    jump, fire, shot = attempt["first_jump"], attempt["first_space"], attempt.get("shot")
    require(jump and fire and shot and pilot.depart < jump < fire <= shot["launch"] <= fire+12
            and any(ground.get(t) for t in range(jump-3, jump+1))
            and ground.get(shot["launch"]) is False
            and pose(frames[shot["launch"]])[0][2] > pose(frames[jump-1])[0][2]+.5,
            "Missing on-foot jump and airborne P1 shot")
    slot, launch = shot["slot"], shot["launch"]
    log = [r for r in rows(trace.parent/"shot.log") if r[1] == MAP and int(r[4]) == slot]
    alloc, = [r for r in log if r[2:4] == [str(launch), "ALLOC"]]
    lease = int(alloc[8])
    require(alloc[0] == "SHOT" and int(alloc[5]) > 0 and alloc[6:8] == ["0", "1"]
            and lease > 0 and alloc[9:] == ["1", *MODEL] and lease == report["actor_lease"]
            and launch in calls.get((1, 1, "eFunc_GenerateObject", -1), ())
            and math.dist(shot["origin"], pose(frames[launch])[0]) < 5
            and shot["continuous"], "Unbound P1 shot")
    releases = [int(r[2]) for r in log if r[0] == "SHOT" and r[3] == "RELEASE" and r[5:9] == alloc[5:9]]
    require(len(releases) == 1, "Missing or ambiguous P1 projectile release")
    end = releases[0]
    require((launch, slot, 1, 2) in report["projectile_edges"] and launch < end <= len(frames)
            and shot["last_place"] <= end and not any(
                launch < int(r[2]) < end and r[3] in ("ALLOC", "RELEASE") for r in log),
            "Unbound P1 projectile lifetime")
    report["air_shot"] = dict(jump=jump, fire=fire, launch=launch, slot=slot, serial=int(alloc[5]),
                              lease=lease, release=end)
    return shot, end


def verify_hook(trace, frames, pilot, calls, ground, report):
    """A control must earn the tether physically, even with 1095 staged."""
    shot, end = verify_air_shot(trace, frames, pilot, calls, ground, report)
    slot, launch = shot["slot"], shot["launch"]
    edges = report["projectile_edges"]
    hits = [t for t, s, a, b in edges if (s, a, b) == (slot, 2, 4) and launch < t < end]
    require(len(hits) == 1 and hits[0]-1 <= shot["last_place"], "Missing or ambiguous #21 attachment")
    hit = hits[0]
    near, at = shot["closest"]
    hero = report["edges"][1]
    require(near < 4 and abs(at-hit) <= 3 and lum(frames[hit]) and (hit, slot, 4, 3) in edges
            and all(any(t == hit and reflex == k and b == 8 for t, reflex, _, b in hero) for k in (0, 1))
            and any(hit <= t < hit+10 and (t, 1, 1, 2) in report["edges"][21]
                    for t in calls.get((21, 2, "eCond_HitByCollider", 1), ())),
            "Missing #21 hit or linked native grapple")
    impacts = list(rows(trace.with_suffix(".impact.log")))
    require(["IMPACT", MAP, str(hit), "21", "9", "20", "GWRITE", "10", "1", "1"] in impacts
            and any(["IMPACT", MAP, str(t), "21", "9", "20", "GREAD", "10", "1", "1"] in impacts
                    for t in calls.get((21, 2, "eCond_HitByCollider", 1), ()) if hit <= t < hit+10),
            "No owner-bound #21 acknowledgement")
    require(pilot.swing and pilot.release and hit <= pilot.swing < pilot.release <= end
            and 39 <= end-hit <= 180 and end+10 in frames
            and sum(int(frames[t]["KEYS"][8]) >> 16 in SWING for t in range(hit, end)) >= .8*(end-hit)
            and pose(frames[hit])[0][1] > ANCHOR[1] > pose(frames[end])[0][1]
            and pose(frames[end])[0][2]-min(pose(frames[t])[0][2] for t in range(hit, end)) >= 5
            and any((t, 0, 8, 25) in hero and (t, 1, 8, 16) in hero for t in range(end-1, end+4))
            and any(int(frames[t]["KEYS"][0]) & JUMP and not int(frames[t-1]["KEYS"][0]) & JUMP
                    for t in range(end-4, end+2))
            and pose(frames[end+10])[0][2] > pose(frames[end])[0][2]+.5,
            "Missing swing arc or fresh release jump")
    report["grapple"] = dict(launch=launch, attached=hit, release=end, slot=slot, serial=report["air_shot"]["serial"])


def peer_check(folder, seat, frames, pilot, commands, polls, relay, delay):
    """Reconstruct the socket projection including the seat-specific SAMPLE."""
    log = rows(folder/f"p{seat}.log", socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    owners = frames[1]["OWNERS"]
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=owners, LEVEL=["1", MAP])
    received, commits = relay
    sent, votes, saved, decision = {}, [], [], None
    t, last, acks, seen = 1, 0, 0, set()
    for kind, *fields in log:
        if kind == "INPUTT":
            n, mask, src, *axis = map(int, fields)
            expected, heading = commands[src]
            require(not seen and n == len(sent)+1 and src == t-1 and mask == (expected if seat == 1 else 0)
                    and axis == ([heading] if seat == 1 and heading else [])
                    and received[seat][n][:2] == (src, mask), f"P{seat} wrong timed command at {src}")
            sent[n] = src, mask
        elif kind in hello:
            require(t == 1 and fields == hello.pop(kind), f"P{seat} wrong {kind}")
        elif kind == "NAME":
            require(t == 1 and fields == [fields[0], "Player", fields[0]], "Unexpected name")
        elif kind == "SAVED":
            stamp, level = fields
            require(not seen and level == MAP and (saved[-1] if saved else 0) < int(stamp) < t,
                    "Invalid checkpoint echo")
            saved.append(int(stamp))
        elif kind == "VOTE":
            stamp, token, mask, yes = map(int, fields)
            require(not seen and stamp == t-1 and token == int(frames[stamp]["SCENE"][0]) > 0
                    and mask == 15 and len(votes) < len(VOTE_MASKS) and yes == VOTE_MASKS[len(votes)],
                    f"P{seat} wrong vote at {stamp}")
            votes.append((stamp, token, mask, yes))
        elif kind == "SKIP":
            stamp, token = map(int, fields)
            require(not decision and not seen and t-1 == stamp < len(frames) and votes
                    and int(frames[stamp]["SCENE"][0]) == token
                    and ballot(pilot.stage, seat, pilot, votes[-1], stamp, token, delay), "Wrong SKIP")
            decision = stamp, token
        else:
            require(t in frames and int(fields[0]) == t and kind not in seen, f"P{seat} stale {kind}")
            f = frames[t]
            order = ["LIFE", "FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS", "ACTIVE"]
            if "VEHICLE" in f:
                order.append("VEHICLE")
            order.extend(("SAMPLE", "STATE", "WORLD"))
            require(kind == order[len(seen)], f"P{seat} expected {order[len(seen)]} at {t}")
            if kind == "LIFE":
                life = f"LIFE {t} {' '.join(f[kind])}\n".encode()
                expected = life_for_slot(life, seat).decode().split()[2:]
            elif kind == "ACTIVE":
                expected = ["15"]
            elif kind == "SAMPLE":
                gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
                mask = int(f["KEYS"][seat-1])
                if seq:
                    src, raw = sent[seq]
                    at, owner, committed = commits[seat, seq]
                    require(last <= seq and gen == owner == int(owners[seat-1]) and raw == committed == mask
                            and 0 < src <= at < t <= src+15 and polls.get((t, seat)) == (seq, gen, mask),
                            f"P{seat} unbound or stale SAMPLE at {t}")
                    acks += 1
                    last = seq
                else:
                    require(not mask and not gen, f"P{seat} unsampled keys")
                expected = [str(seq)]
            else:
                expected = f[kind]
            require(fields[1:] == expected, f"P{seat} divergent {kind} at {t}")
            seen.add(kind)
            if kind == "WORLD":
                require(not hello, "Incomplete handshake")
                t += 1
                seen.clear()
    require(t == len(frames)+1 and not seen and sent.get(1) == (0, 0) and acks >= 12
            and len(sent) == len(received[seat])
            and [src for src, _ in sent.values() if src] == list(range(3, len(frames), 3)),
            f"P{seat} incomplete stream, sends or acknowledgements")
    return dict(votes=votes, saved=saved, decision=decision, acknowledgements=acks, sends=len(sent))


def party(folder, frames, pilot, commands, plan, report):
    if plan["mode"] == SYNTHETIC:
        verify_control(folder, frames, report)
    else:
        require(report["world_keys"][1095] == [(1, False)], "Unexpected 1095 in direct start")
        game = Campaign(folder/"campaign.json", None, inspect=True)
        require(game.level == MAP and game.revision == 1 and game.campaign_id and game.previous is None
                and not game.entry and game.visited == (MAP,), "Not a fresh direct campaign")
    for t, f in frames.items():
        health = hp(f)
        require(f["OWNERS"] == ["1", "2", "3", "4"] and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["LIFE"] == ["0"]*5 and all(0 < health[i] <= health[i+4] for i in range(4))
                and f["WORLD"][3] == "0" and f["EGATE"] == ["0"] and not any(map(int, f["KEYS"][1:4])),
                f"Lost owner, interrupted life, guest input or incomplete World at {t}")
        require("FLAGS" in f and "CELLS" in f and not any(key(f, k) for k in (1115, 1117))
                and not (key(f, 1116) and (not pilot.inside or t <= pilot.inside)),
                f"Missing World or premature story flags at {t}")
    polls = mailboxes(folder, len(frames), complete=True)
    relay = relay_inputs(folder, frames[1]["OWNERS"])
    peers = report["peers"] = {}
    for seat in SEATS:
        peers[seat] = peer_check(folder, seat, frames, pilot, commands, polls, relay, plan["delay"])
        require(all(peers[seat][k] == peers[1][k] for k in ("votes", "saved")), "Divergent votes or SAVED")
    require(not any(r[0] in ("DEATH", "UNOWNED", "WIPE") for r in report["life_events"]), "Interrupted life")
    if plan["stage"] in STAGES[:2]:
        require(not list(rows(folder/"accepted.log")) and not (folder/"skip-applied.txt").exists()
                and len(peers[1]["votes"]) <= 1, "Unexpected approval")


def checkpoint(folder, frames, report):
    """A marker transition and a durable CP2 are different observations."""
    path = folder/"checkpoint.log"
    records = list(rows(path)) if path.exists() else []
    if report.get("synthetic_grapple_bit"):
        require(records[:1] == [["ENTRY", MAP, "PLAYER"]] and not report["peers"][1]["saved"],
                "Missing synthetic entry or unexpected SAVED")
        records = records[1:]
    report["captures"] = records
    require(all(r[0] == "CAPTURE" and r[1:3] == ["CP2", MAP] and r[-1] in ("OVERLAP", "SAI", "PLACEMENT")
                for r in records), "Unexpected restore or forced checkpoint")
    report["committed_37"] = None
    for event in report["life_events"]:
        if event[0] != "MARKER_SAVE" or event[3] != "37":
            continue
        t, seat = int(event[2]), int(event[4])
        f = frames[t]
        marker = entity(f, 37)
        require(event[1] == MAP and event[5:7] == ["15", "0"] and seat in SEATS and marker
                and marker[1:3] == ["GenCheckpoint", "CHR_CheckP"] and int(marker[3]) & 0x15 == 4
                and math.dist(xyz(marker), MARKER) < .02 and math.dist(xyz(marker), pose(f)[seat-1]) <= 1.501
                and math.dist(xyz(marker), tuple(map(float, event[7:10]))) < .01, "Wrong #37 marker")
        if t not in report["peers"][1]["saved"]:
            continue
        slot = Progress.for_campaign(folder/"campaign.json", 1)
        candidate = slot.candidate(MAP, t)
        require(candidate, "Missing committed CP2")
        at, raw, state, _ = candidate
        row = raw.decode("ascii").split()
        fields = world_fields(state)
        require(at == t and len(row) == 15 and ["CAPTURE", *row, "OVERLAP"] in records
                and math.dist(pose(f)[seat-1], tuple(map(float, row[3*seat:3*seat+3]))) < .01
                and [int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS]
                == list(map(int, f["FLAGS"]+f["CELLS"])), "Wrong committed CP2 or World")
        report["committed_37"] = dict(tick=t, seat=seat, owner=int(f["OWNERS"][seat-1]))


def intelligence(report, uid):
    return [(t, a, b) for t, reflex, a, b in report["edges"][uid] if not reflex]


def marker_contact(trace, calls, report, begin, end, depart):
    """Bind the positive ZDD test to #37's completed I2, not to the CP2 save."""
    edges = intelligence(report, 37)
    hits = calls.get((37, 1, ZONE, 1), ())
    done = [t for t, a, b in edges if (a, b) == (2, 3)]
    require(len(hits) == len(done) == 1 and begin < hits[0] <= done[0]
            and end < done[0] <= depart, "Missing #37 contact or departure")
    hit, finish = hits[0], done[0]
    # The opening can carry P1 through ZDD before controls unlock.
    # Demand the complete observed 12-tick cadence and ordered calls;
    # an arbitrary earlier collision, a save or a late edge won't do.
    wait = "eMetaAction_FrozenWait"
    bit = "eProc_ChangeOneCustomBit"
    expected = [(hit, ZONE, 1), (hit, "eProc_SaveSoundEventInSlotMemory", -1), (hit, bit, -1)]
    expected.extend((t, wait, -1) for t in range(hit, hit+73, 12))
    expected.extend((finish, node, -1) for node in
                    (bit, "eProc_SetBrainComputeFrequency", "eProc_ChangeMyComport"))
    actual = []
    for _, tick, uid, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t = int(tick)
        if t > finish:
            break
        if uid == "37" and hit <= t and rule == "1":
            actual.append((t, node, int(value)))
            if node == "eProc_ChangeMyComport":
                break
    require(finish == hit+72 and [(a, b) for t, a, b in edges if t <= finish] == [(1, 2), (2, 3)]
            and edges[0][0] < hit and actual == expected, "Unbound #37 contact or frozen wait")
    report["marker_37"] = dict(contact=hit, completed=finish)


def approach(trace, frames, pilot, calls, ground, report):
    entries = report["entry"]
    require(len(entries) == 2 and [e for _, e in entries] == ["BEGIN", "END"], "No #35 entry release")
    begin, end = [t for t, _ in entries]
    require(1 < begin < end and (begin, 4, 2) in intelligence(report, 35)
            and (end, 1, 14, 4) in report["edges"][1] and (end, 0, 11, 10) in report["edges"][1]
            and all(f["KEYS"][:4] == ["0"]*4 for t, f in frames.items() if t <= end),
            "Wrong opening or early controls")
    require(pilot.depart and pilot.marker > end
            and math.dist(pose(frames[pilot.marker])[0], MARKER) <= 1.15, "Missing #37 contact or departure")
    marker_contact(trace, calls, report, begin, end, pilot.depart)
    stop = pilot.inside or len(frames)
    driven = {t for t in range(pilot.depart, stop+1) if int(frames[t]["KEYS"][0]) & 15
              and math.dist(pose(frames[t-1])[0], pose(frames[t])[0]) > .02}
    report["driven"] = len(driven)
    shore = pilot.course[0][1:3]
    require(len(driven) >= 12 and any(ground.get(t) for t in driven)
            and min(math.dist(pose(frames[t])[0][:2], shore) for t in driven) < math.dist(MARKER[:2], shore)-1
            and all(math.dist(pose(frames[t-1])[0], pose(frames[t])[0]) < 3
                    for t in range(pilot.marker+1, stop+1)), "Unproven movement or discontinuous approach")
    headings = set()
    for r in rows(trace.with_suffix(".heading.log")):
        if r[0] == "HEADING1" and r[2] == "1" and int(r[1]) in frames:
            t = int(r[1])
            if t in driven and r[4] == MAP and int(r[8]) == HEADING and r[6:8] == frames[t]["SAMPLES"][:2] \
                    and r[5] == frames[t]["KEYS"][0] and math.dist(tuple(map(float, r[9:])), (0, 1)) < .001:
                headings.add(t)
                require(int(r[3]) > 0 and report.setdefault("actor_lease", int(r[3])) == int(r[3]),
                        "Changed P1 actor lease")
    require(len(headings) >= 6, "Missing applied P1 heading")


def arrival(frames, pilot, calls, report):
    edges = intelligence(report, 38)
    require(pilot.inside and [(a, b) for _, a, b in edges[:2]] == [(1, 3), (3, 4)],
            "Missing native #38 I1->3->4 boarding")
    t = edges[1][0]
    require(t in frames and t in report["boarding_range_hits"] and pilot.depart < pilot.inside <= t and
            min(math.dist(pose(frames[u])[0], BOARD) for u in (t-1, t)) < 15
            and t in calls.get((38, 1, "eProc_ChangeMyComport", -1), ())
            and any(t-4 <= u <= t for u in calls.get((49, 1, "eCond_CollideWithGround", 1), ())),
            "No paired #49 ground / #38 range trigger")
    report["arrival"] = t


def dialogue(folder, frames, calls, report):
    start = report["arrival"]
    movies = report["movies"]
    token = int(frames[start]["SCENE"][0])
    require(token and movies[:1] == [(start, "SCENE", token)] and len(movies) <= 2,
            "Missing accepted boarding scene")
    stop = movies[1][0] if len(movies) == 2 else len(frames)+1
    require((len(movies) == 1 or movies[1][1:] == ("END_SCENE", token))
            and all(int(f["SCENE"][0]) == (token if start <= t < stop else 0)
                    and (not (start < t < stop) or f["KEYS"][:4] == ["0"]*4) for t, f in frames.items())
            and not calls.get((38, 2, "eCond_JustPressedBut", 1))
            and not any(b == 8 for _, _, b in intelligence(report, 38)), "Skipped or interrupted movie")
    peers = report["peers"]
    votes = peers[1]["votes"]
    accepted = list(rows(folder/"accepted.log"))
    require(len(accepted) == 4 and len(votes) == 5 and votes[0][0] >= start and votes[-1][0] < stop,
            "Missing unanimous vote")
    for seat, (tag, *fields) in enumerate(accepted, 1):
        last, source, movie, voter, generation, owner = map(int, fields)
        require(tag == "ACCEPT" and (movie, voter, generation, owner) == (token, seat, seat, seat)
                and peers[seat]["decision"] == (source, token)
                and votes[seat-1][0] < source <= last <= votes[seat][0], "Stale or reassigned vote")
    approval, = rows(folder/"skip-applied.txt")
    at = int(approval[0])
    yes = calls.get((44, 1, HELD, 1), [])
    no = calls.get((44, 1, HELD, 0), [])
    require(approval[1:] == [str(token), MAP, "15"] and votes[-1][0] <= at and len(yes) == 4
            and yes[0] == at+1 and any(votes[3][0] <= t < peers[4]["decision"][0] for t in no),
            "Missing held wait, approval or four answers")
    speaker = intelligence(report, 44)
    require([(a, b) for _, a, b in speaker[:11]] == [(1, 2)]+[(2, 3), (3, 2)]*5,
            "Missing #44 startup and five caption intervals")
    for t, (begin, _, _), (end, _, _) in zip(yes, speaker[3::2], speaker[4::2]):
        require(start < begin < t < end < stop and end in frames, "Answer outside #44 wait")
    require(all(speaker[3][0] < t < yes[0] for t in no), "Unexpected held-action interval")
    report["dialogue"] = dict(approval=at, answers=yes, first_wait=no[0], release=stop)


def launch(frames, calls, report):
    start = report["arrival"]
    def proxy(node):
        return calls.get((39, 1, "eProc_"+node, -1), [])
    # #39's mailbox isn't exposed by the generic observer. Correlate the
    # native effects of 50, 97/98 and 99 rather than guessing a signal ID.
    hide = [t for t in proxy("DesactivateObject") if t >= start]
    place = [t for t in proxy("ChangeOneCustomBit") if proxy("FixePositionPerso").count(t) >= 2]
    unlock = [t for t in proxy("ActivateBut") if t in proxy("RelativeMovePerso")]
    swaps = [(t, uid, r) for (uid, r, node, v), ts in calls.items()
             if node == "eProc_SetMainActor" and v == -1 for t in ts]
    report["proxy"] = dict(deactivations=hide, placements=place, unlocks=unlock, swaps=swaps)
    require(hide and place and len(unlock) == 1 and len(swaps) == 1 and swaps[0][1:] == (19, 2),
            "Missing #39 launch effects or #19 I1r2 SetMainActor")
    swap = swaps[0][0]
    grant = [t for t, f in frames.items() if key(f, 1116)]
    require(start <= hide[0] < place[0] <= unlock[0] <= swap
            and report["dialogue"]["answers"][-1] < unlock[0]
            and grant and grant == list(range(grant[0], len(frames)+1))
            and grant[0] in calls.get((38, 1, "eProc_SetBooleanInArray", -1), ())
            and grant[0] in calls.get((38, 3, "eProc_ActivateObject", -1), ())
            and any(start < t <= grant[0] <= swap and (a, b) == (4, 2) for t, a, b in intelligence(report, 38))
            and intelligence(report, 19)[:1] == [(swap, 1, 2)], "Wrong native launch order or 1116 writer")
    install = swap+1
    require(install in frames and report["dialogue"]["release"] == install
            and not any(f.get("VEHICLE", ["0"]*4)[3] != "0" for t, f in frames.items() if t < install),
            "Premature or missing installed main")
    health = hp(frames[start])
    guests = pose(frames[swap])[1:]
    for t in range(install, len(frames)+1):
        f = frames[t]
        v = f.get("VEHICLE")
        require(v and v[:7] == SHIP+["1", "1", "14"] and tuple(map(float, v[7:10])) == pose(f)[0]
                and int(v[17]) > 0 and v[18] == "60" and (t != install or v[17] == "60")
                and not entity(f, 19) and hp(f) == health and not any(map(int, f["SAMPLES"][2:]))
                and all(math.dist(a, b) < .02 for a, b in zip(guests, pose(f)[1:])),
                f"Wrong installed ship, pilot or passengers at {t}")
    report["launch"] = dict(grant=grant[0], swap=swap, installed=install)


def control(frames, pilot, calls, report):
    """Neutral forward motion is not steering. Demand two opposing responses."""
    first, pulse = report["launch"]["installed"], pilot.pulse
    require(pulse and first < pulse and pulse+117 <= len(frames) and any(
        int(frames[t]["SAMPLES"][1]) and frames[t]["KEYS"][0] == "0" for t in range(first+16, pulse))
        and not any(first <= t <= pulse+117 for t, _, _ in intelligence(report, 19)),
        "Missing neutral arm or continuous #19 I2 challenge")
    reads = set(calls.get((19, 2, "eProc_ReadAnalogJoystick", -1), ()))
    shots = calls.get((19, 2, "eFunc_GenerateObject", -1), [])
    held = set(calls.get((19, 2, HELD, 1), ()))
    turns = []
    for a, b, mask in TURN:
        ticks = [t for t in range(pulse+a, pulse+b+9) if int(frames[t]["KEYS"][0]) == mask]
        require(len(ticks) >= b-a-6 and ticks == list(range(ticks[0], ticks[-1]+1))
                and pulse+a < ticks[0] and ticks[-1] >= pulse+b and len(reads.intersection(ticks)) >= 4
                and frames[pulse+b+9]["KEYS"][0] == "0", f"Missing applied pulse/read/release {mask}")
        if mask == FIRE:
            require(len(shots) >= 2 and all(t in ticks and t in held for t in shots)
                    and shots[-1]-shots[0] >= 10, "No repeated native ship fire")
            continue
        x, y = map(int, frames[ticks[0]-1]["VEHICLE"][13:15])
        u, v = map(int, frames[ticks[-1]]["VEHICLE"][13:15])
        turns.append(math.atan2(x*v-y*u, x*u+y*v))
    require(min(map(abs, turns)) > .005 and turns[0]*turns[1] < 0 and
            math.dist(pose(frames[pulse])[0], pose(frames[pulse+108])[0]) > 3,
            "No opposing native steering response")
    report["control"] = dict(turns=turns, generation_calls=shots)


def inspect(folder, *, synthetic_grapple=False):
    folder = Path(folder)
    report = dict(diagnostic=True, campaign_credit=False, passed=False, verified=[])
    if synthetic_grapple:
        report.update(scope=SCOPE, synthetic_grapple_bit=1095, diagnostic_passed=False, diagnostic_verified=[])
    try:
        plan = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
        require(isinstance(plan, dict), "Invalid Mine manifest")
        if synthetic_grapple:
            require(plan["mode"] == SYNTHETIC and plan["synthetic_grapple_bit"] == 1095
                    and plan["route"] in (HIGH_BANK, ROUTE) and plan["stage"] in STAGES[1:]
                    and (folder/MARK).read_text() == SCOPE+"\n", "Invalid synthetic grapple manifest")
        else:
            require(plan["mode"] == "diagnostic-start" and not any("synthetic" in k.lower() for k in plan)
                    and not folder.name.lower().startswith(f"diagnostic-{SYNTHETIC}-")
                    and not any((folder/name).exists() for name in (MARK, "checkpoint-state.entry", "entry-update.log")),
                    "Synthetic or staged capture in direct audit")
        require(plan["version"] == 1 and plan.get("route", ROUTE) in (HIGH_BANK, ROUTE, PROBE)
                and (plan.get("route") != PROBE or plan["stage"] == "arrival")
                and plan["level"] == MAP and plan["stage"] in STAGES and plan["watch"] == WATCH
                and plan["players"] == 4 and plan["sna"] == mask_profiles.DIGESTS[MAP]
                and type(plan["ticks"]) is int and 360 <= plan["ticks"] <= 18000
                and type(plan["delay"]) is int and 30 <= plan["delay"] <= 6000
                and re.fullmatch("[0-9a-f]{64}", plan["host"]) and plan["rules"] == digest(RULES)
                and (folder/DIAGNOSTIC).is_file() and plan["files"] == inventory(folder),
                "Invalid Mine manifest or changed evidence")
        report.update(stage=plan["stage"], host=plan["host"])
        frames = host_frames(folder)
        pilot, commands = describe(frames, plan, report)
        trace = one_file(folder, "*.trace")
        calls, ground = native(trace, frames, report)
        require(len(frames) == plan["ticks"] and not any((folder/name).exists() for name in
                (*FORBIDDEN[1:], "restore.txt", "restore-previous.txt", "collectibles.entry",
                 "transition.txt", "exit-proof.txt") if name != MARK), "Short, interrupted or mixed visit")
        party(folder, frames, pilot, commands, plan, report)
        checkpoint(folder, frames, report)
        for stage, check in (
                ("approach", lambda: approach(trace, frames, pilot, calls, ground, report)),
                ("arrival", lambda: arrival(frames, pilot, calls, report)),
                ("dialogue", lambda: dialogue(folder, frames, calls, report)),
                ("launch", lambda: launch(frames, calls, report)),
                ("control", lambda: control(frames, pilot, calls, report))):
            if stage == "arrival":
                if synthetic_grapple:
                    verify_hook(trace, frames, pilot, calls, ground, report)
                if pilot.route == PROBE:
                    verify_air_shot(trace, frames, pilot, calls, ground, report)
                    raise ValueError("Blocked at #21: World 1095 clear; shot probe only")
                require(not pilot.blocked, f"Blocked at #21: {pilot.blocked}")
            check()
            report["diagnostic_verified" if synthetic_grapple else "verified"].append(stage)
            if stage == plan["stage"]:
                report["diagnostic_passed" if synthetic_grapple else "passed"] = True
                break
    except (OSError, ValueError, RuntimeError, TypeError, KeyError, IndexError, StopIteration) as exc:
        report["error"] = str(exc) or type(exc).__name__
    return report


def audit(folder):
    result = inspect(folder)
    require(result["passed"], result.get("error"))
    return result


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", "--capture", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--stage", choices=STAGES)
    cli.add_argument("--probe-shot", action="store_true",
                     help="Direct arrival only: measure an ordinary jump shot, turn back and fail arrival")
    cli.add_argument("--synthetic-grapple", action="store_true",
                     help="Record or replay the isolated 1095-only control, no direct or campaign credit")
    cli.add_argument("--vote-delay", type=int, help="Minimum scene age before P4 votes (default 600)")
    args = cli.parse_args(argv)
    if args.audit and any(v is not None for v in (args.ticks, args.stage, args.vote_delay)):
        cli.error("Stage, budget and vote delay are recording options")
    if args.ticks is not None and not 360 <= args.ticks <= 18000:
        cli.error("Use 360..18000 ticks")
    if args.vote_delay is not None and not 30 <= args.vote_delay <= 6000:
        cli.error("Use a vote delay of 30..6000 ticks")
    stage = args.stage or "arrival"
    if args.probe_shot and (args.audit or args.synthetic_grapple or stage != "arrival"):
        cli.error("--probe-shot requires --record and a direct arrival")
    if args.synthetic_grapple and stage == "approach":
        cli.error("Use --synthetic-grapple only for arrival or later")
    ticks = args.ticks or {"approach": 510, "arrival": 3000}.get(stage, 6000)
    folder = args.audit or record(stage, ticks, args.vote_delay or 600, synthetic_grapple=args.synthetic_grapple,
                                  probe_shot=args.probe_shot)
    result = inspect(folder, synthetic_grapple=args.synthetic_grapple)
    print(json.dumps(result, indent=2))
    return int(not result["diagnostic_passed" if args.synthetic_grapple else "passed"])


if __name__ == "__main__":
    raise SystemExit(main())
