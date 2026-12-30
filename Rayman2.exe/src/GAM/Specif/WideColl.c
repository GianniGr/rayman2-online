/*
 =======================================================================================
  Name        : WideColl.c
  Description : level data for targets with wide pointers: the collision set of a perso (its
                zone lists, activation lists, current activations and collider data), built
                from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the
                original engine's console loader: GAM/Specif/u_LdColl.c,
                fn_h_LoadCharacterCollSet)
 =======================================================================================
 */

#include <string.h>

#define D_ZdxStuff_StructureDefine

#include "GAM.h"
#include "MTH/MTH3D.h"
#include "GAM/ZdxStuff.h"
#include "GAM/Actions/CollSet.h"
#include "GAM/Specif/WideLoad.h"

/* tdstCollSet, retail layout (0x68 bytes) */
#define C_ulCollSetZddList              0x00
#define C_ulCollSetZdeList              0x04
#define C_ulCollSetZdmList              0x08
#define C_ulCollSetZdrList              0x0C
#define C_ulCollSetZddActivationList    0x10
#define C_ulCollSetZdeActivationList    0x14
#define C_ulCollSetZdmActivationList    0x18
#define C_ulCollSetZdrActivationList    0x1C
#define C_ulCollSetZddCurrentActivation 0x20
#define C_ulCollSetZdeCurrentActivation 0x24
#define C_ulCollSetZdrCurrentActivation 0x28
#define C_ulCollSetZdmCurrentActivation 0x2C
#define C_ulCollSetZddPriviligedZones   0x30
#define C_ulCollSetZdePriviligedZones   0x34
#define C_ulCollSetZdmPriviligedZones   0x38
#define C_ulCollSetZdrPriviligedZones   0x3C
#define C_ulCollSetCollComputeFrequency 0x40
#define C_ulCollSetCharacterPriority    0x41
#define C_ulCollSetCollisionFlag        0x42
#define C_ulCollSetColliderVectors      0x44    /* C_wCollsetNbCollisionVectors vectors */
#define C_ulCollSetColliderReals        0x5C    /* C_wCollsetNbCollisionReals reals */
#define C_ulCollSetColliderType         0x64
#define C_ulCollSetColliderPriority     0x65
#define C_ulCollSetColliderUnused       0x66

MS_tdxHandleToCollSet fn_h_LoadCharacterCollSet(SNA_tdxWideAddress _xCollSet, tdstEngineObject *p_stCharacter)
{
    MS_tdxHandleToCollSet h_CollSet;
    long lIndex;

    if (_xCollSet == 0)
        return NULL;
    h_CollSet = (MS_tdxHandleToCollSet)SNA_fn_p_vWideFind(_xCollSet, eWideKindCollSet);
    if (h_CollSet != NULL)
        return h_CollSet;
    h_CollSet = (MS_tdxHandleToCollSet)SNA_fn_p_vWideAlloc(_xCollSet, sizeof(tdstCollSet));
    if (h_CollSet == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xCollSet, eWideKindCollSet, h_CollSet);
    h_CollSet->hZddList = fn_h_LoadZdxArray(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZddList));
    h_CollSet->hZdeList = fn_h_LoadZdxArray(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdeList));
    h_CollSet->hZdmList = fn_h_LoadZdxArray(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdmList));
    h_CollSet->hZdrList = fn_h_LoadZdxArray(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdrList));
    h_CollSet->hZddActivationList = fn_h_LoadArrayOfZoneSet(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZddActivationList), p_stCharacter);
    h_CollSet->hZdeActivationList = fn_h_LoadArrayOfZoneSet(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdeActivationList), p_stCharacter);
    h_CollSet->hZdmActivationList = fn_h_LoadArrayOfZoneSet(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdmActivationList), p_stCharacter);
    h_CollSet->hZdrActivationList = fn_h_LoadArrayOfZoneSet(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdrActivationList), p_stCharacter);
    h_CollSet->hZddCurrentActivation =
        fn_p_stLoadActivationZone(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZddCurrentActivation));
    h_CollSet->hZdeCurrentActivation =
        fn_p_stLoadActivationZone(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdeCurrentActivation));
    h_CollSet->hZdrCurrentActivation =
        fn_p_stLoadActivationZone(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdrCurrentActivation));
    h_CollSet->hZdmCurrentActivation =
        fn_p_stLoadActivationZone(SNA_fn_xWideReadPointer(_xCollSet + C_ulCollSetZdmCurrentActivation));
    h_CollSet->ulFBZddPriviligedZones = SNA_fn_ulWideReadDword(_xCollSet + C_ulCollSetZddPriviligedZones);
    h_CollSet->ulFBZdePriviligedZones = SNA_fn_ulWideReadDword(_xCollSet + C_ulCollSetZdePriviligedZones);
    h_CollSet->ulFBZdmPriviligedZones = SNA_fn_ulWideReadDword(_xCollSet + C_ulCollSetZdmPriviligedZones);
    h_CollSet->ulFBZdrPriviligedZones = SNA_fn_ulWideReadDword(_xCollSet + C_ulCollSetZdrPriviligedZones);
    h_CollSet->ucCollComputeFrequency = SNA_fn_ucWideReadByte(_xCollSet + C_ulCollSetCollComputeFrequency);
    h_CollSet->ucCharacterPriority = SNA_fn_ucWideReadByte(_xCollSet + C_ulCollSetCharacterPriority);
    h_CollSet->ucCollisionFlag = SNA_fn_ucWideReadByte(_xCollSet + C_ulCollSetCollisionFlag);
    for (lIndex = 0; lIndex < C_wCollsetNbCollisionVectors; lIndex++)
    {
        SNA_tdxWideAddress xVector = _xCollSet + C_ulCollSetColliderVectors + 0x0C * lIndex;

        h_CollSet->stColliderInfo.a_stColliderVectors[lIndex].xX = SNA_fn_fWideReadFloat(xVector);
        h_CollSet->stColliderInfo.a_stColliderVectors[lIndex].xY = SNA_fn_fWideReadFloat(xVector + 4);
        h_CollSet->stColliderInfo.a_stColliderVectors[lIndex].xZ = SNA_fn_fWideReadFloat(xVector + 8);
    }
    for (lIndex = 0; lIndex < C_wCollsetNbCollisionReals; lIndex++)
        h_CollSet->stColliderInfo.a_xColliderReals[lIndex] =
            SNA_fn_fWideReadFloat(_xCollSet + C_ulCollSetColliderReals + 4 * lIndex);
    h_CollSet->stColliderInfo.ucColliderType = SNA_fn_ucWideReadByte(_xCollSet + C_ulCollSetColliderType);
    h_CollSet->stColliderInfo.ucColliderPriority = SNA_fn_ucWideReadByte(_xCollSet + C_ulCollSetColliderPriority);
    h_CollSet->stColliderInfo.a2_ucUnused[0] = SNA_fn_ucWideReadByte(_xCollSet + C_ulCollSetColliderUnused);
    h_CollSet->stColliderInfo.a2_ucUnused[1] = SNA_fn_ucWideReadByte(_xCollSet + C_ulCollSetColliderUnused + 1);
    return h_CollSet;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckCollSet(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToCollSet p_stN = (MS_tdxHandleToCollSet)_p_vNative;
    MS_tdxHandleToCollSet p_stE = (MS_tdxHandleToCollSet)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hZddList, eWideKindZdxList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdeList, eWideKindZdxList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdmList, eWideKindZdxList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdrList, eWideKindZdxList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZddActivationList, eWideKindCsaList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdeActivationList, eWideKindCsaList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdmActivationList, eWideKindCsaList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdrActivationList, eWideKindCsaList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZddCurrentActivation, eWideKindZoneSetList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdeCurrentActivation, eWideKindZoneSetList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdrCurrentActivation, eWideKindZoneSetList);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdmCurrentActivation, eWideKindZoneSetList);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulFBZddPriviligedZones);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulFBZdePriviligedZones);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulFBZdmPriviligedZones);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulFBZdrPriviligedZones);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucCollComputeFrequency);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucCharacterPriority);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucCollisionFlag);
    GAM_M_vWideCheckValue(p_stN, p_stE, stColliderInfo.a_stColliderVectors);
    GAM_M_vWideCheckValue(p_stN, p_stE, stColliderInfo.a_xColliderReals);
    GAM_M_vWideCheckValue(p_stN, p_stE, stColliderInfo.ucColliderType);
    GAM_M_vWideCheckValue(p_stN, p_stE, stColliderInfo.ucColliderPriority);
    GAM_M_vWideCheckValue(p_stN, p_stE, stColliderInfo.a2_ucUnused);
}
