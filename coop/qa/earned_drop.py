"""Learn_30 #24 from the earned hub selection. Only --arrival starts a host.

python -B -m qa.earned_drop --geometry
python -B -m qa.earned_drop --prefix buildlogs/evidence/learn30-gate-sirot5z9
python -B -m qa.earned_drop --audit buildlogs/evidence/earned-drop-...
"""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import struct
import tempfile
from unittest.mock import patch

from abilities.early_route import FIRE, UP
from net import checkpoints as cp, host, progress
from qa import cage_drop_live as drop, hub_destination as hub, learn30_exit as transport
from qa import learn30_gate_route as gate, learn30_route as route, learn31_lake, learn31_route, marker_receipt
from qa.astro_route import add, cross, dot, sub
from qa.cage_profiles import LEVELS
from qa.checkpoint_live import world_fields
from qa.controls_live import Frame, IDLE, ROOT, check
from qa.first_cage import cage_readers, verify_cage_rules
from qa.grapple_script import read_level
from qa.mask_profiles import levels
from qa.parallel_live import HOST, host_hash
from qa.progress_events import FLAGS, WORDS
from qa.projectile_heading import MODEL, bearing, facing
from qa.switch_live import rows
from world.cage_lum_profiles import declared
from world.lum_inventory import Script, actors, cage_child, stage_range


MAP, LEVEL = "Learn_30", route.LEVEL
CAGE = (-141.18135, 178.22102, 29.23454)
CENTER = add(CAGE, (0, 0, -1), 1)
RESCUE, DROP = 1 << (843-833), 1 << (12-1)
REVISION = 1
# From the westbound #23 return, stay on the upper fork rather than
# turning north to #49. Targets are on the top of IPO 0x32b38.
FORK = (-105.6, 216.1)
BRANCH = (
    ("fork", -114.1, 217.8), ("elbow", -122.3, 215.9),
    ("bend", -128.1, 209.3), ("straight", -129.8, 200),
    ("foot", -130.5, 196), ("slope", -133.6, 187.8),
    ("turn", -139.9, 184.65),
)


def triangles(data, ptr, ipo):
    """Physical collide set +12, not the render mesh."""
    mesh = ptr(ptr(ptr(ptr(ipo+4))+4)+12)
    n, m = struct.unpack_from("<HH", data, mesh+44)
    check(data[ptr(mesh+16):ptr(mesh+16)+2*m] == b"\1\0"*m, "Unexpected ZDR primitive")
    vertices = [struct.unpack_from("<3f", data, ptr(mesh)+12*i) for i in range(n)]
    for i in range(m):
        elem = ptr(ptr(mesh+20)+4*i)
        count, = struct.unpack_from("<H", data, elem+4)
        for j in range(count):
            ids = struct.unpack_from("<3H", data, ptr(elem+8)+6*j)
            yield (elem, j), tuple(vertices[k] for k in ids), struct.unpack_from("<3f", data, ptr(elem+16)+12*j)


def intersections(faces, start, end):
    """Two-sided segment test. Return distance from start and decoded face."""
    delta = sub(end, start)
    for identity, (a, b, c), normal in faces:
        den = dot(normal, delta)
        if abs(den) < 1e-7:
            continue
        t = dot(normal, sub(a, start))/den
        if 0 <= t <= 1:
            point = add(start, delta, t)
            if all(dot(cross(sub(y, x), sub(point, x)), normal) >= -1e-4
                   for x, y in ((a, b), (b, c), (c, a))):
                yield math.dist(start, point), identity, point


def retail():
    name = "Learn_30/Learn_30.sna"
    data = read_level(levels(), name, {name: LEVELS[MAP]})
    w, p = cage_readers(data)
    roster, labels = actors(data)
    by_id = {a.uid: a for a in roster}
    actor = by_id[24]
    script = Script(data, actor)
    script.layout("ARG_CageLums")
    verify_cage_rules(data, w, p, script.table)
    child = cage_child(script, roster, labels)
    profile = (MAP, 24, actor.family, actor.model, w(actor.std+20), w(script.buf),
               child, w(script.buf+16), w(script.buf+12))
    check(profile == (MAP, 24, 17, 22, 2, 843, 10, 12, 1) and profile in declared()
          and stage_range(data) == (1, 50) and struct.unpack_from("<f", data, script.buf+20) == (25.,),
          "Changed generator or stage")
    so = p(actor.std+12)
    zones = p(p(p(so+4)+20)+4)
    geo = p(p(zones)+4)
    check(math.dist(struct.unpack_from("<3f", data, p(so+36)+4), CAGE) < .00001
          and struct.unpack_from("<3f", data, p(geo)) == (0, 0, -1)
          and struct.unpack_from("<f", data, p(p(p(geo+20)))) == (1.5,), "Changed cage ZDE")
    sectors = {i: p(p(p(p(by_id[i].std+12)+4)+32)) for i in (23, 24, 32, 52)}
    sector = sectors[24]
    cursor = head = p(sector+4)+48
    links = []
    for _ in range(w(head+8)):
        node = p(cursor)
        links.append(p(node))
        cursor = node+4
    check(sector == sectors[23] == p(0x32b38+28) == 0x318f0 and sectors[32] in links
          and sectors[52] not in links, "Unexpected collision sectors")
    # All static ZDRs whose bounds overlap the shot box (including a
    # graphics neighbor). Include the walls even when facing away.
    faces = [f for ipo in (0x32b38, 0x31f08, 0x37458) for f in triangles(data, p, ipo)]
    return faces, links


def floor(faces, x, y):
    tops = (f for f in faces if 0x5e1cc <= f[0][0] <= 0x5fba4 and f[2][2] > .75)
    hits = intersections(tops, (x, y, 35), (x, y, 7))
    return min(hits)[1:]


def geometry():
    faces, links = retail()
    strips = []
    previous = None
    a = FORK
    for _, x, y in BRANCH:
        delta = sub((x, y), a)
        steps = math.ceil(math.hypot(*delta)*10)
        for i in range(steps+1):
            (element, face), pt = floor(faces, *add(a, delta, i/steps))
            check(previous is None or math.dist(previous, pt) < .15, "Branch discontinuity")
            previous = pt
            label = f"{element:#x}:{face}"
            if not strips or strips[-1] != label:
                strips.append(label)
        a = x, y
    # P1's standing shot against #32 in sirot5z9 travels at Z +1.64.
    # Test both a horizontal south shot and the direct line to the ZDE.
    start = add(previous, (0, 0, 1), 1.64)
    south = start[0], CENTER[1], start[2]
    check(not any(intersections(faces, start, CENTER)) and not any(intersections(faces, start, south))
          and math.dist(south, CENTER) < 2.7, "Blocked firing line")
    return dict(sector="0x318f0", collision_links=list(map(hex, links)), support=strips, turn=previous,
                bearing=bearing(start, CENTER), horizontal_miss=math.dist(south, CENTER),
                target_distance=math.dist(previous, CENTER), complete=False)


def lined_up(pos, yaw):
    x, y, z = pos
    if not (-140.5 <= x <= -139.35 and 183.6 <= y <= 185.35 and 24.35 <= z <= 25.3 and 249 <= yaw <= 272):
        return False
    # The west edge of this lane runs into 0x534c8:107 before the cage.
    dx = (CENTER[1]-y)/math.tan(math.radians(yaw))
    return (x+dx*.5 > -140.94 and math.hypot(x+dx-CENTER[0], z+1.64-CENTER[2]) < 2.5)


class Pilot(gate.Pilot):
    """Same mushroom, nine crossings and switch. Branch only on earned 956."""
    def __init__(self):
        super().__init__(1, revision=3)
        self.branch = self.awake = self.rescue = self.contact = None
        self.hp = None
        self.reached = {}
        self.pulses = []

    def observe(self, row, world):
        cells, t = row["cells"], row["tick"]
        self.key = bool(cells[gate.CELL] & gate.MASK)
        self.hp = None
        for entry in world[4:]:
            if entry.startswith(b"24,"):
                item = entry.split(b",")
                check(item[1:3] == [b"Cage", b"ARG_CageLums"]
                      and math.dist(tuple(map(float, item[6:9])), CAGE) < .002, "Changed #24")
                if int(item[3]) & 5 == 4:
                    self.hp = int(item[4])
                    if self.hp:
                        self.awake = self.awake or t
        if cells[26] & RESCUE:
            check(self.pulses, "Unexpected rescue before FIRE")
            self.rescue = self.rescue or t
        if cells[0] & DROP:
            check(self.rescue and self.rescue < t, "Unexpected key 12")
            self.contact = self.contact or t

    def step(self, level, frame, free, poses):
        check(level == LEVEL and not self.stop, "Unexpected map or frames after stop")
        if self.branch and not free:
            self.stop = "locked"
            return IDLE
        return super().step(frame, free, poses)

    def return_step(self, frame, pos):
        t = frame.tick
        if not self.branch:
            if self.waypoint < 2 or math.dist(pos[:2], FORK) >= 1.4:
                return super().return_step(frame, pos)
            self.branch = t
        if self.contact:
            if t-self.contact >= drop.TAIL and frame.held == IDLE:
                self.stop = "observation_end"
            return IDLE
        if self.rescue:
            # d6=25: give the generated child time to approach on its own.
            if t-self.rescue > 480:
                self.stop = "no_glum"
            return IDLE
        if len(self.reached) < len(BRANCH):
            name, x, y = BRANCH[len(self.reached)]
            begin = next(reversed(self.reached.values()), self.branch)
            if pos[2] < 7 or t-begin > 240:
                self.stop = "blocked_"+name
                return IDLE
            if math.dist(pos[:2], (x, y)) > (.66 if name == "turn" else .95):
                return self.command(route.steer(pos, (x, y)))
            self.reached[name] = t
            return self.return_step(frame, pos)
        yaw = facing(frame.yaw[0])
        if self.pulses:
            age = t-self.pulses[-1]
            if age < 8:
                return self.command(FIRE)
            if age < 65:
                return IDLE
            if len(self.pulses) >= 4:
                self.stop = "no_break"
                return IDLE
        if t-self.reached["turn"] > 420 or pos[1] < 183.6 or pos[0] < -140.5:
            self.stop = "lost_lane"
            return IDLE
        if yaw < 249 or (yaw < 265 and not lined_up(pos, yaw)):
            return self.command(UP)
        if self.hp in (1, 2) and lined_up(pos, yaw):
            self.pulses.append(t)
            return self.command(FIRE)
        return IDLE

    def snapshot(self):
        return dict(stop=self.stop, shared_ticks=len(self.frames), awake=self.awake, key956=self.opened,
                    branch=self.branch, reached=self.reached, pulses=self.pulses, rescue_bit=self.rescue,
                    drop_bit=self.contact, last_xyz=self.frames[-1].xyz[0] if self.frames else None)


def prefix(folder):
    """Stop at the first changed decision. Never replay the old outcome as a new one."""
    proof = gate.audit(folder)
    check(proof["complete"] and proof["seat"] == proof["recipient"] == 1, "Expected earned P1 gate")
    pilot, old = Pilot(), gate.Pilot(1, revision=3)
    path, = folder.glob("*.trace")
    world, = folder.glob("session-*.world.log")
    clock = hub.clocks([path], 1, proof["shared_ticks"], 0, hub.ONWARD)
    support = learn31_route.native_support(path, 1, max(clock.values()))
    writes = gate.writes(folder, 1)
    heads = transport.headings(path, LEVEL, clock)
    with world.open("rb") as stream, (folder/"frames.jsonl").open() as peers:
        native = hub.host_frames(stream, 1, proof["shared_ticks"])
        commands = {}
        for row in map(json.loads, peers):
            t = row["tick"]
            parts = next(native)
            check(list(map(float, parts[b"STATE"][:3])) == row["xyz"][0]
                  and list(map(int, parts[b"KEYS"][:4])) == row["held"], "Unbound gate pose")
            pilot.observe(row, parts[b"WORLD"])
            old.key = pilot.key
            frame = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
            args = frame, not row["scene"] and not row["gate"], row["pose"]
            before, after = old.step(*args), pilot.step(row["level"], *args)
            if before != after:
                owner, seq = map(int, parts[b"SAMPLES"][:2])
                check(pilot.branch and pilot.awake and clock[t] in support and pilot.key
                      and (1, frame.held[0], owner, seq) in heads[t]
                      and all(any(commands.get(i) == mask for i in range(stamp-11, stamp+1))
                              for stamp, mask in writes.values() if stamp < t),
                      "Unbound prefix or unsupported turn")
                return dict(complete=False, switch=proof["switch_tick"], changed=t, old=before, new=after,
                            **pilot.snapshot())
            commands[t] = after[0]
    raise RuntimeError("Missing turnoff")


def owned_break(path, visit, wire, samples, lease):
    events = [r for r in rows(path.with_suffix(".interaction.log")) if r[0].startswith("CAGE_")]
    # #52 can wake at the same time. It cannot supply any part of this grant.
    check(all(r[1] == MAP and (r[0] == "CAGE_RULE" and len(r) == 8 and r[3] in ("24", "52")
              or r[0] == "CAGE_GRANT" and r[3:5] == ["24", "843"]) for r in events), "Unexpected cage event")
    grants = [r for r in events if r[0] == "CAGE_GRANT"]
    check(len(grants) == 1 and len(grants[0]) == 9, "Missing unique 843 grant")
    grant = grants[0]
    award = int(grant[2])
    edges = [(t, key[5:]) for _, t, key in visit["rows"] if key[1:5] == (24, 17, 22, 0)]
    breaks = [(j, t, a) for j, (t, (a, b)) in enumerate(edges) if a in (2, 5) and b == 3]
    check(len(breaks) == 1, "Missing unique #24 break")
    j, hit, prior = breaks[0]
    check(hit in wire and award in wire and j+1 < len(edges) and edges[j+1][1] == (3, 7)
          and hit <= edges[j+1][0] <= award and any(r[:5] == ["CAGE_RULE", MAP, str(hit), "24", str(prior)]
          and r[6] == "1" for r in events), "Unowned break or missing I7")
    impacts = [r for r in rows(path.with_suffix(".impact.log")) if r[3:6] == ["24", "17", "22"]
               and r[6] in ("CWRITE", "CREAD") and 0 <= hit-int(r[2]) <= 4]
    check([r[6] for r in impacts[-2:]] == ["CWRITE", "CREAD"] and int(impacts[-1][2]) == hit
          and all(r[:2] == ["IMPACT", MAP] and r[7:] == ["10", "1", "1"] for r in impacts[-2:]),
          "Missing P1 collider write/read")
    write = int(impacts[-2][2])
    shots = [r for r in rows(path.parent/"shot.log") if r[:2] == ["SHOT", MAP]]
    owner = ["1", str(lease), "1"]
    releases = [r for r in shots if r[2:4] == [str(write), "RELEASE"] and r[7:10] == owner]
    check(len(releases) == 1, "Missing leased projectile release")
    release = releases[0]
    alloc, end = [r for r in shots if r[4:6] == release[4:6]]
    launch = int(alloc[2])
    check(alloc[3] == "ALLOC" and alloc[7:10] == owner and tuple(alloc[10:]) == MODEL
          and end == release and launch in wire and write in wire and launch < write, "Unbound #24 projectile")
    presses = [t for local, t in wire.items() if 0 <= launch-local <= 16 and samples[t]["held"][0] & FIRE
               and not samples[t-1]["held"][0] & FIRE and math.dist(samples[t]["xyz"][0], CENTER) < 9]
    check(len(presses) == 1, "No applied FIRE edge near #24")
    return dict(fire=presses[0], launch=wire[launch], impact=wire[write], hit=wire[hit], grant=wire[award],
                delta=list(map(int, grant[5:])))


def awards(lines, wire, samples, baseline, opened, rescue, lease):
    """Rebuild the whole visit, including the fixed pickups before the turn."""
    events = {}
    previous = 0
    for r in lines:
        if r[0] in ("VAR", "TYPES"):
            continue
        if r[0] == "KEYBIT":
            check(previous, "Unbound fixed key")
            events[previous].append((r[0], list(map(int, r[1:]))))
            continue
        check(r[0] in ("YELLOW", "CONTACT", "GLUM") and r[1] == MAP and int(r[2]) in wire,
              "Unexpected credit event")
        t = wire[int(r[2])]
        check(previous <= t, "Reordered credit events")
        events.setdefault(t, []).append((r[0], list(map(int, r[3:]))))
        previous = t
    flags, cells = map(list, baseline)
    check(lease > 0 and flags[2:4] == [0, 2] and len(cells) == 45 and cells[26] == 384 and not cells[0]
          and not cells[1] & 0x3ffff and not cells[gate.CELL] & gate.MASK, "Preowned stage or rescue")
    lums = cages = 0
    yellow = -1
    contact = None
    fixed = {34: 7, 23: 8}
    for t, row in samples.items():
        if t == opened:
            cells[gate.CELL] |= gate.MASK
        if t == rescue["grant"]:
            check(rescue["delta"] == [cells[26], cells[26] | RESCUE, 2, 3], "Wrong native 843 delta")
            cells[26] |= RESCUE
            flags[3] += 1
        pending = events.get(t, [])
        while pending:
            tag, fields = pending.pop(0)
            left = 50-flags[2]
            if tag == "YELLOW":
                actor = fields[0]
                check(actor in fixed and fields == [actor, 3, left, left-1] and t < rescue["fire"]
                      and len(pending) >= 2, "Unbound fixed yellow")
                key = fixed.pop(actor)
                word = cells[0] | (1 << (key-1))
                lums += 1
                yellow = max(0, yellow)+1
                check(pending.pop(0) == ("CONTACT", [actor, 1, 1, 1, lums, cages, yellow])
                      and pending.pop(0) == ("KEYBIT", [key, 0, cells[0], word]), "Wrong fixed contact")
                cells[0] = word
                flags[2] += 1
            elif tag == "CONTACT":
                check(t >= rescue["grant"] and not cages and fields == [24, 2, 1, 1, lums, 1, yellow],
                      "Unrelated or repeated fixed cage contact")
                cages = 1
            else:
                check(tag == "GLUM" and not contact and t > rescue["grant"] and len(fields) == 13
                      and 0 < fields[2] < 2**64 and fields[:2] == [1, lease]
                      and fields[3:] == [24, 843, 12, 1, left, left-1, flags[2], flags[2]+1, lums+1, max(yellow, 0)+1],
                      "Stale, duplicate or unbound GLUM")
                flags[2] += 1
                cells[0] |= DROP
                lums, yellow = fields[-2:]
                contact = dict(tick=t, serial=fields[2], key=12, remaining=left-1, lums=lums, yellow=yellow)
        check(row["flags"] == flags and row["cells"] == cells and row["credit"] == [lums, cages, yellow],
              f"Unmatched World or CREDIT at {t}")
    check(contact and max(samples)-contact["tick"] >= drop.TAIL, "Missing sustained GLUM")
    return contact


def physical(lines, samples, rescue, contact):
    # Pool serials and GLUM serials are independent. Require a physical
    # birth at this cage during I3 and retirement by P1 on the GLUM tick.
    with patch.object(drop, "CAGE", CAGE):
        drop.physical(lines, samples, rescue, [contact], 1)


def replay(folder, path, clock, samples, limit):
    writes = transport.writes(folder, samples)
    check(all(seat == 1 for seat, _ in writes), "Competing writer")
    heads = transport.headings(path, LEVEL, clock)
    axes = set()
    pilot = Pilot()
    owners = switch = None
    applied = 0
    world, = folder.glob("session-*.world.log")
    # Reuse the four-peer verifier that accepts changes to the cage ordinal.
    with world.open("rb") as stream, patch.object(learn31_route, "LEVEL", LEVEL):
        native = hub.host_frames(stream, 1, max(samples))
        for t, row in samples.items():
            parts = next(native, None)
            check(parts, "Missing host WORLD")
            frame, free, owners, seq = learn31_route.host_frame(row, parts, owners, writes, 0)
            if frame.held[0]:
                check(seq >= applied, "Replayed input")
                applied = seq
                if (1, frame.held[0], owners[0], seq) in heads.get(t, ()):
                    axes.add(t)
            if pilot.started:
                check(math.dist(pilot.frames[-1].xyz[0], frame.xyz[0]) < (1 if pilot.branch else 2),
                      "Position discontinuity")
            button, = (a.split(b",") for a in parts[b"WORLD"][4:] if a.startswith(b"32,"))
            check(button[1:3] == [b"interrupteur", b"OLD_interrupteu"] and button[9] in (b"1", b"3"),
                  "Wrong switch")
            if button[9] == b"3":
                switch = switch or t
            pilot.observe(row, parts[b"WORLD"])
            command = pilot.step(row["level"], frame, free, row["pose"])
            if t == limit and not pilot.stop:
                pilot.stop, command = "limit", IDLE
            check(list(command) == row["sent"], f"Wrong pilot command at {t}")
    check(pilot.stop, "Truncated visit")
    return pilot, owners, axes, switch


def generations(folder, path, samples, pilot):
    """The native CAGE capture replaces #47 before the generated Lum is taken."""
    slot = progress.Progress.for_campaign(folder/"campaign.json", 5)
    prior = progress._load(slot.backup, MAP)
    current = slot.candidate(MAP, 0xffffffff)
    check(prior and current and current == slot._earned_record(MAP)
          and current[3] == slot.path.read_bytes() and current[0] == pilot.rescue < pilot.contact
          and current[1] == (folder/"checkpoint.txt").read_bytes()
          and current[2] == (folder/"checkpoint-state.bin").read_bytes(), "Missing sealed rescue or marker")
    check((folder/"checkpoint.log").read_text().splitlines() == [
        "ENTRY Learn_30 PLAYER", "CAPTURE "+prior[1].decode().strip()+" OVERLAP",
        "CAPTURE "+current[1].decode().strip()+" CAGE"], "Unexpected checkpoint activity")
    check([r for r in rows(path.with_suffix(".life.log")) if r[0] == "RESCUE_SAVE"] ==
          [["RESCUE_SAVE", str(pilot.rescue), "CAGE", str(pilot.rescue), MAP, "24", "843"]],
          "Missing unique native #24 rescue save")
    for (tick, _, state, _), actors, keys in (
            (prior, (34,), {840, 841}), (current, (34, 23), {840, 841, 843})):
        fields = world_fields(state)
        frame = samples[tick]
        check(cp.registered_awards(state) == keys and
              cp.weighted_items(state) == {((actor, 9, 21), 1) for actor in actors} and
              list(cp.HEADER.unpack_from(state)[3:6]) == frame["credit"] and
              all([int.from_bytes(fields[k][-1], "little") for k in group] == frame[name]
                  for name, group in (("flags", FLAGS), ("cells", WORDS))),
              "Checkpoint ownership or counters differ from live frame")
    check(list(map(float, current[1].split()[3:])) == sum(samples[pilot.rescue]["xyz"], []),
          "Wrong rescue placement")
    return marker_receipt.verify(folder, generation=prior[1:3])


def traversal(folder, path, visit, clock, pilot, axes, switch, lease, samples):
    launch = route.analyze(folder, pilot, gate_activity=True)
    check(launch["outcome"] == "native_launch" and launch["recipient"] == 1 and launch["landing"]
          and pilot.move and pilot.passed and pilot.approach and pilot.grab and pilot.floor
          and pilot.crossing == len(gate.CROSSINGS) and pilot.upper and switch and pilot.opened
          and launch["response_tick"] < pilot.grab < pilot.floor < pilot.upper <= switch < pilot.opened < pilot.branch,
          "Missing mushroom, crossings or upper switch")
    marker = generations(folder, path, samples, pilot)
    check(marker["registered_world"] and marker["level"] == MAP and marker["mask"] == 15
          and pilot.floor < marker["checkpoint"] <= pilot.upper
          and marker["trigger"] == dict(actor=47, seat=1, after_restore=False), "Wrong marker 47")
    owned = gate.owned_hit(folder, path, clock, pilot.frames, 1, lease, switch)
    check(any(clock[switch] <= local <= clock[pilot.opened] and key[1:] == (31, 17, 24, 0, 2, 4)
              for _, local, key in visit["rows"]), "Missing grille activation")
    support = learn31_route.native_support(path, 1, max(clock.values()))
    ground = {t for t, local in clock.items() if local in support}
    start = pilot.branch
    counts = {}
    for name, *_ in BRANCH:
        end = pilot.reached[name]
        counts[name] = sum(t in axes and t in ground and
                           math.dist(pilot.frames[t-1].xyz[0], pilot.frames[t-2].xyz[0]) > .01
                           for t in range(start+1, end+1))
        check(counts[name] >= 5 and end in ground, "No supported travel to "+name)
        start = end
    check(pilot.branch in ground and pilot.pulses and pilot.awake and pilot.awake <= pilot.pulses[0]
          and all(t in ground for t in pilot.pulses)
          and all(t in ground and pilot.frames[t-1].held == IDLE
                  for t in range(pilot.contact+1, pilot.contact+drop.TAIL+1)), "Unsupported aim or tail")
    return dict(marker47=marker["checkpoint"], switch=owned, driven=counts)


def verify_entry(source, start):
    game, entry, _, record = hub.saved(source)
    check(not record and game.level == MAP and game.previous == "Mapmonde" and game.revision == 5
          and game.visited == ("Jail_10", "Jail_20", "Learn_10", "Mapmonde", MAP)
          and start["base"] == 0 and start["receipt"] == "ENTRY Learn_30 PLAYER"
          and start["selection"]["forward_progress"] and not start["selection"]["synthetic"]
          and start["selection"]["earned"] and start["files"] == route.hashes(source),
          "Expected fresh earned Learn_30 selection")
    fields = world_fields(entry)
    return tuple([int.from_bytes(fields[k][-1], "little") for k in group] for group in (FLAGS, WORDS))


def analyze(folder, start):
    source = folder.parent/start["source"]
    baseline = verify_entry(source, start)
    gate.verify_start(folder, start, source, checkpoint_rescues=(843,) if
                      any(line.endswith(" CAGE") for line in (folder/"checkpoint.log").read_text().splitlines()) else ())
    check(not any((folder/f).exists() for f in ("restore.txt", "world.txt", "life.log", "transition.tmp",
              "checkpoint-final.log", "exit-proof.txt", "initial/restore.txt", "initial/checkpoint.txt"))
          and (folder/"initial/checkpoint-state.entry").read_bytes() == (folder/"checkpoint-state.entry").read_bytes(),
          "Unexpected placement, restore or changed native entry")
    samples = {}
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), 1):
            check(row["tick"] == t <= start["limit"], "Missing or excess shared frames")
            samples[t] = row
    check(samples, "Missing shared frames")
    paths, (visit,) = hub.visits(folder, hub.ONWARD, restart=True)
    path, = paths
    clock = hub.clocks(paths, 1, max(samples), 0, hub.ONWARD)
    wire = {v: k for k, v in clock.items()}
    pilot, owners, axes, switch = replay(folder, path, clock, samples, start["limit"])
    result = dict(complete=False, owners=owners, **pilot.snapshot())
    if pilot.stop != "observation_end" or not pilot.contact:
        return result
    course = traversal(folder, path, visit, clock, pilot, axes, switch, owners[0], samples)
    rescue = owned_break(path, visit, wire, samples, owners[0])
    check(rescue["grant"] == pilot.rescue and any(0 < rescue["fire"]-t <= 12 for t in pilot.pulses),
          "Unbound firing pulse or rescue")
    contact = awards(rows(path.with_suffix(".credit.log")), wire, samples, baseline, pilot.opened, rescue, owners[0])
    check(contact["tick"] == pilot.contact, "Wrong GLUM tick")
    physical(rows(path.with_suffix(".pool.log")), samples, rescue, contact)
    result.update(complete=True, course=course, rescue=rescue, contact=contact)
    return result


def audit(folder):
    start = json.loads((folder/"start.json").read_bytes())
    root = folder.resolve().parent
    earned = start["selection"]["earned"]
    check(folder.name.startswith("earned-drop-") and not list(folder.glob("DIAGNOSTIC-*"))
          and start["mode"] == "earned" and start["seat"] == 1 and start["revision"] == REVISION
          and type(start["limit"]) is int and 120 <= start["limit"] <= 8000 and not earned["first_cage"],
          "Invalid #24 manifest")
    paths = [root/name for name in (start["source"], start["hub"], earned["checkpoint"])]
    check(all(p.resolve().parent == root and p.parent == root and not list(p.glob("DIAGNOSTIC-*"))
              for p in paths), "Expected sibling evidence")
    check(start["selection"] == hub.audit(paths[0], paths[1], checkpoint=paths[2]), "Changed selection proof")
    return analyze(folder, start)


async def attempt(folder, start, pilot):
    trace, common = host.engine_trace, transport.common

    def launch(env, box, level, *params):
        check(level == MAP and env.get("OSO_CAMPAIGN") == "1" and "OSO_TICK_BASE" not in env
              and not (box/"restore.txt").exists() and host_hash(box/"checkpoint-state.entry") == start["entry_sha256"],
              "Not the fresh campaign arrival")
        env.update(OSO_AI_WATCH=route.ai_watch(1, 17, 24, 31, 32, 47, 52),
                   OSO_SHOT_LOG=str(folder/"shot.log"))
        return trace(env, box, level, *params)

    def agreed(peers, tick):
        row, frame = common(peers, tick)
        pilot.observe(row, peers[0].client.world.pop(tick))
        return row, frame

    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", launch), \
            patch.object(transport, "common", agreed), patch.object(route, "Guest", learn31_lake.LakeGuest):
        await transport.attempt(folder, start, pilot)


async def record(args):
    root = (ROOT/"buildlogs/evidence").resolve()
    check(all(p.resolve().parent == root and not list(p.glob("DIAGNOSTIC-*"))
              for p in (args.arrival, args.hub, args.earned_from)), "Use sibling earned evidence")
    folder = Path(tempfile.mkdtemp(prefix="earned-drop-", dir=root))
    print("Evidence", folder, flush=True)
    pilot, result = Pilot(), dict(complete=False)
    try:
        start = route.stage(args, folder)
        verify_entry(args.arrival, start)
        start.update(seat=1, revision=REVISION, limit=args.limit, host_sha256=host_hash(HOST))
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        await attempt(folder, start, pilot)
        check(host_hash(HOST) == start["host_sha256"], "Changed host")
        result.update(analyze(folder, start))
        check(result["complete"], "Incomplete #24 drop")
    except BaseException as exc:
        result.update(pilot.snapshot(), complete=False, error=repr(exc))
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--geometry", action="store_true")
    mode.add_argument("--prefix", type=Path)
    mode.add_argument("--audit", type=Path)
    mode.add_argument("--arrival", type=Path, help="Record a fresh earned Learn_30 attempt")
    cli.add_argument("--hub", type=Path)
    cli.add_argument("--earned-from", type=Path)
    cli.add_argument("--limit", type=int)
    cli.set_defaults(direct=False, first_cage=None)
    args = cli.parse_args(argv)
    if args.arrival:
        if not (args.hub and args.earned_from):
            cli.error("--arrival requires --hub and --earned-from")
        args.limit = 6200 if args.limit is None else args.limit
        if not 120 <= args.limit <= 8000:
            cli.error("--limit must be in 120..8000")
    elif args.hub or args.earned_from or args.limit is not None:
        cli.error("Offline checks use the recorded sources and controls")
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.arrival:
        asyncio.run(record(args))
    else:
        result = geometry() if args.geometry else prefix(args.prefix) if args.prefix else audit(args.audit)
        print(json.dumps(result, indent=2, allow_nan=False))
        if args.audit and not result["complete"]:
            raise SystemExit(1)
