"""Verify the guest start site offline: python -B -m view.bast_playback_profiles

Add --fixture PATH to feed the two verified retail node lists to the C fixture.
install() is for an explicitly selected disposable kit checkout only.
"""
import argparse
from pathlib import Path
import re
import struct
import subprocess


def install(checkout):
    """After director and water_school; install both sides together."""
    src = Path(checkout) / "Rayman2.exe/src"
    game, cond = src / "GAM/GameEng.c", src / "AI/Cond.c"
    edits = {}
    for path, anchor, hook in (
        (game, b'#include "../oso_director.h"', b'\n#include "../oso_bast_playback.h"'),
        (cond, b"        *p_lValue = MTH_M_bLess(xParam1, xParam2);", b"""
#if defined(OSO_BAST_PLAYBACK) && OSO_BAST_PLAYBACK == 1
        if (lIsFloat==E_vt_Float && M_GetSetParam_Type(&stParam2)==E_vt_Float &&
            xParam2==7.5f && M_GetTypeInterpret(oso_water_args)==E_ti_Function) {
            extern long oso_bast_playback_compare(void *,void *,void *,float,float,long);
            *p_lValue=oso_bast_playback_compare(p_SuperObjPerso,oso_water_args,p_stTree,
                                                xParam1,xParam2,*p_lValue);
        }
#endif"""),
    ):
        data = path.read_bytes()
        if b"oso_bast_playback" in data or data.count(anchor) != 1:
            raise ValueError(f"Duplicate install or ambiguous Bast playback anchor in {path}")
        if path == cond and data[:data.index(anchor)].count(
                b"AI_tdstNodeInterpret *oso_water_args=p_stTree;") != 1:
            raise ValueError("Expected the water_school comparison argument cursor")
        newline = b"\r\n" if b"\r\n" in data else b"\n"
        edits[path] = (b"#define OSO_BAST_PLAYBACK 1" + newline +
                       data.replace(anchor, anchor + hook.replace(b"\n", newline)))
    header = src / "oso_bast_playback.h"
    with header.open("xb") as out:
        out.write(Path(__file__).with_name(header.name).read_bytes())
    for path, data in edits.items():
        path.write_bytes(data)


def verify(base):
    from qa.grapple_script import read_level, require
    from qa.ski_profiles import Script, check, node

    name = "Bast_20/Bast_20.sna"
    data = read_level(base, name, {
        name: "a476a8818e6d6d049dd4b26df857283f03393ec5d3fcdd32110b24a2fb31a553"})
    switch = Script(data, (0x1ae55, 105, 32, 53, "OLP_switch_auto_intro"), 3, 10, 4)
    movie = Script(data, (0x19dcd, 102, 35, 50, "SDZ_THX_Sbire"), 9, 4147, 120)
    word, ptr = movie.word, movie.ptr
    for index, field in enumerate(((0, 7), (9, 0), (8, 0), (4, 5))):
        switch.field(index, *field)
    for field in ((2, 92, 9), (3, 96, 9), (14, 4141, 2), (49, 2384, 5)):
        movie.field(*field)
    for off in (4, 8):
        s, m = ptr(switch.mem + off), ptr(movie.mem + off)
        require(struct.unpack_from("<fiBB", data, s) == (7.5, 0, 1, 0), "Wrong #105 selector")
        require(ptr(m + 92) == ptr(0x1ae55 + 12) and word(m + 96) == 0x21515a0 and
                data[m + 4141] == 2 and word(m + 2384) == 1094, "Wrong #102 links/profile")

    # d1 false selects I2, NOT the similar I3 comparison with a counter.
    check(data, switch.rule(1), (1, 4, 341), (2, 12, 4), (1, 4, 174), (2, 12, 28),
          (2, 12, 0), (1, 0, 1), (2, 11, 1), (1, 0, 8),
          (2, 4, 69), (3, 28, switch.target(2)), (1, 0, 9), (2, 4, 69),
          (3, 28, switch.target(3)), (0, 8, 0))
    test, wait = switch.rule(2), movie.rule(6)
    check(data, test, (1, 0, 3), (2, 12, 1), (1, 0, 8), (2, 0, 0), (3, 1, 6),
          (4, 3, 3), (5, 0, 12), (4, 11, 0), (2, 0, 8), (3, 4, 174),
          (4, 12, 28), (4, 12, 1), (3, 5, 0), (4, 12, 500),
          (3, 0, 0), (4, 11, 2), (3, 0, 8), (4, 4, 139), (5, 0, 11),
          (2, 0, 9), (3, 4, 174), (4, 12, 28), (4, 12, 0), (0, 8, 0))
    check(data, wait, (1, 0, 0), (2, 2, 24), (3, 11, 2), (3, 1, 75), (4, 12, 28), (1, 0, 8))
    check(data, wait + 121*8, (3, 0, 0), (4, 1, 7), (5, 11, 14), (5, 13, 0), (3, 0, 8))
    for i, target in ((158, 4), (163, 2), (278, 8)):
        check(data, wait + (i-1)*8, (4, 4, 69), (5, 28, movie.target(target)))
    # I2r1's subsequent key write is outside the intercepted rule.
    check(data, movie.rule(2) + 15*8, (1, 4, 351), (2, 2, 12), (3, 23, 0x1b5ad8),
          (3, 11, 42), (2, 11, 49), (2, 12, 1))

    header = Path(__file__).with_name("oso_bast_playback.h").read_text(encoding="utf-8")
    rows = []
    for script, behavior, length in ((switch, 2, 23), (movie, 6, 281)):
        at = script.rule(behavior)
        require(data[script.table + 12*(behavior-1) + 8] == 1, "Unexpected rule count")
        digest = 2166136261
        for i in range(length+1):
            depth, kind, value = node(data, at + i*8)
            require((depth > 0 and kind != 8) if i < length else (depth, kind) == (0, 8),
                    f"Unexpected tree length at {at:#x}")
            rows.append(f"{depth} {kind} {value}\n")
            for part in (depth, kind, 0 if kind in (22, 23, 24, 28, 32) else value):
                digest = ((digest ^ part) * 16777619) & 0xffffffff
        require(re.search(rf"oso_bast_rule\(\w+,{length},0x{digest:08x}u\)", header),
                f"Wrong C signature for {at:#x}")
    return "".join(rows).encode("ascii")


if __name__ == "__main__":
    from qa.mask_profiles import levels

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture", type=Path)
    args = parser.parse_args()
    stream = verify(levels())
    if args.fixture:
        subprocess.run([str(args.fixture.resolve())], input=stream, check=True)
    print("PASS Bast_20 #105 I2r1 <7.5 -> bit 28 -> #102 I6r1 playback branch")
