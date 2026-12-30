/*
 =======================================================================================
  Name        : DevLimit.c
  Description : Frame limiter (docs/PLAN.md Display): the flip waits
                until 1/N second after the previous one, with or without the vertical sync.
                The logic keeps its fixed step; only the display rate is bounded.

  The time past a deadline is carried to the next frame, so the mean rate is N even when
  single frames come late; a frame later than a whole period starts the count again.
  With SDL the wait sleeps while more than 2 ms remain (SDL_Delay), then reads the timer;
  without it the wait reads the timer only, as the original's simulated synchro
  (GLD_vSimulateFlipSynchroWithoutVSync).
 =======================================================================================
 */

#include "GLI/GLD.h"
#include "TMR/TMR.h"
#if defined(RAYMAN2_REGRESS)
#include "app/regress.h"
#endif /* RAYMAN2_REGRESS */
#include <SDL3/SDL_timer.h>

static long GLD_PC_s_lFrameLimit;               /* frames per second, 0: none */
static short GLD_PC_s_wLimitTimer;
static unsigned char GLD_PC_s_bLimitTimer;      /* the timer is created */
static unsigned long GLD_PC_s_ulLimitFrequency; /* timer ticks per second */
static unsigned long GLD_PC_s_ulLimitCarry;     /* ticks past the previous deadline */

void __cdecl GLD_PC_vSetFrameLimit(long lFramesPerSecond)
{
    GLD_PC_s_lFrameLimit = (lFramesPerSecond > 0) ? lFramesPerSecond : 0;
    GLD_PC_s_ulLimitCarry = 0;
}

long __cdecl GLD_PC_lGetFrameLimit(void)
{
    return GLD_PC_s_lFrameLimit;
}

void __cdecl GLD_PC_vWaitFrameLimit(void)
{
    stTimerCount  stCount;
    unsigned long ulPeriod;
    unsigned long ulElapsed;

    if (GLD_PC_s_lFrameLimit == 0)
        return;
#if defined(RAYMAN2_REGRESS)
    /* the regression run's clock is virtual and stands still within a frame */
    if (REGRESS_fn_bActive())
        return;
#endif /* RAYMAN2_REGRESS */
    if (!GLD_PC_s_bLimitTimer)
    {
        GLD_PC_s_wLimitTimer = fn_wTimerCreate(C_wTimerFrequencyMedium);
        TMR_fn_wGetTimerFrequency(GLD_PC_s_wLimitTimer, &GLD_PC_s_ulLimitFrequency);
        GLD_PC_s_bLimitTimer = 1;
        GLD_PC_s_ulLimitCarry = 0;
        TMR_fn_wResetTimer(GLD_PC_s_wLimitTimer);
        TMR_fn_wStartTimer(GLD_PC_s_wLimitTimer);
        return;
    }
    ulPeriod = GLD_PC_s_ulLimitFrequency / (unsigned long)GLD_PC_s_lFrameLimit;
    for (;;)
    {
        fn_wTimerRead(GLD_PC_s_wLimitTimer, &stCount);
        if (stCount.m_ulHighPart != 0)
        {
            ulElapsed = 2 * ulPeriod;   /* far too late: start again */
            break;
        }
        ulElapsed = stCount.m_ulLowPart + GLD_PC_s_ulLimitCarry;
        if (ulElapsed >= ulPeriod)
            break;
        if (ulPeriod - ulElapsed > GLD_PC_s_ulLimitFrequency / 500)
            SDL_Delay(1);
    }
    GLD_PC_s_ulLimitCarry = ulElapsed - ulPeriod;
    if (GLD_PC_s_ulLimitCarry >= ulPeriod)
        GLD_PC_s_ulLimitCarry = 0;
    TMR_fn_wResetTimer(GLD_PC_s_wLimitTimer);
    TMR_fn_wStartTimer(GLD_PC_s_wLimitTimer);
}
