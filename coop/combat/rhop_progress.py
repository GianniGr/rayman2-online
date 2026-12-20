"""Audit one isolated Rhop_10 visit. This reader cannot issue an event or save."""
import argparse
import json
from pathlib import Path

from campaign.compile_events import parse_trace, require
from qa.boss_evidence import audit


def progress(visit, setup, pools, calls):
    require(visit["level"] == "Rhop_10" and setup["actor"] == 20, "Wrong native encounter")
    events = {}
    for row in calls:
        level, tick, actor, rule, operation, result = row.split()
        require(level == "Rhop_10", "Mixed visit calls")
        if result == "-1":
            events.setdefault((int(tick), int(actor)), []).append(operation)
    edges = [(frame, key[1:]) for _, frame, key in visit["rows"]]
    transitions = [(t, key[-2:]) for t, key in edges if key[:4] == (20, 16, 19, 0)]
    result = dict(activation=setup["activation"], latest=transitions[-1] if transitions else None,
                  arena=None, terminal=None, controller=None, flash=None, departure=None,
                  release=None, boundary=visit["boundary"])
    # A reset to 18/24 or its projected equivalent isn't a damaging hit.
    # Require the actual AI handoff, setters and full post-reset pool.
    reset = [t for t, edge in transitions if edge == (24, 6) and t > setup["activation"]]
    if len(reset) != 1:
        return result
    change = reset[0]
    for t in range(change, change + 3):
        ops = events.get((t, 20), [])
        if ("eProc_SetHitPoints" in ops and "eProc_SetHitPointsMax" in ops and
                ops.index("eProc_SetHitPoints") < ops.index("eProc_SetHitPointsMax") and
                pools.get(t) in ((18, 24), (27, 36), (36, 48), (45, 60))):
            result["arena"] = t
            break
    if not result["arena"]:
        return result
    endings = [(t, edge[0]) for t, edge in transitions if edge in ((9, 12), (15, 12))]
    if len(endings) != 1:
        return result
    tick, phase = endings[0]
    before, maximum = pools.get(tick - 1, (0, 0))
    ops = events.get((tick, 20), [])
    if not (result["arena"] < tick <= setup["paired"] and maximum in (24, 36, 48, 60)
            and 0 < before <= (2 if phase == 9 else 1) and pools.get(tick) == (0, maximum)
            and ops.count("eFunc_SubAndGetHitPoints") == 1
            and any(result["arena"] <= t < tick and edge == (6, 8) for t, edge in transitions)
            and not any(t > tick for t, _ in transitions)):
        return result
    result["terminal"] = dict(frame=tick, branch=phase, hp=before, maximum=maximum)
    # parse_trace has already checked token, group and phase count.
    # Record the observed release separately, even without a departure.
    for release in visit["releases"]:
        group, token = release["group"], release["token"]
        if (group != 9001 and tick <= release["frame"] <= setup["paired"] and
                any(setup["activation"] <= t <= change and key[1:4] == (20, 16, 19) and
                    visit["applied"].get(line) == ("BOSS", group, token)
                    for line, t, key in visit["rows"]) and
                any(tick <= t <= release["frame"] and
                    visit["applied"].get(line) == ("END_BOSS", group, token)
                    for line, t, _ in visit["rows"])):
            result["release"] = release
    activation = [t for (t, actor), ops in events.items() if actor == 20 and t >= tick and
                  "eProc_ActivateObject" in ops]
    if not activation or len(activation) > 3 or activation != list(
            range(activation[0], activation[0]+len(activation))) or any(
            events[t, 20].count("eProc_ActivateObject") != 1 for t in activation):
        return result
    controller = [t for t, key in edges if key[:4] == (55, 15, 39, 0) and key[4] == 1
                  and t >= activation[0]]
    if len(controller) != 1:
        return result
    if len(activation) > 1 and (controller != activation[:1] or
            [t for t, key in edges if key == (55, 15, 39, 0, 6, 4)] != activation[1:2]):
        return result
    result["controller"] = controller[0]
    flash = [t for t, key in edges if key == (61, 35, 44, 0, 1, 2) and t >= controller[0]]
    if len(flash) != 1:
        return result
    result["flash"] = flash[0]
    end = visit["boundary"] or {}
    if (end.get("event") == "EXIT" and end.get("target", "").lower() == "end_10" and
            end["tick"] == setup["paired"] > flash[0] and setup["final_map_requests"] == [61] and
            events.get((end["tick"], 61), []).count("eProc_ChangeMap") == 1):
        result["departure"] = end["tick"]
    return result


def inspect(folder):
    trace, = folder.glob("*.trace")
    visit, = parse_trace(trace.read_bytes())
    calls = trace.with_suffix(".trace.ai").read_text().splitlines()
    logs = list(folder.glob("*.world.log"))
    first = 1
    if not logs:
        log, = folder.glob("*/world.txt")
        first, = [int(t) for t, name in (line.split() for line in
                  log.with_name("maps.txt").read_text().splitlines()) if name == "Rhop_10"]
    else:
        log, = logs
    pools = {}

    def frames(stream):
        for line in stream:
            if line.startswith(b"WORLD "):
                _, stamp, _, _, _, _, *rows = line.split()
                for row in rows:
                    if row.startswith(b"20,Rhop,SUN_Rhop_MK1,"):
                        flags, hp, maximum = map(int, row.split(b",")[3:6])
                        if flags & 4 and not flags & 1:
                            pools[int(stamp)-first+1] = (hp, maximum)
            yield line

    with log.open("rb") as stream:
        setup = audit(visit, calls, frames(stream), first, include_encounters=True)
    return progress(visit, setup, pools, calls)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", nargs="+", type=Path)
    parser.add_argument("--require-departure", action="store_true")
    args = parser.parse_args()
    missing = False
    for folder in args.captures:
        report = inspect(folder)
        print(json.dumps(dict(capture=folder.name, **report)))
        missing |= args.require_departure and report["departure"] is None
    raise SystemExit(int(missing))
