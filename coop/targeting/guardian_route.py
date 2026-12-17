"""Replay the Helic_30 pursuit. Only --trial starts a private run.

python -B -m targeting.guardian_route buildlogs/evidence/p2-combat-ta7icktz
python -B -m targeting.guardian_route --trial
python -B -m targeting.guardian_route --trial --north-timing early
python -B -m targeting.guardian_route --trial --extended
python -B -m targeting.guardian_route --trial --extended --require-exit
python -B -m targeting.guardian_route --observed path/to/new/capture
python -B -m targeting.guardian_route --observed --require-exit path/to/new/capture

An extended trial retains the original results.json and writes guardian-route.json
and guardian-arrivals.json even when no destination was seen. Replays are read-only.
Use --extended --require-exit for the longer descent and cinematic window.
Legacy peer rows can establish damage without establishing either player's HP.
"""
import argparse
import asyncio
import json
import math
from pathlib import Path
import sys
from types import SimpleNamespace
from unittest.mock import patch

from qa import p2_combat_live as probe


JUMP = 16
original_loop = probe.guardian_loop
DESTINATIONS = {
    "mapmonde": ("12", "World", "LevelMapmonde"),
    "poloc_30": ("11", "World", "LevelPoloc_30"),
}
# survey-znmu3yr6/world tick 305: the level World is absent, but the
# cinematic actor is published from the first frame. Poloc_40 uses ID 13.
POLOC_CAST = ("14", "cine_poloc2", "NIK_cine_poloc2")

# Helic_30 sector AABBs (P98). Coordinates guide the pilot; they cannot
# establish sector coverage, a playing cinematic or an encounter release.
SHAFT = ((-15.362, 5.316), (-74.523, -32.872), (-91.375, -57.929))
LOWER = ((-36.244, 33.632), (-144.295, -74.523), (-105.661, -69.932))
MOUTH = (-7.15, -43.74)
OUTRO = (-3.71, -81.29)
WEB = (38.8, -14.5)
PRIMARY_WEB = (35., -11.)
DECK = (41., -22.)
EAST_LUM = (34.7621, -3.4885, -30.3803)  # #23 d2 waypoint, not a live target
EXIT_BUDGET = 9000


def _unique_ticks(pairs):
    rows = dict(pairs)
    if len(rows) != len(pairs):
        raise ValueError("Duplicate peer tick")
    return rows


def _pose(value):
    return (isinstance(value, list) and len(value) == 3 and
            all(type(n) in (float, int) and -1e6 <= n <= 1e6 for n in value))


def _pair(value, maximum):
    return (isinstance(value, list) and len(value) == 2 and
            all(type(n) is int and 0 <= n <= maximum for n in value))


def read_peers(path, *, arrivals=False):
    """Keep the original row widths: P1 pose, party HP and clips were added in stages."""
    data = json.loads(path.read_bytes(), object_pairs_hook=_unique_ticks)
    if not isinstance(data, list) or len(data) != 2 or not all(isinstance(s, dict) for s in data):
        raise ValueError(f"{path.name}: need two peer recordings")
    for seat, side in enumerate(data, 1):
        for key, row in side.items():
            if not (key.isascii() and key.isdecimal() and not key.startswith("0") and
                    len(key) <= 10 and int(key) <= 0xffffffff):
                raise ValueError(f"{path.name}: invalid P{seat} tick {key!r}")
            valid = (isinstance(row, list) and 6 <= len(row) <= 9 and
                     _pair(row[:2], 0xffff) and _pair(row[2:4], 255) and
                     _pose(row[4]) and _pose(row[5]))
            if valid and arrivals:
                valid = len(row) == 6 or row[6:] in ([list(DESTINATIONS["poloc_30"])], [list(POLOC_CAST)])
            elif valid:
                valid = (row[2] <= row[3] and (len(row) < 7 or _pose(row[6])) and
                         (len(row) < 8 or _pair(row[7], 255)) and
                         (len(row) < 9 or _pair(row[8], 0xffff)))
            if not valid:
                raise ValueError(f"{path.name}: malformed P{seat} sample at tick {key}")
    return data if arrivals else [{int(t): row for t, row in side.items()} for side in data]


def arrival_sample(sample, parts, identity, active=3):
    """Extend only the probe's secondary World lookup on a missing guardian."""
    row = sample(parts, identity, active)
    if row or identity != DESTINATIONS["mapmonde"]:
        return row
    for alternate in (DESTINATIONS["poloc_30"], POLOC_CAST):
        row = sample(parts, alternate, active)
        if row:
            return row + (alternate,)
    return None


def opening_step(row, prev, seat, *, pool=45):
    """A continuous step by this runner on one pass of the south side."""
    if not all(r and len(r) >= 9 and tuple(r[2:4]) == (pool, 45) and r[7][seat] > 0
               and r[seat] in (0, 2, 6, 10, 18, 22, 26) and r[8][seat] != 143
               for r in (prev, row)):
        return False
    pos = 6 if seat == 0 else 4
    a, b = prev[pos], row[pos]
    return .02 < math.dist(a[:2], b[:2]) < .2 and abs(b[2]-a[2]) < .4


def opening_press(tick, row, frames, seat, *, pool=45):
    """Find this ascent's applied running jump, never an airborne re-press."""
    pos = 6 if seat == 0 else 4
    for t in range(tick, tick-41, -1):
        prev = frames.get(t-1)
        if not opening_step(row, prev, seat, pool=pool) or row[8][seat] not in (0, 80, 81, 82):
            break
        if row[seat] & JUMP and not prev[seat] & JUMP:
            if (row[8][seat] == 80 and -55.3 < prev[pos][2] < -54.9
                    and -55.3 < row[pos][2] < -54.9):
                return t
            break
        row = prev
    return None


def interrupted_jump(tick, row, frames, seat, press, first, direction):
    """Recover a short ascent from applied keys, without assuming why they vanished."""
    age = tick-press
    # A full running jump releases at +15 or later. Include directional
    # releases: our response to a split can reach the other seat first.
    lost = any(not frames[k][seat] & JUMP for k in range(press+1, min(tick, press+15)))
    lost |= age < 15 and not row[seat] & JUMP
    if not lost:
        # ah08buam: at 1234 P2 was neutral and P1 still held Jump.
        # Repeating P1's hold reached it *after* its own release. Only
        # protect a paired second leap with two verified ground presses.
        other = 1-seat
        if first or age >= 15 or row[other] or not row[seat] & JUMP:
            return None
        partner = opening_press(tick, row, frames, other, pool=row[2])
        if partner is None or abs(partner-press) > 3:
            return None
    # Start crossing the sloped lip while still ascending: shortened
    # flight leaves less time for the diagonal after X 43.
    if not first:
        direction = 10
    if row[seat] & JUMP or age < (27 if first else 24):
        return direction
    pos = 6 if seat == 0 else 4
    # P2 peaked at -51.80, below the clean-jump threshold (-51.5).
    # Use measured lift near the apex, not an unconditional timeout.
    if (row[8][seat] == 81 and row[pos][2]-frames[press][pos][2] >= 3
            and row[pos][2]-frames[tick-1][pos][2] < .08):
        return direction | JUMP
    return direction


def short_bank(tick, row, frames, seat):
    """Clip 124 can land back on 3a598:4, before the second gap."""
    pos = 6 if seat == 0 else 4
    x, y, z = row[pos]
    if not (36 < x < 49 and -90 < y < -78 and -55.25 < z < -49):
        return None
    # Down+Left runs along and slightly back from the takeoff edge.
    # Release through the landing animation. Don't wait for 2: the
    # first unlocked frame after 124 can be a single blank.
    for k in range(tick, tick-33, -1):
        sample = row if k == tick else frames.get(k)
        if (not runner_alive(sample, seat) or len(sample) < 9
                or sample[2:4] != row[2:4] or sample[8][seat] not in (0, 2, 80, 81, 82, 124)):
            break
        if sample[8][seat] != 124:
            continue
        sx, sy, sz = sample[pos]
        if not (-55.35 < sz < -55 and sy <= -87.55 + .4924*(sx-34.65) + .55):
            return None
        if k == tick:
            return 6
        # Never invent a second Jump from a request, a slide off the
        # edge, or a stale landing on the opposite bank.
        if sample[seat] != 6:
            return 10
        if (row[8][seat] in (0, 2) and -55.16 < z < -55 and not row[seat] & JUMP
                and y < -87.55 + .4924*(x-34.65)):
            return 26
        if row[8][seat] in (0, 80, 81, 82) and row[seat] & JUMP:
            return 26 if tick-k <= 21 else 10
        return 10
    return None


def opening_runner(tick, row, frames, seat, mask):
    """Protect the first two dodges and both gap crossings from lost Jump edges."""
    pos = 6 if seat == 0 else 4
    x, y, z = row[pos]
    clip = row[8][seat]
    if not (-104 < y < -74 and -5 < x < 49 and mask in (2, 18, 22, 26)):
        return mask
    if row[7][seat] <= 0 or clip == 143:
        return 0
    prev = frames.get(tick-1)
    if clip == 0 and prev and len(prev) >= 9 and prev[8][seat] == 143:
        return 0
    retry = short_bank(tick, row, frames, seat)
    if retry is not None:
        return retry
    held = row[seat] & JUMP
    direction = mask & ~JUMP
    # A fresh Jump during clips 21/22 cancels the glide (23 at 1054).
    # Cover the blank transition frame too, even if motion has stalled.
    if clip in (21, 22) or (clip == 0 and prev and len(prev) >= 9 and prev[8][seat] in (21, 22)):
        if 35 < x < 43 and -93 < y < -75 and row[seat] == 26 and mask == 2:
            return 26
        return direction | held
    if not opening_step(row, prev, seat):
        return mask
    ground = -55.3 < z < -54.9 and clip in (0, 2, 215)
    # Native visits restart at the spawn, but the session clock keeps
    # advancing. On all three jogpa6ye restarts the fixed 856/932
    # windows were gone. Use the pursuer's progress and each runner's
    # actual runway, and never turn a short dodge into a helicopter.
    if x < 15 and y < -94:
        gx = row[5][0]
        # Keep the original pulse when in phase. Inside the same
        # encounter, the narrower position window also works on retries.
        dodge = (-4 < x < 3 and -34 < gx < -28 and (mask == 18 or -32.5 < gx < -29.3)
                 or 6 < x < 14 and -23 < gx < -17 and (mask == 18 or -21.3 < gx < -18.8))
        if dodge and (ground or (held and clip in (0, 80, 81, 82))):
            return 18
        return 2

    first = 15 <= x < 34 and y < -88
    second = 35 < x < 48 and -93 < y < -75
    if not (first or second):
        return mask
    # In visits 2 and 3 P2 reached X 19 with P1 still at 16.9.
    # Launching both there left P1 short of the far bank at X 27.3.
    if first and ground and x < 22 and not held:
        if x < 18.9:
            return 2
        return 18 if x > 20.5 or row[4][0] > 19 else 2
    if first and ground and x > 29:
        mask = direction | (mask & held)
    # With P1 down, P2 reached X 40 at Y -90.2 instead of -87.8.
    # Recover the u0lt_yl2 runway before committing to the second gap.
    if (seat == 1 and ground and 31 < x < 40 and clip in (0, 2)
            and row[4][0] > prev[4][0] and .72*x-116.65-y > (.25 if row[1] & 8 else .8)):
        return 10 | (mask & JUMP)

    if clip not in (0, 80, 81, 82) or ground:
        return mask
    press = opening_press(tick, row, frames, seat)
    if press is None:
        return direction if not held and clip in (80, 82) else mask
    launch = row if press == tick else frames[press]
    if second and launch[pos][0] >= 43:
        return mask  # The later fireball dodge on the landing strip.
    recovery = interrupted_jump(tick, row, frames, seat, press, first, direction)
    if recovery is not None:
        return recovery
    age = tick-press
    if held:
        # Make room for a real release even if a position update skips
        # the narrow strip between the launch and the glide.
        return direction if age >= 21 or (age >= 15 and mask == 2) else direction | JUMP
    # jogpa6ye lost both keys at +10. Reasserting Jump at +13 opened
    # the glide at Z -52.69. Good first glides started at +29..31,
    # second glides at +26..29. Require actual lift and an applied release.
    if age < (27 if first else 24) or z < -51.5:
        return direction
    return mask if age < 30 else direction | JUMP


def opening(tick, row, frames, controls):
    if not row or len(row) < 9 or not frames or tuple(row[2:4]) != (45, 45):
        return controls
    return tuple(opening_runner(tick, row, frames, seat, mask)
                 for seat, mask in enumerate(controls))


def takeoff(tick, row, controls, frames=None):
    """Release only P1's jump on the ground after the southern gap.

    Both players usually hold jump after gliding. At the bend the normal
    controller reasserts jump as soon as P1 crosses X=45.5. Retain the
    diagonal steering, the entire P2 route and all later fire controls.
    """
    if not row or len(row) < 8 or min(row[7]) <= 0:
        return controls
    x, y, z = row[6]
    if (43.5 <= x < 45.5 and -81 < y < -74 and -55.3 < z < -54.9
            and controls[0] in (18, 26)):
        # A restarted visit can reach this strip outside the original
        # window. Require actual P1 ground motion on the opening lap.
        if (1300 <= tick < 1450 or (frames and opening_step(row, frames.get(tick-1), 0)
                                    and row[8][0] in (0, 2, 215))):
            return controls[0] & ~JUMP, controls[1]
    return controls


def north_spacing(tick, row, controls):
    """Keep the faster P1 on the landing strip until P2 closes the gap."""
    if not row or len(row) < 8 or not 2320 <= tick < 2375 or min(row[7]) <= 0:
        return controls
    x, y, z = row[6]
    # hr7h4ql4 took off when the pursuer was still at X 26.8. The
    # fireballs met P1 at X -9.61 during descent, before the next lip.
    # p3civ32m cleared that lip taking off near pursuer X 24. Slow
    # down on solid ground, leaving room to regain speed by X -0.5.
    # Preserve the held Jump until the usual release at X 2.
    if (tuple(row[2:4]) == (32, 45) and 2 < x <= 3.8 and 6 < y < 8
            and -55.3 < z < -54.9 and row[5][0] > 26.9 and row[4][0] > 6.3
            and row[0] & JUMP and controls[0] == 18):
        return JUMP, controls[1]
    return controls


def north_recovery(tick, row, frames, controls):
    """Keep a fireball-delayed P1 clear of the next two gaps."""
    if (not row or len(row) < 9 or not frames or tuple(row[2:4]) != (32, 45)
            or min(row[7]) <= 0):
        return controls
    x, y, z = row[6]
    # tqjrfcjw re-launched at X 14.38 after clip 127. Opening the
    # helicopter at +39 kept P1 airborne until 2421, leaving only seven
    # ticks of ascent before the next fireball. r2awrafy opened at +54.
    if (2310 <= tick < 2360 and 7 < x < 10 and 5 < y < 8 and -53 < z < -50
            and row[0] == 2 and controls[0] == 18 and row[8][0] == 81):
        age = probe.guardian_takeoff(frames, tick, 0)
        if age is not None and 30 <= age < 52:
            press = tick-age
            if any(k in frames and len(frames[k]) >= 9 and frames[k][8][0] == 127
                   for k in range(press-18, press)):
                return 2, controls[1]
    # a8pf_sd1 took the next fireball at X -24, 15 ticks into the
    # jump. Gain about nine ticks on the runway. Keep the old takeoff
    # for r2awrafy, which had just lost HP on the previous landing.
    if (2600 <= tick < 2660 and -22 <= x < -20.8 and -2 < y < 1 and controls[0] == 2
            and ((row[0] == 2 and row[8][0] in (0, 2) and -55.3 < z < -54.9)
                 or (row[0] == 18 and row[8][0] == 80))):
        before = frames.get(2500)
        # After a brake the burst reaches this strip while P1 is still
        # grounded (u0lt_yl2). Don't advance takeoff into the burst.
        if (before and len(before) >= 8 and before[7][0] == row[7][0] <= 6
                and not any(bend_brakes(frames))):
            return 18, controls[1]
    return controls


def north_glide_turn(tick, row, frames):
    """Correct a flat or inward P2 glide, then coast straight onto the strip."""
    # 5unaauex reached Y 4.05 but turned inward, crossing floor height
    # at Y 3.62. At X 8 r2awrafy was lower in Y but gaining .19 per
    # ten ticks. Compare motion before adding Left to the applied Jump.
    x, y, _ = row[4]
    if len(row) < 9 or not 5.2 < x < 9:
        return False
    if row[1] == 22:
        return y < 4.9 and row[8][1] in (0, 21, 22)
    if not frames or row[1] != 18 or row[8][1] not in (21, 22) or y >= 4.45:
        return False
    for k in range(tick-1, tick-11, -1):
        prior = frames.get(k)
        if (not prior or len(prior) < 9 or prior[1] != 18 or min(prior[7]) <= 0
                or tuple(prior[2:4]) != (32, 45) or prior[8][1] not in (0, 21, 22)):
            return False
    return prior[8][1] != 0 and prior[4][0]-x > .6 and y-prior[4][1] < .04


def guest_westbound(tick, row, frames):
    """Require consecutive westward steps from the second STATE pose."""
    if not frames:
        return False
    newer = None
    for k in range(tick, tick-4, -1):
        sample = row if k == tick else frames.get(k)
        if (not sample or len(sample) < 9 or tuple(sample[2:4]) != (32, 45)
                or sample[7][1] <= 0 or sample[8][1] == 143 or sample[1] not in (2, 6, 18, 22)):
            return False
        x, y, _ = sample[4]
        if newer and (x-newer[0] < .02 or math.hypot(x-newer[0], y-newer[1]) > .2):
            return False
        newer = sample[4]
    return True


def north_lane(tick, row, controls, frames=None, *, timing="glide"):
    """Move a trailing P2 out toward the two northern landings."""
    if (not row or len(row) < 8 or not 2150 <= tick < 2600
            or tuple(row[2:4]) != (32, 45) or row[7][1] <= 0
            or controls[1] not in (2, 18)):
        return controls
    x, y, z = row[4]
    if not (-5 < y < 5 and -55.3 < z < -49):
        return controls
    # Once P2 has crossed the strip, P1 can be stunned or behind.
    # tqjrfcjw stopped correcting at X -3.05 when P1 stalled at -2.67.
    if (row[7][0] <= 0 or x <= row[6][0]) and (x > 0 or not guest_westbound(tick, row, frames)):
        return controls
    # uvt5fgov ran nearly due west at (22.39,-1.46) and glided past
    # the floor at (2.62,-.86). r2awrafy reached (2.69,4.66). Make
    # most of the turn at running speed, leaving a straight runway
    # before the X 14.5 jump. Down+Left is north-west on this rail.
    # Closer pairs (ta7icktz, mxijisot) are still turning north here
    # and reach Y 5 without a diagonal.
    # The alternate starts shortly after landing, making room for the
    # extra northward travel on the ground instead of during the glide.
    start, release = (25.5, 4.65) if timing == "early" else (23, 3.25)
    if 17 < x < start and x-row[6][0] > 6 and z < -54.9 and controls[1] == 2:
        if y < (release if row[1] == 6 else 1.55 - .28*(x-14.5)):
            return controls[0], 6
    # Trim residual drift above the gaps without changing Jump edges.
    if z < -54.9:
        return controls
    if timing == "glide" and controls[1] == 18 and north_glide_turn(tick, row, frames):
        return controls[0], 22
    if 4 < x < 14.5:
        lane = 4.65 - .19*(x-3)
    elif -11 < x < -2:
        lane = 4.65 + .18*(x-1)
    else:
        return controls
    if y < lane - .8:
        return controls[0], controls[1] | 4
    return controls


def north_bend(tick, row, frames, controls):
    """Align P2 on the two runways and carry the line through the western gap."""
    if (not row or len(row) < 9 or not frames or not 2380 <= tick < 2830
            or tuple(row[2:4]) != (32, 45) or row[7][1] <= 0
            or controls[1] not in (2, 18) or row[1] not in (2, 6, 18, 22)):
        return controls
    # Only the second STATE pose and P2's own applied keys/clip describe
    # this runner. Neither P1 nor any WORLD actor can establish motion.
    x, y, z = row[4]
    clip = row[8][1]
    if 1.25 < x < 3.8 and 2 < y < 5 and -55.2 < z < -55 and clip in (0, 2, 124):
        # tqjrfcjw cut the inner corner at (-.68,3.36), sliding almost
        # a unit south on takeoff. Straighten before the next Jump.
        threshold = 4.75 if row[1] & 4 else 4.45
    elif -20 < x < -11 and -4 < y < 4 and -55.2 < z < -55 and clip in (0, 2, 124):
        # a8pf_sd1 landed at (-11.53,1.77) but left the floor before
        # X -22. r2awrafy ran from (-12,2.29) to (-20,-1.44).
        threshold = 2.4 + .5*(x+12) + (.35 if row[1] & 4 else -.55)
    elif -32 < x < -22 and -12 < y < -2 and -54.9 < z < -49 and clip in (21, 22, 80, 81, 82):
        threshold = -2.65 + .65*(x+22) - .75
    else:
        return controls
    if y >= threshold or not guest_westbound(tick, row, frames):
        return controls
    return controls[0], controls[1] | 4


def bend_runway(row):
    return (row and len(row) >= 9 and tuple(row[2:4]) == (32, 45) and min(row[7]) > 0
            and -15.6 < row[6][0] <= -14.2 and 2 < row[6][1] < 3.5
            and -55.2 < row[6][2] < -55)


def bend_spacing(tick, row, frames, controls):
    """Reproduce the slowdown on the runway before P1 jumps across the bend."""
    if (not 2510 <= tick < 2600 or not bend_runway(row)
            or controls[0] != 18 or row[0] not in (18, JUMP)):
        return controls
    x = row[6][0]
    gx, gy, gz = row[4]
    if not (-12.5 < gx < -7 and 1 < gy < 4 and -55.2 < gz < -51
            and row[8][1] in (0, 22, 124) and guest_westbound(tick, row, frames)):
        return controls
    # At X -14.28 r2awrafy led by 3.87. Clip 128 slowed P1 on
    # the floor; on restarting at -17.44 the lead was 3.43, then 2.15
    # at takeoff. i9lir7bq/q3scvyag led by 5.5 here and 8 at takeoff.
    # Brake with the already-held Jump, as on the first strip. Resume
    # as P2 closes or the guardian approaches, before the X -16 release.
    if row[0] == 18:
        # 6y3o97vc entered with a 4.83 lead and guardian X 8.22.
        # Waiting for 5 missed the brake entirely; the lead reached
        # 7.07 at takeoff. Leave at least ~15 steps to the release
        # below, and distinguish the historical 3.87-unit approach.
        if row[8][0] == 2 and gx-x > 4.5 and row[5][0] > 7:
            return JUMP, controls[1]
    # 159 and 158 are grounded braking transitions (u0lt_yl2
    # 2552/2554). Don't send one-frame Down pulses through them.
    elif row[8][0] in (0, 1, 2, 158, 159) and gx-x > 3.2 and row[5][0] > 5.4:
        return JUMP, controls[1]
    return controls


def bend_brakes(frames):
    return (k for k in range(2510, 2600) if bend_runway(frames.get(k)) and frames[k][0] == JUMP)


def western_dodge(tick, row, controls, frames=None):
    """Keep P1 out of the fireball lane on the approach to the second spring."""
    if (not row or len(row) < 8 or not 2900 <= tick < 3050 or min(row[7]) <= 0
            or tuple(row[2:4]) != (32, 45) or controls[0] != 2):
        return controls
    x, y, z = row[6]
    braked = frames and any(bend_brakes(frames))
    if tick < 2975:
        # u0lt_yl2 landed at (-43.81,-19.12) and lost 3 HP 34 steps
        # later. With only one hit left, jump after the landing, using
        # P1's applied release and clip rather than the expected tick.
        if (braked and row[7][0] <= 3 and len(row) >= 9
                and -46.6 < x < -44.3 and -22 < y < -19
                and ((row[0] == 2 and row[8][0] in (215, 2) and -55.3 < z < -54.9)
                     or (row[0] == 18 and row[8][0] in (0, 80, 82) and -55.3 < z < -50))):
            return 18, controls[1]
        return controls
    # A runway pause shifts this crossing. Only extend the dodge after
    # seeing the brake applied on the correct floor, not merely requested.
    if braked:
        if not -35.7 < y < -33:
            return controls
    elif tick >= 2995:
        return controls
    # Both spp9vc60 and j74a4kz8 took the same three-HP hit on 3010.
    # Run through the jump and release early enough to land normally.
    if (-54 < x < -51 and -37.5 < y < -31 and -55.3 < z < -50
            and (z < -54.9 or row[0] & JUMP)):
        return 18, controls[1]
    return controls


def next_lap(pose, primary):
    """Follow the southern route independently. The springs separate the seats."""
    x, y, z = pose
    if x < -20 and y < -40 and z > -49:
        return 18
    # wdd_u_jg placed P1 at (-20.9,-85.6) on a fireball at 3545.
    # A running jump from the first return landing clears before X -1.
    # y_uy7n3i encountered the same burst near X -23.8 and lost HP
    # before clearing it. Start about nine ticks sooner, after landing.
    if primary and -26 < x < -22.4 and -86 < y < -81:
        return 18
    # rurtykk4 cleared the first return fireball but took the next one
    # at X -5.3. Start P1's first bend jump about 30 ticks before it.
    if primary and -10.5 < x < -8 and -97 < y < -91:
        return 18
    if y < -86:
        # Two short running jumps, then a jump and a second press to glide.
        if (not primary and -1 < x < 1.6) or 9.4 < x < 12 or 19 < x < 21.8 or 22.8 < x < 34:
            return 22 if 24 < x < 26.2 else 18
    # cs6bx4f1 took a lethal fireball at X 40.9, only six ticks
    # into P1's jump. Gain about nine ticks on the same runway.
    # Keep P2's timing and the release before the glide at X 43.
    if y < -65 and (38.85 if primary else 40) < x < 42.2:
        return 18
    if y < -65 and 43 < x < 58:
        mask = 26 if y < .485*x-99 else 18
        if 43.5 <= x < 45.5 and -81 < y < -74 and -55.3 < z < -54.9:
            mask &= ~JUMP
        return mask
    if primary and 55 < x < 58 and -64 < y < -62:
        return 6
    if primary and ((x > 53 and -47 < y < -44.5) or (47 < x < 53 and -26 < y < -24)):
        return 18
    return 2


def south_lane(pose, mask):
    """Keep the trailing P2 on the outside strip as the shared camera turns."""
    x, y, z = pose
    if mask not in (2, 18) or not (-25 < x < 23 and y < -80 and -55.4 < z < -49):
        return mask
    # On the second lap P2 ran inside the southern bend and lost the
    # floor at (-5.1,-89.9). P1 crossed the same X on solid ground near
    # Y -96.6. Follow the measured lane without changing jump timing.
    if x < -6:
        center = -101 - .74*x
    elif x < 0:
        center = -98.5 - .33*x
    else:
        center = -98.5 + .21*max(0, x-8)
    if y > center+.55:
        return mask | 4
    if y < center-1.6:
        return mask | 8
    return mask


def regroup(row, primary_mask):
    """Wait on solid ground for P2 to share the camera on the eastern bend."""
    x, y, z = row[6]
    px, py, pz = row[4]
    # rurtykk4 separated by 25 units. Once P1 fell, P2 held Down
    # against the east wall for 200 ticks. Resume with a full runway
    # before X 9.4 or immediately if the guardian approaches the strip.
    if (primary_mask == 2 and min(row[7]) > 0 and -1.9 < x < 2 and -101 < y < -96
            and -55.3 < z < -54.9 and -25 < px < -2.7 and py < -80
            and -55.4 < pz < -49 and row[5][0] < -15):
        return 0
    return primary_mask


def return_motion(tick, row, frames, axis):
    """Three consecutive P2 steps along the south (X) or east (Y) runway."""
    if not frames:
        return False
    newer = None
    for k in range(tick, tick-4, -1):
        sample = row if k == tick else frames.get(k)
        if (not sample or len(sample) < 9 or tuple(sample[2:4]) != (19, 45)
                or sample[7][1] <= 0 or sample[1] not in (2, 6, 10, 18, 22, 26)
                or sample[8][1] not in (0, 2, 21, 22, 80, 81, 82, 124, 215)
                or not -55.3 < sample[4][2] < -49):
            return False
        pose = sample[4]
        if newer and (newer[axis]-pose[axis] < .02 or math.dist(newer[:2], pose[:2]) > .2):
            return False
        newer = pose
    return True


def regroup_dodge(tick, row, frames, west, mask):
    """Jump in place, then glide forward if P1 cannot take the regroup hit."""
    if (len(row) < 9 or len(west) < 8 or not 0 < row[7][0] == west[7][0] <= 3
            or row[7][1] <= 0 or mask not in (0, 2)):
        return mask
    x, y, z = row[6]
    gx, gy, gz = row[4]
    if not (-1.9 < x < 8 and -101 < y < -96 and -55.3 < z < -49):
        return mask
    # u0lt_yl2 waited with 3 HP from 3766. At 3804 P2 crossed
    # X -10.5, 35 ticks before the lethal contact. A running jump
    # here would pull the rail away from P2. Keep the stick neutral
    # through the apex, timing from the applied P1 press.
    age = probe.guardian_takeoff(frames, tick, 0)
    if age is not None and frames[tick-age][0] == JUMP and frames[tick-age-1][0] == 0:
        # A normal jump lands at +68, right in the second burst
        # (r2awrafy 3871..78). Repress only after a real rise and
        # release. The glide carries P1 toward the X 9.4 runway.
        if age < 20 and row[0] == JUMP:
            return JUMP
        # A standing jump uses clip 6 at the apex (late-position-97um85vl),
        # not the running jump's 81.
        if 33 <= age < 52 and row[0] == 0 and -52 < z < -49 and row[8][0] in (6, 81):
            return 18
        if row[0] == 18 and z > -54.9:
            return 18
        if age >= 52 or gx >= -4.4 or row[5][0] >= -24:
            return 2
        return 0
    if (mask == 0 and row[0] == 0 and row[8][0] == 0 and z < -54.9
            and -10.5 <= gx < -7 and -99 < gy < -90 and -55.3 < gz < -54.9
            and -30 < row[5][0] < -26
            and return_motion(tick, row, frames, 0)):
        return JUMP
    return mask


def return_jump(tick, row, frames, mask):
    """Keep the original runway on the measured three-hit line, not on faster laps."""
    if mask != 18 or row[0] & JUMP:
        return mask
    x, y, z = row[6]
    if not -55.3 < z < -54.9:
        return mask
    # r2awrafy requested Jump at X -24.90 and 40.23. The early fireball
    # adjustments were for other approaches. Match the pace and lane at
    # their earliest takeoff points before deferring either press.
    if -26 < x <= -25 and -86 < y < -81:
        stamp, point = 3502, (-25.97, -81.79, -55.10)
    elif 38.85 < x <= 40 and y < -65:
        stamp, point = 4236, (38.94, -87.45, -55.10)
    else:
        return mask
    prior = frames.get(stamp)
    if (stamp <= tick and prior and tuple(prior[2:4]) == (19, 45) and
            math.dist(prior[6], point) < .3):
        return 2
    return mask


def return_gap(tick, row, frames, seat, mask):
    """Keep the independent return runways; repair only lost keys over a gap."""
    if len(row) < 9 or mask not in (2, 6, 10, 18, 22, 26):
        return mask
    pos = 6 if seat == 0 else 4
    x, y, _ = row[pos]
    first = 15 <= x < 34 and y < -88
    if not first and not (35 < x < 48 and -93 < y < -75):
        return mask
    if not runner_alive(row, seat):
        return 0
    retry = short_bank(tick, row, frames, seat)
    if retry is not None:
        return retry
    prev = frames.get(tick-1)
    if row[8][seat] in (21, 22) or (row[8][seat] == 0 and prev and len(prev) >= 9
                                   and prev[8][seat] in (21, 22)):
        if not first and x < 43 and row[seat] == 26 and mask == 2:
            return 26
        return mask if row[seat] & JUMP else mask & ~JUMP
    press = opening_press(tick, row, frames, seat, pool=19)
    if press is None or press == tick or frames[press][pos][0] >= 43:
        return mask
    recovery = interrupted_jump(tick, row, frames, seat, press, first, mask & ~JUMP)
    return mask if recovery is None else recovery


COMPASS = (2, 10, 8, 9, 1, 5, 4, 6)
# P2's (Y, X) samples along the r2awrafy approach, ending at the spring.
EAST_LANE = ((-58, 60.4), (-34, 55.4), (-30, 53.7), (-24, 49.0), (-14, 39.4))
# On the return P2 ran alongside P1 instead of several units ahead.
# r2awrafy STATE samples: (X, Y) into the bend, then (Y, X) to spring 3.
SOUTH_BEND = ((8, -98.23), (16, -96.95), (24, -94.78), (27, -94.76),
              (30, -93.41), (34, -90.83), (40, -86.59), (43, -84.51))
RETURN_EAST = ((-58, 57.42), (-50, 57.33), (-40, 56.11), (-34, 54.29),
               (-30, 51.97), (-24, 47.57), (-18, 42.41), (-14.2, 38.94))

# (southward distance, X) from P2's STATE, r2awrafy 2855..3136.
WEST_LANE = ((18, -42.39), (23, -47.89), (26, -50.47), (30, -52.24),
             (34, -53.04), (38, -53.30), (44, -53.12), (46, -52.86),
             (50, -51.38), (54, -49.21), (57.18, -47.26))


def lane_at(lane, distance):
    """Interpolate along a measured lane, continuing its final tangent."""
    for (s0, x0), (s1, x1) in zip(lane, lane[1:]):
        if distance <= s1:
            break
    return x0 + (x1-x0)*(distance-s0)/(s1-s0)


def south_runway(tick, row, frames, mask):
    """Carry P2 from the regroup through the bend without moving Jump edges."""
    x, y, _ = row[4]
    if (mask not in (2, 6, 10, 18, 22, 26) or not -104 < y < -80
            or not -1 < x < 43 or not return_motion(tick, row, frames, 0)):
        return mask
    # Avoid carrying Left into the first leap when already entering
    # the lane. u0lt_yl2 turned at -.84 and reached X 10 at Y -99.54.
    if x < 8:
        return 18 if x < 1.6 and mask == 22 and y < -97.5 else mask
    # Down stayed nearly due east after P1 fell. The old unconditional
    # Left at X 24 turned P2 farther south; by X 34 it missed by 7.5.
    error = lane_at(SOUTH_BEND, x) - y
    if error > (.35 if row[1] & 8 else .85):
        return (mask & JUMP) | 10
    if error > .45 and mask == 22:
        return 18
    return mask


def west_run(row):
    return (row and len(row) >= 9 and tuple(row[2:4]) == (32, 45)
            and row[7][1] > 0 and row[8][1] in (0, 2) and row[1] in (2, 6, 10, 8)
            and -55.25 < row[4][2] < -54.95)


def west_axis(tick, frames):
    """Measure Down from steady P2 ground motion, excluding turn inertia."""
    # With no supplied heading, the clone uses the host's parallel axes.
    # In both wipes the rail froze when P1 fell. Down then kept moving
    # P2 by (-.124,-.098) instead of turning south at X -48.
    # 6y3o97vc alternated Right and Down+Right for over 60 steps.
    # Only a stopped rail can reuse an older heading across these turns.
    now = frames.get(tick)
    if not west_run(now):
        return None
    frozen = now[7][0] == 0
    held, mask = 0, None
    for k in range(tick, max(2780, tick-(120 if frozen else 60)), -1):
        row = frames.get(k)
        if not west_run(row) or (frozen and row[7][0] != 0):
            break
        if k < tick and not .02 < math.dist(row[4][:2], frames[k+1][4][:2]) < .2:
            break
        if row[1] != mask:
            held, mask = 0, row[1]
        held += 1
        if held == 14:
            start, end = frames[k+9][4], frames[k+13][4]
            dx, dy = end[0]-start[0], end[1]-start[1]
            if .5 < math.hypot(dx, dy) < .7:
                return math.atan2(dy, dx) - COMPASS.index(mask)*math.pi/4
            break
    return None


def west_turn(tick, row, frames, controls):
    """Translate the western reversal into P2's measured camera axes."""
    mask = controls[1]
    if (not row or mask not in (1, 33, 18) or len(row) < 9 or tuple(row[2:4]) != (32, 45)
            or row[7][0] != 0 or row[7][1] <= 0 or not frames):
        return controls
    # On a frozen rail Up took 6y3o97vc northeast at 36 degrees,
    # away from actor 16. Use the last approach through the lip, not
    # the subsequent airborne inertia or a previously requested turn.
    newer = None
    for t in range(tick, tick-100, -1):
        sample = row if t == tick else frames.get(t)
        if (not sample or len(sample) < 9 or tuple(sample[2:4]) != (32, 45)
                or sample[7][0] != 0 or sample[7][1] <= 0
                or sample[8][1] not in (0, 2, 4, 6, 7, 22, 24, 159, 189, 190, 210)):
            break
        x, y, z = sample[4]
        if (not (-56 < x < -40 and -61 < y < -49 and -55.35 < z < -35)
                or (newer and (math.dist(newer[:2], (x, y)) > .2 or abs(newer[2]-z) > .6))):
            break
        newer = sample[4]
        if not (west_run(sample) and -57.6 < y <= -57.12 and -51 < x < -44):
            continue
        down = west_axis(t, frames)
        if down is None:
            break
        ax, ay = probe.WEST_ANCHOR
        turn = round((math.atan2(ay-y, ax-x)-down)*4/math.pi) % 8
        if turn not in (5, 6):
            break
        # A full reversal brakes harder than the recorded Up. Cross
        # the lip first, then keep the same heading through the pulse.
        if mask == 1 and t == tick and y > -57.32:
            return controls[0], row[1]
        if mask == 18:
            return controls[0], COMPASS[turn-4] | JUMP
        return controls[0], COMPASS[turn] | (mask & probe.SPACE)
    return controls


def west_lane(tick, row, frames, controls):
    """Follow the recorded curve to the lip, even if the rail stops rotating."""
    if (not frames or not 2800 <= tick < 3250 or controls[1] != 2 or not west_run(row)
            or not -60 < row[4][0] < -40 or not -57.12 < row[4][1] < -18):
        return controls
    x, y, _ = row[4]
    newer = row
    for k in range(tick-1, tick-4, -1):
        prior = frames.get(k)
        if not west_run(prior):
            return controls
        dx, dy = (newer[4][i]-prior[4][i] for i in (0, 1))
        if not .06 < math.hypot(dx, dy) < .2 or dy >= 0:
            return controls
        newer = prior
    down = west_axis(tick, frames)
    if down is None:
        return controls
    # Look about ten running steps ahead. Continue the final tangent
    # to avoid turning sideways immediately before the spring.
    target = lane_at(WEST_LANE, -y + 1.6)
    turn = round((math.atan2(-1.6, target-x)-down)*4/math.pi) % 8
    # Saturate at Right on a large westward miss. Never reverse or fire here.
    if turn == 3:
        turn = 2
    return (controls[0], COMPASS[turn]) if turn in (1, 2, 7) else controls


def first_east(tick, row, frames, controls):
    """Steer P2 onto the first spring and wait for lift before turning to fire."""
    if (not row or len(row) < 8 or not 1500 <= tick < 2000
            or tuple(row[2:4]) != (45, 45) or min(row[7]) <= 0):
        return controls
    return east_spring(tick, row, frames, controls, first=True)


def east_spring(tick, row, frames, controls, *, first):
    """Correct the approach on either lap, using P2's own spring contact."""
    x, y, z = row[4]
    grounded = -55.3 < z < -54.9
    # gvkexmaf was already 1.56 units east at Y -58 and missed the
    # spring by over four units. The three-hit line stays within .32.
    if controls[1] == 2 and (not first or tick <= 1850) and grounded and -58 < y < -17:
        center = lane_at(EAST_LANE if first else RETURN_EAST, y)
        if x > center + .8:
            return controls[0], 10
        if not first and x < center - .8 and return_motion(tick, row, frames, 1):
            return controls[0], 6

    if controls[1] not in (1, 1 | probe.SPACE) or x <= 20 or y <= -40:
        return controls
    # The return lap has less lead: r2awrafy turned at Z -54.58
    # in clip 4, only a couple of ticks after leaving the spring.
    if not first and z > -54.9 and controls[1] == 1 and len(row) >= 9 and row[8][1] == 4:
        return controls
    # r2awrafy cleared -49 in clip 4, turned in 7 and requested fire
    # during a blank clip at 1928. Only use P2's own recent ascent.
    if z > -49:
        if not first and len(row) < 9:
            return controls
        if len(row) >= 9 and row[8][1] in (4, 7):
            return controls
        if frames:
            for t in range(tick-1, tick-81, -1):
                prior = frames.get(t)
                if (prior and len(prior) >= 9 and prior[4][2] > -49
                        and prior[8][1] in (4, 7)):
                    return controls

    # At the missed turn the rail camera's Down is about 135 degrees.
    # Aim back at the pad while grounded, then run through the launch.
    sy, sx = (EAST_LANE if first else RETURN_EAST)[-1]
    if grounded and -17 < y < -7 and 34 < x < 53 and math.hypot(sx-x, sy-y) > .6:
        direction = round(math.atan2(sy-y, sx-x)*4/math.pi) - 3
        return controls[0], COMPASS[direction % 8]
    return controls[0], 2


def inside(pose, bounds):
    return all(lo <= v <= hi for v, (lo, hi) in zip(pose, bounds))


def runner_alive(row, seat):
    return (row and len(row) >= 8 and row[7][seat] > 0
            and (len(row) < 9 or row[8][seat] != 143))


def lower_camera(tick, frames, start):
    """Estimate Down from stable, actually applied input after the rail ends."""
    for t in range(tick, max(start+13, tick-180), -1):
        now, old = frames.get(t), frames.get(t-10)
        if not now or not old:
            break
        # Once P1 stops at the waypoint, P2 can still measure the camera.
        for seat, pos in ((0, 6), (1, 4)):
            mask = now[seat]
            if mask not in COMPASS or not runner_alive(frames.get(tick), seat):
                continue
            run = [frames.get(k) for k in range(t-13, t+1)]
            if (not all(runner_alive(r, seat) and r[seat] == mask and
                        (len(r) < 9 or r[8][seat] in (0, 1, 2, 3, 123, 124, 215))
                        for r in run)
                    or not all(.02 < math.dist(a[pos][:2], b[pos][:2]) < .2
                               and abs(a[pos][2]-b[pos][2]) < .25 for a, b in zip(run, run[1:]))):
                continue
            dx, dy = now[pos][0]-old[pos][0], now[pos][1]-old[pos][1]
            if math.hypot(dx, dy) > .3:
                return math.atan2(dy, dx)-COMPASS.index(mask)*math.pi/4
    return 3*math.pi/4


def third_drop(tick, frames):
    """Steering cue only. Shooter credit and the native I7 edge need replay."""
    last = next((t for t in reversed(frames) if t <= tick and frames[t][2] != 6), None)
    if last is None or tuple(frames[last][2:4]) != (19, 45):
        return None
    hit = frames.get(last+1)
    if (last < tick and hit and tuple(hit[2:4]) == (6, 45)
            and math.dist(hit[5][:2], probe.ANCHOR) < 6
            and any(t in frames and tuple(frames[t][2:4]) == (19, 45)
                    and frames[t][1] & probe.SPACE and not frames[t][0] & probe.SPACE
                    for t in range(last-89, last+1))):
        return last+1
    return None


def descent_sample(parts):
    """Steering data only, never a substitute for a Guardian peer row."""
    state, keys, world = (parts.get(k, []) for k in ("STATE", "KEYS", "WORLD"))
    if (parts.get("ACTIVE") != ["3"] or parts.get("SCENE") != ["0"]
            or parts.get("EGATE") != ["0"] or len(state) != 7 or state[3] != "1"
            or len(keys) < 10 or len(world) < 4 or world[3] != "0"
            or int(world[2]) != len(world)-4):
        return None
    # #14 can leave the publication set when the last runner leaves the
    # arena. Require a current Helic shaft/lower actor in that case.
    bodies = [obj.split(",") for obj in world[4:]]
    guardian = [b for b in bodies if b[0] == "14"]
    if guardian:
        body = guardian[0]
        if (len(guardian) != 1 or len(body) < 9 or tuple(body[:3]) != probe.TARGETS["Helic_30"]
                or body[4:6] != ["6", "45"] or int(body[3]) & 23 != 3):
            return None
    elif not any(tuple(b[:3]) in (("28", "GenCamera", "SUN_Cam_Distanc"),
                                  ("25", "Gen_Cinematique", "OLD_THX"),
                                  ("27", "Ray_Helic30", "NIK_Ray_Helic30")) for b in bodies):
        return None
    row = (int(keys[0]), int(keys[1]), None, None, tuple(map(float, state[4:])), None,
           tuple(map(float, state[:3])), tuple(map(int, world[:2])),
           tuple(int(k) >> 16 for k in keys[8:10]))
    # Keep these live-only fields out of peers.json and damage replay.
    cells = parts.get("CELLS", [])
    lums = [b for b in bodies if b[0] == "23"]
    if not lums and not cells:
        return row
    target = None
    if (len(lums) == 1 and len(lums[0]) >= 9 and lums[0][1:3] == ["Lums", "BNT_grappinable"]
            and int(lums[0][3]) & 23 == 6):
        target = tuple(map(float, lums[0][6:9]))
    return row + (target, bool(len(cells) == 45 and int(cells[34]) & 64), int(keys[5]))


def compass_move(pose, goal, down, held, radius=0):
    dx, dy = goal[0]-pose[0], goal[1]-pose[1]
    if math.hypot(dx, dy) <= radius:
        return 0
    desired = (math.atan2(dy, dx)-down)*4/math.pi
    if held in COMPASS and abs((desired-COMPASS.index(held)+4)%8-4) < .7:
        return held
    return COMPASS[round(desired)%8]


def lum_history(tick, history):
    """P2 only. End at any missing, locked or invalid post-fight sample."""
    for k in range(tick, tick-300, -1):
        r = history.get(k)
        if (not runner_alive(r, 1) or len(r) < 12 or not r[10] or not r[9]
                or math.dist(r[9], EAST_LUM) > 2):
            break
        yield k, r


def spring_shot(tick, row, history, down, dz, pad):
    """Test the earned P2 swing from the east web. A clip is only a steering cue."""
    pose, held, clip = row[4], row[1], row[8][1]
    target, unlocked, yaw = row[9:]
    x, y, z = pose
    if not unlocked or not target or math.dist(target, EAST_LUM) > 2:
        return pad
    aim = compass_move(pose, target, down, held)
    deck = compass_move(pose, DECK, down, held)
    first_swing = fired = None
    low = z
    for k, old in lum_history(tick, history):
        if old[8][1] in (65, 66):
            first_swing = k
            low = min(low, old[4][2])
        if old[1] & probe.SPACE:
            fired = k
            break
        if not first_swing and tick-k >= 80:
            break
    if first_swing and fired:
        if clip in (65, 66):
            # Release on the rising, bridge-facing side, not at attachment.
            if (tick-first_swing >= 39 and y < target[1]-2 and dz > 0
                    and z >= max(low+5, target[2]-1)):
                return deck | JUMP
            return deck
        if dz > 0 or clip == 0:
            return deck
    if fired:
        # Keep facing the Lum through the projectile windup. Hold for up
        # to twelve applied frames, then release even if the shot missed.
        if tick-fired < 30:
            pulse = held & probe.SPACE and any(
                history.get(k) and not history[k][1] & probe.SPACE
                for k in range(tick-11, tick))
            return aim | (probe.SPACE if pulse else 0)
        return pad
    if not -39 < z < -33 or clip in (21, 22, 65, 66) or dz < -.05:
        return pad
    # Fix 0x7037e1 tests from the projectile. Allow for the muzzle offset.
    dx, dy, height = (b-a for a, b in zip(pose, target))
    angle = math.atan2(dy, dx)
    facing = (yaw-1)*math.tau/65536-math.pi/2
    if (yaw and not held & JUMP and math.dist(pose, target) < 20
            and 0 < height-1.6 < .62*math.hypot(dx, dy)
            and math.cos(angle-facing) > .87):
        return aim | probe.SPACE
    return aim if dz > 0 else pad


def east_bridge(tick, row, history, seat, down):
    """Reach the top of the east bridge before turning toward the shaft."""
    pos = 6 if seat == 0 else 4
    pose = row[pos]
    x, y, z = pose
    held, clip = row[seat], row[8][seat]
    prev = history.get(tick-1)
    if not runner_alive(prev, seat):
        return 0
    dz = z-prev[pos][2]
    # Physical floors 37c7c -> 381c4 -> 29fb8 -> 29db4 slope from
    # -30.58 to -35.5. The underside is solid. Do not head down the
    # bridge just because a spring ascent passed through X 39.
    if x < 22 and y < -27 and z >= -36:
        return compass_move(pose, MOUTH, down, held)
    if y < -20 and z >= -34.5 and x < 36.5:
        return compass_move(pose, (20, -34), down, held)
    if y < -20 and z >= -31.4 and x >= 36.5:
        return compass_move(pose, (31, -28), down, held)
    if z >= -30.7 and clip not in (65, 66):
        move = compass_move(pose, DECK, down, held, .8)
        # Feather above the lip, not on the low spring arc.
        if y > -20 and dz <= 0 and z > -30 and clip not in (21, 22) and not held & JUMP:
            move |= JUMP
        return move
    if not (20 < x < 52 and -26 < y < 2 and z > -56):
        return 0
    # Don't redirect either runner out of its original fight glide. Require
    # an actual floor contact before first committing to the web.
    if clip in (8, 21, 22) or (z < -54.9 and abs(dz) >= .04):
        return 0
    if z > -54.9:
        for k in range(tick-1, tick-501, -1):
            old = history.get(k)
            if not runner_alive(old, seat) or len(old) < 9:
                return 0
            if -55.7 < old[pos][2] < -54.9 and old[8][seat] not in (8, 21, 22):
                break
        else:
            return 0
    if seat == 0:
        # #23 tests MainActor proximity. Keep the primary on a separate
        # part of the spring, within reach at altitude. Only P2 can shoot.
        return compass_move(pose, PRIMARY_WEB, down, held, .7)
    pad = compass_move(pose, WEB, down, held, .5)
    return spring_shot(tick, row, history, down, dz, pad)


def lower_room(tick, row, frames, *, motion=None):
    """Leave the rim, center over #28, then run south below the shaft lip."""
    start = third_drop(tick, frames)
    # Allow for fade/handback. On r2awrafy P1 lands well before P2;
    # a dead, captured or still airborne runner must not hold up the other.
    if start is None or tick-start < 60 or not row:
        return 0, 0
    history = frames if motion is None else motion
    down = lower_camera(tick, history, start)
    masks = []
    for i, pos in ((0, 6), (1, 4)):
        if not runner_alive(row, i):
            masks.append(0)
            continue
        x, y, z = row[pos]
        if len(row) >= 12 and z > -56 and x > .8:
            masks.append(east_bridge(tick, row, history, i, down))
            continue
        if (z > -54.9 and not (-16 < x <= .8 and -56 < y < -32)) or z < LOWER[2][0]:
            masks.append(0)
            continue
        if z > LOWER[2][1]:
            tx, ty = MOUTH
            # #28 is a landmark, not a waypoint to return to. A runner
            # passing it on a solid lip used to reverse every 1.6 units.
            if y <= ty or math.hypot(tx-x, ty-y) < 1.6:
                # Coast while falling near the center. Resume south on
                # sustained level footing, including a shelf in the shaft.
                if (abs(x-tx) < 1.6 and z <= SHAFT[2][1] and
                        not all(runner_alive(history.get(k), i) and
                                abs(history[k][pos][2]-z) < .02
                                for k in range(tick-7, tick+1))):
                    masks.append(0)
                    continue
                ty = y if abs(x-tx) > 4 else y-3
        else:
            # Recover a lateral miss before committing to the long corridor.
            tx, ty = OUTRO
            if y > LOWER[1][1] and not -6 < x < 3:
                ty = y
            if math.hypot(tx-x, ty-y) < 1.6:
                masks.append(0)
                continue
        masks.append(compass_move(row[pos], (tx, ty), down, row[i]))
    return tuple(masks)


def continuation(tick, row, frames, controls):
    """Turn and glide after the western shot, then let P2 line up another eastern shot."""
    if not row or len(row) < 8 or row[3] != 45 or not frames:
        return controls
    gap = math.dist(row[5][:2], probe.WEST_ANCHOR)
    x, y, z = row[4]
    # j74a4kz8 reversed at Y -57.02, slid to -57.31, then backed
    # away without launching. spp9vc60 reached -57.36 and sprang.
    # Cross the ramp edge before sending Up, even if the northern
    # correction cost enough time for the pursuer to close inside 15.
    if (row[2] == 32 and controls[1] == 1 and row[1] in (2, 6, 10, 8) and row[7][1] > 0
            and 11 < gap < 19 and -54 < x < -42 and -57.12 < y < -49
            and -55.3 < z < -54.9):
        return controls[0], 2
    # A turn can still reach the game before spring contact. When the
    # hero has backed away from the ramp without launching, run back
    # down to it. Never interrupt a successful launch or a fire pulse.
    if (row[2] == 32 and controls[1] == 1 and row[7][1] > 0 and 11 < gap < 19
            and -53 < x < -42 and -57.45 < y < -51 and -55.35 < z < -54.9):
        recent = [frames[k] for k in range(tick-22, tick+1) if k in frames]
        if (len(recent) == 23 and all(s[7][1] > 0 and -55.35 < s[4][2] < -54.9 for s in recent)
                and any(s[1] == 1 and s[4][1] <= -57.1 for s in recent)
                and any(s[1] == 1 and s[4][1] > -57.1
                        and s[4][1] > old[4][1] for old, s in zip(recent, recent[1:]))):
            return controls[0], 2
    if row[2] == 32 and row[4][0] < -40 and row[4][1] < -40 and gap < 9:
        # spp9vc60 kept reversing to tick 3243. P2 then descended into
        # a type 52 catch at 3283. Use the same turn as the first spring
        # after confirming P2 actually fired. Keep P1 above the fireball.
        if any(frames[k][1] & probe.SPACE for k in range(tick-40, tick+1) if k in frames):
            return tuple(0 if not row[7][i] else 18 if pose[2] > -49 else 2
                         for i, pose in enumerate((row[6], row[4])))
        return controls
    if row[2] == 6:
        return lower_room(tick, row, frames)
    if row[2] != 19:
        return controls
    # Arm the next pass only after the actual 32 -> 19 transition at
    # the western anchor. A sampled HP value on its own cannot start it.
    for k in reversed(frames):
        if k > tick or frames[k][2] == 19:
            continue
        if (frames[k][2] != 32 or k+1 not in frames or
                math.dist(frames[k+1][5][:2], probe.WEST_ANCHOR) >= 6 or
                not any(frames[j][1] & probe.SPACE for j in range(k-90, k+1) if j in frames)):
            return controls
        west = frames[k+1]
        break
    else:
        return controls
    masks = [next_lap(pose, i == 0) if row[7][i] > 0 else 0
             for i, pose in enumerate((row[6], row[4]))]
    masks[0] = regroup(row, return_jump(tick, row, frames, masks[0]))
    # ey18n6am took the fireball at 3670 despite a jump. Its second
    # burst lingered on the regroup spot from 3790 until invulnerability
    # ran out at 3860. Only leave early when the first contact actually
    # cost HP. The clean r2awrafy regroup remains unchanged.
    # An earlier return hit at 3514 in y_uy7n3i also left P1 on
    # three HP. They waited on the regroup spot and died at 3806.
    before, after = frames.get(3440) or frames.get(3650), frames.get(3750)
    if (masks[0] == 0 and 3750 <= tick < 3900 and before and after and row[7][0] > 0
            and before[7][0] > after[7][0] and row[4][0] >= -10.5):
        masks[0] = 2
    masks[0] = regroup_dodge(tick, row, frames, west, masks[0])
    masks[1] = south_runway(tick, row, frames, south_lane(row[4], masks[1]))
    masks = [return_gap(tick, row, frames, i, mask) for i, mask in enumerate(masks)]
    east = math.dist(row[5][:2], probe.ANCHOR)
    if row[4][0] > 20 and row[4][1] > -40 and east < 19:
        if east > 9 and masks[1]:
            masks[1] = 1 | (probe.SPACE if east < 10.6 else 0)
        elif east <= 9:
            for i, pose in enumerate((row[6], row[4])):
                if masks[i] and pose[2] > -49:
                    masks[i] = 18
    if min(row[7]) > 0 and x > 20 and y > -58:
        return east_spring(tick, row, frames, tuple(masks), first=False)
    return tuple(masks)


def dodge_loop(tick, row, frames=None, *, north_timing="glide"):
    controls = opening(tick, row, frames, original_loop(tick, row, frames))
    controls = takeoff(tick, row, controls, frames)
    controls = first_east(tick, row, frames, controls)
    controls = north_recovery(tick, row, frames, controls)
    controls = north_lane(tick, row, north_spacing(tick, row, controls), frames, timing=north_timing)
    controls = north_bend(tick, row, frames, controls)
    controls = bend_spacing(tick, row, frames, controls)
    controls = western_dodge(tick, row, controls, frames)
    controls = continuation(tick, row, frames, controls)
    controls = west_lane(tick, row, frames, controls)
    return west_turn(tick, row, frames, controls)


def window(frames, contact):
    """Check that the old run held Jump throughout the proposed release."""
    release = []
    for t in range(1300, contact + 1):
        row = frames.get(t)
        if not row or len(row) < 8:
            raise ValueError("Missing common position, HP or controls at tick %d" % t)
        original = original_loop(t, row, frames)
        revised = takeoff(t, row, original)
        if revised != original:
            release.append(t)
    if not release or release != list(range(release[0], release[-1] + 1)) or len(release) < 5:
        raise ValueError("No single sustained P1 jump release")
    press = release[-1] + 1
    if not 18 <= contact - press <= 38:
        raise ValueError("Re-press outside the measured ascent window")
    if not dodge_loop(press, frames[press], frames)[0] & JUMP:
        raise ValueError("No renewed P1 jump request")
    if not all(t in frames and len(frames[t]) >= 8 and frames[t][0] & JUMP
               and -55.3 < frames[t][6][2] < -54.9
               for t in range(release[0] - 1, contact + 1)):
        raise ValueError("Recording does not show grounded P1 holding Jump")
    return dict(release=release[0], press=press, contact=contact, lead=contact - press)


def opening_progress(frames):
    """Report the first gap's applied Jump edges separately from the later crossing."""
    seen = {}
    for seat, pos in ((0, 6), (1, 4)):
        for t in range(900, 1201):
            row, prev = frames.get(t), frames.get(t-1)
            if not opening_step(row, prev, seat):
                continue
            x, y, z = row[pos]
            if not (16 < x < 28 and y < -88 and -55 < z < -49 and row[8][seat] == 21
                    and row[seat] & JUMP and not prev[seat] & JUMP):
                continue
            press = opening_press(t-1, prev, frames, seat)
            if press is None:
                continue
            release = next(k for k in range(press+1, t) if not frames[k][seat] & JUMP)
            seen["P%d" % (seat+1)] = dict(press=press, release=release, glide=t, age=t-press,
                                          height=round(z-frames[press][pos][2], 2))
            break
    return seen or None


def observed(frames):
    """Measure a real re-press and crossing. A clean interval alone is not proof."""
    if not any(len(row) >= 8 for row in frames.values()):
        return dict(clean_crossing=False, reason="No recorded party HP")
    if max(frames) < 1350:
        return dict(clean_crossing=False, reason="Recording ended before the P1 crossing window")
    for t in range(1350, 1400):
        row = frames.get(t)
        if not row or len(row) < 8 or not row[0] & JUMP:
            continue
        x, y, z = row[6]
        if not (45 <= x < 47 and -81 < y < -74 and -55.3 < z < -54.9):
            continue
        if any(k not in frames or len(frames[k]) < 8 for k in range(t - 5, 1461)):
            continue
        if not all(frames[k][0] in (2, 10) and -55.3 < frames[k][6][2] < -54.9
                   for k in range(t - 5, t)):
            continue
        hp = frames[t - 5][7][0]
        height = max(frames[k][6][2] - z for k in range(t, t + 45))
        landing = next((k for k in range(t + 45, 1461)
                        if frames[k][6][0] > 51 and -55.3 < frames[k][6][2] < -54.9), None)
        clean = hp > 0 and all(frames[k][7][0] == hp and frames[k][7][1] > 0
                               for k in range(t - 5, 1461))
        return dict(press=t, height=round(height, 3), landed=landing, hp_retained=clean,
                    clean_crossing=bool(height > 2 and landing and clean))
    return dict(clean_crossing=False, reason="No confirmed grounded P1 re-press")


def credited_drops(hits, records):
    """Cross-check recorded ownership separately from the native damage criterion."""
    events = []
    previous = -1
    for line in records:
        fields = line.split()
        if len(fields) != 10 or fields[:2] != ["IMPACT", "Helic_30"]:
            continue
        tick = int(fields[2])
        if tick < previous:
            break  # Only the initial visit is eligible.
        previous = tick
        if fields[6] in ("FALL", "DROP"):
            events.append((tick, fields))
    credited = []
    for hit in hits:
        owner = hit["owner"]
        if (owner not in range(1, 5) or not hit["damage_branch"] or
                hit["actor"] not in (16, 17) or hit["before"] - hit["after"] != 13 or
                not 0 < hit["contact"] - hit["fall"] <= 60 or
                not 0 <= hit["tick"] - hit["contact"] <= 2):
            continue
        falls = [row for t, row in events if t == hit["fall"] and row[6] == "FALL"]
        drops = [row for t, row in events if t == hit["contact"] and row[6] == "DROP"]
        if (len(falls) == len(drops) == 1
                and falls[0][3:6] == [str(hit["actor"]), "13", "15"]
                and int(falls[0][7]) > 0 and falls[0][8:] == [str(owner), "1"]
                and drops[0][3:] == ["14", "11", "13", "DROP", "29", str(owner), "1"]):
            credited.append(dict(actor=hit["actor"], tick=hit["tick"], owner=owner))
    return credited


def three_credited_hits(hits, credited):
    """Require the east-west-east sequence on one guardian life."""
    if len(hits) != 3 or len(credited) != 3 or hits[0]["life"] <= 0:
        return False
    for i, actor in enumerate((17, 16, 17)):
        hit = hits[i]
        if (hit["actor"] != actor or hit["life"] != hits[0]["life"]
                or hit["maximum"] != 45 or hit["before"] != 45 - 13*i
                or hit["after"] != 32 - 13*i
                or i and hits[i-1]["tick"] >= hit["fall"]
                or credited[i] != dict(actor=actor, tick=hit["tick"], owner=2)):
            return False
    return True


def deactivation(world, tick, hit, bits):
    """Verify the complete guest-visible transition without assuming permanent retirement."""
    if len(bits)!=1 or not tick < bits[0]["frame"] <= tick+160:
        return None
    states = {}
    end = bits[0]["frame"]
    for line in world:
        if not line.startswith("WORLD "):
            continue
        fields = line.split()
        if len(fields) < 6:
            return None
        t = int(fields[1])
        if t < tick:
            continue
        if t > end:
            break
        bodies = [item.split(",") for item in fields[6:] if item.startswith("14,")]
        if (t in states or fields[5] != "0" or int(fields[4]) != len(fields)-6 or len(bodies) != 1
                or bodies[0][1:3] != ["garde_tfeu", "STN_fayagwod"]
                or bodies[0][4:6] != [str(hit["after"]), str(hit["maximum"])]):
            return None
        states[t] = int(bodies[0][3])
    if list(states) != list(range(tick,end+1)):
        return None
    last = next((t for t, flags in states.items() if flags & 1), None)
    if not last or last <= tick or any((flags & 23) != (6 if t < last else 3)
                                       for t, flags in states.items()):
        return None
    return dict(frame=last, hp=hit["after"], maximum=hit["maximum"])


def scripted_ending(hits, visit, records, world=()):
    """Audit the actor's script separately from shooter credit and map progression."""
    report = dict(counts=[], third_branch=None, transparency_updates=0, positive_hp_removal=None)
    if not hits:
        return report
    for i, hit in enumerate(hits[:3], 1):
        operands = hit.get("operands") or {}
        if (hit["life"] <= 0 or hit["life"] != hits[0]["life"] or not hit["damage_branch"]
                or hit["before"] - hit["after"] != 13 or hit["after"] <= 0
                or (i > 1 and (hits[i-2]["tick"] >= hit["fall"]
                               or hits[i-2]["after"] != hit["before"]
                               or hits[i-2]["maximum"] != hit["maximum"]))
                or operands.get("self_custom_bit") != 29
                or operands.get("integer_equalities") != [(i, 3, i == 3)]
                or hit["edge"][0] not in (2, 3, 4)
                or hit["edge"][1] != (7 if i == 3 else 5)):
            return report
        report["counts"].append(i)
    if len(report["counts"]) != 3:
        return report
    hit = hits[2]
    tick = hit["tick"]
    end = (visit["boundary"] or {}).get("tick")
    if end and tick > end:
        return report
    report["third_branch"] = tick
    removals = [r for r in visit["removed"] if (r["actor"], r["family"], r["model"]) == (14, 11, 13)]
    if len(removals) > 1:
        return report
    removed = removals[0] if removals else deactivation(world, tick, hit, visit.get("controller_bits", []))
    if not removed:
        return report
    last = removed["frame"]
    if (last <= tick or (end and last > end)
            or (removed["hp"], removed["maximum"]) != (hit["after"], hit["maximum"])
            or any(tick < t <= last and key[:5] == ("Helic_30", 14, 11, 13, 0)
                   for _, t, key in visit["rows"])):
        return report
    # Checking for a KillPerso call alone would also match the earlier
    # destruction of temporary actors. Rule 4's final pair is specific.
    calls = []
    for line in records:
        fields = line.split()
        if len(fields) == 6 and fields[0] == "Helic_30" and fields[2] == "14":
            t = int(fields[1])
            if tick <= t <= last and fields[5] == "-1":
                calls.append((t, fields[3], fields[4]))
    updates = [t for t, rule, name in calls if (rule, name) == ("3", "eProc_SetTransparency")]
    report["transparency_updates"] = len(updates)
    pair = [(last, "4", "eProc_SetBooleanInArray"), (last, "4", "eProc_KillPerso")]
    if (updates == sorted(set(updates)) and len(updates) == 25 and updates[-1] == last
            and calls.count(pair[0]) == 1 and calls[-2:] == pair):
        report["positive_hp_removal"] = last
        if not removals:
            report["world_deactivated"] = last
    return report


def north_guest(frames):
    """Report applied P2 steering and landings separately from P1's crossing."""
    seen = {}
    for t in range(2150, 2851):
        row = frames.get(t)
        if not row or len(row) < 9 or tuple(row[2:4]) != (32, 45):
            continue
        if row[7][1] <= 0:
            seen["zero_hp"] = t
            break
        x, y, z = row[4]
        clip = row[8][1]
        if clip == 143:
            seen.setdefault("clip_143", t)
        if "clip_143" in seen:
            continue
        if row[1] == 6 and 15 < x < 26 and -55.3 < z < -54.9:
            seen.setdefault("run_turn", t)
            seen["run_ticks"] = seen.get("run_ticks", 0) + 1
        if row[1] == 22 and 3 < x < 10 and -54.9 < z < -49:
            seen.setdefault("glide_turn", t)
            seen["glide_ticks"] = seen.get("glide_ticks", 0) + 1
        if 0 < x < 4 and -55.2 < z <= -55.08:
            seen.setdefault("strip_height", dict(tick=t, x=round(x, 3), y=round(y, 3)))
        # A late Jump in a fall (a8pf_sd1, clip 21 at Z -56.37) is
        # not a takeoff. Require a moving ground press and measured lift.
        if (-24 < x < -20 and clip == 80 and row[1] & JUMP and -55.2 < z < -55
                and guest_westbound(t, row, frames) and not frames[t-1][1] & JUMP):
            lifted = frames.get(t+4)
            if (lifted and guest_westbound(t+4, lifted, frames) and lifted[8][1] == 80
                    and lifted[4][0] < x-.2 and lifted[4][2] > z+.5):
                seen.setdefault("bend_jump", t)
        # 5unaauex also showed clip 124 for one tick below the floor.
        # Require sustained contact on the actual strip or the next lip.
        if clip != 124 or not guest_westbound(t, row, frames):
            continue
        if x > 0:
            name, left, right, low, high = "strip_landing", 0, 4, 0, 9
        elif x > -20:
            name, left, right, low, high = "north_landing", -16, -11, 0, 9
        else:
            name, left, right, low, high = "bend_landing", -35, -29, -13, -5
        contact = [frames.get(k) for k in range(t, t+3)]
        if all(r and len(r) >= 9 and tuple(r[2:4]) == (32, 45) and r[7][1] > 0
               and r[8][1] == 124 and left < r[4][0] < right and low < r[4][1] < high
               and -55.2 < r[4][2] < -55 for r in contact):
            seen.setdefault(name, t)
    return seen or None


def guest_spring_rise(frames, tick, hp):
    """Distinguish P2's spring velocity from an ordinary clip-4 jump."""
    rise = [frames.get(k) for k in range(tick, tick+4)]
    return (all(r and len(r) >= 9 and tuple(r[2:4]) == (hp, 45)
                and r[7][1] > 0 and r[8][1] == 4 for r in rise)
            and all(.3 < b[4][2]-a[4][2] < .6 for a, b in zip(rise, rise[1:])))


def west_approach(frames):
    """Compare spacing, launch and P2's actual direction at the fire edge."""
    seen = {}
    brakes = list(bend_brakes(frames))
    if brakes:
        seen["brake_ticks"] = len(brakes)
    for t in range(2510, 3340):
        row, prev = frames.get(t), frames.get(t-1)
        lift = seen.get("p2_spring_lift")
        if t >= 3250 and not lift:
            break
        if not all(r and len(r) >= 9 and tuple(r[2:4]) == (32, 45) for r in (prev, row)):
            if lift:
                break
            continue
        x, y, z = row[4]
        if row[7][1] <= 0 or row[8][1] == 143:
            break
        if lift:
            if t-lift > 90:
                break
            if row[1] & probe.SPACE and not prev[1] & probe.SPACE:
                dx, dy = x-prev[4][0], y-prev[4][1]
                if .02 < math.hypot(dx, dy) < .2:
                    seen["p2_fire_press"] = dict(tick=t, keys=row[1], lift_age=t-lift,
                                                 z=round(z, 2), heading=round(math.degrees(math.atan2(dy, dx))))
                break
            continue
        if (min(row[7]) > 0 and min(prev[7]) > 0 and -24 < row[6][0] < -20
                and row[8][0] == 80 and row[0] == 18 and prev[0] == 2
                and -55.2 < row[6][2] < -55 and guest_westbound(t, row, frames)):
            seen.setdefault("p1_press", dict(tick=t, lead_x=round(x-row[6][0], 2),
                                              guardian_x=round(row[5][0], 2)))
        if row[7][0] < prev[7][0] and row[8][0] in (127, 128):
            seen.setdefault("p1_hurt", dict(tick=t, clip=row[8][0], z=round(row[6][2], 2)))
        if west_run(row) and west_run(prev) and y <= -30 < prev[4][1] < y+.2:
            seen.setdefault("p2_at_y_minus_30", dict(tick=t, x=round(x, 2), keys=row[1]))
        if (-51 < x < -44 and -59 < y < -56 and -55.35 < prev[4][2] < -55
                and row[8][1] == 4 and .3 < z-prev[4][2] < .6 and guest_spring_rise(frames, t, 32)):
            seen["p2_spring_lift"] = t
    return seen or None


def western_return(frames, hits):
    """Report observed milestones after the western shot, even on a failed attempt."""
    west = next((h for h in hits if h["actor"] == 16 and h["after"] == 19), None)
    if not west:
        return None
    result = {}
    for seat, pos in ((0, 6), (1, 4)):
        seen = {}
        result["P%d" % (seat+1)] = seen
        for t in sorted(k for k in frames if k >= west["fall"]):
            row = frames[t]
            if len(row) < 9:
                continue
            x, y, z = row[pos]
            clip = row[8][seat]
            if row[7][seat] <= 0:
                seen["zero_hp"] = t
                break
            if clip == 143:
                seen["clip_143"] = t
                break
            if x < -20 and y < -40 and z > -49 and row[seat] == 18:
                seen.setdefault("turn", t)
            if "turn" in seen and clip in (21, 22, 24, 209, 210) and z > -49:
                seen.setdefault("glide", t)
            if t > west["tick"] and -55.3 < z < -54.9 and y < -60:
                seen.setdefault("south_floor", t)
            if seat == 0 and row[0] == 0 and regroup(row, 2) == 0:
                seen.setdefault("regroup", dict(tick=t, hp=row[7][0]))
            if x > 0 and y < -75:
                seen.setdefault("south_bend", t)
            if (seat == 1 and 34 <= x < 34.2 and y < -80 and -55.3 < z < -54.9
                    and return_motion(t, row, frames, 0) and frames[t-1][4][0] < 34):
                seen.setdefault("runway", dict(tick=t, y=round(y, 2)))
            if (seat == 1 and 36 < x < 42 and -16 < y < -12 and clip == 4
                    and -55.2 < z < -54.5 and guest_spring_rise(frames, t, 19)):
                seen.setdefault("east_lift", t)
            if x > 20 and y > -40 and row[seat] & probe.SPACE:
                seen.setdefault("east_fire_request", t)
    return result


def lower_progress(world, start, end):
    """Measure live host motion, not requested masks or distances to cameras."""
    result = {"P1": {}, "P2": {}}
    previous = {}
    footing = {}
    parts = {}
    stamp = None
    for line in world:
        kind, raw_tick, *fields = line.split()
        tick = int(raw_tick)
        if tick < start:
            continue
        if tick > end:
            break
        if stamp != tick:
            stamp = tick
            parts.clear()
        if kind in ("KEYS", "STATE", "SCENE", "EGATE", "LIFE", "OWNERS", "CELLS"):
            if kind in parts:
                raise ValueError(f"Duplicate {kind} during Guardian descent")
            parts[kind] = fields
        if (kind != "WORLD" or parts.get("STATE", [])[3:4] != ["1"]
                or not all(k in parts for k in ("SCENE", "EGATE", "OWNERS", "LIFE"))
                or fields[3:4] != ["0"] or int(fields[2]) != len(fields)-4):
            continue
        for i, label in enumerate(("P1", "P2")):
            seen = result[label]
            if (parts["SCENE"] != ["0"] or parts["EGATE"] != ["0"]
                    or parts["OWNERS"][i] != str(i+1) or int(parts["LIFE"][0]) & (1 << i)
                    or int(fields[i]) <= 0):
                continue
            pose = tuple(map(float, parts["STATE"][4*i:4*i+3]))
            keys = parts.get("KEYS", [])
            clip = int(keys[8+i]) >> 16 if len(keys) >= 10 else None
            if clip == 143:
                continue
            if len(parts.get("CELLS", [])) == 45 and int(parts["CELLS"][34]) & 64:
                seen.setdefault("grapple_bit", tick)
            if clip in (65, 66):
                seen.setdefault("swing_clip", tick)
            if -36 < pose[2] < -29 and 1 < pose[0] < 43 and -43 < pose[1] < -20:
                seen.setdefault("bridge_height", tick)
            if len(keys) >= 2 and int(keys[i]) & 15 in COMPASS:
                seen.setdefault("first_direction", tick)
                if (i in previous and previous[i][0] == tick-1
                        and .02 < math.dist(previous[i][1][:2], pose[:2]) < .2):
                    seen.setdefault("moving_under_input", tick)
                previous[i] = tick, pose
            seen["min_z"] = min(seen.get("min_z", pose[2]), pose[2])
            if inside(pose, SHAFT):
                seen.setdefault("shaft_bounds", tick)
            if inside(pose, LOWER):
                seen.setdefault("lower_bounds", tick)
                # A bounds crossing can be a fall. Report a sustained
                # floor-height run/landing clip separately from playback.
                if (-91.5 < pose[2] < -91.2 and clip in (2, 3, 123, 124, 215)
                        and math.dist(pose[:2], OUTRO) < 10):
                    last, z, count = footing.get(i, (None, None, 0))
                    if last != tick-1 or abs(pose[2]-z) >= .02:
                        z, count = pose[2], 0
                    footing[i] = tick, z, count+1
                    if count+1 >= 4:
                        seen.setdefault("lower_stable_clip", tick)
        parts.clear()
    return result


def handback(folder, world, hits, ending):
    """Cross-check the native visit, 1159, live fighters and lower playback."""
    # guardian_progress uses this module's deactivation verifier.
    from campaign import guardian_progress

    report = dict(terminal=None, release=None, playback=None, scripted_exit=False,
                  spectator_return=None)
    if not ending["positive_hp_removal"]:
        return report
    try:
        native = guardian_progress.inspect(folder)
        post = native["aftermath"]
        if (not post["script_finished"] or post["deactivated"] != ending["positive_hp_removal"]
                or any([h[k] for h in hits] != [h[k] for h in native["confirmed_hits"]]
                       for k in ("tick", "life", "owner", "before", "after", "maximum"))):
            raise ValueError("Host and peer Guardian reactions disagree")
        if post.get("control_stop"):
            with world.open() as stream:
                report["approach"] = lower_progress(stream, post["control_stop"], native["final"]["last"])
        report.update(terminal=native["terminal"], release=native["release"],
                      playback=post["playback"], scripted_exit=post["scripted_exit"],
                      control_stop=post.get("control_stop"), first_published=post["first_published"],
                      controller_edges=post.get("controller_edges", []),
                      cinematic_actor=post.get("cinematic_actor", []))
    except (OSError, ValueError, KeyError, IndexError) as exc:
        report["audit_error"] = str(exc)
    # A solo release can precede a return, but only the separate native
    # placement, owner and health audit can establish one for the other seat.
    release = report["release"]
    if release and release["fighters"] in (1, 2):
        seat = 2 if release["fighters"] == 1 else 1
        try:
            checked = guardian_progress.inspect(folder, seat)
            if checked["verified_spectator_return"]:
                report["spectator_return"] = checked["spectator"]
        except (OSError, ValueError, KeyError, IndexError) as exc:
            report["spectator_error"] = str(exc)
    return report


def party_transfer(visit, destination, ending, arrivals, world, calls, hits, *, include_staged=False):
    """Prove a natural map transfer separately from damage, kills or token release."""
    boundary = visit["boundary"] or {}
    removed = ending["positive_hp_removal"]
    bits = visit["controller_bits"]
    identity = DESTINATIONS.get(destination.lower())
    if (not removed or len(hits) != 3 or len(bits) != 1 or visit["retired"] or boundary.get("event") != "EXIT"
            or not identity or boundary["target"].lower() != destination.lower()
            or not removed <= bits[0]["frame"] <= boundary["tick"]):
        return None
    end = boundary["tick"]
    requests = [r for r in map(str.split, calls)
                if len(r) == 6 and r[:2] == ["Helic_30", str(end)] and r[5] == "-1"
                and r[4] in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave")]
    if len(requests) != 1 or not requests[0][2].isdigit() or int(requests[0][2]) <= 0:
        return None
    if destination.lower() == "poloc_30" and requests[0][2:5] != ["27", "1", "eProc_ChangeMap"]:
        return None
    arrival = str(end+1)
    if (len(arrivals) != 2 or not arrivals[0].get(arrival)
            or arrivals[0][arrival] != arrivals[1].get(arrival)):
        return None
    # Verify both original owners and the living party from the opening
    # tick through the first native WORLD on the next map.
    frames = {}
    destination_world = None
    staged = False
    for line in world:
        parts = line.split()
        if not parts or parts[0] not in ("OWNERS", "WORLD", "STATE", "LIFE", "MAXHP", "KEYS"):
            continue
        if len(parts) < 2:
            return None
        tick = int(parts[1])
        if tick > end+1:
            break
        if tick < 1:
            continue
        sample = frames.setdefault(tick, {})
        if parts[0] in sample:
            return None
        if parts[0] == "WORLD":
            if len(parts) < 6 or int(parts[4]) != len(parts)-6:
                return None
            bodies = [body for body in map(lambda obj: obj.split(","), parts[6:])
                      if body[:3] == ["14", "garde_tfeu", "STN_fayagwod"] and len(body) >= 6
                      and int(body[3]) & 4 and not int(body[3]) & 1]
            if hits[0]["tick"] <= tick < removed:
                latest = next(h for h in reversed(hits) if h["tick"] <= tick)
                if len(bodies) != 1 or bodies[0][4:6] != [str(latest["after"]), "45"]:
                    return None
            elif tick >= removed and bodies:
                return None
            if tick == end+1:
                destination_world = parts[2:]
            sample["WORLD"] = parts[2:6]
        else:
            sample[parts[0]] = parts[2:]
    for tick in range(1, end+2):
        sample = frames.get(tick, {})
        hp = sample.get("WORLD", [])
        if (sample.get("OWNERS") != ["1","2","0","0"]
                or len(sample.get("STATE", [])) != 7
                or sample.get("STATE", [])[3:4] != ["1"]
                or sample.get("LIFE", [])[:1] != ["0"]
                or len(hp) != 4 or hp[3] != "0"):
            return None
        if min(map(int, hp[:2])) <= 0:
            # A native map-screen cast can replace both heroes with
            # 0/0 placeholders. Record the arrival separately. It cannot
            # establish a pair of playable survivors on the destination.
            if (not include_staged or tick != end+1 or hp[:2] != ["0","0"]
                    or sample.get("MAXHP") != ["0","0"]):
                return None
            staged = True
    received = arrivals[0][arrival]
    if not isinstance(received, list):
        return None
    if destination.lower() == "poloc_30":
        if received[6:] == [list(POLOC_CAST)]:
            identity = POLOC_CAST
        elif received[6:] != [list(identity)]:
            return None
        received = received[:6]
    if len(received) != 6 or not destination_world:
        return None
    # Read the actual destination actor. Its HP can be 0/0 during playback;
    # the players' HP comes only from the host WORLD header above.
    markers = [entry.split(",") for entry in destination_world[4:]
               if entry.split(",", 1)[0] == identity[0]]
    if len(markers) != 1 or tuple(markers[0][:3]) != identity or len(markers[0]) < 9:
        return None
    marker = markers[0]
    first = frames[end+1]
    if ("KEYS" in first and list(map(int, first["KEYS"][:2])) != received[:2] or
            list(map(int, marker[4:6])) != received[2:4] or
            list(map(float, first["STATE"][4:7])) != received[4] or
            list(map(float, marker[6:9])) != received[5]):
        return None
    result = dict(exit_tick=end, actor=int(requests[0][2]), arrival_tick=end+1, destination=destination)
    if staged:
        result["staged_arrival"] = True
    return result


def replay(folder, measured=False):
    peers = read_peers(folder / "peers.json")
    proof = probe.guardian_track_evidence(folder, peers, loop=True)
    hits = proof["guardian_hits"]
    common = {t: row for t, row in peers[0].items() if t in peers[1] and row == peers[1][t]
              and (not proof["boundary"] or t <= proof["boundary"]["tick"])}
    if not common:
        raise ValueError("No matching first-visit guardian samples")
    hp_samples = sum(len(row) >= 8 for row in common.values())
    if measured:
        paths = sorted(folder.glob("*.trace"))
        path = paths[0]
        # Rotated captures can reuse tick numbers after a wipe. Never
        # borrow impacts from a later visit or a stale session-wide log.
        log = path.with_suffix(".impact.log") if any(folder.glob("*.impact.log")) else folder / "impact.log"
        records = log.read_text().splitlines() if log.is_file() else []
        credited = credited_drops(hits, records)
        visit = probe.parse_trace(path.read_bytes())[0]
        worlds = list(folder.glob("*.world.log"))
        with path.with_suffix(".trace.ai").open() as calls:
            if len(worlds)==1:
                with worlds[0].open() as stream:
                    ending = scripted_ending(hits, visit, calls, stream)
            else:
                ending = scripted_ending(hits, visit, calls)
        third = three_credited_hits(hits, credited)
        post = handback(folder, worlds[0], hits, ending) if third and len(worlds) == 1 else None
        transfer = None
        staged = None
        arrivals = folder / "guardian-arrivals.json"
        if (post and post["release"] and post["scripted_exit"]
                and post["release"]["frame"] <= post["playback"]["frame"]
                and len(paths) >= 2 and arrivals.is_file()):
            dest = probe.parse_trace(paths[1].read_bytes())
            if (len(dest) == 1 and dest[0]["level"].lower() == "poloc_30"
                    and paths[1].read_bytes().splitlines()[0].lower()
                    == b"visit 1 " + dest[0]["level"].lower().encode("ascii")):
                with worlds[0].open() as stream, path.with_suffix(".trace.ai").open() as calls:
                    transfer = party_transfer(visit, dest[0]["level"], ending,
                                               read_peers(arrivals, arrivals=True), stream, calls, hits,
                                              include_staged=True)
                    if transfer and transfer.get("staged_arrival"):
                        staged, transfer = transfer, None
        pauses = sorted(t for t, row in common.items() if 2320 <= t < 2375 and row[0] == JUMP)
        landings = [t for t, row in common.items() if 2450 <= t <= 2600
                    and len(row) >= 8 and -16 < row[6][0] < -11 and -55.3 < row[6][2] < -54.9
                    and row[7][0] > 0 and row[6][1] > 0]
        return dict(capture=folder.name, opening_gap=opening_progress(common), crossing=observed(common),
                    common_ticks=len(common), last_common_tick=max(common),
                    party_hp_ticks=hp_samples, boundary=proof["boundary"],
                    north_pause_ticks=len(pauses), north_landing=min(landings, default=None),
                    p2_north=north_guest(common),
                    west_approach=west_approach(common),
                    western_return=western_return(common, hits),
                    scripted_ending=ending, handback=post,
                    credited_drops=credited, three_credited_hits=third, party_transfer=transfer,
                    staged_transfer=staged,
                    guardian_hits=[(h["actor"], h["tick"], h["after"]) for h in hits],
                    recorded_two_hits=proof["passed"])
    if not hp_samples:
        raise ValueError("Missing recorded party HP for the P1 fireball window; use --observed")
    if not hits or hits[0]["actor"] != 17 or not hits[0]["damage_branch"] or (
            hits[0]["before"], hits[0]["after"], hits[0]["maximum"]) != (45, 32, 45):
        raise ValueError("Need the original eastern 45-to-32 guardian hit")
    contacts = {int(r[2]) for r in map(str.split, (folder / "incoming.log").read_text().splitlines())
                if len(r) == 11 and r[:2] == ["INCOMING", "Helic_30"] and r[3:5] == ["1", "10"]
                and r[6:] == ["boule_feu", "Alw_Feu_model", "0", "0", "1"]
                and 1350 <= int(r[2]) <= 1450}
    for contact in sorted(contacts):
        for hurt in (contact + 1, contact + 2):
            if len(common.get(contact, ())) < 8 or len(common.get(hurt, ())) < 8:
                continue
            hp = common[contact][7]
            if hp[0] - common[hurt][7][0] != 3 or hp[1] != common[hurt][7][1]:
                continue
            return dict(capture=folder.name, east_hit=hits[0]["tick"],
                        recorded_two_hits=proof["passed"], recorded_p1_hurt=hurt,
                        proposed=window(common, contact))
    raise ValueError("Missing P1 fireball contact followed by a three-HP drop")


class PursuitClock:
    """Visit-relative pilot history. Journal, capture and proof ticks stay absolute."""
    def __init__(self):
        self.last = self.base = 0
        self.rows = {}

    def update(self, tick, frames):
        # A same-map wipe keeps the network LEVEL and may be delivered
        # in a batch. Process each completed P2 sample once, even when
        # controls woke several ticks later.
        pending = []
        for t in reversed(frames):
            if t <= self.last:
                break
            if t <= tick:
                pending.append(t)
        for t in reversed(pending):
            row, prev = frames[t], frames.get(t-1)
            if (prev and len(prev) >= 8 and prev[3] == 45 and max(prev[7]) == 0
                    and len(row) >= 9 and tuple(row[2:4]) == (0, 0)
                    and min(row[7]) > 0 and tuple(row[8]) == (105, 105)
                    and all(math.dist(row[pos], (-27.29, -79.79, -55.10)) < .2
                            for pos in (4, 6))):
                self.base = t-1
                self.rows.clear()
            self.rows[t-self.base] = row
            self.last = t
        return tick-self.base, self.rows


def trial(args):
    """Keep the original probe's two-hit verdict independent of the extended checks."""
    captures = []
    arrivals = [{}, {}]
    motion = {}
    pursuit = PursuitClock()
    receiver = probe.receive
    sample = probe.sample
    budget = EXIT_BUDGET if args.require_exit else 5400
    timing = args.north_timing or "glide"

    async def receive(client, frames, identity, other, **kwargs):
        if args.extended and identity == probe.TARGETS["Helic_30"]:
            other = arrivals[client.slot-1]
            if client.slot == 2:
                # The probe drives both seats from P2. Subscribe only after
                # combat and keep fresh poses even when #14 goes off sector.
                source = client
                parts = {}
                stamp = None
                cells_requested = False
                checked = recover_until = 0

                async def read():
                    nonlocal stamp, cells_requested, checked, recover_until
                    # The preceding WORLD has now passed the original
                    # receiver's full-sample checks. Preserve clean cadence;
                    # wake early only through an interrupted opening jump.
                    t = next(reversed(frames), 0)
                    last = frames.get(t)
                    if (last and len(last) >= 9 and kwargs.get("updated") is not None
                            and checked < t < 2150):
                        checked = t
                        if any(not last[i] and last[8][i] in (80, 81, 82) for i in (0, 1)):
                            recover_until = t+105
                        if t <= recover_until:
                            kwargs["updated"].set()
                    line = await source.receive()
                    if last and tuple(last[2:4]) == (6, 45):
                        if stamp is None:
                            source.writer.write(b"SCENES\nGATES\n")
                        kind, t, *values = line.split()
                        if stamp != t:
                            stamp = t
                            parts.clear()
                        parts[kind] = values
                        if kind == "WORLD":
                            # A culled or absent anchor must not put a real
                            # post-fight run back on the legacy rim heading.
                            if not cells_requested and (
                                    any(s.startswith("23,Lums,BNT_grappinable,") for s in values[4:])
                                    or any(s.startswith("14,garde_tfeu,STN_fayagwod,") for s in values[4:])
                                    and motion):
                                source.writer.write(b"CELLS\n")
                                cells_requested = True
                            pose = descent_sample(parts)
                            if pose and len(pose) < 12 and cells_requested:
                                pose += (None, False, 0)
                            motion[int(t)] = pose
                            if kwargs.get("updated") is not None:
                                kwargs["updated"].set()
                    return line

                client = SimpleNamespace(receive=read)
        return await receiver(client, frames, identity, other, **kwargs)

    def session_args(**kwargs):
        if args.extended and kwargs.get("level") == "Helic_30" and kwargs.get("frames") == 3600:
            captures.append(Path(kwargs["trace_dir"]))
            kwargs["frames"] = budget
        return SimpleNamespace(**kwargs)

    def steer(tick, row, frames=None):
        # On the next map the guardian stream stops updating. Do not keep
        # refreshing a stale lower-room command on the heartbeat.
        if any(arrivals):
            return 0, 0
        if args.extended and frames:
            local, recent = pursuit.update(tick, frames)
        else:
            local, recent = tick, frames
        if args.extended and row and row[2] == 6:
            latest = next(reversed(motion), 0)
            if latest < tick or not frames:
                return 0, 0
            return lower_room(latest, motion[latest], frames, motion=motion)
        return dodge_loop(local, row, recent, north_timing=timing)

    # Give the additional frames their own wall time. Scope the change to
    # the probe's outer wait, leaving the heartbeat and teardown deadlines intact.
    clock = SimpleNamespace(**vars(asyncio))

    def wait_for(task, timeout):
        if args.extended and timeout == 140:
            timeout += (budget - 3600) // 60
        return asyncio.wait_for(task, timeout)

    clock.wait_for = wait_for
    error = None
    try:
        controller = steer if args.extended or args.north_timing else dodge_loop
        with patch.object(probe, "guardian_loop", controller), patch.object(
                sys, "argv", [sys.argv[0], "--guardian-loop", "--input-audit"]), patch.object(
                probe, "SimpleNamespace", session_args), patch.object(probe, "receive", receive), patch.object(
                probe, "asyncio", clock), patch.object(
                probe, "sample", lambda *a, **k: arrival_sample(sample, *a, **k)):
            code = probe.main()
    except (OSError, ValueError, RuntimeError, asyncio.TimeoutError) as exc:
        if not args.extended or len(captures) != 1:
            raise
        error = f"{type(exc).__name__}: {exc}"
        code = 1
    if not args.extended:
        return code
    if len(captures) != 1:
        raise ValueError("Missing or ambiguous extended guardian recording")
    folder, = captures
    # Persist both subscriptions before scoring, including empty and one-sided
    # recordings. A missing file must remain distinguishable from no arrival.
    with (folder / "guardian-arrivals.json").open("x") as output:
        json.dump(arrivals, output)
    try:
        report = replay(folder, measured=True)
    except (OSError, ValueError) as exc:
        report = dict(capture=folder.name, replay_error=str(exc))
    if error:
        report["probe_error"] = error
    criterion = "party_transfer" if args.require_exit else "three_credited_hits"
    report.update(frame_budget=budget, north_timing=timing, criterion=criterion, probe_exit_code=code,
                  arrival_samples=list(map(len, arrivals)),
                  passed=not code and bool(report.get(criterion)))
    with (folder / "guardian-route.json").open("x") as output:
        json.dump(report, output, indent=2)
    print(json.dumps(report), flush=True)
    return code or int(not report["passed"])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path, nargs="*")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--trial", action="store_true", help="Run the audited two-peer loopback probe")
    parser.add_argument("--north-timing", choices=("glide", "early"),
                        help="With --trial, correct P2 drift during the glide (default) or earlier on the runway")
    parser.add_argument("--extended", action="store_true", help="With --trial, continue to 5400 frames and check for a third credited hit")
    parser.add_argument("--require-exit", action="store_true",
                        help="Require native release, lower playback and living two-peer transfer to Poloc_30")
    mode.add_argument("--observed", action="store_true", help="Report recorded crossing and damage only")
    args = parser.parse_args(argv)
    if args.trial == bool(args.captures):
        parser.error("Provide recorded folders or --trial alone")
    if args.extended and not args.trial:
        parser.error("--extended requires --trial")
    if args.north_timing and not args.trial:
        parser.error("--north-timing requires --trial")
    if args.require_exit and not (args.extended or args.observed):
        parser.error("--require-exit requires --trial --extended or --observed")
    if args.trial:
        try:
            return trial(args)
        except (OSError, ValueError, RuntimeError, asyncio.TimeoutError) as exc:
            print(f"Guardian trial: {type(exc).__name__}: {exc}", file=sys.stderr)
            return 1
    missing = False
    for folder in args.captures:
        try:
            report = replay(folder, measured=args.observed)
        except (OSError, ValueError) as exc:
            print(f"{folder}: {exc}", file=sys.stderr)
            missing = True
            continue
        print(json.dumps(report))
        missing |= args.require_exit and not report["party_transfer"]
    return int(missing)


if __name__ == "__main__":
    raise SystemExit(main())
