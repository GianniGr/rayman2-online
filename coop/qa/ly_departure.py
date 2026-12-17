"""P2's post-Ly controls for qa.ly_handoff. No game or profile startup here.

The pilot uses only paired socket observations. A requested input, animation
or range crossing isn't a receipt; verify_departure reads the stopped visit.
"""
import asyncio
import math

from abilities.early_route import DOWN, FIRE, JUMP, LEFT, RIGHT, UP
from qa.controls_live import IDLE, check, decode
from qa.grapple_live import BIT, WORD, verify_release
from qa.grapple_resupply import PanelTracker
from qa.learn30_route import steer
from qa.projectile_heading import MODEL, bearing, error, facing, records


SOURCE, TARGET = "Bast_22", "Learn_60"
LIMIT = 4800
PORTAL = (152.50, -262.47, -25.23)
ANCHOR = (152.335, -149.523, -25.5884)  # after #43's 7 -> 4, not its SNA spawn
GROUND = (0, 1, 2, 3, 70, 215)
# At the machine, an idle P2 can run a long fidget cycle during Ly's
# dialogue. Allow those poses only at the verified release, never to
# establish support at a landing, ledge, or shot.
RELEASE_POSES = GROUND + (219, 221, 227, 229, 230)
SWING = (65, 66)
CLIMB = range(30, 35)
WALL_ENTRY = range(35, 44)  # steer through blends and airborne entry, never credit them

# CompassGuest's timed camera: UP points south. Stay west of replacement
# barrel #21, east of the flame, then reverse the lower corridor. The
# southwest corner at the east lip is missing: take off *before* x=159.
RETURN = (
    ("walkway", 181.9, -32, -48.6), ("lane", 182, -55, -48.3),
    ("outlet", 181.4, -68, -47.9), ("bend", 183.5, -85.8, -47.2),
    ("west", 181.5, -89.1, -47.1), ("tunnel", 168.2, -92.2, -47),
    # Clear the slanted supports (0x4771c) on their south side. Aiming
    # straight at the elbow rounds to due west until after the first post.
    ("bypass", 165.5, -94.6, -47), ("elbow", 155.3, -95.25, -47),
    ("south", 154.4, -105.8, -47),
    ("apron", 154.6, -113.9, -47.1), ("runup", 158.3, -115.8, -47.4),
)
SHELF = (155.6, -118.5, -27.94)
BRIDGE = (("center", 152.2, -122, -27.9), ("ramp", 152.2, -131.6, -27.9),
          ("jump", 152.3, -136.9, -29.1))
BANK = (152.2, -162.1, -29.1)
EXIT = (("neck", 152.2, -171, -28), ("hall", 152.5, -186, -26.3),
        ("mouth", 152.55, -192.8, -26.3), ("shaft", 152.55, -195.55, -26.3))


def lum(world):
    if len(world) < 4 or world[3] != "0" or int(world[2]) != len(world)-4:
        return None
    actors = [a.split(",") for a in world[4:] if a.startswith("43,")]
    if len(actors) == 1:
        a = actors[0]
        if len(a) in (9, 10) and a[1:3] == ["Lums", "BNT_grappinable"] and int(a[3]) & 5 == 4:
            point = tuple(map(float, a[6:9]))
            if math.dist(point, ANCHOR) < .1:
                return point


class Pilot:
    """One bounded attempt. Tick numbers refer to the feedback, not dispatch."""
    def __init__(self, grant):
        self.grant = grant
        self.phase = "start"
        self.since = self.last = self.previous = self.stop = None
        self.reached = {}
        self.jumps = {}
        self.takeoff = self.fire = self.fired = self.attached = self.release = None
        self.low = math.inf
        self.high = -math.inf
        self.closest = math.inf
        self.shaft_clips = set()
        self.wall_gap = False
        self.wall_high = self.wall_gain = self.wall_probe = None
        self.west = RIGHT
        self.shelf_still = 0

    def change(self, t, phase):
        self.reached[self.phase] = self.since = t
        self.phase = phase

    def halt(self, reason):
        self.stop = reason
        return 0

    def jump(self, t, held, direction, *, hover=False):
        leap = self.jumps.setdefault(self.phase, {"request": t})
        if held & JUMP:
            leap.setdefault("applied", t)
        if "applied" not in leap:
            if t-leap["request"] >= 12:
                return self.halt("jump_not_applied")
            return direction | JUMP
        age = t-leap["applied"]
        if age >= 15 and not held & JUMP:
            leap.setdefault("up", t)
        if age < 15 or hover and "up" in leap and 38 <= age < 95:
            return direction | JUMP
        return direction

    def hook(self, frame, clip, target):
        t, pos, held = frame.tick, frame.xyz[1], frame.held[1]
        if target is None:
            return self.halt("missing_relocated_43")
        if self.takeoff is None:
            self.takeoff = pos[2]
        if self.fire and held & FIRE:
            self.fired = self.fired or t
        if self.fire and not self.fired and t-self.fire >= 12:
            return self.halt("fire_not_applied")
        if self.fired and clip in SWING:
            self.attached = self.attached or t
        if self.attached:
            self.low = min(self.low, pos[2])
            if t-self.attached > 110 or clip not in (*SWING, 0):
                return self.halt("lost_swing")
            # Jump on the outgoing half, while still in a tether clip.
            if (clip in SWING and t-self.attached >= 36 and pos[1] < target[1]-2
                    and pos[2] >= max(target[2]+.3, self.low+5) and not held & JUMP):
                self.release = t
                self.change(t, "bank")
                return self.jump(t, held, steer(pos, BANK))
            return steer(pos, BANK)
        direction = steer(pos, target)
        mask = self.jump(t, held, direction)
        leap = self.jumps["hook"]
        if "applied" not in leap:
            return mask
        age = t-leap["applied"]
        if (not self.fire and "up" in leap and not held & (JUMP | FIRE)
                and 21 <= age <= 33 and pos[2] > self.takeoff+.5
                and clip not in GROUND):
            yaw, aim = frame.yaw[1], bearing(pos, target)
            pitch = math.degrees(math.atan2(target[2]-pos[2], math.dist(pos[:2], target[:2])))
            if yaw and aim is not None and error(facing(yaw), aim) < 28 and abs(pitch) < 32:
                self.fire = t
        if not self.fire and age > 33:
            return self.halt("outside_shot_cone")
        if age > 78 or pos[2] < -34:
            return self.halt("no_43_swing")
        return mask | (FIRE if self.fire and t-self.fire < 11 else 0)

    def step(self, t, parts):
        if self.stop:
            return 0
        frame = decode(t, parts)
        if (not frame or len(parts["KEYS"]) < 12 or parts.get("SCENE") != ["0"] or parts.get("EGATE") != ["0"]
                or not parts.get("WORLD") or len(parts.get("CELLS", ())) != 45
                or not int(parts["CELLS"][WORD]) & (1 << BIT)
                or any(frame.held[i] for i in (0, 2, 3))):
            return self.halt("interrupted_or_locked")
        pos = frame.xyz[1]
        if (not all(map(math.isfinite, pos)) or self.last is not None and
                (not 0 < t-self.last <= 8 or math.dist(pos, self.previous) > 2*(t-self.last))):
            return self.halt("discontinuity")
        clip = int(parts["KEYS"][9]) >> 16
        target = lum(parts["WORLD"])
        if self.phase == "start":
            panels = PanelTracker()
            panels.update(t, parts["WORLD"])
            active, barrel = panels.at(t)
            x, y, z = pos
            if (not self.grant or t < self.grant+180 or active != () or not barrel
                    or barrel[9] != "128" or not target or frame.held != IDLE or clip not in RELEASE_POSES
                    or not (178 < x < 187 and -17 < y < -9 and -49.8 < z < -47)
                    or math.dist(frame.xyz[0], (154, -123.47, -47.55)) > 2):
                return self.halt("wrong_release_pose")
            self.change(t, "walkway")
        self.closest = min(self.closest, math.dist(pos, PORTAL))
        mask = self.navigate(frame, clip, target)
        self.last, self.previous = t, pos
        return mask

    def wall(self, frame, clip):
        t, (x, y, z), held = frame.tick, frame.xyz[1], frame.held[1]
        leap = self.jumps.get("grab", {})
        if "contact" not in leap:
            if t-self.since > 95:
                return self.halt("missed_wall")
            if clip not in CLIMB and clip not in WALL_ENTRY:
                # Cross the water eastward, then turn north into material 0x40.
                return self.jump(t, held, LEFT if x < 161.2 else DOWN | LEFT if x < 162.1 else DOWN)
            if "up" not in leap or held & JUMP or z >= -39:
                return self.halt("wrong_wall")
            leap["contact"] = t
            self.wall_high, self.wall_gain = z, t

        # Mesh 0x4c690:24 leans south up to the seam at Z ~ -29. The
        # attached body is about one unit south of the material, including
        # s8xp0d09's first full clip at (163.84, -114.47, -48.03).
        wall_y = -115.95 + .08*max(0, -29-z)
        if not (160.45 < x < 166.15 and abs(y-wall_y) < .6 and -49.3 < z < -27.5):
            return self.halt("wrong_wall")
        if clip == 43 and self.phase == "climb":
            return self.halt("lost_wall")
        if clip not in CLIMB and clip not in WALL_ENTRY and (clip or self.wall_gap):
            return self.halt("lost_wall")
        self.wall_gap = clip == 0
        if self.phase == "grab":
            # DOWN drives *down* on plane 2. Reverse at 43, not after
            # 42/38/40 and the empty frame. Allow time for 39 -> 31.
            if t-leap["contact"] > 45:
                return self.halt("missed_wall")
            if clip in CLIMB:
                self.change(t, "climb")
            return UP

        if z > self.wall_high+.25:
            self.wall_high, self.wall_gain = z, t
        if z < self.wall_high-2 or t-self.wall_gain > 60:
            return self.halt("stalled_climb")
        # The shelf ends at X=157.74. Shorten the gap *on* the wall,
        # then lift straight before springing beneath the low roof.
        # Plane 2 uses the camera, not the timed compass, for lateral sign.
        if z >= -36 and x > 161.95:
            if held == (UP | self.west):
                if self.wall_probe is None:
                    self.wall_probe = x
                elif x > self.wall_probe+.15:
                    if self.west == LEFT:
                        return self.halt("wrong_wall_direction")
                    self.west = LEFT
                    self.wall_probe = None
                    leap["reverse"] = t
            return UP | self.west
        # A wall spring rises about five units; the roof is near -22.
        if z >= -30.15 and clip == 31 and held == UP and x <= 161.95:
            self.change(t, "shelf")
            return self.jump(t, held, UP | RIGHT)
        return UP

    def navigate(self, frame, clip, target):
        t, pos, held = frame.tick, frame.xyz[1], frame.held[1]
        x, y, z = pos
        age = t-self.since
        ground = clip in GROUND and (not self.previous or abs(z-self.previous[2]) < .1*(t-self.last))
        if age > (650 if self.phase in ("climb", "chimney") else 360):
            return self.halt("blocked_"+self.phase)
        if z < -49.9 or "shelf" in self.reached and z < -37:
            return self.halt("fell_"+self.phase)
        for path, after in ((RETURN, "grab"), (BRIDGE, "hook"), (EXIT, "chimney")):
            for i, (name, tx, ty, tz) in enumerate(path):
                if self.phase != name:
                    continue
                # Aim down the center before entering the narrow final slot.
                tolerance = {"shaft": .55, "mouth": .65, "jump": .75, "runup": .9}.get(name, 1.15)
                if math.hypot(tx-x, ty-y) > tolerance:
                    return steer(pos, (tx, ty))
                if not ground or abs(z-tz) > 1.35:
                    return self.halt("unsupported_"+name)
                if i+1 < len(path):
                    self.change(t, path[i+1][0])
                    return steer(pos, path[i+1][1:])
                self.change(t, after)
                age = 0
        if self.phase in ("grab", "climb"):
            return self.wall(frame, clip)
        if self.phase in ("shelf", "bank"):
            bank = self.phase == "bank"
            goal = BANK if bank else SHELF
            distance = math.dist(pos[:2], goal[:2])
            leap = self.jumps[self.phase]
            landing = False
            if not bank:
                if "applied" in leap and clip in (4, 6, 7, 8, 21, 22, 23, 80, 81, 82) and z > goal[2]:
                    leap.setdefault("clear", t)
                # o4epoiu0: the glide ends in 123, then idle 0. Require
                # repeated settled samples on the upper floor for 123;
                # neither a glide through its height nor a blank can land.
                landing = (clip == 123 and "up" in leap and "clear" in leap
                           and distance < 1.8 and abs(z-goal[2]) < .05)
                settled = landing and not held and self.previous and math.dist(pos, self.previous) < .01
                self.shelf_still = self.shelf_still+1 if settled else 0
                ground = (self.shelf_still >= 3 if landing else
                          ground and clip != 0 and "clear" in leap and abs(z-goal[2]) < .3)
            if (ground and "up" in leap and age >= 28 and distance < 1.8
                    and abs(z-goal[2]) < 1.1):
                first = (EXIT if bank else BRIDGE)[0]
                self.change(t, first[0])
                return steer(pos, first[1:])
            if age > 165 or z < goal[2]-3:
                return self.halt("missed_"+self.phase)
            if landing:
                return 0
            direction = steer(pos, goal) if distance > .8 else 0
            if not bank and x > 160.5 and y > -116.6:
                direction = UP | RIGHT  # break away from the net before steering west
            return self.jump(t, held, direction, hover=not ground and distance > 2.5)
        if self.phase == "hook":
            return self.hook(frame, clip, target)
        if self.phase == "chimney":
            self.high = max(self.high, z)
            self.shaft_clips.add(clip)
            if z >= -9.45:
                self.change(t, "upper")
                return UP
            if math.hypot(x-152.55, y+195.53) > 2:
                return self.halt("left_33")
            if age >= 155 and self.high < -21:
                return self.halt("no_33_wall_jump")
            # Learn_10's narrow shaft: new presses with neutral lateral
            # input. An ordinary jump peaks below the first yellow Lum.
            period = 21 if age < 300 else 27
            return JUMP if age % period < 6 else 0
        if self.phase == "upper":
            if z < -13:
                return self.halt("lost_upper_lip")
            if math.dist(pos, PORTAL) < 50:
                self.change(t, "ride")
                return 0
            return steer(pos, (152.5, -218))
        raise RuntimeError("Unknown departure phase")

    def summary(self):
        return dict(phase=self.phase, stopped=self.stop, last=self.last, xyz=self.previous,
                    reached=self.reached, jumps=self.jumps, fire=self.fire, fired=self.fired, attached=self.attached,
                    release=self.release, shaft_clips=sorted(self.shaft_clips),
                    shaft_high=self.high if math.isfinite(self.high) else None,
                    nearest_34=self.closest if math.isfinite(self.closest) else None)


async def drive(party, report, rest):
    """Switch only P2 to the graphical guest's timed compass, after dialogue."""
    clients = [peer.client for peer in party.peers]
    check(len(party.tasks) == 5 and [c.slot for c in clients] == [1, 2, 3, 4]
          and all(c.level == SOURCE and not c.scene and c.grant == clients[1].grant for c in clients)
          and 0 < report["panel_wait"]["tick"] < clients[1].grant and party.inputs == IDLE,
          "Expected four released peers after the grant")
    driver = clients[1]
    pilot = Pilot(driver.grant)
    # Peer.receive rejects a new LEVEL. Keep the existing sender and socket
    # validators, and start decoding on the first *complete* new P2 frame.
    for task in party.tasks[1:]:
        task.cancel()
    await asyncio.gather(*party.tasks[1:], return_exceptions=True)
    latest = None

    async def watch(client):
        nonlocal latest
        parts, stamp = {}, None
        while True:
            line = await client.receive()
            if client is not driver or client.level != SOURCE:
                continue
            kind, tick, *values = line.split()
            if tick != stamp:
                stamp, parts = tick, {}
            parts[kind] = values
            if kind == "WORLD" and client.heading_ack and "EGATE" in parts:
                latest = int(tick), parts

    party.tasks[1:] = [asyncio.create_task(watch(c)) for c in clients]
    driver.writer.write(b"GATES\n")
    driver.fix_axis()
    await driver.writer.drain()
    start = cursor = max(party.ticks())
    inputs = report["exit_inputs"] = []

    def crossing():
        return any(c.level != SOURCE for c in clients)

    try:
        while cursor-start < LIMIT and not pilot.stop and pilot.phase != "ride":
            await party.wait(lambda: crossing() or latest and latest[0] > cursor, "P2 feedback stalled", 6)
            if crossing():
                break
            cursor, parts = latest
            mask = pilot.step(cursor, parts)
            if party.inputs[1] != mask:
                party.inputs = (0, mask, 0, 0)
                await driver.send_extended(mask)
                inputs.append((cursor, pilot.phase, mask, pilot.previous))
        if cursor-start >= LIMIT:
            pilot.halt("departure_limit")
    finally:
        party.inputs = IDLE
        report["exit_p2"] = pilot.summary()
        await driver.send_extended(0)
    if pilot.phase == "ride":
        await party.wait(lambda: crossing() or min(party.ticks()) >= cursor+900, "Ride stalled", 65)
    if crossing():
        await party.wait(lambda: all(c.level == TARGET and c.last.get(b"WORLD", 0) >= c.level_tick+rest
                                     for c in clients), "Learn_60 arrival stalled", 35)
        report["exit_p2"]["arrival"] = [c.level_tick for c in clients]
    elif pilot.phase == "ride":
        report["exit_p2"]["stopped"] = "no_34_transfer"


def verify_arc(keys, positions, anchor, hit, end):
    """Require the clone's own tether clips, crossing and fresh release."""
    check(36 <= end-hit <= 140, "Missing bounded P2 tether")
    arc = range(hit+2, end-1)
    clips = [keys[t][9] >> 16 for t in arc]
    check(set(clips)-{0} == set(SWING) and clips.count(0) <= len(clips)//10
          and all(a or b for a, b in zip(clips, clips[1:])), "Missing P2 swing clips")
    start, finish = positions[hit], positions[end]
    low = min(positions[t][2] for t in arc)
    check(finish[2]-low >= 5 and math.dist(start[:2], finish[:2]) > 8
          and sum((start[i]-anchor[i])*(finish[i]-anchor[i]) for i in (0, 1)) < 0
          and max(math.dist(positions[t], positions[t-1]) for t in range(hit+1, end+11)) < 2,
          "Missing P2 crossing under the Lum")
    verify_release(end, 2, (), lambda t: keys[t][1], lambda t: keys[t][9] >> 16,
                   lambda t: positions[t][2])


def verify_departure(trace, edges, calls, keys, grant, trigger, spawn, finish):
    """Supplement ly_handoff's rescue, transfer, four-peer and selector checks.

    Only the original diagnostic P2 (owner 2) is admitted. No route.json
    observation is needed to associate a projectile or a #34 contact.
    """
    check([r for r in calls if r[3] == "PORTAL_RANGE_SEAT"] ==
          [(trigger, 34, 1, "PORTAL_RANGE_SEAT", 2)], "Missing native P2 #34 selection")
    follow = [t for t, uid, r, name, _ in calls if (uid, r, name) ==
              (34, 1, "eProc_SetPersoAbsolutePosition")]
    owned = {t for t, uid, r, name, v in calls if (uid, r, name, v) == (34, 1, "eCond_Alw_IsMine", 1)}
    check(len(follow) >= 3 and spawn < follow[0] and follow[-1] == finish and set(follow) <= owned
          and any(spawn <= e[0] <= finish and e[1] > 65536 and e[2:] == (0, 15, 0, 3, 9)
                  for e in edges), "Missing owned #34 ride")
    run = trace.parent
    ticks = range(grant+1, trigger+1)
    shots = [r for r in records(run, "shot.log") if r[:2] == ["SHOT", SOURCE] and int(r[2]) in ticks]
    shot, = [r for r in shots if r[3] == "ALLOC" and tuple(r[10:]) == MODEL]
    launch, uid = int(shot[2]), 65537+int(shot[4])
    check(shot[6:10] == ["0", "2", "2", "1"] and int(shot[5]) > 0, "Not a direct P2 shot")
    lifetime = [r for r in shots if r[4] == shot[4] and int(r[2]) >= launch]
    check(len(lifetime) >= 2 and lifetime[0] == shot and lifetime[1][3] == "RELEASE"
          and lifetime[1][4:10] == shot[4:10], "Unbound P2 release")
    end = int(lifetime[1][2])
    hit, = [e[0] for e in edges if launch < e[0] < end and e[1] == uid and e[4:] == (0, 2, 4)]
    ack, = [t for t, actor, r, name, v in calls if (actor, r, name, v) == (43, 2, "eCond_HitByCollider", 1)]
    check(hit <= ack < hit+10 and (ack, 43, 9, 33, 1, 1, 2) in edges
          and any(e[0:2] == (launch, uid) and e[4:] == (0, 1, 2) for e in edges)
          and any(e[0:2] == (hit, uid) and e[4:] == (0, 4, 3) for e in edges)
          and not any(e[1] == 1 and e[6] == 8 and abs(e[0]-hit) <= 2 for e in edges)
          and any(e[1:] == (43, 9, 33, 1, 2, 1) and end-2 <= e[0] <= end+10 for e in edges),
          "Missing #43 native attachment or reset")
    contacts = [(int(r[2]), *r[6:]) for r in records(run, trace.with_suffix(".impact.log").name)
                if r[:2] == ["IMPACT", SOURCE] and r[3:6] == ["43", "9", "33"]
                and r[6] in ("GWRITE", "GREAD")]
    check(contacts == [(hit, "GWRITE", "10", "2", "1"), (ack, "GREAD", "10", "2", "1")],
          "Wrong #43 collider owner")

    pos, others, anchors = {}, {}, {}
    for kind, stamp, *f in records(run, "*.world.log"):
        t = int(stamp)
        if t not in ticks:
            continue
        if kind == "STATE":
            check(f[3] == "1" and t not in pos, "Absent or duplicate P2 pose")
            pos[t] = tuple(map(float, f[4:7]))
            if t in (trigger-1, trigger):
                others.setdefault(t, []).append(tuple(map(float, f[:3])))
        elif kind == "EXTRA" and t in (trigger-1, trigger):
            check(f[0] == "12", "Missing exit party")
            others.setdefault(t, []).extend(tuple(map(float, p)) for p in (f[1:4], f[6:9]))
        elif kind == "WORLD" and t in (launch, hit, ack):
            anchors[t] = lum(f)
    check(pos.keys() == set(ticks) and all(anchors.get(t) for t in (launch, hit, ack))
          and pos[hit][1] > ANCHOR[1] > pos[end][1] and end+10 < trigger
          and all(math.dist(pos[t], pos[t-1]) < 2 for t in range(grant+2, trigger))
          and any(keys[t][1] & 15 for t in range(end+10, trigger))
          and all(not any(keys[t][i] for i in (0, 2, 3)) for t in ticks)
          and all(len(others[t]) == 3 and all(math.dist(p, PORTAL) >= 50 for p in others[t])
                  for t in (trigger-1, trigger))
          and any(math.dist(pos[t], PORTAL) < 50 for t in (trigger-1, trigger)),
          "Missing solo P2 approach or relocated #43")
    fire, = [t for t in ticks if keys[t][1] & FIRE and not keys[t-1][1] & FIRE]
    jump = max(t for t in ticks if t < fire and keys[t][1] & JUMP and not keys[t-1][1] & JUMP)
    check(grant+180 < jump < fire <= launch <= fire+14 and pos[launch][2] > pos[jump-1][2]+.5,
          "Missing airborne fire after Ly")
    controls = {}
    for r in records(run, trace.with_suffix(".movement.log").name):
        if r[0] == "MOVE1" and r[2] == "2" and jump <= int(r[1]) <= end+1:
            t = int(r[1])
            check(t not in controls and r[3:5] == ["2", SOURCE] and int(r[5]) == int(r[7]) == keys[t][1],
                  "Changed P2 input or lease")
            controls[t] = int(r[9])
    check(len(controls) == end+2-jump and controls[jump] == 1
          and all(controls[t] == 0 for t in range(fire, launch+1)), "Unconfirmed airborne P2 control")
    verify_arc(keys, pos, anchors[hit], hit, end)
    return dict(seat=2, jump=jump, fire=fire, launch=launch, slot=int(shot[4]), serial=int(shot[5]),
                attached=hit, release=end, trigger=trigger)
