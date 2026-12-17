"""Morb_10 MegaShoot diagnostic. Only --record starts a private host.

python -B -m qa.charge_live --archives
python -B -m qa.charge_live --diagnose DIRECTORY
python -B -m qa.charge_live --audit DIRECTORY
python -B -m qa.charge_live --record
python -B -m qa.charge_live --record --pipe-rider

Fresh direct visit, four claimed sockets. No incoming save, power, HP,
entry override or test checkpoint. A route miss is never recovery proof.
"""
import argparse
import asyncio
from collections import deque
from dataclasses import replace
from functools import partial
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from abilities.early_route import DOWN, RIGHT, UP
from net import checkpoints, host, progress
from qa import health_handoff as survey, marker_receipt, morb_submap as route, wipe_live as wipe
from qa.earned_drop import intersections, triangles
from qa.first_cage import cage_readers
from qa.health_handoff import require
from qa.learn30_route import steer
from qa.learn31_route import CLIMB, WALL_TRANSITIONS
from qa.shell_flight import SEATS, host_frames, hp, pose, rows
from qa.ski_ride import IDLE, JUMP, LEFT
from world import megashoot_profiles as mega
from world.barrel_route import item


MAP = "Morb_10"
WATCH = "1,29,56,71,97,128,163,200"
TICKS = 10800
LEGACY = "OHR1 POWER1 MORB5"
PLANKS = "OHR1 POWER1 MORB6"
BEAM1 = PLANKS+" BEAM1"
NET1 = BEAM1+" NET1"
PIPE1 = NET1+" PIPE1"
PROFILE = PIPE1+" LINK1"
GLIDE1 = PIPE1+" GLIDE1"
RESERVE = GLIDE1+" CHG1"
PROFILES = (LEGACY, PLANKS, BEAM1, NET1, PIPE1, PROFILE, GLIDE1, RESERVE)
BEAM = ["97", "boite_laser", "MIC_BoiteDisco"]
RUN_GAP = {28: 13.7, 56: 10.75, 29: 6.55}
# oso_publish_vehicle returns without a row on Morb. Unlike Mine, even
# a zero VEHICLE would be an unexpected publication on either journal.
CHANNELS = tuple(k for k in wipe.CHANNELS if k != "VEHICLE")
POWER = (-13610.00488, 5037.33984, 13321.05859)
MARKER = (-13594.94922, 5032.62939, 13317.21094)
PARK = (-13592.7, 5033.8)
LIP = (-13597.2, 5035.6)
PIT = (-13611, 5035.6)
FLOOR = 13307.75
POST = (-13593.6, 4836)
DOCK_END = (-13601.62, 4834.43)
STOP = (-13603.1, 4833.87, 13319.5)
PIPE = (-13592.25, 4956, 13338.5)
STAND = (-13591.8, 5033.2)
BRAKE = 1.25
PICKUP = ["163", "megashoot", "ARG_MegaShoot"]
BARREL = ["71", "tonneau_boum", "BNT_TonneauFuse"]
FLAME = ["200", "flamme", "BNT_EnferDeDant"]
EMPTY = (0, 0, 255, 0, 1, 1, 0)+(0,)*32+(12, 12)+(0,)*11
STEPS = (2, 4, 0)
WRITE = "eProc_SetBooleanInArray"
COUNT = "eFunc_GetNumberOfBooleanInArray"
SUB = "eProc_SubHitPoints"
READ = "eFunc_GetHitPoints"
KILL = "eProc_KillPerso"
MARKERS = {135: (-13975.29785, 4821.26318, 13356.11816),
           64: (-13714.72070, 4933.00488, 13347.65625),
           62: (-13581.90527, 4856.27246, 13325.09766), 136: MARKER}


def inventory(bits):
    # Seven flags then 45 zero-based words. OSC8 stores one-based elements.
    return EMPTY[:37]+(bits,)+EMPTY[38:]


def profiles():
    require({5, 6} <= route.WATCHES.keys() and wipe.BANK_PROFILE == "BANK2",
            "Need the revision 5/6 courses and BANK2")
    route.layout()
    table = mega.verify()
    require(mega.SITES[MAP] == (163, 2., 0x17be87) and
            table[MAP].strip() == '{"Morb_10",163,36,58,2.0f},', "Wrong MegaShoot profile")
    data = route.read_level(mega.levels(), route.retail.NAME, {route.retail.NAME: route.retail.SHA256})
    word, ptr = cage_readers(data)
    for std, uid, family, model, target in (
            (0x2451d+0x158, 136, 25, 33, MARKER), (0x28cdd+0x158, 163, 36, 58, POWER)):
        obj = ptr(ptr(std+12)+4)
        require(ptr(obj+4) == std and struct.unpack_from("<III", data, std) == (family, model, uid-1)
                and ptr(ptr(obj+32)) == 0x46710 and
                math.dist(struct.unpack_from("<3f", data, ptr(ptr(std+12)+36)+4), target) < .001,
                f"Wrong fixed #{uid} or sector")
        if uid == 163:
            require(word(ptr(obj)+0x94) == 1 and word(std+36) == 0x202001,
                    "Wrong #163 channel count or animation flags")
    faces = [f for ipo in (0x46a1c, 0x46e2c) for f in triangles(data, ptr, ipo) if f[2][2] > .75]
    for (x, y), elem, z in ((MARKER[:2], 0x83dec, MARKER[2]), (PARK, 0x83dec, 13317.2),
                            (LIP, 0x83dec, 13317.28), (PIT, 0x80424, FLOOR),
                            (POWER[:2], 0x80424, FLOOR), (STAND, 0x83dec, 13317.19)):
        _, face, point = min(intersections(faces, (x, y, 13335), (x, y, 13300)))
        require(face[0] == elem and abs(point[2]-z) < .05, "Wrong retail ledge or drop")
    actors = {a.uid: a for a in mega.actors(data)[0]}
    laser = mega.Script(data, actors[97])
    require((actors[97].family, actors[97].model, laser.rule(2, 5)) == (29, 42, 0x16a80b),
            "Changed #97 beam")
    # Local X/Z squared distance to MainActor + (0,0,1), then collider 10, damage 3.
    route.matches(data, laser.rule(2, 5)+30*8, (11, 12), (13, 0x3f333333), (1, 6))
    route.matches(data, laser.rule(2, 5)+49*8, (4, 234), (12, 10), (12, 0), (13, 0x40400000))
    for uid, model, center in ((71, 35, (-13577.38, 4857.685, 13325.774)),
                               (200, 25, (-13579.706, 4862.276, 13327.37))):
        require(actors[uid].model == model and math.dist(center, struct.unpack_from(
            "<3f", data, ptr(ptr(actors[uid].std+12)+36)+4)) < .01, "Wrong crossing landmarks")
    for uid in (26, 27, 28, 56):
        require(struct.unpack_from("<I", data, actors[uid].std+36)[0] & 0x201203 == 0x201203,
                "Changed unseen pontoon or barrel")
    barrel = mega.Script(data, actors[29])
    require(struct.unpack_from("<I", data, barrel.buf+8) == (2,)
            and math.dist(struct.unpack_from("<2f", data, ptr(barrel.buf+20)), DOCK_END) < .01,
            "Wrong #29 route")
    require(any(abs(q[2]-13326.1) < .1 for _, _, q in intersections(
        triangles(data, ptr, 0x44488), (*POST, 13330), (*POST, 13320))), "Missing landing post")
    # The low skirt, bend and east face share the entrance wall's 0x40
    # climb material. The post itself has no such material.
    net = list(triangles(data, ptr, 0x44690))
    for x, z, elem in ((-13599, 13323, 0x6b758), (-13599, 13330, 0x6b4e4),
                       (-13592, 13330, 0x6b4e4), (-13588, 13330, 0x6b4e4)):
        _, face, _ = min(intersections(net, (x, 4842, z), (x, 4827, z)))
        require(face[0] == elem and word(ptr(ptr(elem)+12)) == 0x400001, "Changed dock net")
    x, y, z = PIPE
    require(any(abs(q[2]-z) < .1 for _, _, q in intersections(
        triangles(data, ptr, 0x461fc), (x, y, z+1), (x, y, z-1))), "Missing #128 pipe")
    x, y, z = route.FOOTING["shore"]
    require(any(abs(q[2]-z) < .05 for _, _, q in intersections(
        triangles(data, ptr, 0x44aa0), (x, y, z+1), (x, y, z-1))), "Missing shore")
    for uid in (28, 56):
        require(actors[uid].model == actors[21].model == 20 and math.dist(
            struct.unpack_from("<3f", data, ptr(ptr(actors[uid].std+12)+36)+4), route.LOWER[uid]) < .02,
            "Changed sinking barrel")
    for point in (route.RIM[0], (-13801, 4939), (-13796, 4941), route.RIM[1], (-13790, 4943)):
        _, face, q = min(intersections(triangles(data, ptr, 0x43344),
                                       (*point, 13355), (*point, 13346)))
        require(face[0] == 0x601e8 and 13349 < q[2] < 13350, "Missing upper walk")
    return route.retail.SHA256


def scout_view(frame):
    """Assign the course's scout role to P1 and passenger role to P2.

    Only the steering calculation uses this local perspective. The platform
    mask needs the same permutation as positions, held keys and animation.
    """
    s, k = frame["STATE"], frame["KEYS"]
    view = dict(frame, STATE=s[4:]+s[3:4]+s[:3],
                KEYS=[k[i] for i in (1, 0, 2, 3, 5, 4, 6, 7, 9, 8, 10, 11)],
                WORLD=frame["WORLD"][1::-1]+frame["WORLD"][2:])
    if "PLATFORM" in frame:
        entries = frame["PLATFORM"][:1]
        for item in frame["PLATFORM"][1:]:
            base, raw = item.rsplit(",R", 1)
            mask = int(raw)
            entries.append(f"{base},R{(mask & 12) | ((mask & 1) << 1) | ((mask & 2) >> 1)}")
        view["PLATFORM"] = entries
    return view


def pontoon(key, clip):
    # r5's periodic jump toggled OUT of the helicopter above the lethal
    # sheet west of #27. Once deployed, steer without a second press.
    return key & ~JUMP if clip in (21, 22) else key


def lower_center(frame, uid):
    if uid == "post":
        return (*POST, 13326.1)
    if uid == "shore":
        return route.FOOTING[uid]
    model = "OLD_tonneau_res" if uid == 29 else "OLD_tonneau_vas"
    return item(frame["WORLD"], [str(uid), "tonneau_vase", model])[0]


class Pilot:
    """Runs once per socket. Decisions use completed socket publications only."""
    def __init__(self, mode="charge", *, profile=PROFILE):
        require(mode == "charge" and profile in PROFILES, "Unexpected control profile")
        self.course = route.Pilot(5 if profile == LEGACY else 6)
        self.assist = profile == PROFILE
        self.coast = profile in (GLIDE1, RESERVE)
        self.guided = self.assist or self.coast or profile == PIPE1
        self.net = self.guided or profile == NET1
        self.beam = self.net or profile == BEAM1
        self.rider = self.lift = None
        self.bend = self.vector = self.detach = self.ejected = self.free = None
        self.parked = self.deploy = self.overlap = self.armed = None
        self.dock = None
        self.side, self.side_start = LEFT, None
        self.powered = self.drop = self.release = None
        self.last_beam = self.run = None
        self.pause = self.hop = None
        self.transfer = None
        self.deck = self.launched = None
        self.held = self.near = None
        self.flying = False
        self.link = self.contact = self.capture = self.restart = None
        self.previous = 0
        self.glide = False
        self.legs = [0]*4
        self.jump = [None]*4

    def approach(self, t, f):
        # P3 opens the grille. After both board #22, keep the host camera
        # with the scout: #26, #27, #28 and #56 also freeze when unseen.
        if (not self.transfer and self.course.entrance.seen_middle and
                self.course.passenger.stage == "ride" and route.riders(f, 22) == 3):
            self.transfer = t
        if not self.transfer:
            return self.course.inputs(t, f)
        crossing = self.course.crossing
        if crossing is None:
            if self.deck or self.course.leg in (8, 9) and route.riders(f, 28) == 1:
                return self.cross(t, f), 0, 0, 0
        elif self.course.interrupted or int(f["LIFE"][0]) or min(hp(f)[:4]) <= 0:
            # The custom barrel/flight legs bypass course.inputs. Do not
            # resume an airborne target from a survivor placement.
            self.course.interrupted = True
            return IDLE
        elif self.course.leg == 6 and crossing.uid in (28, 56, 29, "net", "post", "shore"):
            return self.lower(t, f, crossing), 0, 0, 0
        if self.course.leg == 12:
            lead = self.flight(t, f)
            guest = self.unboard(t, f) if self.assist and self.free else 0
            return lead, guest, 0, 0
        wait, lead, gear, rear = self.course.inputs(t, scout_view(f))
        if crossing and self.course.leg == 0:
            lead = self.climb(t, f, lead)
        elif crossing and self.course.leg == 5 and pose(f)[0][0] >= -13732:
            # Run down the continuous ramp. An arbitrary last jump at #64
            # can leave the scout airborne through the whole launch window.
            lead &= ~JUMP
        elif not crossing and self.course.leg in (7, 8):
            lead = pontoon(lead, int(f["KEYS"][8]) >> 16)
        return lead, wait, gear, rear

    def climb(self, t, f, key):
        x, y, z = pose(f)[0]
        clip = int(f["KEYS"][8]) >> 16
        entrance = self.course.entrance
        if entrance.stage == "wall":
            # #69's fifth SUN_basic was aimed while P1 was already near
            # the top. Pause lower down once, then climb across its line.
            if self.pause is None and clip == 31 and 13341 <= z < 13344:
                self.pause = t
            if self.pause is not None and t-self.pause < 33 and 13340 < z < 13345:
                return 0
            if z > 13347 and clip in (4, 19, 20, 28):
                # Pull NW onto the walk, not SW back toward the wall foot.
                return steer((x, y), (-13801, 4939))
        if entrance.stage == "upper":
            # The next shot met the turn across 0x601e8. Hop along the
            # supported bend, keeping the course's steering around the pit.
            if (self.hop is None and -13797 <= x < -13793 and y >= 4941
                    and 13349 < z < 13350 and clip in route.GROUND and not int(f["KEYS"][0]) & JUMP):
                self.hop = t
            if self.hop is not None and t-self.hop < 18:
                return key | JUMP
            # NET1 landed before the next #69 shot crossed the bend.
            # Launch a separate hop from the running walk, after release.
            if (self.guided and self.hop and t-self.hop >= 75 and not self.bend
                    and -13786.5 <= x < -13783 and 4939 < y < 4943 and 13349 < z < 13350
                    and clip in (2, 215) and int(f["KEYS"][0]) & LEFT
                    and not int(f["KEYS"][0]) & JUMP):
                self.bend = t
            if self.bend and t-self.bend < 18:
                return key | JUMP
        return key

    def clear_run(self, t, f):
        # #97 moves vertically. On the first #28 run its low sweep met
        # P1 just after takeoff. Let it rise before starting the stride,
        # not halfway through the run or on a countdown from map entry.
        center, _ = item(f["WORLD"], BEAM)
        prior = self.last_beam
        self.last_beam = (t, center[2]) if center else None
        if (not center or not prior or prior[0] != t-3 or prior[1] > center[2]
                or not 13326.2 <= center[2] <= 13329.6):
            self.run = None
            return False
        if self.run is None and prior[1] < center[2] <= 13327.4:
            self.run = t
        return self.run is not None and t-self.run < 45

    def depart(self, t, f, jump, p, deck, clip):
        # #29 coasts after ProposeSpeed ends. Require the actual far
        # pocket and consecutive stationary XY observations before running.
        key = int(f["KEYS"][0])
        if (not deck or route.riders(f, 29) != 1 or key & JUMP or not route.on_deck(p, deck)
                or math.dist(deck[:2], STOP[:2]) > .35 or abs(deck[2]-STOP[2]) > .6):
            self.dock = None
            return 0
        if jump.stage == "ride":
            prior = self.dock
            if (not prior or t != prior[0]+3 or deck[:2] != prior[1]
                    or math.dist(p[:2], prior[2]) > .01):
                self.dock = t, deck[:2], p[:2], t
                return 0
            self.dock = t, *prior[1:]
            if (t-prior[3] < 9 or key or not int(f["KEYS"][8]) or clip not in route.GROUND):
                return 0
            jump.enter("run", t, p)
        elif not self.dock or t != self.dock[0]+3 or deck[:2] != self.dock[1]:
            self.dock = None
            jump.enter("ride", t, p)
            return 0
        else:
            self.dock = t, *self.dock[1:]
        # Timed heading: SE is nearly normal to the 0x6b758 skirt.
        # Leave ~4.6 to the face, rather than running at the high post.
        direction = UP | LEFT
        if t-jump.events[-1][0] > 45 or math.dist(p[:2], deck[:2]) > 2.1:
            return 0
        if not int(f["KEYS"][8]) or clip not in (*route.GROUND, 12, 159):
            return 0
        if (p[0]-deck[0])-(p[1]-deck[1]) < .75 or clip != 2 or key != direction:
            return direction
        jump.uid = "net"
        jump.enter("jump", t, p)
        return jump.jump(t, p, 0, direction, False)

    def traverse(self, t, f, jump, p, clip, held):
        x, y, z = p
        if jump.stage == "jump":
            if clip not in CLIMB:
                # Short catch: release before contact; no helicopter pulse
                # that could turn into a second jump on the wall.
                return jump.jump(t, p, held, UP | LEFT, False)
            if (not jump.applied or not jump.released or route.riders(f, 29) != 0
                    or not (-13605 < x < -13595 and 4827 < y < 4835 and 13320 < z < 13327)):
                return 0
            jump.enter("climb", t, p)
        if clip not in CLIMB and clip not in WALL_TRANSITIONS:
            self.side_start = None
            return 0
        if z < 13329:
            self.side_start = None
            return UP
        if x >= -13588.5 and y >= 4838.3:
            if held or clip not in CLIMB:
                return 0
            jump.uid, jump.aim = "shore", route.FOOTING["shore"]
            jump.enter("jump", t, p)
            return jump.jump(t, p, held, DOWN | LEFT, False)
        # Wall-side input can invert with the camera. Measure only
        # echoed single-axis movement, including across the bend.
        if int(f["KEYS"][0]) != self.side:
            self.side_start = None
        elif not self.side_start or x > self.side_start[1]+.15:
            self.side_start = t, x
        elif t-self.side_start[0] >= 24 or (t-self.side_start[0] >= 9 and x < self.side_start[1]-.15):
            self.side ^= LEFT | RIGHT
            self.side_start = None
        return self.side

    def lower(self, t, f, jump):
        # T113 handles the ramp and two planks in the local scout view.
        # From the #27 launch onward use real P1 masks. #28/#56 share
        # #21's model: its live Z sank a full unit under a rider.
        p = pose(f)[0]
        held = int(f["KEYS"][0]) & JUMP
        clip = int(f["KEYS"][8]) >> 16
        uid = jump.uid
        if uid == "net":
            return self.traverse(t, f, jump, p, clip, held)
        static = uid in ("post", "shore")
        deck = lower_center(f, uid)
        if jump.stage == "jump":
            if deck:
                jump.aim = deck
            gap = math.dist(p[:2], jump.aim[:2])
            narrow = self.beam and static
            landed = (deck and jump.applied and t-jump.applied > (30 if narrow else 45)
                      and clip in route.GROUND and (static or route.riders(f, uid) == 1)
                      and (not self.net or not static or int(f["KEYS"][8]))
                      and gap < (.85 if narrow else 1.65) and abs(p[2]-deck[2]) < (.4 if narrow else .85))
            jump.settled = jump.settled+1 if landed else 0
            if jump.settled < 2:
                direction = steer(p, jump.aim) if gap > (.5 if narrow else .8) else 0
                early = self.beam and uid != 28
                key = jump.jump(t, p, held, direction, not early)
                # Deploy while still rising. At age 27 the archived glide
                # kept gaining height; at age 38 descent could already be
                # at terminal speed ten ticks later. Require a real release.
                if (early and jump.applied and jump.released and 27 <= t-jump.applied < 45
                        and p[2] > jump.events[-1][3][2]+2):
                    key |= JUMP
                return key
            jump.enter("ride", t, p)
        if self.net and uid == 29:
            return self.depart(t, f, jump, p, deck, clip)
        if static:
            if self.beam:
                if uid == "post":
                    if held or clip not in route.GROUND:
                        return 0
                    jump.uid, jump.aim = "shore", route.FOOTING["shore"]
                    jump.enter("jump", t, p)
                    return jump.jump(t, p, held, steer(p, jump.aim), False)
                self.course.leg, self.course.best = 11, math.inf
                return steer(p, route.LANE[11])
            self.course.leg, self.course.best = 11, math.inf
            return steer(p, (-13585, 4843)) | JUMP
        if not deck or route.riders(f, uid) != 1 or held:
            return 0
        if uid == 29 and math.dist(deck[:2], DOCK_END) > (.85 if self.beam else 2.5):
            return 0
        target = {28: 56, 56: 29, 29: "post"}[uid]
        aim = lower_center(f, target)
        if not aim or target != "post" and route.riders(f, target) != 0:
            return 0
        if self.beam:
            if uid == 28 and not self.clear_run(t, f):
                return 0
            if target == 29 and math.dist(aim, route.LOWER[29]) > 1:
                return 0
        direction = steer(p, aim)
        # Short run on the two small barrels. Never launch off an XY
        # approach or against a stale target after a WORLD omission.
        gaps = RUN_GAP if self.beam else {28: 14, 56: 11.4, 29: 8.5}
        if clip in (12, 159) or math.dist(p[:2], aim[:2]) > gaps[uid]:
            return direction if math.dist(p[:2], deck[:2]) < (2.6 if self.beam else 1.85) else 0
        if clip not in route.GROUND:
            return 0
        jump.uid, jump.aim = target, aim
        jump.enter("jump", t, p)
        return jump.jump(t, p, held, direction, True)

    def cross(self, t, f):
        # Two short supported jumps via #56 instead of running the entire
        # 26-unit gap. Park on the network barrel until its far waypoint.
        p = pose(f)[0]
        clip = int(f["KEYS"][8]) >> 16
        if self.deck is None:
            self.deck = 28
        if self.deck == "post":
            if math.dist(p[:2], POST) < 1.3 and abs(p[2]-13326.1) < .6 and clip in route.GROUND:
                self.deck = None
                self.course.leg = 11
                self.course.best = math.inf
                return steer(p, (-13585, 4843)) | JUMP
            return steer(p, POST) if math.dist(p[:2], POST) > .5 else 0
        if route.riders(f, self.deck) == 1 and clip in route.GROUND:
            if self.deck == 29 and math.dist(p[:2], DOCK_END) > 2.5:
                return 0
            self.deck = {28: 56, 56: 29, 29: "post"}[self.deck]
            self.launched = t
            return steer(p, POST if self.deck == "post" else self.deck_xy(f)) | JUMP
        target = self.deck_xy(f)
        key = steer(p, target) if math.dist(p[:2], target) > .55 else 0
        if self.launched and (t-self.launched < 15 or 36 <= t-self.launched < 48 and p[2] > 13323):
            key |= JUMP
        return key

    def deck_xy(self, frame):
        item = next((v for v in frame["WORLD"][4:] if v.startswith(f"{self.deck},")), None)
        if item:
            return tuple(map(float, item.split(",")[6:8]))
        return {28: (-13664.65, 4892.84), 56: (-13668.91, 4877.85), 29: (-13664, 4866.38)}[self.deck]

    def flight(self, t, f):
        # North of #62 is a long gap. Use the fixed barrel and flame,
        # not a granted grapple. A module tag is only a steering cue.
        p = pose(f)[0]
        barrel, owner = item(f["WORLD"], BARREL)
        flame, _ = item(f["WORLD"], FLAME)
        if owner == 1:
            self.held = self.held or t
            clip = int(f["KEYS"][8]) >> 16
            if self.net:
                # Cask's takeoff already uses 96. Do not turn back toward
                # the flame during the lead-in to looping clip 92.
                if clip in (96, 92):
                    self.powered = self.powered or t
                    self.flying = True
            else:
                self.flying |= clip == 92 or p[1] > 4872
        if self.flying:
            if self.guided:
                return self.guide(t, f, p, owner)
            if self.net:
                return self.pipe(t, f, p, owner)
            if p[1] < 4942 and owner == 1:
                return 0
            self.course.leg = 14
            self.course.best = math.inf
            return steer(p, route.LANE[14]) | JUMP
        if owner != 1:
            if self.net:
                self.held = self.near = None
                if not barrel or owner not in (0, 8):
                    return 0
                # #71 sits just outside the east edge of the walk.
                # Approach from the inside; don't chase it over the edge.
                return steer(p, (-13578.8, barrel[1])) if math.dist(p[:2], barrel[:2]) > 1.8 else 0
            return steer(p, barrel) if barrel and math.dist(p[:2], barrel[:2]) > 2 else 0
        if t-self.held < 33 or not flame:
            return 0
        if not self.near and math.dist(barrel, flame) < 1.3:
            self.near = t
        return 0 if self.near and t-self.near < 21 else steer(p, flame)

    def guide(self, t, f, p, owner):
        x, y, z = p
        held = int(f["KEYS"][0])
        if self.detach:
            if held & JUMP:
                self.ejected = self.ejected or t
            if not self.ejected:
                return JUMP if owner == 1 and t-self.detach < 12 else 0
            # Require a release and a new pose inside the tube. A missing
            # WORLD row alone does not demonstrate a dismount.
            if owner == 1:
                return 0
            if not self.free:
                if (int(f["KEYS"][8]) >> 16 in (0, 92, 96, 127) or held & JUMP
                        or not (4956 < y < 4984 and abs(x-PIPE[0]) < 3.8 and z > 13337)):
                    return 0
                self.free = t
            return self.shaft(t, f, p)

        prior = self.vector
        self.vector = (t, p) if owner == 1 else None
        if not self.vector or not prior or prior[0] != t-3:
            return 0
        dx, dy, dz = (a-b for a, b in zip(p, prior[1]))
        if not .85 < math.dist(p, prior[1]) < 1.15 or dy <= 0:
            return 0
        # Fix I20 rotates the flight vector, it does not walk on HEADING.
        # At takeoff RIGHT turned east and DOWN raised pitch. Compensate
        # for the echoed turn still in flight; level out before the rim.
        if (4956.5 <= y < 4966 and abs(x-PIPE[0]) < 2 and 13339 < z < 13343.5
                and not held & JUMP and int(f["KEYS"][8]) >> 16 == 92):
            self.detach = t
            return JUMP
        lead = 3 if held & 3 and held & 12 else 4
        forward = max(11, 4946-y)
        # PIPE1's shallow climb intersected the yellow line (#151/144/153).
        # Climb to its east, then resume the same long, level final.
        climbing = self.assist and y < 4883
        heading = math.atan2(PIPE[0]-x, forward)
        # Begin the return turn ~5 units before #151; yaw takes time
        # to reverse and the carried barrel continues moving east.
        if climbing and y < 4876 and x < -13576:
            heading = math.radians(18)
        yaw = math.degrees(heading-math.atan2(dx, dy))
        rise = 4898-y if climbing else forward
        pitch = math.degrees(math.atan2(PIPE[2]+2-z, rise)-math.atan2(dz, math.hypot(dx, dy)))
        yaw -= lead*(bool(held & RIGHT)-bool(held & LEFT))
        pitch -= .7*lead*(bool(held & DOWN)-bool(held & UP))
        return ((RIGHT if yaw > 2 else LEFT if yaw < -2 else 0)
                | (DOWN if pitch > 1.5 else UP if pitch < -1.5 else 0))

    def pipe(self, t, f, p, owner):
        # LANE[14] lies below and east of the actual tube. Aim at its
        # mouth, then centre over the hole; the selector is 12 units down.
        x, y, z = p
        if y < 4942:
            return 0
        if y < 4955.4 or abs(x-PIPE[0]) > 4 or (z < 13337 and y < 4972):
            direction = steer(p, PIPE)
            return direction | JUMP if owner == 1 else direction
        return self.shaft(t, f, p)

    def shaft(self, t, f, p):
        x, y, _ = p
        if not route.switches(f).get(128):
            return 0
        target = route.SWITCH[128]
        if self.guided:
            center, _ = item(f["WORLD"], ["128", "Gen_XAP", "DS1_Change_Map"])
            if not center or math.dist(center, target) > .15:
                return 0
        if self.course.target is None:
            self.course.target = 128
            self.course.attempts.append((t, 128))
        if math.dist(p[:2], target[:2]) < .65:
            return 0
        if y < 4972 and abs(x-target[0]) > .8:
            return DOWN | (LEFT if x < target[0] else RIGHT)
        return steer(p, target)

    def unboard(self, t, f):
        # The $02$00 arrival is ~30 units above support. A rider cannot
        # be placed there. Jump straight up from #22 as P1 reaches the
        # shaft lip; don't run P2 off the deck or toggle a second press.
        if self.lift:
            return JUMP if t-self.lift < 18 and hp(f)[:4] == (12,)*4 else 0
        p, q, *_ = pose(f)
        deck, _ = item(f["WORLD"], ["22", "tonneau_vase", "OLD_tonneau_res"])
        gate, _ = item(f["WORLD"], ["128", "Gen_XAP", "DS1_Change_Map"])
        prior = self.rider
        self.rider = None
        if (self.course.target != 128 or not gate or math.dist(gate, route.SWITCH[128]) > .15
                or not deck or route.riders(f, 22) != 2 or not route.on_deck(q, deck)
                or math.dist(q[:2], deck[:2]) > 1.4 or int(f["KEYS"][1])
                or int(f["KEYS"][9]) >> 16 not in (*route.GROUND, 70)
                or hp(f)[:4] != (12,)*4 or int(f["LIFE"][0])):
            return 0
        self.rider = t, q, p[1]
        if (prior and t == prior[0]+3 and math.dist(prior[1], q) < .2
                and 0 < p[1]-prior[2] < .9 and 4971.1 <= p[1] < 4974.5
                and abs(p[0]-gate[0]) < 1.6 and 13337 < p[2] < 13339):
            self.lift = t
            return JUMP
        return 0

    def step(self, t, f):
        mask = int(f["LIFE"][0])
        if self.previous == 15 and not mask:
            self.restart = t
        self.previous = mask
        if mask == 15 or f["SCENE"] != ["0"] or f["EGATE"] != ["0"]:
            return IDLE
        if self.restart:
            age = t-self.restart
            return tuple(LEFT if 360+45*i <= age < 378+45*i else 0 for i in range(4))
        xyz = pose(f)
        if (not self.link and (not self.guided or self.course.target == 128)
                and all(math.dist(p, route.LINK[128]) < .1 for p in xyz)):
            self.link = t
        if not self.link:
            return self.approach(t, f) if t % 3 == 0 else IDLE
        if self.guided:
            waiting = self.collect(t, f, xyz)
            if waiting is not None:
                return waiting
        elif not self.contact and int(f["CELLS"][30]) == 6:
            self.contact = t
        if self.contact and not self.capture and math.dist(xyz[1], MARKER) < 1:
            self.capture = t
        if self.net and self.capture and not self.drop and hp(f)[0] == 7:
            self.drop = t
        buttons = []
        for i, p in enumerate(xyz):
            if mask & (1 << i) or hp(f)[i] < 12:
                buttons.append(0)
            elif not i:
                # Glide off the high $02$00 arrival over the west drop.
                # Only the native distance test can grant #163.
                if self.contact:
                    # Preserve the slow descent through the pickup while
                    # P2 approaches #136. Toggle out once, after overlap.
                    if (self.net and self.capture and int(f["KEYS"][8]) >> 16 in (21, 22)
                            and not int(f["KEYS"][0]) & JUMP and self.release is None and not t % 3):
                        self.release = t
                        buttons.append(JUMP)
                        continue
                    buttons.append(0)
                    continue
                if int(f["KEYS"][8]) >> 16 in (21, 22):
                    self.glide = True
                key = steer(p, POWER) if math.dist(p[:2], POWER[:2]) > .6 else 0
                if not self.glide and p[2] < 13342 and (t-self.link) % 42 < 12:
                    key |= JUMP
                elif not self.net and self.glide and p[2] < POWER[2]+2.5 and (t-self.link) % 42 < 9:
                    key |= JUMP
                buttons.append(key)
            elif not self.contact:
                # Keep #136 unused until after the gain. #73 is south of here.
                buttons.append(steer(p, PARK) if math.dist(p[:2], PARK) > .35 else 0)
            elif (not self.capture or t < self.capture+45+42*(i-1)
                  or self.net and (not self.drop or t < self.drop+42*(i-1))):
                buttons.append(steer(p, MARKER) if i == 1 and math.dist(p[:2], MARKER[:2]) > .45 else 0)
            else:
                if not self.legs[i] and math.dist(p[:2], LIP) < 1.5:
                    self.legs[i] = 1
                    self.jump[i] = t
                key = steer(p, PIT if self.legs[i] else LIP)
                buttons.append(key | (JUMP if self.jump[i] and t-self.jump[i] < 18 else 0))
        return tuple(buttons)

    def collect(self, t, f, xyz):
        """Control cues only. Native contact, save and support still need receipts."""
        if self.drop:
            return None  # existing staggered runs
        p, second, *_ = xyz
        bits = int(f["CELLS"][30])
        if self.capture and hp(f)[:4] == (7, 12, 12, 12) and bits == 2:
            self.drop = t
            return None
        if int(f["LIFE"][0]) or hp(f)[:4] != (12,)*4:
            return IDLE
        clip = int(f["KEYS"][8]) >> 16
        held = int(f["KEYS"][0]) & JUMP
        if not self.contact:
            # All four arrive directly above #136. Move the guests clear
            # while falling; keep them on the same side of the marker.
            # At .12 units/tick the pending commands and coast carry a
            # falling guest another ~1.2 units. PIPE1 chased a .4 circle
            # indefinitely. Brake early on the supported side of #136.
            stop, radius = (BRAKE, BRAKE) if self.coast else (.4, .75)
            if all(math.dist(q[:2], STAND) < radius and abs(q[2]-MARKER[2]) < .15
                   and (not self.coast or not int(f["KEYS"][i]))
                   for i, q in enumerate(xyz[1:], 1)):
                self.parked = self.parked or t
            else:
                self.parked = None
            # Never react to an old 6 or to proximity alone. The receipt
            # audit separately binds this cue to the native P1 operation.
            center, _ = item(f["WORLD"], PICKUP, live_only=not bits)
            if self.coast and center:
                # Require the fixed live -> retired row as well as the
                # pair. The native POWER_CONTACT is checked offline.
                actors = [v.split(",") for v in f["WORLD"][4:] if v.startswith("163,")]
                if len(actors) != 1 or len(actors[0]) != 9 or int(actors[0][3]) & 0x17 != (3 if bits else 6):
                    center = None
            near = center and math.dist(center, POWER) < 1 and math.dist(p, center) < 2
            if bits == 6 and self.armed == t-1 and near and self.parked and t-self.parked >= 12:
                self.contact = t
            elif bits:
                return IDLE
            else:
                self.armed = t if center and math.dist(center, POWER) < 1 else None
                key = steer(p, POWER) if math.dist(p[:2], POWER[:2]) > .6 else 0
                if clip in (21, 22):
                    self.glide = True
                # Deploy on the fall itself. Never toggle out during the
                # descent through #163, even if a blend hides the clip.
                # The neutral arrival fell 26 units in 92 ticks. Deploy
                # near the top while descent is slow, before crossing west.
                ceiling = 13346.7 if self.assist else 13344
                if not self.glide and not t % 3 and clip in (6, 8, 81) and p[2] < ceiling:
                    if not held and (not self.deploy or t-self.deploy >= 30):
                        self.deploy = t
                    if self.deploy and t-self.deploy < 12:
                        key |= JUMP
                return (key, *(steer(q, STAND) if math.dist(q[:2], STAND) > stop else 0 for q in xyz[1:]))
        if bits != 6:
            return IDLE
        # Give P2 a traversed approach from outside the 1.5 overlap.
        # Allow a stationary support window before releasing the glide.
        if not self.capture:
            if math.dist(second, MARKER) >= 1:
                return 0, steer(second, MARKER), 0, 0
            self.capture = t
        if math.dist(second, MARKER) >= 1.5 or abs(second[2]-MARKER[2]) > .15:
            self.overlap = None
            return 0, steer(second, MARKER), 0, 0
        self.overlap = self.overlap or t
        if self.coast:
            # The uninterrupted glide already reaches I15 -> I22 on
            # 0x80424. Leave the full descent for P2's supported return.
            return IDLE
        if t-self.overlap >= 15 and not t % 3 and clip in (21, 22) and not held and not self.release:
            self.release = t
            return JUMP, 0, 0, 0
        return IDLE


def record(*, pipe_rider=False):
    # GLIDE1 keeps PIPE1's #22 passenger through the real request.
    # The original PIPE1 is still selected by its archived header.
    profile = GLIDE1 if pipe_rider else PROFILE
    if pipe_rider and getattr(progress, "_CHARGE_TAG", None) == b"CHG1":
        profile = RESERVE
    require(hasattr(host, "recovery") and wipe.BANK_PROFILE == "BANK2", "Need staged P108/T95 host")
    profiles()
    exe = host.ROOT/"patched/build/Release/Rayman2.exe"
    digest = sha256(exe.read_bytes()).hexdigest()
    survey.EVIDENCE.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-charge-", dir=survey.EVIDENCE))
    print("Evidence", folder, flush=True)
    (folder/"DIAGNOSTIC-START.txt").write_text(f"{MAP} charge {digest} {profile}\n")
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    clean["OSO_INPUT_AUDIT"] = str(folder)
    # Scope the existing four-socket recorder to this single standalone QA run.
    # Observe the real supervisor reads and both launch environments unchanged.
    with patch.dict(os.environ, clean, clear=True), host.campaign_writer(folder/"campaign.json"), \
            patch.multiple(wipe, MAP=MAP, WATCH=WATCH, Pilot=partial(Pilot, profile=profile), budget=lambda mode: TICKS,
                           CHANNELS=CHANNELS+("PLATFORM",),
                           SUBSCRIBE=wipe.SUBSCRIBE+b"PLATFORMS\nRIDERS\n"), \
            wipe.observe(folder):
        launch = host.engine_trace

        def watch(env, *args):
            trace = launch(env, *args)
            env["OSO_MEGASHOOT_LOG"] = str(trace.with_suffix(".power.log"))
            if env.get("OSO_WIPE_DELTA"):
                shutil.copyfile(folder/"game.log", folder/"proof/game.log")
                for suffix in (".bak", ".earned"):
                    for backup in folder.glob("campaign.json.*.osc"+suffix):
                        shutil.copyfile(backup, folder/"proof"/backup.name)
            return trace

        with patch.object(host, "engine_trace", watch):
            asyncio.run(asyncio.wait_for(wipe.session(folder, "charge"), 120+TICKS/15))
    require(sha256(exe.read_bytes()).hexdigest() == digest, "Changed host")
    try:
        result = audit(folder)
    except Exception as error:
        # A miss may have no ticket or even a second process. Keep a useful
        # route measurement without manufacturing a partial recovery result.
        report = dict(verified=False, campaign_credit=False, audit_error=str(error))
        try:
            report.update(diagnose(folder))
        except Exception as problem:
            report["diagnostic_error"] = str(problem)
        (folder/"attempt.json").write_text(json.dumps(report, indent=2, allow_nan=False))
        raise
    (folder/"result.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    return result


def decode(row, state, level, boundary):
    """Validate the complete pair, then independently read exact World and health spans."""
    fields = row.decode("ascii").split()
    require(fields[:2] == ["CP2", level] and row == (" ".join(fields)+"\n").encode()
            and state[:4] == b"OSC8" and checkpoints.validate(row, state, level, boundary)
            and struct.unpack_from("<IIIiI", state, 36) == (int(fields[2]), 0, 0, -1, 0)
            and not any(state[-64:-60]), "Expected itemless CP2/OSC8")
    checksum = survey.checksum(state[:-4])
    block = survey.health(state[-60:-4])
    require(checksum == int.from_bytes(state[-4:], "little")
            and block.presence == block.continuation == 15
            and all(r == (seat, 12, 30, 110, 12) for seat, r in enumerate(block.rows, 1)),
            "Bad FNV or initial health")
    cursor, counts = 56, []
    for width in (12, 16, 24, 28):
        count, = struct.unpack_from("<I", state, cursor)
        counts.append(count)
        start = cursor+4
        cursor = start+count*width
    require(cursor == len(state)-64, "Wrong script extent")
    expected = {(field, 0): kind for field, kind in survey.FIELDS.items()}
    expected.update({(42, k): 21 for k in range(1, 46)})
    values = {}
    for uid, family, model, field, size, kind, flags, mem, cell, raw in survey.SCRIPT.iter_unpack(state[start:cursor]):
        if uid != 3:
            continue
        require((family, model, flags, mem) == (2, 2, 0x5084, 1)
                and expected.pop((field, cell), None) == kind and size == (4 if kind in (5, 21) else 1)
                and not any(raw[size:]), "Unexpected World registration")
        values[field, cell] = int.from_bytes(raw, "little")
    require(not expected, "Incomplete World")
    world = tuple(values[k, 0] for k in survey.FIELDS)+tuple(values[42, k] for k in range(1, 46))
    positions = tuple(tuple(map(float, fields[i:i+3])) for i in range(3, 15, 3))
    return wipe.Anchor(int(fields[2]), sha256(row+state).digest(), positions, block, world, checksum), counts


def selected(folder, boundary, *, reserve=False):
    proof = folder/"proof"
    row, state = ((proof/name).read_bytes() for name in wipe.PAIR)
    anchor, counts = decode(row, state, MAP, boundary-1)
    require(anchor.world == inventory(6), "No charged primary")
    raw = (folder/"campaign.json").read_bytes()
    meta = json.loads(raw, object_pairs_hook=survey.unique)
    signature = meta.pop("sha256")
    identity = meta["campaign_id"], meta["revision"]
    require(re.fullmatch("[0-9a-f]{32}", identity[0]) and type(identity[1]) is int and identity[1] == 1
            and meta["level"] == MAP and meta["visited"] == [MAP] and meta["version"] == 1
            and meta["previous"] is meta["entry"] is None and not meta.get("entry_sha256")
            and signature == sha256(json.dumps(meta, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
            and (proof/"campaign.json").read_bytes() == raw
            and (folder/"campaign.json.recovery").read_bytes() == survey.sealed(folder/"campaign.json", raw),
            "Not a single fresh campaign")
    slot = "campaign.json."+sha256(repr(identity).encode()+raw).hexdigest()[:20]+".osc"
    backup = (proof/(slot+".bak")).read_bytes()
    prior, payload = backup[32:].split(b"\n", 1)
    previous, prior_counts = decode(prior+b"\n", payload, MAP, anchor.key-1)
    require(backup[:32] == previous.digest and previous.world == EMPTY and previous.block == anchor.block,
            "Foreign or already charged backup")
    primary = anchor.digest+row+state
    names = {slot, slot+".bak"}
    if reserve:
        # P172 seals the complete charge-changing primary under its
        # visit-specific filename. It cannot replace either generation.
        names.add(slot+".earned")
    for root in (folder, proof):
        require({p.name for p in root.glob("campaign.json.*.osc*")} == names
                and (root/slot).read_bytes() == primary
                and (root/(slot+".bak")).read_bytes() == backup
                and (root/wipe.PAIR[0]).read_bytes() == row and (root/wipe.PAIR[1]).read_bytes() == state,
                "Changed primary, backup or staged pair")
        if reserve:
            path = root/(slot+".earned")
            require(path.read_bytes() == survey.sealed(path, b"CHG1"+primary),
                    "Wrong charge reserve or visit")
    require((proof/"restore.txt").read_bytes() == row, "Not restoring the primary")
    log = list(rows(folder/"checkpoint.log"))
    states = list(rows(folder/"checkpoint-state.log"))
    require(len(log) >= 3 and len(states) == 2*len(log) and log[-3][1:-1] == prior.decode().split()
            and log[-2:] == [["CAPTURE", *row.decode().split(), "OVERLAP"],
                             ["RESTORE", *row.decode().split(), "WIPE"]], "Wrong checkpoint selection")
    keys = []
    for i, event in enumerate(log):
        key = int(event[3])
        restoring = i == len(log)-1
        header, detail = states[2*i:2*i+2]
        require(event[:3] == ["RESTORE" if restoring else "CAPTURE", "CP2", MAP]
                and len(event) == 17 and event[-1] == ("WIPE" if restoring else "OVERLAP")
                and header == [event[0], MAP, str(key), "0", "0", "0", "-1"]
                and detail[:4] == ["APPLIED" if restoring else "SAVED", MAP, str(key), "OSC8"]
                and len(detail) == 9, "Unexpected capture or fallback")
        if not restoring:
            keys.append(key)
        for generation, sizes in ((anchor, counts), (previous, prior_counts)):
            if key == generation.key:
                require(detail[4:] == [*map(str, sizes), f"{generation.checksum:08x}"], "Wrong generation readback")
    require(keys == sorted(set(keys)) and keys[-2:] == [previous.key, anchor.key], "Ambiguous generation")
    return anchor, keys


def loss_field(level, bits, steps):
    """Bytes 90..95. M62's 962→963 swap is ONE loss, not two bit writes."""
    expected = {MAP: (6, STEPS), "Mine_10": (0, ())}
    require(expected.get(level) == (bits, steps), "Wrong charge origin or operation chain")
    return struct.pack("<BB4s", bits, len(steps), bytes(steps))


def tickets(proof, traces, level, anchor, boundary, deaths, steps):
    """Rebuild both 132-byte envelopes, including all unused bytes. No net.wipe decoder."""
    events = [json.loads(line) for line in (proof/"events.jsonl").read_text().splitlines()]
    require(len(events) == 9 and events[1:4] == [["wipe.txt"], ["wipe-evidence.bin"], ["presence.txt"]]
            and events[5:8] == [["wipe-applied.bin"], ["restore-result.txt"], ["restore-result.txt"]]
            and events[8] == ["finish", True] and events[8][1] is True, "Supervisor order")
    old, new = events[0], events[4]
    epoch = anchor.block.epoch
    require(len(old) == len(new) == 6 and old[:4] == ["engine", traces[0].name, str(epoch), "0"]
            and old[5] is None and new[:4] == ["engine", traces[1].name, str(epoch), str(boundary)]
            and old[4] != new[4] and all(re.fullmatch("[0-9a-f]{32}", r[4]) for r in (old, new))
            and (proof/"wipe.txt").read_bytes() in (f"{boundary}\n".encode(), f"{boundary}\r\n".encode())
            and (proof/"presence.txt").read_bytes() == b"15 1 2 3 4\n"
            and (proof/"restore-result.txt").read_bytes() == b"OK\n", "Wrong launch, roster or primary OK")
    bits = anchor.world[37] & 6
    require(anchor.world == inventory(bits) and len(deaths) == 4, "Wrong safe World or party")
    common = struct.pack("<Q16sII4s32sBB", epoch, level.encode(), anchor.key, boundary, b"OSC8",
                         anchor.digest, 15, 0)+loss_field(level, bits, steps)
    for seat, values in enumerate(deaths, 1):
        h, cap, limit, baseline = values
        require((h, cap, limit, baseline) == (7, 30, 110, 12), "Unexpected RAW")
        common += struct.pack("<I4B", seat, *values)
    for tag, launch, name in ((b"OWE1", old, "wipe-evidence.bin"), (b"OWD1", new, "wipe-applied.bin")):
        body = tag+bytes.fromhex(launch[4])+common
        expected = body+survey.checksum(body).to_bytes(4, "little")
        require(len(expected) == 132 and (proof/name).read_bytes() == expected, "Wrong "+name)
        if tag == b"OWD1":
            require(new[5] == expected.hex(), "Delta differs from child echo")


def contact(trace, frames, key):
    """Only #163's native reaction can identify the source of the pair."""
    path = trace.with_suffix(".power.log")
    require(list(trace.parent.glob("*.power.log")) == [path], "Missing or multiple power journals")
    match = re.fullmatch(rb"POWER_CONTACT Morb_10 ([1-9]\d{0,9}) 163 1 ([1-9]\d{0,9}) 0 6\n",
                         path.read_bytes())
    require(match and int(match[2]) < 2**32, "Expected one fresh P1 POWER_CONTACT")
    t = int(match[1])
    require(1 < t < key and int(frames[t-1]["CELLS"][30]) == 0 and int(frames[t]["CELLS"][30]) == 6,
            "Gain not before charged checkpoint or not on contact step")
    for k, flags in ((t-1, 6), (t, 3)):
        actor, = [v.split(",") for v in frames[k]["WORLD"][4:] if v.startswith("163,")]
        center = tuple(map(float, actor[6:9]))
        require(len(actor) == 9 and actor[1:3] == ["megashoot", "ARG_MegaShoot"]
                and int(actor[3]) & 0x17 == flags
                and math.dist(center, POWER) < 1 and hp(frames[k])[:4] == (12,)*4
                and all(math.dist(p, center) > 2 for p in pose(frames[k])[1:]),
                "Missing active-to-retired MegaShoot or ambiguous collector")
    require(math.dist(pose(frames[t])[0], center) < 2, "Unbound P1 contact")
    return t


def markers(folder, frames, life, keys, link, gain):
    captures = list(rows(folder/"checkpoint.log"))[:-1]
    notices = [r for r in life if r[0] == "MARKER_SAVE"]
    require([int(r[2]) for r in notices] == keys and len(captures) == len(keys)
            and keys[-2] < link < gain < keys[-1], "Wrong marker or gain order")
    ids = []
    world, = folder.glob("*.world.log")
    for r, event, t in zip(notices, captures, keys):
        uid, seat = map(int, r[3:5])
        ids.append(uid)
        require(len(r) == 13 and r[1] == MAP and uid in MARKERS and seat in SEATS
                and r[5:7] == ["15", "0"] and int(event[3]) == t, "Unexpected marker receipt")
        observed, = [v.split(",") for v in frames[t]["WORLD"][4:] if v.startswith(f"{uid},")]
        point, prior = tuple(map(float, r[7:10])), tuple(map(float, r[10:]))
        players = pose(frames[t])
        saved = tuple(tuple(map(float, event[j:j+3])) for j in range(4, 16, 3))
        require(observed[1:3] == ["GenCheckpoint", "CHR_CheckP"] and int(observed[3]) & 0x15 == 4
                and math.dist(point, MARKERS[uid]) < .01
                and math.dist(point, tuple(map(float, observed[6:9]))) < .08
                and math.dist(point, players[seat-1]) <= 1.50001 and saved[seat-1] == players[seat-1]
                and all(q == prior or q == p and math.dist(p, point) <= 1.50001
                        for p, q in zip(players, saved))
                and marker_receipt.traversed(marker_receipt.frames(world, t-89, t), t, seat, prior, False),
                "No supported overlap for CP2")
        if uid == 136:
            require(seat == 2 and saved == (prior, players[1], prior, prior)
                    and any(pose(frames[k])[1] == prior for k in range(t-89, t-2)),
                    "Missing charged P2 support or fallback positions")
    require(ids[0] == 135 and ids[-1] == 136 and ids == [u for u in MARKERS if u in ids],
            "Wrong route markers")
    return ids


def impacts(frames, key, boundary):
    """Infer hits from HP alone, never from CELLS or the envelope."""
    hits, dead = {}, {}
    for t in range(key+1, boundary+1):
        f = frames[t]
        for i, (a, b) in enumerate(zip(hp(frames[t-1])[:4], hp(f)[:4])):
            if a == b:
                continue
            seat = i+1
            if (a, b) == (12, 7) and seat not in hits:
                hits[seat] = t
            else:
                require((a, b) == (7, 0) and t == hits.get(seat, -104)+104 and seat not in dead,
                        f"Unexpected HP transition P{seat} at {t}")
                dead[seat] = t
        mask = sum(1 << (s-1) for s in dead)
        clocks = [max(0, 10-(t-dead[s])//60) if mask != 15 and s in dead else 0 for s in SEATS]
        require(list(map(int, f["LIFE"])) == [mask, *clocks], f"Wrong death or spectator timer at {t}")
    require(set(hits) == set(dead) == set(SEATS) and max(dead.values()) == boundary-89,
            "Incomplete party wipe")
    return hits, dead


def capture_cells(trace, level, expected):
    """Bind the live survey preceding each fixed EXIT to its actual CP key."""
    phase = None
    cells, seen = [], []
    for r in rows(trace.with_suffix(".survey.log")):
        if r[0] == "SURVEY":
            require(len(r) == 3 and r[1] == level and r[2] in ("ENTRY", "CAPTURE"), "Foreign survey")
            phase, cells = r[2], []
        elif r[0] == "CELL":
            cells.append(tuple(map(int, r[1:])))
        elif r[:2] == ["OHP1", "EXIT"] and r[4] == "0":
            key = int(r[3])
            require(phase == "CAPTURE" and key in expected and r[2] == level
                    and cells == list(enumerate(expected[key][7:])), "Wrong native capture cells")
            seen.append(key)
            phase = None
    require(seen == list(expected), "Missing or duplicate native capture survey")


def charge_path(frames, gain, key, hits):
    """One completed M62 operation per nonempty positive hit, then a no-op."""
    require(list(hits) == list(SEATS) and 1 < gain < key < hits[1] < hits[2] < hits[3] < hits[4] <= len(frames),
            "Missing ordered, separated impacts")
    changes = {gain: 6, hits[1]: 2, hits[2]: 4, hits[3]: 0}
    bits, steps = 0, []
    for t, f in frames.items():
        if t in changes:
            bits = changes[t]
            if t > key:
                steps.append(int(f["CELLS"][30]))
        require(tuple(map(int, f["FLAGS"]+f["CELLS"])) == inventory(bits),
                f"Unexplained World or charge at {t}")
    require(tuple(steps) == STEPS, "Wrong loss order")
    return tuple(steps)


def native(trace, frames, link, gain, hit, death, boundary):
    clock = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(len(clock) == boundary and all(r == ["LEVEL", str(t), str(t), MAP]
            for t, r in enumerate(clock, 1)), "Broken visit clock")
    events = list(rows(trace))
    require([r for r in events if r[0] != "EDGE"] == [["VISIT", "1", MAP],
            ["PLACED", str(link), "15", "15"], ["BOUNDARY", str(boundary), "WIPE", MAP, "0"]],
            "Unproven regroup or boundary")
    edges = [r for r in events if r[0] == "EDGE"]
    require(all(len(r) == 9 and r[2] == MAP and 1 <= int(r[1]) <= boundary for r in edges)
            and all(int(a[1]) <= int(b[1]) for a, b in zip(events, events[1:]))
            and [r for r in edges if int(r[3]) in route.SWITCH] ==
            [["EDGE", str(link), MAP, "128", "35", "51", "0", "1", "2"]]
            and math.dist(pose(frames[link-1])[0], route.SWITCH[128]) < 5.5
            and all(math.dist(p, route.SWITCH[128]) > 5 for p in pose(frames[link-1])[1:])
            and all(math.dist(p, route.LINK[128]) < .03 for p in pose(frames[link])),
            "Wrong $02$00 arrival")
    route.engine(trace.parent/"proof/game.log", range(1, boundary+1), link, 128, {})
    hazard = [(int(r[1]), r[7], r[8]) for r in edges
              if r[3:7] == ["1", "0", "0", "0"] and hit <= int(r[1]) <= death]
    require(hazard and hazard[-1] == (hit, "15", "22"), "P1 did not enter and stay in I22")
    branch, power, calls, ops, retries = [], [], [], {}, []
    prior = 0
    for level, stamp, actor, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        t = int(stamp)
        require(level == MAP and prior <= t <= boundary and t > 0, "Bad AI visit or step")
        prior = t
        if name.startswith("eProc_ChangeMap") or name == "MORB_REQUEST_SEAT":
            require(actor == "128" and rule == "4" and t >= link, "Foreign submap request")
            if t > link:
                retries.append((t, name, int(value)))
        if name == "MORB_RANGE_SEAT" and int(value):
            require(actor == "128" and t == link, "Foreign submap contact")
        if actor == "128" and t == link and (name in ("eFunc_DistanceToPerso", "MORB_RANGE_SEAT",
                "eCond_Lesser", "eProc_ChangeMyComport", "eProc_ChangeMap", "MORB_REQUEST_SEAT")
                or (rule, name) == ("4", "eCond_Equal")):
            branch.append((int(rule), name, int(value)))
        if actor == "163" and (name in (WRITE, KILL) or t == gain and name in (
                "eFunc_DistanceToPerso", "eCond_Lesser")):
            require(t == gain and rule == "1", "Off-step pickup operation")
            power.append((name, int(value)))
        if name == SUB or name.startswith("eProc_PlayerIsDead"):
            require((actor, rule, value) == ("1", "1", "-1"), "Unbound damage or death")
            calls.append((t, name))
        if actor == "1" and t in (hit, death) and rule == "1" and value == "-1" and (
                name in (SUB, COUNT, READ, WRITE) or name.startswith("eProc_PlayerIsDead")):
            ops.setdefault(t, []).append(name)
    require(len(retries) % 2 == 0 and all(retries[i:i+2] == [(retries[i][0], "eProc_ChangeMap", -1),
            (retries[i][0], "MORB_REQUEST_SEAT", 0)] for i in range(0, len(retries), 2)),
            "Unvetoed repeat request")
    require(branch == [(1, "eFunc_DistanceToPerso", -1), (1, "MORB_RANGE_SEAT", 1),
                       (1, "eCond_Lesser", 1), (1, "eProc_ChangeMyComport", -1),
                       (4, "eCond_Equal", 1), (4, "eProc_ChangeMap", -1), (4, "MORB_REQUEST_SEAT", 1)],
            "Unbound P1 selector or request")
    require(power == [("eFunc_DistanceToPerso", -1), ("eCond_Lesser", 1),
                      (WRITE, -1), (WRITE, -1), (KILL, -1)], "Missing native grant/retirement")
    opcode = {"eProc_PlayerIsDeadWithPlacement": "P92", "eProc_PlayerIsDead": "P79"}
    require(len(calls) == 2 and calls[0] == (hit, SUB) and calls[1][0] == death and calls[1][1] in opcode
            and ops[death] == [READ, calls[1][1]] and ops[hit].count(WRITE) == 1
            and ops[hit].index(SUB) < ops[hit].index(READ) < ops[hit].index(COUNT) < ops[hit].index(WRITE),
            "Missing P1 subtraction, M62 operation or delayed death call")
    return {death: opcode[calls[1][1]]}


def deaths(trace, life, frames, anchor, keys, link, gain, boundary, old):
    capture_cells(trace, MAP, {t: anchor.world if t == anchor.key else EMPTY for t in keys})
    records = wipe.samples(trace)
    leases = {seat: lease for _, _, seat, lease, _ in records[:5] if seat}
    require(set(leases) == set(SEATS) and len(set(leases.values())) == 4, "Missing native leases")
    expected = [("EXIT", t, seat, leases.get(seat, 0), (12, 30, 110, 12))
                for t in keys for seat in range(5)]
    require(records[:len(expected)] == expected, "Wrong OHP1 capture identity or health")
    samples = records[len(expected):]
    applied = wipe.headings(trace, frames, 0, leases)
    hits, dead = impacts(frames, anchor.key, boundary)
    steps = charge_path(frames, gain, anchor.key, hits)
    require(samples == [("DEATH_POSITIVE", dead[s], s, leases[s], (7, 30, 110, 12)) for s in SEATS]
            and [r for r in life if r[0] in ("DEATH", "RECOVER")] ==
            [["DEATH", str(dead[s]-1), str(1 << (s-1))] for s in SEATS]
            and any(r[:3] == ["LIFE", str(boundary-89), "15"] and r[-1] == "4" for r in life),
            "Unexpected native deaths, revival or wipe")
    for s in SEATS:
        start, hit = (link if s == 1 else anchor.key), hits[s]
        i = s-1
        positions = [pose(frames[t])[i] for t in range(start, hit+1)]
        x, y, z = positions[-1]
        require(len(positions) > 6 and -13624 < x < -13599 and 5029 < y < 5046 and abs(z-FLOOR) < .6
                and positions[-1][2] < positions[-6][2] and max(p[2] for p in positions) > 13320
                and all(math.dist(a, b) < 2 for a, b in zip(positions, positions[1:]))
                and len(applied[s].intersection(range(start, gain if s == 1 else hit))) >= 6
                and int(frames[hit]["KEYS"][8+i]) >> 16 == 143,
                f"Unproven controlled drop P{s}")
        if s != 1:
            require(any(int(frames[t]["KEYS"][i]) & JUMP and math.dist(pose(frames[t])[i][:2], LIP) < 2
                        for t in range(start, hit)), f"P{s} missing applied ledge jump")
    opcodes = native(trace, frames, link, gain, hits[1], dead[1], boundary)
    wipe.death_receipts(old, samples, life, frames, opcodes, set())
    return hits, dead, steps, tuple(r[-1] for r in samples)


def channel_rows(path, *, socket, frames, keys, boundary):
    """Validate Morb's optional PLATFORM channel and every earlier save in place.

    Feed T95 its original channels and the final SAVED, with no rewritten fields.
    """
    completed, in_frame = 0, False
    saves = []
    pending = None
    for r in rows(path, socket=socket):
        if r[0] == "LIFE":
            in_frame = True
        if r[0] == "SAVED":
            require(len(saves) < len(keys) and r == ["SAVED", str(keys[len(saves)]), MAP]
                    and keys[len(saves)] <= completed < boundary and not in_frame,
                    "Unmatched SAVED")
            saves.append(int(r[1]))
            if len(saves) < len(keys):
                continue
        if r[0] == "STATE":
            pending = frames[int(r[1])].get("PLATFORM")
        if r[0] == "PLATFORM":
            require(pending and r[1:] == [str(completed+1), *pending], "Unexpected PLATFORM")
            pending = None
            continue
        if r[0] == "WORLD":
            require(pending is None, "Missing PLATFORM")
            completed = int(r[1])
            in_frame = False
        yield r
    require(saves == keys, "Missing save notification")


def replay(folder, frames, keys, boundary, commands, *, observations=None):
    writes = {s: deque() for s in SEATS}
    relay = wipe.relay_inputs(folder, wipe.OWNERS, writes=writes)
    polls = wipe.mailboxes(folder, len(frames), complete=True, writes=writes)
    if observations is not None:
        received, commits = relay
        late = {}
        for t, frame in frames.items():
            for s in SEATS:
                seq = int(frame["SAMPLES"][2*s-1])
                if seq and s not in late:
                    source, key, _ = received[s][seq]
                    if t > source+wipe.INPUT_LIFETIME:
                        late[s] = dict(tick=t, seq=seq, source=source, key=key,
                                       commit=commits[s, seq][0], poll=polls.get((t, s)))
        observations["first_over_age"] = late

    def checked(path, *, socket):
        return channel_rows(path, socket=socket, frames=frames, keys=keys, boundary=boundary)

    with patch.multiple(wipe, MAP=MAP, CHANNELS=CHANNELS, rows=checked):
        for seat in SEATS:
            wipe.socket(folder, seat, frames, commands, polls, relay, keys[-1], boundary)


def controls(folder, frames, keys, boundary, profile):
    commands, pilot = {0: IDLE}, Pilot(profile=profile)
    for t, f in frames.items():
        health, mask = hp(f), int(f["LIFE"][0])
        require(f["OWNERS"] == wipe.OWNERS and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["EGATE"] == f["SCENE"] == ["0"] and "VEHICLE" not in f
                and f["CREDIT"] == ["0", "0", "-1"] and f["WORLD"][3] == "0"
                and health[4:] == (30,)*4
                and all(health[i] == 0 and f["KEYS"][i] == "0" and f["SAMPLES"][2*i:2*i+2] == ["0", "0"]
                        for i in range(4) if mask & (1 << i))
                and (mask == 15) == (boundary-89 <= t <= boundary)
                and (t > keys[-1] or f["LIFE"] == ["0"]*5 and health[:4] == (12,)*4),
                f"Host mismatch at {t}")
        buttons = pilot.step(t, f)
        if t % 3 == 0:
            commands[t] = buttons
    require(pilot.link and pilot.course.target == 128 and pilot.transfer
            and pilot.contact and pilot.capture and pilot.restart == boundary+1, "Incomplete control route")
    require(all(math.dist(p, (-13974.2, 4820.42, 13402.85)) < .1 for p in pose(frames[1]))
            and all(math.dist(a, b) < 3 for t in range(2, keys[-1]+1) if t != pilot.link
                    for a, b in zip(pose(frames[t-1]), pose(frames[t]))),
            "Unexplained spawn or approach discontinuity")
    replay(folder, frames, keys, boundary, commands)
    return pilot


def header(folder):
    level, mode, digest, *version = (folder/"DIAGNOSTIC-START.txt").read_text().split()
    require(level == MAP and mode == "charge" and " ".join(version) in PROFILES
            and re.fullmatch("[a-f0-9]{64}", digest)
            and not any((folder/name).exists() for name in (
                "DIAGNOSTIC-SYNTHETIC.txt", "checkpoint-state.entry", "checkpoint-state.exit",
                "restore.txt", "restore-result.txt", "restore-previous.txt", "wipe.txt",
                "wipe-evidence.bin", "wipe-applied.bin", "transition.txt", "failure.txt",
                "campaign-rules-error.txt")), "Not a complete fresh charge recording")
    return digest, " ".join(version)


def audit(folder):
    folder = Path(folder)
    digest, profile = header(folder)
    sna = profiles()
    if len(list(folder.glob("*.trace"))) == 1 and not (folder/"proof/wipe.txt").exists():
        miss = attempt(host_frames(folder))
        raise ValueError(f"Single visit, no party wipe/restart; first HP loss: {miss['first_loss']}; "
                         f"next approach milestone: {miss['next']}; use --diagnose for raw observations")
    old, new = wipe.health_logs(folder, digest, profile.split()[:1], False)
    boundary = int((folder/"proof/wipe.txt").read_bytes())
    anchor, keys = selected(folder, boundary, reserve=profile == RESERVE)
    frames = host_frames(folder)
    require(len(frames) == TICKS and 90 < keys[0] < anchor.key < boundary < TICKS
            and list(rows(folder/"maps.txt")) == [["1", MAP], [str(boundary+1), MAP]], "Wrong session clocks")
    first, second = sorted(folder.glob("*.trace"))
    gain = contact(first, frames, anchor.key)
    with patch.object(wipe, "MAP", MAP):
        pilot = controls(folder, frames, keys, boundary, profile)
        require(pilot.contact == gain, "Unrelated charge gain")
        life = wipe.life_log(first)
        wipe.clock(second, boundary, TICKS)
        wipe.life_log(second, restart=True)
        ids = markers(folder, frames, life, keys, pilot.link, gain)
        hits, dead, steps, raw = deaths(first, life, frames, anchor, keys, pilot.link, gain, boundary, old)
        tickets(folder/"proof", (first, second), MAP, anchor, boundary, raw, steps)
        # The safe pair stays charged. Only the expected live post-commit
        # survey changes; placement validates the original CP2 and new leases.
        effective = replace(anchor, world=inventory(steps[-1]))
        moves = wipe.placement(second, frames, effective, boundary, raw, receipts=new)
    return dict(diagnostic=True, campaign_credit=False, level=MAP, profile=profile, host_sha256=digest, sna=sna,
                link=pilot.link, power_actor=163, collector=1, contact=gain, markers=list(zip(ids, keys)),
                checkpoint=anchor.key, generation=anchor.digest.hex(), hits=hits, deaths=dead,
                raw=raw, charge=(anchor.world[37], *steps), wipe=boundary, restored=boundary+1,
                ticket_sha256=sha256((folder/"proof/wipe-applied.bin").read_bytes()).hexdigest(),
                moves=moves, shared_ticks=len(frames))


def onward(frames, boarded):
    """Localize the first missing observation after #29, not a proof of passage."""
    events = {}
    for t, f in frames.items():
        if t <= boarded:
            continue
        p = pose(f)[0]
        clip = int(f["KEYS"][8]) >> 16
        if "off" not in events:
            if route.riders(f, 29) == 0:
                events["off"] = t
            continue
        if clip in CLIMB and -13606 < p[0] < -13580 and 4826 < p[1] < 4844:
            events.setdefault("net", t)
        if (clip in route.GROUND and int(f["KEYS"][8]) and -13587.5 < p[0] < -13578
                and 4839 < p[1] < 4872 and 13324.3 < p[2] < 13326):
            events.setdefault("shore", t)
        if item(f["WORLD"], BARREL)[1] == 1:
            events.setdefault("carry", t)
            if clip in (96, 92):
                events.setdefault("powered", t)
        if math.dist(p, PIPE) < 5:
            events.setdefault("pipe", t)
    return events


def attempt(frames):
    """Unverified observations only. Missing riders are unknown, never R0."""
    health = route.changes((t, hp(f)[:4]) for t, f in frames.items())
    loss = next(((t, i, a, b) for (_, before), (t, after) in zip(health, health[1:])
                 for i, (a, b) in enumerate(zip(before, after), 1) if b < a), None)
    timeline = {}
    for uid in (22, 21, 20, 26, 27, 28, 56, 29):
        timeline[uid] = route.changes((t, route.riders(f, uid)) for t, f in frames.items())
    missing = next((uid for uid, events in timeline.items()
                    if not any(mask is not None and mask & 1 for _, mask in events)), None)
    closest = None
    if missing in route.LOWER:
        for t, f in frames.items():
            center = lower_center(f, missing)
            if center:
                p = pose(f)[0]
                distance = math.dist(p[:2], center[:2])
                if closest is None or distance < closest["xy"]:
                    closest = dict(tick=t, xy=distance, dz=p[2]-center[2])
    link = next((t for t, f in frames.items() if all(math.dist(p, route.LINK[128]) < .1
                                                     for p in pose(f))), None)
    words = route.changes((t, int(f["CELLS"][30])) for t, f in frames.items())
    after = {} if missing else onward(frames, next(t for t, mask in timeline[29] if (mask or 0) & 1))
    milestones = (("off", "P1 departure #29"), ("shore", "P1 shore"),
                  ("carry", "P1 carry #71"), ("powered", "P1 powered flight #71"),
                  ("pipe", "#128 pipe"))
    if missing:
        pending = f"P1 rider #{missing}"
    elif not link:
        pending = next((label for event, label in milestones if event not in after), "#128 regroup")
    else:
        pending = "#163 gain" if not any(w == 6 for _, w in words) else "charged checkpoint and wipe audit"
    return dict(verified=False, campaign_credit=False, ticks=len(frames),
                health=health, first_loss=loss, riders=timeline, next=pending, nearest_deck=closest,
                regroup=link, after_boarding=after,
                switch_active=route.changes((t, route.switches(f).get(128)) for t, f in frames.items()),
                closest_p1=min((math.dist(pose(f)[0], POWER), t) for t, f in frames.items()),
                closest_switch=min((math.dist(p, route.SWITCH[128]), t, i)
                                   for t, f in frames.items() for i, p in enumerate(pose(f), 1)),
                words=words,
                life=route.changes((t, int(f["LIFE"][0])) for t, f in frames.items()))


def diagnose(folder):
    """Re-read a miss, including the original pilot. Never substitute for audit()."""
    folder = Path(folder)
    digest, profile = header(folder)
    frames = host_frames(folder)
    info = attempt(frames)
    traces = sorted(folder.glob("*.trace"))
    info.update(profile=profile, host_sha256=digest, visits=len(traces),
                wipe_ticket=(folder/"proof/wipe.txt").is_file(),
                ohr1=[r for r in rows(folder/wipe.HEALTH_LOG)] if (folder/wipe.HEALTH_LOG).is_file() else [],
                snapshots=[name for name in (wipe.BEFORE_RESTART, wipe.AT_ACK) if (folder/name).is_file()])
    if not traces:
        return info
    trace = traces[0]
    events = list(rows(trace))
    info["switch_edges"] = [r for r in events if r[0] == "EDGE" and int(r[3]) in route.SWITCH]
    placed = [tuple(map(int, r[1:])) for r in events if r[0] == "PLACED"]
    info["placements"] = placed
    info["credit"] = route.changes((t, f["CREDIT"]) for t, f in frames.items())
    # On a same-level request Basic.c can publish the literal's spelling
    # from that step onward. Expose the transition on misses; native() and
    # the engine/receipt audits still require their original evidence.
    links = {int(r[1]) for r in info["switch_edges"] if r[2:] == [MAP, "128", "35", "51", "0", "1", "2"]}
    spelling = MAP
    clock = {}
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            if (len(r) == 4 and r[3] == MAP.lower() and int(r[2]) in links
                    and any(local == int(r[2]) for local, _, _ in placed)):
                spelling = MAP.lower()
                info["literal_at"] = int(r[1])
            require(len(r) == 4 and r[3] == spelling and int(r[1]) == len(clock)+1 and int(r[2]) not in clock,
                    "Broken first visit clock")
            clock[int(r[2])] = int(r[1])
    require(clock and list(clock) == sorted(clock) and len(clock) <= len(frames)
            and (len(traces) > 1 or len(clock) == len(frames)),
            "Incomplete first visit")
    info["first_visit"] = dict(steps=len(clock), first_local=next(iter(clock)), last_local=next(reversed(clock)))
    info["p1_calls"], info["requests"], info["range_128"] = [], [], {}
    checks = []
    for level, step, uid, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        if level not in (MAP, spelling):
            continue
        if uid == "1" and (name == SUB or name.startswith("eProc_PlayerIsDead")):
            info["p1_calls"].append((clock[int(step)], name))
        if uid == "163" and name == "eFunc_DistanceToPerso":
            checks.append(clock[int(step)])
        if uid == "128" and name == "MORB_RANGE_SEAT":
            t = clock[int(step)]
            seat = info["range_128"].setdefault(int(value), dict(first=t, count=0))
            seat.update(last=t, count=seat["count"]+1)
        if name == "MORB_REQUEST_SEAT":
            info["requests"].append((clock[int(step)], int(uid), int(value)))
    if info["regroup"]:
        inside = [t for t in clock.values() if math.dist(pose(frames[t])[0], POWER) < 2]
        info["range_163"] = dict(checks=len(checks), last=checks[-1] if checks else None,
                                 inside=len(inside), first_inside=inside[0] if inside else None,
                                 last_inside=inside[-1] if inside else None,
                                 checks_inside=sorted(set(checks).intersection(inside)))
    info["markers"] = [(int(r[2]), int(r[3]), int(r[4])) for r in rows(trace.with_suffix(".life.log"))
                       if r[0] == "MARKER_SAVE"]
    info["link_seats"] = {clock[local]: [s for s, p in enumerate(pose(frames[clock[local]]), 1)
                                         if math.dist(p, route.LINK[128]) < .03]
                          for local, _, _ in placed if local in clock and local in links}
    pilot = Pilot(profile=profile)
    commands = {0: IDLE}
    for t, f in frames.items():
        keys = pilot.step(t, f)
        if not t % 3 and t < len(frames):
            commands[t] = keys
    info["pilot"] = dict(transfer=pilot.transfer, wall_pause=pilot.pause, rim_jump=pilot.hop,
                         leg=pilot.course.leg, crossing=pilot.course.crossing.events if pilot.course.crossing else [],
                         link=pilot.link, contact=pilot.contact, restart=pilot.restart)
    if pilot.beam:
        info["pilot"]["beam_run"] = pilot.run
    if pilot.net:
        info["pilot"].update(held=pilot.held, powered=pilot.powered, targets=pilot.course.attempts,
                             marker_approach=pilot.capture, first_drop=pilot.drop)
    if pilot.guided:
        info["pilot"].update(bend_jump=pilot.bend, detach=pilot.detach, ejected=pilot.ejected, free=pilot.free,
                             park=pilot.parked, deploy=pilot.deploy, release=pilot.release)
    if pilot.assist:
        info["pilot"]["p2_jump"] = pilot.lift
    # Check every issued command even when an early stale sample will
    # correctly stop strict T95 replay. No exemption for a neutral seat.
    info["sends"] = {}
    for seat in SEATS:
        sent = [r[2:] for r in rows(folder/f"p{seat}.log")
                if r[0] == "INPUTT" and int(r[3])]
        expected = []
        for t in range(3, len(frames), 3):
            key = commands[t][seat-1]
            expected.append([str(key), str(t)]+([str(wipe.HEADING)] if key else []))
        info["sends"][seat] = dict(count=len(sent), matches=sent == expected)
    info["replay_error"] = None
    try:
        saved = [t for t, _, _ in info["markers"]]
        require(saved, "No marker save")
        replay(folder, frames, saved, len(clock), commands, observations=info)
    except (ValueError, KeyError, OSError) as exc:
        info["replay_error"] = str(exc)
    return info


def archives(root):
    """Two independent historical controls. Never splice either into a new run."""
    sna = profiles()
    morb = root/"diagnostic-morb-6oninrcj"
    miss = route.inspect(morb)
    require(miss["errors"] == ["ValueError: Lost hero or owner at 1873"] and miss["peer_agreement"]
            and miss["revision"] == 4 and not miss["switch_edges"], "Changed Morb route control")
    frames = host_frames(morb)
    pilot = Pilot()
    opening = [pilot.step(t, f) for t, f in frames.items() if t <= 123]
    require(not any(map(any, opening[:-1])) and opening[-1] == (2, 2, 1, 0)
            and all(int(f["CELLS"][30]) == 0 for f in frames.values())
            and hp(frames[1769])[1] == 7 and frames[1873]["LIFE"][0] == "2",
            "Changed opening, charge or P2 fall")
    del frames
    mine = root/"diagnostic-wipe-el85_a5c"
    result = wipe.audit(mine)
    frames = host_frames(mine)
    anchor, _ = decode(*((mine/name).read_bytes() for name in wipe.PAIR), "Mine_10", 812)
    capture_cells(sorted(mine.glob("*.trace"))[0], "Mine_10", {anchor.key: EMPTY})
    hits, dead = impacts(frames, anchor.key, result["wipe"])
    require(result["native_health"] and result["mode"] == "party" and anchor == wipe.selected(mine)
            and anchor.world == EMPTY and all(tuple(map(int, f["FLAGS"]+f["CELLS"])) == EMPTY
                                              for f in frames.values())
            and [dead[s] for s in SEATS] == result["deaths"] and result["wipe"] == 813,
            "Changed uncharged wipe control")
    tickets(mine/"proof", sorted(mine.glob("*.trace")), "Mine_10", anchor, 813, result["pre_zero"], ())
    return dict(sna=sna, morb_miss=miss["errors"], peer_agreement=True, first_command=opening[-1],
                mine_hits=hits, mine_deaths=dead, mine_wipe=813, mine_placed=814,
                mine_ticket_bytes=132, mine_charge=0, verified_charged_wipes=0)


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    action = cli.add_mutually_exclusive_group(required=True)
    action.add_argument("--archives", type=Path, nargs="?", const=survey.EVIDENCE, metavar="EVIDENCE")
    action.add_argument("--audit", type=Path, metavar="DIRECTORY")
    action.add_argument("--diagnose", type=Path, metavar="DIRECTORY", help="Read unverified route observations")
    action.add_argument("--record", action="store_true", help="Launch a fresh loopback diagnostic")
    cli.add_argument("--pipe-rider", action="store_true", help="Use GLIDE1, with P2 aboard #22 at the link")
    args = cli.parse_args(argv)
    if args.pipe_rider and not args.record:
        cli.error("--pipe-rider requires --record")
    if args.diagnose:
        result = diagnose(args.diagnose)
    else:
        result = record(pipe_rider=args.pipe_rider) if args.record else audit(args.audit) if args.audit else archives(args.archives)
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
