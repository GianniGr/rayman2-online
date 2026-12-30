#include "GLI/Cache.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/Init_Gli.h"
#include "GLI/Specif/InitRast.h"
#include "GLI/sprite.h"
#include "GLI/Material.h"
#include "GLI/matstack.h"
#include "GLI/watrplan.h"
#include "GAM.h"
#include "GLI/Specif/PC_DevVpt.h"
#include "GAM/Specif/PC_WinMain.h"
#include "TMP/Tmp_Ext.h"

#include "GLI/Object.h"
#include "GLI/Proj.h"
#include "GLI/Texture.h"
#include "GLI/PixFmt.h"
#include "TMR/TimerPrv.h"
#include "ERM/CpaError.h"
#include "GLI/GLD.h"
#include "GLI/Memory.h"

#include <string.h>
#include <SDL3/SDL.h>

#include "SND/SND.h"

#define GLI_K_xRefreshRateMin  (40.0f)
#define GLI_K_xRefreshRateMax  (210.0f)

#include "GLI/GLI_BigGlobals.h"
#include "GLI/GLI_hwdrv.h"
#include "GLI/Specif/GLI_Drivers.h"
#include "GAM/Specif/PC_GameITF.h"

/* 0x004A0484 */
static long GLI_gs_lRequestedDisplayMode = -1;
static const GLI_tdstDriver *GLI_gs_p_stRequestedDriver = NULL;  /* GLI_fn_lRequestNewDriver */

MTH_tdxReal GLI_g_xBrightness = 0.5f;            /* 0x4A0488 */
static const unsigned long GLI_K_xOneOver100_bits = 0x3C23D70Au;
#define GLI_K_xOneOver100  (*(const float *)&GLI_K_xOneOver100_bits)
#define GLI_K_x100         (100.0f)

#include "GAM/Basic.h"
#include "GLD/GLD_Pub.h"
#include "GLI/Camera.h"

#include <ctype.h>
#include <stdio.h>
#include "FIL/Specif/PC_Ini.h"
#include "GAM/GAM_userdir.h"

/* 0x00428f00 */
typedef struct GLI_PC_tdstStandardDisplayMode_
{
    unsigned char ucEnabled;
    unsigned char aucPad1[3];
    long          lModeIndex;
} GLI_PC_tdstStandardDisplayMode;

typedef struct GLI_PC_tdstDisplayMode_
{
    unsigned long ulFullScreen;
    unsigned long ulWidth;
    unsigned long ulHeight;
    unsigned long ulBpp;
} GLI_PC_tdstDisplayMode;

unsigned long GLI_gs_lNumberOfDisplayModes = 0;   /* 0x004A7238 */
long          GLI_gs_lCurrentDisplayMode;         /* 0x00504318 */

char          GLI_PC_g_aszEnumModesDriver[0x20];
char          GLI_PC_g_aszEnumModesDevice[0x20];

unsigned long GLI_PC_g_ulRequestedWidth;          /* 0x005047FC */
unsigned long GLI_PC_g_ulRequestedHeight;         /* 0x00504800 */
unsigned long GLI_PC_g_ulRequestedBpp;            /* 0x00504808 */
GLI_PC_tdstStandardDisplayMode a3_xThreeModesArray[3];   /* 0x00504300 */

/* FIX(BUGS.md#10) */
#define GLI_C_lMaxDisplayModes      128
GLI_PC_tdstDisplayMode GLI_gs_a_stDisplayMode[GLI_C_lMaxDisplayModes];   /* 0x00504320 */

#include "acp_base.h"
#include "HDL/HDL.h"
#include "GLI/VisuS_st.h"

#  define GLI_PC_UBIINI_NAME  "\\Ubi.ini"

#include "TEX.H"
#include "MMG/Specif/PC_SNAReloc.h"
#include "GLI.h"

/* 0x00422060 */
unsigned long __cdecl GLI_fn_lIsFullScreenMode(void)
{
    return GLI_gs_a_stDisplayMode[GLI_gs_lCurrentDisplayMode].ulFullScreen;
}

unsigned long __cdecl GLI_fn_lDisplayModeWidth(void)
{
    return GLI_gs_a_stDisplayMode[GLI_gs_lCurrentDisplayMode].ulWidth;
}

unsigned long __cdecl GLI_fn_lDisplayModeHeight(void)
{
    return GLI_gs_a_stDisplayMode[GLI_gs_lCurrentDisplayMode].ulHeight;
}

unsigned long __cdecl GLI_fn_lDisplayModeBPP(void)
{
    return GLI_gs_a_stDisplayMode[GLI_gs_lCurrentDisplayMode].ulBpp;
}

long __cdecl GLI_fn_lAddDisplayMode(long lModeId, long lWidth, long lHeight, long lBpp)
{
    long lIndex;

    /* FIX(BUGS.md#10) */
    if ((long)GLI_gs_lNumberOfDisplayModes >= GLI_C_lMaxDisplayModes)
        return 0;
    for (lIndex = 0;
         lIndex < (long)GLI_gs_lNumberOfDisplayModes
         && (lWidth > (long)GLI_gs_a_stDisplayMode[lIndex].ulWidth
             || (lWidth == (long)GLI_gs_a_stDisplayMode[lIndex].ulWidth
                 && lHeight > (long)GLI_gs_a_stDisplayMode[lIndex].ulHeight));
         lIndex++)
    {
    }

    if (lIndex != (long)GLI_gs_lNumberOfDisplayModes)
        memmove(&GLI_gs_a_stDisplayMode[lIndex + 1], &GLI_gs_a_stDisplayMode[lIndex],
                (GLI_gs_lNumberOfDisplayModes - lIndex) * sizeof(GLI_PC_tdstDisplayMode));

    if (lWidth == 640 && lHeight == 480 && lBpp == 16)
    {
        a3_xThreeModesArray[0].ucEnabled = 1;
        a3_xThreeModesArray[0].lModeIndex = lIndex;
        /* 0x42213C */
        if (a3_xThreeModesArray[1].ucEnabled && a3_xThreeModesArray[1].lModeIndex >= lIndex)
            a3_xThreeModesArray[1].lModeIndex++;
        if (a3_xThreeModesArray[2].ucEnabled && a3_xThreeModesArray[2].lModeIndex >= lIndex)
            a3_xThreeModesArray[2].lModeIndex++;
    }
    else if (lWidth == 800 && lHeight == 600 && lBpp == 16)
    {
        a3_xThreeModesArray[1].ucEnabled = 1;
        a3_xThreeModesArray[1].lModeIndex = lIndex;
        if (a3_xThreeModesArray[2].ucEnabled && a3_xThreeModesArray[2].lModeIndex >= lIndex)
            a3_xThreeModesArray[2].lModeIndex++;
    }
    else if (lWidth == 1024 && lHeight == 768 && lBpp == 16)
    {
        a3_xThreeModesArray[2].ucEnabled = 1;
        a3_xThreeModesArray[2].lModeIndex = lIndex;
    }

    GLI_gs_a_stDisplayMode[lIndex].ulFullScreen = (unsigned long)lModeId;
    GLI_gs_a_stDisplayMode[lIndex].ulWidth      = (unsigned long)lWidth;
    GLI_gs_a_stDisplayMode[lIndex].ulHeight     = (unsigned long)lHeight;
    GLI_gs_a_stDisplayMode[lIndex].ulBpp        = (unsigned long)lBpp;
    GLI_gs_lNumberOfDisplayModes++;
    return 1;
}

/* 0x004221D0 */
long __cdecl GLI_lIsDisplayModeAvailable(long lSlot)
{
    if (lSlot < 0 || lSlot > 2)
        return 0;
    return (char)a3_xThreeModesArray[lSlot].ucEnabled;
}

/* 0x004221F0 */
long __cdecl GLI_fn_lGetNumberOfDisplayModes(void)
{
    return (long)GLI_gs_lNumberOfDisplayModes;
}

/* 0x00422200 */
long __cdecl GLI_fn_lGetCurrentDisplayMode(void)
{
    long lSlot;

    for (lSlot = 0; lSlot < 3; lSlot++)
    {
        if (a3_xThreeModesArray[lSlot].ucEnabled != 0
            && a3_xThreeModesArray[lSlot].lModeIndex == GLI_gs_lCurrentDisplayMode)
            return lSlot;
    }
    return 3;
}

/* 0x00422230 */
long __cdecl GLI_fn_lGetDisplayModeParameters(long lMode, long *p_lWidth, long *p_lHeight)
{
    if (lMode < 0 || lMode >= (long)GLI_gs_lNumberOfDisplayModes)
        return 0;
    *p_lWidth  = GLI_gs_a_stDisplayMode[lMode].ulWidth;
    *p_lHeight = GLI_gs_a_stDisplayMode[lMode].ulHeight;
    return 1;
}

/* 0x00422270 */
long __cdecl GLI_fn_lGetDisplayModeDescription(long lMode, char *szName)
{
    long lWidth, lHeight;

    if (!GLI_fn_lGetDisplayModeParameters(lMode, &lWidth, &lHeight))
        return 0;
    sprintf(szName, "%dx%d", (int)lWidth, (int)lHeight);
    return 1;
}

long __cdecl GLI_fn_lRequestNewDisplayMode(long lSlot)
{
    if (GLI_gs_lRequestedDisplayMode != -1) {
        return 0;
    }
    if (a3_xThreeModesArray[lSlot].ucEnabled != 0 &&
        a3_xThreeModesArray[lSlot].lModeIndex == GLI_gs_lCurrentDisplayMode) {
        return 1;
    }
    GLI_gs_lRequestedDisplayMode = lSlot;

    GAM_PC_fn_vPostResumeAfterFocus();
    return 1;
}

long GLI_fn_lRequestNewDriver(const GLI_tdstDriver *p_stDriver)
{
    if (GLI_gs_p_stRequestedDriver != NULL)
        return 0;
    if (p_stDriver == GLI_g_p_stDriver)
        return 1;
    GLI_gs_p_stRequestedDriver = p_stDriver;
    GAM_PC_fn_vPostResumeAfterFocus();
    return 1;
}

long GLI_fn_lIsNewDriverRequested(void)
{
    return GLI_gs_p_stRequestedDriver != NULL;
}

long __cdecl GLI_PC_fn_bApplyDeferredMode(void)
{
    int idx = GLI_gs_lRequestedDisplayMode;            /* 0x004a0484 */
    const GLI_tdstDriver *p_stDriver = GLI_gs_p_stRequestedDriver;

    GLI_gs_p_stRequestedDriver = NULL;
    if (idx == -1 || idx > 2 || a3_xThreeModesArray[idx].ucEnabled == 0) {
        if (p_stDriver == NULL)
            return 0;
    }
    else
        GLI_gs_lCurrentDisplayMode = a3_xThreeModesArray[idx].lModeIndex;
#ifdef RAYMAN2_WIDE_LEVELS
    GLI_fn_vHwReleaseTwins();
#endif /* RAYMAN2_WIDE_LEVELS */
    GLI_vCloseGli();
    if (p_stDriver != NULL) {
        const GLI_tdstDriver *p_stPrevious = GLI_g_p_stDriver;

        GLI_fn_vBindDriver(p_stDriver);
        /* a window is made for one renderer interface; without one of the new kind the old driver goes on */
        if (p_stDriver->eWindow != p_stPrevious->eWindow && !GAM_PC_fn_bReplaceMainWindow())
            GLI_fn_vBindDriver(p_stPrevious);
    }
    GLI_xInitGli();
    GLI_vComputeTextures();
#ifdef RAYMAN2_WIDE_LEVELS
    GLI_fn_vHwReloadTwins();
#endif /* RAYMAN2_WIDE_LEVELS */
    GLD_fn_bChangeDeviceDisplayMode(0);
    GAM_fn_vActualizeAllGameViewportSize();
    GLI_gs_lRequestedDisplayMode = -1;                 /* 0x004a0484 */
    return 1;
}

extern void GAM_fn_vWriteStringInUbiIniFile( char *_szKey, char *_szID, char *_szBuffer );

/* 0x00422360 */
long __cdecl GLI_fn_iSaveCurrentDisplayMode(void)
{
    char szMode[32];

    sprintf(szMode, "%d - %d x %d x %d", (int)GLI_fn_lIsFullScreenMode(), (int)GLI_fn_lDisplayModeWidth(), (int)GLI_fn_lDisplayModeHeight(), (int)GLI_fn_lDisplayModeBPP());
    GAM_fn_vWriteStringInUbiIniFile("Rayman2", "GLI_Mode", szMode);
    return 1;
}

long __cdecl GLI_PC_lFindDisplayMode(unsigned long ulWidth, unsigned long ulHeight, unsigned long ulBpp)
{
    GLI_PC_tdstDisplayMode *p_stTable = GLI_gs_a_stDisplayMode;
    long           lCount   = (long)GLI_gs_lNumberOfDisplayModes;
    long           lIndex;

    for (lIndex = 0; lIndex < lCount; lIndex++) {
        if (ulWidth  == p_stTable[lIndex].ulWidth &&
            ulHeight == p_stTable[lIndex].ulHeight &&
            ulBpp    == p_stTable[lIndex].ulBpp) {
            GLI_gs_lCurrentDisplayMode = lIndex;
            return lIndex;
        }
    }
    return -1;
}

long __cdecl GLI_fn_lChooseDisplayMode(void)
{
    long (__cdecl *pfnFindMode)(unsigned long, unsigned long, unsigned long) =
        GLI_PC_lFindDisplayMode;
    GLI_gs_lCurrentDisplayMode = -1;
    GLI_gs_lCurrentDisplayMode = pfnFindMode(GLI_PC_g_ulRequestedWidth,
                                       GLI_PC_g_ulRequestedHeight,
                                       GLI_PC_g_ulRequestedBpp);
    /* The renderers list 16-bit modes only: a request at another depth (ubi.ini "x 32") takes
       its size at 16 bits. A size the display does not have gives the desktop's own, without
       that the largest one (docs/DEVIATIONS.md). */
    if (GLI_gs_lCurrentDisplayMode == -1) {
        GLI_gs_lCurrentDisplayMode = pfnFindMode(GLI_PC_g_ulRequestedWidth,
                                           GLI_PC_g_ulRequestedHeight, 0x10);
    }
    if (GLI_gs_lCurrentDisplayMode == -1) {
        const SDL_DisplayMode *p_stDesktop = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());

        if (p_stDesktop != NULL) {
            GLI_gs_lCurrentDisplayMode = pfnFindMode((unsigned long)p_stDesktop->w,
                                               (unsigned long)p_stDesktop->h, 0x10);
        }
        if (GLI_gs_lCurrentDisplayMode == -1) {
            GLI_gs_lCurrentDisplayMode = (long)GLI_gs_lNumberOfDisplayModes - 1;
        }
    }
    return 1;
}
long __cdecl GLI_PC_bInitDisplayModes(void)
{
    char acTitle[256];
    char acBody[1024];

    GLI_gs_lNumberOfDisplayModes = 0;        /* 0x004A7238 */
    a3_xThreeModesArray[0].ucEnabled = 0;   /* 0x504300 */
    a3_xThreeModesArray[1].ucEnabled = 0;   /* 0x504308 */
    a3_xThreeModesArray[2].ucEnabled = 0;   /* 0x504310 */

    /* 0x00504850 */
    if (!GLI_DRV_g_fnl_EnumModes(
            (char *)GLI_PC_g_szEnumModesDriver, (char *)GLI_PC_g_szEnumModesDevice)) {

        sprintf(acTitle, "%s setup error",
                (const char *)GLI_PC_g_szConfiguredDllName);
        sprintf(acBody, "Display initialisation error : problem during resolutions enumeration."
                        "\n\nDriver : %s\nDevice : %s\n\nPlease run install.",
                (const char *)GLI_PC_g_szEnumModesDriver, (const char *)GLI_PC_g_szEnumModesDevice);
        Erm_fn_iMessageBox(acBody, acTitle, MB_TOPMOST | MB_ICONSTOP | MB_OK);
        return 0;
    }

    if (GLI_gs_lNumberOfDisplayModes == 0) {   /* 0x004A7238 */

        sprintf(acTitle, "%s setup error",
                (const char *)GLI_PC_g_szConfiguredDllName);
        sprintf(acBody, "Display initialisation error : could not find any resolution."
                        "\n\nDriver : %s\nDevice : %s\n\nPlease run install.",
                (const char *)GLI_PC_g_szEnumModesDriver, (const char *)GLI_PC_g_szEnumModesDevice);
        Erm_fn_iMessageBox(acBody, acTitle, MB_TOPMOST | MB_ICONSTOP | MB_OK);
        return 0;
    }

    return 1;
}

void __cdecl GLI_fn_vSetBrightness(long lValue)
{
    if (lValue < 0) {
        lValue = 0;
    } else if (lValue >= 100) {
        lValue = 100;
    }
    GLI_g_xBrightness = (float)lValue * GLI_K_xOneOver100;
}

long __cdecl GLI_fn_lGetBrightness(void)
{
    return (long)(GLI_g_xBrightness * GLI_K_x100);
}

#define GLI_PC_M_ulPack4444Texel(x) \
    ((((x) & 0xf000ul) + ((x) & 0xf0ul) * 0x1000ul) * 0x100ul + ((x) & 0xf0000000ul) + (((x) >> 4) & 0xf0000ul))

#define GLI_PC_M_ulPack1555Texel(x) \
    ((((x) & 0xf800ul) + ((x) & 0xf8ul) * 0x2000ul) * 0x400ul + ((x) & 0x80000000ul) + (((x) >> 3) & 0x1f0000ul))
