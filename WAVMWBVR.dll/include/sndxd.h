#ifndef _SNDXD_H_
#define _SNDXD_H_

	SND_tdxHandle		SND_CALL SND_fn_lPlaySxd(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
	SndBool	SND_CALL SND_fn_bSetParamSxd(SND_tdxHandle voice,SoundParam *par);
	SndBool	SND_CALL SND_fn_bTestIsPlayingSxd(SND_tdxHandle voice);
	void		SND_CALL SND_fn_vStopSxd(SND_tdxHandle voice);
	void		SND_CALL SND_fn_vPauseSxd(SND_tdxHandle voice);
	void		SND_CALL SND_fn_vResumeSxd(SND_tdxHandle voice);

	SndBool   SND_CALL SND_fn_bIsResourceLoopingSxd(tduRefRes res);
	SndReal	SND_CALL SND_fn_rGetPosSxd(SND_tdxHandle voice);
	void		SND_CALL SND_fn_vSetSoundVolumeSxd(unsigned char vol);
	unsigned char SND_CALL SND_fn_ucGetSoundVolumeSxd();

	void		SND_CALL SND_fn_vSetStereoSxd(SndBool active);
	SndBool	SND_CALL SND_fn_bGetStereoSxd(void);

	int		SND_CALL SND_fn_iInitSxd(SND_tdstInitStruct *pInitStruct);
	void		SND_CALL SND_fn_vDesInitSxd(void);

	void		SND_CALL SND_fn_vSetDopplerFactorSxd(SndReal factor);

	void		SND_CALL SND_fn_vSetEffectSxd(long num);

	SND_tdxHandle		SND_CALL SND_fn_lCreateMicroSxd(MicroParam* par);
	void		SND_CALL SND_fn_vSetMicroParamSxd(SND_tdxHandle sxdId,MicroParam* par);
	void		SND_CALL SND_fn_vDestroyMicroSxd(SND_tdxHandle sxdId);

	void		SND_CALL SND_fn_vSetParamBufferSxd(SND_tdxHandle id_buffer,SoundParam *par);
	void		SND_CALL SND_fn_vDeleteBufferSxd(SND_tdxHandle id_buffer);
	void		SND_CALL SND_fn_vPauseBufferSxd(SND_tdxHandle id_buffer);
	void		SND_CALL SND_fn_vResumeBufferSxd(SND_tdxHandle id_buffer);
	SndReal	SND_CALL SND_fn_rGetPosBufferSxd(SND_tdxHandle id_buffer);
	SND_tdxHandle		SND_CALL SND_fn_lCreateNewBufferExSxd(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SoundParam* par,SND_tdxHandle user_id);
	long		SND_CALL SND_fn_lPushBufferExSxd(SND_tdxHandle id_buffer,SND_tdstStackBuffer* pStack);

	void SND_CALL SND_fn_vConvertResDiskToMemSxd(tdstBlockResourceDisk *disk
							 ,tdstBlockResourceMem *mem
							 ,void* ptrBegin);

	SndBool SND_CALL SND_fn_bLoadResBinarySxd(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);

	void SND_CALL SND_fn_vUnLoadResSxd(tdstBlockResourceMem* mem);

	SND_tdxHandle SND_CALL SND_fn_lPlayTransitionExSxd(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam* par);
	SndBool SND_CALL SND_fn_bSetParamTransitionSxd(SND_tdxHandle voice,SoundParam *par);
	SndBool SND_CALL SND_fn_bSetNextTransitionSxd(SND_tdxHandle voice,tduRefRes new_res);
	SndBool SND_CALL SND_fn_bDoTransitionWithFadeSxd(SND_tdxHandle voice,tduRefRes new_res);
	SndBool SND_CALL SND_fn_bDoTransitionWithFadeSxd2( SND_tdxHandle voice, tduRefRes new_res, SndReal rDuration );
	void SND_CALL SND_fn_vStopTransitionSxd(SND_tdxHandle voice);
	void SND_CALL SND_fn_vPauseTransitionSxd(SND_tdxHandle voice);
	void SND_CALL SND_fn_vResumeTransitionSxd(SND_tdxHandle voice);

	SndBool SND_CALL SND_fn_bCanFreeDataSample(void);

	void SND_CALL SND_fn_vReleaseDriverSxd(void);
	void SND_CALL SND_fn_vRestoreDriverSxd(void);

	void SND_CALL SND_fn_vSynchroSxd();

	void		SND_CALL SND_fn_vParam3Dto2D(SoundParam *par3D,SampleParam *par2D);
	SndReal	SND_CALL SND_fn_rGetNormeSxd(SoundParam *par3D);

	void		SND_CALL SND_fn_vSetDefaultRollOffSxd(RollOffParam* rolloff);

	/* 0x1000CE60 */

#endif
