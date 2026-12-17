"""Offline proof of P1 survivor mobility and, independently, native C2 entry.

python -B -m qa.razor_survivor FOLDER [--host-sha256 EXPECTED] [--require both|mobility|c2]

One direct four-peer razor_live flight-policy recording. No replay into an
engine, no synthetic rows, no claim about completing the movie or the fight.
"""
import argparse
from collections import Counter, namedtuple
import json
import math
from pathlib import Path, PureWindowsPath
import re
import sys

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from campaign.compile_events import require
from qa import razor_flight as flight, razor_intermission as ri, razor_live as live
from qa.opening_holds import unique_fields


BITS, HIDDEN = 0xa000, 2
BIT = "eProc_ChangeOneCustomBit"
SPO = "eProc_ActChangeSpoFlag"
P92 = "eProc_PlayerIsDeadWithPlacement"
CHANGE = "eProc_ChangeMyComport"
P69 = (1, CHANGE, -1)
EXECUTE = "eMetaAction_ExecuteAction"
WAIT = (1, "eMetaAction_FrozenWait", -1)
GROUND = (1, "eCond_CollideWithGround", 1)
READ = "eProc_ReadAnalogJoystick"
Return = namedtuple("Return", "death back receipts death_line commit_line safe")


def provenance(folder, expected):
    """Bind the host's two original names even when the folder was archived."""
    plan = json.loads((folder/"route.json").read_bytes(), object_pairs_hook=unique_fields)
    require(isinstance(plan, dict) and set(plan) == {
        "level", "frames", "players", "pilot", "host_sha256", "rules_sha256"}
        and type(plan["players"]) is int and plan["pilot"] in live.FLIGHT_PILOTS
        and re.fullmatch("[0-9a-f]{64}", plan["host_sha256"])
        and (expected is None or expected == plan["host_sha256"]), "wrong flight policy or host")
    require(not any(p.is_symlink() or p.is_dir() for p in folder.iterdir())
            and set(folder.glob("peer-*.log")) == {folder/f"peer-{i}.log" for i in live.SEATS},
            "redirected, nested or mixed capture")
    trace = live.one_file(folder, "*.trace")
    world = live.one_file(folder, "*.world.log")
    for suffix in (".trace.ai", ".heading.log", ".life.log", ".interaction.log"):
        require(live.one_file(folder, "*"+suffix) == trace.with_suffix(suffix),
                f"wrong trace companion {suffix}")
    require(set(folder.glob("*intermission*.log")) == {folder/"intermission.log"}
            and not any(folder.glob("*.osri1")), "missing or ambiguous OSRI1")
    log = (folder/"host.log").read_bytes()
    rows = log.decode("utf-8").splitlines()
    root = PureWindowsPath(rows[-1][len("Recorded host world "):]).parent
    require(log.endswith(b"\n") and root.is_absolute() and re.fullmatch("READY [1-9][0-9]{0,4}", rows[1])
            and int(rows[1].split()[1]) <= 65535 and rows == [
                "Waiting for 4 active player(s) on 127.0.0.1", rows[1], "Starting Rhop_10",
                f"Recording Rhop_10 in {root/trace.name}", "CAMPAIGN 1 Rhop_10 1",
                *([] if (folder/"wipe.txt").exists() else ["Session complete"]),
                f"Recorded host world {root/world.name}"], "unpaired host launch or world")
    # Checks reviewed rules, fresh visit, intro, budgets/WIPE, ordered snapshots,
    # roster/owners, all four sockets, exact INPUTT policy and shot isolation.
    r = flight.recording(folder)
    vehicles = sum(f.vehicle is not None for f in r.frames.values())
    require(r.plan == plan and all(p.vehicles == vehicles for p in r.peers),
            "route or VEHICLE delivery mismatch")
    return r


def on_foot(r, stop):
    """[5007, stop): exclude all movie, ride, queued-main and wipe samples."""
    require(5012 < stop <= r.last+1 and not any(t < stop for t, *_ in r.ride)
            and not any(t < stop for t, *_ in flight.mounted_flags(r))
            and not any(t < stop for t, *_ in flight.calls(r, "eProc_SetMainActor"))
            and not any(5012 < t < stop and uid in (51, 55) for t, uid in r.ops)
            and not any(t < stop and e.id in (51, 55) for t, rows in r.edges.items() for e in rows)
            and not any(x["frame"] < stop and x["actor"] in (1, 18, 20, 24, 49, 51)
                        for x in r.visit["removed"]+r.visit["retired"]),
            "early controller, mount, main change or cast removal")
    require(not any(s.split()[0] in ("VACANT", "UNOWNED", "WIPE") and int(s.split()[1]) < stop
                    for s in r.ledger), "unbound life or wipe before C2")
    require([s for s in r.ledger if s.startswith("PAUSE ") and int(s.split()[1]) < stop]
            == flight.INTRO, "unexpected life hold before C2")
    for t in range(5007, stop):
        f = r.frames[t]
        require(not r.scenes[t] and r.living[t] and f.vehicle in (None, flight.ZERO)
                and all(map(math.isfinite, f.xyz)), f"not live on foot at {t}")


def peer_rows(r):
    # Peer.input has already replayed the entire INPUTT, including the angle.
    # Its sent cache retains only (source, mask). Recover the exact third field
    # needed to join that same packet to the engine, plus P1's own countdown.
    axes, seconds = {}, {}
    with (r.folder/"peer-1.log").open("rb") as stream:
        for line in stream:
            if line.startswith(b"INPUTT "):
                seq, mask, source, heading = map(int, line.split()[1:])
                require(seq == len(axes)+1 and r.peers[0].sent[seq] == (source, mask),
                        "unpaired P1 command")
                axes[seq] = heading
            elif line.startswith(b"LIFE "):
                t, dead, left = map(int, line.split()[1:])
                require(t == len(seconds)+1 and dead == r.frames[t].dead, "unpaired P1 countdown")
                seconds[t] = left
    require(len(seconds) == r.last and len(axes) == len(r.peers[0].sent), "short P1 transcript")
    return axes, seconds


def life(r, stop):
    samples, deaths, recovered, receipts = {}, [], [], []
    previous = 0
    for i, row in enumerate(r.ledger):
        name, *args = row.split()
        if name not in ("DEATH", "LIFE", "RECOVER") and not name.startswith("RAZOR"):
            continue
        t, *values = map(int, args)
        require(row == " ".join([name, str(t), *map(str, values)]) and previous <= t <= r.last
                and t > 0 and all(0 <= n < 2**32 for n in values), f"bad life receipt: {row}")
        previous = t
        if name.startswith("RAZOR"):
            require(t < stop and (name, len(values)) in (("RAZOR_M7", 4), ("RAZOR_RETURN", 6)),
                    f"late or malformed Razor receipt: {row}")
            receipts.append((i, name, t, values))
        elif name == "LIFE":
            dead, seconds, ground, safe, action = values
            require(t not in samples and dead == r.frames[t].dead and seconds <= 10
                    and ground <= 15 and not safe & ~ground and action <= 4, f"bad LIFE at {t}")
            samples[t] = (i, dead, seconds, ground, safe, action)
        elif name == "DEATH":
            mask, = values
            if t+1 < stop:
                require(mask in (1, 2, 4, 8), f"non-individual DEATH at {t}")
                if mask == 1:
                    deaths.append((i, t+1))
        else:
            seat, intel, saved, pose = values
            if seat == 1 and t < stop:
                require(intel == 45 and saved == pose == 106, "wrong P1 recovery behavior or clip")
                recovered.append((i, t))
    require(len(deaths) == 1 and recovered, "need one individual on-foot P1 death and recovery")
    (di, death), = deaths
    ci, back = recovered[-1]
    # A periodic preflight RECOVER can precede the commit on a multiple of 60.
    require(back == death+600 and recovered in ([(ci, back)], [(ci-1, back), (ci, back)])
            and (len(recovered) == 1 or back % 60 == 0), "ambiguous or mistimed survivor return")
    require(all(t in samples for t in range(60, stop, 60)) and
            samples[death][0] == di+1 and samples[death][1] & 1 and samples[death][-1] == 1
            and samples[back][-1] == 2 and samples[back][4] & ~samples[back][1] & 14
            and all((mask != 1 or seconds == (back-t+59)//60) and (mask or not seconds)
                    for t, (_, mask, seconds, *_) in samples.items() if death <= t <= back),
            "missing death, periodic LIFE or successful survivor commit")
    block = r.ledger[ci+1:samples[back][0]]
    if block and re.fullmatch(fr"OLD_HIT {back} [1-9][0-9]*", block[0]):
        block = block[1:]
    require(block and re.fullmatch(fr"OLD_CONTACT {back} [0-9]+", block[0])
            and all(s.startswith("RAZOR_RETURN ") for s in block[1:]), "missing old-contact discard")
    return Return(death, back, receipts, di, samples[back][0], samples[back][4])


def masks(event, m7):
    receipts = event.receipts
    require(len(receipts) == 2, "need one RAZOR_M7 and one RAZOR_RETURN")
    (i, a, t, first), (j, b, u, second) = receipts
    require((a, t, b, u) == ("RAZOR_M7", m7, "RAZOR_RETURN", event.back)
            and i < event.death_line < j == event.commit_line-1 and first[:2] == second[:2] == [1, 1],
            "wrong Razor order, step, owner or lease")
    before, spo = first[2:]
    held, flags, after, final = second[2:]
    # Unrelated bits may change during death, never during the selective clear.
    require(not before & BITS and held & BITS == BITS and after == held ^ BITS
            and flags & HIDDEN and final == flags ^ (HIDDEN & ~spo), "wrong death-owned flag delta")
    return dict(owner=1, lease=1, custom_xor=held ^ after, spo_xor=flags ^ final,
                previously_hidden=bool(spo & HIDDEN))


def support(r, back, safe):
    """Corroborate oso_last_support's stationary point or recent traversed floor."""
    f = r.frames[back]
    for seat in (2, 3, 4):
        if not safe & (1 << (seat-1)) or seat not in r.living[back]:
            continue
        idx = slice(3*(seat-2), 3*(seat-1))
        now = newer = f.guests[idx]
        stationary = 1
        for age in range(1, 90):
            old = r.frames[back-age]
            pos = old.guests[idx]
            if (old.health[seat-1] != f.health[seat-1] or seat not in r.living[back-age]
                    or math.dist(pos, newer) > 1.00001):
                break
            newer = pos
            xy, dz = math.dist(pos[:2], now[:2]), abs(pos[2]-now[2])
            if stationary == age and xy <= .05001 and dz <= .05001:
                stationary += 1
            if age >= 3 and .99999 <= xy <= 2.00001 and dz < .15001:
                if math.dist(pos, f.xyz) < 1e-4:
                    return seat, back-age
                stationary = 0  # native search stops at this first moving candidate
                break
        if stationary >= 12 and math.dist(now, f.xyz) < 1e-4:
            return seat, back
    raise ValueError("placement does not match safe survivor history")


def death_chain(r, stop, seconds, event):
    death, back = event.death, event.back
    state = [1, 1]
    terminal = []
    restored = False
    for t, axis, old, new in r.ray:
        if t >= stop:
            break
        if t > back and not restored:
            state, restored = [2, 4], True  # silent life reset; no EDGE for this
        require(state[axis] == old, f"broken P1 behavior at {t}")
        state[axis] = new
        if not axis and new in (22, 44, 45):
            terminal.append((t, old, new))
    require(len(terminal) == 3, "missing or repeated P1 death arm")
    (zero, _, intel), (m7, a, b), (placed, c, d) = terminal
    require(5012 < zero < m7 < placed < death < back < stop
            and (intel, a, b, c, d) == (22, 22, 44, 44, 45)
            and [e for e in r.ray if zero <= e[0] <= back][-3:] ==
            [(zero, 1, 2, 1), (m7, 0, 22, 44), (placed, 0, 44, 45)]
            and r.frames[zero-1].health[0] > 0 and r.frames[m7-1].vehicle == flight.ZERO,
            "missing P1 I22/R1 -> I44 -> I45 or pre-death physical publication")
    ops = r.ops[m7, 1]
    writes = [(t, rule, op, v) for (t, uid), rows in r.ops.items() if uid == 1 and 5012 < t < stop
              for rule, op, v in rows if op.startswith("eProc_PlayerIsDead")
              or m7 <= t <= back and op in (BIT, "eProc_ChangeManyCustomBits", SPO)]
    require(writes == [(m7, 1, op, -1) for op in (BIT, BIT, SPO)]+[(death, 1, P92, -1)]
            and P69 in r.ops[placed, 1], "wrong death writes, I45 dispatch or P92")
    i = ops.index((1, BIT, -1))
    require(ops[i:i+4] == [(1, op, -1) for op in (BIT, BIT, SPO, CHANGE+"AndMyReflex")],
            "interrupted M7")
    for t in range(5013, stop):
        f = r.frames[t]
        dead = death <= t < back
        # A living peer sees another dead seat's countdown (life_for_slot).
        require(bool(f.dead & 1) == dead and (not f.health[0]) == (zero <= t < back)
                and (not dead or seconds[t] == (back-t+59)//60 and not any(f.samples[:2]+f.keys[:1]))
                and (not m7 <= t < back or f.vehicle is None), f"wrong P1 death interval at {t}")
    f = r.frames[back]
    require(f.health[0] == f.limits[0] == 30 and abs(f.xyz[2]) < 10, "bad restored P1 HP or height")
    seat, tick = support(r, back, event.safe)
    return dict(zero_hp=zero, m7=m7, i45=placed, p92=death, returned=back,
                support_seat=seat, support_tick=tick)


def headings(r, lines, axes, back, stop):
    taps, counts = {}, Counter()
    previous = 0
    for row in lines:
        tag, stamp, slot, lease, level, mask, gen, seq, heading, x, y = row.split()
        t, seat = int(stamp), int(slot)
        require(tag == "HEADING1" and level == live.LEVEL and seat in live.SEATS
                and max(1, previous) <= t <= r.last, f"wrong heading visit at {t}")
        previous = t
        if seat != 1 or t >= stop:
            continue
        mask, gen, seq, heading = map(int, (mask, gen, seq, heading))
        f = r.frames[t]
        angle = (heading-1)*math.tau/65536
        axis = float(x), float(y)
        counts[t] += 1
        require(int(lease) == gen == 1 and f.keys[0] == mask and f.samples[:2] == (gen, seq)
                and axes.get(seq) == heading and 1 <= heading <= 65536
                and math.dist(axis, (math.cos(angle), math.sin(angle))) < 1e-5
                and counts[t] <= sum(op == READ and v == -1 for _, op, v in r.ops[t, 1]),
                f"unbound P1 heading at {t}")
        if back < t and mask & 15:
            require(mask & 15 == live.UP and r.peers[0].sent[seq][0] >= back
                    and (t not in taps or taps[t] == (seq, axis)), f"stale or conflicting axis at {t}")
            taps[t] = seq, axis  # repeated native reads never count as additional ticks
    return taps


def movement(r, back, stop, taps, out):
    """A contiguous, grounded UP run; UP is opposite the negotiated camera vector."""
    first = witness = None
    run, ground, physical, empty = [], 0, 0, 0
    peak = 0.
    for t in range(back, stop):
        f = r.frames[t]
        peak = max(peak, math.dist(f.xyz[:2], r.frames[back].xyz[:2]))
        if f.vehicle == flight.ZERO:
            first = first or t
            physical += 1
        ops = r.ops.get((t, 1), ())
        nothing = sum(op == "eCond_CollideWithNothing" and v == 1 for _, op, v in ops)
        empty += nothing
        if t <= back+1:
            continue  # never count placement or its first empty report
        fresh = GROUND in ops and not nothing
        ground += fresh
        prev = r.frames[t-1]
        dx, dy, dz = (a-b for a, b in zip(f.xyz, prev.xyz))
        step = math.hypot(dx, dy)
        if (witness or not fresh or t not in taps or prev.vehicle != flight.ZERO
                or f.vehicle != flight.ZERO or f.health[0] != prev.health[0] or abs(f.xyz[2]) >= 10
                or abs(dz) > .25 or not .01 <= step <= .35):
            run.clear()
            continue
        seq, (x, y) = taps[t]
        if -dx*x-dy*y < .5*step:
            run.clear()
            continue
        run.append(seq)
        if len(run) >= 12:
            distance = math.dist(f.xyz[:2], r.frames[t-12].xyz[:2])
            if distance >= 1 and len(set(run[-12:])) >= 3:
                witness = dict(first=t-11, last=t, net_xy=distance)
    out.update(first_physical=first, physical_ticks=physical, directional_heading_ticks=len(taps),
               ground_ticks=ground, collide_with_nothing_true=empty, max_xy_from_placement=peak,
               witness=witness)
    require(first in (back, back+1) and physical == stop-first, "missing sustained phase-zero VEHICLE")
    require(witness, "no sustained fresh ground and aligned P1 displacement under sampled input")


def gate(r, entry, third, start, out):
    """Use only the first test *inside* I24; earlier Lesser calls are unrelated."""
    rule = ri.RETURN_SITE[r.returns[third].phase][0]
    execute = (rule, EXECUTE, -1)
    require(third < entry <= (start or r.last)
            and r.ops[third, 20][-4:] == [(rule, "eProc_SubHitPoints", -1),
                (rule, "eCond_Greater", 1), (rule, CHANGE+"Reflex", -1), execute]
            and all(execute in r.ops[t, 20] for t in range(third+1, entry)),
            "missing third-return R3 action")
    false = blocked = 0
    check = (1, "eCond_IsInComport", 0)
    for t in range(entry, (start or r.last)+1):
        ops = r.ops[t, 20]
        if t == entry:
            require(ops[:2] == [execute, (rule, CHANGE, -1)], "missing I24 change dispatch")
            ops = ops[2:]
        if t == start:
            require(ops == [(1, "eCond_Lesser", 1), check, WAIT], "missing true I24 gate -> wait")
        elif ops == [(1, "eCond_Lesser", 0)]:
            false += 1
        else:
            require(ops == [(1, "eCond_Lesser", 1), (1, "eCond_IsInComport", 1)],
                    f"unexplained I24 dispatch at {t}")
            blocked += 1
    out.update(false_comparisons=false, blocked_by_behavior=blocked)


def activation(r, start, play, marks):
    require(play == start+1 and marks.get("wait") == marks.get("controller_on") ==
            marks.get("start") == start and marks.get("speaker_on") == marks.get("play") == play,
            "unpaired OSRI1 wait, activation or playback")
    require(r.frames[start-1].vehicle == flight.ZERO and
            all(r.frames[t].vehicle is None and 1 in r.living[t] for t in (start, play))
            and [s for s in r.ledger if s.startswith("PAUSE ") and int(s.split()[1]) <= play]
            == flight.INTRO+[f"PAUSE {start} 1 0"], "missing physical-to-C2 hold")
    require(r.ops[start, 18] == [(1, "eProc_ActivateObject", -1), (1, "eProc_DesactivateObject", -1)]
            and r.ops[start, 51][-1:] == [(4, CHANGE, -1)] and r.ops[play, 51][-1:] == [P69]
            and r.ops[play, 20] == [WAIT], "missing gate or controller dispatch")
    order = []
    for row in r.calls:
        _, stamp, actor, _, op, _ = row.split()
        if int(stamp) == start and (actor, op) in (
                ("20", WAIT[1]), ("18", "eProc_ActivateObject"), ("51", CHANGE)):
            order.append(actor)
    require(order == ["20", "18", "51"], "wrong AI wait/activation/start order")


def c2(r, h, start, out):
    """Proof ends at playback, even when the recording ends before handback."""
    responses = ri.rebounds(r, h)
    entry, play = h["phase24"], h["playback"]
    out.update(returns=[x["frame"] for x in responses], phase24=entry)
    require(len(responses) == 3 and entry, "missing three verified rebounds and I24")
    gate(r, entry, max(r.returns), start, out)
    end = play or r.last
    if ri.tagged_movie(r.visit):
        tags = [(t, k[1:], r.visit["automatic"][line]) for line, t, k in r.visit["rows"]
                if line in r.visit["automatic"] and r.visit["automatic"][line][1] == 51]
        token = tags[0][2][2]
        require(play and tags[0] == (play, (51, 15, 39, 0, 6, 4), ("SCENE", 51, token))
                and 1 < token <= 0xffffffff and not any(r.frames[play].keys+r.frames[play].samples),
                "wrong shared #51 opening")
        # Open-ended bound for movie_token on the observed prefix only.
        h["movie"] = dict(play=play, board=r.last+1, token=token)
    require(not any(e.id == 55 for t, edges in r.edges.items() if t <= end for e in edges),
            "early ending controller")
    scales = [s for s in ri.lines(r.folder/"scaling.log") if int(s.split()[2]) <= end
              and s.split()[3] == "20"]
    require(scales == ["SCALE Rhop_10 5013 20 Rhop SUN_Rhop_MK1 4 24 24 24 60 60 0 0"],
            "wrong shell scaling before playback")
    check = ri.Intermission(r, h, {})
    with (r.folder/"intermission.log").open("rb") as stream:
        for group in ri.groups(stream):
            t, actions, frame, shell, _, controller, c = group
            require(t <= r.last and frame.tick == t and frame.scene == r.scenes[t]
                    and [a for a in actions if isinstance(a, ri.Edge)] == r.edges.get(t, []),
                    f"OSRI1 clock, scene or EDGE mismatch at {t}")
            if t > end:
                continue
            check.sample(*group)
            if t >= entry:
                require((shell.intel, shell.reflex, c.hits) == (24, 2, 3)
                        and r.pools[t] == (54, 60), f"lost earned I24 at {t}")
            if 5012 < t < (start or end+1):
                require(controller.intel == 1 and not controller.flags & 7, f"early #51 at {t}")
            elif t in (start, play):
                require(controller.root == 1 and controller.flags & 7 == 6 and 51 in r.world[t]
                        and c.gate == 0, f"unpublished C2 controller at {t}")
    require(t == r.last, "short OSRI1")
    require(start and play, "no native #18 -> #51 start and playback")
    activation(r, start, play, check.marks)
    out.update(start=start, play=play, shared_token=r.scenes[play])


def audit(folder, *, host_sha256=None):
    folder = Path(folder)
    out = dict(capture=folder.name, diagnostic=True, receipts_verified=False, mobility_verified=False,
               c2_reached=False, verified=False, recovery={}, c2={}, missing={})
    errors = out["missing"]
    try:
        r = provenance(folder, host_sha256)
        h = ri.timeline(r)
        start = next((t for t, a, b in h["controller"] if (a, b) == (1, 6)), None)
        stop = start or r.last+1
        on_foot(r, stop)
        out.update(shared_ticks=r.last, pilot=r.plan["pilot"], host_sha256=r.plan["host_sha256"],
                   host_pinned=host_sha256 is not None, rules_sha256=r.plan["rules_sha256"])
    except flight.ERRORS as exc:
        errors["recording"] = str(exc)
        return out
    info = out["recovery"]
    try:
        axes, seconds = peer_rows(r)
        event = life(r, stop)
        info.update(death_chain(r, stop, seconds, event))
        try:
            info["flags"] = masks(event, info["m7"])
            out["receipts_verified"] = True
        except flight.ERRORS as exc:
            errors["receipts"] = str(exc)
        taps = headings(r, ri.lines(r.trace.with_suffix(".heading.log")), axes, event.back, stop)
        movement(r, event.back, stop, taps, info)
        out["mobility_verified"] = out["receipts_verified"]
    except flight.ERRORS as exc:
        errors["mobility"] = str(exc)
    try:
        c2(r, h, start, out["c2"])
        out["c2_reached"] = True
    except flight.ERRORS as exc:
        errors["c2"] = str(exc)
    out["verified"] = out["mobility_verified"] and out["c2_reached"]
    return out


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--host-sha256", help="independently trusted recording host digest")
    cli.add_argument("--require", choices=("both", "mobility", "c2"), default="both")
    args = cli.parse_args(argv)
    out = audit(args.folder, host_sha256=args.host_sha256)
    print(json.dumps(out, indent=2))
    return int(not out[{"both": "verified", "mobility": "mobility_verified", "c2": "c2_reached"}[args.require]])


if __name__ == "__main__":
    sys.exit(main())
