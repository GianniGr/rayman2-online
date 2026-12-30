#include "acp_base.h"
#include "GAM/Specif/PC_WinMain.h"
#include "GAM/Specif/PC_Globals.h"
#include "GAM.h"
#include "GAM/Specif/PC_GameITF.h"
#include "GAM/Initeng.h"
#include "GLI.h"
#include "GLI/Camera.h"
#include "POS.h"
#include "MTH/MTH3D.h"
#include "ERM/CpaError.h"
#include "SND/SND.h"

#include "SND/sndmem.h"

#include "MMG/ErrMmg.h"
#include "MMG/Specif/PC_Init.h"

#include "GLI/Init_Gli.h"

#include "GLI/GLD.h"

#include "GLI/Specif/PC_DisplayMode.h"
#include "r2common.h"

#include "cpa_std.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app/regress.h"

/* 0x0049f07c */
HINSTANCE GAM_PC_g_hInstance = (HINSTANCE)-1;
/* the window, events, focus handling and engine loop: GAM/sdl_main.c */

/* 0x0049F080 */
HANDLE g_hWnd_storage = (HANDLE)-1;

unsigned long g_ulDeviceWidth,g_ulDeviceHeight;

unsigned long GAM_g_ulQuitFlag = 0;

unsigned long GAM_PC_g_bDisplayFullScreen;   /* 0x004E0EA8 */

GLI_tdstSpecificAttributesFor3D g_Attributes3D;
GLD_tdhViewport                 g_hViewport;
GLD_tdhDevice                   g_hDeviceHandle;

#include "GLI/Specif/PC_Globals.h"
#include "VIG/Specif/PC_Vignette.h"

#include "GAM/GameEng.h"

#include "IPT/Specif/PC_Main.h"

#include "GLD/Specif/DevVpt.h"

#include "GLD/GLD_Pub.h"
#include "PRF.h"
#include "GAM/GAM_errlog.h"

#include "MMG/CpaMmg.h"
/* 0x0049F01C */
static unsigned char GAM_PC_gs_ucErmChannelIdB = 0xFF;

char GAM_g_aszCmdLine[260];

void GAM_PC_fn_vInitModulesWhenInitApplication(void)
{

    if (g_ucErmModuleId == C_ucModuleNotInitialized)
        g_ucErmModuleId = Erm_fn_ucInitErrMsg();
    if (g_ucMmgModuleId == C_ucModuleNotInitialized)
        g_ucMmgModuleId = Erm_fn_ucInitErrMsg();

    /* 0x004433c0 */
    Mmg_fn_vFirstInitMmgModule(10);

    /* 0x0042daa0 */
    GMT_fn_vInitFor3DOS();

    if (GAM_PC_gs_ucErmChannelIdB == C_ucModuleNotInitialized)
        GAM_PC_gs_ucErmChannelIdB = Erm_fn_ucInitErrMsg();

    fn_vInitEngineWhenInitApplication();
}
void GAM_PC_fn_vClearAndFlipDevice(void)
{

    GLD_bClearDevice(g_hDeviceHandle);
    GLD_bFlipDeviceWithSynchro(g_hDeviceHandle, C_NoSynchro);
}

/* 0x004010F0 */
void GAM_PC_fn_vChooseTheGoodDesInit(void)
{
    PRF_fn_vStartChrono(PRF_C_ulFctLoad, PRF_C_pvRest);
    fn_vChooseTheGoodDesInit();
    PRF_fn_vStopChrono(PRF_C_ulFctLoad, PRF_C_pvRest);
}
void GAM_PC_fn_vOpenEngineEventsForwarder(void);
void GAM_PC_fn_vOneTrameWithPauseHandshake(void);

#include "GAM/engine.h"

/* 0x004013e0 */
void *fn_hGetDrawSemaphore(void);

GLD_tdhDevice fn_hGetGLDDevice(unsigned long _ulValue);

GLD_tdhViewport fn_hGetGLDViewport(unsigned long _ulValue);

void __cdecl GLI_FatalExitOrSleep(void)
{

    /* no engine thread (GAM/sdl_main.c runs the engine in the main thread, as the consoles do):
       only the exit path below */
    exit(-2);
}

/* 0x401540 */
void fn_uiEngineMainLoop(void)
{

    GAM_PC_fn_vOpenEngineEventsForwarder();    /* 0x401080 */
    if (GAM_PC_fn_bExitEventOrEndOfGame() == 0)
    {
        do
        {
            GAM_PC_fn_vChooseTheGoodInit();    /* 0x4010b0 */
            if (GAM_PC_fn_bExitEventOrEndOfOneStep() == 0)
            {
                do
                {
                    GAM_PC_fn_vOneTrameWithPauseHandshake();
                } while (GAM_PC_fn_bExitEventOrEndOfOneStep() == 0);
            }
            GAM_PC_fn_vChooseTheGoodDesInit();
        } while (GAM_PC_fn_bExitEventOrEndOfGame() == 0);
    }
    GAM_PC_fn_vEngineThreadExit();             /* 0x401090 */
}

/* 0x00401340 */
GLD_tdhDevice fn_hGetGLDDevice(unsigned long _ulValue)
{
 return(g_hDeviceHandle);
}

/* 0x00401350 */
GLD_tdhViewport fn_hGetGLDViewport(unsigned long _ulValue)
{
 return(g_hViewport);
}

/* 0x004013a0 */
void __cdecl MAIN_fn_vSetDeviceWidth(unsigned long ulWidth,
                                        unsigned long ulHeight)
{
    g_ulDeviceWidth  = ulWidth;
    g_ulDeviceHeight = ulHeight;
}

unsigned long GAM_PC_fn_ulGetDisplayWidth(void)
{
    return g_ulDeviceWidth;
}

unsigned long GAM_PC_fn_ulGetDisplayHeight(void)
{
    return g_ulDeviceHeight;
}

/* 0x004013b0 */
void __cdecl GAM_PC_fn_vSetDisplayFullScreen(unsigned long bFullScreen)
{
    GAM_PC_g_bDisplayFullScreen = bFullScreen;
}

/* 0x004013c0 */
void fn_vInitSoundStruct(void *SndInit)
{
    SND_tdstInitStruct *pInitStruct = SndInit;

    pInitStruct->hProcessInstance = GAM_PC_g_hInstance;
    pInitStruct->hMainWindow = *g_hWnd;
    pInitStruct->hMutexDX = NULL;
}

/* 0x00401400 */
HINSTANCE GAM_PC_fn_hGetAppInstance(void)
{
    return GAM_PC_g_hInstance;
}

void *GAM_fn_hGetWindowHandle(void)
{
    return (void *)*g_hWnd;
}

unsigned long GAM_PC_fn_ulStopEngineAndReleaseDisplay(void)
{

    fn_vChangeEngineMode(2);
    /* 0x00421630 */
    GLD_bReleaseViewportAndDevice(g_hDeviceHandle,
                                  g_hViewport);
    fn_vDesinitEngineWhenLeaveApplication();
    return 0;
}

/* 0x00402150 */
BOOL __cdecl fn_bCreateMainDisplayScreen(void)
{

    GLD_tdstDeviceAttributes stDevAttrib;
    GLD_tdstViewportAttributes stVpAttrib;
    /* the reason was shown (GLI_PC_bInitDisplayModes); the exit code says the step (GAM/GAM_errlog.h) */
    if (GLI_PC_bInitDisplayModes() == 0)
        exit(GAM_C_lExitDisplayDevice);
    if (GLI_fn_lChooseDisplayMode() == 0)
        exit(GAM_C_lExitDisplayDevice);

    /* 0x422080 */
    MAIN_fn_vSetDeviceWidth(GLI_fn_lDisplayModeWidth(), GLI_fn_lDisplayModeHeight());

    GAM_PC_fn_vSetDisplayFullScreen(GLI_fn_lIsFullScreenMode());

    stDevAttrib.bFullScreen         = TRUE;
    stDevAttrib.dwFullScreenModeX   = GAM_PC_fn_ulGetDisplayWidth();
    stDevAttrib.dwFullScreenModeY   = GAM_PC_fn_ulGetDisplayHeight();
    stDevAttrib.hFullScreenModeWnd  = (HWND)*g_hWnd;
    stDevAttrib.hNormalModeWnd      = (HWND)*g_hWnd;
    stDevAttrib.dwFullScreenModeBpp = C_dwScreenDepth;
    stDevAttrib.uiTypeDriver        = 10;

    if (GLD_bCreateDevice(&stDevAttrib, &g_hDeviceHandle) == 0)
        return FALSE;

    stVpAttrib.dwClipRightInPerMille  = 1000;
    stVpAttrib.dwClipBottomInPerMille = 1000;
    stVpAttrib.dwClipLeftInPerMille   = 0;
    stVpAttrib.dwClipTopInPerMille    = 0;
    stVpAttrib.dwWidthInPercent       = 100;
    stVpAttrib.dwHeightInPercent      = 100;
    stVpAttrib.iOffsetPosX            = 0;
    stVpAttrib.iOffsetPosY            = 0;

    if (GLD_bCreateViewport(g_hDeviceHandle, &stVpAttrib, &g_hViewport) == 0
        || GLD_bGiveSpecificAttributesToViewport(g_hDeviceHandle, g_hViewport, (void *)&g_Attributes3D) == 0)
        return FALSE;

    if (g_Attributes3D.p_stCam != NULL)
        GLI_xAdjustCameraToViewport(g_hDeviceHandle, g_hViewport, g_Attributes3D.p_stCam);

    return TRUE;
}
