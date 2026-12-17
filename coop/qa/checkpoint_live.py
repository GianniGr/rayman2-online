"""Hidden Windows integration. Run python -B qa/checkpoint_live.py after a build.

Use the production host session and sandboxed runtime. Two loopback clients
stay connected through a wipe. A second host starts in empty scratch with
only the durable campaign. No personal save path or desktop input is used.
"""
import argparse
import asyncio
from contextlib import suppress
import hashlib
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from net import health_transfer, host
from net.campaign import Campaign
from net.checkpoints import validate, valid_entry, HEADER, ENTRY, SCALAR, ENEMY, BINDING, SCRIPT, checksum
from net.client import Client
from net.progress import Progress
from net.protocol import frame_key

LEVEL = "Morb_00"
WIPE = 600
DEATH = WIPE - 180


def require(condition, detail):
    if not condition:
        raise RuntimeError(detail)


def lines(path):
    return path.read_text(encoding="ascii", errors="replace").splitlines()


async def controls(peer):
    try:
        while True:
            await peer.send(0)
            await asyncio.sleep(.05)
    except ConnectionError:
        return  # The host closes both connections at the end of each run.


async def receive(peer, frames):
    try:
        while True:
            raw = await peer.reader.readline()
            if not raw:
                return
            if raw.startswith((b"ROSTER ", b"LEVEL ")):
                continue
            key = frame_key(raw)
            if key and key[0] in (b"LIFE", b"WORLD", b"CREDIT", b"STATE"):
                frames.setdefault(key[1], {})[key[0]] = raw.split()[2:]
    except ConnectionError:
        return


async def run_session(root, number, campaign):
    folder = root / str(number)
    folder.mkdir()
    trace = folder / "logs"
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=2, capacity=2,
                           campaign=campaign, level=LEVEL, rules=None,
                           trace_dir=trace, pause_budget=0, persistent=True,
                           frames=1100 if number == 1 else 480)
    closed = asyncio.Event()
    # persistent=True requests the relay's actual port via its ready callback.
    # Calling session directly keeps the scratch evidence until verification.
    peers, tasks = [], []
    snapshots = [{}, {}]
    main = asyncio.create_task(host.session(folder, args, closed))
    try:
        while not args.port:
            if main.done():
                await main
                raise RuntimeError("Host stopped before opening its listener")
            await asyncio.sleep(.02)
        for frames in snapshots:
            peer = await Client.connect("127.0.0.1:" + str(args.port))
            peers.append(peer)
            peer.writer.write(b"ROSTER\nCREDITS\n")
            await peer.writer.drain()
            tasks.extend([asyncio.create_task(controls(peer)),
                          asyncio.create_task(receive(peer, frames))])
        require({p.slot for p in peers} == {1, 2}, "Missing diagnostic seat")
        await main
        for task in tasks:
            if task.done():
                task.result()
    finally:
        closed.set()
        if not main.done():
            main.cancel()
            with suppress(asyncio.CancelledError):
                await main
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        for peer in peers:
            with suppress(ConnectionError, asyncio.TimeoutError):
                await asyncio.wait_for(peer.close(), 1)
    records = lines(folder / "checkpoint.log")
    state = [] if number == 4 else lines(folder / "checkpoint-state.log")
    traces = sorted(trace.glob("*.trace"))
    print("Run", number, "native launches", len(traces), "checkpoints", records[-6:], flush=True)
    require(len(traces) == (2 if number in (1, 4) else 1), "Unexpected native restart count")
    if number != 3:
        require(not any(line.startswith("REJECT ") for line in records), "Native checkpoint rejected")
    return folder, snapshots, records, state, traces


def verify_peers(snapshots, first, counters):
    credit = counters.encode("ascii").split()[-3:]
    observations = []
    for frames in snapshots:
        complete = {tick: data for tick, data in frames.items()
                    if {b"LIFE", b"WORLD", b"STATE", b"CREDIT"} <= data.keys()}
        require(len(complete) > 10, "Missing paired host snapshots")
        single = [tick for tick, f in complete.items() if f[b"LIFE"][0] == b"1"]
        if first:
            require(len(single) >= 3, "Single-player death not seen by both peers")
            require(max(single) - min(single) >= 60, "Survivor window was interrupted")
            require(any(int(complete[t][b"WORLD"][1]) > 0 for t in single),
                    "Seat two did not survive the first death")
            require(any(t > max(single) and f[b"LIFE"][0] == b"3"
                        for t, f in complete.items()), "Missing two-player wipe on the wire")
        recovered = [t for t, f in complete.items() if t > max(single, default=0)
                     and f[b"LIFE"][0] == b"0" and min(map(int, f[b"WORLD"][:2])) > 0]
        require(len(recovered) > 5, "No live party after recovery")
        observations.append({t: complete[t] for t in recovered})
    common = observations[0].keys() & observations[1].keys()
    require(len(common) > 5 and all(observations[0][t] == observations[1][t] for t in common),
            "Peers disagree on restored world, health or credits")
    require(any(observations[0][t][b"CREDIT"] == credit for t in common),
            "Neither client saw the saved checkpoint credit totals")
    print("Matching recovered snapshots", len(common), flush=True)


def verify_restore(records, state, row, counters, source, previous=False):
    reason = " PREVIOUS" if previous else " WIPE"
    require(records.count("RESTORE " + row + reason) == 1,
            "Expected one native restore of the exact saved position and tick")
    require(state.count("RESTORE " + counters) == 1,
            "Native sidecar identity or collectible totals did not match")
    level, key, count = counters.split()[:3]
    def values(lines, event):
        prefix = f"{event} {level} {key} "
        return [s[len(prefix):] for s in lines if s.startswith(prefix)]
    saved = values(source, "SAVED")
    require(len(saved) == 1 and values(state, "APPLIED") == saved,
            "Scalar, enemy, binding counts or checkpoint checksum changed")
    captured = values(source, "SAVED_ITEM")
    restored = values(state, "ITEM")
    require(len(captured) == len(set(captured)) == int(count)
            and sorted(captured) == sorted(restored), "Collectible ID sets changed")
    print("Checkpoint payload", saved[0], "exact collectible IDs", sorted(captured), flush=True)


def publish_rejected(scratch, slot, row, binary):
    # Keep both checksums valid. Only the running engine can reject this
    # nonexistent collectible, so a Python-only fallback cannot pass.
    fields = list(HEADER.unpack_from(binary))
    fields[2] += 1
    pos = HEADER.size + fields[-1] * ENTRY.size
    known = {uid for uid, _, _ in ENTRY.iter_unpack(binary[HEADER.size:pos])}
    uid = next(i for i in range(65536, 0, -1) if i not in known)
    body = binary[HEADER.size:-4]
    if fields[0] in (b"OSC7", b"OSC8"):
        # Insert before any generated suffix, with a matching zero weight.
        start = len(body) - fields[-1] - 4 - health_size(binary)
        body = body[:start] + b"\0" + body[start:]
    fields[-1] += 1
    fake = HEADER.pack(*fields) + ENTRY.pack(uid, 0x7fffffff, 0x7fffffff) + body
    fake += struct.pack("<I", checksum(fake))
    parts = row.split()
    parts[2] = str(fields[2])
    candidate = " ".join(parts)
    (scratch / "checkpoint.txt").write_bytes((candidate + "\n").encode("ascii"))
    (scratch / "checkpoint-state.bin").write_bytes(fake)
    require(slot.save(scratch, LEVEL) == fields[2], "Bad test publication")
    return candidate


def health_size(raw):
    return health_transfer.SIZE if raw[:4] == b"OSC8" else 0


def award_marker(raw):
    """W43 in a validated weighted checkpoint or ledger."""
    end = len(raw) - 4 - health_size(raw)
    return raw[end-4:end]


def world_fields(raw):
    """Compare by designer identity. Numeric family/model IDs are map-local."""
    header = HEADER.unpack_from(raw)
    require(header[0] in (b"OSC5", b"OSC6", b"OSC7", b"OSC8", b"OSP2", b"OSP3"), "Missing typed script records")
    if header[0] == b"OSP3":
        require(valid_entry(raw, header[1].rstrip(b"\0").decode("ascii")), "Invalid health entry")
    pos = HEADER.size + header[-1] * ENTRY.size
    layouts = [SCALAR] if header[0] in (b"OSP2", b"OSP3") else [SCALAR, ENEMY, BINDING]
    for layout in layouts:
        pos += 4 + struct.unpack_from("<I", raw, pos)[0] * layout.size
    count = struct.unpack_from("<I", raw, pos)[0]
    end = pos + 4 + count * SCRIPT.size
    tail = {b"OSP3": 4 + health_transfer.SIZE, b"OSC6": 8, b"OSC7": 8 + header[-1],
            b"OSC8": 8 + header[-1] + health_size(raw)}.get(header[0], 4)
    require(len(raw) == end + tail, "Wrong script payload length")
    return {(r[3] if not r[8] else f"{r[3]}[{r[8]-1}]"): r[4:] for r in SCRIPT.iter_unpack(raw[pos+4:end])
            if r[0] == 3 and r[6] & 0x3c0 == 0x80}


async def transfer(root):
    """A forced map boundary followed by a host restart on the destination."""
    campaign = root / "transfer.json"
    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    level = "Water_10"
    with patch.dict(os.environ, dict(clean, OSO_TEST_LEVEL_NEXT=level), clear=True):
        first, _, records, _, _ = await run_session(root, 4, campaign)
    meta = json.loads(campaign.read_text(encoding="ascii"))
    require((meta["level"], meta["previous"], meta["revision"]) == (level, LEVEL, 2),
            "Transfer failed to commit the expected destination")
    applied = "ENTRY " + level + " PLAYER"
    require(records.count(applied) == 1, "Missing first destination entry")
    slot = Progress.for_campaign(campaign, 2)
    raw = slot.entry.read_bytes()
    require(valid_entry(raw, level) and raw == (first / "checkpoint-state.entry").read_bytes(),
            "Missing or stale durable map entry")
    original = world_fields(raw)
    require(original, "No cross-map World fields in native transfer")
    print("Transfer", level, "tick", HEADER.unpack_from(raw)[2],
          "player World indices", sorted(original, key=str), flush=True)
    with patch.dict(os.environ, dict(clean, OSO_TEST_CHECKPOINT="2"), clear=True):
        second, _, records, _, _ = await run_session(root, 5, campaign)
    require(records.count(applied) == 1, "Fresh host failed to apply the durable entry")
    row = (second / "checkpoint.txt").read_bytes()
    state = (second / "checkpoint-state.bin").read_bytes()
    require(validate(row, state, level, 480), "Invalid fresh host checkpoint after entry")
    current = world_fields(state)
    changed = sorted((i for i, value in original.items() if current.get(i) != value), key=str)
    require(not changed, f"Player World fields changed by checkpoint {row.split()[2]}: {changed}")
    print("PASS transferred and recaptured", len(original), "registered player World fields",
          "at destination checkpoint", int(row.split()[2]), flush=True)


async def exercise(root, fallback=False):
    campaign = root / "host.json"
    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    with patch.dict(os.environ, dict(clean, OSO_TEST_CHECKPOINT="180", OSO_TEST_DEATH="1",
                                    OSO_TEST_WIPE="1", OSO_TEST_WIPE_AT=str(WIPE)), clear=True):
        folder, snapshots, records, state, traces = await run_session(root, 1, campaign)
    life = lines(traces[0].with_suffix(".life.log"))
    require("DEATH %d 1" % DEATH in life and "DEATH %d 2" % WIPE in life,
            "Both forced deaths must occur in the same engine process")
    masks = {int(f[1]): int(f[2]) for f in map(str.split, life) if f and f[0] == "LIFE"}
    require(masks.get(DEATH) == 1 and masks.get(WIPE) == 3 and
            masks.get(WIPE - 60) == 1, "Single death reset the party or final death missed wipe")
    require(any(r.startswith("CAPTURE CP1 ") and r.endswith(" TEST") for r in records),
            "Native forced checkpoint did not run")
    restored = [r[len("RESTORE "):-len(" WIPE")] for r in records
                if r.startswith("RESTORE ") and r.endswith(" WIPE")]
    require(len(restored) == 1, "Level restart did not restore a native checkpoint")
    row = restored[0]
    require(any(r.startswith("CAPTURE " + row + " ") for r in records),
            "Restored a position that was never published by this host")
    key = int(row.split()[2])
    captures = [r[len("CAPTURE "):] for r in state if r.startswith(f"CAPTURE {LEVEL} {key} ")]
    require(len(captures) == 1, "Missing sidecar capture")
    verify_restore(records, state, row, captures[0], state)
    verify_peers(snapshots, True, captures[0])
    meta = json.loads(campaign.read_text(encoding="ascii"))
    require(meta["level"] == LEVEL and meta["revision"] == 1, "Unexpected campaign transition")
    scratch = root / "verify"
    tick = Progress.for_campaign(campaign, 1).resume(scratch, LEVEL)
    require(tick is not None, "No durable host checkpoint")
    published = (scratch / "restore.txt").read_bytes()
    binary = (scratch / "checkpoint-state.bin").read_bytes()
    require(validate(published, binary, LEVEL, tick), "Invalid durable checkpoint")
    require((folder / "checkpoint.txt").read_bytes() == published and
            (folder / "checkpoint-state.bin").read_bytes() == binary, "Stale durable checkpoint")
    current = published.decode("ascii").strip()
    saved = [r[len("CAPTURE "):] for r in state if r.startswith(f"CAPTURE {LEVEL} {tick} ")]
    require(len(saved) == 1, "No state record for durable checkpoint")
    source = state
    print("Durable checkpoint", tick, hashlib.sha256(published + binary).hexdigest(), flush=True)
    with patch.dict(os.environ, clean, clear=True):
        _, snapshots, records, state, _ = await run_session(root, 2, campaign)
    verify_restore(records, state, current, saved[0], source)
    verify_peers(snapshots, False, saved[0])
    if fallback:
        other = root / "fallback.json"
        Campaign(other, [LEVEL], LEVEL)
        slot = Progress.for_campaign(other, 1)
        require(slot.save(scratch, LEVEL) == tick, "Could not seed previous checkpoint")
        bad = publish_rejected(scratch, slot, current, binary)
        with patch.dict(os.environ, clean, clear=True):
            _, snapshots, records, state, _ = await run_session(root, 3, other)
        require([line for line in records if line.startswith("REJECT ")] ==
                ["REJECT " + bad + " WIPE"], "Expected exactly one native rejection")
        verify_restore(records, state, current, saved[0], source, previous=True)
        verify_peers(snapshots, False, saved[0])
        print("PASS host rejected unknown actor and restored previous generation", flush=True)


if __name__ == "__main__":
    if os.name != "nt":
        raise SystemExit("Windows native host required")
    cli = argparse.ArgumentParser(description=__doc__)
    modes = cli.add_mutually_exclusive_group()
    modes.add_argument("--fallback", action="store_true", help="Exercise native rejection and previous checkpoint")
    modes.add_argument("--transfer", action="store_true", help="Only test cross-map registered World fields")
    args = cli.parse_args()
    with tempfile.TemporaryDirectory(prefix="oso-cp-live-") as tmp:
        # Leave time for the production host's bounded stop_engine cleanup.
        job = transfer(Path(tmp)) if args.transfer else exercise(Path(tmp), args.fallback)
        asyncio.run(asyncio.wait_for(job,
                                    timeout=195 if args.fallback else 135))
    if not args.transfer:
        print("PASS single death, full wipe, native checkpoint and fresh host recovery", flush=True)
