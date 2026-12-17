"""Return a checked source overlay."""
from pathlib import Path

HERE = Path(__file__).resolve().parent
FILES = ("AI/Cond.c", "AI/Function.c",
         "AI/Intell.c", "AI/Procedur.c")


def overlay(src):
    """Call after other campaign/AI installers. No writes to src."""
    original = {name: (src / name).read_bytes() for name in FILES}
    edits = {name: data.replace(b"\r\n", b"\n") for name, data in original.items()}
    if any(b"oso_finish_" in data for data in edits.values()):
        raise ValueError("mounted finish hooks already present")

    def replace(name, old, new):
        key = old.encode("ascii")
        if edits[name].count(key) != 1:
            raise ValueError(f"{name}: missing or ambiguous {old[:80]!r}")
        edits[name] = edits[name].replace(key, new.encode("ascii"))

    def after(name, old, extra):
        replace(name, old, old + "\n" + extra)

    cond, func, intel, proc = FILES
    for file in (cond, func, intel, proc):
        after(file, '#include "AI/AI_types.h"',
              "extern void *oso_finish_controller,*oso_finish_proxy;")
    after(func, "        if (scoped) oso_ai_observe(p_SuperObjPerso,0,\"PORTAL_RANGE_SEAT\",seat);\n"
          "        M_Full_GetSetParam_Float(p_stValue, seat ? MTH_fn_fSquareRootOpt(best) : MTH_C_InfinitPlus);",
          """        if (p_SuperObjPerso==oso_finish_controller) {
            extern int oso_finish_distance(void *,void *,void *,void *,float,int);
            if (!oso_finish_distance(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,
                                     p_stTree,M_GetSetParam_xValue(p_stValue),0)) {
                M_Full_GetSetParam_Float(p_stValue,MTH_C_InfinitPlus);
            }
        }""")
    after(func, "            xReal = fn_xDistanceBetweenPersoAndWP(hNewSuperObjPerso, p_stValue->uParam.p_stEngObjValue);",
          """            if (p_SuperObjPerso==oso_finish_controller) {
                extern int oso_finish_distance(void *,void *,void *,void *,float,int);
                if (!oso_finish_distance(p_SuperObjPerso,hNewSuperObjPerso,
                    p_stValue->uParam.p_stEngObjValue,p_stTree,xReal,1)) xReal=MTH_C_InfinitPlus;
            }""")
    replace(cond, "    case eCond_CollideWithGround:  *p_lValue = (long)((ulSurfState & C_WOT_ulGround)  == C_WOT_ulGround);  return p_stTree;",
            """    case eCond_CollideWithGround:
        *p_lValue=(long)((ulSurfState & C_WOT_ulGround)==C_WOT_ulGround);
        if (p_SuperObjPerso==oso_finish_controller) {
            extern int oso_finish_ground(void *,void *,void *,int);
            *p_lValue=oso_finish_ground(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,(int)*p_lValue);
        }
        return p_stTree;""")
    after(intel, "            oso_direct_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));",
          """    if (p_SuperObjPerso==oso_finish_controller || p_SuperObjPerso==oso_finish_proxy) {
        extern void *oso_finish_ref(void *,void *,void *);
        M_GetSetParam_p_stEngineObjValue(p_stValue)=
            oso_finish_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));
    }""")
    anchor = "    return p_fn_p_stFunctionFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);"
    replace(intel, anchor, """    if (p_SuperObjPerso==oso_finish_controller && eFuncId==158) {
        extern void oso_finish_event(void *,void *,long);
        p_stTree=p_fn_p_stFunctionFunctionPtr(p_SuperObjPerso,p_stTree,p_stValue);
        oso_finish_event(p_SuperObjPerso,p_stTree,M_GetSetParam_lValue(p_stValue));
        return p_stTree;
    }
""" + anchor)
    for target, call, on in (("object", "fn_vDesactiveAnObject", 0),
                             ("p_stActivateObject", "fn_vForceActiveAnObject", 1)):
        after(proc, f"                {call}({target});", f"""                if (p_SuperObjPerso==oso_finish_controller || p_SuperObjPerso==oso_finish_proxy) {{
                    extern void oso_finish_action(void *,void *,void *,int);
                    oso_finish_action(p_SuperObjPerso,p_stTree,{target},{on});
                }}""")
    after(proc, "              oso_mine_movie_killed(p_SuperObjPerso,p_stTree,hKilledObject); }",
          """            if (p_SuperObjPerso==oso_finish_controller) {
                extern void oso_finish_killed(void *,void *,void *);
                oso_finish_killed(p_SuperObjPerso,p_stTree,hKilledObject);
            }""")
    after(proc, "            fn_vSetHitPointsMax(oso_object,ucValue);",
          """            if (p_SuperObjPerso==oso_finish_controller || p_SuperObjPerso==oso_finish_proxy) {
                extern void oso_finish_max(void *,void *,void *,unsigned,int);
                oso_finish_max(p_SuperObjPerso,p_stTree,oso_object,ucValue,0);
            }""")
    after(func, "        p_stObject = oso_special_lum_max(p_SuperObjPerso,p_stObject);\n"
          "        lValue = (long)fn_ucGetHitPointsMax(p_stObject);",
          """        if (p_SuperObjPerso==oso_finish_proxy) {
            extern void oso_finish_max(void *,void *,void *,unsigned,int);
            oso_finish_max(p_SuperObjPerso,p_stTree,p_stObject,(unsigned)lValue,1);
        }""")
    anchor = "                        fn_vSetHitPointsInit(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));"
    replace(proc, anchor, """                        extern int oso_finish_hp(void *,void *,void *,long,int);
                        if (!oso_finish_hp(p_SuperObjPerso,p_stTree,hPerso,
                                           M_GetSetParam_lValue(&stParam),0)) return p_stTree;
""" + anchor + """
                        oso_finish_hp(p_SuperObjPerso,p_stTree,hPerso,M_GetSetParam_lValue(&stParam),1);""")
    # Only the bound controllers delay the first byte until both parameters
    # have been evaluated. Neither script reads the partially written pair.
    after(proc, "    case eProc_SetUsedExitIdentifier:", """        if (p_SuperObjPerso==oso_finish_controller || p_SuperObjPerso==oso_finish_proxy) {
            extern int oso_finish_pair(void *,void *,unsigned,unsigned);
            unsigned char previous;
            p_stTree=fn_p_stEvalTree(p_SuperObjPerso,p_stTree,&stParam);
            previous=stParam.uParam.ucValue;
            p_stTree=fn_p_stEvalTree(p_SuperObjPerso,p_stTree,&stParam);
            if (!g_stEngineStructure.xDemoMode &&
                oso_finish_pair(p_SuperObjPerso,p_stTree,previous,stParam.uParam.ucValue)) {
                g_stEngineStructure.ucPreviousLevel=previous;
                g_stEngineStructure.ucExitIdToQuitPrevLevel=stParam.uParam.ucValue;
            }
            break;
        }""")
    after(proc, "            if (direct<0) return p_stTree;",
          """            extern int oso_finish_unlock(void *,void *,void *,unsigned,unsigned long,int);
            extern void oso_finish_written(int);
            int finish=oso_finish_unlock(p_SuperObjPerso,p_stTree,p_stMind,ucArrayId,ulIndex,bState);
            if (finish<0) return p_stTree;""")
    after(proc, "                if (direct) oso_direct_written(ucArrayId==C_VALID_SET);",
          "                if (finish) oso_finish_written(ucArrayId==C_VALID_SET);")
    anchor = "              && oso_script_exit_map(p_SuperObjPerso,p_stTree,"
    after(proc, "        { extern int oso_script_exit_map(void *,void *,int,const char *);",
          "          extern int oso_finish_map(void *,void *,int,const char *,long,const char *);")
    replace(proc, anchor, """              && oso_finish_map(p_SuperObjPerso,p_stTree,eProcedureId==eProc_ChangeMap,
                  stValue.eType==E_vt_String ? stValue.uParam.szString : NULL,
                  stValue.eType==E_vt_Text ? stValue.uParam.lValue : -1,
                  fn_szGetStringFromTextOrStringParam(&stValue))
""" + anchor)
    for name in FILES:
        if b"\r\n" in original[name]:
            edits[name] = edits[name].replace(b"\n", b"\r\n")
    for name in ("oso_mounted_finish.h", "finish_sites.inc"):
        if (src / name).exists():
            raise ValueError(f"Existing {name}")
        edits[name] = (HERE / name).read_bytes()
    return edits
