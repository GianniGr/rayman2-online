"""GLob_10 final pirate. Only P2's current socket observation drives input."""
import math

from abilities.early_route import FIRE, JUMP
from qa.learn30_route import steer
from qa.projectile_heading import bearing, error, facing


# IPO 0x3a448, floor 0x76f28 under the sloping roof 0x76bb8.
# North of the guard, inside I6 (<3.75 XY) and the #46 gate (<20 XYZ).
RESET = (16814.75, -3403.83)
FLOOR = -18567.65625


def step(pilot, t, p, actor, keys, guard, grounded):
    if not actor or math.dist(actor[2], guard) > .2:
        return 0
    state, life, target = actor
    if state == 1:
        if life == 0 and pilot.guard_hp is not None:
            pilot.advance(t, p, "finish")
        return 0
    if state != 4 or not 0 <= life <= 15:
        return 0
    previous = pilot.guard_hp
    if previous is None and not life:
        return 0
    if previous is not None and life > previous:
        pilot.stop = "guard HP increased"
        return 0
    if previous != life:
        pilot.guard_history.append((t, life, p))
        pilot.guard_hp = life
        if previous is not None:
            pilot.hurt = t
            pilot.guard_hop = None
    if not life:  # I5 still owns its death action until actual retirement.
        return 0

    x, y, z = p
    if not (16812 < x < 16816.5 and -3405.6 < y < -3392 and -.8 < z-FLOOR < 3.7):
        pilot.stop = "outside guard lane"
        return 0
    # Keep the measured approach and first contact, including the recovery
    # from the opening beam. Neither a FIRE sample nor elapsed time is a hit.
    if pilot.hurt is None:
        return pilot.close(t, p, actor)
    age = t-pilot.hurt
    if age >= 360:
        pilot.stop = "guard HP stalled"
        return 0

    held, yaw = int(keys[1]), int(keys[5])
    if not 1 <= yaw <= 65536:
        return 0
    distance = math.dist(p[:2], target[:2])
    angle = error(facing(yaw), bearing(p, target))
    if pilot.revision >= 7:
        clip = int(keys[9]) >> 16
        # Pair 22: the first beam recovered under forward input (128 ->
        # 135 -> 12); the next stayed in 135 under neutral until death.
        # Walk out of recoil on this floor, never count it as jump-ready.
        if clip in (128, 135, 12):
            return steer(p, target) if abs(z-FLOOR) < .45 and distance >= 3.65 else 0

        # A roof glance added up to .35 XY range. Bank that margin while
        # #32 is hurt, then release well before the +66 jump. Limit the
        # correction to three sends; bias west off the rising east lip.
        if 21 <= age < 30 and grounded and distance >= 3.32 and angle <= 26:
            if x > target[0]+.2 and facing(yaw) > 255:
                return steer(p, (RESET[0], y-1))
            return steer(p, target)

        # If still wide, start closing on descent. Waiting for the landing
        # clip cost the entire I6 -> I2 -> beam interval in pair 22.
        if distance >= 3.65 and (grounded or (
                clip == 6 and pilot.guard_hop is not None and
                30 <= t-pilot.guard_hop <= 48 and z-FLOOR < 2.5)):
            return steer(p, target)

    # The roof moved P2 north and east in pair 18. Reacquire after a
    # deflection, or take a second line after two ineffective pulses.
    if distance < 2.4 or (156 <= age < 198 and math.dist(p[:2], RESET) > .45):
        return steer(p, RESET) if grounded else 0
    if distance >= 3.65 or angle > 26:
        return steer(p, target) if grounded else 0

    # Shared #31 I4 lasted 64 ticks. I6's 382/383/384 chain has 10/4/11
    # frames at 30 Hz. Here the ceiling cuts the jump peak from +39 to
    # +20 ticks: lift later to cover the middle clip around hurt +84..92.
    if 66 <= age < 81:
        if pilot.guard_hop is None and grounded and not held and age <= 69:
            pilot.guard_hop = t
        if pilot.guard_hop is not None:
            return JUMP
    # Pair 18's roof-limited hop descended to +1.66 by jump +34. Shoot
    # on descent/landing, with a release gap before each subsequent edge.
    if age >= 96 and (age-96) % 36 < 12 and z-FLOOR < 2.5 and not held & JUMP:
        return FIRE
    return 0
