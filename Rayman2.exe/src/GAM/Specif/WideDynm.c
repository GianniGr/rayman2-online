/*
 =======================================================================================
  Name        : WideDynm.c
  Description : level data for targets with wide pointers: the dynamics of a perso (its
                mechanics: dynamics by size, report, parsing data), built from the 32-bit
                images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original engine's
                console loader: GAM/Specif/u_LdDynm.c, fn_h_LoadCharacterDyn)

  The console allocates the dynamics at the size its record names (fn_v_DynamicAlloc); the
  PC's image holds the dynamics at that size, which its end flags name (DNM_C_AdvancedSize,
  DNM_C_ComplexSize): the native one is allocated at the same size.
 =======================================================================================
 */

#include <string.h>

#include "MEC.h"
#include "MEC/dnmdynam.h"
#include "POS.h"
#include "GAM/Specif/WideLoad.h"

/* MS_tdstDynam, retail layout (0x0C bytes) */
#define C_ulDynamDynamics               0x00
#define C_ulDynamParsingDatas           0x04
#define C_ulDynamUsedMechanics          0x08

/* DNM_tdstParsingDatas, retail layout (0x1C bytes) */
#define C_ulParsingPosition             0x00
#define C_ulParsingOutAlpha             0x0C
#define C_ulParsingVector               0x10

/* DNM_tdstDynamicsBaseBlock, retail layout (0x154 bytes) */
#define C_ulBaseObjectType              0x000
#define C_ulBaseCurrentIdCard           0x004
#define C_ulBaseFlags                   0x008
#define C_ulBaseEndFlags                0x00C
#define C_ulBaseGravity                 0x010
#define C_ulBaseSlopeLimit              0x014
#define C_ulBaseCosSlope                0x018
#define C_ulBaseSlide                   0x01C
#define C_ulBaseRebound                 0x020
#define C_ulBaseImposeSpeed             0x024
#define C_ulBaseProposeSpeed            0x030
#define C_ulBasePreviousSpeed           0x03C
#define C_ulBaseScale                   0x048
#define C_ulBaseSpeedAnim               0x054
#define C_ulBaseSafeTranslation         0x060
#define C_ulBaseAddTranslation          0x06C
#define C_ulBasePreviousMatrix          0x078   /* POS_tdstCompletePosition */
#define C_ulBaseCurrentMatrix           0x0D0   /* POS_tdstCompletePosition */
#define C_ulBaseImposeRotationMatrix    0x128   /* MTH3D_tdstMatrix */
#define C_ulBaseNbFrame                 0x14C
#define C_ulBaseReport                  0x150

/* DNM_tdstDynamicsAdvancedBlock, retail layout (0x88 bytes, after the base block) */
#define C_ulAdvancedBlock               0x154
#define C_ulAdvancedInertiaX            0x00
#define C_ulAdvancedInertiaY            0x04
#define C_ulAdvancedInertiaZ            0x08
#define C_ulAdvancedStreamPrority       0x0C
#define C_ulAdvancedStreamFactor        0x10
#define C_ulAdvancedSlideFactorX        0x14
#define C_ulAdvancedSlideFactorY        0x18
#define C_ulAdvancedSlideFactorZ        0x1C
#define C_ulAdvancedPreviousSlide       0x20
#define C_ulAdvancedMaxSpeed            0x24
#define C_ulAdvancedStreamSpeed         0x30
#define C_ulAdvancedAddSpeed            0x3C
#define C_ulAdvancedLimit               0x48
#define C_ulAdvancedCollisionTranslation 0x54
#define C_ulAdvancedInertiaTranslation  0x60
#define C_ulAdvancedGroundNormal        0x6C
#define C_ulAdvancedWallNormal          0x78
#define C_ulAdvancedCollideCounter      0x84

/* DNM_tdstDynamicsComplexBlock, retail layout (0x15C bytes, after the advanced block) */
#define C_ulComplexBlock                0x1DC
#define C_ulComplexTiltIntensity        0x000
#define C_ulComplexTiltInertia          0x004
#define C_ulComplexTiltOrigin           0x008
#define C_ulComplexTiltAngle            0x00C
#define C_ulComplexHangingLimit         0x010
#define C_ulComplexContact              0x014
#define C_ulComplexFallTranslation      0x020
#define C_ulComplexExternalDatas        0x02C   /* tdstMACDPID */
#define C_ulComplexPlatform             0x0A8
#define C_ulComplexAbsolutePreviousMatrix 0x0AC /* POS_tdstCompletePosition */
#define C_ulComplexPrevPreviousMatrix   0x104   /* POS_tdstCompletePosition */

/* tdstMACDPID, retail layout (0x7C bytes) */
#define C_ulMACDPIDData0                0x00
#define C_ulMACDPIDData1                0x04
#define C_ulMACDPIDData2                0x10
#define C_ulMACDPIDData3Vector          0x1C
#define C_ulMACDPIDData3                0x28
#define C_ulMACDPIDData4                0x2C
#define C_ulMACDPIDData5                0x30
#define C_ulMACDPIDData6                0x34    /* angle, axis */
#define C_ulMACDPIDData7                0x44    /* angle, axis */
#define C_ulMACDPIDData8                0x54
#define C_ulMACDPIDData9                0x56
#define C_ulMACDPIDData10               0x58
#define C_ulMACDPIDData11               0x64
#define C_ulMACDPIDData12               0x68
#define C_ulMACDPIDData13               0x74
#define C_ulMACDPIDData14               0x78

/* DNM_tdstReport, retail layout (0x16C bytes) */
#define C_ulReportPrevSurfaceState      0x000
#define C_ulReportCurrSurfaceState      0x004
#define C_ulReportObstacle              0x008   /* six DNM_tdstObstacle: obstacle, ground, wall, character, water, ceil */
#define C_ulReportAbsolutePrevSpeed     0x0F8   /* four MTH_tdstMove: prev/curr speed, prev/curr position */
#define C_ulReportBitField              0x168
#define C_ulSizeofObstacle              0x28
#define C_ulSizeofMove                  0x1C

/* DNM_tdstObstacle, retail layout (0x28 bytes) */
#define C_ulObstacleRate                0x00
#define C_ulObstacleNorm                0x04
#define C_ulObstacleContact             0x10
#define C_ulObstacleMyMaterial          0x1C
#define C_ulObstacleCollidedMaterial    0x20
#define C_ulObstacleSupObj              0x24

/* MTH_tdstMove, retail layout (0x1C bytes) */
#define C_ulMoveLinear                  0x00
#define C_ulMoveAngle                   0x0C
#define C_ulMoveAxis                    0x10

static void fn_vReadVector(MTH3D_tdstVector *p_stVector, SNA_tdxWideAddress xAddress)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVector->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

static void fn_vReadMatrix(POS_tdstCompletePosition *p_stMatrix, SNA_tdxWideAddress xAddress)
{
    unsigned long a_ulDword[sizeof(POS_tdstCompletePosition) / 4];
    unsigned long ulDword;

    for (ulDword = 0; ulDword < 0x58 / 4; ulDword++)
        a_ulDword[ulDword] = SNA_fn_ulWideReadDword(xAddress + 4 * ulDword);
    HIE_fn_vWideMatrixFromDwords(p_stMatrix, a_ulDword);
}

static void fn_vReadObstacle(DNM_tdstObstacle *p_stObstacle, SNA_tdxWideAddress xAddress)
{
    p_stObstacle->m_xRate = SNA_fn_fWideReadFloat(xAddress + C_ulObstacleRate);
    fn_vReadVector(&p_stObstacle->m_stNorm, xAddress + C_ulObstacleNorm);
    fn_vReadVector(&p_stObstacle->m_stContact, xAddress + C_ulObstacleContact);
    p_stObstacle->hMyMaterial = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(xAddress + C_ulObstacleMyMaterial));
    p_stObstacle->hCollidedMaterial =
        fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(xAddress + C_ulObstacleCollidedMaterial));
    p_stObstacle->mp_stSupObj = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xAddress + C_ulObstacleSupObj));
}

static void fn_vReadMove(MTH_tdstMove *p_stMove, SNA_tdxWideAddress xAddress)
{
    fn_vReadVector(&p_stMove->m_stLinear, xAddress + C_ulMoveLinear);
    p_stMove->m_stAngular.m_xAngle = SNA_fn_fWideReadFloat(xAddress + C_ulMoveAngle);
    fn_vReadVector(&p_stMove->m_stAngular.m_stAxis, xAddress + C_ulMoveAxis);
}

static DNM_tdstReport *fn_p_stLoadReport(SNA_tdxWideAddress _xReport)
{
    DNM_tdstReport *p_stReport;

    if (_xReport == 0)
        return NULL;
    p_stReport = (DNM_tdstReport *)SNA_fn_p_vWideFind(_xReport, eWideKindReport);
    if (p_stReport != NULL)
        return p_stReport;
    p_stReport = (DNM_tdstReport *)SNA_fn_p_vWideAlloc(_xReport, sizeof(DNM_tdstReport));
    if (p_stReport == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xReport, eWideKindReport, p_stReport);
    p_stReport->m_ulPrevSurfaceState = SNA_fn_ulWideReadDword(_xReport + C_ulReportPrevSurfaceState);
    p_stReport->m_ulCurrSurfaceState = SNA_fn_ulWideReadDword(_xReport + C_ulReportCurrSurfaceState);
    fn_vReadObstacle(&p_stReport->m_stObstacle, _xReport + C_ulReportObstacle);
    fn_vReadObstacle(&p_stReport->m_stGround, _xReport + C_ulReportObstacle + C_ulSizeofObstacle);
    fn_vReadObstacle(&p_stReport->m_stWall, _xReport + C_ulReportObstacle + 2 * C_ulSizeofObstacle);
    fn_vReadObstacle(&p_stReport->m_stCharacter, _xReport + C_ulReportObstacle + 3 * C_ulSizeofObstacle);
    fn_vReadObstacle(&p_stReport->m_stWater, _xReport + C_ulReportObstacle + 4 * C_ulSizeofObstacle);
    fn_vReadObstacle(&p_stReport->m_stCeil, _xReport + C_ulReportObstacle + 5 * C_ulSizeofObstacle);
    fn_vReadMove(&p_stReport->m_stAbsolutePrevSpeed, _xReport + C_ulReportAbsolutePrevSpeed);
    fn_vReadMove(&p_stReport->m_stAbsoluteCurrSpeed, _xReport + C_ulReportAbsolutePrevSpeed + C_ulSizeofMove);
    fn_vReadMove(&p_stReport->m_stAbsolutePrevPosition, _xReport + C_ulReportAbsolutePrevSpeed + 2 * C_ulSizeofMove);
    fn_vReadMove(&p_stReport->m_stAbsoluteCurrPosition, _xReport + C_ulReportAbsolutePrevSpeed + 3 * C_ulSizeofMove);
    p_stReport->m_cBitField = (char)SNA_fn_ucWideReadByte(_xReport + C_ulReportBitField);
    return p_stReport;
}

static DNM_tdstParsingDatas *fn_p_stLoadParsingDatas(SNA_tdxWideAddress _xParsingDatas)
{
    DNM_tdstParsingDatas *p_stParsingDatas;

    if (_xParsingDatas == 0)
        return NULL;
    p_stParsingDatas = (DNM_tdstParsingDatas *)SNA_fn_p_vWideFind(_xParsingDatas, eWideKindParsingDatas);
    if (p_stParsingDatas != NULL)
        return p_stParsingDatas;
    p_stParsingDatas = (DNM_tdstParsingDatas *)SNA_fn_p_vWideAlloc(_xParsingDatas, sizeof(DNM_tdstParsingDatas));
    if (p_stParsingDatas == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xParsingDatas, eWideKindParsingDatas, p_stParsingDatas);
    fn_vReadVector(&p_stParsingDatas->stPosition, _xParsingDatas + C_ulParsingPosition);
    p_stParsingDatas->xOutAlpha = SNA_fn_fWideReadFloat(_xParsingDatas + C_ulParsingOutAlpha);
    fn_vReadVector(&p_stParsingDatas->stVector, _xParsingDatas + C_ulParsingVector);
    return p_stParsingDatas;
}

static void fn_vReadBaseBlock(DNM_tdstDynamicsBaseBlock *p_stBase, SNA_tdxWideAddress xAddress)
{
    p_stBase->m_lObjectType = SNA_fn_lWideReadLong(xAddress + C_ulBaseObjectType);
    p_stBase->m_pCurrentIdCard = fn_hLoadMecIdCard(SNA_fn_xWideReadPointer(xAddress + C_ulBaseCurrentIdCard));
    p_stBase->ulFlags = SNA_fn_ulWideReadDword(xAddress + C_ulBaseFlags);
    p_stBase->ulEndFlags = SNA_fn_ulWideReadDword(xAddress + C_ulBaseEndFlags);
    p_stBase->m_xGravity = SNA_fn_fWideReadFloat(xAddress + C_ulBaseGravity);
    p_stBase->m_xSlopeLimit = SNA_fn_fWideReadFloat(xAddress + C_ulBaseSlopeLimit);
    p_stBase->m_xCosSlope = SNA_fn_fWideReadFloat(xAddress + C_ulBaseCosSlope);
    p_stBase->m_xSlide = SNA_fn_fWideReadFloat(xAddress + C_ulBaseSlide);
    p_stBase->m_xRebound = SNA_fn_fWideReadFloat(xAddress + C_ulBaseRebound);
    fn_vReadVector(&p_stBase->m_stImposeSpeed, xAddress + C_ulBaseImposeSpeed);
    fn_vReadVector(&p_stBase->m_stProposeSpeed, xAddress + C_ulBaseProposeSpeed);
    fn_vReadVector(&p_stBase->m_stPreviousSpeed, xAddress + C_ulBasePreviousSpeed);
    fn_vReadVector(&p_stBase->m_stScale, xAddress + C_ulBaseScale);
    fn_vReadVector(&p_stBase->m_stSpeedAnim, xAddress + C_ulBaseSpeedAnim);
    fn_vReadVector(&p_stBase->m_stSafeTranslation, xAddress + C_ulBaseSafeTranslation);
    fn_vReadVector(&p_stBase->m_stAddTranslation, xAddress + C_ulBaseAddTranslation);
    fn_vReadMatrix(&p_stBase->m_stPreviousMatrix, xAddress + C_ulBasePreviousMatrix);
    fn_vReadMatrix(&p_stBase->m_stCurrentMatrix, xAddress + C_ulBaseCurrentMatrix);
    fn_vReadVector(&p_stBase->m_stImposeRotationMatrix.stCol_0, xAddress + C_ulBaseImposeRotationMatrix);
    fn_vReadVector(&p_stBase->m_stImposeRotationMatrix.stCol_1, xAddress + C_ulBaseImposeRotationMatrix + 0x0C);
    fn_vReadVector(&p_stBase->m_stImposeRotationMatrix.stCol_2, xAddress + C_ulBaseImposeRotationMatrix + 0x18);
    p_stBase->m_ucNbFrame = SNA_fn_ucWideReadByte(xAddress + C_ulBaseNbFrame);
    p_stBase->m_pstReport = fn_p_stLoadReport(SNA_fn_xWideReadPointer(xAddress + C_ulBaseReport));
}

static void fn_vReadAdvancedBlock(DNM_tdstDynamicsAdvancedBlock *p_stAdvanced, SNA_tdxWideAddress xAddress)
{
    p_stAdvanced->m_xInertiaX = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedInertiaX);
    p_stAdvanced->m_xInertiaY = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedInertiaY);
    p_stAdvanced->m_xInertiaZ = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedInertiaZ);
    p_stAdvanced->m_xStreamPrority = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedStreamPrority);
    p_stAdvanced->m_xStreamFactor = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedStreamFactor);
    p_stAdvanced->m_xSlideFactorX = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedSlideFactorX);
    p_stAdvanced->m_xSlideFactorY = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedSlideFactorY);
    p_stAdvanced->m_xSlideFactorZ = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedSlideFactorZ);
    p_stAdvanced->m_xPreviousSlide = SNA_fn_fWideReadFloat(xAddress + C_ulAdvancedPreviousSlide);
    fn_vReadVector(&p_stAdvanced->m_stMaxSpeed, xAddress + C_ulAdvancedMaxSpeed);
    fn_vReadVector(&p_stAdvanced->m_stStreamSpeed, xAddress + C_ulAdvancedStreamSpeed);
    fn_vReadVector(&p_stAdvanced->m_stAddSpeed, xAddress + C_ulAdvancedAddSpeed);
    fn_vReadVector(&p_stAdvanced->m_stLimit, xAddress + C_ulAdvancedLimit);
    fn_vReadVector(&p_stAdvanced->m_stCollisionTranslation, xAddress + C_ulAdvancedCollisionTranslation);
    fn_vReadVector(&p_stAdvanced->m_stInertiaTranslation, xAddress + C_ulAdvancedInertiaTranslation);
    fn_vReadVector(&p_stAdvanced->m_stGroundNormal, xAddress + C_ulAdvancedGroundNormal);
    fn_vReadVector(&p_stAdvanced->m_stWallNormal, xAddress + C_ulAdvancedWallNormal);
    p_stAdvanced->m_cCollideCounter = (char)SNA_fn_ucWideReadByte(xAddress + C_ulAdvancedCollideCounter);
}

static void fn_vReadMACDPID(tdstMACDPID *p_stMACDPID, SNA_tdxWideAddress xAddress)
{
    p_stMACDPID->m_xData0 = SNA_fn_fWideReadFloat(xAddress + C_ulMACDPIDData0);
    fn_vReadVector(&p_stMACDPID->m_stData1, xAddress + C_ulMACDPIDData1);
    fn_vReadVector(&p_stMACDPID->m_stData2, xAddress + C_ulMACDPIDData2);
    fn_vReadVector(&p_stMACDPID->m_stData3, xAddress + C_ulMACDPIDData3Vector);
    p_stMACDPID->m_xData3 = SNA_fn_fWideReadFloat(xAddress + C_ulMACDPIDData3);
    p_stMACDPID->m_xData4 = SNA_fn_fWideReadFloat(xAddress + C_ulMACDPIDData4);
    p_stMACDPID->m_xData5 = SNA_fn_fWideReadFloat(xAddress + C_ulMACDPIDData5);
    p_stMACDPID->m_stData6.m_xAngle = SNA_fn_fWideReadFloat(xAddress + C_ulMACDPIDData6);
    fn_vReadVector(&p_stMACDPID->m_stData6.m_stAxis, xAddress + C_ulMACDPIDData6 + 4);
    p_stMACDPID->m_stData7.m_xAngle = SNA_fn_fWideReadFloat(xAddress + C_ulMACDPIDData7);
    fn_vReadVector(&p_stMACDPID->m_stData7.m_stAxis, xAddress + C_ulMACDPIDData7 + 4);
    p_stMACDPID->m_cData8 = (char)SNA_fn_ucWideReadByte(xAddress + C_ulMACDPIDData8);
    p_stMACDPID->m_uwData9 = SNA_fn_uwWideReadWord(xAddress + C_ulMACDPIDData9);
    fn_vReadVector(&p_stMACDPID->m_stData10, xAddress + C_ulMACDPIDData10);
    p_stMACDPID->m_xData11 = SNA_fn_fWideReadFloat(xAddress + C_ulMACDPIDData11);
    fn_vReadVector(&p_stMACDPID->m_stData12, xAddress + C_ulMACDPIDData12);
    p_stMACDPID->m_xData13 = SNA_fn_fWideReadFloat(xAddress + C_ulMACDPIDData13);
    p_stMACDPID->m_bData14 = SNA_fn_ucWideReadByte(xAddress + C_ulMACDPIDData14);
}

static void fn_vReadComplexBlock(DNM_tdstDynamicsComplexBlock *p_stComplex, SNA_tdxWideAddress xAddress)
{
    p_stComplex->m_xTiltIntensity = SNA_fn_fWideReadFloat(xAddress + C_ulComplexTiltIntensity);
    p_stComplex->m_xTiltInertia = SNA_fn_fWideReadFloat(xAddress + C_ulComplexTiltInertia);
    p_stComplex->m_xTiltOrigin = SNA_fn_fWideReadFloat(xAddress + C_ulComplexTiltOrigin);
    p_stComplex->m_xTiltAngle = SNA_fn_fWideReadFloat(xAddress + C_ulComplexTiltAngle);
    p_stComplex->m_xHangingLimit = SNA_fn_fWideReadFloat(xAddress + C_ulComplexHangingLimit);
    fn_vReadVector(&p_stComplex->m_stContact, xAddress + C_ulComplexContact);
    fn_vReadVector(&p_stComplex->m_stFallTranslation, xAddress + C_ulComplexFallTranslation);
    fn_vReadMACDPID(&p_stComplex->m_stExternalDatas, xAddress + C_ulComplexExternalDatas);
    p_stComplex->m_hPlatform = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xAddress + C_ulComplexPlatform));
    fn_vReadMatrix(&p_stComplex->m_stAbsolutePreviousMatrix, xAddress + C_ulComplexAbsolutePreviousMatrix);
    fn_vReadMatrix(&p_stComplex->m_stPrevPreviousMatrix, xAddress + C_ulComplexPrevPreviousMatrix);
}

/* the dynamics at the size its end flags name (no console name: fn_v_DynamicAlloc allocates it) */
static DNM_tdstDynamics *fn_p_stLoadDynamics(SNA_tdxWideAddress _xDynamics)
{
    DNM_tdstDynamics *p_stDynamics;
    unsigned long ulEndFlags;
    unsigned long ulSize;

    if (_xDynamics == 0)
        return NULL;
    p_stDynamics = (DNM_tdstDynamics *)SNA_fn_p_vWideFind(_xDynamics, eWideKindDynamics);
    if (p_stDynamics != NULL)
        return p_stDynamics;
    ulEndFlags = SNA_fn_ulWideReadDword(_xDynamics + C_ulBaseEndFlags);
    if (ulEndFlags & DNM_C_ComplexSize)
        ulSize = sizeof(DNM_tdstComplexDynamics);
    else if (ulEndFlags & DNM_C_AdvancedSize)
        ulSize = sizeof(DNM_tdstAdvancedDynamics);
    else
        ulSize = sizeof(DNM_tdstBaseDynamics);
    p_stDynamics = (DNM_tdstDynamics *)SNA_fn_p_vWideAlloc(_xDynamics, ulSize);
    if (p_stDynamics == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xDynamics, eWideKindDynamics, p_stDynamics);
    fn_vReadBaseBlock(&p_stDynamics->m_tdstDynamicsBaseBlock, _xDynamics);
    if (ulEndFlags & (DNM_C_AdvancedSize | DNM_C_ComplexSize))
        fn_vReadAdvancedBlock(&p_stDynamics->m_tdstDynamicsAdvancedBlock, _xDynamics + C_ulAdvancedBlock);
    if (ulEndFlags & DNM_C_ComplexSize)
        fn_vReadComplexBlock(&p_stDynamics->m_tdstDynamicsComplexBlock, _xDynamics + C_ulComplexBlock);
    return p_stDynamics;
}

MS_tdxHandleToDynam fn_h_LoadCharacterDyn(SNA_tdxWideAddress _xDynam)
{
    MS_tdxHandleToDynam h_Dynam;

    if (_xDynam == 0)
        return NULL;
    h_Dynam = (MS_tdxHandleToDynam)SNA_fn_p_vWideFind(_xDynam, eWideKindDynam);
    if (h_Dynam != NULL)
        return h_Dynam;
    h_Dynam = (MS_tdxHandleToDynam)SNA_fn_p_vWideAlloc(_xDynam, sizeof(struct tdstDynam_));
    if (h_Dynam == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xDynam, eWideKindDynam, h_Dynam);
    h_Dynam->p_stDynamics = fn_p_stLoadDynamics(SNA_fn_xWideReadPointer(_xDynam + C_ulDynamDynamics));
    h_Dynam->p_stParsingDatas = fn_p_stLoadParsingDatas(SNA_fn_xWideReadPointer(_xDynam + C_ulDynamParsingDatas));
    h_Dynam->eUsedMechanics = (DNM_tdeMechanicsID)SNA_fn_ulWideReadDword(_xDynam + C_ulDynamUsedMechanics);
    return h_Dynam;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void DNM_fn_vWideCheckDynam(void *_p_vNative, void *_p_vEngine)
{
    struct tdstDynam_ *p_stN = (struct tdstDynam_ *)_p_vNative;
    struct tdstDynam_ *p_stE = (struct tdstDynam_ *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stDynamics, eWideKindDynamics);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stParsingDatas, eWideKindParsingDatas);
    GAM_M_vWideCheckValue(p_stN, p_stE, eUsedMechanics);
}

static void fn_vCheckMatrix(POS_tdstCompletePosition *p_stN, POS_tdstCompletePosition *p_stE, const char *_szField)
{
    GAM_fn_vWideCheckField((unsigned char)(memcmp(p_stN, p_stE, sizeof(POS_tdstCompletePosition)) == 0), _szField);
}

void DNM_fn_vWideCheckDynamics(void *_p_vNative, void *_p_vEngine)
{
    DNM_tdstDynamicsBaseBlock *p_stN = &((DNM_tdstDynamics *)_p_vNative)->m_tdstDynamicsBaseBlock;
    DNM_tdstDynamicsBaseBlock *p_stE = &((DNM_tdstDynamics *)_p_vEngine)->m_tdstDynamicsBaseBlock;
    DNM_tdstDynamicsAdvancedBlock *p_stAdvN = &((DNM_tdstDynamics *)_p_vNative)->m_tdstDynamicsAdvancedBlock;
    DNM_tdstDynamicsAdvancedBlock *p_stAdvE = &((DNM_tdstDynamics *)_p_vEngine)->m_tdstDynamicsAdvancedBlock;
    DNM_tdstDynamicsComplexBlock *p_stCpxN = &((DNM_tdstDynamics *)_p_vNative)->m_tdstDynamicsComplexBlock;
    DNM_tdstDynamicsComplexBlock *p_stCpxE = &((DNM_tdstDynamics *)_p_vEngine)->m_tdstDynamicsComplexBlock;

    GAM_M_vWideCheckValue(p_stN, p_stE, m_lObjectType);
    GAM_M_vWideCheckPointer(p_stN, p_stE, m_pCurrentIdCard, eWideKindMecIdCard);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulEndFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xGravity);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xSlopeLimit);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xCosSlope);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xSlide);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xRebound);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stImposeSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stProposeSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stPreviousSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stScale);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stSpeedAnim);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stSafeTranslation);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stAddTranslation);
    fn_vCheckMatrix(&p_stN->m_stPreviousMatrix, &p_stE->m_stPreviousMatrix, "m_stPreviousMatrix");
    fn_vCheckMatrix(&p_stN->m_stCurrentMatrix, &p_stE->m_stCurrentMatrix, "m_stCurrentMatrix");
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stImposeRotationMatrix);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_ucNbFrame);
    GAM_M_vWideCheckPointer(p_stN, p_stE, m_pstReport, eWideKindReport);
    if (!(p_stE->ulEndFlags & (DNM_C_AdvancedSize | DNM_C_ComplexSize)))
        return;
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xInertiaX);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xInertiaY);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xInertiaZ);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xStreamPrority);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xStreamFactor);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xSlideFactorX);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xSlideFactorY);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xSlideFactorZ);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_xPreviousSlide);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_stMaxSpeed);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_stStreamSpeed);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_stAddSpeed);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_stLimit);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_stCollisionTranslation);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_stInertiaTranslation);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_stGroundNormal);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_stWallNormal);
    GAM_M_vWideCheckValue(p_stAdvN, p_stAdvE, m_cCollideCounter);
    if (!(p_stE->ulEndFlags & DNM_C_ComplexSize))
        return;
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_xTiltIntensity);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_xTiltInertia);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_xTiltOrigin);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_xTiltAngle);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_xHangingLimit);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stContact);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stFallTranslation);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_xData0);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_stData1);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_stData2);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_stData3);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_xData3);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_xData4);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_xData5);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_stData6);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_stData7);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_cData8);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_uwData9);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_stData10);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_xData11);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_stData12);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_xData13);
    GAM_M_vWideCheckValue(p_stCpxN, p_stCpxE, m_stExternalDatas.m_bData14);
    GAM_M_vWideCheckPointer(p_stCpxN, p_stCpxE, m_hPlatform, eWideKindSuperObject);
    fn_vCheckMatrix(&p_stCpxN->m_stAbsolutePreviousMatrix, &p_stCpxE->m_stAbsolutePreviousMatrix,
                    "m_stAbsolutePreviousMatrix");
    fn_vCheckMatrix(&p_stCpxN->m_stPrevPreviousMatrix, &p_stCpxE->m_stPrevPreviousMatrix, "m_stPrevPreviousMatrix");
}

static void fn_vCheckObstacle(DNM_tdstObstacle *p_stN, DNM_tdstObstacle *p_stE)
{
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xRate);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stNorm);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stContact);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hMyMaterial, eWideKindGameMaterial);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hCollidedMaterial, eWideKindGameMaterial);
    GAM_M_vWideCheckPointer(p_stN, p_stE, mp_stSupObj, eWideKindSuperObject);
}

void DNM_fn_vWideCheckReport(void *_p_vNative, void *_p_vEngine)
{
    DNM_tdstReport *p_stN = (DNM_tdstReport *)_p_vNative;
    DNM_tdstReport *p_stE = (DNM_tdstReport *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, m_ulPrevSurfaceState);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_ulCurrSurfaceState);
    fn_vCheckObstacle(&p_stN->m_stObstacle, &p_stE->m_stObstacle);
    fn_vCheckObstacle(&p_stN->m_stGround, &p_stE->m_stGround);
    fn_vCheckObstacle(&p_stN->m_stWall, &p_stE->m_stWall);
    fn_vCheckObstacle(&p_stN->m_stCharacter, &p_stE->m_stCharacter);
    fn_vCheckObstacle(&p_stN->m_stWater, &p_stE->m_stWater);
    fn_vCheckObstacle(&p_stN->m_stCeil, &p_stE->m_stCeil);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stAbsolutePrevSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stAbsoluteCurrSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stAbsolutePrevPosition);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stAbsoluteCurrPosition);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_cBitField);
}

void DNM_fn_vWideCheckParsingDatas(void *_p_vNative, void *_p_vEngine)
{
    DNM_tdstParsingDatas *p_stN = (DNM_tdstParsingDatas *)_p_vNative;
    DNM_tdstParsingDatas *p_stE = (DNM_tdstParsingDatas *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, stPosition);
    GAM_M_vWideCheckValue(p_stN, p_stE, xOutAlpha);
    GAM_M_vWideCheckValue(p_stN, p_stE, stVector);
}
