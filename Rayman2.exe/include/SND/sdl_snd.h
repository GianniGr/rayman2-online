/*
 =======================================================================================
  Name        : sdl_snd.h
  Description : The sound module's thread calls through SDL (SND/sdl_snd.c)
 =======================================================================================
 */

#ifndef SDL_SND_H
#define SDL_SND_H

typedef unsigned long (__stdcall *SND_tdpfnThreadProcSnd)(void *pvParam);

/* the id MMG's channels and ERM's error slots get */
unsigned long	SND_fn_ulGetCurrentThreadIdSnd(void);
/* a detached thread; the result is only good for a test against NULL */
void *			SND_fn_hCreateThreadSnd(SND_tdpfnThreadProcSnd pfnProc,void *pvParam,unsigned long *p_ulId);

#endif /* SDL_SND_H */
