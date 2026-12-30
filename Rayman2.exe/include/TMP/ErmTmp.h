#if !defined(__ErmTMP_h__)
#define __ErmTMP_h__

#pragma once

#include "TMP/TMP_Ver.h"

#define M_TMPFatalError(ErrorNum) \
{ \
 if (ErrorNum>E_uwTMPFatalErr&&ErrorNum<E_uwTMPStartOfWarning) \
 { \
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
  Erm_M_UpdateLastError(TMP,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
 else \
 { \
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
  Erm_M_UpdateLastError(TMP,C_ucErmDefaultChannel,E_uwTMPFatalErrorNotAFatalError,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
}

#define M_TMPInformationError(ErrorNum) \
{ \
 if (ErrorNum>E_uwTMPStartOfInformationWarning&&ErrorNum<E_uwTMPErrNumber) \
 { \
  Erm_M_UpdateLastError(TMP,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmNoOpenInfoWindow,C_ucNeverStopForDebug, NULL);\
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
 } \
 else \
 { \
  M_TMPFatalError(E_uwTMPInformationErrorIsNotAInformationError); \
 } \
}

#define M_TMPWarningError(ErrorNum) \
{ \
 if (ErrorNum>E_uwTMPStartOfWarning&&ErrorNum<E_uwTMPStartOfInformationWarning) \
 { \
  Erm_M_UpdateLastError(TMP,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
 else \
 { \
  M_TMPFatalError(E_uwTMPWarningErrorIsNotAWarningError); \
 } \
}

enum e_uwTMPErrNumber
{
 E_uwTMPFatalErr,

 E_uwTMPFatalErrorNotAFatalError,
 E_uwTMPInformationErrorIsNotAInformationError,
 E_uwTMPWarningErrorIsNotAWarningError,
 E_uwTMPBadMallocSize,

 E_uwTMPStartOfWarning,

 E_uwTMPMallocFailed,
 E_uwTMPDebugDynamicAllocation,

 E_uwTMPStartOfInformationWarning,

 E_uwTMPFreeNullPointer,

	E_uwTMPErrNumber
};

#undef EXTERN
#undef LOCAL
#if !defined(D_TMP_VariableDefine)
#define EXTERN extern
#define LOCAL
#else
#define EXTERN
#define LOCAL
#endif

EXTERN unsigned char g_ucTMPModuleId
#if defined(D_TMP_VariableDefine)
= C_ucModuleNotInitialized
#endif
;

#undef EXTERN

#endif
