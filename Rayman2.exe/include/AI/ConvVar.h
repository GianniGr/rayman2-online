#if !defined(__CONV_VAR_H__)
#define __CONV_VAR_H__

#include "AI/Specif/AIOption.h"
#include "AI/TypePtr.h"
#include "AI/EnumVar.h"
#include "SAI/SAI_Enum.h"
#include "GAM/InitEnum.h"

#define EXTERN_AI_DLL extern

enum tdeVariableType_;

tdp_fn_ucGetDsgVarFunctionPtr fn_p_fn_pGetDsgVarGetFunctionPtr(enum tdeDsgVarTypeId_ eDsgVarTypeId);
tdp_fn_ucSetDsgVarFunctionPtr fn_p_fn_pGetDsgVarSetFunctionPtr(enum tdeDsgVarTypeId_ eDsgVarTypeId);

EXTERN_AI_DLL enum tdeVariableType_ fn_GetDsgVarType(enum tdeDsgVarTypeId_ eDsgVarTypeId);
EXTERN_AI_DLL enum tdeDsgVarTypeId_ fn_eFindDsgVarTypeIdFromScriptName(char *szDsgVarType);
EXTERN_AI_DLL enum tdeDsgVarTypeId_ fn_eGetNbDsgVarType();
#define M_IsDsgVarTypeIdValid(eDsgVarTypeId) ((eDsgVarTypeId)<fn_eGetNbDsgVarType())

EXTERN_AI_DLL unsigned char fn_ucDefaultSaveTypeNumber();
EXTERN_AI_DLL unsigned char fn_ucGetSaveTypeNumber();
EXTERN_AI_DLL char *fn_szFindScriptNameFromSaveTypeNumber(unsigned char ucSaveTypeNumber);

	EXTERN_AI_DLL SAI_tdeFlags fn_eFindSaveTypeFromScriptName(char *szSaveType, char *_p_szPersoName, unsigned char _ucVarId);
	EXTERN_AI_DLL SAI_tdeFlags fn_eFindSaveTypeFromSaveTypeNumber(unsigned char ucSaveTypeNumber);

EXTERN_AI_DLL unsigned char fn_ucDefaultInitTypeNumber();
EXTERN_AI_DLL unsigned char fn_ucGetInitTypeNumber();
EXTERN_AI_DLL char *fn_szFindScriptNameFromInitTypeNumber(unsigned char ucInitTypeNumber);

	EXTERN_AI_DLL enum tdeObjectTreeInit_ fn_eFindInitTypeFromScriptName(char *szInitType);
	EXTERN_AI_DLL enum tdeObjectTreeInit_ fn_eFindInitTypeFromInitTypeNumber(unsigned char ucInitTypeNumber);

#undef EXTERN_AI_DLL

#endif
