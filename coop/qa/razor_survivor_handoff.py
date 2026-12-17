"""Offline direct Rhop_10 diagnostic: P1 survivor -> shared #51 -> steering #24.

python -B -m qa.razor_survivor_handoff FOLDER

The transport audit consumes the original recording. Native and combat proof
ends 60 ticks after the #51 close, independently of any later damage or exit.
"""
import argparse
from collections import defaultdict
from contextlib import ExitStack
from copy import copy
import json
import math
from pathlib import Path, PureWindowsPath
import re
from types import SimpleNamespace

from campaign.compile_events import parse_trace, require
from qa import boss_evidence, razor_flight as flight, razor_intermission as ri
from qa import razor_live as live, razor_restart as restart, razor_survivor as survivor
from qa import razor_victory as victory
from qa.opening_holds import unique_fields


MOUNTED = 60
HOST = "b22c9f9df03bb5659c4ec8b91db9df6c052723dc2a12a3938483738c81b832f1"
CAST = {1, 18, 20, 24, 25, 37, 49, 50, 51, 55}


class Peer(live.Peer):
    """Keep the heading from the very packet replayed by the flight policy."""

    def __init__(self, stream, seat):
        self.axes, self.opening = {}, {}
        super().__init__(stream, seat, live.REARM)

    def input(self, row, tick, frame):
        super().input(row, tick, frame)
        self.axes[len(self.sent)] = int(row.split()[4])

    def check(self, tick, rows, frame):
        super().check(tick, rows, frame)
        owner, seq = map(int, frame[b"SAMPLES"][2*self.seat-2:2*self.seat])
        require(seq or not owner, f"empty P{self.seat} sample with generation at {tick}")
        if seq and 5012 < tick < 5082:
            source, mask = self.sent[seq]
            require(tick-source <= 15, f"stale opening input at {tick}")
            self.opening[tick] = seq, mask, self.axes[seq]


def window(visit):
    movie = ri.movie_window(visit, shared_required=True)
    require("survivor" in movie, "not a survivor landing")
    # movie_window checks each actor's route. Also bind cross-actor order
    # on the landing, normal cleanup and actual END_SCENE dispatches.
    p, q = movie["play"], movie["board"]
    for t, order in ((p-1, [1, 1, 51]), (p, [1, 1, 1, 1, 51]),
                     (movie["finish"], [1, 1, 51, 49, 49]), (q, [1, 1, 24, 24])):
        require([k[1] for _, tick, k in visit["rows"] if tick == t and k[1] in (1, 24, 49, 51)]
                == order, f"wrong cross-actor handoff order at {t}")
    return movie


def source(folder):
    plan = json.loads((folder/"route.json").read_bytes(), object_pairs_hook=unique_fields)
    require(plan == dict(level=live.LEVEL, players=4, frames=30000, pilot=live.REARM,
                         rules_sha256=live.digest(live.RULES), host_sha256=HOST)
            and all(type(plan[k]) is int for k in ("players", "frames", "pilot")),
            "wrong direct route, host declaration or rules")
    require(not any(p.is_symlink() or not p.is_file() for p in folder.iterdir())
            and not any((folder/n).exists() for n in live.FORBIDDEN + live.RECEIPTS)
            and set(folder.glob("peer-*.log")) == {folder/f"peer-{i}.log" for i in live.SEATS}
            and not any(folder.glob("*.osri1"))
            and live.one_file(folder, "*intermission*.log") == folder/"intermission.log",
            "mixed, redirected or incomplete capture")
    trace = live.one_file(folder, "*.trace")
    world = live.one_file(folder, "*.world.log")
    for suffix in (".trace.ai", ".heading.log", ".life.log", ".interaction.log", ".movement.log"):
        require(live.one_file(folder, "*"+suffix) == trace.with_suffix(suffix),
                f"wrong trace companion {suffix}")
    host = ri.lines(folder/"host.log")
    root = PureWindowsPath(host[-1][len("Recorded host world "):]).parent
    require(root.is_absolute() and re.fullmatch("READY [1-9][0-9]{0,4}", host[1])
            and int(host[1].split()[1]) <= 65535 and host == [
                "Waiting for 4 active player(s) on 127.0.0.1", host[1], "Starting Rhop_10",
                f"Recording Rhop_10 in {root/trace.name}", "CAMPAIGN 1 Rhop_10 1",
                "Session complete", f"Recorded host world {root/world.name}"],
            "unpaired host launch, trace or WORLD")
    raw = trace.read_bytes()
    visit, = parse_trace(raw)
    require(raw.endswith(b"\n") and raw.splitlines()[0] == b"VISIT 1 Rhop_10"
            and not any(visit[k] for k in ("entries", "releases", "applied", "boundary"))
            and not any(x["actor"] in CAST for x in visit["removed"]+visit["retired"]),
            "unexpected rule, visit, cast loss or departure")
    tags = visit["automatic"]
    intro = [(t, key[2:], tags.get(line)) for line, t, key in visit["rows"] if key[1] == 50]
    require(len(tags) == 4 and intro == [(1, (15, 39, 0, 1, 6), None),
            (3, (15, 39, 0, 6, 4), ("SCENE", 50, 1)),
            (5007, (15, 39, 0, 4, 2), ("END_SCENE", 50, 1))], "wrong shared intro")
    movie = window(visit)
    end = movie["board"]+MOUNTED
    require(end <= plan["frames"], "incomplete steering window")
    return SimpleNamespace(folder=folder, trace=trace, wire=world, plan=plan, visit=visit,
                           movie=movie, end=end, last=plan["frames"], frames={}, world={},
                           pools={}, living={}, positions={}, scenes={}, edges=defaultdict(list),
                           ops=defaultdict(list), calls=[], ray=[], ride=[])


def prefix(rows, end, last):
    """Cut by timestamp, never by successful validation or first bad debit."""
    previous = 0
    for row in rows:
        p = row.split()
        t = int(p[1 if p[0] == "REBOUND" else 2])
        require(0 < t <= last and t >= previous, "wrong damage record clock")
        previous = t
        if t <= end:
            yield row


def recording(folder):
    r = source(folder)
    profiles = {**ri.PROFILE, 1: (0, 0, 46, 16), 24: (17, 22, 21, 3)}
    for _, t, key in r.visit["rows"]:
        _, actor, family, model, axis, old, new = key
        require(1 <= t <= r.last, f"edge outside visit at {t}")
        if actor in profiles:
            profile = profiles[actor]
            require((family, model) == profile[:2] and axis in (0, 1) and old != new
                    and 1 <= min(old, new) <= max(old, new) <= profile[2+axis],
                    f"wrong #{actor} edge at {t}")
            if actor in (1, 24):
                (r.ray if actor == 1 else r.ride).append((t, axis, old, new))
            else:
                r.edges[t].append(ri.Edge(actor, axis, old, new, profile[2+axis], 1))
    require((1, 1, 1, 14) in r.ray, "missing native Ray intro")
    previous = 1
    with r.trace.with_suffix(".trace.ai").open("rb") as stream:
        for raw in stream:
            line = raw.decode("ascii").rstrip("\r\n")
            level, stamp, uid, rule, op, result = line.split()
            t = int(stamp)
            require(raw.endswith(b"\n") and level == live.LEVEL and previous <= t <= r.last,
                    f"wrong AI clock at {t}")
            previous = t
            if t <= r.end:
                r.calls.append(line)
                r.ops[t, int(uid)].append((int(rule), op, int(result)))
    with ExitStack() as stack:
        r.peers = [Peer(stack.enter_context((folder/f"peer-{i}.log").open("rb")), i)
                   for i in live.SEATS]
        stream = stack.enter_context(r.wire.open("rb"))
        wire = live.paired(flight.snapshots(r, stream), r.peers, r.positions)
        r.setup = boss_evidence.audit(r.visit, r.calls, wire)
        require(next(wire, None) is None, "trailing host data")
    r.vehicles = sum(f.vehicle is not None for f in r.frames.values())
    require(r.setup["paired"] == len(r.frames) == r.last and r.setup["handoff"] == 5007
            and r.setup["activation"] == r.setup["pool"] == 5012
            and all(p.vehicles == r.vehicles and p.fire and min(p.fire) > 5012 for p in r.peers),
            "wrong budget, setup, peer delivery or fire")
    r.ledger = ri.lines(r.trace.with_suffix(".life.log"))
    r.shots = ri.lines(folder/"shot.log")
    r.combat = list(prefix(ri.lines(folder/"combat.log"), r.end, r.last))
    r.impact = list(prefix(victory.impact_lines(r.trace, optional=True), r.end, r.last))
    return r


def opening(r):
    # Real launches must still match pooled edges, and all non-P3 shots
    # must clear before the first bomb. Only the P4 minimum is inapplicable.
    report = live.isolated_launches(r.visit, r.shots)
    require(all(report["launches"][:3]), "missing P1/P2/P3 launch")
    restart.shot_sources(r.shots, r.peers, 0, r.last, report["first_bomb"])
    fire = restart.opening_controls(r.trace, r.peers)
    p4 = r.peers[3]
    issued = {seq for seq, (_, mask) in p4.sent.items() if mask & live.FIRE}
    require(issued and issued == {p4.opening[t][0] for t in fire[3]}
            and all(5012 < t < 5082 for t in p4.fire),
            "P4 FIRE lacks a sampled native heading")
    report.update(native_fire_ticks=list(map(len, fire)), p4_fire_sequences=sorted(issued),
                  p4_applied_ticks=len(p4.fire))
    return report


def pads(r, start):
    # In this one-return route all three guests stay physical until the
    # start tick, then none may borrow a native pad during the lock or mount.
    seen = set()
    previous = 0
    for line in ri.lines(r.trace.with_suffix(".movement.log")):
        tag, stamp, slot, lease, level, key, mapped, active, *rest = line.split()
        t, seat = int(stamp), int(slot)
        require(tag == "MOVE1" and level == live.LEVEL and len(rest) == 6
                and 0 < t <= start and previous <= t and seat == int(lease) in (2, 3, 4)
                and (t, seat) not in seen and int(mapped) & live.FIRE
                and int(key) == int(active) == r.frames[t].keys[seat-1],
                f"wrong guest pad, lease or suppression at {t}")
        seen.add((t, seat))
        previous = t
    require(len(seen) == start*3, "missing physical guest pads")
    for row in ri.lines(r.trace.with_suffix(".heading.log")):
        _, stamp, seat, lease, _, _, generation, *_ = row.split()
        require(seat == lease == generation and int(stamp) <= start,
                f"changed lease or heading during suppression at {stamp}")


def returns(r, history):
    contacts = ri.rebounds(r, history)
    require(len(contacts) == len(r.hits) == 3 and history["phase24"]
            and all(x["owner"] == x["rebound"]["lease"] == 3 for x in contacts),
            "need exactly three P3 rebounds through steering")
    launches = {int(p[5]): int(p[2]) for p in map(str.split, r.shots)
                if p[1] == live.LEVEL and p[3] == "ALLOC" and tuple(p[10:]) == live.MODEL}
    for rebound in r.returns.values():
        t = launches[rebound.shot_serial]
        require(any(0 <= t-k <= 15 for k in r.peers[2].fire),
                f"no fresh P3 FIRE for allocation at {t}")
    gate = {}
    survivor.gate(r, history["phase24"], max(r.returns), r.movie["play"]-1, gate)
    return contacts, gate


def identity(r):
    start = r.movie["play"]-1
    survivor.on_foot(r, start)
    event = survivor.life(r, start)
    require(event.back == r.movie["survivor"] == start-1 and
            [s for s in r.ledger if s.startswith("DEATH ")] == [f"DEATH {event.death-1} 1"],
            "wrong survivor at #51")
    _, seconds = survivor.peer_rows(r)
    chain = survivor.death_chain(r, start, seconds, event)
    chain.update(survivor.masks(event, chain["m7"]))
    require(all(sum(op == (1, survivor.CHANGE+"AndMyReflex", -1)
                    for op in r.ops[t, 1]) == n for t, n in ((start, 1), (start+1, 2))),
            "unbound survivor landing dispatch")
    return chain


def native(r, h):
    # Keep the entire peer, ledger and scene clocks. The scoped AI and
    # damage rows all end at the same fixed tick as the OSRI1 state proof.
    ri.check_timeline(r, h, shared_required=True)
    require(h["movie"] == r.movie, "inconsistent #51 pair")
    scoped = copy(r)
    scoped.last = r.end
    check = ri.Intermission(scoped, h, {})
    advances = []
    with (r.folder/"intermission.log").open("rb") as stream:
        for group in ri.groups(stream):
            t, actions, frame, shell, _, controller, c = group
            require(t <= r.last and frame.tick == t and frame.scene == r.scenes[t]
                    and [a for a in actions if isinstance(a, ri.Edge)] == r.edges.get(t, []),
                    f"OSRI1 clock, scene or EDGE mismatch at {t}")
            if t > r.end:
                continue
            require(not any(isinstance(a, ri.Event) and a.target == 55 and
                            (t != 1 or a.op not in ("FORCED_OFF", "DEACTIVATE")) for a in actions),
                    f"ending event at {t}")
            if check.off or c.finish == 2 or c.signal == 110:
                ri.check_plan(r, t, c, advances)
            check.sample(*group)
            if h["phase24"] <= t <= r.movie["play"]:
                require((shell.intel, shell.reflex, c.hits) == (24, 2, 3)
                        and r.pools[t] == (54, 60), f"lost earned I24 at {t}")
            if "start" in check.marks:
                require(all((b.id in r.world[t]) == (b.root == 1) for b in group[3:6]),
                        f"unpaired WORLD cast at {t}")
            elif t > 5012:
                require(controller.intel == 1 and not controller.flags & 7, f"early #51 at {t}")
    require(t == r.last, "short OSRI1")
    check.finish()
    check.round_trip(advances)
    m = check.marks
    survivor.activation(r, m["start"], m["play"], m)
    require(m["handoff"] == m["reset_set"] == r.movie["board"]+1
            and m["ready"] == m["handoff"]+1 and r.pools[m["reactivate"]] == (54, 60)
            and r.pools[m["handoff"]] == (18, 24) and r.pools[m["ready"]] == (45, 60),
            "incorrect handoff or scaled reset")
    return m, len(advances)


def suppression(r, start):
    board = r.movie["board"]
    require([s for s in r.ledger if s.startswith("PAUSE ")] == flight.INTRO+[f"PAUSE {start} 1 0"]
            and not any(s.split()[0] in ("VACANT", "UNOWNED", "WIPE") for s in r.ledger),
            "wrong LIFE hold or party loss")
    paused = [s for s in r.ledger if s.startswith("LIFE ") and start <= int(s.split()[1]) <= r.end]
    require(paused == [f"LIFE {t} 0 0 0 0 0" for t in range((start+59)//60*60, r.end+1, 60)],
            "wrong paused LIFE")
    require(not any(r.frames[start].keys) and r.frames[start-1].vehicle == flight.ZERO
            and r.frames[start].guests == r.frames[start-1].guests
            and all(r.frames[t].vehicle is None and not r.frames[t].dead
                    and r.frames[t].health == r.frames[start-1].health
                    and r.frames[t].limits == r.frames[start-1].limits
                    and (t == start or not any(r.frames[t].keys+r.frames[t].samples))
                    for t in range(start, board+1)), "leaked input, health or vehicle at #51")
    pads(r, start)
    flight.staged_guests(r, start, start+1, r.end+1)


def steering(r, events):
    ride = {}
    args = flight.boarding(r, events["reactivate"], events["ready"], ride)
    board, first = ride["board"], ride["installed"]
    require(board == r.movie["board"] and first == board+1 and ride["last_flight"] >= r.end
            and [edge for edge in r.ray if board < edge[0] <= r.end] == [(first, 0, 10, 11)]
            and (1, survivor.CHANGE+"AndMyReflex", -1) in r.ops[first, 1],
            "wrong installed #24 or Ray continuation")
    f = r.frames[board]
    body = f.shell
    require(body and int(body[3]) & 21 == 4 and tuple(map(int, body[4:6])) == (30, 30)
            and math.dist(tuple(map(float, body[6:9])), f.xyz) < .05,
            "missing or displaced boarding body")
    travel = 0.
    for t in range(first, r.end+1):
        f = r.frames[t]
        v = f.vehicle
        step = math.dist(f.xyz, r.frames[t-1].xyz)
        require(v and live.valid_vehicle(v) and v[:7] == live.MOUNT and not f.shell
                and tuple(map(float, v[7:10])) == f.xyz and f.health[0] == f.limits[0] == 30
                and v[-2:] == [b"30", b"30"] and step < 1,
                f"unpaired #24 seat, body, HP or pose at {t}")
        if t > first:
            travel += step
    ride.update(last_flight=r.end, travel=travel)
    flight.pilot(r, ride, *args, shared=True)
    mount = ("eProc_ChangeMyComportReflex", "eProc_ChangeComportReflex", "eProc_ChangeComport",
             "eProc_SetMainActor", "eProc_SetHitPoints", "eFunc_GetHitPoints",
             "eProc_SetHitPointsMax", "eFunc_GetHitPointsMax", "eProc_ChangeMyComportAndMyReflex")
    require([op for op in r.ops[board, 24] if op[1] in mount] ==
            [(args[2], op, -1) for op in mount], "wrong #24 native mount dispatch")
    require(ride["rotation_ticks"] >= 3 and ride["pitch_ticks"] and ride["turn_ticks"],
            "insufficient corroborated steering")
    t = ride["directional_sample"]
    seq = r.frames[t].samples[1]
    source, mask = r.peers[0].sent[seq]
    require(ride["neutral"] <= source < t and mask == r.frames[t].keys[0],
            "direction predates neutral rearm")
    ride.update(sequence=seq, source=source, mask=mask, checked_through=ride.pop("last_flight"))
    return ride


def verify(r):
    shots = opening(r)
    h = ri.timeline(r)
    contacts, gate = returns(r, h)
    chain = identity(r)
    events, advances = native(r, h)
    suppression(r, events["start"])
    ride = steering(r, events)
    return dict(paired_ticks=r.last, through=r.end, declared_host_sha256=r.plan["host_sha256"],
                original_seats=[p.seat for p in r.peers],
                peer_vehicle_rows=[p.vehicles for p in r.peers], opening=shots,
                rebounds=contacts, survivor=chain, gate=gate, movie=r.movie, events=events,
                plan_advances=advances, steering=ride)


def audit(folder):
    folder = Path(folder)
    out = dict(capture=folder.name, diagnostic=True, survivor_handoff_verified=False,
               flight_verified=False, later_damage_verified=False, victory=False,
               campaign_completion=False, missing=[])
    try:
        out.update(verify(recording(folder)))
        out["survivor_handoff_verified"] = True
    except flight.ERRORS as exc:
        out["missing"].append(str(exc))
    return out


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    result = audit(cli.parse_args().folder)
    print(json.dumps(result, indent=2, allow_nan=False))
    raise SystemExit(int(not result["survivor_handoff_verified"]))
