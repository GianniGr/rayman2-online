"""Recheck two separate completed recordings without invoking the engine.

python -B -m qa.progression_report buildlogs/evidence/private-NAME buildlogs/evidence/pickup-transfer-NAME

The story recording needs two graphical clients on both visits. The pickup
recording needs the normal pre-actor replay and two diagnostic FLAGS peers.
The host provides the remaining 45 World fields in the pickup recording.
"""
import argparse
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import re

from qa.pickup_recovery import verify_recording
from qa.private_live import verify_guests
from qa.story_receipt import guest_hp, receipt


def story_summary(root):
    result = receipt(root)
    host = (root / "fresh/host.txt").read_text()
    ticks = re.findall(r"^CAMPAIGN 2 Jail_20 (\d+)$", host, re.M)
    if len(ticks) != 1 or int(ticks[0]) <= 1:
        raise ValueError("Expected one fresh Jail_20 handoff after Jail_10")
    first = int(ticks[0])
    for mode in ("fresh", "resume"):
        verify_guests(root / mode, mode == "resume")
    common = guest_hp(root / "fresh", first, allow_earlier=True)
    return dict(recording=root.name, build=result["build"], graphical_guests=2,
                route=["Jail_10", "Jail_20"], visit=2, transfer_tick=first,
                fresh_destination_shared_hp_ticks=len(common),
                resume_shared_hp_ticks=result["shared_hp_ticks"],
                resume_mode="primary_checkpoint" if result["checkpoint"] else "map_entry",
                acknowledged_checkpoint_tick=result["checkpoint"],
                exact_spawn_positions_verified=False)


def pickup_summary(root):
    result = verify_recording(root)
    for phase in ("route", "restart"):
        events = (root / phase / "checkpoint.log").read_text().splitlines()
        if events.count("ENTRY Morb_00 PLAYER") != 1 or any(
                line.startswith(("REJECT ", "RESTORE ")) for line in events):
            raise ValueError(f"Expected clean player entry during {phase}")
    row = (root / "restart/checkpoint.txt").read_text().strip()
    if events.count("CAPTURE " + row + " TEST") != 1:
        raise ValueError("Missing test checkpoint captured after restart")
    return dict(recording=root.name, route=["Water_10", "Morb_00"], forced_exit=True,
                lum_id=44, pickup_tick=result["pickup_tick"],
                destination_ticks=result["route_ticks"], restart_ticks=result["restart_ticks"],
                host_world_fields=result["fields"], diagnostic_peers=2, flags_per_peer=7,
                peer_array_fields_verified=0, resume_mode="map_entry",
                test_checkpoint_captured_after_restart=result["checkpoint"],
                native_position_restore_verified=False,
                offline_interrupted_writes_recovered=result["write_interruptions"])


def report(story, pickup):
    # Keep console output machine-readable and exclude raw guest menu paths.
    with redirect_stdout(StringIO()):
        return dict(story=story_summary(story), pickup=pickup_summary(pickup),
                    scope="Separate recordings. No cross-recording binary identity asserted.")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("story", type=Path)
    cli.add_argument("pickup", type=Path)
    args = cli.parse_args()
    try:
        print(json.dumps(report(args.story, args.pickup), indent=2))
    except (OSError, ValueError, RuntimeError) as error:
        cli.error(str(error))
