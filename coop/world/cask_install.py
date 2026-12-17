"""Install after the key, combat and campaign hooks on a fresh checkout."""
from pathlib import Path


def instrument(name, data):
    nl = b"\r\n" if b"\r\n" in data else b"\n"
    if b"oso_cask" in data:
        raise ValueError(f"{name}: existing or partial Cask instrumentation")

    def replace(old, new):
        nonlocal data
        if data.count(old) != 1:
            raise ValueError(f"{name}: missing or ambiguous {old!r}")
        data = data.replace(old, new.replace(b"\n", nl))

    def before(anchor, code):
        replace(anchor, code + b"\n" + anchor)

    def declare(code):
        nonlocal data
        data = (b"#ifdef RAYMAN2_REGRESS\nextern void *oso_cask_running;\n" +
                code + b"\n#endif\n").replace(b"\n", nl) + data

    if name == "GAM/GameEng.c":
        anchor = b'#include "../oso_bast10.h"'
        replace(anchor, anchor + b'\n#include "../oso_cask.h"')
        before(b"        oso_plum_key_tick();", b"        oso_cask_tick();")
        replace(b"            oso_bast10_react(hCharacter);", b"            oso_cask_react(hCharacter);")
    elif name == "AI/Cond.c":
        declare(b"extern int oso_cask_contact(void *,void *,void *,unsigned,unsigned,long *);")
        before(b"            if (oso_plum_key_running && p_SuperObjPerso==oso_plum_key_running &&",
               b"""            if (oso_cask_running && p_SuperObjPerso==oso_cask_running &&
                eCondId==eCond_CollidePersoZDENoWithPersoZDENo &&
                oso_cask_contact(p_stTree,hCharacter1,hCharacter2,ucChannelNumber1,ucChannelNumber2,p_lValue))
                return p_stTree;""")
    elif name == "AI/Intell.c":
        declare(b"extern int oso_cask_step(void *);\nextern void *oso_cask_ref(void *,void *);")
        before(b"    if (oso_plum_key_running && p_SuperObjPerso==oso_plum_key_running)",
               b"""    if (oso_cask_running && p_SuperObjPerso==oso_cask_running)
        M_GetSetParam_p_stEngineObjValue(p_stValue)=
            oso_cask_ref(p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));""")
        before(b"    if (oso_plum_key_running && p_SuperObjPerso==oso_plum_key_running &&",
               b"""    if (oso_cask_running && p_SuperObjPerso==oso_cask_running) {
        int decision=oso_cask_step(p_stTree);
        if (decision<0) {
            M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_STOP);
            return p_stTree;
        }
        if (decision>0) {
            M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_CONTINUE);
            p_stTree=decision==1 ? fn_p_stSkipThisArgument(p_stTree) : p_stTree+decision;
            goto oso_cask_done;
        }
    }""")
        before(b"    ucActionReturn = fn_ucGetActionReturn(p_stValue, p_stTree, ucDepthInit);",
               b"#ifdef RAYMAN2_REGRESS\noso_cask_done:\n#endif")
    elif name == "AI/Procedur.c":
        declare(b"""extern void oso_cask_copy(void *,void *,void *);
extern int oso_cask_collider(void *,void *,int,unsigned,void *);""")
        before(b"        oso_module_copy(hNewSuperObjPerso,p_SuperObjPerso);",
               b"""#ifdef RAYMAN2_REGRESS
        if (oso_cask_running && oso_cask_running==hNewSuperObjPerso)
            oso_cask_copy(hNewSuperObjPerso,p_SuperObjPerso,hChannelSuperObject);
        else
#endif""")
        before(b"        unsigned oso_previous = fn_ucCollSetGetColliderPriority(hCollSet);",
               b"""#ifdef RAYMAN2_REGRESS
        if (oso_cask_running && p_SuperObjPerso==oso_cask_running &&
            !oso_cask_collider(hNewSuperObjPerso,hCollSet,eProcedureId,ucPriority,p_stTree)) return p_stTree;
#endif""")
    else:
        raise ValueError(name)
    return data


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    files = ("GAM/GameEng.c", "AI/Cond.c", "AI/Intell.c", "AI/Procedur.c")
    edits = {src/f: instrument(f, (src/f).read_bytes()) for f in files}
    header = src/"oso_cask.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
