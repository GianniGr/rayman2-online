"""Offline damage ledger for direct, four-seat Rhop_10 wipes (pilots 8/10/11).

Run with python -B -m qa.razor_damage FOLDER [...]. No flight policy, game
installation, or playback required. Only BEAM can credit a pilot with HP.
"""
import argparse
from collections import Counter, defaultdict, namedtuple
import json
import math
from pathlib import Path
from types import SimpleNamespace

from campaign.compile_events import require
from qa import razor_intermission as ri, razor_victory as victory


BUDGET = {8: 46000, 10: 46000, 11: 52000}
FIRE = 32
World = namedtuple("World", "flags hp maximum mounted seq keys")
Shot = namedtuple("Shot", "tick slot serial")
PILOT = (1, 1, 1, 1)  # seat, owner, lease, generation
CHANGE = "eProc_ChangeMyComportAndMyReflex"


def rows(path, count, width=512):
    """Bound even a torn single line. Never read a whole long stream."""
    with path.open("rb") as f:
        for n in range(1, count+2):
            line = f.readline(width+1)
            if not line:
                require(n > 1, f"empty {path.name}")
                return
            require(n <= count and len(line) <= width and line.endswith(b"\n"),
                    f"oversize or torn {path.name}:{n}")
            yield line


def small(path, count):
    return [s.decode("ascii").rstrip("\r\n") for s in rows(path, count)]


def one(folder, pattern):
    paths = folder.glob(pattern)
    path = next(paths, None)
    require(path and not next(paths, None), f"need one {pattern}")
    return path


def load(folder):
    folder = Path(folder)
    plan = folder/"route.json"
    require(plan.stat().st_size <= 1024, "oversize route")
    meta = json.loads(plan.read_bytes())
    require(meta["level"] == "Rhop_10" and meta["players"] == 4 and
            meta["pilot"] in BUDGET and meta["frames"] == BUDGET[meta["pilot"]] and
            all((folder/name).is_file() == (meta["pilot"] != 8)
                for name in ("native.input.log", "relay.input.log")), "unsupported recording")
    last, = small(folder/"wipe.txt", 1)
    first, second = small(folder/"scaling.log", 2)
    start, last = int(second.split()[2]), int(last)
    require(first == "SCALE Rhop_10 5013 20 Rhop SUN_Rhop_MK1 4 24 24 24 60 60 0 0" and
            second == f"SCALE Rhop_10 {start} 20 Rhop SUN_Rhop_MK1 4 24 18 24 45 60 0 0"
            and 5013 < start < last <= meta["frames"], "wrong arena scale or clock")
    r = SimpleNamespace(folder=folder, pilot=meta["pilot"], start=start, last=last,
                        combat=small(folder/"combat.log", 64), impact=small(folder/"impact.log", 512),
                        shots=small(folder/"shot.log", 24000), charge=small(folder/"charge.log", 1024),
                        body={}, actions={}, world={}, origins={}, pulses={}, sent={}, polls={},
                        relay=defaultdict(list), edges=defaultdict(list), pool_edges=Counter(),
                        ops=defaultdict(list), spawns={}, retired={}, places={},
                        living={}, scenes={}, collider_ticks=set())
    trace = one(folder, "*.trace")
    require(r.impact == small(trace.with_suffix(".impact.log"), 512), "mixed impact streams")
    read_native(r, trace)
    read_world(r, one(folder, "*.world.log"))
    read_inputs(r)
    read_pool(r, trace.with_suffix(".pool.log"))
    return r


def read_native(r, trace):
    lines = small(trace, 24000)
    require(lines[0] == "VISIT 1 Rhop_10" and lines[-1] == f"BOUNDARY {r.last} WIPE Rhop_10 0",
            "wrong visit or boundary")
    previous = 1
    for line in lines[1:-1]:
        p = line.split()
        if p[0] == "AUTO" and int(p[1]) < r.start:
            continue
        require(len(p) == 9 and p[0] == "EDGE" and p[2] == "Rhop_10", "foreign trace event")
        t, actor, family, model, reflex, old, new = map(int, [p[1], *p[3:]])
        require(previous <= t <= r.last, "unordered EDGE")
        previous = t
        if t < r.start:
            continue
        if actor == 20:
            require((family, model) == (16, 19) and reflex in (0, 1), "wrong boss EDGE")
            r.edges[t].append(ri.Edge(20, reflex, old, new, 4 if reflex else 25, 1))
        if (family, model, reflex, old, new) == (6, 12, 0, 1, 4):
            r.pool_edges[t, actor-65537] += 1

    for t, actions, frame, body, *_ in ri.groups(rows(r.folder/"intermission.log", 6*r.last)):
        if t < r.start:
            require(body.matches == 1 and body.root in (1, 2) and body.same == 1 and
                    (body.family, body.model) == (16, 19), f"wrong first arena boss at {t}")
            r.body[t] = body
            mutations = [e for e in actions if isinstance(e, ri.Loss) or
                         isinstance(e, ri.Event) and e.target == 20 and
                         e.op in ("SET", "MAX", "SUB", "SUBGET")]
            if mutations:
                r.actions[t] = mutations
            continue
        require(t <= r.last and frame == ri.Frame(t, 0, 0, 0, 1) and
                body[:8] == (20, 1, 1, 1, 0, 1, 16, 19) and body.init == 2 and
                body.ni == 25 and body.nr == 4 and body.life == 1 and body.tracked == body.hp,
                f"wrong native boss at {t}")
        r.body[t] = body
        if actions:
            r.actions[t] = actions
    require(t == r.last, "incomplete OSRI1")

    previous = 1
    boss_tick = r.start-1
    for line in rows(trace.with_suffix(".trace.ai"), 2500000, 192):
        level, stamp, actor, rule, op, value = line.split()
        t = int(stamp)
        require(level == b"Rhop_10" and previous <= t <= r.last, "wrong AI clock")
        previous = t
        if actor != b"20":
            continue
        op = op.decode("ascii")
        if t >= r.start:
            require(t <= boss_tick+1, f"gap in #20 AI before {t}")
            boss_tick = t
            if op == "eCond_HitByCollider":
                r.collider_ticks.add(t)
        if op in ri.SUBS + ri.SETTERS:
            require(t in r.actions and (t < r.start or op == ri.SUBS[1]),
                    f"unpaired AI HP change at {t}")
        if t in r.actions or t in r.edges or (t >= r.start and r.body[t].intel == 9):
            require(len(r.ops[t]) < 256, "oversize boss dispatch")
            r.ops[t].append((int(rule), op, int(value)))
    require(previous == boss_tick == r.last-89, "missing AI wipe tail")


def read_world(r, path):
    fields = {b"LIFE": 5, b"SCENE": 1, b"OWNERS": 4, b"VEHICLE": 19,
              b"SAMPLES": 8, b"KEYS": 12, b"STATE": 7}
    group, current, fire = {}, 1, False
    for line in rows(path, 20*r.last, 16384):
        kind, stamp, raw = line.split(None, 2)
        require(int(stamp) == current <= r.last, "broken WORLD clock")
        t = current
        if kind == b"WORLD":
            current += 1
        if kind in fields:
            parts = raw.split()
            require(kind not in group and len(parts) == fields[kind], f"ambiguous {kind} at {t}")
            group[kind] = parts
        if kind != b"WORLD":
            continue
        _, _, count, _, *entities = raw.split()
        require(len(entities) == int(count), f"wrong WORLD count at {t}")
        bosses = [e.split(b",") for e in entities if e.startswith(b"20,")]
        if t < r.start:
            # #20 is off the active root during parts of the two movies.
            b = r.body[t]
            require(len(bosses) == int(b.root == 1) and (not bosses or
                    bosses[0][1:3] == [b"Rhop", b"SUN_Rhop_MK1"] and
                    tuple(map(int, bosses[0][3:6])) == (b.flags, b.hp, b.maximum)),
                    f"first arena publication at {t}")
            dead = int(group[b"LIFE"][0])
            r.living[t] = {n: owner for n, owner in enumerate(map(int, group[b"OWNERS"]), 1)
                           if owner and not dead & (1 << (n-1))}
            r.scenes[t] = int(group[b"SCENE"][0])
            group.clear()
            continue
        require(fields.keys()-{b"VEHICLE"} <= group.keys() and group[b"SCENE"] == [b"0"]
                and group[b"OWNERS"] == b"1 2 3 4".split() and
                list(map(int, group[b"LIFE"])) == [15 if t >= r.last-89 else 0, 0, 0, 0, 0],
                f"wrong life, scene or roster at {t}")
        boss, = bosses
        require(boss[1:3] == [b"Rhop", b"SUN_Rhop_MK1"], f"foreign WORLD boss at {t}")
        mount = group.get(b"VEHICLE")
        require(not mount or mount[:7] == b"24 17 22 2 1 1 14".split(), f"wrong #24 pilot at {t}")
        mask, *others = map(int, group[b"KEYS"][:4])
        gen, seq, *passengers = map(int, group[b"SAMPLES"])
        require(0 <= mask <= 255, f"invalid key mask at {t}")
        if mask & FIRE:
            require(mount and gen == 1 and seq > 0 and not any(others+passengers) and
                    sum(e.startswith(b"25,boule_magique,OLD_boule_energ,") for e in entities) == 1,
                    f"unmounted or ambiguous pulse at {t}")
        if mask & FIRE and not fire:
            r.pulses[t] = seq, mask
            r.origins[t] = tuple(mount[7:10])
        fire = bool(mask & FIRE)
        r.world[t] = World(*map(int, boss[3:6]), bool(mount), seq, mask)
        group.clear()
    require(current == r.last+1 and not group and 0 < len(r.pulses) <= 256, "incomplete WORLD")


def read_inputs(r):
    wanted = {seq for seq, _ in r.pulses.values()}
    number = 0
    for n, line in enumerate(rows(r.folder/"peer-1.log", 20*r.last, 16384)):
        if not n:
            require(line.strip() == b"ID 1", "wrong pilot peer")
        if line.startswith(b"INPUTT "):
            seq, mask, source, heading = map(int, line.split()[1:])
            require(seq == number+1 and 0 <= heading <= 65535, "wrong INPUTT sequence")
            number = seq
            if seq in wanted:
                r.sent[seq] = mask, source
    if r.pilot == 8:  # Older diagnostic predates the two host input streams.
        return
    t = 1
    for filename in ("native.input.log", "relay.input.log"):
        previous = 0
        for line in rows(r.folder/filename, 6*r.last):
            kind, ns, *p = line.decode("ascii").split()
            ns = int(ns)
            require(ns > previous, f"reversed {filename}")
            previous = ns
            if kind == "FRAME":
                require(filename == "native.input.log" and p == [str(t)], "wrong POLL frame")
                t += 1
            elif kind == "POLL":
                require(filename == "native.input.log" and len(p) == 7, "malformed POLL")
                if t in r.pulses and p[0] == "1":
                    require(t not in r.polls, "duplicate P1 POLL")
                    r.polls[t] = ns, p
            else:
                require(filename == "relay.input.log" and kind in ("RECV", "COMMIT") and
                        len(p) == 7, "malformed relay input")
                if p[0] == "1" and int(p[2]) in wanted:
                    r.relay[int(p[2])].append((ns, kind, p))
    require(t == r.last+1, "unclosed POLL frames")


def read_pool(r, path):
    # FRAME closes the events above it. Menu has its own generation.
    t = 4
    for line in rows(path, 200000):
        kind, visit, *p = line.split()
        if visit == b"1" and t == 4:
            continue
        require(visit == b"2" and t <= r.last, "wrong pool visit")
        key = int(p[0])
        if kind == b"FRAME":
            require(key == t, "broken pool clock")
            t += 1
        elif kind == b"SPAWN":
            require(key not in r.spawns and len(p) == 4, "duplicate pool allocation")
            r.spawns[key] = t, int(p[1]), p[2].decode(), p[3].decode()
        elif kind == b"RETIRE":
            require(key in r.spawns and key not in r.retired and len(p) == 1, "wrong retirement")
            r.retired[key] = t
        else:
            require(kind == b"PLACE" and len(p) == 5 and p[1] == b"0" and key in r.spawns,
                    "wrong pool placement")
            if r.spawns[key][0] == t:
                require(key not in r.places, "duplicate initial placement")
                r.places[key] = tuple(p[2:])
    require(t == r.last+1, "incomplete pool")


def verify_pulse(r, t):
    seq, mask = r.pulses[t]
    sent, source = r.sent.get(seq, (None, 0))
    require(mask == sent and mask & FIRE and 0 < t-source <= 45 and
            (r.world[t].seq, r.world[t].keys) == (seq, mask) and
            t > r.start and not r.world[t-1].keys & FIRE, f"wrong P1 fire edge at {t}")
    if r.pilot != 8:
        require(t in r.polls and len(r.relay.get(seq, ())) == 2, f"missing input at {t}")
        ns, poll = r.polls[t]
        (recv, kind, a), (commit, op, b) = r.relay[seq]
        prefix = ["1", "1", str(seq), str(mask)]
        require(kind == "RECV" and op == "COMMIT" and recv < commit < ns and
                a[:4] == b[:4] == prefix and a[5:] == [str(source), "OK"] and
                b[5:] == ["1", "OK"] and source <= int(a[4]) <= int(b[4]) < t and
                poll == ["1", str(seq), "1", str(mask), "0", "OK", "0"],
                f"unbacked native pulse at {t}")
    return dict(seq=seq, mask=mask, source=source)


def verify_pool(r):
    slots, allocated, released, sun = {}, {}, {}, {}
    for row in r.shots:
        kind, level, stamp, op, slot, serial, *tail = row.split()
        if level == "Menu":
            require(not allocated and serial == "1", "unexpected Menu shot")
            continue
        t, slot, serial = int(stamp), int(slot), int(serial)
        require(kind == "SHOT" and level == "Rhop_10" and 0 <= slot < 1024 and
                0 < serial < 2**64 and t <= r.last and len(tail) == 6, "wrong SHOT identity")
        if op == "ALLOC":
            require(slot not in slots and serial not in allocated, "live slot or serial reused")
            slots[slot] = serial
            allocated[serial] = t, slot, *tail[-2:]
            if t >= r.start and tail[-1] == "SUN_basic":
                require(tail == "0 0 0 1 faisceau SUN_basic".split(), "wrong SUN_basic owner")
                sun[serial] = Shot(t, slot, serial)
        else:
            require(op == "RELEASE" and slots.pop(slot, None) == serial and
                    (serial not in sun or tail == "0 0 0 0 _ _".split()), "unpaired RELEASE")
            released[serial] = t
    require(allocated == r.spawns and released == r.retired, "SHOT and pool lifetime disagree")
    return sun


def verify_charges(r):
    sun = verify_pool(r)
    launches, hands, receipts, pool_edges = {}, {}, {}, r.pool_edges.copy()
    previous = r.start
    for row in r.charge:
        kind, level, stamp, op, *p = row.split()
        t = int(stamp)
        require(kind == "CHARGE" and level == "Rhop_10" and len(p) == 10 and
                previous <= t <= r.last, "wrong CHARGE clock or shape")
        previous = t
        actor, slot, serial, born, *identity = map(int, p)
        if op == "I9_R2":
            require(t not in receipts and actor == 20 and not any([slot, serial, born, *identity[:4]]),
                    f"invalid I9_R2 at {t}")
            receipts[t] = identity[4:]
            continue
        require(tuple(identity) == PILOT+(0, 0) and sun.get(serial) == Shot(born, slot, serial)
                and born < r.retired[serial] <= born+256, f"unpaired #25 charge at {t}")
        if op == "ALLOC":
            require(actor == 25 and born == t and t in r.pulses and t not in launches and
                    r.places.get(serial) == r.origins[t] and all(math.isfinite(float(x)) for x in r.origins[t]),
                    f"wrong #25 launch or origin at {t}")
            edge = (t, slot) if (t, slot) in pool_edges else (t+1, slot)
            require(pool_edges.pop(edge, 0) == 1, f"missing projectile edge at {t}")
            launches[t] = dict(tick=t, slot=slot, serial=serial, release=r.retired[serial],
                               **verify_pulse(r, t))
        else:
            require(actor in (21, 22) and born in launches and launches[born]["serial"] == serial,
                    f"foreign hand shot at {t}")
            if op == "WRITE":
                require(serial not in hands and r.retired[serial] == t and r.body[t].reflex == 1
                        and r.body[t].intel in (8, 21, 22), f"invalid hand WRITE at {t}")
                hands[serial] = dict(target=actor, write=t, shot=launches[born])
            else:
                require(serial in hands, f"missing hand WRITE at {t}")
                h = hands[serial]
                require(actor == h["target"] and
                        ((op == "READ" and "read" not in h and 0 <= t-h["write"] <= 1) or
                         (op == "HAND" and "hand" not in h and h.get("read") == t)),
                        f"unlinked hand action at {t}")
                h[op.lower()] = t
    sequences = [s["seq"] for s in launches.values()]
    require(not pool_edges and launches.keys() == r.pulses.keys() and
            sequences == sorted(set(sequences)), "unmatched pulse or pool edge")
    # #20's I21->22 creates a pair of the same model. Never credit those.
    hostile = Counter(s.tick for s in sun.values() if s.tick not in launches or
                      launches[s.tick]["serial"] != s.serial)
    require(hostile == Counter({t: 2 for t, edges in r.edges.items()
                                if ri.Edge(20, 0, 21, 22, 25, 1) in edges}), "unexplained SUN_basic")
    return launches, hands, receipts


def first_arena(r, hits, contacts, returns):
    """Include the untracked intro, activation, each rebound and the I6 reset."""
    hp, maximum = 10, 0
    ledger = []
    for t in range(1, r.start):
        body = r.body[t]
        want, calls = [], []
        if t in (5012, r.start-1):
            phase, cursor, hp = (20, 18, 24) if t == 5012 else (6, 36, 18)
            want = [ri.Event("SET", 20, 20, 1, -1, 110, hp, maximum, 1, 1, phase, 2, cursor, -1, hp),
                    ri.Event("MAX", 20, 20, 1, -1, 110, hp, 24, 1, 1, phase, 2, cursor+3, -1, 24)]
            calls = [(1, op, -1) for op in ri.SETTERS]
            maximum = 24
        elif t == 5013:
            hp = maximum = 60
        elif t in returns:
            b = returns[t]
            rule, cursor = ri.RETURN_SITE[b.phase]
            require((r.body[t-1].intel, r.body[t-1].reflex) == (b.phase, 2) and
                    hits[t] == (1, hp, hp-2, 2, 0, b.owner) and b.owner == b.lease == 3 and
                    r.living[t].get(3) == 3, f"wrong first arena rebound at {t}")
            victory.verify_rebound(t, contacts[t], b, b.phase,
                                   [(op, v) for _, op, v in r.ops[t]], r.living, r.scenes)
            hp -= 2
            want = [ri.Event("SUB", 20, 20, rule, -1, 110, hp, 60, 1, 1, b.phase, 2, cursor, -1, 2),
                    ri.Loss(*hits[t], 2, 1)]
            calls = [(rule, ri.SUBS[0], -1)]
            ledger.append(dict(tick=t, **b._asdict()))
        require(r.actions.get(t, []) == want and
                [c for c in r.ops.get(t, ()) if c[1] in ri.SETTERS + ri.SUBS] == calls and
                (body.hp, body.maximum, body.life, body.tracked) ==
                (hp, maximum, int(t >= 5013), hp if t >= 5013 else -1),
                f"unexplained first arena mutation at {t}")
    require(len(ledger) == 3 and (r.body[r.start-1].intel, r.body[r.start-1].reflex) == (6, 2),
            "wrong first arena reset")
    return ledger


def verify_fall(r, entry, tick):
    # The I9 landing test can remain false much longer than the usual 16/25 ticks.
    prefix = [(1, op, -1) for op in ("eProc_SetPersoAbsolutePosition",
              "eFunc_GetModuleAbsolutePosition", "eFunc_VecteurLocalToGlobal")]*2
    for t in range(entry+1, tick):
        require(r.ops[t] == prefix+[(1, "eCond_Lesser", 0)], f"wrong fall wait at {t}")
    require(r.ops[tick][:7] == prefix+[(1, "eCond_Lesser", 1)], f"missing fall landing at {tick}")


def verify_mailbox(r, expected, last_hit, others):
    """One bounded pilot-11 suffix: four accepted setters but no R4 read.

    The impact rows don't identify the source. A matching retirement is
    context only, unlike a serial-bearing BEAM from the native subtraction.
    """
    actual = [s for s in r.impact if s.startswith("IMPACT ") and int(s.split()[2]) >= r.start]
    if r.pilot != 11:
        require(actual == [f"IMPACT Rhop_10 {r.start} 20 16 19 READ 100 0 1"]+expected,
                "incomplete or extra arena evidence")
        return None
    require(actual[:-4] == expected and len(actual) == len(expected)+4, "unexpected mailbox history")
    write = int(actual[-1].split()[2])
    close = last_hit["tick"]
    require(actual[-4:] == [f"IMPACT Rhop_10 {write} 20 16 19 WRITE 100 0 1"]*4 and
            last_hit["owner"] == 1 and close < write < r.last-89 and
            r.edges.get(close) == [ri.Edge(20, 1, 4, 2, 4, 1)] and
            (3, "eProc_ChangeMyComportReflex", -1) in r.ops[close] and
            not any(t > close for t in r.collider_ticks), "invalid closed mailbox")
    previous = 0
    for t in range(close, r.last+1):
        window = {(15, 2): 0, (10, 2): 1, (8, 1): 2}.get((r.body[t].intel, r.body[t].reflex))
        require(window in (previous, previous+1) and (t > write or window == 0),
                f"reopened mailbox at {t}")
        previous = window
    candidates = [s for s in others if s["release"] == write]
    require(previous == 2 and len(candidates) == 1 and
            candidates[0]["tick"] == max(r.pulses) and candidates[0]["tick"] < close and
            all(r.world[t].mounted for t in range(candidates[0]["tick"], write+1)),
            "unmatched mailbox retirement")
    return dict(write=write, candidate=candidates[0]["serial"], closed=close)


def verify(r):
    hits, contacts, returns = victory.damage_rows(r.combat, r.impact, r.last, 5012, r.start, r.shots)
    require(len(returns) == 3 and [b.after for b in returns.values()] == [58, 56, 54],
            "wrong first arena")
    rebounds = first_arena(r, hits, contacts, returns)
    launches, hands, receipts = verify_charges(r)
    ledger, credited, expected, contextual = [], set(), [], set()
    hp, state, previous_fall, entered = 45, [6, 2], r.start, None
    for t in range(r.start, r.last+1):
        body, world = r.body[t], r.world[t]
        actions, edges, ops = r.actions.get(t, []), r.edges.get(t, []), r.ops.get(t, [])
        require(edges == [e for e in actions if isinstance(e, ri.Edge) and e.id == 20],
                f"trace/native EDGE mismatch at {t}")
        before = tuple(state)
        for e in edges:
            require(state[e.reflex] == e.old, f"broken boss transition at {t}")
            state[e.reflex] = e.new
        require(tuple(state) == (body.intel, body.reflex), f"wrong native state at {t}")
        if ri.Edge(20, 0, 8, 9, 25, 1) in edges:
            require(entered is None and state == [9, 2] and
                    (3, "eMetaAction_ExecuteAction", -1) in ops and (3, CHANGE, -1) in ops,
                    f"unverified fall entry at {t}")
            entered = t
        rows = [e for e in actions if isinstance(e, ri.Loss) or
                isinstance(e, ri.Event) and e.op not in ("CHANGE_CALL", "WAIT")]
        if t not in hits:
            require(not rows and not any(op in ri.SUBS for _, op, _ in ops),
                    f"unpaired native loss at {t}")
        else:
            hit = hits[t]
            life, old, hp_after, damage, killed, owner = hit
            require((life, old, killed) == (1, hp, 0) and world.mounted and t < r.last-89 and
                    len(rows) == 2 and isinstance(rows[0], ri.Event) and
                    rows[1] == ri.Loss(*hit, 2 if owner else 0, 1), f"unmatched loss at {t}")
            event = rows[0]
            require(event.after == body.flags and (event.caller, event.target, event.hp, event.maximum, event.source,
                     event.same, event.signal) == (20, 20, hp_after, 60, 1, 1, -1) and
                    before == (event.intel, event.reflex), f"wrong boss dispatch at {t}")
            ri.arena_subget(t, hit, contacts[t], ops, edges, {1: 1}, event)
            loss = dict(tick=t, before=old, after=hp_after, owner=owner, cursor=event.cursor)
            if owner:
                b = victory.beam_contact(contacts[t])
                require(b and b[:4] == PILOT and b.serial not in hands and b.serial not in credited
                        and b.allocated in launches and launches[b.allocated]["serial"] == b.serial
                        and 1 <= t-b.written <= 2 and all(r.world[k].mounted and
                            (r.body[k].intel, r.body[k].reflex) == (15, 4)
                            for k in range(b.allocated, t)), f"unbacked direct beam at {t}")
                credited.add(b.serial)
                expected.extend([f"IMPACT Rhop_10 {b.written} 20 16 19 WRITE 100 0 1"]*4)
                expected.append(f"IMPACT Rhop_10 {t} 20 16 19 READ 100 0 1")
                loss.update(site="I15/R4", beam=launches[b.allocated])
            else:
                require(entered and entered < t and state == [15, 4], f"orphan fall at {t}")
                verify_fall(r, entered, t)
                nearby = [h for h in hands.values() if previous_fall < h["write"] <= entered]
                contextual.update(h["shot"]["serial"] for h in nearby)
                receipt = receipts.pop(entered, None)
                if receipt:
                    for target, serial in enumerate(receipt, 21):
                        require(not serial or any(h["target"] == target and h["shot"]["serial"] == serial
                                and h.get("hand", t) <= entered for h in nearby),
                                f"unbacked hand receipt at {entered}")
                loss.update(site="I9/R2", entry=entered, hand_context=nearby, receipt=receipt)
                previous_fall, entered = t, None
            ledger.append(loss)
            hp = hp_after
        require((body.hp, body.maximum) == (hp, 60) and world[:3] == (body.flags, hp, 60),
                f"unexplained HP or WORLD disagreement at {t}")
    require(not receipts and contextual == hands.keys() and entered is None and credited and
            len(ledger) > len(credited), "incomplete or extra arena evidence")
    others = [s for s in launches.values() if s["serial"] not in credited and s["serial"] not in hands]
    unread = verify_mailbox(r, expected, ledger[-1], others)
    return dict(pilot=r.pilot, budget=BUDGET[r.pilot], native_input=r.pilot != 8, start=r.start, wipe=r.last,
                remaining=hp, pulses=len(launches), beams=len(credited), falls=len(ledger)-len(credited),
                hand_writes=len(hands), rebounds=rebounds, losses=ledger, other_launches=others, unread=unread)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders", type=Path, nargs="+")
    args = parser.parse_args()
    for folder in args.folders:
        try:
            print(json.dumps(dict(folder=folder.name, **verify(load(folder)))))
        except (ValueError, KeyError, IndexError, TypeError, OSError) as exc:
            parser.error(f"{folder}: {exc}")


if __name__ == "__main__":
    main()
