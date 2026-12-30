#if !defined(__CONV_PROC_H__)
#define __CONV_PROC_H__

#include "AI/Specif/AIOption.h"
#include "AI/TypePtr.h"

#define EXTERN_AI_DLL extern

enum tdeProcedureId_;

EXTERN_AI_DLL char *szFindProcedureScriptNameFromId(enum tdeProcedureId_ eProcedureId);
EXTERN_AI_DLL enum tdeProcedureId_ fn_eFindProcedureIdFromScriptName(char *szFunction);
EXTERN_AI_DLL enum tdeProcedureId_ fn_eGetNbProcedure();
#define M_IsProcedureIdValid(eProcId) ((eProcId) < fn_eGetNbProcedure())
EXTERN_AI_DLL unsigned char fn_ucGetProcedureUltraOperator(enum tdeProcedureId_ eProcId);

	tdp_fn_p_stProcedureFunctionPtr fn_p_fn_pGetProcedureFunctionPtr(enum tdeProcedureId_ eProcedureId);

#undef EXTERN_AI_DLL

#endif
