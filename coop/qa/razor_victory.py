"""Read-only Rhop_10 fight and natural departure audit.

python -B -m qa.razor_victory FOLDER [...]

One isolated, unpaused visit: *.trace, matching .trace.ai (watch 18,20,49,51,55,61),
intermission.log (OSRI1), scaling.log,
*.world.log (including OWNERS and LIFE), combat.log, impact.log (including
REBOUND for returned bombs and BEAM for pilot contacts), shot.log (required for BEAM),
exit-proof.txt and transition.txt.
The host receipts must be preserved before the next engine starts. Legacy
survey worlds use */maps.txt and */world.txt instead of *.world.log.

This deliberately narrow proof accepts one uninterrupted life at a stable
tier, with attributed contacts and uncredited falls. It does not certify
director release, arrival, campaign provenance, credits or completion.
"""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import struct
import sys
from typing import NamedTuple

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from campaign.compile_events import parse_trace, require
from combat import check_rhop, rhop_progress
from net.protocol import frame_key
from qa import boss_evidence
from qa.grapple_script import ROOT, matches, read_level


FIRST_PHASES = {2, 4, 13, 18, 19}


class Rebound(NamedTuple):
    owner: int
    lease: int
    shot_serial: int
    bomb_serial: int
    written: int
    turned: int
    delivered: int
    phase: int
    before: int
    after: int


class Beam(NamedTuple):
    seat: int
    owner: int
    lease: int
    generation: int
    slot: int
    serial: int
    allocated: int
    written: int
    before: int
    after: int


def beam_contact(rows):
    """Keep the original READ. Never manufacture a priority-10 pair."""
    if (len(rows) == 2 and rows[0] == ("READ", 100, 0, 1) and len(rows[1]) == 2 and
            rows[1][0] == "BEAM" and isinstance(rows[1][1], Beam)):
        return rows[1][1]
    return None


def verify_beam_life(b, t, living, scenes):
    require(all(scenes.get(k) == 0 and living.get(k, {}).get(b.seat) == b.owner
                for k in range(b.allocated, t+1)), f"lost BEAM owner at {t}")


def verify_scripts():
    """Check the recognized PC files. Static references alone earn no verdict."""
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    levels = Path(config["gog"]).parent / "Data/World/Levels"
    data = read_level(levels, check_rhop.NAME, check_rhop.KNOWN)
    check_rhop.verify(data)
    check_rhop.ending(data, read_level(levels, check_rhop.END, check_rhop.KNOWN))
    # THX_Fin brain -> shared nine-behavior OLD_THX table. The instance's
    # first array includes the hierarchy wrapper of SUN_Flash_Cine_Fin.
    # This proves a reference, not the frame on which it is activated.
    for offset, value in ((0x193F5, 0x7E694BC), (0x1959D, 0x793708C),
                          (0x11AB67, 0x7927314), (0x10ADEF, 0x7929B44),
                          (0x10D61F, 0x7929B58), (0x10D623, 9),
                          (0x11AB73, 0x79370A4), (0x11AB87, 0x79370B4),
                          (0x11ABA3, 0x7B1CF7C), (0xDA6A4, 0x7E6ABFC)):
        require(struct.unpack_from("<I", data, offset)[0] == value,
                f"unexpected ending controller reference at {offset:#x}")
    matches(data, 0x10DD4B, (4, 69), (28, 0x7929B94))  # 1 -> 6
    matches(data, 0x1130B7, (4, 69), (28, 0x7929B7C))  # 6 -> 4


def encounter(raw):
    visits = parse_trace(raw)
    require(len(visits) == 1 and raw.splitlines()[:1] == [b"VISIT 1 Rhop_10"]
            and raw.endswith(b"\n"), "need one complete fresh Rhop_10 trace")
    visit = visits[0]
    end = visit["boundary"] or {}
    require(end.get("event") == "EXIT" and end["target"].lower() == "end_10",
            "no natural Rhop_10 -> End_10 EXIT")
    # No Rhop rules are currently reviewed. In particular group 9001 is
    # a pursuit-only diagnostic; it must never attest an encounter end.
    require(not visit["applied"] and not visit["releases"], "unexpected rule or test lock")
    return visit


def setup_and_pools(visit, calls, world, first, *, published=None):
    if published is not None:
        from qa.razor_intermission import LABELS
    pools, scenes, controllers, living = {}, {}, set(), {}
    stream = iter(world)

    def frames():
        pending = {}
        tick = first
        for line in stream:
            key = frame_key(line)
            require(key, "malformed host snapshot")
            kind, stamp = key
            if stamp < first and tick == first and not pending:
                continue  # survey menu
            require(stamp == tick and kind not in pending, f"duplicate or mixed host tick {tick}")
            pending[kind] = line.split()[2:]
            t = tick - first + 1
            if kind == b"SCENE":
                scenes[t] = int(pending[kind][0])
            if kind == b"WORLD":
                require({b"OWNERS", b"LIFE"} <= pending.keys(), f"missing roster at {tick}")
                owners = tuple(map(int, pending[b"OWNERS"]))
                if published is not None:
                    require(len(owners) == 4 and not int(pending.get(b"EGATE", [0])[0]),
                            f"bad roster or encounter gate at {tick}")
                    published[t] = {"owners": owners}
                dead = int(pending[b"LIFE"][0])
                extra = pending.get(b"EXTRA", [0] * 11)
                require(len(set(owners) - {0}) == sum(bool(uid) for uid in owners) and
                        int(extra[0]) == sum(1 << i for i in (2, 3) if owners[i]),
                        f"inconsistent seats at {tick}")
                health = pending[kind][:2] + [extra[4], extra[9]]
                living[t] = {i+1: uid for i, uid in enumerate(owners)
                             if uid and int(health[i]) > 0 and not dead & (1 << i)}
                seen = set()
                for entity in pending[kind][4:]:
                    uid, family, model, flags, hp, maximum, *_ = entity.split(b",")
                    actor = int(uid)
                    if actor in (20, 49, 51, 55):
                        require(actor not in seen and uid == str(actor).encode(), f"duplicate actor at {tick}")
                        seen.add(actor)
                        if published is not None and actor != 55:
                            require((family, model) == LABELS[actor], f"wrong #{actor} at {tick}")
                            published[t][actor] = int(flags), int(hp), int(maximum)
                    if actor == 20:
                        require(uid == b"20" and (family, model) == (b"Rhop", b"SUN_Rhop_MK1"),
                                "wrong shell identity")
                        if int(flags) & 4 and not int(flags) & 1:
                            pools[t] = int(hp), int(maximum)
                    if actor == 55:
                        require((family, model) == (b"Gen_Cinematique", b"OLD_THX"),
                                "wrong movie controller")
                        controllers.add(t)
                pending.clear()
                tick += 1
            yield line

    setup = boss_evidence.audit(visit, calls, frames(), first)
    require(next(stream, None) is None, "data after final paired WORLD")
    require(setup["edge"] == (20, 17) and setup["maximum"] in (24, 36, 48, 60),
            "missing full Rhop initialization")
    require(living[setup["paired"]], "no surviving player at departure")
    return setup, pools, scenes, controllers, living


def impact_lines(trace, optional=False):
    path = trace.parent / "impact.log"
    rotated = trace.with_suffix(".impact.log")
    if optional and not path.exists() and not rotated.exists():
        return []
    raw = path.read_bytes()
    if optional or rotated.exists():
        require(rotated.is_file() and raw == rotated.read_bytes(), "impact log differs from native visit")
    require(raw.endswith(b"\n"), f"empty or torn {path.name}")
    # Split on LF only: REBOUND is byte-exact, legacy IMPACT also allows CRLF.
    return raw[:-1].decode("ascii").split("\n")


def verify_allocations(shots, rebounds, beams=None):
    """Cross-check a recorded pool history. Only REBOUND links the two actors."""
    expected = {}
    for r in rebounds.values():
        expected[r.shot_serial] = (r.owner, r.lease, "projectiles", "Alw_Projectile_", r.written, r.written)
        expected[r.bomb_serial] = (0, 0, "Bombe", "Alw_Bombe_Model", r.written, r.delivered)
    allocated, slots, projectiles = {}, {}, set()
    beams = beams or {}
    released, live_beams = set(), {}
    for serial, b in beams.items():
        # #25 owns the native pool slot, never a hero. Only the host's
        # scoped launch + actual delivery witness identifies the pilot.
        expected[serial] = (0, 0, "faisceau", "SUN_basic", b.written, b.written)
    previous = 0
    for line in shots:
        p = line.split()
        require(len(p) == 12 and p[0] == "SHOT", "malformed SHOT")
        if p[1] != "Rhop_10":
            continue  # the pool log can also contain Menu
        tick, slot, serial, parent, seat, lease = map(int, [p[2], *p[4:9]])
        require(tick >= previous, "out-of-order SHOT")
        previous = tick
        if p[3] == "ALLOC":
            require(tick >= slots.get(slot, 0), "reused slot before REBOUND delivery")
            require(slot not in live_beams, "reused live BEAM slot")
        require(slot not in live_beams or live_beams[slot] == serial,
                "foreign event in live BEAM slot")
        if serial not in expected:
            continue
        owner, ticket, family, model, written, through = expected[serial]
        if serial in beams:
            b = beams[serial]
            require(slot == b.slot and (parent, seat, lease) == (0, 0, 0) and
                    ((p[3] == "ALLOC" and tick == b.allocated and p[9] == "1") or
                     (p[3] == "RELEASE" and tick == b.written and serial not in released
                      and p[9:] == ["0", "_", "_"])),
                    "wrong BEAM allocation or retirement")
            if p[3] == "ALLOC":
                live_beams[slot] = serial
            else:
                require(live_beams.pop(slot, None) == serial, "wrong BEAM slot")
                released.add(serial)
        require(p[9] in ("0", "1") and (parent, seat) == (0, owner) and
                (tick > through or lease == ticket),
                f"wrong REBOUND generator {serial}")
        if p[3] == "ALLOC":
            require(serial not in allocated and 0 < tick <= written and 0 <= slot < 1024 and
                    p[10:] == [family, model],
                    f"wrong REBOUND allocation {serial}")
            allocated[serial] = slot
            slots[slot] = through
        else:
            # The shot may retire on the write frame and the bomb on the
            # delivery frame, before the next recipient consumes its message.
            require(allocated.get(serial) == slot and
                    (p[3] == "MARK" or (p[3] == "RELEASE" and tick >= through) or
                     (p[3] == "EXPIRE" and tick > through)),
                    f"lost REBOUND allocation {serial}")
        if owner and tick <= written and p[3] in ("ALLOC", "MARK") and p[9] == "1":
            projectiles.add(serial)
    require(allocated.keys() == expected.keys(), "missing REBOUND allocation")
    require(released == beams.keys(), "missing BEAM retirement")
    require(all(r.shot_serial in projectiles for r in rebounds.values()), "unmarked REBOUND projectile")
    require(all(allocated[r.shot_serial] != allocated[r.bomb_serial] for r in rebounds.values()),
            "shared REBOUND pool slot")


def beam_age(b, t, queued, hits):
    """Keep the original bound without a complete write witness and one recent fall."""
    stamp = queued.get(b.written)
    if stamp is not None and stamp != b[:8]:
        return False
    if stamp is None and t-b.written <= 512:
        return True
    if not stamp or t-b.written > 512+1024 or t not in hits:
        return False
    falls = [k for k in hits if b.written < k < t]
    return (len(falls) == 1 and 1 <= t-falls[0] <= 3 and
            hits[falls[0]] == (hits[t][0], b.before+2, b.before, 2, 0, 0))


def verify_closed_cycle(b, t, changes, reflex, hits=None):
    """Reconstruct the only permitted dwell from the independent #20 trace."""
    edges = [(k, changes.get(k, []), reflex.get(k, [])) for k in range(b.written, t)
             if changes.get(k) or reflex.get(k)]
    # #20 can read, take damage and close R4 before a later actor
    # completes its four setters on that very step.
    closed_here = edges[:1] == [(b.written, [], [(4, 2)])]
    if closed_here:
        edges.pop(0)
    if hits is not None and b.written in hits:
        require(closed_here and hits[b.written][-1], "loss during closed delivery")
    require(len(edges) == 4 and [row[1:] for row in edges] == [
        ([(15, 10)], []), ([(10, 8)], [(2, 1)]),
        ([(8, 9)], [(1, 2)]), ([(9, 15)], [(2, 4)])],
        f"broken queued BEAM cycle at {t}")
    _, enter, leave, opened = (row[0] for row in edges)
    require((hits is None or hits.get(opened) == (hits[t][0], b.before+2, b.before, 2, 0, 0)) and
            1 <= t-opened <= 3 and t-b.written-min(leave-enter, 1024) <= 512,
            f"stale queued BEAM at {t}")


def damage_rows(combat, impact, last, start, arena, shots=None, *, evidence=None):
    hits, contacts, rebounds = {}, defaultdict(list), {}
    previous = 0
    for line in combat:
        p = line.split()
        require(len(p) == 11 and p[:2] == ["COMBAT", "Rhop_10"], "mixed or malformed COMBAT")
        tick = int(p[2])
        require(previous <= tick <= last and tick > 0, "out-of-order COMBAT")
        previous = tick
        if int(p[3]) == 20:
            require(p[4] == "Rhop" and tick not in hits, "wrong or ambiguous shell damage")
            hits[tick] = tuple(map(int, p[5:]))

    previous = 0
    serials, leases, beams = set(), {}, {}
    pending, consumed, deliveries = [], [], {}
    queued, batches, reserved = {}, {}, set()
    changes, reflex = defaultdict(list), defaultdict(list)
    if evidence is not None:
        visit, living, scenes = evidence
        for _, when, key in visit["rows"]:
            if key[1] == 20:
                (reflex if key[4] else changes)[when].append(key[5:])
    recent = []
    for line in impact:
        p = line.split()
        prior, recent = recent, recent[-3:] + [p]
        if p[:1] == ["QWRITE"]:
            require(len(p) == 11 and p[1] == "Rhop_10" and p[3] == "20" and
                    line == " ".join(p) and all(s.isdigit() and s == str(int(s)) for s in p[2:]),
                    "malformed QWRITE")
            t, seat, owner, lease, generation, slot, serial, allocated = map(int, [p[2], *p[4:]])
            require(arena and arena+1 < allocated <= t == previous and t-allocated <= 256 and
                    seat in range(1, 5) and 0 < owner <= generation < 2**32 and 0 < lease < 2**64 and
                    0 <= slot < 1024 and 0 < serial < 2**64 and serial not in serials and
                    t not in queued and pending == [(t, 100, 0, 1)]*4, "unlinked QWRITE")
            require(serial not in reserved and
                    prior == [f"IMPACT Rhop_10 {t} 20 16 19 WRITE 100 0 1".split()]*4,
                    "misordered or reused QWRITE")
            reserved.add(serial)
            # READ moves this exact list into consumed and starts a fresh
            # one, even when a second four-setter batch has the same tick.
            batches[t] = pending
            queued[t] = (seat, owner, lease, generation, slot, serial, allocated, t)
            continue
        if p[:1] == ["BEAM"]:
            require(len(p) == 14 and p[1] == "Rhop_10" and p[3] == "20" and
                    line == " ".join(p) and all(s.isdigit() and s == str(int(s)) for s in p[2:]),
                    "malformed BEAM")
            tick = int(p[2])
            b = Beam(*map(int, p[4:]))
            require(arena and arena+1 < b.allocated <= b.written <= tick == previous and
                    b.written-b.allocated <= 256 and beam_age(b, tick, queued, hits) and
                    contacts[tick] == [("READ", 100, 0, 1)] and not pending and
                    deliveries.get(tick) == [(b.written, 100, 0, 1)]*4, f"unlinked BEAM at {tick}")
            require(b.seat in range(1, 5) and 0 < b.owner <= b.generation < 2**32 and
                    0 < b.lease < 2**64 and leases.setdefault(b.lease, b.seat) == b.seat and
                    0 <= b.slot < 1024 and 0 < b.serial < 2**64 and b.serial not in serials and
                    0 <= b.after < b.before <= 60 and b.before-b.after == 1 and tick in hits and
                    hits[tick][1:] == (b.before, b.after, 1, int(not b.after), b.seat),
                    f"BEAM disagrees with combat at {tick}")
            require(prior[-1:] == [f"IMPACT Rhop_10 {tick} 20 16 19 READ 100 0 1".split()],
                    "misordered BEAM")
            if b.written in queued or b.serial in reserved:
                require(batches.get(b.written) is consumed and queued[b.written] == b[:8],
                        "drained or reassigned QWRITE")
            # Legacy short receipts can lack a stamp, but the open path
            # sets opened=written and cannot wait longer than two steps.
            if evidence is not None and (b.written in queued or tick-b.written > 2):
                verify_closed_cycle(b, tick, changes, reflex, hits)
                verify_beam_life(b, tick, living, scenes)
            serials.add(b.serial)
            beams[b.serial] = b
            contacts[tick].append(("BEAM", b))
            continue
        if p[:1] == ["REBOUND"]:
            require(len(p) == 13 and p[2] == "20" and line == " ".join(p) and
                    all(s.isdigit() and s == str(int(s)) for s in p[1:]), "malformed REBOUND")
            tick = int(p[1])
            r = Rebound(*map(int, p[3:]))
            require(previous == tick and tick not in rebounds and tick in hits and
                    (not arena or tick < arena) and start <= r.written <= r.turned < r.delivered <= tick
                    and r.turned-r.written <= 1 and tick-r.delivered <= 1,
                    f"unpaired or stale REBOUND at {tick}")
            require(r.owner in range(1, 5) and 0 < r.lease < 2**64 and
                    leases.setdefault(r.lease, r.owner) == r.owner and
                    r.phase in FIRST_PHASES and r.before-r.after == 2 and
                    hits[tick][1:] == (r.before, r.after, 2, 0, r.owner),
                    f"REBOUND disagrees with combat at {tick}")
            # Both allocations come from the same native serial counter.
            for serial in (r.shot_serial, r.bomb_serial):
                require(0 < serial < 2**64 and serial not in serials, "invalid or reused REBOUND serial")
                serials.add(serial)
            require(contacts[tick] == [("READ", 100, 0, 1)] and
                    consumed == [(r.delivered, 100, 0, 1)] and not pending,
                    f"unlinked REBOUND at {tick}")
            rebounds[tick] = r
            continue
        require(len(p) == 10 and p[:2] == ["IMPACT", "Rhop_10"], "mixed or malformed IMPACT")
        tick = int(p[2])
        require(previous <= tick <= last and tick > 0, "out-of-order IMPACT")
        previous = tick
        if int(p[3]) != 20:
            continue
        require(p[4:6] == ["16", "19"], "wrong shell impact identity")
        event = p[6]
        priority, owner, accepted = map(int, p[7:])
        require(p[7:] == list(map(str, (priority, owner, accepted))) and
                event in ("WRITE", "READ", "SHELL") and 0 < priority <= 255 and
                -1 <= owner <= 4 and accepted in (0, 1), "malformed shell impact")
        if event == "WRITE":
            if accepted:
                pending.append((tick, priority, owner, accepted))
        else:
            if event == "READ":
                consumed, pending = pending, []
                if arena and tick > arena and tick in hits:
                    deliveries[tick] = consumed
            contacts[tick].append((event, priority, owner, accepted))
    for tick, hit in hits.items():
        if not arena or tick < arena:
            require(tick in rebounds,
                    f"unverified contact at {tick}: COMBAT owner={hit[-1]}, impacts={contacts[tick]}, missing REBOUND")
        elif hit[-1] and not beam_contact(contacts[tick]):
            # The type setter must be recent (oso_impact_consume). A rewritten
            # READ/SHELL pair must not relabel a priority-100 delivery.
            writes = deliveries.get(tick)
            require(writes and all(arena < w and tick-w <= 4 and (p, seat) == (10, hit[-1])
                                   for w, p, seat, _ in writes),
                    f"unverified contact at {tick}: missing, mixed or stale WRITE")
    require(not beams or shots is not None, "missing BEAM pool history")
    if (rebounds or beams) and shots is not None:
        verify_allocations(shots, rebounds, beams)
    return hits, contacts, rebounds


def verify_rebound(t, rows, rebound, phase, ops, living, scenes):
    """Arena one: type 1 is evasion. Only the linked witness establishes type 2."""
    hit, getter = ("eCond_HitByCollider", 1), ("eFunc_GetColliderType", -1)
    index = ops.index(hit) if hit in ops else -1
    owner = rebound.owner
    require(rows == [("READ", 100, 0, 1)] and phase == rebound.phase and
            ops.count(hit) == ops.count(getter) == 1 and
            ops[index:index+3] == [hit, getter, ("eCond_Equal", 0)] and
            owner in living[t] and all(not scenes[k] and living[k].get(owner) == living[t][owner]
                                       for k in range(rebound.written, t+1)), f"unverified REBOUND at {t}")


def arena_site(t, hit, rows, ops, changes, living):
    """Return the required (I, R, next cursor, operand), independently of OSRI1."""
    _, before, after, amount, killed, owner = hit
    sub = ("eFunc_SubAndGetHitPoints", -1)
    require(before > after >= 0 and amount == before-after and killed == int(not after)
            and ops.count(sub) == 1, f"wrong post-reset loss at {t}")
    i = ops.index(sub)
    require(ops[i+1:i+2] == [("eCond_Lesser", killed)], f"wrong post-reset HP test at {t}")
    contact = ("eCond_HitByCollider", 1)
    if (9, 12 if killed else 15) in changes:
        # I9r1 subtracts two even if the remaining pool is just one.
        require(not owner and not rows and contact not in ops and amount == min(2, before),
                f"unverified fall at {t}")
        return 9, 2, 128, 2

    # R4r1 reads type but never tests it. A READ 100 with owner zero
    # can be a mounted charge; it proves neither a fall nor a shooter.
    if not owner:
        reason = "R4 source" if amount == 1 and contact in ops else "arena loss"
        raise ValueError(f"unverified {reason} at {t}: {before}->{after}, owner=0, impacts={rows}")
    getter = ("eFunc_GetColliderType", -1)
    j = ops.index(contact) if contact in ops else -1
    beam = beam_contact(rows)
    require(owner in living and amount == 1 and (not killed or (15, 12) in changes) and
            ((beam and beam.seat == owner and beam.owner == living[owner] and
              (beam.before, beam.after) == (before, after)) or
             rows == [("READ", 10, owner, 1), ("SHELL", 10, owner, 1)]) and
            ops.count(contact) == ops.count(getter) == 1 and
            ops[j:j+2] == [contact, getter] and ("eFunc_GetColliderVector", -1) in ops[j+2:i],
            f"unverified contact at {t}")
    return 15, 4, 100, 1


def verify_damage(visit, report, pools, scenes, living, calls, combat, impact, shots=None,
                  *, off=range(0), paired=None):
    """Validate damage through a real terminal or a bounded nonlethal prefix.
    Returns only a life number; departure always requires the full audit."""
    start, reset, terminal = report["activation"], report["arena"], report["terminal"]
    last = report["departure"] or paired
    require(last and reset and last > reset, "incomplete fight sample")
    hits, contacts, rebounds = damage_rows(combat, impact, last, start, reset, shots,
                                           evidence=(visit, living, scenes))
    require(len(rebounds) == 3, "missing three verified returns")
    death = terminal["frame"] if terminal else None
    cap = terminal["maximum"] if terminal else hits[min(rebounds)][1]
    changes = defaultdict(list)
    reflex = defaultdict(list)
    for _, t, key in visit["rows"]:
        if key[1] == 20:
            (reflex if key[4] else changes)[t].append(key[5:])
    route = [edge for edges in changes.values() for edge in edges]
    require(route[:3] == [(1, 20), (20, 17), (17, 2)] and route.count((20, 17)) == 1
            and changes[start][0] == (20, 17), "wrong initial pursuit")
    state, life, count = 20, None, 0
    before = cap
    in_contact = False
    for t in range(start, (death or last) + 1):
        contact = in_contact
        for old, new in reflex[t]:
            in_contact = new == 4
            contact |= in_contact
        read_phase = state
        phases = {state}
        for old, new in changes[t]:
            require(old == state and 1 <= new <= 25, f"broken shell behavior at {t}")
            state = new
            phases.add(state)
            if new == 24:
                require(old in FIRST_PHASES and count + int(t in hits) == 3,
                        "arena change without third contact")
        if t in off:
            # Each of these frames has already passed independent pinned raw
            # BODY, tracker and dispatch checks. Never add anything to pools.
            require(state == 24 and t not in pools and t not in hits and before == cap-6
                    and count == 3, f"unearned inactive shell at {t}")
            continue
        require(t in pools, f"missing active shell at {t}")
        hp, maximum = pools[t]
        if t == start:
            require((hp, maximum) == (24, 24), "missing raw initial pool")
        elif t == start+1:
            require((hp, maximum) == (cap, cap), "missing initial scaling")
        elif t == reset:
            require(count == 3 and (hp, maximum) == (18, 24) and state == 6 and
                    before == cap-6, "unearned arena reset")
        elif t == reset+1:
            require((hp, maximum) == (3*cap//4, cap) and state == 8,
                    "missing reset projection")
        elif maximum != cap or not 0 <= hp <= cap:
            raise ValueError(f"unstable battle pool at {t}")
        elif hp != before:
            require(living[t] and not scenes[t] and t in hits, f"unexplained HP change at {t}")
            hit = hits.pop(t)
            serial, old, new, amount, killed, owner = hit
            if life is None:
                life = serial
            require(0 < serial == life and 0 <= hp < before and
                    (old, new, amount, killed) == (before, hp, before-hp, int(t == death)),
                    f"combat life or delta mismatch at {t}")
            ops = calls[t, 20]
            first = t < reset
            op = "eProc_SubHitPoints" if first else "eFunc_SubAndGetHitPoints"
            require(ops.count((op, -1)) == 1, f"missing native subtraction at {t}")
            index = ops.index((op, -1))
            if first:
                count += 1
                require(count <= 3 and phases & FIRST_PHASES and amount == 2 and
                        ops[index+1:index+2] == [("eCond_Greater", int(count == 3))],
                        f"wrong first-arena counter at {t}")
                verify_rebound(t, contacts.pop(t), rebounds[t], read_phase, ops[:index], living, scenes)
            else:
                rows = contacts.pop(t, [])
                beam = beam_contact(rows)
                if beam:
                    verify_beam_life(beam, t, living, scenes)
                branch = arena_site(t, hit, rows, ops, changes[t], living[t])[0]
                require(branch in phases and (branch != 15 or contact) and
                        (t != death or terminal["branch"] == branch), f"wrong arena branch at {t}")
        require((hp == 0) == (t == death), f"unexpected zero pool at {t}")
        before = hp
    require(not hits and not any(op == "SHELL" for rows in contacts.values() for op, *_ in rows),
            "unpaired damage or impact")
    if death:
        require(all(hp == 0 for t, (hp, _) in pools.items() if t > death), "shell revived")
    return life


def audit(visit, calls, world, combat, impact, proof, transition, first=1, shots=None,
          *, native=None, scales=None):
    """Audit the parsed encounter and original record streams; times are local except exit_tick."""
    end = visit["boundary"]
    tick = end["tick"]
    last = tick - first + 1
    require(first > 0 and last > 0 and
            proof.lower().splitlines() == [f"{tick} rhop_10 end_10 0"] and
            transition.lower().splitlines() == [f"{tick} end_10"], "unmatched native departure receipts")
    require(all(1 <= t <= last for _, t, _ in visit["rows"]), "edge outside visit")
    calls = list(calls)
    published = {}
    setup, pools, scenes, controllers, living = setup_and_pools(
        visit, calls, world, first, published=published)
    # BOUNDARY is on the host clock. progress() works in local engine frames.
    local = dict(visit, boundary=dict(end, tick=last))
    report = rhop_progress.progress(local, setup, pools, calls)
    require(report["departure"] == last, "incomplete arena, terminal, controller, flash or exit chain")
    death = report["terminal"]["frame"]
    require(not any(r["actor"] == 20 and (r["frame"] < death or r["frame"] > last or "hp" in r)
                    for r in visit["removed"] + visit["retired"]), "inconsistent shell removal")
    watched = defaultdict(list)
    requests, setters, subtractions, activations, waits = [], [], [], [], []
    previous = 0
    for line in calls:
        _, stamp, actor, _, op, result = line.split()
        t, actor, result = int(stamp), int(actor), int(result)
        require(previous <= t <= last and t > 0, "AI outside visit or out of order")
        previous = t
        watched[t, actor].append((op, result))
        if op in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"):
            requests.append((t, actor, op, result))
        if actor == 61 and op == "eMetaAction_FrozenWait" and result == -1 and not requests:
            waits.append(t)
        if actor == 20:
            if op in ("eProc_SetHitPoints", "eProc_SetHitPointsMax"):
                setters.append((t, op, result))
            if op in ("eProc_SubHitPoints", "eFunc_SubAndGetHitPoints"):
                subtractions.append(t)
            if op == "eProc_ActivateObject":
                activations.append(t)
    require(requests == [(last, 61, "eProc_ChangeMap", -1)], "ambiguous map request")
    require(setters == [(t, op, -1) for t in (setup["pool"], report["arena"])
                        for op in ("eProc_SetHitPoints", "eProc_SetHitPointsMax")],
            "unexpected HP setter")
    combat, impact = list(combat), list(impact)
    shots = list(shots) if shots is not None else None
    hits, contacts, rebounds = damage_rows(combat, impact, last, setup["activation"], report["arena"], shots)
    require(subtractions == list(hits), "unmatched native subtractions")
    from qa.razor_roundtrip import verify
    off = verify(visit, setup, report, published, scenes, living, calls, hits, rebounds,
                 first, native, scales, contacts=contacts)
    require(1 <= len(activations) <= 3 and death <= activations[0] <= report["controller"] and
            activations == list(range(activations[0], activations[0]+len(activations))) and
            ("eProc_ChangeMyComportAndMyReflex", -1) in watched[death, 20],
            "ambiguous ending activation")
    life = verify_damage(visit, report, pools, scenes, living, watched, combat, impact, shots, off=off)

    movie, flash = [], []
    for line, t, key in visit["rows"]:
        if key[1] == 55:
            require(key[2:5] == (15, 39, 0), "wrong ending controller")
            movie.append((t, key[5:], visit["automatic"].get(line)))
        if key[1] == 61:
            flash.append((t, key[2:]))
    require([edge for _, edge, _ in movie] == [(1, 6), (6, 4)] and
            movie[0][0] == report["controller"] and
            flash == [(report["flash"], (35, 44, 0, 1, 2))], "wrong ending actors")
    play, _, tag = movie[1]
    for t, actor in ((report["controller"], 55), (play, 55), (report["flash"], 61)):
        require(("eProc_ChangeMyComport", -1) in watched[t, actor],
                f"missing watched controller change for actor {actor} at {t}")
    require(tag and tag[:2] == ("SCENE", 55) and
            all(scenes[t] == tag[2] for t in range(play, last+1)) and
            play in controllers and play <= report["flash"] and
            not any(token == tag[2] for t, token in scenes.items() if t < play),
            "missing distinct published ending playback")
    require(waits and waits[0] >= report["flash"], "missing flash wait")
    return dict(victory=True, level="Rhop_10", target="End_10", life=life,
                activation=report["activation"], arena=report["arena"], terminal=report["terminal"],
                controller=report["controller"], playback=play, token=tag[2], flash=report["flash"],
                departure=last, exit_tick=tick, campaign_completion=False)


def inspect(folder):
    folder = Path(folder)
    traces = list(folder.glob("*.trace"))
    require(len(traces) == 1, "need one native trace")
    trace = traces[0]
    visit = encounter(trace.read_bytes())
    for name in ("wipe.txt", "skip-applied.txt", "campaign-rules-error.txt",
                 "campaign-complete.txt", "DIAGNOSTIC-SYNTHETIC.txt"):
        require(not (folder / name).exists(), f"unexpected {name}")
    worlds = list(folder.glob("*.world.log")) + list(folder.glob("*/world.txt"))
    require(len(worlds) == 1, "need one host world")
    world = worlds[0]
    first = 1

    def text(path):
        raw = path.read_bytes()
        require(raw.endswith(b"\n"), f"empty or torn {path.name}")
        return raw.decode("ascii")

    if world.name == "world.txt":
        maps = [row.split() for row in text(world.with_name("maps.txt")).splitlines()]
        levels = [(int(t), name) for t, name in maps if name != "Menu"]
        require(len(levels) == 1 and levels[0][1] == "Rhop_10", "mixed survey")
        first = levels[0][0]
    impact = impact_lines(trace)
    shots = folder / "shot.log"
    scales = folder / "scaling.log"
    sidecars = set(folder.glob("*intermission*.log")) | set(folder.glob("*.osri1"))
    require(len(sidecars) == 1, "need one complete native intermission log")
    with world.open("rb") as stream, sidecars.pop().open("rb") as native:
        if world.name != "world.txt":
            key = frame_key(stream.readline())
            require(key, "missing first host tick")
            first = key[1]
            stream.seek(0)
        result = audit(visit, text(trace.with_suffix(".trace.ai")).splitlines(), stream,
                       text(folder / "combat.log").splitlines(), impact,
                       text(folder / "exit-proof.txt"), text(folder / "transition.txt"), first,
                       text(shots).splitlines() if shots.exists() else None,
                       native=native, scales=text(scales).splitlines() if scales.exists() else [])
    verify_scripts()
    from campaign.razor_intermission_profiles import verify
    verify()
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("captures", nargs="+", type=Path)
    failed = False
    for folder in parser.parse_args(argv).captures:
        try:
            result = inspect(folder)
        except (OSError, ValueError, KeyError) as error:
            result = dict(victory=False, reason=str(error))
            failed = True
        print(json.dumps(dict(capture=str(folder), **result)))
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
