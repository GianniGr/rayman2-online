











#include "SNDinc.h"

#include "sndthrd.h"
#include "sndres.h"
#define DLLWAV_MODULE
#include "sndxd.h"
#include "sndwave.h"
#include "snd_pc.h"


SND_tdxHandle SND_CALL SND_fn_lPlaySxdWave(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback)
{
	SampleParam	par2D;

	SND_fn_vParam3Dto2D(par,&par2D);

	return SND_fn_lPlaySample(res,&par2D,prio,fn_callback,par_callback);
}

SndBool SND_CALL SND_fn_bSetParamSxdWave(SND_tdxHandle voice,SoundParam *par)
{
	SampleParam par2D;

	SND_fn_vParam3Dto2D(par,&par2D);

	return SND_fn_bSetParamSample(voice,&par2D);
}

SndBool SND_CALL SND_fn_bTestIsPlayingSxdWave(SND_tdxHandle voice)
{
	return SND_fn_bTestIsPlayingSample(voice);
}

void SND_CALL SND_fn_vStopSxdWave(SND_tdxHandle voice)
{
	SND_fn_vStopSample(voice);
}

void SND_CALL SND_fn_vPauseSxdWave(SND_tdxHandle voice)
{
	SND_fn_vPauseSample(voice);
}

void SND_CALL SND_fn_vResumeSxdWave(SND_tdxHandle voice)
{
	SND_fn_vResumeSample(voice);
}


int SND_fn_iInitSxdWave(SND_tdstInitStruct *pInitStruct)
{
	return SND_fn_iInitSample(pInitStruct);
}

void SND_fn_vDesInitSxdWave(void)
{
	SND_fn_vDesInitSample();
}









void SND_fn_vSetDopplerFactorSxdWave(SndReal factor)
{
}


void SND_fn_vCreateMicroSxdWave(MicroParam* par,SND_tdxHandle idMicro)
{

}

void SND_fn_vSetMicroParamSxdWave(SND_tdxHandle sxdId,MicroParam* par)
{

}

void SND_fn_vDestroyMicroSxdWave(SND_tdxHandle sxdId)
{

}

SndBool SND_fn_bLoadResBinarySxdWave(tdstBlockResourceDisk* disk,tdstBlockResourceMem* mem,char *pDataBloc)
{
	    return(SND_fn_bLoadResBinarySample(disk,mem,pDataBloc));
}

/* 0x1000D040 */
void SND_fn_vConvertResDiskToMemSxdWave(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,void* ptrBegin)
{
	SND_fn_vConvertResDiskToMemSample(disk,mem,ptrBegin);
}






void SND_fn_vUnLoadResSxdWave(tdstBlockResourceMem* mem)
{
    SND_fn_vUnLoadResSample(mem);
}

void SND_fn_vSetParamBufferSxdWave(SND_tdxHandle id_buffer,SoundParam *par)
{
	SampleParam	par2D;
	SampleParam	*pPar2D;

	if (par!=NULL)
	{
		SND_fn_vParam3Dto2D(par,&par2D);
		pPar2D=&par2D;
	}
	else
		pPar2D=NULL;

	SND_fn_vSetParamBufferSample(id_buffer,pPar2D);
}

void SND_fn_vDeleteBufferSxdWave(SND_tdxHandle id_buffer)
{

	SND_fn_vEnterCriticalSectionThreadSnd_();
#line 221 "..\\..\\..\\..\\..\\src\\sndxdwav.c"
	SND_fn_vMouchardThreadsnd(__FILE__,__LINE__);
	SND_fn_vDeleteBufferSample(id_buffer);
	SND_fn_vQuitCriticalSectionThreadSnd();
}

void SND_fn_vPauseBufferSxdWave(SND_tdxHandle id_buffer)
{
	SND_fn_vPauseBufferSample(id_buffer);
}

void SND_fn_vResumeBufferSxdWave(SND_tdxHandle id_buffer)
{
	SND_fn_vResumeBufferSample(id_buffer);
}

SndReal SND_fn_rGetPosBufferSxdWave(SND_tdxHandle id_buffer)
{
	return SND_fn_rGetPosBufferSample(id_buffer);
}

SND_tdxHandle SND_fn_lCreateNewBufferExSxdWave(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SoundParam* par,SND_tdxHandle user_id)
{
	SampleParam	par2D;
	SampleParam	*pPar2D;

	if (par!=NULL)
	{
		SND_fn_vParam3Dto2D(par,&par2D);
		pPar2D=&par2D;
	}
	else
		pPar2D=&C_SAMPLEPARAM_NEUTRE;

	return SND_fn_lCreateNewBufferExSample(pformat,pCallback,pPar2D,user_id);
}

/* 0x1000D1F0 */
void SND_fn_vReleaseDriverSxdWave(void)
{
	SND_fn_vReleaseDriverSample();
}

void SND_fn_vRestoreDriverSxdWave(void)
{
	SND_fn_vRestoreDriverSample();
}

SndReal SND_CALL SND_fn_rGetPosSxdWave(SND_tdxHandle voie)
{
	return SND_fn_rGetPosSample(voie);
}







void SND_fn_vSetEffectSxdWave(long num)
{
	SND_fn_vSetEffectSample(num);
}










void SND_fn_vSynchroSxdWave()
{
	SND_fn_vSynchroSample();
}

void SND_fn_vSetDefaultRollOffSxdWave(RollOffParam* rolloff)
{

}

SndBool SND_fn_bIsResourceLoopingSxdWave(tduRefRes res)
{
	return SND_fn_bIsResourceLoopingSample(res);
}

SndBool SND_fn_b3DOneShootShouldBeConvertedSxdWave()
{
	return FALSE;
}

