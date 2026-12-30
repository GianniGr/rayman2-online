#ifndef AI_STRUC_H
#define AI_STRUC_H

#include "AI/Specif/AIOption.h"

typedef struct AI_tdstAIModel_
{
    struct tdstScriptAI_    *p_stScriptAIIntell;
    struct tdstScriptAI_    *p_stScriptAIReflex;
    struct tdstDsgVar_      *p_stDsgVar;
    struct tdstListOfMacro_ *p_stListOfMacro;
    unsigned char               ucSecondPassDone;

} AI_tdstAIModel;

#define AI_M_p_stGetIntelligenceScriptAIModel(p_stModel)		    ((p_stModel)->p_stScriptAIIntell)
#define AI_M_SetIntelligenceScriptAIModel(p_stModel, p_stScriptAI)	(AI_M_p_stGetIntelligenceScriptAIModel(p_stModel) = p_stScriptAI)

#define AI_M_p_stGetReflexScriptAIModel(p_stModel)			        ((p_stModel)->p_stScriptAIReflex)
#define AI_M_SetReflexScriptAIModel(p_stModel, p_stScriptAI)		(AI_M_p_stGetReflexScriptAIModel(p_stModel) = p_stScriptAI)

#define AI_M_p_stGetDsgVarAIModel(p_stModel)                        ((p_stModel)->p_stDsgVar)
#define AI_M_SetDsgVarAIModel(p_stModel,p_stDsgVar)                 (AI_M_p_stGetDsgVarAIModel(p_stModel) = p_stDsgVar)

#define AI_M_p_stGetListOfMacroAIModel(p_stModel)                   ((p_stModel)->p_stListOfMacro)
#define AI_M_SetListOfMacroAIModel(p_stModel, p_ListOfMacro)        (AI_M_p_stGetListOfMacroAIModel(p_stModel) = p_ListOfMacro)

#define AI_M_ucGetSecondPassDone(p_stModel)                         ((p_stModel)->ucSecondPassDone)
#define AI_M_SetSecondPassDone(p_stModel, ucDone)                   (AI_M_ucGetSecondPassDone(p_stModel) = ucDone)

typedef struct AI_tdstMind_
{
	struct AI_tdstAIModel_   *p_stAIModel;
    struct tdstIntelligence_ *p_stIntelligence;

    struct tdstIntelligence_ *p_stReflex;
	struct tdstDsgMem_       *p_stDsgMem;

	ACP_tdxBool              bDoingIntel;

} AI_tdstMind;

#define AI_M_szGetSuperObjectName(p_stSupObj) (fn_szFindPersonalTypeNameOfPersonalType(M_ObjectGetPersonalType(M_GetEngineObject(p_stSupObj))))

#define AI_M_bGetDoingIntel(p_stMind)                   ((p_stMind)->bDoingIntel)
#define AI_M_SetDoingIntel(p_stMind, DoingIntel)        ((p_stMind)->bDoingIntel = (DoingIntel))

#define AI_M_p_stGetAIModel(p_stMind)					((p_stMind)->p_stAIModel)
#define AI_M_SetAIModel(p_stMind, p_stModel)			((p_stMind)->p_stAIModel = (p_stModel))

#define AI_M_p_stGetIntelligence(p_stMind)              ((p_stMind)->p_stIntelligence)
#define AI_M_SetIntelligence(p_stMind, p_stInt)         (AI_M_p_stGetIntelligence(p_stMind) = (p_stInt))

#define AI_M_p_stGetReflex(p_stMind)                    ((p_stMind)->p_stReflex)
#define AI_M_SetReflex(p_stMind, p_stRefl)              (AI_M_p_stGetReflex(p_stMind) = (p_stRefl))

#define AI_M_p_stGetDsgMem(p_stMind)                    ((p_stMind)->p_stDsgMem)
#define AI_M_SetDsgMem(p_stMind, p_cDsgMem)             (AI_M_p_stGetDsgMem(p_stMind) = (p_cDsgMem))

#define AI_M_p_stGetDsgVar(p_stMind)                    (AI_M_p_stGetAIModel(p_stMind)->p_stDsgVar)
#define AI_M_SetDsgVar(p_stMind, p_stDsgVar)            (AI_M_p_stGetDsgVar(p_stMind) = (p_stDsgVar))

#define M_GetIntellOrReflex(p_stMind) (AI_M_bGetDoingIntel(p_stMind) ? AI_M_p_stGetIntelligence(p_stMind) : AI_M_p_stGetReflex(p_stMind))

#endif
