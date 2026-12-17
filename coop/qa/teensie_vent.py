"""V2 diagnostics for a complete, single-visit Learn_60 miss after Ly.

Called after the original pilot, four socket feeds and DRIVERS have replayed.
A stream add measures a mechanic call, not a timed input or rescue receipt.
"""
from collections import Counter, deque
import math

from qa import astro_route, teensie_live as live
from qa.grapple_script import require
from qa.shell_flight import SEATS, pose, rows


FANS = (24, 26, 27, 33, 38, 39, 40, 41)
BOXES = {uid: (lo, hi) for uid, lo, hi, _ in live.VENTS}
BOXES[33] = ((-83.855, 211.230, 16.385), (-68.855, 226.230, 48.385))
BOXES[40] = ((-129.129, 188.953, 78.174), (-114.129, 203.953, 98.174))
CHAIN = ("think", "thought", "dispatch", "add", "returned")
STAGES = {"think": 1, "thought": 2, "dispatch": 3, "returned": 3, "lost-d9": 2}
LIFETIME = astro_route.INPUT_LIFETIME


def idle_overlap(history, received, frames, tick, lower, upper, seq, gen):
    """Prove a single P2 timed-idle replacement inside this poll's bounds."""
    if len(history) < 2 or tick >= len(frames) or (tick-1) % 3:
        return False
    _, old_tick, old = history[0]
    ns, new_tick, new = history[1]
    # No intervening write, heartbeat, timeout, skipped send or key change.
    # The next frame must acknowledge exactly this replacement; its own
    # poll and reset age are checked normally on the next iteration.
    return (lower < ns < upper and (len(history) == 2 or history[2][0] > upper)
            and old == (seq, gen, 0) and new == (seq+1, gen, 0)
            and old_tick == tick-4 and new_tick == tick-1
            and received.get(seq) == (old_tick, 0, old_tick)
            and received.get(seq+1) == (new_tick, 0, new_tick)
            and frames[tick+1]["SAMPLES"][2:4] == [str(gen), str(seq+1)]
            and not int(frames[tick+1]["KEYS"][1]))


def inputs(run, frames, journal, *, overlaps=None):
    """Prove neutral gaps too. A zero SAMPLE alone cannot explain a gap."""
    writes = {s: deque() for s in SEATS}
    received, _ = astro_route.relay_inputs(run, frames[1]["OWNERS"], writes=writes)
    for seat, messages in received.items():
        for seq, (src, key, clock) in messages.items():
            sent = journal.get((seat, seq))
            require(sent and sent[:2] == (src, key) and sent[2] <= clock <= len(frames),
                    f"P{seat} unmatched relay receive {seq}")
    for (seat, seq), sent in journal.items():
        # A final heartbeat can race shutdown, never a gameplay command.
        if seq not in received[seat]:
            require(seq == len(received[seat])+1 and sent == (0, 0, len(frames)),
                    f"P{seat} missing relay receive {seq}")

    gaps, previous, last_sample = {}, {}, {}
    tick, clock, seen = 1, 0, set()
    for kind, ns, *fields in rows(run/"native.input.log"):
        require(int(ns) >= clock, "Reversed vent input clock")
        lower, clock = clock, int(ns)
        if kind == "FRAME":
            expected = {2, 3, 4} if tick == 1 else set(SEATS)
            require(fields == [str(tick)] and seen == expected and tick in frames,
                    f"Incomplete vent polls at {tick}")
            seen.clear()
            tick += 1
            continue
        require(kind == "POLL" and len(fields) == 7, "Invalid vent mailbox")
        s, seq, gen, mask, age = map(int, fields[:5])
        status, error = fields[5:]
        require(s in SEATS and s not in seen, f"Duplicate or foreign poll at {tick}")
        seen.add(s)
        prior = previous.get(s)
        # oso_mailbox_keys increments on every attempt, resetting only on
        # a new (seq, generation). OPEN neither reads nor resets that pair.
        if status == "OPEN":
            # P1 can miss an idle replacement. Prove the exact native age
            # between two sampled idle polls, not an arbitrary grace period.
            require(s == 1 and error == "13" and seq == gen == mask == 0 and prior
                    and last_sample.get(s) == tick-1 and tick < len(frames)
                    and age == prior[2]+1 < LIFETIME and int(frames[tick+1]["SAMPLES"][1])
                    and not any(int(frames[t]["KEYS"][0]) for t in (tick-1, tick, tick+1)),
                    f"Invalid idle P1 open failure at {tick}")
            previous[s] = (*prior[:2], age)
        else:
            expected = prior[2]+1 if prior and prior[:2] == (seq, gen) else 0
            require(age == expected < LIFETIME, f"Invalid P{s} mailbox age at {tick}")
            # oso_poll_input timestamps AFTER fclose. A replacement logged
            # between the immediately preceding P1 poll and this timestamp
            # can follow the read. Only bind the exact held sample present
            # at the lower bound, never reassign it to the newer sequence.
            as_of = clock
            if (s == 2 and seen == {1, 2} and last_sample.get(1) == tick
                    and last_sample.get(2) == tick-1 and seq and gen and not mask and age
                    and status == "OK" and error == "0"
                    and idle_overlap(writes[s], received[s], frames, tick, lower, clock, seq, gen)):
                as_of = lower
                if overlaps is not None:
                    overlaps.append(dict(tick=tick, seat=s, held=seq, successor=seq+1,
                                         commit_to_poll_ns=clock-writes[s][1][0]))
            astro_route.story_poll(writes, as_of, tick, s, seq, gen, mask, age, status, error)
            previous[s] = (seq, gen, age)
        if tick > len(frames):
            # The next keyboard poll may precede shutdown, without a FRAME.
            require(s == 1 and status == "OK", "Unexpected trailing vent poll")
            continue
        f = frames[tick]
        applied = tuple(map(int, f["SAMPLES"][2*s-2:2*s]+[f["KEYS"][s-1]]))
        if gen:
            src = received[s][seq][0]
            require(status == "OK" and applied == (gen, seq, mask) and gen == int(f["OWNERS"][s-1])
                    and 0 < src < tick <= src+LIFETIME,
                    f"Unbound active P{s} poll at {tick}")
            last_sample[s] = tick
        else:
            require(applied == (0, 0, 0) and not mask and tick-last_sample.get(s, 0) < LIFETIME,
                    f"Unbound neutral P{s} poll at {tick}")
            if status == "OK":
                require(received[s][seq][:2] == (0, 0), "Non-idle heartbeat")
                status = "STALE"
            gaps[tick, s] = status
    require(tick == len(frames)+1, "Short vent input journal")
    return gaps


def movement(path, frames):
    steps, leases = {}, {}
    for r in rows(path.with_suffix(".movement.log")):
        if r[0] != "MOVE1":
            continue
        t, s, lease = map(int, r[1:4])
        require(t in frames and s in (2, 3, 4) and r[4] == live.MAP and (t, s) not in steps
                and 0 < lease < 2**64 and leases.setdefault(s, lease) == lease,
                "Changed vent body, lease or clock")
        key = int(frames[t]["KEYS"][s-1])
        require(int(r[5]) == int(r[7]) == key and not key & ~int(r[6])
                and (t == 1 or (int(r[10]) == int(frames[t-1]["KEYS"][s+7])
                     and math.dist(tuple(map(float, r[11:])), pose(frames[t-1])[s-1]) < .02)),
                f"Unbound P{s} vent step at {t}")
        steps[t, s] = int(r[9])
    require(len(steps) == 3*len(frames) and len(set(leases.values())) == 3, "Missing or aliased vent body")
    return steps, leases


def receipts(events, frames, connections, steps, leases, gaps):
    """Follow one-use P2 grants in file order; only a returned add counts."""
    tick, serial, pending = 1, 0, None
    heroes, scheduled = {}, set()
    adds, neutral, losses = {}, {}, []
    for tag, stamp, engine, op, *data in events:
        require(tag == "V2" and int(stamp) == tick and tick in frames and int(engine) == tick,
                f"Wrong Learn_60 vent clock at {tick}")
        frame = frames[tick]
        if op == "schedule":
            masks = list(map(int, data))
            require(heroes.keys() == leases.keys() and len(masks) == 4 and all(0 <= m < 512 for m in masks)
                    and all(m & (1 << FANS.index(uid)) for uid in scheduled for m in masks),
                    f"Incomplete vent schedule at {tick}")
            tick += 1
            heroes.clear()
            scheduled.clear()
            continue
        if op == "hero":
            s, lease, owner, key, d9, latch, ready, blocked = map(int, data)
            require(s in leases and s not in heroes and leases[s] == lease and 0 <= d9 <= 255
                    and all(b in (0, 1) for b in (latch, ready, blocked))
                    and (owner, key) == (int(frame["OWNERS"][s-1]), int(frame["KEYS"][s-1])),
                    f"Unbound hero at {tick}")
            heroes[s] = d9
            continue
        require(len(data) == 9, "Malformed V2 event")
        uid, s, number, lease, owner, connection = identity = tuple(map(int, data[:6]))
        if not number and op in {"gate-site", "gate-native", "gate-open", "gate-off", "gate-fallback",
                                 "controller", "closed", "inactive", "far", "source", "no-guests",
                                 "rule-context", "play-state", "d9", "ineligible", "zdd", "connection",
                                 "prior-stream", "busy", "c10", "f51", "f7", "i6"}:
            continue  # no grant, hence no consumption
        # oso_direct_connection reads drivers.txt, not the current SAMPLE.
        # Neither a heartbeat nor a timeout can establish a new connection.
        require(uid in FANS and s == 2 and lease == leases[s] and owner == int(frame["OWNERS"][1])
                and connection == connections[1] > 0, f"Foreign vent identity at {tick}")
        if op == "grant":
            stage, speed, factor = int(data[6]), float(data[7]), float(data[8])
            require(pending is None and number == serial+1 and stage == 0
                    and speed == (1.5 if uid == 24 else 1) and 0 < factor <= 1,
                    f"Invalid vent grant at {tick}")
            serial = number
            pending, issued, phase = identity, int(engine), 0
            scheduled.add(uid)
            continue
        require(identity == pending and 0 <= int(engine)-issued <= 1, f"Stale or unmatched grant at {tick}")
        if phase == 0:
            turn = tick
            require(2 not in heroes, "Late vent Think")
        require(tick == turn, "Split vent dispatch")
        if op == "add":
            actual, scale, delta = map(float, data[6:])
            require(phase == 3 and (actual, scale) == (speed, factor)
                    and abs(delta-speed*factor/60) < .00001, f"Invalid stream add at {tick}")
            phase = 4
            continue
        require(tuple(map(float, data[7:])) == (speed, factor) and int(data[6]) == STAGES.get(op),
                f"Changed vent flow or stage at {tick}")
        if op == "lost-d9":
            require(phase == 2 and heroes[2] != 15, f"False d9 loss at {tick}")
            losses.append(tick)
            pending = None
            continue
        require(op == CHAIN[phase] and (phase == 0 or 2 in heroes), f"Invalid vent sequence at {tick}")
        phase += 1
        if op == "returned":
            require(heroes[2] == 15 and not steps[tick, 2] & 1 and tick not in adds and tick > 1,
                    f"Invalid airborne consumption at {tick}")
            # Contact is pre-step; the add can carry the body past the lid.
            lo, hi = BOXES[uid]
            require(all(a-.001 <= x <= b+.001 for a, x, b in zip(lo, pose(frames[tick-1])[1], hi)),
                    f"Outside vent {uid} at {tick}")
            gen, seq = map(int, frame["SAMPLES"][2:4])
            if seq:
                require(gen == connection and (tick, 2) not in gaps, "Wrong active vent socket")
            else:
                reason = gaps.get((tick, 2))
                require(not gen and not int(frame["KEYS"][1]) and reason in ("STALE", "RELEASE"),
                        f"Unproved neutral add at {tick}")
                for direction in (-1, 1):
                    require(any(n in frames and int(frames[n]["SAMPLES"][2]) == connection
                                and int(frames[n]["SAMPLES"][3])
                                for n in range(tick+direction, tick+direction*LIFETIME, direction)),
                            f"Unbounded neutral add at {tick}")
                neutral[tick] = reason
            adds[tick] = uid
            pending = None
    require(tick == len(frames)+1 and pending is None, "Truncated V2 journal")
    return adds, neutral, losses


def audit(path, frames, peers, journal):
    (_, binding), = peers[1]["drivers"]
    connections = tuple(map(int, binding[5:]))
    overlaps = []
    gaps = inputs(path.parent, frames, journal, overlaps=overlaps)
    steps, leases = movement(path, frames)
    adds, neutral, losses = receipts(rows(path.with_suffix(".vent.log")), frames, connections,
                                     steps, leases, gaps)
    # The stream delta precedes collision and limiting. Measure net rise
    # separately over each uninterrupted run, without summing retries.
    spans = []
    for t, uid in adds.items():
        if adds.get(t-1) != uid:
            start = t
        if adds.get(t+1) != uid:
            spans.append((uid, start, t, pose(frames[start-1])[1][2], pose(frames[t])[1][2]))
    points = {t: pose(frames[t])[1] for t in range(min(adds, default=len(frames)+1), len(frames)+1)}
    return dict(adds=dict(Counter(adds.values())), sampled=len(adds)-len(neutral),
                neutral=neutral, lost_d9=losses, spans=spans, poll_overlaps=overlaps,
                peak=max(((p[2], t) for t, p in points.items()), default=None),
                closest_bank=min(((math.dist(p, live.BANK), t, p) for t, p in points.items()), default=None))
