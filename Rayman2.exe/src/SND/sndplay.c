#include <stddef.h>
#include <string.h>
#include "SND/sndres.h"
#include "SND/snddef.h"
#include "SND/sndxd.h"
#include "SND/sndmidi.h"

#include "SND/snderr.h"

typedef struct {
        SND_tdxHandle            voice_sxd;
        tduRefRes       res;
        SndBool_field_decl(bFree);
        SndBool_field_decl(bAssociation_running);
		SndBool_field_decl(bTransition);
        SndBool			bValid;
        SndBool*        pbValid;
		long			lPauseInstance;
} voice_description;

#include "SND/sndreal.h"
#include "SND/sndmem.h"
#include "SND/sndspace.h"
#include "SND/sndplay.h"
#include "SND/Specif/PC_Sndplay.h"

#include "SND/sndldbin.h"
struct _SoundParam;
SND_tdxHandle __cdecl pre_associe_snd(void);
#include "SND/SND.h"
#include "SND/Specif/PC_Sound3d.h"
#include "SND/Specif/PC_Snddll.h"
#include "SND/sndseq.h"
#include "SND/sndswtch.h"
#include "SND/sndrndom.h"
#include "SND/sndtheme.h"
#include "SND/Specif/PC_Drivers.h"
SndBool __cdecl SND_fn_bLoadResBinarySplit(tdstBlockResourceDisk *_pBRDisk,tdstBlockResourceMem *_pBRMem,char *pDataBloc);

tduRefRes SND_RES_FANTOME = {0};

typedef struct SND_tdstIndexedInstance_ *pSND_tdstIndexedInstance;

SNDLST2_M_DynamicUseListOf(pSND_tdstIndexedInstance);

typedef struct SND_tdstIndexedInstance_
{
    SND_tdxHandle                            lVoice;
    void                           *pZone;
    long                            bParamActive;
    SNDLST2_M_DynamicElementDeclaration(pSND_tdstIndexedInstance)
} SND_tdstIndexedInstance;

typedef struct SND_tdstIndexedRequest_
{
    tdstBlockResourceMem *pstSplitRes;
    void                 *pParam1;
    SndBool              *pbValid;
    long                  lState;
    SNDLST2_M_DynamicAnchorTo(pSND_tdstIndexedInstance) anchor;
} SND_tdstIndexedRequest;

#define SND_C_NB_INDEXED_REQUESTS  0x20
static SND_tdstIndexedRequest SND_PC_g_aIndexedRequests[SND_C_NB_INDEXED_REQUESTS];   /* 0x004B8918 */

typedef void SND_CALL td_fn_vPauseFunc(SND_tdxHandle);
typedef void SND_CALL td_fn_vResumeFunc(SND_tdxHandle);
typedef SndBool SND_CALL td_fn_bSetParamFunc(SND_tdxHandle,SoundParam*);
typedef void SND_CALL td_fn_vStopFunc(SND_tdxHandle);
typedef SndReal SND_CALL td_fn_rGetPosFunc(SND_tdxHandle);
typedef SndBool SND_CALL td_fn_bTestIsPlayingFunc(SND_tdxHandle);

typedef struct _td_st_Func
{
	td_fn_vPauseFunc *pfnPause;
	td_fn_vResumeFunc *pfnResume;
	td_fn_bSetParamFunc *pfnSetParam;
	td_fn_vStopFunc *pfnStop;
	td_fn_rGetPosFunc *pfnGetPos;
	td_fn_bTestIsPlayingFunc *pfnTestIsPlaying;
} td_st_Func;

static td_st_Func a_fnFunc[NB_TYPES_RESOURCES];

#define NB_VOICE_MAX                  64

static voice_description voice_snd[NB_VOICE_MAX];   /* 0x004B8C98 */

static int g_lCurrentGlobalPauseInstance = 1;   /* 0x004A3CC8 */

static SndBool g_iInitSxd;

#define SND_C_NB_ZONE_MAX		10

void __cdecl SND_fn_vCopySoundParam(SoundParam *_pDest,
                                    SoundParam *_pSrc)
{
    memcpy(_pDest, _pSrc, SND_M_lGetSizeOfSoundParam(_pSrc));
}

SND_tdxHandle __cdecl pre_associe_snd(void)
{
    int i;

    for (i = 0 ; i < NB_VOICE_MAX ; i++)
    {
        if (voice_snd[i].bFree)
            break;
    }

    if (i == NB_VOICE_MAX)
    {
        SND_M_DisplayErrorEx(E_uwSndTooManyVoices, "", SNDERR_DISPLAY_IF_WANTED);
        return C_PLAY_FAILED;
    }

    voice_snd[i].bFree                = FALSE;
    voice_snd[i].bAssociation_running = TRUE;
    voice_snd[i].bValid               = TRUE;
    voice_snd[i].voice_sxd            = C_PLAY_FAILED;
    return (SND_tdxHandle)&voice_snd[i];
}

void __cdecl desassocie_snd(SND_tdxHandle voice)
{
	voice_description *pDesc = (voice_description *)voice;

	if (pDesc->pbValid != NULL)
	{
		*(pDesc->pbValid) = FALSE;
		pDesc->pbValid = NULL;
	}
	pDesc->bFree = TRUE;
}

void __cdecl invalidate_ptrvalid_snd(SND_tdxHandle voice)
{
    voice_description *pDesc = (voice_description *)voice;
    pDesc->pbValid = NULL;
}

SND_tdxHandle associe_snd(SND_tdxHandle id_asso, SND_tdxHandle voice_sxd, tduRefRes res, long prio, SndBool* valid, SndBool transition)
{
	int i;
	voice_description *voice_local;
	voice_description *pAsso = (voice_description *)id_asso;

	for (i = 0 , voice_local = &voice_snd[0] ; i < NB_VOICE_MAX ; i++ , voice_local++)
	{
		if ((voice_local->bFree == FALSE) &&
			(((voice_local->voice_sxd == C_PLAY_FAILED) && (voice_local->bAssociation_running == FALSE))
			|| ((voice_sxd != C_PLAY_FAILED) && (voice_local->voice_sxd == voice_sxd) && (res.pstPtr->eType == voice_local->res.pstPtr->eType))
			|| (!voice_local->bValid)))
		{
			desassocie_snd((SND_tdxHandle)voice_local);
		}
	}

	if (voice_sxd != C_PLAY_FAILED)
	{
		pAsso->voice_sxd = voice_sxd;
		pAsso->res = res;

		pAsso->bFree = FALSE;
		pAsso->bAssociation_running = FALSE;
		pAsso->bValid = TRUE;
		pAsso->pbValid = valid;
		pAsso->bTransition = transition;
		pAsso->lPauseInstance = 0;
		if (pAsso->pbValid != NULL)
			*(pAsso->pbValid) = TRUE;
		return id_asso;
	}
	else
	{
		pAsso->bFree = TRUE;
		pAsso->pbValid = NULL;
		return C_PLAY_FAILED;
	}
}

typedef struct SND_tdstIndexedOwner_
{
    unsigned char         aReserved_00[0x10];
    SNDLST2_M_DynamicAnchorTo(pSND_tdstIndexedInstance) anchor;
} SND_tdstIndexedOwner;

SND_tdstIndexedInstance *__cdecl SND_PC_fn_p_stAddIndexedInstance(SND_tdstIndexedOwner *pOwner)
{
    SND_tdstIndexedInstance *pNode =
        (SND_tdstIndexedInstance *)SND_fn_pvMallocSndEx(E_ucSndBlockMain, sizeof(SND_tdstIndexedInstance));

    pNode->pZone = NULL;
    SNDLST2_M_DynamicInitElement(pNode);
    SNDLST2_M_DynamicAddTail(&pOwner->anchor, pNode);

    return pNode;
}

/* 0x00457670 */
void __cdecl SND_PC_fn_vEraseIndexedInstance(SND_tdstIndexedInstance *pNode)
{
    SNDLST2_M_DynamicIsolate(pNode);

    SND_fn_vFreeSndEx(E_ucSndBlockMain, pNode);
}

/* 0x004576D0 */
void __cdecl SND_PC_fn_vReleaseIndexedRequest(SND_tdstIndexedRequest *pReq)
{
    pReq->lState = 1;
    if (pReq->pbValid != NULL)
    {
        *pReq->pbValid = 0;
        pReq->pbValid  = NULL;
    }
}

SND_tdstIndexedRequest *__cdecl SND_PC_fn_p_stAllocIndexedRequest(
    tdstBlockResourceMem *pstSplitRes, void *pParam1, SndBool *pbValid)
{
    int i;
    int j;
    SND_tdstIndexedInstance *pNode, *pNext;
    SND_tdstIndexedRequest  *pReq;

    pReq = SND_PC_g_aIndexedRequests;
    i = SND_C_NB_INDEXED_REQUESTS;
    do {
        if (pReq->lState == 0)
        {
            SNDLST2_M_DynamicForEachMovingElementOf(&pReq->anchor, pNode, pNext, j)
            {
                if (pNode->bParamActive == 0)
                    SND_PC_fn_vEraseIndexedInstance(pNode);
            }
        }
        pReq++;
    } while (--i);

    for (i = 0; i < SND_C_NB_INDEXED_REQUESTS; i++)
    {
        if (SND_PC_g_aIndexedRequests[i].lState != 0)
            break;
    }

    if (i == SND_C_NB_INDEXED_REQUESTS)
    {
        SND_M_DisplayErrorEx(E_uwSndTooManySplits, "", SNDERR_DISPLAY_IF_WANTED);
        return (SND_tdstIndexedRequest *)-1;
    }

    pReq = &SND_PC_g_aIndexedRequests[i];
    pReq->lState                   = 0;
    SNDLST2_M_DynamicInitAnchor(&pReq->anchor);
    pReq->pstSplitRes              = pstSplitRes;
    pReq->pParam1                  = pParam1;
    pReq->pbValid                  = pbValid;
    return pReq;
}

/* 0x004577A0 */
void __cdecl SND_PC_fn_vCopyParamWithVolumeLines(tdstRangeSplitMem *pRange,
                                                 SoundParam *pSrc,
                                                 SoundParam *pDst)
{
    SND_fn_vCopySoundParam(pDst, pSrc);
    pDst->iFlags |= C_SOUNDPARAM_COEF_FREQ;
    pDst->Freq = SND_fn_rMulRealRealSnd(pSrc->Freq, pRange->rCoefPitch);

    if ((pSrc->Freq <= pRange->rPitchA) || (pSrc->Freq >= pRange->rPitchD))
        pDst->ucVol = 0;
    else if ((pSrc->Freq >= pRange->rPitchB) && (pSrc->Freq <= pRange->rPitchC))
        pDst->ucVol = (unsigned char)((pSrc->ucVol * pRange->ucVolume) >> 7);
    else if (pSrc->Freq < pRange->rPitchB)
        pDst->ucVol = (unsigned char)SND_fn_rMulRealRealSnd(pSrc->Freq - pRange->rPitchA, pRange->rCoefMagAB);
    else if (pSrc->Freq > pRange->rPitchC)
        pDst->ucVol = (unsigned char)SND_fn_rMulRealRealSnd(pSrc->Freq - pRange->rPitchD, pRange->rCoefMagCD);
}

int __cdecl SND_PC_fn_iCountChain(SND_tdstIndexedRequest *pReq)
{
    int iCount;
    SND_tdstIndexedInstance *pNode;

    SNDLST2_M_DynamicForEachElementOf(&pReq->anchor, pNode, iCount)
    {
    }
    return iCount;
}

/* 0x00457860 */
int __cdecl SND_PC_fn_lMatchIndexedZones(SND_tdstIndexedRequest *pReq, struct _SoundParam *par)
{
	tdstRangeSplitMem	*pZone;
	tdstRangeSplitMem	*aZone[SND_C_NB_ZONE_MAX];
	SND_tdstIndexedInstance	*aInst[SND_C_NB_ZONE_MAX];
	struct _SoundParam	stSoundParam;
	SND_tdstIndexedInstance	*pCur;
	SND_tdstIndexedInstance	*pNext;
	SND_tdstIndexedInstance	*pNew;
	int		iNbZones;
	int		iNbMatch;
	int		i;
	int		k;

	iNbMatch=0;
	stSoundParam.iNbLinks=par->iNbLinks;
	if ((pReq==(SND_tdstIndexedRequest *)-1) || (pReq->lState!=0))
		return 0;

	pZone=SNDLST2_M_StaticGetFirstElement(&pReq->pstSplitRes->uRes.stSplit.stRangeList);
	iNbZones=SNDLST2_M_StaticGetNumberOfElements(&pReq->pstSplitRes->uRes.stSplit.stRangeList);

	for (i=0;i<iNbZones;i++)
	{
		if ((pZone->rPitchA<=par->Freq) && (pZone->rPitchD>=par->Freq))
		{
			aZone[iNbMatch]=pZone;
			iNbMatch++;
		}
		pZone++;
	}

	for (i=0;i<iNbMatch;i++)
		aInst[i]=NULL;

	SNDLST2_M_DynamicForEachMovingElementOf(&pReq->anchor,pCur,pNext,i)
	{
		k=0;
		while ((k<iNbMatch) && (pCur->pZone!=aZone[k]))   /* FIX(BUGS.md#47): the index first */
			k++;
		if (k==iNbMatch)
		{
			if (pCur->bParamActive!=0)
			{
				pCur->bParamActive=0;
				SND_fn_vStopSnd(pCur->lVoice);
			}
			SND_PC_fn_vEraseIndexedInstance(pCur);
		}
		else
			aInst[k]=pCur;
	}

	for (k=0;k<iNbMatch;k++)
	{
		pCur=aInst[k];
		if (pCur!=NULL)
		{
			SND_PC_fn_vCopyParamWithVolumeLines(aZone[k],par,&stSoundParam);
			if (pCur->bParamActive)
				pCur->bParamActive=SND_fn_bSetParamSnd(pCur->lVoice,&stSoundParam);
			else
				SND_PC_fn_vEraseIndexedInstance(pCur);
		}
		else
		{
			pNew=SND_PC_fn_p_stAddIndexedInstance((SND_tdstIndexedOwner *)pReq);
			pNew->pZone=aZone[k];
			SND_PC_fn_vCopyParamWithVolumeLines(aZone[k],par,&stSoundParam);
			pNew->lVoice=SND_fn_lPlaySnd(aZone[k]->uRes,&stSoundParam,(long)(intptr_t)pReq->pParam1,NULL,0,(SndBool *)&pNew->bParamActive);
		}
	}

	return iNbMatch;
}

/* FIX(BUGS.md#40) */
/* The drivers Snd_Cpa.ini switches off (Sound_ON_OFF, WAV_ON_OFF, ADPCM_ON_OFF) answer as the original's
   missing drivers: nothing is initialised or loaded, and every play fails, so no voice of theirs exists */
static SndBool SND_fn_bIsSampleOn(tdeTypeZip eZip)
{
	if (eZip == SAMPLE_ADPCM || eZip == SAMPLE_ADPCM_TO_CONVERT)
		return SND_PC_fn_bIsWavOn() && SND_PC_fn_bIsAdpcmOn();
	return SND_PC_fn_bIsWavOn();
}

SndBool __cdecl SND_fn_bLoadResBinarySnd(tdstBlockResourceDisk* disk,tdstBlockResourceMem* mem,char *pDataBloc)
{

	mem->eType=disk->eType;

	switch (disk->eType)
	{
	case TYPE_SAMPLE:
	        if (!SND_fn_bIsSampleOn(disk->uRes.stSample.eZip))
	        {
	                mem->uRes.stSample.eZip=disk->uRes.stSample.eZip;
	                return FALSE;
	        }
	        return(SND_fn_bLoadResBinarySxd(disk,mem,pDataBloc));
	        break;
	case TYPE_MIDI:
	        return FALSE;
	        break;
	case TYPE_CDAUDIO:
	        return FALSE;
	        break;
	case TYPE_SEQUENCE:
	        return(SND_fn_bLoadResBinarySeq(disk,mem,pDataBloc));
	        break;
	case TYPE_SWITCH_OLD:
	        return(SND_fn_bLoadResBinarySwitchOld(disk,mem,pDataBloc));
	        break;
	case TYPE_SWITCH:
	        return(SND_fn_bLoadResBinarySwitch(disk,mem,pDataBloc));
	        break;
	case TYPE_SPLIT:
	        return(SND_fn_bLoadResBinarySplit(disk,mem,pDataBloc));
	        break;
	case TYPE_THEME:
	        return(SND_fn_bLoadResBinaryTheme(disk,mem,pDataBloc));
	        break;
	case TYPE_RANDOM:
	        return(SND_fn_bLoadResBinaryRandom(disk,mem,pDataBloc));
	        break;
	default:
	        SND_M_DisplayError(E_uwSndInvalidTypeOfResource,"");
	        return FALSE;
	        break;
	}
}

void __cdecl SND_fn_vStopBeforeUnLoadResSnd(tdstBlockResourceMem *pRes)
{
    int i;

    for (i = 0; i < NB_VOICE_MAX; i++)
    {
        if (!voice_snd[i].bFree && (voice_snd[i].res.pstPtr == pRes) && voice_snd[i].bValid)
        {
            if (voice_snd[i].bTransition)
                SND_fn_vStopTransitionSnd((SND_tdxHandle)&voice_snd[i]);
            else
                SND_fn_vStopSnd((SND_tdxHandle)&voice_snd[i]);
        }
    }
}

void __cdecl SND_fn_vUnLoadResSnd(tdstBlockResourceMem *mem)
{
    switch (mem->eType)
    {
        case TYPE_SAMPLE:
            if (SND_fn_bIsSampleOn(mem->uRes.stSample.eZip))
                SND_fn_vUnLoadResSxd(mem);
            break;
        case TYPE_MIDI:
            break;
        case TYPE_THEME:
            SND_fn_vUnLoadResTheme(mem);
            break;
        default:
            break;
    }
	mem->eType = TYPE_INVALID;
}

void __cdecl SND_fn_vInitRangeSplit(tdstRangeSplitMem *pRange)
{
    SndReal rDiff;

    rDiff = pRange->rPitchB - pRange->rPitchA;
    if (rDiff != 0)
    {
        pRange->rCoefMagAB = SND_fn_rDivRealRealSnd((SndReal)pRange->ucVolume, rDiff);
    }
    else
    {
        pRange->rCoefMagAB = C_SNDREAL_1;
    }
    rDiff = pRange->rPitchC - pRange->rPitchD;
    if (rDiff != 0)
    {
        pRange->rCoefMagCD = SND_fn_rDivRealRealSnd((SndReal)pRange->ucVolume, rDiff);
    }
    else
    {
        pRange->rCoefMagCD = C_SNDREAL_1;
    }
}

/* 0x00457BF0 */
SND_tdxHandle SND_PC_fn_lPlaySplit(tduRefRes res,SoundParam* par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback,SndBool* valid)
{
	SND_tdstIndexedRequest	*pReq;
	int		iNbMatch;

	pReq=(SND_tdstIndexedRequest *)SND_PC_fn_p_stAllocIndexedRequest(res.pstPtr,(void *)(intptr_t)prio,valid);
	iNbMatch=SND_PC_fn_lMatchIndexedZones(pReq,par);

	if ((iNbMatch==0) && !res.pstPtr->uRes.stSplit.bStayActive)
	{
		SND_PC_fn_vReleaseIndexedRequest(pReq);
		return C_PLAY_FAILED;
	}
	return (SND_tdxHandle)pReq;
}

/* 0x00457C40 */
SndBool __stdcall SND_PC_fn_bSetParamSplit(SND_tdxHandle voie, struct _SoundParam *par)
{
	SND_tdstIndexedRequest	*pReq=(SND_tdstIndexedRequest *)voie;

	if ((SND_PC_fn_lMatchIndexedZones(pReq,par)==0)
		&& !pReq->pstSplitRes->uRes.stSplit.bStayActive)
	{
		SND_PC_fn_vReleaseIndexedRequest(pReq);
		return 0;
	}
	return 1;
}

SndBool __stdcall SND_PC_fn_bTestIsPlayingSplit(SND_tdxHandle voie)
{
    SND_tdstIndexedRequest *pReq=(SND_tdstIndexedRequest *)voie;
    int iCount;

    iCount = SND_PC_fn_iCountChain(pReq);

    if ((iCount == 0) && !pReq->pstSplitRes->uRes.stSplit.bStayActive)
    {
        return FALSE;
    }
    return TRUE;
}

void __stdcall SND_PC_fn_vStopSplit(SND_tdxHandle voie)
{
    SND_tdstIndexedRequest *pOwner=(SND_tdstIndexedRequest *)voie;
    SND_tdstIndexedInstance *pNode;
    SND_tdstIndexedInstance *pNext;
    int i;

    SNDLST2_M_DynamicForEachMovingElementOf(&pOwner->anchor, pNode, pNext, i)
    {
        if (pNode->bParamActive)
        {
            pNode->bParamActive = 0;
            SND_fn_vStopSnd(pNode->lVoice);
        }
        SND_PC_fn_vEraseIndexedInstance(pNode);
    }
    SND_PC_fn_vReleaseIndexedRequest(pOwner);
}

void __cdecl SND_fn_vConvertResDiskToMemSplit(tdstBlockResourceDisk* disk,tdstBlockResourceMem* mem,void* ptrBegin)
{
        mem->Id=disk->Id;
        mem->eType=disk->eType;
        mem->eStorage=disk->eStorage;
        mem->ucVolume=disk->ucVolume;
        mem->bIsLoaded=TRUE;

        mem->uRes.stSplit.ulNbRanges = disk->uRes.stSplit.ulNbRanges;
        mem->uRes.stSplit.bStayActive = disk->uRes.stSplit.bStayActive;
}

SndBool __cdecl SND_fn_bLoadResBinarySplit(tdstBlockResourceDisk *_pBRDisk,tdstBlockResourceMem *_pBRMem,char *pDataBloc)
{
        tdstRangeSplitMem *pRangeArray,*pRangeElement;

        int iPos;

        pRangeArray=(tdstRangeSplitMem *)(pDataBloc + _pBRDisk->ulDataOffset);

        SNDLST2_M_StaticSetFirstElement(&_pBRMem->uRes.stSplit.stRangeList,pRangeArray);
        SNDLST2_M_StaticSetNumberOfElements(&_pBRMem->uRes.stSplit.stRangeList,_pBRDisk->uRes.stSplit.ulNbRanges);

        SNDLST2_M_StaticForEachElementOf( &_pBRMem->uRes.stSplit.stRangeList, pRangeElement, iPos)
        {
            pRangeElement->uRes.pstPtr=SND_fn_pGetBinRes(pRangeElement->uRes.Id);
            SND_fn_vInitRangeSplit(pRangeElement);
        }

        SND_fn_vConvertResDiskToMemSplit(_pBRDisk,_pBRMem,NULL);
        return FALSE;
}

void pre_initSnd(void)
{
    int i;

    for (i = 0; i < NB_VOICE_MAX; i++)
    {
        voice_snd[i].bFree = TRUE;
    }
    for (i = 0; i < SND_C_NB_INDEXED_REQUESTS; i++)
    {
        SND_PC_g_aIndexedRequests[i].lState = 1;
    }
}

int SND_fn_iInitSnd(SND_tdstInitStruct *pInitStruct)
{
    RollOffParam rolloff;

    pre_initSnd();

    g_iInitSxd = SND_PC_fn_bIsWavOn() ? SND_fn_iInitSxd(pInitStruct) : 0;

    SND_fn_vGetDefaultRollOff(&rolloff);
    if (SND_PC_fn_bIsWavOn())
        SND_fn_vSetDefaultRollOffSxd(&rolloff);




    SND_fn_iInitSeq();
    SND_fn_vInitTheme();

    return C_INIT_OK;
}

void SND_fn_vSetDopplerFactorSnd(SndReal factor)
{
    SND_fn_vSetDopplerFactor(factor);
    if (SND_PC_fn_bIsWavOn())
        SND_fn_vSetDopplerFactorSxd(factor);
}

SND_tdxHandle SND_fn_lPlaySnd(tduRefRes res,SoundParam* par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback,SndBool* valid)
{
	SND_tdxHandle voice_sxd;
	SND_tdxHandle pre_voice_snd;

	pre_voice_snd = pre_associe_snd();
	if (pre_voice_snd == C_PLAY_FAILED)
		return C_PLAY_FAILED;

	switch (res.pstPtr->eType)
	{
	case TYPE_SAMPLE:
		if (SND_fn_bIsSampleOn(res.pstPtr->uRes.stSample.eZip))
			voice_sxd = SND_fn_lPlaySxd(res, par, prio, fn_callback, par_callback);
		else
			voice_sxd = C_PLAY_FAILED;
		break;
	case TYPE_MIDI:
		voice_sxd = C_PLAY_FAILED;
		break;
	case TYPE_CDAUDIO:
		voice_sxd = C_PLAY_FAILED;
		break;
	case TYPE_SEQUENCE:
		voice_sxd = SND_fn_lPlaySeq(res, par, prio, fn_callback, par_callback, &((voice_description*)pre_voice_snd)->bValid);
		break;
	case TYPE_SPLIT:
		voice_sxd = SND_PC_fn_lPlaySplit(res, par, prio, fn_callback, par_callback, &((voice_description*)pre_voice_snd)->bValid);
		break;
	case TYPE_THEME:
		voice_sxd = SND_fn_lPlayTheme(C_PLAY_FAILED, res, par, prio, fn_callback, par_callback, &((voice_description*)pre_voice_snd)->bValid);
		break;
	case TYPE_RANDOM:
		voice_sxd = SND_fn_lPlayRandom(res, par, prio, fn_callback, par_callback);
		break;
	case TYPE_SWITCH:
		voice_sxd = SND_fn_lPlaySwitch(res, par, prio, fn_callback, par_callback);
		break;
	case TYPE_THEME_OLD:
	case TYPE_SWITCH_OLD:
	default:
		SND_M_DisplayError(E_uwSndInvalidTypeOfResource, "Unhandled resource type");
		voice_sxd = C_PLAY_FAILED;
		break;
	}

	return associe_snd(pre_voice_snd, voice_sxd, res, prio, valid, FALSE);
}

SndBool SND_CALL SND_fn_bSetParamSnd(SND_tdxHandle voie,SoundParam* par)
{
	SndBool ret;

	ret = (*a_fnFunc[((voice_description*)voie)->res.pstPtr->eType].pfnSetParam)(((voice_description*)voie)->voice_sxd,par);

	if (ret == FALSE)
		desassocie_snd(voie);

	return ret;
}

SndBool SND_fn_bTestIsPlayingSnd(SND_tdxHandle voie)
{
	SndBool ret;

	ret = (*a_fnFunc[((voice_description*)voie)->res.pstPtr->eType].pfnTestIsPlaying)(((voice_description*)voie)->voice_sxd);

	if (ret==FALSE)
		desassocie_snd(voie);

	return ret;
}

void SND_CALL SND_fn_vStopSnd(SND_tdxHandle voie)
{

	if (!((voice_description*)voie)->bFree)
		(*a_fnFunc[((voice_description*)voie)->res.pstPtr->eType].pfnStop)(((voice_description*)voie)->voice_sxd);

	desassocie_snd(voie);
}

void SND_CALL SND_fn_vPauseSnd(SND_tdxHandle voie)
{

	(*a_fnFunc[((voice_description*)voie)->res.pstPtr->eType].pfnPause)(((voice_description*)voie)->voice_sxd);
}

void SND_CALL SND_fn_vResumeSnd(SND_tdxHandle voie)
{

	(*a_fnFunc[((voice_description*)voie)->res.pstPtr->eType].pfnResume)(((voice_description*)voie)->voice_sxd);
}

void __cdecl SND_fn_vPauseAllSnd(void)
{
    voice_description *voie;
    int i;

    for (i = 0, voie = &voice_snd[0]; i < NB_VOICE_MAX; i++, voie++)
    {
        if (voie->bValid && !voie->bFree && !voie->lPauseInstance)
        {
            voie->lPauseInstance = g_lCurrentGlobalPauseInstance;

            if (voie->bTransition)
                SND_fn_vPauseTransitionSnd((SND_tdxHandle)voie);
            else
                SND_fn_vPauseSnd((SND_tdxHandle)voie);
        }
    }

    g_lCurrentGlobalPauseInstance++;
}

void __cdecl SND_fn_vResumeAllSnd(void)
{
    voice_description *voie;
    int i;

    g_lCurrentGlobalPauseInstance--;

    for (i = 0, voie = &voice_snd[0]; i < NB_VOICE_MAX; i++, voie++)
    {
        if (voie->bValid && !voie->bFree &&
            (voie->lPauseInstance <= g_lCurrentGlobalPauseInstance))
        {
            voie->lPauseInstance = 0;

            if (voie->bTransition)
                SND_fn_vResumeTransitionSnd((SND_tdxHandle)voie);
            else
                SND_fn_vResumeSnd((SND_tdxHandle)voie);
        }
    }
}

void __cdecl SND_fn_vSetStereoSnd(SndBool active)
{
    if (SND_PC_fn_bIsWavOn())
        SND_fn_vSetStereoSxd(active);
}

/* 0x00458180 */
SndBool __cdecl SND_fn_bGetStereoSnd(void)
{
    return SND_PC_fn_bIsWavOn() ? SND_fn_bGetStereoSxd() : FALSE;
}

/* 0x00458190 */
SndBool __cdecl SND_fn_bIsMusicPlayingSnd(void)
{
    return SND_fn_bAnyPlayingTheme();
}

void __cdecl SND_fn_vDesInitSnd(void)
{
    SND_fn_vDesInitTheme();
    SND_fn_vDesInitSeq();
    if (g_iInitSxd == C_INIT_OK)
    SND_fn_vDesInitSxd();
}

/* 0x004581E0 */
void __cdecl SND_fn_vSetEffectSnd(long id)
{
    if (SND_PC_fn_bIsWavOn())
        SND_fn_vSetEffectSxd(id);
}

SND_tdxHandle __cdecl SND_fn_lCreateMicroSnd(MicroParam *par)
{
    return SND_PC_fn_bIsWavOn() ? SND_fn_lCreateMicroSxd(par) : 0;
}

/* 0x00458200 */
void SND_fn_vDestroyMicroSnd(SND_tdxHandle sndId)
{
	if (SND_PC_fn_bIsWavOn())
		SND_fn_vDestroyMicroSxd(sndId);
}

/* 0x00458210 */
void __cdecl SND_fn_vSetMicroParamSnd(SND_tdxHandle sndId, MicroParam *par)
{
    if (SND_PC_fn_bIsWavOn())
        SND_fn_vSetMicroParamSxd(sndId, par);
}

SND_tdxHandle SND_fn_lPlayTransitionSnd(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam* par)
{
    SND_tdxHandle voice_sxd;
    SND_tdxHandle pre_voice_snd;

    if ((pre_voice_snd=pre_associe_snd())==C_PLAY_FAILED)
		return C_PLAY_FAILED;

	switch (FirstRes.pstPtr->eType)
	{
	/* 0x00455280 */
	case TYPE_SAMPLE:
        if (SND_fn_bIsSampleOn(FirstRes.pstPtr->uRes.stSample.eZip))
            voice_sxd=SND_fn_lPlayTransitionExSxd(FirstRes,NextRes,transition_callback,param_callback,par);
        else
            voice_sxd=C_PLAY_FAILED;
		break;
	case TYPE_MIDI:
        voice_sxd=C_PLAY_FAILED;
		break;
	default:
        SND_M_DisplayError(E_uwSndInvalidTypeOfResource,"");
        voice_sxd=C_PLAY_FAILED;
		break;
	}

    return associe_snd(pre_voice_snd,voice_sxd,FirstRes,0,NULL,TRUE);
}

SndBool SND_fn_bSetParamTransitionSnd(SND_tdxHandle voice,SoundParam *par)
{
    SndBool ret;

    switch (((voice_description*)voice)->res.pstPtr->eType)
	{
	/* 0x004582C0 */
	case TYPE_SAMPLE:
        ret=SND_fn_bSetParamTransitionSxd(((voice_description*)voice)->voice_sxd,par);
		break;
	case TYPE_MIDI:
        ret=FALSE;
		break;
	default:
        SND_M_DisplayError(E_uwSndInvalidTypeOfResource,"");
        ret=FALSE;
		break;
	}

    if (ret==FALSE)
		desassocie_snd(voice);

    return ret;
}

SndBool SND_fn_bSetNextTransitionSnd(SND_tdxHandle voice,tduRefRes new_res)
{
    SndBool ret;

    /* 0x00458320 */
    switch (((voice_description*)voice)->res.pstPtr->eType)
	{
	case TYPE_SAMPLE:
        ret=SND_fn_bSetNextTransitionSxd(((voice_description*)voice)->voice_sxd,new_res);
		break;
	case TYPE_MIDI:
        ret=FALSE;
		break;
	default:
        SND_M_DisplayError(E_uwSndInvalidTypeOfResource,"");
        ret=FALSE;
		break;
	}

	((voice_description*)voice)->res.pstPtr=new_res.pstPtr;

    return ret;
}

SndBool SND_fn_bDoTransitionWithFadeSnd(SND_tdxHandle voice,tduRefRes new_res)
{
    SndBool ret;

    switch (((voice_description*)voice)->res.pstPtr->eType)
	{
	/* 0x00458370 */
	case TYPE_SAMPLE:
        ret=SND_fn_bDoTransitionWithFadeSxd(((voice_description*)voice)->voice_sxd,new_res);
		break;
	case TYPE_MIDI:
        ret=FALSE;
		break;
	default:
        SND_M_DisplayError(E_uwSndInvalidTypeOfResource,"");
        ret=FALSE;
		break;
	}

	((voice_description*)voice)->res.pstPtr=new_res.pstPtr;
    return ret;
}

/* 0x004583C0 */
SndBool SND_fn_bDoTransitionWithFadeSnd2(SND_tdxHandle voice,tduRefRes new_res,SndReal rDuration)
{
    SndBool ret;

    switch (((voice_description*)voice)->res.pstPtr->eType)
    {
    case TYPE_SAMPLE:
        ret=SND_fn_bDoTransitionWithFadeSxd2(((voice_description*)voice)->voice_sxd,new_res,rDuration);
        break;
    case TYPE_MIDI:
        ret=FALSE;
        break;
    default:
        SND_M_DisplayError(E_uwSndInvalidTypeOfResource,"");
        ret=FALSE;
        break;
    }

    return ret;
}

void __cdecl SND_fn_vStopTransitionSnd(SND_tdxHandle voice)
{
    if (!((voice_description*)voice)->bFree)
    {
        switch (((voice_description*)voice)->res.pstPtr->eType)
        {
            case TYPE_SAMPLE:
                SND_fn_vStopTransitionSxd(((voice_description*)voice)->voice_sxd);
                break;
            case TYPE_MIDI:
                break;
            default:
                SND_M_DisplayError(E_uwSndInvalidTypeOfResource, "");
                break;
        }
    }
    desassocie_snd(voice);
    return;
}

void __cdecl SND_fn_vResumeTransitionSnd(SND_tdxHandle voice)
{
    switch (((voice_description*)voice)->res.pstPtr->eType)
    {

        case TYPE_SAMPLE:
            SND_fn_vResumeTransitionSxd(((voice_description*)voice)->voice_sxd);
            break;
        case TYPE_MIDI:
            break;
        default:
            SND_M_DisplayError(E_uwSndInvalidTypeOfResource, "");
            break;
    }
}

void __cdecl SND_fn_vPauseTransitionSnd(SND_tdxHandle voice)
{
    switch (((voice_description*)voice)->res.pstPtr->eType)
    {

        case TYPE_SAMPLE:
            SND_fn_vPauseTransitionSxd(((voice_description*)voice)->voice_sxd);
            break;
        case TYPE_MIDI:
            break;
        default:
            SND_M_DisplayError(E_uwSndInvalidTypeOfResource, "");
            break;
    }
}

void __cdecl SND_fn_vReleaseDriverSnd(void)
{
    if (SND_PC_fn_bIsWavOn())
        SND_fn_vReleaseDriverSxd();
}

void __cdecl SND_fn_vRestoreDriverSnd(void)
{
    if (SND_PC_fn_bIsWavOn())
        SND_fn_vRestoreDriverSxd();
}

SndReal SND_CALL SND_fn_rGetPosSnd(SND_tdxHandle voie)
{
	if (((voice_description*)voie)->bValid)
		return (*a_fnFunc[((voice_description*)voie)->res.pstPtr->eType].pfnGetPos)(((voice_description*)voie)->voice_sxd);
	else
		return SND_C_POS_ENDED;
}

/* 0x00458520 */
void __cdecl SND_fn_vSynchroSnd(void)
{
    if (SND_PC_fn_bIsWavOn())
        SND_fn_vSynchroSxd();
}

tduRefRes SND_fn_tduGetLowestResourceSnd(tduRefRes uHighRes, SoundParam *par, SndBool eval)
{
	if (uHighRes.pstPtr==SND_C_RES_FANTOME_PTR) return uHighRes;

	switch (uHighRes.pstPtr->eType)
	{
	case TYPE_SAMPLE:
	case TYPE_MIDI:
	case TYPE_CDAUDIO:
	case TYPE_SEQUENCE:
	case TYPE_THEME:
		return uHighRes;
	case TYPE_RANDOM:
		return SND_fn_tduGetLowestResourceRandom(uHighRes,par,eval);
	case TYPE_SWITCH:
		return SND_fn_tduGetLowestResourceSwitch(uHighRes,par,eval);
	case TYPE_SPLIT:
	case TYPE_INVALID:
	default:
		SND_M_DisplayError(E_uwSndInvalidTypeOfResource,"");
		return SND_RES_FANTOME;
	}
}

/* 0x00455CE0 */
static void __stdcall SND_PC_fn_vNopStd4(SND_tdxHandle a)
{
    (void)a;
}

static td_st_Func a_fnFunc[NB_TYPES_RESOURCES] =
{
      { 0, 0, 0, 0, 0, 0 },

    { SND_fn_vPauseSxd, SND_fn_vResumeSxd, SND_fn_bSetParamSxd, SND_fn_vStopSxd,
      SND_fn_rGetPosSxd, SND_fn_bTestIsPlayingSxd },

    { NULL, NULL, NULL, NULL, NULL, NULL },

    { NULL, NULL, NULL, NULL, NULL, NULL },

    { SND_fn_vPauseSeq, SND_fn_vResumeSeq, SND_fn_bSetParamSeq, SND_fn_vStopSeq,
      SND_fn_rGetPosSeq, SND_fn_bTestIsPlayingSeq },
      { 0, 0, 0, 0, 0, 0 },

    { SND_PC_fn_vNopStd4, SND_PC_fn_vNopStd4, SND_PC_fn_bSetParamSplit,
      SND_PC_fn_vStopSplit, SND_fn_rGetPosTheme, SND_PC_fn_bTestIsPlayingSplit },
      { 0, 0, 0, 0, 0, 0 },

    { SND_fn_vPauseSwitch, SND_fn_vResumeSwitch, SND_fn_bSetParamSwitch,
      SND_fn_vStopSwitch, SND_fn_rGetPosSwitch, SND_fn_bTestIsPlayingSwitch },
      { 0, 0, 0, 0, 0, 0 },

    { SND_fn_vPauseRandom, SND_fn_vResumeRandom, SND_fn_bSetParamRandom,
      SND_fn_vStopRandom, SND_fn_rGetPosRandom, SND_fn_bTestIsPlayingRandom },

    { SND_fn_vPauseTheme, SND_fn_vResumeTheme, SND_fn_bSetParamTheme,
      SND_fn_vStopTheme, SND_fn_rGetPosTheme,
      SND_fn_bTestIsPlayingTheme }
};
