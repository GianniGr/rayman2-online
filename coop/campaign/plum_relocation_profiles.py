"""Read-only installed PC proof. python -B -m campaign.plum_relocation_profiles"""
import math
from pathlib import Path
import re
import struct

from campaign.eco_profiles import SWITCHES, hero_ref
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import image, levels, mind
from qa.ski_profiles import Script, node


ACTORS = (
    (0xfd1d, 69, 24, 29, "YAL_CHR_inter_I1"),
    (0x2648d, 214, 30, 39, "ALG_CHR_CheckP_I2"),
    (0x2b1d9, 247, 38, 60, "XAP_Apparition_I1"),
    (0x2b47d, 248, 38, 60, "XAP_Apparition_I3"),
    (0x2b665, 249, 38, 60, "XAP_Apparition_I2"),
    (0x2b84d, 250, 38, 61, "XAP_Plum_teleport_I2"),
    (0x2ba69, 251, 38, 61, "XAP_Plum_teleport_I1"),
    (0x2becd, 253, 38, 62, "DS1_Plum_Teleport2_I1"),
    (0x2c0e9, 254, 38, 63, "DS1_Plum_Teleport3_I1"),
)
# One-based I, rule, decoded start, exact number including end, runtime signature.
RULES = {
    29: ((2, 1, 0x1a995f, 17, "switch"),),
    60: ((1, 1, 0x1dfbd3, 20, "appear"),),
    61: ((1, 1, 0x1e017b, 19, "back"), (1, 2, 0x1e0217, 32, "out")),
    62: ((1, 1, 0x1e081f, 12, "upper"),),
    63: ((1, 1, 0x1e0a43, 19, "lower"),),
}


def signature(header, name):
    part = re.search(rf"oso_pr_{name}\[\]=\{{(.*?)\}};", header, re.S)
    require(part, f"Missing runtime signature {name}")
    return part[1]


def verify(data, fixed, header):
    w, p = cage_readers(data)
    hero = Script(fixed, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    reflex = hero.ptr(hero.model+4)
    require(hero.word(reflex+4) == 16 and
            struct.unpack_from("<3I", fixed, hero.fields+8*16) == (28, 5, 0), "Ray d8/R")
    refs = dict(PR_RAY=hero_ref(fixed), PR_I10=hero.target(10), PR_R14=hero.word(reflex)+13*12)
    xyz, flags, links = {}, set(), {}
    rows = [f'{{{u},{f},{m},"{name}"}}' for _, u, f, m, name in ACTORS]
    require(re.sub(r"\s+", "", signature(header, "actors")) == ",".join(rows), "Runtime actor table")
    for actor in ACTORS:
        st, uid, _, model, _ = actor
        m = mind(data, p, actor)
        so = p(st+12)
        links[uid] = w(so+4)
        xyz[uid] = struct.unpack_from("<3f", data, p(so+36)+4)
        if model == 61:
            s = Script(data, actor, 1, 1, 1)
            require(not w(s.mem+4) and data[p(s.mem+8)] == 0 and
                    struct.unpack_from("<3I", data, s.fields) == (0, 0, 0), f"#{uid}.d0")
            flags.add(p(s.mem+8))
        if uid == 69:
            switch = Script(data, actor, 2, 5, 2)
            door = Script(data, SWITCHES[67], 4, 22, 7)
            for i, field in enumerate(((0, 9, 0), (4, 0, 0))):
                require(struct.unpack_from("<3I", data, switch.fields+16*i) == field, "#69 fields")
            for k in (4, 8):
                require(w(p(switch.mem+k)) == hero.word(0x2e4+12) and data[p(switch.mem+k)+4] == 1
                        and w(p(door.mem+k)+4) == w(st+12), "#67.d1 -> #69.d0 -> Ray")
            require([node(data, door.rule(2)+i*8) for i in range(1, 5)] ==
                    [(2, 2, 24), (3, 11, 1), (3, 1, 75), (4, 12, 28)], "#67 bit test")
        if uid >= 247:
            require(w(st+36) == 0x201001 and (model == 61 or not w(m+12)), f"#{uid} flags/DSG")
    require(len(flags) == 2, "Aliased #250/#251 DSG")
    moves = []
    for actor in ACTORS:
        _, uid, _, model, _ = actor
        if model not in RULES:
            continue
        m = mind(data, p, actor)
        ai, script = p(m+4), p(p(m))
        table = p(script)
        require(not w(m+8) and not w(ai+4) and p(p(ai)) == script and
                w(script+4) == (2 if uid == 69 else 1) and
                all(p(ai+k) == table for k in (8, 12, 20)), f"#{uid} intelligence")
        for behavior, rule, start, count, key in RULES[model]:
            c = table+(behavior-1)*12
            require(not w(c+4) and data[c+8] == len(RULES[model]) and
                    p(p(c)+4*(rule-1)) == start, f"#{uid} {key} site")
            text = signature(header, key)
            entries = re.findall(r"\{(\d+),(\d+),(\w+)\}", text)
            require(len(entries) == text.count("{") == count, key)
            for i, (depth, tag, arg) in enumerate(entries):
                at = start+i*8
                value = refs[arg] if arg.startswith("PR_") else links[int(arg)] if tag == "23" else int(arg, 0)
                require(node(data, at) == (int(depth), int(tag), value), f"#{uid} {key} {at:#x}")
                if (tag, arg) == ("4", "200"):
                    moves.append((uid, rule, hex(at), int(entries[i+3][2])))
    require([x[-1] for x in moves] == [248, 247, 248, 247, 69, 247], "P200 destinations")
    require(math.dist(xyz[69], xyz[249]) > 10, "#249 must test real proximity after #253")
    require(all(w(st+36) & 0x10000 for st in (0x27459, 0x27679)), "ECO #219/#220 cold NoAI")
    return xyz, moves


def main():
    root = levels()
    xyz, moves = verify(image(root, "Plum_10"), read_level(root, "Fix.sna"),
                        Path(__file__).with_name("oso_plum_relocation.h").read_text(encoding="ascii"))
    for uid, rule, site, target in moves:
        print(f"Plum_10 #{uid} I1r{rule} P200 {site} -> #{target}", tuple(round(x, 4) for x in xyz[target]))
    print(f"#69 -> #249 distance {math.dist(xyz[69], xyz[249]):.4f}; #247-249 native <10 -> d8=2 I10/R14")
    print("PASS #251.d0, #214 orientation, #69 If8 ZDD1 -> #67.d1, #219/#220 NoAI")


if __name__ == "__main__":
    main()
