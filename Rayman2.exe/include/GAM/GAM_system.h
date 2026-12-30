/****************************************
 * GAM_system.h
 * What the game needs from the operating system beyond SDL and the C
 * runtime. One body per system: GAM/Specif/PC_System.c (Windows),
 * GAM/Specif/LNX_System.c (Linux); each also holds its entry point.
 ****************************************/

#ifndef GAM_SYSTEM_H
#define GAM_SYSTEM_H

#include <stddef.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_video.h>
#include "cpa_std.h"
#include "GAM/GAM_userdir.h"

/* ---- folders ---- */
#define GAM_C_szGameDirApp      "rayman2-pc-sdl"
#define GAM_C_szGameDirRecord   "gamedir"
extern const char GAM_g_szGameDirHelp[];    /* how to set the game up */
extern const char GAM_g_szLogSubFolder[];   /* the logs' folder in a user folder */

/* szFolder (UTF-8) becomes the working directory; 0 on success */
int GAM_fn_iChangeDir(const char *szFolder);
/* the file that records the game folder, with '/' before its name; 0 when there is no place for it */
int GAM_fn_bGetGameDirRecord(char *szPath, size_t ulSize);
/* the system's folders for ubi.ini, options, saves and logs (GAM_C_lUser*); 0 when it gives none */
int GAM_fn_bGetUserFolders(char a_szFolder[][GAM_C_lMaxUserFolder]);
/* the folder szTo takes the write time of the folder szFrom */
void GAM_fn_vCopyFolderTime(const char *szFrom, const char *szTo);

/* ---- window and start ---- */
/* the window as the engine's handle: its HWND on Windows, SDL's window itself elsewhere */
HANDLE GAM_fn_hGetHandleOfWindow(SDL_Window *p_stWindow);
SDL_Window *GAM_fn_p_stGetWindowOfHandle(HWND hWnd);
int GAM_fn_bIsSecondGame(void);
void GAM_fn_vInitSystem(void);
/* opens szFile as the desktop would */
void GAM_fn_vShellExecute(const char *szFile);

/* ---- crash log (GAM/GAM_errlog.c) ---- */
#define GAM_C_szCrashMarker     "CRASH: "
void GAM_fn_vInstallCrashHandler(SDL_IOStream *p_stLogFile);
/* the call stack of the function that calls this one, from its caller up */
void GAM_fn_vWriteCallStack(void);
/* text and hexadecimal numbers without the C library, for the handlers; lines hold 256 characters */
size_t GAM_fn_ulAppendText(char *szLine, size_t ulLength, const char *szText);
size_t GAM_fn_ulAppendHex(char *szLine, size_t ulLength, unsigned long long ullValue, int iNbDigits);

#endif /* GAM_SYSTEM_H */
