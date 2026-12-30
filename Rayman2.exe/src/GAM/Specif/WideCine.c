/*
 =======================================================================================
  Name        : WideCine.c
  Description : level data for targets with wide pointers: the cine info of a perso (the
                camera's data) and its four internal structures, built from the 32-bit images
                (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original engine's
                console loader: GAM/Specif/u_LdCine.c, fn_vLoadCineInfo)
 =======================================================================================
 */

#include <string.h>

#include "GAM.h"
#include "GAM/Actions/cineinfo.h"
#include "GAM/Specif/WideLoad.h"

/* tdstCineinfo, retail layout (0x180 bytes) */
#define C_ulCineinfoInit                0x000
#define C_ulCineinfoCurrent             0x004
#define C_ulCineinfoVisibility          0x008
#define C_ulCineinfoWork                0x00C
#define C_ulCineinfoLastFailedOrigin    0x010
#define C_ulCineinfoLastFailedWanted    0x01C
#define C_ulCineinfoForceTarget         0x028
#define C_ulCineinfoForcePosition       0x034
#define C_ulCineinfoForceRefAxisY       0x040
#define C_ulCineinfoForceRefAxisZ       0x04C
#define C_ulCineinfoApexRatio           0x058
#define C_ulCineinfoLastDeltaCut        0x05C
#define C_ulCineinfoState               0x060
#define C_ulCineinfoCounter1            0x064
#define C_ulCineinfoCounter2            0x068
#define C_ulCineinfoCounter3            0x06C
#define C_ulCineinfoCounter4            0x070
#define C_ulCineinfoVolIAFlags          0x074
#define C_ulCineinfoPerIAFlags          0x075
#define C_ulCineinfoLastCutAngleSens    0x076
#define C_ulCineinfoAveragePosition     0x078   /* tdstAveragePosition: speeds, positions, times */
#define C_ulAverageCheckedPos           0x060
#define C_ulAverageCheckedTime          0x0C0
#define C_ulCineinfoSightAxisSystem     0x158   /* tdstSightAxisSystem: three vectors */
#define C_ulCineinfoCanDoBestPos        0x17C

/* tdstInternalStructurCineinfo, retail layout (0x7C bytes) */
#define C_ulInternalShiftTarget         0x00
#define C_ulInternalShiftPos            0x0C
#define C_ulInternalDistMin             0x18
#define C_ulInternalDistMax             0x1C
#define C_ulInternalBoundDistMin        0x20
#define C_ulInternalBoundDistMax        0x24
#define C_ulInternalAngleAlpha          0x28
#define C_ulInternalAngleShiftAlpha     0x2C
#define C_ulInternalAngleTheta          0x30
#define C_ulInternalAngleShiftTheta     0x34
#define C_ulInternalLinearSpeed         0x38
#define C_ulInternalLinearIncreaseSpeed 0x3C
#define C_ulInternalLinearDecreaseSpeed 0x40
#define C_ulInternalAngularSpeed        0x44
#define C_ulInternalAngularIncreaseSpeed 0x48
#define C_ulInternalAngularDecreaseSpeed 0x4C
#define C_ulInternalTargetSpeed         0x50
#define C_ulInternalTargetIncreaseSpeed 0x54
#define C_ulInternalTargetDecreaseSpeed 0x58
#define C_ulInternalFocal               0x5C
#define C_ulInternalZMin                0x60
#define C_ulInternalZMax                0x64
#define C_ulInternalSuperObjectTargeted 0x68
#define C_ulInternalSecondSuperObjectTargeted 0x6C
#define C_ulInternalDNMFlags            0x70
#define C_ulInternalIAFlags             0x72
#define C_ulInternalTypeOfViewport      0x74
#define C_ulInternalChannel             0x78
#define C_ulInternalIsActive            0x79

static void fn_vReadVector(MTH3D_tdstVector *p_stVector, SNA_tdxWideAddress xAddress)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVector->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

/* an internal structure (no console name: CAM_fn_vCineinfoAlloc allocates the four) */
static MS_tdxHandleToInternalCineinfo fn_hLoadInternalCineinfo(SNA_tdxWideAddress _xInternal)
{
    MS_tdxHandleToInternalCineinfo hInternal;

    if (_xInternal == 0)
        return NULL;
    hInternal = (MS_tdxHandleToInternalCineinfo)SNA_fn_p_vWideFind(_xInternal, eWideKindInternalCineinfo);
    if (hInternal != NULL)
        return hInternal;
    hInternal = (MS_tdxHandleToInternalCineinfo)SNA_fn_p_vWideAlloc(_xInternal, sizeof(struct tdstInternalStructurCineinfo_));
    if (hInternal == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xInternal, eWideKindInternalCineinfo, hInternal);
    fn_vReadVector(&hInternal->stShiftTarget, _xInternal + C_ulInternalShiftTarget);
    fn_vReadVector(&hInternal->stShiftPos, _xInternal + C_ulInternalShiftPos);
    hInternal->xDistMin = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalDistMin);
    hInternal->xDistMax = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalDistMax);
    hInternal->xBoundDistMin = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalBoundDistMin);
    hInternal->xBoundDistMax = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalBoundDistMax);
    hInternal->xAngleAlpha = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalAngleAlpha);
    hInternal->xAngleShiftAlpha = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalAngleShiftAlpha);
    hInternal->xAngleTheta = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalAngleTheta);
    hInternal->xAngleShiftTheta = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalAngleShiftTheta);
    hInternal->xLinearSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalLinearSpeed);
    hInternal->xLinearIncreaseSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalLinearIncreaseSpeed);
    hInternal->xLinearDecreaseSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalLinearDecreaseSpeed);
    hInternal->xAngularSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalAngularSpeed);
    hInternal->xAngularIncreaseSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalAngularIncreaseSpeed);
    hInternal->xAngularDecreaseSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalAngularDecreaseSpeed);
    hInternal->xTargetSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalTargetSpeed);
    hInternal->xTargetIncreaseSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalTargetIncreaseSpeed);
    hInternal->xTargetDecreaseSpeed = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalTargetDecreaseSpeed);
    hInternal->xFocal = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalFocal);
    hInternal->xZMin = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalZMin);
    hInternal->xZMax = SNA_fn_fWideReadFloat(_xInternal + C_ulInternalZMax);
    hInternal->hSuperObjectTargeted =
        fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xInternal + C_ulInternalSuperObjectTargeted));
    hInternal->hSecondSuperObjectTargeted =
        fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xInternal + C_ulInternalSecondSuperObjectTargeted));
    hInternal->uwDNMFlags = SNA_fn_uwWideReadWord(_xInternal + C_ulInternalDNMFlags);
    hInternal->uwIAFlags = SNA_fn_uwWideReadWord(_xInternal + C_ulInternalIAFlags);
    hInternal->eTypeOfViewport = (enum e_ucListViewport_)SNA_fn_lWideReadLong(_xInternal + C_ulInternalTypeOfViewport);
    hInternal->cChannel = (char)SNA_fn_ucWideReadByte(_xInternal + C_ulInternalChannel);
    hInternal->bIsActive = SNA_fn_ucWideReadByte(_xInternal + C_ulInternalIsActive);
    return hInternal;
}

void fn_vLoadCineInfo(SNA_tdxWideAddress _xCineinfo, tdstEngineObject *_p_stEngineObject)
{
    MS_tdxHandleToCineinfo hCineinfo;
    unsigned long ulIndex;

    if (_xCineinfo == 0)
        return;
    hCineinfo = (MS_tdxHandleToCineinfo)SNA_fn_p_vWideFind(_xCineinfo, eWideKindCineinfo);
    if (hCineinfo == NULL)
    {
        hCineinfo = (MS_tdxHandleToCineinfo)SNA_fn_p_vWideAlloc(_xCineinfo, sizeof(struct tdstCineinfo_));
        if (hCineinfo == NULL)
            return;
        SNA_fn_bWideRemember(_xCineinfo, eWideKindCineinfo, hCineinfo);
        hCineinfo->hInit = fn_hLoadInternalCineinfo(SNA_fn_xWideReadPointer(_xCineinfo + C_ulCineinfoInit));
        hCineinfo->hCurrent = fn_hLoadInternalCineinfo(SNA_fn_xWideReadPointer(_xCineinfo + C_ulCineinfoCurrent));
        hCineinfo->hVisibility = fn_hLoadInternalCineinfo(SNA_fn_xWideReadPointer(_xCineinfo + C_ulCineinfoVisibility));
        hCineinfo->hWork = fn_hLoadInternalCineinfo(SNA_fn_xWideReadPointer(_xCineinfo + C_ulCineinfoWork));
        fn_vReadVector(&hCineinfo->stLastFailedOrigin, _xCineinfo + C_ulCineinfoLastFailedOrigin);
        fn_vReadVector(&hCineinfo->stLastFailedWanted, _xCineinfo + C_ulCineinfoLastFailedWanted);
        fn_vReadVector(&hCineinfo->stForceTarget, _xCineinfo + C_ulCineinfoForceTarget);
        fn_vReadVector(&hCineinfo->stForcePosition, _xCineinfo + C_ulCineinfoForcePosition);
        fn_vReadVector(&hCineinfo->stForceRefAxisY, _xCineinfo + C_ulCineinfoForceRefAxisY);
        fn_vReadVector(&hCineinfo->stForceRefAxisZ, _xCineinfo + C_ulCineinfoForceRefAxisZ);
        hCineinfo->xApexRatio = SNA_fn_fWideReadFloat(_xCineinfo + C_ulCineinfoApexRatio);
        hCineinfo->xLastDeltaCut = SNA_fn_fWideReadFloat(_xCineinfo + C_ulCineinfoLastDeltaCut);
        hCineinfo->eState = (enum e_ucCameraStates_)SNA_fn_lWideReadLong(_xCineinfo + C_ulCineinfoState);
        hCineinfo->xCounter1 = SNA_fn_fWideReadFloat(_xCineinfo + C_ulCineinfoCounter1);
        hCineinfo->xCounter2 = SNA_fn_fWideReadFloat(_xCineinfo + C_ulCineinfoCounter2);
        hCineinfo->xCounter3 = SNA_fn_fWideReadFloat(_xCineinfo + C_ulCineinfoCounter3);
        hCineinfo->xCounter4 = SNA_fn_fWideReadFloat(_xCineinfo + C_ulCineinfoCounter4);
        hCineinfo->ucVolIAFlags = SNA_fn_ucWideReadByte(_xCineinfo + C_ulCineinfoVolIAFlags);
        hCineinfo->ucPerIAFlags = SNA_fn_ucWideReadByte(_xCineinfo + C_ulCineinfoPerIAFlags);
        hCineinfo->cLastCutAngleSens = (char)SNA_fn_ucWideReadByte(_xCineinfo + C_ulCineinfoLastCutAngleSens);
        for (ulIndex = 0; ulIndex < C_ucNbOfCheckedSpeeds; ulIndex++)
        {
            fn_vReadVector(&hCineinfo->AveragePosition.a_CheckedSpeed[ulIndex],
                           _xCineinfo + C_ulCineinfoAveragePosition + 0x0C * ulIndex);
            fn_vReadVector(&hCineinfo->AveragePosition.a_CheckedPos[ulIndex],
                           _xCineinfo + C_ulCineinfoAveragePosition + C_ulAverageCheckedPos + 0x0C * ulIndex);
            hCineinfo->AveragePosition.a_CheckedTime[ulIndex] =
                SNA_fn_fWideReadFloat(_xCineinfo + C_ulCineinfoAveragePosition + C_ulAverageCheckedTime + 4 * ulIndex);
        }
        fn_vReadVector(&hCineinfo->stSightAxisSystem.SightAxis, _xCineinfo + C_ulCineinfoSightAxisSystem);
        fn_vReadVector(&hCineinfo->stSightAxisSystem.FirstComplementaryAxis, _xCineinfo + C_ulCineinfoSightAxisSystem + 0x0C);
        fn_vReadVector(&hCineinfo->stSightAxisSystem.SecondComplementaryAxis,
                       _xCineinfo + C_ulCineinfoSightAxisSystem + 0x18);
        hCineinfo->bCanDoBestPos = SNA_fn_ucWideReadByte(_xCineinfo + C_ulCineinfoCanDoBestPos);
    }
    _p_stEngineObject->h_Cineinfo = hCineinfo;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void CAM_fn_vWideCheckCineinfo(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToCineinfo p_stN = (MS_tdxHandleToCineinfo)_p_vNative;
    MS_tdxHandleToCineinfo p_stE = (MS_tdxHandleToCineinfo)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hInit, eWideKindInternalCineinfo);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hCurrent, eWideKindInternalCineinfo);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hVisibility, eWideKindInternalCineinfo);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hWork, eWideKindInternalCineinfo);
    GAM_M_vWideCheckValue(p_stN, p_stE, stLastFailedOrigin);
    GAM_M_vWideCheckValue(p_stN, p_stE, stLastFailedWanted);
    GAM_M_vWideCheckValue(p_stN, p_stE, stForceTarget);
    GAM_M_vWideCheckValue(p_stN, p_stE, stForcePosition);
    GAM_M_vWideCheckValue(p_stN, p_stE, stForceRefAxisY);
    GAM_M_vWideCheckValue(p_stN, p_stE, stForceRefAxisZ);
    GAM_M_vWideCheckValue(p_stN, p_stE, xApexRatio);
    GAM_M_vWideCheckValue(p_stN, p_stE, xLastDeltaCut);
    GAM_M_vWideCheckValue(p_stN, p_stE, eState);
    GAM_M_vWideCheckValue(p_stN, p_stE, xCounter1);
    GAM_M_vWideCheckValue(p_stN, p_stE, xCounter2);
    GAM_M_vWideCheckValue(p_stN, p_stE, xCounter3);
    GAM_M_vWideCheckValue(p_stN, p_stE, xCounter4);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucVolIAFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucPerIAFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, cLastCutAngleSens);
    GAM_M_vWideCheckValue(p_stN, p_stE, AveragePosition);
    GAM_M_vWideCheckValue(p_stN, p_stE, stSightAxisSystem);
    GAM_M_vWideCheckValue(p_stN, p_stE, bCanDoBestPos);
}

void CAM_fn_vWideCheckInternalCineinfo(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToInternalCineinfo p_stN = (MS_tdxHandleToInternalCineinfo)_p_vNative;
    MS_tdxHandleToInternalCineinfo p_stE = (MS_tdxHandleToInternalCineinfo)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, stShiftTarget);
    GAM_M_vWideCheckValue(p_stN, p_stE, stShiftPos);
    GAM_M_vWideCheckValue(p_stN, p_stE, xDistMin);
    GAM_M_vWideCheckValue(p_stN, p_stE, xDistMax);
    GAM_M_vWideCheckValue(p_stN, p_stE, xBoundDistMin);
    GAM_M_vWideCheckValue(p_stN, p_stE, xBoundDistMax);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAngleAlpha);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAngleShiftAlpha);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAngleTheta);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAngleShiftTheta);
    GAM_M_vWideCheckValue(p_stN, p_stE, xLinearSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xLinearIncreaseSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xLinearDecreaseSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAngularSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAngularIncreaseSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAngularDecreaseSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xTargetSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xTargetIncreaseSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xTargetDecreaseSpeed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xFocal);
    GAM_M_vWideCheckValue(p_stN, p_stE, xZMin);
    GAM_M_vWideCheckValue(p_stN, p_stE, xZMax);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hSuperObjectTargeted, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hSecondSuperObjectTargeted, eWideKindSuperObject);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwDNMFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwIAFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, eTypeOfViewport);
    GAM_M_vWideCheckValue(p_stN, p_stE, cChannel);
    GAM_M_vWideCheckValue(p_stN, p_stE, bIsActive);
}
