#if !defined(RAYMAN2_REGRESS) || !defined(_M_IX86)
#error This driver requires an isolated Win32 regression build
#endif
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"
#include "GLI/devinfo.h"

static tdstGliCaps null_caps = {
    sizeof(tdstGliCaps),
    (tdeDriverCaps)(E_DRV_IsHardware | E_DRV_CanBeWindowed | E_DRV_SupportAlphaTest | E_DRV_ReadjustViewport),
    (tdeTextureCaps)(E_TEX_SupportNonSquare | E_TEX_SupportMipMap),
    0, 0, 4096, 268435456, 268435456, 0, 0, 60.0f
};
static long null_pitch = 3840;

long __cdecl GLI_DRV_fn_lGetAllDisplayConfig(GLI_tdfn_lAddDisplayInfo add)
{
    long d, dev, m;
    add(0,0,0,"dll_bmp",2);
    d = add(0,0,0,"dispadd",0);
    add(d,0,0,"dispname",(long)"display");
    add(d,0,0,"dispdesc",(long)"Regression display");
    add(d,0,0,"dispparam",0);
    dev = add(d,0,0,"dev_add",0);
    add(d,dev,0,"dev_name",(long)"Direct3D HAL");
    add(d,dev,0,"dev_desc",(long)"Memory only");
    add(d,dev,0,"dev_param",0);
    add(d,dev,0,"dev_caps",(long)&null_caps);
    m = add(d,0,0,"modeadd",0);
    add(d,0,m,"modefs",1);
    add(d,0,m,"modebpp",16);
    add(d,0,m,"modew",1920);
    add(d,0,m,"modeh",1080);
    return 1;
}

long __cdecl GLI_DRV_fnl_EnumModes(char *driver, char *device)
{
    GLI_g_AddDisplayMode(1,640,480,16);
    GLI_g_AddDisplayMode(1,1920,1080,16);
    return 1;
}

void __cdecl GLI_DRV_xInitDriver(HWND hwnd, BOOL fullscreen, LONG width, LONG height, int bpp)
{
    static GLI_tdstZListe list;
    static unsigned char storage[GLI_C_lZListeDataSize];
    list.p_ucAllocBase = storage;
    GLI_g_GliBigGlobals->p_TheZListe = &list;
    GLI_g_GliBigGlobals->ulCurrentZTable = 0;
    GLI_DRV_xClearViewingList();
    GLI_g_WindowHandle = hwnd;
    memcpy(GLI_g_GliCaps, &null_caps, sizeof(null_caps));
    if (width > 0 && width <= 1920) null_pitch = width * 2;
}

long __cdecl GLI_DRV_bLockDevice(void **screen, LONG *pitch)
{
    static unsigned short pixels[1920 * 1080];
    *screen = pixels;
    *pitch = null_pitch;
    return 1;
}

void __cdecl GLI_DRV_vGetStats(unsigned long *a, unsigned long *b)
{
    if (a) *a = 0;
    if (b) *b = 0;
}
