"""Four-seat Learn_31 #38 bank approach to cage #53 (blocked by retail geometry).

python -B -m qa.cage_drop_live --audit buildlogs/evidence/cage-drop-_jx9zzil --diagnose

--checkpoint reproduces the historical bank experiment on a private copy.
See buildlogs/t69-cage.md for the return-side route. A rescue alone is incomplete.
"""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import tempfile
from unittest.mock import patch

from abilities.early_route import DOWN, FIRE, JUMP, LEFT
from net import checkpoints as cp, host
from qa import hub_destination as hub, learn30_exit as transport, learn30_route as route
from qa import learn31_route as forest, learn31_lake as lake
from qa.checkpoint_live import verify_restore, world_fields
from qa.controls_live import IDLE, ROOT, check
from qa.parallel_live import HOST, host_hash
from qa.progress_events import FLAGS, WORDS
from qa.projectile_heading import MODEL, bearing, error, facing, trajectories
from qa.switch_live import rows


MAP, LEVEL = forest.MAP, forest.LEVEL
CAGE = (-173.798, 511.578, 20.5795)
# Learn_31.sna: #53's ZDE is one unit below its origin. The lake-side
# IPO 0x28738 has its own ZDR, independent of the visible recess.
CAGE_ZDE = (-173.79773, 511.57773, 19.57951)
WALL = ((-178.314117, 509.049957, 15.220168), (-169.570465, 509.466522, 15.133292),
        (-179.423157, 504.657684, 30.950199))  # 0x44e00 face 1: 3, 1, 4
NORMAL = (.04323965, -.96304142, -.26586002)
RESCUE = 1 << (844-1-26*32)
DROPS = {9: 0x100, 10: 0x200}
# Revision 1 (unversioned manifests) aimed below the opening.
RUN = (-176.4, 500.5)
LEDGE = (-174.1, 509.75)
REVISION = 3
LINEUP = (-180.5, 496.4)
NEAR_LINEUP = (-180.5, 498.5)
RUNUP = (-182.45, 500.25)
FOCUS = 64
TAIL = 45


def cage_hp(world):
    actors = [item.split(b",") for item in world[4:] if item.startswith(b"53,")]
    if not actors:
        return None
    actor, = actors
    check(actor[1:3] == [b"Cage", b"ARG_CageLums"]
          and math.dist(tuple(map(float, actor[6:9])), CAGE) < .002, "Changed #53 identity")
    # WORLD reports misc flags and HP, not the AI rule. An initialized
    # cage can be at one HP after the first shot (including flags 14).
    return int(actor[4]) if int(actor[3]) & 0x85 == 4 else None


def bank_gap(pos):
    # Signed perpendicular distance inside 0x48e94:15 -> 4. The bank
    # continues northwest for nine units beyond the old jump target.
    return .614*(-175.516-pos[0]) + .789*(500.647-pos[1])


def sight_line(pos, yaw):
    """Historical XY alignment only. The apparent opening is behind the lake wall."""
    if not 60 < yaw < 100:
        return None, False
    x, y, _ = pos
    slope = 1/math.tan(math.radians(yaw))
    miss = CAGE[0]-(x+(CAGE[1]-y)*slope)
    return miss, abs(miss) <= .85 and -175.55 < x+(508.9-y)*slope < -172.7


class Pilot:
    def __init__(self, seat, revision=REVISION):
        check(type(revision) is int and revision in (1, 2, REVISION), "Unknown cage pilot revision")
        self.revision = revision
        self.index = self.i = seat-1
        self.ready = self.count = 0
        self.stop = self.started = self.previous = self.closest = None
        self.request = self.jump = self.fire = None
        self.rescue = self.contact = None
        self.drop_mask = 0
        self.cells = None
        self.shots = []
        self.phase = "legacy" if revision == 1 else "lineup"
        self.lineup = LINEUP
        self.turn = -177.15
        self.lead = 4
        self.jumps = {}
        self.hp = self.awake = self.damaged = None
        self.still = 0
        self.last = {}

    def snapshot(self):
        return dict(stop=self.stop, shared_ticks=self.count, closest=self.closest, last_xyz=self.previous,
                    shots_requested=self.shots, rescue_bit=self.rescue, drop_bit=self.contact,
                    phase=self.phase, awake=self.awake, damaged=self.damaged, jumps=self.jumps, **self.last)

    def observe(self, row, world):
        self.cells = row["cells"]
        self.hp = cage_hp(world)
        if self.hp:
            self.awake = self.awake or row["tick"]
            if self.hp == 1:
                self.damaged = self.damaged or row["tick"]

    def targetable(self):
        # Active, pre-I1 #53 has zero HP. Waiting for I1 before moving the
        # camera stalled both r19 runs. Never probe a missing/inactive cage
        # or treat zero after positive HP as permission for another shot.
        return bool(self.hp) or (self.revision >= 3 and self.hp == 0 and self.awake is None)

    def aligned(self, pos, yaw):
        if error(yaw, bearing(pos, CAGE)) >= 5:
            return False
        return self.revision == 2 or (math.dist(pos, CAGE) < 16 and sight_line(pos, yaw)[1])

    def step(self, level, frame, free, poses):
        check(level == LEVEL and not self.stop, "Unexpected visit or frames after stop")
        t, i = frame.tick, self.i
        pos = frame.xyz[i]
        self.last = dict(last_tick=t, last_clip=poses[i] >> 16, last_yaw=frame.yaw[i], last_held=frame.held)
        self.count += 1
        distance = math.dist(pos, CAGE)
        if self.closest is None or distance < self.closest:
            self.closest = distance
        travel = math.dist(pos, self.previous) if self.previous else None
        if travel is not None and travel >= 2:
            self.stop = "discontinuity"
        self.previous = pos
        if not free or pos[2] < 9:
            self.stop = "lost_control" if not free else "missed_ledge"
        if self.stop:
            return IDLE
        if self.cells[26] & RESCUE:
            self.rescue = self.rescue or t
        if self.cells[0] & 0x300 != self.drop_mask:
            self.drop_mask = self.cells[0] & 0x300
            self.contact = t
        if self.contact:
            if t-self.contact >= TAIL and frame.held == IDLE:
                self.stop = "observation_end"
            return IDLE
        clip = poses[i] >> 16
        if not self.started:
            self.ready = self.ready+1 if clip in forest.GROUND and frame.held == IDLE else 0
            if self.ready < hub.SETTLE:
                return IDLE
            self.started = t
        if self.revision == 1:
            mask = self.legacy(frame, pos, clip)
        else:
            # Clip 0 alone is also a one-frame blend *in midair* (ql2n0kyp
            # 2398). Re-arm only on the real bank, after braking and release.
            bank = clip in forest.GROUND and abs(pos[2]-12.372) < .12 and bank_gap(pos) > 0
            settled = bank and frame.held == IDLE and travel is not None and travel < .02
            self.still = self.still+1 if settled else 0
            mask = self.navigate(frame, pos, bank)
        return tuple(mask if j == i else 0 for j in range(4))

    def navigate(self, frame, pos, bank):
        x, y, _ = pos
        # A delayed grant can arrive after the shot's landing and re-arm.
        if self.revision >= 3 and self.rescue and self.phase in ("lineup", "east", "north", "aim"):
            self.phase = "runup"
        if self.phase in ("lineup", "runup"):
            target = RUNUP if self.phase == "runup" else self.lineup
            if math.dist(pos[:2], target) > .75:
                return route.steer(pos, target)
            if self.still < 6:
                return 0
            self.phase = "run" if self.rescue else "east"
        if self.phase == "east":
            if x < self.turn:
                return LEFT
            self.phase = "north"
        if self.phase == "north":
            # Ground turns still advance during the input round trip.
            # The r19 Y floor kept DOWN on 3-5 ticks past the brake yaw.
            yaw = (facing(frame.yaw[self.i])+180) % 360-180
            if self.revision == 2:
                turning = y < 496.8 or (y < 498.2 and yaw < bearing(pos, CAGE)-self.lead)
            else:
                turning = bank_gap(pos) > 1 and yaw < bearing(pos, CAGE)-self.lead
            if turning:
                return DOWN
            self.phase = "aim"
        if self.phase == "aim":
            if self.still < 6 or (self.revision == 2 and not self.hp):
                return 0
            miss, clear = sight_line(pos, facing(frame.yaw[self.i]))
            if self.revision >= 3 and math.dist((x, y, 16.75), CAGE) >= 16:
                # Even an aligned FIRE needs a physical press within 16.
                self.lineup = NEAR_LINEUP
                self.phase = "lineup"
                return 0
            if not clear:
                if miss is not None:
                    self.lead = max(0, min(10, self.lead+miss*2))
                    self.turn = max(-177.8, min(-176.95, self.turn+miss*.3))
                self.phase = "lineup"
                return 0
            if not self.targetable():
                return 0
            self.phase = "shoot"
        if self.phase == "run":
            if not bank or bank_gap(pos) < .12:
                self.stop = "lost_runup"
                return 0
            if bank_gap(pos) > .5:
                return DOWN | LEFT
            if not frame.held[self.i] & 15:
                self.stop = "no_runup"
                return 0
            self.phase = "cross"
        return self.flight(frame, pos, self.phase == "cross")

    def flight(self, frame, pos, crossing):
        t, i = frame.tick, self.i
        if self.request is None:
            name = "drop" if crossing else f"shot{len(self.jumps)+1}"
            self.request = t
            self.jumps[name] = dict(request=t, takeoff=pos, yaw=frame.yaw[i])
            if self.revision >= 3 and not crossing:
                self.jumps[name].update(hp=self.hp, focus=self.hp == 0 and len(self.jumps) % 3 == 2)
        leap = next(reversed(self.jumps.values()))
        if self.jump is None and frame.held[i] & JUMP:
            self.jump = leap["applied"] = t
        if self.jump is None and t-self.request >= 12:
            self.stop = "jump_unapplied"
            return 0
        age = t-(self.jump or self.request)
        if age >= 17 and not frame.held[i] & JUMP:
            leap.setdefault("released", t)
        mask = JUMP if age < 17 else 0
        if crossing:
            # Clean helicopter as on cen0b547's shelf. The Z=15.2 face
            # is the underside. Close on the children above the water.
            if "released" in leap and 37 <= age < 110:
                mask |= JUMP
            return mask | route.steer(pos, CAGE)
        if age >= 72 and self.still >= 6:
            self.request = self.jump = None
            self.phase = "runup" if self.rescue else "aim"
            if not self.rescue and not self.damaged and len(self.jumps) % 3 == 0:
                if self.revision == 2:
                    self.lead = 6 if len(self.jumps) % 6 else 2
                else:
                    self.lineup = NEAR_LINEUP if self.lineup == LINEUP else LINEUP
                    self.lead = 4
                self.phase = "lineup"
            return 0
        if not self.rescue and self.targetable():
            # Revision 3 retries with focus, checking XY alignment at FIRE.
            if leap.get("focus") and age < 35:
                mask |= FOCUS
            # Both r18 opening shots allocated eight ticks after the request;
            # launch near the apex, not 11 ticks before it.
            if (27 <= age <= 31 and "released" in leap and pos[2] > 16.75 and "fire" not in leap
                    and self.aligned(pos, facing(frame.yaw[i]))):
                self.fire = leap["fire"] = t
                self.shots.append(t)
            if self.fire and t-self.fire < 8:
                mask |= FIRE
        return mask

    def legacy(self, frame, pos, clip):
        t, i = frame.tick, self.i
        if self.request is None and pos[1] < 499.95 and math.dist(pos[:2], RUN) > .85:
            return route.steer(pos, RUN)
        # Cross first, then make separate jumping shots into the opening.
        # Do not stop steering on a break: the children have their own I2.
        if self.request is None or (self.jump and t-self.jump >= 76 and clip in forest.GROUND):
            self.request, self.jump = t, None
        if self.jump is None and frame.held[i] & JUMP:
            self.jump = t
        if self.jump is None and t-self.request >= 12:
            self.stop = "jump_unapplied"
            return 0
        age = t-(self.jump or self.request)
        target = CAGE if self.rescue else LEDGE
        mask = route.steer(pos, target) if math.dist(pos[:2], target[:2]) > .6 else 0
        if age < 17 or (37 <= age < 68 and pos[1] < 508.5):
            mask |= JUMP
        aim, yaw = bearing(pos, CAGE), frame.yaw[i]
        if not self.rescue:
            if (18 <= age < 36 and yaw and aim is not None and error(facing(yaw), aim) < 24
                    and (not self.fire or t-self.fire >= 60)):
                self.fire = t
                self.shots.append(t)
            if self.fire and t-self.fire < 8:
                mask |= FIRE
        return mask


def source_proof(source):
    manifest, before = lake.source_proof(source)
    return {k: manifest[k] for k in ("source", "files", "base")}, before


def restore_log(actions, row):
    text = row.decode("ascii").strip()
    expected = [f"RESTORE {text} WIPE"]
    check(actions in (expected, [f"PREVIEW {text} WORLD", *expected]),
          "Unexpected capture, fallback or changed checkpoint preview")


def restore(folder, source, before):
    game, entry, ledger, (base, row, state, _) = before
    check(lake.restored(folder, before, None) is None, "Unexpected placement after #38")
    saved, incoming, carried, record = hub.saved(folder)
    check((folder/"campaign.json").read_bytes() == (source/"campaign.json").read_bytes()
          and (saved.snapshot, incoming, carried) == (game.snapshot, entry, ledger)
          and record and record[:3] == before[3][:3], "Changed campaign, ledger or checkpoint")
    for path in (folder, folder/"final"):
        actions = (path/"checkpoint.log").read_text().splitlines()
        restore_log(actions, row)
        applied = (path/"checkpoint-state.log").read_text().splitlines()
        check(applied == lake.applied_lines(state) and (path/"checkpoint.txt").read_bytes() == row
              and (path/"checkpoint-state.bin").read_bytes() == state
              and (path/"checkpoint-state.entry").read_bytes() == entry
              and not any((path/name).exists() for name in ("transition.txt", "exit-proof.txt",
                          "restore-previous.txt", "checkpoint-state.previous")), "Wrong generation or visit")
    _, _, _, lums, cages, yellow, count = cp.HEADER.unpack_from(state)
    verify_restore(actions, applied, row.decode().strip(), f"{game.level} {base} {count} {lums} {cages} {yellow}",
                   (source/"checkpoint-state.log").read_text().splitlines())
    fields = world_fields(state)
    values = [int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS]
    return values, [lums, cages, yellow]


async def attempt(folder, start, pilot):
    # Reuse the four timed clients, CP2 acknowledgement capture, private
    # listener and failure cleanup from the preceding Learn_30 exit leg.
    trace, common = host.engine_trace, transport.common

    def launch(env, box, level, *params):
        check(level == MAP and env.get("OSO_TICK_BASE") == str(start["base"]), "Wrong map or tick base")
        env.update(OSO_AI_WATCH=route.ai_watch(1, 20, 38, 53, 55),
                   OSO_SHOT_LOG=str(folder/"shot.log"))
        return trace(env, box, level, *params)

    def observe(peers, tick):
        row, frame = common(peers, tick)
        pilot.observe(row, peers[0].client.world.pop(tick))
        return row, frame

    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", launch), \
            patch.object(transport, "common", observe), patch.object(route, "Guest", lake.LakeGuest):
        await transport.attempt(folder, start, pilot)


def replay(folder, start, record, samples, headings=None):
    seat = start["seat"]
    pilot = Pilot(seat, start.get("revision", 1))
    sent = transport.writes(folder, samples)
    check(all(slot == seat for slot, _ in sent), "Competing writer")
    owners = None
    applied = 0
    first = min(samples)
    frames, axes = {}, set()
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream:
        native = hub.host_frames(stream, first, max(samples))
        for t, row in samples.items():
            parts = next(native, None)
            check(parts, f"Missing host frame {t}")
            frame, free, owners, seq = forest.host_frame(row, parts, owners, sent, pilot.i)
            if t == first:
                check(frame.held == IDLE and frame.xyz == transport.positions(record), "Wrong CP2 roster")
            if frame.held[pilot.i]:
                check(seq >= applied, f"Replayed input at {t}")
                applied = seq
            frames[t] = frame
            if headings and (seat, frame.held[pilot.i], owners[pilot.i], seq) in headings.get(t, ()):
                axes.add(t)
            pilot.observe(row, parts[b"WORLD"])
            command = pilot.step(row["level"], frame, free, row["pose"])
            if t-first+1 == start.get("limit") and not pilot.stop:
                pilot.stop, command = "limit", IDLE
            check(list(command) == row["sent"], f"Wrong pilot command at {t}")
    check(pilot.stop, "Truncated capture before pilot stop")
    return owners, pilot, frames, axes


def owned_break(path, visit, wire, samples, seat, lease):
    """Bind the native break (possibly several edges in one reaction) to a live shooter."""
    events = [r for r in rows(path.with_suffix(".interaction.log")) if r[0].startswith("CAGE_")]
    check(all(r[1] == MAP and r[3] == "53" and r[0] in ("CAGE_RULE", "CAGE_GRANT")
              for r in events), "Unexpected cage event")
    grants = [r for r in events if r[0] == "CAGE_GRANT"]
    check(len(grants) == 1 and len(grants[0]) == 9, "No unique native rescue")
    _, _, native, _, key, before, after, old, new = grants[0]
    grant = int(native)
    edges = [(t, a, b) for _, t, (_, actor, family, model, channel, a, b) in visit["rows"]
             if (actor, family, model, channel) == (53, 25, 34, 0)]
    breaks = [(t, a) for t, a, b in edges if a in (2, 5) and b == 3]
    check(len(breaks) == 1 and grant in wire and key == "844", "Missing break or wrong grant")
    hit, prior = breaks[0]
    check(hit in wire and hit <= grant and any(hit <= t <= grant and (a, b) == (3, 7)
          for t, a, b in edges) and any(r[:5] == ["CAGE_RULE", MAP, str(hit), "53", str(prior)]
          and len(r) == 8 and int(r[6]) == seat for r in events), "Unowned break or missing I7")
    impacts = [r for r in rows(path.with_suffix(".impact.log")) if r[3:6] == ["53", "25", "34"]
               and r[6] in ("CWRITE", "CREAD") and 0 <= hit-int(r[2]) <= 4]
    check(len(impacts) >= 2 and impacts[-2][6] == "CWRITE" and impacts[-1][6] == "CREAD"
          and int(impacts[-1][2]) == hit and all(r[:2] == ["IMPACT", MAP] and
          r[7:] == ["10", str(seat), "1"] for r in impacts[-2:]), "Missing owned collider write/read")
    write = int(impacts[-2][2])
    shots = [r for r in rows(path.parent/"shot.log") if r[:2] == ["SHOT", MAP]]
    owner = [str(seat), str(lease), "1"]
    releases = [r for r in shots if r[2:4] == [str(write), "RELEASE"] and r[7:10] == owner]
    check(len(releases) == 1, "Missing leased projectile release")
    alloc, end = [r for r in shots if r[4:6] == releases[0][4:6]]
    launch = int(alloc[2])
    check(alloc[3] == "ALLOC" and alloc[7:10] == owner and tuple(alloc[10:]) == MODEL
          and end == releases[0] and launch in wire and write in wire and launch <= write,
          "Unbound projectile")
    presses = [t for local, t in wire.items() if 0 <= launch-local <= 20
               and samples[t]["held"][seat-1] & FIRE
               and math.dist(samples[t]["xyz"][seat-1], CAGE) < 16]
    check(presses, "Missing physical FIRE before launch")
    return dict(fire=max(presses), launch=wire[launch], impact=wire[write], hit=wire[hit],
                grant=wire[grant], words=list(map(int, (before, after))), ordinal=list(map(int, (old, new))))


def awards(lines, wire, samples, rescue, seat, lease, baseline):
    """Fold native events in log order, then compare the one published tuple per tick."""
    events = {}
    previous = 0
    for r in lines:
        if r[0] not in ("GLUM", "CONTACT"):
            continue
        check(len(r) == (16 if r[0] == "GLUM" else 10) and r[1] == MAP and int(r[2]) in wire,
              "Malformed or unrelated credit event")
        t = wire[int(r[2])]
        check(t >= previous, "Reordered credit events")
        previous = t
        events.setdefault(t, []).append((r[0], list(map(int, r[3:]))))
    values, credit = baseline
    cells = values[len(FLAGS):]
    lums, cages, yellow = credit
    ordinal, rescued = values[2:4]
    check(not (cells[0] & 0x300 or cells[26] & RESCUE) and yellow == -1 and not cages,
          "Preowned rescue or Lum")
    contacts, serials = [], set()
    for t, row in samples.items():
        if t == rescue["grant"]:
            check(rescue["words"] == [cells[26], cells[26] | RESCUE]
                  and rescue["ordinal"] == [rescued, (rescued+1) % 256], "Wrong native rescue delta")
            cells[26] |= RESCUE
            rescued = (rescued+1) % 256
        for tag, fields in events.get(t, ()):
            if tag == "CONTACT":
                # The fixed cage may retire separately, or not at all.
                actor, kind, slot, added, *totals = fields
                check(t >= rescue["grant"] and not cages and (actor, kind, added) == (53, 2, 1)
                      and 1 <= slot <= 4 and totals == [lums, 1, yellow], "Unrelated fixed contact")
                cages = 1
                continue
            who, owner, serial, parent, rescue_key, key, weight, left, rest, old, new, count, total = fields
            check(t > rescue["grant"] and (who, owner) == (seat, lease)
                  and 0 < serial < 2**64 and serial not in serials and (parent, rescue_key) == (53, 844)
                  and weight == 1 and key in DROPS and not cells[0] & DROPS[key],
                  "Stale, duplicate or unbound GLUM")
            remaining = 50-bin(cells[0]).count("1")-bin(cells[1] & 0x3ffff).count("1")
            check((left, rest, old, new, count, total) ==
                  (remaining, remaining-1, ordinal, (ordinal+1) % 256, lums+1, max(yellow, 0)+1),
                  "Inconsistent GLUM counters")
            cells[0] |= DROPS[key]
            ordinal, lums, yellow = new, count, total
            serials.add(serial)
            contacts.append(dict(tick=t, serial=serial, key=key, remaining=rest, lums=count, yellow=total))
        check(row["cells"] == cells and row["flags"][2:4] == [ordinal, rescued]
              and row["credit"] == [lums, cages, yellow], f"Unmatched host World or CREDIT at {t}")
    check(contacts and max(samples)-contacts[-1]["tick"] >= TAIL, "Missing sustained generated contact")
    return contacts


def physical(lines, samples, rescue, contacts, seat):
    """Corroborate each I2 with a distinct near-player native pool retirement.

    Pool serials cover *all* allocations, unlike the independent GLUM serials.
    PLACE only logs changes; FRAME closes a wire tick after all reactions.
    """
    live, retired, seen = {}, [], set()
    expected = {}
    for event in contacts:
        t = event["tick"]
        expected[t] = expected.get(t, 0)+1
    last = None
    for tag, visit, *r in lines:
        if tag == "INCOMPLETE":
            raise RuntimeError("Incomplete native pool trace")
        if tag == "END":
            live.clear()
            retired.clear()
            last = None
        elif tag == "SPAWN":
            key = (visit, r[0])
            check(key not in seen, "Repeated pool allocation")
            seen.add(key)
            if r[2:] == ["Lums", "Alw_Lums_Model"]:
                live[key] = (last+1 if last else None, None, None)
        elif tag == "PLACE" and (visit, r[0]) in live:
            key = (visit, r[0])
            birth, origin, _ = live[key]
            pos = tuple(map(float, r[2:]))
            live[key] = (birth, origin or pos, pos)
        elif tag == "RETIRE" and (visit, r[0]) in live:
            retired.append(live.pop((visit, r[0])))
        elif tag == "FRAME":
            tick = int(r[0])
            if rescue["hit"] <= tick <= contacts[-1]["tick"]:
                check(last == tick-1, "Missing native pool frame")
            if tick in expected:
                # Last placement predates the reaction by one integration.
                # The exact <2 predicate is checked inside the native I2.
                count = sum(1 for birth, origin, pos in retired
                            if birth and rescue["hit"] <= birth <= rescue["grant"] and origin
                            and math.dist(origin, CAGE) < 4 and
                            min(math.dist(samples[t]["xyz"][seat-1], pos) for t in (tick-1, tick)) < 4)
                check(count == expected.pop(tick), f"Missing physical Lum retirement at {tick}")
            retired.clear()
            last = tick
    check(not expected, "Truncated pool trace")


def flight_proof(pilot, frames, samples, axes, grounded, rescue, contacts):
    i = pilot.i
    origin = frames[min(frames)].xyz[i]
    check(any(math.dist(origin[:2], frames[t].xyz[i][:2]) > 2 for t in axes)
          and max(f.xyz[i][2] for f in frames.values()) > origin[2]+2, "No independent approach and lift")
    if pilot.revision == 1:
        return
    shots = [j for j in pilot.jumps.values() if "fire" in j and 0 < rescue["fire"]-j["fire"] <= 20]
    check(len(shots) == 1, "Missing requested breaking shot")
    shot, = shots
    applied = shot["applied"]
    check(shot["request"] < applied <= shot["request"]+12 and {shot["request"], applied-1} <= grounded
          and frames[applied].held[i] & JUMP and not frames[applied-1].held[i] & JUMP
          and applied+17 <= shot["released"] < shot["fire"] and rescue["fire"] not in grounded
          and frames[rescue["fire"]].xyz[i][2] > shot["takeoff"][2]+4, "Missing supported jumping shot")
    leap = pilot.jumps.get("drop")
    end = contacts[0]["tick"]
    check(leap and rescue["grant"] < leap["request"] < end
          and all(t in grounded for t in range(leap["request"]-3, leap["request"]+1))
          and any(t in axes for t in range(leap["request"]-3, leap["request"]+1)),
          "Missing post-rescue supported run")
    forest.jump_proof(pilot, "drop", frames, samples, axes, grounded, end)
    check(any(t in axes and frames[t].held[i] & JUMP and t not in grounded
              for t in range(leap["released"]+1, end))
          and math.dist(frames[end].xyz[i][:2], CAGE[:2])+4 < math.dist(leap["takeoff"][:2], CAGE[:2]),
          "Missing driven hover toward generated Lums")


def wall_reflection(track):
    """Match the first +Y reversal to the finite lake triangle, not just its plane."""
    def diff(a, b):
        return tuple(x-y for x, y in zip(a, b))

    def dot(a, b):
        return sum(x*y for x, y in zip(a, b))

    # PLACE can skip ticks. Use full steps either side of the discontinuous
    # contact step; the last forward sample may already be past the plane.
    for j in range(len(track)-1):
        tick, b = track[j]
        if track[j+1][1][1] >= b[1]:
            continue
        if not j or j+2 >= len(track) or any(track[k][0] != tick+k-j for k in range(j-1, j+3)):
            return None
        incoming = diff(b, track[j-1][1])
        outgoing = diff(track[j+2][1], track[j+1][1])
        speed = dot(incoming, NORMAL)
        if incoming[1] <= 0 or speed >= 0 or math.dist(b, track[j+1][1]) > 1:
            return None
        step = dot(diff(WALL[0], b), NORMAL)/speed
        point = tuple(x+step*v for x, v in zip(b, incoming))
        # The triangle winds counterclockwise in XZ.
        x, _, z = point
        if abs(step) > 1 or any((q[0]-p[0])*(z-p[2]) < (q[2]-p[2])*(x-p[0])
                                for p, q in zip(WALL, WALL[1:]+WALL[:1])):
            return None
        reflected = tuple(v-2*speed*n for v, n in zip(incoming, NORMAL))
        residual = math.dist(outgoing, reflected)
        if residual < .0001:
            return dict(turn=tick, intersection=point, residual=residual)
        return None
    return None


def bank_diagnosis(path, wire, samples, seat, lease):
    """Supplementary observations only, within the agreed wire window."""
    calls = [r for r in rows(path.with_suffix(".trace.ai"))
             if r[0] == MAP and r[2] == "53" and int(r[1]) in wire]
    polls = [r for r in calls if r[4] == "eCond_HitByCollider"]
    events = [r for r in rows(path.with_suffix(".interaction.log"))
              if r[0].startswith("CAGE_") and r[1] == MAP and r[3] == "53" and int(r[2]) in wire]
    impact = path.with_suffix(".impact.log")
    impacts = ([r for r in rows(impact) if r[:2] == ["IMPACT", MAP] and int(r[2]) in wire
                and r[3:6] == ["53", "25", "34"]] if impact.exists() else None)
    tracks = trajectories(path.parent)
    shots = []
    for r in rows(path.parent/"shot.log"):
        if (r[:2] != ["SHOT", MAP] or r[3] != "ALLOC" or tuple(r[10:]) != MODEL
                or r[7:10] != [str(seat), str(lease), "1"] or int(r[2]) not in wire):
            continue
        launch = wire[int(r[2])]
        # Shot and pool serials are independent. Join on slot + first PLACE.
        track = [(t, pos) for t, pos in tracks.get((int(r[4]), launch), ()) if t in samples]
        fire = next((t for t in range(launch, launch-21, -1) if t-1 in samples
                     and samples[t]["held"][seat-1] & FIRE and not samples[t-1]["held"][seat-1] & FIRE), None)
        shots.append(dict(launch=launch, fire=fire, slot=int(r[4]), serial=int(r[5]),
                          closest_zde=min((math.dist(pos, CAGE_ZDE) for _, pos in track), default=None),
                          wall=wall_reflection(track)))
    return dict(ai_calls=len(calls), set_hp=[wire[int(r[1])] for r in calls if r[4] == "eProc_SetHitPoints"],
                hit_polls=len(polls), hits=[wire[int(r[1])] for r in polls if r[5] == "1"],
                cage_events=events, impacts=impacts, shots=shots)


def analyze(folder, start, before, *, diagnose=False):
    source = folder.parent/start["source"]
    baseline = restore(folder, source, before)
    samples = {}
    first = start["base"]+1
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), first):
            check(row["tick"] == t < first+start["limit"], "Missing or excess shared frames")
            samples[t] = row
    check(samples, "Missing common frames")
    lake.first_frame(samples[first], before[3])
    seat = start["seat"]
    door = hub.ONWARD._replace(level=LEVEL)
    paths, (visit,) = hub.visits(folder, door, restart=True)
    path, = paths
    clock = hub.clocks(paths, first, max(samples), 0, door)
    wire = {local: t for t, local in clock.items()}
    headings = transport.headings(path, LEVEL, clock)
    owners, pilot, frames, axes = replay(folder, start, before[3], samples, headings)
    lease = owners[seat-1]
    result = dict(complete=False, revision=pilot.revision, seat=seat, leases=owners, restored=start["base"],
                  **pilot.snapshot())
    if diagnose:
        result["diagnosis"] = bank_diagnosis(path, wire, samples, seat, lease)
    if pilot.stop != "observation_end":
        return result
    check(pilot.shots and pilot.rescue and pilot.contact and pilot.rescue < pilot.contact,
          "Incomplete jump, rescue or generated contact")
    rescue = owned_break(path, visit, wire, samples, seat, lease)
    contacts = awards(rows(path.with_suffix(".credit.log")), wire, samples, rescue, seat, lease, baseline)
    physical(rows(path.with_suffix(".pool.log")), samples, rescue, contacts, seat)
    local_ground = forest.native_support(path, seat, clock[max(samples)])
    flight_proof(pilot, frames, samples, axes, {wire[t] for t in local_ground if t in wire}, rescue, contacts)
    result.update(complete=True, rescue=rescue, contacts=contacts)
    return result


def audit(folder, *, diagnose=False):
    start = json.loads((folder/"start.json").read_bytes())
    name = start["source"]
    check(name and name != ".." and Path(name).name == name and type(start["seat"]) is int
          and start["seat"] in range(1, 5) and type(start["limit"]) is int and 120 <= start["limit"] <= 2400
          and not folder.name.startswith("diagnostic-") and not list(folder.glob("DIAGNOSTIC-*")),
          "Invalid manifest")
    manifest, before = source_proof(folder.parent/name)
    check(all(start[k] == v for k, v in manifest.items()), "Changed checkpoint source")
    return analyze(folder, start, before, diagnose=diagnose)


async def record(args):
    root = ROOT/"buildlogs/evidence"
    source = args.checkpoint.resolve()
    check(source.parent == root.resolve(), "Use a sibling earned Learn_31 route")
    folder = Path(tempfile.mkdtemp(prefix="cage-drop-", dir=root))
    print("Evidence", folder, flush=True)
    pilot = Pilot(args.seat)
    result = dict(complete=False, source=source.name, seat=args.seat, limit=args.limit)
    try:
        start, before = source_proof(source)
        start.update(seat=args.seat, limit=args.limit, revision=pilot.revision, host_sha256=host_hash(HOST))
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        for name in start["files"]:
            with (folder/name).open("xb") as out:
                out.write((source/name).read_bytes())
        check(start["files"] == route.hashes(folder) == route.hashes(source), "Changed staging source")
        await attempt(folder, start, pilot)
        check(start["files"] == route.hashes(source) and host_hash(HOST) == start["host_sha256"],
              "Changed host or checkpoint source")
        result.update(analyze(folder, start, before))
        check(result["complete"], f"Incomplete cage drop: {pilot.stop}")
    except BaseException as exc:
        result.update(error=repr(exc), complete=False)
        raise
    finally:
        result.update(pilot.snapshot())
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--checkpoint", type=Path)
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--diagnose", action="store_true", help="include native AI and bank deflections in --audit")
    cli.add_argument("--seat", type=int, choices=range(1, 5))
    cli.add_argument("--limit", type=int)
    args = cli.parse_args(argv)
    if args.audit and (args.seat is not None or args.limit is not None):
        cli.error("--audit uses the recorded controls")
    if args.diagnose and not args.audit:
        cli.error("--diagnose requires --audit")
    if args.limit is not None and not 120 <= args.limit <= 2400:
        cli.error("--limit must be in 120..2400")
    args.seat, args.limit = args.seat or 2, args.limit or 1800
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.audit:
        result = audit(args.audit, diagnose=args.diagnose)
        print(json.dumps(result, indent=2, allow_nan=False))
        if not result["complete"]:
            raise SystemExit(1)
    else:
        asyncio.run(record(args))
