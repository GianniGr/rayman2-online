"""Four live seats: lose the Boat01 fade owner, replace P2, finish with P1.

python -B -m qa.boat_interrupt --record NEW_DIRECTORY
python -B -m qa.boat_interrupt --audit DIRECTORY

Only --record starts a private direct diagnostic. A silent I2 is a failure.
"""
import argparse
import asyncio
from collections import deque
from dataclasses import dataclass
import json
import math
import os
from pathlib import Path
import shutil
import struct
import tempfile
from unittest.mock import patch

from net import host
from net.client import Client
from net.server import DROP_AFTER, RELEASE_AFTER, audit_ns, legacy_world, life_for_slot
from qa import boat_exit as boat
from qa.boat_exit import AXIS, SEATS, hp, pose, require, rows


MAP, TARGET = "Boat01", "Boat02"
GATE = boat.GATE[MAP]
OUTER, INNER = boat.PROFILE[MAP][7:9]
CEILING, VACANT = 3000, 5
DIST, FADE = "eFunc_DistanceToPerso", "eProc_SetTransparency"
LESS, MORE = "eCond_Lesser", "eCond_Greater"
WAIT, RATE, CHANGE = "eMetaAction_FrozenWait", "eProc_SetBrainComputeFrequency", "eProc_ChangeMyComport"
SAVE, DISPATCH = "eProc_SetHitPointsInit", "eProc_ChangeMap"
MARKER = "Direct Boat01 P2 interruption; exclude from earned progress.\n"


def manifest(digest, *, lead_hops=False, trim=False, arc=False, order=False):
    require(sum(map(bool, (lead_hops, trim, arc, order))) <= 1, "Conflicting Boat pilots")
    launch = "order" if order else "arc" if arc else "trim" if trim else "pace"
    plan = dict(boat.manifest(MAP, 2, False, CEILING, digest, launch),
                interrupt="close-paired-p2", vacancy=VACANT, finish=1)
    if lead_hops:
        plan["lead_hops"] = "16-30"
    return plan


def operation(row):
    level, t, actor, rule, node, value = row
    require(level == MAP and actor == "23" and int(t) > 0, "Foreign watched instruction")
    return int(t), int(rule), node, int(value)


def p2_band(frame, t, pin):
    # qx1nhdx2: P1 follows P2 inside 48 one step AFTER selection.
    # Keep that pressure on the pin, but never start with a competing seat.
    one, two, three, four = (math.dist(q, GATE) for q in pose(frame))
    require(INNER < two < OUTER < min(three, four) and one > (OUTER if t <= pin else two),
            f"Wrong P2 fade geometry at {t}")
    return one, two


def live_edge(path, pin):
    # Native EDGE is flushed immediately, separately from the AI log.
    trace = list(rows(path))
    edges = [r for r in trace if r[0] == "EDGE" and r[3] == "23"]
    require(trace[0] == ["VISIT", "1", MAP] and len(edges) == 2
            and edges[0][2:] == [MAP, "23", "15", "17", "0", "1", "3"]
            and edges[1] == ["EDGE", str(pin), MAP, "23", "15", "17", "0", "3", "2"]
            and not any(r[0] == "BOUNDARY" for r in trace), "No open native #23 I2 interval")


class Watch:
    """Wait for a flushed, paired negative inner/retreat test on the pinned body."""
    def __init__(self):
        self.offset = 0
        self.pin = self.pair = None
        self.last = None
        self.previous = None

    def poll(self, path, tick):
        with path.open("rb") as log:
            log.seek(self.offset)
            for raw in log:
                if not raw.endswith(b"\n"):
                    break
                self.offset += len(raw)
                op = operation(raw.decode("ascii").split())
                t, rule, node, value = op
                if node == boat.OWNER:
                    require(not self.pin and (rule, value) == (1, 2) and self.previous == (t, 1, CHANGE, -1),
                            "Not the first P2 pin")
                    self.pin = t
                elif (node.startswith(("ECO_", DISPATCH)) or node == SAVE
                      or self.pin and (node == CHANGE or node in (LESS, MORE) and value != 0)):
                    raise ValueError("Lost interruption window")
                elif self.pin and node == FADE:
                    require(op == (self.last+1 if self.last else self.pin, 1, FADE, -1)
                            and self.previous == (t, 1, DIST, -1),
                            "Broken native fade")
                    self.last = t
                elif (self.pin and op == (t, 2, MORE, 0) and self.previous == (t, 1, LESS, 0)
                      and self.last == t and not self.pair):
                    self.pair = t
                self.previous = op
        if self.pair and self.pin < tick and self.pair <= tick <= self.last:
            require(tick <= self.pair+2, "Late paired observation")
            return self.pin, self.pair


class Pilot:
    def __init__(self, plan, seat, fresh=False):
        self.route = boat.Pilot(plan, seat)
        # Keep the pace opening (the extra P1 launch can miss the second
        # lava landing). Only the original P2 may take the later split hops.
        if seat == 2 and not fresh and plan.get("lead_hops") == "16-30":
            self.route.split = True
        self.fresh = fresh

    def command(self, t, frame):
        if self.fresh:
            return 0  # acknowledged neutral challenges on a new socket, never resume P2
        if self.route.seat == 1 and frame["WORLD"][1] == "-1":
            # P2's STATE coordinates are a copy of P1 during vacancy.
            self.route.lead = True
            self.route.pace = False
        return self.route.command(t, frame)


async def stream(peer, folder, work, plan, vacant, *, fresh=False):
    seat = peer.slot
    pilot = Pilot(plan, seat, fresh)
    watch = Watch() if seat == 2 and not fresh else None
    ai = binding = level = arrival = stamp = None
    recent = deque(maxlen=12)
    missing = 0
    with (folder/("fresh-p2.log" if fresh else f"p{seat}.log")).open("xb") as out:
        out.write(f"ID {seat}\n".encode())
        peer.writer.write(boat.SUBSCRIBE)

        async def send(t=0, mask=0):
            peer.seq += 1
            axis = f" {AXIS}" if t else ""
            line = f"INPUTT {peer.seq} {mask} {t}{axis}\n".encode()
            peer.writer.write(line)
            await peer.writer.drain()
            out.write(line)

        await send()
        frame = {}
        while True:
            try:
                raw = await peer._line() if frame else await asyncio.wait_for(peer._line(), .2)
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return False
            require(not raw.startswith(b"TOKEN "), "Unexpected new claim")
            out.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            if kind == "LEVEL":
                level = fields[0]
                if level == TARGET:
                    arrival = int(number)
            if kind not in boat.SHARED | {"ACTIVE", "SAMPLE"}:
                continue
            require(kind not in frame and (not frame or number == stamp), "Unpaired socket frame")
            stamp = number
            frame[kind] = fields
            if kind != "WORLD":
                continue
            t = int(number)
            if seat == 1:
                current = (work/"drivers.txt").read_bytes().strip()
                if current != binding or t == arrival:
                    out.write(b"DRIVERS %d %s\n" % (t, current))
                    binding = current
                missing = missing+1 if fields[1] == "-1" and frame["ACTIVE"] == ["13"] else 0
                if missing == VACANT:
                    ids = current.split()
                    require(len(ids) == 9 and ids[0] == b"13" and ids[2] == ids[6] == b"0",
                            "P2 vacancy still reserved")
                    vacant.set()
                if arrival and t == arrival+boat.ARRIVAL-1:
                    (work/"stop").touch()
            if watch and level == MAP:
                recent.append((t, frame))
                ai = ai or next(folder.glob("*.trace.ai"), None)
                seen = watch.poll(ai, t) if ai else None
                if seen:
                    live_edge(ai.with_suffix(""), seen[0])
                    window = [(n, f) for n, f in recent if n >= seen[0]-1]
                    require([n for n, _ in window] == list(range(seen[0]-1, t+1)), "Missing pin WORLD")
                    for n, f in window:
                        p2_band(f, n, seen[0])
                        require(f["ACTIVE"] == ["15"] and int(f["SAMPLE"][0]) > 0 and
                                f["LIFE"] == ["0", "0"] and hp(f) == (12,)*4+(30,)*4 and
                                f["STATE"][3] == "1" and int(f["KEYS"][1]) & 15,
                                "P2 not active in live fade")
                    out.write(f"CLOSE {t} {seen[0]} {seen[1]} {audit_ns()}\n".encode())
                    await peer.close()  # unclaimed socket: real FIN, no LEAVE or RESUME
                    return True
            if t % 3 == 0 and t < CEILING and (not fresh or frame.get("ACTIVE") == ["15"]):
                await send(t, pilot.command(t, frame) if level == MAP else 0)
            frame = {}


async def session(work, folder, plan):
    args = host.parse_args(["--level", MAP, "--players", "4", "--capacity", "4", "--port", "0",
                            "--bind", "127.0.0.1", "--frames", str(CEILING), "--pause-budget", "0",
                            "--campaign", str(folder/"campaign.json"), "--trace-dir", str(folder),
                            "--record-world"])
    initial = folder/"initial"
    initial.mkdir()
    change = host.next_map

    def ready(port):
        for name in ("campaign.json", "campaign.json.recovery"):
            shutil.copyfile(folder/name, initial/name)
        args.port = port

    def departure(box, *params):
        boat.preserve(box, folder)
        return change(box, *params)

    args.on_ready = ready
    closed, vacant = asyncio.Event(), asyncio.Event()
    peers, tasks = [], []

    async def connect(seat, replacement=False):
        claim = seat != 2 or replacement
        peer = await Client.connect(f"127.0.0.1:{args.port}", claim=claim)
        peers.append(peer)
        require(peer.slot == seat and bool(peer.token) == claim, "Wrong connection or reservation")
        return peer

    async def drive(peer):
        if await stream(peer, folder, work, plan, vacant):
            await asyncio.wait_for(vacant.wait(), 5)
            new = await connect(2, True)
            await stream(new, folder, work, plan, vacant, fresh=True)

    with host.campaign_writer(args.campaign), patch.object(host, "next_map", departure):
        server = asyncio.create_task(host.session(work, args, closed))
        try:
            while not args.port:
                if server.done():
                    await server
                    raise RuntimeError("Host stopped before listen")
                await asyncio.sleep(.02)
            original = [await connect(seat) for seat in SEATS]
            tasks = [asyncio.create_task(drive(peer)) for peer in original]
            await asyncio.gather(server, *tasks)
        finally:
            closed.set()
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)
            await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)
            await server


@dataclass(frozen=True)
class Loss:
    close: int
    pin: int
    pair: int
    ns: int
    absent: int
    joined: int
    old: tuple
    new: tuple

    @property
    def empty(self):
        return self.old[:1]+(0,)+self.old[2:]


def turnover(folder, frames):
    log = list(rows(folder/"p2.log", socket=True))
    require(log and log[-1][0] == "CLOSE", "Missing original P2 close")
    close, pin, pair, ns = map(int, log[-1][1:])
    timeline = boat.changes((t, tuple(map(int, f["OWNERS"]))) for t, f in frames.items())
    require(len(timeline) == 3, "Expected exactly one vacancy and one replacement")
    (_, old), (absent, empty), (joined, new) = timeline
    loss = Loss(close, pin, pair, ns, absent, joined, old, new)
    require(len(old) == len(new) == 4 and len(set(old)) == 4 and min(old) > 0 and
            empty == loss.empty and new == (old[0], new[1], *old[2:]) and new[1] > max(old),
            "P2 vacancy, identity or other seats changed")
    require(boat.START < pin <= pair <= close <= pair+2 and pin < close < absent <= close+6
            and VACANT <= joined-absent <= VACANT+12, "Unpaired close or late replacement")
    return loss


def controller(ops, edges, frames, loss, end, report, *, overlap=None):
    """Consume both intervals. A silent pin drop, ordinary retreat or restart is not recovery."""
    pin, pair, absent = loss.pin, loss.pair, loss.absent
    pos, expected = 0, []

    def take(t, node, value=-1, rule=1):
        nonlocal pos
        require(pos < len(ops) and ops[pos] == (t, rule, node, value), f"Expected #23 {node} at {t}")
        pos += 1

    def edge(t, a, b):
        expected.append((t, 23, 15, 17, 0, a, b))

    def wake(start):
        for t in range(start, start+20):
            take(t, WAIT)
        take(t, RATE)
        take(t, CHANGE)
        edge(t, 1, 3)
        return t

    def arm(start, at, seat):
        require(1 < start <= at and (at-start) % 4 == 0, "Invalid I3 check cadence")
        for t in range(start, at+1, 4):
            take(t, DIST)
            ds = {s: math.dist(q, GATE) for s, q in enumerate(pose(frames[t-1]), 1)
                  if frames[t]["OWNERS"][s-1] == frames[t-1]["OWNERS"][s-1] != "0"}
            nearest = min(ds, key=ds.get)
            require((ds[nearest] < OUTER) == (t == at), f"Wrong pre-step outer check at {t}")
            take(t, LESS, int(t == at))
        require(nearest == seat and INNER < ds[seat] < OUTER, "Wrong native winner or pin radius")
        for node in (RATE, "eProc_TransparentDisplay"):
            take(at, node)
        take(at, "eCond_IsCustomBitSet", 0)
        take(at, CHANGE)
        take(at, boat.OWNER, seat)
        edge(at, 3, 2)

    def radial(t, seat, phase, final=False):
        distance = math.dist(pose(frames[t-1])[seat-1], GATE)
        take(t, DIST)
        take(t, FADE)
        if (t-phase) % 4 == 0:
            require((distance < INNER) == final, f"Wrong pre-step inner check at {t}")
            take(t, LESS, int(final))
        else:
            require(not final, "Off-phase dispatch")
        if not final and (t-phase) % 8 == 0:
            require(distance <= OUTER, "Native retreat before exit")
            take(t, MORE, 0, 2)

    require(ops and pin <= pair < pin+8 and ops[0][0]+19 < pin, "Missing first paired checks")
    arm(wake(ops[0][0]), pin, 2)
    for t in range(pin-1, absent):
        ds = p2_band(frames[t], t, pin)
        if t == loss.close:
            report["close_radii_p1_p2"] = ds
        if t >= pin and t != overlap:
            radial(t, 2, pair)
    require(edges[:2] == expected, "Missing initial native I1/I3/I2 edges")
    last = absent-1 if overlap is None else overlap-1
    report.update(stage="interrupted", pin=pin, pair=pair, close=loss.close, last_p2_radial=last,
                  absent=absent, replacement=loss.joined, old_owner=loss.old[1], new_owner=loss.new[1])

    # A direct reset can produce an I2 transition. An explicit recovery
    # outside the interpreter must instead prove that #23 really re-entered
    # I1: the full native wait, frequency change and another I1->3 EDGE.
    # Stock r22 has no ECO rearm receipt. Never infer one from silence.
    reset = edges[2] if len(edges) > 2 else None
    if reset and reset[1:] in ((23, 15, 17, 0, 2, 3), (23, 15, 17, 0, 2, 1)):
        stamp = reset[0]
        edge(stamp, 2, reset[-1])
        init = reset[-1] == 1
        reason = f"I2->I{reset[-1]}"
    else:
        if pos == len(ops) and not reset:
            report["silent_worlds"] = end-last
            raise ValueError(f"No native reset after P2 loss: #23 silent after {last}, last edge I3->I2")
        require(pos < len(ops) and ops[pos][2] == WAIT, "No native reset after P2 loss (stale or unproven I2)")
        stamp = ops[pos][0]
        init, reason = True, "native I1 reinitialization"
    require(absent <= stamp < loss.joined and pos < len(ops) and stamp <= ops[pos][0] <= stamp+4,
            "Reset outside vacancy or no fresh native evaluation")
    require(ops[pos][2] == (WAIT if init else DIST), "Stale operation during reset")
    start = wake(ops[pos][0]) if init else ops[pos][0]
    pins = [t for t, _, node, _ in ops[pos:] if node == boat.OWNER]
    require(len(pins) == 1 and start <= pins[0] < end, "Missing fresh pin after reset")
    again = pins[0]
    arm(start, again, 1)
    require(edges[:len(expected)] == expected, "Missing native edges through P1 repin")
    report.update(stage="rearmed", reset=stamp, reset_proof=reason, repin=again)
    # Reinitializing #23 starts its sampling cadence afresh. Bind the
    # second phase to a real adjacent pair, then consume every operation.
    new_pair = next((t for i in range(pos+2, len(ops)-1)
                     for t in (ops[i][0],) if again <= t < again+8 and ops[i-2:i+2] == [
                         (t,1,DIST,-1), (t,1,FADE,-1), (t,1,LESS,0), (t,2,MORE,0)]), None)
    require(new_pair is not None, "Missing post-reset radial pair")
    for t in range(again, end+1):
        radial(t, 1, new_pair, t == end)
    # An I3 reset can legitimately select an already close P1 during
    # vacancy. Require another full negative pair with the newcomer present.
    challenge = next((t for t in range(max(again, loss.joined+6), end) if (t-new_pair) % 8 == 0), None)
    require(challenge, "No rearmed pair with the replacement present")
    report["replacement_pair"] = challenge
    take(end, CHANGE)
    edge(end, 2, 4)
    take(end, SAVE)
    take(end, "eFunc_GetHitPoints")
    take(end, "eCond_Equal", 1)
    take(end, DISPATCH)
    take(end, boat.EXIT, 1)
    require(pos == len(ops) and edges == expected, "Extra dispatch, stale operation or wrong native edges")
    require(math.dist(pose(frames[end])[0], GATE) < INNER, "P1 did not finish inside 25")
    report.update(owner=1, exit=end, radial_steps=[last-pin+1, end-again+1])
    return again


def relay(folder, frames, loss, end, clock):
    """Key sequence numbers by generation: both P2 sockets start at one."""
    generations = {owner: s for s, owner in enumerate(loss.old, 1)}
    generations[loss.new[1]] = 2
    received = {owner: {} for owner in generations}
    commits, writes = {}, {s: deque() for s in SEATS}
    previous = world = closed = joined_ns = 0
    last_recv, published, expired = {}, {}, []
    stamps, last_poll, primary_poll = [0], None, None
    for r in rows(folder/"native.input.log"):
        if r[0] == "FRAME":
            stamps.append(int(r[1]))  # mailboxes verifies consecutive FRAME numbers
        elif r[2] == "2" and len(stamps) == loss.absent-1:
            last_poll = int(r[1])
        elif r[2] == "1" and len(stamps) == loss.absent-1:
            primary_poll = int(r[1])
    for kind, stamp, slot, lease, number, key, tick, field, reason in rows(folder/"relay.input.log"):
        ns, s, g, n, mask, t, value = map(int, (stamp, slot, lease, number, key, tick, field))
        require(generations.get(g) == s and ns >= previous and world <= t <= len(frames)
                and ns >= stamps[t],
                "Foreign or reversed relay timeline")
        previous, world = ns, t
        if s == 2:
            require(g == (loss.new[1] if closed else loss.old[1]), "Reused or premature P2 connection")
            if closed:
                require(t >= loss.absent+VACANT-1, "Replacement before observed vacancy")
                if not joined_ns:
                    require(kind == "RECV" and n == 1 and t < loss.joined, "Late replacement heartbeat")
                    joined_ns = ns
                    join_tick = t
        sent = received[g]
        if kind == "RECV":
            require(n == len(sent)+1 and ((reason == "OK" and 0 < value <= t <= value+45)
                    or (reason == "STALE" and value == mask == 0)), "Wrong timed receive")
            sent[n] = (value, mask)
            last_recv[g] = ns
            continue
        require(kind == "COMMIT", "Unknown input record")
        if not n and reason == "EXPIRED":
            # poll_inputs can clear a held mailbox without closing the link.
            # Measure from RECV (even an unpublished heartbeat), not COMMIT
            # or simulation ticks. Keep the zero write for story_poll.
            require(mask == value == 0 and published.get(g) and
                    RELEASE_AFTER*1_000_000_000 <= ns-last_recv[g] < DROP_AFTER*1_000_000_000 and
                    not (g == loss.old[1] and t >= loss.pin),
                    f"Invalid P{s} timeout release at {t}")
            expired.append((t, s, g, ns-last_recv.pop(g)))
        elif not n:
            require(s == 2 and not closed and published.get(g) and mask == value == 0 and reason == "CLOSED"
                    and loss.close <= t < loss.absent and ns >= loss.ns, "Wrong P2 disconnect")
            closed = ns
            closed_tick = t
        else:
            require(g in last_recv and n == len(sent) and (g, n) not in commits, "Missing or duplicate input")
            src, button = sent[n]
            require(mask == button and value == (g if src else 0) and
                    reason == ("OK" if src else "STALE"), "Wrong committed lease")
            commits[g, n] = t
        published[g] = n
        writes[s].append((ns, t, (n, value, mask)))
    require(closed and joined_ns, "Missing relay CLOSED or replacement input")
    # r22 story_poll joins the final native poll to the most recent write
    # on the shared performance counter, including zero/RELEASE writes.
    polls = boat.mailboxes(folder, len(frames), complete=True, writes=writes)
    if polls.get((loss.absent-1, 2)) == "RELEASE":
        clock["release_primary_ns"] = primary_poll
    require(stamps[loss.close] <= loss.ns <= closed <= stamps[loss.absent], "Close outside native interval")
    require(joined_ns <= stamps[loss.joined], "Replacement outside native interval")
    clock.update(close_ns=loss.ns, closed_ns=closed, closed_world=closed_tick,
                 old_poll_ns=last_poll, old_frame_ns=stamps[loss.absent-1],
                 absent_frame_ns=stamps[loss.absent], join_recv_ns=joined_ns,
                 join_world=join_tick, joined_frame_ns=stamps[loss.joined],
                 expired=expired, release_polls=sum(p == "RELEASE" for p in polls.values()))
    last = {}
    for t, f in frames.items():
        for i, owner in enumerate(map(int, f["OWNERS"])):
            s, key = i+1, int(f["KEYS"][i])
            g, n = map(int, f["SAMPLES"][2*i:2*i+2])
            poll = polls.get((t, s))
            if not owner:
                require(not poll and not (key or g or n), "Vacant seat sampled")
            elif n:
                src, button = received[g][n]
                require(g == owner and n >= last.get(g, 0) and poll == (n, g, key) and button == key
                        and (1 if t <= end else end+1) <= src <= commits[g, n] < t <= src+45
                        and (g != loss.new[1] or src >= loss.joined), f"P{s} unbound sample at {t}")
                last[g] = n
            else:
                require(not (key or g), f"P{s} unsampled keys at {t}")
                if 1 < t < end:
                    require(poll and (not isinstance(poll, tuple) or poll[1:] == (0, 0)),
                            f"P{s} missing or non-neutral idle poll at {t}")
            if s == 2 and t >= loss.joined:
                require(not key and (not isinstance(poll, tuple) or poll[1] in (0, loss.new[1])),
                        "Replacement inherited P2 controls")
    return received, commits


def socket_proof(folder, frames, loss, end, entry, relay_data, seat, fresh=False):
    """Rebuild every frame, roster change, heartbeat and timed send for one lifetime."""
    name = "fresh-p2" if fresh else f"p{seat}"
    log = iter(rows(folder/f"{name}.log", socket=True))
    require(next(log) == ["ID", str(seat)], f"Wrong {name} socket")
    original = seat == 2 and not fresh
    owner = (loss.new if fresh else loss.old)[seat-1]
    stop = loss.close if original else len(frames)
    levels = [["1", MAP]]
    arrival = not original and entry is not None
    if arrival:
        levels.append([str(end+1), TARGET, *map(str, entry)])
    hello = {"TIMED": ["1"], "HEADING": ["1"]}
    groups = [(loss.joined if fresh else 1, loss.new if fresh else loss.old)]
    if seat != 2:
        groups.extend([(loss.absent, loss.empty), (loss.joined, loss.new)])
    membership = {k: list(groups) for k in ("ROSTER", "GENERATIONS")}
    sent, active, bindings, changes = {}, [], [], {}
    pilot = Pilot(json.loads((folder/"route.json").read_bytes()), seat, fresh)
    received, commits = relay_data
    t = None if fresh else 1
    sampled = arrived = 0
    early = None
    row = next(log)
    while t is None or t <= stop:
        require(row, f"Short {name} timeline")
        while row[0] != "LIFE":
            kind, *fields = row
            if kind == "INPUTT":
                require(fields == [str(len(sent)+1), "0", "0"], f"Wrong {name} heartbeat")
                sent[len(sent)+1] = (0, 0)
            elif kind in membership:
                stamp, ids = membership[kind].pop(0)
                expected = list(map(str, ids)) if kind == "GENERATIONS" else ["13" if not ids[1] else "15"]
                if fresh or stamp == 1:
                    timely = t is None if fresh else t == 1
                else:
                    first = loss.close+1 if stamp == loss.absent else loss.absent+VACANT
                    timely = first <= t <= stamp and changes.setdefault(stamp, t) == t
                require(fields == expected and timely, f"Wrong {name} {kind}")
            elif kind == "LEVEL":
                require(fields == levels.pop(0) and (t is None or int(fields[0]) == t), f"Wrong {name} LEVEL")
            elif fresh and t is None and kind == "STATE":
                # JOIN and CLAIM can expose a legacy pair before TIMED/ACTIVE.
                # Only a checked vacancy may precede the full subscription.
                n = int(fields[0])
                require("TIMED" in hello and len(levels) == 1 and loss.absent+VACANT <= n < loss.joined
                        and (early is None or n == early+1), "Unexpected replacement prelude")
                f = frames[n]
                world = f"WORLD {n} {' '.join(f['WORLD'])}\n".encode()
                require(fields[1:] == [*f["STATE"][:3], "0", *f["STATE"][4:]]
                        and next(log) == legacy_world(world).decode().split(), "Wrong vacancy prelude")
                early = n
            elif kind == "NAME":
                require(fields[0] in ("1", "2", "3", "4") and fields[1:] == ["Player", fields[0]],
                        "Unexpected peer name")
            else:
                require(t in (None, 1) and fields == hello.pop(kind, None), f"Unexpected {name} {kind}")
            row = next(log)
        if t is None:
            t = int(row[1])
            require(loss.absent+VACANT <= t <= loss.joined and (early is None or early+1 == t),
                    "Missing first replacement frame")
        require(not hello and (not levels or int(levels[0][0]) > t) and
                all(not q or (not fresh and q[0][0] > 1) for q in membership.values()),
                f"Incomplete {name} negotiation")
        f = frames[t]
        raw = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(row == life_for_slot(raw, seat).decode().split(), f"Wrong {name} LIFE at {t}")
        seq = f["SAMPLES"][2*seat-1]
        sampled += t <= end and int(seq) != 0
        arrived += t > end and int(seq) != 0
        for k in ("CREDIT", "FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                  "ACTIVE", "SAMPLE", "STATE", "WORLD"):
            if k in ("FLAGS", "CELLS") and k not in f:
                continue
            row = next(log)
            if k == "ACTIVE":
                mask = int(row[2])
                require(mask == (13 if loss.absent <= t < loss.joined else 15)
                        or loss.close < t < loss.absent and mask == 13, f"Wrong {name} active mask")
                active.append((t, mask))
                values = [str(mask)]
            else:
                values = [seq] if k == "SAMPLE" else f[k]
            require(row == [k, str(t), *values], f"{name} divergent {k} at {t}")
        row = next(log, None)
        if seat == 1 and row and row[0] == "DRIVERS":
            require(row[1] == str(t), "Misplaced atomic drivers")
            bindings.append((t, tuple(map(int, row[2:]))))
            row = next(log, None)
        if original and t == stop:
            require(row == ["CLOSE", *map(str, (t, loss.pin, loss.pair, loss.ns))], "Missing close at WORLD")
            row = next(log, None)
        elif t % 3 == 0 and t < CEILING and (not fresh or mask == 15):
            key = pilot.command(t, f) if t <= end else 0
            n = len(sent)+1
            require(row == ["INPUTT", *map(str, (n, key, t, AXIS))], f"{name} wrong timed command at {t}")
            sent[n] = t, key
            row = next(log, None)
        t += 1
    while row:
        n = len(sent)+1
        require(not original and row == ["INPUTT", str(n), "0", "0"] and commits.get((owner, n)) == stop,
                f"Invalid {name} shutdown")
        sent[n] = 0, 0
        row = next(log, None)
    require(not levels and not any(membership.values()) and sent.get(1) == (0, 0)
            and sent == received[owner], f"Missing {name} membership or relay history")
    require(sampled >= (max(3, (end-loss.joined+1)*.8) if fresh else min(stop, end)*.8)
            and (not arrival or arrived >= 12),
            f"Short {name} sample timeline")
    if seat == 1:
        ready = (15, *loss.new, *loss.new)
        # A new owner may be announced before its first ready heartbeat.
        expected = [(15, *loss.old, *loss.old), (13, *loss.empty, *loss.empty)]
        source = bindings[:-1] if arrival else bindings
        if len(source) == 4:
            expected.append((13, *loss.new, *loss.empty))
        expected.append(ready)
        require([v for _, v in source] == expected and source[0][0] == 1
                and loss.close <= source[1][0] <= loss.absent+2
                and loss.absent+VACANT-1 <= source[2][0] <= source[-1][0] <= loss.joined+2
                and (not arrival or bindings[-1] == (end+1, ready)),
                "Missing atomic driver turnover")
    masks = boat.changes(active)
    require([m for _, m in masks] in ([[15], [13, 15]] if fresh else [[15]] if original else [[15, 13, 15]]),
            f"Repeated {name} vacancy")
    return dict(owner=owner, samples=sampled, arrival_samples=arrived, active=masks,
                roster_changes=changes, drivers=bindings)


def authority(peers, clock, frames, loss, ops):
    """Reconcile the relay's last delivered WORLD with the native step in flight."""
    for field in ("active", "roster_changes"):
        require(peers["p1"][field] == peers["p3"][field] == peers["p4"][field],
                f"Disagreement on {field} during P2 turnover")
    host = peers["p1"]
    inactive = clock["closed_world"]+1
    require(host["active"][1] == (inactive, 13)
            and host["roster_changes"][loss.absent] == inactive
            and host["roster_changes"][loss.joined] <= clock["join_world"]+1,
            "Roster or ACTIVE disagrees with relay clock")
    t = loss.absent-1
    # CLOSED can land between the keyboard and clone polls. The actor
    # table is then one step behind the relay, but P2 reads the explicit
    # zero release, not an old command. Require no #23 operation at all.
    if "release_primary_ns" in clock:
        # loss.close is the last WORLD seen on P2's socket, which can
        # trail the relay. The relay's CLOSED and ACTIVE must agree.
        require(t == inactive and host["drivers"][1][0] == t and
                clock["release_primary_ns"] and
                clock["release_primary_ns"] < clock["closed_ns"] < clock["old_poll_ns"] <
                clock["old_frame_ns"] and frames[t]["SAMPLES"][2:4] == ["0", "0"] and
                frames[t]["KEYS"][1] == "0" and not any(op[0] == t for op in ops),
                "Unproven P2 release overlap")
        clock.update(overlap=t, released_neutral=True)
        return t
    # A retained active sample must have been polled before CLOSED.
    require(clock["old_poll_ns"] and clock["old_poll_ns"] < clock["closed_ns"],
            "Old P2 polled after relay release")
    if t == loss.close or any(op[0] == t and op[2] == FADE for op in ops):
        return None
    # One old actor can already have polled at the instant of release.
    # Accept that one missing radial only with the sampled old input, a
    # release inside that very step and independently observed lost binding.
    g, n = map(int, frames[t]["SAMPLES"][2:4])
    require(inactive <= t and host["drivers"][1][0] <= t and g == loss.old[1] and n
            and clock["closed_ns"] < clock["old_frame_ns"]
            and not any(op[0] == t for op in ops), "Unproven P2 authority overlap")
    clock.update(overlap=t, old_sample=(g, n))
    return t


def party(frames, loss, end, again, *, released=None):
    for t, f in frames.items():
        vacant = loss.absent <= t < loss.joined
        # A fresh owner on this direct route enters at cap. Never attribute
        # that discontinuity to healing the old actor or to a respawn.
        second = -1 if vacant else 30 if t >= loss.joined else 12
        expected = (12, second, 12, 12, 30, 0 if vacant else 30, 30, 30)
        require(f["LIFE"] == ["0"]*5 and hp(f) == expected and f["SCENE"] == f["EGATE"] == ["0"]
                and f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["WORLD"][3] == "0",
                f"Interrupted party at {t}")
        if vacant:
            require(pose(f)[0] == pose(f)[1], "Not the P2 vacancy placeholder")
        if t > end:
            require(f["KEYS"][:4] == ["0"]*4, "Non-neutral destination")
        if t == 1 or t == end+1:
            require(all(math.dist(p, boat.SPAWN[MAP if t == 1 else TARGET]) < 3 for p in pose(f)),
                    "Wrong party spawn")
        if loss.pin-1 <= t < loss.absent or (again is not None and again <= t <= end):
            samples = f["SAMPLES"]
            if t == released or (again is not None and t >= again and t < loss.joined+6):
                samples = samples[:2]+samples[4:]
            require(all(map(int, samples)), f"Unpaired active seat at {t}")
    require(math.dist(pose(frames[loss.joined])[1], GATE) > INNER and
            any(INNER < math.dist(pose(frames[t])[1], GATE) < OUTER and
                 int(frames[t]["SAMPLES"][2]) == loss.new[1] for t in range(max(again or 0, loss.joined), end)),
            "Missing neutral replacement in the fade band")


def actor_logs(path, frames, end):
    """Native actor leases and relay generations are independent namespaces."""
    xyz = {t: pose(frames[t]) for t in range(1, end+1)}
    leases, steps, axes = {}, set(), set()
    for channel, tag in (("movement", "MOVE1"), ("heading", "HEADING1")):
        prior = 0
        for r in rows(path.with_suffix(f".{channel}.log")):
            t, seat, lease = map(int, r[1:4])
            require(r[0] == tag and r[4] == MAP and seat in SEATS and 1 <= t <= end and t >= prior
                    and 0 < lease < 2**64, "Wrong native movement row")
            prior = t
            i = seat-1
            owner = int(frames[t]["OWNERS"][i])
            require(owner and leases.setdefault(owner, lease) == lease, "Actor changed or moved while vacant")
            key = int(frames[t]["KEYS"][i])
            if tag == "MOVE1":
                require(seat != 1 and (t, seat) not in steps and int(r[5]) == int(r[7]) == key
                        and not key & ~int(r[6]), f"Unmatched P{seat} controls at {t}")
                origin = xyz[max(1, t-1)][i]  # vacancy STATE mirrors the P1 clone template
                require(math.dist(tuple(map(float, r[11:])), origin) < (.02 if t > 1 else 3),
                        f"Unmatched P{seat} position at {t}")
                steps.add((t, seat))
            else:
                direction = tuple(map(float, r[9:]))
                # With no sampled axis the native camera can still rotate.
                # It must be neutral and cannot count as driven movement.
                bound = (int(r[8]) == AXIS and math.dist(direction, (0, 1)) < .001 if int(r[7])
                         else key == int(r[6]) == int(r[8]) == 0 and abs(math.hypot(*direction)-1) < .001)
                require(len(r) == 11 and (t, seat) not in axes and int(r[5]) == key and bound and
                        r[6:8] == frames[t]["SAMPLES"][2*i:2*i+2],
                        f"Unbound P{seat} heading at {t}")
                axes.add((t, seat))
    return xyz, leases, steps, axes


def motion(path, frames, loss, end, again, *, released=None):
    xyz, leases, steps, axes = actor_logs(path, frames, end)
    require(len(leases) == len(set(leases.values())) == 5, "Missing or inherited native actor lease")
    for s in SEATS:
        driven = set()
        for t in range(2, end+1):
            if not int(frames[t]["OWNERS"][s-1]):
                continue
            step = math.dist(xyz[t][s-1], xyz[t-1][s-1])
            require(step <= 4 and (s == 1 or (t, s) in steps), f"P{s} discontinuity at {t}")
            if step > .01 and (t, s) in axes and int(frames[t]["KEYS"][s-1]) & 15:
                driven.add(t)
        require(len(driven) >= 30, f"No sustained P{s} travel")
        if s == 2 or (s == 1 and again is not None):
            a, b = (again, end) if s == 1 else (loss.pin, (released or loss.absent)-1)
            require(all(t in driven for t in range(a, b+1)) and
                    math.dist(xyz[b][s-1], GATE) < math.dist(xyz[a-1][s-1], GATE)-.1,
                    f"Missing driven P{s} fade")
    return leases


def life(path, stop, join=None):
    ticks = []
    placed = False
    for row in rows(path.with_suffix(".life.log")):
        if row[0] == "JOINPLACE":
            # A grounded late join can log a one-shot placement at P1.
            require(join and not placed and row[1:5] == [str(join[0]), "2", str(join[1]), "CURRENT"]
                    and math.dist(tuple(map(float, row[5:])), join[2]) < .02,
                    "Wrong late join placement")
            placed = True
        else:
            kind, t, dead, timer, ground, safe, action = row
            require(kind == "LIFE" and dead == timer == action == "0" and
                    0 <= int(ground) <= 15 and 0 <= int(safe) <= 15, "Not an all-live native LIFE row")
            ticks.append(int(t))
    require(ticks == list(range(60, stop, 60)), "Missing all-live native LIFE timeline")


def no_transfer(folder, frames, loss, paths, visit):
    """Audit the stopped source independently. This can only explain a failure."""
    final = folder/"final"
    require(len(paths) == 1 and not visit["boundary"] and list(rows(final/"maps.txt")) == [["1", MAP]]
            and not any((d/n).exists() for d in (folder, final) for n in
                        ("transition-entry.txt", "checkpoint-state.exit", "exit-proof.txt", "transition.tmp")),
            "Conflicting departure evidence")
    game = boat.committed(folder)
    require(game.snapshot == boat.committed(folder/"initial").snapshot and game.revision == 1
            and game.level == MAP and game.visited == (MAP,) and game.entry is None and game.previous is None,
            "Campaign changed without EXIT")
    log = iter(rows(final/"game.log"))
    require(next((r for r in log if r[0] == "#"), None) == ["#", "level", MAP], "Missing Boat01 baseline")
    for t in range(len(frames)+1):
        row = next(log)
        if not t:
            base = int(row[0])
        require(int(row[0]) == base+t and row[2:4] == ["mode=9", "lvl=Boat01"],
                f"Unexpected engine change at {t}")
    require(next(log, None) is None, "Trailing engine rows")
    result = dict(revision=game.revision, engine_base=base, engine_end=base+len(frames))
    for i, label in enumerate(("p1", "fresh_p2")):
        distances = {t: math.dist(pose(frames[t])[i], GATE) for t in range(loss.joined, len(frames)+1)}
        nearest = min(distances, key=distances.get)
        result[label] = dict(first_outer=next((t for t, d in distances.items() if d < OUTER), None),
                             first_inner=next((t for t, d in distances.items() if d < INNER), None),
                             minimum=(nearest, distances[nearest]),
                             first_sample=next((t for t in distances if int(frames[t]["SAMPLES"][2*i+1])), None))
    return result


def inspect(folder):
    folder = Path(folder)
    report = dict(diagnostic=True, passed=False, stage="incomplete", errors=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        require((folder/boat.MARKER).read_text() == MARKER and
                plan == manifest(plan["host"], lead_hops="lead_hops" in plan,
                                 trim=plan.get("launch")=="trim", arc=plan.get("launch")=="arc",
                                 order=plan.get("launch")=="order"),
                "Not a direct Boat interruption")
        frames = boat.host_frames(folder)
        ticks = len(frames)
        report.update(ticks=ticks, host=plan["host"], level=MAP, gate=23,
                      owners=boat.changes((t, f["OWNERS"]) for t, f in frames.items()),
                      life=boat.changes((t, f["LIFE"][0]) for t, f in frames.items()),
                      health_changes=boat.changes((t, hp(f)) for t, f in frames.items()))
        loss = turnover(folder, frames)
        paths = sorted(folder.glob("*.trace"))
        path = paths[0]
        transition = folder/"transition.txt"
        end = int(transition.read_text().split()[0]) if transition.exists() else ticks
        require(loss.joined < end <= ticks <= CEILING, "Invalid source clock")
        ops = [operation(r) for r in rows(path.with_suffix(".trace.ai"))]
        report["calls"] = [(t, r, k, v) for t, r, k, v in ops if k.startswith(("ECO_", DISPATCH)) or k == SAVE]
        report["last_instruction"] = ops[-1] if ops else None
        visit = boat.visit(path, MAP, 1, end, report)
        edges = report["edges"] = [(t, *key[1:]) for _, t, key in visit["rows"] if key[1] == 23]
        require(not any((d/n).exists() for d in (folder, folder/"final") for n in
                        ("failure.txt", "wipe.txt", "restore.txt", "restore-result.txt", "restore-previous.txt",
                         "checkpoint-state.previous", "campaign-rules-error.txt", "collectibles.entry"))
                and not (folder/"final/transition.txt").exists(), "Failure, wipe, restore or second exit")
        clock = report["clock"] = {}
        received = relay(folder, frames, loss, end, clock)
        entry = None
        if transition.exists():
            saved = report["save"] = boat.save(folder, MAP, end, frames)
            entry = saved["entry"]
        peers = report["peers"] = {}
        for seat in SEATS:
            peers[f"p{seat}"] = socket_proof(folder, frames, loss, end, entry, received, seat)
        peers["fresh-p2"] = socket_proof(folder, frames, loss, end, entry, received, 2, fresh=True)
        overlap = authority(peers, clock, frames, loss, ops)
        # Only the independently paired CLOSED -> RELEASE step was
        # undriven. Still require its native neutral MOVE1 and continuity.
        released = overlap if clock.get("released_neutral") else None
        if entry is None:
            # No arrival is claimed. Verify the entire source, including the
            # replacement, before attributing silence to the controller.
            party(frames, loss, end, None, released=released)
            leases = report["leases"] = motion(path, frames, loss, end, None, released=released)
            life(path, end+1, (loss.joined, leases[loss.new[1]], pose(frames[loss.joined-1])[0]))
            report["no_transfer"] = no_transfer(folder, frames, loss, paths, visit)
        again = controller(ops, edges, frames, loss, end, report, overlap=overlap)
        require(entry is not None and visit["boundary"] == dict(tick=end, event="EXIT", target="boat02", group=0)
                and len(paths) == 2 and ticks-end >= boat.ARRIVAL, "Missing natural EXIT or short arrival")
        require(not boat.visit(paths[1], TARGET, end+1, ticks)["boundary"], "Interrupted arrival")
        for name, stamp, actor, rule, node, value in rows(paths[1].with_suffix(".trace.ai")):
            require(name == TARGET and 1 <= int(stamp) <= ticks-end and actor == "23"
                    and not node.startswith(("ECO_", DISPATCH)), "Foreign destination request")
        boat.boat_change(folder/"game.log", end)
        require(list(rows(folder/"final/maps.txt")) == [["1", MAP], [str(end+1), TARGET]],
                "Unexpected native map timeline")
        party(frames, loss, end, again, released=released)
        leases = report["leases"] = motion(path, frames, loss, end, again, released=released)
        life(path, end, (loss.joined, leases[loss.new[1]], pose(frames[loss.joined-1])[0]))
        life(paths[1], ticks-end+1)
        _, block = boat.health_handoff.decode((folder/"checkpoint-state.exit").read_bytes(), TARGET, end)
        require(block.presence == block.continuation == 15 and
                block.rows == tuple((owner, h, 30, 110, 12) for owner, h in zip(loss.new, hp(frames[end])[:4])),
                "OHP1 did not bind the replacement")
        report.update(passed=True, stage="rearmed_transfer", arrival=end+1, health=block.rows)
    except (OSError, ValueError, TypeError, IndexError, KeyError, StopIteration, RuntimeError,
            OverflowError, struct.error) as exc:
        report["errors"].append(f"{type(exc).__name__}: {exc}")
    return report


def record(folder):
    folder = Path(folder).resolve()
    folder.mkdir()  # exclusive: never reuse an evidence directory
    (folder/boat.MARKER).write_text(MARKER)
    try:
        plan = manifest(boat.host_hash(boat.HOST), order=True)
        (folder/"route.json").write_text(json.dumps(plan, indent=2))
        boat.layout(MAP)
        clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
        with tempfile.TemporaryDirectory(prefix="oso-interrupt-") as tmp:
            work, final = Path(tmp), folder/"final"
            clean.update(OSO_PROFILE=str(work/"profile"), OSO_INPUT_AUDIT=str(folder),
                         OSO_AI_WATCH="23", OSO_MAP_LOG="1", OSO_ENTRY_TRACE="1")
            try:
                with patch.dict(os.environ, clean, clear=True):
                    asyncio.run(asyncio.wait_for(session(work, folder, plan), 120+CEILING/15))
            finally:
                boat.preserve(work, final)
                for name in ("entry-update.log", "maps.txt", "drivers.txt", "world.txt"):
                    if (work/name).is_file() and (name != "world.txt" or not list(folder.glob("*.world.log"))):
                        shutil.copyfile(work/name, final/name)
        require(boat.host_hash(boat.HOST) == plan["host"], "Host changed during recording")
    except BaseException as exc:
        (folder/"failure.txt").write_text(repr(exc))
        raise
    finally:
        result = inspect(folder)
        (folder/"diagnostic.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--audit", type=Path)
    mode.add_argument("--record", type=Path)
    args = parser.parse_args(argv)
    result = record(args.record) if args.record else inspect(args.audit)
    print(json.dumps(result, indent=2, allow_nan=False))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
