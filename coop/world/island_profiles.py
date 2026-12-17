"""Read-only PC Ile_10 profile. python -B -m world.island_profiles [--fixture DIR]"""
import argparse
from pathlib import Path
import re
import struct

from net.protocol import valid_world
from net.server import legacy_world
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, nodes
from world.lum_inventory import actors
from world.plum_key_profiles import Script
from world.whale_profiles import rule

NAME = "Ile_10/Ile_10.sna"
HASH = "9471fe1b36439aea2748918e683ad416540de197ab3437eb50d61fb15f5b1d7c"
SITES = (
    (0x90a9, 31, 18, 23, "MIC_InterrupteurGauche_Porte", 10, 0x601000, 1, "interrupteur"),
    (0x9c85, 32, 18, 23, "MIC_InterrupteurDroite_Porte", 10, 0x600000, 1, "interrupteur"),
    (0xa1e9, 33, 16, 24, "MIC_Demultiplexeur_Porte", 0, 0xa000, 0, "Gen_MIC"),
    (0x8a3d, 30, 17, 22, "MIC_PortePrison", 3, 0x2400012, 0, "porte"),
    (0xb0e5, 38, 22, 28, "MIC_Sparadrap_Interieur", 1, 0x20, 0, "sparadrap"),
    (0xad7d, 37, 21, 27, "MIC_Porte_Interieur", 3, 2, 1, "porte_bois"),
)
ROOTS = {
    31: (0xc1a37, 6, {1: [0xc1a97, 0xc1ba3, 0xc1d1f, 0xc1ddb], 3: [0xc22c3]}),
    33: (0xc32b3, 2, {1: [0xc32ef, 0xc33cb, 0xc3407, 0xc3443, 0xc347f, 0xc34bb, 0xc34f7],
                      2: [0xc3557, 0xc3603, 0xc367f, 0xc36fb, 0xc3777, 0xc37f3, 0xc386f, 0xc38e3]}),
    30: (0xc128b, 6, {1: [0xc12df], 3: [0xc1517], 4: [0xc15eb]}),
    38: (0xc6493, 4, {1: [0xc64cf], 2: [0xc6523], 3: [0xc65cb, 0xc66ff]}),
    37: (0xc610f, 3, {1: 0xc613f, 2: [0xc61ab], 3: 0xc61ff}),
}
SIGNATURES = (
    0x4d5b0226, 0x279cfe42, 0x658e9e1e, 0xe30b7d89, 0x39558501,
    0xa390066f, 0x079678f4, 0xd368a9a7, 0xdf67070e, 0xdef35229, 0x8bda9f80, 0x647d997d,
    0xbf12a732, 0x444f3447, 0x7ad50b97, 0x9276e6eb, 0x2080d533, 0x9d7a8b67, 0x6758f0b8, 0x627316fe,
    0xf58f357b, 0xe0f2e677, 0xb136a808, 0x4467fc7, 0x25156228, 0xb2d91a5e, 0xfa3f39ff,
    0xf112eea4, 0x4a875277, 0x4f89a07e,
)


def verify(data):
    roster, labels = actors(data)
    header = Path(__file__).with_name("oso_island.h").read_text()
    scripts, trees, rows = {}, {}, []
    for st, uid, family, model, name, channels, bits, platform, group in SITES:
        s = scripts[uid] = Script(data, (st, uid, family, model, name))
        w, p = s.word, s.ptr
        mesh = p(p(p(st+12)+4))
        family_st = next(a.std for a in roster if a.family == family)
        end = family_st + 76 + 4*w(family_st+76)
        require(w(end+12) == 0x6068e0 and data.startswith(group.encode()+b"\0", p(end+16))
                and w(mesh+0x94) == channels and w(st+36) == bits and data[st+40] == platform
                and w(st+16) == 5 and w(st+20) == 3, f"#{uid} flags/family")
        require(f'{{{uid},{family},{model},{channels},"{group}","{labels[model][:15]}"}}' in header,
                f"#{uid} identity")
        rows.append(f"{uid},{group},{labels[model][:15]}")
        table, count, phases = ROOTS[31 if uid == 32 else uid]
        s.table(0, count, table, 1)
        for phase, roots in phases.items():
            c = table + (phase-1)*12
            if isinstance(roots, int):
                require(not data[c+8] and p(p(c+4)) == roots, f"#{uid} I{phase} schedule")
                roots = [roots]
            else:
                require(data[c+8] == len(roots), f"#{uid} I{phase} rule count")
                for j, root in enumerate(roots, 1):
                    s.rule(table, phase, root, j)
            for root in roots:
                trees[root] = rule(data, root)
    require(tuple(h for _, (_, h) in trees.values()) == SIGNATURES, "PC script signature mismatch")

    def clip(link, steps, number, length):
        for _ in range(steps):
            link = p(link)
        state = p(link)
        anim = p(state+4)
        require((w(anim+24) & 65535, w(anim) & 65535) == (number, length)
                and not any(data[anim+8:anim+24]), f"clip {number}")
        return state

    def mesh(uid):
        return p(p(p(next(a.std for a in roster if a.uid == uid)+12)+4))

    for st, uid, *_ in SITES[:2]:
        s = scripts[uid]
        for i, (offset, kind, value) in enumerate(((0, 5, 1), (4, 5, 0), (21, 0, 1),
                (8, 7, 0x40400000), (12, 9, 0), (16, 9, w(st+12)), (20, 0, 0))):
            s.field(7, 22, i, offset, kind, value)
        require(data[st+51] == 15 and w(0xc1d1f+21*8) == w(p(s.brain))+24, "I1 -> I3")
        off, on = clip(mesh(uid), 5, 355, 1), clip(mesh(uid), 6, 354, 3)
        require(p(0xc1ba3+45*8) == off and p(0xc1ba3+39*8) == on ==
                p(0xc22c3+40*8) == p(0xc22c3+77*8), "I1/I3 switch actions")
    nodes(data, 0xc22c3+7*8, (3, 10), (0, 12), (11, 3), (1, 6), (2, 24), (0, 12),
          (3, 5), (0, 11), (13, 0))
    nodes(data, 0xc22c3+49*8, (1, 6), (3, 10), (0, 12), (11, 3))
    s = scripts[33]
    for i, v in enumerate((0, w(0x90a9+12), w(0x9c85+12), 0, 0, 0, 0)):
        s.field(13, 34, i, 4*i, 9, v)
    for i, v in enumerate((0, 1, 2, 0, 0, 0), 7):
        s.field(13, 34, i, 40-i, 0 if i < 9 else 2, v)
    nodes(data, 0xc38e3, (0, 0), (1, 1), (1, 9), (2, 1), (11, 12), (11, 11), (11, 9),
          (1, 0), (11, 11), (1, 9), (11, 10), (11, 9))
    s = scripts[30]
    for i, offset, kind, value in ((0, 0, 5, 300), (2, 8, 9, w(0xa1e9+12)), (3, 24, 0, 1), (6, 20, 5, 1)):
        s.field(7, 25, i, offset, kind, value)
    clip(mesh(30), 0, 346, 1)
    opened = clip(mesh(30), 3, 348, 1)
    travel = clip(mesh(30), 5, 349, 20)
    require(p(0xc12df+27*8) == opened and p(0xc1517+16*8) == travel and
            w(0xc1517+23*8) == w(p(s.brain))+36, "prison action targets")
    clip(travel+32, 0, 348, 1)
    scripts[37].field(1, 4, 0, 0, 9, w(0xb0e5+12))
    clip(mesh(37), 0, 361, 1)
    require(clip(mesh(37), 1, 362, 23) == p(0xc61ff+8), "inner opening")
    clip(mesh(38), 0, 363, 1)
    mem = p(scripts[38].mind+12)
    schema = p(p(mem))
    require(not w(mem+4) and data[schema+12] == 2 and w(schema+8) == 5
            and struct.unpack_from("<3I", data, p(schema+4)) == (4, 2, 0)
            and struct.unpack_from("<3I", data, p(schema+4)+16) == (0, 7, 0)
            and data[p(mem+8)+4] == 0 and w(p(mem+8)) == 0x3f800000, "strip fade")
    nodes(data, 0xc6523+5*8, (4, 175), (12, 0x8004020), (12, 0x8000000))
    nodes(data, 0xc66ff, (2, 7), (11, 1), (13, 0x3f19999a), (4, 173), (3, 183),
          (16, 0), (13, 0x3f800000), (13, 0x3f800000), (13, 0x3f800000), (11, 1))
    for tag in (5, 7, 13, 15):
        tags = (15, 15, 15, tag, tag, tag)
        packet = " ".join(f"{row},{11 if i>=4 and tags[i]==15 else 14},0,0,1,2,3,{tags[i]}"
                          for i, row in enumerate(rows))
        line = f"WORLD 90 12 12 6 0 {packet}\n".encode()
        require(valid_world(line.split()[2:]) and valid_world(legacy_world(line).split()[2:]),
                "WORLD relay")
    return trees


def fixture(dest, trees):
    # Extract the same typed field, hero and signature guards used by GameEng.
    deps = []
    for file, funcs in (("entities", "oso_std"), ("pickups", "oso_barrel_rule"),
                        ("mushroom", "oso_mushroom_table oso_mushroom_mind oso_mushroom_private oso_mushroom_live"),
                        ("plum_keys", "oso_key_field oso_key_byte oso_key_bool oso_key_mind oso_key_player"),
                        ("bast10", "oso_bast10_bit oso_bast10_bool oso_bast10_link"),
                        ("whale", "oso_whale_tree oso_whale_root")):
        text = Path(__file__).with_name("oso_"+file+".h").read_text(encoding="latin1")
        for fn in funcs.split():
            body, = re.findall(r"^static [^;\n{}]*\b"+fn+r"\([^;{}]*\)\n\{\n.*?^\}", text, re.S | re.M)
            deps.append(body)
    (dest/"island_deps.inc").write_text("\n".join(deps))
    (dest/"island_nodes.bin").write_bytes(b"".join(trees[n][0] for n in
        (0xc22c3, 0xc3557, 0xc3603, 0xc386f, 0xc38e3, 0xc1517, 0xc6523, 0xc65cb, 0xc66ff, 0xc61ab, 0xc61ff)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--fixture", type=Path)
    cli.add_argument("--levels", type=Path)
    args = cli.parse_args()
    image = read_level(args.levels or levels(), NAME, {NAME: HASH})
    trees = verify(image)
    mutations = (0x90a9, 0xc1a07+8, 0xc2f8b+16, 0xc1d1f+21*8, 0xc22c3+12*8, 0xc22c3+51*8,
                 0xc3277+8, 0xc3277+31, 0xc3603+2*8, 0xc38e3+11*8, 0xc1257, 0xc1517+16*8,
                 0xc60f3, 0xc61ff+3*8, 0xc6523+7*8, 0xc65cb+3*8, 0xc66ff+2*8)
    for pos in mutations:
        image[pos] ^= 1
        try:
            verify(image)
        except ValueError:
            pass
        else:
            raise AssertionError(f"accepted corruption {pos:#x}")
        image[pos] ^= 1
    if args.fixture:
        fixture(args.fixture, trees)
    print(f"PASS Ile_10: six actors, {len(trees)} trees, clips and relay, {len(mutations)} corruptions rejected")
