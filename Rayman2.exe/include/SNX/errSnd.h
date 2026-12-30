#ifndef __ERRSND_H__
#define __ERRSND_H__

#define C_szSndVersion "please cf version.txt"
#define C_szSndFullName "Sound Module for CPA"
#define C_szSndDate __DATE__

#include "ERM/CpaError.h"

#undef __ERRSND_EXTERN
#ifndef __DeclareGlobalVariableErrSnd_h__
#define __ERRSND_EXTERN extern
#else
#define __ERRSND_EXTERN
#endif

__ERRSND_EXTERN unsigned char g_ucSndModuleId
#if defined(__DeclareGlobalVariableErrSnd_h__)
= C_ucModuleNotInitialized
#endif
;

#endif
