#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "SND/snddef.h"
#include "SND/SND.h"
#include "SND/Specif/PC_Snddll.h"
#include "SNX/errSnd.h"
#include "SND/Specif/PC_Sound3d.h"
#include "SND/snderr.h"
#include "SND/sndres.h"
#include "SND/sndevent.h"
#include "SND/sndhard.h"
#include "SND/sndplay.h"
#include "SND/sndldbin.h"
#include "SND/Specif/PC_Sndldbin.h"
#include "SND/sndmem.h"
#include "SND/sndfile.h"
#include "SND/sndmidi.h"
#include "SND/sndxd.h"
#if defined(RAYMAN2_WIDE_LEVELS)
#include "SND/Specif/WideBnk.h"
#endif /* RAYMAN2_WIDE_LEVELS */

#define SND_fn_bCanFreeDataMPEG()   FALSE
#define SND_fn_bCanFreeDataMidi()   FALSE

int __cdecl fn_bInitBinEvent(SND_tdstBlockEvent *pEvent2);

typedef struct SND_tdstSndBankDescriptorList_
{
    struct SND_PC_tdstBankDescElt_ *hFirstElement;
    struct SND_PC_tdstBankDescElt_ *hLastElement;
    long                            lNumberOfElements;
}
SND_tdstSndBankDescriptorList;

SND_tdstSndBankDescriptorList SND_g_dBankDescriptionList;   /* 0x00514D50 */

typedef struct SND_PC_tdstBankDescElt_
{
    int bLoadedInFirstPass;

    int lId;
    unsigned long ulLevel;
    char szFileName[13];
    long lBNMCheckVersion;
    tdeBankState eState;
    struct _tdstSndBankHead *p_stData;
    void *pDataPrimary;
    void *pDataMPEG;
    void *pDataMidi;
    void *pDataSample;
    void *pDataADPCM;
    struct SND_PC_tdstBankDescElt_ *pNext;
    struct SND_PC_tdstBankDescElt_ *pPrev;
    SND_tdstSndBankDescriptorList  *pvAnchor;
}
SND_PC_tdstBankDescElt;

/* 0x004B74F0 */
static int g_lCurrentSoundLevelBanksNb = 0;
static int g_lTotalSoundLevelBanksNb = 1;

#include "GLI/Specif/PC_Texture.h"

static int SND_PC_g_iBankEndFlag = 1;   /* 0x004A2528 */

/* 0x00453850 */
void __cdecl SND_fn_vSetMusicFadeOut(double dValue)
{
    long lFixed = (long)(dValue * 65536.0);
    g_bFadeOutUsed = 0;
    g_xFadeOutDuration = lFixed;
}

/* 0x00453870 */
void fn_vGetBankFileName(int lBankId, char *szOut, int iMaxChar)
{
    char szBuf[0x100];

    sprintf(szBuf, "bnk_%d.BNM", lBankId);
    strncpy(szOut, szBuf, iMaxChar);
}

/* 0x004538C0 */
SND_PC_tdstBankDescElt *__cdecl fn_pstGetBankDescriptor(long lId)
{
    SND_PC_tdstBankDescElt *pElt;

    pElt = SND_g_dBankDescriptionList.hFirstElement;
    while (pElt != NULL)
    {
        if (pElt->lId == lId)
        {
            return pElt;
        }
        pElt = pElt->pNext;
    }

    return NULL;
}

/* 0x004538E0 */
SND_PC_tdstBankDescElt *fn_pstAddBankDescriptor(int lBankId, int lLevel)
{
    SND_PC_tdstBankDescElt *pElt;

    pElt = (SND_PC_tdstBankDescElt *)SND_fn_pvMallocSnd(sizeof(SND_PC_tdstBankDescElt));
    memset(pElt, 0, sizeof(SND_PC_tdstBankDescElt));
    pElt->pPrev = NULL;
    pElt->pvAnchor = NULL;
    pElt->pNext = NULL;
    pElt->pPrev = SND_g_dBankDescriptionList.hLastElement;
    pElt->pvAnchor = &SND_g_dBankDescriptionList;
    if (SND_g_dBankDescriptionList.hFirstElement == NULL)
        SND_g_dBankDescriptionList.hFirstElement = pElt;
    else
        SND_g_dBankDescriptionList.hLastElement->pNext = pElt;
    SND_g_dBankDescriptionList.lNumberOfElements = SND_g_dBankDescriptionList.lNumberOfElements + 1;
    SND_g_dBankDescriptionList.hLastElement = pElt;
    pElt->lId = lBankId;
    fn_vGetBankFileName(lBankId, pElt->szFileName, 13);
    pElt->eState = BANK_NOT_LOADED;
    pElt->p_stData = NULL;
    pElt->pDataPrimary = NULL;
    pElt->pDataMPEG = NULL;
    pElt->pDataMidi = NULL;
    pElt->pDataSample = NULL;
    if (lLevel == -1)
        pElt->ulLevel = 0xFFFFFFFFUL;
    else
        pElt->ulLevel = 1UL << lLevel;
    return pElt;
}

int __cdecl fn_bLoadDataBankWithoutResolve(SND_PC_tdstBankDescElt *pElt)
{
    tdhSndFile hFile;
    tdstSndBankHead stHead;
#if defined(RAYMAN2_WIDE_LEVELS)
    unsigned char *p_ucRetail;
#else /* RAYMAN2_WIDE_LEVELS */
    unsigned long ulOffset;
    SND_tdstBlockEvent *pEvent;
    tduBlockResource *pRes;
#endif /* RAYMAN2_WIDE_LEVELS */
    char szPath[256];
    unsigned long ulSec0;
    unsigned long ulSzMpeg;
    unsigned long ulSzMidi;
    unsigned long ulSzSample;
    unsigned long ulSzAdpcm;
    unsigned long ulAcc;

    pElt->eState = BANK_LOADING;
    hFile = SND_fn_hResolveAndOpenFile((char *)pElt->szFileName, szPath);
    if (hFile == OPENFILESND_FAILED)
    {
        SND_fn_vDisplayError(10, szPath);
        return 0;
    }
    /* 0x00453990 */
#if defined(RAYMAN2_WIDE_LEVELS)
    /* the primary part is the 32-bit image: read and built at the native layout
       (SND/Specif/WideBnk.c); the head's data offsets are those of the native image */
    p_ucRetail = SND_fn_p_ucWideBankRead(hFile, &stHead, (char *)pElt->szFileName);
    if (p_ucRetail == NULL)
    {
        SND_fn_vCloseFileSnd(hFile);
        SND_fn_vDisplayError(10, szPath);
        return 0;
    }
#else /* RAYMAN2_WIDE_LEVELS */
    SND_fn_dwReadFileSnd(hFile, sizeof(tdstSndBankHead), &stHead);
#endif /* RAYMAN2_WIDE_LEVELS */
    pElt->lBNMCheckVersion = (long)(intptr_t)stHead.stEventList.hFirstElementOpt;
    ulSzMpeg = stHead.ulOffsetMidi - stHead.ulOffsetMPEG;
    ulSzMidi = stHead.ulOffsetSample - stHead.ulOffsetMidi;
    ulSzSample = stHead.ulOffsetADPCM - stHead.ulOffsetSample;
    if ((SND_tdxHandle)stHead.stEventList.hFirstElementOpt == 0x24)
    {
        ulSzAdpcm = 0;
    }
    else
    {
        ulSzAdpcm = stHead.ulOffsetStreaming - stHead.ulOffsetADPCM;
    }
    ulSec0 = stHead.ulOffsetMPEG;
    if (!SND_fn_bCanFreeDataMPEG())
        ulSec0 += ulSzMpeg;
    if (!SND_fn_bCanFreeDataMidi())
        ulSec0 += ulSzMidi;
    if (!SND_fn_bCanFreeDataSample())
        ulSec0 += ulSzSample;
    if (!SND_fn_bCanFreeDataADPCM())
        ulSec0 += ulSzAdpcm;
    pElt->p_stData = (tdstSndBankHead *)SND_fn_pvMallocSnd(ulSec0);
    *pElt->p_stData = stHead;

#if defined(RAYMAN2_WIDE_LEVELS)
    SND_fn_bWideBankConvert(p_ucRetail, pElt->p_stData);
#else /* RAYMAN2_WIDE_LEVELS */
    SND_fn_dwReadFileSnd(hFile, stHead.ulOffsetMPEG - sizeof(tdstSndBankHead), pElt->p_stData + 1);
#endif /* RAYMAN2_WIDE_LEVELS */
    pElt->pDataPrimary = pElt->p_stData + 1;

    ulAcc = stHead.ulOffsetMPEG;
    if (!SND_fn_bCanFreeDataMPEG())
    {
        pElt->pDataMPEG = (char *)pElt->p_stData + ulAcc;
        ulAcc += ulSzMpeg;
    }
    else if (ulSzMpeg != 0)
    {
        pElt->pDataMPEG = SND_fn_pvMallocSnd(ulSzMpeg);
    }
    else
    {
        pElt->pDataMPEG = NULL;
    }
    if (ulSzMpeg != 0)
    {
        SND_fn_dwReadFileSnd(hFile, ulSzMpeg, pElt->pDataMPEG);
    }

    if (!SND_fn_bCanFreeDataMidi())
    {
        pElt->pDataMidi = (unsigned char *)pElt->p_stData + ulAcc;
        ulAcc += ulSzMidi;
    }
    else if (ulSzMidi != 0)
    {
        pElt->pDataMidi = SND_fn_pvMallocSnd(ulSzMidi);
    }
    else
    {
        pElt->pDataMidi = NULL;
    }
    if (ulSzMidi != 0)
    {
        SND_fn_dwReadFileSnd(hFile, ulSzMidi, pElt->pDataMidi);
    }

    if (!SND_fn_bCanFreeDataSample())
    {
        pElt->pDataSample = (unsigned char *)pElt->p_stData + ulAcc;
        ulAcc += ulSzSample;
    }
    else if (ulSzSample != 0)
    {
        pElt->pDataSample = SND_fn_pvMallocSnd(ulSzSample);
    }
    else
    {
        pElt->pDataSample = NULL;
    }
    if (ulSzSample != 0)
    {
        SND_fn_dwReadFileSnd(hFile, ulSzSample, pElt->pDataSample);
    }

    if (!SND_fn_bCanFreeDataADPCM())
    {
        pElt->pDataADPCM = (unsigned char *)pElt->p_stData + ulAcc;
        ulAcc += ulSzAdpcm;
    }
    else if (ulSzAdpcm != 0)
    {
        pElt->pDataADPCM = SND_fn_pvMallocSnd(ulSzAdpcm);
    }
    else
    {
        pElt->pDataADPCM = NULL;
    }
    if (ulSzAdpcm != 0)
    {
        SND_fn_dwReadFileSnd(hFile, ulSzAdpcm, pElt->pDataADPCM);
    }

    SND_fn_vCloseFileSnd(hFile);

#if !defined(RAYMAN2_WIDE_LEVELS)
    /* (the wide read places the anchors as addresses) */
    ulOffset = (unsigned long)SNDLST2_M_StaticGetFirstElement(&pElt->p_stData->stEventList);
    pEvent = (SND_tdstBlockEvent *)((unsigned long)(pElt->p_stData) + ulOffset);
    SNDLST2_M_StaticSetFirstElement(&pElt->p_stData->stEventList, pEvent);

    ulOffset = (unsigned long)SNDLST2_M_StaticGetFirstElement(&pElt->p_stData->stResList);
    pRes = (tduBlockResource *)((unsigned long)(pElt->p_stData) + ulOffset);
    SNDLST2_M_StaticSetFirstElement(&pElt->p_stData->stResList, pRes);
#endif /* RAYMAN2_WIDE_LEVELS */

    pElt->pDataPrimary = pElt->p_stData->stResList.hFirstElementOpt + pElt->p_stData->stResList.lNumberOfElementsOpt;
    return 1;
}

/* 0x00453BF0 */
SndBool __cdecl SND_fn_bEndInitBank(SND_PC_tdstBankDescElt *pElt)
{
    tdstSndBankHead *pBankHead;
    SND_tdstBlockEvent *pEvent2;
	int iPos;
	tduBlockResource        *pRes;
	tdstBlockResourceDisk   stBRDisk;
	int iPos2;
    char *pDataBloc = NULL;
    int iRet;
    int bValid;

    pBankHead = pElt->p_stData;
    iRet = 1;

	SNDLST2_M_StaticForEachElementOf( &pBankHead->stEventList, pEvent2, iPos2)
	{
		fn_bInitBinEvent(pEvent2);
	}

	SNDLST2_M_StaticForEachElementOf( &pElt->p_stData->stResList, pRes, iPos)
	{

		memcpy(&stBRDisk, pRes, sizeof(tdstBlockResourceDisk));

		bValid = TRUE;
		switch (stBRDisk.eType)
		{
		case TYPE_SAMPLE:
			if (stBRDisk.uRes.stSample.bStream)
			{
				pDataBloc = NULL;
			}
			else
			{
				switch (stBRDisk.uRes.stSample.eZip)
				{
				case SAMPLE_PCM:
					pDataBloc = pElt->pDataSample;
					break;
				case SAMPLE_MPEG:
					pDataBloc = pElt->pDataMPEG;
					break;
				case SAMPLE_ADPCM:
					pDataBloc = pElt->pDataADPCM;
					break;
				default:
					SND_fn_vDisplayError(E_uwSndInvalidStaticParamForResource, "");
					break;
				}
			}
			break;
		case TYPE_MIDI:
			pDataBloc = pElt->pDataMidi;
			break;
		case TYPE_CDAUDIO:
		case TYPE_SEQUENCE:
		case TYPE_SWITCH_OLD:
		case TYPE_SPLIT:
		case TYPE_SWITCH:
		case TYPE_RANDOM:
		case TYPE_THEME:
			pDataBloc = pElt->pDataPrimary;
			break;
		default:
			SND_fn_vDisplayError(E_uwSndInvalidTypeOfResource, "");
			bValid = FALSE;
			pRes->stDisk.eType = TYPE_INVALID;
			iRet = FALSE;
			break;
		}

		if (bValid)
		{
			SND_fn_bLoadResBinarySnd(&stBRDisk, &pRes->stMem, pDataBloc);
		}
	}

    if (SND_fn_bCanFreeDataMPEG() && pElt->pDataMPEG != NULL)
    {
        SND_fn_vFreeSnd(pElt->pDataMPEG);
    }
    pElt->pDataMPEG = NULL;
    if (SND_fn_bCanFreeDataMidi() && pElt->pDataMidi != NULL)
    {
        SND_fn_vFreeSnd(pElt->pDataMidi);
    }
    pElt->pDataMidi = NULL;
    if (SND_fn_bCanFreeDataSample() && pElt->pDataSample != NULL)
    {
        SND_fn_vFreeSnd(pElt->pDataSample);
    }
    pElt->pDataSample = NULL;
    if (SND_fn_bCanFreeDataADPCM() && pElt->pDataADPCM != NULL)
    {
        SND_fn_vFreeSnd(pElt->pDataADPCM);
    }
    pElt->pDataADPCM = NULL;
    pElt->pDataPrimary = NULL;
    return iRet;
}

int __cdecl fn_bInitBinEvent(SND_tdstBlockEvent *pEvent2)
{
    switch (pEvent2->eType)
    {
        case EVT_SON_PLAY:
            if (pEvent2->uParams.stPlay.uResource.Id != SND_INVALID_BINID)
                pEvent2->uParams.stPlay.uResource.pstPtr = SND_fn_pGetBinRes(pEvent2->uParams.stPlay.uResource.Id);
            else
                pEvent2->uParams.stPlay.uResource.pstPtr = NULL;
            break;
        case EVT_SON_STOP:
            if (pEvent2->uParams.stStop.uEvt.Id != SND_INVALID_BINID)
                pEvent2->uParams.stStop.uEvt.pstPtr = SND_fn_pGetBinEvent(pEvent2->uParams.stStop.uEvt.Id);
            else
                pEvent2->uParams.stStop.uEvt.pstPtr = NULL;
            break;
        case EVT_SON_STOP_ALL:
        case EVT_SON_EFFET:
        case EVT_SON_CHANGE_VOLUME:
            return 1;
        case EVT_SON_STOP_N_GO:
        case EVT_SON_STOP_N_GO_CROSSFADE:
            if (pEvent2->uParams.stStopNGo.uEvtStop.Id != SND_INVALID_BINID)
                pEvent2->uParams.stStopNGo.uEvtStop.pstPtr = SND_fn_pGetBinEvent(pEvent2->uParams.stStopNGo.uEvtStop.Id);
            else
                pEvent2->uParams.stStopNGo.uEvtStop.pstPtr = NULL;
            if (pEvent2->uParams.stStopNGo.uEvtGo.Id != SND_INVALID_BINID)
                pEvent2->uParams.stStopNGo.uEvtGo.pstPtr = SND_fn_pGetBinEvent(pEvent2->uParams.stStopNGo.uEvtGo.Id);
            else
                pEvent2->uParams.stStopNGo.uEvtGo.pstPtr = NULL;
            break;
        case EVT_SON_PITCH:
        case EVT_SON_VOLUME:
        case EVT_SON_PAN:
            if (pEvent2->uParams.stExtraParam.uResource.Id != SND_INVALID_BINID)
                pEvent2->uParams.stExtraParam.uResource.pstPtr = SND_fn_pGetBinRes(pEvent2->uParams.stExtraParam.uResource.Id);
            else
                pEvent2->uParams.stExtraParam.uResource.pstPtr = NULL;
            break;
        case EVT_SON_EXTRA:
            if (pEvent2->uParams.stExtraAll.uResource.Id != SND_INVALID_BINID)
                pEvent2->uParams.stExtraAll.uResource.pstPtr = SND_fn_pGetBinRes(pEvent2->uParams.stExtraAll.uResource.Id);
            else
                pEvent2->uParams.stExtraAll.uResource.pstPtr = NULL;
            break;
        default:
            SND_M_DisplayError(E_uwSndInvalidTypeOfEvent, "");
            return 0;
    }
    return 1;
}

void SND_CALL SND_fn_vInitBankSnd(char *czPathName)
{
    SND_g_dBankDescriptionList.hFirstElement = NULL;
    SND_g_dBankDescriptionList.hLastElement = NULL;
    SND_g_dBankDescriptionList.lNumberOfElements = 0;
}

void SND_CALL SND_fn_vDesInitBankSnd(void)
{
    SND_PC_tdstBankDescElt *pElt;
    SND_PC_tdstBankDescElt *pNext;

    for (pElt = SND_g_dBankDescriptionList.hFirstElement, pNext = (pElt != NULL) ? pElt->pNext : NULL;
         pElt != NULL;
         pElt = pNext, pNext = (pNext != NULL) ? pNext->pNext : NULL)
    {
        SND_fn_bUnLoadBinaryBank(pElt->lId);
    }
}

SND_tdstBlockEvent *SND_CALL SND_fn_pGetBinEvent(unsigned long _ulBinId)
{
    unsigned long ulEventPos;
    tdstSndBankHead *pBank;
    SND_tdstBlockEvent *pEvent;
    SND_PC_tdstBankDescElt *pBankdesc;
    int i;

    if (_ulBinId == SND_INVALID_BINID)
        return NULL;

    ulEventPos = _ulBinId & 0xFFFF;

    pBankdesc = fn_pstGetBankDescriptor(_ulBinId >> 16);
    if (pBankdesc != NULL)
    {
        pBank = pBankdesc->p_stData;
        if ((long)ulEventPos < SNDLST2_M_StaticGetNumberOfElements(&pBank->stEventList))
        {
            SNDLST2_M_StaticGetElementNumber(&pBank->stEventList, pEvent, (long)ulEventPos, i);
            return(pEvent);
        }
    }
    return NULL;
}

tdstBlockResourceMem *SND_CALL SND_fn_pGetBinRes(unsigned long _ulBinId)
{
    unsigned long ulResPos;
    tdstSndBankHead *pBank;
    tduBlockResource *pRes;
    SND_PC_tdstBankDescElt *pBankdesc;
    int i;

    if (_ulBinId == SND_INVALID_BINID)
        return NULL;

    ulResPos = _ulBinId&0xFFFF;

    pBankdesc = fn_pstGetBankDescriptor(_ulBinId>>16);
    if (pBankdesc != NULL)
    {
        /* 0x453FB0 */
        pBank=pBankdesc->p_stData;
        if ((long)ulResPos < SNDLST2_M_StaticGetNumberOfElements(&pBank->stResList))
        {
            SNDLST2_M_StaticGetElementNumber(&pBank->stResList, pRes, (long)ulResPos, i);
            return(&pRes->stMem);
        }
    }
    return NULL;
}

SndBool SND_CALL SND_fn_bStartLoadBanks(void)
{
	return SND_fn_bStartLoadBanks2(BANK_ALL_LEVEL);
}

SndBool SND_CALL SND_fn_bStartLoadBanks2(int level)
{
    SND_PC_tdstBankDescElt *pElt;

    g_lCurrentSoundLevelBanksNb = 10;
    g_lTotalSoundLevelBanksNb = 0;
    for (pElt = SND_g_dBankDescriptionList.hFirstElement; pElt != NULL; pElt = pElt->pNext)
    {
        if (level == BANK_ALL_LEVEL)
            pElt->ulLevel = 0;
        else
            pElt->ulLevel = pElt->ulLevel & ~(1 << level);
        if ((pElt->ulLevel == 0) && (pElt->bLoadedInFirstPass == 0))
        {
            pElt->eState = BANK_WAITING;
        }
    }
    return 1;
}

SndBool SND_CALL SND_fn_bInitBank(int _iBankNum)
{
	return SND_fn_bInitBank2(_iBankNum, BANK_ALL_LEVEL);
}

SndBool SND_CALL SND_fn_bInitBank2(int _iBankNum, int level)
{
    SND_PC_tdstBankDescElt *pElt;
    int iState;

    g_lTotalSoundLevelBanksNb = g_lTotalSoundLevelBanksNb + 1;
    pElt = fn_pstGetBankDescriptor(_iBankNum);
    if (pElt == NULL)
    {
        pElt = fn_pstAddBankDescriptor(_iBankNum, level);
    }
    else if (level == BANK_ALL_LEVEL)
    {
        pElt->ulLevel = 0xFFFFFFFFUL;
    }
    else
    {
        pElt->ulLevel = pElt->ulLevel & (1 << level);
    }
    (void)iState;
    switch (pElt->eState)
    {
    case BANK_NOT_LOADED:
        pElt->eState = BANK_TO_BE_LOADED;
        break;
    case BANK_LOADED:
    case BANK_WAITING:
        pElt->eState = BANK_LOADED;
        break;
    }
    return 1;
}

SndBool SND_CALL SND_fn_bEndLoadBanks(void)
{
    SND_PC_tdstBankDescElt *pNext;
    SND_PC_tdstBankDescElt *pCur;
    int lStep;

    long lProgressSum = 0;
    for (pCur = SND_g_dBankDescriptionList.hFirstElement, pNext = (pCur != NULL) ? pCur->pNext : NULL;
         pCur != NULL;
         pCur = pNext, pNext = (pNext != NULL) ? pNext->pNext : NULL)
    {
        switch (pCur->eState)
        {
        case BANK_LOADED:
            lStep = g_lCurrentSoundLevelBanksNb / g_lTotalSoundLevelBanksNb;
            VIG_fn_vAddToProgressBar(lStep);
            lProgressSum += lStep;
            g_lCurrentSoundLevelBanksNb = g_lCurrentSoundLevelBanksNb + (10 - lStep * g_lTotalSoundLevelBanksNb);
            break;
        case BANK_WAITING:
            SND_fn_bUnLoadBinaryBank(pCur->lId);
            break;
        case BANK_TO_BE_LOADED:
            lStep = fn_bLoadDataBankWithoutResolve(pCur);
            if (lStep == 0)
            {
                SND_fn_bUnLoadBinaryBank(pCur->lId);
            }
            else
            {
                pCur->eState = BANK_LOADING;
            }
            if (SND_PC_g_iBankEndFlag != 0)
            {
                pCur->bLoadedInFirstPass = 1;
            }
            else
            {
                lStep = g_lCurrentSoundLevelBanksNb / g_lTotalSoundLevelBanksNb;
                VIG_fn_vAddToProgressBar(lStep);
                lProgressSum += lStep;
                g_lCurrentSoundLevelBanksNb = g_lCurrentSoundLevelBanksNb + (10 - lStep * g_lTotalSoundLevelBanksNb);
            }
            break;
        }
    }
    SND_PC_g_iBankEndFlag = 0;
    for (pNext = SND_g_dBankDescriptionList.hFirstElement; pNext != NULL; pNext = pNext->pNext)
    {
        switch (pNext->eState)
        {
        case BANK_LOADED:
            break;
        case BANK_LOADING:
            SND_fn_bEndInitBank(pNext);
            pNext->eState = BANK_LOADED;
            break;
        }
    }
    return 1;
}

SndBool SND_CALL SND_fn_bUnLoadBinaryBank(int _iBankNum)
{
    SND_PC_tdstBankDescElt *pElt;
    tduBlockResource *pRes;
    int iPos;

    pElt = fn_pstGetBankDescriptor(_iBankNum);
    if (pElt == NULL)
        return 0;

    if (pElt->p_stData != NULL)
    {
        SNDLST2_M_StaticForEachElementOf( &pElt->p_stData->stResList, pRes, iPos)
        {
            SND_fn_vStopBeforeUnLoadResSnd(&pRes->stMem);
        }
        SNDLST2_M_StaticForEachElementOf( &pElt->p_stData->stResList, pRes, iPos)
        {
            SND_fn_vUnLoadResSnd(&pRes->stMem);
        }
        SND_fn_vFreeSnd(pElt->p_stData);
    }

    if (pElt->pNext != NULL)
        pElt->pNext->pPrev = pElt->pPrev;
    if (pElt->pPrev != NULL)
        pElt->pPrev->pNext = pElt->pNext;

    if (pElt->pvAnchor != NULL)
    {
        pElt->pvAnchor->lNumberOfElements--;
        if (pElt->pvAnchor->hFirstElement == pElt)
            pElt->pvAnchor->hFirstElement = pElt->pNext;
        if (pElt->pvAnchor->hLastElement == pElt)
            pElt->pvAnchor->hLastElement = pElt->pPrev;
    }

    pElt->pNext = NULL;
    pElt->pPrev = NULL;
    pElt->pvAnchor = NULL;
    SND_fn_vFreeSnd(pElt);
    return 1;
}

