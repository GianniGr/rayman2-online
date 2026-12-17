"""Install on a disposable checkout after campaign, combat and mushroom hooks.

python -B campaign/direct_teleport_install.py CHECKOUT
All anchors are checked before writing. No edits to the kit's shared files.
"""
from pathlib import Path
import sys


def patch(src):
    edits = {}

    def sub(file, old, new):
        path = src / file
        if path not in edits:
            edits[path] = path.read_bytes().replace(b"\r\n", b"\n")
            if b"oso_direct_controller" in edits[path] or b"oso_direct_teleport.h" in edits[path]:
                raise ValueError(f"Existing direct teleport hooks in {file}")
        data = edits[path]
        if data.count(old) != 1:
            raise ValueError(f"Missing or ambiguous direct teleport hook in {file}: {old[:64]!r}")
        edits[path] = data.replace(old, new)

    # The director is a peer-checked byte copy of the kit header.
    director = (src / "oso_director.h").read_bytes()
    for anchor in (b'#include "oso_direct_teleport.h"', b'oso_direct_edge(actor,&edge);',
                   b'oso_direct_reset();', b'!oso_direct_request(actor,next,autosave,literal)'):
        if director.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous direct teleport director hook: {anchor!r}")

    # Only DistanceToPerso, after evaluation, before the existing portal loop.
    anchor = b'        int scoped = oso_portal_choices(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,choices,0);'
    sub("AI/Function.c", anchor, b'''        extern void *oso_direct_controller;
        extern int oso_direct_distance(void *,void *,void *,void *,float *);
        float direct_distance;
        if (p_SuperObjPerso==oso_direct_controller &&
            oso_direct_distance(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,&direct_distance)) {
            M_Full_GetSetParam_Float(p_stValue,direct_distance);
            return p_stTree;
        }
''' + anchor)

    ai = "AI/Intell.c"
    anchor = b'#include "../oso_ai_watch.h"'
    sub(ai, anchor, anchor + b'''
extern void *oso_direct_controller;
extern int oso_direct_step(void *,void *);
extern void *oso_direct_ref(void *,void *,void *);''')
    anchor = b'    ucDepthInit = p_stTree->ucDepth;'
    sub(ai, anchor, b'''    if (p_SuperObjPerso==oso_direct_controller && !oso_direct_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_STOP);
        return p_stTree;
    }
''' + anchor)
    anchor = b'    M_GetSetParam_p_stEngineObjValue(p_stValue) = oso_barrel_target(p_SuperObjPerso,M_GetSetParam_p_stEngineObjValue(p_stValue));'
    sub(ai, anchor, anchor + b'''
    if (p_SuperObjPerso==oso_direct_controller)
        M_GetSetParam_p_stEngineObjValue(p_stValue) =
            oso_direct_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));''')

    proc = "AI/Procedur.c"
    anchor = b'if (OSO_SCRIPT_ALLOWED(hPerso,3,0u)) fn_vSetHitPointsInit ( hPerso, ( unsigned char ) M_GetSetParam_lValue(&stParam)) ;'
    sub(proc, anchor, b'''{
                extern int oso_direct_hp(void *,void *,void *,long);
                if (OSO_SCRIPT_ALLOWED(hPerso,3,0u) &&
                    oso_direct_hp(p_SuperObjPerso,p_stTree,hPerso,(long)M_GetSetParam_lValue(&stParam)))
                    fn_vSetHitPointsInit(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));
            }''')
    anchor = b'            if (mounted<0) return p_stTree;'
    sub(proc, anchor, anchor + b'''
            extern int oso_direct_unlock(void *,void *,void *,unsigned,unsigned long,int);
            extern void oso_direct_written(int);
            int direct=oso_direct_unlock(p_SuperObjPerso,p_stTree,p_stMind,ucArrayId,ulIndex,bState);
            if (direct<0) return p_stTree;''')
    anchor = b'                if (mounted) oso_shell_exit_written(ucArrayId==C_VALID_SET);'
    sub(proc, anchor, anchor + b'''
                if (direct) oso_direct_written(ucArrayId==C_VALID_SET);''')
    return edits


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = src / "oso_direct_teleport.h"
    forest = src / "oso_forest_direct.h"
    if header.exists() or forest.exists():
        raise ValueError("Direct teleport already installed")
    edits = patch(src)
    header.write_bytes(Path(__file__).with_name(header.name).read_bytes())
    forest.write_bytes(Path(__file__).with_name(forest.name).read_bytes())
    for path, data in edits.items():
        if b"\r\n" in path.read_bytes():
            data = data.replace(b"\n", b"\r\n")
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])
