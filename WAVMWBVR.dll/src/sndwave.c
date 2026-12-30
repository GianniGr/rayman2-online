#include "SNDinc.h"

#include "sndthrd.h"
#include "sndres.h"
#include "sndwave.h"
#include "sdl_sndwave.h"
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <SDL3/SDL.h>

#define SND_pc_C_NbVoices 64

typedef struct _SND_pc_tdstBufferClient *SND_pc_p_tdstBufferClient;

SNDLST2_M_DynamicUseListOf(SND_pc_p_tdstBufferClient);

typedef struct _SND_pc_tdstBufferClient {
	SND_tduTypeCallback		eType;
	SND_tdxHandle					voice;
	SndBool					bPaused;
	tdstBlockResourceMem	*pRes;
	tdstBlockResourceMem	stRes;
	unsigned long			ulNbSamples;
	unsigned long			lShift;
	union {
		struct {
			unsigned long				ulLastPos;
			td_pfn_vRefreshBufferClient	callback;
			SND_tdxHandle						user_id;
		} stAsync;
		struct {
			td_pfn_vRefreshBufferClient	callback;
			SND_tdxHandle						user_id;
		} stSync;
	} uCallback;
	SNDLST2_M_DynamicElementDeclaration(SND_pc_p_tdstBufferClient)
} SND_pc_tdstBufferClient;

typedef struct _SND_pc_tdstBufferClientList {
	SNDLST2_M_DynamicAnchorDeclaration(SND_pc_p_tdstBufferClient) pList;
} SND_pc_tdstBufferClientList;

typedef struct _SND_pc_tdstInitMessage {
	SND_tdstInitStruct	*pInitStruct;
	int					iResult;
} SND_pc_tdstInitMessage;

long			SND_pc_lEffect_198;
long			SND_pc_lEffectState;

#define SND_pc_C_NbBuffers 100

SDL_AudioStream	*SND_pc_hWaveOut = NULL;
SND_tdstWaveFormat	SND_pc_stWaveFormat = {0};
char			*SND_pc_a_pBuffers[SND_pc_C_NbBuffers] = {0};
SND_pc_tdstBufferClientList	SND_pc_stBufferClients = {0};
SDL_Mutex		*SND_pc_hSampleMutex = NULL;
SndBool			SND_pc_bReverse = FALSE;
SndBool			SND_pc_bDolby = FALSE;
long			SND_pc_lNextBuffer = 0;
SndBool			SND_pc_bDriverTaken = FALSE;
SndBool			SND_pc_bInitDone = FALSE;
SndBool			SND_pc_bReleased = FALSE;
SndBool			SND_pc_bForceReleased = FALSE;

long			SND_pc_l27C8C = 0;
long			SND_pc_a27C90[13] = {0};


SND_pc_tdstSampleVoice		SND_pc_a64_stVoice_9095[SND_pc_C_NbVoices];

SndBool	SND_pc_bStereo = TRUE;
long	SND_pc_lBufferSize = 0x7D00;
long	SND_pc_lNbBuffers = 100;
long	SND_pc_l21E04 = 25;
long	SND_pc_lBufferLength = 0x370;
long	SND_pc_lLatency = 0x1588;
SND_pc_tdstSampleVoice *SND_pc_pFirstVoice = &SND_pc_a64_stVoice_9095[0];
SND_pc_tdstSampleVoice *SND_pc_pLastVoice = &SND_pc_a64_stVoice_9095[SND_pc_C_NbVoices];
SndBool	SND_pc_bRetryDriver = TRUE;
SampleParam C_SAMPLEPARAM_NEUTRE={C_SNDREAL_1,C_SOUNDVOL_MAXI,C_SOUNDPAN_MEDIAN,C_SOUNDSPACE_FRONT,NO_REVERB};
long	SND_pc_l21E30 = 200;
long	SND_pc_l21E34 = 0x400;
long	SND_pc_l21E38 = 8;

char			*SND_pc_pBufferData_73344;


/* 0x10007e60 */
typedef struct _SND_pc_tdstReverbParam {
	float	fLowCut;
	float	fHighCut;
	long	lFilterType;
	long	lNbTaps;
	SndBool	bReady;
	short	*pwCoefs;
} SND_pc_tdstReverbParam;
SND_pc_tdstReverbParam SND_pc_stReverbParam;

/* 0x100082b0 */
short			*SND_pc_pw28464_5;
short			*SND_pc_pw35D98_9554;

long			SND_pc_lNbAudible_1293;

typedef struct _SND_pc_tdstCallbackThread {
	SND_td_pfn_vSoundCallback	fn_callback;
	SND_tdxHandle						par_callback;
} SND_pc_tdstCallbackThread;

/* 0x1000D380 */
void	SND_pc_fn_vClearReverbSend(long lOffset,long lLength);
void	SND_pc_fn_vMixMono16NativeSend(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long bSide,long lOffset,long lUnused);
void	SND_pc_fn_vMixMono16StepSend(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long bSide,long lOffset,long lUnused);
void	SND_pc_fn_vMixReverbFir32(char *pBuffer,short *pwCoefs,long lLength,long lUnused);
void	SND_pc_fn_vApplyEchoDelay(char *pBuffer,long lLength,long lMode);
void	SND_pc_fn_vApplySweptComb(char *pBuffer,long lLength,long lUnused);
void	SND_pc_fn_vApplySideEcho(char *pBuffer,long lLength);
void	SND_pc_fn_vFillBuffer(char *pBuffer,long lValue,long lLength);
void	SND_pc_fn_vMixMono16Native(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long lUnused,long bAdd);
void	SND_pc_fn_vMixMono16HalfRate(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long lUnused,long bAdd);
void	SND_pc_fn_vMixMono16DoubleRate(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long lUnused,long bAdd);
void	SND_pc_fn_vMixMono16Step(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long bSide,long bAdd);
void	SND_pc_fn_vMixMono16Comb(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long lSlot,long lUnused);
void	SND_pc_fn_vMixStereo16Native(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long bSide,long bAdd);
void	SND_pc_fn_vMixStereo16HalfRate(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long bSide,long bAdd);
void	SND_pc_fn_vMixStereo16DoubleRate(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long bSide,long bAdd);
void	SND_pc_fn_vMixStereo16Step(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength,long bSide,long bAdd);

void FUN_10007e60(SND_pc_tdstReverbParam *pParam,long lFreq)
{
	double	*pCoef;
	double	dSum;
	float	fLow;
	float	fHigh;
	long	lHalf;
	long	i;
	long	j;

	fLow = pParam->fLowCut / (lFreq * 0.5f);
	fHigh = pParam->fHighCut / (lFreq * 0.5f);
	lHalf = pParam->lNbTaps / 2;
	pCoef = (double *)SND_fn_pvMallocSnd(pParam->lNbTaps * sizeof(double));
	switch (pParam->lFilterType)
	{
	case 1:
		pCoef[lHalf] = fHigh;
		for (i = 1; i < lHalf; i++)
			pCoef[lHalf - i] = pCoef[lHalf + i] = sin(i * fHigh * 3.1415) / ((float)i * 3.1415);
		pCoef[0] = sin(lHalf * fHigh * 3.1415) / ((float)lHalf * 3.1415);
		break;
	case 3:
		pCoef[lHalf] = 1.0f - fLow;
		for (i = 1; i < lHalf; i++)
			pCoef[lHalf - i] = pCoef[lHalf + i] = -(sin(i * fLow * 3.1415) / ((float)i * 3.1415));
		pCoef[0] = -(sin(lHalf * fLow * 3.1415) / ((float)lHalf * 3.1415));
		break;
	case 2:
		pCoef[lHalf] = (fHigh - fLow);
		for (i = 1; i < lHalf; i++)
			pCoef[lHalf + i] = pCoef[lHalf - i] = (sin(i * fHigh * 3.1415) - sin(i * fLow * 3.1415)) / ((float)i * 3.1415);
		pCoef[0] = (sin(lHalf * fHigh * 3.1415) - sin(lHalf * fLow * 3.1415)) / ((float)lHalf * 3.1415);
		break;
	case 4:
		pCoef[0] = 0;
		pCoef[lHalf] = 0;
		for (i = 1; i < lHalf; i++)
		{
			if (i % 2)
				pCoef[lHalf - i] = -4.0 / ((float)i * 3.1415);
			else
				pCoef[lHalf - i] = 0;
			pCoef[lHalf + i] = -pCoef[lHalf - i];
		}
		break;
	case 5:
		for (i = -lHalf; i < lHalf; i++)
		{
			dSum = 0.0;
			for (j = -128; j < 128; j++)
			{
				if ((j - i) % 2)
				{
					if (j != 0)
						dSum += (((sin(j * fHigh * 3.1415) - sin(j * fLow * 3.1415)) / ((float)j * 3.1415))) * (-4.0 / ((j - i) * 3.1415));
					else
						dSum += (fHigh - fLow) * (-4.0 / ((j - i) * 3.1415));
				}
			}
			pCoef[i + lHalf] = dSum;
		}
		break;
	default:
		pCoef[0] = 1.0;
		pCoef[lHalf] = 1.0;
		for (i = 1; i < lHalf; i++)
		{
			pCoef[lHalf - i] = 1.0;
			pCoef[lHalf + i] = 1.0;
		}
		break;
	}
	dSum = 0.0;
	for (i = 0; i < pParam->lNbTaps; i++)
		dSum += fabs(pCoef[i]);
	pParam->pwCoefs = (short *)SND_fn_pvMallocSnd(pParam->lNbTaps * sizeof(short));
	for (i = 0; i < pParam->lNbTaps; i++)
		/* the x86 conversion, to a whole integer and then its low 16 bits: out of the short range
		   (up to 65535) a direct conversion saturates on aarch64 */
		pParam->pwCoefs[i] = (short)(long)(pCoef[i] * 65535.0);
	pParam->bReady = TRUE;
	SND_fn_vFreeSnd(pCoef);
}

void FUN_100082a0(SND_pc_tdstReverbParam stParam)
{
	SND_fn_vFreeSnd(stParam.pwCoefs);
}

void FUN_100082b0(void)
{
	SND_pc_pw28464_5 = (short *)SND_fn_pvMallocSnd(SND_pc_lBufferSize * sizeof(short) + 8);
	memset(SND_pc_pw28464_5,0,SND_pc_lBufferSize * sizeof(short));
	SND_pc_pw35D98_9554 = SND_pc_pw28464_5 + SND_pc_lBufferSize;
}

void FUN_10008300(void)
{
	SND_fn_vFreeSnd(SND_pc_pw28464_5);
}

void SND_pc_fn_vRunVoiceCallback(SND_pc_tdstCallbackThread *pThread)
{
	pThread->fn_callback(pThread->par_callback);
	free(pThread);
}

void __stdcall SND_pc_fn_vStartVoiceCallbackThread(SND_pc_tdstSampleVoice *pVoice)
{
	SND_pc_tdstCallbackThread *pThread;

	pThread = (SND_pc_tdstCallbackThread *)malloc(sizeof(SND_pc_tdstCallbackThread));
	pThread->fn_callback = pVoice->fn_callback;
	pThread->par_callback = pVoice->par_callback;
	SND_fn_vStartCallbackThread((void (__cdecl *)(void *))SND_pc_fn_vRunVoiceCallback,pThread);
}

void FUN_10008360(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength)
{
	if (!pVoice->bPitchable)
	{
		switch (pVoice->lInc)
		{
		case 0x80:
			SND_pc_fn_vMixStereo16HalfRate(pVoice,pBuffer,lLength,0,1);
			break;
		case 0x100:
			SND_pc_fn_vMixStereo16Native(pVoice,pBuffer,lLength,0,1);
			break;
		case 0x200:
			SND_pc_fn_vMixStereo16DoubleRate(pVoice,pBuffer,lLength,0,1);
			break;
		default:
			SND_pc_fn_vMixStereo16Step(pVoice,pBuffer,lLength,0,1);
			break;
		}
	}
	else
		SND_pc_fn_vMixStereo16Step(pVoice,pBuffer,lLength,0,1);
}

void FUN_100083f0(SND_pc_tdstSampleVoice *pVoice,char *pBuffer,long lLength)
{
	if (!pVoice->bPitchable)
	{
		switch (pVoice->lInc)
		{
		case 0x80:
			SND_pc_fn_vMixMono16HalfRate(pVoice,pBuffer,lLength,0,1);
			break;
		case 0x100:
			SND_pc_fn_vMixMono16Native(pVoice,pBuffer,lLength,0,1);
			break;
		case 0x200:
			SND_pc_fn_vMixMono16DoubleRate(pVoice,pBuffer,lLength,0,1);
			break;
		default:
			SND_pc_fn_vMixMono16Step(pVoice,pBuffer,lLength,0,1);
			break;
		}
	}
	else
		SND_pc_fn_vMixMono16Step(pVoice,pBuffer,lLength,0,1);
}

void FUN_10008480(char *pBuffer,long lLength)
{
	SND_pc_tdstSampleVoice *pVoice;
	long lNb;
	long lVolume;
	SndBool bFilter;

	pVoice = SND_pc_pFirstVoice;
	lNb = 0;
	bFilter = FALSE;
	lVolume = 0;
	SND_pc_lNbAudible_1293 = 0;
	SND_pc_fn_vFillBuffer(pBuffer,0,lLength);
	if (lLength & 0xF)
		bFilter = TRUE;
	do
	{
		if (lLength && pVoice->bPlaying && !pVoice->bPaused)
		{
			if (pVoice->bAudible)
			{
				lVolume += pVoice->lVol;
				SND_pc_lNbAudible_1293++;
				if (pVoice->bPitchable)
				{
					if (SND_pc_lEffect_198 == 6)
					{
						switch (pVoice->l3C)
						{
						case 0:
							SND_pc_fn_vMixMono16Step(pVoice,pBuffer,lLength,0,1);
							lNb++;
							break;
						case 1:
							SND_pc_fn_vMixMono16Step(pVoice,pBuffer,lLength,1,1);
							lNb++;
							bFilter = TRUE;
							break;
						case 0x100:
							SND_pc_fn_vMixMono16Comb(pVoice,pBuffer,lLength,lNb,1);
							break;
						}
					}
					else
					{
						if (pVoice->bStereo)
							FUN_10008360(pVoice,pBuffer,lLength);
						else
							FUN_100083f0(pVoice,pBuffer,lLength);
						lNb++;
					}
				}
				else
				{
					if (SND_pc_lEffect_198 == 6)
					{
						switch (pVoice->l3C)
						{
						case 0:
							SND_pc_fn_vMixMono16Native(pVoice,pBuffer,lLength,0,1);
							break;
						case 1:
							SND_pc_fn_vMixMono16Native(pVoice,pBuffer,lLength,0,1);
							bFilter = TRUE;
							break;
						case 0x100:
							SND_pc_fn_vMixMono16Native(pVoice,pBuffer,lLength,0,1);
							break;
						}
					}
					else
					{
						if (pVoice->bStereo)
							FUN_10008360(pVoice,pBuffer,lLength);
						else
							FUN_100083f0(pVoice,pBuffer,lLength);
						lNb++;
					}
				}
			}
			else
			{
				pVoice->ulPos += pVoice->lInc * ((unsigned long)lLength >> 1);
				if (pVoice->ulPos >= pVoice->ulEnd)
				{
					if (pVoice->bResLoop)
						pVoice->ulPos = pVoice->ulLoop;
					else
						pVoice->bPlaying = FALSE;
				}
			}
			if (!pVoice->bPlaying && pVoice->bCallback)
			{
				pVoice->bCallback = FALSE;
				SND_pc_fn_vStartVoiceCallbackThread(pVoice);
			}
		}
		pVoice++;
	} while (pVoice < SND_pc_pLastVoice);
	if (lLength)
	{
		switch (SND_pc_lEffect_198)
		{
		case 1:
			SND_pc_fn_vApplyEchoDelay(pBuffer,lLength,0);
			break;
		case 2:
			SND_pc_fn_vApplyEchoDelay(pBuffer,lLength,1);
			break;
		case 3:
			SND_pc_fn_vApplyEchoDelay(pBuffer,lLength,2);
			break;
		case 4:
			SND_pc_fn_vApplyEchoDelay(pBuffer,lLength,3);
			break;
		case 5:
			SND_pc_fn_vApplySweptComb(pBuffer,lLength,0);
			break;
		case 6:
			if (bFilter)
				SND_pc_fn_vApplySideEcho(pBuffer,lLength);
			break;
		}
	}
}

void FUN_100086f0(char *pBuffer,long lLength)
{
	SND_pc_tdstSampleVoice *pVoice;
	long lNb;
	long lVolume;
	SndBool bFilter;

	pVoice = SND_pc_pFirstVoice;
	lNb = 0;
	bFilter = FALSE;
	lVolume = 0;
	SND_pc_lNbAudible_1293 = 0;
	SND_pc_fn_vFillBuffer(pBuffer,0,lLength);
	SND_pc_fn_vClearReverbSend((pBuffer - SND_pc_pBufferData_73344) / 2,lLength / 2);
	if (lLength & 0xF)
		bFilter = TRUE;
	do
	{
		if (lLength && pVoice->bPlaying)
		{
			if (pVoice->bAudible)
			{
				lVolume += pVoice->lVol;
				SND_pc_lNbAudible_1293++;
				if (pVoice->bPitchable)
				{
					if (SND_pc_lEffect_198 == 6)
					{
						switch (pVoice->l3C)
						{
						case 0:
							SND_pc_fn_vMixMono16Step(pVoice,pBuffer,lLength,0,1);
							lNb++;
							break;
						case 1:
							SND_pc_fn_vMixMono16Step(pVoice,pBuffer,lLength,0,1);
							lNb++;
							bFilter = TRUE;
							break;
						case 0x100:
							SND_pc_fn_vMixMono16Comb(pVoice,pBuffer,lLength,lNb,1);
							break;
						}
					}
					else
					{
						if (pVoice->bStereo)
							FUN_10008360(pVoice,pBuffer,lLength);
						else
							SND_pc_fn_vMixMono16StepSend(pVoice,pBuffer,lLength,0,(pBuffer - SND_pc_pBufferData_73344) / 2,1);
						break;
					}
				}
				else
				{
					if (SND_pc_lEffect_198 == 6)
					{
						switch (pVoice->l3C)
						{
						case 0:
						case 1:
						case 0x100:
							SND_pc_fn_vMixMono16NativeSend(pVoice,pBuffer,lLength,0,(pBuffer - SND_pc_pBufferData_73344) / 2,1);
							break;
						}
					}
					else
					{
						if (pVoice->bStereo)
							FUN_10008360(pVoice,pBuffer,lLength);
						else
							SND_pc_fn_vMixMono16NativeSend(pVoice,pBuffer,lLength,0,(pBuffer - SND_pc_pBufferData_73344) / 2,1);
						break;
					}
				}
			}
			else
			{
				pVoice->ulPos += pVoice->lInc * ((unsigned long)lLength >> 2);
				if (pVoice->ulPos > pVoice->ulEnd)
				{
					if (pVoice->bResLoop)
						pVoice->ulPos = pVoice->ulLoop;
					else
						pVoice->bPlaying = FALSE;
				}
			}
			if (!pVoice->bPlaying && pVoice->bCallback)
				SND_pc_fn_vStartVoiceCallbackThread(pVoice);
		}
		pVoice++;
	} while (pVoice < SND_pc_pLastVoice);
	if (lLength)
	{
		switch (SND_pc_lEffect_198)
		{
		case 1:
			SND_pc_fn_vApplyEchoDelay(pBuffer,lLength,0);
			break;
		case 2:
			SND_pc_fn_vApplyEchoDelay(pBuffer,lLength,1);
			break;
		case 3:
			SND_pc_fn_vApplyEchoDelay(pBuffer,lLength,2);
			break;
		case 4:
			SND_pc_fn_vApplyEchoDelay(pBuffer,lLength,3);
			break;
		case 5:
			SND_pc_fn_vApplySweptComb(pBuffer,lLength,0);
			break;
		case 6:
			if (bFilter)
				SND_pc_fn_vApplySideEcho(pBuffer,lLength);
			break;
		}
	}
	if (SND_pc_lNbAudible_1293)
		SND_pc_fn_vMixReverbFir32(pBuffer,SND_pc_stReverbParam.pwCoefs,lLength,(pBuffer - SND_pc_pBufferData_73344) / 2);
}

long	SND_pc_fn_lOpenMixerVolume(SDL_AudioStream *hWaveOut);
long	SND_pc_fn_lCloseMixerVolume(void);

void	SND_pc_fn_vSelectAudibleVoices(void);

void FUN_10008ae0(void)
{
	SND_pc_stReverbParam.fLowCut = 100.0f;
	SND_pc_stReverbParam.fHighCut = 7000.0f;
	SND_pc_stReverbParam.lNbTaps = 0x20;
	SND_pc_stReverbParam.lFilterType = 5;
	SND_pc_stReverbParam.bReady = FALSE;
	FUN_10007e60(&SND_pc_stReverbParam,SND_pc_stWaveFormat.nSamplesPerSec);
}

void FUN_10008b30(void)
{
	FUN_100082a0(SND_pc_stReverbParam);
}

void FUN_10008bd0(SND_pc_tdstBufferClient *pBuffer)
{
	unsigned long ulPos;
	long lNb;

	ulPos = ((SND_pc_a64_stVoice_9095[pBuffer->voice].ulPos < SND_pc_a64_stVoice_9095[pBuffer->voice].ulEnd) ? SND_pc_a64_stVoice_9095[pBuffer->voice].ulPos : SND_pc_a64_stVoice_9095[pBuffer->voice].ulEnd) >> 8;
	lNb = ulPos - pBuffer->uCallback.stAsync.ulLastPos;
	if (lNb >= 0)
		pBuffer->uCallback.stAsync.callback(pBuffer->uCallback.stAsync.user_id,pBuffer->uCallback.stAsync.ulLastPos,lNb,(char *)pBuffer->stRes.uRes.stSample.uData.stMem.pvPtrFirst + (pBuffer->uCallback.stAsync.ulLastPos << pBuffer->lShift));
	else
	{
		pBuffer->uCallback.stAsync.callback(pBuffer->uCallback.stAsync.user_id,pBuffer->uCallback.stAsync.ulLastPos,pBuffer->ulNbSamples - pBuffer->uCallback.stAsync.ulLastPos,(char *)pBuffer->stRes.uRes.stSample.uData.stMem.pvPtrFirst + (pBuffer->uCallback.stAsync.ulLastPos << pBuffer->lShift));
		pBuffer->uCallback.stAsync.callback(pBuffer->uCallback.stAsync.user_id,0,ulPos,pBuffer->stRes.uRes.stSample.uData.stMem.pvPtrFirst);
	}
	pBuffer->uCallback.stAsync.ulLastPos = (pBuffer->ulNbSamples != ulPos) ? ulPos : 0;
}

void FUN_10008c60(SND_pc_tdstBufferClient *pBuffer)
{
	pBuffer->uCallback.stSync.callback(pBuffer->uCallback.stSync.user_id,0,pBuffer->ulNbSamples,pBuffer->stRes.uRes.stSample.uData.stMem.pvPtrFirst);
	SND_pc_a64_stVoice_9095[pBuffer->voice].ulPos = 0;
}

void SND_pc_fn_vMixAndWriteBuffer(long lBuffer)
{
	char szError[256];
	SND_pc_tdstBufferClient *pBuffer;
	SND_pc_tdstBufferClient *pNext;
	unsigned long mmr;
	long i;

	SDL_LockMutex(SND_pc_hSampleMutex);
	if (SND_pc_bDolby)
		FUN_100086f0(SND_pc_a_pBuffers[lBuffer],SND_pc_lBufferLength);
	else
		FUN_10008480(SND_pc_a_pBuffers[lBuffer],SND_pc_lBufferLength);
	SNDLST2_M_DynamicForEachMovingElementOf(&SND_pc_stBufferClients.pList,pBuffer,pNext,i)
	{
		if (!pBuffer->bPaused && (pBuffer->voice == -1 || !SND_pc_a64_stVoice_9095[pBuffer->voice].bPaused))
		{
			switch (pBuffer->eType)
			{
			case BUFFER_ASYNCHRONE:
				FUN_10008bd0(pBuffer);
				break;
			case BUFFER_SYNCHRONE:
				FUN_10008c60(pBuffer);
				break;
			}
		}
	}
	SDL_UnlockMutex(SND_pc_hSampleMutex);
	mmr = SND_fn_ulWriteDevice(SND_pc_hWaveOut,SND_pc_a_pBuffers[lBuffer],SND_pc_lBufferLength);
	if (mmr)
	{
		SND_fn_ulGetDeviceErrorText(mmr,szError,256);
		SND_fn_vErrorBox(szError,"erreur avec waveWrite");
	}
}

void FUN_10008ed0(void)
{
	int i;

	SND_pc_lBufferSize = SND_pc_lBufferLength * SND_pc_lNbBuffers;
	SND_pc_pBufferData_73344 = (char *)SND_fn_pvMallocSnd(SND_pc_lBufferSize + 8);
	memset(SND_pc_pBufferData_73344,0,SND_pc_lBufferSize);
	for (i = 0; i < SND_pc_lNbBuffers; i++)
		SND_pc_a_pBuffers[i] = SND_pc_pBufferData_73344 + i * SND_pc_lBufferLength;
	FUN_100082b0();
	FUN_10008ae0();
}

void FUN_10008f40(void)
{
	SND_fn_vFreeSnd(SND_pc_pBufferData_73344);
	SND_pc_pBufferData_73344 = NULL;
	FUN_10008300();
	FUN_10008b30();
}

void SND_pc_fn_vOpenWaveOut(void)
{
	char szError[256];
	unsigned long mmr;
	int i;

	SND_pc_stWaveFormat.wFormatTag = SND_C_uwFormatPcm;
	SND_pc_stWaveFormat.nChannels = 2;
	SND_pc_stWaveFormat.nSamplesPerSec = 22050;
	SND_pc_stWaveFormat.wBitsPerSample = 16;
	SND_pc_stWaveFormat.nAvgBytesPerSec = 88200;
	SND_pc_stWaveFormat.nBlockAlign = 4;
	SND_pc_stWaveFormat.cbSize = 0;
	if (SND_pc_bRetryDriver)
	{
		mmr = SND_fn_ulOpenDevice(&SND_pc_hWaveOut,SND_pc_stWaveFormat.nSamplesPerSec,SND_pc_stWaveFormat.nChannels,SND_pc_stWaveFormat.wBitsPerSample);
		if (mmr)
		{
			SND_fn_ulGetDeviceErrorText(mmr,szError,256);
			SND_pc_bDriverTaken = FALSE;
		}
		else
		{
			SND_pc_bDriverTaken = TRUE;
			for (i = 0; i < SND_pc_lNbBuffers; i++)
			{
				if (SND_pc_bDriverTaken)
				{
					mmr = SND_fn_ulWriteDevice(SND_pc_hWaveOut,SND_pc_a_pBuffers[i],SND_pc_lBufferLength);
					if (mmr)
					{
						SND_fn_ulGetDeviceErrorText(mmr,szError,256);
						SND_fn_vErrorBox(szError,"erreur avec waveWrite");
						SND_fn_ulCloseDevice(SND_pc_hWaveOut);
						SND_pc_bDriverTaken = FALSE;
					}
				}
				SND_pc_lNextBuffer = (i + 1) % SND_pc_lNbBuffers;
			}
		}
	}
	if (SND_pc_bDriverTaken)
		SND_pc_fn_lOpenMixerVolume(SND_pc_hWaveOut);
	else
		SND_pc_fn_lOpenMixerVolume(NULL);
}

void SND_pc_fn_vCloseWaveOut(void)
{
	if (SND_pc_bInitDone && SND_pc_bDriverTaken)
	{
		SND_pc_fn_lCloseMixerVolume();
		SND_pc_bDriverTaken = FALSE;
		SND_fn_ulResetDevice(SND_pc_hWaveOut);
		SND_fn_ulCloseDevice(SND_pc_hWaveOut);
	}
}

void SND_pc_fn_vDesInitWaveOut(void)
{
	int i;

	if (SND_pc_bInitDone)
	{
		SND_pc_bRetryDriver = FALSE;
		if (SND_pc_bDriverTaken)
		{
			SND_pc_fn_lCloseMixerVolume();
			SND_pc_bDriverTaken = FALSE;
			SND_fn_ulResetDevice(SND_pc_hWaveOut);
			SND_fn_ulCloseDevice(SND_pc_hWaveOut);
		}
		SND_pc_bInitDone = FALSE;
		SDL_LockMutex(SND_pc_hSampleMutex);
		for (i = 0; i < SND_pc_C_NbVoices; i++)
			SND_fn_vStopSample(i);
		FUN_10008f40();
		SDL_UnlockMutex(SND_pc_hSampleMutex);
		SDL_DestroyMutex(SND_pc_hSampleMutex);
	}
}

void FUN_10009250(void)
{
	SND_fn_vDesInitSample();
}

int SND_pc_fn_iInitWaveOut(SND_pc_tdstInitMessage *pMsg)
{
	SND_pc_stWaveFormat.wFormatTag = SND_C_uwFormatPcm;
	SND_pc_stWaveFormat.nChannels = 2;
	SND_pc_stWaveFormat.nSamplesPerSec = 22050;
	SND_pc_stWaveFormat.wBitsPerSample = 16;
	SND_pc_stWaveFormat.nAvgBytesPerSec = 88200;
	SND_pc_stWaveFormat.nBlockAlign = 4;
	SND_pc_stWaveFormat.cbSize = 0;
	SND_pc_bDriverTaken = TRUE;
	SND_pc_bRetryDriver = TRUE;
	SND_pc_hSampleMutex = SDL_CreateMutex();
	SDL_LockMutex(SND_pc_hSampleMutex);
	FUN_10008ed0();
	SND_pc_fn_vOpenWaveOut();
	SND_fn_vSetStereoSample(TRUE);
	SDL_UnlockMutex(SND_pc_hSampleMutex);
	atexit(FUN_10009250);
	return SND_pc_bDriverTaken ? C_INIT_OK : C_INIT_FAILED;
}

/* The output thread of sdl_sndwave.c calls this each time the device has taken data; it
 * keeps SND_pc_l21E04 buffers queued ahead, as the waveOut thread keeps them in waveOut's queue
 * (one voice selection, then one mix per missing buffer). */
static void fn_vFeedSample(void)
{
	long lQueued;

	if (!SND_pc_bInitDone || !SND_pc_bDriverTaken)
		return;
	SDL_LockMutex(SND_pc_hSampleMutex);
	lQueued = SND_fn_lGetQueuedDevice();
	if (lQueued >= 0 && lQueued < SND_pc_l21E04 * SND_pc_lBufferLength)
	{
		SND_pc_fn_vSelectAudibleVoices();
		while (SND_pc_bDriverTaken && lQueued < SND_pc_l21E04 * SND_pc_lBufferLength)
		{
			SND_pc_fn_vMixAndWriteBuffer(SND_pc_lNextBuffer);
			SND_pc_lNextBuffer = (SND_pc_lNextBuffer + 1) % SND_pc_lNbBuffers;
			lQueued += SND_pc_lBufferLength;
		}
	}
	SDL_UnlockMutex(SND_pc_hSampleMutex);
}

void SND_pc_fn_vSelectAudibleVoices(void)
{
	SND_pc_tdstSampleVoice *a10_pVoice[10];
	SND_pc_tdstSampleVoice **ppVoice;
	SND_pc_tdstSampleVoice *pVoice;
	long lNb;
	int i;

	pVoice = SND_pc_pFirstVoice;
	lNb = 0;
	if (SND_pc_bDriverTaken)
	{
		memset(a10_pVoice,0,sizeof(a10_pVoice));
		ppVoice = a10_pVoice;
		do
		{
			i = 0;
			pVoice->bAudible = FALSE;
			if (pVoice->lVol > 3 && pVoice->bPlaying && !pVoice->bPaused)
			{
				if (lNb < 10)
				{
					lNb++;
					*ppVoice++ = pVoice;
				}
				else
				{
					for (i = 0; i < 10; i++)
					{
						if (a10_pVoice[i]->prio < pVoice->prio)
							break;
						if (a10_pVoice[i]->prio == pVoice->prio && a10_pVoice[i]->lVol < pVoice->lVol)
							break;
					}
					if (i < 10)
						a10_pVoice[i] = pVoice;
				}
			}
			pVoice++;
		} while (pVoice < SND_pc_pLastVoice);
		for (i = 0; i < lNb; i++)
			a10_pVoice[i]->bAudible = TRUE;
	}
	else
	{
		for (i = 0; i < 10; i++)
			SND_pc_a64_stVoice_9095[i].bAudible = FALSE;
	}
}

long FUN_10009880(tdstBlockResourceMem *pRes,SndReal rFreq)
{
	if (!rFreq)
		return 1;
	return SND_fn_rMulRealRealSnd(pRes->uRes.stSample.ulInc0,rFreq);
}

SndBool FUN_100098b0(SND_tdxHandle voice,SampleParam *par)
{
	SND_pc_tdstSampleVoice *pVoice;
	tdstBlockResourceMem *pRes;
	long lInc;
	long lDelta;
	long lNbSteps;

	pVoice = &SND_pc_a64_stVoice_9095[voice];
	pRes = pVoice->pRes;
	if (pVoice->bPlaying)
	{
		pVoice->lVol = (par->ucVol * pVoice->pRes->ucVolume) >> 7;
		if (pVoice->bStereo && !pVoice->bBuffer)
			pVoice->lVol >>= 1;
		lInc = FUN_10009880(pRes,par->Freq);
		pVoice->lNbIncSteps = 0;
		if (pVoice->lIncRampLength)
		{
			lDelta = labs(lInc - pVoice->lInc);
			lNbSteps = (lDelta + pVoice->lIncRampLength - 1) / pVoice->lIncRampLength;
			if (lNbSteps)
			{
				pVoice->lIncStep = lDelta / lNbSteps;
				if (lInc > pVoice->lInc)
					pVoice->lNbIncSteps = lNbSteps;
				else
					pVoice->lNbIncSteps = -lNbSteps;
			}
		}
		else
		{
			pVoice->lNbIncSteps = 0;
			pVoice->lInc = lInc;
		}
		pVoice->lIncRampLength = 0;
		if (SND_pc_bStereo)
		{
			if (SND_pc_bReverse)
				pVoice->lPan = 0x7F - par->ucPan;
			else
				pVoice->lPan = par->ucPan;
			pVoice->lPan = max(min(pVoice->lPan,0x7F),0);
		}
		else
			pVoice->lPan = 0x40;
		pVoice->lSpace = par->ucSpace;
		return TRUE;
	}
	return FALSE;
}

void FUN_100099f0(SND_tdxHandle voice)
{
	SND_pc_a64_stVoice_9095[voice].bLooping = FALSE;
	SND_pc_a64_stVoice_9095[voice].bPlaying = FALSE;
	if (SND_pc_a64_stVoice_9095[voice].bCallback)
	{
		SND_pc_a64_stVoice_9095[voice].bCallback = FALSE;
		SND_pc_a64_stVoice_9095[voice].fn_callback(SND_pc_a64_stVoice_9095[voice].par_callback);
	}
}

/* 0x10009a50 */
typedef int SND_pc_tdKnob9A50_0,SND_pc_tdKnob9A50_1,SND_pc_tdKnob9A50_2,SND_pc_tdKnob9A50_3,SND_pc_tdKnob9A50_4;

SND_tdxHandle FUN_10009a50(tdstBlockResourceMem *pRes,SampleParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback,SndBool bBuffer)
{
	SND_pc_tdstSampleVoice *pVoice;
	SND_tdxHandle voice;

	for (voice = 0; voice < SND_pc_C_NbVoices; voice++)
		if (!SND_pc_a64_stVoice_9095[voice].bPlaying)
			break;
	if (voice == SND_pc_C_NbVoices)
	{
		SND_M_DisplayErrorEx(0x17,"",3);
		return C_PLAY_FAILED;
	}
	pVoice = &SND_pc_a64_stVoice_9095[voice];
	pVoice->bBuffer = bBuffer;
	pVoice->prio = prio;
	pVoice->pvData = pRes->uRes.stSample.uData.stMem.pvPtrFirst;
	pVoice->ulPos = 0;
	pVoice->ulEnd = pRes->uRes.stSample.uData.stMem.ulNbEch << 8;
	pVoice->ulLoop = pRes->uRes.stSample.uData.stMem.ulNbEchLoop << 8;
	pVoice->pRes = pRes;
	pVoice->bResLoop = pRes->uRes.stSample.bLoop;
	pVoice->bLooping = FALSE;
	pVoice->bCallback = FALSE;
	pVoice->lIncRampLength = 0;
	pVoice->lNbIncSteps = 0;
	pVoice->l3C = 0;
	pVoice->bPitchable = pRes->uRes.stSample.bPitchable;
	if (pRes->uRes.stSample.uwNbChannels == 2)
		pVoice->bStereo = TRUE;
	else
		pVoice->bStereo = FALSE;
	pVoice->lVol = (par->ucVol * pRes->ucVolume) >> 7;
	if (pVoice->bStereo && !bBuffer)
		pVoice->lVol >>= 1;
	if (pVoice->lVol < 3)
		pVoice->bAudible = FALSE;
	else
		pVoice->bAudible = TRUE;
	pVoice->lInc = FUN_10009880(pRes,par->Freq);
	if (pRes->uRes.stSample.uwResolution == 16)
		pVoice->b8Bits = FALSE;
	else
		pVoice->b8Bits = TRUE;
	if (SND_pc_bStereo)
	{
		if (SND_pc_bReverse)
			pVoice->lPan = 0x7F - par->ucPan;
		else
			pVoice->lPan = par->ucPan;
		pVoice->lPan = max(min(pVoice->lPan,0x7F),0);
	}
	else
		pVoice->lPan = 0x40;
	pVoice->lSpace = par->ucSpace;
	pVoice->bPaused = FALSE;
	if (fn_callback)
	{
		pVoice->bCallback = TRUE;
		pVoice->fn_callback = fn_callback;
		pVoice->par_callback = par_callback;
	}
	else if (pRes->uRes.stSample.bLoop)
		pVoice->bLooping = TRUE;
	pVoice->pRes = pRes;
	pVoice->bPlaying = TRUE;
	return voice;
}

void SND_pc_fn_vTakeWaveOut(void)
{
	SDL_LockMutex(SND_pc_hSampleMutex);
	SND_pc_fn_vOpenWaveOut();
	SDL_UnlockMutex(SND_pc_hSampleMutex);
}

void SND_pc_fn_vReleaseWaveOut(void)
{
	if (SND_pc_bInitDone && SND_pc_bDriverTaken)
	{
		SDL_LockMutex(SND_pc_hSampleMutex);
		SND_pc_fn_vCloseWaveOut();
		SDL_UnlockMutex(SND_pc_hSampleMutex);
	}
}

SND_tdxHandle SND_fn_lPlaySample(tduRefRes res,SampleParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback)
{
	if (res.pstPtr->bIsLoaded && (SND_pc_bDriverTaken || res.pstPtr->uRes.stSample.bLoop))
		return FUN_10009a50(res.pstPtr,par,prio,fn_callback,par_callback,FALSE);
	return C_PLAY_FAILED;
}

SndBool SND_fn_bSetParamSample(SND_tdxHandle voice,SampleParam *par)
{
	return FUN_100098b0(voice,par);
}

SndBool SND_fn_bTestIsPlayingSample(SND_tdxHandle voice)
{
	return SND_pc_a64_stVoice_9095[voice].bPlaying;
}

void SND_fn_vStopSample(SND_tdxHandle voice)
{
	SDL_LockMutex(SND_pc_hSampleMutex);
	FUN_100099f0(voice);
	SDL_UnlockMutex(SND_pc_hSampleMutex);
}

void SND_fn_vPauseSample(SND_tdxHandle voice)
{
	SND_pc_a64_stVoice_9095[voice].bPaused = TRUE;
	SND_pc_a64_stVoice_9095[voice].lNbIncSteps = 0;
	SND_pc_a64_stVoice_9095[voice].lIncRampLength = 0;
}

void SND_fn_vResumeSample(SND_tdxHandle voice)
{
	SND_pc_a64_stVoice_9095[voice].bPaused = FALSE;
	SND_pc_a64_stVoice_9095[voice].lNbIncSteps = 0;
	SND_pc_a64_stVoice_9095[voice].lIncRampLength = 0;
}

void SND_fn_vSetStereoSample(SndBool active)
{
	SND_pc_bStereo = active;
}

/* SDL: the thread-side init (SND_pc_fn_iInitWaveOut) runs on the calling thread; the output thread
 * starts first, as the waveOut thread does, and feeds once the init is done. */
int SND_fn_iInitSample(SND_tdstInitStruct *pInitStruct)
{
	SND_pc_tdstInitMessage stMsg;

	if (!SND_fn_bStartOutputThread(fn_vFeedSample))
	{
		SND_M_DisplayError(0x1E,"");
		return C_INIT_FAILED;
	}
	stMsg.pInitStruct = pInitStruct;
	SND_pc_fn_iInitWaveOut(&stMsg);
	stMsg.iResult = C_INIT_OK;

	while (1)
	{
		if (SND_pc_bDriverTaken)
			break;
		switch (snd_erreur_init(0x1F))
		{
		case 2:
			break;
		default:
			SND_M_DisplayError(0x11,"");
		case 3:
			SND_pc_bRetryDriver = FALSE;
			break;
		case 4:
			SND_pc_bRetryDriver = FALSE;
			exit(0);
			break;
		}
		if (SND_pc_bDriverTaken || !SND_pc_bRetryDriver)
			break;
		SND_pc_fn_vTakeWaveOut();
	}

	SND_pc_bInitDone = TRUE;
	return stMsg.iResult;
}

/* SDL: the output thread stops first, then the device closes (the waveOut thread's last steps). */
void SND_fn_vDesInitSample(void)
{
	if (SND_pc_bInitDone)
	{
		SND_fn_vStopOutputThread();
		SND_pc_fn_vDesInitWaveOut();
	}
}

void SND_fn_vSetEffectSample(long num)
{
	SND_pc_lEffectState = 0;
	switch (num)
	{
	case 0:
		SND_pc_lEffect_198 = 0;
		break;
	case 1:
		SND_pc_lEffect_198 = 1;
		break;
	case 2:
		SND_pc_lEffect_198 = 2;
		break;
	case 3:
		SND_pc_lEffect_198 = 3;
		break;
	case 4:
		SND_pc_lEffect_198 = 4;
		break;
	case 5:
		SND_pc_lEffect_198 = 5;
		break;
	case 6:
		SND_pc_lEffect_198 = 6;
		break;
	}
}

void SND_fn_vUnLoadResSample(tdstBlockResourceMem* mem)
{
	if (!mem->eStorage && mem->uRes.stSample.uData.stMem.pvPtrFirst)
		SND_fn_vFreeSnd(mem->uRes.stSample.uData.stMem.pvPtrFirst);
	mem->uRes.stSample.uData.stMem.pvPtrFirst = NULL;
	mem->eType = 0;
}

void SND_fn_vConvertResDiskToMemSample(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,void* ptrBegin)
{
	mem->Id = disk->Id;
	mem->eType = disk->eType;
	mem->eStorage = disk->eStorage;
	mem->ucVolume = disk->ucVolume;
	mem->bIsLoaded = TRUE;
	mem->uRes.stSample.eZip = SAMPLE_PCM;
	mem->uRes.stSample.bPitchable = disk->uRes.stSample.bPitchable;
	mem->uRes.stSample.bVolable = disk->uRes.stSample.bVolable;
	mem->uRes.stSample.bPanable = disk->uRes.stSample.bPanable;
	mem->uRes.stSample.bSpacable = disk->uRes.stSample.bSpacable;
	mem->uRes.stSample.bReverbable = disk->uRes.stSample.bReverbable;
	mem->uRes.stSample.bStream = disk->uRes.stSample.bStream;
	mem->uRes.stSample.bLoop = disk->uRes.stSample.bLoop;
	mem->uRes.stSample.ulInc0 = (disk->uRes.stSample.ulFreq << 8) / SND_pc_stWaveFormat.nSamplesPerSec;
	mem->uRes.stSample.ulFreq = disk->uRes.stSample.ulFreq;
	mem->uRes.stSample.uwResolution = disk->uRes.stSample.uwResolution;
	mem->uRes.stSample.uwNbChannels = disk->uRes.stSample.uwNbChannels;
	mem->uRes.stSample.uData.stMem.ulNbEchLoop = disk->uRes.stSample.ulStartLoop;
	if (disk->uRes.stSample.bLoop)
		mem->uRes.stSample.uData.stMem.ulNbEch = disk->uRes.stSample.pc_ulLoopLength + disk->uRes.stSample.ulStartLoop;
	else
		mem->uRes.stSample.uData.stMem.ulNbEch = disk->ulDataSize;
	if (mem->uRes.stSample.uData.stMem.ulNbEch > disk->ulDataSize)
		mem->uRes.stSample.uData.stMem.ulNbEch = disk->ulDataSize;
	if (mem->uRes.stSample.uwResolution == 16)
	{
		mem->uRes.stSample.uData.stMem.ulNbEchLoop >>= 1;
		mem->uRes.stSample.uData.stMem.ulNbEch >>= 1;
	}
	else
		SND_M_DisplayError(0x15,"8 bits samples are not allowed");
	if (mem->uRes.stSample.uwNbChannels == 2)
	{
		mem->uRes.stSample.uData.stMem.ulNbEchLoop >>= 1;
		mem->uRes.stSample.uData.stMem.ulNbEch >>= 1;
	}
	if (ptrBegin)
		mem->uRes.stSample.uData.stMem.pvPtrFirst = ptrBegin;
	else
		mem->uRes.stSample.uData.stMem.pvPtrFirst = NULL;
	mem->uRes.stSample.uData.stMem.ulNbEchLoop &= ~1;
	mem->uRes.stSample.uData.stMem.ulNbEch &= ~1;
}

SndBool SND_fn_bLoadResBinarySample(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc)
{
	char szFileName[256];
	void *ptr;

	if (disk->eStorage)
		ptr = pDataBloc + disk->ulDataOffset;
	else
	{
		ptr = SND_fn_pvMallocSnd(disk->ulDataSize);
		SND_fn_vResolveFileName(disk->uRes.stSample.szFileName,szFileName);
		if (!SND_fn_bLoadDataInMem(ptr,disk->ulDataSize,szFileName,disk->ulDataOffset))
		{
			SND_M_DisplayError(0x0B,szFileName);
			SND_fn_vFreeSnd(ptr);
			ptr = NULL;
		}
	}
	SND_fn_vConvertResDiskToMemSample(disk,mem,ptr);
	return TRUE;
}

SND_tdxHandle FUN_1000a4f0(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SampleParam* par,SND_tdxHandle user_id)
{
	SND_pc_tdstBufferClient *pBuffer;
	tdstTypeSampleMem *pSample;
	void *pData;

	if (pformat->uFormat.stPCM.uwResolution != 16 || !SND_pc_bDriverTaken)
		return -1;

	pBuffer = (SND_pc_tdstBufferClient *)SND_fn_pvMallocSnd(sizeof(SND_pc_tdstBufferClient));
	SNDLST2_M_DynamicInitElement(pBuffer);
	pBuffer->eType = BUFFER_ASYNCHRONE;
	pBuffer->pRes = &pBuffer->stRes;
	pBuffer->ulNbSamples = pformat->uFormat.stPCM.ulNbSamples;
	pBuffer->lShift = (pformat->uFormat.stPCM.uwResolution != 8) + (pformat->uFormat.stPCM.uwNbChannels != 1);
	pBuffer->uCallback.stAsync.callback = pCallback->uCallback.CallbackASynchrone;
	pBuffer->uCallback.stAsync.user_id = user_id;
	pBuffer->uCallback.stAsync.ulLastPos = 0;
	pBuffer->bPaused = FALSE;
	pBuffer->pRes->Id = (tdxId)-1;
	pBuffer->stRes.eType = 1;
	pBuffer->stRes.eStorage = 0;
	pBuffer->stRes.ucVolume = 0x7F;
	pBuffer->stRes.bIsLoaded = TRUE;
	pSample = &pBuffer->stRes.uRes.stSample;
	pSample->bPitchable = TRUE;
	pSample->bVolable = TRUE;
	pSample->bPanable = TRUE;
	pSample->bSpacable = TRUE;
	pSample->bReverbable = TRUE;
	pSample->bStream = FALSE;
	pSample->bLoop = TRUE;
	pSample->uData.stMem.pvPtrFirst = pData = SND_fn_pvMallocSnd(pBuffer->ulNbSamples << pBuffer->lShift);
	pSample->uData.stMem.ulNbEchLoop = 0;
	pSample->uData.stMem.ulNbEch = pformat->uFormat.stPCM.ulNbSamples;
	pSample->ulInc0 = (pformat->uFormat.stPCM.ulFreq << 8) / SND_pc_stWaveFormat.nSamplesPerSec;
	pSample->ulFreq = pformat->uFormat.stPCM.ulFreq;
	pSample->uwResolution = pformat->uFormat.stPCM.uwResolution;
	pSample->uwNbChannels = pformat->uFormat.stPCM.uwNbChannels;
	memset(pData,0,pBuffer->ulNbSamples << pBuffer->lShift);
	pBuffer->uCallback.stAsync.callback(user_id,0,pformat->uFormat.stPCM.ulNbSamples,pSample->uData.stMem.pvPtrFirst);
	pBuffer->voice = FUN_10009a50(pBuffer->pRes,par,0,NULL,0,TRUE);

	SDL_LockMutex(SND_pc_hSampleMutex);
	SNDLST2_M_DynamicIsolate(pBuffer);
	SNDLST2_M_DynamicAddTail(&SND_pc_stBufferClients.pList,pBuffer);
	SDL_UnlockMutex(SND_pc_hSampleMutex);

	return (SND_tdxHandle)pBuffer;
}

SND_tdxHandle FUN_1000a720(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SampleParam* par,SND_tdxHandle user_id)
{
	SND_pc_tdstBufferClient *pBuffer;
	tdstTypeSampleMem *pSample;
	void *pData;

	if (pformat->uFormat.stPCM.uwResolution != 16 || !SND_pc_bDriverTaken)
		return -1;

	pBuffer = (SND_pc_tdstBufferClient *)SND_fn_pvMallocSnd(sizeof(SND_pc_tdstBufferClient));
	SNDLST2_M_DynamicInitElement(pBuffer);
	pBuffer->eType = BUFFER_SYNCHRONE;
	pBuffer->pRes = &pBuffer->stRes;
	pBuffer->ulNbSamples = (unsigned long)((double)SND_pc_lBufferLength * pformat->uFormat.stPCM.ulFreq / ((double)SND_pc_stWaveFormat.nBlockAlign * SND_pc_stWaveFormat.nSamplesPerSec));
	pBuffer->lShift = (pformat->uFormat.stPCM.uwResolution != 8) + (pformat->uFormat.stPCM.uwNbChannels != 1);
	pBuffer->uCallback.stSync.callback = pCallback->uCallback.CallbackSynchrone;
	pBuffer->uCallback.stSync.user_id = user_id;
	pBuffer->bPaused = FALSE;
	pBuffer->pRes->Id = (tdxId)-1;
	pBuffer->stRes.eType = 1;
	pBuffer->stRes.eStorage = 0;
	pBuffer->stRes.ucVolume = 0x7F;
	pBuffer->stRes.bIsLoaded = TRUE;
	pSample = &pBuffer->stRes.uRes.stSample;
	pSample->bPitchable = TRUE;
	pSample->bVolable = TRUE;
	pSample->bPanable = TRUE;
	pSample->bSpacable = TRUE;
	pSample->bReverbable = TRUE;
	pSample->bStream = FALSE;
	pSample->bLoop = TRUE;
	pSample->uData.stMem.pvPtrFirst = pData = SND_fn_pvMallocSnd(pBuffer->ulNbSamples << pBuffer->lShift);
	pSample->uData.stMem.ulNbEchLoop = 0;
	pSample->uData.stMem.ulNbEch = pBuffer->ulNbSamples;
	pSample->ulInc0 = (pformat->uFormat.stPCM.ulFreq << 8) / SND_pc_stWaveFormat.nSamplesPerSec;
	pSample->ulFreq = pformat->uFormat.stPCM.ulFreq;
	pSample->uwResolution = pformat->uFormat.stPCM.uwResolution;
	pSample->uwNbChannels = pformat->uFormat.stPCM.uwNbChannels;
	memset(pData,0,pBuffer->ulNbSamples << pBuffer->lShift);
	pBuffer->voice = FUN_10009a50(pBuffer->pRes,par,0,NULL,0,TRUE);

	SDL_LockMutex(SND_pc_hSampleMutex);
	SNDLST2_M_DynamicIsolate(pBuffer);
	SNDLST2_M_DynamicAddTail(&SND_pc_stBufferClients.pList,pBuffer);
	SDL_UnlockMutex(SND_pc_hSampleMutex);

	return (SND_tdxHandle)pBuffer;
}

void SND_fn_vSetParamBufferSample(SND_tdxHandle id_buffer,SampleParam *par)
{
	if (id_buffer != -1)
	{
		if (par)
			SND_fn_bSetParamSample(((SND_pc_tdstBufferClient *)id_buffer)->voice,par);
		else
			SND_fn_bSetParamSample(((SND_pc_tdstBufferClient *)id_buffer)->voice,&C_SAMPLEPARAM_NEUTRE);
	}
}

void SND_fn_vDeleteBufferSample(SND_tdxHandle id_buffer)
{
	SND_pc_tdstBufferClient *pBuffer;

	SDL_LockMutex(SND_pc_hSampleMutex);
	pBuffer = (SND_pc_tdstBufferClient *)id_buffer;
	if (id_buffer != -1)
	{
		FUN_100099f0(pBuffer->voice);
		if (pBuffer->stRes.uRes.stSample.uData.stMem.pvPtrFirst)
			SND_fn_vFreeSnd(pBuffer->stRes.uRes.stSample.uData.stMem.pvPtrFirst);
		SNDLST2_M_DynamicIsolate(pBuffer);
		SND_fn_vFreeSnd(pBuffer);
	}
	SDL_UnlockMutex(SND_pc_hSampleMutex);
}

void SND_fn_vPauseBufferSample(SND_tdxHandle id_buffer)
{
	if (id_buffer != -1)
	{
		((SND_pc_tdstBufferClient *)id_buffer)->bPaused = TRUE;
		SND_fn_vPauseSample(((SND_pc_tdstBufferClient *)id_buffer)->voice);
	}
}

void SND_fn_vResumeBufferSample(SND_tdxHandle id_buffer)
{
	if (id_buffer != -1)
	{
		((SND_pc_tdstBufferClient *)id_buffer)->bPaused = FALSE;
		SND_fn_vResumeSample(((SND_pc_tdstBufferClient *)id_buffer)->voice);
	}
}

SndReal SND_fn_rGetPosBufferSample(SND_tdxHandle id_buffer)
{
	if (id_buffer != -1)
	{
		switch (((SND_pc_tdstBufferClient *)id_buffer)->eType)
		{
		case BUFFER_ASYNCHRONE:
			return SND_fn_rGetPosSample(((SND_pc_tdstBufferClient *)id_buffer)->voice);
		case BUFFER_SYNCHRONE:
			return SND_fn_rGetPosSample(((SND_pc_tdstBufferClient *)id_buffer)->voice);
		default:
			return SND_fn_rGetPosSample(((SND_pc_tdstBufferClient *)id_buffer)->voice);
		}
	}
	return -2;
}

SND_tdxHandle SND_fn_lCreateNewBufferExSample(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SampleParam* par,SND_tdxHandle user_id)
{
	switch (pCallback->eType)
	{
	case BUFFER_ASYNCHRONE:
		return FUN_1000a4f0(pformat,pCallback,par,user_id);
	case BUFFER_SYNCHRONE:
		return FUN_1000a720(pformat,pCallback,par,user_id);
	default:
		return -1;
	}
}

__declspec(dllexport) SndBool SND_CALL SND_fn_bCanFreeDataSample(void)
{
	return FALSE;
}

void FUN_1000acb0(void)
{
	int i;

	SND_pc_fn_vTakeWaveOut();

	while (1)
	{
		if (SND_pc_bDriverTaken)
			break;
		if (SND_pc_bRetryDriver)
		{
			switch (snd_erreur_init(0x1F))
			{
			case 2:
				break;
			default:
				SND_M_DisplayError(0x11,"");
			case 3:
				SND_pc_bRetryDriver = FALSE;
				break;
			case 4:
				SND_pc_bRetryDriver = FALSE;
				exit(0);
				break;
			}
		}
		if (SND_pc_bDriverTaken || !SND_pc_bRetryDriver)
			break;
		SND_pc_fn_vTakeWaveOut();
	}
	if (!SND_pc_bRetryDriver)
	{
		for (i = 0; i < SND_pc_C_NbVoices; i++)
			SND_fn_vStopSample(i);
	}
}

void SND_fn_vReleaseDriverSample(void)
{
	if (!SND_pc_bReleased)
	{
		SND_pc_bReleased = TRUE;
		SND_pc_fn_vReleaseWaveOut();
	}
}

void SND_fn_vRestoreDriverSample(void)
{
	if (SND_pc_bReleased)
	{
		SND_pc_bReleased = FALSE;
		if (!SND_pc_bForceReleased)
			FUN_1000acb0();
	}
}

SndReal SND_fn_rGetPosSample(SND_tdxHandle voice)
{
	SND_pc_tdstSampleVoice *pVoice;

	pVoice = &SND_pc_a64_stVoice_9095[voice];
	if (pVoice->bPlaying)
	{
		if ((pVoice->ulPos >> 8) > (unsigned long)SND_pc_lLatency)
			return SND_fn_rDivRealRealSnd((pVoice->ulPos >> 8) - SND_pc_lLatency,pVoice->pRes->uRes.stSample.ulFreq);
		return 0;
	}
	return -2;
}

void SND_fn_vSynchroSample()
{
}

SndBool SND_fn_bIsResourceLoopingSample(tduRefRes res)
{
	return res.pstPtr->uRes.stSample.bLoop;
}

unsigned char	SND_pc_a2B160_2222[0x6C40];
unsigned char	SND_pc_a31DA0_74744[0x3FE0];
unsigned char	SND_pc_a35D80_779[0x10];
unsigned char	SND_pc_a35D90_618[8];
unsigned char	SND_pc_a35DA0_5989[0x3FF0];
unsigned char	SND_pc_a39DA0_785[0x4000];
unsigned char	SND_pc_a3DE00_8880[0x4000];
unsigned char	SND_pc_a41E20_1278[0x3FE0];
unsigned char	SND_pc_a45E18[8];
unsigned char	SND_pc_a45E20[0x3FF0];
unsigned char	SND_pc_a49E20[0x4000];
unsigned char	SND_pc_a4E080[0x8000];
unsigned char	SND_pc_a560A0_9930[0x2AF80];
unsigned char	SND_pc_a81020_10[0x10];

unsigned char	SND_pc_a28480_99[0x10C0];
unsigned char	SND_pc_a3DDC0_9864[0x1C];
unsigned char	SND_pc_a45E10_849[8];
unsigned char	SND_pc_a4DE40_7192[0x200];
unsigned char	SND_pc_a4E060[0x20];
unsigned char	SND_pc_a81038_0[8];
