"""Resume R17's earned Bast_20 entry, walk P2 to #110 and optionally lure #53.

python -B -m qa.bast20_route --audit-arrival buildlogs/evidence/learn31-lake-cen0b547
python -B -m qa.bast20_route --arrival buildlogs/evidence/learn31-lake-cen0b547 [--onward]
python -B -m qa.bast20_route --audit buildlogs/evidence/bast20-route-...

Only the second command launches a host. #110 requires a durable native CP2;
the onward goal also requires the panel, trapdoor and a supported cave landing.
"""
import argparse
import asyncio
import hashlib
import json
import math
import tempfile
from pathlib import Path
from unittest.mock import patch

from net import checkpoints as cp, host
from qa import hub_destination as hub, learn30_exit as exit30, learn30_route as route
from qa import learn31_lake as lake, learn31_route as visit31, marker_receipt
from qa.checkpoint_live import world_fields
from qa.controls_live import IDLE, ROOT, check, motion
from qa.parallel_live import HOST, host_hash
from qa.progress_events import EMPTY_CREDIT, FLAGS, WORDS
from world.pooled_carry import replay as pool_frames


MAP, LEVEL = "Bast_20", "bast_20"
SOURCE = "learn31-lake-cen0b547"
FILES_SHA = "a3a3da0a8d8fdf2eafd35a3557e9a34b085c188c5f8b34b7060d72c4ca27f48d"
ENTRY_SHA = "b68a133f4f7c1abc327cd497b81c3d9da8da5467de4e218668cffeb8e4e3cdda"
WATCH = route.ai_watch(20, 102, 106, 110, 53, 44, 56, 75)
REVISION = 2
REVISIONS = (1, REVISION)
# #102 I2 r1 at 0x124de7: SetBooleanInArray(World[42], d49=1094, 1).
MOVIE_WORD, MOVIE_BIT = divmod(1094-1, 32)
SPAWN = (9.48654, 71.37386, -41.06202)
GUEST = (9.4789, 71.38, -62.39026)
HERO = (16.8255, 69.09695, -61.32786)
CHECKPOINT = (24.826685, 69.11364, -59.776077)
PANEL = (48.38556, 52.09212, -54.32524)
DOOR = (48.75338, 59.30161, -56.55074)
# #53's settled WORLD position, not its initial transform. I14 samples
# distance < d9 (50) every eight frames. R18/R19: I14->13 at 763,
# releases 872/1028/1180/1336. The third flight takes ~99 more frames.
PIRATE = (52.8431, 32.1346, -44.2993)
THIRD_THROW = 417  # relative to crossing into range; allow for polling
CADENCE = 156
REFUGE = (48.2, 59.7)  # solid apron north of 0x94f84:52--54
# Bast_20.sna 0x91820:6/0/1 -> 1/0/14 -> 14/15/1. The marker
# is ~0.3 above the ramp. Stop inside it for stationary support.
APPROACH = (("ramp", 18, 70, -61.25), ("marker", *CHECKPOINT))
# 0x94f84:8/7/6 -> 4/60/6 -> 4/5/58 -> 4/52/5 -> 54/5/52.
# #56's *root* is north of its lid. #44 is over the actual shaft.
ONWARD = (("rise", 34, 66, -58.52), ("bend", 42, 61, -56.96),
          ("rim", 47.8, 56.3, -55.25), ("panel", *PANEL))
# Stop on 0x80d28:8/11/12, before the next checkpoint (#75).
CAVE = (48.4, 52, -79.72)


def source_files(source):
    check(source.name == SOURCE and source.resolve().name == SOURCE and not list(source.glob("DIAGNOSTIC-*")),
          "Expected the original R17 lake arrival")
    files = route.hashes(source)
    check(hashlib.sha256(json.dumps(files, sort_keys=True).encode()).hexdigest() == FILES_SHA
          and host_hash(source/"start.json") == "2ba4e8aa0ff90e620841bde155ae40faa43ad41e0bf8b17e0100a65befe959c2"
          and host_hash(source/"frames.jsonl") == "86200208456219b68aba6e5a8dc6c5496ac67e9f68f88f77576181389a052221",
          "Changed R17 campaign, manifest or shared frames")
    return files


def source_proof(source):
    files = source_files(source)
    proof = lake.audit(source)  # Recursive earned chain, never summary.json.
    check(proof["complete"] and proof["shelf_complete"] and proof["stop"] == "observation_end"
          and proof["seat"] == proof["exit"]["seat"] == 2 and proof["exit"]["actor"] == 56
          and proof["restored"] == 2124 and proof["exit_tick"] == 3886 and proof["arrival"] == 3887
          and proof["revision"] == 7 and proof["opening"] == dict(entry_end=300, scene_end=612),
          "Incomplete earned P2 crossing")
    before = hub.saved(source)
    game, entry, _, record = before
    check(game.level == MAP and game.previous == "Learn_31" and game.revision == 7
          and game.entry == (11, 1, 2) and not record
          and host.recovery_report(source/"campaign.json", game)["selected"] == "entry"
          and cp.valid_entry(entry, MAP, proof["exit_tick"]) and hashlib.sha256(entry).hexdigest() == ENTRY_SHA
          and entry == (source/"final/checkpoint-state.entry").read_bytes()
          and files == source_files(source), "Expected fresh primary Bast_20 entry 11/1/2")
    # OSP2 retains the exit tick. This is a new listener without a Bast_20 CP2.
    return dict(mode="earned", source=SOURCE, files=files, seat=2, base=0, revision=REVISION,
                exit_tick=proof["exit_tick"], entry=list(game.entry), entry_sha256=ENTRY_SHA), before


def stage(source, folder):
    manifest, before = source_proof(source)
    for name in manifest["files"]:
        with (folder/name).open("xb") as out:
            out.write((source/name).read_bytes())
    check(source_files(source) == route.hashes(folder) == manifest["files"], "Changed staging source")
    return manifest, before


def inventory(state):
    fields = world_fields(state)
    return [int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS]


def first_frame(row, entry):
    check(row["level"] == LEVEL and row["tick"] == 1 and tuple(row["held"]) == IDLE
          and len(row["xyz"]) == 4 and all(math.dist(p, SPAWN) < .02 for p in row["xyz"])
          and tuple(row["credit"]) == EMPTY_CREDIT and list(row["hp"]) == [12]*4
          and row["flags"]+row["cells"] == inventory(entry), "Wrong spawn or imported Bast_20 World")


def verify_entry(folder, before, files):
    check(not folder.name.startswith("diagnostic-") and not list(folder.glob("DIAGNOSTIC-*"))
          and not any((folder/name).exists() for name in (
              "wipe.txt", "transition.txt", "transition.tmp", "transition-entry.txt", "exit-proof.txt",
              "campaign-rules-error.txt", "restore.txt", "restore-result.txt", "restore-previous.txt",
              "checkpoint-state.previous", "checkpoint-state.exit", "world.txt", "life.log",
              "collectibles.entry", "collectibles.exit")), "Unexpected restore, boundary or alternate evidence")
    game, entry, ledger, record = hub.saved(folder)
    staged = route.hashes(folder)
    check(game.snapshot == before[0].snapshot and entry == before[1] == (folder/"checkpoint-state.entry").read_bytes()
          and ledger == before[2] and all(staged.get(k) == v for k, v in files.items() if k != "campaign.json.recovery"),
          "Changed campaign, ledger or native entry")
    events = (folder/"checkpoint.log").read_text().splitlines()
    expected = ["ENTRY Bast_20 PLAYER"]
    if record:
        check(host.recovery_report(folder/"campaign.json", game)["selected"] == "primary"
              and record[1].startswith(b"CP2 Bast_20 ")
              and record[1:3] == ((folder/"checkpoint.txt").read_bytes(), (folder/"checkpoint-state.bin").read_bytes())
              and cp.retains_progress(MAP, record[2], entry), "Not the durable primary Bast_20 CP2")
        expected.append("CAPTURE "+record[1].decode("ascii").strip()+" OVERLAP")
    else:
        check(not (folder/"checkpoint.txt").exists() and not (folder/"checkpoint-state.bin").exists(),
              "Uncommitted checkpoint")
    check(events == expected, "Missing entry or unexpected checkpoint operation")
    return record


class Pilot:
    """Only the live P2 pose, echoed controls and scene/lock state guide movement."""
    def __init__(self, onward=False, revision=1):
        # The separately versioned CP2 cave pilot embeds the v1 approach.
        # Fresh entry recordings and their replays select explicitly.
        check(type(revision) is int and revision in REVISIONS, "Unknown Bast_20 pilot revision")
        self.revision = revision
        self.onward = onward
        self.course = APPROACH+ONWARD if onward else APPROACH
        self.stop = self.started = self.previous = self.scene = self.drop = self.bait = None
        self.ready = self.idle = 0
        self.reached = {}
        self.in_range = self.retreat = self.clear = self.reentry = None

    @property
    def target(self):
        return self.course[min(len(self.reached), len(self.course)-1)]

    def observe(self, row):
        if row["scene"]:
            check(self.scene in (None, row["scene"]) and not self.started, "Unexpected scene")
            self.scene = row["scene"]

    def step(self, level, frame, free, poses):
        check(level == LEVEL and not self.stop and not any(frame.held[j] for j in (0, 2, 3)),
              "Unexpected visit, competing seat or frames after stop")
        t, pos = frame.tick, frame.xyz[1]
        previous, self.previous = self.previous, pos
        if not self.started:
            # EGATE is not the entrance. The scene starts well AFTER landing.
            settled = (self.scene and free and frame.held == IDLE and previous
                       and math.dist(previous, pos) < .04 and math.dist(pos, GUEST) < 1
                       and math.dist(frame.xyz[0], HERO) < 1
                       and all(poses[j] >> 16 in (0, 3, 70) for j in (0, 1)))
            self.ready = self.ready+1 if settled else 0
            if self.ready < hub.SETTLE:
                return IDLE
            self.started = t
        if not free or math.dist(pos, previous) >= 1:
            self.stop = "lost_control" if not free else "discontinuity"
            return IDLE
        name, *goal = self.target
        if self.revision >= 2 and self.onward and not self.in_range and math.dist(pos, PIRATE) < 50:
            self.in_range = t
        if name == "panel":
            return self.lure(frame, pos, previous)
        if t-next(reversed(self.reached.values()), self.started) > 300:
            self.stop = "blocked_"+name
            return IDLE
        if name == "marker":
            if math.dist(pos, goal) < .95:
                self.idle = self.idle+1 if frame.held == IDLE and math.dist(pos, previous) < .04 else 0
                # Put throw two back on the bend, rather than within blast
                # range of the panel while we are still standing on it.
                if self.idle == (100 if self.onward and self.revision >= 2 else 60):
                    self.reached[name] = t
                    self.idle = 0
                    if not self.onward:
                        self.stop = "observation_end"
                return IDLE
            self.idle = 0
        elif math.dist(pos, goal) < 1.15:
            self.reached[name] = t
            goal = self.target[1:]
        return (0, route.steer(pos, goal), 0, 0)

    def lure(self, frame, pos, previous):
        # Only actual descent can switch to cave steering.
        t = frame.tick
        if t-self.reached["rim"] > 1200 or pos[2] < -81:
            self.stop = "missed_cave" if self.drop else "blocked_trapdoor"
            return IDLE
        if pos[2] < -57:
            self.drop = self.drop or t
        if self.drop:
            if math.dist(pos[:2], CAVE[:2]) > 4 or t-self.drop > 240:
                self.stop = "off_shaft"
                return IDLE
            landed = math.dist(pos, CAVE) < 1.6 and frame.held == IDLE and math.dist(pos, previous) < .04
            self.idle = self.idle+1 if landed else 0
            if self.idle >= 60:
                self.stop = "observation_end"
            if math.dist(pos[:2], CAVE[:2]) < 1.2:
                return IDLE
            return (0, route.steer(pos, CAVE), 0, 0)
        if self.revision >= 2:
            return self.dodge(t, pos)
        if math.dist(pos[:2], PANEL[:2]) < .9:
            self.bait = self.bait or t
            return IDLE
        return (0, route.steer(pos, PANEL), 0, 0)

    def dodge(self, t, pos):
        # The barrel snapshots the target once. Flash I4 uses only the
        # first non-Ray contact: leave #44 alone in its zone for the blast.
        check(self.in_range, "Missing pirate approach")
        age = t-self.in_range-THIRD_THROW
        if age >= CADENCE+110:
            self.stop = "blocked_trapdoor"
            return IDLE
        if 20 <= age < CADENCE+20:
            if not self.bait:
                self.stop = "missed_bait"
                return IDLE
            self.retreat = self.retreat or t
            if math.dist(pos[:2], REFUGE) < .7:
                self.clear = self.clear or t
                return IDLE
            return (0, route.steer(pos, REFUGE), 0, 0)
        if age >= CADENCE+20:
            if not self.clear:
                self.stop = "blocked_retreat"
                return IDLE
            self.reentry = self.reentry or t
        if math.dist(pos[:2], PANEL[:2]) < .9:
            self.bait = self.bait or t
            return IDLE
        return (0, route.steer(pos, PANEL), 0, 0)

    def snapshot(self):
        result = dict(stop=self.stop, started=self.started, reached=self.reached, last_xyz=self.previous,
                      target="cave" if self.drop else self.target[0], bait=self.bait, drop=self.drop)
        if self.revision >= 2:
            result.update(in_range=self.in_range, retreat=self.retreat, clear=self.clear, reentry=self.reentry)
        return result


def opening(visit, rows, clock, started, writes):
    check(started and started >= hub.SETTLE, "No settled Bast_20 release")
    release = started-hub.SETTLE+1
    result = lake.opening(visit, clock[release])
    (begin, _, _), (end, _, _) = visit["entries"]
    (movie, (_, _, token)), (finish, _) = [
        (local, visit["automatic"][line]) for line, local, _ in visit["rows"] if line in visit["automatic"]]
    check(0 < begin < movie < end < finish <= clock[release] and token
          and all(row["scene"] == (token if movie <= clock[t] < finish else 0) for t, row in rows.items())
          and all(tuple(rows[t]["held"]) == IDLE and (t == started or tuple(rows[t]["sent"]) == IDLE)
                  for t in range(min(rows), started+1)), "Unbound opening token or premature input")
    edges = {(local, key[1:]) for _, local, key in visit["rows"]}
    check({(begin, (106, 29, 54, 0, 4, 2)), (end, (106, 29, 54, 0, 2, 3)),
           (movie, (102, 35, 50, 0, 6, 4)), (finish, (102, 35, 50, 0, 4, 2)),
           (finish, (1, 0, 0, 1, 14, 4))} <= edges, "Missing native opening handoff")
    check(len(writes) == 1 and finish < writes[0] <= clock[started]
          and all(bool(row["cells"][MOVIE_WORD] & (1 << MOVIE_BIT)) == (clock[t] >= writes[0])
                  for t, row in rows.items()), "Missing or premature #102 World key 1094")
    return dict(result, entry_begin=begin, scene_begin=movie, release=release, key1094=writes[0])


def actors(data):
    active = set()
    expected = {110: (b"GenCheckpoint", b"CHR_CheckP", CHECKPOINT),
                44: (b"sparadrap_metal", b"STN_sparadrap_m", PANEL),
                56: (b"porte_bois", b"CEB_porte_bois", DOOR)}
    seen = set()
    for item in data[4:]:
        fields = item.split(b",")
        uid = int(fields[0])
        if uid not in expected:
            continue
        family, model, pos = expected[uid]
        check(uid not in seen and fields[1:3] == [family, model]
              and math.dist(tuple(map(float, fields[6:9])), pos) < .002, f"Changed #{uid} identity")
        seen.add(uid)
        if int(fields[3]) & 0x17 == 6:
            active.add(uid)
    return active


def replay(folder, path, start, rows, clock):
    sent = exit30.writes(folder, rows)
    check(all(seat == 2 for seat, _ in sent), "Competing writer")
    heads = exit30.headings(path, LEVEL, clock) if path.with_suffix(".heading.log").exists() else {}
    frames, axes, visible = {}, set(), {}
    owners = movement = None
    applied = 0
    pilot = Pilot(start["onward"], start["revision"])
    world, = folder.glob("session-*.world.log")
    with world.open("rb") as stream, patch.object(exit30, "SOURCE", LEVEL):
        native = hub.host_frames(stream, 1, len(rows))
        for t, row in rows.items():
            parts = next(native, None)
            check(parts, f"Missing host frame at {t}")
            frame, free, owners = exit30.host_frame(row, parts, owners, None, sent)
            frames[t] = frame
            visible[t] = actors(parts[b"WORLD"])
            check(row["cells"][0] & 64, f"Lost forest key at {t}")
            pilot.observe(row)
            command = pilot.step(row["level"], frame, free, row["pose"])
            if t == start["limit"] and not pilot.stop:
                pilot.stop, command = "limit", IDLE
            check(list(command) == row["sent"], f"Changed pilot command at {t}")
            if frame.held[1]:
                seq = int(parts[b"SAMPLES"][3])
                check(seq >= applied, f"Replayed input sequence at {t}")
                applied = seq
                if (2, frame.held[1], owners[1], seq) in heads.get(t, ()):
                    axes.add(t)
            if not movement and pilot.started and t >= pilot.started+12 and t in axes:
                window = [frames[k] for k in range(t-11, t+1)]
                if all(f.held == frame.held for f in window):
                    measured = motion(window, 1)
                    if measured["moved"]:
                        movement = measured
        check(pilot.stop, "Truncated visit before stop")
        generation, support = exit30.guest_ground(path, clock, frames, 2, len(rows))
    check(generation == owners[1], "Wrong P2 mechanics generation")
    dry = visit31.native_support(path, 2, clock[len(rows)])
    grounded = {t for t, local in clock.items() if local in dry and (t in support or t == len(rows))}
    result = dict(owners=owners, lease=owners[1], movement=movement, shared_ticks=len(rows),
                  last_clip=rows[len(rows)]["pose"][1] >> 16, last_supported=len(rows) in grounded,
                  closest_marker=min(math.dist(f.xyz[1], CHECKPOINT) for f in frames.values()), **pilot.snapshot())
    return result, frames, axes, grounded, visible


def travel(frames, axes, grounded, begin, end, name):
    count = sum(1 for t in range(begin+1, end+1) if t in axes and t in grounded and frames[t].held[1] & 15
                and math.dist(frames[t-1].xyz[1], frames[t].xyz[1]) > .01)
    check(count >= 5, "Missing driven supported travel to "+name)
    return count


def checkpoint(folder, record, rows, result, grounded, visible):
    check(record, "Reached the marker without a durable CP2")
    receipt = marker_receipt.verify(folder)
    tick = receipt["checkpoint"]
    release = result["reached"]["marker"]
    check(receipt["level"] == MAP and receipt["registered_world"] and receipt["mask"] == 15
          and receipt["trigger"] == dict(actor=110, seat=2, after_restore=False)
          and receipt["proximity"] == [(110, 2)] and tick == record[0]
          and result["reached"]["ramp"] < tick <= release and tick in grounded and 110 in visible[tick]
          and math.dist(rows[tick]["xyz"][1], CHECKPOINT) <= 1.501, "Missing supported owned #110")
    check(inventory(record[2]) == rows[tick]["flags"]+rows[tick]["cells"]
          and list(cp.HEADER.unpack_from(record[2])[3:6]) == rows[tick]["credit"],
          "Wrong #110 World or credits")
    # P2 alone was in range. The other three saved positions must be the
    # same support sample that marker_receipt verified in P2's live history.
    life, = folder.glob("*.life.log")
    with life.open() as stream:
        save, = [line.split() for line in stream if line.startswith("MARKER_SAVE ")]
    saved = exit30.positions(record)
    check(saved[0] == saved[2] == saved[3] == list(map(float, save[10:]))
          and saved[1] == rows[tick]["xyz"][1], "Wrong #110 regroup positions")
    check(all(t in grounded and tuple(rows[t]["held"]) == IDLE for t in range(release-59, release+1)),
          "Missing supported marker release")
    return receipt


def scripts(path, visit, clock):
    """Keep #53's selection, panel acceptance and door action distinct."""
    edges = {uid: [] for uid in (44, 56, 53, 110)}
    last = clock[max(clock)]
    for _, local, key in visit["rows"]:
        if key[1] in edges and not key[4] and local <= last:
            edges[key[1]].append([local, *key[5:]])
    hits, opened, generated, reads, movie_writes = [], [], [], [], []
    events = {}
    initialized = False
    with path.with_suffix(".trace.ai").open() as stream:
        for line in stream:
            level, local, actor, rule, node, value = line.split()
            check(level == MAP and node not in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"),
                  "Unexpected script visit or departure")
            t = int(local)
            if t > last:
                continue
            if actor == "20" and t == 1 and node == "eProc_KillPerso":
                initialized = True
            if (actor, rule, node, value) == ("102", "1", "eProc_SetBooleanInArray", "-1"):
                movie_writes.append(t)
            if actor == "44" and rule == "1":
                events.setdefault(t, []).append((node, value))
                if node == "eProc_ChangeManyCustomBits":
                    hits.append(t)
            if (actor, rule, node, value) == ("56", "1", "eCond_IsCustomBitSet", "1"):
                opened.append(t)
            if actor == "53" and node == "eFunc_GenerateObject":
                generated.append(t)
    check(initialized and edges[110] and edges[110][0][1:] == [1, 2], "Missing World or #110 initialization")
    target = path.with_suffix(".target.log")
    if target.exists():
        with target.open() as stream:
            for line in stream:
                kind, level, tick, uid, family, seat, *data = line.split()
                check(kind == "TARGET" and level == MAP, "Wrong target visit")
                if uid == "53" and seat == "2" and int(data[4]) and int(tick) <= last:
                    distances = list(map(float, data[:4]))
                    check(family == "pirate_sbire" and 0 <= distances[1] < distances[0]
                          and distances[1] <= min(distances[2:]), "Ambiguous P2 pirate selection")
                    reads.append(int(tick))
    # Distinguish the I12 barrel request from the pirate's other generators.
    throws = [t for t in generated if next((state for local, _, state in reversed(edges[53])
                                            if local < t), None) == 12]
    return dict(edges=edges, panel_writes=hits, door_checks=opened, barrel_requests=throws,
                p2_throw_reads=[t for t in throws if t in reads],
                movie_writes=movie_writes, p2_reads=len(reads), first_read=next(iter(reads), None)), events


def landings(path, visit, clock, native):
    """Local ticks. Follow allocations, not reusable slots or nearest flashes."""
    pool = path.with_suffix(".pool.log")
    with pool.open() as stream:
        actors = {int(a[2]): 65537+int(a[3]) for a in map(str.split, stream) if a[0] == "SPAWN"}
    last = clock[max(clock)]
    edges = {(local, *key[1:]) for _, local, key in visit["rows"] if local <= last}
    previous, launches, blasts = {}, {}, {}
    watermark = 0
    for frame in pool_frames(pool, path.stem):
        t = frame.tick
        if t > last:
            break
        check(not watermark or t == watermark+1, "Overlapping pool visits")
        watermark = t
        current = {item.serial: item for item in frame.items}
        for uid, item in current.items():
            if uid in previous:
                if uid in blasts:
                    check(item == previous[uid], "Moved or carried explosion")
                    blasts[uid]["last"] = t
                continue
            actor = actors[uid]
            if (item.family, item.model) == ("tonneau_boum", "OLD_alw_tonneau"):
                if t in native["barrel_requests"] and (t, actor, 11, 14, 0, 1, 2) in edges:
                    launches[uid] = t
            elif (item.family, item.model) == ("Flash", "Alw_Explosion_m") and not item.carrier:
                retired = [k for k in previous.keys()-current.keys() if k in launches
                           and previous[k].position == item.position and not previous[k].carrier]
                if len(retired) == 1:
                    barrel, = retired
                    active = next((s for s in (t, t+1) if (s, actor, 10, 10, 0, 1, 4) in edges), None)
                    blasts[uid] = dict(throw=launches[barrel], barrel=barrel, flash=uid,
                                       impact=t, active=active, last=t, xyz=item.position,
                                       panel_distance=math.dist(item.position, PANEL))
        previous = current
    check(watermark == last, "Incomplete Bast_20 pool evidence")
    return list(blasts.values())


def prove_dodge(result, clock, frames, axes, grounded):
    native, hit = result["native"], result["trapdoor"]["hit"]
    retreat, clear, reentry = result["retreat"], result["clear"], result["reentry"]
    check(retreat and clear and reentry and result["bait"] < retreat < clear < reentry < result["drop"],
          "Missing retreat and return")
    candidates = [b for b in native["landings"] if b["throw"] in native["p2_throw_reads"]
                  and clock[result["bait"]] <= b["throw"] < clock[retreat]
                  and b["active"] and clock[clear] <= b["impact"] <= b["active"] <= hit <= b["last"]
                  and b["last"] < clock[reentry] and b["panel_distance"] < 5]
    check(len(candidates) == 1, "Missing unique aimed barrel explosion at #44")
    blast, = candidates
    check(all(math.dist(frames[t].xyz[1], blast["xyz"]) > 5 for t in range(clear, reentry))
          and reentry in grounded, "P2 did not clear the explosion")
    result["driven"]["retreat"] = travel(frames, axes, grounded, retreat, clear, "refuge")
    result["driven"]["return"] = travel(frames, axes, grounded, reentry, result["drop"], "shaft")
    result["trapdoor"]["explosion"] = blast


def trapdoor(result, events, clock, frames, grounded, visible):
    native, drop = result["native"], result["drop"]
    edges = native["edges"]
    check(drop and result["bait"] and result["bait"] < drop
          and len(native["panel_writes"]) == len(native["door_checks"]) == 1
          and [edge[1:] for edge in edges[44]] == [[1, 2], [2, 3]]
          and [edge[1:] for edge in edges[56]] == [[1, 2], [2, 3]], "Missing native panel or door activation")
    hit, opened = native["panel_writes"][0], native["door_checks"][0]
    begin = result["reached"]["rim"]
    required = [("eCond_HitByCollider", "1"), ("eFunc_GetColliderReal", "-1"),
                ("eCond_GreaterOrEqual", "1"), ("eFunc_GetColliderType", "-1"),
                ("eCond_Equal", "1"), ("eProc_ChangeManyCustomBits", "-1")]
    calls = events[hit]
    names = {node for node, _ in required}
    check([op for op in calls if op[0] in names] == required
          and clock[begin] <= hit <= opened == edges[56][-1][0] < clock[drop]
          and hit < edges[44][-1][0] <= clock[drop] and native["first_read"] and native["first_read"] < hit
          and any(native["first_read"] <= t < hit for t in native["barrel_requests"])
          and {44, 56} <= visible[begin], "Unbound panel threshold, pirate activity or trapdoor signal")
    end = max(frames)
    check(all(t in grounded and frames[t].held == IDLE for t in range(end-59, end+1))
          and sum(t not in grounded and -77 < frames[t].xyz[1][2] < -60 for t in range(drop, end)) >= 15
          and math.dist(frames[end].xyz[1], CAVE) < 1.6, "Missing shaft descent or supported cave landing")
    return dict(hit=hit, opened=opened, landing=end)


def analyze(folder, start, before, result=None):
    result = {} if result is None else result
    result.update(mode="earned", complete=False, marker_complete=False, seat=2, onward=start["onward"],
                  revision=before[0].revision, pilot_revision=start["revision"],
                  entry=start["entry"], exit_tick=start["exit_tick"])
    record = verify_entry(folder, before, start["files"])
    rows = {}
    with (folder/"frames.jsonl").open() as stream:
        for t, row in enumerate(map(json.loads, stream), 1):
            check(row["tick"] == t <= start["limit"], "Missing or excess shared frames")
            rows[t] = row
    check(rows, "Missing shared frames")
    first_frame(rows[1], before[1])
    door = hub.ONWARD._replace(level=LEVEL)
    paths, (visit,) = hub.visits(folder, door, restart=True)
    path, = paths
    clock = hub.clocks(paths, 1, len(rows), 0, door)
    result["native"], events = scripts(path, visit, clock)
    if start["revision"] >= 2 and start["onward"]:
        result["native"]["landings"] = landings(path, visit, clock, result["native"])
    observation, frames, axes, grounded, visible = replay(folder, path, start, rows, clock)
    result.update(observation)
    reached, started = result["reached"], result["started"]
    if started:
        result["opening"] = opening(visit, rows, clock, started, result["native"]["movie_writes"])
    if "marker" in reached:
        check(result["movement"] and started in grounded and reached["ramp"] in grounded,
              "Missing independent approach")
        driven = result["driven"] = {}
        driven["ramp"] = travel(frames, axes, grounded, started, reached["ramp"], "ramp")
        driven["marker"] = travel(frames, axes, grounded, reached["ramp"], reached["marker"], "marker")
        result["checkpoint"] = checkpoint(folder, record, rows, result, grounded, visible)
        result.update(marker_complete=True, marker_release=reached["marker"])
    if result["stop"] == "observation_end":
        check(result["marker_complete"], "Incomplete marker")
        if start["onward"]:
            begin = reached["marker"]
            for name, *_ in ONWARD:
                end = reached.get(name, result["bait"])
                check(end, "Missing panel approach")
                driven[name] = travel(frames, axes, grounded, begin, end, name)
                begin = end
            result["trapdoor"] = trapdoor(result, events, clock, frames, grounded, visible)
            if start["revision"] >= 2:
                prove_dodge(result, clock, frames, axes, grounded)
        result["complete"] = True
    return result


def audit(folder):
    start = json.loads((folder/"start.json").read_bytes())
    check(start["source"] == SOURCE and start["mode"] == "earned" and type(start["onward"]) is bool
          and type(start["revision"]) is int and start["revision"] in REVISIONS
          and type(start["limit"]) is int and 720 <= start["limit"] <= 6000
          and not folder.name.startswith("diagnostic-") and not list(folder.glob("DIAGNOSTIC-*")),
          "Invalid Bast_20 manifest")
    manifest, before = source_proof(folder.parent/SOURCE)
    manifest["revision"] = start["revision"]
    check(all(start[k] == v for k, v in manifest.items()), "Changed R17 provenance")
    return analyze(folder, start, before)


async def record(args):
    root = ROOT/"buildlogs/evidence"
    check(args.arrival.resolve() == (root/SOURCE).resolve(), "Use the original R17 lake arrival")
    folder = Path(tempfile.mkdtemp(prefix="bast20-route-", dir=root))
    print("Evidence", folder, flush=True)
    pilot, result = Pilot(args.onward, REVISION), dict(complete=False, marker_complete=False)
    try:
        start, before = stage(args.arrival, folder)
        start.update(onward=args.onward, limit=args.limit, host_sha256=host_hash(HOST))
        (folder/"start.json").write_text(json.dumps(start, indent=2))
        common, trace = exit30.common, host.engine_trace

        def agreed(peers, tick):
            row, frame = common(peers, tick)
            if tick == 1:
                first_frame(row, before[1])
            pilot.observe(row)
            return row, frame

        def launch(env, box, *params):
            check(env.get("OSO_CAMPAIGN") == "1" and "OSO_TICK_BASE" not in env
                  and (box/"checkpoint-state.entry").read_bytes() == before[1]
                  and not (box/"restore.txt").exists(), "Not a fresh campaign entry")
            path = trace(env, box, *params)
            env["OSO_TARGET_LOG"] = str(path.with_suffix(".target.log"))
            if args.onward:
                env["OSO_INCOMING_LOG"] = str(path.with_suffix(".incoming.log"))
            return path

        # Reuse the single-visit four-peer recorder and its clean environment.
        with patch.multiple(visit31, LEVEL=LEVEL, MAP=MAP, WATCH=WATCH), \
                patch.object(exit30, "common", agreed), patch.object(host, "engine_trace", launch):
            await visit31.attempt(folder, start, pilot)
        check(host_hash(HOST) == start["host_sha256"] and source_files(args.arrival) == start["files"],
              "Changed host or arrival")
        analyze(folder, start, before, result)
        check(result["complete"], "Incomplete Bast_20 route")
    except BaseException as exc:
        result.update(complete=False, error=repr(exc), **pilot.snapshot())
        raise
    finally:
        (folder/"summary.json").write_text(json.dumps(result, indent=2, allow_nan=False))
        print(json.dumps(result, allow_nan=False), flush=True)


def parse_args(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--arrival", type=Path, help="Record from the R17 earned arrival")
    mode.add_argument("--audit-arrival", type=Path, help="Offline check of the source only")
    mode.add_argument("--audit", type=Path, help="Offline replay of a Bast_20 capture")
    cli.add_argument("--onward", action="store_true", help="Continue from #110 to the trapdoor and cave floor")
    cli.add_argument("--limit", type=int)
    args = cli.parse_args(argv)
    if not args.arrival and (args.onward or args.limit is not None):
        cli.error("Audit uses recorded controls")
    args.limit = 3000 if args.limit is None else args.limit
    if not 720 <= args.limit <= 6000:
        cli.error("--limit must be in 720..6000")
    return args


if __name__ == "__main__":
    args = parse_args()
    if args.audit_arrival:
        print(json.dumps(source_proof(args.audit_arrival)[0], indent=2))
    elif args.audit:
        print(json.dumps(audit(args.audit), indent=2, allow_nan=False))
    else:
        asyncio.run(record(args))
