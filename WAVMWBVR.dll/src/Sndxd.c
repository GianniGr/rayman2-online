#include "SNDinc.h"

#define DLLWAV_MODULE
#include "sndxd.h"

#include "sndvect.h"
#include "sndspace.h"

#include "sndres.h"
#include "sndxdwav.h"
#include "sndxdadpcm.h"
#include "snd_pc.h"

typedef struct _micro_description *p_micro_description;

SNDLST2_M_DynamicUseListOf(p_micro_description);

typedef struct _micro_description{
	SndVector			pos;
	SndVector			vit;
	SndVector			dir_nor;
	SndVector			dir_tan;
	SndBool_field_decl(just_created);
	SndBool_field_decl(valid);
    SNDLST2_M_DynamicElementDeclaration(p_micro_description)
} micro_description;

typedef struct _micro_list{
    SNDLST2_M_DynamicAnchorDeclaration(p_micro_description) pList;
} micro_list;

static int g_iNbMicrosSxd;
static micro_list micros_sxd;

typedef struct _sample_actif *p_sample_actif;

SNDLST2_M_DynamicUseListOf(p_sample_actif);

typedef struct _sample_actif
{
    tduRefRes   uRes;
    SND_tdxHandle        lVoice;
    tdeTypeZip  eZip;
    SndBool     bStream;
    SNDLST2_M_DynamicElementDeclaration(p_sample_actif)
} sample_actif;

typedef struct _sample_list
{
    SNDLST2_M_DynamicAnchorDeclaration(p_sample_actif) pList;
} sample_list;

static sample_list samples_sxd;

/* 0x1000BEC0 */
static SND_tdhVirtualModule SND_pc_hVirtualModuleADPCM;

void SND_CALL SND_fn_vParam3Dto2D(SoundParam *par3D, SampleParam *par2D)
{
	SndReal			dist, doppler;
	unsigned char	vol, pan, space;
	int				volr, voll, volb, i, j;
	SndVector		vect;
    p_micro_description pMicro;

	if (par3D->iFlags & C_SOUNDPARAM_NO_POSITION)
	{
		if (par3D->iFlags & C_SOUNDPARAM_COEF_VOL)
			par2D->ucVol = par3D->ucVol;
		else
			par2D->ucVol = C_SOUNDVOL_MAXI;

		par2D->Freq = par3D->Freq;
		par2D->ucPan = par3D->ucPan;
		par2D->ucSpace = par3D->ucSpace;
	}
	else
	if (g_iNbMicrosSxd)
	{
		vol = 0;
		pan = C_SOUNDPAN_MEDIAN;
		space = C_SOUNDSPACE_FRONT;

        volr = 0;
        voll = 0;
        volb = 0;
        doppler = C_SNDREAL_1;

		SNDLST2_M_DynamicForEachElementOf(&micros_sxd.pList, pMicro, i)
        {
			if (!pMicro->just_created)
			{
				for (j = 0 ; j < par3D->iNbLinks ; j++)
				{
					if (par3D->astMicro[j].lId == (SND_tdxHandle)pMicro)
						break;
				}
				if (j < par3D->iNbLinks)
				{
					if (par3D->astMicro[j].bLinked)
					{
						vect.x = par3D->Pos.x - pMicro->pos.x;
						vect.y = par3D->Pos.y - pMicro->pos.y;
						vect.z = par3D->Pos.z - pMicro->pos.z;

						dist = SND_fn_rPseudoNormeVectorSnd(&vect);

						if (par3D->iFlags & C_SOUNDPARAM_ROLLOFF)
							vol = SND_fn_ucDistanceToVolumeEx(dist, &(SND_M_GetExtraParamFromSoundParam(par3D))->stRollOff);
						else
							vol=SND_fn_ucDistanceToVolume(dist);

						pan = SND_fn_ucPositionToPan(&(par3D->Pos),&(pMicro->pos),&(pMicro->dir_nor),&(pMicro->dir_tan));
						space = SND_fn_ucPositionToDolby(&(par3D->Pos),&(pMicro->pos),&(pMicro->dir_nor));
						doppler = SND_fn_rDopplerPitch(&(par3D->Pos),&(par3D->Vit),&(pMicro->pos),&(pMicro->vit));

						volr += M_VolFront(M_VolLeft(vol, pan), space);
						voll += M_VolFront(M_VolRight(vol, pan), space);
						volb += M_VolBack(vol, space);
					}
				}
			}
		}

		if (i==1)
		{
			par2D->ucVol = vol;
			par2D->ucPan = pan;
			par2D->ucSpace = space;
			par2D->Freq = doppler;
		}
		else
		{
			voll = voll / i; volr = volr / i; volb = volb / i;
			par2D->ucVol = M_GetVol(volr,voll,volb);
			par2D->ucPan = M_GetPan(volr,voll,volb);
			par2D->ucSpace = M_GetSpace(volr,voll,volb);

			par2D->Freq = C_SNDREAL_1;
		}

            par2D->Freq = SND_fn_rMulRealRealSnd(par2D->Freq, par3D->Freq);

        if (par3D->iFlags & C_SOUNDPARAM_COEF_VOL)
            par2D->ucVol = (unsigned char)(((long)par2D->ucVol * par3D->ucVol) >> 7);
	}
	else
	{
		memcpy(par2D, &C_SAMPLEPARAM_NEUTRE, sizeof(*par2D));
		par2D->Freq = par3D->Freq;
	}
	par2D->ucReverb = par3D->ucReverb;
}

/* 0x1000B4B0 */
SndReal SND_CALL SND_fn_rGetNormeSxd(SoundParam *par3D)
{
	unsigned char	vol, volmax, norme;
	int				j;
	SndVector		vect;
	SndReal			dist;
    p_micro_description pMicro;

	volmax = 0;
	norme = 0;
	if (g_iNbMicrosSxd && ((pMicro=SNDLST2_M_DynamicGetFirstElement(&micros_sxd.pList))!=NULL))
	{
		do
		{
			vol = 0;
			if (!pMicro->just_created)
			{
				for (j = 0 ; j < par3D->iNbLinks ; j++)
				{
					if (par3D->astMicro[j].lId == (SND_tdxHandle)pMicro)
						break;
				}
				if ((j < par3D->iNbLinks) && (par3D->astMicro[j].bLinked))
				{
					vect.x = par3D->Pos.x - pMicro->pos.x;
					vect.y = par3D->Pos.y - pMicro->pos.y;
					vect.z = par3D->Pos.z - pMicro->pos.z;

					dist = SND_fn_rPseudoNormeVectorSnd(&vect);

					if (par3D->iFlags & C_SOUNDPARAM_ROLLOFF)
						vol = SND_fn_ucDistanceToVolumeEx(dist, &(SND_M_GetExtraParamFromSoundParam(par3D))->stRollOff);
					else
						vol=SND_fn_ucDistanceToVolume(dist);
				}
			}
			if (volmax <= vol)
				volmax = vol;
		} while ((pMicro=SNDLST2_M_DynamicGetNextElement(pMicro))!=NULL);
		norme = volmax;
	}
	return M_IntToRealSnd(norme);
}

sample_actif *new_sample_sxd(SND_tdxHandle voice,tdeTypeZip zip,SndBool stream,tduRefRes res)
{
    p_sample_actif sample;
    int i;

    SNDLST2_M_DynamicForEachElementOf(&samples_sxd.pList,sample,i)
    {
        if ((sample->lVoice==voice)
			&& (sample->eZip==zip)
			&& ((sample->bStream==stream) || (sample->eZip!=SAMPLE_PCM)))
        {
            sample->uRes=res;
            return sample;
        }
    }

    sample=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(sample_actif));
    SNDLST2_M_DynamicInitElement(sample);
    SNDLST2_M_DynamicAddTail(&samples_sxd.pList,sample);
    sample->uRes=res;
    sample->lVoice=voice;
    sample->eZip=zip;
    sample->bStream=stream;

    return sample;
}

void del_sample_actif(p_sample_actif sample)
{
    SNDLST2_M_DynamicIsolate(sample);
    SND_fn_vFreeSndEx(E_ucSndBlockMain,sample);
}

SND_tdxHandle SND_CALL SND_fn_lPlaySxd(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback)
{
    SND_tdxHandle   ret;
    sample_actif    *sample;

	switch (res.pstPtr->uRes.stSample.eZip)
	{
	case SAMPLE_PCM:
		if (res.pstPtr->uRes.stSample.bStream)
			ret=FUN_10006310(res,par,prio,fn_callback,par_callback);
		else
			ret=SND_fn_lPlaySxdWave(res,par,prio,fn_callback,par_callback);
		break;
	case SAMPLE_ADPCM:
		ret=FUN_10007930(SND_pc_hVirtualModuleADPCM,res,par,prio,fn_callback,par_callback);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		ret=C_PLAY_FAILED;
	}

    if (ret!=C_PLAY_FAILED)
    {
        sample=new_sample_sxd(ret,res.pstPtr->uRes.stSample.eZip,res.pstPtr->uRes.stSample.bStream,res);

        return (SND_tdxHandle)sample;
    }
    else
        return C_PLAY_FAILED;
}

SndBool SND_CALL SND_fn_bSetParamSxd(SND_tdxHandle voice,SoundParam *par)
{
    SndBool ret;

	switch (((sample_actif*)voice)->eZip)
	{
	case SAMPLE_PCM:
		if (((sample_actif*)voice)->bStream)
			ret=FUN_10006510(((sample_actif*)voice)->lVoice,par);
		else
			ret=SND_fn_bSetParamSxdWave(((sample_actif*)voice)->lVoice,par);
		break;
	case SAMPLE_ADPCM:
		ret=FUN_10007af0(SND_pc_hVirtualModuleADPCM,(struct _SND_pc_tdstVirtualVoice *)((sample_actif*)voice)->lVoice,par);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		ret=FALSE;
	}

    if (!ret)
        del_sample_actif((p_sample_actif)voice);

    return ret;
}

SndBool SND_CALL SND_fn_bTestIsPlayingSxd(SND_tdxHandle voice)
{
    SndBool ret;

	switch (((sample_actif*)voice)->eZip)
	{
	case SAMPLE_PCM:
		if (((sample_actif*)voice)->bStream)
			ret=FUN_100065b0(((sample_actif*)voice)->lVoice);
		else
			ret=SND_fn_bTestIsPlayingSxdWave(((sample_actif*)voice)->lVoice);
		break;
	case SAMPLE_ADPCM:
		ret=FUN_10007b90(SND_pc_hVirtualModuleADPCM,(struct _SND_pc_tdstVirtualVoice *)((sample_actif*)voice)->lVoice);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		ret=FALSE;
	}

    if (!ret)
        del_sample_actif((p_sample_actif)voice);

    return ret;
}

void SND_CALL SND_fn_vStopSxd(SND_tdxHandle voice)
{
	switch (((sample_actif*)voice)->eZip)
	{
	case SAMPLE_PCM:
		if (((sample_actif*)voice)->bStream)
			FUN_100065e0(((sample_actif*)voice)->lVoice);
		else
			SND_fn_vStopSxdWave(((sample_actif*)voice)->lVoice);
		break;
	case SAMPLE_ADPCM:
		FUN_10007c10(SND_pc_hVirtualModuleADPCM,(struct _SND_pc_tdstVirtualVoice *)((sample_actif*)voice)->lVoice);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
	}

    del_sample_actif((p_sample_actif)voice);
}

void SND_CALL SND_fn_vPauseSxd(SND_tdxHandle voice)
{
	switch (((sample_actif*)voice)->eZip)
	{
	case SAMPLE_PCM:
		if (((sample_actif*)voice)->bStream)
			FUN_10006620(((sample_actif*)voice)->lVoice);
		else
			SND_fn_vPauseSxdWave(((sample_actif*)voice)->lVoice);
		break;
	case SAMPLE_ADPCM:
		FUN_10007c80(SND_pc_hVirtualModuleADPCM,(struct _SND_pc_tdstVirtualVoice *)((sample_actif*)voice)->lVoice);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
	}
}

void SND_CALL SND_fn_vResumeSxd(SND_tdxHandle voice)
{
	switch (((sample_actif*)voice)->eZip)
	{
	case SAMPLE_PCM:
		if (((sample_actif*)voice)->bStream)
			FUN_10006630(((sample_actif*)voice)->lVoice);
		else
			SND_fn_vResumeSxdWave(((sample_actif*)voice)->lVoice);
		break;
	case SAMPLE_ADPCM:
		FUN_10007ca0(SND_pc_hVirtualModuleADPCM,(struct _SND_pc_tdstVirtualVoice *)((sample_actif*)voice)->lVoice);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
	}
}

/* 0x1000BAA0 */
void SND_CALL SND_fn_vConvertResDiskToMemSxd(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,void* ptrBegin)
{
	switch (disk->uRes.stSample.eZip)
	{
	case SAMPLE_PCM:
		SND_fn_vConvertResDiskToMemSxdWave(disk,mem,ptrBegin);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
	}
}

SndBool SND_CALL SND_fn_bLoadResBinarySxd(tdstBlockResourceDisk* disk,tdstBlockResourceMem* mem,char* data)
{
	mem->uRes.stSample.eZip=disk->uRes.stSample.eZip;
	switch (disk->uRes.stSample.eZip)
	{
	case SAMPLE_PCM:
		if (disk->uRes.stSample.bStream)
			return FUN_10006810(disk,mem,data);
		else
			return(SND_fn_bLoadResBinarySxdWave(disk,mem,data));
	case SAMPLE_ADPCM:
	case SAMPLE_ADPCM_TO_CONVERT:
		if (SND_fn_b3DOneShootShouldBeConvertedSxdWave() && (disk->uRes.stSample.uwNbChannels==1))
			return SND_fn_bLoadResBinaryAndConvertToWAVSxdADPCM(disk,mem,data);
		else
			return SND_fn_bLoadResBinarySxdADPCM(disk,mem,data);
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		return FALSE;
	}
}

void SND_CALL SND_fn_vUnLoadResSxd(tdstBlockResourceMem* mem)
{
	switch (mem->uRes.stSample.eZip)
	{
	case SAMPLE_PCM:
		if (mem->uRes.stSample.bStream)
			FUN_10006830(mem);
		else
			SND_fn_vUnLoadResSxdWave(mem);
		break;
	case SAMPLE_ADPCM:
		SND_fn_vUnLoadResSxdADPCM(mem);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
	}
}

/* 0x1000BCE0 */
SndBool SND_CALL SND_fn_bIsResourceLoopingSxd(tduRefRes res)
{
	switch (res.pstPtr->uRes.stSample.eZip)
	{
	case SAMPLE_PCM:
		return SND_fn_bIsResourceLoopingSxdWave(res);
	case SAMPLE_MPEG:
		return FALSE;
	case SAMPLE_ADPCM:
		return SND_fn_bIsResourceLoopingSxdADPCM(res);
	default:
		return FALSE;
	}
}

SndReal SND_CALL SND_fn_rGetPosSxd(SND_tdxHandle voie)
{
	switch (((sample_actif*)voie)->eZip)
	{
	case SAMPLE_PCM:
		if (((sample_actif*)voie)->bStream)
			return FUN_100066c0(((sample_actif*)voie)->lVoice);
		else
			return SND_fn_rGetPosSxdWave(((sample_actif*)voie)->lVoice);
	case SAMPLE_ADPCM:
		return FUN_10007cd0(SND_pc_hVirtualModuleADPCM,(struct _SND_pc_tdstVirtualVoice *)((sample_actif*)voie)->lVoice);
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		return -1;
	}
}

/* 0x1000BE70 */
void SND_CALL SND_fn_vSetStereoSxd(SndBool active)
{
}

SndBool SND_CALL SND_fn_bGetStereoSxd(void)
{
	return FALSE;
}

int SND_CALL SND_fn_iInitSxd(SND_tdstInitStruct *pInitStruct)
{
    int ret;
	SND_pc_tdstVirtualVoiceFunctions stFunctions;


	g_iNbMicrosSxd=0;
    SNDLST2_M_DynamicInitAnchor(&micros_sxd.pList);
    SNDLST2_M_DynamicInitAnchor(&samples_sxd.pList);

    if ((ret=SND_fn_iInitSxdWave(pInitStruct))==C_INIT_OK)
	{
		FUN_10006640(pInitStruct);
		SND_fn_iInitSxdADPCM(pInitStruct);
		SND_pc_fn_iCreateTransitionLock(pInitStruct);
	}

	stFunctions.pfn_lPlay=SND_fn_lPlaySxdADPCM;
	stFunctions.pfn_vStop=SND_fn_vStopSxdADPCM;
	stFunctions.pfn_bSetParam=SND_fn_bSetParamSxdADPCM;
	stFunctions.pfn_vPause=SND_fn_vPauseSxdADPCM;
	stFunctions.pfn_vResume=SND_fn_vResumeSxdADPCM;
	stFunctions.pfn_rGetPos=SND_fn_rGetPosSxdADPCM;
	stFunctions.pfn_rGetLength=SND_fn_rGetLengthSxdADPCM;
	stFunctions.pfn_vRemoveCallback=SND_fn_vRemoveCallbackSxdADPCM;
	stFunctions.pfn_bTestIsPlaying=SND_fn_bTestIsPlayingSxdADPCM;
	SND_pc_hVirtualModuleADPCM=FUN_10007d10(SND_fn_lGetNbVoiceWishedSxdADPCM(),&stFunctions);

    return ret;
}

void SND_CALL SND_fn_vDesInitSxd(void)
{
	FUN_10007dd0(SND_pc_hVirtualModuleADPCM);
	SND_fn_vDesInitSxdADPCM();
	FUN_10006680();
    SND_fn_vDesInitSxdWave();
}

void SND_CALL SND_fn_vSetEffectSxd(long num)
{
	SND_fn_vSetEffectSxdWave(num);
}

void SND_CALL SND_fn_vSetDopplerFactorSxd(SndReal factor)
{
	SND_fn_vSetDopplerFactorSxdWave(factor);
}

SND_tdxHandle SND_CALL SND_fn_lCreateMicroSxd(MicroParam* par)
{
    p_micro_description pMicro;

    pMicro=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(micro_description));
    SNDLST2_M_DynamicInitElement(pMicro);

    SNDLST2_M_DynamicAddTail(&micros_sxd.pList,pMicro);

	if (par==NULL)
	{
		pMicro->just_created=TRUE;
	}
	else
	{
		memcpy(&pMicro->pos,&par->pos,sizeof(SndVector));
		memcpy(&pMicro->vit,&par->vit,sizeof(SndVector));
		memcpy(&pMicro->dir_nor,&par->dirnor,sizeof(SndVector));
		memcpy(&pMicro->dir_tan,&par->dirtan,sizeof(SndVector));
	}

    g_iNbMicrosSxd++;

    SND_fn_vCreateMicroSxdWave(par,(SND_tdxHandle)pMicro);

    return (SND_tdxHandle)pMicro;
}

void SND_CALL SND_fn_vSetMicroParamSxd(SND_tdxHandle sxdId,MicroParam* par)
{
    p_micro_description pMicro;
    int i;

    SNDLST2_M_DynamicForEachElementOf(&micros_sxd.pList,pMicro,i)
    {
        if ((SND_tdxHandle)pMicro==sxdId) break;
    }
    if (pMicro!=NULL)
	{
		pMicro->just_created=FALSE;
		memcpy(&pMicro->pos,&par->pos,sizeof(SndVector));
		memcpy(&pMicro->vit,&par->vit,sizeof(SndVector));
		memcpy(&pMicro->dir_nor,&par->dirnor,sizeof(SndVector));
		memcpy(&pMicro->dir_tan,&par->dirtan,sizeof(SndVector));
	}

    SND_fn_vSetMicroParamSxdWave(sxdId,par);
}

void SND_CALL SND_fn_vDestroyMicroSxd(SND_tdxHandle sxdId)
{
    p_micro_description pMicro=(p_micro_description)sxdId;

    if (pMicro!=NULL)
    {
        SNDLST2_M_DynamicIsolate(pMicro);
        SND_fn_vFreeSndEx(E_ucSndBlockMain,pMicro);
        g_iNbMicrosSxd--;
    }

    SND_fn_vDestroyMicroSxdWave(sxdId);
}

/* 0x1000C240 */
typedef struct _SND_pc_tdstBufferSxd *SND_pc_p_tdstBufferSxd;

SNDLST2_M_DynamicUseListOf(SND_pc_p_tdstBufferSxd);

typedef struct _SND_pc_tdstBufferSxd {
	SND_tduTypeCallback	eType;
	SND_tdxHandle				lIdBuffer;
	SNDLST2_M_DynamicElementDeclaration(SND_pc_p_tdstBufferSxd)
} SND_pc_tdstBufferSxd;

SND_tdxHandle SND_pc_fn_lCreateStackBuffer(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SoundParam* par,SND_tdxHandle user_id);
SndReal SND_pc_fn_rGetPosStackBuffer(SND_tdxHandle id_buffer);
long SND_pc_fn_lPushStackBuffer(SND_tdxHandle id_buffer,SND_tdstStackBuffer* pStack);
void SND_pc_fn_vSetParamStackBuffer(SND_tdxHandle id_buffer,SoundParam *par);
void SND_pc_fn_vDeleteStackBuffer(SND_tdxHandle id_buffer);
void SND_pc_fn_vPauseStackBuffer(SND_tdxHandle id_buffer);
void SND_pc_fn_vResumeStackBuffer(SND_tdxHandle id_buffer);
long SND_pc_fn_lGetPosStackBuffer(SND_tdxHandle id_buffer);

void SND_CALL SND_fn_vSetParamBufferSxd(SND_tdxHandle id_buffer,SoundParam *par)
{
	if (id_buffer!=C_PLAY_FAILED)
	{
		if (((SND_pc_tdstBufferSxd*)id_buffer)->eType==BUFFER_STACK)
			SND_pc_fn_vSetParamStackBuffer(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer,par);
		else
			SND_fn_vSetParamBufferSxdWave(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer,par);
	}
}

void SND_CALL SND_fn_vDeleteBufferSxd(SND_tdxHandle id_buffer)
{
	if (id_buffer!=C_PLAY_FAILED)
	{
		if (((SND_pc_tdstBufferSxd*)id_buffer)->eType==BUFFER_STACK)
			SND_pc_fn_vDeleteStackBuffer(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer);
		else
			SND_fn_vDeleteBufferSxdWave(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer);
	}
}

void SND_CALL SND_fn_vPauseBufferSxd(SND_tdxHandle id_buffer)
{
	if (id_buffer!=C_PLAY_FAILED)
	{
		if (((SND_pc_tdstBufferSxd*)id_buffer)->eType==BUFFER_STACK)
			SND_pc_fn_vPauseStackBuffer(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer);
		else
			SND_fn_vPauseBufferSxdWave(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer);
	}
}

void SND_CALL SND_fn_vResumeBufferSxd(SND_tdxHandle id_buffer)
{
	if (id_buffer!=C_PLAY_FAILED)
	{
		if (((SND_pc_tdstBufferSxd*)id_buffer)->eType==BUFFER_STACK)
			SND_pc_fn_vResumeStackBuffer(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer);
		else
			SND_fn_vResumeBufferSxdWave(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer);
	}
}

SndReal SND_CALL SND_fn_rGetPosBufferSxd(SND_tdxHandle id_buffer)
{
	if (id_buffer!=C_PLAY_FAILED)
	{
		if (((SND_pc_tdstBufferSxd*)id_buffer)->eType==BUFFER_STACK)
			return SND_pc_fn_rGetPosStackBuffer(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer);
		else
			return SND_fn_rGetPosBufferSxdWave(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer);
	}
	return -1;
}

SND_tdxHandle SND_CALL SND_fn_lCreateNewBufferExSxd(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SoundParam* par,SND_tdxHandle user_id)
{
	SND_tdxHandle			id;
	SND_pc_tdstBufferSxd	*pBuffer;

	if (pformat->eZip==SAMPLE_PCM)
	{
		if (pCallback->eType==BUFFER_STACK)
			id=SND_pc_fn_lCreateStackBuffer(pformat,pCallback,par,user_id);
		else
			id=SND_fn_lCreateNewBufferExSxdWave(pformat,pCallback,par,user_id);
	}
	else
	{
		SND_fn_vDisplayError(E_uwSndInvalidTypeOfResource,"BufferClient must be in PCM format.");
		id=C_PLAY_FAILED;
	}

	if (id!=C_PLAY_FAILED)
	{
		pBuffer=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(SND_pc_tdstBufferSxd));
		SNDLST2_M_DynamicInitElement(pBuffer);
		pBuffer->eType=pCallback->eType;
		pBuffer->lIdBuffer=id;
		return (SND_tdxHandle)pBuffer;
	}
	return C_PLAY_FAILED;
}

long SND_CALL SND_fn_lPushBufferExSxd(SND_tdxHandle id_buffer,SND_tdstStackBuffer* pStack)
{
	if (id_buffer!=C_PLAY_FAILED)
		return SND_pc_fn_lPushStackBuffer(((SND_pc_tdstBufferSxd*)id_buffer)->lIdBuffer,pStack);
	return C_PLAY_FAILED;
}

typedef struct {
    tdeTypeZip	eZip;
    SND_tdxHandle		lVoice;
} transition;

/* 0x1000C4F0 */
SND_tdxHandle SND_CALL SND_fn_lPlayTransitionExSxd(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam* par)
{
	transition	*pTransition;

	pTransition=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(transition));
	switch (FirstRes.pstPtr->uRes.stSample.eZip)
	{
	case SAMPLE_PCM:
		pTransition->lVoice=FUN_10006d30(FirstRes,NextRes,transition_callback,param_callback,par);
		pTransition->eZip=FirstRes.pstPtr->uRes.stSample.eZip;
		break;
	case SAMPLE_ADPCM:
		pTransition->lVoice=SND_fn_lPlayTransitionSxdADPCM(FirstRes,NextRes,transition_callback,param_callback,par);
		pTransition->eZip=FirstRes.pstPtr->uRes.stSample.eZip;
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		pTransition->lVoice=C_PLAY_FAILED;
	}

	if (pTransition->lVoice!=C_PLAY_FAILED)
		return (SND_tdxHandle)pTransition;
	SND_fn_vFreeSndEx(E_ucSndBlockMain,pTransition);
	return C_PLAY_FAILED;
}

SndBool SND_CALL SND_fn_bSetParamTransitionSxd(SND_tdxHandle voice,SoundParam *par)
{

	switch (((transition*)voice)->eZip)
	{
	case SAMPLE_PCM:
		return FUN_10006ec0(((transition*)voice)->lVoice,par);
	case SAMPLE_ADPCM:
		return SND_fn_bSetParamTransitionSxdADPCM(((transition*)voice)->lVoice,par);
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		return FALSE;
	}
}

SndBool SND_CALL SND_fn_bSetNextTransitionSxd(SND_tdxHandle voice,tduRefRes new_res)
{
	switch (((transition*)voice)->eZip)
	{
	case SAMPLE_PCM:
		return FUN_10006f10(((transition*)voice)->lVoice,new_res);
	case SAMPLE_ADPCM:
		return SND_fn_bSetNextTransitionSxdADPCM(((transition*)voice)->lVoice,new_res);
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		return FALSE;
	}
}

SndBool SND_CALL SND_fn_bDoTransitionWithFadeSxd(SND_tdxHandle voice,tduRefRes new_res)
{
	switch (((transition*)voice)->eZip)
	{
	case SAMPLE_PCM:
		return FUN_10006fa0(((transition*)voice)->lVoice,new_res);
	case SAMPLE_ADPCM:
		return SND_fn_bDoTransitionWithFadeSxdADPCM(((transition*)voice)->lVoice,new_res);
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		return FALSE;
	}
}

SndBool SND_CALL SND_fn_bDoTransitionWithFadeSxd2( SND_tdxHandle voice, tduRefRes new_res, SndReal rDuration )
{
	switch (((transition*)voice)->eZip)
	{
	case SAMPLE_PCM:
		return FUN_10006f40(((transition*)voice)->lVoice,new_res,rDuration);
	case SAMPLE_ADPCM:
		return SND_fn_bDoTransitionWithFadeSxdADPCM2(((transition*)voice)->lVoice,new_res,rDuration);
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
		return FALSE;
	}
}

void SND_CALL SND_fn_vStopTransitionSxd(SND_tdxHandle voice)
{
	switch (((transition*)voice)->eZip)
	{
	case SAMPLE_PCM:
		FUN_10006fc0(((transition*)voice)->lVoice);
		break;
	case SAMPLE_ADPCM:
		SND_fn_vStopTransitionSxdADPCM(((transition*)voice)->lVoice);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
	}
}

void SND_CALL SND_fn_vPauseTransitionSxd(SND_tdxHandle voice)
{
	switch (((transition*)voice)->eZip)
	{
	case SAMPLE_PCM:
		FUN_10006ff0(((transition*)voice)->lVoice);
		break;
	case SAMPLE_ADPCM:
		SND_fn_vPauseTransitionSxdADPCM(((transition*)voice)->lVoice);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
	}
}

void SND_CALL SND_fn_vResumeTransitionSxd(SND_tdxHandle voice)
{
	switch (((transition*)voice)->eZip)
	{
	case SAMPLE_PCM:
		FUN_10007010(((transition*)voice)->lVoice);
		break;
	case SAMPLE_ADPCM:
		SND_fn_vResumeTransitionSxdADPCM(((transition*)voice)->lVoice);
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidStaticParamForResource,"");
	}
}

/* 0x1000C880 */
void SND_CALL SND_fn_vReleaseDriverSxd(void)
{
	SND_fn_vReleaseDriverSxdADPCM();
	SND_fn_vReleaseDriverSxdWave();
}

void SND_CALL SND_fn_vRestoreDriverSxd(void)
{
	SND_fn_vRestoreDriverSxdWave();
	SND_fn_vRestoreDriverSxdADPCM();
}

void SND_CALL SND_fn_vSynchroSxd()
{
	FUN_10007e30(SND_pc_hVirtualModuleADPCM);
	SND_fn_vSynchroSxdWave();
}

void SND_CALL SND_fn_vSetDefaultRollOffSxd(RollOffParam* rolloff)
{
	SND_fn_vSetDefaultRollOffSxdWave(rolloff);
	SND_fn_vSetDefaultRollOffSxdADPCM(rolloff);
}

/* 0x1000C980 */
typedef struct _SND_pc_tdstStackElement *SND_pc_p_tdstStackElement;

SNDLST2_M_DynamicUseListOf(SND_pc_p_tdstStackElement);

typedef struct _SND_pc_tdstStackElement {
	void			*pvData;
	unsigned long	ulNbSamples;
	void			*pvCurrent;
	unsigned long	ulNbLeft;
	long			lId;
	SndBool			bReady;
	SNDLST2_M_DynamicElementDeclaration(SND_pc_p_tdstStackElement)
} SND_pc_tdstStackElement;

typedef struct _SND_pc_tdstStackBuffer {
	SND_tdxHandle				lIdBuffer;
	SND_tdstFormat		stFormat;
	SND_tdstCallback	stCallback;
	SND_tdxHandle				lUserId;
	SNDLST2_M_DynamicAnchorDeclaration(SND_pc_p_tdstStackElement) hStack;
	long				lShift;
	long				lPos;
} SND_pc_tdstStackBuffer;

static long SND_pc_lNextStackId_28074;

void SND_CALL SND_pc_fn_vRefreshStackBuffer(SND_tdxHandle user_id,unsigned long first,unsigned long nb,void* ptr_first_sample)
{
	SND_pc_tdstStackBuffer		*pBuffer=(SND_pc_tdstStackBuffer*)user_id;
	SND_pc_tdstStackElement		*pElement;
	unsigned long				ulNbLeft,ulNb;
	char						*pDst;

	pElement=SNDLST2_M_DynamicGetFirstElement(&pBuffer->hStack);
	if ((pElement==NULL) || !pElement->bReady)
	{
		memset(ptr_first_sample,0,nb<<pBuffer->lShift);
	}
	else
	{
		ulNbLeft=nb;
		pDst=(char*)ptr_first_sample;
		while (ulNbLeft>0)
		{
			ulNb=pElement->ulNbLeft;
			if (ulNb>=ulNbLeft)
				ulNb=ulNbLeft;
			memcpy(pDst,pElement->pvCurrent,ulNb<<pBuffer->lShift);
			pElement->pvCurrent=(char*)pElement->pvCurrent+(ulNb<<pBuffer->lShift);
			pDst+=(ulNb<<pBuffer->lShift);
			pElement->ulNbLeft-=ulNb;
			ulNbLeft-=ulNb;
			if (pElement->ulNbLeft<=0)
			{
				pBuffer->stCallback.uCallback.CallbackStack(pBuffer->lUserId,pElement->lId);
				SNDLST2_M_DynamicIsolate(pElement);
				SND_fn_vFreeSndEx(E_ucSndBlockMain,pElement);
				pElement=SNDLST2_M_DynamicGetFirstElement(&pBuffer->hStack);
				if (pElement==NULL)
				{
					memset(pDst,0,ulNbLeft<<pBuffer->lShift);
					ulNbLeft=0;
				}
			}
		}
	}
	pBuffer->lPos+=nb;
}

SND_tdxHandle SND_pc_fn_lCreateStackBuffer(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SoundParam* par,SND_tdxHandle user_id)
{
	SND_pc_tdstStackBuffer	*pBuffer;
	SND_tdstCallback		stCallback;

	pBuffer=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(SND_pc_tdstStackBuffer));
	pBuffer->stFormat=*pformat;
	pBuffer->stCallback=*pCallback;
	pBuffer->lUserId=user_id;
	pBuffer->lShift=pformat->uFormat.stPCM.uwNbChannels-2+(pformat->uFormat.stPCM.uwResolution>>3);
	SNDLST2_M_DynamicInitAnchor(&pBuffer->hStack);
	pBuffer->lPos=0;
	stCallback.eType=BUFFER_SYNCHRONE;
	stCallback.uCallback.CallbackSynchrone=SND_pc_fn_vRefreshStackBuffer;
	stCallback.uInfo.rCallbackPeriod=0;
	pBuffer->lIdBuffer=SND_fn_lCreateNewBufferExSxd(&pBuffer->stFormat,&stCallback,par,(SND_tdxHandle)pBuffer);
	return (SND_tdxHandle)pBuffer;
}

SndReal SND_pc_fn_rGetPosStackBuffer(SND_tdxHandle id_buffer)
{
	double	dPos;

	dPos=(double)SND_pc_fn_lGetPosStackBuffer(id_buffer)/(double)((SND_pc_tdstStackBuffer*)id_buffer)->stFormat.uFormat.stPCM.ulFreq;
	if ((long)dPos<M_HighestIntAbsValueRealSnd)
		return M_DoubleToRealSnd(dPos);
	return -1;
}

long SND_pc_fn_lPushStackBuffer(SND_tdxHandle id_buffer,SND_tdstStackBuffer* pStack)
{
	SND_pc_tdstStackElement	*pElement;

	pElement=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(SND_pc_tdstStackElement));
	SNDLST2_M_DynamicInitElement(pElement);
	pElement->pvData=pStack->ptrData;
	pElement->ulNbSamples=pStack->ulNbSamples;
	pElement->pvCurrent=pElement->pvData;
	pElement->ulNbLeft=pElement->ulNbSamples;
	pElement->bReady=FALSE;
	pElement->lId=SND_pc_lNextStackId_28074++;
	if (SND_pc_lNextStackId_28074>=0x7FFFFFFF)
		SND_pc_lNextStackId_28074=0;
	SNDLST2_M_DynamicAddTail(&((SND_pc_tdstStackBuffer*)id_buffer)->hStack,pElement);
	pElement->bReady=TRUE;
	return pElement->lId;
}

void SND_pc_fn_vSetParamStackBuffer(SND_tdxHandle id_buffer,SoundParam *par)
{
	SND_fn_vSetParamBufferSxd(((SND_pc_tdstStackBuffer*)id_buffer)->lIdBuffer,par);
}

void SND_pc_fn_vDeleteStackBuffer(SND_tdxHandle id_buffer)
{
	SND_pc_tdstStackElement	*pElement,*pNextElement;
	int						i;

	SND_fn_vDeleteBufferSxd(((SND_pc_tdstStackBuffer*)id_buffer)->lIdBuffer);
	SNDLST2_M_DynamicForEachMovingElementOf(&((SND_pc_tdstStackBuffer*)id_buffer)->hStack,pElement,pNextElement,i)
	{
		SNDLST2_M_DynamicIsolate(pElement);
		SND_fn_vFreeSndEx(E_ucSndBlockMain,pElement);
	}
	SND_fn_vFreeSndEx(E_ucSndBlockMain,(void*)id_buffer);
}

void SND_pc_fn_vPauseStackBuffer(SND_tdxHandle id_buffer)
{
	SND_fn_vPauseBufferSxd(((SND_pc_tdstStackBuffer*)id_buffer)->lIdBuffer);
}

void SND_pc_fn_vResumeStackBuffer(SND_tdxHandle id_buffer)
{
	SND_fn_vResumeBufferSxd(((SND_pc_tdstStackBuffer*)id_buffer)->lIdBuffer);
}

long SND_pc_fn_lGetPosStackBuffer(SND_tdxHandle id_buffer)
{
	return ((SND_pc_tdstStackBuffer*)id_buffer)->lPos;
}

