"""Install after Whale, Bast and Cask; preflight every original splice."""
from pathlib import Path


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    header = Path(__file__).with_name("oso_island.h")
    if (src / header.name).exists():
        raise ValueError("Existing island adapter")
    edits = {}

    def replace(name, old, new):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_island" in edits[path]:
                raise ValueError(f"Partial island adapter in {name}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        old = old.replace(b"\n", nl)
        if data.count(old) != 1:
            raise ValueError(f"Ambiguous or missing island anchor: {name} {old!r}")
        edits[path] = data.replace(old, new.replace(b"\n", nl))

    # Both the local and neighboring sectors use this static character
    # test before checking the actor ZDR and its live physical modules.
    old = b"    if ( HIE_fn_SO_bIsNotPickable ( hStaticCharacter ) )"
    replace("GAM/Collisio.c", old, b"""#ifdef RAYMAN2_REGRESS
    extern int oso_island_passage(void *);
    if (oso_island_passage(hStaticCharacter)) return;
#endif
""" + old)
    game = "GAM/GameEng.c"
    old = b'#include "../oso_whale.h"'
    replace(game, old, old + b'\n#include "../oso_island.h"')
    old = b"static int oso_whale_react(HIE_tdstSuperObject *);"
    replace(game, old, old + b"""
static int oso_island_owns(HIE_tdstSuperObject *);
static int oso_island_motion(HIE_tdstSuperObject *);""")
    old = b"if (oso_plum_mirror_owns_animation(hCharacter) || oso_bast10_owns(hCharacter))"
    replace(game, old, b"""if (bNoDisplay && p_stCurrentAnim && !(ulCurrentBits&GAM_C_CustBitNoAnimPlayer) &&
                oso_island_motion(hCharacter)) bNoDisplay=FALSE;
            if (oso_plum_mirror_owns_animation(hCharacter) || oso_bast10_owns(hCharacter) ||
                oso_island_owns(hCharacter))""")
    old = b"if (!oso_whale_react(hCharacter))"
    replace(game, old, b"""if (!(oso_seat() && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
                  oso_island_id(hCharacter)) && !oso_whale_react(hCharacter))""")
    ai = "AI/Intell.c"
    old = b"extern void *oso_whale_running;"
    replace(ai, old, old + b"""
extern void *oso_island_running;
extern void *oso_island_main(void *,void *);
extern int oso_island_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                           AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);""")
    old = b"    if (oso_whale_running==p_SuperObjPerso && eKeyWordId==eKeyWord_MainActor) {"
    replace(ai, old, b"""    if (oso_island_running==p_SuperObjPerso && eKeyWordId==eKeyWord_MainActor) {
        void *hero=oso_island_main(p_SuperObjPerso,p_stTree-1);
        if (hero) {
            M_GetSetParam_p_stEngineObjValue(p_stValue)=hero;
            M_GetSetParam_Type(p_stValue)=E_vt_Perso;
            return p_stTree;
        }
    }
""" + old)
    old = b"            if (oso_routed<0) {"
    replace(ai, old, b"""#ifdef RAYMAN2_REGRESS
            if (!oso_routed && !cNRule && !g_ucIsInMacro)
                oso_routed=oso_island_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                           ucIndTabAction>=ucTableNbEntries);
#endif
""" + old)
    dnm = "GAM/ia_dnm.c"
    old = b"    if (oso_visible || oso_grapple_due(p_stSuperObj) ||"
    replace(dnm, old, b"""    int island_due=0;
#ifdef RAYMAN2_REGRESS
    extern int oso_island_due(void *);
    if (!oso_visible || (ulCurrentBits&GAM_C_CustBitNoAIWhenTooFar))
        island_due=oso_island_due(p_stSuperObj);
#endif
    if (island_due || oso_visible || oso_grapple_due(p_stSuperObj) ||""")
    old = b"|| ((ulCurrentBits & GAM_C_CustBitNoAIWhenTooFar)"
    replace(dnm, old, b"|| (!island_due && (ulCurrentBits & GAM_C_CustBitNoAIWhenTooFar)")
    old = b"    if (oso_scene_hide_actor(_hSprObj) || oso_shell_proxy_hide(_hSprObj) ||"
    replace("HIE/HieDraw.c", old, b"""#ifdef RAYMAN2_REGRESS
    extern int oso_island_hide(void *);
    if (oso_island_hide(_hSprObj)) return;
#endif
""" + old)
    span = b"""        HIE_M_ForEachChildOf(_hSprObj, hChild, i)
        if (HIE_fn_ulGetSuperObjectType(hChild)!=HIE_C_ulActor)
            HIE_fn_vSendCharacterModulesToViewPort(_hVpt, hChild, _DrawMask );"""
    # Scope the cosmetic scale to the character's child draws. The native
    # blended step matrix and the world-space hierarchy stay independent.
    replace("HIE/HieDraw.c", span, b"""#ifdef RAYMAN2_REGRESS
        extern float oso_island_zoom(void *);
        float zoom=oso_island_zoom(_hSprObj);
        POS_tdstCompletePosition *camera=zoom ? g_p_stCurrentInCamCoordsMatrix : NULL;
        POS_tdstCompletePosition saved;
        if (camera) {
            MTH3D_tdstVector x={zoom,0,0},y={0,zoom,0},z={0,0,zoom};
            saved=*camera;
            POS_fn_vSetScaleMatrix(camera,&x,&y,&z);
        }
#endif
""" + span + b"""
#ifdef RAYMAN2_REGRESS
        if (camera) *camera=saved;
#endif""")
    edits[src / header.name] = header.read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
