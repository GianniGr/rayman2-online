#ifndef __GEO_ERRGEO_H__
#define __GEO_ERRGEO_H__

#include "ERM/CpaError.h"

typedef enum e_uwGEOErrNumber_{
	E_uwGEOFatalErr,

	E_uwGEONotEnoughtMemory,
	E_uwGEOUnAvailableChannel,
	E_uwGEOIncreaseNumberOfSource,
	E_uwGEOStartOfWarning,

    E_uwGEOCanNotFree,
	E_uwGEOCanNotloadBitmap,
	E_uwGEOTryToKillDynamicChannel,
 E_uwGEODebugDynamicAllocation,
	E_uwGEOErrNumber
} e_uwGEOErrNumber;

#undef __ERRGEO_EXTERN
#ifndef __DeclareGlobalVariableErrGEO_h__
#define __ERRGEO_EXTERN extern
#else
#define __ERRGEO_EXTERN
#endif

__ERRGEO_EXTERN unsigned char g_ucGEOModuleId
#if defined(__DeclareGlobalVariableErrGEO_h__)
= C_ucModuleNotInitialized
#endif
;

#endif
