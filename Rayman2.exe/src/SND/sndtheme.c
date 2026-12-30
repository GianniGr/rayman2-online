#include <stddef.h>
#include <string.h>
#include "SND/sndres.h"
#include "SND/sndtheme.h"

typedef struct active_theme_ active_theme;
struct active_theme_{
	SndBool		bActive;
	SndBool		bTransAsked;
	long		lAskedThemeValid;
	SndBool		bTransiting;
	SndBool		pc_bOutro;

	tduRefRes	uCurrentThemeRes;

	hThemePart	hLoopingPart;
	long		lLoopingPartIndice;
	long		lNbLoopLeft;

	long		pc_lNbThemeLoops;
	hThemePart	hCurrentPart;
	long		lCurrentPartIndice;
	SND_tdxHandle		lVoice;
	hThemePart	hNextPart;
	long		lNextPartIndice;
	tduRefRes	uNextRes;
	tduRefRes	uAskedThemeRes;
	tduRefRes	uGoingToThemeRes;
	tdstThemePart	*pTransitingPart;
	SND_td_pfn_vSoundCallback	pfnFctCallback;
	SND_tdxHandle		lParCallback;
	SndBool		*pbValid;

	struct _SoundParam	*pstParam;
	long		lSizeParam;
};

static SndBool		g_bWorkingTheme=FALSE;

#include "SND/sndmem.h"

static active_theme	g_stTheme;

#include "SND/sndplay.h"
void raj_soundparam_theme(active_theme* theme, SoundParam* par);
#include "SNX/errSnd.h"
#include "SND/Specif/PC_Sound3d.h"

#include "SND/sndldbin.h"

/* 0x00459460 */
SndBool	raj_next_part(active_theme *theme)
{
    tduRefRes           uRes;
    tdstBlockResourceMem *pstBlock;
	hThemePart		hPart;
	SndBool			bThemeLoopsDone=FALSE;
	long			lIndicePart;

	if (theme->bTransiting)
	{
		uRes=theme->uGoingToThemeRes;
		theme->bTransiting=FALSE;
		if (uRes.pstPtr==NULL)
		{
			theme->bTransAsked=TRUE;
			return FALSE;
		}
		theme->uCurrentThemeRes=uRes;
		if (theme->pc_bOutro)
		{
			theme->pc_bOutro=FALSE;
			theme->lNextPartIndice=0;
			theme->hNextPart=SNDLST2_M_StaticGetFirstElement(&(uRes.pstPtr->uRes.stTheme));
			theme->uNextRes=theme->hNextPart->uRes;
			return TRUE;
		}
	}

    pstBlock=theme->uCurrentThemeRes.pstPtr;

	if ((theme->hCurrentPart->bLoopEnd) && (theme->lNbLoopLeft))
	{
		theme->lNbLoopLeft--;

		if (theme->hLoopingPart)
		{
			theme->hNextPart=theme->hLoopingPart;
			theme->lNextPartIndice=theme->lLoopingPartIndice;
		}
		else
		{
			theme->hNextPart=SNDLST2_M_StaticGetFirstElement(&(pstBlock->uRes.stTheme));
			theme->lNextPartIndice=0;
		}
		theme->uNextRes=theme->hNextPart->uRes;
	}
	else
	{
		if (!theme->lNbLoopLeft)
			theme->hLoopingPart=NULL;

		theme->lNextPartIndice++;

		if ((unsigned long)theme->lNextPartIndice>=pstBlock->uRes.stTheme.ulNbParts)
		{
			if ((pstBlock->uRes.stTheme.ulNbLoops!=0)
			    && ((unsigned long)++theme->pc_lNbThemeLoops>=pstBlock->uRes.stTheme.ulNbLoops))
				bThemeLoopsDone=TRUE;
			if (bThemeLoopsDone)
			{
				if (pstBlock->uRes.stTheme.pstPartOutro!=NULL)
				{
					theme->pc_bOutro=TRUE;
					theme->bTransiting=TRUE;
					theme->uNextRes=pstBlock->uRes.stTheme.pstPartOutro->uRes;
					theme->uGoingToThemeRes=SND_RES_FANTOME;
				}
				else
				{
					theme->bTransAsked=TRUE;
					return FALSE;
				}
			}
			else
			{
				lIndicePart=pstBlock->uRes.stTheme.ulStartLoop;
				theme->lNextPartIndice=lIndicePart;
				theme->hNextPart=SNDLST2_M_StaticGetFirstElement(&(pstBlock->uRes.stTheme))+lIndicePart;
				theme->uNextRes=theme->hNextPart->uRes;

				hPart=theme->hNextPart;
				lIndicePart=pstBlock->uRes.stTheme.ulStartLoop;
				while (hPart)
				{
					if (hPart->bLoopStart)
					{
						theme->hLoopingPart=hPart;
						theme->lLoopingPartIndice=lIndicePart;
						theme->lNbLoopLeft=theme->hLoopingPart->lNbLoops;
						break;
					}
					hPart=SNDLST2_M_StaticGetPrevElement(hPart);
					lIndicePart--;
					if (lIndicePart<0)
						break;
					if (hPart && hPart->bLoopEnd)
						break;
				}
			}
		}
		else
		{
			theme->hNextPart=SNDLST2_M_StaticGetNextElement(theme->hNextPart);
			theme->uNextRes=theme->hNextPart->uRes;
		}
	}

	if (theme->hNextPart->bLoopStart && !theme->hLoopingPart)
	{
		theme->hLoopingPart=theme->hNextPart;
		theme->lLoopingPartIndice=theme->lNextPartIndice;
		theme->lNbLoopLeft=theme->hLoopingPart->lNbLoops;
	}

	return TRUE;
}

/* 0x004595D0 */
SndBool change_theme(active_theme *theme,tduRefRes new_theme)
{
	long		eTransition;
	tduRefRes	*pNextRes;
	SndBool		bRet=TRUE;

	if (theme->bTransAsked)
		eTransition=TRANSITION_ATENDOFPART;
	else
		eTransition=theme->hCurrentPart->eTransition;

	theme->pc_bOutro=FALSE;
	theme->bTransiting=TRUE;
	theme->bTransAsked=FALSE;
	theme->uGoingToThemeRes=new_theme;

	if (!new_theme.pstPtr->uRes.stTheme.ulNbParts)
	{
		theme->hNextPart=NULL;
		theme->lNextPartIndice=-1;
		theme->uNextRes=SND_RES_FANTOME;
		return FALSE;
	}

	theme->hLoopingPart=NULL;
	theme->lLoopingPartIndice=-1;
	theme->lNbLoopLeft=-1;
	theme->pc_lNbThemeLoops=0;

	theme->lNextPartIndice=0;
	theme->hNextPart=SNDLST2_M_StaticGetFirstElement(&new_theme.pstPtr->uRes.stTheme);
	pNextRes=&theme->hNextPart->uRes;
	if ((eTransition==TRANSITION_OUTRO)
	    && (theme->uCurrentThemeRes.pstPtr->uRes.stTheme.pstPartOutro!=NULL))
	{
		theme->pc_bOutro=TRUE;
		pNextRes=&theme->uCurrentThemeRes.pstPtr->uRes.stTheme.pstPartOutro->uRes;
	}
	theme->uNextRes=*pNextRes;

	if (theme->hNextPart->bLoopStart)
	{
		theme->hLoopingPart=theme->hNextPart;
		theme->lLoopingPartIndice=theme->lNextPartIndice;
		theme->lNbLoopLeft=theme->hLoopingPart->lNbLoops;
	}
	if (eTransition!=TRANSITION_CROSSFADE)
		bRet=FALSE;
	return bRet;
}

/* 0x00459670 */
void start_new_theme(active_theme *theme,tduRefRes theme_res)
{
    tdstTypeThemeMem     *pstThemeRes;
    pstThemeRes=&(theme_res.pstPtr->uRes.stTheme);

    theme->uCurrentThemeRes=theme_res;
    theme->bTransiting=FALSE;
    theme->lAskedThemeValid=0;
    theme->pc_bOutro=FALSE;
    theme->bTransAsked=FALSE;

	if (!theme_res.pstPtr->uRes.stTheme.ulNbParts)
	{
		theme->hCurrentPart=NULL;
        g_bWorkingTheme=FALSE;
        return ;
	}

	theme->hLoopingPart=NULL;
	theme->lLoopingPartIndice=-1;
	theme->lNbLoopLeft=-1;

	theme->pc_lNbThemeLoops=0;
	theme->lCurrentPartIndice=0;
	theme->hCurrentPart=SNDLST2_M_StaticGetFirstElement(&theme_res.pstPtr->uRes.stTheme);
	theme->lNextPartIndice=0;
	theme->hNextPart=theme->hCurrentPart;
	theme->uNextRes=theme->hCurrentPart->uRes;

	if (theme->hCurrentPart->bLoopStart)
	{
		theme->hLoopingPart=theme->hCurrentPart;
		theme->lLoopingPartIndice=theme->lCurrentPartIndice;
		theme->lNbLoopLeft=theme->hLoopingPart->lNbLoops;
	}

    raj_next_part(theme);
}

void SND_CALL fn_Transition(SND_tdxHandle par)
{
	active_theme *theme=(active_theme*)par;
	tduRefRes	NextRes;

	/* 0x004596E0 */
	if (g_bWorkingTheme || !theme->bActive || theme->bTransAsked)
		return;

	theme->lCurrentPartIndice=theme->lNextPartIndice;
	theme->hCurrentPart=theme->hNextPart;

	if (!raj_next_part(theme))
	{

		if (theme->pbValid!=NULL)
			theme->pbValid=FALSE;
		if (theme->pfnFctCallback!=NULL)
			(*(theme->pfnFctCallback))(theme->lParCallback);
	}
	else
	{
		NextRes=SND_fn_tduGetLowestResourceSnd(theme->uNextRes,theme->pstParam,TRUE);
		SND_fn_bSetNextTransitionSnd(theme->lVoice,NextRes);
	}
}

void SND_fn_vInitTheme(void)
{
	active_theme *theme=&g_stTheme;

	theme->pstParam=NULL;
	theme->lSizeParam=0;
	theme->bActive=FALSE;
}

/* 0x00459800 */
void SND_fn_vConvertResDiskToMemTheme(tdstBlockResourceDisk* disk
                                      ,tdstBlockResourceMem *mem
                                      ,void* ptrBegin)
{
    mem->Id=disk->Id;
    mem->eType=disk->eType;
    mem->eStorage=disk->eStorage;
    mem->ucVolume=disk->ucVolume;
    mem->bIsLoaded=TRUE;

    mem->uRes.stTheme.ulStartLoop = disk->uRes.stTheme.ulStartLoop;
    mem->uRes.stTheme.ulNbParts= disk->uRes.stTheme.ulNbParts;
    mem->uRes.stTheme.ulNbLoops = disk->uRes.stTheme.ulNbLoops;
    mem->uRes.stTheme.rFadeDuration = disk->uRes.stTheme.rFadeDuration;
}

/* 0x00459840 */
SndBool SND_fn_bLoadResBinaryTheme(tdstBlockResourceDisk *_pBRDisk,tdstBlockResourceMem *_pBRMem,char *pDataBloc)
{

    tdstThemePart *pPartArray,*pPart;

    int iPos;

    pPartArray=(tdstThemePart *)(pDataBloc + _pBRDisk->ulDataOffset);

    SNDLST2_M_StaticSetFirstElement(&_pBRMem->uRes.stTheme,pPartArray);
    SNDLST2_M_StaticSetNumberOfElements(&_pBRMem->uRes.stTheme, _pBRDisk->uRes.stTheme.ulNbParts);

    SNDLST2_M_StaticForEachElementOf( &_pBRMem->uRes.stTheme, pPart, iPos)
    {
        pPart->uRes.pstPtr=SND_fn_pGetBinRes(pPart->uRes.Id);
    }

    if (_pBRDisk->uRes.stTheme.lOffsetPartOutro != -1)
    {
        _pBRMem->uRes.stTheme.pstPartOutro=(tdstThemePartOutro *)((char *)pPartArray + _pBRDisk->uRes.stTheme.lOffsetPartOutro);
        _pBRMem->uRes.stTheme.pstPartOutro->uRes.pstPtr=SND_fn_pGetBinRes(_pBRMem->uRes.stTheme.pstPartOutro->uRes.Id);
    }
    else
        _pBRMem->uRes.stTheme.pstPartOutro=NULL;

    SND_fn_vConvertResDiskToMemTheme(_pBRDisk,_pBRMem,NULL);
    return TRUE;
}

void raj_soundparam_theme(active_theme* theme,SoundParam* par)
{
	int size;

	if (par)
		size=SND_M_lGetSizeOfSoundParam(par);
	else
		size=0;

	if (size)
	{
		if (size!=theme->lSizeParam)
		{
			if (theme->pstParam)
				theme->pstParam=SND_fn_pvReAllocSndEx(E_ucSndBlockMain,theme->pstParam,size);
			else
				theme->pstParam=SND_fn_pvMallocSndEx(E_ucSndBlockMain,size);
		}
		theme->lSizeParam=size;
		memcpy(theme->pstParam,par,size);
	}
	else
	{
		if (theme->pstParam)
		{
			SND_fn_vFreeSndEx(E_ucSndBlockMain,theme->pstParam);
			theme->pstParam=NULL;
			theme->lSizeParam=0;
		}
	}
}

/* 0x00459950 */
SND_tdxHandle SND_fn_lPlayTheme(long canal,tduRefRes theme_res,SoundParam* par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback,SndBool* valid)
{
	tdstTypeThemeMem   *pstThemeRes;
	SoundParam		*pstSoundPar;
	active_theme		*theme=&g_stTheme;
	tduRefRes		FirstRes,NextRes;
    SoundParam		stSoundPar;

	raj_soundparam_theme(theme,par);

	if (((theme->bActive) && (theme_res.pstPtr==theme->uCurrentThemeRes.pstPtr) && !theme->bTransiting)
	    || (theme->bTransiting && (theme->uGoingToThemeRes.pstPtr!=NULL)))
	{
		return (SND_tdxHandle)theme;
	}

	g_bWorkingTheme=TRUE;

	pstSoundPar=&stSoundPar;
	memcpy(pstSoundPar,par,SND_M_lGetSizeOfSoundParam(par));
	pstThemeRes=&(theme_res.pstPtr->uRes.stTheme);

	if (theme->bActive)
	{/* 0x004599CD */
		if (change_theme(theme,theme_res))
		{
			NextRes=SND_fn_tduGetLowestResourceSnd(theme->uNextRes,theme->pstParam,TRUE);
			if (!g_bFadeOutUsed)
			{
				g_bFadeOutUsed=1;
				SND_fn_bDoTransitionWithFadeSnd2(theme->lVoice,NextRes,g_xFadeOutDuration);
			}
			else
				SND_fn_bDoTransitionWithFadeSnd(theme->lVoice,NextRes);
		}
		else
		{
			NextRes=SND_fn_tduGetLowestResourceSnd(theme->uNextRes,theme->pstParam,TRUE);
			SND_fn_bSetNextTransitionSnd(theme->lVoice,NextRes);
		}
	}
	else
	{
		start_new_theme(theme,theme_res);

		theme->pbValid=valid;
		theme->pfnFctCallback=fn_callback;
		theme->lParCallback=par_callback;

		pstSoundPar->ucVol=(unsigned char)(((long)pstSoundPar->ucVol*theme_res.pstPtr->ucVolume)>>7);
		pstSoundPar->iFlags|=C_SOUNDPARAM_COEF_VOL;

		FirstRes=SND_fn_tduGetLowestResourceSnd(theme->hCurrentPart->uRes,pstSoundPar,TRUE);
		NextRes=SND_fn_tduGetLowestResourceSnd(theme->uNextRes,pstSoundPar,TRUE);

		theme->lVoice=SND_fn_lPlayTransitionSnd(FirstRes,NextRes,fn_Transition,(SND_tdxHandle)theme,pstSoundPar);
	}

	if (!theme->bActive)
	{
		if (theme->lVoice!=C_PLAY_FAILED)
		{
			theme->bActive=TRUE;
			*valid=TRUE;
		}
		else
			*valid=FALSE;
	}

	g_bWorkingTheme=FALSE;

	if (theme->bActive)
		return (SND_tdxHandle)theme;
	else
		return C_PLAY_FAILED;
}

SndBool SND_CALL SND_fn_bSetParamTheme(SND_tdxHandle canal,SoundParam* par)
{
    SoundParam *pstSoundPar;
	active_theme *pTheme;
    SoundParam stSoundPar;

	pTheme=(active_theme*)canal;

	raj_soundparam_theme(pTheme,par);

	pstSoundPar=&stSoundPar;
	memcpy(pstSoundPar,par,SND_M_lGetSizeOfSoundParam(par));

	pstSoundPar->ucVol=(unsigned char)(((long)pstSoundPar->ucVol*pTheme->uCurrentThemeRes.pstPtr->ucVolume)>>7);

    SND_fn_bSetParamTransitionSnd(pTheme->lVoice,pstSoundPar);

    return pTheme->bActive;
}

/* 0x00459BC0 */
SndBool SND_CALL SND_fn_bTestIsPlayingTheme(SND_tdxHandle canal)
{
	active_theme *pTheme;

	pTheme=(active_theme*)canal;

    return pTheme->bActive;
}

SndBool SND_CALL SND_fn_bAnyPlayingTheme(void)
{
	return g_stTheme.bActive;
}

void SND_CALL SND_fn_vStopTheme(SND_tdxHandle canal)
{
	active_theme *pTheme;

	pTheme=(active_theme*)canal;

	g_bWorkingTheme=TRUE;

	if (pTheme->bActive)
		SND_fn_vStopTransitionSnd(pTheme->lVoice);

	if (pTheme->pfnFctCallback)
		(*pTheme->pfnFctCallback)(pTheme->lParCallback);

	pTheme->bActive=FALSE;
	pTheme->bTransiting=FALSE;
	pTheme->uGoingToThemeRes=SND_RES_FANTOME;

	g_bWorkingTheme=FALSE;
}

/* 0x00459C40 */
void SND_CALL SND_fn_vPauseTheme(SND_tdxHandle canal)
{
	active_theme *pTheme;

	pTheme=(active_theme*)canal;

    if (pTheme->bActive)
         SND_fn_vPauseTransitionSnd(pTheme->lVoice);
}

void SND_CALL SND_fn_vResumeTheme(SND_tdxHandle canal)
{
	active_theme *pTheme;

	pTheme=(active_theme*)canal;

    if (pTheme->bActive)
        SND_fn_vResumeTransitionSnd(pTheme->lVoice);
}

#include "SND/sound3D.h"

/* 0x00459C80 */
SndReal SND_CALL SND_fn_rGetPosTheme(SND_tdxHandle voie)
{
        return SND_C_POS_UNKNOWN;
}
