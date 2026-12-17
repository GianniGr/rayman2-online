"""Cold Plum_10: P2 leads #223, the first XAP crossing to #247 and (v3+) #46.

python -B -m qa.plum_relocation --record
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
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require
from qa.morb_submap import digest
from qa.parallel_live import HOST, host_hash
from qa.plum_ride import AXIS, DOWN, FIRE, JUMP, LEFT, MAP, MARKER, RIGHT, ROLL, SPAWN, UP, spans
from qa.projectile_heading import facing
from qa.rodeo_mushroom import rider_mask
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows


WATCH = "119,143,223,247,250,251,253,254"
REVISION = 6
TICKS = 7200
HOLD = (0, 2, 3)  # zero-based teammates
ECO = (21.40859, -99.19922, -487.63916)
LINK = (126.33069, -133.98584, -100.25005)
SOURCE = {250: (127.30555, -212.29504, -169.33177), 251: (127.57607, -212.30957, -163.12718)}
TARGET = (217.67838, -236.72449, -63.92884)
PAD = (223.5, -238.4, -69.81)
BALL = (261.23257, -238.41118, -74.70158)
# Rest can retain OSO_SCRIPT_ACTION (96): #46 publishes 101 from tick 3.
REST, P2_HELD = (5, 96 | 5), (2 << 4) | 13
GUARDS = ("PLUM_DISTANCE_SEAT", "PLUM_FADE_SEAT")
PERIOD = 54
RUN = 4*PERIOD + 36  # let all four release probes settle before the run-up
# Stay off the -X ramp. Separate along the long axis and across the flat.
D = math.sqrt(.5)
PROBES = ((RIGHT, 1, 0), (RIGHT | DOWN, D, -D), (UP, 0, 1), (DOWN, 0, -1))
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
    for uid, offset, pt in ((46, 0xa825, BALL), (223, 0x27ccd, ECO), (119, 0x19509, ROLL),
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

    def key_run(self, t, p, f):
        e = self.events
        if self.i != 1 or "held46" in e:
            return 0
        item = ball(f)
        if item and item[0] == P2_HELD:
            e["held46"] = t
            return 0
        if t-e["release"]-RUN > 540:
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
        if "link" in e and math.dist(p, TARGET) < 10:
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
            if self.revision >= 3 and t-e["release"] >= RUN:
                return self.key_run(t, p, f)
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
            if "lost" in e:
                return 0
            if self.revision >= 3:
                previous = self.previous_fruit.get(uid)
                if self.revision >= 5 and uid == 119:
                    k, direction = chuteaim(self.legs[uid], q, previous, int(f["KEYS"][4]),
                                            high_bank=self.revision >= 6)
                elif self.revision >= 4:
                    k, direction = bankaim(uid, self.legs[uid], q, previous, int(f["KEYS"][4]))
                else:
                    k, direction = counteraim(CHUTE3 if uid == 119 else BEND3, self.legs[uid], q, previous)
                self.previous_fruit[uid] = q
            else:
                k, target = ahead(course, self.legs[uid], q)
                direction = aim(target, q)
            self.legs[uid] = k
            if (uid == 119 and -92 < q[1] < -83 and q[2] < -455 or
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
    require(type(revision) is int and revision in (1, 2, 3, 4, 5, 6)
            and type(ticks) is int and 300 <= ticks <= 12000 and type(skew) is int
            and skew in (0, 3, 6, 9) and re.fullmatch("[a-f0-9]{64}", host), "Invalid plan")
    return dict(diagnostic="plum-relocation", revision=revision, mode="direct", level=MAP, players=4,
                axis=AXIS, watch=WATCH, ticks=ticks, skew=skew, sna=mask_profiles.DIGESTS[MAP], host=host)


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


def engine(path, clock, link):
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
    for local, (step, f) in zip(clock, tail):
        t = clock[local]
        require(step == tail[0][0]+t-1 and f["tmr.trame"] == digest(local+1)
                and f["mode"] == "9" and f["lvl"].lower() == MAP.lower()
                and f["eng.submap"] == (cold if t < link else digest(0x20000)),
                f"Wrong engine clock or unexpected submap at {t}")


def native(trace, frames, report):
    clock = {}
    latches = []
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            _, wire_tick, local, level = r
            require(level.lower() == MAP.lower() and int(wire_tick) == len(clock)+1
                    and int(local) not in clock, "Foreign or duplicate native frame")
            clock[int(local)] = int(wire_tick)
        else:
            require(r[0] == "BOOL" and len(r) == 7 and r[2].split(":")[0].lower() == MAP.lower(),
                    "Unexpected probe or foreign interaction")
            if r[2].split(":")[1] in ("250", "251") and r[3] == "0":
                latches.append((int(r[1]), r[2].split(":")[1], *r[4:6]))
    require(len(clock) == len(frames) and list(clock) == list(range(min(clock), max(clock)+1)),
            "Incomplete native clock")
    log = rows(trace)
    require(next(log) == ["VISIT", str(min(clock)), MAP], "Wrong visit")
    edges, takes = [], []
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
    with patch.dict(boat_exit.PROFILE, {MAP: profile}):
        proof = report["eco"] = boat_exit.controller(MAP, 2, False, link, eco, edges)
    engine(trace.parent/"game.log", clock, link)
    maps = list(rows(trace.parent/"maps.txt"))
    require(maps in ([["1", MAP]], [["1", MAP], [str(link), MAP.lower()]]), "Mixed map journal")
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
    require([r for t, u, r in branches if (t, u) == (warp, uid)] == [1]*3+[2]*7
            and all(link < t <= warp and u == uid for t, u, _ in branches)
            and [(clock[t], u, a, b) for t, u, a, b in latches] in ([], [(warp, "251", "0", "1")])
            and ops.get((warp, uid, 1)) == radial + [("eCond_Et", 0)]
            and ops.get((warp, uid, 2)) == radial + [("eCond_Not", 1), ("eCond_Et", 1),
            (MOVE, -1), ("eProc_ChangeOneCustomBit", -1), (POSITION, 2)],
            "Unbound P200 or missing shared-latch branch")
    appearances = [key for key, seq in ops.items() if key[1] == 247 and ("eProc_KillPerso", -1) in seq]
    require(activation == [(uid, MOVE), (uid, POSITION), (247, "eProc_ChangeComport"),
                           (247, "eProc_ChangeComportReflex"), (247, "eProc_KillPerso")]
            and len(appearances) == 1 and warp <= appearances[0][0] < placed and appearances[0][2] == 1
            and ops[appearances[0]] == radial + [("eProc_ChangeComport", -1),
                ("eProc_ChangeComportReflex", -1), ("eProc_KillPerso", -1)],
            "Missing native #247 apparition")
    report["relocation"] = dict(controller=uid, warp=warp, apparition=appearances[0][0],
                                placed=placed, target=247, owner=seat)
    if report["revision"] >= 2:
        supports(trace.parent/"support.log", clock, report["pilot"]["events"], report)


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
    for r in rows(trace.with_suffix(".life.log")):
        require(r[0] not in ("DEATH", "DEATH_VIEW", "DETACH", "WIPE", "PAUSE", "UNOWNED", "RECOVER",
                             "VACANT", "JOINPLACE") and not (r[0] == "LIFE" and int(r[2])),
                f"Native life interrupted: {r[0]}")
        if r[0] == "WATER1":
            t, seat = map(int, r[1:3])
            require(t in frames and seat in SEATS and (t, seat) not in floor and len(r) == 10
                    and all(v in ("0", "1") for v in r[3:]), "Bad ground journal")
            floor[t, seat] = r[3:] == ["0", "0", "0", "1", "1", "1", "1"]
            # A key take uses R13, not walking R4. Still require dry
            # ground, both dynamics and collision, with a current report.
            if seat == 2 and r[3:] == ["0", "0", "0", "1", "1", "0", "1"]:
                carry_ground.add(t)
    require(len(floor) == 4*len(frames), "Missing native floor observations")
    return steps, axes, floor, carry_ground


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
    probes(points, keys, release, steps, axes, floor, report)
    if report["revision"] >= 3:
        key_contact(frames, points, keys, events, steps, axes, floor, carry_ground, report)


def probes(points, keys, release, steps, axes, floor, report):
    trials = report["controls"] = {}
    for i, (mask, dx, dy) in enumerate(PROBES):
        seat = i+1
        start = release+i*PERIOD
        window = range(start+1, start+PERIOD+1)
        active = [t for t in window if keys[t][i]]
        require(10 <= len(active) <= 23 and active == list(range(active[0], active[-1]+1))
                and start+6 < active[0] <= start+18 and active[-1] <= start+32
                and all(keys[t][i] == mask for t in active)
                and all(not keys[t][j] for j in range(4) if j != i for t in window),
                f"P{seat} missing isolated press/release")
        base = points[active[0]-1]
        end = points[active[-1]]
        travel = sum((b-a)*d for a, b, d in zip(base[i], end[i], (dx, dy)))
        across = sum((b-a)*d for a, b, d in zip(base[i], end[i], (-dy, dx)))
        require(travel > .45 and abs(across) < .4*travel
                and math.dist(points[start+PERIOD][i], points[start+PERIOD-6][i]) < .08
                and all(math.dist(points[t][j], base[j]) < .28
                for j in range(4) if j != i for t in window)
                and all(floor[t, s] and math.dist(points[t][s-1], points[t-1][s-1]) < .4
                        for t in window for s in SEATS)
                and all(steps[t, s][0] == 1 and math.dist(steps[t, s][1], points[t-1][s-1]) < .02
                        for t in window for s in (2, 3, 4))
                and sum((t, seat) in axes and math.dist(points[t][i], points[t-1][i]) > .01
                        for t in active) >= 6, f"P{seat} did not independently walk")
        trials[seat] = dict(press=active[0], release=active[-1]+1, forward=travel, mask=mask)
    stop = release+4*PERIOD
    end = release+RUN if report["revision"] >= 3 else len(points)
    require(end <= len(points), "Short probe tail")
    require(all(not any(keys[t]) and all(floor[t, s] and math.dist(points[t][s-1], points[stop][s-1]) < .28
                                         for s in SEATS)
                for t in range(stop, end+1)), "Unsettled tail")


def key_contact(frames, points, keys, events, steps, axes, floor, carry_ground, report):
    """Only after relocation, landing, four independent walks and a neutral hold."""
    start, end = events["release"]+RUN, len(frames)

    def body(t):
        return points[t][1]

    take = report["key_edges"]
    require(len(take) == 2 and take == [(take[0][0], 0, 5, 4), (take[0][0], 1, 1, 2)]
            and start < take[0][0] <= end-18, "Missing native #46 I5/R1 take")
    t = take[0][0]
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
    require(t <= held <= min(t+30, end-18) and all(
        (item := ball(frames[u])) and item[0] == P2_HELD and math.dist(item[1], body(u)) < 4
        and math.dist(body(u), BALL) < 2.5 and u in carry_ground
        and (u < held+4 or not any(keys[u])) for u in range(held, end+1)), "No settled P2 #46 hold")
    report["key"] = dict(actor=46, owner=2, presses=presses, take=t, held=held)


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


def supports(path, clock, events, report):
    """Cross-check a joint ride against native pre-step support and fruit AI."""
    linked = {}
    for row in rows(path):
        if row[0] == "KEEP":
            continue
        require(row[0] == "SUPPORT" and len(row) == 7 and row[2] == "0", "Bad host support")
        t, uid, seat = clock[int(row[1])], int(row[3]), int(row[4])
        if uid in (119, 143) and seat in (1, 2):
            linked.setdefault((uid, t), set()).add(seat)
    for uid in (119, 143):
        start, end = events[f"ride{uid}"], events[f"exit{uid}"]
        # R is post-step. The hierarchy is observed before the next step.
        ai = report["fruit_ai"][f"{uid}:eCond_HierIsSonOfActor"]
        require(any(linked.get((uid, t)) == {1, 2} and any(a <= t <= b for a, b in ai)
                    for t in range(start+1, end+1))
                and not any(u == uid and start <= t <= end for t, u, _ in report["fruit_kills"]),
                f"Missing joint native rider link or reset on #{uid}")
        if report["revision"] >= 3:
            require(any(u == uid and start < t <= end and node in GUARDS and seat == 2
                        and linked.get((uid, t)) == {1, 2}
                        for t, u, _, node, seat in report["calls"]),
                    f"No protected P2 ride on #{uid}")


def inspect(folder):
    folder = Path(folder)
    report = dict(scope="direct Plum_10 P2 relocation only", passed=False, peer_agreement=False, errors=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        revision = plan["revision"]
        require(plan == manifest(plan["ticks"], plan["skew"], plan["host"], revision)
                and (folder/MARKER).is_file(), "Invalid diagnostic manifest")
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
            report["closest"][46] = min((math.dist(x[1], BALL), t) for t, x in points.items())
            report["key_tags"] = changes((t, item[0] if (item := ball(f)) else None)
                                         for t, f in frames.items())
        require(len(frames) == plan["ticks"] and not any((folder/name).exists() for name in
                ("checkpoint-state.entry", "entry-update.log", "transition.txt", "wipe.txt",
                 "campaign.json", "campaign-rules-error.txt", "failure.txt")), "Short, failed or restored capture")
        cp = folder/"checkpoint.log"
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
    cli.add_argument("--revision", type=int, choices=(1, 2, 3, 4, 5, 6),
                     help="1 staggered, 2 joint, 3 joint then #46, 4 bank steering, "
                          "5 early #119 setup, 6 high bank before falls (default)")
    args = cli.parse_args()
    if args.audit and any(v is not None for v in (args.ticks, args.skew, args.revision)):
        cli.error("Use --ticks, --skew and --revision only with --record")
    result = (record(TICKS if args.ticks is None else args.ticks, args.skew or 0, revision=args.revision or REVISION)
              if args.record else inspect(args.audit))
    print(json.dumps(result, indent=2, allow_nan=False))
    raise SystemExit(0 if result["passed"] else 1)
