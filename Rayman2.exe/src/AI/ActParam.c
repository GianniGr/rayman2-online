#include "AI/ActParam.h"
#include "GAM.h"
#include "AI/AI_Struc.h"
#include "AI/ActTable.h"

#define M_ActionParam(n) M_ActionTableParam((n),M_ActionTableCurrentEntry(n))

#define M_InternalSetActionParam(p_SuperObjPerso, ucN, Value, AccesMacro) \
  tdstIntelligence *p_stIntellOrReflex = M_GetIntellOrReflex(AI_M_stGetMindOfSuperObj((p_SuperObjPerso))); \
	AccesMacro(&M_ActionParam(p_stIntellOrReflex).a_uParam[(ucN)]) = (Value);

#define M_SetActionParam(p_SuperObjPerso, ucN, Value, AccesMacro) M_InternalSetActionParam(p_SuperObjPerso, ucN, Value, AccesMacro);

#define M_InternalGetActionParam(p_SuperObjPerso, ucN, AccesMacro) \
  tdstIntelligence *p_stIntellOrReflex = M_GetIntellOrReflex(AI_M_stGetMindOfSuperObj((p_SuperObjPerso))); \
return(AccesMacro(&M_ActionParam(p_stIntellOrReflex).a_uParam[(ucN)]));

#define M_GetActionParam(p_SuperObjPerso, ucN, DefaultReturnValue, AccesMacro) M_InternalGetActionParam(p_SuperObjPerso, ucN, AccesMacro);

/* 0x00487DC0 */
void __cdecl fn_vSetActionParamxValue(unsigned char ucN,
                                      HIE_tdxHandleToSuperObject p_SuperObjPerso, MTH_tdxReal xValue)
{
  M_SetActionParam(p_SuperObjPerso, ucN, xValue, M_tduGetSetParam_xValue);
}

/* 0x00487E10 */
MTH_tdxReal __cdecl fn_xGetActionParamxValue(unsigned char ucN,
                                             HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
  M_GetActionParam(p_SuperObjPerso, ucN, MTH_M_xLongToReal(0), M_tduGetSetParam_xValue);
}

/* 0x00487E60 */
long __cdecl fn_lGetActionParamlValue(unsigned char ucN,
                                      HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
  M_GetActionParam(p_SuperObjPerso, ucN, 0, M_tduGetSetParam_lValue);
}

/* 0x00487EA0 */
void __cdecl fn_vSetActionParamlValue(unsigned char ucN,
                                      HIE_tdxHandleToSuperObject p_SuperObjPerso, long lValue)
{
  M_SetActionParam(p_SuperObjPerso, ucN, lValue, M_tduGetSetParam_lValue);
}

/* 0x00487EF0 */
void __cdecl fn_vSetActionParamp_stVertex(unsigned char ucN,
                                          HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                          MTH3D_tdstVector *p_stVertex)
{
    tdstIntelligence *p_stIntellOrReflex = M_GetIntellOrReflex(AI_M_stGetMindOfSuperObj(p_SuperObjPerso));
    MTH3D_M_vCopyVector( &M_tduGetSetParam_stVertexValue(&M_ActionParam(p_stIntellOrReflex).a_uParam[ucN]), p_stVertex );
}

/* 0x00487F80 */
MTH3D_tdstVector *__cdecl fn_p_stGetActionParamp_stVertex(unsigned char ucN,
                                                          HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
  tdstIntelligence *p_stIntellOrReflex = M_GetIntellOrReflex(AI_M_stGetMindOfSuperObj(p_SuperObjPerso));
    return(&M_tduGetSetParam_stVertexValue(&M_ActionParam(p_stIntellOrReflex).a_uParam[ucN]) );
}

void __cdecl fn_vSetActionParamStateValue(unsigned char ucN,
                                          HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                          struct tdstState_ *hState)
{
  M_SetActionParam(p_SuperObjPerso, ucN, hState, M_tduGetSetParam_HandleToState);
}

struct tdstState_ *__cdecl fn_xGetActionParamStateValue(unsigned char ucN,
                                                       HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
  M_GetActionParam(p_SuperObjPerso, ucN, NULL, M_tduGetSetParam_HandleToState);
}
