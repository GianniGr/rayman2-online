"""Headless Water_20 slide diagnostic, four claimed loopback seats.

python -B -m qa.temple_route --record
python -B -m qa.temple_route --capture buildlogs/evidence/diagnostic-temple-...

Only --record launches. Success means a continuous approach, the native
guardian intro and a verified local marker save. This direct start cannot
establish earned access, a guardian defeat, or a campaign transfer.
"""
import argparse
import asyncio
from contextlib import asynccontextmanager
import json
import math
import os
from pathlib import Path
from queue import SimpleQueue
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from net import host
from net.client import Client
from net.server import life_for_slot
from qa import marker_receipt, mask_profiles
from qa.astro_route import mailboxes
from qa.checkpoint_live import world_fields
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, matches, require
from qa.learn30_route import JUMP, steer
from qa.parallel_live import HOST, host_hash
from qa.shell_flight import SEATS, SHARED, changes, host_frames, hp, pose, rows
from qa.shell_resume import SUBSCRIBE


MAP = "Water_20"
SHA = mask_profiles.DIGESTS[MAP]
WATCH = "1,13,20,21,22,23,30,38"
TICKS = 3600
AXIS = 16385  # camera down +Y; UP is south, LEFT is east
START = (-.50, -22.37, .2)
MARKER = (368.935, -276.584, -475.056)
WP7 = (368.69, -276.45, -474.90)
DOORS = {20: (-.088, -80.547, -19.316), 21: (220.863, -270.59, -396.577),
         22: (326.684, -277.023, -460.16)}
IDENTITY = {1: (0, 0), 13: (2, 12), **{i: (12, 15) for i in DOORS},
            23: (13, 16), 30: (14, 18), 38: (10, 22)}
TRACK = (3, 13, *range(20, 31), 36, 37, 38, 39, 50, 53, 54, 55)
ZONE = "eCond_CollidePersoZDDNoWithPerso"


def layout():
    """Pin the instance placements and the intro's fixed hero operands."""
    data = mask_profiles.image(mask_profiles.levels(), MAP)
    word, ptr = cage_readers(data)
    points = {}
    for uid, offset in ((20, 0x201D), (21, 0x287D), (22, 0x2ADD), (23, 0x2D3D),
                        (30, 0x5F01), (38, 0x8025)):
        require(struct.unpack_from("<3I", data, offset) == (*IDENTITY[uid], uid-1),
                f"Wrong retail actor {uid}")
        pos = struct.unpack_from("<3f", data, ptr(ptr(offset+12)+36)+4)
        points[uid] = dict(xyz=pos, flags=data[offset+41], hp=data[offset+33],
                           maximum=data[offset+34], custom_bits=word(offset+36))
    require(all(math.dist(points[i]["xyz"], point) < .01 for i, point in {**DOORS, 30: MARKER}.items()),
            "Unexpected slide layout")
    mind = mask_profiles.mind(data, ptr, (0x5F01, 30, 14, 18, "STN_CHR_CheckP"))
    storage = ptr(mind+12)
    require(word(ptr(storage+4)) == word(ptr(storage+8)) == 0x21515A0,
            "Unexpected checkpoint hero binding")
    matches(data, 0xD458F, (1, 10), (0, 11), (12, 1), (11, 0), (0, 8),
            (2, 11), (2, 12), (23, 0x1B5AD8), (11, 29))
    hero = (23, 0x1A22D8)
    matches(data, 0xCEA03, (4, 200), hero, (3, 18), (11, 7))
    matches(data, 0xD0737, (4, 67), hero, (28, 36178924), (4, 68), hero, (28, 36241860))
    matches(data, 0xCF997, (4, 351), (2, 12), (23, 0x1B5AD8), (11, 42), (12, 1158), (12, 1))
    return points


# Candidate centerline, not a route receipt. Retail floor edges: 0x5ec90,
# 0x74b34, 0x7922c, 0x79b90, 0x7f0cc, 0x7ec50, 0x7f7b4, 0x8c530,
# 0x8a274, 0x627a8, 0x29a6c. Bank well west of 41 around the hairpin.
COURSE = (START[:2], (-.45, -83), (-.45, -216), (0, -260), (0, -290),
          (0, -317), (-12, -351), (-37, -376), (-67, -389), (-142, -387),
          (-174, -382), (-219, -367), (-251, -355), (-276, -336),
          (-273, -305), (-252, -278), (-218, -258), (-165, -253),
          (-132, -258), (-96, -260), (-62, -266), (-30, -271), (-4, -269),
          (34, -269), (76, -274), (98, -269), (140, -268), (195, -269),
          (221, -270.5), (250, -275), (280, -279), (326, -277), MARKER[:2])
# Candidate gaps at the end of the entry lane, the tunnel, the west
# hairpin, the Lum bridge and the last bank. Release between jumps.
LIPS = {2, 4, 12, 22, 25}


class Pilot:
    diagnostic = None
    logs = ()

    def __init__(self, seat):
        self.seat = seat
        self.leg = 1
        self.jumps = {}
        self.arrived = None

    def summary(self):
        return dict(leg=self.leg, jumps=self.jumps, stopped_at_marker=self.arrived)

    def command(self, t, frame):
        i = self.seat-1
        point = pose(frame)[i]
        if (t < 60+6*i or self.arrived or frame["SCENE"] != ["0"] or frame["EGATE"] != ["0"]
                or int(frame["LIFE"][0]) & (1 << i) or hp(frame)[i] <= 0 or point[2] < -490):
            return 0
        if math.dist(point, MARKER) <= .7:
            self.arrived = t
            return 0
        # Use the along-track projection rather than requiring exact
        # waypoint intersections. Avoid jumping across the return loop.
        while True:
            a, b = COURSE[self.leg-1:self.leg+1]
            length = math.dist(a, b)
            unit = tuple((v-u)/length for u, v in zip(a, b))
            left = sum((v-x)*s for x, v, s in zip(point, b, unit))
            if self.leg in LIPS and -1 < left <= 7:
                self.jumps.setdefault(self.leg, t)
            if self.leg == len(COURSE)-1 or left > 2:
                break
            self.leg += 1
        aim = tuple(v-max(0, left-9)*s for v, s in zip(b, unit))
        jump = any(0 <= t-press < 15 for press in self.jumps.values())
        return steer(point, aim) | (JUMP if jump else 0)


@asynccontextmanager
async def _transcript(path):
    """Keep synchronous capture I/O off the shared host/relay/pilot loop."""
    blocks = SimpleQueue()

    def drain():
        with path.open("xb") as out:
            for block in iter(blocks.get, None):
                if out.write(block) != len(block):
                    raise OSError(f"Short transcript write: {path}")

    worker = asyncio.get_running_loop().run_in_executor(None, drain)
    batch = bytearray()

    def append(line):
        batch.extend(line)
        if len(batch) >= 65536:
            if worker.done():
                worker.result()  # Surface open/write failures during capture.
            # Only this producer can grow the queue. Leave room for the
            # final partial block and sentinel even on failure/cancellation.
            if blocks.qsize() >= 32:
                raise BufferError(f"Transcript writer fell behind: {path}")
            blocks.put(bytes(batch))
            batch.clear()

    try:
        yield append
    finally:
        if batch:
            blocks.put(bytes(batch))
        blocks.put(None)
        try:
            await asyncio.shield(worker)
        except asyncio.CancelledError:
            # No archive or audit may race the last write/close.
            await worker
            raise


async def stream(peer, folder, ticks, pilot_type=Pilot):
    """A seat reads only its own socket. Keep bot sends in stream order."""
    pilot = pilot_type(peer.slot)
    async with _transcript(folder/f"p{peer.slot}.log") as append:
        append(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE+b"HEADING\nCELLS\nFLAGS\nCREDITS\nPLATFORMS\nRIDERS\n")

        async def send(t, key=0):
            peer.seq += 1
            axis = f" {AXIS}" if t else ""
            line = f"INPUTT {peer.seq} {key} {t}{axis}\n".encode()
            peer.writer.write(line)
            await peer.writer.drain()
            append(line)

        frame, tick = {}, 0
        await send(0)
        while True:
            try:
                raw = await peer._line() if tick else await asyncio.wait_for(peer._line(), .1)
            except asyncio.TimeoutError:
                await send(0)
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            append(raw)
            kind, number, *values = raw.decode("ascii").split()
            frame[kind] = values
            if kind == "WORLD":
                tick = int(number)
                if tick % 3 == 0 and tick < ticks:
                    await send(tick, pilot.command(tick, frame))
                frame = {}


async def session(work, folder, ticks, pilot_type=Pilot):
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
        for seat in SEATS:
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Wrong seat or missing claim")
        tasks = [asyncio.create_task(stream(peer, folder, ticks, pilot_type)) for peer in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record(ticks=TICKS, *, pilot_type=Pilot):
    require(180 <= ticks <= 7200, "Use 180..7200 ticks")
    plan = dict(mode="direct", level=MAP, ticks=ticks, players=4, host=host_hash(HOST),
                sna=SHA, retail_actors=layout(), axis=AXIS, watch=WATCH)
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    if pilot_type.diagnostic:
        plan["diagnostic"] = pilot_type.diagnostic
    folder = Path(tempfile.mkdtemp(prefix=f"diagnostic-{pilot_type.diagnostic or 'temple'}-", dir=base))
    print("Evidence", folder, flush=True)
    (folder/"DIAGNOSTIC-DIRECT.txt").write_text("Private Water_20 diagnostic. No campaign credit.\n")
    (folder/"route.json").write_text(json.dumps(plan, indent=2))
    clean = {k: v for k, v in os.environ.items()
             if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    with tempfile.TemporaryDirectory(prefix="oso-temple-") as tmp:
        work = Path(tmp)
        clean.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH=WATCH, OSO_WATER_TRACE="1",
                     OSO_INPUT_AUDIT=str(folder), OSO_MAP_LOG="1", OSO_ENTRY_TRACE="1",
                     OSO_PASSENGER_LOG=str(folder/"support.log"))
        for name in pilot_type.logs:
            clean[f"OSO_{name}_LOG"] = str(folder/f"{name.lower()}.log")
        try:
            with patch.dict(os.environ, clean, clear=True):
                options = {} if pilot_type is Pilot else {"pilot_type": pilot_type}
                asyncio.run(asyncio.wait_for(session(work, folder, ticks, **options), 120+ticks/15))
        finally:
            for name in ("game.log", "maps.txt", "entry-update.log", "checkpoint.log", "checkpoint.txt",
                         "checkpoint-state.bin", "checkpoint-state.log", "checkpoint-state.entry",
                         "transition.txt", "wipe.txt", "campaign-rules-error.txt"):
                if (work/name).is_file():
                    shutil.copyfile(work/name, folder/name)
    require(host_hash(HOST) == plan["host"], "Host changed during diagnostic")
    return folder


def relay_samples(folder, owners):
    """Keep only acknowledged writes; a final sequence-zero expiry isn't a send."""
    received, commits = {}, {}
    for kind, ns, slot, lease, seq, key, clock, ref, status in rows(folder/"relay.input.log"):
        seat, n, mask, t = map(int, (slot, seq, key, clock))
        require(seat in SEATS and lease == owners[seat-1], "Foreign relay lease")
        if kind == "RECV":
            require((seat, n) not in received, "Duplicate relay receive")
            received[seat, n] = int(ref), mask, t, status
        elif kind == "COMMIT" and int(ref):
            source, raw, start, reason = received[seat, n]
            require((seat, n) not in commits and ref == lease and mask == raw and 0 < source <= start <= t
                    and reason == status == "OK", "Invalid relay commit")
            commits[seat, n] = source, mask, t
        else:
            require(kind == "COMMIT" and not mask, "Unsigned relay input")
    return commits


def peer_check(folder, seat, frames, polls, commits, pilot_type=Pilot):
    """Recompute commands and bind each applied sample to a seat and a native poll."""
    log = rows(folder/f"p{seat}.log", socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    owners = frames[1]["OWNERS"]
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"],
                 GENERATIONS=owners, LEVEL=["1", MAP])
    sent, seen, t, last = {}, set(), 1, 0
    pilot = pilot_type(seat)
    for kind, *fields in log:
        if kind == "INPUTT":
            seq, key, src, *axis = map(int, fields)
            require(not seen and seq == len(sent)+1 and src == t-1 and src % 3 == 0
                    and key == (pilot.command(src, frames[src]) if src else 0)
                    and axis == ([AXIS] if src else []), f"P{seat} wrong command at {src}")
            sent[seq] = src, key
        elif kind in hello:
            require(t == 1 and fields == hello.pop(kind), f"P{seat} wrong {kind}")
        elif kind != "NAME":
            require(t in frames and int(fields[0]) == t and kind not in seen,
                    f"P{seat} stale or duplicate {kind} at {t}")
            f = frames[t]
            expected = SHARED | {"ACTIVE", "SAMPLE", "CELLS"} | ({"PLATFORM", "FLAGS", "CREDIT"} & f.keys())
            require(kind in expected, f"P{seat} unexpected {kind}")
            if kind == "LIFE":
                line = f"LIFE {t} {' '.join(f[kind])}\n".encode()
                value = life_for_slot(line, seat).decode().split()[2:]
            elif kind == "ACTIVE":
                value = ["15"]
            elif kind == "SAMPLE":
                gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
                key = int(f["KEYS"][seat-1])
                if seq:
                    source, raw, committed = commits.get((seat, seq), (0, 0, 0))
                    require(gen == int(owners[seat-1]) and seq >= last and seq in sent
                            and sent[seq] == (source, raw) and key == raw and 0 < source <= committed < t <= source+15
                            and polls.get((t, seat)) == (seq, gen, key),
                            f"P{seat} stale, foreign or unpolled input at {t}")
                    last = seq
                else:
                    require(not key and (t < 60 or f["SCENE"] != ["0"]), f"P{seat} missing sample at {t}")
                value = [str(seq)]
            else:
                value = f[kind]
            require(fields[1:] == value, f"P{seat} divergent {kind} at {t}")
            seen.add(kind)
            if kind == "WORLD":
                require(not hello and seen == expected, f"P{seat} incomplete frame {t}")
                seen.clear()
                t += 1
    require(not seen and t == len(frames)+1 and sent.get(1) == (0, 0)
            and [u for u, _ in sent.values() if u] == list(range(3, len(frames), 3)),
            f"P{seat} incomplete journal")
    return pilot.summary()


def snapshots(frames, report):
    """Keep inactive records. Absence, even on an untruncated WORLD, isn't a kill."""
    actors = {}
    windows = report["actors"] = {uid: [] for uid in TRACK}
    for t, f in frames.items():
        present = actors[t] = {}
        for item in f["WORLD"][4:]:
            fields = item.split(",")
            uid = int(fields[0])
            if uid in windows:
                flags, health, maximum = map(int, fields[3:6])
                present[uid] = dict(family=fields[1], model=fields[2], flags=flags,
                                    hp=health, maximum=maximum, xyz=tuple(map(float, fields[6:9])),
                                    state="active" if flags & 4 and not flags & 1 else "inactive")
        for uid, spans in windows.items():
            obs = present.get(uid, {"state": "absent"})
            if not spans or spans[-1]["first"]["state"] != obs["state"]:
                spans.append(dict(start=t, first=obs))
            spans[-1].update(end=t, last=obs)
    return actors


def describe(frames, report):
    points = {t: pose(f) for t, f in frames.items()}
    report.update(ticks=len(frames), owners=changes((t, f["OWNERS"]) for t, f in frames.items()),
                  life=changes((t, f["LIFE"][0]) for t, f in frames.items()),
                  scenes=changes((t, (f["SCENE"][0], f["EGATE"][0])) for t, f in frames.items()),
                  truncated=[t for t, f in frames.items() if f["WORLD"][3] != "0"])
    report["world_keys"] = {
        key: changes((t, bool(int(f["CELLS"][(key-1)//32]) & (1 << ((key-1) % 32)))
                      if "CELLS" in f else None) for t, f in frames.items())
        for key in (1095, 1112, 1158)}
    players = report["players"] = {}
    for seat in SEATS:
        i = seat-1
        track = {t: p[i] for t, p in points.items()}
        closest = {uid: min((round(math.dist(p, target), 3), t) for t, p in track.items())
                   for uid, target in {**DOORS, 30: MARKER, "WP7": WP7}.items()}
        jumps = [(t, key) for t, key in changes((t, int(f["KEYS"][i]) & JUMP)
                                               for t, f in frames.items()) if key]
        steps = [(math.dist(track[t-1], p), t) for t, p in track.items() if t > 1]
        players[seat] = dict(first=track[1], last=track[len(frames)], closest=closest,
                             deepest=min((p[2], t) for t, p in track.items()), peak_step=max(steps, default=None),
                             keyed_ticks=sum(bool(int(f["KEYS"][i]) & 15) for f in frames.values()),
                             jump_presses=[t for t, _ in jumps],
                             discontinuities=[(t, track[t-1], track[t]) for d, t in steps if d > 4],
                             arena_box=next((t for t, (x, y, z) in track.items() if
                                             331.61 <= x <= 502.30 and -353.33 <= y <= -186.95
                                             and -533.86 <= z <= -359.86), None))
    return points


def native(trace, frames, points, report):
    clock = {}
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            _, wire, local, level = r
            require(level == MAP and int(wire) == len(clock)+1 and int(local) not in clock,
                    "Invalid native clock")
            clock[int(local)] = int(wire)
    require(list(clock) == sorted(clock) and len(clock) == len(frames), "Missing native frames")
    edges = report["edges"] = {uid: [] for uid in IDENTITY}
    temple = report["temple_events"] = []
    events = list(rows(trace))
    require(events[0] == ["VISIT", "1", MAP], "Wrong native entry")
    for r in events[1:]:
        if r[0] == "TEMPLE":
            # Optional passive observer (campaign/oso_temple_fight.h).
            _, local, event, key, survivors = r
            require(key == "1158", "Wrong TEMPLE key")
            temple.append((clock[int(local)], event, int(survivors)))
            continue
        require(r[0] == "EDGE", "Mixed, forced or interrupted visit")
        _, local, level, actor, family, model, reflex, old, new = r
        uid = int(actor)
        require(level == MAP, "Foreign edge")
        if uid in edges:
            require((int(family), int(model)) == IDENTITY[uid], f"Wrong actor {uid}")
            edges[uid].append((clock[int(local)], int(reflex), int(old), int(new)))
    calls = report["intro_calls"] = []
    contacts = report["marker_zone"] = []
    doors = report["door_predicates"] = {}
    previous = {}
    prior, max_local = 0, max(clock)+1
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        require(level == MAP and prior <= int(local) <= max_local
                and not node.startswith(("eProc_SetMainActor", "eProc_ChangeMap")),
                "Foreign AI, actor swap or map request")
        prior = int(local)
        uid = int(actor)
        if uid in DOORS and node == "eCond_Lesser" and value == "1" and previous.get(uid) == (
                local, rule, "eFunc_DistanceToPerso", "-1"):
            doors.setdefault(uid, clock[int(local)])
        previous[uid] = local, rule, node, value
        if uid == 30 and node == ZONE and value == "1":
            contacts.append(clock[int(local)])
        if uid == 23 and rule == "1" and node in ("eProc_FixePositionPerso", "eProc_ChangeComport",
                                  "eProc_ChangeComportReflex") and value == "-1":
            calls.append((clock[int(local)], node))
    report["placements"] = [dict(tick=t, before=points[t-1], after=points[t],
                                 p1_to_wp7=math.dist(points[t][0], WP7))
                            for t, name in calls if name == "eProc_FixePositionPerso" and t > 1]
    return clock


def movement(trace, frames, points, report):
    water, moves, headings, leases = {}, set(), set(), {}
    life = report["life_events"] = []
    for r in rows(trace.with_suffix(".life.log")):
        if r[0] == "WATER1":
            t, seat = map(int, r[1:3])
            require((t, seat) not in water and seat in SEATS and len(r) == 10
                    and set(r[3:]) <= {"0", "1"} and (r[9] == "1" or r[5] == r[7] == "0"),
                    "Invalid WATER1")
            water[t, seat] = tuple(map(int, r[3:]))
        elif r[0] in ("DEATH", "UNOWNED", "WIPE", "MARKER_SAVE", "PAUSE"):
            life.append(r)
    require(not any(r[0] in ("DEATH", "UNOWNED", "WIPE") for r in life), "Interrupted life")
    for seat in SEATS:
        require(all((t, seat) in water for t in range(59, len(frames)+1)),
                f"P{seat} missing contact samples")
    for channel, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        for r in rows(trace.with_suffix(f".{channel}.log")):
            if r[0] != tag:
                continue
            t, seat, lease = map(int, r[1:4])
            if not 60 <= t <= len(frames):
                continue
            require(r[4] == MAP and seat in SEATS and lease > 0 and leases.setdefault(seat, lease) == lease,
                    f"Wrong map or changed P{seat} actor lease at {t}")
            i = seat-1
            if tag == "MOVE1":
                # The guest step begins at the preceding published transform.
                key = int(frames[t]["KEYS"][i])
                require(seat > 1 and (t, seat) not in moves and int(r[5]) == int(r[7]) == key
                        and not key & ~int(r[6]) and math.dist(tuple(map(float, r[11:])), points[t-1][i]) < .01
                        and (int(r[9]) & 3) == (water[t-1, seat][3] | (water[t-1, seat][1] << 1)),
                        f"Unmatched P{seat} movement at {t}")
                moves.add((t, seat))
            elif int(r[5]) & 15:
                key, gen, seq, axis = map(int, r[5:9])
                require(axis == AXIS and math.dist(tuple(map(float, r[9:])), (0, 1)) < .001
                        and gen == int(frames[t]["OWNERS"][i]) and seq and any(
                            frames[u]["SAMPLES"][2*i:2*i+2] == r[6:8] and int(frames[u]["KEYS"][i]) == key
                            for u in (t-1, t, t+1) if u in frames), f"Unbound P{seat} heading at {t}")
                headings.add((t, seat))
    report["actor_leases"] = leases
    require(len(set(leases.values())) == 4, "Missing or aliased actor leases")
    for seat in SEATS:
        i = seat-1
        info = report["players"][seat]
        ticks = range(60, len(frames)+1)
        require(seat == 1 or all((t, seat) in moves for t in ticks), f"P{seat} missing movement")
        driven = [t for t in ticks if int(frames[t]["KEYS"][i]) & 15
                  and .02 < math.dist(points[t-1][i], points[t][i]) <= 4]
        ground = [t for t in driven if water[t, seat][3:5] == (1, 1) and water[t, seat][6]]
        info.update(driven_ticks=len(driven), ground_contacts=len(ground),
                    wet_ticks=sum(water[t, seat][2] for t in ticks),
                    heading_ticks=sum((t, seat) in headings for t in driven))
        require(info["heading_ticks"] >= 12 and len(ground) >= 12, f"P{seat} unverified movement/contacts")
    return water


def intro(frames, points, actors, water, report, *, continuing=False):
    edges = report["edges"]
    require(any((r, a, b) == (0, 1, 3) and t < 60 for t, r, a, b in edges[13]),
            "Missing uncleared World 13 opener")
    path = [(t, a, b) for t, reflex, a, b in edges[23] if not reflex]
    require([(a, b) for _, a, b in path[:4]] == [(1, 6), (6, 7), (7, 8), (8, 3)],
            "Missing native guardian 1->6->7->8->3")
    start, six, seven, end = [t for t, _, _ in path[:4]]
    require(60 < start <= six <= seven < end <= len(frames)-15, "Incomplete intro window")
    events = report["temple_events"]
    require((events[:1] if continuing else events) in ([], [(end, "BEGIN", 15)]),
            "Mismatched TEMPLE observer")
    for t in range(start, end+1):
        body = actors[t].get(23)
        require(body and (body["family"], body["model"]) == ("garde_tfeu", "STN_ouodeugwod")
                and body["flags"] & 0x17 == 6 and 0 < body["hp"] == body["maximum"],
                f"Missing, inactive or damaged guardian at {t}")
    require(any(actors[t].get(38, {}).get("model") == "STN_Aglagla"
                and actors[t][38]["state"] == "active" for t in range(start, end+1)),
            "No active ice actor 38")
    require(any(p["tick"] == start and p["p1_to_wp7"] < 1 for p in report["placements"]),
            "Missing P1 placement at WP7")
    calls = report["intro_calls"]
    returned = [t for j, (t, node) in enumerate(calls[:-1]) if seven <= t < end
                and node == "eProc_ChangeComport" and calls[j+1] == (t, "eProc_ChangeComportReflex")]
    require(len(returned) == 1 and all(any(t == returned[0] and r == reflex and b == target
                                           for t, r, _, b in edges[1]) for reflex, target in ((0, 2), (1, 4)))
            and all(water[t, 1][5] and frames[t]["SCENE"] == frames[t]["EGATE"] == ["0"]
                    for t in range(end, end+16)), "Missing linked hero control return")
    report["intro"] = dict(start=start, hero_return=returned, complete=end)


def slide(frames, points, report):
    start = next((t for t, r, a, b in report["edges"][23] if (r, a, b) == (0, 1, 6)), len(frames)+1)
    end = report.get("intro", {}).get("complete", len(frames))
    doors = report["door_predicates"]
    require(list(doors) == list(DOORS) and 60 < doors[20] < doors[21] < doors[22] < start
            and all(min(math.dist(points[u][0], DOORS[uid]) for u in (t-1, t)) < radius+.1
                    for (uid, t), radius in zip(doors.items(), (40, 120, 80))),
            "Missing ordered native P1 door approaches")
    for seat in SEATS:
        i = seat-1
        # Do not let the scripted P1 snap, the arena box, or another
        # player's sector activation stand in for riding the slide.
        stop = start-1 if seat == 1 else end
        require(math.dist(points[60][i], START) < 3 and all(
            math.dist(points[t-1][i], points[t][i]) <= 4 for t in range(61, stop+1)),
            f"P{seat} discontinuous slide")
        cursor = 60
        checks = report["players"][seat]["passage"] = []
        for target, radius in ((DOORS[20], 16), ((0, -290, -75), 22), ((-157, -384, -142), 25),
                               ((-219, -266, -203), 32), ((14, -269, -300), 22),
                               (DOORS[21], 25), (DOORS[22], 18)):
            cursor = next((t for t in range(cursor+1, stop+1) if math.dist(points[t][i], target) <= radius
                           and int(frames[t]["KEYS"][i]) & 15), None)
            require(cursor, f"P{seat} did not reach {target} under input")
            checks.append(cursor)
    report["slide"] = True


def checkpoint(folder, frames, actors, water, report):
    require((folder/"checkpoint.txt").is_file(), "No checkpoint published")
    require(not (folder/"world.txt").exists(), "Ambiguous marker timeline")
    receipt = marker_receipt.verify(folder)
    tick, trigger = receipt["checkpoint"], receipt["trigger"]
    require(receipt["level"] == MAP and receipt["registered_world"] and receipt["mask"] == 15
            and trigger and trigger["actor"] == 30 and not trigger["after_restore"],
            "Missing owned marker 30 overlap")
    seat = trigger["seat"]
    marker = actors[tick].get(30)
    require(tick > 60 and marker and marker["state"] == "active" and math.dist(marker["xyz"], MARKER) < .02
            and water[tick, seat][3], "Missing ground or active checkpoint 30")
    # marker_receipt also accepts an exact stationary sample. The native
    # fallback in oso_last_support needs twelve consecutive grounded poses.
    row, = (r for r in report["life_events"] if r[0] == "MARKER_SAVE" and int(r[2]) == tick)
    prior = tuple(map(float, row[10:]))
    current = pose(frames[tick])[seat-1]
    if math.dist(current, prior) < .01:
        require(all(water[t, seat][3] and math.dist(pose(frames[t])[seat-1], current) <= .071
                    for t in range(tick-11, tick+1)), "Unconfirmed stationary marker support")
    state = (folder/"checkpoint-state.bin").read_bytes()
    word = int.from_bytes(world_fields(state)["42[36]"][-1], "little")
    require(word == int(frames[tick]["CELLS"][36]) and not word & 0x20, "Wrong saved World word 36")
    receipt.update(word36=word, owner=int(frames[tick]["OWNERS"][seat-1]),
                   actor_lease=report["actor_leases"][seat], position=current, prior=prior)
    report["checkpoint"] = receipt


def inspect(folder, *, pilot_type=Pilot, finish=None):
    folder = Path(folder)
    result = dict(scope="direct Water_20 diagnostic", passed=False, slide=False, errors=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        require(plan.get("diagnostic") == pilot_type.diagnostic
                and plan["mode"] == "direct" and plan["level"] == MAP and plan["players"] == 4
                and plan["sna"] == SHA and plan["axis"] == AXIS and plan["watch"] == WATCH
                and type(plan["ticks"]) is int and 180 <= plan["ticks"] <= 7200
                and re.fullmatch("[0-9a-f]{64}", plan["host"]), "Invalid direct route manifest")
        result.update(host=plan["host"], retail_actors=plan.get("retail_actors"))
        frames = host_frames(folder)
        points = describe(frames, result)
        actors = snapshots(frames, result)
        traces = sorted(folder.glob("*.trace"))
        result["boundaries"] = [r for p in traces for r in rows(p) if r[0] == "BOUNDARY"]
        log = folder/"checkpoint.log"
        result["checkpoint_events"] = log.read_text().splitlines() if log.exists() else []
        require(len(traces) == 1 and not result["boundaries"] and len(frames) == plan["ticks"],
                "Mixed visits, wipe or short capture")
        trace = traces[0]
        clock = native(trace, frames, points, result)
        owners = frames[1]["OWNERS"]
        require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0
                and len(result["owners"]) == 1 and not result["truncated"], "Bad owners or partial WORLD")
        key = result["world_keys"][1158]
        require(key == [(1, False)] or (finish and len(key) == 2 and key[0] == (1, False)
                                        and key[1][1] is True), "World 1158 missing, pre-cleared or set")
        require(not any(r.startswith(("RESTORE", "ENTRY", "REVISIT")) or r.endswith(" TEST")
                        for r in result["checkpoint_events"]) and not (folder/"checkpoint-state.entry").exists(),
                "Restored or forced entry")
        for t, f in frames.items():
            require(f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["LIFE"] == ["0"]*5
                    and min(hp(f)[:4]) > 0, f"Missing or dead hero at {t}")
        polls = mailboxes(folder, len(frames))
        commits = relay_samples(folder, owners)
        for seat in SEATS:
            result["players"][seat]["pilot"] = peer_check(folder, seat, frames, polls, commits, pilot_type)
        result["peer_agreement"] = True
        water = movement(trace, frames, points, result)
        # A native intro can start when just one hero arrives. Retain the
        # individual milestones even if the full party misses the route.
        for check in (lambda: intro(frames, points, actors, water, result, continuing=finish is not None),
                      lambda: slide(frames, points, result),
                      lambda: checkpoint(folder, frames, actors, water, result)):
            try:
                check()
            except (ValueError, KeyError, RuntimeError, OSError) as exc:
                result["errors"].append(str(exc))
        if finish:
            finish(trace, clock, frames, points, actors, water, result)
        result["passed"] = not result["errors"]
    except (ValueError, KeyError, TypeError, IndexError, OSError, RuntimeError, struct.error) as exc:
        result["errors"].append(str(exc))
    return result


def audit(folder):
    report = inspect(folder)
    require(report["passed"], "; ".join(report["errors"]))
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", "--audit", type=Path)
    cli.add_argument("--ticks", type=int)
    args = cli.parse_args()
    if args.capture and args.ticks is not None:
        cli.error("--ticks is for --record only")
    folder = args.capture or record(TICKS if args.ticks is None else args.ticks)
    report = inspect(folder)
    text = json.dumps(report, indent=2, allow_nan=False)
    if args.record:
        (folder/"result.json").write_text(text+"\n")
    print(text)
    if not report["passed"]:
        raise SystemExit(1)
