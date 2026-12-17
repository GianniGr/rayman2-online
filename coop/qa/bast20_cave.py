"""Earned Bast_20 continuation. One primary CP2 per attempt.

python -B -m qa.bast20_cave --audit-source buildlogs/evidence/bast20-route-87ox0l3h
python -B -m qa.bast20_cave --route buildlogs/evidence/bast20-route-87ox0l3h
python -B -m qa.bast20_cave --audit buildlogs/evidence/bast20-cave-...

Only --route starts a host. Feed a successful cave directory to --route for
the next leg: #110 -> #75 -> #99 -> #76 -> #107 / Bast_22.
"""
import argparse
import asyncio
import hashlib
import json
import math
import os
import tempfile
from contextlib import nullcontext
from dataclasses import replace
from functools import partial
from pathlib import Path
from unittest.mock import patch

from abilities.early_route import DOWN, FIRE, JUMP, LEFT, RIGHT, UP
from campaign.compile_events import parse_trace
from campaign.hub_resume_probe import DestinationControls
from net import checkpoints as cp, host
from qa import bast20_route as bast, hub_destination as hub, learn30_exit as exit30
from qa import learn30_route as route, learn31_lake as lake, learn31_route as wall, marker_receipt
from qa.controls_live import IDLE, ROOT, check
from qa.parallel_live import HOST, host_hash


MAP, LEVEL, TARGET = bast.MAP, bast.LEVEL, "bast_22"
SOURCE = "bast20-route-bdkqc7vw"
R19 = "bast20-route-87ox0l3h"
# Campaign sidecars, manifest and shared journal. Both resume the #110
# primary; the later landing in R19 is not a second checkpoint.
ORIGINALS = {
    SOURCE: ("a974ba3078778eab2826c56092b2ea3ab28dffcd542e1e034f3b0fea48507baa",
             "efec72c5df24fae7cea47293d7337a898c877c74a16fe52999acff533ad8bb43",
             "6a0d523960aca46b4c94f32402e6c7c7eeb1169989fe87f2aeb07336935f741b"),
    R19: ("4c4742f961603d9d26f25fb9400c5f54957ebf2ca120a75940e7ba2fd3a5062c",
          "9017f02d4a8d776122791dc78cadeb7c2975287b54efcb32aaa05eeb99feb651",
          "7d4b019019a9e3c819c11ad6622926773a72477fc0a07126bc8fa66235dfb02b"),
}
# The only revision-3 primaries eligible to start a later revision.
# Pin the same three inputs as #110, in addition to recursive replay.
R20 = {
    "bast20-cave-9uoe8n2d": ("4ecc2522d6bbf675860811a8591523d6bcd2a9e996e8b81bfdbc4067dd35971e",
                            "6f7b5eaaa8bdf5bf573ac5acd45893e8960880a9462b16904fb641d8fc385faa",
                            "ce3a35f0164dd5837b820b82f393ea472c5baf5adce26ef0436f73f65567395c"),
    "bast20-cave-o7v12r6w": ("a266845a8aab250b1689dd36428c7b288e451cbebfee900b495462cbb15e4f1f",
                            "27ec276bc423bafeb7eed496661259022312b62f346815f82edf8fac569e52de",
                            "ec62f1f76ac1ec3bf0e04e94375e35bedf8652fc4944558d6b35c96cb6056540"),
}
R21 = "bast20-cave-66n1xaeb"
SAVE76 = ("b6b9b137f0744ccc5bc41b0ff1f575b9bb97915144bb61b04152ff12718945e3",
          "92a124b8769ec5b2aa2135cc63af13865ff831a31890d1b5c2013636123337bd",
          "caa71fe02dd172b4316aaf9ee600919b5e5ee1d70d480724795cc003ce4db453")
REVISION = 16
REVISIONS = tuple(range(1, REVISION+1))
# R19 entered range at 761 and first steered off #110 at 867. A CP2
# starts inside range; use the beginning of the uninterrupted release.
RANGE_HOLD = 106
MARKERS = {110: bast.CHECKPOINT, 75: (48.32756, 43.20702, -79.86247),
           99: (60.44029, -32.94944, -79.51523), 76: (97.33405, -23.62263, 2.64831)}
PORTAL, RADIUS = (76.07986, -83.94283, -9.99660), 21
NEXT = {110: 75, 75: 99, 99: 76, 76: 107}
WATCH = {110: bast.WATCH, 75: route.ai_watch(20, 75, 99, 69, 111),
         99: route.ai_watch(20, 99, 76, 42, 22, 50, 55, 117),
         76: route.ai_watch(115, 58, 116, 32, 43, 108, 21, 107)}
GUIDE_WORD, GUIDE_BIT = divmod(1178-1, 32)

# Floor targets, not marker root heights. At #75 the root is ~1.1 above
# the platform. Touch down north of the sphere for the rearmed walk-in.
CAVE = (("lip", 48.8, 50.1, -79.9), ("island", 49.0, 44.95, -81.04),
        ("save75", 48.33, 43.21, -80.94))
# 0x83e88: quads 92,84, rock 32,42, rock 58,68,76,100; then 0x8a090.
# Each run-up is on the *departure* surface. The two curtains at 0x89388
# hang down over the last gaps. Go east of the low second edge in flight.
PADS = (("launch1", 49.7, 40.94, -80.8), ("slab1", 53, 32.5, -80.26),
        ("launch2", 52, 31.4, -80.18), ("rock1", 47.8, 23.8, -81.7),
        ("launch3", 48.8, 22.65, -81.57), ("slab2", 53.2, 15.55, -80.4),
        ("launch4", 52.15, 14.8, -80.3), ("rock2", 49.15, 7.7, -81.68),
        ("launch5", 49.25, 6.35, -81.62), ("slab3", 49.36, -2, -79.85),
        ("launch6", 49.1, -3.8, -79.89), ("slab4", 52.15, -11.55, -80.18),
        ("launch7", 51.75, -13.1, -80.15), ("slab5", 49.5, -19.3, -79.59),
        ("launch8", 51.8, -19.4, -79.43), ("bank", 59.3, -28.35, -79.56),
        ("save99", *MARKERS[99]))
# 0x40 wall: lower east apron, traverse west ABOVE the notch at -68,
# then climb the narrow strip. Jump right onto 0x8ea64 before firing.
TOWER = (("base", 60.7, -37.5, -79.51), ("grab", 60.7, -40.5, -76),
         ("notch", 59, -39.9, -64), ("west", 53.1, -39.4, -61.5),
         ("shaft", 50.1, -39, -55), ("crown", 50.4, -39, -5.3),
         ("loft", 57.8, -35.2, -3.82), ("aim42", 57.8, -32.9, -3.82),
         ("door", 67.7, -32.9, -3.82), ("turn", 69.5, -23.5, -3.82),
         ("ramp", 78.4, -23.5, -3.22), ("top", 91.2, -23.5, 2.52),
         ("save76", *MARKERS[76]))
# At X 52.54 the turning hand can catch the hanging edge at 54.41.
# Fix.sna M3 then sets absolute XY. Stay on the shaft line through
# takeoff: two units of reach + one radius + room for lateral drift.
LEGACY_TOWER = tuple(("crown", 52.85, -39, -5.3) if p[0] == "crown" else p for p in TOWER)
LOFT_MAX_X = 51.0
# High gallery returns ABOVE the entrance passage. The switch is on the
# upper side of the laser; return to the lower floor through the open well.
FORT = (("yard", 112, -23.5, 2.5), ("arch", 132.6, -23.55, 3.35),
        ("guard", 132.6, -37, 3), ("post", 140.6, -38, 3),
        ("guard81", 140.6, -50.7, 3), ("telescope", 143.85, -51.7, 6),
        ("extend", 143.8, -51.7, 18.5), ("sill", 136.35, -53.7, 17.7),
        ("threshold", 136.35, -56.45, 17.7), ("spring", 125, -61.2, 16.4),
        ("hall", 118, -61, 15.9), ("corner", 117, -45, 15.9),
        ("slide", 110, -41, 15.9), ("foot", 90, -41, 6.6),
        ("gallery", 83, -52, 5.6), ("gunner", 81, -62, 5.6),
        ("aim43", 71.4, -62.5, 5.6), ("well", 69.65, -52, -3.82),
        ("throat", 69.65, -58.85, -3.82), ("portal", 69.65, -67, -3.82))
# #79's three 0x40 faces overlap in Y -53.70..-49.74. Approach
# from the west, slightly south of centre for the narrow return sill.
LOWER79 = 176  # 68 retract + two 16-tick polls + 68 extend + margin
TELESCOPE = (("line79", 135.25, -52.25, 3.02), ("launch79", 139.0, -52.25, 3.02),
             ("telescope", 142.9, -52.25, 6), ("extend", 142.9, -52.45, 18.55))
COURSES = {110: CAVE, 75: PADS, 99: TOWER, 76: FORT}
LEAPS = {"island", "loft", "sill", *(p[0] for p in PADS[1::2])}
WALLS = {"notch", "west", "shaft", "crown", "extend"}
GROUND = (*wall.GROUND, 70)
# R10: a stationary release still travelled .545 west, with no change
# in Y. Keep the ceiling aim and the supported landing circle separate.
SILL_FOOT = (135.81, -53.7)
SPRING_LIP = (127.9737, -61.2, 16.8672)
# Brake before the south turn, then leave a separate north run-up.
GALLERY = (("line43", 71.65, -60.95, 5.61), ("aim43", 71.462, -63.5, 5.61),
           ("runup", 69.65, -64.25, 5.61))
GUARD27 = (76.1379, -66.2038, 5.743)


def spring_launch(previous, pos, clip):
    # R11: all seven #58 impulses began on 0x7d538. The four clip 127
    # damage recoveries only rose .100/tick, even when close to the mat.
    return (clip == 4 and abs(previous[2]-.0561) < .05
            and .34 < pos[2]-previous[2] < .50)


def on_ramp(pos):
    # 0x56c74 slopes down west from the opening to (122.895, 15.923).
    x, y, z = pos
    lip, centre, top = SPRING_LIP
    return (123.5 < x < 126.6 and abs(y-centre) < 1.2
            and abs(z-(top+.186*(x-lip))) < .12)


def over_sill(pos):
    # Ceiling release window, with >= .52 clearance to either
    # Y edge of the upper lip (0x5421c). R9 blocked at radius .218.
    _, x, y, _ = FORT[7]
    return math.dist(pos[:2], (x, y)) <= .25 and abs(pos[1]-y) <= .18


def driver(origin):
    # #58 I1 r1 0x1179db reads and launches literal Ray (0x1a22d8).
    # P1 starts from the actual fallback position P2 earned at #76.
    return 1 if origin == 76 else 2


def pinned(source, files, hashes):
    sidecars, manifest, frames = hashes
    return (hashlib.sha256(json.dumps(files, sort_keys=True).encode()).hexdigest() == sidecars
            and host_hash(source/"start.json") == manifest and host_hash(source/"frames.jsonl") == frames)


def original(source):
    check(source.name == source.resolve().name and source.name in ORIGINALS and not list(source.glob("DIAGNOSTIC-*")),
          "Expected earned #110")
    files = route.hashes(source)
    check(pinned(source, files, ORIGINALS[source.name]), "Changed #110 source")
    return files


def source_proof(source, depth=0, revision=REVISION):
    check(depth < len(NEXT) and not list(source.glob("DIAGNOSTIC-*")), "Invalid checkpoint ancestry")
    if source.name in ORIGINALS:
        files = original(source)
        proof = bast.audit(source)
        if source.name == SOURCE:
            check(proof["complete"] and not proof["onward"] and proof["marker_release"] == 829
                  and proof["checkpoint"]["checkpoint"] == 780, "Incomplete R18 #110")
        else:
            check(proof["complete"] and proof["onward"] and proof["pilot_revision"] == 2
                  and proof["checkpoint"]["checkpoint"] == 777 and proof["marker_release"] == 866
                  and proof["trapdoor"]["explosion"]["throw"] == 1180
                  and proof["trapdoor"]["landing"] == 1530, "Incomplete R19 #110 or trapdoor")
        origin = 110
    else:
        check(source.name.startswith("bast20-cave-") and source.name == source.resolve().name,
              "Use earned #110 or an earned cave checkpoint")
        files = route.hashes(source)
        proof = audit(source, depth+1)
        origin = proof["goal"]
        check(proof["complete"] and origin in (75, 99, 76), "Incomplete cave checkpoint")
        # A recorded #99 still replays from #75 under revision 3.
        # Check both pins even when the revision changes only at #99.
        if source.name in R20:
            check(revision in REVISIONS[2:] and proof["pilot_revision"] == 3 and origin in (75, 99)
                  and pinned(source, files, R20[source.name]), "Unexpected R20 revision handoff")
        elif source.name == R21:
            check(revision in REVISIONS[4:] and proof["pilot_revision"] == 5 and origin == 76
                  and pinned(source, files, SAVE76), "Unexpected R21 revision handoff")
        else:
            check(proof["pilot_revision"] == revision, "Unexpected cave revision handoff")
    game, entry, ledger, record = before = hub.saved(source)
    marker = proof["checkpoint"]
    check(proof["marker_complete"] and proof["stop"] == "observation_end" and proof["seat"] == 2
          and marker["trigger"] == dict(actor=origin, seat=2, after_restore=origin != 110)
          and marker["registered_world"] and marker["mask"] == 15 and game.level == MAP
          and game.previous == "Learn_31" and game.revision == 7 and game.entry == (11, 1, 2)
          and hashlib.sha256(entry).hexdigest() == bast.ENTRY_SHA and record
          and host.recovery_report(source/"campaign.json", game)["selected"] == "primary"
          and record[0] == marker["checkpoint"] <= proof["marker_release"]
          and cp.validate(record[1], record[2], MAP, record[0])
          and cp.retains_progress(MAP, record[2], entry) and files == route.hashes(source),
          "Expected earned primary Bast_20 CP2")
    return dict(mode="earned", source=source.name, files=files, seat=driver(origin), base=record[0],
                origin=origin, goal=NEXT[origin], revision=revision), before


def stage(source, folder):
    start, before = source_proof(source)
    for name in start["files"]:
        with (folder/name).open("xb") as out:
            out.write((source/name).read_bytes())
    check(start["files"] == route.hashes(folder) == route.hashes(source), "Changed staging source")
    return start, before


class Pilot(wall.Pilot):
    """Shared feedback only. Checkpoint and AI logs are read after the host stops."""
    def __init__(self, origin, revision=REVISION):
        check(type(revision) is int and revision in REVISIONS, "Unknown cave pilot revision")
        super().__init__(driver(origin), revision=3)
        self.origin = origin
        self.course = LEGACY_TOWER if origin == 99 and revision < 5 else COURSES[origin]
        self.tower79 = revision >= 8 and origin == 76
        self.ceiling = revision >= 9 and origin == 76
        self.crossing = revision >= 10 and origin == 76
        self.neutral_sill = revision >= 11 and origin == 76
        self.ride58 = revision >= 12 and origin == 76
        self.well_run = revision >= 13 and origin == 76
        self.clearance = revision >= 14 and origin == 76
        self.recover81 = revision >= 15 and origin == 76
        self.recover27 = revision >= 16 and origin == 76
        self.recoil27 = self.walk27 = self.first_retired27 = None
        self.seen_retired81 = self.recoil81 = self.walk81 = None
        self.live27 = self.down27 = self.retired27 = None
        self.glide58 = None
        self.regrip = None
        if self.tower79:
            self.course = FORT[:5]+TELESCOPE+FORT[7:]
        if self.clearance:
            self.course = self.course[:-4]+GALLERY+self.course[-3:]
        self.guard_live = self.guard_down = self.retired81 = self.active79 = self.ready79 = None
        self.approach = bast.Pilot(True, revision=1 if revision == 1 else 2)
        self.approach.course = bast.ONWARD
        self.precision = revision >= 3 and origin in (110, 75)
        self.wall_blends = revision >= 4
        self.wide_loft = revision >= 5 and origin == 99
        self.guide = revision >= 6 and origin == 76
        self.guide_return = revision >= 7 and self.guide
        self.guide_pos = self.guide_yaw = self.guide_seen = self.guide_key = self.depart = None
        self.guide_still = 0
        self.presses = []
        self.coasting = None
        self.landing = self.contact = self.arrival = self.last = None
        self.destination = DestinationControls(primary_pulse=exit30.PRIMARY_PULSE)
        self.visible = {}
        self.firing = {}
        self.bounces = []
        self.around = False

    def observe(self, row, world):
        # Called by lake.replay after validating the four WORLD digests.
        if row["level"] != LEVEL:
            return
        t = row["tick"]
        if self.origin == 76 and not self.depart:
            # #115 disables literal Ray's DSG16 before flying from the
            # camera. This is not a Learn_10 scene token or a SKIP vote.
            point = None
            for item in world[4:]:
                if item.startswith(b"115,"):
                    a = item.split(b",")
                    check(a[1:3] == [b"murfy", b"SDZ_MurfyAOJ"], "Changed #115 identity")
                    if int(a[3]) & 0x17 == 6:
                        self.guide_seen = t
                        point = tuple(map(float, a[6:9]))
            # Custom bit 29, d11=0: I2 r2 nodes 209-217 use d15[0]
            # in world axes. I3 snaps here before the optional I10 turn.
            x, y, z = row["xyz"][0]
            settled = (point and self.guide_pos and math.dist(point, self.guide_pos) < .005
                       and math.dist(point, (x+3.5, y, z+2.8)) < .05
                       and self.last and self.last["last_tick"] == t-1 and row["yaw"][0] == self.guide_yaw)
            self.guide_still = self.guide_still+1 if settled else 0
            self.guide_pos, self.guide_yaw = point, row["yaw"][0]
            if row["cells"] and row["cells"][GUIDE_WORD] & (1 << GUIDE_BIT):
                self.guide_key = self.guide_key or t
            else:
                check(not self.guide or not self.guide_key, "Lost #115 departure key")
        if self.tower79 and self.depart and "launch79" not in self.reached:
            for item in world[4:]:
                if item.startswith(b"81,"):
                    a = item.split(b",")
                    check(a[1:3] == [b"pirate_sbire", b"OLD_SBIRE_shoot"] and a[5] == b"3"
                          and math.dist(tuple(map(float, a[6:9])), (140.009, -53.620, 3.101)) < .002,
                          "Changed #81 identity")
                    flags, hp = int(a[3]) & 0x17, int(a[4])
                    if flags == 6 and hp > 0:
                        self.guard_live, self.guard_down, self.retired81 = t, None, None
                    elif flags == 6 and self.guard_live and not hp:
                        self.guard_down = self.guard_down or t
                        self.retired81 = None
                    elif flags == 3 and self.guard_down and not hp:
                        self.retired81 = self.retired81 or t
                        self.seen_retired81 = t
                elif item.startswith(b"79,"):
                    a = item.split(b",")
                    check(a[1:3] == [b"telescop", b"STN_pontlevis"]
                          and math.dist(tuple(map(float, a[6:9])), (143.857, -51.703, 22.353)) < .002,
                          "Changed #79 identity")
                    if int(a[3]) & 0x17 == 6:
                        self.active79 = t
            if self.retired81 and self.active79 == t:
                self.ready79 = self.ready79 or t
            else:
                self.ready79 = None
        if self.clearance and "foot" in self.reached and "gunner" not in self.reached:
            actors = [v.split(b",") for v in world[4:] if v.startswith(b"27,")]
            if actors:
                a, = actors
                check(a[1:3] == [b"pirate_sbire", b"OLD_SBIRE_shoot"] and a[5] == b"3"
                      and math.dist(tuple(map(float, a[6:9])), GUARD27) < .002,
                      "Changed #27 identity")
                flags, hp = int(a[3]) & 0x17, int(a[4])
                if flags == 6 and 0 < hp <= 3:
                    self.first_retired27 = None
                    self.live27, self.down27, self.retired27 = t, None, None
                elif flags == 6 and self.live27 and hp == 0:
                    self.down27 = self.down27 or t
                    self.retired27 = None
                elif flags == 3 and self.down27 and hp == 0:
                    self.first_retired27 = self.first_retired27 or t
                    self.retired27 = t
        if self.origin == 110 and "rim" not in self.approach.reached:
            self.visible[t] = bast.actors(world)
        if self.origin != 76:
            uid = NEXT[self.origin]
            for item in world[4:]:
                a = item.split(b",")
                if int(a[0]) == uid:
                    check(a[1:3] == [b"GenCheckpoint", b"CHR_CheckP"]
                          and math.dist(tuple(map(float, a[6:9])), MARKERS[uid]) < .002,
                          "Changed checkpoint identity")
                    if int(a[3]) & 0x17 == 6:
                        self.visible.setdefault(t, set()).add(uid)

    def step(self, level, frame, free, poses):
        check(not self.stop, "Frames after stop")
        t, pos, clip = frame.tick, frame.xyz[self.index], poses[self.index] >> 16
        self.last = dict(last_tick=t, last_level=level, last_xyz=pos, last_clip=clip)
        if level == TARGET:
            check(self.contact and self.origin == 76, "Unexpected Bast_22 arrival")
            self.arrival = self.arrival or t
            test = self.destination
            if not test.release and free and frame.held == IDLE and poses[0] >> 16 in GROUND:
                test.release = t
            command = test.step(not free, frame)
            if len(test.moves) == 5 and test.idle >= hub.RELEASE:
                self.stop = "observation_end"
            return command
        check(level == LEVEL and not self.arrival and not any(m for j, m in enumerate(frame.held) if j != self.index),
              "Unexpected visit or competing seat")
        if self.contact:
            if t-self.contact > 720:
                self.stop = "blocked_ride"
            return IDLE
        if not self.started:
            settled = (free and frame.held == IDLE and clip in GROUND and poses[0] >> 16 in GROUND
                       and self.previous and math.dist(pos, self.previous) < .04
                       and math.dist(pos, MARKERS[self.origin]) < (2 if self.index else 3.51))
            dodge = self.origin == 110 and self.approach.revision == 2
            if dodge:
                settled = settled and math.dist(pos, bast.PIRATE) < 50
            self.ready = self.ready+1 if settled else 0
            self.previous = pos
            if self.ready < (RANGE_HOLD+1 if dodge else hub.SETTLE):
                return IDLE
            self.started = self.approach.started = t
            self.approach.previous = pos
            if dodge:
                self.approach.in_range = t-RANGE_HOLD
        if not free or math.dist(pos, self.previous) >= 1:
            self.stop = "lost_control" if not free else "discontinuity"
            return IDLE
        if self.origin == 110 and not self.landing:
            command = self.approach.step(level, frame, free, poses)
            if self.approach.stop == "observation_end":
                self.landing = t
            else:
                self.stop = self.approach.stop
        else:
            mask = self.navigate(frame, pos, poses[self.index])
            command = tuple(mask if j == self.index else 0 for j in range(4))
        self.previous = pos
        return command

    def approach_stop(self, frame, pos, d, close, *, airborne=False):
        """Release ahead of the target and let the echoed input run out."""
        name, x, y, _ = self.target
        vx, vy = pos[0]-self.previous[0], pos[1]-self.previous[1]
        speed = math.hypot(vx, vy)
        if self.coasting == name:
            # Don't chase the point back through a turn while still drifting.
            if airborne or frame.held != IDLE or speed > .005:
                return 0
            self.coasting = None
        # R20 P2: two ticks to neutral, then 6.55 steps of coast in
        # free fall (1828-1867), 1.18 on foot (1499-1503, 1662-1666).
        # Include half a step for crossing the threshold between samples.
        coast = (9 if airborne else 3.7)*speed
        turning_away = (x-pos[0])*vx+(y-pos[1])*vy <= 0 and speed > .04
        if d <= close or d <= min(1.3, coast) or (d < .65 and turning_away):
            self.coasting = name
            return 0
        # Lead turns on the short supported walk. In flight keep the
        # original takeoff bearing until the brake point.
        if airborne:
            return route.steer(pos, (x, y))
        return route.steer((pos[0]+4*vx, pos[1]+4*vy), (x, y))

    def dialogue(self, frame, clip):
        t = frame.tick
        if self.presses and "echo" not in self.presses[-1]:
            if frame.held[0] == FIRE:
                self.presses[-1]["echo"] = t
            elif t-self.presses[-1]["request"] >= 12:
                return self.halt("unapplied_murfy")
            elif self.guide_seen == t and self.guide_still and not self.guide_key and clip in GROUND:
                return FIRE
            return 0
        # I4 reads Pressed, I11 JustPressed. Release on each echo.
        # Never treat a pulse count, absent guide or idle clip as release.
        if (self.guide_seen == t and self.guide_still >= 8 and frame.held == IDLE and clip in GROUND
                and len(self.presses) < 12  # five dismiss/advance pairs plus one retry pair
                and not self.guide_key and (not self.presses or t-self.presses[-1]["echo"] >= 24)):
            self.presses.append(dict(request=t))
            return FIRE
        return 0

    def navigate(self, frame, pos, pose):
        t, clip = frame.tick, pose >> 16
        name, x, y, z = self.target
        if self.guide and name == "yard" and not self.depart:
            # #115 flies back to the camera before committing 1178. The
            # approach alone can take 1777 ticks on the earned #76 restart.
            if t-self.started > (4800 if self.guide_return else 2400):
                return self.halt("blocked_murfy")
            if math.dist(pos, self.previous) > .04:
                return self.halt("unstable_murfy")
            if not (self.guide_key and t > self.guide_key and frame.held == IDLE and clip in GROUND):
                return self.dialogue(frame, clip)
            if sum("echo" in p for p in self.presses) < 5:
                return self.halt("early_murfy_release")
            self.depart = t
        start = next(reversed(self.reached.values()), self.depart or self.landing or self.started)
        age = t-start
        spring_limit = 1200 if self.ride58 else 900
        guard = (self.tower79 and name == "guard81") or (self.clearance and name == "gunner")
        if age > (1800 if name in WALLS else spring_limit if name == "spring" else 600 if guard else 360):
            return self.halt("blocked_"+name)
        if pos[2] < (-82.65 if self.origin in (110, 75, 99) else -5):
            return self.halt("fell_"+name)
        d = math.dist(pos[:2], (x, y))
        dz = pos[2]-z
        grounded = clip in GROUND and abs(pos[2]-self.previous[2]) < .12
        # Leave room to walk a full supported unit after landing. A short
        # coast south into the marker cannot supply the prior floor sample.
        close = .3 if name in ("island", "save75") else .45
        direction = route.steer(pos, (x, y)) if d > close else 0
        if name == "portal" and math.dist(pos, PORTAL) < RADIUS:
            self.contact = t
            return 0
        if self.crossing and name in ("throat", "portal"):
            # Centre before the jambs (68.32..71.21), then keep running
            # south until the first strict 3D range crossing.
            if name == "throat" and d <= .45 and grounded and abs(dz) < .2:
                self.advance(t)
                return self.navigate(frame, pos, pose)
            lead = pos[0]+4*(pos[0]-self.previous[0])
            if pos[1] > y:
                return UP | (LEFT if lead < x-.35 else RIGHT if lead > x+.35 else 0)
            return direction
        if name == "portal":
            return direction
        if name.startswith("save"):
            if self.precision and name == "save75" and age < 90:
                # Expire the pre-settle portion of oso_last_support's ring.
                # A fallback must come from the supported walk, not a skid.
                return 0
            # Move until the *3D* overlap is certain, then leave time for
            # publication. A stationary sample alone cannot rearm a CP2.
            if (d < (.35 if name == "save75" else .63) and abs(dz) < .48
                    and math.dist(pos, MARKERS[NEXT[self.origin]]) < 1.48):
                self.idle = self.idle+1 if grounded and frame.held == IDLE and math.dist(pos, self.previous) < .04 else 0
                if self.idle >= 60:
                    self.reached[name] = t
                    return self.halt("observation_end")
                return 0
            self.idle = 0
            if self.precision:
                return self.approach_stop(frame, pos, d, close)
            return direction
        if name in ("line79", "launch79"):
            # R22 8180..8188 and R21 4422..4429: dry, supported
            # starts through 12 -> 159 -> 2. Steer through the turn;
            # neither transition earns the line or a jump request.
            turning = clip in (12, 159) and abs(pos[2]-self.previous[2]) < .12
            on_path = self.ready79 and self.active79 == t and (grounded or turning) and abs(dz) <= .25
        if name == "line79":
            # #81's hit displaced P1 ~6 units in R22. Reacquire from
            # actual XY, drain FIRE and turn only after stopping. WORLD
            # shows the fixed root, not the two moving modules. Budget
            # a remaining retract, two 16-tick polls and 68 lowering steps.
            if not on_path:
                return 0
            if turning or d > .28 or frame.held != IDLE or math.dist(pos, self.previous) > .005:
                return self.approach_stop(frame, pos, d, .28)
            if t-self.ready79 < LOWER79:
                return 0
        elif name == "launch79":
            vx, vy = pos[0]-self.previous[0], pos[1]-self.previous[1]
            if not on_path:
                return self.halt("lost_runup79")
            if pos[0] > x+.55:
                return self.halt("missed_runup79")
            if (pos[0] < x or frame.held[0] != LEFT or clip != 2 or vx < .09
                    or abs(vy) > .035 or abs(pos[1]-y) > .6 or abs(pos[1]+10*vy-y) > .6):
                # Lead the turn back onto the east axis. Do not jump on
                # a diagonal echo, while recoiling or from a firing pose.
                error = pos[1]+5*vy-y
                return LEFT if abs(error) < .42 else route.steer((0, error), (.7, 0))
        elif self.ceiling and name == "sill":
            mask = self.cross_ceiling(frame, pos, pose, age, grounded, d, dz)
            if mask is not None:
                return mask
        elif self.crossing and name == "well":
            # The gallery ends in a raised rim at Y -58.1, Z 7.2..8.0.
            # Turn north after #43 and launch on a supported running echo.
            if name not in self.jumps:
                if pos[1] > -60.9 or abs(pos[2]-5.61) > .3:
                    return self.halt("missed_well_run")
                if self.well_run:
                    # I37 still accepts JUMP during the post-shot run (193).
                    # Do not jump on 192, the wrap blank or a turning echo.
                    if not well_stride(self.previous, pos, clip, frame.held[0]):
                        return DOWN
                elif not (grounded and clip == 2 and frame.held[0] == DOWN
                          and pos[1]-self.previous[1] >= .08 and pos[1] >= -62.3):
                    return DOWN
            if "released" not in self.jumps.get(name, {}) or pos[1] < -56:
                return self.jump(frame, DOWN)
            if not grounded or abs(dz) > .2 or d > .45 or frame.held != IDLE or math.dist(pos, self.previous) > .04:
                return self.approach_stop(frame, pos, d, .45, airborne=not grounded or dz > .2)
        elif name in LEAPS:
            leap = self.jumps.get(name, {})
            loft = self.wide_loft and name == "loft"
            sill = self.tower79 and name == "sill"
            if name == "bank" and not self.around:
                self.around = pos[0] >= 56.65
                if not self.around:
                    direction = route.steer(pos, (57.4, -20.6))
            tolerance = .68 if name in ("island", "sill") else 1.28
            landed = ("released" in leap and grounded and d < tolerance and abs(dz) < .55
                      and t-leap["applied"] >= 40)
            if name == "island":
                landed = (landed and frame.held == IDLE and d <= close and math.dist(pos, self.previous) < .04
                          and math.dist(pos, MARKERS[75]) > 1.5)
            elif self.precision or loft or sill:
                # Preserve the supported run to the next launch or aim42.
                landed = landed and frame.held == IDLE and d <= .3 and math.dist(pos, self.previous) < .04
            self.still = self.still+1 if landed else 0
            if self.still < 4:
                if age > 155:
                    return self.halt("missed_"+name)
                hover = not grounded and d > 1.85
                if (self.precision or loft or sill) and "released" in leap:
                    if name != "bank" or self.around:
                        direction = self.approach_stop(frame, pos, d, .3, airborne=not grounded or dz > .55)
                    if self.origin == 75:
                        # A second press persists after release. Allow
                        # descent before hovering, especially to low rocks;
                        # reserve the longest glide for the bank detour.
                        delay = 56 if name in ("rock1", "rock2") else 40 if name == "bank" else 43
                        hover = hover and t-leap["applied"] >= delay
                if sill and not grounded and pos[0] > 138.3:
                    # The north lip starts at Y -52.992. Bias south
                    # early, then cross west instead of chasing the lip.
                    direction = RIGHT | (UP if pos[1]+6*(pos[1]-self.previous[1]) > -53.35 else 0)
                return self.jump(frame, direction, hover=hover)
        elif name in ("grab", "telescope"):
            if clip not in wall.CLIMB:
                if age > 100:
                    return self.halt("missed_"+name)
                if self.tower79 and (clip in wall.WALL_TRANSITIONS or clip == 43):
                    return self.jump(frame, UP)
                return self.jump(frame, UP if name == "grab" else LEFT)
            if self.tower79 and ("released" not in self.jumps.get(name, {}) or d > 1.5 or dz < -1):
                return self.halt("unexpected_grab79")
            self.high, self.last_gain = pos[2], t
        elif name in WALLS:
            # R20: 31 -> empty -> 31 at 3598..3600, still climbing.
            # Bridge just one empty sample after attachment. Neither it
            # nor a transition can earn a waypoint or launch the loft jump.
            self.still = self.still+1 if pose == 0 else 0
            if (clip not in wall.CLIMB and clip not in wall.WALL_TRANSITIONS
                    and not (self.wall_blends and self.still == 1)):
                return self.halt("lost_wall_"+name)
            # Require a straight UP echo and a settled lateral component
            # before turning into the loft jump. Keep correcting on wall.
            aligning = self.wide_loft and name == "crown" and (
                pos[0] > LOFT_MAX_X or not frame.yaw[self.index] or frame.held[self.index] != UP
                or abs(pos[0]-self.previous[0]) > .015)
            if self.tower79 and name == "extend":
                aligning = (not frame.yaw[0] or frame.held[0] != UP or abs(pos[1]-y) > .6
                            or abs(pos[1]-self.previous[1]) > .02)
            if clip not in wall.CLIMB or d > 1.45 or dz < -.55 or aligning:
                mask = self.climb(frame, pos, transitioning=clip not in wall.CLIMB)
                # Stay on the east apron until clear of 0x8b874:4/5.
                # Then let the normal wall-axis feedback steer west.
                if self.wall_blends and name == "notch" and pos[2] < -66.5:
                    return mask & UP
                return mask
        elif self.tower79 and name == "threshold":
            if d > .45 or not grounded or abs(dz) > .2:
                if self.neutral_sill and pos[1] > y:
                    # Start the south turn from the west half of the lip.
                    # Lead the lateral correction through the run transition;
                    # never pulse east alone on the landing animation.
                    lead = pos[0]+6*(pos[0]-self.previous[0])
                    return UP | (LEFT if lead < x-.28 else RIGHT if lead > x+.28 else 0)
                if self.ceiling and pos[1] > y+.25:
                    # Turn south from a west-facing stop, leading the
                    # lateral drift inside the 3.34-wide aperture.
                    lead = pos[0]+4*(pos[0]-self.previous[0])
                    return UP | (LEFT if lead < x-.42 else RIGHT if lead > x+.42 else 0)
                return direction
        elif self.ride58 and name == "spring":
            if spring_launch(self.previous, pos, clip):
                self.bounces.append(t)
                self.glide58 = None
            if not self.bounces:
                # Preserve the R11 descent and west shot at #116.
                return self.spring(frame, pos)
            landed = grounded and on_ramp(pos) and d < 1.6 and not frame.held[0] & JUMP
            self.still = self.still+1 if landed else 0
            if self.still < 2:
                return self.ride_trampoline(frame, pos)
        elif name == "spring":
            # Face the switch while crossing its height. Re-press jump on
            # each new bounce, and steer through the west opening on ascent.
            if not (grounded and d < 1.85 and abs(dz) < .95):
                if self.tower79:
                    if grounded and pos[0] < 127.6 and abs(dz) < .95:
                        return direction
                    return self.spring(frame, pos)
                if pos[1] > -60:
                    return UP
                if pos[2] < 2 and (not self.bounces or t-self.bounces[-1] > 28):
                    self.bounces.append(t)
                mask = RIGHT if pos[2] > 14 or pos[0] > 131 else 0
                if self.bounces and t-self.bounces[-1] < 14:
                    mask |= JUMP
                if 5 < pos[2] < 11:
                    mask |= RIGHT | FIRE
                return mask
        elif name in ("line43", "runup"):
            # A firing timer is not a takeoff position. Drain the turn and
            # require a fresh standstill even after a late displacement.
            if abs(dz) > .25 or not -67 < pos[1] < -59:
                return self.halt("lost_"+name)
            if not grounded or d > .28 or frame.held != IDLE or math.dist(pos, self.previous) > .005:
                return self.approach_stop(frame, pos, d, .28)
            self.coasting = None
        elif self.clearance and name == "aim43":
            # #43 is high on the south wall. R13 stopped the turn with
            # yaw 62035; R12 hit from (71.465,-63.462), yaw 64215.
            if abs(dz) > .25 or pos[1] < -64.2:
                return self.halt("lost_aim43")
            if name not in self.firing:
                if pos[1] > -63:
                    lead = pos[0]+5*(pos[0]-self.previous[0])
                    return UP | (LEFT if lead < x-.55 else RIGHT if lead > x+.55 else 0)
                if frame.held != IDLE or math.dist(pos, self.previous) > .005 or not grounded:
                    return 0
                if abs(pos[0]-x) > .55 or not (0 < frame.yaw[0] <= 1800 or 63736 <= frame.yaw[0] <= 65536):
                    return self.halt("misaligned_aim43")
                self.firing[name] = t
            elapsed = t-self.firing[name]
            if elapsed < 125:
                return FIRE if elapsed % 30 < 7 else 0
            if frame.held != IDLE or math.dist(pos, self.previous) > .005 or clip in (128, 135):
                return 0
        elif name in ("aim42", "aim43", "guard", "guard81", "gunner"):
            if name not in self.firing and (d > .68 or not grounded):
                return direction | (FIRE if name in ("guard", "guard81", "gunner") and age % 30 < 7 else 0)
            elapsed = t-self.firing.setdefault(name, t)
            if self.recover27 and name == "gunner" and (self.down27 or self.walk27):
                mask = self.leave_gunner(frame, pos, clip, grounded)
                if mask is not None:
                    return mask
            elif self.clearance and name == "gunner" and self.down27:
                if self.retired27 != t or not grounded or frame.held != IDLE:
                    return 0
            elif self.clearance and name == "gunner" and elapsed >= 125:
                # Both timed departures left #27 at one HP. From the
                # displaced position the old waypoint points due west;
                # turn toward the live actor, stopping short of its root.
                if self.live27 != t:
                    return 0
                face = route.steer(pos, GUARD27) if math.dist(pos[:2], GUARD27[:2]) > 6.5 else 0
                return face | (FIRE if elapsed % 30 < 7 else 0)
            elif self.recover81 and name == "guard81" and (self.guard_down or self.walk81):
                mask = self.leave_guard(frame, pos, clip, elapsed, grounded)
                if mask is not None:
                    return mask
            elif self.tower79 and name == "guard81" and self.guard_down:
                if elapsed < 125 or not self.ready79 or self.active79 != t or not grounded or frame.held != IDLE:
                    return 0
            elif self.tower79 and name == "guard81" and elapsed >= 125:
                # A timer does not retire #81. Re-aim after knockback.
                return (direction if d > .68 else 0) | (FIRE if elapsed % 30 < 7 else 0)
            elif elapsed < 125:
                mask = LEFT if name == "aim42" else UP
                if self.crossing and name == "aim43" and elapsed < 7:
                    return UP | (FIRE if (frame.held[0] & 15) == UP else 0)
                return (mask if elapsed < 4 else 0) | (FIRE if elapsed % 30 < 7 else 0)
        elif d > (.45 if name.startswith("launch") or name in ("lip", "base", "threshold") else 1.05) or abs(dz) > 1.15:
            return direction
        elif not grounded and (name in ("lip", "base", "well") or name.startswith("launch")):
            return 0
        self.advance(t)
        return self.navigate(frame, pos, pose)

    def leave_gunner(self, frame, pos, clip, grounded):
        """Recover from the last gallery hit with a short westward walk."""
        t = frame.tick
        ready = self.down27 and self.retired27 == t
        x, y, z = pos
        lane = 78 < x < 85 and -64 < y < -59 and abs(z-5.61) < .1
        settled = frame.held == IDLE and math.dist(pos, self.previous) < .005
        if not self.walk27:
            if ready and grounded and frame.held == IDLE:
                return None
            # R15: the final shot and recoil overlap. I19 -> I2 at 10991
            # leaves clip 135 stationary, even after #27 retires at 11031.
            if clip == 128:
                self.recoil27 = t
            if not (self.recoil27 and clip == 135 and settled and lane
                    and t == self.recoil27+self.still+1):
                self.still = 0
                return 0
            self.still += 1
            if not ready or self.still < 8:
                return 0
            self.walk27 = dict(rest=self.recoil27+1, request=t, x=x)
            return RIGHT
        return self.recovery_step(frame, clip, grounded, ready, lane, settled, self.walk27,
                                  RIGHT, "gunner", "x", x, self.previous[0])

    def leave_guard(self, frame, pos, clip, elapsed, grounded):
        """Recover from the last hit without counting clip 135 as a landing."""
        t = frame.tick
        ready = (elapsed >= 125 and self.ready79 and self.active79 == self.seen_retired81 == t)
        settled = frame.held == IDLE and math.dist(pos, self.previous) < .005
        x, y, z = pos
        lane = 137.8 < x < 143.5 and -50 < y < -43 and abs(z-3) < .10
        if not self.walk81:
            if ready and grounded and frame.held == IDLE:
                return None
            # R14: I19 -> I2 left Ray stationary in 135 for 189 ticks.
            # Require the preceding recoil and eight consecutive idle samples.
            if clip == 128:
                self.recoil81 = t
            if not (self.recoil81 and clip == 135 and settled and lane
                    and t == self.recoil81+self.still+1):
                self.still = 0
                return 0
            self.still += 1
            if not ready or self.still < 8:
                return 0
            self.walk81 = dict(rest=self.recoil81+1, request=t, y=y)
            return UP

        return self.recovery_step(frame, clip, grounded, ready, lane, settled, self.walk81,
                                  UP, "guard81", "y", y, self.previous[1])

    def recovery_step(self, frame, clip, grounded, ready, lane, settled, walk, direction, name, axis, at, previous):
        # Both routes decrease a world coordinate. Require a real directional
        # echo, normal running clip and neutral coast, never a timer alone.
        t = frame.tick
        age = t-walk["request"]
        if not ready or not lane or age > 45 or frame.held not in (IDLE, (direction, 0, 0, 0)):
            return self.halt("lost_"+name+"_recovery")
        if "brake" in walk:
            if frame.held == IDLE:
                walk.setdefault("release", t)
            elif "release" in walk or t-walk["brake"] >= 12:
                return self.halt("held_"+name+"_recovery")
            return None if settled and grounded and t > walk["release"] else 0
        if frame.held == IDLE:
            if "echo" in walk or age >= 12 or clip != 135 or not settled:
                return self.halt("unapplied_"+name+"_recovery")
            return direction
        walk.setdefault("echo", t)
        if clip not in (135, 12, 159, 2) or t-walk["echo"] > 24 or at > walk[axis]+.05:
            return self.halt("blocked_"+name+"_recovery")
        if clip == 2 and at < walk[axis]-.4 and previous-at > .04:
            walk["brake"] = t
            return 0
        return direction

    def cross_ceiling(self, frame, pos, pose, age, grounded, d, dz):
        """One wall jump, a west traverse on 0x50614, then a separate drop."""
        t, clip = frame.tick, pose >> 16
        _, x, y, _ = self.target
        leap = self.jumps.get("sill", {})
        # R8: clip 15 at 9446, release 9453, one blank then clip 10.
        # M59 reads another JUMP as detach, even before hover age.
        south = pos[1]+6*(pos[1]-self.previous[1]) > -53.35
        if "grip" not in leap:
            if age > 65:
                return self.halt("missed_ceiling")
            if "released" not in leap or clip != 10 or not 19.5 < pos[2] < 21.3:
                return self.jump(frame, RIGHT | (UP if south and not grounded else 0))
            leap["grip"] = t

        if "drop" not in leap:
            # At .048/tick the remaining 5.7 units alone need ~120 ticks.
            # I32 -> I31 stops the hands. Let queued headings drain before
            # a neutral drop; a wrap blank can neither release nor land.
            self.still = self.still+1 if pose == 0 else 0
            if (not 19.5 < pos[2] < 21.3 or frame.held[0] & JUMP or
                    (clip not in (10, 11, 14, 16) and self.still != 1)):
                return self.halt("lost_ceiling")
            if self.crossing:
                if clip == 10:
                    self.regrip = None
                if not over_sill(pos):
                    # I32 GiBlock sets d45. I31 clears it on a null pad;
                    # holding the blocked diagonal never restarts the hands.
                    if clip in (11, 14) and self.regrip is None:
                        if frame.held != IDLE:
                            return 0
                        self.regrip = t
                    if self.regrip is not None and t-self.regrip >= 12:
                        return self.halt("blocked_ceiling")
                    if self.regrip and pos[1] < -53.65:
                        return DOWN | (RIGHT if pos[0] > x+.2 else 0)
                    if pos[0] > x+.75:
                        return RIGHT | (UP if south else 0)
                    return route.steer(pos, (x, y+.08))
            else:
                if pos[0] > x+.75:
                    return RIGHT | (UP if south else 0)
                if abs(pos[0]-x) > .20 or abs(pos[1]-(y+.1)) > .18:
                    return route.steer(pos, (x, y+.1))
            if clip not in (11, 14) or frame.held != IDLE or math.dist(pos, self.previous) > .005:
                return 0
            leap["drop"] = t
            return JUMP

        if "detach" not in leap:
            if frame.held[0] == JUMP:
                leap["detach"] = t
                return 0
            if t-leap["drop"] >= 12 or frame.held != IDLE or clip not in (11, 14, 0):
                return self.halt("unapplied_drop")
            return JUMP
        if "off" not in leap:
            if frame.held == IDLE:
                leap["off"] = t
            elif t-leap["detach"] >= 12:
                return self.halt("held_drop")
            return 0
        if dz < -.3 or t-leap["detach"] > 100:
            return self.halt("missed_sill")
        # Avoid accelerating back off the narrow north lip in free fall.
        if not grounded or abs(dz) > .15:
            self.still = 0
            return 0
        if self.neutral_sill:
            # At 9603 clip 8 reached floor height; actual landing was
            # clip 3 at 9604. Do not walk back to the overhead aim.
            d = math.dist(pos[:2], SILL_FOOT)
        landed = (t-leap["applied"] >= 40 and frame.held == IDLE and d <= .3
                  and math.dist(pos, self.previous) < .04)
        if self.neutral_sill and not self.still and clip != 3:
            landed = False
        self.still = self.still+1 if landed else 0
        if self.still < 4:
            if self.neutral_sill:
                return 0
            return self.approach_stop(frame, pos, d, .3)
        return None

    def spring(self, frame, pos):
        # #58 needs actual floor contact. Pulse on the low reversal,
        # not on the way down (a premature hover delays the bounce).
        t, (x, y, z) = frame.tick, pos
        if (not self.ride58 and z < 2 and z > self.previous[2]+.03 and
                (not self.bounces or t-self.bounces[-1] > 28)):
            self.bounces.append(t)
        mask = JUMP if self.bounces and t-self.bounces[-1] < 14 else 0
        # Centre on #116 and the 4.09-wide opening. Allow for air drift
        # when turning west; hold off the jamb until high enough to cross.
        error = y+6*(y-self.previous[1])+61.2
        if abs(error) > .55:
            mask |= route.steer((0, error), (0, 0))
        if y < -60 and (x > 131 or z > 14):
            mask |= RIGHT
        if self.ceiling and abs(y+61.2) < .85 and 5 < z < 11:
            # Get a straight west echo before sending FIRE toward #116.
            west = (frame.held[0] & 15) == RIGHT
            return (mask & JUMP) | RIGHT | (FIRE if west else 0)
        if not self.ceiling and abs(y+61.2) < 1.1 and 5 < z < 11:
            mask |= RIGHT | FIRE
        return mask

    def ride_trampoline(self, frame, pos):
        x, y, z = pos
        vx, vy, vz = (a-b for a, b in zip(pos, self.previous))
        lip, centre, top = SPRING_LIP
        error = y+7*vy-centre
        mask = UP if error > .42 else DOWN if error < -.42 else 0
        if x < lip:
            # Brake on the far side, leaving a supported run to hall.
            lead = x+9*vx
            return mask | (RIGHT if lead > 125.5 else LEFT if x < 124 else 0)

        # R11 lost almost the whole impulse to M33 -> M32 (hover).
        # Stage a few units east of the jamb during the short arcs. At
        # 20/60^2 deceleration the remaining rise is about 90*vz^2.
        close = z >= top or (z > 12 and vz > 0 and z+90*vz*vz > top)
        if self.clearance and close and z < 15:
            # R13 accelerated west for 23 ticks below hand clearance.
            # Keep the vertical impulse and centre Y until the late rise.
            return mask
        if close or x+9*vx > 131.1:
            mask |= RIGHT
        elif z < 10 and x+9*vx < 129.6:
            mask |= LEFT

        # Only feather above the lip, at most once per launch. Release
        # on echo; never turn a low reversal into a new JUMP.
        if self.glide58 is None and z >= 17.03 and vz > 0 and frame.held[0] & RIGHT:
            self.glide58 = dict(request=frame.tick)
        if self.glide58 is not None and "echo" not in self.glide58:
            if frame.held[0] & JUMP:
                self.glide58["echo"] = frame.tick
            elif frame.tick-self.glide58["request"] < 6 and z > top:
                mask |= JUMP
        return mask

    def snapshot(self):
        target = ("controls" if self.arrival else "ride" if self.contact else
                  self.approach.snapshot()["target"] if self.origin == 110 and not self.landing else self.target[0])
        return dict(stop=self.stop, started=self.started, reached=self.reached, jumps=self.jumps,
                    landing=self.landing, approach=self.approach.snapshot() if self.origin == 110 else None,
                    firing=self.firing, bounces=self.bounces, target=target, contact=self.contact,
                    arrival=self.arrival, release=self.destination.release, moves=self.destination.moves,
                    **(self.last or {}))


def first_frame(row, record):
    check(row["level"] == LEVEL and row["tick"] == record[0]+1 and tuple(row["held"]) == IDLE
          and list(map(list, row["xyz"])) == exit30.positions(record)
          and tuple(row["credit"]) == cp.HEADER.unpack_from(record[2])[3:6]
          and row["flags"]+row["cells"] == bast.inventory(record[2]), "Wrong CP2 roster, credits or World")


def state_lines(state, *, captured=False, level=MAP):
    # oso_saved_log emits the same layout/CRC and item IDs for both operations.
    lines = [line.replace("Learn_31", level) for line in lake.applied_lines(state)]
    if captured:
        lines = [line.replace("RESTORE ", "CAPTURE ").replace("APPLIED ", "SAVED ").replace("ITEM ", "SAVED_ITEM ")
                 for line in lines]
    return lines


def restored(folder, before, boundary):
    """Check primary application even when another overlap replaces the pair."""
    _, incoming, _, (tick, row, state, _) = before
    initial = folder/"initial"
    check((initial/"checkpoint.txt").read_bytes() == (initial/"restore.txt").read_bytes() == row
          and (initial/"checkpoint-state.bin").read_bytes() == state
          and (initial/"restore-result.txt").read_bytes() == b"OK\n"
          and (initial/"checkpoint-state.entry").read_bytes() == (folder/"checkpoint-state.entry").read_bytes()
          == incoming, "Changed or unacknowledged primary restore")
    current = (folder/"checkpoint.txt").read_bytes(), (folder/"checkpoint-state.bin").read_bytes()
    # oso_preview_eligible requires exactly three health scalars. Bast_20
    # has four; the primary commit (WIPE) is the only restore receipt.
    expected = ["RESTORE "+row.decode("ascii").strip()+" WIPE"]
    applied = state_lines(state)
    if current != (row, state):
        key = int(current[0].split()[2])
        check(not boundary and key > tick and cp.validate(*current, MAP, key), "Unexpected replacement CP2")
        expected.append("CAPTURE "+current[0].decode("ascii").strip()+" OVERLAP")
        applied.extend(state_lines(current[1], captured=True))
    for path in (folder, folder/"final"):
        if boundary and path != folder:
            expected.append("ENTRY Bast_22 PLAYER")
            # The first overlap can commit a new primary after #51 releases
            # Ray. Only accept the exact sealed pair of the destination visit.
            game, entry, _, candidate = hub.saved(folder)
            if candidate:
                stamp, dest_row, dest_state, _ = candidate
                check(game.level == "Bast_22" and stamp > boundary
                      and host.recovery_report(folder/"campaign.json", game)["selected"] == "primary"
                      and cp.validate(dest_row, dest_state, game.level, stamp)
                      and (path/"checkpoint.txt").read_bytes() == dest_row
                      and (path/"checkpoint-state.bin").read_bytes() == dest_state
                      and (path/"checkpoint-state.entry").read_bytes() == entry,
                      "Unbound Bast_22 primary")
                expected.append("CAPTURE "+dest_row.decode("ascii").strip()+" OVERLAP")
                applied.extend(state_lines(dest_state, captured=True, level=game.level))
        else:
            check(current == ((path/"checkpoint.txt").read_bytes(), (path/"checkpoint-state.bin").read_bytes())
                  and (path/"checkpoint-state.entry").read_bytes() == incoming,
                  "Changed final CP2")
        check((path/"checkpoint.log").read_text().splitlines() == expected
              and not any((path/k).exists() for k in ("wipe.txt", "campaign-rules-error.txt", "transition.tmp")),
              "Unexpected fallback, wipe, capture or entry")
        check((path/"checkpoint-state.log").read_text().splitlines() == applied,
              "Missing exact native application or capture")
    if not boundary:
        game, entry, ledger, record = hub.saved(folder)
        check((game.snapshot, entry, ledger) == (before[0].snapshot, incoming, before[2]) and record
              and host.recovery_report(folder/"campaign.json", game)["selected"] == "primary"
              and record[1:3] == current and cp.retains_generation(before[3], *current, incoming, MAP)
              and not any((folder/k).exists() for k in ("exit-proof.txt", "transition-entry.txt",
                                                        "checkpoint-state.exit", "collectibles.exit")),
              "Unwitnessed campaign change or lost primary CP2")
        return record


def checkpoint(folder, record, pilot, rows, grounded):
    uid = NEXT[pilot.origin]
    tick, _, state, _ = record
    release = pilot.reached["save"+str(uid)]
    begin = pilot.reached["island"] if uid == 75 else pilot.started
    check(begin < tick <= release and tick in grounded and uid in pilot.visible.get(tick, ())
          and all(t in grounded and tuple(rows[t]["held"]) == IDLE for t in range(release-59, release+1)),
          "Missing active marker, supported capture or release")
    receipt = marker_receipt.verify(folder, rearmed=True)
    check(receipt["level"] == MAP and receipt["checkpoint"] == tick and receipt["registered_world"]
          and receipt["mask"] == 15 and receipt["proximity"] == [(uid, 2)]
          and receipt["trigger"] == dict(actor=uid, seat=2, after_restore=True),
          "Wrong rearmed marker or driver")
    life, = folder.glob("*.life.log")
    with life.open() as stream:
        save, = [line.split() for line in stream if line.startswith("MARKER_SAVE ")]
    saved = exit30.positions(record)
    check(saved[0] == saved[2] == saved[3] == list(map(float, save[10:]))
          and saved[1] == rows[tick]["xyz"][1] and math.dist(MARKERS[uid], saved[0]) > 1.5
          and any(t in grounded and rows[t]["xyz"][1] == saved[0] for t in range(max(begin, tick-89), tick))
          and bast.inventory(state) == rows[tick]["flags"]+rows[tick]["cells"]
          and list(cp.HEADER.unpack_from(state)[3:6]) == rows[tick]["credit"],
          "Wrong fallback history, World or credits")
    return receipt


def visible(world):
    actors = [v.split(b",") for v in world[4:] if v.startswith(b"107,")]
    if not actors:
        return False
    actor, = actors
    check(actor[1:3] == [b"Gen_STH", b"STH_teleport"]
          and math.dist(tuple(map(float, actor[6:9])), PORTAL) < .002, "Changed #107 identity")
    return int(actor[3]) & 5 == 4


def travel(pilot, frames, axes, grounded, start, end, name):
    if pilot.index:
        return bast.travel(frames, axes, grounded, start, end, name)
    count = sum(t in axes and t in grounded and bool(frames[t].held[0] & 15)
                and math.dist(frames[t-1].xyz[0], frames[t].xyz[0]) > .01
                for t in range(start+1, end+1))
    check(count >= 5, "Missing P1 supported travel to "+name)
    return count


def courtyard(pilot, path, visit, clock, frames, rows, axes, grounded):
    """Report the shared prefix even when the guide never reaches its first page."""
    end = pilot.depart or pilot.reached.get("yard", max(frames))
    wire = {clock[t]: t for t in frames if t <= end}
    edges = [(wire[t], key[5:]) for _, t, key in visit["rows"]
             if t in wire and key[1:5] == (115, 39, 58, 0)]
    held = [t for t in wire.values() if frames[t].held[0] & 15]
    result = dict(edges=edges, last_active=pilot.guide_seen, key1178=pilot.guide_key,
                  presses=pilot.presses, depart=pilot.depart, direction_ticks=len(held),
                  supported_axes=len(axes.intersection(held, grounded)))
    if not pilot.guide:
        return result  # Revision 5 did not watch #115.
    events, flight, animation, retirement = [], [], [], []
    last_ai = None
    with path.with_suffix(".trace.ai").open() as stream:
        for line in stream:
            level, local, actor, rule, node, value = line.split()
            if level != MAP or actor != "115" or int(local) not in wire:
                continue
            last_ai = t = wire[int(local)]
            if (rule, node, value) == ("3", "eProc_FixePositionPerso", "-1"):
                flight.append(t)
            if (rule, node, value) == ("1", "eMetaAction_ExecuteAction", "-1"):
                animation.append(t)
            if pilot.guide_key and t >= pilot.guide_key and rule == "1" and value == "-1" and node in (
                    "eProc_SetBooleanInArray", "eProc_KillPerso", "eFunc_GetBooleanInArray"):
                retirement.append((t, node))
            if rule == "1" and (node, value) in (("eCond_JustPressedBut", "1"), ("eProc_SetBooleanInArray", "-1")):
                events.append((t, node))
    result.update(last_ai=last_ai, flight_steps=len(flight), last_step=flight[-1] if flight else None)
    if not pilot.depart:
        return result
    # I3 can turn Ray through I10 first. I4 presents; only a fresh
    # Space accepted in I11 advances a page. I5 writes World[42][1178].
    key = pilot.guide_key
    if pilot.guide_return:
        # On the next turn the restored actor reads the written flag and
        # takes the completed I1 -> I6 branch, before the first movement.
        check(key and edges and edges[-1] == (key+1, (1, 6)) and
              retirement == [(key, "eProc_SetBooleanInArray"), (key, "eProc_KillPerso"),
                             (key+1, "eFunc_GetBooleanInArray")], "Wrong #115 guide path after retirement")
        edges = edges[:-1]
    path_in = [edge for _, edge in edges]
    pages = [(4, 11), (11, 4)]*4 + [(4, 11), (11, 5)]
    check(path_in[:2] == [(1, 2), (2, 3)] and path_in[2:-10] in ([(3, 4)], [(3, 10), (10, 4)])
          and path_in[-10:] == pages, "Wrong #115 guide path")
    accepted = [t for t, edge in edges if edge[0] == 11]
    if pilot.guide_return:
        # The fifth JustPressed starts a native blocking animation. Its
        # completion, not the press, produces I11 -> I5 and unlocks Ray.
        presses = [t for t, node in events if node == "eCond_JustPressedBut"]
        done = accepted[-1]
        check(len(presses) == 5 and presses[:-1] == accepted[:-1] and
              edges[-2][0] <= presses[-1] < done and
              [t for t in animation if presses[-1] <= t <= done] == list(range(presses[-1], done+1)),
              "Unproven final Murfy action")
        accepted = presses
        result["unlock"] = done
    echoes = {p["echo"] for p in pilot.presses if "echo" in p}
    check(key and edges[-1][0] <= key < end and end in grounded and not held
          and all(t in echoes and t in grounded and t-1 in frames and frames[t-1].held == IDLE
                  and frames[t].held == (FIRE, 0, 0, 0) for t in accepted)
          and events == [(t, "eCond_JustPressedBut") for t in accepted]+[(key, "eProc_SetBooleanInArray")]
          and all(bool(r["cells"][GUIDE_WORD] & (1 << GUIDE_BIT)) == (t >= key)
                  for t, r in rows.items() if r["cells"] is not None), "Unproven #115 pages or key")
    result.update(accepted=accepted)
    return result


def native_exit(visit, path, clock, frames, pilot, active, axes, grounded):
    tick = visit["boundary"]["tick"]
    edges = [(local, key[5:]) for _, local, key in visit["rows"] if key[1:5] == (107, 37, 55, 0)]
    check([edge for _, edge in edges] == [(1, 3), (3, 5), (5, 4), (4, 2)], "Wrong #107 staged path")
    opened, trigger, launch, finish = (t for t, _ in edges)
    call = clock[tick]
    check(opened <= trigger < launch < finish < call, "Invalid #107 stage order")
    wire, = [t for t in frames if clock[t] == trigger]
    check(pilot.index == 0 and pilot.contact and pilot.reached["throat"] < pilot.contact <= wire
          and pilot.contact in grounded
          and any(t in active and math.dist(frames[t].xyz[0], PORTAL) < RADIUS
                  and all(math.dist(pos, PORTAL) >= RADIUS for pos in frames[t].xyz[1:])
                  for t in (wire-1, wire)), "Missing unique P1 #107 contact")
    travel(pilot, frames, axes, grounded, pilot.reached["throat"], pilot.contact, "portal")
    if pilot.crossing:
        throat, contact = pilot.reached["throat"], pilot.contact
        # #21's lower opening is centred at (69.764, -61.939).
        # Motion on the upper gallery cannot substitute for this passage.
        passage = []
        for t in range(throat+1, contact):
            x, y, z = frames[t].xyz[0]
            if (t in axes and t in grounded and frames[t].held[0] & UP
                    and 68.32 < x < 71.21 and -62.78 < y < -61.10 and abs(z+3.82) < .2
                    and frames[t-1].xyz[0][1]-y > .01):
                passage.append(y)
        check(throat in grounded and abs(frames[throat].xyz[0][2]+3.82) < .2
              and len(passage) >= 3 and passage[0] > -61.939 > passage[-1],
              "Missing supported #21 passage to #107")
        check(abs(frames[contact].xyz[0][2]+3.82) < .2
              and all(math.dist(frames[t].xyz[0], PORTAL) >= RADIUS for t in range(throat, contact))
              and all(math.dist(frames[t].xyz[0], PORTAL) < RADIUS
                      and all(math.dist(pos, PORTAL) >= RADIUS for pos in frames[t].xyz[1:])
                      for t in range(contact, wire+1)), "Unbound P1 #107 range crossing")
    owners, calls, follow, events = [], [], [], {}
    with path.with_suffix(".trace.ai").open() as stream:
        for line in stream:
            level, local, actor, rule, node, value = line.split()
            local = int(local)
            check(level == MAP, "Wrong exit visit")
            if node == "PORTAL_RANGE_SEAT":
                owners.append((local, actor, rule, value))
            if node in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"):
                calls.append((local, actor, rule, node, value))
            if actor == "107" and trigger <= local <= call:
                events.setdefault((local, rule), []).append((node, value))
                if node == "eProc_SetPersoAbsolutePosition":
                    follow.append(local)
    check(owners == [(trigger, "107", "1", "1")] and events.get((trigger, "1"), [])[:2] == [
          ("eFunc_DistanceToPerso", "-1"), ("eCond_Lesser", "1")], "Missing native range owner")
    check(("eFunc_GenerateObject", "-1") in events.get((launch, "1"), ())
          and ("eCond_Alw_IsMine", "1") in events[launch, "1"]
          and len(follow) >= 3 and launch < follow[0] and follow[-1] == finish
          and all(("eCond_Alw_IsMine", "1") in events.get((t, "1"), ()) for t in follow)
          and ("eCond_Equal", "1") in events[finish, "1"]
          and any(launch <= t <= finish and key[1] > 65536 and key[2:] == (0, 16, 0, 3, 9)
                  for _, t, key in visit["rows"]), "Missing owned #107 child ride")
    check(calls == [(call, "107", "21", "eProc_ChangeMap", "-1")]
          and events[call, "21"] == [("eCond_Equal", "1"), ("eProc_ChangeMap", "-1")]
          and ("eProc_SetUsedExitIdentifier", "-1") in events.get((call, "1"), ()), "Wrong #107 selector or ChangeMap")
    return dict(actor=107, seat=1, trigger=wire, native_call=call, ride_ticks=len(follow))


def committed(folder, before, tick, rows):
    prior, incoming, ledger, record = before
    game, entry, carried, candidate = hub.saved(folder)
    check(game.level.lower() == TARGET and game.previous == MAP and game.campaign_id == prior.campaign_id
          and game.revision == prior.revision+1 == 8 and game.visited == prior.visited+(game.level,)
          and ledger == carried, "Not the next committed Bast_22 visit")
    if candidate:
        stamp, row, state, _ = candidate
        positions = tuple(map(float, row.split()[3:]))
        check(stamp > tick and stamp in rows and rows[stamp]["level"] == TARGET
              and len(positions) == 12 and positions == positions[:3]*4
              and math.dist(positions[:3], rows[stamp]["xyz"][0]) < .001
              and tuple(rows[stamp]["held"]) == IDLE
              and cp.retains_progress(game.level, state, entry)
              and bast.inventory(state) == rows[stamp]["flags"]+rows[stamp]["cells"],
              "Unbound Bast_22 checkpoint overlap")
    check((folder/"transition.txt").read_text().lower().split() == [str(tick), TARGET]
          and (folder/"exit-proof.txt").read_text().lower().split() == [str(tick), LEVEL, TARGET, "0"]
          and list(map(int, (folder/"transition-entry.txt").read_text().split())) == [tick, *game.entry]
          and len(game.entry) == 3 and game.entry[:2] == (150, 1),
          "Missing natural Bast_20 departure or entry identifiers")
    check(cp.valid_entry(entry, game.level, tick) and entry == (folder/"checkpoint-state.exit").read_bytes()
          == (folder/"final/checkpoint-state.entry").read_bytes()
          and cp.retains_progress(MAP, entry, incoming, record[2])
          and bast.inventory(entry) == rows[tick+1]["flags"]+rows[tick+1]["cells"]
          and tuple(rows[tick+1]["held"]) == IDLE, "Unbound Bast_22 World transfer")
    path = folder/"collectibles.exit"
    outgoing = path.read_bytes() if path.exists() else None
    check(cp.read_ledger(folder/"campaign.json", game.campaign_id, MAP) == outgoing
          and (outgoing is None or cp.ledger_items(outgoing, MAP, tick))
          and cp.weighted_items(record[2]) <= cp.weighted_items(outgoing), "Uncommitted Bast_20 ledger")
    return game.revision


def gate_events(path, ride58):
    """Local AI ticks only. A complete #58 rule is needed on the launch tick."""
    calls = ["eProc_ChangeComport", "eProc_ChangeComportReflex"]
    conditions = ["eCond_CmtIdentifierContainsMask", "eCond_CollideWithGround"]
    nodes = conditions+calls if ride58 else calls
    expected = list(zip(nodes, ("1", "1", "-1", "-1"))) if ride58 else calls
    hits, writes, reads, changes, springs = set(), {}, set(), set(), {}
    with path.with_suffix(".trace.ai").open() as stream:
        for line in stream:
            level, local, actor, rule, node, value = line.split()
            check(level == MAP, "Wrong gate visit")
            uid, t = int(actor), int(local)
            if uid == 58 and rule == "1" and node in nodes:
                # Through R11 only the names and order of the two calls mattered.
                springs.setdefault(t, []).append((node, value) if ride58 else node)
            if uid == 32 and rule == "1":
                if (node, value) == ("eCond_IsCustomBitSet", "1"):
                    reads.add(t)
                if t in reads and node == "eProc_ChangeOneCustomBit":
                    changes.add(t)
            if (node, value) == ("eCond_HitByCollider", "1"):
                hits.add((uid, t, rule))
            if (uid, t, rule) in hits and node == ("eProc_ChangeManyCustomBits" if uid == 42
                                                    else "eProc_ChangeOneCustomBit"):
                writes.setdefault(uid, set()).add(t)
    return writes, changes, [t for t, ops in springs.items() if ops == expected]


def gates(path, visit, clock, pilot, frames):
    """Require the retail hit, write and downstream action, not just fire inputs."""
    pairs = ((42, 22),) if pilot.origin == 99 else ((116, 32), (43, 21))
    writes, changes, springs = gate_events(path, pilot.ride58)
    result = {}
    if pilot.origin == 76:
        result[58] = [t for t in springs
                      if clock[pilot.reached["threshold"]] < t < clock[pilot.reached["spring"]]]
        check(result[58], "Missing native #58 bounce")
    for uid, door in pairs:
        start = pilot.reached[{42: "loft", 116: "threshold", 43: "gunner"}[uid]]
        end = pilot.reached[{42: "door", 116: "hall", 43: "well"}[uid]]
        shots = [clock[t] for t in range(start, end) if frames[t].held[pilot.index] & FIRE]
        valid = [t for t in writes.get(uid, ()) if shots and shots[0] <= t < clock[end]]
        # #32 starts in I5 and remains in I6. Its signal response is a
        # bit write and animation, not an intelligence transition.
        replies = changes if door == 32 else {
            local for _, local, key in visit["rows"] if key[1] == door and not key[4]
            and key[5:] == ((2, 3) if door == 22 else (4, 3))}
        check(valid and any(min(valid) <= local <= clock[end] for local in replies),
              f"Unproven #{uid} hit or #{door} response")
        result[uid] = min(valid)
        if pilot.ride58 and door == 32:
            result[32] = min(t for t in replies if t >= result[uid])
    return result


def landings(path, visit, clock, native):
    """Pool FRAME uses wire ticks; T59 matches the local AI and allocation edges."""
    replay = bast.pool_frames
    last = max(clock)

    def local_frames(pool, launch):
        for frame in replay(pool, launch):
            if frame.tick > last:
                break
            check(frame.tick in clock, "Unbound Bast_20 pool frame")
            yield replace(frame, tick=clock[frame.tick])

    with patch.object(bast, "pool_frames", local_frames):
        return bast.landings(path, visit, clock, native)


def approach_proof(pilot, frames, axes, grounded, clock, events, result):
    approach = pilot.approach
    check(approach.revision == 2 and pilot.landing and approach.bait, "Missing T59 approach or landing")
    landing = {t: f for t, f in frames.items() if t <= pilot.landing}
    proof = dict(approach.snapshot(), native=result["native"], driven={})
    begin = pilot.started
    for name, *_ in bast.ONWARD:
        end = approach.reached.get(name, approach.bait)
        proof["driven"][name] = bast.travel(landing, axes, grounded, begin, end, name)
        begin = end
    proof["trapdoor"] = bast.trapdoor(proof, events, clock, landing, grounded, pilot.visible)
    bast.prove_dodge(proof, clock, landing, axes, grounded)
    result.update(trapdoor=proof["trapdoor"], driven=proof["driven"])


def recovery_proof(pilot, frames, axes, grounded, edges, clock, *, gallery=False):
    walk = pilot.walk27 if gallery else pilot.walk81
    axis, direction, name, uid = (0, RIGHT, "gunner", 27) if gallery else (1, UP, "guard81", 81)
    rest, request, echo, brake, release = (walk[k] for k in ("rest", "request", "echo", "brake", "release"))
    end = pilot.reached[name]
    down = pilot.down27 if gallery else pilot.guard_down
    retired = pilot.first_retired27 if gallery else pilot.retired81
    check(down < rest <= request-7 and retired <= request < echo <= brake < release <= end
          and all(t in grounded for t in range(rest, end+1))
          and all(frames[t].held == IDLE for t in range(rest, echo))
          and all(frames[t].held == (direction, 0, 0, 0) for t in range(echo, release))
          and all(frames[t].held == IDLE for t in range(release, end+1))
          and brake in axes and frames[request].xyz[0][axis]-frames[brake].xyz[0][axis] > .4
          and sum(t in axes and frames[t-1].xyz[0][axis]-frames[t].xyz[0][axis] > .02
                  for t in range(echo, brake+1)) >= 3,
          f"Missing supported #{uid} recovery walk")
    ray = [(t, k[4:]) for t, k in edges if k[:4] == (1, 0, 0, 0) and clock[rest] <= t <= clock[end]]
    check([edge for _, edge in ray] == [(19, 2), (2, 37), (37, 2)] and ray[0][0] == clock[rest]
          and clock[echo] <= ray[1][0] <= clock[brake] and clock[release] <= ray[2][0],
          f"Missing native #{uid} recovery")
    return walk


def telescope_proof(pilot, frames, axes, grounded, visit, clock):
    """#79's stationary WORLD root cannot prove its panels have descended."""
    line, run, grab, top = (pilot.reached[name] for name, *_ in TELESCOPE)
    check(pilot.guard_live < pilot.guard_down < pilot.retired81 <= pilot.ready79 <= line-LOWER79
          and line < run == pilot.jumps["telescope"]["request"] < grab < top == pilot.jumps["sill"]["request"]
          and line in grounded and frames[line].held == IDLE and run in axes and frames[run].held[0] == LEFT
          and frames[top].xyz[0][2]-frames[grab].xyz[0][2] > 8, "Missing #79 run or climb")
    edges = [(t, key[1:]) for _, t, key in visit["rows"] if not key[4] and t <= clock[top]]
    check(any(clock[pilot.guard_down] <= t <= clock[pilot.retired81] and
              k[:4] == (81, 18, 25, 0) and k[-1] == 8 for t, k in edges)
          and any(t <= clock[pilot.retired81] and k == (80, 32, 46, 0, 1, 2) for t, k in edges),
          "Missing #81 defeat or #80 relay")
    panels = [(t, k[4:]) for t, k in edges if k[:4] == (79, 31, 45, 0)]
    check([edge for _, edge in panels[-2:]] == [(5, 2), (2, 4)]
          and panels[-2][0]+68 <= panels[-1][0] < clock[run], "Missing extended #79 at takeoff")
    proof = dict(defeat=pilot.guard_down, retired=pilot.retired81, extended_local=panels[-1][0], run=run)
    if pilot.walk81:
        proof["recovery"] = recovery_proof(pilot, frames, axes, grounded, edges, clock)
    return proof


def ceiling_proof(pilot, frames, rows, axes, grounded, visit, clock):
    """Distinguish a driven hang and deliberate drop from a fall or hover."""
    leap = pilot.jumps["sill"]
    grip, request, echo, off = (leap.get(k) for k in ("grip", "drop", "detach", "off"))
    end = pilot.reached["sill"]
    check(grip and request and echo and off and leap["released"] < grip < request < echo <= request+12
          and echo < off <= echo+12 and off < end-3 and frames[request].held == IDLE
          and rows[request]["pose"][0] >> 16 in (11, 14)
          and all(not frames[t].held[0] & JUMP for t in range(leap["released"], echo))
          and all(frames[t].held[0] == JUMP for t in range(echo, off)) and frames[off].held == IDLE,
          "Missing fresh ceiling drop")
    west = sum(frames[t-1].xyz[0][0]-frames[t].xyz[0][0] for t in range(grip+1, request)
               if t in axes and frames[t].held[0] & RIGHT and rows[t]["pose"][0] >> 16 == 10)
    check(west > 3.5 and all(t not in grounded and 19.5 < frames[t].xyz[0][2] < 21.3
                             for t in range(grip, echo))
          and all(t in grounded and frames[t].held == IDLE for t in range(end-3, end+1))
          and pilot.reached["threshold"] in grounded, "Missing driven ceiling or supported sill")
    edges = [(t, key[4:]) for _, t, key in visit["rows"] if key[1:4] == (1, 0, 0)
             and clock[leap["applied"]] < t <= clock[echo]]
    grabs = [t for t, (kind, a, b) in edges if kind == 0 and a in (4, 27) and b == 32]
    check(len(grabs) == 1 and grabs[0] <= clock[grip] and (grabs[0], (1, 5, 6)) in edges
          and all(a in (31, 32) and b in (31, 32) for t, (kind, a, b) in edges
                  if kind == 0 and grabs[0] < t < clock[echo])
          and (clock[echo], (0, 31, 3)) in edges and (clock[echo], (1, 6, 3)) in edges,
          "Missing native ceiling attachment or release")
    if pilot.crossing:
        changes = [(t, a, b) for t, (kind, a, b) in edges if not kind and grabs[0] < t < clock[echo]]
        check(changes and changes[-1][1:] == (32, 31) and changes[-1][0] <= clock[request]
              and all(frames[t].held == IDLE and over_sill(frames[t].xyz[0])
                      and math.dist(frames[t].xyz[0], frames[t-1].xyz[0]) <= .005
                      for t in range(request, echo)), "Missing stationary ceiling drop over sill")
        if not pilot.neutral_sill:
            check(all(abs(frames[t].xyz[0][2]-17.7) <= .15
                      and math.dist(frames[t].xyz[0][:2], FORT[7][1:3]) <= .3
                      for t in range(end-3, end+1)), "Wrong ceiling landing")
    if pilot.neutral_sill:
        touchdown_proof(frames, rows, grounded, visit, clock, off, end)
        threshold = pilot.reached["threshold"]
        check(sum(t in axes and t in grounded and bool(frames[t].held[0] & UP)
                  and frames[t-1].xyz[0][1]-frames[t].xyz[0][1] > .01
                  and 134.633 < frames[t].xyz[0][0] < 137.972 and abs(frames[t].xyz[0][2]-17.7) <= .2
                  for t in range(end+1, threshold+1)) >= 5, "Missing supported south sill crossing")
    return dict(grab_local=grabs[0], west=west, drop=echo)


def touchdown_proof(frames, rows, grounded, visit, clock, off, end):
    """Neutral descent to the upper lip; a floor-height flight pose is not support."""
    first = end-3
    check(rows[first]["pose"][0] >> 16 == 3 and all(frames[t].held == IDLE for t in range(off, end+1))
          and all(t not in grounded for t in range(off, first))
          and all(t in grounded and abs(frames[t].xyz[0][2]-17.7) <= .15
                  and math.dist(frames[t].xyz[0][:2], SILL_FOOT) <= .3
                  and math.dist(frames[t].xyz[0], frames[t-1].xyz[0]) < .04
                  for t in range(first, end+1)), "Missing neutral ceiling touchdown")
    edges = [key[4:] for _, local, key in visit["rows"]
             if local == clock[first] and key[1:4] == (1, 0, 0)]
    check(edges == [(0, 3, 41), (1, 3, 1), (0, 41, 2), (1, 1, 4)], "Missing native sill landing")


def well_stride(previous, pos, clip, held):
    x, y, z = pos
    dx, dy = x-previous[0], y-previous[1]
    return (held == DOWN and clip in (2, 193) and abs(z-5.61) < .3 and abs(z-previous[2]) < .04
            and -62.3 <= y <= -61.45 and .12 <= dy <= .18 and abs(dx) <= .035
            and 67 < x+8*dx < 72.5)


def well_proof(pilot, frames, rows, axes, grounded):
    end = pilot.reached["well"]
    flight = wall.jump_proof(pilot, "well", frames, rows, axes, grounded, end)
    leap = pilot.jumps["well"]
    if pilot.well_run:
        first, echo = leap["request"], leap["applied"]
        check(first in axes and echo in axes and well_stride(
              frames[first-1].xyz[0], frames[first].xyz[0], rows[first]["pose"][0] >> 16, frames[first].held[0])
              and frames[echo].held[0] == (DOWN | JUMP)
              and all(t in grounded and t in axes and frames[t].held[0] == DOWN
                      and frames[t].xyz[0][1] > frames[t-1].xyz[0][1] for t in range(first, echo)),
              "Missing supported north well run")
    rim = [frames[t].xyz[0][1] for t in range(leap["applied"], end)
           if t in axes and t not in grounded and frames[t].held[0] & DOWN
           and frames[t].xyz[0][2] > 8 and frames[t].xyz[0][1]-frames[t-1].xyz[0][1] > .01]
    check(pilot.reached["aim43"] <= leap["request"] and abs(frames[leap["request"]].xyz[0][2]-5.61) < .3
          and rim and rim[0] < -58.65 and rim[-1] > -57.39 and end in grounded
          and abs(frames[end].xyz[0][2]+3.82) < .2, "Missing jump over well rim")
    return flight


def spring_proof(pilot, frames, rows, axes, grounded, visit, clock, signals):
    """Bind the final launch to #58, the airborne passage and the dry west ramp."""
    begin, end = pilot.reached["threshold"], pilot.reached["spring"]
    check(pilot.bounces and begin < pilot.bounces[-1] < end, "Missing #58 impulse")
    kick = pilot.bounces[-1]
    local = clock[kick]
    edges = [key[4:] for _, t, key in visit["rows"] if t == local and key[1:4] == (1, 0, 0)]
    # #58 acts on the floor collision before Ray acquires a dry standing
    # sample. Its rule and the same-tick P1 launch edges are mandatory.
    check(signals[58] and local == max(signals[58])
          and edges[-4:] == [(0, 10, 25), (1, 14, 16), (0, 25, 4), (1, 16, 5)]
          and spring_launch(frames[kick-1].xyz[0], frames[kick].xyz[0], rows[kick]["pose"][0] >> 16),
          "Unbound native #58 launch")
    lip, _, top = SPRING_LIP
    crossing = next((t for t in range(kick+1, end) if frames[t-1].xyz[0][0] >= lip > frames[t].xyz[0][0]), None)
    check(crossing and signals[116] <= signals[32] < clock[crossing] and any(
          t in axes and frames[t].held[0] == (RIGHT | FIRE) and 5 < frames[t].xyz[0][2] < 11
          for t in range(begin, crossing) if clock[t] <= signals[116]), "Missing west shot before spring exit")
    _, y, z = frames[crossing].xyz[0]
    if pilot.clearance:
        check(crossing in axes and frames[crossing].held[0] & RIGHT and not any(
              clock[begin] <= t <= clock[end] and key[1:5] == (1, 0, 0, 0) and key[-1] == 38
              for _, t, key in visit["rows"]), "Undriven spring crossing or native grab")
    west = sum(frames[t-1].xyz[0][0]-frames[t].xyz[0][0] for t in range(kick+1, end)
               if t in axes and t not in grounded and frames[t].held[0] & RIGHT and frames[t].xyz[0][2] > 12)
    check(-63.2722 < y < -59.1789 and top <= z < 21.5223 and west > 1
          and all(t not in grounded for t in range(kick, crossing+1))
          and all(not frames[t].held[0] & JUMP or frames[t].xyz[0][2] >= top for t in range(begin, crossing+1))
          and all(t in grounded and on_ramp(frames[t].xyz[0]) for t in (end-1, end)),
          "Missing driven #58 clearance or supported ramp")
    return dict(launch=kick, crossing=crossing, west=west)


def gallery_proof(pilot, frames, axes, grounded, visit, clock, hit):
    gunner, line, aim, run = (pilot.reached[k] for k in ("gunner", "line43", "aim43", "runup"))
    check(pilot.live27 and pilot.down27 and pilot.retired27
          and pilot.live27 < pilot.down27 < pilot.retired27 == gunner
          and any(clock[pilot.down27] <= t <= clock[gunner] and key[1:5] == (27, 18, 25, 0)
                  and key[-1] == 8 for _, t, key in visit["rows"]), "Missing native #27 defeat")
    fire = pilot.firing["aim43"]
    check(gunner < line < fire < aim < run < pilot.jumps["well"]["request"]
          and all(t in grounded and frames[t].held == IDLE for t in (gunner, line, fire, run))
          and any(t in axes and t in grounded and frames[t].held[0] == UP
                  for t in range(line, fire))
          and any(t in grounded and frames[t].held[0] == FIRE and clock[t] <= hit
                  for t in range(fire, aim))
          and hit < clock[aim] and any(hit <= t < clock[run] and key[1:] == (21, 14, 20, 0, 4, 3)
                                      for _, t, key in visit["rows"]), "Unbound #43 shot or #21 opening")
    proof = dict(defeat=pilot.down27, retired=gunner, fire=fire, runup=run)
    if pilot.walk27:
        edges = [(t, k[1:]) for _, t, k in visit["rows"]]
        proof["recovery"] = recovery_proof(pilot, frames, axes, grounded, edges, clock, gallery=True)
    return proof


def traversal(pilot, frames, rows, axes, grounded, path, visit, clock, result):
    check(result["movement"] and pilot.started in grounded, "No independent supported start")
    driven, flights = result.get("driven", {}), {}
    begin, i = pilot.depart or pilot.started, pilot.index
    if pilot.guide:
        check(pilot.depart and result["courtyard"].get("accepted"), "Missing #115 release")
        check(any(clock[begin] < t <= clock[pilot.reached["yard"]] and key[1:] == (1, 0, 0, 0, 2, 37)
                  for _, t, key in visit["rows"]), "Missing P1 yard run")
    if pilot.origin == 110:
        check(pilot.landing and result["trapdoor"]["landing"] == pilot.landing, "Unbound trapdoor landing")
        begin = pilot.landing
    for name, *_ in pilot.course:
        if name == "portal":
            break
        end = pilot.reached[name]
        if name in LEAPS or name in ("grab", "telescope"):
            # Only the original wall jump can supply driven flight; a
            # subsequent I31 -> I3 drop can itself show flight clip 6.
            until = pilot.jumps[name]["grip"] if pilot.ceiling and name == "sill" else end
            flights[name] = wall.jump_proof(pilot, name, frames, rows, axes, grounded, until,
                                            wall=name in ("loft", "sill"))
            if name in LEAPS:
                check(end in grounded, "Unsupported landing on "+name)
                if name == "island":
                    check(all(t in grounded and frames[t].held == IDLE
                              and math.dist(frames[t].xyz[i], MARKERS[75]) > 1.5 for t in range(end-3, end+1)),
                          "Missing supported island approach outside #75")
            else:
                check(rows[end]["pose"][i] >> 16 in wall.CLIMB, "Missing wall grab")
        elif name in WALLS:
            driven[name] = sum(rows[t]["pose"][i] >> 16 in wall.CLIMB and bool(frames[t].held[i] & 15)
                               and math.dist(frames[t].xyz[i], frames[t-1].xyz[i]) > .005
                               for t in range(begin+1, end+1))
            check(driven[name] >= 3, "Missing driven wall travel to "+name)
        elif name == "spring":
            # R12 checks the actual native launch after reading the gate signals.
            if not pilot.ride58:
                check(pilot.bounces and end in grounded and any(
                      frames[t].held[i] & JUMP and frames[t].xyz[i][2] < 5 for t in range(begin, end)),
                      "Missing trampoline approach and recovery")
        elif name in ("slide", "foot", "well"):
            driven[name] = sum(t in axes and math.dist(frames[t].xyz[i][:2], frames[t-1].xyz[i][:2]) > .01
                               for t in range(begin+1, end+1))
            check(driven[name] >= 5 and (name != "well" or end in grounded),
                  "Missing controlled descent to "+name)
            if pilot.crossing and name == "well":
                flights[name] = well_proof(pilot, frames, rows, axes, grounded)
        else:
            driven[name] = travel(pilot, frames, axes, grounded, begin, end, name)
        begin = end
    result.update(driven=driven, flights=flights)
    if pilot.tower79:
        result["telescope"] = telescope_proof(pilot, frames, axes, grounded, visit, clock)
    if pilot.ceiling:
        result["ceiling"] = ceiling_proof(pilot, frames, rows, axes, grounded, visit, clock)
    if pilot.origin in (99, 76):
        result["gates"] = gates(path, visit, clock, pilot, frames)
    if pilot.ride58:
        result["spring"] = spring_proof(pilot, frames, rows, axes, grounded, visit, clock, result["gates"])
    if pilot.clearance:
        result["gallery"] = gallery_proof(pilot, frames, axes, grounded, visit, clock, result["gates"][43])


def stopped_writes(folder, rows, *, result=None):
    """Only for a #76 replay without an exit. Never admit a tail sequence as input."""
    with (folder/"inputs.jsonl").open() as stream:
        records = list(map(json.loads, stream))
    last = max(rows)
    if not any(t is not None and t > last and cmd.startswith("INPUTT ") and int(cmd.split()[2])
               for _, t, cmd in records):
        return exit30.checked_writes(records, rows)

    # Party.send snapshots the current command before the driver can stop.
    # LoggedWriter stamps each socket with its latest WORLD, which may be
    # ahead of the last processed peer frame. Require a complete heartbeat
    # identical to the last applied quartet and immediate four-seat release.
    check(len(records) >= 12 and last-1 in rows, "Short shutdown journal")
    sent = exit30.checked_writes(records[:-8], rows)
    prior, stamp = records[-12][1], records[-8][1]
    seq = int(records[-12][2].split()[1])
    held = tuple(rows[last]["held"])
    check(type(stamp) is int and last < stamp <= last+2 and type(prior) is int and last-3 <= prior < last
          and all(t is None or t <= last for _, t, _ in records[:-8])
          and held[0] in (UP, DOWN, LEFT, RIGHT) and held[1:] == IDLE[1:] and tuple(rows[last]["sent"]) == IDLE
          and all(tuple(rows[t]["sent"]) == held for t in range(prior, last))
          and sent.get((1, seq)) == (prior, held[0]), "Unrequested player input")
    expected = [[seat, tick, f"INPUTT {number} {mask} {tick} 16385"]
                for number, tick, masks in ((seq, prior, held), (seq+1, stamp, held), (seq+2, stamp, IDLE))
                for seat, mask in enumerate(masks, 1)]
    check(records[-12:] == expected and all(type(i) is int and type(t) is int for i, t, _ in records[-12:]),
          "Invalid shutdown heartbeat or release")
    world, = folder.glob("session-*.world.log")
    with world.open("rb") as stream:
        tail = (parts for t, parts in enumerate(hub.host_frames(stream, min(rows), math.inf), min(rows))
                if t >= last)
        owner = shutdown_samples(tail, stamp-last, seq, held)
    path, = folder.glob("*.trace")
    clock = {}
    with path.with_suffix(".interaction.log").open() as stream:
        for line in stream:
            if line.startswith("LEVEL "):
                _, wire, native, level = line.split()
                if last <= int(wire) <= stamp:
                    check(int(wire) == last+len(clock) and level == MAP, "Invalid shutdown clock")
                    clock[int(wire)] = int(native)
    check(len(set(clock.values())) == stamp-last+1, "Missing shutdown clock")
    headings = exit30.headings(path, LEVEL, clock)
    check(all(headings.get(t) == {(1, held[0], owner, seq)} for t in range(last, stamp+1)),
          "Changed shutdown heading")
    if result is not None:
        result["shutdown"] = dict(last=last, stamp=stamp, owner=owner, mask=held[0],
                                  applied=seq, unapplied=seq+1, neutral=seq+2)
    return sent


def shutdown_samples(tail, lead, seq, held):
    """Prove continued old samples through the stamp, then neutral disconnect."""
    leases = None
    closed = False
    for offset, parts in enumerate(tail):
        owners = tuple(map(int, parts[b"OWNERS"]))
        samples = tuple(map(int, parts[b"SAMPLES"]))
        keys = tuple(map(int, parts[b"KEYS"][:4]))
        if offset <= lead:
            leases = leases or owners
            check(owners == leases and len(set(owners)) == 4 and min(owners) > 0 and keys == held
                  and samples == tuple(v for owner in owners for v in (owner, seq))
                  and not any(map(int, parts[b"LIFE"]+parts[b"EGATE"]+parts[b"SCENE"])),
                  "Changed shutdown sample")
        else:
            check(keys == IDLE and len(owners) == 4 and len(samples) == 8
                  and (not closed or owners == IDLE and not any(samples))
                  and all(owner in (0, leases[i]) and samples[2*i:2*i+2] in ((0, 0), (leases[i], seq+2))
                          for i, owner in enumerate(owners)), "Applied shutdown heartbeat")
            closed = owners == IDLE and not any(samples)
    check(closed, "Missing shutdown disconnect")
    return leases[0]


def analyze(folder, start, before, result=None):
    result = {} if result is None else result
    first = start["base"]+1
    rows = {}
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), first):
            check(t == row["tick"] < first+start["limit"], "Missing or excess shared frames")
            rows[t] = row
    check(rows, "Missing shared frames")
    first_frame(rows[first], before[3])
    pilot = Pilot(start["origin"], start["revision"])
    result.update(mode="earned", complete=False, marker_complete=False, seat=pilot.index+1, restored=first-1,
                  origin=pilot.origin, goal=start["goal"], shared_ticks=len(rows), revision=7,
                  pilot_revision=start["revision"])
    # Reuse the two-visit driver audit: timed writes, owner generations,
    # all four host channels, peer digests, lock, headings and command replay.
    with patch.multiple(exit30, SOURCE=LEVEL, TARGET=TARGET), patch.multiple(
            lake, SOURCE=LEVEL, TARGET=TARGET, visible=visible):
        paths, visit, boundary, clock = exit30.visits(folder, first, max(rows))
        record = restored(folder, before, boundary)
        # Only a failed #76 visit can have this shutdown race. Checkpoints
        # and all two-visit replays always use the full strict journal.
        journal = (patch.object(exit30, "writes", partial(stopped_writes, result=result))
                   if pilot.ride58 and not boundary else nullcontext())
        with journal:
            frames, dest, axes, active = lake.replay(folder, rows, start, pilot, paths, clock, boundary, None, result)
        check(pilot.stop, "Truncated visit")
        result.update(pilot.snapshot(), exit_tick=boundary)
        end = pilot.contact or max(frames)
        generation, support = exit30.guest_ground(paths[0], clock, frames, first+1, end)
    check(generation == result["owners"][1] and not result["death"], "Wrong P2 mechanics generation or death")
    dry = wall.native_support(paths[0], pilot.index+1, clock[end])
    grounded = {t for t in frames if clock[t] in dry and (not pilot.index or t in support or t == end)}
    if pilot.origin == 76:
        result["courtyard"] = courtyard(pilot, paths[0], visit, clock, frames, rows, axes, grounded)
    for row in rows.values():
        if row["cells"] is not None:
            check(row["cells"][bast.MOVIE_WORD] & (1 << bast.MOVIE_BIT), "Lost World key 1094")
    if pilot.origin == 110:
        if pilot.started and pilot.approach.revision == 2:
            check(pilot.approach.in_range == pilot.started-RANGE_HOLD
                  and all(t in grounded and frames[t].held == IDLE
                          for t in range(pilot.approach.in_range, pilot.started+1)),
                  "Missing supported #110 release")
        result["native"], events = bast.scripts(paths[0], visit, clock)
        result["native"]["landings"] = landings(paths[0], visit, clock, result["native"])
        if pilot.landing:
            approach_proof(pilot, frames, axes, grounded, clock, events, result)
    if not boundary and pilot.stop != "observation_end":
        return result
    traversal(pilot, frames, rows, axes, grounded, paths[0], visit, clock, result)
    if not boundary:
        check(start["goal"] in MARKERS, "Missing native exit")
        receipt = checkpoint(folder, record, pilot, rows, grounded)
        result.update(complete=True, marker_complete=True, checkpoint=receipt, marker_release=end)
    else:
        check(pilot.origin == 76 and pilot.arrival == boundary+1, "Missing handoff")
        result["exit"] = native_exit(visit, paths[0], clock, frames, pilot, active, axes, grounded)
        result["revision"] = committed(folder, before, boundary, rows)
        if pilot.stop == "observation_end":
            arrival, = parse_trace(paths[1].read_bytes())
            (begin, kind, actor), (finish, done, other) = arrival["entries"]
            check((kind, actor, done, other) == ("BEGIN", 51, "END", 51)
                  and 0 < begin < finish <= clock[pilot.destination.release]
                  and all(tuple(r["sent"]) == IDLE for t, r in rows.items()
                          if t > boundary and clock[t] <= finish), "Missing native #51 release")
            arrival_save = hub.saved(folder)[3]
            if arrival_save:
                stamp = arrival_save[0]
                check(clock[stamp] > finish and all(tuple(rows[t]["sent"]) == IDLE
                      for t in range(boundary+1, stamp+1)), "Unexpected Bast_22 opening save")
                result["arrival_checkpoint"] = stamp
            exit30.destination_control(dest, pilot.destination.moves, axes,
                                       primary_pulse=pilot.destination.primary_pulse)
            result.update(complete=True, opening=dict(entry_begin=begin, entry_end=finish))
    return result


def audit(folder, depth=0):
    start = json.loads((folder/"start.json").read_bytes())
    name = start["source"]
    check(folder.name.startswith("bast20-cave-") and not list(folder.glob("DIAGNOSTIC-*"))
          and not any((folder/n).exists() for n in ("world.txt", "life.log"))
          and Path(name).name == name and name not in ("", "..") and type(start["limit"]) is int
          and type(start["revision"]) is int and start["revision"] in REVISIONS
          and (start["revision"] != 1 or name == SOURCE)
          and 120 <= start["limit"] <= 12000, "Invalid cave manifest")
    manifest, before = source_proof(folder.parent/name, depth, start["revision"])
    check(all(start[k] == v for k, v in manifest.items()), "Changed checkpoint provenance")
    return analyze(folder, start, before)


async def record(args):
    root = ROOT/"buildlogs/evidence"
    check(args.route.resolve().parent == root.resolve(), "Use a sibling earned Bast_20 capture")
    folder = Path(tempfile.mkdtemp(prefix="bast20-cave-", dir=root))
    print("Evidence", folder, flush=True)
    pilot, result = None, dict(complete=False, marker_complete=False)
    try:
        start, before = stage(args.route, folder)
        start.update(limit=args.limit, host_sha256=host_hash(HOST))
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        pilot = Pilot(start["origin"], start["revision"])
        clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        trace, common = host.engine_trace, exit30.common

        def launch(env, box, level, *params):
            path = trace(env, box, level, *params)
            if level.lower() == LEVEL:
                check(env.get("OSO_CAMPAIGN") == "1" and env.get("OSO_TICK_BASE") == str(start["base"])
                      and (box/"restore.txt").read_bytes() == before[3][1], "Not the requested CP2")
                env["OSO_TARGET_LOG"] = str(path.with_suffix(".target.log"))
                if pilot.origin == 110:
                    env["OSO_INCOMING_LOG"] = str(path.with_suffix(".incoming.log"))
            else:
                # The host reuses env at the boundary. Keep visits separate.
                env.pop("OSO_TARGET_LOG", None)
                env.pop("OSO_INCOMING_LOG", None)
            return path

        def agreed(peers, tick):
            row, frame = common(peers, tick)
            if tick == start["base"]+1:
                first_frame(row, before[3])
            if pilot.guide:
                pilot.observe(row, peers[0].client.world.pop(tick))
            return row, frame

        guest = patch.object(route, "Guest", lake.LakeGuest) if pilot.guide else nullcontext()
        with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", launch), \
                patch.multiple(exit30, WATCH=WATCH[pilot.origin], common=agreed), guest:
            await exit30.attempt(folder, start, pilot)
        check(host_hash(HOST) == start["host_sha256"] and route.hashes(args.route) == start["files"],
              "Changed host or checkpoint source")
        analyze(folder, start, before, result)
        check(result["complete"], "Incomplete Bast_20 cave leg")
    except BaseException as exc:
        if pilot:
            result.update(pilot.snapshot())
        result.update(complete=False, error=repr(exc))
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--route", type=Path, help="Record one leg from an earned Bast_20 checkpoint")
    mode.add_argument("--audit-source", type=Path, help="Offline check of the next resume source")
    mode.add_argument("--audit", type=Path, help="Offline replay of a cave directory")
    cli.add_argument("--limit", type=int, help="Additional shared frames (default 6000)")
    args = cli.parse_args(argv)
    if not args.route and args.limit is not None:
        cli.error("Audit uses recorded controls")
    args.limit = 6000 if args.limit is None else args.limit
    if not 120 <= args.limit <= 12000:
        cli.error("--limit must be in 120..12000")
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.audit_source:
        print(json.dumps(source_proof(args.audit_source)[0], indent=2))
    elif args.audit:
        print(json.dumps(audit(args.audit), indent=2, allow_nan=False))
    else:
        asyncio.run(record(args))
