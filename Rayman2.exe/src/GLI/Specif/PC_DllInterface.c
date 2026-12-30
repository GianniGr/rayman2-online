#include "GLI/Cache.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/Init_Gli.h"
#include "GLI/Specif/PC_InitGli.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/sprite.h"
#include "GLI/Material.h"
#include "GLI/matstack.h"
#include "GLI/watrplan.h"
#include "GAM.h"
#include "GLD/Specif/DevVpt.h"
#include "GAM/Specif/PC_WinMain.h"
#include "TMP/Tmp_Ext.h"

#include "GLI/Object.h"
#include "GLI/Proj.h"
#include "GLI/Texture.h"
#include "GLI/Specif/PC_Texture.h"
#include "GLI/Specif/PC_TextureFormat.h"
#include "TMR/TimerPrv.h"
#include "ERM/CpaError.h"
#include "GLI/GLD.h"
#include "GLI/Memory.h"
#include "GAM/Specif/PC_ChanList.h"
#include "GLI/Specif/PC_DevInfo.h"

#include <string.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>

#include "SND/SND.h"

#include "GLI/Specif/PC_DllInterface.h"
#include "GLI/Specif/GLI_Drivers.h"
#include "GLI/GLI_hwdrv.h"

const GLI_tdstDriver *GLI_g_p_stDriver = NULL;

tdstGliCaps GLI_g_stCaps;   /* 0x00503680 */

char GLI_PC_g_aszConfiguredDllName[0x40];
char GLI_PC_g_aszDllFileName[0x104];

void (*GLI_DRV_g_vSendSpriteToClipWithUV)(struct GLI_tdstAligned2DVector_ *, MTH_tdxReal *, MTH_tdxReal,
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);           /* 0x00504524 */
void (*GLI_DRV_g_vSendSpriteToClip)(struct GLI_tdstAligned2DVector_ *, MTH_tdxReal,
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);           /* 0x00504530 */
/* 4-byte colours (long has 8 bytes on x86_64 Linux) */
void (*GLI_DRV_g_vSendSpriteToClipWithColors)(struct GLI_tdstAligned2DVector_ *, unsigned int *, MTH_tdxReal,
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);           /* 0x00504838 */
void (*GLI_DRV_g_vFlipDeviceWithSyncro)(void);                    /* 0x00504538 */
void (*GLI_DRV_g_vFlipDevice)(void);                              /* 0x00504818 */
void (*GLI_DRV_g_vSendSingleTrianglesToClip)(struct GLI_tdstAligned2DVector_ *, struct GLI_tdst2DUVValues_ *,
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);           /* 0x00504828 */
void (*GLI_DRV_g_vSendSingleLineToClip)(struct GLD_tdstViewportAttributes_ *,
    struct GLI_tdstAligned3DVector_ *, struct GLI_tdstAligned2DVector_ *,
    struct GLI_tdstAligned3DVector_ *, struct GLI_tdstAligned2DVector_ *,
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *, long, struct GEO_tdstColor *);   /* 0x00504834 */
int  (*GLI_DRV_g_bEndScene)(void);                                /* 0x00504844 */
void (*GLI_DRV_g_xSendListToViewport)(struct GLD_tdstViewportAttributes_ *);   /* 0x00504870 */
void (*GLI_DRV_g_vWrite16bBitmapToBackBuffer)(void *, long, long, long, long, long, long); /* 0x00504540 */
void (*GLI_DRV_g_vAddBlackPolygon)(long, long, long, long);       /* 0x0050483C */
void (*GLI_DRV_g_vNoBlackPolygon)(void);                          /* 0x00504880 */
int  (*GLI_DRV_g_bBeginScene)(void);                              /* 0x0050486C */
void (*GLI_DRV_g_vDownLoadTextures)(long, long, int);             /* 0x0050481C */
void (*GLI_DRV_g_vUnLoadTextures)(void);                          /* 0x0050480C */
long (*GLI_DRV_g_lGetSizeOfTexture)(struct GLI_tdstTexture_ *);   /* 0x00504824 */
void (*GLI_DRV_g_vClearDevice)(int, int, unsigned long);          /* 0x00504520 */
void (*GLI_DRV_g_vCloseDriver)(void);                             /* 0x00504868 */
void (*GLI_DRV_g_vClearZBufferRegion)(long, long, long, long);    /* 0x0050485C */
long (*GLI_DRV_g_fnl_EnumModes)(char *, char *);                  /* 0x00504850 */
int  (*GLI_DRV_g_bLockDevice)(void **, long *);                   /* 0x00504860 */
int  (*GLI_DRV_g_bUnlockDevice)(void);                            /* 0x0050453C */
void (*GLI_DRV_g_vActivateGli)(void *, int);                      /* 0x00504814 */
void (*GLI_DRV_g_xClearViewingList)(void);                        /* 0x00504848 */
void (*GLI_DRV_g_xSendElementTIToClip_TRIANGLES)(void *, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *); /* 0x00504854 */
void (*GLI_DRV_g_vDoOpaqueTextureSelection)(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *); /* 0x00504528 */
void (*GLI_DRV_g_vSetZClip)(MTH_tdxReal, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);    /* 0x0050482C */
void (*GLI_DRV_g_vSetClipWindow)(MTH_tdxReal, MTH_tdxReal, MTH_tdxReal, MTH_tdxReal,
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);           /* 0x00504534 */
void (*GLI_DRV_g_vComputeFogEffect)(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);         /* 0x00504830 */


#include "GLI/PixFmt.h"


#define GLI_K_xRefreshRateMin  (40.0f)
#define GLI_K_xRefreshRateMax  (210.0f)

#include "GLI/GLI_BigGlobals.h"

#define GLI_K_xOneOver100  (*(const float *)&GLI_K_xOneOver100_bits)
#define GLI_K_x100         (100.0f)

#include "GAM/Basic.h"
#include "GLD/GLD_Pub.h"
#include "GLI/Camera.h"

#include <ctype.h>
#include <stdio.h>
#include "FIL/Specif/PC_Ini.h"
#include "GAM/GAM_userdir.h"

#include "acp_base.h"
#include "HDL/HDL.h"
#include "GLI/VisuS_st.h"

#  define GLI_PC_UBIINI_NAME  "\\Ubi.ini"

#include "TEX.H"
#include "MMG/Specif/PC_SNAReloc.h"
#include "GLI.h"
#include "GLI/GLI_ratio.h"

extern void GAM_fn_vWriteStringInUbiIniFile( char *_szKey, char *_szID, char *_szBuffer );

/* 0x004013e0 */
void *fn_hGetDrawSemaphore(void);

long __cdecl GLI_fnl_InitDll(void)
{
    GLI_fn_vBindDriver(GLI_fn_p_stFindDriver((char *)GLI_PC_g_szDllFileName, (char *)GLI_PC_g_szConfiguredDllName));
    return 1;
}

void GLI_fn_vBindDriver(const GLI_tdstDriver *p_stDriver)
{
    GLI_g_p_stDriver = p_stDriver;
    /* the limits of the driver before: the new one gives its own as it starts */
    GLD_PC_vResetQualityLimits();
    GLI_DRV_vSetDevice(p_stDriver->p_stDevice);
    SDL_Log("GLI: renderer driver %s", p_stDriver->szName);

    GLI_DRV_g_xInitDriver = p_stDriver->xInitDriver;
    GLI_DRV_g_vCloseDriver = p_stDriver->vCloseDriver;
    GLI_DRV_g_fnl_EnumModes = p_stDriver->fnl_EnumModes;
    GLI_DRV_g_bLockDevice = p_stDriver->bLockDevice;
    GLI_DRV_g_bUnlockDevice = p_stDriver->bUnlockDevice;
    GLI_DRV_g_vActivateGli = p_stDriver->vActivateGli;
    GLI_DRV_g_bBeginScene = p_stDriver->bBeginScene;
    GLI_DRV_g_bEndScene = p_stDriver->bEndScene;
    GLI_DRV_g_vFlipDevice = p_stDriver->vFlipDevice;
    GLI_DRV_g_vFlipDeviceWithSyncro = p_stDriver->vFlipDeviceWithSyncro;
    GLI_DRV_g_vClearDevice = p_stDriver->vClearDevice;
    GLI_DRV_g_vClearZBufferRegion = p_stDriver->vClearZBufferRegion;
    GLI_DRV_g_vWrite16bBitmapToBackBuffer = p_stDriver->vWrite16bBitmapToBackBuffer;
    GLI_DRV_g_vAddBlackPolygon = p_stDriver->vAddBlackPolygon;
    GLI_DRV_g_vNoBlackPolygon = p_stDriver->vNoBlackPolygon;
    GLI_DRV_g_vDownLoadTextures = p_stDriver->vDownLoadTextures;
    GLI_DRV_g_vUnLoadTextures = p_stDriver->vUnLoadTextures;
    GLI_DRV_g_lGetSizeOfTexture = p_stDriver->lGetSizeOfTexture;
    GLI_DRV_g_vDoOpaqueTextureSelection = p_stDriver->vDoOpaqueTextureSelection;
    GLI_DRV_g_vComputeFogEffect = p_stDriver->vComputeFogEffect;
    GLI_DRV_g_vSetZClip = p_stDriver->vSetZClip;
    GLI_DRV_g_vSetClipWindow = p_stDriver->vSetClipWindow;
    GLI_DRV_g_xClearViewingList = p_stDriver->xClearViewingList;
    GLI_DRV_g_xSendListToViewport = p_stDriver->xSendListToViewport;
    GLI_DRV_g_xSendElementTIToClip_TRIANGLES = p_stDriver->xSendElementTIToClip_TRIANGLES;
    GLI_DRV_g_vSendSpriteToClip = p_stDriver->vSendSpriteToClip;
    GLI_DRV_g_vSendSpriteToClipWithUV = p_stDriver->vSendSpriteToClipWithUV;
    GLI_DRV_g_vSendSpriteToClipWithColors = p_stDriver->vSendSpriteToClipWithColors;
    GLI_DRV_g_vSendSingleTrianglesToClip = p_stDriver->xSendSingleTriangleToClip_TRIANGLES;
    GLI_DRV_g_vSendSingleLineToClip = p_stDriver->vSendSingleLineToClip;

    /* the hardware transform-and-lighting branch, when the driver offers it (GLI/GLI_hwdrv.c) */
    GLI_fn_vBindHardwareDriver(p_stDriver);
}

void __cdecl GLI_fnv_SetDllFileName(const char *szBaseName)
{
    SDL_strlcpy((char *)GLI_PC_g_szDllFileName, szBaseName, sizeof(GLI_PC_g_aszDllFileName));
}

/* 0x00421e80 */
void __cdecl GLI_fnv_SetDllName(const char *name)
{
    strcpy((char *)GLI_PC_g_szConfiguredDllName, name);
}

/* 0x00421eb0 */
void GLI_fnv_SetDriverName(char *name)
{
    strcpy((char *)GLI_PC_g_szEnumModesDriver, name);
}

/* 0x00421ee0 */
void GLI_fnv_SetDeviceName(char *name)
{
    strcpy((char *)GLI_PC_g_szEnumModesDevice, name);
}

unsigned long GLI_PC_g_ulModeRequestedFlag;   /* 0x00504804 */

void GLI_fnv_SetModeByString(char *szMode)
{
    char *p;

    *szMode = '1';
    GLI_PC_g_ulModeRequestedFlag = 1;
    p = strchr(szMode, '-');
    if (p != (char *)0)
    {
        GLI_PC_g_ulRequestedWidth = (unsigned long)atoi(p + 1);
        p = strchr(p + 1, 'x');
        if (p != (char *)0)
        {
            GLI_PC_g_ulRequestedHeight = (unsigned long)atoi(p + 1);
            p = strchr(p + 1, 'x');
            if (p != (char *)0)
                GLI_PC_g_ulRequestedBpp = (unsigned long)atoi(p + 1);
        }
    }
}

/* 0x00421f90 */
void __cdecl GLI_xClearViewingList(void)
{
    GLI_DRV_g_xClearViewingList();
}

/* 0x00421fa0 */
void __cdecl GLI_xSendListToViewport(GLD_tdstViewportAttributes *p_stVpt)
{
    GLI_DRV_g_xSendListToViewport(p_stVpt);
}

/* 0x00421fb0 */
void __cdecl GLI_ClearZBufferRegion(long lXStart,long lXEnd,long lYStart,long lYEnd)
{
    GLI_DRV_g_vClearZBufferRegion(lXStart, lXEnd, lYStart, lYEnd);
}

/* 0x00421fd0 */
void __cdecl GLI_vWrite16bBitmapToBackBuffer(void *p_vBuffer, long lPitch, long lHeight,
                                                   long lArg4, long lArg5, long lArg6, long lArg7)
{
    /* the bitmap (vignette, 4:3) is squeezed into its 4:3 band; size and rect unchanged */
    if ( GLI_g_xSafeAreaRatio < MTH_C_ONE )
        p_vBuffer = GLI_fn_p_vSqueezeBitmapToSafeArea(p_vBuffer, lPitch, lHeight);
    GLI_DRV_g_vWrite16bBitmapToBackBuffer(p_vBuffer, lPitch, lHeight, lArg4, lArg5, lArg6, lArg7);
}

/* 0x00422000 */
void __cdecl GLI_fn_vDrawMirror(int bDetected)
{
    GLI_BIG_GLOBALS->lAMirrorIsDetected = (bDetected != 0) ? 3 : 0;
}

#define GLI_PC_M_ulPack4444Texel(x) \
    ((((x) & 0xf000ul) + ((x) & 0xf0ul) * 0x1000ul) * 0x100ul + ((x) & 0xf0000000ul) + (((x) >> 4) & 0xf0000ul))

#define GLI_PC_M_ulPack1555Texel(x) \
    ((((x) & 0xf800ul) + ((x) & 0xf8ul) * 0x2000ul) * 0x400ul + ((x) & 0x80000000ul) + (((x) >> 3) & 0x1f0000ul))
