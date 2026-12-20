"""Read installed PC scripts and exercise the host hook. MSVC x86, python -B -m world.plum_expiry_fixture."""
from pathlib import Path
import struct
import subprocess
import tempfile

from qa.grapple_script import ROOT, read_level, require
from qa.mask_profiles import DIGESTS, levels
from world.plum_expiry_install import splices
from world.plum_key_profiles import Script
from world.rolling_fixture import extract


FILES = {
    "Plum_00/Plum_00.sna": "1363dee58f7e9bc580c6707fef109c17800755e1c3f4d3690d7b062e0a0c8b78",
    "Plum_10/Plum_10.sna": DIGESTS["Plum_10"],
    "Plum_20/Plum_20.sna": "76ff369c7ac7d4c4f84f19ff8ea1474f18225f632f695a241f98320b2baf6a0d",
}
FIXED = ((0xee45, 64, 1, 0), (0x16b8d, 107, 2, 25), (0x19509, 119, 3, 60),
         (0x1cf39, 143, 4, 35), (0x24849, 203, 12, 50))
SOURCES = ((0x4cb1, 19, 1, 19), (0x5255, 20, 2, 16), (0x717d, 23, 4, 22),
           (0xa019, 28, 3, 30), (0x14421, 67, 1, 18), (0x14675, 68, 3, 25),
           (0x155b1, 73, 4, 18))


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def verify(data, first):
    family, model, gen = (10, 10, 18) if first else (14, 15, 23)
    fixed = ((0x1c70d, 122, 1, 0),) if first else FIXED
    sources = SOURCES if first else ((0x7f3d, 33, 3, 25),)
    require(data.count(b"BNT_ThePrune_I") == len(fixed) and
            data.count(b"VCT_GenPrune_I") == len(sources), "Unprofiled instance")
    for st, uid, index, limit in fixed:
        name = ("ALG" if uid == 203 else "YAL") + f"_BNT_ThePrune_I{index}"
        s = Script(data, (st, uid, family, model, name))
        require(s.brain == (0x178d87 if first else 0x1950f7), "Wrong fruit model")
        for field in ((12, 140, 0, 0), (13, 40, 5, 2000), (14, 44, 5, 3500),
                      (15, 48, 7, bits(limit)), (21, 80, 5, 0), (29, 112, 5, 0)):
            s.field(34, 143, *field)
    p, w = s.ptr, s.word
    for st, uid, index, limit in sources:
        name = ("YAN" if uid <= 33 else "YAL") + f"_VCT_GenPrune_I{index}"
        g = Script(data, (st, uid, family, gen, name))
        g.field(13, 59, 1, 57, 0, 0)
        g.field(13, 59, 2, 0, 7, bits(limit))
        spawn = g.rule(p(p(g.brain)), 2, 0x18530b if first else 0x1a28df)
        obj, cast = p(spawn+68*8), w(spawn+73*8)
        template = p(obj+4)
        require(data.startswith(b"ALW_Prune\0", template+80) and not w(template+12)
                and (w(template), w(template+4)) == (family, model)
                and p(p(p(obj+12))) == s.brain and cast == w(s.mind), "Wrong F66 template/model")
        g.check(spawn, 65, (2, 2, 11), (3, 11, 9), (3, 3, 66), (4, 23, w(spawn+68*8)), (4, 11, 8))
        for at, target, source in ((70, 12, 1), (77, 15, 2)):
            g.check(spawn, at, (2, 2, 11), (3, 2, 12), (4, 2, 25), (5, 35, cast),
                    (5, 11, 9), (4, 11, target), (3, 11, source))
        mem = p(p(p(obj+12))+12)
        for off in (4, 8):
            buf = p(mem+off)
            require(not data[buf+140] and struct.unpack_from("<3I", data, buf+40) == (2000, 5000, 0),
                    "Wrong ALW defaults")

    rt = p(p(s.brain+4))
    require(rt == (0x17a89f if first else 0x196c0f) and w(p(s.brain+4)+4) == 8, "Wrong reflex")
    arm, fade = (0x17d70b, 0x17bc2b) if first else (0x199a7b, 0x197f9b)
    arm_ref, fade_ref = s.macro(21, 18, arm), s.macro(21, 2, fade)
    ray = 0x1a22d8 if first else 0x1a22d0
    s.check(arm, 4, (4, 3, 3), (5, 23, ray), (4, 11, 15))
    s.check(arm, 19, (3, 12, 650), (2, 2, 11), (3, 11, 21), (3, 3, 60), (0, 8, 0))
    s.check(fade, 31, (6, 23, ray), (6, 1, 104), (7, 0, 11))
    s.check(fade, 37, (7, 23, ray), (7, 11, 10), (6, 12, 1), (4, 4, 139), (5, 0, 11), (0, 8, 0))
    for phase, (count, rule) in enumerate(((4, 2), (6, 3), (3, 2), (2, 1), (4, 2)), 4):
        c = rt+12*(phase-1)
        require(data[c+8] == count and not w(c+4), "Wrong caller")
        s.check(p(p(c)), 0, (1, 39, arm_ref))
        s.check(p(p(c)+4*(rule-1)), int(phase == 7), (1, 0, 0), (2, 11, 12), (1, 0, 8),
                (2, 39, fade_ref), (0, 8, 0))
    # Feed the actual decoded PC nodes to the C adapter. Rebase only Ray.
    result = data[arm:arm+24*8] + data[fade:fade+43*8]
    for i in (5, 24+31, 24+37):
        struct.pack_into("<I", result, i*8, 0)
    return result


def run(work):
    root = levels()
    hero = Script(read_level(root, "Fix.sna"), (0x2e4, 1, 0, 0, "Rayman"))
    require(hero.obj == 0x1a22d0, "Wrong fixed hero")
    a, b, last = (read_level(root, f, FILES) for f in FILES)
    require(b"BNT_ThePrune" not in last and b"VCT_GenPrune" not in last, "Check Plum_20")
    trees = verify(a, True)
    require(trees == verify(b, False), "Different expiry programs")
    (work/"nodes.bin").write_bytes(trees)
    print("PASS installed Plum_00/10: 6 fixed, 8 generator instances, both reset macros; Plum_20 absent",
          flush=True)

    src = ROOT/"patched/Rayman2.exe/src"
    header = src/"oso_plum_expiry.h"
    edits = {} if header.exists() else splices(src)
    for name in ("AI/Intell.c", "GAM/GameEng.c", header.name):
        path = src/name
        out = work/name
        out.parent.mkdir(exist_ok=True)
        out.write_bytes(edits[path] if path in edits else path.read_bytes())
    require((work/header.name).read_bytes() == Path(__file__).with_name(header.name).read_bytes()
            and (work/"GAM/GameEng.c").read_bytes().count(b'#include "../oso_plum_expiry.h"') == 1
            and (work/"AI/Intell.c").read_bytes().count(b"#define OSO_PLUM_EXPIRY") == 1, "Stale hooks")
    try:
        splices(work)
    except ValueError:
        pass
    else:
        raise AssertionError("Double installation")
    extract(work, work/"macro.inc", [("AI/Intell.c", "fn_p_stEvalMacro")])
    extract(src, work/"time.inc", [("AI/Function.c", "fn_p_stTimeFunction")])
    extract(src, work/"helpers.inc", (
        ("oso_entities.h", "oso_std"),
        ("oso_director.h", "oso_campaign_live"),
        ("oso_morb_change.h", "oso_morb_hero"),
        ("oso_direct_teleport.h", "oso_direct_drivers oso_direct_connection"),
        ("oso_life.h", "oso_live_support"),
        ("oso_mushroom.h", "oso_mushroom_table oso_mushroom_mind"),
        ("oso_bast_barrel.h", "oso_bast_fields"),
    ))
    subprocess.run(["cl", "/nologo", "/TC", "/std:c11", "/W3", "/WX", "/D_CRT_SECURE_NO_WARNINGS",
                    "/DRAYMAN2_REGRESS", "/DRAYMAN2_STANDALONE", "/DNO_STRICT", "/Dinline=__inline",
                    "/I", work, "/I", src, "/I", src.parent/"include", Path(__file__).with_name("test_plum_expiry.c"),
                    "/Fe:expiry.exe"], cwd=work, check=True, timeout=60)
    subprocess.run([work/"expiry.exe"], cwd=work, check=True, timeout=30)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        run(Path(tmp))
