"""Replay four-seat Bast_22 barrel hits and optionally verify the native award.

python -B -m world.barrel_panels buildlogs/evidence/rescue-fgrfz4i7 --panel 23
python -B -m world.barrel_panels DIRECTORY --panels 23 22
python -B -m world.barrel_panels DIRECTORY --rescue

The clean build records the module call but omits its seat operand and result.
Only the separate BARREL_TOUCH and BARREL_COPY diagnostics prove those details.
"""
import argparse
from collections import defaultdict
from contextlib import redirect_stdout
import io
import json
import math
from pathlib import Path

from qa.switch_live import rows
from .pooled_carry import replay
from .profiles import require


LEVEL = "Bast_22"
EXPLOSION = ("Flash", "Alw_Explosion_m")
# WORLD transforms on the recognized PC map. qa/grapple_script.py independently
# checks the local origin and ZDE sphere radii (4 for blast, 1 for panel).
PANELS = {19: (191.763, 9.2616, -39.7305), 22: (172.675, 8.65914, -41.7461),
          23: (186.259, 5.00989, -45.1191)}
GENERATOR = (186.911, -63.4799, -45.6974)
OUTLET = (188.411, -63.4799, -45.6712)
BARREL = ["tonneau_boum", "BNT_TonneauFuse"]


def only(values, label):
    values = list(values)
    require(len(values) == 1, f"Expected one {label}, found {len(values)}")
    return values[0]


def visit_edges(trace):
    records = list(rows(trace))
    require([r for r in records if r[0] == "VISIT"] == [["VISIT", "1", LEVEL]],
            "Expected one Bast_22 visit")
    require(all(r[2] == LEVEL for r in records if r[0] == "EDGE"), "Unexpected map in native trace")
    edges = [(int(r[1]), *map(int, r[3:])) for r in records if r[0] == "EDGE"]
    require(all(a[0] <= b[0] for a, b in zip(edges, edges[1:])), "Unordered native trace")
    return edges


def native(trace, panel, edges):
    """Work backwards from the requested panel so a later throw can be checked."""
    hit = only((t for t, *edge in edges if edge == [panel, 14, 18, 0, 2, 3]), "native panel activation")
    require([e[4:] for e in edges if e[1] == panel and e[0] <= hit and e[4] == 0]
            == [(0, 1, 2), (0, 2, 3)], "Panel was not armed before activation")

    events = defaultdict(list)
    last = 0
    for level, tick, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        require(level == LEVEL and int(tick) >= last, "Wrong visit or unordered AI trace")
        last = int(tick)
        if actor == "21":
            events[last].append((rule, node, value))

    def calls(node, result, start, end):
        return [t for t in range(start, end + 1) for event in events.get(t, ())
                if event == ("1", node, result)]

    def ordered(t, expected):
        names = {node for node, _ in expected}
        actual = [(node, v) for rule, node, v in events[t] if rule == "1" and node in names]
        require(actual == expected, f"Missing or conflicting barrel events at step {t}")

    impact = only(calls("eProc_DesactivateObject", "-1", hit - 24, hit - 2), "barrel impact")
    ordered(impact - 1, [("eCond_CollideWithNothing", "1")])
    ordered(impact, [("eCond_CollideWithNothing", "0"), ("eFunc_GenerateObject", "-1"),
                     ("eCond_Alw_IsMine", "1"), ("eProc_DesactivateObject", "-1")])
    release = only(calls("eProc_ImposeSpeed", "-1", impact - 180, impact), "native throw")
    require(impact >= release + 4, "Insufficient active flight samples")
    ordered(release, [("eCond_HitByCollider", "1"), ("eFunc_GetColliderVector", "-1"),
                      ("eProc_ImposeSpeed", "-1")])
    take = max((t for t, *e in edges if e == [21, 16, 20, 0, 6, 4] and t < release), default=0)
    require(0 < take <= release - 30, "Missing sustained carry before throw")
    touches = calls("eCond_CollidePersoZDENoWithPersoZDENo", "1", take - 60, take - 1)
    require(touches, "Missing native barrel collision")
    contact = touches[-1]
    expected = [(take, 21, 16, 20, 0, 6, 4), (take, 21, 16, 20, 1, 6, 2),
                (release + 1, 21, 16, 20, 0, 4, 2), (release + 1, 21, 16, 20, 1, 2, 1)]
    require([e for e in edges if e[1] == 21 and contact < e[0] <= impact] == expected,
            "Wrong barrel behavior during pickup, carry or release")
    held = list(range(take, release))
    require(calls("eFunc_GenerateObject", "-1", contact, impact) == [impact]
            and calls("eProc_DesactivateObject", "-1", contact, impact) == [impact],
            "Ambiguous explosion or reuse during carry")
    require(calls("eProc_SetPersoAtModulePosition", "-1", contact, impact) == held,
            "Missing continuous native module calls")
    instrumented = any(node.startswith("BARREL_") for frame in events.values() for _, node, _ in frame)
    if instrumented:
        for node, ticks in (("BARREL_TOUCH", [contact]), ("BARREL_COPY", held)):
            observations = [(t, rule, v) for t in range(contact, impact + 1)
                            for rule, name, v in events.get(t, ()) if name == node]
            require(observations == [(t, "0", "2") for t in ticks], f"Missing P2 {node} evidence")
    return contact, take, release, impact, hit, instrumented


def blast(trace, impact, hit, edges):
    """Join independent allocation logs by slot, model and lifetime, never by serial."""
    pool = trace.with_suffix(".pool.log")
    samples = {}
    for frame in replay(pool, trace.stem):
        if impact - 1 <= frame.tick <= hit:
            require(frame.tick not in samples, "Overlapping pool visits")
            samples[frame.tick] = [item for item in frame.items if (item.family, item.model) == EXPLOSION]
    require(list(samples) == list(range(impact - 1, hit + 1)) and not samples[impact - 1],
            "Missing pool frames or pre-existing blast")
    item = only(samples[impact], "new explosion")
    require(item.carrier == 0 and all(samples[t] == [item] for t in range(impact, hit + 1)),
            "Moved, replaced, competing or retired explosion")
    slot = only((int(r[3]) for r in rows(pool) if r[0] == "SPAWN" and int(r[2]) == item.serial),
                "explosion slot")
    shots = [r for r in rows(trace.parent / "shot.log")
             if r[:2] == ["SHOT", LEVEL] and impact <= int(r[2]) <= hit
             and (int(r[4]) == slot or tuple(r[10:]) == EXPLOSION)]
    alloc = only(shots, "live explosion allocation")
    require(int(alloc[2]) == impact and alloc[3] == "ALLOC" and int(alloc[4]) == slot
            and int(alloc[5]) > 0 and tuple(alloc[10:]) == EXPLOSION, "Shot and pool allocation disagree")
    uid = 65537 + slot
    require([e for e in edges if e[1] == uid and impact <= e[0] <= hit]
            == [(impact + 1, uid, 10, 10, 0, 1, 4)], "Missing native blast behavior on allocated slot")
    return item.position


def snapshots(trace, contact, hit):
    wire = {}
    for r in rows(trace.with_suffix(".interaction.log")):
        if r[0] == "LEVEL":
            t = int(r[2])
            require(r[3] == LEVEL and t not in wire, "Ambiguous visit or host step")
            wire[t] = int(r[1])
    start = wire.get(contact)
    require(start and all(wire.get(t) == start + t - contact for t in range(contact, hit + 1)),
            "Discontinuous host frames")
    by_tick = defaultdict(dict)
    world = only(trace.parent.glob("*.world.log"), "WORLD log")
    kinds = {"STATE", "KEYS", "OWNERS", "WORLD", "LIFE", "EXTRA"}
    for r in rows(world):
        t = int(r[1]) - start + contact
        if contact <= t <= hit and r[0] in kinds:
            require(r[0] not in by_tick[t], f"Duplicate {r[0]} at step {t}")
            by_tick[t][r[0]] = r[2:]
    for r in rows(trace.with_suffix(".movement.log")):
        if r[0] == "MOVE1" and r[2] == "2" and contact <= int(r[1]) <= hit:
            frame = by_tick[int(r[1])]
            require("MOVE1" not in frame, "Duplicate P2 input")
            frame["MOVE1"] = r[3:]
    require(all(by_tick[t].keys() == kinds | {"MOVE1"} for t in range(contact, hit + 1)),
            "Incomplete four-seat evidence")
    return by_tick


def actor(world, uid, identity):
    fields = only((x.split(",") for x in world[4:] if x.startswith(f"{uid},")), f"WORLD actor {uid}")
    require(len(fields) in (9, 10) and fields[1:3] == identity, f"Wrong WORLD identity for {uid}")
    return tuple(map(float, fields[6:9])), int(fields[3]), int(fields[9]) if len(fields) == 10 else 0


def live_frame(frame, t, previous):
    state, extra, move = frame["STATE"], frame["EXTRA"], frame["MOVE1"]
    require(frame["OWNERS"] == ["1", "2", "3", "4"] and frame["LIFE"][0] == "0"
            and state[3] == "1" and extra[0] == "12", f"Missing live four-seat lease at {t}")
    hero = tuple(map(float, state[4:7]))
    if previous is not None:
        require(math.dist(previous, tuple(map(float, move[8:11]))) < .001,
                f"P2 movement and previous WORLD pose disagree at {t}")
    keys = tuple(map(int, frame["KEYS"][:4]))
    require(move[:2] == ["2", LEVEL] and keys == (0, int(move[4]), 0, 0)
            and int(move[2]) & int(move[3]) == keys[1], f"Unmatched P2 input at {t}")
    world = frame["WORLD"]
    # WORLD starts with current HP, so a wounded carrier can still be live.
    require(int(world[0]) > 0 and int(world[1]) > 0 and world[3] == "0" and int(world[2]) == len(world) - 4,
            f"Incomplete WORLD at {t}")
    return hero, keys[1], world


def panel_hit(trace, panel, edges):
    contact, take, release, impact, hit, instrumented = native(trace, panel, edges)
    center = blast(trace, impact, hit, edges)
    frames = snapshots(trace, contact, hit)
    points, presses = {}, []
    previous, key = None, 0
    for t in range(contact, hit + 1):
        frame = frames[t]
        state, extra, move = frame["STATE"], frame["EXTRA"], frame["MOVE1"]
        hero, current, world = live_frame(frame, t, previous)
        previous = hero
        if t < release and current & 32 and not key & 32:
            require(move[2] == move[4] == "32" and move[6] == "1", "Unaccepted P2 throw input")
            presses.append(t)
        key = current
        target, flags, _ = actor(world, panel, ["sparadrap_metal", "STN_sparadrap_m"])
        require(flags & 5 == 4 and math.dist(target, PANELS[panel]) < .01, f"Invalid panel pose at {t}")
        if t > impact:
            continue  # The dispenser may have already recycled this fixed ID.
        point, flags, status = actor(world, 21, BARREL)
        require((flags & 5 == 4) if t < impact else flags == 8, f"Wrong barrel activity at {t}")
        expected = (0, 128) if t < take else (32,) if t < release else (128,)
        require(status in expected, f"Wrong WORLD carrier at {t}")
        if t < release:
            others = (state[:3], extra[1:4], extra[6:9])
            require(math.dist(point, hero) < 3 and all(math.dist(point, tuple(map(float, p))) > 3
                                                       for p in others), f"Ambiguous P2 carry at {t}")
        if release - 1 <= t < impact:
            points[t] = point
    press = only(presses, "P2 throw input edge")
    require(take < press < release <= press + 60, "Throw input outside carry window")
    # Stop before native storage relocates the inactive barrel 15 units upward.
    require(math.dist(points[release - 1], points[release]) < 3, "Detached at release")
    flight = math.dist(points[release], points[impact - 1])
    require(flight > 1 and all(math.dist(points[t], points[t + 1]) < 1
                               for t in range(release, impact - 1)), "Broken active barrel flight")
    require(math.dist(points[impact - 1], center) < .01, "Explosion displaced from impact")
    distance = math.dist(target, center)
    require(distance < 4 + 1, "Explosion out of panel range")
    return dict(level=LEVEL, panel=panel, activation=hit, world_carrier=2, contact=contact, take=take,
                module_calls=release - take, verified_p2_post_copies=release - take if instrumented else None,
                press=press, release=release, flight=round(flight, 3), impact=impact,
                blast_behavior=impact + 1, panel_distance=round(distance, 3))


def verify(logs, panel=23):
    require(panel in PANELS, "Unknown Bast_22 panel")
    trace = only(Path(logs).glob("*.trace"), "native trace")
    return panel_hit(trace, panel, visit_edges(trace))


def generator_return(trace, edges, first, second):
    """Prove that dispenser 20 reactivated the inactive fixed actor before reuse."""
    impact, contact = first["impact"], second["contact"]
    require(first["activation"] < contact and first["release"] < second["press"],
            "Panel hits do not have separate ordered P2 throws")
    changes = [e for e in edges if e[1] == 21 and impact < e[0] <= contact]
    require([e[2:] for e in changes] == [
        (16, 20, 1, 1, 5), (16, 20, 0, 2, 7), (16, 20, 0, 7, 5),
        (16, 20, 0, 5, 6), (16, 20, 1, 5, 6)], "Missing native generator return or intervening pickup")
    respawn, reset, roll, ready, approach = [e[0] for e in changes]
    require(respawn == reset < roll < ready <= approach, "Wrong generator reset sequence")
    frames = snapshots(trace, impact, contact)
    previous = point = None
    for t in range(impact, contact + 1):
        previous, keys, world = live_frame(frames[t], t, previous)
        require(not keys & 32, f"Extra P2 throw input during return at {t}")
        source, flags, _ = actor(world, 20, ["Cage", "SUN_Tono_Genera"])
        require(flags & 5 == 4 and math.dist(source, GENERATOR) < .01, f"Invalid generator 20 at {t}")
        last = point
        point, flags, tag = actor(world, 21, BARREL)
        require(tag == 128, f"Barrel was not free during return at {t}")
        if t < respawn:
            require(flags == 8, f"Barrel reactivated before generator reset at {t}")
        else:
            require(flags & 5 == 4, f"Barrel inactive after generator reset at {t}")
            if t == respawn:
                require(math.dist(point, OUTLET) < .01, "Barrel did not return to generator outlet")
            else:
                require(math.dist(last, point) < 1 and math.dist(source, point) < 3,
                        f"Discontinuous free barrel after generator return at {t}")
    return dict(generator=20, respawn=respawn, ready=ready, next_contact=contact)


def verify_panels(logs, panels):
    """Require consecutive, distinct panel hits in the order supplied."""
    require(2 <= len(panels) == len(set(panels)) and set(panels) <= PANELS.keys(),
            "Expected two or three distinct Bast_22 panels")
    trace = only(Path(logs).glob("*.trace"), "native trace")
    edges = visit_edges(trace)
    hits = [panel_hit(trace, panel, edges) for panel in panels]
    returns = [generator_return(trace, edges, a, b) for a, b in zip(hits, hits[1:])]

    # A reused slot is fine after retirement. The two explosion lifetimes
    # must also have different serials within the native shot log.
    shots = [r for r in rows(trace.parent / "shot.log")
             if r[:2] == ["SHOT", LEVEL] and hits[0]["impact"] <= int(r[2]) <= hits[-1]["activation"]]
    allocations = [r for r in shots if r[3] == "ALLOC" and tuple(r[10:]) == EXPLOSION]
    require([int(r[2]) for r in allocations] == [hit["impact"] for hit in hits]
            and len({int(r[5]) for r in allocations}) == len(hits), "Ambiguous explosion generations")
    for previous, following, hit in zip(allocations, allocations[1:], hits):
        end = only((int(r[2]) for r in shots if r[3] == "RELEASE" and r[4:6] == previous[4:6]),
                   "prior explosion retirement")
        require(hit["activation"] < end < int(following[2]), "Overlapping explosion lifetimes")
    return dict(level=LEVEL, panels=list(panels), hits=hits, returns=returns)


def award_timeline(trace, edges, hits, done, scene, award):
    """Tie the controller audit to the same three throws and scene 45's write."""
    startup = only((t for t, *edge in edges if edge == [48, 32, 38, 0, 1, 2]),
                   "controller startup")
    require(startup <= hits[0]["activation"] < hits[-1]["activation"] < done <= scene <= award,
            "Invalid controller and award chronology")
    calls = [(int(t), rule, name, value)
             for level, t, uid, rule, name, value in rows(trace.with_suffix(".trace.ai"))
             if level == LEVEL and uid == "45"]
    require(any(done <= t <= scene and (rule, name, value) == ("1", "eCond_IsCustomBitSet", "1")
                for t, rule, name, value in calls), "Ly did not observe the controller bit")
    writes = [(t, rule, v) for t, rule, name, v in calls if name == "eProc_SetBooleanInArray"]
    require(writes == [(award, "1", "-1")], "Missing unique Ly World array write at award")
    # A hit starts the native panel's destruction animation. Its later removal
    # must also appear in WORLD before the controller accepts the threshold.
    retired = {}
    world = only(trace.parent.glob("*.world.log"), "WORLD log")
    for r in rows(world):
        if r[0] != "WORLD" or not hits[0]["activation"] < int(r[1]) <= done:
            continue
        t = int(r[1])
        for hit in hits:
            panel = hit["panel"]
            if t <= hit["activation"] or panel in retired:
                continue
            require(r[5] == "0" and int(r[4]) == len(r) - 6, "Incomplete panel retirement frame")
            _, flags, _ = actor(r[2:], panel, ["sparadrap_metal", "STN_sparadrap_m"])
            if flags & 5 == 1:
                retired[panel] = t
    require(retired.keys() == PANELS.keys(), "Missing panel retirement before machine completion")
    return dict(controller_started=startup, retired=retired, controller_completed=done,
                ly_behavior_2=scene, world_bit_1095=award)


def verify_rescue(logs):
    """The rescue requires the combined 21,45,48 watch from the same host run."""
    from qa.grapple_unlock import audit
    logs = Path(logs)
    trace = only(logs.glob("*.trace"), "native trace")
    edges = visit_edges(trace)
    order = [e[1] for e in edges if e[1] in PANELS and e[2:] == (14, 18, 0, 2, 3)]
    require(len(order) == 3 and set(order) == PANELS.keys(), "Expected all three native panel hits")
    result = verify_panels(logs, order)
    with redirect_stdout(io.StringIO()):
        # Reuse the fresh-visit, controller rule, scene edge and sustained
        # CELLS[34] bit 6 checks from the standalone native unlock audit.
        times = audit(logs)
    result["rescue"] = award_timeline(trace, edges, result["hits"], *times)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--panel", type=int, choices=PANELS, default=23)
    mode.add_argument("--panels", type=int, choices=PANELS, nargs="+", help="Panel IDs in activation order")
    mode.add_argument("--rescue", action="store_true", help="Check all hits, Ly and a sustained natural award")
    args = parser.parse_args()
    try:
        if args.rescue:
            proof = verify_rescue(args.logs)
        elif args.panels:
            proof = verify_panels(args.logs, args.panels)
        else:
            proof = verify(args.logs, args.panel)
        print(json.dumps(proof, indent=2))
    except (ValueError, OSError, IndexError, RuntimeError) as error:
        parser.error(str(error))
