"""PC wind inventory: python -B -m world.vent_profiles [--fixture] (MSVC x86)."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

import install as kit
from qa.first_cage import cage_readers
from qa.mask_profiles import levels, require
from qa.ski_profiles import Script as Fixed, check, node
from world.lum_inventory import MANIFEST, Script, actors, images
from world.rolling_fixture import extract, installed_source
from world.vent_install import install


FANS = (24, 26, 27, 33, 38, 39, 40, 41)
MAPS = {"Helic_10": (16, 21, 2, (23, 33, 38)), "Helic_20": (14, 16, 2, (17,)),
        "Learn_60": (15, 19, 3, FANS)}
SITE = {"init": (1, 1, 74, 0x4dd6e5b0), "next": (1, 2, 3, 0x6a8ddc53),
        "enter": (2, 1, 47, 0x3bd42546), "leave": (6, 1, 20, 0xbc6583bb),
        "apply": (6, 2, 123, 0x0908943e)}
GATE = {"boot": (1, 1, 12, 0xabd234a0), "gate": (2, 1, 56, 0x1d89ab64)}
CROSS = {"horizontal": (5, 1, 166, 0x19333637)}
CROSS_CONFIG = {
    ("Helic_10", 23): ("JEZ_GenWind_Mod_01", 99, (5, 1, 0, 0, 50)),
    ("Helic_10", 33): ("JEZ_GenWind_Mod_03", 80, (9, 1, 0, 0, 50)),
    ("Helic_10", 38): ("JEZ_GenWind_transition", 99, (7, 1, 0, 0, 50)),
    ("Helic_20", 17): ("JEZ_GenWind_Mod_01", 99, (18, 0, -1, 0, 90)),
}


def fixed(d):
    s = Fixed(d, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    w, p = cage_readers(d)
    require(w(0x2e4+12) == 0x21515a0 and w(p(0x2e4+12)+4)+8 == 0x1a22d8,
            "Wrong PC Rayman SuperObject/PersoRef")
    for i, offset, kind in ((1, 521, 0), (9, 519, 2), (14, 516, 0), (16, 515, 0),
                            (21, 64, 7), (46, 509, 0)):
        require(struct.unpack_from("<4I", d, s.fields+16*i) == (offset, kind, 0, 4), "Hero schema")
    check(d, 0x6c6469, (2, 1, 45), (3, 14, 0x199114), (1, 0, 8))
    for at in (0x6c63c5, 0x6b48a5):
        check(d, at, (3, 2, 11), (4, 11, 9), (4, 12, 15))
    require(s.rule(5) == 0x6b43c5, "Unexpected I5")
    check(d, 0x6b491d, (2, 1, 46), (3, 14, 0x199114), (1, 0, 8),
          (2, 2, 11), (3, 11, 46), (3, 12, 1))
    check(d, 0x6b45ad, (2, 1, 44), (3, 14, 0x199114), (1, 0, 8),
          (2, 0, 0), (3, 11, 16), (2, 0, 8), (3, 0, 1), (4, 11, 1),
          (3, 0, 8), (4, 0, 0), (5, 11, 46))
    check(d, 0x6b46bd, (5, 2, 11), (6, 11, 9), (6, 12, 13), (5, 4, 88),
          (6, 12, 1), (5, 4, 71), (6, 28, s.target(3)))
    check(d, 0x6b476d, (2, 2, 11), (3, 11, 21), (3, 2, 15), (4, 9, 2))
    check(d, 0x6b48bd, (3, 4, 274), (4, 16, 0), (5, 13, 0x41a00000), (5, 13, 0x41a00000),
          (5, 13, 0x40800000), (3, 4, 263), (4, 3, 36), (5, 11, 21),
          (5, 13, 0x3dcccccd), (5, 13, 0x40800000), (5, 13, 0x41c80000))
    print("PASS Fix Jump edge, helicopter d9=15, d14 boolean, I5 speed limit and gravity selector")
    return [node(d, 0x6b48a5+8*i) for i in range(14)] + [(0, 8, 0)]


def rules(s, specs):
    table = s.w(s.p(s.model))
    count = s.w(s.p(s.model)+4)
    require(count == (2 if specs is GATE else 8) and not s.w(s.model+4) and not s.w(s.model+12),
            "Unexpected reflex, macro or table")
    result = {}
    for name, (phase, rule, size, expected) in specs.items():
        c = s.table+12*(phase-1)
        require(not s.w(c+4) and s.data[c+8] == (2 if count == 8 and phase in (1, 6) else 1),
                "Unexpected rule count or schedule")
        start = s.rule(phase, rule)
        sig = 2166136261
        rows = []
        for i in range(size):
            h, t, arg = node(s.data, start+8*i)
            if t == 28:
                require(arg in range(table, table+12*count, 12), "Foreign behavior")
                arg = (arg-table)//12+1
            elif t == 23:
                require(arg == 0x1a22d8, "Not fixed Rayman")
                arg = 1
            elif t == 30:
                arg = 0
            rows.append((h, t, arg))
            for value in rows[-1]:
                sig = ((sig ^ value)*16777619) & 0xffffffff
        require(sig == expected and rows[-1] == (0, 8, 0), f"Unexpected {name} tree at {start:#x}")
        result[name] = rows
    return result


def reaction(d, a, s):
    p, w = s.p, s.w
    wrapper = p(a.std+12)
    m = p(p(p(wrapper+4)+12))
    ai = p(m+4)
    actions = p(ai+16)
    require(w(wrapper) == 2 and not w(m+8) and w(ai) == w(m) and not w(ai+4)
            and p(ai+8) == s.table and p(p(m+12)) == s.model+8
            and w(actions) and w(actions+4) == 3, "Unexpected PC intelligence or resume table")
    flags = {16: 0x2000, 21: 0, 20: 0xa000, 19: 0x8a000}
    require(w(a.std+36) == flags[a.model] and
            d[a.std+51] == (50 if a.model == 19 else 70), "Unexpected AI distance flags")


def geometry(d, a):
    w, p = cage_readers(d)
    wrapper = p(a.std+12)
    zdd = p(p(p(wrapper+4)+20))
    shape = p(p(zdd)+4)
    boxes = p(p(shape+20))
    require(w(wrapper) == 2 and w(wrapper+28) == 0x7a701d0 and w(zdd+8) == 1 and
            w(shape+44) == 0x10002 and w(p(shape+16)) & 65535 == 8 and
            w(boxes+4) & 65535 == 1 and w(p(boxes)) == 0x10000, "Expected single indexed ZDD1")
    matrix = struct.unpack_from("<12f", d, p(wrapper+36)+4)
    require(matrix[3:] == (1, 0, 0, 0, 1, 0, 0, 0, 1), "Rotated fan")
    return matrix[:3], struct.unpack_from("<3f", d, p(shape)), struct.unpack_from("<3f", d, p(shape)+12)


def verify(work=None):
    census, manifest, sites, volumes, other = [], [], {}, [], []
    cross = []
    for level, d, digest in images(levels()):
        manifest.append(f"{level}:{digest}\n")
        if level == "Fix":
            sites["hover"] = fixed(d)
            continue
        roster, labels = actors(d)
        fans = [a for a in roster if labels[a.model] == "SUN_GenWind_Mod"]
        ctrl = [a for a in roster if labels[a.model] == "OLP_Vent_Vertical"]
        other.extend((level, a.uid) for a in roster if labels[a.model] == "SDZ_Wind")
        require(bool(ctrl) == (level == "Learn_60"), "Unexpected vertical controller")
        if not fans:
            continue
        census.append(level)
        family, model, mode, ids = MAPS[level]
        require(tuple(a.uid for a in fans) == ids, f"Unexpected {level} generator list")
        print(level, digest, "mode", mode, ids)
        if ctrl:
            a, = ctrl
            s = Script(d, a)
            reaction(d, a, s)
            require((a.uid, a.family, a.model, a.name) == (25, 16, 20, "OLP_Vent_Vertical_I3")
                    and s.fields == [(0, 18, 0), (104, 2, 0)] and s.size == 105 and
                    struct.unpack_from("<10I", d, s.buf) == (9, 8, *(s.w(f.std+12) for f in fans))
                    and s.rule(2) == 0x901df, "Incorrect gate links")
            sites.update(rules(s, GATE))
        for i, a in enumerate(fans):
            s = Script(d, a)
            offsets = [98, 97, 0, 4, 16, 20, 24, 96, 28, 40, 52, *range(64, 96, 4)]
            types = [2, 2, 7, 11, 7, 9, 9, 2, 11, 11, 11] + [7]*8
            require((a.family, a.model) == (family, model) and s.size == 99 and
                    s.fields == [(o, t, 0) for o, t in zip(offsets, types)] and
                    s.w(s.buf+20) == s.w(s.buf+24) == 0x21515a0 and d[s.buf+98] == mode,
                    f"Unexpected generator {a}")
            tree = rules(s, SITE)
            origin, lo, hi = geometry(d, a)
            reaction(d, a, s)
            if mode == 2:
                name, percent, config = CROSS_CONFIG[level, a.uid]
                require(a.name == name and d[s.buf+97] == percent and
                        struct.unpack_from("<5f", d, s.buf) == config, "Mode 2 wind config")
                sites.update(rules(s, CROSS))
                body = sites["horizontal"]
                require([i for i, (_, t, _) in enumerate(body) if t == 23] == [8, 16, 21, 26] and
                        [v for _, t, v in body if t == 4] ==
                        [277, 276, 275, 260, 260]*2 + [88, 69], "Unexpected I5 writes")
                check(d, s.rule(5), (1, 0, 0), (2, 1, 10), (3, 0, 11), (3, 12, 1), (3, 11, 5),
                      (1, 0, 8), (2, 0, 1), (3, 2, 24), (4, 23, 0x1a22d8), (4, 1, 27))
                check(d, s.rule(5)+8*160, (1, 0, 9), (2, 4, 88), (3, 12, 1), (2, 4, 69))
                cross.append((*origin, *lo, *hi, *config, percent))
                print(a.uid, name, "I2/I5", hex(s.rule(2)), hex(s.rule(5)), config, percent)
                continue
            sites.update(tree)
            speed, x, y, z, angle = struct.unpack_from("<5f", d, s.buf)
            dims = tuple(round(b-c, 3) for b, c in zip(hi, lo))
            percent = d[s.buf+97]
            require(a.name == f"OLP_Vent_{i+1}" and (speed, x, y, z, angle) == (1.5 if not i else 1, 0, 0, 1, 90)
                    and dims == (15, 15, (29, 48, 30, 32, 42, 44, 20, 45)[i])
                    and percent == (43, 40, 40, 42, 45, 40, 42, 48)[i] and
                    s.rule(2) == 0x8e4eb and s.rule(6, 2) == 0x8f6fb, a.name)
            volumes.append((*origin, *lo, *hi, speed, percent))
            print(a.name, "ZDD1", *(tuple(round(b+c, 4) for b, c in zip(origin, v)) for v in (lo, hi)),
                  "speed", speed, "cut", round(dims[2]*percent/100, 4))
    require(census == list(MAPS) and other == [("Boat02", i) for i in (38, 39, 40, 42, 43, 44, 45)],
            "Wind census changed")
    require(hashlib.sha256("".join(manifest).encode()).hexdigest() == MANIFEST, "Unknown PC images")
    print("PASS", len(manifest), "retail images", MANIFEST, "Boat02 SDZ_Wind distinct")
    if work:
        # Only transient normalized samples, no packaged level data.
        with (work / "vent_nodes.inc").open("w") as out:
            for name, rows in sites.items():
                print("static Node %s[]={" % name, file=out)
                for h, t, v in rows:
                    print("{{0x%08xu},0,%d,%d}," % (v, h, t), file=out)
                print("};", file=out)
            print("static const float boxes[8][11]={", file=out)
            for row in volumes:
                print("{" + ",".join(repr(float(v))+"f" for v in row) + "},", file=out)
            print("};", file=out)
            print("static const float cross_boxes[4][15]={", file=out)
            for row in cross:
                print("{" + ",".join(repr(float(v))+"f" for v in row) + "},", file=out)
            print("};", file=out)


def fixture(work, src=None):
    work = work.resolve()
    if src is None:
        src = installed_source(work)
    verify(work)
    root = kit.KIT
    inc = root / "patched/Rayman2.exe/include"
    pc = inc.parent / "src"
    try:
        install(src)
    except ValueError:
        pass
    else:
        raise AssertionError("duplicate vent adapter accepted")
    for path, markers in (
        (pc / "AI/AI_Proto.c", ("fn_bDoIntelligencePerso(", "return fn_bIntelligenceEngine(")),
        (src / "GAM/GameEng.c", ("oso_native_step(hCharacter);", "oso_cask_react(hCharacter);",
                                 "oso_near_player(hSuperObj,", "oso_actor_tick(hMainChar);", "oso_vent_begin();",
                                 "fn_vTreatDynamicHierarchy(", "oso_vent_end();")),
        (src / "GAM/ia_dnm.c", ("if (!fn_b3dDataCanComputeBrain(", "oso_vent_stage(p_stSuperObj,1)",
                                "fn_bDoReflexPerso(", "fn_bDoIntelligencePerso(", "oso_vent_stage(p_stSuperObj,2)",
                                "DNM_fn_vChangeIdCard(", "oso_vent_stage(p_stSuperObj,3)",
                                "g_a_pfnDynamicFunction[", "oso_vent_stage(p_stSuperObj,4)")),
        (src / "AI/Intell.c", ("ucIndTabAction = fn_ucIsRuleInActionTable(", "oso_routed=oso_vent_rule(",
                               "if (oso_routed<0)", "p_stTree=oso_collapse_rule(")),
        (src / "MEC/MECBase.c", ("MEC_RT_fn_vGravitySpeed(p_stDynamic,", "== MTH_C_ONE)",
                                "float beforeZ=oso_vent_tracing", "MEC_RT_fn_vAddStream(p_stDynamic,",
                                "oso_vent_added(p_stDynamic,beforeZ);", "MEC_RT_fn_vSpeedLimit(p_stDynamic,",
                                "MEC_RT_fn_vComputeSpeed(p_stDynamic,", "MTH3D_M_vNullVector(DNM_M_pDynamicsGetStreamSpeed(")),
    ):
        code = path.read_text()
        start = 0
        for marker in markers:
            start = code.index(marker, start) + len(marker)
    print("PASS installed brain/rule/dispatch ordering and priority-one MEC path")
    for file, macro, funcs in (("Func", "FN", {7: "DistanceFunction", 51: "LocalToGlobal",
                                                177: "Code4LitDimensionZDx"}),
                                ("Proc", "PR", {250: "MechanicOption", 260: "MechanicOption",
                                                275: "MechanicRealParameter", 276: "MechanicVectorParameter",
                                                277: "MechanicRealParameter"})):
        code = (pc / f"AI/Conv{file}.c").read_text()
        entries = re.findall(r"AI_M_"+macro+r"\((\w+), (\d)\)", code)
        for i, name in funcs.items():
            require(entries[i][0].endswith(name) and entries[i][1] == "1", f"Unexpected {file}{i}")
    extract(src, work / "vent_helpers.inc", (
        ("oso_mushroom.h", "oso_mushroom_table oso_mushroom_mind oso_mushroom_private oso_mushroom_live"),
        ("oso_bast_barrel.h", "oso_bast_fields"), ("oso_director.h", "oso_campaign_live"),
        ("oso_morb_change.h", "oso_morb_hero"),
        ("oso_ly_rescue.h", "oso_ly_find"), ("GAM/Always.c", "oso_vent_clone oso_vent_sample"),
        ("oso_direct_teleport.h", "oso_direct_drivers oso_direct_connection"),
    ))
    extract(pc, work / "vent_math.inc", (
        ("AI/AITools.c", "fn_ucAreThereFloatIfYesConvertThem fn_ucIsThereFloatIfYesConvertItToInteger"),
    ))
    op = (src / "AI/Operator.c").read_text()
    start = op.index("#define AI_MTH_M_lAdd(A,B) ( (A)+(B) )")
    macros = op[start:op.index("\n#include", start)].replace("#endif /* LINUX */", "")
    start = op.index("#define M_Operator_Arith")
    macros += "\n" + op[start:op.index("void fn_vOperator", start)]
    with (work / "vent_math.inc").open("a") as out:
        print(macros, file=out)
    extract(src, work / "vent_native.inc", (
        ("AI/DsgMem.c", "fn_ucGetDsgVar0To255 fn_ucGetDsgVarBoolean fn_ucGetDsgVarPerso "
                        "fn_ucGetDsgVarFloat fn_ucGetDsgVarVector fn_ucSetDsgVarBoolean "
                        "fn_ucSetDsgVarFloat fn_ucSetDsgVarVector"),
        ("AI/Intell.c", "fn_p_stSwapNextParameter fn_p_stEvalDsgVarRef fn_p_stEvalConstant "
                        "fn_p_stEvalVector fn_p_stEvalReal fn_p_stEvalPersoRef fn_p_stSkipThisArgument "
                        "fn_vSetProcedureActionReturn fn_ucGetProcedureActionReturn fn_p_stEvalProcedure "
                        "fn_ucIsThereAnotherCommand fn_ucGetActionReturn oso_mushroom_eval "
                        "fn_p_stIntelligenceEvalTreeEngine"),
        ("AI/Function.c", "fn_p_stMathTernarReal fn_p_stLocalToGlobal fn_p_stGlobalToLocal fn_p_stMathAbsoluteValue"),
        ("AI/Keyword.c", "fn_p_stSkipThenElseParameter fn_p_stIfKeyWord fn_p_stElseKeyWord"),
        ("AI/Cond.c", "fn_p_stComparisonCondition fn_p_stZDDCondition fn_p_stBooleanCondition "
                      "oso_g20_supported fn_p_stReportOnSurfaceCondition"),
        ("AI/Operator.c", "fn_vGetUltraOperatorPerso fn_vSetUltraOperatorPerso fn_p_stOperatorGetPerso "
                          "fn_p_stDotOperator fn_p_stUltraOperator fn_p_stVectorDotOperator fn_p_stVectorOperator "
                          "fn_p_stScalarOperator fn_p_stArrayOperator fn_vOperatorSetDsgVar "
                          "fn_vGetFieldOrDsgVarForAffectOperator fn_vSetFieldOrDsgVarForAffectOperator "
                          "fn_vSetVectorComponentForAffectOperator fn_vBuildVectorForAffectOperator fn_p_stAffectOperator"),
        ("AI/Procedur.c", "fn_p_stSkipLoop fn_p_stLoopKeyWord fn_p_stEndLoopKeyWord "
                          "fn_p_SetMechanicOption fn_p_SetMechanicRealParameter fn_p_SetMechanicVectorParameter"),
    ))
    with (work / "vent_mec.inc").open("w") as out:
        for file, functions in (("MECTools", ("ComputeStream", "ComputeSpeed", "ComputeInertiaTranslation")),
                                ("MECOpt", ("GravitySpeed", "AddStream", "SpeedLimit"))):
            mec = (pc / f"MEC/{file}.c").read_text()
            for fn in functions:
                start = mec.index("void __cdecl MEC_fn_v"+fn)
                print(mec[start:mec.index("\n}", start)+2], file=out)
    subprocess.run(["cl", "/nologo", "/TC", "/std:c11", "/W3", "/we4013", "/D_CRT_SECURE_NO_WARNINGS", "/DRAYMAN2_REGRESS",
                    "/DRAYMAN2_STANDALONE", "/DNO_STRICT", "/Dinline=__inline",
                    "/I", work, "/I", src, "/I", inc, Path(__file__).with_name("test_vent.c"),
                    "/Fe:vent.exe"], cwd=work, check=True)
    def run(log):
        return subprocess.check_output([work / "vent.exe"], cwd=work, timeout=30,
                                       env=dict(os.environ, OSO_VENT_LOG=str(log)))

    log = work / "receipt.log"
    (work / "fixture").mkdir()
    baseline = run("")
    print("\n".join(baseline.decode().splitlines()))
    require(not log.exists() and run(log) == baseline and run(work) == baseline,
            "Logging changed native fixture or failed open")
    grants, adds, events = {}, [], set()
    for line in log.read_text().splitlines():
        version, tick, frame, event, *r = line.split()
        require(version == "V2" and int(tick) == int(frame)+7, "Wrong vent clock")
        events.add(event)
        if event == "schedule":
            continue
        if event == "hero":
            require(len(r) == 8 and int(r[0]) in (2, 3, 4), "Wrong hero snapshot")
            continue
        uid, seat, serial, lease, owner, socket = map(int, r[:6])
        identity = uid, seat, lease, owner, socket
        if event == "grant":
            require(serial == len(grants)+1 and seat == lease == owner and socket, "Unbound grant")
            grants[serial] = identity, []
        if serial:
            who, history = grants[serial]
            require(who == identity, "Cross-recipient receipt")
            history.append(event)
            if event == "add":
                require(who == (24, 2, 2, 2, 8) and history == ["grant", "think", "thought", "dispatch", "add"]
                        and abs(float(r[-1])-.025) < .00001, "Unmatched native stream")
                adds.append(serial)
    require(len(adds) == 180 and all(grants[n][1][-1] == "returned" for n in adds)
            and {"reset", "lost-connection", "lost-zdd", "lost-d9", "changed-source", "order", "expired",
                 "identity", "gate-open", "gate-fallback", "d9", "prior-stream", "f7", "zdd",
                 "closed", "far", "inactive", "source", "no-add", "rule-context"} <= events,
            "Incomplete native receipt")
    print("PASS passive receipt: disabled/enabled/open failure, 180 matched MEC adds, identity and rejection causes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture", action="store_true")
    if parser.parse_args().fixture:
        with tempfile.TemporaryDirectory() as temp:
            fixture(Path(temp))
    else:
        verify()
