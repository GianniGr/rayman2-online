"""Read-only PC rescue audit. Run python -B -m world.rescue_profiles.

--campaign prints a replacement native-identity table for net/checkpoints.py.
--integrated also requires both splices and exercises the supervisor in memory.
"""
import argparse
from collections import Counter
import hashlib
from pathlib import Path
import re
import struct

from net import checkpoints as cp
from qa.first_cage import cage_readers, verify_cage_rules
from qa.grapple_script import require
from qa.mask_profiles import levels, nodes
from world.cage_lum_profiles import declared as generators
from world.lum_inventory import Actor, CAGE, MANIFEST, Script, actors, cage_child, images, stage_range


ROW = re.compile(r'\{"(\w+)",(\d+),(\d+),(\d+),(\d+),([23])\},')
# Scan independently of the model roster for ++Actor.d46, including Fix.
INCREMENT = re.compile(rb"\x09\0\0\0...\x02\x0c\0\0\0...\x02.......\x17\x2e\0\0\0...\x0b", re.S)
SET_LITERAL = re.compile(rb"\x5f\x01\0\0...\x04\x0c\0\0\0...\x02.......\x17"
                         rb"\x2a\0\0\0...\x0b.......\x0c", re.S)


def parse_rows(text):
    for line in text.strip().splitlines():
        match = ROW.fullmatch(line.strip())
        require(match, f"Malformed rescue profile: {line}")
        level, *numbers = match.groups()
        yield level, *map(int, numbers)


def tables():
    ledger = Path(__file__).with_name("oso_credit_ledger.h").read_text(encoding="utf-8")
    block = ledger.split("oso_cage_profiles[]={", 1)[1].split("};", 1)[0].strip()
    extra = Path(__file__).with_name("oso_rescue_profiles.h").read_text(encoding="utf-8")
    macro = "OSO_EXTRA_RESCUE_ROWS"
    wired = block.endswith(macro)
    if wired:
        require('#include "oso_rescue_profiles.h"' in ledger, "Missing rescue header")
        block = block[:-len(macro)]
    rows = extra.split("#define " + macro + " \\\n", 1)[1].split("\n\n", 1)[0]
    original = list(parse_rows(block))
    added = list(parse_rows(rows.replace(" \\\n", "\n")))
    require(len(original) == 26 and len(added) == 54 and rows.count("\\\n") == 53,
            "Incomplete fixed rescue tables")
    return original, added, wired


def campaign(rows):
    result = {}
    for level, uid, family, model, key, reset in sorted(rows):
        result.setdefault(level.casefold(), {})[uid, family, model] = key
    return result


def check_world(data):
    world = Script(data, Actor(0x13ae4, 3, 2, 2, "global"))
    require(struct.unpack_from("<3I", data, 0x13ae4) == (2, 2, 2) and
            [world.fields[i] for i in (5, 6, 20, 42, 45, 46, 49, 50, 67)] ==
            [(28, 5, 0), (32, 5, 128), (761, 0, 128), (144, 21, 128), (754, 2, 128),
             (753, 2, 128), (751, 0, 128), (750, 0, 128), (376, 5, 128)] and
            struct.unpack_from("<II", data, world.buf+144) == (5, 45), "Wrong World schema")


def check_replay(s, world):
    """Owned-on-entry I1 reuses I3's generation loop one branch deeper."""
    init, broken = s.rule(1), s.rule(3)
    nodes(s.data, init+14*8, (0, 0), (3, 248), (2, 12), (23, world), (11, 42), (11, 0), (0, 8))
    nodes(s.data, init+169*8, (0, 0), (1, 4), (11, 1), (12, 1), (0, 8), (4, 139), (0, 11))
    for i in (14, 90):
        nodes(s.data, broken+i*8, (0, 1), (3, 248), (2, 12), (23, world),
              (11, 42), (11, 8), (0, 8), (2, 11), (11, 7), (3, 66))
    loop = bytearray(s.data[broken:broken+148*8])
    for i in range(6, len(loop), 8):
        loop[i] += 1  # depth only; require identical operands, skips and opcodes
    require(s.data[init+21*8:init+169*8] == loop, "I1/I3 generator mismatch")


def verify(base, *, integrated=False):
    original, added, wired = tables()
    rows, drops, manifest = [], [], []
    stages, hub, literals = {}, {}, []
    for level, data, digest in images(base):
        manifest.append(f"{level}:{digest}\n")
        w, p = cage_readers(data)
        increments = {m.start() for m in INCREMENT.finditer(data)}
        for m in SET_LITERAL.finditer(data):
            key = w(m.start()+32)
            if 840 <= key <= 919:
                literals.append((level, key))
        if level == "Fix":
            check_world(data)
            require(not increments, "Unexpected Fix increment")
            continue
        roster, labels = actors(data)
        families = set()
        for a in roster:
            end = a.std + 76 + 4*w(a.std+76)
            if w(end+12) == 0x6068e0 and data.startswith(b"Cage\0", end+28):
                require(p(end+16) == end+28, f"{level} broken family label")
                families.add(a.family)
            if level == "Mapmonde" and labels[a.model] == "YAM_Pastille":
                marker = Script(data, a)
                require(marker.fields[5:7] == [(20, 5, 0), (24, 5, 0)], "Wrong hub range types")
                lo, hi, first, last = struct.unpack_from("<4I", data, marker.buf+12)
                if first:
                    for key in range(first, last+1):
                        require(key not in hub, "Overlapping hub ranges")
                        hub[key] = (lo, hi)
        grants = set()
        for a in roster:
            if labels[a.model] != CAGE:
                continue
            reset = w(a.std+20)
            require(a.family in families and w(a.std+12) and not data[a.std+41] & 16 and
                    1 <= a.uid <= 65536 and reset in (2, 3), f"Wrong fixed actor {level} #{a.uid}")
            s = Script(data, a)  # checks object links, initial and current buffers
            s.layout(CAGE)
            key, count, first = w(s.buf), w(s.buf+12), w(s.buf+16)
            world = 0x1b5ad0 if level == "Plum_10" else 0x1b5ad8
            verify_cage_rules(data, w, p, s.table, world_ref=world)
            grants.add(s.rule(7)+6*8)
            rows.append((level, a.uid, a.family, a.model, key, reset))
            if count:
                child = cage_child(s, roster, labels)
                check_replay(s, world)
                drops.append((level, a.uid, a.family, a.model, reset, key, child, first, count))
        require(increments == grants, f"Unaccounted ordinal writer on {level}")
        if grants:
            stages[level] = stage_range(data)

    require(len(manifest) == 71 and hashlib.sha256("".join(manifest).encode()).hexdigest() == MANIFEST,
            "Unrecognized Fix/70-map manifest")
    require(sorted(literals) == [("Fix", k) for k in (851, 899, 900, 912, 916, 919)],
            "Unexpected literal rescue-key writer")
    require(len(hub) == 80 and set(hub) == set(range(840, 920)) and len(stages) == 37 and
            all(hub[r[4]] == stages[r[0]] for r in rows), "Wrong hub rescue ownership")
    require(len({r[:2] for r in rows}) == len({r[4] for r in rows}) == len(rows) == 80 and
            sorted(rows) == sorted(original + added), "Fixed profiles differ from installed actors")
    require(sorted(drops) == sorted(generators()) and len(drops) == 63, "P53 parent mismatch")
    keys = {r[5] for r in drops}
    require(Counter((r[4] in keys, r[5]) for r in added) ==
            {(True, 2): 29, (True, 3): 15, (False, 2): 5, (False, 3): 5},
            "Unexpected additional reset/drop policies")
    require(cp.CAGE_PROFILES in (campaign(original), campaign(rows)),
            "Campaign rescue profiles differ from both reviewed sets")
    if integrated:
        require(wired and cp.CAGE_PROFILES == campaign(rows), "Install both rescue tables first")
        check_receipts(rows)
    return rows


def check_receipts(rows):
    """Exercise the real validators with synthetic, checksum-sealed bytes only."""
    from net.test_generated_lums import fixture
    for level, uid, family, model, key, reset in rows:
        item = uid, family, model
        row = f"CP1 {level} 90 1 2 3 4 5 6\n".encode()
        # A full checkpoint can include a retirement with no contact counter.
        def snapshot(keys, actor=item):
            return fixture(b"OSC5", [(actor, 0)] if actor else (), keys, level=level, lums=0)

        owned = snapshot([key])
        wrong = snapshot([key+32])  # same mask, another word
        early = snapshot([key], None)
        empty_entry = fixture(b"OSP2", level=level)
        require(cp.validate(row, owned, level, 90) and cp.validate(row, early, level, 90) and
                cp.local_awards(level, early) == {key} and not cp.cage_receipts(level, early) and
                not cp.validate(row, wrong, level, 90) and
                not cp.validate(row, snapshot([key], (uid, family, model+1)), level, 90) and
                not cp.retains_progress(level, snapshot([], None), empty_entry, early),
                f"Bad retirement/ownership guard for {level} #{uid}")
        raw = cp.HEADER.pack(b"OSL1", level.encode(), 90, 0, 1, -1, 1) + cp.ENTRY.pack(*item)
        ledger = raw + struct.pack("<I", cp.checksum(raw))
        require(cp.ledger_items(ledger, level) == {item} and cp.cage_receipts(level, ledger) == {key},
                f"Bad ledger identity for {level} #{uid}")
        cp.require_cage_flags(level, ledger, fixture(b"OSP2", keys=[key], level=level))
        try:
            cp.require_cage_flags(level, ledger, fixture(b"OSP2", keys=[key+32], level=level))
        except ValueError:
            continue
        raise ValueError(f"Accepted unowned revisit for {level} #{uid}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--levels", type=Path)
    cli.add_argument("--campaign", action="store_true")
    cli.add_argument("--integrated", action="store_true")
    args = cli.parse_args()
    profiles = verify(args.levels or levels(), integrated=args.integrated)
    if args.campaign:
        print("CAGE_PROFILES = {")
        for name, entries in campaign(profiles).items():
            print(f'    "{name}": {entries},')
        print("}")
    else:
        print("70 maps + Fix: 80 fixed rescues on 37 maps; 63 generators, 17 without yellow drops.")
        print("26 original + 54 additional (44 generators, 10 without drops).")
        if args.integrated:
            print("Verified campaign profiles and 80 in-memory checkpoint/revisit fixtures.")
