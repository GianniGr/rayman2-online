"""Install the native menu additions into an isolated, clean Windows checkout."""
from pathlib import Path
import argparse


def once(data, old, new):
    if data.count(old) != 1:
        raise ValueError(f"Expected a single menu anchor: {old[:70]}")
    return data.replace(old, new)


def patch(source):
    source = once(source, "#define C_lMaxPageRules         8", "#define C_lMaxPageRules         9")
    source = once(source, "#define C_lMaxCameraRules       16", "#define C_lMaxCameraRules       19")
    source = once(source, "gs_a_p_stAllocated[4 *", "gs_a_p_stAllocated[7 *")
    source = once(source, "C_lMaxStateNodes        (4 *", "C_lMaxStateNodes        (7 *")
    anchor = "static tdstPage gs_stPortOptions = { gs_a_stEntries, C_lNbEntries, GAM_C_hAdvancedSettingsTitle, TRUE };"
    source = once(source, anchor, anchor + '\n#include "oso_menu.h"')
    source = once(source, "    if (lLanguage >= C_lNbLanguages)",
                  "    if (hText >= OSO_TITLE && hText <= OSO_CAPACITY) return oso_text(hText);\n"
                  "    if (lLanguage >= C_lNbLanguages)")
    anchor = "    if (szString != NULL && (strcmp(szString, C_szActionGraphics)"
    source = once(source, anchor, """    if (szString != NULL && strncmp(szString, "OSO:", 4) == 0)
    {
        if (strncmp(szString, "OSO:Refresh", 11) == 0)
        {
            if (!oso_menu_tick(szString[11] - '0'))
                return fn_p_stSwapNextParameter(p_stNext);
            fn_vWriteEntryStates();
        }
        else
        {
            /* Connected rows 1 and 2 show the roster. Ignore their offline
               submenu setups, including the wait, until the next choice. */
            if (oso_online_save_lock && (!strcmp(szString, "OSO:HostGame") || !strcmp(szString, "OSO:JoinGame")))
            {
                unsigned char depth = p_stNext->ucDepth;
                while (!M_IsTheEndOfTree(p_stNext) && p_stNext->ucDepth >= depth)
                    ++p_stNext;
                return p_stNext;
            }
            oso_action(szString);
            fn_vWriteEntryStates();
        }
        return p_stNext;
    }
""" + anchor)
    source = once(source, "p_stTree[l++].uParam.hText = GAM_C_hAdvancedSettingsTitle;",
                  "p_stTree[l++].uParam.hText = OSO_TITLE;")
    source = once(source, "tdstPage *p_stPage = &gs_stPortOptions;", "tdstPage *p_stPage = &oso_page;")
    source = once(source, "    /* the page behaviour: the options page's other rules (its way back to the main menu),",
                  """    fn_vPatchSubPage(&gs_stPortOptions, &oso_page, p_stIntell, p_stOptions, ucConfirmRule, p_stConfirm, lBegin,
                     p_stSetup, lSetup);
    if (!gs_stPortOptions.stComport.ucNbRules)
        return;
    fn_vPatchSubPage(&oso_host_page, &oso_page, p_stIntell, p_stOptions, ucConfirmRule, p_stConfirm, lBegin,
                     p_stSetup, lSetup);
    fn_vPatchSubPage(&oso_join_page, &oso_page, p_stIntell, p_stOptions, ucConfirmRule, p_stConfirm, lBegin,
                     p_stSetup, lSetup);
    if (!oso_host_page.stComport.ucNbRules || !oso_join_page.stComport.ucNbRules)
        return;

    /* the page behaviour: the options page's other rules (its way back to the main menu),""")
    # The two subpages use ordinary page navigation and the same per-frame
    # refresh as Multiplayer. Only these pages send the cancellation action
    # when Escape returns to the parent (before the stock frozen wait).
    anchor = "    fn_bPatchCameraTarget(p_stPage, gp_stDynamicWorld, p_stOptions);\n}\n\n#if defined(USE_SDL)"
    source = once(source, anchor, """    if (oso_multiplayer_page(p_stPage) &&
        !fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, oso_refresh[0]))
    {
        p_stPage->stComport.ucNbRules = 0;
        return;
    }
""" + anchor)
    source = once(source, "    long lWait = fn_lFindFrozenWait(p_stRule), lWaitEnd, l;",
                  """    long lWait = fn_lFindFrozenWait(p_stRule), lWaitEnd, l;
    long cancel = p_stTo == &oso_page && (lSelected == 1 || lSelected == 2) ? 2 : 0;""")
    source = once(source, "fn_p_stNewTree(4 + (lWaitEnd - lWait) + lSetup",
                  "fn_p_stNewTree(4 + cancel + (lWaitEnd - lWait) + lSetup")
    anchor = "    fn_vCopyNodes(p_stNew + 4, p_stRule + lWait, lWaitEnd - lWait,"
    source = once(source, anchor, """    if (cancel)
    {
        p_stNew[4] = p_stRule[lWait];
        p_stNew[4].ucDepth = (unsigned char)(p_stRule[3].ucDepth + 1);
        p_stNew[4].eType = E_ti_Procedure;
        M_eProcedureIdInterpret(&p_stNew[4]) = C_ulProcShellExecute;
        p_stNew[5] = p_stNew[4];
        p_stNew[5].eType = E_ti_String;
        p_stNew[5].uParam.szString = "OSO:Back";
        p_stNew[5].ucDepth++;
    }
    fn_vCopyNodes(p_stNew + 4 + cancel, p_stRule + lWait, lWaitEnd - lWait,""")
    source = once(source, "    l = 4 + (lWaitEnd - lWait);", "    l = 4 + cancel + (lWaitEnd - lWait);")
    # The parent is built after its children. The explicit Back entry can
    # still refer to the parent's static comport and restore its cursor.
    anchor = "        if (szRefresh != NULL || p_stTarget == NULL || p_stTarget->stComport.ucNbRules == 0)"
    source = once(source, anchor, """        if (!szRefresh && p_stTarget == &oso_page)
            lSelected = p_stPage == &oso_join_page ? 2 : 1;
        else if (szRefresh != NULL || p_stTarget == NULL || p_stTarget->stComport.ucNbRules == 0)""")
    # Insert a cancel action immediately before the frozen wait in both back branches.
    anchor = """        if ((p_stCopy = fn_p_stNewTree(lNb)) == NULL)
            return;
        fn_vCopyNodes(p_stCopy, p_stRule, lNb, 0);
        fn_vPatchAffectConstant(p_stCopy, lNb, gs_ulDsgSelected, C_lEntryOptions, C_lEntryWebsite);"""
    source = once(source, anchor, """        if ((p_stCopy = fn_p_stNewTree(lNb + 2)) == NULL)
            return;
        if (fn_bIsWayOut(p_stRule, p_stOptions, p_stIntell))
        {
            long at = fn_lFindFrozenWait(p_stRule);
            fn_vCopyNodes(p_stCopy, p_stRule, at, 0);
            p_stCopy[at] = p_stRule[at];
            p_stCopy[at].eType = E_ti_Procedure;
            M_eProcedureIdInterpret(&p_stCopy[at]) = C_ulProcShellExecute;
            p_stCopy[at + 1] = p_stCopy[at];
            p_stCopy[at + 1].eType = E_ti_String;
            p_stCopy[at + 1].uParam.szString = "OSO:Back";
            p_stCopy[at + 1].ucDepth++;
            fn_vCopyNodes(p_stCopy + at + 2, p_stRule + at, lNb - at, 0);
            lNb += 2;
        }
        else fn_vCopyNodes(p_stCopy, p_stRule, lNb, 0);
        fn_vPatchAffectConstant(p_stCopy, lNb, gs_ulDsgSelected, C_lEntryOptions, C_lEntryWebsite);""")
    anchor = "        p_stRule[l + 1].ucDepth = (unsigned char)(ucDepth + 1);"
    source = once(source, anchor, """        if (szRefresh && oso_multiplayer_page(p_stPage))
            p_stRule[l + 1].uParam.szString = oso_refresh[lEntry - 1];
""" + anchor)
    anchor = """    if (!fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, NULL))
        return;
    fn_bPatchCameraTarget(p_stPage, gp_stDynamicWorld, p_stOptions);"""
    source = once(source, anchor, """    if (!fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, NULL)
        || !fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, oso_refresh[0]))
        return;
    fn_bPatchCameraTarget(p_stPage, gp_stDynamicWorld, p_stOptions);""")
    # Full-opacity information rows are titles: visible but never selectable.
    anchor = "    if (p_stEntry->p_fn_bActive != NULL && !p_stEntry->p_fn_bActive())"
    source = once(source, anchor, "    if (oso_info_row(p_stPage,lEntry)) return C_lStateTitle;\n" + anchor)
    # Keep eight lines between the pause screen counters and inventory icons.
    anchor = "        /* the entry arrays come before the number of lines */"
    source = once(source, anchor, """        if (oso_multiplayer_page(p_stPage) && fn_bIsArrayAffect(p_stNodes, l, lNb)
            && p_stNodes[l + 3].uParam.lValue == 0 && p_stNodes[l + 4].eType == E_ti_Constant
            && ((unsigned long)M_lDsgVarIdInterpret(&p_stNodes[l + 2]) == gs_a_ulDsgLine[0]
                || (unsigned long)M_lDsgVarIdInterpret(&p_stNodes[l + 2]) == gs_a_ulDsgLine[1]))
            p_stNodes[l + 4].uParam.lValue = 225;
""" + anchor)
    # The control page has parallel text and cursor positions. Move only
    # cursor X (the array immediately before cursor Y) to the left margin.
    anchor = "        memmove(p_stNodes + l + 5 + 5 * lMore,"
    source = once(source, anchor, """        if (oso_multiplayer_page(p_stPage) && ulDsg+1==gs_a_ulDsgLine[1]
            && p_stNodes[l+4].eType==E_ti_Constant && p_stNodes[l+4].uParam.lValue==500)
            p_stNodes[l+4].uParam.lValue=32;
""" + anchor)
    for row in ("1", "e"):
        original = f"fn_lEntryLine(lNbEntries, {row});"
        source = once(source, original, f"oso_multiplayer_page(p_stPage) ? 225 + 76 * {row} + (ulDsg==gs_a_ulDsgLine[1] ? 80 : 0) : " + original)
    source = once(source, "gs_ulDsgLastLine, 1, lNbEntries);",
                  "gs_ulDsgLastLine, 1, oso_multiplayer_page(p_stPage) ? lNbEntries-1 : lNbEntries);")
    # A same-map reload can reuse the menu actor. Detach all borrowed
    # script pointers while the outgoing actor is still valid, before the
    # next load releases the generated rules.
    anchor = "static void fn_vFreeTrees(void)"
    source = once(source, anchor, """
typedef struct {
    AI_tdstTreeInterpret *rule;
    AI_tdstNodeInterpret *original, *replacement;
} OsoRuleEdit;
static OsoRuleEdit oso_edits[sizeof(gs_a_p_stAllocated)/sizeof(gs_a_p_stAllocated[0])];
static unsigned oso_edit_count;
static AI_tdstComport *oso_camera_owner;
static AI_tdstTreeInterpret *oso_camera_rules;
static unsigned char oso_camera_count;

void oso_detach_menu(void)
{
    while (oso_edit_count) {
        OsoRuleEdit *edit = &oso_edits[--oso_edit_count];
        if (edit->rule->p_stNodeInterpret == edit->replacement)
            edit->rule->p_stNodeInterpret = edit->original;
    }
    if (oso_camera_owner) {
        oso_camera_owner->p_stRules = oso_camera_rules;
        oso_camera_owner->ucNbRules = oso_camera_count;
        oso_camera_owner = NULL;
    }
}
""" + anchor)
    anchor = "                    p_stComport->p_stRules = p_stPage->a_stCameraRules;"
    source = once(source, anchor, """                    if (!oso_camera_owner) {
                        oso_camera_owner = p_stComport;
                        oso_camera_rules = p_stComport->p_stRules;
                        oso_camera_count = p_stComport->ucNbRules;
                    }
""" + anchor)
    anchor = "                p_stComport->p_stRules[r].p_stNodeInterpret = p_stNew;"
    source = once(source, anchor, """                oso_edits[oso_edit_count].rule = &p_stComport->p_stRules[r];
                oso_edits[oso_edit_count].original = p_stTree;
                oso_edits[oso_edit_count++].replacement = p_stNew;
""" + anchor)
    return source


def install(checkout):
    root = Path(checkout) / "Rayman2.exe"
    src = root / "src" / "GAM" / "GAM_advset.c"
    inc = root / "include" / "GAM" / "GAM_advset.h"
    header = src.with_name("oso_menu.h")
    if header.exists():
        raise ValueError("Install once in a new checkout")
    changes = {}
    save = root / "src" / "GAM" / "GamSave.c"
    ai = root / "src" / "AI" / "Function.c"
    procedure = root / "src" / "AI" / "Procedur.c"
    basic = root / "src" / "GAM" / "Basic.c"
    for path in (src, inc, save, ai, procedure, basic):
        data = path.read_bytes()
        text = data.decode("latin-1").replace("\r\n", "\n")
        if path == src:
            text = patch(text)
        elif path == inc:
            text = once(text, "GAM_C_lNbAdvancedSettingsTexts      27", "GAM_C_lNbAdvancedSettingsTexts      44")
        elif path == basic:
            # A joining client can start in a map whose submap number is
            # zero. Its old state cannot override an explicit host link.
            text = "extern int oso_online_save_lock;\n" + text
            text = once(text, "if (GAM_g_lSubMapNumber == 0)",
                        "if (!oso_online_save_lock && GAM_g_lSubMapNumber == 0)")
        elif path == save:
            text = "int oso_online_save_lock;\n" + text
            for name in ("fn_bPlayerSaveGameAll(void)", "fn_bLevelSaveGameAll(void)",
                         "fn_bLoadPlayerSaveGameAfterLoadLevel(void)", "fn_bLoadLevelSaveGameAfterLoadLevel(void)",
                         "fn_bSaveGameInSlot(unsigned long ulSlotId)", "fn_bLoadGameFromSlot(unsigned long ulSlotId)",
                         "GAM_PC_fn_bDeleteSaveSlot(unsigned int uiSlot)", "GAM_PC_fn_ucErasePrepSaveSlot(unsigned long ulSlotId)",
                         "GAM_PC_fn_ulEraseSaveSlotDir(long lSlotIndex)"):
                anchor = name + "\n{"
                text = once(text, anchor, anchor + "\n    if (oso_online_save_lock) return 0;")
        elif path == ai:
            text = "extern int oso_online_save_lock;\n" + text
            anchor = "            lSlotId = M_GetSetParam_lValue(&stParam);\n\n            switch (eFuncId)"
            text = once(text, anchor, anchor.replace("            switch", "            if (oso_online_save_lock) break;\n            switch"))
        elif path == procedure:
            # The AI interpreter has evaluated its argument. Ignore its local
            # destination during an online client session, including teardown.
            # The server and offline game keep the original transition path.
            text = "extern int oso_online_save_lock;\n" + text
            anchor = "    case eProc_ChangeMapNoAutosave:\n    case eProc_ChangeMap:"
            text = once(text, anchor, anchor + "\n        if (oso_online_save_lock) return p_stTree;")
        changes[path] = text.replace("\n", "\r\n" if b"\r\n" in data else "\n").encode("latin-1")
    changes[header] = Path(__file__).with_name("oso_menu.h").read_bytes()
    changes[header.with_name("oso_destination.h")] = Path(__file__).with_name("oso_destination.h").read_bytes()
    changes[header.with_name("oso_host_menu.h")] = Path(__file__).with_name("oso_host_menu.h").read_bytes()
    for path, data in changes.items():
        path.write_bytes(data)
    print("Installed native Multiplayer page in", root)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    install(parser.parse_args().checkout)
