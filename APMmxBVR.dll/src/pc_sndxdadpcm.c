#include "SNDinc.h"

#include "sndres.h"
#include "sndadpcm_pc.h"

#define SND_M_ADPCM_EXPORT	__declspec(dllexport)

/* 0x100E85E0 */
static int SND_pc_s_bInitSxdADPCM = 0;

SND_M_ADPCM_EXPORT SND_tdxHandle SND_CALL SND_fn_lPlaySxdADPCM(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback)
{
	SampleParam	par2D;

	if (!SND_pc_s_bInitSxdADPCM)
		return -1;
	SND_fn_vParam3Dto2D(par,&par2D);
	return SND_pc_fn_lPlayADPCM(res,&par2D,prio,fn_callback,par_callback);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vRemoveCallbackSxdADPCM(SND_tdxHandle voice)
{
	SND_pc_fn_vRemoveCallbackADPCM(voice);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bSetParamSxdADPCM(SND_tdxHandle voice,SoundParam *par)
{
	SampleParam	par2D;

	SND_fn_vParam3Dto2D(par,&par2D);
	return SND_pc_fn_bSetParamADPCM(voice,&par2D);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bTestIsPlayingSxdADPCM(SND_tdxHandle voice)
{
	return SND_pc_fn_bTestIsPlayingADPCM(voice);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vStopSxdADPCM(SND_tdxHandle voice)
{
	SND_pc_fn_vStopADPCM(voice);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vPauseSxdADPCM(SND_tdxHandle voice)
{
	SND_pc_fn_vPauseADPCM(voice);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vResumeSxdADPCM(SND_tdxHandle voice)
{
	SND_pc_fn_vResumeADPCM(voice);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bIsResourceLoopingSxdADPCM(tduRefRes res)
{
	return SND_pc_fn_bIsResourceLoopingADPCM(res);
}

SND_M_ADPCM_EXPORT SndReal SND_CALL SND_fn_rGetPosSxdADPCM(SND_tdxHandle voice)
{
	return SND_pc_fn_rGetPosADPCM(voice);
}

SND_M_ADPCM_EXPORT SndReal SND_CALL SND_fn_rGetLengthSxdADPCM(SND_tdxHandle voice)
{
	return SND_pc_fn_rGetLengthADPCM(voice);
}

SND_M_ADPCM_EXPORT int SND_CALL SND_fn_iInitSxdADPCM(SND_tdstInitStruct *pInitStruct)
{
	SND_pc_s_bInitSxdADPCM = 1;
	return SND_pc_fn_iInitADPCM(pInitStruct);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vDesInitSxdADPCM(void)
{
	SND_pc_fn_vDesInitADPCM();
}

/* 0x10005270 */
SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vSetDefaultRollOffSxdADPCM(RollOffParam* rolloff)
{
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bLoadResBinarySxdADPCM(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc)
{
	return SND_pc_fn_bLoadResBinaryADPCM(disk,mem,pDataBloc);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bLoadResBinaryAndConvertToWAVSxdADPCM(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc)
{
	return SND_pc_fn_bLoadResBinaryAndConvertToWAVADPCM(disk,mem,pDataBloc);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vUnLoadResSxdADPCM(tdstBlockResourceMem* mem)
{
	SND_pc_fn_vUnLoadResADPCM(mem);
}

SND_M_ADPCM_EXPORT SND_tdxHandle SND_CALL SND_fn_lPlayTransitionSxdADPCM(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam* par)
{
	SampleParam	par2D;

	if (!SND_pc_s_bInitSxdADPCM)
		return -1;
	SND_fn_vParam3Dto2D(par,&par2D);
	return SND_pc_fn_lPlayTransitionADPCM(FirstRes,NextRes,transition_callback,param_callback,&par2D);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bSetParamTransitionSxdADPCM(SND_tdxHandle voice,SoundParam *par)
{
	SampleParam	par2D;

	SND_fn_vParam3Dto2D(par,&par2D);
	return SND_pc_fn_bSetParamTransitionADPCM(voice,&par2D);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bSetNextTransitionSxdADPCM(SND_tdxHandle voice,tduRefRes new_res)
{
	return SND_pc_fn_bSetNextTransitionADPCM(voice,new_res);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bDoTransitionWithFadeSxdADPCM(SND_tdxHandle voice,tduRefRes new_res)
{
	return SND_pc_fn_bDoTransitionWithFadeADPCM(voice,new_res,C_SNDREAL_1);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bDoTransitionWithFadeSxdADPCM2(SND_tdxHandle voice,tduRefRes new_res,SndReal rDuration)
{
	return SND_pc_fn_bDoTransitionWithFadeADPCM(voice,new_res,rDuration);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vStopTransitionSxdADPCM(SND_tdxHandle voice)
{
	SND_pc_fn_vStopTransitionADPCM(voice);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vPauseTransitionSxdADPCM(SND_tdxHandle voice)
{
	SND_pc_fn_vPauseTransitionADPCM(voice);
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vResumeTransitionSxdADPCM(SND_tdxHandle voice)
{
	SND_pc_fn_vResumeTransitionADPCM(voice);
}

SND_M_ADPCM_EXPORT SndBool SND_CALL SND_fn_bCanFreeDataADPCM(void)
{
	return SND_pc_fn_bCanFreeDataADPCM();
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vReleaseDriverSxdADPCM(void)
{
	SND_pc_fn_vReleaseDriverADPCM();
}

SND_M_ADPCM_EXPORT void SND_CALL SND_fn_vRestoreDriverSxdADPCM(void)
{
	SND_pc_fn_vRestoreDriverADPCM();
}

SND_M_ADPCM_EXPORT long SND_CALL SND_fn_lGetNbVoiceWishedSxdADPCM(void)
{
	return SND_pc_fn_lGetNbVoiceWishedADPCM();
}

