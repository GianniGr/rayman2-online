"""After temple_movie_install. Reuse its evaluated operands in both roles."""
from pathlib import Path


def install(src):
    edits = {}

    def after(unit, marker, extra):
        path = src / "AI" / (unit + ".c")
        raw = edits.setdefault(path, path.read_bytes())
        nl = b"\r\n" if b"\r\n" in raw else b"\n"
        marker = marker.encode("ascii")
        if raw.count(marker) != 1:
            raise ValueError(f"{path}: missing or ambiguous {marker}")
        edits[path] = raw.replace(marker, marker + nl + extra.encode("ascii").replace(b"\n", nl))

    for just in (0, 1):
        after("Cond", f"pressed=oso_ski_rescue_button(p_SuperObjPerso,hHandle,p_stTree,{just},pressed);",
              f"""        extern long oso_opening_button(void *,void *,void *,int,long);
        pressed=oso_opening_button(p_SuperObjPerso,hHandle,p_stTree,{just},pressed);""")
    after("Intell", "oso_tm_event(p_SuperObjPerso,p_stTree,M_GetSetParam_lValue(p_stValue));",
          """        extern void oso_opening_event(void *,void *,long);
        oso_opening_event(p_SuperObjPerso,p_stTree,M_GetSetParam_lValue(p_stValue));""")
    after("Procedur", "extern void oso_ski_rescue_bit(void *,void *,void *,unsigned long,unsigned long);",
          """           extern void oso_opening_bit(void *,void *,void *,unsigned long,unsigned long);
           oso_opening_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,
                           fn_ulStandardGameGetCustomBits(hStdGame));""")
    after("Procedur", "oso_mine_movie_killed(p_SuperObjPerso,p_stTree,hKilledObject); }",
          """            { extern void oso_opening_killed(void *,void *,void *);
              oso_opening_killed(p_SuperObjPerso,p_stTree,hKilledObject); }""")
    after("Function", "oso_tm_max(p_SuperObjPerso,p_stTree,p_stObject,(unsigned)lValue,1); }",
          """        { extern void oso_opening_read(void *,void *,void *,unsigned);
          oso_opening_read(p_SuperObjPerso,p_stTree,p_stObject,(unsigned)lValue); }""")
    after("Procedur", "char *destination=fn_szGetStringFromTextOrStringParam(&stValue);",
          """            extern int oso_opening_request(void *,void *,int,const char *,long,const char *);
            if (!oso_opening_request(p_SuperObjPerso,p_stTree,eProcedureId==eProc_ChangeMap,
                    stValue.eType==E_vt_String ? stValue.uParam.szString : NULL,
                    stValue.eType==E_vt_Text ? stValue.uParam.lValue : -1,destination))
                return p_stTree;""")
    after("Procedur", "oso_tm_return(p_SuperObjPerso);",
          """            { extern void oso_opening_return(void *);
              oso_opening_return(p_SuperObjPerso); }""")
    header = src / "oso_opening_prompts.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
