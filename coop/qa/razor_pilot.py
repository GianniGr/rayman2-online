"""Offline evidence for a single direct, four-seat P162 flight recording."""
from collections import Counter, namedtuple
from contextlib import closing
from heapq import merge

from campaign.compile_events import require
from net.server import INPUT_AGE, RELEASE_AFTER
from qa import razor_intermission as ri, razor_live as live, razor_victory as victory
from qa.astro_route import INPUT_LIFETIME


Write = namedtuple("Write", "ns seq gen mask world source reason")
Poll = namedtuple("Poll", "ns write age status first repeat", defaults=(False,))


def records(path, kinds):
    """Keep the original order of each QPC stream. Never sort a broken log."""
    previous = 0
    with path.open("rb") as stream:
        for n, raw in enumerate(stream, 1):
            row = raw.decode("ascii").split()
            require(raw.endswith(b"\n") and row and row[0] in kinds and
                    len(row) == (3 if row[0] == "FRAME" else 9),
                    f"torn or malformed {path.name}:{n}")
            kind = row[0]
            label = {"FRAME": -1, "POLL": 7}.get(kind, 8)
            for i in range(1, len(row)):
                if i != label:
                    require(row[i].isdigit() and str(int(row[i])) == row[i],
                            f"invalid number in {path.name}:{n}")
                    row[i] = int(row[i])
            ns = row[1]
            require(ns > previous, f"invalid or reversed QPC in {path.name}:{n}")
            previous = ns
            yield ns, kind, row[2:]


def history(r, first, last, outside):
    """Merge actual writes and reads. FRAME *closes* the preceding POLLs.

    RECV and COMMIT report the relay's last WORLD, which may lag simulation.
    P1's changed frame advances on a new (seq, generation), not on a send,
    a COMMIT, a failed open, or the first public SAMPLE after a scene.
    """
    with closing(records(r.folder/"relay.input.log", {"RECV", "COMMIT"})) as relay, \
            closing(records(r.folder/"native.input.log", {"POLL", "FRAME"})) as native:
        return joined(r, first, last, outside, relay, native)


def joined(r, first, last, outside, relay, native):
    received, writes, polls = {}, {}, {}
    previous_write, pending, last_number = {}, {}, {}
    world = closed = changed = frame_ns = 0
    identity = primary = None
    primary_recv = 0
    order = []
    backed = False
    # Independent events may share a QPC quantum. Process relay first so
    # neither a tied FRAME nor a tied COMMIT can justify the other stream.
    for ns, kind, fields in merge(relay, native, key=lambda row: row[0]):
        t = closed+1
        if kind == "FRAME":
            require(fields == [t] and t <= r.last, f"wrong native FRAME at {t}")
            require(not pending, f"unresolved off-mount POLL at {t}")
            frame_ns = ns
            if first <= t <= last:
                require(primary and order == [1, 2, 3, 4], f"missing or ambiguous mounted POLLs at {t}")
                # Guest POLLs precede seat apply. Even the last of these
                # must still be inside the original P1 receipt deadline.
                if primary.repeat and last_poll-polled_recv >= RELEASE_AFTER*1_000_000_000:
                    primary = primary._replace(repeat=False)
                polls[t] = primary
            primary, order, closed = None, [], t
            continue
        seat = fields[0]
        require(seat in live.SEATS, f"invalid input seat at {ns}")
        prior = writes.get(seat)
        if kind != "POLL":
            _, lease, seq, mask, tick, value, reason = fields
            require(lease == seat and world <= tick <= closed,
                    f"wrong P{seat} generation or relay WORLD at {ns}")
            world = tick
            number, source, sent, at = received.get(seat, (0, 0, 0, 0))
            if kind == "RECV":
                require(seq == number+1 and r.peers[seat-1].sent.get(seq) == (value, mask)
                        and source <= value <= tick and (value or not mask)
                        and reason == ("OK" if value and tick-value <= INPUT_AGE else "STALE"),
                        f"unmatched P{seat} RECV {seq} at WORLD {tick}")
                received[seat] = seq, value, mask, ns
                continue
            if not seq:
                # Supervisor cleanup may be one Windows timer quantum early.
                tolerance = 16_000_000 if (tick == r.last and not sent and prior and
                                           prior.seq == number and prior.gen) else 0
                require(prior and prior.seq and reason == "EXPIRED" and not mask and not value
                        and ns-at >= RELEASE_AFTER*1_000_000_000-tolerance,
                        f"invalid P{seat} timeout at WORLD {tick}")
                source = 0
            else:
                # A previously OK sample can be retired by publish_input
                # after the source leaves the 45-tick playable window.
                fresh = source and tick-source <= INPUT_AGE
                expected = (seat, sent, "OK") if fresh else (0, 0, "STALE")
                require(seq == number and (value, mask, reason) == expected
                        and (seq > last_number.get(seat, 0) or
                             (seq == prior.seq and prior.gen and not fresh)),
                        f"unmatched or superseded P{seat} COMMIT {seq} at WORLD {tick}")
                last_number[seat] = seq
            if seat in pending:
                require(pending.pop(seat) == (seq, value, mask),
                        f"unmatched earlier P{seat} POLL before COMMIT {seq}")
            previous_write[seat] = prior
            writes[seat] = Write(ns, seq, value, mask, tick, source, reason)
            if seat == 1:
                primary_recv = at
            continue

        last_poll = ns
        _, seq, gen, mask, age, status, error = fields
        require(prior and age <= INPUT_LIFETIME and seat not in pending, f"unbacked P{seat} POLL at {t}")
        matched = prior.ns < ns
        if status == "OPEN":
            require(error == 13 and seq == gen == mask == 0, f"invalid P{seat} OPEN at {t}")
        else:
            expected = "RELEASE" if not seq else "EXPIRED" if age == INPUT_LIFETIME else "OK"
            require(error in (0, 13) and status == expected and gen in (0, seat)
                    and (seq or not gen) and (gen or not mask), f"invalid P{seat} POLL at {t}")
            matched &= (seq, gen, mask) == (prior.seq, prior.gen, prior.mask)
        if not matched:
            # COMMIT is timestamped after replacement and POLL after close.
            # A race outside the mount cannot establish a mounted command.
            require(not first <= t <= last, f"P{seat} POLL disagrees with latest COMMIT at {t}")
            # Even off-mount require a matching adjacent replacement
            # within the same pair of FRAME stamps.
            older = previous_write[seat]
            if not older or prior.ns <= frame_ns or (seq, gen, mask) != (older.seq, older.gen, older.mask):
                pending[seat] = seq, gen, mask
            outside.append(dict(tick=t, seat=seat, poll=seq, latest_commit=prior.seq))
        if seat == 1:
            new = status != "OPEN" and identity != (seq, gen)
            if new:
                identity, changed, backed = (seq, gen), t, matched
            # oso_keyboard preloads elapsed-1, then oso_mailbox_keys
            # increments (also on OPEN). A second same-frame read ages to 1.
            expected = 0 if new else min(INPUT_LIFETIME, max(1, t-changed))
            require(age == expected, f"wrong P1 native age at {t}: {age}, expected {expected}")
            if first <= t <= last and status == "OK" and gen:
                require(backed, f"unbacked first P1 POLL at {changed}")
            repeat = bool(primary and primary.first == t and primary.write == prior
                          and primary.status == status == "OK" and gen and not mask and age == 1
                          and 0 < ns-primary_recv < RELEASE_AFTER*1_000_000_000
                          and (not primary.age or primary.repeat))
            polled_recv = primary_recv
            primary = Poll(ns, prior, age, status, changed, repeat)
        if seat != 1 or not order or order[-1] != 1:
            order.append(seat)
    # A final keyboard read after the last published WORLD is not a sample.
    require(closed == r.last and order in ([], [1]), "short FRAME history or unfinished simulation")
    require(not pending and all(i in writes and received[i][0] == len(r.peers[i-1].sent) for i in live.SEATS),
            "incomplete relay command history")
    return polls


def timing(r, first, last):
    """Prove the two clocks even when the ride itself cannot qualify."""
    outside = []
    polls = history(r, first, last, outside)
    report = dict(first=first, last=last, mounted=len(polls), outside_mount_unmatched=outside,
                  max_source_age=0, max_native_age=0, source_over_15=[], silent_ticks=0,
                  directional_ticks=0, fire_ticks=0, measured_sequences=0)
    previous = 0
    for t, poll in polls.items():
        f, w = r.frames[t], poll.write
        measured = poll.status == "OK" and w.gen == 1
        expected = (1, w.seq, w.mask) if measured else (0, 0, 0)
        require((*f.samples[:2], f.keys[0]) == expected, f"P1 POLL/SAMPLES/KEYS mismatch at {t}")
        report["directional_ticks"] += bool(f.keys[0] & 15)
        report["fire_ticks"] += bool(f.keys[0] & live.FIRE)
        if not measured:
            report["silent_ticks"] += 1
            continue
        age = t-w.source
        require(0 < age <= INPUT_AGE and w.seq >= previous, f"stale P1 source at {t}")
        report["measured_sequences"] += w.seq != previous
        previous = w.seq
        report["max_source_age"] = max(report["max_source_age"], age)
        report["max_native_age"] = max(report["max_native_age"], poll.age)
        if age > INPUT_LIFETIME:
            report["source_over_15"].append(dict(tick=t, seq=w.seq, source=w.source,
                committed=w.world, first_poll=poll.first, age=poll.age))
    return polls, report


def observe(r):
    """Keep clock observations available even on a casualty or failed C2."""
    mounted = [t for t, f in r.frames.items() if f.vehicle and f.vehicle[:6] == live.MOUNT[:6]]
    require(mounted and mounted == list(range(mounted[0], mounted[-1]+1)), "no continuous P1 mount")
    r.pilot_polls, report = timing(r, mounted[0], mounted[-1])
    report["passenger_masks"] = sorted({int(r.frames[t].vehicle[6]) for t in mounted})
    report["dead_masks"] = sorted({r.frames[t].dead for t in mounted})
    report["analog_reads"] = sum(r.ops.get((t, 24), []).count((3, "eProc_ReadAnalogJoystick", -1))
                                 for t in mounted)
    report["rotation_calls"] = sum(name.startswith("eProc_RotatePersoAround") for t in mounted
                                   for _, name, _ in r.ops.get((t, 24), ()))
    report["basis_changes"] = sum(r.frames[t].vehicle[10:16] != r.frames[t-1].vehicle[10:16]
                                  for t in mounted[1:])
    return report


def launches(r, first, last):
    """Bind #25 F66 to its pool allocation, distinct from #20's I21 pair."""
    shots, edges, charges = {}, Counter(), {}
    for row in r.shots:
        p = row.split()
        t = int(p[2])
        if p[1] == live.LEVEL and p[3] == "ALLOC" and first <= t <= last and p[-1] == "SUN_basic":
            slot, serial = map(int, p[4:6])
            require(p[6:] == "0 0 0 1 faisceau SUN_basic".split() and 0 <= slot < 1024
                    and 0 < serial < 2**64 and serial not in shots, f"invalid SUN_basic SHOT at {t}")
            shots[serial] = t, slot
    for _, t, key in r.visit["rows"]:
        if first <= t <= last+1 and key[2:] == (6, 12, 0, 1, 4):
            edges[t, key[1]-65537] += 1
    hands = set()
    previous = 0
    # Native tracing opens charge.log lazily, on the first event.
    idle = not shots and not edges and not any(r.frames[t].keys[0] & live.FIRE for t in range(first, last+1))
    for row in ri.lines(r.folder/"charge.log", optional=idle):
        p = row.split()
        require(len(p) == 14 and p[:2] == ["CHARGE", live.LEVEL]
                and p[3] in ("ALLOC", "WRITE", "READ", "HAND", "I9_R2"), "malformed CHARGE")
        t = int(p[2])
        require(max(1, previous) <= t <= r.last, f"wrong CHARGE clock at {t}")
        previous = t
        actor, slot, serial, allocated, *owner = map(int, p[4:])
        if p[3] == "I9_R2":
            hands.update(owner[4:])
            require(actor == 20 and not any([slot, serial, allocated, *owner[:4]]), "wrong I9 receipt")
            continue
        require(owner == [1, 1, 1, 1, 0, 0] and shots.get(serial) == (allocated, slot),
                f"unpaired #25 charge at {t}")
        if p[3] != "ALLOC":
            hands.add(serial)
            require(actor in (21, 22) and charges.get(allocated) == (slot, serial),
                    f"unpaired hand charge at {t}")
            continue
        require(t == allocated and actor == 25 and t not in charges, f"wrong #25 allocation at {t}")
        charges[t] = slot, serial
        # A newly allocated slot can run on this step or the next.
        edge = (t, slot) if edges[t, slot] else (t+1, slot)
        require(edges[edge] == 1, f"missing or duplicate #25 pool edge at {t}")
        del edges[edge]
    require(not edges, "unwitnessed #25 pool edge")
    hostile = Counter()
    for serial, (t, slot) in shots.items():
        if charges.get(t) != (slot, serial):
            hostile[t] += 1
            require(any(e.id == 20 and not e.reflex and (e.old, e.new) == (21, 22)
                        for e in r.edges.get(t, ())), f"unwitnessed SUN_basic at {t}")
    require(all(count == 2 for count in hostile.values()), "ambiguous I21 SUN_basic pair")
    beams = []
    for t, hit in r.hits.items():
        if t < first or not hit[-1]:
            continue
        beam = victory.beam_contact(r.contacts[t])
        require(beam and beam.serial not in hands and t <= last
                and (beam.seat, beam.owner, beam.lease, beam.generation) == (1, 1, 1, 1)
                and charges.get(beam.allocated) == (beam.slot, beam.serial), f"unbacked pilot BEAM at {t}")
        victory.verify_beam_life(beam, t, r.living, r.scenes)
        beams.append(t)
    return charges, beams


class Proof:
    """Replay the measured P1 mount; no inference from a public zero alone."""

    def __init__(self, r, ride):
        require(r.plan.get("pilot") in live.REARM_PILOTS and ride["passengers"] == 14,
                "need a four-seat P162 rearm pilot")
        first, last = ride["installed"], ride["last_flight"]
        self.r = r
        if hasattr(r, "pilot_polls"):
            self.polls = r.pilot_polls
            require(list(self.polls) == list(range(first, last+1)), "wrong mounted POLL interval")
        else:
            self.polls, ride["timing"] = timing(r, first, last)
        self.charges, beams = launches(r, first, last)
        self.report = ride["input_audit"] = dict(verified=False, gaps=[], launches=list(self.charges), beams=beams)
        self.start = first
        self.armed = False
        self.gap = None
        self.sequence = 0
        self.waiting = True

    def step(self, t, pitch, turn, ops):
        f, prev = self.r.frames[t], self.r.frames[t-1]
        poll = self.polls[t]
        w = poll.write
        measured = poll.status == "OK" and w.gen == 1
        if not measured:
            if self.gap is None or self.armed:
                self.gap = dict(start=t, missing=[], neutral=None, resumed=None)
                self.report["gaps"].append(self.gap)
            self.gap["missing"].append([t, poll.status if poll.status != "OK" else w.reason, w.seq])
            self.start, self.armed, self.waiting = t, False, True
        receipts = [op for op in ops if op[1] == "RAZOR_NEUTRAL_REPEAT"]
        if receipts:
            require(measured and self.sequence and not self.armed and poll.repeat
                    and poll.first == t and poll.age == 1 and not w.mask
                    and w.seq > self.sequence and w.source >= self.start
                    and receipts == [(0, "RAZOR_NEUTRAL_REPEAT", w.seq)]
                    and (3, "eProc_ReadAnalogJoystick", -1) in ops
                    and ops.index(receipts[0]) < ops.index((3, "eProc_ReadAnalogJoystick", -1)),
                    f"unbacked repeated neutral at {t}")
        enabled = measured and self.armed
        if measured:
            require(self.armed or self.gap or not w.mask, f"pilot command before fresh neutral at {t}")
            if not self.armed and (not poll.age or receipts) and not w.mask and w.seq > self.sequence and w.source >= self.start:
                self.armed = True  # this neutral itself is swallowed
                if self.gap:
                    self.gap["neutral"] = t
            self.sequence = w.seq
        if enabled and w.mask & 15:
            self.waiting = False
        rotations = [name for _, name, _ in ops if name.startswith("eProc_RotatePersoAround")]
        axes = ("X" if pitch else "") + ("YZ" if turn else "")
        # #24 I13r3, PC macro 0xfc543. D45 is assigned under the
        # horizontal threshold but the Y/Z calls are gated by input 14.
        # A pitch-only pass can run both calls; it earns no turn credit.
        if pitch and not turn and len(rotations) > 1:
            read = (3, "eProc_ReadAnalogJoystick", -1)
            tail = [(3, "eFunc_AbsoluteValue", -1), (3, "eCond_Greater", 1),
                    (3, "eProc_RotatePersoAroundXwithOffset", -1), (3, "eFunc_GetDeltaT", -1),
                    (3, "eFunc_AbsoluteValue", -1), (3, "eCond_Greater", 0),
                    (3, "eCond_Greater", 1), (3, "eCond_PressedBut", 0),
                    (3, "eCond_PressedBut", 0), (3, "eCond_Ou", 0),
                    (3, "eProc_RotatePersoAroundYwithOffset", -1),
                    (3, "eProc_RotatePersoAroundZwithOffset", -1),
                    (3, "eProc_ChangeOneCustomBit", -1), (3, "eCond_Greater", 1)]
            hp_sync = [(4, name, -1) for name in ("eProc_SetHitPoints", "eFunc_GetHitPoints",
                                                  "eProc_SetHitPointsMax", "eFunc_GetHitPointsMax")]
            require(enabled and (w.mask & 15) in (1, 2) and ops.count(read) == 1
                    and ops[ops.index(read)+1:] in (tail, tail+hp_sync), f"unbound pitch-only banking at {t}")
            self.report["pitch_bank_ticks"] = self.report.get("pitch_bank_ticks", 0)+1
            axes = "XYZ"
        require(rotations == [f"eProc_RotatePersoAround{axis}withOffset" for axis in axes],
                f"unexpected #24 rotation at {t}")
        if self.waiting:
            require(not axes and (not prev.vehicle or prev.vehicle[10:16] == f.vehicle[10:16]),
                    f"#24 moved before rearm at {t}")
        if t in self.charges:
            require(enabled and w.mask & live.FIRE and not prev.keys[0] & live.FIRE,
                    f"#25 launch without authorized FIRE edge at {t}")
        if enabled and self.gap and not self.gap["resumed"] and (
                pitch and (w.mask & 3) in (1, 2) or turn and (w.mask & 12) in (4, 8)):
            self.gap["resumed"] = t
        return enabled, measured and self.armed and not enabled

    def finish(self):
        for gap in self.report["gaps"]:
            require(gap["neutral"] and gap["resumed"], f"unresolved pilot gap at {gap['start']}")
        self.report["verified"] = True
