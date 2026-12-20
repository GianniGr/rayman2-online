"""Install the co-op kit into a disposable clean copy of commit 0379c838."""
from pathlib import Path
import argparse
import shutil
import subprocess
import sys

KIT = Path(__file__).resolve().parent


def guard_script_actions(data):
    """Run after the combat installer so the evaluated object is shared by both policies."""
    header = b"extern int oso_world_guard_action(void *);\nextern void oso_world_script_action(void *, int);\n"
    header += b"extern void oso_razor_recovery_activate(void *,void *);\n"
    kill = b"if (!OSO_SCRIPT_ALLOWED(hKilledObject,0,0u)) return p_stTree;"
    activate = b"fn_vForceActiveAnObject(p_stActivateObject);"
    deactivate = b"fn_vDesactiveAnObject(M_GetSetParam_p_stEngineObjValue(&stValue));"
    if data.count(kill) != 2 or data.count(activate) != 1 or data.count(deactivate) != 1:
        raise ValueError("Missing or ambiguous action hook after combat setup")
    data = data.replace(kill, b"if (oso_world_guard_action(hKilledObject)) return p_stTree;\n            " + kill)
    data = data.replace(activate, b"""if (!oso_world_guard_action(p_stActivateObject)) {
                extern void oso_razor_activate(void *,void *);
                fn_vForceActiveAnObject(p_stActivateObject);
                oso_razor_activate(p_SuperObjPerso,p_stActivateObject && p_stActivateObject->h_StandardGame
                    ? M_GetSuperObject(p_stActivateObject) : NULL);
                oso_razor_recovery_activate(p_SuperObjPerso,p_stActivateObject && p_stActivateObject->h_StandardGame
                    ? M_GetSuperObject(p_stActivateObject) : NULL);
                oso_world_script_action(p_stActivateObject, 1);
            }""")
    return header + data.replace(deactivate, b"""{
            struct tdstEngineObject_ *object = M_GetSetParam_p_stEngineObjValue(&stValue);
            if (!oso_world_guard_action(object)) {
                fn_vDesactiveAnObject(object);
                oso_world_script_action(object, 0);
            }
        }""")


def setup(root, headless=False, staged=False):
    root = root.resolve(strict=True)
    src = root / "Rayman2.exe/src"
    cmake = root / "CMakeLists.txt"
    if not src.is_dir() or b"oso_net.c" in cmake.read_bytes():
        raise ValueError("Expected a fresh game source tree")
    def run(file):
        subprocess.run([sys.executable, "-B", str(KIT / file), str(root)], check=True)
    if not staged:
        run("work/integrate.py")
        run("metrics.py")
        if headless:
            run("null_driver.py")
    for folder in ("actors", "world", "view", "menu", "labels", "life", "targeting"):
        run(folder + "/install.py")
    for name in ("oso.h", "oso_net.c", "oso_net.h"):
        shutil.copyfile(KIT / name, src / name)
    shutil.copyfile(KIT / "labels/oso_join_notice.h", src / "oso_join_notice.h")
    shutil.copyfile(KIT / "net/oso_extra.h", src / "oso_extra.h")
    shutil.copyfile(KIT / "net/oso_vehicle.h", src / "oso_vehicle.h")
    shutil.copyfile(KIT / "net/oso_motion.h", src / "oso_motion.h")
    shutil.copyfile(KIT / "net/oso_retry.h", src / "oso_retry.h")
    shutil.copyfile(KIT / "net/oso_world_ref.h", src / "oso_world_ref.h")
    shutil.copyfile(KIT / "net/oso_level.h", src / "oso_level.h")
    run("campaign/install.py")
    run("checkpoint/install.py")
    run("checkpoint_state/install.py")
    run("scaling/install.py")
    run("combat/install.py")
    from targeting.water_school import install as install_water_school
    install_water_school(root)
    from world.mushroom_install import install as install_mushroom
    install_mushroom(root)
    from world.plum_key_install import install as install_plum_keys
    install_plum_keys(root)
    run("campaign/direct_teleport_install.py")
    run("campaign/install_staged.py")
    run("campaign/morb_fade_install.py")
    run("campaign/colossus_install.py")
    run("campaign/eco_install.py")
    run("targeting/jano_contact_install.py")
    from combat.charge_install import install as install_charge
    install_charge(src)
    actions = src / "AI/Procedur.c"
    actions.write_bytes(guard_script_actions(actions.read_bytes()))
    for name in ("oso_scene.h", "oso_scene.c", "oso_camera_follow.h", "oso_spectator.h",
                 "oso_shell_proxy.h", "oso_ski_view.h", "oso_mine_view.h", "oso_razor_view.h", "oso_bonus_view.h", "oso_learn_children.h"):
        shutil.copyfile(KIT / "view" / name, src / name)
    gameplay = src / "GAM/GameEng.c"
    from world.sector_install import instrument as install_sectors, keep_active, deck_visibility
    for name in ("oso_sector_set.h", "oso_sector_union.h"):
        shutil.copyfile(KIT / "world" / name, src / name)
    data = deck_visibility(install_sectors(gameplay.read_bytes()), animation=True)
    reaction = src / "GAM/ia_dnm.c"
    reaction.write_bytes(deck_visibility(reaction.read_bytes(), animation=False))
    for path, moving in (("GAM/Actions/SectInfo.c", True), ("GAM/Objinit.c", False)):
        file = src / path
        file.write_bytes(keep_active(file.read_bytes(), moving=moving))
    include = b'#include "../oso_view.h"'
    camera = b'        CAM_fn_vCameraManagement();'
    if data.count(include) != 1 or data.count(camera) != 1:
        raise ValueError("Missing or ambiguous spectator camera hook")
    data = data.replace(include, include + b'\n#include "../oso_camera_follow.h"')
    # Keep roster polling and snapshots alive while a disconnected boss
    # fighter has a lease. Do not advance the encounter or its checkpoint.
    for before, after in (
        (b'#include "../oso_combat.h"', b'#include "../oso_shell_proxy.h"\n#include "../oso_ski_view.h"\n#include "../oso_mine_view.h"\n#include "../oso_razor_view.h"\n#include "../oso_combat.h"'),
        (b'#include "../oso_director.h"', b'#include "GAM/Actions/CollSet.h"\n#include "../oso_director.h"\n#include "../oso_learn_children.h"'),
        (b"        oso_view_apply();",
         b"        oso_view_apply();\n"
         b"        if (oso_seat()) {\n"
         b"            unsigned long tick=oso_snapshot_tick();\n"
         b"            unsigned pose=oso_movie_pose(tick,51,50);\n"
         b"            if (pose) oso_learn_children_apply(tick,pose);\n"
         b"        }"),
        (b"        if (g_stEngineStructure.g_hNextMainActor != NULL)",
         b"        oso_shell_proxy_suppress_promotion();\n        oso_ski_view_suppress_promotion();\n"
         b"        oso_mine_view_suppress_promotion();\n        oso_razor_view_suppress_promotion();\n"
         b"        if (g_stEngineStructure.g_hNextMainActor != NULL)"),
        (b"        oso_preview_begin(2);",
         b"        HIE_tdstSuperObject *oso_revealed_shell=oso_shell_proxy_draw_begin();\n"
         b"        OsoSkiDraw oso_revealed_ski=oso_ski_view_draw_begin();\n"
         b"        OsoMineDraw oso_revealed_mine=oso_mine_view_draw_begin();\n        oso_preview_begin(2);"),
        (b"            hCamSector, GAM_g_ulDisplayMode);\n        oso_preview_end();",
         b"            hCamSector, GAM_g_ulDisplayMode);\n        oso_preview_end();\n"
         b"        oso_mine_view_draw_end(oso_revealed_mine);\n"
         b"        oso_ski_view_draw_end(oso_revealed_ski);\n        oso_shell_proxy_draw_end(oso_revealed_shell);"),
        (b"        fn_vUpdateDynamicHierarchy();\n        fn_vKillAllAlwaysInNonActiveSectors();",
         b"        if (!oso_encounter_waiting()) {\n        fn_vUpdateDynamicHierarchy();\n        fn_vKillAllAlwaysInNonActiveSectors();\n        }"),
        (b"        if (bEnabledWrite)\n            MGT_fn_vTreatMagnets();",
         b"        if (bEnabledWrite && !oso_encounter_waiting())\n            MGT_fn_vTreatMagnets();"),
        (b"        oso_actor_tick(hMainChar);\n        oso_expire_generators();\n        oso_scale_enemies();\n        oso_life_sync_roster();",
         b"        oso_actor_tick(hMainChar);\n        oso_life_sync_roster();\n        oso_hub_delegate_tick();\n        oso_expire_generators();\n        oso_rebound_tick();\n        oso_charge_tick();\n        if (!oso_encounter_waiting() && !oso_life_wiped()) {\n        oso_scale_enemies();"),
        (b"        oso_cp_tick();\n        }\n        oso_director_flush();",
         b"        oso_cp_tick();\n#ifdef OSO_HEALTH_RUNTIME\n        oso_health_observe();\n#endif\n"
         b"        }\n        }\n        if (!oso_encounter_waiting() && !oso_life_wiped()) oso_director_flush();"),
    ):
        if data.count(before) != 1:
            raise ValueError("Missing or ambiguous encounter hook " + repr(before))
        data = data.replace(before, after)
    gameplay.write_bytes(data.replace(camera, b'        oso_camera_management();'))
    from view.scene_receipt_profiles import install as install_scene_receipt
    install_scene_receipt(root)
    engine = src / "GAM/Engine.c"
    raw = engine.read_bytes()
    change = b"        fn_vDesInitLevelLoop();         /* 0x004044a0 */\n        fn_vSetLevelName("
    if raw.count(change) != 1:
        raise ValueError("Missing level teardown")
    raw = raw.replace(change, b"#ifdef RAYMAN2_ADVANCED_SETTINGS\n        { extern void oso_detach_menu(void); oso_detach_menu(); }\n#endif\n" + change)
    marker = b"    p_fn_vNetEngine();"
    if raw.count(marker) != 1:
        raise ValueError("Missing engine frame hook")
    # Hand a queued guest transition straight to the outer teardown loop.
    # A final simulation step on the old map can replace the requested mode.
    engine.write_bytes(b'#include "../oso_net.h"\n' + raw.replace(marker, marker + b"""
    oso_frame();
#ifdef RAYMAN2_ADVANCED_SETTINGS
    {
        extern void oso_menu_frame(void);
        oso_menu_frame();
        if (oso_seat() && g_stEngineStructure.eEngineMode == E_EM_ModeChangeLevel) return;
    }
#endif"""))
    # The stock semaphore and engine events otherwise leak across local instances.
    win = src / "GAM/pc_winmain.c"
    raw = win.read_bytes()
    shutil.copyfile(KIT/"menu/oso_text_input.h",win.with_name("oso_text_input.h"))
    wnd = b"    int     iReturnFromHandler = 0;"
    if raw.count(wnd) != 1: raise ValueError("Missing game window hook")
    raw = raw.replace(wnd, wnd + b"""
#ifdef RAYMAN2_ADVANCED_SETTINGS
    if (uMsg == WM_CHAR || uMsg == WM_KEYDOWN || uMsg == WM_PASTE) oso_text_message(uMsg, wParam);
#endif""")
    marker = b'#include "app/regress.h"'
    if raw.count(marker) != 1: raise ValueError("Missing Windows startup header")
    raw = raw.replace(marker, marker + b"""
extern void oso_input_focus(int active);
#ifdef RAYMAN2_ADVANCED_SETTINGS
#include "oso_text_input.h"
#endif
static const char *oso_sync_name(const char *base)
{
    static __declspec(thread) char name[80];
    snprintf(name, sizeof(name), "OSO_%lu_%s", (unsigned long)GetCurrentProcessId(), base);
    return name;
}
""")
    for label in ("EXEFRAMEEVT","EXITEVT","ISDEADEVT","ISPAUSEDEVT","DRAWSEM","MSGBOX","RAYMAN2EXE"):
        needle = ('"' + label + '"').encode()
        if needle not in raw: raise ValueError(label)
        raw = raw.replace(needle, b'oso_sync_name(' + needle + b')')
    # Win32 creates the device on the window thread and draws on the engine thread.
    raw = raw.replace(b"        GAM_PC_fn_vCreateEngineThread();", b"""
        oso_gl_dc = wglGetCurrentDC();
        oso_gl_context = wglGetCurrentContext();
        if (oso_gl_context) wglMakeCurrent(NULL, NULL);
        GAM_PC_fn_vCreateEngineThread();""")
    raw=raw.replace(b"    fn_uiEngineMainLoop();", b"""
    if (oso_gl_context && !wglMakeCurrent(oso_gl_dc,oso_gl_context)) return 1;
    fn_uiEngineMainLoop();""")
    raw=raw.replace(b'#include "app/regress.h"',b'#include "app/regress.h"\nstatic HDC oso_gl_dc;\nstatic HGLRC oso_gl_context;\nstatic volatile LONG oso_mode_pending;')
    # The client may initialize GL after thread startup. Its initial
    # context handle cannot identify the active renderer.
    with cmake.open("ab") as out:
        out.write(b'\nset_property(SOURCE Rayman2.exe/src/GAM/pc_winmain.c APPEND PROPERTY COMPILE_DEFINITIONS OSO_WGL_CLIENT='
                  + (b'0' if headless else b'1') + b')\n')
    # Borderless WGL has no exclusive display mode to surrender on deactivation.
    # Keep simulation and network ticks running. The legacy pause path tears
    # down devices on the message thread, which has no current GL context.
    raw=raw.replace(wnd, wnd+b"""
    if (uMsg == WM_SETFOCUS || uMsg == WM_KILLFOCUS || uMsg == WM_ACTIVATEAPP)
        oso_input_focus(uMsg == WM_SETFOCUS || (uMsg == WM_ACTIVATEAPP && wParam));""")
    # Posted activation messages are intercepted before DispatchMessage.
    marker=b"    case WM_ACTIVATEAPP:\n        if (p_msg->wParam != 0)"
    if raw.count(marker)!=1: raise ValueError("Missing activation dispatch")
    raw=raw.replace(marker,b"    case WM_ACTIVATEAPP:\n        oso_input_focus(p_msg->wParam!=0);\n        if (p_msg->wParam != 0)")
    for signature, guard in (
        (b"unsigned long __cdecl GAM_PC_fn_vEnterPauseOnDeactivate(int iReDispatch)",
         b"if (OSO_WGL_CLIENT) return 1;"),
        (b"int GAM_PC_fn_vRestoreEngineOnActivate(void)", b"if (OSO_WGL_CLIENT) return 1;"),
        (b"unsigned long GAM_PC_fn_vDispatchWmActivate(void)", b"if (OSO_WGL_CLIENT) return 0;"),
        (b"void GAM_PC_fn_vResumeAfterFocusReturn(void)",
         b"if (OSO_WGL_CLIENT) { InterlockedExchange(&oso_mode_pending,1); return; }"),
    ):
        marker=signature+b"\n{"
        if raw.count(marker)!=1: raise ValueError(signature)
        raw=raw.replace(marker, marker+b"\n    "+guard)
    marker=b"    fn_vOneTrame();             /* 0x004049E0 */"
    if raw.count(marker)!=1: raise ValueError("Missing engine frame boundary")
    raw=raw.replace(marker,b"""    if (OSO_WGL_CLIENT && InterlockedExchange(&oso_mode_pending,0) &&
        wglGetCurrentContext() && GLI_PC_fn_bApplyDeferredMode()) {
        GAM_PC_fn_vSetDisplaySize(GLI_fn_lDisplayModeWidth(),GLI_fn_lDisplayModeHeight());
    }
"""+marker)
    # A mode change may have replaced the initial context. Hand the live one
    # back to the window thread before the final GL cleanup.
    marker=b"    SetEvent(GAM_PC_g_hEngineEventIsDead);"
    raw=raw.replace(marker,b"""    if (wglGetCurrentContext()) {
        oso_gl_dc=wglGetCurrentDC();
        oso_gl_context=wglGetCurrentContext();
        wglMakeCurrent(NULL,NULL);
    }
"""+marker)
    marker=b"        GAM_PC_fn_vKillEngineThreadAfterExit();"
    raw=raw.replace(marker,marker+b"\n        if (oso_gl_context) wglMakeCurrent(oso_gl_dc,oso_gl_context);")
    raw=raw.replace(b"        ShowWindow(hWnd, iCmdShow);",b"""        ShowWindow(hWnd, iCmdShow);
        if (getenv("OSO_SHOW_DEMO")) {
            ShowWindow(hWnd, SW_RESTORE);
            SetWindowPos(hWnd, HWND_TOP, 50, 50, 1440, 810, SWP_SHOWWINDOW);
        }""")
    win.write_bytes(raw)
    with cmake.open("ab") as out:
        out.write(b"\n# OpenSpace Online (Windows)\ntarget_sources(Rayman2 PRIVATE Rayman2.exe/src/oso_net.c Rayman2.exe/src/oso_scene.c)\ntarget_link_libraries(Rayman2 PRIVATE ws2_32 opengl32)\n")
    from actors.inert_install import install as install_inert_helpers
    install_inert_helpers(root)
    from walking_install import install as install_walking_guards
    install_walking_guards(root)
    run("campaign/ly_rescue_install.py")
    run("campaign/glob_install.py")
    run("actors/seat_departure_install.py")
    from targeting.bast_barrel_profiles import splices as bast_splices
    for path, data in bast_splices(root / "Rayman2.exe/src").items():
        path.write_bytes(data)
    from view.bast_playback_profiles import install as install_bast_playback
    install_bast_playback(root)
    from view.scene_audio_profiles import install as install_scene_audio
    install_scene_audio(root, guest=not headless)
    from campaign.razor_intermission_install import install as install_razor_observer
    install_razor_observer(root)
    from qa.guide_watch import splices as guide_splices
    for path, data in guide_splices(root / "Rayman2.exe/src").items():
        path.write_bytes(data)
    from campaign.teensie_install import install as install_teensie
    install_teensie(root)
    from world.install import hook_teensie_animation
    gameplay.write_bytes(hook_teensie_animation(gameplay.read_bytes()))
    run("campaign/ball_install.py")
    from campaign.prelude_install import splices as prelude_splices
    for path, data in prelude_splices(src).items():
        path.write_bytes(data)
    from campaign.mounted_finish_install import overlay as finish_overlay
    for name, data in finish_overlay(src).items():
        (src / name).write_bytes(data)
    from campaign.quest_install import install as install_quest
    install_quest(root)
    from campaign.temple_movie_install import overlay as temple_overlay
    for path, data in temple_overlay(src).items():
        path.write_bytes(data)
    from campaign.vulca_movie_install import overlay as vulca_overlay
    for path, data in vulca_overlay(src).items():
        path.write_bytes(data)
    from campaign.glob20_movie_install import overlay as glob20_overlay
    for path, data in glob20_overlay(src).items():
        path.write_bytes(data)
    from campaign.clark_switch_install import install as install_clark_switch
    install_clark_switch(root)
    # Clark inserts its visibility check before Bast extends the shared animation test.
    from world.bast10_install import install as install_bast10
    install_bast10(root)
    from checkpoint_state.wipe_charge_install import install as install_wipe_charge
    install_wipe_charge(root)
    from world.rolling_install import install as install_rolling
    install_rolling(root)
    # Observe the ordinary MAIN fallback after the rider-specific overrides.
    # Installing this first would return P1 before the barrel resolves its rider.
    from world.air_install import install as install_air
    install_air(src)
    from world.earth_install import install as install_earth
    install_earth(root)
    from world.whale_install import install as install_whale
    install_whale(root)
    from world.collapse_install import install as install_collapse
    install_collapse(root)
    from world.cask_install import install as install_casks
    install_casks(root)
    from world.carmen_install import install as install_carmen
    install_carmen(root)
    from world.island_install import install as install_island
    install_island(root)
    from world.chase_install import install as install_chase
    install_chase(root)
    from campaign.plum_relocation_install import install as install_plum_relocation
    install_plum_relocation(root)
    from campaign.opening_prompts_install import install as install_openings
    install_openings(src)
    from campaign.razor_ending_install import install as install_razor_ending
    install_razor_ending(root)
    from campaign.rodeo_movie_install import install as install_rodeo_movie
    install_rodeo_movie(root)
    from campaign.shell_interrupt_install import install as install_shell_interrupt
    install_shell_interrupt(root)
    from world.vent_install import install as install_vents
    install_vents(src)
    from world.plum_expiry_install import install as install_plum_expiry
    install_plum_expiry(src)
    from campaign.astro_board_install import overlay as astro_board
    for path, data in astro_board(src).items():
        (src / path).write_bytes(data)
    from campaign.astro_survivor_install import overlay as astro_survivor
    from campaign.manual_board_install import overlay as manual_board
    from campaign.manual_crash_install import overlay as manual_crash
    for overlay in (astro_survivor, manual_board, manual_crash):
        for path, data in overlay(src).items():
            (src / path).write_bytes(data)
    from wgl.pc import install as install_pc
    install_pc(root)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("checkout", type=Path)
    p.add_argument("--headless", action="store_true", help="Null video for the server/test build only")
    opt = p.parse_args()
    setup(opt.checkout, opt.headless)
