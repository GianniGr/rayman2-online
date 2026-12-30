#define D_SectInfo_StructureDefine
#include "GAM.h"
#include "MMG/Specif/PC_DscFile.h"
#include "HIE/HieSpObj.h"
#include "SCT/Sector.h"
#include "MTH/MTH3D.h"
#include "POS.h"
#include "GAM/Always.h"
#include "GAM/InitEnum.h"
#include "ERM/CpaError.h"
#include "GAM/Actions/MSlight.h"

#include "GAM/Actions/SectInfo.h"

/* 0x004FF764 */
HIE_tdstSuperObject *g_hCharacterLauchingSoundEvents;

#include "GAM/Specif/PC_Init.h"
/* 0x004FF760 */
GAM_PC_tdstMapLinkPos *gs_hFirstSubMapPosition;

#include "GAM/GameEng.h"
#include "SPO/HieExt.h"
ACP_tdxBool __cdecl fn_bIsInFix(struct tdstEngineObject_ *p_stObject);

void __cdecl SECT_fn_vSetCharacterPointerInCharacterList(
                                                 SECT_tdxHandleOfElementLstCharacter hCharacterElement,
                                                 HIE_tdxHandleToSuperObject hSectorSuperObject
                                                 )
{
  hCharacterElement->hPointerOfCharacter= hSectorSuperObject;
}

void __cdecl SECT_fn_vSetHandleOfLightsInDNMLightsList(
                                               SECT_tdxHandleOfElementLstDNMLights hDNMLightsElement,
                                               struct GLI_tdstLight_ *hDNMLights
                                               )
{
  hDNMLightsElement->hDNMLights= hDNMLights;
}

void __cdecl fn_vSectInfoSavedValueSAI(MS_tdxHandleToSectInfo hSectInfo)
{
    (void)hSectInfo;
}

void __cdecl fn_vSectInfoCopyClone(struct tdstEngineObject_ *_p_stObjectDest, struct tdstEngineObject_ *_p_stObjectSrc)
{
    (void)_p_stObjectDest;
    (void)_p_stObjectSrc;
}

#define C_xCorrectionVector MTH_C_Inv5

#include "GAM/Actions/StdGame.h"
#include "GAM/AlwAct.h"
#include "SCT/SectExt.h"

#include "GAM/PlayAnim.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"

#include "GAM/Actions/3dData.h"
#include "GAM/ZeMem.h"
#include "GAM/Actions/Specif/PC_SectInfo.h"
#include "GAM/Objinit.h"
#include "MMG/Specif/PC_SNAReloc.h"

void __cdecl fn_vInsertLightInSectorList(HIE_tdxHandleToSuperObject hSector, HIE_tdxHandleToSuperObject hCharacter);

unsigned long __cdecl fn_ulSectInfoSizeOf(void)
{
	return(sizeof(struct tdstSectInfo_));
}

void __cdecl fn_vSectInfoAlloc(struct tdstEngineObject_ *p_stObject)
{
	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_SectInfo!=NULL)
		M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

	p_stObject->h_SectInfo = fn_h_SectInfoRealAlloc();
}

/* 0x00412330 */
MS_tdxHandleToSectInfo __cdecl fn_h_SectInfoRealAlloc(void)
{
	MS_tdxHandleToSectInfo h_SectInfo;

	h_SectInfo = (MS_tdxHandleToSectInfo)M_p_GameMallocInHLM(fn_ulSectInfoSizeOf());
	h_SectInfo->hNodeInSector = SECT_fn_hCreateElementLstCharacter();
	return(h_SectInfo);
}

void __cdecl fn_vSectInfoFree(struct tdstEngineObject_ *p_stObject)
{
	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_SectInfo==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	M_GameFreeInHLM(p_stObject->h_SectInfo);
}

ACP_tdxBool __cdecl fn_bIsInFix(struct tdstEngineObject_ *p_stObject)
{
    unsigned char ucIndex;

    for (ucIndex = 0; (unsigned long)ucIndex < SNA_g_stFixInfo.ulNbFixObject; ucIndex++)
        if (SNA_g_stFixInfo.a_ulFixObject[ucIndex] == (uintptr_t)p_stObject)
            return TRUE;
    return FALSE;
}

void __cdecl fn_vSectInfoInit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
	MTH3D_tdstVector *p_stV;
	HIE_tdxHandleToSuperObject	h_SO;
	MS_tdxHandleToMSLight hLight;

	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_SectInfo==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	/* 0x00412473 */
	if ((fn_bIsInFix(p_stObject) == 0 && SNA_fn_ucGetLoadType() == 2) ||
	    (fn_bIsInFix(p_stObject) != 0 && SNA_fn_ucGetLoadType() == 4) ||
	    (SNA_fn_ucGetLoadType() == 1 || SNA_fn_ucGetLoadType() == 0))
	{

		switch(eObjectInit)
		{
		case OTI_MapLoaded:
			p_stObject->h_SectInfo->hCurrentSector = NULL;
			fn_vSectInfoSavedValueSAI(p_stObject->h_SectInfo);
		case OTI_LoadSavedGame:
		case OTI_ReinitTheMap:
		case OTI_PlayerDead:
			if (M_GetSuperObject(p_stObject)!=NULL)
			{
				p_stV = POS_fn_p_stGetTranslationVector(fn_p_st3dDataGetMatrix(p_stObject->h_3dData));
				fn_vSectInfoInitForSingleCharacter(M_GetSuperObject(p_stObject),p_stV);
				MTH3D_M_vCopyVector(&p_stObject->h_SectInfo->stPreviousPosition,p_stV);
			}
			break;

		case OTI_AlwaysCreated:
			if (M_GetSuperObject(p_stObject)!=NULL)
			{
				h_SO  = M_GetSuperObject(p_stObject);
				p_stV = POS_fn_p_stGetTranslationVector (HIE_fn_hGetSuperObjectGlobalMatrix(h_SO));
				fn_vInsertObjectInSectorList(p_stObject->h_SectInfo->hCurrentSector,h_SO);
				SECT_fn_vSetCharacterPointerInCharacterList(p_stObject->h_SectInfo->hNodeInSector, h_SO);
				MTH3D_M_vCopyVector(&p_stObject->h_SectInfo->stPreviousPosition,p_stV);
				if( (hLight = M_GetMSHandle(h_SO,MSLight)) != 0 )
				{
					SECT_fn_vSetHandleOfLightsInDNMLightsList(
						fn_hMSLightGetLightNodeInSector(hLight),
						fn_p_stMSLightGetLight(hLight)
					);
				}
			}
			break;

		default:
			break;
		}
	}
}
void fn_vSectInfoDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit)
{
	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_SectInfo==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

    switch (eObjectInit)
    {
    case OTI_MapLoaded:
    case OTI_ReinitTheMap:
    case OTI_LoadSavedGame:
    case OTI_AlwaysCreated:
    case OTI_PlayerDead:
        if (M_GetSuperObject(p_stObject))
        {
            fn_vRemoveObjectInSectorList(M_GetSuperObject(p_stObject));
        }
        break;
    default:
        break;
    }
}

void __cdecl fn_vSectInfoInitForSingleCharacter(HIE_tdxHandleToSuperObject hCharacter, struct MTH3D_tdstVector_ *hPosition)
{
    HIE_tdxHandleToSuperObject testSO;
    MS_tdxHandleToSectInfo hSectInfo;
    MS_tdxHandleToMSLight hLight;

    /* 0x00412670 */
    if ((fn_bIsInFix((struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(hCharacter)) != 0
            || SNA_fn_ucGetLoadType() != 2)
        && (fn_bIsInFix((struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(hCharacter)) == 0
            || SNA_fn_ucGetLoadType() != 4)
        && (SNA_fn_ucGetLoadType() != 1 && SNA_fn_ucGetLoadType() != 0))
        return;

    hSectInfo = M_GetMSHandle(hCharacter,SectInfo);

    testSO = (HIE_tdxHandleToSuperObject)SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,hPosition);
    hSectInfo->hCurrentSector = testSO ? testSO
        : HIE_fn_hGetChildNumber(SECT_hFatherSector, HIE_fn_lGetNumberOfChildren(SECT_hFatherSector) - 1);

    SECT_fn_vSetCharacterPointerInCharacterList(hSectInfo->hNodeInSector, hCharacter);

    if( (hLight = M_GetMSHandle(hCharacter,MSLight)) != 0 )
    {
        SECT_fn_vSetHandleOfLightsInDNMLightsList(fn_hMSLightGetLightNodeInSector(hLight),
            fn_p_stMSLightGetLight(hLight));
    }

    fn_vInsertObjectInSectorList(hSectInfo->hCurrentSector, hCharacter);
}

/* 0x00412740 */
void __cdecl fn_vInsertObjectInSectorList(HIE_tdxHandleToSuperObject hSector, HIE_tdxHandleToSuperObject hCharacter)
{

    tdstSectInfo * p_stSectInfo;

    p_stSectInfo = M_GetMSHandle(hCharacter,SectInfo);
    SECT_fn_vIsolateCharListNode(p_stSectInfo->hNodeInSector);

    if( fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hCharacter,StandardGame))!=0 )
        SECT_fn_vAddHeadCharListNode(hSector,p_stSectInfo->hNodeInSector);
    else
        SECT_fn_vAddTailCharListNode(hSector,p_stSectInfo->hNodeInSector);

    if( M_GetMSHandle(hCharacter,MSLight) )
        fn_vInsertLightInSectorList(hSector,hCharacter);
}

/* 0x004127a0 */
void __cdecl fn_vInsertLightInSectorList(HIE_tdxHandleToSuperObject hSector, HIE_tdxHandleToSuperObject hCharacter)
{
    MS_tdxHandleToMSLight hMSLight;

    hMSLight = M_GetMSHandle(hCharacter,MSLight);

    if (fn_bMSLightGetLocalLight(hMSLight))
    {

        if (fn_bMSLightGetOnlyLocalLight(hMSLight))
            hCharacter->ulFlags |= HIE_C_Flag_ExcluLight;
        else
            hCharacter->ulFlags &= ~HIE_C_Flag_ExcluLight;
        return;
    }
    SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(hMSLight));
    SECT_fn_vAddTailDNMLightsListNode(hSector, fn_hMSLightGetLightNodeInSector(hMSLight));
}

void __cdecl fn_vRemoveObjectInSectorList(HIE_tdxHandleToSuperObject hCharacter)
{
    SECT_fn_vIsolateCharListNode(M_GetMSHandle(hCharacter,SectInfo)->hNodeInSector);
    if( M_GetMSHandle(hCharacter,MSLight) )
    {
        SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(M_GetMSHandle(hCharacter,MSLight)));
    }
}

/* 0x00412850 */
HIE_tdxHandleToSuperObject __cdecl GAM_fn_hGetCurrentSector(HIE_tdxHandleToSuperObject _hCharacter)
{
	if( HIE_fn_ulGetSuperObjectType(_hCharacter) != HIE_C_ulActor )
		return NULL;
	if( !M_GetMSHandle(_hCharacter,SectInfo) )
		return NULL;
	return fn_h_SectInfoGetCurrentSector(M_GetMSHandle(_hCharacter,SectInfo));
}
#include "SND/SND.h"
#include "SND/sound3D.h"
#include "GAM/Micros.h"

void fn_vSectInfoLaunchEventsFromS1ToS2(HIE_tdxHandleToSuperObject _hSector1,HIE_tdxHandleToSuperObject _hSector2)
{
	unsigned long  ulI;
	SCT_tdxHandleOfLstSoundEvent hSoundEventList;
	SND_tduRefEvt stEvent;

	SCT_M_ForEachSoundEventNodeInSoundEventList(_hSector2,hSoundEventList,ulI)
	{
		if( SCT_fn_hGetSectorInSoundEventList(hSoundEventList) == _hSector1 ||
			SCT_fn_hGetSectorInSoundEventList(hSoundEventList) == NULL)
		{

			stEvent.pstPtr = SCT_fn_uGetSoundEventInSoundEventList(hSoundEventList);
			SND_fn_lSendRequestSound( SND_C_OBJET_FANTOME,g_lSoundObjectTypeMusic,stEvent,0,NULL);
		}
	}
}

void GAM_fn_vSectInfoTestChangeSectorForCharacter(HIE_tdxHandleToSuperObject _hCharacter)
{
	tdstSectInfo * p_stSectInfo;
	MTH3D_tdstVector stCurrentPosition;
	HIE_tdxHandleToSuperObject hSector,hPreviousSector;

	MTH3D_tdstVector stCurrentRaisedPosition,stPreviousRaisedPosition;
	MTH3D_tdstVector stAdding;

	MTH3D_tdstVector a2_stColons[2];

	POS_fn_vGetRotationMatrix(HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter),a2_stColons,a2_stColons+1,&stAdding);
	MTH3D_M_vMulScalarVector(&stAdding,C_xCorrectionVector,&stAdding);

	p_stSectInfo = M_GetMSHandle(_hCharacter,SectInfo);
	POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter),&stCurrentPosition);
	hSector = p_stSectInfo->hCurrentSector;
	hPreviousSector = p_stSectInfo->hCurrentSector;
	MTH3D_M_vCopyVector(&stCurrentRaisedPosition,&stCurrentPosition);
	MTH3D_M_vCopyVector(&stPreviousRaisedPosition,&p_stSectInfo->stPreviousPosition);
	MTH3D_M_vAddVector(&stCurrentRaisedPosition,&stCurrentRaisedPosition,&stAdding);
	MTH3D_M_vAddVector(&stPreviousRaisedPosition,&stPreviousRaisedPosition,&stAdding);
	SCT_fn_vTestChangeSectorWithHistory(
		&stPreviousRaisedPosition,
		&stCurrentRaisedPosition,
		&hSector);
	if( hSector!=p_stSectInfo->hCurrentSector )
	{
		ACP_tdxBool bOnInactivedSector;

		if( _hCharacter == g_hCharacterLauchingSoundEvents)
			fn_vSectInfoLaunchEventsFromS1ToS2(p_stSectInfo->hCurrentSector,hSector);
		p_stSectInfo->hCurrentSector = hSector;

		if( !fn_ucIsAnAlwaysObject((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(_hCharacter)) &&
			!fn_bGetIfCharacterIsInAlwaysActiveCharacterList(_hCharacter) )
		{
			bOnInactivedSector = (ACP_tdxBool) (p_stSectInfo->hCurrentSector != g_hSOCurrentMainSector);
			if( bOnInactivedSector )
			{
				SECT_tdxHandleOfElementLstActivityInteraction hActivityList;
				HIE_tdxHandleToSuperObject hChildSector;
				long i;

				SECT_M_ForEachActivityNodeInActivityInteractionList(g_hSOCurrentMainSector,hActivityList,i)
				{
					hChildSector = SECT_GetSectorInActivityList(hActivityList);
					if( hChildSector == p_stSectInfo->hCurrentSector )
					{
						bOnInactivedSector = FALSE;
						break;
					}
				}
				if( bOnInactivedSector )
				{
					HIE_fn_vIsolate(_hCharacter);
					if( fn_ucStandardGameGetPlatFormType(M_GetMSHandle(_hCharacter,StandardGame))!=0 )
					{
						HIE_fn_vSuperObjectAddHead(gp_stInactiveDynamicWorld,_hCharacter);
					}
					else
					{
						HIE_fn_vSuperObjectAddTail(gp_stInactiveDynamicWorld,_hCharacter);
					}
          M_UnactivateObject((struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(_hCharacter));
				}
			}
		}

		fn_vInsertObjectInSectorList(
			p_stSectInfo->hCurrentSector,_hCharacter);
		if( _hCharacter==g_stEngineStructure.g_hMainActor )
			fn_vInitObjectsWhenPlayerChangeSector(_hCharacter,p_stSectInfo->hCurrentSector,hPreviousSector);
	}
	MTH3D_M_vCopyVector(&p_stSectInfo->stPreviousPosition,&stCurrentPosition);
}

/* 0x00412BA0 */
POS_tdstCompletePosition *__cdecl GAM_fn_hGetSubMapPosition(long lSubMap, long lEntry)
{
    long lSubMapNumber;
    GAM_PC_tdstMapLinkPos *p_stLink;

    lSubMapNumber = GAM_M_MakeSubMapNumber(lSubMap, lEntry);
    for (p_stLink = gs_hFirstSubMapPosition; p_stLink != NULL; p_stLink = p_stLink->p_stNext)
    {
        if (p_stLink->lSubMapNumber == lSubMapNumber)
            return p_stLink->p_stPosition;
    }
    return NULL;
}

/* 0x00419B90 */
HIE_tdxHandleToSuperObject __cdecl fn_h_SectInfoGetCurrentSector(MS_tdxHandleToSectInfo h_SectInfo)
{
	return(h_SectInfo->hCurrentSector);
}

void __cdecl fn_vSectInfoSetCurrentSector(MS_tdxHandleToSectInfo h_SectInfo,HIE_tdxHandleToSuperObject hCurrentSector)
{
	h_SectInfo->hCurrentSector = hCurrentSector;
}
