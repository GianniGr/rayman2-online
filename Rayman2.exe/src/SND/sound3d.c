#include <stddef.h>
#include <string.h>

#include "SND/SND.h"
#include "SND/Specif/PC_Sound3d.h"
#include "SND/Specif/PC_SndThrd.h"
#include "SND/Specif/PC_Drivers.h"
#include "SNX/errSnd.h"

static char SND_C_szSound3DSrcFile[] = "..\\..\\..\\src\\sound3d.c";   /* 0x004A24E0 */

#include "SND/snderr.h"
#include "SND/sndres.h"

#include "SND/sndevent.h"
#include "SND/sndhard.h"
#include "SND/sound3D.h"

#include "SND/sndreal.h"
#include "SND/sndplay.h"
#include "SND/sndspace.h"
#include "SND/sndldbin.h"
#include "FIL/Specif/PC_Ini.h"
#include "SND/sndfile.h"
#include "ERM/CpaError.h"
#include "MMG/CpaMmg.h"
#include <stdio.h>
#include "SND/sndxd.h"
#include "SND/sndmem.h"

/* 0x004B749C */
typedef SndReal (*SND_PC_td_pfn_rRetSoundCoordKey)(long key,SND_tdxHandle obj);
typedef SndBool (*SND_PC_td_pfn_bRetSoundActiveKey)(long key,SND_tdxHandle obj);
typedef struct SND_PC_tdstAllRetObjectSoundKey_ SND_PC_tdstAllRetObjectSoundKey;
struct SND_PC_tdstAllRetObjectSoundKey_ {
	SND_PC_td_pfn_rRetSoundCoordKey	X,Y,Z,VX,VY,VZ;
	SND_PC_td_pfn_bRetSoundActiveKey	Active;
	long				bAbsolute;
};

/* 0x00453370 */
typedef struct tdstVolumeLine_ *ptdstVolumeLine;

SNDLST2_M_DynamicUseListOf(ptdstVolumeLine);

typedef struct tdstVolumeLine_{
        long lVol;
        long pc_lUnused;
        SNDLST2_M_DynamicElementDeclaration(ptdstVolumeLine)
}tdstVolumeLine;

typedef struct LISTE_tdstVolumeLine_{
        SNDLST2_M_DynamicAnchorDeclaration(ptdstVolumeLine) pList;
}LISTE_tdstVolumeLine;

static int g_iNbActiveMicros=0;

static LISTE_tdstVolumeLine g_VolumeLines;   /* 0x004B7480 */
static int nb_volume_lines=0;   /* 0x004B74AC */

typedef struct tdstVolumeChanged_ *ptdstVolumeChanged;

SNDLST2_M_DynamicUseListOf(ptdstVolumeChanged);

typedef struct tdstVolumeChanged_{
        long lVolume;
		SND_tdxHandle lIndice;
        SNDLST2_M_DynamicElementDeclaration(ptdstVolumeChanged)
}tdstVolumeChanged;

static int nb_object_type=0;   /* 0x004B74B0 */

typedef struct {
        tdstAllRetObjectSound       pfnRetObjectSound;
        SND_PC_tdstAllRetObjectSoundKey pc_stRetObjectSoundKey;
        tdstVolumeLine*             pstVolumeLine;
		td_pfn_vCopyString          pfnInfoObject;
        td_pfn_bRetRollOffFactor    pfnRollOff;
        SND_tdstBlockEvent*         pstLastEvent;
        long                        lVolume;
        SNDLST2_M_DynamicAnchorDeclaration(ptdstVolumeChanged)  pListVolumeChanged;
} tdstTypeObjectInfos;

static tdstTypeObjectInfos *g_d_pstTypeObjectSoundInfos;   /* 0x004B749C */

static tdstAllRetMicroSound g_st_pfnRetMicroSound={NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL};   /* 0x004B74B8 */

static SndBool g_bInitDoneSound=FALSE;   /* 0x004B74EC */

SndReal fn_rRetObjectSoundSndRealDefault(SND_tdxHandle indice);
static unsigned char fn_ucRetObjectSoundREVERBDefault(SND_tdxHandle indice);
void fn_vRetObjectSoundExtraCoefDefault(SND_tdxHandle indice,SND_tduRefEvt evt,SndReal* pitch,SndReal* pan,SndReal* vol);
long fn_lRetObjectSoundSwitchDefault(SND_tdxHandle indice,long type_switch);
SndBool fn_bRetObjectSoundMicroLinkDefault(SND_tdxHandle indice,SND_tdxHandle micro);
void fn_vRetObjectSoundVectorIDefault(SND_tdxHandle indice,SndVector* axis);
void fn_vRetObjectSoundVectorJDefault(SND_tdxHandle indice,SndVector* axis);
void fn_vRetObjectSoundVectorKDefault(SND_tdxHandle indice,SndVector* axis);
SndReal fn_rRetChannelSoundSndReal0Default(long indice,SND_tdxHandle key);
SndBool fn_bRetChannelSoundActiveDefault(long indice,SND_tdxHandle key);

/* 0x004A2438 */
unsigned long g_bFadeOutUsed = 1;
/* 0x004B74A4 */
long g_xFadeOutDuration = 0;

/* 0x004A2480 */
static tdstAllRetObjectSound g_astTypeObjectSoundInfosDefault={
	fn_rRetObjectSoundSndRealDefault,
	fn_rRetObjectSoundSndRealDefault,
	fn_rRetObjectSoundSndRealDefault,
	fn_rRetObjectSoundSndRealDefault,
	fn_rRetObjectSoundSndRealDefault,
	fn_rRetObjectSoundSndRealDefault,
	fn_ucRetObjectSoundREVERBDefault,
	fn_vRetObjectSoundExtraCoefDefault,
	fn_lRetObjectSoundSwitchDefault,
	fn_bRetObjectSoundMicroLinkDefault,
	fn_vRetObjectSoundVectorIDefault,
	fn_vRetObjectSoundVectorJDefault,
	fn_vRetObjectSoundVectorKDefault
};

static SND_PC_tdstAllRetObjectSoundKey SND_PC_g_stRetObjectSoundKeyDefault =   /* 0x004A24B8 */
{
	fn_rRetChannelSoundSndReal0Default,
	fn_rRetChannelSoundSndReal0Default,
	fn_rRetChannelSoundSndReal0Default,
	fn_rRetChannelSoundSndReal0Default,
	fn_rRetChannelSoundSndReal0Default,
	fn_rRetChannelSoundSndReal0Default,
	fn_bRetChannelSoundActiveDefault,
	1
};

static long HandleCallback=1;   /* 0x004A24D8 */

static SndBool g_bDopplerActive=TRUE;   /* 0x004A24DC */
/* 0x459C90 */
typedef struct ASSOCIATION_DESCRIPTION_ *pASSOCIATION_DESCRIPTION;

SNDLST2_M_DynamicUseListOf(pASSOCIATION_DESCRIPTION);

typedef struct ASSOCIATION_DESCRIPTION_{
                long                    pc_lKeyActive;
                long                    pc_lKey;
                SND_tdxHandle                    indice;
                long                    type;
                SND_tduRefEvt			evt;
                long                    prio;
                SND_tdxHandle                    voice;
                tduRefRes               res_hi;
				SndBool                 bValid;
                SndReal                 rDeTune;
                long                    lHandle;
				RollOffParam            stRollOff;
                SNDLST2_M_DynamicElementDeclaration(pASSOCIATION_DESCRIPTION)
} ASSOCIATION_DESCRIPTION;

typedef struct LISTE_ASSOCIATION_{
                SNDLST2_M_DynamicAnchorDeclaration(pASSOCIATION_DESCRIPTION) pList;
} LISTE_ASSOCIATION;

#define NB_ASSOCIATION_MAX 65

static LISTE_ASSOCIATION association;   /* 0x004B7470 */

pASSOCIATION_DESCRIPTION __cdecl get_association(SND_tdxHandle indice,long type,void* evt);
void __cdecl erase_association(pASSOCIATION_DESCRIPTION asso);
ASSOCIATION_DESCRIPTION* __cdecl pre_associe_sound(void);

void __cdecl associe_sound(pASSOCIATION_DESCRIPTION asso, long lPcExtra,
                           SND_tdxHandle indice, long type, long prio, SND_tdxHandle voice,
                           SND_tduRefEvt evt, tduRefRes res_hi, SndReal rDeTune, long lHandle);

void __cdecl stop_son_all(void);

void __cdecl stop_son_type_all(long type);

#include "SND/sndrnd.h"

typedef struct MICRO_DESCRIPTION_ *pMICRO_DESCRIPTION;

SNDLST2_M_DynamicUseListOf(pMICRO_DESCRIPTION);

typedef struct MICRO_DESCRIPTION_{
        SND_tdxHandle    sndId;
        SNDLST2_M_DynamicElementDeclaration(pMICRO_DESCRIPTION)
}MICRO_DESCRIPTION;

typedef struct LISTE_MICRO_{
        SNDLST2_M_DynamicAnchorDeclaration(pMICRO_DESCRIPTION) pList;
}LISTE_MICRO;

static LISTE_MICRO micros_sound;   /* 0x004B7490 */

#include "SND/sndseq.h"
#include "SND/sndswtch.h"
#include "SND/sndrndom.h"
#include "SND/sndtheme.h"

/* 0x00457A10 */
SndReal fn_rRetMicroSoundSndReal1Default(SND_tdxHandle indice);

/* 0x00457DE0 */
void init_micro_fct(void);

void init_object_type(void);

void init_association(void);

/* 0x004577A0 */
SndBool SND_fn_bInitDataLoadSnd(const char *_szFileTitle)
{
    return 1;
}

/* 0x00403290 */
void __cdecl SND_PrintUsedStaticMemory(void)
{
}
#define SND_M_g_astTypeObjectSoundInfosDefault (&g_astTypeObjectSoundInfosDefault)

/* 0x00403290 */
void __cdecl check_micro_fct(void)
{
}

/* 0x00457E40 */
SndReal fn_rRetMicroSoundSndReal0Default(SND_tdxHandle indice);
long fn_lRetMicroSoundFILTREDefault(SND_tdxHandle indice);

void __cdecl SND_fn_vUnLoadResTheme(tdstBlockResourceMem *mem)
{
    (void)mem;
}

SndReal fn_rRetMicroSoundSndReal0Default(SND_tdxHandle indice)
{
    (void)indice;
    return 0;
}

long fn_lRetMicroSoundFILTREDefault(SND_tdxHandle indice)
{
    (void)indice;
    return 0;
}

void SND_CALL SND_fn_vDesInitErrorSnd(void)
{
}


void __cdecl SND_fn_vDesInitTheme(void)
{
}


/* 0x004A3BA8 */
static unsigned char fn_ucRetObjectSoundREVERBDefault(SND_tdxHandle indice)
{
    (void)indice;
    return NO_REVERB;
}

void SND_CALL SND_fn_vInitErrorSnd(SND_tdstInitStruct *pInitStruct);

void __cdecl fnSetLastEventForSoundObjectType(long type,SND_tdstBlockEvent* evt)
{
        if (type<nb_object_type && type>=0)
                g_d_pstTypeObjectSoundInfos[type].pstLastEvent=evt;
}

/* 0x00451790 */
SND_tdstBlockEvent* __cdecl SND_fn_pstGetLastEventForObjectTypeSound(long type)
{
        if (type<nb_object_type && type>=0)
                return g_d_pstTypeObjectSoundInfos[type].pstLastEvent;
        else
                return NULL;
}

void fn_vResetVolumeForObject(SND_tdxHandle indice,long type)
{
        ptdstVolumeChanged pVol;
        int i;
		SndBool	bFound=FALSE;

        SNDLST2_M_DynamicForEachElementOf(&g_d_pstTypeObjectSoundInfos[type].pListVolumeChanged,pVol,i)
        {
                if (pVol->lIndice==indice)
				{
					bFound=TRUE;
                    break;
				}
        }

		if (bFound)
		{
			SNDLST2_M_DynamicIsolate(pVol);
			SND_fn_vFreeSndEx(E_ucSndBlockMain,pVol);
		}
}

void __cdecl fn_vChangeVolumeForType(long type,long lNewVolume)
{
        g_d_pstTypeObjectSoundInfos[type].lVolume=lNewVolume;
}

void fn_vChangeVolumeForObject(SND_tdxHandle indice,long type,long lNewVolume)
{
        ptdstVolumeChanged pVol;
        int i;
		SndBool bFound=FALSE;

        if (lNewVolume==C_SOUNDVOL_MAXI)
        {
			fn_vResetVolumeForObject(indice,type);
        }
        else
        {

                SNDLST2_M_DynamicForEachElementOf(&g_d_pstTypeObjectSoundInfos[type].pListVolumeChanged,pVol,i)
                {
                        if (pVol->lIndice==indice)
						{
							bFound=TRUE;
                                break;
						}
                }

                if (!bFound)
                {
                        pVol=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(tdstVolumeChanged));
                        SNDLST2_M_DynamicInitElement(pVol);
                        SNDLST2_M_DynamicAddTail(&g_d_pstTypeObjectSoundInfos[type].pListVolumeChanged,pVol);
                        pVol->lIndice=indice;
                }

                pVol->lVolume=lNewVolume;
        }
}

long __cdecl fn_lGetVolumeForType(long type)
{
    return g_d_pstTypeObjectSoundInfos[type].lVolume;
}

long fn_lGetVolumeForObject(SND_tdxHandle indice,long type)
{
    ptdstVolumeChanged pVol;
    int i;
	SndBool	bFound=FALSE;

	SNDLST2_M_DynamicForEachElementOf(&g_d_pstTypeObjectSoundInfos[type].pListVolumeChanged,pVol,i)
	{
			if (pVol->lIndice==indice)
			{
				bFound=TRUE;
				break;
			}
	}
	if (bFound)
		return pVol->lVolume;
	else
		return C_SOUNDVOL_MAXI;
}

/* 0x004519D0 */
void GetMicroParam(SND_tdxHandle id,MicroParam *par)
{
				par->pos.x=g_st_pfnRetMicroSound.X(id);
				par->pos.y=g_st_pfnRetMicroSound.Y(id);
				par->pos.z=g_st_pfnRetMicroSound.Z(id);
				par->vit.x=g_st_pfnRetMicroSound.VX(id);
				par->vit.y=g_st_pfnRetMicroSound.VY(id);
				par->vit.z=g_st_pfnRetMicroSound.VZ(id);
				par->dirnor.x=g_st_pfnRetMicroSound.DNX(id);
				par->dirnor.y=g_st_pfnRetMicroSound.DNY(id);
				par->dirnor.z=g_st_pfnRetMicroSound.DNZ(id);
				par->dirtan.x=g_st_pfnRetMicroSound.DTX(id);
				par->dirtan.y=g_st_pfnRetMicroSound.DTY(id);
				par->dirtan.z=g_st_pfnRetMicroSound.DTZ(id);

				snd_assert((par->dirnor.x!=0)||(par->dirnor.y!=0)||(par->dirnor.z!=0));
				snd_assert((par->dirtan.x!=0)||(par->dirtan.y!=0)||(par->dirtan.z!=0));
								if ((par->dirnor.x==0)&&(par->dirnor.y==0)&&(par->dirnor.z==0))
								{
										par->dirnor.x=C_SNDREAL_1;
								}
				if ((par->dirtan.x==0)&&(par->dirtan.y==0)&&(par->dirtan.z==0))
								{
										par->dirtan.y=C_SNDREAL_1;
								}

}

/* 0x00451AB0 */
ASSOCIATION_DESCRIPTION* __cdecl pre_associe_sound(void)
{
        pASSOCIATION_DESCRIPTION pAsso;
        int i;

        i=SNDLST2_M_DynamicGetNumberOfElements(&association.pList);
        if (i>=NB_ASSOCIATION_MAX)
        {
                SND_M_DisplayErrorEx(E_uwSndTooManyEvents,"",SNDERR_DISPLAY_IF_WANTED);
                return NULL;
        }

        pAsso=(pASSOCIATION_DESCRIPTION)SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(ASSOCIATION_DESCRIPTION));
        SNDLST2_M_DynamicInitElement(pAsso);
        return pAsso;
}

void __cdecl erase_association(pASSOCIATION_DESCRIPTION asso)
{

        SNDLST2_M_DynamicIsolate(asso);
        SND_fn_vFreeSndEx(E_ucSndBlockMain,asso);
}

/* 0x00451B60 */
void __cdecl associe_sound(pASSOCIATION_DESCRIPTION asso, long lPcExtra,
                           SND_tdxHandle indice, long type, long prio, SND_tdxHandle voice,
                           SND_tduRefEvt evt, tduRefRes res_hi, SndReal rDeTune, long lHandle)
{
        int i;
        pASSOCIATION_DESCRIPTION pAsso,pAssoNext;

        SNDLST2_M_DynamicForEachMovingElementOf(&association.pList,pAsso,pAssoNext,i)
        {
                if (!(pAsso->bValid) || (pAsso->voice==voice))
                {
                        erase_association(pAsso);
                }
        }

		SNDLST2_M_DynamicForEachElementOf(&association.pList,pAsso,i)
		{
			if ((pAsso->indice==indice) && (pAsso->type==type))
				break;
		}
		if (pAsso)
		{
			pAssoNext=SNDLST2_M_DynamicGetNextElement(pAsso);
			SNDLST2_M_DynamicInsertBetween(asso,pAsso,pAssoNext);
		}
		else
		{
			SNDLST2_M_DynamicAddTail(&association.pList,asso);
		}

        asso->pc_lKeyActive=TRUE;
        asso->pc_lKey=lPcExtra;
        asso->indice=indice;
        asso->type=type;
        asso->prio=prio;
        asso->voice=voice;
        asso->evt=evt;
        asso->res_hi=res_hi;
        asso->bValid=TRUE;
        asso->rDeTune=rDeTune;
        asso->lHandle=lHandle;

}

pASSOCIATION_DESCRIPTION __cdecl get_association(SND_tdxHandle indice,long type,void* evt)
{
	pASSOCIATION_DESCRIPTION pAsso;
	int i=0;

	if (evt == NULL)
	{
		SNDLST2_M_DynamicForEachElementOf(&association.pList, pAsso, i)
		{
			if (pAsso->bValid
				&& (pAsso->indice == indice)
				&& (pAsso->type == type))
			break;
		}
	}
	else
	{
		SNDLST2_M_DynamicForEachElementOf(&association.pList, pAsso, i)
		{
			if (pAsso->bValid
				&& (pAsso->indice == indice)
				&& (pAsso->evt.pstPtr == evt)
				&& (pAsso->type == type))
			break;
        }
    }

    return pAsso;
}

void __cdecl stop_all_son_objet(SND_tdxHandle indice, long type)
{
    pASSOCIATION_DESCRIPTION pAsso;

    while ((pAsso = get_association(indice, type, NULL)) != NULL)
    {
        if (pAsso->evt.pstPtr->bStopable)
            SND_fn_vStopSnd(pAsso->voice);
        else
            invalidate_ptrvalid_snd(pAsso->voice);
        erase_association(pAsso);
    }
}

void __cdecl stop_un_son_objet(SND_tdxHandle indice,long type,SND_tduRefEvt evt)
{
    pASSOCIATION_DESCRIPTION pAsso;

    while ((pAsso = get_association(indice, type, evt.pstPtr)) != NULL)
    {
        if (pAsso->evt.pstPtr->bStopable)
            SND_fn_vStopSnd(pAsso->voice);
        else
            invalidate_ptrvalid_snd(pAsso->voice);
        erase_association(pAsso);
    }
}

/* 0x00451E90 */
void __cdecl stop_son_type_all(long type)
{
	pASSOCIATION_DESCRIPTION pAsso,pAssoNext;
    int i=0;

    SNDLST2_M_DynamicForEachMovingElementOf(&association.pList,pAsso,pAssoNext,i)
    {
		if ((pAsso->bValid) && (pAsso->type==type))
        {
			SND_fn_vStopSnd(pAsso->voice);
            erase_association(pAsso);
        }
    }
}

/* 0x00451EE0 */
void __cdecl stop_son_all(void)
{
	pASSOCIATION_DESCRIPTION pAsso,pAssoNext;
    int i=0;

    SNDLST2_M_DynamicForEachMovingElementOf(&association.pList,pAsso,pAssoNext,i)
    {
		if (pAsso->bValid)
			SND_fn_vStopSnd(pAsso->voice);
        erase_association(pAsso);
    }
}

void __cdecl get_RollOff(SND_tdxHandle indice,long type,SoundParam* pstSoundParam)
{
    RollOffParam* pstRollOff;

    pstRollOff=&(SND_M_GetExtraParamFromSoundParam(pstSoundParam))->stRollOff;
    pstSoundParam->iFlags&=~C_SOUNDPARAM_ROLLOFF;

    if (g_d_pstTypeObjectSoundInfos[type].pfnRollOff)
    {
            if ((*g_d_pstTypeObjectSoundInfos[type].pfnRollOff)(indice,pstRollOff))
            {
                    pstSoundParam->iFlags|=C_SOUNDPARAM_ROLLOFF;
            }
    }
}

void __cdecl set_SwitchParam(SND_tdxHandle indice,long type,SoundParam* pstSoundParam)
{
        SwitchParam* pstSwitch;

        pstSwitch=&(SND_M_GetExtraParamFromSoundParam(pstSoundParam))->stSwitch;

        pstSoundParam->iFlags|=C_SOUNDPARAM_SWITCH;
        pstSwitch->lObjectType=type;
        pstSwitch->lObjectId=indice;
}

/* 0x00451FB0 */
SndBool fn_bIsChannelActive(long key,SND_tdxHandle indice,long type)
{
        return g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.Active(key,indice);
}

/* 0x00451FE0 */
SndVector __cdecl fn_vComputeRelToAbsCoord(SndVector stBase, SndVector stCoef,
                                                   SndVector stAxisX, SndVector stAxisY, SndVector stAxisZ)
{
    SndVector stRes;

    stRes.x = SND_fn_rMulRealRealSnd(stCoef.z, stAxisZ.x);
    stRes.x += SND_fn_rMulRealRealSnd(stCoef.y, stAxisY.x);
    stRes.x += SND_fn_rMulRealRealSnd(stCoef.x, stAxisX.x);
    stRes.y = SND_fn_rMulRealRealSnd(stCoef.z, stAxisZ.y);
    stRes.y += SND_fn_rMulRealRealSnd(stCoef.y, stAxisY.y);
    stRes.y += SND_fn_rMulRealRealSnd(stCoef.x, stAxisX.y);
    stRes.z = SND_fn_rMulRealRealSnd(stCoef.z, stAxisZ.z);
    stRes.z += SND_fn_rMulRealRealSnd(stCoef.y, stAxisY.z);
    stRes.z += SND_fn_rMulRealRealSnd(stCoef.x, stAxisX.z);

    stRes.x += stBase.x;
    stRes.y += stBase.y;
    stRes.z += stBase.z;
    return stRes;
}

/* 0x004520A0 */
void __cdecl fill_pre_filled_param(long key,SND_tdxHandle indice,long type,SoundParam* pstPreFilledParam)
{
        int                     i;
        pMICRO_DESCRIPTION      pMicro;
        SndVector               stPosCoef, stObjPos, stAxisX, stAxisY, stAxisZ, stVit, stPos, stVitCoef;

		pstPreFilledParam->iFlags=0;

        if (key==-1)
        {

            if (indice!=SND_C_OBJET_FANTOME)
            {
                pstPreFilledParam->Pos.x=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.X)(indice);
                pstPreFilledParam->Pos.y=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.Y)(indice);
                pstPreFilledParam->Pos.z=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.Z)(indice);
                pstPreFilledParam->Vit.x=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.VX)(indice);
                pstPreFilledParam->Vit.y=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.VY)(indice);
                pstPreFilledParam->Vit.z=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.VZ)(indice);
                pstPreFilledParam->ucReverb=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.REVERB)(indice);
                pstPreFilledParam->ucPan=C_SOUNDPAN_MEDIAN;
                pstPreFilledParam->ucSpace=C_SOUNDSPACE_FRONT;

				if (!g_bDopplerActive)
                    pstPreFilledParam->iFlags|=C_SOUNDPARAM_NO_DOPPLER;
            }
            else
            {
                pstPreFilledParam->ucPan=C_SOUNDPAN_MEDIAN;
                pstPreFilledParam->ucReverb=NO_REVERB;
                pstPreFilledParam->ucSpace=C_SOUNDSPACE_FRONT;
                pstPreFilledParam->iFlags|=(C_SOUNDPARAM_NO_POSITION | C_SOUNDPARAM_NO_DOPPLER);
            }
        }
        else
        {
            if (g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.bAbsolute)
            {
                pstPreFilledParam->Pos.x=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.X)(key,indice);
                pstPreFilledParam->Pos.y=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.Y)(key,indice);
                pstPreFilledParam->Pos.z=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.Z)(key,indice);
                pstPreFilledParam->Vit.x=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VX)(key,indice);
                pstPreFilledParam->Vit.y=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VY)(key,indice);
                pstPreFilledParam->Vit.z=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VZ)(key,indice);
                pstPreFilledParam->ucReverb=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.REVERB)(indice);
            }
            else
            {
                (g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.pc_AxisX)(indice,&stAxisX);
                (g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.pc_AxisY)(indice,&stAxisY);
                (g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.pc_AxisZ)(indice,&stAxisZ);
                stPosCoef.x=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.X)(key,indice);
                stPosCoef.y=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.Y)(key,indice);
                stPosCoef.z=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.Z)(key,indice);
                stObjPos.x=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.X)(indice);
                stObjPos.y=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.Y)(indice);
                stObjPos.z=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.Z)(indice);
                stPos=fn_vComputeRelToAbsCoord(stObjPos,stPosCoef,stAxisX,stAxisY,stAxisZ);

                stVitCoef.x=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VX)(key,indice);
                stVitCoef.y=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VY)(key,indice);
                stVitCoef.z=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VZ)(key,indice);
                stVit.x=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VX)(key,indice);
                stVit.y=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VY)(key,indice);
                stVit.z=(g_d_pstTypeObjectSoundInfos[type].pc_stRetObjectSoundKey.VZ)(key,indice);
                stVit=fn_vComputeRelToAbsCoord(stVit,stVitCoef,stAxisX,stAxisY,stAxisZ);

                pstPreFilledParam->Pos.x=stPos.x;
                pstPreFilledParam->Pos.y=stPos.y;
                pstPreFilledParam->Pos.z=stPos.z;
                pstPreFilledParam->Vit.x=stVit.x;
                pstPreFilledParam->Vit.y=stVit.y;
                pstPreFilledParam->Vit.z=stVit.z;
                pstPreFilledParam->ucReverb=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.REVERB)(indice);
            }
            pstPreFilledParam->ucPan=C_SOUNDPAN_MEDIAN;
            pstPreFilledParam->ucSpace=C_SOUNDSPACE_FRONT;
        }

        SNDLST2_M_DynamicForEachElementOf(&micros_sound.pList,pMicro,i)
        {
                if (indice!=SND_C_OBJET_FANTOME)
                        pstPreFilledParam->astMicro[i].bLinked=(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.MicroLink)(indice,(SND_tdxHandle)pMicro);
                else
                        pstPreFilledParam->astMicro[i].bLinked=TRUE;
                pstPreFilledParam->astMicro[i].lId=pMicro->sndId;
        }

        get_RollOff(indice,type,pstPreFilledParam);

        set_SwitchParam(indice,type,pstPreFilledParam);

}

/* 0x4B74A8 */
void get_param_objet2(SND_tdxHandle indice,long type,SND_tduRefEvt evt,SoundParam* param,SndReal deTune,SoundParam* pstPreFilledParam)
{
		SndReal                 extra_par;
		long                    extra_res;
		SndReal                 rCoefA,rCoefB;
		long					lVolumeType,lVolumeObject;

		SND_fn_vCopySoundParam(param,pstPreFilledParam);

		if (g_d_pstTypeObjectSoundInfos[type].pstVolumeLine!=NULL)
		{
				param->ucVol=(unsigned char)g_d_pstTypeObjectSoundInfos[type].pstVolumeLine->lVol;
				param->iFlags|=C_SOUNDPARAM_COEF_VOL;
		}
		else
			param->ucVol=C_SOUNDVOL_MAXI;

		lVolumeType=fn_lGetVolumeForType(type);
		lVolumeObject=fn_lGetVolumeForObject(indice,type);
		if ((lVolumeType!=C_SOUNDVOL_MAXI) || (lVolumeObject!=C_SOUNDVOL_MAXI))
		{
			param->ucVol=(unsigned char)((param->ucVol*lVolumeType*lVolumeObject)>>14);
			param->iFlags|=C_SOUNDPARAM_COEF_VOL;
		}

		param->Freq=deTune;

		if ((evt.pstPtr->eType==EVT_SON_PITCH)
				|| ((evt.pstPtr->eType==EVT_SON_EXTRA) && (evt.pstPtr->uParams.stExtraAll.rtCoefPitch)))
		{
			if (evt.pstPtr->eType==EVT_SON_PITCH)
			{
					rCoefA=evt.pstPtr->uParams.stExtraParam.CoefA;
					rCoefB=evt.pstPtr->uParams.stExtraParam.CoefB;
			}
			else
					SND_fn_vSndRealTwinToSndReal(evt.pstPtr->uParams.stExtraAll.rtCoefPitch,&rCoefA,&rCoefB);

			(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.ExtraCoef)(indice,evt,&extra_par,NULL,NULL);
			extra_par=SND_fn_rMulRealRealSnd(extra_par,rCoefA)+rCoefB;
			param->Freq=SND_fn_rMulRealRealSnd(extra_par,param->Freq);

			snd_assert(param->Freq>0);
		}

		if ((evt.pstPtr->eType==EVT_SON_VOLUME)
				|| ((evt.pstPtr->eType==EVT_SON_EXTRA) && (evt.pstPtr->uParams.stExtraAll.rtCoefVol)))
		{
			if (evt.pstPtr->eType==EVT_SON_VOLUME)
			{
					rCoefA=evt.pstPtr->uParams.stExtraParam.CoefA;
					rCoefB=evt.pstPtr->uParams.stExtraParam.CoefB;
			}
			else
					SND_fn_vSndRealTwinToSndReal(evt.pstPtr->uParams.stExtraAll.rtCoefVol,&rCoefA,&rCoefB);

			(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.ExtraCoef)(indice,evt,NULL,NULL,&extra_par);
			extra_res=M_RealToIntSnd(SND_fn_rMulRealRealSnd(extra_par,rCoefA)+rCoefB);
			if (extra_res<0)
				param->ucVol=0;
			else
			{
				if (extra_res<=127)
				{
					if (param->iFlags & C_SOUNDPARAM_COEF_VOL)
						param->ucVol=(unsigned char)((extra_res*param->ucVol)>>7);
					else
						param->ucVol=(unsigned char)extra_res;
				}
				else
				{
					if (!(param->iFlags & C_SOUNDPARAM_COEF_VOL))
						param->ucVol=C_SOUNDVOL_MAXI;
				}
			}
			param->iFlags|=C_SOUNDPARAM_COEF_VOL;
		}

		if ((evt.pstPtr->eType==EVT_SON_PAN)
				|| ((evt.pstPtr->eType==EVT_SON_EXTRA) && (evt.pstPtr->uParams.stExtraAll.rtCoefPan)))
		{
			if (evt.pstPtr->eType==EVT_SON_PAN)
			{
					rCoefA=evt.pstPtr->uParams.stExtraParam.CoefA;
					rCoefB=evt.pstPtr->uParams.stExtraParam.CoefB;
			}
			else
					SND_fn_vSndRealTwinToSndReal(evt.pstPtr->uParams.stExtraAll.rtCoefPan,&rCoefA,&rCoefB);

			(g_d_pstTypeObjectSoundInfos[type].pfnRetObjectSound.ExtraCoef)(indice,evt,NULL,&extra_par,NULL);
			extra_res=M_RealToIntSnd(SND_fn_rMulRealRealSnd(extra_par,rCoefA)+rCoefB);
			if (extra_res<0)
				param->ucPan=0;
			else
			{
					if (extra_res>127) param->ucPan=127;
					else param->ucPan=(unsigned char)extra_res;
			}
			param->iFlags|=C_SOUNDPARAM_NO_POSITION;
		}
}

/* 0x00452780 */
void __cdecl get_param_objet(long key,SND_tdxHandle indice,long type,SND_tduRefEvt evt,SoundParam* param,SndReal deTune)
{
	SoundParam *pstPreFilledParam;
	SoundParam stSoundParam;

	pstPreFilledParam=&stSoundParam;
	stSoundParam.iNbLinks=g_iNbActiveMicros;

	fill_pre_filled_param(key,indice,type,pstPreFilledParam);

	get_param_objet2(indice,type,evt,param,deTune,pstPreFilledParam);

}

/* 0x004527D0 */
SndReal __cdecl fn_rGetDeTune(SND_tduRefEvt evt)
{
        SndReal delta;

        switch (evt.pstPtr->eType)
        {
                case EVT_SON_PLAY:
                        delta=evt.pstPtr->uParams.stPlay.stDeTune.rDelta;
                        break;
                case EVT_SON_PITCH:
                case EVT_SON_VOLUME:
                case EVT_SON_PAN:
                        delta=evt.pstPtr->uParams.stExtraParam.stDeTune.rDelta;
                        break;
                default:
                        delta=NO_DETUNING;
                        break;
        }

        if (delta!=NO_DETUNING)
                return (C_SNDREAL_1+SND_fn_rGetRandomSnd(delta*2)-delta);
        else
                return C_SNDREAL_1;
}

SndReal fn_rRetObjectSoundSndRealDefault(SND_tdxHandle indice)
{
        return C_SNDREAL_0;
}

void fn_vRetObjectSoundExtraCoefDefault(SND_tdxHandle indice,SND_tduRefEvt evt,SndReal* pitch,SndReal* pan,SndReal* vol)
{
        if (pitch!=NULL)
                *pitch=C_SNDREAL_1;
        if (pan!=NULL)
                *pan=C_SNDREAL_1;
        if (vol!=NULL)
                *vol=C_SNDREAL_1;
        return;
}

long fn_lRetObjectSoundSwitchDefault(SND_tdxHandle indice,long type_switch)
{
        return 0;
}

SndBool fn_bRetObjectSoundMicroLinkDefault(SND_tdxHandle indice,SND_tdxHandle micro)
{
        return TRUE;
}

/* 0x00452850 */
void fn_vRetObjectSoundVectorIDefault(SND_tdxHandle indice,SndVector* axis)
{
        if (axis!=NULL)
        {
                axis->x=C_SNDREAL_1;
                axis->y=C_SNDREAL_0;
                axis->z=C_SNDREAL_0;
        }
}

void fn_vRetObjectSoundVectorJDefault(SND_tdxHandle indice,SndVector* axis)
{
        if (axis!=NULL)
        {
                axis->x=C_SNDREAL_0;
                axis->y=C_SNDREAL_1;
                axis->z=C_SNDREAL_0;
        }
}

void fn_vRetObjectSoundVectorKDefault(SND_tdxHandle indice,SndVector* axis)
{
        if (axis!=NULL)
        {
                axis->x=C_SNDREAL_0;
                axis->y=C_SNDREAL_0;
                axis->z=C_SNDREAL_1;
        }
}

SndReal fn_rRetMicroSoundSndReal1Default(SND_tdxHandle indice)
{
        return 0x10000;
}

SndReal fn_rRetChannelSoundSndReal0Default(long indice,SND_tdxHandle key)
{
        return C_SNDREAL_0;
}

SndBool fn_bRetChannelSoundActiveDefault(long indice,SND_tdxHandle key)
{
        return TRUE;
}

void init_micro_fct(void)
{
        SNDLST2_M_DynamicInitAnchor(&micros_sound.pList);
        g_iNbActiveMicros=0;

        g_st_pfnRetMicroSound.X=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.Y=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.Z=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.VX=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.VY=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.VZ=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.DTX=fn_rRetMicroSoundSndReal1Default;
        g_st_pfnRetMicroSound.DTY=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.DTZ=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.DNX=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.DNY=fn_rRetMicroSoundSndReal0Default;
        g_st_pfnRetMicroSound.DNZ=fn_rRetMicroSoundSndReal1Default;
        g_st_pfnRetMicroSound.Filtre=fn_lRetMicroSoundFILTREDefault;
}

void init_object_type(void)
{
    nb_object_type = 0;
    SND_fn_lAddObjectTypeSound(&g_astTypeObjectSoundInfosDefault);
}

void desinit_object_type(void)
{
    SND_fn_vFreeSndEx(E_ucSndBlockMain, g_d_pstTypeObjectSoundInfos);
}

void desinit_volume_lines(void)
{
    ptdstVolumeLine pLine, pLineNext;
    int i;

    SNDLST2_M_DynamicForEachMovingElementOf(&(g_VolumeLines.pList), pLine, pLineNext, i)
    {
        SND_fn_vFreeSndEx(E_ucSndBlockMain, pLine);
    }
    nb_volume_lines = 0;
}

void init_association(void)
{
        SNDLST2_M_DynamicInitAnchor(&association.pList);
}

int SND_fn_iInitSound(SND_tdstInitStruct *pInitStruct)
{
    int iRet;

    SND_fn_vInitThreadSnd();
    SND_fn_vInitErrorSnd(pInitStruct);
    SND_fn_vInitMallocSnd();
    SND_PC_fn_vLoadDriversFromIni((long *)pInitStruct);
    init_object_type();
    init_micro_fct();
    init_association();

    iRet = SND_fn_iInitSnd(pInitStruct);

    SND_fn_vInitBankSnd(NULL);
    SND_fn_vQuitCriticalSectionThreadSnd();

    g_bInitDoneSound=TRUE;

    return iRet;
}

void __cdecl SND_fn_vDesInitSound(void)
{
    if (g_bInitDoneSound != 0)
    {
        g_bInitDoneSound = 0;
        SND_fn_vDestroyAllMicroSound();
        SND_fn_vEnterCriticalSectionThreadSnd_();
        SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x639);
        stop_son_all();
        desinit_object_type();
        desinit_volume_lines();
        SND_fn_vDesInitBankSnd();
        SND_fn_vDesInitSnd();
        SND_fn_vDesInitThreadSnd();
        SND_fn_vDesInitMallocSnd();
        SND_fn_vDesInitErrorSnd();   /* 0x403290 */
    }
}

void SND_fn_vSetDopplerFactorSound(SndReal factor)
{
        if (factor==SND_C_NO_DOPPLER)
        {
                g_bDopplerActive=FALSE;
        }
        else
        {
                snd_assert(factor>0);

                g_bDopplerActive=TRUE;
        }

        SND_fn_vSetDopplerFactorSnd(factor);
}

void __cdecl fn_vRajAllVolumeForLine(ptdstVolumeLine pVolumeLine)
{
        int i;
        SoundParam *pstSoundParam;
        pASSOCIATION_DESCRIPTION pAsso,pAssoNext;
        SoundParam stSoundParam;

        SND_fn_vEnterCriticalSectionThreadSnd_();
        SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x6A1);

		pstSoundParam=&stSoundParam;
		stSoundParam.iNbLinks=g_iNbActiveMicros;

        SNDLST2_M_DynamicForEachMovingElementOf(&association.pList,pAsso,pAssoNext,i)
        {
                if (pAsso->bValid)
                {
                        if (g_d_pstTypeObjectSoundInfos[pAsso->type].pstVolumeLine==pVolumeLine)
                        {
                                get_param_objet(pAsso->pc_lKey,pAsso->indice,pAsso->type,pAsso->evt,pstSoundParam,pAsso->rDeTune);

                                if (!SND_fn_bSetParamSnd(pAsso->voice,pstSoundParam))
                                {
                                        erase_association(pAsso);
                                }
                        }

                }
                else
                {
                        erase_association(pAsso);
                }
        }

        SND_fn_vQuitCriticalSectionThreadSnd();
}

void __cdecl SND_fn_vSynchroSound(void)
{
        int i;
        MicroParam micpar;
        SoundParam *pstSoundParam,*pstPreFilledParam=NULL;
        pASSOCIATION_DESCRIPTION                pAsso,pAssoNext;
        pMICRO_DESCRIPTION               pMicro;
		long	prev_key=-1;SND_tdxHandle prev_indice=-1;long prev_type=-1;
		SoundParam stSoundParam,stPreFilledParam;

        SND_fn_vEnterCriticalSectionThreadSnd_();
        SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x714);

        SNDLST2_M_DynamicForEachElementOf(&micros_sound.pList,pMicro,i)
        {
                GetMicroParam((SND_tdxHandle)pMicro,&micpar);

                SND_fn_vSetMicroParamSnd(pMicro->sndId,&micpar);

        }
		snd_assert(g_iNbActiveMicros==i);

		pstSoundParam=&stSoundParam;
		stSoundParam.iNbLinks=g_iNbActiveMicros;

        SNDLST2_M_DynamicForEachMovingElementOf(&association.pList,pAsso,pAssoNext,i)
        {
            if (pAsso->bValid)
            {

                if (pAsso->evt.pstPtr->bDynamic && pAsso->pc_lKeyActive)
                    pAsso->pc_lKeyActive=fn_bIsChannelActive(pAsso->pc_lKey,pAsso->indice,pAsso->type);
                if (pAsso->pc_lKeyActive)
                {
					if (!pstPreFilledParam)
					{
						pstPreFilledParam=&stPreFilledParam;
						stPreFilledParam.iNbLinks=g_iNbActiveMicros;
						prev_key=pAsso->pc_lKey;prev_indice=pAsso->indice;prev_type=pAsso->type;
						fill_pre_filled_param(prev_key,prev_indice,prev_type,pstPreFilledParam);
					}
					else
					{
						if (pAsso->pc_lKey!=prev_key || pAsso->indice!=prev_indice || pAsso->type!=prev_type)
						{
							prev_key=pAsso->pc_lKey;prev_indice=pAsso->indice;prev_type=pAsso->type;
							fill_pre_filled_param(prev_key,prev_indice,prev_type,pstPreFilledParam);
						}

					}

                    get_param_objet2(pAsso->indice,pAsso->type,pAsso->evt,pstSoundParam,pAsso->rDeTune,pstPreFilledParam);

					if (!SND_fn_bSetParamSnd(pAsso->voice,pstSoundParam))
                    {
						erase_association(pAsso);
                    }
                }
                else
                        if (!SND_fn_bTestIsPlayingSnd(pAsso->voice))
                                erase_association(pAsso);
            }
            else
            {
                    erase_association(pAsso);
            }
        }

		SND_fn_vSynchroSnd();
        SND_fn_vQuitCriticalSectionThreadSnd();
}

/* 0x00452D20 */
long SND_fn_lSendRequestSound(SND_tdxHandle indice,long type,SND_tduRefEvt evt,long prio,SND_td_pfn_vSoundCallback proc)
{
    return SND_fn_lSendRequestChannelSound(-1, indice, type, evt, prio, proc);
}

/* 0x00452D50 */
long __cdecl SND_fn_lSendRequestChannelSound(
    long lPcExtra, SND_tdxHandle indice, long type, SND_tduRefEvt evt, long prio, SND_td_pfn_vSoundCallback proc)
{
	SoundParam		*pstSoundParam;
	SoundParam		stSoundParam;
	tduRefRes		res_hi;
	tduRefRes		res_low;
	SND_tdxHandle            voice;
	SndBool         use_callback;
	SndBool         evt_ok;
	long            lHandle;
	SndReal         rDeTune;
	pASSOCIATION_DESCRIPTION asso = NULL;

	res_hi.pstPtr = NULL;
	if (evt.pstPtr == EVT_FANTOME_PTR)
		return SND_C_EVT_FAILED;

	SND_fn_vEnterCriticalSectionThreadSnd_();
	SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x7CB);

	pstSoundParam = &stSoundParam;
	stSoundParam.iNbLinks = g_iNbActiveMicros;

	lHandle = HandleCallback++;
	if ((HandleCallback == SND_C_EVT_CALLBACK_FAILED) || (HandleCallback == SND_C_EVT_FAILED))
		HandleCallback = 1;

	voice = -1;
	use_callback = FALSE;
	evt_ok = TRUE;

	switch (evt.pstPtr->eType)
	{
    case EVT_SON_PLAY:
    case EVT_SON_PITCH:
    case EVT_SON_VOLUME:
    case EVT_SON_PAN:
    case EVT_SON_EXTRA:
		if (!(asso = pre_associe_sound()))
		{
	        evt_ok = FALSE;
	        break;
		}
		if (evt.pstPtr->eType == EVT_SON_PLAY)
	        res_hi.pstPtr = evt.pstPtr->uParams.stPlay.uResource.pstPtr;
		else if (evt.pstPtr->eType == EVT_SON_EXTRA)
	        res_hi.pstPtr = evt.pstPtr->uParams.stExtraAll.uResource.pstPtr;
		else
	        res_hi.pstPtr = evt.pstPtr->uParams.stExtraParam.uResource.pstPtr;

		if (res_hi.pstPtr != SND_C_RES_FANTOME_PTR)
		{

			rDeTune = fn_rGetDeTune(evt);

			get_param_objet(lPcExtra, indice, type, evt, pstSoundParam, rDeTune);

            if ((voice=SND_fn_lPlaySnd(res_hi,pstSoundParam,prio,proc,lHandle,&(asso->bValid)))!=C_PLAY_FAILED)
            {
				associe_sound(asso,lPcExtra,indice,type,prio,voice,evt,res_hi,rDeTune,lHandle);
				if (proc) use_callback=TRUE;
			}
			else
			{
				erase_association(asso);
				evt_ok=FALSE;
			}
		}
		else
		{
			erase_association(asso);
			evt_ok=FALSE;
		}
		break;
	case EVT_SON_STOP:

		stop_un_son_objet(indice,type,evt.pstPtr->uParams.stStop.uEvt);
		break;
	case EVT_SON_STOP_ALL:

		stop_all_son_objet(indice,type);
		break;
	case EVT_SON_STOP_N_GO:

		stop_un_son_objet(indice,type,evt.pstPtr->uParams.stStopNGo.uEvtStop);
		if ((lHandle=SND_fn_lSendRequestChannelSound(lPcExtra,indice,type,evt.pstPtr->uParams.stStopNGo.uEvtGo,prio,proc))==SND_C_EVT_FAILED)
		        evt_ok=FALSE;
		use_callback=TRUE;
		break;
	case EVT_SON_EFFET:

		SND_fn_vSetEffectSnd(evt.pstPtr->uParams.stEffect.iIdEffect);
		break;
	case EVT_SON_CHANGE_VOLUME:
		if (evt.pstPtr->uParams.stChangeVolume.bConcernWithObjectType)
		{
			fn_vChangeVolumeForType(type,evt.pstPtr->uParams.stChangeVolume.lNewVolume);
			SND_fn_vSynchroSound();
		}
		else
		{
			fn_vChangeVolumeForObject(indice,type,evt.pstPtr->uParams.stChangeVolume.lNewVolume);
			SND_fn_vSynchroSound();
		}
		break;
	default:
		SND_M_DisplayError(E_uwSndInvalidTypeOfEvent,"");
		evt_ok=FALSE;
		break;
	}

	if (res_hi.pstPtr!=NULL)
		res_low=SND_fn_tduGetLowestResourceSnd(res_hi,pstSoundParam,FALSE);
	else
		res_low.pstPtr=NULL;

	fnSetLastEventForSoundObjectType(type,evt.pstPtr);
	SND_fn_vQuitCriticalSectionThreadSnd();

	if (!evt_ok)
		return SND_C_EVT_FAILED;
	if (proc && !use_callback)
		return SND_C_EVT_CALLBACK_FAILED;
	else
		return lHandle;
}

void __cdecl SND_fn_vKillObjectSound2(SND_tdxHandle indice, long type)
{
    SND_fn_vEnterCriticalSectionThreadSnd_();
    SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x8FE);
    stop_all_son_objet(indice, type);
    fn_vResetVolumeForObject(indice, type);
    SND_fn_vQuitCriticalSectionThreadSnd();
}

/* 0x00453080 */
void __cdecl SND_fn_vKillAllObjectTypeSound(long type)
{
    SND_fn_vEnterCriticalSectionThreadSnd_();
    SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x92C);
    stop_son_type_all(type);
    fn_vChangeVolumeForType(type, C_SOUNDVOL_MAXI);
    SND_fn_vQuitCriticalSectionThreadSnd();
}

/* 0x004530C0 */
void __cdecl SND_fn_vKillAllObjectSound(void)
{
    long type;

    SND_fn_vEnterCriticalSectionThreadSnd_();
    SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x940);
    stop_son_all();
    for (type = 0; type < nb_object_type; type++)
        fn_vChangeVolumeForType(type, C_SOUNDVOL_MAXI);
    SND_fn_vQuitCriticalSectionThreadSnd();
}

SND_tdxHandle __cdecl SND_fn_lCreateMicroSound(void)
{
        SND_tdxHandle lRet=C_CREATEMICRO_FAILED;
        pMICRO_DESCRIPTION pMicro;

        SND_fn_vEnterCriticalSectionThreadSnd_();
        SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x967);

		if (g_iNbActiveMicros==NB_MICRO_MAX)
		{
			SND_fn_vDisplayError(E_uwSndSystemError,"Too many microphone");
			SND_fn_vQuitCriticalSectionThreadSnd();
			return C_CREATEMICRO_FAILED;
		}

        g_iNbActiveMicros++;

        pMicro=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(MICRO_DESCRIPTION));
        SNDLST2_M_DynamicInitElement(pMicro);
        SNDLST2_M_DynamicAddTail(&micros_sound.pList,pMicro);

        pMicro->sndId=SND_fn_lCreateMicroSnd(NULL);
        lRet=(SND_tdxHandle)pMicro;

        SND_fn_vQuitCriticalSectionThreadSnd();
        return lRet;
}

void __cdecl SND_fn_vDestroyMicroSound(SND_tdxHandle Id)
{
        SND_fn_vEnterCriticalSectionThreadSnd_();
        SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x98d);

        g_iNbActiveMicros--;

        SNDLST2_M_DynamicIsolate((pMICRO_DESCRIPTION)Id);
        SND_fn_vDestroyMicroSnd(((pMICRO_DESCRIPTION)Id)->sndId);
        SND_fn_vFreeSndEx(E_ucSndBlockMain,(pMICRO_DESCRIPTION)Id);

        SND_fn_vQuitCriticalSectionThreadSnd();
}

void __cdecl SND_fn_vDestroyAllMicroSound(void)
{
    int i;
    pMICRO_DESCRIPTION pMicro;
    pMICRO_DESCRIPTION pNextMicro;

    SND_fn_vEnterCriticalSectionThreadSnd_();
    SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x9a8);

    g_iNbActiveMicros=0;
    SNDLST2_M_DynamicForEachMovingElementOf(&micros_sound.pList,pMicro,pNextMicro,i)
    {
        SND_fn_vDestroyMicroSnd(pMicro->sndId);
        SNDLST2_M_DynamicIsolate(pMicro);
        SND_fn_vFreeSndEx(E_ucSndBlockMain,pMicro);
    }

    SND_fn_vQuitCriticalSectionThreadSnd();
}

void __cdecl SND_fn_vSetRetMicroSound(tdstAllRetMicroSound *ptrfct)
{
    SND_fn_vEnterCriticalSectionThreadSnd_();
    SND_fn_vMouchardThreadsnd("..\\..\\..\\src\\sound3d.c", 0x9c1);
    check_micro_fct();

    memcpy(&g_st_pfnRetMicroSound,ptrfct,sizeof(tdstAllRetMicroSound));
    SND_fn_vQuitCriticalSectionThreadSnd();
}

/* 0x00453370 */
SND_tdxHandle SND_fn_lAddVolumeLineSound(void)
{
        ptdstVolumeLine pLine;

        SND_fn_vEnterCriticalSectionThreadSnd_();
        SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0x9D3);

        if (!nb_volume_lines)
                SNDLST2_M_DynamicInitAnchor(&(g_VolumeLines.pList));

        pLine=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(tdstVolumeLine));
        memset(pLine,0,sizeof(tdstVolumeLine));
        SNDLST2_M_DynamicInitElement(pLine);
        SNDLST2_M_DynamicAddTail(&(g_VolumeLines.pList),pLine);
        pLine->lVol=C_SOUNDVOL_MAXI;

        nb_volume_lines++;

        SND_fn_vQuitCriticalSectionThreadSnd();


        return (SND_tdxHandle)pLine;
}

void __cdecl fn_vUpdateTypeObjectSoundInfos(tdstAllRetObjectSound *ptrfct,
                                            tdstAllRetObjectSound *new_ptrfct)
{

	memcpy(ptrfct,&g_astTypeObjectSoundInfosDefault,sizeof(tdstAllRetObjectSound));

	if (new_ptrfct->X!=NULL)
		ptrfct->X=new_ptrfct->X;
	if (new_ptrfct->Y!=NULL)
		ptrfct->Y=new_ptrfct->Y;
	if (new_ptrfct->Z!=NULL)
		ptrfct->Z=new_ptrfct->Z;
	if (new_ptrfct->VX!=NULL)
		ptrfct->VX=new_ptrfct->VX;
	if (new_ptrfct->VY!=NULL)
		ptrfct->VY=new_ptrfct->VY;
	if (new_ptrfct->VZ!=NULL)
		ptrfct->VZ=new_ptrfct->VZ;
	if (new_ptrfct->REVERB!=NULL)
		ptrfct->REVERB=new_ptrfct->REVERB;
	if (new_ptrfct->ExtraCoef!=NULL)
		ptrfct->ExtraCoef=new_ptrfct->ExtraCoef;
	if (new_ptrfct->Switch!=NULL)
		ptrfct->Switch=new_ptrfct->Switch;
	if (new_ptrfct->MicroLink!=NULL)
		ptrfct->MicroLink=new_ptrfct->MicroLink;
}

void __cdecl fn_vSetDefaultRetChannelSound(long lTypeId)
{
    memcpy(&g_d_pstTypeObjectSoundInfos[lTypeId].pc_stRetObjectSoundKey,
           &SND_PC_g_stRetObjectSoundKeyDefault, sizeof(SND_PC_tdstAllRetObjectSoundKey));
}

long SND_fn_lAddObjectTypeSound2(tdstAllRetObjectSound *ptrfct,SND_tdxHandle lLine)
{
        int id_type;
        ptdstVolumeLine pLine;

    SND_fn_vEnterCriticalSectionThreadSnd_();
    SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0xA5D);

        if (nb_object_type==0)
        {
                id_type=0;
                g_d_pstTypeObjectSoundInfos=SND_fn_pvMallocSndEx(E_ucSndBlockMain,sizeof(tdstTypeObjectInfos));
				nb_object_type=0;
		}
        else
        {
                id_type=nb_object_type;
                g_d_pstTypeObjectSoundInfos=(tdstTypeObjectInfos*)SND_fn_pvReAllocSndEx(E_ucSndBlockMain,g_d_pstTypeObjectSoundInfos,(id_type+1)*sizeof(tdstTypeObjectInfos));
        }

        memset(&g_d_pstTypeObjectSoundInfos[id_type],0,sizeof(tdstTypeObjectInfos));
		g_d_pstTypeObjectSoundInfos[id_type].pstLastEvent=SND_C_RES_FANTOME_PTR;
        SNDLST2_M_DynamicInitAnchor(&g_d_pstTypeObjectSoundInfos[id_type].pListVolumeChanged);
        g_d_pstTypeObjectSoundInfos[id_type].lVolume=C_SOUNDVOL_MAXI;

		if (lLine!=SND_C_LINE_FANTOME)
        {
                pLine=(ptdstVolumeLine)lLine;
                g_d_pstTypeObjectSoundInfos[id_type].pstVolumeLine=pLine;
        }
        else
                g_d_pstTypeObjectSoundInfos[id_type].pstVolumeLine=NULL;

		nb_object_type++;

		fn_vUpdateTypeObjectSoundInfos(&g_d_pstTypeObjectSoundInfos[id_type].pfnRetObjectSound,ptrfct);

    fn_vSetDefaultRetChannelSound(id_type);

    SND_fn_vQuitCriticalSectionThreadSnd();
        return id_type;
}

void __cdecl SND_fn_vSetInfoForTypeSound(long type,td_pfn_vCopyString fct)
{
	if ((type>=0) && (type<nb_object_type))
		g_d_pstTypeObjectSoundInfos[type].pfnInfoObject=fct;
}

void __cdecl SND_fn_vSetRollOffFunctionForTypeSound(long type,td_pfn_bRetRollOffFactor fct)
{
	if (type >= 0 && type < nb_object_type)
	{
		g_d_pstTypeObjectSoundInfos[type].pfnRollOff = fct;
	}
}

long SND_fn_lGetVolumeLineSound(SND_tdxHandle lLine)
{
	ptdstVolumeLine pLine;

	if (lLine!=SND_C_LINE_FANTOME)
	{
		pLine=(ptdstVolumeLine)lLine;
		return pLine->lVol;
	}
	else
		return C_SOUNDVOL_MAXI;
}

void SND_fn_vSetVolumeLineSound(SND_tdxHandle lLine,long lNewVolume)
{
	ptdstVolumeLine pLine;

	if (lLine != SND_C_LINE_FANTOME)
	{
		pLine = (ptdstVolumeLine)lLine;

		{
			pLine->lVol = lNewVolume;
			fn_vRajAllVolumeForLine(pLine);

		}
	}
}

/* 0x004B8C98 */
void __cdecl SND_fn_vPauseSound(void)
{
    if (g_bInitDoneSound)
    {
        SND_fn_vEnterCriticalSectionThreadSnd_();
        SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0xB00);
        SND_fn_vPauseAllSnd();
        SND_fn_vQuitCriticalSectionThreadSnd();
    }
}

void __cdecl SND_fn_vResumeSound(void)
{
    if (g_bInitDoneSound)
    {
        SND_fn_vEnterCriticalSectionThreadSnd_();
        SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0xB0E);
        SND_fn_vResumeAllSnd();
        SND_fn_vQuitCriticalSectionThreadSnd();
    }
}

SndBool __cdecl SND_fn_bReleaseDriverSound(void)
{
    if (g_bInitDoneSound != 0)
    {
        if (SND_fn_bEnterCriticalSectionForDriverThreadSnd() != 0)
        {
            SND_fn_vReleaseDriverSnd();
            SND_fn_vQuitCriticalSectionThreadSnd();
            return TRUE;
        }
    }
    return FALSE;
}

SndBool __cdecl SND_fn_bRestoreDriverSound(void)
{
    if (g_bInitDoneSound != 0)
    {
        if (SND_fn_bEnterCriticalSectionForDriverThreadSnd() != 0)
        {
            SND_fn_vRestoreDriverSnd();
            SND_fn_vQuitCriticalSectionThreadSnd();
            return TRUE;
        }
    }
    return FALSE;
}

/* 0x00453790 */
void __cdecl SND_fn_vReleaseDriverSound(void)
{
    SND_fn_bReleaseDriverSound();
}

/* 0x004537A0 */
void __cdecl SND_fn_vRestoreDriverSound(void)
{
    SND_fn_bRestoreDriverSound();
}

void __cdecl SND_fn_vSetStereoSound(SndBool active)
{
    SND_fn_vSetStereoSnd(active);
}

SndBool __cdecl SND_fn_bGetStereoSound(void)
{
    return SND_fn_bGetStereoSnd();
}

/* 0x004537D0 */
SndBool __cdecl SND_fn_bIsMusicPlayingSound(void)
{
    return SND_fn_bIsMusicPlayingSnd();
}

/* 0x004537E0 */
long __cdecl SND_fn_lGetSwitchIndice(long objecttype,SND_tdxHandle objectid,tduRefRes uRes)
{
        return (g_d_pstTypeObjectSoundInfos[objecttype].pfnRetObjectSound.Switch)(objectid,uRes.pstPtr->uRes.stSwitch.lTypeSwitch);
}

void __cdecl SND_fn_vChangeVolumeSound(SND_tdxHandle indice, long type, long lNewVolume)
{
    SND_fn_vEnterCriticalSectionThreadSnd_();
    SND_fn_vMouchardThreadsnd(SND_C_szSound3DSrcFile, 0xCE8);
    fn_vChangeVolumeForObject(indice, type, lNewVolume);
    SND_fn_vSynchroSound();
    SND_fn_vQuitCriticalSectionThreadSnd();
}

