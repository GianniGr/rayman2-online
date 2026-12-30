#ifndef _SNDXDWAV_H_
#define _SNDXDWAV_H_

	SND_tdxHandle		SND_CALL SND_fn_lPlaySxdWave(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
	SndBool	SND_CALL SND_fn_bSetParamSxdWave(SND_tdxHandle voice,SoundParam *par);
	SndBool	SND_CALL SND_fn_bTestIsPlayingSxdWave(SND_tdxHandle voice);
	void		SND_CALL SND_fn_vStopSxdWave(SND_tdxHandle voice);
	void		SND_CALL SND_fn_vPauseSxdWave(SND_tdxHandle voice);
	void		SND_CALL SND_fn_vResumeSxdWave(SND_tdxHandle voice);

	SndBool  SND_fn_bIsResourceLoopingSxdWave(tduRefRes res);
	SndReal	SND_CALL SND_fn_rGetPosSxdWave(SND_tdxHandle voice);
	void		SND_fn_vSetSoundVolumeSxdWave(unsigned char vol);
	unsigned char SND_fn_ucGetSoundVolumeSxdWave();

	void		SND_fn_vSetStereoSxdWave(SndBool active);
	SndBool	SND_fn_bGetStereoSxdWave(void);
	void		SND_fn_vSetDopplerFactorSxdWave(SndReal factor);

	int		SND_fn_iInitSxdWave(SND_tdstInitStruct *pInitStruct);
	void		SND_fn_vDesInitSxdWave(void);

	void		SND_fn_vSetEffectSxdWave(long num);

	void		SND_fn_vCreateMicroSxdWave(MicroParam* par,SND_tdxHandle id);
	void		SND_fn_vSetMicroParamSxdWave(SND_tdxHandle sxdId,MicroParam* par);
	void		SND_fn_vDestroyMicroSxdWave(SND_tdxHandle sxdId);

	void		SND_fn_vSetParamBufferSxdWave(SND_tdxHandle id_buffer,SoundParam *par);
	void		SND_fn_vDeleteBufferSxdWave(SND_tdxHandle id_buffer);
	void		SND_fn_vPauseBufferSxdWave(SND_tdxHandle id_buffer);
	void		SND_fn_vResumeBufferSxdWave(SND_tdxHandle id_buffer);
	SndReal	SND_fn_rGetPosBufferSxdWave(SND_tdxHandle id_buffer);

	SND_tdxHandle		SND_fn_lCreateNewBufferExSxdWave(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SoundParam* par,SND_tdxHandle user_id);

	SndBool	SND_fn_bLoadResBinarySxdWave(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);
	void	SND_fn_vConvertResDiskToMemSxdWave(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,void* ptrBegin);

	void		SND_fn_vUnLoadResSxdWave(tdstBlockResourceMem* mem);

	SND_tdxHandle		SND_fn_lPlayTransitionSxdWave(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam* par);
	SndBool	SND_fn_bSetParamTransitionSxdWave(SND_tdxHandle voice,SoundParam *par);
	SndBool	SND_fn_bSetNextTransitionSxdWave(SND_tdxHandle voice,tduRefRes new_res);
	SndBool	SND_fn_bDoTransitionWithFadeSxdWave(SND_tdxHandle voice,tduRefRes new_res);
	SndBool	SND_fn_bDoTransitionWithFadeSxdWave2(SND_tdxHandle voice,tduRefRes new_res,SndReal rFadeDuration);
	void		SND_fn_vStopTransitionSxdWave(SND_tdxHandle voice);
	void		SND_fn_vPauseTransitionSxdWave(SND_tdxHandle voice);
	void		SND_fn_vResumeTransitionSxdWave(SND_tdxHandle voice);

	void		SND_fn_vReleaseDriverSxdWave(void);
	void		SND_fn_vRestoreDriverSxdWave(void);

	void		SND_fn_vSynchroSxdWave();

	void		SND_fn_vSetDefaultRollOffSxdWave(RollOffParam* rolloff);

	SndBool	SND_fn_b3DOneShootShouldBeConvertedSxdWave();
	/* 0x1000D360 */

#endif
