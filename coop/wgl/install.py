"""Install WGL GL3 in a disposable Windows checkout targeting native Win32."""
from pathlib import Path
import argparse
import shutil

HERE = Path(__file__).resolve().parent


def install(root):
    gl = root / "GliGL3vf.dll"
    edits = {}

    def transform(path, pairs):
        data = path.read_text(encoding="latin1")
        for before, after in pairs:
            if data.count(before) != 1:
                raise ValueError(f"{path}: expected one {before[:60]!r}")
            data = data.replace(before, after)
        edits[path] = data

    main = root / "CMakeLists.txt"
    if "# OSO_WGL" not in main.read_text(encoding="latin1"):
        transform(main, [('if(R2_GLI_GL3)\n  if(NOT R2_USE_SDL OR NOT TARGET SDL3::SDL3-shared)',
                          '# OSO_WGL\nif(WIN32 AND NOT R2_USE_SDL)\n  add_subdirectory(GliGL3vf.dll)\n'
                          'elseif(R2_GLI_GL3)\n  if(NOT R2_USE_SDL OR NOT TARGET SDL3::SDL3-shared)')])
    if "src/oso_wgl.c" not in (gl / "CMakeLists.txt").read_text(encoding="latin1"):
        transform(gl / "CMakeLists.txt", [
            ('USE_GLI_GL USE_SDL inline=__inline','USE_GLI_GL inline=__inline'),
            ('target_link_libraries(GliGL3vf PRIVATE SDL3::SDL3-shared)',
             'target_sources(GliGL3vf PRIVATE src/oso_wgl.c)\n'
             'target_link_libraries(GliGL3vf PRIVATE opengl32 gdi32 user32)')])
        for name in ("driver/ogl_drv", "device/ogl_dev", "render/ogl_draw", "render/ogl_hw"):
            path = gl / "src" / (name + ".c")
            transform(path, [('#include <SDL3/SDL.h>', '#include "oso_wgl.h"')])
        path = gl / "src/device/ogl_dev.c"
        data = edits[path]

        def replace(start, end, new):
            nonlocal data
            a = data.index(start)
            b = data.index(end, a)
            data = data[:a] + new + data[b:]

        replace("static SDL_Window *fn_p_stGetSDLWindow", "/*\n ---",
                "static SDL_Window *fn_p_stGetSDLWindow(HWND hWnd)\n"
                "{ return IsWindow(hWnd) ? (void *)hWnd : NULL; }\n\n")
        replace("    SDL_GL_SetAttribute(", "    GLI_g_hGLContext = SDL_GL_CreateContext", "")
        replace("/* The window's size and border", "/*\n ---",
                "long __cdecl GLI_fn_bSetFullscreenMode(long width, long height)\n"
                "{ return SDL_SetWindowFullscreen(GLI_g_p_stSDLWindow, 1); }\n"
                "void __cdecl GLI_fn_vPrepareFullscreenShow(long width, long height)\n"
                "{ GLI_fn_bSetFullscreenMode(width,height); }\n\n")
        replace("            if ( gs_bWindowedRectSaved )", "            SDL_SyncWindow", "")
        edits[path] = data.replace("no SDL window for the engine's window", "invalid Win32 window")
    # A borderless mode change adjusts the logical canvas. Releasing the
    # driver here would invalidate textures and the live rendering context.
    gli = root / "Rayman2.exe/src/GLI"
    dev = gl / "src/device/ogl_dev.c"
    api = "OSO_ResizeCanvas"
    body = edits.get(dev, dev.read_text(encoding="latin1"))
    if api not in body:
        edits[dev] = body + """
__declspec(dllexport) int __cdecl OSO_ResizeCanvas(long width, long height)
{
    if (!GLI_g_hGLContext || wglGetCurrentContext()!=GLI_g_hGLContext ||
        width<=0 || height<=0) return 0;
    GLI_g_SavedWidth=width;
    GLI_g_SavedHeight=height;
    GLI_g_ClientRect.left=GLI_g_ClientRect.top=0;
    GLI_g_ClientRect.right=width;
    GLI_g_ClientRect.bottom=height;
    GLI_g_ScreenRect=GLI_g_ClientRect;
    GLI_fn_vSetViewport(width,height,GLI_g_lDrawableWidth,GLI_g_lDrawableHeight);
    return 1;
}
"""
    path = gli / "DevVpt.c"
    if api not in path.read_text(encoding="latin1"):
        edits[path] = path.read_text(encoding="latin1") + """
long __cdecl OSO_ResizeDevice(long width, long height)
{
    typedef int (__cdecl *Resize)(long,long);
    HMODULE gl=GetModuleHandleA("GliGL3vf.dll");
    Resize resize=gl ? (Resize)GetProcAddress(gl,"OSO_ResizeCanvas") : NULL;
    GLD_tdpstDevice d=GLD_PC_pGetDevice(0);
    int i;
    if (!d || !resize || !resize(width,height)) return 0;
    d->stDevAttrib.dwFullScreenModeX=d->stDevAttrib.dwWidth=width;
    d->stDevAttrib.dwFullScreenModeY=d->stDevAttrib.dwHeight=height;
    for (i=0;i<C_NB_MAX_VPT_IN_DEV;++i)
        if (d->pstViewports[i]) fn_vUpdateViewportSizesInPixels(d,d->pstViewports[i]);
    return 1;
}
"""
    path = gli / "Init_Gli_helpers.c"
    if "OSO_ResizeDevice" not in path.read_text(encoding="latin1"):
        transform(path, [
            ("if (GLI_PC_gs_lDeferredModeSentinel != -1) {",
             "if (lSlot<0 || lSlot>2 || !GLI_PC_a_stStandardDisplayMode[lSlot].ucEnabled) return 0;\n"
             "    if (GLI_PC_gs_lDeferredModeSentinel != -1) {"),
            ("    GAM_PC_fn_vPostResumeAfterFocus();","    GAM_PC_fn_vPostResumeAfterFocus();\n    return 1;"),
            ("""    if (idx == -1 || idx > 2)
        return 0;
    if (GLI_PC_a_stStandardDisplayMode[idx].ucEnabled == 0)
        return 0;
    GLI_PC_g_lCurrentModeIndex = GLI_PC_a_stStandardDisplayMode[idx].lModeIndex;
    GLI_vCloseGli();
    GLI_xInitGli();
    GLI_vComputeTextures();
    GLD_fn_bChangeDeviceDisplayMode(0);""",
             """    long mode;
    extern long __cdecl OSO_ResizeDevice(long,long);
    GLI_PC_gs_lDeferredModeSentinel = -1;
    if (idx<0 || idx>2 || !GLI_PC_a_stStandardDisplayMode[idx].ucEnabled) return 0;
    mode=GLI_PC_a_stStandardDisplayMode[idx].lModeIndex;
    if (mode<0 || mode>=(long)GLI_PC_g_ulNbDisplayModes) return 0;
    if (!OSO_ResizeDevice(GLI_PC_a_stDisplayMode[mode].ulWidth,
                          GLI_PC_a_stDisplayMode[mode].ulHeight)) return 0;
    GLI_PC_g_lCurrentModeIndex=mode;""")])
    path = gl / "src/render/ogl_draw.c"
    modes = gli / "Init_Gli_helpers.c"
    presentation = edits.get(modes, modes.read_text(encoding="latin1"))
    if "oso_panel_size" not in presentation:
        # The retail game only understands three resolution slots. Keep their
        # indices, but use proportional canvases on the actual monitor instead
        # of stretching 640x480, 800x600 and 1024x768 to the desktop.
        select = "    GLI_PC_g_lCurrentModeIndex = -1;"
        commit = "    GLI_PC_g_lCurrentModeIndex=mode;"
        if presentation.count(select) != 1 or presentation.count(commit) != 1:
            raise ValueError("Unexpected GLI display mode hooks")
        presentation = presentation.replace(select, """
    extern int oso_panel_size(long *,long *);
    extern int oso_option(const wchar_t *,int,int);
    long w,h;
    if (oso_panel_size(&w,&h)) {
        int i, slot=oso_option(L"Resolution",2,2);
        GLI_PC_g_ulNbDisplayModes=3;
        for (i=0;i<3;i++) {
            GLI_PC_tdstDisplayMode *m=&GLI_PC_a_stDisplayMode[i];
            m->ulWidth=(w*(i+2)+2)/4;
            m->ulHeight=(h*(i+2)+2)/4;
            m->ulFullScreen=1;
            m->ulBpp=16;
            GLI_PC_a_stStandardDisplayMode[i].lModeIndex=i;
            GLI_PC_a_stStandardDisplayMode[i].ucEnabled=1;
        }
        GLI_PC_g_lCurrentModeIndex=slot;
        return 1;
    }
""" + select)
        edits[modes] = presentation.replace(commit, commit + """
    { extern void oso_save_option(const wchar_t *,unsigned long);
      oso_save_option(L"Resolution",(unsigned long)idx); }""")
    data = edits.get(path, path.read_text(encoding="latin1"))
    if "oso_hud.inc" not in data:
        a = data.index("static void fn_vDrawBitmapQuad(")
        b = data.index("    M_GL(Disable)(GL_BLEND);",a)
        data = data[:b] + """    if (oso_blend_text) {
        M_GL(Enable)(GL_BLEND);
        M_GL(BlendFunc)(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    } else """ + data[b:]
        data = data[:a] + "static int oso_blend_text;\n" + data[a:]
        edits[path] = data + '\n#include "oso_hud.inc"\n'
    shutil.copyfile(HERE / "oso_hud.inc",gl / "src/render/oso_hud.inc")
    shutil.copyfile(HERE / "oso_hud_layout.h",gl / "src/render/oso_hud_layout.h")
    for path, data in edits.items():
        path.write_bytes(data.encode("latin1"))
    shutil.copyfile(HERE / "oso_wgl.c",gl / "src/oso_wgl.c")
    shutil.copyfile(HERE / "oso_wgl.h",gl / "include/oso_wgl.h")
    if __package__:
        from . import pad_sdk
    else:
        import pad_sdk
    pad_sdk.install(root)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("checkout", type=Path)
    install(cli.parse_args().checkout)
