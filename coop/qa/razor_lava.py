"""Offline PC Rhop_10 second-rise evidence. Called only by the ride reader."""
import math
import struct

from campaign.compile_events import require
from qa import razor_intermission as ri, razor_live as live


STEP_ERROR = .0002
ANGLE_BOUND = .015  # degrees; wider than asin(STEP_ERROR / 1.4)


def single(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def difference(a, b):
    return tuple(x-y for x, y in zip(a, b))


def dot(a, b):
    return sum(x*y for x, y in zip(a, b))


def cross(a, b):
    return tuple(a[j]*b[k]-a[k]*b[j] for j, k in ((1, 2), (2, 0), (0, 1)))


def basis(r, stop):
    # Last visible axes are from I13. No intervening steering or offset at
    # the I13->15 transition. Require corroborating motion on that same axis.
    v = r.frames[stop-1].vehicle
    x = tuple(int(q)/32767 for q in v[10:13])
    y = tuple(int(q)/32767 for q in v[13:16])
    require(max(abs(dot(x, x)-1), abs(dot(y, y)-1), abs(dot(x, y))) < .00006,
            "bad last #24 axes")
    for t in range(stop-3, stop+1):
        f = r.frames[t]
        if t < stop:
            require(f.vehicle and f.vehicle[:7] == live.MOUNT and f.vehicle[10:16] == v[10:16]
                    and tuple(map(float, f.vehicle[7:10])) == f.xyz, f"unstable final #24 basis at {t}")
        step = difference(f.xyz, r.frames[t-1].xyz)
        require(math.dist(step, tuple(-26/60*q for q in y)) < STEP_ERROR, f"wrong final I13 speed at {t}")
    # oso_rotation_unpack: orthonormalize the signed-16 pair. The angle
    # projection below needs a unit X perpendicular to the imposed Y.
    x = tuple(q/math.hypot(*x) for q in x)
    k = cross(x, y)
    k = tuple(q/math.hypot(*k) for q in k)
    return x, cross(k, x), k


def rolls():
    # Game.dsb 0x20,0x2710,0x21; RND_Main.c builds the Windows regression
    # table and remaps by (max-min+1). Enumerate values, not an assumed index.
    seed, table = 0xdeadbeef, set()
    for _ in range(10000):
        seed = (214013*seed+2531011) & 0xffffffff
        table.add((seed >> 16) & 32767)
    low = min(table)
    factor = single(1/(max(table)-low+1))
    for raw in table:
        yield single((raw-low)*40*factor-20)


def tumble(axes, roll, count):
    """I15r1, P169 then P168: local Y(D26), local X(4), pivot (0,0,1.5)."""
    x, y, k = axes
    a, b = math.radians(roll), math.radians(4)
    c, s, C, S = math.cos(a), math.sin(a), math.cos(b), math.sin(b)
    for _ in range(count):
        old = k
        x, k = (tuple(c*i+s*j for i, j in zip(x, k)),
                tuple(c*j-s*i for i, j in zip(x, k)))
        y, k = (tuple(C*i+S*j for i, j in zip(y, k)),
                tuple(C*j-S*i for i, j in zip(y, k)))
        yield old[2], k[2], y, tuple(1.5*(i-j) for i, j in zip(old, k))


INERTIA = 1-(1-.2)**4  # mounted card: equal X and Z, Y is imposed


def infer(r, stop, hand):
    """Fit D26 using only data through hand-1. Do not fit the clamp or Ray."""
    axes = basis(r, stop)
    steps = [difference(r.frames[t].xyz, r.frames[t-1].xyz) for t in range(stop, hand)]
    # Dot the first translation minus retained velocity with the rotated
    # X axis. Imposed Y drops out; the pivot contributes 1.5*sin(D26).
    v = tuple(a-INERTIA*b for a, b in zip(steps[1], steps[0]))
    denominator = 1.5-dot(v, axes[2])
    require(denominator > 1.4, "ambiguous #24 pivot")
    angle = math.degrees(math.atan2(dot(v, axes[0]), denominator))
    candidates = []
    for roll in rolls():
        # Any admissible solution has |sin(roll-angle)| <= STEP_ERROR /
        # hypot(denominator, v.X); the other root is outside [-20,20].
        if abs(roll-angle) > ANGLE_BOUND:
            continue
        prev, peak = steps[0], 0.
        for observed, (_, _, y, pivot) in zip(steps[1:], tumble(axes, roll, len(steps)-1)):
            # MECBase/MECOpt: remove previous additional translation, carry
            # transverse inertia, impose relative Y, add the current pivot.
            scale = -26/60-INERTIA*dot(prev, y)
            predicted = tuple(INERTIA*u+scale*j for u, j in zip(prev, y))
            prev = difference(observed, pivot)
            peak = max(peak, math.dist(prev, predicted))
            if peak >= STEP_ERROR:
                break
        else:
            candidates.append((roll, peak))
    require(len(candidates) == 1, "no unique pre-contact I15 bank replay")
    roll, peak = candidates[0]
    return angle, roll, peak, list(tumble(axes, roll, hand-stop))


def plate_history(r, edges, stop, death):
    """Check all published plate steps, including drain, reset and the WIPE freeze."""
    _, first, high, drain, reset, rise = edges
    require((high-first, drain-high, reset-drain) == (563, 183, 376),
            "wrong first #30 cycle")
    z = -464.
    history = {}
    for t in range(first-1, r.last+1):
        if first <= t < high or rise <= t <= death and not stop < t < stop+4:
            z = single(z+4/60)
        elif drain <= t < reset:
            z = single(z-6/60)
        elif t == reset:
            require(z < -464 <= history[t-2], "mistimed #30 reset")
            z = -464.
        row = b"30,placlave,FRH_Plaque_lave,46,124,124,-61.2676,224.231,%.6g" % z
        require(r.frames[t].lava == row, f"wrong #30 step at {t}")
        history[t] = z
    return history


def dispatch(r, stop, hand):
    mounted = next((t for t, axis, _, new in r.ride if not axis and new == 13), None)
    changes = [(t, op) for (t, uid), ops in r.ops.items() if uid == 24 for op in ops
               if op[1] == "eProc_ChangeAction" or op[1].startswith("eProc_SetMechanic")]
    require(changes == [(mounted, (2, "eProc_ChangeAction", -1)),
                        (mounted, (2, "eProc_SetMechanicSwim", -1)),
                        (hand, (1, "eProc_ChangeAction", -1))], "wrong #24 dynamics history")
    energy = [(t, key[2:]) for _, t, key in r.visit["rows"] if key[1] == 25]
    require(energy and energy[-1][0] < stop-1 and energy[-1][1] == (18, 23, 0, 2, 3)
            and not any(x["actor"] == 25 for x in r.visit["removed"]+r.visit["retired"]),
            "unbound #25 I3 echo")
    impose = (1, "eProc_ImposeSpeedY", -1)
    place = (1, "eProc_FixePositionPerso", -1)
    sight = [(1, "eProc_ChangePersoSighting", -1), (1, "eFunc_GetPersoSighting", -1)]
    spins = [(1, "eProc_RotatePersoAround"+axis+"withOffset", -1) for axis in "YX"]
    require(r.ops[stop, 24][:4] == [impose, place, *sight]
            and not any(name.startswith("eProc_Rotate") for _, name, _ in r.ops[stop, 24]),
            "wrong #24 I15 entry")
    for t in range(stop+1, hand+1):
        ops = r.ops.get((t, 24), ())
        movement = [op for op in ops if op[1].startswith(("eProc_Rotate", "eProc_Impose",
                                                          "eProc_Propose", "eProc_FixePosition"))]
        require(ops[:6] == [impose, *spins, place, *sight]
                and movement == [impose, *spins, place] + ([place] if t == hand else [])
                and [op for op in ops if op[1] in ("eCond_IsTimeElapsed", "eCond_CollideWithNothing",
                                                   "eCond_HitByCollider")] ==
                [(1, "eCond_IsTimeElapsed", 0), (1, "eCond_CollideWithNothing", 1),
                  (1, "eCond_HitByCollider", int(t == hand))], f"wrong I15 dispatch at {t}")
    queue = r.ops[hand, 24].index((1, "eProc_SetMainActor", -1))
    require(r.ops[hand, 24][queue+2:queue+4] ==
            [(1, "eProc_SetColliderType", -1), (1, "eProc_SetColliderReal", -1)]
            and [line for line in ri.lines(r.folder/"hurt.log") if int(line.split()[2]) >= stop] ==
            [f"HURT Rhop_10 {hand+1} 1 30 28 1 rayman YLT_RaymanModel"],
            "wrong I12 crash damage receipt")


def moving_clamp(r, edges, stop, hand):
    """Only the observed second-rise 53-step tumble and held default loss."""
    require(r.plan.get("pilot") == live.CLIMB and hand-stop == 53 and r.death == hand+33
            and r.last == r.death+89 and r.frames[edges[-1]-1].vehicle
            and r.frames[edges[-1]-1].vehicle[:7] == live.MOUNT, "unsupported moving #30 crash")
    dispatch(r, stop, hand)
    heights = plate_history(r, edges, stop, r.death)
    angle, roll, peak, path = infer(r, stop, hand)
    # R1 reads both global positions before #30's mechanical step. Allow
    # the full first-step angle uncertainty, independently of table selection.
    # Unit rotations: an angle discrepancy of delta radians can move
    # K by at most n*delta in n products. Reserve another .006 in K.z
    # for the packed basis and numerical error. R1 doubles negative K.z.
    delta = math.radians(ANGLE_BOUND+abs(angle-roll))
    for n, (old, _, _, _) in enumerate(path):
        t = stop+n
        gap = r.frames[t].xyz[2]+.3+min(0., 2*old)-heights[t]
        margin = 2*(.006+n*delta)
        require(gap > margin if t < hand-1 else gap < -margin,
                f"ambiguous #30 first contact at {t+1}")
    # The first contact resets #24's translation and inertia. P200 for
    # Ray sees the pivoted position before the final imposed Y movement.
    old, bank, y, pivot = path[-1]
    prior = r.frames[hand-1].xyz
    start = (*prior[:2], heights[hand-1])
    ray = tuple(a+b for a, b in zip(start, pivot))
    expected = tuple(a-26/60*b for a, b in zip(ray, y))
    crash = r.frames[hand]
    after = r.frames[hand+1]
    require(math.dist(crash.xyz, expected) < STEP_ERROR and math.dist(after.xyz[:2], ray[:2]) < STEP_ERROR,
            "wrong first #30 contact or Ray pivot")
    x, y, shell_z = map(single, crash.xyz)
    upper_bank = bank+.006+len(path)*delta
    for t in range(stop-1, r.last+1):
        f = r.frames[t]
        if t < r.death:
            require(f.limits[0] == 30 and f.health[0] == (30 if t <= hand else 28),
                    f"wrong moving #30 crash HP at {t}")
        if t <= hand:
            point = tuple(map(single, f.xyz))
        else:
            if t <= r.death:
                require(shell_z+.3+min(0., 2*upper_bank) < heights[t-1]-.1,
                        f"unproven repeated #30 clamp at {t}")
                shell_z = heights[t-1]
            point = x, y, shell_z
            body = b"24,obus,MIC_Obus_Comple,14,%d,%d,%.6g,%.6g,%.6g" % (
                crash.health[0], crash.limits[0], *point)
            require(f.shell == body.split(b",") and f.xyz == (*after.xyz[:2], float("%.9g" % shell_z)),
                    f"wrong displaced #24 or Ray on moving #30 at {t}")
        # #25 I3 follows #24, including the last main tick and the held loss.
        require(f.energy == b"25,boule_magique,OLD_boule_energ,46,3,3,%.6g,%.6g,%.6g,96" % point,
                f"missing #25 shell echo at {t}")
    return dict(rise=edges[-1], stop=stop, hand=hand, displaced=hand+1, z=heights[hand],
                first_contact=hand, roll_degrees=roll, max_step_error=peak,
                bank_before=old, bank_after=bank, paired_heights=r.death-hand)
