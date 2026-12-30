#include <stddef.h>

#include "GAM.h"
#include "ERM/CpaError.h"
#include "SAI/SAI.h"
#include "GAM/PlayAnim.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"
#include "GAM/ZeMem.h"
#include "GAM/InitEnum.h"
#include "GAM/Always.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/Actions/SectInfo.h"
#include <string.h>
#include "Safe.h"

#include "GAM/Actions/3dData.h"

#define C_TRANSPARENCY_ZONE_MIN     70
#define C_TRANSPARENCY_ZONE_MAX     80
#define C_TOOFARLIMIT_INIT          70

ACP_tdxBool   __cdecl fn_bIsInFix(struct tdstEngineObject_ *p_stObject); /* 0x004123D0 */

/* 0x00413130 */
unsigned long __cdecl fn_ulStdGameSizeOf(void)
{
    return(sizeof(struct tdstStandardGame_));
}

/* 0x00413140 */
void __cdecl fn_vStdGameAlloc(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_StandardGame!=NULL)
        M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

    p_stObject->h_StandardGame = fn_h_StdGameRealAlloc();
    fn_vStdGameInitValueSAI(p_stObject->h_StandardGame);
}

/* 0x004131C0 */
MS_tdxHandleToStandardGame __cdecl fn_h_StdGameRealAlloc(void)
{
    MS_tdxHandleToStandardGame h_StdGame;

    h_StdGame = (MS_tdxHandleToStandardGame)M_p_GameMallocInHLM(fn_ulStdGameSizeOf());
    fn_vStandardGameSetCustomBits(h_StdGame,(unsigned long)GAM_C_CustBitUsesTransparencyZone);
    fn_vStandardGameSetTransparencyZoneMin(h_StdGame,C_TRANSPARENCY_ZONE_MIN);
    fn_vStandardGameSetTransparencyZoneMax(h_StdGame,C_TRANSPARENCY_ZONE_MAX);
    fn_vStandardGameSetIsDesactivateAtAll(h_StdGame,0);
    fn_vStandardGameSetIsActivable(h_StdGame,1);
    fn_vStandardGameSetHitPoints(h_StdGame,0);
    fn_vStandardGameSetHitPointsMax(h_StdGame,0);
    fn_vStandardGameSetTooFarLimit(h_StdGame,C_TOOFARLIMIT_INIT);
    return(h_StdGame);
}

void __cdecl fn_vStdGamePlayerFreeInitValueSAI(MS_tdxHandleToStandardGame h_StdGame);

void __cdecl fn_vStdGameFree(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_StandardGame==NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    fn_vStdGameFreeInitValueSAI(p_stObject->h_StandardGame);
    if (p_stObject == HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor))
        fn_vStdGamePlayerFreeInitValueSAI(p_stObject->h_StandardGame);
    M_GameFreeInHLM(p_stObject->h_StandardGame);
}

void __cdecl fn_vStdGamePlayerSavedValueSAI(MS_tdxHandleToStandardGame h_StdGame);

/* 0x004132A0 */
void __cdecl fn_vStdGameInit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
    struct MTH3D_tdstVector_ hPosition;
    POS_tdstCompletePosition *hMatrix;
    ACP_tdxBool bIsAnAlways;

    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_StandardGame==NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    fn_vStandardGameSetLastTrame(p_stObject->h_StandardGame,0);

    bIsAnAlways = (ACP_tdxBool)fn_ucIsAnAlwaysObject(p_stObject);

    if (eObjectInit == OTI_ReinitTheMap || eObjectInit == OTI_PlayerDead ||
        (eObjectInit == OTI_MapLoaded && fn_bIsInFix(p_stObject)))
        p_stObject->h_StandardGame->ulCustomBits = p_stObject->h_StandardGame->ulSaveCustomBits;

    switch (eObjectInit)
    {
    case OTI_ReinitTheMap:
        if (!fn_ucIsAnAlwaysModel(p_stObject))
        {
            fn_vStandardGameSetIsDesactivateAtAll(p_stObject->h_StandardGame, 0);
            fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 1);
            hMatrix = fn_p_st3dDataGetAbsoluteMatrix(p_stObject->h_3dData);
            POS_fn_vGetTranslationVector(hMatrix, &hPosition);
            fn_vSectInfoInitForSingleCharacter(M_GetSuperObject(p_stObject), &hPosition);
        }
        break;
    case OTI_AlwaysCreated:
        if (!fn_ucIsAnAlwaysModel(p_stObject))
        {
            fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 1);
            hMatrix = fn_p_st3dDataGetAbsoluteMatrix(p_stObject->h_3dData);
            POS_fn_vGetTranslationVector(hMatrix, &hPosition);
            fn_vSectInfoInitForSingleCharacter(M_GetSuperObject(p_stObject), &hPosition);
        }
        break;
    case OTI_PlayerDead:
        if (!fn_ucIsAnAlwaysModel(p_stObject) &&
            (!fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame) ||
             fn_bf1StandardGameGetIsActivable(p_stObject->h_StandardGame)))
        {
            fn_vStandardGameSetIsDesactivateAtAll(p_stObject->h_StandardGame, 0);
            fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 1);
            hMatrix = fn_p_st3dDataGetAbsoluteMatrix(p_stObject->h_3dData);
            POS_fn_vGetTranslationVector(hMatrix, &hPosition);
            fn_vSectInfoInitForSingleCharacter(M_GetSuperObject(p_stObject), &hPosition);
        }
        break;
    case OTI_LoadSavedGame:
        if (!fn_ucIsAnAlwaysModel(p_stObject))
        {
            if (fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_NeverBackWhenTaken)
            {
                fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame,
                    (unsigned char)(!fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame)));
            }
            hMatrix = fn_p_st3dDataGetAbsoluteMatrix(p_stObject->h_3dData);
            POS_fn_vGetTranslationVector(hMatrix, &hPosition);
            fn_vSectInfoInitForSingleCharacter(M_GetSuperObject(p_stObject), &hPosition);
        }
        break;
    case OTI_MapLoaded:
        fn_vStdGameSavedValueSAI(p_stObject->h_StandardGame);
        fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame, 1);

        if (fn_ulStandardGameGetCustomBits(p_stObject->h_StandardGame) & GAM_C_CustBitRayman)
            fn_vStdGamePlayerSavedValueSAI(p_stObject->h_StandardGame);

    case OTI_WhenGameStart:
        if (!fn_bIsAllSecondPassDone(p_stObject->h_StandardGame))
            fn_vStdGameInitValueSAI(p_stObject->h_StandardGame);
        break;
    }

    {
        MS_tdxHandleToStandardGame h_StdGame = p_stObject->h_StandardGame;

        if (fn_ulStandardGameGetCustomBits(h_StdGame) & GAM_C_CustBitRayman)
        {

            if (eObjectInit == OTI_WhenGameStart)
            {
                h_StdGame->ucHitPoints = h_StdGame->ucSaveHitPoints;
            }
        }
        else
        {
            if (eObjectInit == OTI_ReinitTheMap || eObjectInit == OTI_PlayerDead || eObjectInit == OTI_WhenGameStart)
                h_StdGame->ucHitPoints = h_StdGame->ucSaveHitPoints;
        }

        if (eObjectInit == OTI_ReinitTheMap || eObjectInit == OTI_MapLoaded)
        {
            h_StdGame->ucMiscFlags = (unsigned char)((h_StdGame->ucMiscFlags & ~GAM_C_SavedMiscFlags) | h_StdGame->ucSaveMiscFlags);
        }
    }
}

/* 0x00413520 */
void __cdecl fn_vStdGameDesinit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
 if (p_stObject==NULL)
  M_GameFatalError(E_uwGameMiniStructObjectNull);

 if (p_stObject->h_StandardGame==NULL)
  M_GameFatalError(E_uwGameMiniStructNull);

 switch(eObjectInit)
 {
	case OTI_AlwaysCreated:
  case OTI_ReinitTheMap:
  case OTI_MapLoaded:
  case OTI_PlayerDead:
  case OTI_LoadSavedGame:
   fn_vStandardGameSetIsActivable(p_stObject->h_StandardGame,0);
   break;
	default:
	 break;
 }
}

/* 0x004135A0 */
void __cdecl fn_vStdGameInitValueSAI(MS_tdxHandleToStandardGame h_StdGame)
{
    h_StdGame->ucSaveHitPoints    = h_StdGame->ucHitPoints;
    h_StdGame->ucSaveHitPointsMax = h_StdGame->ucHitPointsMax;
    h_StdGame->ucSaveMiscFlags    = (unsigned char)(h_StdGame->ucMiscFlags & GAM_C_SavedMiscFlags);
    h_StdGame->ulSaveCustomBits   = h_StdGame->ulCustomBits;
}

/* 0x004135C0 */
void __cdecl fn_vStdGameSavedValueSAI(MS_tdxHandleToStandardGame h_StdGame)
{
    if (fn_eStandardGameGetInitFlagWhenDeadOrTaken(h_StdGame) == OI_NeverBackWhenTaken)
        SAI_fn_bInsertBoolInTable((void*)&h_StdGame->ucMiscFlags,GAM_C_DesactivateAtAll,SAI_eLevelSaveCurrentValue);
}

/* 0x004135E0 */
void __cdecl fn_vStdGamePlayerSavedValueSAI(MS_tdxHandleToStandardGame h_StdGame)
{
    SAI_fn_bInsertCharInTable((void *)&h_StdGame->ucHitPoints, SAI_ePlayerSaveCurrentValue);
    SAI_fn_bInsertCharInTable((void *)&h_StdGame->ucHitPointsMax, SAI_ePlayerSaveCurrentValue);
    SAI_fn_bInsertCharInTable((void *)&h_StdGame->ucHitPointsMaxMax, SAI_ePlayerSaveCurrentValue);
}

/* 0x00413620 */
void __cdecl fn_vStdGameFreeInitValueSAI(MS_tdxHandleToStandardGame h_StdGame)
{
    if (fn_eStandardGameGetInitFlagWhenDeadOrTaken(h_StdGame) == OI_NeverBackWhenTaken)
        SAI_fn_bRemoveValueFromTable((void*)&h_StdGame->ucMiscFlags,SAI_eLevelSaveCurrentValue);
}

/* 0x00413640 */
void __cdecl fn_vStdGamePlayerFreeInitValueSAI(MS_tdxHandleToStandardGame h_StdGame)
{
    SAI_fn_bRemoveValueFromTable((void *)&h_StdGame->ucHitPoints, SAI_ePlayerSaveCurrentValue);
    SAI_fn_bRemoveValueFromTable((void *)&h_StdGame->ucHitPointsMax, SAI_ePlayerSaveCurrentValue);
    SAI_fn_bRemoveValueFromTable((void *)&h_StdGame->ucHitPointsMaxMax, SAI_ePlayerSaveCurrentValue);
}

/* 0x00413680 */
void __cdecl fn_vSetHitPointsToInitValue(struct tdstEngineObject_ *_p_stObject)
{

   _p_stObject -> h_StandardGame -> ucHitPoints = _p_stObject -> h_StandardGame -> ucSaveHitPoints;

}

/* 0x00413690 */
void __cdecl fn_vSetHitPointsMaxToInitValue(struct tdstEngineObject_ *_p_stObject)
{

   _p_stObject -> h_StandardGame -> ucHitPointsMax = _p_stObject -> h_StandardGame -> ucSaveHitPointsMax;

}

/* 0x004136A0 */
void __cdecl fn_vStdGameCopyClone(struct tdstEngineObject_ *_p_stObjectDest,
                                  struct tdstEngineObject_ *_p_stObjectSrc)
{
    memcpy(_p_stObjectDest->h_StandardGame, _p_stObjectSrc->h_StandardGame,
           fn_ulStdGameSizeOf());
}

/* 0x004136D0 */
HIE_tdxHandleToSuperObject __cdecl fn_h_StandardGameGetSuperObject(
    MS_tdxHandleToStandardGame h_StdGame)
{
  SAF_M_AssertWithMsg((h_StdGame != NULL),"StdGame est NULL")
  return h_StdGame ? h_StdGame->h_SuperObject : NULL;
}

/* 0x004136E0 */
void __cdecl fn_vStandardGameSetSuperObject(
    MS_tdxHandleToStandardGame h_StdGame,
    HIE_tdxHandleToSuperObject h_SuperObject)
{
    h_StdGame->h_SuperObject=h_SuperObject;

    if( h_SuperObject )
    {
        fn_v3dDataSetAbsoluteMatrix(
            M_GetMSHandle(h_SuperObject,3dData),
            HIE_fn_hGetSuperObjectGlobalMatrix(h_SuperObject) );
    }
}

/* 0x00413700 */
unsigned long __cdecl fn_ulStandardGameGetCustomBitsSO(HIE_tdxHandleToSuperObject hSupObj)
{
    return fn_ulStandardGameGetCustomBits(M_GetMSHandle(hSupObj,StandardGame));
}

/* 0x00413710 */
void __cdecl fn_vStandardGameSetCustomBitsSO(HIE_tdxHandleToSuperObject hSupObj, unsigned long ulCustomBits)
{
    fn_vStandardGameSetCustomBits(M_GetMSHandle(hSupObj,StandardGame),ulCustomBits);
}

/* 0x00413730 */
ACP_tdxBool __cdecl fn_bStandardGameIsAPlatform(HIE_tdxHandleToSuperObject hSupObj)
{
    return (ACP_tdxBool) (fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hSupObj,StandardGame))==C_ucPlatFormType_StandardPlatForm);
}

/* 0x00413750 */
unsigned char __cdecl fn_ucStandardGameGetTransparencyZoneMinSO(HIE_tdxHandleToSuperObject hSupObj)
{
    register MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(hSupObj,StandardGame);
    return (unsigned char)(hStdGame ? fn_ucStandardGameGetTransparencyZoneMin(hStdGame) : C_TRANSPARENCY_ZONE_MIN);
}

/* 0x00413770 */
unsigned char __cdecl fn_ucStandardGameGetTransparencyZoneMaxSO(HIE_tdxHandleToSuperObject hSupObj)
{
    register MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(hSupObj,StandardGame);
    return (unsigned char)(hStdGame ? fn_ucStandardGameGetTransparencyZoneMax(hStdGame) : C_TRANSPARENCY_ZONE_MAX);
}

/* 0x00413790 */
unsigned char __cdecl fn_ucStdGameCheckValidity(HIE_tdxHandleToSuperObject _h_SprObj)
{
    if (M_GetMSHandle(_h_SprObj, StandardGame))
        return (TRUE);
    return (FALSE);
}
