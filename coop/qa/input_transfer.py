"""Verify an isolated, uninterrupted forced-map input exercise from recorded files."""


def audit_transfer(logs, row, keys, samples, boundary, old_epoch):
    """Trace the old map's last heartbeat through the new map's first movement.

    A stale mailbox can retain a sequence number, but its mask and generation
    must both be zero. After the transfer every applied receipt must originate
    from a new-map send, including those never acknowledged by the client.
    """
    slot = row.seat

    def require(ok, message):
        if not ok:
            raise ValueError(f"P{slot} transfer: {message}")

    for journal in ("relay.input.log", "native.input.log"):
        require((logs / journal).is_file(), f"missing {journal}")
    sent = {seq: (epoch, mask, source, step)
            for (epoch, seq), (mask, source, step) in row.sent.items()}
    edges = (logs / f"client-{row.client}.edges.log").read_text(encoding="ascii")
    events = [tuple(map(int, line.split()[1:])) for line in edges.splitlines()]
    frozen = [e[0] for e in events if e[2] and e[3] == boundary]
    require(frozen, "loading input not captured")
    fresh = [e for e in events if e[2] and e[3] > boundary]
    require(fresh and fresh[0][4] > old_epoch, "no fresh controls after transfer")
    start_step, _, _, start_tick, _, _ = fresh[0]
    for seq, (epoch, mask, source, step) in sent.items():
        if mask and (source >= boundary or step >= frozen[0]):
            require(epoch > old_epoch and step >= start_step and source >= start_tick,
                    f"early guest control {seq}")

    def current(seq, mask):
        command = sent.get(seq)
        return (command and command[0] > old_epoch and command[1] == mask
                and command[2] > boundary)

    first_active = first_receipt = None
    for tick in range(boundary + 1, max(max(keys), max(samples)) + 1):
        require(tick in keys and tick in samples, f"incomplete frame {tick}")
        generation, seq = samples[tick][2*slot-2:2*slot]
        mask = keys[tick][slot-1]
        if generation or seq or mask:
            require(generation == row.generation and current(seq, mask) and sent[seq][2] < tick,
                    f"stale or unverified host control {seq} at {tick}")
            first_receipt = first_receipt or tick
        if mask:
            first_active = first_active or tick
    require(first_active and first_active > start_tick and first_receipt < first_active,
            "missing neutral handoff before fresh movement")

    stale = neutral = 0
    received, committed = set(), set()
    for line in (logs / "relay.input.log").read_text(encoding="ascii").splitlines():
        kind, _, seat, owner, seq, mask, tick, ref, reason = line.split()
        seat, owner, seq, mask, tick, ref = map(int, (seat, owner, seq, mask, tick, ref))
        if seat != slot or tick < boundary or tick > first_active:
            continue
        require(owner == row.generation and seq in sent, f"foreign relay record {seq}")
        if kind == "RECV":
            require(sent[seq][1:3] == (mask, ref), f"relay input mismatch {seq}")
            received.add(seq)
        else:
            require(kind == "COMMIT", "unexpected relay event")
            if reason == "STALE":
                require(not mask and not ref, f"stale mailbox retained input {seq}")
                stale += 1
            if tick > boundary and (mask or ref):
                require(ref == row.generation and current(seq, mask) and seq in received,
                        f"cross-map relay commit {seq}")
                committed.add(seq)
            if mask:
                require(tick > boundary, f"non-neutral loading commit {seq}")
    require(stale, "no rejected loading heartbeat")
    require(samples[first_receipt][2*slot-1] in committed, "missing fresh neutral write")

    # Polls are logged before FRAME closes the group. Some seats have no
    # poll on the very first frame. Do not invent a neutral read for them.
    after_exit = False
    last_frame = None
    activity, sampled = set(), set()
    for line in (logs / "native.input.log").read_text(encoding="ascii").splitlines():
        parts = line.split()
        if parts[0] == "FRAME":
            tick = int(parts[2])
            if after_exit:
                require(tick == last_frame + 1, "discontinuous native frames")
            if tick == first_active:
                break
            require(not activity, f"early raw input on frame {tick}")
            after_exit = tick == boundary or after_exit
            last_frame = tick
        elif after_exit and parts[0] == "POLL" and int(parts[2]) == slot:
            seq, generation, mask = map(int, parts[3:6])
            if mask or generation:
                require(generation == row.generation and current(seq, mask),
                        f"cross-map native poll {seq}")
                require(seq in committed, f"uncommitted native poll {seq}")
                if parts[7] == "OK":
                    sampled.add(seq)
            if mask:
                activity.add(seq)
            elif parts[7] == "OK":
                neutral += 1
    else:
        raise ValueError(f"P{slot} transfer: missing native frame {first_active}")
    require(neutral and samples[first_receipt][2*slot-1] in sampled
            and samples[first_active][2*slot-1] in activity & sampled,
            "missing neutral or first active native poll")
    return dict(first_receipt=first_receipt, first_active=first_active,
                stale_commits=stale, neutral_polls=neutral)
