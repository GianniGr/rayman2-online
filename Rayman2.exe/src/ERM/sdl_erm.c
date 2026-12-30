/*
 =======================================================================================
  Name        : sdl_erm.c
  Description : Error manager message box through SDL

  Erm_fn_iMessageBox, of which the original engine keeps one per
  platform (its console builds print the title and the text and return 0).

  The style and the result keep the Win32 message box encoding on every target: the
  callers pass the MB_* styles (declared per target, LDR/Specif/u_files.h on Linux, as
  the original's console branches do) and test the result as numbers (2: cancel). The
  values are decoded here as ERM_C_*.

  No request window: SDL shows the box from the calling thread, which is the engine's
  only thread. Should SDL fail to show it, the title and the text go to
  stderr and the result is 0, as on the original's consoles.
 =======================================================================================
 */

#include <stdio.h>
#include <SDL3/SDL.h>

#include "ERM/CpaError.h"
#include "GAM/GAM_errlog.h"
#include "MMG/ErrMmg.h"

/* style: buttons (low four bits) and icon (next four bits) */
#define ERM_C_uiStyleButtons           0x0000000Fu
#define ERM_C_uiStyleIcon              0x000000F0u
#define ERM_C_uiStyleIconStop          0x00000010u
#define ERM_C_uiStyleIconExclamation   0x00000030u
#define ERM_C_uiStyleIconInformation   0x00000040u

/* results */
#define ERM_C_iResultOk                1
#define ERM_C_iResultCancel            2
#define ERM_C_iResultAbort             3
#define ERM_C_iResultRetry             4
#define ERM_C_iResultIgnore            5
#define ERM_C_iResultYes               6
#define ERM_C_iResultNo                7

#define ERM_C_ucMaxButtons             3

/* buttons of each style value 0..5 (OK, OK/cancel, abort/retry/ignore, yes/no/cancel,
   yes/no, retry/cancel), in display order; 0 ends a list */
static const int gs_a_iErmButtonResult[6][ERM_C_ucMaxButtons] =
{
    { ERM_C_iResultOk,     0,                   0                    },
    { ERM_C_iResultOk,     ERM_C_iResultCancel, 0                    },
    { ERM_C_iResultAbort,  ERM_C_iResultRetry,  ERM_C_iResultIgnore  },
    { ERM_C_iResultYes,    ERM_C_iResultNo,     ERM_C_iResultCancel  },
    { ERM_C_iResultYes,    ERM_C_iResultNo,     0                    },
    { ERM_C_iResultRetry,  ERM_C_iResultCancel, 0                    }
};

static const char *fn_szButtonText(int iResult)
{
    switch (iResult)
    {
    case ERM_C_iResultOk:     return "OK";
    case ERM_C_iResultCancel: return "Cancel";
    case ERM_C_iResultAbort:  return "Abort";
    case ERM_C_iResultRetry:  return "Retry";
    case ERM_C_iResultIgnore: return "Ignore";
    case ERM_C_iResultYes:    return "Yes";
    default:                  return "No";
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : A module's name from its number. The modules get their numbers as they
                  start; GLD keeps its own to itself.
 ----------------------------------------------------------------------------------------
 */
extern unsigned char g_ucAIModuleId, g_ucCMPModuleId, g_ucFILModuleId, g_ucFONModuleId, g_ucGEOModuleId;
extern unsigned char g_ucGameModuleId, g_ucGmtModuleId, g_ucIPTModuleId, g_ucMmgModuleId, g_ucRNDModuleId;
extern unsigned char g_ucSAIModuleId, g_ucSndModuleId, g_ucTMPModuleId, g_ucTmrModuleId, g_ucVIGModuleId;

static const char *fn_szModuleName(unsigned char ucModuleId)
{
    if (ucModuleId == g_ucErmModuleId)  return "Erm";
    if (ucModuleId == g_ucMmgModuleId)  return "Mmg";
    if (ucModuleId == g_ucSAIModuleId)  return "SAI";
    if (ucModuleId == g_ucAIModuleId)   return "AI";
    if (ucModuleId == g_ucGEOModuleId)  return "GEO";
    if (ucModuleId == g_ucGameModuleId) return "Game";
    if (ucModuleId == g_ucSndModuleId)  return "Snd";
    if (ucModuleId == g_ucGmtModuleId)  return "Gmt";
    if (ucModuleId == g_ucTMPModuleId)  return "TMP";
    if (ucModuleId == g_ucFONModuleId)  return "FON";
    if (ucModuleId == g_ucIPTModuleId)  return "IPT";
    if (ucModuleId == g_ucFILModuleId)  return "FIL";
    if (ucModuleId == g_ucVIGModuleId)  return "VIG";
    if (ucModuleId == g_ucCMPModuleId)  return "CMP";
    if (ucModuleId == g_ucRNDModuleId)  return "RND";
    if (ucModuleId == g_ucTmrModuleId)  return "Tmr";
    return "?";
}

/*
 ----------------------------------------------------------------------------------------
  Description   : A fatal error ends the game without a word (the original's error window
                  is compiled out): its line in the log file. A warning only is kept: a
                  module clears it before it raises its own fatal error (a full memory
                  block is a warning of Mmg).
 ----------------------------------------------------------------------------------------
 */
void Erm_fn_vLogError(unsigned char ucModuleId, unsigned short uwErrNum, int bFatal)
{
    static unsigned char  s_ucWarningModule = 0;
    static unsigned short s_uwWarning = C_uwErmNoErr;
    char                  szError[160];
    int                   iLength;

    if (!bFatal)
    {
        s_ucWarningModule = ucModuleId;
        s_uwWarning = uwErrNum;
        return;
    }
    iLength = SDL_snprintf(szError, sizeof(szError), "engine error %s %u", fn_szModuleName(ucModuleId), (unsigned)uwErrNum);
    if (s_uwWarning != C_uwErmNoErr)
    {
        SDL_snprintf(szError + iLength, sizeof(szError) - (size_t)iLength, ", last warning %s %u%s",
                     fn_szModuleName(s_ucWarningModule), (unsigned)s_uwWarning,
                     s_ucWarningModule == g_ucMmgModuleId && s_uwWarning == E_uwMmgPbBLockFull ? " (memory block full)" : "");
    }
    GAM_fn_vLogFatalError(szError);
}

int Erm_fn_iMessageBox(char *_szText, char *_szTitle, unsigned int _uiStyle)
{
    SDL_MessageBoxButtonData a_stButton[ERM_C_ucMaxButtons];
    SDL_MessageBoxData       stBox;
    unsigned int             uiButtons = _uiStyle & ERM_C_uiStyleButtons;
    int                      iNbButtons = 0;
    int                      iResult;
    int                      i;

    if (uiButtons >= sizeof(gs_a_iErmButtonResult) / sizeof(gs_a_iErmButtonResult[0]))
        uiButtons = 0;

    for (i = 0; i < ERM_C_ucMaxButtons && gs_a_iErmButtonResult[uiButtons][i] != 0; i++)
    {
        a_stButton[i].flags    = 0;
        a_stButton[i].buttonID = gs_a_iErmButtonResult[uiButtons][i];
        a_stButton[i].text     = fn_szButtonText(gs_a_iErmButtonResult[uiButtons][i]);
        iNbButtons++;
    }
    /* Return takes the first button; Escape takes cancel, or the only button */
    a_stButton[0].flags |= SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
    for (i = 0; i < iNbButtons; i++)
    {
        if (a_stButton[i].buttonID == ERM_C_iResultCancel || iNbButtons == 1)
            a_stButton[i].flags |= SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
    }

    SDL_zero(stBox);
    switch (_uiStyle & ERM_C_uiStyleIcon)
    {
    case ERM_C_uiStyleIconStop:        stBox.flags = SDL_MESSAGEBOX_ERROR;       break;
    case ERM_C_uiStyleIconExclamation: stBox.flags = SDL_MESSAGEBOX_WARNING;     break;
    case ERM_C_uiStyleIconInformation: stBox.flags = SDL_MESSAGEBOX_INFORMATION; break;
    default:                           break;
    }
    stBox.flags     |= SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    stBox.window     = SDL_GetKeyboardFocus();
    stBox.title      = _szTitle;
    stBox.message    = _szText;
    stBox.numbuttons = iNbButtons;
    stBox.buttons    = a_stButton;

    if (!SDL_ShowMessageBox(&stBox, &iResult))
    {
        fprintf(stderr, "title=%s text=%s\n", _szTitle, _szText);
        return 0;
    }
    return iResult;
}
