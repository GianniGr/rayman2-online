/*
 =======================================================================================
  Name        : GAM_errlog.c
  Description : The game's log file (SDL builds, docs/PLAN.md "Startup errors")

  Every SDL log message goes to SDL's own output as before and is appended to
  rayman2-<date>-<time>.log in the user's log folder (GAM/GAM_userdir.c: Windows
  Documents\\UbiSoft\\Rayman 2\\logs, Linux $XDG_STATE_HOME/UbiSoft/Rayman 2/logs,
  RAYMAN2_USER_DIR/logs under a launcher; without a user folder the game folder's logs
  folder), flushed line by line
  so a crash loses nothing written. One file per run, the newest C_lNbKeptLogs kept.
  Messages before the file opens (the game folder is not known yet) wait in memory.
  A crash (a fatal signal on Linux, an unhandled exception on Windows) writes a line
  starting with C_szCrashMarker, the fault and its address, to the log and to stderr
  before the game ends as it would have: the launcher still sees the crash. Below it the
  call stack, one "    at Module+0x..." line per frame (Linux, Windows x64).
  Report (ubi.ini CrashReport, on by default): after a crash the next start, and a start
  that failed right away, ask whether to open a GitHub issue with the details filled in
  (version, system, renderer, the failure, the log's last lines, the home folder as ~).
  The player reviews and sends it from their own account; nothing is sent by the game.
 =======================================================================================
 */
#ifdef USE_SDL

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(WIN32)
#include <windows.h>
#elif defined(LINUX)
#include <signal.h>
#include <unistd.h>
#include <dlfcn.h>        /* dladdr, REG_RIP: _GNU_SOURCE from the build (CMakeLists.txt) */
#include <execinfo.h>
#include <ucontext.h>
#endif /* WIN32 / LINUX */

#include "GAM/GAM_errlog.h"
#if defined(RAYMAN2_USER_FOLDER)
#include "GAM/GAM_userdir.h"
#endif /* RAYMAN2_USER_FOLDER */

#define C_lNbKeptLogs       5       /* user, 10.12.2026 */
#define C_lEarlySize        8192
#define C_lMaxLogPath       320
#define C_szLogFolder       "logs"
#define C_szLogPattern      "rayman2-*.log"
#define C_szCrashMarker     "CRASH: "
#define C_szStartupMarker   "startup: "
#define C_szIssueURL        "https://github.com/Torisutan/rayman2-pc-sdl/issues/new"
#define C_lMaxReportURL     8000    /* what browsers and GitHub take in an address */
#define C_lMaxReportLines   80

#if !defined(RAYMAN2_VERSION)
#define RAYMAN2_VERSION     "unknown"
#endif /* RAYMAN2_VERSION */

/* The crash handler would hide the sanitizer's own report */
#if defined(__SANITIZE_ADDRESS__)
#define GAM_M_NO_CRASH_HANDLER
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define GAM_M_NO_CRASH_HANDLER
#endif
#endif /* __SANITIZE_ADDRESS__ */

static SDL_LogOutputFunction gs_p_fn_vSDLOutput = NULL;
static void                 *gs_p_vSDLOutputData = NULL;
static SDL_IOStream         *gs_p_stLogFile = NULL;
static int                   gs_bLogOpenTried = 0;
static char                  gs_a_cEarly[C_lEarlySize];
static size_t                gs_ulEarlyLength = 0;
static char                  gs_szLogPath[C_lMaxLogPath + 32];
static char                  gs_szPreviousLog[C_lMaxLogPath + 32];
static int                   gs_bReportOn = 1;
static char                  gs_szRenderer[128] = "not read";
static char                  gs_szStartupFailure[512];

/*
 ----------------------------------------------------------------------------------------
  Description   : One line as SDL's output writes it, with the time since the start
 ----------------------------------------------------------------------------------------
 */
static const char *fn_szPriorityName(SDL_LogPriority ePriority)
{
    switch ( ePriority )
    {
        case SDL_LOG_PRIORITY_TRACE:    return "TRACE";
        case SDL_LOG_PRIORITY_VERBOSE:  return "VERBOSE";
        case SDL_LOG_PRIORITY_DEBUG:    return "DEBUG";
        case SDL_LOG_PRIORITY_INFO:     return "INFO";
        case SDL_LOG_PRIORITY_WARN:     return "WARN";
        case SDL_LOG_PRIORITY_ERROR:    return "ERROR";
        case SDL_LOG_PRIORITY_CRITICAL: return "CRITICAL";
        default:                        return "LOG";
    }
}

static void fn_vWriteLog(const char *szText, size_t ulLength)
{
    if ( gs_p_stLogFile != NULL )
    {
        SDL_WriteIO(gs_p_stLogFile, szText, ulLength);
        SDL_FlushIO(gs_p_stLogFile);
    }
    else if ( !gs_bLogOpenTried && gs_ulEarlyLength + ulLength <= sizeof(gs_a_cEarly) )
    {
        memcpy(gs_a_cEarly + gs_ulEarlyLength, szText, ulLength);
        gs_ulEarlyLength += ulLength;
    }
}

/* SDL calls it under its output lock: one message at a time */
static void SDLCALL fn_vLogOutput(void *p_vData, int iCategory, SDL_LogPriority ePriority, const char *szMessage)
{
    char   szLine[2048];
    char   szError[512];
    Uint64 ulTicks = SDL_GetTicks();
    int    iLength;

    (void)p_vData;
    if ( ePriority >= SDL_LOG_PRIORITY_ERROR && gs_szStartupFailure[0] == 0
      && strncmp(szMessage, C_szStartupMarker, strlen(C_szStartupMarker)) == 0 )
    {
        SDL_strlcpy(gs_szStartupFailure, szMessage + strlen(C_szStartupMarker), sizeof(gs_szStartupFailure));
    }
    /* the caller may read SDL's error again after logging it: the output keeps it */
    SDL_strlcpy(szError, SDL_GetError(), sizeof(szError));
    if ( gs_p_fn_vSDLOutput != NULL )
    {
        gs_p_fn_vSDLOutput(gs_p_vSDLOutputData, iCategory, ePriority, szMessage);
    }
    iLength = SDL_snprintf(szLine, sizeof(szLine), "%5u.%03u %s: %s\n", (unsigned)(ulTicks / 1000),
                           (unsigned)(ulTicks % 1000), fn_szPriorityName(ePriority), szMessage);
    if ( iLength >= 0 )
    {
        if ( iLength >= (int)sizeof(szLine) )
        {
            iLength = (int)sizeof(szLine) - 1;
            szLine[iLength - 1] = '\n';
        }
        fn_vWriteLog(szLine, (size_t)iLength);
    }
    if ( strcmp(szError, SDL_GetError()) != 0 )
    {
        SDL_SetError("%s", szError);
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The log output in place of SDL's, which it keeps calling (GAM_errlog.h)
 ----------------------------------------------------------------------------------------
 */
void GAM_fn_vInitLog(void)
{
    if ( gs_p_fn_vSDLOutput != NULL )
        return;
    SDL_GetLogOutputFunction(&gs_p_fn_vSDLOutput, &gs_p_vSDLOutputData);
    SDL_SetLogOutputFunction(fn_vLogOutput, NULL);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Old logs out, so that with the new one C_lNbKeptLogs stay. The names
                  hold the start time, so their order is their age.
 ----------------------------------------------------------------------------------------
 */
static int SDLCALL fn_iCompareNames(const void *p_vA, const void *p_vB)
{
    return strcmp(*(char *const *)p_vA, *(char *const *)p_vB);
}

static void fn_vRemoveOldLogs(const char *szFolder)
{
    char  szPath[C_lMaxLogPath];
    char **d_szNames;
    int   iNbNames = 0;
    int   i;

    d_szNames = SDL_GlobDirectory(szFolder, C_szLogPattern, 0, &iNbNames);
    if ( d_szNames == NULL )
        return;
    SDL_qsort(d_szNames, (size_t)iNbNames, sizeof(char *), fn_iCompareNames);
    /* the newest is the previous run's */
    if ( iNbNames > 0 )
    {
        SDL_snprintf(gs_szPreviousLog, sizeof(gs_szPreviousLog), "%s/%s", szFolder, d_szNames[iNbNames - 1]);
    }
    for ( i = 0 ; i < iNbNames - (C_lNbKeptLogs - 1) ; i++ )
    {
        SDL_snprintf(szPath, sizeof(szPath), "%s/%s", szFolder, d_szNames[i]);
        SDL_RemovePath(szPath);
    }
    SDL_free(d_szNames);
}

#if !defined(GAM_M_NO_CRASH_HANDLER) && (defined(WIN32) || defined(LINUX))
/*
 ----------------------------------------------------------------------------------------
  Description   : The crash line, built without the C library (a signal handler may call
                  only async-signal-safe functions): text and hexadecimal numbers
 ----------------------------------------------------------------------------------------
 */
static size_t fn_ulAppendText(char *szLine, size_t ulLength, const char *szText)
{
    while ( *szText != 0 && ulLength < 255 )
    {
        szLine[ulLength++] = *szText++;
    }
    return ulLength;
}

static size_t fn_ulAppendHex(char *szLine, size_t ulLength, unsigned long long ullValue, int iNbDigits)
{
    static const char a_cDigit[] = "0123456789abcdef";
    int i;

    ulLength = fn_ulAppendText(szLine, ulLength, "0x");
    for ( i = iNbDigits - 1 ; i >= 0 && ulLength < 255 ; i-- )
    {
        szLine[ulLength++] = a_cDigit[(ullValue >> (i * 4)) & 0xF];
    }
    return ulLength;
}
#endif /* !GAM_M_NO_CRASH_HANDLER && (WIN32 || LINUX) */

#if defined(GAM_M_NO_CRASH_HANDLER)
static void fn_vInstallCrashHandler(void)
{
}
#elif defined(WIN32)
static HANDLE gs_hCrashFile = NULL;

/* "<szWhat>Module.dll+0x...": the module holding the address and the offset in it, which
   its map gives (a driver DLL or the exe) */
static size_t fn_ulAppendModule(char *szLine, size_t ulLength, const char *szWhat, ULONG_PTR ulAddress)
{
    HMODULE     hModule = NULL;
    char        szPath[MAX_PATH];
    const char *szName;
    const char *szChar;

    if ( !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                             (LPCSTR)ulAddress, &hModule)
      || GetModuleFileNameA(hModule, szPath, sizeof(szPath)) == 0 )
    {
        return ulLength;
    }
    szPath[sizeof(szPath) - 1] = 0;
    szName = szPath;
    for ( szChar = szPath ; *szChar != 0 ; szChar++ )
    {
        if ( *szChar == '\\' || *szChar == '/' )
            szName = szChar + 1;
    }
    ulLength = fn_ulAppendText(szLine, ulLength, szWhat);
    ulLength = fn_ulAppendText(szLine, ulLength, szName);
    ulLength = fn_ulAppendText(szLine, ulLength, "+");
    return fn_ulAppendHex(szLine, ulLength, (unsigned long long)(ulAddress - (ULONG_PTR)hModule), 8);
}

/* One line to the log's handle and stderr */
static void fn_vWriteCrashLine(const char *szLine, size_t ulLength)
{
    DWORD ulWritten;

    if ( gs_hCrashFile != NULL )
    {
        WriteFile(gs_hCrashFile, szLine, (DWORD)ulLength, &ulWritten, NULL);
        FlushFileBuffers(gs_hCrashFile);
    }
    WriteFile(GetStdHandle(STD_ERROR_HANDLE), szLine, (DWORD)ulLength, &ulWritten, NULL);
}

#if defined(_M_X64)
#define C_lNbCrashFrames    24

/* "    at Module.dll+0x...", one line per frame from the fault up: unwound from the
   exception's context with the modules' unwind tables. A frame without an entry there (a
   leaf function, or no code at all, as after a call through a null pointer) returns with
   the address at the stack's top. */
static void fn_vWriteCrashStack(const CONTEXT *p_stFault)
{
    CONTEXT           stContext = *p_stFault;
    PRUNTIME_FUNCTION p_stFunction;
    ULONG64           ullImageBase;
    ULONG64           ullFrame;
    PVOID             p_vHandler;
    char              szLine[256];
    size_t            ulLength;
    int               i;

    __try
    {
        for ( i = 0 ; i < C_lNbCrashFrames ; i++ )
        {
            p_stFunction = RtlLookupFunctionEntry(stContext.Rip, &ullImageBase, NULL);
            if ( p_stFunction != NULL )
            {
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, ullImageBase, stContext.Rip, p_stFunction, &stContext,
                                 &p_vHandler, &ullFrame, NULL);
            }
            else
            {
                stContext.Rip = *(const ULONG64 *)stContext.Rsp;
                stContext.Rsp += 8;
            }
            if ( stContext.Rip == 0 )
                break;
            ulLength = fn_ulAppendText(szLine, 0, "    at ");
            ulLength = fn_ulAppendModule(szLine, ulLength, "", (ULONG_PTR)stContext.Rip);
            if ( ulLength == 7 )
            {
                ulLength = fn_ulAppendHex(szLine, ulLength, stContext.Rip, 16);
            }
            ulLength = fn_ulAppendText(szLine, ulLength, "\n");
            fn_vWriteCrashLine(szLine, ulLength);
        }
    }
    __except ( EXCEPTION_EXECUTE_HANDLER )
    {
        /* a stack that does not unwind: the frames written so far stay */
    }
}
#endif /* _M_X64 */

/* After the line the exception goes on as without the filter (the system ends the game) */
static LONG WINAPI fn_lCrashFilter(EXCEPTION_POINTERS *p_stException)
{
    char      szLine[256];
    size_t    ulLength = 0;
    size_t    ulModule;
    ULONG_PTR ulAddress = (ULONG_PTR)p_stException->ExceptionRecord->ExceptionAddress;
    ULONG_PTR ulStack = 0;

    ulLength = fn_ulAppendText(szLine, ulLength, C_szCrashMarker "exception ");
    ulLength = fn_ulAppendHex(szLine, ulLength, p_stException->ExceptionRecord->ExceptionCode, 8);
    ulLength = fn_ulAppendText(szLine, ulLength, " at ");
    ulLength = fn_ulAppendHex(szLine, ulLength, (unsigned long long)(ULONG_PTR)p_stException->ExceptionRecord->ExceptionAddress,
                              (int)(sizeof(void *) * 2));
    if ( p_stException->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION
      && p_stException->ExceptionRecord->NumberParameters >= 2 )
    {
        /* ExceptionInformation[0]: 0 read, 1 write, 8 execute (a jump to an address holding no code) */
        switch ( p_stException->ExceptionRecord->ExceptionInformation[0] )
        {
            case 0:  ulLength = fn_ulAppendText(szLine, ulLength, ", reading "); break;
            case 8:  ulLength = fn_ulAppendText(szLine, ulLength, ", executing "); break;
            default: ulLength = fn_ulAppendText(szLine, ulLength, ", writing "); break;
        }
        ulLength = fn_ulAppendHex(szLine, ulLength, (unsigned long long)p_stException->ExceptionRecord->ExceptionInformation[1],
                                  (int)(sizeof(void *) * 2));
    }
    ulModule = ulLength;
    ulLength = fn_ulAppendModule(szLine, ulLength, ", in ", ulAddress);
    /* a call through a null or stale pointer lands outside every module: right after the
       call the stack's top holds the return address, which names the caller */
#if defined(_M_X64)
    ulStack = (ULONG_PTR)p_stException->ContextRecord->Rsp;
#elif defined(_M_IX86)
    ulStack = (ULONG_PTR)p_stException->ContextRecord->Esp;
#endif /* _M_X64 / _M_IX86 */
    if ( ulLength == ulModule && ulStack != 0 )
    {
        ulLength = fn_ulAppendModule(szLine, ulLength, ", called from ", *(const ULONG_PTR *)ulStack);
    }
    /* the exe is loaded at a different address each run: the offset is what the map gives */
    ulLength = fn_ulAppendText(szLine, ulLength, ", exe at ");
    ulLength = fn_ulAppendHex(szLine, ulLength, (unsigned long long)(ULONG_PTR)GetModuleHandleA(NULL), (int)(sizeof(void *) * 2));
    ulLength = fn_ulAppendText(szLine, ulLength, "\n");
    fn_vWriteCrashLine(szLine, ulLength);
#if defined(_M_X64)
    fn_vWriteCrashStack(p_stException->ContextRecord);
#endif /* _M_X64 */
    return EXCEPTION_CONTINUE_SEARCH;
}

static void fn_vInstallCrashHandler(void)
{
    if ( gs_p_stLogFile != NULL )
    {
        gs_hCrashFile = (HANDLE)SDL_GetPointerProperty(SDL_GetIOProperties(gs_p_stLogFile),
                                                       SDL_PROP_IOSTREAM_WINDOWS_HANDLE_POINTER, NULL);
    }
    SetUnhandledExceptionFilter(fn_lCrashFilter);
}
#elif defined(LINUX)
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
    ulLength = fn_ulAppendText(szLine, ulLength, szWhat);
    ulLength = fn_ulAppendText(szLine, ulLength, szName);
    ulLength = fn_ulAppendText(szLine, ulLength, "+");
    return fn_ulAppendHex(szLine, ulLength, (unsigned long long)(ulAddress - (unsigned long)stInfo.dli_fbase), 8);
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
static void fn_vWriteCrashStack(unsigned long ulFaultPC)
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
            iFirst = i;
            break;
        }
    }
    if ( iFirst < 0 )
        return;
    for ( i = iFirst ; i < iNbFrames && i < iFirst + C_lNbCrashFrames ; i++ )
    {
        ulLength = fn_ulAppendText(szLine, 0, "    at ");
        ulLength = fn_ulAppendModule(szLine, ulLength, "", (unsigned long)a_p_vFrame[i]);
        if ( ulLength == 7 )
        {
            ulLength = fn_ulAppendHex(szLine, ulLength, (unsigned long long)(unsigned long)a_p_vFrame[i],
                                      (int)(sizeof(void *) * 2));
        }
        ulLength = fn_ulAppendText(szLine, ulLength, "\n");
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

    ulLength = fn_ulAppendText(szLine, ulLength, C_szCrashMarker);
    ulLength = fn_ulAppendText(szLine, ulLength, fn_szSignalName(iSignal));
    ulLength = fn_ulAppendText(szLine, ulLength, " at ");
    ulLength = fn_ulAppendHex(szLine, ulLength, (unsigned long long)(unsigned long)p_stInfo->si_addr,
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
        ulLength = fn_ulAppendText(szLine, ulLength, (lError & 0x10) ? ", executing" : (lError & 0x2) ? ", writing" : ", reading");
    }
    ulModule = ulLength;
    ulLength = fn_ulAppendModule(szLine, ulLength, ", in ", ulPC);
    /* a call through a null or stale pointer lands outside every module: right after the
       call the stack's top holds the return address, which names the caller */
    if ( ulLength == ulModule && ulStack != 0 )
    {
        ulLength = fn_ulAppendModule(szLine, ulLength, ", called from ", *(const unsigned long *)ulStack);
    }
    ulLength = fn_ulAppendText(szLine, ulLength, "\n");
    fn_vWriteCrashLine(szLine, ulLength);
    fn_vWriteCrashStack(ulPC);
    raise(iSignal);
}

static void fn_vInstallCrashHandler(void)
{
    static const int a_iSignal[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT };
    struct sigaction stAction;
    stack_t          stStack;
    size_t           i;
    void            *p_vFrame;

    /* backtrace's first call loads the unwinder (malloc, dlopen): done here, not in the handler */
    backtrace(&p_vFrame, 1);
    if ( gs_p_stLogFile != NULL )
    {
        gs_iCrashFile = (int)SDL_GetNumberProperty(SDL_GetIOProperties(gs_p_stLogFile),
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
#else
static void fn_vInstallCrashHandler(void)
{
}
#endif /* GAM_M_NO_CRASH_HANDLER / WIN32 / LINUX */

/*
 ----------------------------------------------------------------------------------------
  Description   : The report: a GitHub issue page with title and text filled in, opened
                  in the browser once the player says yes
 ----------------------------------------------------------------------------------------
 */
static size_t fn_ulEncodedLength(const char *szText)
{
    size_t ulLength = 0;

    for ( ; *szText != 0 ; szText++ )
    {
        ulLength += (SDL_isalnum((unsigned char)*szText) || SDL_strchr("-_.~", *szText) != NULL) ? 1 : 3;
    }
    return ulLength;
}

static void fn_vAppendEncoded(char *szURL, size_t ulSize, const char *szText)
{
    static const char a_cDigit[] = "0123456789ABCDEF";
    size_t ulLength = strlen(szURL);

    for ( ; *szText != 0 && ulLength + 4 < ulSize ; szText++ )
    {
        unsigned char ucChar = (unsigned char)*szText;

        if ( SDL_isalnum(ucChar) || SDL_strchr("-_.~", ucChar) != NULL )
        {
            szURL[ulLength++] = (char)ucChar;
        }
        else
        {
            szURL[ulLength++] = '%';
            szURL[ulLength++] = a_cDigit[ucChar >> 4];
            szURL[ulLength++] = a_cDigit[ucChar & 0xF];
        }
    }
    szURL[ulLength] = 0;
}

/* szText with the user's home folder written as ~ (paths hold the user name) */
static char *fn_szShortenHome(const char *szText)
{
    const char *szHome = SDL_GetUserFolder(SDL_FOLDER_HOME);
    char       *szOut;
    size_t      ulHome, ulOut = 0;

    szOut = (char *)SDL_malloc(strlen(szText) + 1);
    if ( szOut == NULL )
        return NULL;
    ulHome = (szHome != NULL) ? strlen(szHome) : 0;
    while ( ulHome > 1 && (szHome[ulHome - 1] == '/' || szHome[ulHome - 1] == '\\') )
        ulHome--;
    while ( *szText != 0 )
    {
        if ( ulHome > 1 && SDL_strncasecmp(szText, szHome, ulHome) == 0 )
        {
            szOut[ulOut++] = '~';
            szText += ulHome;
        }
        else
        {
            szOut[ulOut++] = *szText++;
        }
    }
    szOut[ulOut] = 0;
    return szOut;
}

static void fn_vOpenReport(const char *szWhat, const char *szFault, const char *szLogPath, const char *szLog)
{
    char       *szURL;
    char       *szShortLog;
    char       *szShortPath;
    char        szTitle[160];
    char        szHead[1024];
    const char *szTail;
    const char *szCut = "";
    size_t      ulFixed;
    int         iNbLines = 0;

    szShortLog = fn_szShortenHome(szLog);
    szShortPath = fn_szShortenHome(szLogPath);
    szURL = (char *)SDL_malloc(C_lMaxReportURL + 1);
    if ( szShortLog == NULL || szShortPath == NULL || szURL == NULL )
    {
        SDL_free(szShortLog);
        SDL_free(szShortPath);
        SDL_free(szURL);
        return;
    }
    SDL_snprintf(szTitle, sizeof(szTitle), "%s %s", szWhat, szFault);
    SDL_snprintf(szHead, sizeof(szHead),
                 "**What happened:** %s\n`%s`\n\n- Version: %s\n- System: %s, %d-bit\n- Renderer: %s\n\n"
                 "Log (`%s`), last lines:\n```text\n",
                 szWhat, szFault, RAYMAN2_VERSION, SDL_GetPlatform(), (int)(sizeof(void *) * 8), gs_szRenderer,
                 szShortPath);

    /* as many of the log's last lines as the address takes */
    ulFixed = strlen(C_szIssueURL) + 7 + fn_ulEncodedLength(szTitle) + 6 + fn_ulEncodedLength(szHead) + 120;
    szTail = szShortLog + strlen(szShortLog);
    while ( szTail > szShortLog && iNbLines < C_lMaxReportLines )
    {
        const char *szLine = szTail - 1;

        while ( szLine > szShortLog && szLine[-1] != '\n' )
            szLine--;
        if ( ulFixed + fn_ulEncodedLength(szLine) > C_lMaxReportURL )
        {
            szCut = "(cut: please attach the whole log file named above)\n";
            break;
        }
        szTail = szLine;
        iNbLines++;
    }
    if ( szTail > szShortLog && szCut[0] == 0 )
        szCut = "(earlier lines: in the log file named above)\n";

    SDL_snprintf(szURL, C_lMaxReportURL + 1, "%s?title=", C_szIssueURL);
    fn_vAppendEncoded(szURL, C_lMaxReportURL + 1, szTitle);
    SDL_strlcat(szURL, "&body=", C_lMaxReportURL + 1);
    fn_vAppendEncoded(szURL, C_lMaxReportURL + 1, szHead);
    fn_vAppendEncoded(szURL, C_lMaxReportURL + 1, szCut);
    fn_vAppendEncoded(szURL, C_lMaxReportURL + 1, szTail);
    fn_vAppendEncoded(szURL, C_lMaxReportURL + 1, "```\n");
    if ( !SDL_OpenURL(szURL) )
    {
        SDL_Log("report: no browser: %s", SDL_GetError());
    }
    SDL_free(szShortLog);
    SDL_free(szShortPath);
    SDL_free(szURL);
}

/* Asks first; the log file's text goes in the report */
static void fn_vOfferReport(const char *szWhat, const char *szFault, const char *szLogPath)
{
    static const SDL_MessageBoxButtonData a_stButton[] = {
        { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Report on GitHub" },
        { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "No" },
    };
    SDL_MessageBoxData stBox;
    char  szMessage[1024];
    char *szShortPath;
    char *szLog;
    int   iButton = 0;

    szShortPath = fn_szShortenHome(szLogPath);
    SDL_snprintf(szMessage, sizeof(szMessage),
                 "%s\n%s\n\nReport this on GitHub? Your browser opens the project's new-issue page with "
                 "the details and the log's last lines filled in; you review it and send it from your "
                 "own GitHub account. Nothing is sent without that.\n\nLog: %s\n"
                 "(CrashReport = 0 in ubi.ini turns this question off.)",
                 szWhat, szFault, szShortPath != NULL ? szShortPath : szLogPath);
    SDL_free(szShortPath);
    SDL_zero(stBox);
    stBox.flags = SDL_MESSAGEBOX_INFORMATION;
    stBox.title = "Rayman 2";
    stBox.message = szMessage;
    stBox.numbuttons = (int)SDL_arraysize(a_stButton);
    stBox.buttons = a_stButton;
    if ( !SDL_ShowMessageBox(&stBox, &iButton) || iButton != 1 )
        return;
    szLog = (char *)SDL_LoadFile(szLogPath, NULL);
    fn_vOpenReport(szWhat, szFault, szLogPath, szLog != NULL ? szLog : "");
    SDL_free(szLog);
}

/* A start that failed (a startup line was logged): asked as the game ends */
static void fn_vReportAtExit(void)
{
    if ( gs_bReportOn && gs_szStartupFailure[0] != 0 && gs_szLogPath[0] != 0 )
    {
        fn_vOfferReport("Rayman 2 did not start.", gs_szStartupFailure, gs_szLogPath);
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The report's settings, once ubi.ini is read (GAM_errlog.h)
 ----------------------------------------------------------------------------------------
 */
void GAM_fn_vSetReport(int bOn, const char *szRenderer)
{
    gs_bReportOn = bOn;
    SDL_strlcpy(gs_szRenderer, szRenderer, sizeof(gs_szRenderer));
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The previous run crashed (its log holds the crash line): ask whether to
                  report it (GAM_errlog.h)
 ----------------------------------------------------------------------------------------
 */
void GAM_fn_vOfferCrashReport(void)
{
    char       *szLog;
    const char *szCrash;
    char        szFault[256];
    size_t      ulLength;

    if ( !gs_bReportOn || gs_szPreviousLog[0] == 0 )
        return;
    szLog = (char *)SDL_LoadFile(gs_szPreviousLog, NULL);
    if ( szLog == NULL )
        return;
    szCrash = strstr(szLog, "\n" C_szCrashMarker);
    if ( szCrash != NULL )
    {
        szCrash += 1 + strlen(C_szCrashMarker);
        ulLength = strcspn(szCrash, "\r\n");
        if ( ulLength >= sizeof(szFault) )
            ulLength = sizeof(szFault) - 1;
        memcpy(szFault, szCrash, ulLength);
        szFault[ulLength] = 0;
        SDL_Log("report: the previous run crashed (%s)", szFault);
        fn_vOfferReport("Rayman 2 crashed.", szFault, gs_szPreviousLog);
    }
    SDL_free(szLog);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : This run's log file, once the game folder is known (GAM_errlog.h)
 ----------------------------------------------------------------------------------------
 */
void GAM_fn_vOpenLog(void)
{
    char       szFolder[C_lMaxLogPath];
    char       szPath[C_lMaxLogPath + 32];
    char       szHead[256];
    time_t     xNow;
    struct tm *p_stNow;
    int        iLength;
    char       cLetter;

    if ( gs_bLogOpenTried )
        return;
#if defined(RAYMAN2_USER_FOLDER)
    SDL_strlcpy(szFolder, GAM_fn_szGetUserFolder(GAM_C_lUserLog), sizeof(szFolder));
#else
    SDL_snprintf(szFolder, sizeof(szFolder), "./%s", C_szLogFolder);
#endif /* RAYMAN2_USER_FOLDER */
    xNow = time(NULL);
    p_stNow = localtime(&xNow);
    if ( SDL_CreateDirectory(szFolder) && p_stNow != NULL )
    {
        fn_vRemoveOldLogs(szFolder);
        iLength = SDL_snprintf(szPath, sizeof(szPath), "%s/rayman2-", szFolder);
        iLength += (int)strftime(szPath + iLength, sizeof(szPath) - (size_t)iLength, "%Y%m%d-%H%M%S", p_stNow);
        /* a run started in the same second gets a letter: "...07b.log" sorts after "...07.log" */
        for ( cLetter = 'a' ; cLetter <= 'z' ; cLetter++ )
        {
            if ( cLetter == 'a' )
                SDL_snprintf(szPath + iLength, sizeof(szPath) - (size_t)iLength, ".log");
            else
                SDL_snprintf(szPath + iLength, sizeof(szPath) - (size_t)iLength, "%c.log", cLetter);
            if ( !SDL_GetPathInfo(szPath, NULL) )
                break;
        }
        gs_p_stLogFile = SDL_IOFromFile(szPath, "ab");
        if ( gs_p_stLogFile != NULL )
        {
            SDL_strlcpy(gs_szLogPath, szPath, sizeof(gs_szLogPath));
            atexit(fn_vReportAtExit);
        }
    }
    gs_bLogOpenTried = 1;
    fn_vInstallCrashHandler();
    if ( gs_p_stLogFile == NULL )
    {
        SDL_Log("No log file in %s: %s", szFolder, SDL_GetError());
        return;
    }
    iLength = SDL_snprintf(szHead, sizeof(szHead), "Rayman 2 (rayman2-pc-sdl %s), %s, %d-bit, ",
                           RAYMAN2_VERSION, SDL_GetPlatform(), (int)(sizeof(void *) * 8));
    if ( iLength > 0 && iLength < (int)sizeof(szHead) )
    {
        iLength += (int)strftime(szHead + iLength, sizeof(szHead) - (size_t)iLength, "%Y-%m-%d %H:%M:%S\n", p_stNow);
        fn_vWriteLog(szHead, (size_t)iLength);
    }
    fn_vWriteLog(gs_a_cEarly, gs_ulEarlyLength);
    gs_ulEarlyLength = 0;
}

#endif /* USE_SDL */
