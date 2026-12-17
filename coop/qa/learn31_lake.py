"""Resume earned Learn_31 #38, cross the lake and take #56 to Bast_20.

python -B -m qa.learn31_lake --route buildlogs/evidence/learn31-route-d252nowa
python -B -m qa.learn31_lake --route buildlogs/evidence/learn31-route-l09_0c0r --shelf-only
python -B -m qa.learn31_lake --audit buildlogs/evidence/learn31-lake-...

The marker earner drives. A shelf-only run can prove the crossing, never an exit.
"""
import argparse
import asyncio
import json
import math
import os
import tempfile
from contextlib import nullcontext
from pathlib import Path
from unittest.mock import patch

from abilities.early_route import DOWN, LEFT, RIGHT, UP
from campaign.compile_events import parse_trace
from campaign.hub_resume_probe import DestinationControls
from net import checkpoints as cp, host
from qa import hub_destination as hub, learn30_exit as exit30, learn30_route as route, learn31_route as lake
from qa.checkpoint_live import world_fields
from qa.controls_live import IDLE, ROOT, check, motion
from qa.parallel_live import HOST, host_hash
from qa.progress_events import FLAGS, WORDS


SOURCE, TARGET = lake.LEVEL, "bast_20"
WATCH = route.ai_watch(1, 20, 38, 56, 58, 87, 102, 106)
REVISION = 3
REVISIONS = (1, 2, REVISION)
PIRANHA_XY = (-146.661, 470.396)
# Learn_31.sna 0x11bf9, selector 150, I2 rule 20. Approach along
# 0x48e94:39/59/60 -> 60/59/69 -> 69/68/60, not the ride graph.
PORTAL = (-116.10566, 514.90393, 16.29432)
RADIUS = 6


def source_proof(source):
    check(not source.name.startswith("diagnostic-") and not list(source.glob("DIAGNOSTIC-*")),
          "Diagnostic source")
    files = route.hashes(source)
    proof = lake.audit(source)
    check(proof["mode"] == "earned" and proof["complete"] and proof["marker_complete"]
          and proof["stop"] == "observation_end" and proof["revision"] == 6, "Incomplete earned #38")
    seat, marker = proof["seat"], proof["checkpoint"]
    before = hub.saved(source)
    game, incoming, _, record = before
    check(game.level.lower() == SOURCE and game.previous.lower() == exit30.SOURCE
          and game.revision == 6 and game.entry[:2] == (10, 1)
          and TARGET not in {v.lower() for v in game.visited}
          and record and host.recovery_report(source/"campaign.json", game)["selected"] == "primary"
          and marker["level"] == lake.MAP and marker["mask"] == 15 and marker["registered_world"]
          and seat in (1, 2) and marker["trigger"] == dict(actor=38, seat=seat, after_restore=False)
          and record[0] == marker["checkpoint"] <= proof["marker_release"]
          and record[1].startswith(b"CP2 Learn_31 ") and cp.validate(record[1], record[2], lake.MAP, record[0])
          and cp.retains_progress(lake.MAP, record[2], incoming) and files == route.hashes(source),
          "Expected earned primary Learn_31 CP2 #38")
    return dict(source=source.name, files=files, seat=seat, base=record[0],
                marker_release=proof["marker_release"], revision=REVISION if seat == 1 else 1), before


def stage(source, folder):
    start, before = source_proof(source)
    for name in start["files"]:
        with (folder/name).open("xb") as out:
            out.write((source/name).read_bytes())
    check(start["files"] == route.hashes(folder) == route.hashes(source), "Changed staging source")
    return start, before


class LakeGuest(route.Guest):
    """Keep the first peer's WORLD until common() agrees on its digest."""
    def __init__(self, *args):
        super().__init__(*args)
        self.world = {}

    async def receive(self):
        line = await super().receive()
        if self.slot == 1 and line.startswith("WORLD "):
            self.world[self.last[b"WORLD"]] = line.encode("ascii").split()[2:]
        return line


def piranha_height(data):
    # #31 also jumps at a different location earlier in the visit.
    actors = [item.split(b",") for item in data[4:] if item.startswith(b"31,")]
    if len(actors) != 1:
        return None
    actor, = actors
    if (len(actor) < 9 or actor[1:3] != [b"piranha", b"MIC_PiranhaSaut"]
            or math.dist(tuple(map(float, actor[6:8])), PIRANHA_XY) >= .01):
        return None
    return float(actor[8])


class Pilot(lake.Pilot):
    def __init__(self, seat, *, shelf_only=False, revision=REVISION):
        check(type(revision) is int and revision in REVISIONS, "Unknown lake pilot revision")
        super().__init__(seat, revision=3, onward=True)
        self.leg = len(lake.COURSE)
        # lwp2mz20: at the first full wall pose RIGHT is already moving
        # P1 southeast. Along is negative, so LEFT as the basis keeps RIGHT.
        self.west_correction = seat == 1 and revision >= 2
        self.side = LEFT if self.index == 1 or self.west_correction else RIGHT
        self.west_drop = None
        self.avoid_piranha = seat == 1 and revision >= 3
        self.fish_z = self.fish_safe = self.fish_wait = self.fish_release = None
        self.shelf_only = shelf_only
        self.contact = self.arrival = self.last = None
        self.destination = DestinationControls(primary_pulse=exit30.PRIMARY_PULSE)
        self.saw_scene = False
        self.flights = {}

    def observe(self, row, world=()):
        # EGATE is an encounter wait, not the #106 entry. Wait for the
        # overlapping #102 movie on the wire and audit both native ends.
        if row["level"] == TARGET:
            self.saw_scene |= bool(row["scene"])
        elif self.avoid_piranha and self.target[0] == "arc" and self.fish_release is None:
            z = piranha_height(world)
            # At the same height on the way up the fish can still hit P1.
            # Accept the downward clearance or the submerged part of the cycle.
            if z is not None and (z < 1 or self.fish_z is not None and z < min(self.fish_z, 22)):
                self.fish_safe = row["tick"]
            self.fish_z = z

    def step(self, level, frame, free, poses):
        check(not self.stop, "Frames after stop")
        t, i = frame.tick, self.index
        pos, clip = frame.xyz[i], poses[i] >> 16
        self.last = dict(last_tick=t, last_level=level, last_xyz=pos, last_clip=clip,
                         last_held=frame.held, last_yaw=frame.yaw[i])
        if level == TARGET:
            check(self.contact and self.shelf, "Unexpected Bast_20 arrival")
            self.arrival = self.arrival or t
            test = self.destination
            if (test.release is None and self.saw_scene and free
                    and frame.held == IDLE and poses[0] >> 16 in lake.GROUND):
                test.release = t
            command = test.step(not free, frame)
            if len(test.moves) == 5 and test.idle >= hub.RELEASE:
                self.stop = "observation_end"
            return command
        check(level == SOURCE and not self.arrival, "Unexpected map or return")
        if self.contact:
            if t-self.contact > 720:
                self.stop = "blocked_ride"
            return IDLE
        if not self.started:
            settled = (free and frame.held == IDLE and clip in (0, 3) and poses[0] >> 16 in (0, 3)
                       and math.dist(pos, lake.CHECKPOINT) < 3 and self.previous is not None
                       and math.dist(pos, self.previous) < .04)
            self.ready = self.ready+1 if settled else 0
            self.previous = pos
            if self.ready < hub.SETTLE:
                return IDLE
            self.started = t
        if self.shelf:
            if math.dist(pos, self.previous) >= 2:
                self.stop = "discontinuity"
            elif math.dist(pos, PORTAL) < RADIUS:
                self.contact = t
            elif not free or t-self.shelf > 240 or pos[2] < 12:
                self.stop = "blocked_portal"
            else:
                self.previous = pos
                return tuple(route.steer(pos, PORTAL) if j == i else 0 for j in range(4))
            return IDLE
        command = super().step(level, frame, free, poses)
        if self.shelf and not self.shelf_only:
            self.stop = None
        return command

    def navigate(self, frame, pos, clip):
        # 6264lmao: a standing jump peaked at Y=496, landed before
        # contact at Y=492.5. Run south, then turn into the 0x40 face
        # (0x4ec1c:8/9, normal .55,.84), under its 0x8040 ceiling.
        if self.target == lake.LAKE[0] and "vines" not in self.jumps:
            gap = .55*(pos[0]+177.92)+.84*(pos[1]-491.94)
            if gap > 3.45:
                return UP
            if gap < 2.5 or clip not in lake.GROUND or not frame.held[self.index] & UP:
                return self.halt("lost_vines_runup")
        return super().navigate(frame, pos, clip)

    def jump(self, frame, direction, *, hover=False):
        if self.target == lake.LAKE[0]:
            # Avoid sliding west past vertex 31.
            direction = UP | (RIGHT if frame.xyz[self.index][0] > -179.15 else 0)
        pos = frame.xyz[self.index]
        flight = self.flights.setdefault(self.target[0], dict(takeoff=pos, high=pos, peak=frame.tick))
        if pos[2] > flight["high"][2]:
            flight.update(high=pos, peak=frame.tick)
        return super().jump(frame, direction, hover=hover)

    def climb(self, frame, pos, *, transitioning=False):
        mask = super().climb(frame, pos, transitioning=transitioning)
        if self.stop:
            return mask
        # j60lywen: P1 was still moving east when #31 hit at X=-148.62.
        # Brake outside its column, allowing for input echo and coast. Keep
        # the ordinary progress clock running even while the wall is idle.
        if (self.avoid_piranha and self.target[0] == "arc" and self.fish_release is None
                and (self.fish_wait is not None or pos[0] >= -150.1)):
            if self.fish_safe != frame.tick:
                self.fish_wait = self.fish_wait or frame.tick
                self.side_start = None
                return 0
            self.fish_release = frame.tick
        if not self.west_correction or self.target[0] != "lake_west":
            return mask
        # 0x4e9f4 faces 0/1 share the rising diagonal 0->14. At the
        # seam the camera-relative lateral axis can reverse with only
        # 4 degrees of yaw change. Cross below it once if pinned there.
        t = frame.tick
        if (self.west_drop is None and t-self.last_gain >= 16 and -175.2 < pos[0] < -174.5
                and pos[0]-self.previous[0] < .01
                and 15.8 < pos[2] < 16.4 and frame.held[0] & (LEFT | RIGHT)
                and not transitioning):
            self.west_drop = t
        if self.west_drop is not None and t-self.west_drop < 12 and pos[2] > 15.6:
            self.side_start = None
            return DOWN
        return mask

    def snapshot(self):
        target = ("controls" if self.arrival else "ride" if self.contact else
                  "portal" if self.shelf and not self.shelf_only else self.target[0])
        extra = dict(west_drop=self.west_drop) if self.west_correction else {}
        if self.avoid_piranha:
            extra.update(fish_wait=self.fish_wait, fish_release=self.fish_release)
        return dict(stop=self.stop, seat=self.index+1, started=self.started, reached=self.reached,
                    jumps=self.jumps, flights=self.flights, reversals=self.reversals, target=target, shelf=self.shelf,
                    contact=self.contact, arrival=self.arrival, moves=self.destination.moves,
                    release=self.destination.release, saw_scene=self.saw_scene,
                    **extra, **(self.last or {}))


def applied_lines(state):
    magic, _, tick, lums, cages, yellow, count = cp.HEADER.unpack_from(state)
    offset = cp.HEADER.size + count*cp.ENTRY.size
    items = cp.ENTRY.iter_unpack(state[cp.HEADER.size:offset])
    layout = []
    for item in (cp.SCALAR, cp.ENEMY, cp.BINDING, cp.SCRIPT):
        layout.append(int.from_bytes(state[offset:offset+4], "little"))
        offset += 4+layout[-1]*item.size
    return [f"RESTORE Learn_31 {tick} {count} {lums} {cages} {yellow}",
            f"APPLIED Learn_31 {tick} {magic.decode()} {' '.join(map(str, layout))} {state[-4:][::-1].hex()}",
            *(f"ITEM Learn_31 {tick} {actor}" for actor, _, _ in items)]


def restored(folder, before, boundary):
    _, incoming, _, (tick, row, state, _) = before
    initial = folder/"initial"
    check((initial/"checkpoint.txt").read_bytes() == (initial/"restore.txt").read_bytes() == row
          and (initial/"checkpoint-state.bin").read_bytes() == state
          and (initial/"restore-result.txt").read_bytes() == b"OK\n"
          and (initial/"checkpoint-state.entry").read_bytes() == (folder/"checkpoint-state.entry").read_bytes()
          == incoming, "Wrong #38 primary pair, entry or acknowledgment")
    applied = applied_lines(state)
    placement = None
    for path in (folder, folder/"final"):
        expected = ["RESTORE "+row.decode("ascii").strip()+" WIPE"]
        if boundary and path != folder:
            expected.append("ENTRY Bast_20 PLAYER")
        log = (path/"checkpoint.log").read_text().splitlines()
        check([line for line in log if line.startswith(("RESTORE ", "REJECT ", "ENTRY ", "REVISIT "))]
              == expected and not any((path/name).exists() for name in ("wipe.txt", "campaign-rules-error.txt")),
              "Missing, rejected or fallback restore/entry")
        lines = (path/"checkpoint-state.log").read_text().splitlines()
        check(lines[:len(applied)] == applied and not any(
              l.startswith(("RESTORE ", "APPLIED ", "ITEM ")) for l in lines[len(applied):]),
              "Missing exact native #38 application")
        if path == folder:
            final = (path/"checkpoint.txt").read_bytes(), (path/"checkpoint-state.bin").read_bytes()
            if final != (row, state):
                placement = int(final[0].split()[2])
                check(not boundary and placement > tick and cp.validate(*final, lake.MAP, placement)
                      and "CAPTURE "+final[0].decode().strip()+" PLACEMENT" in log,
                      "Unexpected replacement checkpoint")
    return placement


def first_frame(row, record):
    fields = world_fields(record[2])
    check(row["tick"] == record[0]+1 and row["level"] == SOURCE
          and list(map(list, row["xyz"])) == exit30.positions(record) and tuple(row["held"]) == IDLE
          and tuple(row["credit"]) == cp.HEADER.unpack_from(record[2])[3:6]
          and row["flags"]+row["cells"] == [int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS],
          "First shared frame differs from #38 roster, credits or World")


def crossing(pilot, frames, rows, axes, grounded, visit, clock):
    """Prove only the post-restore segment; no invented tree/slide waypoints."""
    i, end = pilot.index, pilot.shelf
    check(end and list(pilot.reached) == [p[0] for p in lake.LAKE]
          and all(t in grounded and frames[t].held == IDLE for t in range(end-59, end+1)),
          "Missing supported lake shelf release")
    flights, driven = {}, {}
    begin = pilot.started
    for name, *_ in lake.LAKE+(lake.SHELF,):
        last = pilot.reached.get(name, end)
        if name in ("vines", "panel", "shelf"):
            flights[name] = lake.jump_proof(pilot, name, frames, rows, axes, grounded, last, wall=name != "vines")
            if not i and name != "shelf":
                first = pilot.jumps[name]["applied"]
                for channel, target in ((0, 28), (1, 9)):
                    check(any(clock[first] < local <= clock[last]+1 and key[1:5] == (1, 0, 0, channel)
                              and key[-1] == target for _, local, key in visit["rows"]),
                          "Missing native reattachment to "+name)
        else:
            if name == "arc" and pilot.avoid_piranha:
                check(pilot.fish_release and begin < pilot.fish_release < last
                      and frames[last].xyz[i][0]-frames[pilot.fish_release].xyz[i][0] > 2,
                      "Missing eastward crossing after #31 clearance")
                # Only count actual driven motion after the clearance command.
                begin = pilot.fish_release
            driven[name] = sum(1 for t in range(begin+1, last+1) if frames[t].held[i] & 15
                               and rows[t]["pose"][i] >> 16 in lake.CLIMB
                               and math.dist(frames[t-1].xyz[i], frames[t].xyz[i]) > .005)
            check(driven[name] >= 3, "Missing owned wall travel to "+name)
        begin = last
    return dict(shelf=end, flights=flights, driven=driven)


def visible(data):
    actors = [item.split(b",") for item in data[4:] if item.startswith(b"56,")]
    if not actors:
        return False
    actor, = actors
    check(actor[1:3] == [b"Gen_STH", b"STH_teleport"]
          and math.dist(tuple(map(float, actor[6:9])), PORTAL) < .002, "Changed #56 identity")
    return int(actor[3]) & 5 == 4


def native_exit(visit, path, clock, frames, pilot, active, axes, grounded):
    tick, i = visit["boundary"]["tick"], pilot.index
    edges = [(local, key[5:]) for _, local, key in visit["rows"] if key[1:5] == (56, 26, 36, 0)]
    check([edge for _, edge in edges] == [(1, 3), (3, 5), (5, 4), (4, 2)], "Wrong #56 staged path")
    opened, trigger, launch, finish = (t for t, _ in edges)
    call = clock[tick]
    check(opened <= trigger < launch < finish < call, "Invalid #56 stage order")
    wire, = [t for t in frames if clock[t] == trigger]
    check(pilot.shelf < pilot.contact <= wire and any(t in active and
          math.dist(frames[t].xyz[i], PORTAL) < RADIUS and all(
              math.dist(pos, PORTAL) >= RADIUS for j, pos in enumerate(frames[t].xyz) if j != i)
          for t in (wire-1, wire)) and sum(
              1 for t in range(pilot.shelf+1, pilot.contact+1) if t in axes and t in grounded
              and math.dist(frames[t].xyz[i], frames[t-1].xyz[i]) > .01) >= 3,
          "No independent supported approach or unique #56 contact")
    calls, owners, follow, events = [], [], [], {}
    with path.with_suffix(".trace.ai").open() as stream:
        for line in stream:
            level, local, actor, rule, node, value = line.split()
            local = int(local)
            check(level == lake.MAP, "Wrong exit visit")
            if node in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"):
                calls.append((local, actor, rule, node, value))
            if node == "PORTAL_RANGE_SEAT":
                owners.append((local, actor, rule, int(value)))
            if actor == "56" and trigger <= local <= call:
                events.setdefault((local, rule), []).append((node, value))
                if node == "eProc_SetPersoAbsolutePosition":
                    follow.append(local)
    check(owners == [(trigger, "56", "1", i+1)] and events[trigger, "1"][:2] == [
          ("eFunc_DistanceToPerso", "-1"), ("eCond_Lesser", "1")], "Unproven #56 range owner")
    check(("eFunc_GenerateObject", "-1") in events[launch, "1"]
          and ("eCond_Alw_IsMine", "1") in events[launch, "1"]
          and len(follow) >= 3 and follow[0] > launch and follow[-1] == finish
          and all(("eCond_Alw_IsMine", "1") in events[t, "1"] for t in follow)
          and ("eCond_Equal", "1") in events[finish, "1"]
          and any(launch <= t <= finish and key[1] > 65536 and key[2:] == (0, 14, 0, 3, 9)
                  for _, t, key in visit["rows"]), "Missing owned #56 child ride or completion")
    check(calls == [(call, "56", "20", "eProc_ChangeMap", "-1")]
          and events[call, "20"] == [("eCond_Equal", "1"), ("eProc_ChangeMap", "-1")]
          and ("eProc_SetUsedExitIdentifier", "-1") in events[call, "1"], "Wrong #56 selector or ChangeMap")
    return dict(actor=56, seat=i+1, trigger=wire, native_call=call, ride_ticks=len(follow))


def committed(folder, before, tick, last_cells):
    prior, incoming, ledger, record = before
    game, entry, carried, _ = hub.saved(folder)
    check(game.level.lower() == TARGET and game.previous == prior.level
          and game.revision == prior.revision+1 == 7 and game.campaign_id == prior.campaign_id
          and game.visited == prior.visited+(game.level,) and ledger == carried,
          "Not the next committed Bast_20 visit")
    check((folder/"transition.txt").read_text().lower().split() == [str(tick), TARGET]
          and (folder/"exit-proof.txt").read_text().lower().split() == [str(tick), SOURCE, TARGET, "0"],
          "Missing natural Learn_31 departure")
    boundary, *params = map(int, (folder/"transition-entry.txt").read_text().split())
    check(boundary == tick and len(params) == 3 and params[:2] == [11, 1] and tuple(params) == game.entry,
          "Wrong native Bast_20 entry parameters")
    check(cp.valid_entry(entry, game.level, tick) and entry == (folder/"checkpoint-state.exit").read_bytes()
          == (folder/"final/checkpoint-state.entry").read_bytes()
          and cp.retains_progress(prior.level, entry, incoming, record[2]), "Unbound Bast_20 World transfer")
    fields = world_fields(entry)
    for index, mask in ((exit30.gate.CELL, exit30.gate.MASK), (0, 0x4c0)):
        required = last_cells[index] & mask
        check(int.from_bytes(fields[f"42[{index}]"][-1], "little") & required == required, "Lost forest keys")
    path = folder/"collectibles.exit"
    outgoing = path.read_bytes() if path.exists() else None
    check(cp.read_ledger(folder/"campaign.json", game.campaign_id, prior.level) == outgoing
          and (outgoing is None or cp.ledger_items(outgoing, prior.level, tick))
          and cp.weighted_items(record[2]) <= cp.weighted_items(outgoing), "Uncommitted Learn_31 ledger")
    return game.revision


def opening(visit, release):
    entries = visit["entries"]
    movies = [(t, visit["automatic"][line]) for line, t, _ in visit["rows"] if line in visit["automatic"]]
    check([(kind, actor) for _, kind, actor in entries] == [("BEGIN", 106), ("END", 106)]
          and [(kind, actor) for _, (kind, actor, _) in movies] == [("SCENE", 102), ("END_SCENE", 102)]
          and max(entries[-1][0], movies[-1][0]) <= release, "Missing Bast_20 entry or movie release")
    return dict(entry_end=entries[-1][0], scene_end=movies[-1][0])


def analyze(folder, start, before, result=None):
    result = {} if result is None else result
    first = start["base"]+1
    rows = {}
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), first):
            check(t == row["tick"] < first+start["limit"], "Missing or excess shared frames")
            rows[t] = row
    check(rows, "No shared frames")
    last = max(rows)
    # exit30's generic trace and wire checks take the two expected levels
    # from module constants. Scope those bindings to this synchronous audit.
    with patch.multiple(exit30, SOURCE=SOURCE, TARGET=TARGET):
        paths, visit, boundary, clock = exit30.visits(folder, first, last)
        placement = restored(folder, before, boundary)
        result.update(complete=False, shelf_complete=False, restored=start["base"], placement=placement,
                      shared_ticks=len(rows), exit_tick=boundary,
                      stages=[[t, *key[5:]] for _, t, key in visit["rows"] if key[1:5] == (56, 26, 36, 0)])
        first_frame(rows[first], before[3])
        pilot = Pilot(start["seat"], shelf_only=start["shelf_only"], revision=start["revision"])
        frames, dest, axes, active = replay(folder, rows, start, pilot, paths, clock, boundary, placement, result)
    check(pilot.stop, "Truncated capture before pilot stop")
    result.update(pilot.snapshot())
    source_end = boundary or last
    local_ground = lake.native_support(paths[0], start["seat"], clock[source_end])
    grounded = {t for t in frames if clock[t] in local_ground}
    result.update(last_supported=source_end in grounded, heading_ticks=len(axes.intersection(frames)),
                  closest_exit=min(math.dist(f.xyz[pilot.index], PORTAL) for f in frames.values()))
    if not boundary:
        game, entry, ledger, record = hub.saved(folder)
        check((game.snapshot, entry, ledger) == (before[0].snapshot, before[1], before[2]) and record
              and (record[:3] == before[3][:3] if not placement else placement == record[0] == result["death"]),
              "Unwitnessed campaign change or placement")
    if pilot.shelf:
        check(not result["death"] and not placement and result["movement"], "Missing independent lake approach")
        result["lake"] = crossing(pilot, frames, rows, axes, grounded, visit, clock)
        result["shelf_complete"] = True
    if boundary:
        check(result["shelf_complete"] and not pilot.shelf_only and pilot.arrival == boundary+1,
              "Missing shelf or handoff")
        result["exit"] = native_exit(visit, paths[0], clock, frames, pilot, active, axes, grounded)
        result["revision"] = committed(folder, before, boundary, rows[boundary-1]["cells"])
        if pilot.stop == "observation_end":
            arrival, = parse_trace(paths[1].read_bytes())
            result["opening"] = opening(arrival, clock[pilot.destination.release])
            exit30.destination_control(dest, pilot.destination.moves, axes,
                                       primary_pulse=pilot.destination.primary_pulse)
            result["complete"] = True
    return result


def replay(folder, rows, start, pilot, paths, clock, boundary, placement, result):
    sent = exit30.writes(folder, rows)
    i = pilot.index
    check(all(seat == i+1 or boundary and t > boundary for (seat, _), (t, _) in sent.items()),
          "Competing writer before handoff")
    headings = {}
    for path, level in zip(paths, (SOURCE, TARGET)):
        local = {t: clock[t] for t in rows if rows[t]["level"] == level}
        if path.with_suffix(".heading.log").exists():
            headings.update(exit30.headings(path, level, local))
    frames, dest, axes, active = {}, [], set(), set()
    owners = movement = death = None
    applied = [0]*4
    first, last = min(rows), max(rows)
    required = rows[first]["cells"][0] & 0x4c0
    world, = folder.glob("session-*.world.log")
    with world.open("rb") as stream:
        native = hub.host_frames(stream, first, last)
        for t, row in rows.items():
            parts = next(native, None)
            check(parts, f"Truncated host capture at {t}")
            frame, free, owners = exit30.host_frame(row, parts, owners, boundary, sent, failed_visit=bool(placement))
            if row["cells"] is not None:
                check(row["cells"][0] & required == required, f"Lost forest keys at {t}")
                required |= row["cells"][0] & 0x400
            if int(parts[b"LIFE"][0]):
                death = death or t
            pilot.observe(row, parts[b"WORLD"])
            command = pilot.step(row["level"], frame, free, row["pose"])
            if t == first+start["limit"]-1 and not pilot.stop:
                pilot.stop, command = "limit", IDLE
            check(list(command) == row["sent"], f"Changed pilot command at {t}")
            for j, mask in enumerate(frame.held):
                if mask:
                    seq = int(parts[b"SAMPLES"][2*j+1])
                    check(seq >= applied[j], f"Replayed input sequence at {t}")
                    applied[j] = seq
                    if (j+1, mask, owners[j], seq) in headings.get(t, ()):
                        axes.add(t)
            if row["level"] == TARGET:
                dest.append((frame, command, free))
                continue
            check(not any(m for j, m in enumerate(frame.held) if j != i), f"Competing driver at {t}")
            frames[t] = frame
            if visible(parts[b"WORLD"]):
                active.add(t)
            if not movement and t >= first+11 and frame.held[i] & 15 and t in axes:
                window = [frames[k] for k in range(t-11, t+1)]
                if all(f.held == frame.held for f in window):
                    measured = motion(window, i)
                    if measured["moved"]:
                        movement = measured
    result.update(owners=owners, lease=owners[i], movement=movement, death=death)
    return frames, dest, axes, active


def audit(folder):
    start = json.loads((folder/"start.json").read_bytes())
    name = start["source"]
    check(name and name != ".." and Path(name).name == name and type(start["shelf_only"]) is bool
          and type(start["revision"]) is int and start["revision"] in REVISIONS
          and type(start["limit"]) is int and 120 <= start["limit"] <= 12000
          and not folder.name.startswith("diagnostic-") and not list(folder.glob("DIAGNOSTIC-*")),
          "Invalid lake manifest")
    manifest, before = source_proof(folder.parent/name)
    if start["revision"] < manifest["revision"]:
        manifest["revision"] = start["revision"]
    check(all(start[k] == v for k, v in manifest.items()), "Changed #38 provenance")
    return analyze(folder, start, before)


async def record(args):
    root = ROOT/"buildlogs/evidence"
    check(args.route.resolve().parent == root.resolve(), "Use a sibling earned #38 capture")
    folder = Path(tempfile.mkdtemp(prefix="learn31-lake-", dir=root))
    print("Evidence", folder, flush=True)
    result = dict(complete=False, shelf_complete=False)
    pilot = None
    try:
        start, before = stage(args.route, folder)
        start.update(limit=args.limit, shelf_only=args.shelf_only, host_sha256=host_hash(HOST))
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        pilot = Pilot(start["seat"], shelf_only=args.shelf_only, revision=start["revision"])
        clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        common = exit30.common

        def agreed(peers, tick):
            row, frame = common(peers, tick)
            if tick == start["base"]+1:
                first_frame(row, before[3])
            pilot.observe(row, peers[0].client.world.pop(tick) if pilot.avoid_piranha else ())
            return row, frame

        guest = patch.object(route, "Guest", LakeGuest) if pilot.avoid_piranha else nullcontext()
        with patch.dict(os.environ, clean, clear=True), patch.multiple(exit30, WATCH=WATCH, common=agreed), guest:
            await exit30.attempt(folder, start, pilot)
        check(host_hash(HOST) == start["host_sha256"] and route.hashes(args.route) == start["files"],
              "Changed host or #38 source")
        analyze(folder, start, before, result)
        check(result["shelf_complete"] if args.shelf_only else result["complete"], "Incomplete Learn_31 lake")
    except BaseException as exc:
        if pilot:
            result.update(pilot.snapshot())
        result.update(complete=False, error=repr(exc))
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--route", type=Path, help="Audited earned qa.learn31_route #38 capture")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--shelf-only", action="store_true")
    cli.add_argument("--limit", type=int, help="Additional shared frames after CP2 (default 6000)")
    args = cli.parse_args(argv)
    if args.audit and (args.shelf_only or args.limit is not None):
        cli.error("--audit uses the recorded controls")
    args.limit = 6000 if args.limit is None else args.limit
    if not 120 <= args.limit <= 12000:
        cli.error("--limit must be in 120..12000")
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.audit:
        print(json.dumps(audit(args.audit), indent=2, allow_nan=False))
    else:
        asyncio.run(record(args))
