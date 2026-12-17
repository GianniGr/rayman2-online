"""Native Windows regression probes. Run python -B qa/sync_live.py [all|target|checkpoint|revisit|ledger].
Uses private game copies, a hidden desktop and scripted input. Does not test remote clients.
"""
import argparse
from collections import Counter
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import live
from enemy_sync import target_choice

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
LEVEL = "Water_10"
check = live.require


def launch(folder, checkout, name, frames, script=None, *, level=LEVEL, **options):
    log = folder / (name + ".frames")
    if script is None:
        script = folder / "empty.txt"
        script.touch()
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env.update(OSO_DIR=str(folder), OSO_CAMPAIGN="1", OSO_EXPECT_MAP=level,
               OSO_LIFE_LOG=str(folder / "life.log"), OSO_PICKUP_LOG=str(folder / "pickup.log"),
               OSO_MAP_LOG="1", **{k: str(v) for k, v in options.items()})
    cmd = [sys.executable, "-B", str(ROOT / "runtime.py"), str(checkout),
           str(checkout / "build/Release/Rayman2.exe"), str(log), "--dx6", "--level", level,
           "--input", str(script), "--frames", str(frames), "--timeout", "60"]
    subprocess.run(cmd, check=True, env=env, stdin=subprocess.DEVNULL)
    count = sum(f" mode=9 lvl={level.lower()} " in line.lower() for line in log.read_text().splitlines())
    check(count >= 60, f"{name} did not run native gameplay")


def stream(folder):
    raw = (folder / "world.txt").read_bytes()
    check(raw.endswith(b"\n"), "Incomplete engine output")
    credits, life = {}, {}
    for line in raw.splitlines(keepends=True):
        if line.startswith(b"CREDIT "):
            tick, lums, cages, yellow = map(int, line.split()[1:])
            check(tick == len(credits) + 1 and min(lums, cages) >= 0 and yellow >= -1,
                  f"Invalid CREDIT at {tick}")
            credits[tick] = lums, cages, yellow
            continue
        if line.startswith(b"LIFE "):
            tick, mask, _ = map(int, line.split()[1:])
            life[tick] = mask
    states, worlds = live.parse(raw)
    check(states.keys() == life.keys(), "Missing life records")
    check(not credits or credits.keys() == states.keys(), "Credit ticks differ from state")
    return states, worlds, life, credits


def targets(folder, checkout, route=False):
    path = folder / "target.log"
    if route:
        launch(folder, checkout, "route", 1800, checkout / "tools/regress/play.txt", OSO_TARGET_LOG=path)
    else:
        launch(folder, checkout, "target", 550, OSO_TARGET_LOG=path, OSO_TEST_DEATH=2)
    states, worlds, life, _ = stream(folder)
    death = next((t for t, mask in life.items() if mask == 2), None)
    if not route:
        check(death and worlds[death][1] == 0 and worlds[death][0] > 0, "Missing P2 death")
    families, reads, pirates = Counter(), Counter(), Counter()
    seen, swapped, total = set(), set(), 0
    for line in path.read_text().splitlines():
        level, frame, ident, family, slot, distances, count = target_choice(line)
        check(level.lower() == LEVEL.lower() and all(d < 0 for d in distances[2:]), line)
        a, b = distances[:2]
        total += 1
        if not count:
            continue
        key = family, ident
        families[family] += count
        reads[slot] += count
        if family.lower() == "pirate_sbire":
            pirates[ident] += count
        if a >= 0 and b >= 0 and slot == 2 and frame < 120:
            seen.add(key)
        if frame > 120 and a >= 0 and b < 0 and slot == 1 and key in seen:
            swapped.add(key)
    report = dict(choices=total, pirate_reads=dict(pirates), native_reads=dict(reads), families=dict(families),
                  p2_to_p1=sorted(swapped), p2_death=death, ticks=len(states))
    print(report, flush=True)
    if route:
        check(total > 0, "No logged choices during route")
    else:
        check(swapped, "No single enemy read P2 before its death and P1 after")
    return report


def checkpoint(folder, checkout):
    from checkpoint_live import award_marker, verify_restore, world_fields
    from net.checkpoints import Checkpoints, HEADER, ENTRY
    manager = Checkpoints(folder, LEVEL)
    launch(folder, checkout, "initial", 1450, checkout / "tools/regress/play.txt",
           OSO_TEST_CHECKPOINT=920, OSO_TEST_DEATH=2, OSO_TEST_WIPE=1,
           OSO_TEST_WIPE_AT=1200, OSO_RESTART=1)
    manager.finish()
    marker = folder / "wipe.txt"
    boundary = int(marker.read_text())
    states, worlds, life, credit = stream(folder)
    check(boundary == len(states) and life[boundary] == 3 and worlds[boundary][:2] == (0, 0),
          "Wipe did not stop the native engine with both dead")
    check(any(v == 2 for v in life.values()), "No first death before wipe")
    pickup = [line.split() for line in (folder / "pickup.log").read_text().splitlines()]
    check(any(r[0] == "TAKEN_OR_DEAD" and r[3:5] == ["44", "Lums"] and int(r[2]) < 920
              for r in pickup), "No native Lum 44 pickup before checkpoint")
    check(manager.prepare(boundary), "Supervisor rejected checkpoint")
    saved_binary = manager.state.read_bytes()
    marker43 = award_marker(saved_binary)
    check(saved_binary[:4] in (b"OSC7", b"OSC8") and marker43 == bytes((3, 43, 50, 49)),
          "Water_10 World field 43 did not capture 49 of 50 remaining")
    registered = world_fields(saved_binary)
    original_words = [int.from_bytes(registered[f"42[{i}]"][-1], "little") for i in range(45)]
    check(original_words[5] == 32, "World[42] missing ownership bit for Lum 44")
    item_count = HEADER.unpack_from(saved_binary)[-1]
    saved_ids = sorted(uid for uid, _, _ in ENTRY.iter_unpack(
        saved_binary[HEADER.size:HEADER.size + item_count * ENTRY.size]))
    marker.unlink(missing_ok=True)
    survey = folder / "restore-survey.log"
    launch(folder, checkout, "restart", 480, OSO_TICK_BASE=boundary, OSO_RESTART=1,
           OSO_SAVE_SURVEY=survey)
    result = (folder / "restore-result.txt").read_text().strip()
    check(result.startswith("OK"), "Restore did not report OK: " + result)
    check(manager.finish(), "Supervisor rejected restore acknowledgement")
    observed = survey.read_text().splitlines()
    check(observed[0] == "SURVEY Water_10 RESTORED" and
          observed[1:46] == [f"CELL {i} {word}" for i, word in enumerate(original_words)],
          "Native World ownership differs from the saved checkpoint")
    states, worlds, life, credit = stream(folder)
    events = [line.split() for line in (folder / "checkpoint.log").read_text().splitlines()]
    captures = [e for e in events if e[0] == "CAPTURE"]
    restores = [e for e in events if e[0] == "RESTORE"]
    check(captures and restores, "Missing checkpoint capture/restore")
    captured_pose = next(e for e in reversed(captures) if e[-1] == "TEST")
    restored_pose = restores[-1]
    check(captured_pose[1:10] == restored_pose[1:10], "Checkpoint mismatch")
    _, tag, level, tick, *coords = captured_pose[:10]
    check(tag == "CP1" and level.lower() == LEVEL.lower() and 920 <= int(tick) < 1020,
          "Unexpected capture " + str(captures[-1]))
    saved_tick = int(tick)
    coords = tuple(map(float, coords))
    check(len(coords) == 6 and all(map(math.isfinite, coords)), "Bad checkpoint coordinates")
    log = [line.split() for line in (folder / "checkpoint-state.log").read_text().splitlines()]
    captured = [e for e in log if e[0] == "CAPTURE" and e[2] == str(saved_tick)][-1]
    applied = [e for e in log if e[0] == "RESTORE"][-1]
    check(captured[1:] == applied[1:] and int(captured[3]) >= 1, "Pickup ledger did not round-trip")
    check(any(e[0] == "ITEM" and e[-1] == "44" for e in log), "Restored Lum ID missing")
    lines = [" ".join(entry) for entry in log]
    verify_restore([" ".join(entry) for entry in events], lines,
                   " ".join(captured_pose[1:-1]), " ".join(captured[1:]), lines)
    restored_ids = sorted(int(entry[-1]) for entry in log
                          if entry[:3] == ["ITEM", level, str(saved_tick)])
    check(saved_ids == restored_ids and 44 in saved_ids, "Restored IDs differ from host sidecar")
    valid = [t for t, (a, b) in states.items() if t > boundary and b is not None
             and life[t] == 0 and min(worlds[t][:2]) > 0]
    check(len(valid) > 30, "Pair did not return after wipe")
    distance, tick = min((math.dist(states[t][0] + states[t][1], coords), t) for t in valid)
    check(distance < .1, f"No actual placement near saved coordinates, best delta {distance}")
    check(credit and credit[saved_tick][0] > 0 and credit[saved_tick] == credit[valid[-1]], "Credit lost on recovery")
    check(math.dist(states[saved_tick][0] + states[saved_tick][1], coords) < .1, "Saved pose mismatch")
    retained = [t for t in valid if t >= tick and 44 in worlds[t][3]]
    check(retained and all(worlds[t][3][44][2] & 1 for t in retained), "Lum 44 not kept deactivated")
    return dict(boundary=boundary, capture=captured_pose, restore=restored_pose,
                lum_deactivated_ticks=len(retained), exact_collectible_ids=saved_ids,
                saved_ledger=captured, restored_ledger=applied, pose_error=distance,
                yellow_remaining=marker43[-1], matched_world_cells=len(original_words),
                nearest_tick=tick, live_ticks=len(valid), credit=credit[valid[-1]])


def revisit(folder, checkout, *, ledger_only=False):
    """Take a real yellow Lum, leave, then reopen the campaign in fresh scratch."""
    from net.campaign import Campaign
    from net.checkpoints import Checkpoints, ledger_items
    from net.progress import Progress
    maps = (LEVEL, "Morb_00")
    path = folder / "campaign.json"
    campaign = Campaign(path, maps, LEVEL)
    manager = Checkpoints(folder, LEVEL, campaign_path=path, campaign_id=campaign.campaign_id)
    launch(folder, checkout, "out", 1300, checkout / "tools/regress/play.txt",
           OSO_RESTART=1, OSO_TEST_LEVEL_NEXT=maps[1], OSO_TEST_LEVEL_AT=970)
    states, worlds, _, credit = stream(folder)
    marker = folder / "transition.txt"
    boundary, destination = marker.read_text().split()
    tick = int(boundary)
    check(destination == maps[1] and tick == len(states) == 970, "Missing Water_10 departure")
    check(credit[tick] == (1, 0, 1) and worlds[tick][3][44][2] & 1,
          "Script did not take Water_10 yellow Lum 44")
    raw = manager.departure.read_bytes()
    items = ledger_items(raw, LEVEL, tick)
    check(items and {uid for uid, _, _ in items} == {44}, "Expected only Lum 44")
    manager.change_map(destination, tick)
    marker.unlink()
    (folder / "transition-entry.txt").unlink(missing_ok=True)
    launch(folder, checkout, "back", 320, level=destination, OSO_TICK_BASE=tick,
           OSO_RESTART=1, OSO_TEST_LEVEL_NEXT=LEVEL)
    states, worlds, _, _ = stream(folder)
    boundary, target = marker.read_text().split()
    back = int(boundary)
    check(target == LEVEL and back == len(states) == tick + 120,
          "Missing paired Morb_00 visit and return")
    campaign.advance(destination)
    manager.commit_departure()
    manager.change_map(target, back)
    check(manager.revisit.read_bytes() == raw, "In-session revisit lost the departure")
    # A new host must find the same committed ledger without a checkpoint
    # pose or the preceding host's scratch files.
    fresh = folder / "fresh"
    fresh.mkdir()
    resumed = Campaign(path, maps, LEVEL)
    visitor = Checkpoints(fresh, target, campaign_path=path, campaign_id=resumed.campaign_id)
    check(visitor.revisit.read_bytes() == raw and not visitor.restore.exists(),
          "Fresh host failed to stage only the correct ledger")
    if not ledger_only:
        check(manager.entry.exists(), "Return to Water_10 did not stage a player entry")
        visitor.entry.write_bytes(manager.entry.read_bytes())
    if ledger_only:
        check(not visitor.entry.exists(), "Ledger recovery must start without a player entry")
    launch(fresh, checkout, "revisit", 360, OSO_RESTART=1, OSO_TEST_CHECKPOINT=80,
           OSO_SAVE_SURVEY=fresh / "survey.log")
    states, worlds, _, current = stream(fresh)
    events = (fresh / "checkpoint.log").read_text().splitlines()
    check(events.count("REVISIT Water_10 COLLECTIBLES") == 1 and
          events.count("ENTRY Water_10 PLAYER") == int(not ledger_only) and
          not any(line.startswith(("RESTORE ", "REJECT ")) for line in events),
          f"Native revisit failed: {events}")
    retained = [t for t in states if t >= 30 and 44 in worlds[t][3]]
    check(len(retained) >= 60 and all(worlds[t][3][44][2] & 1 and
          current[t] == credit[tick] for t in retained), "Revisit lost Lum 44 or its credit")
    from checkpoint_live import award_marker, world_fields
    from net.checkpoints import validate
    from save_survey import summarize
    original = summarize(fresh / "survey.log", target)[0]["world_42"]
    row, state = visitor.capture.read_bytes(), visitor.state.read_bytes()
    marker43 = award_marker(state)
    check(validate(row, state, target, 360) and state[:4] in (b"OSC7", b"OSC8") and
          marker43 == bytes((3, 43, 50, 49)), "Revisit debited an incorrect Lum total")
    values = world_fields(state)
    actual = [int.from_bytes(values[f"42[{i}]"][-1], "little") for i in range(45)]
    check(actual[5] == 32, "Revisit lost the confirmed global ownership bit for Lum 44")
    if ledger_only:
        check(original[5] == 0 and actual == original[:5] + [32] + original[6:],
              "Ledger-only recovery altered unrelated registered World values")
    resumed.advance(target)
    check(resumed.revision == 3, "Missing return commit")
    visitor.commit_departure()
    Progress.for_campaign(path, resumed.revision).save(fresh, target)
    return dict(level=target, departure=tick, return_boundary=back, exact_collectible_ids=[44],
                ledger_only=ledger_only, world_word_5=actual[5], yellow_remaining=marker43[-1],
                retained_ticks=len(retained), credit=current[retained[-1]])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", nargs="?", choices=("target", "route", "checkpoint", "revisit", "ledger", "all"), default="all")
    parser.add_argument("--checkout", type=Path, default=ROOT / "patched")
    args = parser.parse_args()
    checkout = args.checkout.resolve(strict=True)
    root = Path(tempfile.mkdtemp(prefix="oso-sync-"))
    print(root, flush=True)
    exe = checkout / "build/Release/Rayman2.exe"
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    report = {"exe_sha256": digest, "level": LEVEL, "failures": {}}
    for name, run in (("target", targets), ("checkpoint", checkpoint), ("revisit", revisit)):
        if name == "target" and args.probe == "route":
            name, run = "route", lambda d, checkout: targets(d, checkout, route=True)
        if name == "revisit" and args.probe == "ledger":
            name, run = "ledger", lambda d, checkout: revisit(d, checkout, ledger_only=True)
        if args.probe in (name, "all"):
            d = root / name
            d.mkdir()
            try:
                report[name] = run(d, checkout)
                check(hashlib.sha256(exe.read_bytes()).hexdigest() == digest, "Build changed during test")
            except Exception as error:
                report["failures"][name] = repr(error)
            (root / "results.json").write_text(json.dumps(report, indent=2))
    print(json.dumps(report, indent=2))
    if report["failures"]:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
