"""Private four-peer Plum_10 spawn fruit diagnostic. Only --record launches.

python -B -m qa.plum_ride --record --toss forward --steer all
python -B -m qa.plum_ride --record --toss vertical --jump-delay 12
python -B -m qa.plum_ride --capture buildlogs/evidence/diagnostic-plum-ride-...

Each arm starts fresh. P1 catches, tosses and follows #119. Only after P1
lands do the arms differ: idle, aim against +Y and fire, reverse, or give
that pulse to P2 alone. A completed trial measures motion; compare against
idle before attributing a turn to input. No campaign or earned-route credit.
"""
import argparse
import asyncio
from functools import partial
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from qa import mask_profiles, temple_route as transport
from qa.astro_route import mailboxes
from qa.grapple_script import ROOT, matches, require
from qa.parallel_live import HOST, host_hash
from qa.projectile_heading import facing
from qa.rodeo_mushroom import rider_mask
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows


MAP = "Plum_10"
WATCH = "1,119,120,193,204,205,210,223"
AXIS = 49153  # camera down (0,-1): Up heads directly down the +Y chute
UP, DOWN, LEFT, RIGHT, JUMP, FIRE = 1, 2, 4, 8, 16, 32
TOSS = {"forward": FIRE, "vertical": JUMP}
ARMS = {"neutral": (0, 0), "downhill": (1, DOWN), "reverse": (1, UP), "p2": (2, DOWN)}
SPAWN = (-279.26, -277.78, 55.06)
ROLL = (-285.604, -300.105, 55.807)
TICKS = 720
MARKER = "DIAGNOSTIC-DIRECT.txt"


def layout():
    data = mask_profiles.image(mask_profiles.levels(), MAP)
    require(struct.unpack_from("<3I", data, 0x19509) == (14, 15, 118), "Wrong #119")
    # r17: literal P1 hierarchy, state and sighting operands in M1/I10.
    hero = (23, 0x1A22D0)
    matches(data, 0x197B77, hero, (1, 104), (0, 11))
    matches(data, 0x19660B, hero, (1, 78))
    matches(data, 0x196693, hero, (3, 163))


def fruit(frame):
    for token in frame["WORLD"][4:]:
        if token.startswith("119,"):
            fields = token.split(",")
            if fields[1:3] == ["prune", "BNT_ThePrune"] and int(fields[3]) & 0x17 == 6:
                return tuple(map(float, fields[6:9]))
    return None


def clip(frame):
    return int(frame["KEYS"][8]) >> 16


def follow(hero, now, prior):
    # Three ticks per sample. Lead by two more samples; brake over the cap.
    dx, dy = (q + 2*(q-p) - x for x, q, p in zip(hero[:2], now, prior))
    if math.hypot(dx, dy) < .45:
        return 0
    return ((RIGHT if dx > 0 else LEFT) if abs(dx) > .4*abs(dy) else 0) | (
        (UP if dy > 0 else DOWN) if abs(dy) > .4*abs(dx) else 0)


class Pilot:
    """Uses only this socket's completed bundles. Replay with the same cadence."""

    def __init__(self, seat, *, toss="forward", arm="downhill", delay=0, ticks=TICKS):
        self.seat, self.toss, self.arm = seat, toss, arm
        self.delay, self.ticks = delay, ticks
        self.events = {}
        self.prev = None

    def summary(self):
        return self.events

    def command(self, t, frame):
        e = self.events
        if self.seat > 2 or self.seat == 2 and self.arm != "p2":
            return 0
        q = fruit(frame)
        p = pose(frame)[0]
        prev, self.prev = self.prev or q, q
        if (not q or t >= self.ticks-18 or frame["WORLD"][3] != "0"
                or frame["SCENE"] != ["0"] or frame["EGATE"] != ["0"]
                or int(frame["LIFE"][0]) or min(hp(frame)[:4]) <= 0):
            return 0
        riders = rider_mask(frame, 119)
        gap = math.dist(p[:2], q[:2])
        dz = q[2]-p[2]
        # ability-jdg0ie44: 134 (taking) -> 89 (carrying), platform
        # disappears under the hero. Neither clip alone proves a catch.
        if "ready" not in e:
            if riders is None and gap < 1 and 1 < dz < 2.5:
                if clip(frame) == 134:
                    e.setdefault("take", t)
                if clip(frame) == 89 and "take" in e:
                    e["ready"] = t
            if "ready" not in e:
                return 0
        if "tap" not in e:
            if riders is not None or gap > 1 or dz < .8:
                return 0
            if t-e["ready"] < 9:
                return UP if self.seat == 1 else 0
            e["tap"] = t
        age = t-e["tap"]
        if age < 6:
            return (UP | TOSS[self.toss]) if self.seat == 1 else 0
        if "free" not in e:
            if riders != 0 or (gap < 1 and dz < 2.25):
                return 0
            e["free"] = t
        if riders == 1:
            e.setdefault("aboard", t)
            driver, direction = ARMS[self.arm]
            # Start aiming only after settling. A moving Z is a cue, not
            # evidence of the fruit's ground predicate (see .trace.ai).
            if t-e["aboard"] < 9:
                return 0
            e.setdefault("aim", t)
            if 15 <= t-e["aim"] < 60 and abs(q[2]-prev[2]) > .05:
                e.setdefault("pulse", t)
            if self.seat != driver:
                return 0
            if "pulse" not in e:
                return direction if t-e["aim"] < 60 else 0
            return direction | FIRE if t-e["pulse"] < 9 else 0
        if "aboard" in e or riders != 0 or gap > 50 or t-e["free"] > 180:
            return 0
        if self.seat != 1:
            return 0
        key = follow(p, q, prev)
        # The throw and approach jump must have independent rising edges.
        if age >= 12 and t-e["free"] >= self.delay:
            e.setdefault("jump", t)
            if t-e["jump"] < 15:
                key |= JUMP
        return key


def pilot(plan, arm):
    return partial(Pilot, toss=plan["toss"], arm=arm, delay=plan["jump_delay"], ticks=plan["ticks"])


def settings(ticks, toss, steer, jump_delay):
    require(type(ticks) is int and 300 <= ticks <= 2400 and toss in TOSS
            and steer in (*ARMS, "all") and type(jump_delay) is int and 0 <= jump_delay <= 90,
            "Use 300..2400 ticks and 0..90 jump delay")
    return dict(diagnostic="plum-ride", mode="direct", level=MAP, players=4, axis=AXIS, watch=WATCH,
                sna=mask_profiles.DIGESTS[MAP], ticks=ticks, toss=toss, steer=steer, jump_delay=jump_delay)


def arms(plan):
    return tuple(ARMS) if plan["steer"] == "all" else (plan["steer"],)


def record(ticks=TICKS, toss="forward", steer="downhill", jump_delay=0):
    plan = settings(ticks, toss, steer, jump_delay)
    layout()
    plan["host"] = host_hash(HOST)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(prefix="diagnostic-plum-ride-", dir=base))
    print("Evidence", root, flush=True)
    (root/MARKER).write_text("Private Plum_10 spawn diagnostic. No campaign credit.\n")
    (root/"route.json").write_text(json.dumps(plan, indent=2))
    clean = {k: v for k, v in os.environ.items()
             if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    for arm in arms(plan):
        folder = root/arm
        folder.mkdir()
        with tempfile.TemporaryDirectory(prefix="oso-plum-") as tmp:
            work = Path(tmp)
            env = dict(clean, OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH=WATCH,
                       OSO_INPUT_AUDIT=str(folder), OSO_WATER_TRACE="1", OSO_MAP_LOG="1",
                       OSO_ENTRY_TRACE="1", OSO_PASSENGER_LOG=str(folder/"support.log"))
            try:
                # Reuse the claimed INPUTT transport and its independent
                # replay below. Only the Python harness map/axis are global.
                with patch.dict(os.environ, env, clear=True), patch.multiple(transport, MAP=MAP, AXIS=AXIS):
                    run = transport.session(work, folder, ticks, pilot_type=pilot(plan, arm))
                    asyncio.run(asyncio.wait_for(run, 120+ticks/15))
            finally:
                for name in ("game.log", "maps.txt", "entry-update.log", "checkpoint.log", "checkpoint.txt",
                             "checkpoint-state.bin", "checkpoint-state.entry", "checkpoint-state.log",
                             "transition.txt", "wipe.txt", "campaign-rules-error.txt"):
                    if (work/name).is_file():
                        shutil.copyfile(work/name, folder/name)
                if (work/"world.txt").exists() and not list(folder.glob("*.world.log")):
                    shutil.copyfile(work/"world.txt", folder/"partial.world.log")
        require(host_hash(HOST) == plan["host"], "Host changed during probe")
    return root


def spans(times):
    intervals = []
    for t in times:
        if not intervals or t > intervals[-1][1]+1:
            intervals.append([t, t])
        else:
            intervals[-1][1] = t
    return intervals


def native(trace, frames, result):
    clock = {}
    for row in rows(trace.with_suffix(".interaction.log")):
        if row[0] == "LEVEL":
            _, wire, local, level = row
            require(level == MAP and int(wire) == len(clock)+1 and int(local) not in clock,
                    "Broken native clock")
            clock[int(local)] = int(wire)
    require(len(clock) == len(frames) and list(clock) == sorted(clock), "Missing native frames")
    ids = {1: (0, 0), 119: (14, 15), 210: (30, 39)}
    edges = result["edges"] = {uid: [] for uid in ids}
    log = rows(trace)
    require(next(log, None) == ["VISIT", "1", MAP], "Wrong visit")
    for row in log:
        require(row[0] == "EDGE" and row[2] == MAP, "Mixed, forced or interrupted visit")
        uid, family, model, reflex, old, new = map(int, row[3:])
        if uid in ids:
            require((family, model) == ids[uid], f"Wrong native #{uid}")
            edges[uid].append((clock[int(row[1])], reflex, old, new))
    calls = dict(pressed=[], hierarchy=[], air=[], propose_xy=[])
    watched = {("119", "eCond_HierIsSonOfActor", "1"): "hierarchy",
               ("119", "eCond_CollideWithGround", "0"): "air",
               ("119", "eProc_ProposeAbsoluteSpeedXY", "-1"): "propose_xy",
               ("1", "eCond_JustPressedBut", "1"): "pressed"}
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        require(level == MAP and not node.startswith(("eProc_SetMainActor", "eProc_ChangeMap")),
                "Foreign AI or map/actor change")
        t = clock.get(int(local))
        key = watched.get((actor, node, value))
        if key and t:
            calls[key].append(t)
    result["ai"] = {key: spans(times) for key, times in calls.items()}
    # SUPPORT is a sector observation, not a per-frame contract. Keep its
    # seat and contact flags separate from the authoritative PLATFORM bits.
    support = trace.parent/"support.log"
    contacts = {s: [] for s in SEATS}
    if support.exists():
        for r in rows(support):
            if r[0] == "SUPPORT" and r[2:4] == ["0", "119"] and int(r[1]) in clock:
                contacts[int(r[4])].append((clock[int(r[1])], int(r[6])))
    result["support"] = {s: dict(ticks=spans(t for t, _ in data), flags=changes(data))
                         for s, data in contacts.items()}
    ground = {}
    for r in rows(trace.with_suffix(".life.log")):
        if r[0] == "WATER1" and r[2] == "1":
            t = int(r[1])
            require(t not in ground and len(r) == 10 and r[6] in ("0", "1"), "Bad P1 ground sample")
            ground[t] = int(r[6])
        require(r[0] not in ("DEATH", "UNOWNED", "WIPE"), "Native life interrupted")
    result["ground"] = changes(ground.items())
    return ground


def controls(trace, frames, result):
    owners = frames[1]["OWNERS"]
    require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0, "Invalid owners")
    for t, f in frames.items():
        require(f["OWNERS"] == owners and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["LIFE"] == ["0"]*5 and min(hp(f)[:4]) > 0 and f["WORLD"][3] == "0",
                f"Changed lease, lost life or partial WORLD at {t}")
        require("CELLS" in f and not int(f["CELLS"][34]) & 0x01000000, "Missing cells or mask 2 set")
    folder = trace.parent
    polls = mailboxes(folder, len(frames))
    commits = transport.relay_samples(folder, owners)
    with patch.multiple(transport, MAP=MAP, AXIS=AXIS):
        for s in SEATS:
            transport.peer_check(folder, s, frames, polls, commits, pilot_type=pilot(result, result["arm"]))
    result["peer_agreement"] = True
    leases = result["actor_leases"] = {}
    axes, moves = set(), set()
    for channel, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        for r in rows(trace.with_suffix(f".{channel}.log")):
            if r[0] != tag:
                continue
            t, seat, lease = map(int, r[1:4])
            if not 60 <= t <= len(frames):
                continue
            require(r[4] == MAP and seat in SEATS and lease > 0 and leases.setdefault(seat, lease) == lease,
                    f"Wrong native P{seat} lease at {t}")
            i = seat-1
            key = int(r[5])
            if tag == "MOVE1":
                require(seat != 1 and (t, seat) not in moves and key == int(r[7]) == int(frames[t]["KEYS"][i])
                        and not key & ~int(r[6]), f"Unmatched P{seat} movement at {t}")
                moves.add((t, seat))
            elif key & 15:
                require(int(r[8]) == AXIS and math.dist(tuple(map(float, r[9:])), (0, -1)) < .001
                        and r[6] == owners[i] and int(r[7]) and any(
                            frames[u]["SAMPLES"][2*i:2*i+2] == r[6:8] and int(frames[u]["KEYS"][i]) == key
                            for u in (t-1, t, t+1) if u in frames), f"Unbound P{seat} axis at {t}")
                axes.add((t, seat))
    result["heading_ticks"] = {s: sum(seat == s for t, seat in axes) for s in SEATS}
    require(len(moves) == (len(frames)-59)*3 and len(set(leases.values())) == 4, "Missing movement/leases")
    return axes


def velocity(points, a, b):
    return [round((v-u)/(b-a), 5) for u, v in zip(points[a][:2], points[b][:2])]


def milestones(frames, points, masks, ground, result):
    hero, plum = result["edges"][1], result["edges"][119]
    caught = next((t for t, r, a, b in hero if (r, a, b) == (0, 2, 29)), None)
    held = next((t for t, r, a, b in plum if (r, a, b) == (0, 10, 3)), None)
    require(caught and held and caught <= held <= caught+2 and (caught, 1, 4, 13) in hero
            and (1, 0, 1, 10) in plum and (1, 1, 1, 5) in plum
            and (held, 1, 5, 3) in plum and points[held] and masks[held] is None
            and math.dist(points[held], pose(frames[held])[0]) < 2.6
            and all(f["KEYS"][:4] == ["0"]*4 for t, f in frames.items() if t <= held),
            "Missing neutral P1 catch and #119 I3/R3")
    result["catch"] = dict(hero=caught, fruit=held)
    e = result["pilot"]
    require(held <= e.get("take", 0) < e.get("ready", 0) < e.get("tap", 0), "No take -> carry -> tap")
    keys = {t: int(f["KEYS"][0]) for t, f in frames.items()}
    button = TOSS[result["toss"]]
    press = next((t for t, k in keys.items() if k & button), None)
    release = next((t for t, k in keys.items() if press and t > press and not k & button), None)
    require(press and release and e["tap"] < press <= e["tap"]+12 and release-press <= 15,
            "No applied toss press/release")
    result["toss_input"] = dict(press=press, release=release, facing=facing(int(frames[press]["KEYS"][4])))
    free = next((t for t, r, a, b in plum if t > held and not r and a == 3), None)
    require(free and press <= free <= press+72 and (free, 1, 3, 5) in plum
            and any((free, 0, 3, state) in plum for state in (5, 10))
            and free <= e.get("free", 0) <= free+18, "No native #119 release after toss")
    q = points[free]
    require(q and all(points[t] for t in range(free, free+10) if t in frames) and free+9 in frames,
            "Short fruit departure")
    delta = [round(v-u, 4) for u, v in zip(q, points[free+9])]
    result["departure"] = dict(tick=free, xyz=q, delta9=delta)
    require((delta[1] > .8 and delta[1] > abs(delta[0])) if button == FIRE else
            (delta[2] > .5 and math.hypot(*delta[:2]) < .6), "Wrong toss trajectory")
    jump = next((t for t, k in keys.items() if t > max(free, release) and k & JUMP and not keys[t-1] & JUMP), None)
    require(jump and e.get("jump", 0) < jump <= e.get("jump", 0)+12, "Missing separate approach jump")
    result["jump"] = jump
    land = next((t for t, mask in masks.items() if t > jump and mask == 1), None)
    require(land and land > jump+4 and masks[land-1] == 0
            and all(masks.get(t) == 1 and points.get(t) for t in range(land, land+12))
            and any(ground.get(t) == 1 for t in range(jump-3, jump+1))
            and any(ground.get(t) == 0 for t in range(jump, land))
            and any(not keys[t] & JUMP for t in range(jump+1, land+1))
            and max(pose(frames[t])[0][2] for t in range(jump, land)) > pose(frames[jump-1])[0][2]+.5
            and any(pose(frames[t])[0][2] > points[t][2]+1 for t in range(jump, land) if points[t]),
            "No sustained P1 landing on #119")
    # R1 is produced by oso_live_support only for matching hierarchy parent
    # and complex dynamics platform. Missing PLATFORM is never explicit R0.
    result["landing"] = dict(tick=land, hero=pose(frames[land])[0], fruit=points[land])
    start = e.get("pulse")
    driver, direction = ARMS[result["arm"]]
    require(start and start >= land+12, "No supported steering cue")
    i = driver-1 if driver else 0
    pulse = next((t for t, f in frames.items() if t > start and int(f["KEYS"][i]) & FIRE), None)
    if driver:
        require(pulse and pulse <= start+12 and int(frames[pulse]["KEYS"][i]) == direction | FIRE,
                "No applied steering pulse")
    else:
        require(not pulse, "Non-neutral control")
    at = pulse or start+1
    end = at+18
    require(end in frames and all(masks[t] == 1 and points[t] and math.dist(pose(frames[t])[0], points[t]) < 2.5
                                  for t in range(land, end+1)),
            "Lost P1 support during steering")
    require(all(f["KEYS"][:4] == ["0"]*4 for t, f in frames.items() if t >= end)
            and all(frames[t]["SCENE"] == frames[t]["EGATE"] == ["0"] and points[t]
                    and math.dist(pose(frames[t-1])[0], pose(frames[t])[0]) < 4
                    and math.dist(points[t-1], points[t]) < 4 for t in range(held+1, end+1)),
            "Unreleased input, gate or discontinuity")
    before, after = velocity(points, at-7, at-1), velocity(points, at+3, at+9)
    result["steering"] = dict(driver=driver, pulse=pulse, tick=at, through=end, xyz=points[at-1],
                              facing=facing(int(frames[at]["KEYS"][4+i])),
                              before_xy=before, after_xy=after,
                              delta_xy=[round(b-a, 5) for a, b in zip(before, after)],
                              airborne_test=any(a <= at+9 and b >= at for a, b in result["ai"]["air"]),
                              xy_proposal=any(a <= at+9 and b >= at for a, b in result["ai"]["propose_xy"]))
    require(any(a <= end and b >= land for a, b in result["ai"]["hierarchy"]),
            "Missing native #119 hierarchy acknowledgement")


ERRORS = (ValueError, KeyError, TypeError, IndexError, OSError, RuntimeError)


def trial(folder, plan, arm):
    result = dict(arm=arm, toss=plan["toss"], ticks=plan["ticks"], jump_delay=plan["jump_delay"],
                  errors=[], peer_agreement=False, passed=False)
    try:
        frames = host_frames(folder)
        points = {t: fruit(f) for t, f in frames.items()}
        masks = {t: rider_mask(f, 119) for t, f in frames.items()}
        bot = pilot(plan, arm)(1)
        for t in range(3, len(frames), 3):
            bot.command(t, frames[t])
        result.update(observed=len(frames), pilot=bot.summary(), riders=changes(masks.items()),
                      clips=changes((t, clip(f)) for t, f in frames.items()),
                      keys=changes((t, list(map(int, f["KEYS"][:4]))) for t, f in frames.items()),
                      owners=changes((t, f["OWNERS"]) for t, f in frames.items()),
                      gates=changes((t, (f["SCENE"][0], f["EGATE"][0], f["LIFE"][0])) for t, f in frames.items()),
                      absent=changes((t, not q) for t, q in points.items()),
                      truncated=[t for t, f in frames.items() if f["WORLD"][3] != "0"])
        if "free" in bot.events:
            result["closest_after_throw"] = min(
                ((round(math.dist(q, pose(frames[t])[0]), 3), t, q, pose(frames[t])[0])
                 for t, q in points.items() if q and t > bot.events["free"]), default=None)
        trace, = folder.glob("*.trace")
        ground = native(trace, frames, result)
        try:
            milestones(frames, points, masks, ground, result)
        except ERRORS as exc:
            result["errors"].append(str(exc))
        require(len(frames) == plan["ticks"] and math.dist(pose(frames[1])[0], SPAWN) < 1
                and points[1] and math.dist(points[1], ROLL) < .5, "Short capture or wrong spawn")
        cp = folder/"checkpoint.log"
        require(not (folder/"checkpoint-state.entry").exists() and not (folder/"entry-update.log").exists()
                and not (cp.exists() and any(r.startswith(("RESTORE", "ENTRY", "REVISIT")) or r.endswith(" TEST")
                                             for r in cp.read_text().splitlines())), "Restored or forced entry")
        axes = controls(trace, frames, result)
        if "steering" in result:
            driver, _ = ARMS[arm]
            at = result["steering"]["tick"]
            require(any(s == 1 and t < result["jump"] for t, s in axes)
                    and (not driver or any(s == driver and at-15 <= t <= at+9 for t, s in axes)),
                    "Missing native direction")
        result["passed"] = not result["errors"] and "steering" in result
    except ERRORS as exc:
        result["errors"].append(str(exc))
    return result


def inspect(root):
    root = Path(root)
    report = dict(scope="direct Plum_10 #119 diagnostic only", passed=False, trials={}, errors=[])
    try:
        plan = json.loads((root/"route.json").read_bytes())
        expected = settings(plan["ticks"], plan["toss"], plan["steer"], plan["jump_delay"])
        require((root/MARKER).is_file() and re.fullmatch("[0-9a-f]{64}", plan["host"])
                and plan == dict(expected, host=plan["host"]), "Invalid direct diagnostic manifest")
        report["host"] = plan["host"]
        for arm in arms(plan):
            r = report["trials"][arm] = trial(root/arm, plan, arm)
            report["errors"].extend(f"{arm}: {error}" for error in r["errors"])
        report["passed"] = all(r["passed"] for r in report["trials"].values())
        if plan["steer"] == "all" and report["trials"]["neutral"]["passed"]:
            baseline = report["trials"]["neutral"]["steering"]
            comparison = report["versus_idle"] = {}
            for arm, r in report["trials"].items():
                if arm != "neutral" and r["passed"]:
                    s = r["steering"]
                    comparison[arm] = dict(start_gap=math.dist(s["xyz"], baseline["xyz"]),
                                           initial_xy_gap=math.dist(s["before_xy"], baseline["before_xy"]),
                                           delta_xy=[round(a-b, 5) for a, b in zip(s["delta_xy"], baseline["delta_xy"])])
    except ERRORS as exc:
        report["errors"].append(str(exc))
    return report


def audit(root):
    report = inspect(root)
    require(report["passed"], "; ".join(report["errors"]))
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", "--audit", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--toss", choices=TOSS)
    cli.add_argument("--steer", choices=(*ARMS, "all"))
    cli.add_argument("--jump-delay", type=int)
    args = vars(cli.parse_args())
    recording, folder = args.pop("record"), args.pop("capture")
    options = {k: v for k, v in args.items() if v is not None}
    if folder and options:
        cli.error("Trial settings are for --record only")
    if recording:
        folder = record(**options)
    report = inspect(folder)
    text = json.dumps(report, indent=2, allow_nan=False)
    if recording:
        (folder/"result.json").write_text(text+"\n")
    print(text)
    if not report["passed"]:
        raise SystemExit(1)
