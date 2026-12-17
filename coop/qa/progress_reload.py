"""Resume a copy of the native Rhop_10 placement with two diagnostic peers.

Run python -B qa/progress_reload.py buildlogs/evidence/survey-9e6wlqfp.
Use --stage-only to verify the private campaign and exact bytes offline.
Use --require-fight to require at least 30 shared ticks in the arena.
Use --entry-only for a synthetic pre-actor entry made from the same 52
native fields. This control omits the placement and all other saved state.
Use --opening with the .../1 directory from qa/campaign_live.py --rhop
for an offline check of an unskipped native opening and both guest logs.
Use --lease-expiry with the .../expire directory from a Rhop_10 or
Helic_30 test lock to check the sparse roster through renewed pursuit.
"""
import argparse
import asyncio
from contextlib import suppress
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from net import host
from net.campaign import Campaign
from net.checkpoints import HEADER, SCALAR, SCRIPT, checksum, valid_entry
from net.client import Client
from net.progress import Progress
from net.protocol import frame_key
from qa.checkpoint_live import controls, verify_restore, world_fields
from qa.flag_sync import samples
from qa.progress_events import FLAGS, WORDS, lines, only, placement, require

LEVEL = "Rhop_10"
# The idle native opening reaches combat within 100 units of Rhop. The
# obsolete pre-movie spawn stays over 280 units away. This is a replay
# check only. No destination or range from this probe goes into the game.
ARENA_RANGE = 128


def entry_control(root, slot, tick, binary):
    """Repack only registered World values using the normal OSP2 layout."""
    fields = world_fields(binary)
    header = HEADER.pack(b"OSP2", LEVEL.encode(), tick, 0, 0, 0, 0)
    records = b"".join(SCRIPT.pack(3, 0, 0, key if isinstance(key, int) else 42, *fields[key])
                       for key in FLAGS + WORDS)
    body = header + bytes(4) + len(fields).to_bytes(4, "little") + records
    entry = body + checksum(body).to_bytes(4, "little")
    require(valid_entry(entry, LEVEL, tick) and world_fields(entry) == fields,
            "Synthetic entry changed a native field")
    source = root / "entry"
    source.mkdir()
    (source / "checkpoint-state.entry").write_bytes(entry)
    slot.save(source, LEVEL)
    check = root / "offline-check"
    check.mkdir()
    require(slot.resume(check, LEVEL) is None and not (check / "restore.txt").exists()
            and (check / "checkpoint-state.entry").read_bytes() == entry,
            "Control must contain only the registered entry")
    print("Staged synthetic World-only entry from placement", tick,
          "fields", len(fields), "SHA256", hashlib.sha256(entry).hexdigest(), flush=True)


def stage(source, root, entry_only=False):
    tick, end, saved = placement(source)
    require(saved[len(FLAGS) + 35] == 1 << 23, "Missing observed post-scene bit")
    original = only(source, "*/checkpoint-state.bin").parent
    copy = root / "copy"
    copy.mkdir()
    for name in ("checkpoint-state.bin", "checkpoint.txt", "checkpoint-state.log"):
        (copy / name).write_bytes((original / name).read_bytes())
    row = (copy / "checkpoint.txt").read_bytes()
    binary = (copy / "checkpoint-state.bin").read_bytes()
    header = HEADER.unpack_from(binary)
    require(header[0] == b"OSC5" and header[3:] == (0, 0, -1, 0),
            "Expected a full placement with no credited actors")
    offset = HEADER.size + 4
    end_scalars = offset + 3 * SCALAR.size
    require(int.from_bytes(binary[HEADER.size:offset], "little") == 3 and
            binary[end_scalars:end_scalars + 8] == bytes(8),
            "Expected only protagonist health and World progress")
    health = list(SCALAR.iter_unpack(binary[offset:end_scalars]))
    require(all(s[:3] == (0x1084, 1, 0) for s in health) and
            0 < health[1][3][0] <= health[0][3][0] and health[2][3][0] == 0,
            "Expected the native death placement health registrations")
    campaign = root / "campaign.json"
    progress = Campaign(campaign, [LEVEL], LEVEL)
    slot = Progress.for_campaign(campaign, progress.revision)
    if entry_only:
        entry_control(root, slot, tick, binary)
        return 0, saved, campaign  # No checkpoint tick is resumed in this control.
    require(slot.save(copy, LEVEL) == tick, "Could not seed the temporary campaign")
    check = root / "offline-check"
    check.mkdir()
    require(slot.resume(check, LEVEL) == tick and
            (check / "restore.txt").read_bytes() == row and
            (check / "checkpoint-state.bin").read_bytes() == binary,
            "Staged checkpoint differs from the native capture")
    print("Staged private placement", tick, "after scene", end, "fields", len(saved),
          "SHA256", hashlib.sha256(row + binary).hexdigest(), flush=True)
    return tick, saved, campaign


async def receive(peer, folder):
    with (folder / f"{peer.slot}.flags").open("xb") as flags, \
            (folder / f"{peer.slot}.cells").open("xb") as cells, \
            (folder / f"{peer.slot}.state").open("xb") as state:
        while raw := await peer.reader.readline():
            if raw.startswith(b"FLAGS "):
                flags.write(raw)
            elif raw.startswith(b"CELLS "):
                cells.write(raw)
            elif raw.startswith(b"STATE "):
                state.write(raw)


async def session(folder, campaign, frames, *, level=LEVEL, receiver=receive,
                  subscriptions=b"FLAGS\nCELLS\n"):
    folder.mkdir()
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=2, capacity=2,
                           campaign=campaign, level=level, persistent=True, frames=frames,
                           trace_dir=folder / "logs", record_world=True, pause_budget=0)
    stop = asyncio.Event()
    peers, tasks = [], []
    server = asyncio.create_task(host.session(folder, args, stop))
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before opening its listener")
            await asyncio.sleep(.02)
        for _ in range(2):
            peer = await Client.connect(f"127.0.0.1:{args.port}")
            peers.append(peer)
            peer.writer.write(subscriptions)
            await peer.writer.drain()
            tasks.extend([asyncio.create_task(controls(peer)),
                          asyncio.create_task(receiver(peer, folder))])
        await server
        for task in tasks:
            if task.done():
                task.result()
    finally:
        stop.set()
        if not server.done():
            server.cancel()
            with suppress(asyncio.CancelledError):
                await server
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for peer in peers:
            with suppress(ConnectionError, asyncio.TimeoutError):
                await asyncio.wait_for(peer.close(), 1)


def restored_values(path, level=LEVEL):
    return restored_rows(lines(path), level)


def restored_rows(rows, level):
    require(rows and rows[0] == f"SURVEY {level} RESTORED", "Missing native restore survey")
    fields = {}
    for line in rows[1:]:
        r = line.split()
        if r[0] == "SURVEY":
            break
        if r[0] == "CELL":
            key = f"42[{int(r[1])}]"
        elif r[0] == "FIELD" and r[2:6] == ["0", "3", "World", "GlobalActorMode"] and r[8] == "128":
            key = int(r[6])
            if key == 42:  # The array header carries no scalar value.
                continue
            require(int(r[1]) > 0, "Unregistered World scalar")
        else:
            continue
        require(key not in fields, f"Repeated field {key}")
        fields[key] = int(r[-1])
    require(set(fields) == set(FLAGS + WORDS), "Incomplete World readback")
    return tuple(fields[k] for k in FLAGS + WORDS)


def position_samples(path, *, allow_departure=False):
    positions = {}
    with path.open("rb") as source:
        for raw in source:
            if not raw.startswith(b"STATE "):
                continue
            key = frame_key(raw)
            require(key and key[1] not in positions, f"Bad or repeated STATE in {path.name}")
            tok = raw.split()
            if allow_departure and tok[5] == b"0":
                # Native clients close before the recorder. The caller
                # still requires paired positions throughout the fight.
                continue
            require(tok[5] == b"1", f"Seat two absent at tick {key[1]}")
            positions[key[1]] = tuple(map(float, tok[2:5])), tuple(map(float, tok[6:9]))
    return positions


def verify_landing(events, positions, base):
    """The host must keep P1's native landing and bring P2 there once."""
    records = [s.split() for s in events if s.startswith("LANDING ")]
    require(len(records) == 1 and len(records[0]) == 7, "Missing or repeated supported landing")
    _, local, mask, x, y, z, kind = records[0]
    tick = base + int(local)
    point = tuple(map(float, (x, y, z)))
    require(mask == "3" and kind == ("RESTORE" if base else "OPENING")
            and 1 < tick - base <= 60, "Unexpected landing path, roster or timing")
    require(tick - 1 in positions and positions.get(tick) == (point, point),
            "Published positions do not match the confirmed landing")
    before = positions[tick - 1]
    require(math.dist(before[0], point) <= 0.05 and math.dist(before[1], point) > ARENA_RANGE,
            "Landing did not preserve the native hero and recover the stranded teammate")
    return tick


def replay_events(folder, world, scenes, base, require_fight, positions=None):
    """Compare native AI events (local ticks) with the resumed host stream."""
    events = [row.split() for row in lines(only(folder, "*.trace"))]
    require([r for r in events if r[0] == "VISIT"] == [["VISIT", "1", LEVEL]],
            "Expected one Rhop_10 visit")
    edges = [r for r in events if r[0] == "EDGE" and r[2] == LEVEL]

    def first(*identity):
        return next((int(r[1]) for r in edges if tuple(map(int, r[3:])) == identity), None)

    controller = first(50, 15, 39, 0, 1, 6)
    enter = first(50, 15, 39, 0, 6, 4)
    leave = first(50, 15, 39, 0, 4, 2)
    hero = first(1, 0, 0, 1, 1, 14)
    release = first(1, 0, 0, 1, 14, 4)
    fall = first(1, 0, 0, 1, 14, 3)
    reset = first(1, 0, 0, 1, 3, 1)
    control = first(1, 0, 0, 1, 1, 4)
    startup = first(20, 16, 19, 0, 1, 20)
    boss = first(20, 16, 19, 0, 20, 17)
    fight = first(20, 16, 19, 0, 17, 2)
    marked = [r for r in events if r[0] == "AUTO" and r[2] in ("SCENE", "END_SCENE")]
    if marked or any(v[0] for v in scenes.values()):
        require(controller == hero == 1 and enter and marked and
                marked[0][1:4] == [str(enter), "SCENE", "50"], "Unexpected opening identity")
        token = int(marked[0][4])
        require(token and len(marked) == (2 if leave else 1) and
                (not leave or marked[1][1:] == [str(leave), "END_SCENE", "50", str(token)]),
                "Unpaired opening token")
        for t, value in scenes.items():
            active = t - base >= enter and (not leave or t - base < leave)
            require(value == (token if active else 0,), f"Scene disagrees with host at tick {t}")
    boss_positions = {}
    if fight:
        if positions is None:
            positions = position_samples(world)
        with world.open("rb") as source:
            for raw in source:
                if not raw.startswith(b"WORLD "):
                    continue
                parts = raw.split()
                local = int(parts[1]) - base
                if local < fight or local >= fight + 60:
                    continue
                require(frame_key(raw) == (b"WORLD", local + base), "Invalid fight snapshot")
                for actor in parts[6:]:
                    if actor.startswith(b"20,Rhop,SUN_Rhop_MK1,"):
                        hp, maximum = map(int, actor.split(b",")[4:6])
                        if 0 < hp <= maximum and scenes.get(local + base) == (0,):
                            require(min(map(int, parts[2:4])) > 0, "A hero is dead at fight entry")
                            require(local + base not in boss_positions, "Duplicate fight snapshot")
                            boss_positions[local + base] = tuple(map(float, actor.split(b",")[6:9]))
    observed = dict(controller_ready=controller, hero_cinematic=hero, scene_begin=enter,
                    scene_end=leave, hero_reflex_return=release or control, boss_entry=boss,
                    fight_entry=fight, live_boss_ticks=len(boss_positions))
    paired = boss_positions.keys() & (positions or {}).keys()
    if paired:
        observed["first_fight_positions"] = positions[min(paired)]
        for label, fn in (("minimum", min), ("maximum", max)):
            observed[f"{label}_boss_distance"] = [
                round(fn(math.dist(positions[t][seat], boss_positions[t]) for t in paired), 3)
                for seat in (0, 1)]
    print("Native Rhop_10 events in local ticks", json.dumps(observed), flush=True)
    if boss_positions:
        require(paired == boss_positions.keys(), "Missing player positions during the fight")
        require(all(math.dist(pos, boss_positions[t]) <= ARENA_RANGE
                    for t in paired for pos in positions[t]), "A player remained outside the Rhop arena")
    if require_fight:
        require(boss and fight and boss < fight and len(paired) >= 30 and
                all(t in paired for t in range(base + fight, base + fight + 30)),
                "No sustained live Rhop encounter after resume")
        require(startup == hero == 1, "Missing Rhop or protagonist startup")
        if marked:
            require(leave and release and enter < leave <= release <= boss,
                    "Opening did not release the protagonist before the fight")
        else:
            require(fall and reset and control and hero < fall < boss <= reset <= control < fight,
                    "Skipped opening did not release the protagonist before the fight")
    return observed


def verify_entry(folder, saved):
    events = lines(folder / "checkpoint.log")
    require(events.count(f"ENTRY {LEVEL} PLAYER") == 1 and
            not any(s.startswith(("REJECT ", "RESTORE ")) for s in events), "Unexpected entry path")
    rows = (folder / "entry-update.log").read_bytes().splitlines(keepends=True)
    require(len(rows) == 6 and rows[0].strip() == f"ENTRY {LEVEL}".encode()
            and rows[3].strip() == b"APPLIED 1", "Missing pre-actor replay")
    values = []
    for phase, (flags, cells) in enumerate(((rows[1], rows[2]), (rows[4], rows[5])), 1):
        require(frame_key(flags) == (b"FLAGS", phase) and frame_key(cells) == (b"CELLS", phase),
                "Incomplete pre-actor samples")
        values.append(tuple(map(int, flags.split()[2:] + cells.split()[2:])))
    changed = [key for key, old, new in zip(FLAGS + WORDS, *values) if old != new]
    print("Fields changed by pre-actor entry", changed, flush=True)
    require(values[1] == saved and "42[35]" in changed, "World control did not apply all saved values")


def verify_opening(folder):
    """Audit the normal native route with no dependency on checkpoint logs."""
    world = only(folder, "*.world.log")
    scenes = samples(world, host=True, channel=b"SCENE")
    positions = position_samples(world, allow_departure=True)
    observed = replay_events(folder, world, scenes, 0, True, positions)
    end, boss, fight = (observed[key] for key in ("scene_end", "boss_entry", "fight_entry"))
    require(end and 1 in positions and positions[1][0] == positions[1][1],
            "Expected the full movie and the initial shared spawn")
    spawn = positions[1][0]
    gathered = [t for t in range(boss, fight) if t in positions and t - 1 in positions
                and positions[t][0] == positions[t][1]
                and math.dist(positions[t - 1][0], positions[t][0]) <= 0.05
                and math.dist(positions[t - 1][1][:2], spawn[:2]) <= 2
                and math.dist(positions[t][0], spawn) > ARENA_RANGE]
    require(len(gathered) == 1, "Missing a single handoff from the spawn to the native landing")
    landing = gathered[0]
    life = [s.split() for s in lines(only(folder, "*.life.log")) if s.startswith("LIFE ")]
    require(any(landing <= int(r[1]) <= fight + 60 and r[2:6] == ["0", "0", "3", "3"]
                for r in life), "No safe footing for both players after the handoff")
    cells = samples(world, host=True, channel=b"CELLS")
    require(not cells[end][35] & (1 << 23) and
            all(cells[t][35] & (1 << 23) for t in range(end + 1, fight + 60)),
            "Expected the native post-movie flag after control returned")
    common = set(range(fight, fight + 60))
    for seat in (1, 2):
        guest = samples(folder / f"client-{seat}.cells.log", channel=b"CELLS")
        require(all(cells.get(t) == value for t, value in guest.items()),
                f"Native guest {seat} disagreed with the host's World array")
        common.intersection_update(guest)
    require(len(common) >= 10, "Missing simultaneous guest World readbacks at fight entry")
    return dict(landing_tick=landing, landing_position=positions[landing][0],
                guest_world_ticks=len(common), **observed)


def verify_observer_fight(world, positions, slots, first_tick, level=LEVEL):
    """Match the first pursuit edge to the next half-second of play."""
    window = range(first_tick, first_tick + 30)
    # Native initialization varies by map. Each additional fighter adds half.
    prefix, flags, base = {
        LEVEL: (b"20,Rhop,SUN_Rhop_MK1,", b"110", 24),
        "Helic_30": (b"14,garde_tfeu,STN_fayagwod,", b"46", 30),
    }[level]
    maximum = base * (len(slots) + 1) // 2
    hp = str(maximum).encode()
    points = {}
    with world.open("rb") as source:
        for raw in source:
            if not raw.startswith(b"WORLD "):
                continue
            parts = raw.split()
            tick = int(parts[1])
            if tick not in window:
                continue
            require(tick not in points and frame_key(raw) == (b"WORLD", tick),
                    f"Malformed or repeated fight frame at {tick}")
            boss = [a.split(b",") for a in parts[6:] if a.startswith(prefix)]
            require(len(boss) == 1 and boss[0][3:6] == [flags, hp, hp],
                    f"Expected active {maximum}/{maximum} boss on {level} at {tick}")
            points[tick] = tuple(map(float, boss[0][6:9]))
            require(tick in positions and all(math.dist(positions[tick][s], points[tick]) <= ARENA_RANGE
                                              for s in slots), f"Player outside {level} arena at {tick}")
    require(len(points) == len(window), "Missing sustained pursuit after recovery")
    moved = max(math.dist(points[first_tick], p) for p in points.values())
    require(moved > 1 and len(set(points.values())) >= 3, "Boss did not move after re-entry")
    return dict(first_fight_tick=first_tick, boss_hp=[maximum, maximum], live_boss_ticks=len(points),
                boss_displacement=round(moved, 3))


def verify_lease_expiry(folder):
    """Audit each surviving spectator independently from the lease timer."""
    from qa.boss_lease_live import guardian_recovery, observer_names, observer_recovery, report_slots
    report = json.loads((folder / "result.json").read_text())
    level = report.get("level")
    require(level in (LEVEL, "Helic_30") and report.get("case") == "expire",
            "Expected a supported boss expiry case")
    saved, start = report["checkpoint"], report["restore_tick"]
    first, replay = sorted(folder.glob("*.trace"))
    require(f"BOUNDARY {start - 1} WIPE {level} 0" in lines(first),
            "Observer recovery did not follow the observed wipe")
    events = lines(folder / "checkpoint.log")
    captures = [s[8:-5] for s in events if s.startswith(f"CAPTURE CP1 {level} {saved} ")
                and s.endswith(" TEST")]
    require(len(captures) == 1 and events.count(f"RESTORE {captures[0]} WIPE") == 1 and
            not any(row.startswith("REJECT ") for row in events),
            "Missing the exact pre-fight checkpoint")
    values = tuple(map(float, captures[0].split()[3:]))
    require(len(values) == 6 and values[:3] == values[3:],
            "Late spectators must inherit the original solo checkpoint")
    world = only(folder, "*.world.log")
    scenes = samples(world, host=True, channel=b"SCENE")
    cells = samples(world, host=True, channel=b"CELLS")
    flags = samples(world, host=True, channel=b"FLAGS")
    owners = samples(world, host=True, channel=b"OWNERS")
    peers = json.loads((folder / "samples.json").read_text())
    slots = report_slots(report)
    require(saved < report["activation"] and scenes[saved] == (0,) and
            owners[saved][0] and owners[saved][1:] == (0, 0, 0),
            "Expected a solo post-scene checkpoint before the diagnostic lock")
    require(cells[start] == cells[saved] and flags[start] == flags[saved],
            "Restored World fields disagree with the solo checkpoint")
    frames = range(start, max(scenes) + 1)
    require(len(frames) >= 120 and all(owners.get(t) == owners[start] for t in frames),
            "Missing sustained observer ownership after expiry")
    names = observer_names(slots)
    require(all(peers.get(n) for n in names), "Missing recorded observer samples")
    common_end = min(max(map(int, peers[n])) for n in names)
    count = min(max(scenes), common_end) - start + 1
    require(count >= 120, "Missing sustained observer recovery")
    positions = observer_recovery(world, report, peers, count)
    require(all(positions[start][s] == values[:3] for s in slots),
            "A spectator was not restored to the solo checkpoint")
    if level == "Helic_30":
        proof = guardian_recovery(world, lines(replay), report, positions, report.get("group", 9001))
        return dict(checkpoint=saved, restore=start, observer_positions=positions[start],
                    live_observer_ticks=count, **proof)
    require(all(cells[t][35] & (1 << 23) for t in frames), "Lost post-movie progress after expiry")
    script = [line.split() for line in lines(replay)]
    require(not any(scenes[t][0] for t in frames) and
            not any(row[0] in ("AUTO", "APPLIED") and row[2] == "SCENE" for row in script),
            "Repeated the movie after restoring the surviving observer")
    require(events.count(f"PREVIEW {captures[0]} WORLD") == 1,
            "No validated pre-actor replay on the vacant-P1 wipe")
    fight = [int(r[1]) for r in script if r[:1] == ["EDGE"] and
             r[2:] == [LEVEL, "20", "16", "19", "0", "17", "2"]]
    require(fight and 0 < fight[0] <= 120, "Missing native combat reentry")
    require(all(math.dist(p, values[:3]) < 1 for row in positions.values() for p in row.values()),
            "An idle spectator moved away from the restored checkpoint")
    # Native traces number their first simulation step 1. The relay's
    # restore tick already includes that step.
    proof = verify_observer_fight(world, positions, slots, start + fight[0] - 1)
    if slots != (2,):
        proof["observer_positions"] = positions[start]
    return dict(checkpoint=saved, restore=start, observer_position=positions[start][slots[0]],
                live_observer_ticks=count, fight_reentry=fight[0], **proof)


def verify_placement(root, saved):
    copy, folder = root / "copy", root / "host"
    row, = lines(copy / "checkpoint.txt")
    source = lines(copy / "checkpoint-state.log")
    counters, = [s.split(" ", 1)[1] for s in source if s.startswith("CAPTURE ")]
    events = lines(folder / "checkpoint.log")
    print("Native placement handoff", [e for e in events if e.startswith("PREVIEW_STEP ")], flush=True)
    require(not any(s.startswith(("REJECT ", "ENTRY ")) for s in events),
            f"Unexpected fallback: {events[:6]}")
    verify_restore(events, lines(folder / "checkpoint-state.log"), row, counters, source)
    require(restored_values(root / "survey.log") == saved, "Native restore changed the World tuple")
    require(events.count(f"PREVIEW {row} WORLD") == 1 and
            events.index(f"PREVIEW {row} WORLD") < events.index(f"RESTORE {row} WIPE"),
            f"Missing validated first-update World preview before full restore: {events[:3]}")


def verify(root, tick, saved, require_fight=False):
    folder = root / "host"
    if tick:
        verify_placement(root, saved)
    else:
        verify_entry(folder, saved)
    world = only(folder / "logs", "*.world.log")
    scenes = samples(world, host=True, channel=b"SCENE")
    positions = position_samples(world)
    opening = replay_events(folder / "logs", world, scenes, tick, require_fight, positions)
    landing = verify_landing(lines(folder / "checkpoint.log"), positions, tick)
    require(not any(v[0] for v in scenes.values()), "Opening scene replayed after resume")
    common = set(scenes)
    for seat in (1, 2):
        observed = position_samples(folder / f"{seat}.state")
        require(all(positions.get(t) == v for t, v in observed.items()),
                f"Seat {seat} disagreed with the host's player positions")
        common.intersection_update(observed)
    references = []
    for kind in ("flags", "cells"):
        channel = kind.upper().encode()
        reference = samples(world, host=True, channel=channel)
        references.append(reference)
        for seat in (1, 2):
            observed = samples(folder / f"{seat}.{kind}", channel=channel)
            require(all(reference.get(t) == v for t, v in observed.items()),
                    f"Seat {seat} disagreed with host {kind}")
            common.intersection_update(observed)
    flags, cells = references
    require(min(scenes) == tick + 1 and scenes.keys() == flags.keys() == cells.keys(),
            "Incomplete first published World state after resume")
    require(flags[tick + 1] + cells[tick + 1] == saved and
            all(c[35] & (1 << 23) for c in cells.values()), "Post-scene bit was lost after reload")
    matches = sum(flags[t] + cells[t] == saved for t in common)
    require(matches >= 30, "Too few matching post-restore relay snapshots")
    if require_fight:
        start = tick + opening["fight_entry"]
        require(landing < start and len(common.intersection(range(start, start + 60))) >= 30,
                "Both peers must observe the party in the arena")
    return dict(checkpoint=tick or None, native_fields=len(saved), first_published=tick + 1,
                landing_tick=landing, common_ticks=len(common), exact_52_field_ticks=matches,
                world_42_35=cells[tick + 1][35], active_scene_ticks=sum(bool(v[0]) for v in scenes.values()))


def save_diagnostics(root):
    """Keep only the disposable session's readbacks and logs on failure."""
    parent = Path(__file__).resolve().parents[1] / "buildlogs" / "evidence"
    parent.mkdir(parents=True, exist_ok=True)
    evidence = Path(tempfile.mkdtemp(prefix="rhop-reload-", dir=parent))
    for pattern in ("survey.log", "host/*.log", "host/*.flags", "host/*.cells", "host/*.state",
                    "host/logs/*.trace", "host/logs/*.log"):
        for path in root.glob(pattern):
            shutil.copyfile(path, evidence / path.name)
    print("Reload diagnostics", evidence, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("survey", type=Path)
    parser.add_argument("--stage-only", action="store_true")
    parser.add_argument("--opening", action="store_true",
                        help="Check campaign_live.py --rhop evidence offline")
    parser.add_argument("--lease-expiry", action="store_true",
                        help="Check boss_lease_live.py expiry through renewed combat offline")
    parser.add_argument("--entry-only", action="store_true")
    parser.add_argument("--frames", type=int)
    parser.add_argument("--require-fight", action="store_true")
    args = parser.parse_args()
    if args.opening or args.lease_expiry:
        if (args.opening and args.lease_expiry) or args.stage_only or args.entry_only or args.frames or args.require_fight:
            parser.error("Choose one offline replay and its evidence directory")
        if args.lease_expiry:
            print("PASS vacant P1 and restored observers after expiry", json.dumps(verify_lease_expiry(args.survey)))
            return
        result = verify_opening(args.survey)
        print("PASS unskipped native opening, both host heroes in the arena", json.dumps(result))
        return
    if args.frames is None:
        args.frames = 5300 if args.require_fight else 240
    with tempfile.TemporaryDirectory(prefix="oso-rhop-reload-") as tmp:
        root = Path(tmp)
        tick, saved, campaign = stage(args.survey, root, args.entry_only)
        if args.stage_only:
            return
        clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
        if args.entry_only:
            clean["OSO_ENTRY_TRACE"] = "1"
        else:
            clean["OSO_SAVE_SURVEY"] = str(root / "survey.log")
        try:
            with patch.dict(os.environ, clean, clear=True):
                job = session(root / "host", campaign, args.frames)
                asyncio.run(asyncio.wait_for(job, timeout=90 + args.frames / 30))
            result = verify(root, tick, saved, args.require_fight)
        except Exception:
            save_diagnostics(root)
            raise
        print("PASS World-only control" if args.entry_only else "PASS native placement reload",
              "with two diagnostic relay peers",
              json.dumps(result), flush=True)


if __name__ == "__main__":
    main()
