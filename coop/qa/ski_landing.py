"""Direct PC Ski_60: four claimed sockets, a clean I14 finish and free play.

python -B -m qa.ski_landing --layout
python -B -m qa.ski_landing --capture PATH [--ski-journal]
python -B -m qa.ski_landing --record [--pilot 2] [--lead 12] [--ticks 4200] [--ski-journal]

Only --record starts a game. P2 requires a real reserved P1 disconnect/resume.
No save, forced scene, AI input, world edit or scripted exit is used.
"""
import argparse
import asyncio
from collections import defaultdict, deque
import hashlib
import json
import math
import os
from pathlib import Path
import re
import struct
import tempfile
from unittest.mock import patch

from net.server import life_for_slot
from qa import shell_resume, ski_journal, ski_loss_profiles, ski_profiles as ski, ski_ride as ride
from qa.astro_route import INPUT_LIFETIME, story_poll
from qa.grapple_script import ROOT, require
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows
from qa.ski_ride import HEADING, IDLE, JUMP, LEFT, MAP, RIGHT, active, entity, xyz


PROFILE = ride.PROFILES[MAP]
ZERO = ["0"]*19
TARGET = (-2271.89, -5054.15, -3500.67)
MOVIE_START = (-2272.52661, -5049.94727, -3496.75269)
MOVIE = {46: (27, 34), 47: (28, 35), 48: (27, 36)}
WATER = -3505.55
DRY = (0, 0, 0, 1, 1, 1, 1)  # WATER1: no swim/water, both ground bits, R4, report
DROP, BACK = shell_resume.DROP, shell_resume.BACK
WALK = (1, 2, LEFT, RIGHT)
# At heading 16385 the camera looks along +Y; UP travels south.
AXES = ((0, -1), (0, 1), (1, 0), (-1, 0))
TICKS = 4200
REVISION = "landing-3"
REVISIONS = ("landing-1", "landing-2", REVISION)
DEFAULT_LEAD = 12
POST = (-2701.7, -4950.6)  # 0x4ad7c: centre of the waterline section, not bomb #40
NEXT_POST = (-2642.3, -4922.0)
SECOND_BOMB = (0xa5b1, 15, 20, "MIC_BombeKiTombe", ["Bombe", "MIC_BombeQuiTom"])
HAZARDS = {
    # ID: standard object, family/model indices, personal name, WORLD labels
    22: (0x43d5, 15, 20, "DOT_Bomb1", ["Bombe", "MIC_BombeQuiTom"]),
    42: (0xaf8d, 24, 30, "MIC_PiranhaFou", ["piranha", "MIC_PiranhaHain"]),
    51: (0xe9a9, 30, 38, "MIC_Sbire_Barque", ["pirate_sbire", "ARG_SimpleSbire"]),
    54: (0x11b7d, 15, 20, "MIC_Bombe", ["Bombe", "MIC_BombeQuiTom"]),
    52: (0x113a5, 24, 30, "MIC_PiranhaTare", ["piranha", "MIC_PiranhaHain"]),
}


def fish_course(data, skier):
    """Bind the returning attack to the PC center-distance test and hop graphs."""
    w, ptr = skier.word, skier.ptr

    def center(std):
        return struct.unpack_from("<3f", data, ptr(ptr(std+12)+52))

    require(math.dist(center(PROFILE.skier[0]), (-.13, 0, 1)) < .001, "Wrong skier center")
    for uid, graph, count in ((42, 0xd8c77, 8), (52, 0xd8f6f, 10)):
        std, family, model, name, _ = HAZARDS[uid]
        fish = ski.Script(data, (std, uid, family, model, name), 4, 41, 9)
        fish.field(1, 4, 17)
        fish.field(3, 8, 7)
        require(center(std) == (0, 0, 0) and all(
            ptr(ptr(fish.mem+slot)+4) == graph and w(ptr(fish.mem+slot)+8) == 0x40200000
            for slot in (4, 8)), f"Wrong piranha #{uid} network or radius")
        # I3/r2: DistanceToPersoCenter(MainActor) < DSG3 -> collider 10.
        ski.check(data, fish.rule(3, 2)+8, (2, 1, 6), (3, 3, 10), (4, 0, 12),
                  (3, 11, 3), (1, 0, 8), (2, 2, 24), (3, 0, 12), (3, 4, 232), (4, 12, 10))
        at = ptr(graph)
        require(w(graph+8) == count, "Wrong piranha path length")
        for i in range(count):
            arc = ptr(at+32)
            dest = ptr(at) if i+1 < count else ptr(graph)
            reset = i == count-1 or (uid == 52 and i % 2 == 1)
            require(ptr(at+8) == graph and w(at+40) == 1 and ptr(arc+12) == dest
                    and w(arc+16) == (0x800 if reset else 0), f"Wrong piranha #{uid} arc {i+1}")
            at = dest
    hit = skier.macro(1, (skier.rule(4, 2), 1), (skier.rule(2, 3), 1), (skier.rule(3, 3), 1))
    ski.check(data, hit+8, (2, 1, 66))
    ski.check(data, hit+9*8, (3, 4, 69), (4, 28, skier.target(11)))


def movie_script(data):
    """The end movie has its own Rayman. Bind both the proxy and its copy target."""
    controller = ski.Script(data, (0xce21, 46, 27, 34, "MOM_thx_Ski_Fin"), 9, 4147, 120)
    proxy = ski.Script(data, (0xd0d1, 47, 28, 35, "MOM_ray_ski60"), 2, 36, 5)
    ski.Script(data, (0xdea1, 48, 27, 36, "MOM_THX_BlaBla"), 3, 1026, 15)
    controller.field(1, 88, 8)
    controller.field(4, 100, 9)
    controller.field(5, 104, 9)
    for slot in (4, 8):
        buf = controller.ptr(controller.mem+slot)
        require(controller.ptr(buf+88) == 0xd7d47
                and math.dist(struct.unpack_from("<3f", data, 0xd7d47), MOVIE_START) < .001
                and controller.word(buf+100) == controller.word(0xd0d1+12)
                and controller.word(buf+104) == controller.word(0xdea1+12), "Wrong ski movie binding")
    ski.check(data, controller.rule(3)+167*8, (6, 4, 200), (7, 11, 4), (7, 3, 18), (8, 11, 1))
    ski.check(data, controller.rule(3)+283*8, (6, 4, 69), (7, 28, controller.target(4)))
    # I2/r1: message 98 copies to fixed Rayman. Every nonzero message
    # also copies to MainActor, including the initial drop and dialogue.
    ski.check(data, proxy.rule(2)+76*8, (10, 12, 98), (8, 0, 8), (9, 4, 200),
              (10, 23, ski.HERO), (10, 3, 0))
    ski.check(data, proxy.rule(2)+96*8, (2, 4, 200), (3, 0, 12), (3, 3, 0))


def course(data):
    """Follow the actual ordered network and its outgoing links, not nearby floats."""
    s = ski.Script(data, PROFILE.skier, 14, 59, 15)
    n = ski.Script(data, PROFILE.serpent, 6, 83, 17)
    w, ptr = n.word, n.ptr
    s.field(5, 20, 8)
    s.field(12, 44, 11)
    n.field(1, 0, 17)
    n.field(8, 24, 16)
    for uid, (std, family, model, name, _) in {**HAZARDS, 40: SECOND_BOMB}.items():
        require(struct.unpack_from("<3I", data, std) == (family, model, uid-1)
                and data.startswith(name.encode()+b"\0", std+80)
                and ptr(ptr(ptr(std+12)+4)+4) == std, f"Wrong hazard #{uid}")
    fish_course(data, s)
    movie_script(data)
    # I10/r2 -> M2: a wall carrying mask 0x800 sends the skier to I11.
    wall = s.macro(2, (s.rule(10, 2)+32, 2))
    ski.check(data, wall+8, (2, 1, 28))
    ski.check(data, wall+22*8, (4, 1, 65), (5, 3, 196), (5, 17, 0x800), (2, 0, 8),
              (3, 4, 88), (4, 12, 1), (3, 4, 69), (4, 28, s.target(11)))
    for mesh, center in ((0x4ad7c, POST), (0x4b13c, NEXT_POST)):
        face = ptr(ptr(mesh+20))
        vertices = [struct.unpack_from("<3f", data, ptr(mesh)+12*i) for i in range(8)]
        triangles = w(face+4) & 0xffff
        require(w(mesh+44) == 0x10008 and w(ptr(ptr(face)+12)) == 0x08000001
                and triangles in (8, 10) and struct.unpack_from(
                    "<6H", data, ptr(face+8)+6*(triangles-2)) == (0, 2, 4, 7, 4, 2)
                and all(a[2] > WATER+5 and b[2] < WATER-5
                        for a, b in zip(vertices[:4], vertices[4:]))
                and math.dist(tuple(sum(axis)/8 for axis in zip(*vertices))[:2], center) < .2,
                f"Wrong tow post {mesh:#x}")
    for slot in (4, 8):
        require(ptr(ptr(n.mem+slot)) == 0xd8317 and ptr(ptr(s.mem+slot)+20) == 0xd7eaf,
                "Wrong tow graph or landing WP")
    require(math.dist(struct.unpack_from("<3f", data, 0xd7eaf), TARGET) < .01
            and w(0xd8317+8) == 28 and data.startswith(b"MIC_RezoSerpent\0", 0xd8317+24),
            "Wrong PC landing or tow network")
    at = ptr(0xd8317)
    path = []
    for i in range(28):
        require(ptr(at+8) == 0xd8317, "Foreign graph node")
        path.append(struct.unpack_from("<3f", data, ptr(at+12)))
        if i == 27:
            require(not w(at) and not w(at+40) and ptr(0xd8317+4) == at, "Wrong graph end")
            break
        arc, dest = ptr(at+32), ptr(at)
        caps = (0x40000000 if i >= 24 else 0) | (16 if i == 26 else 0)
        require(w(at+40) == 1 and ptr(arc+8) == at+32 and ptr(arc+12) == dest
                and w(arc+16) == w(arc+20) == caps and ptr(dest+4) == at,
                f"Wrong tow arc {i+1}")
        at = dest
    # #37 I4/r2: WP distance <4 -> M5 reads current link; bit 4 clears
    # the timeout Boolean and calls I13 on DSG3 (checked in loss_profile).
    ski.check(data, n.rule(4, 2)+32, (2, 1, 6), (3, 3, 17), (4, 11, 9), (3, 13, 0x40800000))
    ski.check(data, n.macro(5, (n.rule(4, 2)+72, 2))+32,
              (1, 2, 11), (2, 11, 8), (2, 3, 133), (3, 3, 126))
    ski.check(data, s.macro(12)+96, (2, 4, 263), (3, 13, 0x42700000),
              (2, 4, 179), (3, 13, 0x41a00000))
    ski.check(data, s.macro(12)+160, (2, 4, 69), (3, 28, s.target(2)))
    ski.check(data, s.rule(13)+32, (1, 2, 11), (2, 11, 12), (2, 3, 18), (3, 11, 5))
    ski.check(data, s.rule(13)+112, (1, 4, 263), (2, 13, 0x42700000), (1, 4, 182),
              (2, 3, 238), (3, 9, 0), (3, 11, 12), (3, 13, 0x40000000))
    # The wait is BEFORE removing the skier, not before copying Rayman.
    ski.check(data, s.rule(14)+512, (2, 5, 0), (3, 12, 1), (2, 4, 200))
    ski.check(data, s.rule(14)+592, (2, 4, 174), (3, 12, 17), (3, 12, 1))
    return path


def layout():
    ride.layout(PROFILE)
    base = ski.levels()
    hero = ski.Script(ski.read_level(base, "Fix.sna"), (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    ski.check(hero.data, hero.rule(10)+120*8, (1, 0, 0), (2, 1, 4), (3, 11, 8),
              (3, 12, 2), (1, 0, 8))
    ski.check(hero.data, hero.rule(10)+134*8, (2, 4, 71), (3, 28, hero.target(3)),
              (3, 28, hero.word(hero.ptr(hero.model+4))+24))
    data = ski.image(base, PROFILE)
    ski_loss_profiles.loss_profile(data, PROFILE)
    return course(data)


class Pilot:
    """Feedback uses only subscribed, completed frames, replayable per socket."""
    def __init__(self, seat=1, lead=10, *, revision=REVISION):
        require(revision in REVISIONS, "Unknown landing revision")
        self.revision = revision
        self.seat, self.lead = seat, lead
        self.jumps = {}
        self.return_jump = None
        self.walk = None

    def command(self, t, f):
        v = f.get("VEHICLE")
        if f["SCENE"] != ["0"] or f["EGATE"] != ["0"] or f["LIFE"][0] != "0":
            return IDLE, 0
        p = pose(f)
        x, y, z = p[0]
        if v == ZERO:
            # Staged clones are still at the original bank until release.
            if (math.dist(p[0], TARGET) < 14 and all(math.dist(a, p[0]) < 2 for a in p[1:])
                    and self.walk is None):
                self.walk = (t+32)//3*3
            if self.walk and self.walk <= t < self.walk+12:
                return WALK, HEADING
            return IDLE, 0
        if (not v or v[:5] != ["36", "20", "26", "2", str(self.seat)]
                or not int(v[5]) or int(v[6]) != 15 ^ (1 << (self.seat-1))
                or not active(entity(f, 37), ride.SERPENT)):
            return IDLE, 0
        # M12 gives +20 with gravity 60 (~20 steps to apex). Releasing
        # early in I2 invokes M13 and cuts speed. Use the actual skier, not
        # the serpent 15 units ahead. Leave the final scripted jump alone.
        latest = max(self.return_jump or 0, max(self.jumps.values(), default=0))
        if t % 3 == 0 and abs(z-WATER) < .2 and t-latest > 72:
            for uid, (_, _, _, _, labels) in HAZARDS.items():
                a = entity(f, uid)
                if not active(a, labels):
                    continue
                if self.revision == REVISION and uid == 42 and x > -2560:
                    # The sixth hop crosses from behind. Start before the
                    # fish descends to WP7, even if its X trails the skier.
                    ax, ay, _ = xyz(a)
                    if (self.return_jump is None and -2556 < x < -2533 and -2547 <= ax < -2531
                            and abs(ax-x) < 10 and abs(ay-y) < 15):
                        self.return_jump = t
                        break
                    continue
                if uid in self.jumps:
                    continue
                if self.revision == REVISION and uid == 51:
                    # Measure along the southbound channel, not across the
                    # offset to the boat. Keep steering before splashdown.
                    ax, ay, _ = xyz(a)
                    if 2 < y-ay <= 16 and abs(ax-x) < 20:
                        self.jumps[uid] = t
                        break
                    continue
                if self.revision == REVISION and uid == 52:
                    # #52 skips every other link. Use the tow's passage
                    # of the last close post for lead, not the fish's X.
                    if (-2376 <= x < -2360 and abs(xyz(a)[1]-y) < 22
                            and xyz(entity(f, 37))[0] >= -2358):
                        self.jumps[uid] = t
                        break
                    continue
                if uid in (22, 51, 54):
                    if uid != 51 and abs(xyz(a)[2]-WATER) > 1:
                        continue
                    distance = math.dist((x, y), xyz(a)[:2])
                else:
                    # The moving fish can cross the course while airborne.
                    # Cover a projected encounter on an eastbound straight.
                    a_x, a_y, _ = xyz(a)
                    if abs(a_y-y) > 7 or a_x < x:
                        continue
                    distance = a_x-x
                if 2 < distance <= self.lead:
                    self.jumps[uid] = t
                    break
        key = 0
        for uid, start in self.jumps.items():
            if 0 <= t-start < 27:
                key = JUMP
                if uid == 22 and t-start < 15:
                    # The old east line put the post BETWEEN #36 and #37.
                    # Take the whole cluster on the west side instead.
                    key |= RIGHT if self.revision == "landing-1" else LEFT
        if self.revision != "landing-1" and 22 in self.jumps:
            age = t-self.jumps[22]
            if 36 <= age < 42 and x < POST[0]-2 and y < POST[1]:
                key |= RIGHT  # unwind during I3; I10 stops reading the stick
            elif age >= 42 and y > POST[1]+3 and x < NEXT_POST[0]-3:
                # Once clear, follow the bend to the south of the next post.
                # Sighting is -J; measure clockwise from +Y, allowing for lag.
                yaw = math.atan2(-int(v[13]), -int(v[14]))
                target = math.atan2(NEXT_POST[0]-x, NEXT_POST[1]-8-y)
                if yaw < target-math.radians(6):
                    key |= RIGHT
        if self.revision == REVISION:
            if self.return_jump is not None and 0 <= t-self.return_jump < 27:
                key |= JUMP
            key |= self.channel(f, x, y, v)
        return tuple(key if i == self.seat else 0 for i in SEATS), 0

    @staticmethod
    def channel(f, x, y, v):
        """Signed -J sighting; the same completed socket frame drives both seats."""
        yaw = math.degrees(math.atan2(-int(v[13]), -int(v[14])))
        if -4940 < y < -4900:
            if -2560 <= x < -2528 and active(entity(f, 42), HAZARDS[42][-1]):
                # Pass south of the high crossing. Cut back north of the
                # (-2521,-4923) post before I10 stops reading the stick.
                if x < -2539:
                    return RIGHT
                if yaw > 53:
                    return LEFT
            if -2516 <= x < -2481:
                # WP16 -> 17: pass west of the post at (-2492,-4925).
                if yaw < math.degrees(math.atan2(-2481-x, -4946-y))-6:
                    return RIGHT
        if -2500 < x < -2460 and -5075 < y < -5040:
            # Stay east of the boat, then line up west of the WP21 post.
            if y > -5060 and yaw % 360 > math.degrees(math.atan2(-2475-x, -5068-y)) % 360 + 6:
                return LEFT
            if y < -5063 and yaw % 360 < math.degrees(math.atan2(-2485-x, -5110-y)) % 360 - 6:
                return RIGHT
        if -5185 < y < -5140 and -2430 <= x < -2386:
            # Run below the first hops of #52, then let the tow turn
            # north of the (-2357,-5174) post on the approach to WP25.
            if yaw < math.degrees(math.atan2(-2381-x, -5177-y))-6:
                return RIGHT
        return 0


async def stream(peer, path, pilot, work, reconnect, ticks, returning=False):
    """Keep resume tokens in memory. P2 also samples the atomic driver binding."""
    seat = peer.slot
    with path.open("xb") as out:
        out.write(f"ID {seat}\n".encode())
        peer.writer.write(ride.SUBSCRIBE)

        async def send(t=0, keys=IDLE, heading=0):
            peer.seq += 1
            suffix = f" {heading}" if heading else ""
            row = f"INPUTT {peer.seq} {keys[seat-1]} {t}{suffix}\n".encode()
            peer.writer.write(row)
            await peer.writer.drain()
            out.write(row)

        await send()
        if returning:
            peer.writer.write(b"BASELINE\n")
        timed = started = False
        frame = {}
        while True:
            try:
                raw = await peer._line() if started else await asyncio.wait_for(peer._line(), .05)
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            timed |= raw == b"TIMED 1\n"
            if not timed:
                continue
            kind, tick, *fields = raw.decode("ascii").split()
            if kind in ("LIFE", "SCENE", "EGATE", "VEHICLE", "STATE", "EXTRA", "WORLD"):
                frame[kind] = fields
            if kind != "WORLD":
                continue
            started = True
            t = int(tick)
            if seat == 2:
                owners = (work/"leases.txt").read_bytes().strip()
                binding = (work/"drivers.txt").read_bytes().strip()
                out.write(b"LEASE %d %s\nDRIVERS %d %s\n" % (t, owners, t, binding))
                if reconnect and t == BACK:
                    reconnect.set()
            if reconnect and seat == 1 and not returning and t == DROP:
                out.write(b"CLOSE\n")
                await peer.close()
                return
            command = pilot.command(t, frame)
            if t % 3 == 0 and t < ticks:
                await send(t, *command)
            frame = {}


async def run(work, folder, ticks, seat, lead):
    # The normal and reserved-resume harnesses both require four claims.
    async def normal(peer, logs, budget, profile, arm):
        await stream(peer, logs/f"p{peer.slot}.log", Pilot(seat, lead), work, None, ticks)

    async def alternate(peer, path, arm, root, reconnect, returning=False):
        await stream(peer, path, Pilot(seat, lead), root, reconnect, ticks, returning)

    if seat == 1:
        with patch.object(ride, "stream", normal):
            await ride.session(work, folder, ticks, PROFILE, "landing")
    else:
        with patch.multiple(shell_resume, stream=alternate, MAP=MAP, END=ticks):
            await shell_resume.session(work, folder, "resume")


def settings(ticks, pilot, lead):
    require(type(ticks) is int and 90 <= ticks <= 6000 and type(pilot) is int
            and pilot in (1, 2) and type(lead) is int and 7 <= lead <= 14,
            "Use 90..6000 ticks, pilot 1/2, lead 7..14")


def record(ticks=TICKS, pilot=1, lead=DEFAULT_LEAD, *, journal=False):
    settings(ticks, pilot, lead)
    layout()
    exe = ROOT/"patched/build/Release/Rayman2.exe"
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="ski-landing-", dir=base))
    print("Evidence", folder, flush=True)
    plan = dict(mode="direct", level=MAP, test=REVISION, ticks=ticks, finish_watch=list(MOVIE), shared_movie=46,
                pilot=pilot, lead=lead, host=digest, sna=PROFILE.digest)
    if journal:
        plan["ski_journal"] = "SKI1"
    (folder/"route.json").write_text(json.dumps(plan))
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("R2_", "OSO_"))}
    with tempfile.TemporaryDirectory(prefix="oso-ski-finish-") as tmp:
        work = Path(tmp)
        env.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder),
                   OSO_WATER_TRACE="1", OSO_AI_WATCH=",".join(map(str, (1, 36, 37, *MOVIE))))
        if journal:
            env["OSO_SKI_JOURNAL"] = "1"
        with patch.dict(os.environ, env, clear=True):
            asyncio.run(asyncio.wait_for(run(work, folder, ticks, pilot, lead), 150+ticks/15))
    require(hashlib.sha256(exe.read_bytes()).hexdigest() == digest, "Changed host")
    return folder


def ownership(folder, frames, seat, report):
    """Atomic relay leases, separately from native 64-bit actor generations."""
    owners = tuple(map(int, frames[1]["OWNERS"]))
    require(len(owners) == len(set(owners)) == 4 and min(owners) > 0, "Invalid boarding owners")
    leases, drivers = [], []
    for r in rows(folder/"p2.log"):
        if r[0] == "LEASE":
            require(len(r) == 6 and int(r[1]) == len(leases)+1 and tuple(map(int, r[2:])) == owners,
                    "Broken LEASE clock or replaced identity")
            leases.append(tuple(map(int, r[2:])))
        elif r[0] == "DRIVERS":
            require(len(r) == 11 and int(r[1]) == len(drivers)+1, "Broken DRIVERS clock")
            drivers.append(tuple(map(int, r[2:])))
    require(len(leases) == len(frames), "Missing LEASE through final release")
    require(len(drivers) == len(frames), "Missing atomic driver bindings")
    epochs = changes(enumerate(drivers, 1))
    roster = changes((t, tuple(map(int, f["OWNERS"]))) for t, f in frames.items())
    report.update(lease_ticks=len(leases), drivers=epochs, owners=roster)
    require(epochs[0] == (1, (15, *owners, *owners)), "Unbound first driver lease")
    if seat == 1:
        require(len(epochs) == 1 and roster == [(1, owners)], "Changed original driver lease")
        return [owners]
    empty = (0, *owners[1:])
    new = (drivers[-1][5], *owners[1:])
    require(new[0] == max(owners)+1 and [v for _, v in epochs] ==
            [(15, *owners, *owners), (14, *owners, *empty), (15, *owners, *new)]
            and [v for _, v in roster] == [owners, empty, owners]
            and all(DROP < seq[1][0] <= DROP+6 and BACK < seq[2][0] <= BACK+6
                    for seq in (epochs, roster))
            and all(abs(epochs[i][0]-roster[i][0]) <= 2 for i in (1, 2)),
            "Wrong P1 reservation, reconnect or rotation")
    report.update(failover=roster[1][0], rejoin=roster[2][0])
    return [owners, empty, new]


def peer_check(path, seat, frames, epochs, commands, returning=False):
    """Reconstruct every subscribed recipient frame including a resumed baseline."""
    log = rows(path, socket=True)
    require(next(log, None) == ["ID", str(seat)], "Wrong socket")
    drop = len(epochs) > 1 and seat == 1 and not returning
    expected = epochs[-1:] if returning else epochs[:1] if drop else epochs
    generation = expected[0][seat-1]
    stop = DROP if drop else len(frames)
    negotiated = {"TIMED": ["1"], "HEADING": ["1"], "LEVEL": ["1", MAP]}
    masks, generations, sent = [], [], {}
    first = last = 0
    row = next(log, None)
    while last < stop:
        while row and row[0] != "LIFE":
            kind, *fields = row
            if kind == "INPUTT":
                require(not last and fields == [str(len(sent)+1), "0", "0"], "Bad initial heartbeat")
                sent[len(sent)+1] = (0, 0)
            elif kind in negotiated:
                require(not last and fields == negotiated.pop(kind), f"Invalid {kind}")
            elif kind == "ROSTER":
                mask, = map(int, fields)
                masks.append((last, mask))
            elif kind == "GENERATIONS":
                generations.append((last, tuple(map(int, fields))))
            elif returning and "TIMED" in negotiated and kind in ("STATE", "WORLD"):
                require(BACK <= int(fields[0]) <= BACK+6, "Stale pre-subscription baseline")
            else:
                require(kind == "NAME" and int(fields[0]) in SEATS, f"Unexpected {kind}")
            row = next(log, None)
        require(row and sent and not negotiated and masks and generations, "Incomplete handshake/feed")
        t = int(row[1])
        first = first or t
        require((BACK <= first <= BACK+6 if returning else first == 1)
                and (not last or t == last+1) and t <= stop, "Skipped or stale socket tick")
        f = frames[t]
        present = masks[-1][1] & (15 if int(f["OWNERS"][0]) else 14)
        raw = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(row == life_for_slot(raw, seat).decode().split(), f"Wrong LIFE at {t}")
        for kind in ("MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS", "ACTIVE",
                     "VEHICLE", "SAMPLE", "STATE", "WORLD"):
            if kind == "VEHICLE" and (kind not in f or present == 14 and int(f["OWNERS"][0])):
                continue  # relay suppresses stale vehicles during P1 departure
            value = ([str(present)] if kind == "ACTIVE" else [f["SAMPLES"][2*seat-1]]
                     if kind == "SAMPLE" else f[kind])
            require(next(log, None) == [kind, str(t), *value], f"Divergent {kind} at {t}")
        if seat == 2:
            require(next(log, [])[:2] == ["LEASE", str(t)]
                    and next(log, [])[:2] == ["DRIVERS", str(t)], f"Misplaced LEASE/DRIVERS at {t}")
        if t < stop and t % 3 == 0:
            keys, heading = commands[t]
            n, key = len(sent)+1, keys[seat-1]
            axis = [str(heading)] if heading else []
            require(next(log, None) == ["INPUTT", str(n), str(key), str(t), *axis],
                    f"Wrong timed command at {t}")
            sent[n] = key, t
        last, row = t, next(log, None)
    if drop:
        require(row == ["CLOSE"], "Expected reserved close")
        row = next(log, None)
    require(row is None and [g for _, g in generations] == expected
            and masks == [(t, 15 if g[0] else 14) for t, g in generations]
            and masks[0][0] == 0 and (len(masks) == 1 or
                DROP <= masks[1][0] <= DROP+6 and BACK <= masks[2][0] <= BACK+6),
            "Extra data or wrong socket epochs")
    return {(seat, generation, n): value for n, value in sent.items()}


def native_polls(folder, end, history, report):
    """Validate writes by QPC. A reserved empty P1 can stay RELEASE past age 15."""
    polls = {}
    tick = previous = 0
    for kind, ns, *fields in rows(folder/"native.input.log"):
        ns = int(ns)
        require(ns >= previous, "Reversed native input clock")
        previous = ns
        if kind == "FRAME":
            tick += 1
            require(fields == [str(tick)] and tick <= end, "Invalid native input clock")
            continue
        require(kind == "POLL" and len(fields) == 7, "Invalid native input row")
        i, n, gen, mask, age = map(int, fields[:5])
        status, error = fields[5:]
        require(i in SEATS and (tick+1, i) not in polls, "Duplicate or foreign poll")
        if status == "RELEASE":
            writes = history[i]
            while len(writes) > 1 and writes[1][0] <= ns:
                writes.popleft()
            require(i == 1 and "failover" in report and DROP <= tick < report["rejoin"]+3
                    and writes and writes[0][0] <= ns and writes[0][1] <= tick
                    and writes[0][2] == (n, gen, mask) == (0, 0, 0)
                    and 0 <= age <= INPUT_LIFETIME and error in ("0", "13"),
                    "Unbound P1 reservation")
            sample = status
        else:
            sample = story_poll(history, ns, tick+1, i, n, gen, mask, age, status, error)
        polls[tick+1, i] = sample
    require(tick == end, "Short mailbox timeline")
    return polls


def movie_input(t, scene, poll, sample):
    """Input is polled before AI; SCENE and masked samples are published after AI."""
    if not scene:
        return False
    start, stop, _ = scene
    if not start <= t <= stop:
        return False
    require(sample == (0, 0, 0), f"Input exposed during ski movie at {t}")
    if t == start:
        # A regular, signed neutral poll enters the scene on this step.
        require(isinstance(poll, tuple) and poll[1] and not poll[2], "Missing neutral scene entry")
        return False
    # Both oso_keyboard and the clone loop skip polling until the step
    # AFTER END_SCENE. No other hole in the native poll clock is allowed.
    require(poll is None, f"Unexpected native poll during ski movie at {t}")
    return True


def delivery(folder, frames, epochs, sent, report):
    """Join timed sends -> receive -> commit -> last pre-frame native QPC poll."""
    received, committed, history = {}, set(), defaultdict(deque)
    recv_seq, commit_seq = defaultdict(int), defaultdict(int)
    last_ns = last_tick = 0
    closed = False
    for kind, ns, i, gen, n, mask, t, ref, status in rows(folder/"relay.input.log"):
        ns, i, gen, n, mask, t, ref = map(int, (ns, i, gen, n, mask, t, ref))
        cid = i, gen, n
        resumed = i == 1 and len(epochs) == 3 and gen == epochs[-1][0]
        require(ns >= last_ns and last_tick <= t <= len(frames) and i in SEATS
                and gen == epochs[-1 if resumed else 0][i-1], "Foreign or reversed input clock")
        last_ns, last_tick = ns, t
        if kind == "RECV":
            require(n == recv_seq[i, gen]+1 and sent.get(cid) == (mask, ref) and
                    (status == "OK" and 0 < ref <= t or status == "STALE" and not mask and
                     (not ref or resumed and BACK <= ref <= BACK+6)), f"Invalid RECV {cid}")
            recv_seq[i, gen] = n
            received[cid] = status
            continue
        require(kind == "COMMIT", "Unknown relay event")
        if n:
            require(received.get(cid) == status and n > commit_seq[i, gen] and sent[cid][0] == mask
                    and ref == (gen if status == "OK" else 0), f"Invalid COMMIT {cid}")
            committed.add(cid)
            commit_seq[i, gen] = n
        elif t < len(frames):
            require(not closed and len(epochs) == 3 and i == 1 and not resumed and not (mask or ref)
                    and DROP <= t <= DROP+6 and status == "CLOSED", "Unexpected input expiry")
            closed = True
        else:
            require(not (mask or ref) and status in ("CLOSED", "EXPIRED"), "Non-neutral shutdown")
        history[i].append((ns, t, (n, ref, mask)))
    require(sent.keys() == received.keys() and closed == (len(epochs) == 3), "Incomplete relay input")
    polls = native_polls(folder, len(frames), history, report)
    last = defaultdict(int)
    # With no PAUSE release, every guest must still be staged. This
    # diagnoses signed delivery independently; it never grants release.
    release = report.get("release", math.inf)
    scene = report.get("movie_scene")
    for t, f in frames.items():
        delegated = len(epochs) == 3 and t >= report["failover"]
        epoch = epochs[0] if not delegated else epochs[1 if t < report["rejoin"] else 2]
        for i in SEATS:
            sample = tuple(map(int, f["SAMPLES"][2*i-2:2*i])) + (int(f["KEYS"][i-1]),)
            poll = polls.get((t, i))
            if movie_input(t, scene, poll, sample):
                continue
            if not isinstance(poll, tuple) or not poll[1]:
                require(sample == (0, 0, 0) and (t == i == 1 and poll is None
                        or t < 10 and isinstance(poll, tuple) and not poll[2]
                        or i == 1 and len(epochs) == 3 and DROP < t <= BACK+12
                        and (poll == "RELEASE" or isinstance(poll, tuple) and not poll[2])),
                        f"Missing signed P{i} poll at {t}")
                continue
            n, g, key = poll
            mask, source = sent[i, g, n]
            require((i, g, n) in committed and g == epoch[i-1] and key == mask
                    and n >= last[i, g] and 0 < t-source <= 9,
                    f"Stale or foreign P{i} poll at {t}")
            last[i, g] = n
            # prepare keeps the pilot mailbox ready during LANDING, even
            # though the skier's authority ended at the queued handback.
            applied = (i == 1 or (i == 2 and delegated) or t >= release) and not (scene and t == scene[0])
            require(sample == ((g, n, key) if applied else (0, 0, 0)), f"Wrong P{i} sample at {t}")
    report["last_sequences"] = {f"P{i}/{g}": n for (i, g), n in last.items()}


def loss_detail(skier, calls, frames):
    """Report the first bad edge before the delayed swap, timer or wipe."""
    t, a, b = next(edge for edge in skier if edge[2] in (9, 11))
    result = dict(tick=t, edge=f"#36 I{a}->I{b}")
    ops = calls[t, 36, 3 if a in (2, 3) else 2]
    for name in ("CollideWithGround", "CollideWithPerso", "CollideWithWall",
                 "CmtIdentifierContainsMask", "HitByCollider"):
        for node, value in ops:
            if node == "eCond_"+name:
                result[name] = value
    if t not in frames:
        return result
    p = pose(frames[t])[0]
    result["position"] = p
    if result.get("HitByCollider") == 1:
        # Candidate only. WORLD is rounded; AI and dynamics are not
        # simultaneous. The trace carries no collider sender identity.
        nearby = []
        for u in (t-1, t):
            f = frames.get(u, {})
            v = f.get("VEHICLE")
            if not v or v[0] != "36":
                continue
            x, y, z = pose(f)[0]
            center = (x-.13*int(v[10])/32767, y-.13*int(v[11])/32767, z+1)
            for uid in (42, 52):
                fish = entity(f, uid)
                if active(fish, HAZARDS[uid][-1]):
                    distance = math.dist(center, xyz(fish))
                    if distance < 2.5:
                        nearby.append(dict(tick=u, uid=uid, center_distance=round(distance, 3)))
        if nearby:
            result["near_piranha"] = nearby
    if (a == 10 and b == 11 and result.get("CollideWithWall") == 1
            and result.get("CmtIdentifierContainsMask") == 1):
        result["wall_mask"] = "0x0800"
        # A geometry match, not a native collider ID.
        if math.dist(p[:2], POST) < 4 and abs(p[2]-WATER) < 4:
            result["near_post"] = "0x4ad7c"
            bomb = entity(frames[t], 40)
            if active(bomb, SECOND_BOMB[-1]):
                result["bomb40_xy"] = round(math.dist(p[:2], xyz(bomb)[:2]), 3)
    jump = next((u for u, i, j in reversed(skier) if u < t and (i, j) == (4, 2)), None)
    if jump:
        result["jump_edge"] = jump
        result["jump_keys"] = list(map(int, frames[jump]["KEYS"][:4]))
        result["tow_redirect"] = next((u for u in range(jump, t+1)
            if ("eCond_SeePerso", 0) in calls[u, 37, 5]
            and ("eProc_ChangePersoSighting", -1) in calls[u, 37, 5]), None)
    return result


def movie_scene(frames, auto, controller):
    """Historical builds did not publish this scene. A token needs both native edges."""
    scene = None
    if auto:
        require(len(auto) == 2 and len(controller) == 3, "Incomplete ski scene")
        _, (enter, a, b), (leave, c, d) = controller
        token = int(auto[0][4])
        require((a, b, c, d) == (3, 4, 4, 2) and 0 < enter < leave <= len(frames)
                and 0 < token < 2**32 and auto == [
                    ["AUTO", str(enter), "SCENE", "46", str(token)],
                    ["AUTO", str(leave), "END_SCENE", "46", str(token)]],
                "Unpaired #46 ski scene")
        scene = (enter, leave, token)
    for t, f in frames.items():
        inside = scene and scene[0] <= t < scene[1]
        require(f["SCENE"] == [str(scene[2] if inside else 0)], f"Wrong ski SCENE at {t}")
    return scene


def native(trace, frames, path, report, *, movie=False):
    """Require the PC route and handback calls, not just a pair of main swaps."""
    length = len(frames)
    clock = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0] == "LEVEL"]
    require(clock == [["LEVEL", str(t), str(t), MAP] for t in frames], "Broken LEVEL binding")
    events = rows(trace)
    require(next(events, None) == ["VISIT", "1", MAP], "Missing direct Ski_60 visit")
    ids = {1: (0, 0), 36: (20, 26), 37: (21, 27), **MOVIE}
    edges = defaultdict(list)
    boundaries, auto = [], []
    prior = 1
    for r in events:
        if r[0] == "BOUNDARY":
            boundaries.append(r)
            continue
        if r[0] == "AUTO":
            require(len(r) == 5 and r[1] == str(prior) and r[3] == "46"
                    and edges[46, 0][-1:] == [(prior, 3, 4) if not auto else (prior, 4, 2)],
                    "Unbound ski movie event")
            auto.append(r)
            continue
        require(len(r) == 9 and r[0] == "EDGE" and r[2] == MAP, f"Mixed or forced event {r}")
        t, actor, family, model, reflex, a, b = map(int, (r[1], *r[3:]))
        require(prior <= t <= length+1 and reflex in (0, 1), "Reordered native edge")
        prior = t
        if actor in ids:
            require(ids[actor] == (family, model), "Wrong fixed actor")
            edges[actor, reflex].append((t, a, b))
    serpent, skier = edges[37, 0], edges[36, 0]
    hero, reflex = edges[1, 0], edges[1, 1]
    report.update(serpent_edges=serpent[:20], skier_edges=skier[:60], hero_edges=hero[:24],
                  boundaries=boundaries)
    calls = defaultdict(list)
    swaps, failures, gates = [], [], []
    prior = 1
    for level, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        t, i, rule, value = map(int, (local, actor, rule, value))
        require(level == MAP and prior <= t <= length+1 and i in ids and (movie or i not in MOVIE),
                "Mixed or stale AI watch")
        prior = t
        if node.startswith(("SKI_LOSS", "eProc_PlayerIsDead", "eProc_ChangeMap")):
            failures.append((t, i, rule, node))
        if node == "eProc_SetMainActor":
            swaps.append((t, i, rule, value))
        if i == 37 and rule == 2 and node == "eFunc_ReseauLitCapaciteLiaisonAIndex":
            gates.append(t)
        calls[t, i, rule].append((node, value))
    report.update(swaps=swaps, rejected_callbacks=failures[:8], waypoints=gates[:28])
    report["movie_edges"] = {i: edges[i, 0] for i in MOVIE}
    if movie:
        report["proxy_copies"] = [t for (t, i, r), seq in calls.items()
                                  if i == 47 and r == 1 and ("eProc_FixePositionPerso", -1) in seq]
    cause = ""
    if any(b in (9, 11) for _, _, b in skier):
        detail = report["first_loss"] = loss_detail(skier, calls, frames)
        cause = f"{detail['edge']} at {detail['tick']}: "
        if "wall_mask" in detail:
            cause += f"wall mask {detail['wall_mask']}; "
    require(not failures, cause+f"Loss or exit callback: {failures[:3]}")
    require(not boundaries, f"Interrupted visit: {boundaries[:1]}")
    require(len(swaps) == 2 and swaps[0] == (3, 36, 1, -1) and swaps[1][1:] == (36, 1, -1),
            cause+"Missing unique I14 main handback")
    off = report["return"] = swaps[1][0]
    require(serpent[:2] == [(1, 1, 2), (2, 2, 4)] and all(t > off for t, _, _ in serpent[2:])
            and skier[:4] == [(3, 1, 2), (17, 2, 3), (30, 3, 10), (68, 10, 4)]
            and all(b == c for seq in (skier, hero, reflex)
                    for (_, _, b), (_, c, _) in zip(seq, seq[1:]))
            and all(b in (2, 3, 4, 5, 6, 7, 8, 10) for _, _, b in skier[:-2])
            and skier[-2][2] == 13 and skier[-1][1:] == (13, 14), "Missing clean tow -> I13 -> I14")
    finish, launch = skier[-2][0], skier[-1][0]
    report.update(finish=finish, impulse=launch)
    require(finish <= launch <= finish+1 and launch < off <= launch+120 and len(gates) >= 27
            and gates[26] == finish, "Wrong route capability or finish timing")
    require(hero[:4] == [(2, 1, 10), (2, 10, 11), (off, 11, 10), (off+1, 10, 3)]
            and reflex[:3] == [(1, 1, 14), (2, 14, 2), (off+1, 2, 3)]
            and not any(b in (15, 22) for _, _, b in hero), "Missing fixed Rayman hold or return")
    require(("eFunc_NetworkBuildOrderedPath", -1) in calls[2, 37, 1]
            and all(calls[t, 36, 1] for t in range(3, off+1))
            and all(calls[t, 37, 2][:1] == [("eFunc_DistanceToWP", -1)]
                    for t in range(3, finish+1))
            and ("eProc_ChangeMyComportAndMyReflex", -1) in calls[off+1, 1, 1],
            "Missing route construction or native Rayman callback")
    for index, t in enumerate(gates[:27]):
        waypoint(index, calls[t, 37, 2], frames[t-1], path)
    impulse = [("eFunc_GetWPAbsolutePosition", -1), ("eProc_ChangeAction", -1),
               ("eProc_ChangePersoSighting", -1), ("eProc_SetMechanicGravityFactor", -1),
               ("eProc_ImposeAbsoluteSpeed", -1), ("eFunc_JumpImpulsion", -1)]
    ops = calls[launch, 36, 1]
    at = ops.index(impulse[0])
    require(ops[at:at+len(impulse)] == impulse and calls[launch, 36, 2] ==
            [("eProc_SendSoundRequest", -1), ("eProc_SetActionReturn", -1),
             ("eProc_ChangeMyComport", -1)],
            "Missing scripted jump impulse")
    handback(calls, off)
    report["movie_scene"] = movie_scene(frames, auto, edges[46, 0])
    report["last_hero_ai"] = max(t for t, i, _ in calls if i == 1)
    return calls, hero, reflex


def waypoint(index, ops, previous, path):
    prefix = [("eFunc_DistanceToWP", -1), ("eCond_Lesser", 1),
              ("eFunc_ReseauLitWPAIndex", -1), ("eFunc_ReseauLitIndexCourant", -1),
              ("eFunc_ReseauLitCapaciteLiaisonAIndex", -1), ("eFunc_ReseauLitIndexCourant", -1),
              ("eCond_HasTheCapabilityNumber", int(index == 26))]
    if index == 26:
        prefix.append(("eProc_ChangeComport", -1))
    prefix.extend([("eCond_HasTheCapabilityNumber", 0),
                   ("eCond_HasTheCapabilityNumber", int(index >= 24))])
    snake = entity(previous, 37)
    require(ops[:len(prefix)] == prefix and ("eFunc_ReseauIncrementIndex", -1) in ops
            and active(snake, ride.SERPENT) and math.dist(xyz(snake), path[index]) < 4.05,
            f"Uncorroborated tow WP {index+1}")


def handback(calls, off):
    end = [("eFunc_GetVectorNorm", -1), ("eCond_Lesser", 1),
           ("eProc_ChangeOneCustomBit", -1), ("eProc_SetMainActor", -1),
           ("eProc_FixePositionPerso", -1), ("eProc_ChangePersoSighting", -1),
           ("eFunc_GetPersoSighting", -1), ("eProc_Cam_ForceTarget", -1),
           ("eProc_ChangeComport", -1), ("eMetaAction_FrozenWait", -1)]
    require(calls[off, 36, 1] == [("eProc_Cam_ChangeTgtPerso", -1), *end]
            and calls[off+1, 36, 1][:3] == [("eMetaAction_FrozenWait", -1),
                ("eProc_FixePositionPerso", -1), ("eProc_ChangeOneCustomBit", -1)],
            "Wrong I14 range, copy, frozen wait or skier removal")


def support(trace, frames, hero, reflex, report):
    water, life, pauses, views = {}, [], [], []
    previous = 0
    for kind, tick, *fields in rows(trace.with_suffix(".life.log")):
        t = int(tick)
        require(previous <= t <= len(frames)+1, "Reordered life evidence")
        previous = t
        if kind == "WATER1":
            seat = int(fields[0])
            require(seat in SEATS and (t, seat) not in water and len(fields) == 8
                    and set(fields[1:]) <= {"0", "1"}, "Invalid WATER1")
            water[t, seat] = tuple(map(int, fields[1:]))
        elif kind == "LIFE":
            dead, seconds, grounded, safe, action = map(int, fields)
            require(not (dead or seconds or action) and 0 <= safe <= grounded <= 15
                    and not safe & ~grounded, "Native life interruption")
            life.append((t, grounded, safe))
        elif kind == "PAUSE":
            pauses.append((t, *map(int, fields)))
        else:
            require(kind == "HOST_VIEW" and "failover" in report, f"Unexpected life event {kind}")
            views.append((t, *map(int, fields)))
    if "failover" in report:
        require(views == [(report["failover"], 2, 14), (report["rejoin"], 0, 0)],
                "Uncorroborated P1 vacancy")
    report.update(pauses=pauses, last_life=life[-1] if life else None,
                  last_water={i: water.get((len(frames), i)) for i in SEATS})
    require(len(pauses) == 2 and pauses[0] == (1, 1, 0) and pauses[1][1:] == (0, 0),
            "Missing unique ski life-clock release")
    release = report["release"] = pauses[1][0]
    off = report["return"]
    require(off+12 < release <= len(frames)-120 and [t for t, _, _ in life] ==
            list(range(60, len(frames)+1, 60)) and all(g == s == 0 for t, g, s in life if t < release)
            and life[-1][1:] == (15, 15), "Early release or missing sustained native support")
    for seq, dest in ((hero, 2), (reflex, 4)):
        require([b for t, _, b in seq if t <= release-12][-1:] == [dest]
                and not any(release-12 < t < release for t, _, _ in seq),
                "Missing stable Rayman I2/R4")
    # prepare() sees the preceding completed dynamics report. Include all
    # twelve even when the first guest actor step is delayed one frame.
    anchor = pose(frames[release-12])[0]
    require(math.dist(anchor, TARGET) < 14 and all(
        math.dist(anchor, pose(frames[t])[0]) <= .051 and water.get((t, 1)) == DRY
        for t in range(release-12, release)), "Missing 12 stationary, dry pre-release contacts")
    for seat in SEATS:
        require(all(((t, seat) in water) == (seat != 1 or "failover" not in report
                    or not report["failover"] <= t < report["rejoin"]) for t in frames),
                f"Broken P{seat} native presence")
        require(all(not any(water[t, seat][:3]) for t in range(release, len(frames)+1))
                and all(water[t, seat] == DRY for t in range(len(frames)-29, len(frames)+1)),
                f"Missing sustained final P{seat} support")
    report.update(floor=anchor, last_support=life[-1])
    return water, life


def movie_lifecycle(frames, report, calls, hero, reflex):
    """PC #46 I3 -> I4, five #48 pages, then the E104 return via I10/R14."""
    edges = report["movie_edges"]
    off, release = report["return"], report["release"]
    start = off+2
    controller = edges[46]
    require(len(controller) == 3 and controller[0][1:] == (1, 3) and controller[0][0] < off
            and controller[1] == (start, 3, 4) and controller[2][1:] == (4, 2)
            and edges[47] == [(off+1, 1, 2)], "Wrong native ski movie lifecycle")
    stop = controller[2][0]
    pages = edges[48]
    times = [start+1, *(t for t, _, _ in pages[1:-2]), stop]
    require(start < stop <= release-12 and len(pages) == 13
            and pages[0] == (controller[0][0], 1, 2)
            and [(a, b) for _, a, b in pages[1:-2]] == [(2, 3), (3, 2)]*5
            and all(a < b for a, b in zip(times, times[1:]))
            and pages[-2:] == [(stop, 2, 1), (stop, 1, 2)], "Missing native ski dialogue or exit")
    require(hero[4:6] == [(stop, 3, 10), (stop, 10, 2)]
            and reflex[3:5] == [(stop, 3, 14), (stop, 14, 4)]
            and ("eProc_ChangeMyComportAndMyReflex", -1) in calls[stop, 1, 1]
            and not any(i == 1 and start <= t < stop and seq for (t, i, _), seq in calls.items()),
            "Missing cinematic hold or native reactivation")
    dialogue = pages[1][0]
    for t in range(start, stop):
        f = frames[t]
        anchor = off+1 if t == start else start+1 if t < dialogue else dialogue
        require(active(entity(f, 46), ["Gen_Cinematique", "Old_thx"])
                and active(entity(f, 48), ["Gen_Cinematique", "THX_BlaBla"])
                and f["KEYS"][:4] == ["0"]*4 and f["VEHICLE"] == ZERO
                and math.dist(pose(f)[0], pose(frames[anchor])[0]) < .02,
                f"Interrupted ski movie hold at {t}")
    require(math.dist(pose(frames[dialogue])[0], pose(frames[stop])[0]) < .02,
            "Displaced cinematic return")
    report["movie_interval"] = (start, stop)
    report["movie_pages"] = [t for t, a, b in pages if (a, b) == (2, 3)]


def movie_copy(frames, report, t, prior):
    """Only the opening and first dialogue copies may exceed the walking bound."""
    off = report["return"]
    edges = report.get("movie_edges", {})
    # Old watches covered only #1/36/37. Require the complete independent
    # edge/hold proof there; a declared expanded watch must supply the call.
    receipt = (t in report["proxy_copies"] if "proxy_copies" in report
               else "movie_interval" in report)
    require(receipt and t < report["release"]-12
            and (off+1, 1, 2) in edges.get(47, ()) and (off+2, 3, 4) in edges.get(46, ())
            and not any(map(int, frames[t]["KEYS"][:4])), f"Missing native movie copy at {t}")
    proxy = entity(frames[t-1], 47)
    where = pose(frames[t])[0]
    require(active(proxy, ["Ray_ski60", "MOM_ray_ski60"])
            and math.dist(where, xyz(proxy)) < .02 and math.dist(where, TARGET) < 8,
            f"Wrong ski movie proxy at {t}")
    if not prior:
        require(t == off+3 and math.dist(where, MOVIE_START) < .02
                and math.dist(pose(frames[t-1])[0], pose(frames[off+1])[0]) < .02,
                "Wrong opening movie copy")
    else:
        require(prior == [off+3] and next((u for u, a, b in edges.get(48, ())
                if u > off and (a, b) == (2, 3)), None) == t
                and math.dist(pose(frames[t-1])[0], MOVIE_START) < .02
                and math.dist(where[:2], MOVIE_START[:2]) < .02
                and 3 < MOVIE_START[2]-where[2] < 3.3, "Wrong dialogue movie copy")


def physical(frames, report, *, ride_only=False):
    """Audit the currently installed main, not the queued actor or a clone."""
    finish, off = report["finish"], report["return"]
    release = math.inf if ride_only else report["release"]
    guests = pose(frames[1])[1:]
    last_tow = None
    copies = []
    for t, f in frames.items():
        if ride_only and t > off+1:
            break
        p, v = pose(f), f.get("VEHICLE")
        scene = report.get("movie_scene")
        token = scene[2] if scene and scene[0] <= t < scene[1] else 0
        require(f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["WORLD"][3] == "0"
                and f["SCENE"] == [str(token)] and f["EGATE"] == ["0"] and f["LIFE"] == ["0"]*5
                and hp(f) == (12,)*4+(30,)*4 and f["HEADING"] == ["1"], f"Party interruption at {t}")
        hero = entity(f, 1)
        if hero:
            # P1 ceases to be filtered out of WORLD during the reservation.
            require(not int(f["OWNERS"][0]) and hero[1:3] == ["rayman", "YLT_RaymanModel"]
                    and hero[4:6] == ["12", "30"], f"Exposed fixed hero at {t}")
        if t < release:
            require(all(math.dist(a, b) <= .02 for a, b in zip(guests, p[1:])),
                    f"Staged guests drifted at {t}")
        if t <= 3:
            skier = entity(f, 36)
            require(v is None and active(entity(f, 37), ride.SERPENT)
                    and (t == 1 or active(skier, ride.SKIER))
                    and (t < 3 or math.dist(xyz(skier), p[0]) < 1.5), "Wrong native boarding")
        elif t <= off:
            driver = 2 if t >= report.get("failover", math.inf) else 1
            present = 15 if int(f["OWNERS"][0]) else 14
            require(v and list(map(int, v[:7])) ==
                    [36, 20, 26, 2, driver, int(f["OWNERS"][driver-1]), present ^ (1 << (driver-1))]
                    and tuple(map(float, v[7:10])) == p[0] and v[17:] == ["12", "30"]
                    and not entity(f, 36) and math.dist(p[0], pose(frames[t-1])[0]) < 1.5,
                    f"Missing installed skier, wrong pilot or vehicle pose at {t}")
            if t <= finish:
                snake = entity(f, 37)
                require(active(snake, ride.SERPENT) and 1 < math.dist(p[0], xyz(snake)) < 34
                        and (last_tow is None or math.dist(last_tow, xyz(snake)) < 1.5),
                        f"Broken tow at {t}")
                last_tow = xyz(snake)
        else:
            require(v == ZERO, f"Wrong installed adult at {t}")
            step = math.dist(p[0], pose(frames[t-1])[0])
            if not step < 1.5:
                require(not ride_only and off+1 < t < release, f"Discontinuous landing at {t}")
                movie_copy(frames, report, t, copies)
                copies.append(t)
        if t >= release:
            require(all(math.dist(a, p[0]) < (.02 if t == release else 8) for a in p[1:])
                    and all(map(int, f["SAMPLES"])), f"Missing released party at {t}")
            if t > release:
                require(all(math.dist(a, b) < 1.5 for a, b in zip(p, pose(frames[t-1]))),
                        f"Discontinuous guest recovery at {t}")
    x, y, z = pose(frames[off])[0]
    removed = entity(frames[off+1], 36)
    require(math.dist(pose(frames[off-1])[0], TARGET) < 5.01 and active(removed, ride.SKIER)
            and math.dist(xyz(removed), (x, y, z-40)) < .1
            and max(pose(frames[t])[0][2] for t in range(finish, off+1)) > TARGET[2]+.5,
            "Missing I13 arc, I14 radius or next-step skier removal")
    if not ride_only:
        require(copies == [off+3, report["movie_pages"][0]], "Missing ski movie placements")
    report["physical_through"] = off+1 if ride_only else len(frames)
    if copies:
        report["movie_placements"] = copies


def jump_receipt(frames, pilot, calls, report, start, steer):
    """A timed proposal is not proof of an applied, sustained native jump."""
    applied = [t for t in range(start, start+40) if int(frames[t]["KEYS"][pilot.seat-1]) & JUMP]
    require(len(applied) >= 21 and applied == list(range(applied[0], applied[-1]+1))
            and start < applied[0] <= start+6 and start+27 <= applied[-1] < start+33,
            "Missing sustained pilot jump or release")
    jump = applied[0]
    ops = calls[jump, 36, 2]
    require((jump, 4, 2) in report["skier_edges"]
            and next((v for name, v in ops if name == "eCond_JustPressedBut"), None) == 1
            and ops[-6:] == [(name, -1) for name in (
                "eProc_ChangeAction", "eProc_SetMechanicGravityFactor", "eProc_ImposeSpeedZ",
                "eProc_SendSoundRequest", "eProc_SetActionReturn", "eProc_ChangeMyComport")]
            and sum(("eProc_ReadAnalogJoystick", -1) in calls[t, 36, 2]
                    and bool(int(frames[t]["KEYS"][pilot.seat-1]) & steer)
                     for t in applied) >= 7, "Pilot button did not trigger native ski jump and steering")
    return jump


def signed_turn(frames, calls, seat, mask, window):
    """Require the stick rule and signed -J response, not the tow's rule-1 rotation."""
    def yaw(t):
        v = frames[t]["VEHICLE"]
        return math.degrees(math.atan2(-int(v[13]), -int(v[14])))

    turns = []
    for t in window:
        ops = calls[t, 36, 2]
        if (int(frames[t]["KEYS"][seat-1]) == mask and ("eProc_ReadAnalogJoystick", -1) in ops
                and ("eProc_RotatePersoAroundZ", -1) in ops):
            delta = (yaw(t)-yaw(t-1)+180) % 360-180
            if 1 < (delta if mask & RIGHT else -delta) < 7:
                turns.append(t)
    require(len(turns) >= 2, f"Missing signed steering for mask {mask}")
    return turns


def challenge(frames, pilot, calls, report):
    """A signed button, native jump callback and actual clearance must agree."""
    start = pilot.jumps.get(22)
    require(start and start+45 < report["finish"], "Missing bomb challenge")
    steer = RIGHT if pilot.revision == "landing-1" else LEFT
    jump = jump_receipt(frames, pilot, calls, report, start, steer)
    bomb = entity(frames[start], 22)
    distance, over = min((math.dist(pose(frames[t])[0][:2], xyz(bomb)[:2]), t)
                         for t in range(jump, jump+41))
    require(distance < 7 and pose(frames[over])[0][2] > xyz(bomb)[2]+1.5
            and any(jump < t < report["finish"] and b == 4 and abs(pose(frames[t])[0][2]-WATER) < .3
                    for t, _, b in report["skier_edges"]),
            "No physical bomb clearance and return to water")
    report.update(jump=jump, over_bomb=over)
    if pilot.revision != "landing-1":
        west_pass(frames, calls, pilot.seat, start, report)
    if pilot.revision == REVISION:
        second = pilot.return_jump
        require(second and report["west_pass"] < second < report["finish"]-80
                and active(entity(frames[second], 42), HAZARDS[42][-1]),
                "Missing returning piranha challenge")
        jump = report["return_jump"] = jump_receipt(frames, pilot, calls, report, second, RIGHT)
        report["carve_right"] = signed_turn(frames, calls, pilot.seat, RIGHT, range(second-45, jump))
        report["counter_left"] = signed_turn(frames, calls, pilot.seat, LEFT | JUMP, range(jump, jump+33))
        flight = [(t, a, b) for t, a, b in report["skier_edges"] if t > jump][:3]
        require([(a, b) for _, a, b in flight] == [(2, 3), (3, 10), (10, 4)]
                and jump+1 < flight[0][0] < flight[1][0]-1 < flight[2][0] < report["finish"]
                and abs(pose(frames[flight[2][0]])[0][2]-WATER) < .3
                and all(("eCond_HitByCollider", 0) in calls[t, 36, 3]
                        for t in range(jump+1, flight[1][0]) if t != flight[0][0])
                and not any(("eCond_HitByCollider", 1) in seq
                            for (_, i, _), seq in calls.items() if i == 36),
                "Missing clean return flight")
        report["return_water"] = flight[-1][0]


def recovery_walk(frames, pilot, report):
    require(pilot.walk == (report["release"]+32)//3*3, "Missing release-triggered walk")
    results = walks(frames, pilot.walk, report["return"])
    for i, result in enumerate(results):
        first, last = result["held"]
        origin = pose(frames[report["release"]])[i]
        require(all(math.dist(pose(frames[t])[i], origin) < .02
                    for t in range(report["release"], first)), f"Early P{i+1} movement")
        # KEYS yaw is one plus the quantized azimuth of I; forward is -J.
        # The actor turns while accelerating, then coasts along its final facing.
        yaw = int(frames[last]["KEYS"][4+i])
        angle = (yaw-1)*math.tau/65536
        forward = math.sin(angle), -math.cos(angle)
        require(1 <= yaw <= 65536 and sum(a*b for a, b in zip(forward, AXES[i])) > .7,
                f"Wrong P{i+1} final facing")
        result["yaw"] = yaw
        for t in range(last+1, last+5):
            a, b = pose(frames[t-1])[i], pose(frames[t])[i]
            distance = math.dist(a[:2], b[:2])
            require(sum((v-u)*axis for u, v, axis in zip(a, b, forward)) > .95*distance
                    and .005 < distance < .2, f"Wrong P{i+1} neutral follow-through at {t}")
    first, last = results[0]["held"]
    edges = [(t, a, b) for t, a, b in report["hero_edges"] if t >= report["release"]]
    require([(a, b) for t, a, b in edges] == [(2, 37), (37, 2)]
            and first <= edges[0][0] <= last < edges[1][0] <= last+6,
            "Missing native P1 walk and stop")
    report["walks"] = results


def west_pass(frames, calls, seat, start, report):
    """Require actual steering on descent and passage west of both obstacles."""
    bomb = entity(frames[start], 40)
    require(active(bomb, SECOND_BOMB[-1]), "Missing second bomb at approach")
    x, y, _ = xyz(bomb)
    cross = next((t for t in range(start+1, report["finish"])
                  if pose(frames[t-1])[0][1] < y <= pose(frames[t])[0][1]), None)
    require(cross and pose(frames[cross])[0][0] < x-2 and x < POST[0]-2
            and any(int(frames[t]["KEYS"][seat-1]) == RIGHT
                    and ("eProc_ReadAnalogJoystick", -1) in calls[t, 36, 2]
                    and ("eProc_RotatePersoAroundZ", -1) in calls[t, 36, 2]
                    for t in range(start+37, min(start+48, cross))),
            "Missing native countersteer or west passage at tow post")
    report["west_pass"] = cross


def walks(frames, start, off):
    results = []
    for i, mask in enumerate(WALK):
        held = [t for t in range(off+1, len(frames)+1) if int(frames[t]["KEYS"][i])]
        require(len(held) >= 7 and held == list(range(held[0], held[-1]+1))
                and start < held[0] <= start+6 and start+12 <= held[-1] < start+18
                and all(int(frames[t]["KEYS"][i]) == mask for t in held),
                f"No independent P{i+1} walk and release")
        # Fixed endpoint, not a search for the most favorable excursion.
        # The first neutral sample starts braking, not the stationary pose.
        first, last = held[0], held[-1]
        stop = last+5
        require(stop <= len(frames), "Missing neutral braking interval")
        a = pose(frames[first-1])[i]
        b = pose(frames[stop])[i]
        signed = sum((v-u)*axis for u, v, axis in zip(a, b, AXES[i]))
        steps = [tuple(v-u for u, v in zip(pose(frames[t-1])[i], pose(frames[t])[i]))
                 for t in range(first, stop+1)]
        require(signed > .12 and all(math.hypot(*step) < .3 for step in steps)
                and sum(math.hypot(*step[:2]) > .01 for step in steps[:len(held)]) >= 3
                and all(sum(d*k for d, k in zip(step, AXES[i])) > .01
                        for step in steps[len(held)-2:len(held)]),
                f"Wrong P{i+1} walk direction")
        require(all(math.dist(pose(frames[t])[i], b) < .02 for t in range(stop, len(frames)+1)),
                f"Unsettled P{i+1} walk")
        results.append(dict(held=(first, last), settled=stop, signed=round(signed, 5),
                            delta=[round(v-u, 5) for u, v in zip(a, b)]))
    positions = pose(frames[start+20])
    require(all(math.dist(a[:2], b[:2]) > .12 for i, a in enumerate(positions)
                for b in positions[i+1:]), "Cloned walk instead of independent movement")
    return results


def movement(trace, frames, report):
    leases, steps, reads = {}, set(), defaultdict(set)
    release, end = report["release"], len(frames)
    for suffix, tag, width in ((".movement.log", "MOVE1", 14), (".heading.log", "HEADING1", 11)):
        previous = 1
        for row in rows(trace.with_suffix(suffix)):
            require(row[0] == tag and len(row) == width and row[4] == MAP, f"Bad {tag}")
            t, seat, lease = map(int, row[1:4])
            # Fresh direct process: oso_serial starts at zero, seats_open
            # consumes 1, actor_frame issues 2..4. Refresh retains those IDs.
            require(seat in SEATS and lease == seat and previous <= t <= end+1,
                    f"Wrong P{seat} actor lease at {t}")
            leases[seat] = lease
            previous = t
            if t == end+1:
                continue
            key = int(frames[t]["KEYS"][seat-1])
            if tag == "MOVE1":
                require(seat > 1 and (t == 1 or t >= release) and (t, seat) not in steps
                        and int(row[5]) == int(row[7]) == key and int(row[6]) & key == key
                        and int(row[8]) & ~int(row[6]) == 0,
                        f"Staged/duplicate guest or wrong IPT at {t}")
                if t >= release:
                    prior = frames[t-1]
                    expected = pose(prior)[0 if t == release else seat-1]
                    require(math.dist(tuple(map(float, row[11:])), expected) < .02
                            and row[10] == prior["KEYS"][seat+7], f"Unpaired guest step at {t}")
                    require(int(row[9]) == 1, f"Missing independent P{seat} ground at {t}")
                steps.add((t, seat))
            else:
                axis = tuple(map(float, row[9:]))
                require(t >= release and int(row[5]) == key and int(row[8]) == (HEADING if key else 0)
                        and row[6:8] == frames[t]["SAMPLES"][2*seat-2:2*seat]
                        and abs(math.hypot(*axis)-1) < .001
                        and (not key or math.dist(axis, (0, 1)) < .001),
                        f"Unbound P{seat} heading at {t}")
                if key:
                    reads[seat].add(t)
    require(len(set(leases.values())) == 4 and all(len(reads[i]) >= 5 for i in SEATS)
            and all((t, i) in steps for t in range(release+1, end+1) for i in (2, 3, 4)),
            "Missing native leases, headings or sustained guest steps")
    for t in range(release+1, end+1):
        for i in SEATS:
            if int(frames[t]["KEYS"][i-1]) and math.dist(pose(frames[t])[i-1], pose(frames[t-1])[i-1]) > .01:
                require(t in reads[i], f"Missing P{i} moving heading at {t}")
    report["actor_leases"] = leases
    report["guest_steps"] = len(steps)
    report["walk_headings"] = {i: len(reads[i]) for i in SEATS}


def failed_visit(folder, trace):
    """Diagnostic host prefix bounded by the first native process, never proof."""
    stop = sum(r[0] == "LEVEL" for r in rows(trace.with_suffix(".interaction.log")))
    path, = folder.glob("*.world.log")
    frames, parts = {}, {}
    for kind, tick, *fields in rows(path):
        t = int(tick)
        require(t == len(frames)+1 and kind not in parts, f"Broken diagnostic frame {t}")
        parts[kind] = fields
        if kind == "WORLD":
            frames[t], parts = parts, {}
            if t == stop:
                return frames
    raise ValueError("Incomplete first visit")


def timed_replay(path, seat, commands, stop, returning=False):
    """Compare INPUTT only; a wipe may have trailing roster changes."""
    log = rows(path)
    require(next(log, None) == ["ID", str(seat)], "Wrong diagnostic socket")
    sent = []
    sequence = 0
    first = None
    for r in log:
        if r[0] == "LIFE" and first is None:
            require(sequence, f"P{seat} missing initial heartbeat")
            first = int(r[1])
        if r[0] == "INPUTT":
            sequence += 1
            require(int(r[1]) == sequence, f"P{seat} input sequence mismatch")
            if first is None:
                require(r[2:] == ["0", "0"], f"P{seat} non-neutral heartbeat")
            else:
                sent.append(r[2:])
    require(first and (BACK <= first <= BACK+6 if returning else first == 1),
            f"P{seat} missing initial frame")
    expected = []
    for t in range((first+2)//3*3, stop, 3):
        keys, heading = commands[t]
        expected.append([str(keys[seat-1]), str(t)] + ([str(heading)] if heading else []))
    require(sent == expected, f"P{seat} timed input mismatch")
    return len(sent)


def inspect(folder, *, journal=False):
    folder = Path(folder)
    errors = {}
    report = dict(passed=False, errors=errors)

    def check(label, fn, *args, **kwargs):
        try:
            return fn(*args, **kwargs)
        except (OSError, ValueError, TypeError, IndexError, KeyError, OverflowError, struct.error) as exc:
            errors[label] = str(exc)

    def route():
        plan = json.loads((folder/"route.json").read_bytes())
        require(isinstance(plan, dict) and plan.get("mode") == "direct" and plan.get("level") == MAP
                and plan.get("test") in REVISIONS and plan.get("sna") == PROFILE.digest
                and re.fullmatch("[0-9a-f]{64}", plan.get("host", "")), "Not a direct landing capture")
        settings(plan["ticks"], plan["pilot"], plan["lead"])
        require(plan.get("ski_journal", "SKI1") == "SKI1", "Unknown ski journal version")
        require(plan.get("finish_watch", list(MOVIE)) == list(MOVIE), "Unknown ski finish watch")
        return plan

    plan = check("route", route)
    # Diagnose the old neutral ride and first loss visit on their own
    # merits. Neither a different plan nor a second process earns credit.
    root = folder/"neutral" if not plan and (folder/"neutral").is_dir() else folder
    traces = sorted(root.glob("*.trace"))
    if len(traces) != 1:
        errors["visit"] = f"Expected one uninterrupted process; found {len(traces)}"
    frames = check("host", host_frames, root)
    if not frames and traces:
        frames = check("prefix", failed_visit, root, traces[0])
    strict = journal or (plan and "ski_journal" in plan)
    if strict:
        steps = check("ski_journal", ski_journal.read, root, traces, len(frames or ()))
        if steps:
            last = steps[len(steps)]
            report["journal_observed"] = dict(ticks=len(steps), phase=[last.before, last.after],
                paused=last.paused, ready=last.ready, peak_stable=max(j.stable for j in steps.values()),
                batches=[t for t, j in steps.items() if j.batch])
    if not frames:
        return report
    report["diagnostic_ticks" if "host" in errors else "ticks"] = len(frames)
    report["life"] = check("life", lambda: changes((t, f["LIFE"][0]) for t, f in frames.items())[:10])
    if plan and plan["ticks"] != len(frames):
        errors["budget"] = f"Incomplete frame budget: {len(frames)} of {plan['ticks']} usable"
    pilot = Pilot(plan["pilot"], plan["lead"], revision=plan["test"]) if plan else Pilot()
    commands = check("pilot", lambda: {t: pilot.command(t, f) for t, f in frames.items()})
    report.update(pilot=pilot.seat, revision=pilot.revision, planned_jumps=pilot.jumps, walk=pilot.walk)
    if pilot.revision == REVISION:
        report["planned_return_jump"] = pilot.return_jump
    path = check("layout", layout)
    evidence = None
    if traces and path:
        local = frames
        if len(traces) > 1 and "host" not in errors:
            stop = next((t for t, f in frames.items() if f["LIFE"][0] == "15"), len(frames))
            local = {t: f for t, f in frames.items() if t < stop+90}
        evidence = check("native", native, traces[0], local, path, report,
                         movie=bool(plan and "finish_watch" in plan))
    sockets = [(i, f"p{i}", False) for i in SEATS]
    if pilot.seat == 2:
        sockets.append((1, "p1-return", True))
    if "host" in errors:
        if plan and commands:
            counts = report["diagnostic_timed_inputs"] = {}
            for seat, name, returning in sockets:
                stop = min(plan["ticks"], len(frames)+1)
                if pilot.seat == 2 and name == "p1":
                    stop = min(stop, DROP)
                counts[name] = check(name, timed_replay, root/f"{name}.log", seat, commands,
                                     stop, returning)
        return report
    epochs = check("ownership", ownership, root, frames, pilot.seat, report)
    if not plan or not epochs or not commands:
        return report
    sent = {}
    for seat, name, returning in sockets:
        sent.update(check(name, peer_check, folder/f"{name}.log", seat, frames, epochs,
                          commands, returning) or {})
    if evidence:
        calls, hero, reflex = evidence
        contacts = check("support", support, traces[0], frames, hero, reflex, report)
        if contacts:
            check("movie", movie_lifecycle, frames, report, calls, hero, reflex)
        check("physical", physical, frames, report, ride_only=not contacts)
        check("challenge", challenge, frames, pilot, calls, report)
        check("delivery", delivery, folder, frames, epochs, sent, report)
        if "support" not in errors:
            check("walk", recovery_walk, frames, pilot, report)
            check("movement", movement, traces[0], frames, report)
            if strict and steps and "movement" not in errors:
                report["ski_journal"] = check("ski_journal", ski_journal.verify,
                                              steps, frames, epochs, report, contacts)
    if "shared_movie" in plan and (plan["shared_movie"] != 46 or not report.get("movie_scene")):
        errors["shared_movie"] = "Missing shared Ski_60 #46 playback"
    if strict and not report.get("ski_journal"):
        errors.setdefault("ski_journal", "Missing independent recovery evidence for SKI1")
    report["passed"] = not errors
    return report


def audit(folder, *, journal=False):
    result = inspect(folder, journal=journal)
    require(result["passed"], json.dumps(result["errors"]))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = cli.add_mutually_exclusive_group(required=True)
    source.add_argument("--layout", action="store_true")
    source.add_argument("--record", action="store_true")
    source.add_argument("--capture", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--pilot", type=int, choices=(1, 2))
    cli.add_argument("--lead", type=int)
    cli.add_argument("--ski-journal", action="store_true",
                     help="Require native SKI1 identity, floor and refresh proof; enable it on record")
    args = cli.parse_args()
    if not args.record and any(x is not None for x in (args.ticks, args.pilot, args.lead)):
        cli.error("--ticks, --pilot and --lead require --record")
    if args.layout:
        if args.ski_journal:
            cli.error("--ski-journal requires --record or --capture")
        print(f"Verified {len(layout())} PC Ski_60 waypoints, bit 4, jump and I14 handback to {TARGET}")
    else:
        folder = args.capture or record(TICKS if args.ticks is None else args.ticks,
                                        args.pilot or 1, DEFAULT_LEAD if args.lead is None else args.lead,
                                        journal=args.ski_journal)
        result = inspect(folder, journal=args.ski_journal)
        print(json.dumps(result, indent=2))
        if not result["passed"]:
            raise SystemExit(1)
