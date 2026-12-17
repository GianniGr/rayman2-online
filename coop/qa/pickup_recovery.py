"""Replay a recorded Water_10 transfer through the current save supervisor offline.

Run python -B -m qa.pickup_recovery buildlogs/evidence/pickup-transfer-8j2c1rcm
Use --late-entry only for a recorded timing control. No game process is started.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import tempfile
from unittest.mock import patch

from net import checkpoints as cp
from net import host
from net.campaign import Campaign
from net.progress import Progress
from qa.checkpoint_live import require, world_fields
from qa.flag_sync import check_flags, check_pickup, check_pickup_cell, samples
from qa.pickup_transfer import DESTINATION, EXIT, check_first_update


SOURCE = "Water_10"
LEVELS = (SOURCE, DESTINATION)


def verify_recording(source, *, early=True):
    profile = source / "progress.json"
    with tempfile.TemporaryDirectory() as work:
        copy = Path(work) / "progress.json"
        copy.write_bytes(profile.read_bytes())
        game = Campaign(copy, LEVELS, SOURCE)
    require((game.level, game.previous, game.revision) == (DESTINATION, SOURCE, 2),
            "Expected one Water_10 to Morb_00 transfer")
    slot = Progress.for_campaign(profile, game.revision)
    transfer = slot.entry.read_bytes()
    require(cp.valid_entry(transfer, DESTINATION, EXIT) and cp.registered_world(transfer),
            "Expected all 52 fields from this transfer")
    fields = world_fields(transfer)
    signed, = source.glob("progress.json.*.osl")
    data = signed.read_bytes()
    ledger = data[32:]
    key = (game.campaign_id + "/" + SOURCE.casefold()).encode("ascii")
    require(hashlib.sha256(key + ledger).digest() == data[:32] and
            cp.ledger_items(ledger, SOURCE, EXIT) == {(44, 9, 10)} and
            cp.ledger_awards(ledger) == {(44, 1)}, "Missing or mismatched Lum 44 ledger")
    report = {}
    for phase, base, count in (("route", EXIT, 400), ("restart", 0, 360)):
        folder = source / phase
        require((folder / "checkpoint-state.entry").read_bytes() == transfer,
                "Record differs from the durable entry")
        check_first_update(folder / "entry-update.log", fields, early)
        world, = (folder / "logs").glob("*.world.log")
        peers = [folder / f"peer-{seat}.flags" for seat in (1, 2)]
        check_flags(world, peers)
        if phase == "route":
            with world.open("rb") as stream:
                boundary = [line for line in stream if line.startswith((
                    b"STATE 970 ", b"WORLD 970 ", b"STATE 971 ", b"WORLD 971 "))]
            credit, = (folder / "logs").glob("*.credit.log")
            hit = check_pickup(world, peers, credit)
            cell = check_pickup_cell(world, hit["tick"])
            require(hit["tick"] < EXIT and int.from_bytes(fields[45][-1], "little") == hit["after"]
                    and int.from_bytes(fields["42[5]"][-1], "little") == cell["after"],
                    "Recorded pickup missing from the outgoing World transfer")
            report["pickup_tick"] = hit["tick"]
        flags = samples(world, host=True)
        cells = samples(world, host=True, channel=b"CELLS")
        shared = set(range(base + 1, base + count + 1))
        for peer in peers:
            shared.intersection_update(samples(peer))
        keys = [6, 20, 45, 46, 49, 50, 67] + [f"42[{i}]" for i in range(45)]
        expected = tuple(int.from_bytes(fields[k][-1], "little") for k in keys)
        require(len(shared) == count and all(flags[t] + cells[t] == expected for t in shared),
                f"Interrupted {phase} or changed host World state")
        report[phase + "_ticks"] = count
    saved = slot.candidate(DESTINATION, 360)
    require(saved and world_fields(saved[2]) == fields and
            saved[1] == (source / "restart/checkpoint.txt").read_bytes() and
            saved[2] == (source / "restart/checkpoint-state.bin").read_bytes(),
            "Durable checkpoint differs from observed recovery")
    replay(transfer, ledger, saved)
    writes = (".osc.entry.reserve", ".osc.entry", ".osl.pending", ".recovery.pending",
              ".json", ".recovery", ".osl")
    for suffix in writes:
        replay_interrupted_pair(transfer, ledger, boundary, suffix)
    return dict(report, fields=len(fields), checkpoint=saved[0], early=early, write_interruptions=len(writes))


def replay_interrupted_pair(transfer, ledger, boundary, suffix):
    """Inject failure at one operation, then restart from durable files only."""
    expected = [(kind, tick) for tick in (EXIT, EXIT+1) for kind in (b"STATE", b"WORLD")]
    require([(r.split()[0], int(r.split()[1])) for r in boundary] == expected,
            "Missing, duplicate or reordered boundary pair")
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        path = root / "story.json"
        game = Campaign(path, LEVELS, SOURCE, dedicated=True)
        old = path.read_bytes()

        def reopen(name):
            folder = root / name
            folder.mkdir()
            game = Campaign(path, LEVELS, SOURCE, dedicated=True)
            host.recovery_report(path, game)
            game.confirm_recovery()
            pair = cp.Checkpoints(folder, game.level, campaign_path=path,
                                  campaign_id=game.campaign_id)
            return game, pair, Progress.for_campaign(path, game.revision)

        def confirm(name):
            game, pair, slot = reopen(name)
            require(game.level == SOURCE and not pair.revisit.exists(),
                    "Unconfirmed pickup leaked into the source visit")
            route = host.Route(game)
            route.observe(b"STATE", EXIT, boundary[0])
            route.observe(b"WORLD", EXIT, boundary[1])
            pair.outgoing.write_bytes(transfer)
            pair.departure.write_bytes(ledger)
            folder = pair.capture.parent
            (folder/"transition.txt").write_text(f"{EXIT} {DESTINATION}\n")
            tick = host.next_map(folder, route)
            payload = pair.change_map(route.level, tick, fallback=slot)
            route.prepare_entry = Progress.prepare_transfer(payload, checkpoints=pair)
            route.observe(b"STATE", tick+1, boundary[2])
            require(not route.confirmed and path.read_bytes() == old, "Committed before WORLD")
            route.observe(b"WORLD", tick+1, boundary[3])
            require(route.confirmed, "Destination did not commit")
            pair.commit_departure()

        replace = os.replace
        def interrupt(src, dst):
            if Path(dst).parent == root and str(dst).endswith(suffix):
                raise PermissionError("fixture interruption")
            return replace(src, dst)
        try:
            with patch("os.replace", side_effect=interrupt):
                confirm("initial")
        except PermissionError as exc:
            if str(exc) != "fixture interruption":
                raise
        else:
            raise RuntimeError(f"Missed interruption target {suffix}")
        report = host.recovery_report(path)
        require(report["revision"] == (2 if suffix in (".osl",".recovery") else 1),
                "Inspection selected an unconfirmed map")
        if suffix not in (".osl",".recovery"):
            require(path.read_bytes() == old, "Failed write advanced the source profile")
            confirm("retry")
        game, pair, slot = reopen("restart")
        require(game.level == DESTINATION and game.revision == 2 and
                pair.request_resume(slot) is None and pair.entry.read_bytes() == transfer,
                "Interrupted visit lost its entry or advanced twice")
        # On an independent disposable copy, test missing newest profile,
        # missing ordinary entry, and the exact still-sealed transfer.
        committed = path.read_bytes()
        path.unlink()
        slot.entry.unlink()
        selected = host.recovery_report(path)
        require(selected["campaign"]=="committed mirror" and selected["entry"]=="reserve"
                and not path.exists() and not slot.entry.exists(), "Inspection wrote or guessed progress")
        game, pair, slot = reopen("restored")
        require(path.read_bytes()==committed and pair.request_resume(slot) is None
                and pair.entry.read_bytes()==transfer, "Recovery did not preserve the exact transfer")
        game.advance(SOURCE)
        _, pair, _ = reopen("revisit")
        require(pair.revisit.read_bytes() == ledger and not list(root.glob("*.osl.pending")),
                "Interrupted visit lost or duplicated the pickup")


def replay(transfer, ledger, saved):
    """Simulate shutdown after JSON replacement but before ledger promotion."""
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        profile = root / "party.json"
        game = Campaign(profile, LEVELS, SOURCE)
        def reopen():
            return cp.Checkpoints(root, game.level, campaign_path=profile,
                                  campaign_id=game.campaign_id)
        pair = reopen()
        pair.departure.write_bytes(ledger)
        pair.outgoing.write_bytes(transfer)
        entry = pair.change_map(DESTINATION, EXIT)
        game.advance(DESTINATION, prepare=Progress.prepare_transfer(entry, checkpoints=pair))
        require(pair.pending_ledger and pair.pending_ledger.exists(), "No pending ledger")
        game = Campaign(profile, LEVELS)
        fresh = reopen()
        slot = Progress.for_campaign(profile, game.revision)
        require(fresh.request_resume(slot) is None and fresh.entry.read_bytes() == transfer,
                "Lost transfer on immediate restart")
        fresh.capture.write_bytes(saved[1])
        fresh.state.write_bytes(saved[2])
        require(slot.save(root, game.level) == saved[0], "Failed to commit recorded checkpoint")
        fresh.state.write_bytes(saved[2][:-1])
        require(fresh.prepare(360, fallback=slot) and fresh.state.read_bytes() == saved[2]
                and fresh.restore.read_bytes() == saved[1], "Torn capture displaced valid save")
        # Damage only the disposable copies, never the source recording.
        slot.path.write_bytes(slot.path.read_bytes()[:-1])
        slot.entry.unlink()
        fresh = reopen()
        slot = Progress.for_campaign(profile, game.revision)
        require(fresh.request_resume(slot) is None and not fresh.restore.exists()
                and fresh.entry.read_bytes() == transfer,
                "Missing entry and lost position pair did not recover exact visit state")
        game.advance(SOURCE)
        pair = reopen()
        require(pair.revisit.read_bytes() == ledger, "Recovered ledger differs from departure")
        # Negative control in disposable scratch. A structurally valid but
        # empty checkpoint cannot replace the recorded retirement on return.
        slot = Progress.for_campaign(profile, game.revision)
        row = b"CP1 Water_10 20 1 2 3 4 5 6\n"
        state = cp.HEADER.pack(b"OSC1", SOURCE.encode(), 20, 0, 0, -1, 0)
        state += cp.checksum(state).to_bytes(4, "little")
        require(cp.validate(row, state, SOURCE, 20), "Invalid negative control")
        pair.capture.write_bytes(row)
        pair.state.write_bytes(state)
        require(slot.save(root, game.level) is None and not slot.path.exists(),
                "Empty checkpoint could replay a collected Lum")
        require(not pair.prepare(21, fallback=slot) and not pair.restore.exists()
                and pair.revisit.read_bytes() == ledger,
                "Wipe allowed an empty checkpoint to mask the ledger")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("--late-entry", action="store_true")
    args = cli.parse_args()
    print("PASS offline recovery", json.dumps(verify_recording(args.source, early=not args.late_entry)))
