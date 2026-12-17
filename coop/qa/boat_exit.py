"""Four timed sockets, cold Boat slide -> guest ECO exit -> saved next map.

python -B -m qa.boat_exit --record --level Boat01 --guest 2
python -B -m qa.boat_exit --record --level Boat02 --guest 2 --retreat
python -B -m qa.boat_exit --audit buildlogs/evidence/diagnostic-boat-...
python -B -m qa.boat_exit --audit-p1 buildlogs/evidence/diagnostic-boat-...
python -B -m qa.boat_exit --audit-survivor buildlogs/evidence/diagnostic-boat-...

Only --record launches. Direct starts are diagnostics, never earned progress.
--retreat requires a native release, fresh pin and exit in the same visit.
--audit keeps an all-live Boat01 guest transfer distinct from an isolated pass.
--audit-p1 checks a natural Boat01 host transfer separately from guest isolation.
--audit-survivor checks a surviving guest's Boat01 exit with casualties, not a clean pass.
"""
import argparse
import asyncio
from collections import Counter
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

from abilities.early_route import DOWN, FIRE, JUMP, LEFT, RIGHT, UP
from campaign import eco_profiles as retail
from campaign.compile_events import parse_trace, require
from net import checkpoints, host
from net.client import Client
from net.server import life_for_slot
from qa import health_handoff
from qa.astro_route import mailboxes, relay_inputs
from qa.bonus_finish import applied
from qa.ending_handoff import committed, transfer
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level
from qa.learn30_exit import preserve
from qa.learn30_route import steer
from qa.morb_fade_live import SUBSCRIBE
from qa.parallel_live import HOST, host_hash
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows
from qa.temple_route import AXIS


MARKER = "DIAGNOSTIC-DIRECT.txt"
OWNER, RETREAT, EXIT = "ECO_OWNER_SEAT", "ECO_RETREAT_SEAT", "ECO_EXIT_SEAT"
START, ARRIVAL = 30, 90
I22_TICKS = 104  # Boat01: first DEATH_VIEW through the last positive WORLD
TARGET = {"Boat01": "Boat02", "Boat02": "Astro_00"}
PROFILE = {p[0]: p for p in retail.PROFILES if p[0] in TARGET}
GATE = {"Boat01": (-165.67064, 706.58533, -367.75900),
        "Boat02": (6463.49121, 2298.31152, 7441.87793)}
# Cold MOVE1 observations in survey-6s9eqzru. These are checks, never writes.
SPAWN = {"Boat01": (-15.80138, -386.38986, 324.49381),
         "Boat02": (6023.45459, 2071.86230, 8256.38086),
         "Astro_00": (13.94421, 65.10061, -8.64857)}


def layout(level):
    base = retail.levels()
    header = Path(retail.__file__).with_name("oso_eco_exit.h").read_text(encoding="ascii")
    retail.runtime(header)
    name = f"{level}/{level}.sna"
    data = read_level(base, name, {name: retail.IMAGES[level][0]})
    retail.verify(data, level, retail.hero_ref(read_level(base, "Fix.sna")), header)
    _, ptr = cage_readers(data)
    xyz = struct.unpack_from("<3f", data, ptr(ptr(PROFILE[level][1]+12)+36)+4)
    require(math.dist(xyz, GATE[level]) < .001, "Unknown ECO transform")


# Candidate lines, not evidence of passage. After the Lum at Y=313 use
# the cross-sections of the slide itself, not the pickups.
# Boat01: lava #25/28/30 and propeller #21. Boat02: barrier #30, switches
# #31/21/25/33/36 and springboards #22/24/32/35.
LANES = {
    "Boat01": ((-14, -346), (-9, -292), (5, -247), (10, -230), (8, -208),
               (3, -168), (0, -145), (-10, -86), (-24, -36), (-31, -3),
               (-40, 43), (-46, 76), (-55, 106), (-54, 174), (-22, 217),
               (0, 266), (11, 313),
               # 0x163dc: run-up, #29/30 crossing and landing.
               (10.46, 345.92), (1.58, 377.57), (-8.88, 402.96),
               (-23.45, 423.59), (-23.48, 441.74),
               # 0x3ce58: eastbound return; 0x376c4: long west bend.
               (-15.60, 464.31), (-9.58, 483.24), (-4.10, 513.66),
               (-8.95, 544.72), (-21.37, 573.13), (-42.46, 602.08),
               (-63.75, 622.48), (-91.86, 637.29), (-116.58, 647.34),
               (-139.23, 658.91), (-149.26, 668.35)),
    "Boat02": ((6023, 2100), (6023, 2158), (6014, 2189), (6013, 2213),
               (6015, 2241), (6005, 2275), (6000, 2300), (6005, 2338),
               (6000, 2377), (6001, 2411), (5997, 2485), (5999, 2518),
               (6006, 2542), (6009, 2574), (6014, 2600), (6012, 2639),
               (6013, 2700), (6017, 2766), (6032, 2792), (6055, 2806),
               (6103, 2814), (6142, 2829), (6177, 2812), (6218, 2824),
               (6240, 2823), (6305, 2822), (6359, 2813), (6442, 2821),
               (6482, 2819), (6510, 2804), (6514, 2728), (6504, 2691),
               (6505, 2650), (6505, 2599), (6507, 2508), (6505, 2442),
               (6488, 2325), (6463, 2298)),
}
# The last Boat01 seam (0x376c4 -> 0x3bb08) is continuous into the gate.
# Trigger the two oblique crossings by world Y, independent of lateral error.
LAVA_Y = {7: -152, 20: 380}
LIPS = {"Boat01": {1, *LAVA_Y}, "Boat02": {4, 10, 26, 28, 34, 36}}
SWITCHES = ((6024.69, 2168.57), (6248.64, 2830.65), (6439.22, 2823.95),
            (6492.36, 2627.88), (6521.29, 2507.79))


def second_bank(point, previous):
    """Boat01: lead the turn across #27/28, then follow the landing strip."""
    x, y = point[:2]
    vx, vy = ((a-b)/3 for a, b in zip(point[:2], previous[:2]))
    # r17: in 30 ticks from the last west command the four seats coasted
    # another 23-24 times their lateral velocity. Correct before takeoff.
    ahead = y+30*vy
    # Mesh 0x2cf10: centre of 58/59 at the far lip, then 6/5 downstream.
    centre = -1.3-(ahead+131.6)*(.14 if ahead < -131.6 else .19)
    error = centre-(x+24*vx)
    return DOWN | (LEFT if error > 1.25 else RIGHT if error < -1.25 else 0)


def trim_east(point, previous, direction):
    """Release east before the 0x1d85c -> 0x2cf10 seam, not at the rim."""
    x, y = point[:2]
    vx, vy = ((a-b)/3 for a, b in zip(point[:2], previous[:2]))
    # 4igtrab5 P1 and d1f40ecd P3/P4 still accelerated east through
    # vx=.23. By the old 24-tick guard, full west couldn't hold edge 1->3.
    # At Y=-215 successful lines are near X=12, with five units to spare.
    if direction & LEFT and vy > .1 and vx > .14 and x+vx*(-215-y)/vy > 12:
        return DOWN
    return direction


def trim_landing(point, previous, lead):
    """Aim through the second landing at Y=-109, then follow the strip."""
    x, y = point[:2]
    vx, vy = ((a-b)/3 for a, b in zip(point[:2], previous[:2]))
    if -147 <= y < -114 and vy > .1:
        # 0x2cf10:58/59 -> 6/5. In d1f40ecd the X=-4.68 line carried
        # speed; X=-6.34 lost 19 ticks by Y=-40. Both land well inside.
        error = (-4.6 if lead else -6.8)-(x+vx*(-109-y)/vy)
        return DOWN | (LEFT if error > .4 else RIGHT if error < -.4 else 0)
    return second_bank(point, previous)


def west_edge(point, previous):
    """Project 24 ticks along Boat01's indexed 0x299f8:6->8 west rim."""
    x, y = (a+8*(a-b) for a, b in zip(point[:2], previous[:2]))
    if not -32.062 <= y <= -7.221:
        return False
    west = -32.021 - (y+32.062)*3.064/24.841
    # jid0pszs: P3/P4 projected 1.94 inside at 813 and crossed at 855.
    # P1 kept >=2.50, P2 >=5.32 and the previous slow pair >=3.46.
    return x-west < 2.25


def lane_segment(course, leg, ahead):
    while ahead > 0 and leg < len(course)-1:
        leg += 1
        ahead -= math.dist(course[leg-1], course[leg])
    return course[leg-1], course[leg], ahead


def sprint_lip(point, previous, clip):
    """Boat01: carry speed out of the landing, then hop along two long chords."""
    if clip not in (85, 152, 153, 154, 155, 156, 157, 216):
        return None
    x, y = point[:2]
    vx, vy = ((a-b)/3 for a, b in zip(point[:2], previous[:2]))
    # 0x3ce58:5/4. Catch the eastward turn before horizontal speed
    # falls from .67 at Y=465 to .54 at the next seam in qx1nhdx2.
    if 464 <= y < 469 and -21 < x < -18 and .05 <= vx <= .16 and .60 <= vy <= .74:
        return 23
    # 0x376c4: project the unforced drift toward the diagonal (x+y
    # near 560, allow four more before steering west) and the straight
    # through (-116.58,647.34). Skip a bad line instead of forcing a jump.
    if (567 <= y < 575 and -.34 <= vx <= -.22 and .42 <= vy <= .54
            and abs(x+y+65*(vx+vy)-564) < 4):
        return 27
    if (-78 < x <= -70 and -.58 <= vx <= -.45 and .19 <= vy <= .32
            and abs(y+.45*x+75*(vy+.45*vx)-595) < 4):
        return 30


def split_lip(point, previous, clip, jumps):
    """Skip sprint's 23/27: too much northward momentum into the east rim."""
    x, y = point[:2]
    if 7 in jumps and 240 <= y < 246 and -12 < x < -7 and clip in (85, 152, 157):
        # 0x3dd1c:4/1 -> 0/2 -> 15/13. Check the unforced crossing
        # before committing to the long straight, not just takeoff speed.
        vx, vy = ((a-b)/3 for a, b in zip(point[:2], previous[:2]))
        if .14 < vx < .23 and .54 < vy < .61 and 3 < x+vx*(295-y)/vy < 13:
            return 16
    if 20 in jumps and x <= -70 and sprint_lip(point, previous, clip) == 30:
        return 30


def trim_west(point, previous, direction):
    """Release west before 0x299f8:12->14, without reversing across the strip."""
    x, y = point[:2]
    vx, vy = ((a-b)/3 for a, b in zip(point[:2], previous[:2]))
    # 1d163e3a P2 accelerated west until X(54) projected to -45.4.
    # The strip at Y=54 runs from X=-43.34 to -34.40.
    if direction == (DOWN | RIGHT) and vx < -.085 and vy > .1 and x+vx*(54-y)/vy < -39:
        return DOWN
    return direction


def final_arc(point, previous, *, yielding=False, leading=False):
    """Turn P1 north before the last west rim, including while still paced."""
    x, y = point[:2]
    vx, vy = ((a-b)/3 for a, b in zip(point[:2], previous[:2]))
    if not (-157 < x <= -116 and 640 < y < 670 and vx < -.2):
        return None
    # 0x376c4: stay below 33 (-133.91,663.40), then clear 54
    # (-156.79,664.97) into 0x3bb08. In cef0ecea the reverse pad
    # turned P1 south of 54; neutral P2 inherited the same drift.
    slope = vy/-vx
    if x > -134 and y+(x+134)*slope > 660.5:
        return RIGHT
    north = y+(x+156.79)*slope
    # In a close race spend spare northward drift on a wider P1 line.
    # Once promoted, take the inside ahead of the neutral replacement.
    if yielding and -148 < x <= -126 and north >= 671:
        return RIGHT
    if north < (674 if leading else 671) and (x <= -130 or north < 664):
        return DOWN
    return DOWN | RIGHT


def late_bank(course, leg, left, point, previous, *, brake=False):
    """Lead both axes as the slide turns from north to almost due west."""
    x, y = point[:2]
    vx, vy = ((a-b)/3 for a, b in zip(point[:2], previous[:2]))
    # Cut across the kink in flight. At 0x163dc:26/27 aim four units
    # east of centre, leaving four more to the edge. In r19 even holding
    # east from Y=397 left P3 drifting west through Y=444.
    if LAVA_Y[20] <= y < 430 and vy > .1:
        landing_x, landing_y = course[22]
        error = landing_x+4-(x+vx*(landing_y-y)/vy)
        return DOWN | (LEFT if error > 1 else RIGHT if error < -1 else 0)
    speed = math.hypot(vx, vy)
    coast = (x+24*vx, y+24*vy)
    if brake and speed > .36:
        # Reverse along the bend, not along the chord to #23. Use the
        # normal at the projected station to steer back toward centre.
        a, b, _ = lane_segment(course, leg, 24*speed-left)
        length = math.dist(a, b)
        ux, uy = ((v-u)/length for u, v in zip(a, b))
        error = (b[1]-coast[1])*ux - (b[0]-coast[0])*uy
        if abs(error) <= 2.5:
            return steer((0, 0), (-ux-.55*error*uy, -uy+.55*error*ux))
        # Outside the central band, give normal lane recovery priority.
    # Aim 30 ticks along the strip from our projection. Carry the r17
    # 24-tick drift through joins rather than steering at the nearest vertex.
    a, b, ahead = lane_segment(course, leg, 30*speed-left)
    fraction = min(0, ahead)/math.dist(a, b)
    aim = tuple(v+fraction*(v-u) for u, v in zip(a, b))
    return steer(coast, aim)


class Pilot:
    """One per socket; all steering decisions can be replayed from shared rows."""
    def __init__(self, plan, seat):
        self.level, self.seat = plan["level"], seat
        self.guest = plan["guest"]
        self.lead = seat == self.guest
        self.retreat = self.lead and plan["retreat"]
        self.delay = plan.get("launch") if self.level == "Boat01" and not self.lead else None
        self.sprint = plan.get("launch") == "sprint" and self.lead
        self.order = plan.get("launch") == "order"
        self.arc = (self.order or plan.get("launch") == "arc") and seat == 1
        self.trim = self.order or plan.get("launch") in ("trim", "arc")
        self.split = self.trim or plan.get("launch") == "split"
        self.rebound = None
        paced = self.split or plan.get("launch") in ("pace", "sprint")
        self.pace = paced and seat == 1
        self.inset = paced or plan.get("launch") == "inset"
        self.glide = self.inset or plan.get("launch") == "glide"
        self.stagger = self.glide or plan.get("launch") == "stagger"
        if self.stagger:
            # y1g299ux P2 cleared all three jumps on the uphill line. Give
            # the helicopter delay to every other seat, including P1.
            # Trim rolls straight into lip 1 (ej3xevc6: 180 vs 204 on split).
            if self.lead:
                self.delay = None if self.trim else "downhill" if self.split else "uphill"
            else:
                self.delay = "hover"
        self.peak = None
        self.hover = None
        self.course = (SPAWN[self.level][:2], *LANES[self.level], GATE[self.level][:2])
        self.leg = 1
        self.jumps = {}
        self.turn = self.clear = None
        self.previous = None

    def command(self, t, frame):
        i = self.seat-1
        if (t < START+(0 if self.lead or self.delay else 30+6*i) or frame["SCENE"] != ["0"]
                or frame["EGATE"] != ["0"] or int(frame["LIFE"][0]) & (1 << i) or hp(frame)[i] <= 0):
            return 0
        # Preserve both r20 pilots. A single uphill jump only bought 20
        # ticks at the first lip; the landing converted the fall into speed.
        if self.delay in ("uphill", "downhill") and t < START+72:
            return (DOWN if self.delay == "downhill" else UP) | (JUMP if t < START+15 else 0)
        point = pose(frame)[i]
        if self.split and self.seat == 1 and point[1] < -365:
            # P1's helicopter tap misses. Re-launch uphill on the first
            # touchdown, while still slow and well short of the lava lip.
            if (self.rebound is None and START+72 <= t <= START+81 and -383 < point[1] < -380
                    and int(frame["KEYS"][8]) >> 16 == 216 and not int(frame["KEYS"][0]) & JUMP):
                self.rebound = t
            if self.rebound is not None and t-self.rebound < 66:
                return UP | (JUMP if t-self.rebound < 15 else 0)
        if self.delay == "hover" and point[1] < -381 and t < START+165:
            # Take off while slow: Fix I39's jump macro guards helicopter
            # above DSG5 (15). In y1g299ux the followers rose from Z324.22
            # to 328.42 at 66. Require real lift and release before pressing
            # again near that apex. Coast with no pad force through touchdown.
            # s2t9d4i3: even P1's applied press at 74 missed helicopter.
            # Try the I27 Jump read *before* 27->3, in clip 81 with lift
            # and the first press released. Keep the two guest delays exact.
            early = self.glide and self.seat == 1
            if t < START+(30 if early else 36):
                return UP | (JUMP if t < START+15 else 0)
            if early and self.hover is None:
                if t >= START+36:
                    return 0
                if int(frame["KEYS"][8]) >> 16 != 81 or int(frame["KEYS"][0]) != UP:
                    return UP
            elif self.stagger and self.seat == 1 and self.hover is None:
                # In 8b8ufyrx P1 spent the fresh press on 27->3 at 68;
                # P2/P4 already got clip 21. Wait for observed descent on
                # the host, not the apex or a held jump across that edge.
                self.peak = point[2] if self.peak is None else max(self.peak, point[2])
                if self.peak-point[2] < .06:
                    return UP if t < START+48 else 0
            if (self.hover is None and t < START+48 and point[2] > SPAWN[self.level][2]+2
                    and not int(frame["KEYS"][i]) & JUMP):
                self.hover = t
            return JUMP if self.hover and t < self.hover+12 else 0
        previous = self.previous
        self.previous = (t, point)
        gate = GATE[self.level]
        outer, inner = PROFILE[self.level][7:9]
        distance = math.dist(point, gate)
        if self.arc and point[0] <= -116 and previous and previous[0] == t-3:
            # Start before the vacancy: the 72-unit follower reversal
            # and the subsequent lead handoff must not break the turn.
            # Only race a live original P2. During vacancy P2's pose is
            # P1's placeholder; promotion remains in effect after rejoin.
            close = (self.order and not self.lead and not int(frame["LIFE"][0]) & (1 << (self.guest-1))
                     and hp(frame)[self.guest-1] > 0
                     and distance-math.dist(pose(frame)[self.guest-1], gate) < 12)
            turn = final_arc(point, previous[1], yielding=close, leading=self.order and self.lead)
            if turn is not None:
                return turn
        if distance < outer+24:
            # Keep the other seats back. Reverse early in Boat02's thin band;
            # wait beyond d3 for the real If8 opportunity before reapproaching.
            if not self.lead:
                # Retain the r20 approach. Reverse alone didn't keep the
                # others out of the radius; the gap must be made upstream.
                return steer(gate, point) if self.level == "Boat01" or distance < outer+12 else 0
            if self.retreat and not self.turn and distance < outer-min(3, (outer-inner)/3):
                self.turn = t
            if not self.turn and distance < outer+6:
                return steer(point, gate)
        if self.turn:
            if distance > outer+3 and not self.clear:
                self.clear = t
            if not self.clear or t-self.clear < 18:
                return steer(gate, point)
            return steer(point, gate)
        while True:
            a, b = self.course[self.leg-1:self.leg+1]
            length = math.dist(a, b)
            unit = tuple((v-u)/length for u, v in zip(a, b))
            left = sum((v-x)*s for x, v, s in zip(point, b, unit))
            press = -1 < left <= 7
            if self.level == "Boat01" and self.leg in LAVA_Y:
                press = LAVA_Y[self.leg] <= point[1] < b[1]+1
            if self.leg in LIPS[self.level] and press:
                self.jumps.setdefault(self.leg, t)
            if self.leg == len(self.course)-1 or left > 2:
                break
            self.leg += 1
        aim = tuple(v-max(0, left-10)*s for v, s in zip(b, unit))
        fire = self.level == "Boat02" and t % 21 < 9 and any(
            math.dist(point[:2], switch) < 33 for switch in SWITCHES)
        direction = steer(point, aim)
        if self.level == "Boat01" and previous and previous[0] == t-3:
            # 24 ticks of lateral drift. Correct the west line in flight
            # before 0x1d85c:183->6, and the east line before #27/28.
            # In 8b8ufyrx P1 projected to -14.98 at 216, P3 to 15.74 at 417.
            coast = point[0]+8*(point[0]-previous[1][0])
            # Fast flight: correct west drift earlier. At Y=-344
            # P2 projected to -14.08 vs -13.76 on the clean descent.
            fast = self.glide and point[1]-previous[1][1] > 3*.54
            if self.glide and -320 <= point[1] < -300 and int(frame["KEYS"][8+i]) >> 16 != 216:
                # Land straight. P1/P2 turned in clip 81/8 before 216;
                # s2t9d4i3 P3/P4 and y1g299ux P2 only turned after 216.
                direction = DOWN
            elif self.stagger and -345 <= point[1] < -315 and coast < (-13.8 if fast else -14.5):
                direction = DOWN | LEFT
            elif self.stagger and -250 <= point[1] < -205 and coast > 15.5:
                direction = DOWN | RIGHT
            elif self.trim and -250 <= point[1] < -229:
                direction = trim_east(point, previous[1], direction)
            elif -205 <= point[1] < -87:
                direction = (trim_landing(point, previous[1], self.lead)
                             if self.trim and 7 in self.jumps else second_bank(point, previous[1]))
            elif self.inset and -60 <= point[1] < -7 and west_edge(point, previous[1]):
                direction = DOWN | LEFT  # timed axis: east, back onto the strip
            elif self.order and 14 <= point[1] < 43:
                direction = trim_west(point, previous[1], direction)
            elif point[1] >= 313:
                # 28k1jhjf: P1 entered 48 one step after pin despite braking
                # from 72. Build a gap on 0x376c4 after the last lava landing.
                # At the observed P2 EXIT (22.16), +36 would leave 10 spare.
                brake = (self.pace and point[1] >= self.course[24][1]
                         and not int(frame["LIFE"][0]) & (1 << (self.guest-1))
                         and distance-math.dist(pose(frame)[self.guest-1], gate) < 36)
                direction = late_bank(self.course, self.leg, left, point, previous[1], brake=brake)
                if self.sprint and 20 in self.jumps and point[1] >= 464:
                    clip = int(frame["KEYS"][8+i]) >> 16
                    lip = sprint_lip(point, previous[1], clip)
                    if (lip and not int(frame["KEYS"][i]) & JUMP and any(
                            math.dist(q, gate)-distance < 40 for j, q in enumerate(pose(frame)) if j != i)):
                        self.jumps.setdefault(lip, t)
                    if 23 in self.jumps and t-self.jumps[23] < 6:
                        direction = DOWN | LEFT
                    elif 23 in self.jumps and 490 <= point[1] < 545 and clip in (81, 8):
                        # Lead the west turn in the air; the old slide line
                        # still had 0.2 eastward drift near Y=500.
                        direction = DOWN | (RIGHT if coast > -11 else 0)
            if self.split and self.lead and self.seat == self.guest and point[1] >= 240:
                clip = int(frame["KEYS"][8+i]) >> 16
                lip = split_lip(point, previous[1], clip, self.jumps)
                if (lip and not int(frame["KEYS"][i]) & JUMP and any(
                        math.dist(q, gate)-distance < 32 for j, q in enumerate(pose(frame)) if j != i)):
                    self.jumps.setdefault(lip, t)
                if 16 in self.jumps and point[1] < 313:
                    # Aim through the centre, then shed eastward drift
                    # before landing. The next turn back west starts at 313.
                    target = min(10, 3+.24*(point[1]+16-280))
                    direction = DOWN | (RIGHT if coast > target+1 else LEFT if coast < target-1 else 0)
                elif 30 in self.jumps and -135 < point[0] < -105:
                    # The next join turns north. Lead the 32/33 section
                    # rather than coasting west off 32->54 at landing speed.
                    north = point[1]+8*(point[1]-previous[1][1])
                    if north < 659-.55*(coast+139):
                        direction = DOWN
        jump = any(0 <= t-press < 15 for press in self.jumps.values())
        return direction | (JUMP if jump else 0) | (FIRE if fire else 0)


async def stream(peer, folder, work, plan):
    pilot = Pilot(plan, peer.slot)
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
        frame, level, first = {}, None, None
        wiped = False
        while True:
            try:
                raw = await peer._line() if frame else await asyncio.wait_for(peer._line(), .2)
            except asyncio.TimeoutError:
                await send()  # loading heartbeat; no playable source
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            if kind == "LEVEL":
                level, first = fields[0], int(number)
            if kind not in SHARED:
                continue
            frame[kind] = fields
            if kind != "WORLD":
                continue
            t = int(number)
            if peer.slot == 1 and t == first:
                # The atomic driver row distinguishes body owners from input leases.
                shutil.copyfile(work/"drivers.txt", folder/f"drivers-{t}.txt")
            # A same-map restart need not emit LEVEL. Let the native wipe
            # finish, then stop on the first new life; never drive a retry.
            if level == plan["level"] and frame["LIFE"][0] == "15":
                wiped = True
            elif wiped and peer.slot == 1:
                (work/"stop").touch()
            if t % 3 == 0 and t < plan["ticks"]:
                await send(t, pilot.command(t, frame) if not wiped and level == plan["level"] else 0)
            if peer.slot == 1 and level == TARGET[plan["level"]] and t == first+ARRIVAL-1:
                (work/"stop").touch()  # end capture after a live, neutral destination window
            frame = {}


async def session(work, folder, plan):
    args = host.parse_args(["--level", plan["level"], "--players", "4", "--capacity", "4",
                            "--bind", "127.0.0.1", "--port", "0", "--frames", str(plan["ticks"]),
                            "--pause-budget", "0", "--campaign", str(folder/"campaign.json"),
                            "--trace-dir", str(folder), "--record-world"])
    initial = folder/"initial"
    initial.mkdir()

    def ready(port):
        for name in ("campaign.json", "campaign.json.recovery"):
            shutil.copyfile(folder/name, initial/name)
        args.port = port

    args.on_ready = ready
    change = host.next_map

    def departure(box, *params):
        preserve(box, folder)  # supervisor consumes the transition and transfer
        return change(box, *params)

    closed = asyncio.Event()
    peers, tasks = [], []
    with host.campaign_writer(args.campaign), patch.object(host, "next_map", departure):
        server = asyncio.create_task(host.session(work, args, closed))
        try:
            while not args.port:
                if server.done():
                    await server
                    raise RuntimeError("Host stopped before listen")
                await asyncio.sleep(.02)
            for seat in SEATS:
                peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
                peers.append(peer)
                require(peer.slot == seat and peer.token, "Unexpected seat or missing claim")
            tasks = [asyncio.create_task(stream(p, folder, work, plan)) for p in peers]
            await asyncio.gather(server, *tasks)
        finally:
            closed.set()
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)
            await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)
            await server


def socket_proof(folder, seat, frames, plan, end, entry, polls, received, commits, *,
                 death=None, survivor=False):
    """Match the whole wire stream, including idle peers and the second LEVEL."""
    log = rows(folder/f"p{seat}.log", socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    i = seat-1
    owners = frames[1]["OWNERS"]
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=owners)
    levels = {1: ["1", plan["level"]], end+1: [str(end+1), TARGET[plan["level"]], *map(str, entry)]}
    pilot, sent = Pilot(plan, seat), {}
    last = source_samples = destination_samples = 0
    for t, f in frames.items():
        row = next(log)
        while row[0] not in ("LIFE", "WORLD"):
            kind, *fields = row
            if kind == "INPUTT":
                seq, key, src, *axis = map(int, fields)
                require(seq == len(sent)+1 and not (key or src or axis), "Invalid loading heartbeat")
                sent[seq] = (0, 0)
            elif kind == "LEVEL":
                require(fields == levels.pop(t, None), f"P{seat} wrong LEVEL at {t}")
            elif kind != "NAME":
                require(t == 1 and fields == hello.pop(kind, None), f"P{seat} wrong {kind}")
            row = next(log)
        raw = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(not hello and t not in levels and row == life_for_slot(raw, seat).decode().split(),
                f"P{seat} missing roster, LEVEL or LIFE at {t}")
        gen, seq = map(int, f["SAMPLES"][2*i:2*i+2])
        key = int(f["KEYS"][i])
        if death and death <= t <= end:
            require(not (gen or seq or key), f"P{seat} applied input while dead at {t}")
            if t in (death, end):
                # The death step may still use the pre-life poll. By EXIT
                # the body must have a bound neutral poll, never a wire ACK.
                n, lease, mask = polls[t, seat]
                src, sent_key, _ = received[n]
                commit, owner, applied_key = commits[seat, n]
                require(n >= last and lease == owner == int(owners[i]) and
                        0 < src <= commit < t <= src+45 and sent.get(n) == (src, mask)
                        and (t == death or (src >= death and mask == 0))
                        and mask == sent_key == applied_key, f"P{seat} unbound terminal poll")
        if seq:
            commit, lease, mask = commits.get((seat, seq), (0, 0, 0))
            src = received.get(seq, (0,))[0]
            require(gen == lease == int(owners[i]) and seq >= last and sent.get(seq) == (src, key)
                    and key == mask and (1 if t <= end else end+1) <= src <= commit < t <= src+45
                    and polls.get((t, seat)) == (seq, gen, key), f"P{seat} unbound input at {t}")
            last = seq
            source_samples += t <= end
            destination_samples += t > end
        else:
            require(not key and not gen, f"P{seat} unsampled keys at {t}")
        for kind in ("CREDIT", "FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                     "ACTIVE", "SAMPLE", "STATE", "WORLD"):
            if kind in ("FLAGS", "CELLS") and kind not in f:
                continue
            values = ["15"] if kind == "ACTIVE" else [str(seq)] if kind == "SAMPLE" else f[kind]
            require(next(log) == [kind, str(t), *values], f"P{seat} divergent {kind} at {t}")
        if t % 3 == 0 and t < plan["ticks"]:
            mask = pilot.command(t, f) if t <= end else 0
            n = len(sent)+1
            require(next(log) == ["INPUTT", str(n), str(mask), str(t), str(AXIS)],
                    f"P{seat} wrong timed command at {t}")
            sent[n] = (t, mask)
    # stream() may time out between the last WORLD and socket close. Only
    # sequenced, rejected, zero-source heartbeats on the final clock qualify.
    tail = 0
    local = {}
    for row in log:
        n = len(sent)+1
        require(row == ["INPUTT", str(n), "0", "0"], f"P{seat} invalid shutdown heartbeat")
        # A final local drain can race relay closure. Only after proven
        # STALE shutdown, at EOF, and subject to the four-way check below.
        if survivor and tail and n not in received and (seat, n) not in commits:
            require(next(log, None) is None, f"P{seat} extra local shutdown input")
            local["local_only"] = n
            break
        require(received.get(n) == (0, 0, len(frames))
                and commits.get((seat, n)) == (len(frames), 0, 0), f"P{seat} invalid shutdown heartbeat")
        sent[n] = (0, 0)
        tail += 1
    require(not levels and sent.get(1) == (0, 0)
            and source_samples >= (death-1 if death else end)*.8 and destination_samples >= 12,
            f"P{seat} incomplete input timeline")
    require(sent == {n: pair[:2] for n, pair in received.items()}, f"P{seat} relay timeline mismatch")
    return dict(samples=source_samples, arrival_samples=destination_samples, shutdown=tail,
                leg=pilot.leg, jumps=pilot.jumps, turn=pilot.turn, clear=pilot.clear, **local)


def boat_change(path, end):
    """The level marker precedes a baseline, then one engine row per WORLD."""
    log = iter(rows(path))
    require(next((r for r in log if r[0] == "#"), None) == ["#", "level", "Boat01"],
            "Missing Boat01 engine baseline")
    for t in range(end+1):
        row = next(log)
        if not t:
            base = int(row[0])
        mode = "mode=6" if t == end else "mode=9"
        require(int(row[0]) == base+t and row[2:4] == [mode, "lvl=Boat01"],
                f"Wrong Boat01 engine mode or clock at {t}")
    require(next(log, None) is None, "Trailing engine rows after Boat01 EXIT")


def casualties(life, frames, end, *, changing=False):
    """Narrow Boat01 profile: uninterrupted I22 deaths, no revival before exit."""
    deaths = {}
    for r in life:
        require(r[0] in ("LIFE", "DEATH", "DEATH_VIEW", "HOST_VIEW"), "Unexpected Boat01 life event")
        if r[0] == "DEATH":
            _, stamp, bit = r
            seat = int(bit).bit_length()
            tick = int(stamp)+1  # death is marked on the preceding simulation step
            require(seat in SEATS and int(bit) == 1 << (seat-1) and seat not in deaths
                    and START+I22_TICKS < tick < end, "Invalid native death")
            deaths[seat] = tick
    require(0 < len(deaths) < 4, "Expected a partial-party death")
    expected = []
    for t in range(1, end+1):
        f = frames[t]
        dead = sum(1 << (s-1) for s, tick in deaths.items() if t >= tick)
        timers = [max(0, 10-(t-deaths[s])//60) if dead & (1 << (s-1)) else 0 for s in SEATS]
        require(list(map(int, f["LIFE"])) == [dead, *timers], f"Wrong LIFE or cooldown at {t}")
        # ChangeMap leaves Playing during traversal, before oso_life_tick.
        # WORLD and the socket LIFE projection still include that step.
        if (t % 60 == 0 and not (changing and t == end)) or t in deaths.values():
            remaining = min((timers[s-1] for s in deaths if deaths[s] <= t), default=0)
            expected.append(["LIFE", str(t), str(dead), str(remaining), "0", "0", str(int(bool(dead)))])
        # I22 takes five HP, holds position, then life zeros the body. The
        # dead mask alone is not evidence for the positive recovery value.
        values = hp(f)
        for s in SEATS:
            death = deaths.get(s)
            hit = death and t >= death-I22_TICKS
            health = 0 if death and t >= death else 7 if hit else 12
            require(values[s-1] == health and values[s+3] == 30, f"Wrong P{s} source HP at {t}")
            if hit:
                require(pose(f)[s-1] == pose(frames[t-1])[s-1], f"P{s} moved during death at {t}")
    require([r for r in life if r[0] == "LIFE"] == expected, "Native LIFE mismatch")
    views = [r for r in life if r[0] == "DEATH_VIEW"]
    require(all(int(r[2]) in deaths for r in views), "Unexpected death view")
    for s, death in deaths.items():
        require([r for r in views if int(r[2]) == s] == [
            ["DEATH_VIEW", str(t), str(s), "22", value] for t in range(death-I22_TICKS, death+1)
            for value in (("0", "5", "127") if t < death else ("0", "5"))], f"Wrong P{s} death view")
    return deaths


def recovery(raw, frames, end, deaths):
    """Bind the saved OHP1 rows to the last positive body HP and all arrival frames."""
    _, block = health_handoff.decode(raw, "Boat02", end)
    owners = tuple(map(int, frames[1]["OWNERS"]))
    restored = tuple(hp(frames[deaths.get(s, end+1)-1])[s-1] for s in SEATS)
    require(block.presence == block.continuation == 15 and
            block.rows == tuple((owner, h, 30, 110, 12) for owner, h in zip(owners, restored)),
            "Wrong survivor OHP1 owners, masks or recovery health")
    require(all(hp(frames[t]) == restored+(30,)*4 for t in range(end+1, len(frames)+1)),
            "Wrong survivor arrival HP")
    return dict(epoch=block.epoch, presence=block.presence, continuation=block.continuation,
                fixed=block.fixed, rows=block.rows, arrival_hp=restored)


def visit(path, level, start, end, report=None, *, survivor_frames=None):
    raw = path.read_bytes()
    item, = parse_trace(raw)
    require(raw.endswith(b"\n") and raw.splitlines()[0].split() == [b"VISIT", b"1", level.encode()]
            and item["level"] == level and not item["placements"], f"Wrong {level} visit or placement")
    boundary = item["boundary"]
    if report is not None:
        report["boundary"] = boundary
    if boundary and boundary["event"] == "WIPE":
        raise ValueError(f"{level} WIPE at {boundary['tick']}")
    tick = start-1
    for row in rows(path.with_suffix(".interaction.log")):
        if row[0] == "LEVEL":
            tick += 1
            require(row[1:] == [str(tick), str(tick-start+1), level], f"Wrong {level} clock at {tick}")
    require(tick == end and all(1 <= n <= end-start+1 for _, n, _ in item["rows"]),
            f"Incomplete {level} clock")
    life = list(rows(path.with_suffix(".life.log")))
    if survivor_frames is not None:
        require(boundary and boundary["event"] == "EXIT" and boundary["tick"] == end
                and boundary["target"].lower() == "boat02", "Missing Boat01 change boundary")
        boat_change(path.parent/"game.log", end)
        report["deaths"] = casualties(life, survivor_frames, end, changing=True)
        p1 = report["deaths"].get(1)
        require([n for _, n, key in item["rows"] if key[1:] == (1, 0, 0, 0, 15, 22)]
                == ([p1-I22_TICKS] if p1 else []), "Wrong fixed hero death edge")
    else:
        require(life and not any(r[0] in ("DEATH", "WIPE", "UNOWNED") or
                                 r[0] == "LIFE" and int(r[2]) for r in life), f"Interrupted {level} life")
    return item


def controller(level, owner, retreat, end, ops, edges):
    """Consume the exact watched instruction stream. If4/If8 are not wire moduli."""
    _, _, uid, family, model, _, _, _, _, selected, _, _ = PROFILE[level]
    pos, expected, pins, releases, fades = 0, [], [], [], []

    def at(name, rule=1):
        return pos < len(ops) and ops[pos][1:3] == (rule, name)

    def take(name, value=-1, rule=1):
        nonlocal pos
        require(at(name, rule) and ops[pos][0] == t and
                (ops[pos][3] in (0, 1) if value is None else ops[pos][3] == value),
                f"Expected ECO r{rule} {name} at {t}")
        pos += 1
        return ops[pos-1][3]

    def edge(before, after, rule=1):
        take("eProc_ChangeMyComport", rule=rule)
        expected.append((t, uid, family, model, 0, before, after))

    while at("eMetaAction_FrozenWait"):
        t = ops[pos][0]
        take("eMetaAction_FrozenWait")
    require(pos and pos < len(ops), "Missing ECO I1 wait or initialization")
    t = ops[pos][0]
    take("eProc_SetBrainComputeFrequency")
    edge(1, 3)
    owned = finished = False
    while pos < len(ops):
        t = ops[pos][0]
        take("eFunc_DistanceToPerso")
        if not owned:
            if not take("eCond_Lesser", None):
                continue
            take("eProc_SetBrainComputeFrequency")
            take("eProc_TransparentDisplay")
            take("eCond_IsCustomBitSet", 0)
            edge(3, 2)
            take(OWNER, owner)
            pins.append(t)
            owned = True
            continue
        # ChangeMyComport restarts the rule loop immediately. At frequency
        # one, even a skipped If4 still computes d6 and applies the fade.
        require(t == (pins[-1] if not fades or fades[-1] < pins[-1] else fades[-1]+1),
                "Missing or duplicate radial sample")
        fades.append(t)
        take("eProc_SetTransparency")
        if at("eCond_Lesser") and take("eCond_Lesser", None):
            edge(2, 4)
            # The procedure is logged before evaluating its HP argument.
            take("eProc_SetHitPointsInit")
            take("eFunc_GetHitPoints")
            for r in range(1, selected+1):
                take("eCond_Equal", int(r == selected), r)
            take("eProc_ChangeMap", rule=selected)
            take(EXIT, owner, selected)
            require(pos == len(ops) and t == end, "Repeated or mistimed ECO dispatch")
            finished = True
        elif at("eCond_Greater", 2) and take("eCond_Greater", None, 2):
            take("eProc_SetTransparency", rule=2)
            take("eProc_TransparentDisplay", rule=2)
            take("eProc_SetBrainComputeFrequency", rule=2)
            edge(2, 3, 2)
            take(RETREAT, owner, 2)
            releases.append(t)
            owned = False
    require(edges == expected, "Missing or mismatched native ECO edges")
    require(finished and len(pins) == 1+int(retreat) and len(releases) == int(retreat)
            and pins[-1] < end and (not retreat or pins[0] < releases[0] < pins[1]),
            "Missing pin, requested retreat/reentry or guarded ECO exit")
    proof = dict(owner=owner, pins=pins, retreats=releases, radial_steps=len(fades),
                 selector=selected, literal=retail.ROUTES[selected][1], exit=end)
    if owner != 1:
        proof["guest"] = owner
    return proof


def p1_selection(frames, ops, pin, guest):
    """Recheck the native nearest-body choice and every pre-step comparison."""
    outer, inner = PROFILE["Boat01"][7:9]
    gate = GATE["Boat01"]
    pinned = False
    comparisons = 0
    for t, _, node, value in ops:
        if node == OWNER:
            pinned = True
        if node not in ("eCond_Lesser", "eCond_Greater"):
            continue
        distances = [math.dist(q, gate) for q in pose(frames[t-1])]
        if not pinned:
            expected = min(distances) < outer
            if value:
                # oso_fade_choose scans P1 first and replaces only on '<'.
                require(t == pin and inner <= distances[0] == min(distances)
                        and distances[guest-1] > outer, "Wrong P1 selection or competing lead")
        else:
            expected = distances[0] < inner if node == "eCond_Lesser" else distances[0] > outer
        require(value == expected, f"P1 ECO comparison mismatch at {t}")
        comparisons += 1
    return dict(comparisons=comparisons,
                before_pin=[math.dist(q, gate) for q in pose(frames[pin-1])])


def survivor_selection(frames, ops, proof, deaths):
    """Audit the guest chosen by the game, independently of the intended pilot."""
    live = [s for s in SEATS if s not in deaths]
    require(proof["owner"] != 1 and proof["owner"] in live and max(deaths.values()) < ops[0][0],
            "Expected surviving guest throughout ECO")
    return guest_selection(frames, ops, proof, live)


def guest_selection(frames, ops, proof, live):
    """Reconstruct Boat01's nearest seat, then follow that body through I2."""
    pin, end, owner = proof["pins"][0], proof["exit"], proof["owner"]
    outer, inner = PROFILE["Boat01"][7:9]
    # Derive cadence from the actual I1 wake and If4/If8 phases. Reject
    # missing negative comparisons as well as inserted positive ones.
    wake = [t for t, _, node, _ in ops if node == "eMetaAction_FrozenWait"]
    less = [t for t, _, node, _ in ops if node == "eCond_Lesser"]
    greater = [t for t, _, node, _ in ops if node == "eCond_Greater"]
    require(wake == list(range(less[0]-19, less[0]+1)) and ops[len(wake)][0] == less[0] and
            less == list(range(less[0], pin+1, 4))+list(reversed(range(end, pin-1, -4))) and
            greater and pin <= greater[0] < pin+8 and greater == list(range(greater[0], end, 8)),
            "Incomplete ECO comparison schedule")

    def distances(t):
        return [math.dist(q, GATE["Boat01"]) for q in pose(frames[t-1])]

    before, last = distances(pin), distances(end)
    pinned = False
    for t, _, node, value in ops:
        if node == OWNER:
            pinned = True
        if node not in ("eCond_Lesser", "eCond_Greater"):
            continue
        ds = distances(t)
        if not pinned:
            nearest = min(live, key=lambda s: ds[s-1])  # ties keep lower seat
            expected = ds[nearest-1] < outer
            if value:
                require(t == pin and nearest == owner and ds[owner-1] >= inner,
                        "Wrong surviving guest selection")
        else:
            expected = ds[owner-1] < inner if node == "eCond_Lesser" else ds[owner-1] > outer
        require(value == expected, f"Survivor ECO comparison mismatch at {t}")
    return dict(comparisons=len(less)+len(greater), live=live, before_pin=before, before_exit=last,
                tied=[s for s in live if before[s-1] == before[owner-1]],
                competing_at_exit=[s for s in live if s != owner and last[s-1] < outer])


def native(path, plan, end, report, *, p1_frames=None, survivor_frames=None, guest_frames=None):
    level = plan["level"]
    uid = PROFILE[level][2]
    ops = []
    calls = report["calls"] = []
    counts = report["ai"] = Counter()
    for name, stamp, actor, rule, node, value in rows(path.with_suffix(".trace.ai")):
        t, actor, r, v = map(int, (stamp, actor, rule, value))
        if node.startswith(("ECO_", "eProc_ChangeMap")) or node == "eProc_SetHitPointsInit":
            calls.append((t, actor, r, node, v))
        require(name == level and actor == uid and 1 <= t <= end and (not ops or t >= ops[-1][0]),
                "Foreign request, actor or stale ECO clock")
        ops.append((t, r, node, v))
        counts[node] += 1
    report["stage"] = ("exit_observed" if counts[EXIT] else "retreat_observed" if counts[RETREAT]
                       else "owner_observed" if counts[OWNER] else "no_owner")
    item = visit(path, level, 1, end, report, survivor_frames=survivor_frames)
    edges = report["edges"] = [(n, *key[1:]) for _, n, key in item["rows"] if key[1] == uid]
    owner = 1 if p1_frames is not None else plan["guest"]
    if survivor_frames is not None:
        owner, = [v for _, _, node, v in ops if node == OWNER]
        require(owner in (2, 3, 4), "Expected a native guest pin")
    proof = report["eco"] = controller(level, owner, plan["retreat"], end, ops, edges)
    if p1_frames is not None:
        report["selection"] = p1_selection(p1_frames, ops, proof["pins"][0], plan["guest"])
    if survivor_frames is not None:
        report["selection"] = survivor_selection(survivor_frames, ops, proof, report["deaths"])
    if guest_frames is not None:
        # controller consumed both native seat instructions against the
        # manifest. Independently check the winning body and every If4/If8.
        report["selection"] = guest_selection(guest_frames, ops, proof, list(SEATS))
    boundary = item["boundary"]
    require(boundary and boundary["event"] == "EXIT" and boundary["tick"] == end
            and not boundary["group"] and boundary["target"].lower() == proof["literal"],
            "Missing matching natural EXIT")
    return proof


def separation(positions, proof):
    """Strict Boat01 clearance over the entire pin/dispatch window, including pre-steps."""
    gate, outer = GATE["Boat01"], PROFILE["Boat01"][7]
    pin, end = proof["pins"][0], proof["exit"]
    first, margins = {}, {}
    for seat in SEATS:
        if seat == proof["owner"]:
            continue
        gaps = {t: math.dist(positions[t][seat-1], gate)-outer for t in range(pin-1, end+1)}
        first[seat] = next((t for t, gap in gaps.items() if gap <= 0), None)
        margins[seat] = min(gaps.values())
    return dict(isolated=all(gap > 0 for gap in margins.values()), first_competing=first,
                min_clearance=margins)


def motion(path, frames, level, proof, peer, received, *, deaths=None, polls=None, changing=False,
           guest_report=None):
    """Tie steering to actual clone steps and both sides of each measured crossing."""
    owner, end = proof["owner"], proof["exit"]
    i = owner-1
    positions = {t: pose(frames[t]) for t in range(1, end+1)}
    gate = GATE[level]
    outer, inner = PROFILE[level][7:9]
    leases, steps, axes, inert = {}, set(), set(), []
    deaths = deaths or {}
    for channel, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        for r in rows(path.with_suffix(f".{channel}.log")):
            if r[0] != tag:
                continue
            t, seat, lease = map(int, r[1:4])
            if t < START:
                continue
            require(t <= end and r[4] == level and seat in SEATS and 0 < lease < 2**64
                    and leases.setdefault(seat, lease) == lease, f"Wrong P{seat} actor lease at {t}")
            j = seat-1
            key = int(frames[t]["KEYS"][j])
            if seat in deaths:
                if t > deaths[seat]:
                    # In ChangeLevel, oso_life_stopped no longer filters a
                    # clone visited after #23. Only a frozen, neutral row.
                    require(changing and t == end and tag == "MOVE1" and key == polls[t, seat][2] == 0
                            and r[9:11] == ["0", "0"] and tuple(map(float, r[11:])) ==
                            positions[t-1][j] == positions[t][j], f"Post-death P{seat} motion at {t}")
                    inert.append(seat)
                if t == deaths[seat]:
                    key = polls[t, seat][2]  # terminal poll bound by socket_proof
            if tag == "MOVE1":
                require(seat != 1 and (t, seat) not in steps and int(r[5]) == int(r[7]) == key
                        and not key & ~int(r[6]) and math.dist(tuple(map(float, r[11:])),
                                                            positions[t-1][j]) < .02,
                        f"Unmatched P{seat} movement at {t}")
                steps.add((t, seat))
            elif int(r[5]) & 15:
                exact = deaths or guest_report is not None or owner == 1 or seat == owner
                samples = (t,) if exact else (t-1, t, t+1)
                require(int(r[8]) == AXIS and math.dist(tuple(map(float, r[9:])), (0, 1)) < .001
                        and int(r[7]) and any(r[6:8] == frames[u]["SAMPLES"][2*j:2*j+2]
                        and int(r[5]) == int(frames[u]["KEYS"][j])
                        for u in samples if u <= end), f"Unbound P{seat} heading at {t}")
                axes.add((t, seat))
    require(len(set(leases.values())) == 4, "Missing or aliased actor leases")
    driven = {}
    for seat in SEATS:
        j = seat-1
        driven[seat] = []
        require(math.dist(positions[1][j], SPAWN[level]) < 3, f"Wrong P{seat} spawn")
        for t in range(2, end+1):
            step = math.dist(positions[t-1][j], positions[t][j])
            require(step <= 4 and (t < START or seat == 1 or t > deaths.get(seat, end) or (t, seat) in steps),
                    f"P{seat} discontinuity at {t}")
            if step > .01 and (t, seat) in axes and int(frames[t]["KEYS"][j]) & 15:
                driven[seat].append(t)
        require(len(driven[seat]) >= 30, f"No sustained P{seat} input travel")
    distances = {t: math.dist(p[i], gate) for t, p in positions.items()}
    for t in range(proof["pins"][0], end+1):
        require(all(all(map(int, frames[t]["SAMPLES"][2*s-2:2*s])) for s in SEATS if s not in deaths),
                f"Lost timed driver during ECO at {t}")
        if deaths or guest_report is not None:
            require((t, owner) in axes and t in driven[owner], f"Missing guest steering during ECO at {t}")

    def driven_out(t):
        seq = int(frames[t]["SAMPLES"][2*i+1])
        src, key, _ = received[seq]
        return (peer["turn"] <= src < peer["clear"]+18 and key == steer(gate, positions[src][i])
                and distances[t] > distances[t-1]+.01)

    for pin in proof["pins"]:
        require(pin > START, "Premature ECO pin")
        if owner == 1 or deaths:
            # Separate transfer audits checked pre-step arbitration, including ties.
            require(inner <= distances[pin-1] < outer, f"Wrong P{owner} outer crossing")
        else:
            require(any(inner <= distances[t] < outer and all(
                math.dist(q, gate) > outer for j, q in enumerate(positions[t]) if j != i)
                for t in (pin-1, pin)), "Guest not isolated inside outer radius")
        require(any(pin-12 <= t <= pin and distances[t] < distances[t-1]-.01
                    for t in driven[owner]), f"No P{owner} steering into ECO")
    if proof["retreats"]:
        release, = proof["retreats"]
        require(peer["turn"] and peer["clear"] and proof["pins"][0] <= peer["turn"]+6
                and peer["turn"] < release < proof["pins"][1] and peer["clear"] < proof["pins"][1]
                and max(distances[release-1], distances[release]) > outer and any(
                    peer["turn"] < t <= release and driven_out(t) for t in driven[owner]),
                "No input-driven outward crossing")
    require(min(distances[end-1], distances[end]) < inner
            and any(proof["pins"][-1] <= t <= end and distances[t] < distances[t-1]-.01
                    for t in driven[owner]), "Wrong inner crossing")
    result = dict(leases=leases, driven={s: len(v) for s, v in driven.items()},
                  exit_distance=distances[end], exit_distances=[math.dist(q, gate) for q in positions[end]])
    if inert:
        result["inert_exit_rows"] = inert
    if guest_report is not None:
        # Retain the fully checked transfer even if isolation fails. Neither
        # this stage nor the diagnostic flag grants a successful audit.
        guest_report.update(stage="guest_transferred", guest_transfer_verified=True, motion=result,
                            isolation=separation(positions, proof))
    if owner != 1 and not deaths:
        require(all(math.dist(q, gate) > outer for j, q in enumerate(positions[end]) if j != i),
                "Competing seat at guest exit")
        if guest_report is not None:
            require(guest_report["isolation"]["isolated"], "Competing seat during guest fade")
    return result


def save(folder, level, end, frames):
    target, final = TARGET[level], folder/"final"
    initial, game = committed(folder/"initial"), committed(folder)
    require(initial.level == level and initial.visited == (level,) and initial.revision == 1
            and initial.previous is None and initial.entry is None, "Not a fresh campaign")
    tick, *entry = map(int, (folder/"transition-entry.txt").read_text().split())
    require(tick == end and len(entry) == 3 and entry[:2] == [0, 0] and game.entry == tuple(entry)
            and game.revision == 2 and game.campaign_id == initial.campaign_id
            and game.previous == level and game.level == target and game.visited == (level, target),
            "Wrong Boat entry or campaign revision")
    require((folder/"transition.txt").read_text().lower().split() == [str(end), target.lower()]
            and (folder/"exit-proof.txt").read_text().lower().split()
            == [str(end), level.lower(), target.lower(), "0"], "Missing natural transition proof")
    path = folder/"campaign.json"
    info = host.recovery_report(path, game)
    require(info["campaign"] == "campaign" and info.get("entry") == "primary"
            and not info["pending_ledger"] and not info["completed"], "Not a primary campaign save")
    raw = transfer(folder, game, end)
    require(raw == (folder/"checkpoint-state.exit").read_bytes()
            == (final/"checkpoint-state.entry").read_bytes(), "World transfer mismatch")
    lines = (final/"entry-update.log").read_text().splitlines()
    applied(lines, target.lower(), raw)
    for k, line in zip(("FLAGS", "CELLS"), lines[4:]):
        values = line.split()[2:]
        require(frames[end if k in frames[end] else end-1][k] == values == frames[end+1][k],
                f"{k} changed across World handoff")
    receipts = [r for r in rows(final/"checkpoint.log")
                if r[0] in ("ENTRY", "REJECT", "RESTORE", "REVISIT", "PREVIEW")]
    require(receipts == [["ENTRY", target, "PLAYER"]], "Missing unique native PLAYER entry")
    outgoing = folder/"collectibles.exit"
    ledger = outgoing.read_bytes() if outgoing.exists() else None
    require(checkpoints.read_ledger(path, game.campaign_id, level) == ledger and
            (ledger is None or checkpoints.ledger_items(ledger, level, end)), "Lost source ledger")
    return dict(target=target, revision=game.revision, entry=entry,
                entry_sha256=hashlib.sha256(raw).hexdigest())


def manifest(level, guest, retreat, ticks, digest, launch=None):
    require(level in TARGET and type(guest) is int and guest in (2, 3, 4) and type(retreat) is bool
            and type(ticks) is int and 180 <= ticks <= 18000 and re.fullmatch("[0-9a-f]{64}", digest),
            "Invalid Boat diagnostic options")
    plan = dict(mode="direct", level=level, base=0, players=4, guest=guest, retreat=retreat,
                ticks=ticks, host=digest, sna=retail.IMAGES[level][0], axis=AXIS, watch=str(PROFILE[level][2]))
    if launch is not None:
        direct = launch in ("sprint", "split", "trim", "arc", "order") and guest == 2 and not retreat
        old = launch in ("uphill", "hover", "stagger", "glide", "inset", "pace")
        require(level == "Boat01" and (old or direct),
                "Unknown slide launch")
        plan["launch"] = launch
    return plan


def inspect(folder, *, p1=False, survivor=False):
    folder = Path(folder)
    report = dict(diagnostic=True, passed=False, stage="incomplete", errors=[])
    if p1:
        report.update(audit="p1_transfer", p1_verified=False)
    if survivor:
        report.update(audit="survivor_transfer", survivor_verified=False)
    try:
        require(not (p1 and survivor), "Choose one transfer audit")
        plan = json.loads((folder/"route.json").read_bytes())
        level, guest = plan["level"], plan["guest"]
        require((folder/MARKER).is_file() and plan == manifest(level, guest, plan["retreat"],
                plan["ticks"], plan["host"], plan.get("launch")), "Invalid direct-start manifest")
        if p1:
            require(level == "Boat01" and not plan["retreat"], "P1 audit requires a direct Boat01 descent")
        if survivor:
            require(level == "Boat01" and not plan["retreat"], "Survivor audit requires a direct Boat01 descent")
        target = TARGET[level]
        paths = sorted(folder.glob("*.trace"))
        frames = host_frames(folder)
        ticks = len(frames)
        report.update(level=level, guest=guest, retreat=plan["retreat"], visits=len(paths), ticks=ticks,
                      gate=PROFILE[level][2], target=target,
                      life=changes((t, f["LIFE"][0]) for t, f in frames.items()),
                      health=changes((t, hp(f)[:4]) for t, f in frames.items()),
                      owners=changes((t, f["OWNERS"]) for t, f in frames.items()))
        transition = folder/"transition.txt"
        end = int(transition.read_text().split()[0]) if transition.exists() else ticks
        require(1 <= end <= ticks, "Wrong departure tick")
        # Limit only the route summary. The proof still requires the entire
        # uninterrupted source clock, even when the host restarted in place.
        last = report["route_end"] = next((t for t in range(1, end+1)
                                          if frames[t]["LIFE"][0] == "15"), end)
        players = report["players"] = {}
        for seat in SEATS:
            i = seat-1
            pilot = Pilot(plan, seat)
            for t in range(3, min(ticks, last+1), 3):
                pilot.command(t, frames[t])
            track = {t: pose(frames[t])[i] for t in range(1, last+1)}
            death = next((t for t in track if int(frames[t]["LIFE"][0]) & (1 << i)), None)
            damage = next((t for t in range(2, last+1) if hp(frames[t])[i] < hp(frames[t-1])[i]), None)
            presses = changes((t, int(frames[t]["KEYS"][i]) & JUMP) for t in track)
            players[seat] = dict(first=track[1], last=track[last], leg=pilot.leg, jumps=pilot.jumps,
                                 aim=pilot.course[pilot.leg], turn=pilot.turn, clear=pilot.clear,
                                 applied_jumps=[(t, track[t]) for t, key in presses if key],
                                 damage=(damage, track[damage]) if damage else None,
                                 death=(death, track[death]) if death else None,
                                 directional=sum(bool(int(frames[t]["KEYS"][i]) & 15) for t in track),
                                 closest=min((math.dist(p, GATE[level]), t, p) for t, p in track.items()))
        require(paths, "Missing native trace")
        direct_guest = level == "Boat01" and not (p1 or survivor or plan["retreat"])
        proof = native(paths[0], plan, end, report, p1_frames=frames if p1 else None,
                       survivor_frames=frames if survivor else None, guest_frames=frames if direct_guest else None)
        deaths = report.get("deaths", {})
        require(len(paths) == 2 and ARRIVAL <= ticks-end and ticks <= plan["ticks"]
                and not (folder/"failure.txt").exists()
                and not (folder/"final/transition.txt").exists() and not any(
                    (d/name).exists() for d in (folder, folder/"final") for name in
                    ("wipe.txt", "restore.txt", "restore-result.txt", "restore-previous.txt",
                     "checkpoint-state.previous", "campaign-rules-error.txt", "collectibles.entry")),
                "Host failure, restore, extra visit or short arrival")
        destination = visit(paths[1], target, end+1, ticks)
        require(not destination["boundary"], "Interrupted destination")
        for name, stamp, actor, rule, node, value in rows(paths[1].with_suffix(".trace.ai")):
            require(name == target and 1 <= int(stamp) <= ticks-end and actor == plan["watch"]
                    and not node.startswith(("ECO_", "eProc_ChangeMap")), "Foreign destination request")
        owners = frames[1]["OWNERS"]
        require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0, "Invalid driver identities")
        for t in (1, end+1):
            require((folder/f"drivers-{t}.txt").read_text().split() == ["15", *owners, *owners],
                    f"Wrong driver bindings at {t}")
        for t, f in frames.items():
            health = hp(f)
            require(f["OWNERS"] == owners and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                    and ((survivor and t <= end) or
                         (f["LIFE"] == ["0"]*5 and all(0 < health[i] <= health[i+4] for i in range(4))))
                    and f["SCENE"] == f["EGATE"] == ["0"] and f["WORLD"][3] == "0"
                    and (t <= end or not any(map(int, f["KEYS"][:4]))), f"Interrupted party at {t}")
        if survivor:
            report["recovery"] = recovery((folder/"checkpoint-state.exit").read_bytes(), frames, end, deaths)
        if direct_guest:
            boat_change(folder/"game.log", end)
            for path, stop in zip(paths, (end, ticks-end+1)):
                # The departing engine has already left Playing on EXIT.
                require(list(rows(path.with_suffix(".life.log"))) ==
                        [["LIFE", str(t), "0", "0", "0", "0", "0"] for t in range(60, stop, 60)],
                        "Incomplete all-live native LIFE timeline")
            report["handoff"] = recovery((folder/"checkpoint-state.exit").read_bytes(), frames, end, {})
        require((survivor or hp(frames[end]) == hp(frames[end+1])) and all(
                math.dist(p, SPAWN[target]) < 3 for p in pose(frames[end+1])), "Wrong party arrival or HP")
        report.update(arrival=end+1, hp=hp(frames[end])[:4], stage="arrived")
        saved = report["save"] = save(folder, level, end, frames)
        polls = mailboxes(folder, ticks, complete=True)
        received, commits = relay_inputs(folder, owners)
        peers = report["peers"] = {}
        for seat in SEATS:
            peers[seat] = socket_proof(folder, seat, frames, plan, end, saved["entry"], polls,
                                       received[seat], commits, death=deaths.get(seat), survivor=survivor)
        require(len({peer.get("local_only") for peer in peers.values()}) == 1,
                "Asymmetric local shutdown input")
        actor = proof["owner"]
        report["motion"] = motion(paths[0], frames, level, proof, peers[actor], received[actor],
                                  deaths=deaths, polls=polls, changing=survivor,
                                  guest_report=report if direct_guest else None)
        if survivor:
            report.update(stage="survivor_transferred", survivor_verified=True)
        elif p1:
            report.update(stage="p1_transferred", p1_verified=True)
        else:
            report.update(stage="transferred", passed=True)
    except (OSError, ValueError, TypeError, IndexError, KeyError, StopIteration, struct.error,
            RuntimeError, OverflowError) as exc:
        report["errors"].append(f"{type(exc).__name__}: {exc}")
    return report


def audit(folder):
    report = inspect(folder)
    require(report["passed"], "; ".join(report["errors"]))
    return report


def record(level, guest, retreat, ticks):
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-boat-", dir=base))
    print("Evidence", folder, flush=True)
    (folder/MARKER).write_text(f"Direct {level} diagnostic; exclude from earned progress.\n")
    try:
        launch = "pace" if level == "Boat01" else None
        if level == "Boat01" and guest == 2 and not retreat:
            launch = "order"
        plan = manifest(level, guest, retreat, ticks, host_hash(HOST), launch)
        (folder/"route.json").write_text(json.dumps(plan, indent=2))
        layout(level)
        clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
        with tempfile.TemporaryDirectory(prefix="oso-boat-") as tmp:
            work, final = Path(tmp), folder/"final"
            clean.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder),
                         OSO_AI_WATCH=plan["watch"], OSO_MAP_LOG="1", OSO_ENTRY_TRACE="1")
            try:
                with patch.dict(os.environ, clean, clear=True):
                    asyncio.run(asyncio.wait_for(session(work, folder, plan), 120+ticks/15))
            finally:
                preserve(work, final)
                for name in ("entry-update.log", "maps.txt", "drivers.txt", "world.txt"):
                    if (work/name).is_file() and (name != "world.txt" or not list(folder.glob("*.world.log"))):
                        shutil.copyfile(work/name, final/name)
        require(host_hash(HOST) == plan["host"], "Host changed during diagnostic")
    except BaseException as exc:
        (folder/"failure.txt").write_text(repr(exc), encoding="utf-8")
        raise
    finally:
        result = inspect(folder)
        (folder/"diagnostic.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    return result


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False,
                                  formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", "--capture", type=Path)
    mode.add_argument("--audit-p1", type=Path)
    mode.add_argument("--audit-survivor", type=Path)
    cli.add_argument("--level", choices=TARGET)
    cli.add_argument("--guest", type=int, choices=(2, 3, 4), help="Leading seat (Boat01: 2; Boat02: 3)")
    cli.add_argument("--retreat", action="store_true")
    cli.add_argument("--ticks", type=int, help="Capture ceiling (default 5400)")
    args = cli.parse_args(argv)
    if args.record and not args.level:
        cli.error("--record needs --level")
    if not args.record and (args.level or args.guest or args.retreat or args.ticks is not None):
        cli.error("Audits read the recorded options; use route options with --record")
    ticks = args.ticks if args.ticks is not None else 5400
    if args.record:
        result = record(args.level, args.guest or (2 if args.level == "Boat01" else 3), args.retreat, ticks)
    else:
        result = inspect(args.audit or args.audit_p1 or args.audit_survivor, p1=bool(args.audit_p1),
                         survivor=bool(args.audit_survivor))
    print(json.dumps(result, indent=2, allow_nan=False))
    verdict = "survivor_verified" if args.audit_survivor else "p1_verified" if args.audit_p1 else "passed"
    return 0 if result[verdict] else 1


if __name__ == "__main__":
    raise SystemExit(main())
