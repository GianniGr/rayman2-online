"""Read-only health evidence. No game, save manager or production OSP decoder.

python -B -m qa.health_handoff --archives
python -B -m qa.health_handoff --audit RUN --epoch LISTENER_EPOCH [--restart COLD]

RUN must cover a committed exit and the next two ticks on one listener.
COLD is a separate, entry-only restart of that committed visit. Never use a
recycled owner number to compare personal health across listeners.
"""
import argparse
from dataclasses import asdict, dataclass, replace
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
from typing import Optional

from net.protocol import frame_key


EVIDENCE = Path(__file__).resolve().parents[1]/"buildlogs/evidence"
SCRIPT = struct.Struct("<IIIHHIHBB4s")
FIELDS = {6: 5, 20: 0, 45: 2, 46: 2, 49: 0, 50: 0, 67: 5}
SHARED = ("LIFE", "SCENE", "EGATE", "KEYS", "STATE", "EXTRA", "CREDIT", "FLAGS", "CELLS", "WORLD")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def checksum(raw):
    value = 2166136261
    for byte in raw:
        value = (value ^ byte) * 16777619 & 0xffffffff
    return value


@dataclass(frozen=True)
class Health:
    presence: int
    continuation: int
    epoch: int
    fixed: tuple
    rows: tuple


def health(block):
    """OHP1: read explicit byte offsets independently of the host codec."""
    require(len(block) == 56 and block[:4] == b"OHP1" and not any(block[6:8]+block[52:]),
            "Bad OHP1 layout or padding")
    present, continuing = block[4:6]
    epoch = int.from_bytes(block[8:16], "little")
    require(epoch and present <= 15 and not continuing & ~present, "Invalid epoch or masks")
    fixed = tuple(block[16:20])
    rows = tuple(struct.iter_unpack("<I4B", block[20:52]))
    owners = set()
    for i, row in enumerate(rows):
        if not present & (1 << i):
            require(not any(row), f"Nonempty absent P{i+1}")
            continue
        require(row[0] and row[0] not in owners, f"Bad owner P{i+1}")
        owners.add(row[0])
        require(i or row[1:] == fixed, "P1 differs from fixed adult")
    for h, c, limit, baseline in (fixed, *(r[1:] for r in rows if r[0])):
        require(0 < h <= c <= limit == 110 and baseline <= c, "Invalid H/C/L/B")
    return Health(present, continuing, epoch, fixed, rows)


def decode(raw, level, tick, *, legacy=False):
    """Strict reviewed entry profile. OSP2 is accepted only as a control."""
    magic, size = (b"OSP2", 1524) if legacy else (b"OSP3", 1580)
    require(len(raw) == size and raw[:4] == magic and
            raw[4:36].lower() == level.lower().encode("ascii").ljust(32, b"\0") and
            0 < tick == int.from_bytes(raw[36:40], "little") and not any(raw[40:60]) and
            int.from_bytes(raw[60:64], "little") == 52 and checksum(raw[:-4]) == int.from_bytes(raw[-4:], "little"),
            f"Bad {magic.decode()} envelope, destination, tick or checksum")
    expected = {(42, cell): 21 for cell in range(1, 46)}
    expected.update({(index, 0): kind for index, kind in FIELDS.items()})
    values = {}
    for uid, family, model, field, width, kind, flags, memory, cell, data in SCRIPT.iter_unpack(raw[64:1520]):
        require((uid, family, model, flags, memory) == (3, 0, 0, 0x5084, 1) and
                expected.pop((field, cell), None) == kind and width == (4 if kind in (5, 21) else 1)
                and not any(data[width:]) and (kind or data[0] <= 1), "Bad World registration")
        values[field, cell] = int.from_bytes(data, "little")
    # Element numbers in the file are one-based; W42 word 30 is element 31.
    return (values[42, 31], values[46, 0]), None if legacy else health(raw[1520:-4])


def sealed(path, payload):
    return sha256(path.name.encode()+b"\0"+payload).digest()+payload


def unique(pairs):
    data = dict(pairs)
    require(len(pairs) == len(data), "Duplicate JSON field")
    return data


def committed(folder, *, snapshot="campaign.json"):
    """Bind the primary and reserve to the exact raw campaign revision."""
    raw = (folder/snapshot).read_bytes()
    meta = json.loads(raw, object_pairs_hook=unique)
    digest = meta.pop("sha256")
    identity = meta["campaign_id"], meta["revision"]
    visited, route = meta["visited"], meta["entry"]
    require(digest == sha256(json.dumps(meta, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
            and meta["version"] == 1 and re.fullmatch("[0-9a-f]{32}", identity[0])
            and type(identity[1]) is int and identity[1] >= 2
            and len(set(visited)) == len(visited) <= identity[1]
            and meta["level"] != meta["previous"] and {meta["level"], meta["previous"]} <= set(visited)
            and len(route) in (3, 5) and all(type(v) is int and 0 <= v <= (255 if i < 3 else 65535)
                                             for i, v in enumerate(route)),
            "Invalid campaign snapshot")
    if snapshot == "campaign.json":
        require((folder/"campaign.json.recovery").read_bytes() == sealed(folder/snapshot, raw)
                and not (folder/"campaign.json.recovery.pending").exists(), "Unconfirmed campaign")
    tag = sha256(repr(identity).encode()+raw).hexdigest()[:20]
    slot = folder/f"campaign.json.{tag}.osc"
    entry = slot.with_suffix(".osc.entry").read_bytes()
    reserve = slot.with_suffix(".osc.entry.reserve")
    require(sha256(entry).hexdigest() == meta["entry_sha256"] and
            reserve.read_bytes() == sealed(reserve, entry), "Mismatched entry SHA or sealed reserve")
    return meta, slot, entry


def departure(folder, meta, entry):
    key, source, target, group = (folder/"exit-proof.txt").read_text().lower().split()
    require([source, target] == [meta[k].lower() for k in ("previous", "level")] and
            group == "0" and (folder/"transition.txt").read_text().lower().split() == [key, target] and
            list(map(int, (folder/"transition-entry.txt").read_text().split())) == [int(key), *meta["entry"]]
            and (folder/"checkpoint-state.exit").read_bytes() == entry and not (folder/"wipe.txt").exists(),
            "Exit differs from committed visit")
    return int(key)


@dataclass(frozen=True)
class Frame:
    tick: int
    level: str
    owners: tuple
    hc: tuple
    world: Optional[tuple]
    peers: str


def peer_check(row, receipt, parts, tick, owners, hc):
    """Archived peer formats differ in coverage. WORLD alone has no caps."""
    count = sum(bool(o) for o in owners)
    if receipt is not None:
        fields = [[s.decode() for s in parts[k]] if k in parts else None for k in SHARED]
        fields[0] = fields[0][:1]
        digest = sha256(json.dumps(fields, separators=(",", ":")).encode()).hexdigest()
        seats = [i+1 for i, o in enumerate(owners) if o]
        require(receipt[:2] == row[:2] and receipt[4] == [o for o in owners if o] and
                [(s, token) for s, _, token in receipt[-1]] == [(s, digest) for s in seats],
                f"Shared peer mismatch at {tick}")
        return "shared (no MAXHP)"
    if isinstance(row, dict):
        if "hp" in row:
            require(row["hp"] == [pair[0] for pair in hc if pair], f"Peer HP mismatch at {tick}")
        if "world_sha256" in row:
            line = b" ".join([b"WORLD", str(tick).encode(), *parts["WORLD"]])
            require(row["world_sha256"] == [sha256(line).hexdigest()]*count, f"Peer WORLD mismatch at {tick}")
            return "WORLD only"
    return "host only"


def frame(parts, tick, row, receipt=None):
    at, level = (row["tick"], row["level"]) if isinstance(row, dict) else row[:2]
    level = level.lower()
    require(at == tick and {"OWNERS", "WORLD", "MAXHP", "LIFE"} <= parts.keys()
            and not int(parts["LIFE"][0]), f"Incomplete or dead frame at {tick}")
    owners = tuple(map(int, parts["OWNERS"]))
    active = sum(1 << i for i, o in enumerate(owners) if o)
    extra = parts.get("EXTRA", [b"0"])
    require(active and len(set(owners)-{0}) == sum(bool(o) for o in owners) and
            int(extra[0]) == active & 12 and ("ACTIVE" not in parts or int(parts["ACTIVE"][0]) == active),
            f"Ambiguous roster at {tick}")
    hp = parts["WORLD"][:2]+extra[4::5]
    caps = parts["MAXHP"]+extra[5::5]
    hc = tuple((int(hp[i]), int(caps[i])) if owner else None for i, owner in enumerate(owners))
    for pair in hc:
        if pair:
            require(pair == (0, 0) if level == "mapmonde" else 0 < pair[0] <= pair[1] <= 110,
                    f"Unexpected live H/C at {tick}")
    require(("CELLS" in parts) == ("FLAGS" in parts), f"Partial inventory at {tick}")
    world = (int(parts["CELLS"][30]), int(parts["FLAGS"][3])) if "CELLS" in parts else None
    return Frame(tick, level, owners, hc, world, peer_check(row, receipt, parts, tick, owners, hc))


def socket_frames(folder, host, entry):
    """Full peer-N.log captures include LEVEL and both HP channels, unlike hashes."""
    peers = {int(p.stem[5:]): p for p in folder.glob("peer-*.log")}
    first, last = min(host), max(host)
    levels = {}
    for seat, path in peers.items():
        seen = {}
        level = None
        arrived = False
        with path.open("rb") as stream:
            require(stream.readline().split() == [b"ID", str(seat).encode()], f"Wrong peer P{seat}")
            for line in stream:
                kind = line.split(maxsplit=1)[0].decode()
                if kind not in ("LEVEL", "WORLD", "MAXHP", "EXTRA", "LIFE", "ACTIVE"):
                    continue
                _, seq, *fields = line.split()
                t = int(seq)
                if t > last:
                    break
                if kind == "LEVEL":
                    level = fields[0].decode().lower()
                    if t == last-1:
                        require(not arrived and t not in seen and list(map(int, fields[1:])) == entry,
                                f"Wrong P{seat} LEVEL at {t}")
                        arrived = True
                    continue
                if t < first:
                    continue
                require(level and frame_key(line) == (kind.encode(), t) and kind not in seen.setdefault(t, set())
                        and levels.setdefault(t, level) == level, f"Bad P{seat} snapshot at {t}")
                seen[t].add(kind)
                expected = host[t].get(kind)
                if kind == "ACTIVE":
                    mask = sum(1 << i for i, o in enumerate(host[t]["OWNERS"]) if int(o))
                    expected = [str(mask).encode()]
                if kind == "LIFE":
                    fields, expected = fields[:1], expected[:1]
                require(fields == expected, f"P{seat} {kind} disagrees at {t}")
        for t, parts in host.items():
            required = {"ACTIVE", "WORLD", "LIFE", "MAXHP"} | ({"EXTRA"} if "EXTRA" in parts else set())
            require(arrived and seen.get(t) == required, f"Incomplete P{seat} health at {t}")
    result = []
    for t, parts in host.items():
        require(peers.keys() == {i+1 for i, o in enumerate(parts["OWNERS"]) if int(o)}, "Missing peer socket")
        result.append(replace(frame(parts, t, [t, levels[t]]), peers="all H/C"))
    return result


def window(folder, start, end, *, first=False, entry=None):
    """One ordered listener trace, with WORLD terminating each tick."""
    log, = folder.glob("*.world.log")
    host = {}
    with log.open("rb") as stream:
        parts = {}
        base = expected = start if first else None
        for line in stream:
            kind, seq, *_ = line.split(maxsplit=2)
            tick = int(seq)
            if expected is None:
                base = expected = tick
            require(tick == expected, f"Discontinuous wire at {tick}, expected {expected}")
            if tick >= start:
                name = kind.decode()
                require(frame_key(line) == (kind, tick) and name not in parts, f"Bad {name} at {tick}")
                parts[name] = line.split()[2:]
            if kind != b"WORLD":
                continue
            expected += 1
            if tick >= start:
                host[tick] = parts
                parts = {}
            if tick == end:
                break
    require(list(host) == list(range(start, end+1)), "Missing wire window")
    if any(folder.glob("peer-*.log")):
        return socket_frames(folder, host, entry)
    receipts = {}
    if (folder/"receipts.jsonl").exists():
        with (folder/"receipts.jsonl").open("rb") as stream:
            for line in stream:
                receipt = json.loads(line)
                if receipt[0] >= start:
                    require(receipt[0] not in receipts, "Duplicate peer receipt")
                    receipts[receipt[0]] = receipt
                if receipt[0] >= end:
                    break
        require(list(receipts) == list(range(start, end+1)), "Missing peer receipt")
    with (folder/"frames.jsonl").open("rb") as stream:
        for _ in range(start-base):
            next(stream, None)
        return [frame(parts, t, json.loads(next(stream, b"")), receipts.get(t)) for t, parts in host.items()]


def boundary(folder, meta, tick, world):
    frames = window(folder, tick-1, tick+2, entry=meta["entry"])
    require([f.level for f in frames] == [meta["previous"].lower()]*2+[meta["level"].lower()]*2,
            "Wrong map boundary")
    require(frames[1].world in (None, world) and frames[2].world == frames[3].world == world,
            "Transferred W42[30]/W46 mismatch")
    return frames


def compare(frame, block, epoch, *, capture=False):
    """Compare visible adults only. A campaign P1 does not require owner reclaim."""
    require(frame.level != "bonux", "Parked bonus actors require native receipts")
    if frame.level == "mapmonde":
        return []
    matched = []
    for i, (owner, pair, row) in enumerate(zip(frame.owners, frame.hc, block.rows)):
        if not owner:
            continue
        if capture:
            require(row[0] == owner, f"Missing or misbound departure P{i+1}")
        if i and not (epoch == block.epoch and owner == row[0] and
                      (capture or block.continuation & (1 << i))):
            continue
        expected = row[1:3] if i else block.fixed[:2]
        require(pair == expected, f"P{i+1} tick {frame.tick}: H/C {pair} != committed {expected}")
        matched.append(i+1)
    return matched


def survey(folder, meta, block, arrival, *, cold=False):
    """Check P78's optional OSO_SAVE_SURVEY samples, including invisible L/B.

    The source may have its own incoming entry. BIND can also happen later
    in the visit; only the zero-step commit is evidence of early application.
    """
    path = folder/"survey.log"
    if not path.exists():
        return None
    exits, entries = {}, {}
    section = None
    for line in path.read_text().splitlines():
        if line.startswith("SURVEY "):
            _, name, section = line.split()
            if name.lower() != meta["previous"].lower():
                section = "OTHER"
            continue
        if not line.startswith("OHP1 "):
            continue
        _, phase, level, *numbers = line.split()
        step, seat, owner, lease, h, c, limit, baseline = map(int, numbers)
        if phase == "EXIT" and level.lower() == meta["previous"].lower() and not cold:
            # OSC8 checkpoints and OSP3 map exits share the same actor
            # sampler. Only the native departure section proves a transfer.
            if section == "CAPTURE":
                continue
            require(section in (None, "DEPARTURE"), "Misplaced health exit")
            samples = exits
        elif phase in ("ENTRY", "HELD", "UNMATCHED") and level.lower() == arrival.level:
            samples = entries
            require(step == 0, "Late health commit")
        else:
            continue
        require(0 <= seat <= 4 and seat not in samples, "Duplicate or invalid health seat")
        samples[seat] = (phase, step, owner, lease, (h, c, limit, baseline))
    if not exits and not entries:
        return None
    rows = {i: row for i, row in enumerate(block.rows, 1) if row[0]}
    if not cold:
        require(exits.keys() == {0, *rows} and len({r[1] for r in exits.values()}) == 1
                and exits[0][2:] == (0, 0, block.fixed), "Wrong fixed EXIT or missing rows")
        for seat, row in rows.items():
            require(exits[seat][2] == row[0] and exits[seat][4] == row[1:], f"Wrong P{seat} EXIT")
    require(entries.keys() == {0, *(s for s in rows if s > 1)}
            and entries[0] == ("ENTRY", 0, 0, 0, block.fixed), "Wrong fixed ENTRY or missing rows")
    for seat in entries.keys()-{0}:
        phase, _, owner, lease, values = entries[seat]
        row = rows[seat]
        if arrival.owners[seat-1]:
            require(owner == arrival.owners[seat-1], f"Wrong P{seat} entry owner")
        if cold or owner != row[0] or not block.continuation & (1 << (seat-1)):
            require(phase == "UNMATCHED" and not any(values), f"Unmatched P{seat} received health")
        else:
            require(phase in ("ENTRY", "HELD") and values == row[1:] and
                    (phase == "HELD" or (lease and arrival.level != "mapmonde")), f"Wrong P{seat} ENTRY")
    return dict(exit=exits, entry=entries)


def staged_entry(folder, level, raw):
    actions = (folder/"checkpoint.log").read_text().splitlines()
    require((folder/"checkpoint-state.entry").read_bytes() == raw
            and actions.count(f"ENTRY {level} PLAYER") == 1
            and not any(s.startswith(("RESTORE ", "REJECT ")) and level in s.split() for s in actions),
            "Missing, rejected or superseded destination entry")
    state = folder/"checkpoint-state.log"
    if state.exists():
        require(not any(s.startswith(f"APPLIED {level} ") for s in state.read_text().splitlines()),
                "Full checkpoint applied on destination")
    trace = folder/"entry-update.log"
    if trace.exists():
        lines = trace.read_text().splitlines()
        start = lines.index(f"ENTRY {level}")
        require(lines[start+3:start+4] == ["APPLIED 1"], "Early application failed")


def cold_entry(restart, meta, slot, raw, world):
    other, cold_slot, staged = committed(restart)
    require(other == meta and cold_slot.name == slot.name and staged == raw and
            not (restart/"restore.txt").exists(), "Wrong cold visit or pending restore")
    staged_entry(restart, meta["level"], raw)
    cold = window(restart, 1, 2, first=True, entry=meta["entry"])
    require(all(f.level == meta["level"].lower() and f.world == world for f in cold), "Wrong cold map or World")
    return cold


def audit(folder, epoch, restart=None):
    meta, slot, raw = committed(folder)
    tick = departure(folder, meta, raw)
    world, block = decode(raw, meta["level"], tick)
    require(epoch == block.epoch, "Wrong departure listener")
    destination = folder/"final" if (folder/"final").is_dir() else folder
    staged_entry(destination, meta["level"], raw)
    frames = boundary(folder, meta, tick, world)
    _, leaving, arrival, refresh = frames
    captured = compare(leaving, block, epoch, capture=True)
    matched = [compare(f, block, epoch) for f in (arrival, refresh)]
    continuous = sorted(set(captured).intersection(*matched))
    samples = survey(folder, meta, block, arrival)
    require(continuous or ("mapmonde" in (leaving.level, arrival.level) and samples and (captured or all(matched))),
            "No comparable adult across handoff")
    report = dict(profile="OSP3 wire + commit", tick=tick, slot=slot.name, entry_sha256=meta["entry_sha256"],
                  health=asdict(block), nondefault=[s for s in continuous if leaving.hc[s-1] != (12, 30)],
                  frames=list(map(asdict, frames)), departure=captured, arrivals=matched,
                  continuous=continuous, survey=samples, restart=None)
    if restart is not None:
        require(not folder.samefile(restart), "Need a separate cold capture")
        cold = cold_entry(restart, meta, slot, raw, world)
        native = survey(restart, meta, block, cold[0], cold=True)
        compared = [compare(f, block, None) for f in cold]
        require(all(compared) or native, "Missing cold fixed adult")
        report["restart"] = dict(frames=list(map(asdict, cold)), survey=native, compared=[1] if all(compared) else [])
    return report


def legacy_restart(root, resumed):
    """Pinned OSC5 control only. Scalar ordinals are specific to this capture."""
    source = root/"learn30-gate-pq0bng2d"
    manifest = json.loads((resumed/"start.json").read_bytes())
    meta, slot, _ = committed(source)
    raw = slot.read_bytes()
    require(meta["level"] == "Learn_30" and manifest["source"] == source.name and
            manifest["base"] == 5084 and manifest["files"][slot.name] == sha256(raw).hexdigest()
            and raw == (resumed/slot.name).read_bytes() and raw[:32] == sha256(raw[32:]).digest(),
            "Wrong OSC generation")
    row, state = raw[32:].split(b"\n", 1)
    initial = resumed/"initial"
    require(row.split()[:3] == [b"CP2", b"Learn_30", b"5084"] and
            row == (initial/"restore.txt").read_bytes().strip() and
            (initial/"restore-result.txt").read_bytes().strip() == b"OK" and
            state == (initial/"checkpoint-state.bin").read_bytes() == (source/"checkpoint-state.bin").read_bytes()
            and state[:4] == b"OSC5" and checksum(state[:-4]) == int.from_bytes(state[-4:], "little") == 0xe8e4a7bb,
            "Wrong staged CP2/OSC5")
    offset = 56+12*int.from_bytes(state[52:56], "little")
    require(state[offset:offset+4] == b"\4\0\0\0" and
            list(struct.iter_unpack("<HBBQ", state[offset+4:offset+40])) ==
            [(0x1084, 1, 0, v) for v in (110, 30, 12)], "Wrong registered L/C/H")
    for run, action in ((source, "SAVED"), (resumed, "APPLIED")):
        require(f"{action} Learn_30 5084 OSC5 4 0 0 52 e8e4a7bb" in
                (run/"checkpoint-state.log").read_text().splitlines(), "Missing OSC receipt")
    require("RESTORE "+row.decode()+" WIPE" in (resumed/"checkpoint.log").read_text().splitlines(),
            "No matching CP2 placement")
    before, = window(source, 5084, 5084)
    after = window(resumed, 5085, 5086, first=True)
    require(before.hc == ((12, 30),)*4 and all(f.hc == ((30, 30),)*4 for f in after)
            and all(f.level == "learn_30" for f in [before, *after]), "Changed legacy restart control")
    print("NEGATIVE OSC5 Learn_30 5084: adult 12/30 -> saved L/C/H 110/30/12 -> 30/30; no guest binding")


def archives(root=EVIDENCE):
    for name, tick, count, h in (
            ("new-game-2p-7py22cbg", 7288, 2, 27), ("new-game-3p-8tqq1cev", 7303, 3, 27),
            ("new-game-yf3vg1kx", 7296, 4, 27), ("hub-resume-81l34pdk", 1749, 4, 0),
            ("learn30-exit-7mghm2_1", 7653, 4, 30)):
        folder = root/name
        proof = folder/"jail_20" if h == 27 else folder
        if name == "new-game-yf3vg1kx":
            # This older archive lacks the intermediate revision's JSON.
            meta = dict(previous="Jail_20", level="Learn_10", entry=[0, 0, 0])
            path = folder/"campaign.json.40a2e3f4ac9374ea90b2.osc.entry"
            raw = path.read_bytes()
            reserve = path.with_suffix(".entry.reserve")
            require(reserve.read_bytes() == sealed(reserve, raw), "Wrong legacy reserve")
        else:
            meta, _, raw = committed(folder, snapshot="campaign.before.json" if h == 27 else "campaign.json")
        require(departure(proof, meta, raw) == tick, "Wrong archived exit")
        world, _ = decode(raw, meta["level"], tick, legacy=True)
        frames = boundary(folder, meta, tick, world)
        owners = tuple(range(1, count+1))+(0,)*(4-count)
        before = ((27, 30),)+((12, 30),)*(count-1) if h == 27 else ((h, h),)*count
        for i, f in enumerate(frames):
            require(f.owners == owners and f.hc[:count] == (before if i < 2 else ((12, 30),)*count),
                    f"Changed legacy control {name} at {f.tick}")
        label = "CURSORS" if not h else "NEGATIVE"
        print(f"{label} OSP2 {name} {tick}: {before} -> {frames[2].hc[:count]} ({frames[2].peers})")
        if h == 30:
            legacy_restart(root, folder)

    # A perfect match on all four sockets can still be a default-to-default
    # reset. This pair includes an entry-only cold launch, unlike Learn_30.
    pair = root/"diagnostic-mask-Poloc_10-oej5mfk1"
    play = pair/"play"
    meta, slot, raw = committed(play)
    tick = departure(play, meta, raw)
    world, _ = decode(raw, "Raycap", tick, legacy=True)
    frames = boundary(play, meta, tick, world)+cold_entry(pair/"restart", meta, slot, raw, world)
    require(tick == 4054 and all(f.hc == ((12, 30),)*4 and f.peers == "all H/C" for f in frames),
            "Changed default-only control")
    print("INCONCLUSIVE OSP2 Poloc_10 -> Raycap 4054 + cold: 12/30 throughout, all four sockets")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--archives", action="store_true")
    mode.add_argument("--audit", type=Path)
    cli.add_argument("--epoch", type=int, help="independently recorded departure listener epoch")
    cli.add_argument("--restart", type=Path)
    args = cli.parse_args()
    if args.archives:
        if args.restart or args.epoch is not None:
            cli.error("--restart and --epoch require --audit")
        archives()
    else:
        if not args.epoch:
            cli.error("--audit requires --epoch")
        print(json.dumps(audit(args.audit, args.epoch, args.restart), indent=2))
