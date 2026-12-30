/*
 * sdl_sndwave.c: the sample driver's output through SDL.
 *
 * - Device: one SDL audio stream on the default playback device, in the format sndwave.c opens
 *   (22,050 Hz, stereo, 16 bit). sndwave.c writes its mixed buffers into it.
 * - Output thread: calls sndwave.c's feed step, which tops the stream up, each time the device
 *   has taken data. The stream's callback, which runs on SDL's audio thread, only wakes this
 *   thread: a mix can wait on the driver's locks and read sound streams from the disk, which the
 *   audio thread must not do.
 * - Lock order: the driver's sample lock, then gs_p_stDeviceLock; never the other way round.
 * - Volume: the game's sound volume (0..100, SND_fn_vSetSoundVolumeSample) is the stream's gain,
 *   where the PC driver sets the system mixer's wave line.
 */
#include "SNDinc.h"

#include "sndmixvol_pc.h"
#include "sdl_sndwave.h"

#include <SDL3/SDL.h>

#if defined(USE_PROFILER)
#include "PRF.h"	/* the exe's profiler chronos: the feed step is the SoundMix chrono of this thread */
#endif /* USE_PROFILER */

#define C_ulErrorOpen		1
#define C_ulErrorWrite		2

static SDL_Mutex		*gs_p_stDeviceLock = NULL;
static SDL_AudioStream	*gs_p_stStream = NULL;
static SDL_Thread		*gs_p_stOutputThread = NULL;
static SDL_Semaphore	*gs_p_stDataTaken = NULL;	/* raised by the stream's callback */
static SDL_AtomicInt	gs_stStopOutput;
static void				(*gs_p_fn_vFeed)(void) = NULL;
static unsigned long	gs_ulVolume = 100;
static char				gs_szError[256] = "";

static void fn_vCreateDeviceLock(void)
{
	if (gs_p_stDeviceLock == NULL)
		gs_p_stDeviceLock = SDL_CreateMutex();
	if (gs_p_stDataTaken == NULL)
		gs_p_stDataTaken = SDL_CreateSemaphore(0);
}

static void fn_vSetError(const char *szWhat)
{
	SDL_snprintf(gs_szError,sizeof(gs_szError),"%s: %s",szWhat,SDL_GetError());
}

/*---- output device */

/* on SDL's audio thread, with the stream locked: wakes the output thread, nothing else */
static void SDLCALL fn_vDataTaken(void *pvParam,SDL_AudioStream *p_stStream,int iNeeded,int iTotal)
{
	(void)pvParam;
	(void)p_stStream;
	(void)iNeeded;
	(void)iTotal;
	SDL_SignalSemaphore(gs_p_stDataTaken);
}

unsigned long SND_fn_ulOpenDevice(SDL_AudioStream **p_hDevice,unsigned long ulFreq,unsigned short uwNbChannels,unsigned short uwResolution)
{
	SDL_AudioSpec stSpec;
	SDL_AudioStream *p_stStream;

	*p_hDevice = NULL;
	fn_vCreateDeviceLock();
	if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
	{
		fn_vSetError("SDL audio");
		return C_ulErrorOpen;
	}
	stSpec.format = (uwResolution == 8) ? SDL_AUDIO_U8 : SDL_AUDIO_S16;
	stSpec.channels = uwNbChannels;
	stSpec.freq = (int)ulFreq;
	p_stStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&stSpec,fn_vDataTaken,NULL);
	if (p_stStream == NULL)
	{
		fn_vSetError("SDL audio device");
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		return C_ulErrorOpen;
	}
	SDL_SetAudioStreamGain(p_stStream,(float)gs_ulVolume / 100.0f);
	SDL_LockMutex(gs_p_stDeviceLock);
	gs_p_stStream = p_stStream;
	SDL_UnlockMutex(gs_p_stDeviceLock);
	SDL_ResumeAudioStreamDevice(p_stStream);
	*p_hDevice = p_stStream;
	return 0;
}

unsigned long SND_fn_ulWriteDevice(SDL_AudioStream *hDevice,char *pData,unsigned long ulLength)
{
	unsigned long ulResult;

	ulResult = 0;
	SDL_LockMutex(gs_p_stDeviceLock);
	/* a buffer mixed while the device was being closed is dropped, as waveOut drops it */
	if (hDevice != NULL && hDevice == gs_p_stStream)
	{
		if (!SDL_PutAudioStreamData(gs_p_stStream,pData,(int)ulLength))
		{
			fn_vSetError("SDL audio write");
			ulResult = C_ulErrorWrite;
		}
	}
	SDL_UnlockMutex(gs_p_stDeviceLock);
	return ulResult;
}

unsigned long SND_fn_ulResetDevice(SDL_AudioStream *hDevice)
{
	SDL_LockMutex(gs_p_stDeviceLock);
	if (hDevice != NULL && hDevice == gs_p_stStream)
		SDL_ClearAudioStream(gs_p_stStream);
	SDL_UnlockMutex(gs_p_stDeviceLock);
	return 0;
}

unsigned long SND_fn_ulCloseDevice(SDL_AudioStream *hDevice)
{
	SndBool bClosed;

	bClosed = FALSE;
	SDL_LockMutex(gs_p_stDeviceLock);
	if (hDevice != NULL && hDevice == gs_p_stStream)
	{
		/* after SDL_Quit the stream is already gone with the audio subsystem */
		if (SDL_WasInit(SDL_INIT_AUDIO))
			SDL_DestroyAudioStream(gs_p_stStream);
		gs_p_stStream = NULL;
		bClosed = TRUE;
	}
	SDL_UnlockMutex(gs_p_stDeviceLock);
	if (bClosed && SDL_WasInit(SDL_INIT_AUDIO))
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
	return 0;
}

unsigned long SND_fn_ulGetDeviceErrorText(unsigned long ulError,char *szText,unsigned long ulSize)
{
	(void)ulError;
	SDL_strlcpy(szText,gs_szError,ulSize);
	return 0;
}

long SND_fn_lGetQueuedDevice(void)
{
	long lQueued;

	lQueued = -1;
	SDL_LockMutex(gs_p_stDeviceLock);
	if (gs_p_stStream != NULL)
		lQueued = SDL_GetAudioStreamQueued(gs_p_stStream);
	SDL_UnlockMutex(gs_p_stDeviceLock);
	return lQueued;
}

/*---- output thread */

static int SDLCALL fn_iOutputThread(void *pvParam)
{
	(void)pvParam;
	for (;;)
	{
		SDL_WaitSemaphore(gs_p_stDataTaken);
		while (SDL_TryWaitSemaphore(gs_p_stDataTaken))
			;	/* one feed step serves every buffer taken since the last one */
		if (SDL_GetAtomicInt(&gs_stStopOutput))
			break;
#if defined(USE_PROFILER)
		PRF_fn_vStartChrono(PRF_C_ulFctSoundMix,PRF_C_pvMisc);
		gs_p_fn_vFeed();
		PRF_fn_vStopChrono(PRF_C_ulFctSoundMix,PRF_C_pvMisc);
#else
		gs_p_fn_vFeed();
#endif /* USE_PROFILER */
	}
	return 0;
}

int SND_fn_bStartOutputThread(void (*pfnFeed)(void))
{
	fn_vCreateDeviceLock();
	if (gs_p_stDeviceLock == NULL || gs_p_stDataTaken == NULL)
		return FALSE;
	gs_p_fn_vFeed = pfnFeed;
	SDL_SetAtomicInt(&gs_stStopOutput,0);
	gs_p_stOutputThread = SDL_CreateThread(fn_iOutputThread,"SndOutput",NULL);
	return gs_p_stOutputThread != NULL;
}

void SND_fn_vStopOutputThread(void)
{
	if (gs_p_stOutputThread == NULL)
		return;
	SDL_SetAtomicInt(&gs_stStopOutput,1);
	SDL_SignalSemaphore(gs_p_stDataTaken);
	SDL_WaitThread(gs_p_stOutputThread,NULL);
	gs_p_stOutputThread = NULL;
}

/*---- volume (0..100) */

long SND_pc_fn_lOpenMixerVolume(SDL_AudioStream *hWaveOut)
{
	(void)hWaveOut;
	return 0;
}

long SND_pc_fn_lCloseMixerVolume(void)
{
	return 0;
}

/*---- the callback thread, the error box */
typedef struct SND_tdstCallbackThread_
{
	void			(*pfnProc)(void *);
	void			*pvParam;
} SND_tdstCallbackThread;

static int SDLCALL fn_iRunCallbackThread(void *pvData)
{
	SND_tdstCallbackThread stThread = *(SND_tdstCallbackThread *)pvData;

	SDL_free(pvData);
	stThread.pfnProc(stThread.pvParam);
	return 0;
}

void SND_fn_vStartCallbackThread(void (*pfnProc)(void *),void *pvParam)
{
	SND_tdstCallbackThread *p_stThread = (SND_tdstCallbackThread *)SDL_malloc(sizeof(SND_tdstCallbackThread));
	SDL_Thread *p_stSdlThread;

	if (p_stThread == NULL)
		return;
	p_stThread->pfnProc = pfnProc;
	p_stThread->pvParam = pvParam;
	p_stSdlThread = SDL_CreateThread(fn_iRunCallbackThread,"SndCallback",p_stThread);
	if (p_stSdlThread == NULL)
	{
		SDL_free(p_stThread);
		return;
	}
	SDL_DetachThread(p_stSdlThread);
}

void SND_fn_vErrorBox(const char *szText,const char *szCaption)
{
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,szCaption,szText,NULL);
}
