#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "SND/SND.h"
#include "SND/Specif/PC_Win32.h"
#include "SND/Specif/PC_SndThrd.h"
#include "SND/sound3D.h"
#include "SND/sndres.h"
#include "ERM/CpaError.h"

#include "SND/snderr.h"

typedef struct SND_PC_tdstMouchard_ {
    char          szFile[128];
    long          lLine;
    unsigned long ulThreadId;
} SND_PC_tdstMouchard;

static SDL_Mutex          *SND_PC_g_p_stErrDispCs;        /* 0x004B8508 */
static SDL_Mutex          *SND_PC_g_p_stSoundMutex;       /* 0x004B8520 */
static SND_PC_tdstMouchard SND_PC_g_stMutexMouchard;      /* 0x004B8530 */
static unsigned long       SND_PC_g_ulThreadInitDone;     /* 0x004B85B8 */
static SDL_AtomicInt       SND_PC_g_stErrDispBusy;        /* 0x004B85BC: threads showing an error */
static SND_PC_tdstMouchard SND_PC_g_stErrDispMouchard;    /* 0x004B85C0 */


#include "SND/sndtheme.h"

/* 0x004B8648 */

#include "SND/sndldbin.h"
#include "SND/Specif/PC_Sndldbin.h"
#include "SND/sndplay.h"
#include "SND/Specif/PC_Sndplay.h"

#include "SND/sndspace.h"
#include "SND/Specif/PC_Sndspace.h"

void __stdcall SND_fn_vInitThreadSnd(void)
{
    SND_PC_g_p_stSoundMutex   = SDL_CreateMutex();
    SDL_LockMutex(SND_PC_g_p_stSoundMutex);
    SND_PC_g_ulThreadInitDone = 1;
    SND_PC_fn_vInitErrorDisplayCs();
}

void __stdcall SND_fn_vDesInitThreadSnd(void)
{
    SDL_Mutex *p_stMutex;

    SND_PC_fn_vDesInitErrorDisplayCs();
    p_stMutex = SND_PC_g_p_stSoundMutex;
    SND_PC_g_p_stSoundMutex = NULL;
    SDL_UnlockMutex(p_stMutex);
    SDL_DestroyMutex(p_stMutex);
}

void __stdcall SND_fn_vMouchardThreadsnd(char *szFile, long lLine)
{
    strncpy(SND_PC_g_stMutexMouchard.szFile, szFile, sizeof(SND_PC_g_stMutexMouchard.szFile));
    SND_PC_g_stMutexMouchard.lLine      = lLine;
    SND_PC_g_stMutexMouchard.ulThreadId = SND_fn_ulGetCurrentThreadIdSnd();
}

void __stdcall SND_PC_fn_vMouchardErrorDisplay(char *szFile, long lLine)
{
    strncpy(SND_PC_g_stErrDispMouchard.szFile, szFile, sizeof(SND_PC_g_stErrDispMouchard.szFile));
    SND_PC_g_stErrDispMouchard.lLine      = lLine;
    SND_PC_g_stErrDispMouchard.ulThreadId = SND_fn_ulGetCurrentThreadIdSnd();
}

void __stdcall SND_fn_vEnterCriticalSectionThreadSnd_(void)
{
    if (SND_PC_g_ulThreadInitDone == 0) {
        SND_fn_vDisplayError(E_uwSndInitNotDoneError, "");
    }
    if (SND_PC_g_p_stSoundMutex != NULL) {
        SDL_LockMutex(SND_PC_g_p_stSoundMutex);
    } else {
        /* FIX(BUGS.md#30) */
        /* an empty text (retail passed the unset buffer) */
        SND_fn_vDisplayError(E_uwSndThreadMultiThreadDetectedError, "");
    }
}

void __stdcall SND_fn_vQuitCriticalSectionThreadSnd(void)
{
    SDL_UnlockMutex(SND_PC_g_p_stSoundMutex);
}

void __cdecl SND_PC_fn_vInitErrorDisplayCs(void)
{
    SND_PC_g_p_stErrDispCs = SDL_CreateMutex();
    SDL_SetAtomicInt(&SND_PC_g_stErrDispBusy, 0);
}

void __cdecl SND_PC_fn_vDesInitErrorDisplayCs(void)
{
    SDL_Mutex *p_stMutex = SND_PC_g_p_stErrDispCs;

    SND_PC_g_p_stErrDispCs = NULL;
    SDL_DestroyMutex(p_stMutex);
}

void __stdcall SND_fn_vEnterCriticalSectionForErrorDisplay(void)
{
    SDL_LockMutex(SND_PC_g_p_stErrDispCs);
    SDL_AddAtomicInt(&SND_PC_g_stErrDispBusy, 1);
    SND_PC_fn_vMouchardErrorDisplay("..\\..\\..\\src\\Win95\\sndthrd.c", 0x13A);
}

void __stdcall SND_fn_vQuitCriticalSectionForErrorDisplay(void)
{
    SDL_AddAtomicInt(&SND_PC_g_stErrDispBusy, -1);
    SDL_UnlockMutex(SND_PC_g_p_stErrDispCs);
}

/* Takes the sound mutex, but gives up while a sound error is on the screen: its box runs the window's
   messages, and the thread that shows it can hold the mutex */
int __stdcall SND_fn_bEnterCriticalSectionForDriverThreadSnd(void)
{
    if (SND_PC_g_ulThreadInitDone == 0) {
        SND_fn_vDisplayError(E_uwSndInitNotDoneError, "");
    }
    while (SND_PC_g_p_stSoundMutex != NULL && SDL_GetAtomicInt(&SND_PC_g_stErrDispBusy) == 0) {
        if (SDL_TryLockMutex(SND_PC_g_p_stSoundMutex)) {
            if (SDL_GetAtomicInt(&SND_PC_g_stErrDispBusy) == 0)
                return 1;
            SDL_UnlockMutex(SND_PC_g_p_stSoundMutex);
            return 0;
        }
        SDL_Delay(1);
    }
    return 0;
}

