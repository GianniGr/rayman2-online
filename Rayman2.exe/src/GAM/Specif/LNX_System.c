/*
 =======================================================================================
  Name        : LNX_System.c
  Description : What the game needs from Linux (GAM/GAM_system.h)
 =======================================================================================
 */

#include <SDL3/SDL.h>

#include <signal.h>
#include <unistd.h>
#include <utime.h>
#include <dlfcn.h>        /* dladdr, REG_RIP: _GNU_SOURCE from the build (CMakeLists.txt) */
#include <execinfo.h>
#include <ucontext.h>
#include <sys/stat.h>
#include "cpa_std.h"
#include "GAM/GAM_errlog.h"
#include "GAM/GAM_system.h"

#define C_szUserSubFolder   "/UbiSoft/Rayman 2"

const char GAM_g_szLogSubFolder[] = "/logs";
const char GAM_g_szGameDirHelp[] =
    "Rayman 2 needs the data of your own copy of the game (GOG).\n\n"
    "Start it again and choose the installed game folder (it holds the Data folder), "
    "or set it up in a terminal:\n"
    "  rayman2-pc-sdl --setup /path/to/your/Rayman2/folder\n"
    "  rayman2-pc-sdl --setup /path/to/setup_rayman_2_*.exe   (GOG installer, needs innoextract)";

/*
 ----------------------------------------------------------------------------------------
  Description   : szFolder (UTF-8) becomes the working directory; 0 on success
 ----------------------------------------------------------------------------------------
 */
int GAM_fn_iChangeDir(const char *szFolder)
{
    return chdir(szFolder);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : szPath = the file that records the game folder (UTF-8); 0 when the
                  system gives no folder for it
 ----------------------------------------------------------------------------------------
 */
int GAM_fn_bGetGameDirRecord(char *szPath, size_t ulSize)
{
    const char *szConfig = SDL_getenv("XDG_CONFIG_HOME");
    const char *szHome   = SDL_getenv("HOME");

    if ( szConfig != NULL && szConfig[0] == '/' )
        SDL_snprintf(szPath, ulSize, "%s/%s/%s", szConfig, GAM_C_szGameDirApp, GAM_C_szGameDirRecord);
    else if ( szHome != NULL && szHome[0] != 0 )
        SDL_snprintf(szPath, ulSize, "%s/.config/%s/%s", szHome, GAM_C_szGameDirApp, GAM_C_szGameDirRecord);
    else
        return 0;
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : An XDG base directory: the variable when it holds an absolute path,
                  else $HOME followed by szDefault. 0 when there is neither.
 ----------------------------------------------------------------------------------------
 */
static int fn_bGetXdgFolder(const char *szVariable, const char *szDefault, char *szFolder)
{
    const char *szValue = getenv(szVariable);

    if ( szValue != NULL && szValue[0] == '/' )
    {
        snprintf(szFolder, GAM_C_lMaxUserFolder, "%s%s", szValue, C_szUserSubFolder);
        return 1;
    }
    szValue = getenv("HOME");
    if ( szValue == NULL || szValue[0] != '/' )
        return 0;
    snprintf(szFolder, GAM_C_lMaxUserFolder, "%s/%s%s", szValue, szDefault, C_szUserSubFolder);
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The system's folders for ubi.ini, the options, the saves and the logs;
                  0 when it gives none
 ----------------------------------------------------------------------------------------
 */
int GAM_fn_bGetUserFolders(char a_szFolder[][GAM_C_lMaxUserFolder])
{
    if ( !fn_bGetXdgFolder("XDG_CONFIG_HOME", ".config", a_szFolder[GAM_C_lUserIni])
      || !fn_bGetXdgFolder("XDG_DATA_HOME", ".local/share", a_szFolder[GAM_C_lUserSave])
      || !fn_bGetXdgFolder("XDG_STATE_HOME", ".local/state", a_szFolder[GAM_C_lUserLog]) )
        return 0;
    strcpy(a_szFolder[GAM_C_lUserOptions], a_szFolder[GAM_C_lUserIni]);
    strncat(a_szFolder[GAM_C_lUserLog], GAM_g_szLogSubFolder,
            GAM_C_lMaxUserFolder - 1 - strlen(a_szFolder[GAM_C_lUserLog]));
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The folder szTo takes the write time of the folder szFrom (system
                  paths). The save code dates a slot without General.sav by its folder
                  (GAM_PC_fn_lCompareSaveSlotDates).
 ----------------------------------------------------------------------------------------
 */
void GAM_fn_vCopyFolderTime(const char *szFrom, const char *szTo)
{
    struct stat    stFrom;
    struct utimbuf stTimes;

    if ( stat(szFrom, &stFrom) != 0 )
        return;
    stTimes.actime = stFrom.st_atime;
    stTimes.modtime = stFrom.st_mtime;
    utime(szTo, &stTimes);
}

/* No Win32 window: the engine and its renderers get SDL's window as their HWND, which the types
   header declares (as the original's console headers do) */
HANDLE GAM_fn_hGetHandleOfWindow(SDL_Window *p_stWindow)
{
    return (HANDLE)p_stWindow;
}

SDL_Window *GAM_fn_p_stGetWindowOfHandle(HWND hWnd)
{
    return (SDL_Window *)hWnd;
}

/* a second game is not refused */
int GAM_fn_bIsSecondGame(void)
{
    return 0;
}

/* the files the menus open are Windows programs */
void GAM_fn_vShellExecute(const char *szFile)
{
    (void)szFile;
}

/* milliseconds since SDL's start */
unsigned long GetTickCount(void)
{
    return (unsigned long)SDL_GetTicks();
}

void GAM_fn_vInitSystem(void)
{
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The crash handler: the crash line and the call stack in the log
 ----------------------------------------------------------------------------------------
 */
#define C_lCrashStackSize   65536

static int  gs_iCrashFile = -1;
static char gs_a_cCrashStack[C_lCrashStackSize];   /* a stack overflow leaves none */

static const char *fn_szSignalName(int iSignal)
{
    switch ( iSignal )
    {
        case SIGSEGV: return "SIGSEGV";
        case SIGBUS:  return "SIGBUS";
        case SIGFPE:  return "SIGFPE";
        case SIGILL:  return "SIGILL";
        case SIGABRT: return "SIGABRT";
        default:      return "signal";
    }
}

/* "<szWhat>Module+0x...": the shared object holding the address (the game, a driver
   module, a system library) and the offset in it, which addr2line -e Module takes. dladdr
   is not on the async-signal-safe list; it only reads the loaded objects' list, which a
   crash in the game itself leaves intact. */
static size_t fn_ulAppendModule(char *szLine, size_t ulLength, const char *szWhat, unsigned long ulAddress)
{
    Dl_info     stInfo;
    const char *szName;
    const char *szChar;

    if ( ulAddress == 0 || dladdr((void *)ulAddress, &stInfo) == 0 || stInfo.dli_fname == NULL )
    {
        return ulLength;
    }
    szName = stInfo.dli_fname;
    for ( szChar = stInfo.dli_fname ; *szChar != 0 ; szChar++ )
    {
        if ( *szChar == '/' )
            szName = szChar + 1;
    }
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, szWhat);
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, szName);
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, "+");
    return GAM_fn_ulAppendHex(szLine, ulLength, (unsigned long long)(ulAddress - (unsigned long)stInfo.dli_fbase), 8);
}

/* One line to the log's descriptor and stderr */
static void fn_vWriteCrashLine(const char *szLine, size_t ulLength)
{
    ssize_t lIgnored;

    if ( gs_iCrashFile >= 0 )
    {
        lIgnored = write(gs_iCrashFile, szLine, ulLength);
    }
    lIgnored = write(2, szLine, ulLength);
    (void)lIgnored;
}

#define C_lNbCrashFrames    24

/* "    at Module+0x...", one line per frame from the fault up (the unwind tables, through
   the signal frame); the handler's own frames before the fault are left out. A fault with
   no code at its address (a call through a null pointer) unwinds no further than the
   signal frame: no lines, the crash line names the caller. */
static void fn_vWriteCrashStack(unsigned long ulFaultPC, int iNbSkipped)
{
    void   *a_p_vFrame[C_lNbCrashFrames + 8];
    char    szLine[256];
    size_t  ulLength;
    int     iNbFrames;
    int     iFirst = -1;
    int     i;

    iNbFrames = backtrace(a_p_vFrame, C_lNbCrashFrames + 8);
    for ( i = 0 ; i < iNbFrames ; i++ )
    {
        if ( (unsigned long)a_p_vFrame[i] == ulFaultPC )
        {
            iFirst = i + iNbSkipped;
            break;
        }
    }
    if ( iFirst < 0 )
        return;
    for ( i = iFirst ; i < iNbFrames && i < iFirst + C_lNbCrashFrames ; i++ )
    {
        ulLength = GAM_fn_ulAppendText(szLine, 0, "    at ");
        ulLength = fn_ulAppendModule(szLine, ulLength, "", (unsigned long)a_p_vFrame[i]);
        if ( ulLength == 7 )
        {
            ulLength = GAM_fn_ulAppendHex(szLine, ulLength, (unsigned long long)(unsigned long)a_p_vFrame[i],
                                      (int)(sizeof(void *) * 2));
        }
        ulLength = GAM_fn_ulAppendText(szLine, ulLength, "\n");
        fn_vWriteCrashLine(szLine, ulLength);
    }
}

/* SA_RESETHAND gave the signal its default action back: raised again, it ends the game
   with the signal's own code */
static void fn_vCrashHandler(int iSignal, siginfo_t *p_stInfo, void *p_vContext)
{
    char          szLine[256];
    size_t        ulLength = 0;
    size_t        ulModule;
    unsigned long ulPC = 0;
    unsigned long ulStack = 0;
    long          lError = -1;

    ulLength = GAM_fn_ulAppendText(szLine, ulLength, GAM_C_szCrashMarker);
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, fn_szSignalName(iSignal));
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, " at ");
    ulLength = GAM_fn_ulAppendHex(szLine, ulLength, (unsigned long long)(unsigned long)p_stInfo->si_addr,
                              (int)(sizeof(void *) * 2));
#if defined(__x86_64__)
    ulPC = (unsigned long)((ucontext_t *)p_vContext)->uc_mcontext.gregs[REG_RIP];
    ulStack = (unsigned long)((ucontext_t *)p_vContext)->uc_mcontext.gregs[REG_RSP];
    lError = (long)((ucontext_t *)p_vContext)->uc_mcontext.gregs[REG_ERR];
#elif defined(__i386__)
    ulPC = (unsigned long)((ucontext_t *)p_vContext)->uc_mcontext.gregs[REG_EIP];
    ulStack = (unsigned long)((ucontext_t *)p_vContext)->uc_mcontext.gregs[REG_ESP];
    lError = (long)((ucontext_t *)p_vContext)->uc_mcontext.gregs[REG_ERR];
#endif /* __x86_64__ / __i386__ */
    /* the page fault's error code: bit 4 an instruction fetch (a jump to an address holding
       no code), bit 1 a write; a signal sent by a process (kill) has none */
    if ( iSignal == SIGSEGV && p_stInfo->si_code > 0 && lError >= 0 )
    {
        ulLength = GAM_fn_ulAppendText(szLine, ulLength, (lError & 0x10) ? ", executing" : (lError & 0x2) ? ", writing" : ", reading");
    }
    ulModule = ulLength;
    ulLength = fn_ulAppendModule(szLine, ulLength, ", in ", ulPC);
    /* a call through a null or stale pointer lands outside every module: right after the
       call the stack's top holds the return address, which names the caller */
    if ( ulLength == ulModule && ulStack != 0 )
    {
        ulLength = fn_ulAppendModule(szLine, ulLength, ", called from ", *(const unsigned long *)ulStack);
    }
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, "\n");
    fn_vWriteCrashLine(szLine, ulLength);
    fn_vWriteCrashStack(ulPC, 0);
    raise(iSignal);
}

void GAM_fn_vInstallCrashHandler(SDL_IOStream *p_stLogFile)
{
    static const int a_iSignal[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT };
    struct sigaction stAction;
    stack_t          stStack;
    size_t           i;
    void            *p_vFrame;

    /* backtrace's first call loads the unwinder (malloc, dlopen): done here, not in the handler */
    backtrace(&p_vFrame, 1);
    if ( p_stLogFile != NULL )
    {
        gs_iCrashFile = (int)SDL_GetNumberProperty(SDL_GetIOProperties(p_stLogFile),
                                                   SDL_PROP_IOSTREAM_FILE_DESCRIPTOR_NUMBER, -1);
    }
    stStack.ss_sp = gs_a_cCrashStack;
    stStack.ss_size = sizeof(gs_a_cCrashStack);
    stStack.ss_flags = 0;
    sigaltstack(&stStack, NULL);
    memset(&stAction, 0, sizeof(stAction));
    stAction.sa_sigaction = fn_vCrashHandler;
    stAction.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
    sigemptyset(&stAction.sa_mask);
    for ( i = 0 ; i < sizeof(a_iSignal) / sizeof(a_iSignal[0]) ; i++ )
    {
        sigaction(a_iSignal[i], &stAction, NULL);
    }
}

/* the frames from the caller of the function that called this one */
__attribute__((noinline)) void GAM_fn_vWriteCallStack(void)
{
    fn_vWriteCrashStack((unsigned long)__builtin_return_address(0), 1);
}

extern int __stdcall GAM_PC_fn_WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *p_szCmdLine, int iShowCmd);

int main(int argc, char *argv[])
{
    static char szCmdLine[260];
    int         i;

    szCmdLine[0] = '\0';
    for ( i = 1 ; i < argc ; i++ )
    {
        if ( strlen(szCmdLine) + strlen(argv[i]) + 2 > sizeof(szCmdLine) )
            break;
        if ( i > 1 )
            strcat(szCmdLine, " ");
        strcat(szCmdLine, argv[i]);
    }
    return GAM_PC_fn_WinMain(NULL, NULL, szCmdLine, 1);
}
