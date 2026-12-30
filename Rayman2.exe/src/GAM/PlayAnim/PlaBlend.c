/*
 =======================================================================================
  Name        : PlaBlend.c
  Description : The animations between two frames

  The anim player shows an animation frame by time, at whole frames: the state's frames
  per second (25 or 30 for most) times the time since the state started, rounded down.
  It shows the frame it computed in the step before (PLA_fn_vComputeNextFrame), so the
  pose of a step is the frame of the previous step's time. At a 60 Hz step a new pose
  comes every second or third step. While the main view is drawn between two steps
  (HIE/HieBlend.c), each channel of a character is evaluated at the draw's time on that
  time base, a fraction of a frame, with the same keys and the same interpolation as the
  anim player (fn_vUpdateFrameMatrix), and given to the draw in place of the channel's
  step matrix: at the step itself it is the step's pose. Nothing the logic reads
  changes: the step keeps its whole frames, the events, the speeds and the channels'
  matrices.
 =======================================================================================
 */

#include "GAM/PlayAnim.h"
#include "POS.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH_flt.h"
#include "GAM/PlayAnim/Interpol/a3x_mem.h"
#include "GAM/Actions/3dData.h"
#include "SPO.h"
#include "HIE/HieSpObj.h"
#include "GAM.h"
#include "GAM/ChanList.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/PlayAnim/Interpol/a3x_cach.h"

/* 0x00419BD0 */
void __cdecl fn_v_InterpolBetweenKeys(tdstKeyFrame *, tdstKeyFrame *, tdstChannel *, void *, unsigned short, float);

/* as PlayAnim.c */
static const unsigned long PLA_xInterpParamScale_bits = 0x39000000u;
#define PLA_xInterpParamScale (*(const float *)&PLA_xInterpParamScale_bits)
#define PLA_xInterpParamOne   (-1.0f)

extern BOOL g_bAnimConstantSpeed;
#define g_ulCurrentTimerCount g_stEngineStructure.stEngineTimer.ulCurrentTimerCount

/* The time the anim player read in the last three steps (0: the last one), and the engine
   frame before the last step's logic (a step in pause runs no logic, no anim player) */
static unsigned long PLA_gs_a_ulStepTime[3] = { 0, 0, 0 };
static long          PLA_gs_lFrameBeforeStep = 0;

/*
 ----------------------------------------------------------------------------------------
  Description   : At the start of a step, before its logic: the time its anim player reads
 ----------------------------------------------------------------------------------------
 */
void PLA_fn_vKeepStepTime(void)
{
    PLA_gs_a_ulStepTime[2] = PLA_gs_a_ulStepTime[1];
    PLA_gs_a_ulStepTime[1] = PLA_gs_a_ulStepTime[0];
    PLA_gs_a_ulStepTime[0] = g_ulCurrentTimerCount;
    PLA_gs_lFrameBeforeStep = HIE_gs_lCurrentFrame;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Frames _uwFrame and _uwStepFrame of an animation show the same objects in
                  the same hierarchy (the channels' matrices of one are relative to the
                  fathers of the other)
 ----------------------------------------------------------------------------------------
 */
static ACP_tdxBool PLA_fn_bSameFrameObjects(tdstA3dGENERAL *_p_stA3dGENERAL, unsigned short _uwFrame, unsigned short _uwStepFrame)
{
    tdstOnlyFrame *p_stFrame, *p_stStepFrame;

    if (_uwFrame == _uwStepFrame)
        return TRUE;
    p_stFrame = &p_stOnlyFrames[_p_stA3dGENERAL->uwNumOfFirstOnlyFrame + (unsigned short)(_uwFrame - _p_stA3dGENERAL->uwStartFrame)];
    p_stStepFrame = &p_stOnlyFrames[_p_stA3dGENERAL->uwNumOfFirstOnlyFrame + (unsigned short)(_uwStepFrame - _p_stA3dGENERAL->uwStartFrame)];
    return (ACP_tdxBool)(p_stFrame->uwNumOfSavedFrame == p_stStepFrame->uwNumOfSavedFrame
                      && p_stFrame->uwHierarchyNbCouples == p_stStepFrame->uwHierarchyNbCouples
                      && (p_stFrame->uwHierarchyNbCouples == 0
                          || p_stFrame->uwNumOfFirstHierarchyCouple == p_stStepFrame->uwNumOfFirstHierarchyCouple));
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The channels of a character at the draw's time (_xFactor of the way from
                  the time before the previous step's to the previous step's: the time
                  base of the poses the steps show), given to the draw. Only a character
                  treated in the last step that shows the frame its time gives (not
                  frozen, no controlled matrices, no state started or restarted since);
                  otherwise the step blending.
 ----------------------------------------------------------------------------------------
 */
static void PLA_fn_vBlendCharacterAnimation(HIE_tdstSuperObject *_hCharacter, MTH_tdxReal _xFactor)
{
    MS_tdxHandleTo3dData h3dData = M_GetMSHandle(_hCharacter, 3dData);
    MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(_hCharacter, StandardGame);
    tdxHandleToState hState;
    tdstAnim3d *p_stAnim;
    tdstFrame3d *p_stFrame3d;
    tdstA3dGENERAL *p_stA3dGENERAL;
    tdstChannel *p_stChannel;
    tdstAChannel *d_stChannelArray;
    unsigned long ulRate, ulStart;
    unsigned short uwStepFrame, uwFrame, uwCnt;
    long lStepTime;
    float xTime, xFrame, xFraction;

    if (h3dData == NULL || hStdGame == NULL || g_bAnimConstantSpeed)
        return;
    if (fn_ulStandardGameGetCustomBits(hStdGame) & GAM_C_CustBitOutOfVisibility)
        return;     /* culled in the step: not drawn */
    hState = fn_h3dDataGetCurrentState(h3dData);
    p_stAnim = hState ? fn_p_stGetAnimInState(hState) : NULL;
    ulRate = fn_uc3dDataGetFrameRate(h3dData);
    if (p_stAnim == NULL || ulRate == 0 || h3dData->lLastComputeFrame != HIE_gs_lCurrentFrame
     || fn_b3dDataHasAnimMatrixChanged(h3dData))
        return;

    /* the step shows the frame of the previous step's time, computed as
       PLA_fn_vComputeNextFrame */
    p_stFrame3d = fn_p_st3dDataGetCurrentFrame(h3dData);
    uwStepFrame = p_stFrame3d->uwFrameNumber;
    ulStart = fn_ul3dDataGetStartTime(h3dData);
    lStepTime = (long)(PLA_gs_a_ulStepTime[1] - ulStart);
    if (p_stFrame3d->p_stAnim != p_stAnim || !p_stFrame3d->ucMatrixUpdated
     || uwStepFrame >= p_stAnim->uwNumberOfFrames
     || lStepTime < 0 || ulRate * (unsigned long)lStepTime / 1000 != uwStepFrame)
        return;

    /* the draw's frame, between the poses of the last two steps */
    xTime = (float)(long)(PLA_gs_a_ulStepTime[2] - ulStart)
          + _xFactor * (float)(long)(PLA_gs_a_ulStepTime[1] - PLA_gs_a_ulStepTime[2]);
    xFrame = (float)ulRate * xTime / 1000.0f;
    if (xFrame < 0.0f)
        return;     /* the state started in between: the step blending */
    uwFrame = (unsigned short)xFrame;
    if (uwFrame > uwStepFrame)
        uwFrame = uwStepFrame;
    xFraction = xFrame - (float)uwFrame;
    if (xFraction >= 1.0f)
        xFraction = 0.0f;   /* the step's frame */

    p_stA3dGENERAL = fn_p_GetA3dGENERAL(p_stAnim->uwNumOfA3dGENERAL, uwFrame);
    if (!PLA_fn_bSameFrameObjects(p_stA3dGENERAL, uwFrame, uwStepFrame))
        return;

    /* each channel as fn_vUpdateFrameMatrix, the time between the keys taken at the fraction */
    d_stChannelArray = fn_h3dDataGetChannelSOList(h3dData);
    p_stChannel = &p_stChannels[p_stA3dGENERAL->uwNumOfFirstChannel];
    for (uwCnt = 0; uwCnt < p_stA3dGENERAL->uwNumberOfChannels; uwCnt++, p_stChannel++)
    {
        tdstKeyFrame *p_stOldKeyFrame, *p_stCurrentKeyFrame;
        POS_tdstCompletePosition stMatrix;
        float xDT;

        if (p_stChannel->uwChannelNumber == SEB_Invalid
         || d_stChannelArray[p_stChannel->uwChannelNumber].bControlledChannel
         || d_stChannelArray[p_stChannel->uwChannelNumber].hSupObject == NULL)
            continue;

        p_stOldKeyFrame = &p_stKeyFrames[p_stFramesKF[
            (unsigned short)(uwFrame - p_stA3dGENERAL->uwStartFrame) + p_stChannel->ulNumOfFirstFrameKF].ulNumOfKeyFrame];

        if ((p_stOldKeyFrame->uwMask & SEB_xMaskLastKey) == 0)
        {
            p_stCurrentKeyFrame = p_stOldKeyFrame + 1;
            if (p_stCurrentKeyFrame->uwFrameNumber != p_stOldKeyFrame->uwFrameNumber)
                xDT = ((float)(int)(uwFrame - p_stOldKeyFrame->uwFrameNumber) + xFraction)
                    / (float)(int)(p_stCurrentKeyFrame->uwFrameNumber - p_stOldKeyFrame->uwFrameNumber);
            else
                xDT = MTH_C_ZERO;
        }
        else if ((p_stOldKeyFrame->uwMask & SEB_xTypeWrapLastKey) == 0)
        {
            xDT = MTH_C_ZERO;
            p_stCurrentKeyFrame = p_stOldKeyFrame;
        }
        else
        {
            p_stCurrentKeyFrame = &p_stKeyFrames[p_stFramesKF[p_stChannel->ulNumOfFirstFrameKF].ulNumOfKeyFrame];
            xDT = ((float)(int)(uwFrame - p_stOldKeyFrame->uwFrameNumber) + xFraction)
                / (float)(int)(p_stA3dGENERAL->uwNumberOfFrames
                               + p_stCurrentKeyFrame->uwFrameNumber - p_stOldKeyFrame->uwFrameNumber);
        }

        if (p_stOldKeyFrame->swInterpolationParameter != 0 && xDT != MTH_C_ZERO)
        {
            float fTmp = (float)(int)p_stCurrentKeyFrame->swInterpolationParameter * PLA_xInterpParamScale;
            xDT = ((fTmp * xDT - PLA_xInterpParamOne) - fTmp) * xDT;
        }

        fn_v_InterpolBetweenKeys(p_stOldKeyFrame, p_stCurrentKeyFrame, p_stChannel, &stMatrix, 0, xDT);
        HIE_fn_bSetDrawnLocalMatrix(d_stChannelArray[p_stChannel->uwChannelNumber].hSupObject, &stMatrix);
    }
}

static void PLA_fn_vBlendChildrenAnimations(HIE_tdstSuperObject *_hFather, MTH_tdxReal _xFactor)
{
    HIE_tdstSuperObject *hChild;
    ACP_tdxIndex i;

    HIE_M_ForEachChildOf(_hFather, hChild, i)
    {
        if (HIE_fn_ulGetSuperObjectType(hChild) == HIE_C_ulActor)
            PLA_fn_vBlendCharacterAnimation(hChild, _xFactor);
        PLA_fn_vBlendChildrenAnimations(hChild, _xFactor);
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : After HIE_fn_bBeginBlend: the characters of the dynamic world drawn at the
                  draw's time, _xFactor of a step after the previous step
 ----------------------------------------------------------------------------------------
 */
void PLA_fn_vBlendAnimations(HIE_tdstSuperObject *_hDynamicWorld, MTH_tdxReal _xFactor)
{
    if (_hDynamicWorld == NULL || HIE_gs_lCurrentFrame == PLA_gs_lFrameBeforeStep
     || (long)(PLA_gs_a_ulStepTime[1] - PLA_gs_a_ulStepTime[2]) < 0)
        return;     /* the last step ran no logic, or the clock went back */
    PLA_fn_vBlendChildrenAnimations(_hDynamicWorld, _xFactor);
}
