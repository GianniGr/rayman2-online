"""P68: prepare passive splices in memory, or summarize one OSO_GUIDE_WATCH file.

python -B -m qa.guide_watch check patched
python -B -m qa.guide_watch install DISPOSABLE_CHECKOUT
python -B -m qa.guide_watch read guide.log [--offset 650 730]
"""
import argparse
from collections import Counter
import json
import math
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
HEADER = "oso_guide_watch.h"
STAGE = "extern void oso_guide_watch_stage(void *,const char *);"
AI = "extern void oso_guide_watch_ai(void *,void *,int,int);"
PATH = ("extern void oso_guide_watch_path(void *,void *,const char *,long,long,"
        "const void *,const void *,const void *,const void *);")


def path(event, depth="0", detail="0", move="NULL", safe="NULL", ground="NULL", wall="NULL"):
    return (f'oso_guide_watch_path(hSupObj,p_stDynamic,"{event}",{depth},{detail},'
            f'{move},{safe},{ground},{wall});')


def stage(event):
    return f'oso_guide_watch_stage(p_stSuperObj,"{event}");'


# Insert only at complete, unique native statement boundaries. In particular,
# don't split the unbraced if/else chains which select mechanics managers.
SPLICES = {
    "GAM/GameEng.c": [
        ("before", "void fn_vEngine(void)", '#include "../oso_guide_watch.h"'),
        ("before", "        fn_vTreatDynamicHierarchyOfPlatForms(gp_stDynamicWorld);",
         "oso_guide_watch_begin();"),
        ("before", "        oso_life_tick();", "oso_guide_watch_end();"),
    ],
    "GAM/ia_dnm.c": [
        ("before", "void __cdecl fn_vMakeCharacterThink(HIE_tdstSuperObject *p_stSuperObj)", STAGE),
        ("after", "    ulCurrentBits = fn_ulStandardGameGetCustomBits(hStdGame);", stage("react")),
        ("before", "            fn_vMakeCharacterThink(p_stSuperObj);", stage("think")),
        ("after", "            fn_vMakeCharacterThink(p_stSuperObj);", stage("thought")),
        ("before", "            fn_vMakeCharacterMechanicallyReact(p_stSuperObj);", stage("mec")),
        ("before", "        g_a_pfnDynamicFunction[DNM_fn_eIdentityCardGetType(h_IdentityCard)]",
         stage("dispatch")),
        ("after", "        fn_vDynamSetUsedMechanics(h_Dynam, DNM_fn_eIdentityCardGetType(h_IdentityCard));",
         stage("returned")),
    ],
    "AI/Intell.c": [
        ("before", "AI_tdstNodeInterpret *__cdecl fn_p_stEvalCondition(", AI),
        ("after", "    OSO_OBSERVE(oso_conditions,eCondId,lValue!=FALSE);",
         "if (eCondId==eCond_CollisionWP || eCondId==eCond_CollideWithGround || "
         "eCondId==eCond_IsTimeElapsed || eCondId==eCond_CollideWithNothing || "
         "eCondId==eCond_IsInComport) oso_guide_watch_ai(p_SuperObjPerso,p_stTree,eCondId,lValue!=FALSE);"),
        ("after", "    OSO_OBSERVE(oso_functions,eFuncId,-1);",
         "if (eFuncId==eFunc_GetTime) oso_guide_watch_ai(p_SuperObjPerso,p_stTree,eFuncId,-1);"),
        ("before", "        {\n            int oso_routed = 0;\n"
         "            if (!cNRule && !g_ucIsInMacro && ucIndTabAction>=ucTableNbEntries)",
         "oso_guide_watch_ai(p_SuperObjPerso,p_stTree,-1,ucIndTabAction<ucTableNbEntries);"),
    ],
    "MEC/MECBase.c": [
        ("before", "void MEC_fn_vBaseManager(DNM_tdstDynamics *p_stDynamic,", PATH),
        ("before", "    if (DNM_M_bDynamicsIsDontUseNewMechanic(p_stDynamic) ||\n"
         "        MTH_M_bEqualZero(MEC_g_xBaseCoeff))", path("base")),
        ("before", "    if (DNM_M_bDynamicsIsDontUseNewMechanic(p_stDynamic) ||\n"
         "        MTH_M_bEqualZero(MEC_g_xWalkCoeff))", path("walk")),
        ("after", "        !DNM_M_bDynamicsIsChangeScale(p_stDynamic))\n    {", path("nomove")),
        ("before", "    MTH3D_M_vDivScalarVector(DNM_M_pDynamicsGetAddTranslation(p_stDynamic),",
         path("delta", move="DNM_M_p_stDynamicsGetSpeedAnim(p_stDynamic)")),
        ("after", "    bNeedToCollide = (ACP_tdxBool)MEC_RT_fn_bDynamicsNeedCollide(p_stDynamic);",
         path("proposed", detail="bNeedToCollide")),
        ("before", "            if (DNM_M_bDynamicsIsOnGround(p_stDynamic))\n"
         "                MEC_RT_fn_vGroundGuess(p_stDynamic, xDT);",
         path("deferred", detail="DNM_M_cDynamicsGetCollideCounter(p_stDynamic)")),
        ("before", "    MEC_RT_fn_vPositionLimit(p_stDynamic, &stStablePreviousPosition);", path("resolved")),
    ],
    "MEC/MECBhv.c": [
        ("before", "void __cdecl MEC_fn_vGroundObstacleManagement ( DNM_tdstDynamics *p_stDynamic, "
         "HIE_tdstSuperObject *hSupObj, MTH_tdxReal xDT )", PATH),
        ("after", "\tg_lCallCounter++;\n\tif (g_lCallCounter>5)\n\t{\n"
         "\t\tDNM_M_vDynamicsSetForceSafeWalk (p_stDynamic,TRUE);",
         path("limit", "g_lCallCounter", move="&stMove", safe="p_stPreviousTranslation")),
        ("before", "\tif (DNM_M_bDynamicsIsMechanicChange(p_stDynamic) && !g_lCallCounter)",
         path("attempt", "g_lCallCounter+1", move="&stMove", safe="p_stPreviousTranslation")),
        ("after", "\t\tMEC_fn_vBaseObstacleManagement ( p_stDynamic, hSupObj, xDT );",
         path("vertical", "g_lCallCounter", move="&stNormalMove")),
        ("after", "\t\tMEC_fn_vReportCollision (p_stDynamic,hSupObj,lObstacle,g_a_stObstacle,lObstacleCounter);",
         path("contacts", "g_lCallCounter", "lObstacle", "&stTangentMove", "p_stDownTranslation",
              "p_stGroundObstacle", "p_stWallObstacle")),
        ("before", "\t\tif (DNM_M_bDynamicsIsCanFall(p_stDynamic) && DNM_M_bDynamicsIsNeverFall(p_stDynamic) "
         "&& !p_stWallObstacle)", path("tests", "g_lCallCounter",
                                     "!!bStep+2*!!bWallCheck+4*!!p_stMobileObstacle+8*!!bFirstGround"
                                     "+16*!!g_bHighSpeed+32*!!DNM_M_bDynamicsIsCanFall(p_stDynamic)"
                                     "+64*!!DNM_M_bDynamicsIsNeverFall(p_stDynamic)")),
        ("after", "\t\t\t\tMTH3D_M_vAddVector (&stVector, p_stDownTranslation, "
         "DNM_M_xObstacleGetTranslation (p_stGroundObstacle));\n"
         "\t\t\t\tPOS_fn_vSetTranslationVector ( hCurrentMatrix, &stVector );",
         path("floor", "g_lCallCounter", move="&stTangentMove")),
        ("before", "\t\t\t\t\tMTH3D_M_vCopyVector (&stGroundNormal, DNM_M_p_stObstacleGetNorm(p_stGroundObstacle));",
         path("mobile", "g_lCallCounter", move="&stMove")),
        ("before", "\t\t\t\t\t\tbOk = MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, "
         "lObstacle-lObstacle2, g_a_stObstacle+lObstacle2, lObstacle-lObstacle2);",
         path("adjust", "g_lCallCounter", "bWallCheck")),
        ("after", "\t\t\t\t\tMEC_fn_vWallObstacleManagement ( &stWallMove, p_stDynamic, &stMove, "
         "DNM_M_p_stObstacleGetNorm(p_stGroundObstacle), DNM_M_p_stObstacleGetNorm(p_stWallObstacle), xDT, FALSE );",
         path("wall", "g_lCallCounter", "bOk", "&stWallMove", "&stSafeTranslation")),
        ("after", "\t\t\t\t\t\t\t\tMTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);",
         path("restore", "g_lCallCounter", "bOk", "&stWallMove", "&stSafeTranslation")),
        ("before", "\t\t\t\t\t\tMEC_fn_vComputeSpeed (p_stDynamic,xDT);\n\t\t\t\t\t\treturn;",
         path("recheck", "g_lCallCounter", "bOk", "&stWallMove", "&stSafeTranslation")),
        ("after", "\t\t\t\tMEC_fn_vWallObstacleManagement ( &stWallMove, p_stDynamic, &stMove, "
         "p_stNormal, DNM_M_p_stObstacleGetNorm(p_stWallObstacle), xDT, FALSE );",
         path("wallonly", "g_lCallCounter", move="&stWallMove", safe="&stSafeTranslation")),
    ],
}


def patch(name, raw):
    if b"oso_guide_watch" in raw:
        raise ValueError(f"{name}: already instrumented")
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    data = raw.replace(nl, b"\n")
    for where, anchor, call in SPLICES[name]:
        marker = b"\n" + anchor.encode("ascii") + b"\n"
        if data.count(marker) != 1:
            raise ValueError(f"{name}: expected one {anchor!r}, found {data.count(marker)}")
        line = anchor.splitlines()[0 if where == "before" else -1]
        extra = (line[:len(line) - len(line.lstrip())] + call).encode("ascii")
        data = data.replace(marker, b"\n" + extra + marker if where == "before" else marker + extra + b"\n")
    return data.replace(b"\n", nl)


def splices(src):
    edits = {src / name: patch(name, (src / name).read_bytes()) for name in SPLICES}
    if (src / HEADER).exists():
        raise ValueError(f"{src / HEADER} already exists")
    edits[src / HEADER] = (ROOT / "campaign" / HEADER).read_bytes()
    return edits


def frames(lines):
    rows = []
    for no, line in enumerate(lines, 1):
        tag, tick, actor, event, *fields = line.split()
        tick, actor = int(tick), int(actor)
        if tag != "GW" or (rows and tick != rows[0][0]):
            raise ValueError(f"unframed guide telemetry at line {no}")
        if event == "end":
            if actor or fields or [r[1:3] for r in rows[:2]] != [(80, "begin"), (82, "begin")]:
                raise ValueError(f"incomplete guide frame at line {no}")
            yield tick, rows
            rows = []
            continue
        data = dict(item.split("=", 1) for item in fields)
        if actor not in (80, 82) or len(data) != len(fields) or not {"clock", "i"} <= data.keys():
            raise ValueError(f"bad guide sample at line {no}")
        rows.append((tick, actor, event, data))
    if rows:
        raise ValueError("truncated guide frame")


def summarize(lines, offset=None):
    start = previous = None
    counts, decisions = Counter(), Counter()
    gaps, sampled, still, longest = 0, 0, 0, 0
    last = None
    for tick, rows in frames(lines):
        if previous is not None and tick <= previous:
            raise ValueError("use a single Learn_10 visit")
        if rows[0][3]["i"] == "4" and any(a == 80 and e == "thought" and d["i"] == "6"
                                          for _, a, e, d in rows):
            start = tick
        if start is None or offset and not offset[0] <= tick - start <= offset[1]:
            continue
        if previous is not None and tick != previous + 1:
            gaps += tick - previous - 1
            still = 0
        previous = tick
        sampled += 1
        for _, actor, event, data in rows:
            counts[f"{actor}.{event}"] += 1
            if "result" in data:
                decisions[f"{actor}.I{data['i']}.{event}={data['result']}"] += 1
        passes = [d for _, a, e, d in rows if a == 82 and e == "dispatch"]
        returns = [d for _, a, e, d in rows if a == 82 and e == "returned"]
        if len(passes) == len(returns) == 1 and passes[0]["pos"] == returns[0]["pos"]:
            still += 1
            longest = max(longest, still)
        else:
            still = 0
        last = next(dict(d) for _, a, _, d in reversed(rows) if a == 82 and "d3" in d)
        if "target" in last:
            last["distance3d"] = math.dist(*(map(float, last[k].split(",")) for k in ("pos", "target")))
    if not sampled:
        raise ValueError("no samples in window anchored to #80 I4→6")
    return dict(start=start, last_frame=previous, sampled=sampled, gaps=gaps, events=counts,
                decisions=decisions, longest_unchanged_dispatch=longest, last_walker=last)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("mode", choices=("check", "install", "read"))
    cli.add_argument("path", type=Path)
    cli.add_argument("--offset", type=int, nargs=2, metavar=("FIRST", "LAST"))
    args = cli.parse_args()
    if args.mode == "read":
        with args.path.open(encoding="ascii") as lines:
            print(json.dumps(summarize(lines, args.offset), indent=2))
        return
    src = args.path.resolve() / "Rayman2.exe/src"
    edits = splices(src)
    if args.mode == "install":
        if src == (ROOT / "patched/Rayman2.exe/src").resolve():
            cli.error("install into a disposable checkout")
        for file, data in edits.items():
            file.write_bytes(data)
    print(args.mode, len(edits), "files:", src)


if __name__ == "__main__":
    main()
