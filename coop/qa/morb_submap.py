"""Direct Morb_10 diagnostic. Only --record starts a private host.

python -B -m qa.morb_submap --record
python -B -m qa.morb_submap --capture buildlogs/evidence/diagnostic-morb-...

No campaign, entry override or forced event. The pilot sees socket frames,
not the AI or engine logs. A route miss is a diagnostic failure, not evidence
that a switch is inaccessible. Re-audit the raw journals, never a saved verdict.
"""
import argparse
import asyncio
from collections import deque
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from abilities.early_route import COMPASS, DOWN, FIRE, JUMP, LEFT, RIGHT, UP
from campaign import morb_profiles as retail
from net import host
from net.client import Client
from net.server import life_for_slot
from qa.astro_route import INPUT_LIFETIME, mailboxes, relay_inputs
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, matches, read_level, require
from qa.learn30_route import steer
from qa.parallel_live import HOST, host_hash
from qa.projectile_heading import MODEL, bearing, error, facing, trajectories
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows
from qa.temple_route import AXIS, relay_samples
from world.barrel_route import item as world_item


MAP = "Morb_10"
REVISION = 10
ARCHIVE_WATCH = "128,129,130"
BARREL_WATCH = ARCHIVE_WATCH+",22,21,20"
WATCH = BARREL_WATCH+",53,54"
WATCHES = {1: ARCHIVE_WATCH, 2: BARREL_WATCH, **dict.fromkeys(range(3, REVISION+1), WATCH)}
TICKS = 9000
START = 90
SWITCH = {128: (-13592.411, 4975.732, 13326.831),
          129: (-13467.661, 4982.546, 13325.135),
          130: (-13531.992, 4949.159, 13321.992)}
LINK = {128: (-13594.492, 5031.496, 13347.072),
        129: (-13486.877, 4940.092, 13341.866),
        130: (-13524.370, 4958.773, 13324.369)}
# Masks with timed heading 16385, in seat order. One short pulse per seat.
PROBES = (1, 4, 2, 8)
PERIOD, HOLD = 54, 24

# 0x52bb0 faces (16,18,19), (19,18,25), (25,18,24). The direct
# line from spawn to #22 crosses 0x573f0 at Z 13350.7 (r15 hit 177).
# Run along the north bank, then take off just west of edge 24--25.
BANK = ((-13974.2, 4835.7), (-13966, 4837.3), (-13955, 4838))
LIP = -13946.35
# Opposite bank, mesh 0x52bb0 faces (15,16,17), (15,17,11), (15,11,12).
# #53 drives #54 vertically; its closed plane cuts the approach to #22.
SOUTH = ((-13974, 4804), (-13966, 4801.8), (-13960, 4800.4))
GEAR = (-13944.810, 4799.545, 13355.501)
GRILLE = (-13934.676, 4824.780, 13348.723)
CLEAR_Z = 13365  # r19 feet at plane ~13358.5; allow for head and closing
# I2 places #22 and #20 two units ABOVE their first network waypoint.
# The editor matrices and the live boarding points are different.
DOCK = {22: (-13930.46, 4837.14, 13353.07),
        21: (-13793.93, 4816.90, 13352.41),
        20: (-13791.48, 4829.82, 13352.73)}
WALL = (-13801.2, 4934)  # 0x5f3a0:4, below the upper walk at Z 13349
# Follow the outside of the pit (0x5fc94:17--20) to 0x618a4.
RIM = ((-13801, 4936.5), (-13794, 4943.8), (-13785, 4941),
       (-13781, 4938.8), (-13779, 4935), (-13775, 4934.5))
GROUND = (0, 1, 2, 3, 215)
# WORLD origins are at the bases of the posts. Aim inside the far
# planks (retail clip 332 channel 3, mesh 0xf522c), not at the posts.
POSTS = {26: (-13689.49, 4925.35, 13317.30), 27: (-13678.12, 4915.42, 13314.23)}
PLANKS = {26: (-13679.5, 4920, 13332.9), 27: (-13670.5, 4905.5, 13329)}
LOWER = {28: (-13664.65, 4892.84, 13321.12), 56: (-13668.91, 4877.85, 13319.80),
         29: (-13664, 4866.38, 13320.54)}
DOCK_END = (-13601.623, 4834.43)
# The waypoint is not the coasting stop. P1 NET1 crossed via the net
# southeast of the barrel (0x44690), not the top of the high post.
STOP = (-13603.1, 4833.87, 13319.5)
CASK = ["71", "tonneau_boum", "BNT_TonneauFuse"]
FLAME = ["200", "flamme", "BNT_EnferDeDant"]
PIPE = (-13592.25, 4956, 13338.5)
# Static targets after the last network barrel. Neither has a rider mask.
FOOTING = {"post": (-13593.7, 4835.9, 13326.08), "shore": (-13585.25, 4844.75, 13324.8)}
BRIDGE = (26, 27, 28, 56, 29, "post", "shore")
NET_BRIDGE = (*BRIDGE[:5], "net", "shore")
INIT_EDGE = {26: (19, 24, 0, 1, 2), 27: (19, 24, 0, 1, 2),
             28: (15, 20, 0, 1, 3), 56: (15, 20, 0, 1, 3), 29: (15, 19, 0, 2, 3)}


def packed(uid):
    _, sub, entry = retail.PROFILES[uid-128][-1].split("$")
    return int(sub) << 16 | int(entry)


def layout():
    config = json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    levels = Path(config["gog"]).parent/"Data/World/Levels"
    data = read_level(levels, retail.NAME, {retail.NAME: retail.SHA256})
    retail.verify(data)
    word, ptr = cage_readers(data)
    for uid, st, pos in ((53, 0x11249, GEAR), (54, 0x11629, GRILLE)):
        so = ptr(st+12)
        require(word(st+8)+1 == uid and
                math.dist(struct.unpack_from("<3f", data, ptr(so+36)+4), pos) < .01,
                f"Wrong entrance actor #{uid}")
    # Gear I2r1: If4(HitByCollider), type 0 adds DSG4 to DSG8.
    matches(data, 0x1566db, (0, 3), (1, 66), (0, 8), (0, 0), (1, 4), (3, 205),
            (12, 0), (0, 8), (2, 5), (11, 8), (11, 4))
    # Grille DSG1 is the actual gear instance. I2 reads its running total
    # (DSG10), then sets position along local Z, scaled by DSG0=20.
    mind = ptr(ptr(ptr(ptr(0x11629+12)+4)+12))
    init = ptr(ptr(mind+12)+4)
    require(ptr(init+4) == ptr(0x11249+12) and word(init) == 0x41a00000,
            "Wrong grille driver")
    matches(data, 0x156dcf+3*8, (2, 11), (11, 2), (2, 12), (2, 25), (35, 126984828),
            (11, 1), (11, 10), (4, 157), (2, 16), (11, 4), (3, 183), (11, 5),
            (2, 3), (11, 2), (11, 0))
    for uid, st in ((22, 0x5775), (20, 0x4cdd)):
        obj = ptr(ptr(st+12)+4)
        mind = ptr(ptr(obj+12))
        mem = ptr(mind+12)
        ai = ptr(mind+4)
        table = ptr(ptr(ptr(ai)))
        start = struct.unpack_from("<3f", data, ptr(ptr(mem+4)+16))
        latch = ptr(ptr(ptr(mem))+4)+15*16
        require(word(st+8)+1 == uid and ptr(ptr(table+24)) == 0x1467fb
                and data[st+40] == 1 and word(ptr(mem+4)+8) == 2
                and word(latch+4) == 0 and not data[ptr(mem+4)+word(latch)]
                and math.dist((*start[:2], start[2]+2), DOCK[uid]) < .01,
                f"Wrong barrel #{uid}")
    # I3: MainActor.HierIsSonOfActor(Me) OR custom bit 28; DSG2=2
    # enables the path latch (DSG15). Boarding alone is not a switch.
    matches(data, 0x1467fb, (0, 0), (1, 1), (2, 24), (0, 12), (1, 104),
            (0, 11), (1, 75), (12, 28), (0, 8), (0, 0), (1, 4), (11, 2),
            (12, 2), (0, 8), (2, 11), (11, 15), (12, 1))
    # #21 I3 tests its rider list against fixed Rayman, unlike #22/20.
    point = struct.unpack_from("<3f", data, ptr(ptr(0x534d+12)+36)+4)
    # UnseenFrozen + UnseenFrozenAnimPlayer + UsesTransparencyZone, 70..80.
    require(word(0x534d+8) == 20 and math.dist(point, DOCK[21]) < .01
            and word(0x534d+36) == 0x201203 and data[0x534d+42:0x534d+44] == bytes((70, 80)),
            "Wrong barrel #21")
    matches(data, 0x147c67, (4, 303), (11, 0), (0, 0), (1, 38), (11, 0), (23, 0x1a22d8))
    for uid, st in ((26, 0x7201), (27, 0x7b8d), (28, 0x8069), (56, 0x11d95)):
        so = ptr(st+12)
        obj = ptr(so+4)
        mind = ptr(ptr(obj+12))
        mem = ptr(mind+12)
        pontoon = uid in POSTS
        family, model, bits, table = ((19, 24, 0x201213, 0x14b727) if pontoon else
                                      (15, 20, 0x201203, 0x147827))
        entries = ptr(ptr(ptr(obj)+12)+4)
        require(struct.unpack_from("<3I", data, st) == (family, model, uid-1)
                and ptr(obj+4) == st and word(obj+8) and not word(obj+20) and not word(mind+8)
                and word(st+36) == word(st+44) == bits and data[st+40:st+44] == bytes((1, 10, 40, 50))
                and ptr(ptr(mind+4)+8) == table
                and (word(ptr(mem+8)) == 0 if pontoon else all(data[ptr(mem+n)+108] == 0 for n in (4, 8)))
                and ptr(ptr(ptr(entries+4)+4)+12) == (0xf522c if pontoon else 0xf179c)
                and math.dist(struct.unpack_from("<3f", data, ptr(so+36)+4), POSTS.get(uid) or LOWER[uid]) < .02,
                f"Wrong bridge platform #{uid}")
    # I1 selects clip 332 for DSG0=0, then changes to I2. The board
    # reaction asks MainActor.HierIsSonOfActor(Me), not which plank.
    matches(data, 0x14b78b, (0, 0), (1, 4), (11, 0), (12, 0), (0, 8), (4, 72), (24, 0x7e5720c))
    matches(data, 0x14b8c3, (0, 0), (2, 24), (0, 12), (1, 104), (0, 11))
    require(ptr(0x14b87f+5*8) == 0x14b733 and word(0x72ed+72) == 332, "Wrong pontoon I2 or action")
    obj = ptr(ptr(0x8461+12)+4)
    buf = ptr(ptr(ptr(ptr(obj+12))+12)+4)
    start = struct.unpack_from("<3f", data, ptr(buf+16))
    require(struct.unpack_from("<3I", data, 0x8461) == (15, 19, 28) and word(buf+8) == 2
            and math.dist((*start[:2], start[2]+2), LOWER[29]) < .01
            and math.dist(struct.unpack_from("<2f", data, ptr(buf+20)), DOCK_END) < .01,
            "Wrong #29 route")
    links, link = {}, 0x155
    while link:
        links[word(link)] = struct.unpack_from("<3f", data, ptr(link+4)+4)
        link = ptr(link+8) if word(link+8) else 0
    for uid, (st, *_) in enumerate(retail.PROFILES, 128):
        point = struct.unpack_from("<3f", data, ptr(ptr(st+12)+36)+4)
        require(math.dist(point, SWITCH[uid]) < .003 and
                math.dist(links[packed(uid)], LINK[uid]) < .003, f"Wrong retail layout #{uid}")


# Candidate waypoints through the entrance, tunnel, electric gate, pontoons
# and grapple lane. Retail landmarks #22/20/63/69/25/64/26/27/29/62/158.
# These XY hints are only used to aim buttons, never to certify progress.
LANE = ((-13931, 4835), (-13793, 4819), (-13796, 4843), (-13778, 4928),
        (-13764, 4938), (-13714, 4933), (-13690, 4925), (-13678, 4915),
        (-13665, 4893), (-13664, 4867), (-13622, 4842), (-13582, 4856),
        (-13582, 4900), (-13579, 4918), (-13588, 4955))


def switches(frame):
    """Absence from a bounded WORLD is unknown, not an inactive flag."""
    result = {}
    for item in frame["WORLD"][4:]:
        fields = item.split(",")
        uid = int(fields[0])
        if uid in SWITCH:
            result[uid] = int(fields[3]) & 5 == 4
    return result


def entrance_actors(frame):
    """Only live, identified actors; a bounded WORLD can omit a deck."""
    actors = {}
    for item in frame["WORLD"][4:]:
        fields = item.split(",")
        uid = int(fields[0])
        if uid not in DOCK and uid not in (53, 54):
            continue
        if int(fields[3]) & 5 != 4:
            continue
        require(uid not in actors and len(fields) >= 9, f"Bad WORLD actor #{uid}")
        pos = tuple(map(float, fields[6:9]))
        require(all(map(math.isfinite, pos)), f"Invalid position #{uid}")
        if uid == 53:
            require(fields[1:3] == ["engrenage", "SUN_engrenage"] and math.dist(pos, GEAR) < .2,
                    "Wrong gear")
        elif uid == 54:
            require(fields[1:3] == ["grille", "SUN_grillio"] and math.dist(pos[:2], GRILLE[:2]) < .2
                    and -.2 < pos[2]-GRILLE[2] < 20.2, "Wrong grille")
        else:
            model = "OLD_tonneau_vas" if uid == 21 else "OLD_tonneau_res"
            require(fields[1:3] == ["tonneau_vase", model],
                    f"Wrong deck #{uid}")
        actors[uid] = pos
    return actors


class Gear:
    """P3 runs south and shoots east while P2 waits on the north runway."""
    def __init__(self):
        self.bank = 0
        self.fire = None
        self.first = None
        self.line = -13956.5

    def step(self, t, p, frame):
        x, y, z = p
        if not 13355 < z < 13357 or t > 1800:
            return 0
        if self.bank < len(SOUTH) and math.dist(p[:2], SOUTH[self.bank]) < 1.15:
            self.bank += 1
        if self.bank < len(SOUTH):
            return steer(p, SOUTH[self.bank])
        actors = entrance_actors(frame)
        if 53 not in actors or 54 not in actors:
            return 0
        # Sweep the gear's If4 test with separated nine-tick pulses.
        if self.fire is not None and t-self.fire < 27:
            return FIRE if t-self.fire < 9 else 0
        if self.first and t-self.first >= 243 and actors[54][2] < GRILLE[2]+.5:
            self.line = min(-13951, self.line+2.5)
            self.first = None
        if x < self.line:
            return steer(p, (min(x+3, self.line+1), GEAR[1]))
        yaw = int(frame["KEYS"][6])
        aim = bearing(p, GEAR)
        if yaw and aim is not None and error(facing(yaw), aim) <= 14 and math.dist(p, GEAR) < 13:
            self.first = self.first or t
            self.fire = t
            return FIRE
        return steer(p, GEAR) if x < -13949 else 0


def on_deck(p, deck, middle=False):
    # r20: while #22's hierarchy is true, the wire hero origin is
    # -0.12..+0.52 above WORLD Z, not at the mesh-local top (+2.41).
    # #21 can use a different animation origin. Only use its wider
    # vertical envelope in conjunction with explicit native R2.
    return math.dist(p[:2], deck[:2]) < 2.5 and -.7 < p[2]-deck[2] < (3.4 if middle else .7)


def riders(frame, uid):
    """Native parent AND dynamics agree. Absence isn't an explicit dismount."""
    for item in frame.get("PLATFORM", ())[1:]:
        fields = item.split(",")
        if fields[0] == str(uid) and len(fields) == 8 and fields[-1].startswith("R"):
            return int(fields[-1][1:])


def displayed(frame, uid):
    # HieDraw.c sets GAM_C_UselessCulling on display and clears it on cull.
    return any(int(item.split(",")[3]) & 32 for item in frame["WORLD"][4:]
               if item.startswith(f"{uid},"))


class JumpPilot:
    def __init__(self, stage, uid):
        self.stage = stage
        self.uid = uid
        self.events = []
        self.applied = None
        self.released = False
        self.settled = 0
        self.aim = None

    def enter(self, stage, t, p):
        self.stage = stage
        self.events.append((t, stage, self.uid, p))
        self.applied = None
        self.released = False
        self.settled = 0

    def jump(self, t, p, held, direction, glide, *, deploy=36):
        # Count from the first observed press; never toggle the helicopter
        # on a missing release, failed lift or already completed jump.
        start, _, _, launch = self.events[-1]
        if self.applied is None:
            if not held:
                return direction | JUMP if t-start < 12 else 0
            self.applied = t
        age = t-self.applied
        if age < 15:
            return direction | JUMP
        if not held:
            self.released = True
        if (glide and self.released and deploy <= age < deploy+18 and p[2] > launch[2]+2):
            return direction | JUMP
        return direction


class Entrance(JumpPilot):
    """Follow the barrel decks from WORLD. Only the journals can prove a ride."""
    def __init__(self, revision, seat=2):
        super().__init__("bank", 22)
        self.seat = seat
        self.gear = Gear() if revision >= 3 and seat == 2 else None
        self.follow = revision >= 5
        self.seen_middle = False
        self.calibrated = revision >= 4
        self.bank = 0
        self.rim = 0

    def step(self, t, p, frame):
        x, y, z = p
        if self.stage == "bank":
            if z > 13357 and x < -13970:  # initial drop, no lateral drift
                return 0
            if self.bank < len(BANK) and math.dist(p[:2], BANK[self.bank]) < 1.15:
                self.bank += 1
            if self.bank < len(BANK):
                return steer(p, BANK[self.bank])
            if self.gear or self.seat == 1:
                # Retain ~9 units of supported run-up. A shot or an
                # earlier sighting of an open gate is not clearance.
                actors = entrance_actors(frame)
                if (54 not in actors or actors[54][2] < CLEAR_Z or
                        22 not in actors or math.dist(actors[22], DOCK[22]) > 1):
                    return 0
                # Give P2 the first boarding edge. Start P1's own supported
                # run only once P2 is moving east beyond the waiting point.
                if self.seat == 1 and (pose(frame)[1][0] < -13953.75
                                       or not int(frame["KEYS"][1]) & 4):
                    return 0
            # Keep full east speed through takeoff. Three-wire sampling
            # and the relay consume part of the last unit of runway.
            if x < LIP-1.05:
                return steer(p, (min(x+3, LIP+1), 4837.9))

        held = int(frame["KEYS"][self.seat-1]) & JUMP
        clip = int(frame["KEYS"][self.seat+7]) >> 16
        decks = entrance_actors(frame)

        if self.stage == "bank":
            if (22 not in decks or math.dist(decks[22], DOCK[22]) > 1
                    or not 4836.8 < y < 4841 or not 13357 < z < 13358
                    or held or clip not in GROUND):
                return 0
            self.enter("jump", t, p)
        if self.stage == "wall":
            if clip in range(30, 35):
                return UP  # local vertical on the climb plane
            if z > 13348 and clip in GROUND:
                self.enter("upper", t, p)
            else:
                return self.jump(t, p, held, steer(p, WALL), True)
        if self.stage == "upper":
            if math.dist(p[:2], RIM[self.rim]) < 1.15:
                self.rim += 1
            if self.rim == len(RIM):
                return None
            return steer(p, RIM[self.rim])

        uid = self.uid
        deck = decks.get(uid)
        mask = riders(frame, uid) if self.follow else None
        if self.seat == 1 and (self.stage == "ride" or not deck or math.dist(deck, DOCK[22]) > 5):
            return 0  # P1 is a passenger on #22 only
        if (self.follow and self.seat == 2 and uid == 22 and mask == 3 and 21 in decks
                and math.dist(p, decks[21]) < 40 and displayed(frame, 21)):
            self.seen_middle = True
        supported = not self.follow or (self.seat == 2 and mask == 2) or (uid == 22 and mask == 3)
        close = deck and on_deck(p, deck, self.follow and uid == 21)
        if self.stage == "jump":
            # Brief omissions from bounded WORLD do not change the target.
            if deck:
                self.aim = deck
            distance = math.dist(p[:2], self.aim[:2])
            on_top = (deck and supported and self.applied and t-self.applied > 45 and clip in GROUND
                      and (close if self.calibrated else distance < 4 and 1.4 < z-deck[2] < 3.4))
            self.settled = self.settled+1 if on_top else 0
            if self.settled >= 2:
                self.enter("ride", t, p)
            else:
                if self.seat == 1 and mask == 3:
                    return 0
                direction = steer(p, self.aim) if distance > .85 else 0
                return self.jump(t, p, held, direction, distance > 2)

        if not deck or self.seat == 1:
            return 0
        if self.calibrated:
            if held or not close or not supported:
                return 0
            if uid in (22, 21):
                if self.follow and (riders(frame, uid-1) != 0 or
                                    uid == 22 and (mask != 3 or not self.seen_middle)):
                    return 0
                # Wait out #22's fast bend and coast. Start a short run
                # only with a live landing target at its observed dock.
                target = decks.get(uid-1)
                gap = 11.5 if uid == 22 else 13.5
                if (not target or math.dist(target, DOCK[uid-1]) > 1
                        or math.dist(deck[:2], target[:2]) > gap):
                    return 0
                # r20 runway: clips 12 and 159 bridge idle to running.
                # Continue an applied stride, never launch on those clips.
                if clip not in GROUND:
                    if (clip in (12, 159) and int(frame["KEYS"][1]) & 15
                            and math.dist(p[:2], deck[:2]) < 1.65):
                        return steer(p, target)
                    return 0
                if math.dist(p[:2], target[:2]) > gap-1.4:
                    return steer(p, target)
                self.uid -= 1
                self.enter("jump", t, p)
                self.aim = target
                return self.jump(t, p, held, steer(p, target), True)
            if deck[1] >= 4925 and clip in GROUND:
                self.enter("wall", t, p)
                return self.jump(t, p, held, steer(p, WALL), False)
            return 0
        # I3 steers #22 and #20. Never walk into the tunnel after
        # crossing their XY. Transfer via stationary #21 at the far bend.
        aim = deck[:2]
        if uid == 22 and deck[0] > -13816:
            aim = (deck[0]+1.8, deck[1]+1)
        elif uid == 21:
            aim = (deck[0]+.5, deck[1]+1.65)
        if not held and clip in GROUND:
            if uid == 20 and deck[1] >= 4925:
                self.enter("wall", t, p)
                return self.jump(t, p, held, steer(p, WALL), False)
            transfer = (uid == 22 and deck[0] >= -13809.3) or (uid == 21 and y > deck[1]+.65)
            if transfer and uid-1 in decks:
                self.uid = uid-1
                self.enter("jump", t, p)
                self.aim = decks[uid-1]
                return self.jump(t, p, held, steer(p, self.aim), True)
        return steer(p, aim) if math.dist(p[:2], aim) > .85 else 0


def crossing_decks(frame):
    result = {}
    for item in frame["WORLD"][4:]:
        fields = item.split(",")
        uid = int(fields[0])
        if (uid not in POSTS and uid not in LOWER) or int(fields[3]) & 5 != 4:
            continue
        model = (["ponton", "OLD_ponton"] if uid in POSTS else
                 ["tonneau_vase", "OLD_tonneau_res" if uid == 29 else "OLD_tonneau_vas"])
        p = tuple(map(float, fields[6:9]))
        require(uid not in result and fields[1:3] == model and len(p) == 3 and all(map(math.isfinite, p))
                and (uid == 29 or math.dist(p, POSTS.get(uid) or LOWER[uid]) < .2),
                f"Wrong crossing deck #{uid}")
        result[uid] = PLANKS.get(uid, p)
    return result


def docked(deck):
    return deck and math.dist(deck[:2], STOP[:2]) <= .35 and abs(deck[2]-STOP[2]) <= .6


def net_contact(p):
    x, y, z = p
    return -13605 < x < -13595 and 4827 < y < 4835 and 13320 < z < 13327


def net_lip(p):
    x, y, z = p
    return -13588.5 <= x < -13585 and 4838.3 <= y < 4842 and 13329 <= z < 13332


class Crossing(JumpPilot):
    """The ramp ends at 0x636f4:14. Two posts each carry two falling planks."""
    def __init__(self, revision=6):
        super().__init__("ramp", 26)
        self.bridge = revision >= 7
        self.guarded = revision >= 8
        self.net = revision >= 9
        self.dock = self.stride = self.side_start = None
        self.side = LEFT
        self.beam = self.run = None

    def depart(self, t, p, frame, deck, clip):
        key = int(frame["KEYS"][1])
        if (not docked(deck) or riders(frame, 29) != 2 or not on_deck(p, deck) or key & JUMP):
            self.dock = self.stride = None
            return 0
        # Six significant digits can hide a moving deck. Check the rider's
        # higher precision XY as well, over four consecutive observations.
        prior = self.dock
        if (not prior or t != prior[0]+3 or deck[:2] != prior[1]
                or self.stride is None and math.dist(p[:2], prior[2]) > .01):
            self.dock = t, deck[:2], p[:2], t
            self.stride = None
            return 0
        self.dock = t, *prior[1:]
        if not int(frame["KEYS"][9]):
            return 0
        if self.stride is None:
            if t-prior[3] < 9 or key or clip not in GROUND:
                return 0
            self.stride = t
        direction = UP | LEFT
        if (t-self.stride > 45 or math.dist(p[:2], deck[:2]) > 2.1
                or clip not in (*GROUND, 12, 159)):
            return 0
        if key != direction or clip != 2 or p[0]-deck[0]-(p[1]-deck[1]) < .75:
            return direction
        self.uid = "net"
        self.enter("jump", t, p)
        return self.jump(t, p, 0, direction, False)

    def traverse(self, t, p, frame, clip, held):
        # The short catch needs no helicopter. Wait for a real climb clip,
        # not the 43/39 transition or just a position near the net.
        if self.stage == "jump":
            age = t-self.events[-1][0]
            if (self.applied is None and age > 12) or age > 120 or p[2] < STOP[2]-1:
                self.stage = "miss"
                return 0
            if clip not in range(30, 35):
                return self.jump(t, p, held, UP | LEFT, False)
            if (not self.applied or not self.released or held or riders(frame, 29) != 0
                    or not net_contact(p)):
                return 0
            self.enter("climb", t, p)
        if clip not in range(30, 43):
            self.side_start = None
            return 0
        if p[2] < 13329:
            self.side_start = None
            return UP
        if net_lip(p):
            if held or clip not in range(30, 35):
                return 0
            self.uid, self.aim = "shore", FOOTING["shore"]
            self.enter("jump", t, p)
            return self.jump(t, p, held, DOWN | LEFT, False)
        # Wall-side input can invert around the bend. Judge progress only
        # while the single-axis command is echoed.
        if int(frame["KEYS"][1]) != self.side:
            self.side_start = None
        elif not self.side_start or p[0] > self.side_start[1]+.15:
            self.side_start = t, p[0]
        elif (t-self.side_start[0] >= 24 or
              t-self.side_start[0] >= 9 and p[0] < self.side_start[1]-.15):
            self.side ^= LEFT | RIGHT
            self.side_start = None
        return self.side

    def runway(self, t, frame):
        # #97 swept across the first #28 departure in the charge control.
        # Sample only while supported, and start the run on a rising edge.
        center, _ = world_item(frame["WORLD"], ["97", "boite_laser", "MIC_BoiteDisco"])
        prior = self.beam
        self.beam = (t, center[2]) if center else None
        if (not center or not prior or prior[0] != t-3 or
                not 13326.2 <= center[2] <= 13329.6 or prior[1] > center[2]):
            self.run = None
            return False
        if self.run is None and prior[1] < center[2] <= 13327.4:
            self.run = t
        return self.run is not None and t-self.run < 45

    def step(self, t, p, frame):
        decks = crossing_decks(frame)
        if self.bridge:
            # Shorten the first transfer without changing the #26 control.
            if 27 in decks:
                decks[27] = (-13671, 4906.5, 13329.1)
            decks.update(FOOTING)
        clip = int(frame["KEYS"][9]) >> 16
        held = int(frame["KEYS"][1]) & JUMP
        if self.stage == "miss":
            return 0
        if self.net and self.uid == "net":
            return self.traverse(t, p, frame, clip, held)
        if self.stage == "ramp":
            # Stay north of the side edge 3--14 until the takeoff.
            if p[0] < -13697.5:
                return steer(p, (-13696, 4930.8))
            if not (-13698 < p[0] < -13693 and 4929 < p[1] < 4934 and 13341 < p[2] < 13344):
                return 0
        if self.stage == "jump":
            deck = decks.get(self.uid)
            if deck:
                self.aim = deck
            distance = math.dist(p[:2], self.aim[:2])
            if self.guarded:
                # A missed first press must not bind to a much later echo.
                # Once below the landing envelope, stop steering towards a
                # post base. A later ground clip on the lethal sheet is not
                # a second chance to transfer.
                late = self.applied is None and t-self.events[-1][0] > 12
                below = (self.applied and t-self.applied > 45 and p[2] < self.aim[2]-2
                         and (self.uid in FOOTING or riders(frame, self.uid) == 0))
                if late or below:
                    self.stage = "miss"
                    return 0
            # r21 advanced leg 6 nearly 28 units above the post origin.
            if self.uid in FOOTING:
                landed = (self.applied and t-self.applied > 30 and clip in GROUND
                          and (not self.net or int(frame["KEYS"][9]))
                          and distance < .85 and abs(p[2]-deck[2]) < .4)
            else:
                landed = (deck and self.applied and t-self.applied > 45
                          and riders(frame, self.uid) == 2 and clip in GROUND
                          and distance < 4 and abs(p[2]-deck[2]) < 1.5)
            if self.guarded:
                landed = landed and self.released and not held
            self.settled = self.settled+1 if landed else 0
            if self.settled < 2:
                brake = .5 if self.uid in FOOTING else .85
                early = self.guarded and self.uid in (56, 29, "post", "shore")
                return self.jump(t, p, held, steer(p, self.aim) if distance > brake else 0, True,
                                 deploy=27 if early else 36)
            self.enter("ride", t, p)
        target = self.uid
        if self.stage == "ride":
            if self.uid == "shore":
                return None
            if self.net and self.uid == 29:
                return self.depart(t, p, frame, decks.get(29), clip)
            if self.uid not in FOOTING and (self.uid not in decks or riders(frame, self.uid) != 2):
                return 0
            if self.guarded:
                # Revalidate support after a wait for a missing target. A
                # transient animation or a fall may outlast the ride cue.
                here = decks[self.uid]
                if (clip not in (*GROUND, 12, 159) or
                        (self.uid in FOOTING and math.dist(p, here) >= 1) or
                        (self.uid not in FOOTING and
                         (math.dist(p, here) >= 4 or abs(p[2]-here[2]) >= 1.5))):
                    return 0
            if self.uid == 29:
                if not self.bridge:
                    return None if decks[29][0] >= -13604 else 0
                if math.dist(decks[29][:2], DOCK_END) > .85:
                    return 0
            target = BRIDGE[BRIDGE.index(self.uid)+1]
        if held or target not in decks or (target not in FOOTING and riders(frame, target) != 0):
            return 0
        aim = decks[target]
        if target == 29 and math.dist(aim, LOWER[29]) > 1:
            return 0
        if self.guarded and target == 56 and not self.runway(t, frame):
            return 0
        direction = steer(p, aim)
        if self.stage == "ride":
            gap = ({27: 14.6, 28: 14, 56: 13.9, 29: 11, "post": 6.55, "shore": 13.5}
                   if self.bridge else {27: 15, 28: 12.5, 56: 13.5, 29: 10.8})[target]
            if self.guarded and target in (56, 29):
                gap = 13.7 if target == 56 else 10.75
            # Do not keep running off a small barrel during a turn.
            limit = (2.5 if self.uid in POSTS else 1.95) if self.bridge else 3.5
            if self.guarded and self.uid in (28, 56):
                limit = 2.6  # #28's supported south stride was 2.49 in the P1 control
            if math.dist(p[:2], aim[:2]) > gap or clip in (12, 159):
                return direction if math.dist(p[:2], decks[self.uid][:2]) < limit else 0
        if clip not in GROUND:
            return 0
        self.uid, self.aim = target, aim
        self.enter("jump", t, p)
        return self.jump(t, p, held, direction, True)


class PipeGuide:
    """PIPE1 controls, using only the flying seat's own socket view."""
    def __init__(self, seat):
        self.seat = seat
        self.vector = self.detach = self.ejected = self.free = self.aim = None

    def step(self, t, frame):
        i = self.seat-1
        p = x, y, z = pose(frame)[i]
        held, clip = int(frame["KEYS"][i]), int(frame["KEYS"][8+i]) >> 16
        _, owner = world_item(frame["WORLD"], CASK)
        if self.detach is not None:
            if self.ejected is None:
                if t-self.detach > 12:
                    return 0
                if held == JUMP:
                    self.ejected = t
                return JUMP if self.ejected is None and owner == self.seat and clip == 92 else 0
            if self.free is None:
                # 8 is the *released* barrel. A missing WORLD entry is
                # neither an ownership change nor a successful ejection.
                if (held & JUMP or owner != 8 or clip not in (98, 8, 215)
                        or not (4956 < y < 4984 and abs(x-PIPE[0]) < 3.8 and z > 13337)):
                    return 0
                self.free = t
            center, _ = world_item(frame["WORLD"], ["128", "Gen_XAP", "DS1_Change_Map"])
            if not switches(frame).get(128) or not center or math.dist(center, SWITCH[128]) > .15:
                return 0
            self.aim = self.aim or t
            if y < 4972 and abs(x-SWITCH[128][0]) > .8:
                return DOWN | (LEFT if x < SWITCH[128][0] else RIGHT)
            return steer(p, SWITCH[128]) if math.dist(p[:2], SWITCH[128][:2]) >= .65 else 0

        prior = self.vector
        self.vector = (t, p) if owner == self.seat and clip in (0, 96, 92) else None
        if not self.vector or not prior or prior[0]+3 != t or not .85 < math.dist(p, prior[1]) < 1.15:
            return 0
        dx, dy, dz = (a-b for a, b in zip(p, prior[1]))
        if dy <= 0:
            return 0
        if (4956.5 <= y < 4966 and abs(x-PIPE[0]) < 2 and 13339 < z < 13343.5
                and not held & JUMP and clip == 92):
            self.detach = t
            return JUMP
        # Fix I20 rotates the flight vector, not the walking axis. As in
        # charge_live.guide, subtract the echoed turn still in flight.
        lead = 3 if held & 3 and held & 12 else 4
        forward = max(11, 4946-y)
        yaw = math.degrees(math.atan2(PIPE[0]-x, forward)-math.atan2(dx, dy))
        pitch = math.degrees(math.atan2(PIPE[2]+2-z, forward)-math.atan2(dz, math.hypot(dx, dy)))
        yaw -= lead*(bool(held & RIGHT)-bool(held & LEFT))
        pitch -= .7*lead*(bool(held & DOWN)-bool(held & UP))
        return ((RIGHT if yaw > 2 else LEFT if yaw < -2 else 0)
                | (DOWN if pitch > 1.5 else UP if pitch < -1.5 else 0))


class Pilot:
    """Replayed identically on each socket and later on the host journal."""
    def __init__(self, revision=REVISION):
        self.entrance = Entrance(revision) if revision >= 2 else None
        self.passenger = Entrance(revision, 1) if revision >= 5 else None
        self.crossing = Crossing(revision) if revision >= 6 else None
        self.pipe = PipeGuide(2) if revision >= 10 else None
        self.carry = self.powered = None
        self.interrupted = False
        self.leg = None
        self.target = self.arrived = self.release = None
        self.previous = None
        self.still = 0
        self.attempts = []
        self.blocked = set()
        self.best = math.inf

    def onward(self, t, p, frame):
        # Walk via #62 to the inside of the edge. Never chase #71 off
        # the walk or infer a pickup from XY, the pickup clip or a timer.
        barrel, owner = world_item(frame["WORLD"], CASK)
        if self.powered is None:
            if owner != 2:
                self.carry = None
                if owner != 0 or not barrel or math.dist(barrel, (-13577.38, 4857.685, 13325.77)) > 1:
                    return 0
                return steer(p, (-13578.8, barrel[1])) if math.dist(p[:2], barrel[:2]) > 1.8 else 0
            self.carry = self.carry or t
            if int(frame["KEYS"][9]) >> 16 in (96, 92):
                self.powered = t
            else:
                flame, _ = world_item(frame["WORLD"], FLAME)
                if not flame or t-self.carry < 33:
                    return 0
                # NET1 went west into the bank after igniting diagonally.
                # Align south of the flame before approaching northward.
                if p[1] < flame[1]-2 and abs(p[0]-flame[0]) > .4:
                    return steer(p, (flame[0], p[1]))
                return DOWN
        if self.pipe:
            key = self.pipe.step(t, frame)
            if self.pipe.aim and self.target is None:
                self.target = 128
                self.attempts.append((t, 128))
            return key
        if p[1] < 4942:
            return 0
        if p[1] < 4955.4 or abs(p[0]-PIPE[0]) > 4 or p[2] < 13337 and p[1] < 4972:
            return steer(p, PIPE) | (JUMP if owner == 2 else 0)
        if not switches(frame).get(128):
            return 0
        if self.target is None:
            self.target = 128
            self.attempts.append((t, 128))
        return steer(p, SWITCH[128]) if math.dist(p[:2], SWITCH[128][:2]) >= .65 else 0

    def inputs(self, t, frame):
        driver, key = self.command(t, frame)
        masks = [key if driver == seat else 0 for seat in SEATS]
        if (driver == 2 and self.leg == 0 and self.entrance and self.entrance.gear
                and self.entrance.stage == "bank"):
            masks[2] = self.entrance.gear.step(t, pose(frame)[2], frame)
        if driver == 2 and self.leg == 0 and self.passenger and self.entrance.uid == 22:
            masks[0] = self.passenger.step(t, pose(frame)[0], frame)
        return tuple(masks)

    def command(self, t, frame):
        xyz = pose(frame)
        p = xyz[1]
        free = (frame["SCENE"] == frame["EGATE"] == ["0"] and frame["LIFE"][0] == "0"
                and min(hp(frame)[:4]) > 0)
        quiet = self.previous and all(math.dist(a, b) < .05 for a, b in zip(self.previous, xyz))
        self.previous = xyz
        if t < START:
            return None, 0
        if self.entrance and (frame["LIFE"][0] != "0" or min(hp(frame)[:4]) <= 0):
            self.interrupted = True  # a respawn cannot resume a mid-air jump
        if self.interrupted:
            return None, 0
        if self.target and not self.arrived and all(math.dist(a, LINK[self.target]) < 1 for a in xyz):
            self.arrived = t  # only a cue to stop steering; not a receipt
        if self.arrived:
            self.still = self.still+3 if free and quiet else 0
            if self.still >= 30 and not self.release:
                self.release = t
            if free and self.release:
                index, age = divmod(t-self.release, PERIOD)
                if index < 4 and age < HOLD:
                    return index+1, PROBES[index]
            return None, 0
        if not free:
            return None, 0
        if self.leg is None:
            self.leg = min(range(len(LANE)), key=lambda i: math.dist(p[:2], LANE[i]))
            if p[0] > -13600 and p[1] > 4930:
                self.leg = len(LANE)
        if self.leg == 0 and self.entrance:
            mask = self.entrance.step(t, p, frame)
            if mask is not None:
                return 2, mask
            self.leg = 4
        if (self.leg < len(LANE) and (not self.crossing or self.leg != 6)
                and math.dist(p[:2], LANE[self.leg]) < 4):
            self.leg += 1
            self.best = math.inf
        if self.crossing and self.leg == 6:
            mask = self.crossing.step(t, p, frame)
            if mask is not None:
                return 2, mask
            self.leg, self.best = 11, math.inf
        if self.crossing and self.crossing.net and self.crossing.uid == "shore" and self.leg >= 12:
            return 2, self.onward(t, p, frame)
        active = switches(frame)
        candidates = [u for u in SWITCH if active.get(u, True) and u not in self.blocked]
        # Distant sectors can be asleep until a hero approaches. Keep
        # traversing the entrance lane even if all three are inactive.
        nearest = min(candidates, key=lambda u: (math.dist(p, SWITCH[u]), u), default=None)
        if self.leg < len(LANE) and (not nearest or math.dist(p, SWITCH[nearest]) >= 20):
            aim = LANE[self.leg]
        else:
            if not nearest:
                return None, 0
            self.leg = len(LANE)
            if self.target not in candidates:
                self.target = nearest
                self.best = math.inf
                self.attempts.append((t, nearest))
            aim = SWITCH[self.target]
        distance = math.dist(p[:2], aim[:2])
        if distance < self.best-.5:
            self.best, self.progress = distance, t
        stall = t-self.progress
        if self.target and stall >= 240:
            self.blocked.add(self.target)
            self.target = None
            return None, 0
        direction = steer(p, aim)
        if stall > 45:
            # Alternate sides at a blocked lip, release and jump again.
            side = (1, -1, 2, -2)[(stall//45-1) % 4]
            if stall % 45 < 18:
                direction = COMPASS[(COMPASS.index(direction)+side) % 8]
            if stall % 45 < 15:
                direction |= JUMP
        elif self.leg in (5, 6, 7, 8, 13) and distance > 6 and t % 60 < 18:
            direction |= JUMP
        if self.leg in (3, 4, 13, 14) and t % 24 < 9:
            direction |= FIRE
        return 2, direction


async def stream(peer, folder, ticks):
    pilot = Pilot()
    with (folder/f"p{peer.slot}.log").open("xb") as log:
        log.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\nEXTRA\n"
                          b"KEYS\nHEALTH\nSCENES\nGATES\nHEADING\nPLATFORMS\nRIDERS\n")

        async def send(t, key=0):
            peer.seq += 1
            axis = f" {AXIS}" if t else ""
            line = f"INPUTT {peer.seq} {key} {t}{axis}\n".encode()
            peer.writer.write(line)
            await peer.writer.drain()
            log.write(line)

        await send(0)
        frame, tick = {}, 0
        while True:
            try:
                raw = await peer._line() if tick else await asyncio.wait_for(peer._line(), .1)
            except asyncio.TimeoutError:
                await send(0)
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            log.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            frame[kind] = fields
            if kind == "WORLD":
                tick = int(number)
                if tick % 3 == 0 and tick < ticks:
                    await send(tick, pilot.inputs(tick, frame)[peer.slot-1])
                frame = {}


async def session(work, folder, ticks):
    args = host.parse_args(["--level", MAP, "--players", "4", "--capacity", "4", "--port", "0",
                            "--bind", "127.0.0.1", "--frames", str(ticks), "--pause-budget", "0",
                            "--trace-dir", str(folder), "--record-world"])
    args.on_ready = lambda port: setattr(args, "port", port)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], []
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in SEATS:
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Wrong seat or missing claim")
        tasks = [asyncio.create_task(stream(peer, folder, ticks)) for peer in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def peer_check(folder, seat, frames, commands, polls, commits, revision, *, rider_feed=False,
               received=None, delays=None):
    log = rows(folder/f"p{seat}.log", socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    owners = frames[1]["OWNERS"]
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=owners, LEVEL=["1", MAP])
    sent, seen, t, last = {}, set(), 1, 0
    late = []
    i = seat-1
    for kind, *fields in log:
        if kind == "INPUTT":
            seq, key, src, *axis = map(int, fields)
            require(not seen and seq == len(sent)+1 and src == t-1 and key == commands[src][i]
                    and axis == ([AXIS] if src else []), f"P{seat} wrong command at {src}")
            sent[seq] = src, key
        elif kind in hello:
            require(t == 1 and fields == hello.pop(kind), f"P{seat} wrong {kind}")
        elif kind != "NAME":
            require(t in frames and int(fields[0]) == t and kind not in seen,
                    f"P{seat} stale or duplicate {kind} at {t}")
            f = frames[t]
            if kind == "LIFE":
                line = f"LIFE {t} {' '.join(f[kind])}\n".encode()
                value = life_for_slot(line, seat).decode().split()[2:]
            elif kind == "ACTIVE":
                value = ["15"]
            elif kind == "SAMPLE":
                gen, seq = map(int, f["SAMPLES"][2*i:2*i+2])
                key = int(f["KEYS"][i])
                if seq:
                    src, raw, commit = commits.get((seat, seq), (0, 0, 0))
                    require(gen == int(owners[i]) and seq >= last and sent.get(seq) == (src, key)
                            and raw == key and 0 < src <= commit < t
                            and polls.get((t, seat)) == (seq, gen, key), f"P{seat} unbound input at {t}")
                    if t-src > INPUT_LIFETIME:
                        late.append((t, seq, key, src, commit, t-src))
                    last = seq
                else:
                    require(not key, f"P{seat} unsampled keys at {t}")
                value = [str(seq)]
            else:
                value = f[kind]
            require(fields[1:] == value, f"P{seat} divergent {kind} at {t}")
            seen.add(kind)
            if kind == "WORLD":
                expected = SHARED | {"ACTIVE", "SAMPLE"}
                if rider_feed or revision >= 5 and "PLATFORM" in f:
                    expected.add("PLATFORM")
                require(not hello and seen == expected, f"P{seat} incomplete at {t}")
                seen.clear()
                t += 1
    require(not seen and t == len(frames)+1 and sent.get(1) == (0, 0)
            and [u for u, _ in sent.values() if u] == list(range(3, len(frames), 3)),
            f"P{seat} short journal")
    if received is not None:
        require(sent == {n: row[:2] for n, row in received[seat].items()},
                f"P{seat} relay does not match socket")
    if late:
        # Native age starts at first read. Source age starts at the WORLD
        # that caused the send. Even a late neutral sample fails the audit.
        if delays is not None:
            delays[seat] = late
        raise ValueError(f"P{seat} unbound input at {late[0][0]}")
    return sent


def digest(value):
    """regress.c fn_vDigestLongs: one little-endian 32-bit field."""
    h = 0x811c9dc5
    for byte in struct.pack("<I", value):
        h = ((h ^ byte)*0x1000193) & 0xffffffff
    return f"{h:08x}"


def engine(path, clock, local, uid, report):
    # The regression counter includes menu/loading frames. Join the final
    # bounded simulation by native timer, never by file line or wire number.
    tail = deque(maxlen=len(clock))
    levels = []
    for row in rows(path):
        if row[0] == "#":
            levels.append(row[1:])
            continue
        fields = dict(pair.split("=", 1) for pair in row[2:])
        require(len(fields) == len(row)-2, "Duplicate engine field")
        tail.append((int(row[0]), fields))
    require(levels == [["level", MAP]] and len(tail) == len(clock), "Missing bounded engine visit")
    keys = {digest(k): k for k in (0, 0x10000, 0x10001, *map(packed, SWITCH))}
    states = []
    first = tail[0][0]
    for n, (tick, fields) in zip(clock, tail):
        # GameEng.c publishes WORLD before fn_vActualizeEngineClock
        # increments ulTrameNumber; regress.c hashes the finished step.
        require(tick == first+len(states) and fields["tmr.trame"] == digest(n+1)
                and fields["mode"] == "9" and fields["lvl"].lower() == MAP.lower(),
                f"Engine clock/level mismatch at {n}")
        states.append((n, keys.get(fields["eng.submap"])))
    report["submaps"] = changes(states)
    before = states[0][1]
    require(before is not None and before >> 16 != packed(uid) >> 16
            and report["submaps"] == [(states[0][0], before), (local, packed(uid))],
            "No matching native submap/entry transition")


def approach(trace, frames, points, clock, report):
    """Wire observations up to the first interruption or switch, even on a miss."""
    end = next((t for t, f in frames.items() if f["LIFE"][0] != "0" or min(hp(f)[:4]) <= 0),
               len(frames)+1)
    if report["switch_edges"]:
        end = min(end, clock[report["switch_edges"][0][0]])
    window = range(START, end)
    if report["revision"] >= 5:
        report["approach_end"] = end
        observed = {t: crossing_decks(frames[t]) for t in window}
        crossing = report["crossing_decks"] = {}
        for uid in (*POSTS, *LOWER):
            ticks = [t for t, decks in observed.items() if uid in decks]
            if ticks:
                origin = POSTS.get(uid) or LOWER[uid]
                crossing[uid] = dict(
                    samples=len(ticks), first=ticks[0],
                    last=ticks[-1],
                    init=[t for t, actor, *edge in report["platform_edges"]
                          if t in window and actor == uid and tuple(edge) == INIT_EDGE[uid]],
                    first_r2=next((t for t in ticks if riders(frames[t], uid) == 2), None),
                    flags=changes((t, int(item.split(",")[3])) for t in ticks
                                  for item in frames[t]["WORLD"][4:] if item.startswith(f"{uid},")),
                    first_inside_40=next((t for t in ticks if math.dist(points[t][1], origin) < 40), None),
                    p1_min=min(math.dist(points[t][0], origin) for t in window),
                    p2_min=min(math.dist(points[t][1], origin) for t in window),
                    first_display=next((t for t in ticks if displayed(frames[t], uid)), None),
                    riders=changes((t, riders(frames[t], uid)) for t in window),
                    closest=min((math.dist(points[t][1], observed[t][uid]), t) for t in ticks))
    actors = {t: entrance_actors(frames[t]) for t in window}
    gate = {t: a[54][2] for t, a in actors.items() if 54 in a}
    pilot_keys = {t: int(frames[t]["KEYS"][1]) for t in window}
    presses = [t for t in window if pilot_keys[t] & JUMP and not pilot_keys.get(t-1, 0) & JUMP]
    fire = [t for t in window if int(frames[t]["KEYS"][2]) & FIRE]
    info = report["grille"] = dict(
        samples=len(gate), peak=max(((z, t) for t, z in gate.items()), default=None),
        first_lift=next((t for t, z in gate.items() if z > GRILLE[2]+.5), None),
        first_clear=next((t for t, z in gate.items() if z >= CLEAR_Z), None),
        first_fire=fire[0] if fire else None, shots=[], crossing=None, stall=None)
    if report["revision"] >= 3 and (trace.parent/"shot.log").exists():
        for r in rows(trace.parent/"shot.log"):
            if (r[0] == "SHOT" and r[1].lower() == MAP.lower() and r[3] == "ALLOC"
                    and r[7] == "3" and r[9] == "1" and tuple(r[10:]) == MODEL):
                t = clock.get(int(r[2]))
                if t in window:
                    info["shots"].append((t, int(r[8])))
    report["p2_jump_presses"] = presses
    if presses:
        for t in range(presses[0], end):
            p = points[t][1]
            if points[t-1][1][0] < GRILLE[0] <= p[0]:
                info["crossing"] = (t, p, gate.get(t))
                break
        info["stall"] = next((t for t in range(presses[0], end-12)
                              if -1.3 < points[t][1][0]-GRILLE[0] < 0
                              and all(pilot_keys[u] & 4 and abs(points[u][1][0]-points[t][1][0]) < .03
                                      for u in range(t, t+13))), None)

    decks = report["decks"] = {}
    for uid in DOCK:
        samples = [(t, a[uid]) for t, a in actors.items() if uid in a]
        if not samples:
            continue
        ai = report["barrel_ai"].get(uid, {})
        check = ai.get("first_true")
        calibrated = report["revision"] >= 3
        deck = decks[uid] = dict(samples=len(samples), level=None, grounded=None, latch=None, ride=None)
        deck["riders"] = changes((t, riders(frames[t], uid)) for t in window)
        deck["first_display"] = next((t for t, _ in samples if displayed(frames[t], uid)), None)
        # A true hierarchy test alone doesn't identify the seat. The I3
        # reaction writes Boolean 15 and the interaction log names its reader.
        latches = [(clock.get(int(stamp)), seat) for stamp, name, index, old, new, seat in report["barrel_flags"]
                   if name == f"{MAP}:{uid}:tonneau_vase:OLD_tonneau_res" and (index, old, new) == ("15", "0", "1")]
        if uid != 21 and check in window and latches == [(check, "2")]:
            deck["latch"] = check
        start = None
        for t, center in samples:
            p = points[t][1]
            distance = math.dist(p[:2], center[:2])
            dz = p[2]-center[2]
            level = center[2] if calibrated else center[2]+2.41
            if not deck["level"] and distance < 20 and points[t-1][1][2] > level >= p[2]:
                deck["level"] = (t, distance, p)
            clip = int(frames[t]["KEYS"][9]) >> 16
            follow = report["revision"] >= 5
            grounded = (clip in GROUND and (not follow or (riders(frames[t], uid) or 0) & 2)
                        and (on_deck(p, center, follow and uid == 21)
                             if calibrated else distance < 4 and 1.4 < dz < 3.4))
            if not grounded:
                start = None
                continue
            deck["grounded"] = deck["grounded"] or t
            # #21 tests a fixed hero. Never attribute that test to P2.
            if (not deck["latch"] or t < check or deck["ride"]
                    or calibrated and t > ai["through"]):
                continue
            if (start is None or uid not in actors[t-1] or math.dist(center, actors[t-1][uid]) > 1
                    or math.dist(p, points[t-1][1]) > 1):
                start = t
            travel = math.dist(center[:2], actors[start][uid][:2])
            relative = tuple(x-y for x, y in zip(p, center))
            initial = tuple(x-y for x, y in zip(points[start][1], actors[start][uid]))
            if math.dist(relative, initial) > 1:
                start = t
            elif t-start >= 12 and travel > 2 and math.dist(p[:2], points[start][1][:2]) > 1.5:
                deck["ride"] = (start, t, travel)


def barrier_evidence(trace, clock, report):
    """Keep the per-seat impact witness separate from the #128..130 switches."""
    path = trace.with_suffix(".impact.log")
    impacts = report["impacts"] = []
    for r in rows(path) if path.exists() else ():
        if r[:2] == ["IMPACT", MAP] and r[3] == "25":
            valid = r[4:6] == ["18", "23"] and r[7:] == ["10", "2", "1"]
            if valid or report["revision"] >= 8:
                impacts.append((clock[int(r[2])], r[6] if valid else "conflict"))
    shots = [r for r in rows(trace.parent/"shot.log") if r[:2] == ["SHOT", MAP]
             and r[7] == "2" and r[9] == "1"]
    report["p2_shots"] = [(clock[int(r[2])], int(r[8])) for r in shots
                          if r[3] == "ALLOC" and tuple(r[10:]) == MODEL]
    if report["revision"] >= 7:
        report["p2_releases"] = [(clock[int(a[2])], clock[int(b[2])]) for a in shots
                                  if a[3] == "ALLOC" and tuple(a[10:]) == MODEL
                                  for b in shots if b[3] == "RELEASE" and a[4:10] == b[4:10]]
    if report["revision"] >= 8:
        # Pool generations and shot serials are independent. Join the pool
        # by native slot + first frame, and the release by the full handle.
        tracks = trajectories(trace.parent)
        flights = report["barrier_flights"] = []
        for a in shots:
            if a[3] != "ALLOC" or tuple(a[10:]) != MODEL:
                continue
            start, slot, serial, lease = map(int, (a[2], a[4], a[5], a[8]))
            release = [int(b[2]) for b in shots if b[3] == "RELEASE" and a[4:10] == b[4:10]]
            if len(release) != 1 or (clock[release[0]], "SWRITE") not in impacts:
                continue
            track = tracks.get((slot, start), [])
            if (1 < release[0]-start < 60 and [n for n, _ in track] == list(range(start, release[0]))
                    and all(.1 < math.dist(p, q) < 1 for (_, p), (_, q) in zip(track, track[1:]))):
                flights.append((clock[start], clock[release[0]], slot, serial, lease, track[0][1], track[-1][1]))


def native_approach(trace, points, report, frames):
    clock = {}
    flags = report["barrel_flags"] = []
    gate = report["barrier_flags"] = []
    latch = report["ferry_latch"] = []
    for row in rows(trace.with_suffix(".interaction.log")):
        if row[0] == "LEVEL":
            _, wire, local, level = row
            require(level.lower() == MAP.lower() and int(wire) == len(clock)+1 and int(local) not in clock,
                    "Invalid LEVEL clock")
            clock[int(local)] = int(wire)
        elif row[0] == "BOOL" and row[2].split(":")[1] in ("22", "21", "20"):
            flags.append(row[1:])
        elif row[0] == "BOOL" and row[2:4] == [f"{MAP}:24:foudre:SUN_Barriere_El", "3"]:
            gate.append((int(row[1]), *map(int, row[4:])))
        elif row[0] == "BOOL" and row[2:6] == [f"{MAP}:29:tonneau_vase:OLD_tonneau_res", "15", "0", "1"]:
            latch.append((int(row[1]), int(row[6])))
    require(len(clock) == len(points) and list(clock) == sorted(clock), "Missing native frames")
    gate[:] = [(clock[n], *change) for n, *change in gate]
    latch[:] = [(clock[n], seat) for n, seat in latch]
    events = list(rows(trace))
    require(events[0] == ["VISIT", str(next(iter(clock))), MAP] and
            all(r[0] in ("EDGE", "PLACED") for r in events[1:]), "Mixed or interrupted visit")
    placed = report["placements"] = [list(map(int, r[1:])) for r in events if r[0] == "PLACED"]
    edges = report["switch_edges"] = []
    platform_edges = report["platform_edges"] = []
    barrier = report["barrier_edges"] = []
    for r in events[1:]:
        if r[0] == "EDGE":
            require(r[2].lower() == MAP.lower() and int(r[1]) in clock, "Foreign edge")
            if int(r[3]) in SWITCH:
                edges.append((int(r[1]), *map(int, r[3:])))
            if int(r[3]) in (21, *POSTS, *LOWER):
                platform_edges.append((clock[int(r[1])], *map(int, r[3:])))
            if r[3] == "25":
                barrier.append((clock[int(r[1])], *map(int, r[4:])))
    calls = report["calls"] = []
    barrel_ai = report["barrel_ai"] = {}
    gate_ai = report["grille_ai"] = dict(checks=0, hits=[], accepted=[], first_position=None)
    gear_branch = deque(maxlen=3)
    middle_branch = deque(maxlen=5)
    report["middle_init"] = None
    ops = {}
    prior = 0
    for level, stamp, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        n, u, rule, value = map(int, (stamp, actor, rule, value))
        require(level.lower() == MAP.lower() and n in clock and n >= prior, "Foreign or reordered AI clock")
        prior = n
        if node.startswith("eProc_ChangeMap") or node.startswith("MORB_") and value:
            calls.append((n, u, rule, node, value))
        if u in SWITCH:
            ops.setdefault((n, u), []).append((rule, node, value))
        if u == 53 and rule == 1:
            gear_branch.append((n, node, value))
            if node == "eCond_HitByCollider":
                gate_ai["checks"] += 1
                if value == 1:
                    gate_ai["hits"].append(clock[n])
            if list(gear_branch) == [(n, "eCond_HitByCollider", 1), (n, "eFunc_GetColliderType", -1),
                                     (n, "eCond_Equal", 1)]:
                gate_ai["accepted"].append(clock[n])
        if u == 54 and node == "eProc_SetPersoAbsolutePosition" and value == -1:
            gate_ai["first_position"] = gate_ai["first_position"] or clock[n]
        if u == 21:
            middle_branch.append((rule, node, value, n))
            if (list(middle_branch) == [(1, "eProc_ChangeAction", -1, n),
                                        (2, "eFunc_GetPersoAbsolutePosition", -1, n),
                                        (2, "eProc_ChangeMyComport", -1, n),
                                        (1, "eProc_HierListOfSon", -1, n),
                                        (1, "eCond_IsPersoInList", 0, n)]
                    and (clock[n], 21, 15, 20, 0, 1, 3) in platform_edges):
                report["middle_init"] = clock[n]
        if ((u in (22, 20) and rule == 1 and node == "eCond_HierIsSonOfActor") or
                (u == 21 and node == "eCond_IsPersoInList")):
            checks = barrel_ai.setdefault(u, dict(node=node, checks=0, first_true=None))
            checks["checks"] += 1
            if value == 1:
                if checks["first_true"] is None:
                    checks["first_true"] = clock[n]
                # Require uninterrupted hierarchy through the proof interval.
                if report["revision"] >= 3 and clock[n] == checks.get("through", checks["first_true"]-1)+1:
                    checks["through"] = clock[n]
    # Keep approach observations even when life breaks before a switch.
    if report["revision"] >= 2:
        approach(trace, frames, points, clock, report)
    if report["revision"] >= 6 and report.get("crossing"):
        barrier_evidence(trace, clock, report)
    if report["revision"] >= 9:
        # All eight AI watch slots already have required roles. Preserve
        # native #71 edges and WORLD ownership even if P2 cannot take it.
        cask = {t: world_item(frames[t]["WORLD"], CASK) for t in range(START, report["approach_end"])}
        report["cask"] = dict(
            edges=[(clock[int(r[1])], *map(int, r[4:])) for r in events
                   if r[0] == "EDGE" and r[3] == "71"],
            owners=changes((t, owner) for t, (_, owner) in cask.items()),
            nearest=min(((math.dist(points[t][1], p), t) for t, (p, _) in cask.items() if p), default=None))
    for t, f in frames.items():
        require(f["OWNERS"] == frames[1]["OWNERS"] and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["LIFE"] == ["0"]*5 and min(hp(f)[:4]) > 0, f"Lost hero or owner at {t}")
    return clock, events, ops


def native(trace, points, report, frames):
    clock, events, ops = native_approach(trace, points, report, frames)
    edges, calls, placed = report["switch_edges"], report["calls"], report["placements"]
    require(len(edges) == 1 and edges[0][2:] == (35, 51, 0, 1, 2), "Missing unique native switch edge")
    local, uid = edges[0][:2]
    t = clock[local]
    _, selector, rule, _, literal = retail.PROFILES[uid-128]
    report.update(uid=uid, selector=selector, literal=literal, native_tick=local, tick=t,
                  landing=points[t], expected_link=LINK[uid])
    chain = [(1, "eFunc_DistanceToPerso", -1), (1, "MORB_RANGE_SEAT", 2),
             (1, "eCond_Lesser", 1), (1, "eProc_ChangeMyComport", -1),
             (rule, "eCond_Equal", 1), (rule, "eProc_ChangeMap", -1), (rule, "MORB_REQUEST_SEAT", 2)]
    # A controller left in I2 may dispatch again. Its consumed proof must
    # never select another seat or earn a second placement.
    branch = [op for op in ops.get((local, uid), ()) if op[1] in {
        "eFunc_DistanceToPerso", "MORB_RANGE_SEAT", "eCond_Lesser", "eProc_ChangeMyComport",
        "eProc_ChangeMap", "MORB_REQUEST_SEAT"} or op[:2] == (rule, "eCond_Equal")]
    require(calls[:3] == [(local, uid, *chain[i]) for i in (1, 5, 6)]
            and all(n > local and (u, r, name, v) == (uid, rule, "eProc_ChangeMap", -1)
                    and (rule, "MORB_REQUEST_SEAT", 0) in ops[n, u] for n, u, r, name, v in calls[3:])
            and branch == chain,
            "Missing P2 range, native branch or matching request")
    engine(trace.parent/"game.log", clock, local, uid, report)
    require(placed == [[local, 15, 15]] and events.index(["PLACED", str(local), "15", "15"]) >
            next(i for i, r in enumerate(events) if r[0] == "EDGE" and int(r[3]) == uid),
            "Missing or partial same-tick placement")
    require(t > START and all(math.dist(p, LINK[uid]) < .03 for p in points[t])
            and all(math.dist(p, LINK[uid]) > 5 for p in points[t-1]), "Wrong link or guest left behind")
    return uid, t


def standing_wall_takeoff(t, sample, frames, points, report):
    """#20 moved the still-linked jumper once more before the first lift."""
    edge = t-1
    source = report.get("press_sources", {}).get(edge)
    if (source is None or not 0 < edge-source <= 12 or t+1 not in frames
            or not any((start, stage, target) == (source, "wall", 20)
                       for start, stage, target, _ in report["entrance"])
            or report["barrel_ai"][20].get("through") != t):
        return False
    # This is an idle launch, not a running jump (80), fall or glide.
    # Require the declared wall command through the first free step.
    mask = steer(points[source][1], WALL) | JUMP
    for u in range(source, t+2):
        f = frames[u]
        key, anim = int(f["KEYS"][1]), int(f["KEYS"][9])
        gen, seq = f["SAMPLES"][2:4]
        if gen != f["OWNERS"][1] or int(seq) <= 0 or riders(f, 20) != (2 if u < t else 0):
            return False
        if u < edge:
            if key or anim >> 16 != 0:
                return False
        elif key != mask or anim >> 16 != 4 or (u <= t and anim & 0xffff != 1):
            return False
    # Both starts are high-precision hero positions. Don't absorb a
    # partial lift into the much coarser WORLD carrier delta allowance.
    lift = points[t][1][2]-sample[2]
    free = points[t+1][1][2]-points[t][1][2]
    return (.1 < free < .3 and abs(lift-free) < .02
            and math.dist(sample[:2], points[t][1][:2]) < .02)


def takeoff(t, uid, r, frames, points, report):
    """Two native update orders: jump edge now (25) or one step ago (24)."""
    prior = riders(frames[t-1], uid)
    if prior not in (2, 3) or riders(frames[t], uid) != prior-2:
        return False
    flags = int(r[9])
    edge = t if flags == 25 else t-1
    before, after = frames[edge-1]["KEYS"], frames[edge]["KEYS"]
    if (flags not in (24, 25) or int(before[1]) & JUMP or int(before[9]) >> 16 not in GROUND
            or not int(after[1]) & int(r[7]) & JUMP or not int(r[7]) & 15):
        return False
    sample = tuple(map(float, r[11:]))
    if flags == 24:
        if not .1 < points[t][1][2]-sample[2] < .3:
            return False
        if uid == 20 and report["revision"] >= 10 and not int(before[1]) & 15:
            return (int(r[10]) == int(after[9])
                    and standing_wall_takeoff(t, sample, frames, points, report))
        return int(r[10]) >> 16 == 80
    # r21: MOVE1 is still grounded on the parent. Publication has already
    # removed P2; vertical lift starts on the *next* airborne step.
    launch = ("wall", 20) if uid == 20 else ("jump", uid-1)
    if (report["revision"] < 5 or t+1 not in frames
            or not any((stage, target) == launch and 0 < t-start <= 12
                       for start, stage, target, _ in report["entrance"])
            or int(after[9]) >> 16 != (80 if int(before[1]) & 15 else 4)
            or abs(points[t][1][2]-sample[2]) >= .05
            or not .1 < points[t+1][1][2]-points[t][1][2] < .3):
        return False
    if uid == 22:
        # The stationary passenger provides a second, high precision
        # measurement of the parent translation on this coasting step.
        return (prior == 3 and not int(after[0]) and
                math.dist(tuple(x-y for x, y in zip(points[t][0], points[t-1][0])),
                          tuple(x-y for x, y in zip(sample, points[t-1][1]))) < .02)
    return prior == 2


def carrier_delta(sample, before, old, new):
    # WORLD actor coordinates use %.6g, so the two rounded observations
    # give a delta interval of +/- .1, .01, .1 here. Keep the original
    # .02 residual bound after accounting for that quantization.
    residual = [max(0, abs((m-p)-(b-a))-q) for m, p, a, b, q in
                zip(sample, before, old, new, (.1, .01, .1))]
    return math.hypot(*residual) < .02


def landing_brake(t, r, frames, points, report, linked):
    """#20: clip 124 carries two diminishing steps after the NE release."""
    deck = report["decks"][20]
    latch = deck["latch"]
    if (report["revision"] < 9 or t-latch not in (3, 4) or r[9] != "25"
            or not set(range(latch+1, t)) <= linked[20]
            or report["barrel_ai"][20]["through"] < t or t >= deck["grounded"]):
        return False
    seq = int(frames[latch+2]["SAMPLES"][3])
    for u in range(latch+1, t+1):
        f = frames[u]
        released = u > latch+2
        if (riders(f, 20) != 2 or not on_deck(points[u][1], entrance_actors(f)[20])
                or int(f["KEYS"][1]) != (0 if released else DOWN | LEFT)
                or divmod(int(f["KEYS"][9]), 65536) != (124, u-latch)
                or not seq or f["SAMPLES"][2:4] != [f["OWNERS"][1], str(seq+released)]):
            return False
    # Measure travel after the parent's translation, not inertial drift
    # in WORLD space. The clone must still be slowing in the same direction.
    sample = tuple(map(float, r[11:]))
    dx, dy, dz = (a-b for a, b in zip(points[t][1], sample))
    vx, vy = (a-b for a, b in zip(points[t-1][1][:2], points[t-2][1][:2]))
    return (0 < dx < vx and 0 < dy < vy and abs(dz) < .01
            and math.hypot(dx, dy) < (.07 if t == latch+3 else .04)
            and abs(math.atan2(dy, dx)-math.atan2(vy, vx)) < .1)


def carrier_step(t, r, frames, points, report, linked):
    """The parent can move the clone before its own MOVE1 input step."""
    flags = int(r[9])
    if flags not in (24, 25) or int(r[10]) != int(frames[t-1]["KEYS"][9]):
        return None
    before = points[t-1][1]
    sample = tuple(map(float, r[11:]))
    travel = math.dist(sample, points[t][1])
    if not (math.dist(before, sample) < 1 and travel < .4):
        return None
    old, new = entrance_actors(frames[t-1]), entrance_actors(frames[t])
    for uid in (22, 20):
        deck = report["decks"].get(uid)
        if (not deck or not deck["ride"] or t <= deck["latch"]
                or uid not in old or uid not in new):
            continue
        if not on_deck(before, old[uid]):
            continue
        if flags == 24 or report["revision"] >= 5 and not (riders(frames[t], uid) or 0) & 2:
            if (t <= deck["ride"][1] or t-1 not in linked[uid]
                    or not takeoff(t, uid, r, frames, points, report)):
                continue
        elif report["revision"] >= 4 and not all((riders(frames[u], uid) or 0) & 2 for u in (t-1, t)):
            continue
        elif (uid == 20 and report["revision"] >= 10 and int(r[7]) & JUMP
              and int(frames[t]["KEYS"][9]) >> 16 == 4 and travel >= .03):
            # Still R2 on the press: no independent launch displacement yet.
            continue
        if not int(r[7]) and travel >= .03 and not (
                uid == 20 and landing_brake(t, r, frames, points, report, linked)):
            continue
        if carrier_delta(sample, before, old[uid], new[uid]):
            return uid


def ferry_step(t, r, frames, points, report, previous):
    """Only #29's latched ride, not proximity to any of the fixed decks."""
    old, new = (crossing_decks(frames[u]).get(29) for u in (t-1, t))
    before, sample = points[t-1][1], tuple(map(float, r[11:]))
    if not (old and new and len(report["ferry_latch"]) == 1
            and report["ferry_latch"][0][1] == 2 and riders(frames[t-1], 29) == 2
            and (t == report["ferry_latch"][0][0]+1 or t-1 in previous)
            and on_deck(before, old) and math.dist(old, new) < .6
            and math.dist(sample, before) < .6 and carrier_delta(sample, before, old, new)
            and r[10] == frames[t-1]["KEYS"][9]):
        return False
    rider = riders(frames[t], 29)
    if rider == 2:
        return (r[9] == "25" and on_deck(points[t][1], new)
                and math.dist(sample, points[t][1]) < (.4 if int(r[7]) else .03))
    # Do not extend a translation allowance into free flight.
    jump = t if r[9] == "25" else t-1
    net = report.get("revision", 0) >= 9
    return (rider == 0 and t-1 in previous and r[9] in ("24", "25") and t+1 in frames
            and (docked(old) if net else math.dist(old[:2], DOCK_END) < 1)
            and math.dist(sample, points[t][1]) < .4
            and jump in report["p2_jump_presses"] and int(r[7]) & JUMP
            and int(frames[jump]["KEYS"][9]) >> 16 in (4, 80)
            and .1 < points[jump+1][1][2]-points[jump][1][2] < .3
            and any(s == "jump" and u == ("net" if net else "post") and 0 < jump-n <= 12
                    for n, s, u, _ in report["crossing"]))


def movement(trace, frames, points, arrival, report, *, prefix=False):
    leases, steps = {}, set()
    departures, airborne, middle = [], set(), set()
    planks = {uid: [] for uid in POSTS}
    ferry = set()
    linked = {uid: set() for uid in (22, 20) if report["revision"] >= 3
              and report["decks"].get(uid, {}).get("ride")}
    for r in rows(trace.with_suffix(".movement.log")):
        if r[0] != "MOVE1":
            continue
        t, seat, lease = map(int, r[1:4])
        if t < START or prefix and t >= arrival:
            continue
        i = seat-1
        require(seat in (2, 3, 4) and r[4].lower() == MAP.lower() and lease > 0
                and leases.setdefault(seat, lease) == lease and (t, seat) not in steps,
                f"Bad P{seat} movement lease or tick {t}")
        if t == arrival or frames[t]["SCENE"] != ["0"]:
            continue
        key = int(frames[t]["KEYS"][i])
        carrier = carrier_step(t, r, frames, points, report, linked) if linked and seat == 2 and t < arrival else None
        if (report["revision"] >= 7 and seat == 2 and t < arrival and riders(frames[t-1], 29) == 2
                and report["ferry_latch"] and t > report["ferry_latch"][0][0]):
            require(ferry_step(t, r, frames, points, report, ferry), f"Unbound #29 movement at {t}")
            ferry.add(t)
        require(int(r[5]) == int(r[7]) == key and not key & ~int(r[6])
                and (carrier or seat == 2 and t in ferry or math.dist(tuple(map(float, r[11:])), points[t-1][i]) < .02),
                f"P{seat} unmatched native movement at {t}")
        if carrier and (int(r[9]) == 24 or report["revision"] >= 5 and riders(frames[t], carrier) in (0, 1)):
            departures.append((t, carrier))
        elif carrier:
            linked[carrier].add(t)
        if (seat == 2 and int(r[9]) == 0 and
                (report["revision"] < 5 or int(r[10]) == int(frames[t-1]["KEYS"][9]) and key & JUMP)):
            airborne.add(t)
        if (seat == 2 and report["revision"] >= 5 and t < arrival and riders(frames[t-1], 21) == 2
                and int(r[10]) == int(frames[t-1]["KEYS"][9]) and not carrier):
            if riders(frames[t], 21) == 2 and int(r[9]) == 25:
                middle.add(t)
            elif t-1 in middle and takeoff(t, 21, r, frames, points, report):
                departures.append((t, 21))
        if (seat == 2 and report["revision"] >= 6 and t < arrival and not carrier
                and int(r[9]) == 25 and int(r[10]) == int(frames[t-1]["KEYS"][9])):
            for uid, aim in PLANKS.items():
                if (riders(frames[t-1], uid) == riders(frames[t], uid) == 2
                        and math.dist(points[t-1][1], aim) < 4 and math.dist(points[t][1], aim) < 4):
                    planks[uid].append(t)
        steps.add((t, seat))
    for uid, ticks in linked.items():
        deck = report["decks"][uid]
        require(all(t in ticks for t in range(deck["latch"]+1, deck["ride"][1]+1)),
                f"Missing native P2 support on #{uid}")
        if report["revision"] >= 4:
            for (_, before), (t, after) in zip(deck["riders"], deck["riders"][1:]):
                if (before in (2, 3) and after == before-2 and t < arrival and
                        (report["revision"] >= 5 or int(frames[t-1]["KEYS"][1]) & JUMP
                         and int(frames[t-1]["KEYS"][9]) >> 16 == 80)):
                    require((t, uid) in departures, f"Missing native P2 departure from #{uid}")
                    if report["revision"] >= 5:
                        require(all(u in ticks for u in range(deck["latch"]+1, t)),
                                f"Broken P2 support before leaving #{uid}")
        deck["linked_steps"] = len(ticks)
    require(all(t+1 in airborne and t+1 < arrival for t, _ in departures), "Missing airborne P2 step")
    report["departures"] = departures
    if report["revision"] >= 5:
        report["middle_support"] = sorted(middle)
    if report["revision"] >= 6:
        report["plank_support"] = planks
    if report["revision"] >= 7:
        report["ferry_steps"] = sorted(ferry)
    return leases, steps


def transfers(frames, points, keys, axes, steps, arrival, report):
    """Prove P1's bounded follow and P2's transfers, never a #21 AI ride."""
    first, middle, last = (report["decks"][uid] for uid in (22, 21, 20))
    start = first["latch"]
    jumps = {uid: t for t, stage, uid, _ in report["entrance"] if stage == "jump"}
    require(jumps.keys() == DOCK.keys(), "Missing barrel launch")
    lead, across, onward = (jumps[uid] for uid in (22, 21, 20))
    follow = next((t for t, stage, uid, _ in report["passenger"] if stage == "jump" and uid == 22), None)
    board = next((t for t in range(START, across) if (riders(frames[t], 22) or 0) & 1), None)
    require(board and follow and lead < follow < start < board < across < onward < last["latch"]
            and all(riders(frames[t], 22) == (2 if t < board else 3) for t in range(start, across+1))
            and all((riders(frames[t], 22) or 0) & 1 for t in range(across+1, arrival))
            and all(riders(frames[t], 20) == 2 for t in range(last["latch"], last["ride"][1]+1)),
            "Missing ordered barrel passengers")
    crossing = next((t for t in range(follow, board) if points[t-1][0][0] < GRILLE[0] <= points[t][0][0]), None)
    require(crossing and report["grille"]["crossing"][0] < crossing
            and entrance_actors(frames[crossing])[54][2] > points[crossing][0][2]+2
            and 4833 < points[crossing][0][1] < 4842
            and any(keys[t][0] & JUMP and (t, 1) in axes for t in range(follow+1, follow+13))
            and all(not keys[t][0] or START <= t <= board+6 and not keys[t][0] & ~(15 | JUMP)
                    for t in range(1, min(len(frames), arrival)+1))
            and all(math.dist(points[t-1][0], points[t][0]) < 3 for t in range(START+1, arrival))
            and all(math.dist(points[t][0], entrance_actors(frames[t])[22]) < 4
                    for t in range(board, arrival)),
            "Unbound P1 follow or departure from #22")
    land = middle["grounded"]
    supported = set(report["middle_support"])
    require(land and across < land <= onward-3 and report["middle_init"] and report["middle_init"] < across
            and any(displayed(frames[t], 21) for t in range(board, across+1))
            and report["barrel_ai"].get(21, {}).get("checks")
            and all(t in supported for t in range(land+1, onward+1))
            and all(riders(frames[t], 22) == 1 for t in range(land, arrival))
            and all(riders(frames[t], 21) == 2 for t in range(land, onward+1)),
            "Missing native P2 landing on #21")
    for launch, source in ((across, 22), (onward, 21)):
        require(any(u == source and launch < t <= launch+13 for t, u in report["departures"]),
                f"Missing bound P2 jump from #{source}")
    for launch, end, uid in ((across, land, 21), (onward, last["latch"], 20)):
        require(any(keys[t][1] & JUMP and (t, 2) in axes and (t, 2) in steps
                    for t in range(launch+1, launch+13))
                and max(points[t][1][2] for t in range(launch, end)) > points[launch][1][2]+2
                and all((t, 2) in steps for t in range(launch, end+1)),
                f"Missing input-driven P2 transfer to #{uid}")
    report["follow"] = dict(crossing=crossing, boarding=board, middle_landing=land)


def bound_motion(trace, frames, points, keys, arrival, report, *, prefix=False):
    leases, steps = movement(trace, frames, points, arrival, report, prefix=prefix)
    axes = set()
    for r in rows(trace.with_suffix(".heading.log")):
        if r[0] != "HEADING1" or not int(r[5]) & 15:
            continue
        t, seat, lease = map(int, r[1:4])
        if prefix and t >= arrival:
            continue
        i = seat-1
        require(seat in SEATS and lease > 0 and leases.setdefault(seat, lease) == lease
                and r[4].lower() == MAP.lower() and int(r[8]) == AXIS
                and math.dist(tuple(map(float, r[9:])), (0, 1)) < .001
                and any(frames[u]["SAMPLES"][2*i:2*i+2] == r[6:8] and keys[u][i] == int(r[5])
                        for u in (t-1, t, t+1) if u in frames), f"Unbound P{seat} heading at {t}")
        axes.add((t, seat))
    report["actor_leases"] = leases
    require(len(set(leases.values())) == 4, "Missing or aliased actor leases")
    if report["revision"] >= 5:
        transfers(frames, points, keys, axes, steps, arrival, report)
    return leases, steps, axes


def firing(t, top, frames, points, moves, axes, report):
    if int(frames[t]["KEYS"][1]) & FIRE:
        return True
    # As in both r22 controls, the running shot spawns on the second
    # publication of clip 192 frame 3. In r24 this is the release sample.
    # Do not search backwards for a convenient FIRE.
    if report["revision"] < 8 or t-7 <= top or len(report["barrier_flights"]) != 1:
        return False
    start, write, _, _, lease, origin, last = report["barrier_flights"][0]
    target, _ = world_item(frames[write]["WORLD"], ["25", "interrupteur", "OLD_interrupteu"])
    if (start != t or lease != report["actor_leases"][2] or not target
            or [a for a, b in report["p2_releases"] if b == write] != [t]
            or math.dist(points[t][1], origin) >= 3 or math.dist(last, target) >= 2.5
            or int(frames[t-7]["KEYS"][9]) >> 16 != 2 or int(frames[t-7]["KEYS"][1]) & FIRE):
        return False
    for u, frame in enumerate((1, 1, 1, 2, 2, 3, 3), t-6):
        keys = frames[u]["KEYS"]
        if (moves[u] != 1 or (u, 2) not in axes or int(keys[1]) != (LEFT if u == t else LEFT | FIRE)
                or divmod(int(keys[9]), 65536) != (192, frame)):
            return False
    return int(frames[t]["SAMPLES"][3]) > int(frames[t-1]["SAMPLES"][3]) > 0


def east_wall(frames, points, moves, start, top):
    # 0x5f3a0: the eastern face extends beyond the steering waypoint.
    # Require a driven climb up this strip and a breakout at the lip.
    contact = next((t for t in range(start, top) if int(frames[t]["KEYS"][9]) >> 16 in range(30, 35)), None)
    if contact is None:
        return None
    x, y, z = points[contact][1]
    if not (-13801 < x < -13799 and 4934 < y < 4936 and 13335 < z < 13338):
        return None
    rise = 0
    for t in range(contact, top):
        f = frames[t]
        clip = int(f["KEYS"][9]) >> 16
        x, y, height = points[t][1]
        if clip == 4:
            return contact if not moves[t] and rise >= 80 and height-z > 9 and height > 13346 else None
        if (moves[t] or not (-13801 < x < -13798.7 and 4934 < y < 4936)
                or clip not in (0, 31, 34) or f["SAMPLES"][2] != f["OWNERS"][1]
                or int(f["SAMPLES"][3]) <= 0 or int(f["KEYS"][1]) not in (UP, UP | RIGHT)):
            return None
        rise += clip == 31 and int(f["KEYS"][1]) == UP and height-points[t-1][1][2] > .05


def wall_and_barrier(frames, points, moves, axes, report):
    wall = next(t for t, uid in report["departures"] if uid == 20)
    top = next(t for t, stage, _, _ in report["entrance"] if stage == "upper")
    contact = next((t for t in range(wall+1, top) if int(frames[t]["KEYS"][9]) >> 16 in range(30, 35)
                    and math.dist(points[t][1][:2], WALL) < 1), None)
    if not contact and report["revision"] >= 9:
        contact = east_wall(frames, points, moves, wall+1, top)
    # MOVE1 samples before mechanics. At a 6 -> 215 touchdown the first
    # grounded STATE can precede the first grounded MOVE1 by one step.
    ground = top
    if (report["revision"] >= 7 and moves[top] == 0
            and [int(frames[t]["KEYS"][9]) >> 16 for t in (top-1, top, top+1)] == [6, 215, 215]
            and all(moves[t] == 0 for t in (top-1, top))
            and all(abs(points[t][1][2]-points[top][1][2]) < .05 for t in (top-1, top+1))):
        ground += 1
    require(contact and top > contact+12 and points[top][1][2]-points[contact][1][2] > 9
            and all(moves[t] == 1 and points[t][1][2] > 13348 for t in range(ground, ground+12)),
            "Missing native wall clearance")
    ramp = report["crossing"][0][0]
    cross = next((t for t in range(top+1, ramp) if points[t-1][1][0] < -13762.19 <= points[t][1][0]), None)
    require(cross and 4931 < points[cross][1][1] < 4939 and (cross, 2) in axes,
            "Missing electric barrier passage")
    edges = [t for t, *edge in report["barrier_edges"] if top < t < cross and edge == [18, 23, 0, 2, 4]]
    changes = [(t, *bits) for t, *bits in report["barrier_flags"] if top < t <= cross]
    require(len(edges) == len(changes) == 1 and changes[0][1:] == (1, 0, 0)
            and edges[0] <= changes[0][0] <= edges[0]+5, "Missing #25 edge or #24 opening")
    hit = edges[0]
    writes = {t for t, kind in report["impacts"] if kind == "SWRITE" and hit-8 <= t <= hit}
    if report["revision"] >= 8:
        burst = [(t, op) for t, op in report["impacts"] if hit-8 <= t <= hit]
        # A collider report has multiple field writes. They are not three
        # projectiles, and a competing writer cannot be filtered away.
        require(len(writes) == 1 and burst == [(min(writes), "SWRITE")]*3 + [(hit, "SREAD"), (hit, "SIGHT")],
                "Conflicting or incomplete #25 impact")
    shot = next((t for t, lease in report["p2_shots"] if lease == report["actor_leases"][2]
                 and top < t < hit and (t, 2) in axes and firing(t, top, frames, points, moves, axes, report)
                 and any(0 <= w-t < 60 and (report["revision"] < 7 or (t, w) in report["p2_releases"])
                         for w in writes)), None)
    require(shot and all((hit, op) in report["impacts"] for op in ("SREAD", "SIGHT")),
            "Missing leased P2 impact on #25")
    report["passage"] = dict(wall_contact=contact, upper=top, shot=shot, writes=sorted(writes),
                             hit=hit, opened=changes[0][0], crossed=cross)
    if report["revision"] >= 7:
        report["passage"]["first_ground"] = ground
    if report["revision"] >= 8:
        report["passage"]["last_fire"] = shot if int(frames[shot]["KEYS"][1]) & FIRE else shot-1


def bridge_checks(trace, frames, points, axes, end, report, *, complete):
    """Audit the intact approach even on a miss. Only controls can certify the whole run."""
    events = report["crossing"]
    net = report["revision"] >= 9
    expected = [(s, uid) for uid in (NET_BRIDGE if net else BRIDGE)
                for s in ("jump", "climb" if uid == "net" else "ride")]
    require(events and [(s, uid) for _, s, uid, _ in events] == expected[:len(events)]
            and (not complete or len(events) == len(expected)), "Incomplete or reordered bridge")
    first = next(t for t, uid in report["departures"] if uid == 20)
    moves = {}
    for r in rows(trace.with_suffix(".movement.log")):
        if r[0] != "MOVE1" or r[2] != "2":
            continue
        t = int(r[1])
        if first <= t < end:
            require(t not in moves and r[10] == frames[t-1]["KEYS"][9]
                    and math.dist(points[t][1], points[t-1][1]) < 1, f"Broken P2 step at {t}")
            moves[t] = int(r[9])
    require(list(moves) == list(range(first, end)), "Missing bridge MOVE1")
    wall_and_barrier(frames, points, moves, axes, report)
    require(events[0][0] > report["passage"]["crossed"], "Premature ramp launch")
    receipts = report["bridge_landings"] = {}
    for i in range(0, len(events), 2):
        start, _, uid, _ = events[i]
        landed = i+1 < len(events)
        stop = events[i+1][0] if landed else end-1
        presses = [t for t in report["p2_jump_presses"] if start < t <= stop]
        require(presses and presses[0] <= start+12 and report["press_sources"][presses[0]] == start,
                f"Unbound bridge launch {uid}")
        jump = presses[0]
        from_net = net and uid == "shore"
        launch_flags = 0 if from_net else 1 if uid in (26, "shore") else 25
        require(moves[jump] == launch_flags
                and int(frames[jump-1]["KEYS"][9]) >> 16 in (range(30, 35) if from_net else GROUND)
                and int(frames[jump]["KEYS"][9]) >> 16 in (4, 80)
                and any((t, 2) in axes and int(frames[t]["KEYS"][1]) & JUMP for t in range(jump, jump+4))
                and .1 < points[jump+1][1][2]-points[jump][1][2] < .3,
                f"Unsupported bridge launch {uid}")
        if from_net:
            catch = events[i-1][0]
            # Wall-relative controls do not run the horizontal heading
            # routine. Join the leased MOVE1 mask to SAMPLES and actual
            # climb animation + displacement, as on the Learn_31 wall.
            climb = lateral = 0
            for t in range(catch, jump):
                f = frames[t]
                key = int(f["KEYS"][1])
                require(f["SAMPLES"][2] == f["OWNERS"][1] and int(f["SAMPLES"][3]) > 0,
                        f"Unsampled net traverse at {t}")
                if int(f["KEYS"][9]) >> 16 in range(30, 35):
                    climb += key == UP and points[t][1][2]-points[t-1][1][2] > .01
                    lateral += key in (LEFT, RIGHT) and points[t][1][0]-points[t-1][1][0] > .01
            require(net_lip(points[start][1]) and net_lip(points[jump-1][1])
                    and points[start][1][2] > points[catch][1][2]+2
                    and points[start][1][0] > points[catch][1][0]+6
                    and all(moves[t] == 0 and riders(frames[t], 29) == 0
                            and int(frames[t]["KEYS"][9]) >> 16 in (0, *range(30, 43))
                            and not int(frames[t]["KEYS"][1]) & JUMP for t in range(catch, jump))
                    and min(climb, lateral) >= 12,
                    "Unbound net traverse")
            receipts["net"].update(climb_steps=climb, lateral_steps=lateral)
        elif i and events[i-1][2] not in FOOTING:
            prev = events[i-1][2]
            off = jump if riders(frames[jump], prev) == 0 else jump+1
            require(all(riders(frames[t], prev) == 2 for t in range(events[i-1][0], off))
                    and all(moves[t] == 25 for t in range(events[i-1][0], jump+1))
                    and riders(frames[off], prev) == 0 and moves[off] == (25 if off == jump else 24)
                    and moves[off+1] == 0, f"Broken dismount #{prev}")
            if uid == "net":
                board = receipts[29]["board"]
                require(docked(crossing_decks(frames[jump-1]).get(29))
                        and set(range(board+2, off+1)) <= set(report["ferry_steps"])
                        and int(frames[jump]["KEYS"][1]) == UP | LEFT | JUMP and (jump, 2) in axes,
                        "Incomplete #29 ride to net")
        if uid == 26:
            require(len(presses) == 2 and jump+30 < presses[1] < jump+50
                    and moves[presses[1]] == 0 and (presses[1], 2) in axes
                    and int(frames[presses[1]]["KEYS"][9]) >> 16 == 21
                    and points[presses[1]][1][2] > points[jump][1][2]+2,
                    "Missing ramp glide")
            report["ramp"] = dict(command=start, jump=jump, glide=presses[1], position=points[jump][1],
                                  next_contact=next((t for t in range(jump+1, stop+1) if moves[t]), None))
        if not landed:
            break
        if uid == "net":
            require(jump+12 < stop < min(end, jump+121) and len(presses) == 1
                    and all(moves[t] == 0 and riders(frames[t], 29) == 0 for t in range(jump+2, stop+1))
                    and net_contact(points[stop][1]) and int(frames[stop]["KEYS"][9]) >> 16 in range(30, 35)
                    and not int(frames[stop]["KEYS"][1]) & JUMP, "Missing net catch")
            receipts[uid] = dict(jump=jump, catch=stop)
            continue
        require(jump+30 < stop < end and len(presses) <= 2, f"Bad bridge timing {uid}")
        if report["revision"] >= 8 and uid not in FOOTING:
            require(len(presses) == 2 and jump+24 <= presses[1] < jump+50
                    and jump < report["press_sources"][presses[1]] < presses[1]
                    and moves[presses[1]] == 0 and (presses[1], 2) in axes
                    and int(frames[presses[1]]["KEYS"][9]) >> 16 == 21
                    and points[presses[1]][1][2] > points[jump][1][2]+2,
                    f"Unbound bridge glide #{uid}")
        if uid in FOOTING:
            require(all(moves[t] == 1 and math.dist(points[t][1], FOOTING[uid]) < 1
                        and not any((riders(frames[t], u) or 0) & 2 for u in (*POSTS, *LOWER))
                        for t in range(stop-2, stop+1)), f"Missing static support {uid}")
            receipts[uid] = dict(jump=jump, settled=stop)
            continue
        board = next((t for t in range(jump, stop+1) if riders(frames[t], uid) == 2), None)
        spec = INIT_EDGE[uid]
        init = [t for t, actor, *edge in report["platform_edges"] if actor == uid and tuple(edge) == spec]
        require(board and jump+30 < board <= stop-4 and riders(frames[board-1], uid) == 0
                and len(init) == 1 and init[0] < board and moves[board+1] == 24
                and all(moves[t] == 0 for t in range(jump+2, board+1))
                and all(moves[t] == 25 for t in range(board+2, stop+1))
                and all(riders(frames[t], uid) == 2 and uid in crossing_decks(frames[t])
                        and math.dist(points[t][1], crossing_decks(frames[t])[uid]) < 4
                        for t in range(board, stop+1)), f"Unproven bridge support #{uid}")
        receipts[uid] = dict(init=init[0], jump=jump, board=board, settled=stop)
        if uid == 29:
            require(report["ferry_latch"] == [(board+1, 2)] and math.dist(crossing_decks(frames[board])[29], LOWER[29]) < 1,
                    "Missing seat-2 #29 latch")
    if "post" in receipts:
        board, jump = receipts[29]["board"], receipts["post"]["jump"]
        a, b = (crossing_decks(frames[t])[29] for t in (board, jump-1))
        require(math.dist(a, LOWER[29]) < 1 and math.dist(b[:2], DOCK_END) < 1
                and set(range(board+2, jump+1)) <= set(report["ferry_steps"]), "Incomplete #29 ride")


def pontoon_transfers(keys, axes, steps, arrival, report):
    """Require native boarding, not a pilot event or a predicted deck height."""
    events = report["crossing"]
    require([(stage, uid) for _, stage, uid, _ in events[:4]] ==
            [("jump", 26), ("ride", 26), ("jump", 27), ("ride", 27)], "Missing pontoon crossing")
    for i, uid in enumerate(POSTS):
        launch, land = (e[0] for e in events[i*2:i*2+2])
        support = set(report["plank_support"][uid])
        require(launch+45 < land < arrival
                and any(edge[1:] == (uid, 19, 24, 0, 1, 2) and edge[0] < land
                        for edge in report["platform_edges"])
                and all(t in support for t in range(land-2, land+1))
                and all((t, 2) in steps for t in range(launch, land+1))
                and any(keys[t][1] & JUMP and (t, 2) in axes for t in range(launch+1, launch+13)),
                f"Missing bound P2 landing on #{uid}")


def controls(trace, frames, points, pilot, uid, arrival, report):
    keys = {t: tuple(map(int, f["KEYS"][:4])) for t, f in frames.items()}
    target = SWITCH[uid]
    require(pilot.target == uid and pilot.arrived and 0 <= pilot.arrived-arrival < 3,
            "Pilot did not see the selected link")
    if report["revision"] >= 3:
        gate, ai = report["grille"], report["grille_ai"]
        jump = next((t for t, stage, u, _ in report["entrance"] if stage == "jump" and u == 22), None)
        require(jump and gate["first_fire"] and ai["accepted"] and ai["first_position"] and
                gate["first_lift"] and gate["first_clear"] and gate["crossing"] and
                gate["first_fire"] <= ai["accepted"][0] <= ai["first_position"] <= gate["first_lift"]
                <= gate["first_clear"] <= jump < gate["crossing"][0] < arrival,
                "Missing gear hit, grille lift or crossing")
        cross, pos, height = gate["crossing"]
        require(height and height > pos[2]+2 and 4833 < pos[1] < 4842
                and all(not d and (not a or report["revision"] >= 5)
                        and (not c or (START < t <= jump+15 and not c & ~(15 | FIRE)
                        and math.dist(points[t][2], GEAR) < 40))
                        for t, (a, _, c, d) in keys.items() if t <= arrival),
                "Uncleared grille or unrelated support input")
        for barrel in (22, 20):
            ride = report["decks"].get(barrel, {}).get("ride")
            require(ride and cross < ride[0] < ride[1] < arrival, f"No native ride on #{barrel}")
            cross = ride[1]
    else:
        require(all(not (a or c or d) for a, _, c, d in list(keys.values())[:arrival]),
                "Non-P2 input before arrival")
    # AI may see the hero after this tick's mechanics. The exact strict
    # comparison is in I1; the preceding publication is one step earlier.
    before = points[arrival-1]
    report["contact_distances"] = [math.dist(p, target) for p in before]
    require(math.dist(before[1], target) < 6 and math.dist(points[START][1], target) > 7
            and all(math.dist(points[t][i], target) >= 5
                    for t in range(START, arrival) for i in (0, 2, 3)),
            "Not an isolated P2 approach")
    require(pilot.release and pilot.release+4*PERIOD <= len(frames), "Missing control recovery window")
    life = [r for r in rows(trace.with_suffix(".life.log")) if r[0] in ("DEATH", "WIPE", "UNOWNED")]
    require(not life, "Interrupted native life")
    leases, steps, axes = bound_motion(trace, frames, points, keys, arrival, report)
    if report["revision"] >= 6:
        pontoon_transfers(keys, axes, steps, arrival, report)
    if report["revision"] >= 7:
        bridge_checks(trace, frames, points, axes, arrival, report, complete=True)
    if report["revision"] >= 3:
        require(any(lease == leases[3] and 0 <= ai["accepted"][0]-launch <= 90 and
                    any(keys[t][2] & FIRE and (t, 3) in steps and math.dist(points[t][2], GEAR) < 14
                        for t in range(max(START, launch-16), launch+1))
                    for launch, lease in gate["shots"]), "Missing leased P3 gear shot")
    approach = range(START+1, arrival)
    require(all(math.dist(points[t-1][1], points[t][1]) < 3 for t in approach)
            and sum(keys[t][1] & 15 != 0 and (t, 2) in steps and (t, 2) in axes
                    and math.dist(points[t][1], target) < math.dist(points[t-1][1], target)-.02
                    for t in range(max(START+1, arrival-60), arrival)) >= 8,
            "No continuous input-driven P2 approach")
    probes = report["controls"] = {}
    for seat in SEATS:
        i = seat-1
        start = pilot.release+i*PERIOD
        window = range(start+1, start+PERIOD+1)
        held = [t for t in window if keys[t][i]]
        require(len(held) >= 12 and held == list(range(held[0], held[-1]+1))
                and held[-1] < start+PERIOD-5 and all(keys[t][i] == PROBES[i] for t in held)
                and all(frames[t]["SCENE"] == frames[t]["EGATE"] == ["0"]
                        and not any(keys[t][j] for j in range(4) if j != i) for t in window),
                f"P{seat} missing isolated control pulse")
        base = points[held[0]-1]
        end = points[held[-1]]
        moved = [math.dist(a[:2], b[:2]) for a, b in zip(base, end)]
        dx, dy = ((0, -1), (1, 0), (0, 1), (-1, 0))[i]
        forward = (end[i][0]-base[i][0])*dx + (end[i][1]-base[i][1])*dy
        probes[seat] = dict(start=held[0], end=held[-1], travel=moved, forward=forward)
        require(forward > .5 and max(moved[:i]+moved[i+1:]) < .3
                and all(math.dist(points[t-1][i], points[t][i]) < 1 for t in held)
                and sum((t, seat) in axes and (seat == 1 or (t, seat) in steps)
                        and math.dist(points[t-1][i][:2], points[t][i][:2]) > .01 for t in held) >= 6,
                f"P{seat} did not independently resume movement")


def check_inputs(folder, frames, commands, owners, report):
    revision = report["revision"]
    polls = mailboxes(folder, len(frames), complete=True)
    commits = relay_samples(folder, owners)
    bridge = revision >= 6 and report.get("crossing")
    received = None
    if bridge:
        writes = {seat: deque() for seat in SEATS}
        # A final, unframed P1 poll can follow the last WORLD. Only allow
        # neutral shutdown cleanup after that poll and every other read.
        last_ns = max(int(row[1]) for row in rows(folder/"native.input.log"))
        received, _ = relay_inputs(folder, owners, writes=writes, terminal=(len(frames), last_ns))
    problems, delays = [], {}
    for seat in SEATS:
        try:
            peer_check(folder, seat, frames, commands, polls, commits, revision,
                       received=received if revision >= 7 else None, delays=delays)
        except ValueError as exc:
            problems.append(f"ValueError: {exc}")
    if delays:
        report["late_samples"] = delays
    report["peer_agreement"] = not problems
    report["errors"].extend(problems)
    if bridge:
        end = report["approach_end"]
        report["press_sources"] = {t: commits[2, int(frames[t]["SAMPLES"][3])][0]
                                   for t in report["p2_jump_presses"]}
        # A later OPEN can abort the strict mailbox join. Report earlier
        # unsampled bridge ticks independently; never credit a RELEASE.
        try:
            bound = mailboxes(folder, end-1, writes=writes, paired=frames)
            for t in range(bridge[0][0], end):
                gen, seq = frames[t]["SAMPLES"][2:4]
                require(gen == owners[1] and bound.get((t, 2)) == (int(seq), int(gen), int(frames[t]["KEYS"][1])),
                        f"Unbound bridge sample at {t}")
        except ValueError as exc:
            report["errors"].append(f"ValueError: {exc}")
            if revision >= 9:
                gaps = [t for t in range(bridge[0][0], end)
                        if frames[t]["SAMPLES"][2] != owners[1] or int(frames[t]["SAMPLES"][3]) <= 0]
                if gaps:
                    report["bridge_sample_gaps"] = gaps
                    if str(exc) != f"Unbound bridge sample at {gaps[0]}":
                        report["errors"].append(f"ValueError: Unbound bridge sample at {gaps[0]}")
            return False
    return not problems


def missed_route(trace, frames, points, report, inputs_ok):
    # Never promote a movement observation to a verified transfer when a
    # socket, relay or native poll failed. Keep its failure and the raw
    # landing diagnostics together, even if a later step also fails.
    revision = report["revision"]
    if (revision < 3 or report.get("switch_edges")
            or not any(d["ride"] for d in report.get("decks", {}).values())):
        return
    if not inputs_ok:
        raw = report["unverified_motion"] = {}
        report = dict(report, decks={u: dict(d) for u, d in report["decks"].items()})
    try:
        if revision >= 5 and all(report["decks"].get(u, {}).get("ride") for u in (22, 20)):
            end = report["approach_end"]
            keys = {t: tuple(map(int, f["KEYS"][:4])) for t, f in frames.items()}
            _, steps, axes = bound_motion(trace, frames, points, keys, end, report, prefix=True)
            if inputs_ok:
                report["transfer_prefix_through"] = end-1
            if revision >= 6 and report.get("crossing"):
                if revision >= 8 and len(report["crossing"]) >= 4:
                    pontoon_transfers(keys, axes, steps, end, report)
                bridge_checks(trace, frames, points, axes, end, report, complete=False)
        movement(trace, frames, points, len(frames)+1, report)
    finally:
        if not inputs_ok:
            for name in ("follow", "departures", "passage", "ramp", "bridge_landings", "plank_support",
                         "ferry_steps"):
                if name in report:
                    raw[name] = report[name]


def inspect(folder):
    folder = Path(folder)
    report = dict(scope="direct Morb_10", passed=False, errors=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        require(isinstance(plan, dict), "Invalid route manifest")
        revision = plan.get("revision", 1)
        require(plan["level"] == MAP and plan["mode"] == "direct" and plan["players"] == 4
                and type(revision) is int and revision in WATCHES
                and plan["watch"] == WATCHES[revision]
                and plan["sna"] == retail.SHA256 and plan["axis"] == AXIS
                and re.fullmatch("[0-9a-f]{64}", plan["host"]) and type(plan["ticks"]) is int
                and 360 <= plan["ticks"] <= 18000, "Invalid route manifest")
        frames = host_frames(folder)
        points = {t: pose(f) for t, f in frames.items()}
        traces = list(folder.glob("*.trace"))
        report.update(revision=revision, ticks=len(frames), visits=len(traces),
                      first=points[1], last=points[len(frames)],
                      p2_health=[(t, value, points[t][1])
                                 for t, value in changes((t, hp(f)[1]) for t, f in frames.items())],
                      life=changes((t, f["LIFE"][0]) for t, f in frames.items()),
                      scenes=changes((t, (f["SCENE"], f["EGATE"])) for t, f in frames.items()),
                      switches=changes((t, switches(f)) for t, f in frames.items()))
        pilot = Pilot(revision)
        commands = {0: (0,)*4}
        for t in range(3, len(frames), 3):
            commands[t] = pilot.inputs(t, frames[t])
        if pilot.entrance:
            report["entrance"] = pilot.entrance.events
        if pilot.passenger:
            report["passenger"] = pilot.passenger.events
        if pilot.crossing:
            report["crossing"] = pilot.crossing.events
        report.update(leg=pilot.leg, attempts=pilot.attempts, release=pilot.release,
                      closest={u: min((math.dist(xyz[1], pos), t) for t, xyz in points.items()
                                      if not pilot.arrived or t < pilot.arrived)
                               for u, pos in SWITCH.items()})
        if pilot.pipe:
            report["pipe_cues"] = dict(carry=pilot.carry, powered=pilot.powered, detach=pilot.pipe.detach,
                                       ejected=pilot.pipe.ejected, free=pilot.pipe.free, aim=pilot.pipe.aim)
        require(len(traces) == 1 and len(frames) == plan["ticks"], "Restart or short capture")
        trace = traces[0]
        owners = frames[1]["OWNERS"]
        require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0, "Invalid owners")
        try:
            uid, arrival = native(trace, points, report, frames)
        except ValueError as exc:
            # A missed entrance still needs all four peer/relay checks.
            report["errors"].append(f"ValueError: {exc}")
        inputs_ok = check_inputs(folder, frames, commands, owners, report)
        if report["errors"]:
            missed_route(trace, frames, points, report, inputs_ok)
            return report
        controls(trace, frames, points, pilot, uid, arrival, report)
        require(not (folder/"failure.txt").exists(), "Host recording failed")
        report["passed"] = True
    except (OSError, ValueError, TypeError, IndexError, KeyError, StopIteration, struct.error) as exc:
        report["errors"].append(f"{type(exc).__name__}: {exc}")
    return report


def audit(folder):
    report = inspect(folder)
    require(report["passed"], "; ".join(report["errors"]))
    return report


def record(ticks=TICKS):
    require(360 <= ticks <= 18000, "Use 360..18000 ticks")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-morb-", dir=base))
    print("Evidence", folder, flush=True)
    try:
        layout()
        plan = dict(level=MAP, mode="direct", players=4, host=host_hash(HOST), ticks=ticks,
                    sna=retail.SHA256, axis=AXIS, watch=WATCH, revision=REVISION)
        (folder/"route.json").write_text(json.dumps(plan, indent=2))
        env = {k: v for k, v in os.environ.items()
               if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
        with tempfile.TemporaryDirectory(prefix="oso-morb-") as tmp:
            work = Path(tmp)
            env.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH=WATCH, OSO_MAP_LOG="1",
                       OSO_SHOT_LOG=str(folder/"shot.log"),
                       OSO_INPUT_AUDIT=str(folder), OSO_ENTRY_TRACE="1")
            try:
                with patch.dict(os.environ, env, clear=True):
                    asyncio.run(asyncio.wait_for(session(work, folder, ticks), 120+ticks/15))
            finally:
                for name in ("game.log", "maps.txt", "entry-update.log", "checkpoint.log", "checkpoint.txt",
                             "transition.txt", "wipe.txt", "campaign-rules-error.txt", "world.txt"):
                    if name == "world.txt" and any(folder.glob("*.world.log")):
                        continue
                    if (work/name).is_file():
                        shutil.copyfile(work/name, folder/name)
        require(host_hash(HOST) == plan["host"], "Host changed during diagnostic")
    except BaseException as exc:
        (folder/"failure.txt").write_text(f"{type(exc).__name__}: {exc}\n", encoding="utf-8")
        raise
    finally:
        (folder/"diagnostic.json").write_text(json.dumps(inspect(folder), indent=2), encoding="utf-8")
    return folder


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", type=Path)
    parser.add_argument("--ticks", type=int, default=TICKS)
    args = parser.parse_args()
    if args.record:
        folder = record(args.ticks)
        report = json.loads((folder/"diagnostic.json").read_bytes())
    else:
        report = inspect(args.capture)
    print(json.dumps(report, indent=2))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
