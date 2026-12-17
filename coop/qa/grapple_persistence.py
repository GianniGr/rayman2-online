"""Verify a recorded Bast_22 award against its private campaign checkpoint.

python -B qa/grapple_persistence.py buildlogs/evidence/rescue-<run>
Add --require-natural to require a successful automatic post-rescue save.
Add --restart to launch an isolated host from an exact copy of the slot.
Add --use to --restart on a diagnostic grapple build to require a P2
jump and a real mask-8 probe after that same restore.
The source must pass grapple_unlock.audit and retain profile/campaign.json
with its post-award checkpoint. A changed live bit alone is insufficient.
This tests World progress. A playable swing requires its own input route.
"""
import argparse
import asyncio
import json
import os
from pathlib import Path
import sys
import tempfile
from unittest.mock import patch

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from net.campaign import Campaign
from net.progress import Progress
from qa import progress_reload
from qa.checkpoint_live import controls, lines, require, world_fields
from qa.flag_sync import samples
from qa.grapple_entry import audit_air_shot
from qa.grapple_live import BIT, WORD, records
from qa.grapple_unlock import audit
from qa.progress_events import FLAGS, WORDS, only
from qa.progress_reload import restored_values, session

LEVEL = "Bast_22"
JUMP = 180
WINDOW = (120, 335)


def action_mask(local):
    if JUMP <= local < JUMP + 12:
        return 16
    if JUMP + 22 <= local < JUMP + 34:
        return 32
    return 0


async def replay_action(folder, profile, tick):
    """Keep the original two-peer session and drive P2 by its observed ticks."""
    async def idle(peer):
        if peer.slot == 1:
            await controls(peer)

    async def receive(peer, run):
        if peer.slot == 1:
            return await progress_reload.receive(peer, run)
        previous = None
        with (run / "2.flags").open("xb") as flags, (run / "2.cells").open("xb") as cells:
            await peer.send_extended(0)
            while raw := await peer.reader.readline():
                if raw.startswith(b"FLAGS "):
                    flags.write(raw)
                elif raw.startswith(b"CELLS "):
                    cells.write(raw)
                elif raw.startswith(b"WORLD "):
                    local = int(raw.split(b" ", 2)[1]) - tick
                    mask = action_mask(local)
                    if mask != previous or local % 3 == 0:
                        try:
                            await peer.send_extended(mask)
                        except ConnectionError:
                            return
                        previous = mask

    with patch.object(progress_reload, "controls", idle):
        await session(folder, profile, WINDOW[1] + 30, level=LEVEL, receiver=receive)


def verify_action(run, tick):
    logs = run / "logs"
    begin, end = (tick + local for local in WINDOW)
    timeline = [(int(r[1]), int(r[2]), r[3]) for r in records(logs, "*.interaction.log")
                if r[0] == "LEVEL"]
    require(len(timeline) >= WINDOW[1] and all(row == (tick + i, i, LEVEL)
            for i, row in enumerate(timeline, 1)), "Interrupted native restart timeline")
    world = only(logs, "*.world.log")
    owners = samples(world, host=True, channel=b"OWNERS")
    current = owners[begin]
    require(0 not in current[:2] and current[0] != current[1] and current[2:] == (0, 0)
            and all(owners.get(t) == current for t in range(begin, end + 1)),
            "Restarted P2 lease changed")
    cells = samples(world, host=True, channel=b"CELLS")
    for seat in (1, 2):
        peer = samples(run / f"{seat}.cells", channel=b"CELLS")
        require(all(t in cells and cells[t][WORD] & (1 << BIT) and cells[t] == peer.get(t)
                    for t in range(begin, end + 1)), f"P{seat} missing restart power cells")
    return audit_air_shot(logs, begin, end, 2, current[1], offset=tick)


def natural_save(source, meta, award, checkpoint):
    """The first automatic capture may be superseded by a later native save."""
    require("test_checkpoint" not in meta, "Diagnostic save timing was requested")
    events = [row.split() for row in lines(only(source, "*.life.log"))
              if row.split()[:1] == ["GRAPPLE_SAVE"]]
    require(len(events) == 1 and len(events[0]) == 3, "Expected one grapple save receipt")
    _, tick, kind = events[0]
    require(kind in {"GRAPPLE", "SAI", "PLACEMENT", "OVERLAP"}, "Unexpected save source")
    require(tick.isascii() and tick.isdecimal() and len(tick) <= 10 and
            award <= int(tick) <= checkpoint, "Automatic save outside the recorded award window")
    return dict(tick=int(tick), source=kind)


def stage(source, private, award):
    profile = source / "profile" / "campaign.json"
    require(profile.is_file(), "Missing the route's retained private campaign")
    copy = private / "campaign.json"
    with copy.open("xb") as out:
        out.write(profile.read_bytes())
    campaign = Campaign(copy, [LEVEL], LEVEL)
    require(campaign.level == LEVEL and campaign.revision == 1, "Expected the original rescue visit")
    slot = Progress.for_campaign(profile, campaign.revision)
    world = only(source, "*.world.log")
    cells = samples(world, host=True, channel=b"CELLS")
    flags = samples(world, host=True, channel=b"FLAGS")
    candidate = slot.candidate(LEVEL, max(cells))
    require(candidate and candidate[0] >= award, "Missing a valid checkpoint after the rescue award")
    tick, row, state, raw = candidate
    require(slot.path.is_file() and slot.path.read_bytes() == raw, "Expected an intact primary save")
    fields = world_fields(state)
    require(set(fields) == set(FLAGS + WORDS), "Incomplete saved World progress")
    values = tuple(int.from_bytes(fields[k][-1], "little") for k in FLAGS + WORDS)
    require(tick in cells and tick in flags and flags[tick] + cells[tick] == values and
            cells[tick][WORD] & (1 << BIT), "Saved fields disagree with the recorded grapple award")
    # Keep the original campaign identity and slot bytes. Do not repair,
    # repack or copy a map entry over a missing checkpoint.
    replay = Progress.for_campaign(copy, campaign.revision)
    with replay.path.open("xb") as out:
        out.write(raw)
    pin = private / "pin"
    pin.mkdir()
    require(replay.resume(pin, LEVEL) == tick and (pin / "restore.txt").read_bytes() == row and
            (pin / "checkpoint-state.bin").read_bytes() == state, "Changed checkpoint during staging")
    return copy, tick, values


def verify(private, tick, values):
    run = private / "host"
    pin = private / "pin"
    record, = lines(pin / "restore.txt")
    events = lines(run / "checkpoint.log")
    require(events.count(f"RESTORE {record} WIPE") == 1 and
            not any(e.startswith(("REJECT ", "ENTRY ")) for e in events), "Unexpected restore path")
    state = (pin / "checkpoint-state.bin").read_bytes()
    applied = [e for e in lines(run / "checkpoint-state.log") if e.startswith("APPLIED ")]
    digest = int.from_bytes(state[-4:], "little")
    require(len(applied) == 1 and applied[0].startswith(f"APPLIED {LEVEL} {tick} ") and
            applied[0].endswith(f" {digest:08x}"), "Native host applied a different save")
    require(restored_values(private / "survey.log", LEVEL) == values, "Native save readback changed")
    world = only(run / "logs", "*.world.log")
    window = set(range(tick + 1, tick + 121))
    common = window.copy()
    for channel in (b"FLAGS", b"CELLS"):
        host = samples(world, host=True, channel=channel)
        require(host and min(host) == tick + 1 and window <= host.keys(), "Incomplete restart timeline")
        if channel == b"CELLS":
            require(all(v[WORD] & (1 << BIT) for v in host.values()), "Host lost the grapple award")
        for seat in (1, 2):
            peer = samples(run / f"{seat}.{channel.decode().lower()}", channel=channel)
            require(all(host.get(t) == v for t, v in peer.items()), f"P{seat} progress mismatch")
            common.intersection_update(peer)
    require(len(common) >= 90, "Insufficient shared diagnostic peer readbacks")
    return len(common)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--require-natural", action="store_true",
                        help="Require a post-award native save without diagnostic timing")
    parser.add_argument("--restart", action="store_true")
    parser.add_argument("--use", action="store_true", help="Require a post-restore P2 grapple probe")
    args = parser.parse_args()
    if args.use and not args.restart:
        parser.error("--use requires --restart on a diagnostic host")
    _, _, award = audit(args.source)
    with tempfile.TemporaryDirectory(prefix="oso-grapple-replay-") as work:
        root = Path(work)
        profile, tick, values = stage(args.source, root, award)
        result = dict(award=award, checkpoint=tick, saved_fields=len(values))
        meta = json.loads((args.source / "route.json").read_text())
        if args.require_natural:
            result["automatic_save"] = natural_save(args.source, meta, award, tick)
        if "test_checkpoint" in meta:
            result["diagnostic_save_requested"] = meta["test_checkpoint"]
            print("Diagnostic save timing enabled. Automatic checkpoint timing is unverified.")
        if args.restart:
            clean = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
            clean["OSO_SAVE_SURVEY"] = str(root / "survey.log")
            run = root / "host"
            if args.use:
                clean["OSO_GRAPPLE_LOG"] = str(run / "logs" / "grapple.log")
                clean["OSO_SHOT_LOG"] = str(run / "logs" / "shot.log")
            with patch.dict(os.environ, clean, clear=True):
                job = replay_action(run, profile, tick) if args.use else session(run, profile, 180, level=LEVEL)
                asyncio.run(asyncio.wait_for(job, timeout=100))
            result["shared_restart_ticks"] = verify(root, tick, values)
            if args.use:
                result["restored_air_shot"] = verify_action(run, tick)
        print("PASS grapple progress", json.dumps(result))


if __name__ == "__main__":
    main()
