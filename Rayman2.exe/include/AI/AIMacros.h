#pragma once






/* 0x00480FB0 */
void fn_vOnAIErm_M_UpdateLastError(unsigned short FatalErrorNum,char *szMsg);
#define M_AIFatalErrorMsg(FatalErrorNum,szMsg) fn_vOnAIErm_M_UpdateLastError(FatalErrorNum,szMsg)
#define M_AIFatalError(FatalErrorNum) M_AIFatalErrorMsg(FatalErrorNum,NULL)

  #define M_AIChooseMemoryBlock() Mmg_M_SetModeAlloc4Ch(AI,(unsigned char)AI_g_ucMemoryBlockUsed,C_ucMmgDefaultChannel)

/* 0x00480FE0 */
void __cdecl fn_vErrorOnAIAlloc(void);

/* 0x00481010 */
void __cdecl fn_vErrorOnAIFree(void);


#define M_AI_DEBUG_ASSERT(bCond,ErrorRaised)
#define M_AI_DEBUG_ASSERT_WARNING(bCond,ErrorRaised)

#define M_AIAlloc(Var, cast, ucSize)\
{\
 Var = (cast)AI_fn_p_vTrueAlloc(ucSize);\
 AI_fn_vMemoryLogFile(Var,AI_C_ActionMalloc,__FILE__,__LINE__); \
	fn_vErrorOnAIAlloc(); \
}

#define M_AIFree(p_cAdr) \
{\
 AI_fn_vMemoryLogFile(p_cAdr,AI_C_ActionFree,__FILE__,__LINE__); \
		AI_fn_vTrueFree(p_cAdr);\
		fn_vErrorOnAIFree(); \
		p_cAdr=NULL; \
	}

#define M_AIWarningErrorAndNeverStopForDebug(ErrorNum, ucOpenInfoWindow, szMytxt)\
 \
{ \
 if (ErrorNum > E_uwAIStartOfWarning) \
 { \
    Erm_M_UpdateLastError(AI, C_ucErmDefaultChannel, ErrorNum, C_lErmNoDebugData, ucOpenInfoWindow, C_ucNeverStopForDebug, szMytxt);\
	Erm_M_ClearLastError(C_ucErmDefaultChannel);\
 } \
 else \
 { \
    M_AIFatalError(E_uwAIFatalNotAFatalError);\
 } \
}


#define M_AIIfErrorUpdateFatalError(UsedModule, ErrorNum)\
 \
	if (Erm_M_uwCheckError(UsedModule, C_ucErmDefaultChannel)){\
		Erm_M_ClearLastError(C_ucErmDefaultChannel);\
		M_AIFatalError(ErrorNum);\
	}
