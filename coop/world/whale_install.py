"""Install after the r20 pickup, pool, targeting and interpreter adapters."""
from pathlib import Path


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    header = Path(__file__).with_name("oso_whale.h")
    if (src / header.name).exists():
        raise ValueError("Existing Whale current adapter")
    edits = {}

    def replace(name, anchor, code):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_whale_running" in edits[path] or b"oso_whale.h" in edits[path]:
                raise ValueError(f"Partial Whale hooks in {name}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        anchor = anchor.replace(b"\n", nl)
        if data.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous Whale anchor in {name}: {anchor[:60]!r}")
        edits[path] = data.replace(anchor, code.replace(b"\n", nl))

    pool = b'#include "../oso_combat_pool.h"'
    replace("GAM/Always.c", pool, pool + b"""
#define OSO_WHALE_POOL
#include "../oso_whale.h"
#undef OSO_WHALE_POOL""")
    anchor = b'#include "../oso_bast_barrel.h"'
    replace("GAM/GameEng.c", anchor, anchor + b'\n#include "AI/ActConst.h"\n#include "../oso_whale.h"')
    anchor = b"static void oso_native_step(HIE_tdstSuperObject *hCharacter)\n{"
    replace("GAM/GameEng.c", anchor, b"""#ifdef RAYMAN2_REGRESS
static int oso_whale_react(HIE_tdstSuperObject *);
#endif
""" + anchor)
    anchor = b"            oso_bast10_react(hCharacter);"
    replace("GAM/GameEng.c", anchor, b"""#ifdef RAYMAN2_REGRESS
            if (!oso_whale_react(hCharacter))
#endif
    """ + anchor)
    anchor = b"extern int oso_mushroom_due(void *);"
    replace("GAM/ia_dnm.c", anchor, anchor + b"\nextern int oso_whale_due(void *);")
    anchor = b"        oso_mushroom_due(p_stSuperObj) ||"
    replace("GAM/ia_dnm.c", anchor, b"""#ifdef RAYMAN2_REGRESS
        oso_whale_due(p_stSuperObj) ||
#endif
""" + anchor)
    anchor = b"                    oso_charge_spawn(p_SuperObjPerso,p_SuperObjPersoGenerated,p_stTree);"
    replace("AI/Function.c", anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
                    {
                        extern void *oso_whale_running;
                        extern void oso_whale_spawn(void *,void *,void *,void *);
                        if (oso_whale_running==p_SuperObjPerso)
                            oso_whale_spawn(p_SuperObjPerso,p_stEngineObject,p_SuperObjPersoGenerated,p_stTree);
                    }
#endif""")

    ai = "AI/Intell.c"
    anchor = b'#include "AI/AI_types.h"'
    replace(ai, anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
extern void *oso_whale_running;
extern void *oso_whale_main(void *,void *);
extern int oso_whale_mode(void *,void *,long *);
extern AI_tdstNodeInterpret *oso_whale_command(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,
                                              AI_tdstGetSetParam *);
#endif""")
    anchor = b"    if (oso_teensie_running==p_SuperObjPerso && eKeyWordId==eKeyWord_MainActor) {"
    replace(ai, anchor, b"""#ifdef RAYMAN2_REGRESS
    if (oso_whale_running==p_SuperObjPerso && eKeyWordId==eKeyWord_MainActor) {
        void *swimmer=oso_whale_main(p_SuperObjPerso,p_stTree-1);
        if (swimmer) {
            M_GetSetParam_p_stEngineObjValue(p_stValue)=swimmer;
            M_GetSetParam_Type(p_stValue)=E_vt_Perso;
            return p_stTree;
        }
    }
#endif
""" + anchor)
    anchor = b"    tdeOperatorId eOperatorId = M_eOperatorIdInterpret(p_stTree++);"
    replace(ai, anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
    if (oso_whale_running==p_SuperObjPerso && eOperatorId==eOperator_Dot) {
        long mode;
        if (oso_whale_mode(p_SuperObjPerso,p_stTree-1,&mode)) {
            M_Full_GetSetParam_Integer(p_stValue,mode);
            return p_stTree+2;
        }
    }
#endif""")
    anchor = b"        p_stTree = fn_p_stEvalTree(p_SuperObjPerso, p_stTree, p_stValue);"
    replace(ai, anchor, b"""#ifdef RAYMAN2_REGRESS
        if (oso_whale_running==p_SuperObjPerso)
            p_stTree=oso_whale_command(p_SuperObjPerso,p_stTree,p_stValue);
        else
#endif
    """ + anchor)
    edits[src / header.name] = header.read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
