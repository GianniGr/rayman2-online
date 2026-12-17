"""Verify Morb_20 switch 28 on a fresh host and after a team wipe.

Run python -B qa/switch_reload.py on the built private host. P2 reaches
the native switch using ordinary controls. Only checkpoint timing and
the two subsequent deaths are forced. Use --check DIR to audit saved
diagnostic traces offline.
"""
import argparse
import asyncio
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
if not __package__:
    sys.path.insert(0, str(ROOT))
from net.checkpoints import BINDING, ENEMY, ENTRY, HEADER, SCALAR, SCRIPT, validate
from net.progress import Progress
from net.protocol import frame_key
from qa.checkpoint_live import lines, require
from qa.progress_events import only
from qa.progress_reload import session
from qa.switch_live import active_switch, feedback_route, observe, verify_hit

LEVEL = "Morb_20"
SAVE_AT = 1080
WIPE_AT = 300


async def receive(peer, folder):
    with (folder / f"peer-{peer.slot}.frames").open("xb") as out:
        while raw := await peer.reader.readline():
            if raw.startswith((b"WORLD ", b"STATE ", b"LIFE ")):
                out.write(raw)


def keep_logs(folder, evidence):
    for pattern in ("checkpoint.txt", "checkpoint-state.bin", "checkpoint*.log", "*.frames", "logs/*"):
        for path in folder.glob(pattern):
            if path.is_file():
                shutil.copyfile(path, evidence / path.name)


async def run(root, proof):
    start, recovered = proof / "start", proof / "recovery"
    start.mkdir()
    recovered.mkdir()
    capture = root / "capture"
    capture.mkdir()
    campaign = capture / "campaign.json"
    clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env = dict(clean, OSO_AI_WATCH="28", OSO_SHOT_LOG=str(start / "shot.log"),
               OSO_IMPACT_LOG=str(start / "impact.log"), OSO_TEST_CHECKPOINT=str(SAVE_AT),
               OSO_SAVE_SURVEY=str(start / "survey.log"))
    try:
        with patch.dict(os.environ, env, clear=True):
            routed = await feedback_route(start, capture)
        hit = verify_hit(routed)
        require(hit < SAVE_AT, "Switch activated after capture")
        print("Native P2 switch hit", hit, flush=True)
    finally:
        keep_logs(capture, start)
    slot = Progress.for_campaign(campaign, 1)
    pin = root / "staged"
    require(slot.resume(pin, LEVEL) == SAVE_AT and
            (pin / "restore.txt").read_bytes() == (start / "checkpoint.txt").read_bytes() and
            (pin / "checkpoint-state.bin").read_bytes() == (start / "checkpoint-state.bin").read_bytes(),
            "The durable slot did not preserve the exact post-switch checkpoint")
    replay = root / "replay"
    env = dict(clean, OSO_TEST_DEATH="1", OSO_TEST_WIPE="1", OSO_TEST_WIPE_AT=str(WIPE_AT),
               OSO_SAVE_SURVEY=str(recovered / "survey.log"))
    try:
        with patch.dict(os.environ, env, clear=True):
            await session(replay, campaign, WIPE_AT + 360, level=LEVEL,
                          receiver=receive, subscriptions=b"ROSTER\nDETAILS\n")
    finally:
        keep_logs(replay, recovered)


def switch_record(row, payload):
    require(validate(row, payload, LEVEL, SAVE_AT) and int(row.split()[2]) == SAVE_AT,
            "Invalid checkpoint pair or unexpected tick")
    header = HEADER.unpack_from(payload)
    require(header[0] in (b"OSC5", b"OSC6", b"OSC7", b"OSC8"), "Missing typed script data")
    pos = HEADER.size + header[-1] * ENTRY.size
    for layout in (SCALAR, ENEMY, BINDING):
        pos += 4 + int.from_bytes(payload[pos:pos + 4], "little") * layout.size
    count = int.from_bytes(payload[pos:pos + 4], "little")
    fields = SCRIPT.iter_unpack(payload[pos + 4:pos + 4 + count * SCRIPT.size])
    found = [f for f in fields if f[:4] == (28, 20, 22, 6)]
    require(len(found) == 1 and found[0][4:] == (1, 0, 0, 0, 0, b"\1\0\0\0"),
            "Saved checkpoint lacks activated switch 28 Boolean 6")
    return found[0][:4]


def decisions(trace):
    events = [line.split() for line in lines(trace)]
    require([r for r in events if r[0] == "VISIT"] == [["VISIT", "1", LEVEL]],
            "Unexpected native level sequence")

    def edge(*identity):
        hits = [int(r[1]) for r in events if r[:1] == ["EDGE"] and r[2] == LEVEL
                and tuple(map(int, r[3:])) == identity]
        require(len(hits) == 1, f"Missing or repeated native rule change {identity} in {trace.name}")
        return hits[0]

    init = edge(19, 16, 18, 0, 1, 3)
    door = edge(19, 16, 18, 0, 3, 4)
    fan = edge(15, 12, 14, 0, 1, 2)
    require(init == 1 and init < door <= 240 and init < fan <= 240,
            "The linked door and fan did not respond after initialization")
    return dict(door=door, fan=fan)


def snapshots(path):
    frames = {}
    with path.open("rb") as source:
        for raw in source:
            if not raw.startswith((b"STATE ", b"LIFE ", b"WORLD ")):
                continue
            key = frame_key(raw)
            require(key, f"Malformed frame in {path.name}")
            kind, tick = key
            frame = frames.setdefault(tick, {})
            require(kind not in frame, f"Repeated {kind} on tick {tick}")
            frame[kind] = raw.split()[2:]
    return frames


def verify_frames(folder, boundary, expected):
    frames = snapshots(only(folder, "*.world.log"))
    first, wipe = SAVE_AT + 1, SAVE_AT + WIPE_AT
    require(min(frames) == first and frames[wipe - 180][b"LIFE"][0] == b"1" and
            frames[wipe][b"LIFE"][0] == b"3", "Missing the staged single death or team wipe")
    require(wipe <= boundary < max(frames) and
            all(frames[t][b"LIFE"][0] == b"3" for t in range(wipe, boundary + 1)),
            "The team did not remain dead through the engine wipe boundary")
    peers = [snapshots(folder / f"peer-{seat}.frames") for seat in (1, 2)]
    require(len(frames) == max(frames) - first + 1 and
            all(peer.keys() <= frames.keys() for peer in peers), "Broken host timeline")
    for t, frame in frames.items():
        require(set(frame) == {b"STATE", b"WORLD", b"LIFE"} and frame[b"STATE"][3] == b"1",
                f"Missing party at tick {t}")
        require(active_switch([v.decode("ascii") for v in frame[b"WORLD"]]),
                f"Switch 28 lost its linked signal on tick {t}")
        for peer in peers:
            require(t not in peer or peer[t] == frame, f"Peer differed at tick {t}")
    shared = peers[0].keys() & peers[1].keys()
    counts = []
    for begin in (first, boundary + 1):
        require(frames[begin][b"STATE"] == expected, f"Incorrect checkpoint positions at tick {begin}")
        for t in range(begin, begin + 90):
            frame = frames.get(t, {})
            require(frame and frame[b"LIFE"][0] == b"0" and
                    min(map(int, frame[b"WORLD"][:2])) > 0, f"Missing live party at tick {t}")
        common = len(shared.intersection(range(begin, begin + 90)))
        require(common >= 60, "Insufficient shared switch samples after restore")
        counts.append(common)
    return dict(host_ticks=len(frames), shared_ticks=len(shared), live_windows=counts)


def verify(proof):
    start, recovered = proof / "start", proof / "recovery"
    hit = verify_hit(observe(start, only(start, "*.world.log"), feedback=True))
    require(hit < SAVE_AT, "Switch was hit too late")
    row, = lines(start / "checkpoint.txt")
    require(f"CAPTURE {row} TEST" in lines(start / "checkpoint.log"), "Checkpoint timing unconfirmed")
    payload = (start / "checkpoint-state.bin").read_bytes()
    record = (start / "checkpoint.txt").read_bytes()
    require(record.startswith(b"CP1 "), "Expected a two-player checkpoint")
    xyz = record.split()[3:]
    expected = xyz[:3] + [b"1"] + xyz[3:]
    capture = snapshots(only(start, "*.world.log"))[SAVE_AT]
    require(capture[b"STATE"] == expected and
            active_switch([v.decode("ascii") for v in capture[b"WORLD"]]),
            "Positions or active switch state differ from the capture tick")
    saved = [line[6:] for line in lines(start / "checkpoint-state.log")
             if line.startswith(f"SAVED {LEVEL} {SAVE_AT} ")]
    require(len(saved) == 1 and saved[0].endswith(f" {int.from_bytes(payload[-4:], 'little'):08x}"),
            "Native checksum disagrees with saved bytes")
    events = lines(recovered / "checkpoint.log")
    applied = lines(recovered / "checkpoint-state.log")
    require(events.count(f"RESTORE {row} WIPE") == 2 and
            not any(e.startswith(("REJECT ", "ENTRY ")) for e in events) and
            applied.count(f"APPLIED {saved[0]}") == 2, "Both launches must commit the same checkpoint")
    traces = sorted(recovered.glob("*.trace"))
    require(len(traces) == 2, "Expected fresh restart and one wipe only")
    markers = [line.split() for trace in traces for line in lines(trace) if line.startswith("BOUNDARY ")]
    require(len(markers) == 1 and markers[0][2:] == ["WIPE", LEVEL, "0"],
            "Expected one confirmed wipe boundary")
    boundary = int(markers[0][1])
    for trace in traces:
        changes = lines(trace.with_suffix(".interaction.log"))
        require(not any(line.startswith(("SWITCH ", "BOOL ")) and
                        "Morb_20:28:interrupteur:OLD_interrupteu " in line and
                        (line.startswith("SWITCH ") or line.split()[3] == "6") for line in changes),
                "A new switch interaction occurred after resume")
    return dict(hit=hit, checkpoint=SAVE_AT, wipe_boundary=boundary,
                sha256=hashlib.sha256(record + payload).hexdigest(),
                local_switch=switch_record(record, payload), **verify_frames(recovered, boundary, expected),
                native_decisions=[decisions(trace) for trace in traces])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", type=Path)
    args = parser.parse_args()
    proof = args.check
    if not proof:
        parent = ROOT / "buildlogs" / "evidence"
        parent.mkdir(parents=True, exist_ok=True)
        proof = Path(tempfile.mkdtemp(prefix="switch-reload-", dir=parent))
        print("Evidence", proof, flush=True)
        from qa.puzzle_capture import capture
        with tempfile.TemporaryDirectory(prefix="oso-switch-cp-") as work, capture(proof, "reload"):
            asyncio.run(asyncio.wait_for(run(Path(work), proof), timeout=160))
    result = verify(proof)
    print("PASS P2 switch, fresh host, team wipe and linked native decisions", json.dumps(result))


if __name__ == "__main__":
    main()
