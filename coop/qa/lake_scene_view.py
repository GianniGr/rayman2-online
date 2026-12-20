"""Four native Join Game windows for the earned P2 lake transfer.

python -B -m qa.lake_scene_view --check-source
python -B -m qa.lake_scene_view --record replay
python -B -m qa.lake_scene_view --record restart
python -B -m qa.lake_scene_view --verify DIRECTORY
python -B -m qa.lake_scene_view --verify DIRECTORY --receipt-only

Only --record launches processes. Replay presents the reviewed host journal;
restart runs a fresh Story host from a private copy of its committed entry.
Strict verification also requires native viewport playback and release.
Receipt-only verification makes no local movie or input claim.
"""
import argparse
import asyncio
from collections import Counter
from contextlib import redirect_stdout
from dataclasses import asdict, dataclass
from hashlib import sha256
import io
import json
import math
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from campaign.compile_events import parse_trace
from net import host, server
from qa import hub_destination as hub, learn31_lake as lake
from qa.checkpoint_live import require, world_fields
from qa.flag_sync import samples
from qa.opening_holds import one_file, unique_fields
from qa.peer_check import CODE, fingerprint
from qa.playtest_report import _records
from qa.private_live import ROOT, check_join, join_keys
from qa.progress_events import FLAGS, WORDS
from qa.shell_flight import SEATS, host_frames, hp, pose, rows
from view.scene_receipt_profiles import frames as viewport_frames


SOURCE = ROOT/"buildlogs/evidence/learn31-lake-cen0b547"
WORLD_SHA = "a82d270a8cbf02101b6bb056f94ccd7957b50217c93cce53f4d876a5b401713e"
SAVE_SHA = "a3a3da0a8d8fdf2eafd35a3557e9a34b085c188c5f8b34b7060d72c4ca27f48d"
ENTRY_SHA = "b68a133f4f7c1abc327cd497b81c3d9da8da5467de4e218668cffeb8e4e3cdda"
FOREST, BAST = "Learn_31", "Bast_20"
TRIGGER, ARRIVAL = 3697, 3887
FIRST, LAST = 3367, 4876  # end at the last four-peer pair, before teardown
RESTART_TICKS = 1200
MAX_GAP = 20  # wire ticks, also the local start/finish sampling tolerance
PROMPT_MS = 2000  # Recording policy. Neither wire ticks nor WGL flips measure milliseconds.


def run_fields(run):
    fields = {"mode", "port", "build", "source", "world", "entry"}
    return set(run) == fields or (set(run) == fields | {"prompt_window_ms"}
                                  and type(run["prompt_window_ms"]) is int
                                  and run["prompt_window_ms"] == PROMPT_MS)


@dataclass(frozen=True)
class Timeline:
    first: int
    arrival: int
    begin: int
    release: int
    token: int
    last: int

    def level(self, tick):
        return FOREST if tick < self.arrival else BAST

    def scene(self, tick):
        return self.begin <= tick < self.release


def campaign_files(folder):
    files = lake.route.hashes(folder)
    require(sha256(json.dumps(files, sort_keys=True).encode()).hexdigest() == SAVE_SHA,
            "Changed revision 7 campaign files")
    game, entry, _, checkpoint = hub.saved(folder)
    require((game.revision, game.previous, game.level, game.entry) == (7, FOREST, BAST, (11, 1, 2))
            and checkpoint is None and sha256(entry).hexdigest() == ENTRY_SHA
            and host.recovery_report(folder/"campaign.json", game)["selected"] == "entry",
            "Expected primary Bast_20 entry, not a checkpoint")
    return files


def stage(folder):
    for name in campaign_files(SOURCE):
        with (folder/name).open("xb") as out:
            out.write((SOURCE/name).read_bytes())
    campaign_files(folder)


def opening(trace, frames, arrival, *, live=False, controls=False):
    """Bind the host movie to the wire independently of the entry sequence."""
    visit, = parse_trace(trace.read_bytes())
    require(visit["level"] == BAST and not visit["boundary"] and not visit["applied"],
            "Wrong or interrupted Bast_20 visit")
    edges = [(t, key[1:]) for _, t, key in visit["rows"] if key[1] == 102]
    require(edges == [(1, (102, 35, 50, 0, 1, 6)), (243, (102, 35, 50, 0, 6, 4)),
                      (612, (102, 35, 50, 0, 4, 2))],
            "Changed native Bast_20 opening")
    events = [(t, *visit["automatic"][n]) for n, t, _ in visit["rows"] if n in visit["automatic"]]
    require(events == [(243, "SCENE", 102, arrival), (612, "END_SCENE", 102, arrival)],
            "Unpaired #102 token")
    first, last = min(frames), max(frames)
    clock = hub.clocks([trace], arrival, last, arrival-1, SimpleNamespace(level=lake.TARGET))
    require(all(t == arrival+local-1 for t, local in clock.items()), "Changed Bast_20 native clock")
    timeline = Timeline(first, arrival, arrival+242, arrival+611, arrival, last)
    require(last >= timeline.release+180, "Short post-scene host capture")
    for t, f in frames.items():
        health = hp(f)
        require(f["OWNERS"] == ["1", "2", "3", "4"] and f["STATE"][3] == "1"
                and f["EXTRA"][0] == "12" and f["LIFE"] == ["0"]*5 and f["WORLD"][3] == "0"
                and all(0 < health[i] <= health[i+4] for i in range(4)), f"Invalid party at {t}")
        require(f["SCENE"] == [str(timeline.token if timeline.scene(t) else 0)]
                and f["EGATE"] == ["0"], f"Unexpected scene or gate at {t}")
        if arrival == 1 or live:  # Pinned r17 journal predates MOVIE.
            expected = [str(timeline.token), "102", str(timeline.begin)] if timeline.scene(t) else None
            require(f.get("MOVIE") == expected, f"Missing or mismatched native movie at {t}")
        if (arrival == 1 and (not controls or t <= timeline.release+hub.SETTLE)) or arrival <= t < timeline.release:
            require(not any(map(int, f["KEYS"][:4])), f"Unexpected controls at {t}")
        if t >= arrival:
            cells = list(map(int, f["CELLS"]))
            hub.inventory(int(f["FLAGS"][3]), cells)
            require(cells[34] == (37 if t > timeline.release else 5), f"Wrong release word at {t}")
    return timeline


def recording():
    """Validate the earned sibling chain and pin the exact bytes fed to WGL."""
    with redirect_stdout(io.StringIO()):
        proof = lake.audit(SOURCE)
    require(proof["complete"] and proof["restored"] == 2124 and proof["revision"] == 7
            and proof["exit"] == dict(actor=56, seat=2, trigger=TRIGGER, native_call=1762, ride_ticks=184)
            and proof["exit_tick"]+1 == proof["arrival"] == ARRIVAL and proof["release"] == 4498
            and proof["last_tick"] == LAST, "Missing earned P2 #38 → #56 handoff")
    start = json.loads((SOURCE/"start.json").read_bytes(), object_pairs_hook=unique_fields)
    require(start["source"] == "learn31-route-d252nowa"
            and hub.saved(SOURCE.parent/start["source"])[0].entry == (10, 1, 2),
            "Changed earned Learn_31 entry")
    campaign_files(SOURCE)
    data = one_file(SOURCE, "*.world.log").read_bytes()
    require(sha256(data).hexdigest() == WORLD_SHA, "Changed earned journal")
    frames, packets, packet = {}, [], bytearray()
    for line in data.splitlines(keepends=True):
        kind, stamp, body = line.split(b" ", 2)
        t = int(stamp)
        if t < FIRST:
            continue
        require(t == FIRST+len(packets), "Wrong replay clock")
        frames.setdefault(t, {})[kind.decode()] = body.decode("ascii").split()
        packet.extend(line)
        if kind == b"WORLD":
            packets.append(bytes(packet))
            packet.clear()
            if t == LAST:
                break
    require(len(packets) == LAST-FIRST+1, "Short earned journal")
    _, trace = sorted(SOURCE.glob("*.trace"))
    return opening(trace, frames, ARRIVAL), frames, packets


def restart_timeline(folder, *, controls=False, ticks=RESTART_TICKS):
    campaign_files(folder)
    entry = (folder/"checkpoint-state.entry").read_bytes()
    require(sha256(entry).hexdigest() == ENTRY_SHA and
            (folder/"checkpoint.log").read_text().splitlines() == ["ENTRY Bast_20 PLAYER"],
            "Missing native committed entry, or fallback")
    log = (folder/"host.txt").read_text().splitlines()
    require([l for l in log if l.startswith(("CAMPAIGN ", "Resuming ", "Team wipe.", "Changing level"))]
            == ["CAMPAIGN 7 Bast_20 1"] and "Session complete" in log, "Not a clean Story restart")
    # app/regress.c hashes these one-byte fields separately (FNV-1a).
    # The host installs the counter on the first *playing* update.
    params = [f"eng.{key}={((2166136261 ^ value)*16777619) & 0xffffffff:08x}"
              for key, value in (("prevlevel", 11), ("exitid", 1), ("lvlcounter", 2))]
    gameplay = [r for r in rows(folder/"game.log") if r[2:4] == ["mode=9", "lvl=Bast_20"]]
    require(len(gameplay) >= ticks and all(all(k in r for k in params) for r in gameplay[1:]),
            "Missing native host entry parameters 11/1/2")
    frames = host_frames(folder/"logs")
    fields = world_fields(entry)
    require(len(frames) == ticks and list(map(int, frames[1]["FLAGS"]+frames[1]["CELLS"]))
            == [int.from_bytes(fields[k][-1], "little") for k in FLAGS+WORDS],
            "Short restart or wrong initial World")
    return opening(one_file(folder/"logs", "*.trace"), frames, 1, controls=controls), frames


class Transfer:
    """Server route metadata from the two audited campaign entries."""
    first, level, saved_tick, completion = FIRST, FOREST, 0, None
    record = f"LEVEL {FIRST} Learn_31 10 1 2\n".encode()

    def observe(self, kind, tick, line):
        if tick == ARRIVAL and self.level == FOREST:
            self.first, self.level = ARRIVAL, BAST
            self.record = f"LEVEL {ARRIVAL} Bast_20 11 1 2\n".encode()


def launch(guest, work, port, replay, *, ticks=RESTART_TICKS):
    guest.mkdir()
    (guest/"keys").write_text(join_keys(port))
    # These are display flips, not wire ticks. Sample broadly across load,
    # vote and return. Verify actual map and prompt pixels offline.
    extra = 0 if replay else ticks-RESTART_TICKS
    captures = range(1200, 2641 if replay else 2011+extra, 90)
    env = dict(os.environ, R2_REGRESS_ADVSET="1", OSO_DEMO_WINDOW="1", OSO_PACE="1",
               OSO_PROFILE=str(work/(guest.name+".profile")), OSO_STOP=str(work/"stop"),
               OSO_MENU_TRACE=str(guest/"menu"), OSO_INPUT_SAMPLES="1",
               OSO_SCENE_RECEIPT=str(guest/"playback.log"),
               OSO_FRAME_BMP=str(guest/"shot"), OSO_CAPTURE_AT=",".join(map(str, captures)))
    for name in ("GL", "APPLY", "CAMERA", "COMMIT", "VOTE", "HUD", "VIEW"):
        env[f"OSO_{name}_LOG"] = str(guest/(name.lower()+".log"))
    for name in ("FLAGS", "CELLS"):
        env[f"OSO_CLIENT_{name}_LOG"] = str(guest/name)
    return subprocess.Popen([sys.executable, "-B", "runtime.py", "client",
        "client/build/Release/Rayman2.exe", str(guest/"frames"), "--gl3",
        "--level", "-", "--input", str(guest/"keys"), "--frames", str(3200+extra),
        "--timeout", "155", "--present", "1", "--ini", "LanguageChosen=0"],
        cwd=ROOT, env=env, creationflags=subprocess.CREATE_NO_WINDOW)


async def session(folder, work, packets, *, ticks=RESTART_TICKS):
    loop = asyncio.get_running_loop()
    ready, closed, jobs = loop.create_future(), asyncio.Event(), []
    replay = bool(packets)
    if replay:
        task = asyncio.create_task(server.serve(work, 0, ready=ready.set_result, capacity=4,
                                                route=Transfer()))
    else:
        args = host.parse_args(["--story", "--campaign", str(folder/"campaign.json"), "--players", "4",
                                "--capacity", "4", "--port", "0", "--frames", str(ticks),
                                "--pause-budget", "0", "--trace-dir", str(folder/"logs"), "--record-world"])
        args.on_ready = ready.set_result
        task = asyncio.create_task(host.session(work, args, closed))

    def running():
        if task.done():
            task.result()
            raise RuntimeError("Host or relay stopped early")
        require(all(j.poll() is None for j in jobs), "Window exited early")

    try:
        await asyncio.wait((task, ready), return_when=asyncio.FIRST_COMPLETED)
        running()
        port = ready.result()
        for i in SEATS:
            jobs.append(launch(folder/str(i), work, port, replay, ticks=ticks))
        if replay:
            while (work/"presence.txt").read_bytes().split() != [b"15", b"1", b"2", b"3", b"4"]:
                running()
                await asyncio.sleep(.04)
            with (work/"world.txt").open("ab", buffering=0) as out:
                start = loop.time()
                for i, packet in enumerate(packets):
                    await asyncio.sleep(max(0, start+i/60-loop.time()))
                    running()
                    out.write(packet)
            require(await server.drain_world(work, task) == LAST, "Short relay replay")
            await asyncio.sleep(.25)
            running()
            task.cancel()
            await asyncio.gather(task, return_exceptions=True)
        else:
            while not task.done():
                require(all(j.poll() is None for j in jobs), "Window exited before host")
                await asyncio.sleep(.1)
            await task
        while any(j.poll() is None for j in jobs):
            await asyncio.sleep(.1)
        require(all(j.returncode == 0 for j in jobs), "WGL guest failed")
        return port
    finally:
        closed.set()
        if not task.done():
            task.cancel()
        await asyncio.gather(task, return_exceptions=True)
        for j in jobs:
            if j.poll() is None:
                await host.stop_engine(j, work/"stop")
        if not replay:
            for name in ("checkpoint.log", "checkpoint-state.entry", "game.log"):
                if (work/name).exists():
                    shutil.copyfile(work/name, folder/name)


def record(mode, packets):
    require(os.name == "nt", "Recording requires Windows WGL builds")
    build = fingerprint("host")
    require(build == fingerprint("guest"), "Installed build mismatch")
    folder = Path(tempfile.mkdtemp(prefix=f"lake-{mode}-", dir=SOURCE.parent))
    print("Evidence", folder, flush=True)
    if mode == "restart":
        stage(folder)
        packets = None
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-lake-view-") as work, \
            patch.dict(os.environ, clean, clear=True), (folder/"host.txt").open("x") as log, redirect_stdout(log):
        port = asyncio.run(asyncio.wait_for(session(folder, Path(work), packets), 185))
    campaign_files(SOURCE)
    (folder/"run.json").write_text(json.dumps(dict(mode=mode, port=port, build=build, prompt_window_ms=PROMPT_MS,
                                                   source=SOURCE.name, world=WORLD_SHA, entry=ENTRY_SHA)))
    return folder


def joined(guest, port, time):
    menu = (guest/"menu").read_text()
    check_join(menu, port)
    loads = ["start-session", FOREST, "campaign-level", BAST] if time.first < time.arrival else [
        "start-session", BAST]
    events = [r[1] for r in map(str.split, menu.splitlines()) if len(r) > 1 and
              r[1] in ("start-session", "campaign-level", "campaign-retry", "team-restart", FOREST, BAST)]
    require(events == loads, "Unexpected native load sequence")
    seat, ticks = None, []
    for kind, stamp, local, level, retry in rows(guest/"commit.log"):
        t, local = int(stamp), int(local)
        require(kind == "COMMIT" and local in SEATS and seat in (None, local) and retry == "0"
                and time.first <= t <= time.last and level == time.level(t)
                and (not ticks or t == (ticks[-1]//15+1)*15), "Wrong map, missing commit or reconnect")
        seat = local
        ticks.append(t)
    require(ticks and ticks[0] < time.first+90 and time.last-ticks[-1] < 15, "Short native commits")
    return seat, ticks[0]


def prompt(guest, seat, time, *, passes=None):
    ticks = []
    for _, (t, local, token, members, yes, page) in _records(guest/"vote.log", b"PROMPT", 6):
        require(time.scene(t) and (local, token, members, yes, page) == (seat, time.token, 15, 0, 0)
                and (not ticks or t >= ticks[-1]), f"P{seat} stale or wrong guest token at {t}")
        ticks.append(t)
    hud, labels, viewport = [], [], None
    for kind, *row in rows(guest/"hud.log"):
        if kind == "VIEWPORT":
            viewport = tuple(map(int, row[1:]))
            continue
        require(kind == "HUD" and len(row) >= 9 and viewport, "Invalid native HUD")
        frame, slot, health, maximum, x, y, w, h = map(int, row[:8])
        if slot:
            require(slot in SEATS and slot != seat, "Local or unknown overhead")
            if passes is not None:
                require(1 <= frame <= len(passes) and not time.scene(passes[frame-1]),
                        f"P{seat} unpaired nameplate or nameplate in movie")
            labels.append(frame)
        elif row[8] in ("SKIP", "CANNOT", "CONTINUE", "SCENE", "PAGE"):
            require(row[8:] == ["CANNOT", "SKIP"] and min(x, y) >= 0
                    and min(w, h) > 0 and x+w <= viewport[0] and y+h <= viewport[1]
                    and (not hud or frame > hud[-1]), "Wrong, repeated or clipped vote HUD")
            hud.append(frame)
    require(hud and len(ticks) == len(hud) and not any(hud[0] <= n <= hud[-1] for n in labels),
            f"P{seat} missing HUD/token pair or nameplate in movie")
    if passes is not None:
        # A repeated snapshot may back several draws. Bind the actual HUD
        # ordinals to passes so a missing draw or a later restart is visible.
        require(1 <= hud[0] <= hud[-1] <= len(passes) and hud[-1]-hud[0]+1 == len(hud)
                and ticks == passes[hud[0]-1:hud[-1]], f"P{seat} discontinuous or unpaired prompt")
    return ticks, hud


def placements(guest, seat, ticks, frames):
    """VIEW counts non-scene passes, not wire ticks or actor matrix reads."""
    log = (r for r in rows(guest/"view.log") if r[0] != "DRAW")
    for ordinal, t in enumerate(ticks, 1):
        view = next(log, [])
        require(len(view) == 12 and view[:3] == ["VIEW", str(ordinal), str(seat)]
                and view[4:6] == ["1", "1"], f"P{seat} missing placement at {t}")
        targets = [view[6:9], view[9:]]
        for extra in ("3", "4"):
            item = next(log, [])
            require(len(item) == 6 and item[:3] == ["VIEW_EXTRA", view[1], extra],
                    f"P{seat} missing P{extra} at {t}")
            targets.append(item[3:])
        require(all(math.dist(tuple(map(float, p)), q) < .01
                    for p, q in zip(targets, pose(frames[t]))), f"P{seat} wrong party targets at {t}")
    require(next(log, None) is None, f"P{seat} extra placement during scene")


def camera(guest, seat, first, time, frames, *, windowed=False):
    """APPLY immediately precedes camera management; PROMPT is a separate draw."""
    applied = _records(guest/"apply.log", b"APPLY", 9)
    epochs, passes, cinematic = {}, [], []
    previous = first
    for _, (epoch, t, local, roster, dead, placed, mode, target) in _records(guest/"camera.log", b"CAMERA", 8):
        require(previous <= t <= time.last and epoch > 0 and epochs.setdefault(time.level(t), epoch) == epoch
                and (local, roster, dead) == (seat, 15, 0), f"P{seat} wrong epoch, clock or roster at {t}")
        previous = t
        f = frames[t]
        health = hp(f)
        _, read = next(applied, (None, ()))
        require(read[:5] == (t, seat, health[seat-1], health[0 if seat == 2 else 1], int(f["WORLD"][2])),
                f"P{seat} missing paired APPLY, HP or entity count at {t}")
        if time.scene(t):
            require((placed, mode, target) == (0, 3, 0), f"P{seat} co-op camera during scene at {t}")
            cinematic.append(t)
        else:
            require((placed, mode, target) == (15, 1, seat), f"P{seat} missing local camera at {t}")
        passes.append(t)
    require(next(applied, None) is None and BAST in epochs and
            (time.first == time.arrival or epochs.get(FOREST) == epochs[BAST]-1),
            f"P{seat} unpaired camera or map epoch")
    placements(guest, seat, (t for t in passes if not time.scene(t)), frames)
    prompts, hud = prompt(guest, seat, time, passes=passes if windowed else None)
    require(prompts[0]-time.begin <= 15 and (windowed or prompts == cinematic[-len(prompts):]),
            f"P{seat} prompt clock differs from scene pass")
    seen = set(passes)
    for name in ("FLAGS", "CELLS"):
        values = samples(guest/name, channel=name.encode())
        require(list(values) == sorted(values) and all(t in frames and
                tuple(map(int, frames[t][name])) == v for t, v in values.items()),
                f"P{seat} stale or divergent {name}")
        seen.intersection_update(values)
    drawn = set(prompts)
    # Historical recordings require a draw throughout. For a timed HUD,
    # continue using paired APPLY/CAMERA + FLAGS/CELLS after the last draw.
    seen = {t for t in seen if not time.scene(t) or t in drawn or (windowed and t > prompts[-1])}
    result = dict(epochs=epochs, prompt=[prompts[0], prompts[-1]], prompt_ticks=len(drawn))
    return seen, result, passes, hud


def span(seen, a, b, name):
    """Bound gaps on distinct host ticks, including both edges."""
    ticks = sorted(t for t in seen if a <= t < b)
    require(len(ticks) >= (b-a)//5 and max(y-x for x, y in zip([a-1]+ticks, ticks+[b])) <= MAX_GAP,
            f"Insufficient {name} coverage")
    return dict(ticks=len(ticks), first=ticks[0], last=ticks[-1])


def coverage(seen, time, trigger=TRIGGER):
    spans = dict(entry=(time.begin-90, time.begin), overlap=(time.begin, time.arrival+299),
                 movie=(time.arrival+299, time.release), released=(time.release, time.release+180))
    if time.first < time.arrival:
        require(time.first+90 <= trigger < time.arrival-1, "Invalid trigger window")
        spans.update(approach=(trigger-90, trigger), ride=(trigger, time.arrival-1))
    return {name: span(seen, a, b, "shared "+name) for name, (a, b) in spans.items()}


def playback(path, seat, epoch, time, seen, passes):
    """Join P63 main-viewport draws to this window's audited Bast_20 pairs.

    Draws may skip hidden passes or repeat a wire tick. Neither repetitions
    nor a frozen native clock can add independent playback evidence.
    """
    available = Counter(passes)
    movie, cast, returned = {}, {}, set()
    before, early, late = set(), set(), set()
    last_tick = last_native = -1
    last_controller = handback = None
    for row in viewport_frames(path):
        t = row.tick
        locked = time.scene(t)
        require((row.seat, row.epoch, row.level, row.controller) == (seat, epoch, BAST, 102)
                and time.arrival <= t <= time.last and available[t] > 0
                and row.token == (time.token if locked else 0),
                f"P{seat} unpaired viewport, wrong identity or token at {t}")
        available[t] -= 1
        local_movie = (row.state, row.camera, row.camera_i) == (4, 2, 9)
        if locked:
            require(not any(a.slot and a.slot != seat for a in row.cast),
                    f"P{seat} extra avatar during lock at {t}")
            require(len(row.movie_cast) <= 1, f"P{seat} ambiguous #103 draw at {t}")
            if time.begin+MAX_GAP <= t < time.release-MAX_GAP:
                require(local_movie, f"P{seat} missing #102 I4 or camera #2 I9 at {t}")
        elif row.state == 4:
            (early if t < time.begin else late).add(t)
            require(time.begin-MAX_GAP <= t < time.release+MAX_GAP and handback is None,
                    f"P{seat} #102 playing outside lock at {t}")

        # #102 may leave the active root one native step after I4 -> I2,
        # before the camera returns. Witness I2 itself, even when two local
        # draws share a network tick. Zero alone never proves a handback.
        if t >= time.release and handback is None and t in seen and movie and (
                row.state, row.camera, row.hero_r) == (2, 2, 4):
            require(last_controller is not None and last_controller[0] == 4
                    and 0 < row.native-last_controller[1] <= MAX_GAP
                    and t < time.release+MAX_GAP,
                    f"P{seat} missing native release edge")
            handback = (t, row.native)
        if handback is not None:
            require(row.state in (0, 2), f"P{seat} unexpected controller after native release")
        last_controller = row.state, row.native
        if t not in seen or t == last_tick or row.native == last_native:
            continue
        if t < time.begin:
            if row.state == 6:
                before.add(t)
        elif locked:
            if not local_movie:
                continue
            require(all(.95 <= math.hypot(*axis) <= 1.05 for axis in (row.y, row.z))
                    and abs(sum(y*z for y, z in zip(row.y, row.z))) < .05,
                    f"P{seat} invalid viewport basis at {t}")
            movie[t] = row
            if row.movie_cast:
                actor, = row.movie_cast
                if actor.clip >= 0:
                    cast[t] = (actor.clip, actor.anim_frame)
        elif handback is not None and (row.camera, row.camera_i, row.hero_r) == (2, 1, 4):
            returned.add(t)
        last_tick, last_native = t, row.native

    require(before, f"P{seat} missing pre-lock #102 I6")
    lock = span(movie, time.begin, time.release, f"P{seat} #102 I4 + camera I9")
    first = movie[lock["first"]]
    travel = max(math.dist(first.xyz, r.xyz) for r in movie.values())
    turn = max(max(math.dist(first.y, r.y), math.dist(first.z, r.z)) for r in movie.values())
    require(travel > .01 or turn > .001, f"P{seat} static movie viewport")
    poses = {}
    for t, pose_key in cast.items():
        poses.setdefault(pose_key, t)
    require(len(poses) >= 3 and max(cast)-min(cast) >= 20,
            f"P{seat} insufficient locked #103 animation poses")
    release = span(returned, time.release, time.release+180, f"P{seat} native release I2 then I1/R4")
    report = dict(controller=102, state=4, camera=2, camera_i=9, locked=lock,
                  native=[first.native, movie[lock["last"]].native],
                  camera_displacement=travel, camera_axis_delta=turn,
                  cast=103, cast_ticks=len(cast), distinct_cast_poses=len(poses),
                  cast_examples=[dict(tick=t, draw=movie[t].frame, native=movie[t].native,
                                      clip=clip, anim_frame=anim)
                                 for (clip, anim), t in list(poses.items())[:3]],
                  pre_lock_i6=max(before), early_i4_ticks=len(early), late_i4_ticks=len(late),
                  controller_release=handback[0], native_release=release)
    return report, set(movie), returned


def backbuffer(data):
    require(len(data) > 54 and data[:2] == b"BM" and struct.unpack_from("<I", data, 2)[0] == len(data),
            "Malformed WGL capture")
    offset, header, width, height, planes, depth, compression = struct.unpack_from("<IIiiHHI", data, 10)
    require((offset, header, planes, depth, compression) == (54, 40, 1, 32, 0)
            and width > 0 and height > 0 and len(data) == 54+4*width*height, "Wrong WGL layout")
    # Bottom-up BGRA. Sample away from the top HUD; the timer glyphs
    # in oso_hud.inc have opaque (255,224,131) interiors.
    stride = 4*width
    body = data[54+stride*(height//5):54+stride*(height*4//5):97]
    gold = b"\x83\xe0\xff\xff"
    band = [data[54+y*stride+width:54+y*stride+3*width] for y in range(height*87//100, height*95//100)]
    ink = sum(line.count(gold) for line in band)
    return width, height, len(set(body)) >= 16, ink >= 30, sha256(body).hexdigest()


def graphics(guest, time, passes, hud, *, windowed=False):
    flips, maps, starts = {}, [], {}
    for n, row in enumerate(rows(guest/"frames")):
        require(int(row[0]) == n, "Missing native render frame")
        if row[2] == "mode=9" and row[3] != "lvl=Menu":
            require(row[3].startswith("lvl="), "Missing native level")
            level = row[3][4:]
            if not maps or maps[-1] != level:
                maps.append(level)
                starts[level] = n
            if any(k.startswith("actor.matrix=") and k != "actor.matrix=-" for k in row):
                flips[n] = level
    replay = time.first < time.arrival
    require(maps == ([FOREST, BAST] if replay else [BAST]), "Wrong local graphical map sequence")
    gl = (guest/"gl.log").read_text().splitlines()
    captures = {}
    previous = 0
    for line in gl:
        if line.startswith("CaptureHUD "):
            _, flip, ordinal = line.split()
            flip, ordinal = int(flip), int(ordinal)
            require(flip > previous and ordinal >= captures.get(previous, 0),
                    "Duplicate or reversed WGL capture counter")
            captures[flip] = ordinal
            previous = flip
    shots = sorted(guest.glob("shot-*.bmp"))
    require(not windowed or captures, "Missing CaptureHUD mapping for timed vote")
    if captures:
        require(list(captures) == [int(p.stem.split("-")[-1]) for p in shots],
                "Unpaired WGL HUD capture")
    forest, vote, expired, clear = [], [], [], []
    bodies = set()
    by_map = {level: [t for t in passes if time.level(t) == level] for level in maps}
    for path in shots:
        flip = int(path.stem.split("-")[-1])
        w, h, visible, ink, digest = backbuffer(path.read_bytes())
        require(any(l.startswith(f"Frame {flip} context=") and l.endswith(f" dimensions={w}x{h}")
                    for l in gl), "No matching OpenGL flip")
        if not visible or flip not in flips:
            continue
        # Regression hashes the previous step; WGL flips and HUD passes
        # have their own counters. Only take shots inside a stable phase,
        # never infer one exact snapshot tick from a display ordinal.
        level = flips[flip]
        index = flip-starts[level]
        if captures:
            # Driver swaps during loading advance the GL counter but do not
            # advance the gameplay counter. Do not infer the vote from flip.
            ordinal = captures[flip]
            if not ordinal or ordinal > len(passes):
                continue
            require((ordinal in hud) == ink, "Backbuffer differs from its HUD pass")
            level = time.level(passes[ordinal-1])
            index = ordinal-1-(len(by_map[FOREST]) if replay and level == BAST else 0)
        window = by_map[level][index-3:index+4]
        if len(window) != 7:
            continue
        if level == FOREST:
            forest.append(flip)
        elif all(time.scene(t) for t in window):
            ordinal = index+len(by_map.get(FOREST, ()))+1
            if windowed and ordinal > hud[-1]:
                # CaptureHUD already checked absence of vote pixels on this pass.
                expired.append(flip)
            elif windowed and ordinal < hud[0]:
                continue
            else:
                require(ink and hud[0]-3 <= ordinal <= hud[-1]+3, "Missing on-screen vote during scene")
                vote.append(flip)
            bodies.add(digest)
        elif window[0] >= time.release:
            require(not ink, "Stale vote pixels after release")
            clear.append(flip)
    require((not replay or forest) and vote and len(bodies) >= 2 and clear and clear[0] > vote[-1],
            "Missing WGL transfer, vote or release")
    if windowed:
        require(expired and vote[-1] < expired[0] <= expired[-1] < clear[0],
                "Missing WGL movie after prompt expiry")
        return dict(forest=forest, locked=vote, expired=expired, clear=clear)
    return dict(forest=forest, vote=vote, clear=clear)


def verify(folder, source=None, *, receipt_only=False):
    time, frames, _ = recording() if source is None else source
    run = json.loads((folder/"run.json").read_bytes(), object_pairs_hook=unique_fields)
    port, mode = run["port"], run["mode"]
    require(run_fields(run)
            and type(port) is int and 1 <= port <= 65535 and CODE.fullmatch(run["build"])
            and mode in ("replay", "restart") and (run["source"], run["world"], run["entry"])
            == (SOURCE.name, WORLD_SHA, ENTRY_SHA), "Wrong source, build or run")
    if mode == "restart":
        time, frames = restart_timeline(folder)
    return verify_windows(folder, run, time, frames, TRIGGER, receipt_only=receipt_only)


def verify_windows(folder, run, time, frames, trigger, *, receipt_only=False):
    """Audit the local windows against an independently verified host timeline."""
    port = run["port"]
    windowed = "prompt_window_ms" in run
    shared_prompts = set(frames)
    shared, seats, windows = set(frames), {}, {}
    for i in SEATS:
        guest = folder/str(i)
        seat, first = joined(guest, port, time)
        require(seat not in seats, "Duplicate native seat")
        seen, seats[seat], passes, hud = camera(guest, seat, first, time, frames, windowed=windowed)
        seats[seat]["window"] = i
        seats[seat]["wgl"] = graphics(guest, time, passes, hud, windowed=windowed)
        if windowed:
            shared_prompts.intersection_update(passes[n-1] for n in hud)
        windows[seat] = guest, seen, passes
        shared.intersection_update(seen)
    result = dict(**run, timeline=asdict(time), seats=seats, shared=coverage(shared, time, trigger),
                  earned_trigger=dict(map=FOREST, actor=56, seat=2, tick=trigger),
                  observed_maps=[FOREST, BAST] if time.first < time.arrival else [BAST],
                  local_evidence="paired World, rendered vote, scene mode and local camera policy return",
                  live_p2_trigger=False, local_cast_and_camera_playback="unmeasured",
                  native_release="unmeasured", guest_input_control="untested")
    if windowed:
        result["local_evidence"] = "paired World, CANNOT SKIP, continued movie lock and local camera policy return"
        result["shared_prompt_overlap"] = span(shared & shared_prompts, time.begin, time.arrival+299,
                                               "shared opening vote")
    if receipt_only:
        return result

    playing, released = shared.copy(), shared.copy()
    for seat, (guest, seen, passes) in windows.items():
        path = guest/"playback.log"
        require(path.is_file(), f"P{seat} missing OSO_SCENE_RECEIPT: {path}")
        report, movie, returned = playback(path, seat, seats[seat]["epochs"][BAST], time, seen, passes)
        seats[seat]["playback"] = report
        playing.intersection_update(movie)
        released.intersection_update(returned)
    result["shared_playback"] = span(playing, time.begin, time.release, "shared native movie")
    result["shared_native_release"] = span(released, time.release, time.release+180, "shared native release")
    result["local_cast_and_camera_playback"] = "observed"
    result["native_release"] = "observed"
    return result


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check-source", action="store_true")
    mode.add_argument("--record", choices=("replay", "restart"))
    mode.add_argument("--verify", type=Path)
    cli.add_argument("--receipt-only", action="store_true",
                     help="Only verify the graphical lock and policy return; skip native playback audit")
    args = cli.parse_args(argv)
    if args.receipt_only and not args.verify:
        cli.error("--receipt-only requires --verify DIRECTORY")
    source = recording()
    if args.check_source:
        result = dict(source=SOURCE.name, revision=7, trigger=TRIGGER, seat=2, actor=56,
                      timeline=asdict(source[0]), packets=len(source[2]), windows_checked=0)
    else:
        folder = args.verify or record(args.record, source[2])
        result = verify(folder, source, receipt_only=args.receipt_only)
        if args.record:
            (folder/"result.json").write_text(json.dumps(result, indent=2))
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
