"""Private four-seat Rhop_10 shell loss and same-listener level restart.

python -B -m qa.razor_restart --record [--frames 24500]
python -B -m qa.razor_restart --audit FOLDER [--shared-required]

Only --record launches the host. Frames is the total, including the second
intro. A direct start has no Story, completion or victory authority.
"""
import argparse
import asyncio
from collections import deque
from contextlib import ExitStack, contextmanager, redirect_stdout
import json
import math
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
from unittest.mock import patch

from campaign.compile_events import parse_trace, require
from net import host
from net.protocol import frame_key
from net.server import INPUT_AGE
from qa import razor_flight as flight, razor_live as live, razor_victory as victory
from qa.astro_route import INPUT_LIFETIME, mailboxes, relay_inputs
from qa.ending_handoff import digest, inventory, one_file
from qa.razor_intermission import Frame, groups, lines


MANUAL = dict(pilot=4, watch=[1, 18, 20, 24, 49, 51, 55, 61],
              subscription="VEHICLE", mounted="neutral, LEFT 18..29, neutral")
WATCH = ",".join(map(str, MANUAL["watch"]))
PROBE = 5160
BLOCKED = tuple(n for n in live.FORBIDDEN + live.RECEIPTS if n != "wipe.txt") + (
    "razor-victory.tmp", "wipe-evidence.bin", "wipe-applied.bin", "restore.txt",
    "restore-result.txt", "checkpoint-state.entry", "campaign.json")
CHANNELS = b"LIFE CREDIT EXTRA SCENE MAXHP FLAGS CELLS OWNERS HEADING SAMPLES KEYS EGATE STATE WORLD".split()


def packet(seq, tick, seat, frame, base, mounted):
    """Local AI clock for aiming, absolute socket clock for TIMED."""
    local = tick-base
    if not tick or (base and local >= PROBE):
        mask, heading = 0, 1
    elif frame.get(b"VEHICLE", [])[:7] == live.MOUNT:
        require(not base and mounted, "unexpected second mount")
        mask = live.LEFT if seat == 1 and 18 <= tick-mounted < 30 else 0
        heading = 1
    else:
        mask, heading = live.command(local, seat, frame, 4)
    return b"INPUTT %d %d %d %d\n" % (seq, mask, tick, heading)


async def drive(reader, writer, seat, greeting, folder):
    """Each peer observes only its own stream. No reconnect or second LEVEL."""
    with (folder/f"peer-{seat}.log").open("xb") as log:
        log.write(greeting)
        writer.write(live.SUBSCRIBE + b"VEHICLE\n")
        await writer.drain()
        for expected in live.HELLO:
            row = await reader.readline()
            log.write(row)
            require(row == expected+b"\n", f"P{seat} subscription failed")
        seq = tick = base = mounted = dead = 0
        frame = {}

        async def send(source):
            nonlocal seq
            seq += 1
            row = packet(seq, source, seat, frame, base, mounted)
            writer.write(row)
            log.write(row)
            await writer.drain()

        async def loading():
            # A zero-source heartbeat retains the lease during process startup.
            # It is never a gameplay sample, nor part of the old WORLD prefix.
            while True:
                await send(0)
                try:
                    return await asyncio.wait_for(reader.readline(), .15)
                except asyncio.TimeoutError:
                    pass

        row = await loading()
        log.write(row)
        require(row == b"LEVEL 1 Rhop_10\n", "expected fresh Rhop_10")
        while True:
            if dead == 90 and not frame:
                require(not base, "second party wipe")
                base, dead = tick, 0
                row = await loading()
            else:
                row = await reader.readline()
            if not row:
                return
            log.write(row)
            kind, stamp, *fields = row.split()
            require(int(stamp) == tick+1 and kind not in frame, "mixed socket frames")
            frame[kind] = fields
            if kind == b"WORLD":
                tick += 1
                dead = dead+1 if frame[b"LIFE"][0] == b"15" else 0
                if tick % 3 == 0:
                    if not mounted and frame.get(b"VEHICLE", [])[:7] == live.MOUNT:
                        mounted = tick
                    await send(tick)
                frame = {}


@contextmanager
def observe(work, folder):
    """Rotate diagnostic paths only. Tee the supervisor's actual bounded read."""
    trace, read = host.engine_trace, host.read_bounded
    events = folder/"supervisor.jsonl"

    def event(*fields):
        with events.open("a", encoding="ascii") as out:
            print(json.dumps(fields), file=out)

    def launch(env, box, level, rules, directory):
        base = env.get("OSO_TICK_BASE", "0")
        dest = folder/("first" if base == "0" else "second")
        require(box == work and directory == folder and level == env["OSO_EXPECT_MAP"] == live.LEVEL
                and rules == live.RULES and env["OSO_AI_WATCH"] == WATCH
                and all(env[k] == "1" for k in ("OSO_RESTART", "OSO_CAMPAIGN", "OSO_HEALTH_TRANSFER"))
                and not any(k.startswith("OSO_TEST_") for k in env)
                and not {"OSO_ENTRY", "OSO_HEALTH_ENTRY", "OSO_WIPE_DELTA", "OSO_CREDITS_ENTRY"} & env.keys()
                and not (box/"wipe.txt").exists() and not any((box/n).exists() for n in BLOCKED),
                "unexpected launch, recovery ticket or receipt")
        require(not list(dest.glob("*.trace")), "extra engine")
        if base != "0":
            # Keep the first engine's append-mode logs intact, including OSRI1.
            for key, path in live.environment(work, dest, live.FLIGHT).items():
                if key.startswith("OSO_") and key.endswith("_LOG"):
                    env[key] = path
        path = trace(env, box, level, rules, dest)
        event("launch", path.name, base, env["OSO_HEALTH_EPOCH"], env["OSO_WIPE_RUN"])
        return path

    def tee(path, limit):
        raw = read(path, limit)
        if path == work/"wipe.txt":
            with (folder/"first"/path.name).open("xb") as out:
                out.write(raw)
            event("read", path.name, raw.hex())
            require(not any((work/n).exists() for n in BLOCKED), "conflicting wipe evidence")
        return raw

    with patch.object(host, "engine_trace", launch), patch.object(host, "read_bounded", tee):
        yield


async def session(work, folder, frames):
    args = host.parse_args(["--level", live.LEVEL, "--players", "4", "--capacity", "4",
                            "--port", "0", "--persistent", "--trace-dir", str(folder),
                            "--rules", str(live.RULES), "--record-world", "--frames", str(frames),
                            "--pause-budget", "0"])
    closed = asyncio.Event()
    engine = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], [engine]
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("host stopped before listen")
            await asyncio.sleep(.02)
        for seat in live.SEATS:
            reader, writer = await asyncio.open_connection(str(args.bind), args.port)
            writer.write(b"JOIN\n")
            await writer.drain()
            greeting = await reader.readline()
            peers.append((reader, writer, greeting))
            require(greeting == b"ID %d\n" % seat, "wrong seat assignment")
        tasks.extend(asyncio.create_task(drive(r, w, i, hello, folder))
                     for i, (r, w, hello) in enumerate(peers, 1))
        await asyncio.gather(*tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for _, writer, _ in peers:
            writer.close()
        await asyncio.gather(*(w.wait_closed() for _, w, _ in peers), return_exceptions=True)


def prefixes(folder, base, *, save=False):
    """Literal, contiguous byte prefixes for the unmodified single-visit auditor."""
    world = one_file(folder, "*.world.log")
    for path in [world, *(folder/f"peer-{i}.log" for i in live.SEATS)]:
        dest = folder/"first"/path.name
        with path.open("rb") as src, dest.open("xb" if save else "rb") as copy:
            for row in src:
                if row.startswith(b"WORLD %d " % base):
                    if path != world and base % 3 == 0:
                        row += src.readline()
                    if save:
                        copy.write(row)
                    else:
                        require(copy.read() == row, f"wrong {path.name} wipe cut")
                    break
                if save:
                    copy.write(row)
                else:
                    require(copy.readline() == row, f"changed {path.name} prefix")
            else:
                raise ValueError(f"missing wipe in {path.name}")
            require(src.read(1), f"missing restart in {path.name}")


def record(frames):
    require(18000 <= frames <= 216000, "use a total budget of 18000..216000")
    victory.verify_scripts()
    exe = live.ROOT/"patched/build/Release/Rayman2.exe"
    binary, rules = digest(exe), digest(live.RULES)
    require(not any(line.lower().split()[:1] == ["rhop_10"]
                    for line in live.RULES.read_text().splitlines()), "unexpected Rhop rule")
    root = live.ROOT/"buildlogs/evidence"
    root.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-razor-restart-", dir=root))
    print("Evidence", folder, flush=True)
    first = folder/"first"
    first.mkdir()
    (folder/"second").mkdir()
    plan = dict(level=live.LEVEL, players=4, frames=frames, pilot=4,
                host_sha256=binary, rules_sha256=rules)
    (first/"route.json").write_text(json.dumps(plan), encoding="ascii")
    (first/"manual.json").write_text(json.dumps(MANUAL), encoding="ascii")
    with tempfile.TemporaryDirectory(prefix="oso-razor-restart-") as tmp:
        work = Path(tmp)
        env = live.environment(work, first, live.FLIGHT)
        env["OSO_INPUT_AUDIT"] = str(folder)
        with patch.dict(os.environ, env, clear=True), observe(work, folder), \
                (folder/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
            try:
                asyncio.run(asyncio.wait_for(session(work, folder, frames), 180+frames/15))
            finally:
                live.preserve(work, folder)
                for name in BLOCKED:
                    if (work/name).is_file() and not (folder/name).exists():
                        shutil.copyfile(work/name, folder/name)
    require((binary, rules) == (digest(exe), digest(live.RULES)), "host or rules changed")
    trace = one_file(first, "*.trace")
    shutil.copyfile(trace.with_suffix(".impact.log"), first/"impact.log")
    prefixes(folder, int((first/"wipe.txt").read_bytes()), save=True)
    (folder/"handoff.json").write_text(json.dumps(inventory(folder), indent=2), encoding="ascii")
    return folder


def loss(first, *, shared_required=False):
    """Require the full flight verdict including the typed-null #24 branch."""
    require(json.loads((first/"manual.json").read_bytes()) == MANUAL and
            json.loads((first/"route.json").read_bytes())["pilot"] == 4, "wrong manual policy")
    result = flight.audit(first, restart=True, shared_required=shared_required)
    ride = result["flight"]
    require(result["flight_verified"] and result["loss_verified"] and not result["missing"]
            and result["mounted_pilot_verified"] and ride.get("default_placement")
            and ride["callback"] == 24 and not result["handback_verified"]
            and (not shared_required or result["shared_verified"]),
            "unverified #24 default loss: " + "; ".join(result["missing"]))
    base = ride["wipe"]
    require((first/"wipe.txt").read_bytes() in (b"%d\n" % base, b"%d\r\n" % base),
            "wrong wipe bytes")
    # Pilot 4 permits manual input in the legacy reader. Require precisely
    # the observed intervention here, starting on the first *send* on #24.
    start = ride["installed"] + (-ride["installed"]) % 3
    stop = ride["last_flight"]
    with (first/"peer-1.log").open("rb") as stream:
        actual = [tuple(map(int, row.split()[2:])) for row in stream
                  if row.startswith(b"INPUTT ") and start <= int(row.split()[3]) <= stop]
    require(stop >= start+30 and actual == [(live.LEFT if 18 <= t-start < 30 else 0, t, 1)
                                          for t in range(start, stop+1, 3)], "wrong #24 left pulse")
    turn = ride["directional_sample"]
    require(ride["neutral"] < turn <= stop and
            ride["default_placement"]["accepted"] == ride["loss"] == base-89,
            "unpaired steering or death")
    # Pilot 4's original checker stops at the threshold. Demand the bank/yaw
    # dispatch and changed published basis on the same applied LEFT sample.
    trace = one_file(first, "*.trace")
    with trace.with_suffix(".trace.ai").open("rb") as stream:
        ops = [(int(rule), op.decode("ascii"), int(result))
               for row in stream if row.startswith(b"Rhop_10 %d 24 " % turn)
               for rule, op, result in [row.split()[3:]]]
    with one_file(first, "*.world.log").open("rb") as stream:
        previous, current = [row.split()[2:] for row in stream
                             if row.startswith((b"VEHICLE %d " % (turn-1), b"VEHICLE %d " % turn))]
    i = ops.index((3, "eProc_ReadAnalogJoystick", -1))+1
    require(flight.axis_effects(turn, ops[i:], previous, current) == (False, True),
            "missing native LEFT turn")
    require(len(result["verified_returns"]) == 3 and
            all(h["owner"] == h["rebound"]["lease"] == 3 for h in result["verified_returns"]),
            "wrong rebound attribution")
    return result


def supervisor(folder, base):
    first, second = [one_file(folder/n, "*.trace") for n in ("first", "second")]
    world = one_file(folder, "*.world.log")
    require(set(folder.rglob("*.trace")) == {first, second} and first.name != second.name
            and set(folder.rglob("*.world.log")) == {world, first.parent/world.name}
            and list(folder.rglob("wipe.txt")) == [first.parent/"wipe.txt"]
            and not any(p.name in BLOCKED or p.name.endswith(".victory.log") for p in folder.rglob("*")),
            "extra launch, restore, transition or completion")
    old, read, new = [json.loads(row) for row in lines(folder/"supervisor.jsonl")]
    require(len(old) == len(new) == 5 and old[:3] == ["launch", first.name, "0"]
            and new[:3] == ["launch", second.name, str(base)]
            and old[3] == new[3] and 0 < int(old[3]) < 2**64 and old[4] != new[4]
            and all(re.fullmatch("[0-9a-f]{32}", row[4]) for row in (old, new))
            and read == ["read", "wipe.txt", (first.parent/"wipe.txt").read_bytes().hex()],
            "unpaired launch, listener epoch or wipe read")
    log = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    require(len(log) == 9 and re.fullmatch(r"READY [1-9]\d{0,4}", log[1])
            and 0 < int(log[1].split()[1]) <= 65535, "wrong listener history")
    root = Path(log[-1][len("Recorded host world "):]).parent
    require(log == ["Waiting for 4 active player(s) on 127.0.0.1", log[1], "Starting Rhop_10",
                    f"Recording Rhop_10 in {root/'first'/first.name}", "CAMPAIGN 1 Rhop_10 1",
                    "Team wipe. Restarting Rhop_10 from the level start.",
                    f"Recording Rhop_10 in {root/'second'/second.name}", "Session complete",
                    f"Recorded host world {root/world.name}"], "unexpected supervisor history")
    return second


class Peer(live.Peer):
    """One greeting and monotone sequence space across both processes."""
    def __init__(self, stream, seat, base, mounted, relay, polls):
        self.base, self.start = base, mounted
        self.received, self.commits = relay
        self.polls = polls
        self.axes, self.applied, self.opening = {}, {}, {}
        self.neutral = self.release = None
        self.delayed = 0
        super().__init__(stream, seat, live.FLIGHT)  # strict VEHICLE subscription

    def input(self, row, tick, frame):
        seq = len(self.sent)+1
        base = self.base if tick > self.base else 0
        require(row+b"\n" == packet(seq, tick, self.seat, frame, base, self.start),
                f"wrong P{self.seat} command at {tick}")
        mask, heading = int(row.split()[2]), int(row.split()[4])
        self.sent[seq] = tick, mask
        self.axes[seq] = heading
        src, key, at = self.received[self.seat][seq]
        require((src, key) == (tick, mask) and (not src or src <= at <= src+INPUT_AGE
                and (src > self.base or at <= self.base)), f"wrong P{self.seat} receive {seq}")

    def check(self, tick, rows, frame):
        seat = self.seat
        if tick == self.base+1:
            previous = len(self.sent)
            while self.stream.peek(1)[:1] == b"I":
                self.input(live.read_line(self.stream), 0, {})
            require(len(self.sent) > previous, f"P{seat} missing restart heartbeat")
        super().check(tick, rows, frame)
        owner, seq = map(int, frame[b"SAMPLES"][2*seat-2:2*seat])
        if not seq:
            require(not owner, f"P{seat} empty sample with owner at {tick}")
            return
        source, key = self.sent[seq]
        at, lease, mask = self.commits[seat, seq]
        # A TIMED source is on the socket clock. The native lifetime starts
        # when the engine reads a new sequence; mailboxes() checks POLL age.
        # Keep the tighter end-to-end bound for the opening, ride and restart.
        limit = INPUT_AGE if PROBE < source <= tick < self.start else INPUT_LIFETIME
        require(owner == lease == seat and source <= at < tick <= source+limit
                and key == mask and self.polls.get((tick, seat)) == (seq, seat, key)
                and (tick <= self.base or source > self.base), f"P{seat} unmatched poll at {tick}")
        self.delayed += tick-source > INPUT_LIFETIME
        local = tick-self.base
        if 5012 < tick < 5082:
            self.opening[tick] = seq, key, self.axes[seq]
        if source >= self.base+PROBE and self.release is None:
            require(not key and local <= PROBE+24, f"P{seat} missing fresh release")
            self.release = tick
        if 0 < local <= PROBE:
            if not key and source >= self.base+5007 and self.neutral is None:
                self.neutral = tick
            if key:
                require(self.neutral and source > self.base+5012, f"P{seat} not rearmed")
            self.applied[local] = seq, key, self.axes[seq]


def ordered(stream, base, end, poses):
    """Keep global stamps and native publication order, including optional rows."""
    tick, rows = 1, {}
    for raw in stream:
        kind, stamp = frame_key(raw)
        require(stamp == tick and kind not in rows and raw.endswith(b"\n"),
                f"mixed host rows at {tick}")
        rows[kind] = raw.split()[2:]
        if kind == b"WORLD":
            order = CHANNELS.copy()
            if b"VEHICLE" in rows:
                order.insert(order.index(b"OWNERS"), b"VEHICLE")
            if b"PLATFORM" in rows:
                order.insert(-1, b"PLATFORM")
            require(list(rows) == order and rows[b"STATE"][3] == b"1" and rows[kind][3] == b"0",
                    f"incomplete or reordered host frame {tick}")
            local = tick-base
            if local > 0:
                state, extra = rows[b"STATE"], rows[b"EXTRA"]
                hp = rows[kind][:2]+[extra[4], extra[9]]
                caps = rows[b"MAXHP"]+[extra[5], extra[10]]
                require(rows[b"LIFE"] == [b"0"]*5 and caps == [b"30"]*4
                        and all(0 < int(h) <= 30 for h in hp) and (local > PROBE or hp == [b"12"]*4)
                        and rows.get(b"VEHICLE") == (flight.ZERO if local >= 5007 else None)
                        and (local > 5012 or rows[b"KEYS"][:4] == [b"0"]*4),
                        f"wrong respawn, hold or activation at {tick}")
                if 3 <= local < 5007:
                    require(rows[b"SAMPLES"] == [b"0"]*8, f"sample during restarted intro at {tick}")
                poses[local] = [tuple(map(float, pos)) for pos in
                                (state[:3], state[4:], extra[1:4], extra[6:9])]
            rows, tick = {}, tick+1
        yield raw
    require(not rows and tick == end+1, "short or extra WORLD")


def controls(trace, peers, poses, base, length):
    """Bind renewed movement to native on-foot heading dispatch after landing."""
    applied = {s: [] for s in live.SEATS}
    borrowed = {}
    previous = 0
    for row in lines(trace.with_suffix(".movement.log")):
        fields = row.split()
        local, seat, lease = map(int, fields[1:4])
        require(len(fields) == 14 and fields[0] == "MOVE1" and fields[4] == live.LEVEL
                and max(1, previous) <= local <= length and seat == lease in (2, 3, 4),
                "wrong MOVE1 clock or lease")
        previous = local
        if 5040 <= local <= 5145:
            require((local, seat) not in borrowed, "duplicate native movement sample")
            borrowed[local, seat] = int(fields[5]), int(fields[7])
    previous = 0
    for row in lines(trace.with_suffix(".heading.log")):
        kind, step, slot, lease, level, key, owner, seq, axis, x, y = row.split()
        local, seat = int(step), int(slot)
        require(kind == "HEADING1" and level == live.LEVEL and seat in live.SEATS
                and max(1, previous) <= local <= length, "wrong HEADING1 clock or seat")
        previous = local
        if not 5040 <= local <= 5145:
            continue
        angle = (int(axis)-1)*math.tau/65536
        require(slot == owner == lease and peers[seat-1].applied.get(local) ==
                (int(seq), int(key), int(axis)) and int(key) & live.UP
                and (seat == 1 or borrowed.get((local, seat)) == (int(key), int(key)))
                and math.dist((float(x), float(y)), (math.cos(angle), math.sin(angle))) < .001
                and (not applied[seat] or applied[seat][-1] < local),
                f"unmatched native P{seat} heading at {local}")
        applied[seat].append(local)
    proof = []
    for p in peers:
        seat = p.seat
        ticks = applied[seat]
        fire = [t for t, (_, key, _) in p.applied.items() if key & live.FIRE]
        require(p.neutral and fire and len(ticks) >= 30 and ticks[-1]-ticks[0] >= 60,
                f"no sustained P{seat} control")
        start, stop = poses[ticks[0]][seat-1], poses[ticks[-1]][seat-1]
        require(abs(start[2]) < 10 and abs(stop[2]) < 10 and start[1]-stop[1] > 4,
                f"no P{seat} travel after landing")
        proof.append(dict(seat=seat, neutral=p.neutral, fire=base+fire[0],
                          first_heading=base+ticks[0], last_heading=base+ticks[-1],
                          dispatches=len(ticks), travel=math.dist(start, stop)))
    return proof


def restart_movie(path, base, length, scenes):
    """Only the new intro; local OSRI groups, continuous socket stamps."""
    with path.open("rb") as stream:
        for t, _, frame, *_ in groups(stream):
            intro = 3 <= t < 5007
            token = base+1 if intro else 0
            require(t <= length and scenes[t] == token and
                    frame == Frame(base+t, token, 50 if intro else 0, 0, 1),
                    f"wrong restarted OSRI1 clock or movie at {base+t}")
    require(t == length, "short restart OSRI1")


def restart(trace, base, end, wire, peers, poses):
    length = end-base
    raw = trace.read_bytes()
    visit, = parse_trace(raw)
    require(length >= PROBE and raw.endswith(b"\n") and raw.splitlines()[0] == b"VISIT 1 Rhop_10"
            and not any(visit[k] for k in ("boundary", "entries", "releases", "applied", "credits"))
            and not any(x["actor"] in (1, 20, 24) for x in visit["retired"]+visit["removed"])
            and all(1 <= t <= length for _, t, _ in visit["rows"]), "wrong fresh second visit")
    edges = [(t, key[1:]) for _, t, key in visit["rows"]]
    require([(t, key[1:]) for t, key in edges if key[0] == 50] ==
            [(1, (15, 39, 0, 1, 6)), (3, (15, 39, 0, 6, 4)), (5007, (15, 39, 0, 4, 2))]
            and list(visit["automatic"].values()) == [("SCENE", 50, base+1), ("END_SCENE", 50, base+1)]
            and not any(key[0] in (24, 51, 55) for _, key in edges)
            and (1, (1, 0, 0, 1, 1, 14)) in edges and (5007, (1, 0, 0, 1, 14, 4)) in edges
            and [(t, key[4:]) for t, key in edges if key[:4] == (20, 16, 19, 0)][:3] ==
            [(1, (1, 20)), (5012, (20, 17)), (5082, (17, 2))], "missing native restart edges")
    clocks = [r for r in lines(trace.with_suffix(".interaction.log")) if r.startswith("LEVEL ")]
    require(len(clocks) == length and all(r == f"LEVEL {base+t} {t} Rhop_10"
            for t, r in enumerate(clocks, 1)), "discontinuous interaction clock")
    life = lines(trace.with_suffix(".life.log"))
    require([r for r in life if r.startswith("PAUSE ")] == flight.INTRO
            and all(r.startswith(("LIFE ", "PAUSE ")) for r in life)
            and [int(r.split()[1]) for r in life if r.startswith("LIFE ")] == list(range(60, length+1, 60))
            and all(len(r.split()) == 7 and r.split()[2] == "0" for r in life if r.startswith("LIFE "))
            and "LIFE 5100 0 0 15 15 0" in life, "wrong restart LIFE history")
    calls = lines(trace.with_suffix(".trace.ai"))
    previous = 1
    for row in calls:
        level, step, actor, rule, op, result = row.split()
        require(level == live.LEVEL and previous <= int(step) <= length
                and not op.startswith(("eProc_ChangeMap", "RAZOR_NULL_P92")), "wrong restart AI")
        previous = int(step)
    setup, pools, scenes, _, _ = victory.setup_and_pools(visit, calls, wire, base+1)
    restart_movie(trace.parent/"intermission.log", base, length, scenes)
    require(setup["paired"] == length and setup["handoff"] == 5007 and setup["collider_checks"]
            and setup["activation"] == setup["pool"] == 5012 and pools[5011] == (10, 0)
            and pools[5013] == pools[5082] == (60, 60), "no renewed scaled pursuit")
    proof = controls(trace, peers, poses, base, length)
    return dict(first=base+1, handoff=base+5007, activation=base+5012, pursuit=base+5082,
                control=proof, last=end)


def opening_controls(trace, peers):
    """Prove native use separately from allocation; never supply a missing shot."""
    pads = {}
    for row in lines(trace.with_suffix(".movement.log")):
        fields = row.split()
        tick, seat, lease = map(int, fields[1:4])
        if 5012 < tick < 5082:
            require(seat == lease and (tick, seat) not in pads, "wrong opening guest lease")
            pads[tick, seat] = int(fields[5]), int(fields[7])
    fire = {s: [] for s in live.SEATS}
    previous = 0
    for row in lines(trace.with_suffix(".heading.log")):
        kind, step, slot, lease, level, key, owner, seq, axis, x, y = row.split()
        tick, seat, mask = int(step), int(slot), int(key)
        require(kind == "HEADING1" and level == live.LEVEL and seat in live.SEATS
                and max(1, previous) <= tick, "wrong first heading history")
        previous = tick
        if 5012 < tick < 5082 and mask & live.FIRE:
            angle = (int(axis)-1)*math.tau/65536
            require(slot == lease == owner and peers[seat-1].opening.get(tick) ==
                    (int(seq), mask, int(axis)) and (seat == 1 or pads.get((tick, seat)) == (mask, mask))
                    and math.dist((float(x), float(y)), (math.cos(angle), math.sin(angle))) < .001
                    and (not fire[seat] or fire[seat][-1] < tick), "wrong native opening FIRE")
            fire[seat].append(tick)
    require(all(fire.values()) and any(a < t < b and not key & live.FIRE and pads.get((t, 4)) == (key, key)
            for a, b in zip(fire[4], fire[4][1:]) for t, (_, key, _) in peers[3].opening.items()),
            "missing native opening FIRE or separated P4 presses")
    return [fire[s] for s in live.SEATS]


def shot_sources(rows, peers, base, length, first_bomb):
    """Tie both visits' opening allocations to fresh fire on the right lease."""
    previous = 0
    projectiles = {}
    for row in rows:
        p = row.split()
        require(len(p) == 12 and p[0] == "SHOT" and p[3] in ("ALLOC", "MARK", "EXPIRE", "RELEASE"),
                "malformed restart SHOT")
        if p[1] == "Menu" and not previous:
            continue
        tick = int(p[2])
        require(p[1] == live.LEVEL and max(1, previous) <= tick <= length, "wrong SHOT visit")
        previous = tick
        serial = int(p[5])
        if serial in projectiles:
            require(p[4:10] == projectiles[serial], "changed projectile identity or lease")
        if p[3] == "ALLOC" and tuple(p[10:]) == live.MODEL:
            seat, lease = map(int, p[7:9])
            require(seat == lease and seat in live.SEATS, "wrong projectile lease")
            projectiles[serial] = p[4:10]
            if tick < first_bomb:
                require(any(base+5012 < t <= base+tick <= t+INPUT_LIFETIME for t in peers[seat-1].fire),
                        f"unbacked P{seat} opening launch at {tick}")


def input_history(folder, end):
    """Join native reads to the latest actual relay write by shared QPC.

    The relay's last WORLD may lag simulation; it is not the engine's first
    observation of a command. An older sample may not survive a newer write.
    """
    polls = mailboxes(folder, end, complete=True)
    native = lines(folder/"native.input.log")
    writes = {seat: deque() for seat in live.SEATS}
    relay = relay_inputs(folder, ["1", "2", "3", "4"], writes=writes,
                         terminal=(end, int(native[-1].split()[1])))
    first_read = {}
    previous = tick = 0
    for row in native:
        kind, ns, *fields = row.split()
        ns = int(ns)
        require(ns >= previous, "reversed native clock")
        previous = ns
        if kind == "FRAME":
            tick += 1
            continue
        seat, seq, gen, mask = map(int, fields[:4])
        if fields[5] != "OK" or not gen:
            continue
        history = writes[seat]
        while len(history) > 1 and history[1][0] <= ns:
            history.popleft()
        require(history and history[0][0] <= ns and history[0][1] <= tick
                and history[0][2] == (seq, gen, mask), f"P{seat} superseded native poll after {tick}")
        age = tick - first_read.setdefault((seat, seq), tick)
        require(age == int(fields[4]) and age < INPUT_LIFETIME, f"P{seat} wrong native age after {tick}")
    return relay, polls


def audit(folder, *, shared_required=False):
    folder = Path(folder)
    require(inventory(folder) == json.loads((folder/"handoff.json").read_bytes()),
            "missing or changed recording")
    first = folder/"first"
    base = int((first/"wipe.txt").read_bytes())
    end = json.loads((first/"route.json").read_bytes())["frames"]
    second = supervisor(folder, base)
    prefixes(folder, base)
    result = loss(first, shared_required=shared_required)
    movie = result["observed"]["movie"]
    require(not movie or movie["token"] != base+1, "reused #51 token on restart")
    ride = result["flight"]
    relay, polls = input_history(folder, end)
    poses = {}
    with ExitStack() as stack:
        start = ride["installed"] + (-ride["installed"]) % 3
        peers = [Peer(stack.enter_context((folder/f"peer-{s}.log").open("rb")), s,
                      base, start, relay, polls) for s in live.SEATS]
        stream = stack.enter_context(one_file(folder, "*.world.log").open("rb"))
        paired = live.paired(ordered(stream, base, end, poses), peers, {})
        wire = (row for row in paired if int(row.split(None, 2)[1]) > base)
        renewed = restart(second, base, end, wire, peers, poses)
        result["isolation"]["native_fire"] = opening_controls(one_file(first, "*.trace"), peers)
        visit, = parse_trace(second.read_bytes())
        shots = lines(second.parent/"shot.log")
        renewed["isolation"] = live.verify_isolation(visit, shots)
        shot_sources(lines(first/"shot.log"), peers, 0, base, result["isolation"]["first_bomb"])
        shot_sources(shots, peers, base, end-base, renewed["isolation"]["first_bomb"])
        require(all(len(p.sent) == len(p.received[p.seat]) for p in peers), "extra relay input")
        for p, proof in zip(peers, renewed["control"]):
            require(p.release, f"missing P{p.seat} release after control probe")
            proof["release"] = p.release
    return dict(diagnostic=True, victory=False, campaign_completion=False, restart_verified=True,
                shared_verified=result["shared_verified"], movie=movie,
                host_sha256=result["host_sha256"], loss_verified=True, returns=result["verified_returns"],
                delayed_first_arena_samples=[p.delayed for p in peers],
                isolation=result["isolation"], ride_edges=result["ride_edges"], flight=ride, restart=renewed)


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--frames", type=int)
    cli.add_argument("--shared-required", action="store_true", help="Require a shared first-visit #51")
    args = cli.parse_args(argv)
    if args.frames is not None and not args.record:
        cli.error("--frames requires --record")
    if args.record and os.name != "nt":
        cli.error("--record requires the Windows native host")
    try:
        folder = record(24500 if args.frames is None else args.frames) if args.record else args.audit
        print(json.dumps(audit(folder, shared_required=args.shared_required), indent=2, allow_nan=False))
        return 0
    except flight.ERRORS + (RuntimeError, asyncio.TimeoutError) as error:
        print(f"NOT VERIFIED: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
