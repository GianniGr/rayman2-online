"""Install after campaign/eco_install.py on the generated checkout."""
from pathlib import Path
import sys


def patch(src):
    edits = {}

    def insert(file, anchor, code, before=False):
        path = src / file
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_ball_" in edits[path]:
                raise ValueError(f"Existing Ball hooks in {file}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        old = anchor.replace(b"\n", nl)
        if data.count(old) != 1:
            raise ValueError(f"Missing or ambiguous Ball hook in {file}: {anchor!r}")
        extra = code.replace(b"\n", nl)
        edits[path] = data.replace(old, extra + nl + old if before else old + nl + extra)

    insert("GAM/GameEng.c", b'#include "../oso_eco_exit.h"', b'#include "../oso_ball_exit.h"')
    insert("GAM/Engine.c", b'        { extern void oso_eco_reset(void); oso_eco_reset(); }',
           b'        { extern void oso_ball_reset(void); oso_ball_reset(); }')
    ai = "AI/Intell.c"
    insert(ai, b'extern int oso_eco_running;', b'''extern int oso_ball_running;
extern int oso_ball_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                         AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);
extern int oso_ball_step(void *,AI_tdstNodeInterpret *);
extern void *oso_ball_ref(void *,void *,void *);''')
    insert(ai, b'            if (oso_routed<0) {', b'''            if (!oso_routed)
                oso_routed=oso_ball_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                         ucIndTabAction>=ucTableNbEntries);''', True)
    insert(ai, b'ComputeActionReturn:', b'''    if (oso_ball_running && !oso_ball_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }''')
    insert(ai, b'            oso_direct_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));',
           b'''    if (oso_ball_running)
        M_GetSetParam_p_stEngineObjValue(p_stValue) =
            oso_ball_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));''')

    fn = "AI/Function.c"
    insert(fn, b'extern int oso_eco_running;', b'''extern int oso_ball_running;
extern void *oso_ball_target(void *,void *,void *,void *);
extern void oso_ball_sample(void *,void *,void *,void *,float);
extern void oso_ball_read(void *,void *,void *,long);''')
    insert(fn, b'        extern int oso_morb_distance(void *,void *,void *,void *,float *);',
           b'''        if (oso_ball_running) {
            p_SuperObjTarget=oso_ball_target(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);
            if (!p_SuperObjTarget) {
                M_Full_GetSetParam_Float(p_stValue,MTH_C_InfinitPlus);
                return p_stTree;
            }
        }''', True)
    insert(fn, b'        if (oso_eco_running)\n            oso_eco_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,0,',
           b'''        if (oso_ball_running)
            oso_ball_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,
                            M_GetSetParam_xValue(p_stValue));''', True)
    insert(fn, b'        if (oso_eco_running) oso_eco_read(p_SuperObjPerso,p_stTree,p_stObject,lValue);',
           b'        if (oso_ball_running) oso_ball_read(p_SuperObjPerso,p_stTree,p_stObject,lValue);')

    proc = "AI/Procedur.c"
    insert(proc, b'          extern int oso_eco_allow(void *,void *,int,const char *);',
           b'          extern int oso_ball_allow(void *,void *,int,const char *);')
    insert(proc, b'              && oso_script_exit_map(p_SuperObjPerso,p_stTree,',
           b'''              && oso_ball_allow(p_SuperObjPerso,p_stTree,
              eProcedureId == eProc_ChangeMap, stValue.eType == E_vt_String ? stValue.uParam.szString : NULL)''', True)
    insert(proc, b'                        extern void oso_eco_saved(void *,void *,void *,unsigned);',
           b'''                        extern int oso_ball_running;
                        extern int oso_ball_hp(void *,void *,void *,long);
                        extern void oso_ball_saved(void *,void *,void *,unsigned);''')
    setter = b'                        fn_vSetHitPointsInit(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));'
    insert(proc, setter, b'''                        if (!oso_ball_hp(p_SuperObjPerso,p_stTree,hPerso,
                            (long)M_GetSetParam_lValue(&stParam))) return p_stTree;''', True)
    insert(proc, setter, b'''                        if (oso_ball_running) oso_ball_saved(p_SuperObjPerso,p_stTree,hPerso,
                            (unsigned char)M_GetSetParam_lValue(&stParam));''')
    insert(proc, b'            g_stEngineStructure.ucExitIdToQuitPrevLevel = stParam.uParam.ucValue;',
           b'''        { extern int oso_ball_running;
          extern void oso_ball_entry(void *,void *);
          if (oso_ball_running) oso_ball_entry(p_SuperObjPerso,p_stTree); }''')
    insert(proc, b'            if (direct<0) return p_stTree;',
           b'''            extern int oso_ball_unlock(void *,void *,void *,unsigned,unsigned long,int);
            extern void oso_ball_written(int);
            int ball=oso_ball_unlock(p_SuperObjPerso,p_stTree,p_stMind,ucArrayId,ulIndex,bState);
            if (ball<0) return p_stTree;''')
    insert(proc, b'                if (direct) oso_direct_written(ucArrayId==C_VALID_SET);',
           b'                if (ball) oso_ball_written(ucArrayId==C_VALID_SET);')
    return edits


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = src / "oso_ball_exit.h"
    if header.exists() or not (src / "oso_eco_exit.h").is_file():
        raise ValueError("Expected generated PC checkout after ECO, before Ball")
    edits = patch(src)
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])
