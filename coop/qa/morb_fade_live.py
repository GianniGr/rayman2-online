"""Morb_00 direct-start diagnostic. Only --record launches a loopback host.

python -B -m qa.morb_fade_live --record --gate 81 --ticks 7200
python -B -m qa.morb_fade_live --record --gate 81 --loss --ticks 14400
python -B -m qa.morb_fade_live --audit buildlogs/evidence/diagnostic-morb-fade-...

P3 runs the course. With --loss, close its claimed socket on the selected
native owner receipt. P2 starts on disappearance, even on a pre-recovery
build. A route miss, stranded I3 or uncommitted exit is diagnostic only.
"""
import argparse
import asyncio
from collections import Counter
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from abilities.early_route import COMPASS, FIRE, JUMP, UP
from campaign import morb_fade_profiles as retail
from campaign.compile_events import parse_trace, require
from net import checkpoints, host
from net.client import Client
from net.server import life_for_slot
from qa.astro_route import mailboxes
from qa.bonus_finish import applied, clocks
from qa.ending_handoff import committed, transfer
from qa.grapple_script import ROOT, read_level
from qa.learn30_exit import preserve
from qa.learn30_route import steer
from qa.parallel_live import HOST, host_hash
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows
from qa.temple_route import AXIS, relay_samples


MAP = "Morb_00"
REVISION = 2
MARKER = "DIAGNOSTIC-DIRECT.txt"
WATCH = "81,82,116,118,49,50,22,20"
GATES = {81: (24.49519, 40.29690, -47.07707), 82: (1.68876, 128.72401, -104.36655)}
OWNER, REARM, EXIT = "MORB_FADE_OWNER_SEAT", "MORB_FADE_REARM", "MORB_FADE_EXIT_SEAT"
START = 90
SUBSCRIBE = (b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\nEXTRA\n"
             b"KEYS\nHEALTH\nSCENES\nGATES\nHEADING\nCREDITS\nFLAGS\nCELLS\n")


def layout():
    base = retail.levels()
    data = read_level(base, retail.NAME, {retail.NAME: retail.SHA256})
    retail.verify(data, retail.hero_ref(read_level(base, "Fix.sna")),
                  Path(retail.__file__).with_name("oso_morb_fade.h").read_text(encoding="ascii"))
    for actor in retail.PROFILES:
        ptr = retail.Script(data, actor, 3, 4, 1).ptr
        xyz = struct.unpack_from("<3f", data, ptr(ptr(actor[0]+12)+36)+4)
        require(math.dist(xyz, GATES[actor[1]]) < .001, "Unknown fade layout")


# Candidate button course, not progress predicates. Descend the outside
# of the tower (0x752e8, 0x91794), aim at #50, then try #49 and the tunnel.
# Later hints follow #43, stepped stones, #62, climb, #61 and floating vases.
TOWER = ((17, -446), (13, -454), (14, -459), (17, -465), (24, -465),
         (29, -464), (33, -458), (33, -452), (30, -447), (23, -446))
APPROACH = TOWER+((22.5, -438), (22, -421), (28, -412), (23, -394), (24, -378),
                  (20, -360), (19, -338), (8, -325), (-7, -299), (0, -274), (20, -266))
OLD_STEPS = ((19, -255), (24, -247), (19, -237), (26, -226),
             (17, -217), (19, -203), (19, -186), (19, -165))
LAKE = ((19, -133), (19, -108), (19, -94), (9, -80), (3, -65), (-2, -39), (10, -20), (23, -6))
FINISH = {81: ((26, 6), (24, 22)), 82: ((1, 13), (-3, 51), (3, 68), (1, 87), (1, 99))}

# Run-up and landing on the installed collision faces. Leave room for
# three-tick sampling and input delivery before each north edge. The last
# strip is only 3.3 wide; walk down into the lower gallery after landing.
# Vertices: af400 -> ad558 -> abb88 -> ad920 -> abfb0 -> ac3d8 -> ac80c.
STONES = (
    ((19, -263.1, -114.23), (19.6, -255.6, -113.32)),
    ((20.25, -254.1, -113.32), (23.4, -246.9, -110)),
    ((22.7, -245.1, -110), (19.3, -236.8, -107.49)),
    ((20.5, -234.6, -107.5), (25.1, -226.1, -105.13)),
    ((24.4, -224.35, -105.12), (18.55, -217, -101.61)),
    ((18.1, -214.6, -101.61), (18.75, -206.4, -98.28)),
)
# 0x40 climb material 7dee8, then 7f4e8 + 831a8. Aim beyond each wall.
WALLS = (
    ((19, -193.55, -104.44), (19, -184.8, -94.92)),
    ((19, -168.15, -93.95), (19, -160, -68.12)),
)
GROUND = (0, 1, 2)


class Crossing:
    """One fresh ground press, optional helicopter, then supported landing."""
    def __init__(self, run, land, *, glide, climb):
        self.run, self.land = run, land
        self.glide, self.climb = glide, climb
        self.request = self.applied = self.floor = None
        self.lifted = self.released = self.hover = False

    def step(self, t, p, clip, held):
        z = p[2]
        if self.request is None:
            if math.dist(p[:2], self.run[:2]) > .55:
                return steer(p, self.run)
            if held or clip not in GROUND or abs(z-self.run[2]) > .3:
                return 0
            self.request = t

        distance = math.dist(p[:2], self.land[:2])
        direction = steer(p, self.land) if distance > 1 else 0
        if self.applied is None:
            if t-self.request >= 12:
                return 0
            if not held:
                return direction | JUMP
            self.applied = t
        age = t-self.applied
        if self.climb and 30 <= clip <= 42:
            return UP  # includes the native wall blends; UP is now local +Z
        if age <= 9 and z > self.run[2]+.5:
            self.lifted = True
        if age >= 9 and not self.lifted:
            return 0
        if age < 15:
            return direction | JUMP
        if not held:
            self.released = True
        # Fix I2 and the airborne macro 33 both test JustPressed(Jump).
        # Don't carry the helicopter press into contact or restart it.
        if (self.glide and self.released and 36 <= age < 48 and clip in (80, 81, 82)
                and z > self.run[2]+2 and distance > 2.2):
            self.hover = True
        if distance <= 2.2 or age >= 120 or (self.hover and z < self.land[2]+.45):
            self.hover = self.glide = False
        if self.hover:
            return direction | JUMP

        # r17 crossed the first XY at the apex. The 124/215 landing
        # blends aren't a new run-up. Wait for released, level feet.
        if (age >= 42 and not held and clip in GROUND and distance < 1.65
                and abs(z-self.land[2]) < .3):
            if self.floor and t-self.floor[0] == 3 and abs(z-self.floor[1]) < .05:
                return None
            self.floor = t, z
            return 0
        self.floor = None
        return direction


class Pilot:
    """Only socket data controls movement. Re-run independently at audit."""
    def __init__(self, gate, revision=REVISION):
        self.crossings = STONES+WALLS if revision == REVISION else ()
        steps = tuple(land[:2] for _, land in self.crossings) or OLD_STEPS
        self.course = APPROACH+steps+LAKE+FINISH[gate]+(GATES[gate][:2],)
        self.crossing = None
        self.leg = 0
        self.best = math.inf
        self.reached = []
        self.turn = None
        self.runner = 3

    def command(self, t, frame):
        if t < START or frame["SCENE"] != ["0"] or frame["EGATE"] != ["0"]:
            return 0, 0
        seat = 3 if int(frame["EXTRA"][0]) & 4 else 2
        if seat != self.runner:
            self.runner, self.leg, self.best, self.turn = seat, 0, math.inf, None
            self.crossing = None
        if frame["LIFE"][0] != "0" or hp(frame)[seat-1] <= 0:
            return 0, 0
        p = pose(frame)[seat-1]
        packed = int(frame["KEYS"][7+seat])
        clip = packed >> 16 if packed else -1  # missing sample != idle clip 0
        if self.leg < len(TOWER) and p[2] < -131 and p[1] > -453:
            self.leg = len(TOWER)-1
        aim = self.course[self.leg]
        d = math.dist(p[:2], aim)
        index = self.leg-len(APPROACH)
        if 0 <= index < len(self.crossings):
            if self.crossing is None:
                self.crossing = Crossing(*self.crossings[index], glide=0 < index < len(STONES),
                                         climb=index >= len(STONES))
            key = self.crossing.step(t, p, clip, int(frame["KEYS"][seat-1]) & JUMP)
            if key is not None:
                return seat, key
            self.crossing = None
            self.reached.append((t, seat, self.leg, p))
            self.leg += 1
            self.best = math.inf
            return seat, 0
        if d < (1.25 if self.leg < len(TOWER) else 2) and self.leg+1 < len(self.course):
            if aim == (29, -464):
                # Face south toward switch #50 from the south stairs, before
                # rounding the shaft and approaching the north grille.
                self.turn = self.turn or t
                if t-self.turn < 96:
                    return seat, (UP if t-self.turn < 6 else 0) | (FIRE if (t-self.turn) % 24 < 9 else 0)
            self.reached.append((t, seat, self.leg, p))
            self.leg += 1
            if self.crossings and self.leg == len(APPROACH):
                return seat, steer(p, STONES[0][0])
            aim = self.course[self.leg]
            d, self.best = math.dist(p[:2], aim), math.inf
        if d < self.best-.45:
            self.best, self.progress = d, t
        if 30 <= clip <= 34:
            return seat, UP
        if d < .65:
            return seat, 0
        key = steer(p, aim)
        stall = t-self.progress
        if stall > 54:
            if stall % 60 < 18:
                key = COMPASS[(COMPASS.index(key)+(1 if stall % 120 < 60 else -1)) % 8] | JUMP
            elif stall % 60 < 30:
                key |= FIRE
        elif self.leg >= len(TOWER):
            if (not self.crossings and -266 < p[1] < -198) or -95 < p[1] < 6 or 55 < p[1] < 102:
                if t % 63 < 18:
                    key |= JUMP
            elif t % 30 < 9:
                key |= FIRE
        return seat, key


class DropWatch:
    """Read only complete, flushed native rows. Never infer ownership from XYZ."""
    def __init__(self, gate):
        self.gate, self.offset = gate, 0
        self.owned = None
        self.burned = False

    def poll(self, path, tick):
        with path.open("rb") as stream:
            stream.seek(self.offset)
            for raw in stream:
                if not raw.endswith(b"\n"):
                    break
                self.offset += len(raw)
                level, n, actor, rule, node, value = raw.decode("ascii").split()
                if level != MAP or node.startswith("eProc_ChangeMap") or node in (EXIT, REARM):
                    self.burned = True
                if node == OWNER:
                    if self.owned is None and int(actor) == self.gate and rule == "1" and value == "3":
                        self.owned = int(n)
                    else:
                        self.burned = True
                if int(actor) in GATES and node in ("eProc_SetHitPointsInit", "eProc_SetUsedExitIdentifier"):
                    self.burned = True
        return self.owned if self.owned and self.owned <= tick and not self.burned else None


async def stream(peer, folder, work, plan):
    pilot = Pilot(plan["gate"], plan.get("revision", 1))
    watch = DropWatch(plan["gate"]) if plan["loss"] and peer.slot == 3 else None
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE)

        async def send(t=0, mask=0):
            peer.seq += 1
            axis = f" {AXIS}" if t else ""
            line = f"INPUTT {peer.seq} {mask} {t}{axis}\n".encode()
            peer.writer.write(line)
            await peer.writer.drain()
            out.write(line)

        await send()
        frame, level, binding, ai = {}, None, None, None
        while True:
            try:
                raw = await peer._line() if frame else await asyncio.wait_for(peer._line(), .2)
            except asyncio.TimeoutError:
                await send()  # loading heartbeat; never a playable source
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            if kind == "LEVEL":
                level = fields[0]
            if kind not in SHARED:
                continue
            frame[kind] = fields
            if kind != "WORLD":
                continue
            t = int(number)
            if peer.slot == 1 and (t == 1 or t % 15 == 0):
                current = (work/"drivers.txt").read_bytes().strip()
                if current != binding:
                    out.write(b"DRIVERS %d %s\n" % (t, current))
                    binding = current
            if watch and level == MAP:
                ai = ai or next(folder.glob("*.trace.ai"), None)
                n = watch.poll(ai, t) if ai else None
                if n:
                    out.write(f"CLOSE {t} {watch.gate} {n}\n".encode())
                    await peer.close()  # No LEAVE. Identity may survive the socket.
                    return
            if t % 3 == 0 and t < plan["ticks"]:
                seat, key = pilot.command(t, frame) if level == MAP else (0, 0)
                await send(t, key if seat == peer.slot else 0)
            frame = {}


async def session(work, folder, plan):
    args = host.parse_args(["--level", MAP, "--players", "4", "--capacity", "4", "--port", "0",
                            "--bind", "127.0.0.1", "--frames", str(plan["ticks"]), "--pause-budget", "0",
                            "--campaign", str(folder/"campaign.json"), "--trace-dir", str(folder),
                            "--record-world"])
    initial = folder/"initial"
    initial.mkdir()

    def ready(port):
        for name in ("campaign.json", "campaign.json.recovery"):
            shutil.copyfile(folder/name, initial/name)
        args.port = port

    args.on_ready = ready
    change = host.next_map

    def departure(box, *params):
        preserve(box, folder)  # next_map consumes transition-entry; change_map consumes the exit pair
        return change(box, *params)

    closed = asyncio.Event()
    peers, tasks = [], []
    with host.campaign_writer(args.campaign), patch.object(host, "next_map", departure):
        server = asyncio.create_task(host.session(work, args, closed))
        try:
            while not args.port:
                if server.done():
                    await server
                    raise RuntimeError("Host stopped before listen")
                await asyncio.sleep(.02)
            for seat in SEATS:
                peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
                peers.append(peer)
                require(peer.slot == seat and peer.token, "Unexpected seat or missing claim")
            tasks = [asyncio.create_task(stream(p, folder, work, plan)) for p in peers]
            await asyncio.gather(server, *tasks)
        finally:
            closed.set()
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)
            await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)
            try:
                await server
            finally:
                final = folder/"final"
                preserve(work, final)
                for name in ("entry-update.log", "maps.txt"):
                    if (work/name).exists():
                        shutil.copyfile(work/name, final/name)


def peer_check(folder, seat, frames, levels, commands, polls, commits, drop, absent):
    """Reconstruct the socket's ordered prefix, including the last P3 frame."""
    log = rows(folder/f"p{seat}.log", socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    stop = drop if seat == 3 and drop else len(frames)
    owners = frames[1]["OWNERS"]
    vacant = owners[:2]+["0"]+owners[3:]
    hello = {"TIMED": ["1"], "HEADING": ["1"]}
    membership = {"ROSTER": [["15"]], "GENERATIONS": [owners]}
    if drop and seat != 3:
        membership["ROSTER"].append(["11"])
        membership["GENERATIONS"].append(vacant)
    seen, sent, visits, active, bindings = set(), {}, [], [], []
    t, last, sampled, moved = 1, 0, 0, 0

    def sample(t):
        nonlocal last, sampled, moved
        i = seat-1
        gen, seq = map(int, frames[t]["SAMPLES"][2*i:2*i+2])
        key = int(frames[t]["KEYS"][i])
        if seq:
            src, raw, commit = commits.get((seat, seq), (0, 0, 0))
            require(gen == int(owners[i]) and seq >= last and sent.get(seq) == (src, key)
                    and raw == key and visits[-1] <= src <= commit < t <= src+45
                    and polls.get((t, seat)) == (seq, gen, key), f"P{seat} unbound sample at {t}")
            last = seq
            sampled += 1
            moved += bool(key & 15)
        else:
            require(not key and not gen, f"P{seat} unsampled keys at {t}")
        return str(seq)

    for kind, *fields in log:
        if kind == "INPUTT":
            seq, key, src, *axis = map(int, fields)
            driver, mask = commands[src]
            require(not seen and seq == len(sent)+1 and (not src or src == t-1)
                    and key == (mask if seat == driver else 0) and axis == ([AXIS] if src else []),
                    f"P{seat} wrong timed command at {src}")
            sent[seq] = src, key
        elif kind in hello:
            require(t == 1 and fields == hello.pop(kind), f"Wrong {kind} capability")
        elif kind in membership:
            require(membership[kind] and fields == membership[kind].pop(0)
                    and (t == 1 or drop and drop < t <= absent+3), f"P{seat} wrong {kind} at {t}")
        elif kind == "LEVEL":
            require(fields[0] == str(t) and t in levels and fields == levels[t], "Wrong socket LEVEL")
            visits.append(t)
        elif kind == "DRIVERS":
            require(seat == 1 and not seen and fields[0] == str(t-1), "Misplaced driver snapshot")
            bindings.append((t-1, fields[1:]))
        elif kind == "CLOSE":
            require(seat == 3 and drop == t-1 and not seen and next(log, None) is None, "Unexpected close")
        elif kind != "NAME":
            require(t <= stop and int(fields[0]) == t and kind not in seen,
                    f"P{seat} stale or duplicate {kind} at {t}")
            f = frames[t]
            if kind == "LIFE":
                raw = f"LIFE {t} {' '.join(f[kind])}\n".encode()
                expected = life_for_slot(raw, seat).decode().split()[2:]
            elif kind == "ACTIVE":
                active.append((t, fields[1:]))
                expected = ["11"] if drop and t >= absent else ["15"]
                if drop and drop < t < absent and fields[1:] == ["11"]:
                    expected = ["11"]  # relay removal can lead native presence
            elif kind == "SAMPLE":
                expected = [sample(t)]
            else:
                expected = f[kind]
            require(fields[1:] == expected, f"P{seat} divergent {kind} at {t}")
            seen.add(kind)
            if kind == "WORLD":
                shared = SHARED | {"ACTIVE", "SAMPLE", "CREDIT"} | ({"FLAGS", "CELLS"} & f.keys())
                require(not hello and visits and seen == shared, f"P{seat} missing frame rows at {t}")
                seen.clear()
                t += 1
    if drop and seat == 3:
        # Already-buffered engine frames may race FIN, but any final held
        # input still has to belong to the now-closed socket's sent prefix.
        for u in range(drop+1, absent):
            sample(u)
        require(all(seq in sent and sent[seq] == (src, key) and tick < absent
                    for (slot, seq), (src, key, tick) in commits.items() if slot == 3),
                "Unsent or late P3 commit")
    masks = changes(active)
    require(not seen and t == stop+1 and not any(membership.values()) and sent.get(1) == (0, 0)
            and visits == [u for u in levels if u <= stop] and sampled >= 12
            and [u for u, _ in sent.values() if u] == list(range(3, stop, 3))
            and len(masks) == 1+int(bool(drop and seat != 3)), f"P{seat} incomplete timed/roster journal")
    if seat == 1:
        expected = [["15", *owners, *owners]]
        if drop:
            expected.append(["11", *owners, *vacant])
            if len(bindings) == 3:
                expected.append(["11", *vacant, *vacant])
        require(bindings and bindings[0][0] == 1 and [b for _, b in bindings] == expected
                and (not drop or drop < bindings[1][0] <= absent+15), "Wrong atomic driver binding")
    return dict(through=stop, samples=sampled, directional=moved, active=masks, drivers=bindings)


def sightings(frames, end):
    """WORLD is visibility-filtered. Silence here is not a native rejection."""
    seen = {uid: dict(listed=0, active=0) for uid in map(int, WATCH.split(","))}
    for t in range(1, end+1):
        for actor in frames[t]["WORLD"][4:]:
            uid, _, _, flags, *_ = actor.split(",")
            item = seen.get(int(uid))
            if item is not None:
                item.setdefault("first", t)
                item["last"] = t
                item["listed"] += 1
                item["active"] += (int(flags) & 21) == 4
    return seen


def native(path, clock, gate, report):
    """Join both instance histories to wire ticks before deciding what was reached."""
    raw = path.read_bytes()
    visit, = parse_trace(raw)
    require(visit["level"] == MAP and raw.splitlines()[0] == b"VISIT 1 Morb_00",
            "Not a cold Morb_00 visit")
    edges = report["edges"] = [(clock[n], *key[1:]) for _, n, key in visit["rows"] if key[1] in GATES]
    report["obstacles"] = [(clock[n], *key[1:]) for _, n, key in visit["rows"]
                           if key[1] in (20, 21, 22, 49, 50, 116, 118)][:48]
    report["boundary"] = visit["boundary"]
    report["placements"] = visit["placements"]
    calls = report["calls"] = []
    counts = report["ai"] = {u: Counter() for u in map(int, WATCH.split(","))}
    ops, prior = [], 0
    for level, stamp, actor, rule, node, value in rows(path.with_suffix(".trace.ai")):
        n, uid, r, v = map(int, (stamp, actor, rule, value))
        require(level == MAP and n in clock and n >= prior, "Stale or foreign AI row")
        prior = n
        t = clock[n]
        if uid in counts:
            counts[uid][node] += 1
            if node in ("eCond_Lesser", "eCond_LesserOrEqual"):
                counts[uid][f"{node}={v}"] += 1
        if node.startswith(("MORB_FADE_", "eProc_ChangeMap")) or (
                uid in GATES and node in ("eProc_SetHitPointsInit", "eProc_SetUsedExitIdentifier")):
            calls.append((t, uid, r, node, v))
        if uid == gate:
            require(r == 1, "Foreign fade rule")
            ops.append((t, node, v))
    return ops, [e for e in edges if e[1] == gate]


def controller(ops, edges, gate, calls, absent, end):
    """Replay watched native control flow. If8 is not a tick modulus."""
    require(all(uid == gate and rule == 1 for _, uid, rule, _, _ in calls),
            "Sibling receipt or competing map request")
    pos, expected, pins, planes = 0, [], [], []
    rearm = branch = None

    def take(name, value=-1):
        nonlocal pos
        require(pos < len(ops) and ops[pos][:2] == (t, name)
                and (ops[pos][2] in (0, 1) if value is None else ops[pos][2] == value),
                f"Expected {name} at {t}")
        pos += 1
        return ops[pos-1][2]

    state = "init"
    while pos < len(ops):
        t, node, _ = ops[pos]
        if node == REARM:
            require(absent and t > absent and state == "plane" and not rearm, "Unexpected rearm")
            take(REARM, 2)  # FR_ABSENT, positive I1/I1 postcondition
            rearm, state = t, "init"
        elif state == "init":
            take("eProc_SetBrainComputeFrequency")
            take("eProc_ChangeMyComport")
            expected.append((t, gate, 26, 35, 0, 1, 2))
            state = "range"
        elif state == "range":
            take("eFunc_DistanceToPerso")
            if not take("eCond_Lesser", None):
                continue
            take("eProc_SetBrainComputeFrequency")
            take("eProc_TransparentDisplay")
            take("eProc_ChangeMyComport")
            seat = 2 if rearm else 3
            take(OWNER, seat)
            pins.append((t, seat))
            expected.append((t, gate, 26, 35, 0, 2, 3))
            state = "plane"
        else:
            require(not absent or t < absent or rearm, "Stale I3 after disappearance")
            take("eFunc_LimitRealInRange")
            take("eFunc_DistanceYToPerso")
            take("eProc_TransparentDisplay")
            take("eProc_SetTransparency")
            planes.append(t)
            if not take("eCond_Lesser", None) or pos == len(ops) or ops[pos][:2] != (t, "eCond_LesserOrEqual"):
                continue
            if not take("eCond_LesserOrEqual", None):
                continue
            take("eProc_SetHitPointsInit")
            take("eFunc_GetHitPoints")
            branch = take("eCond_IsCustomBitSet", None)
            take("eProc_SetUsedExitIdentifier")
            take("eProc_ChangeMap")
            take(EXIT, pins[-1][1])
            require(pos == len(ops) and t == end, "Repeated or mistimed fade exit")
    require(edges == expected, "Missing or mismatched native I1/I2/I3 edges")
    require(pins and bool(absent) == bool(rearm) and len(pins) == (2 if absent else 1),
            "Missing owner, rearm or new owner")
    require(branch is not None, "Missing guarded HP save and exit")
    return dict(pins=pins, rearm=rearm, plane_steps=len(planes), bit30=branch,
                literal="glob_10" if branch else "morb_10$01$00", save_seat=pins[-1][1])


def save(folder, initial, proof, end):
    """The HP setter, native EXIT and supervisor's durable World pair are distinct."""
    game = committed(folder)
    target = proof["literal"].split("$")[0]
    tick, *entry = map(int, (folder/"transition-entry.txt").read_text().split())
    # Cold Morb_00 is unnumbered. oso_campaign_suffix exports the effective
    # submap 0 for $01$00, retaining both fields. glob_10 has no suffix.
    expected = [210, 1, entry[2]] if proof["bit30"] else [118, 1, entry[2], 0, 0]
    require(tick == end and entry == expected and game.entry == tuple(entry)
            and game.revision == 2 and game.campaign_id == initial.campaign_id
            and game.previous == MAP and game.level.lower() == target
            and game.visited == (MAP, game.level), "Wrong branch, entry or campaign revision")
    require((folder/"transition.txt").read_text().lower().split() == [str(end), target]
            and (folder/"exit-proof.txt").read_text().lower().split() == [str(end), MAP.lower(), target, "0"],
            "Missing natural transition proof")
    path = folder/"campaign.json"
    info = host.recovery_report(path, game)
    require(info["campaign"] == "campaign" and info.get("entry") == "primary"
            and not info["pending_ledger"] and not info["completed"], "Not a primary campaign save")
    raw = transfer(folder, game, end)
    final = folder/"final"
    require(raw == (folder/"checkpoint-state.exit").read_bytes()
            == (final/"checkpoint-state.entry").read_bytes(), "World transfer mismatch")
    applied((final/"entry-update.log").read_text().splitlines(), target, raw)
    receipts = [line for line in (final/"checkpoint.log").read_text().splitlines()
                if line.startswith(("ENTRY ", "REJECT ", "RESTORE ", "REVISIT ", "PREVIEW "))]
    require([r.lower() for r in receipts] == [f"entry {target} player"], "Missing native PLAYER entry")
    outgoing = folder/"collectibles.exit"
    ledger = outgoing.read_bytes() if outgoing.exists() else None
    require(checkpoints.read_ledger(path, game.campaign_id, MAP) == ledger and
            (ledger is None or checkpoints.ledger_items(ledger, MAP, end)), "Lost source ledger")
    return dict(revision=game.revision, target=game.level, entry=entry, checkpoint=info["tick"],
                entry_sha256=hashlib.sha256(raw).hexdigest())


def party(frames, end, absent):
    owners = frames[1]["OWNERS"]
    require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0, "Invalid initial owners")
    vacant = owners[:2]+["0"]+owners[3:]
    for t, frame in frames.items():
        away = absent and t >= absent
        keys = list(map(int, frame["KEYS"][:4]))
        health = hp(frame)
        require(frame["OWNERS"] == (vacant if away else owners) and frame["STATE"][3] == "1"
                and frame["EXTRA"][0] == ("8" if away else "12")
                and (not away or frame["SAMPLES"][4:6] == ["0", "0"]),
                f"Unexpected host roster or retired P3 sample at {t}")
        require(frame["LIFE"] == ["0"]*5 and all(0 < health[i] <= health[i+4]
                for i in range(4) if not (away and i == 2)), f"Interrupted party life at {t}")
        runner = 2 if away else 3
        require(not any(k for seat, k in enumerate(keys, 1) if seat != runner or t > end)
                and (not any(keys) or frame["SCENE"] == frame["EGATE"] == ["0"]),
                f"Competing, locked or carried input at {t}")
    return owners


def approach(path, frames, points, gate, pins, absent, report):
    """A real guest journey needs a stable clone and native steering, not only a pin."""
    axes, steps, leases = set(), set(), {}
    through = dict((seat, t) for t, seat in pins)
    for channel, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        for r in rows(path.with_suffix(f".{channel}.log")):
            if r[0] != tag:
                continue
            t, seat, lease = map(int, r[1:4])
            if seat not in through or not START < t <= through[seat]:
                continue
            require(0 < lease < 2**64 and leases.setdefault(seat, lease) == lease and r[4] == MAP,
                    f"Wrong P{seat} actor lease")
            i = seat-1
            key = int(frames[t]["KEYS"][i])
            if not key & 15:
                continue
            if tag == "MOVE1":
                require(int(r[5]) == int(r[7]) == key and not key & ~int(r[6])
                        and math.dist(tuple(map(float, r[11:])), points[t-1][i]) < .02,
                        f"Unmatched P{seat} movement at {t}")
                steps.add((t, seat))
            elif r[6:8] == frames[t]["SAMPLES"][2*i:2*i+2] and int(r[5]) == key:
                require(int(r[8]) == AXIS and math.dist(tuple(map(float, r[9:])), (0, 1)) < .001,
                        "Wrong timed heading")
                axes.add((t, seat))
    travel = report["approach"] = {}
    for pin, seat in pins:
        start = START if seat == 3 else absent
        i = seat-1
        target = GATES[gate]
        gap = math.dist(points[pin][i], target)
        require(start < pin and math.dist(points[start][i], (27, -446, -102)) < 15 and gap < 21
                and all(math.dist(points[pin][j], target) > 20 for j in range(4)
                        if j != i and frames[pin]["OWNERS"][j] != "0"), "Not an isolated tower-to-fade run")
        moving = closing = 0
        for t in range(start+1, pin+1):
            step = math.dist(points[t-1][i], points[t][i])
            require(step < 3, f"P{seat} discontinuity at {t}")
            if step > .01 and (t, seat) in steps and (t, seat) in axes:
                moving += 1
                if t > pin-90 and math.dist(points[t][i], target) < math.dist(points[t-1][i], target)-.01:
                    closing += 1
        travel[seat] = dict(pin=pin, distance=gap, lease=leases.get(seat), steering_ticks=moving,
                            closing_ticks=closing)
        require(moving >= 60 and closing >= 8, f"No sustained P{seat} timed travel into range")
    require(len(set(leases.values())) == len(pins), "Aliased actor leases")


def inspect(folder):
    folder = Path(folder)
    report = dict(diagnostic=True, passed=False, stage="incomplete", errors=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        gate, loss, ticks = plan["gate"], plan["loss"], plan["ticks"]
        revision = plan.get("revision", 1)
        require((folder/MARKER).is_file() and plan["mode"] == "direct" and plan["players"] == 4
                and type(revision) is int and revision in (1, REVISION)
                and plan["level"] == MAP and plan["base"] == 0 and plan["sna"] == retail.SHA256
                and plan["watch"] == WATCH and plan["axis"] == AXIS and type(loss) is bool
                and type(gate) is int and gate in GATES and type(ticks) is int and 180 <= ticks <= 18000
                and re.fullmatch("[0-9a-f]{64}", plan["host"]), "Invalid direct-start manifest")
        paths = sorted(folder.glob("*.trace"))
        frames = host_frames(folder)
        report.update(gate=gate, revision=revision, loss=loss, ticks=len(frames), visits=len(paths),
                      owners=changes((t, f["OWNERS"]) for t, f in frames.items()),
                      life=changes((t, f["LIFE"][0]) for t, f in frames.items()),
                      scenes=changes((t, f["SCENE"]) for t, f in frames.items()))
        transition = folder/"transition.txt"
        end = int(transition.read_text().split()[0]) if transition.exists() else len(frames)
        require(START < end <= len(frames), "Wrong source duration")
        points = {t: pose(frames[t]) for t in range(1, end+1)}
        pilot = Pilot(gate, revision)
        commands = {0: (0, 0)}
        for t in range(3, len(frames), 3):
            commands[t] = pilot.command(t, frames[t]) if t <= end else (0, 0)
        report.update(reached=pilot.reached, aim=pilot.course[pilot.leg], last=points[end],
                      sightings=sightings(frames, end),
                      closest={seat: {uid: min((math.dist(xyz[seat-1], point), t, xyz[seat-1])
                               for t, xyz in points.items() if t >= START and frames[t]["OWNERS"][seat-1] != "0")
                               for uid, point in GATES.items()} for seat in (2, 3)},
                      health=changes((t, hp(frames[t])[:4]) for t in points))
        require(paths, "Missing native visit")
        clock, = clocks(paths[0], MAP.lower(), 1, end)
        require(all(n == t for n, t in clock.items()), "Broken cold native clock")
        ops, edges = native(paths[0], clock, gate, report)
        pins = [(t, v) for t, op, v in ops if op == OWNER]
        report["stage"] = "gate_not_reached" if not pins else "owner_observed"
        closes = [list(map(int, r[1:])) for r in rows(folder/"p3.log") if r[0] == "CLOSE"]
        absent = next((t for t, f in frames.items() if f["OWNERS"][2] == "0"), None)
        drop = closes[0][0] if closes else None
        report.update(close=drop, absent=absent, owners_observed=pins)
        require(len(frames) == ticks, "Truncated host capture")
        if drop or absent:
            require(loss and pins and pins[0][1] == 3 and closes == [[drop, gate, pins[0][0]]]
                    and absent and pins[0][0] <= drop < absent <= min(drop+15, end),
                    "Missing owned close or native disappearance")
            report["stage"] = "owner_lost"
            if any(op == REARM and value == 2 for _, op, value in ops):
                report["stage"] = "rearm_observed" if len(pins) == 1 else "new_owner_observed"
        levels = {1: ["1", MAP]}
        initial = committed(folder/"initial")
        require(initial.level == MAP and initial.entry is None and initial.revision == 1
                and initial.visited == (MAP,) and initial.previous is None, "Not a fresh campaign")
        if end < ticks:
            game = committed(folder)
            levels[end+1] = [str(end+1), game.level, *map(str, game.entry or ())]
        else:
            require(committed(folder).snapshot == initial.snapshot, "Unexpected campaign change")
        owners = party(frames, end, absent)
        polls = mailboxes(folder, ticks, complete=True)
        commits = relay_samples(folder, owners)
        peers = report["peers"] = {}
        for seat in SEATS:
            peers[seat] = peer_check(folder, seat, frames, levels, commands, polls, commits, drop, absent)
        require(len(paths) == 1+(end < ticks) and not (folder/"failure.txt").exists()
                and not any((d/name).exists() for d in (folder, folder/"final")
                            for name in ("wipe.txt", "restore.txt", "restore-result.txt", "campaign-rules-error.txt"))
                and not (folder/"final/transition.txt").exists(), "Host failure, restore or extra visit")
        for path in paths:
            require(not any(r[0] in ("DEATH", "WIPE", "UNOWNED") for r in rows(path.with_suffix(".life.log"))),
                    "Interrupted native life")
        require(pins, f"No native owner at #{gate}; inspect closest and reached")
        require(not loss or drop, "No pre-save P3 disconnect")
        require([v for _, v in pins] in ([3], [3, 2]) and (len(pins) == 1 or absent),
                "Wrong MORB_FADE_OWNER_SEAT sequence")
        approach(paths[0], frames, points, gate, pins, absent, report)
        proof = report["fade"] = controller(ops, edges, gate, report["calls"], absent, end)
        target = proof["literal"].split("$")[0]
        boundary = report["boundary"]
        require(boundary and boundary["target"].lower() == target and boundary["event"] == "EXIT"
                and boundary["tick"] == end and not boundary["group"] and ticks-end >= 30,
                "Missing natural EXIT or destination window")
        arrival, = parse_trace(paths[1].read_bytes())
        dest, = clocks(paths[1], target, end+1, ticks)
        require(arrival["level"].lower() == target and not arrival["boundary"]
                and all(n+end == t for n, t in dest.items()), "Wrong destination visit")
        require(hp(frames[end])[:4] == hp(frames[end+1])[:4], "Changed party HP at handoff")
        report.update(save=save(folder, initial, proof, end), exit_tick=end, hp=hp(frames[end])[:4],
                      arrival=end+1, stage="recovered" if loss else "transferred", passed=True)
    except (OSError, ValueError, TypeError, IndexError, KeyError, StopIteration, struct.error) as exc:
        report["errors"].append(f"{type(exc).__name__}: {exc}")
    return report


def audit(folder):
    report = inspect(folder)
    require(report["passed"], "; ".join(report["errors"]))
    return report


def record(gate, loss, ticks):
    require(gate in GATES and 180 <= ticks <= 18000, "Use gate 81/82 and 180..18000 ticks")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-morb-fade-", dir=base))
    print("Evidence", folder, flush=True)
    (folder/MARKER).write_text("Direct Morb_00 start; exclude from earned campaign progress.\n")
    try:
        layout()
        plan = dict(mode="direct", level=MAP, base=0, players=4, gate=gate, loss=loss, ticks=ticks, revision=REVISION,
                    host=host_hash(HOST), sna=retail.SHA256, watch=WATCH, axis=AXIS)
        (folder/"route.json").write_text(json.dumps(plan, indent=2))
        clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
        with tempfile.TemporaryDirectory(prefix="oso-fade-") as tmp:
            work = Path(tmp)
            clean.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder),
                         OSO_AI_WATCH=WATCH, OSO_MAP_LOG="1", OSO_ENTRY_TRACE="1")
            with patch.dict(os.environ, clean, clear=True):
                asyncio.run(asyncio.wait_for(session(work, folder, plan), 120+ticks/15))
        require(host_hash(HOST) == plan["host"], "Host changed during diagnostic")
    except BaseException as exc:
        (folder/"failure.txt").write_text(repr(exc), encoding="utf-8")
        raise
    finally:
        result = inspect(folder)
        (folder/"diagnostic.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    return result


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False,
                                  formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", "--capture", type=Path)
    cli.add_argument("--gate", type=int, choices=GATES, default=81)
    cli.add_argument("--loss", action="store_true", help="Disconnect P3 on the selected owner receipt")
    cli.add_argument("--ticks", type=int)
    args = cli.parse_args(argv)
    ticks = args.ticks if args.ticks is not None else (14400 if args.loss else 7200)
    report = record(args.gate, args.loss, ticks) if args.record else inspect(args.audit)
    print(json.dumps(report, indent=2, allow_nan=False))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

