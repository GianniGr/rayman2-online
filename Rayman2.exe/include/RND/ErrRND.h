#if !defined(__RND_ERR_H_)
#define __RND_ERR_H_

#pragma once

#include "RND/RND_Ver.h"

#define M_RNDFatalError(ErrorNum) \
{ \
 if (ErrorNum>E_uwRNDFatalErr&&ErrorNum<E_uwRNDStartOfWarning) \
 { \
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
  Erm_M_UpdateLastError(RND,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
 else \
 { \
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
  Erm_M_UpdateLastError(RND,C_ucErmDefaultChannel,E_uwRNDFatalErrorNotAFatalError,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
}

#define M_RNDInformationError(ErrorNum) \
{ \
 if (ErrorNum>E_uwRNDStartOfInformationWarning&&ErrorNum<E_uwRNDErrNumber) \
 { \
  Erm_M_UpdateLastError(RND,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmNoOpenInfoWindow,C_ucNeverStopForDebug, NULL);\
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
 } \
 else \
 { \
  M_RNDFatalError(E_uwRNDInformationErrorIsNotAInformationError); \
 } \
}

#define M_RNDWarningError(ErrorNum) \
{ \
 if (ErrorNum>E_uwRNDStartOfWarning&&ErrorNum<E_uwRNDStartOfInformationWarning) \
 { \
  Erm_M_UpdateLastError(RND,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
 else \
 { \
  M_RNDFatalError(E_uwRNDWarningErrorIsNotAWarningError); \
 } \
}

enum e_uwRNDErrNumber
{
 E_uwRNDFatalErr,

 E_uwRNDFatalErrorNotAFatalError,
 E_uwRNDInformationErrorIsNotAInformationError,
 E_uwRNDWarningErrorIsNotAWarningError,

 E_uwRNDScriptBadNumberOfArg,

 E_uwRNDIncreaseRND_C_MaxIndex,
 E_uwRNDHandleNotAllowed,

 E_uwRNDStartOfWarning,

 E_uwRNDStartOfInformationWarning,

	E_uwRNDErrNumber
};

#undef EXTERN
#undef LOCAL
#if !defined(D_RND_Input_VariableDefine)
#define EXTERN extern
#define LOCAL
#else
#define EXTERN
#define LOCAL
#endif

EXTERN unsigned char g_ucRNDModuleId
#if defined(D_RND_Input_VariableDefine)
= C_ucModuleNotInitialized
#endif
;

#undef EXTERN

#endif
