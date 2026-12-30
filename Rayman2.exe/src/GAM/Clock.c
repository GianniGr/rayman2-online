#define D_SectInfo_StructureDefine
#include "GAM.h"
#include "SCT/Sector.h"
#include "GAM/Actions/SectInfo.h"
#include "SPO.h"
#include "HIE/HieSpObj.h"
#include "GAM/Specif/PC_SaveSlot.h"

#ifndef CHEAT_CODE_DELTA_TIME
	 #define	CHEAT_CODE_DELTA_TIME	1
#endif
#ifndef PRF_C_lMaxNbCheatCodeVariable
	 #define	PRF_C_lMaxNbCheatCodeVariable 4
#endif

	extern	BOOL a_lCheatCodeVariable[PRF_C_lMaxNbCheatCodeVariable];
	extern	void (*a_p_fnCheatCodeFonction[PRF_C_lMaxNbCheatCodeVariable])(void);

#include "GAM/GAM_userdir.h"
#include "ERM/CpaError.h"
#include "TMR/TMR.h"
#include "GLI/Camera.h"

#include <stdlib.h>
#include <string.h>
#include "GAM/Specif/PC_DrawLock.h"
#include "AI/CAM_Tool.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"

#include "TMR/TimerPrv.h"

#include "GAM/PlayAnim.h"

#include "AI/AI_Proto.h"
#include "GAM/Objinit.h"
#include "MEC/MecBase.h"
#include "GAM/Actions/cineinfo.h"
#include "SAI/SAI.h"
#include "FIL/FIL_Pub.h"
#include "MMG/Specif/PC_SNAReloc.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/Specif/PC_DevVpt.h"
#include "GLD/Specif/DevVpt.h"
#include "GLI/GLD.h"
#include "GLD/GLD_Pub.h"
#include "GLI.h"
#include "GEO/GeoMem.h"
#include "GAM/ZeMem.h"
#include "SAI/Sai_main.h"
#include "MMG/CpaMmg.h"
#include "GLI/Init_Gli.h"
#include "GAM/Basic.h"
#include "FIL/Specif/PC_Ini.h"
void fn_vFirstInitEngineClock(void)
{

    unsigned long ulTimerFreq;

    TMR_fn_wInitLibrary();                  /* 0x0045DDC0 */
    g_stEngineStructure.stEngineTimer.sTimerHandle = fn_wTimerCreate(C_wTimerFrequencyMedium);     /* 0x0045DE70 */
    ulTimerFreq        = fn_ulTimerTickPerSecond(1); /* 0x0045E8A0 */
    g_stEngineStructure.stEngineTimer.ulTickPerMS = ulTimerFreq / 1000;
}

/* 0x00409c80 */
void __cdecl fn_vInitFrameLenght(void)
{
    MTH_tdxReal xTicks;

    xTicks = (MTH_tdxReal)GLI_g_ulFrameLength;   /* 0x004a7218 */
    g_stEngineStructure.stEngineTimer.xFrameLength = xTicks / (MTH_tdxReal)fn_ulTimerTickPerSecond(1);   /* 0x0045e8a0 */
}

unsigned long fn_ulDetermineUsefulDT(void)
{
    float xFM;
    long  lDT;
    long  lFrames;
    long  lMax;

    xFM = g_stEngineStructure.stEngineTimer.xFrameLength * 1000.0f;
    lDT = (long)g_stEngineStructure.stEngineTimer.ulDeltaTimerCount;
    if ((float)lDT < xFM)
    {
        lDT = (long)xFM;
    }
    else
    {
        lMax = (long)(xFM * 8.0f);
        if (lDT > lMax)
            lDT = lMax;
    }

    lFrames = (long)(((float)lDT * 0.001f / g_stEngineStructure.stEngineTimer.xFrameLength) - (-0.5f));
    return (unsigned long)(long)((float)lFrames * xFM);
}

/* Set when the clock starts (level start, dead loop, map reinit): the next display frame steps
   before it draws, as the original's first frame does (GAM_fn_ulComputeStepsToDo) */
static unsigned char gs_bStepDueAfterStart = 0;

void fn_vStartEngineClock(void)
{
    stTimerCount stCurrent;
    unsigned long i;

    gs_bStepDueAfterStart = 1;
    HIE_fn_vRestartBlend();
    fn_wTimerReset(g_stEngineStructure.stEngineTimer.sTimerHandle);
    fn_wTimerStart(g_stEngineStructure.stEngineTimer.sTimerHandle);
    fn_wTimerRead(g_stEngineStructure.stEngineTimer.sTimerHandle, &stCurrent);

    g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart  = stCurrent.m_ulLowPart;
    g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulHighPart = stCurrent.m_ulHighPart;
    g_stEngineStructure.stEngineTimer.ulCurrentTimerCount = stCurrent.m_ulLowPart / g_stEngineStructure.stEngineTimer.ulTickPerMS;
    g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime = fn_ulDetermineUsefulDT();

    g_stEngineStructure.stEngineTimer.ulTrameNumber = 1;
    g_stEngineStructure.stEngineTimer.a_ulCounter[0] = 1;
    for (i = 1; i < C_NumberOfCounter; i++)
        g_stEngineStructure.stEngineTimer.a_ulCounter[i] = 0;
}

void fn_vStopEngineClock(void)
{

 fn_wTimerStop(g_stEngineStructure.stEngineTimer.sTimerHandle);
}

/* The engine timer as the last step read it: the clock was set elsewhere when it differs */
static unsigned long gs_ulStepTimerCountLow  = 0;
static unsigned long gs_ulStepTimerCountHigh = 0;

void fn_vActualizeEngineClock(void)
{
    unsigned long i;
    struct _stTimerCount stCurrentTimerCount;
    unsigned long ulDeltaTime;

    g_stEngineStructure.stEngineTimer.ulTrameNumber++;

    if (a_lCheatCodeVariable[CHEAT_CODE_DELTA_TIME])
    {
        (*a_p_fnCheatCodeFonction[CHEAT_CODE_DELTA_TIME])();
    }

    fn_wTimerRead(g_stEngineStructure.stEngineTimer.sTimerHandle, &stCurrentTimerCount);

    if ( stCurrentTimerCount.m_ulHighPart == g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulHighPart )
    {
        ulDeltaTime = stCurrentTimerCount.m_ulLowPart - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart;
    }
    else
    {
        if ( stCurrentTimerCount.m_ulLowPart >= g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart )
            ulDeltaTime = stCurrentTimerCount.m_ulLowPart - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart;
        else
        {
            ulDeltaTime = stCurrentTimerCount.m_ulLowPart + (0xffffffff - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart + 1);
        }
    }
    g_stEngineStructure.stEngineTimer.ulDeltaTimerCount = ulDeltaTime / g_stEngineStructure.stEngineTimer.ulTickPerMS;

    /* A logic step lasts one 60 Hz frame, as the retail game's frame on a 60 Hz display (the same
       ticks-to-ms truncation), however many steps this display frame runs. Right after the clock
       was set elsewhere (fn_vStartEngineClock, fn_vLoadEngineClock: level start, pause, freeze)
       the measured time stays, as in the original. The read itself is kept, so the pause still
       counts from the last read. */
    if (GLI_PC_fn_lGetHighFrameRate()
        && (g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart == gs_ulStepTimerCountLow)
        && (g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulHighPart == gs_ulStepTimerCountHigh))
    {
        g_stEngineStructure.stEngineTimer.ulDeltaTimerCount = GLI_g_ulFrameLength / g_stEngineStructure.stEngineTimer.ulTickPerMS;
    }
    gs_ulStepTimerCountLow  = stCurrentTimerCount.m_ulLowPart;
    gs_ulStepTimerCountHigh = stCurrentTimerCount.m_ulHighPart;

    g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart  = stCurrentTimerCount.m_ulLowPart;
    g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulHighPart = stCurrentTimerCount.m_ulHighPart;

    g_stEngineStructure.stEngineTimer.ulCurrentTimerCount += g_stEngineStructure.stEngineTimer.ulDeltaTimerCount;

    g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime = fn_ulDetermineUsefulDT();

    for (i = 2; i < C_NumberOfCounter; i++)
    {
        if (g_stEngineStructure.stEngineTimer.a_ulCounter[i] == i - 1)
            g_stEngineStructure.stEngineTimer.a_ulCounter[i] = 0;
        else
            g_stEngineStructure.stEngineTimer.a_ulCounter[i]++;
    }
}

#ifdef RAYMAN2_REGRESS
#include "app/regress.h"
#endif /* RAYMAN2_REGRESS */

/* At most this many steps per display frame, as fn_ulDetermineUsefulDT takes at most 8 frame
   lengths at once; a longer stall is dropped */
#define C_ulMaxStepsPerFrame    8

/* The engine timer right after the last flip (GAM_fn_vSampleFrameTime), and the time since then
   not stepped yet, in ticks: between 0 and one step after each GAM_fn_ulComputeStepsToDo */
static stTimerCount  gs_stFlipTimerCount;
static stTimerCount  gs_stLastFlipTimerCount;
static unsigned char gs_bFlipSampled = 0;
static __int64       gs_llStepLag = 0;

/*
 ----------------------------------------------------------------------------------------
  Description   : Reads the engine timer right after the flip, as the original reads its
                  clock "right after the VBL synchro": with the vertical sync the reads are
                  one display frame apart, without the jitter of the frame's own work.
 ----------------------------------------------------------------------------------------
 */
void GAM_fn_vSampleFrameTime(void)
{
    fn_wTimerRead(g_stEngineStructure.stEngineTimer.sTimerHandle, &gs_stFlipTimerCount);
    gs_bFlipSampled = 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Number of logic steps this display frame: the engine timer's time between
                  the last two flips, added to what was not stepped yet, in whole steps of
                  one 60 Hz frame. The rest (under one step) is kept: the part of a step the
                  display is ahead of the logic. A timer that went back (fn_vStartEngineClock,
                  fn_vLoadEngineClock) counts as no time. The first frame after the clock
                  started always steps.
 ----------------------------------------------------------------------------------------
 */
unsigned long GAM_fn_ulComputeStepsToDo(void)
{
    __int64        llBudget = (__int64)GLI_g_ulFrameLength;
    __int64        llDelta;
    unsigned long  ulSteps;
#ifdef RAYMAN2_REGRESS
    long           lRegressSteps;
#endif /* RAYMAN2_REGRESS */

    if (!gs_bFlipSampled)
    {
        GAM_fn_vSampleFrameTime();
        gs_stLastFlipTimerCount = gs_stFlipTimerCount;
    }
    llDelta = (__int64)(((unsigned __int64)gs_stFlipTimerCount.m_ulHighPart << 32) | gs_stFlipTimerCount.m_ulLowPart)
            - (__int64)(((unsigned __int64)gs_stLastFlipTimerCount.m_ulHighPart << 32) | gs_stLastFlipTimerCount.m_ulLowPart);
    gs_stLastFlipTimerCount = gs_stFlipTimerCount;
    if (llDelta > 0)
        gs_llStepLag += llDelta;

    ulSteps = (llBudget > 0) ? (unsigned long)(gs_llStepLag / llBudget) : 1;
    if (ulSteps > C_ulMaxStepsPerFrame)
    {
        ulSteps      = C_ulMaxStepsPerFrame;
        gs_llStepLag = 0;
    }
    else
    {
        gs_llStepLag -= (__int64)ulSteps * llBudget;
    }

#ifdef RAYMAN2_REGRESS
    /* a regression run's virtual clock advances per step: the harness says when to step */
    lRegressSteps = REGRESS_fn_lStepsToDo();
    if (lRegressSteps >= 0)
    {
        ulSteps      = (unsigned long)lRegressSteps;
        gs_llStepLag = 0;
    }
#endif /* RAYMAN2_REGRESS */

    /* Right after the clock started nothing was stepped yet: the original's first frame steps,
       and a draw before it would set what the first step reads (the fix viewport's attributes,
       filled by the draw request, are read by the AI) */
    if (gs_bStepDueAfterStart)
    {
        gs_bStepDueAfterStart = 0;
        if (ulSteps == 0)
        {
            ulSteps      = 1;
            gs_llStepLag = 0;
        }
    }

    return ulSteps;
}

void GAM_fn_vRestartSteps(void)
{
    gs_bFlipSampled       = 0;
    gs_llStepLag          = 0;
    gs_bStepDueAfterStart = 1;
    HIE_fn_vRestartBlend();
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Where the draw stands between the last two steps, 0 to 1: the part of a
                  step the display is ahead of the logic. The display is one step behind
                  the logic and moves at the real time's pace.
 ----------------------------------------------------------------------------------------
 */
MTH_tdxReal GAM_fn_xGetBlendFactor(void)
{
    __int64        llBudget = (__int64)GLI_g_ulFrameLength;
#ifdef RAYMAN2_REGRESS
    float          xRegressFactor;

    /* a regression run's virtual clock has no part of a step: the harness gives it */
    if (REGRESS_fn_bGetBlendFactor(&xRegressFactor))
        return (MTH_tdxReal)xRegressFactor;
#endif /* RAYMAN2_REGRESS */

    if (llBudget <= 0)
        return MTH_C_ONE;
    return (MTH_tdxReal)gs_llStepLag / (MTH_tdxReal)llBudget;
}

void fn_vSaveEngineClock(void)
{
    stTimerCount stCurrent;
    unsigned long ulDelta;

    fn_wTimerRead(g_stEngineStructure.stEngineTimer.sTimerHandle, &stCurrent);

    if ( stCurrent.m_ulHighPart == g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulHighPart )
    {
        ulDelta = stCurrent.m_ulLowPart - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart;
    }
    else
    {
        if ( stCurrent.m_ulLowPart >= g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart )
            ulDelta = stCurrent.m_ulLowPart - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart;
        else
        {
            ulDelta = stCurrent.m_ulLowPart + (0xffffffff - g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart + 1);
        }
    }
    g_stEngineStructure.stEngineTimer.stPauseTime.m_ulLowPart  = stCurrent.m_ulLowPart;
    g_stEngineStructure.stEngineTimer.stPauseTime.m_ulHighPart = stCurrent.m_ulHighPart;
    g_stEngineStructure.stEngineTimer.ulPauseTime = ulDelta / g_stEngineStructure.stEngineTimer.ulTickPerMS + g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
}

void fn_vLoadEngineClock(void)
{
    g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulLowPart  = g_stEngineStructure.stEngineTimer.stPauseTime.m_ulLowPart;
    g_stEngineStructure.stEngineTimer.stRealTimeCount.m_ulHighPart = g_stEngineStructure.stEngineTimer.stPauseTime.m_ulHighPart;
    g_stEngineStructure.stEngineTimer.ulCurrentTimerCount       = g_stEngineStructure.stEngineTimer.ulPauseTime;

    TMR_fn_wSetTimerValue(g_stEngineStructure.stEngineTimer.sTimerHandle,
                          &g_stEngineStructure.stEngineTimer.stRealTimeCount);
    fn_wTimerStart(g_stEngineStructure.stEngineTimer.sTimerHandle);
}
