"""Compare one-step guest jump presses with sent, sampled and returned input."""
import argparse
import json
from pathlib import Path

if __package__:
    from .input_samples import host_rows, timelines
    from .input_transfer import audit_transfer
else:
    from input_samples import host_rows, timelines
    from input_transfer import audit_transfer

JUMP = 16


def transfer_boundary(logs, target):
    ticks = [int(parts[1]) for path in logs.glob("*.trace")
             for line in path.read_text(encoding="ascii").splitlines()
             if (parts := line.split()) and parts[0] == "BOUNDARY"
             and parts[2:4] == ["TEST_EXIT", target]]
    if len(ticks) != 1 or ticks[0] < 1:
        raise ValueError(f"Missing unique test exit to {target}")
    return ticks[0]


def missed_press(logs, seat, owner, seq, source):
    """Describe the exact write window. A read during a write is ambiguous."""
    report = dict(seq=seq, source=source)
    relay, native = logs / "relay.input.log", logs / "native.input.log"
    if not relay.is_file() or not native.is_file():
        return report
    start = end = None
    for line in relay.read_text(encoding="ascii").splitlines():
        kind, ns, slot, generation, packet, mask, tick, _, reason = line.split()
        if (int(slot), int(generation)) != (seat, owner):
            continue
        if int(packet) == seq and kind == "RECV":
            report.update(receive_tick=int(tick), received=reason)
        if kind == "COMMIT":
            if start is not None:
                end = int(ns)
                report.update(next_seq=int(packet), next_tick=int(tick),
                              mailbox_ms=round((end-start)/1e6, 3))
                break
            if int(packet) == seq and int(mask) & JUMP:
                start = int(ns)
                report.update(commit_tick=int(tick), committed=reason)
    if end is not None:
        polls = []
        for line in native.read_text(encoding="ascii").splitlines():
            fields = line.split()
            if fields[0] == "POLL" and int(fields[2]) == seat and start <= int(fields[1]) < end:
                polls.append((int(fields[3]), int(fields[4]), fields[7]))
        report["polls_between_commits"] = polls
    return report


def _taps(path, seat):
    taps, holds = {}, []
    previous = epoch = step = tick = 0
    active = None
    for line in path.read_text(encoding="ascii").splitlines():
        kind, *fields = line.split()
        if (kind != "EDGE" or len(fields) != 6 or
                any(not v.isdigit() or len(v) > 10 or int(v) > 0xffffffff for v in fields)):
            raise ValueError(f"Malformed edge in {path.name}: {line}")
        local, before, mask, source, rev, slot = map(int, fields)
        if (slot != seat or not source or source < tick or not rev or rev < epoch or local <= step
                or before == mask or mask > 32767 or before != (previous if rev == epoch else 0)):
            raise ValueError(f"Out-of-order edge in {path.name}: {line}")
        if rev != epoch and active:
            raise ValueError(f"Jump crosses a motion reset in {path.name}")
        if (before ^ mask) & JUMP:
            if mask & JUMP:
                active = local, source, mask
            else:
                start, captured, pressed = active
                if local == start + 1:
                    taps[rev, start] = (captured, pressed)
                else:
                    holds.append((rev, start, local))
                active = None
        previous, epoch, step, tick = mask, rev, local, source
    if active or not taps:
        raise ValueError(f"Missing completed one-step jump presses in {path.name}")
    return taps, holds


def check_edges(world, logs, players, *, require_delivery=False, transfer_tick=None,
                audit_loading=False):
    """Measure loss, optionally requiring exactly one acknowledged host rise per tap.

    The tap interval starts when oso_send captures a changed control and ends
    before its next call. The send counter uses that same local step clock.
    """
    if not 1 <= players <= 4:
        raise ValueError("Expected one to four clients")
    if audit_loading and transfer_tick is None:
        raise ValueError("Loading audit requires a recorded transfer")
    samples = host_rows(world, host=True, channel=b"SAMPLES")
    keys = host_rows(world, host=True, channel=b"KEYS")
    result = {}
    for row in timelines(samples, keys, logs, players):
        i, seat = row.client, row.seat
        taps, holds = _taps(logs / f"client-{i}.edges.log", seat)
        if transfer_tick is not None:
            frozen = {edge for edge,(tick,_) in taps.items() if tick == transfer_tick}
            taps = {edge:value for edge,value in taps.items() if edge not in frozen}
            if (not frozen or not taps or holds or
                    max(epoch for epoch,_ in frozen) >= min(epoch for epoch,_ in taps) or
                    min(tick for tick,_ in taps.values()) <= transfer_tick):
                raise ValueError(f"Missing distinct loading and gameplay taps for P{seat}")
            # Validate every frame before the first genuine press, including
            # the first frame of the new map even if no SAMPLES row exists.
            first = min(tick for tick,_ in taps.values())
            for tick in range(transfer_tick, first+1):
                if tick not in keys or keys[tick][seat-1] & JUMP:
                    raise ValueError(f"Missing or non-neutral jump during P{seat} transfer at {tick}")
        sends, held = {}, set()
        for (epoch, seq), (mask, source, step) in row.sent.items():
            if not (mask & JUMP):
                continue
            edge = (epoch, step)
            if transfer_tick is not None and (edge in frozen or source <= transfer_tick):
                raise ValueError(f"P{seat} sent a loading jump at {source}")
            if edge not in taps:
                if any(epoch == rev and start <= step < end for rev, start, end in holds):
                    held.add(seq)
                    continue
                raise ValueError(f"Cannot attribute P{seat} jump {seq} to a local step")
            captured, pressed = taps[edge]
            if source < captured or mask != pressed:
                raise ValueError(f"P{seat} jump {seq} changed before send")
            sends[seq] = (edge, source, mask)
        consumed, rises = set(), {}
        for tick, values in samples.items():
            generation, seq = values[2*seat-2:2*seat]
            if generation != row.generation or seq not in sends:
                continue
            edge, source, mask = sends[seq]
            if tick <= source or tick not in keys or keys[tick][seat-1] != mask:
                raise ValueError(f"Host disagrees for P{seat} jump {seq} at {tick}")
            consumed.add(edge)
        # A newer sequence can still be holding the previous press. Require
        # consecutive native KEYS rows and the exact sequence at the rise.
        unmatched = 0
        for tick, values in keys.items():
            if not values[seat-1] & JUMP or tick-1 not in keys or keys[tick-1][seat-1] & JUMP:
                continue
            generation, seq = samples[tick][2*seat-2:2*seat] if tick in samples else (0, 0)
            if (generation and generation != row.generation) or seq in held:
                continue
            if seq not in sends:
                unmatched += 1
                continue
            rises.setdefault(sends[seq][0], []).append((seq, tick))
        sent = {item[0] for item in sends.values()}
        acked = {sends[q][0] for q in row.returned.keys() & sends.keys()}
        if not acked <= consumed:
            raise ValueError(f"Unverified P{seat} jump acknowledgement")
        delivered = set()
        for edge, events in rises.items():
            if len(events) == 1:
                seq, tick = events[0]
                if row.returned.get(seq, 0) >= tick:
                    delivered.add(edge)
        result[seat] = dict(generation=row.generation, captured=len(taps),
                            sent=len(sent), sampled=len(consumed),
                            acknowledged=len(acked), longer_holds=len(holds),
                            rising_edges=sum(map(len, rises.values())), unmatched_rises=unmatched,
                            delivered=len(delivered),
                            lost_before_send=len(taps)-len(sent),
                            lost_before_host=len(sent-consumed),
                            lost_before_ack=len(consumed-acked))
        if transfer_tick is not None:
            result[seat].update(blocked_loading=len(frozen), transfer_tick=transfer_tick)
            if audit_loading:
                result[seat]["handoff"] = audit_transfer(logs, row, keys, samples, transfer_tick,
                                                         max(epoch for epoch,_ in frozen))
        if sent-consumed:
            result[seat]["missed"] = [missed_press(logs, seat, row.generation, seq, source)
                                      for seq,(edge,source,_) in sends.items() if edge not in consumed]
        if require_delivery and (delivered != taps.keys() or unmatched):
            raise ValueError(f"Incomplete jump delivery for P{seat}: {result[seat]}")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, help="Campaign run directory containing client logs")
    parser.add_argument("--require-delivery", action="store_true",
                        help="Fail unless each tap has one matching KEYS rise and ACK")
    parser.add_argument("--transfer-to", help="Check isolated loading taps at the recorded TEST_EXIT")
    parser.add_argument("--audit-loading", action="store_true", help="Require relay and native input journals")
    args = parser.parse_args()
    folder = args.logs
    world, = folder.glob("*.world.log")
    count = len(list(folder.glob("client-*.prediction.log")))
    if not 1 <= count <= 4:
        parser.error("Expected one to four client prediction logs")
    try:
        boundary = transfer_boundary(folder, args.transfer_to) if args.transfer_to else None
        report = check_edges(world, folder, count, require_delivery=args.require_delivery,
                             transfer_tick=boundary, audit_loading=args.audit_loading)
    except ValueError as exc:
        parser.error(str(exc))
    print(json.dumps(report, indent=2, sort_keys=True))
