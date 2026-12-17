"""Learn_30 #24: replay the outstanding Lum, save at #47, then revisit the cage.

python -B -m qa.drop_restart --source buildlogs/evidence/earned-drop-0c9hxssc
python -B -m qa.drop_restart --checkpoint buildlogs/evidence/earned-drop-0c9hxssc
python -B -m qa.drop_restart --audit buildlogs/evidence/drop-restart-...

Only --checkpoint launches hosts. Each phase gets its own campaign copy.
"""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import re
import shutil
import tempfile
from unittest.mock import patch

from abilities.early_route import JUMP
from net import checkpoints as cp, generated_lums as gl, host
from net.progress import Progress
from qa import earned_drop as earned, hub_destination as hub, learn30_exit as transport
from qa import learn30_gate_route as gate, learn30_route as route, learn31_lake, learn31_route
from qa import marker_receipt
from qa.checkpoint_live import world_fields
from qa.controls_live import IDLE, ROOT, check
from qa.parallel_live import HOST, host_hash
from qa.progress_events import FLAGS, WORDS
from qa.switch_live import rows
from world.pooled_carry import replay as pool_frames


MAP, LEVEL = earned.MAP, route.LEVEL
REVISION = 1
FIXED = {((uid, 9, 21), 1) for uid in (23, 34)}
GENERATED = ((gl.TAG | 12, gl.FAMILY, gl.MODEL), 1)
PHASES = ("replay", "cold")
LIMIT = 3400
TAIL = 90
# The original due-east approach to #47 can save only after standing still.
# On 0x33a74, ZDR 0x69ec0:3, dz = -.270 dx + .137 dy. Approach from
# the southwest along a contour so a 1..2-unit prior stand has |dz| < .15.
# Keep the bend around the wall at (-31.57, 220.59) before turning in.
LANE = (gate.LOWER[-2], (-30.2, 221.8), (-28.37, 224.43))
# With #32 already owned there is no firing pause to finish the turn.
# Stay on the north lip traversed at ticks 4144–4224 of the earned visit.
RETURN = (*gate.RAMP, (-65.51, 220.52), (-70.35, 221.11), (-75.01, 221.35), *gate.RETURN[:3],
          *((x, y) for _, x, y in earned.BRANCH[:-1]), (-140.05, 184.0))


def inventory(state):
    fields = world_fields(state)
    return ([int.from_bytes(fields[k][-1], "little") for k in FLAGS],
            [int.from_bytes(fields[k][-1], "little") for k in WORDS],
            list(cp.HEADER.unpack_from(state)[3:6]))


def validate_pair(record, taken):
    tick, row, state, _ = record
    count = 2+int(taken)
    check(row.startswith(b"CP2 Learn_30 ") and state.startswith(b"OSC8")
          and cp.validate(row, state, MAP, tick) and int(row.split()[2]) == tick
          and cp.HEADER.unpack_from(state)[-1] == count
          and cp.weighted_items(state) == (FIXED | {GENERATED} if taken else FIXED)
          and gl.award_payload(state, count) == b"\1"*count+bytes((3, 43, 50, 50-count)),
          "Wrong OSC8 pair, typed items or W43")
    flags, cells, credit = inventory(state)
    check(flags[2:4] == [count, 3] and cells[26] == 384 | earned.RESCUE
          and cells[0] == (192 | earned.DROP if taken else 192) and not cells[1] & 0x3ffff
          and cells[gate.CELL] & gate.MASK and credit == [count, 0, count],
          "Wrong #24 ownership, ordinal or credit")


def saved(folder, taken):
    campaign = folder/"campaign.json"
    game, incoming, _, record = hub.saved(folder, checkpoint_rescues=(843,))
    slot = Progress.for_campaign(campaign, 5)
    check(game.revision == 5 and game.level == MAP and record and record[3] == slot.path.read_bytes()
          and record == slot._earned_record(MAP)
          and record[1:3] == ((folder/"checkpoint.txt").read_bytes(), (folder/"checkpoint-state.bin").read_bytes())
          and incoming == (folder/"checkpoint-state.entry").read_bytes(),
          "Missing matching primary and earned generation")
    validate_pair(record, taken)
    return record


def state_lines(state, captured=False):
    lines = [line.replace("Learn_31", MAP) for line in learn31_lake.applied_lines(state)]
    if captured:
        return [s.replace("RESTORE ", "CAPTURE ").replace("APPLIED ", "SAVED ").replace("ITEM ", "SAVED_ITEM ")
                for s in lines]
    return lines


def source_proof(source):
    check(source.name.startswith("earned-drop-") and not list(source.glob("DIAGNOSTIC-*")),
          "Expected earned #24 source")
    files = route.hashes(source)
    proof = earned.audit(source)
    check(proof["complete"] and proof["stop"] == "observation_end", "Incomplete earned #24 audit")
    record = saved(source, False)
    tick, row, state, _ = record
    capture = state_lines(state, True)
    check(tick == proof["rescue"]["grant"] < proof["contact"]["tick"] and proof["contact"]["key"] == 12
          and (source/"checkpoint.log").read_text().splitlines()[-1] == "CAPTURE "+row.decode().strip()+" CAGE"
          and (source/"checkpoint-state.log").read_text().splitlines()[-len(capture):] == capture
          and math.dist(transport.positions(record)[0], earned.CAGE) < 9 and files == route.hashes(source),
          "Expected native pre-contact CAGE generation")
    return dict(source=source.name, files=files, base=tick, original_contact=proof["contact"]["tick"],
                revision=REVISION), record


class Pilot(gate.Pilot):
    """Wait for P1's replay, then send P2 from the saved lower spawn to #47.

    On the cold launch P1 starts at #47. Reuse the nine real crossings and
    walk to the original firing lane. Neither route needs to fire.
    """
    def __init__(self, cold):
        super().__init__(1 if cold else 2, revision=3)
        self.cold = cold
        self.contact = self.arrived = self.depart = None
        self.reached = []
        self.landings = []

    def observe(self, row):
        check(row["cells"][26] & earned.RESCUE, "Lost rescue 843")
        if row["cells"][0] & earned.DROP:
            self.contact = self.contact or row["tick"]
        else:
            check(not self.cold and not self.contact, "Lost generated 12")

    def step(self, level, frame, free, poses):
        check(level == LEVEL and not self.stop and free, "Interrupted visit or frames after stop")
        t, i = frame.tick, self.index
        pos = frame.xyz[i]
        if self.frames:
            check(all(math.dist(a, b) < 1 for a, b in zip(self.frames[-1].xyz, frame.xyz)),
                  "Discontinuous party position")
        if not self.depart:
            if not self.contact or t-self.contact < hub.SETTLE or poses[0] >> 16 not in (0, 3):
                self.frames.append(frame)
                if len(self.frames) >= 480:
                    self.stop = "not_ready"
                return IDLE
            self.depart = self.leg_start = t
        if self.arrived:
            self.frames.append(frame)
            if t-self.arrived >= TAIL and frame.held == IDLE:
                self.stop = "observation_end"
            return IDLE
        if not self.cold:
            return super().step(frame, free, poses)
        self.frames.append(frame)
        if t-self.leg_start > 250 or pos[2] < -7.9:
            self.stop = "blocked_return"
            return IDLE
        if self.crossing < len(gate.CROSSINGS):
            command = self.cross_step(frame, pos, poses[i] >> 16)
            if self.crossing > len(self.landings):
                self.landings.append(t)
            return command
        j = len(self.reached)
        target = RETURN[j]
        radius = .6 if j == len(RETURN)-1 or 3 <= j <= 5 else .95 if j >= len(RETURN)-len(earned.BRANCH) else 1.35
        if math.dist(pos[:2], target) > radius:
            return self.command(route.steer(pos, target))
        self.reached.append(t)
        self.leg_start = t
        if len(self.reached) == len(RETURN):
            self.arrived = t
            return IDLE
        return self.command(route.steer(pos, RETURN[j+1]))

    def east_step(self, frame, pos, clip, age):
        if not self.floor or self.leg < len(gate.LOWER)-2:
            return super().east_step(frame, pos, clip, age)
        if math.dist(pos, gate.EAST_MARKER) < 1.48:
            self.arrived = frame.tick
            return IDLE
        j = len(self.reached)
        if j < len(LANE)-1 and math.dist(pos[:2], LANE[j]) < .65:
            self.reached.append(frame.tick)
            j += 1
        if frame.tick-self.leg_start > 240:
            self.stop = "blocked_47"
            return IDLE
        return self.command(route.steer(pos, LANE[j]))

    def snapshot(self):
        return dict(stop=self.stop, shared_ticks=len(self.frames), key12=self.contact, depart=self.depart,
                    floor=self.floor, leg=self.leg, landings=self.landings, reached=self.reached,
                    arrived=self.arrived, last_xyz=self.frames[-1].xyz[self.index] if self.frames else None)


def restored(folder, previous, before, cold, *, gated=True):
    tick, row, state, _ = before
    entry = (previous/"checkpoint-state.entry").read_bytes()
    initial = folder/"initial"
    check((initial/"restore.txt").read_bytes() == (initial/"checkpoint.txt").read_bytes() == row
          and (initial/"checkpoint-state.bin").read_bytes() == state
          and (initial/"checkpoint-state.entry").read_bytes() == entry
          and (initial/"restore-result.txt").read_bytes() == b"OK\n", "Wrong or unacknowledged initial CP2")
    after = saved(folder, True)
    slot = Progress.for_campaign(folder/"campaign.json", 5)
    original, current = route.hashes(previous), route.hashes(folder)
    changed = {k for k in original.keys() | current.keys() if original.get(k) != current.get(k)}
    log = ["OPENING Learn_30 RELEASE"] if gated else []
    log.append("RESTORE "+row.decode().strip()+" WIPE")
    applied = state_lines(state)
    if cold:
        check(after == before and not changed, "Cold visit changed saved progress")
    else:
        check(after[0] > tick and cp.retains_generation(before, *after[1:3], entry, MAP)
              and slot.backup.read_bytes() == before[3]
              and changed == {slot.path.name, slot.backup.name, slot.earned.name},
              "Unexpected campaign change or lost prior generation")
        log.append("CAPTURE "+after[1].decode().strip()+" OVERLAP")
        applied.extend(state_lines(after[2], True))
    for path in (folder, folder/"final"):
        check((path/"checkpoint.log").read_text().splitlines() == log
              and (path/"checkpoint-state.log").read_text().splitlines() == applied
              and (path/"checkpoint.txt").read_bytes() == after[1]
              and (path/"checkpoint-state.bin").read_bytes() == after[2]
              and (path/"checkpoint-state.entry").read_bytes() == entry
              and not any((path/k).exists() for k in ("wipe.txt", "campaign-rules-error.txt", "transition.txt",
                          "transition.tmp", "exit-proof.txt", "checkpoint-state.exit", "world.txt", "life.log")),
              "Missing exact native application or unexpected save, override or exit")
    return after


def replay(folder, path, clock, samples, before, cold):
    pilot = Pilot(cold)
    i = pilot.index
    writes = transport.writes(folder, samples)
    check(writes and all(seat == i+1 for seat, _ in writes), "Competing or missing writer")
    heads = transport.headings(path, LEVEL, clock)
    support = learn31_route.native_support(path, i+1, max(clock.values()))
    ground = {t for t, local in clock.items() if local in support}
    owners, applied, axes = None, 0, set()
    first, last = min(samples), max(samples)
    world, = folder.glob("session-*.world.log")
    with world.open("rb") as stream, patch.object(learn31_route, "LEVEL", LEVEL):
        native = hub.host_frames(stream, first, last)
        for t, row in samples.items():
            parts = next(native, None)
            check(parts, "Missing host WORLD")
            frame, free, owners, seq = learn31_route.host_frame(row, parts, owners, writes, i)
            if t == first:
                check(frame.held == IDLE and frame.xyz == transport.positions(before), "Wrong first CP2 roster")
            if frame.held[i]:
                check(seq >= applied, "Replayed input")
                applied = seq
                if (i+1, frame.held[i], owners[i], seq) in heads.get(t, ()):
                    axes.add(t)
            pilot.observe(row)
            command = pilot.step(row["level"], frame, free, row["pose"])
            check(list(command) == row["sent"], f"Wrong command at {t}")
        # The host can run beyond the common peer watermark on shutdown.
        for raw in stream:
            if raw.startswith((b"FLAGS ", b"CELLS ", b"CREDIT ")):
                tag, tick, *values = raw.split()
                check(int(tick) > last and list(map(int, values)) == samples[last][tag.decode().lower()],
                      "Inventory changed after shared observation")
    check(pilot.stop == "observation_end" and all(t in ground and not any(samples[t]["held"])
          for t in range(last-44, last+1)), "Truncated visit or unsupported finish")
    return pilot, owners, axes, ground


def owned_branch(visit, interactions, ai, wire, cold):
    edges = [(local, key[1:]) for _, local, key in visit["rows"] if key[1] == 24 and key[4] == 0]
    check(len(edges) == 1 and edges[0][1] == (24, 17, 22, 0, 1, 4) and edges[0][0] in wire,
          "Missing owned #24 I1 -> I4 or second break")
    local = edges[0][0]
    events = [r for r in interactions if r[0].startswith("CAGE_")]
    check(all(len(r) == 8 and r[:2] == ["CAGE_RULE", MAP] and r[3] in ("24", "52") for r in events)
          and [r for r in events if r[3] == "24"] == [["CAGE_RULE", MAP, str(local), "24", "1", "4", "0", "0"]],
          "Unexpected rescue, shooter or cage rule")
    calls = [(r[0], int(r[1]), r[4]) for r in ai if r[2] == "24" and r[4] in
             ("eFunc_GetBooleanInArray", "eFunc_GenerateObject", "eProc_SetBooleanInArray", "eProc_ChangeMyComport")]
    expected = ["eFunc_GetBooleanInArray"]*2
    if not cold:
        expected.append("eFunc_GenerateObject")
    check(calls == [(MAP, local, name) for name in expected+["eProc_ChangeMyComport"]],
          "Wrong #24 ownership probes or generator count")
    return wire[local]


def credits(lines, samples, wire, baseline, lease, wake, cold):
    flags, cells, credit = map(list, baseline)
    events = list(lines)
    contact = None
    if cold:
        check(not events, "Second credit on cold restart")
    else:
        check(len(events) == 1 and len(events[0]) == 16 and events[0][:2] == ["GLUM", MAP],
              "Expected only one generated contact")
        local, seat, owner, serial, *delta = map(int, events[0][2:])
        check(local in wire and wake < wire[local] and (seat, owner) == (1, lease) and lease > 0
              and 0 < serial < 2**64 and delta == [24, 843, 12, 1, 48, 47, 2, 3, 3, 3],
              "Unbound replay GLUM or changed counters")
        contact = dict(tick=wire[local], serial=serial, lease=owner, key=12)
    for t, row in samples.items():
        if contact and t == contact["tick"]:
            cells[0] |= earned.DROP
            flags[2] += 1
            credit[0] += 1
            credit[2] += 1
        check((row["flags"], row["cells"], row["credit"]) == (flags, cells, credit),
              f"Unmatched World or CREDIT at {t}")
    return contact


def physical(path, samples, wake, contact, *, gated=False):
    """Track the independent pool serial, not the GLUM allocation counter."""
    first = min(samples)
    child, previous, last = None, {}, None
    for frame in pool_frames(path, path.stem):
        t = frame.tick
        # A gated restore has an initialized pool at the first wire tick;
        # the original fresh arrival initializes it one publication later.
        check(t == (first+int(not gated) if last is None else last+1), "Broken pool clock")
        live = {item.serial: item.position for item in frame.items
                if (item.family, item.model) == ("Lums", "Alw_Lums_Model")}
        for uid in live.keys()-previous.keys():
            if math.dist(live[uid], earned.CAGE) < 4:
                check(contact and t == wake and not child, "Unexpected #24 pool generation")
                child = uid
        if child in previous and child not in live:
            check(t == contact["tick"] and min(math.dist(previous[child], samples[k]["xyz"][0])
                  for k in (t-1, t)) < 4, "Wrong physical retirement or player")
        last, previous = t, live
    check(last and last >= max(samples) and bool(child) == bool(contact) and child not in previous,
          "Missing pool frames, birth or retirement")
    return child


def course(folder, path, clock, pilot, samples, axes, ground, wake, contact, after):
    i = pilot.index
    end = max(samples)
    driven = {t for t in axes if t in ground and math.dist(samples[t]["xyz"][i], samples[t-1]["xyz"][i]) > .01}
    saves = [r for r in rows(path.with_suffix(".life.log")) if r[0] in ("MARKER_SAVE", "RESCUE_SAVE")]
    if pilot.cold:
        # The first three pads also report water contact, but both ground
        # predicates must hold and neither swim reflex nor mode is allowed.
        wet = {int(r[1]) for r in rows(path.with_suffix(".life.log"))
               if r[0] == "WATER1" and r[2:] == ["1", "0", "0", "1", "1", "1", "1", "1"]}
        check(not saves and len(pilot.landings) == len(gate.CROSSINGS) and len(pilot.reached) == len(RETURN)
              and wake < pilot.arrived and all(t in ground or j < 3 and clock[t] in wet
                                               for j, t in enumerate(pilot.landings))
              and all(t in ground and math.dist(samples[t]["xyz"][0], earned.CAGE) < 8
                      for t in range(end-59, end+1)), "No supported cold revisit to #24")
        for start, finish in zip([pilot.depart]+pilot.landings, pilot.landings):
            check(any(t in axes and samples[t]["held"][0] & JUMP and
                      samples[t]["xyz"][0][2] > samples[start]["xyz"][0][2]+1
                      for t in range(start, finish)), "Missing driven jump")
        for start, finish in zip([pilot.landings[-1]]+pilot.reached, pilot.reached):
            check(sum(start < t <= finish for t in driven) >= 4, "Missing driven upper walk")
        return dict(driven=len(driven), revisited=pilot.arrived)
    launch = route.analyze(folder, pilot)
    marker = marker_receipt.verify(folder, rearmed=True)
    tick = after[0]
    check(len(saves) == 1 and saves[0][:7] == ["MARKER_SAVE", MAP, str(tick), "47", "2", "15", "1"],
          "Unexpected rescue save or missing rearmed #47")
    receipt, = saves
    prior = list(map(float, receipt[10:]))
    positions = transport.positions(after)
    check(launch["outcome"] == "native_launch" and launch["recipient"] == 2 and launch["landing"]
          and contact["tick"] == pilot.contact < pilot.depart < launch["response_tick"] < pilot.grab < pilot.floor
          < tick < end-45 and pilot.move and len(pilot.reached) == len(LANE)-1 and tick in ground
          and sum(0 <= tick-t <= 20 for t in driven) >= 4
          and positions == [prior, samples[tick]["xyz"][1], prior, prior]
          and math.dist(tuple(map(float, receipt[7:10])), gate.EAST_MARKER) < .001
          and marker["checkpoint"] == tick and marker["mask"] == 15 and marker["registered_world"]
          and marker["trigger"] == dict(actor=47, seat=2, after_restore=True),
          "Missing driven P2 mushroom and rearmed #47")
    row = samples[tick]
    check(inventory(after[2]) == (row["flags"], row["cells"], row["credit"]),
          "Saved #47 inventory differs from shared capture")
    return dict(driven=len(driven), mushroom=launch["response_tick"], marker=marker)


def opening(visit, release):
    """Require the genuine portal launch or the distant-marker fall before CP2."""
    ray, portal = (1, 0, 0, 1), (75, 28, 39, 0)
    edges = [(t, key[1:]) for _, t, key in visit["rows"] if t <= release and
             (key[1:5] == ray or key[1:5] == portal and key[5] in (1, 4))]
    begin, end = [ray+(1, 14)], [ray+(3, 1), ray+(1, 4)]
    launch = [portal+(1, 4), ray+(14, 5), ray+(5, 3), portal+(4, 7)]
    check(1 < release <= 300 and [row for _, row in edges] in
          (begin+launch+end, begin+[ray+(14, 3)]+end) and edges[0][0] == 1
          and edges[-1][0] == release, "Wrong native Learn_30 control release")


def analyze(folder, previous, before, cold):
    samples = {}
    first = before[0]+1
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), first):
            check(row["tick"] == t < first+LIMIT, "Missing or excess shared frames")
            samples[t] = row
    check(samples, "Missing shared frames")
    paths, (visit,) = hub.visits(folder, hub.ONWARD, restart=True)
    path, = paths
    clock = hub.clocks(paths, first, max(samples), 0, hub.ONWARD)
    # Pre-portal-fix captures published at native tick one. Derive which
    # evidence is required from the native clock, never a missing receipt.
    gated = clock[first] != 1
    if gated:
        opening(visit, clock[first])
    after = restored(folder, previous, before, cold, gated=gated)
    wire = {v: k for k, v in clock.items()}
    pilot, owners, axes, ground = replay(folder, path, clock, samples, before, cold)
    wake = owned_branch(visit, rows(path.with_suffix(".interaction.log")), rows(path.with_suffix(".trace.ai")),
                        wire, cold)
    contact = credits(rows(path.with_suffix(".credit.log")), samples, wire, inventory(before[2]), owners[0], wake, cold)
    pool = physical(path.with_suffix(".pool.log"), samples, wake, contact, gated=gated)
    proof = course(folder, path, clock, pilot, samples, axes, ground, wake, contact, after)
    return dict(launch=path.name, restored=before[0], owners=owners, wake=wake, contact=contact, pool=pool,
                course=proof, **pilot.snapshot()), after


def audit(folder):
    folder = folder.resolve()
    start = json.loads((folder/"start.json").read_bytes())
    source = folder.parent/start["source"]
    check(folder.name.startswith("drop-restart-") and source.name == start["source"]
          and source.resolve().parent == folder.parent and all(not list(p.glob("DIAGNOSTIC-*"))
          for p in (folder, folder/"replay", folder/"cold")), "Invalid or diagnostic restart")
    manifest, before = source_proof(source)
    check(start == manifest, "Changed earned source")
    result, binary, previous = {}, None, source
    for name in PHASES:
        path = folder/name
        start = json.loads((path/"start.json").read_bytes())
        binary = binary or start["host_sha256"]
        check(re.fullmatch("[0-9a-f]{64}", binary) and
              start == dict(files=route.hashes(previous), base=before[0], limit=LIMIT, host_sha256=binary),
              "Changed staging inventory or host")
        result[name], before = analyze(path, previous, before, name == "cold")
        previous = path
    check(result["replay"]["launch"] != result["cold"]["launch"], "Reused launch")
    return dict(complete=True, **result)


async def attempt(folder, start, pilot):
    trace, common = host.engine_trace, transport.common

    def launch(env, box, level, *params):
        check(level == MAP and env.get("OSO_CAMPAIGN") == "1" and env.get("OSO_TICK_BASE") == str(start["base"])
              and (box/"restore.txt").is_file(), "Not a campaign restart")
        env["OSO_AI_WATCH"] = route.ai_watch(1, 17, 24, 47, 52)
        path = trace(env, box, level, *params)
        # Native logging is append-on-event. Preserve an explicit empty
        # channel for the no-contact visit; missing files fail the audit.
        path.with_suffix(".credit.log").touch(exist_ok=False)
        return path

    def observe(peers, tick):
        row, frame = common(peers, tick)
        pilot.observe(row)
        return row, frame

    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    with patch.dict(os.environ, clean, clear=True), patch.object(host, "engine_trace", launch), \
            patch.object(transport, "common", observe):
        await transport.attempt(folder, start, pilot)


async def record(source):
    root = (ROOT/"buildlogs/evidence").resolve()
    source = source.resolve()
    check(source.parent == root, "Use a sibling earned #24 recording")
    manifest, before = source_proof(source)
    folder = Path(tempfile.mkdtemp(prefix="drop-restart-", dir=root))
    print("Evidence", folder, flush=True)
    (folder/"start.json").write_text(json.dumps(manifest, indent=2))
    previous, binary = source, host_hash(HOST)
    result = dict(complete=False)
    pilot = None
    try:
        for name in PHASES:
            path = folder/name
            pilot = Pilot(name == "cold")
            path.mkdir()
            start = dict(files=route.hashes(previous), base=before[0], limit=LIMIT, host_sha256=binary)
            check(previous != source or start["files"] == manifest["files"], "Changed earned source")
            for filename in start["files"]:
                shutil.copyfile(previous/filename, path/filename)
            check(route.hashes(path) == start["files"] == route.hashes(previous), "Changed campaign staging")
            (path/"start.json").write_text(json.dumps(start, indent=2))
            await attempt(path, start, pilot)
            check(start["files"] == route.hashes(previous) and host_hash(HOST) == binary, "Changed source or host")
            result[name], before = analyze(path, previous, before, pilot.cold)
            previous = path
        check(route.hashes(source) == manifest["files"] and result["replay"]["launch"] != result["cold"]["launch"],
              "Changed original or reused process")
        result["complete"] = True
    except BaseException as exc:
        result.update(error=repr(exc), phase=name, pilot=pilot.snapshot() if pilot else None)
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--source", type=Path, help="Audit the pre-contact save only")
    mode.add_argument("--checkpoint", type=Path, help="Record both fresh campaign continuations")
    mode.add_argument("--audit", type=Path, help="Rebuild the chain from original evidence")
    return cli.parse_args(argv)


if __name__ == "__main__":
    args = parse_args()
    if args.checkpoint:
        asyncio.run(record(args.checkpoint))
    else:
        report = audit(args.audit) if args.audit else source_proof(args.source.resolve())[0]
        print(json.dumps(report, indent=2, allow_nan=False))
