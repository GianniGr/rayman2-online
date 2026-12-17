"""Cask_30 #23: opening, dispenser return, P2 take, #20 ignition and flight.

python -B -m qa.cask_live --record
python -B -m qa.cask_live --offline DIRECTORY
python -B -m qa.cask_live --observe DIRECTORY
python -B -m qa.cask_live --record --p2-only
python -B -m qa.cask_live --offline DIRECTORY --p2-only

Only --record starts a private host. Two claimed loopback seats, no placement.
--p2-only tests the returned barrel's R5 gate without the round-3 P1 assist.
--observe is a partial route diagnostic; it cannot certify powered flight.
"""
import argparse
import asyncio
from collections import defaultdict
import json
import math
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net import host
from net.client import Client
from net.protocol import frame_key
from qa.astro_route import mailboxes, relay_inputs
from qa.shell_flight import rows
from qa.switch_live import DIRECTIONS
from world.barrel_route import item
from world.cask_reuse import BARREL, DOOR, LEVEL, OUTLET, opening
from world.profiles import require


ROOT = Path(__file__).resolve().parents[1]
FLAME = ["20", "flamme", "BNT_EnferDeDant"]
FIRE = (-19.8243, -46.4018, 18.9629)
WATCH = "20,23,26"
READ = {":".join([LEVEL, *identity]): int(identity[0]) for identity in (BARREL, FLAME)}
CONTACT = "eCond_CollidePersoZDENoWithPersoZDENo"
MODULE = "eProc_SetPersoAtModulePosition"
CHANGE = "eProc_ChangeMyComportAndMyReflex"
WAIT = "eMetaAction_FrozenWait"
SPEED = "eProc_ImposeSpeed"
STORE = "eProc_DesactivateObject"
DELTA = "eFunc_GetDeltaT"
COLLIDERS = ("eProc_SetColliderType", "eProc_SetColliderVector", "eProc_SetColliderReal")
FLIGHT = 36
TICKS = 1150
AXIS = 16385  # timed viewport +Y: UP goes south, LEFT goes east
STAGE = (-13.3, -34.0)


def hero(frame, seat):
    return tuple(map(float, frame["STATE"][:3] if seat == 1 else frame["STATE"][4:]))


def steer(point, target):
    dx, dy = target[0]-point[0], target[1]-point[1]
    return DIRECTIONS[round(math.atan2(dx, -dy)*4/math.pi) % 8] if dx or dy else 0


class Pilot:
    """Two independent clients can compute both masks from the same public poses."""

    def __init__(self, *, replay_round2=False, p2_only=False):
        require(not (replay_round2 and p2_only), "Cannot combine pilot revisions")
        self.p2_only = p2_only
        self.launch_clips = (92,) if replay_round2 else (96, 92)
        self.outlet = self.stopped = None
        self.inside = 0
        self.cleared = False
        self.take = self.near = None
        self.flying = False

    def wake(self, p1, barrel):
        # Historical P1 assist for the old mode-0 selector. Skim the north side
        # facing east, rather than walking head-on into P1's own take ZDE.
        # Hold across the eight-step poll, then leave the lane before P2.
        distance = math.dist(p1, barrel)
        if self.inside < 12:
            if distance < 3:
                self.inside += 1
                return 0
            self.inside = 0
            dx = barrel[0]-p1[0]
            if abs(dx) > .35:
                return 4 if dx > 0 else 8
            return 1  # correct a short pass if the landing moved south
        if distance < 4 or p1[0] > barrel[0]-2:
            return 8 if p1[1]-barrel[1] > 4 else 10
        self.cleared = True
        return 0

    def commands(self, t, f):
        barrel, owner = item(f["WORLD"], BARREL)
        point = hero(f, 2)
        if self.take is None and owner != 2:
            if owner == 8 and math.dist(barrel, OUTLET) < .1 and self.outlet is None:
                self.outlet = t
            if owner == 1 and 360 <= t < 410:
                return (32 if 375 <= t < 382 else 0), 0
            if self.outlet is None:
                # Drive straight through #35; don't infer camera from the
                # falling hero's yaw. Stage outside the dispenser and P1.
                if t < 10:
                    return 0, 0
                if point[1] > -28:
                    return 0, steer(point, (DOOR[0], -29))
                return 0, steer(point, STAGE) if math.dist(point[:2], STAGE) > .7 else 0
            # #26 activation to ground I5 -> I6 was 40 steps in both
            # return timings. Do not follow the falling or stored wrapper.
            if t-self.outlet < 43 or owner != 8 or abs(barrel[2]-point[2]) > 1:
                return 0, 0
            if self.p2_only:
                # The staged south run reached <3 after ~31 applied steps.
                # Start on phase 2 so the If8 poll on phase 7 can see P2
                # moving inside the gate before stopping for the R6 take.
                first = self.outlet+43
                if t < first+(2-first) % 8:
                    return 0, 0
            elif not self.cleared:
                return self.wake(hero(f, 1), barrel), 0
            if math.dist(point[:2], barrel[:2]) < 2:
                if self.stopped is None:
                    self.stopped = t
                # Let I29 finish undisturbed. If still unclaimed, nudge
                # forward and release rather than parking forever.
                if (t-self.stopped) % 50 < 45:
                    return 0, 0
            return 0, steer(point, barrel)
        if self.take is None:
            self.take = t
        if owner != 2 or t < self.take+32:
            return 0, 0
        flame, _ = item(f["WORLD"], FLAME)
        if flame is None:
            return 0, 0
        # Stop on the actual module, not just the feet. Once moving away
        # under power, leave the waypoint turn and straight flight alone.
        # 96 is already powered. Waiting for the looping 92 lets the
        # approach timeout steer back toward the flame during takeoff.
        self.flying |= (int(f["KEYS"][9]) >> 16) in self.launch_clips
        if self.flying or self.near is not None and t-self.near < 20:
            return 0, 0
        if self.near is None and math.dist(barrel, flame) < 1.3:
            self.near = t
            return 0, 0
        return 0, steer(point, flame)


async def stream(peer, ticks, journal, *, p2_only=False):
    """Each peer pilots from its own received WORLD, STATE and KEYS."""
    journal.write(f"ID {peer.slot}\n".encode())
    peer.writer.write(b"TIMED\nHEADING\nSAMPLES\nACTIVE\nDETAILS\nKEYS\n")
    pilot, frame, last, sent, t = Pilot(p2_only=p2_only), {}, None, 0, 0

    async def send(source, mask):
        peer.seq += 1
        peer.writer.write(f"INPUTT {peer.seq} {mask} {source} {AXIS}\n".encode())
        await peer.writer.drain()

    await send(0, 0)
    while True:
        try:
            raw = await peer._line() if t else await asyncio.wait_for(peer._line(), .2)
        except asyncio.TimeoutError:
            await send(0, 0)
            continue
        if not raw:
            break
        require(not raw.startswith(b"TOKEN "), "Unexpected token")
        journal.write(raw)
        kind, stamp, *fields = raw.decode("ascii").split()
        if kind in ("TIMED", "HEADING", "LEVEL"):
            continue
        require(int(stamp) == t+1 and kind not in frame, "Broken peer clock")
        frame[kind] = fields
        if kind == "WORLD":
            t += 1
            require(frame.get("ACTIVE") == ["3"], "Lost seat")
            mask = pilot.commands(t, frame)[peer.slot-1]
            if t < ticks and (mask != last or t-sent >= 3):
                await send(t, mask)
                last, sent = mask, t
            frame = {}
    require(t == ticks and not frame, "Short peer stream")


async def session(work, logs, ticks, *, p2_only=False):
    async def capture(peer):
        with (logs/f"p{peer.slot}.log").open("xb") as journal:
            await stream(peer, ticks, journal, p2_only=p2_only)

    args = SimpleNamespace(bind="127.0.0.1", port=0, players=2, capacity=2, level=LEVEL,
                           campaign=work/"campaign.json", trace_dir=logs, frames=ticks,
                           persistent=True, record_world=True, pause_budget=0)
    stop = asyncio.Event()
    server = asyncio.create_task(host.session(work, args, stop))
    peers, tasks = [], []
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in (1, 2):
            peer = await Client.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Bad seat claim")
        tasks = [asyncio.create_task(capture(p)) for p in peers]
        await asyncio.gather(server, *tasks)
    finally:
        stop.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(p.close() for p in peers), return_exceptions=True)


def record(*, p2_only=False):
    root = ROOT/"buildlogs/evidence"
    root.mkdir(parents=True, exist_ok=True)
    logs = Path(tempfile.mkdtemp(prefix="cask-powered-", dir=root))
    print("Evidence", logs, flush=True)
    env = {k: v for k, v in os.environ.items()
           if not k.upper().startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    with tempfile.TemporaryDirectory(prefix="cask-") as work:
        # Exact READ filter in oso_observe_reaction. The separate placement
        # path requires OSO_LUM_PROBE and cannot run in an OSO_PLAYERS host.
        env.update(OSO_PROFILE=str(Path(work)/"profile"), OSO_AI_WATCH=WATCH,
                   OSO_ITEM_PROBE=",".join(READ), OSO_INPUT_AUDIT=str(logs))
        with patch.dict(os.environ, env, clear=True):
            asyncio.run(asyncio.wait_for(session(Path(work), logs, TICKS, p2_only=p2_only), 150))
    return logs


def frames_from(path):
    frames, f = {}, {}
    with path.open("rb") as source:
        for raw in source:
            key = frame_key(raw)
            require(key, f"Malformed host row after {len(frames)}")
            kind, t = key[0].decode(), key[1]
            require(t == len(frames)+1 and kind not in f, f"Bad {kind} clock at {t}")
            f[kind] = raw.decode("ascii").split()[2:]
            if kind == "WORLD":
                require({"STATE", "KEYS", "OWNERS", "SAMPLES", "LIFE", "SCENE", "EGATE"} <= f.keys()
                        and len(f["KEYS"]) == 12 and f[kind][3] == "0", f"Incomplete frame {t}")
                frames[t], f = f, {}
    require(frames and not f, "Empty or partial frames")
    return frames


def pilot_sends(frames, pilot):
    expected = {1: [], 2: []}
    for t, f in frames.items():
        for seat, mask in enumerate(pilot.commands(t, f), 1):
            sends = expected[seat]
            if t < len(frames) and (not sends or mask != sends[-1][1] or t-sends[-1][0] >= 3):
                sends.append((t, mask))
    return expected


def controls(logs, frames, *, allow_round2=True, p2_only=False):
    """Reconstruct each pilot send; match relay commit, native poll and applied keys."""
    owners = frames[1]["OWNERS"]
    require(owners[2:] == ["0", "0"], "Expected two claimed seats")
    received, commits = relay_inputs(logs, owners)
    polls = mailboxes(logs, len(frames), complete=True)
    # Match both complete streams to ONE pilot. Never switch versions
    # mid-visit, ignore a moving sample or rewrite an archived send.
    actual = {s: [v[:2] for v in received[s].values() if v[0]] for s in (1, 2)}
    version = "round4" if p2_only else "round3"
    if actual != pilot_sends(frames, Pilot(p2_only=p2_only)):
        require(not p2_only and allow_round2 and actual == pilot_sends(frames, Pilot(replay_round2=True)),
                "Input streams diverged from pilot")
        version = "round2"
    previous = [0, 0]
    for t, f in frames.items():
        require(f["SAMPLES"][4:] == ["0"]*4 and f["KEYS"][2:4] == ["0", "0"], "Foreign input")
        for i in range(2):
            seat = i+1
            gen, seq = map(int, f["SAMPLES"][2*i:2*i+2])
            applied = int(f["KEYS"][i])
            if not seq:
                require(t < 10 and not applied and not previous[i], "Missing input sample")
                continue
            source, raw, _ = received[seat].get(seq, (0, 0, 0))
            clock, lease, key = commits.get((seat, seq), (0, 0, 0))
            require(seq >= previous[i] and 0 < source <= clock < t <= source+15
                    and raw == applied == key and lease == gen == int(owners[i])
                    and polls.get((t, seat)) == (seq, gen, applied), f"P{seat} unbound input at {t}")
            previous[i] = seq
    for seat in (1, 2):
        feed = iter(rows(logs/f"p{seat}.log"))
        for header in (["ID", str(seat)], ["TIMED", "1"], ["HEADING", "1"], ["LEVEL", "1", LEVEL]):
            require(next(feed, None) == header, f"P{seat} wrong subscription or visit")
        for t, f in frames.items():
            for kind, fields in (("KEYS", f["KEYS"]), ("ACTIVE", ["3"]),
                                 ("SAMPLE", [f["SAMPLES"][2*seat-1]]),
                                 ("STATE", f["STATE"]), ("WORLD", f["WORLD"])):
                require(next(feed, None) == [kind, str(t), *fields], f"P{seat} divergent {kind} at {t}")
        require(next(feed, None) is None, "Trailing peer frames")
    require(not received[3] and not received[4], "Unexpected control stream")
    return version


def flight_clips(frames, launch, stop):
    """Validate the takeoff lead-in and looping seven-frame powered clip."""
    clips = [divmod(int(frames[t]["KEYS"][9]), 65536) for t in range(launch, stop+1)]
    first = next((i for i, (clip, _) in enumerate(clips) if clip == 92), None)
    require(first is not None and first <= 18 and clips[first] == (92, 1),
            "Missing P2 powered loop")
    for i, (clip, frame) in enumerate(clips):
        previous = clips[i-1] if i else None
        if (clip, frame) == (0, 0):
            # oso_pack_anim returns zero for an unavailable sample. Only
            # allow a single unreported boundary, never a hole mid-clip.
            require(previous in ((96, 6), (92, 7)) and i+1 < len(clips)
                    and clips[i+1] == (92, 1), f"Invalid animation gap at {launch+i}")
            continue
        require((clip == 96 and i < first and 1 <= frame <= 6)
                or (clip == 92 and i >= first and 1 <= frame <= 7),
                f"Wrong P2 flight clip at {launch+i}")
        if not previous or previous[0] != clip:
            require(frame == 1, "Invalid clip start")
            if previous and previous[0] == 96:
                require(previous[1] == 6, "Truncated takeoff")
        else:
            require(frame in (previous[1], previous[1]+1)
                    or (previous == (92, 7) and frame == 1), "Invalid clip progression")
    require({frame for clip, frame in clips[:FLIGHT+1] if clip == 92} == set(range(1, 8)),
            "Incomplete P2 powered cycle")
    return launch+first


class Visit:
    def __init__(self, logs):
        self.logs = logs
        trace, = logs.glob("*.trace")
        world, = logs.glob("*.world.log")
        self.frames = frames_from(world)
        self.edges, self.calls, self.reads = defaultdict(list), defaultdict(list), {}
        self.ignition = []
        self.entry, self.moves, self.clips = [], {}, {}
        events = iter(rows(trace))
        require(next(events, None) == ["VISIT", "1", LEVEL], "Wrong visit")
        ids = {1: (0, 0), 20: (14, 19), 23: (15, 20), 26: (16, 21), 35: (20, 26), 40: (24, 30)}
        last = 0
        for kind, tick, *r in events:
            t = int(tick)
            require(t in self.frames and t >= last, "Invalid native clock")
            last = t
            if kind == "ENTRY":
                self.entry.append((t, *r))
                continue
            require(kind == "EDGE" and r[0] == LEVEL, "Mixed or interrupted visit")
            uid, family, model, channel, old, new = map(int, r[1:])
            if uid in ids:
                require((family, model) == ids[uid], "Wrong fixed actor")
                self.edges[uid].append((t, channel, old, new))
        last = 0
        for name, tick, uid, rule, node, value in rows(trace.with_suffix(".trace.ai")):
            t = int(tick)
            require(name == LEVEL and t in self.frames and t >= last, "Invalid AI clock")
            self.calls[int(uid), t].append((int(rule), node, int(value)))
            if (uid == "20" and node in COLLIDERS or
                    uid == "23" and node == "eCond_HitByCollider" and value == "1"):
                self.ignition.append((t, node))
            last = t
        clocks, prior_reads = [], {}
        self.repeats = {}
        cages = {"CAGE_RULE": 6, "CAGE_REPEAT": 4, "CAGE_GRANT": 7}
        for kind, tick, *r in rows(trace.with_suffix(".interaction.log")):
            # Native cage records are map-first and can precede LEVEL 1.
            if kind in cages:
                require(tick == LEVEL and len(r) == cages[kind] and int(r[0]) in self.frames
                        and all(field.isdecimal() for field in r), "Invalid cage record")
                continue
            if kind == "LEVEL":
                require(r == [tick, LEVEL], "Shifted native clock")
                clocks.append(int(tick))
                prior_reads.clear()
            elif kind == "READ":
                t = int(tick)
                require(len(r) == 3 and r[0] in READ and r[1] in ("1", "2") and r[2].isdecimal(),
                        "Invalid reaction")
                key = READ[r[0]], t
                require(t in self.frames and t == len(clocks)+1, f"Mistimed reaction at {t}")
                if key in self.reads:
                    require(key[0] == 23 and t not in self.repeats and r == prior_reads[key],
                            f"Conflicting or excess reaction at {t}")
                    self.repeats[t] = self.repeat_rule(t, int(r[1]))
                    continue
                prior_reads[key] = r
                self.reads[key] = int(r[1])
        require(clocks == list(self.frames), "Incomplete native clocks")
        for (uid, t), events in self.calls.items():
            if uid == 23:
                for rule in (0, 1):
                    count = events.count((rule, MODULE, -1))
                    require(count <= 1 or self.repeats.get(t) == rule,
                            f"Unpaired module update at {t}")
        for kind, tick, seat, owner, level, *r in rows(trace.with_suffix(".movement.log")):
            if seat == "2":
                t = int(tick)
                require(kind == "MOVE1" and level == LEVEL and len(r) == 9
                        and t == len(self.moves)+1, "Invalid P2 motion clock")
                self.moves[t] = int(owner), *map(int, r[:3])
                self.clips[t] = int(r[5])
                if t > 1:
                    prior = self.frames[t-1]
                    require(math.dist(tuple(map(float, r[6:])), hero(prior, 2)) < .001,
                            f"Stale P2 pose at {t}")
        require(len(self.moves) == len(self.frames), "Short P2 movement log")

    def repeat_rule(self, t, seat):
        """A second reaction must have a second complete non-transitioning AI pass."""
        calls = self.calls[23, t]
        xyz, flags, tag = self.barrel(t)
        require(flags == 6 and tag == seat*16 and math.dist(xyz, hero(self.frames[t], seat)) < 3
                and not any(e[0] == t for e in self.edges[23]), f"Unbound repeat at {t}")
        clear, turn = "eCond_IsCustomBitSet", "eProc_RotatePersoAroundX"
        hold = [(1, clear, 0), (1, MODULE, -1), (1, turn, -1), (1, "eCond_HitByCollider", 0)]
        if calls == hold*2:
            return 1
        # R3 followed by the I3 schedule. Camera updates after the module
        # are conditional, so the two passes need not be byte-identical.
        flight = [(1, "eCond_CollideWithNothing", 1), (1, "eCond_Not", 0),
                  (1, clear, 0), (1, "eCond_Ou", 0), (0, DELTA, -1), (0, clear, 0),
                  (0, MODULE, -1), (0, turn, -1)]
        for _ in range(2):
            require(calls[:len(flight)] == flight, f"Uncorroborated repeated reaction at {t}")
            calls = calls[len(flight):]
            while calls and calls[0][0] == 0:
                _, name, value = calls[0]
                require((name == "eCond_Lesser" and value in (0, 1))
                        or (name.startswith("eProc_Cam_") and value == -1),
                        f"Unexpected repeated schedule at {t}")
                calls = calls[1:]
        require(not calls, f"Extra reaction at {t}")
        return 0

    def hold_ticks(self, start, end):
        # Preserve event multiplicity. A second verified call never
        # contributes a second world tick or fills a missing neighbour.
        return [t for t in range(start, end+1) for _ in range(1+(self.repeats.get(t) == 1))]

    def ticks(self, node, value=-1, rule=1, uid=23):
        return [t for (actor, t), calls in self.calls.items() if actor == uid
                for event in calls if event == (rule, node, value)]

    def chain(self, uid, t, *events, rule=1):
        wanted = [(rule, e, -1) if isinstance(e, str) else (rule, *e) for e in events]
        calls = self.calls[uid, t]
        names = {e[1] for e in wanted}
        require([e for e in calls if e[0] == rule and e[1] in names] == wanted,
                f"Wrong #{uid} rule {rule} sequence at {t}: {events}")

    def barrel(self, t):
        f = self.frames[t]
        actor, = [v.split(",") for v in f["WORLD"][4:] if v.startswith("23,")]
        require(actor[:3] == BARREL, f"Wrong barrel at {t}")
        return (tuple(map(float, actor[6:9])), int(actor[3]) & 7,
                int(actor[9]) if len(actor) == 10 else 0)

    def unoccupied(self, t):
        platforms = self.frames[t].get("PLATFORM", ())
        return [v.split(",")[-1] for v in platforms if v.startswith("23,")] == ["R0"]

    def observe(self, *, p2_only=False):
        held = []
        for t, f in self.frames.items():
            xyz, seat = item(f["WORLD"], BARREL)
            if seat == 2:
                held.append((round(math.dist(xyz, FIRE), 4), t))
        report = dict(barrel_edges=self.edges[23], repeated_updates=self.repeats,
                      flame_attempts=self.ticks(COLLIDERS[0], uid=20),
                      nearest_held_to_flame=min(held, default=None), p2_ticks=len(held))
        floors = [t for t, *edge in self.edges[23] if edge == [0, 5, 6]]
        if len(floors) >= 2:
            floor = floors[1]
            wake = next((t for t, *edge in self.edges[23] if t >= floor and edge == [1, 5, 6]), None)
            waiting = range(floor, wake or len(self.frames)+1)
            attempts = [t for t in self.ticks("eFunc_DistanceToPerso") if t in waiting]
            distances = {t: tuple(math.dist(self.barrel(t)[0], hero(self.frames[t], s))
                                  for s in (1, 2)) for t in waiting}
            report["return_gate"] = dict(
                floor=floor, wake=wake, polls=len(attempts),
                failed=sum((1, "eCond_Lesser", 0) in self.calls[23, t] for t in attempts),
                p2_only_in_range=sum(distances[t][1] < 3 <= distances[t][0] for t in attempts),
                nearest=[round(min(v), 4) for v in zip(*distances.values())],
                no_rider=sum(self.unoccupied(t) for t in waiting),
                released=sum(self.barrel(t)[1:] == (6, 128) for t in waiting),
                moving=[sum(bool(int(self.frames[t]["KEYS"][i]) & 15) for t in waiting)
                        for i in (0, 1)])
        try:
            report.update(self.prefix())
        except ValueError as exc:
            report["prefix_error"] = str(exc)
        else:
            if p2_only:
                try:
                    report["r5_geometry"] = self.p2_wake(report)
                except ValueError as exc:
                    report["r5_error"] = str(exc)
        return report

    def prefix(self):
        """Recover exactly the first two holds. Historical throws can reach here."""
        edges = self.edges[23]
        expected = [(1, 1, 5), (0, 1, 5), (0, 5, 6), (1, 5, 6), (0, 6, 4), (1, 6, 2),
                    (0, 4, 2), (1, 2, 1), (1, 1, 5), (0, 2, 7), (0, 7, 5), (0, 5, 6),
                    (1, 5, 6), (0, 6, 4), (1, 6, 2)]
        if [e[1:] for e in edges] == expected[:12]:
            raise ValueError(f"Returned #23 reached I6 at {edges[-1][0]} but never entered R6")
        require([e[1:] for e in edges[:15]] == expected, "Wrong opening/dispenser sequence")
        a, b, ready, approach, start, s, thrown, u, reset, v, drop, floor, near, take, w = (
            e[0] for e in edges[:15])
        release = thrown-1
        store, = [t for t in self.ticks(STORE) if t < take]
        (begin, *first), (end, *second) = self.entry
        (init, *door), (close, *shut) = self.edges[35]
        require(first == ["BEGIN", "40"] and second == ["END", "40"]
                and door == [0, 1, 5] and shut == [0, 5, 4]
                and a == b == init == 1 < ready <= begin < close < end < start == s
                and close < approach < start <= release-30 < release < thrown == u < store
                and store < reset == v < drop < floor <= near < take == w, "Disordered opening")
        require((begin, 0, 4, 2) in self.edges[40] and (end+1, 0, 2, 3) in self.edges[40],
                "Missing scripted entry")
        contacts = self.ticks(CONTACT, 1)
        p1, = [t for t in contacts if max(approach, end) <= t < start]
        require((p1, 0, 2, 29) in self.edges[1] and (p1, 1, 4, 13) in self.edges[1],
                "Missing P1 acceptance")
        touches = [t for t in contacts if near <= t < take and take-t <= 60]
        require(touches, "Missing fresh P2 collision")
        contact = touches[-1]
        self.chain(23, release, ("eCond_HitByCollider", 1), "eFunc_GetColliderVector", SPEED, WAIT)
        require([t for t in self.ticks(SPEED) if t < take] == [release]
                and [t for t in self.ticks(MODULE) if t <= take] == [*self.hold_ticks(start, release-1), take],
                "Incorrect native hold/throw")
        for t in (start, take):
            self.chain(23, t, CHANGE, rule=2)
        crossings = opening(self.frames, self.moves, close)
        presses = [t for t in range(1, take+1) if int(self.frames[t]["KEYS"][0]) & 32]
        require(presses and start < presses[0] <= presses[-1] < release <= presses[0]+60
                and presses == list(range(presses[0], presses[-1]+1))
                and all(self.frames[t]["KEYS"][:2] == ["32", "0"] for t in presses),
                "Missing isolated P1 throw")
        require(any(self.moves[t][3] in DIRECTIONS for t in range(floor, contact+1))
                and not self.moves[take][3], "No P2 approach and stop")
        for t in range(1, take+1):
            xyz, flags, tag = self.barrel(t)
            expected = 0 if t < start else 16 if t < release else 128 if t < take else 32
            require(flags == (0 if store <= t < reset else 6) and tag == expected,
                    f"Wrong opening carrier/storage at {t}")
            if tag in (16, 32):
                require(math.dist(xyz, hero(self.frames[t], tag//16)) < 3, f"Detached at {t}")
        require(release+8 < store and math.dist(self.barrel(release)[0], self.barrel(release+8)[0]) > 1,
                "Missing active opening throw")
        require(math.dist(self.barrel(reset)[0], OUTLET) < .01
                and math.dist(self.barrel(contact)[0], hero(self.frames[contact], 2)) < 3
                and math.dist(self.barrel(contact)[0], hero(self.frames[contact], 1)) > 3,
                "Wrong return outlet or ambiguous P2 contact")
        return dict(crossings=crossings, p1=start, release=release, storage=store,
                    reset=reset, floor=floor, wake=near, contact=contact, take=take)

    def p2_wake(self, proof):
        """Return the native R5 witness, not a prediction from distance alone."""
        floor, wake, contact, take = (proof[k] for k in ("floor", "wake", "contact", "take"))
        require(floor < wake < contact < take, "Need separate R5 wake then P2 contact")
        # The release frame itself still shows the outgoing P1 throw.
        # From the I2/R1 edge on, no approach, even between If8 polls.
        clearance = math.inf
        for t in range(proof["release"]+1, take+1):
            f = self.frames[t]
            distance = math.dist(hero(f, 1), self.barrel(t)[0])
            require(f["KEYS"][0] == "0" and distance > 3, f"P1 assisted return at {t}")
            clearance = min(clearance, distance)
        require(all(self.unoccupied(t) for t in range(floor, contact+1)),
                "Missing unoccupied #23 during approach")
        require(not any((23, t) in self.reads for t in range(proof["reset"], contact+1))
                and [t for t in self.ticks(CONTACT, 1) if proof["reset"] <= t < take] == [contact],
                "Premature or contested barrel request")
        # R5 polls only every eight ticks. R6 itself also calls Lesser;
        # bind the first comparison to DistanceToPerso and the full I6 arm.
        distance_call = (1, "eFunc_DistanceToPerso", -1)
        polls = [t for t in self.ticks(distance_call[1]) if floor < t <= wake]
        require(len(polls) >= 2 and polls[::-1] == list(range(wake, floor, -8)),
                "Incomplete returned R5 polls")
        for t in polls[:-1]:
            require(self.calls[23, t][:3] == [distance_call, (1, "eCond_Lesser", 0), (1, "eCond_Et", 0)],
                    f"Unexpected earlier R5 comparison at {t}")
        require(self.calls[23, wake][:7] == [
            distance_call, (1, "eCond_Lesser", 1), (1, "eCond_IsInComport", 1), (1, "eCond_Et", 1),
            (1, "eProc_ChangeOneCustomBit", -1), (1, "eProc_SetPersoAbsolutePosition", -1),
            (1, "eProc_ChangeMyComportReflex", -1)], "Missing true native R5 comparison")
        # The AI may read the previous pose before P2 steps. Require both
        # snapshots to identify only P2 inside the strict XYZ radius.
        def distance_at(t, seat):
            return math.dist(hero(self.frames[t], seat), self.barrel(t)[0])

        before, now = distance_at(wake-1, 2), distance_at(wake, 2)
        require(distance_at(floor, 2) > 3 and before < 3 and now < 3,
                "Missing exclusive P2 entry into R5 radius")
        return dict(polls_through_wake=len(polls), p1_min_to_take=round(clearance, 4),
                    p1=round(distance_at(wake, 1), 4),
                    p2_previous=round(before, 4), p2=round(now, 4))

    def approach(self, proof, fire, *, p2_only=False):
        """Confirm the native range gate separately from the later P2 collision."""
        floor, wake, contact, take = (proof[k] for k in ("floor", "wake", "contact", "take"))
        barrel = self.barrel(wake)[0]
        self.chain(23, wake, "eFunc_DistanceToPerso", ("eCond_IsInComport", 1),
                   "eProc_ChangeMyComportReflex")
        self.chain(23, contact, (CONTACT, 1), ("eCond_HierIsSonOfActor", 0))
        require(self.unoccupied(wake) and self.unoccupied(contact), "Missing unoccupied #23 platform")
        if p2_only:
            proof["p2_only_r5"] = self.p2_wake(proof)
            windows = [(2, floor, wake)]
        else:
            require(min(math.dist(hero(self.frames[t], 1), barrel) for t in (wake-1, wake)) < 3
                    and math.dist(hero(self.frames[wake], 2), barrel) > 3, "Unproven P1 wake")
            windows = [(1, floor, wake), (1, wake, contact), (2, wake, contact)]
        require(self.calls[23, wake][:2] == [(1, "eFunc_DistanceToPerso", -1), (1, "eCond_Lesser", 1)]
                and floor < wake < contact
                and not any(wake <= t < contact for t in self.ticks(CONTACT, 1))
                and not any(self.reads.get((23, t)) == 1 for t in range(floor, take+1))
                and not any(floor <= t <= take and new == (13 if channel else 29)
                            for t, channel, _, new in self.edges[1]), "Unproven wake or contested take")
        # HEADING1 is emitted when native joystick code actually uses
        # the submitted basis, not necessarily on every movement step.
        trace, = self.logs.glob("*.trace")
        axes = {1: set(), 2: set()}
        for kind, tick, slot, actor, level, mask, gen, seq, axis, x, y in rows(trace.with_suffix(".heading.log")):
            t, seat = int(tick), int(slot)
            require(kind == "HEADING1" and level == LEVEL and t in self.frames and seat in axes,
                    "Invalid heading record")
            if not int(mask) & 15:
                continue
            f = self.frames[t]
            require(f.get("HEADING") == ["1"] and f["KEYS"][seat-1] == mask
                    and f["OWNERS"][seat-1] == gen and int(actor) > 0
                    and f["SAMPLES"][2*seat-2:2*seat] == [gen, seq] and int(seq) > 0
                    and int(axis) == AXIS and math.dist((float(x), float(y)), (0, 1)) < .0005,
                    f"Wrong P{seat} native axis at {t}")
            axes[seat].add(t)
        for seat, first, last in ((2, 1, proof["crossings"][1]), *windows, (2, take, fire)):
            require(any(first <= t <= last for t in axes[seat]), f"Missing P{seat} axis {first}..{last}")

    def launch(self, take):
        pair = self.edges[23][15:17]
        require(pair and pair == [(pair[0][0], 0, 4, 3), (pair[0][0], 1, 2, 3)],
                "Missing powered I3/R3 after P2 take")
        launch = pair[0][0]
        hit, = [t for t in self.ticks("eCond_HitByCollider", 1) if take <= t <= launch]
        require(take+30 <= hit <= launch <= hit+1, "Unbound ignition or stale wait")
        fire, = [t for t in self.ticks(COLLIDERS[0], uid=20) if hit-1 <= t <= hit]
        require([e[1:] for e in self.edges[20] if e[0] <= fire] == [(0, 1, 2)]
                and self.reads.get((20, fire)) == 2,
                "Wrong flame or reaction seat")
        self.chain(20, fire, ("eCond_IsValidObject", 1), "eFunc_DistanceToPerso",
                   ("eCond_Lesser", 1), "eProc_ListAffectPersoTypeZDE", ("eCond_ListEmptyTest", 0),
                   "eFunc_GivePersoInList", ("eCond_IsValidObject", 1), *COLLIDERS)
        require([(t, name) for t, name in self.ignition if fire <= t <= hit] ==
                [*((fire, name) for name in COLLIDERS), (hit, "eCond_HitByCollider")],
                "Flame did not precede the barrel hit")
        # Later I4 music branches perform other equality checks. Pin the
        # contiguous typed hit *before* those and the optional turn.
        impact = self.calls[23, hit]
        start = impact.index((1, MODULE, -1))
        require(impact[start:start+7] == [
            (1, MODULE, -1), (1, "eProc_RotatePersoAroundX", -1), (1, "eCond_HitByCollider", 1),
            (1, "eCond_Different", 1), (1, "eFunc_GetColliderType", -1), (1, "eCond_Equal", 1),
            (1, "eProc_SendSoundRequest", -1)], "Missing native I4 ignition")
        waits = [t for t in self.ticks(WAIT) if take <= t <= launch]
        require(waits == ([] if hit == launch else [hit, launch]), "Wrong turn/resume")
        calls = self.calls[23, launch]
        handoff = [(1, name, -1) for name in ("eProc_ChangeComportReflex", "eProc_ChangeComport",
                                              "eProc_ChangeAction", "eProc_ChangeAction", CHANGE)]
        require([c for c in calls if c[0] == 1][-5:] == handoff, "Missing native R11/I20 handoff")
        if hit < launch:
            require((1, "eProc_ChangePersoAnySighting", -1) in self.calls[23, hit]
                    and calls.index((1, WAIT, -1)) < calls.index(handoff[0]), "Wrong waypoint turn")
        return fire, hit, launch

    def impact(self, t):
        """Check the collision/storage boundary and first post-flight return, if present."""
        self.chain(23, t, ("eCond_CollideWithNothing", 0), "eProc_SetFullPersoOrientation",
                   *COLLIDERS, STORE)
        require(self.reads.get((23, t)) == 2 and self.barrel(t)[1:] == (0, 128)
                and not any(node in (MODULE, SPEED) for _, node, _ in self.calls[23, t]),
                "Unconfirmed impact storage")
        result = dict(impact=t)
        later = self.edges[23][17:]
        if later:
            reset = later[0][0]
            require(t < reset and later[:2] == [(reset, 1, 3, 5), (reset, 0, 3, 7)]
                    and all(self.barrel(i)[1:] == (0, 128) for i in range(t, reset))
                    and self.barrel(reset)[1:] == (6, 128)
                    and math.dist(self.barrel(reset)[0], OUTLET) < .01, "Wrong powered reset")
            self.chain(26, reset, "eProc_ChangeComportReflex", "eProc_ChangeComport",
                       "eProc_ActivateObject")
            result["return_after_flight"] = reset
        return result

    def audit(self, *, allow_round2=True, p2_only=False):
        proof = self.prefix()
        take = proof["take"]
        fire, hit, launch = self.launch(take)
        self.approach(proof, fire, p2_only=p2_only)
        # If the capture includes the end of powered flight, check the
        # entire attached span. Never measure through the storage jump.
        storage = next((t for t in self.ticks(STORE) if t > launch), None)
        require(storage or len(self.edges[23]) == 17, "Post-flight edge without storage")
        stop = storage-1 if storage else launch+FLIGHT
        require(stop >= launch+FLIGHT, "Short powered flight")
        require(stop <= len(self.frames) and not any(t <= stop for t, *_ in self.edges[23][17:])
                and not any(t <= stop and new == (11 if channel else 20)
                            for t, channel, _, new in self.edges[1]), "Interrupted or P1 flight")
        require(not any(node in (SPEED, STORE, "eFunc_GetColliderVector")
                        for t in range(take, stop+1) for _, node, _ in self.calls[23, t]),
                "Throw, storage or impact during flight")
        require([t for t in self.ticks(MODULE) if take <= t <= stop] == self.hold_ticks(take, hit),
                "Broken preflight module sequence")
        self.chain(26, proof["reset"], "eProc_ChangeComportReflex", "eProc_ChangeComport",
                   "eProc_ActivateObject")
        owners = self.frames[1]["OWNERS"]
        require(min(map(int, owners[:2])) > 0 and owners[0] != owners[1], "Invalid owners")
        for t in range(1, stop+1):
            f, (lease, key, bound, active) = self.frames[t], self.moves[t]
            require(f["OWNERS"] == owners and f["SCENE"] == f["EGATE"] == ["0"]
                    and f["STATE"][3] == "1" and f["LIFE"][0] == "0" and min(map(int, f["WORLD"][:2])) > 0
                    and lease == int(owners[1]) and key == active == int(f["KEYS"][1])
                    and not key & ~bound and key in (0, *DIRECTIONS), f"Invalid party/input at {t}")
            if t > 1:
                # The barrel may issue ChangeAction before this step's P2
                # movement logger, but never before the actual handoff.
                require(self.clips[t] == int(self.frames[t-1]["KEYS"][9])
                        or t == launch and self.clips[t] == int(f["KEYS"][9])
                        and self.clips[t] >> 16 in (96, 92), f"Stale P2 clip at {t}")
                for seat in (1, 2):
                    limit = 1.2 if seat == 2 and t >= launch else .6
                    require(math.dist(hero(f, seat), hero(self.frames[t-1], seat)) < limit,
                            f"P{seat} discontinuity at {t}")
            if proof["p1"] <= t < proof["release"] or proof["contact"] < t:
                require(self.reads.get((23, t)) == (1 if t < proof["contact"] else 2),
                        f"Wrong reaction seat at {t}")
            if t < take:
                continue
            xyz, flags, tag = self.barrel(t)
            require(flags == 6 and tag == 32 and math.dist(xyz, hero(f, 2)) < 3,
                    f"Lost P2 attachment at {t}")
            if p2_only:
                require(f["KEYS"][0] == "0" and math.dist(xyz, hero(f, 1)) > 3,
                        f"P1 entered P2 carry or flight at {t}")
            if t <= fire:
                flame, _ = item(f["WORLD"], FLAME)
                require(flame and math.dist(flame, FIRE) < .01, f"Missing fixed flame at {t}")
            if t > launch:
                schedule = (DELTA, ("eCond_IsCustomBitSet", 0), MODULE)
                self.chain(23, t, *(schedule * (1+(self.repeats.get(t) == 0))), rule=0)
        require(min(math.dist(self.barrel(t)[0], FIRE) for t in (fire-1, fire)) < 1.81
                and sum(bool(self.moves[t][3]) for t in range(take, fire)) >= 25,
                "Missing controlled approach to flame")
        loop = flight_clips(self.frames, launch, stop)
        for end in (launch+FLIGHT, stop):
            travel = math.dist(hero(self.frames[launch], 2), hero(self.frames[end], 2))
            barrel = math.dist(self.barrel(launch)[0], self.barrel(end)[0])
            require(min(travel, barrel) > 4 and math.dist(hero(self.frames[launch], 1),
                    hero(self.frames[end], 1)) < .5, "Insufficient independent powered travel")
        terminal = self.impact(storage) if storage else {}
        version = controls(self.logs, self.frames, allow_round2=allow_round2, p2_only=p2_only)
        return dict(proof, flame=fire, hit=hit, launch=launch, loop=loop, flight_ticks=stop-launch,
                    pilot=version, repeated_updates=self.repeats, last_attached=stop,
                    p2_distance=round(travel, 3), barrel_distance=round(barrel, 3), **terminal)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--p2-only", action="store_true",
                     help="Require a P2-only R5 wake after the scripted P1 throw (P133)")
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--offline", type=Path)
    mode.add_argument("--observe", type=Path)
    args = cli.parse_args()
    visit = Visit(record(p2_only=args.p2_only) if args.record else args.offline or args.observe)
    if args.observe:
        print("OBSERVATION ONLY", json.dumps(visit.observe(p2_only=args.p2_only)))
    else:
        result = visit.audit(allow_round2=not args.record, p2_only=args.p2_only)
        label = "P2-only R5 and powered flight" if args.p2_only else "P2 powered flight"
        print("PASS Cask_30", label, json.dumps(result))


if __name__ == "__main__":
    main()
