"""Direct Earth_20 diagnostic. Only --record starts a loopback host.

python -B -m qa.earth_board --preflight
python -B -m qa.earth_board --record [--ticks 3300]
python -B -m qa.earth_board --record --onward [--ticks 6600]
python -B -m qa.earth_board --audit buildlogs/evidence/diagnostic-earth-...
"""
import argparse
import asyncio
from collections import defaultdict, deque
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

from campaign.compile_events import parse_trace
from net import host
from net.client import Client
from net.protocol import frame_key
from qa.astro_route import INPUT_LIFETIME, RELEASE_AFTER, mailboxes, story_poll
from qa.earned_drop import intersections, triangles
from qa.ending_handoff import DIAGNOSTIC, ROOT, digest, require
from qa.grapple_script import KNOWN, read_level
from qa.learn30_route import steer
from qa.projectile_heading import MODEL, bearing, error, facing
from qa.rodeo_mushroom import rider_mask
from qa.shell_flight import rows
from qa.ski_ride import HEADING, JUMP, active, entity, xyz
from world import earth_profiles as retail
from world.lum_inventory import actors


MAP, UID = "Earth_20", 22
SNA = "Earth_20/Earth_20.sna"
LABELS = ["plate_forme", "IVP_plateforme"]
MARK = "Direct Earth_20 #22 diagnostic only. No campaign or earned progress.\n"
SPAWN = (-15472.3047, 3377.64819, -7286.13135)
LEDGE = (-15488.89, 3384.25, -7286.25)
STATION = (-15605.682, 3383.14, -7298.445)  # I7: d3 waypoint - 0.2
START, OBSERVE = 195, 84
LEGACY, RUNNER = "earth-ivp-1", "earth-ivp-2"
DECK, REVISION = "earth-ivp-3", "earth-ivp-4"
ONWARD, WALL = "earth-ivp-5", "earth-ivp-6"
TURN = "earth-ivp-7"
WALL_ROUTES = (WALL, TURN)
# Diagnostic only: the matched #91 -> #92 -> #22 and #93 -> #94 -> #48
# activation paths. The helpers are never passenger or wall-hit witnesses.
ENABLE_IDS = ("91", "92", "93", "94")
PROBE_WATCH = ",".join(("22", "48", *ENABLE_IDS))
ONWARD_ROUTES = (ONWARD, *WALL_ROUTES)
STRIP_ROUTES = (REVISION, *ONWARD_ROUTES)
DECK_ROUTES = (DECK, *STRIP_ROUTES)
SUBSCRIBE_AT, READY_AT = 24, 174
SOLO = ["1", "0", "0", "0"]
PATROL = ["uhnam", "ARG_Chenille_Re"]
DOOR = (-15480.27539, 3383.76196, -7286.40674)
FAR_SIDE = -15481.2  # beyond west edge of 0x5716c, onto 0x57078
DOOR_LABELS = ["matos_terre", "SUN_Porte_Simpl"]
MARKERS = {84: (-15488.5986, 3384.29712, -7286.10498),
           80: (-15579.67285, 3382.32446, -7294.67773),
           81: (-15513.08887, 3443.91187, -7331.76367)}
# Leave the moving IVP to the west of its track. The walkable ledge
# ends before #22's d4 (which is also #23's d3).
EXIT_Y = 3437.5
EXIT_FOOT = (-15515.95, 3444.35, -7332.885)
DEST = (-15512.23145, 3454.15479, -7332.76172)
PAUSE_AT = (-15513.0166, 3407.65234, -7323.02051)  # #48, d14
WALL_LABELS = ["matos_terre", "OLD_mur_a_eclat"]
FIRE, TURN_Y = 32, 3396.25
# V6 timed out at +20; r637de5e first met the same 12-degree gate
# at +21. Allow one more If4 interval, still before the I9 stop.
TURN_LIMITS = {WALL: (20, 3398), TURN: (28, 3398.5)}
PULSE, INTERVAL, COUNT = 9, 36, 3
WALL_WINDOW = (COUNT-1)*INTERVAL+PULSE+INPUT_LIFETIME
OWNERS = ["1", "2", "0", "0"]
SUBSCRIBE = (b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\n"
             b"KEYS\nHEALTH\nSCENES\nGATES\nHEADING\nPLATFORMS\nRIDERS\n")
FEED = ("LIFE", "MAXHP", "SCENE", "EGATE", "KEYS", "ACTIVE", "SAMPLE",
        "STATE", "PLATFORM", "WORLD")
WATCH = "22"
SON = "eCond_HierIsSonOfActor"
FIX = "eProc_FixePositionPerso"
SPEED = "eProc_ImposeAbsoluteSpeed"
LOCK = "eProc_SetPersoAbsolutePosition"
BOARD = [(1, SON, 1), (1, "eProc_SendMusicRequest", -1), (1, FIX, -1),
         (1, "eProc_ChangeOneCustomBit", -1), (1, "eProc_SetBrainComputeFrequency", -1),
         (1, "eProc_ChangeMyComport", -1)]


def player(f, seat):
    return tuple(map(float, f["STATE"][:3] if seat == 1 else f["STATE"][4:7]))


def packet(seq, key, src, axis):
    return f"INPUTT {seq} {key} {src}" + (f" {axis}" if axis else "")


def track(data):
    """Follow #22's actual d5 links from d3 to d4 in the verified PC image."""
    word, ptr = retail.cage_readers(data)

    def fields(i):
        return ptr(retail.Script(data, retail.ACTORS[i][1:6], 9, 69, 16).mem+4)

    buf = fields(0)
    target = struct.unpack_from("<3f", data, ptr(ptr(buf+60)+36)+4)
    wall = retail.Script(data, (0xc5d1, 48, 15, 25, "MurAEclater1"), 5, 8, 2)
    ivp = retail.Script(data, retail.ACTORS[0][1:6], 9, 69, 16)
    require(math.dist(target, PAUSE_AT) < .002 and ptr(buf+60) == ptr(0xc5d1+12)
            and word(buf+64) == 5 and word(ptr(wall.mem+8)) == 3
            and retail.node(data, ivp.rule(9)+14*8) == (6, 28, wall.target(4))
            and all(retail.node(data, wall.rule(i)+5*8) == (4, 3, 205)
                    and retail.node(data, wall.rule(i)+k*8) == (3 if i == 4 else 4, 4, 139)
                    for i, k in ((2, 21), (3, 21), (4, 12))), "Unexpected IVP wall gate")
    graph, end = ptr(buf+20), ptr(buf+16)
    node = ptr(graph)
    require(word(graph+8) == 23 and ptr(node+12) == ptr(buf+12)
            and end == ptr(fields(1)+12), "Unexpected IVP endpoints")
    points = []
    for i in range(14):
        wp = ptr(node+12)
        points.append(struct.unpack_from("<3f", data, wp))
        if i < 13:
            link = ptr(node+32)
            require(word(node+40) == 1 and ptr(link+12) == ptr(node)
                    and word(link+16) == (2 if i == 12 else 1), "Wrong IVP link")
            node = ptr(link+12)
    require(wp == end and math.dist(points[-1], DEST) < .002, "Unexpected IVP destination")
    return points


def layout():
    base = retail.levels()
    require(retail.generate(base) == Path(retail.__file__).with_name(
        "oso_earth_sites.h").read_text(encoding="ascii"), "P115 site mismatch")
    data = read_level(base, SNA, retail.DIGESTS)
    word, ptr = retail.cage_readers(data)
    script = retail.Script(data, retail.ACTORS[0][1:6], 9, 69, 16)
    x, y, z = struct.unpack_from("<3f", data, ptr(ptr(script.mem+4)+12))
    require(math.dist((x, y, z-.2), STATION) < .002, "Unexpected IVP station")
    roster = {a.uid: a for a in actors(data)[0]}
    for uid, target in {50: DOOR, **MARKERS}.items():
        point = struct.unpack_from("<3f", data, ptr(ptr(roster[uid].std+12)+36)+4)
        require(math.dist(point, target) < .002, f"Wrong installed #{uid}")
    floors = []
    for ipo in (0x26954, 0x2980c, 0x281b4, 0x29a14, 0x283bc, 0x26d64, 0x27174, 0x28ce0, 0x25504):
        for identity, points, normal in triangles(data, ptr, ipo):
            elem, index = identity
            name = {0x3b528: "spawn", 0x5716c: "throat", 0x57078: "deck" if index < 4 else "shelf",
                    0x47bb0: "runup" if index in (1, 2) else "drop",
                    0x58734: "pit", 0x49f90: "wall_pit", 0x3e064: "strip",
                    0x405e4: "ramp", 0x3e18c: "bank", 0x50990: "ledge81",
                    0x2bccc: "wall48_pit"}.get(elem)
            if name and normal[2] > .75:
                lethal = name in ("pit", "wall_pit", "strip", "wall48_pit")
                material = ptr(elem)+12
                require(word(material) == 0xffffffff if name in ("throat", "ramp", "bank") else
                        word(ptr(material)) >> 16 == (0x800 if lethal else 4),
                        f"Unexpected {name} material")
                floors.append((name, points, normal))
    track(data)
    require(on_ledge(floors, EXIT_FOOT), "Wrong dismount floor")
    return floors


def on_ledge(floors, point):
    x, y, z = point
    return (math.dist(point, EXIT_FOOT) < 2.4 and
            any(name == "ledge81" for _, name, _ in
                intersections(floors, (x, y, z+.15), (x, y, z-.15))))


def preflight(exe):
    layout()
    image = exe.read_bytes()
    require(all(row[5].encode("ascii")+b"\0" in image for row in retail.ACTORS),
            "Missing P115 fixed actor names in release host")
    return sha256(image).hexdigest()


# Floor triangles 0x57078 -> 0x47bb0:1,2. Grab 0x47c8c (0x40),
# traverse south and leave above 0x47bb0:0,3. The lower brown surfaces
# 0x58734, 0x49f90 and 0x3e064 are 0x800, not a walkable shortcut.
COURSE = (
    ("lip", -15489.98, 3386.65, -7286.26),
    ("shelf", -15497.4, 3395.25, -7287.74),
    ("runup", -15511.65, 3394.6, -7287.75),
    ("wall", -15524.5, 3391.3, -7284),
    ("traverse", -15523, 3379.6, -7285),
    ("drop", -15522.3, 3372.6, -7291.1),
    ("neck", -15522.25, 3358, -7291.65),
    ("bend", -15521.7, 3334.7, -7292.4),
    ("step", -15536.8, 3334.2, -7291.9),
    ("top", -15546, 3334.3, -7289.9),
    ("turn", -15555.45, 3334.8, -7289.9),
    ("gap", -15555.45, 3349.6, -7291.1),
    ("bank", -15555.65, 3366.2, -7293.1),
    ("corner", -15555.9, 3382.55, -7293.9),
    ("marker", -15579.65, 3382.4, -7296.3),
    ("rim", -15595.9, 3383.1, -7299.55),
    ("board", *STATION),
)
# Use the north half of deck triangles 0x57078:4/5. In the first trace
# #35 swept across the southern edge at floor height during the approach.
LANDING = (-15498.15, 3396.65, -7287.74)
# 0x405e4 ends near Y=3351.15. Aim through the lip to the west half
# of 0x3e18c: its diagonal leading edge is closer there.
LAUNCH_Y = 3350.42
BANK = (-15556.35, 3366.2)


def present(f):
    # STATE repeats P1 for an empty slot. Only OWNERS / the relay's
    # independently derived ACTIVE identify a guest.
    return f["OWNERS"] == OWNERS if "OWNERS" in f else f["ACTIVE"] == ["3"]


class Pilot:
    """One bounded attempt, driven solely by completed peer frames."""

    def __init__(self, revision=REVISION):
        self.revision = revision
        self.axis = HEADING
        self.gate = {}
        self.ack_axes = {}
        self.join = self.subscribed = None
        self.contact = None
        self.turn = self.volley = None
        self.leg = 0
        self.since = START
        self.reached, self.jumps = {}, {}
        self.stop = self.previous = self.probe = None
        self.side = 4
        self.last = 0
        self.ready = 0

    def halt(self, t, reason, pos):
        self.stop = t, reason, pos
        return 0

    def aim(self, pos, a, b):
        x, y = pos[:2]
        self.axis = 1 + round(math.atan2(y-b, x-a)*65536/math.tau) % 65536
        return 1

    def opening(self, t, f, pos):
        # #63's one-second pulse is already running during #60's intro.
        # P2 has an independent pad. Waiting for P1's handback misses #50.
        x, y, z = pos
        door = entity(f, 50)
        if not active(door, DOOR_LABELS) or abs(z-SPAWN[2]) > .6:
            return self.halt(t, "invalid_entry", pos)
        lift = xyz(door)[2]-DOOR[2]
        if x < DOOR[0]:
            self.gate.setdefault("plane", (t, pos, lift))
        if x < FAR_SIDE:
            self.gate.setdefault("clear", (t, pos))
        if "clear" not in self.gate and t >= 66 and lift < .1:
            return self.halt(t, "missed_door_50", pos)
        if x <= -15485.2:
            self.gate.setdefault("brake", (t, pos))
        if "brake" in self.gate:
            return 0
        # Cut around the inside corner of 0x3b46c without sliding along
        # its south face. Carry full UP through the turn; change only the
        # timed camera axis so keyboard inertia doesn't brake the runner.
        if y < 3381.02 and "turn" not in self.gate:
            a, b = -15474.77, 3382.22
        else:
            self.gate.setdefault("turn", (t, pos))
            if x > -15475.45:
                a, b = -15476.15, 3382.94
            elif x > -15478.8:
                a, b = -15480.55, 3383.25
            else:
                a, b = -15486.4, 3384.15
        return self.aim(pos, a, b)

    def wall_control(self, t, f, pos, q):
        # Only on the deep northbound approach. No turning during I9:
        # #22 stops making If4 corrections while waiting for #48.
        if self.volley and t-self.volley >= COUNT*INTERVAL:
            return 0
        x, y, z = q
        if not (abs(x+15510) < 1 and TURN_Y <= y < 3405 and -7326 < z < -7324):
            return 0
        wall = entity(f, 48)
        if not active(wall, WALL_LABELS) or math.dist(xyz(wall), PAUSE_AT) > .1:
            return 0
        if not self.volley:
            self.turn = self.turn or t
            yaw = int(f["KEYS"][5])
            ticks, limit_y = TURN_LIMITS[self.revision]
            if t-self.turn >= ticks or y >= limit_y:
                return self.halt(t, "missed_wall_aim", pos)
            if not yaw or error(facing(yaw), bearing(pos, PAUSE_AT)) > 12:
                return self.aim(pos, *PAUSE_AT[:2])
            self.volley = t
        return FIRE if (t-self.volley) % INTERVAL < PULSE else 0

    def onward(self, t, f, pos, old):
        """One jump off the last northbound span. Never steer to rescue an early drop."""
        rider = rider_mask(f, UID)
        jump = self.jumps.get("exit")
        if not jump:
            if rider != 2 or not active(entity(f, UID), LABELS):
                return self.halt(t, "lost_ride", pos)
            x, y, z = xyz(entity(f, UID))
            if t <= self.contact+OBSERVE+1:
                return 0
            if y < EXIT_Y:
                return self.wall_control(t, f, pos, (x, y, z)) if self.revision in WALL_ROUTES else 0
            if not (abs(x+15512) < 1.5 and y < EXIT_Y+.35 and -7333 < z < -7329):
                return self.halt(t, "missed_exit", pos)
            jump = self.jumps["exit"] = {"request": t}
        if int(f["KEYS"][1]) & JUMP:
            jump.setdefault("down", t)
        elif "down" in jump:
            jump.setdefault("up", t)
        if "down" not in jump and t-jump["request"] >= 12:
            return self.halt(t, "no_echo_exit", pos)
        elapsed = t-jump.get("down", t)
        if rider == 0:
            jump.setdefault("free", t)
        elif rider != 2 or "free" in jump or elapsed > 8:
            return self.halt(t, "failed_release", pos)
        if elapsed >= 96:
            return self.halt(t, "observe_floor", pos)
        if pos[2] < EXIT_FOOT[2]-2:
            return self.halt(t, "below_ledge", pos)
        coast = tuple(a+6*(a-b) for a, b in zip(pos[:2], old[:2]))
        if math.dist(coast, EXIT_FOOT[:2]) < .65 or math.dist(pos[:2], EXIT_FOOT[:2]) < .55:
            jump.setdefault("brake", t)
        drive = 0 if "brake" in jump else self.aim(pos, *EXIT_FOOT[:2])
        return drive | (JUMP if elapsed < 17 else 0)

    def step(self, t, f):
        pos = player(f, 2)
        old, self.previous = self.previous or pos, pos
        self.axis = HEADING
        if self.stop or (t < START and self.revision == LEGACY):
            return 0
        if f["LIFE"][0] != "0" or f["SCENE"] != ["0"] or f["EGATE"] != ["0"]:
            return self.halt(t, "control_lost", pos)
        if self.revision in DECK_ROUTES:
            if not present(f):
                if self.join or t >= START-12:
                    return self.halt(t, "missing_guest", None)
                return 0
            self.join = self.join or t
            if int(f["KEYS"][9]) >> 16 == 143 or int(f["WORLD"][1]) <= 0:
                return self.halt(t, "terminal_guest", pos)
            if t < START:
                if t <= READY_AT or math.dist(pos, LEDGE) > .1:
                    return self.halt(t, "wrong_join", pos)
                return 0
        if self.revision in ONWARD_ROUTES and (self.contact or rider_mask(f, UID)):
            self.contact = self.contact or t
            return self.onward(t, f, pos, old)
        if rider_mask(f, UID):
            self.contact = t
            return self.halt(t, "contact", pos)
        if t < START:
            return self.opening(t, f, pos)
        actor = entity(f, UID)
        staged = (active(actor, LABELS) and rider_mask(f, UID) == 0
                  and math.dist(xyz(actor), STATION) < .18)
        self.ready = self.ready+1 if staged else 0
        x, y, z = pos
        key, clip = int(f["KEYS"][1]), int(f["KEYS"][9]) >> 16
        ground = clip in (0, 1, 2, 3, 215) and abs(z-old[2]) < .06
        while True:
            name, a, b, h = COURSE[self.leg]
            if self.revision in DECK_ROUTES and name == "shelf":
                a, b, h = LANDING
            if self.revision in STRIP_ROUTES and name == "bank":
                a, b = BANK
            age = t-self.since
            if age > (540 if name == "traverse" else 360) or z < h-5:
                return self.halt(t, "blocked_"+name, pos)
            gap = math.hypot(x-a, y-b)
            if self.revision in STRIP_ROUTES and name == "gap":
                if y < LAUNCH_Y:
                    return self.aim(pos, *BANK)
                if not ground or abs(z-h) > .35 or abs(x-BANK[0]) > 1.1 or y > LAUNCH_Y+.3:
                    return self.halt(t, "missed_strip_lip", pos)
            elif name == "traverse":
                # Local plane-2 horizontal sign follows the native camera.
                # Learn it once from observed Y travel; UP is local +Z.
                if y > b:
                    if not self.probe or key & 12 != self.side:
                        self.probe = t, y
                    if t-self.probe[0] >= 13:
                        if y > self.probe[1]+.2:
                            self.side ^= 12
                        self.probe = t, y
                    return self.side | (1 if z < h-1 else 2 if z > h+1 else 0)
            elif name == "wall" and clip in range(30, 43) and x < -15521:
                pass
            elif name in ("shelf", "wall", "drop", "top", "bank", "board"):
                if name == "board":
                    # I5 ramps transparency 0..255 by 3 before I6 arms.
                    if self.ready < 90:
                        if name in self.jumps:
                            return self.halt(t, "station_lost", pos)
                        return 0
                    a, b = xyz(actor)[:2]
                if name == "board" or name == "wall" or not (
                        ground and age > 28 and gap < 2.4 and abs(z-h) < 1.2):
                    leap = self.jumps.setdefault(name, {"request": t})
                    if key & JUMP:
                        leap.setdefault("down", t)
                    elif "down" in leap:
                        leap.setdefault("up", t)
                    if "down" not in leap and t-leap["request"] >= 12:
                        return self.halt(t, "no_echo_"+name, pos)
                    elapsed = t-leap.get("down", t)
                    coast = x+7*(x-old[0]), y+7*(y-old[1])
                    bank = self.revision in STRIP_ROUTES and name == "bank"
                    continuous = bank or (self.revision in DECK_ROUTES and name == "shelf")
                    drive = self.aim(pos, a, b) if continuous else steer(pos, (a, b))
                    if name != "wall" and (gap < .65 or math.dist(coast, (a, b)) < .65):
                        drive = 0
                    hover = name in ("shelf", "wall", "bank", "board") and gap > 1.8
                    # In 4g5mdt2p hover echoed at +38 on the strip but
                    # +39 on the shelf, with much slower initial descent.
                    start, end = (38, 148) if bank else (37, 127)
                    held = elapsed < 17 or hover and "up" in leap and start <= elapsed < end
                    return drive | (JUMP if held else 0)
            elif gap > (.48 if name == "lip" else .72 if name in ("runup", "gap", "rim") else 1.1):
                if self.revision in DECK_ROUTES and name in ("lip", "runup"):
                    return self.aim(pos, a, b)
                return steer(pos, (a, b))
            elif not ground or abs(z-h) > 1.35:
                return 0
            self.reached[name] = t, pos
            self.leg += 1
            self.since = t

    def command(self, seat, t, f, budget):
        # Both sockets observe the stop, so the final samples can drain
        # before the host closes, even when the frame budget is longer.
        drive = self.step(t, f)
        if self.revision in DECK_ROUTES and seat == 2:
            # First heartbeat makes the already subscribed socket ready.
            # No timed gameplay sample can reference an unpaired WORLD.
            if t == READY_AT and not self.stop and math.dist(player(f, 1), LEDGE) < .05:
                return 0, 0, 0
            if t < READY_AT or not present(f):
                return None
        mask = drive if seat == 2 else 0
        edge, self.last = mask != self.last, mask
        end = min(budget, self.stop[0]+OBSERVE) if self.stop else budget
        if t < end-3 and (edge or t % 3 == 0):
            return mask, t, self.axis if seat == 2 else 0

    def summary(self):
        target = COURSE[self.leg][0]
        if self.revision in ONWARD_ROUTES and self.contact:
            target = "ledge81" if "exit" in self.jumps else "ride22"
        if self.stop and self.stop[0] < START:
            target = "deck_join" if self.revision in DECK_ROUTES else "door_50"
        return dict(target=target, door=self.gate, join=self.join, reached=self.reached,
                    jumps=self.jumps, stop=self.stop, last=self.previous, side=self.side,
                    vacant_station_ticks=self.ready)


class GuestHeader:
    """Wall routes, P2 only. CLAIM may buffer one unpaired snapshot before TIMED."""
    def __init__(self):
        self.level = ["LEVEL", "1", MAP]
        self.pending = deque(["TIMED 1", "ROSTER 3", "NAME 1 Player 1", "NAME 2 Player 2",
                              "GENERATIONS 1 2 0 0", "HEADING 1", " ".join(self.level)])
        self.early = None

    def read(self, row):
        if self.early is None:
            self.early = row == self.level
            if self.early:
                # The relay publishes LEVEL once, before the first snapshot.
                self.pending.pop()
                self.pending = deque(("STATE", "WORLD", *self.pending))
                return
        expected = self.pending.popleft()
        if expected not in ("STATE", "WORLD"):
            require(row == expected.split(), f"Missing P2 {expected}")
            return
        tick = SUBSCRIBE_AT+1
        raw = (" ".join(row)+"\n").encode("ascii")
        require(row[:2] == [expected, str(tick)] and frame_key(raw) == (expected.encode(), tick),
                f"Invalid pre-subscription {expected}")
        if expected == "STATE":
            self.state = row[2:]
            require(self.state[3] == "0" and self.state[:3] == self.state[4:], "Paired baseline STATE")
        else:
            self.world = row[2:]
            require(self.world[1] == "-1" and self.world[3] == "0", "Occupied or truncated baseline WORLD")

    def match(self, frame):
        # Peer.send masks STATE presence for an unpaired legacy reader;
        # all coordinates and the entire WORLD must still match P1/native.
        require(frame["OWNERS"] == SOLO and frame["SAMPLES"][2:] == ["0"]*6
                and frame["KEYS"][:4] == ["0"]*4 and frame["MAXHP"][1] == "0"
                and frame["STATE"] == [*self.state[:3], "1", *self.state[4:]]
                and frame["WORLD"] == self.world, "Divergent P2 pre-subscription baseline")


async def stream(peer, folder, work, budget, subscribe, revision):
    pilot = Pilot(revision)
    header = GuestHeader() if revision in WALL_ROUTES and peer.slot == 2 else None
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        async def send(key=0, source=0, axis=0):
            peer.seq += 1
            raw = (packet(peer.seq, key, source, axis)+"\n").encode("ascii")
            peer.writer.write(raw)
            out.write(raw)
            await peer.writer.drain()

        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE)
        if peer.slot == 1:
            await send()
        frame, started = {}, False
        while True:
            try:
                raw = (await peer._line() if started or peer.slot == 2
                       else await asyncio.wait_for(peer._line(), .15))
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Replaced socket")
            out.write(raw)
            tag, stamp, *fields = raw.decode("ascii").split()
            if header and header.pending:
                header.read([tag, stamp, *fields])
                if not header.pending and not header.early:
                    header = None
                continue
            if header:
                require(stamp == str(SUBSCRIBE_AT+2) and tag == FEED[len(frame)],
                        "Expected complete P2 frame after baseline")
                if tag == "WORLD":
                    header = None
            started |= tag == "LEVEL"
            if tag in FEED:
                frame[tag] = fields
            if tag == "WORLD":
                t = int(stamp)
                command = pilot.command(peer.slot, t, frame, budget)
                if command:
                    await send(*command)
                if peer.slot == 1 and t == SUBSCRIBE_AT:
                    subscribe.set()
                if peer.slot == 2 and pilot.stop and t == pilot.stop[0]+OBSERVE:
                    (work/"stop").touch()
                frame = {}


async def session(work, folder, budget, revision):
    args = host.parse_args(["--level", MAP, "--players", "1", "--capacity", "2",
                            "--bind", "127.0.0.1", "--port", "0", "--frames", str(budget),
                            "--pause-budget", "0", "--trace-dir", str(folder), "--record-world"])
    args.on_ready = lambda port: setattr(args, "port", port)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], []
    subscribe = asyncio.Event()

    async def connect(seat):
        if seat == 2:
            await subscribe.wait()
        peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
        peers.append(peer)
        require(peer.slot == seat and peer.token, "Wrong socket claim")
        await stream(peer, folder, work, budget, subscribe, revision)

    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        tasks = [asyncio.create_task(connect(seat)) for seat in (1, 2)]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)
        await server


def inventory(folder):
    files = {}
    for path in folder.rglob("*"):
        require(not path.is_symlink(), "Redirected evidence")
        if path.is_file() and path != folder/"seal.json":
            files[path.relative_to(folder).as_posix()] = digest(path)
    return files


def plan(budget, sha, revision=REVISION, *, wall_probe=False):
    low, high = (5500, 9000) if revision in ONWARD_ROUTES else (300, 6000)
    require(type(budget) is int and low <= budget <= high and re.fullmatch("[0-9a-f]{64}", sha),
            "Invalid budget or host digest")
    require(revision in (LEGACY, RUNNER, *DECK_ROUTES), "Unknown Earth pilot")
    route = dict(pilot=revision, mode="direct", level=MAP, guest=2, uid=UID,
                 ticks=budget, host=sha, fix=KNOWN["Fix.sna"], sna=retail.DIGESTS[SNA])
    if wall_probe:
        require(revision == TURN, "Wall probe requires v7")
        route["ai_watch"] = PROBE_WATCH
    return route


def record(budget, revision=REVISION, *, wall_probe=False):
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    route = plan(budget, preflight(exe), revision, wall_probe=wall_probe)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-earth-", dir=base))
    print("Evidence", folder, flush=True)
    (folder/DIAGNOSTIC).write_text(MARK)
    (folder/"route.json").write_text(json.dumps(route, indent=2))
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-earth-") as tmp:
        work = Path(tmp)
        clean.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder), OSO_AI_WATCH=WATCH)
        if revision in WALL_ROUTES:
            clean.update(OSO_AI_WATCH=route.get("ai_watch", "22,48"), OSO_SHOT_LOG=str(folder/"shot.log"))
        try:
            with patch.dict(os.environ, clean, clear=True):
                asyncio.run(asyncio.wait_for(session(work, folder, budget, revision), 120+budget/15))
        finally:
            if (work/"game.log").is_file():
                shutil.copyfile(work/"game.log", folder/"game.log")
    require(route["host"] == digest(exe), "Host changed during capture")
    (folder/"seal.json").write_text(json.dumps(inventory(folder), indent=2, sort_keys=True))
    return folder


def timeline(path):
    frames, f = {}, {}
    with path.open("rb") as stream:
        for raw in stream:
            t = len(frames)+1
            key = frame_key(raw)
            require(key and key[1] == t, f"Bad native row or clock at {t}")
            kind = key[0].decode()
            require(kind not in f and ("STATE" not in f or kind in ("PLATFORM", "WORLD"))
                    and (kind not in ("PLATFORM", "WORLD") or "STATE" in f),
                    f"Duplicate or unpaired {kind} at {t}")
            f[kind] = raw.decode("ascii").split()[2:]
            if kind == "WORLD":
                frames[t], f = f, {}
    require(frames and not f, "Empty or partial native timeline")
    return frames


def observations(frames, revision=REVISION):
    """Unverified observations remain useful even if a companion is missing."""
    pilot = Pilot(revision)
    seen, tagged, hits, closest = 0, 0, [], None
    station = None
    for t, f in frames.items():
        pilot.step(t, f)
        actor = entity(f, UID)
        if actor and actor[1:3] == LABELS:
            seen += 1
            if station is None and math.dist(xyz(actor), STATION) < .18:
                station = t
            if present(f):
                dist = math.dist(player(f, 2), xyz(actor))
                if not closest or dist < closest[0]:
                    closest = dist, t, player(f, 2), xyz(actor)
        mask = rider_mask(f, UID)
        tagged += mask is not None
        if mask:
            hits.append((t, mask))
    guests = {t: f for t, f in frames.items() if present(f)}
    origin = player(next(iter(guests.values())), 2) if guests else None

    def plane_tick(seat):
        return next((t for t, f in frames.items() if t > 1
                     and (seat == 1 or t in guests and t-1 in guests)
                     and player(frames[t-1], seat)[0] >= DOOR[0] > player(f, seat)[0]), None)

    door = [(t, xyz(entity(f, 50))[2]) for t, f in frames.items() if active(entity(f, 50), DOOR_LABELS)]
    high = max(door, key=lambda p: p[1], default=None)
    closed = next((t for t, z in door if t > high[0] and z < DOOR[2]+.1), None) if high else None
    gate = dict(peak=high, closed=closed, p1_plane=plane_tick(1), p2_plane=plane_tick(2),
                first_p2=next(iter(guests), None),
                first_p2_key=next((t for t, f in guests.items() if int(f["KEYS"][1])), None),
                first_p2_travel=next((t for t, f in guests.items()
                                      if math.dist(player(f, 2)[:2], origin[:2]) > .05), None),
                furthest_west_before_close=min((player(f, 2)[0] for t, f in guests.items()
                                                if closed and t <= closed), default=None))
    hazards = {}
    damage = None
    for t, f in guests.items():
        pos = player(f, 2)
        for uid in range(32, 36):
            actor = entity(f, uid)
            if active(actor, PATROL):
                distance = math.dist(pos, xyz(actor))
                if uid not in hazards or distance < hazards[uid][0]:
                    hazards[uid] = distance, t, xyz(actor)
        hp = int(f["WORLD"][1])
        if not damage and t-1 in guests and hp < int(guests[t-1]["WORLD"][1]):
            door = entity(f, 50)
            damage = dict(tick=t, before=int(guests[t-1]["WORLD"][1]), after=hp, position=pos,
                          clip=int(f["KEYS"][9]) >> 16, plane_dx=round(pos[0]-DOOR[0], 5),
                          door_z=xyz(door)[2] if active(door, DOOR_LABELS) else None)
    result = dict(frames=len(frames), revision=revision, gate=gate, pilot_replay=pilot.summary(),
                  first_damage=damage, closest_patrol=hazards, visible=seen, closest=closest,
                  first_station=station, tagged=tagged, rider_ticks=len(hits), first=hits[:3], last=hits[-3:])
    if revision in WALL_ROUTES:
        result["wall_control"] = dict(turn=pilot.turn, volley=pilot.volley)
    if revision in ONWARD_ROUTES and hits:
        last = hits[-1][0]
        result["onward"] = dict(last_rider=last, platform=xyz(entity(frames[last], UID)),
                                first_free=next((t for t in range(hits[0][0]+1, len(frames)+1)
                                                 if rider_mask(frames[t], UID) == 0), None))
    return result


def party(frames, revision=REVISION):
    joined = False
    for t, f in frames.items():
        solo = revision in DECK_ROUTES and not present(f)
        if solo:
            require(not joined and t < START-12 and f["OWNERS"] == SOLO and f["WORLD"][1] == "-1"
                    and f["MAXHP"] == ["30", "0"] and f["SAMPLES"][2:4] == ["0", "0"]
                    and f["KEYS"][5] == f["KEYS"][9] == "0"
                    and player(f, 1) == player(f, 2), f"Invalid vacant P2 at {t}")
        else:
            require(present(f) and f["MAXHP"] == ["30", "30"] and 0 < int(f["WORLD"][1]) <= 30
                    and (revision not in DECK_ROUTES or t > READY_AT), f"Wrong active P2 at {t}")
            joined = True
        require(f["STATE"][3] == "1" and f["WORLD"][3] == "0"
                and f["SCENE"] == f["EGATE"] == ["0"] and f["LIFE"] == ["0", "0"]
                and 0 < int(f["WORLD"][0]) <= 30
                and f["HEADING"] == ["1"] and f["SAMPLES"][4:] == ["0"]*4
                and len(f["KEYS"]) == 12 and f["KEYS"][0] == "0" and f["KEYS"][2:4] == ["0", "0"]
                and not any(map(int, f.get("VEHICLE", ()))), f"Bad party, death or truncation at {t}")
        if revision in (LEGACY, *DECK_ROUTES) and t < START:
            require(f["KEYS"][1] == "0", "Driven during opening")
        if revision == RUNNER and t < START:
            require(f["KEYS"][1] in ("0", "1"), "Unexpected opening action")
        if t == 1:
            require(all(math.dist(player(f, s), SPAWN) < 1 for s in (1, 2)), "Wrong spawn")
        if revision == LEGACY and START-12 <= t <= START:
            require(math.dist(player(f, 2), SPAWN) < .3, "Wrong legacy P2 start")
        if t >= START:
            require(math.dist(player(f, 1), LEDGE) < .8, f"P1 moved at {t}")
        for row in f.get("PLATFORM", [])[1:]:
            uid, *axes = row.split(",")
            require(entity(f, int(uid)) is not None, f"Orphan transform at {t}")
            if axes[-1].startswith("R"):
                require(axes[-1] == "R0" or (uid == "22" and axes[-1] == "R2"),
                        f"Competing support at {t}")
            if int(uid) == UID:
                require(uid == str(UID) and len(axes) == 7 and active(entity(f, UID), LABELS),
                        f"Wrong IVP identity or missing rider tag at {t}")
                a, b = tuple(map(int, axes[:3])), tuple(map(int, axes[3:6]))
                require(all(abs(math.hypot(*v)-32767) < 4 for v in (a, b))
                        and abs(sum(x*y for x, y in zip(a, b))) < 200000, f"Bad IVP axes at {t}")


def solo_mailboxes(native, frames, commits, writes, *, neutral_window=None, late_boot=False):
    """Check all polls from tick two, including the boot heartbeat.

    Older solo journals begin with the tick-two poll. A recorded FRAME 1
    must be empty and its timestamp constrains the following poll.
    """
    framed = native[0][0] == "FRAME"
    start = 0
    if framed:
        require(len(native) > 1 and native[0][2:] == ["1"] and int(native[0][1]) > 0,
                "Invalid solo first frame")
        start = int(native[0][1])
        native = native[1:]
    initial = frames[1]
    require(initial["OWNERS"] == SOLO and initial["SAMPLES"] == ["0"]*8
            and initial["KEYS"][:4] == ["0"]*4 and initial["WORLD"][1] == "-1"
            and native[0][0] == "POLL" and native[0][2] == "1"
            and native[0][4:] == ["0", "0", "0", "OK", "0"],
            "Invalid solo mailbox startup")
    boot = int(native[0][3])
    if late_boot and commits.get((1, boot)) == (1, 0, 0):
        # audit_tick() is the relay's latest WORLD, not INPUTT's source.
        # The final pre-LEVEL heartbeat can arrive after WORLD 1. Bind
        # it between the boot writes and the first timed neutral send.
        received, recv_ns = neutral_window
        committed = next(ns for ns, _, sample in writes[1] if sample == (boot, 0, 0))
        require(commits.get((1, boot-1)) == (0, 0, 0) and received[1][boot] == (0, 0, 1)
                and received[1].get(boot+1, ())[:2] == (3, 0)
                and recv_ns[boot] < committed < int(native[0][1]) < recv_ns[boot+1]
                and frames[2]["OWNERS"] == SOLO and frames[2]["SAMPLES"] == ["0"]*8
                and frames[2]["KEYS"][:4] == ["0"]*4, "Invalid WORLD 1 heartbeat")
    else:
        require(commits.get((1, boot)) == (0, 0, 0), "Invalid solo mailbox startup")
    polls, pending, last = {}, {}, {}
    missed = None
    tick, previous, closed = 2, start, start
    for kind, ns, *fields in native:
        require(int(ns) >= previous, "Reversed native input clock")
        previous = int(ns)
        if kind == "FRAME":
            require(tick in frames and fields == [str(tick)], "Invalid native mailbox clock")
            require(list(pending) == ([1, 2] if present(frames[tick]) else [1]),
                    f"Incomplete native polls at {tick}")
            if missed and tick == missed[0]:
                require(missed[2] < previous and isinstance(pending[2], tuple)
                        and pending[2][1] == 2, "Unpaired P1 replacement")
            for seat, sample in pending.items():
                polls[tick, seat] = sample
            pending.clear()
            closed = previous
            tick += 1
        else:
            require(kind == "POLL" and len(fields) == 7, "Invalid native input record")
            seat, seq, gen, mask, age = map(int, fields[:5])
            require(seat in (1, 2) and seat not in pending, f"Unexpected native poll at {tick}")
            old_seq, old_age = last.get(seat, (None, None))
            require(not framed or fields[5] == "OK", f"Failed native poll at {tick}")
            if fields[5] == "OPEN":
                # oso_mailbox_keys increments age before testing file. On
                # failure oso_audit_input prints zeros, not a new sequence.
                # Accept only one blank parked keyboard read *inside* the
                # receive/commit interval of its next timed neutral write.
                require(neutral_window and not missed and START < tick < len(frames)
                        and fields == ["1", "0", "0", "0", "3", "OPEN", "2"]
                        and old_age == age-1 and age < INPUT_LIFETIME
                        and polls.get((tick-1, 1)) == (old_seq, 1, 0)
                        and all(frames[n]["OWNERS"] == OWNERS and math.dist(player(frames[n], 1), LEDGE) < .02
                                and frames[n]["KEYS"][0] == "0" for n in range(tick-1, tick+2))
                        and frames[tick-1]["SAMPLES"][:2] == ["1", str(old_seq)]
                        and frames[tick]["SAMPLES"][:2] == ["0", "0"]
                        and frames[tick+1]["SAMPLES"][:2] == ["1", str(old_seq+1)], "Invalid P1 open miss")
                received, recv_ns = neutral_window
                history = writes[1]
                require(len(history) >= 2 and history[0][2] == (old_seq, 1, 0)
                        and history[1][2] == (old_seq+1, 1, 0)
                        and received[1][old_seq] == (tick-age-1, 0, tick-age-1)
                        and history[0][1] == tick-age-1
                        and received[1][old_seq+1] == (tick-1, 0, tick-1)
                        and history[1][1] == tick-1
                        and closed < recv_ns[old_seq+1] < previous < history[1][0], "Unbound P1 replacement")
                missed = tick, old_seq+1, history[1][0]
                last[1] = old_seq, age
                pending[1] = "NEUTRAL_OPEN"
                continue
            if seat == 1 and missed and tick == missed[0]+1:
                require((seq, gen, mask, age, fields[5]) == (missed[1], 1, 0, 0, "OK"),
                        "Missing fresh P1 recovery")
            require(age == (old_age+1 if seq == old_seq else 0), f"Wrong P{seat} poll age at {tick}")
            last[seat] = seq, age
            pending[seat] = story_poll(writes, previous, tick, seat, seq, gen, mask, age, *fields[5:])
    require(tick == len(frames)+1, "Short mailbox timeline")
    # The next keyboard read can precede shutdown. It must still match
    # the last neutral P1 write, and cannot acknowledge a gameplay frame.
    require(not pending or list(pending) == [1] and pending[1] == polls[len(frames), 1]
            and isinstance(pending[1], tuple) and pending[1][1:] == (1, 0), "Invalid trailing poll")
    return polls


def relay_samples(folder, frames, revision, report):
    """Earth never releases a live seat. Only a terminal neutral expiry is legal."""
    writes, received, commits = defaultdict(deque), {1: {}, 2: {}}, {}
    last, expired, recv_ns = {}, set(), {}
    previous = tick = 0
    # Native may poll once more after the last FRAME. A shutdown expiry
    # must postdate even that poll; it cannot supply a playable sample.
    end = len(frames)
    native = list(rows(folder/"native.input.log"))
    final = max(int(r[1]) for r in native)
    for kind, ns, slot, owner, num, key, clock, field, reason in rows(folder/"relay.input.log"):
        stamp, s, seq, mask, at, value = map(int, (ns, slot, num, key, clock, field))
        require(s in received and owner == slot and stamp >= previous and tick <= at <= end
                and s not in expired, "Wrong relay owner, order or clock")
        previous, tick = stamp, at
        if kind == "RECV":
            require(not expired and seq == len(received[s])+1 and
                    ((reason == "OK" and 0 < value <= at) or (reason == "STALE" and mask == value == 0)),
                    "Invalid timed receive")
            received[s][seq] = value, mask, at
            if s == 1:
                recv_ns[seq] = stamp
            last[s] = stamp
        elif kind == "COMMIT" and seq == 0:
            # Windows monotonic() (release) and QPC (audit) can differ by
            # a timer quantum. Do not apply a tolerance to gameplay.
            require(reason == "EXPIRED" and at == end and mask == value == 0 and stamp > final
                    and writes[s] and writes[s][-1][2] == (len(received[s]), s, 0)
                    and stamp-last[s] >= (RELEASE_AFTER-.016)*1e9, "Invalid terminal release")
            expired.add(s)
        else:
            require(not expired and kind == "COMMIT" and seq == len(received[s]) and seq > 0
                    and (s, seq) not in commits, "Unbound relay write")
            source, sent, _ = received[s][seq]
            require(mask == sent and value == (s if source else 0)
                    and reason == ("OK" if source else "STALE"), "Wrong relay write")
            commits[s, seq] = at, value, mask
            writes[s].append((stamp, at, (seq, value, mask)))
    first = next(int(r[2]) for r in native if r[0] == "FRAME")
    if revision in DECK_ROUTES:
        window = (received, recv_ns) if revision in ONWARD_ROUTES else None
        polls = solo_mailboxes(native, frames, commits, writes, neutral_window=window,
                               late_boot=revision in WALL_ROUTES)
    else:
        polls = mailboxes(folder, end, complete=True, writes=writes)
    if report is not None:
        report["mailboxes"] = dict(first=first, last=end, frames=end-first+1,
                                   polls=len(polls), trailing=native[-1][0] == "POLL",
                                   receives=sum(map(len, received.values())), commits=len(commits))
        if revision in WALL_ROUTES and commits[1, polls[2, 1][0]][0] == 1:
            report["mailboxes"]["boot"] = dict(tick=1, sequence=polls[2, 1][0], source=0)
        for (t, seat), sample in polls.items():
            if sample == "NEUTRAL_OPEN":
                report["mailboxes"]["neutral_miss"] = dict(tick=t, seat=seat, errno=2, age=3,
                                                            recovered=polls[t+1, 1][0])
    return received, commits, polls


def sockets(folder, frames, budget, revision=REVISION, report=None):
    """Compare every recipient's actual ordered frames, not a common subset."""
    received, commits, polls = relay_samples(folder, frames, revision, report)
    late = revision in DECK_ROUTES
    subscribed = None
    if late:
        require(received[2][1][:2] == (0, 0) and READY_AT <= received[2][1][2] < START-12
                and commits[2, 1][1:] == (0, 0), "Expected P2 readiness on settled deck")
    for seat in (1, 2):
        log = rows(folder/f"p{seat}.log", socket=True)
        require(next(log) == ["ID", str(seat)], "Wrong socket")
        pilot, sent = Pilot(revision), {}

        def send(row, key=0, source=0, axis=0):
            n = len(sent)+1
            require(row == packet(n, key, source, axis).split()
                    and received[seat][n][:2] == (source, key)
                    and received[seat][n][2] <= len(frames), f"P{seat} foreign send {n}")
            sent[n] = source, key, axis

        both = ("ROSTER 3", "NAME 1 Player 1", "NAME 2 Player 2")
        roster = (("ROSTER 1", "NAME 1 Player 1", "GENERATIONS 1 0 0 0")
                  if late and seat == 1 else (*both, "GENERATIONS 1 2 0 0"))
        greeting = ("TIMED 1", *roster, "HEADING 1", f"LEVEL 1 {MAP}")
        if revision in WALL_ROUTES and seat == 2:
            header = GuestHeader()
            while header.pending:
                header.read(next(log))
            if header.early:
                require(subscribed == SUBSCRIBE_AT+1 and subscribed+1 in frames
                        and "PLATFORM" in frames[subscribed+1],
                        "P2 baseline outside admission")
                header.match(frames[subscribed])
                if report is not None:
                    report["p2_baseline"] = dict(tick=subscribed, first_full=subscribed+1)
                subscribed += 1  # exclude from polling, command replay and paired_frames
            greeting = ()
        for text in greeting:
            row = next(log)
            while row[0] == "INPUTT":
                send(row)
                row = next(log)
            require(row == text.split(), f"Missing P{seat} {text}")
        require(bool(sent) == (not late or seat == 1), "Wrong initial heartbeat")
        last = 0
        for t, f in frames.items():
            if late and seat == 2 and t < subscribed:
                require((t, 2) not in polls, "P2 polled before subscription")
                continue
            row = next(log)
            if late and seat == 1 and row[0] == "GENERATIONS":
                require(not subscribed and SUBSCRIBE_AT < t <= SUBSCRIBE_AT+INPUT_LIFETIME
                        and row == "GENERATIONS 1 2 0 0".split(), "Wrong P2 subscription")
                for text in both:
                    require(next(log) == text.split(), "Wrong roster at join")
                subscribed = t
                row = next(log)
            gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
            mask = int(f["KEYS"][seat-1])
            for kind in FEED:
                if kind == "PLATFORM" and kind not in f:
                    continue
                values = (["3" if present(f) else "1"] if kind == "ACTIVE"
                          else [str(seq)] if kind == "SAMPLE" else f[kind])
                actual = row if kind == FEED[0] else next(log)
                require(actual == [kind, str(t), *values], f"P{seat} divergent {kind} at {t}")
            poll = polls.get((t, seat))
            if late and seat == 2 and not present(f):
                require(poll is None and not seq and not gen and not mask, "Input on absent P2")
            elif seq:
                src, key, axis = sent[seq]
                stamp, lease, raw = commits[seat, seq]
                require(gen == seat == lease and seq >= last and key == raw == mask
                        and 0 < src <= stamp < t <= src+INPUT_LIFETIME
                        and poll == (seq, gen, mask), f"P{seat} unbound input at {t}")
                last = seq
                pilot.ack_axes[t] = axis
            elif late and seat == 2:
                require(READY_AT < t <= READY_AT+INPUT_LIFETIME and not last and not mask and not gen
                        and poll == (1, 0, 0), f"Invalid P2 readiness poll at {t}")
            elif poll == "NEUTRAL_OPEN":
                require(seat == 1 and revision in ONWARD_ROUTES and last and not mask and not gen
                        and last+1 in sent and sent[last+1] == (t-1, 0, 0), "Unbound neutral miss")
            else:
                require(t <= INPUT_LIFETIME and not last and not mask and not gen
                        and (poll is None or isinstance(poll, tuple) and poll[1:] == (0, 0)),
                        f"P{seat} lost sample at {t}")
            command = pilot.command(seat, t, f, budget)
            if command:
                send(next(log), *command)
        require(next(log, None) is None and len(sent) == len(received[seat]),
                f"Extra P{seat} traffic")
        require(not late or subscribed, "Missing P2 subscription")
    pilot.subscribed = subscribed
    return pilot


def entry(trace, frames, report):
    raw = trace.read_bytes()
    visit, = parse_trace(raw)
    require(raw.splitlines()[0] == b"VISIT 1 Earth_20" and raw.endswith(b"\n") and visit["level"] == MAP
            and not visit["placements"] and not visit["boundary"] and not visit["applied"]
            and not visit["automatic"], "Not an uninterrupted cold Earth visit")
    begin, end = visit["entries"]
    require(begin[1:] == ("BEGIN", 60) and end[1:] == ("END", 60)
            and 0 < begin[0] < end[0] < START, "Missing #60 entry handoff")
    intro = [(t, *key[2:]) for _, t, key in visit["rows"] if key[1] == 60 and t < START]
    require((begin[0], 18, 29, 0, 4, 2) in intro
            and any(end[0] <= t < START and parts == [18, 29, 0, 2, 3] for t, *parts in intro),
            "Wrong opening controller")
    clocks = [r[1:] for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(clocks == [[str(t), str(t), MAP] for t in frames], "Wrong native clock")
    edges, gate = [], []
    for _, t, (level, uid, family, model, reflex, old, new) in visit["rows"]:
        require(t in frames and level == MAP, "Foreign edge")
        if uid == UID:
            require((family, model, reflex) == (14, 18, 0), "Wrong #22 controller")
            edges.append((t, old, new))
        if uid == 50:
            require((family, model, reflex) == (15, 27, 0), "Wrong #50 controller")
            gate.append((t, old, new))
    report["edges"] = edges
    report["entry"] = dict(begin=begin[0], end=end[0], door=gate,
                           release_positions=[player(frames[end[0]], 1),
                                              player(frames[end[0]], 2) if present(frames[end[0]]) else None])
    require([(a, b) for _, a, b in gate] == [(1, 2), (2, 5), (5, 6), (6, 4), (4, 2)]
            and gate[1][0] <= begin[0] < gate[2][0] == gate[3][0] < gate[4][0] < end[0],
            "Missing #50 open/close cycle")
    return edges


def crossing(frames, steps, pilot, report):
    start, peak, closed = [report["entry"]["door"][i][0] for i in (1, 2, 4)]
    heights = {}
    for t in range(start, closed+1):
        door = entity(frames[t], 50)
        require(active(door, DOOR_LABELS) and math.dist(xyz(door)[:2], DOOR[:2]) < .1,
                f"Wrong entry door at {t}")
        heights[t] = xyz(door)[2]-DOOR[2]
    require(max(heights.values()) > 4.8 and heights[peak] > 4.6 and abs(heights[closed]) < .1,
            "No measured door lift and close")
    if pilot.revision in DECK_ROUTES:
        plane, = [t for t in heights if player(frames[t-1], 1)[0] >= DOOR[0] > player(frames[t], 1)[0]]
        first = pilot.join
        require(heights[plane] > 1.5 and 3382.6 < player(frames[plane], 1)[1] < 3385.35
                and player(frames[closed], 1)[0] < FAR_SIDE
                and all(math.dist(player(frames[t-1], 1), player(frames[t], 1)) < .45
                        for t in range(2, READY_AT+1)), "Unproven P1 door passage")
        require(report["entry"]["end"] < READY_AT < first < START-12 and START in frames
                and all(math.dist(player(frames[t], 1), LEDGE) < .05
                        for t in range(READY_AT-11, START+1))
                and all(steps[t][0] == 1 and math.dist(player(frames[t], 2), LEDGE) < .05
                        for t in range(first, START+1)), "Unsettled native deck join")
        report["deck_join"] = dict(p1_plane=plane, subscribed=pilot.subscribed, ready=READY_AT,
                                   first_step=first, neutral_through=START, placement="CURRENT")
        return
    require("plane" in pilot.gate, f"P2 missed door #50 (closed {closed}); no platform handoff")
    tick, point, lift = pilot.gate["plane"]
    require(start < tick < closed and lift > 1.5 and 3382.6 < point[1] < 3385.35
            and steps[tick][0] == 1 and player(frames[tick-1], 2)[0] >= DOOR[0]
            and "clear" in pilot.gate and pilot.gate["clear"][0] < closed,
            "No grounded P2 crossing under raised #50")
    require(START in frames and all(player(frames[t], 2)[0] < FAR_SIDE for t in range(closed, START+1))
            and all(frames[t]["KEYS"][1] == "0" and steps[t][0] == 1
                    and math.dist(player(frames[t], 2), (-15486.4, 3384.15, -7286.24)) < 1.7
                    for t in range(START-12, START+1)), "Guest did not settle on far shelf")
    report["door_crossing"] = dict(tick=tick, lift=round(lift, 3), clear=pilot.gate["clear"][0])


def activation_call(actor, rule, node, value):
    """Only the two installed helper scripts. Rule 2 targets self, not the wall."""
    if actor in ("91", "93"):
        allowed = (("eProc_ActChangeSpoFlag", "eProc_SetBrainComputeFrequency",
                    "eProc_ChangeMyComport", "eCond_Equal", "eProc_ChangeOneCustomBit")
                   if rule == "1" else ("eProc_KillPerso",))
    else:
        allowed = (("eCond_GreaterOrEqual", "eProc_ChangeOneCustomBit")
                   if rule == "1" else ("eProc_ChangeOneCustomBit",))
    return node in allowed and value in (("0", "1") if node.startswith("eCond_") else ("-1",))


def controller(trace, frames, report, through=None, wall_calls=None, *, wall_probe=False):
    edges = [edge for edge in report["edges"] if through is None or edge[0] <= through]
    require([(a, b) for _, a, b in edges] == [(1, 7), (7, 5), (5, 6), (6, 2)]
            and edges[1][0] < edges[2][0] < edges[-1][0] and START < edges[-1][0],
            "Missing startup or interrupted IVP journey")
    dispatch = edges[-1][0]
    calls = defaultdict(list)
    if wall_probe:
        require(wall_calls is not None, "Missing wall watch")
        probe = report["wall_probe"] = {uid: [] for uid in (*ENABLE_IDS, "48")}
    previous = 0
    for level, stamp, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t = int(stamp)
        wall = actor == "48" and wall_calls is not None
        helper = wall_probe and actor in ENABLE_IDS
        require(level == MAP and (actor == "22" or wall or helper) and t in frames and t >= previous
                and rule in (("1", "2", "3") if actor == "22" else ("1", "2"))
                and not node.startswith("eProc_ChangeMap"),
                "Foreign AI event")
        previous = t
        if helper:
            require(activation_call(actor, rule, node, value), "Foreign activation call")
            probe[actor].append((t, int(rule), node, int(value)))
            continue
        if wall_probe and wall and (node != "eCond_HitByCollider" or value != "0"):
            probe[actor].append((t, int(rule), node, int(value)))
        journal = wall_calls if wall else calls
        journal[t].append((int(rule), node, int(value)))
    if wall_probe:
        # Report before a late life interruption. Calls are observations;
        # neither a bit-change request nor a release proves a wall hit.
        polls = [t for t, ops in wall_calls.items() for _, node, _ in ops if node == "eCond_HitByCollider"]
        probe["collider_polls"] = dict(count=len(polls), first=polls[0] if polls else None,
                                       last=polls[-1] if polls else None)
    report["boarding_calls"] = calls[dispatch]
    return dispatch, calls


def guest_steps(trace, frames, dispatch, pilot=None, report=None, floors=(), *, prefix=False):
    # A bounded proof is followed by an unfiltered pass over the same files.
    # Only positively dated later rows are outside the first ride window.
    def journal(suffix):
        for row in rows(trace.with_suffix(suffix)):
            if prefix and int(row[2 if row[0] == "MARKER_SAVE" else 1]) > len(frames):
                continue
            yield row

    late = pilot is not None and pilot.revision in DECK_ROUTES
    first = pilot.join if late else 1
    require(first in frames, "No native P2 activation")
    steps, axes, lease = {}, set(), None
    for r in journal(".movement.log"):
        t = int(r[1])
        require(len(r) == 14 and r[0] == "MOVE1" and r[2] == "2" and r[4] == MAP
                and t == len(steps)+first and t in frames, "Missing or duplicate native step")
        flags, point = int(r[9]), tuple(map(float, r[11:]))
        steps[t] = flags, point
        lease = lease or int(r[3])
        key = int(frames[t]["KEYS"][1])
        require(1 < lease == int(r[3]) < 2**64 and int(r[5]) == int(r[7]) == key
                and not key & ~int(r[6]) and 0 <= flags < 32 and all(map(math.isfinite, point)),
                f"Lost actor, map or input at {t}")
        if t == first:
            if late:
                target = player(frames[first-1], 1)
                require(lease == 2 and flags == 1 and math.dist(point, target) < .01
                        and math.dist(player(frames[first], 2), target) < .01, "Wrong first guest step")
            continue
        before, after = player(frames[t-1], 2), player(frames[t], 2)
        # Native I6 places the passenger before its MOVE1. Subsequent
        # r3 corrections can also precede the guest's turn.
        limit = 3.2 if t == dispatch else 1.1
        if t < START:
            limit = .32
        require(math.dist(before, after) < limit and math.dist(before, point) <
                (.1 if t < dispatch else limit), f"Guest discontinuity at {t}")
    require(len(steps) == len(frames)-first+1, "Short movement journal")
    for r in journal(".heading.log"):
        t = int(r[1])
        require(len(r) == 11 and r[0] == "HEADING1" and t in frames and r[4] == MAP
                and r[2] in ("1", "2"), "Wrong heading row")
        i = int(r[2])-1
        require((not i or t >= first) and int(r[3]) == (lease if i else 1) and r[5] == frames[t]["KEYS"][i]
                and r[6:8] == frames[t]["SAMPLES"][2*i:2*i+2], f"Wrong axis owner or sample at {t}")
        if int(r[5]) & 15:
            axis = pilot.ack_axes[t] if pilot else HEADING
            angle = (axis-1)*math.tau/65536
            require(i == 1 and int(r[8]) == axis > 0
                    and math.dist(tuple(map(float, r[9:])), (math.cos(angle), math.sin(angle))) < .001,
                    f"Wrong P2 axis at {t}")
            axes.add(t)
    if dispatch in frames:
        require(len(axes) >= 300 and any(dispatch-100 <= t < dispatch for t in axes),
                "Missing P2 steering")
    if not prefix and pilot and pilot.revision in ONWARD_ROUTES and "down" in pilot.jumps.get("exit", {}):
        launch = pilot.jumps["exit"]["down"]
        require(sum(launch <= t < launch+25 for t in axes) >= 5, "Missing dismount headings")
    if not prefix and pilot and pilot.revision in WALL_ROUTES and pilot.turn and pilot.volley:
        require(pilot.turn == pilot.volley or any(pilot.turn < t <= pilot.volley+4 for t in axes),
                "Missing native wall steering")
    beats, markers = [], {}
    life = list(journal(".life.log"))
    joins = [r for r in life if r[0] == "JOINPLACE"]
    require(len(joins) == int(late), "Missing or unexpected native JOINPLACE")
    if late:
        row, = joins
        require(len(row) == 8 and row[1:5] == [str(first), "2", str(lease), "CURRENT"]
                and math.dist(tuple(map(float, row[5:])), steps[first][1]) < .01,
                "Unmatched native JOINPLACE")
        # Report a verified opening even when a later life event rejects the ride.
        if report is not None:
            crossing(frames, steps, pilot, report)
    if report is not None:
        native = report["native"] = dict(lease=lease, moves=len(steps), headings=len(axes), markers=markers)
        views = [r for r in life if r[0] == "DEATH_VIEW"]
        if views:
            native["terminal_views"] = dict(first=views[0], last=views[-1], rows=len(views))
        support = {}
        for t, (flags, point) in steps.items():
            if flags != 1:
                continue
            x, y, z = point
            for _, name, _ in intersections(floors, (x, y, z+.15), (x, y, z-.15)):
                span = support.setdefault(name, [t, t])
                span[1] = t
        native["grounded_steps"] = support
        damage = report.get("unverified", {}).get("first_damage")
        if damage:
            x, y, z = damage["position"]
            native["damage_surfaces"] = [
                dict(name=name, dz=round(z-point[2], 4))
                for _, name, point in intersections(floors, (x, y, z+.15), (x, y, z-.15))]
    for tag, stamp, *fields in life:
        if tag == "JOINPLACE":
            continue
        if tag == "MARKER_SAVE":
            require(stamp == MAP and len(fields) == 11, "Malformed marker")
            t, uid, seat, mask, resumed = map(int, fields[:5])
            anchor, prior = tuple(map(float, fields[5:8])), tuple(map(float, fields[8:]))
            require(t in frames and uid in MARKERS and uid not in markers
                    and mask == (1 if late and t < first else 3) and not resumed
                    and (seat == 1 or t >= first)
                    and ((uid, seat) in ((84, 1), (80, 2)) or
                         (uid, seat) == (81, 2) and pilot and pilot.revision in ONWARD_ROUTES and t > dispatch+OBSERVE)
                    and math.dist(anchor, MARKERS[uid]) < .01,
                    "Wrong marker or guest recovery")
            actor = entity(frames[t], uid)
            require(active(actor, ["GenCheckpoint", "CHR_CheckP"]) and math.dist(xyz(actor), anchor) < .1
                    and math.dist(player(frames[t], seat), anchor) <= 1.5001
                    and any(math.dist(player(frames[n], seat), prior) < .01
                            for n in range(max(t-89, first if seat == 2 else 1), t+1)),
                    "Unmatched marker receipt")
            markers[uid] = t
            continue
        require(tag in ("PAUSE", "LIFE") and int(stamp) in frames,
                f"Interrupted life: {tag} {stamp} {' '.join(fields)}")
        if tag == "LIFE":
            require(len(fields) == 5 and fields[:2] == ["0", "0"] and fields[-1] == "0",
                    "Dead native seat")
            beats.append(int(stamp))
    require(beats == list(range(60, len(frames)+1, 60)), "Missing life heartbeat")
    if report is not None and pilot and pilot.revision == RUNNER:
        close = report["entry"]["door"][-1][0]
        require(sum(t < close for t in axes) >= 30, "No timed steering during entry")
    return steps


def strip_crossing(pilot, frames, steps, floors, report):
    """Bind the strip jump to its actual launch and first grounded return."""
    leap = pilot.jumps.get("bank", {})
    launch, release = leap.get("down"), leap.get("up")
    require(launch in steps and release in steps and launch < release, "Missing strip jump")
    land = next((t for t in range(launch+1, len(frames)+1) if steps[t][0]), None)

    def supported(t, name):
        flags, (x, y, z) = steps[t]
        return flags == 1 and any(k == name for _, k, _ in
                                  intersections(floors, (x, y, z+.15), (x, y, z-.15)))

    require(land is not None and release < land and supported(launch, "ramp")
            and supported(land, "bank"), "No grounded ramp-to-bank crossing")
    hover = next((t for t in range(release+1, land) if int(frames[t]["KEYS"][1]) & JUMP), None)
    require(hover is not None and 38 < hover-launch < 50
            and any(int(frames[t]["KEYS"][9]) >> 16 in (21, 22) for t in range(hover, land)),
            "Missing applied strip hover")
    report["strip_crossing"] = dict(launch=launch, release=release, hover=hover, landed=land)


def approach(pilot, frames, steps):
    for name in ("shelf", "wall", "drop", "top", "bank", "board"):
        jump = pilot.jumps[name]
        require(0 < jump["down"]-jump["request"] < 12 and 15 <= jump["up"]-jump["down"] <= 28,
                f"Missing bound jump/release at {name}")
    launch = pilot.jumps["board"]["down"]
    landing = pilot.contact
    takeoff = steps[launch][1]
    require(steps[launch][0] == 1 and 30 < landing-launch < 210
            and math.dist(takeoff, COURSE[-2][1:]) < 2
            and max(player(frames[t], 2)[2] for t in range(launch, landing)) > takeoff[2]+2
            and all(steps[t][0] == 0 for t in range(landing-10, landing+1)),
            "Missing physical final jump from rim")


def journey(frames, steps, dispatch, calls):
    """Require one R0 -> R2 landing and sustained, driven #22 translation."""
    d = dispatch
    require(24 < d <= len(frames)-48, "Short IVP window")
    require(all(rider_mask(frames[t], UID) == 0 for t in range(d-21, d-1))
            and all(rider_mask(frames[t], UID) in (None, 0) for t in range(1, d-1)),
            "Missing explicit vacancy or prior rider")
    for t in range(d-21, d):
        actor = entity(frames[t], UID)
        require(active(actor, LABELS) and math.dist(xyz(actor), STATION) < .18,
                "Not a stationary boarding")
    foot = player(frames[d-1], 2)
    require(math.dist(foot[:2], STATION[:2]) < 3 and abs(foot[2]-STATION[2]-.9) < 1
            and max(player(frames[t], 2)[2] for t in range(d-24, d)) > foot[2]+.45,
            "No descending landing")
    require(calls[d][:len(BOARD)] == BOARD, "Missing I6 support, placement or transition")
    require(math.dist(steps[d][1], (*STATION[:2], STATION[2]+.9)) < .25,
            "I6 placement not applied to guest")
    positions, locks = [], []
    for t in range(d-1, len(frames)+1):
        f, actor = frames[t], entity(frames[t], UID)
        require(rider_mask(f, UID) == 2 and active(actor, LABELS), f"Lost exclusive R2 at {t}")
        if t < len(frames):
            require(steps[t+1][0] & 24 == 24, f"Missing parent or dynamics at {t+1}")
        if t < d:
            continue
        p, q = player(f, 2), xyz(actor)
        require(math.dist(p, (q[0], q[1], q[2]+.9)) < .65, f"P2 not riding #22 at {t}")
        if t >= d+INPUT_LIFETIME:
            require(f["KEYS"][:2] == ["0", "0"], f"Driven ride at {t}")
            positions.append(q)
        require(math.dist(q, xyz(entity(frames[t-1], UID))) < .6, f"IVP jump at {t}")
        # I6 P341 sets brain frequency 2; P69 restarts immediately.
        # I2r3's If4 counts brain turns, not native WORLD frames.
        ops = calls.get(t, [])
        if (t-d) % 2:
            require(not ops, f"Off-cadence IVP turn at {t}")
            continue
        actions = [op for op in ops[len(BOARD) if t == d else 0:] if op[1] in (SPEED, SON, LOCK)]
        if actions and actions[-1] == (3, LOCK, -1):
            locks.append(t)
            actions.pop()
        require(actions == [(1, SPEED, -1), (2, SON, 1)], f"Missing I2 travel or rider check at {t}")
    travel = math.dist(positions[0], positions[-1])
    require(locks and locks[0] < d+8 and locks == list(range(locks[0], len(frames)+1, 8)),
            "Missing If4 passenger corrections")
    require(travel > 1.5 and len(set(positions)) >= 15
            and math.dist(player(frames[d+INPUT_LIFETIME], 2), player(frames[len(frames)], 2)) > 1,
            "No independent IVP translation with neutral passenger")
    return dict(landing=d-1, dispatch=d, through=len(frames), corrections=len(locks),
                neutral_samples=len(positions), displacement=round(travel, 4))


def onward_turns(frames, calls, edges, dispatch, free, path):
    """Follow I2 through the outbound waypoints and the native I2 -> I8 drop."""
    tail = edges[4:]
    pause = None
    change = "eProc_ChangeMyComport"
    if tail and tail[0][1:] == (2, 9):
        # M1 can stop at d14 (#48); I9 waits before restarting I2.
        enter = tail[0][0]
        require(len(tail) >= 2 and tail[1][1:] == (9, 2), "Missing I9 return")
        resume = tail[1][0]
        require(dispatch+OBSERVE < enter < resume < free and 2 <= resume-enter <= 360
                and (enter-dispatch) % 2 == (resume-enter) % 2 == 0
                and math.dist(xyz(entity(frames[enter], UID)), PAUSE_AT) < 6
                and (1, "eCond_Lesser", 1) in calls[enter]
                and (1, "eCond_Greater", 1) in calls[resume]
                and all((1, change, -1) in calls[t] for t in (enter, resume)), "Unbound I9 pause")
        pause = enter, resume
        tail = tail[2:]
    require(tail and tail[0][1:] == (2, 8) and free <= tail[0][0] <= free+2,
            "No native I2 drop at dismount")
    drop = tail[0][0]
    require((drop-dispatch) % 2 == 0 and (2, change, -1) in calls[drop] and (2, SON, 1) not in calls[drop],
            "Missing native release decision")
    if len(tail) > 1:
        end = tail[1][0]
        require(len(tail) == 2 and tail[1][1:] == (8, 4) and drop < end
                and math.dist(xyz(entity(frames[end], UID)), path[-1]) < 1.8
                and (1, "eCond_Equal", 1) in calls[end] and (1, change, -1) in calls[end],
                "Unexpected controller after drop")
    hits = []
    epoch, lock = dispatch, None
    for t in range(dispatch, free):
        ops = calls.get(t, [])
        collision, advance = (1, "eCond_CollisionWP", 1), (1, "eFunc_ReseauIncrementIndex", -1)
        if collision in ops or advance in ops:
            require(len(hits) < len(path)-1 and ops.count(collision) == ops.count(advance) == 1
                    and ops.index(collision) < ops.index(advance)
                    and math.dist(xyz(entity(frames[t], UID)), path[len(hits)]) < 1.8,
                    f"Wrong waypoint at {t}")
            hits.append(t)
        if pause and pause[0] <= t < pause[1]:
            if t > pause[0]:
                require((not ops if (t-dispatch) % 2 else (1, "eCond_Greater", 0) in ops),
                        f"Missing I9 timer cadence at {t}")
            require(not any(node == LOCK for _, node, _ in ops)
                    and math.dist(xyz(entity(frames[t], UID)), xyz(entity(frames[pause[0]], UID))) < 1,
                    f"Driven I9 pause at {t}")
            continue
        if pause and t == pause[1]:
            epoch, lock = t, None
        if (t-epoch) % 2:
            require(not ops, f"Off-cadence onward turn at {t}")
            continue
        actions = [op for op in ops[len(BOARD) if t == dispatch else 0:] if op[1] in (SPEED, SON, LOCK)]
        if actions and actions[-1] == (3, LOCK, -1):
            require(t < epoch+8 if lock is None else t == lock+8, f"Wrong onward If4 at {t}")
            lock = t
            actions.pop()
        require(actions == [(1, SPEED, -1), (2, SON, 1)] and t < (lock or epoch)+8,
                f"Missing onward speed, support or If4 at {t}")
    require(len(hits) == len(path)-1, "Incomplete outbound waypoint chain")
    require(not any(node == LOCK or (node == SON and value == 1)
                    for t, ops in calls.items() if t >= drop for _, node, value in ops),
            "Reboard or recenter after departure")
    return dict(waypoints=hits, pause=pause, drop=drop)


def wall_pass(pilot, frames, steps, events, shots, dispatch):
    """Keep #48's own decision separate from #22's passenger/controller calls."""
    turn, fire = pilot.turn, pilot.volley
    ticks, limit_y = TURN_LIMITS[pilot.revision]
    require(turn and fire and dispatch+OBSERVE < turn <= fire < turn+ticks
            and xyz(entity(frames[fire], UID))[1] < limit_y,
            "Missing bounded #48 turn")
    presses = []
    end = fire+WALL_WINDOW
    require(end in frames, "Short wall window")
    for t in range(turn, end+1):
        f = frames[t]
        key = int(f["KEYS"][1])
        if not key:
            continue
        q = xyz(entity(f, UID))
        require(steps[t][0] == 25 and rider_mask(f, UID) == 2 and f["KEYS"][0] == "0"
                and abs(q[0]+15510) < 1 and TURN_Y <= q[1] < 3405.2 and -7326 < q[2] < -7324
                and (key == 1 and turn < t <= fire+INPUT_LIFETIME or key == FIRE and fire < t),
                f"Foreign wall input at {t}")
        if key == FIRE and frames[t-1]["KEYS"][1] != str(FIRE):
            presses.append(t)
    require(0 < len(presses) <= COUNT and all(0 < t-fire-i*INTERVAL <= INPUT_LIFETIME
                                            for i, t in enumerate(presses)), "Unbound wall pulses")
    # A release alone does not identify a target. Require the watched wall's
    # type-zero branch and retirement as well as a matching leased projectile.
    killed = [t for t, ops in events.items() for op in ops if op == (1, "eProc_KillPerso", -1)]
    require(len(killed) == 1 and presses[0] <= killed[0] < min(end+90, len(frames)-4), "Missing #48 retirement")
    hit = killed[0]
    branch = [(1, "eCond_HitByCollider", 1), (1, "eFunc_GetColliderType", -1), (1, "eCond_Equal", 1)]
    ops = events[hit]
    actor = entity(frames[fire], 48)
    require(active(actor, WALL_LABELS) and math.dist(xyz(actor), PAUSE_AT) < .1
            and ops[:3] == branch and ops[-1] == (1, "eProc_KillPerso", -1)
            and all(not active(entity(frames[t], 48), WALL_LABELS) for t in range(hit+4, len(frames)+1)),
            "Unproven #48 break")
    records = [r for r in shots if r[:2] == ["SHOT", MAP]]
    owner = ["2", "2", "1"]
    ends = [r for r in records if r[3] == "RELEASE" and r[7:10] == owner and 0 <= hit-int(r[2]) <= 4]
    require(len(ends) == 1, "Missing P2 release at wall")
    release = ends[0]
    pair = [r for r in records if r[4:6] == release[4:6]]
    alloc = pair[0]
    launch = int(alloc[2])
    require(len(pair) == 2 and len(alloc) == len(release) == 12 and pair[1] == release and alloc[3] == "ALLOC"
            and int(alloc[4]) >= 0 and int(alloc[5]) > 0 and release[10:] == ["_", "_"]
            and tuple(alloc[10:]) == MODEL and alloc[7:10] == owner and alloc[6] == release[6] == "0"
            and any(0 <= launch-t <= 20 for t in presses) and 0 <= int(release[2])-launch <= 60
            and rider_mask(frames[hit], UID) == 2, "Unbound wall projectile")
    return dict(turn=turn, presses=presses, launch=launch, release=int(release[2]), retired=hit)


def dismount(pilot, frames, steps, floors, dispatch):
    """An input echo, release or marker alone is not a grounded handoff."""
    jump = pilot.jumps.get("exit", {})
    require(pilot.stop and pilot.stop[1] == "observe_floor" and pilot.stop[0]+OBSERVE <= len(frames)
            and all(k in jump for k in ("request", "down", "up", "free")), "Incomplete dismount")
    request, down, up, free = (jump[k] for k in ("request", "down", "up", "free"))
    require(dispatch+OBSERVE < request < down <= free <= down+8 and down-request < 12
            and 17 <= up-down <= 28 and int(frames[down]["KEYS"][1]) == (1 | JUMP)
            and all(bool(int(frames[t]["KEYS"][1]) & JUMP) == (t < up)
                    for t in range(down, len(frames)+1))
            and steps[down][0] == 25, "Unbound supported jump")
    x, y, z = xyz(entity(frames[request], UID))
    require(abs(x+15512) < 1.5 and EXIT_Y <= y < EXIT_Y+.35 and -7333 < z < -7329,
            "Wrong exit span")
    parked = player(frames[START], 1)
    for t in range(START, len(frames)+1):
        f = frames[t]
        require(math.dist(player(f, 1), parked) < .02, f"P1 left deck at {t}")
        if t < dispatch:
            continue
        require(f["WORLD"][:2] == frames[dispatch]["WORLD"][:2], f"Damage on handoff at {t}")
        require(rider_mask(f, UID) == (2 if t < free else 0), f"Wrong #22 support at {t}")
        if t < free:
            q = xyz(entity(f, UID))
            require(active(entity(f, UID), LABELS) and steps[t+1][0] & 24 == 24
                    and math.dist(q, xyz(entity(frames[t-1], UID))) < .6
                    and math.dist(player(f, 2), (q[0], q[1], q[2]+.9)) < .65,
                    f"Broken onward ride at {t}")
        if dispatch+INPUT_LIFETIME <= t < down:
            # Only wall routes have a separately audited #48 input window.
            wall = (pilot.revision in WALL_ROUTES and pilot.turn and pilot.volley
                    and pilot.turn < t <= pilot.volley+WALL_WINDOW)
            require(f["KEYS"][0] == "0" and (f["KEYS"][1] == "0" or wall and f["KEYS"][1] in ("1", "32")),
                    f"Driven onward ride at {t}")
        if t > free:
            require(steps[t][0] in (0, 1) and math.dist(steps[t][1], player(frames[t-1], 2)) < .1
                    and math.dist(steps[t][1], player(f, 2)) < .6,
                    f"Attached or relocated after release at {t}")
    land = next((t for t in range(free+1, len(frames)+1) if steps[t][0] == 1), None)
    require(land and up < land and 30 < land-free < 145 and len(frames)-land >= 36
            and max(player(frames[t], 2)[2] for t in range(free, land)) > steps[down][1][2]+2
            and player(frames[land-10], 2)[2] > steps[land][1][2]+.35
            and math.dist(steps[down][1][:2], steps[land][1][:2]) > 4,
            "Missing airborne descent onto onward floor")
    for t in range(land, len(frames)+1):
        require(steps[t][0] == 1 and on_ledge(floors, steps[t][1])
                and on_ledge(floors, player(frames[t], 2)), f"Not grounded on #81 ledge at {t}")
        if t > len(frames)-30:
            require(frames[t]["KEYS"][:2] == ["0", "0"]
                    and math.dist(player(frames[t], 2), player(frames[len(frames)], 2)) < .12,
                    "Unsettled dismount")
    return dict(request=request, jump=down, detached=free, grounded=land, through=len(frames),
                floor="0x50990", foot=player(frames[len(frames)], 2))


def audit(folder, report, *, require_onward=False):
    world, = folder.glob("*.world.log")
    frames = timeline(world)
    route_path = folder/"route.json"
    route = json.loads(route_path.read_bytes()) if route_path.is_file() else {}
    revision = route.get("pilot") if isinstance(route, dict) else None
    report["unverified"] = observations(frames, revision or REVISION)
    require(report["unverified"]["tagged"], "No explicit #22 rider tags; visibility cannot prove boarding")
    require((folder/DIAGNOSTIC).is_file() and (folder/DIAGNOSTIC).read_text() == MARK,
            "Missing diagnostic marker")
    budget = route["ticks"]
    wall_probe = "ai_watch" in route
    require(route == plan(budget, route["host"], revision, wall_probe=wall_probe), "Foreign recording")
    require(json.loads((folder/"seal.json").read_bytes()) == inventory(folder), "Changed raw evidence")
    floors = layout()
    trace, = folder.glob("*.trace")
    onward = revision in ONWARD_ROUTES
    report["ride_passed"] = False
    if onward or require_onward:
        report["onward_passed"] = False
    if not onward:
        party(frames, revision)
    pilot = sockets(folder, frames, budget, revision, report)
    report["paired_frames"] = len(frames)-(pilot.subscribed or 1)+1
    edges = entry(trace, frames, report)
    dispatch = next((t for t, a, b in edges if (a, b) == (6, 2)), len(frames)+1)
    # Keep the original proof intact. The optional second phase can fail
    # independently, but cannot select a shorter or easier boarding window.
    initial = frames
    if onward:
        require(dispatch+OBSERVE <= len(frames) <= budget, "Short initial ride")
        initial = {t: frames[t] for t in range(1, dispatch+OBSERVE+1)}
        party(initial, revision)
    steps = guest_steps(trace, initial, dispatch, pilot, report, floors, prefix=onward)
    if revision not in DECK_ROUTES:
        crossing(frames, steps, pilot, report)
    else:
        support = report["native"]["grounded_steps"]
        require(support.get("deck", [None])[0] == pilot.join and
                not {"pit", "wall_pit", "strip"}.intersection(support), "Unsafe guest support")
        require("shelf" in support and "runup" in support and
                START < support["shelf"][0] < support["runup"][0], "Missing grounded shelf or runup")
        if revision in STRIP_ROUTES:
            strip_crossing(pilot, initial, steps, floors, report)
    require(pilot.contact and (onward or pilot.stop and pilot.stop[1] == "contact")
            and pilot.leg == len(COURSE)-1 and "up" in pilot.jumps.get("board", {})
            and pilot.contact+OBSERVE <= len(initial) <= budget,
            "No complete guest approach and contact observation")
    wall_calls = defaultdict(list) if revision in WALL_ROUTES else None
    dispatch, calls = controller(trace, frames, report, through=len(initial), wall_calls=wall_calls,
                                 wall_probe=wall_probe)
    require(dispatch == pilot.contact+1, "Contact not bound to native dispatch")
    approach(pilot, initial, steps)
    report["ride"] = journey(initial, steps, dispatch, calls)
    report["ride_passed"] = True
    require(onward or not require_onward, "Original ride only; no onward recording")
    if onward:
        party(frames, revision)
        steps = guest_steps(trace, frames, dispatch, pilot, report, floors)
        if revision in WALL_ROUTES:
            report["wall"] = wall_pass(pilot, frames, steps, wall_calls, rows(folder/"shot.log"), dispatch)
        result = dismount(pilot, frames, steps, floors, dispatch)
        path = track(read_level(retail.levels(), SNA, retail.DIGESTS))
        result.update(onward_turns(frames, calls, edges, dispatch, result["detached"], path))
        if revision in WALL_ROUTES:
            require(report["wall"]["retired"] < result["waypoints"][-1], "Late wall break")
        report["onward"] = result
        report["onward_passed"] = True


def main():
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--preflight", action="store_true")
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--onward", action="store_true", help="Record or require the #81 ledge dismount")
    cli.add_argument("--wall-probe", action="store_true", help="Watch the #22 and #48 activation scripts")
    opt = cli.parse_args()
    if opt.wall_probe and not (opt.record and opt.onward):
        cli.error("--wall-probe requires --record --onward; audits use the sealed route")
    if not opt.record and opt.ticks is not None:
        cli.error("--ticks is for --record only")
    if opt.preflight and opt.onward:
        cli.error("--onward requires --record or --audit")
    if opt.preflight:
        print("P115 profiles and host names:", preflight(ROOT/"patched/build/Release/Rayman2.exe"))
        return
    budget = (6600 if opt.onward else 3300) if opt.ticks is None else opt.ticks
    folder = opt.audit or record(budget, TURN if opt.onward else REVISION, wall_probe=opt.wall_probe)
    report = dict(diagnostic_passed=False, complete=False, directory=str(folder))
    try:
        audit(folder, report, require_onward=opt.onward)
        report["diagnostic_passed"] = True
    except OSError as exc:
        report["error"] = str(exc)
    except (ValueError, KeyError, TypeError, IndexError, StopIteration, OverflowError) as exc:
        report["error"] = repr(exc)
    print(json.dumps(report, indent=2, allow_nan=False))
    if not report["diagnostic_passed"]:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
