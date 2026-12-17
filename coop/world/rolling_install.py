"""Install after Bast and the wipe-charge observer, on a private PC tree."""
from pathlib import Path


def splices(src):
    edits = {}

    def replace(name, anchor, code):
        file = src / name
        if file not in edits:
            edits[file] = file.read_bytes()
            if b"oso_rolling" in edits[file]:
                raise ValueError(f"{name}: existing or partial rolling hooks")
        data = edits[file]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        if anchor not in data:
            anchor = anchor.replace(b"\n", nl)
        if data.count(anchor) != 1:
            raise ValueError(f"{name}: missing or ambiguous rolling anchor {anchor[:60]!r}")
        edits[file] = data.replace(anchor, code.replace(b"\n", nl))

    game, func, ai = "GAM/GameEng.c", "AI/Function.c", "AI/Intell.c"
    anchor = b'#include "../oso_bast_barrel.h"'
    replace(game, anchor, anchor + b'\n#include "../oso_rolling.h"')
    anchor = b'#include "../oso_razor_charge.h"'
    replace(func, anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
extern uint64_t oso_bast_barrel_epoch(void);
extern void oso_rolling_spawn(void *,void *,void *,void *,uint64_t);
#endif""")
    anchor = (b"p_SuperObjPersoGenerated = fn_p_stAllocateAlways(otObjectModelType, gp_stDynamicWorld, "
              b"p_SuperObjPerso, 0, &stMatrix);")
    replace(func, anchor, b"""#ifdef RAYMAN2_REGRESS
                    uint64_t oso_rolling_epoch=oso_bast_barrel_epoch();
#endif
                    """ + anchor + b"""
#ifdef RAYMAN2_REGRESS
                    oso_rolling_spawn(p_SuperObjPerso,p_stEngineObject,p_SuperObjPersoGenerated,
                                      p_stTree,oso_rolling_epoch);
#endif""")

    anchor = b"AI_tdstNodeInterpret *g_p_stTreeMacro;"
    replace(ai, anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
#define OSO_ROLLING_MACRO
extern void *oso_rolling_running;
extern AI_tdstMacro *oso_rolling_enter(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,unsigned);
extern int oso_rolling_leave(AI_tdstMacro *);
extern int oso_rolling_step(AI_tdstNodeInterpret *);
extern void *oso_rolling_ref(AI_tdstNodeInterpret *);
#endif""")
    anchor = b"    if (ucIndTabAction >= AI_M_ActionTableNbEntries(g_p_stIntelligence))"
    replace(ai, anchor, b"""#ifdef OSO_ROLLING_MACRO
    int oso_rolling_wait=0;
    p_stMacro=oso_rolling_enter(p_SuperObjPerso,p_stTree,ucIndTabAction);
    if (!p_stMacro) {
        if (ucIndTabAction<AI_M_ActionTableNbEntries(g_p_stIntelligence) &&
            AI_M_ActionTableNumNode(g_p_stIntelligence,ucIndTabAction)==p_stTree) {
            AI_M_ActionTableCurrentEntry(g_p_stIntelligence)=ucIndTabAction;
            fn_vUnuseCurrentActionTableEntry(g_p_stIntelligence);
        }
        g_ucIsInMacro--;
        g_p_stTreeMacro=p_stTreeSave;
        M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_CONTINUE);
        return p_stTree+1;
    }
#endif
""" + anchor)
    anchor = b"    g_ucIsInMacro--;\n    if (M_TestActionReturn(ucActionReturn, C_TREE_FINISHED))"
    replace(ai, anchor, b"""#ifdef OSO_ROLLING_MACRO
    if (oso_rolling_running==p_SuperObjPerso)
        oso_rolling_wait=oso_rolling_leave(p_stMacro);
#endif
""" + anchor)
    anchor = (b"                fn_vUnuseCurrentActionTableEntry(g_p_stIntelligence);\n"
              b"                fn_vUseCurrentActionTableEntry(g_p_stIntelligence, g_ucNRule, g_p_stTreeMacro);")
    replace(ai, anchor, b"""#ifdef OSO_ROLLING_MACRO
                if (oso_rolling_wait)
                    AI_M_ActionTableNumNode(g_p_stIntelligence,ucIndTabAction)=g_p_stTreeMacro;
                else
#endif
                {
    """ + anchor.replace(b"\n", b"\n    ") + b"""
                }""")
    anchor = b"ComputeActionReturn:"
    replace(ai, anchor, anchor + b"""
#ifdef OSO_ROLLING_MACRO
    if (oso_rolling_running==p_SuperObjPerso && !oso_rolling_step(p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }
#endif""")
    # Keep both AI watch events, and the original type and next-node semantics.
    for anchor, node, after in (
            (b"    M_GetSetParam_p_stEngineObjValue(p_stValue) = M_p_stPersoRefInterpret(p_stTree);",
             b"p_stTree", b"p_stTree+1"),
            (b"    return p_fn_p_stKeyWordFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);",
             b"p_stTree-1", b"p_stTree")):
        replace(ai, anchor, b"""#ifdef OSO_ROLLING_MACRO
    if (oso_rolling_running==p_SuperObjPerso) {
        void *rider=oso_rolling_ref(""" + node + b""");
        if (rider) {
            M_GetSetParam_p_stEngineObjValue(p_stValue)=rider;
            M_GetSetParam_Type(p_stValue)=E_vt_Perso;
            return """ + after + b""";
        }
    }
#endif
""" + anchor)
    header = src / "oso_rolling.h"
    if header.exists():
        raise ValueError("Existing rolling adapter")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    return edits


def install(root):
    for path, data in splices(root / "Rayman2.exe/src").items():
        path.write_bytes(data)
