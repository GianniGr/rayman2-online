"""Install after mounted_finish, temple_movie and razor_ending on both peers."""
from pathlib import Path


def overlay(src):
    header = "oso_rodeo_movie.h"
    if (src / header).exists():
        raise ValueError(f"Existing {header}")
    changes = {header: Path(__file__).with_name(header).read_bytes()}
    cond, proc = "AI/Cond.c", "AI/Procedur.c"
    for name in (cond, proc):
        changes[name] = (src / name).read_bytes()
        if b"oso_rodeo_" in changes[name]:
            raise ValueError(f"{name}: existing Rodeo movie hooks")

    def insert(name, anchor, extra, before=False):
        lines = changes[name].splitlines(keepends=True)
        at = [i for i, line in enumerate(lines) if line.strip() == anchor.encode("ascii")]
        if len(at) != 1:
            raise ValueError(f"{name}: missing or ambiguous {anchor}")
        pos = at[0]
        nl = b"\r\n" if lines[pos].endswith(b"\r\n") else b"\n"
        lines.insert(pos if before else pos+1, extra.encode("ascii").replace(b"\n", nl) + nl)
        changes[name] = b"".join(lines)

    insert(cond, "pressed=oso_ski_rescue_button(p_SuperObjPerso,hHandle,p_stTree,1,pressed);",
           """        { extern long oso_rodeo_button(void *,void *,void *,long);
          pressed=oso_rodeo_button(p_SuperObjPerso,hHandle,p_stTree,pressed); }""")
    insert(proc, "AI_v_InternalChangeComportProcedure(p_SuperObjPerso, 0,",
           """    if (p_SuperObjPerso==oso_finish_controller) {
        extern void oso_rodeo_change(void *,void *);
        oso_rodeo_change(p_SuperObjPerso,p_stNext);
    }""", before=True)
    insert(proc, "fn_vSetHitPointsMax(oso_object,ucValue);",
           """            if (oso_finish_proxy && p_SuperObjPerso!=oso_finish_proxy &&
                p_SuperObjPerso!=oso_finish_controller) {
                extern void oso_rodeo_interference(void *);
                oso_rodeo_interference(oso_object);
            }""")
    ask = "GAM_fn_vAskToChangeLevel(destination,(ACP_tdxBool)(eProcedureId==eProc_ChangeMap));"
    insert(proc, ask, """            { extern int oso_rodeo_request(void *,void *,int,const char *,long,const char *);
              if (!oso_rodeo_request(p_SuperObjPerso,p_stTree,eProcedureId==eProc_ChangeMap,
                    stValue.eType==E_vt_String ? stValue.uParam.szString : NULL,
                    stValue.eType==E_vt_Text ? stValue.uParam.lValue : -1,destination))
                  return p_stTree; }""", before=True)
    insert(proc, ask, """            { extern void oso_rodeo_return(void *);
              oso_rodeo_return(p_SuperObjPerso); }""")
    return changes


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    for name, data in overlay(src).items():
        (src / name).write_bytes(data)
