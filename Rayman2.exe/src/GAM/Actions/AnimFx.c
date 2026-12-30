#include "GAM.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH_flt.h"
#include "GAM/InitEnum.h"
#include "ERM/CpaError.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"
#include "GAM/ZeMem.h"
#include "GAM/Actions/AnimFx.h"

/* 0x00415430 */
unsigned long __cdecl fn_ulAnimEffectSizeOf(void)
{
 return(sizeof(struct tdstAnimEffect_));
}

void __cdecl fn_vAnimEffectInitValueSAI(MS_tdxHandleToAnimEffect h_AnimEffect);

/* 0x00415440 */
void __cdecl fn_vAnimEffectAlloc(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_AnimEffect!=NULL)
        M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

    p_stObject->h_AnimEffect = fn_h_AnimEffectRealAlloc();
    fn_vAnimEffectInitValueSAI(p_stObject->h_AnimEffect);
}

void __cdecl fn_vAnimEffectSetShiftPhase(MS_tdxHandleToAnimEffect h_AnimEffect, MTH3D_tdstVector _stVector);
void __cdecl fn_vAnimEffectSetShiftMax(MS_tdxHandleToAnimEffect h_AnimEffect, MTH3D_tdstVector _stVector);
void __cdecl fn_vAnimEffectSetShiftPlus(MS_tdxHandleToAnimEffect h_AnimEffect, MTH3D_tdstVector _stVector);

/* 0x004154C0 */
MS_tdxHandleToAnimEffect __cdecl fn_h_AnimEffectRealAlloc(void)
{
 MS_tdxHandleToAnimEffect h_AnimEffect;
 MTH3D_tdstVector stVector = { MTH_C_ZERO, MTH_C_ZERO, MTH_C_ZERO };

 h_AnimEffect = (MS_tdxHandleToAnimEffect)M_p_GameMallocInHLM(fn_ulAnimEffectSizeOf());
 fn_vAnimEffectSetShiftPhase(h_AnimEffect, stVector);
 fn_vAnimEffectSetShiftMax(h_AnimEffect, stVector);
 fn_vAnimEffectSetShiftPlus(h_AnimEffect, stVector);

 return(h_AnimEffect);
}

/* 0x403290 */
void __cdecl fn_vAnimEffectInitValueSAI(MS_tdxHandleToAnimEffect h_AnimEffect)
{

}

/* 0x403290 */
void __cdecl fn_vAnimEffectFreeInitValueSAI(MS_tdxHandleToAnimEffect h_AnimEffect)
{

}

/* 0x00415550 */
void __cdecl fn_vAnimEffectFree(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_AnimEffect==NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    fn_vAnimEffectFreeInitValueSAI(p_stObject->h_AnimEffect);
    M_GameFreeInHLM(p_stObject->h_AnimEffect);
}

/* 0x004155E0 */
void __cdecl fn_vAnimEffectDesinit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_AnimEffect==NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    switch(eObjectInit)
    {
    case OTI_ReinitTheMap:
        break;
    case OTI_MapLoaded:
        break;
    case OTI_PlayerDead:
        break;
    default:
        break;
    }
}

/* 0x00415650 */
void __cdecl fn_vAnimEffectCopyClone(struct tdstEngineObject_ * _p_stObjectDest, struct tdstEngineObject_ * _p_stObjectSrc)
{
    memcpy(_p_stObjectDest->h_AnimEffect,_p_stObjectSrc->h_AnimEffect,fn_ulAnimEffectSizeOf());
}

/* 0x00415680 */
void __cdecl fn_vAnimEffectSetShiftPhase(MS_tdxHandleToAnimEffect h_AnimEffect, MTH3D_tdstVector _stVector)
{
  h_AnimEffect->stShiftPhase = _stVector;
}

/* 0x004156A0 */
void __cdecl fn_vAnimEffectSetShiftMax(MS_tdxHandleToAnimEffect h_AnimEffect, MTH3D_tdstVector _stVector)
{
  h_AnimEffect->stShiftMax = _stVector;
}

/* 0x004156C0 */
void __cdecl fn_vAnimEffectSetShiftPlus(MS_tdxHandleToAnimEffect h_AnimEffect, MTH3D_tdstVector _stVector)
{
  h_AnimEffect->stShiftPlus = _stVector;
}
