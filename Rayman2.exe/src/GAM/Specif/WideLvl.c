/*
 =======================================================================================
  Name        : WideLvl.c
  Description : level data for targets with wide pointers: the persos (engine objects), their
                3D data and brain, built from the 32-bit images (RAYMAN2_WIDE_LEVELS,
                docs/PLAN.md "64-bit data"; the original engine's console loader:
                GAM/Specif/LoadLvl.c, fn_p_stLoadCharacter)
 =======================================================================================
 */

#include <string.h>

#define D_SectInfo_StructureDefine

#include "GAM.h"
#include "SCT/Sector.h"
#include "GAM/Actions/SectInfo.h"
#include "GAM/PlayAnim.h"
#include "GAM/Family.h"
#include "AI.h"
#include "GAM/Specif/WideLoad.h"

/* tdstEngineObject, retail layout (0x38 bytes) */
#define C_ulSizeofCharacter             0x38
#define C_ulCharacter3dData             0x00
#define C_ulCharacterStandardGame       0x04
#define C_ulCharacterDynam              0x08
#define C_ulCharacterBrain              0x0C
#define C_ulCharacterCineinfo           0x10
#define C_ulCharacterCollSet            0x14
#define C_ulCharacterWay                0x18
#define C_ulCharacterLight              0x1C
#define C_ulCharacterSectInfo           0x20
#define C_ulCharacterMicro              0x24
#define C_ulCharacterSound              0x2C

/* tdst3dData, retail layout (0x118 bytes) */
#define C_ul3dDataInitialState          0x00
#define C_ul3dDataCurrentState          0x04
#define C_ul3dDataFirstStateOfAction    0x08
#define C_ul3dDataInitialObjectsTable   0x0C
#define C_ul3dDataCurrentObjectsTable   0x10
#define C_ul3dDataFamily                0x14
#define C_ul3dDataObjectMatrix          0x18    /* POS_tdstCompletePosition, inline */
#define C_ul3dDataAbsoluteMatrix        0x70
#define C_ul3dDataCurrentFrame          0x74
#define C_ul3dDataRepeatAnimation       0x76
#define C_ul3dDataNextEvent             0x77
#define C_ul3dDataCurrentHieNbCouples   0x80
#define C_ul3dDataSizeOfArrayOfElts3d   0x82
#define C_ul3dDataStateInLastFrame      0x84
#define C_ul3dDataWantedState           0x88
#define C_ul3dDataForcedFrame           0x8C
#define C_ul3dDataFlagEndState          0x8E
#define C_ul3dDataFlagEndOfAnim         0x8F
#define C_ul3dDataNumberOfChannels      0x94
#define C_ul3dDataFrame3d               0x9C    /* tdstFrame3d */
#define C_ulFrame3dNbOfCouples          0x0C
#define C_ulFrame3dFrameNumber          0x18
#define C_ulFrame3dMatrixUpdated        0x1A
#define C_ulFrame3dCacheEntry           0x1B
#define C_ul3dDataStartTime             0xBC
#define C_ul3dDataTimeDelay             0xC0
#define C_ul3dDataTimePreviousFrame     0xC4
#define C_ul3dDataLastFrame             0xC8
#define C_ul3dDataStateJustModified     0xCA
#define C_ul3dDataSkipCurrentFrame      0xCB
#define C_ul3dDataShadowMaterial        0xCC
#define C_ul3dDataShadowTexture         0xD0
#define C_ul3dDataShadowScaleX          0xD4
#define C_ul3dDataShadowScaleY          0xD8
#define C_ul3dDataShadowQuality         0xDC
#define C_ul3dDataNbEngineFrameSinceLastMechEvent 0xDE
#define C_ul3dDataFrameRate             0xE0
#define C_ul3dDataFlagModifState        0xE1
#define C_ul3dDataDrawMaskInit          0xE4
#define C_ul3dDataDrawMask              0xE8
#define C_ul3dDataLastComputeFrame      0xEC
#define C_ul3dDataLastEventGlobalPosition 0xF0
#define C_ul3dDataAnimMatrixHasChanged  0xFC
#define C_ul3dDataUserEventFlags        0xFD
#define C_ul3dDataBrainComputationFrequency 0xFE
#define C_ul3dDataBrainCounter          0xFF
#define C_ul3dDataBrainMainCounter      0x100
#define C_ul3dDataTransparency          0x102
#define C_ul3dDataLightComputationFrequency 0x103
#define C_ul3dDataLightCounter          0x104
#define C_ul3dDataSHWDeformationVector  0x108
#define C_ul3dDataSHWHeight             0x114

/* tdstSectInfo, retail layout (0x14 bytes) */
#define C_ulSectInfoCurrentSector       0x00
#define C_ulSectInfoNodeInSector        0x04
#define C_ulSectInfoPreviousPosition    0x08

/* struct tdstBrain_, retail layout (0x0C bytes) */
#define C_ulBrainMind                   0x00
#define C_ulBrainWarnMechanicsFlag      0x08

static void fn_vReadVector(MTH3D_tdstVector *p_stVector, SNA_tdxWideAddress xAddress)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVector->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

tdst3dData *fn_h_Load3DData(SNA_tdxWideAddress _x3dData)
{
    tdst3dData *h_3dData;
    unsigned long a_ulDword[0x58 / 4];
    unsigned long ulDword;

    if (_x3dData == 0)
        return NULL;
    h_3dData = (tdst3dData *)SNA_fn_p_vWideFind(_x3dData, eWideKind3dData);
    if (h_3dData != NULL)
        return h_3dData;
    h_3dData = (tdst3dData *)SNA_fn_p_vWideAlloc(_x3dData, sizeof(tdst3dData));
    if (h_3dData == NULL)
        return NULL;
    SNA_fn_bWideRemember(_x3dData, eWideKind3dData, h_3dData);

    /* the family first: its lists hold the states and objects tables named here */
    h_3dData->h_Family = fn_h_LoadFamily(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataFamily));
    h_3dData->h_InitialState = fn_h_LoadState(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataInitialState));
    h_3dData->h_CurrentState = fn_h_LoadState(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataCurrentState));
    h_3dData->h_FirstStateOfAction = fn_h_LoadState(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataFirstStateOfAction));
    h_3dData->h_InitialObjectsTable =
        fn_h_LoadObjectsTable(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataInitialObjectsTable));
    h_3dData->h_CurrentObjectsTable =
        fn_h_LoadObjectsTable(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataCurrentObjectsTable));
    /* the matrix inline: the super-object's global matrix points here */
    for (ulDword = 0; ulDword < 0x58 / 4; ulDword++)
        a_ulDword[ulDword] = SNA_fn_ulWideReadDword(_x3dData + C_ul3dDataObjectMatrix + 4 * ulDword);
    HIE_fn_vWideMatrixFromDwords(&h_3dData->stGLIObjectMatrix, a_ulDword);
    SNA_fn_bWideRemember(_x3dData + C_ul3dDataObjectMatrix, eWideKindMatrix, &h_3dData->stGLIObjectMatrix);
    h_3dData->p_stGLIObjectAbsoluteMatrix = fn_p_stLoadMatrix(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataAbsoluteMatrix));

    h_3dData->uwCurrentFrame = SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataCurrentFrame);
    h_3dData->ucRepeatAnimation = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataRepeatAnimation);
    h_3dData->ucNextEvent = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataNextEvent);
    /* event activation, current hierarchy couples: deferred */
    h_3dData->wCurrentHieNbCouples = SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataCurrentHieNbCouples);
    h_3dData->wSizeOfArrayOfElts3d = SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataSizeOfArrayOfElts3d);
    h_3dData->h_StateInLastFrame = fn_h_LoadState(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataStateInLastFrame));
    h_3dData->h_WantedState = fn_h_LoadState(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataWantedState));
    h_3dData->uwForcedFrame = SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataForcedFrame);
    h_3dData->ucFlagEndState = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataFlagEndState);
    h_3dData->ucFlagEndOfAnim = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataFlagEndOfAnim);
    /* channels, first active channel: deferred */
    h_3dData->ulNumberOfChannels = SNA_fn_ulWideReadDword(_x3dData + C_ul3dDataNumberOfChannels);
    /* the frame: elements, speeds, couples, animation deferred */
    h_3dData->stFrame3d.stHierarchy.ulNbOfCouples =
        SNA_fn_ulWideReadDword(_x3dData + C_ul3dDataFrame3d + C_ulFrame3dNbOfCouples);
    h_3dData->stFrame3d.uwFrameNumber = SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataFrame3d + C_ulFrame3dFrameNumber);
    h_3dData->stFrame3d.ucMatrixUpdated = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataFrame3d + C_ulFrame3dMatrixUpdated);
    h_3dData->stFrame3d.ucCacheEntry = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataFrame3d + C_ulFrame3dCacheEntry);
    /* morph channel list: deferred */
    h_3dData->ulStartTime = SNA_fn_ulWideReadDword(_x3dData + C_ul3dDataStartTime);
    h_3dData->ulTimeDelay = SNA_fn_ulWideReadDword(_x3dData + C_ul3dDataTimeDelay);
    h_3dData->ulTimePreviousFrame = SNA_fn_ulWideReadDword(_x3dData + C_ul3dDataTimePreviousFrame);
    h_3dData->sLastFrame = (short)SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataLastFrame);
    h_3dData->bStateJustModified = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataStateJustModified);
    h_3dData->bSkipCurrentFrame = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataSkipCurrentFrame);
    h_3dData->p_stShadowMaterial = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataShadowMaterial));
    h_3dData->p_stShadowTexture = fn_p_stLoadTexture(SNA_fn_xWideReadPointer(_x3dData + C_ul3dDataShadowTexture));
    h_3dData->xShadowScaleX = SNA_fn_fWideReadFloat(_x3dData + C_ul3dDataShadowScaleX);
    h_3dData->xShadowScaleY = SNA_fn_fWideReadFloat(_x3dData + C_ul3dDataShadowScaleY);
    h_3dData->xShadowQuality = (short)SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataShadowQuality);
    h_3dData->uwNbEngineFrameSinceLastMechEvent =
        SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataNbEngineFrameSinceLastMechEvent);
    h_3dData->ucFrameRate = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataFrameRate);
    h_3dData->ucFlagModifState = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataFlagModifState);
    h_3dData->lDrawMaskInit = SNA_fn_lWideReadLong(_x3dData + C_ul3dDataDrawMaskInit);
    h_3dData->lDrawMask = SNA_fn_lWideReadLong(_x3dData + C_ul3dDataDrawMask);
    h_3dData->lLastComputeFrame = SNA_fn_lWideReadLong(_x3dData + C_ul3dDataLastComputeFrame);
    fn_vReadVector(&h_3dData->stLastEventGlobalPosition, _x3dData + C_ul3dDataLastEventGlobalPosition);
    h_3dData->bAnimMatrixChanged = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataAnimMatrixHasChanged);
    h_3dData->ucUserEventFlags = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataUserEventFlags);
    h_3dData->ucBrainComputationFrequency = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataBrainComputationFrequency);
    h_3dData->cBrainCounter = (char)SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataBrainCounter);
    h_3dData->uwBrainMainCounter = SNA_fn_uwWideReadWord(_x3dData + C_ul3dDataBrainMainCounter);
    h_3dData->ucTransparency = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataTransparency);
    h_3dData->ucLightComputationFrequency = SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataLightComputationFrequency);
    h_3dData->cLightCounter = (char)SNA_fn_ucWideReadByte(_x3dData + C_ul3dDataLightCounter);
    fn_vReadVector(&h_3dData->stSHWDeformationVector, _x3dData + C_ul3dDataSHWDeformationVector);
    h_3dData->xSHWHeight = SNA_fn_fWideReadFloat(_x3dData + C_ul3dDataSHWHeight);
    return h_3dData;
}

struct tdstBrain_ *GAM_fn_p_stWideLoadBrain(SNA_tdxWideAddress _xBrain)
{
    struct tdstBrain_ *h_Brain;

    if (_xBrain == 0)
        return NULL;
    h_Brain = (struct tdstBrain_ *)SNA_fn_p_vWideFind(_xBrain, eWideKindBrain);
    if (h_Brain != NULL)
        return h_Brain;
    h_Brain = (struct tdstBrain_ *)SNA_fn_p_vWideAlloc(_xBrain, sizeof(struct tdstBrain_));
    if (h_Brain == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xBrain, eWideKindBrain, h_Brain);
    h_Brain->p_stMind = fn_p_stLoadBrain(SNA_fn_xWideReadPointer(_xBrain + C_ulBrainMind));
    /* the last collided go-through material: none, as fn_vBrainInit sets it at the map's init */
    h_Brain->hLastCollidedGoThroughMaterial = GMT_C_ulInvalidHandle;
    h_Brain->bWarnMechanicsFlag = SNA_fn_ucWideReadByte(_xBrain + C_ulBrainWarnMechanicsFlag);
    return h_Brain;
}

/* the sector info (no console loader: fn_vSectInfoAlloc allocates it); its node in the
   sector's character list through the sector's loader (SCT/Specif/WideSct.c) */
MS_tdxHandleToSectInfo GAM_fn_hWideLoadSectInfo(SNA_tdxWideAddress _xSectInfo)
{
    MS_tdxHandleToSectInfo h_SectInfo;

    if (_xSectInfo == 0)
        return NULL;
    h_SectInfo = (MS_tdxHandleToSectInfo)SNA_fn_p_vWideFind(_xSectInfo, eWideKindSectInfo);
    if (h_SectInfo != NULL)
        return h_SectInfo;
    h_SectInfo = (MS_tdxHandleToSectInfo)SNA_fn_p_vWideAlloc(_xSectInfo, sizeof(tdstSectInfo));
    if (h_SectInfo == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xSectInfo, eWideKindSectInfo, h_SectInfo);
    h_SectInfo->hCurrentSector = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xSectInfo + C_ulSectInfoCurrentSector));
    h_SectInfo->hNodeInSector = SECT_fn_hWideLoadCharacterNode(SNA_fn_xWideReadPointer(_xSectInfo + C_ulSectInfoNodeInSector));
    fn_vReadVector(&h_SectInfo->stPreviousPosition, _xSectInfo + C_ulSectInfoPreviousPosition);
    return h_SectInfo;
}

static void fn_vFillCharacter(tdstEngineObject *p_stEngineObject, SNA_tdxWideAddress _xCharacter);

tdstEngineObject *fn_p_stLoadCharacter(SNA_tdxWideAddress _xCharacter)
{
    tdstEngineObject *p_stEngineObject;

    if (_xCharacter == 0)
        return NULL;
    p_stEngineObject = (tdstEngineObject *)SNA_fn_p_vWideFind(_xCharacter, eWideKindCharacter);
    if (p_stEngineObject != NULL)
        return p_stEngineObject;
    p_stEngineObject = (tdstEngineObject *)SNA_fn_p_vWideAlloc(_xCharacter, sizeof(tdstEngineObject));
    if (p_stEngineObject == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xCharacter, eWideKindCharacter, p_stEngineObject);
    fn_vFillCharacter(p_stEngineObject, _xCharacter);
    return p_stEngineObject;
}

/* The always' engine objects (d_stAlwaysEngineObjectInit, allocated by the original's
   fn_vFirstInitAlwaysStructure): the PC's image holds the array, which the engine indexes as
   one. Every element is remembered before anything may reach one (the always models'
   characters), then filled: NULL when the array is already built (nothing to fill). */
tdstEngineObject *GAM_fn_d_stWideReserveCharacterArray(SNA_tdxWideAddress _xArray, unsigned long _ulNb)
{
    tdstEngineObject *d_stEngineObject;
    unsigned long ulIndex;

    if (_xArray == 0 || _ulNb == 0 || SNA_fn_p_vWideFind(_xArray, eWideKindCharacter) != NULL)
        return NULL;
    d_stEngineObject = (tdstEngineObject *)SNA_fn_p_vWideAlloc(_xArray, _ulNb * sizeof(tdstEngineObject));
    if (d_stEngineObject == NULL)
        return NULL;
    for (ulIndex = 0; ulIndex < _ulNb; ulIndex++)
        SNA_fn_bWideRemember(_xArray + C_ulSizeofCharacter * ulIndex, eWideKindCharacter, &d_stEngineObject[ulIndex]);
    return d_stEngineObject;
}

void GAM_fn_vWideFillCharacterArray(tdstEngineObject *_d_stEngineObject, SNA_tdxWideAddress _xArray, unsigned long _ulNb)
{
    unsigned long ulIndex;

    for (ulIndex = 0; _d_stEngineObject != NULL && ulIndex < _ulNb; ulIndex++)
        fn_vFillCharacter(&_d_stEngineObject[ulIndex], _xArray + C_ulSizeofCharacter * ulIndex);
}

static void fn_vFillCharacter(tdstEngineObject *p_stEngineObject, SNA_tdxWideAddress _xCharacter)
{
    /* the 3D data first: the standard game loads the perso's super-object, whose matrices
       may lie in the 3D data (the original loads the standard game first; its matrices are
       separate objects) */
    p_stEngineObject->h_3dData = fn_h_Load3DData(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacter3dData));
    p_stEngineObject->h_StandardGame =
        fn_h_LoadStandardGame(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterStandardGame));
    p_stEngineObject->h_Brain = GAM_fn_p_stWideLoadBrain(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterBrain));
    p_stEngineObject->h_Dynam = fn_h_LoadCharacterDyn(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterDynam));
    fn_vLoadCineInfo(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterCineinfo), p_stEngineObject);
    p_stEngineObject->h_CollSet =
        fn_h_LoadCharacterCollSet(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterCollSet), p_stEngineObject);
    p_stEngineObject->h_MSLight = fn_h_LoadCharacterLight(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterLight));
    p_stEngineObject->h_SectInfo = GAM_fn_hWideLoadSectInfo(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterSectInfo));
    p_stEngineObject->h_Micro = fn_h_LoadMicro(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterMicro));
    p_stEngineObject->h_MSWay = fn_h_LoadCharacterWay(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterWay));
    p_stEngineObject->h_MSSound = fn_h_LoadSound(SNA_fn_xWideReadPointer(_xCharacter + C_ulCharacterSound));
    /* particle source, animation effect, magnet: never set in the retail levels (deferred) */
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckCharacter(void *_p_vNative, void *_p_vEngine)
{
    tdstEngineObject *p_stN = (tdstEngineObject *)_p_vNative;
    tdstEngineObject *p_stE = (tdstEngineObject *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, h_3dData, eWideKind3dData);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_StandardGame, eWideKindStandardGame);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_Dynam, eWideKindDynam);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_Brain, eWideKindBrain);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_Cineinfo, eWideKindCineinfo);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_CollSet, eWideKindCollSet);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_MSWay, eWideKindWay);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_MSLight, eWideKindMSLight);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_SectInfo, eWideKindSectInfo);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_Micro, eWideKindMicro);
    GAM_M_vWideCheckDeferred(p_stE, h_MSPrtSrc);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_MSSound, eWideKindSound);
    GAM_M_vWideCheckDeferred(p_stE, h_AnimEffect);
    GAM_M_vWideCheckDeferred(p_stE, h_MSMagnet);
}

void GAM_fn_vWideCheckSectInfo(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToSectInfo p_stN = (MS_tdxHandleToSectInfo)_p_vNative;
    MS_tdxHandleToSectInfo p_stE = (MS_tdxHandleToSectInfo)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hCurrentSector, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNodeInSector, eWideKindSectCharacterNode);
    GAM_M_vWideCheckValue(p_stN, p_stE, stPreviousPosition);
}

void GAM_fn_vWideCheck3dData(void *_p_vNative, void *_p_vEngine)
{
    tdst3dData *p_stN = (tdst3dData *)_p_vNative;
    tdst3dData *p_stE = (tdst3dData *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, h_InitialState, eWideKindState);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_CurrentState, eWideKindState);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_FirstStateOfAction, eWideKindState);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_InitialObjectsTable, eWideKindObjectsTable);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_CurrentObjectsTable, eWideKindObjectsTable);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_Family, eWideKindFamily);
    GAM_M_vWideCheckValue(p_stN, p_stE, stGLIObjectMatrix);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stGLIObjectAbsoluteMatrix, eWideKindMatrix);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwCurrentFrame);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucRepeatAnimation);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNextEvent);
    GAM_M_vWideCheckDeferred(p_stE, d_ucEventActivation);
    GAM_M_vWideCheckDeferred(p_stE, p_stCurrentHieCouples);
    GAM_M_vWideCheckValue(p_stN, p_stE, wCurrentHieNbCouples);
    GAM_M_vWideCheckValue(p_stN, p_stE, wSizeOfArrayOfElts3d);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_StateInLastFrame, eWideKindState);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_WantedState, eWideKindState);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwForcedFrame);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucFlagEndState);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucFlagEndOfAnim);
    GAM_M_vWideCheckDeferred(p_stE, hArrayOfChannels);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulNumberOfChannels);
    GAM_M_vWideCheckDeferred(p_stE, hFirstActiveChannel);
    GAM_M_vWideCheckDeferred(p_stE, stFrame3d.p_stArrayOfElts3d);
    GAM_M_vWideCheckDeferred(p_stE, stFrame3d.p_stAngularSpeedMatrix);
    GAM_M_vWideCheckDeferred(p_stE, stFrame3d.p_stLinearSpeedVector);
    GAM_M_vWideCheckValue(p_stN, p_stE, stFrame3d.stHierarchy.ulNbOfCouples);
    GAM_M_vWideCheckDeferred(p_stE, stFrame3d.stHierarchy.d_stCouples);
    GAM_M_vWideCheckDeferred(p_stE, stFrame3d.p_stAnim);
    GAM_M_vWideCheckValue(p_stN, p_stE, stFrame3d.uwFrameNumber);
    GAM_M_vWideCheckValue(p_stN, p_stE, stFrame3d.ucMatrixUpdated);
    GAM_M_vWideCheckValue(p_stN, p_stE, stFrame3d.ucCacheEntry);
    GAM_M_vWideCheckDeferred(p_stE, hMorphChannelList);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulStartTime);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulTimeDelay);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulTimePreviousFrame);
    GAM_M_vWideCheckValue(p_stN, p_stE, sLastFrame);
    GAM_M_vWideCheckValue(p_stN, p_stE, bStateJustModified);
    GAM_M_vWideCheckValue(p_stN, p_stE, bSkipCurrentFrame);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stShadowMaterial, eWideKindGameMaterial);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stShadowTexture, eWideKindTexture);
    GAM_M_vWideCheckValue(p_stN, p_stE, xShadowScaleX);
    GAM_M_vWideCheckValue(p_stN, p_stE, xShadowScaleY);
    GAM_M_vWideCheckValue(p_stN, p_stE, xShadowQuality);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwNbEngineFrameSinceLastMechEvent);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucFrameRate);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucFlagModifState);
    GAM_M_vWideCheckValue(p_stN, p_stE, lDrawMaskInit);
    GAM_M_vWideCheckValue(p_stN, p_stE, lDrawMask);
    GAM_M_vWideCheckValue(p_stN, p_stE, lLastComputeFrame);
    GAM_M_vWideCheckValue(p_stN, p_stE, stLastEventGlobalPosition);
    GAM_M_vWideCheckValue(p_stN, p_stE, bAnimMatrixChanged);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucUserEventFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucBrainComputationFrequency);
    GAM_M_vWideCheckValue(p_stN, p_stE, cBrainCounter);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwBrainMainCounter);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucTransparency);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucLightComputationFrequency);
    GAM_M_vWideCheckValue(p_stN, p_stE, cLightCounter);
    GAM_M_vWideCheckValue(p_stN, p_stE, stSHWDeformationVector);
    GAM_M_vWideCheckValue(p_stN, p_stE, xSHWHeight);
}

void GAM_fn_vWideCheckBrain(void *_p_vNative, void *_p_vEngine)
{
    struct tdstBrain_ *p_stN = (struct tdstBrain_ *)_p_vNative;
    struct tdstBrain_ *p_stE = (struct tdstBrain_ *)_p_vEngine;

    /* a generated always's mind is a buffer (GAM/Specif/WideAlw.c) */
    if (p_stE->p_stMind != NULL && SNA_fn_p_vWideFind(SNA_fn_xWideSource(p_stE->p_stMind), eWideKindAlwaysMind) != NULL)
        GAM_M_vWideCheckPointer(p_stN, p_stE, p_stMind, eWideKindAlwaysMind);
    else
        GAM_M_vWideCheckPointer(p_stN, p_stE, p_stMind, eWideKindMind);
    GAM_M_vWideCheckValue(p_stN, p_stE, hLastCollidedGoThroughMaterial);
    GAM_M_vWideCheckValue(p_stN, p_stE, bWarnMechanicsFlag);
}
