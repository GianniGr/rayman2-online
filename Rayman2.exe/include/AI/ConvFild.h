#if !defined(__CONV_FILD_H__)
#define __CONV_FILD_H__

#include "AI/Specif/AIOption.h"
#include "AI/EnumFild.h"
#include "AI/TypePtr.h"

#define EXTERN_AI_DLL extern

enum tdeVariableType_;

EXTERN_AI_DLL enum tdeVariableType_ fn_eGetFieldType(enum tdeFieldId_ eFieldId);
enum tdeFieldTypeId_ fn_eGetEngineFieldType(enum tdeFieldId_ eFieldId);
EXTERN_AI_DLL enum tdeFieldId_ fn_eFindFieldIdFromScriptName(char *szField);
EXTERN_AI_DLL enum tdeFieldId_ fn_eGetNbField(void);
#define M_IsFieldIdValid(eFieldId) ((eFieldId)<fn_eGetNbField())

tdp_fn_vGetTypeFunctionPtr fn_p_fn_pGetFieldTypeGetFunctionPtr(enum tdeFieldTypeId_ eFieldTypeId);
tdp_fn_vSetTypeFunctionPtr fn_p_fn_pGetFieldTypeSetFunctionPtr(enum tdeFieldTypeId_ eFieldTypeId);
tdp_fn_cGetFunctionPtr fn_p_fn_pGetFieldGetFunctionPtr(enum tdeFieldId_ eFieldId);
tdp_fn_cSetFunctionPtr fn_p_fn_pGetFieldSetFunctionPtr(enum tdeFieldId_ eFieldId);

#undef EXTERN_AI_DLL

#endif
