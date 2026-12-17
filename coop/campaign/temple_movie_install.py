"""Install after mounted_finish_install. Return an overlay, never write src here."""
from pathlib import Path


def overlay(src):
    edits = {}

    def replace(name, old, new):
        path = src / "AI" / (name + ".c")
        raw = edits.setdefault(path, path.read_bytes())
        nl = b"\r\n" if b"\r\n" in raw else b"\n"
        key, value = (x.encode("ascii").replace(b"\n", nl) for x in (old, new))
        if raw.count(key) != 1:
            raise ValueError(f"{path}: missing or ambiguous {old[:64]}")
        edits[path] = raw.replace(key, value)

    def after(name, old, text):
        replace(name, old, old + "\n" + text)

    header = src / "oso_temple_movie.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    after("Function", "                xReal = fn_xDistanceBetweenPersoAndWP(hNewSuperObjPerso, p_stValue->uParam.p_stEngObjValue);",
          """            { extern void oso_tm_range(void *,void *,void *,void *,float);
              oso_tm_range(p_SuperObjPerso,hNewSuperObjPerso,p_stValue->uParam.p_stEngObjValue,p_stTree,xReal); }""")
    after("Procedur", "                fn_vForceActiveAnObject(p_stActivateObject);",
          """                { extern void oso_tm_active(void *,void *,void *);
                  oso_tm_active(p_SuperObjPerso,p_stTree,p_stActivateObject); }""")
    after("Cond", "        pressed=oso_ski_movie_button(p_SuperObjPerso,hHandle,p_stTree,pressed);",
          """        { extern long oso_tm_button(void *,void *,void *,long);
          pressed=oso_tm_button(p_SuperObjPerso,hHandle,p_stTree,pressed); }""")
    anchor = "    return p_fn_p_stFunctionFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);"
    replace("Intell", anchor, """    if (eFuncId==158) {
        extern void oso_tm_event(void *,void *,long);
        p_stTree=p_fn_p_stFunctionFunctionPtr(p_SuperObjPerso,p_stTree,p_stValue);
        oso_tm_event(p_SuperObjPerso,p_stTree,M_GetSetParam_lValue(p_stValue));
        return p_stTree;
    }
""" + anchor)
    after("Procedur", "            fn_vSetHitPointsMax(oso_object,ucValue);",
          """            { extern void oso_tm_max(void *,void *,void *,unsigned,int);
              oso_tm_max(p_SuperObjPerso,p_stTree,oso_object,ucValue,0); }""")
    after("Procedur", "            g_stEngineStructure.ucExitIdToQuitPrevLevel = stParam.uParam.ucValue;",
          """        { extern void oso_tm_pair(void *,void *);
          oso_tm_pair(p_SuperObjPerso,p_stTree); }""")
    after("Function", "        p_stObject = oso_special_lum_max(p_SuperObjPerso,p_stObject);\n"
          "        lValue = (long)fn_ucGetHitPointsMax(p_stObject);",
          """        { extern void oso_tm_max(void *,void *,void *,unsigned,int);
          oso_tm_max(p_SuperObjPerso,p_stTree,p_stObject,(unsigned)lValue,1); }""")
    # Evaluate the destination at the same two existing sites. Validate
    # exactly the argument handed to GAM, inside the ordinary save lock.
    anchor = "        GAM_fn_vAskToChangeLevel(fn_szGetStringFromTextOrStringParam(&stValue), ( ACP_tdxBool ) ( eProcedureId == eProc_ChangeMap ) );"
    replace("Procedur", anchor, """        {
            extern int oso_tm_request(void *,void *,int,const char *,const char *);
            extern void oso_tm_return(void *);
            char *destination=fn_szGetStringFromTextOrStringParam(&stValue);
            if (!oso_tm_request(p_SuperObjPerso,p_stTree,eProcedureId==eProc_ChangeMap,
                    stValue.eType==E_vt_String ? stValue.uParam.szString : NULL,destination))
                return p_stTree;
            GAM_fn_vAskToChangeLevel(destination,(ACP_tdxBool)(eProcedureId==eProc_ChangeMap));
            oso_tm_return(p_SuperObjPerso);
        }""")
    return edits
