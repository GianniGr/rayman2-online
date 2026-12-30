/*
 =======================================================================================
  Name        : WideLight.c
  Description : level data for targets with wide pointers: the lights, built from the 32-bit
                images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original engine's
                console loader: GLI/Specif/LgtLoad.c, fn_p_stLoadStaticLight)

  One loader for every light the images hold: a sector's static lights and DNM lights and a
  perso's light (tdstMSLight), and the scripts' light parameters. The console loader creates
  the light (GLI_xCreateLight) and sets it from its record; the PC's image holds the light
  itself, so every field is read at its retail offset, the matrix in place. The z-buffer
  maps are not loaded (their size is not stored in the light): deferred, counted by the check.
 =======================================================================================
 */

#include <string.h>

#include "POS.h"
#include "GLI/light_st.h"
#include "GAM/Specif/WideLoad.h"

/* GLI_tdstLight, retail layout (0x100 bytes) */
#define C_ulLightOnOff                  0x00
#define C_ulLightThisLightIsZBuffered   0x04
#define C_ulLightTypeOfLight            0x08
#define C_ulLightFar                    0x0C
#define C_ulLightNear                   0x10
#define C_ulLightLittleAlpha            0x14
#define C_ulLightBigAlpha               0x18
#define C_ulLightLittleTangent          0x1C
#define C_ulLightBigTangent             0x20
#define C_ulLightMatrix                 0x24    /* POS_tdstCompletePosition, 0x58 */
#define C_ulLightZBufferSizeX           0x7C    /* GLI_tdstZBufferForLight, 0x18 */
#define C_ulLightZBufferSizeY           0x80
#define C_ulLightZBufferCoefX           0x84
#define C_ulLightZBufferCoefY           0x88
#define C_ulLightZBufferMap             0x8C
#define C_ulLightZBufferMiddleMap       0x90
#define C_ulLightColor                  0x94
#define C_ulLightValid                  0xA4
#define C_ulLightObjectLighted          0xA5
#define C_ulLightIsPainting             0xA6
#define C_ulLightIsAlpha                0xA7
#define C_ulLightInterMinPos            0xA8
#define C_ulLightExterMinPos            0xB4
#define C_ulLightInterMaxPos            0xC0
#define C_ulLightExterMaxPos            0xCC
#define C_ulLightCenterBox              0xD8
#define C_ulLightRadius                 0xE4
#define C_ulLightIntensityMin           0xE8
#define C_ulLightIntensityMax           0xEC
#define C_ulLightBackgroundColor        0xF0
#define C_ulMatrixDwords                (0x58 / 4)

static void fn_vReadVector(MTH3D_tdstVector *p_stVector, SNA_tdxWideAddress xAddress)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVector->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

static void fn_vReadColor(GEO_tdstColor *p_stColor, SNA_tdxWideAddress xAddress)
{
    p_stColor->xR = SNA_fn_fWideReadFloat(xAddress);
    p_stColor->xG = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stColor->xB = SNA_fn_fWideReadFloat(xAddress + 8);
    p_stColor->xA = SNA_fn_fWideReadFloat(xAddress + 12);
}

struct GLI_tdstLight_ *fn_p_stLoadStaticLight(SNA_tdxWideAddress _xLight)
{
    struct GLI_tdstLight_ *p_stLight;
    unsigned long a_ulDword[C_ulMatrixDwords];
    unsigned long ulDword;

    if (_xLight == 0)
        return NULL;
    p_stLight = (struct GLI_tdstLight_ *)SNA_fn_p_vWideFind(_xLight, eWideKindLight);
    if (p_stLight != NULL)
        return p_stLight;
    p_stLight = (struct GLI_tdstLight_ *)SNA_fn_p_vWideAlloc(_xLight, sizeof(struct GLI_tdstLight_));
    if (p_stLight == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xLight, eWideKindLight, p_stLight);
    p_stLight->b_lOnOff = SNA_fn_lWideReadLong(_xLight + C_ulLightOnOff);
    p_stLight->bThisLightIsZBuffered = SNA_fn_lWideReadLong(_xLight + C_ulLightThisLightIsZBuffered);
    p_stLight->lTypeOfLight = SNA_fn_lWideReadLong(_xLight + C_ulLightTypeOfLight);
    p_stLight->xFar = SNA_fn_fWideReadFloat(_xLight + C_ulLightFar);
    p_stLight->xNear = SNA_fn_fWideReadFloat(_xLight + C_ulLightNear);
    p_stLight->xLittleAlpha = SNA_fn_fWideReadFloat(_xLight + C_ulLightLittleAlpha);
    p_stLight->xBigAlpha = SNA_fn_fWideReadFloat(_xLight + C_ulLightBigAlpha);
    p_stLight->xLittleTangent = SNA_fn_fWideReadFloat(_xLight + C_ulLightLittleTangent);
    p_stLight->xBigTangent = SNA_fn_fWideReadFloat(_xLight + C_ulLightBigTangent);
    for (ulDword = 0; ulDword < C_ulMatrixDwords; ulDword++)
        a_ulDword[ulDword] = SNA_fn_ulWideReadDword(_xLight + C_ulLightMatrix + 4 * ulDword);
    HIE_fn_vWideMatrixFromDwords(&p_stLight->stMatrix, a_ulDword);
    p_stLight->stZBuffer.lSizeX = SNA_fn_lWideReadLong(_xLight + C_ulLightZBufferSizeX);
    p_stLight->stZBuffer.lSizeY = SNA_fn_lWideReadLong(_xLight + C_ulLightZBufferSizeY);
    p_stLight->stZBuffer.xCoefX = SNA_fn_fWideReadFloat(_xLight + C_ulLightZBufferCoefX);
    p_stLight->stZBuffer.xCoefY = SNA_fn_fWideReadFloat(_xLight + C_ulLightZBufferCoefY);
    /* the z-buffer maps: deferred */
    fn_vReadColor(&p_stLight->stColor, _xLight + C_ulLightColor);
    p_stLight->bValid = SNA_fn_ucWideReadByte(_xLight + C_ulLightValid);
    p_stLight->ucObjectLighted = SNA_fn_ucWideReadByte(_xLight + C_ulLightObjectLighted);
    p_stLight->bIsPainting = SNA_fn_ucWideReadByte(_xLight + C_ulLightIsPainting);
    p_stLight->ucIsAlpha = SNA_fn_ucWideReadByte(_xLight + C_ulLightIsAlpha);
    fn_vReadVector(&p_stLight->xInter_Min_Pos, _xLight + C_ulLightInterMinPos);
    fn_vReadVector(&p_stLight->xExter_Min_Pos, _xLight + C_ulLightExterMinPos);
    fn_vReadVector(&p_stLight->xInter_Max_Pos, _xLight + C_ulLightInterMaxPos);
    fn_vReadVector(&p_stLight->xExter_Max_Pos, _xLight + C_ulLightExterMaxPos);
    fn_vReadVector(&p_stLight->xCenterBox, _xLight + C_ulLightCenterBox);
    p_stLight->xRadius = SNA_fn_fWideReadFloat(_xLight + C_ulLightRadius);
    p_stLight->xIntensity_Min = SNA_fn_fWideReadFloat(_xLight + C_ulLightIntensityMin);
    p_stLight->xIntensity_Max = SNA_fn_fWideReadFloat(_xLight + C_ulLightIntensityMax);
    fn_vReadColor(&p_stLight->stBackgroundColor, _xLight + C_ulLightBackgroundColor);
    return p_stLight;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GLI_fn_vWideCheckLight(void *_p_vNative, void *_p_vEngine)
{
    struct GLI_tdstLight_ *p_stN = (struct GLI_tdstLight_ *)_p_vNative;
    struct GLI_tdstLight_ *p_stE = (struct GLI_tdstLight_ *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, b_lOnOff);
    GAM_M_vWideCheckValue(p_stN, p_stE, bThisLightIsZBuffered);
    GAM_M_vWideCheckValue(p_stN, p_stE, lTypeOfLight);
    GAM_M_vWideCheckValue(p_stN, p_stE, xFar);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNear);
    GAM_M_vWideCheckValue(p_stN, p_stE, xLittleAlpha);
    GAM_M_vWideCheckValue(p_stN, p_stE, xBigAlpha);
    GAM_M_vWideCheckValue(p_stN, p_stE, xLittleTangent);
    GAM_M_vWideCheckValue(p_stN, p_stE, xBigTangent);
    GAM_M_vWideCheckValue(p_stN, p_stE, stMatrix);
    GAM_M_vWideCheckValue(p_stN, p_stE, stZBuffer.lSizeX);
    GAM_M_vWideCheckValue(p_stN, p_stE, stZBuffer.lSizeY);
    GAM_M_vWideCheckValue(p_stN, p_stE, stZBuffer.xCoefX);
    GAM_M_vWideCheckValue(p_stN, p_stE, stZBuffer.xCoefY);
    GAM_M_vWideCheckDeferred(p_stE, stZBuffer.p_xZBufferMap);
    GAM_M_vWideCheckDeferred(p_stE, stZBuffer.p_xMiddleZBufferMap);
    GAM_M_vWideCheckValue(p_stN, p_stE, stColor);
    GAM_M_vWideCheckValue(p_stN, p_stE, bValid);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucObjectLighted);
    GAM_M_vWideCheckValue(p_stN, p_stE, bIsPainting);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucIsAlpha);
    GAM_M_vWideCheckValue(p_stN, p_stE, xInter_Min_Pos);
    GAM_M_vWideCheckValue(p_stN, p_stE, xExter_Min_Pos);
    GAM_M_vWideCheckValue(p_stN, p_stE, xInter_Max_Pos);
    GAM_M_vWideCheckValue(p_stN, p_stE, xExter_Max_Pos);
    GAM_M_vWideCheckValue(p_stN, p_stE, xCenterBox);
    GAM_M_vWideCheckValue(p_stN, p_stE, xRadius);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIntensity_Min);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIntensity_Max);
    GAM_M_vWideCheckValue(p_stN, p_stE, stBackgroundColor);
}
