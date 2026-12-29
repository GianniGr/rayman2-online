"""Reversible overlay for a checkout after the native menu installer.

Call install(checkout) at the end of kit setup, or run this file with
CHECKOUT [--remove]. Only already-refreshed translation units are touched.
"""
import argparse
from pathlib import Path


def edits():
    helper = '/* Included in GAM_advset.c after oso_menu.h. JFFTXT persists until replaced;\n * the shorter pause page doesn\'t overwrite the last Multiplayer rows. The\n * AI procedure is the sole JFFTXT writer. Track its last write per slot,\n * including stock text and raw strings that reclaim a slot. */\n#include "AGO/AGO_pub.h"\n\nstatic unsigned char oso_menu_owned[MAX_JFFTXT];\nstatic int oso_menu_owned_count;\n\nstatic int oso_menu_handle(long handle)\n{\n    const tdstPage *pages[] = { &oso_page, &oso_host_page, &oso_join_page };\n    unsigned p;\n    long row;\n    /* Port Options and the other native settings have their own lifetimes. */\n    if (handle < OSO_TITLE) return 0;\n    for (p = 0; p < sizeof pages / sizeof pages[0]; ++p) {\n        if (handle == pages[p]->hTitle) return 1;\n        for (row = 0; row < pages[p]->lNbEntries; ++row)\n            if (handle == pages[p]->a_stEntries[row].hText) return 1;\n    }\n    return 0;\n}\n\nvoid oso_menu_written(unsigned long slot, long handle)\n{\n    int owned;\n    if (slot >= MAX_JFFTXT) return;\n    owned = oso_menu_handle(handle);\n    oso_menu_owned_count += owned - oso_menu_owned[slot];\n    oso_menu_owned[slot] = (unsigned char)owned;\n}\n\nvoid oso_menu_clear_rows(void)\n{\n    MTH3D_tdstVector origin = {0};\n    int slot;\n    if (!oso_menu_owned_count) return;\n    for (slot = 0; slot < MAX_JFFTXT; ++slot) {\n        if (!oso_menu_owned[slot]) continue;\n        oso_menu_owned[slot] = 0;\n        /* Remove the borrowed string too: a later fade can restore alpha. */\n        JFFTXT_vAddText(slot, &origin, NULL, 0);\n    }\n    oso_menu_owned_count = 0;\n}\n\nstatic void oso_menu_leaving_page(const char *action)\n{\n    if (!strcmp(action, "OSO:Back") || !strcmp(action, "OSO:Options"))\n        oso_menu_clear_rows();\n}\n\n/* A final script redraw can follow SetInGameMenu(false) in the same step.\n * Check before safe-area layout, even on draw-only and reconnect frames.\n * The front end runs without the in-game pause flag. */\nvoid oso_menu_before_hud(int in_game_menu)\n{\n    if (oso_menu_owned_count && !in_game_menu && _stricmp(fn_p_szGetLevelName(), "Menu"))\n        oso_menu_clear_rows();\n}\n'
    return {
        "GAM/GAM_advset.c": (
            ('#include "oso_menu.h"', '\n' + helper),
            ('            oso_action(szString);', '\n            oso_menu_leaving_page(szString);'),
        ),
        "AI/Procedur.c": (
            ("    if (eProcedureId != eProc_SetInGameMenu)\n"
             "        return p_stTree;\n"
             "    p_stTree = fn_p_stEvalTree(p_SuperObjPerso, p_stTree, &stParam);",
             """
#ifdef RAYMAN2_ADVANCED_SETTINGS
    if (GAM_g_bInGameMenu && !stParam.uParam.ulValue) {
        extern void oso_menu_clear_rows(void);
        oso_menu_clear_rows();
    }
#endif"""),
            ("    case eProc_JffTxt_Affiche:\n    {", """
#ifdef RAYMAN2_ADVANCED_SETTINGS
        long oso_row_handle;
        extern void oso_menu_written(unsigned long, long);
#endif"""),
            ("        stPosition.xZ = stParam.uParam.a_xVectorValue[2];\n"
             "        p_stNext = fn_p_stEvalTree(p_SuperObjPerso, p_stNext, &stParam);\n"
             "        pszString = fn_szGetStringFromTextOrStringParam(&stParam);", """
#ifdef RAYMAN2_ADVANCED_SETTINGS
        oso_row_handle = stParam.eType == E_vt_Text ? stParam.uParam.lValue : -1;
#endif"""),
            ("        JFFTXT_vAddText(ulStringNumber, &stPosition, (unsigned char *)pszString, xParameter);", """
#ifdef RAYMAN2_ADVANCED_SETTINGS
        oso_menu_written(ulStringNumber, oso_row_handle);
#endif"""),
        ),
        "GAM/GameEng.c": (
            ("    HIE_fn_bSendSPOToFixViewport(&g_stEngineStructure.stFixViewportAttr, GAM_g_ulDisplayMode);", """
#ifdef RAYMAN2_ADVANCED_SETTINGS
    { extern void oso_menu_before_hud(int); oso_menu_before_hud(GAM_g_bInGameMenu); }
#endif"""),
        ),
        "GAM/Engine.c": (
            ("    unsigned char *p_bSaveFlag = &GAM_PC_g_ucMode6SaveFlag;", """
#ifdef RAYMAN2_ADVANCED_SETTINGS
    /* Level change (including reconnect reload), death and shutdown. */
    { extern void oso_menu_clear_rows(void); oso_menu_clear_rows(); }
#endif"""),
        ),
    }


def transform(sources, undo=False):
    """Validate all anchors first. Preserve existing line endings and unrelated edits."""
    changed = {}
    for name, additions in edits().items():
        data = sources[name]
        for anchor, code in additions:
            needle = anchor.encode("ascii")
            if b"\n" in needle and needle not in data:
                needle = needle.replace(b"\n", b"\r\n")
            if data.count(needle) != 1:
                raise ValueError(f"{name}: ambiguous or missing cleanup anchor: {anchor[:60]}")
            end = data.index(needle) + len(needle)
            newline = b"\r\n" if data.startswith(b"\r\n", end) else b"\n"
            insert = code.encode("ascii").replace(b"\n", newline)
            if undo:
                # The inserted lines, not the following stock line, determine
                # the newline convention on removal.
                if not data.startswith(insert, end):
                    raise ValueError(f"{name}: cleanup differs or missing; refusing removal")
                data = data[:end] + data[end + len(insert):]
            else:
                if data.startswith(insert, end):
                    raise ValueError(f"{name}: cleanup already installed")
                data = data[:end] + insert + data[end:]
        changed[name] = data
    return changed



HELD=b'/* Inside GameEng.c. Only reached on a full step where neither the ordinary\n * pause traversal nor gameplay traversal ran (wipe, retry or encounter hold).\n * Retry clears the seat, so oso_local_menu_open() alone cannot identify it. */\nstatic void oso_step_held_multiplayer(void)\n{\n#ifdef RAYMAN2_ADVANCED_SETTINGS\n    extern void *oso_online_pause_page(void);\n    HIE_tdstSuperObject *so, *world=gp_stDynamicWorld;\n    void *page;\n    if (!GAM_g_bInGameMenu || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||\n        (!oso_reconnecting() && !oso_local_menu_open()) ||\n        !world || !world->hGlobalMatrix || !GAM_g_hMainCharacterSO ||\n        !(page=oso_online_pause_page())) return;\n\n    /* Only the current, active, unfreezable root-level menu. Preserve\n     * the stock actor step, its frozen wait and its native input edges.\n     * Do not visit any other unfreezable actors during a world hold. */\n    for (so=world->hFirstElementDyn;so;so=so->hNextBrotherDyn) {\n        tdstEngineObject *obj;\n        AI_tdstMind *mind;\n        if (so->ulTypeOfLinkedObject!=HIE_C_ulActor || so->hFatherDyn!=world ||\n            !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_StandardGame ||\n            !M_ObjectIsActive(obj) || !obj->h_Brain ||\n            !(mind=obj->h_Brain->p_stMind) || !mind->p_stIntelligence ||\n            mind->p_stIntelligence->p_stCurrentComport!=page) continue;\n        if (!obj->h_3dData || !so->hGlobalMatrix || !so->hLocalMatrix ||\n            M_ObjectIsAlreadyTreated(obj) ||\n            fn_ucStandardGameGetPlatFormType(obj->h_StandardGame) ||\n            !(fn_ulStandardGameGetCustomBits(obj->h_StandardGame) & GAM_C_CustBitUnfreezable) ||\n            so==GAM_g_hMainCharacterSO || oso_life_slot(so) || CAM_fn_bSuperObjectIsACamera(so))\n            return;\n        HIE_fn_vInitMatrixStack();\n        HIE_fn_vPushMatrix(world);\n        HIE_fn_vPushMatrix(so);\n        fn_vTreatCharactersInSector(so);\n        HIE_fn_bPopMatrix();\n        HIE_fn_bPopMatrix();\n        return;\n    }\n#endif\n}'

def project(original):
    result=transform(original)
    if transform(result,undo=True)!=original:
        raise ValueError("Non-reversible menu refresh")
    def replace(name,before,after):
        data=result[name]
        if data.count(before)!=1:
            raise ValueError((name,before))
        result[name]=data.replace(before,after)
    menu="GAM/GAM_advset.c"
    replace(menu,b'                        return p_stIntell;',b'                    {\n                        if (c == 2 && oso_version_return == 1) {\n                            oso_notice_mind = p_stBrain->p_stMind;\n                            oso_notice_pages = (AI_tdstComport *)p_stIntell->p_stComport;\n                        }\n                        return p_stIntell;\n                    }')
    replace(menu,b'void oso_detach_menu(void)\n{',b'void oso_detach_menu(void)\n{\n    oso_notice_detach();')
    replace(menu,b'    fn_vFreeTrees();',b'    fn_vFreeTrees();\n    oso_notice_detach();')
    game="GAM/GameEng.c"
    depth=b"                unsigned char depth = p_stNext->ucDepth;"
    replace(menu,depth,depth+b"\n                oso_action(szString);\n                fn_vWriteEntryStates();")
    replace(menu,b"Connected rows 1 and 2 show the roster.",b"Connected rows 1 and 2 request personal recovery.")
    engine=b"void fn_vEngine(void)"
    replace(game,engine,HELD+b"\n\n"+engine)
    ready=b"        if (!oso_life_wiped() && !oso_party_paused() && !oso_reconnecting()) {"
    replace(game,ready,ready.replace(b"if (",b"else if ("))
    close=b"        }\n        }\n        oso_pr_flush();"
    replace(game,close,close.replace(b"        }\n",b"        } else oso_step_held_multiplayer();\n"))
    return result


def install(src):
    result=project({key:(src/key).read_bytes() for key in edits()})
    for name,data in result.items():
        (src/name).write_bytes(data)
