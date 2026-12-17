"""Read-only proof of the fixed Learn_30 basic Lum #34 (key 7) on P2's gate route.

python -B -m qa.forest_lum GATE [--continuation EXIT]
"""
import argparse
import contextlib
import hashlib
import json
import math
import sys
from pathlib import Path

from net import checkpoints as cp
from net.host import recovery_report
from qa import hub_destination as hub, learn30_exit as onward, learn30_gate_route as gate
from qa.checkpoint_live import award_marker, world_fields
from qa.controls_live import check
from qa.switch_live import rows


ITEM = (34, 9, 21)  # Learn_30 personal, family and model IDs, not generated slots.
POSITION = (-104.39, 216.284, 2.77824)
KEY = 1 << (7-1)
EARNED = [1, 0, 1]


def manifest(folder):
    check(not folder.name.lower().startswith("diagnostic-") and not list(folder.glob("DIAGNOSTIC-*")),
          "Diagnostic capture")
    return json.loads((folder/"start.json").read_bytes())


def contact(credit, pickup):
    """This route has one removal. Require the complete reaction, in native order."""
    check(len(pickup) == 1 and len(pickup[0]) == 8, "Missing or competing pickup")
    _, _, local, _, _, _, reads, _ = pickup[0]
    check(pickup[0] == f"TAKEN_OR_DEAD Learn_30 {local} 34 Lums 2 {reads} 3".split()
          and int(reads) > 0, "Missing scoped P2 removal of #34")
    check(len(credit) == 12 and credit[0] == f"YELLOW Learn_30 {local} 34 3 50 49".split()
          and credit[1] == f"CONTACT Learn_30 {local} 34 1 2 1 1 0 1".split(),
          "Missing unique weighted P2 contact for #34")
    timer = int(credit[7][-1])
    check(0 < timer <= 0xffffffff and credit[2:] == [line.split() for line in (
        "TYPES 0 5 0 0 0 0", "VAR 0 0 4 0 1 1", "VAR 0 3 4 0 7 7",
        "VAR 0 4 1 0 0 0", "VAR 0 5 1 0 0 0", f"VAR 0 6 4 0 {timer} {timer}",
        "TYPES 3 5 5 0 1 2", "VAR 3 43 1 0 50 49", "VAR 3 45 1 128 0 1",
        "KEYBIT 7 0 0 64")], "Wrong fixed Lum, idle timer, remaining count, ordinal or KEYBIT")
    return int(local), timer


def sample(row, parts, taken, *, teardown=False):
    """gate.replay checks WORLD/FLAGS/CELLS, but not the common CREDIT channel."""
    t = row["tick"]
    data = parts[b"WORLD"]
    digest = hashlib.sha256(b" ".join([b"WORLD", str(t).encode(), *data])).hexdigest()
    expected = EARNED if taken else [0, 0, -1]
    check(row["level"] == onward.SOURCE and row["world_sha256"] == [digest]*4
          and row["credit"] == list(map(int, parts[b"CREDIT"])) == expected,
          f"Wrong four-peer WORLD or CREDIT at {t}")
    if not (teardown and row["cells"] is None):
        check(row["flags"] == list(map(int, parts[b"FLAGS"])) and row["flags"][2] == int(taken)
              and row["cells"] == list(map(int, parts[b"CELLS"])) and row["cells"][0] == (KEY if taken else 0),
              f"Wrong ordinal or key 7 at {t}")
    actor, = (a.split(b",") for a in data[4:] if a.startswith(b"34,"))
    check(actor[1:3] == [b"Lums", b"CHR_lums_basic"] and int(actor[3]) & 5 == (1 if taken else 4)
          and math.dist(tuple(map(float, actor[6:9])), POSITION) < .002,
          f"Wrong fixed actor or retirement at {t}")


def transition(folder, trace, proof, local):
    last = proof["shared_ticks"]
    clock = hub.clocks([trace], 1, last, 0, hub.ONWARD)
    tick, = (t for t, native in clock.items() if native == local)
    check(proof["response_tick"] < tick <= proof["ceiling_tick"], "Contact outside P2 launch")
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream, (folder/"frames.jsonl").open() as peers:
        frames = hub.host_frames(stream, 1, last)
        previous = None
        for t, row in enumerate(map(json.loads, peers), 1):
            parts = next(frames, None)
            check(parts and row["tick"] == t, f"Missing shared tick {t}")
            sample(row, parts, t >= tick)
            if t == tick:
                check(row["cells"] == [KEY, *previous["cells"][1:]]
                      and row["flags"] == [*previous["flags"][:2], 1, *previous["flags"][3:]]
                      and len(row["xyz"]) == 4 and row["xyz"][1][2] > previous["xyz"][1][2]
                      and [i for i, p in enumerate(row["xyz"], 1) if math.dist(p, POSITION) < 3.5] == [2],
                      "Unrelated inventory change or ambiguous P2 approach")
            previous = row
        check(previous and previous["tick"] == last, "Truncated gate capture")
    return tick


def ownership(raw, taken):
    fields = world_fields(raw)
    check(int.from_bytes(fields["42[0]"][-1], "little") == (KEY if taken else 0)
          and int.from_bytes(fields[45][-1], "little") == int(taken), "Wrong saved key 7 or ordinal")


def award(raw, magic):
    """Only for a validated CP2 generation or committed ledger."""
    check(raw[:4] == magic and cp.HEADER.unpack_from(raw)[3:] == (*EARNED, 1)
          and cp.weighted_items(raw) == {(ITEM, 1)} and award_marker(raw) == bytes((3, 43, 50, 49)),
          f"Missing {magic.decode()} unit weight for Learn_30 #34 or wrong counter")


def verify_continuation(folder, source, checkpoint):
    start = manifest(folder)
    check(start["source"] == source.name and (folder.parent/start["source"]).resolve() == source.resolve()
          and start["base"] == checkpoint, "Different gate source or restore tick")
    # Revalidates the source, native APPLIED/ITEM receipts, first shared frame,
    # natural exit, sealed campaign ledger and exact Learn_31 entry transfer.
    proof = onward.audit(folder)
    boundary = proof["exit_tick"]
    check(proof["complete"] and proof["restored"] == checkpoint and proof["marker_seat"] == 2
          and boundary and proof["revision"] == 6, "Incomplete earned restart or exit")
    trace, _ = sorted(folder.glob("*.trace"))
    for suffix in (".credit.log", ".pickup.log"):
        path = trace.with_suffix(suffix)
        check(not path.exists() or not path.stat().st_size, "Repeated pickup after restore")
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream, (folder/"frames.jsonl").open() as peers:
        frames = hub.host_frames(stream, checkpoint+1, boundary)
        for row in map(json.loads, peers):
            t = row["tick"]
            if t <= boundary:
                sample(row, next(frames), True, teardown=t == boundary)
            else:
                check(row["cells"][0] & KEY, f"Lost key 7 after departure at {t}")
    ledger = (folder/"collectibles.exit").read_bytes()
    check(cp.ledger_items(ledger, "Learn_30", boundary), "Invalid departure ledger")
    award(ledger, b"OSL2")
    ownership((folder/"checkpoint-state.exit").read_bytes(), True)
    return dict(restored=checkpoint, exit_tick=boundary, arrival=proof["arrival"], ledger="OSL2")


def verify(folder, continuation=None):
    start = manifest(folder)
    check(start["mode"] == "earned" and start["base"] == 0 and start["seat"] == 2
          and start["gate_revision"] == gate.GATE_REVISION, "Expected fresh earned P2 gate route")
    proof = gate.audit(folder)
    check(proof["complete"] and proof["seat"] == proof["recipient"] == 2
          and proof["checkpoint"]["trigger"] == dict(actor=48, seat=2, after_restore=False),
          "Incomplete earned P2 gate or marker 48")
    trace, = folder.glob("*.trace")
    local, timer = contact(list(rows(trace.with_suffix(".credit.log"))),
                           list(rows(trace.with_suffix(".pickup.log"))))
    tick = transition(folder, trace, proof, local)
    game, entry, _, record = hub.saved(folder)
    checkpoint = proof["checkpoint"]["checkpoint"]
    check(game.level.lower() == onward.SOURCE and game.revision == 5
          and recovery_report(folder/"campaign.json", game)["selected"] == "primary"
          and record and record[0] == checkpoint > tick, "Missing primary marker 48 checkpoint")
    # gate.checkpoint already matched both native files to this sealed generation.
    state = record[2]
    ownership(entry, False)
    ownership(state, True)
    magic = b"OSC8" if state[:4] == b"OSC8" else b"OSC7"
    award(state, magic)
    receipts = list(rows(folder/"checkpoint-state.log"))
    check(len(receipts) >= 3 and receipts[-3] == f"CAPTURE Learn_30 {checkpoint} 1 1 0 1".split()
          and len(receipts[-2]) == 9
          and receipts[-2][:4] == f"SAVED Learn_30 {checkpoint} {magic.decode()}".split()
          and receipts[-2][-1] == state[-4:][::-1].hex()
          and receipts[-1] == f"SAVED_ITEM Learn_30 {checkpoint} 34".split(),
          "Missing native save of weighted #34")
    result = dict(actor=34, key=7, seat=2, native_tick=local, tick=tick, idle_timer=timer,
                  weight=1, checkpoint=checkpoint, state=magic.decode(), continuation=None)
    if continuation is not None:
        result["continuation"] = verify_continuation(continuation, folder, checkpoint)
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("gate", type=Path)
    cli.add_argument("--continuation", type=Path)
    args = cli.parse_args()
    try:
        with contextlib.redirect_stdout(sys.stderr):  # Earlier route audits print native milestones.
            result = verify(args.gate, args.continuation)
        print(json.dumps(result, indent=2))
    except (OSError, ValueError, RuntimeError, KeyError, TypeError, IndexError, StopIteration) as error:
        cli.error(str(error))
