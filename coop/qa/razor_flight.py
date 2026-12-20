"""Offline, single-visit Rhop_10 flight diagnostic (four direct razor_live seats).

python -B -m qa.razor_flight FOLDER [FOLDER ...]
python -B -m qa.razor_flight --require-default-loss FOLDER
python -B -m qa.razor_flight --require-input-audit FOLDER

Exit 0 requires the native second arena, installed pilot and either physical
release or a completed shared ride loss. No campaign or victory authority.
"""
import argparse
from collections import defaultdict, namedtuple
from contextlib import ExitStack
import json
import math
from pathlib import Path
import re
import struct
import sys
from types import SimpleNamespace

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from campaign.compile_events import parse_trace, require
from net.protocol import frame_key
from qa import razor_departure as departure
from qa import boss_evidence, razor_intermission as ri, razor_live as live, razor_victory as victory


ZERO = [b"0"] * 19
INTRO = ["PAUSE 3 1 0", "PAUSE 5007 0 0"]
Frame = namedtuple("Frame", "vehicle xyz guests health limits keys samples dead shell seconds lava energy",
                   defaults=[None, None, None])
ERRORS = (OSError, ValueError, KeyError, IndexError, TypeError, OverflowError)


class Peer(live.Peer):
    """Same greeting, input cadence and first-arena replay; VEHICLE is opt-in."""

    def check(self, tick, rows, frame):
        if self.flight:
            # The declared flight policy requires the exact subscription and
            # stateful command replay, including the first neutral interval.
            super().check(tick, rows, frame)
            return
        seat = self.seat
        generation, seq = map(int, frame[b"SAMPLES"][2*seat-2:2*seat])
        mask = int(frame[b"KEYS"][seat-1])
        if seq:
            require(generation == seat and seq >= self.last and seq in self.sent,
                    f"unmatched P{seat} sequence at {tick}")
            source, sent = self.sent[seq]
            require(source > 0 and 0 < tick-source <= 45 and mask == sent,
                    f"stale or different P{seat} input at {tick}")
            self.last = seq
        else:
            require(not mask, f"unsampled P{seat} input at {tick}")
        if mask & live.FIRE:
            self.fire.append(tick)
        for kind in live.SHARED:
            row = live.read_line(self.stream)
            expected = rows[kind].rstrip(b"\r\n")
            if kind == b"LIFE":
                expected = live.life_for_slot(rows[kind], seat).rstrip(b"\r\n")
            elif kind == b"OWNERS":
                expected = b"ACTIVE %d 15" % tick
            elif kind == b"SAMPLES":
                # The relay moves VEHICLE after OWNERS and before SAMPLE.
                if row.startswith(b"VEHICLE "):
                    require(row == rows.get(b"VEHICLE", b"").rstrip(b"\r\n"),
                            f"P{seat} VEHICLE mismatch at {tick}")
                    self.vehicles += 1
                    row = live.read_line(self.stream)
                expected = b"SAMPLE %d %d" % (tick, seq)
            require(row == expected, f"P{seat} disagrees at {tick} on {kind.decode()}")
        if tick % 3 == 0:
            row = live.read_line(self.stream)
            if seat == 1 and rows.get(b"VEHICLE", b"").split()[2:6] == b"24 17 22 2".split():
                # Legacy recordings allow a manual mounted intervention.
                seq = len(self.sent)+1
                _, _, keys, _, heading = row.split()
                keys, heading = int(keys), int(heading)
                require(0 <= keys <= 32767 and 1 <= heading <= 65536 and
                        row == b"INPUTT %d %d %d %d" % (seq, keys, tick, heading),
                        f"bad mounted INPUTT at {tick}")
                self.sent[seq] = tick, keys
            else:
                self.input(row, tick, frame)


def snapshots(r, stream):
    """Keep actual settled samples, including silence, on the WORLD clock."""
    rows = {}
    for raw in ri.published(stream, r.world):
        key = frame_key(raw)
        require(key, "malformed host snapshot")
        kind, t = key
        require(t == len(r.frames)+1 and kind not in rows and
                (b"STATE" in rows) == (kind in (b"PLATFORM", b"WORLD")),
                f"duplicate, mixed or out-of-order frame at {t}")
        rows[kind] = raw.split()[2:]
        if kind == b"WORLD":
            w, x, s = rows[kind], rows[b"EXTRA"], rows[b"STATE"]
            require(s[3] == b"1" and w[3] == b"0" and
                    (int(rows[b"LIFE"][0]) not in (0, 15) or rows[b"LIFE"][1:] == [b"0"]*4),
                    f"incomplete frame or inconsistent countdown at {t}")
            hp = tuple(map(int, w[:2]+[x[4], x[9]]))
            limits = tuple(map(int, rows[b"MAXHP"]+[x[5], x[10]]))
            r.living[t] = {i: i for i in live.SEATS if hp[i-1] and not int(rows[b"LIFE"][0]) & (1 << (i-1))}
            r.scenes[t] = int(rows[b"SCENE"][0])
            boss = r.world[t].get(20)
            if boss and boss[0] & 5 == 4:
                r.pools[t] = boss[1:]
            shells = [a.split(b",") for a in w[4:] if a.startswith(b"24,")]
            require(len(shells) <= 1 and not any(a.startswith(b"1,") for a in w[4:]),
                    f"duplicate main or #24 at {t}")
            shell = shells[0] if shells else None
            if shell:
                require(shell[1:3] == [b"obus", b"MIC_Obus_Comple"], f"wrong WORLD #24 at {t}")
            # frame_key rejects duplicate WORLD IDs. Retain the exact %.6g row
            # from the paired stream; a missing plate is never interpolated.
            lava = next((a for a in w[4:] if a.startswith(b"30,")), None)
            energy = next((a for a in w[4:] if a.startswith(b"25,")), None)
            r.frames[t] = Frame(rows.get(b"VEHICLE"), tuple(map(float, s[:3])),
                                tuple(map(float, s[4:]+x[1:4]+x[6:9])), hp, limits,
                                tuple(map(int, rows[b"KEYS"][:4])), tuple(map(int, rows[b"SAMPLES"])),
                                int(rows[b"LIFE"][0]), shell, tuple(map(int, rows[b"LIFE"][1:])), lava, energy)
            if getattr(r, "transfer", None):
                departure.world(r.transfer, t, rows, r.frames[t])
            rows = {}
        yield raw
    require(not rows, "unfinished WORLD")


def recording(folder, *, restart=False):
    # T50's recording() intentionally forbids ride pauses and all-dead tails.
    # Read those here and share its contact and native continuity verifiers.
    plan = json.loads((folder/"route.json").read_bytes())
    require(isinstance(plan, dict), "malformed route")
    pilot = plan.get("pilot", 1)
    require(plan["level"] == live.LEVEL and plan["players"] == 4 and type(pilot) is int and
            pilot in (1, 2, *live.OPENING_CYCLES) and type(plan["frames"]) is int and
            5500 <= plan["frames"] <= 216000 and plan["rules_sha256"] == live.digest(live.RULES)
            and re.fullmatch("[0-9a-f]{64}", plan["host_sha256"]), "unexpected razor_live route")
    trace = live.one_file(folder, "*.trace")
    raw = trace.read_bytes()
    visit, = parse_trace(raw)
    transfer = departure.files(folder, plan, visit, restart)
    require(raw.endswith(b"\n") and raw.splitlines()[0] == b"VISIT 1 Rhop_10" and
            not visit["applied"] and not visit["entries"] and not visit["releases"] and
            not any(x["actor"] in (1, 20, 24) for x in visit["removed"]+visit["retired"]),
            "wrong visit, rule or native removal")
    intro = [(t, key[2:], visit["automatic"].get(line)) for line, t, key in visit["rows"] if key[1] == 50]
    require(intro == [(1, (15, 39, 0, 1, 6), None), (3, (15, 39, 0, 6, 4), ("SCENE", 50, 1)),
                      (5007, (15, 39, 0, 4, 2), ("END_SCENE", 50, 1))] and
            any(t == 1 and k[1:] == (1, 0, 0, 1, 1, 14) for _, t, k in visit["rows"]),
            "wrong native intro")
    r = SimpleNamespace(folder=folder, trace=trace, visit=visit, transfer=transfer, plan=plan, frames={}, world={},
                        pools={}, living={}, positions={}, scenes={}, edges=defaultdict(list),
                        ops=defaultdict(list), calls=ri.lines(trace.with_suffix(".trace.ai")),
                        ledger=ri.lines(trace.with_suffix(".life.log")), ride=[], ray=[])
    with ExitStack() as stack:
        r.peers = [Peer(stack.enter_context((folder/f"peer-{i}.log").open("rb")), i, pilot)
                   for i in live.SEATS]
        stream = stack.enter_context(live.one_file(folder, "*.world.log").open("rb"))
        wire = live.paired(snapshots(r, stream), r.peers, r.positions)
        r.setup = boss_evidence.audit(visit, r.calls, wire)
        require(next(wire, None) is None, "data after boundary")
    r.last = last = len(r.frames)
    require(r.setup["paired"] == last <= plan["frames"] and r.setup["handoff"] == 5007 and
            r.setup["activation"] == r.setup["pool"] == 5012 and
            all(p.fire and min(p.fire) > 5012 for p in r.peers), "wrong startup, budget or opening fire")
    wipe = folder/"wipe.txt"
    if transfer:
        require(last == transfer.tick, "EXIT outside paired WORLD")
    elif visit["boundary"]:
        require(visit["boundary"] == dict(tick=last, event="WIPE", target=live.LEVEL, group=0)
                and ri.lines(wipe) == [str(last)], "unmatched WIPE")
    else:
        require(last == plan["frames"] and not wipe.exists(), "short capture or stale wipe")
    for _, t, key in visit["rows"]:
        _, actor, family, model, reflex, old, new = key
        require(1 <= t <= last, f"edge outside visit at {t}")
        if actor in ri.PROFILE or actor in (1, 24):
            profile = {1: (0, 0, 46, 16), 24: (17, 22, 21, 3)}.get(actor, ri.PROFILE.get(actor))
            require((family, model) == profile[:2] and reflex in (0, 1) and old != new and
                    1 <= min(old, new) <= max(old, new) <= profile[2+reflex], f"wrong #{actor} edge at {t}")
            if actor in (1, 24):
                (r.ray if actor == 1 else r.ride).append((t, reflex, old, new))
            else:
                r.edges[t].append(ri.Edge(actor, reflex, old, new, profile[2+reflex], 1))
    previous = 1
    for line in r.calls:
        level, stamp, uid, rule, op, result = line.split()
        t = int(stamp)
        require(level == live.LEVEL and previous <= t <= last, f"wrong AI clock at {t}")
        r.ops[t, int(uid)].append((int(rule), op, int(result)))
        previous = t
    r.combat = ri.lines(folder/"combat.log", True)
    r.impact = victory.impact_lines(trace, optional=True)
    r.shots = ri.lines(folder/"shot.log")
    previous = 0
    for row in r.shots:
        p = row.split()
        require(len(p) == 12 and p[0] == "SHOT" and p[3] in ("ALLOC", "MARK", "EXPIRE", "RELEASE"),
                "malformed SHOT")
        if p[1] == "Menu" and not previous:
            continue
        require(p[1] == live.LEVEL and max(1, previous) <= int(p[2]) <= last, "wrong SHOT clock")
        previous = int(p[2])
    # Also covers razor_intermission's mounted recording path.
    if restart:
        # A FIRE command need not allocate an actor. Report actual launches
        # separately; razor_restart also checks native pad use and the retry.
        require(pilot == 4 and visit["boundary"] and
                all(any(5012 < t < 5082 for t in p.fire) for p in r.peers),
                "missing four-seat restart opening")
        r.isolation = live.isolated_launches(r.visit, r.shots)
        require(all(r.isolation["launches"][:3]), "missing P1/P2/P3 launch")
    elif pilot in (4, *live.FLIGHT_PILOTS):
        live.verify_isolation(r.visit, r.shots)
    return r


def continuity(r, out, sidecar):
    """P61 D110 is integer: /e110 with 2 advances the plan; only 1 can finish."""
    check = ri.Intermission(r, out["observed"], out.setdefault("native", {}))
    advances = out["observed"]["plan_advances"] = []
    with Path(sidecar).open("rb") as stream:
        for group in ri.groups(stream):
            t, actions, *_, c = group
            require(t <= r.last, f"extra OSRI1 frame {t}")
            require(not any(isinstance(a, ri.Event) and a.op == "ACTIVATE" and a.target == 55
                            for a in actions), f"ending activation at {t}")
            if check.off or c.finish == 2 or c.signal == 110:
                ri.check_plan(r, t, c, advances)
            check.sample(*group)
            if "start" in check.marks:
                for body in group[3:6]:
                    require((body.id in r.world[t]) == (body.root == 1),
                            f"missing or stale WORLD #{body.id} at {t}")
    require(t == r.last, f"OSRI1 ends at {t}, WORLD at {r.last}")
    check.finish()
    check.round_trip(advances)


def native(r, out, sidecar, *, shared_required=False):
    h = out["observed"]
    pauses = [s for s in r.ledger if s.startswith("PAUSE ")]
    require(pauses[:2] == INTRO, "wrong intro LIFE pause history")
    out["verified_returns"] = ri.rebounds(r, h)
    out["first_arena_verified"] = len(out["verified_returns"]) == 3 and bool(h["phase24"])
    require(not any(e.id == 55 for edges in r.edges.values() for e in edges),
            "ending controller in flight diagnostic")
    require(not r.death or all(t <= r.death for t, uid in r.ops) and
            all(t <= r.death for _, t, _ in r.visit["rows"]), "native action during wiped display")
    require(not r.death or all(t < r.death for t in r.hits), "combat in wipe")
    ri.check_timeline(r, h, r.death, shared_required=shared_required)
    if sidecar is None:
        files = set(r.folder.glob("*intermission*.log")) | set(r.folder.glob("*.osri1"))
        require(len(files) == 1, "missing or ambiguous OSRI1")
        sidecar, = files
    continuity(r, out, sidecar)
    out["native_second_arena"] = out["intermission_verified"] = True


def mounted_flags(r):
    changes, tick = [], 1
    for line in ri.lines(r.trace.with_suffix(".interaction.log")):
        p = line.split()
        if p[0] == "LEVEL":
            require(p == ["LEVEL", str(tick), str(tick), live.LEVEL], f"interaction clock at {tick}")
            tick += 1
        elif p[0] == "BOOL":
            require(len(p) == 7 and p[1] == str(tick) and p[2].startswith("Rhop_10:"),
                    f"wrong BOOL visit at {tick}")
            if p[2].startswith("Rhop_10:24:") and int(p[3]) == 32:
                require(p[2] == "Rhop_10:24:obus:MIC_Obus_Comple" and p[6] == "0",
                        f"wrong #24 mounted BOOL at {tick}")
                changes.append((tick, int(p[4]), int(p[5])))
    require(tick == r.last+1, "short interaction log")
    return changes


def calls(r, name):
    return [(t, uid, rule, op, result) for (t, uid), ops in r.ops.items()
            for rule, op, result in ops if op.startswith(name)]


def boarding(r, start, ready, out):
    """Trace and typed d32 observations. These do not identify a main queue."""
    phases = [(t, a, b) for t, axis, a, b in r.ride if not axis]
    if phases and phases[0][1:] == (1, 21):
        require(phases[0][0] >= start, "early #24 I21")
        phases.pop(0)
        initial = 21
    else:
        initial = 1
    require(phases and phases[0][1:] == (initial, 13) and phases[0][0] >= start,
            "no linked #24 I1/21->13 mount")
    queue = phases.pop(0)[0]
    reflex = [(t, a, b) for t, axis, a, b in r.ride if axis]
    require(reflex and reflex[0] == (queue, 1, 3) and
            all(t >= (phases[0][0] if phases else r.last+1) for t, _, _ in reflex[1:]),
            "missing launch R3 or changed mounted reflex")
    flags = mounted_flags(r)
    require(flags[:1] == [(queue, 0, 1)], "missing #24 mounted flag")
    stop = phases[0][0] if phases else getattr(r, "ending_start", r.last+1)
    require(max(queue+1, ready) < stop, "no mounted overlap with native I8")
    require(all(t >= stop for t, _, _ in flags[1:]), "mounted flag changed during flight")
    out.update(board=queue, installed=queue+1, last_flight=stop-1)
    return phases, flags, 2 if initial == 1 else 1


def main_queue(r, out, phases, flags, rule):
    swaps = calls(r, "eProc_SetMainActor")
    queue = out["board"]
    require(swaps[:1] == [(queue, 24, rule, "eProc_SetMainActor", -1)] and
            all(t > out["last_flight"] for t, *_ in swaps[1:]), "missing or wrong #24 main queue")
    out["queued"] = queue
    return phases, flags, swaps


def branch(r, start, ready, out):
    """Strict entry point also used by the intermission WIPE check."""
    return main_queue(r, out, *boarding(r, start, ready, out))


def guest_damage(r):
    """Direct-start P2: bind each three-point step to its actor and the settled wire."""
    hits = [(t, r.frames[t-1].health[1], r.frames[t].health[1])
            for t in range(2, r.death) if r.frames[t-1].health[1] != r.frames[t].health[1]]
    require([(a, b) for _, a, b in hits] == [(12, 9), (9, 6), (6, 3), (3, 0)]
            and hits[0][0] > 5012, "wrong P2 damage history")
    zero = hits[-1][0]
    actor = "65537 rayman YLT_RaymanModel"
    # Two same-step HURTs (3->0, 12->0), just one settled HP transition.
    hurt = [s for s in ri.lines(r.folder/"hurt.log") if s.split()[3] == "2"]
    require(hurt == [f"HURT Rhop_10 {t} 2 {a} {b} {actor}" for t, a, b in hits+[(zero, 12, 0)]],
            "unpaired P2 HURT")
    incoming = [s for s in ri.lines(r.folder/"incoming.log") if s.split()[3] == "2"]
    for t, _, _ in hits:
        require([s for s in incoming if int(s.split()[2]) == t] ==
                [f"INCOMING Rhop_10 {t} 2 100 20 Rhop SUN_Rhop_MK1 0 0 1"]*3 +
                [f"INCOMING Rhop_10 {t} 2 255 {actor} 2 1 1"], f"wrong P2 contact at {t}")
    require(not any(int(s.split()[2]) > zero for s in incoming), "contact after P2 zero")
    return zero


def death_views(seat, zero, m7, placed, death):
    """Loaded PC presentation sites, including both rules on transition ticks."""
    for t in range(zero, death+1):
        if t <= m7:
            for site in ((0, 5, 127) if t < m7 else (0, 5)):
                yield f"DEATH_VIEW {t} {seat} 22 {site}"
        if m7 <= t <= placed:
            for site in ((7, 66) if t < placed else (7,)):
                yield f"DEATH_VIEW {t} {seat} 44 {site}"
        if placed <= t:
            for site in (0, 21):
                yield f"DEATH_VIEW {t} {seat} 45 {site}"


def casualty(r, start, chain):
    """Only the witnessed P1 return -> P2 zero -> paused casualty -> wipe route.

    Guest clones have no AI watch. Match the complete terminal-site sequence
    and durations to the independently watched, recovered Ray in this visit.
    """
    require(r.plan.get("pilot") == live.REARM and r.death and r.visit["boundary"],
            "unsupported casualty route")
    zero = guest_damage(r)
    ray = [chain[k] for k in ("zero_hp", "m7", "i45", "p92")]
    delta = zero-ray[0]
    guest = [t+delta for t in ray]
    _, m7, placed, dead = guest
    # Observed direct-run intervals, not a conversion from retail milliseconds.
    require((m7-zero, placed-m7, dead-placed) == (104, 340, 62)
            and chain["returned"] < zero and dead < start < dead+600
            and start < r.death, "wrong P2 casualty timing")
    require([s for s in r.ledger if s.startswith("DEATH_VIEW ")] ==
            [*death_views(1, *ray), *death_views(2, *guest)], "wrong P1/P2 death views")
    require([s for s in r.ledger if s.startswith("DEATH ")] ==
            [f"DEATH {ray[-1]-1} 1", f"DEATH {dead-1} 2", f"DEATH {r.death-1} 15"]
            and all(s.split()[2] == "1" and int(s.split()[1]) == chain["returned"]
                    for s in r.ledger if s.startswith("RECOVER ")), "wrong casualty receipts")
    i = r.ledger.index(f"DEATH {dead-1} 2")
    require(r.ledger[i-1] == f"DEATH_VIEW {dead} 2 45 21"
            and r.ledger[i+1].startswith(f"LIFE {dead} 2 10 ")
            and r.ledger[i+1].endswith(" 1"), "unpaired P2 death commit")
    require([s for s in r.ledger if s.startswith("PAUSE ")] == INTRO+[f"PAUSE {start} 1 0"]
            and not any(s.startswith(("VACANT ", "UNOWNED ", "WIPE ")) for s in r.ledger),
            "wrong casualty pause")
    before, after = r.frames[zero].guests[:3], r.frames[dead].guests[:3]
    # M58 parks both actors at their common initial point. P2's watch is
    # absent, so join the published move to P1's watched placement instead.
    require(before != after == r.frames[1].guests[:3] == r.frames[1].xyz == r.frames[ray[-1]].xyz
            and r.ops[ray[-1], 1][-4:] == [(1, "eProc_"+name, -1) for name in
                ("FixePositionPerso", "ChangePersoSighting", "ForcePersoAveragePosition",
                 "PlayerIsDeadWithPlacement")], "wrong P2 placement or reference dispatch")
    anchor = r.frames[start-1]
    require(not any(r.frames[start].keys) and r.frames[start].guests == anchor.guests
            and r.frames[start].health == anchor.health and r.frames[start].limits == anchor.limits,
            "wrong casualty staging")
    for t in range(1, r.death):
        f = r.frames[t]
        # New deaths start at 600. The first paused tick consumes no time.
        elapsed = min(t, start-1)-dead
        left = (600-elapsed+59)//60 if t >= dead else 0
        p1 = (chain["returned"]-t+59)//60 if ray[-1] <= t < chain["returned"] else 0
        require(f.dead == (2 if left else int(bool(p1))) and f.seconds == (p1, left, 0, 0)
                and f.limits[1] == 30 and all(0 < hp <= cap for hp, cap in zip(f.health[2:], f.limits[2:])),
                f"wrong casualty LIFE or survivor HP at {t}")
        if t >= zero:
            require(f.health[1] == 0 and f.guests[:3] == (before if t < dead else after)
                    and (t < dead or not any(f.samples[2:4]+f.keys[1:2]))
                    and (t >= start or f.vehicle == ZERO), f"wrong terminal P2 state at {t}")
    for row in r.ledger:
        if row.startswith("LIFE "):
            t, _, left, ground, _, action = map(int, row.split()[1:])
            if zero <= t < r.death:
                require((t == dead or t % 60 == 0) and left == r.frames[t].seconds[1]
                        and action == int(t >= dead) and not ground & 2,
                        f"wrong P2 life clock at {t}")
    return dict(seat=2, zero_hp=zero, i44=m7, i45=placed, dead=dead, pause=start,
                seconds=r.frames[start].seconds[1], survivor=chain)


def mount_prefix(r):
    return live.MOUNT if not getattr(r, "casualty", None) else b"24 17 22 2 1 1 12".split()


def staged_guests(r, play, first, stop):
    anchor = r.frames[play]
    dead = 2 if getattr(r, "casualty", None) else 0
    for t in range(first, stop):
        f = r.frames[t]
        require(f.dead == dead and not any(f.samples[2:]+f.keys[1:]) and f.health[1:] == anchor.health[1:]
                and f.limits[1:] == anchor.limits[1:] and math.dist(f.guests, anchor.guests) <= .02
                and guest_health(f, dead),
                f"staged guest drift/input at {t}")


def guest_health(f, dead):
    return all((hp == 0 < cap if dead & (1 << i) else 0 < hp <= cap)
               for i, (hp, cap) in enumerate(zip(f.health[1:], f.limits[1:]), 1))


def host_mount(r, events, out):
    """Validate the installed host image independently of peer opt-in and AI watch."""
    start = events["start"]
    args = boarding(r, events["reactivate"], events["ready"], out)
    first, last = out["installed"], out["last_flight"]
    require(r.frames[start-1].vehicle == ZERO,
            "no preboarding physical VEHICLE")
    require(all(f.vehicle is None or f.vehicle == ZERO and not r.scenes[t]
                for t, f in r.frames.items() if t < start) and
            all(r.frames[t].vehicle is None for t in range(start, first)), "early publication or release")
    paused = [s for s in r.ledger if s.startswith("PAUSE ")]
    require(paused[:3] == INTRO+[f"PAUSE {start} 1 0"], "missing C2 ride pause")
    # Mount copies #1 HP/max to #24 and aligns #1 with the visible body.
    # On the next tick the main is excluded from WORLD and supplies STATE.
    board = r.frames[first-1]
    body = board.shell
    require(body and int(body[3]) & 21 == 4 and
            tuple(map(int, body[4:6])) == (board.health[0], board.limits[0]) and
            math.dist(tuple(map(float, body[6:9])), board.xyz) < .05,
            f"missing or displaced #24 boarding body at {first-1}")
    staged_guests(r, start, start+1, last+1)
    motion = 0
    mount = mount_prefix(r)
    for t in range(first, last+1):
        f = r.frames[t]
        v = f.vehicle
        require(v and v[:7] == mount and not f.shell and
                tuple(map(float, v[7:10])) == f.xyz and f.limits[0] == int(v[-1]) and
                0 < f.health[0] <= f.limits[0] and 0 < int(v[-2]) <= int(v[-1]) <= 110,
                f"unpaired mounted #24 pilot/pose/HP at {t}")
        if t > first:
            motion += math.dist(f.xyz, r.frames[t-1].xyz)
    out.update(pilot=1, owner=1, passengers=int(mount[-1]), mounted_ticks=last-first+1, travel=motion,
               directional_ticks=sum(bool(r.frames[t].keys[0] & 15) for t in range(first, last+1)))
    return args


def axis_effects(t, ops, previous, vehicle):
    """P346's two thresholds in dispatch order, including diagonal turns."""
    absolute = (3, "eFunc_AbsoluteValue", -1)
    high, low = (3, "eCond_Greater", 1), (3, "eCond_Greater", 0)
    delta = (3, "eFunc_GetDeltaT", -1)
    require(ops[:2] in ([absolute, high], [absolute, low]), f"missing vertical test at {t}")
    pitch = ops[1] == high
    if pitch:
        require(ops[2:4] == [(3, "eProc_RotatePersoAroundXwithOffset", -1), delta],
                f"missing pitch rotation at {t}")
    i = 4 if pitch else 2
    require(ops[i:i+2] in ([absolute, high], [absolute, low]), f"missing horizontal test at {t}")
    turn = ops[i+1] == high
    if turn:
        require(ops[i+2:i+3] == [delta] and any(
                ops[j:j+2] == [(3, "eProc_RotatePersoAroundYwithOffset", -1),
                               (3, "eProc_RotatePersoAroundZwithOffset", -1)]
                for j in range(i+3, len(ops)-1)), f"missing bank/yaw rotation at {t}")
    if pitch or turn:
        require(previous and previous[:7] == live.MOUNT and
                tuple(map(int, previous[10:16])) != tuple(map(int, vehicle[10:16])),
                f"unchanged or missing mounted basis at {t}")
    return pitch, turn


def pilot(r, out, phases, flags, rule, *, shared=False, input_audit=False):
    args = main_queue(r, out, phases, flags, rule)
    neutral = applied = None
    first, last = out["installed"], out["last_flight"]
    watched = r.plan.get("pilot") in live.FLIGHT_PILOTS
    proof = None
    if input_audit:
        from qa.razor_pilot import Proof
        proof = Proof(r, out)
    pitch_ticks = turn_ticks = rotation_ticks = 0
    for t in range(first, last+1):
        f = r.frames[t]
        ops = r.ops.get((t, 24), [])
        analog = (3, "eProc_ReadAnalogJoystick", -1)
        require(ops.count(analog) == 1,
                f"missing or duplicate #24 I13r3 analog read at {t}")
        gen, seq = f.samples[:2]
        if not proof:
            require(gen == 1 and 0 < t-r.peers[0].sent[seq][0] <= 15, f"missing or stale pilot sample at {t}")
        i = ops.index(analog)+1
        if watched:
            pitch, turn = axis_effects(t, ops[i:], r.frames[t-1].vehicle, f.vehicle)
            pitch_ticks += pitch
            turn_ticks += turn
            rotation_ticks += pitch or turn
        if proof:
            enabled, rearmed = proof.step(t, pitch, turn, ops)
            if rearmed and neutral is None:
                neutral = t
            if not enabled:
                continue
        elif (seq != r.frames[t-1].samples[1] and not f.keys[0] and neutral is None
              and r.peers[0].sent[seq][0] >= first):
            neutral = t
        if f.keys[0]:
            require(neutral and t > neutral, f"pilot command before fresh neutral at {t}")
            # P346, then absolute vertical and (when vertical is zero)
            # horizontal threshold tests. Motion alone can be automatic.
            absolute = (3, "eFunc_AbsoluteValue", -1)
            high, low = (3, "eCond_Greater", 1), (3, "eCond_Greater", 0)
            vertical = (f.keys[0] & 3) in (1, 2) and ops[i:i+2] == [absolute, high]
            horizontal = (f.keys[0] & 12) in (4, 8) and ops[i:i+4] == [absolute, low, absolute, high]
            if applied is None and (vertical or horizontal):
                # Analog thresholds can lag the first digital command. The
                # corroborating sample itself must rotate the published basis.
                if shared and not watched:
                    axis_effects(t, ops[i:], r.frames[t-1].vehicle, f.vehicle)
                applied = t
    require(neutral and neutral < last and out["travel"] > .05, "no neutral rearm or mounted motion")
    out.update(neutral=neutral, directional_sample=applied)
    if watched:
        mounted = {t: r.frames[t].keys[0] for t in range(first, last+1)}
        out.update(pitch_ticks=pitch_ticks, turn_ticks=turn_ticks, rotation_ticks=rotation_ticks,
                   fire_ticks=sum(bool(k & live.FIRE) for k in mounted.values()),
                   **live.mounted_inputs(mounted))
    require(applied, "no applied directional pilot sample corroborated by #24 axis tests")
    if proof:
        proof.finish()
    return args


def lava_clamp(r, phases, hand):
    """PC #30 R1r1: a conservative subset of the two P200 writes (nodes 51,64).

    First arrested rise or second rising plate, I15 collision, I12 and
    a held I20 default loss. No #30 dispatch is logged on old hosts.
    """
    stop = phases[0][0]
    d = r.death
    require(phases == [(stop, 13, 15), (hand, 15, 12), (hand, 12, 20)]
            and hand-stop in (2, 53) and d and d > hand+2 and r.visit["boundary"]
            and not getattr(r, "casualty", None), "unsupported displaced #24 crash")
    edges = [(t, key[2:]) for _, t, key in r.visit["rows"] if key[1] == 30]
    moving = hand-stop == 53
    path = [(1, 2), (2, 3)] + ([(3, 5), (5, 4), (4, 2), (2, 3)] if moving else [])
    require([key for _, key in edges] == [(19, 26, 0, a, b) for a, b in path]
            and all(a[0] < b[0] for a, b in zip(edges, edges[1:])) and edges[-1][0] < stop
            and not any(x["actor"] == 30 for x in r.visit["removed"]+r.visit["retired"]),
            "missing or wrong #30 I3 rise")
    rise = edges[1][0]
    require(r.frames[rise-1].vehicle and r.frames[rise-1].vehicle[:7] == live.MOUNT
            and r.frames[stop-1].vehicle and r.frames[stop-1].vehicle[:7] == live.MOUNT,
            "unmounted #30 rise")
    turn = [op for op in r.ops.get((stop, 24), ()) if op[0] == 2]
    require(turn == [(2, "eCond_HitByCollider", 1), (2, "eFunc_GetColliderType", -1),
                     (2, "eCond_Equal", 0), (2, "eCond_Equal", 0), (2, "eFunc_GetTime", -1),
                     (2, "eProc_ChangeOneCustomBit", -1), (2, "eFunc_RandomReal", -1),
                     (2, "eProc_SetActionReturn", -1), (2, "eProc_ChangeMyComport", -1)],
            "missing #24 I13r2 plate stop")
    crash = r.ops.get((hand, 24), [])
    queue = (1, "eProc_SetMainActor", -1)
    require(queue in crash and (1, "eCond_HitByCollider", 1) in crash[:crash.index(queue)]
            and crash[crash.index(queue)-1:crash.index(queue)+2] ==
            [(1, "eProc_ActivateObject", -1), queue, (1, "eProc_FixePositionPerso", -1)],
            "missing #24 collision and Ray placement")
    wait = (1, "eMetaAction_FrozenWait", -1)
    require(r.ops.get((hand+1, 24)) == [wait, (1, "RAZOR_LOSS_WAIT", 500)]
            and all(r.ops.get((t, 24)) == [wait] for t in range(hand+2, d))
            and r.ops.get((d, 24)) == [wait, (1, "eFunc_GetHitPoints", -1),
                (1, "eCond_Greater", 1), (1, "eProc_PlayerIsDeadWithPlacement", -1),
                (1, "RAZOR_NULL_P92", 1)], "missing held #24 I20 lava loss")
    if moving:
        from qa.razor_lava import moving_clamp
        return moving_clamp(r, [t for t, _ in edges], stop, hand)

    def single(x):
        return struct.unpack("<f", struct.pack("<f", x))[0]

    # #30 I1 starts at WP Z=-464; I3 proposes +4/s at 60 Hz. The stop
    # tick includes the last increment. Require the complete paired rise.
    z = -464.
    for t in range(rise-1, hand+3):
        if rise <= t <= stop:
            z = single(z + 4/60)
        plate = b"30,placlave,FRH_Plaque_lave,46,124,124,-61.2676,224.231,%.6g" % z
        require(r.frames[t].lava == plate, f"wrong or absent #30 plate at {t}")

    # R1 tests shell.z + .3 + min(0, 2*bank.z) < plate.z. Use only
    # unambiguous immersion, with a conservative one-unit QA capture bound.
    prior, ray = r.frames[hand], r.frames[hand+1]
    require(.301 < z-prior.xyz[2] <= 1 and .301 < z-r.frames[hand-1].xyz[2] <= 1,
            "unproven #24 lava immersion")
    shell = b"24,obus,MIC_Obus_Comple,14,%d,%d,%.6g,%.6g,%.6g" % (
        prior.health[0], prior.limits[0], single(prior.xyz[0]), single(prior.xyz[1]), z)
    require(ray.shell == shell.split(b",") == r.frames[hand+2].shell
            and ray.xyz[2] == float("%.9g" % z) and ray.xyz == r.frames[hand+2].xyz
            and math.dist(prior.xyz[:2], ray.xyz[:2]) < 1,
            "wrong displaced #24 XY or paired lava heights")
    return dict(rise=rise, stop=stop, hand=hand, displaced=hand+1, z=z)


def exit_path(r, phases, flags):
    """Observable exit and displacement; a crash swap is not a physical release."""
    require(phases, "recording ends in flight; no handback or loss")
    route = [(a, b) for _, a, b in phases]
    landing = route in ([(13, 6), (6, 5)], [(13, 6), (6, 7)])
    if not landing:
        if route[-1] == (20, 19):
            route.pop()
        require(route in ([(13, 12), (12, 20)], [(13, 6), (6, 12), (12, 20)],
                          [(13, 15), (15, 12), (12, 20)]), "incomplete or unsupported #24 exit")
    hand = phases[len(route)-1][0]
    require(hand < r.last and flags[1:] == ([(hand, 1, 0)] if landing else []),
            "wrong mounted clear or incomplete handback")
    body = r.frames[hand+1].shell
    require(not any(r.frames[t].shell for t in range(phases[0][0], hand+1)) and
            body and int(body[3]) & 21 == 4,
            "no displaced #24 at next-step Ray handback")
    distance = math.dist(tuple(map(float, body[6:9])), r.frames[hand].xyz)
    # A falsified pre-clamp Z must not let the 53-step climb crash fall
    # through to the ordinary stationary-body comparison.
    moving = (r.plan.get("pilot") == live.CLIMB and route[0] == (13, 15)
              and hand-phases[0][0] == 53)
    if moving or not distance < .05:
        require(not landing and math.isfinite(distance), "no displaced #24 at next-step Ray handback")
        r.lava_clamp = lava_clamp(r, phases, hand)
    release = next((t for t in range(hand+1, r.last+1) if r.frames[t].vehicle == ZERO), None)
    require(all(r.frames[t].vehicle is None for t in range(phases[0][0], release or r.last+1)),
            "publication during automatic turn/crash/hold")
    return landing, hand, release


def default_placement(r, hand, death):
    """Distinguish the typed-null native placement from ordinary linked P92."""
    waits = calls(r, "RAZOR_LOSS_WAIT")
    matches = calls(r, "RAZOR_NULL_P92")
    if not matches:
        return None
    require(matches == [(death, 24, 1, "RAZOR_NULL_P92", 1)] and len(waits) == 1 and
            waits[0][0] in (hand, hand+1) and waits[0][0] < death and
            waits[0][1:] == (24, 1, "RAZOR_LOSS_WAIT", 500),
            "Unbound or rejected default P92")
    start = waits[0][0]
    if getattr(r, "casualty", None):
        wait = (1, "eMetaAction_FrozenWait", -1)
        pause = r.casualty["pause"]
        hp = r.frames[pause].health[0]
        require(hp > 2 and all(r.frames[t].health[0] == (hp if t <= hand else hp-2)
                              for t in range(pause, death))
                and [s for s in ri.lines(r.folder/"hurt.log") if int(s.split()[2]) >= pause] ==
                [f"HURT Rhop_10 {hand+1} 1 {hp} {hp-2} 1 rayman YLT_RaymanModel"],
                "wrong casualty crash HP history")
        require(start == hand+1 and r.ops[start, 24] == [wait, (1, "RAZOR_LOSS_WAIT", 500)]
                and all(r.ops[t, 24] == [wait] for t in range(start+1, death))
                and r.ops[death, 24] == [wait, (1, "eFunc_GetHitPoints", -1),
                    (1, "eCond_Greater", 1), (1, "eProc_PlayerIsDeadWithPlacement", -1),
                    (1, "RAZOR_NULL_P92", 1)], "broken casualty wait or positive-HP dispatch")
    for t, op, receipt in ((start, "eMetaAction_FrozenWait", "RAZOR_LOSS_WAIT"),
                           (death, "eProc_PlayerIsDeadWithPlacement", "RAZOR_NULL_P92")):
        ops = r.ops[t, 24]
        marker = next(i for i, (_, name, _) in enumerate(ops) if name == receipt)
        require(ops[:marker].count((1, op, -1)) == 1, f"Missing native call before {receipt}")
    return dict(wait=start, milliseconds=500, accepted=death)


def outcome(r, phases, flags, swaps, out):
    landing, hand, release = exit_path(r, phases, flags)
    require(swaps[1:] == [(hand, 24, 2 if landing else 1, "eProc_SetMainActor", -1)],
            "wrong Ray queue")
    out["ray_main"] = hand+1
    deaths = [x for x in calls(r, "eProc_PlayerIsDead") if x[0] >= out["queued"]]
    if landing:
        require(release and release >= hand+12 and not r.death and not deaths and not r.visit["boundary"]
                and f"PAUSE {release} 0 0" in r.ledger
                and all(r.frames[t].vehicle == ZERO for t in range(release, r.last+1)),
                "missing or premature physical release")
        anchor = r.frames[release-11]
        state = {}
        for t, axis, old, new in r.ray:
            if t < hand or t > release:
                continue
            require(t <= release-11, f"Ray phase changed during landing at {t}")
            state[axis] = new
        require(state == {0: 2, 1: 4}, "no post-dismount Ray I2/R4")
        for t in range(release-11, release+1):
            f = r.frames[t]
            require(math.dist(f.xyz, anchor.xyz) <= .05001 and f.health[0] == anchor.health[0] > 0,
                    f"unstable Ray return at {t}")
        require(any(all(r.frames[t].samples[2::2]) for t in range(release, r.last+1)),
                "no physical guest samples after release")
        out["release"] = release
    else:
        d = r.death
        require(not release and d and d > hand+1 and len(deaths) == 1 and
                deaths[0] in [(d, uid, 1, "eProc_PlayerIsDeadWithPlacement", -1) for uid in (1, 24)],
                "crash without unique delayed P92 or false physical release")
        if deaths[0][1] == 24:
            require(phases[-1][0] == hand and phases[-1][2] == 20 and r.frames[d-1].health[0] > 0 and
                    any((1, "eMetaAction_FrozenWait", -1) in r.ops.get((t, 24), ())
                        for t in range(hand, d)), "missing #24 I20 wait or positive-Ray branch")
            out["default_placement"] = default_placement(r, hand, d)
        else:
            ray = [(a, b) for t, axis, a, b in r.ray if hand < t <= d and not axis]
            require(ray[-1:] == [(44, 45)] and not r.frames[d-1].health[0],
                    "missing Ray I44->45 zero-HP branch")
            if phases[-1][2] == 19:
                disabled = phases[-1][0]
                require(hand < disabled < d and not r.frames[disabled].health[0],
                        "wrong #24 I20->19 zero-HP branch")
        require(r.visit["boundary"] and r.last == d+89, "missing or mistimed completed WIPE")
        out.update(loss=d, callback=deaths[0][1], wipe=r.last)
    return release


def movement(r, play, release):
    """Stationary XYZ doesn't prove the guests stopped borrowing native pads."""
    before, after = {}, {}
    previous = 0
    casualty = getattr(r, "casualty", None)
    pads = {2: 0, 3: 0, 4: 0}
    for row in ri.lines(r.trace.with_suffix(".movement.log")):
        p = row.split()
        require(len(p) == 14 and p[0] == "MOVE1" and p[4] == live.LEVEL, "invalid MOVE1")
        t, seat, lease = map(int, p[1:4])
        require(max(1, previous) <= t <= r.last and seat in (2, 3, 4) and lease > 0,
                f"wrong movement clock or seat at {t}")
        previous = t
        if casualty:
            pads[seat] += 1
            require(t == pads[seat] and lease == seat and
                    int(p[5]) == int(p[7]) == r.frames[t].keys[seat-1] and int(p[6]) & live.FIRE,
                    f"wrong P{seat} movement clock, lease or keys at {t}")
            if seat == 2 and casualty["zero_hp"] <= t:
                require(tuple(map(float, p[11:])) == r.frames[casualty["zero_hp"]].guests[:3]
                        and int(p[9]) == int(t == casualty["zero_hp"])
                        and (int(p[10]) == 0) == (t >= casualty["i44"]),
                        f"wrong P2 terminal movement at {t}")
            continue
        if t <= play:
            before[seat] = t, lease
        else:
            require(release and t >= release, f"staged P{seat} borrowed pad at {t}")
            require(before[seat][1] == lease, f"changed P{seat} lease on return")
            after[seat] = lease
    if casualty:
        require(not release and pads == {2: casualty["dead"], 3: play, 4: play},
                "wrong casualty pad cutoff")
        for row in ri.lines(r.trace.with_suffix(".heading.log")):
            tag, stamp, seat, lease, level, _, generation, *_ = row.split()
            require(tag == "HEADING1" and level == live.LEVEL and seat == lease == generation
                    and int(seat) in live.SEATS and 0 < int(stamp) <= (casualty["dead"] if seat == "2" else play),
                    f"wrong heading or lease at {stamp}")
        return
    require(len(before) == 3 and all(t >= play-2 for t, _ in before.values()) and
            len({lease for _, lease in before.values()}) == 3, "missing pre-hold guest leases")
    require(not release or len(after) == 3, "missing physical guest return")


def party(r, events, last_flight, release):
    start = events["start"]
    d = r.death
    movement(r, start, release)
    staged_guests(r, start, last_flight+1, release or d or r.last+1)
    dead = 2 if getattr(r, "casualty", None) else 0
    for t, f in r.frames.items():
        if t < start:
            continue
        if d and t >= d:
            require(f.dead == 15 and not any(f.health+f.samples+f.keys), f"live seat in WIPE at {t}")
        else:
            require(f.dead == dead and guest_health(f, dead),
                    f"lost seat at {t}")
            if t == release:
                staged = r.frames[start]
                require(f.health[1:] == staged.health[1:] and f.limits[1:] == staged.limits[1:],
                        "guest health changed on release")


def recovery_fault(r, phases, flags, out):
    """UNOWNED uses the prior life tick. It does not record a caller or arguments."""
    landing, hand, release = exit_path(r, phases, flags)
    stamps = [int(s.split()[1]) for s in r.ledger if s.startswith("UNOWNED ")]
    require(not landing and not release and not r.death and stamps[0] > hand,
            "UNOWNED without a held crash")
    deaths = [x for x in calls(r, "eProc_PlayerIsDead") if x[0] >= out["board"]]
    paired = deaths == [(t+1, 24, 1, "eProc_PlayerIsDeadWithPlacement", -1) for t in stamps]
    return dict(crash=hand, displaced_body=hand+1, first_unowned=stamps[0], last_unowned=stamps[-1],
                unowned=len(stamps), paired_24_placement_calls=paired, held_through=r.last,
                ray_hp=r.frames[hand+1].health[0], final_hp=list(r.frames[r.last].health))


def audit(folder, sidecar=None, *, restart=False, shared_required=False, input_audit=False):
    folder = Path(folder)
    out = dict(capture=folder.name, diagnostic=True, victory=False, campaign_completion=False,
               verified_returns=[], first_arena_verified=False, intermission_verified=False,
               native_second_arena=False, host_mount_observed=False, native_mount_verified=False,
               mounted_pilot_verified=False, handback_verified=False, recovery_fault=None,
               loss_verified=False, flight_verified=False, shared_verified=False,
               partial=True, missing=[], flight={})
    missing = out["missing"]
    out.update(assisted=departure.marked(folder), earned=False, arrival_verified=False,
               departure_files_verified=False, native_departure_verified=False)
    if input_audit:
        shared_required = True
        out["input_audit_required"] = True
    try:
        require(not (restart and input_audit), "input audit requires a single direct visit")
        if input_audit:
            for name in ("native.input.log", "relay.input.log"):
                require((folder/name).is_file(), f"missing {name}")
        r = recording(folder, restart=restart)
        shared_required = shared_required or ri.tagged_movie(r.visit)
        if restart:
            out["isolation"] = r.isolation
        r.death = next((t for t, f in r.frames.items() if f.dead == 15), None)
        h = ri.timeline(r)
        vehicles = sum(f.vehicle is not None for f in r.frames.values())
        out.update(shared_ticks=r.last, host_sha256=r.plan["host_sha256"], observed=h,
                   phase_change=h["phase24"], vehicle_rows=vehicles,
                   peer_vehicle_rows=[p.vehicles for p in r.peers], ride_edges=r.ride)
        if getattr(r, "transfer", None):
            departure.audit(r, out, sidecar)
            return out
        if input_audit:
            from qa.razor_pilot import observe
            timing = out["flight"]["timing"] = observe(r)
            if timing["passenger_masks"] != [14] or timing["dead_masks"] != [0]:
                missing.append("P162 requires passenger mask 14 and all four living seats")
            if not timing["directional_ticks"]:
                missing.append("no directional P1 input on the mounted interval")
        try:
            native(r, out, sidecar, shared_required=shared_required)
        except ERRORS as exc:
            missing.append(str(exc))
        if not out["native_second_arena"]:
            missing.append("no verified native #20 C2 restoration, reset and I8/R1")
        if not vehicles:
            missing.append("no Rhop VEHICLE; phase change does not establish flight")
        elif any(p.vehicles != vehicles for p in r.peers):
            missing.append("incomplete four-peer VEHICLE delivery")
        if out["native_second_arena"] and vehicles:
            events = out["native"]["events"]
            ride = out["flight"]
            phases, flags, rule = host_mount(r, events, ride)
            if shared_required:
                require(ride["board"] == h["movie"]["board"] == ride["installed"]-1,
                        "shared handback does not match installed #24")
            out["host_mount_observed"] = True
            ride.update(main_calls=calls(r, "eProc_SetMainActor"),
                        analog_reads=sum(uid == 24 and ride["installed"] <= t <= ride["last_flight"]
                                         for t, uid, *_ in calls(r, "eProc_ReadAnalogJoystick")),
                        death_calls=sum(t >= ride["board"] for t, *_ in calls(r, "eProc_PlayerIsDead")))
            if not any(actor == 1 for t, actor in r.ops if t >= ride["board"]):
                missing.append("no #1 AI watch evidence during ride or recovery")
            try:
                args = pilot(r, ride, phases, flags, rule, shared=shared_required, input_audit=input_audit)
                out["mounted_pilot_verified"] = not missing
            except ERRORS as exc:
                missing.append(str(exc))
            out["native_mount_verified"] = "queued" in ride
            if not ride["directional_ticks"]:
                missing.append("no applied directional pilot input")
            # A missing AI watch or optional peer channel must not obscure
            # a real crash followed by a stuck live party on the host.
            life = out["life"] = ri.check_life(r, h)
            if getattr(r, "lava_clamp", None):
                life["lava_clamp"] = r.lava_clamp
                if not input_audit and not missing:
                    missing.append("lava-clamped loss requires --require-input-audit")
            party(r, events, ride["last_flight"], life["release"])
            if r.casualty:
                # The rearm pilot only steers with passenger mask 14. A valid
                # native crash with 12 cannot count as driven flight.
                require(ride.get("rotation_ticks") == 0 and not ride["directional_ticks"]
                        and not ride["fire_ticks"] and ride["neutral"]
                        and all(p.vehicles == vehicles for p in r.peers)
                        and any(actor == 1 for t, actor in r.ops if t >= ride["board"]),
                        "incomplete neutral casualty ride")
                out["casualty_crash"] = dict(**r.casualty, placement=life["placement"],
                                              crash=life["crash"], wipe=r.last)
            if life["unowned"]:
                out["recovery_fault"] = recovery_fault(r, phases, flags, ride)
                missing.append(f"held crash: {life['unowned']} UNOWNED from {life['first_unowned']}; "
                               "no shared DEATH/LIFE or WIPE")
            elif not missing:
                release = outcome(r, *args, ride)
                out.update(handback_verified=bool(release), loss_verified=not release,
                           flight_verified=True, partial=False)
    except ERRORS as exc:
        missing.append(str(exc))
    if shared_required:
        out["intermission_verified"] = out["shared_verified"] = out["flight_verified"]
    return out


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("folders", type=Path, nargs="+")
    cli.add_argument("--sidecar", type=Path)
    cli.add_argument("--shared-required", action="store_true", help="Require a shared #51 intermission")
    cli.add_argument("--require-input-audit", action="store_true",
                     help="Require shared P162 flight with paired relay/native input and #25 evidence")
    cli.add_argument("--require-default-loss", action="store_true",
                     help="Require a verified party WIPE from #24's 500 ms typed-null P92 branch")
    args = cli.parse_args(argv)
    if args.sidecar and len(args.folders) != 1:
        cli.error("--sidecar requires one recording")
    failed = False
    for folder in args.folders:
        result = audit(folder, args.sidecar, shared_required=args.shared_required,
                       input_audit=args.require_input_audit)
        if args.require_default_loss and not (result["loss_verified"] and
                                              result["flight"].get("default_placement")):
            result["missing"].append("no verified piloted flight ending in #24 default-placement party loss"
                                     if "casualty_crash" in result else
                                     "no verified #24 default-placement party loss")
            failed = True
        print(json.dumps(result, indent=2))
        failed |= not result["flight_verified"]
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
