"""Install the guarded Water_10 school contact on a combat-patched tree."""
from pathlib import Path
import shutil


FILES_TO_EDIT = ("GAM/GameEng.c", "GAM/Always.c", "GAM/ia_dnm.c", "AI/Cond.c", "AI/Intell.c")


def instrument(name, data):
    if any(token in data for token in (b"oso_water_pending(", b"oso_water_school(", b"oso_water_update(",
                                      b"oso_water_reset(", b"oso_water_trial(", b"oso_water_macro(")):
        raise ValueError(f"Water school already installed in {name}")
    nl = b"\r\n" if b"\r\n" in data else b"\n"

    def replace(src, before, after):
        anchor = before.replace(b"\n", nl)
        if src.count(anchor) != 1:
            raise ValueError(f"Expected a single {name} anchor {before[:60]!r}")
        return src.replace(anchor, after.replace(b"\n", nl))

    if name == "GAM/GameEng.c":
        anchor = b'#include "../oso_combat.h"'
        helper = (b'#include "AI/EnumType.h"\n#include "GAM/Specif/Rumble.h"\n'
                  b'#include "../oso_water_school.h"')
        data = replace(data, anchor, anchor + b"\n" + helper)
        anchor = b"        oso_life_sync_roster();"
        data = replace(data, anchor, anchor + b"\n        oso_water_arrivals();")
        return replace(data, b"        oso_life_tick();", b"        oso_life_tick();\n        oso_water_update();")
    if name == "GAM/Always.c":
        before = b"    oso_combat_reset();"
        return b"extern void oso_water_reset(void);" + nl + replace(data, before,
            b"    oso_water_reset();\n" + before)
    if name == "AI/Cond.c":
        data = b'#include "AI/EnumOper.h"' + nl + b"extern long oso_water_school(void *,float,long);" + nl + data
        anchor = b"    MTH_tdxReal        xParam1, xParam2;\n\n    M_EvalNextTwoParameter();"
        data = replace(data, anchor, b"    AI_tdstNodeInterpret *oso_water_args=p_stTree;\n" + anchor)
        anchor = b"        *p_lValue = MTH_M_bLess(xParam1, xParam2);"
        return replace(data, anchor, anchor + b"""
        if (p_stTree-oso_water_args==3 &&
            M_GetTypeInterpret(oso_water_args)==E_ti_Operator &&
            M_eOperatorIdInterpret(oso_water_args)==eOperator_GetVectorZ &&
            M_GetTypeInterpret(oso_water_args+1)==E_ti_DsgVarRef &&
            M_ucVarIdInterpret(oso_water_args+1)==0 &&
            M_GetTypeInterpret(oso_water_args+2)==E_ti_DsgVarRef &&
            M_ucVarIdInterpret(oso_water_args+2)==1)
            *p_lValue=oso_water_school(p_SuperObjPerso,(float)xParam2,*p_lValue);""")
    decl = b"extern int oso_water_pending(void *,void *);" + nl
    if name == "GAM/ia_dnm.c":
        decl += b"extern int oso_cinematic_hold(void *);" + nl
        anchor = b"if (oso_visible && hStdGame"
        return decl + replace(data, anchor, anchor + b" && !oso_water_pending(p_stSuperObj,NULL)"
                              b" && !oso_cinematic_hold(p_stSuperObj)")
    if name == "AI/Intell.c":
        decl += b"extern void *oso_water_macro(void *,void *,void *,void *);" + nl
        anchor = b"    fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTreeMacro, p_stValue);"
        data = replace(data, anchor, b"""    if (g_ucNRule==1 && g_ucIsInMacro==1 && g_p_stIntelligence &&
        (p_stTree->ucDepth==2 || p_stTree->ucDepth==3) &&
        p_stTreeMacro==AI_M_GetNodeInterpret(AI_M_GetMacroInitTree(p_stMacro)))
        p_stTreeMacro=oso_water_macro(p_SuperObjPerso,g_p_stIntelligence,p_stTree,p_stTreeMacro);
    if (!p_stTreeMacro) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
    } else
    """ + anchor)
        anchor = b"    p_stTree = fn_p_stEvalTree(p_SuperObjPerso, p_stTree, p_stValue);"
        data = replace(data, b"ComputeActionReturn:", b"    AI_tdstNodeInterpret *oso_camera;\nComputeActionReturn:")
        return decl + replace(data, anchor, b"""    oso_camera=NULL;
    if (ucDepthInit==1 && g_ucNRule==1 && !g_ucIsInMacro && g_p_stIntelligence &&
        oso_water_pending(p_SuperObjPerso,g_p_stIntelligence))
        oso_camera=AI_M_GetNodeInterpretN(AI_M_GetRuleN(g_p_stIntelligence,0),0);
    /* RumbleSites.h inserts 4 nodes and replaces 70 with 90 before
     * the final camera macro. Require the actual last macro in either tree. */
    if (oso_camera && (p_stTree==oso_camera || p_stTree==oso_camera+5 ||
                       (M_GetTypeInterpret(p_stTree)==AI_E_ti_MacroRef &&
                        (p_stTree-oso_camera==103 || p_stTree-oso_camera==127) &&
                        M_IsTheEndOfTree(p_stTree+1)))) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_CONTINUE);
        p_stTree=fn_p_stSkipThisArgument(p_stTree);
    } else
    """ + anchor)
    raise ValueError(name)


def install(root):
    """Use only the kit and generated source files. Validate all anchors before writes."""
    src = Path(root) / "Rayman2.exe/src"
    edits = {src/name: instrument(name, (src/name).read_bytes()) for name in FILES_TO_EDIT}
    header = Path(__file__).with_name("oso_water_school.h")
    shutil.copyfile(header, src / header.name)
    for path, data in edits.items():
        path.write_bytes(data)
