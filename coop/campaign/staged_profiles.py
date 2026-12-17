"""Read-only PC Gen_STH verification: python -B -m campaign.staged_profiles.

Check the compiled profile table and every substituted instruction directly
against the installed signed-off images. No map names inferred from strings.
"""
import csv
from pathlib import Path
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind
from qa.ski_profiles import Script, node


# StandardGame, I2 ChangeMap node (not its string), SHA256 of encrypted SNA.
PROFILES = {
    "Water_10": (0xc241, 0x10ed4b, "2b79556f631b7d3c46b9188eacb53ab1199fface76334f6d311de0260dd9fbcc"),
    "Whale_00": (0x17701, 0x1052d3, "5314cef60264fffaa864a7d94937318fb35bccffd0a2ed4e9db8cbc1a38c3ee3"),
    "Whale_05": (0x4b1d, 0xa1b1b, "dd907ddd68e66dcf5774cab2df33c6db36c6b3e6da889d6c351877d26bdd44bd"),
    "Chase_10": (0x116f5, 0xff28b, "4a061ff7526a060821fe5d19e6e9b8fbc136e672ba2270664eb79b78e1f50bed"),
    "Bast_20": (0x1b27d, 0x131c57, "a476a8818e6d6d049dd4b26df857283f03393ec5d3fcdd32110b24a2fb31a553"),
    "Earth_10": (0x7a89, 0xf191b, "858c5cea2ee1a42232571fc12853aeedb4ddffd2f03deebb5862db518124e114"),
    "Earth_20": (0xfc89, 0x9c7e3, "b72eec3b73fda07527c791c4a526b583e1fa1d49cc4cd97c205fbf959d745cef"),
    "Ile_10": (0x108bd, 0xd42bf, "9471fe1b36439aea2748918e683ad416540de197ab3437eb50d61fb15f5b1d7c"),
    "Nave_10": (0x23b99, 0xccbbb, "b7001f3322ff41accdca02857dad51cd1987444ff4e9c2ab7e9d6e8a53748ab1"),
    "Nave_15": (0x13c85, 0xcdfcb, "361f3153bd11d6ac26184a72bf028e8f147abcb5df759c60417d9c5dca4cfa57"),
    "Cask_10": (0xa4f1, 0xc3c27, "586aa5d94c932b95a34c616809670114fcf44dbd06742a38b6686034889730b0"),
    "Learn_30": (0xfde9, 0xf8537, "3c338a0d642a61cc280c940c9865452fcff426f626cab931c77dee8b300d6fdb"),
    "Learn_31": (0x11bf9, 0xea753, "4248b5f8d7e1a4b359007b0b5968afeaed151d0446e5d6e2a81ec3f19238905c"),
    "Bast_22": (0x8ee1, 0xac407, "d7752936614a2ea7f84f52bef6defb6822fb272c0ae916b6002c702be59de3e5"),
    "GLob_10": (0x15ec9, 0x10f423, "3eb17178127a7b8c2cd3437aca6acc48b3967b5d90034feb844abbee41ab5d58"),
}

# The earlier single-portal image index is also used by route audits.
# Script verification always includes the instance ID, even on those maps.
SITES = {
    (name, uid): PROFILES[name] for name, uid in (
        ("Water_10", 38), ("Whale_00", 92), ("Whale_05", 21), ("Chase_10", 62),
        ("Bast_20", 107), ("Earth_10", 30), ("Earth_20", 64), ("Ile_10", 59),
        ("Nave_10", 142), ("Nave_15", 71), ("Cask_10", 47), ("Learn_30", 73),
        ("Learn_31", 56), ("Bast_22", 34))
}
RODEO_40 = "08ec4bff5d30bde5b7ee9e4aec5d224c563cfaf1b87c188398a5039d45b1f626"
SITES.update({
    ("Rodeo_10", 18): (0x3855, 0x92347, "9f0e9d9df2c03bc2dafd4da063551ff4451614209374e814d83f07090497380c"),
    ("Rodeo_40", 101): (0x1d831, 0x133713, RODEO_40),
    ("Rodeo_40", 19): (0x3e25, 0x133767, RODEO_40),
    ("GLob_10", 82): PROFILES["GLob_10"],
})


def fixed(data):
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    hero.field(9, 519, 2)
    hero.field(16, 515, 0)
    reflex = hero.ptr(hero.model + 4)
    require(hero.word(reflex + 4) == 16, "Wrong Rayman reflex count")
    refs = dict(ST_H2=hero.target(2), ST_H11=hero.target(11),
                ST_R2=hero.word(reflex) + 12, ST_ACTION=0x1a2518)
    # External actor operands have the same +8 bias as the PC ski scripts.
    for index, (key, std, identity) in enumerate((
            ("ST_HERO", 0x2e4, "Rayman"), ("ST_CAMERA", 0x12e60, "StdCamer"),
            ("ST_WORLD", 0x13ae4, "global"))):
        wrapper = hero.ptr(std + 12)
        obj = hero.ptr(wrapper + 4)
        require(hero.ptr(obj + 4) == std and data.startswith(identity.encode() + b"\0", std + 80)
                and struct.unpack_from("<3I", data, std) == (index, index, index), identity)
        refs[key] = hero.word(wrapper + 4) + 8
    return refs


def shapes(header):
    result = {}
    for key, body in re.findall(r"static const OsoStagedNode oso_staged_(\w+)\[\]=\{(.*?)\};",
                                header, re.S):
        entries = re.findall(r"\{(\d+),(\d+),(\w+)\}", body)
        require(len(entries) == body.count("{") and entries[-1] == ("0", "8", "0"),
                f"Bad signature {key}")
        result[key] = [(int(d), int(t), int(v) if v.isdigit() else v) for d, t, v in entries]
    return result


def check(data, offset, spec, refs):
    for i, (depth, kind, operand) in enumerate(spec):
        pos = offset + 8*i
        expected = refs[operand] if isinstance(operand, str) else operand
        require(node(data, pos) == (depth, kind, expected),
                f"Unexpected staged node {pos:#x}: {node(data, pos)} vs {(depth, kind, operand)}")


def verify(base, row, signatures, fixed_refs):
    level, name, target, *fields = row
    uid, family, model, child, radius, previous, selector, rule = map(int, fields)
    std, request, digest = SITES[level, uid]
    path = f"{level}/{level}.sna"
    data = read_level(base, path, {path: digest})
    actor = (std, uid, family, model, name)
    script = Script(data, actor, 6, 166, 13)
    word, ptr = cage_readers(data)
    intel = ptr(mind(data, ptr, actor) + 4)
    require(ptr(intel + 20) == script.table and data[script.table + 20] == 34 and
            all(data[script.table + 12*i + 8] == 1 for i in (0, 2, 3, 4)),
            f"{level}: wrong initial behavior or rule count")
    offsets = (165, 0, 4, 164, 163, 162, 161, 8, 56, 60, 72, 160, 76)
    kinds = (0, 17, 7, 2, 2, 2, 2, 22, 5, 11, 5, 2, 9)
    for i, (offset, kind) in enumerate(zip(offsets, kinds)):
        require(struct.unpack_from("<3I", data, script.fields + 16*i) == (offset, kind, 0),
                f"{level}: DSG {i}")
    seed = word(std+12) if level == "Earth_20" else 0
    for slot in (4, 8):
        buf = ptr(script.mem + slot)
        require(data[buf+161:buf+166] == bytes((0, selector, 1, previous, 1)) and
                struct.unpack_from("<f", data, buf + 4)[0] == radius and word(buf + 76) == seed
                and ptr(buf) == ptr(ptr(script.mem + 4)), f"{level}: staged fields")

    creation = script.rule(5) + 25*8
    template = ptr(creation)
    standard = ptr(template + 4)
    require(struct.unpack_from("<3I", data, standard) == (0, child, child) and
            data.startswith(b"ALW_Rayseau1\0", standard + 80) and data[standard+41] & 16,
            f"{level}: child template")
    brain = ptr(ptr(template + 12))
    schema = ptr(ptr(ptr(brain + 12)))
    require(data[schema+12] == 17 and word(schema+8) == 86 and
            struct.unpack_from("<3I", data, ptr(schema+4) + 4*16) == (84, 0, 0),
            f"{level}: child completion field")
    child_table = ptr(ptr(ptr(brain)))
    finish = ptr(ptr(child_table + 2*12)) + 33*8
    check(data, finish, [(2, 2, 11), (3, 11, 4), (3, 12, 1)], {})

    require((rule == 2) == (level == "Learn_30") and
            script.rule(2, rule) + (31 if rule == 2 else 5)*8 == request and
            data.startswith(target.encode() + b"\0", ptr(request + 8)) and
            data.startswith(b"learn_10\0", ptr(script.rule(2) + 24*8)), f"{level}: literal")
    refs = dict(fixed_refs, ST_CHILD=word(creation), ST_MODEL=word(brain),
                ST_SELECTOR=selector, ST_MAP=word(request+8), ST_LEARN=word(script.rule(2)+24*8))
    refs.update({f"ST_I{i}": script.target(i) for i in (2, 3, 4, 5, 6)})
    for key, behavior, index in (("init", 1, 1), ("entry", 3, 1), ("wait", 5, 1), ("follow", 4, 1),
                                 ("prefix", 2, 1), ("forest" if rule == 2 else "exit", 2, rule),
                                 ("tail", 2, 34)):
        check(data, script.rule(behavior, index), signatures[key], refs)
    for i in range(2, 34):
        start = script.rule(2, i)
        check(data, start, [(1, 0, 0), (2, 1, 4), (3, 11, 5)], refs)
        require(node(data, start+24)[:2] == (3, 12) and (word(start+24) == selector) == (i == rule),
                f"{level}: ambiguous selector {selector}")
    print(f"{level} #{uid} I3/I5/I4 -> I2 r{rule} @{request:#x} {previous}/1 {target}")


def main():
    base = levels()
    fixed_refs = fixed(read_level(base, "Fix.sna"))
    header = Path(__file__).with_name("oso_staged_teleport.h").read_text(encoding="utf-8")
    signatures = shapes(header)
    rows = [next(csv.reader([line])) for line in re.findall(r'^    \{(".*)\},$', header, re.M)]
    require([(r[0], int(r[3])) for r in rows] == list(SITES), "Unexpected staged profile list")
    for row in rows:
        verify(base, row, signatures, fixed_refs)


if __name__ == "__main__":
    main()
