"""Drop the last living boss participant. Exercise recovery and expiry independently."""
import argparse
import asyncio
from contextlib import suppress
import json
import os
from pathlib import Path
import sys
import tempfile
import time
import traceback
from types import SimpleNamespace
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from net import host
from net.client import Client
from net.protocol import frame_key
from net.server import HOLD_SECONDS
from qa.checkpoint_live import controls, require
from qa.enemy_sync import guardian_rules, target_choice, TEST_ENCOUNTERS
from qa.flag_sync import samples as host_samples


def observer_slots(observer):
    slots = (observer,) if isinstance(observer, int) else tuple(sorted(observer))
    require(slots and len(set(slots)) == len(slots) and set(slots) <= {2, 3, 4},
            "Expected distinct observers in seats 2 through 4")
    return slots


def report_slots(report):
    return observer_slots(report.get("observer_slots", report.get("observer_slot", 2)))


def observer_names(slots):
    return ["observer"] + [f"observer{seat}" for seat in slots[1:]]


def lease_frame(parts, observer):
    """HP follows the four status fields in P1, then selected seat order."""
    if not {b"ACTIVE", b"LIFE", b"EGATE", b"STATE", b"WORLD"} <= parts.keys():
        return None
    head = tuple(map(int, parts[b"ACTIVE"] + parts[b"LIFE"] + parts[b"EGATE"]))
    slots = observer_slots(observer)
    if slots[-1] > 2:
        extra = parts.get(b"EXTRA")
        if not extra:
            return None
        expected = sum(1 << (slot-1) for slot in slots if slot > 2)
        if head[0] & expected == expected:
            require(int(extra[0]) == expected, "Wrong active spectator clones")
    return head + (int(parts[b"WORLD"][0]),) + tuple(
        int(parts[b"WORLD"][1] if seat == 2 else extra[4 + 5 * (seat - 3)]) for seat in slots)


async def receive(client, frames, observer=2, progress=None):
    tick, parts = None, {}
    while True:
        line = await client._line()  # Includes snapshots buffered before TOKEN.
        if not line:
            return
        if line.startswith((b"ROSTER ", b"NAME ", b"LEVEL ")):
            continue
        key = frame_key(line)
        require(key is not None, "Unexpected diagnostic record")
        kind, current = key
        if tick != current:
            tick, parts = current, {}
        parts[kind] = line.split()[2:]
        if kind == b"WORLD":
            row = lease_frame(parts, observer)
            if row:
                frames[tick] = row
                if progress is not None and b"FLAGS" in parts and b"CELLS" in parts:
                    progress[tick] = tuple(map(int, parts[b"FLAGS"] + parts[b"CELLS"]))


async def join_observers(address, slots):
    # Reserve lower socket numbers only. Without CLAIM or the first input
    # heartbeat these peers neither hold a lease on exit nor join combat.
    opening = []
    kept = {}
    try:
        for expected in range(2, slots[-1]+1):
            peer = await Client.connect(address)
            opening.append(peer)
            require(peer.slot == expected, "Unexpected seat while arranging sparse join")
        kept = {peer.slot: peer for peer in opening if peer.slot in slots}
        return kept
    finally:
        for peer in opening:
            if peer.slot in kept:
                continue
            with suppress(ConnectionError, asyncio.TimeoutError):
                await peer.leave()


def lines(path):
    try:
        return path.read_text(errors="replace").splitlines()
    except (FileNotFoundError, PermissionError):
        return []


def activation(events, level, group=9001):
    """Require a lock on the expected AI transition on this visit."""
    for edge, applied in zip(events, events[1:]):
        words = edge.split()
        if (len(words) == 9 and words[0] == "EDGE" and words[2] == level and
                " ".join(words[3:]) == TEST_ENCOUNTERS[level][0]):
            # A later pursuit cycle must not disguise a missed first lock.
            ack = applied.split()
            require(len(ack) == 5 and ack[:4] == ["APPLIED", words[1], "BOSS", str(group)]
                    and 0 < int(ack[4]) <= 0xffffffff, "Wrong lock on first pursuit")
            return int(words[1])
    return None


def check_owners(owners, report):
    """A disconnected actor may retain HP. Verify actual occupant identities."""
    cut = report["cut"]
    first, last = report["hold_ticks"]
    pair = owners.get(cut, ())
    slots = report_slots(report)
    require(len(pair) == 4 and tuple(i+1 for i, uid in enumerate(pair) if uid) == (1,)+slots and
            len(set(pair) - {0}) == len(slots)+1 and cut < first <= last,
            "Missing unique original owners at cut")
    observer = (0,) + pair[1:]
    resumed = report["case"] == "resume"
    finish = report["resume_tick"] if resumed else report["restore_tick"]
    require(last < finish <= max(owners), "No host frames after the hold")
    for t in range(cut, max(owners)+1):
        expected = pair if t < first or (resumed and t > last) else observer
        require(owners.get(t) == expected, f"Unexpected boss party ownership at tick {t}")
    return max(owners) - cut + 1


def check_progress(world, report, progress):
    """Compare every peer's registered fields to the host on the same tick."""
    flags = host_samples(world, host=True, channel=b"FLAGS")
    cells = host_samples(world, host=True, channel=b"CELLS")
    host_rows = {t: values + cells[t] for t, values in flags.items() if t in cells}
    names = observer_names(report_slots(report))
    seen = {}
    for name in ("owner", *names, "resumed"):
        seen[name] = set()
        for key, values in progress.get(name, {}).items():
            t = int(key)
            require(t not in seen[name] and host_rows.get(t) == tuple(values),
                    f"{name} World progress mismatch at {t}")
            seen[name].add(t)
    checkpoint = report["checkpoint"]
    cut = report["cut"]
    require(checkpoint in seen["owner"], "Owner missed the captured World fields")
    peers = set.intersection(*(seen[name] for name in names))
    joined = seen["owner"] & peers & set(range(cut-9, cut+1))
    require(len(joined) >= 8, "Missing shared World fields at late join")
    first, last = report["hold_ticks"]
    require(all(t in peers for t in range(first, last+1)), "Interrupted spectator World progress")
    if report["case"] == "resume":
        after = {t for t in peers & seen["resumed"] if t >= report["resume_tick"]}
        require(len(after) >= 40, "Missing shared World fields after reconnect")
    else:
        start = report["restore_tick"]
        after = {t for t in peers if t >= start}
        require(all(t in after for t in range(start, start+120)), "Missing recovered World fields")
        require(host_rows[start] == host_rows[checkpoint], "Wipe changed saved World fields")
    return dict(fields=len(host_rows[checkpoint]), joined_ticks=len(joined),
                held_ticks=last-first+1, shared_after=len(after))


def observer_recovery(world, report, frames, count=120):
    """Pair host positions and HP with every surviving peer on the same ticks."""
    slots = report_slots(report)
    names = observer_names(slots)
    mask = sum(1 << (seat-1) for seat in slots)
    start = report["restore_tick"]
    ticks = range(start, start+count)
    needed = {b"STATE", b"WORLD", b"OWNERS"}
    if mask & 12:
        needed.add(b"EXTRA")
    host_rows = {t: {} for t in ticks}
    with world.open("rb") as source:
        for raw in source:
            kind, _, _ = raw.partition(b" ")
            if kind not in needed:
                continue
            tick = int(raw.split(None, 2)[1])
            if tick not in ticks:
                continue
            require(kind not in host_rows[tick] and frame_key(raw) == (kind, tick),
                    f"Malformed or repeated host record at {tick}")
            host_rows[tick][kind] = raw.split()[2:]
    positions = {}
    for t, row in host_rows.items():
        require(needed == row.keys(), f"Missing host spectator data at {t}")
        owners = tuple(map(int, row[b"OWNERS"]))
        require(tuple(i+1 for i, uid in enumerate(owners) if uid) == slots and
                len(set(owners) - {0}) == len(slots) and
                row[b"OWNERS"] == host_rows[start][b"OWNERS"], f"Observer identity changed at {t}")
        state, extra = row[b"STATE"], row.get(b"EXTRA")
        if mask & 12:
            require(int(extra[0]) == mask & 12, f"Wrong active EXTRA seats at {t}")
        hp = []
        positions[t] = {}
        for seat in slots:
            if seat == 2:
                require(state[3] == b"1", f"Missing P2 at {t}")
                xyz = state[4:7]
                hp.append(int(row[b"WORLD"][1]))
            else:
                offset = 1 + (seat-3)*5
                xyz = extra[offset:offset+3]
                hp.append(int(extra[offset+3]))
            positions[t][seat] = tuple(map(float, xyz))
        require(min(hp) > 0, f"Missing survivor HP at {t}")
        for name in names:
            samples = frames.get(name, {})
            peer = samples.get(t, samples.get(str(t), ()))
            require(list(peer[:4]) == [mask, 0, 0, 0] and list(peer[5:]) == hp,
                    f"{name} lost control or HP agreement at {t}")
    return positions


def guardian_recovery(world, events, report, positions, group):
    """A recovered HP byte can precede the end of the Helic_30 opening."""
    from qa.progress_reload import verify_observer_fight
    fight = activation(events, "Helic_30", group)
    start = report["restore_tick"]
    require(fight and 0 < fight <= len(positions) - 29, "Missing renewed guardian pursuit")
    scene = host_samples(world, host=True, channel=b"SCENE")
    marks = [line.split() for line in events if line.startswith("APPLIED ") and
             line.split()[2] in ("SCENE", "END_SCENE")]
    release = None
    if marks:
        require(len(marks) == 2 and marks[0][1:] == ["1", "SCENE", "2", str(start)] and
                marks[1][2:] == ["END_SCENE", "2", str(start)] and
                1 < int(marks[1][1]) < fight, "Guardian scene was not released before pursuit")
        release = int(marks[1][1])
    require(all(scene.get(t) == (start if release and t < start+release-1 else 0,)
                for t in positions), "Guardian scene token disagreed with the host")
    proof = verify_observer_fight(world, positions, report_slots(report), start+fight-1, "Helic_30")
    return dict(fight_reentry=fight, scene_release=release, **proof)


def guardian_retarget(path, slots, fight):
    """Isolate the restarted engine's reads from the original P1 fight."""
    previous = None
    replay = False
    reads = {}
    for line in lines(path):
        level, tick, uid, family, seat, distances, _ = target_choice(line)
        if (level, uid, family) != ("Helic_30", 14, "garde_tfeu"):
            continue
        if previous is not None and tick < previous:
            require(not replay and tick <= fight <= previous, "Unexpected guardian clock reset")
            replay = True
        previous = tick
        if not replay or not fight < tick < fight + 30:
            continue
        eligible = tuple(i for i, d in enumerate(distances, 1) if d >= 0)
        parts = line.split()
        require(eligible == slots and seat in slots, f"Wrong guardian target roster at {tick}")
        require(len(parts) == 13 and parts[-2] == "3", f"Missing guardian lock at {tick}")
        if int(parts[-1]):
            reads[seat] = reads.get(seat, 0) + int(parts[-1])
    require(reads, "No direct guardian reads of a recovered player")
    return reads


async def exercise(folder, logs, expire, level, observer=2):
    slots = observer_slots(observer)
    names = observer_names(slots)
    bit = sum(1 << (seat-1) for seat in slots)
    spectating = (1 | bit, bit, 0, 0)
    holding = (bit, bit, 0, 1)
    # Helic_30's normal opening ends near 631 and pursuit starts around
    # 727. Allow every party, including P2 alone, to reach combat again.
    recovery_ticks = 780 if expire and level == "Helic_30" else 120
    checkpoint_at = TEST_ENCOUNTERS[level][1]
    rules = guardian_rules(ROOT, folder, level)
    prefix = f"{level} {TEST_ENCOUNTERS[level][0]} BOSS "
    group, = (int(line[len(prefix):]) for line in rules.read_text().splitlines() if line.startswith(prefix))
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=1, capacity=slots[-1],
                           campaign=folder/"campaign.json", level=level,
                           rules=rules, trace_dir=logs,
                           persistent=True, frames=checkpoint_at+1320+recovery_ticks,
                           pause_budget=0, record_world=True)
    closed = asyncio.Event()
    session = asyncio.create_task(host.session(folder, args, closed))
    clients, tasks = [], {}
    frames = {name: {} for name in ("owner", *names, "resumed")}
    progress = {name: {} for name in frames}
    report = dict(level=level, case="expire" if expire else "resume", group=group, passed=False)
    if len(slots) > 1:
        report["observer_slots"] = slots
    elif slots != (2,):
        report["observer_slot"] = slots[0]
    cp = folder/"checkpoint.log"
    payload = folder/"checkpoint-state.log"

    def trace():
        return sorted(logs.glob("*.trace"))

    async def wait(predicate, label, timeout=8):
        deadline = time.monotonic() + timeout
        while True:
            for task in [session] + [t for pair in tasks.values() for t in pair]:
                if task.done():
                    task.result()
                    raise RuntimeError(f"Unexpected shutdown during {label}")
            result = predicate()
            if result:
                return result
            if time.monotonic() >= deadline:
                recent = {k: list(v.items())[-1:] for k, v in frames.items()}
                raise RuntimeError(f"Timeout during {label}, last frames {recent}")
            await asyncio.sleep(.025)

    async def attach(name, client, slot):
        clients.append(client)
        require(client.slot == slot, f"Wrong seat for {name}")
        client.writer.write(b"ROSTER\nGATES\nACTIVE\nDETAILS\nFLAGS\nCELLS\n")
        if slots[-1] > 2:
            client.writer.write(b"EXTRA\n")
        await client.writer.drain()
        tasks[name] = (asyncio.create_task(receive(client, frames[name], slots, progress[name])),
                       asyncio.create_task(controls(client)))

    def samples(name, after, head, count):
        rows = [(t, r) for t, r in frames[name].items() if t > after and r[:4] == head and
                (name != "observer" or all(frames[n].get(t) == r for n in names[1:]))]
        return rows if len(rows) >= count else None

    try:
        await wait(lambda: args.port, "host startup", 15)
        address = f"127.0.0.1:{args.port}"
        owner = await Client.connect(address, claim=True)
        await attach("owner", owner, 1)
        def active():
            if max(frames["owner"], default=0) <= checkpoint_at:
                return None
            paths = trace()
            return activation(lines(paths[0]), level, group) if len(paths) == 1 else None
        started_at = await wait(active, "boss activation", 35 + checkpoint_at/30)
        report["activation"] = started_at
        await wait(lambda: max(frames["owner"], default=0) >= started_at + 13, "active boss")
        captures = [line for line in lines(cp) if line.startswith("CAPTURE ")]
        require(captures, "No native checkpoint captured between opening and boss lock")
        checkpoint = captures[-1].split(" ", 1)[1].rsplit(" ", 1)[0]
        stamp = int(checkpoint.split()[2])
        require(stamp == checkpoint_at < started_at, "Expected the pre-fight checkpoint")
        report["checkpoint"] = stamp
        observers = await join_observers(address, slots)
        for name, seat in zip(names, slots):
            await attach(name, observers[seat], seat)
        joined = await wait(lambda: samples("observer", 0, spectating, 10), "late spectator")
        cut, before = joined[-1]
        require(before[4] > 0 and not any(before[5:]), "Expected P1 alive and all late joins spectating")
        if slots[-1] > 2:
            require([t for t, _ in joined[-10:]] == list(range(cut-9, cut+1)) and
                    all(r[4] > 0 and not any(r[5:]) for _, r in joined[-10:]),
                    "Sparse spectator was not stable before disconnect")
        report["cut"] = cut
        pair = tasks.pop("owner")
        for task in pair:
            task.cancel()
        await asyncio.gather(*pair, return_exceptions=True)
        started = time.monotonic()
        await owner.close()  # Deliberately omit LEAVE so the real reservation is held.
        waiting = await wait(lambda: samples("observer", cut, holding, 110),
                             "held beyond 90-frame wipe deadline")
        first = waiting[0][0]
        require(len(trace()) == 1 and not (folder/"wipe.txt").exists(), "Premature team wipe")
        if not expire:
            old = owner.token
            resumed = await owner.reconnect(address)
            require(resumed.token and resumed.token != old, "Resume failed to rotate ticket")
            await attach("resumed", resumed, 1)
            await wait(lambda: samples("resumed", first, spectating, 55), "resumed owner")
            restored = await wait(lambda: samples("observer", first, spectating, 55),
                                  "observer after resume")
            common = [t for t, r in restored if frames["resumed"].get(t) == r
                      and r[4] > 0 and not any(r[5:])]
            require(len(common) >= 40, "Resumed clients disagree on life or health")
            require(len(trace()) == 1 and not any(l.startswith(("RESTORE ", "REJECT "))
                                                  for l in lines(cp)), "False wipe on resume")
            report["shared_ticks"] = len(common)
            report["resume_tick"] = common[0]
        else:
            released = await wait(lambda: samples("observer", first, (bit, bit, 0, 0), 1),
                                  "real lease expiry", HOLD_SECONDS + 4)
            elapsed = time.monotonic() - started
            require(elapsed >= HOLD_SECONDS - .15, f"Reservation ended early at {elapsed}s")
            report["expiry_seconds"] = round(elapsed, 3)
            report["released_tick"] = released[0][0]
            alive = await wait(lambda: samples("observer", released[0][0], (bit, 0, 0, 0), recovery_ticks),
                               "survivor restored at checkpoint", 30 + (recovery_ticks-120)/30)
            require([t for t, _ in alive] == list(range(alive[0][0], alive[-1][0]+1)),
                    "Interrupted observer recovery")
            require(all(min(r[5:]) > 0 for _, r in alive), "Spectator did not regain HP on wipe")
            records = lines(cp)
            require(len(trace()) == 2 and records.count("RESTORE " + checkpoint + " WIPE") == 1
                    and not any(l.startswith("REJECT ") for l in records), "Wrong checkpoint rollback")
            source = [l[6:] for l in lines(payload) if l.startswith(f"SAVED {level} {stamp} ")]
            applied = [l[8:] for l in lines(payload) if l.startswith(f"APPLIED {level} {stamp} ")]
            require(len(source) == 1 and source == applied, "Checkpoint state checksum mismatch")
            report["restore_tick"] = alive[0][0]
        held = [t for t, row in frames["observer"].items() if row[3]]
        require(len(held) >= 110 and held == list(range(first, held[-1]+1)), "Interrupted hold")
        require(all(frames["observer"][t][:4] == holding for t in held),
                "Unexpected active seat or life state while waiting")
        if slots[-1] > 2:
            require(all(not any(frames["observer"][t][5:]) and
                        all(frames[n].get(t) == frames["observer"][t] for n in names[1:])
                        for t in held), "Spectators disagreed or gained health during hold")
        report["hold_ticks"] = [first, held[-1]]
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        closed.set()
        try:
            await asyncio.wait_for(session, 20)
        finally:
            jobs = [job for pair in tasks.values() for job in pair]
            for job in jobs:
                job.cancel()
            await asyncio.gather(*jobs, return_exceptions=True)
            for client in clients:
                with suppress(ConnectionError, asyncio.TimeoutError):
                    await asyncio.wait_for(client.close(), 1)
            for path in (cp, payload):
                (logs/path.name).write_text("\n".join(lines(path))+"\n")
            (logs/"samples.json").write_text(json.dumps(frames))
            (logs/"progress.json").write_text(json.dumps(progress))
            (logs/"result.json").write_text(json.dumps(report, indent=2))
    world, = logs.glob("*.world.log")
    report["owner_ticks"] = check_owners(host_samples(world, host=True, channel=b"OWNERS"), report)
    report["progress"] = check_progress(world, report, progress)
    if expire:
        from qa.progress_reload import verify_lease_expiry
        report["recovery"] = verify_lease_expiry(logs)
        report["shared_recovery_ticks"] = report["recovery"]["live_observer_ticks"]
        replay = activation(lines(trace()[-1]), level, group)
        require(replay and replay == report["recovery"]["fight_reentry"],
                "Missing renewed encounter on the first pursuit after recovery")
        if level == "Helic_30":
            report["recovery"]["guardian_main_reads"] = guardian_retarget(
                logs/"target.log", slots, replay)
    report["passed"] = True
    (logs/"result.json").write_text(json.dumps(report, indent=2))
    print("PASS boss lease", json.dumps(report), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--level", choices=TEST_ENCOUNTERS, default="Helic_30")
    parser.add_argument("--case", choices=("resume", "expire", "both"), default="both")
    parser.add_argument("--observer", type=int, choices=(2, 3, 4), default=[2], nargs="+",
                        help="One or more late spectator seats. Defaults to P2.")
    args = parser.parse_args()
    if len(set(args.observer)) != len(args.observer):
        parser.error("Each observer seat may be used once")
    output = ROOT/"buildlogs"/"evidence"
    output.mkdir(exist_ok=True, parents=True)
    base = Path(tempfile.mkdtemp(prefix="boss-lease-", dir=output))
    print("Evidence", base, flush=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    capture_tick = TEST_ENCOUNTERS[args.level][1]
    env["OSO_TEST_CHECKPOINT"] = str(capture_tick)
    failed = []
    for mode in ("resume", "expire"):
        if args.case not in ("both", mode):
            continue
        logs = base/mode
        logs.mkdir()
        if mode == "expire" and args.level == "Helic_30":
            env["OSO_TARGET_LOG"] = str(logs/"target.log")
        try:
            with tempfile.TemporaryDirectory(prefix="boss-lease-") as work, patch.dict(os.environ, env, clear=True):
                asyncio.run(asyncio.wait_for(exercise(Path(work), logs, mode == "expire", args.level,
                                                      args.observer),
                                             120 + capture_tick/30))
        except Exception:
            traceback.print_exc()
            failed.append(mode)
    if failed:
        raise SystemExit("Failed boss lease cases: " + ", ".join(failed))
