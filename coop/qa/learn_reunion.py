"""Learn_10 #51: four claimed sockets and the fixed hero, normal first play.

python -B -m qa.learn_reunion --layout
python -B -m qa.learn_reunion --entry-check PRIOR
python -B -m qa.learn_reunion --record NEW_DIRECTORY --direct
python -B -m qa.learn_reunion --record NEW_DIRECTORY --from-entry PRIOR
python -B -m qa.learn_reunion --audit DIRECTORY [--from-entry PRIOR]
python -B -m qa.learn_reunion --inspect DIRECTORY

Only --record launches a private Story host. A copied Jail_20 entry starts
at arrival, never at the later checkpoint. Neither mode earns route credit.
The four sockets vote on both guides and challenge the ineligible movie
poll. Only the guide approvals may be consumed. Socket receipt does not
establish guest rendering or local camera playback.
"""
import argparse
import asyncio
from collections import defaultdict, deque
from contextlib import redirect_stdout
from functools import partial
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from abilities.early_route import (CAGE_LUM, FIRE, FIRST_CAGE, JUMP, Pilot, SecondRoute, UP,
                                   lum_contact, lum_receipt)
from campaign.compile_events import GUIDES, parse_trace
from campaign.learn_movie_fixture import DIGEST, installed
from net import host
from net.progress import Progress
from net.server import INPUT_AGE, life_for_slot
from qa import ski_ride
from qa.astro_route import INPUT_LIFETIME, mailboxes, relay_inputs
from qa.bonus_finish import applied
from qa.checkpoint_live import world_fields
from qa.ending_handoff import DIAGNOSTIC, FORBIDDEN, RULES, committed, digest, inventory, require, transfer
from qa.grapple_script import KNOWN
from qa.guide_guests import observe_votes
from qa.learn30_exit import preserve
from qa.learn30_route import steer
from qa.mask_handoff import EXE, VOTE_MASKS, clocks
from qa.opening_holds import unique_fields
from qa.opening_movies import (BIT_WRITE, CAPTION, DIFF, KILL, MAIL, MATCH, NO, OWNERS,
                               SWITCH, TEXT, WRITE, YES, contains, flag)
from qa.shell_flight import SEATS, changes, host_frames, hp, pose, rows


MAP = "Learn_10"
WATCH = "1,17,48,50,51,53"
POINT = (-66.4920044, 203.913712, -.07815)
EXIT = (-65.75898, 182.841934, .132112)  # E97: proxy d2, not the handback
# Normal 20122: measured proxy root at E98 and after the subsequent E2.
TURN = (-64.54093, 182.08841, .014935)
RETURN_POINT = (-60.0056, 179.27745, .019615)
SCOPE = "Learn_10 #51 first-play socket diagnostic"
AXIS = ski_ride.HEADING  # 16385: Up is south
SUBSCRIBE = ski_ride.SUBSCRIBE + b"FLAGS\nCELLS\nMOVIES\nVOTES\n"
IDLE, WALK = ski_ride.IDLE, (2, 1, 4, 8)
TAIL = 105
PLACE = ("eProc_FixePositionPerso", -1)
GRANT = ("eProc_SetBooleanInArray", -1)
POLL = "eCond_JustPressedBut"
RETURN = ("eProc_ChangeMyComportAndMyReflex", -1)
GROUND = ("eCond_CollideWithGround", 1)
ON = ("eProc_ActivateObject", -1)
READ = ("eFunc_GetBooleanInArray", -1)
WAIT = ("eMetaAction_FrozenWait", -1)
FRESH = (840, 841, 1092, 1095, 1133, 1174, 1188, 1399)


def entry(folder):
    """Require the actual Jail exits, the committed entry pair and the original exit bytes."""
    game = committed(folder)
    require(game.revision == 3 and game.visited == ("Jail_10", "Jail_20", MAP)
            and game.previous == "Jail_20" and game.level == MAP and game.entry == (0, 0, 0)
            and not folder.name.lower().startswith("diagnostic-") and not list(folder.glob("DIAGNOSTIC*")),
            "Expected a natural first Learn_10 entry")
    paths = sorted(folder.glob("*.trace"))
    require(len(paths) in (2, 3) and (len(paths) == 2 or
            paths[2].read_bytes().splitlines()[:1] == [b"VISIT 1 Learn_10"]), "Ambiguous prior route")
    last = 0
    for path, level, target in zip(paths, game.visited, game.visited[1:]):
        visit, = parse_trace(path.read_bytes())
        box = folder/level.lower()
        tick, name = (box/"transition.txt").read_text().lower().split()
        require(visit["level"] == level and int(tick) > last and name == target.lower()
                and visit["boundary"] == dict(tick=int(tick), event="EXIT", target=name, group=0)
                and (box/"exit-proof.txt").read_text().lower().split() == [tick, level.lower(), name, "0"],
                f"Missing prior native {level} exit")
        last = int(tick)
    raw = transfer(folder, game, last)
    landing = folder/"jail_20/transition-entry.txt"
    if landing.exists():
        require(landing.read_text().split() == [str(last), *map(str, game.entry)],
                "Jail_20 exit disagrees with committed arrival")
    require(raw == (folder/"jail_20/checkpoint-state.exit").read_bytes()
            and (folder/"jail_20/checkpoint.log").read_text().splitlines() == ["ENTRY Jail_20 PLAYER"],
            "Missing Jail_20 player arrival or replaced transfer")
    fields = world_fields(raw)
    incoming = dict(CELLS=[int.from_bytes(fields[f"42[{i}]"][-1], "little") for i in range(45)])
    require(not any(flag(incoming, k) for k in FRESH), "Pre-cleared or replay entry")
    return game, raw


def stage(source, folder):
    before, raw = entry(source)
    slot = Progress.for_campaign(source/"campaign.json", 3)
    for path in (source/"campaign.json", source/"campaign.json.recovery", slot.entry, slot.entry_reserve):
        require(not path.is_symlink(), "Redirected entry")
        shutil.copyfile(path, folder/path.name)
    game = committed(folder)
    require(game.snapshot == before.snapshot and transfer(folder, game, None) == raw
            and host.recovery_report(folder/"campaign.json", game)["selected"] == "entry",
            "Entry changed or checkpoint selected")


class Approach:
    """Steer from received WORLDs. Only #1 can satisfy #51 d3; never substitute a guest."""
    def __init__(self):
        self.early = Pilot(learn_entry=True, dialogue=True, revision=18, second_cage=True)
        self.route = self.early.lum.downstream
        self.guide = self.bank = self.shelf = False
        self.attack = self.movie = self.release = None

    def step(self, t, f):
        token = int(f["SCENE"][0])
        if "MOVIE" in f and f["MOVIE"][1] == "51" and self.movie is None:
            self.movie = t
        if self.movie:
            if not token and self.release is None:
                self.release = t
            # A bounded challenge during lock, then a fresh sample
            # after release. The intervening neutral is longer than input TTL.
            walk = 24 <= t-(self.release or self.movie) < 48
            return (WALK if walk else IDLE), AXIS
        if token >> 24 == 0xa9:
            self.guide = True
        p = pose(f)[0]
        if not self.guide:
            return (self.early.command("learn_10", token, p), 0, 0, 0), 0
        key = 0 if token or self.early.stop else self.walk(t, p, f)
        return (key, 0, 0, 0), AXIS

    def walk(self, t, p, f):
        if not flag(f, 840):
            # Follow the bend rather than cutting across the pool.
            if p[0] <= 4:
                self.bank = True
            if not self.bank:
                return steer(p, (2, 303)) | (JUMP if 11 < p[0] < 19 and t % 84 < 16 else 0)
            if math.dist(p, FIRST_CAGE) >= 11:
                return steer(p, FIRST_CAGE)
            self.attack = self.attack or t
            age = (t-self.attack) % 120
            if age < 15:
                return steer(p, FIRST_CAGE) | FIRE
            return FIRE if 42 <= age < 51 or 84 <= age < 96 else JUMP if 69 <= age < 84 else 0
        reward = int(f["FLAGS"][3]), int(f["CELLS"][26])
        lum = int(f["FLAGS"][2]), int(f["CELLS"][43]), int(f["CELLS"][36])
        if not flag(f, 1399):
            # Keep the original jump cadence and fresh Space edges for
            # #79's local prompt, with the supplied rather than inferred axis.
            pickup = self.early.lum
            pickup.started, pickup.sample, pickup.course = True, None, steer(p, CAGE_LUM)
            return pickup.step(self.early, p, 0, reward, lum)
        route = self.route
        # I3 can immobilize Ray immediately inside d6, before he reaches
        # SecondRoute's narrower destination. Coast once clear of the lip.
        if route.path[route.index][0] == "south_shelf" and p[2] > -.8 and math.dist(p, POINT) < 4.5:
            self.shelf = True
        if self.shelf or route.path[route.index][0] == "tunnel":
            self.shelf = True
            return steer(p, POINT) if math.dist(p, POINT) >= 4.5 else 0
        name, target, _ = route.path[route.index]
        if name == "south_shelf" and route.glide_start is not None and p[1] < 215:
            if p[2] < -4:
                route.return_to_shelf()
                route.glide_start = route.sample = route.last = None
                return 0
            if 208.5 < p[1] < 209 and -2.2 < p[2] < -.9:
                route.age += 1
                return UP | (JUMP if route.age-route.glide_start < route.hover_release else 0)
        # Reuse the measured river ledges, settled takeoffs and two-press
        # hover, without the Lum 47 detour or the downstream shaft route.
        route.heading = -math.pi/2
        route.course = steer(p, SecondRoute.path[2][1] if route.index == 2 and not route.arrived else target)
        route.sample = None
        return route.step(self.early, p, reward, lum)


def eligible(token, movie):
    return (token >> 28 in (10, 12) or
            bool(movie and len(movie) == 3 and movie[:2] == [str(token), "51"]))


async def stream(peer, folder, ticks, profile, arm, *, work):
    seat = peer.slot
    pilot, frame, voted = Approach(), {}, set()
    status = None
    started = copied = False
    # Keep inbound bytes distinct from outbound packets and local observations.
    # Client.connect already consumed ID/TOKEN; retain only a digest of the claim.
    with (folder/f"p{seat}.rx").open("xb") as rx, (folder/f"p{seat}.tx").open("xb") as tx:
        (folder/f"p{seat}.claim").write_text(f"{seat} {hashlib.sha256(peer.token).hexdigest()}\n")
        peer.writer.write(SUBSCRIBE)
        tx.write(SUBSCRIBE)

        async def send(t=0, keys=IDLE, axis=0):
            peer.seq += 1
            suffix = f" {axis}" if axis else ""
            row = f"INPUTT {peer.seq} {keys[seat-1]} {t}{suffix}\n".encode()
            peer.writer.write(row)
            tx.write(row)
            await peer.writer.drain()

        await send()
        while True:
            try:
                raw = await peer._line() if started else await asyncio.wait_for(peer._line(), .1)
            except asyncio.TimeoutError:
                await send()
                continue
            if not raw:
                return
            require(not raw.startswith(b"TOKEN "), "Replaced claim")
            rx.write(raw)
            kind, number, *fields = raw.decode("ascii").split()
            if kind == "VOTE":
                status = tuple(map(int, (number, *fields)))
            if kind == "LIFE" or frame:
                frame[kind] = fields
            if kind != "WORLD":
                continue
            started, t = True, int(number)
            token = int(frame["SCENE"][0])
            movie = frame.get("MOVIE")
            if seat == 2:
                with (folder/"identity.log").open("ab") as ids:
                    for name in ("leases", "drivers"):
                        ids.write(b"%s %d %s\n" % (name.encode(), t, (work/(name+".txt")).read_bytes().strip()))
                if movie and not copied and status and status[1:] == (token, 15, 15):
                    decision = (work/"skip.txt").read_bytes()
                    if decision.split()[1] == str(token).encode():
                        (folder/"approval").write_bytes(decision)
                        shutil.copyfile(work/"ski-vote.txt", folder/"audience")
                        copied = True
            command = pilot.step(t, frame)
            if pilot.release and t >= pilot.release+TAIL:
                if seat == 1:
                    (work/"stop").touch()
            elif t % 3 == 0 and t < ticks:
                await send(t, *command)
            if (token and token not in voted and eligible(token, movie) and status and status[0] < t
                    and status[1:] == (token, 15, VOTE_MASKS[seat-1]) and frame["ACTIVE"] == ["15"]):
                row = f"SKIP {t} {token}\n".encode()
                peer.writer.write(row)
                tx.write(row)
                await peer.writer.drain()
                voted.add(token)
            frame = {}


def record(folder, origin=None, ticks=16500):
    require(120 <= ticks <= 30000, "Use 120..30000 ticks")
    installed()
    folder = folder.resolve()
    if origin:
        require(origin.resolve() not in folder.parents, "Choose output outside the source")
        entry(origin)
    plan = dict(scope=SCOPE, source="entry" if origin else "direct", budget=ticks, host=digest(EXE),
                rules=digest(RULES), watch=WATCH, sna=DIGEST, fix=KNOWN["Fix.sna"])
    folder.mkdir()
    print("Capture", folder, flush=True)
    (folder/DIAGNOSTIC).write_text(SCOPE+"\n")
    if origin:
        stage(origin, folder)
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("R2_", "OSO_"))}
    env["OSO_INPUT_AUDIT"] = str(folder)
    original = host.engine_environment

    def watch(args, work, stop, capacity):
        return dict(original(args, work, stop, capacity), OSO_PROFILE=str(work/"profile"),
                    OSO_INPUT_AUDIT=str(folder), OSO_ENTRY_TRACE="1", OSO_AI_WATCH=WATCH)

    save = folder/"campaign.json"
    with tempfile.TemporaryDirectory(prefix="learn-", dir=folder) as tmp, \
            patch.dict(os.environ, env, clear=True), host.campaign_writer(save), \
            patch.object(host, "engine_environment", watch), \
            (folder/"accepted.log").open("x") as votes, observe_votes(votes), \
            (folder/"host.log").open("x", encoding="utf-8") as log, redirect_stdout(log):
        work = Path(tmp)
        try:
            run = ski_ride.session(work, folder, ticks, SimpleNamespace(level=MAP), "reunion",
                                   story=save, stream_fn=partial(stream, work=work))
            asyncio.run(asyncio.wait_for(run, 180+ticks/14))
        finally:
            final = folder/"final"
            preserve(work, final)
            for name in (*FORBIDDEN, "entry-update.log"):
                if (work/name).is_file():
                    shutil.copyfile(work/name, final/name)
    require(digest(EXE) == plan["host"] and digest(RULES) == plan["rules"], "Host or rules changed")
    plan["files"] = inventory(folder)
    (folder/"handoff.json").write_text(json.dumps(plan, indent=2))


def timeline(visit, report):
    require(visit["level"] == MAP and not visit["boundary"] and not visit["entries"]
            and not visit["placements"], "Unexpected visit, placement or departure")
    edges = defaultdict(list)
    scenes, autos, intro = [], [], []
    for line, t, (_, uid, family, model, channel, a, b) in visit["rows"]:
        if not channel:
            edges[uid].append((t, a, b))
        if uid in (1, 48, 50, 51, 53):
            require((family, model) == {1: (0, 0), 48: (20, 28), 50: (21, 30),
                    51: (20, 29), 53: (22, 31)}[uid], "Wrong reunion actor")
        if line in visit["applied"]:
            op, group, token = visit["applied"][line]
            intro.append((uid, family, model, channel, a, b, op, group, token))
        elif line in visit["automatic"]:
            op, actor, token = visit["automatic"][line]
            if actor not in GUIDES:
                autos.append((t, op, actor, token))
        else:
            continue
        scenes.append((t, token if op != "END_SCENE" else 0))
    require(intro == [(49, 20, 29, 0, 1, 6, "SCENE", 3, 1),
                      (49, 20, 29, 0, 4, 2, "END_SCENE", 3, 1)] and scenes[0] == (1, 1),
            "Missing native #49 intro and release")
    guide = visit["dialogue"]
    expected = [(uid, e) for uid in (54, 79) for e in ["BEGIN"]+["NEXT"]*(GUIDES[uid][2]-1)+["END"]]
    require([(r["actor"], r["event"]) for r in guide] == expected, "Incomplete native guide sequence")
    require([e[1:] for e in edges[51]] == [(1, 3), (3, 5), (5, 4), (4, 2)],
            "Need normal #51 arm, walk, playback and E104 close")
    arm, walk, start, end = [e[0] for e in edges[51]]
    require(len(autos) == 2, "Need separate #51 release on fixed hero reflex")
    release, token = autos[1][0], autos[0][3]
    # This process has base 0: #49 consumes serial 1, each native guide
    # page consumes one more. The tagged tokens carry the low 24 bits.
    serials = [n & 0xffffff for _, n in scenes if n]
    require(guide[-1]["frame"] < arm < walk < start < end <= release
            and autos == [(start, "SCENE", 51, token), (release, "END_SCENE", 51, token)]
            and scenes[-2:] == [(start, token), (release, 0)] and token == len(guide) <= start
            and serials == list(range(1, token+1))
            and all(a < b for (a, _), (b, _) in zip(scenes, scenes[1:])), "Unpaired movie or reused token")
    # parse_trace validates the ordered E104 I10/R14, #51 I4->2, matching
    # Fix pair and attached AUTO. The controller's edge alone never releases.
    require(edges[50][:1] == [(arm, 1, 2)] and edges[53] == [(1, 1, 2)],
            "Missing babies or proxy initialization")
    captions = edges[48]
    require(captions[:1] == [(arm, 1, 2)] and [r[1:] for r in captions[1:17]] == [(2, 3), (3, 2)]*8
            and captions[17:] in ([], [(end, 2, 1), (end, 1, 2)])
            and start <= captions[1][0] and captions[16][0] <= end
            and all(a[0] < b[0] for a, b in zip(captions[1:16], captions[2:17])),
            "Missing eight timed E120 speaker cycles")
    report.update(arm=arm, walk=walk, start=start, controller_end=end, release=release,
                  token=token, captions=[r[0] for r in captions[1:17:2]],
                  caption_ends=[r[0] for r in captions[2:17:2]])
    return scenes


def native(trace, proof, ticks, visit=None):
    start, end, release = proof["start"], proof["controller_end"], proof["release"]
    ops = defaultdict(list)
    last = 0
    for level, stamp, actor, rule, name, value in rows(trace.with_suffix(".trace.ai")):
        t, uid, r, v = map(int, (stamp, actor, rule, value))
        require(level == MAP and last <= t <= ticks+1 and actor in WATCH.split(",")
                and not name.startswith(("eProc_ChangeMap", "eProc_SetMainActor", "eProc_PlayerIsDead")),
                "Foreign or interrupted AI")
        last = t
        if uid == 51 and name == POLL:
            require(r == 2 and not v and start < t <= end, "Unexpected Enter or skip")
        if (uid in (48, 51, 53) or uid == 1 and (t == release or proof["arm"] < t <= proof["walk"])
                or uid == 17 and t == 1
                or uid == 50 and t == proof["arm"]):
            ops[t, uid, r].append((name, v))
    walk = proof["walk"]
    arm = proof["arm"]
    require(READ in ops[1, 17, 1] and KILL not in ops[1, 17, 1]
            and contains_in_order(ops[arm, 50, 1], READ, READ, ("eProc_ChangeAction", -1))
            and contains_in_order(ops[arm, 51, 4], READ, SWITCH), "Missing first-play startup or I1r4")
    gate = [t for (t, uid, r), seq in ops.items() if (uid, r) == (51, 1) and proof["arm"] < t <= walk
            and contains(seq, [("eFunc_DistanceToWP", -1), ("eCond_Lesser", 1)]) and GROUND in seq]
    require(len(gate) == 1, "Missing unique F17 < d6 and C27 receipt")
    proof["ground"] = gate[0]
    if visit is not None:
        hero = [(t, channel, a, b) for _, t, (_, uid, _, _, channel, a, b) in visit["rows"]
                if uid == 1 and arm < t <= gate[0]]
        proof["shelf_grab"] = grab_receipt(hero, ops)
    # I3 can suspend at FrozenWait, after positioning and locking Ray.
    # I5 n67..128 has no such wait: never splice two passes into one.
    lock = [("eFunc_DistanceToWP", -1), ("eCond_Lesser", 1), GROUND, ON, PLACE, BIT_WRITE, BIT_WRITE, WAIT]
    if gate[0] == walk:
        lock.extend([WRITE, SWITCH])
    require(contains_in_order(ops[gate[0], 51, 1], *lock)
            and contains_in_order(ops[walk, 51, 1], WRITE, SWITCH)
            and contains_in_order(ops[start, 51, 1], WRITE, PLACE, BIT_WRITE, SWITCH),
            "Missing #51 native approach dispatch")
    for t, closing in zip(proof["captions"], proof["caption_ends"]):
        require(any(contains(ops[u, 51, 3], CAPTION) for u in (t-1, t))
                and contains(ops[t, 48, 1], MAIL) and contains(ops[t, 48, 1], [YES, SWITCH])
                and contains_in_order(ops[t, 48, 1], *MAIL, YES, SWITCH)
                and any(TEXT in ops[u, 48, 1] for u in (t, t+1))
                and contains_in_order(ops[closing, 48, 2], DIFF, YES, SWITCH),
                "Missing speaker mailbox, text or timed return")
    # P6's log doesn't expose the literal. Decode the receiver's equality
    # ladder (I2r1 n33,13,549,572,23,584). 20122 sends E2 between E98
    # and E99. The common tail at n590 copies the proxy pose back to Ray.
    signals = []
    copy = [PLACE, ("eFunc_GetPersoAbsolutePosition", -1)]
    average = ("eProc_ForcePersoAveragePosition", -1)
    wp = [PLACE, ("eFunc_GetWPAbsolutePosition", -1)]
    for action, misses, effect, first, last in (
            (3, 2, [("eProc_ChangeAction", -1)], walk, walk+1),
            (1, 0, [("eProc_ChangeAction", -1)], start, start+1),
            (97, 43, [("eCond_IsValidWayPoint", 1), *wp, average, ("eCond_IsValidObject", 1),
                      *wp, *copy], proof["captions"][-1], end),
            (98, 44, [*copy, average, *copy], proof["captions"][-1], end),
            (2, 1, [("eProc_DisplayShadow", -1), ("eProc_ChangeAction", -1), *copy],
             proof["captions"][-1], end),
            (99, 45, [KILL], end-2, end+1)):
        branch = MAIL+[NO]*misses+[YES]
        hits = [t for t in range(first, last+1) if contains(ops[t, 53, 1], branch)]
        require(len(hits) == 1 and (not signals or hits[0] > signals[-1])
                and contains_in_order(ops[hits[0], 53, 1], *branch, *effect), f"Missing #53 action {action}")
        if action in (97, 98, 2, 99):
            require(any(contains(ops[u, 51, 3], [*MATCH, ("eCond_IsPersoActive", 1), WRITE])
                        for u in (hits[0]-1, hits[0])), f"Missing #51 sender for {action}")
        signals.append(hits[0])
    cleanup = ops[end, 51, 3]
    e104 = [TEXT, DIFF, *MATCH, *([NO]*4), YES]
    hand = [("eProc_ChangeComport", -1), ("eProc_ChangeComportReflex", -1), BIT_WRITE, BIT_WRITE]
    require([t for (t, uid, r), seq in ops.items() if uid == 53 for op in seq if op == KILL] == signals[-1:]
            and contains(cleanup, e104) and contains(cleanup, hand)
            and contains_in_order(cleanup, *e104, ON, *hand, SWITCH)
            and RETURN in ops[release, 1, 1], "Missing E104 / Fix handback receipt")
    grants = [t for (t, uid, r), seq in ops.items() if uid == 51 for op in seq if op == GRANT]
    require(grants == [end+1] and GRANT in ops[end+1, 51, 1], "Missing native #51 completion write")
    proof.update(proxy_receipts=signals, grant=end+1)
    return {t for (t, uid, r), seq in ops.items() if (uid, r) == (51, 2) and (POLL, 0) in seq}


def contains_in_order(seq, *expected):
    it = iter(seq)
    return all(op in it for op in expected)


def grab_receipt(hero, ops):
    """Fix hover -> catch -> hang -> climb -> idle, on the same actor."""
    grabs = [j for j, edge in enumerate(hero) if edge[1:] == (0, 5, 38)]
    if not grabs:
        return None
    require(len(grabs) == 1, "Repeated P1 hover catch")
    j = grabs[0]
    edges = hero[j:j+7]
    require(j >= 2 and [e[1:] for e in hero[j-2:j+7]] == [
        (0, 27, 5), (1, 5, 3), (0, 5, 38), (1, 3, 14), (0, 38, 33), (1, 14, 6),
        (0, 33, 34), (0, 34, 2), (1, 6, 4)], "Broken P1 grab chain")
    t, reflex, hang, hanging, climb, land, idle = [e[0] for e in edges]
    speed = ("eProc_ImposeSpeedXYZ", -1)
    catch = [("eCond_ZDMCollideWithGround", 1), ("eFunc_GetHandsCollidePoint", -1),
             ("eCond_IsNullVector", 0)]
    snap = [("eProc_SetMechanicInertia", -1), ("eProc_SetMechanicSpeedLimit", -1), speed,
            ("eProc_SetPersoAbsolutePosition", -1)]
    seq = ops[t, 1, 1]
    require(hero[j-2][0] == hero[j-1][0] < t == reflex and hang == hanging == t+4
            and hang < climb <= t+42 and climb+5 <= land < climb+80 and land == idle
            and seq.count(snap[-1]) == 1 and PLACE not in seq and contains(seq, catch) and contains(seq, snap)
            and contains_in_order(seq, *catch, ("eFunc_GetCollisionVector", -1), *snap,
                                  ("eProc_SetActionReturn", -1), RETURN)
            and contains(ops[t+1, 1, 1], [speed, PLACE, ("eProc_SetZDMSizeSphere", -1), WAIT])
            and contains_in_order(ops[hang, 1, 1], WAIT, PLACE, speed, RETURN)
            and contains_in_order(ops[climb, 1, 1], ("eProc_MecSetHangingLimit", -1), SWITCH)
            and contains_in_order(ops[land, 1, 1], ("eProc_MecSetHangingOff", -1), RETURN),
            "Missing native P1 grab or climb")
    return t, climb, land


def check_landing(row, frames, scenes):
    """LANDING uses the local simulation tick and the shared occupied stand."""
    tag, stamp, mask, x, y, z, event = row
    t = int(stamp)
    point = tuple(map(float, (x, y, z)))
    require((tag, mask, event) == ("LANDING", "15", "LEARN")
            and scenes[1][0] <= t < scenes[2][0] and frames[t]["SCENE"] == ["0"]
            and all(math.dist(p, point) < .02 for p in pose(frames[t])),
            "Missing native party landing between #49 and #54")


def story(folder, mode, source, frames, scenes):
    game = committed(folder)
    final = folder/"final"
    require(not any((final/name).exists() for name in (*FORBIDDEN[1:], "restore.txt", "transition.txt",
                "restore-result.txt", "checkpoint-state.exit", "collectibles.entry")), "Restore or transfer")
    log = (folder/"host.log").read_text(encoding="utf-8").splitlines()
    recovery, = [json.loads(s[len("Campaign recovery "):], object_pairs_hook=unique_fields)
                 for s in log if s.startswith("Campaign recovery ")]
    require(game.level == MAP and recovery["level"] == MAP and not recovery["tick"]
            and recovery["revision"] == game.revision and not recovery["pending_ledger"]
            and [s for s in log if s.startswith(("Starting ", "CAMPAIGN ", "Changing level ",
                "Team wipe", "Resuming ", "Session complete"))] ==
            ["Starting Learn_10", f"CAMPAIGN {game.revision} Learn_10 1", "Session complete"],
            "Not a single fresh Story visit")
    actions = [r for r in rows(final/"checkpoint.log")
               if r[0] in ("ENTRY", "RESTORE", "REJECT", "REVISIT", "PREVIEW", "OPENING")]
    expected = []
    if mode == "direct":
        require(source is None and game.revision == 1 and game.visited == (MAP,)
                and game.previous is game.entry is None and recovery["selected"] == "map start"
                and not (final/"checkpoint-state.entry").exists() and not (final/"entry-update.log").exists(),
                "Expected fresh diagnostic start")
    else:
        require(mode == "entry" and source and recovery["selected"] == "entry"
                and recovery["entry"] == "primary", "Supply the original --from-entry folder")
        before, raw = entry(source)
        require(before.snapshot == game.snapshot and raw == transfer(folder, game, None)
                == (final/"checkpoint-state.entry").read_bytes(), "Unlinked Jail_20 entry")
        lines = (final/"entry-update.log").read_text().splitlines()
        applied(lines, MAP.lower(), raw)
        require(all(lines[n].split()[2:] == frames[1][k] for n, k in ((4, "FLAGS"), (5, "CELLS"))),
                "Wrong opening World")
        expected.append(["ENTRY", MAP, "PLAYER"])
    # OPENING ... RELEASE is the checkpoint restore gate, not a fresh arrival.
    landing, = [r for r in rows(final/"checkpoint.log") if r[0] == "LANDING"]
    require(actions == expected, "Unexpected restore or arrival")
    check_landing(landing, frames, scenes)
    return game.entry or ()


def approach(trace, frames, visit, proof):
    """The first rescue and opening grille must be earned in this visit."""
    events = [r for r in rows(trace.with_suffix(".interaction.log")) if r[0].startswith("CAGE_")]
    grant, = [r for r in events if r[0] in ("CAGE_GRANT", "CAGE_REPEAT")]
    cage = int(grant[2])
    require(grant == ["CAGE_GRANT", MAP, str(cage), "78", "840", "0", "128", "0", "1"]
            and changes((t, (int(f["FLAGS"][3]), int(f["CELLS"][26]))) for t, f in frames.items())
            == [(1, (0, 0)), (cage, (1, 128))],
            "Missing unique first cage grant")
    edges = [(t, e[1:]) for _, t, e in visit["rows"]]
    reaction = [(t, e[4:]) for t, e in edges if e[:4] == (78, 27, 36, 0)]
    (broken, prior), = [(t, a) for t, (a, b) in reaction if a in (2, 5) and b == 3]
    # CAGE_RULE reports the whole MakeCharacterReact, not each intermediate
    # EDGE. Both a direct hit (2) and a wounded cage (5) can enter rescue.
    chain = [(t, pair) for t, pair in reaction if t >= broken]
    result = next(b for t, (_, b) in reversed(chain) if t == broken)
    rules = [r for r in events if r[:4] == ["CAGE_RULE", MAP, str(broken), "78"]]
    require([pair for _, pair in chain] == [(prior, 3), (3, 7), (7, 8), (8, 4)]
            and chain[1][0] <= cage == chain[2][0]
            and len(rules) == 1 and len(rules[0]) == 8 and rules[0][-1] in ("0", "1")
            and rules[0][4:7] == [str(prior), str(result), "1"],
            "Missing native P1 cage reaction")
    pending = None
    hits = []
    for row in rows(trace.with_suffix(".impact.log")):
        if row[0] != "IMPACT" or row[3] != "78" or row[6] not in ("CWRITE", "CREAD"):
            continue
        t = int(row[2])
        require(row[1] == MAP and row[4:6] == ["27", "36"] and row[7:] == ["10", "1", "1"],
                "Unowned or non-P1 cage contact")
        if row[6] == "CWRITE":
            pending = t
        else:
            if pending and 0 <= t-pending <= 4:
                hits.append((pending, t))
            pending = None
    writes = [at for at, read in hits if read == broken]
    require(len(writes) == 1 and writes[0] in frames and
            any(int(frames[t]["KEYS"][0]) & FIRE for t in range(max(1, broken-120), writes[0]+1)),
            "Missing native P1 FIRE and cage break")
    samples = {t: (int(f["FLAGS"][2]), int(f["CELLS"][43]), int(f["CELLS"][36]))
               for t, f in frames.items()}
    lum = lum_receipt(samples, cage, onward=True)
    hit, grille = lum["hit"], lum["grille"]
    lum_contact(trace.with_suffix(".credit.log").read_text().splitlines(), hit, 1)
    require(grille and hit < grille < proof["arm"] and (hit, (81, 9, 13, 0, 3, 2)) in edges
            and (grille, (77, 27, 40, 0, 4, 3)) in edges, "Missing first Lum or native grille")
    proof.update(cage=cage, lum=hit, grille=grille)


def shelf_step(frames, t, proof):
    """Only the south lip's horizontal hover catch can exceed one unit."""
    grab = proof.get("shelf_grab")
    require(grab and grab[0] == t, f"Discontinuous P1 shelf approach at {t}")
    _, climb, land = grab
    before, snap, hang, top = (pose(frames[k])[0] for k in (t-1, t, t+1, land))
    require(math.dist(before, (-67.8, 210, -1.35)) < .5
            and math.dist(snap, (-67.8, 208.4, -1.35)) < .35
            and abs(before[0]-snap[0]) < .2 and 1 < before[1]-snap[1] < 2
            and before[2] == snap[2] and math.dist(before, POINT) > 4.5
            and math.dist(snap, POINT) > 4.5 and snap[:2] == hang[:2] and -2.2 < hang[2] < snap[2]
            and all(pose(frames[k])[0] == hang for k in range(t+1, climb+1))
            and top[2]-hang[2] > 1.5 and math.dist(top, POINT) < 4.5
            and all(int(frames[k]["KEYS"][0]) == (UP | JUMP) for k in (t-1, t))
            and all(int(frames[k]["KEYS"][8]) >> 16 == clip
                    for first, last, clip in ((t-1, t+1, 22), (t+1, climb, 20), (climb, land-1, 28))
                    for k in range(first, last)), f"Invalid P1 south shelf catch at {t}")


def movie_path(frames, proof):
    """E97 is an intermediate waypoint. Check each subsequent proxy copy."""
    _, _, wp, turn, back, _ = proof["proxy_receipts"]
    start = proof["start"]
    for first, last, target in ((start, wp, POINT), (wp, turn, EXIT), (turn, back, TURN),
                                (back, proof["release"]+13, RETURN_POINT)):
        require(first < last and all(math.dist(pose(frames[t])[0], target) < .15
                                     for t in range(first, last)), f"Wrong #53 position from {first}")


def party(frames, scenes, proof):
    start, stop, ground = proof["start"], proof["release"], proof["ground"]
    require(changes((t, int(f["SCENE"][0])) for t, f in frames.items()) == scenes,
            "Wrong shared scene timeline")
    require(len(frames) >= stop+TAIL, "Missing post-release recovery window")
    require(not any(flag(frames[1], k) for k in FRESH), "Pre-cleared or replay start")
    before = None
    for t, f in frames.items():
        health = hp(f)
        require(f["OWNERS"] == OWNERS and f["STATE"][3] == "1" and f["EXTRA"][0] == "12"
                and f["WORLD"][3] == "0" and f["LIFE"] == ["0"]*5 and f["EGATE"] == ["0"]
                and f["HEADING"] == ["1"] and f.get("VEHICLE", ["0"]*19) == ["0"]*19
                and all(0 < health[i] <= health[i+4] for i in range(4)), f"Party interrupted at {t}")
        movie = [str(proof["token"]), "51", str(start)] if start <= t < stop else None
        require(f.get("MOVIE") == movie, f"Wrong movie occurrence at {t}")
        require(not flag(f, 1188) and not (flag(f, 1133) and flag(f, 1095))
                and flag(f, 1092) == (t >= proof["grant"]), f"Changed native preconditions at {t}")
        if t < start:
            require(f["KEYS"][1:4] == ["0"]*3, "Guest command during fixed-hero approach")
        if f["SCENE"] != ["0"] or start <= t <= stop:
            require(f["KEYS"][:4] == ["0"]*4 and f["SAMPLES"] == ["0"]*8, f"Exposed input at {t}")
        p = pose(f)[0]
        if proof["arm"] < t <= ground and not math.dist(p, before) < 1:
            shelf_step(frames, t, proof)
        if ground < t < start:
            require(math.dist(p, pose(frames[ground])[0]) < .02, f"Moved P1 during I3/I5 lock at {t}")
        before = p
    require(math.dist(pose(frames[proof["arm"]])[0], POINT) > 4.5
            and min(math.dist(pose(frames[t])[0], POINT) for t in (ground-1, ground)) < 4.5
            and all(flag(frames[ground], k) and not flag(frames[1], k) for k in (840, 1399, 1174)),
            "Missing physical approach")
    movie_path(frames, proof)


def regained(frames, stop, i, coord, sign, axes):
    """Verify ordinary travel or a late pulse spent turning into the axis."""
    points = {t: pose(frames[t])[i-1] for t in range(stop+22, stop+59)}
    origin, finish = points[stop+22], points[stop+58]
    if not (sum(stop+24 < t < stop+60 for t in axes) >= 5
            and all(math.dist(points[t], points[t-1]) < .2 for t in range(stop+23, stop+59))):
        return False
    advance = sign*(finish[coord]-origin[coord])
    if advance > .3:
        return True
    pulse = [t for t in range(stop+1, len(frames)+1) if int(frames[t]["KEYS"][i-1])]
    if not pulse or not (stop+24+INPUT_LIFETIME < pulse[0] and pulse[-1] <= stop+55
                         and len(pulse) >= 12 and pulse == list(range(pulse[0], pulse[-1]+1))):
        return False
    last = pulse[-1]
    distance = math.dist(origin[:2], finish[:2])
    if not (distance > .3 and advance > .5*distance
            and all(math.dist(points[t], origin) < .02 for t in range(stop+22, pulse[0]))
            and all(int(frames[t]["KEYS"][i-1]) == WALK[i-1] for t in pulse)):
        return False
    # KEYS contains one-based actor +X yaw. Forward is local -Y. Require
    # convergence under authenticated input and three shrinking, aligned
    # steps of momentum immediately after the return to neutral.
    alignment = []
    for t in range(last-2, last+1):
        yaw = int(frames[t]["KEYS"][3+i])
        if t not in axes or not 1 <= yaw <= 65536:
            return False
        angle = (yaw-1)*math.tau/65536
        direction = math.sin(angle), -math.cos(angle)
        alignment.append(sign*direction[coord])
    if not (0 < alignment[0] < alignment[1] < alignment[2] and alignment[2] > math.sqrt(.5)):
        return False
    previous = .2
    for t in range(last+1, last+4):
        dx, dy = (points[t][j]-points[t-1][j] for j in (0, 1))
        step = math.hypot(dx, dy)
        if not (0 < step < previous and dx*direction[0]+dy*direction[1] > .99*step):
            return False
        previous = step
    return True


def movement(trace, frames, proof):
    leases, steps, axes = {}, {i: 0 for i in (2, 3, 4)}, defaultdict(set)
    start, stop = proof["start"], proof["release"]
    for row in rows(trace.with_suffix(".movement.log")):
        if row[0] != "MOVE1":
            continue
        t, i, lease = map(int, row[1:4])
        require(len(row) == 14 and row[4] == MAP and i in steps and t == steps[i]+1
                and lease == i and leases.setdefault(i, lease) == lease
                and row[5] == row[7] == frames[t]["KEYS"][i-1] and not int(row[7]) & ~int(row[6]),
                f"Lost guest lease/dispatch at {t}")
        if start < t <= stop or stop+18 <= t <= stop+60:
            require(math.dist(tuple(map(float, row[11:])), pose(frames[t-1])[i-1]) < .02,
                    f"Displaced guest P{i} at {t}")
        steps[i] = t
    require(set(steps.values()) == {len(frames)}, "Incomplete guest movement clock")
    for tag, tick, slot, actor, level, mask, gen, seq, axis, x, y in rows(trace.with_suffix(".heading.log")):
        t, i, lease = map(int, (tick, slot, actor))
        require(tag == "HEADING1" and level == MAP and i in SEATS and t in frames and
                lease == i and leases.setdefault(i, lease) == lease, "Replaced player actor")
        if not int(mask) & 15 or t < proof["arm"]:
            continue
        require(not start < t <= stop and frames[t]["SAMPLES"][2*i-2:2*i] == [gen, seq]
                and int(gen) == i and int(seq) > 0 and frames[t]["KEYS"][i-1] == mask
                and int(axis) == AXIS and math.dist((float(x), float(y)), (0, 1)) < .0005,
                f"Unauthenticated native P{i} direction at {t}")
        axes[i].add(t)
    require(len(set(leases.values())) == 4 and any(proof["arm"] < t < proof["ground"] for t in axes[1]),
            "Missing P1 control before approach")
    if proof.get("shelf_grab"):
        snap, climb, _ = proof["shelf_grab"]
        require(snap-1 in axes[1] and climb-1 in axes[1], "Unsteered P1 grab")
    # At axis 16385 the challenges are north, south, east and west.
    for i, (coord, sign) in enumerate(((1, 1), (1, -1), (0, 1), (0, -1)), 1):
        require(regained(frames, stop, i, coord, sign, axes[i]), f"P{i} did not regain movement")
    proof["actor_leases"] = leases


def socket(folder, i, frames, arrival, commands, limit):
    """Reconcile the raw relay projection, including the deferred MOVIE before STATE."""
    rx = rows(folder/f"p{i}.rx", socket=True)
    tx = rows(folder/f"p{i}.tx")
    for line in SUBSCRIBE.decode().splitlines():
        require(next(tx) == [line], "Wrong subscription")
    hello = dict(TIMED=["1"], HEADING=["1"], ROSTER=["15"], GENERATIONS=OWNERS,
                 LEVEL=["1", MAP, *map(str, arrival)])
    sent, votes, ballots, names = {}, [], [], []
    row = next(tx, None)
    while row == ["INPUTT", str(len(sent)+1), "0", "0"]:
        sent[len(sent)+1] = (0, 0)
        row = next(tx, None)
    require(sent, "Missing loading input")
    for t, f in frames.items():
        packet = next(rx)
        while packet[0] != "LIFE":
            kind, *fields = packet
            if kind == "VOTE":
                require(len(fields) == 4 and 0 < int(fields[0]) == t-1, "Unpaired vote")
                votes.append(tuple(map(int, fields)))
            elif kind == "NAME":
                require(t == 1 and fields[0] in OWNERS and fields[1:] == ["Player", fields[0]], "Roster change")
                names.append(fields[0])
            else:
                require(t == 1 and hello.pop(kind, None) == fields, f"Unexpected P{i} {kind}")
            packet = next(rx)
        life = f"LIFE {t} {' '.join(f['LIFE'])}\n".encode()
        require(not hello and names == OWNERS and packet == life_for_slot(life, i).decode().split(),
                "Incomplete LIFE or identity")
        for kind in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS",
                     "ACTIVE", "VEHICLE", "SAMPLE", "MOVIE", "STATE", "WORLD"):
            if kind in ("VEHICLE", "MOVIE") and kind not in f:
                continue
            value = (["15"] if kind == "ACTIVE" else [f["SAMPLES"][2*i-1]] if kind == "SAMPLE" else f[kind])
            require(next(rx) == [kind, str(t), *value], f"P{i} divergent {kind} at {t}")
        if t % 3 == 0 and t < limit:
            keys, axis = commands[t]
            key, n = keys[i-1], len(sent)+1
            require(row == ["INPUTT", str(n), str(key), str(t)]+([str(axis)] if axis else []),
                    f"P{i} pilot mismatch at {t}")
            sent[n] = (t, key)
            row = next(tx, None)
        if row and row[:2] == ["SKIP", str(t)]:
            require(row[2:] == f["SCENE"] and votes and votes[-1][0] < t
                    and votes[-1][1:] == (int(row[2]), 15, VOTE_MASKS[i-1])
                    and eligible(int(row[2]), f.get("MOVIE")), "Unpaired or stale ballot")
            ballots.append((t, int(row[2])))
            row = next(tx, None)
    require(row is None and next(rx, None) is None, "Trailing socket data")
    return votes, ballots, sent


def approvals(folder, scenes, statuses, ballots, polls, proof):
    decisions = rows(folder/"accepted.log")
    applied_rows = rows(folder/"final/skip-applied.txt")
    votes = iter(statuses)
    tick, token, mask, yes = next(votes)
    require(1 <= tick < scenes[1][0] and (token, mask, yes) == (1, 15, 0), "Unexpected #49 ballot")
    pages = [(t, token, after[0]) for (t, token), after in zip(scenes[1:], scenes[2:]) if token]
    for index, (first, token, until) in enumerate(pages):
        steps = [next(votes) for _ in VOTE_MASKS]
        require([v[1:] for v in steps] == [(token, 15, m) for m in VOTE_MASKS]
                and first <= steps[0][0] and steps[-1][0] < until,
                "Wrong vote occurrence or audience")
        last = steps[-1][0]
        for i in SEATS:
            tag, *fields = next(decisions)
            at, src, seen, seat, gen, owner = map(int, fields)
            require(tag == "ACCEPT" and (seen, seat, gen, owner) == (token, i, i, i)
                    and steps[i-1][0] < src <= at <= steps[i][0] and ballots[i][index] == (src, token),
                    "Unbound accepted ballot")
        if token != proof["token"]:
            tick, *row = next(applied_rows)
            require(row == [str(token), MAP, "15"] and last <= int(tick) < until,
                    "Missing native guide vote consumption")
    decision = f"{last} {proof['token']} {MAP} 15 1 2 3 4"
    require(all(next(log, None) is None for log in (votes, applied_rows, decisions))
            and all(len(b) == len(pages) for b in ballots.values())
            and (folder/"approval").read_bytes() == (decision+"\n").encode()
            and (folder/"audience").read_bytes() == (decision+" 1 2 3 4\n").encode()
            and any(last < t <= proof["controller_end"] for t in polls),
            "Missing bound #51 unanimity, ineligible Enter poll, or unexpected skip consumption")
    proof["unanimous"] = last


def handback_reads(folder, stop, total, published, commits):
    """Prove post-release freshness on the native clock, even if WORLD lags.

    mailboxes() independently joins each poll to the latest QPC commit.
    Here also bound time since replacement in actual engine frames and
    reconstruct the native age counter, which resets on a new sequence.
    """
    clock, ages, reads = {0: 0}, {}, {}
    t = 1
    for kind, ns, *fields in rows(folder/"native.input.log"):
        if kind == "FRAME":
            clock[t] = int(ns)
            t += 1
            continue
        if not stop < t <= total:
            continue
        i, seq, gen, mask, age = map(int, fields[:5])
        if fields[5] == "OPEN":
            continue
        prev, first = ages.get(i, (None, None))
        if seq != prev:
            first = t
        ages[i] = seq, first
        at, owner, raw = commits[i, seq]
        require((t, i) not in reads and fields[5] == "OK" and (gen, mask) == (owner, raw)
                and age == t-first < INPUT_LIFETIME and 0 < at < t
                and clock[max(at, t-INPUT_LIFETIME)] <= published[i, seq] <= int(ns),
                f"Invalid native P{i} handback age at {t}")
        reads[t, i] = seq
    return reads


def samples(i, frames, sent, commits, polls, proof, reads=None):
    start, stop = proof["start"], proof["release"]
    previous, driven = 0, []
    require(any(start+24 <= src < start+48 and commits.get((i, n), (0,))[1:] == (i, WALK[i-1])
                and src <= commits[i, n][0] < stop for n, (src, _) in sent.items()),
            f"No P{i} lock challenge")
    for t, f in frames.items():
        gen, seq = map(int, f["SAMPLES"][2*i-2:2*i])
        key, poll = int(f["KEYS"][i-1]), polls.get((t, i))
        if start < t <= stop:
            require(poll is None and gen == seq == key == 0, f"Leaked P{i} movie control")
        elif t == start:
            require(isinstance(poll, tuple) and poll[1:] == (i, 0)
                    and gen == seq == key == 0, "Unsigned or moving lock step")
            n = poll[0]
            at, owner, raw = commits[i, n]
            src, mask = sent[n]
            require(n >= previous and owner == i and raw == mask == 0 and 0 < src <= at < t <= src+15,
                    "Stale or foreign entry poll")
            previous = n
        elif seq:
            at, owner, raw = commits[i, seq]
            src, mask = sent[seq]
            # Only a QPC-bound post-release read can bridge a delayed WORLD.
            # Retain the short send-to-commit bound and the server's full
            # timed window; delayed input must still be a new pilot pulse.
            fresh = t <= src+INPUT_LIFETIME or (t > stop and reads is not None
                    and reads.get((t, i)) == seq and at <= src+INPUT_LIFETIME and t <= src+INPUT_AGE)
            require(previous <= seq and owner == gen == i and 0 < src <= at < t and fresh
                    and key == raw == mask and poll == (seq, gen, key), f"Unbound P{i} control at {t}")
            previous = seq
            if t > stop and key:
                require(stop+24 <= src < stop+48 and key == WALK[i-1], "Stale post-movie input")
                driven.append(t)
        else:
            require(not key and not gen and (t < proof["arm"] or poll == "OPEN"),
                    f"Missing authenticated P{i} sample at {t}")
    require(len(driven) >= 12 and not int(frames[len(frames)]["KEYS"][i-1]), "Incomplete handback pulse")


def delivery(folder, frames, arrival, scenes, negative, proof, budget):
    ids = rows(folder/"identity.log")
    pilot = Approach()
    commands = {}
    for t, f in frames.items():
        require(next(ids) == ["leases", str(t), *OWNERS] and
                next(ids) == ["drivers", str(t), "15", *OWNERS, *OWNERS], f"Driver changed at {t}")
        commands[t] = pilot.step(t, f)
    require(next(ids, None) is None and pilot.release == proof["release"], "Wrong lease or release clock")
    writes = {i: deque() for i in SEATS}
    last, = deque(rows(folder/"native.input.log"), maxlen=1)
    received, commits = relay_inputs(folder, OWNERS, writes=writes, terminal=(len(frames), int(last[1])))
    published = {(i, seq): ns for i, log in writes.items() for ns, _, (seq, _, _) in log if seq}
    polls = mailboxes(folder, len(frames), complete=True, writes=writes, paired=frames)
    reads = handback_reads(folder, proof["release"], len(frames), published, commits)
    statuses, ballots, claims = None, {}, set()
    for i in SEATS:
        seat, claim = (folder/f"p{i}.claim").read_text().split()
        require(seat == str(i) and re.fullmatch("[0-9a-f]{64}", claim) and claim not in claims,
                "Missing or shared socket claim")
        claims.add(claim)
        votes, ballots[i], sent = socket(folder, i, frames, arrival, commands, min(budget, pilot.release+TAIL))
        require((statuses is None or statuses == votes) and
                sent == {n: (src, key) for n, (src, key, _) in received[i].items()}
                and all(at <= len(frames) for _, _, at in received[i].values()), "Divergent votes or input log")
        statuses = votes
        samples(i, frames, sent, commits, polls, proof, reads)
    approvals(folder, scenes, statuses, ballots, negative, proof)


def inspect(folder, origin=None):
    report = dict(passed=False, scope=SCOPE)
    try:
        trace, = [path for path in folder.glob("*.trace") if path.read_bytes().startswith(b"VISIT 1 Learn_10")]
        # Report raw progress even if the strict parser rejects a truncated
        # visit inside the movie. Only the parsed visit can earn a pass.
        report["controller"], report["automatic"] = [], []
        for r in rows(trace):
            if r[0] == "EDGE" and r[2:5] == [MAP, "51", "20"]:
                report["controller"].append(tuple(map(int, (r[1], *r[7:]))))
            if r[0] == "AUTO" and r[3] == "51":
                report["automatic"].append((int(r[1]), r[2], 51, int(r[4])))
        if not (folder/"handoff.json").exists() and (folder/"frames.jsonl").exists():
            # Historical traversal clocks can be global and checkpoint-offset.
            # These distances are diagnostic only and never satisfy the audit.
            closest = [math.inf]*4
            with (folder/"frames.jsonl").open() as source:
                for line in source:
                    _, level, _, xyz, *_ = json.loads(line)
                    if level.lower() == MAP.lower():
                        closest = [min(d, math.dist(p, POINT)) for d, p in zip(closest, xyz)]
            report["closest"] = [v if math.isfinite(v) else None for v in closest]
            raise ValueError("Historical traversal only; no authenticated #51 capture")
        require(len(list(folder.glob("*.trace"))) == 1, "Mixed visits")
        frames = host_frames(folder)
        report.update(ticks=len(frames), closest=[min(math.dist(pose(f)[i], POINT) for f in frames.values())
                                                for i in range(4)], last=pose(frames[len(frames)])[0])
        visit, = parse_trace(trace.read_bytes())
        plan = json.loads((folder/"handoff.json").read_bytes(), object_pairs_hook=unique_fields)
        require(plan["scope"] == SCOPE and plan["files"] == inventory(folder)
                and plan["watch"] == WATCH and plan["rules"] == digest(RULES)
                and plan["sna"] == DIGEST and plan["fix"] == KNOWN["Fix.sna"]
                and re.fullmatch("[0-9a-f]{64}", plan["host"])
                and type(plan["budget"]) is int and len(frames) <= plan["budget"] <= 30000
                and (folder/DIAGNOSTIC).read_text() == SCOPE+"\n", "Changed or invalid capture")
        clocks(trace, MAP, 0, len(frames))
        scenes = timeline(visit, report)
        arrival = story(folder, plan["source"], origin, frames, scenes)
        negative = native(trace, report, len(frames), visit)
        party(frames, scenes, report)
        approach(trace, frames, visit, report)
        movement(trace, frames, report)
        delivery(folder, frames, arrival, scenes, negative, report, plan["budget"])
        report.update(passed=True, source=plan["source"], peers=4)
    except (OSError, ValueError, TypeError, IndexError, KeyError, StopIteration, OverflowError, RuntimeError) as e:
        report["error"] = f"{type(e).__name__}: {e}"
    return report


def audit(folder, origin=None):
    report = inspect(folder, origin)
    require(report["passed"], report.get("error"))
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--layout", action="store_true")
    for name in ("record", "inspect", "audit", "entry-check"):
        mode.add_argument("--"+name, type=Path)
    route = cli.add_mutually_exclusive_group()
    route.add_argument("--direct", action="store_true")
    route.add_argument("--from-entry", type=Path)
    cli.add_argument("--ticks", type=int)
    args = cli.parse_args()
    if args.layout:
        installed()
    elif args.entry_check:
        game, data = entry(args.entry_check)
        print("Verified", game.visited, data[:4].decode(), hashlib.sha256(data).hexdigest())
    else:
        if args.record:
            if not (args.direct or args.from_entry):
                cli.error("Choose --direct or --from-entry PRIOR")
            record(args.record, args.from_entry, 16500 if args.ticks is None else args.ticks)
        elif args.direct or args.ticks is not None:
            cli.error("--direct and --ticks require --record")
        result = inspect(args.record or args.inspect or args.audit, args.from_entry)
        print(json.dumps(result, indent=2))
        if not result["passed"] and not args.inspect:
            raise SystemExit(1)
