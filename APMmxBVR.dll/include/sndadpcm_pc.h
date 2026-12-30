#ifndef _SNDADPCM_PC_H_
#define _SNDADPCM_PC_H_

#include <SDL3/SDL_mutex.h>

#define SND_pc_C_lNbVoicesADPCM			30		/* 0x100E67D8 */
#define SND_pc_C_lNbThemeVoicesADPCM	1		/* 0x100E66F0 */
#define SND_pc_C_lStreamBufferSize		60000	/* 0x100163E8 */
#define SND_pc_C_lMixBufferSamples		3000

/* The .apm header and the decoder state are the file's 4-byte fields (the header is read from
   the file as it is, the sample data follow it): long is 8 bytes on LP64 (Linux x86_64) */
typedef int						SND_pc_tdxLongADPCM;
typedef unsigned int			SND_pc_tdxULongADPCM;

typedef struct SND_pc_tdstDecoderStateADPCM_
{
	SND_pc_tdxLongADPCM	a7_l[7];
} SND_pc_tdstDecoderStateADPCM;

typedef struct SND_pc_tdstHeaderADPCM_
{
	unsigned short					uwFormatTag;
	unsigned short					uwNbChannels;
	SND_pc_tdxULongADPCM			ulFreq;
	SND_pc_tdxULongADPCM			a3_ulUnused[3];
	SND_pc_tdxULongADPCM			ulSignature;
	SND_pc_tdxULongADPCM			ulUnused18;
	SND_pc_tdxULongADPCM			ulNbSamples;
	SND_pc_tdxULongADPCM			ulLoopStart;
	SND_pc_tdxULongADPCM			ulLoopLength;
	SND_pc_tdstDecoderStateADPCM	stState;
	SND_pc_tdstDecoderStateADPCM	stLoopState;
	SND_pc_tdxULongADPCM			ulUnused60;
} SND_pc_tdstHeaderADPCM;

typedef struct SND_pc_tdstVoiceADPCM_ SND_pc_tdstVoiceADPCM;
struct SND_pc_tdstVoiceADPCM_
{
	short							wNbChannels;
	unsigned short					uwFreq;
	SND_td_pfn_vSoundCallback		fn_callback;
	SND_tdxHandle							par_callback;
	SndBool							bVolable;
	SndBool							bPanable;
	SndBool							bPitchable;
	long							lStaticVolume;
	SndBool							bPaused;
	SndBool							bStream;
	SndBool							bLoop;
	SndBool							bActive;
	SndBool							bFade;
	SndBool							bFadeDone;
	SndBool							bCallbackDone;
	long							lVolume;
	long							lPan;
	unsigned long					ulStep;
	long							lGainLeft;
	long							lGainRight;
	unsigned long					ulNbSamples;
	unsigned long					ulTime;
	unsigned long					ulLoopStart;
	unsigned long					ulLoopLength;
	unsigned long					ulPos;
	char							*p_cData;
	char							*p_cCurrent;
	char							*p_cEnd;
	tdhSndFile						hFile;
	SND_pc_tdstDecoderStateADPCM	stState;
	SND_pc_tdstDecoderStateADPCM	stCurrentState;
	SND_pc_tdstDecoderStateADPCM	stLoopState;
	SND_pc_tdstVoiceADPCM			*p_stNext;
	unsigned long					ulFadeLength;
	unsigned long					ulFadeStep;
	tdstBlockResourceMem			*p_stRes;
	SND_pc_tdstVoiceADPCM			**pp_stHandle;
	SndBool							bTheme;
	SndBool							bEnded;
	unsigned long					ulEndTime;
};

/* 0x100055C0 */
void	SND_pc_fn_vSaturateMixToPcm16ADPCM(long *p_lMix,long *p_lMixEnd,void **pp_vDest);

void	SND_pc_fn_vMixVoiceADPCM(long *p_lMix,long *p_lMixEnd,long *p_lDecoded,SND_pc_tdstVoiceADPCM *p_stVoice);

void	SND_pc_fn_vDecodeMonoADPCM(unsigned long ulNbSamples,char **pp_cSrc,long **pp_lDest,SND_pc_tdstDecoderStateADPCM *p_stState);
void	SND_pc_fn_vDecodeStereoADPCM(unsigned long ulNbSamples,char **pp_cSrc,long **pp_lDest,SND_pc_tdstDecoderStateADPCM *p_stState);

void	SND_pc_fn_vInitializeCriticalSectionADPCM(SDL_Mutex **p_stCriticalSection);
void	SND_pc_fn_vDeleteCriticalSectionADPCM(SDL_Mutex **p_stCriticalSection);
void	SND_pc_fn_vEnterCriticalSectionADPCM(SDL_Mutex **p_stCriticalSection);
void	SND_pc_fn_vLeaveCriticalSectionADPCM(SDL_Mutex **p_stCriticalSection);
long	SND_pc_fn_lOpenStreamADPCM(char *szFileName,SND_pc_tdstVoiceADPCM *p_stVoice,SND_pc_tdstHeaderADPCM **pp_stHeader);
long	SND_pc_fn_lCloseStreamADPCM(SND_pc_tdstVoiceADPCM *p_stVoice);
long	FUN_10001150(unsigned long ulNbSamples,SND_pc_tdstVoiceADPCM *p_stVoice);
void	SND_pc_fn_vSetVolumePanADPCM(SND_pc_tdstVoiceADPCM *p_stVoice,long lVolume,long lPan);
void	FUN_100012f0(SND_pc_tdstVoiceADPCM *p_stVoice,SndReal rDuration);
long	FUN_10001360(void);
long	FUN_100013a0(tdstBlockResourceMem *p_stRes,SampleParam *par,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback,tdstBlockResourceMem *p_stNextRes,SND_pc_tdstVoiceADPCM ***ppp_stHandle,unsigned long ulTime);
long	SND_pc_fn_lStopVoiceADPCM(SND_pc_tdstVoiceADPCM **pp_stHandle);
void	FUN_10001700(SND_pc_tdstVoiceADPCM **pp_stHandle);
long	FUN_10001740(SND_pc_tdstVoiceADPCM *p_stVoice,unsigned long ulTime);
long	FUN_100018d0(SndBool bStream,unsigned long ulNbSamples,void *p_vDest,unsigned long ulTime);
long	FUN_10001bb0(unsigned long ulSignature);
long	FUN_10001c30(SND_pc_tdstVoiceADPCM **pp_stHandle,SampleParam *par);
long	FUN_10001cb0(SND_pc_tdstVoiceADPCM *p_stVoice,tdstBlockResourceMem *p_stRes,SND_pc_tdstHeaderADPCM **pp_stHeader);
long	FUN_10001dc0(SND_pc_tdstVoiceADPCM *p_stVoice,SampleParam *par);
long	SND_pc_fn_lPauseVoiceADPCM(SND_pc_tdstVoiceADPCM **pp_stHandle);
long	SND_pc_fn_lResumeVoiceADPCM(SND_pc_tdstVoiceADPCM **pp_stHandle);
SndBool	SND_pc_fn_bIsVoicePlayingADPCM(SND_pc_tdstVoiceADPCM **pp_stHandle);
long	SND_pc_fn_lRemoveCallbackVoiceADPCM(SND_pc_tdstVoiceADPCM **pp_stHandle);
long	FUN_10001fc0(SND_pc_tdstVoiceADPCM *p_stVoice,SND_pc_tdstVoiceADPCM **pp_stHandle,tdstBlockResourceMem *p_stRes,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
long	FUN_10002040(SND_pc_tdstVoiceADPCM **pp_stVoice);
long	FUN_10002090(SND_pc_tdstVoiceADPCM *p_stVoice,SND_pc_tdstVoiceADPCM *p_stNext);
long	FUN_10002180(SND_pc_tdstVoiceADPCM **pp_stHandle,tdstBlockResourceMem *p_stRes);
SndBool	FUN_10002210(SND_pc_tdstVoiceADPCM **pp_stHandle,tdstBlockResourceMem *p_stRes,SndReal rDuration);
long	FUN_100022c0(SND_pc_tdstVoiceADPCM **pp_stHandle,unsigned long *p_ulLength);
long	FUN_10002320(SND_pc_tdstVoiceADPCM **pp_stHandle,double *p_dPos,unsigned long ulTime);
SndBool	FUN_10002480(SND_pc_tdstVoiceADPCM *p_stVoice,SND_pc_tdstVoiceADPCM **pp_stHandle);
void	FUN_100024e0(SND_pc_tdstVoiceADPCM *p_stVoice);
long	FUN_10002500(tdstBlockResourceDisk *p_stDisk,SND_pc_tdstHeaderADPCM *p_stHeader);
long	FUN_100025a0(SND_pc_tdstHeaderADPCM *p_stHeader,void *p_vDest);
void	FUN_10002680(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,void *ptrBegin);
void	SND_CALL SND_pc_fn_vRefreshBufferMemoryADPCM(SND_tdxHandle user_id,unsigned long first,unsigned long nb,void *ptr_first_sample);
void	SND_CALL SND_pc_fn_vRefreshBufferStreamADPCM(SND_tdxHandle user_id,unsigned long first,unsigned long nb,void *ptr_first_sample);
SndBool	FUN_10003600(tdstBlockResourceDisk *disk,void *p_vData,tdstBlockResourceDisk *p_stDiskPCM);
SndBool	FUN_10003650(tdstBlockResourceDisk *disk,void *p_vData,void *p_vPCM);

SND_tdxHandle	SND_pc_fn_lPlayADPCM(tduRefRes res,SampleParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
void	SND_pc_fn_vRemoveCallbackADPCM(SND_tdxHandle voice);
SndBool	SND_pc_fn_bSetParamADPCM(SND_tdxHandle voice,SampleParam *par);
SndBool	SND_pc_fn_bTestIsPlayingADPCM(SND_tdxHandle voice);
void	SND_pc_fn_vStopADPCM(SND_tdxHandle voice);
void	SND_pc_fn_vPauseADPCM(SND_tdxHandle voice);
void	SND_pc_fn_vResumeADPCM(SND_tdxHandle voice);
SndBool	SND_pc_fn_bIsResourceLoopingADPCM(tduRefRes res);
SndReal	SND_pc_fn_rGetPosADPCM(SND_tdxHandle voice);
SndReal	SND_pc_fn_rGetLengthADPCM(SND_tdxHandle voice);
int		SND_pc_fn_iInitADPCM(SND_tdstInitStruct *pInitStruct);
void	SND_pc_fn_vDesInitADPCM(void);
void	SND_pc_fn_vReleaseDriverADPCM(void);
void	SND_pc_fn_vRestoreDriverADPCM(void);
SndBool	SND_pc_fn_bCanFreeDataADPCM(void);
SndBool	SND_pc_fn_bLoadResBinaryADPCM(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);
SndBool	SND_pc_fn_bLoadResBinaryAndConvertToWAVADPCM(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);
void	SND_pc_fn_vUnLoadResADPCM(tdstBlockResourceMem *mem);
SND_tdxHandle	SND_pc_fn_lPlayTransitionADPCM(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SampleParam *par);
SndBool	SND_pc_fn_bSetParamTransitionADPCM(SND_tdxHandle voice,SampleParam *par);
SndBool	SND_pc_fn_bSetNextTransitionADPCM(SND_tdxHandle voice,tduRefRes new_res);
SndBool	SND_pc_fn_bDoTransitionWithFadeADPCM(SND_tdxHandle voice,tduRefRes new_res,SndReal rDuration);
void	SND_pc_fn_vStopTransitionADPCM(SND_tdxHandle voice);
void	SND_pc_fn_vPauseTransitionADPCM(SND_tdxHandle voice);
void	SND_pc_fn_vResumeTransitionADPCM(SND_tdxHandle voice);
long	SND_pc_fn_lGetNbVoiceWishedADPCM(void);


void SND_CALL SND_fn_vParam3Dto2D(SoundParam *par3D,SampleParam *par2D);
SND_tdxHandle SND_CALL SND_fn_lCreateNewBufferExSxd(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SoundParam* par,SND_tdxHandle user_id);
void SND_CALL SND_fn_vDeleteBufferSxd(SND_tdxHandle id_buffer);
void SND_CALL SND_fn_vPauseBufferSxd(SND_tdxHandle id_buffer);
void SND_CALL SND_fn_vResumeBufferSxd(SND_tdxHandle id_buffer);
void SND_CALL SND_fn_vConvertResDiskToMemSxd(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,void *ptrBegin);

#endif
