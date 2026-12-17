"""Audit session_test.py native client logs, independent of server-side telemetry.

python -B qa/check_session.py session-EXAMPLE

VIEW records use canonical slot order for the positions, while APPLY logs local
HP first. Read one of each per game update and compare snapshots on server
ticks shared by the two clients. Draw events indicate traversal, not pixels.
"""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re


def check(ok, message):
    if not ok:
        raise ValueError(message)


def inspect(folder, index, info):
    def lines(name):
        return (folder / name).read_text().splitlines()

    check(info["exit"] == 0, f"Client {index} failed to exit cleanly")
    joins = [row.split()[2:4] for row in lines("menu.txt") if " OSO:Join " in row]
    check(joins and joins[-1][0] == "127.0.0.1" and 0 < int(joins[-1][1]) < 65536,
          f"Client {index} did not join the loopback host through the menu")
    gameplay = sum("mode=9 lvl=Morb_00 " in line for line in lines("game.log"))
    check(gameplay > 200, f"Client {index} lacks Morb_00 gameplay")
    log = lines("view.txt")
    views = [row.split() for row in log if row.startswith("VIEW ")]
    applications = [row.split() for row in lines("apply.txt")]
    check(len(views) == len(applications) > 150, f"Client {index} unpaired VIEW/APPLY")
    seat = int(info["slot"])
    check(seat in (1, 2), "Invalid seat")
    tracks, poses, conflicts, mapped, placed = {}, 0, set(), 0, 0
    masks = Counter()
    last = 0
    for step, (view, apply) in enumerate(zip(views, applications), 1):
        check(len(view) == 12 and len(apply) == 10 and apply[0] == "APPLY",
              f"Malformed event on client {index} step {step}")
        frame, slot, mask, local, remote = map(int, view[1:6])
        tick, owner, hp, other_hp, count, matches, moved, changed, removed = map(int, apply[1:])
        check(frame == step and slot == owner == seat and tick >= last and tick > 0,
              f"Order or owner mismatch on client {index} step {step}")
        check(0 <= moved <= matches <= count <= 192, f"Invalid mapping counts at tick {tick}")
        mapped += matches > 0
        placed += moved > 0
        last = tick
        masks[mask] += 1
        check(mask in (0, 4 << index), f"Unexpected input on client {index}")
        coords = tuple(map(float, view[6:]))
        check(all(map(math.isfinite, coords)), f"Invalid positions at tick {tick}")
        health = (hp, other_hp) if seat == 1 else (other_hp, hp)
        poses += local == remote == 1
        snapshot = (coords, health, count)
        if tick in tracks and tracks[tick] != snapshot:
            conflicts.add(tick)
        tracks[tick] = snapshot
    draws = Counter()
    for row in log:
        if row.startswith("DRAW "):
            _, frame, actor = row.split()
            check(1 <= int(frame) <= len(views) and actor in ("1", "2"), "Invalid draw")
            draws[actor] += 1
    check(poses > 150 and masks[4 << index] > 20 and set(draws) == {"1", "2"}
          and mapped > 0 and placed > 0, f"Insufficient activity from client {index}")
    return joins[-1], tracks, dict(seat=seat, gameplay=gameplay, poses=poses,
        distinct_ticks=len(tracks), masks=dict(masks), draws=dict(draws),
        mapped_frames=mapped, placed_frames=placed, repeat_conflicts=sorted(conflicts))


def labels(folder, names, client, track):
    slot = client["seat"]
    other = 3 - slot
    roster = f"ROSTER {slot} 3 [{names[1]}] [{names[2]}]"
    network = (folder / "net.txt").read_text().splitlines()
    check(roster in network, f"Missing named roster for seat {slot}")
    events = (folder / "labels.txt").read_text().splitlines()
    check(events, f"Missing remote label for seat {slot}")
    offset = (other - 1) * 3
    points = {p[offset:offset+3] for p, _, _ in track.values()}
    glyphs = len(names[other].replace(" ", ""))
    complete = 0
    worst = 0
    for event in events:
        kind, player, *fields = event.split()
        check(kind == "LABEL" and int(player) == other and len(fields) == 8,
              f"Wrong remote slot or label event on client {slot}")
        pos = tuple(map(float, fields[:3]))
        check(all(map(math.isfinite, map(float, fields))), "Nonfinite label projection")
        complete += int(fields[-1]) == glyphs
        # Labels log to three decimals, so position error should be <= sqrt(3)*.0005.
        worst = max(worst, min(math.dist(pos, p) for p in points))
    check(worst <= .001 and complete > 0, f"Label does not match remote actor on seat {slot}")
    client.update(remote_labels=len(events), expected_glyphs=glyphs,
                  complete_labels=complete, max_label_position_error=worst)


def audit(root):
    summary = json.loads((root / "summary.json").read_text())
    check(summary["host_exit"] == 0 and len(summary["clients"]) == 2, "Invalid session")
    check(re.fullmatch(r"[a-fA-F0-9]{64}", summary["exe"]), "Invalid build digest")
    (ip_a, a, one), (ip_b, b, two) = [
        inspect(root / str(i), i, info) for i, info in enumerate(summary["clients"])]
    check(ip_a == ip_b and one["seat"] != two["seat"], "Clients not in distinct seats on same host")
    names = {client["seat"]: (root / str(i) / "profile.txt").read_text().splitlines()[0]
             for i, client in enumerate((one, two))}
    check(set(names.values()) == {"Gianni", "Coop Friend"}, "Unexpected test profiles")
    # Optional on older sessions that predate label telemetry. New sessions require both.
    has_labels = any((root / str(i) / "labels.txt").exists() for i in (0, 1))
    if has_labels:
        labels(root / "0", names, one, a)
        labels(root / "1", names, two, b)
    ticks = sorted(a.keys() & b.keys())
    check(len(ticks) >= 30, "Insufficient shared ticks")
    mismatch = [t for t in ticks if a[t] != b[t]]
    poses = [a[t][0] for t in ticks]
    spans = [max(math.dist(p[k:k+3], poses[0][k:k+3]) for p in poses) for k in (0, 3)]
    result = dict(exe=summary["exe"], clients=[one, two], names_by_slot=names, shared_ticks=len(ticks),
                  matched_ticks=len(ticks)-len(mismatch), first_tick=ticks[0], last_tick=ticks[-1],
                  max_position_delta=max(math.dist(a[t][0], b[t][0]) for t in ticks),
                  mismatched_ticks=mismatch, max_displacement=spans)
    result["pass"] = has_labels and not (mismatch or one["repeat_conflicts"] or two["repeat_conflicts"]) and min(spans) > .1
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("session", type=Path)
    result = audit(cli.parse_args().session)
    print(json.dumps(result, indent=2))
    if not result["pass"]:
        raise SystemExit("FAIL labels, paired snapshot consistency or actor movement")
