/*
 =======================================================================================
  Name        : WideStdG.c
  Description : level data for targets with wide pointers: the standard game of a perso,
                built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data";
                the original engine's console loader: GAM/Specif/u_LdStdG.c)
 =======================================================================================
 */

#include <string.h>

#include "GAM.h"
#include "GAM/Specif/WideLoad.h"

/* tdstStandardGame, retail layout (0x34 bytes) */
#define C_ulStdGameFamilyType           0x00
#define C_ulStdGameModelType            0x04
#define C_ulStdGamePersonalType         0x08
#define C_ulStdGameSuperObject          0x0C
#define C_ulStdGameInitFlagWhenOutOfZone 0x10
#define C_ulStdGameInitFlagWhenDeadOrTaken 0x14
#define C_ulStdGameLastTrame            0x18
#define C_ulStdGameCapabilities         0x1C
#define C_ulStdGameTractionFactor       0x20
#define C_ulStdGameHitPoints            0x21
#define C_ulStdGameHitPointsMax         0x22
#define C_ulStdGameHitPointsMaxMax      0x23
#define C_ulStdGameCustomBits           0x24
#define C_ulStdGamePlatFormType         0x28
#define C_ulStdGameMiscFlags            0x29
#define C_ulStdGameTransparencyZoneMin  0x2A
#define C_ulStdGameTransparencyZoneMax  0x2B
#define C_ulStdGameSaveCustomBits       0x2C
#define C_ulStdGameSaveHitPoints        0x30
#define C_ulStdGameSaveHitPointsMax     0x31
#define C_ulStdGameSaveMiscFlags        0x32
#define C_ulStdGameTooFarLimit          0x33

MS_tdxHandleToStandardGame fn_h_LoadStandardGame(SNA_tdxWideAddress _xStandardGame)
{
    MS_tdxHandleToStandardGame h_StdGame;

    if (_xStandardGame == 0)
        return NULL;
    h_StdGame = (MS_tdxHandleToStandardGame)SNA_fn_p_vWideFind(_xStandardGame, eWideKindStandardGame);
    if (h_StdGame != NULL)
        return h_StdGame;
    h_StdGame = (MS_tdxHandleToStandardGame)SNA_fn_p_vWideAlloc(_xStandardGame, sizeof(struct tdstStandardGame_));
    if (h_StdGame == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xStandardGame, eWideKindStandardGame, h_StdGame);

    h_StdGame->otObjectFamilyType = SNA_fn_lWideReadLong(_xStandardGame + C_ulStdGameFamilyType);
    h_StdGame->otObjectModelType = SNA_fn_lWideReadLong(_xStandardGame + C_ulStdGameModelType);
    h_StdGame->otObjectPersonalType = SNA_fn_lWideReadLong(_xStandardGame + C_ulStdGamePersonalType);
    h_StdGame->eInitFlagWhenOutOfZone =
        (enum tdeObjectinitInit_)SNA_fn_lWideReadLong(_xStandardGame + C_ulStdGameInitFlagWhenOutOfZone);
    h_StdGame->eInitFlagWhenDeadOrTaken =
        (enum tdeObjectinitInit_)SNA_fn_lWideReadLong(_xStandardGame + C_ulStdGameInitFlagWhenDeadOrTaken);
    h_StdGame->ulLastTrame = SNA_fn_ulWideReadDword(_xStandardGame + C_ulStdGameLastTrame);
    h_StdGame->ubf32Capabilities = SNA_fn_ulWideReadDword(_xStandardGame + C_ulStdGameCapabilities);
    h_StdGame->ucTractionFactor = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameTractionFactor);
    h_StdGame->ucHitPoints = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameHitPoints);
    h_StdGame->ucHitPointsMax = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameHitPointsMax);
    h_StdGame->ucHitPointsMaxMax = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameHitPointsMaxMax);
    h_StdGame->ulCustomBits = SNA_fn_ulWideReadDword(_xStandardGame + C_ulStdGameCustomBits);
    h_StdGame->ucPlatFormType = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGamePlatFormType);
    h_StdGame->ucMiscFlags = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameMiscFlags);
    h_StdGame->ucTransparencyZoneMin = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameTransparencyZoneMin);
    h_StdGame->ucTransparencyZoneMax = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameTransparencyZoneMax);
    h_StdGame->ulSaveCustomBits = SNA_fn_ulWideReadDword(_xStandardGame + C_ulStdGameSaveCustomBits);
    h_StdGame->ucSaveHitPoints = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameSaveHitPoints);
    h_StdGame->ucSaveHitPointsMax = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameSaveHitPointsMax);
    h_StdGame->ucSaveMiscFlags = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameSaveMiscFlags);
    h_StdGame->ucTooFarLimit = SNA_fn_ucWideReadByte(_xStandardGame + C_ulStdGameTooFarLimit);
    /* last: the super-object loads its hierarchy, which may come back to this perso */
    h_StdGame->h_SuperObject = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xStandardGame + C_ulStdGameSuperObject));
    return h_StdGame;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckStandardGame(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToStandardGame p_stN = (MS_tdxHandleToStandardGame)_p_vNative;
    MS_tdxHandleToStandardGame p_stE = (MS_tdxHandleToStandardGame)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, otObjectFamilyType);
    GAM_M_vWideCheckValue(p_stN, p_stE, otObjectModelType);
    GAM_M_vWideCheckValue(p_stN, p_stE, otObjectPersonalType);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_SuperObject, eWideKindSuperObject);
    GAM_M_vWideCheckValue(p_stN, p_stE, eInitFlagWhenOutOfZone);
    GAM_M_vWideCheckValue(p_stN, p_stE, eInitFlagWhenDeadOrTaken);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulLastTrame);
    GAM_M_vWideCheckValue(p_stN, p_stE, ubf32Capabilities);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucTractionFactor);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucHitPoints);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucHitPointsMax);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucHitPointsMaxMax);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulCustomBits);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucPlatFormType);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucMiscFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucTransparencyZoneMin);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucTransparencyZoneMax);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulSaveCustomBits);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucSaveHitPoints);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucSaveHitPointsMax);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucSaveMiscFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucTooFarLimit);
}
