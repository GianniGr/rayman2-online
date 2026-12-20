"""One private, direct Rhop_10 visit with four input-only loopback peers.

python -B -m qa.razor_live --record [--frames 12000] [--isolate-returns | --drain-opening]
python -B -m qa.razor_live --record --pilot-flight --frames 30000 --require-arena
python -B -m qa.razor_live --record --pilot-flank --frames 30000 --require-arena
python -B -m qa.razor_live --record --pilot-salvo --frames 44000 --require-departure
python -B -m qa.razor_live --record --pilot-weave --frames 46000 --require-departure
python -B -m qa.razor_live --record --pilot-climb --frames 52000 --require-departure
python -B -m qa.razor_live --record --pilot-slalom --frames 52000 --require-departure
python -B -m qa.razor_live --record --pilot-guard --frames 52000 --require-departure
python -B -m qa.razor_live --record --pilot-bank --frames 52000 --require-departure
python -B -m qa.razor_live --capture FOLDER [--require-arena | --require-departure]

The default check is pursuit and an actual boss response. Arena entry needs
three linked bomb rebounds, the complete C2 round trip and the native reset
through I8/R1. Only razor_victory can certify
the fight and exit. This direct start cannot establish Story provenance.
"""
import argparse
import asyncio
from collections import Counter, defaultdict
from contextlib import ExitStack, redirect_stdout
import json
import math
import os
from pathlib import Path
import shutil
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from campaign.compile_events import parse_trace, require
from combat.rhop_progress import progress
from net import host
from net.protocol import valid_vehicle
from net.server import life_for_slot
from qa import razor_victory
from qa.astro_route import DOWN, LEFT, RIGHT, UP, basis, dot, sub
from qa.ending_handoff import FORBIDDEN, ROOT, RULES, digest, one_file, read_line
from qa.projectile_heading import MODEL, bearing, error, facing


SEATS = range(1, 5)
LEVEL = "Rhop_10"
PILOT = 2
FLIGHT = 5  # archived r20 policy, including its short retreat waypoint
REPEAT = 6
REARM = 7
FLANK = 8
SALVO = 9
WEAVE = 10
CLIMB = 11
SLALOM = 12
GUARD = 13
BANK = 14
GUARD_PILOTS = (GUARD, BANK)
SLALOM_PILOTS = (SLALOM, *GUARD_PILOTS)
CLIMB_PILOTS = (CLIMB, *SLALOM_PILOTS)
WEAVE_PILOTS = (WEAVE, *CLIMB_PILOTS)
REARM_PILOTS = (REARM, FLANK, SALVO, *WEAVE_PILOTS)
REPEAT_PILOTS = (REPEAT, *REARM_PILOTS)
FLIGHT_PILOTS = (FLIGHT, *REPEAT_PILOTS)
OPENING_CYCLES = {3: 3, 4: 2, **dict.fromkeys(FLIGHT_PILOTS, 2)}
WEST_OUT, SOUTH_OUT = (-136, 99, -433), (-66, 19, -431)
TURN_BACK = 46
FIRE, FOCUS = 32, 64
MOUNT = b"24 17 22 2 1 1 14".split()
SUBSCRIBE = (b"TIMED\nHEADING\nROSTER\nGENERATIONS\nACTIVE\nSCENES\nGATES\n"
             b"EXTRA\nKEYS\nHEALTH\nDETAILS\nSAMPLES\n")
HELLO = (b"TIMED 1", b"HEADING 1", b"ROSTER 15",
         *(b"NAME %d Player %d" % (i, i) for i in SEATS), b"GENERATIONS 1 2 3 4")
SHARED = (b"LIFE", b"MAXHP", b"SCENE", b"EGATE", b"EXTRA", b"KEYS",
          b"OWNERS", b"SAMPLES", b"STATE", b"WORLD")
RECEIPTS = ("exit-proof.txt", "transition.txt", "transition-entry.txt",
            "checkpoint-state.exit", "razor-victory.txt")


def shell(frame):
    return next((row.split(b",") for row in frame[b"WORLD"][4:]
                 if row.startswith(b"20,Rhop,SUN_Rhop_MK1,")), None)


def south_weave(y, energy):
    """Cross west of the diagonal brace, then line up above the low bar."""
    if y > 65:
        return -58, 60, -439
    if y > 45:
        return -42, 30, -449
    if y > 16:
        return -72, 8, -434
    if y > 4:
        return -69, -6, -444
    if y > -36:
        return -46, -39, -439
    return energy


def west_weave(x):
    """Alternate banks in the tube; leave the last turn to the pickup."""
    if x > -100:
        return -110, 95, -449
    if x > -128:
        return -140, 116, -437
    if x > -155:
        return -166, 87, -445
    if x > -182:
        return -193, 117, -438
    if x > -210:
        return -221, 86, -439
    return -230, 89, -441


def climb_lane(pos, lava):
    """Return along the crest of each sloping roof while #30 rises."""
    x, y, z = pos
    if x < -222:
        # Reverse over the pickup bar without rolling into the ceiling.
        return -218, 112, -437-1.3*(z+440)
    if x < -194:
        return -184, 102, min(-430, max(-432, lava+8))
    if x < -163:
        return -150, 103, min(-427, max(-428, lava+8))
    if x < -139:
        return -129, 103, min(-423, max(-424, lava+7))
    if x < -108:
        return -93, 102, -404
    if y < -35:
        return -73, -22, -438
    if y < 5:
        return -66, 15, -433
    if y < 26:
        return -60, 39, -428
    if y < 62:
        return -62, 78, -406


def slalom_lane(pos, lava):
    """Keep changing bearing under the south roof while #30 rises."""
    _, y, _ = pos
    if y < -10:
        return climb_lane(pos, lava)
    # j3woyial: a straight climb let a trailing SUN_basic catch up at
    # Y 51. Bank across the high side of the brace before the roof opens.
    if y < 7:
        return -51, 18, -431
    if y < 27:
        return -75, 44, -426
    if y < 45:
        return -56, 61, -416
    if y < 63:
        return -38, 73, -401
    return -82, 95, -376


def west_rise(pos, lava):
    """Take the crest over the bar, then bank around the west mouth."""
    x = pos[0]
    if x < -181:
        return climb_lane(pos, lava)
    if x < -154:
        return -140, 94, -426
    if x < -135:
        return -123, 112, -424
    if x < -111:
        return -99, 89, -408
    return -83, 117, -385


class FlightPilot:
    """P1's view only. Keep one controller per connection, also during replay."""
    def __init__(self, revision=FLIGHT):
        self.revision = revision
        self.previous = self.start = self.pulse = None
        self.hand = None
        self.retreat = False
        self.ack = 0
        self.disarmed = False
        self.pair_open = False
        self.rise_lane = None

    def mounted(self, frame):
        header = frame.get(b"VEHICLE", [])[:7]
        if self.revision not in WEAVE_PILOTS:
            return header == MOUNT
        # #24 stages only living guests. Require exact agreement on which
        # seats survived; an absent or conflicting passenger is not a death.
        if len(header) != 7 or header[:6] != MOUNT[:6] or frame.get(b"ACTIVE") != [b"15"]:
            return False
        life, world, extra = frame.get(b"LIFE"), frame.get(b"WORLD"), frame.get(b"EXTRA")
        if not life or not world or len(world) < 2 or not extra or len(extra) < 10:
            return False
        dead = int(life[0])
        health = (world[1], extra[4], extra[9])
        return (dead in (0, 2, 4, 8) and header[6] == b"%d" % (14 ^ dead)
                and all((hp == b"0" if dead & (1 << i) else int(hp) > 0)
                        for i, hp in enumerate(health, 1)))

    def observe(self, frame, seq):
        """P1 SAMPLE arrives every tick, including between INPUTT sends."""
        if self.revision not in REARM_PILOTS or not self.mounted(frame):
            return
        # A lost sample can disarm #24 without interrupting publication.
        # The driver swallows the next fresh neutral. A stale zero or an
        # acknowledged direction cannot rearm it (pmyw5jkj, 19287).
        if not seq:
            self.disarmed = True
        elif seq > self.ack:
            self.ack = seq
            if not int(frame[b"KEYS"][0]):
                self.disarmed = False

    def steer(self, tick, frame):
        vehicle = frame.get(b"VEHICLE", [])
        if (not self.mounted(frame) or not valid_vehicle(vehicle)
                or vehicle[7:10] != frame[b"STATE"][:3] or int(frame[b"WORLD"][0]) <= 0):
            return 0
        if self.previous != tick-3:
            self.start, self.pulse, self.hand, self.retreat = tick, None, None, False
            self.pair_open = False
            self.rise_lane = None
        self.previous = tick
        # Fresh neutral after installation or loss of flight publication.
        # #25 I1 also waits 200 ms before choosing its actual I2 waypoint.
        if tick-self.start < 18 or self.disarmed:
            return 0

        def point(prefix):
            for row in frame[b"WORLD"][4:]:
                if row.startswith(prefix):
                    actor = row.split(b",")
                    if int(actor[3]) & 5 == 4:
                        return tuple(map(float, actor[6:9]))

        energy = point(b"25,boule_magique,OLD_boule_energ,")
        center = point(b"20,Rhop,SUN_Rhop_MK1,")
        if not energy or not center:
            return 0
        pos = tuple(map(float, vehicle[7:10]))
        pivot, left, up = basis(vehicle)
        # In I2 collect within 8; I3 then copies #24's position each step.
        # Only shoot while it follows. Never infer a hit from this heuristic.
        carrying = math.dist(pos, energy) < 1
        salvo = self.revision in (SALVO, *WEAVE_PILOTS)
        # #20 settles on the lava at -464 (standing: -458.7 or -456.8).
        # This is an aim cue only; neither HP nor a contact is inferred.
        down = salvo and center[2] <= -463
        restock = salvo and self.pulse is not None
        hands = {i: p for i in (21, 22)
                 if (p := point(b"%d,gen_shoot_zde,OLD_shoot_zde," % i))}
        if not carrying:
            self.hand = None
            self.pair_open = False
            self.rise_lane = None
        elif hands and self.hand not in hands:
            self.hand = min(hands, key=lambda i: math.dist(pos, hands[i]))

        # The west and south pickup tubes meet at a right angle. In r20 a
        # direct line to #25 crosses both walls (meshes 0x3adac, 0x38948).
        # Stay above the crossbars and turn through the open chamber.
        px, py, pz = pos
        via = None
        # #20 I8r4 can dispatch two pursuing beams below 18-1 HP.
        # 2ilagqb_, 31v4tc96 and 46cnv0vn all lost steering southbound
        # near Y 0..9. P1 can't see pool positions. Break long straights
        # on both legs while the faster pursuers may be active.
        pursuit = salvo and int(shell(frame)[4]) < 17
        weave = self.revision in WEAVE_PILOTS and pursuit
        lava = point(b"30,placlave,FRH_Plaque_lave,") if self.revision in CLIMB_PILOTS else None
        # I8r2 can lift #20 by 150 and flood either tube. In R4 the
        # lowered origin follows #30, no longer the fixed -464 plane.
        rising = lava and lava[2] > -463
        late = self.revision in SLALOM_PILOTS and int(shell(frame)[4]) < 5
        if rising:
            down = abs(center[2]-lava[2]) < 1
        if not carrying and energy[0] < -132:
            if py < 66 and px > -104:
                via = (-68, 78, -439)
            elif late and -210 < px < -155:
                # Shallow the last west chicane to beat the rising floor.
                via = (-193, 104, -438) if px > -182 else (-221, 88, -439)
            elif weave and px > -220:
                via = west_weave(px)
            elif px > (-130 if restock else -114):
                # Center the longer return from the second firing pass
                # before cutting across the west mouth.
                via = (-136, 102, -439)
            elif px > -220:
                via = (-230, 89, -441)
        elif px < -210:
            via = (-195, 118, -441)
            if self.revision in REPEAT_PILOTS and abs(pz+440) > 2:
                # Counter the bank before the west return pinches between
                # the sloping roof and the crossbar at X -226..-216.
                via = (-205, 116, -440-math.copysign(8, pz+440))
            if restock and px < -225:
                # Tighter, height-corrected turn under the far sloping roof.
                via = (-220, 114, -441-2*(pz+440))
        elif weave and px < -126:
            if px < -181:
                via = (-171, 87, -444)
            elif px < -152:
                via = (-140, 118, -436)
            else:
                via = (-112, 98, -446)
        elif px < -137:
            via = (-117, 103, -440)
        elif not carrying and energy[1] < -25:
            if py < 52 and int(vehicle[14]) < 0:
                # Turn around in the chamber, not under the tunnel ceiling.
                via = (-79, 74, -439)
            elif late and py > 65:
                # Square up after the steeper shaft dive before banking east.
                via = (-60, 60, -439)
            elif late and rising and py < -36 and pz < -441:
                via = energy[0], energy[1], -435
            elif weave:
                via = south_weave(py, energy)
            elif restock and py >= 52 and px > -52:
                via = (-66, 34, -441)
            elif py >= 52:
                via = (-46, 34, -441)
            elif pursuit and py > 34:
                via = (-48, 25, -447)
            elif pursuit and py > 2:
                via = (-73, -6, -436)
            elif py > -6:
                via = (-62, -5, -440)
            elif py > -36:
                via = (-49, -39, -439 if restock else -441)
            elif self.revision in REPEAT_PILOTS and py > -52 and pz < -443:
                # Clear the south bar at Y -52, then aim at #25 itself.
                via = (energy[0], energy[1], -430)
        elif carrying and py < -32:
            via = (-72, -20, -439)
        elif carrying and weave and py < 33:
            if py < -10:
                via = (-77, -2, -443)
            elif py < 12:
                via = (-53, 21, -433)
            else:
                via = (-47, 42, -451)

        if rising and carrying:
            if self.revision in SLALOM_PILOTS and py < 5 and px > -108:
                self.rise_lane = "south"
            elif self.revision == BANK and pursuit and px < -108 and not self.rise_lane:
                # _enh91mg: a pursuer reached the straight west climb at
                # 9 HP. Bank on every pursued rise, not just the last one.
                self.rise_lane = "west"
            if self.rise_lane:
                # Share the shaft orbit and settled-shell dive. Latch the
                # exit: a later descent can cross the tube thresholds again.
                if pz >= -390:
                    self.rise_lane = "shaft"
                if self.rise_lane == "south":
                    via = slalom_lane(pos, lava[2])
                elif self.rise_lane == "west" and px < -99:
                    via = west_rise(pos, lava[2])
                else:
                    via = None
            elif late and px < -99:
                via = west_rise(pos, lava[2])
            else:
                via = climb_lane(pos, lava[2])

        # Avoid the straight-through I13->15 crash at the shell.
        distance = math.dist(pos, center)
        outbound = (-60, 65, -418)
        if self.revision in REPEAT_PILOTS:
            # Aim through the farther tube mouth. The old point was inside
            # a ~14-unit turn circle after #20 moved east. Offset the exit
            # leg opposite the next hand to leave room for the bank.
            outbound = max((WEST_OUT, SOUTH_OUT), key=lambda p: math.dist(center, p))
            if self.hand in hands:
                x, y, z = outbound
                if outbound == WEST_OUT:
                    y += math.copysign(12, center[1]-hands[self.hand][1])
                else:
                    x += math.copysign(12, center[0]-hands[self.hand][0])
                outbound = x, y, z
            if rising:
                # Break off in the shaft instead of diving back to a tube.
                outbound = (-71, 100, -388 if center[2] > -356 else -335)
            if not carrying:
                self.retreat = False
            elif distance < (44 if down else 49) or any(math.dist(pos, p) < 33 for p in hands.values()):
                self.retreat = True
            elif math.dist(pos, outbound) < (41 if down else TURN_BACK):
                # Turn back before reaching the mouth, well outside a turn
                # diameter. Never require crossing an unreachable boss radius.
                self.retreat = False
        elif distance < 49 and carrying:
            self.retreat = True
        elif distance > 69 or not carrying:
            self.retreat = False
        attacking = carrying and self.hand in hands and not self.retreat and not via
        if via:
            target = via
        elif self.retreat or carrying and not attacking:
            target = outbound
        elif attacking and down:
            # In I15/R4 aim between the hands, above the submerged origin.
            # The extra five units at either end leave room for a second pulse.
            target = center[0], center[1], center[2]+24
        else:
            target = hands[self.hand] if attacking else energy

        if self.rise_lane == "shaft" and rising and self.pulse is not None and not self.pair_open:
            # Orbit south of the falling hull after the hand pair. Line up
            # for the dive early, saving fire until #20 settles on #30.
            if center[2] < -380 and distance > 42:
                target = center[0], center[1], lava[2]+24
                attacking = down and self.hand in hands
            elif not down and tick-self.pulse < 300:
                target = -65, 83, -365
                attacking = False

        if self.revision in CLIMB_PILOTS and not carrying and px > -110 and py > 60:
            # Hold above a flooded mouth. Regain tube height inside the
            # shaft once it drains, even if #30 has already reset.
            if rising and lava[2] > -458:
                target = -64, 102, -370
            elif pz > -428 and int(shell(frame)[4]) <= 10:
                target = -68, 96, -445
        forward = tuple(-int(v)/32767 for v in vehicle[13:16])
        if salvo and carrying and not via and dot(sub(target, pivot), forward) < 0:
            # Bias the reversal away from the floor, then roll back down.
            # Keep the bank level under the south tube's lower roof.
            if not rising:
                height = -440 if py < 66 else -410 if pz < -430 else -444
                target = target[0], target[1], height
            attacking = False
        # As in Astro, axes are local left/back; DOWN pulls the nose up.
        delta = sub(target, pivot)
        gap = math.hypot(*delta)
        x, y = dot(delta, left), dot(delta, up)
        ahead = dot(delta, forward)
        deadband = max(.25, .055*gap, .28*max(abs(x), abs(y)))
        mask = (LEFT if x > deadband else RIGHT if x < -deadband else 0)
        mask |= DOWN if y > deadband else UP if y < -deadband else 0
        if ahead < 0 and not mask:
            mask = LEFT
        # Alternate aim across the two hands. Space is JustPressed with a
        # native 200 ms cooldown; keep a release between sampled presses.
        # During #20's move the two hands collapse onto the same point.
        # Keep tracking, but save the five native charges for spread hands.
        spread = self.revision == FLIGHT or len(hands) == 2 and math.dist(hands[21], hands[22]) > 40
        # ddv6qdi1: 18773/18796 reached opposite hands, then three more
        # allocations before the fall at 18889. Reserve those charges for
        # a closer shell pass, but retry the hands if no fall follows.
        wait = 120 if salvo and not down and not self.pair_open else 24
        if rising and wait == 120:
            # Allow the longer fall from the high perch before retrying.
            wait = 300
        if attacking and spread and ahead > .975*gap and gap < (94 if down else 105) and (
                self.pulse is None or tick-self.pulse >= wait):
            if salvo:
                self.pair_open = not down and not self.pair_open
            self.pulse = tick
            self.hand = 22 if self.hand == 21 else 21
        if carrying and self.pulse is not None and tick-self.pulse < 6:
            mask |= FIRE
        return mask


def command(tick, seat, frame, pilot=PILOT, flight=None):
    """Use only this seat's complete socket observations."""
    idle = (0, 1)
    if (tick <= 5012 or frame[b"SCENE"] != [b"0"] or frame[b"EGATE"] != [b"0"]
            or frame[b"ACTIVE"] != [b"15"] or int(frame[b"LIFE"][0]) & (1 << (seat-1))):
        return idle
    if pilot in FLIGHT_PILOTS and frame.get(b"VEHICLE", [])[:1] == [b"24"]:
        return (flight.steer(tick, frame), 1) if seat == 1 and flight else idle
    boss = shell(frame)
    if not boss or int(boss[3]) & 5 != 4 or int(boss[5]) != 60 or not 54 < int(boss[4]) <= 60:
        return idle  # movie, unscaled setup, third hit, transition or later arena
    state, extra = frame[b"STATE"], frame[b"EXTRA"]
    x, y, z = map(float, (state[:3], state[4:], extra[1:4], extra[6:9])[seat-1])
    if abs(z) > 10 or int((frame[b"WORLD"][:2]+[extra[4], extra[9]])[seat-1]) <= 0:
        return idle  # a clone can still be on the intro set at Z 194
    bx, by = map(float, boss[6:8])
    # survey-9e6wlqfp: the shell starts ~62 units from the landing, then
    # backs off to Y 83. Its three bombs launch 31 ticks apart, the first
    # crossing the stationary hero at 5325. Close down the firing lane,
    # stagger the four volleys and leave room for the returning projectile.
    # UP is opposite the negotiated camera vector (as in bast_transfer_live).
    gap = math.hypot(x-bx, y-by)
    outside = not (86 < y <= 187 and abs(x-2) < 33)
    move = outside or gap > 36 + 3*(seat-1)
    angle = math.atan2(y-120, x-2) if outside else math.atan2(y-by, x-bx)
    pulse = (tick-5082-8*(seat-1)) % 31 < 10
    if pilot in GUARD_PILOTS and seat == 4 and 5046 <= tick < 5058:
        # mkzqtvmn: the 5046 press reached clip 59 at 5047, one tick
        # before running. Start the second pulse on run (2); only hold
        # through the firing clip (192). Still release well before drain.
        keys = frame[b"KEYS"]
        clip = int(keys[11]) >> 16 if len(keys) >= 12 else None
        pulse = clip == 2 or (clip == 192 and bool(int(keys[3]) & FIRE))
    # a5svf0jd: P1's third opening shot (5089..5189) outlasted the
    # first bomb spawn (5172). Leave another cycle to clear the lane.
    drained = pilot in OPENING_CYCLES and seat != 3 and tick >= 5013 + OPENING_CYCLES[pilot]*31
    if drained:
        pulse = False
    mask = (UP if move else 0) | (FOCUS if gap < 65 and not outside else 0)
    if pulse:
        mask |= FIRE
    if pilot == 2 or pilot in OPENING_CYCLES:
        # ez7xwzno: at 6702 P1 was facing 7 degrees with the shell at 171.
        # A camera heading alone doesn't turn a stationary or strafing hero.
        # Release focus and fire until the seat's own forward axis catches up.
        keys = frame[b"KEYS"]
        yaw = int(keys[3+seat]) if len(keys) >= 8 else 0
        aim = bearing((x, y), (bx, by))
        if outside:
            mask = UP
        elif pilot in GUARD_PILOTS and seat == 3 and boss[4] == b"56" and int(extra[4]) <= 3 and gap < 18:
            # The only remaining shooter waited at gap 15, then cut into
            # the charge (mkzqtvmn 15930..16115). Of the two split angles
            # take the one farther from the grate axis. UP negates heading.
            side = (x-bx)*(y-120) - (y-by)*(x-2)
            angle -= math.copysign(math.tau / 3, side)
            mask = UP
        elif float(boss[8]) > 10 or gap < 10:
            # The first leap (5327..5393) preceded a charge through the
            # clustered party. Split across the lane, also moving away.
            angle += (1 if seat % 2 else -1) * math.tau / 3
            mask = UP
        elif pilot == FLANK and seat == 1 and drained and int(frame[b"WORLD"][0]) <= 6:
            # ipw0_3qb: stationary P1 was <1 unit from P3 before the fatal
            # beam. Keep the fixed hero off the center firing lane. Use the
            # left flank of the grate-to-shell axis, not another shot.
            radial = math.atan2(by-120, bx-2)
            dx, dy = x-2+16*math.sin(radial), y-120-16*math.cos(radial)
            if math.hypot(dx, dy) <= 2:
                return idle
            angle, mask = math.atan2(dy, dx), UP
        elif not yaw or aim is None or error(facing(yaw), aim) > 10:
            mask = UP if gap > 24 else 0  # bombs spawn ~23 from the shell
    heading = round(angle * 65536 / math.tau) % 65536 + 1
    return mask, heading


def packet(seq, tick, seat, frame, pilot=PILOT, flight=None):
    mask, heading = command(tick, seat, frame, pilot, flight)
    return b"INPUTT %d %d %d %d\n" % (seq, mask, tick, heading)


async def drive(reader, writer, seat, greeting, folder, pilot=PILOT):
    """Interleave outgoing commands with original wire rows for offline replay."""
    with (folder/f"peer-{seat}.log").open("xb") as log:
        log.write(greeting)
        flight = FlightPilot(pilot) if pilot in FLIGHT_PILOTS else None
        writer.write(SUBSCRIBE + (b"VEHICLE\n" if flight else b""))
        await writer.drain()
        for expected in HELLO:
            row = await reader.readline()
            log.write(row)
            require(row == expected+b"\n", f"P{seat} subscription failed")
        seq, tick, frame = 0, 0, {}

        async def send():
            nonlocal seq
            seq += 1
            row = packet(seq, tick, seat, frame, pilot, flight)
            writer.write(row)
            await writer.drain()
            log.write(row)

        # A neutral heartbeat makes all four seats ready before engine start.
        while True:
            await send()
            try:
                row = await asyncio.wait_for(reader.readline(), .15)
                break
            except asyncio.TimeoutError:
                continue
        log.write(row)
        require(row == b"LEVEL 1 Rhop_10\n", "expected fresh Rhop_10")
        while row := await reader.readline():
            log.write(row)
            kind, stamp, *fields = row.split()
            require(int(stamp) == tick+1 and kind not in frame, "mixed socket frames")
            frame[kind] = fields
            if kind == b"WORLD":
                tick += 1
                if pilot in REARM_PILOTS and seat == 1:
                    flight.observe(frame, int(frame[b"SAMPLE"][0]))
                if tick % 3 == 0:
                    await send()
                frame = {}


async def session(work, folder, frames, pilot=PILOT):
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4, level=LEVEL,
                           campaign=None, rules=RULES, trace_dir=folder, frames=frames,
                           persistent=True, record_world=True, pause_budget=0)
    closed = asyncio.Event()
    drain = host.drain_world

    class VisitEnded(Exception):
        pass

    async def finish(root, relay):
        # The engine has already exited. Drain its actual last WORLD, then
        # stop before the supervisor consumes receipts or launches a restore.
        last = await drain(root, relay)
        if (root/"transition.txt").exists() or (root/"wipe.txt").exists():
            await asyncio.sleep(.25)  # same final socket grace as host.session
            raise VisitEnded
        return last

    async def serve():
        with patch.object(host, "drain_world", finish):
            try:
                await host.session(work, args, closed)
            except VisitEnded:
                pass

    engine = asyncio.create_task(serve())
    peers, tasks = [], [engine]
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in SEATS:
            reader, writer = await asyncio.open_connection(args.bind, args.port)
            writer.write(b"JOIN\n")
            await writer.drain()
            greeting = await reader.readline()
            peers.append((reader, writer, greeting))
            require(greeting == b"ID %d\n" % seat, "wrong seat assignment")
        for seat, (reader, writer, greeting) in enumerate(peers, 1):
            tasks.append(asyncio.create_task(drive(reader, writer, seat, greeting, folder, pilot)))
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for _, writer, _ in peers:
            writer.close()
        await asyncio.gather(*(w.wait_closed() for _, w, _ in peers), return_exceptions=True)


def environment(work, folder, pilot=PILOT):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    for key in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "TMPDIR"):
        env[key] = str(work)
    # 51 (SUN_THX_C2) and 49 (dialogue) run during the phase-24 gap.
    env.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH="18,20,49,51,55,61",
               OSO_RAZOR_INTERMISSION_LOG=str(folder/"intermission.log"))
    if pilot in FLIGHT_PILOTS:
        # The watch parser accepts at most eight IDs. #25 has its own F66 observer.
        env.update(OSO_AI_WATCH="1,18,20,24,49,51,55,61", OSO_INPUT_AUDIT=str(folder),
                   OSO_CHARGE_LOG=str(folder/"charge.log"))
    for channel in ("COMBAT", "TARGET", "SHOT", "HURT", "INCOMING", "SCALING"):
        env[f"OSO_{channel}_LOG"] = str(folder/f"{channel.lower()}.log")
    return env


def preserve(work, folder):
    for name in RECEIPTS + FORBIDDEN:
        if (work/name).is_file():
            shutil.copyfile(work/name, folder/name)
    # engine_trace overrides OSO_IMPACT_LOG with the per-process path.
    traces = list(folder.glob("*.trace"))
    if len(traces) == 1:
        impact = traces[0].with_suffix(".impact.log")
        if impact.is_file():
            shutil.copyfile(impact, folder/"impact.log")


def record(frames, pilot=PILOT):
    require(5500 <= frames <= 216000, "use 5500..216000 frames")
    razor_victory.verify_scripts()
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    binary, rules = digest(exe), digest(RULES)
    require(not any(line.lower().split()[:1] == ["rhop_10"] for line in RULES.read_text().splitlines()),
            "unexpected Rhop rule")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-razor-", dir=base))
    print("Evidence", folder, flush=True)
    plan = dict(level=LEVEL, players=4, frames=frames, pilot=pilot, host_sha256=binary, rules_sha256=rules)
    (folder/"route.json").write_text(json.dumps(plan), encoding="ascii")
    with tempfile.TemporaryDirectory(prefix="oso-razor-") as tmp:
        work = Path(tmp)
        with patch.dict(os.environ, environment(work, folder, pilot), clear=True), \
                (folder/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
            try:
                asyncio.run(asyncio.wait_for(session(work, folder, frames, pilot), 120+frames/15))
            finally:
                preserve(work, folder)
    require((binary, rules) == (digest(exe), digest(RULES)), "host or rules changed during visit")
    return folder


class Peer:
    def __init__(self, stream, seat, pilot):
        self.stream, self.seat, self.pilot = stream, seat, pilot
        self.flight = FlightPilot(pilot) if pilot in FLIGHT_PILOTS else None
        self.sent, self.last, self.fire = {}, 0, []
        self.mounted = {}
        self.vehicles = 0
        for expected in (b"ID %d" % seat, *HELLO):
            require(read_line(stream) == expected, f"wrong P{seat} greeting or roster")
        while (row := read_line(stream)) != b"LEVEL 1 Rhop_10":
            self.input(row, 0, {})
        require(self.sent, f"missing P{seat} heartbeat")

    def input(self, row, tick, frame):
        seq = len(self.sent)+1
        require(row+b"\n" == packet(seq, tick, self.seat, frame, self.pilot, self.flight),
                f"unexpected P{self.seat} command at {tick}")
        self.sent[seq] = tick, int(row.split()[2])

    def check(self, tick, rows, frame):
        seat = self.seat
        generation, seq = map(int, frame[b"SAMPLES"][2*seat-2:2*seat])
        mask = int(frame[b"KEYS"][seat-1])
        if seq:
            require(generation == seat and seq >= self.last and seq in self.sent,
                    f"unmatched P{seat} sequence at {tick}")
            source, sent = self.sent[seq]
            require(source > 0 and 0 < tick-source <= 45 and mask == sent,
                    f"stale or different P{seat} input at {tick}")
            self.last = seq
        else:
            require(not mask, f"unsampled P{seat} input at {tick}")
        if mask & FIRE:
            self.fire.append(tick)
        if seat == 1 and (self.flight.mounted(frame) if self.flight
                          else frame.get(b"VEHICLE", [])[:7] == MOUNT):
            self.mounted[tick] = mask
        for kind in SHARED:
            expected = rows[kind]
            if kind == b"LIFE":
                expected = life_for_slot(expected, seat)
            elif kind == b"OWNERS":
                expected = b"ACTIVE %d 15" % tick
            elif kind == b"SAMPLES":
                if self.flight and b"VEHICLE" in rows:
                    require(read_line(self.stream) == rows[b"VEHICLE"].rstrip(b"\r\n"),
                            f"P{seat} disagrees at {tick} on VEHICLE")
                    self.vehicles += 1
                expected = b"SAMPLE %d %d" % (tick, seq)
            require(read_line(self.stream) == expected.rstrip(b"\r\n"),
                    f"P{seat} disagrees at {tick} on {kind.decode()}")
        if self.pilot in REARM_PILOTS and seat == 1:
            self.flight.observe(frame, seq)
        if tick % 3 == 0:
            self.input(read_line(self.stream), tick, frame)


def paired(stream, peers, positions):
    """Pass unchanged host bytes to the shared victory reader after wire checks."""
    rows, tick = {}, 1
    for raw in stream:
        kind = raw.split(b" ", 1)[0]
        rows[kind] = raw
        if kind == b"WORLD":
            require(all(k in rows for k in SHARED), f"missing host channel at {tick}")
            frame = {k: rows[k].split()[2:] for k in SHARED}
            if b"VEHICLE" in rows:
                frame[b"VEHICLE"] = rows[b"VEHICLE"].split()[2:]
            require(frame[b"OWNERS"] == b"1 2 3 4".split() and frame[b"EXTRA"][0] == b"12"
                    and frame[b"EGATE"] == [b"0"] and len(frame[b"LIFE"]) == 5,
                    f"lost seat or encounter gate at {tick}")
            frame[b"ACTIVE"] = [b"15"]
            if tick == 1:
                extra = frame[b"EXTRA"]
                require(frame[b"WORLD"][:2] + [extra[4], extra[9]] == [b"12"]*4,
                        "wrong direct-start health")
            if tick <= 5012:
                require(not any(map(int, frame[b"KEYS"][:4])) and not int(frame[b"LIFE"][0]),
                        "interrupted or non-neutral opening")
            boss = shell(frame)
            if boss:
                positions[tick] = tuple(map(float, boss[6:9]))
            for peer in peers:
                peer.check(tick, rows, frame)
            rows, tick = {}, tick+1
        yield raw
    require(not rows and not any(p.stream.read(1) for p in peers), "extra or torn final data")


def verify_isolation(visit, shots):
    report = isolated_launches(visit, shots)
    require(all(report["launches"]), "incomplete four-seat opening or release")
    return report


def isolated_launches(visit, shots):
    """Pilot 4: check actual flight overlap independently of damage credit."""
    models = {MODEL: (5, 5, 0, 1, 2), ("Bombe", "Alw_Bombe_Model"): (13, 15, 0, 1, 3)}
    edges = Counter((t, key[1]-65537, key[2:]) for _, t, key in visit["rows"]
                    if 65537 <= key[1] <= 66560 and key[2:] in models.values())
    first = min((t for t, _, edge in edges if edge[0] == 13), default=None)
    require(first and shots, "pilot 4 needs a native bomb and SHOT history")
    allocations, launches = Counter(), Counter()
    seen, opening, released = set(), {}, set()
    previous = cleared = 0
    for row in shots:
        p = row.split()
        require(len(p) == 12 and p[0] == "SHOT", "malformed SHOT")
        if p[1] != LEVEL:
            continue
        t, slot, serial, parent, seat, lease = map(int, [p[2], *p[4:9]])
        require(0 < t and previous <= t, "out-of-order SHOT")
        previous = t
        if p[3] == "ALLOC":
            require(serial > 0 and serial not in seen, "repeated SHOT serial")
            seen.add(serial)
            model = tuple(p[10:])
            if model in models:
                allocations[t, slot, models[model]] += 1
            if model == MODEL:
                require(not parent and seat in SEATS and lease > 0, f"unknown projectile {serial}")
                launches[seat] += 1
                if seat != 3:
                    require(t < first, f"P{seat} shot {serial} launched after isolation at {t}")
                    opening[serial] = slot, seat
        elif p[3] == "RELEASE" and serial in opening:
            require(serial not in released and opening[serial] == (slot, seat) and t < first,
                    f"P{seat} shot {serial} released at {t}, first bomb at {first}")
            released.add(serial)
            cleared = t
    require(allocations == edges, "pilot 4 SHOT history disagrees with flight edges")
    require(opening.keys() == released, "incomplete four-seat opening or release")
    return dict(first_bomb=first, last_other_release=cleared, launches=[launches[i] for i in SEATS])


def roundtrip(folder, last, entry, arena, pools, responses):
    """Only a complete native replay can account for an unpublished I24 pool."""
    # The intermission reader in turn replays first_arena through I24 only.
    from qa import razor_intermission

    check = razor_intermission.audit(folder)
    require(check["intermission_verified"], "unverified C2: " + "; ".join(check["missing"]))
    native = check["native"]
    events = native["events"]
    advances = check["observed"]["plan_advances"]
    require(check["shared_ticks"] == native["paired"] == last
            and check["verified_returns"] == responses and len(responses) == 3
            and len(advances) == 22 and all("settled" in step for step in advances)
            and advances[-1]["settled"] < events["finish_call"] == events["end"],
            "incomplete C2 playback or mismatched return history")
    off, on = events["deactivate"], events["reactivate"]
    require(entry == events["phase24"] <= events["start"] < events["play"] < off
            < events["end"] < on == events["controller_killed"] < events["handoff"]
            <= arena == events["reset_set"] == events["reset_max"] < events["ready"] <= last,
            "inconsistent C2 handoff")
    require(all(t not in pools for t in range(off, on))
            and pools.get(on) == (54, 60) and pools.get(arena) == (18, 24)
            and pools.get(arena+1) == pools.get(events["ready"]) == (45, 60),
            "missing published reactivation, native reset or scaled I8")
    return dict(events=events, advances=len(advances), off_ticks=on-off,
                falls=native["falls"],
                losses=[loss for loss in native["losses"] if loss["frame"] > events["ready"]])


def first_arena(visit, setup, pools, scenes, living, calls, combat, impact, peers, positions, shots=None,
                folder=None):
    start, last = setup["activation"], setup["paired"]
    report = progress(visit, setup, pools, calls)
    edges = [(t, key[5:]) for _, t, key in visit["rows"] if key[1:5] == (20, 16, 19, 0)]
    require([edge for _, edge in edges[:3]] == [(1, 20), (20, 17), (17, 2)] and
            edges[0][0] == 1 and edges[1][0] == start < edges[2][0], "missing initial pursuit")
    pursuit = edges[2][0]
    require(pools.get(start-1) == (10, 0) and pools[start] in ((24, 24), (60, 60)) and
            pools.get(start+1) == pools.get(pursuit) == (60, 60) and
            math.dist(positions[start+1], positions[pursuit]) > 1, "missing scaled pursuit motion")
    ops, changes = defaultdict(list), defaultdict(list)
    setters, requests, volleys = [], [], []
    previous = 0
    for row in calls:
        _, stamp, actor, _, op, value = row.split()
        t = int(stamp)
        require(previous <= t <= last and t > 0, "AI outside visit or out of order")
        previous = t
        if op in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"):
            requests.append((t, actor, op, value))
        if actor == "20":
            ops[t].append((op, int(value)))
            if op in ("eProc_SetHitPoints", "eProc_SetHitPointsMax"):
                setters.append((t, op, value))
    require(requests == ([(last, "61", "eProc_ChangeMap", "-1")] if visit["boundary"] else []),
            "unexpected native map request")
    require(("eFunc_DistanceToWP", -1) in ops[pursuit] and
            ("eProc_ChangeMyComport", -1) in ops[pursuit] and setup["collider_checks"],
            "missing pursuit dispatch or collider checks")
    arena = report["arena"]
    require(setters == [(t, op, "-1") for t in (setup["pool"], arena) if t
                        for op in ("eProc_SetHitPoints", "eProc_SetHitPointsMax")],
            "unexplained pool assignment")
    for t, edge in edges:
        changes[t].append(edge)
    bombs = {t for _, t, key in visit["rows"] if 65537 <= key[1] <= 66560
             and key[2:] == (13, 15, 0, 1, 3)}
    hits, contacts, rebounds = razor_victory.damage_rows(combat, impact, last, pursuit, arena, shots)
    require(all(t >= pursuit for t in hits) and
            all(t in hits for t, rows in contacts.items() if any(r[0] == "SHELL" for r in rows)),
            "premature damage or unpaired shell impact")
    phase, hp = 17, 60
    life = entry = reset = None
    c2 = None
    responses = []
    for t in range(start+1, (arena or last)+1):
        read_phase = phase
        phases = {phase}
        for old, new in changes[t]:
            require(old == phase and 1 <= new <= 25 and new != 20, f"broken boss route at {t}")
            if new == 24:
                require(old in razor_victory.FIRST_PHASES and not entry and
                        len(responses)+int(t in hits) == 3, "arena change without third hit")
                entry = t
            if old == 24 or new == 6:
                require(entry and (old, new) == (24, 6) and not reset, "invalid arena handoff")
                reset = t
            if old == 6 or new in (8, 9, 12, 15):
                require(t == arena and (old, new) == (6, 8), "premature second arena")
            phase = new
            phases.add(phase)
        if t in bombs and 19 in phases and any(
                a == ("eFunc_GenerateObject", -1) and b == ("eCond_IsValidObject", 1)
                for a, b in zip(ops[t], ops[t][1:])):
            volleys.append(t)
        if t in hits:
            serial, before, after, amount, killed, owner = hits[t]
            count = len(responses)+1
            require(0 < serial == (life or serial) and count <= 3 and not scenes[t] and
                    t >= pursuit and t != arena and phases & razor_victory.FIRST_PHASES and
                    (before, after, amount, killed) == (hp, hp-2, 2, 0),
                    f"wrong first-arena combat at {t}")
            life, hp = serial, after
            rebound = rebounds[t]
            require(any(0 <= rebound.written-k < 240 for k in peers[owner-1].fire),
                    f"missing shooter input before REBOUND at {t}")
            index = ops[t].index(("eProc_SubHitPoints", -1))
            razor_victory.verify_rebound(t, contacts[t], rebound, read_phase,
                                        ops[t][:index], living, scenes)
            require(ops[t][index+1:index+2] == [("eCond_Greater", int(count == 3))],
                    f"wrong native hit counter at {t}")
            responses.append(dict(frame=t, owner=owner, hp=hp, rebound=rebound._asdict()))
        require(sum(op in ("eProc_SubHitPoints", "eFunc_SubAndGetHitPoints") for op, _ in ops[t])
                == int(t in hits),
                f"unmatched shell operation at {t}")
        if t == arena:
            require(reset and len(responses) == 3 and 6 in phases and t not in hits
                    and pools[t] in ((18, 24), (45, 60)), "unearned arena reset")
        else:
            if phase == 24 and t not in pools:
                if folder and arena and not c2:
                    c2 = roundtrip(folder, last, entry, arena, pools, responses)
                if c2 and c2["events"]["deactivate"] <= t < c2["events"]["reactivate"]:
                    continue
                status = "inactive" if t in positions else "absent"
                next_active = next((k for k in range(t+1, last+1) if k in pools), None)
                raise ValueError(f"unexplained shell pool at {t}: actor 20 {status}, "
                                 f"phase 24 since {entry}, {len(responses)} verified rebounds, "
                                 f"next active={next_active}, reset={arena}, last={last}")
            require(pools.get(t) == (hp, 60), f"unexplained shell pool at {t}")
    if arena and arena < last:
        require(pools.get(arena+1) == (45, 60), "missing four-seat reset projection")
    ready = None
    if arena:
        following = [(t, edge) for t, edge in edges if t >= arena and edge != (24, 6)]
        if following:
            ready, edge = following[0]
            require(edge == (6, 8), "missing native second-arena activation")
    if c2:
        require((reset, ready) == (c2["events"]["handoff"], c2["events"]["ready"]),
                "second-arena edges disagree with native C2")
    require(volleys or responses, "no native boss volley or verified contact")
    return dict(pursuit=pursuit, volley_frames=volleys, contacts=responses, life=life,
                third_branch=entry, handoff_edge=reset, arena=arena, ready=ready,
                arena_verified=bool(c2), intermission=c2,
                latest=report["latest"], terminal=report["terminal"], departure=report["departure"])


def mounted_inputs(mounted):
    """Settled key edges and the final uninterrupted hold, not hits or a crash."""
    presses = [t for t, mask in mounted.items() if mask & FIRE and
               t-1 in mounted and not mounted[t-1] & FIRE]
    last = max(mounted, default=None)
    if last is None:
        return dict(fire_presses=presses, final_hold=None)
    start = last
    while mounted.get(start-1) == mounted[last]:
        start -= 1
    return dict(fire_presses=presses, final_hold=dict(start=start, end=last, mask=mounted[last]))


def audit(folder):
    folder = Path(folder)
    for name in FORBIDDEN:
        require(not (folder/name).exists(), f"unexpected {name}")
    plan = json.loads((folder/"route.json").read_bytes())
    pilot = plan.get("pilot", 1)  # original fixed-focus recordings predate revision tags
    require(type(pilot) is int and pilot in (1, 2, *OPENING_CYCLES), "unknown pilot revision")
    require(plan["level"] == LEVEL and plan["players"] == 4 and plan["rules_sha256"] == digest(RULES)
            and type(plan["frames"]) is int and 5500 <= plan["frames"] <= 216000,
            "wrong level, roster or rules")
    trace = one_file(folder, "*.trace")
    raw = trace.read_bytes()
    visits = parse_trace(raw)
    require(raw.endswith(b"\n") and raw.splitlines()[:1] == [b"VISIT 1 Rhop_10"] and len(visits) == 1,
            "need one complete fresh Rhop_10 visit")
    visit = visits[0]
    require(not visit["applied"] and not visit["releases"] and not visit["entries"],
            "unexpected rule, lock or entry")
    intro = [(t, key[2:], visit["automatic"].get(line)) for line, t, key in visit["rows"] if key[1] == 50]
    require(intro == [(1, (15, 39, 0, 1, 6), None),
                      (3, (15, 39, 0, 6, 4), ("SCENE", 50, 1)),
                      (5007, (15, 39, 0, 4, 2), ("END_SCENE", 50, 1))] and
            any(t == 1 and key[1:] == (1, 0, 0, 1, 1, 14) for _, t, key in visit["rows"]),
            "missing full native opening")

    def lines(path, optional=False):
        if optional and not path.exists():
            return []
        data = path.read_bytes()
        require(data.endswith(b"\n"), f"empty or torn {path.name}")
        return data.decode("ascii").splitlines()

    calls = lines(trace.with_suffix(".trace.ai"))
    pauses = [line for line in lines(trace.with_suffix(".life.log")) if line.startswith("PAUSE ")]
    require(pauses[:2] == ["PAUSE 3 1 0", "PAUSE 5007 0 0"], "missing native intro life hold")
    combat = lines(folder/"combat.log", True)
    impact = razor_victory.impact_lines(trace, optional=True)
    positions = {}
    with ExitStack() as stack:
        peers = [Peer(stack.enter_context((folder/f"peer-{i}.log").open("rb")), i, pilot) for i in SEATS]
        stream = stack.enter_context(one_file(folder, "*.world.log").open("rb"))
        setup, pools, scenes, _, living = razor_victory.setup_and_pools(
            visit, calls, paired(stream, peers, positions), 1)
    last = setup["paired"]
    require(setup["handoff"] == 5007 and setup["pool"] == setup["activation"] == 5012 and
            all(1 <= t <= last for _, t, _ in visit["rows"]), "wrong native startup or timeline")
    require(all(p.fire and min(p.fire) > setup["activation"] for p in peers), "missing four-seat fire")
    require(last <= plan["frames"], "visit exceeded budget")
    if visit["boundary"]:
        razor_victory.encounter(raw)
        require([s.lower() for s in lines(folder/"exit-proof.txt")] == [f"{last} rhop_10 end_10 0"] and
                [s.lower() for s in lines(folder/"transition.txt")] == [f"{last} end_10"],
                "mismatched departure receipts")
    else:
        require(last == plan["frames"] and not any((folder/n).exists() for n in RECEIPTS),
                "short run or stale departure receipts")
    shots = lines(folder/"shot.log", True)
    isolation = verify_isolation(visit, shots) if pilot in (4, *FLIGHT_PILOTS) else None
    result = first_arena(visit, setup, pools, scenes, living, calls, combat, impact, peers, positions,
                         shots or None, folder)
    if isolation:
        result["isolation"] = isolation
    if result["arena_verified"]:
        # Observations only. The flight reader separately checks axis dispatch
        # and ride outcome. A fire key, charge or hand latch is not an HP loss.
        mounted = peers[0].mounted
        result["second_arena"] = dict(
            first_vehicle=min(mounted, default=None), last_vehicle=max(mounted, default=None),
            vehicle_ticks=len(mounted), direction_ticks=sum(bool(k & 15) for k in mounted.values()),
            fire_ticks=sum(bool(k & FIRE) for k in mounted.values()),
            boss_losses=result["intermission"].pop("losses"))
        if pilot in FLIGHT_PILOTS:
            result["peer_vehicle_rows"] = [p.vehicles for p in peers]
            result["second_arena"].update(mounted_inputs(mounted))
    result.update(level=LEVEL, diagnostic=True, players=4, pilot=pilot, shared_ticks=last,
                  handoff=setup["handoff"], activation=setup["activation"],
                  fire_ticks=[len(p.fire) for p in peers], collider_checks=setup["collider_checks"],
                  collider_hits=setup["collider_hits"], boundary=visit["boundary"],
                  victory=False, campaign_completion=False)
    if visit["boundary"]:
        require(result["departure"] == last, "incomplete terminal or departure chain")
        # Keep a paired native EXIT visible even if the stricter single-life
        # victory audit cannot establish every second-arena contact.
        try:
            result["proof"] = razor_victory.inspect(folder)
            result["victory"] = result["proof"]["victory"]
        except (OSError, ValueError, KeyError) as error:
            result["victory_error"] = str(error)
    return result


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", type=Path)
    cli.add_argument("--frames", type=int, help="default 12000; 30000 for --pilot-flight")
    pilot = cli.add_mutually_exclusive_group()
    pilot.add_argument("--isolate-returns", dest="pilot", action="store_const", const=3,
                       help="record pilot 3 (three opening cycles, then P3)")
    pilot.add_argument("--drain-opening", dest="pilot", action="store_const", const=4,
                       help="record pilot 4 (two cycles, verify P3 isolation from first bomb)")
    pilot.add_argument("--pilot-flight", dest="pilot", action="store_const", const=REARM,
                       help="record pilot 7 (repeat passes with P1 sample-gap rearm)")
    pilot.add_argument("--pilot-flank", dest="pilot", action="store_const", const=FLANK,
                       help="record pilot 8 (low-HP P1 flank, then pilot 7 flight)")
    pilot.add_argument("--pilot-salvo", dest="pilot", action="store_const", const=SALVO,
                       help="record pilot 9 (paired hand shots and breakaway passes)")
    pilot.add_argument("--pilot-weave", dest="pilot", action="store_const", const=WEAVE,
                       help="record pilot 10 (living passengers and evasive restocks)")
    pilot.add_argument("--pilot-climb", dest="pilot", action="store_const", const=CLIMB,
                       help="record pilot 11 (weave and rising lava escape)")
    pilot.add_argument("--pilot-slalom", dest="pilot", action="store_const", const=SLALOM,
                       help="record pilot 12 (evasive rising lava return)")
    pilot.add_argument("--pilot-guard", dest="pilot", action="store_const", const=GUARD,
                       help="record pilot 13 (P4 run pulse, last-hit P3 dodge, slalom flight)")
    pilot.add_argument("--pilot-bank", dest="pilot", action="store_const", const=BANK,
                       help="record pilot 14 (guard opening, bank on pursued west climbs)")
    goal = cli.add_mutually_exclusive_group()
    goal.add_argument("--require-arena", action="store_true")
    goal.add_argument("--require-departure", action="store_true")
    args = cli.parse_args(argv)
    if args.pilot and not args.record:
        cli.error("pilot selection requires --record")
    if args.record and os.name != "nt":
        cli.error("recording requires the Windows native host")
    if args.frames is None:
        args.frames = 30000 if args.pilot in FLIGHT_PILOTS else 12000
    try:
        result = audit(record(args.frames, args.pilot or PILOT) if args.record else args.capture)
        print(json.dumps(result, indent=2))
        return int("victory_error" in result or (args.require_arena and not result["arena_verified"]) or
                   (args.require_departure and not result["victory"]))
    except (OSError, ValueError, RuntimeError, KeyError, IndexError, TypeError) as error:
        print(f"NOT VERIFIED: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
