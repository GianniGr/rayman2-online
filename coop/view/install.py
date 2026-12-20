"""Install client-view hooks in a disposable checkout, after or before actor/world hooks."""
from pathlib import Path
import argparse


def install(checkout):
    source = checkout / "Rayman2.exe" / "src"
    header = source / "oso_view.h"
    game = source / "GAM" / "GameEng.c"
    renderer = source / "HIE" / "HieDraw.c"
    anchors = {
        source / "AI" / "Operator.c": [
            (b"        fn_vOperatorGetField(eFieldId, hSuperObjPerso, (AI_tdstGetSetParam *)p_lValue);",
             b"        /* Keep the native field lookup and typed result. */\n",
             b"\n        if (eFieldId==eField_Position && M_IsVectorType((AI_tdstGetSetParam *)p_lValue)) {\n"
             b"            extern void oso_ski_water_read(void *,void *,void *,MTH3D_tdstVector *);\n"
             b"            oso_ski_water_read(p_SuperObjPerso,hSuperObjPerso,p_stTree-1,\n"
             b"                &M_GetSetParam_stVertexValue((AI_tdstGetSetParam *)p_lValue));\n"
             b"        }"),
        ],
        source / "AI" / "CAM_Proc.c": [
            (b"    CAM_fn_vInitCameraStructure(_hSuperObjPerso,&stStruct);",
             b"    extern int oso_ride_history(HIE_tdstSuperObject *,MS_tdxHandleToCineinfo);\n"
             b"    extern int oso_ride_remind(MS_tdxHandleToCineinfo,DNM_tdstDynamics *);\n"
             b"    int oso_ride=oso_ride_history(_hSuperObjPerso,hCineinfo);\n"),
            (b"!MTH3D_M_bIsNullVector(MTH_M_p_stMoveGetLinear(DNM_M_p_stReportGetAbsoluteCurrPosition(DNM_M_p_stDynamicsGetReport(p_stDynamics))))",
             b"(!oso_ride || !oso_ride_remind(hCineinfo,p_stDynamics)) &&\n        "),
            (b"    CAM_fn_vUpdateGeneralCamera(&stStruct);",
             b"    extern float oso_ski_lens_work(MS_tdxHandleToCineinfo);\n"
             b"    extern float oso_jail_slide_step(MS_tdxHandleToCineinfo);\n"
             b"    float oso_step=oso_ski_lens_work(hCineinfo);\n"
             b"    float oso_slide=oso_step>0 ? 0 : oso_jail_slide_step(hCineinfo);\n"
             b"    if (oso_slide>0 && g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime) {\n"
             b"        stStruct.cTgtPersoIsMovingRelative=1;\n"
             b"        oso_step=oso_slide;\n"
             b"    }\n",
             b"\n    /* CAM_fn_vComputeSpeed's moving-target terms for a mirrored skier or slider.\n"
             b"     * Only raise the local parser speed; do not write a dynamics report. */\n"
             b"    if (oso_step>0 && stStruct.hCineinfoWork->hSuperObjectTargeted==g_stEngineStructure.g_hMainActor &&\n"
             b"        !stStruct.hCineinfoWork->hSecondSuperObjectTargeted && !(stStruct.hCineinfoWork->uwIAFlags &\n"
             b"        (C_IAFlags_NoDynSpeed|C_IAFlags_PositionIsAlreadyComputed|C_IAFlags_TargetIsAlreadyComputed)) &&\n"
             b"        !(stStruct.hCineinfoWork->uwDNMFlags & DNM_CAM_C_NoLinearParsing)) {\n"
             b"        float dt=M_xGetUsefulDeltaTimeInSeconds(g_stEngineStructure.stEngineTimer);\n"
             b"        if (dt>0) {\n"
             b"            float speed=oso_step/dt*CAM_C_xDynSpeed_LinearMulPerso;\n"
             b"            if (speed>stStruct.stCptPos.xLinearSpeed) stStruct.stCptPos.xLinearSpeed=speed;\n"
             b"            if (oso_slide>0 && !(stStruct.hCineinfoWork->uwDNMFlags & DNM_CAM_C_NoTargetParsing)) {\n"
             b"                speed=oso_slide/dt*CAM_C_xDynSpeed_TargetMulPerso;\n"
             b"                if (speed>stStruct.stCptPos.xTargetSpeed) stStruct.stCptPos.xTargetSpeed=speed;\n"
             b"            }\n"
             b"        }\n"
             b"    }"),
        ],
        source / "INO" / "INO.c": [
            (b"    if (IDirectInput_CreateDevice(INO_PC_g_pDirectInput, &lpddi->guidInstance, &pDev, NULL) != 0) {",
             b"""#ifdef OSO_WGL_GAMEPAD
    /* A second legacy joystick poll would also apply retail button numbers. */
    extern int oso_pad_enabled(void);
    if (GET_DIDEVICE_TYPE(lpddi->dwDevType)==DIDEVTYPE_JOYSTICK && oso_pad_enabled())
        return DIENUM_CONTINUE;
#endif
"""),
        ],
        source / "SCT" / "Sectdraw.c": [
            (b"void __cdecl SCT_fn_vSendSectorToViewportDynamic(",
             b"extern void oso_razor_view_send(void *,void *,long);\n"
             b"extern int oso_razor_view_hide(void *);\n"),
            (b"\tGEO_vSetZFarTransparencyZone( MTH_C_ZERO );", b"\t/* Guest hull uses this sector's fog and lights. */\n",
             b"\n\toso_razor_view_send(_p_stVpt,_hSprObjSector,_lDrawMask);"),
            (b"\t\thCharacterSO = hCharacter->hPointerOfCharacter;", b"\t\t/* Skip duplicate hull, staged bodies and shadows. */\n",
             b"\n\t\tif (oso_razor_view_hide(hCharacterSO)) continue;"),
        ],
        game: [
            (b"void fn_vEngine(void)", b'#include "../oso_view.h"\n\n'),
            # Inside the native full step, before the party pause/retry gate
            # and clone allocation. Placement must see that same roster.
            (b"        PRF_fn_vStartChrono(PRF_C_ulFctLogic, PRF_C_pvMisc);",
             b"        oso_poll();\n"),
            (b"        PRF_fn_vStartChrono(PRF_C_ulFctCamera, PRF_C_pvMisc);",
             b"        oso_view_apply();\n        oso_preview_begin(1);\n"),
            (b"        PRF_fn_vStopChrono(PRF_C_ulFctCamera, PRF_C_pvMisc);",
             b"        oso_preview_end();\n"),
            (b"        SCT_fn_vSendSectorWhereIAmToViewportWithMirror(\n"
             b"            &stCameraPos, GAM_g_hDevice3D, GAM_g_hViewport3D, &g_stEngineStructure.stViewportAttr,\n"
             b"            hCamSector, GAM_g_ulDisplayMode);",
             b"        oso_preview_begin(2);\n", b"\n        oso_preview_end();"),
        ],
        renderer: [
            (b"void HIE_fn_vSendCharacterToViewport\n",
             b"extern void oso_view_drawn(void *actor);\nextern int oso_scene_hide_actor(void *actor);\n"
             b"extern int oso_shell_proxy_hide(void *actor);\nextern int oso_ski_view_hide(void *actor);\n"
             b"extern int oso_mine_view_hide(void *actor);\n"),
            (b"    if ( HIE_fn_SO_bIsSuperimposed (_hSprObj) || !M_ObjectIsActive((struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(_hSprObj)) )",
             b"    if (oso_scene_hide_actor(_hSprObj) || oso_shell_proxy_hide(_hSprObj) ||\n"
             b"        oso_ski_view_hide(_hSprObj) || oso_mine_view_hide(_hSprObj)) return;\n"),
            (b"\n        ucNbRLIUse = fn_ucGetNumberOfRLIFromCharacter",
             b"\n        oso_view_drawn(_hSprObj);"),
        ],
    }
    # The vertex setter copies three components; NULL is not a vector.
    # Match CAM_fn_vComputeTarget's no-target result without binding an actor.
    camera = source / "AI" / "CAM_Fnct.c"
    raw = camera.read_bytes()
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    guard = b"    if (stStruct.hCineinfoCurrent->hSuperObjectTargeted == NULL)"
    setter = b"        M_Full_GetSetParam_p_stVertex(p_stValue, NULL);"
    branch = nl.join((guard, b"    {", b"", setter, b"        return p_stTree;", b"    }"))
    if raw.count(branch) != 1 or raw.count(setter) != 1:
        raise SystemExit("Unexpected or already patched camera target: " + str(camera))
    result = nl.join((b"        MTH3D_M_vNullVector(&stStruct.stCptPos.stTarget);",
                      b"        M_Full_GetSetParam_p_stVertex(p_stValue, &stStruct.stCptPos.stTarget);"))
    edits = {camera: raw.replace(setter, result)}
    for path, replacements in anchors.items():
        data = path.read_bytes()
        crlf = b"\r\n" in data
        data = data.replace(b"\r\n", b"\n")
        for key, prefix, *suffix in replacements:
            if data.count(key) != 1 or prefix in data:
                raise SystemExit("Unexpected or already patched source: " + str(path))
            data = data.replace(key, prefix + key + b"".join(suffix), 1)
        edits[path] = data.replace(b"\n", b"\r\n") if crlf else data
    for path in (header, source / "oso_remote.h"):
        with path.open("xb") as file:
            file.write(Path(__file__).with_name(path.name).read_bytes())
    for path, data in edits.items():
        path.write_bytes(data)
    print("Installed OSO client view in", source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    install(parser.parse_args().checkout)
