/*
 ----------------------------------------------------------------------------------------
  ogl_drv.c : driver entry points of the OpenGL 3.3 driver that the Direct3D 6 driver
  implements with DirectDraw: driver information, initialisation, capabilities, display
  modes and the 16-bit bitmap blit. The rest of the driver interface comes from the
  Direct3D 6 driver's device-independent files (GliGL3vf.h).
 ----------------------------------------------------------------------------------------
 */
#include "GliGL3vf/GliGL3vf.h"
#include "GliDX6vf/GLI_TexConvert.h"
#include "GLI/hwdrv_st.h"
#include "GliDX6vf/clip_staging.h"
#include "GliDX6vf/GLI_DriverTable.h"

#include "GAM/GAM_errlog.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

/* Driver capabilities (tdstGliCaps, GLI/devinfo.h) */
#define C_ulDriverCaps      (E_DRV_IsHardware | E_DRV_CanBeWindowed | E_DRV_SupportAlphaTest | E_DRV_ReadjustViewport)
#define C_ulTextureCaps     (E_TEX_SupportNonSquare | E_TEX_SupportMipMap)
/* The texture memory the engine may plan with: GL has no portable query, the driver manages
   its textures itself (docs/PLAN.md "OpenGL driver", open questions) */
#define C_ulTextureMemory   0x40000000u

/* DDPIXELFORMAT records of the screen formats (the engine's defined pixel formats) */
#define C_ulDDPF_RGB        0x00000040u

/*
 ----------------------------------------------------------------------------------------
  Description : the capabilities the engine reads (GLI_PC_g_stGliCaps), as the Direct3D 6
                driver reports them for a hardware device that renders windowed
 ----------------------------------------------------------------------------------------
 */
static void fn_vReadCaps(tdstGliCaps *p_stCaps, long lBpp)
{
    GLint iMaxTexture = 0;
    DWORD a_ulPixelFormat[8];
    const SDL_DisplayMode *p_stMode;

    p_stCaps->ulDriverCaps = (tdeDriverCaps)(p_stCaps->ulDriverCaps | C_ulDriverCaps);
    p_stCaps->ulTextureCaps = (tdeTextureCaps)(p_stCaps->ulTextureCaps | C_ulTextureCaps);
    if ( GLI_g_hGLContext != NULL )
    {
        GLI_g_stGL.p_fn_GetIntegerv(GL_MAX_TEXTURE_SIZE, &iMaxTexture);
    }
    p_stCaps->ulTextureMaxSize = iMaxTexture > 0 ? (unsigned long)iMaxTexture : 0x100;
    p_stCaps->ulTotalTextureMemory = C_ulTextureMemory;
    p_stCaps->ulTotalVideoMemory = C_ulTextureMemory;

    /* primary surface format: 565 in a 16-bit mode, X8R8G8B8 otherwise */
    memset(a_ulPixelFormat, 0, sizeof(a_ulPixelFormat));
    a_ulPixelFormat[0] = sizeof(a_ulPixelFormat);
    a_ulPixelFormat[1] = C_ulDDPF_RGB;
    if ( lBpp == 16 )
    {
        a_ulPixelFormat[3] = 16;
        a_ulPixelFormat[4] = 0xf800;
        a_ulPixelFormat[5] = 0x07e0;
        a_ulPixelFormat[6] = 0x001f;
    }
    else
    {
        a_ulPixelFormat[3] = 32;
        a_ulPixelFormat[4] = 0x00ff0000;
        a_ulPixelFormat[5] = 0x0000ff00;
        a_ulPixelFormat[6] = 0x000000ff;
    }
    p_stCaps->ucPrimarySurfacePixelFormat = GLI_lGetOrAddDefinedPixelFormat(a_ulPixelFormat);

    /* refresh rate of the display (Direct3D 6: measured over 70 vertical blanks); 0 when
       unknown, which the engine replaces by 60 Hz and its own frame timing */
    p_stMode = SDL_GetCurrentDisplayMode(GLI_GL3_g_p_stSDLWindow != NULL
                                         ? SDL_GetDisplayForWindow((SDL_Window *)GLI_GL3_g_p_stSDLWindow)
                                         : SDL_GetPrimaryDisplay());
    p_stCaps->xRefreshRate = (p_stMode != NULL) ? (float)SDL_floor(p_stMode->refresh_rate + 0.5f) : 0.0f;
}

/*
 ----------------------------------------------------------------------------------------
  Description : No OpenGL context: the engine has no way back from GLI_GL3_DRV_xInitDriver (it returns
                nothing, as the Direct3D 6 driver's), so the game ends here with the reason
                (SDL's error) in the log and in a message box
 ----------------------------------------------------------------------------------------
 */
static void fn_vEndOnInitError(void)
{
    char szMessage[1024];

    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "startup: Cannot start the renderer: %s", SDL_GetError());
    SDL_snprintf(szMessage, sizeof(szMessage), "Cannot start the renderer (OpenGL 3.3).\n\n%s", SDL_GetError());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Rayman 2", szMessage, NULL);
    exit(GAM_C_lExitRenderer);
}

static void fn_vForgetStretchedBitmap(void);

void __cdecl
GLI_GL3_DRV_xInitDriver(void *hwnd, unsigned long width, unsigned long height, unsigned long bpp)
{
    /* the engine's viewing list, allocated by the driver as the Direct3D 6 driver does */
    GLI_BIG_GLOBALS->p_TheZListe = malloc(sizeof(GLI_tdstZListe));
    memset(GLI_BIG_GLOBALS->p_TheZListe, 0, sizeof(GLI_tdstZListe));
    ((GLI_tdstZListe *)GLI_BIG_GLOBALS->p_TheZListe)->p_ucAllocBase =
        malloc(GLI_C_lZListeDataSize);
    GLI_BIG_GLOBALS->ulCurrentZTable = 0;
    GLI_DRV_xClearViewingList();
    fn_vForgetStretchedBitmap();

    GLI_g_WindowHandle = hwnd;
    if ( !GLI_fn_bCreateGLContext(hwnd) )
    {
        fn_vEndOnInitError();
    }
    /* the hidden window asks for its mode before it is shown: the device reads the final size */
    GLI_fn_bSetFullscreenMode((SDL_Window *)GLI_GL3_g_p_stSDLWindow, width, height);
    SDL_ShowWindow((SDL_Window *)GLI_GL3_g_p_stSDLWindow);
    SDL_SyncWindow((SDL_Window *)GLI_GL3_g_p_stSDLWindow);
    SDL_RaiseWindow((SDL_Window *)GLI_GL3_g_p_stSDLWindow);

    if ( GLI_GL3_CreateOrResetDevice(hwnd, width, height, bpp) == 0 )
    {
        GLI_g_ActivateGliFlag = 1;
    }
    memset(&GLI_g_stCaps, 0, sizeof(tdstGliCaps));
    fn_vReadCaps(&GLI_g_stCaps, bpp);
    GLI_fn_vInitTextureFormats();
}

/*
 ----------------------------------------------------------------------------------------
  Description : display modes of the primary display, each size once, at 16 bits per
                pixel: the Direct3D 6 driver lists only its 16-bit modes, and the engine's
                mode choice (ubi.ini GLI_Mode) names one of them. Any driver and
                device name is accepted.
 ----------------------------------------------------------------------------------------
 */
static long fn_lForEachDisplayMode(void (*p_fn_vAddMode)(long lWidth, long lHeight))
{
    SDL_DisplayMode **d_p_stModes;
    int iNbModes = 0;
    int i, j;

    d_p_stModes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &iNbModes);
    if ( d_p_stModes == NULL )
    {
        return 0;
    }
    for ( i = iNbModes - 1 ; i >= 0 ; i-- )     /* SDL lists the largest first */
    {
        for ( j = iNbModes - 1 ; j > i ; j-- )
        {
            if ( d_p_stModes[j]->w == d_p_stModes[i]->w && d_p_stModes[j]->h == d_p_stModes[i]->h )
            {
                break;
            }
        }
        if ( j == i )
        {
            p_fn_vAddMode(d_p_stModes[i]->w, d_p_stModes[i]->h);
        }
    }
    SDL_free(d_p_stModes);
    return iNbModes > 0;
}

static void fn_vAddEngineMode(long lWidth, long lHeight)
{
    GLI_fn_lAddDisplayMode(1, lWidth, lHeight, 16);
}

long __cdecl GLI_GL3_DRV_fnl_EnumModes(char *driverName, char *deviceName)
{
    (void)driverName;
    (void)deviceName;
    return fn_lForEachDisplayMode(fn_vAddEngineMode);
}

/* The 16-bit bitmap blit redraws a whole loading screen for every progress bar refresh, where
   only the bar's rows change. The last two stretched bitmaps are kept: each new one is compared
   with the one before, and only the rows that differ are widened and sent to the bitmap
   texture, which holds the rest already (same texels as a whole upload). */
static unsigned short *gs_a_d_usStretch[2] = { NULL, NULL };
static long gs_lStretchSize = 0;        /* pixels each buffer holds */
static long gs_lStretchLast = 0;        /* the buffer of the last bitmap drawn */
static long gs_lStretchWidth = 0;       /* its size (0: the texture does not hold it) */
static long gs_lStretchHeight = 0;

/* a new device: its bitmap texture holds nothing yet */
static void fn_vForgetStretchedBitmap(void)
{
    gs_lStretchWidth = 0;
}

/* 565 pixels widened to 8 bits per channel, as the blit below does */
static void fn_vWiden565(const unsigned short *p_usSrc, unsigned int *p_ulDst, long lNbPixels)
{
    long i;

    for ( i = 0 ; i < lNbPixels ; i++ )
    {
        unsigned long ulP = p_usSrc[i];
        unsigned long ulR = (ulP >> 11) & 0x1f, ulG = (ulP >> 5) & 0x3f, ulB = ulP & 0x1f;

        ulR = (ulR << 3) | (ulR >> 2);
        ulG = (ulG << 2) | (ulG >> 4);
        ulB = (ulB << 3) | (ulB >> 2);
        p_ulDst[i] = 0xff000000u | (ulB << 16) | (ulG << 8) | ulR;
    }
}

/* the 16-bit blit through the kept stretches; 0 when the buffers cannot be had (the caller
   then takes the blit's own path) */
static long fn_bWrite16bChangedRows(void *pSrc, long lW, long lH, long lDW, long lDH,
                                    long lDestLeft, long lDestTop, long lDestRight, long lDestBottom)
{
    unsigned short *p_usNew, *p_usOld;
    unsigned int *d_ulRGBA;
    long lNew, lFirst, lLast;

    if ( gs_lStretchSize < lDW * lDH )
    {
        free(gs_a_d_usStretch[0]);
        free(gs_a_d_usStretch[1]);
        gs_a_d_usStretch[0] = (unsigned short *)malloc((size_t)lDW * (size_t)lDH * 2);
        gs_a_d_usStretch[1] = (unsigned short *)malloc((size_t)lDW * (size_t)lDH * 2);
        gs_lStretchSize = lDW * lDH;
        gs_lStretchWidth = 0;
        if ( gs_a_d_usStretch[0] == NULL || gs_a_d_usStretch[1] == NULL )
        {
            free(gs_a_d_usStretch[0]);
            free(gs_a_d_usStretch[1]);
            gs_a_d_usStretch[0] = gs_a_d_usStretch[1] = NULL;
            gs_lStretchSize = 0;
            return 0;
        }
    }
    lNew = 1 - gs_lStretchLast;
    p_usNew = gs_a_d_usStretch[lNew];
    p_usOld = gs_a_d_usStretch[gs_lStretchLast];
    GLD_fn_vBlitStretched16b(lDW, lDH, p_usNew, lDW, lW, lH, pSrc);

    if ( gs_lStretchWidth == lDW && gs_lStretchHeight == lDH )
    {
        for ( lFirst = 0 ; lFirst < lDH ; lFirst++ )
        {
            if ( memcmp(p_usNew + lFirst * lDW, p_usOld + lFirst * lDW, (size_t)lDW * 2) != 0 )
            {
                break;
            }
        }
        for ( lLast = lDH - 1 ; lLast > lFirst ; lLast-- )
        {
            if ( memcmp(p_usNew + lLast * lDW, p_usOld + lLast * lDW, (size_t)lDW * 2) != 0 )
            {
                break;
            }
        }
        d_ulRGBA = NULL;
        if ( lFirst < lDH )
        {
            d_ulRGBA = (unsigned int *)malloc((size_t)lDW * (size_t)(lLast - lFirst + 1) * 4);
        }
        if ( lFirst == lDH || d_ulRGBA != NULL )
        {
            long lNbRows = (lFirst < lDH) ? lLast - lFirst + 1 : 0;
            long bDrawn;

            if ( lNbRows > 0 )
            {
                fn_vWiden565(p_usNew + lFirst * lDW, d_ulRGBA, lDW * lNbRows);
            }
            bDrawn = GLI_GL3_fn_bDrawBitmapRows(d_ulRGBA, lDW, lDH, lFirst, lNbRows,
                                            lDestLeft, lDestTop, lDestRight, lDestBottom);
            free(d_ulRGBA);
            if ( bDrawn )
            {
                gs_lStretchLast = lNew;
                return 1;
            }
        }
    }

    /* the whole bitmap */
    gs_lStretchWidth = 0;
    d_ulRGBA = (unsigned int *)malloc((size_t)lDW * (size_t)lDH * 4);
    if ( d_ulRGBA == NULL )
    {
        return 1;
    }
    fn_vWiden565(p_usNew, d_ulRGBA, lDW * lDH);
    GLI_GL3_fn_vDrawBitmap(d_ulRGBA, lDW, lDH, lDestLeft, lDestTop, lDestRight, lDestBottom);
    free(d_ulRGBA);
    gs_lStretchLast = lNew;
    gs_lStretchWidth = lDW;
    gs_lStretchHeight = lDH;
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description : a bitmap into the back buffer (loading screens, videos). Direct3D 6: in a
                32-bit mode the source is 24-bit (B, G, R) copied to the top left corner;
                in a 16-bit mode a 565 source stretched over the destination rectangle by
                the engine's BlitStretched16b. Here the same pixels, drawn as a quad.
 ----------------------------------------------------------------------------------------
 */
void __cdecl
GLI_GL3_DRV_vWrite16bBitmapToBackBuffer(void *pSrc, long lW, long lH,
                                    long lDestLeft, long lDestTop,
                                    long lDestRight, long lDestBottom)
{
    unsigned int *d_ulRGBA;
    long lDW, lDH, i;

    if ( GLI_g_SavedBpp == 0x20 )
    {
        const unsigned char *p_ucSrc = (const unsigned char *)pSrc;

        d_ulRGBA = (unsigned int *)malloc((size_t)lW * (size_t)lH * 4);
        if ( d_ulRGBA == NULL )
        {
            return;
        }
        for ( i = 0 ; i < lW * lH ; i++ )
        {
            d_ulRGBA[i] = 0xff000000u | ((unsigned long)p_ucSrc[0] << 16) |
                          ((unsigned long)p_ucSrc[1] << 8) | (unsigned long)p_ucSrc[2];
            p_ucSrc += 3;
        }
        GLI_GL3_fn_vDrawBitmap(d_ulRGBA, lW, lH, 0, 0, lW - 1, lH - 1);
        free(d_ulRGBA);
        gs_lStretchWidth = 0;   /* the bitmap texture holds this bitmap now */
        return;
    }

    lDW = (lDestRight - lDestLeft) + 1;
    lDH = (lDestBottom - lDestTop) + 1;
    if ( lDW <= 0 || lDH <= 0 )
    {
        return;
    }
    if ( fn_bWrite16bChangedRows(pSrc, lW, lH, lDW, lDH, lDestLeft, lDestTop, lDestRight, lDestBottom) )
    {
        return;
    }
    d_ulRGBA = (unsigned int *)malloc((size_t)lDW * (size_t)lDH * 4);
    if ( d_ulRGBA == NULL )
    {
        return;
    }
    /* the engine stretches the 565 source into the 16-bit buffer (first half of the
       32-bit one, as wide as the destination), then each pixel is widened to 8 bits */
    GLD_fn_vBlitStretched16b(lDW, lDH, (unsigned short *)d_ulRGBA, lDW, lW, lH, pSrc);
    for ( i = lDW * lDH - 1 ; i >= 0 ; i-- )
    {
        unsigned long ulP = ((unsigned short *)d_ulRGBA)[i];
        unsigned long ulR = (ulP >> 11) & 0x1f, ulG = (ulP >> 5) & 0x3f, ulB = ulP & 0x1f;

        ulR = (ulR << 3) | (ulR >> 2);
        ulG = (ulG << 2) | (ulG >> 4);
        ulB = (ulB << 3) | (ulB >> 2);
        d_ulRGBA[i] = 0xff000000u | (ulB << 16) | (ulG << 8) | ulR;
    }
    GLI_GL3_fn_vDrawBitmap(d_ulRGBA, lDW, lDH, lDestLeft, lDestTop, lDestRight, lDestBottom);
    free(d_ulRGBA);
}

/* ---- the driver's table (GLI/Specif/GLI_Drivers.h) ----------------------------------- */

/* what the shared files call */
static const GLI_tdstDriverDevice GLI_gs_stDevice =
{
    .ReleaseDeviceObjects = GLI_GL3_ReleaseDeviceObjects,
    .vClearDevice = GLI_GL3_DRV_vClearDevice,
    .vPrepareForGliFullScreen = GLI_GL3_DRV_vPrepareForGliFullScreen,
    .vSetRenderState = GLI_GL3_fn_vSetRenderState,
    .vSetTextureStageState = GLI_GL3_fn_vSetTextureStageState,
    .vSetTexture = GLI_GL3_fn_vSetTexture,
    .vDrawPrimitive = GLI_GL3_fn_vDrawPrimitive
};

const GLI_tdstDriver GLI_g_stDriverGL3 =
{
    .szDllFile = "GliGL3",
    .szName = "OpenGL3",
    .szDevice = "OpenGL 3.3",
    .eWindow = GLI_E_DriverWindow_OpenGL,
    .p_stDevice = &GLI_gs_stDevice,
    .xInitDriver = GLI_GL3_DRV_xInitDriver,
    .fnl_EnumModes = GLI_GL3_DRV_fnl_EnumModes,
    .bLockDevice = GLI_GL3_DRV_bLockDevice,
    .bUnlockDevice = GLI_GL3_DRV_bUnlockDevice,
    .bBeginScene = GLI_GL3_DRV_bBeginScene,
    .bEndScene = GLI_GL3_DRV_bEndScene,
    .vFlipDevice = GLI_GL3_DRV_vFlipDevice,
    .vFlipDeviceWithSyncro = GLI_GL3_DRV_vFlipDeviceWithSyncro,
    .vClearDevice = GLI_GL3_DRV_vClearDevice,
    .vWrite16bBitmapToBackBuffer = GLI_GL3_DRV_vWrite16bBitmapToBackBuffer,
    .vDownLoadTextures = GLI_GL3_DRV_vDownLoadTextures,
    .vUnLoadTextures = GLI_GL3_DRV_vUnLoadTextures,
    GLI_M_SHAREDENTRYPOINTS,
    .xLoadElementIndexedTriangles = GLI_GL3_DRV_xLoadElementIndexedTriangles,
    .vFreeElement = GLI_GL3_DRV_vFreeElement,
    .vSetMaterial = GLI_GL3_DRV_vSetMaterial,
    .vFreeMaterials = GLI_GL3_DRV_vFreeMaterials,
    .vSetCamera = GLI_GL3_DRV_vSetCamera,
    .vSetLights = GLI_GL3_DRV_vSetLights,
    .vSetObjectMatrix = GLI_GL3_DRV_vSetObjectMatrix,
    .vSetObjectLights = GLI_GL3_DRV_vSetObjectLights,
    .xSendElementIndexedTriangles = GLI_GL3_DRV_xSendElementIndexedTriangles,
    .xSendElementMorphTriangles = GLI_GL3_DRV_xSendElementMorphTriangles
};
