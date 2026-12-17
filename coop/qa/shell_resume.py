"""Four loopback sockets, one native Astro_10 shell. Direct entry, finite flight only.

python -B -m qa.shell_resume --record
python -B -m qa.shell_resume --capture PATH [--diagnose]

P1 loses its socket during flight. P2's timed pulse straddles the reserved
return. Separate P1-only challenges test the returned and replacement sockets.
Each arm gets a new process, relay, profile and evidence directory.
"""
import argparse
import asyncio
import hashlib
import json
import math
import os
from pathlib import Path
import re
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net.server import life_for_slot
from qa import shell_flight as flight
from qa.grapple_script import ROOT, require
from qa.shell_flight import END, HOLD, MAP, SEATS, SHARED, START, changes, hp, pose, rows


DROP, BACK = 36, 69
CHECKS = (30, 54, 93)
ARMS = ("neutral", "left", "right", "resume", "replacement")
SUBSCRIBE = (b"TIMED\nSAMPLES\nROSTER\nGENERATIONS\nACTIVE\nDETAILS\nEXTRA\n"
             b"KEYS\nHEALTH\nSCENES\nGATES\nVEHICLE\n")


def command(arm, seat, tick):
    if arm in ("left", "right") and seat == 2 and START <= tick < START+HOLD:
        return 4 if arm == "left" else 8
    if arm in ("resume", "replacement") and seat == 1 and 84 <= tick < 102:
        return 4
    return 0


async def stream(peer, path, arm, work, reconnect, returning=False):
    """Keep distinct socket journals even when sequence numbers start over."""
    seat = peer.slot
    with path.open("xb") as out:
        out.write(f"ID {seat}\n".encode())
        peer.writer.write(SUBSCRIBE)

        async def send(tick):
            peer.seq += 1
            row = f"INPUTT {peer.seq} {command(arm, seat, tick)} {tick}\n".encode()
            peer.writer.write(row)
            await peer.writer.drain()
            out.write(row)

        await send(0)
        if returning:
            peer.writer.write(b"BASELINE\n")
        started = timed = False
        while True:
            try:
                raw = await peer._line() if started else await asyncio.wait_for(peer._line(), .05)
            except asyncio.TimeoutError:
                await send(0)
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Unexpected token after handshake")
            out.write(raw)
            timed |= raw == b"TIMED 1\n"
            if not timed or not raw.startswith(b"WORLD "):
                continue
            started = True
            tick = int(raw.split()[1])
            if seat == 1 and not returning and tick == DROP:
                if arm == "replacement":
                    out.write(b"LEAVE\n")
                    await peer.leave()
                else:
                    out.write(b"CLOSE\n")
                    await peer.close()  # No LEAVE: the claimed identity remains held.
                return
            if seat == 2 and tick in CHECKS:
                drivers = (work/"drivers.txt").read_bytes().strip()
                out.write(b"DRIVERS %d %s\n" % (tick, drivers))
            if seat == 2 and tick == BACK:
                reconnect.set()
            if tick % 3 == 0 and tick < END:
                await send(tick)


async def session(work, logs, arm):
    from net import host
    from net.client import Client

    args = SimpleNamespace(bind="127.0.0.1", port=0, players=4, capacity=4,
                           level=MAP, campaign=None, trace_dir=logs, frames=END,
                           persistent=True, record_world=True, pause_budget=0)
    closed, reconnect = asyncio.Event(), asyncio.Event()
    server = asyncio.create_task(host.session(work, args, closed))
    peers, tasks = [], []
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        address = f"127.0.0.1:{args.port}"
        for seat in SEATS:
            peer = await Client.connect(address, claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Unexpected seat or missing claim")

        async def play(p):
            await stream(p, logs/f"p{p.slot}.log", arm, work, reconnect)
            if p.slot != 1:
                return
            await reconnect.wait()
            token = p.token
            require(bool(token) == (arm != "replacement"), "Wrong P1 departure")
            fresh = await Client.connect(address, claim=True, resume=token)
            peers.append(fresh)
            require(fresh.slot == 1 and fresh.token and fresh.token != token, "Wrong P1 return")
            await stream(fresh, logs/"p1-return.log", arm, work, reconnect, returning=True)

        tasks = [asyncio.create_task(play(p)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks + [server]:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record():
    checkout = ROOT/"patched"
    game = Path(json.loads((checkout/"local.json").read_bytes())["gog"])
    sna = flight.layout(game.parent/"Data/World/Levels")
    exe = checkout/"build/Release/Rayman2.exe"
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    base = ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="shell-resume-", dir=base))
    print("Evidence", folder, flush=True)
    plan = dict(mode="direct-resume", level=MAP, sna=sna, host=digest, ticks=END)
    (folder/"route.json").write_text(json.dumps(plan))
    for arm in ARMS:
        require(hashlib.sha256(exe.read_bytes()).hexdigest() == digest, "Host changed")
        logs = folder/arm
        logs.mkdir()
        env = {k: v for k, v in os.environ.items()
               if not k.startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
        with tempfile.TemporaryDirectory(prefix="oso-shell-resume-") as tmp:
            env.update(OSO_PROFILE=str(Path(tmp)/"profile"), OSO_AI_WATCH="1,14,35",
                       OSO_INPUT_AUDIT=str(logs), OSO_SHELL_LOG=str(logs/"shell.log"))
            with patch.dict(os.environ, env, clear=True):
                asyncio.run(asyncio.wait_for(session(Path(tmp), logs, arm), 135))
    return folder


def ownership(path, arm, frames, report):
    """OWNERS omits a disconnected hero. The atomic binding distinguishes a hold."""
    initial = tuple(map(int, frames[1]["OWNERS"]))
    require(len(set(initial)) == 4 and min(initial) > 0, "Invalid boarding owners")
    guests = initial[1:]
    empty = (0, *guests)
    bindings = [tuple(map(int, r[1:])) for r in rows(path/"p2.log") if r[0] == "DRIVERS"]
    report["drivers"] = bindings
    require(len(bindings) == len(CHECKS) and all(len(b) == 10 for b in bindings),
            "Missing atomic driver binding")
    fresh = bindings[-1][6]
    new = (fresh, *guests)
    replaced = arm == "replacement"
    final = new if replaced else initial
    require(fresh > max(initial) and bindings == [
        (CHECKS[0], 15, *initial, *initial),
        (CHECKS[1], 14, *(empty if replaced else initial), *empty),
        (CHECKS[2], 15, *final, *new)], "Wrong reservation, owner or connection rotation")
    roster = changes((t, tuple(map(int, f["OWNERS"]))) for t, f in frames.items())
    report["owners"] = roster
    require([v for _, v in roster] == [initial, empty, final] and
            DROP < roster[1][0] <= DROP+6 and BACK < roster[2][0] <= BACK+6,
            "Missing P1 vacancy, changed guest or wrong return identity")
    report.update(failover=roster[1][0], return_tick=roster[2][0])
    return initial, empty, new


def vehicle(frames, report):
    """The main actor's STATE is the shell, not the staged P2 clone."""
    points = []
    health = hp(frames[1])
    report["pilot"] = changes((t, f.get("VEHICLE", [])[4:7]) for t, f in frames.items())
    for t, f in frames.items():
        v = f["VEHICLE"]
        pilot = 0 if t < 3 else 1 if t < report["failover"] else 2
        present = 15 if int(f["OWNERS"][0]) else 14
        owner = int(f["OWNERS"][pilot-1]) if pilot else 0
        riders = present ^ (1 << (pilot-1)) if pilot else 0
        require(list(map(int, v[:7])) == [14, 11, 13, 2 if pilot else 1, pilot, owner, riders],
                f"Wrong vehicle, pilot or passengers at {t}")
        h = hp(f)
        require(f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["WORLD"][3] == "0"
                and f["LIFE"][0] == "0" and f["SCENE"] == f["EGATE"] == ["0"]
                and all(0 < h[i] <= h[i+4] for i in range(4))
                and h[1:4] == health[1:4] and h[5:] == health[5:], f"Interrupted flight at {t}")
        xyz = tuple(map(float, v[7:10]))
        entities = f["WORLD"][4:]
        require(present != 15 or not any(e.startswith("1,") for e in entities),
                f"Unpinned hero at {t}")
        if t < 3:
            shell, = [e.split(",") for e in entities if e.startswith(flight.SHELL)]
            require(math.dist(xyz, tuple(map(float, shell[6:9]))) < .05
                    and (t == 1 or math.dist(xyz, pose(f)[0]) < .05), "Wrong shell mount")
        else:
            require(not any(e.startswith("14,") for e in entities)
                    and math.dist(xyz, pose(f)[0]) < .01
                    and list(map(int, v[-2:])) == [h[0], h[4]], f"Unpaired vehicle at {t}")
            points.append(xyz)
    steps = [math.dist(a, b) for a, b in zip(points, points[1:])]
    report.update(distance=math.dist(points[0], points[-1]), peak_step=max(steps))
    require(max(steps) < 1.5 and sum(s > .04 for s in steps) >= .9*len(steps)
            and report["distance"] > 15, "No continuous flight")


def peer_check(path, arm, seat, frames, epochs, returning=False):
    """Verify every subscribed pair, including personalized LIFE and SAMPLE."""
    log = rows(path)
    require(next(log, None) == ["ID", str(seat)], "Wrong ID")
    first = last = roster = 0
    timed = level = departed = False
    seen, sent, masks, generations = set(), {}, [], []
    stop = DROP if seat == 1 and not returning else END
    generation = epochs[-1 if returning else 0][seat-1]
    for kind, *fields in log:
        require(not departed, "Data after P1 departure")
        if kind == "INPUTT":
            seq, key, source = map(int, fields)
            require(seq == len(sent)+1 and source == last and source < stop and source % 3 == 0
                    and key == command(arm, seat, source), f"Wrong timed send at {last}")
            sent[seq] = (key, source)
        elif kind == "TIMED":
            require(not timed and fields == ["1"], "Wrong TIMED negotiation")
            timed = True
        elif kind == "LEVEL":
            require(not level and not first and fields == ["1", MAP], "Wrong visit")
            level = True
        elif returning and not timed and kind in ("STATE", "WORLD"):
            # A frame can race the handshake, before subscriptions take effect.
            require(BACK <= int(fields[0]) <= BACK+6, "Stale pre-subscription frame")
        elif kind == "ROSTER":
            roster, = map(int, fields)
            masks.append((last, roster))
        elif kind == "GENERATIONS":
            generations.append((last, tuple(map(int, fields))))
        elif kind == "NAME":
            continue
        elif kind == "DRIVERS":
            require(seat == 2 and int(fields[0]) == last, "Wrong binding clock")
        elif kind in ("CLOSE", "LEAVE"):
            require(stop == DROP and last == DROP and not fields and
                    kind == ("LEAVE" if arm == "replacement" else "CLOSE"), "Wrong departure")
            departed = True
        else:
            t = int(fields[0])
            if not first:
                first = t
                require(BACK <= first <= BACK+6 if returning else first == 1, "Wrong first tick")
            require(timed and level and t == (last+1 if last else first) and t <= stop
                    and kind not in seen and generations and roster, f"Bad pair at {t}")
            f = frames[t]
            active = roster & (15 if int(f["OWNERS"][0]) else 14)
            # The relay filters an in-flight vehicle if its members just left.
            expected = SHARED | {"ACTIVE", "SAMPLE"}
            if active == 15 or not int(f["OWNERS"][0]):
                expected.add("VEHICLE")
            require(kind in expected, f"Unexpected {kind} at {t}")
            if kind == "ACTIVE":
                value = [str(active)]
            elif kind == "SAMPLE":
                gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
                require(not seq or (gen == generation and seq in sent), f"Foreign sample at {t}")
                value = [str(seq)]
            elif kind == "LIFE":
                raw = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
                value = life_for_slot(raw, seat).decode().split()[2:]
            else:
                value = f[kind]
            require(fields[1:] == value, f"Divergent {kind} at {t}")
            seen.add(kind)
            if kind == "WORLD":
                require(seen == expected, f"Incomplete frame at {t}: {sorted(expected-seen)}")
                last = t
                seen.clear()
    require(last == stop and not seen and departed == (stop == DROP), "Short socket timeline")
    expected_epochs = epochs[2:] if returning else epochs[:1] if seat == 1 else epochs
    require([g for _, g in generations] == list(expected_epochs)
            and masks == [(t, 15 if g[0] else 14) for t, g in generations]
            and generations[0][0] == 0 and (seat == 1 or
                (DROP <= masks[1][0] <= DROP+6 and BACK <= masks[2][0] <= BACK+6)),
            "Wrong socket roster or generations")
    require(sent.get(1) == (0, 0) and [s for _, s in sent.values() if s] ==
            list(range((first+2)//3*3, stop, 3)), "Missing timed heartbeat")
    return generation, sent


def relay(path, sent):
    received, committed = {}, {}
    for kind, ns, seat, gen, seq, key, tick, ref, reason in rows(path/"relay.input.log"):
        seat, gen, seq, key, tick, ref = map(int, (seat, gen, seq, key, tick, ref))
        command_id = seat, gen, seq
        if kind == "RECV":
            require(command_id not in received and sent.get(command_id) == (key, ref)
                    and ref <= tick <= END and reason in ("OK", "STALE"),
                    f"Wrong relay receive {command_id}")
            received[command_id] = tick if reason == "OK" and ref else None
        elif kind == "COMMIT" and ref:
            require(received.get(command_id) is not None and received[command_id] <= tick <= END
                    and command_id not in committed and ref == gen and reason == "OK"
                    and sent[command_id][0] == key, f"Unverified relay commit {command_id}")
            committed[command_id] = tick
        else:
            require(kind == "COMMIT" and not key, "Unsigned relay movement")
    return committed


def controls(path, arm, frames, epochs, report):
    sent = {}
    for seat, name in [(i, f"p{i}") for i in SEATS] + [(1, "p1-return")]:
        try:
            gen, commands = peer_check(path/(name+".log"), arm, seat, frames, epochs,
                                       returning=name == "p1-return")
        except ValueError as exc:
            raise ValueError(f"{name}: {exc}") from exc
        sent.update({(seat, gen, seq): value for seq, value in commands.items()})
    committed = relay(path, sent)
    polls = flight.mailbox(path, report)
    last, held = {}, []
    driver = 2 if arm in ("left", "right") else 1
    receipts = {gen: set() for _, gen, _ in sent}
    for t, f in frames.items():
        epoch = epochs[0] if t < report["failover"] else (
            epochs[1] if t < report["return_tick"] else epochs[2])
        for i in SEATS:
            gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
            key = int(f["KEYS"][i-1])
            poll = polls.get((t, i))
            # Primary keyboard polling continues even after delegation. A
            # receipt there proves delivery, not permission to steer.
            required = (i != 1 and t >= 18) or (i == 1 and (18 <= t <= DROP or t >= BACK+12))
            if required or seq or (poll and (poll[1] or poll[2])):
                require(poll, f"Missing fresh P{i} poll at {t}")
                raw_seq, raw_gen, raw_key = poll
                cid = i, raw_gen, raw_seq
                require(raw_gen and raw_gen == epoch[i-1] and committed.get(cid, t) < t
                        and raw_seq >= last.get(cid[:2], 0) and sent[cid][0] == raw_key
                        and 0 < t-sent[cid][1] <= 9, f"Unbound P{i} poll at {t}")
                last[cid[:2]] = raw_seq
            applied = i == 1 or (i == 2 and t >= report["failover"])
            if seq or key or (required and applied):
                require(applied and seq and poll == (seq, gen, key), f"Wrong P{i} sample at {t}")
                receipts[gen].add(seq)
            if key:
                require(i == driver, f"Unexpected P{i} input at {t}")
                held.append(t)
    report["held"] = [held[0], held[-1]] if held else None
    report["distinct_samples_by_generation"] = {g: len(seqs) for g, seqs in receipts.items()}
    if arm == "neutral":
        require(not held, "Non-neutral reference")
    else:
        start, end = (START, START+HOLD) if driver == 2 else (84, 102)
        require(held and start < held[0] <= start+6 and end <= held[-1] < end+6
                and held == list(range(held[0], held[-1]+1)), "Missing sustained input or release")
        if driver == 2:
            require(held[0] < report["return_tick"] <= held[-1]-6, "No pulse across P1 return")


def native(path, frames, report):
    # shell_flight.native checks the retail handoff, v32, one native clock
    # and axis tests against column zero. Project only the elected pilot's
    # mask for that check; all wire, sample and mailbox checks use original rows.
    routed = {t: dict(f, KEYS=[f["KEYS"][1 if t >= report["failover"] else 0]])
              for t, f in frames.items()}
    flight.native(path, routed, report)
    require(report["outcome"] == "budget" and len(report["visits"]) == 1
            and not report["deaths"] and not report["controller35"], "Interrupted native ride")
    if any(int(f["KEYS"][1]) for f in frames.values()):
        # A long enough response before the reconnect alone can satisfy
        # shell_flight's aggregate axis count. Check both sides of the return.
        first, last = report["held"]
        back = report["return_tick"]
        edges = report["horizontal_edges"]
        require(any(first <= t < back and value for t, value in edges)
                and not any(first <= t < last-2 and not value for t, value in edges)
                and any(last-2 <= t <= END and not value for t, value in edges),
                "Shell axis did not persist across return and release")


def inspect(folder):
    folder = Path(folder)
    errors, reports, frames, steering = {}, {}, {}, {}
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        require(isinstance(plan, dict) and plan.get("mode") == "direct-resume"
                and plan.get("level") == MAP and plan.get("sna") == flight.SHA
                and plan.get("ticks") == END and re.fullmatch("[0-9a-f]{64}", plan.get("host", "")),
                "Wrong diagnostic, retail layout, host or budget")
    except (ValueError, TypeError, OSError) as exc:
        errors["route"] = str(exc)
    for arm in ARMS:
        path = folder/arm
        report = reports[arm] = {}
        try:
            data = flight.host_frames(path)
            report["ticks"] = len(data)
            require(len(data) == END, "Wrong flight budget")
            epochs = ownership(path, arm, data, report)
            vehicle(data, report)
            controls(path, arm, data, epochs, report)
            native(path, data, report)
            frames[arm] = data
        except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
            errors[arm] = str(exc)
    if "neutral" in frames:
        for arm in ARMS[1:]:
            if arm not in frames:
                continue
            try:
                m = flight.comparison(frames["neutral"], frames[arm], reports[arm]["held"])
                steering[arm] = m
                require(m["pre_gap"] <= .02, "Diverged before input")
                if arm in ("resume", "replacement"):
                    require(m["max_gap"] <= .05, "P1 stole steering")
                else:
                    require(abs(m["cross_track"]) >= .15 and m["response_ticks"] >= 6
                            and m["turning_steps"] >= 6 and m["peak_lateral_step"] <= .25,
                            "No sustained P2 lateral response")
            except ValueError as exc:
                errors[arm] = str(exc)
    if math.prod(steering.get(k, {}).get("cross_track", 0) for k in ("left", "right")) >= 0:
        errors["steering"] = "Missing opposing P2 responses"
    return dict(scope="direct Astro_10 P1 loss and retained P2 pilot", arms=reports,
                steering=steering, errors=errors, passed=not errors)


def audit(folder):
    result = inspect(folder)
    require(result["passed"], json.dumps(result["errors"]))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", type=Path)
    cli.add_argument("--diagnose", action="store_true", help="Report failures without a nonzero exit")
    args = cli.parse_args()
    result = inspect(args.capture if args.capture else record())
    print(json.dumps(result, indent=2))
    if not result["passed"] and not args.diagnose:
        raise SystemExit(1)
