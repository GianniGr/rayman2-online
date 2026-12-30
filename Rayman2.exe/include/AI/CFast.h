#if !defined(_CFAST_H_)
#define _CFAST_H_

#include "AI/Specif/AIOption.h"

#include "AI.h"
#include "AI/TypePtr.h"
#include "AI/ConvCst.h"

#define CFast_lMaxTreeDepth 20

#define EXTERN_AI_DLL extern

typedef struct CFast_tdst_ArrayFunctions_
{

	void						(*mfnv_Function)(HIE_tdxHandleToSuperObject);
} CFast_tdst_ArrayFunctions;

typedef void (*CFast_EvalFunc)(void);

#define C_MAX_SIZE_FUNCTION_EDITOR_NAME 50
#define C_MAX_SIZE_FUNCTION_SCRIPT_NAME 41
#define C_MAX_FUNCTION_NB_IN_PARAM 6
#define C_MAX_FUNCTION_NB_OUT_PARAM 1
typedef struct tdstFunctionEntry_
{

    tdp_fn_p_stFunctionFunctionPtr p_fn_p_stFunctionFunction;
	unsigned char bUltraFunctionFlag;

} tdstFunctionEntry;
extern tdstFunctionEntry a_stFunctionTable[] ;

#define C_MAX_SIZE_KEYWORD_EDITOR_NAME 17
#define C_MAX_SIZE_KEYWORD_SCRIPT_NAME 14
#define C_MAX_KEYWORD_NB_IN_PARAM  3
#define C_MAX_KEYWORD_NB_OUT_PARAM 1

typedef struct tdstKeyWordEntry_
{

    tdp_fn_p_stKeyWordFunctionPtr p_fn_p_stKeyWordFunction;
} tdstKeyWordEntry;

extern tdstKeyWordEntry a_stKeyWordTable[] ;

#define C_MAX_SIZE_CONDITION_EDITOR_NAME 50
#define C_MAX_SIZE_CONDITION_SCRIPT_NAME 40
#define C_MAX_CONDITION_NB_PARAM 4

typedef struct tdstConditionEntry_
{

    tdp_fn_p_stConditionFunctionPtr p_fn_p_stConditionFunction;

	unsigned char bUltraCondtionFlag;

} tdstConditionEntry;

extern tdstConditionEntry a_stConditionTable[] ;

#define C_MAX_SIZE_META_ACTION_SCRIPT_NAME 37
#define C_MAX_SIZE_META_ACTION_EDITOR_NAME 80
#define C_MAX_NB_META_ACTION_PARAM		   C_MAX_NB_PARAM

typedef struct tdstMetaActionEntry_
{

    tdp_fn_p_stMetaActionInitFunctionPtr p_fn_p_stMetaActionInitFunction;

    tdp_fn_ucMetaActionFunctionPtr p_fn_ucMetaActionFunction;

    char szMetaActionTypeParam[C_MAX_NB_META_ACTION_PARAM+1];
} tdstMetaActionEntry;

extern tdstMetaActionEntry a_stMetaActionTable[] ;

#define C_MAX_SIZE_PROCEDURE_EDITOR_NAME 50
#define C_MAX_SIZE_PROCEDURE_SCRIPT_NAME 40

#define C_MAX_PROCEDURE_NB_PARAM 8

typedef struct tdstProcedureEntry_
{

    tdp_fn_p_stProcedureFunctionPtr p_fn_p_stProcedureFunction;
	unsigned char bUltraProcedureFlag;

} tdstProcedureEntry;

extern tdstProcedureEntry a_stProcedureTable[] ;

#define C_MAX_SIZE_OPERATOR_EDITOR_NAME 4
#define C_MAX_SIZE_OPERATOR_SCRIPT_NAME 26
#define C_MAX_OPERATOR_NB_IN_PARAM 2
#define C_MAX_OPERATOR_NB_OUT_PARAM 1

typedef struct tdstOperatorEntry_
{

    tdp_fn_p_stOperatorFunctionPtr p_fn_p_stOperatorFunction;
} tdstOperatorEntry;

extern tdstOperatorEntry a_stOperatorTable[] ;

typedef struct tdstTypeEntry_
{
  tdp_fn_p_stEvalTypePtr p_fn_p_stEvalTypePtr;
} tdstTypeEntry;

extern tdstTypeEntry a_stTypeTable[] ;

EXTERN_AI_DLL tdp_fn_p_stConditionFunctionPtr      CFast_g_p_fn_CondPtr ;
EXTERN_AI_DLL tdp_fn_p_stOperatorFunctionPtr       CFast_g_p_fn_OpPtr ;
EXTERN_AI_DLL tdp_fn_p_stProcedureFunctionPtr      CFast_g_p_fn_ProcPtr ;
EXTERN_AI_DLL tdp_fn_p_stFunctionFunctionPtr       CFast_g_p_fn_FuncPtr ;
EXTERN_AI_DLL tdp_fn_p_stKeyWordFunctionPtr        CFast_g_p_fn_KeyWordPtr ;
EXTERN_AI_DLL tdp_fn_p_stMetaActionInitFunctionPtr CFast_g_p_fn_MetaInitPtr ;
EXTERN_AI_DLL tdp_fn_ucMetaActionFunctionPtr       CFast_g_p_fn_MetaPtr ;

EXTERN_AI_DLL tdstGetSetParam                      CFast_g_a_stParam[CFast_lMaxTreeDepth] ;
EXTERN_AI_DLL tdstNodeInterpret                    CFast_g_a_stPseudoTree[7][CFast_lMaxTreeDepth] ;
EXTERN_AI_DLL long                                 CFast_g_a_lLong[CFast_lMaxTreeDepth] ;
EXTERN_AI_DLL tdeTypeInterpret                     CFast_g_aEvt2Eti[] ;
EXTERN_AI_DLL ACP_tdxBool                          CFast_g_bProcessReflex ;
EXTERN_AI_DLL ACP_tdxBool                          CFast_g_bMetaActionInRfx ;

EXTERN_AI_DLL char gcGlobAleat;
EXTERN_AI_DLL CFast_tdst_ArrayFunctions CFast_gast_ArrayFunctions[];
tdstNodeInterpret *fn_p_stEvalVector(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue) ;

#endif
