#if !defined(__ErmSAI_h__)
#define __ErmSAI_h__

#define M_SAIFatalError(ErrorNum) \
{ \
 if (ErrorNum>E_uwSAIFatalErr&&ErrorNum<E_uwSAIStartOfWarning) \
 { \
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
  Erm_M_UpdateLastError(SAI,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
 else \
 { \
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
  Erm_M_UpdateLastError(SAI,C_ucErmDefaultChannel,E_uwSAIFatalErrorNotAFatalError,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
}

#define M_SAIInformationError(ErrorNum) \
{ \
 if (ErrorNum>E_uwSAIStartOfInformationWarning&&ErrorNum<E_uwSAIErrNumber) \
 { \
  Erm_M_UpdateLastError(SAI,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmNoOpenInfoWindow,C_ucNeverStopForDebug, NULL);\
  Erm_M_ClearLastError(C_ucErmDefaultChannel);\
 } \
 else \
 { \
  M_SAIFatalError(E_uwSAIInformationErrorIsNotAInformationError); \
 } \
}

#define M_SAIWarningError(ErrorNum) \
{ \
 if (ErrorNum>E_uwSAIStartOfWarning&&ErrorNum<E_uwSAIStartOfInformationWarning) \
 { \
  Erm_M_UpdateLastError(SAI,C_ucErmDefaultChannel,ErrorNum,C_lErmNoDebugData,C_ucErmOpenInfoWindow,C_ucAllowStopForDebug, NULL);\
 } \
 else \
 { \
  M_SAIFatalError(E_uwSAIWarningErrorIsNotAWarningError); \
 } \
}

enum e_uwSAIErrNumber
{
 E_uwSAIFatalErr,

 E_uwSAIFatalErrorNotAFatalError,
 E_uwSAIInformationErrorIsNotAInformationError,
 E_uwSAIWarningErrorIsNotAWarningError,
 E_uwSAI_CreateAListEntry,
 E_uwSAI_SaveTableAndCurrentValue,
 E_uwSAI_ArrayCantChangeSize,
 E_uwSAI_InvalidSaveMode,

 E_uwSAIStartOfWarning,

 E_uwSAI_SaveCurrentAndInitOther,
 E_uwSAI_SaveDynamicPointer,
 E_uwSAI_LoadDynamicPointer,

 E_uwSAIStartOfInformationWarning,

	E_uwSAIErrNumber
};

#undef EXTERN
#undef LOCAL
#if !defined(D_SAI_Input_VariableDefine)
#define EXTERN extern
#define LOCAL
#else
#define EXTERN
#define LOCAL
#endif

EXTERN unsigned char g_ucSAIModuleId
#if defined(D_SAI_Input_VariableDefine)
= C_ucModuleNotInitialized
#endif
;

#undef EXTERN
#undef LOCAL

#endif
