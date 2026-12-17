"""Install the paired PC escort and outbound portal after the guide hooks."""
from pathlib import Path


def splices(src):
    edits = {}

    def replace(name, anchor, text):
        path = src / name
        data = edits[path] if path in edits else path.read_bytes()
        if path not in edits and (b"oso_teensie_" in data or b"oso_tp_" in data):
            raise ValueError(f"{name}: existing Teensie hooks")
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        match = anchor if anchor in data else anchor.replace(b"\n", nl)
        if data.count(match) != 1:
            raise ValueError(f"{name}: ambiguous/missing {anchor[:70]!r}")
        edits[path] = data.replace(match, text.replace(b"\n", nl))

    def after(name, anchor, text):
        replace(name, anchor, anchor+b"\n"+text)

    def before(name, anchor, text):
        replace(name, anchor, text+b"\n"+anchor)

    for name in ("oso_teensie_escort.h", "oso_teensie_portal.h"):
        if (src / name).exists():
            raise ValueError(f"Existing {name}")
        edits[src / name] = Path(__file__).with_name(name).read_bytes()
    game, intel, func, proc = "GAM/GameEng.c", "AI/Intell.c", "AI/Function.c", "AI/Procedur.c"
    after(game, b'#include "../oso_eco_exit.h"', b'''#include "../oso_teensie_escort.h"
#include "../oso_teensie_portal.h"''')
    after(game, b'        oso_eco_tick();', b'''        oso_teensie_tick();
        oso_tp_tick();''')
    after("GAM/Engine.c", b'        { extern void oso_eco_reset(void); oso_eco_reset(); }',
          b'''        { extern void oso_tp_reset(void); oso_tp_reset(); }
        { extern void oso_teensie_reset(void); oso_teensie_reset(); }''')

    after(intel, b'extern int oso_eco_running;', b'''extern void *oso_teensie_running;
extern int oso_teensie_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                            AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);
extern void *oso_teensie_ref(void *,AI_tdstNodeInterpret *);
extern int oso_teensie_step(void *,AI_tdstNodeInterpret *);
extern int oso_tp_running;
extern int oso_tp_step(void *,AI_tdstNodeInterpret *);
extern int oso_tp_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                       AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);''')
    before(intel, b'            if (oso_routed<0) {', b'''            if (!oso_routed) {
                oso_routed=oso_teensie_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                            ucIndTabAction>=ucTableNbEntries);
                if (!oso_routed)
                    oso_routed=oso_tp_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                           ucIndTabAction>=ucTableNbEntries);
                /* Rearm can replace a two-rule comport with one-rule I7.
                 * Never index the new table with the old loop bound. */
                if (oso_routed<0) return C_ACTION_ENGINE_STOP;
            }''')
    after(intel, b'ComputeActionReturn:', b'''    if ((oso_teensie_running && !oso_teensie_step(p_SuperObjPerso,p_stTree)) ||
        (oso_tp_running && !oso_tp_step(p_SuperObjPerso,p_stTree))) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }''')
    for anchor, guard, node, end in (
            (b'    return p_fn_p_stKeyWordFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);',
             b' && eKeyWordId==eKeyWord_MainActor', b'p_stTree-1', b'p_stTree'),
            (b'    M_GetSetParam_p_stEngineObjValue(p_stValue) = M_p_stPersoRefInterpret(p_stTree);',
             b'', b'p_stTree', b'p_stTree+1')):
        before(intel, anchor, b'''    if (oso_teensie_running==p_SuperObjPerso%s) {
        void *recipient=oso_teensie_ref(p_SuperObjPerso,%s);
        if (recipient) {
            M_GetSetParam_p_stEngineObjValue(p_stValue)=recipient;
            M_GetSetParam_Type(p_stValue)=E_vt_Perso;
            return %s;
        }
    }''' % (guard, node, end))
    after("AI/Cond.c", b'extern int oso_cage_visible(void *,void *,unsigned long);',
          b'extern int oso_teensie_visible(void *,void *,unsigned long,void *);')
    after("AI/Cond.c", b'            if (*p_lValue && oso_cage_visible(p_SuperObjPerso,hNewSuperObjPerso,ulMask)) *p_lValue = 0;',
          b'            if (*p_lValue && oso_teensie_visible(p_SuperObjPerso,hNewSuperObjPerso,ulMask,p_stTree)) *p_lValue = 0;')
    for call, obj, active in ((b'fn_vForceActiveAnObject', b'p_stActivateObject', 1),
                              (b'fn_vDesactiveAnObject', b'object', 0)):
        after(proc, b'                %s(%s);' % (call, obj),
              b'''                { extern void oso_teensie_portal(void *,void *,void *,int);
                  oso_teensie_portal(p_SuperObjPerso,%s,p_stTree,%d); }''' % (obj, active))

    after(func, b'extern int oso_eco_running;', b'''extern int oso_tp_running;
extern void oso_tp_sample(void *,void *,void *,void *,int,float);
extern void oso_tp_read(void *,void *,void *,long);''')
    for center, tag in ((1, b'CENTER'), (0, b'RANGE')):
        anchor = b'oso_portal_choices(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,choices,%d);' % center
        replace(func, anchor, b'!oso_tp_running && '+anchor)
        anchor = b'        if (scoped) oso_ai_observe(p_SuperObjPerso,0,"PORTAL_'+tag+b'_SEAT",seat);'
        anchor += b'\n        M_Full_GetSetParam_Float(p_stValue, seat ? MTH_fn_fSquareRootOpt(best) : MTH_C_InfinitPlus);'
        after(func, anchor, b'''        if (oso_tp_running)
            oso_tp_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,%d,
                          M_GetSetParam_xValue(p_stValue));''' % center)
    after(func, b'        if (oso_eco_running) oso_eco_read(p_SuperObjPerso,p_stTree,p_stObject,lValue);',
          b'        if (oso_tp_running) oso_tp_read(p_SuperObjPerso,p_stTree,p_stObject,lValue);')
    before(proc, b'\thPersoGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);\n\thDynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);',
           b'''    { extern int oso_tp_running;
      extern int oso_tp_motion(void *,void *,void *,int);
      if (oso_tp_running && !oso_tp_motion(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,eProcedureId))
          return fn_p_stSkipThisArgument(p_stTree-1); }''')
    after(proc, b'  p_stVector = &M_GetSetParam_stVertexValue( &stParam );', b'''  { extern int oso_tp_running;
    extern int oso_tp_motion(void *,void *,void *,int);
    if (oso_tp_running && !oso_tp_motion(p_SuperObjPerso,hPerso,p_stTree,eProcedureId))
        return p_stTree; }''')
    setter = b'                        fn_vSetHitPointsInit(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));'
    before(proc, setter, b'''                        extern int oso_tp_hp(void *,void *,void *,long);
                        extern void oso_tp_saved(void *,void *,void *,unsigned);
                        if (!oso_tp_hp(p_SuperObjPerso,p_stTree,hPerso,
                            (long)M_GetSetParam_lValue(&stParam))) return p_stTree;''')
    after(proc, setter, b'''                        oso_tp_saved(p_SuperObjPerso,p_stTree,hPerso,
                            (unsigned char)M_GetSetParam_lValue(&stParam));''')
    after(proc, b'          extern int oso_eco_allow(void *,void *,int,const char *);',
          b'          extern int oso_tp_allow(void *,void *,int,const char *);')
    before(proc, b'              && oso_script_exit_map(p_SuperObjPerso,p_stTree,',
           b'''              && oso_tp_allow(p_SuperObjPerso,p_stTree,
              eProcedureId == eProc_ChangeMap, stValue.eType == E_vt_String ? stValue.uParam.szString : NULL)''')
    return edits


def install(checkout):
    for path, data in splices(Path(checkout) / "Rayman2.exe/src").items():
        path.write_bytes(data)
