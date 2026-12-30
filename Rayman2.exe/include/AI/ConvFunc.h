#if !defined(__CONV_FUNC_H__)
#define __CONV_FUNC_H__

#include "AI/Specif/AIOption.h"
#include "AI/TypePtr.h"

#define EXTERN_AI_DLL extern

enum tdeFuncId_;

EXTERN_AI_DLL char *szGetFunctionTypeInParamFromId(enum tdeFuncId_ eFuncId);
EXTERN_AI_DLL enum tdeFuncId_ fn_eGetNbFunc();
EXTERN_AI_DLL enum tdeFuncId_ fn_eFindFunctionIdFromScriptName(char *szFunction);
#define M_IsFuncIdValid(eFuncId) ((eFuncId)<fn_eGetNbFunc())
EXTERN_AI_DLL unsigned char fn_ucGetFunctionUltraOperator(enum tdeFuncId_ eFuncId);

	tdp_fn_p_stFunctionFunctionPtr fn_p_fn_pGetFunctionFunctionPtr(enum tdeFuncId_ eFuncId);

#undef EXTERN_AI_DLL

#endif
