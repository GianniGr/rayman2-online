"""Bounded earned Learn_30 input experiment, from the hub selection through marker 48.

python -B -m qa.learn30_gate_route --arrival SELECT --hub HUB --earned-from CHECKPOINT
    [--first-cage ORIGIN] [--seat 2] [--limit 4800]
python -B -m qa.learn30_gate_route --audit buildlogs/evidence/learn30-route-z6u9l_wn

The archived P1 control ends hanging under the branch. Navigation targets are
estimates; only the raw native and four-peer capture can establish progress.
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

from abilities.early_route import FIRE, JUMP
from net import host
from qa import hub_destination as hub, learn30_route as route, marker_receipt
from qa.checkpoint_live import world_fields
from qa.controls_live import Frame, IDLE, ROOT, check, motion
from qa.parallel_live import HOST, host_hash
from qa.projectile_heading import MODEL, bearing, error, facing
from qa.switch_live import rows
from world.learn30_gate import readbacks


# Learn_30 WORLD, z6u9l_wn. The last coordinate of the grille is its
# closed origin, not the height of the walkable sill.
SWITCH = (-70.032, 231.503, 18.1316)
GRILLE = (-112.391, 250.803, 7.71835)
EAST_MARKER = (-28.0112, 224.185, -2.82646)
CHECKPOINT = (-97.0534, 270.092, 1.94843)
GATE_REVISION = 3
GATE_WATCH = route.ai_watch(17, 32, 31, 47, 48, 1)
CELL, BIT = divmod(956-1, 32)
MASK = 1 << BIT

# Midpoints under the branch, Learn_30.sna 0x588d4..0x58928 and
# 0x65110..0x65134. Cutting straight to 32 runs off the narrow strip.
CEILING = ((-93.09, 214.96), (-82.93, 216.33), (-74.68, 221.50), (-64.24, 228.63))
# The upper walk crosses OVER the drop. Follow the connected lower floors
# (Learn_30.sna 0x64738, 0x67fd4, 0x69854) through the low east opening.
LOWER = ((-55, 225.5), (-52.5, 215), (-49.5, 205.5), (-42, 206),
         (-39.5, 211), (-37.8, 218.5), (-34.5, 224.5), EAST_MARKER[:2])
# Run-up and landing (including floor z). Three pads just above the water
# (0x7311c, 0x740ac, 0x73a40), bank by Lum 46, four ascending shelves
# (0x74b5c..0x76630), then the westbound ramp at 0x70da8.
CROSSINGS = (
    # icy7t31x slid along x-y=-244 at the stone by 84 (0x6ad20).
    # Launch from the bare bank west of it, not from its centre.
    ((-24, 221.8, -5.25), (-18.8, 213.1, -7.17)),
    ((-15.7, 211.4, -7.17), (-6.2, 205.8, -7.17)),
    ((-2.9, 205, -7.17), (8.3, 202.7, -7.17)),
    # Clear the matching stone by 85 (0x72b30) on its south side.
    ((10.8, 203, -7.17), (20.6, 202.1, -5.7)),
    ((21.8, 197, -4.9), (15.3, 192.6, -1.72)),
    ((12.8, 191.3, -1.72), (6.2, 186.4, 1.62)),
    ((3.5, 185.7, 1.62), (-6.1, 185.3, 4.84)),
    ((-9, 185.6, 4.84), (-18.5, 186.4, 7.11)),
    ((-20.7, 187.8, 7.11), (-29.4, 192.9, 9.9)),
)
# Preserve the two original targets for revision 2 replay.
V2_CROSSINGS = {0: ((-20, 221, -5.2), CROSSINGS[0][1]),
                3: (CROSSINGS[3][0], (20, 203.5, -6.1))}
# 0x8b1fc, 0x8bbf4 join the south end of the switch platform at z=14.9.
RAMP = ((-45.5, 196.5), (-63.3, 196.3), (-64.4, 217))
# Return on top toward the fork, then the lower opening and tunnel bend.
RETURN = (route.LUM23[:2], (-93.15, 215.2), (-105.6, 216.1), (-112.3, 218.5),
          (-116, 225.4), (-117.94, 235.73), (-111.5, 246.8), (-112.4, 251),
          (-113, 256), (-110, 261), (-104, 265), CHECKPOINT[:2])


class Pilot(route.Pilot):
    def __init__(self, seat, revision=GATE_REVISION):
        super().__init__(seat)
        check(revision in (1, 2, GATE_REVISION), "Unknown gate revision")
        self.revision = revision
        self.grab = self.upper = self.opened = self.arrived = None
        self.tip = None
        self.floor = self.marker_approach = self.takeoff = None
        self.jump_tick = self.run_z = None
        self.jump_gain = 0
        self.leg = self.crossing = self.ramp = self.settled = 0
        self.leg_start = None
        self.braking = False
        self.waypoint = self.shots = 0
        self.fire = self.leap = None
        self.key = False

    def step(self, frame, free, poses):
        pos = frame.xyz[self.index]
        if self.grab is None:
            command = super().step(frame, free, poses)
            # z6u9l_wn: launch 638, ceiling contact 665 (15 -> 14 -> 11)
            # at z=1.80. Waiting for the Lum's centre at 2.78 never releases
            # the pilot. The approach jump alone does not reach this band.
            if not (free and self.pad_press and self.approach and not self.stop
                    and poses[self.index] >> 16 in (11, 14, 15)
                    and math.dist(pos[:2], route.MUSHROOM[:2]) < 2 and 1 < pos[2] < 3):
                return command
            self.grab = frame.tick
        else:
            self.frames.append(frame)
            self.ready = self.ready+1 if free else 0
        if self.ready < 45:
            return IDLE
        if pos[2] < (-7.9 if self.floor and not self.upper else -4):
            self.stop = "lost_branch"
            return IDLE
        if self.key and not self.opened:
            if not self.shots:
                self.stop = "unexpected_key"
                return IDLE
            self.opened = frame.tick
            self.waypoint = 0
        if self.opened:
            return self.return_step(frame, pos)

        if not self.upper:
            if pos[2] >= 11 and math.dist(pos[:2], SWITCH[:2]) < 20:
                self.upper = frame.tick
            else:
                while self.waypoint < len(CEILING) and math.dist(pos[:2], CEILING[self.waypoint]) < 1.3:
                    self.waypoint += 1
                if self.waypoint < len(CEILING):
                    return self.command(route.steer(pos, CEILING[self.waypoint]))
                self.tip = self.tip or frame.tick
                age = frame.tick-self.tip
                if self.revision >= 2:
                    return self.east_step(frame, pos, poses[self.index] >> 16, age)
                # Revision 1 (n99awvcj) replay only.
                if age >= 240:
                    self.stop = "upper_transfer_blocked"
                    return IDLE
                if age < 45:
                    return self.command(route.steer(pos, (-59.7, 231)))
                direction = route.steer(pos, (-67.4, 225))
                return self.command(direction | (JUMP if (age-45) % 80 < 16 else 0))

        if self.fire is not None:
            age = frame.tick-self.fire
            if age < 8:
                return self.command(FIRE)
            if age < 65:
                return IDLE
            if self.shots >= 4:
                self.stop = "switch_unconfirmed"
                return IDLE
        aim = bearing(pos, SWITCH)
        yaw = frame.yaw[self.index]
        if (pos[2] >= 11 and math.dist(pos, SWITCH) < 13 and yaw and aim is not None
                and error(facing(yaw), aim) <= 18):
            self.shots += 1
            self.fire = frame.tick
            return self.command(FIRE)
        return self.command(route.steer(pos, SWITCH))

    def east_step(self, frame, pos, clip, age):
        # n99awvcj: tip 1620, Jump applied 1668, landed 1697 -> 215.
        # Preserve that release. A second jump here peaked at z=2.76;
        # the walk to 32 is at z=13.5..15.3, not a local jump target.
        t = frame.tick
        if not self.floor:
            if age >= 240:
                self.stop = "upper_transfer_blocked"
                return IDLE
            if age < 45:
                return self.command(route.steer(pos, (-59.7, 231)))
            if age < 61:
                return self.command(route.steer(pos, (-67.4, 225)) | JUMP)
            if not (clip in (2, 215) and -2.7 < pos[2] < -1.4
                    and math.dist(pos[:2], (-65.27, 227.41)) < 4):
                return self.command(route.steer(pos, (-67.4, 225)))
            self.floor = self.leg_start = t

        if t-self.leg_start >= 240:
            self.stop = ("lower_corridor_blocked" if self.leg < len(LOWER) else
                         "crossing_blocked" if self.crossing < len(CROSSINGS) else "ramp_blocked")
            return IDLE
        if self.leg < len(LOWER):
            target = LOWER[self.leg]
            distance = math.dist(pos[:2], target)
            if self.leg == len(LOWER)-1:
                # Let the seat coast onto 47. Proximity is navigation only.
                if distance <= 1 or self.marker_approach:
                    self.marker_approach = self.marker_approach or t
                    if t-self.marker_approach < 24:
                        return IDLE
                else:
                    return self.command(route.steer(pos, target))
            elif distance > 1.5:
                return self.command(route.steer(pos, target))
            self.leg += 1
            self.leg_start = t
            if self.leg < len(LOWER):
                return self.command(route.steer(pos, LOWER[self.leg]))
        if self.crossing < len(CROSSINGS):
            return self.cross_step(frame, pos, clip)
        if self.ramp < len(RAMP) and math.dist(pos[:2], RAMP[self.ramp]) < 1.5:
            self.ramp += 1
            self.leg_start = t
        target = RAMP[self.ramp] if self.ramp < len(RAMP) else SWITCH
        return self.command(route.steer(pos, target))

    def cross_step(self, frame, pos, clip):
        run, land = CROSSINGS[self.crossing]
        if self.revision == 2 and self.crossing in V2_CROSSINGS:
            run, land = V2_CROSSINGS[self.crossing]
        t = frame.tick
        if self.takeoff is None:
            if math.dist(pos[:2], run[:2]) > 1.15:
                return self.command(route.steer(pos, run))
            if abs(pos[2]-run[2]) > .8 or clip not in (0, 1, 2, 3, 8, 215):
                return IDLE
            self.takeoff = t
            self.run_z = pos[2]
            self.braking = False
        if self.revision >= 3:
            # Time the release and second press from the applied input.
            # A stalled ground run must not become a second blind Jump.
            if self.jump_tick is None:
                if frame.held[self.index] & JUMP:
                    self.jump_tick = t
                elif t-self.takeoff >= 12:
                    self.stop = "crossing_jump_unapplied"
                    return IDLE
            if self.jump_tick is not None:
                self.jump_gain = max(self.jump_gain, pos[2]-self.run_z)
                if t-self.jump_tick >= 20 and self.jump_gain < 1:
                    self.stop = "crossing_no_lift"
                    return IDLE
        age = t-(self.jump_tick or self.takeoff)
        distance = math.dist(pos[:2], land[:2])
        direction = route.steer(pos, land) if distance > .85 else 0
        # Release before a separate helicopter press. Brake over the target
        # and wait for stable feet; crossing its XY or the apex isn't enough.
        if age < 17:
            return self.command(direction | JUMP)
        if distance < 2.4:
            self.braking = True
        if 37 <= age < 130 and not self.braking:
            return self.command(direction | JUMP)
        level = len(self.frames) > 1 and abs(pos[2]-self.frames[-2].xyz[self.index][2]) < .045
        landed = (age >= 40 and distance < 2.4 and abs(pos[2]-land[2]) < .55
                  and level and clip in (0, 1, 2, 3, 8, 215))
        self.settled = self.settled+1 if landed else 0
        if self.settled >= 4:
            self.crossing += 1
            self.leg_start = t
            self.takeoff = self.jump_tick = None
            self.jump_gain = 0
            self.settled = 0
            return IDLE
        return self.command(direction)

    def return_step(self, frame, pos):
        if self.arrived or math.dist(pos, CHECKPOINT) <= 1.1:
            self.arrived = self.arrived or frame.tick
            if frame.tick-self.arrived >= 60 and not any(frame.held):
                self.stop = "observation_end"
            return IDLE
        while self.waypoint < len(RETURN)-1 and math.dist(pos[:2], RETURN[self.waypoint]) < 1.4:
            self.waypoint += 1
        direction = route.steer(pos, RETURN[self.waypoint])
        # Leave the top of the fork toward Lum 49, then glide across the gap.
        if self.waypoint == 5 and self.leap is None:
            self.leap = frame.tick
        if self.leap is not None and self.waypoint <= 6:
            age = frame.tick-self.leap
            if age < 16 or 38 <= age < 135 and pos[2] > 5:
                direction |= JUMP
        return self.command(direction)


async def attempt(args, folder, pilot, base):
    """Keep the original private host, loopback peers, logging and input protocol."""
    common, trace, session = route.common, host.engine_trace, host.session

    def shared(*params):
        sample = common(*params)
        pilot.key = bool(sample[3][CELL] & MASK)
        return sample

    def watch(env, *params):
        path = trace(env, *params)
        env.update(OSO_AI_WATCH=GATE_WATCH, OSO_SHOT_LOG=str(folder/"shot.log"),
                   OSO_PUZZLE_LOG=str(folder/"host.puzzle.log"))
        return path

    async def preserve(box, *params):
        try:
            return await session(box, *params)
        finally:
            # route.attempt already preserves the other half of the native pair.
            if (box/"checkpoint.txt").is_file():
                shutil.copyfile(box/"checkpoint.txt", folder/"checkpoint.txt")

    with patch.object(route, "common", shared), patch.object(host, "engine_trace", watch), \
            patch.object(host, "session", preserve):
        await route.attempt(args, folder, pilot, base)


def writes(folder, seat):
    sent = {}
    with (folder/"inputs.jsonl").open() as stream:
        for line in stream:
            slot, tick, command = json.loads(line)
            fields = command.split()
            if not command.startswith("INPUT"):
                continue
            seq, mask = map(int, fields[1:3])
            if mask:
                check(slot == seat and fields[0] == "INPUTT" and fields[3:] == [str(tick), "16385"]
                      and seq not in sent and not mask & ~63, "Unbound or competing input")
                sent[seq] = (tick, mask)
    return sent


def replay(folder, start, pilot):
    """Bind the host WORLD, CELLS and applied timed input to each common frame.

    route.analyze independently checks keys, positions, stable leases, life,
    actor 17's native branch and the recipient of the separate impulse.
    """
    first = start["base"]+1
    i = pilot.index
    sent = writes(folder, i+1)
    world, = folder.glob("*.world.log")
    # Older launch-only controls predate this optional trace. New captures
    # compare the native switch and grille signals with the same wire tick.
    signals = readbacks(folder/"host.puzzle.log") if start.get("gate_revision") else None
    switch = key = travel = lease = None
    with world.open("rb") as native, (folder/"frames.jsonl").open() as stream:
        frames = hub.host_frames(native, first, first+start["limit"]-1)
        for t, line in enumerate(stream, first):
            row = json.loads(line)
            parts = next(frames, None)
            check(parts and row["tick"] == t and row["level"] == route.LEVEL, f"Missing frame {t}")
            data = parts[b"WORLD"]
            digest = hashlib.sha256(b" ".join([b"WORLD", str(t).encode(), *data])).hexdigest()
            cells = list(map(int, parts[b"CELLS"]))
            hp = list(map(int, (*data[:2], parts[b"EXTRA"][4], parts[b"EXTRA"][9])))
            check(data[3] == b"0" and parts[b"STATE"][3] == b"1" and parts[b"EXTRA"][0] == b"12"
                  and row["world_sha256"] == [digest]*4 and cells == row["cells"]
                  and list(map(int, parts[b"FLAGS"])) == row["flags"] and hp == row["hp"] and min(hp) > 0
                  and list(map(int, parts[b"KEYS"][4:])) == row["yaw"]+row["pose"]
                  and int(parts[b"SCENE"][0]) == row["scene"] and int(parts[b"EGATE"][0]) == row["gate"],
                  f"Host/peer disagreement at {t}")
            hub.inventory(row["flags"][3], cells)
            frame = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
            free = not row["scene"] and not row["gate"]
            mask = frame.held[i]
            check(frame.held == pilot.command(mask), f"Competing player at {t}")
            lease = int(parts[b"OWNERS"][i])
            if mask:
                owner, seq = map(int, parts[b"SAMPLES"][2*i:2*i+2])
                check(free and owner == lease and seq in sent and sent[seq][1] == mask
                      and sent[seq][0] < t, f"Unmatched timed input at {t}")
            if pilot.started:
                check(math.dist(pilot.frames[-1].xyz[i], frame.xyz[i]) < 2, f"Position jump at {t}")
            button, = (a.split(b",") for a in data[4:] if a.startswith(b"32,"))
            gate, = (a.split(b",") for a in data[4:] if a.startswith(b"31,"))
            check(button[1:3] == [b"interrupteur", b"OLD_interrupteu"] and len(button) == 10
                  and button[9] in (b"1", b"3") and gate[1:3] == [b"Cage", b"SUN_Grille_Cage"]
                  and len(gate) == 9, f"Missing Learn_30 pair at {t}")
            pilot.key = bool(cells[CELL] & MASK)
            gate_pos = tuple(map(float, gate[6:9]))
            offset = math.dist(gate_pos, GRILLE)
            if signals is not None:
                signal = signals.get(t)
                value = int(button[9] == b"3")
                check(signal and signal[3:5] == ["0", "0"] and int(signal[6]) == int(gate[3])
                      and int(signal[13]) == int(button[3]) and int(signal[14]) == value
                      and int(signal[15]) == (value or pilot.key)
                      and int(signal[8]) == int(signal[17]) == pilot.key
                      and math.dist(tuple(map(float, signal[9:12])), gate_pos) < .001,
                      f"Native gate disagreement at {t}")
            if t == first:
                check(not pilot.key and button[9] == b"1" and offset < .01, "Already open on entry")
            if button[9] == b"3" and not switch:
                switch = t
            if pilot.key:
                key = key or t
            check(not key or pilot.key, f"Lost key 956 at {t}")
            check(not (travel and key) or offset > .5, f"Grille returned to closed position at {t}")
            if offset > .5 and int(gate[3]) & 7 == 6:
                travel = travel or t
            check(not pilot.stop, f"Frames after route stop at {t}")
            pilot.step(frame, free, row["pose"])
    check(pilot.frames, "Missing shared frames")
    return dict(switch_tick=switch, key_tick=key, grille_motion_tick=travel, lease=lease)


def owned_hit(folder, trace, clock, frames, seat, lease, tick):
    """Correlate the published switch edge with the actual projectile owner."""
    local = clock[tick]
    target = "Learn_30:32:interrupteur:OLD_interrupteu"
    check(any(r[:6] == ["BOOL", str(local), target, "6", "0", "1"]
              for r in rows(trace.with_suffix(".interaction.log"))), "Missing Boolean 6 transition")
    check(any(r[:3] == ["Learn_30", str(local), "32"] and r[4:] == ["eCond_HitByCollider", "1"]
              for r in rows(trace.with_suffix(".trace.ai"))), "No native switch hit")
    impacts = [r for r in rows(trace.with_suffix(".impact.log"))
               if r[:2] == ["IMPACT", "Learn_30"] and r[3:6] == ["32", "19", "25"]
               and 0 <= local-int(r[2]) <= 4 and r[6] in ("SWRITE", "SREAD", "SIGHT")]
    check(len(impacts) >= 3, "Missing native switch ownership")
    write, read, sight = impacts[-3:]
    check([r[6] for r in (write, read, sight)] == ["SWRITE", "SREAD", "SIGHT"]
          and read[2] == sight[2] == str(local) and int(write[7]) > 0
          and write[7:] == read[7:] == sight[7:] == [write[7], str(seat), "1"],
          "Unverified switch owner")
    shots = [r for r in rows(folder/"shot.log") if r[:2] == ["SHOT", "Learn_30"]]
    release, = (r for r in shots if r[2:4] == [write[2], "RELEASE"]
                and r[7:10] == [str(seat), str(lease), "1"])
    alloc, end = [r for r in shots if r[4:6] == release[4:6]]
    launch = int(alloc[2])
    check(alloc[3] == "ALLOC" and alloc[7:10] == release[7:10] and tuple(alloc[10:]) == MODEL
          and end == release and launch < int(write[2]), "Unbound switch projectile")
    fire = next((f.tick for f in reversed(frames) if 0 <= launch-clock[f.tick] <= 16
                 and f.held[seat-1] & FIRE and f.xyz[seat-1][2] >= 11
                 and math.dist(f.xyz[seat-1], SWITCH) < 15), None)
    check(fire, "Missing upper switch input")
    return dict(seat=seat, fire_tick=fire, native_launch=launch, native_write=int(write[2]), native_hit=local)


def passage(frames, i, after):
    """Require a continuous walk from the near side through the actual opening."""
    # Sill endpoints at Learn_30.sna 0x3b640 and 0x3b664.
    window = []
    for frame in frames:
        if frame.tick <= after:
            continue
        x, y, z = frame.xyz[i]
        depth = y-GRILLE[1]-.266*(x-GRILLE[0])
        if (abs(x-GRILLE[0]) > 3 or not 3 <= z <= 6 or not frame.held[i] & 15
                or frame.held[i] & (JUMP | FIRE) or depth < -4):
            window.clear()
            continue
        if not window and depth > -2:
            continue
        if window:
            check(frame.tick == window[-1].tick+1 and math.dist(window[-1].xyz[i], frame.xyz[i]) < .6,
                  "Discontinuous grille crossing")
        window.append(frame)
        if depth >= 2 and motion(window, i)["moved"]:
            return [window[0].tick, frame.tick]


def checkpoint(folder, seat, after, last, actor=48):
    receipt = marker_receipt.verify(folder)
    trigger = receipt["trigger"]
    check(receipt["level"] == "Learn_30" and receipt["mask"] == 15 and trigger
          and trigger["actor"] == actor and trigger["seat"] == seat
          and after < receipt["checkpoint"] <= last, f"Missing owned checkpoint {actor}")
    _, _, _, record = hub.saved(folder)
    check(record and record[0] == receipt["checkpoint"] and record[1] == (folder/"checkpoint.txt").read_bytes()
          and record[2] == (folder/"checkpoint-state.bin").read_bytes()
          and bool(int.from_bytes(world_fields(record[2])[f"42[{CELL}]"][-1], "little") & MASK) == (actor == 48),
          f"Missing durable checkpoint {actor} or wrong key 956")
    return receipt


def analyze(folder, start):
    # The launch-only controls predate the gate pilot. Use the original
    # stop rules for them and for the revision 1 transfer in n99awvcj.
    pilot = Pilot(start["seat"], start.get("gate_revision", 1))
    result = replay(folder, start, pilot)
    frames, i = pilot.frames, pilot.index
    gate_activity = any(result[k] for k in ("switch_tick", "key_tick", "grille_motion_tick"))
    result.update(route.analyze(folder, pilot, gate_activity=gate_activity or bool(pilot.shots)))
    result["closest"].update({label: min(math.dist(f.xyz[i], pos) for f in frames)
                              for label, pos in (("switch32", SWITCH), ("grille31", GRILLE),
                                                 ("checkpoint48", CHECKPOINT))})
    result.update(seat=i+1, shared_ticks=len(frames), movement=pilot.move, corridor_tick=pilot.passed,
                  approach_tick=pilot.approach, ceiling_tick=pilot.grab, upper_tick=pilot.upper,
                  tip_tick=pilot.tip, waypoint=pilot.waypoint, last_xyz=frames[-1].xyz[i],
                  stop=pilot.stop, complete=False)
    if pilot.revision >= 2:
        result["closest"]["checkpoint47"] = min(math.dist(f.xyz[i], EAST_MARKER) for f in frames)
        result.update(floor_tick=pilot.floor, lower_waypoint=pilot.leg, marker47_approach_tick=pilot.marker_approach,
                      crossings=pilot.crossing, takeoff_tick=pilot.takeoff, ramp_waypoint=pilot.ramp)
        if pilot.revision >= 3 and pilot.leg == len(LOWER) and pilot.crossing < len(CROSSINGS):
            run, land = CROSSINGS[pilot.crossing]
            result.update(crossing_run=run, crossing_target=land, crossing_jump_tick=pilot.jump_tick,
                          crossing_jump_gain=pilot.jump_gain)
            result["closest"]["runup_xy"] = min(math.dist(f.xyz[i][:2], run[:2])
                                                for f in frames if f.tick >= pilot.leg_start)
    if not (pilot.move and pilot.passed and pilot.approach and result["heading_samples"]
            and result["landing"] and result["outcome"] == "native_launch" and result["recipient"] == i+1
            and pilot.grab and result["response_tick"] < pilot.grab):
        return result
    climb = [f for f in frames if pilot.grab <= f.tick <= (pilot.upper or frames[-1].tick)]
    if len(climb) < 2:
        return result
    result["branch_movement"] = motion(climb, i)
    hit, key, moved = result["switch_tick"], result["key_tick"], result["grille_motion_tick"]
    if pilot.floor and not hit and not key and (folder/"checkpoint.txt").is_file():
        result["handoff47"] = checkpoint(folder, i+1, pilot.floor, frames[-1].tick, actor=47)
    if not (pilot.upper and hit and pilot.grab < pilot.upper <= hit):
        return result
    check(result["branch_movement"]["moved"] and any(f.held[i] & 15 for f in climb),
          "No independent post-launch movement")
    trace, = folder.glob("*.trace")
    clock = hub.clocks([trace], frames[0].tick, frames[-1].tick, 0, hub.ONWARD)
    result["owned_hit"] = owned_hit(folder, trace, clock, frames, i+1, result["lease"], hit)
    if not (key and moved and hit <= min(key, moved)):
        return result
    edge, = (int(r[1]) for r in rows(trace) if r[:1] == ["EDGE"] and
             r[2:] == ["Learn_30", "31", "17", "24", "0", "2", "4"])
    check(clock[hit] <= edge <= min(clock[key], clock[moved]), "Unrelated grille transition")
    result["passage"] = passage(frames, i, max(key, moved))
    if result["passage"] and (folder/"checkpoint.txt").is_file():
        result["checkpoint"] = checkpoint(folder, i+1, result["passage"][1], frames[-1].tick)
        result["complete"] = pilot.stop == "observation_end" and frames[-1].held == IDLE
    return result


def verify_start(folder, start, source, *, checkpoint_rescues=()):
    check(start["mode"] == "earned" and start["seat"] in (1, 2) and start["selection"]["forward_progress"]
          and not start["selection"]["synthetic"] and start["selection"]["destination"].lower() == route.LEVEL
          and route.hashes(source) == start["files"], "Changed or unearned arrival")
    game, entry, ledger, record = hub.saved(source)
    current, incoming, carried, _ = hub.saved(folder, checkpoint_rescues=checkpoint_rescues)
    expected = ("RESTORE "+record[1].decode("ascii").strip()+" WIPE" if record
                else "ENTRY "+game.level+" PLAYER")
    check(current.snapshot == game.snapshot and incoming == entry and carried == ledger
          and hashlib.sha256(entry).hexdigest() == start["entry_sha256"]
          and start["base"] == (record[0] if record else 0) and start["receipt"] == expected,
          "Changed campaign, entry or restore generation")
    hub.check_receipts(folder, expected)
    if not start["base"]:
        check(host_hash(folder/"checkpoint-state.entry") == start["entry_sha256"], "Wrong restored entry")
    check(not any((folder/name).exists() for name in ("wipe.txt", "campaign-rules-error.txt", "transition.txt")),
          "Unexpected visit boundary")
    hub.visits(folder, hub.ONWARD, restart=True)


def audit(folder):
    """Recheck a capture and its sibling earned sources without using summary.json."""
    start = json.loads((folder/"start.json").read_bytes())
    root = folder.parent
    source = root/start["source"]
    earned = start["selection"]["earned"]
    origin = root/earned["first_cage"] if earned["first_cage"] else None
    proof = hub.audit(source, root/start["hub"], checkpoint=root/earned["checkpoint"], origin=origin)
    check(start["selection"] == proof, "Changed selection proof")
    verify_start(folder, start, source)
    return analyze(folder, start)


async def record(args):
    check(not args.direct, "Earned arrival required")
    root = ROOT/"buildlogs/evidence"
    root.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="learn30-gate-", dir=root))
    print("Evidence", folder, flush=True)
    pilot = Pilot(args.seat)
    summary = dict(complete=False, seat=args.seat, limit=args.limit)
    try:
        start = route.stage(args, folder)
        start.update(seat=args.seat, limit=args.limit, host_sha256=host_hash(HOST), gate_revision=pilot.revision)
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        await attempt(args, folder, pilot, start["base"])
        check(host_hash(HOST) == start["host_sha256"], "Host changed during pilot")
        verify_start(folder, start, args.arrival)
        summary.update(analyze(folder, start))
        check(summary["complete"], "Incomplete Learn_30 gate route")
    except BaseException as exc:
        summary.update(error=repr(exc), complete=False, stop=pilot.stop, shared_ticks=len(pilot.frames))
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(summary, indent=2, allow_nan=False))
        print(json.dumps(summary, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--audit", type=Path)
    mode.add_argument("--arrival", type=Path)
    cli.add_argument("--hub", type=Path)
    cli.add_argument("--earned-from", type=Path)
    cli.add_argument("--first-cage", type=Path)
    cli.add_argument("--seat", type=int, choices=(1, 2), default=1)
    cli.add_argument("--limit", type=int, default=3600)
    cli.set_defaults(direct=False)
    args = cli.parse_args(argv)
    if args.arrival and not (args.hub and args.earned_from):
        cli.error("--arrival requires --hub and --earned-from")
    if args.audit and any((args.hub, args.earned_from, args.first_cage)):
        cli.error("--audit uses the recorded sources")
    if not 120 <= args.limit <= 6000:
        cli.error("--limit must be in 120..6000")
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.audit:
        print(json.dumps(audit(args.audit), indent=2, allow_nan=False))
    else:
        asyncio.run(record(args))
