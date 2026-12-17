"""Install on a disposable generated checkout after world.mushroom_install."""
from pathlib import Path


FILES_TO_EDIT = ("GAM/GameEng.c", "AI/Cond.c", "AI/Intell.c")


def instrument(name, data):
    if b"oso_plum_key" in data:
        raise ValueError(f"{name}: existing or partial Plum_10 key hooks")
    nl = b"\r\n" if b"\r\n" in data else b"\n"

    def replace(before, after):
        nonlocal data
        anchor = before.replace(b"\n", nl)
        if data.count(anchor) != 1:
            raise ValueError(f"{name}: missing or ambiguous {before[:60]!r}")
        data = data.replace(anchor, after.replace(b"\n", nl))

    def append(before, extra):
        replace(before, before + b"\n" + extra)

    if name == "GAM/GameEng.c":
        replace(b'#include "GAM/Actions/SectInfo.h"', b"""#ifdef RAYMAN2_REGRESS
#define D_SectInfo_StructureDefine
#define OSO_PLUM_RECOVERY_ENABLED 1
static void oso_plum_recovery_clear(void);
static void oso_plum_recovery_capture(unsigned,const unsigned long *,void *);
#endif
#include "GAM/Actions/SectInfo.h"
#ifdef RAYMAN2_REGRESS
#undef D_SectInfo_StructureDefine
#endif""")
        append(b'#include "../oso_mushroom.h"',
               b'#include "GAM/ZdxStuff.h"\n#include "../oso_plum_keys.h"\n'
               b'#include "../oso_plum_recovery.h"\n#include "../oso_plum_mirror.h"')
        display = b"            if (!bNoDisplay || (ulCurrentBits & GAM_C_CustBitSoundWhenInvisible))"
        replace(display, b"""#ifdef RAYMAN2_REGRESS
            if (bNoDisplay && p_stCurrentAnim && !(ulCurrentBits&GAM_C_CustBitNoAnimPlayer) &&
                oso_key_gate(hCharacter)==OSO_KEY_VULCA && oso_key_door_due(hCharacter)) bNoDisplay=FALSE;
            if (oso_plum_mirror_owns_animation(hCharacter)) bSkip=TRUE;
            else
#endif
""" + display)
        append(b"        oso_life_sync_roster();", b"        oso_plum_key_tick();")
        append(b"        oso_plum_key_tick();", b"""#ifdef OSO_PLUM_RECOVERY_ENABLED
        oso_plum_recovery_tick();
#endif""")
        replace(b"            oso_combat_react(hCharacter);", b"            oso_plum_key_react(hCharacter);")
    elif name == "AI/Cond.c":
        append(b"extern void oso_barrel_touch(void *,void *,void *);", b"""#ifdef RAYMAN2_REGRESS
extern void *oso_plum_key_running;
extern int oso_plum_key_zde(void *,void *,void *,void *,unsigned,unsigned,long *);
extern int oso_key_reject_candidate(void *,void *,unsigned long);
#endif""")
        append(b"            *p_lValue = (long)((ulMask & ulCustomBits) != 0);", b"""#ifdef RAYMAN2_REGRESS
            if (*p_lValue && oso_plum_key_running==p_SuperObjPerso &&
                oso_key_reject_candidate(p_SuperObjPerso,hNewSuperObjPerso,ulMask)) *p_lValue=0;
#endif""")
        anchor = b"""            if (hCharacter1 && hCharacter2)
                *p_lValue = (long)(fn_bThisZdeFromOneVsThisZdeFromTwo("""
        replace(anchor, b"""#ifdef RAYMAN2_REGRESS
            if (oso_plum_key_running && p_SuperObjPerso==oso_plum_key_running &&
                eCondId==eCond_CollidePersoZDENoWithPersoZDENo &&
                oso_plum_key_zde(p_SuperObjPerso,p_stTree,hCharacter1,hCharacter2,
                                 ucChannelNumber1,ucChannelNumber2,p_lValue))
                return p_stTree;
#endif
""" + anchor)
    elif name == "AI/Intell.c":
        append(b"extern void *oso_barrel_target(void *, void *);", b"""#ifdef RAYMAN2_REGRESS
extern void *oso_plum_key_running;
extern void *oso_plum_key_ref(void *,void *,void *);
extern int oso_plum_key_skip(void *,void *);
#endif""")
        append(b"    M_GetSetParam_p_stEngineObjValue(p_stValue) = oso_barrel_target("
               b"p_SuperObjPerso,M_GetSetParam_p_stEngineObjValue(p_stValue));",
               b"""#ifdef RAYMAN2_REGRESS
    if (oso_plum_key_running && p_SuperObjPerso==oso_plum_key_running)
        M_GetSetParam_p_stEngineObjValue(p_stValue) =
            oso_plum_key_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));
#endif""")
        # Skip only a refused command, never stop the rest of the hero's rule.
        append(b"    ucDepthInit = p_stTree->ucDepth;", b"""#ifdef RAYMAN2_REGRESS
    if (oso_plum_key_running && p_SuperObjPerso==oso_plum_key_running &&
        oso_plum_key_skip(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_CONTINUE);
        p_stTree=fn_p_stSkipThisArgument(p_stTree);
    } else
#endif""")
    else:
        raise ValueError(name)
    return data


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    edits = {src/name: instrument(name, (src/name).read_bytes()) for name in FILES_TO_EDIT}
    for name in ("oso_key_maps.h", "oso_plum_keys.h", "oso_plum_recovery.h", "oso_plum_mirror.h"):
        if (src/name).exists():
            raise ValueError(f"Existing key adapter in {src}")
        edits[src/name] = Path(__file__).with_name(name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
