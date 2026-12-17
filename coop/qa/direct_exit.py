"""Diagnostic Seat_10: P2 starts #19, P1 (default) or P2 banks, #42 exits to Seat_11.

python -B -m qa.direct_exit --record
python -B -m qa.direct_exit --record --guest-steering
python -B -m qa.direct_exit --audit buildlogs/evidence/diagnostic-direct-exit-...

Only --record launches a private host. No checkpoint, placement, unlock or
exit injection. A one-launch audit reports the boarding evidence and fails.
"""
import argparse
import asyncio
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import tempfile
from unittest.mock import patch

from abilities.early_route import JUMP, LEFT, RIGHT
from campaign.compile_events import parse_trace, require
from campaign.hub_resume_probe import DestinationControls
from net import checkpoints as cp, host
from net.progress import Progress
from qa import chair_arrival as chair, direct_teleport_profiles as retail
from qa import hub_destination as hub, learn30_exit as peers, seat_departure_profiles
from qa.astro_route import INPUT_LIFETIME, mailboxes
from qa.bonus_finish import applied, clocks
from qa.controls_live import Frame, IDLE, ROOT, motion
from qa.ending_handoff import committed as committed_campaign, transfer
from qa.health_handoff import decode as decode_entry
from qa.health_route import listener
from qa.learn30_route import ai_watch, steer
from qa.parallel_live import HOST, host_hash
from qa.shell_flight import WIPE_FRAMES, hp, pose, rows
from qa.story_live import Party
from qa.temple_route import relay_samples


PROFILE = retail.PROFILES[0]
SOURCE, TARGET = PROFILE.level.lower(), PROFILE.destination
SPAWN = (-30.655, 2.628, 168.645)
CHAIR = (-46.143, -8.683, 168.579)
# Seat_10.sna 0xa76a8:1,5,2. The NW edge runs from (-34.42,7.91)
# to (-46.77,-4.73); the old (-44,1) aim was outside the floor.
# Turn inside that diagonal, north of #27, onto the narrow strip 54/57/59/58.
WALK = ((-37.6, -.65), (-43.45, -5.65))
GROUND = (0, 1, 2, 3, 215)
PORTAL = (171.2761688232422, -418.9715881347656, -211.20062255859375)
WATCH = ai_watch(42, 19, 20, 27, 38, 44, 50, 51)
GUEST_WATCH = ai_watch(42, 19, 20, 1, 38, 44, 50, 51)
LIMIT = 10800
MARKER = "DIAGNOSTIC-DIRECT.txt"
STAGES = ("CONTACT", "COMMIT", "RIDER", "UNLINK", "HANDBACK")
RECEIPT = re.compile(r"SEAT10 ([1-9][0-9]*) ([A-Z]+) guest=2 owner=([1-9][0-9]*) "
                     r"lease=([1-9][0-9]*) socket=([1-9][0-9]*) fixed=1 mask=14\n")
ZDD = "eCond_CollidePersoZDDNoWithPerso"
PILOT = "p1-bank-v1"
GUEST_PILOT = "p2-bank-v1"
ARRIVAL_PILOT = "seat11-reversal-v2"
# #20 DSG13, first-arc rail from 0x12e193. Aim the chair's local up
# vector through the clear side of each ZDR cluster. Degrees about local
# Y, negative to the rider's left. The speed varies with elevation.
# Each point is on the rail, not a goal for a walking character.
BANKS = (
    ((-149, 35, 186), -85), ((-174, 35, 199), -100),
    ((-210, -4, 233), 0), ((-209, -59, 199), 80),
    ((-126, -1, 23), 55), ((-154, 25, 6), -60), ((-163, 65, -20), 65),
    ((124, 9, -47), -150), ((133, -6, -37), 125), ((140, -23, -29), 65),
    ((148, -52, -19), 0), ((115, -91, -3), 35), ((74, -101, 14), -20),
    ((-62, -209, -56), -55), ((-76, -251, -57), 65), ((-85, -292, -62), -35),
    ((34, -255, -74), 105),
    ((205, -207, -104), -65), ((249, -209, -113), 70), ((296, -214, -125), -65),
    ((339, -389, -150), -55), ((340, -420, -152), -85),
    ((341, -448, -154), -175), ((341, -478, -156), 95),
    ((343, -503, -158), 0), ((209, -566, -196), 0),
    ((185, -561, -197), 70), ((142, -466, -207), 175),
)


def platform(fields):
    entries = [item for item in fields[1:] if item.startswith("19,")]
    require(len(entries) <= 1, "Duplicate #19 axes")
    return entries[0] if entries else None


def bank(entry):
    """Signed angle to vertical, removing the slope of the track."""
    uid, *axes, rider = entry.split(",")
    require(uid == "19" and rider == "R1" and len(axes) == 6, "Missing fixed chair passenger")
    x, y, z, a, b, c = (int(value)/32767 for value in axes)
    require(abs(math.hypot(x, y, z)-1) < .002 and abs(math.hypot(a, b, c)-1) < .002
            and abs(x*a+y*b+z*c) < .002, "Invalid chair axes")
    return math.degrees(math.atan2(z, x*b-y*a))


class ChairGuest(peers.route.Guest):
    """Use the ordinary peer PLATFORM stream; no live file or AI access."""
    def __init__(self, *args):
        super().__init__(*args)
        self.chairs = {}

    def fix_axis(self):
        if not self.fixed:
            self.writer.write(b"PLATFORMS\nRIDERS\n")
        super().fix_axis()

    async def receive(self):
        line = await super().receive()
        if line.startswith("PLATFORM "):
            _, stamp, *fields = line.split()
            self.chairs[int(stamp)] = platform(fields)
        return line


class Pilot:
    """Use only the common socket frames. Replay the same decisions at audit."""
    def __init__(self, *, guest=False, arrival_v2=False):
        self.guest = guest
        self.arrival_v2 = arrival_v2
        self.moving = self.death = None
        self.last_bank_key = 0
        self.started = self.contact = self.arrival = self.stop = None
        self.rider_contact = None
        self.ready = 0
        self.closest = self.boarding = self.last = None
        self.leg = self.still = 0
        self.request = self.jump = self.departed = self.handback = None
        self.lifted = False
        self.destination = DestinationControls()
        self.platform = None
        self.gate = 0
        self.banks = []

    def ride(self, frame):
        """Track actual bank, including drift on bends and delayed key releases."""
        if not self.platform or not self.platform.endswith(",R1"):
            return IDLE
        distance = math.dist(frame.xyz[0], PORTAL)
        if distance < 24:
            if distance < PROFILE.radius:
                self.rider_contact = self.rider_contact or frame.tick
            return IDLE  # Keep the terminal approach neutral, including mounted #42.
        if self.guest:
            # The boarding key cannot claim this trip. Leave room for fresh
            # TIMED neutral heartbeats after the fixed rider starts moving.
            if math.dist(frame.xyz[0], CHAIR) < 4:
                return IDLE
            self.moving = self.moving or frame.tick
            if frame.tick-self.moving < 12:
                return IDLE
        angle = bank(self.platform)
        if self.gate < len(BANKS):
            gap = math.dist(frame.xyz[0], BANKS[self.gate][0])
            if gap < 3:
                self.banks.append((frame.tick, round(angle, 2)))
                self.gate += 1
        # At 45 units/s the support leads by nearly six units. Start
        # reversing before the chair reaches a closely spaced obstruction.
        aim = self.gate
        if aim < len(BANKS) and math.dist(frame.xyz[0], BANKS[aim][0]) < 8:
            aim += 1
        target = 0
        if aim < len(BANKS) and math.dist(frame.xyz[0], BANKS[aim][0]) <= 62:
            target = BANKS[aim][1]
        elif not self.gate:
            return IDLE  # Initial hold, including the boarding animation.
        error = (target-angle+180) % 360-180
        # 160 deg/s at full deflection. Brake ahead of the #20 -> #19
        # orientation filter and the timed socket's release echo.
        key = LEFT if error < 0 else RIGHT
        # A staged clone has no KEYS echo. Use our last request for braking;
        # the physical feedback is still the measured #19 bank.
        held = self.last_bank_key if self.guest else frame.held[0]
        if abs(error) < (22 if held == key else 12):
            return IDLE
        return (0, key, 0, 0) if self.guest else (key, 0, 0, 0)

    def board(self, frame, clip, previous):
        """Walk into #19, dwell, then make one acknowledged vertical jump."""
        t, pos, held = frame.tick, frame.xyz[1], frame.held[1]
        if t-self.started > 900:
            self.stop = "approach_stalled"
            return 0
        if self.leg < len(WALK):
            target = WALK[self.leg]
            if math.dist(pos[:2], target) > 1:
                return steer(pos, target)
            self.leg += 1
            if self.leg < len(WALK):
                return steer(pos, WALK[self.leg])

        if self.request:
            if held & JUMP and not self.jump:
                self.jump = t
            if not self.jump:
                if t-self.request >= 15:
                    self.stop = "jump_unapplied"
                    return 0
                return JUMP
            self.lifted |= pos[2] > CHAIR[2]+1.5
            if t-self.jump < 16:
                return JUMP
            if not self.lifted:
                if t-self.jump > 45:
                    self.stop = "jump_blocked"
                return 0

        gap = math.dist(pos[:2], CHAIR[:2])
        if clip not in GROUND or abs(pos[2]-CHAIR[2]) > .4:
            self.still = 0
            return 0
        speed = math.dist(pos[:2], previous[:2])
        if gap > .3:
            self.still = 0
            # Brake before the outer lip (only .60 beyond #19). Allow the
            # last few timed writes and the actor's inertia to run out.
            if gap < 1.6 and (gap < 7*speed+.2 or (not held and speed > .015)):
                return 0
            return steer(pos, CHAIR)
        self.still = self.still+1 if not held and speed < .015 else 0
        if self.still >= 60 and not self.request:
            self.still = 0
            self.request = t
            return JUMP
        if self.still >= 90 and self.lifted:
            self.stop = "boarding_blocked"
        return 0

    def step(self, level, frame, free, poses):
        t = frame.tick
        if level == TARGET:
            self.arrival = self.arrival or t
            test = self.destination
            # SCENE stays zero during the Seat_11 ride. Wait for the guests
            # to actually rejoin P1 at the landing, after the camera pan.
            if (not test.release and free and frame.held == IDLE and
                    all(math.dist(p, chair.LANDING) < .5 and math.dist(p, frame.xyz[0]) < .25
                        for p in frame.xyz)):
                test.release = t
                if self.arrival_v2 and self.rider_contact and not self.handback:
                    # The 18-frame reverse can finish mid-turn. Use the same
                    # full P1 pulse as Learn_31, with the original directions.
                    test.primary_pulse = peers.PRIMARY_PULSE
            command = test.step(not free, frame)
            if len(test.moves) == 5 and test.idle >= hub.RELEASE:
                self.stop = "observation_end"
            return command
        require(level == SOURCE and not self.arrival, "Unexpected visit")
        previous, pos = self.last, frame.xyz[1]
        self.last = pos
        distance = math.dist(pos, PORTAL)
        chair_distance = math.dist(pos, CHAIR)
        if self.boarding is None or chair_distance < self.boarding[0]:
            self.boarding = (chair_distance, t)
        if self.closest is None or distance < self.closest[0]:
            self.closest = (distance, t)
        if not self.started:
            self.ready = self.ready+1 if free and frame.held == IDLE else 0
            if self.ready < hub.SETTLE:
                return IDLE
            self.started = t
        if not free:
            return IDLE
        # #19 attaches fixed Ray, not the guest. The latter can stay at the
        # station longer than the entire approach timeout, even mid-jump.
        ray = frame.xyz[0]
        if not self.departed and math.dist(ray, SPAWN) > 5:
            self.departed = t
        if not self.departed:
            return (0, self.board(frame, poses[1] >> 16, previous), 0, 0)
        if not self.handback:
            if math.dist(ray, CHAIR) > 30 and all(math.dist(p, ray) < .25 for p in frame.xyz[1:]):
                self.handback = t
                return IDLE
            command = self.ride(frame)
            self.last_bank_key = command[1]
            return command
        if t-self.handback < 12:
            return IDLE
        if distance < PROFILE.radius:
            self.contact = self.contact or t
            if t-self.contact > 90:
                self.stop = "contact_without_exit"
            return IDLE
        return (0, steer(pos, PORTAL), 0, 0)


def seat_receipts(path, clock, *, opening=False, steering=False, mounted_end=None):
    """A closed two-visit audit may also prove the mounted three-event prefix."""
    sidecar = path.with_suffix(".trace.seat")
    files = list(path.parent.glob("*.trace.seat"))
    if opening and not files:
        return None  # r15 or a newer run that never hit the guest ZDD.
    require(files == [sidecar], "Expected exactly one Seat_10 .trace.seat")
    ticks, identity = {}, None
    with sidecar.open(encoding="ascii") as stream:
        for line in stream:
            m = RECEIPT.fullmatch(line)
            require(m, "Malformed or foreign Seat_10 receipt")
            n, event = int(m[1]), m[2]
            if opening and n > max(clock):
                continue  # Ignore the failed host's shutdown tail.
            binding = tuple(map(int, m.group(3, 4, 5)))
            owner, lease, socket = binding
            # A fresh four-claim run has no reserved/reconnected identities.
            # Keep the native 64-bit actor lease separate from the TCP generation.
            require(n in clock and owner == socket < 2**32 and lease < 2**64 and
                    identity in (None, binding), "Stale Seat_10 receipt or guest binding")
            identity = binding
            require(not ticks.keys() & {"VETO", "CANCEL"}, "Receipt after failed guest boarding")
            if opening and event in ("VETO", "CANCEL"):
                require((event == "VETO" and len(ticks) == 1) or
                        (event == "CANCEL" and 1 <= len(ticks) < len(STAGES)),
                        "Unexpected Seat_10 failure")
            else:
                require(len(ticks) < len(STAGES) and event == STAGES[len(ticks)],
                        f"Unexpected Seat_10 receipt {event}")
            require(not ticks or clock[n] > max(ticks.values()), "Reversed Seat_10 clock")
            ticks[event] = clock[n]
    mounted = steering and not opening and mounted_end is not None and tuple(ticks) == STAGES[:3]
    require(ticks and (opening or mounted or tuple(ticks) == STAGES), "Incomplete Seat_10 guest ride")
    if tuple(ticks) == STAGES:
        c, commit, rider, unlink, handback = ticks.values()
        require(commit == c+1 and rider == commit+1 and handback-unlink >= 12 and
                handback-c <= (LIMIT if steering else 3600),
                "Wrong Seat_10 wait, rider or handback timing")
    trip = dict(guest=2, owner=owner, lease=lease, socket=socket, fixed=1, mask=14, ticks=ticks)
    if mounted:
        c, commit, rider = ticks.values()
        require(c+1 == commit == rider-1 and rider < mounted_end-1 and
                mounted_end == max(clock.values()), "Wrong mounted departure timing")
        trip["mounted_exit"] = mounted_end
    if steering:
        trip["steering"] = True
    return trip


def mounted_edges(hero, controllers, expected, end):
    """Ray stays in I26/R12 except for P130's complete same-traversal return."""
    require([e[:4] for e in controllers] == [(19, 1, 4, 4), (19, 4, 2, 6), (20, 1, 2, 8)]
            and [edge for _, edge in hero[:8]] == expected[:8]
            and hero[7][0] <= controllers[-1][4] < end-1, "Wrong mounted chair or fixed Ray path")
    hits = []
    for i in range(8, len(hero), 4):
        t = hero[i][0]
        require((hits[-1] if hits else controllers[-1][4]) < t < end and
                hero[i:i+4] == [(t, edge) for edge in
                                ((0, 26, 15), (1, 12, 14), (0, 15, 26), (1, 14, 12))],
                "Incomplete or mistimed mounted hit")
        hits.append(t)
    return hits


def departure_path(path, clock, trip, *, crash=None, opening=False):
    """The damage branch shares only the hold and mounting prefix."""
    visit, = parse_trace(path.read_bytes())
    ticks = trip["ticks"]
    contact, commit = ticks["CONTACT"], ticks["COMMIT"]
    mounted = trip.get("mounted_exit")
    last = mounted or crash or ticks["UNLINK"]
    through = mounted or (ticks["CANCEL"] if crash else ticks["HANDBACK"]-1)
    hero, controllers = [], []
    for _, local, key in visit["rows"]:
        uid = key[1]
        if uid not in (1, 19, 20):
            continue
        if opening and local > len(clock):
            continue
        require(local in clock, "Foreign chair edge clock")
        t = clock[local]
        if uid == 1:
            if commit <= t <= through:
                require(key[2:4] == (0, 0), "Wrong fixed Ray identity")
                hero.append((t, key[4:]))
        else:
            require(commit <= t <= last and key[2:5] == (13, uid-1, 0),
                    "Wrong chair/support identity or timing")
            controllers.append((uid, *key[5:], len(hero), t))
    # #19 can board Ray out of I2 or I42. The engine can run his next
    # behavior on this traversal or the next, independently of #20.
    expected = [(1, 4, 14), (0, 2, 10), (0, 10, 11), (1, 14, 2),
                (1, 2, 14), (0, 11, 10), (0, 10, 26), (1, 14, 12),
                (0, 26, 10), (1, 12, 14), (0, 10, 4), (1, 14, 5), (0, 4, 27),
                (0, 27, 3), (1, 5, 3), (0, 3, 41), (1, 3, 1), (0, 41, 2), (1, 1, 4)]
    if len(hero) > 1 and hero[1][1] == (0, 42, 10):
        expected[1] = hero[1][1]
    if mounted:
        trip["hits"] = mounted_edges(hero, controllers, expected, mounted)
        require(hero[1][0] == commit, "Wrong fixed Ray boarding clock")
    else:
        if crash:
            expected = expected[:8]+[(0, 26, 15), (1, 12, 14), (1, 14, 2), (0, 15, 22), (1, 2, 1)]
        # #19 changes both controllers before Ray consumes collider 52. Ray
        # can run later in this traversal or in the next, never split the fall.
        require([edge for _, edge in hero] == expected and hero[1][0] == commit and
                (hero[8][0] in (crash, crash+1) and all(t == hero[8][0] for t, _ in hero[8:]) if crash else
                 hero[9][0] == last and hero[-1][0] <= through-11), "Wrong fixed Ray ride or landing")
        require([e[:3] for e in controllers] == [(19, 1, 4), (19, 4, 2), (20, 1, 2),
                                                 (20, 2, 3), (19, 2, 5 if crash else 3)] and
                controllers[0][3] >= 4 and controllers[1][3] == 6 and controllers[-1][3] == 8,
                "Wrong #19 chair or #20 support path")
    gate, hits, support = [], [], []
    running, reads, dispatched = [], [], False
    collision, clear, rotation, damage, release, reaction = [], [], [], [], [], []
    for level, local, actor, rule, node, value in rows(path.with_suffix(".trace.ai")):
        if crash and int(local) > through or opening and int(local) > len(clock):
            break
        require(level == PROFILE.level and int(local) in clock, "Foreign chair AI")
        t = clock[int(local)]
        if node in ("CHAIR_DRIVER", "CHAIR_AXIS"):
            require(trip.get("delegated"), "Borrowed chair pad on P1 route")
        if mounted:
            require(not node.startswith(("eProc_SetMainActor", "eProc_PlayerIsDead")) and
                    not (actor == "19" and node in ("eProc_HierFreeFather", "eProc_SetColliderType")),
                    "Mounted party released, substituted or damaged by chair")
            if (actor, rule, node) == ("19", "1", "eCond_IsCustomBitSet") and t >= controllers[1][4]:
                require(value == "0", "Chair completion before mounted exit")
                running.append(t)
            if (actor, rule, node) == ("42", "6", "eProc_ChangeMap"):
                dispatched = True
            if (actor, rule, node, value) == ("1", "1", "eProc_ReadAnalogJoystick", "-1") and t >= hero[7][0]:
                reads.append(t)
            if trip.get("delegated") and node == "CHAIR_DRIVER" and t not in trip["hits"]:
                require(reads and reads[-1] == t, "Missing Ray pad read before #20")
            if t == mounted and actor == "20" and "pad_end" not in trip:
                # The successful #42 return switches RIDE to EXIT. A later
                # #20 still rotates but can no longer borrow the guest pad.
                trip["pad_end"] = mounted-int(dispatched)
        elif trip.get("delegated") and not crash and t >= controllers[-2][4]:
            if (actor, rule, node, value) in (
                    ("20", "1", "eProc_ChangeOneCustomBit", "-1"),
                    ("19", "1", "eCond_IsCustomBitSet", "1"),
                    ("19", "1", "eProc_HierFreeFather", "-1")):
                release.append((t, node))
        if actor == "19" and node == "eCond_CollideWithNothing":
            require(rule == "2" and value in ("0", "1"), "Wrong #19 collision test")
            (clear if value == "1" else collision).append(t)
        if t == crash and actor == "19" and node in (
                "eCond_CollideWithNothing", "eProc_SetColliderType", "COLLIDER_TYPE", "eProc_HierFreeFather",
                "eProc_ChangeComport", "eProc_ChangeMyComport"):
            damage.append((rule, node, value))
        if crash and trip.get("delegated") and t == hero[-1][0] and actor == "1" and node in (
                "eCond_HitByCollider", "eProc_ChangeMyComportAndMyReflex", "eProc_ChangeMyComportReflex"):
            # Guest captures also watch #1. The hit must follow the end of
            # #19's damage macro even when both run on the same tick.
            require(damage and damage[-1] == ("2", "eProc_ChangeMyComport", "-1"),
                    "Ray reacted before chair damage")
            reaction.append((rule, node, value))
        if (actor, rule, node, value) == ("20", "4", "eProc_RotatePersoAroundY", "-1"):
            rotation.append(t)
        if (actor, rule) == ("19", "2"):
            if node == ZDD and value == "1":
                hits.append(t)
            if t == contact and node in (ZDD, "eCond_Ou", "eMetaAction_FrozenWait"):
                gate.append((node, value))
        if (actor, rule, node, value) == ("20", "1", "eCond_IsCustomBitSet", "1"):
            support.append(t)
    require(hits == [contact] and gate == [(ZDD, "1"), ("eCond_Ou", "1"),
                                         ("eMetaAction_FrozenWait", "-1")] and
            support and commit <= support[0] < last, "Missing #19 guest gate or #20 signal")
    require(collision == ([crash] if crash else []), "Wrong #19 collision outcome")
    if mounted:
        require(clear == list(range(controllers[1][4], mounted+1)) and running and
                running[-1] >= mounted-1 and rotation == list(range(controllers[2][4], mounted+1))
                and dispatched, "Incomplete mounted collision, completion or rotation stream")
        if trip.get("delegated"):
            require([t for t in reads if t not in trip["hits"]] ==
                    [t for t in range(hero[7][0], mounted+1) if t not in trip["hits"]],
                    "Incomplete mounted Ray analog reads")
        trip["roll_loop"] = [rotation[0], rotation[-1]]
        return
    if crash:
        require(controllers[-2][4] == controllers[-1][4] == crash and
                clear == list(range(controllers[1][4], crash)), "Missing #19 pre-impact path")
        require(damage == [("2", "eCond_CollideWithNothing", "0"), ("2", "eProc_SetColliderType", "-1"),
                           ("0", "COLLIDER_TYPE", "52"),
                           ("2", "eProc_HierFreeFather", "-1"), ("2", "eProc_ChangeComport", "-1"),
                           ("2", "eProc_ChangeMyComport", "-1")], "Missing native chair damage branch")
        if trip.get("delegated"):
            hit = ("1", "eCond_HitByCollider", "1")
            change = ("1", "eProc_ChangeMyComportAndMyReflex", "-1")
            require(reaction == [hit, change, hit, ("1", "eProc_ChangeMyComportReflex", "-1"), change],
                    "Missing fixed Ray collider reaction")
    if crash or trip.get("steering"):
        require(rotation and controllers[2][4] <= rotation[0] <= rotation[-1] <= controllers[-2][4]
                and rotation == list(range(rotation[0], rotation[-1]+1)),
                "Missing #20 roll loop")
        trip["roll_loop"] = [rotation[0], rotation[-1]]
    if trip.get("delegated"):
        require(rotation[0] >= hero[7][0] and rotation[-1] == controllers[-2][4]-1,
                "Incomplete delegated roll loop")
        trip["support_end"] = controllers[-2][4]
        if not crash:
            require(release == [(trip["support_end"], "eProc_ChangeOneCustomBit"),
                                (controllers[-1][4], "eCond_IsCustomBitSet"),
                                (last, "eProc_HierFreeFather")], "Missing native chair release")
    return hero[-1][0]


def controller(path, clock, end, *, mounted=False):
    """Bind the two native AI steps to the single, autosaving wire EXIT."""
    raw = path.read_bytes()
    visit, = parse_trace(raw)
    require(raw.splitlines()[0] == b"VISIT 1 Seat_10", "Expected cold Seat_10 start")
    require(not visit["placements"] and not visit["entries"] and
            list(visit["automatic"].values()) == [("SCENE", 38, 1), ("END_SCENE", 38, 1)] and
            visit["boundary"] == dict(tick=end, event="EXIT", target=TARGET, group=0),
            "Wrong or forced departure")
    edges = [(local, key[2:]) for _, local, key in visit["rows"] if key[1] == 42]
    require([edge for _, edge in edges] == [(27, 33, 0, 1, 3), (27, 33, 0, 3, 5),
                                            (27, 33, 0, 5, 2)], "Wrong #42 direct path")
    init, contact, dispatch = (n for n, _ in edges)
    require(init in clock and init < contact == dispatch-1 and clock.get(contact) == end-1
            and clock.get(dispatch) == end, "Broken two-frame exit clock")
    calls, events, before = [], [], []
    previous = 0
    for level, stamp, actor, rule, node, value in rows(path.with_suffix(".trace.ai")):
        n, uid, r, v = map(int, (stamp, actor, rule, value))
        require(level == PROFILE.level and n in clock and n >= previous, "Foreign or stale AI row")
        previous = n
        if node.startswith("eProc_ChangeMap"):
            calls.append((n, uid, r, node, v))
        if mounted and uid == 42 and n < contact:
            before.append((n, r, node, v))
        if uid == 42 and (n >= contact or node in ("eProc_SetUsedExitIdentifier", "eProc_SetHitPointsInit")
                          or (node, v) == ("eCond_Lesser", 1)):
            events.append((n, r, node, v))
    # Procedures are logged before evaluating their operands (GetHitPoints).
    # I2 can continue scanning the remaining selectors after ChangeMap.
    prefix = [(contact, 1, node, value) for node, value in (
        ("eFunc_DistanceToPerso", -1), ("eCond_Lesser", 1), ("eProc_ChangeOneCustomBit", -1),
        ("eCond_Equal", 1), ("eProc_SetActionReturn", -1), ("eProc_ChangeMyComport", -1))]
    prefix += [(dispatch, 1, node, -1) for node in (
        "eProc_ChangeMyComport", "eProc_SetUsedExitIdentifier", "eProc_SetHitPointsInit", "eFunc_GetHitPoints")]
    prefix += [(dispatch, r, "eCond_Equal", int(r == PROFILE.rule)) for r in range(1, PROFILE.rule+1)]
    prefix.append((dispatch, PROFILE.rule, "eProc_ChangeMap", -1))
    require(events[:len(prefix)] == prefix and calls == [(dispatch, 42, 6, "eProc_ChangeMap", -1)]
            and not any(r <= PROFILE.rule for _, r, _, _ in events[len(prefix):]),
            "Missing unique #42 range, HP save or selector 41 request")
    if mounted:
        require(before[-2:] == [(contact-2, 1, "eFunc_DistanceToPerso", -1),
                                (contact-2, 1, "eCond_Lesser", 0)] and
                all(node == "eCond_Equal" and v == 0 for _, _, node, v in events[len(prefix):]),
                "Missing last #42 miss or conflicting selector")
    return clock[contact]


def visible(world):
    actors = [v.split(",") for v in world[4:] if v.startswith("42,")]
    if not actors:
        return False
    actor, = actors
    require(actor[1:3] == ["Gen_STH", "STH_teleport"] and
            math.dist(tuple(map(float, actor[6:9])), PORTAL) < .002, "Wrong portal identity")
    return int(actor[3]) & (1 | 4 | 16) == 4


def departure_frame(t, parts, frames, health, trip, *, crash=None):
    """WORLD is post-step. RIDER first confirms the preceding COMMIT's link."""
    ticks = trip["ticks"]
    contact, commit, rider = ticks["CONTACT"], ticks["COMMIT"], ticks["RIDER"]
    mounted = trip.get("mounted_exit")
    unlink = crash or ticks.get("UNLINK")
    handback = ticks.get("HANDBACK")
    f = frames[t]
    ray = f.xyz[0]
    if not contact <= t <= (mounted or crash or handback):
        return
    require(parts["SCENE"] == parts["EGATE"] == ["0"], "Locked Seat_10 ride")
    if t == contact:
        require(math.dist(ray, SPAWN) < 2 and math.dist(f.xyz[1], CHAIR) < 4 and
                all(math.dist(f.xyz[i], CHAIR) > 5 for i in (0, 2, 3)),
                "Not a P2-only chair approach")
    riders = {}
    for item in parts.get("PLATFORM", [])[1:]:
        uid, *_, mask = item.split(",")
        if mask.startswith("R"):
            require(uid not in riders, "Duplicate chair platform")
            riders[uid] = int(mask[1:])
    aboard = commit <= t and (mounted is not None or t < unlink)
    require(riders.get("19", 0 if unlink and t >= unlink and not crash else None) == int(aboard) and
            not any(mask for uid, mask in riders.items() if uid != "19"),
            f"Wrong Seat_10 rider at {t}")
    if mounted and aboard:
        bank(platform(parts["PLATFORM"]))
    if mounted or t < unlink:
        centers = []
        for uid, model in (("19", "YLT_SiegeRusse"), ("20", "BNT_SupportDuSi")):
            obj, = [v.split(",") for v in parts["WORLD"][4:] if v.startswith(uid+",")]
            require(obj[1:3] == ["new_chaise_russ", model] and int(obj[3]) & 21 == 4,
                    f"Wrong chair/support at {t}")
            centers.append(tuple(map(float, obj[6:9])))
        # #19 tracks #20 with gain 7.7. At 45 units/sec the lag
        # alone can exceed the old five-unit slow-ride bound.
        require(math.dist(*centers) < (7 if trip.get("steering") else 5) and
                math.dist(centers[0], ray if aboard else CHAIR) < 1, f"Unbound chair at {t}")
    if rider <= t:
        steering = (trip.get("steering") and not trip.get("delegated") and (mounted or crash or t < unlink) and
                    f.held in ((LEFT, 0, 0, 0), (RIGHT, 0, 0, 0)))
        previous = health[t-1] if mounted else health[commit]
        if mounted and t in trip["hits"]:
            require(0 < health[t][0] < previous[0], f"Missing nonfatal mounted HP loss at {t}")
            previous = (health[t][0], *previous[1:])
        require((f.held == IDLE or steering) and health[t] == previous,
                f"Input or HP change during ride at {t}")
        require(math.dist(ray, frames[t-1].xyz[0]) < 6, f"Discontinuous fixed Ray ride at {t}")
        if t != handback:
            require(all(math.dist(f.xyz[i], frames[commit].xyz[i]) < .25 for i in (1, 2, 3)),
                    f"Guest moved during staging at {t}")
        else:
            floor = frames[t-12].xyz[0]
            require(math.dist(frames[unlink-1].xyz[0], CHAIR) > 30 and
                    all(math.dist(frames[k].xyz[0], floor) <= .051 for k in range(t-12, t)) and
                    all(math.dist(p, floor) < .25 for p in f.xyz), "Unsupported Seat_10 handback")


def travel_window(frames, axes, start, through):
    for t in range(start+11, through+1):
        sample = [frames[k] for k in range(t-11, t+1)]
        if (sample[0].held[1] & 15 and all(f.held == sample[0].held for f in sample)
                and sum(f.tick in axes for f in sample) >= 3):
            move = motion(sample, 1)
            if move["moved"]:
                return move
    raise ValueError("No sustained input-driven P2 travel")


def p2_travel(path, clock, frames, axes, start, through, trip=None, *, opening=False):
    handback = trip["ticks"].get("HANDBACK") if trip else None
    seats = (2, 3, 4) if trip else (2,)
    require(start and start < through and math.dist(frames[1].xyz[1], SPAWN) < 1 and
            math.dist(frames[start].xyz[1], SPAWN) < 2, "Missing normal P2 spawn")
    require(all(f.held == (0, f.held[1], 0, 0) or
                trip and trip.get("steering") and trip["ticks"]["RIDER"] <= t < trip["ticks"].get("UNLINK", through+1)
                and f.held in ((LEFT, 0, 0, 0), (RIGHT, 0, 0, 0))
                for t, f in frames.items() if t <= through) and
            all(math.dist(frames[t-1].xyz[i-1], frames[t].xyz[i-1]) < 3
                for t in range(start+1, through+1) if t != handback for i in seats),
            "Competing input or discontinuous approach")
    expected = dict.fromkeys(seats, start)
    leases, grounded, dynamics = {}, {}, {}
    max_local = max(clock)
    for tag, local, seat, gen, level, wanted, bound, actual, _, flags, _, *xyz in rows(
            path.with_suffix(".movement.log")):
        i = int(seat)
        if not trip and i != 2:
            continue
        if (opening or not handback) and int(local) > max_local:
            continue  # Shutdown after the last common tick of a failed run.
        require(i in seats and int(local) in clock, "Unexpected guest movement clock")
        t = clock[int(local)]
        if t > through and not handback:
            continue
        if t < start:
            continue
        key = frames[t].held[i-1]
        point = tuple(map(float, xyz))
        # MOVE1 samples before mechanics, after the allocation batch. Only
        # HANDBACK uses the preceding Ray template instead of the old clone.
        anchor = frames[t-1].xyz[0 if t == handback else i-1]
        require(tag == "MOVE1" and t == expected[i] and level == PROFILE.level and
                0 < int(gen) < 2**64 and leases.setdefault(i, int(gen)) == int(gen) and
                int(wanted) == int(actual) == key and not key & ~int(bound) and
                math.dist(point, anchor) < .001, f"Wrong P{i} lease, position or applied input at {t}")
        if i == 2:
            dynamics[t-1] = int(flags)
        if trip and trip["ticks"]["RIDER"] <= t <= (handback+12 if handback else through):
            require(int(flags) in (0, 1), f"Attached or busy guest P{i} at {t}")
            if handback and handback < t <= handback+12 and int(flags) == 1 and math.dist(
                    point, frames[handback].xyz[0]) < .25:
                grounded.setdefault(i, t-1)
        expected[i] += 1
    require(all(t == through+1 for t in expected.values()), "Missing guest movement")
    stop = trip["ticks"]["CONTACT"] if trip else through
    travel = dict(seat=2, generation=leases[2], movement=travel_window(frames, axes, start, stop))
    if trip:
        require(leases[2] == trip["lease"] and len(set(leases.values())) == 3 and
                (not handback or len(grounded) == 3),
                "Wrong chair lease or no supported guest return")
        travel.update(guest_leases=leases, grounded=grounded)
    return dynamics, travel


def approach(path, clock, frames, active, axes, trigger, start, trip):
    """No direct seat opcode is logged. Require a unique physical candidate."""
    distances = [math.dist(pos, PORTAL) for pos in frames[trigger].xyz]
    if trip.get("mounted_exit"):
        require(trigger == len(frames)-1 and {trigger-2, trigger, trigger+1} <= active and
                math.dist(frames[trigger-2].xyz[0], PORTAL) >= PROFILE.radius > distances[0] and
                math.dist(frames[trigger+1].xyz[0], PORTAL) < PROFILE.radius and
                all(math.dist(p, PORTAL) >= PROFILE.radius for f in frames.values() for p in f.xyz[1:]) and
                all(frames[t].held == IDLE for t in (trigger, trigger+1)),
                "Not an isolated mounted P1 contact")
        _, travel = p2_travel(path, clock, frames, axes, start, len(frames), trip)
        return dict(actor=42, seat=1, trigger=trigger, distances=distances, boarding=travel)
    require(trigger in active and distances[1] < PROFILE.radius and
            all(math.dist(f.xyz[i], PORTAL) >= PROFILE.radius for f in frames.values() for i in (0, 2, 3)),
            "Not an isolated P2 contact")
    _, travel = p2_travel(path, clock, frames, axes, start, len(frames), trip)
    travel["exit_movement"] = travel_window(frames, axes, trip["ticks"]["HANDBACK"]+12, trigger)
    return dict(actor=42, trigger=trigger, distances=distances, **travel)


def life_samples(path, length, handback=None, *, arrival=None):
    """LIFE is periodic, unlike the per-step floor checks underlying HANDBACK."""
    seen = []
    for kind, stamp, *fields in rows(path.with_suffix(".life.log")):
        if arrival and kind == "HOST_VIEW" and int(stamp) > length:
            continue  # Peers can close before the engine's last traversal.
        require(kind in ("LIFE", "PAUSE", "MARKER_SAVE"), "Interrupted party life")
        if kind != "LIFE" or int(stamp) > length:
            continue
        t = int(stamp)
        dead, timer, ground, safe, action = map(int, fields)
        require(not (dead or timer or action) and 0 <= ground <= 15 and not safe & ~ground,
                f"Death or recovery at {t}")
        if handback and handback-12 <= t < handback:
            require(ground & 1, "Fixed Ray not grounded before handback")
        if arrival and t == arrival//60*60:
            require(safe & 1, "No safe Seat_11 floor before camera release")
        seen.append(t)
    require(seen == list(range(60, length+1, 60)), "Missing native LIFE coverage")


def mounted_health(folder, raw, end, samples, trip, travel, checkpoint):
    """Bind the primary OSP3 bytes to this listener, both native reads and the refresh."""
    _, block = decode_entry(raw, TARGET, end)
    epoch = block.epoch
    if trip.get("arrival_pilot"):
        require(epoch == listener(folder, (PROFILE.level, chair.LEVEL)), "Wrong mounted listener")
    leases = travel["guest_leases"]
    arrival = trip["arrival"]
    require(block.presence == block.continuation == 15 and
            [leases[i] for i in (2, 3, 4)] == arrival["leases"] and
            [r[0] for r in block.rows] == [1, 2, 3, 4] and
            [r[1] for r in block.rows]+[r[2] for r in block.rows] == list(arrival["vitals"]) and
            block.fixed[3] == block.fixed[0], "Unbound mounted health, save byte or listener")

    def receipt(phase, level, t, seat):
        body = block.rows[seat-1][1:] if seat else block.fixed
        return ["OHP1", phase, level, *map(str, (t, seat, seat, leases.get(seat, seat), *body))]

    records = [r for r in rows(folder/"survey.log") if r[0] == "OHP1"]
    # Native ChangeMap publishes before the last life step. OSP3 itself
    # and BOUNDARY still use the dispatch/world tick, never this offset.
    expected = [receipt("EXIT", PROFILE.level, end-1, i) for i in range(5)]
    expected += [receipt("ENTRY", chair.LEVEL, 0, i) for i in (0, 2, 3, 4)]
    # The observer can discard cached rows while #1 is under #51. If
    # retained, all three BINDs are on the pre-step clock of the refresh.
    release = arrival["release"]
    if any(r[1] == "BIND" for r in records):
        expected += [receipt("BIND", chair.LEVEL, release-1, i) for i in (2, 3, 4)]
    # A real post-release overlap with #52 may also publish OSC8 EXIT rows.
    final = folder/"final"
    captures = [r for r in rows(final/"checkpoint.log") if r[0] == "CAPTURE"]
    _, target = sorted(folder.glob("*.trace"))
    markers = [r for r in rows(target.with_suffix(".life.log")) if r[0] == "MARKER_SAVE"]
    if checkpoint:
        slot = Progress.for_campaign(folder/"campaign.json", 2)
        label, record = slot.choice(chair.LEVEL, len(samples))
        require(label == "primary" and record[0] == checkpoint and end+release < checkpoint and
                record[1] == (final/"checkpoint.txt").read_bytes() and
                record[2] == (final/"checkpoint-state.bin").read_bytes() and
                record[2][:4] == b"OSC8" and record[2][-60:-4] == raw[-60:-4] and
                captures == [["CAPTURE", *record[1].decode("ascii").split(), "OVERLAP"]],
                "Unbound Seat_11 checkpoint or health")
        require(len(markers) == 1 and len(markers[0]) == 13 and
                markers[0][1:4] == [chair.LEVEL, str(checkpoint), "52"] and markers[0][5:7] == ["15", "0"],
                "Missing Seat_11 marker receipt")
        seat = int(markers[0][4])
        anchor = tuple(map(float, markers[0][7:10]))
        require(1 <= seat <= 4 and math.dist(anchor, samples[checkpoint]["xyz"][seat-1]) <= 1.50001,
                "Unbound Seat_11 marker overlap")
        expected += [receipt("EXIT", chair.LEVEL, checkpoint-end, i) for i in range(5)]
    else:
        require(not captures and not markers and trip.get("arrival_pilot"), "Missing mounted listener or checkpoint")
    require(records == expected, "Wrong OHP1 departure, entry or refresh")
    return dict(epoch=epoch, fixed=block.fixed, rows=block.rows)


def committed(folder, end, *, trip=None, samples=None, travel=None):
    """Reopen the durable primary pair and compare to both native processes."""
    path = folder/"campaign.json"
    initial = committed_campaign(folder/"initial")
    game = committed_campaign(folder)
    info = host.recovery_report(path, game)
    require(initial.revision == 1 and initial.level == PROFILE.level and initial.entry is None
            and initial.campaign_id == game.campaign_id and game.revision == 2
            and game.previous == PROFILE.level and game.level == chair.LEVEL
            and game.visited == (PROFILE.level, chair.LEVEL) and info["campaign"] == "campaign"
            and info.get("entry") == "primary" and not info["pending_ledger"] and not info["completed"],
            "Missing primary Seat_10 -> Seat_11 campaign commit")
    require((folder/"transition.txt").read_text().lower().split() == [str(end), TARGET] and
            (folder/"exit-proof.txt").read_text().lower().split() == [str(end), SOURCE, TARGET, "0"],
            "Missing native transition proof")
    tick, previous, exit_id, counter = map(int, (folder/"transition-entry.txt").read_text().split())
    require((tick, previous, exit_id) == (end, 40, 1) and game.entry == (40, 1, counter),
            "Wrong native entry bytes")
    raw = transfer(folder, game, end)
    final = folder/"final"
    require(raw == (folder/"checkpoint-state.exit").read_bytes()
            == (final/"checkpoint-state.entry").read_bytes(), "Unbound World transfer")
    lines = (final/"entry-update.log").read_text().splitlines()
    applied(lines, TARGET, raw)
    receipts = [line for line in (final/"checkpoint.log").read_text().splitlines()
                if line.startswith(("ENTRY ", "REJECT ", "RESTORE ", "REVISIT ", "PREVIEW "))]
    require(receipts == ["ENTRY Seat_11 PLAYER"], "Missing native player entry")
    ledger = folder/"collectibles.exit"
    outgoing = ledger.read_bytes() if ledger.exists() else None
    require(cp.read_ledger(path, game.campaign_id, SOURCE) == outgoing and
            (outgoing is None or cp.ledger_items(outgoing, SOURCE, end)), "Lost Seat_10 ledger")
    result = dict(revision=game.revision, entry=game.entry, entry_sha256=hashlib.sha256(raw).hexdigest(),
                  checkpoint=info["tick"], ledgers=info["ledgers"])
    if trip and trip.get("mounted_exit"):
        require(counter == 0 and not any((base/"transition.tmp").exists() for base in (folder, final)),
                "Unpromoted or wrong mounted entry")
        for i, field in enumerate(("flags", "cells"), 4):
            saved = list(map(int, lines[i].split()[2:]))
            require(saved == samples[end-1][field] == samples[end+1][field] and samples[end][field] in (None, saved),
                    f"Lost mounted World {field}")
        require(outgoing and outgoing.startswith(b"OSL2") and
                list(cp.HEADER.unpack_from(outgoing)[3:6]) == samples[end]["credit"],
                "Missing mounted Lum ledger or credit mismatch")
        result["health"] = mounted_health(folder, raw, end, samples, trip, travel, info["tick"])
    return result


class NoDeparture(ValueError):
    """Keep a failed one-visit replay out of the successful audit path."""
    def __init__(self, report):
        self.report = report
        super().__init__("No Seat_11 launch: "+json.dumps(report))


def boarding_report(path, clock, frames, axes, start, chairs, active):
    """Correlate the failure on common ticks only, excluding native shutdown tail."""
    dynamics, travel = p2_travel(path, clock, frames, axes, start, len(frames))
    visit, = parse_trace(path.read_bytes())
    require(not visit["boundary"], "Native boundary without destination")
    tests = {}
    portal_ai = 0
    for level, local, actor, rule, node, value in rows(path.with_suffix(".trace.ai")):
        t = clock.get(int(local))
        if t is None or t < start:
            continue
        require(level == PROFILE.level, "Foreign boarding evidence")
        if actor == "42":
            portal_ai += 1
        if (actor, rule, node) in (("19", "2", ZDD),
                                   ("19", "2", "eCond_Ou"), ("20", "1", "eCond_IsCustomBitSet")):
            tests.setdefault(t, []).append((node, value))
    rejected = [(ZDD, "0"), ("eCond_Ou", "0"),
                ("eCond_IsCustomBitSet", "0")]
    close = streak = longest = 0
    grounded = []
    for t, (center, rider) in chairs.items():
        if t < start or math.dist(frames[t].xyz[1], center) >= .6:
            continue
        close += 1
        if dynamics.get(t) == 1 and rider == "R0" and tests.get(t) == rejected and all(
                math.dist(frames[t].xyz[i], center) > 5 for i in (0, 2, 3)):
            streak = streak+1 if grounded and grounded[-1] == t-1 else 1
            longest = max(longest, streak)
            grounded.append(t)
    hangs = [t for t, flags in dynamics.items() if flags & 4 and not dynamics.get(t-1, 0) & 4]
    blocked = (grounded and not active and not portal_ai and
               all(tests.get(t) == rejected and t in chairs and chairs[t][1] == "R0"
                   for t in range(start, len(frames)+1)) and
               not any(key[1] in (19, 20, 42) for _, _, key in visit["rows"]))
    return dict(stage="chair_19_rejected" if blocked else "unresolved", start=start,
                through=len(frames), generation=travel["generation"], movement=travel["movement"]["ticks"],
                hangs=hangs, near_chair=close, grounded_rejections=len(grounded),
                longest_grounded_rejection=longest,
                first_grounded_rejection=grounded[0] if grounded else None,
                gate_rejections=sum(v == rejected for v in tests.values()),
                portal_active=len(active), portal_ai=portal_ai,
                closest_exit=min(math.dist(f.xyz[1], PORTAL) for f in frames.values()))


def collision_failure(path, clock, trip):
    """Only recognize a confirmed damage path on a failed cold visit."""
    if not trip or tuple(trip["ticks"]) != (*STAGES[:3], "CANCEL"):
        return None
    visit, = parse_trace(path.read_bytes())
    impacts = [clock[n] for _, n, key in visit["rows"]
               if n in clock and key[1:] == (19, 13, 18, 0, 2, 5)]
    if not impacts:
        return None
    impact, = impacts
    contact, commit, rider, cancel = trip["ticks"].values()
    require(not visit["placements"] and not visit["entries"]
            and commit == contact+1 and rider == commit+1 and rider < impact < cancel
            and all(n == t for n, t in clock.items()), "Wrong guest crash timing or source")
    fall = departure_path(path, clock, trip, crash=impact)
    if trip.get("delegated") or visit["boundary"] or cancel > impact+1:
        # P112 keeps the guests staged after impact. CANCEL closes the proof
        # at the native death callback, not at entry to Ray's fall.
        wipe = cancel+WIPE_FRAMES-1
        require(fall < cancel <= impact+600 and wipe == len(clock) and
                visit["boundary"] == dict(tick=wipe, event="WIPE", target=PROFILE.level, group=0),
                "Missing shared chair wipe boundary")
        proof, view = [], []
        for kind, stamp, *fields in rows(path.with_suffix(".life.log")):
            t = int(stamp)
            if kind == "DEATH_VIEW":
                require(fields[:2] == ["1", "22"] and fall <= t <= cancel, "Wrong fixed death view")
                view.append(t)
            elif kind == "LIFE" and t < cancel:
                require(len(fields) == 5 and fields[:2] == ["0", "0"] and fields[-1] == "0",
                        "Premature death or recovery")
                proof.append((kind, t))
            elif kind not in ("PAUSE", "MARKER_SAVE", "HOST_VIEW"):
                proof.append((kind, t, *fields))
        require(view and view[0] == fall and proof ==
                [("LIFE", t) for t in range(60, cancel, 60)] +
                [("DEATH", cancel-1, "15"), ("LIFE", cancel, "15", "0", "0", "0", "4")],
                "Wrong party death or native wipe accounting")
        return dict(impact=impact, collider=52, death_view=view[0], death=cancel, recovery=None,
                    dead_mask=15, wipe=wipe, wipe_frames=WIPE_FRAMES)
    deaths, recoveries, view, actions = [], [], [], []
    for kind, stamp, *fields in rows(path.with_suffix(".life.log")):
        if kind not in ("DEATH", "RECOVER", "DEATH_VIEW", "LIFE") or int(stamp) not in clock:
            continue
        t = int(stamp)
        if kind == "LIFE":
            if fields[-1] != "0":
                actions.append((t, *map(int, fields[:2]), int(fields[-1])))
        elif kind == "DEATH_VIEW":
            require(fields[:2] == ["1", "22"], "Wrong death view")
            view.append(t)
        elif kind == "DEATH":
            require(fields == ["1"], "Wrong dead player")
            deaths.append(t)
        else:
            require(fields[:2] == ["1", "22"], "Wrong recovered player")
            recoveries.append(t)
    # DEATH logs the prior simulation step. LIFE and WORLD change together.
    require(view and view[0] == fall == cancel and len(deaths) == 1 and cancel <= deaths[0] < len(clock),
            "Missing fixed Ray death after chair damage")
    dead = deaths[0]+1
    require(recoveries == ([dead+600] if dead+600 <= len(clock) else []), "Wrong recovery clock")
    expected = [(t, 1, 10-(t-dead)//60, 1) for t in range(dead, min(dead+600, len(clock)+1))
                if t == dead or t % 60 == 0]
    require(actions == expected+[(t, 0, 0, 2) for t in recoveries], "Wrong native LIFE crash interval")
    return dict(impact=impact, collider=52, death_view=cancel, death=dead,
                recovery=recoveries[0] if recoveries else None)


def steering_proof(trip, frames, pilot):
    """Require real applied reversals and measured roll on the native ride."""
    first, last = trip["roll_loop"]
    applied_bank = {key: [t for t in range(first, last+1) if frames[t].held[0] == key]
                    for key in (LEFT, RIGHT)}
    require(all(len(ticks) >= 12 for ticks in applied_bank.values()) and
            all(not f.held[0] or first <= t <= last for t, f in frames.items()) and
            len(pilot.banks) == len(BANKS) and pilot.banks[0][1] < -35 and pilot.banks[3][1] > 35,
            "Missing P1 steering or physical bank response")
    return dict(seat=1, left=len(applied_bank[LEFT]), right=len(applied_bank[RIGHT]), banks=pilot.banks)


def chair_pad(path, trip, crash):
    """#20 logs its borrowed pad at actor entry, before running the roll rule."""
    first, last = trip["roll_loop"]
    terminal = trip["pad_end"] if trip.get("mounted_exit") else trip["support_end"]
    last = min(last, terminal)
    pads, calls = {}, []
    pending = None
    previous = 0
    for level, stamp, actor, rule, node, value in rows(path.with_suffix(".trace.ai")):
        t = int(stamp)
        require(level == PROFILE.level and t >= previous, "Reversed chair AI clock")
        previous = t
        if node.startswith("eProc_PlayerIsDead"):
            require(node in ("eProc_PlayerIsDead", "eProc_PlayerIsDeadWithPlacement")
                    and (actor, rule, value) == ("1", "1", "-1"), "Foreign chair death")
            calls.append(t)
        if node == "CHAIR_DRIVER":
            require(not pending and (actor, rule) == ("20", "0") and first < t <= terminal
                    and t not in pads and value in ("0", "2"), "Wrong or duplicate chair driver")
            pending = t, int(value)
        elif node == "CHAIR_AXIS":
            require((actor, rule) == ("20", "0") and pending and pending[0] == t
                    and -100 <= int(value) <= 100, "Unpaired chair axis")
            pads[t] = pending[1], int(value)
            pending = None
        elif node == "eProc_SetMainActor" or crash and node.startswith("eProc_ChangeMap"):
            raise ValueError("Main actor swap or exit on chair loss")
        elif actor == "20" and pads and t <= last:
            require(t in pads, f"Missing delegated pad before rotation at {t}")
        require(not pending or node == "CHAIR_DRIVER", "Interrupted chair pad pair")
    require(not pending and calls == ([crash["death"]] if crash else []), "Missing axis or wrong death callback")
    require(pads and (max(pads) == last if crash else pads.get(terminal) == (2, 0)),
            "Missing neutral terminal pad or late crash steering")
    return pads


def guest_controls(folder, path, trip, crash, pilot, samples, sent, commits, polls):
    """Staged P2 never echoes a key. Bind its raw mailbox to #20 and #19."""
    first, last = trip["roll_loop"]
    stop = trip.get("mounted_exit") or (crash["death"]-1 if crash else trip["ticks"]["HANDBACK"]+12)
    last = trip.get("pad_end", last)
    pads = chair_pad(path, trip, crash)
    # peers.writes already validates ordering and negotiated modes, but
    # omits neutral heartbeats. A zero KEYS or absent poll is not a rearm.
    with (folder/"inputs.jsonl").open() as stream:
        for seat, tick, command in map(json.loads, stream):
            fields = command.split()
            if seat == 2 and fields[0] == "INPUTT" and fields[2] == "0":
                sent[2, int(fields[1])] = tick, 0
    # Preserve the final native poll age; mailboxes() filters expired
    # polls but intentionally returns only (sequence, generation, mask).
    published = {}
    for kind, ns, seat, owner, seq, mask, tick, ref, status in rows(folder/"relay.input.log"):
        if kind == "COMMIT" and seat == "2" and int(ref):
            published[int(seq)] = int(ns)
    ages, times, isolated = {}, {}, set()
    t = 1
    for kind, ns, *fields in rows(folder/"native.input.log"):
        if kind == "FRAME":
            if t == stop:
                break
            t += 1
        elif fields[0] == "2" and t >= first:
            require(t not in ages, "Duplicate staged poll")
            ages[t] = int(fields[4])
            times[t] = int(ns)
            if fields[5] in ("OPEN", "INVALID", "EXPIRED", "IO", "RELEASE"):
                isolated.add(t)

    neutral = claim = release = None
    previous = age = 0
    keys, effects, rearms, armed = {}, {}, [], set()
    require(pilot.moving and first <= pilot.moving and stop <= len(samples)
            and samples[stop]["level"] == SOURCE, "Missing moving rider or short Seat_10 observation")
    for t in range(first, stop+1):
        require(not any(polls.get((t, i), (0, 0, 0))[2] for i in (1, 3, 4)),
                f"Competing chair input at {t}")
        poll = polls.get((t, 2))
        if not poll:
            require(t in isolated and claim and t <= last and pads.get(t) == (0, 0),
                    f"Missing or unisolated chair poll at {t}")
            neutral = None
            continue
        seq, generation, key = poll
        src, raw, commit = commits.get((2, seq), (0, None, 0))
        fresh = seq > previous
        require(seq >= previous and generation == trip["socket"] and key == raw
                and sent.get((2, seq)) == (src, key) and 0 < src <= commit < t <= src+INPUT_LIFETIME
                and published[seq] <= times[t] and times.get(t-1, 0) <= times[t]
                and (t == first or ages[t] == (0 if fresh else age+1)),
                f"Stale or unsigned chair sample at {t}")
        previous, age = seq, ages[t]
        if not neutral and fresh and age == 0 and not key and src >= pilot.moving:
            neutral = t
            rearms.append(t)
        if key:
            require(neutral and neutral < t and src >= neutral and key in (LEFT, RIGHT) and
                    (t <= last or crash and src < crash["impact"] and t-src <= 6),
                    f"Chair input without fresh neutral or outside ride at {t}")
            if t > last:
                continue  # In-flight write, no longer routed after damage.
            claim = claim or t
            keys[t] = key
            release = None
        elif claim and fresh and not release:
            release = t
        if claim and t <= last:
            if neutral:
                armed.add(t)
        elif t <= last:
            require(t not in pads, "Chair claimed before steering")
    require(claim and release and (crash or release <= last and pads.get(last) == (2, 0)),
            "Missing guest steering or neutral release")
    # Finish checking the entire signed input stream before attributing a
    # failure to routing. An isolated pad is never proof of a guest driver.
    if crash and len(armed) == last-claim+1 and all(pads.get(t) == (0, 0) for t in armed):
        raise ValueError(f"Lost or substituted chair driver at {claim}: #20 driver/axis 0/0 through {last} "
                         f"despite signed P2 input (neutral {rearms[0]}, release {release}); "
                         f"native impact {crash['impact']}, death {crash['death']}, wipe {crash['wipe']}")
    for t in range(claim, last+1):
        pad, key = pads.get(t), keys.get(t)
        require(pad and (pad[0] == 2 if t in armed else pad == (0, 0)),
                f"Lost or substituted chair driver at {t}")
        if key and all(keys.get(k) == key for k in range(t-7, t)):
            require(pad[1] < 0 if key == LEFT else pad[1] > 0, f"Wrong sustained chair axis at {t}")
    # #19 sees #20's filtered orientation on subsequent ticks. Require a
    # sustained signed axis and a matching change, not automatic rail motion
    # or the unconditional RotatePersoAroundY call. Unwrap across +/-180.
    for key, sign, name in ((LEFT, -1, "left"), (RIGHT, 1, "right")):
        run = 0
        for t in range(claim, last):
            run = run+1 if keys.get(t) == key and sign*pads[t][1] > 0 else 0
            if run >= 6:
                delta = (bank(samples[t+1]["chair"])-bank(samples[t-5]["chair"])+180) % 360-180
                if 6 <= sign*delta <= 24:
                    effects[name] = dict(ticks=[t-5, t+1], axis=pads[t][1], degrees=round(delta, 2))
                    break
    left, right = (sum(mask == key for mask in keys.values()) for key in (LEFT, RIGHT))
    require(effects and (crash or len(effects) == 2 and min(left, right) >= 12 and
            len(pilot.banks) == len(BANKS) and pilot.banks[0][1] < -35 and pilot.banks[3][1] > 35),
            "Missing signed guest steering effect")
    return dict(seat=2, fixed=1, moving=pilot.moving, neutral=rearms, claim=claim, release=release,
                left=left, right=right, effects=effects, banks=pilot.banks)


def staged_frame(t, parts, source, vitals, trip, crash, polls):
    """Keep the original clones isolated through release or the loss callback."""
    ticks = trip["ticks"]
    finish = trip.get("mounted_exit") or (crash["death"] if crash else ticks["HANDBACK"])
    frame = source[t]
    require(not any(item.startswith("1,") for item in parts["WORLD"][4:]), "Duplicate fixed Ray")
    if ticks["RIDER"] <= t and (t < finish or t == trip.get("mounted_exit")):
        require(parts["SAMPLES"][2:] == ["0"]*6 and (not trip.get("delegated") or frame.held == IDLE),
                f"Staged input leak at {t}")
    if not crash:
        if finish < t <= finish+12:
            gen, seq = map(int, parts["SAMPLES"][2:4])
            require(gen == trip["socket"] and polls.get((t, 2)) == (seq, gen, 0) and
                    frame.held == IDLE and vitals[t] == vitals[finish], f"Unclean handback at {t}")
        return
    if t <= crash["impact"]:
        return
    commit = ticks["COMMIT"]
    require(frame.held == IDLE and all(math.dist(frame.xyz[i], source[commit].xyz[i]) < .25
                                       for i in (1, 2, 3)), f"Guest released during crash at {t}")
    if t >= finish:
        require(parts["SAMPLES"] == ["0"]*8 and frame.xyz == source[finish].xyz and
                vitals[t][4:] == vitals[commit][4:], f"Unstable wipe at {t}")
    else:
        require(vitals[t][1:] == vitals[commit][1:], "Changed staged health")


def arrival_frame(n, parts, landing, camera, polls, owners):
    """Seat_11 WORLD is post-step. #44 ends before the next allocation batch."""
    f = landing[n]
    release = camera+1
    require(parts["SCENE"] == parts["EGATE"] == ["0"] and
            not any(v.startswith("1,") for v in parts["WORLD"][4:]), "Locked or duplicate arrival hero")
    platforms = [v.split(",") for v in parts.get("PLATFORM", [])[1:]]
    require(len({v[0] for v in platforms}) == len(platforms) and
            (n <= camera or all(v[-1] == "R0" for v in platforms)), "Duplicate or reattached arrival rider")
    if n > 1:
        for i, point in enumerate(f.xyz):
            anchor = landing[n-1].xyz[0 if n == release else i]
            require(math.dist(point, anchor) < (.25 if n == release else 2),
                    f"Discontinuous Seat_11 P{i+1} at {n}")
    if n <= camera:
        require(not any(polls.get((f.tick, i), (0, 0, 0))[2] for i in range(1, 5)) and
                all(math.dist(p, origin) < .25 for p, origin in zip(f.xyz[1:], landing[1].xyz[1:]))
                and (n <= 2 or parts["SAMPLES"][2:] == ["0"]*6), f"Early guest release at {n}")
    elif n <= release+12:
        require(f.held == IDLE and all(math.dist(p, chair.LANDING) < .5 for p in f.xyz),
                "Unstable Seat_11 refresh")
        for i in range(1, 4):
            gen, seq = map(int, parts["SAMPLES"][2*i:2*i+2])
            require(gen == int(owners[i]) and seq and polls.get((f.tick, i+1)) == (seq, gen, 0),
                    f"Missing Seat_11 P{i+1} neutral echo at {n}")


def replay(folder, paths, clock, end, samples, chair_path, trip, *, steering=False, guest=False, arrival_v2=False):
    """Recompute every command and bind applied buttons to socket and native samples."""
    sent = peers.writes(folder, samples)
    polls = mailboxes(folder, len(samples))
    headings = {}
    for path, level, local in zip(paths, (SOURCE, TARGET), clock):
        headings.update(peers.headings(path, level, {t: n for n, t in local.items()}))
    opening_only = len(paths) == 1
    mounted = trip and trip.get("mounted_exit")
    crash = collision_failure(paths[0], clock[0], trip) if opening_only else None
    shared = crash and crash.get("wipe")
    returned = opening_only and guest and trip and "HANDBACK" in trip["ticks"]
    if returned:
        require(all(n == t for n, t in clock[0].items()), "Broken chair clock")
        trip["landing"] = departure_path(paths[0], clock[0], trip, opening=True)
        life_samples(paths[0], end, trip["ticks"]["HANDBACK"])
    pilot = Pilot(guest=guest, arrival_v2=arrival_v2)
    chairs, vitals, angles = {}, {}, []
    source, landing, destination = {}, {}, []
    active, axes = set(), set()
    last = [0]*4
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream:
        native = hub.host_frames(stream, 1, len(samples))
        for t, row in samples.items():
            parts = {k.decode(): [x.decode() for x in v] for k, v in next(native, {}).items()}
            if t == 1:
                owners = parts["OWNERS"]
                commits = relay_samples(folder, owners)
                if trip:
                    require(owners == ["1", "2", "3", "4"] and int(owners[1]) == trip["owner"],
                            "Wrong fresh socket roster or guest owner")
            level = SOURCE if t <= end else TARGET
            data = parts["WORLD"]
            digest = hashlib.sha256(" ".join(["WORLD", str(t), *data]).encode()).hexdigest()
            keys = tuple(map(int, parts["KEYS"]))
            frame = Frame(t, pose(parts), keys[:4], keys[4:8])
            health = hp(parts)
            # Only the independently established one-visit damage branch
            # has a death interval. Still bind all four peers through recovery.
            dead = bool(crash and crash["death"] <= t < (crash["recovery"] or end+1))
            dead_mask = (15 if shared else 1) if dead else 0
            timer = 10-(t-crash["death"])//60 if dead and not shared else 0
            require(row["level"] == level and parts["OWNERS"] == owners and len(set(owners)) == 4
                    and min(map(int, owners)) > 0 and parts["STATE"][3] == "1" and parts["EXTRA"][0] == "12"
                    and data[3] == "0" and parts["LIFE"] == [str(dead_mask), str(timer), "0", "0", "0"] and
                    all((a == 0 < b if dead_mask & (1 << i) else 0 < a <= b)
                        for i, (a, b) in enumerate(zip(health[:4], health[4:]))) and
                    row["world_sha256"] == [digest]*4 and row["xyz"] == list(map(list, frame.xyz))
                    and row["hp"] == list(health[:4]) and row["credit"] == list(map(int, parts["CREDIT"]))
                    and row["held"]+row["yaw"]+row["pose"] == list(keys) and
                    all(len(row[k]) == 4 for k in ("held", "yaw", "pose", "sent"))
                    and parts["SCENE"] == [str(row["scene"])] and parts["EGATE"] == [str(row["gate"])],
                    f"Lost hero, owner or peer agreement at {t}")
            for name in ("FLAGS", "CELLS"):
                require(row[name.lower()] == (None if t == end and name not in parts else
                                              list(map(int, parts[name]))), f"Changed {name} at {t}")
            free = not dead and not row["scene"] and not row["gate"]
            require(not pilot.stop and (free or frame.held == IDLE), f"Input during lock or after stop at {t}")
            require(("chair" in row) == steering, f"Changed chair pilot version at {t}")
            if steering:
                pilot.platform = (platform(parts.get("PLATFORM", []))
                                  if level == SOURCE and t >= hub.SETTLE else None)
                require(row["chair"] == pilot.platform, f"Changed peer chair at {t}")
            if opening_only:
                # Older pilots (including r15) used a different course. Check
                # the recorded commands against the wire; never certify a pass.
                cmd = (pilot.step(level, frame, free, row["pose"]) if steering else
                       (0, row["sent"][1], 0, 0))
                entries = [v.split(",") for v in data[4:] if v.startswith("19,")]
                if len(entries) == 1 and entries[0][1:3] == ["new_chaise_russ", "YLT_SiegeRusse"]:
                    center = tuple(map(float, entries[0][6:9]))
                    riders = [v.split(",")[-1] for v in parts.get("PLATFORM", [])[1:]
                              if v.startswith("19,")]
                    chairs[t] = center, riders[0] if len(riders) == 1 else None
            else:
                cmd = pilot.step(level, frame, free, row["pose"])
            require(list(cmd) == row["sent"] and sum(map(bool, frame.held)) <= 1, f"Changed input at {t}")
            for i, mask in enumerate(frame.held):
                if not mask:
                    continue
                seat = i+1
                gen, seq = map(int, parts["SAMPLES"][2*i:2*i+2])
                src, key, commit = commits[seat, seq]
                require(gen == int(owners[i]) and seq >= last[i] and key == mask
                        and sent.get((seat, seq)) == (src, key) and (0 if t <= end else end) < src <= commit < t
                        and t-src <= 45 and polls.get((t, seat)) == (seq, gen, mask),
                        f"Unbound timed input P{seat} at {t}")
                last[i] = seq
                if (seat, mask, gen, seq) in headings.get(t, ()):
                    axes.add(t)
            if t <= end:
                source[t] = frame
                if not opening_only or crash or returned:
                    vitals[t] = health
                    departure_frame(t, parts, source, vitals, trip, crash=crash["impact"] if crash else None)
                    if guest or shared or mounted:
                        staged_frame(t, parts, source, vitals, trip, crash, polls)
                    if crash and trip["ticks"]["COMMIT"] <= t < crash["impact"]:
                        angles.append(bank(platform(parts["PLATFORM"])))
                if visible(data):
                    active.add(t)
            else:
                n = t-end
                landing[n] = frame
                destination.append((frame, cmd, free))
                if mounted:
                    require(health == vitals[end], f"Changed mounted HP or max at {t}")
                    arrival_frame(n, parts, landing, chair_path["camera_end"], polls, owners)
                if n <= chair_path["camera_end"]:
                    require(frame.held == cmd == IDLE, "Input before camera release")
                    chair.ride(n, parts, frame.xyz[0], chair_path)
                    require(all(math.dist(p, landing[1].xyz[0]) < .5 for p in frame.xyz[1:]) and
                            (n == 1 or math.dist(frame.xyz[0], landing[n-1].xyz[0]) < 2),
                            "Early Seat_11 guest motion or Ray warp")
    if opening_only:
        start = next((t for t, row in samples.items() if row["sent"][1]), None)
        if crash:
            impact = crash["impact"]
            through = crash["death"]-1 if shared else impact
            _, movement = p2_travel(paths[0], clock[0], source, axes, start, through, trip)
            require(impact in chairs and all(f.held == IDLE for t, f in source.items() if t >= crash["death"]) and
                    all(chairs[t][1] in (None, "R0") for t in chairs if t >= impact),
                    "Input after death or chair relink")
    if guest and (not opening_only or crash or returned):
        require(pilot.departed == trip["ticks"]["COMMIT"] and pilot.handback == trip["ticks"].get("HANDBACK")
                and pilot.started and pilot.started < trip["ticks"]["CONTACT"], "Wrong delegated trip")
        trip["controls"] = guest_controls(folder, paths[0], trip, crash, pilot, samples, sent, commits, polls)
    if opening_only:
        if crash:
            raise NoDeparture(dict(stage="chair_19_crash", complete=False, through=end, receipts=trip,
                                   ray=source[impact].xyz[0], chair=chairs[impact][0],
                                   last_bank=round(angles[-1], 2),
                                   bank_range=[round(min(angles), 2), round(max(angles), 2)],
                                   banks=pilot.banks, p1_inputs=sum(bool(f.held[0]) for f in source.values()),
                                   movement=movement["movement"]["ticks"], portal_active=len(active), **crash))
        if trip:
            visit, = parse_trace(paths[0].read_bytes())
            require(not visit["boundary"], "Native boundary without destination")
            last_stage = next(reversed(trip["ticks"]))
            if returned:
                require(not visit["placements"] and not visit["entries"], "Forced chair handback")
                _, travel = p2_travel(paths[0], clock[0], source, axes, start, end, trip, opening=True)
                raise NoDeparture(dict(stage="chair_19_handback", complete=False, through=end,
                                       receipts=trip, movement=travel))
            require(not guest or last_stage != "CANCEL" or "RIDER" not in trip["ticks"],
                    "Unverified chair cancellation")
            raise NoDeparture(dict(stage="chair_19_"+last_stage.lower(), through=end, receipts=trip))
        raise NoDeparture(boarding_report(paths[0], clock[0], source, axes, start, chairs, active))
    require(pilot.started and pilot.started < trip["ticks"]["CONTACT"] and
            pilot.departed == trip["ticks"]["COMMIT"] and pilot.handback == trip["ticks"].get("HANDBACK"),
            "Guest staging or handback does not match native chair receipts")
    require(pilot.stop == "observation_end" and pilot.arrival == end+1 and pilot.destination.release and
            pilot.destination.release > end+chair_path["camera_end"], "Incomplete Seat_11 handoff")
    if steering and not guest:
        trip["controls"] = steering_proof(trip, source, pilot)
    release = pilot.destination.release-end
    require(math.dist(landing[2].xyz[0], landing[chair_path["chair_end"]].xyz[0]) > 35 and
            all(math.dist(landing[release].xyz[0], landing[n].xyz[0]) <= .05
                for n in range(release-12, release)), "Stationary Seat_11 chair or unstable landing")
    leases, grounded = chair.movement(paths[1].with_suffix(".movement.log"), landing, [1]*4, release)
    if mounted:
        require(release == chair_path["camera_end"]+1 and chair_path["landing"] <= release-12,
                "Missing first post-camera Seat_11 handback")
        trip["arrival"] = dict(**chair_path, release=release, leases=leases, grounded=grounded,
                               vitals=vitals[end])
    peers.destination_control(destination, pilot.destination.moves, axes,
                              primary_pulse=pilot.destination.primary_pulse)
    return pilot, source, active, axes, owners


def audit(folder):
    start = json.loads((folder/"start.json").read_bytes())
    steering = "chair_pilot" in start
    arrival_v2 = start.get("arrival_pilot") == ARRIVAL_PILOT
    if arrival_v2:
        require(steering, "Missing chair pilot")
        del start["arrival_pilot"]
    guest = start.get("chair_pilot") == GUEST_PILOT
    require((not steering or start.pop("chair_pilot") in (PILOT, GUEST_PILOT)) and
            set(start) == {"mode", "base", "level", "limit", "players", "seat", "watch", "sna", "host_sha256"}
            and (folder/MARKER).is_file() and start["mode"] == "diagnostic-start" and start["base"] == 0
            and start["level"] == PROFILE.level and start["limit"] == LIMIT and start["players"] == 4
            and start["seat"] == 2 and start["watch"] == (GUEST_WATCH if guest else WATCH)
            and start["sna"] == PROFILE.digest
            and re.fullmatch("[0-9a-f]{64}", start["host_sha256"]), "Wrong direct exit manifest")
    wipes = [base/"wipe.txt" for base in (folder, folder/"initial", folder/"final") if (base/"wipe.txt").exists()]
    require(not any((base/name).exists() for base in (folder, folder/"initial", folder/"final")
                    for name in ("campaign-rules-error.txt", "restore.txt", "restore-result.txt",
                                 "skip-applied.txt", hub.MARKER)) and
            not any((folder/name).exists() for name in ("checkpoint-state.entry", "entry-update.log",
                                                        "final/transition.txt", "final/exit-proof.txt")),
            "Failed host, synthetic entry, restore, wipe or additional transition")
    samples = {}
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), 1):
            require(t == row["tick"] and t <= LIMIT, "Broken four-peer timeline")
            samples[t] = row
    paths = sorted(folder.glob("*.trace"))
    if len(paths) == 1 and samples and not (folder/"transition.txt").exists():
        source, = clocks(paths[0], SOURCE, 1, len(samples))
        trip = seat_receipts(paths[0], source, opening=True, steering=steering)
        if trip and guest:
            trip["delegated"] = True
        visit, = parse_trace(paths[0].read_bytes())
        if visit["boundary"]:
            require(wipes == [folder/"final/wipe.txt"] and wipes[0].read_text().split() == [str(len(samples))]
                    and trip and tuple(trip["ticks"]) == (*STAGES[:3], "CANCEL")
                    and not any((base/name).exists() for base in (folder, folder/"final")
                                for name in ("transition.txt", "transition-entry.txt", "exit-proof.txt")),
                    "Missing wipe signal or mixed departure")
        else:
            require(not wipes, "Wipe without boundary")
        replay(folder, paths, (source,), len(samples), samples, None, trip, steering=steering, guest=guest)
    require(not wipes, "Wipe during transfer")
    require(len(paths) == 2, "Expected exactly two launches: Seat_10 and Seat_11")
    end = int((folder/"transition.txt").read_text().split()[0])
    require(hub.SETTLE < end < len(samples), "Missing destination frames")
    source, = clocks(paths[0], SOURCE, 1, end)
    target, = clocks(paths[1], TARGET, end+1, len(samples))
    require(all(n == t for n, t in source.items()) and all(n+end == t for n, t in target.items()),
            "Broken chair clock")
    trip = seat_receipts(paths[0], source, steering=steering, mounted_end=end)
    mounted = bool(trip.get("mounted_exit"))
    failure = folder/"failure.txt"
    if failure.exists():
        # v1 wrote its own post-record audit exception to failure.txt even
        # after a clean transfer. Re-evaluate only this exact obsolete error.
        require(mounted and not arrival_v2 and
                failure.read_bytes() == b"ValueError('Incomplete Seat_10 guest ride')", "Failed host")
        trip["prior_audit"] = "Incomplete Seat_10 guest ride"
    if mounted and arrival_v2:
        trip["arrival_pilot"] = ARRIVAL_PILOT
    if guest:
        trip["delegated"] = True
    trigger = controller(paths[0], source, end, mounted=mounted)
    landing = departure_path(paths[0], source, trip)
    if not mounted:
        trip["landing"] = landing
        require(trip["ticks"]["HANDBACK"] < trigger, "Exit before Seat_10 handback")
    life_samples(paths[0], end, trip["ticks"].get("HANDBACK"))
    route = chair.chair_path(paths[1])
    life_samples(paths[1], len(samples)-end, arrival=route["camera_end"] if mounted else None)
    pilot, frames, active, axes, owners = replay(folder, paths, (source, target), end, samples, route, trip,
                                                steering=steering, guest=guest, arrival_v2=arrival_v2)
    exit_proof = approach(paths[0], source, frames, active, axes, trigger, pilot.started, trip)
    contact = pilot.rider_contact if mounted else pilot.contact
    require(contact and contact <= trigger and (not mounted or contact >= trigger-1),
            "Missing physical approach to #42")
    require(all(not samples[t]["scene"] and not samples[t]["gate"] for t in (trigger, end)),
            "Contact during a native lock")
    if mounted:
        exit_proof["first_in_range"] = contact
    require(samples[trigger]["hp"] == samples[end]["hp"] == samples[end+1]["hp"],
            "Changed party HP at handoff")
    return dict(complete=True, diagnostic=True, owners=owners, boarding=trip, exit=exit_proof, exit_tick=end,
                hp=samples[end]["hp"], arrival=end+1, destination=TARGET, release=pilot.destination.release,
                moves=pilot.destination.moves, shared_ticks=len(samples),
                **committed(folder, end, trip=trip, samples=samples, travel=exit_proof.get("boarding")))


async def attempt(work, folder, start, pilot):
    args = host.parse_args(["--level", PROFILE.level, "--campaign", str(folder/"campaign.json"),
                            "--players", "4", "--capacity", "4", "--bind", "127.0.0.1", "--port", "0",
                            "--trace-dir", str(folder), "--record-world", "--pause-budget", "0",
                            "--frames", str(LIMIT+60)])
    initial = folder/"initial"
    initial.mkdir()

    def ready(port):
        for name in ("campaign.json", "campaign.json.recovery"):
            shutil.copyfile(folder/name, initial/name)
        args.port = port

    args.on_ready = ready
    change = host.next_map
    trace = host.engine_trace

    def watch(env, box, level, rules, directory):
        require(env.get("OSO_HEALTH_TRANSFER") == "1" and not any(k.startswith("OSO_TEST_") for k in env),
                "Unexpected launch configuration")
        with (folder/"engines.jsonl").open("a") as out:
            out.write(json.dumps([level, int(env["OSO_HEALTH_EPOCH"])])+"\n")
        return trace(env, box, level, rules, directory)

    def departure(box, *args):
        peers.preserve(box, folder)  # next_map consumes transition-entry; change_map consumes the exit pair
        return change(box, *args)

    common = peers.common

    def agreed(clients, tick):
        row, frame = common(clients, tick)
        entries = [p.client.chairs.pop(tick, None) for p in clients]
        if row["level"] == SOURCE and tick >= hub.SETTLE:
            require(entries.count(entries[0]) == 4, f"Chair peer disagreement at {tick}")
            pilot.platform = entries[0]
        else:
            pilot.platform = None
        row["chair"] = pilot.platform
        if not any(row["hp"]) and row["level"] == SOURCE:
            pilot.death = pilot.death or tick
            if tick-pilot.death+1 == WIPE_FRAMES:
                pilot.stop = "wipe"
        elif min(row["hp"]) <= 0:
            pilot.stop = "death"
        return row, frame

    closed = asyncio.Event()
    drain = host.drain_world

    async def finish(box, relay):
        last = await drain(box, relay)
        if (box/"wipe.txt").exists():
            # Keep the source boundary and final signal. Let all four peers
            # consume the last WORLD before the supervisor selects a retry.
            await asyncio.wait_for(closed.wait(), 10)
        return last

    with host.campaign_writer(args.campaign), patch.object(host, "next_map", departure), \
            patch.object(host, "engine_trace", watch), \
            patch.object(host, "drain_world", finish):
        engine = asyncio.create_task(host.session(work, args, closed))
        party = Party(engine, [])
        try:
            with patch.object(peers.route, "Guest", ChairGuest), patch.object(peers, "common", agreed):
                await asyncio.wait_for(peers.drive(party, args, folder, start, pilot), 90+LIMIT/20)
        finally:
            closed.set()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks, return_exceptions=True)
            await asyncio.gather(*(p.client.close() for p in party.peers), return_exceptions=True)
            try:
                await engine
            finally:
                peers.preserve(work, folder/"final")
                if (work/"entry-update.log").is_file():
                    shutil.copyfile(work/"entry-update.log", folder/"final/entry-update.log")


def record(*, guest=False):
    root = ROOT/"buildlogs/evidence"
    root.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-direct-exit-", dir=root))
    print("Evidence", folder, flush=True)
    (folder/MARKER).write_text("Direct Seat_10 start. Exclude from earned campaign progress.\n")
    pilot = Pilot(guest=guest, arrival_v2=True)
    result = dict(complete=False, diagnostic=True)
    try:
        retail.check(retail.image(retail.levels(), PROFILE), PROFILE, retail.runtime_specs())
        seat_departure_profiles.verify(retail.levels())
        start = dict(mode="diagnostic-start", level=PROFILE.level, base=0, limit=LIMIT, players=4,
                     chair_pilot=GUEST_PILOT if guest else PILOT, arrival_pilot=ARRIVAL_PILOT,
                     seat=2, host_sha256=host_hash(HOST),
                     watch=GUEST_WATCH if guest else WATCH, sna=PROFILE.digest)
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        clean = {k: v for k, v in os.environ.items()
                 if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
        with tempfile.TemporaryDirectory(prefix="oso-direct-") as tmp:
            work = Path(tmp)
            clean.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH=start["watch"], OSO_ENTRY_TRACE="1",
                         OSO_INPUT_AUDIT=str(folder), OSO_SAVE_SURVEY=str(folder/"survey.log"))
            with patch.dict(os.environ, clean, clear=True):
                asyncio.run(attempt(work, folder, start, pilot))
        require(host_hash(HOST) == start["host_sha256"], "Host changed during run")
        result.update(audit(folder))
    except BaseException as exc:
        if isinstance(exc, NoDeparture):
            result["boarding"] = exc.report
        result.update(error=repr(exc), stop=pilot.stop, closest_chair=pilot.boarding,
                      closest_exit=pilot.closest, contact=pilot.contact, rider_contact=pilot.rider_contact,
                      last_xyz=pilot.last, arrival=pilot.arrival)
        (folder/"failure.txt").write_text(repr(exc), encoding="utf-8")
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--guest-steering", action="store_true", help="record with boarding P2 steering #19")
    args = cli.parse_args(argv)
    if args.guest_steering and not args.record:
        cli.error("--guest-steering requires --record; audits use the recorded pilot")
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.record:
        record(guest=args.guest_steering)
    else:
        try:
            print(json.dumps(audit(args.audit), indent=2, allow_nan=False))
        except NoDeparture as exc:
            raise SystemExit(str(exc)) from None
