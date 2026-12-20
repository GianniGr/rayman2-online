"""Read-only installed PC ECO proof: python -B -m campaign.eco_profiles."""
from pathlib import Path
import re
import struct

from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind
from qa.ski_profiles import Script, node


# Digest, intelligence table, external Fix bias. All offsets are file offsets.
IMAGES = {
    "Boat01": ("259601c3ee3db47118d824cdb808b1025a1e1fc891feca81bb4f10e6183d10f1", 0x65f1b, 8),
    "Boat02": ("c46cf530b2afc6f656d3e31e9e96e9e3d33c18a29584d15873e65efa5fd15009", 0xc240f, 8),
    "Plum_10": ("cabf231bb1309a84ea1e69a455733fd72e424d7a286ae79b3cf5a1bcc05d3bf7", 0x1da01f, 0),
}
# level, StdGame, UID, family/model, personal suffix, bits, outer/inner,
# default/alternate I4 rule, linked switch. I1 is the initial behavior for all.
PROFILES = (
    ("Boat01", 0x4acd, 23, 15, 17, 3, 0xa000, 48, 25, 1, 0, 0),
    ("Boat02", 0xff95, 87, 21, 26, 1, 0x8a000, 17, 14, 2, 0, 0),
    ("Plum_10", 0x27865, 221, 16, 54, 3, 0x8a000, 8, 6, 7, 0, 0),
    ("Plum_10", 0x27ccd, 223, 16, 54, 4, 0x8a000, 13.7, 13, 3, 0, 0),
    ("Plum_10", 0x27459, 219, 16, 54, 1, 0x1009a000, 5, 2, 6, 8, 67),
    ("Plum_10", 0x27679, 220, 16, 54, 2, 0x1001a000, 5, 5, 4, 5, 68),
)
SWITCHES = {
    67: (0xf821, 67, 26, 33, "YAL_STN_tour_nique_I1"),
    68: (0xfb25, 68, 26, 33, "YAL_STN_tour_nique_I2"),
}
ROUTES = ((0, None), (1, "boat02"), (2, "astro_00"), (110, "plum_10$02"),
          (111, "plum_10$02$01"), (112, "plum_10$02$02"), (120, "plum_10$03"),
          (121, "plum_10$03$01"), (130, "plum_10$04"))
RULES = (("init", 1, 1, 0x48, 12), ("entry", 3, 1, 0x208, 22),
         ("radial", 2, 1, 0xb8, 22), ("retreat", 2, 2, 0x16c, 18),
         ("plane", 5, 1, 0x8ec, 37), ("retreat", 5, 2, 0xa18, 18))
REQUESTS = (0x338, 0x388, 0x3dc, 0x430, 0x488, 0x4e0, 0x534, 0x58c)


def signature(header, name):
    match = re.search(rf"oso_eco_{name}\[\]=\{{(.*?)\}};", header, re.S)
    require(match, f"Missing ECO signature {name}")
    return match[1]


def runtime(header):
    rows = signature(header, "profiles")
    expected = []
    for level, _, uid, family, model, suffix, _, outer, inner, first, alt, lever in PROFILES:
        radius = "13.7f" if outer == 13.7 else str(outer)
        expected.append(f'{{"{level}","ECO_au_revoir_rayman_I{suffix}",{uid},{family},'
                        f'{model},{radius},{inner},{first},{alt},{lever}}}')
    require(re.sub(r"\s+", "", rows) == ",".join(expected), "Wrong runtime ECO instances")
    routes = ["{0,NULL}"] + [f'{{{key},"{literal}"}}' for key, literal in ROUTES[1:]]
    require(re.sub(r"\s+", "", signature(header, "routes")) == ",".join(routes) and
            signature(header, "levers") == ",".join(f'"{p[-1]}"' for p in SWITCHES.values()),
            "Wrong ECO selector or switch table")


def check(data, header, name, start, count, refs, skip=0):
    text = signature(header, name)
    entries = re.findall(r"\{(\d+),(\d+),(\w+)\}", text)
    require(len(entries) == text.count("{") == count+skip, f"Wrong {name} length")
    for i, (depth, kind, operand) in enumerate(entries[skip:]):
        value = refs[operand] if operand.startswith("ECO_") else int(operand, 0)
        at = start + i*8
        require(node(data, at) == (int(depth), int(kind), value),
                f"Wrong {name} node {i} at {at:#x}")


def hero_ref(fixed):
    hero = Script(fixed, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    wrapper = hero.ptr(0x2e4+12)
    require(hero.ptr(hero.ptr(wrapper+4)+4) == 0x2e4 and hero.word(wrapper+4) == 0x1a22d0 and
            struct.unpack_from("<3I", fixed, hero.fields+16*16) == (515, 0, 0),
            "Wrong fixed hero or shared fade schema")
    return hero.word(wrapper+4)


def switch_ref(data, s, st, uid):
    sw = Script(data, SWITCHES[uid], 4, 22, 7)
    require(sw.table == 0x1b08c7 and sw.rule(2) == 0x1b09ff and
            [node(data, sw.rule(2)+8*i) for i in range(17, 20)] ==
            [(2, 4, 174), (3, 12, 28), (3, 12, 1)], f"Wrong switch #{uid} bit 28 write")
    matrix = s.ptr(s.ptr(st+12)+36)
    require(s.word(matrix) == 3 and struct.unpack_from("<9f", data, matrix+16) ==
            (0, -1, 0, 1, 0, 0, 0, 0, 1), f"Unexpected I5 gate basis at {st:#x}")
    return s.word(SWITCHES[uid][0]+12)


def verify(data, level, fixed_ref, header):
    _, table, bias = IMAGES[level]
    buffers = set()
    for profile in PROFILES:
        name, st, uid, family, model, suffix, bits, outer, inner, first, alt, lever = profile
        if name != level:
            continue
        actor = (st, uid, family, model, f"ECO_au_revoir_rayman_I{suffix}")
        s = Script(data, actor, 5, 28, 7)
        w, ptr = s.word, s.ptr
        m = mind(data, ptr, actor)
        ai = ptr(m+4)
        require(w(st+36) == bits and not w(m+8) and not w(ai+4) and ptr(ptr(ai)) == s.intel and
                s.table == table and all(ptr(ai+k) == table for k in (8, 12, 20)) and
                all(data[table+12*i+8] == n and not w(table+12*i+4)
                    for i, n in enumerate((1, 2, 1, 12, 2))), f"Wrong ECO mind #{uid}")
        if level in ("Boat01", "Boat02"):
            # WideRule.c: action entry stride 0x68, node/used/rule at 0x60..65.
            actions = ptr(ai+16)
            entries = ptr(actions)
            layout = (0x669c7, 0x669e3, 0x669ef) if level == "Boat01" else (0xc2ebb, 0xc2ed7, 0xc2ee3)
            require(ptr(s.intel+8) == table and data[s.intel+12] == 3 and
                    (ai, actions, entries) == layout and
                    data[actions+4:actions+7] == b"\x03\0\0" and
                    all(data.startswith(bytes(6), entries+i*104+96) for i in range(3)),
                    f"Wrong {level} #{uid} reinit or action table")
        link = switch_ref(data, s, st, lever) if lever else 0
        for i, kind in enumerate((5, 5, 7, 7, 9, 7, 7)):
            require(struct.unpack_from("<3I", data, s.fields+16*i) == (4*i, kind, 0),
                    f"Wrong #{uid} DSG{i} schema")
        for offset in (4, 8):
            buf = ptr(s.mem+offset)
            require(buf not in buffers and data.startswith(struct.pack(
                "<iiffIff", ROUTES[first][0], ROUTES[alt][0], inner, outer, link, 100, 100), buf),
                f"Wrong #{uid} DSG buffer")
            buffers.add(buf)
        refs = {f"ECO_I{i}": s.target(i) for i in range(2, 6)}
        refs["ECO_HERO"] = fixed_ref + bias
        for key, behavior, index, delta, count in RULES:
            start = s.rule(behavior, index)
            require(start == table+delta, f"Wrong I{behavior} r{index} at {start:#x}")
            check(data, header, key, start, count, refs)
        for rule, delta in enumerate(REQUESTS, 1):
            start = s.rule(4, rule)
            request = table+delta
            selector, literal = ROUTES[rule]
            skip = 0 if rule == 1 else 4
            require(start+8*(9-skip) == request and
                    data.startswith(literal.encode()+b"\0", ptr(request+8)),
                    f"Wrong I4 r{rule} literal/site")
            refs.update(ECO_KEY=selector, ECO_MAP=w(request+8))
            check(data, header, "dispatch", start, 12-skip, refs, skip)
        # I4 also contains a reposition, two unrelated exits and a kill.
        require([node(data, s.rule(4, i)+24) for i in range(9, 13)] ==
                [(3, 12, k) for k in (211, 220, 20, 0)], "Unreviewed I4 tail")
        targets = ", ".join(f"{ROUTES[r][0]} -> {ROUTES[r][1]} @{table+REQUESTS[r-1]:x}"
                            for r in (first, alt) if r)
        print(f"{level} #{uid}: {outer}/{inner} I3 -> I{5 if lever else 2} -> I4: {targets}")


def main():
    base = levels()
    header = Path(__file__).with_name("oso_eco_exit.h").read_text(encoding="ascii")
    runtime(header)
    hero = hero_ref(read_level(base, "Fix.sna"))
    for level, (digest, _, _) in IMAGES.items():
        name = f"{level}/{level}.sna"
        verify(read_level(base, name, {name: digest}), level, hero, header)


if __name__ == "__main__":
    main()
