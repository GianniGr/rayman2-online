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


def hook_pose_camera(game, draw, always):
    """Keep both native stacks intact outside the physical visual submission."""
    def insert(raw, key, replacement, marker):
        nl = b"\r\n" if b"\r\n" in raw else b"\n"
        block = replacement.replace(b"\n", nl)
        if marker in raw:
            if raw.count(marker) != block.count(marker) or raw.count(block) != 1:
                raise ValueError(f"Partial pose hook: {marker!r}")
            return raw
        if raw.count(key) != 1:
            raise ValueError(f"Missing or ambiguous pose anchor: {key!r}")
        return raw.replace(key, block)

    key = b"    PRF_fn_vStartChrono(PRF_C_ulFctSound, PRF_C_pvMisc);"
    game = insert(game, key, b"    M_IfCanDoFullStep() oso_pose_reset();\n" + key, b"oso_pose_reset")
    key = b"    oso_world_teardown();"
    always = insert(always, key, b"    { extern void oso_pose_reset(void); oso_pose_reset(); }\n" + key,
                    b"oso_pose_reset")
    key = b"    bOnPlatform = FALSE;"
    draw = insert(draw, key, b"""    long oso_actor_cam=HIE_g_lNbMatrixInCameraStack;
    long oso_actor_global=HIE_g_lNbMatrixInStack;
    extern unsigned oso_pose_count,oso_pose_submitting;
    extern void oso_pose_camera(HIE_tdstSuperObject *,POS_tdstCompletePosition *);
""" + key, b"long oso_actor_cam=")
    nl = b"\r\n" if b"\r\n" in draw else b"\n"
    key = (b"        HIE_M_ForEachChildOf(_hSprObj, hChild, i)" + nl +
           b"        if (HIE_fn_ulGetSuperObjectType(hChild)!=HIE_C_ulActor)")
    anchor = key.replace(b"\r\n", b"\n")
    draw = insert(draw, key, b"""        /* Reserve room for all 16 channel nodes and one zoom leaf. */
        if (oso_pose_count && !bOnPlatform &&
#ifdef RAYMAN2_REGRESS
            !camera &&
#endif
            oso_actor_cam>0 && oso_actor_cam<=HIE_C_lMaxMatrixInStack-18 &&
            oso_actor_global>0 && oso_actor_global<=HIE_C_lMaxMatrixInStack-18 &&
            HIE_g_lNbMatrixInCameraStack==oso_actor_cam+1 &&
            HIE_g_lNbMatrixInStack==oso_actor_global+1 &&
            HIE_g_hCurrentMatrix==_hSprObj->hGlobalMatrix &&
            g_p_stCurrentInCamCoordsMatrix==HIE_g_a_stCameraMatrixStack+oso_actor_cam)
            oso_pose_camera(_hSprObj,g_p_stCurrentInCamCoordsMatrix);
""" + anchor, b"oso_pose_camera(_hSprObj,")
    key = b"            HIE_fn_vSendCharacterModulesToViewPort(_hVpt, hChild, _DrawMask );"
    draw = insert(draw, key, key + b"\n        if (oso_pose_submitting) oso_pose_submitting=0;",
                  b"if (oso_pose_submitting) oso_pose_submitting=0;")
    key = b"    HIE_fn_vPushMatrix(hSprObj);"
    draw = insert(draw, key, b"""    long oso_pose_depth=HIE_g_lNbMatrixInCameraStack;
    long oso_pose_global=HIE_g_lNbMatrixInStack;
""" + key, b"long oso_pose_depth=")
    key = b"        fn_vSendOneModuleToViewPort(hVpt, hSprObj, DrawMask);"
    if b"p427_submitted" in draw:
        # Preserve the optional guide's entire conditional as a single unit.
        pair = b"""#ifdef OSO_GUIDE_FIRST_SUBMIT
    {
""" + key + b"""
        if (p427_reveal && HIE_fn_ulGetSuperObjectType(hSprObj)==HIE_C_ulPO)
            p427_submitted=1;
    }
#else
""" + key + b"""
#endif"""
        key = pair.replace(b"\n", b"\r\n") if b"\r\n" in draw else pair
    draw = insert(draw, key, b"""    {
        extern POS_tdstCompletePosition *oso_pose_module(HIE_tdstSuperObject *);
        extern unsigned oso_pose_submitting;
        POS_tdstCompletePosition *top=NULL,*sample;
        if (oso_pose_submitting && hSprObj->ulTypeOfLinkedObject==HIE_C_ulPO &&
            oso_pose_depth>0 && oso_pose_depth<HIE_C_lMaxMatrixInStack &&
            oso_pose_global>0 && oso_pose_global<HIE_C_lMaxMatrixInStack &&
            HIE_g_lNbMatrixInCameraStack==oso_pose_depth+1 &&
            HIE_g_lNbMatrixInStack==oso_pose_global+1 &&
            HIE_g_hCurrentMatrix==hSprObj->hGlobalMatrix &&
            g_p_stCurrentInCamCoordsMatrix==HIE_g_a_stCameraMatrixStack+oso_pose_depth &&
            (sample=oso_pose_module(hSprObj))!=NULL) {
            top=g_p_stCurrentInCamCoordsMatrix;
            g_p_stCurrentInCamCoordsMatrix=sample;
        }
""" + key.replace(b"\r\n", b"\n") + b"""
        if (top) g_p_stCurrentInCamCoordsMatrix=top;
    }""", b"oso_pose_module")
    return game, draw, always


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
    from view.counter_install import instrument as install_counter
    ago = src / "AGO/AGO.c"
    shutil.copyfile(KIT / "world/oso_stage_totals.h", src / "oso_stage_totals.h")
    ago.write_bytes(install_counter(ago.read_bytes()))
    install_pc(root)
    from world.lid_install import install as install_lid
    install_lid(src,owner=True)
    from view.guide_display_install import install as install_guide_display
    install_guide_display(src, cmake, guest=not headless)


    # Apply last: the guide installer verifies unmodified native inputs.
    pose_units = [src / n for n in ("GAM/GameEng.c", "HIE/HieDraw.c", "GAM/Always.c")]
    pose_edits = hook_pose_camera(*(p.read_bytes() for p in pose_units))
    for path, data in zip(pose_units, pose_edits):
        path.write_bytes(data)
    from view.fire_install import install as install_fire
    install_fire(src)


    from menu.recovery_install import install as install_recovery
    install_recovery(src)

    from view.traversal_install import install as install_traversal
    install_traversal(src)
    from targeting.frh_install import install as install_frh
    install_frh(src)
    from world.shaft_install import install as install_shaft
    install_shaft(src)
    from view.presentation_install import install as install_presentation
    install_presentation(src)
    from view.caption_install import install as install_caption
    install_caption(src)

    from targeting.hatch_install import install as install_hatch
    install_hatch(src)

    from world.door_install import install as install_doors
    install_doors(src)
    from campaign.script_target_install import install as install_script_target
    install_script_target(src)
    # Local guest death provenance. Keep the two source trees identical.
    from hashlib import sha256 as _m7_hash
    _m7_file=src/"AI/Procedur.c"
    _m7_raw=_m7_file.read_bytes()
    if _m7_hash(_m7_raw).hexdigest()!="2153f9aab3480f8b0c77788148411811432cce840a627eaa90ec6d9128e47a39":
        raise ValueError("Unexpected M7 procedure source")
    for _old,_new in ((b'       if (ulMask==GAM_C_CustBitNoMechanic && p_SuperObjPerso==hNewSuperObjPerso) {', b'#ifdef OSO_CONTACT_GUEST\n      {\n        extern void oso_m7_write(void *,void *,void *,unsigned long,int);\n        if (ulMask==GAM_C_CustBitNoMechanic || ulMask==GAM_C_CustBitNoAnimPlayer)\n            oso_m7_write(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,\n                         ulMask==GAM_C_CustBitNoMechanic ? 1 : 2);\n      }\n#endif\n       if (ulMask==GAM_C_CustBitNoMechanic && p_SuperObjPerso==hNewSuperObjPerso) {'), (b'      if (ulBitMask & (OSO_CH_READY|OSO_CH_DOWN))', b'#ifdef OSO_CONTACT_GUEST\n      {\n        extern void oso_m7_write(void *,void *,void *,unsigned long,int);\n        if (ulBitMask & (GAM_C_CustBitNoMechanic|GAM_C_CustBitNoAnimPlayer))\n            oso_m7_write(NULL,hNewSuperObjPerso,NULL,0,0);\n      }\n#endif\n      if (ulBitMask & (OSO_CH_READY|OSO_CH_DOWN))'), (b'    HIE_fn_SO_vSetFlags((HIE_tdstSuperObject *)hSPO, ulFlags);', b'#ifdef OSO_CONTACT_GUEST\n      {\n        extern void oso_m7_write(void *,void *,void *,unsigned long,int);\n        if (ulMask==HIE_C_Flag_ulHidden) oso_m7_write(NULL,hSPO,NULL,0,0);\n      }\n#endif\n    HIE_fn_SO_vSetFlags((HIE_tdstSuperObject *)hSPO, ulFlags);'), (b'    HIE_fn_SO_vSetFlags(hNewSuperObjPerso, ulFlags);', b'#ifdef OSO_CONTACT_GUEST\n    unsigned long oso_prior_spo=HIE_fn_SO_ulGetFlags(hNewSuperObjPerso);\n#endif\n    HIE_fn_SO_vSetFlags(hNewSuperObjPerso, ulFlags);\n#ifdef OSO_CONTACT_GUEST\n      {\n        extern void oso_m7_write(void *,void *,void *,unsigned long,int);\n        if (ulMask==HIE_C_Flag_ulHidden)\n            oso_m7_write(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_prior_spo,3);\n      }\n#endif\n')):
        if _m7_raw.count(_old)!=1:
            raise ValueError("M7 procedure anchor drift")
        _m7_raw=_m7_raw.replace(_old,_new)
    _m7_file.write_bytes(_m7_raw)
    # Run after every other GameEng.c installer in both roles.
    _plum_engine=src/"GAM/GameEng.c"
    _plum_raw=_plum_engine.read_bytes()
    _plum_key=b'    if (oso_life_stopped(hCharacter)) return;'
    if _m7_hash(_plum_raw).hexdigest()!="53fd9b27fae80dfcc487585480bb6013b221055b86cf6739e669f05f78b713da" or _plum_raw.count(_plum_key)!=1:
        raise ValueError("Unexpected pre-Plum sector dispatcher")
    _plum_raw=_plum_raw.replace(_plum_key,b'#ifdef OSO_PLUM_RECOVERY_ENABLED\n    if (oso_plum_gap_guard(hCharacter)) return;\n#endif\n    if (oso_life_stopped(hCharacter)) return;')
    if _m7_hash(_plum_raw).hexdigest()!="acc4ad8e46af896fa5386b9e32238a6a5922a8be075a2bb8d87b0caf8e741f46":
        raise ValueError("Unexpected Plum sector dispatcher")
    # Observe the actual native freeze branch after all earlier guards.
    for _old,_new in ((b'#include "../oso_plum_recovery.h"',b'#define OSO_PLUM_NATIVE_WALK 1\n#include "../oso_plum_recovery.h"'),(b'                fn_vTreatCharactersInSector(hSuperObj);\n            }\n            HIE_fn_bPopMatrix();',b'                fn_vTreatCharactersInSector(hSuperObj);\n            }\n#ifdef OSO_PLUM_RECOVERY_ENABLED\n            else if (oso_plum_watch.key)\n                oso_plum_gap_frozen(hSuperObj,hMainChar);\n#endif\n            HIE_fn_bPopMatrix();')):
        if _plum_raw.count(_old)!=1:
            raise ValueError("Unexpected Plum hierarchy")
        _plum_raw=_plum_raw.replace(_old,_new)
    if _m7_hash(_plum_raw).hexdigest()!="5bbc92e720e8d62fc186715920eca3d84caa854da6867d2af3a23fac7578da38":
        raise ValueError("Unexpected frozen Plum walk")
    # Close the watched walk outside both hierarchy traversals.
    for _old,_new in ((b'#define OSO_PLUM_NATIVE_WALK 1', b'#define OSO_PLUM_NATIVE_WALK 1\n#define OSO_PLUM_NATIVE_OFFER 1'), (b'        oso_guide_watch_end();\n#if defined(RAYMAN2_REGRESS) && defined(OSO_CONTACT_GUEST)', b'#ifdef OSO_PLUM_RECOVERY_ENABLED\n        oso_plum_restart_end();\n#endif\n        oso_guide_watch_end();\n#if defined(RAYMAN2_REGRESS) && defined(OSO_CONTACT_GUEST)')):
        if _plum_raw.count(_old)!=1:
            raise ValueError("Unexpected Plum restart hook")
        _plum_raw=_plum_raw.replace(_old,_new)
    if _m7_hash(_plum_raw).hexdigest()!="dd99aeb977d82d2dffda6903f0d4f0c9e960d8545ffdecf605362749a4558ebc":
        raise ValueError("Unexpected Plum restart projection")
    _plum_engine.write_bytes(_plum_raw)
    # Apply the Mine writer between the guide and pause installers.
    _mine_path=src/"AI/Procedur.c"
    _mine_raw=_mine_path.read_bytes()
    _mine_key=b'        oso_hp_token=oso_operand_end(p_SuperObjPerso,oso_hp_actor,ucValue,oso_hp_token);'
    if _m7_hash(_mine_raw).hexdigest()!="5f822987618a7227ff66d0d525c8d09ac57c3d4b0c6a3bcf20d2b002c4a69f1a" or _mine_raw.count(_mine_key)!=1:
        raise ValueError("Unexpected pre-Mine damage writer")
    _mine_raw=_mine_raw.replace(_mine_key,b'#ifdef RAYMAN2_REGRESS\n        if (oso_hp_token<0 && ucValue==3) {\n            extern int oso_mine_loss_permit(void *,void *,void *,unsigned);\n            if (oso_mine_loss_permit(p_SuperObjPerso,oso_hp_actor,p_stTree,ucValue))\n                oso_hp_token=0;\n        }\n#endif\n        oso_hp_token=oso_operand_end(p_SuperObjPerso,oso_hp_actor,ucValue,oso_hp_token);')
    if _m7_hash(_mine_raw).hexdigest()!="95a9ada95cf125146e8afddb1a0395d01bb3115a5b750e41cc6ec4c2ce46a66f":
        raise ValueError("Unexpected Mine damage writer")
    _mine_path.write_bytes(_mine_raw)
    # P654: final native pass
    def transform(units, changes, before, after, reverse=False, prefix=""):
        from hashlib import sha256
        if reverse:
            before, after = after, before
        out = dict(units)
        for name,pairs in changes.items():
            raw = out[prefix+name]
            if sha256(raw).hexdigest() != before[name]:
                raise ValueError("P654 input drift: "+name)
            for a,b in (reversed(pairs) if reverse else pairs):
                old,new = (b,a) if reverse else (a,b)
                if raw.count(old) != 1:
                    raise ValueError("P654 anchor drift: "+name+repr(old[:80]))
                raw = raw.replace(old,new)
            if sha256(raw).hexdigest() != after[name]:
                raise ValueError("P654 output drift: "+name)
            out[prefix+name] = raw
        return out


    def apply(src, changes, before, after, reverse=False):
        paths = {name:src/name for name in changes}
        old = {name:p.read_bytes() for name,p in paths.items()}
        new = transform(old, changes, before, after, reverse)
        written = []
        try:
            for name,p in paths.items():
                if p.read_bytes() != old[name]:
                    raise ValueError("P654 concurrent change: "+name)
                written.append(name)
                p.write_bytes(new[name])
        except Exception:
            for name in reversed(written):
                paths[name].write_bytes(old[name])
            raise


    apply(src, {'GAM/GAM_advset.c': [(b'    long l = 0, lAdded = 0, lMore = lNbEntries - 1, e;', b'    long l = 0, lAdded = 0, lMore = lNbEntries - 1, e;\n    const char *level = fn_p_szGetLevelName();\n    int pausePort = p_stPage == &gs_stPortOptions && level && *level && _stricmp(level, "Menu");'), (b'if (oso_multiplayer_page(p_stPage) && fn_bIsArrayAffect(p_stNodes, l, lNb)', b'if ((pausePort || oso_multiplayer_page(p_stPage)) && fn_bIsArrayAffect(p_stNodes, l, lNb)'), (b'                        return p_stIntell;', b'                        {\n                            extern void oso_pause_bind(void *);\n                            const char *level = fn_p_szGetLevelName();\n                            if (level && *level && _stricmp(level, "Menu"))\n                                oso_pause_bind(p_stSO);\n                        }\n                        return p_stIntell;'), (b'void oso_menu_before_hud(int in_game_menu)\n{', b'void oso_menu_before_hud(int in_game_menu)\n{\n    extern void oso_pause_before_hud(int);\n    oso_pause_before_hud(in_game_menu);'), (b'fn_lEntryLine(lNbEntries, 1);', b'(pausePort ? 225 + 72 * 1 : fn_lEntryLine(lNbEntries, 1));'), (b'fn_lEntryLine(lNbEntries, e);', b'(pausePort ? 225 + 72 * e : fn_lEntryLine(lNbEntries, e));')], 'AI/Procedur.c': [(b'    AGO_vAddParticle(ulEffectType, &stVec1, &stVec2, hVisualMaterial, xValue);', b'    AGO_vAddParticle(ulEffectType, &stVec1, &stVec2, hVisualMaterial, xValue);\n#ifdef RAYMAN2_ADVANCED_SETTINGS\n    if (ulEffectType == 125) {\n        extern void oso_pause_icon(void *, float, void *);\n        oso_pause_icon(p_SuperObjPerso, xValue, hVisualMaterial);\n    }\n#endif'), (b'        oso_menu_written(ulStringNumber, oso_row_handle);', b'        oso_menu_written(ulStringNumber, oso_row_handle);\n        if (ulStringNumber == 9 || ulStringNumber == 10) {\n            extern void oso_pause_text(void *, unsigned long, long);\n            oso_pause_text(p_SuperObjPerso, ulStringNumber, oso_row_handle);\n        }'), (b'        JFFTXT_vExtendText(ulStringNumber, ulID, xParameter);', b'#ifdef RAYMAN2_ADVANCED_SETTINGS\n        if (ulStringNumber == 9 || ulStringNumber == 10) {\n            extern void oso_pause_extend(void *, unsigned long, unsigned long, float);\n            oso_pause_extend(p_SuperObjPerso, ulStringNumber, ulID, xParameter);\n        } else\n#endif\n            JFFTXT_vExtendText(ulStringNumber, ulID, xParameter);')], 'AGO/AGO.c': [(b'AGO_JFFTXT AGO_g_JFFTXT[MAX_JFFTXT];     /* 0x004E1080 */', b'AGO_JFFTXT AGO_g_JFFTXT[MAX_JFFTXT];     /* 0x004E1080 */\n\n/* Only the in-level actor identified by the advanced menu builder may\n * claim these writes. Icon and text indices belong to separate tables. */\n#include <string.h>\nstatic void *oso_pause_actor;\nstatic int oso_pause_seen;\nstatic void *oso_pause_material[7];\nstatic unsigned char *oso_pause_string[2];\nstatic char oso_pause_value[2][10];\n\nvoid oso_pause_bind(void *actor)\n{\n    oso_pause_actor = actor;\n    oso_pause_seen = 0;\n    memset(oso_pause_material, 0, sizeof oso_pause_material);\n    memset(oso_pause_string, 0, sizeof oso_pause_string);\n}\n\nstatic int oso_pause_box(int i)\n{\n    const AGO_Icone *p = &AGO_g_TheIcones[i];\n    int x = 7 + 10 * (i - 15);\n    if (!p->Material || p->Transparency != 255) return 0;\n    if (i >= 15 && i <= 18)\n        return p->Coords[0] == x && p->Coords[1] == 80 &&\n               p->Coords[2] == x+8 && p->Coords[3] == 92;\n    if (i == 20)\n        return p->Coords[0] == 7 && p->Coords[1] == 12 &&\n               p->Coords[2] == 15 && p->Coords[3] == 24;\n    return i == 21 && p->Coords[0] == 70 && p->Coords[1] == 12 &&\n           p->Coords[2] == 76 && p->Coords[3] == 20;\n}\n\n/* Called after the synchronous type-125 AddIcone write. */\nvoid oso_pause_icon(void *actor, float number, void *material)\n{\n    int i;\n    if (!oso_pause_actor || actor != oso_pause_actor || !(GAM_g_bInGameMenu || oso_pause_seen) ||\n        !(number >= 15 && number <= 21)) return;\n    i = (int)number;\n    if (number == i && oso_pause_box(i) && AGO_g_TheIcones[i].Material == material)\n        oso_pause_material[i-15] = material;\n}\n\nstatic int oso_pause_total(int i)\n{\n    const AGO_JFFTXT *p = &AGO_g_JFFTXT[i];\n    const char *s = (const char *)p->pString;\n    int digits = 0;\n    if (!s || p->ucTransparency != 255 || p->bWaveEffect ||\n        (p->bOther & ~JFFTXT_FADEIN) || p->vPos.xX != (i == 9 ? 150 : 760) ||\n        p->vPos.xY != 155 || p->vPos.xZ != 15) return 0;\n    while (digits < 4 && *s >= \'0\' && *s <= \'9\') { ++digits; ++s; }\n    return digits && (i == 9 ? (!strcmp(s, ";999") || !strcmp(s, ";1000"))\n                             : !strcmp(s, ";80"));\n}\n\nvoid oso_pause_text(void *actor, unsigned long i, long handle)\n{\n    unsigned char *s;\n    if (!oso_pause_actor || actor != oso_pause_actor || !(GAM_g_bInGameMenu || oso_pause_seen) ||\n        !((i == 9 && handle == 20543) || (i == 10 && handle == 20539)) ||\n        !oso_pause_total(i)) return;\n    s = AGO_g_JFFTXT[i].pString;\n    oso_pause_string[i-9] = s;\n    /* At most four digits, the separator, four digits and NUL. */\n    memcpy(oso_pause_value[i-9], s, strlen((const char *)s) + 1);\n}\n\n/* The stock AddText is followed by Extend(2,0). Preserve only that\n * same-actor decoration; the native mutator invalidates all other claims. */\nvoid oso_pause_extend(void *actor, unsigned long i, unsigned long id, float value)\n{\n    unsigned char *keep = NULL;\n    if (actor == oso_pause_actor && (i == 9 || i == 10) && id == 2 && value == 0)\n        keep = oso_pause_string[i-9];\n    JFFTXT_vExtendText(i, id, value);\n    if (keep) oso_pause_string[i-9] = keep;\n}\n\n/* Before safe-area grouping. A close can precede a final script write.\n * Drain once, only after an observed menu and return to unfrozen play. */\nvoid oso_pause_before_hud(int menu)\n{\n    int i;\n    MTH3D_tdstVector origin = {0};\n    if (!oso_pause_actor) return;\n    if (menu) { oso_pause_seen = 1; return; }\n    if (!oso_pause_seen || GAM_g_bEngineFrozen) return;\n    oso_pause_seen = 0;\n    for (i = 9; i <= 10; ++i) {\n        unsigned char *s = oso_pause_string[i-9];\n        oso_pause_string[i-9] = NULL;\n        if (s && s == AGO_g_JFFTXT[i].pString && oso_pause_total(i) &&\n            !strcmp((const char *)s, oso_pause_value[i-9]))\n            JFFTXT_vAddText(i, &origin, NULL, 0);\n    }\n    for (i = 15; i <= 21; ++i) {\n        void *mat = oso_pause_material[i-15];\n        oso_pause_material[i-15] = NULL;\n        if (mat && mat == AGO_g_TheIcones[i].Material && oso_pause_box(i))\n            AGO_g_TheIcones[i].Transparency = 0;\n    }\n}'), (b'void __cdecl AGO_vInit(void)\n{', b'void __cdecl AGO_vInit(void)\n{\n    oso_pause_bind(NULL);'), (b'    AGO_g_TheIcones[lIdx].Transparency = (long)V2[2];', b'    AGO_g_TheIcones[lIdx].Transparency = (long)V2[2];\n    if (lIdx >= 15 && lIdx <= 21) oso_pause_material[lIdx-15] = NULL;'), (b'        p = &(AGO_g_JFFTXT[StringNumber]);\n        p->pString = (char *)pszString;', b'        p = &(AGO_g_JFFTXT[StringNumber]);\n        if (StringNumber == 9 || StringNumber == 10) oso_pause_string[StringNumber-9] = NULL;\n        p->pString = (char *)pszString;'), (b'        p = &(AGO_g_JFFTXT[StringNumber]);\n\n        switch(ID)', b'        p = &(AGO_g_JFFTXT[StringNumber]);\n        if (StringNumber == 9 || StringNumber == 10) oso_pause_string[StringNumber-9] = NULL;\n\n        switch(ID)'), (b'        p = &(AGO_g_JFFTXT[StringNumber]);\n\n        if (p->pString != NULL)', b'        p = &(AGO_g_JFFTXT[StringNumber]);\n        if (StringNumber == 9 || StringNumber == 10) oso_pause_string[StringNumber-9] = NULL;\n\n        if (p->pString != NULL)')]}, {'GAM/GAM_advset.c': '9faeb04e93598abd609eafd41ce0cedd5cac530d8f725b62a6c2732c74d57d49', 'AI/Procedur.c': '95a9ada95cf125146e8afddb1a0395d01bb3115a5b750e41cc6ec4c2ce46a66f', 'AGO/AGO.c': 'c2523955ca4b7d9ac33a709aadeb459987b77e49159985b0c9742d29e1211b81'}, {'GAM/GAM_advset.c': 'f3de29c0fb58b13fcfc1ac348b09e52f84b7fa2067e0f6484bbf866fe27c3f63', 'AI/Procedur.c': '146a75c784e25796cefa4aa34472542bc0654f8d32a993b6d7361f3df57db357', 'AGO/AGO.c': 'c7d40f761aa74952737266b60818f37654191a90edf80097254a91074d9d3caa'})


    install_lid(src)
    apply(src, {'GAM/GameEng.c': [(b'/* Observe only the actual return of AllocateAlways', b'/* Learn_30. Keep the two GenerateObject receipts until this visit ends.\n * d5 is an engine-owned link, never authority to dereference a pool slot. */\ntypedef struct {\n    OsoHatchSpawn birth;\n    AI_tdstMind *parent;\n    AI_tdstDsgMem *parent_mem,*child_mem;\n    OsoChargePilot contact[3];\n    unsigned long rank;\n} OsoMarker665;\nstatic OsoMarker665 oso_marker665[2];\n\nstatic int oso_marker_index(HIE_tdstSuperObject *so)\n{\n    MS_tdxHandleToStandardGame st=oso_std(so);\n    MTH3D_tdstVector *v;\n    double x,y,z;\n    int second;\n    if (!st || st->otObjectFamilyType!=23 || st->otObjectModelType!=29 ||\n        (st->otObjectPersonalType!=46 && st->otObjectPersonalType!=47) ||\n        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||\n        st->eInitFlagWhenDeadOrTaken || st->ucHitPoints || st->ucHitPointsMax || st->ucPlatFormType ||\n        st->h_SuperObject!=so || !so->hGlobalMatrix || so->hFatherDyn!=gp_stDynamicWorld ||\n        HIE_fn_SO_bIsSuperimposed(so) || strcmp(g_stEngineStructure.szLevelName,"Learn_30")) return -1;\n    second=st->otObjectPersonalType==47;\n    v=POS_fn_p_stGetTranslationVector(so->hGlobalMatrix);\n    x=v->xX-(second ? -97.053391 : -28.011198);\n    y=v->xY-(second ? 270.091553 : 224.184601);\n    z=v->xZ-(second ? 1.948427 : -2.826459);\n    return x*x+y*y+z*z<.000001 ? second : -1;\n}\n\nstatic int oso_marker_rest(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *child)\n{\n    MTH3D_tdstVector *a=POS_fn_p_stGetTranslationVector(actor->hGlobalMatrix);\n    MTH3D_tdstVector *b=POS_fn_p_stGetTranslationVector(child->hGlobalMatrix);\n    return b->xX==a->xX && b->xY==a->xY && b->xZ==a->xZ+1.f;\n}\n\n/* The callback runs before the parent assigns d5 and child.d0. */\nstatic void oso_marker_birth(HIE_tdstSuperObject *actor,tdstEngineObject *model,\n    HIE_tdstSuperObject *child,AI_tdstNodeInterpret *next,uint64_t before)\n{\n    int site,rank;\n    AI_tdstMind *m,*prototype;\n    AI_tdstNodeInterpret *t;\n    MS_tdxHandleToStandardGame st;\n    OsoHatchSpawn s={0};\n    if (!actor || oso_seat() || (site=oso_marker_index(actor))<0) return;\n    oso_marker665[site]=(OsoMarker665){0};\n    if (!model || !child || !gp_stDynamicWorld || !g_stEngineStructure.g_hMainActor ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro ||\n        !(m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(actor))) || m->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(m,6,1,1,1)) || next!=t+219 || !oso_hatch_shape(t,258,0x45856ccau) ||\n        t[212].uParam.p_stEngObjValue!=model || !(st=model->h_StandardGame) ||\n        st->otObjectPersonalType!=10 || st->otObjectFamilyType!=9 || st->otObjectModelType!=10 ||\n        !(st->ucMiscFlags&GAM_C_Always) || !(prototype=oso_bast_mind(model)) ||\n        !(s.model=prototype->p_stAIModel) || t[226].uParam.p_stModel!=s.model ||\n        (rank=oso_hatch_index(child,9,10))<0 || !oso_marker_rest(actor,child) ||\n        !(s.serial=oso_bast_barrel_serial(rank,child,actor)) || s.serial!=before+1 ||\n        !(s.mind=oso_bast_mind(HIE_fn_hGetSuperObjectObject(child))) ||\n        s.mind==prototype || s.mind->p_stAIModel!=s.model || !m->p_stDsgMem || !s.mind->p_stDsgMem ||\n        s.mind->p_stDsgMem==prototype->p_stDsgMem) return;\n    s.actor=child;\n    s.generator=actor;\n    s.world=gp_stDynamicWorld;\n    s.ray=g_stEngineStructure.g_hMainActor;\n    s.visit=oso_scene_visit();\n    s.submap=g_stEngineStructure.lSubMapNumber;\n    oso_marker665[site].birth=s;\n    oso_marker665[site].parent=m;\n    oso_marker665[site].parent_mem=m->p_stDsgMem;\n    oso_marker665[site].child_mem=s.mind->p_stDsgMem;\n    oso_marker665[site].rank=rank;\n}\n\nstatic int oso_marker_pair(const OsoMarker665 *r,int site)\n{\n    const OsoHatchSpawn *s=&r->birth;\n    HIE_tdstSuperObject *d0,*d5;\n    AI_tdstDsgMem *p,*c;\n    AI_tdstNodeInterpret *fly;\n    AI_tdstComport *phases;\n    if (!s->serial || s->world!=gp_stDynamicWorld || s->ray!=g_stEngineStructure.g_hMainActor ||\n        s->visit!=oso_scene_visit() || s->submap!=g_stEngineStructure.lSubMapNumber ||\n        g_stAlways.ulMaxNumberOfAlways>1024 ||\n        s->serial!=oso_hatch_live(r->rank,s->actor,s->generator)) return 0;\n    for (unsigned long j=0;j<g_stAlways.ulMaxNumberOfAlways;j++)\n        if (j!=r->rank && g_stAlways.d_hAlwaysGenerator[j]==s->generator) return 0;\n    if (oso_hatch_index(s->actor,9,10)!=(int)r->rank || s->actor->hFatherDyn!=s->world ||\n        oso_std(s->actor)->eInitFlagWhenDeadOrTaken || HIE_fn_SO_bIsSuperimposed(s->actor) ||\n        !oso_hatch_unique(s->generator,47+site) || oso_marker_index(s->generator)!=site ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->generator))!=r->parent ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->actor))!=s->mind ||\n        s->mind->p_stAIModel!=s->model || !oso_bast_fields(r->parent,33,9) ||\n        !oso_bast_fields(s->mind,51,11)) return 0;\n    p=r->parent->p_stDsgMem;\n    c=s->mind->p_stDsgMem;\n    if (p!=r->parent_mem || c!=r->child_mem || p->p_cDsgMemBuffer==c->p_cDsgMemBuffer ||\n        !oso_cage_lum_field(p,0,0,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(p,1,32,eDsgVarType_Boolean,0,1) || p->p_cDsgMemBuffer[32]!=1 ||\n        !oso_cage_lum_field(p,5,16,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(c,0,50,eDsgVarType_0To255,0,1) || c->p_cDsgMemBuffer[50]!=3) return 0;\n    memcpy(&d0,p->p_cDsgMemBuffer,sizeof d0);\n    memcpy(&d5,p->p_cDsgMemBuffer+16,sizeof d5);\n    fly=oso_hatch_rule(s->mind,6,5,1,1);\n    if (d0!=s->ray || d5!=s->actor || !oso_hatch_shape(fly,92,0xc58cf06bu)) return 0;\n    phases=s->model->p_stScriptAIIntell->p_stComport;\n    return fly[90].uParam.pComport==phases+5 && phases[5].ucNbRules==1 &&\n        !phases[5].p_stSchedule && phases[5].p_stRules &&\n        oso_hatch_shape(phases[5].p_stRules->p_stNodeInterpret,104,0x022dadceu);\n}\n\n/* Only on a native miss at I2r1 node 5. The original tree performs\n * the entire handoff, including the World reference and native wait. */\nstatic int oso_marker_detect(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *body,\n                      HIE_tdstSuperObject *query,AI_tdstNodeInterpret *next)\n{\n    int site;\n    AI_tdstNodeInterpret *t;\n    OsoMarker665 *r;\n    HIE_tdstSuperObject *world;\n    OsoChargePilot hits[3]={0};\n    int found=0;\n    unsigned long stopped=GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic;\n    if (!actor || actor!=body || query!=g_stEngineStructure.g_hMainActor ||\n        (site=oso_marker_index(actor))<0 || !oso_frh_play() || oso_mega_blocked() ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro) return 0;\n    r=oso_marker665+site;\n    if (r->birth.generator!=actor || !oso_marker_pair(r,site) || !oso_marker_rest(actor,r->birth.actor) ||\n        r->parent->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(r->parent,6,2,1,1)) || next!=t+5 || !oso_hatch_shape(t,50,0x5126760cu) ||\n        t[36].uParam.pComport!=r->birth.mind->p_stIntelligence->p_stCurrentComport ||\n        t[48].uParam.pComport!=(AI_tdstComport *)r->parent->p_stAIModel->p_stScriptAIIntell->p_stComport+2 ||\n        (oso_std(r->birth.actor)->ulCustomBits&stopped)!=stopped) return 0;\n    /* A simultaneous crossing must work whichever witness is nearest\n     * when the native Lum scheduler next selects its pickup owner. */\n    for (int seat=2;seat<=4;seat++) {\n        OsoChargePilot pilot;\n        if (r->contact[seat-2].seat) return 0;\n        if (!oso_frh_pilot(seat,&pilot) || !oso_fixed_picker(seat,pilot.hero) ||\n            !fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(actor,0,1,pilot.hero)) continue;\n        hits[seat-2]=pilot;\n        found=1;\n    }\n    if (!found || !(world=oso_credit_world()) ||\n        t[8].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(world) ||\n        !oso_marker_pair(r,site)) return 0;\n    for (int i=0;i<3;i++) if (hits[i].seat && !oso_frh_same(hits+i)) return 0;\n    memcpy(r->contact,hits,sizeof hits);\n    return 1;\n}\n\n/* I1 also sets UnseenFrozen. Admit AI and mechanics together while\n * the existing pickup scope targets the witnessed player. I5 clears\n * that bit on success; native I6 then times and retires the child. */\nstatic int oso_marker_motion(HIE_tdstSuperObject *actor)\n{\n    if (!actor || actor!=oso_running_pickup || oso_reaction_kind!=1 || oso_seat()) return 0;\n    for (int i=0;i<2;i++) {\n        const OsoMarker665 *r=oso_marker665+i;\n        if (actor!=r->birth.actor) continue;\n        for (int j=0;j<3;j++) {\n            const OsoChargePilot *p=r->contact+j;\n            if (!p->seat || p->hero!=oso_pickup_owner || !oso_frh_same(p) || oso_mega_blocked() ||\n                !oso_fixed_picker(p->seat,oso_pickup_owner) || !oso_marker_pair(r,i)) continue;\n            return !(oso_std(actor)->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic));\n        }\n    }\n    return 0;\n}\n\n/* Observe only the actual return of AllocateAlways'), (b'    if (!child || !actor || !model || !oso_hatch_host()) return;', b'    oso_marker_birth(actor,model,child,next,before);\n    if (!child || !actor || !model || !oso_hatch_host()) return;'), (b'    memset(oso_hatch_slots,0,sizeof oso_hatch_slots);', b'    memset(oso_hatch_slots,0,sizeof oso_hatch_slots);\n    memset(oso_marker665,0,sizeof oso_marker665);'), (b'#include "../oso_seat_departure.h"', b'#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\nstatic int oso_marker_detect(HIE_tdstSuperObject *,HIE_tdstSuperObject *,\n                             HIE_tdstSuperObject *,AI_tdstNodeInterpret *);\n#endif\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n#define oso_departure_contact oso_departure_contact_prior\n#endif\n#include "../oso_seat_departure.h"\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n#undef oso_departure_contact\nint oso_departure_contact(void *actor,void *body,void *target,unsigned channel,void *next)\n{\n    if (oso_departure_contact_prior(actor,body,target,channel,next)) return 1;\n    return channel==1 && oso_marker_detect(actor,body,target,next);\n}\n#endif'), (b'#include "../oso_sector_union.h"', b'#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n#define oso_morb_deck_near oso_morb_deck_near_prior\n#endif\n#include "../oso_sector_union.h"\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n#undef oso_morb_deck_near\nint oso_morb_deck_near(void *actor)\n{\n    if (oso_morb_deck_near_prior(actor)) return 1;\n    return oso_marker_motion(actor);\n}\n#endif'), (b'#include "../oso_chase.h"\n', b'#include "../oso_chase.h"\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n/* Host, Bast_20 #53 -> #15, I2 rule 4 only. Borrow P541\'s live allocation\n * proof. Never pin the aim seat across flight or follow the child Flash. */\ntypedef struct {\n    HIE_tdstSuperObject *actor;\n    AI_tdstNodeInterpret *tree;\n    uint64_t serial;\n    unsigned long frame;\n    OsoChargePilot pilots[4];\n    void *sets[4];\n    int sampled,seat;\n} OsoKegContact;\nstatic OsoKegContact *oso_keg;\n\n/* A shared CollSet could deliver one guest\'s fields to a different seat.\n * Require a distinct destination, including against ineligible players. */\nstatic void *oso_keg_set(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *hero)\n{\n    void *set=M_GetMSHandle(hero,CollSet);\n    if (!set || set==M_GetMSHandle(actor,CollSet)) return NULL;\n    for (int seat=1;seat<=4;seat++) {\n        HIE_tdstSuperObject *other=oso_player_actor(seat);\n        if (other && other!=hero && oso_std(other) && M_GetMSHandle(other,CollSet)==set)\n            return NULL;\n    }\n    return set;\n}\n\nAI_tdstNodeInterpret *oso_keg_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,\n    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int resume)\n{\n    OsoKegContact run,*outer=oso_keg;\n    OsoHatchSpawn *s;\n    AI_tdstNodeInterpret *next;\n    oso_keg=NULL;\n    if (g_ucNRule==4 && !resume && tree && actor && ai==g_p_stIntelligence &&\n        (s=oso_hatch_current(actor,0)) && oso_hatch_host() && oso_fall_play() &&\n        tree==oso_hatch_rule(s->mind,2,2,4,4) && oso_hatch_shape(tree,56,0x014321f9u) &&\n        (oso_player_actor(1) || oso_player_actor(2) || oso_player_actor(3) || oso_player_actor(4))) {\n        run=(OsoKegContact){actor,tree,s->serial,GAM_g_ulEngineTrameNumber};\n        oso_keg=&run;\n    }\n    next=oso_frh_rule(actor,ai,tree,value,resume);\n    oso_keg=outer;\n    return next;\n}\n\n/* F10 owns transformation, squared distances, strict seat ordering and\n * native square root. No candidate means its normal empty-set result. */\nint *oso_keg_choices(void *actor,void *origin,void *target,void *next,void **choices)\n{\n    OsoKegContact *r=oso_keg;\n    if (!r || r->sampled || actor!=r->actor || origin!=actor ||\n        target!=g_stEngineStructure.g_hMainActor || next!=r->tree+4) return NULL;\n    r->sampled=1;\n    for (int i=0;i<4;i++) {\n        HIE_tdstSuperObject *hero;\n        choices[i]=NULL;\n        if ((oso_fresh_clones()&(1u<<i)) || !oso_frh_pilot(i+1,r->pilots+i)) continue;\n        hero=r->pilots[i].hero;\n        if (!(r->sets[i]=oso_keg_set(r->actor,hero))) continue;\n        choices[i]=hero;\n    }\n    return &r->seat;\n}\n\n/* Only the three Ultra operands reached through the native comparison.\n * A changed binding cancels the write; it must never fall through to Ray. */\nvoid *oso_keg_recipient(void *actor,void *target,void *proc)\n{\n    OsoKegContact *r=oso_keg;\n    OsoHatchSpawn *s;\n    HIE_tdstSuperObject *hero;\n    int i;\n    if (!r || actor!=r->actor || !r->sampled ||\n        (proc!=r->tree+8 && proc!=r->tree+13 && proc!=r->tree+22)) return target;\n    i=r->seat-1;\n    if (i<0 || i>=4 || target!=g_stEngineStructure.g_hMainActor ||\n        r->frame!=GAM_g_ulEngineTrameNumber || g_ucNRule!=4 ||\n        !oso_hatch_host() || !oso_fall_play() || !(s=oso_hatch_current(actor,0)) ||\n        s->serial!=r->serial || oso_hatch_rule(s->mind,2,2,4,4)!=r->tree ||\n        (oso_fresh_clones()&(1u<<i)) || !oso_frh_same(r->pilots+i)) return NULL;\n    hero=r->pilots[i].hero;\n    return oso_keg_set(r->actor,hero)==r->sets[i] ? hero : NULL;\n}\n\n#endif\n')], 'AI/Intell.c': [(b'#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n                p_stTree=oso_frh_rule(', b'#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n                extern AI_tdstNodeInterpret *oso_keg_rule(HIE_tdstSuperObject *,\n                    AI_tdstIntelligence *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);\n                p_stTree=oso_keg_rule(')], 'AI/Function.c': [(b'        int scoped = !oso_tp_running && oso_portal_choices(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,choices,1);\n', b'        int scoped = !oso_tp_running && oso_portal_choices(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,choices,1);\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n        extern int *oso_keg_choices(void *,void *,void *,void *,void **);\n        int *keg_seat = scoped || oso_tp_running || oso_jano_contact_running ? NULL :\n            oso_keg_choices(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,choices);\n        if (keg_seat) scoped=1;\n#endif\n'), (b'        if (scoped) oso_ai_observe(p_SuperObjPerso,0,"PORTAL_CENTER_SEAT",seat);\n', b'#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n        if (keg_seat) { *keg_seat=seat; scoped=0; }\n#endif\n        if (scoped) oso_ai_observe(p_SuperObjPerso,0,"PORTAL_CENTER_SEAT",seat);\n')], 'AI/Operator.c': [(b'        p_stTree=fn_p_stOperatorGetPerso(hCurrentSuperObjPerso,p_stTree,&hNewCurrentSuperObjPerso);\n', b'        p_stTree=fn_p_stOperatorGetPerso(hCurrentSuperObjPerso,p_stTree,&hNewCurrentSuperObjPerso);\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n        if (oso_main && hNewCurrentSuperObjPerso && M_GetTypeInterpret(p_stTree)==E_ti_Procedure) {\n            extern void *oso_keg_recipient(void *,void *,void *);\n            hNewCurrentSuperObjPerso=oso_keg_recipient(hCurrentSuperObjPerso,hNewCurrentSuperObjPerso,p_stTree);\n            if (!hNewCurrentSuperObjPerso) {\n                M_Full_GetSetParam_Integer(p_stValue,0);\n                return fn_p_stSkipThisArgument(p_stTree);\n            }\n        }\n#endif\n')]}, {'GAM/GameEng.c': '37f6fd9c3ff74a261359ddd1a3c4973dadc6eee13fc13c2f487879163d53a3fc', 'AI/Intell.c': '14b752d9a7835f776793e41e3551055abbe1171c34b62daffacd5aa9033c5681', 'AI/Function.c': 'c1b46a9ef8beabfb29f83fe41dc2b000a0e4ec2f517a6a841f133e114bf11b94', 'AI/Operator.c': '7a05f1eb3e4ac00111cf0faa00ef52f1c99c84cbbdb5b09aebe15940e25f567f'}, {'GAM/GameEng.c': '8bf2f2ebdb936f3b9023a47f5814a72ce70bcda042a7576d7b1bc95bc2191617', 'AI/Intell.c': '75c45232e521686a1d5e9941801f496d725dd0865a5da13d850f85e8c207ab44', 'AI/Function.c': 'b7222eb86af8ad9b297b0b84b3ae20e968f97fedcbf4a06ada59cb89d96bce91', 'AI/Operator.c': '17c5e20f4dcbd13d931aa9245127b9c28d8f6ff7b9e88e41b69d999394c45dc0'})

    # P666: use the same guarded final pass as P654.
    apply(src, {'HIE/HieDraw.c': [(b'    if (oso_island_hide(_hSprObj)) return;', b'    if (oso_island_hide(_hSprObj)) return;\n#ifdef OSO_CONTACT_GUEST\n    extern int p666_display(HIE_tdstSuperObject *,POS_tdstCompletePosition *);\n    POS_tdstCompletePosition marker_local;\n    int marker=p666_display(_hSprObj,&marker_local);\n    if (marker<0) return;\n#endif'), (b'        /* Reserve room for all 16 channel nodes and one zoom leaf. */', b'#if defined(RAYMAN2_REGRESS) && defined(OSO_CONTACT_GUEST)\n        if (marker>0 && !camera && !bOnPlatform &&\n            oso_actor_cam>0 && oso_actor_cam<=HIE_C_lMaxMatrixInStack-18 &&\n            oso_actor_global>0 && oso_actor_global<=HIE_C_lMaxMatrixInStack-18 &&\n            HIE_g_lNbMatrixInCameraStack==oso_actor_cam+1 &&\n            HIE_g_lNbMatrixInStack==oso_actor_global+1 &&\n            HIE_g_hCurrentMatrix==_hSprObj->hGlobalMatrix &&\n            g_p_stCurrentInCamCoordsMatrix==HIE_g_a_stCameraMatrixStack+oso_actor_cam) {\n            camera=g_p_stCurrentInCamCoordsMatrix;\n            saved=*camera;\n            POS_fn_vMulMatrixMatrix(camera,camera-1,&marker_local);\n        }\n#endif\n        /* Reserve room for all 16 channel nodes and one zoom leaf. */')]}, {'HIE/HieDraw.c': '2a9620abcb73b7f479e5d8f8f6c9e98a99a21db21ad87cd803184392f2eca423'}, {'HIE/HieDraw.c': 'b20968c61988bfb9c1e75946b42644b11a46f89a487dc4cb6d36cf83448675f3'})
    apply(src, {'GAM/GameEng.c': [(b'static unsigned char GAM_gs_bLastDrawShown = 1;', b'static unsigned char GAM_gs_bLastDrawShown = 1;\n#ifdef OSO_CONTACT_GUEST\nextern int oso_return_skip_swap(int playing);\n#endif'), (b'    M_IfCanShowLastDraw()\n#else', b'    M_IfCanShowLastDraw()\n#ifdef OSO_CONTACT_GUEST\n    if (!oso_return_skip_swap(g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&\n            !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&\n            !(GAM_g_ucEnginePass & GAM_C_ucEnginePassHidden) &&\n            !_stricmp(g_stEngineStructure.szLevelName,"Bast_20")))\n#endif\n#else'), (b'        oso_scene_receipt_begin(hCamera,&stCameraPos);', b'#if defined(OSO_CONTACT_GUEST) && defined(RAYMAN2_HIGH_FRAMERATE)\n        /* Flip consumes the preceding draw. Leave this warm-up in the back\n         * buffer until native hierarchy processing has had its next step. */\n        {\n            extern int oso_return_pending_frame(void);\n            extern void oso_return_arm(void);\n            HIE_tdstSuperObject *ray=GAM_g_hMainCharacterSO;\n            MS_tdxHandleToStandardGame st;\n            if (!(GAM_g_ucEnginePass & GAM_C_ucEnginePassHidden) &&\n                g_stEngineStructure.stEngineTimer.ulTrameNumber==2 &&\n                g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&\n                !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&\n                !_stricmp(g_stEngineStructure.szLevelName,"Bast_20") &&\n                oso_return_pending_frame() && oso_watch.mode==OSO_CAM_LOCAL &&\n                oso_watch.target==oso_seat() && ray && ray==oso_player_actor(oso_seat()) &&\n                ray==g_stEngineStructure.g_hMainActor && oso_actor_generation(oso_seat()) &&\n                (st=oso_std(ray)) && !st->otObjectPersonalType &&\n                !st->otObjectFamilyType && !st->otObjectModelType &&\n                !(st->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll)) &&\n                !HIE_fn_SO_bIsHidden(ray) && !HIE_fn_SO_bIsSuperimposed(ray))\n                oso_return_arm();\n        }\n#endif\n        oso_scene_receipt_begin(hCamera,&stCameraPos);')]}, {'GAM/GameEng.c': '8bf2f2ebdb936f3b9023a47f5814a72ce70bcda042a7576d7b1bc95bc2191617'}, {'GAM/GameEng.c': '9d19ebe4a418e37f1e908dafe146865012bb45973d8cc32b7b83395c8cf78705'})
    # P786: isolated Learn_30 marker bindings
    apply(src, {'GAM/GameEng.c': [(b'/* Learn_30. Keep the two GenerateObject receipts until this visit ends.\n * d5 is an engine-owned link, never authority to dereference a pool slot. */\ntypedef struct {\n    OsoHatchSpawn birth;\n    AI_tdstMind *parent;\n    AI_tdstDsgMem *parent_mem,*child_mem;\n    OsoChargePilot contact[3];\n    unsigned long rank;\n} OsoMarker665;\nstatic OsoMarker665 oso_marker665[2];\n\nstatic int oso_marker_index(HIE_tdstSuperObject *so)\n{\n    MS_tdxHandleToStandardGame st=oso_std(so);\n    MTH3D_tdstVector *v;\n    double x,y,z;\n    int second;\n    if (!st || st->otObjectFamilyType!=23 || st->otObjectModelType!=29 ||\n        (st->otObjectPersonalType!=46 && st->otObjectPersonalType!=47) ||\n        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||\n        st->eInitFlagWhenDeadOrTaken || st->ucHitPoints || st->ucHitPointsMax || st->ucPlatFormType ||\n        st->h_SuperObject!=so || !so->hGlobalMatrix || so->hFatherDyn!=gp_stDynamicWorld ||\n        HIE_fn_SO_bIsSuperimposed(so) || strcmp(g_stEngineStructure.szLevelName,"Learn_30")) return -1;\n    second=st->otObjectPersonalType==47;\n    v=POS_fn_p_stGetTranslationVector(so->hGlobalMatrix);\n    x=v->xX-(second ? -97.053391 : -28.011198);\n    y=v->xY-(second ? 270.091553 : 224.184601);\n    z=v->xZ-(second ? 1.948427 : -2.826459);\n    return x*x+y*y+z*z<.000001 ? second : -1;\n}\n\nstatic int oso_marker_rest(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *child)\n{\n    MTH3D_tdstVector *a=POS_fn_p_stGetTranslationVector(actor->hGlobalMatrix);\n    MTH3D_tdstVector *b=POS_fn_p_stGetTranslationVector(child->hGlobalMatrix);\n    return b->xX==a->xX && b->xY==a->xY && b->xZ==a->xZ+1.f;\n}\n\n/* The callback runs before the parent assigns d5 and child.d0. */\nstatic void oso_marker_birth(HIE_tdstSuperObject *actor,tdstEngineObject *model,\n    HIE_tdstSuperObject *child,AI_tdstNodeInterpret *next,uint64_t before)\n{\n    int site,rank;\n    AI_tdstMind *m,*prototype;\n    AI_tdstNodeInterpret *t;\n    MS_tdxHandleToStandardGame st;\n    OsoHatchSpawn s={0};\n    if (!actor || oso_seat() || (site=oso_marker_index(actor))<0) return;\n    oso_marker665[site]=(OsoMarker665){0};\n    if (!model || !child || !gp_stDynamicWorld || !g_stEngineStructure.g_hMainActor ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro ||\n        !(m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(actor))) || m->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(m,6,1,1,1)) || next!=t+219 || !oso_hatch_shape(t,258,0x45856ccau) ||\n        t[212].uParam.p_stEngObjValue!=model || !(st=model->h_StandardGame) ||\n        st->otObjectPersonalType!=10 || st->otObjectFamilyType!=9 || st->otObjectModelType!=10 ||\n        !(st->ucMiscFlags&GAM_C_Always) || !(prototype=oso_bast_mind(model)) ||\n        !(s.model=prototype->p_stAIModel) || t[226].uParam.p_stModel!=s.model ||\n        (rank=oso_hatch_index(child,9,10))<0 || !oso_marker_rest(actor,child) ||\n        !(s.serial=oso_bast_barrel_serial(rank,child,actor)) || s.serial!=before+1 ||\n        !(s.mind=oso_bast_mind(HIE_fn_hGetSuperObjectObject(child))) ||\n        s.mind==prototype || s.mind->p_stAIModel!=s.model || !m->p_stDsgMem || !s.mind->p_stDsgMem ||\n        s.mind->p_stDsgMem==prototype->p_stDsgMem) return;\n    s.actor=child;\n    s.generator=actor;\n    s.world=gp_stDynamicWorld;\n    s.ray=g_stEngineStructure.g_hMainActor;\n    s.visit=oso_scene_visit();\n    s.submap=g_stEngineStructure.lSubMapNumber;\n    oso_marker665[site].birth=s;\n    oso_marker665[site].parent=m;\n    oso_marker665[site].parent_mem=m->p_stDsgMem;\n    oso_marker665[site].child_mem=s.mind->p_stDsgMem;\n    oso_marker665[site].rank=rank;\n}\n\nstatic int oso_marker_pair(const OsoMarker665 *r,int site)\n{\n    const OsoHatchSpawn *s=&r->birth;\n    HIE_tdstSuperObject *d0,*d5;\n    AI_tdstDsgMem *p,*c;\n    AI_tdstNodeInterpret *fly;\n    AI_tdstComport *phases;\n    if (!s->serial || s->world!=gp_stDynamicWorld || s->ray!=g_stEngineStructure.g_hMainActor ||\n        s->visit!=oso_scene_visit() || s->submap!=g_stEngineStructure.lSubMapNumber ||\n        g_stAlways.ulMaxNumberOfAlways>1024 ||\n        s->serial!=oso_hatch_live(r->rank,s->actor,s->generator)) return 0;\n    for (unsigned long j=0;j<g_stAlways.ulMaxNumberOfAlways;j++)\n        if (j!=r->rank && g_stAlways.d_hAlwaysGenerator[j]==s->generator) return 0;\n    if (oso_hatch_index(s->actor,9,10)!=(int)r->rank || s->actor->hFatherDyn!=s->world ||\n        oso_std(s->actor)->eInitFlagWhenDeadOrTaken || HIE_fn_SO_bIsSuperimposed(s->actor) ||\n        !oso_hatch_unique(s->generator,47+site) || oso_marker_index(s->generator)!=site ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->generator))!=r->parent ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->actor))!=s->mind ||\n        s->mind->p_stAIModel!=s->model || !oso_bast_fields(r->parent,33,9) ||\n        !oso_bast_fields(s->mind,51,11)) return 0;\n    p=r->parent->p_stDsgMem;\n    c=s->mind->p_stDsgMem;\n    if (p!=r->parent_mem || c!=r->child_mem || p->p_cDsgMemBuffer==c->p_cDsgMemBuffer ||\n        !oso_cage_lum_field(p,0,0,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(p,1,32,eDsgVarType_Boolean,0,1) || p->p_cDsgMemBuffer[32]!=1 ||\n        !oso_cage_lum_field(p,5,16,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(c,0,50,eDsgVarType_0To255,0,1) || c->p_cDsgMemBuffer[50]!=3) return 0;\n    memcpy(&d0,p->p_cDsgMemBuffer,sizeof d0);\n    memcpy(&d5,p->p_cDsgMemBuffer+16,sizeof d5);\n    fly=oso_hatch_rule(s->mind,6,5,1,1);\n    if (d0!=s->ray || d5!=s->actor || !oso_hatch_shape(fly,92,0xc58cf06bu)) return 0;\n    phases=s->model->p_stScriptAIIntell->p_stComport;\n    return fly[90].uParam.pComport==phases+5 && phases[5].ucNbRules==1 &&\n        !phases[5].p_stSchedule && phases[5].p_stRules &&\n        oso_hatch_shape(phases[5].p_stRules->p_stNodeInterpret,104,0x022dadceu);\n}\n\n/* Only on a native miss at I2r1 node 5. The original tree performs\n * the entire handoff, including the World reference and native wait. */\nstatic int oso_marker_detect(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *body,\n                      HIE_tdstSuperObject *query,AI_tdstNodeInterpret *next)\n{\n    int site;\n    AI_tdstNodeInterpret *t;\n    OsoMarker665 *r;\n    HIE_tdstSuperObject *world;\n    OsoChargePilot hits[3]={0};\n    int found=0;\n    unsigned long stopped=GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic;\n    if (!actor || actor!=body || query!=g_stEngineStructure.g_hMainActor ||\n        (site=oso_marker_index(actor))<0 || !oso_frh_play() || oso_mega_blocked() ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro) return 0;\n    r=oso_marker665+site;\n    if (r->birth.generator!=actor || !oso_marker_pair(r,site) || !oso_marker_rest(actor,r->birth.actor) ||\n        r->parent->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(r->parent,6,2,1,1)) || next!=t+5 || !oso_hatch_shape(t,50,0x5126760cu) ||\n        t[36].uParam.pComport!=r->birth.mind->p_stIntelligence->p_stCurrentComport ||\n        t[48].uParam.pComport!=(AI_tdstComport *)r->parent->p_stAIModel->p_stScriptAIIntell->p_stComport+2 ||\n        (oso_std(r->birth.actor)->ulCustomBits&stopped)!=stopped) return 0;\n    /* A simultaneous crossing must work whichever witness is nearest\n     * when the native Lum scheduler next selects its pickup owner. */\n    for (int seat=2;seat<=4;seat++) {\n        OsoChargePilot pilot;\n        if (r->contact[seat-2].seat) return 0;\n        if (!oso_frh_pilot(seat,&pilot) || !oso_fixed_picker(seat,pilot.hero) ||\n            !fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(actor,0,1,pilot.hero)) continue;\n        hits[seat-2]=pilot;\n        found=1;\n    }\n    if (!found || !(world=oso_credit_world()) ||\n        t[8].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(world) ||\n        !oso_marker_pair(r,site)) return 0;\n    for (int i=0;i<3;i++) if (hits[i].seat && !oso_frh_same(hits+i)) return 0;\n    memcpy(r->contact,hits,sizeof hits);\n    return 1;\n}\n\n/* I1 also sets UnseenFrozen. Admit AI and mechanics together while\n * the existing pickup scope targets the witnessed player. I5 clears\n * that bit on success; native I6 then times and retires the child. */\nstatic int oso_marker_motion(HIE_tdstSuperObject *actor)\n{\n    if (!actor || actor!=oso_running_pickup || oso_reaction_kind!=1 || oso_seat()) return 0;\n    for (int i=0;i<2;i++) {\n        const OsoMarker665 *r=oso_marker665+i;\n        if (actor!=r->birth.actor) continue;\n        for (int j=0;j<3;j++) {\n            const OsoChargePilot *p=r->contact+j;\n            if (!p->seat || p->hero!=oso_pickup_owner || !oso_frh_same(p) || oso_mega_blocked() ||\n                !oso_fixed_picker(p->seat,oso_pickup_owner) || !oso_marker_pair(r,i)) continue;\n            return !(oso_std(actor)->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic));\n        }\n    }\n    return 0;\n}', b'extern int oso_marker786_charge_binding(unsigned,OsoChargePilot *);\nstatic int oso_marker786_gunner_guest(int seat,OsoChargePilot *pilot)\n{\n    HIE_tdstSuperObject *hero;\n    unsigned bit;\n    if (seat<2 || seat>4) return 0;\n    bit=1u<<(seat-1);\n    if (!(oso_active_roster()&bit) || (oso_fresh_clones()&bit) ||\n        !oso_attack_allowed(seat) || !oso_marker786_charge_binding(seat,pilot)) return 0;\n    hero=pilot->hero;\n    return hero!=g_stEngineStructure.g_hMainActor && hero->hGlobalMatrix &&\n        !HIE_fn_SO_bIsSuperimposed(hero) && !oso_shell_staged(hero) && !oso_mine_staged(hero) &&\n        !oso_ski_staged(hero) && !oso_razor_recovery_staged(hero);\n}\nstatic int oso_marker786_frh_pilot(int seat,OsoChargePilot *out)\n{\n    HIE_tdstSuperObject *hero;\n    MS_tdxHandleToStandardGame s;\n    if (seat<1 || seat>4 || !(oso_active_roster()&(1u<<(seat-1))) ||\n        !oso_attack_allowed(seat) || !(seat==1 ? oso_marker786_charge_binding(1,out) : oso_marker786_gunner_guest(seat,out)))\n        return 0;\n    hero=out->hero;\n    if (!(s=oso_std(hero)) || s->h_SuperObject!=hero || !hero->hGlobalMatrix ||\n        s->otObjectFamilyType || s->otObjectModelType || s->ucHitPoints>s->ucHitPointsMax ||\n        HIE_fn_SO_bIsSuperimposed(hero) || oso_shell_staged(hero) || oso_ski_staged(hero) ||\n        oso_mine_staged(hero) || oso_razor_recovery_staged(hero)) return 0;\n    return seat==1 ? hero==g_stEngineStructure.g_hMainActor :\n        (s->ucMiscFlags&GAM_C_Always) && s->otObjectPersonalType>=C_AlwaysObjectType;\n}\nstatic int oso_marker786_frh_same(const OsoChargePilot *p)\n{\n    OsoChargePilot now;\n    return oso_frh_play() && oso_marker786_frh_pilot(p->seat,&now) && now.hero==p->hero &&\n        now.owner==p->owner && now.generation==p->generation && now.lease==p->lease &&\n        now.session==p->session && now.revision==p->revision && now.tick>=p->tick;\n}\n\n/* Learn_30. Keep the two GenerateObject receipts until this visit ends.\n * d5 is an engine-owned link, never authority to dereference a pool slot. */\ntypedef struct {\n    OsoHatchSpawn birth;\n    AI_tdstMind *parent;\n    AI_tdstDsgMem *parent_mem,*child_mem;\n    OsoChargePilot contact[3];\n    unsigned long rank;\n} OsoMarker665;\nstatic OsoMarker665 oso_marker665[2];\n\nstatic int oso_marker_index(HIE_tdstSuperObject *so)\n{\n    MS_tdxHandleToStandardGame st=oso_std(so);\n    MTH3D_tdstVector *v;\n    double x,y,z;\n    int second;\n    if (!st || st->otObjectFamilyType!=23 || st->otObjectModelType!=29 ||\n        (st->otObjectPersonalType!=46 && st->otObjectPersonalType!=47) ||\n        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||\n        st->eInitFlagWhenDeadOrTaken || st->ucHitPoints || st->ucHitPointsMax || st->ucPlatFormType ||\n        st->h_SuperObject!=so || !so->hGlobalMatrix || so->hFatherDyn!=gp_stDynamicWorld ||\n        HIE_fn_SO_bIsSuperimposed(so) || strcmp(g_stEngineStructure.szLevelName,"Learn_30")) return -1;\n    second=st->otObjectPersonalType==47;\n    v=POS_fn_p_stGetTranslationVector(so->hGlobalMatrix);\n    x=v->xX-(second ? -97.053391 : -28.011198);\n    y=v->xY-(second ? 270.091553 : 224.184601);\n    z=v->xZ-(second ? 1.948427 : -2.826459);\n    return x*x+y*y+z*z<.000001 ? second : -1;\n}\n\nstatic int oso_marker_rest(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *child)\n{\n    MTH3D_tdstVector *a=POS_fn_p_stGetTranslationVector(actor->hGlobalMatrix);\n    MTH3D_tdstVector *b=POS_fn_p_stGetTranslationVector(child->hGlobalMatrix);\n    return b->xX==a->xX && b->xY==a->xY && b->xZ==a->xZ+1.f;\n}\n\n/* The callback runs before the parent assigns d5 and child.d0. */\nstatic void oso_marker_birth(HIE_tdstSuperObject *actor,tdstEngineObject *model,\n    HIE_tdstSuperObject *child,AI_tdstNodeInterpret *next,uint64_t before)\n{\n    int site,rank;\n    AI_tdstMind *m,*prototype;\n    AI_tdstNodeInterpret *t;\n    MS_tdxHandleToStandardGame st;\n    OsoHatchSpawn s={0};\n    if (!actor || oso_seat() || (site=oso_marker_index(actor))<0) return;\n    oso_marker665[site]=(OsoMarker665){0};\n    if (!model || !child || !gp_stDynamicWorld || !g_stEngineStructure.g_hMainActor ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro ||\n        !(m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(actor))) || m->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(m,6,1,1,1)) || next!=t+219 || !oso_hatch_shape(t,258,0x45856ccau) ||\n        t[212].uParam.p_stEngObjValue!=model || !(st=model->h_StandardGame) ||\n        st->otObjectPersonalType!=10 || st->otObjectFamilyType!=9 || st->otObjectModelType!=10 ||\n        !(st->ucMiscFlags&GAM_C_Always) || !(prototype=oso_bast_mind(model)) ||\n        !(s.model=prototype->p_stAIModel) || t[226].uParam.p_stModel!=s.model ||\n        (rank=oso_hatch_index(child,9,10))<0 || !oso_marker_rest(actor,child) ||\n        !(s.serial=oso_bast_barrel_serial(rank,child,actor)) || s.serial!=before+1 ||\n        !(s.mind=oso_bast_mind(HIE_fn_hGetSuperObjectObject(child))) ||\n        s.mind==prototype || s.mind->p_stAIModel!=s.model || !m->p_stDsgMem || !s.mind->p_stDsgMem ||\n        s.mind->p_stDsgMem==prototype->p_stDsgMem) return;\n    s.actor=child;\n    s.generator=actor;\n    s.world=gp_stDynamicWorld;\n    s.ray=g_stEngineStructure.g_hMainActor;\n    s.visit=oso_scene_visit();\n    s.submap=g_stEngineStructure.lSubMapNumber;\n    oso_marker665[site].birth=s;\n    oso_marker665[site].parent=m;\n    oso_marker665[site].parent_mem=m->p_stDsgMem;\n    oso_marker665[site].child_mem=s.mind->p_stDsgMem;\n    oso_marker665[site].rank=rank;\n}\n\nstatic int oso_marker_pair(const OsoMarker665 *r,int site)\n{\n    const OsoHatchSpawn *s=&r->birth;\n    HIE_tdstSuperObject *d0,*d5;\n    AI_tdstDsgMem *p,*c;\n    AI_tdstNodeInterpret *fly;\n    AI_tdstComport *phases;\n    if (!s->serial || s->world!=gp_stDynamicWorld || s->ray!=g_stEngineStructure.g_hMainActor ||\n        s->visit!=oso_scene_visit() || s->submap!=g_stEngineStructure.lSubMapNumber ||\n        g_stAlways.ulMaxNumberOfAlways>1024 ||\n        s->serial!=oso_hatch_live(r->rank,s->actor,s->generator)) return 0;\n    for (unsigned long j=0;j<g_stAlways.ulMaxNumberOfAlways;j++)\n        if (j!=r->rank && g_stAlways.d_hAlwaysGenerator[j]==s->generator) return 0;\n    if (oso_hatch_index(s->actor,9,10)!=(int)r->rank || s->actor->hFatherDyn!=s->world ||\n        oso_std(s->actor)->eInitFlagWhenDeadOrTaken || HIE_fn_SO_bIsSuperimposed(s->actor) ||\n        !oso_hatch_unique(s->generator,47+site) || oso_marker_index(s->generator)!=site ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->generator))!=r->parent ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->actor))!=s->mind ||\n        s->mind->p_stAIModel!=s->model || !oso_bast_fields(r->parent,33,9) ||\n        !oso_bast_fields(s->mind,51,11)) return 0;\n    p=r->parent->p_stDsgMem;\n    c=s->mind->p_stDsgMem;\n    if (p!=r->parent_mem || c!=r->child_mem || p->p_cDsgMemBuffer==c->p_cDsgMemBuffer ||\n        !oso_cage_lum_field(p,0,0,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(p,1,32,eDsgVarType_Boolean,0,1) || p->p_cDsgMemBuffer[32]!=1 ||\n        !oso_cage_lum_field(p,5,16,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(c,0,50,eDsgVarType_0To255,0,1) || c->p_cDsgMemBuffer[50]!=3) return 0;\n    memcpy(&d0,p->p_cDsgMemBuffer,sizeof d0);\n    memcpy(&d5,p->p_cDsgMemBuffer+16,sizeof d5);\n    fly=oso_hatch_rule(s->mind,6,5,1,1);\n    if (d0!=s->ray || d5!=s->actor || !oso_hatch_shape(fly,92,0xc58cf06bu)) return 0;\n    phases=s->model->p_stScriptAIIntell->p_stComport;\n    return fly[90].uParam.pComport==phases+5 && phases[5].ucNbRules==1 &&\n        !phases[5].p_stSchedule && phases[5].p_stRules &&\n        oso_hatch_shape(phases[5].p_stRules->p_stNodeInterpret,104,0x022dadceu);\n}\n\n/* Only on a native miss at I2r1 node 5. The original tree performs\n * the entire handoff, including the World reference and native wait. */\nstatic int oso_marker_detect(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *body,\n                      HIE_tdstSuperObject *query,AI_tdstNodeInterpret *next)\n{\n    int site;\n    AI_tdstNodeInterpret *t;\n    OsoMarker665 *r;\n    HIE_tdstSuperObject *world;\n    OsoChargePilot hits[3]={0};\n    int found=0;\n    unsigned long stopped=GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic;\n    if (!actor || actor!=body || query!=g_stEngineStructure.g_hMainActor ||\n        (site=oso_marker_index(actor))<0 || !oso_frh_play() || oso_mega_blocked() ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro) return 0;\n    r=oso_marker665+site;\n    if (r->birth.generator!=actor || !oso_marker_pair(r,site) || !oso_marker_rest(actor,r->birth.actor) ||\n        r->parent->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(r->parent,6,2,1,1)) || next!=t+5 || !oso_hatch_shape(t,50,0x5126760cu) ||\n        t[36].uParam.pComport!=r->birth.mind->p_stIntelligence->p_stCurrentComport ||\n        t[48].uParam.pComport!=(AI_tdstComport *)r->parent->p_stAIModel->p_stScriptAIIntell->p_stComport+2 ||\n        (oso_std(r->birth.actor)->ulCustomBits&stopped)!=stopped) return 0;\n    /* A simultaneous crossing must work whichever witness is nearest\n     * when the native Lum scheduler next selects its pickup owner. */\n    for (int seat=2;seat<=4;seat++) {\n        OsoChargePilot pilot;\n        if (r->contact[seat-2].seat) return 0;\n        if (!oso_marker786_frh_pilot(seat,&pilot) || !oso_fixed_picker(seat,pilot.hero) ||\n            !fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(actor,0,1,pilot.hero)) continue;\n        hits[seat-2]=pilot;\n        found=1;\n    }\n    if (!found || !(world=oso_credit_world()) ||\n        t[8].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(world) ||\n        !oso_marker_pair(r,site)) return 0;\n    for (int i=0;i<3;i++) if (hits[i].seat && !oso_marker786_frh_same(hits+i)) return 0;\n    memcpy(r->contact,hits,sizeof hits);\n    return 1;\n}\n\n/* I1 also sets UnseenFrozen. Admit AI and mechanics together while\n * the existing pickup scope targets the witnessed player. I5 clears\n * that bit on success; native I6 then times and retires the child. */\nstatic int oso_marker_motion(HIE_tdstSuperObject *actor)\n{\n    if (!actor || actor!=oso_running_pickup || oso_reaction_kind!=1 || oso_seat()) return 0;\n    for (int i=0;i<2;i++) {\n        const OsoMarker665 *r=oso_marker665+i;\n        if (actor!=r->birth.actor) continue;\n        for (int j=0;j<3;j++) {\n            const OsoChargePilot *p=r->contact+j;\n            if (!p->seat || p->hero!=oso_pickup_owner || !oso_marker786_frh_same(p) || oso_mega_blocked() ||\n                !oso_fixed_picker(p->seat,oso_pickup_owner) || !oso_marker_pair(r,i)) continue;\n            return !(oso_std(actor)->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic));\n        }\n    }\n    return 0;\n}')], 'GAM/Always.c': [(b'#include "../oso_razor_charge.h"', b'#include "../oso_razor_charge.h"\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\nint oso_marker786_charge_binding(unsigned seat,OsoChargePilot *p)\n{\n    unsigned i;\n    if (!seat || seat>4 || !p || oso_native.local!=1 || !oso_native.seen ||\n        !oso_native.session || !oso_native.revision || !oso_native.tick) return 0;\n    *p=(OsoChargePilot){oso_player_actor((int)seat),oso_native.session,\n        oso_native.revision,oso_native.tick,oso_actor_generation((int)seat),\n        oso_owner_id(seat-1),oso_marker786_generation[seat-1],seat};\n    if (!p->hero || !p->owner || !p->lease || p->generation<p->owner) return 0;\n    for (i=0;i<4;i++) if (i+1!=seat &&\n        (p->owner==oso_owner_id(i) || p->generation==oso_owner_id(i) ||\n         p->hero==oso_player_actor((int)i+1) ||\n         p->lease==oso_actor_generation((int)i+1) || p->generation==oso_marker786_generation[i]))\n        return 0;\n    return 1;\n}\n#endif\n')]}, {'GAM/GameEng.c': '9d19ebe4a418e37f1e908dafe146865012bb45973d8cc32b7b83395c8cf78705', 'GAM/Always.c': '522c911431690a6c04af7c68f4328426987ca9081365f533204d73e6c20913a7'}, {'GAM/GameEng.c': 'abd872af276f888f63278ba35a6b3566b12bf196161eba1ebd45b1352ba87a9b', 'GAM/Always.c': 'ed3a90d80adc57177b7489f15e2707214482b7cbf158e899caaed17e4d24cb5f'})
    # P671: final HIE child-list projection after the ordinary culling test.
    _p671_path=src/'HIE/HieDraw.c'
    _p671_draw=_p671_path.read_bytes()
    for _a,_b in [(b'        oso_scene_receipt_draw(_hSprObj);', b'        HIE_tdstSuperObject *p671_parts=_hSprObj;\n#if defined(OSO_CONTACT_GUEST) && defined(RAYMAN2_REGRESS)\n        extern HIE_tdstSuperObject *oso_bast_modules(HIE_tdstSuperObject *);\n        if (!bOnPlatform && oso_actor_cam>0 && oso_actor_global>0 &&\n            oso_actor_cam<=HIE_C_lMaxMatrixInStack-19 && oso_actor_global<=HIE_C_lMaxMatrixInStack-19 &&\n            HIE_g_lNbMatrixInCameraStack==oso_actor_cam+1 && HIE_g_lNbMatrixInStack==oso_actor_global+1 &&\n            HIE_g_hCurrentMatrix==_hSprObj->hGlobalMatrix &&\n            g_p_stCurrentInCamCoordsMatrix==HIE_g_a_stCameraMatrixStack+oso_actor_cam)\n            p671_parts=oso_bast_modules(_hSprObj);\n#endif\n        oso_scene_receipt_draw(p671_parts);'), (b'        HIE_M_ForEachChildOf(_hSprObj, hChild, i)\n        if (HIE_fn_ulGetSuperObjectType(hChild)!=HIE_C_ulActor)', b'        HIE_M_ForEachChildOf(p671_parts, hChild, i)\n        if (HIE_fn_ulGetSuperObjectType(hChild)!=HIE_C_ulActor)')]:
        if _p671_draw.count(_a)!=1: raise ValueError("P671 HIE anchor")
        _p671_draw=_p671_draw.replace(_a,_b)
    _p671_path.write_bytes(_p671_draw)
    apply(src, {'AI/Procedur.c': [(b'        int oso_hp_token = oso_combat_begin(p_SuperObjPerso, oso_hp_actor, 0, ucValue);', b'        int oso_hp_token = oso_combat_begin(p_SuperObjPerso, oso_hp_actor, 0, ucValue);\n#ifdef RAYMAN2_REGRESS\n        if (oso_hp_token<0 && p_SuperObjPerso==oso_hp_actor) {\n            extern int oso_mine_hull_permit(void *,void *,void *,unsigned);\n            if (oso_mine_hull_permit(p_SuperObjPerso,oso_hp_actor,p_stTree,ucValue))\n                oso_hp_token=0;\n        }\n#endif')]}, {'AI/Procedur.c': '146a75c784e25796cefa4aa34472542bc0654f8d32a993b6d7361f3df57db357'}, {'AI/Procedur.c': '8cc2e08eb531458882c9423aa1a9e6b6a22316d428cb2098c65e82dea0792d20'})
    if headless:
        from world.chase_sink_install import install as install_chase_sink
        install_chase_sink(src.parent)
    apply(src, {'HIE/HieDraw.c': [(b'    int marker=p666_display(_hSprObj,&marker_local);\n    if (marker<0) return;', b'    int marker=p666_display(_hSprObj,&marker_local);'), (b'    fn_vStandardGameSetCustomBits(M_GetMSHandle(_hSprObj,StandardGame), ulCustomBit);\n\n#ifdef OSO_GUIDE_FIRST_SUBMIT\n    if( bDisplayed && _hSprObj!=p427_suppress', b"    fn_vStandardGameSetCustomBits(M_GetMSHandle(_hSprObj,StandardGame), ulCustomBit);\n\n#ifdef RAYMAN2_REGRESS\n    /* A checkpoint's saved appearance must not freeze its native reaction.\n       Keep the visibility bits above and the matrix cleanup below intact. */\n#ifdef OSO_CONTACT_GUEST\n    if (marker<0) bDisplayed=FALSE;\n#else\n    extern int oso_marker_host_hide(void *);\n    if (bDisplayed && oso_marker_host_hide(_hSprObj)) bDisplayed=FALSE;\n#endif\n#endif\n\n#ifdef OSO_GUIDE_FIRST_SUBMIT\n    if( bDisplayed && _hSprObj!=p427_suppress")]}, {'HIE/HieDraw.c': 'cde24d9f72e3350d8c03942063f077e58cff519a1d998364cc24a4cf8f8d6443'}, {'HIE/HieDraw.c': '169daab4ae30f0b5c7b12991ae46f9004d8251d61e86249a031c3f32c24b9f3b'})
    apply(src, {'GAM/GameEng.c': [(b'/* Learn_30. Keep the two GenerateObject receipts until this visit ends.\n * d5 is an engine-owned link, never authority to dereference a pool slot. */\ntypedef struct {\n    OsoHatchSpawn birth;\n    AI_tdstMind *parent;\n    AI_tdstDsgMem *parent_mem,*child_mem;\n    OsoChargePilot contact[3];\n    unsigned long rank;\n} OsoMarker665;\nstatic OsoMarker665 oso_marker665[2];\n\nstatic int oso_marker_index(HIE_tdstSuperObject *so)\n{\n    MS_tdxHandleToStandardGame st=oso_std(so);\n    MTH3D_tdstVector *v;\n    double x,y,z;\n    int second;\n    if (!st || st->otObjectFamilyType!=23 || st->otObjectModelType!=29 ||\n        (st->otObjectPersonalType!=46 && st->otObjectPersonalType!=47) ||\n        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||\n        st->eInitFlagWhenDeadOrTaken || st->ucHitPoints || st->ucHitPointsMax || st->ucPlatFormType ||\n        st->h_SuperObject!=so || !so->hGlobalMatrix || so->hFatherDyn!=gp_stDynamicWorld ||\n        HIE_fn_SO_bIsSuperimposed(so) || strcmp(g_stEngineStructure.szLevelName,"Learn_30")) return -1;\n    second=st->otObjectPersonalType==47;\n    v=POS_fn_p_stGetTranslationVector(so->hGlobalMatrix);\n    x=v->xX-(second ? -97.053391 : -28.011198);\n    y=v->xY-(second ? 270.091553 : 224.184601);\n    z=v->xZ-(second ? 1.948427 : -2.826459);\n    return x*x+y*y+z*z<.000001 ? second : -1;\n}\n\nstatic int oso_marker_rest(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *child)\n{\n    MTH3D_tdstVector *a=POS_fn_p_stGetTranslationVector(actor->hGlobalMatrix);\n    MTH3D_tdstVector *b=POS_fn_p_stGetTranslationVector(child->hGlobalMatrix);\n    return b->xX==a->xX && b->xY==a->xY && b->xZ==a->xZ+1.f;\n}\n\n/* The callback runs before the parent assigns d5 and child.d0. */\nstatic void oso_marker_birth(HIE_tdstSuperObject *actor,tdstEngineObject *model,\n    HIE_tdstSuperObject *child,AI_tdstNodeInterpret *next,uint64_t before)\n{\n    int site,rank;\n    AI_tdstMind *m,*prototype;\n    AI_tdstNodeInterpret *t;\n    MS_tdxHandleToStandardGame st;\n    OsoHatchSpawn s={0};\n    if (!actor || oso_seat() || (site=oso_marker_index(actor))<0) return;\n    oso_marker665[site]=(OsoMarker665){0};\n    if (!model || !child || !gp_stDynamicWorld || !g_stEngineStructure.g_hMainActor ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro ||\n        !(m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(actor))) || m->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(m,6,1,1,1)) || next!=t+219 || !oso_hatch_shape(t,258,0x45856ccau) ||\n        t[212].uParam.p_stEngObjValue!=model || !(st=model->h_StandardGame) ||\n        st->otObjectPersonalType!=10 || st->otObjectFamilyType!=9 || st->otObjectModelType!=10 ||\n        !(st->ucMiscFlags&GAM_C_Always) || !(prototype=oso_bast_mind(model)) ||\n        !(s.model=prototype->p_stAIModel) || t[226].uParam.p_stModel!=s.model ||\n        (rank=oso_hatch_index(child,9,10))<0 || !oso_marker_rest(actor,child) ||\n        !(s.serial=oso_bast_barrel_serial(rank,child,actor)) || s.serial!=before+1 ||\n        !(s.mind=oso_bast_mind(HIE_fn_hGetSuperObjectObject(child))) ||\n        s.mind==prototype || s.mind->p_stAIModel!=s.model || !m->p_stDsgMem || !s.mind->p_stDsgMem ||\n        s.mind->p_stDsgMem==prototype->p_stDsgMem) return;\n    s.actor=child;\n    s.generator=actor;\n    s.world=gp_stDynamicWorld;\n    s.ray=g_stEngineStructure.g_hMainActor;\n    s.visit=oso_scene_visit();\n    s.submap=g_stEngineStructure.lSubMapNumber;\n    oso_marker665[site].birth=s;\n    oso_marker665[site].parent=m;\n    oso_marker665[site].parent_mem=m->p_stDsgMem;\n    oso_marker665[site].child_mem=s.mind->p_stDsgMem;\n    oso_marker665[site].rank=rank;\n}\n\nstatic int oso_marker_pair(const OsoMarker665 *r,int site)\n{\n    const OsoHatchSpawn *s=&r->birth;\n    HIE_tdstSuperObject *d0,*d5;\n    AI_tdstDsgMem *p,*c;\n    AI_tdstNodeInterpret *fly;\n    AI_tdstComport *phases;\n    if (!s->serial || s->world!=gp_stDynamicWorld || s->ray!=g_stEngineStructure.g_hMainActor ||\n        s->visit!=oso_scene_visit() || s->submap!=g_stEngineStructure.lSubMapNumber ||\n        g_stAlways.ulMaxNumberOfAlways>1024 ||\n        s->serial!=oso_hatch_live(r->rank,s->actor,s->generator)) return 0;\n    for (unsigned long j=0;j<g_stAlways.ulMaxNumberOfAlways;j++)\n        if (j!=r->rank && g_stAlways.d_hAlwaysGenerator[j]==s->generator) return 0;\n    if (oso_hatch_index(s->actor,9,10)!=(int)r->rank || s->actor->hFatherDyn!=s->world ||\n        oso_std(s->actor)->eInitFlagWhenDeadOrTaken || HIE_fn_SO_bIsSuperimposed(s->actor) ||\n        !oso_hatch_unique(s->generator,47+site) || oso_marker_index(s->generator)!=site ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->generator))!=r->parent ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->actor))!=s->mind ||\n        s->mind->p_stAIModel!=s->model || !oso_bast_fields(r->parent,33,9) ||\n        !oso_bast_fields(s->mind,51,11)) return 0;\n    p=r->parent->p_stDsgMem;\n    c=s->mind->p_stDsgMem;\n    if (p!=r->parent_mem || c!=r->child_mem || p->p_cDsgMemBuffer==c->p_cDsgMemBuffer ||\n        !oso_cage_lum_field(p,0,0,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(p,1,32,eDsgVarType_Boolean,0,1) || p->p_cDsgMemBuffer[32]!=1 ||\n        !oso_cage_lum_field(p,5,16,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(c,0,50,eDsgVarType_0To255,0,1) || c->p_cDsgMemBuffer[50]!=3) return 0;\n    memcpy(&d0,p->p_cDsgMemBuffer,sizeof d0);\n    memcpy(&d5,p->p_cDsgMemBuffer+16,sizeof d5);\n    fly=oso_hatch_rule(s->mind,6,5,1,1);\n    if (d0!=s->ray || d5!=s->actor || !oso_hatch_shape(fly,92,0xc58cf06bu)) return 0;\n    phases=s->model->p_stScriptAIIntell->p_stComport;\n    return fly[90].uParam.pComport==phases+5 && phases[5].ucNbRules==1 &&\n        !phases[5].p_stSchedule && phases[5].p_stRules &&\n        oso_hatch_shape(phases[5].p_stRules->p_stNodeInterpret,104,0x022dadceu);\n}\n\n/* Only on a native miss at I2r1 node 5. The original tree performs\n * the entire handoff, including the World reference and native wait. */\nstatic int oso_marker_detect(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *body,\n                      HIE_tdstSuperObject *query,AI_tdstNodeInterpret *next)\n{\n    int site;\n    AI_tdstNodeInterpret *t;\n    OsoMarker665 *r;\n    HIE_tdstSuperObject *world;\n    OsoChargePilot hits[3]={0};\n    int found=0;\n    unsigned long stopped=GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic;\n    if (!actor || actor!=body || query!=g_stEngineStructure.g_hMainActor ||\n        (site=oso_marker_index(actor))<0 || !oso_frh_play() || oso_mega_blocked() ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro) return 0;\n    r=oso_marker665+site;\n    if (r->birth.generator!=actor || !oso_marker_pair(r,site) || !oso_marker_rest(actor,r->birth.actor) ||\n        r->parent->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(r->parent,6,2,1,1)) || next!=t+5 || !oso_hatch_shape(t,50,0x5126760cu) ||\n        t[36].uParam.pComport!=r->birth.mind->p_stIntelligence->p_stCurrentComport ||\n        t[48].uParam.pComport!=(AI_tdstComport *)r->parent->p_stAIModel->p_stScriptAIIntell->p_stComport+2 ||\n        (oso_std(r->birth.actor)->ulCustomBits&stopped)!=stopped) return 0;\n    /* A simultaneous crossing must work whichever witness is nearest\n     * when the native Lum scheduler next selects its pickup owner. */\n    for (int seat=2;seat<=4;seat++) {\n        OsoChargePilot pilot;\n        if (r->contact[seat-2].seat) return 0;\n        if (!oso_marker786_frh_pilot(seat,&pilot) || !oso_fixed_picker(seat,pilot.hero) ||\n            !fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(actor,0,1,pilot.hero)) continue;\n        hits[seat-2]=pilot;\n        found=1;\n    }\n    if (!found || !(world=oso_credit_world()) ||\n        t[8].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(world) ||\n        !oso_marker_pair(r,site)) return 0;\n    for (int i=0;i<3;i++) if (hits[i].seat && !oso_marker786_frh_same(hits+i)) return 0;\n    memcpy(r->contact,hits,sizeof hits);\n    return 1;\n}\n\n/* I1 also sets UnseenFrozen. Admit AI and mechanics together while\n * the existing pickup scope targets the witnessed player. I5 clears\n * that bit on success; native I6 then times and retires the child. */\nstatic int oso_marker_motion(HIE_tdstSuperObject *actor)\n{\n    if (!actor || actor!=oso_running_pickup || oso_reaction_kind!=1 || oso_seat()) return 0;\n    for (int i=0;i<2;i++) {\n        const OsoMarker665 *r=oso_marker665+i;\n        if (actor!=r->birth.actor) continue;\n        for (int j=0;j<3;j++) {\n            const OsoChargePilot *p=r->contact+j;\n            if (!p->seat || p->hero!=oso_pickup_owner || !oso_marker786_frh_same(p) || oso_mega_blocked() ||\n                !oso_fixed_picker(p->seat,oso_pickup_owner) || !oso_marker_pair(r,i)) continue;\n            return !(oso_std(actor)->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic));\n        }\n    }\n    return 0;\n}', b'/* Keep the per-site GenerateObject receipts until this visit ends.\n * d5 is an engine-owned link, never authority to dereference a pool slot. */\ntypedef struct {\n    OsoHatchSpawn birth;\n    const P666Site *site;\n    AI_tdstMind *parent;\n    AI_tdstDsgMem *parent_mem,*child_mem;\n    OsoChargePilot contact[3];\n    unsigned long rank;\n} OsoMarker665;\nstatic OsoMarker665 oso_marker665[P666_CAP];\n\nstatic int oso_marker_index(HIE_tdstSuperObject *so)\n{\n    return p666_site(so,0);\n}\n\nstatic int oso_marker_rest(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *child)\n{\n    MTH3D_tdstVector *a=POS_fn_p_stGetTranslationVector(actor->hGlobalMatrix);\n    MTH3D_tdstVector *b=POS_fn_p_stGetTranslationVector(child->hGlobalMatrix);\n    return b->xX==a->xX && b->xY==a->xY && b->xZ==a->xZ+1.f;\n}\n\n/* The callback runs before the parent assigns d5 and child.d0. */\nstatic void oso_marker_birth(HIE_tdstSuperObject *actor,tdstEngineObject *model,\n    HIE_tdstSuperObject *child,AI_tdstNodeInterpret *next,uint64_t before)\n{\n    int site,rank;\n    const P666Site *profile;\n    AI_tdstMind *m,*prototype;\n    AI_tdstNodeInterpret *t;\n    MS_tdxHandleToStandardGame st;\n    OsoHatchSpawn s={0};\n    if (!actor || oso_seat() || (site=oso_marker_index(actor))<0) return;\n    oso_marker665[site]=(OsoMarker665){0};\n    if (!(profile=p666_get(site)) || !model || !child || !gp_stDynamicWorld || !g_stEngineStructure.g_hMainActor ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro ||\n        !(m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(actor))) || m->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(m,6,1,1,1)) || next!=t+219 || !oso_hatch_shape(t,258,0x45856ccau) ||\n        t[212].uParam.p_stEngObjValue!=model || !(st=model->h_StandardGame) ||\n        st->otObjectPersonalType!=profile->prototype-1 || st->otObjectFamilyType!=9 || st->otObjectModelType!=profile->child ||\n        !(st->ucMiscFlags&GAM_C_Always) || !(prototype=oso_bast_mind(model)) ||\n        !(s.model=prototype->p_stAIModel) || t[226].uParam.p_stModel!=s.model ||\n        (rank=oso_hatch_index(child,9,profile->child))<0 || !oso_marker_rest(actor,child) ||\n        !(s.serial=oso_bast_barrel_serial(rank,child,actor)) || s.serial!=before+1 ||\n        !(s.mind=oso_bast_mind(HIE_fn_hGetSuperObjectObject(child))) ||\n        s.mind==prototype || s.mind->p_stAIModel!=s.model || !m->p_stDsgMem || !s.mind->p_stDsgMem ||\n        s.mind->p_stDsgMem==prototype->p_stDsgMem) return;\n    s.actor=child;\n    s.generator=actor;\n    s.world=gp_stDynamicWorld;\n    s.ray=g_stEngineStructure.g_hMainActor;\n    s.visit=oso_scene_visit();\n    s.submap=g_stEngineStructure.lSubMapNumber;\n    oso_marker665[site].site=profile;\n    oso_marker665[site].birth=s;\n    oso_marker665[site].parent=m;\n    oso_marker665[site].parent_mem=m->p_stDsgMem;\n    oso_marker665[site].child_mem=s.mind->p_stDsgMem;\n    oso_marker665[site].rank=rank;\n}\n\nstatic int oso_marker_pair(const OsoMarker665 *r,int site)\n{\n    const OsoHatchSpawn *s=&r->birth;\n    HIE_tdstSuperObject *d0,*d5;\n    AI_tdstDsgMem *p,*c;\n    AI_tdstNodeInterpret *fly;\n    AI_tdstComport *phases;\n    if (!r->site || r->site!=p666_get(site) || !s->serial || s->world!=gp_stDynamicWorld || s->ray!=g_stEngineStructure.g_hMainActor ||\n        s->visit!=oso_scene_visit() || s->submap!=g_stEngineStructure.lSubMapNumber ||\n        g_stAlways.ulMaxNumberOfAlways>1024 ||\n        s->serial!=oso_hatch_live(r->rank,s->actor,s->generator)) return 0;\n    for (unsigned long j=0;j<g_stAlways.ulMaxNumberOfAlways;j++)\n        if (j!=r->rank && g_stAlways.d_hAlwaysGenerator[j]==s->generator) return 0;\n    if (oso_hatch_index(s->actor,9,r->site->child)!=(int)r->rank || s->actor->hFatherDyn!=s->world ||\n        oso_std(s->actor)->eInitFlagWhenDeadOrTaken || HIE_fn_SO_bIsSuperimposed(s->actor) ||\n        !oso_hatch_unique(s->generator,r->site->uid) || oso_marker_index(s->generator)!=site ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->generator))!=r->parent ||\n        oso_bast_mind(HIE_fn_hGetSuperObjectObject(s->actor))!=s->mind ||\n        s->mind->p_stAIModel!=s->model || !oso_bast_fields(r->parent,33,9) ||\n        !oso_bast_fields(s->mind,51,11)) return 0;\n    p=r->parent->p_stDsgMem;\n    c=s->mind->p_stDsgMem;\n    if (p!=r->parent_mem || c!=r->child_mem || p->p_cDsgMemBuffer==c->p_cDsgMemBuffer ||\n        !oso_cage_lum_field(p,0,0,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(p,1,32,eDsgVarType_Boolean,0,1) || p->p_cDsgMemBuffer[32]!=1 ||\n        !oso_cage_lum_field(p,5,16,eDsgVarType_Perso,0,4) ||\n        !oso_cage_lum_field(c,0,50,eDsgVarType_0To255,0,1) || c->p_cDsgMemBuffer[50]!=3) return 0;\n    memcpy(&d0,p->p_cDsgMemBuffer,sizeof d0);\n    memcpy(&d5,p->p_cDsgMemBuffer+16,sizeof d5);\n    fly=oso_hatch_rule(s->mind,6,5,1,1);\n    if (d0!=s->ray || d5!=s->actor || !oso_hatch_shape(fly,92,0xc58cf06bu)) return 0;\n    phases=s->model->p_stScriptAIIntell->p_stComport;\n    return fly[90].uParam.pComport==phases+5 && phases[5].ucNbRules==1 &&\n        !phases[5].p_stSchedule && phases[5].p_stRules &&\n        oso_hatch_shape(phases[5].p_stRules->p_stNodeInterpret,104,0x022dadceu);\n}\n\n/* Only on a native miss at I2r1 node 5. The original tree performs\n * the entire handoff, including the World reference and native wait. */\nstatic int oso_marker_detect(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *body,\n                      HIE_tdstSuperObject *query,AI_tdstNodeInterpret *next)\n{\n    int site;\n    AI_tdstNodeInterpret *t;\n    OsoMarker665 *r;\n    HIE_tdstSuperObject *world;\n    OsoChargePilot hits[3]={0};\n    int found=0;\n    unsigned long stopped=GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic;\n    if (!actor || actor!=body || query!=g_stEngineStructure.g_hMainActor ||\n        (site=oso_marker_index(actor))<0 || !oso_frh_play() || oso_mega_blocked() ||\n        !g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro) return 0;\n    r=oso_marker665+site;\n    if (r->birth.generator!=actor || !oso_marker_pair(r,site) || !oso_marker_rest(actor,r->birth.actor) ||\n        r->parent->p_stIntelligence!=g_p_stIntelligence ||\n        !(t=oso_hatch_rule(r->parent,6,2,1,1)) || next!=t+5 || !oso_hatch_shape(t,50,0x5126760cu) ||\n        t[36].uParam.pComport!=r->birth.mind->p_stIntelligence->p_stCurrentComport ||\n        t[48].uParam.pComport!=(AI_tdstComport *)r->parent->p_stAIModel->p_stScriptAIIntell->p_stComport+2 ||\n        (oso_std(r->birth.actor)->ulCustomBits&stopped)!=stopped) return 0;\n    /* A simultaneous crossing must work whichever witness is nearest\n     * when the native Lum scheduler next selects its pickup owner. */\n    for (int seat=2;seat<=4;seat++) {\n        OsoChargePilot pilot;\n        if (r->contact[seat-2].seat) return 0;\n        if (!oso_marker786_frh_pilot(seat,&pilot) || !oso_fixed_picker(seat,pilot.hero) ||\n            !fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(actor,0,1,pilot.hero)) continue;\n        hits[seat-2]=pilot;\n        found=1;\n    }\n    if (!found || !(world=oso_credit_world()) ||\n        t[8].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(world) ||\n        !oso_marker_pair(r,site)) return 0;\n    for (int i=0;i<3;i++) if (hits[i].seat && !oso_marker786_frh_same(hits+i)) return 0;\n    memcpy(r->contact,hits,sizeof hits);\n    return 1;\n}\n\n/* I1 also sets UnseenFrozen. Admit AI and mechanics together while\n * the existing pickup scope targets the witnessed player. I5 clears\n * that bit on success; native I6 then times and retires the child. */\nstatic int oso_marker_motion(HIE_tdstSuperObject *actor)\n{\n    if (!actor || actor!=oso_running_pickup || oso_reaction_kind!=1 || oso_seat()) return 0;\n    for (int i=0;i<P666_CAP;i++) {\n        const OsoMarker665 *r=oso_marker665+i;\n        if (actor!=r->birth.actor) continue;\n        for (int j=0;j<3;j++) {\n            const OsoChargePilot *p=r->contact+j;\n            if (!p->seat || p->hero!=oso_pickup_owner || !oso_marker786_frh_same(p) || oso_mega_blocked() ||\n                !oso_fixed_picker(p->seat,oso_pickup_owner) || !oso_marker_pair(r,i)) continue;\n            return !(oso_std(actor)->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic));\n        }\n    }\n    return 0;\n}')]}, {'GAM/GameEng.c': 'abd872af276f888f63278ba35a6b3566b12bf196161eba1ebd45b1352ba87a9b'}, {'GAM/GameEng.c': '21c96b861892d7ee0af980c66e60fd2c8e02c78785d4c91753e79d637ac137e7'})
    apply(src, {'GAM/GameEng.c': [(b'#include "../oso_pickups.h"', b'#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\nstatic unsigned oso_marker1148_live(HIE_tdstSuperObject *,HIE_tdstSuperObject **,unsigned);\n#endif\n#include "../oso_pickups.h"'), (b'/* I1 also sets UnseenFrozen.', b'/* Restrict only the unseen I5 exception. Keep ordinary distance, tie\n * order and exclusions. The scheduler independently checks the winning\n * receipt against the actual scoped owner before AI and mechanics. */\nstatic unsigned oso_marker1148_live(HIE_tdstSuperObject *actor,HIE_tdstSuperObject **heroes,unsigned live)\n{\n    const unsigned long unseen=GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility;\n    unsigned long bits=oso_std(actor)->ulCustomBits;\n    if ((bits&unseen)!=unseen || (bits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic)) || oso_seat())\n        return live;\n    for (int i=0;i<P666_CAP;i++) {\n        const OsoMarker665 *r=oso_marker665+i;\n        unsigned mask=0;\n        if (actor!=r->birth.actor || !oso_marker_pair(r,i) || oso_mega_blocked()) continue;\n        for (int j=0;j<3;j++) {\n            const OsoChargePilot *p=r->contact+j;\n            if ((live&(2u<<j)) && p->seat==j+2 && p->hero==heroes[j+1] &&\n                oso_marker786_frh_same(p) && oso_fixed_picker(j+2,p->hero)) mask|=2u<<j;\n        }\n        /* No valid guest receipt: leave native selection and culling intact. */\n        return mask ? mask : live;\n    }\n    return live;\n}\n\n/* I1 also sets UnseenFrozen.')]}, {'GAM/GameEng.c': '21c96b861892d7ee0af980c66e60fd2c8e02c78785d4c91753e79d637ac137e7'}, {'GAM/GameEng.c': '4fb23f74ccd02ea3db8f87bad8bb79d66c4106bf4e00bf8561228cc22c825f70'})

    import campaign_patch
    campaign_patch.install(src.parent, "host" if headless else "windows")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("checkout", type=Path)
    p.add_argument("--headless", action="store_true", help="Null video for the server/test build only")
    opt = p.parse_args()
    setup(opt.checkout, opt.headless)
