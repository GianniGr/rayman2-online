"""Cold Learn_60 -> Raycap, four timed loopback clients, P2 controls only.

python -B -m qa.teensie_live --record --ticks 15000
python -B -m qa.teensie_live --audit buildlogs/evidence/diagnostic-teensie-...

Only --record launches. A direct first clear is never an earned Story visit.
"""
import argparse
import asyncio
from collections import Counter
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from abilities.early_route import FIRE, JUMP
from net import checkpoints, host
from net.progress import Progress
from qa import boat_exit, health_handoff
from qa.astro_route import mailboxes
from qa.bonus_finish import applied
from qa.cage_profiles import LEVELS
from qa.checkpoint_live import world_fields
from qa.ending_handoff import committed, transfer
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require
from qa.learn30_exit import preserve
from qa.learn30_route import steer
from qa.morb_fade_live import SUBSCRIBE, peer_check
from qa.opening_holds import OPENINGS, trace_token, unique_fields
from qa.parallel_live import HOST, host_hash
from qa.projectile_heading import MODEL, bearing, error, facing
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows
from qa.temple_route import AXIS, relay_samples


MAP, TARGET = "Learn_60", "Raycap"
WATCH = "43,46,47"
WIND_WATCH = "24,25,"+WATCH
HOOK_WATCH = "24,25,42,"+WATCH
MARKER = "DIAGNOSTIC-DIRECT.txt"
START, ARRIVAL = 60, 90
REVISION = 5  # 1: T71 column; 2: T90 shaft; 3: T97 launch; 4: T127 toggle; 5: #42 retry
SPAWN = (-56.701, 243.112, 234.027)
CAGE = (-128.414, 178.685, 118.028)
NPC = (-130.679, 177.937, 109.9)
PATH = ((-131.303, 177.437, 110.053), (-147.484, 167.172, 110.057))
PORTAL = (-150.546, 165.022, 112.285)
RAYCAP_SPAWN = (-.145, 5.261, 2.304)
WORD, BIT = 26, 1 << 15  # W42[848], one-based
CAST = {43: (14, 18), 46: (17, 23), 47: (18, 24)}
OWNER, LOCK, RELEASE, D1 = ("TEENSIE_"+s for s in ("OWNER", "LOCK", "RELEASE", "D1"))
RANGE, CENTER = "PORTAL_RANGE_SEAT", "PORTAL_CENTER_SEAT"
EDGE, CHANGE, CUSTOM = "eProc_ChangeMyComport", "eProc_ChangeOneCustomBit", "eCond_IsCustomBitSet"
DIST, LESS = "eFunc_DistanceToPerso", "eCond_Lesser"
ACTION, FORCE, SPEED = "eProc_ChangeAction", "eProc_ChangeActionForce", "eProc_SetBrainComputeFrequency"
EXIT, SAVE, PAIR = "eProc_ChangeMap", "eProc_SetHitPointsInit", "eProc_SetUsedExitIdentifier"
FIX, TIMER = "eProc_FixePositionPerso", "eCond_IsTimeElapsed"


def layout():
    """Check both r20 programs and the route anchors against the signed PC images."""
    from campaign import teensie_escort_profiles as escort, teensie_portal_profiles as portal
    base = escort.levels()
    fix = read_level(base, "Fix.sna")
    escort.fixed(fix)
    name = f"{MAP}/{MAP}.sna"
    data = read_level(base, name, {name: LEVELS[MAP]})
    row, hashes, _ = escort.decoded(data, MAP)
    text = re.sub(r"\s+", "", escort.HEADER.read_text(encoding="ascii"))
    require(row in text and hashes == [(int(n), int(h, 16)) for n, h in
            re.findall(r"\{(\d+),0x(\w+)u\}", text)], "Wrong r20 escort")
    text = Path(portal.__file__).with_name("oso_teensie_portal.h").read_text(encoding="ascii")
    profile, = csv.reader(re.findall(r'^    \{("Learn_60",.*)\},$', text, re.M))
    rules = [tuple(int(v, 0) for v in m) for m in
             re.findall(r"^    \{(\d+),(\d+),(\d+),(0x[0-9a-f]+)\},$", text, re.M)]
    require(tuple(r[:2] for r in rules) == portal.SITES and portal.PROFILES[MAP][-1] == LEVELS[MAP],
            "Wrong r20 portal")
    portal.verify(base, profile, rules, portal.fixed(fix))
    _, ptr = cage_readers(data)
    for offset, target in zip(escort.IMAGES[MAP][1:4], (CAGE, NPC, PORTAL)):
        require(math.dist(struct.unpack_from("<3f", data, ptr(ptr(offset+12)+36)+4), target) < .002,
                "Unrecognized final chamber")
    for offset, target in zip((0xa3c3f, 0xa3c57), PATH):
        require(math.dist(struct.unpack_from("<3f", data, offset), target) < .002, "Changed escort graph")


# PC collision vertices 25a84/2be08 -> 2af7c -> 48a40/49b54 -> 43ad0.
# The shaft crosses the return tunnel in projection; never advance by XY alone.
TUNNEL = ((-40, 238, 232), (-21, 232, 232), (-10, 229, 232), (0, 226, 225))
# Leave the lip on the measured r20 heading. Below IPO 2187c turn north
# of crossbeam 21e94. Only after clearing its underside turn south for
# the narrow walkable strip on 21570, above the -34.78 plane.
SHAFT = ((1, 216, 212), (.25, 225.5, 160), (0, 215, -32))
LOWER = ((-6, 214, -32), (-18, 214, -32), (-31, 212, -28), (-34, 199, -30),
         (-30, 187, -30), (-40, 180, -30), (-50, 179, -30), (-74, 188, -33))
# Reproduce the original T71/T90 vent commands when auditing old journals.
WINDS = ((-101, 204, -3), (-115, 185, 29), (-113, 209, 64),
         (-88, 192, 95), (-93, 216, 126))
# Learn_60 ZDD1, world coordinates, not actor origins or Lum placements.
# Each outgoing aim stays inside its box, biased toward the next entry.
VENTS = (
    (24, (-108.030, 196.208, -35.564), (-93.030, 211.208, -6.564), (-106, 198, -7.5)),
    (26, (-122.136, 176.127, -21.048), (-107.136, 191.127, 26.952), (-108.7, 189.5, 26)),
    # #26 and #38 overlap by only .17 Z across a 10.75 XY gap. Use #27.
    (27, (-94.292, 177.818, 14.449), (-79.292, 192.818, 44.449), (-92.8, 191.3, 43.5)),
    (38, (-120.158, 201.876, 26.781), (-105.158, 216.876, 68.781), (-106.8, 203.5, 68)),
    (39, (-93.348, 183.519, 54.797), (-78.348, 198.519, 98.797), (-91.5, 197, 98)),
    (41, (-101.548, 210.202, 80.745), (-86.548, 225.202, 125.745), (-100, 212, 125)),
)
RUN = (-98, 202, -35.29)  # 0x44090:7, on the near side of the depression
CORE = (-100.53, 203.71, -21.06)
BANK = (-127, 181, 110)
STAND = (-132.5, 176, 110)
DANCE = (-144.3, 169, 110)  # near d5, still outside the portal center
ANCHOR = (-119.898, 199.224, 123.539)  # #42, requires the real Ly unlock
HOOK_TIMEOUT = 78  # ticks from request to first swing clip or return to #41
# IPO 224ac: the front is walled. Round its west side above the low
# parapet, land on 3c81c:2, then walk under the arch before jumping.
FLANK = (-137, 182, 115)
LAND = (-135, 175, 110)
FIRING = (-129.65, 180.1, 110)
UPPER = ((-106.8, 203.5, 66.6), (-91.5, 197, 97), (-100.2, 211.6, 124))
AIMS = tuple(v[3] for v in VENTS[:3])+UPPER
FOOT = (0, 1, 2, 3, 70, 123, 124, 215)


def inside(p, leg=0):
    _, lo, hi, _ = VENTS[leg]
    return all(a <= v <= b for a, v, b in zip(lo, p, hi))


class Pilot:
    """Deterministic feedback from the socket. No file, AI or memory reads."""
    def __init__(self, revision=REVISION):
        self.revision = revision
        self.phase = "tunnel"
        self.leg = 0
        self.reached = []
        self.aim = TUNNEL[0]
        self.previous = None
        self.best = math.inf
        self.since = self.progress = self.dancing = 0
        self.takeoff = self.pressed = None
        self.repressed = False
        self.coast = self.reopen = self.shaft_closed = False
        self.hook = self.swing = self.detach = self.shot = None
        self.fired = self.retried = False
        self.low = math.inf

    def helicopter(self, clip, held):
        # Jump toggles flight. In 7c4y7m3y a two-tick timeout followed by
        # the same held mask closed it. Leave Jump up after proven lift.
        # Clip 0 is also a one-tick animation seam, not a landing.
        if clip in (21, 22, 23):
            self.reopen = False
        elif clip in (6, 7, 8) and not held & JUMP:
            self.reopen = True
        return JUMP if self.reopen else 0

    def crossing(self, t, frame, p, clip, held, go, prev):
        """Only try #42 if the socket actually reports Ly's bit and the anchor."""
        z = p[2]
        aim = FLANK if p[1] > 182 and p[0] > -136 else LAND
        if self.detach is not None:
            age = t-self.detach
            if self.revision >= 5:
                # Reopen after the release jump, then coast with Jump up.
                if clip in (21, 22):
                    self.coast = True
                if self.coast:
                    return go(aim, .9, True) | self.helicopter(clip, held)
            return go(aim) | (JUMP if age < 15 or age >= 36 and z > 112 else 0)
        age = t-self.hook if self.hook is not None else -1
        if 0 < age < 24 and held & FIRE:
            self.fired = True
        acknowledged = self.fired and (self.swing is not None or age < HOOK_TIMEOUT)
        if self.hook is not None and clip in (65, 66) and (self.revision < 5 or acknowledged):
            self.swing = self.swing or t
            self.low = min(self.low, z)
            if (t-self.swing >= 36 and p[1] < ANCHOR[1]-2 and z >= max(self.low+5, ANCHOR[2]-1)
                    and (self.revision < 5 or prev and z > prev[2] and p[0] < ANCHOR[0])
                    and not held & JUMP):
                self.detach = t
                if self.revision >= 5:
                    self.coast = self.reopen = False
                return go(aim) | JUMP
            return go(aim)
        if self.swing is not None:
            return go(aim)
        if "CELLS" in frame and int(frame["CELLS"][34]) & 64:
            for actor in frame["WORLD"][4:]:
                a = actor.split(",")
                if (a[:3] == ["42", "Lums", "BNT_grappinable"] and int(a[3]) & 5 == 4
                        and math.dist(tuple(map(float, a[6:9])), ANCHOR) < .1):
                    yaw, angle = int(frame["KEYS"][5]), bearing(p, ANCHOR)
                    # 1qpw7l9a: all four shots retired at +40, back in
                    # clip 22 at +65. Allow one closer, fresh edge only
                    # after sampled Fire and recovery. Leave pitch margin
                    # for the ~18 ticks to allocation while sinking.
                    distance = math.dist(p, ANCHOR)
                    retry = (self.revision >= 5 and self.fired and not self.retried
                             and 66 <= age < HOOK_TIMEOUT and distance < 13)
                    if ((self.hook is None or retry) and clip == 22 and 10 < distance < 17
                            and yaw and angle is not None and error(facing(yaw), angle) < 28
                            and (self.revision < 5 or abs(z-ANCHOR[2]) < .42*math.dist(p[:2], ANCHOR[:2]))
                            and abs(z-ANCHOR[2]) < 6 and not held & (FIRE | JUMP)):
                        self.hook, age = t, 0
                        self.retried, self.fired = retry, False
                    if age < (HOOK_TIMEOUT if self.revision >= 5 else 72):
                        return go(ANCHOR) | (FIRE if 0 <= age < 12 else 0)
        return go(aim, .9, True) | self.helicopter(clip, held)

    def launch(self, t, p, clip, held, go):
        """Ground jump, observed release, then one airborne press per attempt."""
        z = p[2]
        ground = clip in (0, 1, 2, 3, 123, 124, 215) and z < -33
        if self.takeoff is not None and ground and t-self.takeoff >= 54:
            # A landing can leave Jump latched. Re-arm only on a released sample.
            self.takeoff = self.pressed = None
            self.repressed = False
        if self.takeoff is None:
            if math.dist(p[:2], RUN[:2]) > 1.8 or held or not ground:
                return go(RUN, .6, True)
            self.takeoff = t
        key = go(CORE, .7, True)
        if self.pressed is None:
            if not held:
                return key | JUMP if t-self.takeoff < 15 else key
            self.pressed = t
        age = t-self.pressed
        if age < 15:
            return key | JUMP
        # i8r5fr6u opened at +27. JustPressed again during I5 can
        # close the helicopter, so never pulse on a free-running clock.
        if (not held and 24 <= age <= 45 and inside(p) and z > -33
                and clip in (4, 6, 7, 8, 80, 81, 82)):
            self.repressed = True
        return key | JUMP if self.repressed else key

    def command(self, t, frame):
        # LIFE has the party mask plus one private timer on the socket and
        # all four timers in the host journal. Drive from the shared mask.
        if (t < START or frame["SCENE"] != ["0"] or frame["EGATE"] != ["0"]
                or frame["LIFE"][0] != "0" or hp(frame)[1] <= 0):
            return 0
        p = pose(frame)[1]
        clip = int(frame["KEYS"][9]) >> 16
        held = int(frame["KEYS"][1])
        x, _, z = p
        prev, self.previous = self.previous, p
        lead = tuple(a+1.5*(a-b) for a, b in zip(p, prev or p))

        def enter(phase, leg=0):
            self.phase, self.leg, self.since = phase, leg, t
            self.reached.append((t, phase, leg, p))
            self.best = math.inf

        def go(aim, radius=.6, predict=False):
            self.aim = aim
            origin = lead if predict else p
            return steer(origin, aim) if math.dist(origin[:2], aim[:2]) > radius else 0

        if self.phase == "tunnel":
            if z < 222 or self.leg == len(TUNNEL)-1 and x > -3:
                enter("shaft")
            elif math.dist(p[:2], TUNNEL[self.leg][:2]) < 2:
                enter("tunnel", min(self.leg+1, len(TUNNEL)-1))
        if self.phase == "shaft":
            if z > -31:
                if self.revision == 1:
                    return go((1, 216, -32), 1.4, True) | (JUMP if z < 221 else 0)
                while self.leg < len(SHAFT)-1 and z <= SHAFT[self.leg][2]:
                    enter("shaft", self.leg+1)
                if z < self.best-.5:
                    self.best, self.progress = z, t
                aim = SHAFT[self.leg]
                if self.revision >= 4:
                    # xalb1a68 closed at 533 and missed the Z185 lane.
                    # Wait out closing and require key-up before the retry.
                    if clip == 23:
                        self.shaft_closed = True
                    if self.shaft_closed:
                        if clip in (21, 22) or clip in (6, 7, 8) and not held & JUMP:
                            self.shaft_closed = False
                        else:
                            return go(aim, .7 if self.leg else 1.4, True)
                if not self.leg:
                    return go(aim, 1.4, True) | (JUMP if z < 221 else 0)
                # Normal glide loses ~2 units per 30 ticks. On a stall,
                # walk off and re-press instead of keeping JUMP latched.
                stalled = t-self.progress
                if stalled >= 30:
                    age = (stalled-30) % 90
                    if age < 30 and math.dist(p[:2], aim[:2]) < 1.5:
                        aim = (2, 228, 160) if self.leg == 1 else (-3, 215, -32)
                    if age < 12:
                        return go(aim, .7, True)
                return go(aim, .7, True) | JUMP
            enter("lower")
        if self.phase in ("tunnel", "lower"):
            if self.phase == "lower" and math.dist(p, LOWER[self.leg]) < 2.7:
                if self.leg == len(LOWER)-1:
                    enter("wind")
                else:
                    enter("lower", self.leg+1)
            if self.phase != "wind":
                aim = (TUNNEL if self.phase == "tunnel" else LOWER)[self.leg]
                d = math.dist(p, aim)
                if d < self.best-.4:
                    self.best, self.progress = d, t
                return go(aim) | (JUMP if (t-self.progress) % 66 >= 51 else 0)
        if self.phase == "wind" and self.revision >= 3:
            if self.leg and z < VENTS[self.leg][1][2]-2:
                enter("wind", self.leg-1)
            if self.revision >= 4:
                if z < -33 and clip in FOOT and int(frame["KEYS"][9]):
                    self.coast = self.reopen = False
                elif z >= -25 or self.leg or self.repressed and clip == 23:
                    # A second journal lost the toggle inside #24 at -22.
                    # Release on the first outbound turn, before that gap.
                    self.coast = True
            if not self.leg and z < -25 and not self.coast:
                return self.launch(t, p, clip, held & JUMP, go)
            if self.revision >= 4 and self.coast:
                # Start turning before the top. #38 takes ~40 ticks from
                # rest to the east face, including a slow reversal.
                if z >= AIMS[self.leg][2] and inside(p, self.leg):
                    if self.leg == len(AIMS)-1:
                        enter("glide")
                        self.hook = self.swing = self.detach = None
                        self.fired = self.retried = False
                        self.low = math.inf
                        return self.crossing(t, frame, p, clip, held, go, prev)
                    enter("wind", self.leg+1)
                return go(AIMS[self.leg], .7, True) | self.helicopter(clip, held)
            aim = VENTS[self.leg][3]
            if z < aim[2]:
                return go(aim, .7, True) | JUMP
            if self.leg < len(VENTS)-1:
                enter("wind", self.leg+1)
                return go(VENTS[self.leg][3], .7, True) | JUMP
            enter("glide")
        if self.phase == "wind":
            if z >= WINDS[self.leg][2]:
                if self.leg == len(WINDS)-1:
                    enter("glide")
                else:
                    enter("wind", self.leg+1)
            elif self.leg and z < WINDS[self.leg-1][2]-13:
                enter("wind", self.leg-1)
            if self.phase == "wind":
                key = go(WINDS[self.leg], 1, True)
                age = t-self.since
                # Jump, release, then hold helicopter through the updraft.
                if not self.leg and (age < 27 or z < -26):
                    return key | (JUMP if age % 75 < 18 or age % 75 >= 27 else 0)
                return key | JUMP
        if self.phase == "glide":
            if self.revision >= 4:
                # Still east of #42 without a swing: turn while #41 is
                # reachable. Budget 1 Z per XY plus 10 for reversal/lag.
                if (self.revision >= 5 and self.hook is not None and self.swing is None
                        and t-self.hook >= HOOK_TIMEOUT and clip == 22 and x > ANCHOR[0]
                        and z > VENTS[5][1][2]+10+math.dist(p[:2], UPPER[-1][:2])):
                    enter("wind", 5)
                    return go(UPPER[-1], .7, True) | self.helicopter(clip, held)
                if z < 104 and clip not in (65, 66):
                    # Near the bank, #40 tops out below it. Seek #39
                    # directly on a miss rather than aiming up at #41.
                    enter("wind", 4)
                    return go(UPPER[1]) | self.helicopter(clip, held)
                if math.dist(p, LAND) > 3 or clip not in FOOT or not int(frame["KEYS"][9]):
                    return self.crossing(t, frame, p, clip, held, go, prev)
                enter("cage")
            elif z < 104:
                if self.revision >= 3:
                    enter("wind", len(VENTS)-1)
                    return go(VENTS[self.leg][3]) | JUMP
                enter("wind", 3)
                return go(WINDS[3]) | JUMP
            elif math.dist(p, BANK) > 3:
                return go(BANK, .9, True) | (JUMP if z > 112 else 0)
            else:
                enter("cage")
        if self.phase == "cage":
            if "CELLS" in frame and int(frame["CELLS"][WORD]) & BIT:
                enter("escort")
            elif self.revision >= 4:
                # Stage on the signed floor before each jump, not on a
                # periodic timer that can expire on the walk from the lip.
                if self.shot is not None and t-self.shot >= 72 and clip in FOOT and z < 111:
                    self.shot = None
                if self.shot is None:
                    if (math.dist(p, FIRING) > 1 or not prev or math.dist(prev, p) > .12
                            or clip not in FOOT or not int(frame["KEYS"][9])
                            or held & (JUMP | FIRE)):
                        return go(FIRING, .5, True)
                    self.shot = t
                age = t-self.shot
                yaw, angle = int(frame["KEYS"][5]), bearing(p, CAGE)
                fire = (21 <= age < 36 and 113 < z < 117 and yaw and angle is not None
                        and error(facing(yaw), angle) < 30)
                return (go(CAGE) if age < 9 else 0) | (JUMP if age < 18 else 0) | (FIRE if fire else 0)
            else:
                # Settle on the bank, jump, turn toward the elevated cage,
                # fire near the apex, release and repeat on the next landing.
                age = (t-self.since) % 84
                if age < 15 or age >= 57:
                    return go(STAND, .85, True)
                direction = go(CAGE) if age < 30 else 0
                return direction | (JUMP if age < 33 else 0) | (FIRE if 27 <= age < 39 else 0)
        if self.phase == "escort":
            if math.dist(p, PATH[0]) < 3 or x < -133:
                enter("dance")
            else:
                return go(PATH[0])
        if self.phase == "dance":
            if clip == 164:
                self.dancing = t
                return 0
            if not self.dancing:
                return go(DANCE, .8, True)
            if t-self.dancing < 12:
                return 0
            enter("portal")
        return go(PORTAL, .35, True)


async def stream(peer, folder, work, plan):
    pilot = Pilot(plan["revision"])
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE)

        async def send(t=0, mask=0):
            peer.seq += 1
            axis = f" {AXIS}" if t else ""
            line = f"INPUTT {peer.seq} {mask} {t}{axis}\n".encode()
            peer.writer.write(line)
            await peer.writer.drain()
            out.write(line)

        await send()
        frame, level, binding = {}, None, None
        while True:
            try:
                raw = await peer._line() if frame else await asyncio.wait_for(peer._line(), .2)
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            if kind == "LEVEL":
                level = fields[0]
            if kind not in SHARED | {"CELLS"}:
                continue
            frame[kind] = fields
            if kind != "WORLD":
                continue
            t = int(number)
            if peer.slot == 1:
                current = (work/"drivers.txt").read_bytes().strip()
                if current != binding:
                    out.write(b"DRIVERS %d %s\n" % (t, current))
                    binding = current
            if t % 3 == 0 and t < plan["ticks"]:
                await send(t, pilot.command(t, frame) if level == MAP and peer.slot == 2 else 0)
            frame = {}


def manifest(ticks, digest, revision=REVISION):
    require(type(ticks) is int and 180 <= ticks <= 18000 and re.fullmatch("[0-9a-f]{64}", digest),
            "Invalid tick ceiling or host digest")
    require(type(revision) is int and revision in (1, 2, 3, 4, REVISION), "Invalid pilot revision")
    return dict(mode="direct", revision=revision, level=MAP, base=0, players=4, guest=2, ticks=ticks,
                watch=HOOK_WATCH if revision >= 5 else WIND_WATCH if revision >= 3 else WATCH,
                axis=AXIS, host=digest, sna=LEVELS[MAP])


def record(ticks, vent_log=False):
    plan = manifest(ticks, host_hash(HOST))
    layout()
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-teensie-", dir=base))
    print("Evidence", folder, flush=True)
    (folder/MARKER).write_text("Direct Learn_60 diagnostic; exclude from earned progress.\n")
    (folder/"route.json").write_text(json.dumps(plan, indent=2))
    trace = host.engine_trace

    def launch(env, box, level, *args):
        # Set the per-process receipts after host environment filtering,
        # including on the fresh Raycap launch. The relay is in Python.
        env.update(OSO_PROFILE=str(box/"profile"), OSO_INPUT_AUDIT=str(folder),
                   OSO_AI_WATCH=plan["watch"] if level == MAP else WATCH,
                   OSO_MAP_LOG="1", OSO_ENTRY_TRACE="1",
                   OSO_SHOT_LOG=str(folder/"shot.log"), OSO_SAVE_SURVEY=str(folder/"survey.log"))
        with (folder/"launch.log").open("a", encoding="ascii") as log:
            print(level, env["OSO_HEALTH_EPOCH"], env["OSO_HEALTH_TRANSFER"],
                  (box/"drivers.txt").read_text().strip(), file=log)
        path = trace(env, box, level, *args)
        if vent_log and level == MAP and path:
            env["OSO_VENT_LOG"] = str(path.with_suffix(".vent.log"))
        return path

    try:
        clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
        with tempfile.TemporaryDirectory(prefix="oso-teensie-") as tmp:
            work, final = Path(tmp), folder/"final"
            clean["OSO_INPUT_AUDIT"] = str(folder)  # net.server relay.input.log
            try:
                # Reuse the direct four-claim listener and pre-consumption save snapshot.
                with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", launch), \
                        patch.object(boat_exit, "stream", stream):
                    asyncio.run(asyncio.wait_for(boat_exit.session(work, folder, plan), 120+ticks/15))
            finally:
                preserve(work, final)
                for name in ("entry-update.log", "maps.txt"):
                    if (work/name).is_file():
                        shutil.copyfile(work/name, final/name)
        require(host_hash(HOST) == plan["host"], "Host changed during diagnostic")
    except BaseException as exc:
        (folder/"failure.txt").write_text(repr(exc), encoding="utf-8")
        raise
    finally:
        result = inspect(folder)
        (folder/"diagnostic.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    return result


def watched(path, level, duration, revision=1):
    events = []
    actors = set(CAST)
    if level == MAP and revision >= 3:
        actors.update((24, 25))
        if revision >= 5:
            actors.add(42)
    for name, stamp, uid, rule, node, value in rows(path.with_suffix(".trace.ai")):
        t, actor, r, v = map(int, (stamp, uid, rule, value))
        require(name == level and actor in actors and 1 <= t <= duration and r > 0
                and (not events or events[-1][0] <= t), "Foreign actor, request or AI clock")
        if node.startswith("eCond_"):
            require(v in (0, 1), "Invalid condition result")
        elif node.startswith(("eProc_", "eFunc_", "eMetaAction_")):
            require(v == -1, "Invalid native operation")
        if level == TARGET:
            require(not node.startswith(("TEENSIE_", "PORTAL_", EXIT)), "Unexpected Raycap request")
        events.append((t, actor, r, node, v))
    return events


def chain(ops, tick, rule, *calls):
    """Exactly one contiguous sequence on this actor, rule and native tick."""
    expected = [(tick, rule, *(c if isinstance(c, tuple) else (c, -1))) for c in calls]
    matches = [i for i, op in enumerate(ops) if op == expected[0] and ops[i:i+len(calls)] == expected]
    require(len(matches) == 1, f"Missing or duplicate r{rule} {calls[0]} ... {calls[-1]} at {tick}")


def single(items, label):
    require(len(items) == 1, f"Expected one {label}, found {len(items)}")
    return items[0]


def escort_start(ops, first, owner):
    disabled = [t for t, r, op, v in ops if (r, op, v) == (1, "eProc_DesactivateObject", -1)]
    if len(disabled) == 2:
        # #46 I1 runs r1 again when its eight-frame brain wakes to finish
        # r2's FrozenWait. Both passes must precede the single I1->2.
        def prefix(t):
            return [(t, 1, op, -1) for op in ("eProc_ChangeCurrentObjectTable",
                    "eProc_SetCapabilities", ACTION, SPEED, CHANGE)] + [
                (t, 1, "eCond_IsValidObject", 1), (t, 1, "eProc_DesactivateObject", -1),
                (t, 2, "eMetaAction_FrozenWait", -1)]
        expected = prefix(first-8) + prefix(first) + [
            (first, 2, "eCond_IsValidObject", 1), (first, 2, "eCond_Equal", 0),
            (first, 2, "eCond_Et", 0), (first, 3, "eCond_IsValidObject", 1),
            (first, 3, "eCond_Not", 0), (first, 3, CUSTOM, 0), (first, 3, "eCond_Ou", 0),
            (first, 4, EDGE, -1)]
        require(first > 8 and ops[:len(expected)] == expected, "Wrong repeated I1 startup before walk")
    else:
        start = single(disabled, "initial d1 disable")
        require(start <= first and any(start <= t <= owner and r == 2 and
                op == "eMetaAction_FrozenWait" for t, r, op, _ in ops), "Missing initial d1 disable/wait")


def escort(ops, edges, owner, lock, release, activation):
    # Learn starts without a waypoint. Require the actual walk to its endpoint;
    # stop/resume loops are legitimate but a retry or I1 repeat shortcut isn't.
    path = [(a, b) for _, a, b in edges]
    require(path[:3] == [(1, 2), (2, 3), (3, 4)], "Missing native escort start")
    i = 3
    while path[i:i+2] == [(4, 5), (5, 4)]:
        i += 2
    require(path[i:i+4] == [(4, 3), (3, 9), (9, 13), (13, 12)]
            and path[i+4:] in ([], [(12, 10)], [(12, 10), (10, 11)]),
            "Missing walk, dance, release or unexpected NPC retry")
    finish = edges[i+1][0]
    require(edges[0][0] <= owner < edges[1][0] <= edges[2][0] < edges[i][0] <= finish < lock
            and [edges[i+2][0], edges[i+3][0]] == [lock, release] and lock < release <= activation
            and all(t >= activation for t, _, _ in edges[i+4:]), "Wrong escort clock")
    rules = {(1, 2): (2, 4), (2, 3): (1,), (3, 4): (2, 3), (4, 5): (3,),
             (5, 4): (2,), (4, 3): (2,)}
    transitions = [(t, r) for t, r, op, _ in ops if op == EDGE]
    require(len(transitions) == len(edges) and all(t == u and r in rules.get((a, b), (1,))
            for (t, r), (u, a, b) in zip(transitions, edges)),
            "Unmatched NPC transitions")
    escort_start(ops, edges[0][0], owner)
    chain(ops, owner, 1, (CUSTOM, 1), (OWNER, 2), ("eCond_IsValidWayPoint", 0), ("eCond_Et", 0))
    walk = [op for t, r, op, v in ops if owner <= t <= edges[1][0] and r == 1 and v == -1
            and op in ("eMetaAction_ExecuteAction", "eFunc_ReseauWPLePlusProche",
                       "eFunc_NetworkBuildOrderedPath", EDGE)]
    require(len(walk) >= 5 and set(walk[:-3]) == {"eMetaAction_ExecuteAction"} and
            walk[-3:] == ["eFunc_ReseauWPLePlusProche", "eFunc_NetworkBuildOrderedPath", EDGE],
            "Missing rescue continuation or ordered walk")
    chain(ops, edges[1][0], 1, "eFunc_ReseauWPLePlusProche", ("eCond_IsValidWayPoint", 1),
          "eFunc_NetworkBuildOrderedPath", "eProc_SendMusicRequest", EDGE)
    for stop, resume in zip(edges[3:i:2], edges[4:i:2]):
        chain(ops, stop[0], 3, DIST, ("eCond_Greater", 1), ACTION, "eProc_ImposeAbsoluteSpeed", EDGE)
        chain(ops, resume[0], 2, DIST, (LESS, 1))
    chain(ops, edges[i][0], 2, ("eCond_CollisionWP", 1), EDGE)
    chain(ops, finish, 1, DIST, (LESS, 1), CHANGE, CHANGE, SPEED, "eProc_SendMusicRequest",
          "eProc_ImposeAbsoluteSpeed", FORCE, "eProc_SetActionReturn", EDGE)
    chain(ops, lock, 1, ("eCond_Ou", 1), ("eCond_CollideWithGround", 1), ("eCond_Equal", 0), ("eCond_Not", 1),
          ("eCond_Et", 1), (CUSTOM, 0), CHANGE, ACTION, CHANGE, ACTION, EDGE, (LOCK, 2))
    # I3 sets frequency 1. I13's only observed call before completion is
    # CheckActionEnd on the NPC. Reject even an otherwise matching early unlock.
    start = ops.index((lock, 1, LOCK, 2))+1
    stop = ops.index((release, 1, RELEASE, 2))
    checks = [(t, 1, "eCond_CheckActionEnd", 0) for t in range(lock, release)]
    require(stop > start+5 and ops[start:stop-5] in (checks, checks[1:])
            and ops[stop-5] == (release, 1, "eCond_CheckActionEnd", 1),
            "Missing native dance hold or completion")
    chain(ops, release, 1, ("eCond_CheckActionEnd", 1), FORCE, ACTION, CHANGE, EDGE, (RELEASE, 2))
    require([(t, r) for t, r, op, _ in ops if op == "eProc_ActivateObject"] == [(activation, 1)],
            "Repeated or premature d1 activation")
    chain(ops, activation, 1, "eProc_ActivateObject", (D1, 2))
    return finish


def portal(ops, edges, activation, near, center, end):
    """Replay the outbound contact, turn, shrink, camera and I6r2 dispatch."""
    require([(a, b) for _, a, b in edges] == [(1, 7), (7, 2), (2, 3), (3, 6)]
            and [t for t, _, _ in edges[1:3]] == [near, center], "Wrong portal path or rearm")
    init, shrink = edges[0][0], edges[-1][0]
    require(init < near and activation <= near < center and center+1 < shrink < end, "Wrong portal clock")
    require([t for t, _, op, _ in ops if op == EDGE] == [init, near, center, shrink],
            "Unmatched portal transition")
    flag = "eProc_ActChangeSpoFlag"
    chain(ops, ops[0][0], 1, flag, CHANGE, flag, "eMetaAction_FrozenWait")
    chain(ops, init, 1, ("eCond_Et", 0), "eProc_TransparentDisplay", "eProc_SetTransparency", "eFunc_GetTime",
          CHANGE, SPEED, "eProc_SetActionReturn", EDGE)
    pos = next(i for i, op in enumerate(ops) if op[2] == EDGE)+1
    require(not any(op in (SAVE, PAIR, FIX, "eFunc_GetHitPoints", "eProc_ZoomPerso")
                    for _, _, op, _ in ops[:pos]), "Unexpected arrival or early portal mutation")

    def take(name, value=-1):
        nonlocal pos
        require(pos < len(ops) and ops[pos][:3] == (t, r, name) and
                (ops[pos][3] in (0, 1) if value is None else ops[pos][3] == value),
                f"Expected #47 r{r} {name} at {t}")
        pos += 1
        return ops[pos-1][-1]

    def series(*names):
        for name in names:
            take(name)

    def camera():
        if take(LESS, None):
            series("eProc_Cam_ForceTarget", "eProc_Cam_ChangeTgtPerso", "eProc_Cam_ChangeShiftTarget")

    sound, turn, effect = "eProc_SendSoundRequest", "eProc_RotatePersoAroundZ", "eProc_LaunchAGO"
    r = 1
    while pos < len(ops) and ops[pos][0] < near:
        t = ops[pos][0]
        take(DIST)
        take(LESS, 0)
    t = near
    take(DIST)
    take(LESS, 1)
    series(SPEED, sound, sound, EDGE)
    take(RANGE, 2)
    for t in range(near, center+1):
        r = 1
        series(effect, DIST)
        take("eCond_Greater", 0)
        r = 2
        series(turn, "eFunc_GetDeltaT")
        # If2 can skip the entire elapsed-time test.
        if pos == len(ops) or ops[pos][:3] != (t, 2, TIMER) or not take(TIMER, None):
            require(t < center, "Missing center delay predicate")
            continue
        eligible = take("eCond_Different", None)
        if eligible:
            take("eFunc_DistanceToPersoCenter")
            take(LESS, int(t == center))
        require(eligible or t < center, "Wrong Ray d9 at center")
        take("eCond_Et", int(t == center))
    series(CHANGE, "eFunc_GetTime", CHANGE, CHANGE)
    if not take("eCond_IsInComport", None):
        series(ACTION, CHANGE)
    series(sound, "eProc_ForceDesactivationZDM", "eProc_SetActionReturn", EDGE)
    take(CENTER, 2)
    # P88(1) stops this interpreter pass on I2 -> I3. The later I3 -> I6
    # lacks that override and restarts the rule loop immediately.
    for t in range(center+1, shrink+1):
        r = 1
        series(turn, "eFunc_GetDeltaT", "eProc_RotatePersoAroundVector", "eFunc_VecteurGlobalToLocal",
               "eFunc_GetPersoBanking", "eFunc_GetDeltaT")
        camera()
        r = 2
        series(effect, "eFunc_Real", "eFunc_GetElapsedTime")
        if take("eCond_Greater", int(t < shrink)):
            series("eProc_ZoomPerso", FIX, "eFunc_VectorCombination")
    take(PAIR)
    take("eCond_IsValidObject", 0)
    series(effect, effect, effect, CHANGE, flag, flag, "eFunc_GetTime", EDGE)
    for t in range(shrink, end+1):
        r = 1
        camera()
        r = 2
        take(FIX)
        take(TIMER, int(t == end))
    # Release bit 17, then SetHitPointsInit evaluates F43. All eight
    # mapmonde selectors must fail before the final autosaving raycap literal.
    series(CHANGE, SAVE, "eFunc_GetHitPoints")
    for _ in range(8):
        take("eCond_Equal", 0)
    take(EXIT)
    require(pos == len(ops), "Trailing portal operations")
    return shrink


def native(path, end, report, frames):
    events = watched(path, MAP, end, report["revision"])
    if report["revision"] >= 3:
        # #25 I2 has one Equal (Ray.d9 == 15). These are actor-side
        # observations, not proof of the recipient of an ultra operator.
        counts = Counter((uid, node, v) for t, uid, _, node, v in events if uid in (24, 25))
        hovering = Counter(v for t, uid, _, op, v in events if uid == 25 and op == "eCond_Equal"
                           and int(frames[t]["KEYS"][9]) >> 16 in (21, 22) and inside(pose(frames[t])[1]))
        report["updraft"].update(
            gate_checks=[counts[25, "eCond_Equal", v] for v in (0, 1)],
            gate_during_hover=[hovering[0], hovering[1]],
            activate=counts[25, "eProc_ActivateObject", -1],
            deactivate=counts[25, "eProc_DesactivateObject", -1],
            zdd_checks=[counts[24, "eCond_CollidePersoZDDNoWithPerso", v] for v in (0, 1)],
            stream_speed=counts[24, "eProc_SetMechanicStreamSpeed", -1])
    report["ai"] = {uid: Counter(node for _, actor, _, node, _ in events if actor == uid)
                    for uid in CAST}
    if report["revision"] >= 5:
        report["ai"][42] = Counter(node for _, actor, _, node, _ in events if actor == 42)
    pins = report["receipts"] = [e for e in events if e[3].startswith(("TEENSIE_", "PORTAL_", EXIT))
                                 or e[3] in (PAIR, SAVE)]
    report["stage"] = pins[-1][3] if pins else "no_owner"
    visit = boat_exit.visit(path, MAP, 1, end, report)
    require(not visit["applied"] and not visit["releases"], "Unexpected director intervention")
    edges = report["edges"] = {uid: [] for uid in CAST}
    report["updraft"]["edges"] = []
    for _, t, (_, uid, family, model, channel, a, b) in visit["rows"]:
        if uid in (24, 25):
            report["updraft"]["edges"].append((t, uid, channel, a, b))
        if uid in CAST:
            require((family, model) == CAST[uid] and not channel, f"Wrong #{uid} identity or channel")
            edges[uid].append((t, a, b))
    expected = [(46, 1, op, 2) for op in (OWNER, LOCK, RELEASE, D1)]
    expected += [(47, 1, RANGE, 2), (47, 2, CENTER, 2)] + [(47, 2, op, -1) for op in (PAIR, SAVE, EXIT)]
    require([e[1:] for e in pins] == expected, "Missing, foreign or duplicate P2 receipt / dispatch")
    owner, lock, release, activation, near, center, pair, save, request = (e[0] for e in pins)
    require(save == request == end, "Map request outside native departure")
    # d0.bit28 is raised by the break script; I7's award may be later.
    break_edge = single([e for e in edges[43] if e[2] == 3 and e[1] in (2, 5)], "#43 break")
    hit = (break_edge[0], 43, 3 if break_edge[1] == 2 else 1, "eCond_HitByCollider", 1)
    require(hit in events and events.index(hit) < events.index(pins[0]), "Rescue after owner selection")
    ops = {uid: [(t, r, op, v) for t, actor, r, op, v in events if actor == uid] for uid in CAST}
    finish = escort(ops[46], edges[46], owner, lock, release, activation)
    shrink = portal(ops[47], edges[47], activation, near, center, end)
    boundary = visit["boundary"]
    require(pair == shrink and boundary and boundary["tick"] == end and boundary["event"] == "EXIT"
            and not boundary["group"] and boundary["target"].lower() == "raycap", "Wrong natural EXIT")
    report["controller"] = dict(owner=owner, finish=finish, lock=lock, release=release,
                                activation=activation, near=near, center=center, shrink=shrink, exit=end)
    return ops[43]


def rescue(path, frames, edges, ops, owner, lease):
    """Prove the shot, actual cage reaction, registered reward and checkpoint separately."""
    events = [r for r in rows(path.with_suffix(".interaction.log")) if r[0].startswith("CAGE_")]
    require(all(r[1] == MAP and r[3] in ("19", "43") and r[0] in ("CAGE_RULE", "CAGE_GRANT")
                for r in events), "Foreign cage or repeat")
    grant_row = single([r for r in events if r[0] == "CAGE_GRANT"], "fresh cage grant")
    _, _, stamp, uid, key, before, after, old, new = grant_row
    grant = int(stamp)
    require((uid, key) == ("43", "848") and 0 <= int(before) < 2**32 and not int(before) & (BIT | BIT >> 1)
            and int(after) == int(before) | BIT and (old, new) == ("0", "1"),
            "Invalid #43 World award")
    # One call can run several ChangeMyComports. Consume the actual intermediate
    # edges under its CAGE_RULE owner, rather than calling a final state a hit.
    cursor, state, previous = 0, 1, 0
    hits = []
    for tag, _, n, actor, *fields in events:
        if tag != "CAGE_RULE" or actor != "43":
            continue
        a, b, shooter, sight = map(int, fields)
        t = int(n)
        require(previous <= t <= len(frames) and a == state and shooter in (0, 2) and sight in (0, 1),
                "Foreign shooter or discontinuous #43 reaction")
        previous = t
        while state != b:
            require(cursor < len(edges) and edges[cursor][:2] == (t, state), "Unmatched #43 edge")
            nxt = edges[cursor][2]
            cursor += 1
            if state in (2, 5) and nxt in (5, 3):
                # oso_cage_interest applies to I2 and I6 only. A second
                # projectile during I5's recoil uses the native r1 branch.
                require(shooter == 2 and sight == int(state == 2), "Unowned cage hit")
                hits.append((t, 3 if state == 2 else 1))
            state = nxt
    require(cursor == len(edges) and edges[0][1:] == (1, 2) and
            all((a, b) in {(2, 6), (6, 2), (2, 5), (5, 2)} for _, a, b in edges[1:-4])
            and edges[-4][1:] in ((2, 3), (5, 3)) and
            [e[1:] for e in edges[-3:]] == [(3, 7), (7, 8), (8, 4)]
            and edges[-3][0] <= grant == edges[-2][0] and hits and hits[-1][0] <= owner,
            "Missing native cage break or I7 reward")
    require([(t, r, v) for t, r, op, v in ops if op == "eCond_HitByCollider" and v]
            == [(t, r, 1) for t, r in hits]
            and [(t, r, v) for t, r, op, v in ops if op == "eProc_SetBooleanInArray"]
            == [(grant, 1, -1)], "Wrong native hit or rescue setter")

    pending, writes, contacts = None, 0, []
    for event in rows(path.with_suffix(".impact.log")):
        if event[3] != "43" or event[6] not in ("CWRITE", "CREAD"):
            continue
        t = int(event[2])
        require(event[:2] == ["IMPACT", MAP] and event[4:6] == ["14", "18"] and
                event[7:] == ["10", "2", "1"], "Wrong collider, owner or target")
        if event[6] == "CWRITE":
            # Several fields of one collider can be written on the same tick.
            writes += 1
            require(writes <= 3 and pending in (None, t) and (not contacts or t > contacts[-1][1]),
                    "Stale or duplicate collider")
            pending = t
        else:
            require(pending and 0 <= t-pending <= 4, "Missing current #43 collider write")
            contacts.append((pending, t))
            pending, writes = None, 0
    require(not pending and [read for _, read in contacts] == [t for t, _ in hits],
            "Missing or extra cage contact")
    shots = [r for r in rows(path.parent/"shot.log") if r[:2] == ["SHOT", MAP]]
    identity = ["2", str(lease), "1"]
    launches = []
    for write, hit in contacts:
        release = single([r for r in shots if r[2:4] == [str(write), "RELEASE"] and r[7:10] == identity],
                         f"leased projectile release at {write}")
        pair = [r for r in shots if r[4:6] == release[4:6]]
        require(len(pair) == 2, "Unpaired cage projectile")
        alloc, retire = pair
        launch = int(alloc[2])
        require(retire == release and release[6:] == ["0", *identity, "_", "_"]
                and alloc[3] == "ALLOC" and 0 < int(alloc[5]) < 2**64
                and alloc[6:10] == ["0", *identity] and tuple(alloc[10:]) == MODEL
                and START < launch <= write and math.dist(pose(frames[launch])[1], CAGE) < 16,
                "Unbound or remote cage projectile")
        fire = next((t for t in range(launch, max(START, launch-20), -1)
                     if int(frames[t]["KEYS"][1]) & FIRE and not int(frames[t-1]["KEYS"][1]) & FIRE), None)
        require(fire and (not launches or fire > launches[-1]["fire"]), "No fresh P2 FIRE before launch")
        launches.append(dict(fire=fire, launch=launch, impact=write, hit=hit, serial=int(alloc[5])))
    for t, f in frames.items():
        if "CELLS" not in f:
            continue  # only the boundary is allowed to omit World, checked by party()
        require((f["CELLS"][WORD], f["FLAGS"][3]) == ((before, old) if t < grant else (after, new)),
                f"Wrong W42[848]/W46 at {t}")
    save_row = single([r for r in rows(path.with_suffix(".life.log")) if r[0] == "RESCUE_SAVE"],
                      "native rescue save")
    saved = int(save_row[1])
    require(save_row[2] in ("CAGE", "SAI", "PLACEMENT", "OVERLAP") and
            save_row[3:] == [stamp, MAP, "43", "848"] and grant <= saved,
            "Missing legitimate #43 checkpoint")
    return dict(contacts=launches, grant=grant, saved=saved, source=save_row[2],
                ordinal=int(new), word=int(after))


def party(folder, frames, end, *, source_only=False):
    owners = frames[1]["OWNERS"]
    require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0, "Invalid driver identities")
    launches = list(rows(folder/"launch.log"))
    epoch = int(launches[0][1])
    require(0 < epoch < 2**64 and launches == [[level, str(epoch), "1", "15", *owners, *owners]
            for level in ((MAP,) if source_only else (MAP, TARGET))], "Wrong launch, epoch or driver bindings")
    for t, frame in frames.items():
        health = hp(frame)
        keys = list(map(int, frame["KEYS"][:4]))
        require(frame["OWNERS"] == owners and frame["STATE"][3] == "1" and frame["EXTRA"][0] == "12"
                and frame["WORLD"][3] == "0" and frame["LIFE"] == ["0"]*5
                and all(0 < health[i] <= health[i+4] <= 110 for i in range(4))
                and frame["SCENE"] == frame["EGATE"] == ["0"] and not any(keys[:1]+keys[2:])
                and (t <= end or not keys[1]) and "CREDIT" in frame and
                ({"CELLS", "FLAGS"} <= frame.keys() or t == end and not {"CELLS", "FLAGS"} & frame.keys()),
                f"Interrupted party, competing input or missing World at {t}")
        if t == end+1:
            require(all(math.dist(p, RAYCAP_SPAWN) < 1 for p in pose(frame)), "Wrong Raycap party arrival")
        if t > end:
            require(health == hp(frames[end]) and any(a.startswith("12,Gen_NIK,NIK_Gen_Raycap,")
                    for a in frame["WORLD"][4:]), f"Missing Raycap generator or changed HP at {t}")
    return epoch


def shaft_samples(points):
    """First downward crossings, retained even on a failed visit."""
    crossings = {}
    for z in (212, 185, 160, 0, -31):
        for t, p in points.items():
            if p[2] <= z:
                crossings[z] = (t, p)
                break
    return crossings


def wind_samples(points, frames):
    """Keep box occupancy, applied inputs, helicopter and ascent distinct on a miss."""
    box = [t for t, p in points.items() if inside(p)]
    hover = [t for t in box if int(frames[t]["KEYS"][9]) >> 16 in (21, 22)]
    presses = [t for t in box if t > 1 and int(frames[t]["KEYS"][1]) & JUMP
               and not int(frames[t-1]["KEYS"][1]) & JUMP]
    flags = {t: int(a.split(",")[3]) for t in points for a in frames[t]["WORLD"][4:]
             if a.startswith("24,GenWind,")}
    return dict(first_inside=box[0] if box else None, ticks_inside=len(box),
                last_world=max(flags, default=None),
                last_active=max((t for t, bits in flags.items() if bits & 4), default=None),
                presses=len(presses), first_presses=presses[:4],
                first_hover=hover[0] if hover else None, hover_ticks=len(hover),
                peak=max(((points[t][2], t) for t in box), default=None),
                hover_peak=max(((points[t][2], t) for t in hover), default=None))


def controls(path, frames, end, center=None, *, swing=None):
    """Lease and input validation also applies to an unfinished first visit."""
    points = {t: pose(frames[t]) for t in range(1, end+1)}
    steps, axes, leases = {}, set(), {}
    for suffix, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        for row in rows(path.with_suffix(f".{suffix}.log")):
            if row[0] != tag:
                continue
            t, seat, lease = map(int, row[1:4])
            require(t in points and seat in SEATS and row[4] == MAP and 0 < lease < 2**64
                    and leases.setdefault(seat, lease) == lease, "Changed body lease or clock")
            if t <= START:
                continue
            key = int(frames[t]["KEYS"][seat-1])
            if tag == "MOVE1":
                require(seat > 1 and (t, seat) not in steps and int(row[5]) == int(row[7]) == key
                        and not key & ~int(row[6]), f"Unbound P{seat} movement at {t}")
                if seat != 2 or center is None or t < center:
                    distance = math.dist(tuple(map(float, row[11:])), points[t-1][seat-1])
                    limit = .02
                    if swing and seat == 2 and swing[0] < t < swing[1]:
                        # Tether constraint adjusts the body between the
                        # published state and the next guest AI pass.
                        require(lease == swing[2] and int(row[10]) == int(frames[t-1]["KEYS"][9])
                                and int(row[9]) == 0 and math.dist(points[t-1][1], ANCHOR) < 16,
                                f"Wrong tether step at {t}")
                        limit = .055 if t == swing[0]+1 else .03
                    require(distance < limit,
                            f"Unmatched P{seat} pose at {t}")
                steps[t, seat] = int(row[9])
            elif int(row[5]) & 15:
                require(seat == 2 and int(row[5]) == key and row[6:8] == frames[t]["SAMPLES"][2:4] and
                        int(row[7]) and int(row[8]) == AXIS and math.dist(tuple(map(float, row[9:])), (0, 1)) < .001,
                        f"Wrong timed P2 heading at {t}")
                axes.add(t)
    require({2, 3, 4} <= leases.keys() and len(set(leases.values())) == len(leases),
            "Missing or aliased guest lease")
    return points, steps, axes, leases


def climbs(points, frames, steps, axes, stop):
    """Continuous airborne in-box rises, not mere entries or actor procedure counts."""
    result = []
    for i, (uid, _, _, aim) in enumerate(VENTS):
        start = None
        after = result[-1]["rise"] if result else START
        for t in range(after+1, stop+1):
            p = points[t][1]
            packed = int(frames[t]["KEYS"][9])
            if (not inside(p, i) or steps.get((t, 2), 1) & 1 or not int(frames[t]["SAMPLES"][3])
                    or packed and packed >> 16 not in (21, 22)):
                start = None
                continue
            if not packed:  # single animation seam between loops
                if not int(frames[t-1]["KEYS"][9]):
                    start = None
                continue
            if start is None:
                start = bottom = t
                count = 0
            if p[2] < points[bottom][1][2]:
                bottom = t
            count += 1
            if count >= 5 and p[2]-points[bottom][1][2] >= 5:
                inward = sum(u in axes and math.dist(points[u][1][:2], aim[:2]) <
                             math.dist(points[u-1][1][:2], aim[:2])-.01
                             for u in range(max(after+1, start-240), t+1))
                result.append(dict(uid=uid, start=start, bottom=bottom, rise=t, inward=inward))
                # First demonstrated rise per vent; do not sum retries.
                break
    return result


def travel(path, frames, proof, commits, revision):
    """Check P2's own full lease, applied steering and distinct physical approaches."""
    end = proof["exit"]
    swing = None
    if revision >= 5 and any(r[3] == "42" for r in rows(path.with_suffix(".impact.log"))):
        from qa import teensie_grapple
        hook = teensie_grapple.audit(path, frames, commits)
        swing = hook["attach"], hook["release"], hook["lease"]
        require(START < swing[0] < swing[1] < proof["owner"], "Out-of-phase #42 swing")
    points, steps, axes, leases = controls(path, frames, end, proof["center"], swing=swing)
    owner, lock, release, center = (proof[k] for k in ("owner", "lock", "release", "center"))
    driven, dance = {}, []
    for t, pts in points.items():
        require(all(math.dist(pts[i], SPAWN) < 4 for i in (0, 2, 3)), "Competing seat left spawn")
        if t <= START:
            require(math.dist(pts[1], SPAWN) < 4, "Wrong cold P2 start")
        if START < t < center:
            step = math.dist(pts[1], points[t-1][1])
            require(step < 4, f"P2 discontinuity at {t}")
            if t in axes and (t, 2) in steps and step > .01:
                seq = int(frames[t]["SAMPLES"][3])
                require((2, seq) in commits, f"Uncommitted steering at {t}")
                driven[t] = commits[2, seq][0]
            if t < lock or release+1 < t:
                require((t, 2) in steps, f"Missing controllable P2 step at {t}")
        if owner <= t <= end:
            require(all(map(int, frames[t]["SAMPLES"])), f"Lost a timed driver at {t}")
        for i, packed in enumerate(map(int, frames[t]["KEYS"][8:])):
            if packed >> 16 == 164:
                require(i == 1 and lock <= t <= release and 1 <= (packed & 65535) <= 115,
                        "Foreign or mistimed dance clip")
                dance.append((t, packed & 65535))
    require(len(driven) >= 100 and math.dist(points[owner][1], NPC) < 15 and
            math.dist(points[proof["finish"]][1], PATH[1]) < 7 and
            math.dist(points[proof["near"]][1], PORTAL) < 10 and
            math.dist(points[center][1][:2], PORTAL[:2]) < 2.5, "P2 missed a physical approach")
    idle = any(0 < int(frames[t]["KEYS"][9]) <= 15 for t in range(release, center))
    if not idle and release+4 < center:
        # Native animation 208 can go straight into the standing turn
        # instead of publishing clip 0. Require stationary, neutral support.
        idle = (int(frames[release]["KEYS"][9]) == (208 << 16)+1 and
                all(int(frames[t]["KEYS"][9]) >> 16 == 3 and not int(frames[t]["KEYS"][1])
                    and points[t][1] == points[release][1] and steps[t, 2] & 1
                    for t in range(release+2, release+5)))
    require(len({frame for _, frame in dance}) >= 8 and dance[0][0] <= lock+3
            and all(b == a+1 and y >= x for (a, x), (b, y) in zip(dance, dance[1:]))
            and dance[-1][0] >= release-3 and idle, "No sustained P2 dance or return to idle")
    for start, stop, target in ((START, owner, NPC), (owner, lock, PATH[1]), (release, center, PORTAL)):
        require(sum(start <= src < t <= stop and math.dist(points[t][1], target) <
                    math.dist(points[t-1][1], target)-.01 for t, src in driven.items()) >= 5,
                f"No timed P2 approach after {start}")
    if revision >= 2:
        crossings = shaft_samples({t: pts[1] for t, pts in points.items() if t < owner})
        for top, bottom, target in ((212, 185, SHAFT[1]), (160, -31, SHAFT[2])):
            require(bottom in crossings and math.dist(crossings[bottom][1][:2], target[:2]) < 2.5
                    and sum(crossings[top][0] <= src < t <= crossings[bottom][0]
                            and (int(frames[t]["KEYS"][1]) & JUMP)
                            and math.dist(points[t][1][:2], target[:2]) <
                            math.dist(points[t-1][1][:2], target[:2])-.01 for t, src in driven.items()) >= 3,
                    f"Missing timed P2 shaft approach to {bottom}")
    result = dict(leases=leases, driven=len(driven), dance_ticks=len(dance))
    if swing:
        result["swing"] = swing
        result["grapple"] = hook
    if revision >= 3:
        # A normal jump gains ~4.9. Require a second, timed airborne
        # press followed by actual helicopter ascent inside #24.
        takeoff = press = None
        for t in range(crossings[-31][0], owner):
            p = points[t][1]
            held = int(frames[t]["KEYS"][1]) & JUMP
            if not held and revision < 4:
                press = None
                continue
            if held and not int(frames[t-1]["KEYS"][1]) & JUMP:
                press = None
                sample = commits.get((2, int(frames[t]["SAMPLES"][3])))
                if sample and sample[0] < t and sample[1] & JUMP:
                    if p[2] < -33 and math.dist(p[:2], RUN[:2]) < 4:
                        takeoff = t
                    elif takeoff and 15 <= t-takeoff <= 60 and -33 < p[2] < -27:
                        press = t
            if not inside(p):
                press = None
            if revision >= 4 and press:
                # After the release require continuous airborne flight, not
                # a later unrelated pass through the same coordinates.
                packed = int(frames[t]["KEYS"][9])
                if (steps[t, 2] & 1 or not held and points[t-1][1][2] < -25
                        or packed >> 16 not in (21, 22) and (packed or not int(frames[t-1]["KEYS"][9]))):
                    press = None
            if press and p[2] > -20 and int(frames[t]["KEYS"][9]) >> 16 in (21, 22):
                result["updraft"] = (takeoff, press, t)
                break
        require("updraft" in result, "Missing timed P2 helicopter lift in #24")
    if revision >= 4:
        legs = result["climbs"] = climbs(points, frames, steps, axes, owner-1)
        require(steps[takeoff, 2] & 1 and not steps[press, 2] & 1,
                "Missing grounded jump or airborne re-press")
        require(len(legs) == len(VENTS) and all(leg["inward"] >= 3 for leg in legs),
                "Missing ordered P2 vent climbs")
        require(any(steps.get((t, 2), 0) & 1 and math.dist(points[t][1], FIRING) < 2
                    for t in range(legs[-1]["rise"], owner)), "Missing P2 cage footing")
    return result


def credits(path, frames, end, grant, ledger):
    """Fixed Lum contacts and possible cage retirement, independent of the grant."""
    events = {}
    log = path.with_suffix(".credit.log")
    if log.exists():
        for r in rows(log):
            require(r[0] != "GLUM", "Unexpected generated Lum")
            if r[0] == "CONTACT":
                tick = int(r[2])
                require(len(r) == 10 and r[1] == MAP and 1 <= tick <= end
                        and (not events or tick >= next(reversed(events))), "Invalid CONTACT clock")
                events.setdefault(tick, []).append(list(map(int, r[3:])))
    seen = set()
    lums, cages, yellow = 0, 0, -1
    for t in range(1, end+1):
        for uid, kind, seat, added, a, b, c in events.get(t, ()):
            require(uid not in seen and added == 1 and seat == 2 and
                    (kind == 1 and uid not in CAST or kind == 2 and uid == 43 and t >= grant),
                    f"Unexpected fixed contact at {t}")
            seen.add(uid)
            lums += kind == 1
            cages += kind == 2
            require((a, b) == (lums, cages) and (c == yellow or kind == 1 and c == max(0, yellow)+1),
                    "Wrong contact totals")
            yellow = c
        require(list(map(int, frames[t]["CREDIT"])) == [lums, cages, yellow],
                f"Unmatched CREDIT at {t}")
    items = checkpoints.ledger_items(ledger, MAP, end) if ledger is not None else set()
    require(items is not None and {uid for uid, _, _ in items} == seen
            and ((43, 14, 18) in items) == bool(cages) and
            (not ledger or checkpoints.HEADER.unpack_from(ledger)[3:6] == (lums, cages, yellow)),
            "Wrong retirement ledger")


def health_receipts(folder, frames, end, epoch, leases, blocks, captures):
    """OSC8 captures and OSP3 both emit EXIT. Match complete native groups by tick."""
    owners = tuple(map(int, frames[1]["OWNERS"]))
    data = [r for r in rows(folder/"survey.log") if r[0] == "OHP1"]
    exits, arrival = {}, {}
    held = set()
    last = 0
    for _, phase, level, *numbers in data:
        t, seat, owner, lease, h, cap, limit, baseline = map(int, numbers)
        values = h, cap, limit, baseline
        require(0 <= seat <= 4 and owner == (owners[seat-1] if seat else 0)
                and 0 < h <= cap <= limit == 110 and 0 <= baseline <= cap, "Wrong OHP1 identity or health")
        if level == MAP:
            require(not arrival and phase == "EXIT" and last <= t <= end and t > 0
                    and seat == len(exits.setdefault(t, []))
                    and (not lease if not seat else 0 < lease < 2**64 and leases.setdefault(seat, lease) == lease),
                    "Unbound or reordered native health exit")
            exits[t].append(values)
            last = t
        else:
            require(level == TARGET and t == 0 and seat in (0, 2, 3, 4)
                    and values == (blocks[end].rows[seat-1][1:] if seat else blocks[end].fixed),
                    "Wrong Raycap early health")
            if phase == "HELD":
                require(seat and not lease and seat not in held and seat not in arrival, "Bad HELD guest")
                held.add(seat)
            else:
                require(seat not in arrival and (phase == "BIND" if seat in held else phase == "ENTRY")
                        and (0 < lease < 2**64 if seat else not lease), "Missing or duplicate early binding")
                arrival[seat] = lease
    require(last == end and exits.keys() == {*captures, end}
            and all(len(group) == 5 and group[0] == group[1] for group in exits.values())
            and len(set(leases.values())) == 4 and len(arrival) == len(set(arrival.values())) == 4,
            "Incomplete four-body health receipts")
    for t, block in blocks.items():
        health = hp(frames[t])
        require(block.presence == block.continuation == 15 and block.epoch == epoch
                and all(row[:3] == (owners[i], health[i], health[i+4]) for i, row in enumerate(block.rows))
                and exits.get(t) == [block.fixed, *(r[1:] for r in block.rows)],
                f"Wrong transferred owners, HP or listener at {t}")
    require(blocks[end].rows[1][4] == hp(frames[end])[1], "P2 restart HP not saved at dispatch")
    return arrival


def save(folder, path_in, frames, end, award, epoch, leases):
    initial, game = committed(folder/"initial"), committed(folder)
    require(initial.revision == 1 and initial.visited == (MAP,) and initial.level == MAP
            and initial.previous is None and initial.entry is None and game.revision == 2
            and game.campaign_id == initial.campaign_id and game.previous == MAP and game.level == TARGET
            and game.visited == (MAP, TARGET), "Not one fresh diagnostic handoff")
    tick, *entry = map(int, (folder/"transition-entry.txt").read_text().split())
    require(tick == end and len(entry) == 3 and entry[:2] == [220, 1] and game.entry == tuple(entry)
            and (folder/"transition.txt").read_text().lower().split() == [str(end), "raycap"]
            and (folder/"exit-proof.txt").read_text().lower().split() == [str(end), "learn_60", "raycap", "0"],
            "Missing 220/1 natural Raycap transition")
    path = folder/"campaign.json"
    # Look up the old slot using the cold JSON bytes, never revision 2's tag.
    slot = Progress(folder/Progress.for_campaign(folder/"initial/campaign.json", 1).path.name)
    label, record = slot.choice(MAP, end)
    reserve = slot._earned_record(MAP)
    require(label == "primary" and reserve and record[1] == (folder/"checkpoint.txt").read_bytes()
            and record[2] == (folder/"checkpoint-state.bin").read_bytes(), "Missing committed source save")
    captures = {}
    for r in rows(folder/"checkpoint.log"):
        require(r[0] not in ("REJECT", "RESTORE", "ENTRY", "REVISIT", "PREVIEW") and "TEST" not in r,
                "Restored or forced source checkpoint")
        if r[0] == "CAPTURE":
            require(r[1:3] == ["CP2", MAP] and len(r) == 17 and int(r[3]) not in captures,
                    "Invalid CP2 capture")
            captures[int(r[3])] = r
    require(award["saved"] in captures and captures[award["saved"]][-1] == award["source"],
            "Missing native rescue checkpoint")
    blocks = {}
    for t, row, state, _ in (record, reserve):
        fields = world_fields(state)
        require(award["saved"] <= t < end and t in captures and captures[t][1:-1] == row.decode("ascii").split()
                and state[:4] == b"OSC8"
                and checkpoints.local_awards(MAP, state) == {848}
                and int.from_bytes(fields["42[26]"][-1], "little") == award["word"]
                and int.from_bytes(fields[46][-1], "little") == award["ordinal"],
                "Missing rescue in source checkpoint or reserve")
        blocks[t] = health_handoff.health(state[-60:-4])
    info = host.recovery_report(path, game)
    require(info["campaign"] == "campaign" and info.get("entry") == "primary" and info["selected"] == "entry"
            and not info["pending_ledger"] and not info["completed"], "Not a primary Raycap save")
    final = folder/"final"
    raw = transfer(folder, game, end)
    require(raw == (folder/"checkpoint-state.exit").read_bytes() == (final/"checkpoint-state.entry").read_bytes(),
            "Departure and applied entry differ")
    lines = (final/"entry-update.log").read_text().splitlines()
    applied(lines, TARGET.lower(), raw)
    for channel, line in zip(("FLAGS", "CELLS"), lines[4:]):
        values = line.split()[2:]
        require(frames[end-1][channel] == frames[end].get(channel, values) == values == frames[end+1][channel],
                f"Changed {channel} across handoff")
    receipts = [r for r in rows(final/"checkpoint.log")
                if r[0] in ("ENTRY", "REJECT", "RESTORE", "REVISIT", "PREVIEW")]
    require(receipts == [["ENTRY", TARGET, "PLAYER"]], "Missing unique Raycap PLAYER application")
    for location in (folder, final):
        state_log = location/"checkpoint-state.log"
        require(not state_log.exists() or not any(r[0] in ("RESTORE", "APPLIED", "REJECT")
                for r in rows(state_log)), "Full checkpoint override")

    _, blocks[end] = health_handoff.decode(raw, TARGET, end)
    arrival = health_receipts(folder, frames, end, epoch, leases, blocks, captures)
    # Cage retirement can be absent even after I7. If credited it must be
    # present in the same visit's ledger, and cannot substitute for I7.
    outgoing = folder/"collectibles.exit"
    ledger = outgoing.read_bytes() if outgoing.exists() else None
    require(checkpoints.read_ledger(path, game.campaign_id, MAP) == ledger, "Source ledger mismatch")
    credits(path_in, frames, end, award["grant"], ledger)
    return dict(entry=entry, checkpoint=record[0], reserve=reserve[0], epoch=epoch, health=hp(frames[end]),
                arrival_leases=arrival, p2_restart_hp=blocks[end].rows[1][4],
                revision=game.revision, entry_sha256=hashlib.sha256(raw).hexdigest())


def sockets(folder, frames, levels, commands, commits):
    ticks = len(frames)
    polls = mailboxes(folder, ticks, complete=True)
    peers = {}
    for seat in SEATS:
        peers[seat] = peer_check(folder, seat, frames, levels, commands, polls, commits, None, None)
        sent = {int(r[1]): (int(r[3]), int(r[2])) for r in rows(folder/f"p{seat}.log") if r[0] == "INPUTT"}
        require(all(sent.get(n) == (src, key) for (slot, n), (src, key, _) in commits.items()
                    if slot == seat), f"Unsent P{seat} relay commit")
        require(peers[seat]["samples"] >= ticks*.8, f"Insufficient P{seat} timed control coverage")
    return peers


def flight(folder, path, frames, commands):
    """Verify a single, pre-dance visit independently of terminal receipts."""
    end = len(frames)
    epoch = party(folder, frames, end, source_only=True)
    commits = relay_samples(folder, frames[1]["OWNERS"])
    peers = sockets(folder, frames, {1: ["1", MAP]}, commands, commits)
    points, steps, axes, leases = controls(path, frames, end)
    for t, pts in points.items():
        require(all(math.dist(pts[i], SPAWN) < 4 for i in (0, 2, 3))
                and (math.dist(pts[1], SPAWN) < 4 if t <= START else
                     all((t, s) in steps for s in (2, 3, 4)) and math.dist(pts[1], points[t-1][1]) < 4),
                f"Interrupted P2 flight or competing movement at {t}")
    return dict(epoch=epoch, peers=peers, leases=leases, headings=len(axes),
                climbs=climbs(points, frames, steps, axes, end),
                unsampled=changes((t, not int(f["SAMPLES"][3])) for t, f in frames.items()),
                grapple=changes((t, bool(int(f["CELLS"][34]) & 64))
                                for t, f in frames.items() if "CELLS" in f))


def inspect(folder):
    """Recompute from original journals. Retain useful route diagnostics on a miss."""
    folder = Path(folder)
    report = dict(diagnostic=True, earned=False, passed=False, stage="incomplete", errors=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes(), object_pairs_hook=unique_fields)
        ticks = plan["ticks"]
        revision = plan["revision"]
        require((folder/MARKER).is_file() and plan == manifest(ticks, plan["host"], revision)
                and all(type(plan[k]) is int for k in ("revision", "base", "players", "guest", "axis")),
                "Invalid direct diagnostic manifest")
        paths = sorted(folder.glob("*.trace"))
        frames = host_frames(folder)
        transition = folder/"transition.txt"
        end = int(transition.read_text().split()[0]) if transition.exists() else len(frames)
        require(1 <= end <= len(frames), "Invalid source clock")
        points = {t: pose(frames[t])[1] for t in range(1, end+1)}
        pilot = Pilot(revision)
        commands = {0: (0, 0)}
        for t in range(3, len(frames), 3):
            commands[t] = (2, pilot.command(t, frames[t]) if t <= end else 0)
        first_world = {}
        for t in points:
            for actor in frames[t]["WORLD"][4:]:
                uid = int(actor.split(",", 1)[0])
                if uid in (16, 65, 48, 24, 43, 46, 47):
                    first_world.setdefault(uid, t)
        report.update(ticks=len(frames), visits=len(paths), revision=revision, phase=pilot.phase, aim=pilot.aim,
                      shaft=shaft_samples(points), updraft=wind_samples(points, frames), first_world=first_world,
                      reached=pilot.reached, last=points[end],
                      high=max(((p[2], t) for t, p in points.items() if p[0] < -70), default=None),
                      p2_applied=sum(bool(int(frames[t]["KEYS"][1]) & 15) for t in points),
                      p2_fire=sum(bool(int(frames[t]["KEYS"][1]) & FIRE) for t in points),
                      p2_dance=sum(int(frames[t]["KEYS"][9]) >> 16 == 164 for t in points),
                      cage_bit=changes((t, bool(int(frames[t]["CELLS"][WORD]) & BIT))
                                       for t in points if "CELLS" in frames[t]),
                      closest={uid: min((math.dist(p, goal), t, p) for t, p in points.items())
                               for uid, goal in ((43, CAGE), (46, NPC), (47, PORTAL))},
                      life=changes((t, f["LIFE"][0]) for t, f in frames.items()),
                      health=changes((t, hp(f)[:4]) for t, f in frames.items()))
        require(paths, "Missing native trace")
        if (revision >= 4 and len(paths) == 1 and not transition.exists() and len(frames) == ticks
                and not report["p2_dance"]):
            report["flight"] = flight(folder, paths[0], frames, commands)
        cage = native(paths[0], end, report, frames)
        require(len(paths) == 2 and len(frames) == ticks and ticks-end >= ARRIVAL
                and not (folder/"failure.txt").exists() and not (folder/"final/transition.txt").exists()
                and not (folder/"checkpoint-state.entry").exists() and not any(
                    (d/name).exists() for d in (folder, folder/"final") for name in
                    ("wipe.txt", "restore.txt", "restore-result.txt", "restore-previous.txt",
                     "checkpoint-state.previous", "campaign-rules-error.txt", "collectibles.entry",
                     "skip-applied.txt")), "Short capture, failure, restore or extra visit")
        destination = boat_exit.visit(paths[1], TARGET, end+1, ticks)
        require(not destination["boundary"] and not destination["applied"] and not destination["releases"],
                "Interrupted Raycap")
        trace_token(paths[1], TARGET, OPENINGS[TARGET], 52)
        watched(paths[1], TARGET, ticks-end)
        report["stage"] = "raycap"
        epoch = party(folder, frames, end)
        commits = relay_samples(folder, frames[1]["OWNERS"])
        motion = report["motion"] = travel(paths[0], frames, report["controller"], commits, revision)
        award = report["rescue"] = rescue(paths[0], frames, report["edges"][43], cage,
                                          report["controller"]["owner"], motion["leases"][2])
        saved = report["save"] = save(folder, paths[0], frames, end, award, epoch, motion["leases"])
        levels = {1: ["1", MAP], end+1: [str(end+1), TARGET, *map(str, saved["entry"])]}
        report["peers"] = sockets(folder, frames, levels, commands, commits)
        for seat in SEATS:
            require(sum(bool(int(frames[t]["SAMPLES"][2*seat-1])) for t in range(end+1, ticks+1)) >= 12,
                    f"Insufficient P{seat} timed control coverage")
        require(pilot.phase == "portal" and pilot.dancing, "Pilot never resumed after dance")
        report.update(stage="transferred", arrival=end+1, passed=True)
    except (OSError, ValueError, TypeError, IndexError, KeyError, StopIteration, struct.error,
            RuntimeError, OverflowError) as exc:
        report["errors"].append(f"{type(exc).__name__}: {exc}")
    return report


def audit(folder):
    report = inspect(folder)
    require(report["passed"], "; ".join(report["errors"]))
    return report


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False,
                                  formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--vent-log", action="store_true", help="Record native Learn_60 vent receipts")
    args = cli.parse_args(argv)
    if args.audit and args.ticks is not None:
        cli.error("--ticks is only for --record")
    if args.audit and args.vent_log:
        cli.error("--vent-log is only for --record")
    result = record(args.ticks if args.ticks is not None else 9600, args.vent_log) if args.record else inspect(args.audit)
    print(json.dumps(result, indent=2, allow_nan=False))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
