"""First GLob_10 rescue. Only --record starts a private, four-seat host.

python -B -m qa.glob_rescue --record --direct
python -B -m qa.glob_rescue --record --from-entry GLob_10_ENTRY
python -B -m qa.glob_rescue --inspect FOLDER
python -B -m qa.glob_rescue --audit FOLDER [--earned-from GLob_10_ENTRY]

P2 drives via ordinary timed inputs. All four leases vote on the first
native subtitle wait. A direct run can only verify a diagnostic handoff.
"""
import argparse
import asyncio
from collections import defaultdict
import json
import math
import os
from pathlib import Path
import re
import shutil
import tempfile
from unittest.mock import patch

from abilities.early_route import FIRE, JUMP, RIGHT, UP
from campaign.compile_events import parse_trace
from net import host
from net.client import Client
from net.server import life_for_slot
from qa.astro_route import mailboxes
from qa.boat_exit import visit
from qa.bonus_finish import applied
from qa.ending_handoff import ROOT, RULES, committed, digest, inventory, require, transfer
from qa import glob_guard, glob_mast
from qa.grapple_script import KNOWN, read_level
from qa.guide_guests import observe_votes
from qa.learn30_exit import preserve
from qa.learn30_route import steer
from qa.mask_handoff import VOTE_MASKS
from qa.mask_profiles import levels
from qa.morb_fade_live import SUBSCRIBE
from qa.nego_route import copy_campaign, values
from qa.opening_holds import unique_fields
from qa.parallel_live import HOST
from qa.projectile_heading import MODEL, bearing, error, facing, trajectories
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows
from qa.temple_route import AXIS, relay_samples
from qa.unlock_profiles import DIGESTS, fixed_script, glob_script


MAP, TARGET = "GLob_10", "GLob_20"
DIRECT = "DIAGNOSTIC-DIRECT.txt"
SNA = "GLob_10/GLob_10.sna"
WATCH = "23,32,35,36,46,73,74,75"
CAST = {23: (16, 22), 30: (18, 29), 31: (21, 30), 32: (21, 30), 35: (24, 33),
        36: (25, 34), 37: (18, 35), 46: (27, 39), 73: (31, 46), 74: (31, 47), 75: (32, 48), 82: (35, 51)}
SPAWN = (16726.99, -3236.23, -18522.56)
RANGE = (16772.07, -3284.60, -18549.31)
SWITCH = (16757.37, -3308.37, -18537.23)
FINISH = (16814.81, -3404.72, -18567.66)
GLOBOX = (16752.02, -3310.78, -18542.02)
GUARD = (16815.13, -3407.20, -18567.87)
HELD = "eCond_PressedBut"
CHANGE = "eProc_ChangeOneCustomBit"
WRITE = "eProc_SetBooleanInArray"
SEND = "eProc_SetHitPointsMax"
MAP_CALL = "eProc_ChangeMap"
HIT = "eCond_HitByCollider"
BIT = "eCond_IsCustomBitSet"
COMPORT = "eProc_ChangeMyComport"
ARRIVAL = 90
REVISION = 7  # 3 = rain; 4 = flower; 5 = mast; 6 = guard; 7 = guard spacing/recoil


def has(words, key):
    word, bit = divmod(key-1, 32)
    return bool(int(words[word]) & (1 << bit))


def actors(frame):
    """Missing WORLD objects (including rotated records) never mean dead."""
    found = {}
    for item in frame["WORLD"][4:]:
        fields = item.split(",")
        uid = int(fields[0])
        if uid not in (31, 32, 35):
            continue
        spec = ["globox", "ARG_Fast_Globox"] if uid == 35 else ["pirate_sbire", "ARG_SimpleSbire"]
        xyz = tuple(map(float, fields[6:9]))
        require(uid not in found and fields[1:3] == spec and len(xyz) == 3 and all(map(math.isfinite, xyz)),
                f"Bad WORLD identity #{uid}")
        found[uid] = int(fields[3]) & 5, int(fields[4]), xyz
    return found


# #39 is on a side rock; there is no floor under #51 at deck height.
# Walk both ways on IPO 0x3789c, element 0x5c888 faces 6/7/11/10.
WEST = (16736, -3273.6, -18552.7)
EAST = (16774, -3271.3, -18550)
RAMP = (16776.5, -3278.5, -18550.7)
PAD = (16773.35, -3283.1, -18549.4)
APPROACH = ((16727, -3271, -18551), WEST, EAST)
RETURN = (RAMP, EAST, WEST, (16727, -3274, -18551.4))
# Rejoin the #35 d0 graph at the walkway to #38, not over the water.
ESCORT = RETURN + (
          (16728.5, -3294), (16730, -3306), (16730, -3313),
          (16727, -3321), (16728, -3331), (16729, -3349), (16731, -3365),
          (16728, -3375), (16728, -3379), (16740, -3394), (16747, -3405),
          (16762, -3410), (16773, -3419), (16785, -3417), (16782, -3400),
          (16782, -3393), (16791, -3387), (16807, -3389), (16813, -3395))

# #27 generates ALW_Fleur with these d0/d1 waypoints. The two Lums
# between them are over the lower plane, not walkable stepping stones.
BOARD = (16727.91, -3378.12, -18578.77)
LAND = (16758.78, -3420.06, -18571.47)
LASER = (16729.6, -3313.14)
PLANT = (16727.6, -3374.9)
FLAME = (16794.7, -3389.9, -18569.6)
TRAIL = (ESCORT[:6] + ((16730, -3308),) + ESCORT[7:11] + (PLANT, BOARD[:2], LAND[:2])
         + ESCORT[15:20] + ((16787, -3389),) + ESCORT[21:])

# #35 I4r5 brakes at <4 XY from Ray. Lead him past the near lip of
# #27's <5 circle, keeping Ray inside <6 on the bank (IPO 0x388dc).
# Round the plant on the east instead of running through its ZDR.
BEND = (16731.4, -3378.85)
LEAD = (16729.6, -3378.85)
# Pair 7: at LEAD P2 met the descending flower. The retries below d0
# all peaked 2.160 units below the flower. Walk out on IPO 0x388dc.
PAD_EAST = (16731.75, BOARD[1])
PAD_WIDE = (16732.85, BOARD[1])
FIRE_BANK = (16785.95, -3388.7)
# Bypass the mast base via graph point 25. At the burning bridge the
# straight line y=-3389 runs over the lower plane. Cross on 0x70158.
RAIN_TRAIL = (TRAIL[:11] + (BEND, BOARD[:2], LAND[:2], (16768, -3414.4))
              + TRAIL[15:19] + (FIRE_BANK, (16791, -3386.6), (16801, -3386.6),
                                (16807, -3388.8), (16813, -3391.5), TRAIL[-1]))


def flame_out(frame):
    """#28 I4 kills itself after shrinking. A rotated record is not a kill."""
    for item in frame["WORLD"][4:]:
        fields = item.split(",")
        if fields[:3] == ["28", "flamme", "MIC_FlammeGlobo"]:
            return int(fields[3]) & 5 == 1
    return False


def plank(p, target):
    """Short look-ahead: aiming at the far end quantizes away the slope."""
    dx = max(-1.25, min(1.25, target[0]-p[0]))
    x = p[0]+dx
    y = WEST[1]+(x-WEST[0])*(EAST[1]-WEST[1])/(EAST[0]-WEST[0])
    return steer(p, (x, y))


def bank_clip(clip):
    # Idle variations, walk, brake and land. Not jump/fall/helicopter.
    return clip in (0, 1, 2, 3, 70, 123, 158, 159, 215) or 218 <= clip <= 231


def flower_air(age, clearance, remaining, clip, released, glided):
    """Two separate edges: full jump, then a short helicopter request."""
    if age < 18 and not released and not glided and clip not in (6, 8):
        return JUMP
    # Measured open jump peaks around +36. Don't push against the side
    # on a short hop, chase the centre after overshooting or toggle glide.
    if clearance < .22 or remaining < .95 or bank_clip(clip):
        return 0
    glide = (33 <= age < 39 and clearance > .7 and released and
             not glided and clip not in (21, 22, 23) and remaining > 1.65)
    return RIGHT | (JUMP if glide else 0)  # AXIS 16385: Right is west


class Pilot:
    """One bounded P2 attempt. Only uses observations available to that socket."""
    def __init__(self, revision=REVISION):
        require(revision in (1, 2, 3, 4, 5, 6, REVISION), "Unknown rescue pilot")
        self.revision = revision
        self.phase, self.leg = "approach", 0
        self.since = self.progress = 0
        self.best = math.inf
        self.reached = []
        self.stop = None
        self.volley = self.aiming = None
        self.guard_hp = self.hurt = self.waiting = None
        self.takeoff = None
        self.attempts = 0
        self.pad = PAD_EAST
        self.brake = self.perched = None
        self.launches = []
        if revision >= 6:
            self.guard_history = []
            self.guard_hop = None
        if revision >= 5:
            self.mast_shots = []
            self.mast_turn = False
            self.mast_brake = self.mast_clear = None

    def advance(self, t, p, phase, leg=0):
        self.reached.append((t, self.phase, self.leg, p))
        self.phase, self.leg, self.since = phase, leg, t
        self.best = math.inf
        self.waiting = self.takeoff = None
        if phase != "pirate":  # carry the last observed plank hit into the fight
            self.guard_hp = self.hurt = None

    def deck(self, t, p, clip, seen):
        outbound = self.phase == "approach"
        path = APPROACH if outbound else RETURN
        aim = path[self.leg]
        d = math.dist(p[:2], aim[:2])
        if d < (2 if outbound and not self.leg else .85) and abs(p[2]-aim[2]) < 1:
            if self.leg+1 == len(path) and outbound:
                self.advance(t, p, "pirate")
                if self.revision >= 2:
                    return self.close(t, p, seen.get(31))
            else:
                self.advance(t, p, self.phase, self.leg+1)
            return 0
        if d < self.best-.5:
            self.progress, self.best = t, d
        if self.leg != 2:
            return steer(p, aim)
        key = plank(p, aim)
        # Clear the small step onto the beam only if really blocked there.
        if outbound and 16738 < p[0] < 16740 and 36 < t-self.progress < 54:
            return key | JUMP
        pirate = seen.get(31)
        if (outbound and pirate and pirate[0] == 4 and pirate[1] > 0
                and math.dist(p, pirate[2]) < 24 and clip not in (125, 126)):
            if self.volley is None:
                self.volley = t
            if (t-self.volley) % 36 < 12:
                key |= FIRE
        return key

    def close(self, t, p, actor):
        """I2r1 changes to I6 below 3.75 XY, before the ranged I2r2."""
        if not actor or actor[0] != 4 or actor[1] <= 0:
            return 0
        target = actor[2]
        # Do not keep nudging forward during FIRE. Resume closing after
        # knockback. No aiming from a missing/rotated WORLD observation.
        key = steer(p, target) if math.dist(p[:2], target[:2]) >= 3.65 else 0
        # The eight I4 intervals in 6hlg4nlm lasted 64 ticks each.
        # I6 still has a melee reflex. Jump in place before recovery,
        # then allow for FIRE latency; retry if HP didn't move.
        if self.hurt is not None:
            if t-self.hurt < 60:
                return key or (JUMP if 39 <= t-self.hurt < 54 else 0)
            start = self.hurt+60
        else:
            start = self.volley if self.phase == "pirate" and self.volley is not None else self.since
        return key | (FIRE if (t-start) % 36 < 12 else 0)

    def panel(self, t, p, yaw):
        # Stay inside #30 through the flight. Fix F113 accepts 35 degrees;
        # allow margin for the offset from Ray's centre to the muzzle.
        if math.dist(p, RANGE) >= 5.5:
            self.aiming = None
            if math.dist(p[:2], PAD[:2]) < 1.15:
                return 0
        if self.aiming is None or t-self.aiming >= 114:
            self.aiming = None
            if math.dist(p, PAD) > 1.15 or math.dist(p, RANGE) >= 3:
                return steer(p, PAD)
            if not yaw:
                return 0
            if error(facing(yaw), bearing(p, SWITCH)) > 23:
                return steer(p, SWITCH)
            self.aiming = t
            self.attempts += 1
        beat = t-self.aiming
        # Standing first, then alternate heights. Avoid carrying movement
        # toward the edge into the jump or intended launch.
        if self.attempts % 2 == 0 and 6 <= beat < 21:
            return JUMP
        if 24 <= beat < 36 and yaw and error(facing(yaw), bearing(p, SWITCH)) <= 28:
            return FIRE
        return 0

    def board(self, t, p, keys):
        """P2 only. The socket sees the body, not the generated child."""
        held, clip = int(keys[1]), int(keys[9]) >> 16
        height = p[2]-BOARD[2]
        east = p[0]-BOARD[0]
        grounded = bank_clip(clip)
        if self.takeoff is None:
            if height > -2 or not grounded:
                self.brake = None
                return 0
            if math.dist(p[:2], self.pad) > .58 or east < 3.25:
                self.brake = None
                return steer(p, self.pad)
            if held:
                self.brake = None
                return 0
            if self.brake is None:
                self.brake = t
            if t-self.brake < 6:
                return 0
            self.takeoff = t
            self.launches.append(dict(tick=t, start=p, peak=p[2]))
            return JUMP

        trial = self.launches[-1]
        trial["peak"] = max(trial["peak"], p[2])
        age = t-self.takeoff
        if held & JUMP and not grounded and p[2] > trial["start"][2]+.1:
            trial.setdefault("lift", t)
        if "lift" in trial and not held & JUMP:
            trial.setdefault("release", t)
        if clip in (21, 22, 23):
            trial.setdefault("heli", t)

        if age >= 30 and grounded and height < -2:
            # A real return to the floor permits another approach. Widen
            # only after blocked lift, not after falling short horizontally.
            if self.perched is not None or len(self.launches) >= 3:
                self.stop = "lost flower" if self.perched is not None else "flower missed"
            else:
                self.pad = PAD_WIDE if trial["peak"] < BOARD[2] else PAD_EAST
                self.brake = self.takeoff = None
            return 0
        if self.perched is None:
            if ("release" in trial and trial["peak"] >= BOARD[2]+.22
                    and grounded and not held and abs(height) < 1.15
                    and math.dist(p[:2], BOARD[:2]) < 2.4):
                self.perched = t
            elif age < 18 or "lift" in trial:
                return flower_air(age, height, east, clip, "release" in trial, "heli" in trial)
            return 0

        # Stay neutral for native C104 and its timer. Require actual motion
        # along d0 -> d1 after settling; neither height nor elapsed time
        # alone starts the crossing. Leg 13 still waits for the far bank.
        dx, dy = LAND[0]-BOARD[0], LAND[1]-BOARD[1]
        y = p[1]-BOARD[1]
        length = math.hypot(dx, dy)
        if held or height < -1.5 or abs(east*dy-y*dx) > 2.5*length:
            self.stop = "lost flower"
        elif grounded and t-self.perched >= 45 and east*dx+y*dy > 4*length:
            self.advance(t, p, "escort", 13)
        return 0

    def flower(self, t, p, npc, frame):
        if p[2] < -18586:
            self.stop = "below flower"
            return 0
        if self.waiting is None:
            if math.dist(p[:2], LEAD) > .55:
                return steer(p, LEAD)
            if (not npc or npc[0] != 4 or math.dist(npc[2][:2], PLANT) >= 5
                    or math.dist(p[:2], PLANT) >= 6):
                return 0
            self.waiting = t
        # #35 spent 493 ticks in I6 at #38 in both R25 runs. This delay
        # only schedules an attempt; the child is absent from WORLD.
        if t-self.waiting < 540:
            return 0
        if self.revision >= 4:
            return self.board(t, p, frame["KEYS"])
        # Jump inward from the bank. On a miss, recenter for a vertical
        # retry. Remain still through the child's native C104 dwell.
        if p[2] >= BOARD[2]-1.5:
            if math.dist(p[:2], LAND[:2]) < math.dist(BOARD[:2], LAND[:2])-4:
                self.advance(t, p, "escort", 13)
                return 0
            if self.takeoff is None or t-self.takeoff >= 18:
                return 0
        elif self.takeoff is None or t-self.takeoff >= 108:
            self.takeoff = t
        key = steer(p, BOARD) if math.dist(p[:2], BOARD[:2]) > .65 else 0
        return key | (JUMP if t-self.takeoff < 18 else 0)

    def follow(self, t, p, npc, frame):
        """Return a mask while waiting/boarding, None to walk the trail."""
        if self.revision >= 3:
            if self.leg == 11:
                # Look ahead a short distance so quantized steering clears
                # the plant before turning toward the boarding point.
                if math.dist(p[:2], BEND) <= .55:
                    self.advance(t, p, "escort", 12)
                    return 0
                return steer(p, (BEND[0], max(BEND[1], p[1]-1.25)))
            if self.leg == 12:
                return self.flower(t, p, npc, frame)
            if self.revision >= 5 and self.leg == 16 and self.mast_clear is None:
                return glob_mast.mast_step(self, t, p, npc, frame, bank_clip(int(frame["KEYS"][9]) >> 16))
            if self.leg == 19:
                if math.dist(p[:2], FIRE_BANK) > .55:
                    return steer(p, FIRE_BANK)
                if (self.waiting is None and npc and npc[0] == 4
                        and math.dist(npc[2], FLAME) < 12 and math.dist(p, FLAME) < 10):
                    self.waiting = t
                if self.waiting is not None and flame_out(frame):
                    self.advance(t, p, "escort", 20)
                return 0
            if self.leg >= 20:
                return None
        aim = TRAIL[self.leg]
        if self.leg == 12:
            # Board vertically; a jump alone cannot complete the crossing.
            if p[2] < -18586:
                self.stop = "below flower"
                return 0
            if p[2] >= BOARD[2]-1.5:
                # Stay neutral on the flower. A missed jump can land
                # back on the bank without restarting the leg timer.
                if math.dist(p[:2], LAND[:2]) < math.dist(BOARD[:2], LAND[:2])-4:
                    self.advance(t, p, "escort", 13)
                elif self.waiting is not None and 9 <= t-self.waiting < 27:
                    return JUMP
                return 0
            if math.dist(p[:2], aim) > .8:
                self.waiting = None
                return steer(p, aim)
            if self.waiting is None:
                self.waiting = t
            if t-self.waiting >= 84:
                self.waiting = t
            return JUMP if 9 <= t-self.waiting < 27 else 0
        if self.leg == 13:
            if math.dist(p[:2], aim) < 2.5 and abs(p[2]-LAND[2]) < 3:
                self.advance(t, p, "escort", 14)
            elif p[2] < BOARD[2]-1.5:
                self.stop = "lost flower"
            return 0
        # Both Ray and Globox have native proximity conditions at these
        # obstacles. Stage on the near side and give the rain time to run.
        if self.leg not in (6, 11, 19) or math.dist(p[:2], aim) >= 2:
            return None
        if self.waiting is None:
            if not npc or npc[0] != 4:
                return 0
            if self.leg == 6 and math.dist(npc[2][:2], LASER) >= 10:
                return 0
            if self.leg == 11 and math.dist(npc[2][:2], PLANT) >= 5:
                return 0
            if self.leg == 19 and math.dist(npc[2], FLAME) >= 12:
                return 0
            self.waiting = t
        if t-self.waiting < 360:
            return 0
        return None

    def command(self, t, f):
        if self.stop or t < 90 or f["EGATE"] != ["0"]:
            return 0
        if f["SCENE"] != ["0"]:
            self.stop = "movie"
            return 0
        if f["LIFE"][0] != "0" or hp(f)[1] <= 0 or f["STATE"][3] != "1":
            self.stop = "party interrupted"
            return 0
        if "CELLS" not in f:
            return 0
        cells = f["CELLS"]
        if has(cells, 1143) or has(cells, 978):
            self.stop = "owned"
            return 0
        p, seen = pose(f)[1], actors(f)
        clip = int(f["KEYS"][9]) >> 16
        if not self.since:
            self.since = t
        age = t-self.since
        timeout = 3000 if self.revision >= 2 and self.phase in ("pirate", "guard") else 1200
        if self.revision >= 3 and self.phase == "escort" and self.leg in (12, 19):
            timeout = 2400
        if age > timeout:
            self.stop = "stalled "+self.phase
            return 0
        returning = self.phase == "escort" and self.leg < len(RETURN)
        if (returning or self.phase in ("approach", "pirate", "switch")) and p[2] < -18556:
            self.stop = "below rescue deck"
            return 0
        if self.revision >= 6 and self.phase == "guard":
            return glob_guard.step(self, t, p, seen.get(32), f["KEYS"], GUARD,
                                   bank_clip(clip) or clip == 116)
        if self.revision >= 2 and self.phase in ("approach", "pirate", "guard"):
            foe = seen.get(32 if self.phase == "guard" else 31)
            if foe and foe[0] == 4 and foe[1] > 0:
                if self.guard_hp is not None and foe[1] < self.guard_hp:
                    self.hurt = t
                self.guard_hp = foe[1]
        if returning or self.phase == "approach":
            return self.deck(t, p, clip, seen)
        if self.phase == "escort":
            path = RAIN_TRAIL if self.revision >= 3 else (ESCORT, TRAIL)[self.revision-1]
            if self.revision >= 3 and self.leg >= 14 and p[2] < -18577:
                self.stop = "below far bank"
                return 0
            if self.revision >= 2:
                key = self.follow(t, p, seen.get(35), f)
                if key is not None:
                    return key
            aim = path[self.leg]
            d = math.dist(p[:2], aim)
            bridge = self.revision >= 3 and 20 <= self.leg <= 23
            if d < (.65 if bridge else 2):
                if self.leg+1 < len(path):
                    self.advance(t, p, self.phase, self.leg+1)
                else:
                    self.advance(t, p, "guard")
                return 0
            if d < self.best-.5:
                self.progress, self.best = t, d
            if bridge:
                return steer(p, (min(aim[0], p[0]+1.25), aim[1])) if self.leg == 21 else steer(p, aim)
            if 30 <= clip <= 34:
                return UP
            key = steer(p, aim)
            if self.revision == 1:
                npc = seen.get(35)
                if npc and self.leg in (6, 11, 20) and math.dist(npc[2], p) > 14 and age < 300:
                    return 0
                if 12 <= self.leg <= 15 and age % 78 < 16:
                    return key | JUMP
            return key | (JUMP if t-self.progress > 60 and (t-self.progress) % 66 < 18 else 0)
        if self.phase in ("pirate", "guard"):
            first = self.phase == "pirate"
            actor = seen.get(31 if first else 32)
            if actor and actor[0] == 1:
                if self.revision == 1 and first and math.dist(p, RANGE) < 3:
                    self.aiming = t
                    self.advance(t, p, "switch", 1)
                else:
                    self.advance(t, p, "switch" if first else "finish")
                return 0
            if self.revision >= 2:
                return self.close(t, p, actor)
            aim = actor[2] if actor else ((16779, -3272, -18550) if first else GUARD)
            if actor and actor[0] == 4 and actor[1] == 0:
                return 0
            beat = (t-self.volley if first and self.volley is not None else age) % 36
            key = steer(p, aim) if math.dist(p[:2], aim[:2]) > 9 or beat < 3 else 0
            return key | (FIRE if beat < 12 else 0)
        if self.phase == "switch":
            if has(cells, 958):
                self.advance(t, p, "escort")
                return 0
            if not self.leg:
                if math.dist(p, RAMP) >= 1:
                    return steer(p, RAMP)
                self.advance(t, p, "switch", 1)
                return 0
            if self.revision >= 2:
                return self.panel(t, p, int(f["KEYS"][5]))
            # Start each pulse on the ramp, not at an arbitrary point of
            # the trip. #30 tests XYZ; outside the sphere never send FIRE.
            if self.aiming is None or t-self.aiming >= 84:
                if math.dist(p, RANGE) >= 3:
                    return steer(p, PAD)
                self.aiming = t
            beat = t-self.aiming
            if math.dist(p, RANGE) >= 5.5:
                return steer(p, PAD)
            return ((steer(p, SWITCH) if beat < 6 else 0) |
                    (JUMP if beat < 15 else 0) | (FIRE if 18 <= beat < 30 else 0))
        # Inside the R4 gate let the action settle before the movie pins P2.
        return steer(p, FINISH) if math.dist(p, FINISH) >= 16 else 0


def ai(path):
    last = 0
    for level, stamp, actor, rule, node, value in rows(path.with_suffix(".trace.ai")):
        t, uid = int(stamp), int(actor)
        require(level == MAP and t > 0 and t >= last and (actor in WATCH.split(",") or node.startswith(MAP_CALL)),
                "Foreign or unordered AI watch")
        last = t
        yield t, uid, int(rule), node, int(value)


def native(visit_data, calls, end):
    """Read actual dispatches, including order *within* a single engine tick."""
    edges = defaultdict(list)
    for _, t, (_, uid, family, model, reflex, old, new) in visit_data["rows"]:
        if uid in CAST:
            require((family, model) == CAST[uid], f"Wrong #{uid} identity")
            if not reflex:
                edges[uid].append((t, old, new))
    require(visit_data["level"] == MAP and not visit_data["applied"] and not visit_data["placements"],
            "Unexpected visit or directed event")
    ops = defaultdict(list)
    markers, requests, answers, messages = [], [], [], []
    for t, uid, rule, node, value in calls:
        require(0 < t <= end, "AI outside source clock")
        ops[t, uid, rule].append((node, value))
        if node.startswith("GLOB_"):
            markers.append((t, uid, rule, node, value))
        if node.startswith(MAP_CALL):
            requests.append((t, uid, rule, node, value))
        if uid in (73, 74) and node in (HELD, "eCond_JustPressedBut") and value:
            require((uid, rule, node, value) == (73, 1, HELD, 1), "Movie skip or wrong subtitle action")
            answers.append(t)
        if uid == 75 and node == SEND:
            messages.append(t)
    expected = [(23, 1, "GLOB_SWITCH_HIT", 28), (36, 1, "GLOB_CAGE_OPEN", 28),
                (32, 3, "GLOB_GUARD_RETIRED", 32), (46, 1, "GLOB_FIRST_SEAT", 2),
                (74, 3, "GLOB_SIGNAL_99", 75), (75, 1, "GLOB_NATIVE_REQUEST_SEAT", 2)]
    require([m[1:] for m in markers] == expected, "Missing, replayed or foreign rescue marker")
    hit, cage, dead, gate, signal, request = [m[0] for m in markers]
    require(hit < cage < dead <= gate < signal <= request == end and
            requests == [(end, 75, 1, MAP_CALL, -1)], "Wrong native request, dispatch order or clock")

    def path(uid):
        return [edge[1:] for edge in edges[uid]]

    def ordered(t, uid, rule, *sequence):
        stream = iter(ops[t, uid, rule])
        require(all(item in stream for item in sequence), f"Missing native #{uid} r{rule} sequence at {t}")

    entry = visit_data["entries"]
    require(len(entry) == 2 and entry[0][1:] == ("BEGIN", 37) and entry[1][1:] == ("END", 37)
            and entry[0][0] < entry[1][0] < hit, "Missing #37 opening handoff")
    require(path(23) == [(1, 5)] and edges[23][0][0] <= hit and path(30)[:2] == [(1, 2), (2, 8)]
            and path(36)[:3] == [(1, 2), (2, 4), (4, 3)] and hit <= edges[36][1][0] <= cage
            and edges[36][2][0] == cage and hit <= edges[30][1][0] <= cage,
            "Missing native switch/controller/grille edges")
    ordered(hit, 23, 1, (HIT, 1), ("eProc_ChangeAction", -1), (CHANGE, -1), expected[0][2:])
    ordered(edges[36][1][0], 36, 1, (BIT, 1), (COMPORT, -1))
    ordered(cage, 36, 1, (CHANGE, -1), expected[1][2:], (WRITE, -1), (COMPORT, -1))
    require(path(35)[:1] == [(1, 2)], "Missing Globox release")
    escort = edges[35][0][0]
    ordered(escort, 35, 1, (BIT, 1), (COMPORT, -1))
    require(cage <= escort < dead and path(31) and path(31)[-1][1] == 5 and edges[31][-1][0] < hit
            and path(32) and path(32)[-1][1] == 5 and escort < edges[32][-1][0] <= dead,
            "Missing guard death behaviors around escort")
    ordered(dead, 32, 3, ("eProc_KillPerso", -1), expected[2][2:])
    require(path(46) == [(1, 3)] and edges[46][0][0] <= gate
            and not any(b in (2, 5) for _, _, b in edges[82]), "Not the first-clear gate")
    ordered(edges[46][0][0], 46, 1, ("eFunc_GetBooleanInArray", -1), (COMPORT, -1))
    require(ops[gate, 46, 1][-8:] == [("eFunc_DistanceToPerso", -1), ("eCond_Lesser", 1),
            ("eCond_IsInReflexComport", 1), ("eCond_Et", 1), ("eCond_IsValidObject", 0),
            (CHANGE, -1), (CHANGE, -1), expected[3][2:]], "Missing native R4/invalid guard gate")

    require(path(74) in ([(1, 6), (6, 4)], [(1, 6), (6, 4), (4, 2)]) and path(75) == [(1, 2)],
            "Missing first movie or skipped THX")
    start = edges[74][1][0]
    release = edges[74][2][0] if len(edges[74]) == 3 else end+1
    auto = [(t, *visit_data["automatic"][line]) for line, t, _ in visit_data["rows"]
            if line in visit_data["automatic"]]
    require(gate <= start < signal <= release and request-signal <= 1
            and auto == [(start, "SCENE", 74, 1)] +
            ([(release, "END_SCENE", 74, 1)] if release <= end else []), "Unpaired THX lock or release")
    # I6 n6 If C78 enters the wait/deactivate branch; n33 Else locks Ray.
    # n83 can Wait(1) if the selected hero hasn't been handled yet.
    activation = iter(row for row in calls[calls.index(markers[3])+1:] if row[0] <= start and row[1:3] == (74, 1))
    require(any(row[3:] == (BIT, 1) for row in activation) and
            any(row[3:] == ("eCond_IsCurrentStateCustomBitSet", 0) for row in activation)
            and (start, 74, 1, "eProc_ChangeAction", -1) in activation and
            (start, 74, 1, CHANGE, -1) in activation and (start, 74, 1, CHANGE, -1) in activation and
            (start, 74, 1, COMPORT, -1) in activation
            and any(start < t <= release and (uid, r, name, v) == (74, 2, "eCond_JustPressedBut", 0)
                    for t, uid, r, name, v in calls), "Missing native THX start or Enter suppression")
    speaker = edges[73]
    if release <= end:
        ordered(release, 74, 3, (COMPORT, -1))
        if speaker[-2:] == [(release, 2, 1), (release, 1, 2)]:
            speaker = speaker[:-2]
    require([e[1:] for e in speaker] == [(1, 2)] + [(2, 3), (3, 2)]*10,
            "Missing ten native English captions")
    intervals = [(a[0], b[0]) for a, b in zip(speaker[1::2], speaker[2::2])]
    require(len(answers) == 2 and start <= intervals[0][0] and intervals[-1][1] <= signal
            and all(a < b and ("eFunc_TextAffiche", -1) in ops[a, 73, 1] for a, b in intervals)
            and all(a[1] < b[0] for a, b in zip(intervals, intervals[1:]))
            and all(a < t < b for t, (a, b) in zip(answers, intervals[7:9])),
            "Expected held-action replies only in captions 257 and 258")
    waits = [t for t, uid, r, name, v in calls if (uid, r, name, v) == (73, 1, HELD, 0)]
    require(waits and all(intervals[7][0] < t < answers[0] for t in waits), "Missing first held wait")
    for i, t in zip((7, 8), answers):
        events = iter(row for row in calls if t <= row[0] <= intervals[i+1][0])
        require((t, 73, 1, HELD, 1) in events and
                any(u <= intervals[i][1] and row == [73, 2, CHANGE, -1] for u, *row in events)
                and any(row == [74, 3, BIT, 1] for _, *row in events)
                and any(row == [74, 3, CHANGE, -1] for _, *row in events), "Missing subtitle handshake")
    ordered(signal, 74, 3, (SEND, -1), expected[4][2:])
    # #75 I2r1 reads and clears its mailbox, then compares 1..8,99.
    # P86 dispatch is logged BEFORE the P96 post-guards, pre-native marker.
    mail = [("eFunc_GetHitPointsMax", -1), ("eCond_Different", 1), (SEND, -1)]
    no, yes = ("eCond_Equal", 0), ("eCond_Equal", 1)
    # On first activation #75 can clear its initial max HP via branch 3.
    # Only the complete I1 -> I2 dispatch, before any #74 plan, is exempt.
    init = edges[75][0][0]
    initial = [row for row in calls if row[1] == 75 and row[0] <= init]
    if initial:
        bootstrap = [("eProc_ActChangeSpoFlag", -1), (CHANGE, -1), (COMPORT, -1)]
        bootstrap += mail + [no, no, yes, ("eProc_ChangeAction", -1)]
        first = calls.index(initial[0])
        require(init < start and initial == [(init, 75, 1, *op) for op in bootstrap]
                and calls[first:first+len(initial)] == initial
                and messages[:1] == [init]
                and not any(t < start and uid == 74 and op == SEND for t, uid, _, op, _ in calls),
                "Wrong #75 bootstrap")
        messages = messages[1:]
    require(len(messages) == 9 and start <= messages[0] and messages[-1] == end and
            messages[6] <= answers[0] < answers[1] < messages[7] and
            all(a < b for a, b in zip(messages, messages[1:])), "Incomplete #75 signal sequence")
    deliveries = iter(calls)
    for i, t in enumerate(messages[:-1]):
        seq = ops[t, 75, 1]
        # Plans 20350/51 also address #79. Only count a delivery after
        # #75 has selected its own matching branch and changed its action.
        require(seq[:4+i] == mail + [no]*i + [yes] and
                any(start <= u <= t and u >= t-1 and row == [74, 3, SEND, -1] for u, *row in deliveries)
                and (t, 75, 1, *mail[0]) in deliveries, f"Wrong #75 signal {i+1}")
        if i == 0:
            ordered(t, 75, 1, yes, ("eCond_IsValidObject", 1), ("eProc_KillPerso", -1),
                    ("eProc_ChangeAction", -1))
        else:
            require(seq[4+i:] == [("eProc_ChangeAction", -1)], f"Missing #75 action {i+1}")
    require(ops[end, 75, 1] == mail + [no]*8 + [yes, (WRITE, -1), (WRITE, -1),
            ("eProc_SetHitPointsInit", -1), ("eFunc_GetHitPoints", -1), (MAP_CALL, -1), expected[-1][2:]]
            and calls.index(markers[4]) < calls.index((end, 75, 1, *mail[0])),
            "Missing native #75 signal 99, World writes, HP save or map dispatch")
    writes = [(t, r) for t, uid, r, op, _ in calls if uid == 74 and op == WRITE]
    require(not writes or len(writes) == 1 and writes[0][1] == 1 and release <= writes[0][0] <= end,
            "Unexpected THX grant")
    return dict(opening=entry[1][0], hit=hit, cage=cage, escort=escort, guard=dead, gate=gate, scene=start, wait=waits[0],
                answers=answers, messages=messages, signal=signal, dispatch=end,
                grant=writes[0][0] if writes else end, release=release if release <= end else None)


def switch_flight(trace, positions, keys, lease, retired, hit):
    """Pool serials and shot serials differ; join by slot and first PLACE tick."""
    shots = {}
    for kind, level, stamp, event, slot, serial, parent, seat, owner, flag, family, model in rows(
            trace.parent/"shot.log"):
        if level != MAP or (family, model) != MODEL or event != "ALLOC" or parent != "0":
            continue
        t = int(stamp)
        if retired < t <= hit and hit-t <= 120 and math.dist(positions[t], RANGE) < 5.5:
            require(kind == "SHOT" and (seat, int(owner), flag) == ("2", lease, "1") and int(serial) > 0
                    and (slot, t) not in shots and any(keys[k] & FIRE for k in range(max(t-20, retired), t+1)),
                    "Unbound switch projectile")
            shots[slot, t] = serial
    active, pending = {}, []
    for tag, visit_id, *r in rows(trace.with_suffix(".pool.log")):
        key = visit_id, r[0] if r else None
        if tag == "SPAWN" and tuple(r[2:]) == MODEL:
            active[key] = r[1], []
        elif tag == "PLACE" and key in active:
            pending.append((*active[key], tuple(map(float, r[2:]))))
        elif tag == "RETIRE":
            active.pop(key, None)
        elif tag == "END":
            active.clear()
            pending.clear()
        elif tag == "FRAME":
            t = int(r[0])
            if t > hit:
                break
            for slot, path, xyz in pending:
                path.append((t, xyz))
                birth, origin = path[0]
                if ((slot, birth) in shots and hit-t <= 10 and math.dist(xyz, SWITCH) < 5
                        and math.dist(origin, positions[birth]) < 5 and len(path) >= 2
                        and all(b == a+1 and math.dist(p, q) < 2 for (a, p), (b, q) in zip(path, path[1:]))):
                    return dict(launch=birth, near=t, slot=slot, serial=shots[slot, birth])
            pending.clear()
    raise ValueError("Missing physical P2 flight to #23")


def gameplay(trace, frames, proof):
    """Cross-check the script against the physical route, not pilot state."""
    hit, cage, escort, dead, gate, scene, end = (proof[k] for k in
        ("hit", "cage", "escort", "guard", "gate", "scene", "dispatch"))
    positions, guards, trail, keys = {}, {31: [], 32: []}, [], {}
    for t, f in frames.items():
        health = hp(f)
        require(f["OWNERS"] == ["1", "2", "3", "4"] and f["LIFE"] == ["0"]*5 and
                f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and
                all(0 < health[i] <= health[i+4] for i in range(4)), f"Party interrupted at {t}")
        require(t == end or {"FLAGS", "CELLS"} <= f.keys(), f"Missing World at {t}")
        if "CELLS" in f:
            cells = f["CELLS"]
            require(has(cells, 978) == (t >= end) and has(cells, 1143) == (t >= proof["grant"]),
                    f"Early or lost power/message flag at {t}")
            if t <= cage:
                require(has(cells, 958) == (t == cage), f"Wrong initial cage rise at {t}")
        if t > end:
            require(not any(map(int, f["KEYS"][:4])) and f["SCENE"] == f["EGATE"] == ["0"],
                    "Non-neutral arrival")
            continue
        require(f["SCENE"] == [str(int(scene <= t < (proof["release"] or end+1)))],
                f"Wrong movie token at {t}")
        positions[t] = pose(f)[1]
        keys[t] = int(f["KEYS"][1])
        require(f["EGATE"] == ["0"] and not any(int(f["KEYS"][i]) for i in (0, 2, 3)) and
                (t <= scene or not keys[t]), f"Competing input at {t}")
        for uid, (state, life, xyz) in actors(f).items():
            if uid in guards:
                guards[uid].append((t, state, life))
            elif state == 4 and escort <= t <= gate:
                trail.append((t, xyz))
    require(math.dist(positions[1], SPAWN) < 3 and any(math.dist(positions[t], FINISH) < 20 for t in (gate-1, gate))
            and all(math.dist(positions[t-1], positions[t]) < 4 for t in range(proof["opening"]+1, gate))
            and any(keys[t] & 15 for t in range(proof["opening"], hit))
            and any(keys[t] & 15 for t in range(escort, dead)), "Missing P2 approach or route discontinuity")
    # Bind the live actor to its own native movement dispatch, even if a
    # mailbox sample looks correct but the clone never consumed the input.
    driven = {t for t in range(2, gate) if keys[t]}
    steps, leases = set(), set()
    for r in rows(trace.with_suffix(".movement.log")):
        if r[0] != "MOVE1" or r[2] != "2" or int(r[1]) not in driven:
            continue
        t = int(r[1])
        leases.add(int(r[3]))
        require(t not in steps and r[4] == MAP and int(r[5]) == int(r[7]) == keys[t] and not keys[t] & ~int(r[6])
                and math.dist(positions[t-1], tuple(map(float, r[11:]))) < .05,
                f"Wrong clone dispatch at {t}")
        steps.add(t)
    require(steps == driven and len(leases) == 1 and 0 < min(leases) < 2**64, "Missing P2 native movement dispatch")
    require(all(math.dist(a, b) < 4*(v-u) for (u, a), (v, b) in zip(trail, trail[1:])),
            "Discontinuous Globox escort")
    track = iter(trail)
    for landmark, radius in ((GLOBOX, 6), ((16730, -3313, -18552), 12),
                             ((16728, -3375, -18582), 18), ((16783, -3393, -18568), 18)):
        require(any(math.dist(xyz, landmark) < radius for _, xyz in track),
                f"Globox escort not observed near {landmark}")
        if landmark != GLOBOX:
            require(any(math.dist(positions[t], landmark) < radius+6 for t in range(escort, dead)),
                    f"P2 missed escort landmark {landmark}")
    contacts, writes = defaultdict(list), {}
    for kind, level, stamp, uid, family, model, event, priority, owner, allowed in rows(trace.with_suffix(".impact.log")):
        require(kind == "IMPACT" and level == MAP, "Mixed impact visits")
        if uid in ("31", "32") and (family, model, priority, owner, allowed) == ("21", "30", "10", "2", "1"):
            t = int(stamp)
            if event == "WRITE":
                writes[uid] = t
            elif event == "READ" and uid in writes and 0 <= t-writes[uid] <= 10:
                contacts[int(uid)].append(t)
    retired = {}
    for uid, history in guards.items():
        retired[uid] = next((t for t, state, _ in history if state == 1), None)
        at = retired[uid]
        require(at and (at <= hit if uid == 31 else at == dead)
                and any(state == 4 and life > 0 and t < at for t, state, life in history)
                and all(state == 1 for t, state, _ in history if t >= at)
                and any((proof["opening"] if uid == 31 else escort) <= t <= at
                        and any(keys[k] & FIRE for k in range(max(1, t-120), t+1)) for t in contacts[uid]),
                f"Missing live P2 impact and retirement #{uid}")
    # #23 isn't a registered replay switch. Attribute only an actual direct
    # projectile launch in the enabled volume, not an invented SWRITE.
    flight = switch_flight(trace, positions, keys, leases.pop(), retired[31], hit)
    return retired, flight


def ballots(folder, statuses, sent, proof):
    start, answer = proof["scene"], proof["answers"][0]
    expected = [(1, 15, mask) for mask in VOTE_MASKS]
    if not proof["release"] and statuses[-1:] == [(proof["dispatch"], 1, 15, 0)]:
        statuses = statuses[:-1]  # possible reset between EXIT and next LEVEL
    decisions = list(rows(folder/"accepted.log"))
    require([s[1:] for s in statuses] == expected and statuses[0][0] >= start and len(decisions) == 4,
            "Missing four ordered party votes")
    for seat, (tag, *fields) in enumerate(decisions, 1):
        last, tick, token, voter, generation, owner = map(int, fields)
        require(tag == "ACCEPT" and (token, voter, generation, owner) == (1, seat, seat, seat)
                and proof["wait"] <= tick
                and sent[seat] == [(tick, token)] and statuses[seat-1][0] < tick <= last <= statuses[seat][0],
                "Stale or reassigned movie vote")
    require(list(rows(folder/"dialogue.log")) == [[str(answer-1), "1", MAP, "15"]]
            and statuses[-1][0] <= answer-1, "Missing native vote consumption at first hold")


def peer(folder, seat, frames, levels_at, polls, commits, budget):
    """Reconcile received frames and sent controls independently of Pilot."""
    votes, sent, controls = [], [], {}
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=["1", "2", "3", "4"])
    stream = rows(folder/f"p{seat}.log")
    require(next(stream) == ["ID", str(seat)], "Wrong socket")
    last, first = 0, 1
    sampled = defaultdict(int)
    for t, f in frames.items():
        row = next(stream)
        level_seen = False
        while row[0] != "LIFE":
            kind, *args = row
            if kind == "LEVEL":
                require(not level_seen and args == levels_at.get(t), "Wrong LEVEL")
                level_seen, first = True, t
            elif kind == "VOTE":
                require(int(args[0]) == t-1, "Unpaired ballot")
                votes.append(tuple(map(int, args)))
            elif kind == "SKIP":
                require(int(args[0]) == t-1, "Unpaired SKIP")
                sent.append(tuple(map(int, args)))
            elif kind == "INPUTT":
                require(args == [str(len(controls)+1), "0", "0"], "Unexpected loading input")
                controls[len(controls)+1] = (0, 0)
            elif kind != "NAME":
                require(t == 1 and args == hello.pop(kind, None), "Unexpected roster or capability")
            row = next(stream)
        life = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(not hello and level_seen == (t in levels_at) and row == life_for_slot(life, seat).decode().split(),
                f"P{seat} missing LEVEL or LIFE at {t}")
        gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
        key = int(f["KEYS"][seat-1])
        if seq:
            src, mask, commit = commits[seat, seq]
            require(gen == seat and seq >= last and controls.get(seq) == (src, key) and mask == key
                    and first <= src <= commit < t <= src+45 and polls.get((t, seat)) == (seq, gen, key),
                    f"P{seat} unbound native input at {t}")
            last = seq
            sampled[first] += 1
        else:
            require(not key and not gen, "Unsampled input")
        for kind in ("CREDIT", "FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                     "ACTIVE", "SAMPLE", "STATE", "WORLD"):
            if kind in ("FLAGS", "CELLS") and kind not in f:
                continue
            want = ["15"] if kind == "ACTIVE" else [str(seq)] if kind == "SAMPLE" else f[kind]
            require(next(stream) == [kind, str(t), *want], f"P{seat} divergent {kind} at {t}")
        if t % 3 == 0 and t < budget:
            kind, n, mask, tick, axis = next(stream)
            require(kind == "INPUTT" and int(n) == len(controls)+1 and int(axis) == AXIS and int(tick) == t
                    and 0 <= int(mask) <= 63 and (not int(mask) or
                    seat == 2 and first == 1 and f["SCENE"] == f["EGATE"] == ["0"]),
                    "Wrong input source or non-neutral spectator")
            controls[int(n)] = (t, int(mask))
    require(next(stream, None) is None and sampled[1] >= (first-1)*.8 and sampled[first] >= 12
            and controls.get(1) == (0, 0)
            and all(controls.get(n) == (src, mask) for (slot, n), (src, mask, _) in commits.items()
                    if slot == seat), "Incomplete socket or unsent relay commit")
    return votes, sent


def entry(folder):
    game = committed(folder)
    info = host.recovery_report(folder/"campaign.json", game)
    require(game.level == MAP and game.previous == "GLob_30" and game.entry and
            len(game.entry) == 3 and game.entry[:2] == (210, 1) and game.visited[-1] == MAP and
            game.visited[0].lower() == "jail_10" and TARGET not in game.visited and
            info["selected"] == "entry" and info["entry"] == "primary" and not info["pending_ledger"]
            and info["tick"] is None, "Need a clean Story GLob_30 -> GLob_10 entry")
    raw = transfer(folder, game, None)
    require(not any(has(values(raw)[-45:], k) for k in (958, 1143, 978)), "Already rescued or opened")
    return game, raw


def save(folder, frames, end, mode, origin):
    initial, final = folder/"initial", folder/"final"
    updates = (final/"entry-update.log").read_text().splitlines()
    if mode == "direct":
        before = committed(initial)
        require(origin is None and (folder/DIRECT).is_file() and before.level == MAP and
                before.visited == (MAP,) and before.revision == 1 and before.entry is before.previous is None,
                "Direct launch cannot earn Story credit")
    else:
        require(mode == "entry" and not (folder/DIRECT).exists(), "Wrong origin")
        before, incoming = entry(initial)
        applied(updates[:6], MAP.lower(), incoming)
        require(frames[1]["CELLS"] == updates[5].split()[2:], "Wrong opening World")
        updates = updates[6:]
        require((folder/"checkpoint-state.entry").read_bytes() == incoming, "Wrong incoming World")
        if origin is not None:
            prior, raw = entry(origin)
            require(not any(p.name.lower().startswith("diagnostic-") or list(p.glob("DIAGNOSTIC*"))
                            for p in (folder, origin)) and folder.resolve() not in origin.resolve().parents
                    and prior.snapshot == before.snapshot and raw == incoming, "Unlinked Story origin")
            tick, *route = (origin/"exit-proof.txt").read_text().lower().split()
            require(route == ["glob_30", "glob_10", "0"] and
                    (origin/"transition-entry.txt").read_text().split() == [tick, *map(str, prior.entry)] and
                    (origin/"transition.txt").read_text().lower().split() == [tick, "glob_10"] and
                    transfer(origin, prior, int(tick)) ==
                    (origin/"checkpoint-state.exit").read_bytes(), "Missing prior natural exit")
            sources = [(path, v["boundary"]) for path in origin.glob("*.trace")
                       for v in parse_trace(path.read_bytes()) if v["level"] == "GLob_30" and v["boundary"]]
            require(len(sources) == 1, "Ambiguous GLob_30 source")
            path, boundary = sources[0]
            require(boundary["event"] == "EXIT" and boundary["tick"] == int(tick)
                    and not boundary["group"] and boundary["target"].lower() == MAP.lower(),
                    "Missing prior native EXIT")
            calls = [r for r in rows(path.with_suffix(".trace.ai")) if r[4].startswith(MAP_CALL)]
            require(len(calls) == 1 and calls[0][:3] == ["GLob_30", tick, "46"]
                    and calls[0][4:] == [MAP_CALL, "-1"], "Missing prior #46 fade dispatch")
    game = committed(folder)
    at, *fields = map(int, (folder/"transition-entry.txt").read_text().split())
    require(at == end and len(fields) == 3 and tuple(fields) == game.entry
            and game.level == TARGET and game.previous == MAP and game.campaign_id == before.campaign_id
            and game.revision == before.revision+1 and game.visited == before.visited+(TARGET,)
            and (folder/"exit-proof.txt").read_text().lower().split() == [str(end), "glob_10", "glob_20", "0"]
            and (folder/"transition.txt").read_text().lower().split() == [str(end), "glob_20"],
            "Uncommitted GLob_20 transfer")
    raw = transfer(folder, game, end)
    info = host.recovery_report(folder/"campaign.json", game)
    require(info.get("entry") == "primary" and not info["pending_ledger"] and
            raw == (folder/"checkpoint-state.exit").read_bytes() == (final/"checkpoint-state.entry").read_bytes()
            and all(has(values(raw)[-45:], k) for k in (1143, 978)), "Missing committed 1143 + 978")
    applied(updates, TARGET.lower(), raw)
    require(frames[end+1]["CELLS"] == updates[5].split()[2:] and hp(frames[end])[:4] == hp(frames[end+1])[:4],
            "Arrival changed World or party HP")
    events = [r for r in rows(final/"checkpoint.log")
              if r[0] in ("ENTRY", "RESTORE", "REJECT", "REVISIT", "PREVIEW")]
    require(events == ([["ENTRY", MAP, "PLAYER"]] if mode == "entry" else []) +
            [["ENTRY", TARGET, "PLAYER"]], "Unexpected native restore path")
    return before, game


def approach_report(trace, frames, end, calls):
    """First attempt only. Separate movement, allocation and native polling."""
    death = next((r for r in rows(trace.with_suffix(".life.log")) if r[0] == "DEATH"), None)
    stop = min(end, int(death[1])) if death else end
    checks = [v for t, uid, _, op, v in calls if t <= stop and uid == 23 and op == HIT]
    result = dict(through=stop, death=death, last_support=None, hp_loss=None, guard=None,
                  fire_steps=0, first_fire=None, p2_allocations=None,
                  switch_polls=len(checks), switch_positive=checks.count(1))
    result["p2_hp"] = changes((t, hp(f)[1]) for t, f in frames.items() if t <= stop)
    result["closest_controller"] = min((math.dist(pose(f)[1], RANGE), t)
                                       for t, f in frames.items() if t <= stop)
    guard_history = []
    for t, f in frames.items():
        if t > stop:
            break
        p = pose(f)[1]
        if t > 1 and not result["hp_loss"] and hp(f)[1] < hp(frames[t-1])[1]:
            result["hp_loss"] = t, hp(f)[1], p
        guard = actors(f).get(31)
        if guard:
            result["guard"] = (t, *guard)
            guard_history.append((t, guard[:2]))
    result["guard_changes"] = changes(guard_history)
    movement = trace.with_suffix(".movement.log")
    if movement.is_file():
        for r in rows(movement):
            if r[0] != "MOVE1" or r[2] != "2" or r[4] != MAP or int(r[1]) > stop:
                continue
            # MOVE1 is sampled at the beginning of the step, before WORLD.
            point = int(r[1]), tuple(map(float, r[11:]))
            if int(r[9]) & 1:
                result["last_support"] = point
            if int(r[7]) & FIRE:
                result["fire_steps"] += 1
                if not result["first_fire"]:
                    result["first_fire"] = (*point, int(r[10]) >> 16)
    shots = trace.parent/"shot.log"
    if shots.is_file():
        launches = [(int(r[4]), int(r[2])) for r in rows(shots) if r[:2] == ["SHOT", MAP]
                    and int(r[2]) <= stop and r[3] == "ALLOC" and r[6:8] == ["0", "2"]
                    and r[9] == "1" and tuple(r[10:]) == MODEL]
        result["p2_allocations"] = len(launches)
        result["in_volume"] = [t for _, t in launches if math.dist(pose(frames[t])[1], RANGE) < 5.5]
        # Advisory distances only. Only switch_flight + native can establish
        # the lease, continuous flight and real switch hit in a complete run.
        if launches and list(trace.parent.glob("*.pool.log")) == [trace.with_suffix(".pool.log")]:
            tracks = trajectories(trace.parent)
            result["tracked"] = sum(k in tracks for k in launches)
            mast_shots = [k for k in launches if math.dist(pose(frames[k[1]])[1], glob_mast.TARGET) < 16]
            result["mast_launches"] = [t for _, t in mast_shots]
            result["closest_upright_mast"] = min(
                ((math.dist(xyz, glob_mast.TARGET), k[1], t)
                 for k in mast_shots for t, xyz in tracks.get(k, []) if t <= stop), default=None)
            result["closest_switch"] = min(((math.dist(xyz, SWITCH), k[1], t)
                                            for k in launches for t, xyz in tracks.get(k, []) if t <= stop),
                                           default=None)
    impact = trace.with_suffix(".impact.log")
    if impact.is_file():
        events = defaultdict(set)
        for r in rows(impact):
            if (r[:2] == ["IMPACT", MAP] and int(r[2]) <= stop and r[3:6] == ["31", "21", "30"]
                    and r[7:] == ["10", "2", "1"]):
                events[r[6]].add(int(r[2]))
        result["guard_impact_ticks"] = {name: sorted(ticks) for name, ticks in events.items()}
    return result


def inspect(folder, earned_from=None):
    folder = Path(folder)
    report = dict(passed=False, earned=False, status="partial diagnostic")
    try:
        paths = sorted(folder.glob("*.trace"))
        require(paths, "No native visit")
        raw = paths[0].read_bytes()
        first, = parse_trace(raw)
        boundary = report["boundary"] = first["boundary"]
        report["edges"] = [(t, key[1], *key[5:]) for _, t, key in first["rows"]
                           if key[1] in CAST and not key[4]][:100]
        report["obstacles"] = glob_mast.obstacles(first["rows"])
        calls = list(ai(paths[0]))
        report["observed"] = [c for c in calls if c[3].startswith(("GLOB_", MAP_CALL))
                              or c[3] == HELD and c[4]]
        frames = host_frames(folder)
        end = boundary["tick"] if boundary else max(int(r[1]) for r in rows(paths[0].with_suffix(".interaction.log"))
                                                   if r[0] == "LEVEL")
        report.update(ticks=len(frames), last_p2=pose(frames[end])[1],
                      scenes=changes((t, f["SCENE"][0]) for t, f in frames.items()),
                      first_set={k: next((t for t, f in frames.items() if "CELLS" in f and has(f["CELLS"], k)),
                                         None) for k in (958, 1143, 978)})
        if not boundary:
            report["approach"] = approach_report(paths[0], frames, end, calls)
        first = visit(paths[0], MAP, 1, end)
        report["native"] = proof = native(first, calls, end)
        require(boundary and boundary["event"] == "EXIT" and boundary["target"].lower() == "glob_20"
                and not boundary["group"] and len(paths) == 2 and len(frames)-end >= ARRIVAL,
                "Request alone: need native EXIT and a sustained GLob_20 visit")
        arrival = visit(paths[1], TARGET, end+1, len(frames))
        require(not arrival["boundary"] and not any((folder/"final"/name).exists() for name in
                ("transition.txt", "restore.txt", "wipe.txt", "campaign-rules-error.txt")), "Extra visit or restore")
        report["retired"], report["switch_flight"] = gameplay(paths[0], frames, proof)
        meta = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
        require(meta["files"] == inventory(folder) and meta["watch"] == WATCH and meta["rules"] == digest(RULES)
                and meta["sna"] == DIGESTS[SNA] and meta["fix"] == KNOWN["Fix.sna"]
                and re.fullmatch("[0-9a-f]{64}", meta["host"]) and len(frames) <= meta["budget"] <= 36000,
                "Changed or invalid capture")
        before, game = save(folder, frames, end, meta["mode"], earned_from)
        polls = mailboxes(folder, len(frames), complete=True)
        commits = relay_samples(folder, frames[1]["OWNERS"])
        statuses, sent = None, {}
        levels_at = {1: ["1", MAP, *map(str, before.entry or ())], end+1: [str(end+1), TARGET, *map(str, game.entry)]}
        for seat in SEATS:
            votes, sent[seat] = peer(folder, seat, frames, levels_at, polls, commits, meta["budget"])
            require(statuses is None or statuses == votes, "Divergent party vote")
            statuses = votes
        ballots(folder, statuses, sent, proof)
        require(proof["release"] is not None, "Native transfer observed without #74 I4 -> I2 release")
        earned = earned_from is not None
        report.update(passed=True, earned=earned, status="earned rescue" if earned else "verified diagnostic",
                      revision=game.revision, arrival=end+1, peers=4)
    except (OSError, ValueError, IndexError, KeyError, TypeError, StopIteration, RuntimeError, OverflowError) as exc:
        report["incomplete"] = f"{type(exc).__name__}: {exc}"
    return report


def audit(folder, earned_from=None):
    result = inspect(folder, earned_from)
    require(result["passed"], result.get("incomplete"))
    return result


class Wait:
    """Wait for a complete negative #73 poll before sending the first ballot."""
    def __init__(self):
        self.offset = 0

    def pending(self, path, through, observe=None):
        pending = False
        with path.open("rb") as source:
            source.seek(self.offset)
            for raw in source:
                if not raw.endswith(b"\n"):
                    break
                level, tick, *op = raw.split()
                tick = int(tick)
                if tick > through:
                    break
                self.offset += len(raw)
                if level == b"GLob_10":
                    if observe:
                        observe(tick, op)
                    if op[:3] == [b"73", b"1", b"eCond_PressedBut"]:
                        pending = tick >= through-6 and op[3:] == [b"0"]
        return pending


class Movie:
    """One ordered ballot per seat. Only P1 tails the native movie."""
    def __init__(self, seat):
        self.seat = seat
        self.start = self.last = self.watch = None
        self.reader = Wait()
        self.opened = self.closed = self.actions = 0
        self.votes = 0
        self.stamp = 0
        self.sent = self.stalled = self.invalid = False

    def status(self, stamp, token, roster, mask):
        if self.sent or self.invalid:
            return
        if (self.votes >= self.seat or self.start is None or stamp < self.start or stamp <= self.stamp or
                (token, roster, mask) != (1, 15, VOTE_MASKS[self.votes])):
            self.invalid = True
            return
        self.stamp = stamp
        self.votes += 1

    def observe(self, tick, op):
        if tick < self.start:
            return  # #75's I1 bootstrap is not plan 1
        if op == [b"73", b"1", b"eProc_ChangeMyComport", b"-1"]:
            self.opened += 1
            self.last = tick
        elif op == [b"73", b"2", b"eProc_ChangeMyComport", b"-1"]:
            self.closed += 1
            self.last = tick
        elif op == [b"75", b"1", b"eProc_ChangeAction", b"-1"]:
            self.actions += 1
            self.last = tick
        elif op[:3] == [b"73", b"1", b"eCond_PressedBut"]:
            if op[3:] != [b"0"] or (self.opened, self.closed, self.actions) != (8, 7, 7):
                self.invalid = True
        elif op == [b"74", b"3", b"eFunc_TextAffiche", b"-1"] and tick-self.last >= 960:
            # Longer than the entire three-pause plan 20348. Only a
            # continuing native clock can time out a pre-prompt stall.
            self.stalled = True

    def prompt(self, t, folder):
        if self.watch is None:
            paths = list(folder.glob("*.trace.ai"))
            if len(paths) != 1:
                return False
            self.watch, = paths
        pending = self.reader.pending(self.watch, t, self.observe)
        return pending and (self.opened, self.closed, self.actions) == (8, 7, 7)

    def vote(self, t, frame, folder):
        if self.sent or self.invalid or self.stalled:
            return False
        if frame["SCENE"] != ["1"]:
            self.invalid = self.start is not None
            return False
        if self.start is None:
            self.start = self.last = t
        if (frame["LIFE"][0] != "0" or frame["EGATE"] != ["0"] or
                frame["ACTIVE"] != ["15"] or t > self.start and any(map(int, frame["KEYS"][:4]))):
            self.invalid = True
            return False
        if self.votes != self.seat or t <= self.stamp:
            return False
        if self.seat == 1:
            if not self.prompt(t, folder) or self.stalled or self.invalid:
                return False
        elif t-self.stamp > 45:
            return False
        self.sent = True
        return True


async def stream(client, work, folder, budget):
    seat = client.slot
    pilot, movie = Pilot(), Movie(seat)
    level = None
    stopping = False
    with (folder/f"p{seat}.log").open("xb") as out:
        out.write(f"ID {seat}\n".encode())
        client.writer.write(SUBSCRIBE+b"VOTES\n")

        async def send(t=0, mask=0):
            client.seq += 1
            axis = f" {AXIS}" if t else ""
            line = f"INPUTT {client.seq} {mask} {t}{axis}\n".encode()
            client.writer.write(line)
            out.write(line)
            await client.writer.drain()

        await send()
        frame = {}
        while True:
            try:
                raw = await client._line() if frame else await asyncio.wait_for(client._line(), .2)
            except asyncio.TimeoutError:
                # The host can take several heartbeats to close after its
                # last WORLD. Keep the peer journal strictly paired to EOF.
                if not stopping:
                    await send()
                continue
            if not raw:
                break
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            if kind == "LEVEL":
                level, first = fields[0], int(number)
            elif kind == "VOTE":
                movie.status(*map(int, [number, *fields]))
            elif kind == "LIFE" or frame:
                frame[kind] = fields
            if kind != "WORLD":
                continue
            t = int(number)
            if t % 3 == 0 and t < budget:
                await send(t, pilot.command(t, frame) if level == MAP and seat == 2 else 0)
            if not stopping and level == MAP and t < budget and movie.vote(t, frame, folder):
                line = f"SKIP {t} 1\n".encode()
                client.writer.write(line)
                out.write(line)
                await client.writer.drain()
            if not stopping and (t >= budget or level == TARGET and t-first+1 >= ARRIVAL or
                                 frame["LIFE"][0] != "0" or movie.stalled):
                stopping = True
                if seat == 1 and t < budget:
                    if movie.stalled:
                        print(f"GLob_10 pre-vote stall: #73 {movie.opened}/{movie.closed}, "
                              f"#75 actions {movie.actions}, last progress {movie.last}", flush=True)
                    (work/"stop").touch()
            frame = {}
    if seat == 2:
        state = vars(pilot).copy()
        if not math.isfinite(pilot.best):
            state["best"] = None
        (folder/"pilot.json").write_text(json.dumps(state, indent=2, allow_nan=False))


async def session(work, folder, budget):
    args = host.parse_args(["--level", MAP, "--players", "4", "--capacity", "4", "--bind", "127.0.0.1",
                            "--port", "0", "--frames", str(budget), "--pause-budget", "0",
                            "--campaign", str(folder/"campaign.json"), "--trace-dir", str(folder), "--record-world"])
    initial = folder/"initial"
    initial.mkdir()
    next_map = host.next_map

    def ready(port):
        copy_campaign(folder, initial)
        args.port = port

    def departure(box, *params):
        preserve(box, folder)
        if (box/"skip-applied.txt").exists():
            shutil.copyfile(box/"skip-applied.txt", folder/"dialogue.log")
        return next_map(box, *params)

    args.on_ready = ready
    closed, peers, tasks = asyncio.Event(), [], []
    with host.campaign_writer(args.campaign), patch.object(host, "next_map", departure), \
            (folder/"accepted.log").open("x") as log, observe_votes(log):
        server = asyncio.create_task(host.session(work, args, closed))
        try:
            while not args.port:
                if server.done():
                    await server
                    raise ValueError("Host stopped before listen")
                await asyncio.sleep(.02)
            for seat in SEATS:
                client = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
                peers.append(client)
                require(client.slot == seat and client.token, "Wrong claim")
            tasks = [asyncio.create_task(stream(c, work, folder, budget)) for c in peers]
            await asyncio.gather(server, *tasks)
        finally:
            closed.set()
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)
            await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)
            await server


def record(origin, budget):
    require(180 <= budget <= 36000, "Use 180..36000 ticks")
    base = levels()
    fixed_script(read_level(base, "Fix.sna"))
    glob_script(read_level(base, SNA, DIGESTS))
    meta = dict(mode="entry" if origin else "direct", budget=budget, host=digest(HOST),
                watch=WATCH, sna=DIGESTS[SNA], fix=KNOWN["Fix.sna"], rules=digest(RULES))
    root = ROOT/"buildlogs/evidence"
    root.mkdir(exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="glob-entry-" if origin else "diagnostic-glob-", dir=root))
    print("Evidence", folder, flush=True)
    if origin:
        before, raw = entry(origin)
        copy_campaign(origin, folder)
        staged, incoming = entry(folder)
        require(before.snapshot == staged.snapshot and incoming == raw, "Changed entry during copy")
    else:
        (folder/DIRECT).write_text("Direct GLob_10 start; diagnostic only.\n")
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-glob-") as tmp:
        work, final = Path(tmp), folder/"final"
        clean.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder), OSO_AI_WATCH=WATCH,
                     OSO_SHOT_LOG=str(folder/"shot.log"), OSO_ENTRY_TRACE="1")
        try:
            with patch.dict(os.environ, clean, clear=True):
                asyncio.run(asyncio.wait_for(session(work, folder, budget), 180+budget/15))
        finally:
            preserve(work, final)
            for name in ("entry-update.log", "skip-applied.txt"):
                if (work/name).is_file():
                    shutil.copyfile(work/name, final/name)
    require(meta["host"] == digest(HOST) and meta["rules"] == digest(RULES), "Changed host or rules")
    meta["files"] = inventory(folder)
    (folder/"handoff.json").write_text(json.dumps(meta, indent=2))
    return folder


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--inspect", type=Path)
    mode.add_argument("--audit", type=Path)
    mode.add_argument("--record", action="store_true")
    start = cli.add_mutually_exclusive_group()
    start.add_argument("--direct", action="store_true")
    start.add_argument("--from-entry", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--earned-from", type=Path)
    args = cli.parse_args(argv)
    if args.record != bool(args.direct or args.from_entry) or args.ticks is not None and not args.record:
        cli.error("--record requires --direct or --from-entry; input options are record-only")
    if args.earned_from and not args.audit:
        cli.error("--earned-from requires --audit")
    folder = args.inspect or args.audit
    if args.record:
        folder = record(args.from_entry, 18000 if args.ticks is None else args.ticks)
    result = inspect(folder, args.earned_from)
    print(json.dumps(result, indent=2))
    return 0 if args.inspect or result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
