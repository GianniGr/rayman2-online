#pragma once

#include "cpa_std.h"

/* 0x0049f07c */
extern HINSTANCE GAM_PC_g_hInstance;

/* 0x004013f0 */
HINSTANCE GAM_PC_fn_hGetAppInstance(void);

/* 0x00401390 */
unsigned long GAM_PC_fn_ulGetDisplayWidth(void);

/* 0x004013a0 */
unsigned long GAM_PC_fn_ulGetDisplayHeight(void);

/* 0x004013b0 */
void __cdecl GAM_PC_fn_vSetDisplayFullScreen(unsigned long bFullScreen);

/* 0x004019e0 */
unsigned long GAM_PC_fn_ulDispatchWmActivate(void);

/* 0x004016e0 */
unsigned long __cdecl GAM_PC_fn_vEnterPauseOnDeactivate(int iReDispatch);

/* 0x00401a80 */
void GAM_PC_fn_vResumeAfterFocusReturn(void);

/* 0x004014a0 */
unsigned long GAM_PC_fn_vProbeDisplayBpp(void);

/* 0x004015b0 */
void GAM_PC_fn_vResumeEngineThread(void);

/* 0x004015e0 */
void GAM_PC_fn_vEngineEventControl(unsigned short uwCmd);

/* 0x00401650 */
void GAM_PC_fn_vPostWindowCmd(unsigned short uwCmd);

/* 0x00401410 */
void GAM_PC_fn_vPostResumeAfterFocus(void);

/* 0x00401550 */
void GAM_PC_fn_vSignalEngineAndPostQuit(void);

/* 0x00401790 */
int GAM_PC_fn_vRestoreEngineOnActivate(void);

/* 0x00401420 */
void GAM_PC_fn_vCreateSyncObjects(void);

/* 0x004014f0 */
int GAM_PC_fn_bInitDisplayAndSync(void);

/* 0x00401260 */
void GAM_PC_fn_vOpenEngineEvents(void);

/* 0x00401090 */
void GAM_PC_fn_vEngineThreadExit(void);

/* 0x00401100 */
int GAM_PC_fn_bExitEventOrEndOfGame(void);
int GAM_PC_fn_bExitEventOrEndOfOneStep(void);

#include "GLD/GLD_Pub.h"
void           __cdecl GAM_PC_fn_vWaitForEitherEngineEvent(void);

#include "GAM/engine.h"

/* 0x004010B0 */
void GAM_PC_fn_vChooseTheGoodInit(void);

/* 0x00401b20 */
unsigned long GAM_PC_fn_ulStopEngineAndReleaseDisplay(void);

/* 0x00401050 */
void GAM_PC_fn_vClearAndFlipDevice(void);

/* 0x00402020 */
int GAM_fn_bCreateMainWindow(HINSTANCE hInstance, int iShowCmd);

/* 0x00401d40 */
int __stdcall GAM_PC_fn_WinMain(HINSTANCE hInstance,
                      HINSTANCE hPrevInstance,
                      char     *p_szCmdLine,
                      int       iShowCmd);
