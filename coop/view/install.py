"""Install client-view hooks in a disposable checkout, after or before actor/world hooks."""
from pathlib import Path
import argparse


def install(checkout):
    source = checkout / "Rayman2.exe" / "src"
    header = source / "oso_view.h"
    game = source / "GAM" / "GameEng.c"
    renderer = source / "HIE" / "HieDraw.c"
    anchors = {
        source / "INO" / "INO.c": [
            (b"    if (IDirectInput_CreateDevice(INO_PC_g_pDirectInput, &lpddi->guidInstance, &pDev, NULL) != 0) {",
             b"""#ifdef OSO_WGL_GAMEPAD
    /* A second legacy joystick poll would also apply retail button numbers. */
    extern int oso_pad_enabled(void);
    if (GET_DIDEVICE_TYPE(lpddi->dwDevType)==DIDEVTYPE_JOYSTICK && oso_pad_enabled())
        return DIENUM_CONTINUE;
#endif
"""),
            (b"        if (hrRead == 0) {\n            return 1;\n        }",
             b"""#ifdef OSO_WGL_GAMEPAD
        if (!hrRead) {
            extern void oso_pad_read(HWND,unsigned char *);
            oso_pad_read(INO_PC_g_hWnd,pBuf);
        }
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
    edits = {}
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
