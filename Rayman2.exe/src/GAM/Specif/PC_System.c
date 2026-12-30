/*
 =======================================================================================
  Name        : PC_System.c
  Description : What the game needs from Windows (GAM/GAM_system.h)
 =======================================================================================
 */

#include <SDL3/SDL.h>

#include <wchar.h>
#include "cpa_std.h"
#include <shellapi.h>
#include "GAM/GAM_errlog.h"
#include "GAM/GAM_system.h"

#define C_szUserSubFolder   "UbiSoft\\Rayman 2"

const char GAM_g_szLogSubFolder[] = "\\logs";
const char GAM_g_szGameDirHelp[] =
    "Rayman 2 needs the data of your own copy of the game (GOG).\n\n"
    "Start it again and choose the installed game folder (it holds the Data folder), "
    "or copy Rayman2.exe, SDL3.dll and the DLL folder into that folder.";

/*
 ----------------------------------------------------------------------------------------
  Description   : szFolder (UTF-8) becomes the working directory; 0 on success
 ----------------------------------------------------------------------------------------
 */
int GAM_fn_iChangeDir(const char *szFolder)
{
    /* the ANSI _chdir cannot take every name a UTF-8 path holds */
    wchar_t *wszFolder = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", szFolder, SDL_strlen(szFolder) + 1);
    int      iResult   = wszFolder != NULL ? _wchdir(wszFolder) : -1;

    SDL_free(wszFolder);
    return iResult;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : szPath = the file that records the game folder (UTF-8); 0 when the
                  system gives no folder for it
 ----------------------------------------------------------------------------------------
 */
int GAM_fn_bGetGameDirRecord(char *szPath, size_t ulSize)
{
    char *szPref = SDL_GetPrefPath(NULL, GAM_C_szGameDirApp);

    if ( szPref == NULL )
        return 0;
    SDL_snprintf(szPath, ulSize, "%s%s", szPref, GAM_C_szGameDirRecord);
    SDL_free(szPref);
    for ( ; *szPath != 0 ; szPath++ )
    {
        if ( *szPath == '\\' )
            *szPath = '/';
    }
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
    const char *szDocuments = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);

    if ( szDocuments == NULL )
        return 0;
    snprintf(a_szFolder[GAM_C_lUserIni], GAM_C_lMaxUserFolder, "%s%s", szDocuments, C_szUserSubFolder);
    strcpy(a_szFolder[GAM_C_lUserOptions], a_szFolder[GAM_C_lUserIni]);
    strcpy(a_szFolder[GAM_C_lUserSave], a_szFolder[GAM_C_lUserIni]);
    snprintf(a_szFolder[GAM_C_lUserLog], GAM_C_lMaxUserFolder, "%s%s", a_szFolder[GAM_C_lUserIni], GAM_g_szLogSubFolder);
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
    FILETIME stWrite;
    HANDLE   hFrom;
    HANDLE   hTo;

    /* folders open only with FILE_FLAG_BACKUP_SEMANTICS */
    hFrom = CreateFileA(szFrom, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if ( hFrom == INVALID_HANDLE_VALUE )
        return;
    hTo = CreateFileA(szTo, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                      OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if ( hTo != INVALID_HANDLE_VALUE )
    {
        if ( GetFileTime(hFrom, NULL, NULL, &stWrite) )
            SetFileTime(hTo, NULL, NULL, &stWrite);
        CloseHandle(hTo);
    }
    CloseHandle(hFrom);
}

HANDLE GAM_fn_hGetHandleOfWindow(SDL_Window *p_stWindow)
{
    return (HANDLE)SDL_GetPointerProperty(SDL_GetWindowProperties(p_stWindow),
                                          SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

SDL_Window *GAM_fn_p_stGetWindowOfHandle(HWND hWnd)
{
    SDL_Window **d_p_stWindows;
    SDL_Window *p_stFound = NULL;
    int iNbWindows = 0;
    int i;

    d_p_stWindows = SDL_GetWindows(&iNbWindows);
    if ( d_p_stWindows == NULL )
    {
        return NULL;
    }
    for ( i = 0 ; i < iNbWindows ; i++ )
    {
        if ( SDL_GetPointerProperty(SDL_GetWindowProperties(d_p_stWindows[i]),
                                    SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL) == (void *)hWnd )
        {
            p_stFound = d_p_stWindows[i];
            break;
        }
    }
    SDL_free(d_p_stWindows);
    return p_stFound;
}

int GAM_fn_bIsSecondGame(void)
{
    CreateMutexA(NULL, TRUE, "RAYMAN2EXE");
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

void GAM_fn_vShellExecute(const char *szFile)
{
    ShellExecuteA(NULL, NULL, szFile, NULL, NULL, 0);
}

void GAM_fn_vInitSystem(void)
{
    SetErrorMode(SEM_FAILCRITICALERRORS);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The crash handler: the crash line and the call stack in the log
 ----------------------------------------------------------------------------------------
 */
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
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, szWhat);
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, szName);
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, "+");
    return GAM_fn_ulAppendHex(szLine, ulLength, (unsigned long long)(ulAddress - (ULONG_PTR)hModule), 8);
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
static void fn_vWriteCrashStack(const CONTEXT *p_stFault, int iNbSkipped)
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
            if ( i < iNbSkipped )
                continue;
            ulLength = GAM_fn_ulAppendText(szLine, 0, "    at ");
            ulLength = fn_ulAppendModule(szLine, ulLength, "", (ULONG_PTR)stContext.Rip);
            if ( ulLength == 7 )
            {
                ulLength = GAM_fn_ulAppendHex(szLine, ulLength, stContext.Rip, 16);
            }
            ulLength = GAM_fn_ulAppendText(szLine, ulLength, "\n");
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

    ulLength = GAM_fn_ulAppendText(szLine, ulLength, GAM_C_szCrashMarker "exception ");
    ulLength = GAM_fn_ulAppendHex(szLine, ulLength, p_stException->ExceptionRecord->ExceptionCode, 8);
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, " at ");
    ulLength = GAM_fn_ulAppendHex(szLine, ulLength, (unsigned long long)(ULONG_PTR)p_stException->ExceptionRecord->ExceptionAddress,
                              (int)(sizeof(void *) * 2));
    if ( p_stException->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION
      && p_stException->ExceptionRecord->NumberParameters >= 2 )
    {
        /* ExceptionInformation[0]: 0 read, 1 write, 8 execute (a jump to an address holding no code) */
        switch ( p_stException->ExceptionRecord->ExceptionInformation[0] )
        {
            case 0:  ulLength = GAM_fn_ulAppendText(szLine, ulLength, ", reading "); break;
            case 8:  ulLength = GAM_fn_ulAppendText(szLine, ulLength, ", executing "); break;
            default: ulLength = GAM_fn_ulAppendText(szLine, ulLength, ", writing "); break;
        }
        ulLength = GAM_fn_ulAppendHex(szLine, ulLength, (unsigned long long)p_stException->ExceptionRecord->ExceptionInformation[1],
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
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, ", exe at ");
    ulLength = GAM_fn_ulAppendHex(szLine, ulLength, (unsigned long long)(ULONG_PTR)GetModuleHandleA(NULL), (int)(sizeof(void *) * 2));
    ulLength = GAM_fn_ulAppendText(szLine, ulLength, "\n");
    fn_vWriteCrashLine(szLine, ulLength);
#if defined(_M_X64)
    fn_vWriteCrashStack(p_stException->ContextRecord, 0);
#endif /* _M_X64 */
    return EXCEPTION_CONTINUE_SEARCH;
}

void GAM_fn_vInstallCrashHandler(SDL_IOStream *p_stLogFile)
{
    if ( p_stLogFile != NULL )
    {
        gs_hCrashFile = (HANDLE)SDL_GetPointerProperty(SDL_GetIOProperties(p_stLogFile),
                                                       SDL_PROP_IOSTREAM_WINDOWS_HANDLE_POINTER, NULL);
    }
    SetUnhandledExceptionFilter(fn_lCrashFilter);
}

/* the frames from the caller of the function that called this one */
void GAM_fn_vWriteCallStack(void)
{
#if defined(_M_X64)
    CONTEXT stContext;

    RtlCaptureContext(&stContext);
    fn_vWriteCrashStack(&stContext, 1);
#endif /* _M_X64 */
}

extern int __stdcall GAM_PC_fn_WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char *p_szCmdLine, int iShowCmd);

int WINAPI WinMain(HINSTANCE hInstance,
                   HINSTANCE hPrevInstance,
                   LPSTR     lpCmdLine,
                   int       nShowCmd)
{
    return GAM_PC_fn_WinMain(hInstance, hPrevInstance, lpCmdLine, nShowCmd);
}
