#ifndef _SNDXDADPCM_H_
#define _SNDXDADPCM_H_

SndBool SND_CALL SND_fn_bCanFreeDataADPCM(void);
SND_tdxHandle SND_CALL SND_fn_lPlaySxdADPCM(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
void SND_CALL SND_fn_vRemoveCallbackSxdADPCM(SND_tdxHandle voice);
SndBool SND_CALL SND_fn_bSetParamSxdADPCM(SND_tdxHandle voice,SoundParam *par);
SndBool SND_CALL SND_fn_bTestIsPlayingSxdADPCM(SND_tdxHandle voice);
void SND_CALL SND_fn_vStopSxdADPCM(SND_tdxHandle voice);
void SND_CALL SND_fn_vPauseSxdADPCM(SND_tdxHandle voice);
void SND_CALL SND_fn_vResumeSxdADPCM(SND_tdxHandle voice);
SndBool SND_CALL SND_fn_bIsResourceLoopingSxdADPCM(tduRefRes res);
SndReal SND_CALL SND_fn_rGetPosSxdADPCM(SND_tdxHandle voice);
SndReal SND_CALL SND_fn_rGetLengthSxdADPCM(SND_tdxHandle voice);
int SND_CALL SND_fn_iInitSxdADPCM(SND_tdstInitStruct *pInitStruct);
void SND_CALL SND_fn_vDesInitSxdADPCM(void);
SndBool SND_CALL SND_fn_bLoadResBinarySxdADPCM(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);
SndBool SND_CALL SND_fn_bLoadResBinaryAndConvertToWAVSxdADPCM(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc); /* 0x1000BB70 */
void SND_CALL SND_fn_vUnLoadResSxdADPCM(tdstBlockResourceMem* mem);
SND_tdxHandle SND_CALL SND_fn_lPlayTransitionSxdADPCM(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam* par);
SndBool SND_CALL SND_fn_bSetParamTransitionSxdADPCM(SND_tdxHandle voice,SoundParam *par);
SndBool SND_CALL SND_fn_bSetNextTransitionSxdADPCM(SND_tdxHandle voice,tduRefRes new_res);
SndBool SND_CALL SND_fn_bDoTransitionWithFadeSxdADPCM(SND_tdxHandle voice,tduRefRes new_res);
SndBool SND_CALL SND_fn_bDoTransitionWithFadeSxdADPCM2(SND_tdxHandle voice, tduRefRes new_res, SndReal rDuration);
void SND_CALL SND_fn_vStopTransitionSxdADPCM(SND_tdxHandle voice);
void SND_CALL SND_fn_vPauseTransitionSxdADPCM(SND_tdxHandle voice);
void SND_CALL SND_fn_vResumeTransitionSxdADPCM(SND_tdxHandle voice);
void SND_CALL SND_fn_vReleaseDriverSxdADPCM(void);
void SND_CALL SND_fn_vRestoreDriverSxdADPCM(void);
void SND_CALL SND_fn_vSetDefaultRollOffSxdADPCM(RollOffParam* rolloff);
long SND_CALL SND_fn_lGetNbVoiceWishedSxdADPCM();

#endif
