"""Fresh Ski_10 entry, four claimed seats. Only --record starts a private host.

python -B -m qa.ski_entry --capture buildlogs/evidence/ski-ride-x5rqc13z --diagnose
python -B -m qa.ski_entry --capture buildlogs/evidence/ski-entry-uqwllq7o --diagnose
python -B -m qa.ski_entry --capture buildlogs/evidence/ski-entry-oq09zq5k --diagnose
python -B -m qa.ski_entry --capture buildlogs/evidence/ski-entry-ar2jdhqb --diagnose
python -B -m qa.ski_entry --capture buildlogs/evidence/ski-entry-megmdopu --diagnose
python -B -m qa.ski_entry --capture buildlogs/evidence/ski-entry-0tyjrnx0 --diagnose
python -B -m qa.ski_entry --capture buildlogs/evidence/ski-entry-oq8yxqkv --diagnose
python -B -m qa.ski_entry --layout
python -B -m qa.ski_entry --record [--ticks 3600]

The two shots are distinct. #54 releases the cinematic; #21 takes the tow
shot. The native collider does not encode the shooter's identity on this map.
Check P1 input, projectile lifetime and recipient AI independently.
"""
import argparse
import asyncio
from collections import deque
from contextlib import ExitStack
import hashlib
import json
import math
import os
from functools import partial
from pathlib import Path
import struct
import tempfile
from unittest.mock import patch

from net.server import INPUT_AGE
from qa import ski_profiles as ski, ski_ride as ride
from qa.astro_route import INPUT_LIFETIME, relay_inputs, story_poll
from qa.first_cage import verify_cage_rules
from qa.grapple_script import ROOT, require
from qa.learn30_route import steer
from qa.learn31_route import CLIMB, GROUND, WALL_TRANSITIONS
from qa.projectile_heading import MODEL, bearing, error, facing, trajectories
from qa.shell_flight import changes, host_frames, pose, rows
from qa.ski_ride import FIRE, HEADING, IDLE, JUMP, LEFT, RIGHT, active, entity, xyz


MAP = "Ski_10"
PROFILE = ride.PROFILES[MAP]
REVISION = 7
REVISIONS = (1, 2, 3, 4, 5, 6, REVISION)
UP, DOWN = 1, 2
CAGE = ["Cage", "ARG_CageLums"]
LOCK = (6.84845, -19.9045, -27.9582)  # #83, not the cage's position
WATCH = "1,21,27,54,55,56,58,83"
SPEAKER = ["Gen_Cinematique", "THX_BlaBla"]
MOVIE = ["Gen_Cinematique", "Old_thx"]
HELD = "eCond_PressedBut"
BIT = "eCond_IsCustomBitSet"
CHANGE = "eProc_ChangeOneCustomBit"
WAIT = ("eMetaAction_FrozenWait", -1)
NET_FOOT = (-29.166, -.142, -27.600)  # vertex 180
NET_NORMAL = (.63623, .77093, .02957)  # element 17, triangle 1
NET_LANE = -24.4
LANDING = (13.5, -14.1)


def dialogue_layout(fix, data, scene):
    """Direct Ski_10: #55 waits for #58, not the later #74/#75 movie."""
    w, ptr = scene.word, scene.ptr
    speaker = ski.Script(data, (0xf559, 58, 23, 34, "SDZ_BlaBla"), 3, 1026, 15)
    speaker.field(8, 1025, 2)
    speaker.field(9, 1024, 0)
    scene.field(5, 104, 9)
    scene.field(91, 4120, 0)
    for slot in (4, 8):
        board, reader = ptr(scene.mem+slot), ptr(speaker.mem+slot)
        require(w(board+104) == w(0xf559+12) and w(board+8) == w(0xda9d+12)
                and data[board+4141] == 6
                and struct.unpack_from("<6I", data, board+128) == tuple(range(20248, 20254))
                and struct.unpack_from("<12I", data, reader+8) == tuple(range(168, 180)),
                "Wrong Ski_10 speaker, selected character or captions")
    fw, fp = ski.cage_readers(fix)

    def text(at):
        pos = fp(at)
        return bytes(fix[pos:fix.index(0, pos)]).lower()

    plans = [text(0x7514c8+4*i) for i in range(248, 254)]
    lines = [text(0x74a8b8+4*i) for i in range(168, 180)]
    require([p.count(b"/e120:") for p in plans] == [2, 2, 1, 0, 6, 1]
            and plans[4].count(b"/e102:") == 6 and b"/e1301:/e1405:/e120:" in plans[5]
            and b"/e1499:/e98:/e104:" in plans[5]
            and [i for i, line in enumerate(lines) if b"/e5:" in line] == list(range(5, 11))
            and all(line.endswith(b"/e5:/e4:/e1:") for line in lines[5:11]),
            "Wrong Ski_10 subtitle waits or activation plan")
    entry = fp(0x6d23d1)+21*24
    require(fw(0x6d23d1)+21*24+8 == 0x199224 and fw(fp(entry+4)+24) == 0x39,
            "Expected held Space, not Enter")
    ski.check(data, scene.rule(6)+83*8, (5, 5, 0), (6, 12, 1))
    ski.check(data, scene.rule(6)+157*8, (4, 4, 69), (5, 28, scene.target(4)))
    movie = scene.rule(4, 3)
    ski.check(data, movie+88*8, (9, 11, 96), (9, 12, 102), (7, 0, 8),
              (8, 2, 11), (9, 11, 91), (9, 12, 1))
    # /E1301: selects d0[0] (#56); /E1499: sends 99 via max HP.
    # /E104: terminates playback, not a second serpent start.
    ski.check(data, movie+824*8, (7, 11, 84), (7, 2, 1), (8, 11, 96), (8, 12, 1301))
    ski.check(data, movie+835*8, (8, 11, 65), (8, 2, 26), (9, 11, 0), (9, 11, 84))
    ski.check(data, movie+864*8, (8, 2, 6), (9, 11, 96), (9, 12, 1400),
              (8, 4, 6), (9, 11, 65), (9, 11, 96))
    ski.check(data, movie+158*8, (10, 1, 4), (11, 11, 96), (11, 12, 104))
    ski.check(data, movie+938*8, (4, 4, 69), (5, 28, scene.target(2)))
    ski.check(data, movie+1063*8, (5, 11, 5), (5, 1, 75), (6, 12, 29), (3, 0, 8),
              (4, 2, 24), (5, 11, 5), (5, 4, 174), (6, 12, 29), (6, 12, 0),
              (4, 2, 11), (5, 11, 91), (5, 12, 0))
    ski.check(data, speaker.rule(3)+37*8, (3, 1, 44), (4, 14, 0x199224), (2, 0, 8),
              (3, 2, 11), (4, 11, 9), (4, 12, 0))
    ski.check(data, speaker.rule(3, 2)+124*8, (7, 12, 4), (5, 0, 8),
              (6, 4, 174), (7, 12, 29), (7, 12, 1))
    ski.check(data, speaker.rule(3, 2)+133*8, (8, 12, 5), (6, 0, 8),
              (7, 2, 11), (8, 11, 9), (8, 12, 1))


def layout():
    ride.layout(PROFILE)  # fixed hero, I3 If4 gate, skier link and main swap
    fix = ski.read_level(ski.levels(), "Fix.sna")
    hero = ski.Script(fix, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    # M29: test 0x40 without 0x8000. Query a material point from
    # position + (0,0,.9) along -5 * wall normal; non-null invokes M21.
    probe = hero.macro(29)
    ski.check(fix, probe+16, (3, 1, 62), (4, 17, 64), (3, 1, 2), (4, 1, 62),
              (5, 17, 32768), (1, 0, 8), (2, 0, 1), (3, 1, 103), (4, 3, 201),
              (5, 2, 16), (6, 9, 0), (6, 16, 0), (7, 13, 0), (7, 13, 0),
              (7, 13, 0x3f666666), (5, 2, 18), (6, 3, 190), (7, 12, 2),
              (6, 13, 0xc0a00000), (5, 12, 2), (5, 17, 64), (2, 0, 8))
    attach = hero.macro(21, (probe+24*8, 3))
    ski.check(fix, attach+23*8, (1, 4, 71), (2, 28, hero.target(28)), (2, 28, 0x2290200))
    # I5: releasing jump sets DSG46. A subsequent press can select
    # the exit to I3, even if the missing hold lasted only one send.
    glide = hero.rule(5)
    ski.check(fix, glide+60*8, (1, 0, 0), (2, 1, 44), (3, 14, ski.JUMP-8))
    ski.check(fix, glide+71*8, (5, 11, 46))
    ski.check(fix, glide+100*8, (5, 4, 71), (6, 28, hero.target(3)))
    ski.check(fix, glide+170*8, (1, 0, 0), (2, 1, 46), (3, 14, ski.JUMP-8),
              (1, 0, 8), (2, 2, 11), (3, 11, 46), (3, 12, 1))
    data = ski.image(ski.levels(), PROFILE)
    cage = ski.Script(data, (0xd2b1, 54, 18, 22, "SDZ_Cage"), 8, 33, 9)
    scene = ski.Script(data, (0xd7f5, 55, 23, 31, "SDZ_THX"), 9, 4147, 120)
    dialogue_layout(fix, data, scene)
    cine = ski.Script(data, (0xda9d, 56, 24, 32, "SDZ_SerpentSkiCine"), 2, 28, 7)
    cine.field(2, 8, 9)
    cine.field(3, 12, 9)
    lock = ski.Script(data, (0x164a1, 83, 19, 42, "MIC_BlindeurDeCage"), 2, 20, 3)
    w, ptr = cage.word, cage.ptr
    verify_cage_rules(data, w, ptr, cage.table)
    for slot in (4, 8):
        bound = ptr(cine.mem+slot)
        guard = ptr(lock.mem+slot)
        require(w(ptr(cage.mem+slot)) == w(bound+20) == 852
                and w(bound+8) == w(PROFILE.serpent[0]+12)
                and w(bound+12) == 0  # second possible activation target is null
                and w(bound+24) == w(0xd7f5+12)
                and w(ptr(scene.mem+slot)+92) == w(guard+4) == w(0xd2b1+12)
                and w(guard) == 0x41200000, "Wrong cage key, actor link or protection radius")
    # #83 I2/r2: distance < 10, fixed hero on ground and in I2. Clear
    # the cage's NoAI, NoMechanic, Sightable mask; otherwise restore it.
    ski.check(data, lock.rule(2, 2), (1, 0, 0), (2, 1, 0), (3, 1, 0), (4, 1, 6),
              (5, 3, 3), (6, 23, ski.HERO), (5, 11, 0), (4, 2, 24), (5, 23, ski.HERO),
              (5, 1, 27), (3, 1, 68), (4, 23, ski.HERO), (4, 28, 0x2280bec))
    for index, value in ((20, 0), (36, 0x18020)):
        ski.check(data, lock.rule(2, 2)+8*index, (3, 2, 24), (4, 11, 1), (4, 4, 175),
                  (5, 12, 0x18020), (5, 12, value))
    # #55 I6 waits on cage bit 28. #56 deactivates #21 on a fresh visit
    # and reactivates that same DSG2 object on action 99.
    ski.check(data, scene.rule(6), (1, 0, 0), (2, 2, 24), (3, 11, 2), (3, 1, 75), (4, 12, 28))
    ski.check(data, cine.rule(1), (1, 0, 1), (2, 3, 248), (3, 2, 12), (4, 23, ski.WORLD),
              (4, 11, 42), (3, 11, 5), (1, 0, 8), (2, 0, 0), (3, 1, 49), (4, 11, 2),
              (2, 0, 8), (3, 4, 85), (4, 11, 2))
    ski.check(data, cine.rule(2), (1, 2, 11), (2, 11, 0), (2, 3, 46), (3, 0, 11))
    ski.check(data, cine.rule(2)+141*8, (16, 1, 4), (17, 11, 0), (17, 12, 99),
              (15, 0, 8), (16, 0, 0), (17, 1, 49), (18, 11, 2), (16, 0, 8),
              (17, 4, 84), (18, 11, 2), (16, 0, 0), (17, 1, 49), (18, 11, 3),
              (16, 0, 8), (17, 4, 84), (18, 11, 3))
    # 0x37bac: the bridge's SOUTH boundary is above the r15 hang.
    # Material 0x40 on the two wall spans, not the 0x8040 non-solid cap.
    wall = ptr(ptr(0x37bac+20)+17*4)
    deck = ptr(ptr(0x37bac+20)+7*4)
    dock = ptr(ptr(0x37bac+20)+8*4)
    require(struct.unpack_from("<3H", data, ptr(deck+8)+18) == (29, 33, 32)
            and struct.unpack_from("<6H", data, ptr(dock+8)) == (151, 152, 153, 152, 154, 153)
            and w(ptr(ptr(dock)+12)) == 0x40001
            and w(ptr(ptr(wall)+12)) == 0x400001
            and struct.unpack_from("<12H", data, ptr(wall+8)) == (
                112, 113, 114, 179, 114, 180, 112, 114, 179, 115, 113, 112)
            and math.dist(struct.unpack_from("<3f", data, ptr(wall+16)+12), NET_NORMAL) < .001,
            "Missing bridge end, connected climb surfaces or dock")
    for index, point in ((287, (-60.20, 11.01, -22.82)), (30, (-47.15, 10.49, -24.28)),
                         (29, (-39.18, 8.61, -25.48)), (32, (-33.84, 12.48, -26.15)),
                         (33, (-35.54, 7.53, -26.15)), (179, (-29.55, -.11, -20.09)),
                         (180, NET_FOOT), (114, (-6.69, -18.69, -27.67)),
                         (112, (-6.66, -19.12, -20.16)), (113, (7.87, -10.39, -27.26)),
                         (115, (7.78, -10.25, -19.32)), (85, (9.18, -8.03, -29.77)),
                         (84, (11.27, -9.78, -29.77)), (151, (12.17, -12.70, -27.75)),
                         (152, (14.61, -16.03, -27.75)), (153, (14.17, -11.24, -27.75)),
                         (154, (16.61, -14.56, -27.75)),
                         (167, (6.34, -17.41, -27.75)), (168, (8.78, -20.73, -27.75))):
        require(math.dist(struct.unpack_from("<3f", data, ptr(0x37bac)+12*index), point) < .02,
                f"Unexpected retail vertex {index}")


def read_prompts(log, through, waiting):
    """Consume only complete AI lines up to this socket's completed WORLD."""
    while True:
        line = log.readline()
        if not line:
            return
        if not line.endswith(b"\n"):
            log.seek(-len(line), 1)
            return
        level, tick, actor, rule, node, value = line.split()
        t = int(tick)
        if t > through:
            log.seek(-len(line), 1)
            return
        if (level, actor, rule, node) == (b"Ski_10", b"58", b"1", b"eCond_PressedBut"):
            if value == b"0":
                waiting.add(t)
            else:
                waiting.discard(t)


def in_dialogue(frame):
    cage, snake = entity(frame, 54), entity(frame, 21)
    return (int(frame["KEYS"][8]) >> 16 == 105 and active(cage, CAGE) and cage[4] == "0"
            and active(entity(frame, 55), MOVIE) and active(entity(frame, 58), SPEAKER)
            and snake and snake[1:3] == ride.SERPENT and not active(snake, ride.SERPENT))


class Approach(ride.Approach):
    """Completed WORLD feedback plus the corresponding native subtitle poll."""

    def __init__(self, profile=PROFILE, arm="neutral", *, revision=REVISION, waiting=()):
        require(profile == PROFILE, "Expected Ski_10")
        require(type(revision) is int and revision in REVISIONS, "Unknown entry revision")
        super().__init__(profile, arm)
        self.revision = revision
        self.waiting = waiting
        self.reached = {}
        self.previous = self.fire = self.side_start = None
        self.side = LEFT if revision >= 3 else RIGHT
        self.wall_sample = self.lift_start = None
        self.target = None
        self.still = 0

    def command(self, t, frame):
        if self.pulse or frame.get("VEHICLE", [])[:4] == self.installed:
            return super().command(t, frame)
        point = tuple(map(float, frame["STATE"][:3]))
        last, self.previous = self.previous or point, point
        if frame["SCENE"] != ["0"] or frame.get("EGATE") != ["0"] or int(frame["WORLD"][0]) <= 0:
            self.still = 0
            self.fire = None
            return IDLE, 0
        # No VEHICLE during native START/QUEUED/PENDING. Release the last
        # shot immediately, even though the skier's own HP can stay zero.
        if t < 12 or frame.get("VEHICLE") != ["0"]*19:
            return IDLE, 0
        mask = self.navigate(t, frame, point, last)
        return (mask, 0, 0, 0), HEADING

    def navigate(self, t, frame, point, last):
        x, y, z = point
        packed = int(frame["KEYS"][8])
        clip = packed >> 16
        held = int(frame["KEYS"][0])
        seen = self.reached
        if "dock" in seen:
            if self.revision >= 6 and "fire_54" in seen and clip == 105:
                # Direct mode publishes SCENE 0 throughout OLD_THX. Only a
                # current, unanswered I3r1 poll can request P1 Space. A
                # positive read or the end of the page releases it.
                self.fire, self.still = None, 0
                if t in self.waiting and in_dialogue(frame):
                    seen.setdefault("prompt", t)
                    return FIRE
                return 0
            return self.aim(t, frame, point, last, clip)
        if clip in (19, 20):
            # I33: pull into the ledge, not along or away from its normal.
            return DOWN if x < -30 else UP
        if "lip" not in seen:
            # The automatic opening jump lands near (-56, 12). Bias north
            # during it, then follow the middle of the narrowing walkway.
            if x < -55:
                return steer(point, (-56, 14)) if x < -57 else LEFT
            seen.setdefault("bridge", t)
            if self.revision >= 7 and -43.5 <= x < -40.4 and held == LEFT:
                # On the eastbound run the camera-relative diagonal takes
                # ~12 frames to settle. Launch that turn from the same
                # cross-track band as the grabs, not a moving waypoint's
                # angle (r22 turned at x+y=-30.16 and clipped the lip).
                return LEFT if x+y < -29.25 else UP | LEFT
            if self.revision >= 2 and x >= -40.4:
                # Cut across the last plank towards vertex 33. At the old
                # launch Y=10.77 the extra glide costs more than two Z units.
                if x < -36.2 or y > 8.7:
                    # Near the rim a single south-only correction can
                    # persist through takeoff. Absorb one east-step of
                    # overshoot while already on the diagonal.
                    trim = self.revision >= 7 and x >= -38 and held == UP | LEFT
                    if x+y > (-27.15 if trim else -27.35):
                        return UP
                    if x+y < -28.55 or y < 8.2:
                        return LEFT
                    return UP | LEFT
            elif x < -36.3 or y > 10.9:
                aim = min(-35.6, x+3)
                return steer(point, (aim, 13.6-.28*max(0, aim+47)))
            if clip not in GROUND:
                return 0
            seen["lip"] = t
        if self.revision >= 3:
            if "detach" in seen:
                # Packed zero means no pose. Idle clip 0 has a nonzero
                # one-based frame number and is valid on the dock.
                if self.revision >= 5 and not packed:
                    clip = -1
                return self.to_dock(t, point, last, clip, held)
            if clip in CLIMB or "wall" in seen:
                return self.net(t, point, clip, held)
        if clip in WALL_TRANSITIONS and "wall" in seen and "detach" not in seen:
            return self.traverse(t, x, z, held)
        if clip in CLIMB:
            seen.setdefault("wall", t)
            if x >= -6.5:
                seen.setdefault("bend", t)
            if "bend" in seen and x > 5.3 and z > -23:
                seen.setdefault("detach", t)
                return JUMP | DOWN | LEFT
            return self.traverse(t, x, z, held)
        if "wall" not in seen:
            if self.revision == 1:
                direction = steer(point, (-26.5, .6)) if x < -28.5 else UP
            else:
                # Carry east through the turn to clear the solid end post
                # (x=-29.05). Finish into the net, not along its tangent.
                direction = UP
                if x < -29.05:
                    direction |= LEFT
                elif y < .65 and x > -28.2:
                    direction |= RIGHT
            if held & JUMP:
                seen.setdefault("jump", t)
            age = t-seen.get("jump", t)
            if age >= 17 and not held & JUMP:
                seen.setdefault("release", t)
            if self.revision >= 4:
                # The low line crests at +24/+25, not +36. At -.06/tick
                # request I5 before the accelerating fall outruns the glide.
                # Latch through the heartbeat, echo and change of gravity.
                if "release" in seen and (last[2]-z >= .06 or age >= 42):
                    seen.setdefault("hover", t)
                hover = "hover" in seen and age < 155
            else:
                hover = (34 <= age < 115 and z > -26) if self.revision == 1 else 42 <= age < 155
            if age < 17 or ("release" in seen and hover):
                direction |= JUMP
            return direction
        if "detach" not in seen:
            return 0  # animation gap or lost contact
        # Clear the post at (9,-10) on its north side before going south.
        if x < 11.7 and y > -12:
            return steer(point, (13, -7.5))
        return self.land(t, point, last, clip)

    def land(self, t, point, last, clip):
        z = point[2]
        if math.dist(point[:2], LANDING) > (.7 if self.revision >= 5 else 1.25):
            return steer(point, LANDING)
        if clip in GROUND and abs(z+27.75) < .35 and abs(z-last[2]) < .04:
            self.reached["dock"] = t
        return 0

    def net(self, t, point, clip, held):
        x, y, z = point
        seen = self.reached
        # 513 was one empty sample between two 31s. Carry the input
        # through a blend; require full poses at the bend and launch.
        if clip in CLIMB or clip in WALL_TRANSITIONS:
            self.wall_sample = t
        elif clip or self.wall_sample != t-1:
            self.side_start = self.lift_start = None
            return 0
        if clip in CLIMB:
            seen.setdefault("wall", t)
            if x >= -6.5 and y < -16:
                seen.setdefault("bend", t)

        # oq09zq5k: UP+RIGHT stayed by the near post, rose ~.099/tick
        # and stopped at -22.765, below the old -22.3 cut. Release UP
        # well before that limit. Only lift again near the far takeoff.
        far = "bend" in seen and x >= 4.5
        phase, target = ("loft", -23.35) if far else ("lane", NET_LANE)
        if phase not in seen:
            if z < target:
                self.side_start = None
                if held != UP:
                    self.lift_start = None
                elif self.lift_start is None or z > self.lift_start[1]+.15:
                    self.lift_start = t, z
                if self.lift_start is None or t-self.lift_start[0] < 15:
                    return UP
            self.lift_start = None
            seen[phase] = t
        if far and x >= 5.3 and z > -24.6:
            if clip not in CLIMB or held & JUMP:
                return 0
            seen["detach"] = t
            return JUMP | DOWN | LEFT

        # Plane 2 uses dot(actor.X, camera.X), not HEADING. Both
        # 17:1/2 and 17:0/3 advance east. Probe LEFT first (475..478
        # RIGHT moved west), then use only echoed, single-axis samples.
        if held != self.side:
            self.side_start = None
        elif self.side_start is None:
            self.side_start = t, x
        else:
            since, start = self.side_start
            if x >= start+.15:
                self.side_start = t, x
            elif (t-since >= 10 and x < start-.15) or t-since >= 24:
                self.side ^= LEFT | RIGHT
                self.side_start = None
        return self.side

    def to_dock(self, t, point, last, clip, held):
        # Hold through the next heartbeat, even if a transition replaces
        # the launch clip. Learn_31 ti0x_yme: wall jump 1088, I5 at +39.
        seen = self.reached
        if held & JUMP:
            seen.setdefault("wall_jump", t)
        age = t-seen.get("wall_jump", t)
        if age >= 17 and not held & JUMP:
            seen.setdefault("wall_release", t)
        if self.revision >= 5:
            return self.round_post(t, point, last, clip, age)
        x, y, _ = point
        distance = math.dist(point[:2], LANDING)
        if "wall_jump" in seen and x < 8 and y < -9.4:
            # First separate from the west corner (80/81). A diagonal
            # all the way skims it before reaching the north tip (85).
            mask = DOWN
        elif x < 11.7 and y > -12:
            mask = DOWN | LEFT if y < -7.25 else LEFT
        else:
            mask = self.land(t, point, last, clip)
        if age < 17 or ("wall_release" in seen and 36 <= age < 180
                        and distance > 2 and clip not in GROUND):
            mask |= JUMP
        return mask

    def round_post(self, t, point, last, clip, age):
        x, y, z = point
        seen = self.reached
        # megmdopu: the 90-degree turn at X=11.7 cost another 20
        # ticks before southward speed reached .06. Start a 45-degree
        # arc north of 85, then clear the east face (84) before UP.
        if x >= 8 and x+y >= 2.2:
            seen.setdefault("arc", t)
        if x >= 11.85:
            seen.setdefault("south", t)
        if "south" in seen:
            mask = self.land(t, point, last, clip)
        elif "arc" in seen:
            mask = UP | LEFT
        elif "wall_jump" in seen and x < 8 and y < -9.4:
            mask = DOWN
        else:
            mask = DOWN | LEFT if y < -7.25 else LEFT

        # A missing pose between two 22s is not a landing. A release followed
        # by a second press cancels I5. LANDING is 1.91 inside the
        # nearest edge; allow time for release to echo before touchdown.
        if "south" in seen and math.dist(point[:2], LANDING) <= 1.25 and z <= -26.5:
            seen.setdefault("over_deck", t)
        if z <= -27.75 or (clip in GROUND and abs(z+27.75) < .35):
            seen.setdefault("glide_end", t)
        if age < 17 or ("wall_release" in seen and age >= 36
                        and "over_deck" not in seen and "glide_end" not in seen):
            mask |= JUMP
        return mask

    def traverse(self, t, x, z, held):
        # Plane 2 ignores the requested heading (AI/Procedur.c:5106).
        # Both faces run east. Check applied lateral motion after the turn.
        if held & (LEFT | RIGHT) == self.side:
            if self.side_start is None:
                self.side_start = t, x
            since, start = self.side_start
            if t-since >= 12:
                if x < start-.15:
                    self.side ^= LEFT | RIGHT
                self.side_start = None
        else:
            self.side_start = None
        return self.side | (UP if z < -22.3 else 0)

    def aim(self, t, frame, point, last, clip):
        x, y, z = point
        snake, cage = entity(frame, 21), entity(frame, 54)
        if active(snake, ride.SERPENT):
            uid, target = 21, xyz(snake)
        elif active(cage, CAGE) and int(cage[4]) > 0:
            uid, target = 54, xyz(cage)
        else:
            self.still = 0
            return 0
        if self.target != uid:
            self.target, self.still, self.fire = uid, 0, None
        if self.fire is not None and t-self.fire < 54:
            return FIRE if t-self.fire < 9 else 0
        # Stay on the diagonal dock. Approach from slightly north of the
        # firing point so the final southward turn does not walk off the lip.
        a, b, c = target
        if abs(x-a) > .85 or not -19.5 < y < -16.8:
            self.still = 0
            return steer(point, (a, -17.4))
        if clip not in GROUND or abs(z+27.75) > .25 or math.dist(point, LOCK) >= 10:
            self.still = 0
            return 0
        if uid == 21 and not (z > c+1 and y > b+2):
            self.still = 0
            return 0
        yaw = int(frame["KEYS"][4])
        if not yaw or error(facing(yaw), bearing(point, target)) > 15:
            self.still = 0
            return UP
        self.still = self.still+1 if math.dist(point, last) < .025 else 0
        if self.still >= 9 and t % 3 == 0:
            self.fire, self.still = t, 0
            self.reached.setdefault(f"fire_{uid}", t)
            return FIRE
        return 0


async def stream(peer, folder, ticks, profile, arm, *, ballot=None, work=None,
                 pilot_factory=Approach, heading_seat=1):
    """Direct P1 answers via Space. In Story only the last voter watches the wait."""
    waiting = set()
    pilot = pilot_factory(profile, arm, waiting=waiting if ballot is None else ())
    status = None
    voted = False
    with ExitStack() as stack, (folder/f"p{peer.slot}.log").open("xb") as out:
        ai = None
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(ride.SUBSCRIBE + (b"VOTES\n" if ballot else b""))

        async def send(t=0, keys=IDLE, heading=0):
            peer.seq += 1
            axis = f" {heading}" if heading and peer.slot == heading_seat else ""
            row = f"INPUTT {peer.seq} {keys[peer.slot-1]} {t}{axis}\n".encode()
            peer.writer.write(row)
            await peer.writer.drain()
            out.write(row)

        await send()
        started, frame = False, {}
        while True:
            try:
                line = peer.reader.readline()
                raw = await line if started else await asyncio.wait_for(line, .05)
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, tick, *fields = raw.decode("ascii").split()
            if kind == "VOTE" and ballot:
                status = tuple(map(int, (tick, *fields)))
            if kind in ("KEYS", "SCENE", "EGATE", "VEHICLE", "STATE", "WORLD"):
                frame[kind] = fields
            if kind == "WORLD":
                started = True
                t = int(tick)
                if ballot and peer.slot == 2:
                    owners = (work/"leases.txt").read_bytes().strip()
                    binding = (work/"drivers.txt").read_bytes().strip()
                    out.write(b"LEASE %d %s\nDRIVERS %d %s\n" % (t, owners, t, binding))
                if peer.slot == (4 if ballot else 1):
                    if ai is None:
                        trace, = folder.glob("*.trace.ai")
                        ai = stack.enter_context(trace.open("rb"))
                    read_prompts(ai, t, waiting)
                command = pilot.command(t, frame)
                if t % 3 == 0 and t < ticks:
                    await send(t, *command)
                if ballot and not voted and t < ticks and ballot(peer.slot, t, frame, status, waiting):
                    vote = f"SKIP {t} {status[1]}\n".encode()
                    peer.writer.write(vote)
                    out.write(vote)
                    await peer.writer.drain()
                    voted = True
                frame = {}


def record(ticks=3600):
    require(type(ticks) is int and 48 <= ticks <= 9000, "Use 48..9000 ticks")
    layout()
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="ski-entry-", dir=base))
    print("Evidence", folder, flush=True)
    plan = dict(mode="direct", level=MAP, test="smoke", ticks=ticks, sna=PROFILE.digest,
                host=digest, entry_revision=REVISION)
    (folder/"route.json").write_text(json.dumps(plan))
    logs = folder/"neutral"
    logs.mkdir()
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-ski-entry-") as tmp:
        env.update(OSO_PROFILE=str(Path(tmp)/"profile"), OSO_INPUT_AUDIT=str(logs),
                   OSO_AI_WATCH=WATCH, OSO_SHOT_LOG=str(logs/"shot.log"))
        with patch.dict(os.environ, env, clear=True), patch.object(ride, "stream", stream):
            run = ride.session(Path(tmp), logs, ticks, PROFILE, "neutral")
            asyncio.run(asyncio.wait_for(run, 120+ticks/15))
    require(hashlib.sha256(exe.read_bytes()).hexdigest() == digest, "Host changed")
    return folder


def progress(frames, revision=0):
    """Observed motion, including old pilots that never made it to the cage."""
    first_active = first_hang = None
    fire, clips, space = [], [], []
    last = pose(frames[1])[0]
    moved = 1
    for t, frame in frames.items():
        point = pose(frame)[0]
        if math.dist(point, last) > .001:
            moved = t
        last = point
        clip = int(frame["KEYS"][8]) >> 16
        clips.append((t, clip))
        if clip in (19, 20) and not first_hang:
            first_hang = t
        if active(entity(frame, 21), ride.SERPENT) and not first_active:
            first_active = t
        if int(frame["KEYS"][0]) & FIRE:
            if revision >= 6 and in_dialogue(frame):
                space.append(t)
            else:
                fire.append(t)
    result = dict(last_motion=moved, stationary_tail=len(frames)-moved, hang=first_hang,
                  clips=changes(clips)[-16:], active_serpent=first_active,
                  fire_ticks=len(fire), first_fire=fire[0] if fire else None)
    if revision >= 6:
        result["dialogue_space_ticks"] = len(space)
    return result


def crossing(frames, seen):
    """Keep the first jump visible even if a later respawn masks the miss."""
    jump = seen.get("jump")
    if not jump:
        return {}
    result = dict(takeoff=pose(frames[jump])[0])
    peak = jump
    for t in range(jump, seen.get("wall", len(frames))+1):
        frame = frames[t]
        point = pose(frame)[0]
        if point[2] > pose(frames[peak])[0][2]:
            peak = t
        if "repress" not in result and t > seen.get("release", t) and int(frame["KEYS"][0]) & JUMP:
            result.update(repress=t, repress_z=point[2], apex=peak, apex_z=pose(frames[peak])[0][2])
        if point[2] < NET_FOOT[2] and "below_foot" not in result:
            # Signed distance to the lower triangle's plane, not a contact
            # test. WORLD exposes the main origin, not its collision spheres.
            gap = sum((a-b)*n for a, b, n in zip(point, NET_FOOT, NET_NORMAL))
            result["below_foot"] = dict(tick=t, point=point, plane_gap=gap)
        fish = entity(frame, 14)
        if (active(fish, ["piranhapeti", "MIC_BancDePiran"])
                and math.dist(point, xyz(fish)) < 1):
            result.setdefault("piranha_near", t)
        if int(frame["WORLD"][0]) < int(frames[jump]["WORLD"][0]):
            result["hp_loss"] = t
            break
    return result


def climb_progress(frames, seen):
    """Measure applied side-only travel; UP+RIGHT alone can climb in place."""
    if "wall" not in seen:
        return {}
    first, end = seen["wall"], seen.get("detach", len(frames))
    start = pose(frames[first])[0]
    attached = [t for t in range(first, end+1)
                if int(frames[t]["KEYS"][8]) >> 16 in CLIMB]
    side = [t for t in attached if int(frames[t]["KEYS"][0]) in (LEFT, RIGHT)]
    bend = seen.get("bend", end+1)
    return dict(first=start, last=pose(frames[attached[-1]])[0],
                peak_z=max(pose(frames[t])[0][2] for t in attached),
                east=max(pose(frames[t])[0][0] for t in attached)-start[0],
                 side_before=sum(t < bend for t in side), side_after=sum(t >= bend for t in side))


def dock_flight(frames, seen):
    """First wall flight only. A transient empty pose is not touchdown."""
    result = {}
    if "wall_release" not in seen:
        return result
    # A release requested just before contact can echo after touchdown.
    end = seen.get("fire_54", seen.get("dock", len(frames)))
    for t in range(seen["wall_release"]+1, end+1):
        frame = frames[t]
        point = pose(frame)[0]
        held = int(frame["KEYS"][0])
        if held & JUMP:
            result.setdefault("repress", t)
            if held == JUMP | UP | LEFT:
                result.setdefault("diagonal", t)
            elif held == JUMP | UP:
                result.setdefault("south", t)
            if "release" in result:
                result.setdefault("retap", t)
        elif "repress" in result:
            result.setdefault("release", t)
        if point[2] <= -27.74 and "deck_height" not in result:
            result["deck_height"] = dict(tick=t, point=point, distance=math.dist(point[:2], LANDING))
        if int(frame["WORLD"][0]) < int(frames[seen["wall_jump"]]["WORLD"][0]):
            result["hp_loss"] = t
            break
    return result


def dialogue(frames, report, edges, speaker, calls, broken, start, events, *, shared=False, tow=True):
    """Keep the break, playback and native speaker replies visible even on failure."""
    opened = [t for t, uid, a, b in edges if (uid, a, b) == (55, 6, 4)]
    ended = [t for t, uid, a, b in edges if (uid, a, b) == (55, 4, 2)]
    polls, answers, blocked, acks = [], [], [], []
    signals = {}
    valid = ("eCond_IsValidObject", 1)
    for (t, uid, rule), ops in calls.items():
        if (uid, rule) == (58, 1):
            for name, value in ops:
                if name == HELD:
                    polls.append(t)
                    if value == 1:
                        answers.append(t)
        if (uid, rule) == (58, 2) and (CHANGE, -1) in ops:
            # Keep order when a write and consumption share an engine tick.
            signals[t] = len(acks)
        if (uid, rule) == (55, 3):
            # First arm reads d5 (#58). The second reads d65 (#56);
            # an unrelated character bit must never answer a subtitle.
            if ops == [valid, (BIT, 0), valid, (BIT, 0)]:
                blocked.append(t)
            if ops[:3] == [valid, (BIT, 1), (CHANGE, -1)]:
                acks.append(t)
    scene = report["dialogue"] = dict(
        opened=opened, ended=ended, speaker=speaker, first_poll=polls[0] if polls else None,
        poll_count=len(polls), answers=answers, first_blocked=blocked[0] if blocked else None,
        last_blocked=blocked[-1] if blocked else None, blocked_ticks=len(blocked), acknowledgments=acks)
    if len(opened) == 1:
        t = opened[0]
        before, now = calls.get((t-1, 55, 1), []), calls.get((t, 55, 1), [])
        if (broken <= t-1 and before[:1] == [(BIT, 1)] and before[-1:] == [WAIT]
                and now[:1] == [WAIT] and now[-1:] == [("eProc_ChangeMyComport", -1)]):
            scene["cage_bit"] = t-1
    if report["revision"] < 6:
        return  # Historical capture: no #58 AI watch, retain its original proof below.
    require("cage_bit" in scene, "Missing #55 cage bit -> one-frame FrozenWait -> I4")
    require(not any((uid, rule) == (55, 2) and ("eCond_JustPressedBut", 1) in ops
                    for (_, uid, rule), ops in calls.items()), "Unexpected #55 movie skip")
    require(len(answers) == len(acks) == 6 and len(set(answers)) == 6,
            f"Missing #58 subtitle answers or #55 acknowledgments ({len(answers)}/6, {len(acks)}/6)")
    pages = speaker[1:25]
    require(speaker[:1] == [(1, 1, 2)] and [r[1:] for r in pages] == [(2, 3), (3, 2)]*12
            and all(a[0] < b[0] for a, b in zip(pages, pages[1:]))
            and opened[0] < pages[0][0] and len(ended) == 1 and pages[-1][0] <= ended[0],
            "Incomplete #58 captions or missing #55 I4 -> I2")
    require(not any(r[3] == "ALLOC" and r[7] == "1" and tuple(r[10:]) == MODEL
                    and opened[0] <= int(r[2]) <= ended[0] for r in events),
            "P1 launched a projectile during dialogue")

    def signed(t, key):
        f = frames[t]
        return (f["SAMPLES"][0] == f["OWNERS"][0] and int(f["SAMPLES"][1]) > 0
                and f["SCENE"] == f["EGATE"] == ["0"] and int(f["KEYS"][0]) == key)

    previous = opened[0]
    for page, press, ack in zip(range(5, 11), answers, acks):
        enter, leave, following = (r[0] for r in pages[2*page:2*page+3])
        if shared:
            # The cage can retire after the director binds the cast.
            require(enter < press < leave and active(entity(frames[press], 55), MOVIE)
                    and active(entity(frames[press], 58), SPEAKER)
                    and frames[press]["SCENE"] != ["0"] and frames[press]["KEYS"][:4] == ["0"]*4,
                    f"Misplaced shared answer on subtitle {168+page}")
        else:
            require(enter < press < leave and signed(press, FIRE) and in_dialogue(frames[press])
                    and any(signed(t, 0) for t in range(previous+1, press))
                    and any(t % 3 == 0 and (HELD, 0) in calls.get((t, 58, 1), [])
                            and in_dialogue(frames[t]) for t in range(enter, press)),
                    f"Unsigned or misplaced P1 Space on subtitle {168+page}")
        require(any((press <= t if shared else press < t) and t <= min(leave, ack) and consumed == page-5
                    for t, consumed in signals.items()) and ack <= following,
                f"Missing ordered #58 signal and #55 reply on subtitle {168+page}")
        previous = press
    if not shared:
        require(any(signed(t, 0) for t in range(previous+1, ended[0]+1)), "Space held past playback")
    activated = report["activate"]
    require(len(activated) == 1 and pages[-2][0] <= activated[0] and acks[-1] < activated[0],
            "Missing unique #56 activation after dialogue")
    if report["revision"] >= 7:
        require(report["active_serpent"] in (activated[0], activated[0]+1),
                "#56 activated but #21 did not wake on WORLD")
        if not tow:
            require(shared and start is None, "Unexpected tow in shared dock visit")
            return
        require("fire_21" in report["reached"], "No stationary tow attempt after #21 woke")
        require(report["tow_gate"]["hits"], "No #21 I3/r1 collider after activation")
    require(start and max(ended[0], activated[0]) < start, "Missing post-dialogue #21 gate")


def gate(trace, start, report, frames, events, tracks, *, shared=False):
    """Bind the retail predicates to the actual edge, caller and rule."""
    seen = report["reached"]
    edges, grabs, glides, launches, takeoffs = [], [], [], [], []
    glide_exits = []
    speaker = []
    for r in rows(trace):
        if r[0] == "EDGE" and r[2:6] == [MAP, "1", "0", "0"]:
            channel, source, dest = map(int, r[6:])
            if (channel, dest) == (0, 5):
                glides.append(int(r[1]))
            if (channel, source) == (0, 5):
                glide_exits.append(int(r[1]))
            if (channel, dest) in ((0, 25), (1, 16)):
                takeoffs.append((int(r[1]), channel))
            if (channel, dest) in ((0, 28), (1, 9)):
                grabs.append((int(r[1]), channel, dest))
            if (channel, source, dest) in ((0, 28, 25), (1, 9, 16)):
                launches.append((int(r[1]), channel))
        if r[0] == "EDGE" and r[3] == "58" and report["revision"] >= 5:
            require(r[2:7] == [MAP, "58", "23", "34", "0"], "Wrong Ski_10 speaker")
            speaker.append((int(r[1]), int(r[7]), int(r[8])))
        if r[0] == "EDGE" and r[3] in ("54", "55", "56"):
            uid, family, model, reflex, a, b = map(int, r[3:])
            require(r[2] == MAP and (family, model) == {54: (18, 22), 55: (23, 31),
                    56: (24, 32)}[uid], "Wrong cage or scene actor")
            if not reflex:
                edges.append((int(r[1]), uid, a, b))
    report["rescue_edges"] = edges[:24]
    report["glide_edges"] = glides[:8]
    report["glide_exits"] = glide_exits[:8]
    report["grab_edges"] = grabs[:8]
    report["wall_launch_edges"] = launches[:8]
    calls = {}
    probes = report["climb_probes"] = []
    hero_ops = deque(maxlen=3)
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        if actor == "1" and seen.get("jump", math.inf) <= int(local) <= seen.get("wall", math.inf):
            # The null test wraps GetCollisionPointMaterial, not the
            # nested normal operand or the earlier unrelated null check.
            hero_ops.append((local, rule, node, value))
            if node == "eCond_IsNullVector" and list(hero_ops) == [
                    (local, "1", "eFunc_GetCollisionPointMaterial", "-1"),
                    (local, "1", "eFunc_GetNormalCollideVector2", "-1"),
                    (local, "1", node, value)]:
                probes.append((int(local), int(value)))
        if actor in ("21", "54", "55", "56", "58", "83"):
            require(level == MAP, "Mixed entry visit")
            key = int(local), int(actor), int(rule)
            calls.setdefault(key, []).append((node, int(value)))
    hits = [(t, uid, rule) for (t, uid, rule), ops in calls.items()
            if ("eCond_HitByCollider", 1) in ops]
    report["colliders"] = hits[-16:]
    activated = [t for (t, uid, rule), ops in calls.items() if (uid, rule) == (56, 1)
                 and ("eProc_ActivateObject", -1) in ops]
    report["activate"] = activated
    if report["revision"] >= 7:
        # If4 is intermittent. Keep the actual native operands, including
        # failures and short circuits, even if the I3 -> I2 edge is absent.
        polls, attempts = [], []
        for (t, uid, rule), ops in calls.items():
            if (uid, rule) != (21, 1) or not activated or t < activated[0] or t > (start or len(frames)):
                continue
            if any(name == "eCond_HitByCollider" for name, _ in ops):
                polls.append(t)
            if ("eCond_HitByCollider", 1) in ops:
                attempts.append(dict(tick=t, predicates=[op for op in ops if op[0] in (
                    "eCond_HitByCollider", "eCond_SeePerso", "eCond_Greater", "eFunc_DistanceYToPerso")]))
        report["tow_gate"] = dict(first_poll=polls[0] if polls else None, poll_count=len(polls),
                                  hits=attempts[-8:])
    require((1, 56, 1, 2) in edges and ("eProc_DesactivateObject", -1) in calls.get((1, 56, 1), []),
            "Missing fresh #56 deactivation of #21")
    require("jump" in seen, "No applied bridge jump")
    require("wall" in seen, "Missed first climb after bridge jump; no wall pose before cage approach")
    if report["revision"] >= 2:
        repress = report["crossing"].get("repress", 0)
        require(seen["jump"] < seen.get("release", 0) < repress < seen["wall"]
                and any(repress <= t <= seen["wall"] for t in glides),
                "Missing applied jump release, re-press or native I5 glide before climb")
        require(all(any(seen["jump"] <= t <= seen["wall"]+1 and (c, d) == mode
                        for t, c, d in grabs) for mode in ((0, 28), (1, 9))),
                "Missing native I28/R9 at first climb")
    if report["revision"] >= 4:
        require(all((seen["jump"], c) in takeoffs for c in (0, 1))
                and seen["release"] <= seen.get("hover", 0) < repress and repress in glides,
                "Missing applied bridge takeoff or glide edge")
        require(any(repress <= t <= seen["wall"] and null == 0
                    and (t, 0, 28) in grabs and (t, 1, 9) in grabs for t, null in probes),
                "Missing non-null material probe and paired native grab")
    climb = report["climb"]
    if "bend" not in seen and not climb["side_before"] and climb["east"] < .15:
        raise ValueError("Entry stopped before bend: no eastward progress or side-only climb input")
    for milestone in ("bend", "detach"):
        require(milestone in seen, f"Entry stopped before {milestone}")
    if report["revision"] >= 3:
        require(climb["side_before"] >= 6 and climb["side_after"] >= 4
                and climb["last"][0]-climb["first"][0] > 30,
                "Missing applied side-only traversal on both net spans")
        jump = seen.get("wall_jump", 0)
        require(seen["detach"] < jump < seen.get("wall_release", 0)
                and all((jump, channel) in launches for channel in (0, 1)),
                "Missing applied wall jump, release or native I28/R9 exit")
    for milestone in ("dock", "fire_54"):
        require(milestone in seen, f"Entry stopped before {milestone}")
    if report["revision"] >= 3:
        require(seen["wall_release"] <= seen["dock"], "Wall jump held past landing")
    if report["revision"] >= 5:
        flight = report["dock_flight"]
        require(flight.get("repress") in glides and "retap" not in flight and "hp_loss" not in flight
                and seen["wall_release"] < flight["repress"] <= flight.get("diagonal", 0)
                < flight.get("south", 0) <= seen.get("over_deck", 0)
                <= flight.get("release", 0) <= seen["fire_54"]
                and not any(flight["repress"] <= t < seen["over_deck"] for t in glide_exits),
                "Missing uninterrupted I5 glide and applied dock turns")
    breaks = [(t, a) for t, uid, a, b in edges if uid == 54 and a in (2, 5) and b == 3]
    require(len(breaks) == 1, "Missing unique cage #54 break")
    broken, source = breaks[0]
    require((broken, 54, 3 if source == 2 else 1) in hits
            and any(t <= broken and (uid, a, b) == (54, 6, 2) for t, uid, a, b in edges),
            "No awake cage collider at break")
    require(any(t <= broken and (uid, rule) == (83, 2)
                and ("eCond_CollideWithGround", 1) in ops and ("eCond_IsInComport", 1) in ops
                and ("eProc_ChangeManyCustomBits", -1) in ops
                for (t, uid, rule), ops in calls.items()), "Missing grounded #83 unlock")
    report["cage"] = shot(frames, events, tracks, 54, seen["fire_54"], broken,
                          impact=trace.with_suffix(".impact.log"))
    if report["revision"] >= 5:
        dialogue(frames, report, edges, speaker, calls, broken, start, events, shared=shared)
    if report["revision"] < 6:
        require(len(activated) == 1 and start and broken <= activated[0] < start
                and any(broken <= t <= activated[0] and (uid, a) == (55, 6)
                        and ("eCond_IsCustomBitSet", 1) in calls.get((t, 55, 1), [])
                        for t, uid, a, b in edges), "Missing cage scene -> #56 activation -> #21 gate")
    # AI/Cond.c: SeePerso is an unobstructed segment between bounding
    # centres. AI/AITools.c: signed delta in the target's inverse basis.
    # WORLD lacks that basis. Require both native comparisons in order.
    ops = calls.get((start, 21, 1), [])
    expected = [("eCond_HitByCollider", 1), ("eCond_SeePerso", 1), ("eCond_Et", 1),
                ("eFunc_GetPersoAbsolutePosition", -1), ("eCond_Greater", 1),
                ("eFunc_DistanceYToPerso", -1), ("eCond_Greater", 1), ("eCond_Et", 1)]
    names = {node for node, _ in expected}
    require([(node, value) for node, value in ops if node in names] == expected
            and ops[-1] == ("eProc_ChangeMyComport", -1),
            "Incomplete serpent I3/r1 collider, sight, height or signed Y")
    return broken, activated[0]


def cage_contact(path, end, hit, target, impact):
    """Pool PLACE precedes collision. Only a native write/read pair can
    bridge the final unpublished step to #54, never extrapolation alone."""
    if not impact or not impact.is_file() or path[-1][0] != end-1:
        return False
    last = path[-1][1]
    stride = math.dist(path[-2][1], last)
    if not (0 < stride <= .42 and math.dist(last, target) < 4+stride):
        return False
    contacts = [r for r in rows(impact) if r[:2] == ["IMPACT", MAP] and
                end <= int(r[2]) <= hit and r[3] == "54"]
    write = ["IMPACT", MAP, str(end), "54", "18", "22", "CWRITE", "10", "1", "1"]
    read = ["IMPACT", MAP, str(hit), "54", "18", "22", "CREAD", "10", "1", "1"]
    return len(contacts) >= 2 and contacts[-1] == read and all(r == write for r in contacts[:-1])


def shot(frames, events, tracks, uid, earliest, hit, *, impact=None):
    """A distinct direct P1 projectile approaching this actor when its AI polls."""
    owner = frames[hit]["OWNERS"][0]
    matches = []
    for release in events:
        end = int(release[2])
        if not (release[3] == "RELEASE" and 0 <= hit-end <= 4
                and release[6:10] == ["0", "1", owner, "1"]):
            continue
        alloc, retired = [r for r in events if r[4:6] == release[4:6]]
        launch = int(alloc[2])
        require(alloc[3] == "ALLOC" and alloc[6:10] == release[6:10] and retired == release
                and 0 < int(alloc[5]) and launch < end, "Invalid P1 shot lifetime")
        if tuple(alloc[10:]) != MODEL or launch < earliest:
            continue
        fire = next((t for t in range(launch, max(earliest-1, launch-21), -1)
                     if int(frames[t]["KEYS"][0]) & FIRE and int(frames[t]["SAMPLES"][1])
                     and frames[t]["SAMPLES"][0] == owner and frames[t]["SCENE"] == ["0"]), None)
        if not fire:
            continue
        actor = entity(frames[fire], uid)
        require(active(actor, CAGE if uid == 54 else ride.SERPENT), "Shot at inactive target")
        target = xyz(actor)
        path = tracks.get((int(alloc[4]), launch), [])
        require(len(path) >= 2 and end-2 <= path[-1][0] <= end
                and all(t == launch+i and all(map(math.isfinite, pos)) for i, (t, pos) in enumerate(path))
                and math.dist(path[0][1], pose(frames[launch])[0]) < 3
                and (math.dist(path[-1][1], target) < 4 or
                     uid == 54 and cage_contact(path, end, hit, target, impact))
                and math.dist(path[0][1], target) > math.dist(path[-1][1], target)+2,
                f"Missing P1 projectile travel toward #{uid}")
        matches.append(dict(fire=fire, launch=launch, release=end, hit=hit, serial=int(alloc[5])))
    require(len(matches) == 1, f"No unique signed P1 shot for #{uid}")
    return matches[0]


def prompt_ticks(path):
    waiting = set()
    trace, = path.glob("*.trace.ai")
    with trace.open("rb") as log:
        read_prompts(log, math.inf, waiting)
    return waiting


def entry(path, frames, arm, revision=REVISION, waiting=None, *, shared=False):
    report = arm["entry"] = progress(frames, revision)
    report["revision"] = revision
    trace, = path.glob("*.trace")
    start = arm.get("start")
    if shared:
        require(revision == 7 and waiting is None, "Expected shared r7 navigation")
        waiting = ()
    elif revision >= 6 and waiting is None:
        waiting = prompt_ticks(path)
    pilot = Approach(revision=revision, waiting=waiting)
    for t, frame in frames.items():
        pilot.command(t, frame)
        if t == start:
            break
    seen = report["reached"] = pilot.reached
    report["crossing"] = crossing(frames, seen)
    report["climb"] = climb_progress(frames, seen)
    report["dock_flight"] = dock_flight(frames, seen)
    events, tracks = [], {}
    if "fire_54" in seen:
        events = [r for r in rows(path/"shot.log") if r[:2] == ["SHOT", MAP]]
        tracks = trajectories(path)
    broken, activated = gate(trace, start, report, frames, events, tracks, shared=shared)
    if revision >= 4:
        # A missing read must not impersonate the release between presses.
        samples = [seen["jump"], seen["release"], report["crossing"]["repress"],
                   seen["wall_jump"], seen["wall_release"]]
        if revision >= 5:
            samples.extend(report["dock_flight"][key] for key in ("repress", "diagonal", "south", "release"))
        for t in samples:
            f = frames[t]
            require(f["SAMPLES"][0] == f["OWNERS"][0] and int(f["SAMPLES"][1]) > 0
                    and f["SCENE"] == ["0"], f"Unsigned P1 jump or release at {t}")
    require(arm["serpent_edges"][:2] == [(1, 1, 3), (start, 3, 2)]
            and report["active_serpent"] in (activated, activated+1),
            "Wrong serpent activation or startup")
    route = ("bridge", "lip", "jump", "wall", "bend", "detach", "dock", "fire_54", "fire_21")
    require(all(key in seen for key in route) and all(seen[a] <= seen[b] for a, b in zip(route, route[1:]))
            and seen["fire_54"] < broken <= activated <= seen["fire_21"] < start,
            "Missing bridge, wall traversal, dock or separate firing phases")
    require(all(math.dist(pose(frames[t-1])[0], pose(frames[t])[0]) < 2
                for t in range(3, seen["fire_54"]+1))
            and sum(int(frames[t]["KEYS"][8]) >> 16 in CLIMB
                    and bool(int(frames[t]["KEYS"][0]) & (LEFT | RIGHT))
                    for t in range(seen["wall"], seen["detach"])) >= 12,
            "Discontinuous approach or no sustained wall input")
    report["tow"] = shot(frames, events, tracks, 21, seen["fire_21"], start)
    require(report["cage"]["serial"] != report["tow"]["serial"], "Reused projectile")


def clocked_delivery(folder, frames, sent, report, arm, *, verify):
    """Distinguish a signed but late input from an unbound mailbox.

    Check the relay and poll clocks independently, then enforce ski_ride's
    original end-to-end deadline and mounted challenge for every revision.
    """
    owners = frames[1]["OWNERS"]
    writes = {i: deque() for i in ride.SEATS}
    received, commits = relay_inputs(folder, owners, writes=writes)
    for i in ride.SEATS:
        require(sent[i].keys() == received[i].keys(), f"Incomplete P{i} relay input")
        for n, (source, key, at) in received[i].items():
            require(sent[i][n] == (key, source) and at <= len(frames)
                    and (not source or source <= at <= source+INPUT_AGE), f"Invalid P{i} send {n}")

    clock, ages, pending = {0: 0}, {}, {}
    t = previous = primary_changed = 0
    late = []
    stats = report["input_clock"] = dict(max_trip=0, max_committed=0, max_age=0, over_nine=late)
    for kind, stamp, *fields in rows(folder/"native.input.log"):
        ns = int(stamp)
        require(ns > 0 and ns >= previous, "Reversed native input clock")
        previous = ns
        if kind == "FRAME":
            t += 1
            require(t in frames and fields == [str(t)] and frames[t]["OWNERS"] == owners,
                    "Wrong input frame or owner")
            clock[t] = ns
            f = frames[t]
            before = frames[max(1, t-1)]
            dead = int(f["LIFE"][0]) | int(before["LIFE"][0])
            scene = f["SCENE"] != ["0"] or before["SCENE"] != ["0"]
            for i in ride.SEATS:
                require(i in pending or t == i == 1 or (i > 1 and scene), f"Missing P{i} poll at {t}")
                sample = pending.get(i)
                gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
                actual = seq, gen, int(f["KEYS"][i-1])
                staged = (i > 1 and report.get("start", t) < t
                          and (not report.get("guest_resume") or t < report["guest_resume"]))
                eligible = (isinstance(sample, tuple) and sample[1]
                            and not (dead & (1 << (i-1)) or staged or scene))
                require(actual == (sample if eligible else (0, 0, 0)), f"Wrong P{i} reply at {t}")
            pending.clear()
            continue
        require(kind == "POLL" and len(fields) == 7, "Invalid native poll")
        i, n, g, key, age = map(int, fields[:5])
        require(i in ride.SEATS and (i not in pending or i == 1 and t < len(frames)),
                f"Duplicate or foreign poll at {t+1}")
        sample = pending[i] = story_poll(writes, ns, t+1, i, n, g, key, age, *fields[5:])
        prior, count = ages.get(i, (None, 0))
        identity = prior if sample == "OPEN" else (n, g)
        # oso_keyboard ages P1 in engine frames even on repeated polls;
        # clones age once per read, and do not read during a scene.
        if identity != prior:
            count = 0
            if i == 1:
                primary_changed = t
        elif i == 1:
            count = min(INPUT_LIFETIME, max(1, t-primary_changed))
        else:
            count = min(INPUT_LIFETIME, count+1)
        require(age == count, f"Wrong P{i} native age at {t+1}")
        ages[i] = identity, count
        if not g:
            continue
        written, at, _ = writes[i][0]
        source, mask, recv = received[i][n]
        trip, committed = t+1-source, t+1-at
        require(commits[i, n] == (at, g, key) and mask == key and str(g) == owners[i-1]
                and 0 < source <= recv <= at <= t and clock[at] <= written <= ns
                and trip <= INPUT_AGE and committed <= INPUT_LIFETIME, f"Unbound P{i} input at {t+1}")
        if t < len(frames):
            stats["max_trip"] = max(stats["max_trip"], trip)
            stats["max_committed"] = max(stats["max_committed"], committed)
            stats["max_age"] = max(stats["max_age"], age)
            if trip > 9:
                late.append(dict(tick=t+1, seat=i, sequence=n, source=source, receive=recv,
                                 commit=at, age=age))
    require(t == len(frames) and pending.keys() <= {1}, "Incomplete native clock")
    stats["bound"] = True
    verify(folder, frames, sent, report, arm)


def inspect(folder):
    folder = Path(folder)
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        require(isinstance(plan, dict) and plan.get("level") == MAP and plan.get("test") == "smoke",
                "Expected Ski_10 smoke capture")
        revision = plan.get("entry_revision", 0)
        require(type(revision) is int and revision in (0, *REVISIONS), "Unknown entry revision")
        waiting = prompt_ticks(folder/"neutral") if revision >= 6 else ()
    except (OSError, ValueError) as exc:
        return dict(passed=False, errors={"route": str(exc)}, arms={})
    # Replay old commands with their original policy. A legacy diagnosis
    # cannot qualify as a new entry even if its ride checks pass.
    policy = partial(Approach, revision=revision, waiting=waiting) if revision else ride.Approach
    delivery = partial(clocked_delivery, verify=ride.delivery)
    with patch.object(ride, "Approach", policy), patch.object(ride, "delivery", delivery):
        result = ride.inspect(folder)
    if "neutral" in result["arms"]:
        arm = result["arms"]["neutral"]
        path = folder/"neutral"
        try:
            frames = host_frames(path)
            if not revision:
                arm["entry"] = progress(frames)
                raise ValueError("Legacy approach; no fresh entry and shot proof")
            entry(path, frames, arm, revision, waiting)
        except (OSError, ValueError, KeyError, TypeError, IndexError) as exc:
            result["errors"]["neutral/entry"] = str(exc)
    result["passed"] = not result["errors"]
    return result


def audit(folder):
    result = inspect(folder)
    require(result["passed"], json.dumps(result["errors"]))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = cli.add_mutually_exclusive_group(required=True)
    source.add_argument("--capture", type=Path)
    source.add_argument("--record", action="store_true")
    source.add_argument("--layout", action="store_true")
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--diagnose", action="store_true")
    args = cli.parse_args()
    if args.ticks is not None and not args.record:
        cli.error("--ticks requires --record")
    if args.layout:
        layout()
        print("Verified Ski_10 bridge, climb, cage 852, six subtitle waits, activation and tow gate")
    else:
        result = inspect(args.capture or (record() if args.ticks is None else record(args.ticks)))
        print(json.dumps(result, indent=2))
        if not result["passed"] and not args.diagnose:
            raise SystemExit(1)
