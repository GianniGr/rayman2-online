"""Two independent direct-map starts. Only --record launches the host.

python -B -m qa.whale_air --record
python -B -m qa.whale_air --audit DIRECTORY
Add --level Whale_05 or --level Whale_10 to exercise just one arm.
"""
import argparse
import asyncio
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net import host
from net.client import Client
from net.protocol import frame_key
from qa.astro_route import INPUT_LIFETIME, mailboxes, relay_inputs
from qa.grapple_script import ROOT, require
from qa.shell_flight import rows
from qa.whale_entry import AXIS, controls


BANK, CHASE = "Whale_05", "Whale_10"
END = {BANK: 5100, CHASE: 1450}
WATCH = {BANK: "pool", CHASE: "18"}
OWNERS = ["1", "2", "0", "0"]
SUBSCRIBE = (b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\n"
             b"KEYS\nHEALTH\nSCENES\nGATES\nHEADING\n")
WIRE = ("LIFE", "MAXHP", "SCENE", "EGATE", "KEYS", "ACTIVE", "SAMPLE", "STATE", "WORLD")
IDLE = (0, 0)
INTERCEPT = b"intercept-1\n"


def xyz(f, seat):
    return tuple(map(float, f["STATE"][0:3] if seat == 1 else f["STATE"][4:7]))


def whale(f):
    found = [v.split(",") for v in f["WORLD"][4:] if v.startswith("18,baleine,CHR_Baleine_a_b,")]
    require(len(found) == 1, "Missing or ambiguous Whale_10 #18")
    return tuple(map(float, found[0][6:9]))


class Pilot:
    """Uses only this socket's snapshots. Forward is opposite camera-down."""
    def __init__(self, level, seat, *, legacy=False):
        self.level, self.seat = level, seat
        self.legacy = legacy
        self.target = None
        self.diving = False
        self.previous = self.last_dead = 0
        self.surfaced = self.parked = False

    def step(self, t, f):
        if self.seat == 1:
            # Keep a grounded survivor on 05. On 10, steer away from the
            # chase briefly, then leave P1 underwater as a negative control.
            return (513, 16385) if self.level == CHASE and 475 <= t < 540 else IDLE
        x, y, z = xyz(f, 2)
        if self.level == BANK:
            if int(f["LIFE"][0]) & 2:
                self.last_dead = t
                return IDLE
            if self.last_dead:
                return (8, AXIS) if 75 <= t-self.last_dead < 103 else IDLE
            if t < 615:
                key = controls(t, False, False)[1]
                return (key, AXIS) if key else IDLE
            if t < 925:
                # Reverse the horizontal approach during ascent, stop before
                # swimming onto the bank, allow time for the native dry arm.
                self.surfaced |= z > -24.65
                return IDLE if self.surfaced else (17, 16385)
            self.parked |= z < -43
            return IDLE if self.parked else (513, AXIS)
        if t < 475:
            return IDLE
        a, b, c = whale(f)
        if self.legacy:
            # Replay only: the original pursuit followed #18 down past the drop.
            target = -3611.9 if x < 15744 else c+6
            pitch = 512 if z > target+1.5 else 16 if z < target-1.5 else 0
        else:
            # Estimate the first accessible d9 drop from #18's stationary
            # approach. It stays there when #18 accelerates down the channel.
            aim = a-4.1, b, c+6.2
            if self.target is None and t >= 775:
                self.target = aim
            a, b, target = self.target or aim
            # At full pitch the recorded forward speed more than halved.
            # Close horizontally first, then level out early for vertical drift.
            # Bound the shallow leg if the entrance slows us down.
            self.diving |= math.hypot(x-a, y-b) <= 22 or t >= 840
            if not self.diving:
                target = -3611.9
            pitch = 512 if z > target+4 else 16 if z < target-4 else 0
            if self.target and math.dist((x, y, z), self.target) < 4:
                return IDLE
        axis = 1 + round(math.atan2(y-b, x-a)*65536/math.tau) % 65536
        return (1 | pitch, axis) if math.hypot(x-a, y-b) > 2 or pitch else IDLE

    def command(self, t, f):
        key, axis = self.step(t, f)
        edge, self.previous = key != self.previous, key
        if t < END[self.level] and (edge or t % 3 == 0):
            return key, t, axis


def packet(seq, key, src, axis):
    return f"INPUTT {seq} {key} {src}" + (f" {axis}" if axis else "")


async def stream(peer, folder, level):
    pilot = Pilot(level, peer.slot)
    with (folder/f"p{peer.slot}.log").open("xb") as out:
        async def send(key=0, src=0, axis=0):
            peer.seq += 1
            raw = (packet(peer.seq, key, src, axis)+"\n").encode("ascii")
            peer.writer.write(raw)
            await peer.writer.drain()
            out.write(raw)

        out.write(f"ID {peer.slot}\n".encode())
        peer.writer.write(SUBSCRIBE)
        await send()
        f, started = {}, False
        while True:
            try:
                raw = await peer._line() if started else await asyncio.wait_for(peer._line(), .15)
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Replaced socket")
            out.write(raw)
            tag, stamp, *data = raw.decode("ascii").split()
            started |= tag == "LEVEL"
            if tag in WIRE:
                f[tag] = data
            if tag == "WORLD":
                t = int(stamp)
                command = pilot.command(t, f)
                if command:
                    await send(*command)
                f = {}


async def session(box, folder, level):
    args = SimpleNamespace(bind="127.0.0.1", port=0, players=2, capacity=2,
                           level=level, campaign=box/"campaign.json", frames=END[level],
                           pause_budget=0, persistent=True, trace_dir=folder, record_world=True)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(box, args, closed))
    peers, tasks = [], []
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("No listener")
            await asyncio.sleep(.02)
        for seat in (1, 2):
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Wrong socket claim")
        # Subscribe only after both claims, before either seat is ready.
        tasks = [asyncio.create_task(stream(p, folder, level)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in [server, *tasks]:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def environment(level, box, folder):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    env.update(OSO_WATER_TRACE="1", OSO_AI_WATCH=WATCH[level],
               OSO_BANK_SWIM_LOG=str(folder/"bank.log"), OSO_INPUT_AUDIT=str(folder),
               OSO_PROFILE=str(box/"profile"), OSO_SAVE_SURVEY=str(folder/"survey.log"))
    for name in ("air", "shot", "hurt", "incoming"):
        env[f"OSO_{name.upper()}_LOG"] = str(folder/f"{name}.log")
    return env


def record(levels):
    root = ROOT/"buildlogs/evidence"
    root.mkdir(exist_ok=True, parents=True)
    base = Path(tempfile.mkdtemp(prefix="diagnostic-whale-air-", dir=root))
    print("Evidence", base, flush=True)
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    digest = sha256(exe.read_bytes()).hexdigest()
    for level in levels:
        folder = base/level
        folder.mkdir()
        if level == CHASE:
            (folder/"pilot.txt").write_bytes(INTERCEPT)
        with tempfile.TemporaryDirectory(prefix="oso-air-") as tmp:
            box = Path(tmp)
            env = environment(level, box, folder)
            with patch.dict(os.environ, env, clear=True), host.campaign_writer(box/"campaign.json"):
                asyncio.run(asyncio.wait_for(session(box, folder, level), 100+END[level]/15))
            require(sha256(exe.read_bytes()).hexdigest() == digest, "Host changed")
            (folder/"host.sha256").write_text(digest+"\n")
    return base


def timeline(folder, level):
    world, = folder.glob("*.world.log")
    trace, = folder.glob("*.trace")
    frames, f = {}, {}
    with world.open("rb") as stream:
        for raw in stream:
            key = frame_key(raw)
            t = len(frames)+1
            require(key and key[1] == t and key[0].decode() not in f, f"Torn native frame {t}")
            kind = key[0].decode()
            f[kind] = raw.decode("ascii").split()[2:]
            if kind == "WORLD":
                require(f["OWNERS"] == OWNERS and f["STATE"][3] == "1" and f["WORLD"][3] == "0"
                        and len(f["KEYS"]) == 12 and f["HEADING"] == ["1"]
                        and f["SCENE"] == f["EGATE"] == ["0"] and len(f["LIFE"]) == 2
                        and f["SAMPLES"][4:] == ["0"]*4 and f["KEYS"][2:4] == ["0", "0"]
                        and f["MAXHP"] == ["30", "30"], f"Wrong party or control gate at {t}")
                if t > (105 if level == BANK else 475) and frames[t-1]["LIFE"][0] == f["LIFE"][0] == "0":
                    require(all(math.dist(xyz(f, s), xyz(frames[t-1], s)) < 2 for s in (1, 2)),
                            f"Unexplained relocation at {t}")
                frames[t], f = f, {}
    require(not f and len(frames) == END[level], "Incomplete native visit")
    visit = list(rows(trace))
    require([r for r in visit if r[0] == "VISIT"] == [["VISIT", "1", level]], "Wrong visit")
    start, stop = [r for r in visit if r[0] == "ENTRY"]
    uid = "57" if level == BANK else "35"
    require(start[2:] == ["BEGIN", uid] and stop[2:] == ["END", uid]
            and 0 < int(start[1]) < int(stop[1]) <= (105 if level == BANK else 475),
            "Missing native opening handoff")
    clocks = [r[1:] for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(clocks == [[str(t), str(t), level] for t in frames], "Engine and WORLD clocks differ")
    return trace, frames, int(stop[1])


def sockets(folder, level, frames):
    received, commits = relay_inputs(folder, OWNERS)
    native = mailboxes(folder, len(frames), complete=True)
    require(not received[3] and not received[4], "Extra relay seat")
    version = folder/"pilot.txt"
    legacy = level == CHASE and not version.exists()
    if level == CHASE and not legacy:
        require(version.read_bytes() == INTERCEPT, "Unknown chase pilot")
    axes = {}
    for seat in (1, 2):
        pilot = Pilot(level, seat, legacy=legacy)
        journal = iter(rows(folder/f"p{seat}.log", socket=True))
        require(next(journal) == ["ID", str(seat)], "Wrong seat")
        hello = iter(["TIMED 1", "ROSTER 3", "NAME 1 Player 1", "NAME 2 Player 2",
                      "GENERATIONS 1 2 0 0", "HEADING 1"])
        sent = {}

        def send(row, key, src, axis):
            seq = len(sent)+1
            require(row == packet(seq, key, src, axis).split()
                    and received[seat][seq][:2] == (src, key), f"P{seat} foreign send {seq}")
            sent[seq] = src, key, axis

        for row in journal:
            if row[0] == "LEVEL":
                require(row == ["LEVEL", "1", level], "Wrong socket level")
                break
            if row[0] == "INPUTT":
                send(row, 0, 0, 0)
            else:
                require(row == next(hello).split(), "Wrong handshake")
        require(sent and not list(hello), "Incomplete handshake")
        last = gap = 0
        for t, f in frames.items():
            gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
            mask = int(f["KEYS"][seat-1])
            # POLL precedes the life decision, SAMPLES follows it. The guest
            # still polls while spectating but cannot acknowledge that input.
            blocked = (int(f["LIFE"][0]) | int(frames.get(t-1, f)["LIFE"][0])) & (1 << (seat-1))
            poll = native.get((t, seat))
            expected = (0, 0, 0)
            if poll and poll[1]:
                number, generation, raw = poll
                require(number in sent and (seat, number) in commits, f"Uncommitted P{seat} sample at {t}")
                src, key, axis = sent[number]
                at, lease, applied = commits[seat, number]
                require(generation == lease == seat and last <= number and key == applied == raw
                        and 0 < src <= at < t <= src+INPUT_LIFETIME and not (blocked and key),
                        f"P{seat} unbound input {t}")
                last = number
                if not blocked:
                    expected = poll
                    axes[t, seat] = axis
            gap = 0 if seq or blocked else gap+1
            require((seq, gen, mask) == expected and gap <= INPUT_LIFETIME,
                    f"P{seat} missing or stale native reply {t}")
            for kind in WIRE:
                values = ["3"] if kind == "ACTIVE" else [str(seq)] if kind == "SAMPLE" else f[kind]
                require(next(journal) == [kind, str(t), *values], f"P{seat} divergent {kind} {t}")
            command = pilot.command(t, f)
            if command:
                send(next(journal), *command)
        require(next(journal, None) is None and len(sent) == len(received[seat]), "Extra socket traffic")
    return axes


def bank_marker(v, frames, water, deaths):
    """Only #54 on P2's post-placement walk. Check the logged support too."""
    require(len(v) == 12 and v[0] == BANK and v[2:6] == ["54", "2", "3", "0"]
            and len(deaths) == 1 and deaths[0][1] == 2, "Unexpected MARKER_SAVE")
    t, back = int(v[1]), deaths[0][0]+601
    require(back+74 <= t <= back+110 and t in frames and frames[t]["LIFE"] == ["0", "0"]
            and frames[t]["KEYS"][1] == "8", "MARKER_SAVE outside return walk")
    anchor, prior = tuple(map(float, v[6:9])), tuple(map(float, v[9:]))
    markers = [x.split(",")[6:9] for x in frames[t]["WORLD"][4:]
               if x.startswith("54,GenCheckpoint,CHR_CheckP,")]
    pos = xyz(frames[t], 2)
    require(len(markers) == 1 and math.dist(anchor, tuple(map(float, markers[0]))) < .001
            and math.dist(anchor, pos) <= 1.5 and 1 <= math.dist(pos[:2], prior[:2]) <= 2
            and abs(pos[2]-prior[2]) < .15 and water[t, 2][3]
            and any(water[u, 2][3] and math.dist(prior, xyz(frames[u], 2)) < .001
                    for u in range(max(back+1, t-89), t-2)), "Unmatched MARKER_SAVE support")


def mechanics(trace, level, frames, axes):
    water, life, deaths = {}, {}, []
    marker = None
    for tag, *v in rows(trace.with_suffix(".life.log")):
        if tag == "WATER1":
            t, seat, *bits = map(int, v)
            require((t, seat) not in water and len(bits) == 7 and set(bits) <= {0, 1}
                    and (bits[6] or not (bits[2] or bits[4])), "Invalid WATER1")
            water[t, seat] = bits
        elif tag == "LIFE":
            t, *data = map(int, v)
            require(t not in life and len(data) == 5 and data[:2] == list(map(int, frames[t]["LIFE"]))
                    and data[4] in ((1,) if data[0] else (0, 2)), "Wrong LIFE")
            life[t] = data
        elif tag == "DEATH":
            deaths.append(tuple(map(int, v)))
        elif tag == "MARKER_SAVE":
            require(level == BANK and marker is None, "Foreign or repeated MARKER_SAVE")
            marker = v
        else:
            require(tag in ("PAUSE", "SWIM") or level == BANK and tag in
                    ("DEATH_VIEW", "RECOVER", "OLD_HIT", "OLD_CONTACT"),
                    f"Unexpected life event: {tag}")
    require(all(t in life for t in range(60, len(frames)+1, 60)), "Missing life heartbeat")
    live = {t for t in frames if t == 1 or frames[t-1]["LIFE"][0] == "0"}
    require(set(water) == ({(t, 1) for t in frames} |
            {(t, 2) for t in live if frames[t]["LIFE"][0] == "0"}), "Incomplete/dead WATER1")
    if marker is not None:
        bank_marker(marker, frames, water, deaths)
    # On a cold two-seat start the fixed actor is opened with localLease=1.
    # It need not dispatch a single axis on the dry-control arm.
    leases, steps, moving = {1: 1}, set(), set()
    for r in rows(trace.with_suffix(".movement.log")):
        t, seat, lease = map(int, r[1:4])
        require(len(r) == 14 and r[0] == "MOVE1" and r[4] == level and seat == 2
                and t in live and t not in steps and 0 < lease < 2**64 and leases.setdefault(2, lease) == lease
                and r[5] == r[7] == frames[t]["KEYS"][1], f"Wrong guest step {t}")
        steps.add(t)
        if t > (105 if level == BANK else 475):
            prev = water.get((t-1, 2))
            require(math.dist(tuple(map(float, r[11:])), xyz(frames[t-1], 2)) < .001
                    and (not prev or int(r[9]) & 3 == prev[3] | (prev[1] << 1)), f"Guest discontinuity {t}")
    require(steps == live, "Missing guest movement")
    for r in rows(trace.with_suffix(".heading.log")):
        t, s, lease = map(int, r[1:4])
        require(len(r) == 11 and r[0] == "HEADING1" and r[4] == level and s in (1, 2)
                and t in frames and 0 < lease < 2**64 and leases.setdefault(s, lease) == lease
                and r[5] == frames[t]["KEYS"][s-1] and r[6:8] == frames[t]["SAMPLES"][2*s-2:2*s],
                "Wrong axis lease or sample")
        if int(r[5]) & 15:
            angle = (int(r[8])-1)*math.tau/65536
            require(axes[t, s] == int(r[8]) > 0
                    and math.dist(tuple(map(float, r[9:])), (math.cos(angle), math.sin(angle))) < .001,
                    f"Wrong P{s} camera axis {t}")
            moving.add((s, t))
    require(sum(s == 2 for s, _ in moving) >= 300 and len(set(leases.values())) == len(leases)
            and (level == BANK or sum(s == 1 for s, _ in moving) >= 25), "Missing independent steering")
    if level == BANK:
        for start, end, key, minimum in ((105, 333, 1, 60), (475, 615, 513, 90),
                                         (615, 925, 17, 45), (925, 1200, 513, 65)):
            require(sum((2, t) in moving and int(frames[t]["KEYS"][1]) == key
                        for t in range(start, end)) >= minimum, f"Missing P2 steering at {start}")
    return leases, water, deaths, life


def f32(n):
    return struct.unpack("<f", struct.pack("<f", n))[0]


@dataclass(frozen=True)
class Air:
    t: int
    seat: int
    hero: int
    source: int
    serial: int
    op: str
    a: float
    b: float
    c: float


ICON = {"F106": (1, 127), "P382_SURFACE": (1, 197), "F102_LOW": (5, 5),
        "P234": (1, 135), "P232": (1, 141)}
MARKS = {"P79_M7": (32, 36), "P92_M58": (27,)}
# Level controllers overwrite Fix icon d14 (float literals at 9f09b / cd4cb).
# These direct 60 Hz regression visits use F62 = 16 whole milliseconds.
DRAIN = {BANK: .015, CHASE: .0095}


def handoff(folder, level, frames, water, release):
    """Whale_10's stranded floor clone is replaced, not teleported."""
    at = None
    if level == CHASE:
        at = release+1
        require(math.dist(xyz(frames[release], 1), xyz(frames[release], 2)) > 8
                and math.dist(xyz(frames[at], 1), xyz(frames[at], 2)) < .1
                and water[release, 2][3] and swimming(water, at, 2)
                and int(frames[at]["KEYS"][9]) >> 16 == 50, "Unproven swim rebuild")
    initial = []
    for r in rows(folder/"incoming.log"):
        require(len(r) == 11 and r[:2] == ["INCOMING", level], "Foreign collider history")
        if r[6:8] == ["rayman", "YLT_RaymanModel"] and r[3] == r[8]:
            t, seat = map(int, r[2:4])
            require(seat in (1, 2) and t in frames and
                    int(r[5]) == hero_uid(t, seat, at), "Wrong native hero reset")
            if t == 1 and r[4] == "255" and r[9:] == ["1", "1"]:
                initial.append(seat)
    require(sorted(initial) == [1, 2], "Missing or duplicate cold-start identities")
    return at


def hero_uid(t, seat, handback):
    # The two claimed-from-start probes have no free pool slot before
    # P2 #65537. At the 10 handoff ARG_Rayseau has released rank 1.
    return 1 if seat == 1 else 65538 if handback and t >= handback else 65537


def ledger(lines, level, leases, frames, handback=None):
    """Replay each native float operation, carrying the balance across death."""
    points = {}
    events, seen, grants = [], set(), set()
    drains, colliders, lethal, marked = {}, {}, {}, {}
    for r in lines:
        require(len(r) == 16 and r[:2] == ["AIR1", level] and all(x.isdecimal() for x in r[2:12]),
                "Malformed or foreign AIR1")
        sim, t, s, owner, lease, hero, source, serial, rule, site = map(int, r[2:12])
        op = r[12]
        a, b, c = [f32(float(x)) for x in r[13:]]
        require(t == sim+1 and t in frames and (not events or events[-1].t <= t)
                and all(map(math.isfinite, (a, b, c))) and (t, s, op) not in seen,
                f"Bad AIR1 clock, number or duplicate {op} at {t}")
        seen.add((t, s, op))
        require(s in (1, 2) and s in leases and leases[s] == lease and 0 < lease < 2**64
                and owner == int(frames[t]["OWNERS"][s-1]) > 0 and serial < 2**64
                and hero == hero_uid(t, s, handback)
                and marked.get(s) != t and (s not in lethal or op in MARKS)
                and (t == 1 or not int(frames[t-1]["LIFE"][0]) & (1 << (s-1))),
                f"Wrong or dead AIR1 identity {t}")
        points.setdefault(hero, 300)
        if op in ICON:
            require((rule, site) == ICON[op] and (source, serial) == (5, 0), "Wrong icon operation")
        elif op == "P382_LUM":
            # The opening Alw_Lums_Model at the dry bank may touch P1.
            # Only a capped, independently tracked startup operation is benign.
            startup = (level == BANK and (rule, site) == (1, 131) and s == 1
                       and t < 150 and a == c == 300 and source == 65538)
            require((startup or level == CHASE and (rule, site) == (2, 6) and s == 2)
                    and 65537 <= source <= 66560 and source != hero and serial
                    and serial not in grants and b == 50, "Wrong or repeated bubble")
            grants.add(serial)
        else:
            require(level == BANK and rule == 1 and (source, serial) == (hero, 0) and s == 2 and
                    (op == "P5_TYPE55" and site == 75 or site in MARKS.get(op, ())), "Wrong Ray operation")
        if op in ("F106", "P382_SURFACE", "P382_LUM"):
            require(a == points[hero] and c == min(300, max(0, f32(a+b))), f"Air discontinuity P{s} at {t}")
            if op != "P382_LUM":
                rate = f32(-DRAIN[level]) if op == "F106" else .5
                require(b == f32(rate*16), f"Wrong {level} {op} rate or F62 for P{s} at {t}")
                require((t, s, "branch") not in seen, f"Duplicate icon branch P{s} at {t}")
                seen.add((t, s, "branch"))
            if op == "F106":
                drains[t, s] = c
            elif c >= .1:
                colliders.pop(s, None)
            points[hero] = c
        elif op == "F102_LOW":
            require(a == c == points[hero] < 50 and b == 0, "Invalid low warning")
        elif op in ("P234", "P232"):
            prior = "F106" if op == "P234" else "P234"
            require(level == BANK and s == 2 and drains.get((t, s), 300) < f32(.1) and points[hero] < f32(.1)
                    and events and (events[-1].t, events[-1].seat, events[-1].op) == (t, s, prior)
                    and (a, b, c) == (255, 0, 3 if op == "P234" else 55),
                    f"Unbound {op} at {t}")
            if op == "P232":
                colliders[s] = t
        elif op == "P5_TYPE55":
            require(s in colliders and 0 <= t-colliders.pop(s) <= 8 and points[hero] < f32(.1)
                    and b == -3 and 0 < a <= 30 and a.is_integer() and c == max(0, a-3)
                    and int(frames[t-1]["WORLD"][s-1]) == a and int(frames[t]["WORLD"][s-1]) == c,
                    f"Unaccepted type-55 subtraction {t}")
            if c == 0:
                lethal[s] = t
        else:
            require(s in lethal and s not in marked and 0 <= t-lethal[s] <= 600
                    and a == b == c == 0 and frames[t]["LIFE"][0] == "2"
                    and frames[t]["WORLD"][s-1] == "0", "Unbound death mark")
            marked[s] = t
            del lethal[s]
        events.append(Air(t, s, hero, source, serial, op, a, b, c))
    require(events and not lethal and all((t, s, "P232") in seen for (t, s), value in drains.items()
                                          if value < f32(.1)),
            "Missing AIR1, zero mark or incomplete collider")
    return events


def publications(frames, events):
    """Cross-check P124 when present. Full or spectating seats are omitted."""
    if not any("AIRDATA" in f for f in frames.values()):
        return
    changes = {(e.t, e.seat): e.c for e in events
               if e.op in ("F106", "P382_SURFACE", "P382_LUM")}
    points = {1: 300, 2: 300}
    for t, f in frames.items():
        expected = ["0"]*16
        for seat in (1, 2):
            points[seat] = changes.get((t, seat), points[seat])
            if points[seat] < 300 and not int(f["LIFE"][0]) & (1 << (seat-1)):
                expected[4*seat-4:4*seat] = [str(seat), str(seat), str(int(points[seat])), "300"]
        require(f.get("AIRDATA") == (expected if "300" in expected else None),
                f"Wrong private AIRDATA at {t}")


def swimming(water, t, seat):
    return water.get((t, seat), [])[:2] == [1, 1]


def allocations(folder, level, frames):
    alloc, freed, active = {}, {}, {}
    last = 0
    for row in rows(folder/"shot.log"):
        require(len(row) == 12 and row[0] == "SHOT", "Malformed allocation")
        if row[1] == "Menu" and not alloc:
            continue
        t, event, rank, serial = int(row[2]), row[3], int(row[4]), int(row[5])
        require(row[1] == level and last <= t <= len(frames) and 0 <= rank < 1024 and 0 < serial < 2**64,
                "Wrong allocation visit, clock or slot")
        last = t
        if event == "ALLOC":
            require(serial not in alloc and rank not in active, "Allocation reuse before release")
            active[rank] = serial
            alloc[serial] = t, rank, row[6:]
        else:
            require(event in ("MARK", "RELEASE") and active.get(rank) == serial, "Stale allocator receipt")
            if event == "RELEASE":
                require(row[6:10] == alloc[serial][2][:4] and row[10:] == ["_", "_"],
                        "Changed allocation owner at release")
                freed[serial] = t
                del active[rank]
    return alloc, freed


def bubble(trace, frames, water, events):
    """The SHOT serial is the combat allocator tag; POOL has its own counter."""
    grants = [e for e in events if e.op == "P382_LUM"]
    alloc, freed = allocations(trace.parent, CHASE, frames)
    emitted = {int(r[1]) for r in rows(trace.with_suffix(".trace.ai"))
               if r[0] == CHASE and r[2:] == ["18", "1", "eFunc_GenerateObject", "-1"]}
    pool, contacts, witness, spawns, live = {}, {}, [], set(), {}
    frame = 0
    for tag, visit, *v in rows(trace.with_suffix(".pool.log")):
        if visit == "1":
            continue  # menu
        require(visit == "2" and tag in ("FRAME", "SPAWN", "PLACE", "RETIRE"), "Incomplete pool")
        if tag == "FRAME":
            require(int(v[0]) == frame+1 or not frame, "Pool gap")
            frame = int(v[0])
        elif tag == "SPAWN":
            require(len(v) == 4 and v[0] not in spawns and int(v[1]) not in live.values(),
                    "Repeated pool serial or active slot")
            spawns.add(v[0])
            live[v[0]] = int(v[1])
            if v[2:] == ["Lums", "MIC_LumsBulle"]:
                pool[v[0]] = [frame+1, int(v[1]), {}]
        else:
            require(v[0] in live, "Unbound pool event")
            if tag == "RETIRE":
                del live[v[0]]
            if v[0] not in pool:
                continue
            born, rank, positions = pool[v[0]]
            if tag == "PLACE":
                require(v[1] == "0" and len(v) == 5 and frame+1 not in positions, "Invalid bubble position")
                positions[frame+1] = tuple(map(float, v[2:]))
            elif tag == "RETIRE":
                key = born, rank, frame+1
                require(key not in contacts, "Duplicate retirement")
                contacts[key] = positions
                del pool[v[0]]
    require(frame == len(frames), "Short pool timeline")
    # Include live-at-EOF spawns in the miss diagnostic, never in grant proof.
    end = len(frames)+1
    for born, rank, positions in pool.values():
        contacts[born, rank, end] = positions
    bubbles = {(born, rank, freed.get(serial, end))
               for serial, (born, rank, data) in alloc.items()
               if data == ["0", "0", "0", "0", "Lums", "MIC_LumsBulle"]}
    require(contacts.keys() == bubbles, "SHOT/pool bubble lifetime mismatch")
    closest = None
    for (born, rank, stop), positions in contacts.items():
        require(born in emitted and born in positions and born < stop and
                all(math.isfinite(x) for pos in positions.values() for x in pos), "Unbound whale spawn")
        if grants:
            continue
        pos = positions[born]
        for t in range(born, stop):
            pos = positions.get(t, pos)
            sample = math.dist(xyz(frames[t], 2), pos), t, born
            if closest is None or sample < closest:
                closest = sample
    if not grants:
        require(closest, "No whale bubbles")
        distance, tick, born = closest
        raise ValueError(f"No native I2r2 bubble credit; closest P2 {distance:.2f} at {tick} "
                         f"to spawn {born} (need <8)")
    for e in grants:
        require(e.serial in alloc and e.serial in freed, "Missing bubble allocation or release")
        born, rank, data = alloc[e.serial]
        stop = freed[e.serial]
        require(data == ["0", "0", "0", "0", "Lums", "MIC_LumsBulle"]
                and born in emitted and e.source == 65537+rank and born < e.t <= stop <= e.t+3,
                "No matching whale allocation/retirement")
        positions = contacts.get((born, rank, stop), {})
        pos = next((positions[t] for t in reversed(positions) if t < e.t), None)
        require(born in positions and pos and all(swimming(water, e.t-1, s) for s in (1, 2))
                and min(math.dist(xyz(frames[t], 2), pos) for t in (e.t-1, e.t)) < 8
                and min(math.dist(xyz(frames[t], 1), pos) for t in (e.t-1, e.t)) > 8, "No isolated P2 contact")
        if e.c-e.a >= 49.999:
            witness.append((e.t, e.source, e.serial, e.a, e.c))
    require(witness, "No unclipped P2 +50")
    return witness


def chase(trace, frames, water, events, deaths):
    require(not deaths and all(f["LIFE"] == ["0", "0"] and min(map(int, f["WORLD"][:2])) > 0
                               for f in frames.values()), "Chase casualty")
    require(math.dist(xyz(frames[475], 1), xyz(frames[475], 2)) < 1 and
            math.dist(xyz(frames[475], 2), xyz(frames[950], 2)) > 25, "No release or pursuit")
    drains = {(e.t, e.seat): e for e in events if e.op == "F106" and e.c < e.a}
    both = {t for t in frames if t >= 475 and all((t, s) in drains and swimming(water, t, s)
                                                  for s in (1, 2))}
    require(len(both) >= 300, "Insufficient simultaneous native depletion")
    grants = bubble(trace, frames, water, events)
    for t, *_ in grants:
        require(all(u in both for u in range(t-4, t+5)) and
                not any(e.op == "P382_SURFACE" and abs(e.t-t) <= 4 for e in events) and
                abs(drains[t+4, 1].c-drains[t+4, 2].c) > 1, "No separate balances across grant")
    return dict(shared_debits=len(both), p2_bubbles=grants)


def death_call(lines, hits, dead, marks):
    """Pool mode watches the guest's own I15 and delayed death procedure."""
    calls, reads = [], set()
    for level, stamp, uid, rule, name, value in lines:
        require(level == BANK, "Wrong AI visit")
        if int(uid) != hits[0].hero:
            continue
        t = int(stamp)
        if (rule, value, name) == ("1", "-1", "eFunc_GetHitPoints"):
            reads.add(t)
        if name == "eProc_SubHitPoints" or name.startswith("eProc_PlayerIsDead"):
            require(rule == "1" and value == "-1"
                    and (not hits[-1].c or name == "eProc_SubHitPoints" or t in reads),
                    "Wrong script provenance or missing HP read")
            calls.append((t, name))
    require(calls and calls[:-1] == [(e.t, "eProc_SubHitPoints") for e in hits]
            and calls[-1][0] == dead and calls[-1][1] in ("eProc_PlayerIsDead", "eProc_PlayerIsDeadWithPlacement"),
            "Missing guest subtraction/death script")
    op = calls[-1][1]
    if hits[-1].c:
        # Native type 55 can enter I22/M7 at positive HP. P118's zero55
        # latch deliberately cannot emit a mark for this branch.
        require(not marks, "Spurious zero mark")
    else:
        expected = "P79_M7" if op == "eProc_PlayerIsDead" else "P92_M58"
        require([(m.t, m.op) for m in marks] == [(dead, expected)], "Missing zero-HP AIR1 mark")
    return op


def drowning(trace, frames, events, deaths, life, lease):
    folder = trace.parent
    hits = [e for e in events if e.op == "P5_TYPE55"]
    require([(e.a, e.c) for e in hits] in ([(12, 9)], [(12, 9), (9, 6), (6, 3), (3, 0)]),
            "Incomplete drowning damage")
    (notice, bit), = deaths
    dead, back = notice+1, notice+601
    require(bit == 2 and back+130 <= len(frames) and life[dead] == [2, 10, 1, 1, 1]
            and life[back] == [0, 0, 1, 1, 2], "Missing death or survivor commit")
    before_zero = int(hits[-1].c)
    if before_zero:
        require(90 <= dead-hits[-1].t <= 120 and
                sum(int(frames[t]["KEYS"][9]) >> 16 == 143 for t in range(hits[-1].t, dead)) >= 90,
                "Missing delayed drowning action")
    call = death_call(rows(trace.with_suffix(".trace.ai")), hits, dead, [e for e in events if e.op in MARKS])
    # RECOVER compares the saved and current terminal poses, not the earlier
    # drowning animation. I22 can already have switched to clip 105 at death.
    recovery, views = [], []
    for tag, *v in rows(trace.with_suffix(".life.log")):
        if tag == "RECOVER":
            recovery.append(v)
        elif tag in ("OLD_HIT", "OLD_CONTACT"):
            require(len(v) == 2 and int(v[0]) == back, "Contact reset outside placement")
        elif tag == "DEATH_VIEW":
            t, seat, behavior, index = map(int, v)
            require(seat == 2 and hits[-1].t < t <= dead and
                    index in {22: (0, 5, 103, 127), 44: (7, 66), 45: (0, 21)}.get(behavior, ()),
                    "Unbound terminal behavior")
            views.append((t, behavior, index))
    if before_zero:
        require(views == [(t, 22, index) for t in range(hits[-1].t+1, dead+1)
                          for index in ((0, 5) if t == dead else (0, 5, 127))],
                "Missing delayed I22 sequence")
    behavior = "45" if any(e.op == "P92_M58" for e in events) else "22"
    require(len(recovery) == (2 if back % 60 == 0 else 1)
            and all(r[:3] == [str(back), "2", behavior] and len(r) == 5
                    and r[3] == r[4] == recovery[0][3] and int(r[3]) > 0
                     and (not before_zero or r[3] in ("106", "144")) for r in recovery),
            "Missing or inconsistent native recovery")
    require(list(rows(folder/"hurt.log")) == [
        ["HURT", BANK, str(e.t), "2", str(int(e.a)), str(int(e.c)), str(e.hero), "rayman", "YLT_RaymanModel"]
        for e in hits], "Unmatched native hurt")
    expected = Counter(e.t for e in events if e.op in ("P234", "P232"))
    incoming = Counter()
    for r in rows(folder/"incoming.log"):
        if r[5] == "5":
            require(r[:2] == ["INCOMING", BANK] and r[3:5] == ["2", "255"]
                    and r[6:8] == ["icones", "ARG_IconeGestio"] and r[8:] == ["0", "0", "1"],
                    "Wrong icon collider recipient")
            incoming[int(r[2])] += 1
    require(incoming == expected, "Missing native collider deliveries")
    proof = [r for r in rows(folder/"survey.log") if r[0] == "OHP1" and r[1] != "EXIT"]
    first, second = ("DEATH_POSITIVE", "PLACEMENT") if before_zero else ("DEATH_ZERO", "RESTART")
    restored = before_zero or 12
    require(proof == [["OHP1", phase, BANK, str(t), "2", "2", str(lease), str(h), "30", "110", "12"]
                      for phase, t, h in ((first, dead, before_zero), (second, back, restored))],
            "Wrong pre-zero or restart row")
    hp = 12
    changes = {e.t: int(e.c) for e in hits}
    changes[dead], changes[back] = 0, restored
    for t, f in frames.items():
        hp = changes.get(t, hp)
        clock = ["2", str((back-t+59)//60)] if dead <= t < back else ["0", "0"]
        require(f["WORLD"][:2] == ["12", str(hp)] and f["LIFE"] == clock, f"Wrong HP/LIFE at {t}")
    require(all(math.dist(xyz(frames[t], 1), xyz(frames[t], 2)) < .5 for t in range(back, back+31))
            and sum(frames[t]["KEYS"][1] == "8" for t in range(back+74, back+110)) >= 20
            and math.dist(xyz(frames[back], 2), xyz(frames[back+130], 2)) > .5, "No controllable return")
    return dict(hits=[e.t for e in hits], death_call=call, death=dead, pre_zero_hp=before_zero,
                returned=back, returned_hp=restored)


def bank_permissions(lines, release, back):
    # OTI_PlayerDead resets designer variables; the first resumed guest
    # step shares the bank permission again, before the next water sample.
    require(list(lines) == [["BANK1", str(t), "2", "85", "1"] for t in (release+1, back+1)],
            "Missing or unexpected bank permission")


def bank(trace, frames, water, events, deaths, life, lease):
    wet = next(t for t in frames if water.get((t, 2), [0]*3)[2])
    entry = next(t for t in frames if swimming(water, t, 2))
    require(300 < wet <= entry < 475 and entry-wet <= 90,
            "No native bank entry")
    ordinary = [e for e in events if e.op == "P382_LUM"]
    if ordinary:
        e, = ordinary
        alloc, freed = allocations(trace.parent, BANK, frames)
        born, rank, data = alloc[e.serial]
        require(e.seat == 1 and e.source == 65537+rank and born <= e.t <= freed[e.serial]
                and data[-2:] == ["Lums", "Alw_Lums_Model"], "Wrong bank pickup")
    require(all(f["KEYS"][0] == "0" and not any(water[t, 1][:3]) and
                math.dist(xyz(f, 1), xyz(frames[105], 1)) < .1 for t, f in frames.items() if t >= 105)
            and all(e.op in ("P382_SURFACE", "P382_LUM") and e.a == e.c == 300 for e in events if e.seat == 1),
            "Dry P1 moved or air affected")
    for start, end, key in ((333, 348, 17), (475, 615, 513), (925, 1025, 513)):
        require(sum(frames[t]["KEYS"][1] == str(key) for t in range(start, end+7)) >= .8*(end-start),
                f"Missing applied P2 controls at {start}")
    drains = [e for e in events if e.op == "F106"]
    deep = [e.t for e in drains if swimming(water, e.t, 2) and xyz(frames[e.t], 2)[2] < -32]
    require(sum(t < 615 for t in deep) >= 30 and sum(t > 925 for t in deep) >= 1000,
            "Missing deep dives")
    fills = [e for e in events if e.op == "P382_SURFACE" and e.seat == 2 and e.c > e.a]
    rise = [e for e in fills if 615 < e.t < 925]
    require(rise and rise[0].a < 280 and rise[-1].c == 300 and xyz(frames[rise[0].t], 2)[2] > -26
            and swimming(water, rise[0].t, 2) and all(swimming(water, e.t, 2) for e in rise)
            and sum(frames[t]["KEYS"][1] == "17" for t in range(615, rise[0].t+1)) >= 50,
            "No native recovery after controlled ascent")
    result = drowning(trace, frames, events, deaths, life, lease)
    hit, back = result["hits"][0], result["returned"]
    release, = [int(r[1]) for r in rows(trace) if r[0] == "ENTRY" and r[2] == "END"]
    bank_permissions(rows(trace.parent/"bank.log"), release, back)
    second = [e for e in drains if 925 < e.t <= hit]
    require(second and second[0].a == 300 and second[-1].c < f32(.1)
            and hit-second[-1].t <= 8 and swimming(water, second[-1].t-1, 2)
            and all(b.t == a.t+1 for a, b in zip(second, second[1:]))
            and any(e.op == "F102_LOW" and second[0].t < e.t < hit and 0 < e.a < 50 for e in events)
            and not any(925 <= e.t <= back for e in fills), "Missing continuous depletion/warning")
    restored = [e for e in fills if e.t > back]
    require(restored and restored[0].a < f32(.1) and restored[-1].c == 300
            and all(not any(water[t, 2][:3]) for t in range(back+1, back+131))
            and not any(e.t >= back for e in drains), "No native refill from exhausted balance after return")
    return dict(result, wet=wet, entry=entry, surface=rise[0].t, full=rise[-1].t,
                again=second[0].t, depletion=next(e.t for e in second if e.c < f32(.1)),
                restored=restored[-1].t, surface_from=rise[0].a)


def audit(folder, level):
    trace, frames, release = timeline(folder, level)
    axes = sockets(folder, level, frames)
    leases, water, deaths, life = mechanics(trace, level, frames, axes)
    at = handoff(folder, level, frames, water, release)
    events = ledger(rows(folder/"air.log"), level, leases, frames, at)
    publications(frames, events)
    if level == BANK:
        return bank(trace, frames, water, events, deaths, life, leases[2])
    return chase(trace, frames, water, events, deaths)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", "--capture", type=Path)
    parser.add_argument("--level", choices=END)
    opt = parser.parse_args()
    levels = [opt.level] if opt.level else list(END)
    base = opt.audit or record(levels)
    report, builds = {}, set()
    for level in levels:
        try:
            digest = (base/level/"host.sha256").read_text().strip()
            require(len(digest) == 64 and len(bytes.fromhex(digest)) == 32, "Invalid host digest")
            builds.add(digest)
            report[level] = audit(base/level, level)
        except (OSError, ValueError, KeyError, IndexError, StopIteration, OverflowError) as exc:
            report[level] = {"error": repr(exc)}
    print(json.dumps(report, indent=2))
    if len(builds) != 1 or any("error" in arm for arm in report.values()):
        raise SystemExit("Incomplete whale air evidence or different host builds")


if __name__ == "__main__":
    main()
