#pragma once
/* Regression harness (fork-only, compiled with RAYMAN2_REGRESS). See src/app/regress.c. */

#ifdef RAYMAN2_REGRESS
/* Nonzero when a regression run is active (R2_REGRESS_OUT is set). */
int  __cdecl REGRESS_fn_bActive(void);
/* Called by the engine thread before every fn_vOneTrame (before every
   logic step): hashes the state the previous frame left, advances the virtual clock, drives the
   scenario and the input. */
void __cdecl REGRESS_fn_vBeforeFrame(void);
/* Logic steps for this display frame while a run is active (R2_REGRESS_DRAWS, R2_REGRESS_STEPS),
   else -1. */
long __cdecl REGRESS_fn_lStepsToDo(void);
/* Called before a draw without a step: its driver sends are not counted. */
void __cdecl REGRESS_fn_vBeforeDraw(void);
/* Where the draws stand between two steps while a run is active (R2_REGRESS_BLEND, default 1:
   on the step): nonzero = *p_xFactor was set. */
int  __cdecl REGRESS_fn_bGetBlendFactor(float *p_xFactor);
/* Timer counter source while a run is active: nonzero = *p_stOut was set (virtual clock). */
int  __cdecl REGRESS_fn_bGetCounter(short channel, void *p_vTarget);
/* Timer rates while a run is active: nonzero = *p_ulTicks was set. Fixed values, so the virtual
   clock's counts are the same on every system (the performance counter runs at 10 MHz on current
   Windows, at 1 GHz on Linux). */
int  __cdecl REGRESS_fn_bGetTickPerSecond(short channel, unsigned long *p_ulTicks);

/* Fixed seeds while a run is active. */
#define REGRESS_C_ulRandSeed  0xDEADBEEFu
#endif /* RAYMAN2_REGRESS */
