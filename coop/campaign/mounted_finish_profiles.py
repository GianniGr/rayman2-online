"""Verify PC mounted finish scripts in memory; --emit regenerates the C site table."""
import argparse
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from qa.mask_profiles import levels, mind, nodes
from qa.grapple_script import read_level, require
from qa.first_cage import cage_readers

HASH = {
    "Astro_00/Astro_00.sna": "f84a395dcfac981606e442fb8457b8c8b54a35e4c20502f1982d74b9859fd7fd",
    "Rodeo_60/Rodeo_60.sna": "745b46788b423eeb43fd064c897c528dfa37b891fd7ef4686be25fac2bdf64e9",
}
# StandardGame, UID, family, model, name, table, behaviors, variables, bytes
ACTORS = (
    (0x1601, 14, 11, 13, "MIC_ObusViolent", 0x6661f, 21, 46, 190),
    (0x458d, 19, 13, 16, "MIC_FinDeLaMap", 0x6f0a3, 3, 6, 15),
    (0x1d7d, 15, 11, 14, "OLP_Obus_1", 0x73b53, 21, 46, 190),
    (0xb501, 61, 21, 28, "ObusR60_Cine", 0x88e67, 2, 9, 36),
    (0xc119, 62, 22, 29, "THX_cine", 0x8a78b, 6, 50, 1549),
)
# One-based behavior/rule, decoded rule address, zero-based half-open spans.
# Include end markers. Omit unrelated presentation, effects and alternate selectors.
RULES = (
    (19, 3, 1, 0x6f603, [(0, 17), (36, 37)]),
    (19, 2, 1, 0x6f1b3, [(0, 7), (20, 21)]),
    (19, 2, 7, 0x6f4f3, [(0, 14)]),
    (62, 3, 1, 0x8b14f, [(0, 13), (23, 34), (45, 50), (60, 63), (138, 143)]),
    (62, 4, 2, 0x8b6cb, [(63, 65), (116, 119)]),
    (62, 4, 3, 0x8ba87, [(11, 15), (20, 24), (92, 102), (111, 128),
                         (342, 366), (478, 485), (593, 594)]),
    (62, 6, 2, 0x8d86f, [(8, 12), (17, 21), (240, 258), (572, 573)]),
    (61, 2, 1, 0x88f0f, [(0, 12), (84, 106)]),
)


def fixed():
    data = read_level(levels(), "Fix.sna")
    word, ptr = cage_readers(data)
    for i, (std, name, ref) in enumerate(((0x2e4, "Rayman", 0x1a22d8),
                                          (0x12e60, "StdCamer", 0x1b4e54),
                                          (0x13ae4, "global", 0x1b5ad8))):
        mind(data, ptr, (std, i + 1, i, i, name))
        require(word(ptr(std + 12) + 4) + 8 == ref, name)

    def text(index):
        start = ptr(0x7514c8 + 4 * index)
        return data[start:data.index(0, start)].lower()

    require(b"/e96:" in text(124) and b"/e1:" in text(124)
            and text(125).endswith(b"/e99:/e104:")
            and text(123) == b"/e109:/e104:" and text(574) == b"raycap", "THX plans")


def check(name, actors):
    data = read_level(levels(), name, HASH)
    w, p = cage_readers(data)
    tables, mem, wrappers, objects = {}, {}, {}, {}
    for std, uid, family, model, label, table, count, n, size in actors:
        brain = mind(data, p, (std, uid, family, model, label))
        script = p(p(brain))
        buf = p(brain + 12)
        desc = p(p(buf))
        require(p(script) == table and w(script + 4) == count and
                data[desc + 12] == n and w(desc + 8) == size, label)
        tables[uid], mem[uid] = table, (buf, p(desc + 4))
        wrappers[uid], objects[uid] = w(std + 12), w(p(std + 12) + 4)

    def field(uid, index, offset, kind, value=None, fmt="I"):
        buf, desc = mem[uid]
        require(struct.unpack_from("<3I", data, desc + 16 * index) == (offset, kind, 0),
                f"#{uid} d{index} layout")
        for at in (p(buf + 4) + offset, p(buf + 8) + offset):
            if kind == 8:
                require(struct.unpack_from("<4I", data, p(at)) == value, "waypoint")
            elif value is not None:
                require(struct.unpack_from("<" + fmt, data, at) ==
                        (value if isinstance(value, tuple) else (value,)), f"#{uid} d{index}")

    pilot = actors[0][1]
    field(pilot, 32, 183, 0)
    setter = 0x6a767 if pilot == 14 else 0x77c9b
    nodes(data, setter, (4, 83), (0, 11))
    nodes(data, setter + 11*8, (2, 11), (11, 32), (12, 1))
    nodes(data, setter + 24*8, (4, 0), (0, 11), (3, 43), (23, 0x1a22d8),
          (4, 6), (0, 11), (3, 46), (23, 0x1a22d8))
    if pilot == 14:
        field(19, 0, 0, 9, wrappers[14])
        field(19, 1, 4, 7, 20., "f")
        for i, v in enumerate((240, 185, 1)):
            field(19, i + 2, 14 - i, 2, v, "B")
        field(19, 5, 8, 7, 0)
        nodes(data, 0x6f4f3 + 5*8, (4, 351), (2, 12), (23, 0x1b5ad8),
              (11, 42), (12, 1004), (12, 1), (4, 86))
    else:
        field(62, 3, 344, 8, (0x43acc97e, 0x412f8e5f, 0x424c2ef2, 0x40a00000))
        field(62, 4, 348, 7, 5., "f")
        field(62, 6, 356, 9, wrappers[15])
        field(62, 7, 360, 9, wrappers[61])
        field(62, 13, 368, 23, (14, 30, 20124, 20125), "4I")
        field(62, 17, 508, 23, (14, 5, 20123), "3I")
        field(62, 18, 536, 5, 1132)
        field(62, 19, 540, 14, 20574)
        field(62, 20, 1544, 2, 65, "B")
        field(62, 21, 1543, 2, 1, "B")
        field(62, 41, 1536, 2, 0, "B")
        field(62, 46, 604, 5, 0)
        field(61, 0, 0, 5, 0)
        nodes(data, 0x8b14f, (0, 3), (1, 6), (2, 24), (11, 6), (3, 17), (11, 3),
              (11, 4), (0, 8), (0, 0), (2, 24), (11, 6), (1, 27), (0, 8))
        nodes(data, 0x8ba87 + 362*8, (4, 6), (11, 7), (11, 46))
        nodes(data, 0x8ba87 + 116*8, (4, 139), (11, 6), (2, 11), (11, 6), (23, 0x1a22d8))
        require(p(0x8ba87 + 484*8) == tables[62] + 12, "104 cleanup")
        nodes(data, 0x88f0f + 96*8, (4, 343), (12, 65), (12, 1), (4, 1),
              (23, 0x1a22d8), (3, 43), (23, 0x1a22d8), (4, 86))

    # Normalize relocations. Never embed a retail address in the runtime table.
    refs = {0x1a22d8: 1, 0x1b4e54: 2, 0x1b5ad8: 3}
    refs.update({addr: uid for uid, addr in objects.items()})
    for uid, behavior, rule, start, spans in RULES:
        if uid not in tables:
            continue
        c = tables[uid] + (behavior - 1) * 12
        require(p(p(c) + (rule - 1)*4) == start and data[c + 8] >= rule, "rule pointer")
        yield f"    /* #{uid} I{behavior}r{rule} */"
        yield f"    {{{uid},{behavior},{rule},{data[c+8]},{{"
        for begin, end in spans:
            args = []
            for i in range(begin, end):
                at = start + i*8
                val, _, depth, kind = struct.unpack_from("<IHBB", data, at)
                if kind == 23:
                    val = refs[val]
                elif kind == 28:
                    val, extra = divmod(p(at) - tables[uid], 12)
                    require(not extra, "comport")
                    val += 1
                elif kind == 20:
                    require(data.startswith(b"astro_10\0" if uid == 19 else b"raycap\0", p(at)),
                            "literal")
                    val = 0
                args.append(f"{{{kind},{depth},{val}}}")
            yield f"        {{{begin},{end-begin},{{" + ",".join(args) + "}},"
        yield "    }},"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emit", action="store_true")
    args = parser.parse_args()
    fixed()
    rows = ["/* Generated by profiles.py from pinned PC script sites. */"]
    for name, actors in zip(HASH, (ACTORS[:2], ACTORS[2:])):
        rows.extend(check(name, actors))
        print("verified", name)
    text = "\n".join(rows) + "\n"
    header = HERE / "finish_sites.inc"
    if args.emit:
        header.write_text(text, encoding="ascii")
    require(text == header.read_text(encoding="ascii"), "runtime profile mismatch")
    print("verified Fix.sna and runtime sites")
