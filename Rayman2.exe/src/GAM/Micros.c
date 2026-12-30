#define D_Micros_StructureDefine
#define D_Micros_VariableDefine

#include <string.h>
#include "GAM.h"
#include "SND/SND.h"

#include "POS.h"

#include "MEC.h"

#include "GAM/Always.h"
#include "GAM/Actions/MSSound.h"
#include "SCT/Sector.h"
#include "GAM/Actions/SectInfo.h"

#include "GAM/Micros.h"
/* 0x0040A180 */
long __cdecl RetObjetSonoreSwitchAnim(SND_tdxHandle indice, long toto);

#include "SCT/SectExt.h"
#include "GAM/Actions/MS_Micro.h"
#include "MTH/MTH_Real.h"
#include "SND/sndreal.h"

#include "SND/sndldbin.h"
#include "SND/Specif/PC_Sndldbin.h"

#define GAM_C_NB_RET_OBJECT_SOUND_SLOTS 13

long RetObjetSonoreXMusic(SND_tdxHandle indice)
{
	return 0;
}

long RetObjetSonoreYMusic(SND_tdxHandle indice)
{
	return 0;
}

long RetObjetSonoreZMusic(SND_tdxHandle indice)
{
	return 0;
}

long RetObjetSonoreVXMusic(SND_tdxHandle indice)
{
	return 0;
}

long RetObjetSonoreVYMusic(SND_tdxHandle indice)
{
	return 0;
}

long RetObjetSonoreVZMusic(SND_tdxHandle indice)
{
	return 0;
}

/* 0x00455060 */
unsigned char RetObjetSonoreREVERBMusic(SND_tdxHandle indice)
{
        return 0;
}

long RetObjetSonoreSwitchMusic(SND_tdxHandle indice,long toto)
{
	return 0;
}

#include "SIF/SifTypes.h"
#include "MEC/DNMSurSt.h"

#define ENGassert(param)

#include "GMT/GmtFunct.h"

/* 0x00409F50 */
long RetObjetSonoreXAnim(SND_tdxHandle indice)
{
    MTH3D_tdstVector stVertex;

    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix((HIE_tdxHandleToSuperObject)indice),&stVertex);
    return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xX));
}

long RetObjetSonoreYAnim(SND_tdxHandle indice)
{
    MTH3D_tdstVector stVertex;

    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix((HIE_tdxHandleToSuperObject)indice),&stVertex);
    return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xY));
}

long RetObjetSonoreZAnim(SND_tdxHandle indice)
{
    MTH3D_tdstVector stVertex;

    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix((HIE_tdxHandleToSuperObject)indice),&stVertex);
    return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xZ));
}
/* 0x00409FE0 */
long __cdecl RetObjetSonoreVXAnim(SND_tdxHandle indice)
{
    DNM_tdstDynamics *p_stDynamics;

    MTH3D_tdstVector stVertex;

    if( !M_GetMSHandle((HIE_tdxHandleToSuperObject)indice,Dynam) )
       return 0;
    if((p_stDynamics = fn_p_stDynamGetDynamics(M_GetMSHandle((HIE_tdxHandleToSuperObject)indice,Dynam))) == NULL)
		return 0;

	MTH3D_M_vCopyVector(&stVertex, DNM_M_pDynamicsGetPreviousSpeed(p_stDynamics));

    return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xX));
}
long __cdecl RetObjetSonoreVYAnim(SND_tdxHandle indice)
{
    DNM_tdstDynamics *p_stDynamics;

    MTH3D_tdstVector stVertex;

    if( !M_GetMSHandle((HIE_tdxHandleToSuperObject)indice,Dynam) )
       return 0;
    if((p_stDynamics = fn_p_stDynamGetDynamics(M_GetMSHandle((HIE_tdxHandleToSuperObject)indice,Dynam))) == NULL)
		return 0;

	MTH3D_M_vCopyVector(&stVertex, DNM_M_pDynamicsGetPreviousSpeed(p_stDynamics));

    return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xY));
}
long __cdecl RetObjetSonoreVZAnim(SND_tdxHandle indice)
{
    DNM_tdstDynamics *p_stDynamics;

    MTH3D_tdstVector stVertex;

    if( !M_GetMSHandle((HIE_tdxHandleToSuperObject)indice,Dynam) )
       return 0;
    if((p_stDynamics = fn_p_stDynamGetDynamics(M_GetMSHandle((HIE_tdxHandleToSuperObject)indice,Dynam))) == NULL)
		return 0;

	MTH3D_M_vCopyVector(&stVertex, DNM_M_pDynamicsGetPreviousSpeed(p_stDynamics));

	return (long)M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(stVertex.xZ));
}

unsigned char RetObjetSonoreREVERBAnim(SND_tdxHandle indice)
{
        return 0;
}

/* 0x0040A0A0 */
void __cdecl RetObjetSonoreExtraCoefAnim(SND_tdxHandle indice, SND_tduRefEvt evt, SndReal *pitch, SndReal *pan, SndReal *vol)
{
	DNM_tdstDynamics *p_stDynamics;

	MTH3D_tdstVector stVertex;
	SndReal rTmpPitch, rTmpVol, rTmpPan;

	rTmpPitch = C_SNDREAL_0;
	for (; pitch && rTmpPitch == C_SNDREAL_0;)
	{
		if( !M_GetMSHandle((HIE_tdxHandleToSuperObject)indice,Dynam) )
		{
			*pitch = C_SNDREAL_0;
			break;
		}
		if((p_stDynamics = fn_p_stDynamGetDynamics(M_GetMSHandle((HIE_tdxHandleToSuperObject)indice,Dynam))) == NULL)
		{
			*pitch = C_SNDREAL_0;
			break;
		}

		MTH3D_M_vCopyVector(&stVertex,DNM_M_pDynamicsGetPreviousSpeed(p_stDynamics));

		rTmpPitch = M_Fixed1616ToRealSnd(MTH_M_xRealToFixed16_16(MTH3D_M_xNormVector(&stVertex)));

		if (rTmpPitch > M_DoubleToRealSnd(200.0))
			rTmpPitch = M_DoubleToRealSnd(200.0);
		else
			if (rTmpPitch < M_DoubleToRealSnd(0.1))
				rTmpPitch = M_DoubleToRealSnd(0.1);
		*pitch = rTmpPitch >> 7;
	}

	rTmpVol = C_SNDREAL_0;
	for (; vol && rTmpVol ==  C_SNDREAL_0;)
	{

		rTmpVol = C_SNDREAL_1;

		if (rTmpVol > M_DoubleToRealSnd(127.0))
			rTmpVol = M_DoubleToRealSnd(127.0);
		else
			if (rTmpVol < C_SNDREAL_0)
				break;
		*vol = rTmpVol;
	}

	rTmpPan = C_SNDREAL_0;
	for (; pan && rTmpPan ==  C_SNDREAL_0;)
	{

		rTmpPan = C_SNDREAL_1;

		if (rTmpPan > M_DoubleToRealSnd(127.0))
			rTmpPan = M_DoubleToRealSnd(127.0);
		else
			if (rTmpPan < C_SNDREAL_0)
				break;
		*pan = rTmpPan;
	}
}

/* 0x0040A180 */
long __cdecl RetObjetSonoreSwitchAnim(SND_tdxHandle indice, long toto)
{
    SIF_eInfoTypeId eTypeId = (SIF_eInfoTypeId)toto;
    HIE_tdxHandleToSuperObject hCharacter;

    hCharacter = (HIE_tdxHandleToSuperObject)indice;
    switch( eTypeId )
    {

    case MATERIAL_INFO:
        {
            DNM_tdstReport   *p_stReport;
            struct DNM_stDynamics * p_stDynamics;
            unsigned long ulSurfState;
            DNM_tdstObstacle * p_stObstacle;
            GMT_tdxHandleToGameMaterial hGMT;

            if( M_GetMSHandle(hCharacter,Dynam) )
            {
               p_stDynamics = fn_p_stDynamGetDynamics(
                  M_GetMSHandle(hCharacter,Dynam));
                if (!p_stDynamics)
                    return 0;
                p_stReport = DNM_M_p_stDynamicsGetReport(p_stDynamics);
                ulSurfState = DNM_M_ulReportGetSurfaceState(p_stReport);

                if (DNM_M_bDynamicsIsGi(p_stDynamics) && (ulSurfState & C_WOT_ulCeiling))
                {
                    p_stObstacle = DNM_M_p_stReportGetCeil(p_stReport);
                    hGMT = DNM_M_hObstacleGetCollidedMaterial(p_stObstacle);
                    if (hGMT)
                        return (long)GMT_fn_hGetSoundMaterial(hGMT);
                    else
                        return 0;
                }

                else if (DNM_M_bDynamicsIsClimb(p_stDynamics) && (ulSurfState & C_WOT_ulWall))
                {
                    p_stObstacle = DNM_M_p_stReportGetWall(p_stReport);
                    hGMT = DNM_M_hObstacleGetCollidedMaterial(p_stObstacle);
                    if (hGMT)
                        return (long)GMT_fn_hGetSoundMaterial(hGMT);
                    else
                        return 0;
                }

                else if (ulSurfState & C_WOT_ulGround)
                {
                    p_stObstacle = DNM_M_p_stReportGetGround(p_stReport);
                    hGMT = DNM_M_hObstacleGetCollidedMaterial(p_stObstacle);
                    if (hGMT)
                        return (long)GMT_fn_hGetSoundMaterial(hGMT);
                    else
                        return 0;
                }
                else
                    return 0;
            }
            else
            {
                return 0;
            }
        }
        break;
    case NB_INFO_TYPES:
        return 0;
        break;
    default:
        return 0;
        break;
    }
}
/* 0x0040A1F0 */
SndBool __cdecl RetObjetSonoreLinkAnim(SND_tdxHandle objet, SND_tdxHandle micro)
{
    HIE_tdxHandleToSuperObject hObjectSector,hMicroSector,hSuperObj;
    unsigned long ulI;
    SECT_tdxHandleOfElementLstSoundInteraction hSoundList;

    hObjectSector=fn_h_SectInfoGetCurrentSector( M_GetMSHandle(((HIE_tdxHandleToSuperObject)objet),SectInfo) );
    hSuperObj = M_GetSuperObject(fn_hReturnHandleMicroFromIndex(micro));

    if ((void *)objet == g_stEngineStructure.g_hMainActor)
        return TRUE;

    hMicroSector = fn_h_SectInfoGetCurrentSector(
        M_GetMSHandle(hSuperObj, SectInfo));
    if (hObjectSector == hMicroSector)
        return TRUE;
     SECT_M_ForEachSoundNodeInSoundInteractionList(hMicroSector,hSoundList,ulI)
     {

        if( SECT_GetSectorInSoundList(hSoundList)==hObjectSector )
           return (SCT_fn_lGetVolumeInSoundList(hSoundList)!=C_MSMicro_MinVolume);
     }
     return TRUE;
}
/* music and menu sounds: every micro hears them */
static SndBool RetObjetSonoreLinkMusic(SND_tdxHandle indice, SND_tdxHandle micro)
{
    return TRUE;
}

/* 0x0040A280 */
void __cdecl RetObjetInfoAnim(SND_tdxHandle indice, char *pszBuffer, long iSize)
{
    HIE_tdstSuperObject *hObj = (HIE_tdstSuperObject *)indice;
    struct tdstEngineObject_ *p_stEngine;

    if (hObj == (void *)-1)
    {
        strncpy(pszBuffer, "Ghost Object", iSize);
        return;
    }
    p_stEngine = (struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(hObj);
    strncpy(pszBuffer, "Perso:", iSize);
    if (HIE_fn_ulGetSuperObjectType(hObj) == HIE_C_ulActor)
    {
        if (!fn_ucIsAnAlwaysObject(p_stEngine))
        {
            if (p_stEngine->h_Brain != NULL)
                strncat(pszBuffer, "", iSize - strlen(pszBuffer));
            else
                strncat(pszBuffer, "no intelligence", iSize - strlen(pszBuffer));
        }
        else
        {
            strncat(pszBuffer, "Always", iSize - strlen(pszBuffer));
        }
    }
}
/* 0x0040A350 */
void __cdecl RetObjetSonoreExtraCoefMusic(SND_tdxHandle indice, SND_tduRefEvt evt,
                                          SndReal *pitch, SndReal *pan, SndReal *vol)
{
    struct tdstEngineObject_ *p_stEngineMicro;
    MTH3D_tdstVector stMicroPosition;

    (void)indice; (void)evt; (void)pitch; (void)pan;
    if (vol == NULL)
        return;
    p_stEngineMicro = fn_p_stGetFirstEngineObjectInMicroList();
    if (p_stEngineMicro != NULL && p_stEngineMicro->h_3dData != NULL)
    {
        struct HIE_tdstSuperObject_ *hSO = M_GetSuperObject(p_stEngineMicro);
        POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSO), &stMicroPosition);
    }
    *vol = C_SNDREAL_1;
}

void RetObjetInfoMusic(SND_tdxHandle obj, char *str, long size_str)
{
    strncpy(str, "music ???", size_str);
}
void RetObjetInfoMenu(SND_tdxHandle obj, char *str, long size_str)
{
    strncpy(str, "menu ???", size_str);
}

/* 0x0040a3e0 */
void __cdecl fn_lInitSoundForAnim(void)
{
    tdstAllRetObjectSound st_pfnRetObjectSound;

    memset(&st_pfnRetObjectSound,0,sizeof(st_pfnRetObjectSound));
    st_pfnRetObjectSound.X = RetObjetSonoreXAnim;
    st_pfnRetObjectSound.Y = RetObjetSonoreYAnim;
    st_pfnRetObjectSound.Z = RetObjetSonoreZAnim;
    st_pfnRetObjectSound.VX = RetObjetSonoreVXAnim;
    st_pfnRetObjectSound.VY = RetObjetSonoreVYAnim;
    st_pfnRetObjectSound.VZ = RetObjetSonoreVZAnim;
    st_pfnRetObjectSound.REVERB = RetObjetSonoreREVERBAnim;
    st_pfnRetObjectSound.ExtraCoef = RetObjetSonoreExtraCoefAnim;
    st_pfnRetObjectSound.Switch = RetObjetSonoreSwitchAnim;
    st_pfnRetObjectSound.MicroLink = RetObjetSonoreLinkAnim;

    g_lSoundVolumeLineSound=SND_fn_lAddVolumeLineSound();
    g_lSoundObjectTypeAnim = SND_fn_lAddObjectTypeSound2(&st_pfnRetObjectSound,g_lSoundVolumeLineSound);
    SND_fn_vSetInfoForTypeSound(g_lSoundObjectTypeAnim,RetObjetInfoAnim);

    memset(&st_pfnRetObjectSound,0,sizeof(st_pfnRetObjectSound));

    st_pfnRetObjectSound.X = RetObjetSonoreXMusic;
    st_pfnRetObjectSound.Y = RetObjetSonoreYMusic;
    st_pfnRetObjectSound.Z = RetObjetSonoreZMusic;
    st_pfnRetObjectSound.VX = RetObjetSonoreVXMusic;
    st_pfnRetObjectSound.VY = RetObjetSonoreVYMusic;
    st_pfnRetObjectSound.VZ = RetObjetSonoreVZMusic;
    st_pfnRetObjectSound.REVERB = RetObjetSonoreREVERBMusic;
    st_pfnRetObjectSound.ExtraCoef = RetObjetSonoreExtraCoefMusic;
    st_pfnRetObjectSound.Switch = RetObjetSonoreSwitchMusic;
    st_pfnRetObjectSound.MicroLink = RetObjetSonoreLinkMusic;

    g_lSoundVolumeLineMusic=SND_fn_lAddVolumeLineSound();
    g_lSoundObjectTypeMusic = SND_fn_lAddObjectTypeSound2(&st_pfnRetObjectSound,g_lSoundVolumeLineMusic);
    SND_fn_vSetInfoForTypeSound(g_lSoundObjectTypeMusic,RetObjetInfoMusic);

    memset(&st_pfnRetObjectSound,0,sizeof(st_pfnRetObjectSound));

    st_pfnRetObjectSound.X = RetObjetSonoreXMusic;
    st_pfnRetObjectSound.Y = RetObjetSonoreYMusic;
    st_pfnRetObjectSound.Z = RetObjetSonoreZMusic;
    st_pfnRetObjectSound.VX = RetObjetSonoreVXMusic;
    st_pfnRetObjectSound.VY = RetObjetSonoreVYMusic;
    st_pfnRetObjectSound.VZ = RetObjetSonoreVZMusic;
    st_pfnRetObjectSound.REVERB = RetObjetSonoreREVERBMusic;
    st_pfnRetObjectSound.ExtraCoef = RetObjetSonoreExtraCoefMusic;
    st_pfnRetObjectSound.Switch = RetObjetSonoreSwitchMusic;
    st_pfnRetObjectSound.MicroLink = RetObjetSonoreLinkMusic;

    g_lSoundObjectTypeMenu = SND_fn_lAddObjectTypeSound2(&st_pfnRetObjectSound,g_lSoundVolumeLineSound);
    SND_fn_vSetInfoForTypeSound(g_lSoundObjectTypeMenu,RetObjetInfoMenu);

    SND_fn_vSetRollOffFunctionForTypeSound(g_lSoundObjectTypeAnim,fn_bRetRollOffFactor);

	memset (ga_pstBlockEventSlotMemory , 0 ,GAM_C_NBLOCKEVENTSLOTNUMBER * sizeof(SND_tdstBlockEvent*));
	return;
}

/* 0x0040A5A0 */
void GAM_fn_lSaveBlockEventSlotMemory(SND_tdstBlockEvent *_p_stBlockEvent,unsigned long _ulIndex)
{
	ENGassert(_ulIndex < GAM_C_NBLOCKEVENTSLOTNUMBER);
	ga_pstBlockEventSlotMemory [_ulIndex] = _p_stBlockEvent;
}

/* 0x0040A5B0 */
SND_tdstBlockEvent *GAM_p_stGetBlockEventSlotMemory(unsigned long _ulIndex)
{
	ENGassert(_ulIndex < GAM_C_NBLOCKEVENTSLOTNUMBER);
	return ga_pstBlockEventSlotMemory [_ulIndex];
}
