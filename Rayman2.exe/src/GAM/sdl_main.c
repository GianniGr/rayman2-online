/*
 =======================================================================================
  Name        : sdl_main.c
  Description : Application window, events and engine loop through SDL

  The window side of GAM/GameITF.c, with the PC's function names. The engine loop runs on the
  main thread, as on the original console targets: no engine thread, the five engine
  events are flags, and the window events are pumped where the engine thread waited for
  them, before every frame (GAM_PC_fn_vOneTrameWithPauseHandshake). Requests the engine posted to the window
  thread (display mode change, activation) become SDL user events, served there too.

  On Windows the window's HWND goes to the renderer driver and the sound driver as
  on the PC. With one thread there is no draw lock (GAM/GAM_PC_DrawLock.h): the
  draw semaphore is 0, as in the original engine's console build.
 =======================================================================================
 */

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "GAM/Specif/PC_WinMain.h"
#include "GAM.h"
#include "GLI.h"
#include "GLI/Specif/PC_DllInterface.h"
#include "GLI/Specif/GLI_Drivers.h"
#include "GLI/Init_Gli.h"
#include "r2common.h"
#include "ERM/CpaError.h"
#include "SND/SND.h"
#include "GLD/GLD_Pub.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app/regress.h"
#include "GAM/GAM_userdir.h"
#include "GAM/GAM_gamedir.h"
#include "GAM/GAM_errlog.h"
#include "GAM/GAM_system.h"
#include "GAM/Specif/PC_GameITF.h"
#include "GAM/Specif/PC_Globals.h"
#include "FIL/Specif/PC_Ini.h"
#include "PRF.h"

#include "cpa_std.h"
/* LINUX: LDR/Specif/u_script.h (a Windows path) */
#define GAM_M_iAccess(szPath,iMode)		_access((szPath),(iMode))

void __cdecl MMG_fn_vInit(int bInitMMG);
long __cdecl GLI_xIsGliInit(void);

extern void          __cdecl SND_fn_vReleaseDriverSound(void);   /* 0x00453790 */
extern void          __cdecl SND_fn_vRestoreDriverSound(void);   /* 0x004537A0 */
extern void          __cdecl VIG_fn_vRefreshActualVignette(void);
extern unsigned long __cdecl GLI_fn_lDisplayModeWidth(void);
extern unsigned long __cdecl GLI_fn_lDisplayModeHeight(void);
extern long          __cdecl GLI_PC_fn_bApplyDeferredMode(void);
extern void          __cdecl IPT_fn_vResetInputEntry(void);      /* 0x0042E090 */
extern void          __cdecl IPT_PC_fn_vDesactivateAllEntryElements(void);                 /* 0x0042E150 */
extern void          __cdecl fn_vOneTrame(void);                 /* 0x004049E0 */
void GAM_PC_fn_vClearAndFlipDevice(void);
unsigned long GAM_PC_fn_ulStopEngineAndReleaseDisplay(void);
void GAM_PC_fn_vChooseTheGoodDesInit(void);

#define C_szWndClass       "Rayman2"
#define C_szWndTitle       "Rayman II"
#define C_szPauseTitle     "Rayman2 - pause"
#define C_szRestoreTitle   "Rayman2 - restoring data... please wait"
#define C_szErrorTitle     "Rayman 2"

/* The window (*g_hWnd is its HWND on Windows, the SDL window itself elsewhere) */
static SDL_Window *gs_p_stSDLWindow = NULL;

/* SDL event type of the requests GAM_PC_fn_vPostWindowCmd posts (user.code = the command) */
static Uint32 gs_ulSDLWindowCmdEvent = 0;

/* The engine events, as flags: EXEFRAMEEVT starts set, the others clear */
static int gs_bEventExeFrame = 1;
static int gs_bEventExit     = 0;
static int gs_bEventIsDead   = 0;
static int gs_bEventIsPaused = 0;
static int gs_bEventPulse    = 0;

/* Focus and pause state, as in pc_winmain.c */
static unsigned long gs_ulPauseFlag       = 1;
static unsigned long gs_ulPausePending    = 1;
static unsigned long gs_ulPauseFlagMirror = 0;
static unsigned long gs_ulDebounce2s      = 0;
static unsigned long gs_ulDebounce30s     = 0;
static unsigned long gs_ulPendingCompan   = 1;
static int           gs_bDesktopNot16Bpp  = 0;
static void         *gs_a4_pfnEngineCallback[4];

/*
 ----------------------------------------------------------------------------------------
  Description   : Milliseconds for the focus debounce (timeGetTime in pc_winmain.c)
 ----------------------------------------------------------------------------------------
 */
static unsigned long fn_ulGetTime(void)
{
    return (unsigned long)SDL_GetTicks();
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Window title (SetWindowTextA + UpdateWindow in pc_winmain.c)
 ----------------------------------------------------------------------------------------
 */
static void fn_vSetTitle(const char *szTitle)
{
    if ( gs_p_stSDLWindow != NULL )
    {
        SDL_SetWindowTitle(gs_p_stSDLWindow, szTitle);
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The game goes to the background: the renderer driver stops drawing
 ----------------------------------------------------------------------------------------
 */
static void fn_vDeactivateDisplay(void)
{
    if ( GLD_bActivateDevice((short)fn_hGetGLDDevice(0), 0) == 0 )
    {
        return;
    }
    gs_ulPauseFlag = 0;
    if ( (unsigned char)fn_eGetEngineMode() != EM_ModeStoppingProgram )
    {
        GAM_fn_vActualizeAllGameViewportSize();
    }

    switch ( (unsigned char)fn_eGetEngineMode() )
    {
        case 1: case 3: case 5:
            VIG_fn_vRefreshActualVignette();
            break;
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The game is back: the driver takes its display mode again and draws
 ----------------------------------------------------------------------------------------
 */
static void fn_vActivateDisplay(void)
{
    if ( GLD_bActivateDevice((short)fn_hGetGLDDevice(0), 1) == 0 )
    {
        return;
    }
    if ( (unsigned char)fn_eGetEngineMode() != EM_ModeStoppingProgram )
    {
        GAM_fn_vActualizeAllGameViewportSize();
    }
    gs_ulPauseFlag = 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : To the background and back; minimizes the window on the way out
 ----------------------------------------------------------------------------------------
 */
unsigned long GAM_PC_fn_ulDispatchWmActivate(void)
{
    if ( GLI_xIsGliInit() == 0 )
    {
        return 0;
    }

    if ( gs_ulPauseFlag != 0 )
    {
        fn_vDeactivateDisplay();
        g_stEngineStructure.eInputMode = 1;
        if ( gs_p_stSDLWindow != NULL )
        {
            fn_vSetTitle(C_szPauseTitle);
            SDL_MinimizeWindow(gs_p_stSDLWindow);
        }
    }
    else
    {
        if ( gs_p_stSDLWindow != NULL
             && (SDL_GetWindowFlags(gs_p_stSDLWindow) & SDL_WINDOW_MINIMIZED) )
        {
            SDL_RestoreWindow(gs_p_stSDLWindow);
        }
        fn_vActivateDisplay();
    }
    return 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Focus lost: the engine pauses before its next frame, sound released.
                  Not within 2 s of the last focus return, nor within 30 s of a level
                  init still running.
 ----------------------------------------------------------------------------------------
 */
unsigned long __cdecl GAM_PC_fn_vEnterPauseOnDeactivate(int iReDispatch)
{
    unsigned long ulNow;
    unsigned long ulPauseFlag;

    if ( gs_ulPausePending == 0 )
    {
        return 0;
    }

    ulNow = fn_ulGetTime();
    if ( gs_ulPendingCompan != 0 && (ulNow - gs_ulDebounce30s) < 30000 )
    {
        return 1;
    }
    if ( (ulNow - gs_ulDebounce2s) < 2000 )
    {
        return 1;
    }

    GAM_PC_fn_vResumeEngineThread();
    ulPauseFlag = gs_ulPauseFlag;
    gs_ulPausePending    = 0;
    gs_ulPauseFlagMirror = ulPauseFlag;

    if ( iReDispatch != 0 && ulPauseFlag != 0 )
    {
        GAM_PC_fn_ulDispatchWmActivate();
    }

    g_stEngineStructure.eInputMode = 1;
    fn_vSetTitle(C_szPauseTitle);
    SND_fn_vReleaseDriverSound();
    return 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Focus back: device mode, title and sound restored, engine resumed
 ----------------------------------------------------------------------------------------
 */
int GAM_PC_fn_vRestoreEngineOnActivate(void)
{
    if ( gs_ulPausePending == 0 && gs_p_stSDLWindow != NULL )
    {
        fn_vSetTitle(C_szRestoreTitle);
        gs_ulPausePending = 1;
        if ( gs_ulPauseFlagMirror != 0 && gs_ulPauseFlag == 0 )
        {
            GAM_PC_fn_ulDispatchWmActivate();
        }
        g_stEngineStructure.eInputMode = 0;
        fn_vSetTitle(C_szWndClass);
        SND_fn_vRestoreDriverSound();
        GAM_PC_fn_vEngineEventControl(3);
        gs_ulDebounce2s = fn_ulGetTime();
    }
    return 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Display mode change the engine asked for (GLI_fn_lRequestNewDisplayMode).
                  Served between two frames, so the engine needs no pause around it.
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vResumeAfterFocusReturn(void)
{
    if ( GLI_xIsGliInit() == 0 || gs_ulPauseFlag == 0
         || gs_ulPausePending == 0 )
    {
        return;
    }

    GLI_PC_fn_bApplyDeferredMode();
    MAIN_fn_vSetDeviceWidth(GLI_fn_lDisplayModeWidth(), GLI_fn_lDisplayModeHeight());
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Desktop depth (read by nothing, kept as on PC)
 ----------------------------------------------------------------------------------------
 */
unsigned long GAM_PC_fn_vProbeDisplayBpp(void)
{
    const SDL_DisplayMode *p_stMode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());

    gs_bDesktopNot16Bpp = (p_stMode == NULL || SDL_BITSPERPIXEL(p_stMode->format) != 16);
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The engine events: 1 exit, 2 pause at the next frame, 3 run, 4 one frame
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vEngineEventControl(unsigned short uwCmd)
{
    switch ( uwCmd )
    {
        case 1:
            gs_bEventExeFrame = 0;
            gs_bEventExit     = 1;
            break;
        case 2:
            gs_bEventExeFrame = 0;
            break;
        case 3:
            gs_bEventExeFrame = 1;
            break;
        case 4:
            gs_bEventPulse = 1;
            break;
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Engine to pause at its next frame (no thread to resume)
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vResumeEngineThread(void)
{
    GAM_PC_fn_vEngineEventControl(2);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : A request to the window: 0x22 activation, 0x25 display mode change,
                  served before the next frame. 0x20 (quit) needs nothing: the loop ends.
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vPostWindowCmd(unsigned short uwCmd)
{
    SDL_Event stEvent;

    if ( gs_ulSDLWindowCmdEvent == 0 || (uwCmd != 0x22 && uwCmd != 0x25) )
    {
        return;
    }

    SDL_zero(stEvent);
    stEvent.type      = gs_ulSDLWindowCmdEvent;
    stEvent.user.code = uwCmd;
    SDL_PushEvent(&stEvent);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The draw semaphore: none with one thread (0, as on the original
                  engine's consoles); the renderer driver gets it as "DrawSem" and keeps
                  it unused
 ----------------------------------------------------------------------------------------
 */
HANDLE fn_hGetDrawSemaphore(void)
{
    return NULL;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Desktop depth (no draw semaphore with one thread)
 ----------------------------------------------------------------------------------------
 */
int GAM_PC_fn_bInitDisplayAndSync(void)
{
    if ( GAM_PC_fn_vProbeDisplayBpp() == 0 )
    {
        return 0;
    }
    GAM_PC_fn_vCreateSyncObjects();
    return 1;
}

void GAM_PC_fn_vPostResumeAfterFocus(void)
{
    GAM_PC_fn_vPostWindowCmd(0x25);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Nothing to create: no draw semaphore with one thread, the engine
                  events are the flags above
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vCreateSyncObjects(void)
{
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Engine side of the events: nothing to open; the loop has started
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vOpenEngineEvents(void)
{
    GAM_g_ulQuitFlag = 1;
}

void GAM_PC_fn_vOpenEngineEventsForwarder(void)
{
    GAM_PC_fn_vOpenEngineEvents();
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Neither run nor exit asked: the engine has to pause
 ----------------------------------------------------------------------------------------
 */
int __cdecl GAM_PC_fn_bAreBothEventsIdle(void)
{
    return gs_bEventExeFrame == 0 && gs_bEventExit == 0
           && gs_bEventPulse == 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : End of the engine loop: back to GAM_PC_fn_WinMain
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vEngineThreadExit(void)
{
    gs_bEventIsDead = 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : End of the game: exit asked, or the engine stops
 ----------------------------------------------------------------------------------------
 */
int GAM_PC_fn_bExitEventOrEndOfGame(void)
{
    if ( gs_bEventExit )
    {
        return 1;
    }
    return fn_bEndOfGame() & 0xFF;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : End of the level loop: exit asked (the engine stops), or deinit
 ----------------------------------------------------------------------------------------
 */
int GAM_PC_fn_bExitEventOrEndOfOneStep(void)
{
    if ( gs_bEventExit )
    {
        fn_vChangeEngineMode(EM_ModeStoppingProgram);
        return 1;
    }
    return fn_bEndOfOneStep() & 0xFF;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Quit: sound released, the engine leaves its loops
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vSignalEngineAndPostQuit(void)
{
    gs_ulPausePending = 0;
    SND_fn_vReleaseDriverSound();
    GAM_PC_fn_vEngineEventControl(1);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : One SDL event, as GAM_fn_WndProc treats its Win32 counterpart
 ----------------------------------------------------------------------------------------
 */
static void fn_vDispatchEvent(const SDL_Event *p_stEvent)
{
    if ( p_stEvent->type == gs_ulSDLWindowCmdEvent && gs_ulSDLWindowCmdEvent != 0 )
    {
        switch ( p_stEvent->user.code )
        {
            case 0x22:
                if ( gs_ulPauseFlag == 0 && gs_ulPausePending != 0 )
                {
                    GAM_PC_fn_ulDispatchWmActivate();
                }
                break;
            case 0x25:
                GAM_PC_fn_vResumeAfterFocusReturn();
                break;
        }
        return;
    }

    switch ( p_stEvent->type )
    {
        /* WM_CLOSE, SC_CLOSE -> WM_DESTROY */
        case SDL_EVENT_QUIT:
            SDL_ShowCursor();
            GAM_PC_fn_vSignalEngineAndPostQuit();
            break;

        /* WM_ACTIVATEAPP */
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            GAM_PC_fn_vRestoreEngineOnActivate();
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
        /* SC_MINIMIZE */
        case SDL_EVENT_WINDOW_MINIMIZED:
            GAM_PC_fn_vEnterPauseOnDeactivate(1);
            break;

        /* WM_SYSKEYDOWN VK_RETURN: Alt+Enter does not reach the game */
        case SDL_EVENT_KEY_DOWN:
            if ( p_stEvent->key.scancode == SDL_SCANCODE_RETURN
                 && (p_stEvent->key.mod & SDL_KMOD_ALT) )
            {
                IPT_fn_vResetInputEntry();
                IPT_PC_fn_vDesactivateAllEntryElements();
            }
            break;
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The window events since the last frame
 ----------------------------------------------------------------------------------------
 */
static void fn_vPumpEvents(void)
{
    SDL_Event stEvent;

    while ( SDL_PollEvent(&stEvent) )
    {
        fn_vDispatchEvent(&stEvent);
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Paused: window events only, until the engine may run or has to exit
 ----------------------------------------------------------------------------------------
 */
void __cdecl GAM_PC_fn_vWaitForEitherEngineEvent(void)
{
    SDL_Event stEvent;

    while ( GAM_PC_fn_bAreBothEventsIdle() )
    {
        if ( SDL_WaitEvent(&stEvent) )
        {
            fn_vDispatchEvent(&stEvent);
        }
    }
    gs_bEventPulse = 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : One frame: window events, the pause when asked, then fn_vOneTrame
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vOneTrameWithPauseHandshake(void)
{
    g_stEngineStructure.hGLDDevice   = fn_hGetGLDDevice(0);
    g_stEngineStructure.hGLDViewport = fn_hGetGLDViewport(0);
    g_stEngineStructure.hDrawSem     = fn_hGetDrawSemaphore();

    fn_vPumpEvents();

    if ( GAM_PC_fn_bAreBothEventsIdle() != 0 )
    {
        gs_bEventIsPaused = 1;
        fn_vSetEngineInPaused();
        GAM_PC_fn_vWaitForEitherEngineEvent();
        fn_vResetEngineFromPaused();
        gs_bEventIsPaused = 0;
    }
    else
    {
        gs_bEventPulse = 0;
    }
    fn_vOneTrame();
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Level init, with the 30 s focus debounce while it runs
 ----------------------------------------------------------------------------------------
 */
void GAM_PC_fn_vChooseTheGoodInit(void)
{
    gs_ulPendingCompan = 1;

    gs_a4_pfnEngineCallback[1] = (void *)SND_PrintUsedStaticMemory;
    gs_a4_pfnEngineCallback[0] = (void *)SND_PrintUsedStaticMemory;
    gs_a4_pfnEngineCallback[3] = (void *)SND_PrintUsedStaticMemory;
    gs_a4_pfnEngineCallback[2] = (void *)SND_PrintUsedStaticMemory;

    gs_ulDebounce30s = fn_ulGetTime();

    PRF_fn_vStartChrono(PRF_C_ulFctLoad, PRF_C_pvMisc);
    fn_vChooseTheGoodInit();
    PRF_fn_vStopChrono(PRF_C_ulFctLoad, PRF_C_pvMisc);

    gs_ulPendingCompan = 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Window flags of the renderer driver. GLI_fnl_InitDll has bound the driver
                  before the window exists (fn_vInitEngineWhenInitApplication): SDL creates
                  GL contexts only on windows made for OpenGL, Vulkan surfaces only on
                  windows made for Vulkan.
 ----------------------------------------------------------------------------------------
 */
static SDL_WindowFlags fn_ulDriverWindowFlags(void)
{
    return GLI_g_p_stDriver->eWindow == GLI_E_DriverWindow_Vulkan ? SDL_WINDOW_VULKAN : SDL_WINDOW_OPENGL;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : A startup step failed: the step and SDL's reason to the log and in a
                  message box (works without a window; without video only the log).
                  Returns the step's exit code (GAM/GAM_errlog.h), kept for
                  GAM_PC_fn_WinMain when the step reports through a return value
 ----------------------------------------------------------------------------------------
 */
static int gs_iStartupExitCode = -1;

static int fn_iStartupError(const char *szStep, int iExitCode)
{
    char szMessage[1024];
    char szReason[512];

    SDL_strlcpy(szReason, SDL_GetError(), sizeof(szReason));
    if ( szReason[0] == 0 )
    {
        SDL_strlcpy(szReason, "no reason given", sizeof(szReason));
    }
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "startup: %s: %s", szStep, szReason);
    snprintf(szMessage, sizeof(szMessage), "%s.\n\n%s", szStep, szReason);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, C_szErrorTitle, szMessage, NULL);
    gs_iStartupExitCode = iExitCode;
    return iExitCode;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : ERM's exit after a fatal error's message box: the exit code says so
 ----------------------------------------------------------------------------------------
 */
static void fn_vErmExit(void)
{
    exit(GAM_C_lExitErmFatal);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The window, without a border and as large as its display, hidden until the
                  renderer driver shows it in the display mode (GLI_DRV_g_xInitDriver).
                  Resizable: some window managers give no fullscreen to a fixed size.
 ----------------------------------------------------------------------------------------
 */
static SDL_Window *fn_p_stCreateWindow(void)
{
    SDL_Rect stDisplay;

    if ( !SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &stDisplay) )
    {
        return NULL;
    }
    return SDL_CreateWindow(C_szWndTitle, stDisplay.w, stDisplay.h,
                            SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN
                            | fn_ulDriverWindowFlags());
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The window and the display device on it; the driver shows the window.
                  ERM gets no window: its message boxes come from the main thread.
 ----------------------------------------------------------------------------------------
 */
int GAM_fn_bCreateMainWindow(HINSTANCE hInstance, int iShowCmd)
{
    (void)hInstance; (void)iShowCmd;

    gs_p_stSDLWindow = fn_p_stCreateWindow();
    if ( gs_p_stSDLWindow == NULL )
    {
        fn_iStartupError("Cannot create the game window", GAM_C_lExitWindow);
        return 0;
    }

    *g_hWnd = GAM_fn_hGetHandleOfWindow(gs_p_stSDLWindow);
    if ( *g_hWnd == NULL )
    {
        fn_iStartupError("The game window has no handle", GAM_C_lExitWindow);
        return 0;
    }

    /* the renderer driver says why it failed (GL version asked for, driver's reason) */
    SDL_ClearError();
    if ( !fn_bCreateMainDisplayScreen() )
    {
        fn_iStartupError("Cannot start the renderer (GLI_DllFile in ubi.ini)", GAM_C_lExitDisplayDevice);
        return 0;
    }
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The renderer driver changes while the game runs and its interface needs
                  another kind of window. The old one goes once the new one exists; the
                  driver shows it, as at the start. Losing the focus with the old window is
                  no pause (GAM_PC_fn_vEnterPauseOnDeactivate's 2 s).
 ----------------------------------------------------------------------------------------
 */
int GAM_PC_fn_bReplaceMainWindow(void)
{
    SDL_Window *p_stOld = gs_p_stSDLWindow;
    SDL_Window *p_stNew = fn_p_stCreateWindow();
    HANDLE      hNew    = p_stNew != NULL ? GAM_fn_hGetHandleOfWindow(p_stNew) : NULL;

    if ( hNew == NULL )
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "no window for the renderer: %s", SDL_GetError());
        if ( p_stNew != NULL )
        {
            SDL_DestroyWindow(p_stNew);
        }
        return 0;
    }
    SDL_SetWindowTitle(p_stNew, SDL_GetWindowTitle(p_stOld));
    gs_p_stSDLWindow = p_stNew;
    *g_hWnd = hNew;
    GLD_vSetWindowOfDevice((short)fn_hGetGLDDevice(0), (HWND)hNew);
    gs_ulDebounce2s = fn_ulGetTime();
    SDL_DestroyWindow(p_stOld);
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : An ubi.ini that names no renderer of this exe (the installer's, or a new
                  one without keys) gets the standard renderer's keys; the display mode
                  stays as written. One that names a renderer keeps it.
 ----------------------------------------------------------------------------------------
 */
static void fn_vSetDefaultRenderer(const char *szIniPath)
{
    char szDllFile[64];
    const GLI_tdstDriver *p_stDriver;

    FIL_fn_ulGetProfileString("Rayman2", "GLI_DllFile", "", szDllFile, sizeof(szDllFile), szIniPath);
    if ( _stricmp(szDllFile, "GliGL3") == 0 || _stricmp(szDllFile, "GliVK") == 0 )
        return;     /* (GliVK also in an exe without the Vulkan renderer: the choice stays) */
    p_stDriver = GLI_fn_p_stFindDriver("", "");
    FIL_fn_bWriteProfileString("Rayman2", "GLI_DllFile", (char *)p_stDriver->szDllFile, szIniPath);
    FIL_fn_bWriteProfileString("Rayman2", "GLI_Dll", (char *)p_stDriver->szName, szIniPath);
    FIL_fn_bWriteProfileString("Rayman2", "GLI_Driver", "display", szIniPath);
    FIL_fn_bWriteProfileString("Rayman2", "GLI_Device", (char *)p_stDriver->szDevice, szIniPath);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The GitHub report's settings (GAM/GAM_errlog.c): CrashReport, written
                  as 1 when missing so that players find it, and the renderer from the
                  keys above. Regression runs never ask.
 ----------------------------------------------------------------------------------------
 */
static void fn_vReadReportSettings(const char *szIniPath)
{
    char szValue[16];
    char szDll[64];
    char szDevice[64];
    char szRenderer[160];
    int  bOn;

    FIL_fn_ulGetProfileString("Rayman2", "CrashReport", "", szValue, sizeof(szValue), szIniPath);
    if ( szValue[0] == 0 )
    {
        FIL_fn_bWriteProfileString("Rayman2", "CrashReport", "1", szIniPath);
        strcpy(szValue, "1");
    }
    bOn = (atoi(szValue) != 0);
#if defined(RAYMAN2_REGRESS)
    if ( REGRESS_fn_bActive() )
        bOn = 0;
#endif /* RAYMAN2_REGRESS */
    FIL_fn_ulGetProfileString("Rayman2", "GLI_DllFile", "", szDll, sizeof(szDll), szIniPath);
    FIL_fn_ulGetProfileString("Rayman2", "GLI_Device", "", szDevice, sizeof(szDevice), szIniPath);
    snprintf(szRenderer, sizeof(szRenderer), "%s (%s)", szDll, szDevice);
    GAM_fn_vSetReport(bOn, szRenderer);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Application entry: ubi.ini, single instance, SDL, engine init, window,
                  then the engine loop on this thread
 ----------------------------------------------------------------------------------------
 */
int __stdcall GAM_PC_fn_WinMain(HINSTANCE hInstance,
                                HINSTANCE hPrevInstance,
                                char     *p_szCmdLine,
                                int       iShowCmd)
{
    char  szIniPath[260];
    FILE *p_stFile;
    int   iResult = -1;

    /* the log file (GAM/GAM_errlog.c) opens once the game folder is known */
    GAM_fn_vInitLog();
    /* every path the engine opens is relative to the game folder (GAM/GAM_gamedir.c) */
    if ( !GAM_fn_bSetGameFolder() )
    {
        GAM_fn_vOpenLog();
        return GAM_C_lExitGameFolder;
    }
    GAM_fn_vOpenLog();

    /* the user's ubi.ini (GAM/GAM_userdir.c): on the first start a copy of the game
       folder's, which holds the renderer the installer chose */
    GAM_fn_vGetUserPath(GAM_C_lUserIni, "\\ubi.ini", szIniPath);
    if ( GAM_M_iAccess(szIniPath, 0) != 0 )
    {
        p_stFile = fopen(szIniPath, "wt");
        if ( p_stFile != NULL )
        {
            fprintf(p_stFile, "[Rayman2]\r\nChoose = 1\r\n");
            fclose(p_stFile);
        }
    }
    fn_vSetDefaultRenderer(szIniPath);
    fn_vReadReportSettings(szIniPath);

    if ( hPrevInstance != NULL )
    {
        return -1;
    }

    if ( GAM_fn_bIsSecondGame()
#if defined(RAYMAN2_REGRESS)
        && !REGRESS_fn_bActive()   /* regression runs start one instance per sandbox (docs/DEVIATIONS.md 70) */
#endif /* RAYMAN2_REGRESS */
       )
    {
        SDL_SetError("another Rayman 2 is already running");
        return fn_iStartupError("Cannot start a second game", GAM_C_lExitSecondGame);
    }

    Erm_fn_vSetCallBackForExit(fn_vErmExit);
    SDL_SetMainReady();
    if ( !SDL_Init(SDL_INIT_VIDEO) )
    {
        return fn_iStartupError("Cannot start SDL video", GAM_C_lExitSDLVideo);
    }
    gs_ulSDLWindowCmdEvent = SDL_RegisterEvents(1);
    GAM_fn_vOfferCrashReport();

    if ( GAM_PC_fn_bInitDisplayAndSync() == 0 )
    {
        fn_iStartupError("Cannot read the desktop display mode", GAM_C_lExitDisplayProbe);
        SDL_Quit();
        return GAM_C_lExitDisplayProbe;
    }

    GAM_PC_g_hInstance = hInstance;
    strcpy(GAM_g_szCmdLine, p_szCmdLine);

    GAM_fn_vInitSystem();

    MMG_fn_vInit(1);

    GAM_PC_fn_vInitModulesWhenInitApplication();

    if ( GAM_fn_bCreateMainWindow(hInstance, iShowCmd) != 0 )
    {
        GAM_PC_fn_vClearAndFlipDevice();

        /* the screensaver stays off while SDL video is up */
        SDL_HideCursor();
        fn_uiEngineMainLoop();
        SDL_ShowCursor();

        GAM_PC_fn_ulStopEngineAndReleaseDisplay();
        iResult = 0;
    }
    else
    {
        iResult = gs_iStartupExitCode;
    }

    if ( gs_p_stSDLWindow != NULL )
    {
        SDL_DestroyWindow(gs_p_stSDLWindow);
    }
    SDL_Quit();
    return iResult;
}
