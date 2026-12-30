/*
 * sdl_sndwave.h: the sample driver's output through SDL.
 * Results of the device functions: 0 = done, anything else an error number for
 * SND_fn_ulGetDeviceErrorText.
 */
#ifndef _SDL_SNDWAVE_H_
#define _SDL_SNDWAVE_H_

#include <SDL3/SDL_audio.h>

/* output device */
unsigned long	SND_fn_ulOpenDevice(SDL_AudioStream **p_hDevice,unsigned long ulFreq,unsigned short uwNbChannels,unsigned short uwResolution);
unsigned long	SND_fn_ulWriteDevice(SDL_AudioStream *hDevice,char *pData,unsigned long ulLength);
unsigned long	SND_fn_ulResetDevice(SDL_AudioStream *hDevice);
unsigned long	SND_fn_ulCloseDevice(SDL_AudioStream *hDevice);
unsigned long	SND_fn_ulGetDeviceErrorText(unsigned long ulError,char *szText,unsigned long ulSize);
/* bytes written and not yet played (-1: no device) */
long			SND_fn_lGetQueuedDevice(void);

/* the output thread: calls pfnFeed each time the device has taken data, until stopped */
int				SND_fn_bStartOutputThread(void (*pfnFeed)(void));
void			SND_fn_vStopOutputThread(void);

#define SND_C_uwFormatPcm		1	/* the format tag: integer PCM, the only one the output opens */

/* the PCM format the driver opens */
typedef struct SND_tdstWaveFormat_
{
	unsigned short	wFormatTag;
	unsigned short	nChannels;
	unsigned long	nSamplesPerSec;
	unsigned long	nAvgBytesPerSec;
	unsigned short	nBlockAlign;
	unsigned short	wBitsPerSample;
	unsigned short	cbSize;
} SND_tdstWaveFormat;

/* the voice-end callback thread (detached), the error box */
void			SND_fn_vStartCallbackThread(void (*pfnProc)(void *),void *pvParam);
void			SND_fn_vErrorBox(const char *szText,const char *szCaption);

#endif /* _SDL_SNDWAVE_H_ */
