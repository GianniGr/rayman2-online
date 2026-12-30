#ifndef _SNDWAVE_H_
#define _SNDWAVE_H_

SND_tdxHandle SND_fn_lPlaySample(tduRefRes res,SampleParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
SndBool SND_fn_bSetParamSample(SND_tdxHandle voice,SampleParam *par);
SndBool SND_fn_bTestIsPlayingSample(SND_tdxHandle voice);
void SND_fn_vStopSample(SND_tdxHandle voice);
void SND_fn_vPauseSample(SND_tdxHandle voice);
void SND_fn_vResumeSample(SND_tdxHandle voice);
SndReal SND_fn_rGetPosSample(SND_tdxHandle voice);

void SND_fn_vSetStereoSample(SndBool active);

int SND_fn_iInitSample(SND_tdstInitStruct *pInitStruct);
void SND_fn_vDesInitSample(void);

void SND_fn_vSetEffectSample(long num);

void SND_fn_vSetParamBufferSample(SND_tdxHandle id_buffer,SampleParam *par);
void SND_fn_vDeleteBufferSample(SND_tdxHandle id_buffer);
void SND_fn_vPauseBufferSample(SND_tdxHandle id_buffer);
void SND_fn_vResumeBufferSample(SND_tdxHandle id_buffer);
SndReal SND_fn_rGetPosBufferSample(SND_tdxHandle id_buffer);
SND_tdxHandle	SND_fn_lCreateNewBufferExSample(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SampleParam* par,SND_tdxHandle user_id);

void SND_fn_vConvertResDiskToMemSample(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,void* ptrBegin);
SndBool SND_fn_bLoadResBinarySample(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);

void SND_fn_vUnLoadResSample(tdstBlockResourceMem* mem);

void SND_fn_vReleaseDriverSample(void);
void SND_fn_vRestoreDriverSample(void);

void SND_fn_vSynchroSample();

SndBool SND_fn_bIsResourceLoopingSample(tduRefRes res);
/* 0x1000AEF0 */

typedef struct _SND_pc_tdstSampleVoice {
	unsigned long			ulPos;
	long					lInc;
	unsigned long			ulEnd;
	unsigned long			ulLoop;
	void					*pvData;
	long					lVol;
	tdstBlockResourceMem	*pRes;
	SND_td_pfn_vSoundCallback fn_callback;
	long					lPan;
	SndBool					b8Bits;
	SndBool					bResLoop;
	SndBool					bPlaying;
	SndBool					bLooping;
	SndBool					bCallback;
	SndBool					bPitchable;
	long					l3C;
	SndBool					bAudible;
	long					lSpace;
	SND_tdxHandle					par_callback;
	long					prio;
	long					lNbIncSteps;
	long					lIncRampLength;
	long					lIncStep;
	SndBool					bPaused;
	SndBool					bStereo;
	SndBool					bBuffer;
	long					l68;
	long					l6C;
} SND_pc_tdstSampleVoice;

#endif
