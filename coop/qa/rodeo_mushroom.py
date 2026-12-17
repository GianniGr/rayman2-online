"""Private Rodeo_40 diagnostic. No campaign progress.

python -B -m qa.rodeo_mushroom --record --seat 2
python -B -m qa.rodeo_mushroom --record --seat 1 --actor 63
python -B -m qa.rodeo_mushroom --capture PATH

Only --record starts a session. Actor 63 requires the lower 61 launch first.
All steering uses ordinary timed inputs from the selected socket's WORLD.
"""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import re
import struct
import tempfile
from unittest.mock import patch

from net import host
from net.client import Client
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require
from qa.learn30_route import JUMP, steer
from qa.parallel_live import HOST, host_hash
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows
from qa.shell_resume import SUBSCRIBE
from world.mushroom_profiles import LEVELS, native_profiles


MAP = "Rodeo_40"
SNA = f"{MAP}/{MAP}.sna"
SHA = LEVELS[MAP][0]
HEADING = 16385  # camera down = +Y; left runs east
SPAWN = (-2238.82, -17989.94, -8028.95)  # direct survey, before settling
CHECKPOINT = (-2218.58, -17989.71, -8033.59)  # 113, beside start actor 36
PADS = {61: (-2200.2383, -18014.8965, -8033.6973),
        63: (-2199.9612, -18020.6484, -8019.7676)}
STRENGTH = {61: 13, 63: 5}
LOW, HIGH = PADS.values()
OBSERVE = 16
PILOT_REVISION = 3


def rider_mask(frame, actor):
    for entry in frame.get("PLATFORM", [])[1:]:
        fields = entry.split(",")
        if fields[0] == str(actor) and fields[-1].startswith("R"):
            return int(fields[-1][1:])
    return None


def layout(levels):
    data = read_level(levels, SNA, {SNA: SHA})
    require(list(native_profiles(MAP, data)) ==
            [(MAP, uid, 29, 37, force) for uid, force in STRENGTH.items()],
            "Unverified Rodeo launch scripts")
    word, pointer = cage_readers(data)
    for uid, name in zip((61, 63, 113), (*LEVELS[MAP][2], "OLP_Checkpoint_Depart_Map")):
        standard = data.index(name.encode()+b"\0")-80
        point = struct.unpack_from("<3f", data, pointer(pointer(standard+12)+36)+4)
        require(word(standard+8)+1 == uid and math.dist(point, PADS.get(uid, CHECKPOINT)) < .01,
                f"Wrong retail placement for {uid}")
    # East down the start ramp, through the 5.9-unit opening, then south.
    # Stay north of the raised cluster at 0x465a8..0x46650 below pad 63.
    for offset, xyz in ((0x4bf20, (-2233.96, -17992.68, -8030.40)),
                        (0x3e6a4, (-2223.17, -17992.68, -8033.72)),
                        (0x3e6b0, (-2223.17, -17986.78, -8033.72)),
                        (0x3e968, (-2202.37, -18015.63, -8033.69)),
                        (0x465cc, (-2202.59, -18016.33, -8027.15))):
        require(math.dist(struct.unpack_from("<3f", data, offset), xyz) < .02,
                f"Unexpected retail terrain at {offset:#x}")
    return SHA


class Approach:
    """Replayed offline from the same three-tick observations as the driver."""

    def __init__(self, seat, actor, revision=PILOT_REVISION):
        require(type(revision) is int and revision in (1, 2, PILOT_REVISION), "Unknown pilot revision")
        self.revision = revision
        self.index, self.actor = seat-1, actor
        self.ready = 0
        self.start = self.ramp = self.turn = self.jump = self.transfer = self.exit = None
        self.previous = self.lower_contact = self.upper_contact = None

    @staticmethod
    def center(point, previous, target, *, lead=False):
        # d_wvc77p: ~.13/tick on approach, then ~7 ticks' worth of
        # travel after release. Include one tick for input delivery.
        coast = tuple(a+(a-b)*8/3 for a, b in zip(point[:2], previous[:2]))
        if math.dist(point[:2], target[:2]) < .8 or math.dist(coast, target[:2]) < .7:
            return 0
        # a6iin943: P2 drifted west on straight south input. Aim from
        # the projected stop so the lateral correction starts earlier
        # and doesn't keep driving south across the tilted upper cap.
        return steer(coast if lead else point, target)

    def command(self, t, frame):
        point = pose(frame)[self.index]
        previous, self.previous = self.previous or point, point
        x, y, z = point
        if (frame["SCENE"] != ["0"] or frame["EGATE"] != ["0"] or min(hp(frame)[:4]) <= 0
                or not self.start and int(frame["KEYS"][8]) >> 16 not in (0, 3)):
            self.ready = 0
            return 0
        self.ready += 3
        if self.ready < 45 or z < LOW[2]-5:
            return 0
        self.start = self.start or t
        if not self.ramp:
            if x < CHECKPOINT[0]-1:
                return steer(point, (min(x+3, CHECKPOINT[0]), CHECKPOINT[1]))
            self.ramp = t
        if not self.turn:
            # Finish the diagonal clear of the trunk; leave a straight
            # run-up along -Y for the approach jump over the cap's side.
            aim = LOW[0], LOW[1]+8
            if math.dist(point[:2], aim) > 1.3:
                return steer(point, aim)
            self.turn = t
        gap = math.dist(point[:2], LOW[:2])
        if not self.jump:
            if gap > 4.3 or abs(z-LOW[2]) > .8:
                return steer(point, LOW)
            self.jump = t
        age = t-self.jump
        if self.revision == 1:
            return self.original_flight(t, point, gap, age)

        # A rider can wait for the native AI to become visible. Never
        # walk off during that wait. A one-tick contact can also fall
        # between pilot samples; only the full-rate audit grants credit.
        bit = 1 << self.index
        if (rider_mask(frame, 61) or 0) & bit:
            self.lower_contact = self.lower_contact or t
            return 0
        if not self.lower_contact and age < 72 and z < LOW[2]+7:
            return self.center(point, previous, LOW) | (JUMP if age < 18 else 0)
        if self.actor == 63 and not self.exit:
            if not self.transfer:
                # r13: +10 at ~22 ticks after dispatch, apex +17.83,
                # back to upper cap height at ~102. Start accelerating
                # before clearing the cap, while still 5.76 units away.
                if z < LOW[2]+10 or z <= previous[2]:
                    return 0
                self.transfer = t
            riding = (rider_mask(frame, 63) or 0) & bit
            dz = z-HIGH[2]
            if riding or (1 < dz < 3.2 and previous[2] > z and math.dist(point[:2], HIGH[:2]) < 1.6):
                self.upper_contact = self.upper_contact or t
            if self.upper_contact:
                # Proximity on the first ascent cannot start the exit.
                # Wait for the second rise, even after a long dwell.
                if riding or dz < 4 or z <= previous[2]:
                    return 0
                self.exit = t+12
            elif t-self.transfer > 100 or dz < -4:
                return 0
            else:
                return self.center(point, previous, HIGH, lead=self.revision >= 3 and self.index != 0)
        if not self.exit:
            if z < LOW[2]+9:
                return 0
            self.exit = t+12
        return steer(point, (x+5, y)) if self.exit <= t < self.exit+36 else 0

    def original_flight(self, t, point, gap, age):
        """Exact send replay for unversioned journals, including r13."""
        x, y, z = point
        if age < 72 and z < LOW[2]+7:
            return (steer(point, LOW) if gap > .85 else 0) | (JUMP if age < 18 else 0)
        if self.actor == 63 and not self.exit:
            if not self.transfer:
                if z < HIGH[2]+2.5:
                    return 0
                self.transfer = t
            distance = math.dist(point[:2], HIGH[:2])
            if z < HIGH[2]+1 or t-self.transfer > 270:
                return 0
            # The first flight passes above the upper pad. Wait for a
            # descent to cap height and a separate, hands-off rebound.
            if z <= HIGH[2]+3.5 and distance < 1.6:
                self.exit = t+24
            return steer(point, HIGH) if distance > .8 else 0
        if not self.exit:
            if z < LOW[2]+9:
                return 0
            self.exit = t+12
        # Clear the cap rather than bouncing repeatedly until shutdown.
        return steer(point, (x+5, y)) if self.exit <= t < self.exit+36 else 0


async def stream(peer, folder, ticks, seat, actor):
    pilot = Approach(seat, actor)
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE+b"HEADING\nPLATFORMS\nRIDERS\n")

        async def send(t, mask=0):
            peer.seq += 1
            axis = f" {HEADING}" if t and peer.slot == seat else ""
            line = f"INPUTT {peer.seq} {mask} {t}{axis}\n".encode()
            peer.writer.write(line)
            await peer.writer.drain()
            out.write(line)

        await send(0)
        frame, tick = {}, 0
        while True:
            try:
                raw = (await peer.reader.readline() if tick else
                       await asyncio.wait_for(peer.reader.readline(), .05))
            except asyncio.TimeoutError:
                await send(0)
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            frame[kind] = fields
            if kind == "WORLD":
                tick = int(number)
                if tick % 3 == 0 and tick < ticks:
                    await send(tick, pilot.command(tick, frame) if peer.slot == seat else 0)
                frame = {}


async def session(work, folder, ticks, seat, actor):
    args = host.parse_args(["--level", MAP, "--players", "4", "--capacity", "4", "--port", "0",
                            "--frames", str(ticks), "--pause-budget", "0", "--trace-dir", str(folder),
                            "--record-world"])
    args.on_ready = lambda port: setattr(args, "port", port)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], []
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for slot in SEATS:
            client = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(client)
            require(client.slot == slot and client.token, "Wrong seat or missing claim")
        tasks = [asyncio.create_task(stream(p, folder, ticks, seat, actor)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)
        await server


def record(ticks, seat, actor):
    require(seat in SEATS and actor in PADS and 360 <= ticks <= 3600, "Invalid probe parameters")
    location = json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    digest = layout(Path(location["gog"]).parent/"Data/World/Levels")
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-rodeo-mushroom-", dir=base))
    print("Evidence", folder, flush=True)
    plan = dict(mode="direct", level=MAP, ticks=ticks, seat=seat, actor=actor,
                sna=digest, host=host_hash(HOST), pilot_revision=PILOT_REVISION)
    (folder/"route.json").write_text(json.dumps(plan))
    (folder/"DIAGNOSTIC-DIRECT.txt").write_text("Private Rodeo_40 start. No campaign credit.\n")
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    with tempfile.TemporaryDirectory(prefix="oso-mushroom-") as tmp:
        env.update(OSO_PROFILE=str(Path(tmp)/"profile"), OSO_AI_WATCH="1,61,63",
                   OSO_INPUT_AUDIT=str(folder))
        with patch.dict(os.environ, env, clear=True):
            asyncio.run(asyncio.wait_for(session(Path(tmp), folder, ticks, seat, actor), 120+ticks/15))
    require(host_hash(HOST) == plan["host"], "Host changed during probe")
    return folder


def peer_check(path, slot, frames, seat, commands, start):
    log = rows(path, socket=True)
    require(next(log, None) == ["ID", str(slot)], "Wrong socket")
    owners = frames[1]["OWNERS"]
    handshake = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"],
                     GENERATIONS=owners, LEVEL=["1", MAP])
    sent, seen, t, last = {}, set(), 1, 0
    for kind, *fields in log:
        if kind == "INPUTT":
            seq, key, source, *axis = map(int, fields)
            require(seq == len(sent)+1 and not seen and source == t-1 and source in commands
                    and key == (commands[source] if slot == seat else 0)
                    and axis == ([HEADING] if source and slot == seat else []),
                    f"P{slot} wrong command at {source}")
            sent[seq] = key, source
        elif kind in handshake:
            require(t == 1 and fields == handshake.pop(kind), f"P{slot} changed {kind}")
        elif kind != "NAME":
            require(t in frames and int(fields[0]) == t and kind not in seen,
                    f"P{slot} stale or duplicate {kind} at {t}")
            frame = frames[t]
            expected = SHARED | {"ACTIVE", "SAMPLE"} | ({"PLATFORM", "VEHICLE"} & frame.keys())
            require(kind in expected, f"P{slot} unexpected {kind}")
            if kind == "SAMPLE":
                gen, seq = map(int, frame["SAMPLES"][2*slot-2:2*slot])
                key = int(frame["KEYS"][slot-1])
                if seq:
                    require(gen == int(owners[slot-1]) and seq >= last and seq in sent
                            and sent[seq][0] == key and sent[seq][1] > 0 and 0 < t-sent[seq][1] <= 12,
                            f"P{slot} stale lease or input at {t}")
                    last = seq
                else:
                    require(not key and t < start, f"P{slot} missing input receipt at {t}")
                value = [str(seq)]
            elif kind == "ACTIVE":
                value = ["15"]
            elif kind == "LIFE":
                value = ["0", "0"]
            else:
                value = frame[kind]
            require(fields[1:] == value, f"P{slot} divergent {kind} at {t}")
            seen.add(kind)
            if kind == "WORLD":
                require(not handshake and seen == expected, f"P{slot} incomplete frame {t}")
                t += 1
                seen.clear()
    require(not seen and t == len(frames)+1 and sent.get(1) == (0, 0)
            and [u for _, u in sent.values() if u] == list(range(3, len(frames), 3)),
            f"P{slot} truncated journal or heartbeat")


def polls(path, frames, start):
    """Match the final mailbox poll before each FRAME to the four socket receipts."""
    pending, tick = {}, 0
    for kind, _, *fields in rows(path):
        if kind == "POLL":
            slot, seq, gen, mask, age = map(int, fields[:5])
            require(slot in SEATS and len(fields) == 7, "Bad native poll")
            pending[slot] = gen, seq, mask, age, fields[5]
            continue
        tick += 1
        require(kind == "FRAME" and fields == [str(tick)] and tick in frames, "Broken poll clock")
        if tick >= start:
            frame = frames[tick]
            for slot in SEATS:
                require(slot in pending, f"No P{slot} mailbox poll at {tick}")
                gen, seq, mask, age, status = pending[slot]
                require(status == "OK" and 0 <= age < 15 and mask == int(frame["KEYS"][slot-1])
                        and [str(gen), str(seq)] == frame["SAMPLES"][2*slot-2:2*slot],
                        f"Stale or mismatched P{slot} poll at {tick}")
        pending.clear()
    require(tick == len(frames), "Short input timeline")


def controls(trace, frames, seat, pilot, report):
    """Connection owner, input sequence and native actor generation are distinct."""
    i = seat-1
    owners = frames[1]["OWNERS"]
    require(len(set(owners)) == 4 and min(map(int, owners)) > 0, "Invalid owners")
    require(math.dist(pose(frames[1])[i], SPAWN) < 1.5, "Not a direct spawn")
    jumps = []
    for t, f in frames.items():
        keys = list(map(int, f["KEYS"][:4]))
        require(f["OWNERS"] == owners and f["LIFE"] == ["0"]*5 and min(hp(f)[:4]) > 0
                and f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["WORLD"][3] == "0",
                f"Lost owner, interrupted life or incomplete world at {t}")
        require(not any(k for j, k in enumerate(keys) if i != j), f"Other seat input at {t}")
        if t < pilot.start:
            require(not keys[i], "Input before opening release")
            continue
        require(f["SCENE"] == f["EGATE"] == ["0"], f"Interrupted approach at {t}")
        if keys[i] & JUMP:
            jumps.append(t)
        if t > pilot.start:
            require(math.dist(pose(frames[t-1])[i], pose(f)[i]) < 2, f"Discontinuous approach at {t}")
    report["jump_ticks"] = jumps
    require(pilot.ramp and pilot.turn and pilot.jump and jumps and pilot.jump < jumps[0] <= pilot.jump+12
            and jumps == list(range(jumps[0], jumps[-1]+1)) and 8 <= len(jumps) <= 27
            and math.dist(pose(frames[pilot.start])[i][:2], LOW[:2]) > 25,
            "Missing continuous ramp approach or single jump")
    leases, steps, axes = {}, {}, set()
    for channel, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        for r in rows(trace.with_suffix(f".{channel}.log")):
            if r[0] != tag:
                continue
            t, slot, lease = map(int, r[1:4])
            if not pilot.start <= t <= len(frames):
                continue
            require(r[4] == MAP and slot in SEATS and lease > 0 and leases.setdefault(slot, lease) == lease,
                    f"Changed native P{slot} lease at {t}")
            f = frames[t]
            key = int(f["KEYS"][slot-1])
            if tag == "MOVE1":
                require(slot != 1 and (t, slot) not in steps and int(r[5]) == int(r[7]) == key
                        and not key & ~int(r[6]), f"Wrong native P{slot} input at {t}")
                steps[t, slot] = int(r[9]), tuple(map(float, r[11:]))
            elif slot == seat and int(r[5]) & 15:
                require(int(r[5]) == key and r[6:8] == f["SAMPLES"][2*i:2*i+2]
                        and int(r[8]) == HEADING and math.dist(tuple(map(float, r[9:])), (0, 1)) < .001,
                        f"Unmatched native axis at {t}")
                axes.add(t)
    report.update(actor_leases=leases, heading_ticks=len(axes), owner=int(owners[i]))
    require(len(steps) == 3*(len(frames)-pilot.start+1) and len(set(leases.values())) == len(leases)
            and len([t for t in axes if t < pilot.jump]) >= 30, "Missing native movement or leases")
    if pilot.transfer:
        require(sum(pilot.transfer < t <= pilot.transfer+80 and int(frames[t]["KEYS"][i]) & 1
                    for t in axes) >= 12, "Missing native steering to 63")
    return steps


def native(trace, frames, seat, steps, report):
    events = list(rows(trace))
    require([r for r in events if r[0] == "VISIT"] == [["VISIT", "1", MAP]]
            and not any("TEST" in r[0] or r[0] == "BOUNDARY" for r in events), "Mixed or forced visit")
    wire = {}
    previous = 0
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            _, tick, local, level = r
            require(level == MAP and int(tick) == len(wire)+1 and int(local) > previous, "Broken LEVEL clock")
            previous = int(local)
            wire[previous] = int(tick)
    require(len(wire) == len(frames), "Short native clock")
    calls = {}
    condition = "eCond_HierIsSonOfActor"
    branch = [(condition, "1"), ("eProc_FixePositionPerso", "-1"), ("eProc_ChangeComport", "-1"),
              ("eProc_ChangeComportReflex", "-1"), ("eProc_ChangeActionForce", "-1")]
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        if int(actor) in PADS and rule == "1":
            require(level == MAP and int(local) in wire, "Mushroom outside visit")
            calls.setdefault((int(local), int(actor)), []).append((node, value))
    launches = []
    checks = {uid: [] for uid in PADS}
    for (local, actor), nodes in calls.items():
        if any(n == condition for n, _ in nodes):
            checks[actor].append(wire[local])
        if (condition, "1") in nodes or any(n == branch[1][0] for n, _ in nodes):
            require(nodes == branch, f"Partial or duplicate launch at {local}")
            launches.append((wire[local], actor, local))
    report["attachment_checks"] = {uid: dict(count=len(ts), first=ts[0] if ts else None)
                                    for uid, ts in checks.items()}
    report["branches"] = launches
    pins = []
    for tag, *fields in rows(trace.with_suffix(".life.log")):
        require(tag not in ("DEATH", "UNOWNED"), "Native life interrupted")
        if tag.startswith("MUSHROOM"):
            pins.append((tag, *map(int, fields)))
    report["pins"] = pins
    expected = []
    for tick, actor, local in launches:
        if seat != 1:
            lease = report["actor_leases"][seat]
            expected.append((f"MUSHROOM{actor}", local, seat, report["owner"], lease, 8))
            # r12: MOVE1 is after FixePositionPerso but before this frame's
            # integration. Distinguish the +2 placement from the rise.
            pad = PADS[actor]
            require(math.dist(steps[tick, seat][1], (*pad[:2], pad[2]+2)) < .01,
                    f"Missing native placement for P{seat} on {actor}")
        edges = [(r[6], r[8]) for r in events if r[:6] == ["EDGE", str(local), MAP, "1", "0", "0"]]
        for edge in (("0", "10"), ("1", "14")):
            require((edge in edges) == (seat == 1), f"Wrong P1 behavior recipient at {tick}")
    require(pins == expected, "Wrong mushroom, recipient, owner, lease or command count")
    for tick, actor, _ in launches:
        for slot in (2, 3, 4):
            if slot != seat:
                require(math.dist(steps[tick, slot][1], pose(frames[tick-1])[slot-1]) < .02,
                        f"Wrong P{slot} reposition on {actor}")
    return launches, checks


def riders(frames):
    return [(t, actor, mask) for t, f in frames.items() for actor in PADS
            if (mask := rider_mask(f, actor))]


def landing(frames, seat, actor, last, hits, jumps, steps):
    """Prove descent and exclusive support through dispatch-1 or end of capture."""
    i, pad = seat-1, PADS[actor]
    contact = [(t, mask) for t, uid, mask in hits if uid == actor and t <= last]
    require(contact and contact[-1][0] == last and all(mask == 1 << i for _, mask in contact),
            f"No exclusive P{seat} rider on {actor}")
    first = contact[0][0]
    require(first > jumps[-1]+4 and len(contact) == last-first+1
            and rider_mask(frames[first-1], actor) == 0
            and (last == len(frames) or rider_mask(frames[last+1], actor) == 0),
            f"Interrupted or ambiguous ride on {actor}")
    foot = pose(frames[first])[i]
    descent = [pose(frames[t])[i][2] for t in range(first-3, first+1)]
    require(descent[0]-foot[2] > .2 and all(a > b for a, b in zip(descent, descent[1:])),
            "No distinct descending landing")
    if actor == 61:
        require(max(pose(frames[t])[i][2] for t in range(jumps[0], first)) > pad[2]+3,
                "Missing approach arc")
    world_flags = []
    for t in range(first, last+1):
        f = frames[t]
        entity, = [e.split(",") for e in f["WORLD"][4:] if e.startswith(f"{actor},")]
        require(entity[1:3] == ["champ_devi", "PHL_Actor_Model"] and int(entity[3]) & 4
                and math.dist(tuple(map(float, entity[6:9])), pad) < .07, "Wrong pad identity or position")
        world_flags.append((t, int(entity[3])))
        point = pose(f)[i]
        require(rider_mask(f, actor) == 1 << i and math.dist(point[:2], pad[:2]) < 2
                and abs(point[2]-pad[2]-2) < .6 and math.dist(point, foot) < .3,
                f"Lost cap contact at {t}")
        if seat != 1 and t < len(frames):
            # MOVE1 samples before integration. At dispatch it already
            # contains the checked +2 placement, not the last WORLD pose.
            flags, before = steps[t+1, seat]
            require(flags & 24 == 24 and (t == last or math.dist(before, point) < .01),
                    f"Missing native hierarchy/dynamics support at {t}")
    return dict(actor=actor, landing_tick=first, rider_ticks=len(contact),
                landing_xy_error=math.dist(foot[:2], pad[:2]), ride_flags=changes(world_flags))


def launch(frames, seat, actor, tick, hits, jumps, steps):
    """Separate the landing, native +2 placement and subsequent free rise."""
    i, pad = seat-1, PADS[actor]
    require(tick > jumps[-1]+5 and tick+OBSERVE <= len(frames), "Manual jump or short observation")
    ride = landing(frames, seat, actor, tick-1, hits, jumps, steps)
    points = [pose(frames[t]) for t in range(ride["landing_tick"], tick+OBSERVE+1)]
    for j in range(4):
        if j != i:
            require(all(math.dist(p[j], points[0][j]) < .3 for p in points),
                    f"Wrong recipient: P{j+1} moved during {actor}")
    flight = points[-(OBSERVE+1):]
    z = [p[i][2] for p in flight]
    gain = z[-1]-z[0]
    # Fix.sna: behavior 10 (0x6b75d1) / macro 2 carries DSG11 into
    # DSG87. Jump adds it to 12 via macro 57 before ImposeSpeedZ.
    # DSG13 gravity = 20. r12 Learn: (12+6)/60; r13 61: (12+13)/60.
    # Start at FixePositionPerso's destination, excluding the snap itself.
    speed = (12+STRENGTH[actor])/60
    dz = [z[0]-pad[2]-2]+[b-a for a, b in zip(z, z[1:])]
    require(math.dist(flight[0][i][:2], pad[:2]) < .3 and gain > 10*speed
            and all(v > 0 and abs(v-(speed-n*20/3600)) < .005 for n, v in enumerate(dz)),
            f"No sustained native impulse from {actor}")
    return dict(ride, tick=tick, recipient=seat, rise=gain, placement_step=dz[0], initial_step=dz[1])


def inspect(folder):
    folder = Path(folder)
    report = dict(scope="direct Rodeo_40 diagnostic", passed=False, launches=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        seat, actor, ticks = plan["seat"], plan["actor"], plan["ticks"]
        require(plan["mode"] == "direct" and plan["level"] == MAP and plan["sna"] == SHA
                and re.fullmatch("[0-9a-f]{64}", plan["host"]) and type(seat) is int and seat in SEATS
                and actor in PADS and type(ticks) is int and 360 <= ticks <= 3600, "Wrong diagnostic plan")
        frames = host_frames(folder)
        require(len(frames) == ticks, "Incomplete session")
        pilot = Approach(seat, actor, plan.get("pilot_revision", 1))
        commands = {0: 0}
        for t in range(3, ticks, 3):
            commands[t] = pilot.command(t, frames[t])
        hits = riders(frames)
        report.update(seat=seat, actor=actor, ticks=ticks, host=plan["host"], pilot_revision=pilot.revision,
                      start=pilot.start, ramp=pilot.ramp, turn=pilot.turn, jump=pilot.jump, transfer=pilot.transfer,
                      rider_ticks=hits, keys=changes((t, int(f["KEYS"][seat-1])) for t, f in frames.items()),
                      closest={a: min((math.dist(pose(f)[seat-1], p), t) for t, f in frames.items())
                               for a, p in PADS.items()})
        require(pilot.start, "Opening did not release")
        for slot in SEATS:
            peer_check(folder/f"p{slot}.log", slot, frames, seat, commands, pilot.start)
        trace, = folder.glob("*.trace")
        polls(folder/"native.input.log", frames, pilot.start)
        steps = controls(trace, frames, seat, pilot, report)
        branches, checks = native(trace, frames, seat, steps, report)
        for t, uid, _ in branches:
            report["launches"].append(launch(frames, seat, uid, t, hits, report["jump_ticks"], steps))
        expected = [61] if actor == 61 else [61, 63]
        actual = [a for _, a, _ in branches]
        if len(actual) < len(expected) and actual == expected[:len(actual)]:
            uid = expected[len(actual)]
            require(any(a == uid for _, a, _ in hits), f"No platform contact on {uid}")
            ride = landing(frames, seat, uid, ticks, hits, report["jump_ticks"], steps)
            # The AI reads the previous integrated frame. Contact alone
            # never substitutes for the native branch, pin and impulse.
            count = sum(t > ride["landing_tick"] for t in checks[uid])
            report["pending_ride"] = dict(ride, seat=seat, last_tick=ticks, attachment_checks=count)
            raise ValueError(f"P{seat} landed on {uid} at {ride['landing_tick']} but no launch through "
                             f"{ticks} ({count} attachment checks after landing)")
        require(actual == expected
                and (actor == 61 or pilot.transfer and
                     branches[0][0]+OBSERVE < pilot.transfer < report["launches"][1]["landing_tick"]),
                "Missing or unexpected launch sequence")
        require(len(hits) == sum(r["rider_ticks"] for r in report["launches"]), "Unmatched pad contact")
        report["passed"] = True
    except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
        report["error"] = str(exc)
    return report


def audit(folder):
    result = inspect(folder)
    require(result["passed"], result.get("error"))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", "--audit", type=Path)
    cli.add_argument("--seat", type=int, choices=SEATS)
    cli.add_argument("--actor", type=int, choices=PADS)
    cli.add_argument("--ticks", type=int)
    args = cli.parse_args()
    if args.capture and any(v is not None for v in (args.seat, args.actor, args.ticks)):
        cli.error("Seat, actor and budget come from the captured route")
    result = inspect(args.capture or record(1800 if args.ticks is None else args.ticks,
                                            args.seat or 2, args.actor or 61))
    print(json.dumps(result, indent=2))
    if not result["passed"]:
        raise SystemExit(1)
