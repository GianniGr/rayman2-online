"""Four-peer marker 48 restore, Learn_30 course and native Learn_31 handoff.

python -B -m qa.learn30_exit --gate buildlogs/evidence/learn30-gate-l391ylxm --seat 1 --limit 6000
python -B -m qa.learn30_exit --audit buildlogs/evidence/learn30-exit-...

The seat earning CP2 and the onward driver are separate. R15 records the
seat selected by actor 73; an approach alone is not proof of an owned exit.
"""
import argparse
import asyncio
import hashlib
import json
import math
import shutil
import tempfile
from pathlib import Path
from unittest.mock import patch

from abilities.early_route import JUMP
from campaign.compile_events import parse_trace
from campaign.hub_resume_probe import DestinationControls
from net import checkpoints as cp, host
from qa import hub_destination as hub, learn30_gate_route as gate, learn30_route as route
from qa.checkpoint_live import world_fields
from qa.controls_live import Frame, IDLE, ROOT, check, motion
from qa.parallel_live import HOST, host_hash
from qa.story_live import Party, StoryPeer


SOURCE, TARGET = "learn_30", "learn_31"
WATCH = route.ai_watch(73, 1, 48, 93, 51, 72, 31, 16)
OLD_PORTAL = (-181.753, 321.039, 25.3394)
PORTAL = (-181.75255, 321.03949, 25.33937)
REVISION = 5
# Learn_31's arrival ramp needs a longer turn. In the first earned visit
# the 18-tick reverse pulse ended while Rayman was still rotating.
PRIMARY_PULSE = 30

# Retail collision strips 0x3fb08, 0x421ec, 0x81a78, 0x7e170, 0x89900,
# 0x88688 and 0x7b8b0. Each target has a floor height: the
# outgoing tunnel runs BELOW the marker, and the switchback overlaps itself.
TUNNEL = (
    ("east", -88, 270.6, 1.4), ("bend", -83.7, 270, .8),
    ("falls", -80.8, 266.7, -.3), ("south", -81.4, 262.3, -1.7),
    ("turn", -85.9, 258.5, -4.2), ("tunnel", -94.1, 256.1, -8.3),
    ("underpass", -109.9, 255.1, -10.8), ("mouth", -126, 258.5, -9),
)
# qqpck6hf walked off triangle 29/30/28 at tick 5585. The plane at
# z=-13.1 is lethal. Traverse 29/98/41 and 19/11/98 instead, then round
# vertex 60 on its west side before turning up the narrow 60/64/97 spit.
SHORE = (
    ("elbow", -129.6, 258.1, -9), ("south_bank", -135, 253.8, -9.3),
    ("inlet", -142.5, 249.7, -9.6), ("narrows", -152, 246.8, -10),
    ("shoal", -159.4, 242.9, -10.2), ("cove", -171.4, 238.7, -7.6),
    ("west", -181.5, 242.7, -5.7), ("headland", -191.5, 248.5, -4.1),
    ("point", -195, 256, -4.2), ("spit", -193.6, 262.6, -5.2),
    ("bank", -189.4, 270, -6.3),
)
ASCENT = (
    ("ramp", -186.8, 277.6, -7.3),
    ("rise", -193.3, 283, -4.2), ("ridge", -198.4, 288, -1),
    ("runup", -202.7, 292.1, 1.7), ("bridge", -204, 295.6, 4),
    ("gallery", -197.7, 299.5, 4.2), ("gallery_end", -181.4, 296.5, 8),
    ("lower_step", -174.6, 295, 7.6), ("middle_step", -176.9, 301.9, 11.6),
    ("upper_step", -181.9, 304, 15.8),
)
OLD_FINISH = (
    ("trunk", -180.8, 307.2, 15.8),
    ("crown", -177.4, 307.3, 21.3), ("lip", -180.7, 310.1, 26.3),
    ("exit", *OLD_PORTAL),
)
# m7po8tlb reached the upper roof. The eastern overhang deflected the
# jump at z=20.78. Turn west toward the two Souf_pti bellows instead.
# WORLD gives the fixed roots, not the current height of their plates.
BELLOWS = {
    "lower_pump": (93, -192.851, 294.922, 19.0296),
    "upper_pump": (51, -189.627, 301.075, 22.3845),
}
V3_COURSE = TUNNEL+SHORE+ASCENT+(
    ("roof", -185.4, 298, 15.1), ("takeoff", -188.7, 296, 15.1),
    *((name, x, y, z) for name, (_, x, y, z) in BELLOWS.items()),
    ("lip", -185.3, 311.3, 27.1), ("exit", *OLD_PORTAL),
)
V2_COURSE = TUNNEL+SHORE+ASCENT+OLD_FINISH
V1_COURSE = TUNNEL+(("pool", -151, 274, -13.1), ("shallows", -165.9, 289, -12.5),
                    ("bank", -178.1, 282.4, -9.3))+ASCENT+OLD_FINISH
# buildlogs/r15-crown.md: the moving mesh is 0xb87f0, with different
# scales and rotations. Land well inside each plate, not on its root.
FINISH = (
    ("roof", -182.4, 301, 15.67), ("corner", -182.4, 299.1, 15.54),
    ("west_run", -184.5, 297.5, 15.31), ("takeoff", -186.5, 296.5, 15.21),
    ("lower_pump", -191.5, 296, 19.3), ("upper_pump", -189, 302, 23),
    ("lip", -185.5, 311.5, 27.14), ("exit", -184, 312.5, 27.16),
)
COURSE = TUNNEL+SHORE+ASCENT+FINISH
COURSES = {1: V1_COURSE, 2: V2_COURSE, 3: V3_COURSE, 4: COURSE, 5: COURSE}
FINISH_START = len(COURSE)-len(FINISH)
LEAPS = {"bridge", "middle_step", "upper_step", "crown", "lip"}
GROUND = (0, 1, 2, 3, 8, 215)
# 15ma692l: starting to run on a moving floor goes 0 -> 12 -> 159
# -> 2, with 158 on braking. These clips must not cancel an established ride.
ON_PLATE = GROUND+(12, 158, 159)


def on_plate(name, pos):
    """Interior of each swept top, allowing the two-degree tilt and Z stroke."""
    x, y, z = pos
    if name == "lower_pump":
        return -194.6 < x < -189.85 and 294.45 < y < 297.55 and 17.35 < z < 21.35
    return (-192.8 < x < -184.7 and 300.2 < y < 305.35+.18*(x+193.75)
            and 19.45 < z < 26.4)


def lifting(heights):
    """P38: a 30 Hz stroke repeats heights, often for two or three wires."""
    recent = heights[-7:]
    if len(recent) < 7 or recent[-1]-recent[0] < .045:
        return False
    # A single landing correction or a run across a tilted top isn't a lift.
    steps = [b-a for a, b in zip(recent, recent[1:])]
    return min(steps) >= -.01 and sum(step > .015 for step in steps) >= 2


def source_proof(source):
    """Rebuild the entire earned chain, including the actual marker owner."""
    check(not source.name.startswith("diagnostic-") and not list(source.glob("DIAGNOSTIC-*")),
          "Diagnostic source")
    files = route.hashes(source)
    proof = gate.audit(source)
    check(proof["complete"] and proof["stop"] == "observation_end", "Incomplete gate route")
    marker = proof["checkpoint"]
    seat = proof["seat"]
    game, entry, ledger, record = hub.saved(source)
    recovery = host.recovery_report(source/"campaign.json", game)
    check(game.level.lower() == SOURCE and game.previous.lower() == "mapmonde"
          and game.revision == 5 and TARGET not in {v.lower() for v in game.visited}
          and record and recovery["selected"] == "primary" and record[0] == marker["checkpoint"]
          and record[1].startswith(b"CP2 Learn_30 ") and marker["mask"] == 15
          and marker["trigger"] == dict(actor=48, seat=seat, after_restore=False)
          and proof["owned_hit"]["seat"] == seat == proof["recipient"]
          and proof["switch_tick"] <= proof["key_tick"] < proof["passage"][0]
          < proof["passage"][1] < record[0] and files == route.hashes(source),
          "Expected earned primary marker 48 on revision 5")
    manifest = dict(source=source.name, files=files, base=record[0], marker_seat=seat,
                    switch=proof["switch_tick"], passage=proof["passage"], exit_revision=REVISION)
    return manifest, (game, entry, ledger, record)


def stage(source, folder):
    manifest, before = source_proof(source)
    for name in manifest["files"]:
        with (folder/name).open("xb") as out:
            out.write((source/name).read_bytes())
    check(manifest["files"] == route.hashes(folder) == route.hashes(source), "Changed staging source")
    return manifest, before


def positions(record):
    values = list(map(float, record[1].split()[3:]))
    check(len(values) == 12, "Missing CP2 roster")
    return [values[i:i+3] for i in range(0, 12, 3)]


class Pilot:
    def __init__(self, seat, revision=REVISION):
        check(revision in COURSES, "Unknown exit pilot")
        self.revision = revision
        self.course = COURSES[revision]
        self.portal = PORTAL if revision >= 4 else OLD_PORTAL
        self.index = seat-1
        self.stop = self.started = self.arrival = self.contact = None
        self.ready = self.leg = self.still = self.settled = 0
        self.reached = {}
        self.previous = self.press = self.jump = None
        self.ride = self.run = None
        self.rides = {}
        self.heights = []
        self.retries = 0
        self.backout = None
        self.destination = DestinationControls(primary_pulse=PRIMARY_PULSE if revision>=5 else hub.PULSE)

    def step(self, level, frame, free, poses):
        tick = frame.tick
        if level == TARGET:
            self.arrival = self.arrival or tick
            test = self.destination
            if test.release is None and free and not any(frame.held) and poses[0] >> 16 in (0, 3):
                test.release = tick
            command = test.step(not free, frame)
            if len(test.moves) == 5 and test.idle >= hub.RELEASE:
                self.stop = "observation_end"
            return command
        check(level == SOURCE and not self.arrival, "Unexpected map or return")
        pos = frame.xyz[self.index]
        if self.revision >= 2 and poses[self.index] >> 16 == 143 and pos[2] < -13:
            self.stop = "swamp_fall"
            return IDLE
        if not self.started:
            ready = (free and not any(frame.held) and poses[0] >> 16 in (0, 3)
                     and (self.revision < 4 or poses[self.index] >> 16 in (0, 3))
                     and math.dist(pos, gate.CHECKPOINT) < 4)
            self.ready = self.ready+1 if ready else 0
            if self.ready < hub.SETTLE:
                return IDLE
            self.started = tick
        if math.dist(pos, self.portal) < 10:
            self.contact = self.contact or tick
        if not free or self.contact:
            return IDLE
        if tick-next(reversed(self.reached.values()), self.started) > 720:
            self.stop = "blocked_"+self.course[self.leg][0]
            return IDLE
        mask = self.navigate(frame, pos, poses[self.index] >> 16)
        self.previous = pos
        return tuple(mask if j == self.index else 0 for j in range(4))

    def navigate(self, frame, pos, clip):
        tick = frame.tick
        grounded = clip in GROUND
        if self.revision >= 4 and self.leg >= FINISH_START:
            return self.finish(frame, pos, clip)
        name, *target = self.course[self.leg]
        if name in BELLOWS:
            return self.pump(frame, pos, grounded, name, target)
        distance = math.dist(pos[:2], target[:2])
        dz = pos[2]-target[2]
        if name in LEAPS:
            # Do not advance at the apex or on the gallery one storey down.
            landed = grounded and distance < 1.85 and abs(dz) < 1.05
            self.settled = self.settled+1 if landed else 0
            reached = self.settled >= 4
        else:
            reached = distance < (1 if name in ("runup", "lower_step", "trunk", "takeoff") else 1.55) and abs(dz) < 1.6
        if reached and self.leg < len(self.course)-1:
            self.reached[name] = tick
            self.leg += 1
            self.press = self.jump = None
            self.still = self.settled = 0
            if self.revision >= 4 and self.leg == FINISH_START:
                return self.finish(frame, pos, clip)
            name, *target = self.course[self.leg]
            if name in BELLOWS:
                return self.pump(frame, pos, grounded, name, target)
            distance = math.dist(pos[:2], target[:2])
            dz = pos[2]-target[2]
        direction = route.steer(pos, target) if distance > .65 else 0
        stalled = self.previous and math.dist(pos, self.previous) < .025 and direction
        self.still = self.still+1 if stalled else 0
        if self.press is None and ((name in LEAPS and grounded and dz < -1)
                                   or self.still >= 22 and (grounded or name == "bank")):
            self.press = tick
        if self.press is not None:
            if self.jump is None and frame.held[self.index] & JUMP:
                self.jump = tick
            age = tick-(self.jump or self.press)
            if age < 17 or 37 <= age < 105 and distance > 2.2 and dz > -.4 and not grounded:
                direction |= JUMP
            if age >= 85 and grounded:
                self.press = self.jump = None
                self.still = 0
        return direction

    def pump(self, frame, pos, grounded, name, target):
        """Revision 3 replay: 15ma692l stopped on #93 at the first turn clip."""
        t = frame.tick
        z = pos[2]
        distance = math.dist(pos[:2], target[:2])
        direction = route.steer(pos, target) if distance > .55 else 0
        if self.press is None:
            if not grounded:
                return direction
            self.press = t
        if self.jump is None:
            if not frame.held[self.index] & JUMP:
                if t-self.press >= 12:
                    self.stop = "unapplied_"+name
                    return 0
                return direction | JUMP
            self.jump = t
        age = t-self.jump
        if age < 17:
            return direction | JUMP
        if age < 40 or not grounded or distance > 1.85 or z < target[2]-2.6:
            self.settled = 0
            self.ride = self.run = None
            if age > 70 and grounded and z < 16.3:
                # Missed a moving plate: get clear of its underside and
                # repeat the approach rather than jumping into it in place.
                self.leg = next(i for i, point in enumerate(self.course) if point[0] == "roof")
                self.jump = self.press = None
                self.rides.clear()
                for key in ("roof", "takeoff", *BELLOWS):
                    self.reached.pop(key, None)
                return route.steer(pos, self.course[self.leg][1:])
            if 37 <= age < 105 and distance > 1.6 and not grounded:
                return direction | JUMP
            return direction
        self.settled += 1
        if self.settled < 4:
            return 0
        if self.ride is None:
            self.ride = dict(landed=t, low=z, high=z)
        ride = self.ride
        ride["low"] = min(ride["low"], z)
        ride["high"] = max(ride["high"], z)
        # Historical root-relative run-up.
        following = self.course[self.leg+1][1:]
        if self.run is None:
            if distance > .8:
                return direction
            high = z >= target[2]+.8 and z >= self.previous[2]
            if not high and t-ride["landed"] < 145:
                return 0
            self.run = t
        forward = route.steer(pos, following)
        if t-self.run < 9 and distance < 1.35:
            return forward
        self.reached[name] = t
        self.rides[name] = dict(ride, launch=t, z=z)
        self.leg += 1
        self.ride = self.run = self.jump = None
        self.still = self.settled = 0
        self.press = t
        return forward | JUMP

    def finish(self, frame, pos, clip):
        """Revision 4: keep east of #51 until clear of its deep south side."""
        t = frame.tick
        x, y, z = pos
        name, *target = self.course[self.leg]
        if self.backout is not None:
            if x < -184.6 or y > 297.8:
                return route.steer(pos, (-184, 296.6))
            if not self.backout:
                self.backout = t
            # Change phase on each missed approach, then run west again.
            if t-self.backout < 12+17*(self.retries % 3):
                return 0
            self.backout = None
        if name == "exit":
            return route.steer(pos, target)
        if name in BELLOWS or name == "lip":
            return self.flight(frame, pos, clip, name, target)
        if name in ("roof", "corner"):
            if y > target[1]+.08:
                return 1 | (4 if x < -182.85 else 8 if x > -181.9 else 0)
        elif name == "west_run":
            if x > -184.3 or y > 297.75:
                return route.steer(pos, target)
        elif name == "takeoff":
            if x > -186.25:
                return 9 if y > 296.85 else 10 if y < 295.85 else 8
            if clip not in GROUND or abs(z-target[2]) > .8:
                return 0
            self.press = t
        self.reached[name] = t
        self.leg += 1
        return self.finish(frame, pos, clip)

    def retry_roof(self, pos):
        self.retries += 1
        self.backout = 0
        self.leg = next(i for i, point in enumerate(self.course) if point[0] == "takeoff")
        for name, *_ in self.course[self.leg:]:
            self.reached.pop(name, None)
        self.rides.clear()
        self.ride = self.run = self.press = self.jump = None
        self.settled = 0
        return route.steer(pos, (-184, 296.6))

    def flight(self, frame, pos, clip, name, target):
        t = frame.tick
        x, y, z = pos
        distance = math.dist(pos[:2], target[:2])
        direction = route.steer(pos, target) if distance > .55 else 0
        if self.jump is None:
            if not frame.held[self.index] & JUMP:
                if t-self.press >= 12:
                    self.stop = "unapplied_"+name
                    return 0
                return (8 if name == "lower_pump" else 2) | JUMP
            self.jump = t
        age = t-self.jump
        if age < 17:
            return direction | JUMP
        if age < 37:
            return direction

        if age > 70 and clip in GROUND and 14.4 < z < 16.3:
            return self.retry_roof(pos)
        # A side impact on the next jump can put us back on the same
        # plate. Reacquire support there instead of steering into the wall.
        previous = self.course[self.leg-1][0]
        if (age > 55 and previous in BELLOWS and clip in GROUND and on_plate(previous, pos)):
            self.leg -= 1
            self.reached.pop(previous)
            self.rides.pop(previous)
            self.settled = 0
            return 0
        if name == "lip":
            if clip in GROUND and distance < 1.65 and abs(z-target[2]) < .85 and y > 310.2:
                self.settled += 1
                if self.settled >= 4:
                    self.reached[name] = t
                    self.leg += 1
                    return self.finish(frame, pos, clip)
                return 0
            self.settled = 0
        elif on_plate(name, pos) and clip in ON_PLATE:
            if self.ride is None:
                self.settled = self.settled+1 if clip in GROUND else 0
                if self.settled < 4:
                    return 0
                self.heights.clear()
                self.ride = dict(landed=t, low=z, high=z)
            return self.cross_plate(t, pos, name)
        else:
            self.settled = 0
            self.ride = self.run = None
        # Open the helicopter only after a distinct release near the apex.
        if (age < 105 and distance > 1.45 and clip not in ON_PLATE
                and (name != "lip" or z >= 26.85)):
            direction |= JUMP
        return direction

    def cross_plate(self, t, pos, name):
        x, y, z = pos
        ride = self.ride
        ride["low"] = min(ride["low"], z)
        ride["high"] = max(ride["high"], z)
        self.heights.append(z)
        rising = lifting(self.heights) and ride["high"]-ride["low"] > .2
        lower = name == "lower_pump"
        if not lower and "across" not in ride:
            if x < -187.55 or y < 302.95:
                return route.steer(pos, (-187, 303.5))
            ride["across"] = t

        # Stage a little south of the jump line. Allow for the command echo
        # and braking, especially after walking several units across #51.
        sx, sy, line, high = ((-191.15, 296.3, 296.85, 20.5) if lower else
                              (-186, 304.55, 305.25, 25))
        if self.run is None:
            if abs(x-sx) > .65 or y < sy-.42 or y > line+.36:
                return route.steer(pos, (sx, sy))
            if not rising or z < high-(.35 if lower else .7):
                return 0
            self.run = t
        if y < line:
            return 2 if abs(x-sx) < .6 else route.steer(pos, (sx, line+.25))
        if not rising or z < high:
            if not rising:
                self.run = None
            return 0
        self.reached[name] = t
        self.rides[name] = dict(ride, launch=t, x=x, y=y, z=z)
        self.leg += 1
        self.ride = self.run = self.jump = None
        self.settled = 0
        self.press = t
        return 2 | JUMP


def common(peers, tick):
    samples = [(p.samples[tick], p.inventory[tick], p.client.details[tick]) for p in peers]
    check(len(samples) == samples.count(samples[0]) == 4, f"Peer disagreement at {tick}")
    (level, scene, frame), inventory, (pose, lock, hp, credit, _) = samples[0]
    flags, cells = inventory or (None, None)  # Native teardown can omit both on EXIT.
    return dict(tick=tick, level=level, scene=scene, gate=lock, xyz=frame.xyz, held=frame.held,
                yaw=frame.yaw, pose=pose, hp=hp, credit=credit, flags=flags, cells=cells,
                world_sha256=[s[2][-1] for s in samples]), frame


async def drive(party, options, folder, start, pilot):
    await party.wait(lambda: options.port, "No listener", 20)
    with (folder/"inputs.jsonl").open("x", buffering=1) as inputs, \
            (folder/"frames.jsonl").open("x", buffering=1) as out:
        for seat in range(1, 5):
            client = await route.Guest.connect(f"127.0.0.1:{options.port}", claim=True)
            check(client.slot == seat, "Changed seat")
            client.writer = route.LoggedWriter(client, inputs)
            peer = StoryPeer(client, None)
            peer.inventory = {}
            party.peers.append(peer)
            client.writer.write(b"ACTIVE\nSCENES\nEXTRA\nKEYS\nFLAGS\nCELLS\nCREDITS\nGATES\nDETAILS\n")
            await client.writer.drain()
            party.tasks.append(asyncio.create_task(peer.receive()))
        party.tasks.append(asyncio.create_task(party.send()))
        tick = start["base"]
        end = tick+start["limit"]
        while not pilot.stop:
            await party.wait(lambda: min(party.ticks()) > tick, "Missing shared frame", 45)
            watermark = min(min(party.ticks()), end)
            for peer in party.peers:
                peer.client.fix_axis()
            while tick < watermark and not pilot.stop:
                tick += 1
                row, frame = common(party.peers, tick)
                free = not row["scene"] and not row["gate"] and min(row["hp"]) > 0
                command = pilot.step(row["level"], frame, free, row["pose"])
                if tick == end and not pilot.stop:
                    pilot.stop, command = "limit", IDLE
                out.write(json.dumps(dict(row, sent=command), allow_nan=False, separators=(",", ":"))+"\n")
            if command != party.inputs:
                check(all(p.client.heading_ack and p.client.timed_ack for p in party.peers),
                      "Missing timed heading acknowledgement")
                party.inputs = command
                await asyncio.gather(*(p.client.send_extended(m) for p, m in zip(party.peers, command)))


def preserve(box, destination):
    """Snapshot before next_map consumes transition-entry and change_map clears CP2."""
    destination.mkdir(exist_ok=True)
    for name in ("game.log", "checkpoint.log", "checkpoint.txt", "checkpoint-state.log",
                 "checkpoint-state.bin", "checkpoint-state.entry", "checkpoint-state.exit",
                 "collectibles.entry", "collectibles.exit", "transition.txt", "transition.tmp",
                 "transition-entry.txt", "exit-proof.txt", "campaign-rules-error.txt", "wipe.txt",
                 "restore.txt", "restore-result.txt", "restore-previous.txt", "checkpoint-state.previous"):
        if (box/name).is_file() and not (destination/name).exists():
            shutil.copyfile(box/name, destination/name)


async def attempt(folder, start, pilot):
    stop = folder/"stop"
    options = host.parse_args(["--story", "--campaign", str(folder/"campaign.json"), "--players", "4",
                               "--capacity", "4", "--port", "0", "--frames", str(start["limit"]+60),
                               "--pause-budget", "0", "--trace-dir", str(folder), "--record-world",
                               "--stop-file", str(stop)])
    options.on_ready = lambda port: setattr(options, "port", port)
    trace, changing, session = host.engine_trace, host.next_map, host.session
    acknowledge = host.Checkpoints.finish

    def launch(env, box, *args):
        if not (folder/"initial").exists():
            preserve(box, folder/"initial")
        env.update(OSO_AI_WATCH=WATCH, OSO_WATER_TRACE="1")
        return trace(env, box, *args)

    def departure(box, *args):
        preserve(box, folder)
        return changing(box, *args)

    def receipt(checkpoints):
        if checkpoints.requested and checkpoints.result.exists():
            path = folder/"initial/restore-result.txt"
            if not path.exists():
                shutil.copyfile(checkpoints.result, path)
        return acknowledge(checkpoints)

    async def finish(box, *args):
        try:
            return await session(box, *args)
        finally:
            preserve(box, folder/"final")
            if not (folder/"transition.txt").exists():
                preserve(box, folder)

    with patch.object(host, "engine_trace", launch), patch.object(host, "next_map", departure), \
            patch.object(host, "session", finish), patch.object(host.Checkpoints, "finish", receipt):
        engine = asyncio.create_task(host.run(options))
        party = Party(engine, [])
        try:
            await asyncio.wait_for(drive(party, options, folder, start, pilot), 90+start["limit"]/20)
        finally:
            stop.touch()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks, return_exceptions=True)
            await asyncio.gather(*(p.client.close() for p in party.peers), return_exceptions=True)
            await engine


def restored(folder, before, transferred, revision):
    _, incoming, _, record = before
    tick, row, state, _ = record
    initial = folder/"initial"
    check((initial/"checkpoint.txt").read_bytes() == (initial/"restore.txt").read_bytes() == row
          and (initial/"checkpoint-state.bin").read_bytes() == state
          and (initial/"checkpoint-state.entry").read_bytes() == (folder/"checkpoint-state.entry").read_bytes()
          == incoming, "Changed marker 48 pair or original entry")
    ack = initial/"restore-result.txt"
    if revision >= 2 or transferred or ack.exists():
        check(ack.read_bytes() == b"OK\n", "Unacknowledged primary restore")
    # A death can cause a *later* PLACEMENT save. It is not the requested
    # restore, and a visit with that replacement can never prove an exit.
    final_row = (folder/"checkpoint.txt").read_bytes()
    final_state = (folder/"checkpoint-state.bin").read_bytes()
    placement = None
    if (final_row, final_state) != (row, state):
        placement = int(final_row.split()[2])
        check(not transferred and placement > tick and cp.validate(final_row, final_state, "Learn_30", placement)
              and "CAPTURE "+final_row.decode().strip()+" PLACEMENT" in (folder/"checkpoint.log").read_text().splitlines(),
              "Unexpected replacement checkpoint")
    receipt = "RESTORE "+row.decode("ascii").strip()+" WIPE"
    for path in (folder, folder/"final"):
        receipts = [line for line in (path/"checkpoint.log").read_text().splitlines()
                    if line.startswith(("RESTORE ", "REJECT ", "ENTRY ", "REVISIT "))]
        expected = [receipt]
        if transferred and path != folder:
            expected.append("ENTRY Learn_31 PLAYER")
        check(receipts == expected, "Missing, rejected or fallback restore/entry")
        check(not any((path/name).exists() for name in ("wipe.txt", "campaign-rules-error.txt")),
              "Wipe or campaign error")

    # As in cage_restart.native_receipt, bind the native application to the
    # checksum, layout and exact actor IDs, not just the CP2 text coordinates.
    magic, _, _, lums, cages, yellow, count = cp.HEADER.unpack_from(state)
    offset = cp.HEADER.size + count*cp.ENTRY.size
    ids = [actor for actor, _, _ in cp.ENTRY.iter_unpack(state[cp.HEADER.size:offset])]
    layout = []
    for item in (cp.SCALAR, cp.ENEMY, cp.BINDING, cp.SCRIPT):
        layout.append(int.from_bytes(state[offset:offset+4], "little"))
        offset += 4+layout[-1]*item.size
    applied = [f"RESTORE Learn_30 {tick} {count} {lums} {cages} {yellow}",
               f"APPLIED Learn_30 {tick} {magic.decode()} {' '.join(map(str, layout))} {state[-4:][::-1].hex()}"]
    applied.extend(f"ITEM Learn_30 {tick} {actor}" for actor in ids)
    for path in (folder, folder/"final"):
        observed = (path/"checkpoint-state.log").read_text().splitlines()
        check(observed[:len(applied)] == applied and not any(line.startswith(("RESTORE ", "APPLIED ", "ITEM "))
              for line in observed[len(applied):]), "Missing exact native CP2 application")
    return placement


def committed(folder, before, tick):
    prior, incoming, ledger, record = before
    game, entry, carried, _ = hub.saved(folder)
    check(game.level.lower() == TARGET and game.previous == prior.level
          and game.campaign_id == prior.campaign_id and game.revision == prior.revision+1 == 6
          and game.visited == prior.visited+(game.level,) and ledger == carried,
          "Not the next committed Learn_31 visit")
    check((folder/"transition.txt").read_text().lower().split() == [str(tick), TARGET]
          and (folder/"exit-proof.txt").read_text().lower().split() == [str(tick), SOURCE, TARGET, "0"],
          "Missing natural Learn_30 departure")
    boundary, *params = map(int, (folder/"transition-entry.txt").read_text().split())
    # Actor 73 I2 r1 sets previous level 10, exit 1 before r2 selects Learn_31.
    check(boundary == tick and len(params) == 3 and params[:2] == [10, 1]
          and tuple(params) == game.entry, "Wrong native entry parameters")
    check(cp.valid_entry(entry, game.level, tick) and entry == (folder/"checkpoint-state.exit").read_bytes()
          == (folder/"final/checkpoint-state.entry").read_bytes()
          and cp.retains_progress(prior.level, entry, incoming, record[2]), "Unbound World transfer")
    saved = world_fields(record[2])
    arrived = world_fields(entry)
    for index, mask in ((gate.CELL, gate.MASK), (0, 0xc0)):
        key = f"42[{index}]"
        required = int.from_bytes(saved[key][-1], "little") & mask
        check(int.from_bytes(arrived[key][-1], "little") & required == required, "Lost Learn_30 key")
    # Temporary map contacts in OSC5 need not become permanent OSL entries.
    path = folder/"collectibles.exit"
    outgoing = path.read_bytes() if path.exists() else None
    check(cp.read_ledger(folder/"campaign.json", game.campaign_id, prior.level) == outgoing
          and (outgoing is None or cp.ledger_items(outgoing, prior.level, tick))
          and cp.weighted_items(record[2]) <= cp.weighted_items(outgoing),
          "Changed or uncommitted Learn_30 ledger")
    return game.revision


def visits(folder, first, last):
    paths = sorted(folder.glob("*.trace"))
    check(1 <= len(paths) <= 2, "Unexpected number of launches")
    visits = []
    for path, level in zip(paths, (SOURCE, TARGET)):
        raw = path.read_bytes()
        visit, = parse_trace(raw)
        check(raw.startswith(b"VISIT ") and visit["level"].lower() == level and visit["rows"],
              "Missing native visit")
        visits.append(visit)
    event = visits[0]["boundary"]
    if event:
        check(event["event"] == "EXIT" and event["target"].lower() == TARGET
              and first < event["tick"] < last and len(paths) == 2 and not visits[1]["boundary"],
              "Missing natural Learn_31 visit")
    else:
        check(len(paths) == 1 and not (folder/"transition.txt").exists(), "Unmatched transition")
    boundary = event["tick"] if event else None
    clock = {}
    for path, visit in zip(paths, visits):
        previous = 0
        end = boundary if boundary and path == paths[0] else last
        with path.with_suffix(".interaction.log").open() as stream:
            for line in stream:
                if not line.startswith("LEVEL "):
                    continue
                _, wire, native, level = line.split()
                tick, local = int(wire), int(native)
                if tick > end and path == paths[-1]:
                    break
                check(tick == first+len(clock) and tick <= end and local > previous
                      and level == visit["level"], f"Wrong engine clock at {tick}")
                clock[tick] = previous = local
        check(end in clock, "Truncated engine clock")
    return paths, visits[0], boundary, clock


def writes(folder, rows):
    """Bind each non-neutral write to a recent pilot decision, including heartbeats."""
    with (folder/"inputs.jsonl").open() as stream:
        return checked_writes(map(json.loads, stream), rows)


def checked_writes(records, rows):
    sent = {}
    last = [0]*4
    modes = [[] for _ in last]
    for seat, tick, command in records:
        check(1 <= seat <= 4, "Invalid writer")
        fields = command.split()
        i = seat-1
        if command in ("TIMED", "HEADING"):
            modes[i].append(command)
            continue
        if fields[0] == "SKIP":
            check(tick in rows and rows[tick]["scene"]
                  and fields[1:] == [str(tick), str(rows[tick]["scene"])], "Invalid scene vote")
            continue
        seq, mask = map(int, fields[1:3])
        check(seq > last[i] and (fields[0] == "INPUTX" and not mask and len(fields) == 3
              or fields[0] == "INPUTT" and fields[3:] == [str(tick), "16385"]
              and modes[i] == ["TIMED", "HEADING"]), "Unexpected or recycled input")
        last[i] = seq
        if mask:
            check(tick in rows and any(rows[t]["sent"][i] == mask
                  for t in range(tick, tick-12, -1) if t in rows), "Unrequested player input")
            sent[seat, seq] = (tick, mask)
    check(modes == [["TIMED", "HEADING"]]*4, "Missing timed clients")
    return sent


def host_frame(row, parts, owners, boundary, sent, *, failed_visit=False):
    t = row["tick"]
    level = TARGET if boundary and t > boundary else SOURCE
    data, state, extra = parts[b"WORLD"], parts[b"STATE"], parts[b"EXTRA"]
    digest = hashlib.sha256(b" ".join([b"WORLD", str(t).encode(), *data])).hexdigest()
    xyz = [list(map(float, raw)) for raw in (state[:3], state[4:], extra[1:4], extra[6:9])]
    hp = list(map(int, (*data[:2], extra[4], extra[9])))
    leases = tuple(map(int, parts[b"OWNERS"]))
    alive = not any(map(int, parts[b"LIFE"])) and min(hp) > 0
    check((owners is None or owners == leases) and len(leases) == len(set(leases)) == 4 and min(leases) > 0
          and state[3] == b"1" and extra[0] == b"12" and data[3] == b"0"
          and (alive or failed_visit and not boundary), f"Lost owner or life at {t}")
    check(row["level"] == level and row["world_sha256"] == [digest]*4
          and row["xyz"] == xyz and row["hp"] == hp and row["credit"] == list(map(int, parts[b"CREDIT"]))
          and row["held"]+row["yaw"]+row["pose"] == list(map(int, parts[b"KEYS"]))
          and all(len(row[key]) == 4 for key in ("held", "yaw", "pose", "sent"))
          and [row["gate"]] == list(map(int, parts[b"EGATE"]))
          and [row["scene"]] == list(map(int, parts[b"SCENE"])), f"Host/peer disagreement at {t}")
    if t == boundary and b"FLAGS" not in parts and b"CELLS" not in parts:
        check(row["flags"] is row["cells"] is None, "Unexpected teardown inventory")
    else:
        check(row["flags"] == list(map(int, parts[b"FLAGS"])) and row["cells"] == list(map(int, parts[b"CELLS"]))
              and row["cells"][gate.CELL] & gate.MASK, f"Missing live key 956 at {t}")
        hub.inventory(row["flags"][3], row["cells"])
    frame = Frame(t, xyz, tuple(row["held"]), row["yaw"])
    free = alive and not row["scene"] and not row["gate"]
    check(sum(map(bool, frame.held)) <= 1 and (free or not any(frame.held)), f"Competing/locked input at {t}")
    for i, mask in enumerate(frame.held):
        if mask:
            owner, seq = map(int, parts[b"SAMPLES"][2*i:2*i+2])
            sample = sent.get((i+1, seq))
            check(owner == leases[i] and sample and sample[1] == mask and 0 < t-sample[0] <= 45
                  and (level == SOURCE or sample[0] > boundary), f"Wrong timed input owner at {t}")
    return frame, free, leases


def headings(path, level, clock):
    result = {}
    wire = {local: t for t, local in clock.items()}
    with path.with_suffix(".heading.log").open() as stream:
        for line in stream:
            tag, native, seat, actor, name, mask, owner, seq, axis, x, y = line.split()
            tick = wire.get(int(native))
            if tick and int(mask) & 15 and int(seq):
                check(tag == "HEADING1" and name.lower() == level and axis == "16385"
                      and actor == owner and math.dist((float(x), float(y)), (0, 1)) < .0005,
                      f"Wrong native heading at {tick}")
                result.setdefault(tick, set()).add((int(seat), int(mask), int(owner), int(seq)))
    return result


def guest_ground(path, clock, frames, first, last):
    """MOVE1 records the P2 generation and keys for N, but dynamics for N-1."""
    wire = {clock[t]: t for t in range(first, last+1)}
    generation = None
    grounded = set()
    expected = first
    with path.with_suffix(".movement.log").open() as stream:
        for line in stream:
            row = line.split()
            t = wire.get(int(row[1]))
            if t is None or row[2] != "2":
                continue
            actor = int(row[3])
            check(row[0] == "MOVE1" and t == expected and row[4].lower() == SOURCE
                  and actor > 0 and generation in (None, actor)
                  and int(row[5]) == int(row[7]) == frames[t].held[1]
                  and math.dist(tuple(map(float, row[11:])), frames[t-1].xyz[1]) < .001,
                  f"Lost P2 generation, input or position at {t}")
            generation = actor
            if int(row[9]) & 7 == 1:  # Grounded, neither swimming nor hanging.
                grounded.add(t-1)
            expected += 1
    check(expected == last+1, "Missing P2 mechanics samples")
    return generation, grounded


def plate_control(pilot, name, frames, axes, active, grounded):
    """Corroborate the moving-floor trajectory, not a hierarchy or camera link."""
    i = pilot.index
    ride = pilot.rides[name]
    request = ride["launch"]
    applied = next((t for t in range(request+1, min(request+13, pilot.contact))
                    if frames[t].held[i] & JUMP), None)
    check(applied is not None and applied in axes and not frames[applied-1].held[i] & JUMP
          and frames[applied].held[i] & 2, f"Missing owned launch from {name}")
    # WORLD identifies the nearby active actor, not its animated collision
    # height. Measure the rise on the rider, then require a separate flight.
    support = range(request-6, applied)
    check((not i or grounded is not None) and ride["landed"] <= support.start and all(
          t in active and on_plate(name, frames[t].xyz[i])
          and (not i or t in grounded) and not frames[t].held[i] & JUMP
          for t in support) and lifting([frames[t].xyz[i][2] for t in range(request-6, request+1)]),
          f"Missing rising ground on {name}")
    origin = frames[applied-1].xyz[i]
    check(applied+12 < pilot.contact and frames[applied+12].xyz[i][2] > origin[2]+1
          and frames[applied+12].xyz[i][1] > origin[1]+.25
          and (not i or applied+12 not in grounded), f"No northbound flight from {name}")
    ride["applied"] = applied


def course_control(pilot, frames, axes, pumps=None, grounded=None):
    """Require applied, independent travel in each section, including the final climb."""
    i = pilot.index
    climb = ("lower_pump", "upper_pump") if pilot.revision >= 3 else ("crown",)
    check(pilot.started and pilot.contact and all(name in pilot.reached for name in climb),
          "Incomplete route to actor 73")
    if pilot.revision >= 4:
        check(all(math.dist(other, frames[t].xyz[i]) > 10
                  for t in range(pilot.reached["upper_step"], pilot.contact+1)
                  for j, other in enumerate(frames[t].xyz) if j != i), "Competing climber")
    begin = pilot.started
    for name in ("mouth", "bank", "runup", "gallery_end", *climb, "exit"):
        end = pilot.contact if name == "exit" else pilot.reached[name]
        driven = [t for t in range(begin+1, end+1) if t in axes
                  and math.dist(frames[t-1].xyz[i][:2], frames[t].xyz[i][:2]) > .01]
        check(len(driven) >= 3, f"Missing owned travel to {name}")
        if name in ("gallery_end", *climb, "exit"):
            check(any(frames[t].held[i] & JUMP for t in range(begin, end)),
                  f"No applied jump toward {name}")
        if name in BELLOWS:
            ride = pilot.rides[name]
            check(begin < ride["landed"] < end == ride["launch"]
                  and ride["landed"] in pumps[name] and end in pumps[name],
                  f"Unbound {name} landing or takeoff")
            check(any(frames[t].held[i] & JUMP and frames[t].xyz[i][2] > ride["z"]+1
                      for t in range(end+1, min(pilot.contact, end+30))),
                  f"No owned jump from {name}")
            if pilot.revision >= 4:
                plate_control(pilot, name, frames, axes, pumps[name], grounded)
        begin = end


def destination_control(frames, moves, axes, *, primary_pulse=hub.PULSE):
    check([m["seat"] for m in moves] == [1, 1, 2, 3, 4] and hub.reversal(*moves[:2]),
          "Missing Learn_31 reversal or independent guest movement")
    first = frames[0][0].tick
    previous = -1
    for n, move in enumerate(moves):
        begin, end = (t-first for t in move["ticks"])
        request = hub.settled_request(frames, previous, begin, move["seat"]-1, n == 1)
        if n == 0:
            anchor = frames[request][0]
        if n == 1:
            check(all(hub.guests_idle(anchor, f) for f, _, _ in frames[request:end+1]),
                  "Guest drift during reversal")
        window = frames[begin:end+1]
        pulse = primary_pulse if n < 2 else hub.PULSE
        check(len(window) == pulse and sum(f.tick in axes for f, _, _ in window) >= 3
              and all(free and f.held == window[0][0].held for f, _, free in window)
              and all(f.held == cmd for f, cmd, _ in window[:-1]) and window[-1][1] == IDLE,
              "Unbound Learn_31 movement")
        previous = end
    check(len(frames)-previous-1 >= hub.RELEASE
          and all(free and f.held == cmd == IDLE for f, cmd, free in frames[-hub.RELEASE:]),
          "Missing final neutral release")


def portal_visible(data):
    """Only count the active retail controller, not an arbitrary nearby actor."""
    actors = [item.split(b",") for item in data[4:] if item.startswith(b"73,")]
    if not actors:
        return False
    actor, = actors
    check(actor[1:3] == [b"Gen_STH", b"STH_teleport"]
          and math.dist(tuple(map(float, actor[6:9])), PORTAL) < .002,
          "Changed Learn_30 portal identity or position")
    return int(actor[3]) & 5 == 4


def native_exit(visit, path, clock, frames, seat, visible, revision=REVISION):
    """Bind actor 73's range decision and selector 11 to the wire EXIT tick."""
    tick = visit["boundary"]["tick"]
    edges = [(local, key[5:]) for _, local, key in visit["rows"] if key[1:5] == (73, 27, 38, 0)]
    # The forest controller has DSG0=1: I5 must start the ride and follow
    # the generated child in I4. The direct I5 -> I2 branch bypasses it.
    check([edge for _, edge in edges] == [(1, 3), (3, 5), (5, 4), (4, 2)]
          and all(a[0] <= b[0] for a, b in zip(edges, edges[1:]))
          and edges[-1][0] <= clock[tick], "Wrong teleport path")
    local = edges[1][0]
    calls, checks, owners, selector = [], [], [], []
    with path.with_suffix(".trace.ai").open() as stream:
        for line in stream:
            level, native, actor, rule, node, value = line.split()
            if node in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"):
                calls.append((level, int(native), actor, rule, node, value))
            if actor != "73" or level != "Learn_30":
                continue
            if node == "PORTAL_RANGE_SEAT":
                owners.append((int(native), rule, int(value)))
            if int(native) == local:
                if rule == "1" and node in ("eFunc_DistanceToPerso", "eCond_Lesser"):
                    checks.append((node, value))
            if int(native) == clock[tick] and rule == "2":
                selector.append((node, value))
    # I2 r2 tests selector == 11, then the return-only previous == 70.
    check(calls == [("Learn_30", clock[tick], "73", "2", "eProc_ChangeMap", "-1")]
          and selector == [("eCond_Equal", "1"), ("eCond_Equal", "0"), ("eProc_ChangeMap", "-1")]
          and checks == [("eFunc_DistanceToPerso", "-1"), ("eCond_Lesser", "1")],
          "Missing native range or ChangeMap selector")
    if revision >= 4:
        check(owners == [(local, "1", seat)], "Unproven teleport owner")
    else:
        selected = [s for native, _, s in owners if native == local]
        check(selected == [seat] if selected else seat == 1, "Unproven teleport owner")
    portal = PORTAL if revision >= 4 else OLD_PORTAL
    trigger, = [t for t in frames if clock[t] == local]
    check(any(math.dist(frames[t].xyz[seat-1], portal) < 10 and all(
          math.dist(pos, portal) >= 10 for j, pos in enumerate(frames[t].xyz) if j != seat-1)
          for t in (trigger-1, trigger) if t in visible), "No unique physical portal contact")
    return dict(actor=73, seat=seat, trigger=trigger, native_call=clock[tick])


def analyze(folder, start, before):
    first = start["base"]+1
    rows = {}
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), first):
            check(row["tick"] == t and t < first+start["limit"], "Missing or excess shared frames")
            rows[t] = row
    check(rows, "No shared frames")
    last = max(rows)
    paths, visit, boundary, clock = visits(folder, first, last)
    placement = restored(folder, before, bool(boundary), start["exit_revision"])
    sent = writes(folder, rows)
    pilot = Pilot(start["seat"], start["exit_revision"])
    i = pilot.index
    owners = movement = death = None
    frames, destination, axes, recorded = {}, [], set(), {}
    visible = set()
    pumps = {name: set() for name in BELLOWS}
    applied = [0]*4
    required = int.from_bytes(world_fields(before[3][2])["42[0]"][-1], "little") & 0xc0
    for path, level in zip(paths, (SOURCE, TARGET)):
        local = {t: clock[t] for t in rows if rows[t]["level"] == level}
        if any(any(rows[t]["held"]) for t in local):
            recorded.update(headings(path, level, local))
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream:
        native = hub.host_frames(stream, first, last)
        for t, row in rows.items():
            parts = next(native, None)
            check(parts, f"Truncated host capture at {t}")
            frame, free, owners = host_frame(row, parts, owners, boundary, sent, failed_visit=bool(placement))
            if row["cells"] is not None:
                check(row["cells"][0] & required == required, f"Lost restored Learn_30 flags at {t}")
            if int(parts[b"LIFE"][0]):
                death = death or t
            if t == first:
                check(frame.xyz == positions(before[3]) and frame.held == IDLE
                      and tuple(row["credit"]) == cp.HEADER.unpack_from(before[3][2])[3:6],
                      "First frame differs from marker 48")
            check(not pilot.stop, "Frames after stop")
            command = pilot.step(row["level"], frame, free, row["pose"])
            if t == first+start["limit"]-1 and not pilot.stop:
                pilot.stop, command = "limit", IDLE
            check(list(command) == row["sent"], f"Changed pilot command at {t}")
            for j, mask in enumerate(frame.held):
                if mask:
                    seq = int(parts[b"SAMPLES"][2*j+1])
                    check(seq >= applied[j], f"Replayed input sequence at {t}")
                    applied[j] = seq
                    if (j+1, mask, owners[j], seq) in recorded.get(t, ()):
                        axes.add(t)
            if row["level"] == TARGET:
                destination.append((frame, command, free))
                continue
            check(not any(m for j, m in enumerate(frame.held) if j != i), f"Competing seat at {t}")
            if portal_visible(parts[b"WORLD"]):
                visible.add(t)
            if pilot.revision >= 3 and "upper_step" in pilot.reached:
                for item in parts[b"WORLD"][4:]:
                    if not item.startswith((b"93,", b"51,")):
                        continue
                    actor = item.split(b",")
                    name = "lower_pump" if actor[0] == b"93" else "upper_pump"
                    if (actor[1:3] == [b"Souf_pti", b"DS1_pti"] and int(actor[3]) & 5 == 4
                            and math.dist(tuple(map(float, actor[6:9])), BELLOWS[name][1:]) < .002):
                        pumps[name].add(t)
            if pilot.started and not death and (not pilot.contact or pilot.contact == t) and t > first:
                check(math.dist(frames[t-1].xyz[i], frame.xyz[i]) < 2, f"Position jump at {t}")
            frames[t] = frame
            if not movement and t >= first+11 and frame.held[i] & 15:
                window = [frames[k] for k in range(t-11, t+1)]
                if all(f.held == frame.held for f in window) and any(f.tick in axes for f in window):
                    measured = motion(window, i)
                    if measured["moved"]:
                        movement = measured
    result = dict(complete=False, seat=i+1, marker_seat=start["marker_seat"], restored=start["base"],
                  stop=pilot.stop, shared_ticks=len(rows), movement=movement, lease=owners[i],
                  reached=pilot.reached, target=pilot.course[pilot.leg][0], last_xyz=frames[max(frames)].xyz[i],
                  death=death, placement=placement,
                  pumps=pilot.rides,
                  closest_exit=min(math.dist(f.xyz[i], pilot.portal) for f in frames.values()),
                  exit_tick=boundary, arrival=pilot.arrival, moves=pilot.destination.moves)
    if pilot.revision >= 4:
        result.update(roof_retries=pilot.retries, current_ride=pilot.ride, contact=pilot.contact)
    if not boundary:
        game, _, _, record = hub.saved(folder)
        check(game.snapshot == before[0].snapshot and record[0] == (placement or start["base"])
              and (not placement or death == placement), "Unwitnessed campaign change or placement")
        return result
    check(movement and pilot.arrival == boundary+1, "Missing physical course or handoff")
    grounded = None
    if pilot.revision >= 4 and i == 1:
        result["actor_generation"], grounded = guest_ground(
            paths[0], clock, frames, pilot.started, pilot.contact or boundary-1)
    course_control(pilot, frames, axes, pumps, grounded)
    result["exit"] = native_exit(visit, paths[0], clock, frames, i+1, visible, pilot.revision)
    result["revision"] = committed(folder, before, boundary)
    if pilot.stop == "observation_end":
        destination_control(destination, result["moves"], axes, primary_pulse=pilot.destination.primary_pulse)
        result["complete"] = True
    return result


def audit(folder):
    start = json.loads((folder/"start.json").read_bytes())
    check(Path(start["source"]).name == start["source"] and start["seat"] in (1, 2)
          and 120 <= start["limit"] <= 12000, "Invalid exit manifest")
    manifest, before = source_proof(folder.parent/start["source"])
    manifest["exit_revision"] = start["exit_revision"]
    check(all(start[k] == v for k, v in manifest.items()), "Changed gate provenance")
    return analyze(folder, start, before)


async def record(args):
    root = ROOT/"buildlogs/evidence"
    check(args.gate.resolve().parent == root.resolve(), "Use a sibling earned gate capture")
    folder = Path(tempfile.mkdtemp(prefix="learn30-exit-", dir=root))
    print("Evidence", folder, flush=True)
    pilot = Pilot(args.seat)
    result = dict(complete=False)
    try:
        start, before = stage(args.gate, folder)
        start.update(seat=args.seat, limit=args.limit, host_sha256=host_hash(HOST))
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        await attempt(folder, start, pilot)
        check(host_hash(HOST) == start["host_sha256"] and route.hashes(args.gate) == start["files"],
              "Changed host or gate source")
        result.update(analyze(folder, start, before))
        check(result["complete"], "Incomplete Learn_30 exit")
    except BaseException as exc:
        result.update(complete=False, error=repr(exc), stop=pilot.stop, reached=pilot.reached,
                      target=pilot.course[pilot.leg][0], pumps=pilot.rides)
        result.setdefault("last_xyz", pilot.previous)
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--gate", type=Path)
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--seat", type=int, choices=(1, 2))
    cli.add_argument("--limit", type=int)
    args = cli.parse_args(argv)
    if args.audit and (args.seat or args.limit is not None):
        cli.error("--audit uses the recorded controls")
    args.seat = args.seat or 1
    args.limit = 6000 if args.limit is None else args.limit
    if not 120 <= args.limit <= 12000:
        cli.error("--limit must be in 120..12000")
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.audit:
        print(json.dumps(audit(args.audit), indent=2, allow_nan=False))
    else:
        asyncio.run(record(args))
