/*
 =======================================================================================
  Name        : sdl_snd.c
  Description : The sound module's thread calls through SDL

  - Thread ids: SDL's id of the calling thread, the same id MMG's channels and ERM's error
    slots get (MMG/sdl_mmg.c).
  - Sequence callback threads: an SDL thread, detached: the callers never wait for or close
    the handle they get, they only test it against NULL.
 =======================================================================================
 */

#include <SDL3/SDL.h>

#include "SND/sdl_snd.h"

typedef struct SND_tdstThreadSnd_
{
	SND_tdpfnThreadProcSnd	pfnProc;
	void					*pvParam;
} SND_tdstThreadSnd;

unsigned long SND_fn_ulGetCurrentThreadIdSnd(void)
{
	return (unsigned long)SDL_GetCurrentThreadID();
}

static int SDLCALL fn_iRunThread(void *pvData)
{
	SND_tdstThreadSnd stThread = *(SND_tdstThreadSnd *)pvData;

	SDL_free(pvData);
	stThread.pfnProc(stThread.pvParam);
	return 0;
}

/* the result is only a token for the callers' NULL test: the thread is detached */
void *SND_fn_hCreateThreadSnd(SND_tdpfnThreadProcSnd pfnProc,void *pvParam,unsigned long *p_ulId)
{
	SND_tdstThreadSnd *p_stThread = (SND_tdstThreadSnd *)SDL_malloc(sizeof(SND_tdstThreadSnd));
	SDL_Thread *p_stSdlThread;

	if (p_stThread == NULL)
		return NULL;
	p_stThread->pfnProc = pfnProc;
	p_stThread->pvParam = pvParam;
	p_stSdlThread = SDL_CreateThread(fn_iRunThread,"SndSeqCallback",p_stThread);
	if (p_stSdlThread == NULL)
	{
		SDL_free(p_stThread);
		return NULL;
	}
	if (p_ulId != NULL)
		*p_ulId = (unsigned long)SDL_GetThreadID(p_stSdlThread);
	SDL_DetachThread(p_stSdlThread);
	return (void *)p_stSdlThread;
}
