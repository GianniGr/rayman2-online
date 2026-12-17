"""Read-only PC proof: python -B -m campaign.morb_fade_profiles.

The two personal suffixes refer to instances. Both run I1 -> I2 -> I3.
I3 has neither a range check nor a reset, and no reflex or schedule. Its
If8 is a native conditional (gcGlobAleat & 7), not an eight-tick timer.
"""
from pathlib import Path
import re
import struct

from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind
from qa.ski_profiles import Script, node


NAME = "Morb_00/Morb_00.sna"
SHA256 = "daad81e0c4219c04f7e87ebb96aa0677844dac917db5223f999695cf34dca396"
PROFILES = (
    (0x16a75, 81, 26, 35, "ARG_Transparence_Light_I1"),
    (0x17021, 82, 26, 35, "ARG_Transparence_Light_I2"),
)
RULES = (("init", 0x16c3d7, 5), ("entry", 0x16c40b, 15), ("plane", 0x16c48f, 55))


def hero_ref(data):
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    require(struct.unpack_from("<3I", data, hero.fields + 16*16) == (515, 0, 0),
            "Wrong Rayman DSG16")
    wrapper = hero.ptr(0x2e4 + 12)
    # External type-23 Fix operands have the same +8 bias as the ski scripts.
    ref = hero.word(wrapper + 4) + 8
    require(ref == 0x1a22d8 and hero.ptr(hero.ptr(wrapper + 4) + 4) == 0x2e4,
            "Wrong fixed hero")
    return ref


def check_nodes(data, header, refs):
    # Compare every node, including nesting, exact float bits and EndTree.
    for key, start, count in RULES:
        match = re.search(rf"oso_fade_{key}\[\]=\{{(.*?)\}};", header, re.S)
        require(match, f"Missing runtime signature: {key}")
        entries = re.findall(r"\{(\d+),(\d+),(\w+)\}", match[1])
        require(len(entries) == match[1].count("{") == count, f"Bad signature: {key}")
        for i, (depth, kind, operand) in enumerate(entries):
            arg = refs[operand] if operand.startswith("MF_") else int(operand, 0)
            at = start + i*8
            require(node(data, at) == (int(depth), int(kind), arg),
                    f"Unexpected {key} node {i} at {at:#x}")


def verify(data, fixed, header):
    names = re.search(r'oso_fade_names\[\]=\{(.*?)\};', header)
    require(names and re.findall(r'"([^"]+)"', names[1]) == [p[-1] for p in PROFILES],
            "Runtime controller names differ")
    buffers = set()
    for actor in PROFILES:
        st, uid, *_ = actor
        s = Script(data, actor, 3, 4, 1)
        w, ptr = s.word, s.ptr
        m = mind(data, ptr, actor)
        ai = ptr(m + 4)
        require(w(st + 36) == 0x80000 and not w(m + 8) and not w(ai + 4) and
                ptr(ptr(ai)) == s.intel and s.table == 0x16c3a7 and
                all(ptr(ai + k) == s.table for k in (8, 12, 20)), f"Wrong mind #{uid}")
        require(struct.unpack_from("<3I", data, s.fields) == (0, 7, 0) and
                not w(s.mem + 4) and struct.unpack_from("<f", data, ptr(s.mem + 8))[0] == 255,
                f"Wrong alpha #{uid}")
        buffers.add(ptr(s.mem + 8))
        for i, (_, start, _) in enumerate(RULES):
            behavior = s.table + 12*i
            require(not w(behavior + 4) and data[behavior + 8] == 1 and s.rule(i+1) == start,
                    f"Wrong I{i+1} #{uid}")
        # Both initial matrices are rotated. Never use global Y at runtime.
        matrix = ptr(ptr(st + 12) + 36)
        require(w(matrix) == 3 and struct.unpack_from("<9f", data, matrix+16) ==
                (1, 0, 0, 0, 0, -1, 0, 1, 0), f"Wrong initial basis #{uid}")
        refs = dict(MF_I2=s.target(2), MF_I3=s.target(3), MF_HERO=fixed)
        for token, at, literal in (("MF_GLOB", 0x16c5ff, b"glob_10"),
                                   ("MF_MORB", 0x16c62f, b"morb_10$01$00")):
            require(node(data, at) == (4, 4, 86) and data.startswith(literal+b"\0", ptr(at+8)),
                    f"Wrong native destination at {at:#x}")
            refs[token] = w(at+8)
        check_nodes(data, header, refs)

        # PasDeFin #116/#118 have a separate, conditional NoAI write to
        # their corresponding fade. Do not predict whether DSG12 reaches 11.
        action = 0x1ba79 if uid == 81 else 0x1beb5
        am = ptr(ptr(ptr(ptr(action+12)+4)+12))
        buf = ptr(ptr(am+12)+8)
        rule = ptr(ptr(ptr(ptr(ptr(am)))))
        require(w(action+8) == 115 + (uid-81)*2 and w(buf+4) == w(st+12) and
                (w(buf), w(buf+8), data[buf+39], w(buf+28)) == (11, 17, 1, 0) and
                rule == 0x176dc3 and [node(data, rule+8*i) for i in (1, 2, 3, 9, 10, 11, 12)] ==
                [(2, 1, 9), (3, 11, 12), (3, 11, 0), (4, 11, 1),
                 (4, 4, 174), (5, 11, 2), (5, 11, 3)], f"Wrong disable link #{uid}")
    require(len(buffers) == 2, "Shared instance alpha")


def main():
    base = levels()
    verify(read_level(base, NAME, {NAME: SHA256}), hero_ref(read_level(base, "Fix.sna")),
           Path(__file__).with_name("oso_morb_fade.h").read_text(encoding="ascii"))
    print("Morb_00 #81/#82: I1 frequency 8 -> I2 <20 -> frequency 1, display on -> I3")
    print("I3: clamp(-(owner.DistanceYToPerso(Me)*36),0,255); <250 clears owner DSG16")
    print("Nested If8 <=0: save owner HP; bit30 ? 210/1 glob_10 : 118/1 morb_10$01$00")
    print("No I3 retreat/reset. Separate #116/#118 conditional NoAI links verified.")


if __name__ == "__main__":
    main()
