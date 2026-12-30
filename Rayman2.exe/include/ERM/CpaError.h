#pragma once

#include <stdlib.h>

#include "cpa_std.h"
#include "ERM/PrivErm.h"

#define C_szErmVersion  "ERM V5.1.0"
#define C_szErmFullName "Error Manager"
#define C_szErmDate     "SEP 06 1997"

#define C_uwErmNoErr                (0)

#define C_ucNbOfMaxModule           (255)

#define C_ucSizeOfErrTxt            (512)

#define C_ucSizeOfModuleInformation (200)

#define C_ucErmNbOfErrorChannel     (3)

#define C_ucErmOpenInfoWindow       (0xFF)

#define C_ucErmNoOpenInfoWindow     (0)

#define C_lErmNoDebugData           (0xFFFFFFFF)

#define C_ucNeverStopForDebug       (0)
#define C_ucAllowStopForDebug       (0xFF)

#define C_ucErmDefaultChannel       (0)

#define C_ucModuleNotInitialized    (0xff)

#define C_szErrorLogFileName        "Error.log"

#define C_ucErmVersionAccessId      0
#define C_ucErmFullNameAccessId     1
#define C_ucErmDateAccessId         2

typedef struct tdstLastErrorInfo_{
        unsigned short uwLastErr;
        unsigned char ucLastFailedModuleId;
        unsigned long ulChannelId;
}tdstLastErrorInfo;

/* 0x4a6ab4 */
extern unsigned char g_ucErmNbOfModule;

/* 0x4fb620 */
extern tdstLastErrorInfo g_stErmTheLastErrorInfo[C_ucErmNbOfErrorChannel];

/* 0x0049F14C */
extern unsigned char g_ucErmModuleId  ;

#define Erm_M_AffectUlChannelId(A, B)       ((A) = (B))

#define Erm_M_p_stFindstMyLastErrorInfo(ulChannelId) \
    Erm_fn_p_stFindstMyLastErrorInfo(ulChannelId)

#define Erm_M_DebugAffect(A, B)
#define DebugIf(cond, action)

#define Erm_M_PrintSeparationBegin()
#define Erm_M_PrintSeparationEnd()
#define Erm_M_szGetLastErrorString(A)       ""
#define Erm_M_GetModuleInformation(szModuleFullName, ucModuleId) \
    *((char *)(szModuleFullName)) = '\0'
#define Erm_M_CheckLenOfTxt(szTxt)

#define Erm_M_AffectLastErrorInfo(stMyLastErrorInfo, ModuleName, uwErrNum, \
                                  ulMyChannelId, lMyDebugData, ucModuleId, \
                                  p_cFileName, uwLineNumber) \
{ \
    (stMyLastErrorInfo).uwLastErr = (uwErrNum); \
    (stMyLastErrorInfo).ucLastFailedModuleId = (ucModuleId); \
    Erm_M_DebugAffect((stMyLastErrorInfo).lDebugData, (long)(lMyDebugData)); \
    Erm_M_AffectUlChannelId((stMyLastErrorInfo).ulChannelId, (ulMyChannelId)); \
}

#define Erm_M_Error_Exit() \
{ \
    Erm_M_AnErrorWasRaised(); \
    if (p_fn_ExitAppliCallBack) \
        p_fn_ExitAppliCallBack(); \
    exit(-1); \
}

#define Erm_M_ClearLastError(ulMyChannelId) \
    Erm_fn_ClearLastError(ulMyChannelId)

#define Erm_M_UpdateLastError(ModuleName, ulChannelId, uwErrNum, lDebugData, \
                              ucOpenInfoWindow, ucStopForDebug, szPersonalMsg) \
    Erm_fn_v_UpdateLastError((unsigned short)E_uw##ModuleName##StartOfWarning, \
                            (unsigned char)g_uc##ModuleName##ModuleId, \
                            (ulChannelId), (uwErrNum), (lDebugData), \
                            (ucOpenInfoWindow), (ucStopForDebug), (szPersonalMsg))

#define Erm_M_InitErrMsg(ModuleAbreviation) \
{ \
    if (g_uc##ModuleAbreviation##ModuleId == C_ucModuleNotInitialized) \
        g_uc##ModuleAbreviation##ModuleId = Erm_fn_ucInitErrMsg(); \
}

#define Erm_M_ucGiveModuleId(ModuleName) (g_uc##ModuleName##ModuleId)

#define Erm_M_uwCheckError(ModuleName, ulChannelId) Erm_fn_uwCheckError(g_uc## ModuleName ##ModuleId, ulChannelId)

unsigned char Erm_fn_ucInitErrMsg(void);

unsigned short Erm_fn_uwCheckError(unsigned char ucModuleId,
                                   unsigned long ulChannelId);

tdstLastErrorInfo *Erm_fn_p_stFindstMyLastErrorInfo(unsigned long ulChannelId);

void Erm_fn_ClearLastError(unsigned long ulChannelId);

void Erm_fn_v_UpdateLastError(unsigned short uwStartOfWarningsId,
                             unsigned char  ucModuleId,
                             unsigned long  ulChannelId,
                             unsigned short uwErrNum,
                             long           lDebugData,
                             unsigned char  ucOpenInfoWindow,
                             unsigned char  ucStopForDebug,
                             char          *szPersonalMsg);

void Erm_fn_vSetCallBackForExit(void (*_p_fn_ExitAppliCallBack)());

int Erm_fn_iMessageBox(char *_szText, char *_szTitle, unsigned int _uiStyle);

/* A fatal error goes to the log file, with the last warning before it (docs/DEVIATIONS.md 107) */
void Erm_fn_vLogError(unsigned char ucModuleId, unsigned short uwErrNum, int bFatal);

void Erm_fn_v_PrintErrMsg(char *p_cTxt1, char *p_cTxt2);
void Erm_fn_v_PrintErrMsgWithPersonalMsg(char *p_cTxt1, char *p_cTxt2, char *p_cTxt3);
