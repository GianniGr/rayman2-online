"""Check OSO_TIMER_TRACE on a two-client session with test death injection.

python -B qa/check_timer.py session-EXAMPLE [--dead 2] [--wipe]

There is one record per displayed HUD update, no record when the countdown is
hidden, and no server tick in TIMER. Compare ordered display transitions, not
numbers of frames. This does not verify physical respawn or pixel output.
"""
import argparse
from collections import Counter
import json
import math
from pathlib import Path


def check(ok, message):
    if not ok:
        raise ValueError(message)


def timer_rows(lines, seat, dead, wipe):
    chronology = []
    anchors = set()
    counts = Counter()
    for number, line in enumerate(lines, 1):
        where = f"seat {seat} timer record {number}"
        kind, local, mask, secs, x, y, glyphs, text = line.split(maxsplit=7)
        check(kind == "TIMER" and int(local) == seat, f"{where} wrong owner")
        mask, secs = int(mask), int(secs)
        check(mask == dead or (wipe and mask == 3), f"{where} unexpected death mask")
        check(0 <= secs <= 10 and (mask != 3 or secs == 0), f"{where} invalid time")
        if mask == 3:
            expected = "TEAM WIPE"
        elif secs:
            expected = f"P{dead} RESPAWN {secs}"
        else:
            expected = f"P{dead} SPECTATING"
        check(text == expected, f"{where} expected {expected!r}, got {text!r}")
        check(int(glyphs) == len(expected.replace(" ", "")), f"{where} incomplete glyphs")
        anchor = (float(x), float(y))
        check(all(math.isfinite(v) and v > 0 for v in anchor), f"{where} invalid HUD coordinates")
        anchors.add(anchor)
        event = (mask, secs)
        if not chronology or chronology[-1] != event:
            chronology.append(event)
        counts[text] += 1
    check(len(anchors) == 1, f"Seat {seat} missing or moving HUD trace")
    # Death at tick 120. Optional wipe 180 simulation ticks (3 seconds) later.
    # At zero the server may wait for a safe spawn, indicated by SPECTATING.
    expected = [(dead, n) for n in range(10, 7 if wipe else 0, -1)]
    if wipe:
        allowed = [expected + [(3, 0)]]
    else:
        allowed = [expected, expected + [(dead, 0)]]
    check(chronology in allowed, f"Seat {seat} incomplete or out-of-order timer {chronology}")
    return dict(seat=seat, records=sum(counts.values()), position=next(iter(anchors)),
                transitions=chronology, display_counts=counts)


def applied(path, seat):
    rows = {}
    changes = path.read_text().splitlines()
    views = [s for s in path.with_name("view.txt").read_text().splitlines() if s.startswith("VIEW ")]
    check(len(changes) == len(views), f"View/health pairing missing for seat {seat}")
    for line, view in zip(changes, views):
        kind, tick, owner, local, remote, *_ = line.split()
        check(kind == "APPLY" and int(owner) == seat, f"Bad health record for seat {seat}")
        hp = (int(local), int(remote))
        if seat == 2:
            hp = hp[::-1]
        tick = int(tick)
        fields = view.split()
        pos = tuple(map(float, fields[6:]))
        check(int(fields[2]) == seat and len(pos) == 6 and all(map(math.isfinite, pos)),
              f"Invalid view for seat {seat} at tick {tick}")
        record = hp, pos
        check(rows.get(tick, record) == record, f"Conflicting snapshot at tick {tick}")
        rows[tick] = record
    return rows


def audit(root, dead=2, wipe=False):
    summary = json.loads((root / "summary.json").read_text())
    check(summary["host_exit"] == 0 and len(summary["clients"]) == 2, "Expected successful session")
    clients, tracks = [], []
    for i, info in enumerate(summary["clients"]):
        check(info["exit"] == 0, f"Client {i} did not exit cleanly")
        lines = (root / str(i) / "timer.txt").read_text().splitlines()
        seat = int(info["slot"])
        clients.append(timer_rows(lines, seat, dead, wipe))
        tracks.append(applied(root / str(i) / "apply.txt", seat))
    check({c["seat"] for c in clients} == {1, 2}, "Missing seat")
    common = sorted(tracks[0].keys() & tracks[1].keys())
    events = []
    for tick in common:
        check(tracks[0][tick] == tracks[1][tick], f"Client HP or position differs at server tick {tick}")
        hp, pos = tracks[0][tick]
        if not events or events[-1][1:] != hp:
            events.append((tick, *hp))
    check(any(row[dead] == 0 and row[3-dead] > 0 for row in events), "No matching single death")
    if wipe:
        check(any(row[1:] == (0, 0) for row in events), "No matching double death")
    boundary = next(row[0] for row in events if (row[1:] == (0, 0) if wipe else row[dead] == 0))
    restored = [tick for tick in common if tick > boundary and min(tracks[0][tick][0]) > 0]
    def separation(tick):
        pos = tracks[0][tick][1]
        return math.dist(pos[:3], pos[3:])
    distances = []
    for tick, *_ in events:
        prior = common.index(tick) - 1
        if prior >= 0:
            previous = common[prior]
            distances.append(dict(previous_tick=previous, previous_distance=separation(previous),
                                  tick=tick, distance=separation(tick)))
    return dict(exe=summary["exe"], dead=dead, wipe=wipe, clients=clients,
                matching_position_ticks=len(common), distances_at_health_changes=distances,
                positive_health_after_death=len(restored), last_common_tick=common[-1],
                first_recovered_tick=restored[0] if restored else None,
                matching_health_ticks=len(common), health_events=events,
                identical_transitions=clients[0]["transitions"] == clients[1]["transitions"],
                complete_countdown=not wipe, team_wipe_displayed=wipe)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("session", type=Path)
    cli.add_argument("--dead", type=int, choices=[1, 2], default=2)
    cli.add_argument("--wipe", action="store_true")
    cli.add_argument("--require-recovery", action="store_true",
                     help="Also require both heroes alive on at least 10 shared post-death ticks")
    args = cli.parse_args()
    result = audit(args.session, args.dead, args.wipe)
    print(json.dumps(result, indent=2))
    if args.require_recovery and result["positive_health_after_death"] < 10:
        raise SystemExit("FAIL both heroes did not return to positive health for 10 shared ticks")
