#include "GAM.h"
#include "MMG/Specif/PC_DscFile.h"
#include "GAM/InitEnum.h"
#include "GAM/Family.h"
#include "GAM/Micros.h"
#include "GAM/PlayAnim.h"
#include "SND/SND.h"
#include "ERM/CpaError.h"
#include "GLI/matstack.h"
#include "SAI/SAI.h"
#include <string.h>
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"
#include "GAM/Actions/StdGame.h"

#include "GAM/Always.h"
#include "GAM/ZeMem.h"

#define ENGassert(param)
#include "GAM/Actions/SectInfo.h"

/* 0x00403290 */
void fn_vInitAllObjectsWhenNewGameStart(void)
{
}

#include "GAM/ToolCam.h"

#define HIE_C_ulMaskSuperObjOrNoAction  0x101

#include "SPO/HieExt.h"
#include "MEC.h"

#include "SPO/HieMtStk.h"
#include "HIE/HieSpObj.h"

#include "SCT/Sector.h"


#include "SCT/SectExt.h"

/* 0x00453080 */
ACP_tdxBool __cdecl fn_bIsInFix(struct tdstEngineObject_ *p_stObject);
void __cdecl fn_vDestroyAllHierarchy(HIE_tdxHandleToSuperObject p_stSuperObject)
{
    HIE_tdxHandleToSuperObject p_stChild,p_stNextChild;
    long i;

    HIE_M_ForEachMovingChildOf(p_stSuperObject,p_stChild,p_stNextChild,i)
    {
        fn_vDestroyAllHierarchy(p_stChild);
    }

    HIE_fn_vIsolate(p_stSuperObject);

	switch (HIE_fn_ulGetSuperObjectType(p_stSuperObject))
	{
	case HIE_C_ulActor:
		if (!fn_ucIsAnAlwaysObject(M_GetEngineObject(p_stSuperObject)))
		{

			if (fn_bIsInFix(M_GetEngineObject(p_stSuperObject)) || SNA_fn_ucGetLoadType() == 1)
				fn_vDesinitOneObject(M_GetEngineObject(p_stSuperObject),OTI_MapLoaded);
			else
				fn_p_stFreeEngineSuperObject(p_stSuperObject);
		}
		break;
	}
}

#include "GAM/Actions/3dData.h"

/* 0x005115D0 */
HIE_tdstSuperObject *__cdecl fn_p_stFreeEngineSuperObject(HIE_tdstSuperObject *p_stSuperObject)
{
    struct tdstEngineObject_ *p_stObject;

    p_stObject = (struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(p_stSuperObject);
    if (HIE_fn_ulGetSuperObjectType(p_stSuperObject) == HIE_C_ulActor)
    {
        fn_p_stFreeEngineObject(p_stObject);
        HIE_fn_vDestroySuperObject(p_stSuperObject);
        return p_stSuperObject;
    }
    M_GameWarningError(E_uwGameFreeEngineSuperObjectNoCharacter);
    return p_stSuperObject;
}

struct tdstEngineObject_ *__cdecl fn_p_stFreeEngineObject(struct tdstEngineObject_ *p_stObject)
{
    long i;

    for (i=sizeof(tdstEngineObject)/sizeof(void*)-1;i>=0;i--)
        if (M_VoidMiniStructurePointer(p_stObject,i)!=NULL)
            g_a_stStructureHandleFunction[i].p_fn_vFreeFunction(p_stObject);

    fn_vGameFreeInHLM(p_stObject);
    return (struct tdstEngineObject_ *)0;
}

void __cdecl fn_vInitOneObject(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjIniType)
{
	long i;

	if (p_stObject->h_3dData==NULL||p_stObject->h_StandardGame==NULL)
		M_GameFatalError(E_uwGameInitDesinitOneObjectNullPointer);

	if (M_ObjectGetFamilyType(p_stObject)==C_InvalidObjectType)
		M_GameInformationError(E_uwGameInitOneObjectInvalidObject);

	M_ForAllMiniStructureExceptNULL(p_stObject,i)
	{
		g_a_stStructureHandleFunction[i].p_fn_vInitFunction(p_stObject,eObjIniType);
	}
	if (eObjIniType==OTI_MapLoaded)
		fn_vAllSecondPassAreDone(p_stObject->h_StandardGame);

}

void __cdecl fn_vDesinitOneObject(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjIniType)
{
	long i;

	if (p_stObject->h_3dData==NULL||p_stObject->h_StandardGame==NULL)
		M_GameFatalError(E_uwGameInitDesinitOneObjectNullPointer);

	if (M_ObjectGetFamilyType(p_stObject)==C_InvalidObjectType)
		M_GameInformationError(E_uwGameInitOneObjectInvalidObject);

	M_ForAllMiniStructureExceptNULL(p_stObject,i)
	{
		g_a_stStructureHandleFunction[i].p_fn_vDesinitFunction(p_stObject,eObjIniType);
	}
}

/* 0x00405FA0 */
void __cdecl fn_vForceActiveAnObject(struct tdstEngineObject_ *p_stObject)
{
    struct MTH3D_tdstVector_  hPosition;
    POS_tdstCompletePosition *hMatrix;
    HIE_tdxHandleToSuperObject hFather;

    hFather = HIE_fn_hGetSuperObjectFather( M_GetSuperObject(p_stObject) );
    if( hFather == gp_stInactiveDynamicWorld )
    {
        if( fn_ucStandardGameGetPlatFormType(M_GetMSHandle(M_GetSuperObject(p_stObject),StandardGame))!=0 )
        {
            HIE_fn_vSuperObjectAddHead(gp_stDynamicWorld,M_GetSuperObject(p_stObject));
        }
        else
        {
            HIE_fn_vSuperObjectAddTail(gp_stDynamicWorld,M_GetSuperObject(p_stObject));
        }
    }

    M_CheckPointer(HIE_fn_hGetSuperObjectFather(M_GetSuperObject(p_stObject)));

    hMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(HIE_fn_hGetSuperObjectFather(M_GetSuperObject(p_stObject)));
    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectMatrix(M_GetSuperObject(p_stObject)), &hPosition);
    POS_fn_vMulMatrixVertex(&hPosition, hMatrix, &hPosition);
    fn_vSectInfoInitForSingleCharacter(M_GetSuperObject(p_stObject), &hPosition);
    fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 1);
    M_ActivateObject(p_stObject);

    {
        fn_v3dDataSetStartTime(p_stObject->h_3dData, g_stEngineStructure.stEngineTimer.ulCurrentTimerCount);
        fn_v3dDataSetTimePreviousFrame(p_stObject->h_3dData, g_stEngineStructure.stEngineTimer.ulCurrentTimerCount);
    }

    if (fn_p_st3dDataGetCurrentFrame(p_stObject->h_3dData)->p_stArrayOfElts3d == NULL)
    {
        tdstAnim3d *p_stCurrentAnim;

        ENGassert(fn_h3dDataGetCurrentState(p_stObject->h_3dData) != NULL);
        if (fn_h3dDataGetCurrentState(p_stObject->h_3dData))
        {
            p_stCurrentAnim = fn_h3dDataGetCurrentState(p_stObject->h_3dData)->p_stAnim;
            if (p_stCurrentAnim)
            {
                fn_p_st3dDataGetCurrentFrame(p_stObject->h_3dData)->p_stAnim = NULL;
                fn_vAllocArrayOfElts3d(p_stObject->h_3dData, p_stCurrentAnim->ucMaxNumberOfElements);
            }
        }

        fn_p_st3dDataGetCurrentFrame(p_stObject->h_3dData)->p_stAnim = NULL;
    }
}

void __cdecl fn_vDesactiveAnObject(struct tdstEngineObject_ *p_stObject)
{
    PLA_fn_vDesInitAllChildOfCharacter(M_GetSuperObject(p_stObject), p_stObject);
    SND_fn_vKillObjectSound2((SND_tdxHandle)M_GetSuperObject(p_stObject), g_lSoundObjectTypeAnim);

    if (!fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame) && M_ObjectIsActivable(p_stObject))
    {
        fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 0);
        fn_vStandardGameSetIsDesactivateAtAll(p_stObject->h_StandardGame, 0);
        M_UnactivateObject(p_stObject);
    }
}

void __cdecl fn_vKillEngineObjectNotAlways(struct tdstEngineObject_ *p_stObject)
{
    PLA_fn_vDesInitAllChildOfCharacter(M_GetSuperObject(p_stObject), p_stObject);

    if (!fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame))
    {

        fn_vStandardGameSetIsDesactivateAtAll(p_stObject->h_StandardGame, 1);

        if (fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_NeverBackWhenTaken)
            fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 0);
        else
            fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 1);

        if (fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_Always)
            fn_vInitOneObject(p_stObject,OTI_Always);
        else
            M_UnactivateObject(p_stObject);
    }

    SND_fn_vKillObjectSound2((SND_tdxHandle)M_GetSuperObject(p_stObject), g_lSoundObjectTypeAnim);
}

void fn_vKillEngineObjectOrAlwaysByPointer(struct tdstEngineObject_ *p_stObject)
{
	if (M_ObjectGetFamilyType(p_stObject)!=C_InvalidObjectType)
	{
		if (M_ObjectGetPersonalType(p_stObject)>=C_AlwaysObjectType)
			fn_vKillAlwaysByPersonalType(M_ObjectGetPersonalType(p_stObject));
		else
			fn_vKillEngineObjectNotAlways(p_stObject);
	}
	else
		M_GameWarningError(E_uwGameKillOneEngineObjectInvalid);
}

/* 0x004062F0 */
void __cdecl fn_vInitAllObjectsWhenMapJustLoaded(void)
{
    HIE_fn_vInitMatrixStack();
    fn_vInitAllObjectTree(OTI_MapLoaded, gp_stDynamicWorld);
    fn_vInitAlwaysModel(OTI_MapLoaded);
}

/* 0x00406310 */
void fn_vInitAllObjectsWorld(enum tdeObjectTreeInit_ eObjIniType)
{
    fn_vInitAllObjectTree(eObjIniType, gp_stDynamicWorld);
    fn_vInitAllObjectTree(eObjIniType, gp_stInactiveDynamicWorld);
}

/* 0x00406340 */
void __cdecl fn_vInitAllObjectsWhenSavedGameJustLoaded(void)
{
    HIE_fn_vInitMatrixStack();
    fn_vInitAllObjectsWorld(OTI_LoadSavedGame);
    fn_vInitAlwaysModel(OTI_LoadSavedGame);
}

void __cdecl fn_vReInitActorsWhenSectorBecomesActive(HIE_tdxHandleToSuperObject _hSector)
{
	SECT_tdxHandleOfElementLstCharacter hCharacterList,hNextCharacterList;
	HIE_tdxHandleToSuperObject hTreatCharacter;
	tdstEngineObject *p_stTreatObject;
	long j;

	SECT_M_ForEachXMovingCharListInSector(_hSector,hCharacterList,hNextCharacterList,j)
	{
		hTreatCharacter = SECT_GetCharacterInList(hCharacterList);
		p_stTreatObject = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(hTreatCharacter);
		if(
			(fn_bf1StandardGameGetIsDesactivateAtAll(p_stTreatObject->h_StandardGame)
			 && ((fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stTreatObject->h_StandardGame) == OI_WhenPlayerGoOutOfActionZone)
				 ||
				 (fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stTreatObject->h_StandardGame) == OI_Always)
				)
			)
			||
			(!fn_bf1StandardGameGetIsDesactivateAtAll(p_stTreatObject->h_StandardGame)
			 && (fn_eStandardGameGetInitFlagWhenOutOfZone(p_stTreatObject->h_StandardGame) == OI_WhenPlayerGoOutOfActionZone)
			)
		   )
		{
			if( !fn_ucIsAnAlwaysObject(p_stTreatObject)
              )
				fn_vInitOneObject(p_stTreatObject,OTI_WhenGoOutOfZone);
		}
	}
}

void __cdecl fn_vInitObjectsWhenPlayerChangeSector(HIE_tdxHandleToSuperObject hCharacter,
                                           HIE_tdxHandleToSuperObject hCurrentSector,
                                           HIE_tdxHandleToSuperObject hPreviousSector)
{
	long i,j;
	HIE_tdxHandleToSuperObject hListInActiveSector;
	HIE_tdxHandleToSuperObject hListInPreviousSector;
	SECT_tdxHandleOfElementLstActivityInteraction hActivityListInActiveSector;
	SECT_tdxHandleOfElementLstActivityInteraction hActivityListInPreviousSector;
	unsigned char bSectorWasAndIsActive;

	SECT_M_ForEachActivityNodeInActivityInteractionList(hCurrentSector,hActivityListInActiveSector,i)
	{
		bSectorWasAndIsActive = FALSE;
		hListInActiveSector = SECT_GetSectorInActivityList(hActivityListInActiveSector);
		if (hListInActiveSector==hPreviousSector)
			bSectorWasAndIsActive = TRUE;
		else
		{
			SECT_M_ForEachActivityNodeInActivityInteractionList(hPreviousSector,hActivityListInPreviousSector,j)
			{
				hListInPreviousSector = SECT_GetSectorInActivityList(hActivityListInPreviousSector);
				if (hListInPreviousSector==hListInActiveSector)
					bSectorWasAndIsActive = TRUE;
			}
		}
		if (bSectorWasAndIsActive == FALSE)
		{
			fn_vReInitActorsWhenSectorBecomesActive(hListInActiveSector);
		}
	}

	bSectorWasAndIsActive = FALSE;
	SECT_M_ForEachActivityNodeInActivityInteractionList(hPreviousSector,hActivityListInPreviousSector,j)
	{
		hListInPreviousSector = SECT_GetSectorInActivityList(hActivityListInPreviousSector);
		if (hListInPreviousSector==hCurrentSector)
			bSectorWasAndIsActive = TRUE;
	}
	if (bSectorWasAndIsActive == FALSE)
	{
		fn_vReInitActorsWhenSectorBecomesActive(hCurrentSector);
	}
}
void __cdecl fn_vForceReinitAllObjects(void)
{
    HIE_fn_vInitMatrixStack();
    fn_vInitAllObjectsWorld(OTI_ReinitTheMap);
    fn_vInitAlwaysModel(OTI_ReinitTheMap);
    CAM_fn_vReInitCameras();
}

void __cdecl fn_vSnifThePlayerIsDead(void)
{

    POS_fn_vSetIdentityMatrix(&g_stEngineStructure.stMainCharacterPosition);
    POS_fn_vSetIdentityMatrix(&g_stEngineStructure.stMainCameraPosition);
    g_stEngineStructure.bResurection = FALSE;

    SND_fn_vKillAllObjectTypeSound( g_lSoundObjectTypeAnim );
    fn_vChangeEngineMode(EM_ModePlayerDead);
}

void __cdecl fn_vSnifThePlayerIsDeadWithResurrectionAt(HIE_tdxHandleToSuperObject _hCharacterPositionOne, HIE_tdxHandleToSuperObject _hCharacterPositionTwo)
{
    HIE_tdxHandleToSuperObject hMaincharacter = g_stEngineStructure.g_hMainActor;

    g_stEngineStructure.bResurection = FALSE;

    if (_hCharacterPositionOne && hMaincharacter)
    {

        POS_fn_vCopyMatrix(
            &g_stEngineStructure.stMainCharacterPosition,
            fn_p_st3dDataGetMatrixInit(M_GetMSHandle(hMaincharacter,3dData)));

        POS_fn_vCopyMatrix(
            fn_p_st3dDataGetMatrixInit(M_GetMSHandle(hMaincharacter,3dData)),
            HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacterPositionOne));
        g_stEngineStructure.bResurection = TRUE;
    }
    else if (hMaincharacter)
    {

        POS_fn_vCopyMatrix(
            &g_stEngineStructure.stMainCharacterPosition,
            fn_p_st3dDataGetMatrixInit(M_GetMSHandle(hMaincharacter,3dData)));
        g_stEngineStructure.bResurection = TRUE;
    }

    if (_hCharacterPositionTwo && g_stEngineStructure.h_StdCamCaracter)
    {

        POS_fn_vCopyMatrix(
            &g_stEngineStructure.stMainCameraPosition,
            fn_p_st3dDataGetMatrixInit(M_GetMSHandle(g_stEngineStructure.h_StdCamCaracter,3dData)));

        POS_fn_vCopyMatrix(
            fn_p_st3dDataGetMatrixInit(M_GetMSHandle(g_stEngineStructure.h_StdCamCaracter,3dData)),
            HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacterPositionTwo));
        g_stEngineStructure.bResurection = TRUE;
    }
    else if (g_stEngineStructure.h_StdCamCaracter)
    {

        POS_fn_vCopyMatrix(
            &g_stEngineStructure.stMainCameraPosition,
            fn_p_st3dDataGetMatrixInit(M_GetMSHandle(g_stEngineStructure.h_StdCamCaracter,3dData)));
        g_stEngineStructure.bResurection = TRUE;
    }

    SND_fn_vKillAllObjectTypeSound( g_lSoundObjectTypeAnim );
    fn_vChangeEngineMode(EM_ModePlayerDead);
}

/* 0x00406600 */
void __cdecl fn_vInitAllObjectsWhenPlayerDead(void)
{
    HIE_fn_vInitMatrixStack();
    fn_vInitAllObjectsWorld(OTI_PlayerDead);
    fn_vInitAlwaysModel(OTI_PlayerDead);
}

void __cdecl fn_vInitAllObjectTree(enum tdeObjectTreeInit_ eObjIniType, HIE_tdxHandleToSuperObject p_stSupObject)
{
	HIE_tdxHandleToSuperObject p_stChild;
	long i;

	tdstEngineObject *p_stObject;
	unsigned long ulSuperObjectType;
	tdxHandleToFamilyList hFamily;
	MS_tdxHandleTo3dData h3dData;

	HIE_fn_vPushMatrix(p_stSupObject);
	GEO_M_vCopyMatrix(HIE_fn_hGetSuperObjectGlobalMatrix(p_stSupObject),g_p_stCurrentMatrix);
	HIE_fn_vInvalidateOneGlobalMatrix(p_stSupObject);

	HIE_M_ForEachChildOf(p_stSupObject,p_stChild,i)
		fn_vInitAllObjectTree(eObjIniType,p_stChild);

	HIE_fn_vPopMatrix();

	p_stObject = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(p_stSupObject);
	ulSuperObjectType = HIE_fn_ulGetSuperObjectType(p_stSupObject);

	if (p_stObject==NULL && (ulSuperObjectType & (HIE_C_ulSuperObject | HIE_C_ulNoAction)) == 0)
	{
		M_GameFatalError(E_uwGameInitAllObjectTreeNullPointer);
	}

	if (ulSuperObjectType == HIE_C_ulActor)
	{
		switch (eObjIniType)
		{

		case OTI_ReinitTheMap:
			fn_vInitOneObject(p_stObject,eObjIniType);
			break;

		case OTI_MapLoaded:
		case OTI_LoadSavedGame:

			if (
				(   fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_WhenPlayerGoOutOfActionZone
				 || fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_Always
				 || fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_WhenPlayerIsDead
				 || fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_WhenMapJustLoaded
				 || fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_WhenSavedGameJustLoaded
				)
				||
				(     fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_NeverBackWhenTaken
				  && !fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame)
				)
			   )
			{

				if (eObjIniType==OTI_LoadSavedGame&&fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_WhenSavedGameJustLoaded)
					fn_vInitOneObject(p_stObject,OTI_ReinitTheMap);
				else
					fn_vInitOneObject(p_stObject,eObjIniType);
			}
			else

			{
				fn_vDesinitOneObject(p_stObject,eObjIniType);
			}

			h3dData=M_GetMSHandle(p_stSupObject,3dData);
			hFamily=fn_h3dDataGetFamily(h3dData);
			HIE_fn_vSetSuperObjectBoundingVolume(p_stSupObject,(void *)(hFamily->hBoundingSphere));

			break;
		case OTI_AlwaysCreated:
		case OTI_PlayerDead:
			if (
				(   fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_WhenPlayerGoOutOfActionZone
				 || fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_Always
				 || fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_WhenPlayerIsDead
				)
				||
				(	fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_NeverBackWhenTaken
				 && !fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame)
				)
				||
				(   fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_WhenMapJustLoaded
				 && !fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame)
				)
			   )

			{
				fn_vInitOneObject(p_stObject,eObjIniType);
			}
			else

			{
				fn_vDesinitOneObject(p_stObject,eObjIniType);
			}
			break;
		default :
			M_GameFatalError(E_uwGameInitAllObjectTreeBadInitType);
			break;
		}

		HIE_fn_vPushMatrix(p_stSupObject);
		HIE_fn_vPopMatrix();

		if(M_GetMSHandle(p_stSupObject,Dynam)!=NULL)
		{
			fn_vDynamInit(p_stObject,eObjIniType);
		}
	}
}

#include "TEX.H"
#include "MMG/CpaMmg.h"
#include "GEO/GeoMem.h"
#include "AI/AI_Proto.h"
