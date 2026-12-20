"""Install the Rhop_10 #55 scene after the campaign, ride and combat hooks."""
from pathlib import Path


def overlay(src):
    """Preflight every anchor; preserve other installers' bytes and line endings."""
    header = "oso_razor_ending.h"
    if (src / header).exists():
        raise ValueError("Razor ending already installed")
    changes = {header: Path(__file__).with_name(header).read_bytes()}
    func, proc, action = "AI/Function.c", "AI/Procedur.c", "AI/ActMain.c"

    def insert(name, anchor, code, before=False, case=None):
        if name not in changes:
            changes[name] = (src / name).read_bytes()
            if b"oso_rf_" in changes[name]:
                raise ValueError(f"{name}: existing Razor ending hooks")
        lines = changes[name].splitlines(keepends=True)
        matches = [i for i, line in enumerate(lines) if line.strip() == anchor.encode("ascii")]
        if case:
            scope = None
            selected = []
            for i, line in enumerate(lines):
                if line.strip().startswith(b"case "):
                    scope = line.strip()
                if i in matches and scope == case.encode("ascii"):
                    selected.append(i)
            matches = selected
        if len(matches) != 1:
            raise ValueError(f"{name}: missing or ambiguous Razor ending hook: {anchor}")
        pos = matches[0]
        nl = b"\r\n" if lines[pos].endswith(b"\r\n") else b"\n"
        lines.insert(pos if before else pos+1, code.encode("ascii").replace(b"\n", nl) + nl)
        changes[name] = b"".join(lines)

    # P242: the evaluated comparison, state cap and two HP reads.
    insert("AI/Cond.c", "*p_lValue = (M_GetSetParam_lValue(&stParam1) < M_GetSetParam_lValue(&stParam2));",
           """#ifdef RAYMAN2_REGRESS
                if (lIsFloat==E_vt_Integer && M_GetSetParam_lValue(&stParam1)==28 &&
                    M_GetSetParam_lValue(&stParam2)==6) {
                    extern int oso_razor_launch_gate(void *,void *,void *);
                    *p_lValue=oso_razor_launch_gate(p_SuperObjPerso,oso_water_args,p_stTree);
                }
#endif""")
    insert("AI/Cond.c", "*p_lValue = ((h_State != (tdxHandleToState)0 && "
           "(fn_ucGetStateCustomBits(h_State) & ulMask)) ? TRUE : FALSE);",
           """#ifdef RAYMAN2_REGRESS
            if (*p_lValue && ulMask==1) {
                extern int oso_razor_launch_pose(void *,void *,void *);
                if (oso_razor_launch_pose(p_SuperObjPerso,hNewSuperObjPerso,p_stTree)) *p_lValue=0;
            }
#endif""")
    for maximum, suffix in enumerate(("", "Max")):
        insert(func, f"lValue = (long)fn_ucGetHitPoints{suffix}(p_stObject);",
               f"""#ifdef RAYMAN2_REGRESS
        if (g_ucIsInMacro) {{
            extern long oso_razor_launch_read(void *,void *,void *,long,int);
            lValue=oso_razor_launch_read(p_SuperObjPerso,p_stTree,p_stObject,lValue,{maximum});
        }}
#endif""", case=f"case eFunc_GetHitPoints{suffix}:")

    # Read native HP only inside the successful subtraction branch. No
    # repeated operand evaluation; combat_end still consumes the original token.
    sub = "lValue = (long)fn_ucSubHitPoints(p_stObject, oso_amount);"
    insert(func, sub, "                unsigned rf_before=p_SuperObjPerso==oso_target && oso_token>0"
           " ? fn_ucGetHitPoints(p_stObject) : 0;", before=True)
    insert(func, sub, """                if (!lValue && rf_before) {
                    extern void oso_rf_loss(void *,void *,void *,unsigned,unsigned);
                    oso_rf_loss(p_SuperObjPerso,oso_target,p_stTree,rf_before,oso_amount);
                }""")
    insert(proc, "AI_v_InternalChangeComportProcedure(p_SuperObjPerso, 0,"
           "AI_M_p_stGetIntelligence(p_stMind), p_stIntellComport, 0);",
           """    { extern void oso_rf_call12(void *,void *);
      oso_rf_call12(p_SuperObjPerso,p_stNext); }""", before=True)
    insert(proc, "AI_v_InternalChangeComportProcedure(p_SuperObjPerso, 0,",
           """    { extern void oso_rf_change(void *,void *);
      oso_rf_change(p_SuperObjPerso,p_stNext); }""", before=True)
    for call, obj, on in (("fn_vForceActiveAnObject", "p_stActivateObject", 1),
                          ("fn_vDesactiveAnObject", "object", 0)):
        insert(proc, f"{call}({obj});",
               f"""                {{ extern void oso_rf_action(void *,void *,void *,int);
                  oso_rf_action(p_SuperObjPerso,p_stTree,{obj},{on}); }}""")
    insert(action, "lTimer = fn_lGetActionParamlValue(0, p_SuperObjPerso);",
           """    { extern void oso_rf_wait(void *,void *,long);
      oso_rf_wait(p_SuperObjPerso,p_stTree,lTimer); }""")
    # Temple validation already evaluates the literal and issues the native
    # request. Observe that same call, never a second expression evaluation.
    insert(proc, "GAM_fn_vAskToChangeLevel(destination,(ACP_tdxBool)(eProcedureId==eProc_ChangeMap));",
           """            { extern void oso_rf_request(void *,void *,int,const char *);
              oso_rf_request(p_SuperObjPerso,p_stTree,eProcedureId==eProc_ChangeMap,
                             stValue.eType==E_vt_String ? stValue.uParam.szString : NULL); }""")
    return changes


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    for name, data in overlay(src).items():
        (src / name).write_bytes(data)
