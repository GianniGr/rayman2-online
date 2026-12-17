"""Vulca_20 slide controls for the two-peer Jano probe. Only --record launches.

python -B -m targeting.jano_probe --capture buildlogs/evidence/p04-jano-v6a97_2k
python -B -m targeting.jano_probe --record --frames 9000
"""
import json
import math
from unittest.mock import patch

from qa import combat_probe_jano as probe


UP, DOWN, LEFT, RIGHT, JUMP, FIRE = 1, 2, 4, 8, 16, 32
COMPASS = (UP, UP | LEFT, LEFT, DOWN | LEFT, DOWN, DOWN | RIGHT, RIGHT, UP | RIGHT)
opening_and_chase = probe.controls
attack_audit = probe.audit

CHUTE = (-320.997, 272.234, -507.623)  # actor 50, DS1_teleport
PAD = (-372.94, 334.34, -536.67)  # below WP 0x79361f0
# Counterclockwise top rim of the first island (Vulca_20.sna 0x674b0..0x67528).
ISLAND = ((-373.66, 345.64), (-383.15, 342.25), (-383.57, 333.05),
          (-376.89, 326.90), (-367.45, 330.28), (-366.67, 339.40))


# (Y, X) aiming lines in increasing Y, from the retail Vulca_20 slide.
# Southbound: pass east of the divider (-586.9,180.3) but leave room
# for the east wall at X -578. The ramp launches automatically near Y 100.
SOUTH = ((100, -583.5), (130, -585.5), (165, -583),
         (180, -582), (195, -577.6), (214, -569), (235, -555.5), (260, -540))
# Northbound: the floor continues around the left bend. Its east edge
# curves from (-270,169) to (-275,216), then pinches to (-307,249).
# Aim through DS1_fin_glisse_rm and down the narrow chute to actor 50.
NORTH = ((35, -339), (58, -319), (80, -303), (100, -293.2), (120, -287.3),
         (145, -284.4), (168, -286), (190, -290), (211, -296), (221, -300.4),
         (246, -309), (262, -318), (274, -321.8))


def lane_x(line, y):
    for (a, start), (b, end) in zip(line, line[1:]):
        if y <= b:
            return start + (end - start) * max(0, y - a) / (b - a)
    return line[-1][1]


def auto_ramps(pose, velocity, mask):
    """Steer while grounded; both early westbound launches are automatic."""
    x, y, z = pose
    dx, dy, dz = velocity
    if dx > -.32 or dz < -.35:
        return mask
    if -198 < x < -165 and 322 < y < 354 and -126 < z < -109:
        # k96hka43 P1 launched at 1481 and crossed X -244 at Y 349.9,
        # below the low edge (-248.1,352.4). P2 cleared at Y 358.
        # The unsteered heading flattens by another ~3 units of projected
        # Y from X -165 to takeoff. Leave room for that turn.
        drift = .10 * max(0, x + 196)
        landing, low, high = -244, 357.5 + drift, 365 + drift
    elif -269 < x < -251 and 350 < y < 380 and -149 < z < -143:
        # Short recovery strip between the ramps. k21nifvl P2 drifted
        # into the high wall at Y 380. The clean landings were Y 369..374.
        landing, low, high = -311, 366, 376.5
    else:
        return mask
    landing_y = y + dy * (landing - x) / dx
    if landing_y < low:
        return mask | RIGHT
    if landing_y > high:
        return mask | LEFT
    return mask


def lower_slide(tick, pose, velocity, mask, lead_turn=False):
    x, y, z = pose
    dx, dy, dz = velocity
    if -296 < z < -289 and -600 < x < -577 and 70 < y < 114 and dy < -.4 and lead_turn:
        # 7f3x8ll2: with P1 already turning east, P2's heading swung
        # during the automatic jump. From Y 100 to the wall at Y 67
        # dx grew from .068 to .15, adding ~2.25 X to a straight flight.
        # Leave that clearance on the runway, then use measured drift.
        if y > 100:
            wall_x = x + dx * (45 + (y - 100) / -dy) + 2.25
            if wall_x > -579:
                return mask | RIGHT
            if wall_x >= -581:
                return mask
        elif x + dx * (y - 67) / -dy > -578.5:
            return mask | RIGHT

    if -296 < z <= -250 and -606 < x < -525 and 100 < y < 256:
        # _nbq3nfh P2 spent 1552 ticks pinned on the divider after
        # restore. Pulse a fresh press only for measured near-zero motion.
        if (x < -586 and 171 < y < 185 and abs(dx) + abs(dy) + abs(dz) < .08
                and tick % 90 < 12):
            return UP | LEFT | JUMP
        # P2 carried nearly constant X speed from launch (2305) to
        # Y 40 (2380). Preserve that line. P1 drifted into the wall
        # at X -577.8 on both flights, losing most of its forward speed.
        if y < 125 and dy < -.25:
            landing_x = x + dx * (75 + (y - 100) / -dy)
            if landing_x > -576.5:
                return mask | RIGHT
            if landing_x < -581:
                return mask | LEFT
            return mask
        line, direction = SOUTH, -1
    elif -431 < z < -422 and -345 < x < -310 and 30 <= y <= 45:
        # The exposed edge (-314.72,43.27)..(-293.55,76.12) crosses
        # Y 54 at X -307.8. Both 7f3x8ll2 P1 slides left the floor here
        # (2959, 6213). By Y 45 only ~17 steering ticks remain. The
        # successful guest naturally bent inward by ~2 X in projection
        # between Y 30 and 45; trim only a flatter, outward approach.
        if dy > .25 and -.35 <= dz <= 0:
            crossing_x = x + dx * (54 - y) / dy
            if crossing_x > -307.8 + .15 * (45 - y):
                return mask | LEFT
        return mask
    elif -510 < z < -422 and -345 < x < -260 and 45 < y < 273:
        line, direction = NORTH, 1
    else:
        return mask

    # Left increases X going south and decreases it going north. Correct
    # the projected crossing, before steering authority is lost at the ramp.
    error = direction * (x + 24 * dx - lane_x(line, y + 24 * dy))
    if error > .65:
        return mask | LEFT
    if error < -.65:
        return mask | RIGHT
    return mask


def slide_mask(tick, pose, velocity, lead_turn=False):
    """Aim down the sloping runway before takeoff locks in the heading."""
    x, y, z = pose
    # k21nifvl jumped at X -395 and was still falling at the first lip.
    # Stay on the slide through the crystals, retaining the normal fire pulse.
    mask = UP | (FIRE if tick % 32 < 9 else 0)
    if z >= -170:
        return auto_ramps(pose, velocity, mask) if velocity is not None else mask
    if z <= -250:
        return lower_slide(tick, pose, velocity, mask, lead_turn) if velocity is not None else mask
    if x < -522 or not 275 < y < 380:
        return mask

    dx, dy, dz = velocity or (0, 0, 0)
    if x > -382:
        # The bank at X -360 can reverse lateral drift. wu1rn2sj P1
        # then needed 21 ticks of Left just to stop gaining Y. Waiting
        # until X -382 hit the wall at (-405.59,367.21) and halved
        # takeoff speed. Aim inside the floor seam (-404.71,365.99).
        if x <= -365 and dx < -.4 and -.35 <= dz <= 0:
            crossing_y = y + dy * (-405.59 - x) / dx
            if crossing_y > 364:
                return mask | LEFT
            # v6a97_2k P1 projected Y 347.8. Use the low entry vertex
            # (-396.34,351.15) as a clearance target at the seam. Start
            # recovering before X -382 so there's room to turn back south.
            if crossing_y < 351.15:
                return mask | RIGHT
        return mask

    # Project the two seats independently. In faa6_p02 P2 ran into the high
    # side near (-452,348); P1 crossed from (-447,346) heading southwest.
    # Facing west, Left reduces Y. Allow for inertia before reversing steering.
    ahead_x, ahead_y = x + 24 * dx, y + 24 * dy
    if x > -470:
        center = min(363, 349 + .74 * (ahead_x + 440))
        # A low recovery can flatten out *below* that center. Continuing
        # Right until X -420 put P1 against the high side at (-451.69,
        # 347.55) on tick 1910. The late turn shed only ~4 Y by X -452;
        # start Left earlier if that would still put us against the wall.
        if (-425 < x <= -410 and 351 < y < 355 and dx < -.5 and -.35 <= dz <= 0
                and y + dy * (-452 - x) / dx > 351.75):
            return mask | LEFT
        # The lip runs from roughly (-437,340) to (-449,351), X+Y ~ -98.
        # Request jump about six units upstream, allowing for input latency.
        jump = -110 < x + y <= -89 and -204 < z < -196
    else:
        # The short landing bends toward (-535,261). At X -498 the
        # low-Y rider can already be airborne. Use the oblique second lip
        # (-484,302) .. (-502,312), and release between the two jumps.
        center = 309 + 1.15 * (ahead_x + 492)
        # Stop at the edge: 676apijy briefly stalled just beyond it at
        # (-501.6,310.2), which would otherwise request a second press.
        jump = 58 < x + 1.8 * y <= 71 and -229 < z < -221

    # A fall also passes through the launch heights. The recorded slope
    # drops .11-.26/tick; don't consume the next press while falling onto it.
    if jump and dz >= -.35:
        mask = UP | JUMP
    if ahead_y > center + 1.25:
        mask |= LEFT
    elif ahead_y < center - 1.25:
        mask |= RIGHT
    return mask


def controls(tick, row, previous=None, elapsed=0):
    masks = list(opening_and_chase(tick, row))
    if tick < 90:
        return masks
    for i, seat in enumerate(("p1", "p2")):
        x, y, z = row[seat]
        if row["hp"][i] <= 0:
            masks[i] = 0
        elif -510 < z < -109:
            velocity = None
            if previous and 0 < elapsed <= 8 and previous["hp"][i] > 0:
                px, py, pz = previous[seat]
                velocity = (x - px) / elapsed, (y - py) / elapsed, (z - pz) / elapsed
            # P2's observed heading swung when P1 was already turning.
            # On the clear retry P1 was still southbound at P2's launch.
            lead_turn = (i == 1 and row["hp"][0] > 0 and
                         -390 < row["p1"][2] < -308 and row["p1"][1] < 30)
            masks[i] = slide_mask(tick, row[seat], velocity, lead_turn)
            # Actor 50 tests the linked hero within 7 units, not P2.
            # Once P2 settles against the closed end, wait for P1 instead
            # of driving and firing into the wall for the rest of the run.
            if (i == 1 and velocity is not None and math.hypot(*velocity) < .05
                    and math.dist(row[seat], CHUTE) < 2):
                masks[i] = 0
    return masks


class SlideDriver:
    """Keep local timing per launch even though relay ticks survive a wipe."""

    def __init__(self):
        self.base = self.tick = 0
        self.row = None
        self.masks = (0, 0)
        self.origin = self.course = None

    def island(self, row):
        # Actor 50's destination WP 0x79361f0 is 12 units above the
        # small island. Only walk if both actually landed there. The
        # ordinary Y limits otherwise leave both idle, tied for nearest.
        if not (row.get("boss") and min(row["hp"]) > 0 and
                all(on_island(row[k]) and math.dist(row[k], PAD) < 4
                    for k in ("p1", "p2"))):
            self.origin = self.course = None
            return
        boss = tuple(map(float, row["boss"].split(",")[6:9]))
        guest = row["p2"]
        if (math.dist(guest, boss) + 1.5 <= math.dist(row["p1"], boss)
                or math.dist(guest, PAD) >= 3):
            return
        # Learn the post-cinematic camera from a short forward step.
        # Keep the resulting direction fixed while the hero turns.
        if self.origin is None:
            self.origin = guest[:2]
        if self.course is None and math.dist(guest[:2], self.origin) >= .5:
            heading = math.atan2(guest[1] - self.origin[1], guest[0] - self.origin[0])
            toward = math.atan2(boss[1] - guest[1], boss[0] - guest[0])
            self.course = COMPASS[round((toward - heading) / (math.pi / 4)) % 8]
        self.masks[1] = self.course or UP

    def __call__(self, tick, row):
        if not row:
            return 0, 0
        if tick == self.tick:
            return self.masks
        # The relay can skip the zero-HP sample. Check both actual spawns,
        # not an individual death or a fixed number of frames per attempt.
        if (self.row and self.row["p1"][2] < -40 and
                all(-73 < row[k][0] < -67 and 130 < row[k][1] < 138
                    and -31 < row[k][2] < -25 for k in ("p1", "p2"))):
            self.base = tick - 1
        self.masks = controls(tick - self.base, row, self.row, tick - self.tick)
        self.island(row)
        self.tick, self.row = tick, row
        return self.masks


def on_island(pose):
    x, y, z = pose
    return abs(z - PAD[2]) < .4 and all(
        (x2 - x1) * (y - y1) >= (y2 - y1) * (x - x1)
        for (x1, y1), (x2, y2) in zip(ISLAND, ISLAND[1:] + ISLAND[:1]))


def chute_setters(folder, shared):
    """Actor 50 can position more than one object. Report calls, not recipients."""
    ticks = set()
    for trace in folder.glob("*.trace"):
        offset = trace.with_suffix(".offset")
        base = int(offset.read_text()) if offset.exists() else 0
        with trace.with_suffix(".trace.ai").open() as stream:
            for line in stream:
                if "eProc_FixePositionPerso" not in line:
                    continue
                level, tick, actor, _, node, value = line.split()
                if (level, actor, node, value) == (probe.LEVEL, "50", "eProc_FixePositionPerso", "-1"):
                    relay = base + int(tick)
                    if str(relay) in shared:
                        ticks.add(relay)
    return sorted(ticks)


def audit(folder):
    """Report the chute and floor separately, using only host-verified shared ticks."""
    result = attack_audit(folder)
    left, right = json.loads((folder / "peers.json").read_text())
    shared = left.keys() & right.keys()
    starts = {int(path.read_text()) + 1 for path in folder.glob("*.offset")}
    chute, island = [None, None], [None, None]
    paired_chute = paired = None
    jumps = [0, 0]
    for key in sorted(shared, key=int):
        tick, row = int(key), left[key]
        prior = str(tick - 1)
        last = left.get(prior) if prior in right and tick not in starts else None
        # A gap could hide a wipe or unobserved inputs. Require one
        # continuous approach, including both native jump presses per seat.
        if not last or min(row["hp"]) <= 0:
            jumps = [0, 0]
        nearby = landed = 0
        for i, seat in enumerate(("p1", "p2")):
            pose, mask = row[seat], row["keys"][i]
            x, y, z = pose
            probe.require(0 <= mask <= (UP | DOWN | LEFT | RIGHT | JUMP | FIRE),
                          f"Unexpected input on {seat} at {tick}")
            if row["hp"][i] <= 0:
                continue
            # DS1_teleport checks the linked hero's bounding center.
            # Proximity of reported positions alone cannot prove transfer.
            if math.dist(pose, CHUTE) < 7:
                nearby += 1
                if chute[i] is None:
                    chute[i] = tick
            if (last and min(row["hp"]) > 0 and mask & JUMP and mask & UP and
                    not last["keys"][i] & JUMP):
                if -455 < x < -430 and 335 < y < 355 and -204 < z < -196:
                    jumps[i] = 1
                elif jumps[i] == 1 and -504 < x < -482 and 301 < y < 320 and -229 < z < -221:
                    jumps[i] = 2
            # The teleport waypoint is overhead. A single sample at
            # floor height could also be a falling rider crossing it.
            if (last and last["hp"][i] > 0 and on_island(pose) and
                    on_island(last[seat]) and abs(z - last[seat][2]) < .05):
                landed += 1
                if island[i] is None:
                    island[i] = tick
        if paired_chute is None and nearby == 2:
            paired_chute = tick
        if paired is None and landed == 2 and jumps == [2, 2]:
            paired = tick
    result.update(chute_ticks=chute, paired_chute_tick=paired_chute,
                  chute_setter_ticks=chute_setters(folder, shared),
                  island_ticks=island, paired_arena_tick=paired)
    return result


def watch_chute(trace):
    """Include the linked-hero test and position setters in each native visit."""
    def watched(env, *args):
        ids = env["OSO_AI_WATCH"].split(",")
        if "50" not in ids:
            env["OSO_AI_WATCH"] = ",".join(ids + ["50"])
        return trace(env, *args)
    return watched


def main():
    # Keep the original host, peer collection, visit offsets and attack audit.
    result = {}

    def report(folder):
        result.update(audit(folder))
        return result

    with patch.object(probe, "controls", SlideDriver()), patch.object(probe, "audit", report), \
            patch.object(probe.host, "engine_trace", watch_chute(probe.host.engine_trace)):
        probe.main()
    if result["paired_arena_tick"] is None:
        raise SystemExit("Missing shared first-island landing after both slide jumps")


if __name__ == "__main__":
    main()
