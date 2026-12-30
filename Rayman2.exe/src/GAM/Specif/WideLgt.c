/*
 =======================================================================================
  Name        : WideLgt.c
  Description : level data for targets with wide pointers: the light of a perso, built from
                the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the
                original engine's console loader: GAM/Specif/u_LdLgt.c, fn_h_LoadCharacterLight)

  The GLI light through its loader (GLI/Specif/WideLight.c); the light's element in its sector's light
  list comes through the sector's loader (SCT/Specif/WideSct.c).
 =======================================================================================
 */

#include <string.h>

#define D_MSLight_StructureDefine

#include "GAM.h"
#include "MTH/MTH3D.h"
#include "GAM/Actions/MSlight.h"
#include "GAM/Specif/WideLoad.h"

/* tdstMSLight, retail layout (0x40 bytes) */
#define C_ulMSLightLocalLight           0x00
#define C_ulMSLightOnlyLocalLight       0x01
#define C_ulMSLightGiroPhare            0x02
#define C_ulMSLightPulsing              0x03
#define C_ulMSLightOffsetVect           0x04
#define C_ulMSLightAngle                0x10
#define C_ulMSLightStepGiro             0x1C
#define C_ulMSLightStepPulse            0x20
#define C_ulMSLightMaxRangePulse        0x24
#define C_ulMSLightGiroAngle            0x28
#define C_ulMSLightLight                0x2C
#define C_ulMSLightVisuLight            0x30
#define C_ulMSLightLightInSector        0x34
#define C_ulMSLightNbRLIUse             0x38
#define C_ulMSLightFirstRLI             0x39
#define C_ulMSLightSecondRLI            0x3A
#define C_ulMSLightBlendPercent         0x3C

static void fn_vReadVector(MTH3D_tdstVector *p_stVector, SNA_tdxWideAddress xAddress)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVector->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

MS_tdxHandleToMSLight fn_h_LoadCharacterLight(SNA_tdxWideAddress _xMSLight)
{
    MS_tdxHandleToMSLight h_MSLight;

    if (_xMSLight == 0)
        return NULL;
    h_MSLight = (MS_tdxHandleToMSLight)SNA_fn_p_vWideFind(_xMSLight, eWideKindMSLight);
    if (h_MSLight != NULL)
        return h_MSLight;
    h_MSLight = (MS_tdxHandleToMSLight)SNA_fn_p_vWideAlloc(_xMSLight, sizeof(struct tdstMSLight_));
    if (h_MSLight == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xMSLight, eWideKindMSLight, h_MSLight);
    h_MSLight->bLocalLight = SNA_fn_ucWideReadByte(_xMSLight + C_ulMSLightLocalLight);
    h_MSLight->bOnlyLocalLight = SNA_fn_ucWideReadByte(_xMSLight + C_ulMSLightOnlyLocalLight);
    h_MSLight->bGiroPhare = SNA_fn_ucWideReadByte(_xMSLight + C_ulMSLightGiroPhare);
    h_MSLight->bPulsing = SNA_fn_ucWideReadByte(_xMSLight + C_ulMSLightPulsing);
    fn_vReadVector(&h_MSLight->stOffsetVect, _xMSLight + C_ulMSLightOffsetVect);
    fn_vReadVector(&h_MSLight->stAngle, _xMSLight + C_ulMSLightAngle);
    h_MSLight->xStepGiro = SNA_fn_fWideReadFloat(_xMSLight + C_ulMSLightStepGiro);
    h_MSLight->xStepPulse = SNA_fn_fWideReadFloat(_xMSLight + C_ulMSLightStepPulse);
    h_MSLight->xMaxRangePulse = SNA_fn_fWideReadFloat(_xMSLight + C_ulMSLightMaxRangePulse);
    h_MSLight->xGiroAngle = SNA_fn_fWideReadFloat(_xMSLight + C_ulMSLightGiroAngle);
    h_MSLight->p_stLight = fn_p_stLoadStaticLight(SNA_fn_xWideReadPointer(_xMSLight + C_ulMSLightLight));
    h_MSLight->p_stVisuLight = fn_h_LoadGeometricObject(SNA_fn_xWideReadPointer(_xMSLight + C_ulMSLightVisuLight));
    h_MSLight->hLightInSector = SECT_fn_hWideLoadDNMLightNode(SNA_fn_xWideReadPointer(_xMSLight + C_ulMSLightLightInSector));
    h_MSLight->ucNbRLIUse = SNA_fn_ucWideReadByte(_xMSLight + C_ulMSLightNbRLIUse);
    h_MSLight->ucFirstRLI = SNA_fn_ucWideReadByte(_xMSLight + C_ulMSLightFirstRLI);
    h_MSLight->ucSecondRLI = SNA_fn_ucWideReadByte(_xMSLight + C_ulMSLightSecondRLI);
    h_MSLight->ucBlendPercent = SNA_fn_fWideReadFloat(_xMSLight + C_ulMSLightBlendPercent);
    return h_MSLight;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckMSLight(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToMSLight p_stN = (MS_tdxHandleToMSLight)_p_vNative;
    MS_tdxHandleToMSLight p_stE = (MS_tdxHandleToMSLight)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, bLocalLight);
    GAM_M_vWideCheckValue(p_stN, p_stE, bOnlyLocalLight);
    GAM_M_vWideCheckValue(p_stN, p_stE, bGiroPhare);
    GAM_M_vWideCheckValue(p_stN, p_stE, bPulsing);
    GAM_M_vWideCheckValue(p_stN, p_stE, stOffsetVect);
    GAM_M_vWideCheckValue(p_stN, p_stE, stAngle);
    GAM_M_vWideCheckValue(p_stN, p_stE, xStepGiro);
    GAM_M_vWideCheckValue(p_stN, p_stE, xStepPulse);
    GAM_M_vWideCheckValue(p_stN, p_stE, xMaxRangePulse);
    GAM_M_vWideCheckValue(p_stN, p_stE, xGiroAngle);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stLight, eWideKindLight);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stVisuLight, eWideKindGeometricObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hLightInSector, eWideKindSectDNMLightNode);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNbRLIUse);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucFirstRLI);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucSecondRLI);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucBlendPercent);
}
