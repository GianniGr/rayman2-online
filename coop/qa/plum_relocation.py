"""Cold Plum_10: P2 leads #223, the first XAP crossing to #247 and (v3+) #46.

python -B -m qa.plum_relocation --record
python -B -m qa.plum_relocation --record --revision 7
python -B -m qa.plum_relocation --record --revision 8 --ticks 7800
python -B -m qa.plum_relocation --record --revision 9 --ticks 7800
python -B -m qa.plum_relocation --record --revision 10 --ticks 7800
python -B -m qa.plum_relocation --record --revision 11 --ticks 7800
python -B -m qa.plum_relocation --record --revision 12 --ticks 7800
python -B -m qa.plum_relocation --record --revision 13 --ticks 7800
python -B -m qa.plum_relocation --record --revision 14 --ticks 8400
python -B -m qa.plum_relocation --audit PATH

Only --record starts a private host. The pilots see their own socket, never
the native journals. This experiment gives no earned-entry or campaign credit.
"""
import argparse
import asyncio
from collections import deque
from functools import partial
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from campaign import eco_profiles, plum_relocation_profiles as retail
from qa import boat_exit, mask_profiles, temple_route as wire
from qa.astro_route import mailboxes, relay_inputs
from qa.first_cage import cage_readers, verify_cage_rules
from qa.grapple_script import ROOT, read_level, require
from qa.morb_submap import digest
from qa.parallel_live import HOST, host_hash
from qa.plum_ride import AXIS, DOWN, FIRE, JUMP, LEFT, MAP, MARKER, RIGHT, ROLL, SPAWN, UP, spans
from qa.projectile_heading import facing
from qa.rodeo_mushroom import rider_mask
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows


WATCH = "119,143,223,247,250,251,253,254"
REVISION = 6
REVISIONS = (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14)
TICKS = 7200
HOLD = (0, 2, 3)  # zero-based teammates
ECO = (21.40859, -99.19922, -487.63916)
LINK = (126.33069, -133.98584, -100.25005)
SOURCE = {250: (127.30555, -212.29504, -169.33177), 251: (127.57607, -212.30957, -163.12718)}
TARGET = (217.67838, -236.72449, -63.92884)
PAD = (223.5, -238.4, -69.81)
BALL = (261.23257, -238.41118, -74.70158)
CAGE = (167.614, -208.811, -110.02)
# Rest can retain OSO_SCRIPT_ACTION (96): #46 publishes 101 from tick 3.
REST, P2_HELD = (5, 96 | 5), (2 << 4) | 13
GUARDS = ("PLUM_DISTANCE_SEAT", "PLUM_FADE_SEAT")
PERIOD = 54
RUN = 4*PERIOD + 36  # let all four release probes settle before the run-up
# Stay off the -X ramp. Separate along the long axis and across the flat.
D = math.sqrt(.5)
PROBES = ((RIGHT, 1, 0), (RIGHT | DOWN, D, -D), (UP, 0, 1), (DOWN, 0, -1))
# Let literal Ray finish #247 and the camera return before his trial. P4
# faces north, so turn 45 degrees rather than reversing during a short pulse.
TRIALS = ((2, UP, 0, 1), (1, RIGHT | DOWN, D, -D),
          (3, LEFT | UP, -D, D), (0, RIGHT, 1, 0))
# In qf1tuj2a P1 faced due east and stayed in clip 70 for the entire
# last pulse. Try a turn in the preceding idle window, away from P2.
TURN_TRIALS = (*TRIALS[:2], (0, RIGHT | UP, D, D), TRIALS[2])
EAST = (272.6, -238.46, -78.006)
# The next walkable island is northeast, not on the straight line to #73.
# Stage on d53f4, inside X 275.79 and south of Y -236.39. No throw here.
LIP = (274.45, -237.45, -78.006)
ISLAND = (296.5, -219.5, -92.704)
SOCKET73 = (173.45, -19.6, -149.506)
POSITION = "PLUM_POSITION_SEAT"
MOVE = "eProc_FixePositionPerso"
ERRORS = (ValueError, KeyError, TypeError, IndexError, OSError, StopIteration, RuntimeError,
          OverflowError, struct.error)


def layout():
    base = mask_profiles.levels()
    data = mask_profiles.image(base, MAP)
    fix = read_level(base, "Fix.sna")
    header = Path(retail.__file__).with_name("oso_plum_relocation.h")
    xyz, _ = retail.verify(data, fix, header.read_text(encoding="ascii"))
    eco = header.with_name("oso_eco_exit.h").read_text(encoding="ascii")
    eco_profiles.runtime(eco)
    eco_profiles.verify(data, MAP, eco_profiles.hero_ref(fix), eco)
    w, p = cage_readers(data)
    require(w(0x115) == 0x20000 and math.dist(struct.unpack_from("<3f", data, p(0x119)+4), LINK) < .001
            and all(math.dist(xyz[u], pt) < .001 for u, pt in {**SOURCE, 247: TARGET}.items()),
            "Changed link or relocation geometry")
    from world.lum_inventory import Script, actors
    from world import plum_key_profiles as keys
    cage, = (a for a in actors(data)[0] if a.uid == 51)
    script = Script(data, cage)
    script.layout("ARG_CageLums")
    require((cage.std, cage.family, cage.model, data[cage.std+51], w(script.buf)) ==
            (0xbf0d, 25, 30, 70, 886), "Changed cage or sight range")
    verify_cage_rules(data, w, p, script.table, world_ref=0x1b5ad0)
    keys.pair(data, keys.fixed(fix), *keys.PAIRS[0])
    for uid, offset, pt in ((46, 0xa825, BALL), (73, 0x10bc5, SOCKET73), (51, cage.std, CAGE),
                            (223, 0x27ccd, ECO), (119, 0x19509, ROLL),
                            (143, 0x1cf39, (126.401, -133.993, -104.714))):
        require(w(offset+8) == uid-1 and math.dist(
            struct.unpack_from("<3f", data, p(p(offset+12)+36)+4), pt) < .01, f"Changed #{uid}")


# Candidate stream centres from the installed ZDRs, not observed passage.
# 41414 -> 41f40 -> 42350 -> 42760 -> 40f00; waterfall to 41d38;
# 41108 -> 3f8a8 -> 3fbb4 -> 3fec0 -> 401cc -> 3f59c.
CHUTE = ((-280, -280), (-277.8, -272), (-275.6, -248), (-277.3, -228),
         (-281, -200), (-276, -184), (-264, -171), (-244, -163),
         (-216, -163), (-189, -164), (-169, -155), (-157, -143),
         (-151, -126), (-153.5, -99), (-153, -70), (-144, -50),
         (-130, -38), (-114, -33), (-87, -32), (-43, -32), (6, -32),
         (42, -31.4), (74.4, -25), (101.6, 0), (111.2, 33.2),
         (102.8, 67.2), (75.7, 94.2), (42, 102.5), (7.9, 94.1),
         (-19.1, 67), (-26.5, 33), (-16.6, .5), (0, -16),
         (15, -23), (20.2, -56), (21.4, -80), (21.4, -97))
# Submap 2 loops clockwise around the centre wall: 439a8 -> 43188
# -> 43fc0 -> 446dc. Dismount onto 45b2c, not into the lava below it.
BEND = (LINK[:2], (142, -134), (161, -135), (181, -137), (196, -146),
        (201, -161), (201, -173), (193, -190), (186, -201),
        (173, -211), (157, -212), (141, -212.2), (133.7, -212.2))

# I10/I5 macro 8 destroys the fruit on material bit 0x100 (ground OR
# wall). Follow the outside of 718c0, inside of 76294, then the high bank
# around 7a5e4. On #143 avoid the points of 8b234, 99604 and a08b4.
CHUTE3 = CHUTE[:5] + (
    (-278, -185), (-267, -172), (-254, -163), (-244, -159), (-230, -161),
    (-216, -163), (-189, -164), (-174, -161), (-158, -153), (-152, -137),
    (-151, -126), (-154, -99), (-157, -70), (-153, -51), (-146, -39),
    (-131, -36),
) + CHUTE[17:]
BEND3 = (LINK[:2], (142, -132), (161, -132), (180, -133), (194, -144),
         (196, -161), (196, -178), (196, -193), (191, -203), (173, -210),
         (159, -213), (151, -214), *BEND[-2:])
# me1uhykh clipped the high bank twice and rebounded onto the far half
# of 718c0. Hold the narrow shoulder, then return to midstream gradually.
CHUTE4 = CHUTE3[:8] + (
    (-244, -159.5), (-224, -162.5), (-189, -164), (-175, -161),
    (-162, -156.2), (-157, -151), (-152, -140),
) + CHUTE3[15:]


def ball(frame):
    items = [item.split(",") for item in frame["WORLD"][4:] if item.startswith("46,")]
    if items:
        a, = items
        if a[1:3] == ["boule_magique", "SUN_magic_key"] and int(a[3]) & 0x17 == 6 and len(a) == 10:
            return int(a[9]), tuple(map(float, a[6:9]))


def fruit(frame, uid):
    for item in frame["WORLD"][4:]:
        if item.startswith(f"{uid},"):
            a = item.split(",")
            if a[1:3] == ["prune", "BNT_ThePrune"] and int(a[3]) & 0x17 == 6:
                return tuple(map(float, a[6:9]))


def patrol(frame):
    rows = [x.split(",") for x in frame["WORLD"][4:] if x.startswith("55,")]
    if len(rows) == 1 and rows[0][1:5] == ["uhnam", "ARG_Chenille_Re", "14", "2"]:
        return tuple(map(float, rows[0][6:9]))


def trials(revision):
    if revision >= 14:
        return TURN_TRIALS
    return TRIALS if revision >= 8 else tuple((i, *p) for i, p in enumerate(PROBES))


def projected(a, b, dx, dy):
    x, y = b[0]-a[0], b[1]-a[1]
    return x*dx+y*dy, y*dx-x*dy


def aim(point, target, tolerance=.24):
    dx, dy = (b-a for a, b in zip(point[:2], target))
    dead = max(tolerance, .38*max(abs(dx), abs(dy)))
    return ((RIGHT if dx > 0 else LEFT) if abs(dx) > dead else 0) | (
        (UP if dy > 0 else DOWN) if abs(dy) > dead else 0)


def ahead(course, leg, q):
    """Stay on this loop. Advance only through successive cross-sections."""
    while True:
        a, b = course[leg-1:leg+1]
        length = math.dist(a, b)
        unit = tuple((v-u)/length for u, v in zip(a, b))
        left = sum((v-x)*s for x, v, s in zip(q, b, unit))
        if left > 3 or leg == len(course)-1:
            return leg, tuple(v-max(0, left-12)*s for v, s in zip(b, unit))
        leg += 1


def counteraim(course, leg, q, previous):
    """Aim against travel. Carry the lead around bends instead of braking
    or reversing aim at a nearby section end. Compensate lateral drift."""
    k, _ = ahead(course, leg, q)
    a, b = course[k-1:k+1]
    dx, dy = b[0]-a[0], b[1]-a[1]
    u = min(1, max(0, ((q[0]-a[0])*dx+(q[1]-a[1])*dy)/(dx*dx+dy*dy)))
    x, y = a[0]+u*dx, a[1]+u*dy
    left = 12
    for bx, by in course[k:]:
        length = math.hypot(bx-x, by-y)
        if length >= left:
            x, y = x+(bx-x)*left/length, y+(by-y)*left/length
            break
        left -= length
        x, y = bx, by
    # Three samples of lead, limited even on a fast descent.
    vx, vy = (now-old for now, old in zip(q[:2], (previous or q)[:2]))
    lead = min(3, 5/max(.01, math.hypot(vx, vy)))
    return k, aim((x, y), (q[0]+lead*vx, q[1]+lead*vy))


def bankaim(uid, leg, q, previous, yaw):
    """Keep driving downstream; brake across the lane before the next bounce."""
    course = CHUTE4 if uid == 119 else BEND3
    k, _ = ahead(course, leg, q)
    if uid == 119 and not 7 <= k <= 20:
        return counteraim(course, k, q, previous)
    a, b = course[k-1:k+1]
    along = int(abs(b[1]-a[1]) > abs(b[0]-a[0]))
    side = 1-along
    sign = 1 if b[along] > a[along] else -1
    # d16 limits each component to 13.8 or 6.7 units/s. Sample a lane
    # about 32 ticks ahead, without extrapolating past a right-angle bend.
    station = q[along]+sign*(7 if uid == 119 else 3.5)
    for c in course[k+1:]:
        if (station-b[along])*sign <= 0 or (c[along]-b[along])*sign <= abs(c[side]-b[side]):
            break
        a, b = b, c
    u = min(1, max(0, (station-a[along])/(b[along]-a[along])))
    target = a[side]+u*(b[side]-a[side])
    if uid == 119 and k <= 8:
        # Clear the upstream point before cutting toward the low bank.
        target = max(target, -159.5)
    return k, trim(along, sign, target, q, previous, yaw)


def trim(along, sign, target, q, previous, yaw, turn=4):
    """Supply recoil along the lane and brake only the transverse component."""
    side = 1-along
    # A straight command does not cancel lateral speed. In me1uhykh
    # the 45-degree turn took ~18 ticks and proposals came in bursts.
    # Include residual recoil from actual P1 facing, not the last key.
    drift = (q[side]-(previous or q)[side])/3
    angle = math.radians(facing(yaw)) if yaw else None
    recoil = -turn*(math.cos(angle), math.sin(angle))[side] if angle is not None else 0
    error = q[side]+32*drift+recoil-target
    key = ((LEFT, DOWN) if sign > 0 else (RIGHT, UP))[along]
    if abs(error) > 1.6:
        key |= ((RIGHT, UP) if error > 0 else (LEFT, DOWN))[side]
    return key


def chuteaim(leg, q, previous, yaw, *, high_bank=False):
    """Set up the shoulders while there is still room to shed +X speed."""
    k, _ = ahead(CHUTE4, leg, q)
    x, y = q[:2]
    if high_bank and 17 <= k <= 23 and y >= -78:
        # jx85ixhq: adding +X recoil before the slope kick at Y -69
        # put the next descent on the steep 79fac lip facing 7a5e4.
        # Hold west through the kick, then follow the outside of the bend.
        if k < 20 and y < -45:
            target = max(-158.75, -158.75+.28*(y+67), -153.5+.56*(y+53))
            return k, trim(1, 1, target, q, previous, yaw, turn=3)
        # Turn east above the point and settle on Y -32 for the falls.
        target = min(-32, -37+.16*(x+145))
        return k, trim(0, 1, target, q, previous, yaw, turn=5)
    if k > 10 or y < -269 or x > -219:
        return bankaim(119, k, q, previous, yaw)
    if y < -173 or (y < -166 and y-x < 86):
        # 7jjnx_q9 entered the bend with X and Y already capped. Aiming
        # Down alone left Y-X frozen at 81.63, headed for 718c0 face 0.
        # Centre the starting channel, then lead into the Y-X=90 diagonal
        # by 7. Resist a premature east turn if still near the inside edge.
        center = max(-280, min(-276, -276-.14*(y+240)))
        return k, trim(1, 1, max(center, y+7-90), q, previous, yaw)
    # Pass between the -160.93 shoulder and -155.50 rim before easing
    # back towards midstream alongside face 1 (me1uhykh).
    target = -158.75-min(4, max(0, (x+246)*.16))
    return k, trim(0, 1, target, q, previous, yaw, turn=5)


def thorn_aim(k, q, previous, yaw, direction):
    """P1 reverse aim on #119. The two passes run in opposite directions."""
    if not previous or math.dist(q, previous) > 2.5:
        return direction
    x, y, z = q
    vx, vy = ((a-b)/3 for a, b in zip(q[:2], previous))
    # #129 (53.805, -19.645). 24wwl0jt turned before X42; the next
    # 12 proposals built +.177/tick across the lane, versus +.140 on
    # r5gl5bsn. Keep the west aim until within 48 ticks of the wall.
    # Only delay the initial +Y kick on the flat approach.
    if (k == 26 and direction == LEFT | DOWN and -220 < z < -205
            and 39 <= x < 46 and -34 < y < -30 and .18 < vx < .26
            and abs(vy) < .02 and x+48*vx < 53.805):
        return LEFT
    # #135 (27.678, 106.574). After the bounce at X42 the high
    # line was still drifting north. Turn before the next proposal
    # burst; on a southbound rebound leave the existing aim alone.
    if (k == 32 and -341 < z < -328 and 31 < x < 41 and y > 98.5
            and -.26 < vx < -.18 and vy >= -.04
            and trim(0, -1, 96.5, q, previous, yaw, turn=3) == RIGHT | UP):
        return RIGHT | UP
    return direction


def rebound119(k, q, previous, yaw, health, direction):
    """P1 reverse aim: anticipate the high bank, then protect the last descent."""
    if not previous or math.dist(q, previous) > 2.5:
        return direction
    x, y, z = q
    vx, vy, vz = ((a-b)/3 for a, b in zip(q, previous))
    # A fast approach to the outside of 79c28 can reflect east BEFORE
    # Y -62. Don't add an east kick: it costs almost a whole proposal
    # burst to turn back toward the west brake after the rebound.
    if (k == 18 and direction == DOWN | LEFT and -66 < y < -62
            and -95 < z < -90 and -.26 < vx < -.05 and .15 < vy < .26
            and vz < 0 and x+min(9, (-62-y)/vy)*vx < -157):
        return DOWN
    # #141 is on the west half at (18.07, -82.37). On low HP the
    # counteraim turn at X19 is too late. Catch a westbound reflection
    # while there is still a proposal burst left. Keep the good deep
    # line when we have a reserve, and don't steer through the coast.
    if (k in (39, 40) and health <= 6 and -80 < y < -63 and -464 < z < -450
            and -.26 < vx < -.04 and -.26 < vy < -.14
            and trim(1, -1, 25, q, previous, yaw, turn=3) == UP | LEFT):
        return UP | LEFT
    return direction


def shoulder143(k, q, previous, direction):
    """Shorten the lateral forecast just before the eastbound slope bounce."""
    if k != 3 or direction != LEFT | UP or not previous:
        return direction
    x, y, z = q
    vx, vy, vz = ((a-b)/3 for a, b in zip(q, previous))
    # 6h8cexs6: the 8ad88 slope cut +Y speed from .111 to .033.
    # Extrapolating it for 32 ticks turned P1 southward in recoil just
    # as the next burst started. Hold west while ten ticks of drift
    # would still leave us below the high line. Resume trim on the rise
    # or within one turn and burst (~24 ticks) of the 8b020 point.
    if (x > 164 and x+24*vx < 171.7 and y > -135 and -133 < z < -129
            and .08 < vx < .13 and .06 < vy < .13 and -.20 < vz < -.06
            and y+10*vy < -132):
        return LEFT
    return direction


def launch119(q, previous, riders):
    """Prefer the deep line, but do not ride through the radial cutoff.

    3z82jist crossed Y=-98 and radius 16 in the same socket sample.
    Look two polls ahead using the observed cap displacement. Prediction
    can advance the jump only over the dry pocket, never across the lip.
    """
    if not previous or not 0 < previous[2]-q[2] < 2 or math.dist(q, previous) > 2.5:
        return False
    if not all(15.5 <= x <= 27.75 and -102.5 <= y <= -95 for x, y, _ in riders):
        return False
    drift = tuple(a-b for a, b in zip(q, previous))
    return q[1] <= -98 or any(
        math.dist(tuple(x+2*d for x, d in zip(p, drift)), ECO) <= 16 for p in riders)


class Pilot:
    def __init__(self, seat, *, skew=0, revision=REVISION):
        self.i, self.skew, self.revision = seat-1, skew, revision
        self.previous_y = None
        self.previous_fruit = {}
        self.approach = None
        self.events = {}
        self.legs = {119: 1, 143: 1}
        self.last = None
        self.still = 0
        self.carry_sample = None
        self.take_hp = None
        self.fixed1 = True
        self.turn_samples = 0

    def summary(self):
        return dict(events=self.events, legs=self.legs)

    def intercept(self, t, point, q):
        """One low bounce. Stop driving before the platform acquires the rider."""
        e, jump = self.events, f"jump{self.i+1}"
        # Rev 1 staggered P1 by one sample. In i9jxlldz P2 touched at
        # 161; by P1's descent the fruit had rolled out from under him.
        delay = 3 if self.revision == 1 and self.i == 0 else 0
        if t < 81+delay:
            return 0
        key = aim(point, (-280.05, -280.55), .48)
        if "cue" in e and t-e["cue"] >= self.skew+delay:
            e.setdefault(jump, t)
            if t-e[jump] < 15:
                key |= JUMP
            elif self.revision >= 3:
                # Turn immediately on jump release. At 161 the cap is
                # already at -279.45 and moving +.181 per step. Avoid the
                # extra idle sample at the launch spot (P1 in l1k8h0g8).
                previous, self.previous_y = self.previous_y, point[1]
                speed = max(0, point[1]-previous)/3 if previous is not None else 0
                if q[1] >= -280.5 or point[1]+7*speed >= -279.30:
                    e.setdefault("coast", t)
                return 0 if "coast" in e else UP
            elif self.revision == 2:
                # The launch spot is behind the moving cap. Finish the
                # +Y turn toward its observed touchdown Y, not the spot.
                # On release vy decayed by ~.87/step (~7 steps of coast).
                previous, self.previous_y = self.previous_y, point[1]
                if q[1] >= -283.6 and previous is not None:
                    speed = (point[1]-previous)/3
                    if q[1] >= -280.5 or point[1]+7*max(0, speed) >= -279.45:
                        e.setdefault("coast", t)
                    return 0 if "coast" in e else UP
        return key

    def reboard(self, t, point, q, mask):
        """#143 starts directly below the link. Match a drifting cap from above."""
        old, self.approach = self.approach, None
        if t-self.events["link"] > 210:
            self.events["stop"] = t
            return 0
        if (self.i >= 2 or not q or mask is None or mask & (1 << self.i)
                or not .9 < point[2]-q[2] < 25 or math.dist(point[:2], q[:2]) > 6):
            return 0
        self.events.setdefault("cap143", t)
        self.approach = point, q
        if not old:
            return aim(point, q, .45)
        # Two samples of coast for the hero, three of lead for the fruit.
        # Never extrapolate through a respawn or a missing observation.
        p0, q0 = old
        if math.dist(q, q0) > 3 or math.dist(point, p0) > 3:
            return 0
        coast = tuple(x+2*(x-y) for x, y in zip(point[:2], p0))
        cap = tuple(x+3*(x-y) for x, y in zip(q[:2], q0))
        return aim(coast, cap, .4)

    def pad_hop(self, t, points):
        """P1 turned in place even 176 ticks after #247 in qozw6a5u.
        Ask for a fresh landing, then run all four ordinary walk trials."""
        e = self.events
        age = t-e["release"]
        p, origin = points[0], self.last[0]
        dz = p[2]-origin[2]
        if (age > 144 or not -.1 < dz < 6 or not math.dist(p[:2], origin[:2]) <= .45
                or not all(math.dist(a, b) < .28 for a, b in zip(self.last[1:], points[1:]))):
            e["stop"] = t
            return 0
        if 6 <= age < 15:
            return JUMP if self.i == 0 else 0
        if dz > .5:
            e.setdefault("lift1", t)
        if "lift1" not in e:
            if age >= 30:
                e["stop"] = t
            return 0
        self.still = self.still+1 if abs(dz) < .04 else 0
        if self.still >= 9:
            self.last = points
            e["walks"] = t
        return 0

    def shelf(self, t, p, f, item):
        """Carry the real module downhill, settle, then clear #55's return lane."""
        e = self.events
        enemy = patrol(f)
        old, self.carry_sample = self.carry_sample, p
        x, y, z = p
        if (not item or item[0] != P2_HELD or not math.dist(item[1], p) < 4
                or not enemy or not all(map(math.isfinite, enemy))
                or hp(f)[1] != self.take_hp or not -78.15 < z < -75.25
                or not 260 < x < 275.2 or not -239.61 < y < -236.9
                or not old or math.dist(p, old) >= .75):
            e["stop"] = t
            return 0
        if "carry46" not in e:
            if t-e["held46"] > 570 or math.dist(p, BALL) >= 2.5:
                e["stop"] = t
                return 0
            # r5gl5bsn: take clip 133, then held clip 89 on the stone.
            if (t-e["held46"] < 36 or int(f["KEYS"][9]) >> 16 != 89
                    or enemy[1] > -243 or enemy[0] > 266.5):
                return 0
            e["carry46"] = t
        if "park46" in e:
            if math.dist(p, LIP) >= .65:
                e["stop"] = t
            return 0
        if math.dist(p[:2], enemy[:2]) < 3:
            e["stop"] = t
            return 0
        # One socket interval of lead for input latency and coast.
        ahead_x, ahead_y = 2*x-old[0], 2*y-old[1]
        if "brake46" not in e:
            if t-e["carry46"] > 330 or abs(y-EAST[1]) > 1.15 or x >= 274:
                e["stop"] = t
                return 0
            if ahead_x >= EAST[0]-.12:
                e["brake46"] = t
                return 0
            return aim((x, ahead_y), (x+1, EAST[1]), .4)
        if "stage46" not in e:
            if t-e["brake46"] < 42:
                return 0
            if math.dist(p, EAST) >= .8 or math.dist(p, old) >= .04:
                e["stop"] = t
                return 0
            e["stage46"] = t
        if t-e["stage46"] > 90 or x < 271.8 or abs(z-EAST[2]) >= .1:
            e["stop"] = t
            return 0
        if self.revision >= 14:
            # A final Up correction leaves the thrower facing off the north
            # edge. Start the turn early and keep the diagonal through brake.
            dx, dy = LIP[0]-ahead_x, LIP[1]-ahead_y
            if dx+dy <= .14 or dx <= -.22 or dy <= -.24:
                e["park46"] = t
                return 0
            if "diagonal46" not in e and dx > dy+.42:
                return RIGHT
            e.setdefault("diagonal46", t)
            return RIGHT | UP
        if ahead_x >= LIP[0]-.1 and ahead_y >= LIP[1]-.2:
            e["park46"] = t
            return 0
        # Turn northeast after clearing the patrol's easternmost point.
        if ahead_x < LIP[0]-max(.8, LIP[1]-ahead_y)-.3:
            return RIGHT
        return ((RIGHT if ahead_x < LIP[0]-.1 else 0) |
                (UP if ahead_y < LIP[1]-.2 else 0))

    def key_run(self, t, p, f):
        e = self.events
        if self.i != 1:
            return 0
        item = ball(f)
        if "held46" in e:
            if self.revision >= 13:
                return self.shelf(t, p, f, item)
            if self.revision < 8 or "brake46" in e:
                return 0
            enemy = patrol(f)
            if (not item or item[0] != P2_HELD or math.dist(item[1], p) >= 4
                    or not enemy or abs(p[1]-EAST[1]) > 1.15 or p[0] > 274
                    or t-e["held46"] > 570):
                e["stop"] = t
                return 0
            # #55 crosses the east ramp. Wait on the high stone until it
            # passes to the south. Abort rather than walk into a new contact.
            if "carry46" not in e:
                if t-e["held46"] < 36 or enemy[1] > -243 or enemy[0] > 266.5:
                    return 0
                e["carry46"] = t
            if math.dist(p[:2], enemy[:2]) < 3 or t-e["carry46"] > 330:
                e["stop"] = t
                return 0
            if p[0] >= EAST[0]-.45:
                e["brake46"] = t
                return 0
            return aim(p, (p[0]+1, EAST[1]), .45)
        if item and item[0] == P2_HELD:
            if self.revision >= 13:
                if ("jump46" not in e or not math.dist(item[1], p) < 4
                        or not math.dist(p, BALL) < 2.5):
                    e["stop"] = t
                    return 0
                self.take_hp = hp(f)[1]
                self.carry_sample = p
            e["held46"] = t
            return 0
        if self.revision >= 13 and (
                not item or item[0] not in (*REST, 96) or not math.dist(item[1], BALL) < .005
                or not 222 < p[0] < 264 or not -78.3 < p[2] < -63 or abs(p[1]-BALL[1]) > 4
                or "jump46" not in e and (p[0] > 236.5 or abs(p[2]-PAD[2]) > .15)):
            e["stop"] = t
            return 0
        if t-e.get("walks", e["release"])-RUN > 540:
            e["stop"] = t
            return 0
        # Run down the middle of the taper. Its tip is X237.3; allow
        # for sample latency. Jump, release, then glide to the far shelf.
        if "jump46" not in e:
            if p[0] < 235.5:
                return aim(p, (min(236.5, p[0]+1), BALL[1]), .18)
            e["jump46"] = t
        age = t-e["jump46"]
        if p[0] < 254:
            return RIGHT | (JUMP if age < 15 or 36 <= age < 195 else 0)
        # Let go before the take. M52's resting-key path needs idle I2.
        target = item[1] if item and item[0] in REST and math.dist(item[1], BALL) < 3 else BALL
        return aim(p, target, .58)

    def command(self, t, f):
        e, i = self.events, self.i
        points = pose(f)
        p = points[1]
        if ("stop" in e or f["SCENE"] != ["0"] or f["EGATE"] != ["0"]
                or int(f["LIFE"][0]) or min(hp(f)[:4]) <= 0 or f["WORLD"][3] != "0"):
            e.setdefault("stop", t)
            return 0
        if self.revision >= 9 and "exit119" in e and "link" not in e:
            # A supported #223 exit can strand a passenger on #119.
            # Require a separate, observed release BEFORE a full arrival.
            mask = rider_mask(f, 119)
            if any(math.dist(x, LINK) < 4 for x in points):
                if ("free119" not in e or mask or
                        not all(math.dist(x, LINK) < .05 for x in points)):
                    e["stop"] = t
                    return 0
            elif mask == 0:
                e.setdefault("free119", t)
            elif "free119" in e or t-e["exit119"] >= 12:
                e["stop"] = t
                return 0
        if self.revision >= 9 and "exit143" in e and "warp" not in e:
            mask = rider_mask(f, 143)
            if mask == 13:
                e.setdefault("free143", t)
            elif mask != 15 or "free143" in e or t-e["exit143"] >= 12:
                e["stop"] = t
                return 0
        if "link" in e and math.dist(p, TARGET) < 10:
            if self.revision >= 9 and "free143" not in e:
                e["stop"] = t
                return 0
            e.setdefault("warp", t)
        if "warp" in e:
            if "release" not in e:
                together = all(math.dist(x, PAD) < 1.65 for x in points)
                self.still = self.still+1 if together and self.last and all(
                    math.dist(a, b) < .06 for a, b in zip(self.last, points)) else 0
                self.last = points
                if self.still >= 8:
                    e["release"] = t
                elif t-e["warp"] > 360:
                    e["stop"] = t
                elif i == 1 and math.dist(p, TARGET) < 10 and math.dist(p, PAD) > .85:
                    return aim(p, PAD, .45)
                return 0
            if self.revision >= 13 and "walks" not in e:
                return self.pad_hop(t, points)
            elapsed = t-e.get("walks", e["release"])
            schedule = trials(self.revision)
            if self.revision >= 14 and elapsed <= RUN:
                self.fixed1 &= math.dist(points[0], self.last[0]) < .02
                if 2*PERIOD < elapsed <= 3*PERIOD and int(f["KEYS"][0]) == (RIGHT | UP):
                    self.turn_samples += 1
            if self.revision >= 8 and elapsed == RUN:
                # Socket-only check before leaving the pad. Native evidence
                # for each isolated pulse is still mandatory in the audit.
                stationary = False
                for j, _, dx, dy in schedule:
                    forward, side = projected(self.last[j], points[j], dx, dy)
                    if not (forward > .45 and abs(side) < .4*forward):
                        # Allow a diagnostic P2 attempt only for a stationary
                        # P1 with a witnessed pulse. This cannot earn a pass.
                        if (self.revision >= 14 and j == 0 and self.fixed1 and self.turn_samples >= 3
                                and not any(map(int, f["KEYS"][:4]))):
                            stationary = True
                            continue
                        e["stop"] = t
                        return 0
                if stationary:
                    e["static1"] = t
            if self.revision >= 3 and elapsed >= RUN:
                return self.key_run(t, p, f)
            if self.revision >= 8:
                if elapsed >= 4*PERIOD:
                    return 0
                j, mask, _, _ = schedule[elapsed//PERIOD]
                return mask if i == j and 6 <= elapsed % PERIOD < (24 if i in (0, 3) else 21) else 0
            age = t-e["release"]-i*PERIOD
            return PROBES[i][0] if 6 <= age < 21 else 0
        if "exit119" in e and math.dist(p, LINK) < 4:
            e.setdefault("link", t)
        uid, course = (143, BEND) if "link" in e else (119, CHUTE)
        q = fruit(f, uid)
        mask = rider_mask(f, uid)
        aboard, off = f"ride{uid}", f"exit{uid}"
        if aboard not in e:
            if uid == 119:
                # ability-jdg0ie44: waiting at spawn results in a catch at
                # 166. Intercept the low bounce from above, before that pass.
                if not q or t > 200 or mask is None:
                    e["stop"] = t
                    return 0
                if q[1] >= -291:
                    e.setdefault("cue", t)
                if i < 2 and not mask & (1 << i):
                    return self.intercept(t, points[i], q)
            if not q or mask is None or mask & 3 != 3:
                if uid == 143 and self.revision >= 4:
                    return self.reboard(t, points[i], q, mask)
                return 0
            e[aboard] = t
        if off not in e:
            if not q or mask is None or mask & 3 != 3:
                e.setdefault("lost", t)
            elif self.revision >= 11 and uid == 119 and (
                    mask != 3 or not all(math.dist(x, q) < 2.5 for x in points[:2])
                    or math.dist(q, self.previous_fruit.get(uid, q)) > 2.5):
                # Do not keep turning on stale support after a drop/reset.
                e.setdefault("lost", t)
            if "lost" in e:
                return 0
            if self.revision >= 9 and uid == 143 and mask != 15:
                # P3/P4 can board one poll later. Keep the original burst
                # phase but never start driving with a passenger missing.
                if "full143" in e or t-e[aboard] >= 9:
                    e["stop"] = t
                return 0
            if self.revision >= 9 and uid == 143:
                if self.revision >= 12 and (
                        not all(math.dist(x, q) < 2.5 for x in points)
                        or math.dist(q, self.previous_fruit.get(uid, q)) > 2.5):
                    e["lost"] = t
                    return 0
                e.setdefault("full143", t)
            if self.revision >= 3:
                previous = self.previous_fruit.get(uid)
                if self.revision >= 5 and uid == 119:
                    k, direction = chuteaim(self.legs[uid], q, previous, int(f["KEYS"][4]),
                                            high_bank=self.revision >= 6)
                    if self.revision >= 10 and i == 0:
                        direction = thorn_aim(k, q, previous, int(f["KEYS"][4]), direction)
                        if self.revision >= 11:
                            direction = rebound119(k, q, previous, int(f["KEYS"][4]),
                                                   hp(f)[0], direction)
                elif self.revision >= 4:
                    k, direction = bankaim(uid, self.legs[uid], q, previous, int(f["KEYS"][4]))
                    if self.revision >= 12 and uid == 143 and i == 0:
                        direction = shoulder143(k, q, previous, direction)
                else:
                    k, direction = counteraim(CHUTE3 if uid == 119 else BEND3, self.legs[uid], q, previous)
                self.previous_fruit[uid] = q
            else:
                k, target = ahead(course, self.legs[uid], q)
                direction = aim(target, q)
            self.legs[uid] = k
            if uid == 119 and self.revision >= 7 and (
                    "coast119" in e or -92 < q[1] < -83 and q[2] < -455):
                # xlybj1ni: end recoil here as in v6, but stay aboard until
                # beyond 50848's Y=-93.83 lip, over the dry 4f720 floor.
                # Leave room for #223 to wake (L1 < 26) and for both riders
                # to detach before either enters the 13.7 radial trigger.
                coast = e.setdefault("coast119", t)
                nearest = min(math.dist(x, ECO) for x in points[:2])
                if t-coast > 120 or nearest < 16:
                    e["stop"] = t
                    return 0
                ready = q[1] <= -98
                if self.revision >= 9:
                    if mask != 3 or not all(math.dist(x, q) < 2.5 for x in points[:2]):
                        e["stop"] = t
                        return 0
                    ready = launch119(q, previous, points[:2])
                # o8v6h33j: the six-tick radial deadline came at L1 24.73.
                # Keep a full unit inside the 26 wake limit on both bodies.
                # Never advance a launch over the lip or on a rising cap.
                wake = 25 if self.revision >= 11 and q[1] > -98 else 24.5
                if not ready or q[2] > -469 or any(
                        sum(abs(a-b) for a, b in zip(x, ECO)) >= wake for x in points[:2]):
                    return 0
                e[off] = t
                if self.revision >= 9 and math.dist(p[:2], ECO[:2]) < 4.5:
                    # The short line can otherwise exhaust the horizontal
                    # approach on ascent. Start steering nearer the apex.
                    e["short119"] = t
            elif (uid == 119 and -92 < q[1] < -83 and q[2] < -455 or
                    uid == 143 and 138 < q[0] < 145 and abs(q[1]+212.2) < 3):
                e[off] = t
            else:
                # Macro index 0 and I10/I5 read literal P1. Only P1 supplies the
                # reverse-facing recoil assist; P2 stays on the platform.
                if i == 0 and mask & 1 and t-e[aboard] >= 9:
                    fire = (t-e[aboard]) % 27 >= 18 and (self.revision < 3 or direction)
                    return direction | (FIRE if fire else 0)
                return 0
        age = t-e[off]
        if age > 270:
            e["stop"] = t
            return 0
        if uid == 119 and self.revision >= 7:
            # Glide in place above the pocket, away from #141. Give P2
            # the shorter jump and an uninterrupted descent to the gate.
            if i == 0:
                return JUMP if age < 15 or age >= 36 else 0
            if i == 1:
                if "short119" in e and age < 18:
                    return JUMP if age < 9 else 0
                return aim(p, ECO, .7) | (JUMP if age < 9 else 0)
            return 0
        if i != 1:
            # Do not let the fast rolling carrier win #223 for P1. Break
            # away behind P2 and glide upstream until the native change.
            if uid == 119 and i == 0 and age >= 6:
                return (UP if age < 42 else 0) | (JUMP if age < 21 or age >= 42 else 0)
            return 0
        if uid == 119:
            key = aim(p, ECO, .7)
        elif p[0] > 134.5:
            key = aim(p, BEND[-1], .45)
        else:
            key = aim(p, SOURCE[250], .25)
        # Separate rising edges for jump and short glide. Release over
        # the lip so the hero can fall into the actual radial test.
        glide = 36 <= age < 93 and (p[1] > -93 if uid == 119 else p[0] > 135)
        return key | (JUMP if age < 15 or glide else 0)


def manifest(ticks, skew, host, revision=REVISION):
    require(type(revision) is int and revision in REVISIONS
            and type(ticks) is int and 300 <= ticks <= 12000 and type(skew) is int
            and skew in (0, 3, 6, 9) and re.fullmatch("[a-f0-9]{64}", host), "Invalid plan")
    plan = dict(diagnostic="plum-relocation", revision=revision, mode="direct", level=MAP, players=4,
                axis=AXIS, watch=WATCH, ticks=ticks, skew=skew, sna=mask_profiles.DIGESTS[MAP], host=host)
    if revision >= 8:
        plan["goal"] = "carry46-east"
    if revision >= 13:
        plan["goal"] = "carry46-east-stage73"
    return plan


def record(ticks=TICKS, skew=0, *, revision=REVISION):
    plan = manifest(ticks, skew, host_hash(HOST), revision)
    layout()
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-plum-relocation-", dir=base))
    print("Evidence", folder, flush=True)
    (folder/MARKER).write_text("Cold Plum_10 diagnostic only. No campaign credit.\n")
    (folder/"route.json").write_text(json.dumps(plan, indent=2))
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    try:
        with tempfile.TemporaryDirectory(prefix="oso-plum-") as tmp:
            work = Path(tmp)
            env.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH=WATCH, OSO_WATER_TRACE="1",
                       OSO_INPUT_AUDIT=str(folder), OSO_MAP_LOG="1", OSO_ENTRY_TRACE="1",
                       OSO_PASSENGER_LOG=str(folder/"support.log"))

            class Recording(Pilot):
                def command(self, t, f):
                    if not self.i and t == 3:
                        shutil.copyfile(work/"drivers.txt", folder/"drivers-3.txt")
                    return super().command(t, f)

            try:
                with patch.dict(os.environ, env, clear=True), patch.multiple(wire, MAP=MAP, AXIS=AXIS):
                    run = wire.session(work, folder, ticks, pilot_type=partial(
                        Recording, skew=skew, revision=plan["revision"]))
                    asyncio.run(asyncio.wait_for(run, 120+ticks/15))
            finally:
                for name in ("game.log", "maps.txt", "entry-update.log", "checkpoint.log", "checkpoint.txt",
                             "checkpoint-state.entry", "checkpoint-state.log", "checkpoint-state.bin",
                             "transition.txt", "wipe.txt", "campaign-rules-error.txt"):
                    if (work/name).is_file():
                        shutil.copyfile(work/name, folder/name)
                if (work/"world.txt").exists() and not list(folder.glob("*.world.log")):
                    shutil.copyfile(work/"world.txt", folder/"partial.world.log")
        require(host_hash(HOST) == plan["host"], "Host changed during probe")
    except BaseException as exc:
        (folder/"failure.txt").write_text(repr(exc))
        raise
    finally:
        report = inspect(folder)
        (folder/"diagnostic.json").write_text(json.dumps(report, indent=2, allow_nan=False))
    return report


def peers(folder, frames, plan, report):
    owners = frames[1]["OWNERS"]
    require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0
            and (folder/"drivers-3.txt").read_text().split() == ["15", *owners, *owners],
            "Invalid driver/actor owners")
    for t, f in frames.items():
        health = hp(f)
        require({"CREDIT", "FLAGS"} <= f.keys() and f["OWNERS"] == owners
                and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["WORLD"][3] == "0" and f["HEADING"] == ["1"] and f["LIFE"] == ["0"]*5
                and f["SCENE"] == f["EGATE"] == ["0"] and not int(f["CELLS"][34]) & 0x01000000
                and all(0 < h <= m for h, m in zip(health, health[4:])), f"Interrupted party at {t}")
    history = {s: deque() for s in SEATS}
    received, writes = relay_inputs(folder, owners, writes=history)
    # mailboxes intentionally takes the final poll. This bounded direct
    # recorder expects one poll per seat (P1 starts a step later).
    pending = set()
    for kind, _, seat, *_ in rows(folder/"native.input.log"):
        if kind == "FRAME":
            require(pending == (set(SEATS) if seat != "1" else {2, 3, 4}), "Incomplete native poll set")
            pending.clear()
        else:
            require(int(seat) not in pending, "Duplicate native poll")
            pending.add(int(seat))
    require(pending <= {1}, "Foreign poll tail")
    polls = mailboxes(folder, len(frames), complete=True, writes=history)
    commits = {(s, n): (received[s][n][0], mask, t) for (s, n), (t, gen, mask) in writes.items() if gen}
    pilot = partial(Pilot, skew=plan["skew"], revision=plan["revision"])
    with patch.multiple(wire, MAP=MAP, AXIS=AXIS):
        for s in SEATS:
            info = wire.peer_check(folder, s, frames, polls, commits, pilot_type=pilot)
            if s == 1:
                report["helper"] = info
            sent = [(int(r[3]), int(r[2])) for r in rows(folder/f"p{s}.log") if r[0] == "INPUTT"]
            require(sent == [v[:2] for v in received[s].values()], f"P{s} relay transcript mismatch")
    report.update(peer_agreement=True, owners=owners)


def engine(path, clock, link, restart):
    """regress hashes the next timer after WORLD. Ignore menu/loading prefix."""
    tail, levels = deque(maxlen=len(clock)), []
    for r in rows(path):
        if r[0] == "#":
            levels.append(r[1:])
        else:
            fields = dict(pair.split("=", 1) for pair in r[2:])
            require(len(fields) == len(r)-2, "Duplicate engine field")
            tail.append((int(r[0]), fields))
    require(levels == [["level", MAP]] and len(tail) == len(clock), "Missing bounded engine visit")
    cold = tail[0][1]["eng.submap"]
    require(cold in (digest(0), digest(0x10000)), "Not a cold Plum start")
    # fn_vSetLevelName preserves zero on an unnumbered cold visit. In that
    # case require the independent level-name transition on the ECO tick.
    after = tail[link-1][1]["eng.submap"]
    require(after == digest(0x20000) or (restart == link and after == cold == digest(0)),
            "Unproven cold submap link")
    for local, (step, f) in zip(clock, tail):
        t = clock[local]
        require(step == tail[0][0]+t-1 and f["tmr.trame"] == digest(local+1)
                and f["mode"] == "9" and f["lvl"] == (MAP.lower() if restart and t >= restart else MAP)
                and f["eng.submap"] == (cold if t < link else after),
                f"Wrong engine clock or unexpected submap at {t}")


def instant_link(ops, edges, link, frames):
    """#223 can restart I2 inside I3's reaction, already within both radii."""
    init, _, _ = edges
    first = init[0]
    require(1 < first < link and edges == [(first, 223, 16, 54, 0, 1, 3),
            (link, 223, 16, 54, 0, 3, 2), (link, 223, 16, 54, 0, 2, 4)], "Wrong instant ECO edges")
    # FrozenWait resumes each tick, then the retail I3 poll runs every four.
    freq, change = "eProc_SetBrainComputeFrequency", "eProc_ChangeMyComport"
    distance, lesser = "eFunc_DistanceToPerso", "eCond_Lesser"
    expected = [(t, 1, "eMetaAction_FrozenWait", -1) for t in range(ops[0][0], first+1)]
    require(expected and not (link-first) % 4, "Missing instant ECO wait or cadence")
    expected += [(first, 1, op, -1) for op in (freq, change)]
    for t in range(first, link, 4):
        expected.extend([(t, 1, distance, -1), (t, 1, lesser, 0)])
    expected += [(link, 1, op, value) for op, value in (
        (distance, -1), (lesser, 1), (freq, -1), ("eProc_TransparentDisplay", -1),
        ("eCond_IsCustomBitSet", 0), (change, -1), ("ECO_OWNER_SEAT", 2),
        (distance, -1), ("eProc_SetTransparency", -1), (lesser, 1), (change, -1),
        ("eProc_SetHitPointsInit", -1), ("eFunc_GetHitPoints", -1))]
    expected += [(link, r, "eCond_Equal", int(r == 3)) for r in (1, 2, 3)]
    expected += [(link, 3, "eProc_ChangeMap", -1), (link, 3, "ECO_EXIT_SEAT", 2)]
    gate, = (x.split(",") for x in frames[link-1]["WORLD"][4:] if x.startswith("223,"))
    distances = [math.dist(pt, ECO) for pt in pose(frames[link-1])]
    require(ops == expected and gate[1:4] == ["Gen_YAL", "ECO_au_revoir_r", "14"]
            and math.dist(tuple(map(float, gate[6:9])), ECO) < .002
            and distances[1] < 13 and min(distances[i] for i in HOLD) > 13.7
            and math.dist(pose(frames[link-5])[1], ECO) >= 13.7,
            "Unbound same-step ECO decision")
    return dict(owner=2, guest=2, pins=[link], retreats=[], radial_steps=1, selector=3,
                literal=eco_profiles.ROUTES[3][1], exit=link, before=distances)


def cage_proof(rules, edges, frames, link, events, strict):
    """A rule row brackets a reaction, not each intermediate edge."""
    require(len(rules) == 2 if strict else len(rules) <= 1, "Unexpected cage interaction")
    if not rules:
        require(not edges, "Unbound cage edges")
        return
    wake = rules[0][0]
    expected = [(wake, 25, 30, 0, 1, 2), (wake, 25, 30, 0, 2, 6)]
    require(wake > link and rules[0][1:] == ("1", "6", "0", "0"), "Unbound cage initialization")
    if not strict:
        require(edges == expected, "Unbound cage initialization")
        return
    sight = rules[1][0]
    require(events["ride143"] <= wake < sight < events["exit143"]
            and rules[1][1:] == ("6", "2", "0", "1")
            and edges == expected + [(sight, 25, 30, 0, 6, 2)], "Unbound cage sight or hit")
    for t, f in frames.items():
        require(f["FLAGS"][3] == f["CREDIT"][1] == "0" and not int(f["CELLS"][27]) & (1 << (886-865)),
                f"Unexpected cage rescue at {t}")
        items = [x.split(",") for x in f["WORLD"][4:] if x.startswith("51,")]
        if wake <= t <= sight or items:
            a, = items
            require(t >= wake and a[1:3] == ["Cage", "ARG_CageLums"]
                    and a[3] in ("14", "142") and a[4:6] == ["2", "0"]
                    and math.dist(tuple(map(float, a[6:9])), CAGE) < .002
                    and (t not in (wake, sight) or a[3] == "14"), f"Changed cage body at {t}")

    def nearest(t):
        return min(sum(abs(x-y) for x, y in zip(q, CAGE)) for q in pose(frames[t])[1:])

    require(nearest(wake-1) >= 70 and nearest(sight-1) < 70, "No remote sight crossing")
    return dict(actor=51, initialization=wake, sight=sight, nearest_l1=nearest(sight-1),
                shooter=0, rescue=False)


def native(trace, frames, report):
    clock = {}
    levels, cage_edges, cages, key_bits = [], [], [], []
    strict = report["revision"] >= 7
    latches = []
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            _, wire_tick, local, level = r
            require(level.lower() == MAP.lower() and int(wire_tick) == len(clock)+1
                    and int(local) not in clock, "Foreign or duplicate native frame")
            clock[int(local)] = int(wire_tick)
            levels.append(level)
        elif r[0] == "CAGE_RULE":
            require(len(r) == 8 and r[1] == MAP and r[3] == "51"
                    and (not strict or int(r[2]) == next(reversed(clock))+1),
                    "Unexpected cage interaction")
            cages.append((int(r[2]), *r[4:]))
        else:
            require(r[0] == "BOOL" and len(r) == 7 and r[2].split(":")[0].lower() == MAP.lower(),
                    "Unexpected probe or foreign interaction")
            if r[2].split(":")[1] in ("250", "251") and r[3] == "0":
                latches.append((int(r[1]), r[2].split(":")[1], *r[4:6]))
            if strict and r[2].split(":")[1] == "46":
                key_bits.append((int(r[1]), *r[2:]))
    require(len(clock) == len(frames) and list(clock) == list(range(min(clock), max(clock)+1)),
            "Incomplete native clock")
    log = rows(trace)
    require(next(log) == ["VISIT", str(min(clock)), MAP], "Wrong visit")
    edges, takes, key_edges, main_edges = [], [], [], []
    placements = report["placements"] = []
    last = 0
    for kind, stamp, *args in log:
        t = clock[int(stamp)]
        require(t >= last, "Reordered event trace")
        last = t
        if kind == "EDGE":
            require(len(args) == 7 and args[0].lower() == MAP.lower(), "Foreign edge")
            edge = tuple(map(int, args[1:]))
            if edge[0] == 223:
                require(not placements, "ECO edge after placement")
                edges.append((t, *edge))
            if edge[0] == 51:
                cage_edges.append((t, *edge[1:]))
            if edge[0] == 1:
                main_edges.append((t, *edge[1:]))
            if edge[0] == 46:
                key_edges.append((t, *edge[1:]))
            if report["revision"] >= 3 and edge[0] == 46 and edge[3:] in ((0, 5, 4), (1, 1, 2)):
                require(edge[1:3] == (23, 28), "Wrong #46 identity")
                takes.append((t, *edge[3:]))
        else:
            require(kind in ("PLACED", "PLUM_PLACED"), f"Unexpected transition {kind}")
            placements.append((kind, t, *map(int, args)))
    calls = report["calls"] = []
    guards = set()
    kills = report["fruit_kills"] = []
    ops, eco, last = {}, [], 0
    activation, branches = [], []
    driver = {(u, name): [] for u in (119, 143)
              for name in ("eCond_HierIsSonOfActor", "eProc_ProposeAbsoluteSpeedXY")}
    for name, stamp, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t, uid, r, v = clock[int(stamp)], int(actor), int(rule), int(value)
        require(name.lower() == MAP.lower() and t >= last and actor in WATCH.split(",")
                and not node.startswith("eProc_SetMainActor"),
                "Foreign or reordered AI")
        last = t
        if node.startswith(("ECO_", "PLUM_", "eProc_ChangeMap")):
            calls.append((t, uid, r, node, v))
        if node in GUARDS:
            # P136 samples occupancy before WORLD, including the last
            # step before a material kill. These are not XAP receipts.
            require(uid in (119, 143) and r in ((1,) if node == GUARDS[0] else (1, 2, 3))
                    and v in (2, 3, 4) and t > 1 and fruit(frames[t-1], uid) and (t, uid, node) not in guards
                    and (rider_mask(frames[t-1], uid) or 0) & (1 << (v-1)),
                    f"Unbound P136 guard at {t}")
            guards.add((t, uid, node))
        if uid in (119, 143) and node == "eProc_KillPerso":
            kills.append((t, uid, r))
        if uid == 223:
            eco.append((t, r, node, v))
        elif (uid, node) in driver and v == (1 if node.startswith("eCond") else -1):
            driver[uid, node].append(t)
        elif uid >= 247:
            ops.setdefault((t, uid, r), []).append((node, v))
            if uid in SOURCE:
                branches.append((t, uid, r))
            if node in (MOVE, POSITION, "eProc_ChangeComport", "eProc_ChangeComportReflex", "eProc_KillPerso"):
                activation.append((uid, node))
    report["fruit_ai"] = {f"{u}:{name}": spans(times) for (u, name), times in driver.items()}
    if report["revision"] >= 3:
        report["key_edges"] = takes
    calls = [call for call in calls if call[3] not in GUARDS]
    require(placements and placements[0][0] == "PLACED"
            and placements[0][2:] == (15, 15), "Missing full native ECO placement")
    link = placements[0][1]
    profile, = (p for p in eco_profiles.PROFILES if p[2] == 223)
    if strict and any(t == link and op == "ECO_OWNER_SEAT" for t, _, op, _ in eco):
        proof = instant_link(eco, edges, link, frames)
    else:
        with patch.dict(boat_exit.PROFILE, {MAP: profile}):
            proof = boat_exit.controller(MAP, 2, False, link, eco, edges)
    report["eco"] = proof
    events = report["pilot"]["events"]
    report["cage"] = cage_proof([(clock[t], *args) for t, *args in cages],
                                cage_edges, frames, link, events, strict)
    maps = list(rows(trace.parent/"maps.txt"))
    require(maps in ([["1", MAP]], [["1", MAP], [str(link), MAP.lower()]]), "Mixed map journal")
    # 2xait2es: fn_vSetLevelName changes Plum_10 to plum_10 on the
    # accepted $02 link. oso_life_enabled compares case-sensitively and
    # resets oso_sim *before* WATER1 on that frame. Other clocks continue.
    restart = report["life_clock_restart"] = link if len(maps) == 2 else None
    require(all(level == (MAP.lower() if restart and t >= restart else MAP)
                for t, level in enumerate(levels, 1)), "Mixed interaction levels")
    engine(trace.parent/"game.log", clock, link, restart)
    require(len(calls) == 4 and calls[:3] == [(proof["pins"][0], 223, 1, "ECO_OWNER_SEAT", 2),
            (link, 223, 3, "eProc_ChangeMap", -1), (link, 223, 3, "ECO_EXIT_SEAT", 2)],
            "Missing unique ECO and relocation receipts")
    warp, uid, r, tag, seat = calls[-1]
    require(uid in SOURCE and (r, tag, seat) == (2, POSITION, 2) and link < warp,
            "Wrong relocation controller, rule or initiator")
    require(len(placements) == 2 and placements[1][0] == "PLUM_PLACED"
            and placements[1][2:] == (uid, 247, 2, 13, 13), "Wrong destination, owner or placement masks")
    placed = placements[1][1]
    # start is captured before life increments oso_sim on the warp tick.
    require(1 < placed-warp < 300, "Stale or same-step gather")
    radial = [("eFunc_DistanceToPerso", -1), ("eCond_Lesser", 1)]
    # BOOL observes the reacting object's storage only. #250 writes the
    # other actor's storage, so its successful branch need not log a BOOL.
    sighting = [("eProc_ChangePersoSighting", -1)] if strict else []
    require([r for t, u, r in branches if (t, u) == (warp, uid)] == [1]*3+[2]*(7+len(sighting))
            and all(link < t <= warp and u == uid for t, u, _ in branches)
            and [(clock[t], u, a, b) for t, u, a, b in latches] in ([], [(warp, "251", "0", "1")])
            and ops.get((warp, uid, 1)) == radial + [("eCond_Et", 0)]
            and ops.get((warp, uid, 2)) == radial + [("eCond_Not", 1), ("eCond_Et", 1),
            (MOVE, -1), *sighting, ("eProc_ChangeOneCustomBit", -1), (POSITION, 2)],
            "Unbound P200 or missing shared-latch branch")
    appearances = [key for key, seq in ops.items() if key[1] == 247 and ("eProc_KillPerso", -1) in seq]
    require(activation == [(uid, MOVE), (uid, POSITION), (247, "eProc_ChangeComport"),
                           (247, "eProc_ChangeComportReflex"), (247, "eProc_KillPerso")]
            and len(appearances) == 1 and warp <= appearances[0][0] < (events["release"] if strict else placed)
            and appearances[0][2] == 1
            and ops[appearances[0]] == radial + [("eProc_ChangeComport", -1),
                ("eProc_ChangeComportReflex", -1), ("eProc_KillPerso", -1)],
            "Missing native #247 apparition")
    appear = appearances[0][0]
    if strict:
        # A standalone apparition after flush runs on literal Ray. It must
        # not be used as evidence that the remote owner triggered the move.
        require(placed < appear <= placed+60 and set(ops) == {(warp, uid, 1), (warp, uid, 2), (appear, 247, 1)}
                and [e[1:] for e in main_edges if e[0] == appear] == [
                    (0, 0, mode, a, b) for mode, a, b in ((0, 2, 10), (1, 4, 14), (0, 10, 3),
                    (1, 14, 3), (0, 3, 41), (1, 3, 1), (0, 41, 2), (1, 1, 4))],
                "Unbound post-gather #247 apparition")
        for t in range(warp+1, appear+1):
            actor, = (x.split(",") for x in frames[t]["WORLD"][4:] if x.startswith("247,"))
            require(actor[1:4] == ["Gen_Xap", "XAP_Apparition", "43" if t == appear else "14"]
                    and math.dist(tuple(map(float, actor[6:9])), TARGET) < .002
                    and (math.dist(pose(frames[t])[0], TARGET) < 10) == (t >= placed),
                    f"Wrong #247 lifetime or P1 range at {t}")
        report["key_lifetime"] = dict(edges=key_edges, bits=[(clock[t], *v) for t, *v in key_bits])
        drop = report["drop_observations"]
        descent, *guests = drop["descent"]
        require(drop["link"] == link and link < descent <= link+180 and not any(drop["damage"])
                and all(descent < t <= descent+3 for t in guests)
                and [(t, *e) for t, *e in main_edges if link <= t <= descent] ==
                [(link, 0, 0, 1, 1, 14), (link+6, 0, 0, 0, 1, 46),
                 (descent, 0, 0, 0, 46, 3), (descent, 0, 0, 1, 14, 3)]
                and all(math.dist(pose(frames[t])[i], LINK) < .001 for i in range(1, 4)
                        for t in range(link, descent+1)), "Unbound #143 link wait")
    report["relocation"] = dict(controller=uid, warp=warp, apparition=appear,
                                placed=placed, target=247, owner=seat)
    if report["revision"] >= 2:
        supports(trace.parent/"support.log", clock, events, report, frames)


def inputs(trace, frames, keys, report):
    leases, steps, axes, floor = {}, {}, set(), {}
    carry_ground = set()
    for ext, tag, size in (("movement", "MOVE1", 14), ("heading", "HEADING1", 11)):
        for row in rows(trace.with_suffix(f".{ext}.log")):
            t, seat, lease = map(int, row[1:4])
            i = seat-1
            require(row[0] == tag and len(row) == size and seat in SEATS and t in frames
                    and row[4].lower() == MAP.lower() and 0 < lease < 2**64
                    and leases.setdefault(seat, lease) == lease, f"Bad {tag} or changed P{seat} lease")
            key = int(row[5])
            if tag == "MOVE1":
                sample = tuple(map(float, row[11:]))
                flags = int(row[9])
                require(seat != 1 and (t, seat) not in steps and 0 <= flags <= 31
                        and key == int(row[7]) == keys[t][i]
                        and not key & ~int(row[6]) and all(math.isfinite(x) for x in sample),
                        f"Unmatched P{seat} movement at {t}")
                steps[t, seat] = flags, sample
            else:
                require((t, seat) not in axes
                        and frames[t]["SAMPLES"][2*i:2*i+2] == row[6:8] and keys[t][i] == key
                        and int(row[7]) and int(row[8]) == AXIS
                        and math.dist(tuple(map(float, row[9:])), (0, -1)) < .001,
                        f"Unbound P{seat} heading at {t}")
                axes.add((t, seat))
    require(len(set(leases.values())) == 4 and len(steps) == 3*len(frames), "Missing lease or guest steps")
    report["leases"] = leases
    restart = report["life_clock_restart"]
    for r in rows(trace.with_suffix(".life.log")):
        require(r[0] not in ("DEATH", "DEATH_VIEW", "DETACH", "WIPE", "PAUSE", "UNOWNED", "RECOVER", "RESCUE_SAVE",
                             "VACANT", "JOINPLACE") and not (r[0] == "LIFE" and int(r[2])),
                f"Native life interrupted: {r[0]}")
        if r[0] == "WATER1":
            local, seat = map(int, r[1:3])
            t = len(floor)//4+1
            expected = t-restart+1 if restart and t >= restart else t
            require(local == expected and t in frames and seat in SEATS and (t, seat) not in floor and len(r) == 10
                    and all(v in ("0", "1") for v in r[3:]), "Bad ground journal")
            floor[t, seat] = r[3:] == ["0", "0", "0", "1", "1", "1", "1"]
            # A key take uses R13, not walking R4. Still require dry
            # ground, both dynamics and collision, with a current report.
            if seat == 2 and r[3:] == ["0", "0", "0", "1", "1", "0", "1"]:
                carry_ground.add(t)
    require(len(floor) == 4*len(frames), "Missing native floor observations")
    return steps, axes, floor, carry_ground


def joint_exit(frames, points, keys, events, floor, pin, link):
    """Bind the two actual jump edges to the supported departure, not just
    P2's approach or a placement mask. Native SUPPORT is checked in supports().
    """
    off, free = events["exit119"], events["free119"]
    require(off < free <= off+12 and free < pin <= link
            and all(rider_mask(frames[t], 119) == 0 for t in range(free, link))
            and all(math.dist(points[pin-1][i], ECO) > 13.7 for i in HOLD),
            "Late or contested #119 release")
    presses = []
    for i in (0, 1):
        hits = [t for t in range(off+1, pin)
                if keys[t][i] & JUMP and not keys[t-1][i] & JUMP]
        require(len(hits) == 2-i and hits[0] <= free
                and (rider_mask(frames[hits[0]-1], 119) or 0) & (1 << i)
                and (i or 24 <= hits[1]-hits[0] <= 48)
                and all(not floor[t, i+1] for t in range(free, link))
                and max(points[t][i][2] for t in range(free, pin)) > points[off][i][2]+.5,
                f"Missing P{i+1} #119 jump or flight")
        presses.append(hits)
    return dict(presses=presses, both_free=free, pin=pin, link=link)


def crossing(frames, points, keys, events, steps, axes, floor, carry_ground, report):
    """Require only the authenticated discontinuities and measure the bodies."""
    trip = report["relocation"]
    warp, placed, uid = trip["warp"], trip["placed"], trip["controller"]
    source = SOURCE[uid]
    link = report["eco"]["exit"]
    pin = report["eco"]["pins"][0]
    require(all(math.dist(x, SPAWN) < .1 for x in points[1]) and fruit(frames[1], 119)
            and math.dist(fruit(frames[1], 119), ROLL) < .05, "Wrong cold spawn")
    require(all(math.dist(x, LINK) < .05 for x in points[link])
            and math.dist(points[pin-1][1], ECO) < 14.5 and math.dist(points[link-1][1], ECO) < 14
            and all(math.dist(x, ECO) > math.dist(points[pin-1][1], ECO)
                    for j, x in enumerate(points[pin-1]) if j != 1), "Wrong ECO approach or link")
    require(math.dist(points[warp-1][1], source) < 3.4 and math.dist(points[warp][1], TARGET) < .75
            and min(math.dist(steps[warp, 2][1], x) for x in (points[warp-1][1], TARGET)) < .02
            and all(math.dist(points[t][1], TARGET) < 10 for t in range(warp, placed+1)),
            "Wrong P2 source or arrival")
    seen = False
    for t in range(warp-3, warp+1):
        for item in frames[t]["WORLD"][4:]:
            if item.startswith(f"{uid},"):
                a = item.split(",")
                require(a[1:3] == ["Gen_Xap", "XAP_Plum_teleport"[:15]]
                        and math.dist(tuple(map(float, a[6:9])), source) < .005, "Foreign XAP actor")
                seen |= int(a[3]) & 7 == 6
    require(seen, "Missing active source actor")
    for t in range(2, len(frames)+1):
        for i in range(4):
            step = math.dist(points[t-1][i], points[t][i])
            moved = t == link or t == (warp if i == 1 else placed)
            require(step > 80 if moved else step < (2.001 if t >= warp else 4),
                    f"Unexpected P{i+1} discontinuity at {t}")
    require(all(math.dist(points[t][i], anchor) > 4 for i in HOLD for t in range(link, placed)
                for anchor in SOURCE.values()), "Competing XAP contact")
    for i, decision in enumerate((report["helper"]["events"]["jump1"], events["jump2"])):
        land = events["ride119"]
        require(any(keys[t][i] & JUMP and not keys[t-1][i] & JUMP
                    for t in range(decision+1, min(decision+13, land)))
                and not keys[land][i] & JUMP
                and max(points[t][i][2] for t in range(decision, land)) > points[decision][i][2]+.5,
                f"Missing P{i+1} intercept press or lift")
    report["approaches"] = {}
    for actor, start, end, gate in ((119, 1, pin, ECO), (143, link, warp, source)):
        ride, off = events[f"ride{actor}"], events[f"exit{actor}"]
        require(start < ride < ride+12 < off < end and 0 <= events["link"]-link < 3
                and 0 <= events["warp"]-warp < 3, f"Wrong #{actor} pilot timeline")
        fire = [t for t in range(ride, off) if (t, 1) in axes and keys[t][0] & FIRE and keys[t][0] & 15]
        require(fire, f"Missing P1 aim/fire assist on #{actor}")
        if report["revision"] >= 4:
            bursts = report["fruit_ai"][f"{actor}:eProc_ProposeAbsoluteSpeedXY"]
            require(any(t < a <= min(t+24, off) for a, _ in bursts for t in fire),
                    f"No native recoil after P1 fire on #{actor}")
        for t in range(ride, off+1):
            q = fruit(frames[t], actor)
            require(q and (rider_mask(frames[t], actor) or 0) & 3 == 3
                    and math.dist(q, points[t][1]) < 2.5
                    and math.dist(q, points[t][0]) < 2.5 and steps[t+1, 2][0] in (24, 25),
                    f"No joint #{actor} support at {t}")
        jump = next((t for t in range(off+1, end) if keys[t][1] & JUMP and not keys[t-1][1] & JUMP), None)
        require(jump and jump <= off+12 and (rider_mask(frames[jump-1], actor) or 0) & 2
                and steps[jump, 2][0] == 25
                and any(steps[t, 2][0] == 0 and not floor[t, 2] for t in range(jump+3, min(jump+12, end)))
                and all(steps[t, 2][0] in (0, 1) and math.dist(steps[t, 2][1], points[t-1][1]) < .02
                        and not (rider_mask(frames[t], actor) or 0) & 2
                        for t in range(jump+3, end))
                and any(not keys[t][1] & JUMP for t in range(jump+1, end))
                and max(points[t][1][2] for t in range(jump, end)) > points[jump-1][1][2]+.5,
                f"No supported P2 dismount from #{actor}")
        driven = [t for t in range(max(jump, end-75), end) if (t, 2) in axes and keys[t][1] & 15
                  and math.dist(steps[t, 2][1], points[t-1][1]) < .02
                  and math.dist(points[t][1], gate) < math.dist(points[t-1][1], gate)-.015]
        require(len(driven) >= 8 and driven[-1] >= end-(45 if actor == 119 else 24)
                and math.dist(points[off][1], gate) > 8,
                f"No bound P2 approach after #{actor}")
        report["approaches"][actor] = dict(jump=jump, driven=spans(driven), before=points[end-1][1])
    if report["revision"] >= 7:
        boarding = report["drop_observations"]["boarding"]
        jump = report["approaches"][143]["jump"]
        if report["revision"] >= 9:
            report["joint_exit"] = joint_exit(frames, points, keys, events, floor, pin, link)
            require(max(boarding) <= events["full143"] < events["exit143"]
                    and jump <= events["free143"] <= events["exit143"]+12,
                    "Unconfirmed #143 boarding or release")
        require(all(link < t < events["exit143"] for t in boarding)
                and not report["fruit_kills"] and math.dist(points[warp-1][1], source) < 3
                and math.dist(steps[warp, 2][1], TARGET) < .002, "Missing #143 ride or exact P200")
        for t in range(min(boarding), placed):
            expected = sum(1 << i for i, start in enumerate(boarding)
                           if start <= t and (i != 1 or t < jump))
            q = fruit(frames[t], 143)
            require(q and rider_mask(frames[t], 143) == expected
                    and all(math.dist(points[t][i], q) < 2.5 for i in range(4) if expected & (1 << i)),
                    f"Broken #143 passenger chain at {t}")
        report["ride143"] = dict(all_four=[max(boarding), jump-1], remaining=[jump, placed-1],
                                 guards=sum(u == 143 and op in GUARDS for _, u, _, op, _ in report["calls"]))
    require(all(floor[t, 2] and math.dist(points[t][1], PAD) < 2.75
                for t in range(placed-3, placed+1)) and placed-3 > warp
            and all(math.dist(points[placed][i], points[placed][1]) < .02 for i in HOLD)
            and all(not (rider_mask(frames[placed], actor) or 0) for actor in (119, 143))
            and all(math.dist(steps[t, 2][1], points[t-1][1]) < .02 for t in range(warp+1, placed+1))
            and all(math.dist(points[placed-1][i], TARGET) > 80 for i in HOLD),
            "No fresh P2 walking floor and exact three-body gather")
    release = events["release"]
    require(placed+18 <= release and release+4*PERIOD <= len(frames)
            and warp > events["exit143"]+13
            and all(not keys[t][i] for i in HOLD for t in range(events["exit143"]+13, release+1))
            and all(not any(keys[t]) and all(floor[t, s] for s in SEATS)
                    for t in range(release-9, release+1)), "No held team and settled release")
    if report["revision"] >= 13:
        report["pad_hop"] = hop_proof(points, keys, events, steps, floor)
        release = events["walks"]
    failures = probes(points, keys, release, steps, axes, floor, report)
    finish_route(frames, points, keys, events, steps, axes, floor, carry_ground, report, failures)


def finish_route(frames, points, keys, events, steps, axes, floor, carry_ground, report, failures):
    """Keep both failures if an independent P2 measurement also falls short."""
    if report["revision"] >= 14 and "static1" in events:
        release = events["walks"]
        require(failures == ["P1 did not independently walk"] and events["static1"] == release+RUN
                and all(math.dist(points[t][0], points[release][0]) < .02
                        for t in range(release+1, release+RUN+1)), "Unbound stationary P1")
        try:
            key_contact(frames, points, keys, events, steps, axes, floor, carry_ground, report)
        except ValueError as exc:
            failures.append(str(exc))
        raise ValueError("; ".join(failures))
    if report["revision"] >= 3 and (not failures or report["revision"] == 7):
        key_contact(frames, points, keys, events, steps, axes, floor, carry_ground, report)
    require(not failures, "; ".join(failures))


def hop_proof(points, keys, events, steps, floor):
    """Keep the P1 re-landing separate from the four grounded press windows."""
    begin, lift, end = events["release"], events.get("lift1"), events.get("walks")
    require(lift and end and begin+6 < lift <= begin+30 and lift+24 < end <= begin+144
            and end+RUN <= len(points), "Incomplete P1 pad hop")
    window = range(begin+1, end+1)
    active = [t for t in window if keys[t][0]]
    origin = points[begin][0]
    require(5 <= len(active) <= 14 and active == list(range(active[0], active[-1]+1))
            and begin+6 < active[0] <= min(lift, begin+18) and floor[active[0]-1, 1]
            and all(keys[t][0] == JUMP for t in active)
            and not floor[lift, 1] and points[lift][0][2] > origin[2]+.5
            and abs(points[end][0][2]-origin[2]) < .04
            and all(floor[t, 1] and math.dist(points[t][0], points[end][0]) < .08
                    for t in range(end-18, end+1)), "Unbound P1 pad jump or landing")
    for t in window:
        p = points[t][0]
        require(math.dist(p[:2], origin[:2]) <= .45 and -.1 < p[2]-origin[2] < 6
                and math.dist(p, points[t-1][0]) < .45
                and all(not keys[t][i] and math.dist(points[t][i], points[begin][i]) < .28
                        and floor[t, i+1] and steps[t, i+1][0] == 1
                        and math.dist(steps[t, i+1][1], points[t-1][i]) < .02 for i in (1, 2, 3)),
                f"Displaced pad party at {t}")
    return dict(press=active[0], lift=lift, settled=end)


def probes(points, keys, release, steps, axes, floor, report):
    results = report["controls"] = {}
    failures = []
    for window_id, (i, mask, dx, dy) in enumerate(trials(report["revision"])):
        seat = i+1
        start = release+window_id*PERIOD
        window = range(start+1, start+PERIOD+1)
        active = [t for t in window if keys[t][i]]
        require(10 <= len(active) <= 23 and active == list(range(active[0], active[-1]+1))
                and start+6 < active[0] <= start+18 and active[-1] <= start+32
                and all(keys[t][i] == mask for t in active)
                and all(not keys[t][j] for j in range(4) if j != i for t in window),
                f"P{seat} missing isolated press/release")
        base = points[active[0]-1]
        end = points[active[-1]]
        travel, across = projected(base[i], end[i], dx, dy)
        walking = sum((t, seat) in axes and math.dist(points[t][i], points[t-1][i]) > .01
                      for t in active)
        ok = (travel > .45 and abs(across) < .4*travel
                and math.dist(points[start+PERIOD][i], points[start+PERIOD-6][i]) < .08
                and all(math.dist(points[t][j], base[j]) < .28
                for j in range(4) if j != i for t in window)
                and all(floor[t, s] and math.dist(points[t][s-1], points[t-1][s-1]) < .4
                        for t in window for s in SEATS)
                and all(steps[t, s][0] == 1 and math.dist(steps[t, s][1], points[t-1][s-1]) < .02
                        for t in window for s in (2, 3, 4))
                and walking >= 6)
        results[seat] = dict(press=active[0], release=active[-1]+1, forward=travel, across=across,
                             mask=mask, heading_steps=walking, passed=ok)
        if not ok:
            failures.append(f"P{seat} did not independently walk")
    stop = release+4*PERIOD
    end = release+RUN if report["revision"] >= 3 else len(points)
    require(end <= len(points), "Short probe tail")
    require(all(not any(keys[t]) and all(floor[t, s] and math.dist(points[t][s-1], points[stop][s-1]) < .28
                                         for s in SEATS)
                for t in range(stop, end+1)), "Unsettled tail")
    return failures


def key_contact(frames, points, keys, events, steps, axes, floor, carry_ground, report):
    """Measure the take even on a failed walk trial; both checks gate passage."""
    start = (events["walks"] if report["revision"] >= 13 else events["release"])+RUN
    end = len(frames)

    def body(t):
        return points[t][1]

    take = report["key_edges"]
    require(len(take) == 2 and take == [(take[0][0], 0, 5, 4), (take[0][0], 1, 1, 2)]
            and start < take[0][0] <= end-18, "Missing native #46 I5/R1 take")
    t = take[0][0]
    if report["revision"] >= 7:
        level = MAP.lower() if report["life_clock_restart"] else MAP
        lifetime = report["key_lifetime"]
        require(lifetime["edges"] == [(2, 23, 28, 0, 1, 3), (2, 23, 28, 1, 3, 1),
                (3, 23, 28, 0, 3, 5), (t, 23, 28, 0, 5, 4), (t, 23, 28, 1, 1, 2)]
                and lifetime["bits"] == [
                    (3, "Plum_10:46:boule_magique:SUN_magic_key", "6", "1", "0", "0"),
                    (t, level+":46:boule_magique:SUN_magic_key", "7", "0", "1", "0")],
                "Wrong native #46 lifetime")
    require(all(all(not keys[u][i] and math.dist(points[u][i], points[start][i]) < .28
                    and floor[u, i+1] for i in HOLD)
                and math.dist(steps[u, 2][1], body(u-1)) < .02 and steps[u, 2][0] in (0, 1)
                for u in range(start+1, end+1)), "Unheld team or carried guest on key run")
    presses = [u for u in range(start+1, t) if keys[u][1] & JUMP and not keys[u-1][1] & JUMP]
    require(len(presses) == 2 and 0 < presses[0]-events.get("jump46", end) <= 12
            and 24 <= presses[1]-presses[0] <= 48 and floor[presses[0]-1, 2]
            and 235 <= body(presses[0]-1)[0] < 237.4
            and max(body(u)[2] for u in range(*presses)) > PAD[2]+.5
            and any(242 < body(u)[0] < 248 and not floor[u, 2] for u in range(presses[0], t))
            and sum((u, 2) in axes and keys[u][1] & RIGHT and body(u)[0]-body(u-1)[0] > .03
                    for u in range(start+1, t)) >= 60, "Missing #46 run-up, jump or glide press")
    require(any((item := ball(frames[u])) and item[0] in REST and math.dist(item[1], BALL) < 1
                and math.dist(item[1], body(u)) < 2 and floor[u, 2] for u in range(max(start, t-24), t)),
            "Missing grounded #46 approach")
    held = events.get("held46", end+1)
    onward = report["revision"] >= 8
    until = events.get("carry46", end) if onward else end
    require(t <= held <= min(t+30, until-18) and all(
        (item := ball(frames[u])) and item[0] == P2_HELD and math.dist(item[1], body(u)) < 4
        and math.dist(body(u), BALL) < 2.5 and u in carry_ground
        and (u < held+4 or not any(keys[u])) for u in range(held, until+1)), "No settled P2 #46 hold")
    if report["revision"] >= 7:
        require(all((item := ball(frames[u])) and item[0] in REST and math.dist(item[1], BALL) < .005
                    for u in range(start, t-1)) and (item := ball(frames[t-1])) and item[0] == 96
                and math.dist(item[1], BALL) < .005
                and all(math.dist(body(u), body(t)) < .1 for u in range(t, until+1))
                and all((item := ball(frames[u])) and item[0] == P2_HELD and u in carry_ground
                        and math.dist(item[1], body(u)) < 4 for u in range(t, held+1)),
                "Unbound #46 rest-to-carry transition")
    report["key"] = dict(actor=46, owner=2, presses=presses, take=t, held=held, stationary_through=until)
    if onward:
        carry_east(frames, points, keys, events, steps, axes, carry_ground, report)


def carry_east(frames, points, keys, events, steps, axes, ground, report):
    """A walk down the actual east ramp with the ball, ending before the gap."""
    start, stop, end = events.get("carry46"), events.get("brake46"), len(frames)
    onward = report.get("revision", 0) >= 13
    if onward:
        end = events.get("stage46")
        require(stop and end == stop+42 and end <= len(frames), "Missing #46 shelf pause")
    require(start and stop and "stop" not in events and start >= events["held46"]+36
            and start < stop <= min(start+330, end-36), "Incomplete #46 east walk")
    enemy = patrol(frames[start])
    require(enemy and enemy[1] <= -243 and enemy[0] <= 266.5, "Unclear #55 crossing")
    first = ball(frames[start])[1]
    driven = []
    for t in range(start+1, end+1):
        body, prev = points[t][1], points[t-1][1]
        item, mask = ball(frames[t]), keys[t][1]
        require(item and item[0] == P2_HELD and math.dist(item[1], body) < 4
                and t in ground and steps[t, 2][0] == 1 and math.dist(body, prev) < .25
                and abs(body[1]-EAST[1]) <= 1.15 and 260 < body[0] < 274
                and -78.15 < body[2] < -75.25
                and hp(frames[t])[1] == hp(frames[start])[1]
                and mask in (0, RIGHT, RIGHT | UP, RIGHT | DOWN), f"Invalid #46 carry at {t}")
        if mask and (t, 2) in axes and body[0]-prev[0] > .01:
            driven.append(t)
    require(len(driven) >= 60 and driven[0] <= start+16 and driven[-1] >= stop-6
            and ball(frames[end])[1][0]-first[0] > 9
            and all(not any(keys[t]) and math.dist(points[t][1], EAST) < 1
                    and math.dist(points[t][1], points[end][1]) < .08
                    for t in range(end-20, end+1)), "No earned #46 east stop")
    report["east"] = dict(start=start, brake=stop, driven=spans(driven), end=points[end][1])
    if onward:
        stage73(frames, points, keys, events, steps, axes, ground, report)


def stage73(frames, points, keys, events, steps, axes, ground, report):
    """Require the east stop first. A staging point earns no socket activation."""
    start, park, end = events["stage46"], events.get("park46"), len(frames)
    require(park and start < park <= min(start+90, end-36)
            and int(frames[events["carry46"]]["KEYS"][9]) >> 16 == 89,
            "Incomplete #46 staging")
    driven = []
    for t in range(events["held46"], end+1):
        body, prev = points[t][1], points[t-1][1]
        item, mask, enemy = ball(frames[t]), keys[t][1], patrol(frames[t])
        require(item and item[0] == P2_HELD and math.dist(item[1], body) < 4
                and hp(frames[t])[1] == hp(frames[events["held46"]])[1]
                and enemy and all(map(math.isfinite, enemy)) and t in ground
                and (not events["carry46"] <= t <= park or math.dist(body[:2], enemy[:2]) >= 3),
                f"Lost #46 or unsafe #55 pass at {t}")
        if t <= start:
            continue
        require(steps[t, 2][0] == 1 and math.dist(steps[t, 2][1], prev) < .02
                and math.dist(body, prev) < .25 and 271.8 <= body[0] < 275.2
                and -239.3 < body[1] < -236.9 and abs(body[2]-LIP[2]) < .1
                and mask in (0, RIGHT, UP, RIGHT | UP) and not any(keys[t][i] for i in HOLD),
                f"Invalid #46 staging at {t}")
        if mask and (t, 2) in axes and math.dist(body, ISLAND) < math.dist(prev, ISLAND)-.01:
            driven.append(t)
    origin, finish = points[start][1], points[end][1]
    require(len(driven) >= 6 and driven[0] <= start+16 and driven[-1] >= park-6
            and finish[0] > origin[0]+1 and finish[1] > origin[1]+.45
            and math.dist(origin, ISLAND)-math.dist(finish, ISLAND) > 1.3
            and math.dist(ball(frames[end])[1], ISLAND) < math.dist(ball(frames[start])[1], ISLAND)-1
            and all(not any(keys[t]) and math.dist(points[t][1], LIP) < .65
                    and math.dist(points[t][1], finish) < .08 for t in range(park+16, end+1)),
            "No earned #46 northeast stop")
    report["stage73"] = dict(start=start, park=park, driven=spans(driven), end=finish,
                             next_island=ISLAND, socket=73, distance=math.dist(finish, SOCKET73))
    if report["revision"] >= 14:
        yaw = facing(int(frames[end]["KEYS"][5]))
        report["stage73"].update(yaw=yaw, throw=False)
        require(start <= events.get("diagonal46", end) < park and 25 <= yaw <= 46
                and all(keys[t][1] == (RIGHT | UP) for t in driven[-4:]),
                "Unaligned #46 island approach")


def boarding(frames, points, keys):
    """Diagnostics even when a death or a missing placement rejects the run."""
    end = min(200, len(frames))
    samples = {}
    for i in (0, 1):
        contact = None
        for t in range(2, end+1):
            now, before = fruit(frames[t], 119), fruit(frames[t-1], 119)
            x = points[t][i]
            if (now and before and now[1] > -282 and points[t-1][i][2]-before[2] > .9
                    and x[2]-now[2] <= .9):
                contact = dict(tick=t, xy=math.dist(x[:2], now[:2]), dz=x[2]-now[2],
                               riders=rider_mask(frames[t], 119))
                break
        samples[i+1] = dict(keys=changes((t, keys[t][i]) for t in range(1, end+1)),
                            cap_crossing=contact)
    return samples


def supports(path, clock, events, report, frames):
    """Cross-check a joint ride against native pre-step support and fruit AI."""
    linked = {}
    for row in rows(path):
        if row[0] == "KEEP":
            continue
        require(row[0] == "SUPPORT" and len(row) == 7 and row[2] == "0", "Bad host support")
        t, uid, seat = clock[int(row[1])], int(row[3]), int(row[4])
        if uid in (119, 143) and report["revision"] >= 7:
            require(seat in SEATS and seat not in linked.get((uid, t), set())
                    and row[5] == "0" and row[6] in ("10", "11"), "Duplicate or invalid native rider")
        if uid in (119, 143) and seat in SEATS:
            linked.setdefault((uid, t), set()).add(seat)
    for uid in (119, 143):
        start, end = events[f"ride{uid}"], events[f"exit{uid}"]
        # R is post-step. The hierarchy is observed before the next step.
        ai = report["fruit_ai"][f"{uid}:eCond_HierIsSonOfActor"]
        require(any({1, 2} <= linked.get((uid, t), set()) and any(a <= t <= b for a, b in ai)
                    for t in range(start+1, end+1))
                and not any(u == uid and start <= t <= end for t, u, _ in report["fruit_kills"]),
                f"Missing joint native rider link or reset on #{uid}")
        if report["revision"] >= 3:
            require(any(u == uid and start < t <= end and node in GUARDS and seat == 2
                        and {1, 2} <= linked.get((uid, t), set())
                        for t, u, _, node, seat in report["calls"]),
                     f"No protected P2 ride on #{uid}")
        if report["revision"] >= 7:
            for t in frames:
                mask = sum(1 << (s-1) for s in linked.get((uid, t), ()))
                previous = rider_mask(frames[t-1], uid) if t > 1 else None
                require(mask == (previous or 0),
                        f"Unbound pre-step support on #{uid} at {t}")


def drop_observations(frames, points, link):
    """WORLD-only observations, including rejected or wiped attempts."""
    window = range(link, min(link+211, len(frames)+1))
    return dict(link=link,
                descent=[next((t for t in window if points[t][i][2] < LINK[2]-.001), None)
                         for i in range(4)],
                active143=spans(t for t in window if fruit(frames[t], 143)),
                boarding=[next((t for t in window if (rider_mask(frames[t], 143) or 0) & (1 << i)), None)
                          for i in range(4)],
                damage=[next((t for t in window if hp(frames[t])[i] < hp(frames[link])[i]), None)
                        for i in range(4)])


def inspect(folder):
    folder = Path(folder)
    report = dict(scope="direct Plum_10 P2 relocation only", passed=False, peer_agreement=False, errors=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        revision = plan["revision"]
        require(plan == manifest(plan["ticks"], plan["skew"], plan["host"], revision)
                and (folder/MARKER).is_file(), "Invalid plan or diagnostic manifest")
        frames = host_frames(folder)
        points = {t: pose(f) for t, f in frames.items()}
        keys = {t: tuple(map(int, f["KEYS"][:4])) for t, f in frames.items()}
        pilot = Pilot(2, skew=plan["skew"], revision=revision)
        for t in range(3, len(frames), 3):
            pilot.command(t, frames[t])
        report.update(host=plan["host"], revision=revision, ticks=len(frames), pilot=pilot.summary(),
                      last=points[len(frames)], boarding=boarding(frames, points, keys),
                      unacked={s: spans(t for t, f in frames.items() if t >= 60
                                        and not int(f["SAMPLES"][2*s-1])) for s in SEATS},
                      life=changes((t, f["LIFE"][0]) for t, f in frames.items()),
                      p2_health=changes((t, hp(f)[1]) for t, f in frames.items()),
                      riders={u: changes((t, rider_mask(f, u)) for t, f in frames.items()) for u in (119, 143)},
                      closest={u: min((math.dist(x[1], q), t) for t, x in points.items())
                               for u, q in {223: ECO, **SOURCE, 247: TARGET}.items()},
                      jumps=[(t, points[t-1][1], x[1]) for t, x in points.items()
                              if t > 1 and math.dist(points[t-1][1], x[1]) > 4])
        if revision >= 3:
            report["scope"] = "direct Plum_10 P2 relocation and #46 take"
            if revision >= 8:
                report["scope"] += " and carry to east shelf"
            if revision >= 13:
                report["scope"] += " and northeast staging toward #73"
            report["closest"][46] = min((math.dist(x[1], BALL), t) for t, x in points.items())
            report["key_tags"] = changes((t, item[0] if (item := ball(f)) else None)
                                         for t, f in frames.items())
        # A partial link can leave the very guest who triggered it behind.
        # Preserve this WORLD observation even on a later rejected wipe.
        for t, group in points.items():
            arrived = sum(1 << i for i, x in enumerate(group) if math.dist(x, LINK) < .05)
            if arrived:
                report["link_observation"] = dict(tick=t, arrived=arrived,
                                                  still119=rider_mask(frames[t], 119))
                break
        for t, _, dest in report["jumps"]:
            if math.dist(dest, LINK) < .05:
                report["drop_observations"] = drop_observations(frames, points, t)
                break
        require(len(frames) == plan["ticks"] and not any((folder/name).exists() for name in
                ("checkpoint-state.entry", "entry-update.log", "transition.txt", "wipe.txt",
                 "campaign.json", "campaign-rules-error.txt", "failure.txt")), "Short, failed or restored capture")
        cp = folder/"checkpoint.log"
        require(not cp.exists() or not any(r.startswith("RESTORE ") and r.endswith(" WIPE")
                                           for r in cp.read_text().splitlines()), "Party wipe and checkpoint restore")
        require(not cp.exists() or not any(r.startswith(("RESTORE", "ENTRY", "REVISIT")) or r.endswith(" TEST")
                                           for r in cp.read_text().splitlines()), "Forced entry or restore")
        trace, = folder.glob("*.trace")
        for suffix in (".trace.ai", ".life.log", ".movement.log", ".heading.log", ".interaction.log"):
            require(list(folder.glob("*"+suffix)) == [trace.with_suffix(suffix)], f"Mixed or missing {suffix}")
        for fn, args in ((native, (trace, frames)), (peers, (folder, frames, plan))):
            try:
                fn(*args, report)
            except ERRORS as exc:
                report["errors"].append(f"{fn.__name__}: {type(exc).__name__}: {exc}")
        if not report["errors"]:
            samples = inputs(trace, frames, keys, report)
            crossing(frames, points, keys, pilot.events, *samples, report)
            report["passed"] = True
    except ERRORS as exc:
        report["errors"].append(f"{type(exc).__name__}: {exc}")
    return report


def audit(folder):
    report = inspect(folder)
    require(report["passed"], "; ".join(report["errors"]))
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", "--capture", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--skew", type=int, choices=(0, 3, 6, 9), help="delay both launch jumps, in ticks")
    cli.add_argument("--revision", type=int, choices=REVISIONS,
                      help="1 staggered, 2 joint, 3 joint then #46, 4 bank steering, "
                           "5 early #119 setup, 6 high bank before falls (default), "
                           "7 coast over the last lip before jumping, 8 phased walks and #46 east carry, "
                           "9 adaptive #119 dismount and full-party link, "
                           "10 protect P1 before the joint jump at #223, "
                           "11 anticipate #119 rebounds and the #223 deadline, "
                            "12 delay the south recoil before the #143 shoulder, "
                             "13 re-land P1 and stage #46 at the northeast lip toward #73, "
                             "14 test P1 turn and align P2 toward the next island")
    args = cli.parse_args()
    if args.audit and any(v is not None for v in (args.ticks, args.skew, args.revision)):
        cli.error("Use --ticks, --skew and --revision only with --record")
    result = (record(TICKS if args.ticks is None else args.ticks, args.skew or 0, revision=args.revision or REVISION)
              if args.record else inspect(args.audit))
    print(json.dumps(result, indent=2, allow_nan=False))
    raise SystemExit(0 if result["passed"] else 1)
