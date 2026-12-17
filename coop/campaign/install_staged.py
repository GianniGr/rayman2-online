"""Install on a generated PC checkout after campaign.direct_teleport_install.

python -B campaign/install_staged.py CHECKOUT
Only already peer-checked engine hooks are patched. The director remains
a verbatim copy. patch(src) computes edits in memory; install() writes.
"""
from pathlib import Path
import sys


def patch(src):
    edits = {}

    def replace(name, anchor, new):
        path = src / name
        data = edits[path] if path in edits else path.read_bytes()
        if path not in edits and b"oso_staged_" in data:
            raise ValueError(f"Existing staged hook in {name}")
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        # Generated headers sometimes mix CRLF and LF. Preserve existing
        # bytes and use the anchor's actual ending when matching a block.
        if b"\n" in anchor and anchor not in data:
            anchor = anchor.replace(b"\n", nl)
        if data.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous staged hook in {name}: {anchor[:60]!r}")
        edits[path] = data.replace(anchor, new.replace(b"\n", nl))

    def after(name, anchor, extra):
        replace(name, anchor, anchor + b"\n" + extra)

    after("GAM/GameEng.c", b'#include "../oso_director.h"',
          b'#include "GAM/Always.h"\n#include "../oso_staged_teleport.h"')
    after("GAM/Engine.c", b'        { extern void oso_director_reset(void); oso_director_reset(); }',
          b'        { extern void oso_staged_reset(void); oso_staged_reset(); }')
    after("GAM/GameEng.c", b'        oso_poll();', b'        oso_staged_tick();')
    after("GAM/Always.c", b'            if (!oso_source) oso_pool_created(i);',
          b'            { extern void oso_staged_allocated(void *,void *);\n'
          b'              oso_staged_allocated(h_stSuperObject,_hGenerator); }')
    # Keep both the combat and P27 guards; instrument the successful call
    # inside their conditional, not the code that follows the conditional.
    anchor = b'fn_vSetHitPointsInit(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));'
    replace("AI/Procedur.c", anchor, b'''{
                        extern void oso_staged_saved(void *,unsigned);
                        ''' + anchor + b'''
                        oso_staged_saved(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));
                    }''')
    anchor = b'          int allowed = oso_script_exit_map(p_SuperObjPerso,p_stTree,'
    replace("AI/Procedur.c", anchor, b'''          extern int oso_staged_allow(void *,void *,int,const char *);
          int allowed = oso_staged_allow(p_SuperObjPerso,p_stTree,
              eProcedureId == eProc_ChangeMap, stValue.eType == E_vt_String ? stValue.uParam.szString : NULL)
              && oso_script_exit_map(p_SuperObjPerso,p_stTree,''')
    after("AI/Intell.c", b'#include "../oso_ai_watch.h"', b'''extern int oso_staged_running;
extern int oso_staged_step(void *,AI_tdstNodeInterpret *);
extern int oso_staged_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                           AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);''')
    after("AI/Intell.c", b'ComputeActionReturn:', b'''    if (oso_staged_running && !oso_staged_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }''')
    after("AI/Intell.c", b'oso_routed=oso_mushroom_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue);',
          b'''            if (!oso_routed)
                oso_routed=oso_staged_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                           ucIndTabAction>=ucTableNbEntries);''')
    return edits


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = src / "oso_staged_teleport.h"
    if header.exists() or not (src / "oso_driver_binding.h").is_file():
        raise ValueError("Expected generated PC checkout with actors installed and no staged header")
    edits = patch(src)
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])
