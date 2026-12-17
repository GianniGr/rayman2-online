"""Verify fixed barrel return, peer replacement and native guest corrections.

python -B -m world.puzzle_replay --leave
python -B -m world.puzzle_replay --resume
python -B -m world.puzzle_replay --offline DIRECTORY
python -B -m world.puzzle_replay --offline DIRECTORY --guests guest-1.puzzle guest-2.puzzle

--leave replaces P2; --resume closes the socket and reclaims the reservation.
Both use ordinary controls to take and throw the returned barrel.
"""
import argparse
import asyncio
from functools import partial
import json
import os
from pathlib import Path
import tempfile
from unittest.mock import patch

from net.client import Client
from qa.puzzle_capture import RECEIPT, capture, evidence
from qa.switch_live import rows
from .barrel_route import Approach, ROUTE_TARGETS, drive, item, through_world, verify_route
from .profiles import require


def actors(logs, level):
    barrel = ROUTE_TARGETS[level].split(":")
    expected = {int(barrel[0]): barrel[1:]}
    if level == "Bast_22":
        expected.update({i: ["sparadrap_metal", "STN_sparadrap_m"] for i in (19, 22, 23)})
    world, = logs.glob("*.world.log")
    samples, leases = {}, {}
    for r in rows(world):
        t = int(r[1])
        if r[0] == "OWNERS":
            require(t not in leases and len(r)==6, "Invalid owner snapshot")
            leases[t] = tuple(map(int, r[2:]))
        if r[0] != "WORLD":
            continue
        require(t not in samples and len(r) == int(r[4]) + 6 and r[5] == "0",
                "Incomplete or duplicate WORLD record")
        samples[t] = {}
        for token in r[6:]:
            fields = token.split(",")
            uid = int(fields[0])
            if uid not in expected:
                continue
            require(uid not in samples[t] and fields[1:3] == expected[uid] and len(fields) in (9, 10),
                    f"Ambiguous puzzle identity at {t}")
            samples[t][uid] = int(fields[3]) & 7, int(fields[9]) if len(fields) == 10 else 0
    require(samples and samples.keys() == leases.keys(), "Missing ownership frame")
    return samples, leases


def verify_guests(logs, filenames, level="Cask_30"):
    """Match observed guest corrections to the exact host frame, without interpolation."""
    host, leases = actors(logs, level)
    barrel = int(ROUTE_TARGETS[level].split(":")[0])
    results = {}
    for filename in filenames:
        current = None
        cycles, removed = [], {}
        last, seat, lease = 0, None, None
        for kind, mapname, stamp, uid, event, owner, flags in rows(logs / filename):
            t, uid, owner = int(stamp), int(uid), int(owner)
            require(kind == "PUZZLE" and mapname == level and 1 <= owner <= 4 and
                    (seat is None or owner == seat) and last <= t, "Unexpected guest, visit or order")
            seat, last = owner, t
            require(t in leases and leases[t][seat-1] and lease in (None, leases[t][seat-1]),
                    "Unowned or reassigned guest sample")
            lease = leases[t][seat-1]
            observed = host.get(t, {}).get(uid)
            require(observed and int(flags) & 7 == observed[0], f"Guest state differs at {t}")
            if uid == barrel and event == "STORE":
                require(observed == (0, 128) and current is None, "Unconfirmed barrel storage")
                current = t
            elif uid == barrel and event == "REUSE":
                require(observed[0] == 6 and observed[1] in (16, 32, 48, 64, 128)
                        and current is not None and current < t, "Unconfirmed dispenser return")
                cycles.append((current, t))
                current = None
            else:
                require(level == "Bast_22" and uid in (19, 22, 23) and event == "REMOVE" and
                        observed == (3, 0) and uid not in removed, "Unexpected panel removal")
                removed[uid] = t
        require(seat not in results and (cycles or removed), "Need independent guests and completed events")
        results[seat] = dict(cycles=cycles, removed=removed, last_store=current)
    require(results, "Missing guest diagnostics")
    return results


def interruption(logs, seat):
    """Tie a module carrier loss to a native dispenser cycle in the same visit."""
    host, leases = actors(logs, "Cask_30")
    interaction, = logs.glob("*.interaction.log")
    trace, = logs.glob("*.trace")
    clocks = [(int(r[1]), int(r[2])) for r in rows(interaction) if r[0] == "LEVEL" and r[3] == "Cask_30"]
    require(clocks == [(t, t) for t in range(1, len(host) + 1)], "Expected a single aligned visit")
    event, = rows(logs / "host.puzzle")
    require(event[:2] == ["PUZZLE", "Cask_30"] and event[3:6] == ["23", "ABANDON", str(seat)] and
            not int(event[6]) & 7, "Missing native carrier loss")
    drop = int(event[2])
    require(drop > 31 and host.get(drop, {}).get(23) == (0, 128), "Barrel was not stored on carrier loss")
    # Death can clear the module at LIFE commit, after the barrel's own
    # update. The next actor update then emits ABANDON and stores the item.
    loss = drop-1 if seat == 1 and host[drop-1].get(23) == (6,128) else drop
    owner = leases[loss-1][seat-1]
    require(owner and all(host.get(t, {}).get(23) == (6, seat<<4) and leases[t][seat-1] == owner
                          for t in range(loss-30, loss)), f"No continuous P{seat} carry before loss")
    edges = [r for r in rows(trace) if r[0] == "EDGE" and r[2:6] == ["Cask_30", "23", "15", "20"]]
    resets = [int(r[1]) for r in edges if int(r[1]) > drop and r[6:] == ["0", "4", "7"]]
    ready = [int(r[1]) for r in edges if int(r[1]) > drop and r[6:] == ["0", "5", "6"]]
    require(resets and ready and drop < resets[0] < ready[0], "Missing native generator reset")
    reset = resets[0]
    require(any(int(r[1]) == reset and r[6:] == ["1", "2", "5"] for r in edges),
            "Missing native reflex reset")
    require(all(host.get(t, {}).get(23) == (0 if t < reset else 6, 128)
                for t in range(drop, ready[0]+1)),
            "Stale hold or broken dispenser cycle")
    return dict(abandoned=drop, reset=reset, ready=ready[0], old_lease=owner, loss=loss), host, leases


def returning_peer(proof, host, leases, resume):
    """A reserved reconnect preserves the native owner ID; LEAVE replaces it."""
    drop = proof["abandoned"]
    require(leases[drop][1] == 0, "P2 was still connected")
    replacement = next((t for t in range(drop+1, len(host)+1) if leases[t][1]), None)
    require(replacement and replacement > drop + 10 and replacement+10 <= len(host) and
            leases[replacement][1] > 0 and (leases[replacement][1] == proof["old_lease"]) == resume,
            "Missing or incorrect returning P2 identity")
    require(all(host.get(t, {}).get(23) == (0 if t < proof["reset"] else 6, 128)
                and leases[t][1] == leases[replacement][1] for t in range(replacement, replacement+11)),
            "Replacement inherited the barrel or lost its lease")
    return dict(proof, replacement=replacement, new_lease=leases[replacement][1])


def verify_leave(logs):
    return returning_peer(*interruption(logs, 2), resume=False)


def verify_recovery(logs, *, resume=None):
    """Bind the returning socket, dispenser decision and P2 flight to one visit."""
    event, = rows(logs/"connection.log")
    require(len(event)==3 and event[0] in ("RESUME","LEAVE") and event[1]=="2",
            "Invalid P2 connection handoff")
    mode = event[0]
    require(resume is None or resume == (mode=="RESUME"), "Unexpected P2 reconnect mode")
    source = evidence(logs, "carry-"+mode.lower())
    require(source["executable_sha256"], "Missing recovery capture receipt")
    original, host, leases = interruption(logs, 2)
    proof = returning_peer(original, host, leases, mode=="RESUME")
    drop, joined = proof["abandoned"], proof["replacement"]
    require(drop-30 <= int(event[2]) < drop and joined >= int(event[2])+45,
            "Missing P2 connection handoff during the original hold")
    route = verify_route(logs, "Cask_30", ROUTE_TARGETS["Cask_30"].split(":"),
                         allow_clean=True, abandoned=True)
    require(max(joined,proof["ready"]) <= route["contact"] < route["take"],
            "Contact predates the new P2 or the ready dispenser")
    decisions = [r for r in rows(logs/"dispenser.log") if drop <= int(r[2]) <= route["release"]]
    require(decisions == [["RESET","Cask_30",str(proof["reset"]),"23","4"],
                          ["RETAKE","Cask_30",str(route["take"]),"23","2"]],
            "Missing fresh P2 dispenser decision")
    first = leases[drop-1][0]
    require(first > 0 and first not in (proof["old_lease"],proof["new_lease"]),
            "Invalid P1 identity")
    for t in range(drop-30, route["release"]+13):
        second = proof["old_lease"] if t < drop else 0 if t < joined else proof["new_lease"]
        require(leases.get(t)==(first,second,0,0), f"Unexpected ownership change at {t}")
        if drop <= t < route["take"]:
            require(host[t].get(23)==(0 if t < proof["reset"] else 6,128),
                    f"Premature barrel inheritance at {t}")
    return dict(proof, connection=mode, source=source, recovered_throw=route)


def verify_death(logs, names):
    """P2 dies at 120 and P1 dies with the first barrel at 300. P3 and P4 stay alive."""
    from qa.platform_sync import check_barrel
    proof, _, leases = interruption(logs, 1)
    world, = logs.glob("*.world.log")
    deaths = {}
    for r in rows(world):
        if r[0] == "LIFE":
            t = int(r[1])
            require(t not in deaths, "Duplicate LIFE record")
            deaths[t] = int(r[2])
    require(proof["loss"] == 300 and all(leases[300]) and leases[300][0] == proof["old_lease"] and
            all(leases[t] == leases[300] and deaths.get(t) == (0 if t < 120 else 2 if t < 300 else 3)
                for t in range(119, proof["ready"]+1)), "Expected two deaths with two live observers")
    mirrored = verify_guests(logs, [f"{name}.puzzle" for name in names])
    require(set(mirrored)=={3,4} and all(any(proof["abandoned"] <= store < proof["reset"] <= reuse <=
            proof["ready"] for store,reuse in guest["cycles"]) for guest in mirrored.values()),
            "Both native guests must store and reactivate the abandoned barrel")
    poses = check_barrel(world, [logs/f"{name}.carry" for name in names], owner=1)
    require(poses["last_held"] < 300 <= poses["first_release"] <= proof["ready"],
            "Unrelated guest release")
    return dict(proof, guests=mirrored, poses=poses)


async def replace_peer(peers, port, tick, *, logs, resume):
    original = peers.pop()
    if resume:
        require(original.token, "P2 lacks a reservation")
        await original.close()
    else:
        await original.leave()
    await through_world(peers[0], tick + 45)
    replacement = await Client.connect(f"127.0.0.1:{port}", claim=not resume,
                                       resume=original.token if resume else None)
    peers.append(replacement)
    require(replacement.slot == 2 and replacement.token and replacement.token != original.token,
            "P2 did not receive a fresh connection token")
    # Keep only the handoff type and observed tick. Never record tickets.
    with (logs/"connection.log").open("x", encoding="ascii") as out:
        print("RESUME" if resume else "LEAVE", 2, tick, file=out)
    replacement.writer.write(b"ACTIVE\nKEYS\nDETAILS\n")
    await replacement.send_extended(0)

    async def steer(peer):
        pilot = Approach("Cask_30")
        identity = ROUTE_TARGETS["Cask_30"].split(":")
        previous, parts = None, {}
        try:
            while True:
                kind, stamp, *values = (await peer.receive()).split()
                if stamp != previous:
                    previous, parts = stamp, {}
                parts[kind] = values
                if kind != "WORLD":
                    continue
                mask = 0
                if (peer.slot == 2 and parts.get("ACTIVE")==["3"] and "KEYS" in parts
                        and "STATE" in parts and parts["STATE"][3]=="1"):
                    hero = tuple(map(float, parts["STATE"][4:7]))
                    point, carrier = item(values, identity)
                    _, mask = pilot.commands(int(stamp), hero, int(parts["KEYS"][5]), point, carrier)
                await peer.send_extended(mask)
        except (ConnectionError, EOFError):
            pass

    await asyncio.gather(*(steer(peer) for peer in peers))


def leave(*, resume=False):
    base = Path(__file__).resolve().parents[1] / "buildlogs" / "evidence"
    base.mkdir(parents=True, exist_ok=True)
    scenario = "carry-resume" if resume else "carry-leave"
    logs = Path(tempfile.mkdtemp(prefix=scenario+"-", dir=base))
    print("Evidence", logs, flush=True)
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env.update(OSO_AI_WATCH="23", OSO_PUZZLE_LOG=str(logs / "host.puzzle"),
               OSO_BARREL_RESET_LOG=str(logs / "dispenser.log"))
    with tempfile.TemporaryDirectory(prefix=scenario+"-") as work, capture(logs, scenario):
        env["OSO_PROFILE"] = str(Path(work)/"profile")
        with patch.dict(os.environ, env, clear=True):
            task = drive(Path(work), logs, "Cask_30", ROUTE_TARGETS["Cask_30"].split(":"),
                         on_held=partial(replace_peer, logs=logs, resume=resume))
            asyncio.run(asyncio.wait_for(task, 110))
    return logs


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--leave", action="store_true")
    mode.add_argument("--resume", action="store_true")
    mode.add_argument("--offline", type=Path)
    parser.add_argument("--guests", type=Path, nargs="+")
    parser.add_argument("--level", choices=("Cask_30", "Bast_22"), default="Cask_30")
    args = parser.parse_args()
    if not args.offline and args.guests or not args.guests and args.level != "Cask_30":
        parser.error("Use --offline DIRECTORY --guests FILE [FILE ...] for guest records")
    directory = args.offline or leave(resume=args.resume)
    if args.guests:
        result = verify_guests(directory, args.guests, args.level)
    elif not args.offline or (directory/"connection.log").exists() or (directory/RECEIPT).exists():
        result = verify_recovery(directory, resume=None if args.offline else args.resume)
    else:
        result = verify_leave(directory)  # Legacy --leave recorded only the idle replacement.
    print(json.dumps(result, indent=2))
