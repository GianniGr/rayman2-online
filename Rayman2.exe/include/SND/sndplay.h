#ifndef SND_SNDPLAY_H
#define SND_SNDPLAY_H

#include "SND/sndres.h"

SND_tdxHandle SND_fn_lPlaySnd(tduRefRes num_res,SoundParam* par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback,SndBool* active);
SndBool SND_CALL SND_fn_bSetParamSnd(SND_tdxHandle voie,SoundParam* par);
SndBool SND_fn_bTestIsPlayingSnd(SND_tdxHandle voie);
void SND_CALL SND_fn_vStopSnd(SND_tdxHandle voie);
void SND_CALL SND_fn_vPauseSnd(SND_tdxHandle voie);
void SND_CALL SND_fn_vResumeSnd(SND_tdxHandle voie);

SndReal SND_CALL SND_fn_rGetPosSnd(SND_tdxHandle voice);

void __cdecl SND_fn_vPauseAllSnd(void);

void __cdecl SND_fn_vResumeAllSnd(void);

void SND_fn_vSetStereoSnd(SndBool active);
SndBool SND_fn_bGetStereoSnd(void);
SndBool	SND_fn_bIsMusicPlayingSnd(void);

void SND_fn_vSetDopplerFactorSnd(SndReal factor);

int SND_fn_iInitSnd(SND_tdstInitStruct *pInitStruct);

void SND_fn_vDesInitSnd(void);

void __cdecl SND_fn_vSetEffectSnd(long id);

SND_tdxHandle SND_fn_lCreateMicroSnd(MicroParam* par);

/* 0x00458210 */
void __cdecl SND_fn_vSetMicroParamSnd(SND_tdxHandle sndId, MicroParam *par);

void SND_fn_vDestroyMicroSnd(SND_tdxHandle sndId);

SndBool SND_fn_bLoadResBinarySnd(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);

void SND_fn_vUnLoadResSnd(tdstBlockResourceMem* mem);
void SND_fn_vStopBeforeUnLoadResSnd(tdstBlockResourceMem* mem);

struct _SoundParam;
void __cdecl SND_fn_vCopySoundParam(SoundParam *pDest,
                                    SoundParam *pSrc);

void __cdecl   invalidate_ptrvalid_snd(SND_tdxHandle voice);

SND_tdxHandle SND_fn_lPlayTransitionSnd(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam* par);
SndBool SND_fn_bSetNextTransitionSnd(SND_tdxHandle voice,tduRefRes new_res);
SndBool SND_fn_bDoTransitionWithFadeSnd(SND_tdxHandle voice,tduRefRes new_res);
SndBool SND_fn_bDoTransitionWithFadeSnd2( SND_tdxHandle voice, tduRefRes new_res, SndReal rDuration );
void SND_fn_vStopTransitionSnd(SND_tdxHandle voice);
void SND_fn_vPauseTransitionSnd(SND_tdxHandle voice);
void SND_fn_vResumeTransitionSnd(SND_tdxHandle voice);
SndBool SND_fn_bSetParamTransitionSnd(SND_tdxHandle voice,SoundParam *par);

void SND_fn_vSynchroSnd();

void __cdecl SND_fn_vReleaseDriverSnd(void);

void __cdecl SND_fn_vRestoreDriverSnd(void);

tduRefRes SND_fn_tduGetLowestResourceSnd(tduRefRes uHighRes,SoundParam* par,SndBool eval);

#endif
