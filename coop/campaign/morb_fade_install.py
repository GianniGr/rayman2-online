"""Install after campaign.install_staged in a generated PC checkout.

python -B campaign/morb_fade_install.py CHECKOUT
patch(src) prepares the engine edits in memory; only install() writes.
"""
from pathlib import Path
import sys


def patch(src):
    edits = {}

    def insert(name, anchor, code, *, before=False):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_morb_fade" in edits[path]:
                raise ValueError(f"Existing Morb fade hook in {name}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        if anchor not in data:
            anchor = anchor.replace(b"\n", nl)
        if data.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous Morb fade hook in {name}: {anchor!r}")
        extra = code.replace(b"\n", nl)
        edits[path] = data.replace(anchor, extra+nl+anchor if before else anchor+nl+extra)

    insert("GAM/GameEng.c", b'#include "../oso_staged_teleport.h"',
           b'#include "GAM/PlayAnim/PlayAnim.h"\n#include "AI/StrIntel.h"\n#include "../oso_morb_fade.h"')
    insert("GAM/GameEng.c", b'        oso_staged_tick();', b'        oso_morb_fade_tick();')
    insert("GAM/GameEng.c", b'        oso_cp_first_update();', b'        oso_fr_sync();')
    insert("GAM/Engine.c", b'        { extern void oso_staged_reset(void); oso_staged_reset(); }',
           b'        { extern void oso_morb_fade_reset(void); oso_morb_fade_reset(); }')
    insert("AI/Intell.c", b'extern int oso_staged_running;', b'''extern int oso_morb_fade_running;
extern int oso_morb_fade_step(void *,AI_tdstNodeInterpret *);
extern int oso_morb_fade_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                              AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);''')
    insert("AI/Intell.c", b'ComputeActionReturn:', b'''    if (oso_morb_fade_running && !oso_morb_fade_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }''')
    insert("AI/Intell.c", b'            if (oso_routed<0) {', b'''            if (!oso_routed)
                oso_routed=oso_morb_fade_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                             ucIndTabAction>=ucTableNbEntries);''', before=True)
    insert("AI/Function.c", b'extern HIE_tdstSuperObject *oso_aim_at(HIE_tdstSuperObject *, HIE_tdstSuperObject *);',
           b'''extern int oso_morb_fade_running;
extern void oso_morb_fade_sample(void *,void *,void *,void *,int,float);''')
    insert("AI/Function.c",
           b'        if (scoped) oso_ai_observe(p_SuperObjPerso,0,"PORTAL_RANGE_SEAT",seat);\n'
           b'        M_Full_GetSetParam_Float(p_stValue, seat ? MTH_fn_fSquareRootOpt(best) : MTH_C_InfinitPlus);',
           b'''        if (oso_morb_fade_running) {
            oso_morb_fade_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,0,
                                 M_GetSetParam_xValue(p_stValue));
        }''')
    insert("AI/Function.c",
           b'xReal = fn_xExtendedDistanceBetweenPerso(hNewSuperObjPerso, p_SuperObjTarget, ucFlags);',
           b'''            if (oso_morb_fade_running && eFuncId==eFunc_DistanceYToPerso) {
                oso_morb_fade_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,1,xReal);
            }''')
    insert("AI/Procedur.c", b'                        extern void oso_staged_saved(void *,unsigned);',
           b'''                        extern void oso_morb_fade_saved(void *,void *,void *,unsigned);
                        extern int oso_morb_fade_hp(void *,void *,void *,long);
                        if (!oso_morb_fade_hp(p_SuperObjPerso,p_stTree,hPerso,
                            (long)M_GetSetParam_lValue(&stParam))) return p_stTree;''')
    insert("AI/Procedur.c", b'oso_staged_saved(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));',
           b'''                        oso_morb_fade_saved(p_SuperObjPerso,p_stTree,hPerso,
                            (unsigned char)M_GetSetParam_lValue(&stParam));''')
    insert("AI/Procedur.c", b'          extern int oso_staged_allow(void *,void *,int,const char *);',
           b'          extern int oso_morb_fade_allow(void *,void *,int,const char *);')
    insert("AI/Procedur.c", b'              && oso_script_exit_map(p_SuperObjPerso,p_stTree,',
           b'''              && oso_morb_fade_allow(p_SuperObjPerso,p_stTree,
              eProcedureId == eProc_ChangeMap, stValue.eType == E_vt_String ? stValue.uParam.szString : NULL)''',
           before=True)
    return edits


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = src / "oso_morb_fade.h"
    if header.exists() or not all((src / name).is_file() for name in
                                  ("oso_direct_teleport.h", "oso_morb_change.h", "oso_staged_teleport.h")):
        raise ValueError("Expected generated PC checkout after staged teleport installation")
    edits = patch(src)
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    edits[src/"oso_fade_recovery.h"] = Path(__file__).with_name("oso_fade_recovery.h").read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])
