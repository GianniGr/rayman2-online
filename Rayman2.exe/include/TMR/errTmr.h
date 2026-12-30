#pragma once

#include "ERM/CpaError.h"

typedef enum e_uwTmrErrNumber_{
	E_uwTmrFatalErr,

	E_uwTmrStartOfWarning,

    E_uwTmrLibraryNotInitialized,
    E_uwTmrInvalidType,
    E_uwTmrTypeNotAvailable,
    E_uwTmrInvalidHandle,
    E_uwTmrInvalidForEventTimer,
    E_uwTmrMaxTimerCountReached,
    E_uwTmrTimerNotReady,

    E_uwTmrCreateEventFailed,

	E_uwTmrErrNumber
} e_uwTmrErrNumber;

#undef __ERRTmr_EXTERN
#ifndef __DeclareGlobalVariableErrTmr_h__
#define __ERRTmr_EXTERN extern
#else
#define __ERRTmr_EXTERN
#endif

__ERRTmr_EXTERN unsigned char g_ucTmrModuleId
#if defined(__DeclareGlobalVariableErrTmr_h__)
= C_ucModuleNotInitialized
#endif
;
