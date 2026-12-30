#include "GLI/Cache.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/Specif/PC_TexSna.h"
#include "GLI/Specif/PC_DevVpt.h"
#include "GLI/Init_Gli.h"
#include "GLI/Specif/PC_InitGli.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/sprite.h"
#include "GLI/light.h"
#include "GLI/Object.h"
#include "GLI/Material.h"
#include "GLI/matstack.h"
#include "GLI/watrplan.h"
#include "GAM.h"
#include "GAM/Specif/PC_GameITF.h"
#include "GAM/Specif/PC_WinMain.h"
#include "TMP/Tmp_Ext.h"

#include "GLI/Proj.h"
#include "GLI/Texture.h"
#include "GLI/PixFmt.h"
#include "TMR/TimerPrv.h"
#include "ERM/CpaError.h"
#include "GLI/GLD.h"
#include "GLI/Memory.h"
#include "GLI/Specif/PC_DevInfo.h"

#include <string.h>

#include "GLI/Specif/PC_DllInterface.h"
#include "GLI/Specif/GLI_Drivers.h"
/* 0x00504840 */
void (*GLI_DRV_g_xInitDriver)(void *hWnd, unsigned long ulWidth,
    unsigned long ulHeight, unsigned long ulBpp);   /* 0x00504840 */

struct GLI_tdstInternalGlobalValuesFor3dEngine_ *GLI_BIG_GLOBALS;   /* 0x005036AC */

long g_lGliInit = 0;

static long GLI_PC_s_bFirstInitPending = 1;   /* 0x0049FD0C */

#define GLI_K_xRefreshRateMin  (40.0f)
#define GLI_K_xRefreshRateMax  (210.0f)
#define GLI_K_xFixedRefreshRate  (60.0f)
static long  GLI_PC_s_lHighFrameRate = 1;         /* GLI_PC_fn_vSetHighFrameRate */
static float GLI_PC_s_xDisplayRefreshRate = 60.0f; /* the display's rate, as the original takes it */
static void  GLI_PC_fn_vComputeFrameLength(void);

#include "GLI/GLI_BigGlobals.h"

#define GLI_K_xOneOver100  (*(const float *)&GLI_K_xOneOver100_bits)
#define GLI_K_x100         (100.0f)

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

/* 0x005036B0 */
extern struct GLI_tdstMaterial_ *gs_hDefaultMaterial;

unsigned long __cdecl GLI_fn_lIsFullScreenMode(void);

unsigned long __cdecl GLI_fn_lDisplayModeWidth(void);

unsigned long __cdecl GLI_fn_lDisplayModeHeight(void);

void __cdecl GLI_xInitGli(void)
{

    g_lGliInit = 0;

    if (GLI_PC_s_bFirstInitPending != 0) {
        GLI_PC_s_bFirstInitPending = 0;

        GLI_BIG_GLOBALS = (struct GLI_tdstInternalGlobalValuesFor3dEngine_ *)TMP_fnp_vMalloc(sizeof(struct GLI_tdstInternalGlobalValuesFor3dEngine_));   /* 0x0045dc60 */

        GLI_BIG_GLOBALS->GLD_RenderingCounter   = -1;
        GLI_BIG_GLOBALS->p_stActiveFog          = 0;
        GLI_BIG_GLOBALS->p_stLastComputedFog    = 0;
        GLI_BIG_GLOBALS->xFogIsOn               = 0;
        GLI_BIG_GLOBALS->lAMirrorIsDetected     = 0;
        GLI_BIG_GLOBALS->bDrawMirrorSymetric    = 0;
        GLI_BIG_GLOBALS->lDisplayMenuIsDetected = 0;
        GLI_BIG_GLOBALS->xGlobalAlpha           = 0.0f;

        GLI_xCreateMaterial( &gs_hDefaultMaterial );
        GLI_vIniTextRead();
        GLI_vCreateObjectsReference();                             /* 0x403290 */
        GLI_vInitWaterplaneModule();
        GLI_vSpecularOff();                                        /* 0x403290 */
        GLI_vInitLensFlare();
        GLI_xInitMatrixStack();
        GLI_fn_vInitMenuBackground();                              /* 0x403290 */
    }

    GLI_BIG_GLOBALS->p_TheZListe = 0;
    GLI_g_stCaps.xRefreshRate = 0.0f;

    GLI_DRV_g_xInitDriver((HWND)GAM_fn_hGetWindowHandle(),
                          GLI_fn_lDisplayModeWidth(), GLI_fn_lDisplayModeHeight(), GLI_fn_lDisplayModeBPP());

    if ((GLI_g_stCaps.xRefreshRate < GLI_K_xRefreshRateMin) ||
        !(GLI_g_stCaps.xRefreshRate < GLI_K_xRefreshRateMax)) {
        long lCapsFlags;
        lCapsFlags = GLI_g_stCaps.ulDriverCaps;
        lCapsFlags |= GLI_PC_C_ulDrvCapsRefreshRateDefaulted;
        GLI_g_stCaps.xRefreshRate = 60.0f;
        GLI_g_stCaps.ulDriverCaps = (tdeDriverCaps)lCapsFlags;
    }

    GLI_PC_s_xDisplayRefreshRate = GLI_g_stCaps.xRefreshRate;
    GLI_PC_fn_vComputeFrameLength();

    g_lGliInit = 1;
}

/* The rate the game is timed by, the tick budget and the frame length made from it */
static void GLI_PC_fn_vComputeFrameLength(void)
{
    GLI_g_stCaps.xRefreshRate = GLI_PC_s_xDisplayRefreshRate;
    /* The game logic steps at a fixed 60 Hz whatever the display (the console branches of
     * fn_vInitFrameLenght in the original engine structure fix the frame length too, there as the
     * float 1/60). Every reader of the rate takes the 60 Hz display's value: the tick budget below
     * and the frame length made from it (fn_vInitFrameLenght, bit for bit the retail game's on a 60 Hz
     * display), the flip pacing (DevVpt.c) and the cycling textures (Material.c, in frames). The
     * logic steps by the engine timer, not by the flip (fn_vOneTrame, GAM_fn_ulComputeStepsToDo),
     * so the flip keeps waiting for the display's own vertical blank and the game draws at the
     * display's rate. A rate out of range stays marked defaulted, as above: those frames are
     * timed in software at 60 Hz (GLD_vSimulateFlipSynchroWithoutVSync). */
    if (GLI_PC_s_lHighFrameRate && GLI_g_stCaps.xRefreshRate != GLI_K_xFixedRefreshRate) {
        GLI_g_stCaps.xRefreshRate = GLI_K_xFixedRefreshRate;
    }

    {
        __int64 i64Ticks = (__int64)(unsigned __int64)fn_ulTimerTickPerSecond(1);
        double  dBudget  = (double)i64Ticks / (double)GLI_g_stCaps.xRefreshRate;
        GLI_g_ulFrameLength = (long)dBudget;   /* 0x004a7218 */
    }

    fn_vInitFrameLenght();
}

void __cdecl GLI_PC_fn_vSetHighFrameRate(long lHighFrameRate)
{
    lHighFrameRate = lHighFrameRate ? 1 : 0;
    if (lHighFrameRate == GLI_PC_s_lHighFrameRate)
        return;
    GLI_PC_s_lHighFrameRate = lHighFrameRate;
    if (g_lGliInit)
        GLI_PC_fn_vComputeFrameLength();
}

long __cdecl GLI_PC_fn_lGetHighFrameRate(void)
{
    return GLI_PC_s_lHighFrameRate;
}

void __cdecl GLI_vCloseGli(void)
{
    g_lGliInit = 0;
    GLI_DRV_g_vCloseDriver();
}

long __cdecl GLI_xIsGliInit(void)
{
    return g_lGliInit;
}

/* 0x00421820 */
void __cdecl GLI_vEndofGeometricLoad(void)
{
    if (g_bSaveLoadFix == 0) {
        TEX_vLoadGlobales();
        GLI_vComputeTextures();
    } else {
        TEX_vLoadGlobalesFix();
    }
    if (SNA_g_PTCRelocationTable != NULL) {
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    }
    SNA_g_PTCRelocationTable = NULL;
}

/* 0x00421860 */
void __cdecl GLI_vSignalCurrentMemoryChannel(unsigned char CurrentChannel)
{
    GLI_TEX_vSignalCurrentMemoryChannel(CurrentChannel);
}

void __cdecl GLI_vKillMemoryChannel(unsigned char CurrentChannel)
{
    GLI_TEX_vKillMemoryChannel(CurrentChannel);
}

#define GLI_PC_M_ulPack4444Texel(x) \
    ((((x) & 0xf000ul) + ((x) & 0xf0ul) * 0x1000ul) * 0x100ul + ((x) & 0xf0000000ul) + (((x) >> 4) & 0xf0000ul))

#define GLI_PC_M_ulPack1555Texel(x) \
    ((((x) & 0xf800ul) + ((x) & 0xf8ul) * 0x2000ul) * 0x400ul + ((x) & 0x80000000ul) + (((x) >> 3) & 0x1f0000ul))

#ifdef ACP_PC_RETAIL_LAYOUT
#include <stddef.h>
#define GLI_M_BigGlobalsAt(f, o) \
    typedef char GLI_a_cBigGlobalsCheck_##f[(offsetof(GLI_tdstInternalGlobalValuesFor3dEngine, f) == (o)) ? 1 : -1];
GLI_M_BigGlobalsAt(GLI_TurnedScaledDisplecedPoint, 0x2C)
GLI_M_BigGlobalsAt(GLI_aDEF_xWaterPlaneDepth, 0x138AC)
GLI_M_BigGlobalsAt(GLI_aDEF_stColorsRLID, 0x14C14)
GLI_M_BigGlobalsAt(GLI_aDEF_stColorsRLIA, 0x28494)
GLI_M_BigGlobalsAt(GLI_stColorsAdd, 0x2D2C4)
GLI_M_BigGlobalsAt(GLI_stColorsMul, 0x2D2D4)
GLI_M_BigGlobalsAt(gs_st_CameraMatrix, 0x2D2E4)
GLI_M_BigGlobalsAt(gs_st_CurrentMatrixMultiplyedWithCameraMatrix, 0x2D344)
GLI_M_BigGlobalsAt(p_stCurrentTexture, 0x2D3B4)
GLI_M_BigGlobalsAt(hCurrentMaterial, 0x2D3B8)
GLI_M_BigGlobalsAt(p_stCurrentCamera, 0x2D3BC)
GLI_M_BigGlobalsAt(xWaterPlaneDistance, 0x2D3C0)
GLI_M_BigGlobalsAt(ulColorInitForSprite, 0x2D3D4)
GLI_M_BigGlobalsAt(p_TheZListe, 0x2D3E4)
GLI_M_BigGlobalsAt(p_stActiveFog, 0x2D3EC)
GLI_M_BigGlobalsAt(xFogIsOn, 0x2D3F4)
GLI_M_BigGlobalsAt(xTextureDontAcceptFog, 0x2D3F8)
GLI_M_BigGlobalsAt(lAMirrorIsDetected, 0x2D3FC)
GLI_M_BigGlobalsAt(lDisplayMenuIsDetected, 0x2D404)
GLI_M_BigGlobalsAt(xGlobalAlpha, 0x2D408)
typedef char GLI_a_cBigGlobalsCheck_size[(sizeof(GLI_tdstInternalGlobalValuesFor3dEngine) == 0x2D40C) ? 1 : -1];
#undef GLI_M_BigGlobalsAt
#endif
