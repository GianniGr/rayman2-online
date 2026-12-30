/*
 =======================================================================================
  Name        : GAM_gamedir.c
  Description : The game folder as the working directory (SDL builds, docs/DEVIATIONS.md 74, 91)

  Every path the engine opens is relative to the game folder, the folder of the player's
  own copy that holds the retail Data folder. In this order:
    1. RAYMAN2_GAME_DIR, when set (a launcher passes it); a folder that cannot be opened
       stops the engine with a message.
    2. The working directory, when it holds Data (the exe was put into the game folder,
       or a launcher started it there).
    3. The folder recorded by an earlier pick (LINUX: also by `rayman2-pc-sdl --setup`):
         WIN32  %APPDATA%\rayman2-pc-sdl\gamedir (through SDL)
         LINUX  $XDG_CONFIG_HOME/rayman2-pc-sdl/gamedir (~/.config)
       One line, the folder in UTF-8.
    4. A folder dialog (SDL: the system's dialog; LINUX: the desktop portal, else zenity)
       asks for it and the pick is recorded. A folder without Data is refused and the
       dialog comes again. Cancelled, or with no dialog on the system, a message box tells
       how to set the game up, and the engine stops.
  A folder "holds Data" when it has Data/Game.dsb, in any case (LINUX file systems tell
  the case apart).
 =======================================================================================
 */

#include <SDL3/SDL.h>

#include <stdlib.h>
#include <string.h>

#include "GAM/GAM_gamedir.h"
#include "GAM/GAM_system.h"

#define C_szGameDirVariable   "RAYMAN2_GAME_DIR"
#define C_szGameDirTitle      "Rayman 2"
#define C_lMaxGameDir         1024

/* The dialog's answer: its callback may come on another thread */
#define C_lDialogWaiting      0
#define C_lDialogPicked       1
#define C_lDialogCancelled    2
#define C_lDialogFailed       3
static SDL_AtomicInt gs_stDialogState;
static char          gs_szPicked[C_lMaxGameDir];

/*
 ----------------------------------------------------------------------------------------
  Description   : szPath = the first entry of szFolder named szName (any case) whose type
                  is eType; 0 when there is none
 ----------------------------------------------------------------------------------------
 */
static int fn_bFindEntry(const char *szFolder, const char *szName, SDL_PathType eType, char *szPath, size_t ulSize)
{
    char       **d_szFound;
    SDL_PathInfo stInfo;
    int          iCount, i, bFound = 0;

    d_szFound = SDL_GlobDirectory(szFolder, szName, SDL_GLOB_CASEINSENSITIVE, &iCount);
    if ( d_szFound == NULL )
        return 0;
    for ( i = 0; i < iCount && !bFound; i++ )
    {
        SDL_snprintf(szPath, ulSize, "%s/%s", szFolder, d_szFound[i]);
        bFound = SDL_GetPathInfo(szPath, &stInfo) && stInfo.type == eType;
    }
    SDL_free(d_szFound);
    return bFound;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : 1 when szFolder holds the retail data: Data/Game.dsb, in any case
 ----------------------------------------------------------------------------------------
 */
static int fn_bHoldsData(const char *szFolder)
{
    char szData[C_lMaxGameDir];
    char szGame[C_lMaxGameDir];

    return fn_bFindEntry(szFolder, "Data", SDL_PATHTYPE_DIRECTORY, szData, sizeof(szData))
        && fn_bFindEntry(szData, "Game.dsb", SDL_PATHTYPE_FILE, szGame, sizeof(szGame));
}

/*
 ----------------------------------------------------------------------------------------
  Description   : szFolder = the recorded folder's first line; 0 when there is none
 ----------------------------------------------------------------------------------------
 */
static int fn_bReadRecord(const char *szRecord, char *szFolder, size_t ulSize)
{
    size_t ulLength;
    char  *szText = (char *)SDL_LoadFile(szRecord, &ulLength);

    if ( szText == NULL )
        return 0;
    for ( ulLength = 0; szText[ulLength] != 0 && szText[ulLength] != '\r' && szText[ulLength] != '\n'; ulLength++ )
        ;
    if ( ulLength >= ulSize )
        ulLength = 0;
    SDL_memcpy(szFolder, szText, ulLength);
    szFolder[ulLength] = 0;
    SDL_free(szText);
    return ulLength != 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : records szFolder (the next start finds it, LINUX: and --where tells it)
 ----------------------------------------------------------------------------------------
 */
static void fn_vWriteRecord(const char *szRecord, const char *szFolder)
{
    char szDir[C_lMaxGameDir];
    char szLine[C_lMaxGameDir + 1];
    char *p_cSlash;

    SDL_strlcpy(szDir, szRecord, sizeof(szDir));
    p_cSlash = SDL_strrchr(szDir, '/');
    if ( p_cSlash != NULL )
    {
        *p_cSlash = 0;
        SDL_CreateDirectory(szDir);
    }
    SDL_snprintf(szLine, sizeof(szLine), "%s\n", szFolder);
    if ( !SDL_SaveFile(szRecord, szLine, SDL_strlen(szLine)) )
        SDL_Log("game folder: cannot record it in %s: %s", szRecord, SDL_GetError());
}

/*
 ----------------------------------------------------------------------------------------
  Description   : the folder dialog's answer
 ----------------------------------------------------------------------------------------
 */
static void SDLCALL fn_vFolderPicked(void *p_vUserData, const char * const *d_szFiles, int iFilter)
{
    (void)p_vUserData;
    (void)iFilter;
    if ( d_szFiles == NULL )
    {
        SDL_Log("game folder: no folder dialog: %s", SDL_GetError());
        SDL_SetAtomicInt(&gs_stDialogState, C_lDialogFailed);
    }
    else if ( d_szFiles[0] == NULL )
        SDL_SetAtomicInt(&gs_stDialogState, C_lDialogCancelled);
    else
    {
        SDL_strlcpy(gs_szPicked, d_szFiles[0], sizeof(gs_szPicked));
        SDL_SetAtomicInt(&gs_stDialogState, C_lDialogPicked);
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : asks for the folder until one holds Data; 0 when the player gave none
 ----------------------------------------------------------------------------------------
 */
static int fn_bPickGameFolder(const char *szRecord)
{
    SDL_PropertiesID hProps;
    SDL_Event        stEvent;
    SDL_Window      *p_stWindow;
    char             szMessage[C_lMaxGameDir + 128];
    int              lState;

    if ( !SDL_InitSubSystem(SDL_INIT_VIDEO) )
    {
        SDL_Log("game folder: no video: %s", SDL_GetError());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, C_szGameDirTitle, GAM_g_szGameDirHelp, NULL);
        return 0;
    }
    hProps = SDL_CreateProperties();
    SDL_SetStringProperty(hProps, SDL_PROP_FILE_DIALOG_TITLE_STRING,
                          "Rayman 2: choose the installed game folder (it holds Data)");
    for ( ;; )
    {
        SDL_SetAtomicInt(&gs_stDialogState, C_lDialogWaiting);
        SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFOLDER, fn_vFolderPicked, NULL, hProps);
        /* the dialog answers from the event loop */
        while ( (lState = SDL_GetAtomicInt(&gs_stDialogState)) == C_lDialogWaiting )
            SDL_WaitEventTimeout(&stEvent, 100);
        if ( lState != C_lDialogPicked )
            break;
        if ( fn_bHoldsData(gs_szPicked) && GAM_fn_iChangeDir(gs_szPicked) == 0 )
        {
            if ( szRecord != NULL )
                fn_vWriteRecord(szRecord, gs_szPicked);
            SDL_DestroyProperties(hProps);
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
            return 1;
        }
        SDL_snprintf(szMessage, sizeof(szMessage),
                     "There is no Data folder in\n%s\n\nChoose the folder Rayman 2 is installed in.", gs_szPicked);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, C_szGameDirTitle, szMessage, NULL);
    }
    SDL_DestroyProperties(hProps);
    /* without a folder dialog (no portal, no zenity) the help comes over a window of the
       game's: an X11 message box alone has no class and a title of an unusual type, so
       window checks such as the AppImage catalog's do not see it */
    p_stWindow = (lState == C_lDialogFailed) ? SDL_CreateWindow(C_szGameDirTitle, 640, 480, 0) : NULL;
    SDL_ShowSimpleMessageBox(lState == C_lDialogFailed ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION,
                             C_szGameDirTitle, GAM_g_szGameDirHelp, p_stWindow);
    if ( p_stWindow != NULL )
        SDL_DestroyWindow(p_stWindow);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return 0;
}

int GAM_fn_bSetGameFolder(void)
{
    const char *szGameDir = SDL_getenv(C_szGameDirVariable);
    char        szRecord[C_lMaxGameDir];
    char        szFolder[C_lMaxGameDir];
    char        szMessage[C_lMaxGameDir + 64];
    int         bRecord;

    if ( szGameDir != NULL && szGameDir[0] != 0 )
    {
        if ( GAM_fn_iChangeDir(szGameDir) == 0 )
            return 1;
        SDL_snprintf(szMessage, sizeof(szMessage), "The game folder %s cannot be opened.", szGameDir);
        SDL_Log("game folder: %s", szMessage);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, C_szGameDirTitle, szMessage, NULL);
        return 0;
    }
    if ( fn_bHoldsData(".") )
        return 1;
    bRecord = GAM_fn_bGetGameDirRecord(szRecord, sizeof(szRecord));
    if ( bRecord && fn_bReadRecord(szRecord, szFolder, sizeof(szFolder))
      && fn_bHoldsData(szFolder) && GAM_fn_iChangeDir(szFolder) == 0 )
        return 1;
    return fn_bPickGameFolder(bRecord ? szRecord : NULL);
}
