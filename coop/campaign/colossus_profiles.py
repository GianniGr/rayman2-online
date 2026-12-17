"""Read-only PC script proof: python -B -m campaign.colossus_profiles.

The script selectors and DSG links are checked against the installed images,
including the relocations in the runtime signatures. This is not a ride trace.
"""
from pathlib import Path
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import image, levels, mind
from qa.ski_profiles import Script, node


BODY = (0xff91, 70, 27, 34, "YAL_MIC_GeantVert_I2")
HEAD = (0x105a5, 71, 27, 35, "YAL_MIC_TeteDuGeantVert_I3")
SOCKET = (0x8759, 35, 20, 24, "YAN_SUN_magie_simple_I1")


def fixed_refs(data):
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    require(struct.unpack_from("<3I", data, hero.fields+16*9) == (519, 2, 0),
            "Wrong Rayman DSG9")
    w, ptr = hero.word, hero.ptr
    refs = {}
    # Plum_10 has no +8 bias. These are engine objects, not DSG wrappers.
    for token, st, ident, name, addr in (
            ("COL_MAIN", 0x2e4, 0, b"Rayman", 0x1a22d0),
            ("COL_CAMERA", 0x12e60, 1, b"StdCamer", 0x1b4e4c)):
        wrapper = ptr(st+12)
        require(struct.unpack_from("<3I", data, st) == (ident,)*3 and
                data.startswith(name+b"\0", st+80) and ptr(ptr(wrapper+4)+4) == st and
                w(wrapper+4) == addr, f"Wrong fixed actor {token}")
        refs[token] = w(wrapper+4)
    return refs


def check_tree(data, header, refs, script, behavior, key, start, count):
    require(script.rule(behavior) == start, f"Wrong {key} rule")
    match = re.search(rf"oso_col_{key}\[\]=\{{(.*?)\}};", header, re.S)
    require(match, f"Missing runtime signature: {key}")
    entries = re.findall(r"\{(\d+),(\d+),(\w+)\}", match[1])
    require(len(entries) == match[1].count("{") == count, f"Bad signature: {key}")
    for i, (depth, kind, operand) in enumerate(entries):
        arg = refs[operand] if operand.startswith("COL_") else int(operand, 0)
        at = start+8*i
        require(node(data, at) == (int(depth), int(kind), arg),
                f"Unexpected {key} node {i} at {at:#x}")


def verify(data, fixed, header):
    names = re.search(r'oso_col_names\[\]=\{(.*?)\};', header)
    require(names and re.findall(r'"([^"]+)"', names[1]) == [BODY[-1], HEAD[-1]],
            "Wrong runtime names")
    w, ptr = cage_readers(data)
    mind(data, ptr, SOCKET)
    body = Script(data, BODY, 6, 60, 11)
    head = Script(data, HEAD, 3, 16, 2)
    for actor, script, table, rules, bits, platform, model in (
            (BODY, body, 0x1b13cf, (3, 2, 1, 1, 1, 1), 0x52, 0, b"MIC_GeantVert"),
            (HEAD, head, 0x1b23bb, (1, 1, 1), 0x252, 1, b"MIC_TeteDuGeantVert")):
        st, uid, *_ = actor
        m = mind(data, ptr, actor)
        ai = ptr(m+4)
        require(w(st+36) == bits and data[st+40] == platform and
                data.startswith(model+b"\0", st+(136 if platform else 168)) and
                not w(m+8) and not w(ai+4) and ptr(ptr(ai)) == script.intel and
                script.table == table and all(ptr(ai+k) == table for k in (8, 12, 20)),
                f"Wrong cold actor #{uid}")
        for i, count in enumerate(rules):
            entry = table+12*i
            require(not w(entry+4) and data[entry+8] == count, f"Wrong #{uid} I{i+1}")
        require(ptr(script.mem+4) != ptr(script.mem+8), f"Aliased DSG buffers #{uid}")
    for i, field in enumerate(((0, 9, 0), (4, 11, 0))):
        require(struct.unpack_from("<3I", data, head.fields+16*i) == field,
                f"Wrong head DSG{i}")
    body.field(1, 4, 9)
    for off in (4, 8):
        buf = ptr(head.mem+off)
        require(w(buf) == w(BODY[0]+12) and data[buf+4:buf+16] == bytes(12) and
                w(ptr(body.mem+off)+4) == w(SOCKET[0]+12), "Wrong #71 -> #70 -> #35 link")
    refs = fixed_refs(fixed)
    refs.update(COL_I2=head.target(2), COL_I3=head.target(3), COL_BODY_I6=body.target(6))
    for args in ((head, 1, "board", 0x1b23eb, 28), (head, 2, "follow", 0x1b24d7, 11),
                 (head, 3, "center", 0x1b253b, 41), (body, 3, "stop", 0x1b1ad3, 18)):
        check_tree(data, header, refs, *args)


def main():
    base = levels()
    verify(image(base, "Plum_10"), read_level(base, "Fix.sna"),
           Path(__file__).with_name("oso_colossus.h").read_text(encoding="ascii"))
    print("Plum_10 #71 I1: follow #70, cache camera; If16 rider && DSG9==0 -> #70 bit28, I3")
    print("I3: camera travel >5 -> align, center local XY, preserve Z, I2; #70 I3 reads bit28")


if __name__ == "__main__":
    main()
