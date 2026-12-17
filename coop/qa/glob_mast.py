"""GLob_10, P2 socket controls between the flower landing and the fire."""
import math

from abilities.early_route import FIRE, JUMP
from qa.learn30_route import steer
from qa.projectile_heading import bearing, error, facing


# #25's ZDE is offset by (2,0,2.4) in the *rotated* mast basis. Aim
# northwest from the high part of the bank; never shoot at #24's foot.
MAST = (16762.818, -3411.341, -18567.467)
TARGET = (16764.114, -3412.865, -18565.067)
PAD = (16772.3, -3421.0)


def mast_present(frame):
    """WORLD has actor identity, flags and translation, but not mast tilt."""
    records = [item.split(",") for item in frame.get("WORLD", ())[4:] if item.startswith("25,")]
    if len(records) != 1:
        return False
    r = records[0]
    return (len(r) >= 9 and r[1:3] == ["mas", "OLD_mas_broken"] and int(r[3]) & 0x85 == 4
            and math.dist(tuple(map(float, r[6:9])), MAST) < .15)


def mast_step(pilot, t, p, npc, frame, grounded):
    """Hold leg 16 until the escort actually crosses the closed 19→20 link."""
    if not npc or npc[0] != 4:
        return 0
    x, y, z = npc[2]
    if 16737.5 < x < 16777 and -3424 < y < -3382.5 and -18584 < z < -18560:
        pilot.mast_clear = t
        pilot.progress = t
        return 0
    # Pair ten stopped at WP18; a slower rider can also leave #35 at
    # WP19, still on the closed side. The leg timeout bounds the wait.
    if not (16727 < x < 16736.6 and -3383.5 < y < -3372 and -18585 < z < -18577
            and mast_present(frame)):
        return 0
    keys = frame["KEYS"]
    held, yaw = int(keys[1]), int(keys[5])
    if not 1 <= yaw <= 65536 or not 16767 < p[0] < 16777 or not -3424 < p[1] < -3415:
        return 0
    distance = math.dist(p[:2], TARGET[:2])
    angle = error(facing(yaw), bearing(p, TARGET))
    trials = pilot.mast_shots
    if trials:
        trial = trials[-1]
        age = t - trial["jump"]
        rise = p[2] - trial["start"][2]
        trial["rise"] = max(trial["rise"], rise)
        if age <= 18 and held & JUMP and not grounded and rise > .1:
            trial.setdefault("lift", t)
        if age < 15:
            return JUMP
        if "lift" in trial and not held & JUMP:
            trial.setdefault("release", t)
        # Pair 10's airborne shot allocated six ticks after FIRE.
        # Try the measured release beat first, then nearer the apex.
        if ("release" in trial and (18, 24, 21)[len(trials)-1] <= age <= 30
                and rise > 2.4 and not grounded and not held & (FIRE | JUMP) and angle <= 14):
            trial.setdefault("fire", t)
        if ("fire" in trial and t - trial.get("pulse", trial["fire"]) <= 3 and t - trial["fire"] < 12
                and not grounded and not held & JUMP and angle <= 14):
            trial["pulse"] = t
            return FIRE
        if age < 300 or len(trials) >= 3:
            return 0

    if not grounded or not -18573 < p[2] < -18571:
        pilot.mast_brake = None
        return 0
    if not pilot.mast_turn or distance < 7 or distance > 13:
        pilot.mast_brake = None
        if math.dist(p[:2], PAD) > .75:
            pilot.mast_turn = False
            return steer(p, PAD)
        pilot.mast_turn = True
    if angle > 11:
        pilot.mast_brake = None
        return steer(p, TARGET)
    if held:
        pilot.mast_brake = None
        return 0
    if pilot.mast_brake is None or math.dist(pilot.mast_brake[1], p) > .03:
        pilot.mast_brake = (t, p)
    if t - pilot.mast_brake[0] < 9:
        return 0
    trials.append(dict(jump=t, start=p, yaw=facing(yaw), rise=0))
    pilot.mast_turn = False
    pilot.mast_brake = None
    return JUMP


def obstacles(rows):
    """Uncapped obstacle edges for inspection only; no pilot or audit input."""
    return [(t, uid, old, new) for _, t, (_, uid, family, model, reflex, old, new) in rows
            if not reflex and (uid in (25, 27, 28, 29, 32, 38, 46)
                               or (family, model) == (11, 11)
                               or uid == 35 and (6 in (old, new) or new in (7, 10, 11)))]
