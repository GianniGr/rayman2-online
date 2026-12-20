"""Install the same guarded hooks into each tree; only WGL links oso_pc.c."""
from pathlib import Path


def install(root):
    src = root / "Rayman2.exe/src"

    def edit(path, *pairs):
        data = path.read_bytes()
        for before, after in pairs:
            needle = before.encode("ascii")
            if data.count(needle) != 1:
                raise ValueError(f"{path}: expected one {before!r}")
            data = data.replace(needle, after.encode("ascii"))
        path.write_bytes(data)

    def before(anchor, code):
        return anchor, "#ifdef OSO_WGL_GAMEPAD\n" + code + "\n#endif\n" + anchor

    def after(anchor, code):
        return anchor, anchor + "\n#ifdef OSO_WGL_GAMEPAD\n" + code + "\n#endif"

    edit(src/"GAM/pc_winmain.c",
         before("    if (uMsg == WM_SETFOCUS || uMsg == WM_KILLFOCUS || uMsg == WM_ACTIVATEAPP)",
                """    extern int oso_window_message(HWND,UINT,WPARAM,LPARAM);
    if (oso_window_message(hWnd,uMsg,wParam,lParam)) return 0;"""))
    edit(root/"Rayman2.exe/include/GAM/GAM_advset.h",
         ("GAM_C_lNbAdvancedSettingsTexts      44", "GAM_C_lNbAdvancedSettingsTexts      45"))
    edit(src/"GAM/GAM_advset.c",
         before("static void fn_vPatchMenuModel(AI_tdstScriptAI *p_stIntell)\n{",
                Path(__file__).with_name("oso_video.inc").read_text(encoding="ascii")),
         # Build the native Video route before Host/Join copy their return page.
         before("    fn_vPatchSubPage(&gs_stPortOptions, &oso_page,",
                "    oso_reset_home();"),
         before("    fn_vPatchSubPage(&oso_host_page, &oso_page,",
                "    oso_patch_video(p_stIntell, p_stConfirm, p_stSetup, lSetup);"),
         after('#include "oso_menu.h"', """/* Preserve the logical input rows (Name 5, Labels 6, Info 7).
 * Host and Join have their own seven-row layouts. */
static long oso_home_row(const tdstPage *page, long row)
{
    return page == &oso_page && page->lNbEntries == 6 && row >= 4 ? row + 1 : row;
}"""),
         ("    if (oso_info_row(p_stPage,lEntry)) return C_lStateTitle;",
          """#ifdef OSO_WGL_GAMEPAD
    if (oso_info_row(p_stPage,oso_home_row(p_stPage,lEntry))) return C_lStateTitle;
#else
    if (oso_info_row(p_stPage,lEntry)) return C_lStateTitle;
#endif"""),
         ("            p_stRule[l + 1].uParam.szString = oso_refresh[lEntry - 1];",
          """#ifdef OSO_WGL_GAMEPAD
            p_stRule[l + 1].uParam.szString = oso_refresh[oso_home_row(p_stPage,lEntry) - 1];
#else
            p_stRule[l + 1].uParam.szString = oso_refresh[lEntry - 1];
#endif"""),
         before("    { GAM_C_hGraphicsAnisotropy, gs_szActionAnisotropy, fn_bAnisotropy, NULL },",
                '    { 19044, "R2:Display", NULL, NULL },'),
         before("    if (hText >= OSO_TITLE && hText <= OSO_CAPACITY) return oso_text(hText);",
                '    if (hText==19044) return "/C:TOGGLE FULLSCREEN";'),
         before('    if (szString != NULL && strncmp(szString, "OSO:", 4) == 0)',
                """    if (szString && !strcmp(szString,"R2:Display")) {
        extern void oso_toggle_window(void);
        oso_toggle_window();
        fn_vWriteEntryStates();
        return p_stNext;
    }"""))
    edit(src/"GAM/Basic.c",
         before("void __cdecl GLI_PC_fn_vReadIniString(const char *szSection, const char *szKey,",
                "extern void oso_graphics_option(const char *,const char *,char *,unsigned long,const char *);"),
         after("    FIL_PC_M_ulGetProfileString(szSection, szKey, szReturnBuf, szReturnBuf, ulSize, acPath);",
               "    oso_graphics_option(szSection,szKey,szReturnBuf,ulSize,NULL);"),
         after("    FIL_PC_M_bWriteProfileString(szSection, szKey, szValue, acPath);",
               "    oso_graphics_option(szSection,szKey,NULL,0,szValue);"))
    edit(src/"GAM/GamOpt.c",
         before("unsigned char __cdecl fn_bSaveCurrentGameOptions(void)", """
extern int oso_option(const wchar_t *,int,int);
extern void oso_save_option(const wchar_t *,unsigned long);
static int oso_options_ready;
static void oso_restore_audio(void)
{
    g_stGameOptions.ulMusicVolume=oso_option(L"Music",g_stGameOptions.ulMusicVolume,127);
    g_stGameOptions.ulFxVolume=oso_option(L"Effects",g_stGameOptions.ulFxVolume,127);
    g_stGameOptions.ulVoiceVolume=oso_option(L"Voice",g_stGameOptions.ulVoiceVolume,127);
    oso_options_ready=1;
}"""),
         before("            fn_vValidateAllOption();", "            oso_restore_audio();"),
         after("        g_stGameOptions.ulScreenSize = 0;", "        oso_restore_audio();\n        fn_vValidateAllOption();"),
         after("    g_stGameOptions.ulMusicVolume = ulValue;",
               '    if (oso_options_ready) oso_save_option(L"Music",ulValue);'),
         after("    g_stGameOptions.ulFxVolume = ulValue;",
               '    if (oso_options_ready) oso_save_option(L"Effects",ulValue);'),
         after("        fwrite(&g_stGameOptions.ulVoiceVolume, 1, 4, p_stFile);",
               '        if (oso_options_ready) oso_save_option(L"Voice",g_stGameOptions.ulVoiceVolume);'))
    edit(src/"INO/INO.c",
         before("short __cdecl INO_PC_ReadMouse(INO_tdstDevice *pDevice)\n{",
                Path(__file__).with_name("oso_input.inc").read_text(encoding="ascii")),
         after("    pstMouse = (INO_PC_tdstMouseState *)hDevice->p_stState;",
               """    if (oso_pad_enabled()) {
        /* A failed acquisition or sample is neutral too. */
        pstMouse->lRawX=pstMouse->lRawY=pstMouse->lRawZ=0;
        pstMouse->ulButtons=0;
        if (!oso_input_active(hDevice,1)) return 0;
    }"""),
         after("        } while ((short)i < (short)(unsigned short)hDevice->p_stCaps->ucNbButtons);\n    }",
               "    if (oso_pad_enabled()) pstMouse->ulButtons=oso_mouse_buttons(pstMouse->ulButtons);"),
         before("    if ((INO_PC_lGetStoredValue() & 0x9) == 0x9) {\n        sRead = INO_PC_wFlipBufferIndex(pDevice);",
                "    if (oso_pad_enabled()) sRead=oso_read_interactive(pDevice);\n    else"))
