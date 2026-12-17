"""Verify the installed PC rolling-barrel paths: python -B -m world.rolling_profiles [Levels]."""
import argparse
import json
from pathlib import Path
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require


# F66, M0, M1 and SHA-256 of the encrypted file. The actor table and
# normalized M1 signature are read directly from the installed adapter.
LEVELS = {
    "Chase_22": (0x10806f, 0x100b7f, 0x100beb, "3772ee8e213c9805c138285f08c618132b5e5fe948be7e00a43bd9bdea28c622"),
    "Whale_00": (0xf0e17, 0xd90d3, 0xd913f, "5314cef60264fffaa864a7d94937318fb35bccffd0a2ed4e9db8cbc1a38c3ee3"),
    "Nave_15": (0xd0057, 0xbcb7f, 0xbcbeb, "361f3153bd11d6ac26184a72bf028e8f147abcb5df759c60417d9c5dca4cfa57"),
    "Seat_11": (0xa1c93, 0x9c6ab, 0x9c717, "cc5ae52f6e7a2aab5f819491b901e3f8873cd49a6e7928f2240c2057a79f073f"),
    "Earth_10": (0xfe8e3, 0xe560b, 0xe5677, "858c5cea2ee1a42232571fc12853aeedb4ddffd2f03deebb5862db518124e114"),
}


def hero(data):
    word, ptr = cage_readers(data)
    obj = ptr(ptr(0x2e4 + 12) + 4)
    require(data.startswith(b"Rayman\0", 0x2e4 + 80) and ptr(obj + 4) == 0x2e4, "Fix hero")
    mind = ptr(ptr(obj+12))
    model = ptr(mind)
    schema = ptr(model + 8)
    require(ptr(ptr(mind+12)) == model+8 and word(schema + 8) == 523 and
            data[schema + 12] == 115, "Fix hero schema")
    entries = []
    for offset, count in ((0, 46), (4, 16)):
        table = ptr(model+offset)
        ai = ptr(mind+4+offset)
        actions = ptr(ai+16)
        require(ptr(ai) == model+offset and word(table+4) == count and
                data[table+12] == data[actions+4] == 3, "Fix hero script or actions")
        entries.append(ptr(actions))
    require(entries[0] != entries[1], "Shared hero action entries")
    for i, offset, kind in ((8, 28, 5), (11, 32, 11), (15, 48, 7), (78, 502, 0)):
        require(struct.unpack_from("<3I", data, ptr(schema + 4) + 16*i) == (offset, kind, 0), f"Fix d{i}")
    return word(ptr(0x2e4 + 12) + 4) + 8, word(ptr(model)) + 12*9, word(ptr(model + 4)) + 12*13


def inspect(data, level, profile, expected, fix):
    word, ptr = cage_readers(data)
    f66, m0, m1, _ = LEVELS[level]
    gen_family, gen_model, uid, family, model, sources = profile
    ray, intel, reflex = fix

    def rule(table, num, count=1):
        c = table + 12*(num-1)
        require(not word(c+4) and data[c+8] == count, f"{level} I{num} rules")
        return ptr(ptr(c))

    def actor(obj, identity, count, size, fields):
        st = ptr(obj+4)
        mind = ptr(ptr(obj+12))
        brain, ai, mem = ptr(mind), ptr(mind+4), ptr(mind+12)
        table, schema = ptr(brain), ptr(brain+8)
        require(struct.unpack_from("<3I", data, st) == identity and ptr(ai) == brain and
                word(table+4) == count and ptr(mem) == brain+8 and word(schema+8) == size and
                data[schema+12] == fields and not word(brain+4), f"{level} actor {identity}")
        return st, brain, ptr(table), ptr(schema+4)

    def nodes(root, signature):
        for i, (depth, kind, arg) in enumerate(signature):
            at = root + 8*i
            require(struct.unpack_from("<IHBB", data, at) == (arg, 0, depth, kind),
                    f"{level} unexpected node {i} at {at:#x}")

    st, brain, table, _ = actor(ptr(f66+8), (family, model, uid-1), 4, 68, 13)
    require(not word(st+12) and data[st+40] == 1 and data[st+41] & 16 and
            data.startswith(b"ALW_Tonneau_DonkeyKong_I1\0", st+80) and
            data[ptr(brain)+12] == 3, f"{level} Always platform")
    macros = ptr(brain+12)
    base = ptr(macros)
    require(data[macros+4] == 2 and ptr(ptr(base)) == ptr(ptr(base+4)) == m0 and
            ptr(ptr(base+8)) == ptr(ptr(base+12)) == m1, f"{level} macro cursors")
    for i in range(1, 5):
        call = rule(table, i, 2 if i == 4 else 1) + (8*23 if i == 1 else 0)
        require(ptr(call) == base+8, f"{level} I{i} M1")
        nodes(call, [(1, 39, word(macros)+8)])
        if i != 1:
            nodes(call+8, [(1, 39, word(macros))])
    nodes(m0, [(1, 0, 0), (2, 2, 12), (3, 23, ray), (3, 11, 78), (1, 0, 8),
               (2, 4, 333), (3, 12, 0), (1, 0, 9), (2, 4, 333), (3, 12, 1), (0, 8, 0)])
    signature = list(expected)
    for i, operand in {16: ray, 21: ray, 29: ray, 33: ray, 36: ray, 60: ray, 34: intel, 37: reflex}.items():
        signature[i] = (*signature[i][:2], operand)
    nodes(m1, signature)

    observed = []
    # Confirm fixed wrappers, not accidental three-word matches in raw data.
    for match in re.finditer(re.escape(struct.pack("<II", gen_family, gen_model)), data):
        st = match.start()
        try:
            obj = ptr(ptr(st+12)+4)
            if ptr(obj+4) != st:
                continue
        except (ValueError, struct.error):
            continue
        personal = word(st+8)
        _, _, table, fields = actor(obj, (gen_family, gen_model, personal), 3, 28, 7)
        require(not data[st+41] & 16 and rule(table, 3) == f66-16 and
                struct.unpack_from("<3I", data, fields+16*5) == (20, 9, 0), f"{level} generator d5")
        nodes(f66-16, [(1, 2, 11), (2, 11, 5), (2, 3, 66), (3, 23, word(f66+8)), (3, 9, 0)])
        for i in (36, 43, 50, 57):
            require(ptr(f66-16+i*8) == brain, f"{level} generated model cast {i}")
        observed.append(personal+1)
    require(sorted(observed) == sources, f"{level} generators {observed}")
    print(f"PASS {level} {sources} I3r1 F66 {f66:#x} -> #{uid} I1-I4 M1 {m1:#x}, M0 {m0:#x}")


def verify(levels=None):
    if levels is None:
        cfg = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
        levels = Path(cfg["gog"]).parent / "Data/World/Levels"
    fix = hero(read_level(levels, "Fix.sna"))
    header = Path(__file__).with_name("oso_rolling.h").read_text()
    rows = header.split("oso_rolling_profiles[]={", 1)[1].split("};", 1)[0].strip().splitlines()
    raw = header.split("oso_rolling_nodes[]={", 1)[1].split("};", 1)[0]
    expected = [tuple(int(x, 0) for x in row.split(",")) for row in re.findall(r"\{([^{}]+)\}", raw)]
    require(len(expected) == 109 and len(rows) == len(LEVELS), "Incomplete PC signatures")
    for level, row in zip(LEVELS, rows):
        match = re.fullmatch(r'\{"(\w+)",([\d,]+),\{([\d,]+)\}\},', row.strip())
        require(match and match[1] == level, f"Missing {level}")
        profile = [int(x) for x in match[2].split(",")] + [[int(x) for x in match[3].split(",")]]
        name = f"{level}/{level}.sna"
        inspect(read_level(levels, name, {name: LEVELS[level][-1]}), level, profile, expected, fix)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("levels", type=Path, nargs="?")
    verify(parser.parse_args().levels)
