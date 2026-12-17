"""Recheck raw puzzle captures offline. No game launches or saved result imports."""
import argparse
import json
from pathlib import Path
import sys

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from qa import switch_guests, switch_reload
from qa.puzzle_capture import evidence
from qa.switch_live import observe, rows, verify_hit
from world.door_passage import verify_passage
from world.profiles import require


def one(values, label):
    found = list(values)
    require(len(found) == 1, f"Expected one {label}, got {len(found)}")
    return found[0]


def projectile(logs, result):
    """Match the native P2 projectile lifetime ending on the accepted switch write."""
    hit = verify_hit(result)
    local = result["activations"][0]["tick"]
    door = one(result["door_edges"], "door 19 opening")
    write = max(r["tick"] for r in result["switch_impacts"] if r["event"] == "SWRITE"
                and r["owner"] == 2 and r["verified"] == 1 and 0 <= local-r["tick"] <= 4)
    shots = [r for r in rows(logs/"shot.log") if r[:2] == ["SHOT", "Morb_20"]]
    release = one((r for r in shots if r[3] == "RELEASE" and int(r[2]) == write
                   and r[7] == "2" and r[9] == "1"), "P2 release on collider write")
    lifetime = [r for r in shots if r[4:6] == release[4:6]]
    require(len(lifetime) == 2 and lifetime[-1] == release and lifetime[0][3] == "ALLOC"
            and lifetime[0][7:10] == release[7:10]
            and lifetime[0][10:] == ["projectiles","Alw_Projectile_"], "Broken P2 projectile lifetime")
    launch, lease = int(lifetime[0][2]), int(release[8])
    require(lease > 0 and launch in result["p2_alloc"] and launch < write, "Unbound P2 projectile")
    fire = max(t for t in result["p2_space"] if t <= launch)
    jump = max(t for t in result["p2_jump"] if t < fire)
    require(launch-fire <= 12 and fire-jump <= 24, "Action outside the recorded P2 jump")
    return dict(jump=jump, fire=fire, launch=launch, slot=int(release[4]), generation=int(release[5]),
                write=write, activation=local, hit_wire=hit, door=door, lease=lease)


def trigger(logs):
    """Require one native visit, one clock and one uninterrupted P2 jump through opening."""
    trace = one(logs.glob("*.trace"), "native visit")
    require([r for r in rows(trace) if r[0] == "VISIT"] == [["VISIT", "1", "Morb_20"]],
            "Expected one Morb_20 visit")
    for suffix in (".interaction.log", ".movement.log", ".trace.ai"):
        require(one(logs.glob("*"+suffix), suffix) == trace.with_suffix(suffix), "Mixed native trace stems")
    world = one(logs.glob("*.world.log"), "host world")
    result = observe(logs, world, feedback=True)
    event = projectile(logs, result)
    clock = [(int(r[1]), int(r[2]), r[3]) for r in rows(trace.with_suffix(".interaction.log"))
             if r[0] == "LEVEL"]
    require(clock == [(t, t, "Morb_20") for t in range(1, len(clock)+1)]
            and len(clock) >= event["door"] and event["activation"] == event["hit_wire"],
            "Expected one fresh, continuous host timeline")
    interval = range(event["jump"], event["door"]+1)
    moves = [r for r in rows(trace.with_suffix(".movement.log")) if r[0] == "MOVE1"
             and r[2] == "2" and r[4] == "Morb_20" and int(r[1]) in interval]
    require([int(r[1]) for r in moves] == list(interval), "Missing or duplicate native P2 control")
    frames = {}
    for r in rows(world):
        t = int(r[1])
        if t in interval and r[0] in ("OWNERS", "LIFE", "KEYS", "SCENE", "STATE"):
            frame = frames.setdefault(t, {})
            require(r[0] not in frame, "Duplicate P2 frame data")
            frame[r[0]] = r[2:]
    for t, move in zip(interval, moves):
        frame = frames.get(t, {})
        require(len(frame) == 5 and frame["STATE"][3] == "1" and frame["SCENE"] == ["0"]
                and not int(frame["LIFE"][0]) & 2 and int(frame["OWNERS"][1]) == int(move[3]) == event["lease"]
                and move[5] == move[7] == frame["KEYS"][1] and not int(move[7]) & ~int(move[6]),
                f"Interrupted P2 attack at {t}")
    return result, event


def paired(logs, proof):
    result, proof["trigger"] = trigger(logs)
    proof["guest_switch"] = switch_guests.verify(logs, result)
    crossing = verify_passage(logs, result)
    require(crossing["p2_lease"] == proof["trigger"]["lease"] and crossing["door"] == proof["trigger"]["door"],
            "Crossing does not match P2 or the linked door")
    # Publish a crossing only after both native readbacks bracket it and the
    # later clearance. Other sessions are never candidates for this proof.
    switch_guests.verify(logs, result, crossing)
    proof["host_passage"] = crossing


def late(logs, proof):
    result, proof["trigger"] = trigger(logs)
    proof["late_switch"] = switch_guests.verify_late_readback(logs, result)


def reload_session(logs, proof):
    _, proof["trigger"] = trigger(logs/"start")
    recovery = switch_reload.verify(logs)
    require(recovery["hit"] == proof["trigger"]["hit_wire"], "Unrelated checkpoint trigger")
    proof["recovery"] = recovery


def cask(logs, proof):
    from qa.barrel_guests import verify
    from world.cask_reuse import verify as reuse
    proof["throw"] = verify(logs)
    proof["reuse"] = reuse(logs, guests=True)


def bast(logs, proof):
    from world.barrel_panels import verify_rescue
    from world.puzzle_replay import verify_guests
    proof["host"] = verify_rescue(logs)
    guests = verify_guests(logs, ["guest-1.puzzle", "guest-2.puzzle"], "Bast_22")
    retired = proof["host"]["rescue"]["retired"]
    require(set(guests) == {3,4} and all(set(g["removed"]) == set(retired)
            and all(g["removed"][uid] >= tick for uid, tick in retired.items()) for g in guests.values()),
            "Missing guest panel retirements after the host hits")
    proof["guest_panels"] = guests


def audit(paired_logs, late_logs, reload_logs, *, cask_logs=None, bast_logs=None):
    jobs = [("paired", paired_logs, paired), ("late", late_logs, late), ("reload", reload_logs, reload_session)]
    if cask_logs is not None:
        jobs.append(("cask", cask_logs, cask))
    if bast_logs is not None:
        jobs.append(("bast", bast_logs, bast))
    stages, builds, sources = {}, set(), set()
    for name, logs, verify in jobs:
        stage = stages[name] = dict(passed=False)
        if logs is None:
            stage["error"] = "No capture supplied"
            continue
        try:
            source = stage["source"] = evidence(logs, name)
            require(source["raw_sha256"] not in sources, "Capture reused across scenarios")
            sources.add(source["raw_sha256"])
            builds.add(source["executable_sha256"])
            verify(logs, stage)
            stage["passed"] = True
        except (OSError, ValueError, RuntimeError, LookupError, TypeError, StopIteration) as error:
            stage["error"] = str(error) or type(error).__name__
    same = len(builds) == 1 and None not in builds and len(sources) == len(jobs)
    return dict(passed=same and all(s["passed"] for s in stages.values()),
                single_executable_verified=same, stages=stages)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("paired", "late", "reload", "cask", "bast"):
        parser.add_argument("--"+name, type=Path, dest=name+"_logs", required=name=="paired")
    report = audit(**vars(parser.parse_args()))
    print(json.dumps(report, indent=2))
    sys.exit(0 if report["passed"] else 1)
