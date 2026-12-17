"""Direct Earth_20 diagnostic. Only --record starts a loopback host.

python -B -m qa.earth_board --preflight
python -B -m qa.earth_board --record [--ticks 3300]
python -B -m qa.earth_board --audit buildlogs/evidence/diagnostic-earth-...
"""
import argparse
import asyncio
from collections import defaultdict, deque
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from campaign.compile_events import parse_trace
from net import host
from net.client import Client
from net.protocol import frame_key
from qa.astro_route import INPUT_LIFETIME, RELEASE_AFTER, mailboxes
from qa.earned_drop import intersections, triangles
from qa.ending_handoff import DIAGNOSTIC, ROOT, digest, require
from qa.grapple_script import KNOWN, read_level
from qa.learn30_route import steer
from qa.rodeo_mushroom import rider_mask
from qa.shell_flight import rows
from qa.ski_ride import HEADING, JUMP, active, entity, xyz
from world import earth_profiles as retail
from world.lum_inventory import actors


MAP, UID = "Earth_20", 22
SNA = "Earth_20/Earth_20.sna"
LABELS = ["plate_forme", "IVP_plateforme"]
MARK = "Direct Earth_20 #22 diagnostic only. No campaign or earned progress.\n"
SPAWN = (-15472.3047, 3377.64819, -7286.13135)
LEDGE = (-15488.89, 3384.25, -7286.25)
STATION = (-15605.682, 3383.14, -7298.445)  # I7: d3 waypoint - 0.2
START, OBSERVE = 195, 84
LEGACY, RUNNER, REVISION = "earth-ivp-1", "earth-ivp-2", "earth-ivp-3"
SUBSCRIBE_AT, READY_AT = 24, 174
SOLO = ["1", "0", "0", "0"]
PATROL = ["uhnam", "ARG_Chenille_Re"]
DOOR = (-15480.27539, 3383.76196, -7286.40674)
FAR_SIDE = -15481.2  # beyond west edge of 0x5716c, onto 0x57078
DOOR_LABELS = ["matos_terre", "SUN_Porte_Simpl"]
MARKERS = {84: (-15488.5986, 3384.29712, -7286.10498),
           80: (-15579.67285, 3382.32446, -7294.67773)}
OWNERS = ["1", "2", "0", "0"]
SUBSCRIBE = (b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\n"
             b"KEYS\nHEALTH\nSCENES\nGATES\nHEADING\nPLATFORMS\nRIDERS\n")
FEED = ("LIFE", "MAXHP", "SCENE", "EGATE", "KEYS", "ACTIVE", "SAMPLE",
        "STATE", "PLATFORM", "WORLD")
WATCH = "22"
SON = "eCond_HierIsSonOfActor"
FIX = "eProc_FixePositionPerso"
SPEED = "eProc_ImposeAbsoluteSpeed"
LOCK = "eProc_SetPersoAbsolutePosition"
BOARD = [(1, SON, 1), (1, "eProc_SendMusicRequest", -1), (1, FIX, -1),
         (1, "eProc_ChangeOneCustomBit", -1), (1, "eProc_SetBrainComputeFrequency", -1),
         (1, "eProc_ChangeMyComport", -1)]


def player(f, seat):
    return tuple(map(float, f["STATE"][:3] if seat == 1 else f["STATE"][4:7]))


def packet(seq, key, src, axis):
    return f"INPUTT {seq} {key} {src}" + (f" {axis}" if axis else "")


def layout():
    base = retail.levels()
    require(retail.generate(base) == Path(retail.__file__).with_name(
        "oso_earth_sites.h").read_text(encoding="ascii"), "P115 site mismatch")
    data = read_level(base, SNA, retail.DIGESTS)
    word, ptr = retail.cage_readers(data)
    script = retail.Script(data, retail.ACTORS[0][1:6], 9, 69, 16)
    x, y, z = struct.unpack_from("<3f", data, ptr(ptr(script.mem+4)+12))
    require(math.dist((x, y, z-.2), STATION) < .002, "Unexpected IVP station")
    roster = {a.uid: a for a in actors(data)[0]}
    for uid, target in {50: DOOR, **MARKERS}.items():
        point = struct.unpack_from("<3f", data, ptr(ptr(roster[uid].std+12)+36)+4)
        require(math.dist(point, target) < .002, f"Wrong installed #{uid}")
    floors = []
    for ipo in (0x26954, 0x2980c, 0x281b4, 0x29a14, 0x283bc, 0x26d64):
        for identity, points, normal in triangles(data, ptr, ipo):
            elem, index = identity
            name = {0x3b528: "spawn", 0x5716c: "throat", 0x57078: "deck" if index < 4 else "shelf",
                    0x47bb0: "runup" if index in (1, 2) else "drop",
                    0x58734: "pit", 0x49f90: "wall_pit", 0x3e064: "strip"}.get(elem)
            if name and normal[2] > .75:
                lethal = name in ("pit", "wall_pit", "strip")
                material = ptr(elem)+12
                require(word(material) == 0xffffffff if name == "throat" else
                        word(ptr(material)) >> 16 == (0x800 if lethal else 4),
                        f"Unexpected {name} material")
                floors.append((name, points, normal))
    return floors


def preflight(exe):
    layout()
    image = exe.read_bytes()
    require(all(row[5].encode("ascii")+b"\0" in image for row in retail.ACTORS),
            "Missing P115 fixed actor names in release host")
    return sha256(image).hexdigest()


# Floor triangles 0x57078 -> 0x47bb0:1,2. Grab 0x47c8c (0x40),
# traverse south and leave above 0x47bb0:0,3. The lower brown surfaces
# 0x58734, 0x49f90 and 0x3e064 are 0x800, not a walkable shortcut.
COURSE = (
    ("lip", -15489.98, 3386.65, -7286.26),
    ("shelf", -15497.4, 3395.25, -7287.74),
    ("runup", -15511.65, 3394.6, -7287.75),
    ("wall", -15524.5, 3391.3, -7284),
    ("traverse", -15523, 3379.6, -7285),
    ("drop", -15522.3, 3372.6, -7291.1),
    ("neck", -15522.25, 3358, -7291.65),
    ("bend", -15521.7, 3334.7, -7292.4),
    ("step", -15536.8, 3334.2, -7291.9),
    ("top", -15546, 3334.3, -7289.9),
    ("turn", -15555.45, 3334.8, -7289.9),
    ("gap", -15555.45, 3349.6, -7291.1),
    ("bank", -15555.65, 3366.2, -7293.1),
    ("corner", -15555.9, 3382.55, -7293.9),
    ("marker", -15579.65, 3382.4, -7296.3),
    ("rim", -15595.9, 3383.1, -7299.55),
    ("board", *STATION),
)
# Use the north half of deck triangles 0x57078:4/5. In the first trace
# #35 swept across the southern edge at floor height during the approach.
LANDING = (-15498.15, 3396.65, -7287.74)


def present(f):
    # STATE repeats P1 for an empty slot. Only OWNERS / the relay's
    # independently derived ACTIVE identify a guest.
    return f["OWNERS"] == OWNERS if "OWNERS" in f else f["ACTIVE"] == ["3"]


class Pilot:
    """One bounded attempt, driven solely by completed peer frames."""

    def __init__(self, revision=REVISION):
        self.revision = revision
        self.axis = HEADING
        self.gate = {}
        self.ack_axes = {}
        self.join = self.subscribed = None
        self.leg = 0
        self.since = START
        self.reached, self.jumps = {}, {}
        self.stop = self.previous = self.probe = None
        self.side = 4
        self.last = 0
        self.ready = 0

    def halt(self, t, reason, pos):
        self.stop = t, reason, pos
        return 0

    def aim(self, pos, a, b):
        x, y = pos[:2]
        self.axis = 1 + round(math.atan2(y-b, x-a)*65536/math.tau) % 65536
        return 1

    def opening(self, t, f, pos):
        # #63's one-second pulse is already running during #60's intro.
        # P2 has an independent pad. Waiting for P1's handback misses #50.
        x, y, z = pos
        door = entity(f, 50)
        if not active(door, DOOR_LABELS) or abs(z-SPAWN[2]) > .6:
            return self.halt(t, "invalid_entry", pos)
        lift = xyz(door)[2]-DOOR[2]
        if x < DOOR[0]:
            self.gate.setdefault("plane", (t, pos, lift))
        if x < FAR_SIDE:
            self.gate.setdefault("clear", (t, pos))
        if "clear" not in self.gate and t >= 66 and lift < .1:
            return self.halt(t, "missed_door_50", pos)
        if x <= -15485.2:
            self.gate.setdefault("brake", (t, pos))
        if "brake" in self.gate:
            return 0
        # Cut around the inside corner of 0x3b46c without sliding along
        # its south face. Carry full UP through the turn; change only the
        # timed camera axis so keyboard inertia doesn't brake the runner.
        if y < 3381.02 and "turn" not in self.gate:
            a, b = -15474.77, 3382.22
        else:
            self.gate.setdefault("turn", (t, pos))
            if x > -15475.45:
                a, b = -15476.15, 3382.94
            elif x > -15478.8:
                a, b = -15480.55, 3383.25
            else:
                a, b = -15486.4, 3384.15
        return self.aim(pos, a, b)

    def step(self, t, f):
        pos = player(f, 2)
        old, self.previous = self.previous or pos, pos
        self.axis = HEADING
        if self.stop or (t < START and self.revision == LEGACY):
            return 0
        if f["LIFE"][0] != "0" or f["SCENE"] != ["0"] or f["EGATE"] != ["0"]:
            return self.halt(t, "control_lost", pos)
        if self.revision == REVISION:
            if not present(f):
                if self.join or t >= START-12:
                    return self.halt(t, "missing_guest", None)
                return 0
            self.join = self.join or t
            if int(f["KEYS"][9]) >> 16 == 143 or int(f["WORLD"][1]) <= 0:
                return self.halt(t, "terminal_guest", pos)
            if t < START:
                if t <= READY_AT or math.dist(pos, LEDGE) > .1:
                    return self.halt(t, "wrong_join", pos)
                return 0
        if rider_mask(f, UID):
            return self.halt(t, "contact", pos)
        if t < START:
            return self.opening(t, f, pos)
        actor = entity(f, UID)
        staged = (active(actor, LABELS) and rider_mask(f, UID) == 0
                  and math.dist(xyz(actor), STATION) < .18)
        self.ready = self.ready+1 if staged else 0
        x, y, z = pos
        key, clip = int(f["KEYS"][1]), int(f["KEYS"][9]) >> 16
        ground = clip in (0, 1, 2, 3, 215) and abs(z-old[2]) < .06
        while True:
            name, a, b, h = COURSE[self.leg]
            if self.revision == REVISION and name == "shelf":
                a, b, h = LANDING
            age = t-self.since
            if age > (540 if name == "traverse" else 360) or z < h-5:
                return self.halt(t, "blocked_"+name, pos)
            gap = math.hypot(x-a, y-b)
            if name == "traverse":
                # Local plane-2 horizontal sign follows the native camera.
                # Learn it once from observed Y travel; UP is local +Z.
                if y > b:
                    if not self.probe or key & 12 != self.side:
                        self.probe = t, y
                    if t-self.probe[0] >= 13:
                        if y > self.probe[1]+.2:
                            self.side ^= 12
                        self.probe = t, y
                    return self.side | (1 if z < h-1 else 2 if z > h+1 else 0)
            elif name == "wall" and clip in range(30, 43) and x < -15521:
                pass
            elif name in ("shelf", "wall", "drop", "top", "bank", "board"):
                if name == "board":
                    # I5 ramps transparency 0..255 by 3 before I6 arms.
                    if self.ready < 90:
                        if name in self.jumps:
                            return self.halt(t, "station_lost", pos)
                        return 0
                    a, b = xyz(actor)[:2]
                if name == "board" or name == "wall" or not (
                        ground and age > 28 and gap < 2.4 and abs(z-h) < 1.2):
                    leap = self.jumps.setdefault(name, {"request": t})
                    if key & JUMP:
                        leap.setdefault("down", t)
                    elif "down" in leap:
                        leap.setdefault("up", t)
                    if "down" not in leap and t-leap["request"] >= 12:
                        return self.halt(t, "no_echo_"+name, pos)
                    elapsed = t-leap.get("down", t)
                    coast = x+7*(x-old[0]), y+7*(y-old[1])
                    drive = (self.aim(pos, a, b) if self.revision == REVISION and name == "shelf"
                             else steer(pos, (a, b)))
                    if name != "wall" and (gap < .65 or math.dist(coast, (a, b)) < .65):
                        drive = 0
                    hover = name in ("shelf", "wall", "bank", "board") and gap > 1.8
                    held = elapsed < 17 or hover and "up" in leap and 37 <= elapsed < 127
                    return drive | (JUMP if held else 0)
            elif gap > (.48 if name == "lip" else .72 if name in ("runup", "gap", "rim") else 1.1):
                if self.revision == REVISION and name in ("lip", "runup"):
                    return self.aim(pos, a, b)
                return steer(pos, (a, b))
            elif not ground or abs(z-h) > 1.35:
                return 0
            self.reached[name] = t, pos
            self.leg += 1
            self.since = t

    def command(self, seat, t, f, budget):
        # Both sockets observe the stop, so the final samples can drain
        # before the host closes, even when the frame budget is longer.
        drive = self.step(t, f)
        if self.revision == REVISION and seat == 2:
            # First heartbeat makes the already subscribed socket ready.
            # No timed gameplay sample can reference an unpaired WORLD.
            if t == READY_AT and not self.stop and math.dist(player(f, 1), LEDGE) < .05:
                return 0, 0, 0
            if t < READY_AT or not present(f):
                return None
        mask = drive if seat == 2 else 0
        edge, self.last = mask != self.last, mask
        end = min(budget, self.stop[0]+OBSERVE) if self.stop else budget
        if t < end-3 and (edge or t % 3 == 0):
            return mask, t, self.axis if seat == 2 else 0

    def summary(self):
        target = COURSE[self.leg][0]
        if self.stop and self.stop[0] < START:
            target = "deck_join" if self.revision == REVISION else "door_50"
        return dict(target=target, door=self.gate, join=self.join, reached=self.reached,
                    jumps=self.jumps, stop=self.stop, last=self.previous, side=self.side,
                    vacant_station_ticks=self.ready)


async def stream(peer, folder, work, budget, subscribe):
    pilot = Pilot()
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        async def send(key=0, source=0, axis=0):
            peer.seq += 1
            raw = (packet(peer.seq, key, source, axis)+"\n").encode("ascii")
            peer.writer.write(raw)
            out.write(raw)
            await peer.writer.drain()

        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE)
        if peer.slot == 1:
            await send()
        frame, started = {}, False
        while True:
            try:
                raw = (await peer._line() if started or peer.slot == 2
                       else await asyncio.wait_for(peer._line(), .15))
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Replaced socket")
            out.write(raw)
            tag, stamp, *fields = raw.decode("ascii").split()
            started |= tag == "LEVEL"
            if tag in FEED:
                frame[tag] = fields
            if tag == "WORLD":
                t = int(stamp)
                command = pilot.command(peer.slot, t, frame, budget)
                if command:
                    await send(*command)
                if peer.slot == 1 and t == SUBSCRIBE_AT:
                    subscribe.set()
                if peer.slot == 2 and pilot.stop and t == pilot.stop[0]+OBSERVE:
                    (work/"stop").touch()
                frame = {}


async def session(work, folder, budget):
    args = host.parse_args(["--level", MAP, "--players", "1", "--capacity", "2",
                            "--bind", "127.0.0.1", "--port", "0", "--frames", str(budget),
                            "--pause-budget", "0", "--trace-dir", str(folder), "--record-world"])
    args.on_ready = lambda port: setattr(args, "port", port)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], []
    subscribe = asyncio.Event()

    async def connect(seat):
        if seat == 2:
            await subscribe.wait()
        peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
        peers.append(peer)
        require(peer.slot == seat and peer.token, "Wrong socket claim")
        await stream(peer, folder, work, budget, subscribe)

    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        tasks = [asyncio.create_task(connect(seat)) for seat in (1, 2)]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)
        await server


def inventory(folder):
    files = {}
    for path in folder.rglob("*"):
        require(not path.is_symlink(), "Redirected evidence")
        if path.is_file() and path != folder/"seal.json":
            files[path.relative_to(folder).as_posix()] = digest(path)
    return files


def plan(budget, sha, revision=REVISION):
    require(type(budget) is int and 300 <= budget <= 6000 and re.fullmatch("[0-9a-f]{64}", sha),
            "Invalid budget or host digest")
    require(revision in (LEGACY, RUNNER, REVISION), "Unknown Earth pilot")
    return dict(pilot=revision, mode="direct", level=MAP, guest=2, uid=UID,
                ticks=budget, host=sha, fix=KNOWN["Fix.sna"], sna=retail.DIGESTS[SNA])


def record(budget):
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    route = plan(budget, preflight(exe))
    base = ROOT/"buildlogs/evidence"
    base.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-earth-", dir=base))
    print("Evidence", folder, flush=True)
    (folder/DIAGNOSTIC).write_text(MARK)
    (folder/"route.json").write_text(json.dumps(route, indent=2))
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-earth-") as tmp:
        work = Path(tmp)
        clean.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder), OSO_AI_WATCH=WATCH)
        try:
            with patch.dict(os.environ, clean, clear=True):
                asyncio.run(asyncio.wait_for(session(work, folder, budget), 120+budget/15))
        finally:
            if (work/"game.log").is_file():
                shutil.copyfile(work/"game.log", folder/"game.log")
    require(route["host"] == digest(exe), "Host changed during capture")
    (folder/"seal.json").write_text(json.dumps(inventory(folder), indent=2, sort_keys=True))
    return folder


def timeline(path):
    frames, f = {}, {}
    with path.open("rb") as stream:
        for raw in stream:
            t = len(frames)+1
            key = frame_key(raw)
            require(key and key[1] == t, f"Bad native row or clock at {t}")
            kind = key[0].decode()
            require(kind not in f and ("STATE" not in f or kind in ("PLATFORM", "WORLD"))
                    and (kind not in ("PLATFORM", "WORLD") or "STATE" in f),
                    f"Duplicate or unpaired {kind} at {t}")
            f[kind] = raw.decode("ascii").split()[2:]
            if kind == "WORLD":
                frames[t], f = f, {}
    require(frames and not f, "Empty or partial native timeline")
    return frames


def observations(frames, revision=REVISION):
    """Unverified observations remain useful even if a companion is missing."""
    pilot = Pilot(revision)
    seen, tagged, hits, closest = 0, 0, [], None
    station = None
    for t, f in frames.items():
        pilot.step(t, f)
        actor = entity(f, UID)
        if actor and actor[1:3] == LABELS:
            seen += 1
            if station is None and math.dist(xyz(actor), STATION) < .18:
                station = t
            if present(f):
                dist = math.dist(player(f, 2), xyz(actor))
                if not closest or dist < closest[0]:
                    closest = dist, t, player(f, 2), xyz(actor)
        mask = rider_mask(f, UID)
        tagged += mask is not None
        if mask:
            hits.append((t, mask))
    guests = {t: f for t, f in frames.items() if present(f)}
    origin = player(next(iter(guests.values())), 2) if guests else None

    def plane_tick(seat):
        return next((t for t, f in frames.items() if t > 1
                     and (seat == 1 or t in guests and t-1 in guests)
                     and player(frames[t-1], seat)[0] >= DOOR[0] > player(f, seat)[0]), None)

    door = [(t, xyz(entity(f, 50))[2]) for t, f in frames.items() if active(entity(f, 50), DOOR_LABELS)]
    high = max(door, key=lambda p: p[1], default=None)
    closed = next((t for t, z in door if t > high[0] and z < DOOR[2]+.1), None) if high else None
    gate = dict(peak=high, closed=closed, p1_plane=plane_tick(1), p2_plane=plane_tick(2),
                first_p2=next(iter(guests), None),
                first_p2_key=next((t for t, f in guests.items() if int(f["KEYS"][1])), None),
                first_p2_travel=next((t for t, f in guests.items()
                                      if math.dist(player(f, 2)[:2], origin[:2]) > .05), None),
                furthest_west_before_close=min((player(f, 2)[0] for t, f in guests.items()
                                                if closed and t <= closed), default=None))
    hazards = {}
    damage = None
    for t, f in guests.items():
        pos = player(f, 2)
        for uid in range(32, 36):
            actor = entity(f, uid)
            if active(actor, PATROL):
                distance = math.dist(pos, xyz(actor))
                if uid not in hazards or distance < hazards[uid][0]:
                    hazards[uid] = distance, t, xyz(actor)
        hp = int(f["WORLD"][1])
        if not damage and t-1 in guests and hp < int(guests[t-1]["WORLD"][1]):
            door = entity(f, 50)
            damage = dict(tick=t, before=int(guests[t-1]["WORLD"][1]), after=hp, position=pos,
                          clip=int(f["KEYS"][9]) >> 16, plane_dx=round(pos[0]-DOOR[0], 5),
                          door_z=xyz(door)[2] if active(door, DOOR_LABELS) else None)
    return dict(frames=len(frames), revision=revision, gate=gate, pilot_replay=pilot.summary(),
                first_damage=damage, closest_patrol=hazards, visible=seen, closest=closest,
                first_station=station, tagged=tagged, rider_ticks=len(hits), first=hits[:3], last=hits[-3:])


def party(frames, revision=REVISION):
    joined = False
    for t, f in frames.items():
        solo = revision == REVISION and not present(f)
        if solo:
            require(not joined and t < START-12 and f["OWNERS"] == SOLO and f["WORLD"][1] == "-1"
                    and f["MAXHP"] == ["30", "0"] and f["SAMPLES"][2:4] == ["0", "0"]
                    and f["KEYS"][5] == f["KEYS"][9] == "0"
                    and player(f, 1) == player(f, 2), f"Invalid vacant P2 at {t}")
        else:
            require(present(f) and f["MAXHP"] == ["30", "30"] and 0 < int(f["WORLD"][1]) <= 30
                    and (revision != REVISION or t > READY_AT), f"Wrong active P2 at {t}")
            joined = True
        require(f["STATE"][3] == "1" and f["WORLD"][3] == "0"
                and f["SCENE"] == f["EGATE"] == ["0"] and f["LIFE"] == ["0", "0"]
                and 0 < int(f["WORLD"][0]) <= 30
                and f["HEADING"] == ["1"] and f["SAMPLES"][4:] == ["0"]*4
                and len(f["KEYS"]) == 12 and f["KEYS"][0] == "0" and f["KEYS"][2:4] == ["0", "0"]
                and not any(map(int, f.get("VEHICLE", ()))), f"Bad party, death or truncation at {t}")
        if revision in (LEGACY, REVISION) and t < START:
            require(f["KEYS"][1] == "0", "Driven during opening")
        if revision == RUNNER and t < START:
            require(f["KEYS"][1] in ("0", "1"), "Unexpected opening action")
        if t == 1:
            require(all(math.dist(player(f, s), SPAWN) < 1 for s in (1, 2)), "Wrong spawn")
        if revision == LEGACY and START-12 <= t <= START:
            require(math.dist(player(f, 2), SPAWN) < .3, "Wrong legacy P2 start")
        if t >= START:
            require(math.dist(player(f, 1), LEDGE) < .8, f"P1 moved at {t}")
        for row in f.get("PLATFORM", [])[1:]:
            uid, *axes = row.split(",")
            require(entity(f, int(uid)) is not None, f"Orphan transform at {t}")
            if axes[-1].startswith("R"):
                require(axes[-1] == "R0" or (uid == "22" and axes[-1] == "R2"),
                        f"Competing support at {t}")
            if int(uid) == UID:
                require(uid == str(UID) and len(axes) == 7 and active(entity(f, UID), LABELS),
                        f"Wrong IVP identity or missing rider tag at {t}")
                a, b = tuple(map(int, axes[:3])), tuple(map(int, axes[3:6]))
                require(all(abs(math.hypot(*v)-32767) < 4 for v in (a, b))
                        and abs(sum(x*y for x, y in zip(a, b))) < 200000, f"Bad IVP axes at {t}")


def relay_samples(folder, end):
    """Earth never releases a live seat. Only a terminal neutral expiry is legal."""
    writes, received, commits = defaultdict(deque), {1: {}, 2: {}}, {}
    last, expired = {}, set()
    previous = tick = 0
    # Native may poll once more after the last FRAME. A shutdown expiry
    # must postdate even that poll; it cannot supply a playable sample.
    final = max(int(r[1]) for r in rows(folder/"native.input.log"))
    for kind, ns, slot, owner, num, key, clock, field, reason in rows(folder/"relay.input.log"):
        stamp, s, seq, mask, at, value = map(int, (ns, slot, num, key, clock, field))
        require(s in received and owner == slot and stamp >= previous and tick <= at <= end
                and s not in expired, "Wrong relay owner, order or clock")
        previous, tick = stamp, at
        if kind == "RECV":
            require(not expired and seq == len(received[s])+1 and
                    ((reason == "OK" and 0 < value <= at) or (reason == "STALE" and mask == value == 0)),
                    "Invalid timed receive")
            received[s][seq] = value, mask, at
            last[s] = stamp
        elif kind == "COMMIT" and seq == 0:
            # Windows monotonic() (release) and QPC (audit) can differ by
            # a timer quantum. Do not apply a tolerance to gameplay.
            require(reason == "EXPIRED" and at == end and mask == value == 0 and stamp > final
                    and writes[s] and writes[s][-1][2] == (len(received[s]), s, 0)
                    and stamp-last[s] >= (RELEASE_AFTER-.016)*1e9, "Invalid terminal release")
            expired.add(s)
        else:
            require(not expired and kind == "COMMIT" and seq == len(received[s]) and seq > 0
                    and (s, seq) not in commits, "Unbound relay write")
            source, sent, _ = received[s][seq]
            require(mask == sent and value == (s if source else 0)
                    and reason == ("OK" if source else "STALE"), "Wrong relay write")
            commits[s, seq] = at, value, mask
            writes[s].append((stamp, at, (seq, value, mask)))
    return received, commits, mailboxes(folder, end, complete=True, writes=writes)


def sockets(folder, frames, budget, revision=REVISION):
    """Compare every recipient's actual ordered frames, not a common subset."""
    received, commits, polls = relay_samples(folder, len(frames))
    late = revision == REVISION
    subscribed = None
    if late:
        require(received[2][1][:2] == (0, 0) and READY_AT <= received[2][1][2] < START-12
                and commits[2, 1][1:] == (0, 0), "Expected P2 readiness on settled deck")
    for seat in (1, 2):
        log = rows(folder/f"p{seat}.log", socket=True)
        require(next(log) == ["ID", str(seat)], "Wrong socket")
        pilot, sent = Pilot(revision), {}

        def send(row, key=0, source=0, axis=0):
            n = len(sent)+1
            require(row == packet(n, key, source, axis).split()
                    and received[seat][n][:2] == (source, key)
                    and received[seat][n][2] <= len(frames), f"P{seat} foreign send {n}")
            sent[n] = source, key, axis

        both = ("ROSTER 3", "NAME 1 Player 1", "NAME 2 Player 2")
        roster = (("ROSTER 1", "NAME 1 Player 1", "GENERATIONS 1 0 0 0")
                  if late and seat == 1 else (*both, "GENERATIONS 1 2 0 0"))
        for text in ("TIMED 1", *roster, "HEADING 1", f"LEVEL 1 {MAP}"):
            row = next(log)
            while row[0] == "INPUTT":
                send(row)
                row = next(log)
            require(row == text.split(), f"Missing P{seat} {text}")
        require(bool(sent) == (not late or seat == 1), "Wrong initial heartbeat")
        last = 0
        for t, f in frames.items():
            if late and seat == 2 and t < subscribed:
                require((t, 2) not in polls, "P2 polled before subscription")
                continue
            row = next(log)
            if late and seat == 1 and row[0] == "GENERATIONS":
                require(not subscribed and SUBSCRIBE_AT < t <= SUBSCRIBE_AT+INPUT_LIFETIME
                        and row == "GENERATIONS 1 2 0 0".split(), "Wrong P2 subscription")
                for text in both:
                    require(next(log) == text.split(), "Wrong roster at join")
                subscribed = t
                row = next(log)
            gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
            mask = int(f["KEYS"][seat-1])
            for kind in FEED:
                if kind == "PLATFORM" and kind not in f:
                    continue
                values = (["3" if present(f) else "1"] if kind == "ACTIVE"
                          else [str(seq)] if kind == "SAMPLE" else f[kind])
                actual = row if kind == FEED[0] else next(log)
                require(actual == [kind, str(t), *values], f"P{seat} divergent {kind} at {t}")
            poll = polls.get((t, seat))
            if late and seat == 2 and not present(f):
                require(poll is None and not seq and not gen and not mask, "Input on absent P2")
            elif seq:
                src, key, axis = sent[seq]
                stamp, lease, raw = commits[seat, seq]
                require(gen == seat == lease and seq >= last and key == raw == mask
                        and 0 < src <= stamp < t <= src+INPUT_LIFETIME
                        and poll == (seq, gen, mask), f"P{seat} unbound input at {t}")
                last = seq
                pilot.ack_axes[t] = axis
            elif late and seat == 2:
                require(READY_AT < t <= READY_AT+INPUT_LIFETIME and not last and not mask and not gen
                        and poll == (1, 0, 0), f"Invalid P2 readiness poll at {t}")
            else:
                require(t <= INPUT_LIFETIME and not last and not mask and not gen
                        and (poll is None or isinstance(poll, tuple) and poll[1:] == (0, 0)),
                        f"P{seat} lost sample at {t}")
            command = pilot.command(seat, t, f, budget)
            if command:
                send(next(log), *command)
        require(next(log, None) is None and len(sent) == len(received[seat]),
                f"Extra P{seat} traffic")
        require(not late or subscribed, "Missing P2 subscription")
    pilot.subscribed = subscribed
    return pilot


def entry(trace, frames, report):
    raw = trace.read_bytes()
    visit, = parse_trace(raw)
    require(raw.splitlines()[0] == b"VISIT 1 Earth_20" and raw.endswith(b"\n") and visit["level"] == MAP
            and not visit["placements"] and not visit["boundary"] and not visit["applied"]
            and not visit["automatic"], "Not an uninterrupted cold Earth visit")
    begin, end = visit["entries"]
    require(begin[1:] == ("BEGIN", 60) and end[1:] == ("END", 60)
            and 0 < begin[0] < end[0] < START, "Missing #60 entry handoff")
    intro = [(t, *key[2:]) for _, t, key in visit["rows"] if key[1] == 60 and t < START]
    require((begin[0], 18, 29, 0, 4, 2) in intro
            and any(end[0] <= t < START and parts == [18, 29, 0, 2, 3] for t, *parts in intro),
            "Wrong opening controller")
    clocks = [r[1:] for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(clocks == [[str(t), str(t), MAP] for t in frames], "Wrong native clock")
    edges, gate = [], []
    for _, t, (level, uid, family, model, reflex, old, new) in visit["rows"]:
        require(t in frames and level == MAP, "Foreign edge")
        if uid == UID:
            require((family, model, reflex) == (14, 18, 0), "Wrong #22 controller")
            edges.append((t, old, new))
        if uid == 50:
            require((family, model, reflex) == (15, 27, 0), "Wrong #50 controller")
            gate.append((t, old, new))
    report["edges"] = edges
    report["entry"] = dict(begin=begin[0], end=end[0], door=gate,
                           release_positions=[player(frames[end[0]], 1),
                                              player(frames[end[0]], 2) if present(frames[end[0]]) else None])
    require([(a, b) for _, a, b in gate] == [(1, 2), (2, 5), (5, 6), (6, 4), (4, 2)]
            and gate[1][0] <= begin[0] < gate[2][0] == gate[3][0] < gate[4][0] < end[0],
            "Missing #50 open/close cycle")
    return edges


def crossing(frames, steps, pilot, report):
    start, peak, closed = [report["entry"]["door"][i][0] for i in (1, 2, 4)]
    heights = {}
    for t in range(start, closed+1):
        door = entity(frames[t], 50)
        require(active(door, DOOR_LABELS) and math.dist(xyz(door)[:2], DOOR[:2]) < .1,
                f"Wrong entry door at {t}")
        heights[t] = xyz(door)[2]-DOOR[2]
    require(max(heights.values()) > 4.8 and heights[peak] > 4.6 and abs(heights[closed]) < .1,
            "No measured door lift and close")
    if pilot.revision == REVISION:
        plane, = [t for t in heights if player(frames[t-1], 1)[0] >= DOOR[0] > player(frames[t], 1)[0]]
        first = pilot.join
        require(heights[plane] > 1.5 and 3382.6 < player(frames[plane], 1)[1] < 3385.35
                and player(frames[closed], 1)[0] < FAR_SIDE
                and all(math.dist(player(frames[t-1], 1), player(frames[t], 1)) < .45
                        for t in range(2, READY_AT+1)), "Unproven P1 door passage")
        require(report["entry"]["end"] < READY_AT < first < START-12 and START in frames
                and all(math.dist(player(frames[t], 1), LEDGE) < .05
                        for t in range(READY_AT-11, START+1))
                and all(steps[t][0] == 1 and math.dist(player(frames[t], 2), LEDGE) < .05
                        for t in range(first, START+1)), "Unsettled native deck join")
        report["deck_join"] = dict(p1_plane=plane, subscribed=pilot.subscribed, ready=READY_AT,
                                   first_step=first, neutral_through=START, placement="CURRENT")
        return
    require("plane" in pilot.gate, f"P2 missed door #50 (closed {closed}); no platform handoff")
    tick, point, lift = pilot.gate["plane"]
    require(start < tick < closed and lift > 1.5 and 3382.6 < point[1] < 3385.35
            and steps[tick][0] == 1 and player(frames[tick-1], 2)[0] >= DOOR[0]
            and "clear" in pilot.gate and pilot.gate["clear"][0] < closed,
            "No grounded P2 crossing under raised #50")
    require(START in frames and all(player(frames[t], 2)[0] < FAR_SIDE for t in range(closed, START+1))
            and all(frames[t]["KEYS"][1] == "0" and steps[t][0] == 1
                    and math.dist(player(frames[t], 2), (-15486.4, 3384.15, -7286.24)) < 1.7
                    for t in range(START-12, START+1)), "Guest did not settle on far shelf")
    report["door_crossing"] = dict(tick=tick, lift=round(lift, 3), clear=pilot.gate["clear"][0])


def controller(trace, frames, report):
    edges = report["edges"]
    require([(a, b) for _, a, b in edges] == [(1, 7), (7, 5), (5, 6), (6, 2)]
            and edges[1][0] < edges[2][0] < edges[-1][0] and START < edges[-1][0],
            "Missing startup or interrupted IVP journey")
    dispatch = edges[-1][0]
    calls = defaultdict(list)
    previous = 0
    for level, stamp, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t = int(stamp)
        require(level == MAP and actor == "22" and t in frames and t >= previous
                and rule in ("1", "2", "3") and not node.startswith("eProc_ChangeMap"),
                "Foreign AI event")
        previous = t
        calls[t].append((int(rule), node, int(value)))
    report["boarding_calls"] = calls[dispatch]
    return dispatch, calls


def guest_steps(trace, frames, dispatch, pilot=None, report=None, floors=()):
    late = pilot is not None and pilot.revision == REVISION
    first = pilot.join if late else 1
    require(first in frames, "No native P2 activation")
    steps, axes, lease = {}, set(), None
    for r in rows(trace.with_suffix(".movement.log")):
        t = int(r[1])
        require(len(r) == 14 and r[0] == "MOVE1" and r[2] == "2" and r[4] == MAP
                and t == len(steps)+first and t in frames, "Missing or duplicate native step")
        flags, point = int(r[9]), tuple(map(float, r[11:]))
        steps[t] = flags, point
        lease = lease or int(r[3])
        key = int(frames[t]["KEYS"][1])
        require(1 < lease == int(r[3]) < 2**64 and int(r[5]) == int(r[7]) == key
                and not key & ~int(r[6]) and 0 <= flags < 32 and all(map(math.isfinite, point)),
                f"Lost actor, map or input at {t}")
        if t == first:
            if late:
                target = player(frames[first-1], 1)
                require(lease == 2 and flags == 1 and math.dist(point, target) < .01
                        and math.dist(player(frames[first], 2), target) < .01, "Wrong first guest step")
            continue
        before, after = player(frames[t-1], 2), player(frames[t], 2)
        # Native I6 places the passenger before its MOVE1. Subsequent
        # r3 corrections can also precede the guest's turn.
        limit = 3.2 if t == dispatch else 1.1
        if t < START:
            limit = .32
        require(math.dist(before, after) < limit and math.dist(before, point) <
                (.1 if t < dispatch else limit), f"Guest discontinuity at {t}")
    require(len(steps) == len(frames)-first+1, "Short movement journal")
    for r in rows(trace.with_suffix(".heading.log")):
        t = int(r[1])
        require(len(r) == 11 and r[0] == "HEADING1" and t in frames and r[4] == MAP
                and r[2] in ("1", "2"), "Wrong heading row")
        i = int(r[2])-1
        require((not i or t >= first) and int(r[3]) == (lease if i else 1) and r[5] == frames[t]["KEYS"][i]
                and r[6:8] == frames[t]["SAMPLES"][2*i:2*i+2], f"Wrong axis owner or sample at {t}")
        if int(r[5]) & 15:
            axis = pilot.ack_axes[t] if pilot else HEADING
            angle = (axis-1)*math.tau/65536
            require(i == 1 and int(r[8]) == axis > 0
                    and math.dist(tuple(map(float, r[9:])), (math.cos(angle), math.sin(angle))) < .001,
                    f"Wrong P2 axis at {t}")
            axes.add(t)
    if dispatch in frames:
        require(len(axes) >= 300 and any(dispatch-100 <= t < dispatch for t in axes),
                "Missing P2 steering")
    beats, markers, join = [], {}, None
    life = list(rows(trace.with_suffix(".life.log")))
    if report is not None:
        native = report["native"] = dict(lease=lease, moves=len(steps), headings=len(axes), markers=markers)
        views = [r for r in life if r[0] == "DEATH_VIEW"]
        if views:
            native["terminal_views"] = dict(first=views[0], last=views[-1], rows=len(views))
        support = {}
        for t, (flags, point) in steps.items():
            if flags != 1:
                continue
            x, y, z = point
            for _, name, _ in intersections(floors, (x, y, z+.15), (x, y, z-.15)):
                span = support.setdefault(name, [t, t])
                span[1] = t
        native["grounded_steps"] = support
    for tag, stamp, *fields in life:
        if tag == "JOINPLACE":
            require(late and not join and int(stamp) == first and len(fields) == 6
                    and fields[:3] == ["2", str(lease), "CURRENT"]
                    and math.dist(tuple(map(float, fields[3:])), steps[first][1]) < .01,
                    "Unmatched native JOINPLACE")
            join = first
            continue
        if tag == "MARKER_SAVE":
            require(stamp == MAP and len(fields) == 11, "Malformed marker")
            t, uid, seat, mask, resumed = map(int, fields[:5])
            anchor, prior = tuple(map(float, fields[5:8])), tuple(map(float, fields[8:]))
            require(t in frames and uid in MARKERS and uid not in markers
                    and mask == (1 if late and t < first else 3) and not resumed
                    and (seat == 1 or t >= first)
                    and (uid, seat) in ((84, 1), (80, 2)) and math.dist(anchor, MARKERS[uid]) < .01,
                    "Wrong marker or guest recovery")
            actor = entity(frames[t], uid)
            require(active(actor, ["GenCheckpoint", "CHR_CheckP"]) and math.dist(xyz(actor), anchor) < .1
                    and math.dist(player(frames[t], seat), anchor) <= 1.5001
                    and any(math.dist(player(frames[n], seat), prior) < .01
                            for n in range(max(t-89, first if seat == 2 else 1), t+1)),
                    "Unmatched marker receipt")
            markers[uid] = t
            continue
        require(tag in ("PAUSE", "LIFE") and int(stamp) in frames,
                f"Interrupted life: {tag} {stamp} {' '.join(fields)}")
        if tag == "LIFE":
            require(len(fields) == 5 and fields[:2] == ["0", "0"] and fields[-1] == "0",
                    "Dead native seat")
            beats.append(int(stamp))
    require(beats == list(range(60, len(frames)+1, 60)), "Missing life heartbeat")
    require(not late or join == first, "Missing native JOINPLACE")
    if report is not None and pilot and pilot.revision == RUNNER:
        close = report["entry"]["door"][-1][0]
        require(sum(t < close for t in axes) >= 30, "No timed steering during entry")
    return steps


def approach(pilot, frames, steps):
    for name in ("shelf", "wall", "drop", "top", "bank", "board"):
        jump = pilot.jumps[name]
        require(0 < jump["down"]-jump["request"] < 12 and 15 <= jump["up"]-jump["down"] <= 28,
                f"Missing bound jump/release at {name}")
    launch = pilot.jumps["board"]["down"]
    landing = pilot.stop[0]
    takeoff = steps[launch][1]
    require(steps[launch][0] == 1 and 30 < landing-launch < 210
            and math.dist(takeoff, COURSE[-2][1:]) < 2
            and max(player(frames[t], 2)[2] for t in range(launch, landing)) > takeoff[2]+2
            and all(steps[t][0] == 0 for t in range(landing-10, landing+1)),
            "Missing physical final jump from rim")


def journey(frames, steps, dispatch, calls):
    """Require one R0 -> R2 landing and sustained, driven #22 translation."""
    d = dispatch
    require(24 < d <= len(frames)-48, "Short IVP window")
    require(all(rider_mask(frames[t], UID) == 0 for t in range(d-21, d-1))
            and all(rider_mask(frames[t], UID) in (None, 0) for t in range(1, d-1)),
            "Missing explicit vacancy or prior rider")
    for t in range(d-21, d):
        actor = entity(frames[t], UID)
        require(active(actor, LABELS) and math.dist(xyz(actor), STATION) < .18,
                "Not a stationary boarding")
    foot = player(frames[d-1], 2)
    require(math.dist(foot[:2], STATION[:2]) < 3 and abs(foot[2]-STATION[2]-.9) < 1
            and max(player(frames[t], 2)[2] for t in range(d-24, d)) > foot[2]+.45,
            "No descending landing")
    require(calls[d][:len(BOARD)] == BOARD, "Missing I6 support, placement or transition")
    require(math.dist(steps[d][1], (*STATION[:2], STATION[2]+.9)) < .25,
            "I6 placement not applied to guest")
    positions, locks = [], []
    for t in range(d-1, len(frames)+1):
        f, actor = frames[t], entity(frames[t], UID)
        require(rider_mask(f, UID) == 2 and active(actor, LABELS), f"Lost exclusive R2 at {t}")
        if t < len(frames):
            require(steps[t+1][0] & 24 == 24, f"Missing parent or dynamics at {t+1}")
        if t < d:
            continue
        p, q = player(f, 2), xyz(actor)
        require(math.dist(p, (q[0], q[1], q[2]+.9)) < .65, f"P2 not riding #22 at {t}")
        if t >= d+INPUT_LIFETIME:
            require(f["KEYS"][:2] == ["0", "0"], f"Driven ride at {t}")
            positions.append(q)
        require(math.dist(q, xyz(entity(frames[t-1], UID))) < .6, f"IVP jump at {t}")
        # I6 P341 sets brain frequency 2; P69 restarts immediately.
        # I2r3's If4 counts brain turns, not native WORLD frames.
        ops = calls.get(t, [])
        if (t-d) % 2:
            require(not ops, f"Off-cadence IVP turn at {t}")
            continue
        actions = [op for op in ops[len(BOARD) if t == d else 0:] if op[1] in (SPEED, SON, LOCK)]
        if actions and actions[-1] == (3, LOCK, -1):
            locks.append(t)
            actions.pop()
        require(actions == [(1, SPEED, -1), (2, SON, 1)], f"Missing I2 travel or rider check at {t}")
    travel = math.dist(positions[0], positions[-1])
    require(locks and locks[0] < d+8 and locks == list(range(locks[0], len(frames)+1, 8)),
            "Missing If4 passenger corrections")
    require(travel > 1.5 and len(set(positions)) >= 15
            and math.dist(player(frames[d+INPUT_LIFETIME], 2), player(frames[len(frames)], 2)) > 1,
            "No independent IVP translation with neutral passenger")
    return dict(landing=d-1, dispatch=d, through=len(frames), corrections=len(locks),
                neutral_samples=len(positions), displacement=round(travel, 4))


def audit(folder, report):
    world, = folder.glob("*.world.log")
    frames = timeline(world)
    route_path = folder/"route.json"
    route = json.loads(route_path.read_bytes()) if route_path.is_file() else {}
    revision = route.get("pilot") if isinstance(route, dict) else None
    report["unverified"] = observations(frames, revision or REVISION)
    require(report["unverified"]["tagged"], "No explicit #22 rider tags; visibility cannot prove boarding")
    require((folder/DIAGNOSTIC).is_file() and (folder/DIAGNOSTIC).read_text() == MARK,
            "Missing diagnostic marker")
    budget = route["ticks"]
    require(route == plan(budget, route["host"], revision), "Foreign recording")
    require(json.loads((folder/"seal.json").read_bytes()) == inventory(folder), "Changed raw evidence")
    floors = layout()
    trace, = folder.glob("*.trace")
    party(frames, revision)
    pilot = sockets(folder, frames, budget, revision)
    report["paired_frames"] = len(frames)-(pilot.subscribed or 1)+1
    edges = entry(trace, frames, report)
    dispatch = next((t for t, a, b in edges if (a, b) == (6, 2)), len(frames)+1)
    steps = guest_steps(trace, frames, dispatch, pilot, report, floors)
    crossing(frames, steps, pilot, report)
    if revision == REVISION:
        support = report["native"]["grounded_steps"]
        require(support.get("deck", [None])[0] == pilot.join and
                not {"pit", "wall_pit", "strip"}.intersection(support), "Unsafe guest support")
        require("shelf" in support and "runup" in support and
                START < support["shelf"][0] < support["runup"][0], "Missing grounded shelf or runup")
    require(pilot.stop and pilot.stop[1] == "contact" and pilot.leg == len(COURSE)-1
            and "up" in pilot.jumps.get("board", {}) and pilot.stop[0]+OBSERVE <= len(frames) <= budget,
            "No complete guest approach and contact observation")
    dispatch, calls = controller(trace, frames, report)
    require(dispatch == pilot.stop[0]+1, "Contact not bound to native dispatch")
    approach(pilot, frames, steps)
    report["ride"] = journey(frames, steps, dispatch, calls)


def main():
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--preflight", action="store_true")
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--ticks", type=int)
    opt = cli.parse_args()
    if not opt.record and opt.ticks is not None:
        cli.error("--ticks is for --record only")
    if opt.preflight:
        print("P115 profiles and host names:", preflight(ROOT/"patched/build/Release/Rayman2.exe"))
        return
    folder = opt.audit or record(3300 if opt.ticks is None else opt.ticks)
    report = dict(diagnostic_passed=False, complete=False, directory=str(folder))
    try:
        audit(folder, report)
        report["diagnostic_passed"] = True
    except OSError as exc:
        report["error"] = str(exc)
    except (ValueError, KeyError, TypeError, IndexError, StopIteration, OverflowError) as exc:
        report["error"] = repr(exc)
    print(json.dumps(report, indent=2, allow_nan=False))
    if not report["diagnostic_passed"]:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
