"""Four sockets, native OSP3 exits and an entry-only cold listener.

python -B -m qa.health_route --archives
python -B -m qa.health_route --record bonux
python -B -m qa.health_route --record story
python -B -m qa.health_route --audit DIR
"""
import argparse
import asyncio
from contextlib import ExitStack
from dataclasses import asdict
from hashlib import sha256
from itertools import dropwhile
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from unittest.mock import patch

from abilities import early_route
from campaign import hub_resume_probe as pad
from campaign.compile_events import parse_trace
from net import host
from net.client import Client
from net.protocol import frame_key
from qa import bonus_finish as bonus, health_handoff as hp, hub_destination as hub, new_game_route
from qa.health_handoff import require
from qa.map_matrix import MatrixClient
from qa.parallel_live import HOST, ROOT, host_hash


BONUX = ("Bonux", "Mapmonde")
STORY = ("Jail_10", "Jail_20", "Learn_10", "Mapmonde", "Learn_30")
GUESTS = (2, 3, 4)
CHANNELS = {b"LIFE", b"MAXHP", b"EXTRA", b"STATE", b"KEYS", b"SCENE", b"EGATE",
            b"FLAGS", b"CELLS", b"WORLD"}


def load(path):
    return json.loads(path.read_bytes(), object_pairs_hook=hp.unique)


def save(path, data):
    with path.open("x") as stream:
        json.dump(data, stream, indent=2, allow_nan=False)


def race(play, cold):
    """Prove the award on fixed #1 separately from runner and pool observations."""
    run, restart = bonus.receipts(play), bonus.receipts(cold, True)
    src, dst = sorted(play.glob("*.trace"))
    other, = cold.glob("*.trace")
    for path, probe in ((dst, run), (other, restart)):
        visit, = parse_trace(path.read_bytes())
        require(visit["level"].lower() == "mapmonde" and not visit["boundary"], "Not a quiet hub")
        bonus.clocks(path, "mapmonde", probe.arrival, probe.tick)
    proof = bonus.native(run, src, 0)
    samples = {}
    phase = None
    for line in (play/"survey.log").read_text().splitlines():
        fields = line.split()
        if fields[0] == "SURVEY":
            phase = fields[2] if fields[1].lower() == "bonux" else None
        elif phase and fields[0] == "HEALTH" and fields[2:4] == ["1", "0"]:
            require(phase not in samples, "Duplicate adult sample")
            samples[phase] = tuple(map(int, fields[4:]))
    require(samples == {"ENTRY": (12, 30, 110), "DEPARTURE": (28, 30, 110)}
            and proof["grant"] == ("add",) and run.hp == (12,)*3
            and run.rebuilt_hp == (28,)*3 and run.rebuilt_at == proof["reset"],
            "Missing single adult heal or unexpected replay clone state")
    require(set(run.cells.values()) == set(restart.cells.values()) == {0}
            and set(range(1, run.tick+1))-run.cells.keys() <= {proof["replay"], proof["exit_tick"]},
            "Unexpected charge or missing Bonux inventory")
    return dict(proof, adult=samples, parked_clones=run.rebuilt_hp,
                shared_ticks=run.tick, cold_ticks=restart.tick)


def archives():
    hp.archives()
    folder = hp.EVIDENCE/"diagnostic-bonux-finish-w39r_k1y"
    proof = race(folder/"race", folder/"reload")
    meta, _, raw = hp.committed(folder)
    require(meta["visited"] == list(BONUX) and meta["entry"] == [0, 0, 0]
            and hp.decode(raw, "Mapmonde", proof["exit_tick"], legacy=True) == ((0, 0), None),
            "Changed legacy Bonux route")
    for name in ("race", "reload"):
        hp.staged_entry(folder/name, "Mapmonde", raw)
    print("DIAGNOSTIC OSP2: Bonux 12 -> 28; parked clones are not personal rows", proof)
    folder = hp.EVIDENCE/"new-game-yf3vg1kx"
    story = new_game_route.audit(folder)
    meta, _, raw = hp.committed(folder)
    tick = hp.departure(folder, meta, raw)
    world, _ = hp.decode(raw, "Mapmonde", tick, legacy=True)
    _, leaving, arrival, _ = hp.boundary(folder, meta, tick, world)
    require(tick == story["exit_tick"] and leaving.hc == ((12, 30),)*4, "Changed earned control")
    print("EARNED OSP2 Learn_10 -> Mapmonde", tick, leaving.hc, "->", arrival.hc)
    selected = hp.EVIDENCE/"hub-resume-0ip589qs"
    print("SEPARATE OSP2 hub control", gameplay(selected, 1, 1751))


def peer_lines(stream, levels):
    tick = 1
    for line in stream:
        if line.startswith(b"LEVEL "):
            _, stamp, level, *entry = line.split()
            require(int(stamp) == tick and levels.get(tick) == (level.decode().lower(), list(map(int, entry))),
                    f"Wrong socket LEVEL at {tick}")
            del levels[tick]
        else:
            require(tick not in levels, f"Late socket LEVEL at {tick}")
            if line.startswith(b"WORLD "):
                tick += 1
            yield line


def wire(folder, levels, last):
    """T51 frame semantics over the whole common watermark, including movement."""
    path, = folder.glob("*.world.log")
    frames = {}
    with ExitStack() as stack:
        peers = []
        for seat in range(1, 5):
            stream = stack.enter_context((folder/f"peer-{seat}.log").open("rb"))
            require(stream.readline().split() == [b"ID", str(seat).encode()], "Wrong peer")
            pending = levels.copy()
            peers.append((pending, hub.host_frames(peer_lines(stream, pending), 1, last)))
        stream = stack.enter_context(path.open("rb"))
        for t, parts in enumerate(hub.host_frames(stream, 1, last), 1):
            if t in levels:
                level = levels[t][0]
            expected = {k: v for k, v in parts.items() if k in CHANNELS}
            expected[b"ACTIVE"] = [b"15"]
            expected[b"LIFE"] = expected[b"LIFE"][:1]
            require(CHANNELS-{b"FLAGS", b"CELLS"} <= expected.keys() and parts[b"STATE"][3] == b"1",
                    f"Missing channels or player at {t}")
            for seat, (pending, rows) in enumerate(peers, 1):
                row = next(rows, {})
                if b"LIFE" in row:
                    row[b"LIFE"] = row[b"LIFE"][:1]
                require(t not in pending and row == expected, f"P{seat} disagreement at {t}")
            f = hp.frame({k.decode(): v for k, v in parts.items()}, t, [t, level])
            require(f.owners == (1, 2, 3, 4), f"Replaced or missing owner at {t}")
            frames[t] = f
    require(len(frames) == last and all(not left for left, _ in peers), "Short peer/host capture")
    return frames


def listener(folder, levels):
    rows = [json.loads(line) for line in (folder/"engines.jsonl").read_text().splitlines()]
    epoch = rows[0][1]
    require(type(epoch) is int and 0 < epoch < 2**64 and rows == [[s, epoch] for s in levels]
            and not any((folder/name).exists() for name in
                        ("wipe.txt", "restore.txt", "campaign-rules-error.txt", hub.MARKER)),
            "Missing, extra or inconsistent engine visit")
    return epoch


def visits(play, route, epoch):
    """Join each pre-cleanup exit to the actual next supervisor generation."""
    result = {}
    opening = play/"opening"
    for i, (source, target) in enumerate(zip(route, route[1:]), 2):
        proof = (opening if source == "Learn_10" else
                 (opening if source.startswith("Jail") else play)/source.lower())
        saved = (play if i == len(route) else
                 opening if target == "Mapmonde" else opening/target.lower())
        meta, slot, raw = hp.committed(saved)
        if not result:
            campaign_id = meta["campaign_id"]
        require(meta["campaign_id"] == campaign_id and meta["revision"] == i
                and meta["previous"] == source and meta["level"] == target
                and meta["visited"] == list(route[:i]), "Unrelated or skipped campaign visit")
        tick = hp.departure(proof, meta, raw)
        hp.staged_entry(saved, target, raw)
        world, block = hp.decode(raw, target, tick)
        require(block.epoch == epoch and tick > max(result, default=1), "Stale listener or exit")
        result[tick] = meta, slot, raw, world, block
    return result


def native(folder, visit, frame, *, cold=False):
    meta, _, raw, world, block = visit
    samples = hp.survey(folder, meta, block, frame, cold=cold)
    require(samples and frame.world == world and frame.level == meta["level"].lower(),
            "Missing native commit or wrong first World")
    if not cold:
        require(samples["exit"][0][1] > 0, "Not a live departure")
    for seat, (phase, _, owner, lease, _) in samples["entry"].items():
        if not seat:
            continue
        expected = "UNMATCHED" if cold else "HELD" if frame.level == "mapmonde" else "ENTRY"
        require(phase == expected and owner == seat and (lease > 0 or phase != "ENTRY"),
                f"Wrong P{seat} early binding")
    # Check all registered World values immediately after the early write,
    # independently of the subsequent scripts and the production parser.
    lines = (folder/"entry-update.log").read_text().splitlines()
    at = lines.index("ENTRY "+meta["level"])
    values = {(r[3], r[8]): int.from_bytes(r[-1], "little") for r in hp.SCRIPT.iter_unpack(raw[64:1520])}
    for offset, kind, keys in ((4, "FLAGS", [(k, 0) for k in hp.FIELDS]),
                               (5, "CELLS", [(42, k) for k in range(1, 46)])):
        line = lines[at+offset]
        require(frame_key((lines[at+offset-3]+"\n").encode()) == (kind.encode(), 1) and
                frame_key((line+"\n").encode()) == (kind.encode(), 2) and
                list(map(int, line.split()[2:])) == [values[k] for k in keys],
                "Pre-AI World differs from entry")
    return samples


def continuity(source, block, prior):
    if source == "Bonux":
        require(block.fixed == (28, 30, 110, 28) and block.presence == block.continuation == 1
                and block.rows[0][0] == 1, "Runner, reset or fabricated Bonux payout")
    elif source == "Mapmonde":
        require(block.presence == block.continuation == 14 and block.rows[1:] == prior.rows[1:]
                and block.fixed == (*prior.fixed[:3], prior.fixed[0]),
                "Cursor leaked, guest rows changed or fixed H -> B lost")
    else:
        require(block.presence == block.continuation == 15 and
                tuple(r[0] for r in block.rows) == (1, 2, 3, 4), "Missing active health row")
        if source in ("Jail_20", "Learn_10"):
            h, c = block.fixed[:2]
            require(0 < h < c and h != 12 and any(r[1] != h for r in block.rows[1:]),
                    "Inconclusive: need unequal, nondefault, non-full HP")
        if source == "Learn_10":
            require(block.fixed[:3] == prior.fixed[:3], "Adult reset before earned hub")


def post_load(folder, frames, entries, epoch, *, cold=False):
    """Only the fixed adult survives a changed listener, even for IDs 1..4."""
    expected = [data[0]["level"] for data in entries.values()]
    actions = (folder/"checkpoint.log").read_text().splitlines()
    updates = (folder/"entry-update.log").read_text().splitlines()
    require([s for s in actions if s.startswith(("ENTRY ", "REJECT ", "RESTORE ", "REVISIT "))] ==
            [f"ENTRY {s} PLAYER" for s in expected] and
            len(updates) == 6*len(expected) and updates[::6] == ["ENTRY "+s for s in expected]
            and updates[3::6] == ["APPLIED 1"]*len(expected), "Missing or repeated application")
    report = []
    prior = None
    for t, visit in entries.items():
        meta, slot, _, world, block = visit
        first = 1 if cold else t+1
        require((epoch != block.epoch) == cold, "Wrong cold/warm epoch")
        samples = native(folder, visit, frames[first], cold=cold)
        if not cold:
            continuity(meta["previous"], block, prior)
            require(frames[t].level == frames[t-1].level == meta["previous"].lower()
                    and frames[t].world in (None, world), "Departure map or World mismatch")
            if frames[t].level not in ("bonux", "mapmonde"):
                require(hp.compare(frames[t], block, epoch, capture=True) == [1, 2, 3, 4],
                        "Unconfirmed departure")
        prior = block
        # Jail_20/Learn_10 have real gameplay after arrival. Re-sample
        # their actual exits rather than assuming no damage or pickups.
        end = len(frames) if t == max(entries) else first+1
        require(end > first, "Short arrival")
        compared = []
        for n in range(first, end+1):
            frame = frames[n]
            require(frame.level == meta["level"].lower() and frame.world == world,
                    f"Wrong map or charge/cages at {n}")
            if frame.level != "mapmonde":
                compared = hp.compare(frame, block, epoch)
                require(compared == ([1] if cold else [1, 2, 3, 4]), f"Unexpected comparable seats at {n}")
                if cold:
                    require(frame.hc[1:] == frames[first].hc[1:], f"Cold guest H/C drift at {n}")
        report.append(dict(exit=t, level=meta["level"], entry_sha256=meta["entry_sha256"],
                           slot=slot.name, health=asdict(block), native=samples,
                           checked=[first, end], compared=compared, world=world,
                           first=frames[first].hc, last=frames[end].hc))
    for line in (folder/"survey.log").read_text().splitlines():
        if line.startswith("OHP1 BIND "):
            _, _, name, _, seat, owner, lease, *values = line.split()
            matched = [v[-1] for v in entries.values() if v[0]["level"] == name]
            require(not cold and matched and name not in BONUX and int(seat) in GUESTS and int(lease)
                    and (int(owner), *map(int, values)) == matched[0].rows[int(seat)-1],
                    "Unexpected later guest bind")
    return report


def gameplay(folder, first, boundary):
    """Re-use marker, landing, reversal and guest motion checks on absolute ticks."""
    paths, visits_ = hub.visits(folder, hub.ONWARD, restart=not boundary)
    summary = load(folder/"destination.json")
    rows = [json.loads(s) for s in (folder/"frames.jsonl").read_text().splitlines()]
    clock = hub.clocks(paths, first, summary["shared_ticks"], boundary, hub.ONWARD)
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream:
        onward = dropwhile(lambda line: int(line.split(maxsplit=2)[1]) < first, stream)
        frames, markers, owners = hub.wire(rows, onward, first, boundary, hub.ONWARD, None)
    result = hub.controls(frames[max(0, boundary-first+1):], summary, hub.ONWARD, visits_[-1], clock)
    if boundary:
        visit = visits_[0]
        require(visit["boundary"]["tick"] == boundary, "Wrong native hub boundary")
        # selection() indexes its list from tick 1. Rebase wire indices
        # together, leaving native clocks and all original evidence untouched.
        base = first-1
        local = dict(visit, boundary=dict(visit["boundary"], tick=boundary-base))
        events = paths[0].with_suffix(".trace.ai").read_text().splitlines()
        jump = hub.selection(local, events, {t-base: v for t, v in clock.items()}, frames,
                             {t-base: v for t, v in markers.items()}, hub.ONWARD)
        result["jump"] = jump+base
        result["guard"] = hub.guard(folder/"hub.guard.log", clock[boundary], owners)
        require(result["guard"] and [s.split() for s in events if " eProc_SetHitPointsInit " in s] ==
                [["Mapmonde", str(clock[boundary]), "14", "1", "eProc_SetHitPointsInit", "-1"]],
                "Missing guarded marker 14 baseline update")
    return result


def supervisor(folder, meta):
    proof = load(folder/"supervisor.json")
    require(proof == host.recovery_report(folder/"campaign.json") and
            proof["campaign"] == "campaign" and proof["level"] == meta["level"] and
            proof["revision"] == meta["revision"] and proof.get("entry") == "primary" and
            proof["selected"] == "entry" and
            proof["tick"] is None and not proof["pending_ledger"] and not proof["completed"],
            "Not an entry-only, committed supervisor visit")
    return proof


def audit(root):
    play, cold = root/"play", root/"cold"
    route = tuple(hp.committed(play)[0]["visited"])
    require(route in (BONUX, STORY) and not play.samefile(cold), "Wrong route or duplicate listener")
    epoch, fresh = listener(play, route), listener(cold, route[-1:])
    entries = visits(play, route, epoch)
    tick = max(entries)
    meta, slot, raw, world, block = entries[tick]
    require(epoch != fresh, "Recycled listener epoch")
    checked = supervisor(play, meta)
    require(supervisor(cold, meta) == checked, "Cold supervisor chose a different generation")
    hp.cold_entry(cold, meta, slot, raw, world)
    if route == BONUX:
        controls = race(play, cold)
        require(meta["entry"] == [0, 0, 0] and tick == controls["exit_tick"] and world == (0, 0),
                "Wrong diagnostic branch or visit")
        last, end = controls["shared_ticks"], controls["cold_ticks"]
    else:
        opening = play/"opening"
        origin = new_game_route.audit(opening, require_slide=True)
        start = origin["exit_tick"]+1
        require(origin["starts"] == [1]+[t+1 for t in entries if t < tick] and
                origin["owners"] == [1, 2, 3, 4], "Unrelated New Game capture")
        original, = opening.glob("*.world.log")
        full, = play.glob("*.world.log")
        require(host_hash(original) == host_hash(full), "Broken continuous host timeline")
        path, _ = sorted(play.glob("*.trace"))
        for p in (path, path.with_suffix(".interaction.log")):
            require(p.read_bytes().startswith((opening/p.name).read_bytes()), "Unrelated hub trace")
        require(hub.saved(opening)[2] == hub.saved(play)[2] == hub.saved(cold)[2], "Changed earned ledger")
        controls = dict(new_game_exit=origin["exit_tick"], onward=gameplay(play, start, tick),
                        restart=gameplay(cold, 1, 0))
        last, end = [load(p/"destination.json")["shared_ticks"] for p in (play, cold)]
    levels = {1: (route[0].lower(), [])}
    levels.update({t+1: (m["level"].lower(), m["entry"]) for t, (m, *_) in entries.items()})
    frames = wire(play, levels, last)
    restart = wire(cold, {1: levels[tick+1]}, end)
    return dict(diagnostic=route == BONUX, route=route, supervisor=checked, controls=controls,
                warm=post_load(play, frames, entries, epoch),
                cold=post_load(cold, restart, {tick: entries[tick]}, fresh, cold=True),
                cold_epoch=fresh, cold_unmatched=[s for s in GUESTS if block.rows[s-1][0]])


def copy_save(source, target):
    for path in source.glob("campaign.json*"):
        if path.is_file() and not path.name.endswith(".lock"):
            shutil.copyfile(path, target/path.name)


def snapshot(folder, target):
    copy_save(folder, target)
    for name in ("checkpoint-state.entry", "checkpoint.log", "checkpoint-state.log", "entry-update.log"):
        if (folder/name).exists():
            shutil.copyfile(folder/name, target/name)


def retain(folder, level):
    """Before next_map consumes transition-entry and clears the native exit."""
    opening = folder/"opening"
    dest = (opening if level.startswith("Jail") else folder)/level.lower()
    if level == "Learn_10":
        dest = opening
        incoming = opening/"learn_10"
        incoming.mkdir()
        snapshot(folder, incoming)
    else:
        dest.mkdir()
        if level == "Jail_20":
            snapshot(folder, dest)
    for name in ("exit-proof.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit",
                 "collectibles.exit"):
        if (folder/name).exists():
            shutil.copyfile(folder/name, dest/name)


async def onward(party, args, folder):
    """Continue New Game on the original claimed sockets, including P2's timed input."""
    opening = folder/"opening"
    opening.mkdir()
    summary = await party.drive(args, opening, False, dialogue=True, p2_rescue=True, second_cage=True,
                                five_lums=True, long_run=True, party_slide=True)
    require(summary["stop"] == "transfer", "Did not earn the first hub")
    save(opening/"traversal.json", dict(summary, new_game=True, synthetic=False))
    snapshot(folder, opening)
    path, = folder.glob("*.trace")
    for p in (path, path.with_suffix(".interaction.log")):
        shutil.copyfile(p, opening/p.name)
    first = summary["arrival"]
    tester = pad.DestinationControls()
    arrival = None
    with (folder/"frames.jsonl").open("x") as out:
        for t in range(first, first+6500):
            await party.wait(lambda: min(party.ticks()) >= t, "Lost common frame", 40)
            samples = [p.samples[t] for p in party.peers]
            require(samples.count(samples[0]) == 4, "Hub or gameplay peer divergence")
            level, scene, frame = samples[0]
            if level == "mapmonde" and not arrival:
                sent = pad.IDLE if scene else pad.controls("select", t-first+1)
            else:
                require(level == "learn_30", "Unexpected hub destination")
                arrival = arrival or t
                if tester.release is None and (t-arrival) % 10 == 0:
                    tester.release = pad.published_release(folder, level, arrival)
                sent = tester.step(scene, frame)
            out.write(json.dumps([t, level, scene, frame.xyz, frame.held, sent], allow_nan=False)+"\n")
            if sent != party.inputs:
                party.inputs = sent
                await asyncio.gather(*(p.client.send_extended(k) for p, k in zip(party.peers, sent)))
            if len(tester.moves) == 5 and tester.idle >= hub.RELEASE:
                save(folder/"destination.json", dict(arrival=arrival, destination=level, shared_ticks=t,
                     intro_release=tester.release, moves=tester.moves, votes=[p.votes for p in party.peers]))
                return
    raise RuntimeError("No complete hub selection and four-seat movement")


async def drive(engine, args, folder, route, cold):
    if route == BONUX:
        return await bonus.play(engine, args, folder, cold)
    party = early_route.Traversal(engine, [])
    try:
        if cold:
            await pad.drive(party, args, folder, "restart", "learn_30")
        else:
            await onward(party, args, folder)
    finally:
        for task in party.tasks:
            task.cancel()
        await asyncio.gather(*party.tasks, return_exceptions=True)
        await asyncio.gather(*(p.client.close() for p in party.peers), return_exceptions=True)


async def session(folder, route, cold):
    args = host.parse_args(["--story", "--level", route[0], "--players", "4", "--port", "0",
                            "--campaign", str(folder/"campaign.json"), "--record-world",
                            "--trace-dir", str(folder)])
    trace, change = host.engine_trace, host.next_map
    connect, read = Client.connect.__func__, Client._line

    def watch(env, box, level, rules, directory):
        require(env.get("OSO_HEALTH_TRANSFER") == "1" and env.get("OSO_HEALTH_EPOCH")
                and not any(k.startswith("OSO_TEST_") for k in env), "Need integrated Story health host")
        with (folder/"engines.jsonl").open("a") as out:
            out.write(json.dumps([level, int(env["OSO_HEALTH_EPOCH"])])+"\n")
        actors = "12,13"
        if level == "Bonux":
            # Story strips inherited OSO_*; pair relay commits with native polls.
            env["OSO_INPUT_AUDIT"] = str(folder)
        if level in STORY[:3]:
            directory = folder/"opening"
            actors = "55,57,58,78,79,80,81,82"
        elif route == STORY:
            actors = "1,2,12,13,14,34,84,96"
            if level == "Mapmonde":
                env["OSO_HUB_GUARD_LOG"] = str(folder/"hub.guard.log")
        env.update(OSO_SAVE_SURVEY=str(folder/"survey.log"), OSO_ENTRY_TRACE="1", OSO_AI_WATCH=actors)
        return trace(env, box, level, rules, directory)

    def preserve(box, current, *a, **kw):
        require(not cold, "Unexpected cold exit")
        retain(box, current.level)
        return change(box, current, *a, **kw)

    async def join(cls, *a, **kw):
        client = await connect(cls, *a, **kw)
        client.capture = stack.enter_context((folder/f"peer-{client.slot}.log").open("xb"))
        client.capture.write(f"ID {client.slot}\n".encode())
        # MatrixClient already asks for ROSTER (which enables LIFE),
        # GATES and DETAILS; StoryPeer already asks for FLAGS.
        client.writer.write(b"HEALTH\nFLAGS\n" if isinstance(client, MatrixClient)
                            else b"HEALTH\nROSTER\nGATES\nDETAILS\n")
        return client

    async def line(client):
        while True:
            raw = await read(client)
            name = raw.partition(b" ")[0]
            if name in CHANNELS or name in (b"ACTIVE", b"LEVEL"):
                client.capture.write(raw)
            if isinstance(client, MatrixClient) or name not in (b"ROSTER", b"NAME"):
                return raw

    closed = asyncio.Event()
    with ExitStack() as stack:
        stack.enter_context(host.campaign_writer(args.campaign))
        stack.enter_context(patch.dict(os.environ, OSO_INPUT_AUDIT=str(folder)))
        stack.enter_context(patch.object(host, "engine_trace", watch))
        stack.enter_context(patch.object(host, "next_map", preserve))
        stack.enter_context(patch.object(Client, "connect", classmethod(join)))
        stack.enter_context(patch.object(Client, "_line", line))
        engine = asyncio.create_task(host.session(folder, args, closed))
        try:
            await asyncio.wait_for(drive(engine, args, folder, route, cold), 180 if cold else 1200)
        finally:
            closed.set()
            await engine
    if route == STORY and not cold:
        world, = folder.glob("*.world.log")
        shutil.copyfile(world, folder/"opening"/world.name)
    output = subprocess.check_output([sys.executable, "-B", "-m", "net.host", "--story", "--campaign",
                                      str(args.campaign), "--recovery-check"], cwd=ROOT, timeout=60)
    (folder/"supervisor.json").write_bytes(output)
    supervisor(folder, hp.committed(folder)[0])


async def record(mode):
    route = BONUX if mode == "bonux" else STORY
    digest = host_hash(HOST)
    if route == BONUX:
        config = json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
        retail = Path(config["gog"]).parent/"Data/World/Levels/Bonux/Bonux.sna"
        require(sha256(retail.read_bytes()).hexdigest() == bonus.BONUX_SHA, "Unreviewed Bonux")
    hp.EVIDENCE.mkdir(exist_ok=True, parents=True)
    prefix = "diagnostic-health-bonux-" if route == BONUX else "health-story-"
    root = Path(tempfile.mkdtemp(prefix=prefix, dir=hp.EVIDENCE))
    print("Evidence", root, flush=True)
    play, cold = root/"play", root/"cold"
    play.mkdir()
    await session(play, route, False)
    visits(play, route, listener(play, route))
    cold.mkdir()
    copy_save(play, cold)
    require(hp.committed(play)[2] == hp.committed(cold)[2], "Changed private copy")
    await session(cold, route, True)
    require(host_hash(HOST) == digest, "Host changed during run")
    report = dict(audit(root), host_sha256=digest)
    save(root/"result.json", report)
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--archives", action="store_true")
    mode.add_argument("--audit", type=Path)
    mode.add_argument("--record", choices=("bonux", "story"))
    args = cli.parse_args()
    if args.archives:
        archives()
    else:
        print(json.dumps(audit(args.audit) if args.audit else asyncio.run(record(args.record)), indent=2))
