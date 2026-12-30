#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <SDL3/SDL.h>

#define __DeclareGlobalVariableErrSnd_h__
#include "SNX/errSnd.h"

#include "SND/SND.h"
#include "SND/Specif/PC_Win32.h"
#include "SND/Specif/PC_Snderr.h"
#include "SND/Specif/PC_SndThrd.h"
#include "SND/snderr.h"
#include "ERM/CpaError.h"

typedef struct tdstSndErrorOccurElement_
{
	SndBool bOccured;
	SndBool bDontDisplay;
	SndBool bDONTAskToBeDisplayed;
} tdstSndErrorOccurElement;

tdstSndErrorOccurElement SND_g_astErrorOccurArray[E_uwSndErrNumber];


static unsigned long SNA_g_ulNbBlocksInLevel = 3;   /* 0x004A207C */

#define SNDERR_MAX_DISPLAYED_ERROR  E_uwSndEndOfWarningLevel2

unsigned long __cdecl SNA_fn_ulGetMaxVignetteValueForLevel(void)
{
    return SNA_g_ulNbBlocksInLevel * 2 + 25;
}

/* 0x00451450 */
void SND_CALL SND_fn_vDisplayError(unsigned short uwErrNum, char *message)
{
    SND_fn_vEnterCriticalSectionForErrorDisplay();
    SND_M_UpdateLastError((unsigned long)SND_fn_ulGetCurrentThreadIdSnd(), uwErrNum,
                          C_lErmNoDebugData, C_ucErmOpenInfoWindow,
                          C_ucAllowStopForDebug, message);
    SND_M_CheckError((unsigned long)SND_fn_ulGetCurrentThreadIdSnd());
    SND_M_ClearLastError((unsigned long)SND_fn_ulGetCurrentThreadIdSnd());
    SND_fn_vQuitCriticalSectionForErrorDisplay();
}

/* 0x004514B0 */
void SND_CALL SND_fn_vDisplayErrorEx(unsigned short uwErrNum, char *message,
                                      int flags)
{
	SND_fn_vDisplayError(uwErrNum,message);
}

void SND_CALL SND_fn_vInitErrorSnd(SND_tdstInitStruct *pInitStruct)
{


    if (g_ucSndModuleId == C_ucModuleNotInitialized)
    {
        g_ucSndModuleId = Erm_fn_ucInitErrMsg();
    }
    else
    {
        Erm_fn_v_UpdateLastError((unsigned short)3, g_ucErmModuleId,
                                0, 4, -1, C_ucErmOpenInfoWindow, 0, NULL);
    }
    memset(SND_g_astErrorOccurArray, 0, sizeof(SND_g_astErrorOccurArray));
}

/* 0x00451540 */
void SND_fn_vUpdateLastError(unsigned long ulChannelId, unsigned short uwErrNum,
                             long lDebugData, unsigned char ucOpenInfoWindow,
                             unsigned char ucStopForDebug, char *message)
{
    if (uwErrNum > SNDERR_MAX_DISPLAYED_ERROR)
    {
        Erm_M_UpdateLastError(Snd, ulChannelId, uwErrNum, lDebugData, 0, 0, message);
    }
    else
    {
        Erm_M_UpdateLastError(Snd, ulChannelId, uwErrNum, lDebugData,
                              ucOpenInfoWindow, ucStopForDebug, message);
    }
}

int SND_CALL snd_erreur_init(int num_err)
{
    int iRet;

    (void)num_err;
    SND_fn_vEnterCriticalSectionForErrorDisplay();
    iRet = Erm_fn_iMessageBox(
        "To continue with sound, close the application that is using the sound driver, and select Retry.\n"
        "To continue without sound, select Cancel.",
        "Sound-Driver is busy", MB_TOPMOST | MB_RETRYCANCEL);
    switch (iRet)
    {
    case 2:
        iRet = 3;
        break;
    case 3:
        iRet = 4;
        break;
    case 4:
        iRet = 2;
        break;
    case 5:
        iRet = 3;
        break;
    default:
        iRet = 3;
        break;
    }
    SND_fn_vQuitCriticalSectionForErrorDisplay();
    return iRet;
}

