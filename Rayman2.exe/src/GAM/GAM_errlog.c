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
  starting with GAM_C_szCrashMarker, the fault and its address, to the log and to stderr
  before the game ends as it would have: the launcher still sees the crash. Below it the
  call stack, one "    at Module+0x..." line per frame (Linux, Windows x64). A fatal error
  of the engine (ERM/sdl_erm.c), which ends the game itself, writes the same.
  Report (ubi.ini CrashReport, on by default): after a crash the next start, and a start
  that failed right away, ask whether to open a GitHub issue with the details filled in
  (version, system, renderer, the failure, the log's last lines, the home folder as ~).
  The player reviews and sends it from their own account; nothing is sent by the game.
 =======================================================================================
 */

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "GAM/GAM_errlog.h"
#include "GAM/GAM_system.h"
#include "GAM/GAM_userdir.h"

#define C_lNbKeptLogs       5       /* user, 10.12.2026 */
#define C_lEarlySize        8192
#define C_lMaxLogPath       320
#define C_szLogPattern      "rayman2-*.log"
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
        SDL_WriteIO(gs_p_stLogFile, szText, ulLength);     /* the system has it: a crash of the game loses nothing */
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
        /* FIX(BUGS.md#61) onto the disk only an error: the frame waits for it (6 ms on an SSD) */
        if ( ePriority >= SDL_LOG_PRIORITY_ERROR && gs_p_stLogFile != NULL )
        {
            SDL_FlushIO(gs_p_stLogFile);
        }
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

/*
 ----------------------------------------------------------------------------------------
  Description   : The crash line, built without the C library (a signal handler may call
                  only async-signal-safe functions): text and hexadecimal numbers
 ----------------------------------------------------------------------------------------
 */
size_t GAM_fn_ulAppendText(char *szLine, size_t ulLength, const char *szText)
{
    while ( *szText != 0 && ulLength < 255 )
    {
        szLine[ulLength++] = *szText++;
    }
    return ulLength;
}

size_t GAM_fn_ulAppendHex(char *szLine, size_t ulLength, unsigned long long ullValue, int iNbDigits)
{
    static const char a_cDigit[] = "0123456789abcdef";
    int i;

    ulLength = GAM_fn_ulAppendText(szLine, ulLength, "0x");
    for ( i = iNbDigits - 1 ; i >= 0 && ulLength < 255 ; i-- )
    {
        szLine[ulLength++] = a_cDigit[(ullValue >> (i * 4)) & 0xF];
    }
    return ulLength;
}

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
  Description   : A fatal error of the engine, before it ends the game: the crash line and
                  the call stack from the caller up (GAM_errlog.h)
 ----------------------------------------------------------------------------------------
 */
void GAM_fn_vLogFatalError(const char *szError)
{
    char szLine[256];

    SDL_snprintf(szLine, sizeof(szLine), GAM_C_szCrashMarker "%s\n", szError);
    fn_vWriteLog(szLine, strlen(szLine));
    fputs(szLine, stderr);
    fflush(stderr);
    GAM_fn_vWriteCallStack();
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
    szCrash = strstr(szLog, "\n" GAM_C_szCrashMarker);
    if ( szCrash != NULL )
    {
        szCrash += 1 + strlen(GAM_C_szCrashMarker);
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
    SDL_strlcpy(szFolder, GAM_fn_szGetUserFolder(GAM_C_lUserLog), sizeof(szFolder));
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
            /* where SDL writes through stdio (not on Windows): no buffer of the game's own */
            FILE *p_stFile = (FILE *)SDL_GetPointerProperty(SDL_GetIOProperties(gs_p_stLogFile),
                                                            SDL_PROP_IOSTREAM_STDIO_FILE_POINTER, NULL);

            if ( p_stFile != NULL )
            {
                setvbuf(p_stFile, NULL, _IONBF, 0);
            }
            SDL_strlcpy(gs_szLogPath, szPath, sizeof(gs_szLogPath));
            atexit(fn_vReportAtExit);
        }
    }
    gs_bLogOpenTried = 1;
#if !defined(GAM_M_NO_CRASH_HANDLER)
    GAM_fn_vInstallCrashHandler(gs_p_stLogFile);
#endif /* GAM_M_NO_CRASH_HANDLER */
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
