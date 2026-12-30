#if !defined(__CONV_ACT_H__)
#define __CONV_ACT_H__

#include "AI/Specif/AIOption.h"
#include "AI/TypePtr.h"

#define EXTERN_AI_DLL extern

enum tdeMetaActionId_;

EXTERN_AI_DLL char *szGetMetaActionTypeInParamFromId(enum tdeMetaActionId_ eMetaActionId);

EXTERN_AI_DLL char *szFindMetaActionScriptNameFromId(enum tdeMetaActionId_ eMetaActionId);
EXTERN_AI_DLL enum tdeMetaActionId_ fn_eFindMetaActionIdFromScriptName(char *szMetaAction);
EXTERN_AI_DLL enum tdeMetaActionId_ fn_eGetNbMetaAction(void);
#define M_IsMetaActionIdValid(eMetaActionId) ((eMetaActionId)<fn_eGetNbMetaAction())

tdp_fn_p_stMetaActionInitFunctionPtr fn_p_fn_pGetMetaActionInitFunctionPtr(enum tdeMetaActionId_ eMetaActionId);
tdp_fn_ucMetaActionFunctionPtr fn_p_fn_pGetMetaActionFunctionPtr(enum tdeMetaActionId_ eMetaActionId);

#undef EXTERN_AI_DLL

#endif
