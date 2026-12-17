"""Install after campaign/colossus_install.py: python -B campaign/eco_install.py CHECKOUT."""
from pathlib import Path
import sys


def patch(src):
    edits = {}

    def insert(name, anchor, code, *, before=False):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            prior = b"oso_morb_fade" if name in ("AI/Function.c", "AI/Procedur.c") else b"oso_colossus"
            if prior not in edits[path] or b"oso_eco_" in edits[path]:
                raise ValueError(f"Expected pre-ECO checkout after colossus in {name}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        anchor = anchor.replace(b"\n", nl)
        if data.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous ECO hook in {name}: {anchor!r}")
        extra = code.replace(b"\n", nl)
        edits[path] = data.replace(anchor, extra+nl+anchor if before else anchor+nl+extra)

    insert("GAM/GameEng.c", b'#include "../oso_colossus.h"', b'#include "../oso_eco_exit.h"')
    insert("GAM/GameEng.c", b'        oso_colossus_tick();', b'        oso_eco_tick();')
    insert("GAM/GameEng.c", b'        oso_fr_sync();', b'        oso_eco_sync();')
    insert("GAM/Engine.c", b'        { extern void oso_colossus_reset(void); oso_colossus_reset(); }',
           b'        { extern void oso_eco_reset(void); oso_eco_reset(); }')
    insert("AI/Intell.c", b'extern int oso_colossus_running;', b'''extern int oso_eco_running;
extern int oso_eco_step(void *,AI_tdstNodeInterpret *);
extern int oso_eco_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                        AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);''')
    insert("AI/Intell.c", b'ComputeActionReturn:', b'''    if (oso_eco_running && !oso_eco_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }''')
    insert("AI/Intell.c", b'            if (oso_routed<0) {', b'''            if (!oso_routed)
                oso_routed=oso_eco_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                        ucIndTabAction>=ucTableNbEntries);''', before=True)
    insert("AI/Function.c", b'extern int oso_morb_fade_running;', b'''extern int oso_eco_running;
extern void oso_eco_sample(void *,void *,void *,void *,int,float);
extern void oso_eco_read(void *,void *,void *,long);''')
    insert("AI/Function.c", b'        if (oso_morb_fade_running) {',
           b'''        if (oso_eco_running)
            oso_eco_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,0,
                           M_GetSetParam_xValue(p_stValue));''', before=True)
    insert("AI/Function.c", b'            if (oso_morb_fade_running && eFuncId==eFunc_DistanceYToPerso) {',
           b'''            if (oso_eco_running && eFuncId==eFunc_DistanceYToPerso)
                oso_eco_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,1,xReal);''',
           before=True)
    insert("AI/Function.c", b'    case eFunc_GetHitPoints:\n        lValue = (long)fn_ucGetHitPoints(p_stObject);',
           b'        if (oso_eco_running) oso_eco_read(p_SuperObjPerso,p_stTree,p_stObject,lValue);')
    insert("AI/Procedur.c", b'    switch(eProcedureId)\n    {\n    case eProc_SetModuleTransparency :',
           b'''    { extern int oso_eco_running;
      extern int oso_eco_display(void *,void *,void *,int);
      if (oso_eco_running && !oso_eco_display(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,eProcedureId))
          return p_stTree; }''', before=True)
    insert("AI/Procedur.c", b'                        extern void oso_morb_fade_saved(void *,void *,void *,unsigned);',
           b'''                        extern int oso_eco_hp(void *,void *,void *,long);
                        extern void oso_eco_saved(void *,void *,void *,unsigned);''')
    setter = b'                        fn_vSetHitPointsInit(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));'
    insert("AI/Procedur.c", setter,
           b'''                        if (!oso_eco_hp(p_SuperObjPerso,p_stTree,hPerso,
                            (long)M_GetSetParam_lValue(&stParam))) return p_stTree;''', before=True)
    insert("AI/Procedur.c", setter,
           b'''                        oso_eco_saved(p_SuperObjPerso,p_stTree,hPerso,
                            (unsigned char)M_GetSetParam_lValue(&stParam));''')
    insert("AI/Procedur.c", b'          extern int oso_morb_fade_allow(void *,void *,int,const char *);',
           b'          extern int oso_eco_allow(void *,void *,int,const char *);')
    insert("AI/Procedur.c", b'              && oso_script_exit_map(p_SuperObjPerso,p_stTree,',
           b'''              && oso_eco_allow(p_SuperObjPerso,p_stTree,
              eProcedureId == eProc_ChangeMap, stValue.eType == E_vt_String ? stValue.uParam.szString : NULL)''',
           before=True)
    return edits


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = src / "oso_eco_exit.h"
    if header.exists() or not all((src / name).is_file() for name in
                                  ("oso_morb_fade.h", "oso_colossus.h", "oso_staged_teleport.h")):
        raise ValueError("Expected generated PC checkout after colossus installation")
    edits = patch(src)
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])
