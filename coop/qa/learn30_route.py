"""One bounded four-peer Learn_30 approach to mushroom 17.

python -B -m qa.learn30_route --arrival SELECT --hub HUB --earned-from CHECKPOINT
python -B -m qa.learn30_route --direct --seat 2
python -B -m qa.learn30_route --audit CAPTURE

The direct map diagnostic has no campaign. The approach jump must finish
before a separate native mushroom impulse can count as a launch.
"""
import argparse
import asyncio
import hashlib
import json
import math
import os
import shutil
import tempfile
from pathlib import Path
from unittest.mock import patch

from abilities.early_route import COMPASS, DOWN, JUMP, CompassGuest
from net import host
from qa import hub_destination as hub
from qa.controls_live import Frame, IDLE, ROOT, check, motion
from qa.parallel_live import HOST, host_hash
from qa.story_live import Party, StoryPeer


CORRIDOR = (-95.34, 179.44)
# Retail Learn_30.sna 0x5c594..0x5c600: paired vertices span y=182.49
# to 204.31, with the narrowest pair at x=-106.51 and -101.60.
SPAN_ENTRY = (-103.95, 181.8)
SPAN_END = 204.31
MUSHROOM = (-104.71, 216.08, -6.28)
LUM34 = (*MUSHROOM[:2], 2.78)
LUM23 = (-79.70, 219.28, 15.31)
LEVEL = "learn_30"
BANK_LANES = (-99.15, -98.0, -99.65)


def ai_watch(*actors):
    # oso_director.h: oso_watch_parse silently disables the entire trace
    # on a ninth ID, a duplicate, or an out-of-range value.
    check(1 <= len(actors) <= 8 and len(set(actors)) == len(actors)
          and all(type(actor) is int and 1 <= actor <= 65536 for actor in actors),
          "Invalid OSO_AI_WATCH list")
    return ",".join(map(str, actors))


def hashes(folder):
    return {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
            for p in folder.glob("campaign.json*") if p.is_file() and not p.name.endswith(".lock")}


def stage(args, folder):
    """Audit the original selection, then run only against a byte-identical private copy."""
    if args.direct:
        (folder/"DIAGNOSTIC-DIRECT.txt").write_text("Direct Learn_30 start. Exclude from earned progress.\n")
        return dict(mode="direct", base=0)
    source = args.arrival
    files = hashes(source)
    proof = hub.audit(source, args.hub, checkpoint=args.earned_from, origin=args.first_cage)
    check(proof["forward_progress"] and not proof["synthetic"] and
          proof["destination"].lower() == LEVEL, "Expected earned Learn_30 selection")
    for name in files:
        shutil.copyfile(source/name, folder/name)
    check(files == hashes(folder) == hashes(source), "Arrival changed during staging")
    game, entry, _, record = hub.saved(folder)
    check(game.level.lower() == LEVEL and (game.previous or "").lower() == "mapmonde"
          and game.revision == proof["revision"], "Unexpected saved visit")
    receipt = ("RESTORE "+record[1].decode("ascii").strip()+" WIPE" if record
               else "ENTRY "+game.level+" PLAYER")
    return dict(mode="earned", source=source.name, hub=args.hub.name, selection=proof, files=files,
                base=record[0] if record else 0, receipt=receipt,
                entry_sha256=hashlib.sha256(entry).hexdigest())


def near(point):
    return math.dist(point[:2], MUSHROOM[:2]) <= 2.8 and abs(point[2]-MUSHROOM[2]) <= 3.5


def steer(point, target):
    # CompassGuest's timed camera 16385: UP is south, RIGHT is west.
    dx, dy = target[0]-point[0], target[1]-point[1]
    return COMPASS[round((math.atan2(dy, dx)+math.pi/2)/(math.pi/4)) % 8]


class Pilot:
    def __init__(self, seat):
        self.index = seat-1
        self.frames = []
        self.ready = 0
        self.started = False
        self.passed = self.approach = self.move = None
        self.window = []
        self.stop = None
        self.bank_tries = 0
        self.bank_press = self.last_jump = -100
        self.retreat = None
        self.entry_still = 0
        self.entry_press = None
        self.aligned = self.span_end = self.fallback = None
        self.pad_press = None

    def span(self, frame):
        """Turn west before the drop and follow the center of the raised span."""
        if self.fallback or self.span_end or self.approach:
            return None
        x, y, z = frame.xyz[self.index]
        if z < -8 or (y >= 183.5 and x > -101.2):
            self.fallback = frame.tick
            return None
        if not self.aligned:
            if math.dist((x, y), SPAN_ENTRY) <= 1.1 or (-106.5 < x < -101.6 and y >= 182.5):
                self.aligned = frame.tick
            elif frame.tick-self.passed >= 140:
                self.fallback = frame.tick
                return None
            else:
                return self.command(steer((x, y), SPAN_ENTRY))
        if y >= SPAN_END:
            self.span_end = frame.tick
            return None
        return self.command(steer((x, y), (SPAN_ENTRY[0], y+2.5)))

    def water_entry(self, frame, clip):
        # r4 held north across the drop and swam. In r6 the diagonal
        # continued over the lip; P2 turned back into it, clips 20 -> 19,
        # with water contact but neither swim mode nor swim reflex.
        x, y, z = frame.xyz[self.index]
        if self.approach or not (-101 < x < -92 and 182.5 <= y < 188):
            self.entry_still = 0
            return None
        caught = (clip == 19 and 185 < y < 186.5 and -9.2 < z < -8.4
                  and frame.held[self.index] == DOWN and len(self.frames) >= 2
                  and math.dist(self.frames[-2].xyz[self.index], (x, y, z)) < .01)
        self.entry_still = self.entry_still+1 if caught else 0
        if self.entry_still >= 10 and self.entry_press is None:
            self.entry_press = frame.tick
        if self.entry_press is not None:
            age = frame.tick-self.entry_press
            if age < 15 and z > -9.2:
                return self.command(DOWN | JUMP)
            if age >= 90 and self.entry_still >= 10:
                self.stop = "water_entry_blocked"
                return IDLE
        return self.command(DOWN)

    def bank(self, frame, clip):
        # Fallback only. In nq008pj5 the arc at x=-100.24 was cut short
        # beside the span. Both retries launched against the wall at
        # x=-101.64. Move east in the water and require a fresh run-up.
        x, y, z = frame.xyz[self.index]
        age = frame.tick-self.bank_press
        if self.approach or not (-109 < x < -92 and 188 <= y < 204):
            return None
        if age < 17:
            return self.command(DOWN | JUMP)
        if clip not in (49, 51, 69) or not -10.3 < z < -8.7:
            return None
        if self.bank_tries == len(BANK_LANES):
            if age >= 85:
                self.stop = "swim_exit_blocked"
            return IDLE
        lane = BANK_LANES[self.bank_tries]
        if y >= 199.6 or (age < 85 and y > 196):
            self.retreat = self.retreat or frame.tick
        if self.retreat and y > 194.5:
            if frame.tick-self.retreat >= 150:
                self.stop = "swim_exit_blocked"
                return IDLE
            return self.command(steer((x, y), (lane, 193)))
        self.retreat = None
        moving = len(self.frames) >= 3 and y-self.frames[-3].xyz[self.index][1] > .1
        if clip == 51 and moving and age >= 85 and y >= 198.7 and abs(x-lane) <= .65:
            self.bank_press = frame.tick
            self.bank_tries += 1
            return self.command(DOWN | JUMP)
        return self.command(steer((x, y), (lane, min(y+2, 200.5))))

    def step(self, frame, free, poses):
        self.frames.append(frame)
        i = self.index
        pos = frame.xyz[i]
        if frame.held[i] & JUMP:
            self.last_jump = frame.tick
        # The opening runs without SCENE or EGATE. P1's scripted clip
        # 125 and landing must finish before measuring any player's motion.
        if not self.started and poses[0] >> 16 not in (0, 3):
            free = False
        self.ready = self.ready+1 if free else 0
        if not free or not frame.held[i] or any(frame.held[j] for j in range(4) if j != i):
            self.window.clear()
        elif not self.move:
            if self.window and self.window[-1].held != frame.held:
                self.window.clear()
            self.window.append(frame)
            if len(self.window) == 12:
                move = motion(self.window, i)
                if move["moved"]:
                    self.move = move
                self.window.pop(0)
        if self.ready < 45:
            return IDLE
        self.started = True
        if pos[2] < MUSHROOM[2]-8:
            self.stop = "fell_below_route"
            return IDLE
        if not self.passed:
            if math.dist(pos[:2], CORRIDOR) <= 1.8:
                self.passed = frame.tick
            else:
                return self.command(steer(pos, CORRIDOR))
        if near(pos) and not self.approach:
            self.approach = frame.tick
        clip = poses[i] >> 16
        crossing = self.span(frame)
        if crossing is None:
            crossing = self.water_entry(frame, clip)
        if crossing is None:
            crossing = self.bank(frame, clip)
        if crossing is not None:
            return crossing
        if not self.pad_press and not self.approach and pos[1] >= 207 and frame.tick-self.last_jump <= 65:
            return IDLE
        # z9x8yxsr stayed grounded against the 1.96-unit side. Jump
        # before hitting it, center over the cap, then release all keys.
        distance = math.dist(pos[:2], MUSHROOM[:2])
        if not self.pad_press and 1.7 < distance <= 4.25 and abs(pos[2]-MUSHROOM[2]) < .8:
            self.pad_press = frame.tick
        if self.pad_press:
            age = frame.tick-self.pad_press
            if age >= 195:
                self.stop = "observation_end"
                return IDLE
            if age >= 175:
                return IDLE
            if pos[2] >= LUM34[2]:
                return self.command(steer(pos, LUM23))
            if age > 70:
                return IDLE
            direction = steer(pos, MUSHROOM) if distance > .85 else 0
            return self.command(direction | (JUMP if age < 17 else 0))
        if self.approach and frame.tick-self.approach >= 135:
            if frame.tick-self.approach >= 150:
                self.stop = "observation_end"
            return IDLE
        if self.approach and pos[2] >= LUM34[2]:
            return self.command(steer(pos, LUM23))
        if math.dist(pos[:2], MUSHROOM[:2]) < .7:
            return IDLE
        # Follow the corridor rather than running straight north until the last turn.
        fraction = min(1., max(0., (pos[1]+4-CORRIDOR[1])/(MUSHROOM[1]-CORRIDOR[1])))
        aim = tuple(a+fraction*(b-a) for a, b in zip(CORRIDOR, MUSHROOM))
        return self.command(steer(pos, aim))

    def command(self, mask):
        return tuple(mask if j == self.index else 0 for j in range(4))


def mushroom(lines, clock):
    """Require the attachment condition, then procedures 200, 67, 68, 73 on one frame."""
    wire = {native: tick for tick, native in clock.items()}
    pattern = ["eProc_FixePositionPerso", "eProc_ChangeComport",
               "eProc_ChangeComportReflex", "eProc_ChangeActionForce"]
    calls = {}
    checks = 0
    for line in lines:
        level, local, actor, rule, node, value = line.split()
        if level.lower() != LEVEL or actor != "17" or rule != "1" or int(local) not in wire:
            continue
        tick = wire[int(local)]
        if node == "eCond_HierIsSonOfActor":
            checks += 1
            if value == "1":
                calls[tick] = []
        elif tick in calls and node.startswith("eProc_") and value == "-1":
            calls[tick].append(node)
    events = [t for t, nodes in calls.items() if nodes == pattern]
    return dict(attachment_checks=checks, attached_ticks=list(calls), events=events)


def platform_riders(folder, frames):
    """Native PLATFORM tags identify riders independently of script targets."""
    world, = folder.glob("*.world.log")
    hits = []
    owners = None
    with world.open("rb") as stream:
        rows = hub.host_frames(stream, frames[0].tick, frames[-1].tick)
        for expected, frame in enumerate(frames, frames[0].tick):
            parts = next(rows, None)
            check(frame.tick == expected and parts and list(map(int, parts[b"KEYS"][:4])) == list(frame.held),
                  f"Missing or mismatched native keys at {frame.tick}")
            leases = tuple(map(int, parts[b"OWNERS"]))
            owners = owners or leases
            check(owners == leases and len(set(leases)) == 4 and min(leases) > 0 and parts[b"LIFE"][0] == b"0",
                  f"Changed owner or death at {frame.tick}")
            state, extra = parts[b"STATE"], parts[b"EXTRA"]
            points = (state[:3], state[4:7], extra[1:4], extra[6:9])
            check(all(tuple(map(float, raw)) == tuple(pos) for raw, pos in zip(points, frame.xyz)),
                  f"Native/peer position mismatch at {frame.tick}")
            for entry in parts.get(b"PLATFORM", ())[1:]:
                fields = entry.split(b",")
                if fields[0] == b"17" and fields[-1].startswith(b"R"):
                    mask = int(fields[-1][1:])
                    if mask:
                        hits.append((frame.tick, mask))
    return hits


def classify(frames, seat, events, riders=()):
    """Separate an observed native impulse from a snap, fall or ordinary jump."""
    i = seat-1
    close = [k for k, f in enumerate(frames) if near(f.xyz[i])]
    contacts = [t for t in events if any(abs(frames[k].tick-t) <= 2 for k in close)]
    if not close:
        fell = any(f.xyz[i][2] < MUSHROOM[2]-8 for f in frames)
        return dict(outcome="fall" if fell else "no_approach", events=events, recipient=None)
    ridden = [t for t, mask in riders if mask == 1 << i]
    target = (contacts or ridden or [frames[close[0]].tick])[0]
    k = next(k for k, f in enumerate(frames) if f.tick == target)
    start = frames[k].tick
    sample = frames[max(0, k-1):k+61]
    rising, snapped = [], []
    for j in range(4):
        # The script can put the primary at the mushroom before applying
        # velocity. Discard that discontinuity; measure subsequent motion.
        gain = steps = 0
        for before, after in zip(sample, sample[1:]):
            a, b = before.xyz[j], after.xyz[j]
            dz = b[2]-a[2]
            if after.tick != before.tick+1 or math.dist(a, b) > 2 or dz <= .001:
                if math.dist(a, b) > 2 and near(b) and j+1 not in snapped:
                    snapped.append(j+1)
                gain = steps = 0
                continue
            if not steps and ((contacts and before.tick-start > 12) or (j == i and not near(a))):
                continue
            gain += dz
            steps += 1
            if steps >= 4 and gain >= 3:
                rising.append(j+1)
                break
    manual = [f.tick for f in frames[max(0, k-60):k+61] if any(m & JUMP for m in f.held)]
    # Permit the *completed* first jump only with a real landing. A
    # continuous manual rise cannot qualify even if the script ran.
    approach = frames[max(0, k-60):k+1]
    landing = any(t in (start-1, start) for t in ridden)
    if manual and landing and manual[-1] <= start-4:
        arc = [f.xyz[i][2] for f in approach if f.tick >= manual[0]]
        descending = (arc and max(arc)-arc[0] >= 1.5 and max(arc)-min(arc[-4:]) > .25
                      and all(not any(m & JUMP for j, m in enumerate(f.held) if j != i) for f in approach))
        if descending:
            manual = []
    z = [f.xyz[i][2] for f in sample]
    if manual:
        outcome = "manual_jump"
    elif contacts and any(s != seat for s in rising):
        outcome = "wrong_recipient"
    elif contacts and any(s != seat for s in snapped):
        outcome = "wrong_reposition"
    elif rising:
        outcome = "native_launch" if contacts else "unconfirmed_rise"
    elif min(z) < frames[k].xyz[i][2]-3:
        outcome = "fall"
    elif landing and not contacts:
        outcome = "rider_no_launch"
    else:
        outcome = "no_launch"
    recipient = rising[0] if contacts and not manual and len(rising) == 1 else None
    return dict(outcome=outcome, events=events, near_tick=frames[close[0]].tick, rising=rising,
                snapped=snapped, recipient=recipient, landing=landing, response_tick=start,
                response_dz=[max(f.xyz[j][2] for f in sample)-sample[0].xyz[j][2] for j in range(4)],
                manual_ticks=manual, z_range=[min(z), max(z)])


class LoggedWriter:
    """Record actual socket writes, including heartbeat repeats and scene votes."""
    def __init__(self, client, stream):
        self.client, self.writer, self.stream = client, client.writer, stream

    def __getattr__(self, key):
        return getattr(self.writer, key)

    def write(self, data):
        self.writer.write(data)
        for line in data.decode("ascii").splitlines():
            if line.startswith(("INPUT", "SKIP ", "TIMED", "HEADING")):
                self.stream.write(json.dumps([self.client.slot, self.client.last.get(b"WORLD"), line])+"\n")


class Guest(CompassGuest):
    def __init__(self, *args):
        super().__init__(*args)
        self.details = {}
        self.pose = self.gate = self.credit = self.extra = None

    async def receive(self):
        line = await super().receive()
        kind, raw, tail = line.split(" ", 2)
        tick = int(raw)
        if kind == "KEYS":
            self.pose = tuple(map(int, tail.split()[8:]))
        elif kind == "EGATE":
            self.gate = int(tail)
        elif kind == "EXTRA":
            values = tail.split()
            self.extra = (int(values[4]), int(values[9]))
        elif kind == "CREDIT":
            self.credit = tuple(map(int, tail.split()))
        elif kind == "WORLD":
            check(self.extra and self.pose and self.gate is not None, f"Incomplete seat data at {tick}")
            hp = tuple(map(int, tail.split(" ", 2)[:2]))+self.extra
            self.details[tick] = (self.pose, self.gate, hp, self.credit, hashlib.sha256(line.encode()).hexdigest())
            self.pose = self.gate = self.credit = self.extra = None
        return line


def common(peers, tick, stream):
    rows = [(p.samples.get(tick), p.inventory.get(tick), p.client.details.get(tick)) for p in peers]
    agreed = len(rows) == 4 and rows.count(rows[0]) == 4 and all(rows[0])
    if not agreed:
        stream.write(json.dumps(dict(tick=tick, disagreement=rows))+"\n")
        raise RuntimeError(f"Missing or divergent peer at {tick}")
    (level, scene, frame), (flags, cells), (pose, gate, hp, credit, _) = rows[0]
    stream.write(json.dumps(dict(tick=tick, level=level, scene=scene, gate=gate, xyz=frame.xyz,
                                 held=frame.held, yaw=frame.yaw, pose=pose, hp=hp, credit=credit,
                                 flags=flags, cells=cells, world_sha256=[r[2][-1] for r in rows]),
                            allow_nan=False, separators=(",", ":"))+"\n")
    check(level == LEVEL and len(pose) == 4 and gate is not None, f"Wrong map or missing pose/gate at {tick}")
    return frame, not scene and not gate and min(hp) > 0, flags, cells


async def drive(party, options, args, folder, pilot, base, inputs):
    await party.wait(lambda: options.port, "No loopback listener", 20)
    for seat in range(1, 5):
        client = await Guest.connect(f"127.0.0.1:{options.port}", claim=True)
        peer = StoryPeer(client, None)
        party.peers.append(peer)
        check(client.slot == seat, "Changed seat")
        client.writer = LoggedWriter(client, inputs)
        peer.inventory = {}
        client.writer.write(b"ACTIVE\nSCENES\nEXTRA\nKEYS\nFLAGS\nCELLS\nCREDITS\nGATES\nDETAILS\n")
        await client.writer.drain()
        party.tasks.append(asyncio.create_task(peer.receive()))
    party.tasks.append(asyncio.create_task(party.send()))
    driver = party.peers[pilot.index].client
    tick = base
    with (folder/"frames.jsonl").open("x", buffering=1) as stream:
        while tick < base+args.limit and not pilot.stop:
            await party.wait(lambda: min(party.ticks()) > tick, "Missing shared frame", 30)
            end = min(min(party.ticks()), base+args.limit)
            while tick < end and not pilot.stop:
                tick += 1
                frame, free, flags, cells = common(party.peers, tick, stream)
                if not args.direct:
                    hub.inventory(flags[3], cells)
                if not driver.fixed:
                    driver.fix_axis()
                command = pilot.step(frame, free and driver.heading_ack, driver.details[tick][0])
            if tick == base+args.limit and not pilot.stop:
                pilot.stop = "limit"
                command = IDLE
            if command != party.inputs:
                party.inputs = command
                await asyncio.gather(*(p.client.send_extended(mask) for p, mask in zip(party.peers, command)))
    check(driver.timed_ack and driver.heading_ack, "No timed heading acknowledgement")


async def attempt(args, folder, pilot, base):
    stop = folder/"stop"
    mode = ["--level", "Learn_30"] if args.direct else ["--story", "--campaign", str(folder/"campaign.json")]
    options = host.parse_args(mode+["--players", "4", "--capacity", "4", "--port", "0",
                                    "--frames", str(args.limit+30), "--pause-budget", "0",
                                    "--trace-dir", str(folder), "--record-world", "--stop-file", str(stop)])
    options.on_ready = lambda port: setattr(options, "port", port)
    environment, session = host.engine_environment, host.session

    def watched(*params):
        env = environment(*params)
        env["OSO_AI_WATCH"] = ai_watch(17, 23, 33, 34, 1)
        env["OSO_WATER_TRACE"] = "1"
        return env

    async def preserve(box, *params):
        try:
            return await session(box, *params)
        finally:
            for name in ("game.log", "checkpoint.log", "checkpoint-state.entry", "checkpoint-state.log",
                         "checkpoint-state.bin", "wipe.txt", "campaign-rules-error.txt", "transition.txt"):
                if (box/name).is_file():
                    shutil.copyfile(box/name, folder/name)

    # Direct launches do not get --story's inherited diagnostic filtering.
    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_environment", watched), \
            patch.object(host, "session", preserve), (folder/"inputs.jsonl").open("x", buffering=1) as inputs:
        engine = asyncio.create_task(host.run(options))
        party = Party(engine, [])
        try:
            await asyncio.wait_for(drive(party, options, args, folder, pilot, base, inputs), 60+args.limit/20)
        finally:
            stop.touch()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks, return_exceptions=True)
            try:
                await asyncio.wait_for(asyncio.gather(*(p.client.close() for p in party.peers),
                                                      return_exceptions=True), 5)
            finally:
                await engine


def analyze(folder, pilot, *, gate_activity=False):
    trace, = folder.glob("*.trace")
    frames = pilot.frames
    check(frames, "Missing four-peer evidence")
    first, last = frames[0].tick, frames[-1].tick
    clock = hub.clocks([trace], first, last, 0, hub.ONWARD)
    riders = platform_riders(folder, frames)
    # Determine relevance from validated positions and native rider tags,
    # never from the presence of the file or a prior summary's outcome.
    approach = bool(riders) or any(near(pos) for f in frames for pos in f.xyz)
    ai = trace.with_suffix(".trace.ai")
    required = approach or gate_activity
    if required or ai.exists():
        check(not required or (ai.is_file() and ai.stat().st_size),
              f"Missing mandatory {ai.name} for mushroom or gate activity")
        with ai.open() as stream:
            report = mushroom(stream, clock)
        check(not approach or report["attachment_checks"], f"Missing actor 17 checks in {ai.name}")
    else:
        report = mushroom((), clock)
        report["ai_missing"] = True
    report["rider_windows"] = []
    for tick, mask in riders:
        windows = report["rider_windows"]
        if windows and windows[-1][1]+1 == tick and windows[-1][2] == mask:
            windows[-1][1] = tick
        else:
            windows.append([tick, tick, mask])
    report.update(classify(frames, pilot.index+1, report["events"], riders))
    report["held_jump_ticks"] = [f.tick for f in frames if f.held[pilot.index] & JUMP]
    life = trace.with_suffix(".life.log")
    if life.exists():
        # A SWIM log row can mean water contact alone. Keep it separate
        # from a validated MOVE1 swim flag and from the native reflex.
        contact = []
        with life.open() as stream:
            for line in stream:
                row = line.split()
                if (row[:1] == ["SWIM"] and int(row[2]) == pilot.index+1 and row[3:] == ["0", "0", "1"]
                        and first <= int(row[1]) <= last):
                    contact.append(int(row[1]))
        if contact:
            report["contact_only"] = dict(first=contact[0], last=contact[-1], samples=len(contact))
    movement = trace.with_suffix(".movement.log")
    if movement.exists() and pilot.index:
        # MOVE1 samples guest dynamics before integration: the pose and
        # position on step N+1 describe WORLD N, but the mask is for N+1.
        swim = []
        with movement.open() as stream:
            for line in stream:
                row = line.split()
                if row[0] != "MOVE1" or int(row[2]) != pilot.index+1 or row[4].lower() != LEVEL:
                    continue
                tick = int(row[1])-1
                if first <= tick <= last and int(row[9]) & 2:
                    check(math.dist(tuple(map(float, row[11:])), frames[tick-first].xyz[pilot.index]) < .001,
                          f"Unmatched native swim position at {tick}")
                    swim.append(tick)
        if swim:
            report["swim"] = dict(first=swim[0], last=swim[-1], samples=len(swim))
            if swim[-1] >= last-1 and report["outcome"] == "no_approach":
                report["outcome"] = "swim_exit_incomplete"
        elif report["outcome"] == "no_approach" and report.get("contact_only", {}).get("samples", 0) >= 3:
            report["outcome"] = "water_contact_without_swim"
    report["closest"] = {name: min(math.dist(f.xyz[pilot.index], point) for f in frames)
                         for name, point in (("mushroom17", MUSHROOM), ("lum34", LUM34), ("lum23", LUM23))}
    report["heading_samples"] = 0
    for path in folder.glob("*.heading.log"):
        with path.open() as stream:
            for line in stream:
                row = line.split()
                if (row[0] == "HEADING1" and int(row[2]) == pilot.index+1 and row[4].lower() == LEVEL
                        and int(row[5]) & 15 and int(row[6]) and int(row[7]) and row[8] == "16385"
                        and math.dist(tuple(map(float, row[9:])), (0, 1)) < .0005):
                    report["heading_samples"] += 1
    return report


def audit(folder):
    """Read-only rider and launch comparison, including incomplete recordings."""
    start = json.loads((folder/"start.json").read_bytes())
    pilot = Pilot(start["seat"])
    with (folder/"frames.jsonl").open() as stream:
        for tick, line in enumerate(stream, start["base"]+1):
            row = json.loads(line)
            check(row["level"] == LEVEL and row["tick"] == tick and
                  len(row["world_sha256"]) == 4 and len(set(row["world_sha256"])) == 1,
                  f"Missing peer agreement at {tick}")
            pilot.frames.append(Frame(tick, row["xyz"], row["held"], row["yaw"]))
    report = analyze(folder, pilot)
    report.update(seat=start["seat"], host_sha256=start["host_sha256"], shared_ticks=len(pilot.frames))
    return report


async def record(args):
    root = ROOT/"buildlogs/evidence"
    root.mkdir(exist_ok=True, parents=True)
    prefix = "diagnostic-direct-learn30-" if args.direct else "learn30-route-"
    folder = Path(tempfile.mkdtemp(prefix=prefix, dir=root))
    print("Evidence", folder, flush=True)
    pilot = Pilot(args.seat)
    summary = dict(complete=False, seat=args.seat, limit=args.limit, direct=args.direct)
    try:
        start = stage(args, folder)
        start.update(seat=args.seat, limit=args.limit, host_sha256=host_hash(HOST), pilot_revision=5)
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        try:
            await attempt(args, folder, pilot, start["base"])
        finally:
            if pilot.frames:
                try:
                    summary.update(analyze(folder, pilot))
                except (OSError, RuntimeError, ValueError, IndexError) as exc:
                    summary["analysis_error"] = str(exc)
        check(host_hash(HOST) == start["host_sha256"], "Host changed during pilot")
        if not args.direct:
            check(hashes(args.arrival) == start["files"], "Original save changed")
            hub.check_receipts(folder, start["receipt"])
            if not start["base"]:
                check(host_hash(folder/"checkpoint-state.entry") == start["entry_sha256"], "Wrong restored entry")
        check(not any((folder/name).exists() for name in ("wipe.txt", "campaign-rules-error.txt", "transition.txt")),
              "Unexpected visit boundary")
        check(pilot.stop == "observation_end" and pilot.frames[-1].held == IDLE
              and pilot.move and pilot.passed and pilot.approach and summary.get("heading_samples")
              and summary.get("landing") and summary.get("outcome") == "native_launch"
              and summary.get("recipient") == args.seat,
              "Incomplete mushroom approach or launch")
        summary["complete"] = True
    except BaseException as exc:
        summary["error"] = repr(exc)
        raise
    finally:
        summary.update(shared_ticks=len(pilot.frames), corridor_tick=pilot.passed, approach_tick=pilot.approach,
                       span_alignment_tick=pilot.aligned, span_end_tick=pilot.span_end, fallback_tick=pilot.fallback,
                       movement=pilot.move, stop=pilot.stop or ("error" if "error" in summary else "limit"))
        (folder/"summary.json").write_text(json.dumps(summary, indent=2, allow_nan=False))
        print(json.dumps(summary, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--audit", type=Path, help="Recheck captured rider and launch evidence offline")
    mode.add_argument("--arrival", type=Path, help="Earned hub_resume_probe select folder")
    mode.add_argument("--direct", action="store_true", help="Diagnostic only; start Learn_30 without a save")
    cli.add_argument("--hub", type=Path, help="Mapmonde source for the arrival")
    cli.add_argument("--earned-from", type=Path, help="Learn_10 five-Lum checkpoint")
    cli.add_argument("--first-cage", type=Path, help="Origin for a restored five-Lum route")
    cli.add_argument("--seat", type=int, choices=range(1, 5), default=2)
    cli.add_argument("--limit", type=int, default=1200, help="Shared tick budget (120..2400)")
    args = cli.parse_args(argv)
    if not args.arrival and any((args.hub, args.earned_from, args.first_cage)):
        cli.error("Campaign sources require --arrival")
    if args.arrival and not (args.hub and args.earned_from):
        cli.error("--arrival requires --hub and --earned-from")
    if not 120 <= args.limit <= 2400:
        cli.error("--limit must be in 120..2400")
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.audit:
        print(json.dumps(audit(args.audit), indent=2, allow_nan=False))
    else:
        asyncio.run(record(args))
