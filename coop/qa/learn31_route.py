"""Four-peer Learn_31 tree and slide experiment to checkpoint 38.

python -B -m qa.learn31_route --direct --seat 1
python -B -m qa.learn31_route --arrival buildlogs/evidence/learn30-exit-...
python -B -m qa.learn31_route --arrival buildlogs/evidence/learn30-exit-... --onward
python -B -m qa.learn31_route --audit buildlogs/evidence/learn31-route-...

Direct diagnostics can prove local traversal only. Earned runs restart the
audited Learn_30 departure's committed visit in a private campaign copy.
--onward continues from the released marker to the far lake shelf before #56.
"""
import argparse
import asyncio
import hashlib
import json
import math
import os
import tempfile
from pathlib import Path
from unittest.mock import patch

from abilities.early_route import UP, DOWN, LEFT, RIGHT, JUMP
from net import checkpoints as cp, host
from qa import hub_destination as hub, learn30_exit as exit30, learn30_route as route, marker_receipt
from qa.checkpoint_live import world_fields
from qa.controls_live import Frame, IDLE, ROOT, check, motion
from qa.parallel_live import HOST, host_hash
from qa.progress_events import FLAGS, WORDS
from qa.story_live import Party


MAP, LEVEL = "Learn_31", "learn_31"
WATCH = route.ai_watch(1, 20, 38, 40, 25, 29, 56, 87)
DIAGNOSTIC = "DIAGNOSTIC-DIRECT.txt"
REVISION = 3
REVISIONS = (1, 2, REVISION)
SPAWN = (-181.58, 322.65, 25.59)
CHECKPOINT = (-177.334, 498.390, 12.414)
GROUND = (0, 1, 2, 3, 215)
# Fix.sna macro 29 checks 0x40 and excludes 0x8000. Macro 21 enters
# intelligence/reflex 28/9, clip 30. I28 (0x6bb175) selects 30..34.
CLIMB = range(30, 35)
# Fix.sna tdstState links: 31..34 -> 30 via 35..38, and 30 -> 31..34
# via 39..42. These keep the wall mechanics. 43 is the airborne entry
# transition, not evidence that the climb has taken hold.
WALL_TRANSITIONS = range(35, 43)
# Fix.sna I39 nodes 444, 456, 468: straight and the two fast leans.
SLIDING = (85, 153, 152)

# Floor vertices 0x3f18c:12, 0x3e4c8:16/17 and 0x32124:0.
APPROACH = (
    ("tunnel", -182.7, 332.5, 13.4), ("ramp", -183.2, 342.7, 14.1),
    ("rise", -186.8, 353.3, 21), ("clearing", -196, 363, 23),
    ("runup", -202.7, 369.5, 24.7),
)
# Learn_31.sna 0x37ba8 and 0x3c6d8. The strips overlap in Z, but
# winding around the trunk is necessary to stay on the climb material.
GRAB = ("grab", -203.77, 373.62, 30.83)  # Lum 40
TREE = (
    ("lower", -202, 375, 37.5), ("south", -199, 373.8, 42),
    ("fork", -196, 374.5, 44), ("east", -192.6, 377.7, 48),
    ("elbow", -192.6, 381.6, 53.8), ("north", -195, 384.5, 56.8),
    ("upper", -199, 384.1, 60), ("rim", -202, 382.9, 63),
    ("crown", -204, 380.3, 65),
)
# The limb is only ~3.5 units wide at its root (0x37ba8:49/51/52).
# 0x3c244 triangles 10 (8,9,7), 1 (9,4,1): almost vertical riser,
# then a broad ramp. Jump from the narrow limb and land inside the ramp.
WOOD_RUN = -212.45
WOOD = ("wood", -218, 377.35, 65)
LIMB = (
    ("branch", -211.5, 378.7, 62.6), WOOD,
    ("lip", -224.2, 377.6, 67.2),  # 0x3c14c:3
)
# Midpoints of the 0x1 floor pairs, not the higher side walls or Lums.
# 0x77db0:7/8,2/3,15/16; 0x7ac8c:8/9..32/33; 0x7db74:0/1,6/7.
SLIDE = (
    ("chute", -232.35, 380, 64.8), ("west", -241.3, 396.3, 58.4),
    ("bend", -240.25, 411.9, 47.1), ("curve", -227.55, 425.7, 42.7),
    ("straight", -211, 430.3, 36.3), ("turn", -196.5, 439.75, 28.2),
    ("steep", -188.55, 454.25, 17.7), ("return", -193.2, 467.45, 13.9),
    ("bottom", -199.1, 477.2, 11.4), ("outlet", -201.65, 486.6, 11.6),
)
BANK = (("bank", -196, 495.6, 12.5), ("shore", -185, 499, 12.4),
        ("marker", *CHECKPOINT))
COURSE = APPROACH+(GRAB,)+TREE+LIMB+SLIDE+BANK
LEGACY_COURSE = tuple(("wood", -216, 377, 64) if p == WOOD else p for p in COURSE)
# Optional lake crossing. 0x4e344 vertices 0/1/14, 3/15, 36/38/35/37,
# 4/19/20, 13/28/27, 25/26/21, 22/23/7, 24/67/10. The little panel
# above the lower strip needs a fresh jump, not UP across bare rock.
LAKE = (
    ("vines", -177.6, 492.7, 16), ("lake_west", -172.8, 489.3, 15.8),
    ("low_strip", -162.4, 478.6, 15.6), ("spring", -159, 476.2, 15.25),
    ("panel", -158, 474.6, 20), ("high_strip", -158, 475.1, 24.7),
    ("overhang", -151, 471.7, 26.5), ("arc", -145, 468, 28.1),
    ("canopy", -140, 465.3, 30.65), ("corner", -133, 463.3, 31.3),
    ("inside", -130.4, 465, 28), ("outside", -128.8, 469.9, 27.1),
    ("lake_east", -125.8, 475.8, 23), ("descent", -122.55, 482.2, 16.3),
    ("waterline", -122.5, 487.5, 15.5), ("far_wall", -122.6, 497, 15.7),
)
# 0x48e94:39/59/60, well outside the staged trigger's six-unit radius.
SHELF = ("shelf", -126.5, 504, 13.4)


class Pilot:
    def __init__(self, seat, revision=REVISION, *, onward=False):
        check(type(revision) is int and revision in REVISIONS, "Unknown Learn_31 pilot revision")
        check(type(onward) is bool and (not onward or revision >= 3), "Invalid onward mode")
        self.revision = revision
        self.onward = onward
        self.course = LEGACY_COURSE if revision < 3 else COURSE
        if onward:
            self.course += LAKE+(SHELF,)
        self.index = seat-1
        self.leg = self.ready = self.still = self.idle = 0
        self.started = self.stop = self.previous = self.arrived = None
        self.reached = {}
        self.jumps = {}
        self.last_gain = self.high = self.bend_z = None
        self.side = RIGHT
        self.side_start = None
        self.reversals = []
        self.wall_transitions = {}
        self.guest_turn = None
        self.closest = math.inf
        self.shelf = None

    @property
    def target(self):
        return self.course[self.leg]

    def halt(self, reason):
        self.stop = reason
        return 0

    def step(self, level, frame, free, poses):
        check(level == LEVEL and not self.stop, "Unexpected visit or frames after stop")
        i, tick = self.index, frame.tick
        pos, clip = frame.xyz[i], poses[i] >> 16
        if self.previous is None:
            check(math.dist(pos, SPAWN) < 5 and frame.held == IDLE, "Not the Learn_31 opening fall")
        if not self.started:
            settled = (free and frame.held == IDLE and poses[0] >> 16 in GROUND and clip in GROUND
                       and math.dist(pos[:2], SPAWN[:2]) < 5 and 12 < pos[2] < 17
                       and self.previous and abs(pos[2]-self.previous[2]) < .04)
            self.ready = self.ready+1 if settled else 0
            if self.ready < hub.SETTLE:
                self.previous = pos
                return IDLE
            self.started = tick
        if not free:
            self.stop = "lost_control"
            return IDLE
        if math.dist(pos, self.previous) >= 2:
            self.stop = "discontinuity"
            return IDLE
        if tick-next(reversed(self.reached.values()), self.started) > 420:
            self.stop = "blocked_"+self.target[0]
            return IDLE
        mask = self.navigate(frame, pos, clip)
        self.previous = pos
        return tuple(mask if j == i else 0 for j in range(4))

    def jump(self, frame, direction, *, hover=False):
        """Time edges from the echo, not from an unacknowledged request."""
        name, tick = self.target[0], frame.tick
        leap = self.jumps.setdefault(name, dict(request=tick))
        held = frame.held[self.index] & JUMP
        if held:
            leap.setdefault("applied", tick)
        if "applied" not in leap:
            if tick-leap["request"] >= 12:
                return self.halt("unapplied_"+name)
            return direction | JUMP
        age = tick-leap["applied"]
        if age >= 17 and not held:
            leap.setdefault("released", tick)
        if age < 17 or hover and 37 <= age < 95 and "released" in leap:
            return direction | JUMP
        return direction

    def advance(self, tick):
        self.reached[self.target[0]] = tick
        self.leg += 1
        self.still = 0
        self.side_start = None
        self.closest = math.inf

    def climb(self, frame, pos, *, transitioning=False):
        # Procedur.c:5120-5167: plane 2 bypasses the compass override.
        # UP maps to local Z; horizontal motion follows the actor's X
        # axis with a camera-dependent sign. Recheck that sign on motion.
        tick, i = frame.tick, self.index
        name, x, y, z = self.target
        lake = self.target in LAKE
        if lake:
            # Long horizontal traverses and descents need progress toward
            # the next panel, not a rising altitude record.
            remaining = math.dist(pos, (x, y, z))
            if remaining < self.closest-.25:
                self.closest, self.last_gain = remaining, tick
            if tick-self.last_gain > 100:
                return self.halt("stalled_climb_"+name)
        else:
            if pos[2] > self.high+.25:
                self.high, self.last_gain = pos[2], tick
            if pos[2] < self.high-2 or tick-self.last_gain > 125:
                return self.halt("stalled_climb_"+name)
        if not frame.yaw[i]:
            return self.halt("missing_wall_heading")
        angle = math.tau*(frame.yaw[i]-1)/65536
        # P2 uses the camera left at spawn with P1. At tdor18b0:870
        # dot(actor.X, camera.X) flips on 250 -> 283 degrees. Waiting
        # ten ticks to measure travel crosses back onto the old face.
        # Predict once, then retain motion feedback on the new face.
        if (self.revision >= 3 and i == 1 and name in ("elbow", "north")
                and self.guest_turn is None and math.cos(angle) > 0):
            self.guest_turn = tick
            self.side_start = None
            if self.side != LEFT:
                self.side = LEFT
                self.reversals.append(tick)
        # Actor -X points along the intended wrap (east on the south face).
        along = (pos[0]-x)*math.cos(angle)+(pos[1]-y)*math.sin(angle)
        rise = z-pos[2]
        height = abs(rise) if lake else rise
        lateral = abs(along) > max(.55, height*.45)
        mask = 0
        if height > max(.35, abs(along)*.45):
            mask = UP if rise > 0 else DOWN
        if lateral:
            key = self.side if along > 0 else self.side ^ (LEFT | RIGHT)
            if frame.held[i] & (LEFT | RIGHT) == key:
                if not self.side_start or self.side_start[0] != key:
                    self.side_start = (key, tick, pos, angle)
                _, first, start, yaw = self.side_start
                if tick-first >= 10:
                    travel = ((start[0]-pos[0])*math.cos(yaw)+(start[1]-pos[1])*math.sin(yaw))
                    if travel*math.copysign(1, along) < -.2:
                        self.side ^= LEFT | RIGHT
                        key ^= LEFT | RIGHT
                        self.reversals.append(tick)
                    self.side_start = None
            else:
                self.side_start = None
            mask |= key
        else:
            self.side_start = None
        # If a transition carries us onto the bend, let it settle rather
        # than pushing above the strip while waiting for a full action.
        return mask if transitioning or lake else mask or UP

    def navigate(self, frame, pos, clip):
        tick = frame.tick
        name, x, y, z = self.target
        distance = math.dist(pos[:2], (x, y))
        dz = pos[2]-z
        grounded = clip in GROUND
        if self.leg >= len(COURSE):
            return self.cross_lake(frame, pos, clip, distance, dz)
        if self.target == GRAB:
            if clip in CLIMB:
                if not (self.jumps.get(name, {}).get("applied") and distance < 4 and -4 < dz < 4):
                    return self.halt("unexpected_grab")
                self.last_gain = tick
                self.high = self.bend_z = pos[2]
                self.advance(tick)
                return UP
            if name not in self.jumps and not grounded:
                return self.halt("lost_runup")
            if pos[2] < 22 or tick-self.reached["runup"] > 95:
                return self.halt("missed_grab")
            return self.jump(frame, route.steer(pos, (-202.5, 375.2)))
        if self.target in TREE:
            # fnliyjcx: 3 -> 28 / 3 -> 9 at 546, grab at 548. At 553
            # clip 36 was still running MecSetClimbSpeedLimit. Keep steering
            # through blends, but only full I28 clips can earn a waypoint.
            transitioning = self.revision >= 2 and clip in WALL_TRANSITIONS
            if transitioning:
                self.wall_transitions.setdefault(str(clip), tick)
            attached = clip in CLIMB or transitioning
            self.still = 0 if attached else self.still+1
            if self.still > 4 or clip and not attached:
                return self.halt("lost_tree_"+name)
            if (clip in CLIMB and distance < (1.2 if name == "crown" else 1.85) and -.65 <= dz <= 2
                    and pos[2] > self.bend_z+.5):
                self.bend_z = pos[2]
                self.advance(tick)
                if self.target == LIMB[0]:
                    return self.jump(frame, route.steer(pos, self.target[1:]))
            return self.climb(frame, pos, transitioning=transitioning)
        if self.target == LIMB[0]:
            if dz < -2:
                return self.halt("missed_branch")
            if distance < 2 and abs(dz) < 1 and grounded and tick-self.reached["crown"] > 20:
                self.still += 1
                if self.still >= 4:
                    self.advance(tick)
                    return route.steer(pos, self.target[1:])
                return 0
            self.still = 0
            return self.jump(frame, route.steer(pos, (x, y)) if distance > .6 else 0,
                             hover=not grounded and distance > 2.4)
        if self.target == WOOD:
            if pos[2] < 61:
                return self.halt("missed_wood")
            leap = self.jumps.get(name)
            if leap is None:
                if pos[0] > WOOD_RUN or not grounded:
                    return route.steer(pos, (x, y))
                if pos[0] < -214.1 or not 62 <= pos[2] < 63.5 or frame.held[self.index] & JUMP:
                    return self.halt("lost_wood_runup")
            elif "released" in leap:
                landed = (grounded and tick-leap["applied"] >= 40 and distance < 1.65
                          and abs(dz) < .95 and abs(pos[2]-self.previous[2]) < .08)
                self.still = self.still+1 if landed else 0
                if self.still >= 4:
                    self.advance(tick)
                    return route.steer(pos, self.target[1:])
                if self.still:
                    return 0
            return self.jump(frame, route.steer(pos, (x, y)) if distance > 1 else 0)
        if self.target in SLIDE:
            a = self.course[self.leg-1][1:]
            length = math.dist(a[:2], (x, y))
            ux, uy = (x-a[0])/length, (y-a[1])/length
            left = (x-pos[0])*ux+(y-pos[1])*uy
            across = (x-pos[0])*uy-(y-pos[1])*ux
            floor = z+(a[2]-z)*max(0, min(1, left/length))
            if abs(across) > 8 or abs(pos[2]-floor) > 6 or left < -6:
                return self.halt("off_slide_"+name)
            if left < 2.6 and abs(across) < 6 and abs(dz) < 4.5:
                self.advance(tick)
                return route.steer(pos, self.target[1:])
            if self.revision >= 3 and left < 6:
                # Steer through the bend before inertia takes us up the
                # outside wall. Still require passage at the actual gate.
                _, nx, ny, _ = self.course[self.leg+1]
                lead = (6-left)/math.hypot(nx-x, ny-y)
                return route.steer(pos, (x+lead*(nx-x), y+lead*(ny-y)))
            lead = max(0, left-6)
            return route.steer(pos, (x-lead*ux, y-lead*uy))
        if pos[2] < min(z, self.course[self.leg-1][3] if self.leg else 13)-3:
            return self.halt("lost_floor_"+name)
        if name == "marker":
            if math.dist(pos, CHECKPOINT) < 1.05 and grounded:
                self.arrived = self.arrived or tick
                self.idle = self.idle+1 if frame.held == IDLE else 0
                if self.idle >= 60:
                    if self.onward:
                        self.advance(tick)
                        self.idle = 0
                        self.side = LEFT if self.index == 1 else RIGHT
                    else:
                        self.stop = "observation_end"
                return 0
            self.idle = 0
            return route.steer(pos, CHECKPOINT)
        if distance < (1 if name == "runup" else 1.7) and abs(dz) < 1.65 and grounded:
            self.advance(tick)
            if self.target == GRAB:
                return self.navigate(frame, pos, clip)
            return route.steer(pos, self.target[1:])
        return route.steer(pos, (x, y))

    def cross_lake(self, frame, pos, clip, distance, dz):
        tick = frame.tick
        name, x, y, z = self.target
        if pos[2] < 10:
            return self.halt("fell_in_lake")
        if self.target == SHELF:
            leap = self.jumps[name]
            landed = ("released" in leap and clip in GROUND and distance < 1.5 and abs(dz) < 1
                      and tick-leap["applied"] >= 40 and abs(pos[2]-self.previous[2]) < .08)
            if landed:
                self.idle = self.idle+1 if frame.held == IDLE else 0
                if self.idle >= 60:
                    self.shelf = tick
                    return self.halt("observation_end")
                return 0
            self.idle = 0
            return self.jump(frame, route.steer(pos, (x, y)) if distance > .75 else 0,
                             hover=distance > 2.4 and clip not in GROUND)
        if name in ("vines", "panel"):
            # Face the wall in flight. A carried wall pose immediately
            # after spring is not evidence of detachment and a new grab.
            leap = self.jumps.get(name, {})
            if clip in CLIMB and "released" in leap:
                if distance > 3 or abs(dz) > 2.6:
                    return self.halt("missed_"+name)
                self.advance(tick)
            else:
                if tick-leap.get("request", tick) > 95:
                    return self.halt("missed_"+name)
                return self.jump(frame, route.steer(pos, (x-.7, y-1.6)))
        else:
            self.still = self.still+1 if not clip else 0
            if self.still > 4 or clip and clip not in CLIMB and clip not in WALL_TRANSITIONS:
                return self.halt("lost_wall_"+name)
            if clip in CLIMB and distance < (1 if name == "spring" else 1.5) and abs(dz) < .75:
                self.advance(tick)
                if self.target == SHELF:
                    return self.jump(frame, route.steer(pos, SHELF[1:]))
                if self.target[0] == "panel":
                    return self.navigate(frame, pos, clip)
        return self.climb(frame, pos, transitioning=clip in WALL_TRANSITIONS)


def source_proof(source):
    check(not source.name.startswith("diagnostic-") and not list(source.glob("DIAGNOSTIC-*")),
          "Diagnostic source")
    files = route.hashes(source)
    proof = exit30.audit(source)
    check(proof["complete"] and proof["stop"] == "observation_end" and proof["revision"] == 6
          and proof["exit"]["actor"] == 73 and proof["exit"]["seat"] == proof["seat"]
          and proof["arrival"] == proof["exit_tick"]+1, "Incomplete Learn_30 exit")
    before = hub.saved(source)
    game, entry, _, record = before
    check(game.level.lower() == LEVEL and game.previous.lower() == exit30.SOURCE and game.revision == 6
          and game.entry[:2] == (10, 1) and not record and cp.valid_entry(entry, MAP, proof["exit_tick"])
          and entry == (source/"final/checkpoint-state.entry").read_bytes()
          and files == route.hashes(source), "Expected fresh committed Learn_31 entry 10/1")
    # This is a new listener on the committed entry, not a CP2 resume at the
    # source wire tick. The departure tick is still sealed inside the OSP2.
    return dict(mode="earned", source=source.name, files=files, base=0, exit_tick=proof["exit_tick"],
                exit_seat=proof["seat"], entry=list(game.entry), entry_sha256=hashlib.sha256(entry).hexdigest()), before


def stage(args, folder):
    if args.direct:
        (folder/DIAGNOSTIC).write_text("Direct Learn_31 diagnostic. Exclude from earned progress.\n")
        return dict(mode="direct", base=0), None
    manifest, before = source_proof(args.arrival)
    for name in manifest["files"]:
        with (folder/name).open("xb") as out:
            out.write((args.arrival/name).read_bytes())
    check(route.hashes(args.arrival) == route.hashes(folder) == manifest["files"], "Changed staging source")
    return manifest, before


async def attempt(folder, start, pilot):
    stop = folder/"stop"
    mode = (["--level", MAP] if start["mode"] == "direct"
            else ["--story", "--campaign", str(folder/"campaign.json")])
    options = host.parse_args(mode+["--players", "4", "--capacity", "4", "--port", "0",
                                    "--frames", str(start["limit"]+60), "--pause-budget", "0",
                                    "--trace-dir", str(folder), "--record-world", "--stop-file", str(stop)])
    options.on_ready = lambda port: setattr(options, "port", port)
    trace, session = host.engine_trace, host.session

    def launch(env, box, level, *params):
        expected = " ".join(map(str, start["entry"])) if "entry" in start else None
        check(level.lower() == LEVEL and env.get("OSO_ENTRY") == expected, "Wrong launch or entry")
        env.update(OSO_AI_WATCH=WATCH, OSO_WATER_TRACE="1")
        return trace(env, box, level, *params)

    async def preserve(box, *params):
        try:
            return await session(box, *params)
        finally:
            exit30.preserve(box, folder)

    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", launch), \
            patch.object(host, "session", preserve):
        engine = asyncio.create_task(host.run(options))
        party = Party(engine, [])
        try:
            await asyncio.wait_for(exit30.drive(party, options, folder, start, pilot), 90+start["limit"]/20)
        finally:
            stop.touch()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks, return_exceptions=True)
            await asyncio.gather(*(p.client.close() for p in party.peers), return_exceptions=True)
            await engine


def verify_entry(folder, before):
    check(not any((folder/name).exists() for name in (
        "wipe.txt", "transition.txt", "transition.tmp", "exit-proof.txt", "campaign-rules-error.txt",
        "restore.txt", "restore-result.txt", "restore-previous.txt", "checkpoint-state.previous",
        "checkpoint-state.exit", "world.txt", "life.log")), "Unexpected boundary or alternate evidence")
    log = folder/"checkpoint.log"
    events = log.read_text().splitlines() if log.exists() else []
    receipts = [line for line in events if not line.startswith("CAPTURE ")]
    check(all(line.endswith(" OVERLAP") for line in events if line.startswith("CAPTURE ")),
          "Unexpected forced checkpoint or placement")
    path = folder/"checkpoint-state.entry"
    if before is None:
        check((folder/DIAGNOSTIC).is_file() and not route.hashes(folder) and not path.exists()
              and not receipts, "Direct diagnostic has campaign or restore evidence")
        return None
    check(not folder.name.startswith("diagnostic-") and not list(folder.glob("DIAGNOSTIC-*"))
          and receipts == ["ENTRY Learn_31 PLAYER"], "Missing natural Learn_31 entry")
    game, incoming, ledger, record = hub.saved(folder)
    check(game.snapshot == before[0].snapshot and incoming == before[1] == path.read_bytes()
          and ledger == before[2], "Changed campaign, ledger or native entry")
    if record:
        check(host.recovery_report(folder/"campaign.json", game)["selected"] == "primary",
              "Checkpoint is not primary")
    return record


def host_frame(row, parts, owners, sent, i):
    """Direct visits lack the story inventory required by exit30.host_frame."""
    t = row["tick"]
    data, state, extra = parts[b"WORLD"], parts[b"STATE"], parts[b"EXTRA"]
    digest = hashlib.sha256(b" ".join([b"WORLD", str(t).encode(), *data])).hexdigest()
    xyz = [list(map(float, raw)) for raw in (state[:3], state[4:], extra[1:4], extra[6:9])]
    hp = list(map(int, (*data[:2], extra[4], extra[9])))
    leases = tuple(map(int, parts[b"OWNERS"]))
    check((owners is None or owners == leases) and len(leases) == len(set(leases)) == 4 and min(leases) > 0
          and state[3] == b"1" and extra[0] == b"12" and data[3] == b"0"
          and min(hp) > 0 and not any(map(int, parts[b"LIFE"])), f"Lost seat or life at {t}")
    check(row["level"] == LEVEL and row["world_sha256"] == [digest]*4 and row["xyz"] == xyz
          and row["hp"] == hp and row["credit"] == list(map(int, parts[b"CREDIT"]))
          and row["held"]+row["yaw"]+row["pose"] == list(map(int, parts[b"KEYS"]))
          and all(len(row[key]) == 4 for key in ("held", "yaw", "pose", "sent"))
          and [row["gate"]] == list(map(int, parts[b"EGATE"]))
          and [row["scene"]] == list(map(int, parts[b"SCENE"]))
          and row["flags"] == list(map(int, parts[b"FLAGS"]))
          and row["cells"] == list(map(int, parts[b"CELLS"])), f"Host/peer disagreement at {t}")
    frame = Frame(t, xyz, tuple(row["held"]), row["yaw"])
    free = not row["scene"] and not row["gate"]
    check(not any(m for j, m in enumerate(frame.held) if j != i) and (free or frame.held == IDLE),
          f"Competing or locked input at {t}")
    owner, seq = map(int, parts[b"SAMPLES"][2*i:2*i+2])
    mask = frame.held[i]
    if mask:
        sample = sent.get((i+1, seq))
        check(owner == leases[i] and sample and sample[1] == mask and 0 < t-sample[0] <= 45,
              f"Wrong timed input owner at {t}")
    return frame, free, leases, seq


def native_support(path, seat, last):
    grounded, seen = set(), set()
    with path.with_suffix(".life.log").open() as stream:
        for line in stream:
            row = line.split()
            if row[:1] == ["WATER1"] and int(row[2]) == seat and int(row[1]) <= last:
                tick = int(row[1])
                check(len(row) == 10 and tick not in seen and set(row[3:]) <= {"0", "1"},
                      "Invalid or duplicate support sample")
                seen.add(tick)
                # On-ground dynamics AND current collision report.
                if row[3:8] == ["0", "0", "0", "1", "1"] and row[9] == "1":
                    grounded.add(tick)
    return grounded


def script_events(path, clock):
    """#38's retail zone checks fixed Ray even when a guest earns CP2."""
    wire = {local: t for t, local in clock.items()}
    reads, zone = [], []
    with path.with_suffix(".trace.ai").open() as stream:
        for line in stream:
            level, local, actor, rule, node, value = line.split()
            check(level == MAP and node not in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"),
                  "Unexpected script visit or departure")
            t = wire.get(int(local))
            if t and actor == "20" and node == "eProc_GetUsedExitIdentifier":
                reads.append(t)
            if t and actor == "38" and rule == "1" and node == "eCond_CollidePersoZDDNoWithPerso" and value == "1":
                zone.append(t)
    check(len(reads) == 1, "Missing or repeated native entry read")
    return dict(entry_read=reads[0], hero_zone38=zone)


def jump_proof(pilot, name, frames, rows, axes, grounded, end, *, wall=False):
    """Tie the actual takeoff, free flight and release to the requested edge."""
    i = pilot.index
    leap = pilot.jumps.get(name, {})
    first, applied, released = (leap.get(key) for key in ("request", "applied", "released"))
    check(first and applied and released and first < applied <= first+12 and applied+17 <= released < end
          and not frames[applied-1].held[i] & JUMP and frames[applied].held[i] & JUMP
          and not frames[released].held[i] & JUMP
          and (rows[first]["pose"][i] >> 16 in CLIMB if wall else {first, applied-1} <= grounded),
          "Missing supported jump edge to "+name)
    flight = [t for t in range(applied, end) if t in axes and t not in grounded
              and rows[t]["pose"][i] >> 16 in (4, 6, 7, 80, 81, 82)
              and frames[t].xyz[i][2] > frames[first].xyz[i][2]+1]
    check(len(flight) >= 3, "Missing driven flight to "+name)
    return len(flight)


def native_course(pilot, frames, rows, axes, grounded, visit, clock):
    """Require the actual wall and slide modes as well as controlled travel."""
    i, reached = pilot.index, pilot.reached
    expected = [p[0] for p in COURSE[:-1]]
    check(pilot.started and pilot.arrived and list(reached)[:len(expected)] == expected
          and ("marker" in reached if pilot.onward else list(reached) == expected and pilot.stop == "observation_end"),
          "Incomplete tree or slide")
    check(all(t in grounded for t in (pilot.started, reached["runup"], reached["branch"], pilot.arrived)),
          "Missing landing or takeoff support")
    check(all("applied" in pilot.jumps[k] for k in ("grab", "branch")), "Missing applied jumps")
    driven = {}
    if pilot.revision >= 3:
        check(all(t in grounded for t in range(reached["wood"]-3, reached["wood"]+1))
              and reached["branch"] < pilot.jumps.get("wood", {}).get("request", 0) < reached["wood"],
              "Missing supported wood landing or runup")
        for name in ("grab", "branch", "wood"):
            driven[name+"_flight"] = jump_proof(pilot, name, frames, rows, axes, grounded, reached[name],
                                                wall=name == "branch")
    begin = pilot.started
    for name in ("runup", "grab", "lower", "south", "east", "elbow", "north", "rim",
                 "crown", "lip", "bend", "turn", "bottom", "shore", "marker"):
        end = pilot.arrived if name == "marker" else reached[name]
        wall = reached["grab"] <= begin < reached["crown"]
        ticks = [t for t in range(begin+1, end+1) if frames[t].held[i] & 15
                 and math.dist(frames[t-1].xyz[i], frames[t].xyz[i]) > .005
                 and (rows[t]["pose"][i] >> 16 in CLIMB if wall else t in axes)]
        check(len(ticks) >= 3, "Missing owned travel to "+name)
        if wall:
            check(any(frames[t].held[i] & UP and frames[t].xyz[i][2] > frames[t-1].xyz[i][2]
                      for t in ticks), "No driven ascent to "+name)
        driven[name] = len(ticks)
        begin = end
    sliding = SLIDING if pilot.revision >= 3 else (85, 86)
    slide = [t for t in range(reached["chute"], reached["bottom"]+1)
             if t in axes and t in grounded and rows[t]["pose"][i] >> 16 in sliding]
    check(len(slide) >= 12 and slide[0] < reached["bend"] and slide[-1] > reached["turn"],
          "Missing sustained driven slide")
    if i == 0:
        # The fixed actor's AI is traced for P1 only. A guest has its own
        # echoed clips; never borrow actor 1's edges for a guest traversal.
        for channel, target, first, last in (
                (0, 28, reached["runup"], reached["grab"]), (1, 9, reached["runup"], reached["grab"]),
                (0, 39, reached["lip"], slide[0]), (1, 15, reached["lip"], slide[0])):
            check(any(clock[first] <= local <= clock[last]+1 and key[1:5] == (1, 0, 0, channel)
                      and key[-1] == target for _, local, key in visit["rows"]),
                  f"Missing hero mode {channel}/{target}")
    return dict(driven=driven, slide_ticks=len(slide),
                climb_gain=frames[reached["crown"]].xyz[i][2]-frames[reached["grab"]].xyz[i][2])


def native_lake(pilot, frames, rows, axes, grounded, visit, clock):
    i, reached = pilot.index, pilot.reached
    check(pilot.shelf and pilot.stop == "observation_end" and list(reached) == [p[0] for p in COURSE+LAKE]
          and all(t in grounded for t in range(pilot.shelf-59, pilot.shelf+1)),
          "Incomplete lake crossing")
    flights = {}
    for name in ("vines", "panel", "shelf"):
        end = reached.get(name, pilot.shelf)
        flights[name] = jump_proof(pilot, name, frames, rows, axes, grounded, end, wall=name != "vines")
        if i == 0 and name != "shelf":
            first = pilot.jumps[name]["applied"]
            for channel, target in ((0, 28), (1, 9)):
                check(any(clock[first] < local <= clock[end]+1 and key[1:5] == (1, 0, 0, channel)
                          and key[-1] == target for _, local, key in visit["rows"]),
                      "Missing hero reattachment to "+name)
    driven = {}
    for a, b in zip(LAKE, LAKE[1:]):
        if b[0] == "panel":
            continue
        begin, end = reached[a[0]], reached[b[0]]
        ticks = [t for t in range(begin+1, end+1) if frames[t].held[i] & 15
                 and rows[t]["pose"][i] >> 16 in CLIMB
                 and math.dist(frames[t-1].xyz[i], frames[t].xyz[i]) > .005]
        check(len(ticks) >= 3, "Missing owned lake travel to "+b[0])
        driven[b[0]] = len(ticks)
    return dict(shelf=pilot.shelf, flights=flights, driven=driven)


def checkpoint(folder, pilot, rows, grounded, markers, before, record):
    receipt = marker_receipt.verify(folder)
    tick, i = receipt["checkpoint"], pilot.index
    check(receipt["level"] == MAP and receipt["registered_world"] and receipt["mask"] == 15
          and receipt["trigger"] == dict(actor=38, seat=i+1, after_restore=False)
          and pilot.reached["shore"] < tick <= max(rows) and tick in grounded and tick in markers,
          "Missing supported, owned checkpoint 38")
    row, state = (folder/"checkpoint.txt").read_bytes(), (folder/"checkpoint-state.bin").read_bytes()
    check(row.startswith(b"CP2 Learn_31 ") and math.dist(rows[tick]["xyz"][i], CHECKPOINT) <= 1.501,
          "Wrong marker or CP2 roster")
    fields = world_fields(state)
    check([int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS] == rows[tick]["flags"]+rows[tick]["cells"]
          and list(cp.HEADER.unpack_from(state)[3:6]) == rows[tick]["credit"], "Wrong saved World or credits")
    if before:
        check(record and record[:3] == (tick, row, state) and cp.retains_progress(MAP, state, before[1]),
              "Missing durable checkpoint 38 or lost entry progress")
    return receipt


def analyze(folder, start, before):
    record = verify_entry(folder, before)
    rows = {}
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), 1):
            check(row["tick"] == t <= start["limit"], "Missing or excess shared frames")
            rows[t] = row
    check(rows, "No shared frames")
    last = max(rows)
    door = hub.ONWARD._replace(level=LEVEL)
    paths, (visit,) = hub.visits(folder, door, restart=True)
    path, = paths
    clock = hub.clocks(paths, 1, last, 0, door)
    check(any(key[1:] == (20, 2, 19, 0, 1, 2) for _, _, key in visit["rows"]),
          "Missing Learn_31 level World initialization")
    sent = exit30.writes(folder, rows)
    pilot = Pilot(start["seat"], start["revision"], onward=start.get("onward", False))
    i = pilot.index
    check(all(seat == i+1 for seat, _ in sent), "Competing writer")
    heads = exit30.headings(path, LEVEL, clock) if path.with_suffix(".heading.log").exists() else {}
    grounded = native_support(path, i+1, last)
    frames, axes, markers = {}, set(), set()
    owners = movement = None
    applied = 0
    if before:
        imported = world_fields(before[1])
        required = int.from_bytes(imported["42[0]"][-1], "little") & 0xc0
    world, = folder.glob("session-*.world.log")
    with world.open("rb") as stream:
        native = hub.host_frames(stream, 1, last)
        for t, row in rows.items():
            parts = next(native, None)
            check(parts, f"Truncated host capture at {t}")
            frame, free, owners, seq = host_frame(row, parts, owners, sent, i)
            frames[t] = frame
            if before:
                hub.inventory(row["flags"][3], row["cells"])
                check(row["cells"][exit30.gate.CELL] & exit30.gate.MASK
                      and row["cells"][0] & required == required, f"Lost Learn_30 keys at {t}")
            if frame.held[i]:
                check(seq >= applied, f"Replayed input sequence at {t}")
                applied = seq
                if (i+1, frame.held[i], owners[i], seq) in heads.get(t, ()):
                    axes.add(t)
            for item in parts[b"WORLD"][4:]:
                if item.startswith(b"38,"):
                    actor = item.split(b",")
                    check(actor[1:3] == [b"GenCheckpoint", b"CHR_CheckP"]
                          and math.dist(tuple(map(float, actor[6:9])), CHECKPOINT) < .01,
                          "Changed Learn_31 checkpoint identity")
                    if int(actor[3]) & 0x17 == 6:
                        markers.add(t)
            command = pilot.step(row["level"], frame, free, row["pose"])
            if t == start["limit"] and not pilot.stop:
                pilot.stop, command = "limit", IDLE
            check(list(command) == row["sent"], f"Changed pilot command at {t}")
            if not movement and pilot.started and t >= pilot.started+12 and t in axes:
                window = [frames[k] for k in range(t-11, t+1)]
                if all(f.held == frame.held for f in window):
                    measured = motion(window, i)
                    if measured["moved"]:
                        movement = measured
    check(pilot.stop, "Truncated route before stop")
    result = dict(mode=start["mode"], complete=False, route_complete=False, seat=i+1, lease=owners[i],
                  stop=pilot.stop, shared_ticks=last, started=pilot.started, movement=movement,
                  reached=pilot.reached, target=pilot.target[0], jumps=pilot.jumps, reversals=pilot.reversals,
                  last_xyz=frames[last].xyz[i], last_clip=rows[last]["pose"][i] >> 16,
                  closest_marker=min(math.dist(f.xyz[i], CHECKPOINT) for f in frames.values()))
    result.update(script_events(path, clock))
    if pilot.revision >= 2:
        result.update(wall_transitions=pilot.wall_transitions, climb_high=pilot.high)
    if pilot.revision >= 3:
        result.update(onward=pilot.onward, guest_turn=pilot.guest_turn, marker_complete=False)
    check(not pilot.started or result["entry_read"] < pilot.started, "Movement before entry read")
    if before:
        result.update(revision=before[0].revision, entry=start["entry"], exit_tick=start["exit_tick"])
    if pilot.stop == "observation_end" or "marker" in pilot.reached:
        released = pilot.reached.get("marker", last)
        check(movement and frames[released].held == IDLE, "No independent travel or final release")
        result.update(native_course(pilot, frames, rows, axes, grounded, visit, clock))
        result["checkpoint"] = checkpoint(folder, pilot, rows, grounded, markers, before, record)
        if pilot.revision >= 3:
            check(result["checkpoint"]["checkpoint"] <= released and released in grounded,
                  "Missing supported marker release")
            result.update(marker_complete=True, marker_release=released)
    if pilot.stop == "observation_end":
        check(frames[last].held == IDLE, "Missing final release")
        if pilot.onward:
            result["lake"] = native_lake(pilot, frames, rows, axes, grounded, visit, clock)
        result.update(route_complete=True, complete=before is not None)
    return result


def audit(folder):
    """Rebuild the chain from the recorded inputs and sibling source, never summary.json."""
    start = json.loads((folder/"start.json").read_bytes())
    check(start["seat"] in (1, 2) and 120 <= start["limit"] <= 12000 and start["base"] == 0
          and start["revision"] in REVISIONS, "Invalid Learn_31 manifest")
    if start["mode"] == "direct":
        check("source" not in start and "entry" not in start, "Mixed direct and campaign sources")
        before = None
    else:
        name = start["source"]
        check(start["mode"] == "earned" and name and name != ".." and Path(name).name == name,
              "Invalid earned source")
        manifest, before = source_proof(folder.parent/name)
        check(all(start[k] == v for k, v in manifest.items()), "Changed Learn_30 provenance")
    return analyze(folder, start, before)


async def record(args):
    root = ROOT/"buildlogs/evidence"
    if args.arrival:
        check(args.arrival.resolve().parent == root.resolve(), "Use a sibling earned exit capture")
    root.mkdir(exist_ok=True, parents=True)
    prefix = "diagnostic-learn31-route-" if args.direct else "learn31-route-"
    folder = Path(tempfile.mkdtemp(prefix=prefix, dir=root))
    print("Evidence", folder, flush=True)
    pilot = Pilot(args.seat, onward=args.onward)
    result = dict(complete=False, route_complete=False, mode="direct" if args.direct else "earned")
    try:
        start, before = stage(args, folder)
        start.update(seat=args.seat, limit=args.limit, revision=REVISION, onward=args.onward,
                     host_sha256=host_hash(HOST))
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        await attempt(folder, start, pilot)
        check(host_hash(HOST) == start["host_sha256"] and
              (args.direct or route.hashes(args.arrival) == start["files"]), "Changed host or source")
        result.update(analyze(folder, start, before))
        check(result["route_complete"], "Incomplete Learn_31 traversal")
    except BaseException as exc:
        result.update(error=repr(exc), stop=pilot.stop, reached=pilot.reached, target=pilot.target[0],
                      jumps=pilot.jumps, reversals=pilot.reversals, last_xyz=pilot.previous)
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--direct", action="store_true", help="Fresh diagnostic, no earned credit")
    mode.add_argument("--arrival", type=Path, help="Audited qa.learn30_exit capture")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--seat", type=int, choices=(1, 2))
    cli.add_argument("--limit", type=int)
    cli.add_argument("--onward", action="store_true", help="Continue from #38 to the far lake shelf")
    args = cli.parse_args(argv)
    if args.audit and (args.seat or args.limit is not None or args.onward):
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
