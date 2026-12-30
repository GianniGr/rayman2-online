#if !defined(__3dData_H__)
#define __3dData_H__

#pragma once

struct tdstEngineObject_;

typedef struct tdst3dData_ * MS_tdxHandleTo3dData;

#include "GAM/InitEnum.h"
#include "GAM/Header.h"
#include "GAM/GAMLst.h"

#include "GAM/STRUCTUR/StdObjSt.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/STRUCTUR/Anim_s.h"

#include "cpa_std.h"
#include "SPO/HieHand.h"
#include "GAM.h"
#include "GAM/STRUCTUR/State.h"
#include "GAM/ChanList.h"
#include "GAM/ObjsTbls.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#undef EXTERN
#define EXTERN extern

#if !defined(GLI_TEXTURE_ST_H)
#define GLI_TEXTURE_ST_H
typedef struct GLI_tdstTexture_ GLI_tdstTexture ;
#endif

typedef struct tdst3dData_
{

    tdxHandleToState            h_InitialState;
    tdxHandleToState            h_CurrentState;

    tdxHandleToState            h_FirstStateOfAction;

	tdxHandleToObjectsTablesList h_InitialObjectsTable;

	tdxHandleToObjectsTablesList h_CurrentObjectsTable;

    tdxHandleToFamilyList       h_Family;

    POS_tdstCompletePosition stGLIObjectMatrix ;
    POS_tdstCompletePosition *p_stGLIObjectAbsoluteMatrix;

    unsigned short              uwCurrentFrame;
    unsigned char               ucRepeatAnimation;
    unsigned char               ucNextEvent;
    unsigned char               *d_ucEventActivation;

    tdstCouple                  *p_stCurrentHieCouples;

	unsigned short				wCurrentHieNbCouples;
	unsigned short				wSizeOfArrayOfElts3d;

    tdxHandleToState            h_StateInLastFrame;
    tdxHandleToState            h_WantedState;
    unsigned short              uwForcedFrame;
    unsigned char               ucFlagEndState;
    unsigned char               ucFlagEndOfAnim;

	CHN_tdxHandleToChannelArray hArrayOfChannels;

    unsigned long               ulNumberOfChannels;
    CHN_tdxHandleToChannel      hFirstActiveChannel;

    struct tdstFrame3d_         stFrame3d;

    CHN_tdxHandleToMorphList    hMorphChannelList;

    unsigned long               ulStartTime;

    unsigned long               ulTimeDelay;
    unsigned long               ulTimePreviousFrame;
    short                       sLastFrame;

    unsigned char               bStateJustModified;
    unsigned char               bSkipCurrentFrame;

	GMT_tdxHandleToGameMaterial  p_stShadowMaterial;
	GLI_tdstTexture              *p_stShadowTexture;

	MTH_tdxReal                  xShadowScaleX,xShadowScaleY;

	short                        xShadowQuality;

	unsigned short              uwNbEngineFrameSinceLastMechEvent;

    unsigned char               ucFrameRate;
    unsigned char               ucFlagModifState;

	long lDrawMaskInit;
	long lDrawMask;

	long lLastComputeFrame;

    MTH3D_tdstVector            stLastEventGlobalPosition;

    unsigned char               bAnimMatrixChanged;
    unsigned char               ucUserEventFlags;
    unsigned char               ucBrainComputationFrequency;
	char						cBrainCounter;
	unsigned short				uwBrainMainCounter;

    unsigned char               ucTransparency;

    unsigned char               ucLightComputationFrequency;
	char						cLightCounter;
	MTH3D_tdstVector			stSHWDeformationVector;
	MTH_tdxReal					xSHWHeight;

} tdst3dData;

#define C_Section3dDataDescription                "3dData"

#define C_Entry3dDataListOfState                 "ListOfState"

#define C_Entry3dDataInitialState                 "InitialState"
#define C_Entry3dDataInitialObjectsTable			  "InitialObjectsTable"
#define C_Entry3dDataShadowTexture                "ShadowTexture"
#define C_Entry3dDataShadowQuality                "ShadowQuality"
#define C_Entry3dDataShadowMaterial               "ShadowMaterial"
#define C_Entry3dDataShadowScale                  "ShadowScale"
#define C_Entry3dDataShadowHeight                 "ShadowHeight"
#define C_Entry3dDataDrawMask                     "DrawMask"
#define C_Entry3dDataBrainComputationFrequency		  "BrainComputationFrequency"
#define C_Entry3dDataLightComputationFrequency		  "LightComputationFrequency"

extern void fn_v3dDataAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleTo3dData fn_h_3dDataRealAlloc();
extern void fn_v3dDataFree(struct tdstEngineObject_ *p_stObject);
extern void fn_v3dDataInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_v3dDataDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_v3dDataCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);
extern void fn_v3dDataInitValueSAI(MS_tdxHandleTo3dData h_3dData);
extern void fn_v3dDataSavedValueSAI(MS_tdxHandleTo3dData h_3dData);
extern void fn_v3dDataFreeInitValueSAI(MS_tdxHandleTo3dData h_3dData);

extern unsigned long fn_ul3dDataSizeOf();

extern void fn_v3dDataSetFrameRate(MS_tdxHandleTo3dData h_3dData,unsigned char ucFrameRate);
extern void fn_v3dDataFactorFrameRate(MS_tdxHandleTo3dData _h3dData,unsigned long _ulFactor100);

extern BOOL fn_b3dDataGetUserEventFlag(MS_tdxHandleTo3dData h_3dData, unsigned char _ucFlagIndex, MTH3D_tdstVector *_p_stPosition  );
extern void fn_v3dDataSetUserEventFlag( MS_tdxHandleTo3dData h_3dData,unsigned char _ucFlagIndex, BOOL _bSet, MTH3D_tdstVector *_p_stPosition );

extern void fn_v3dDataSetBrainComputationFrequency(MS_tdxHandleTo3dData h_3dData,unsigned char _ucFrequency);
extern void fn_v3dDataSetLightComputationFrequency(MS_tdxHandleTo3dData h_3dData,unsigned char _ucFrequency);

extern void fn_v3dDataUpdateBrainCounter(HIE_tdxHandleToSuperObject _hCharacter);
extern ACP_tdxBool fn_b3dDataCanComputeBrain(HIE_tdxHandleToSuperObject _hCharacter);
extern void fn_v3dDataUpdateLightCounter(HIE_tdxHandleToSuperObject _hCharacter);
extern ACP_tdxBool fn_b3dDataCanComputeLight(HIE_tdxHandleToSuperObject _hCharacter);

extern void fn_vSetCharacterInvisible(HIE_tdxHandleToSuperObject _hCharacter);
extern void fn_vSetCharacterVisible(HIE_tdxHandleToSuperObject _hCharacter);

#define LME_INVALID	65535

extern void fn_vAllocArrayOfElts3d(MS_tdxHandleTo3dData h_3dData,unsigned short _wNumberOfElts3d);
extern void fn_vFreeArrayOfElts3d(MS_tdxHandleTo3dData h_3dData);

#include "GAM/STRUCTUR/Objects.h"

#include "SAI/SAI_Enum.h"
#include "SAI/SAI_Pub.h"
#include "TMP/Tmp_Ext.h"

#undef M_3dData_SAIFlags
#define M_3dData_SAIFlags	(SAI_tdeFlags)(SAI_eInitWhenPlayerDead|SAI_eInitWhenReinitTheMap|SAI_eInitWhenMapLoaded )

static __inline
POS_tdstCompletePosition *fn_p_st3dDataGetMatrixInit(MS_tdxHandleTo3dData h_3dData)
{
	return(POS_tdstCompletePosition *)SAI_fn_p_vGetTableValuePointerOf((void*)&h_3dData->stGLIObjectMatrix,M_3dData_SAIFlags);
}

static __inline
tdxHandleToState fn_h3dDataGetInitialState(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->h_InitialState);
}
static __inline
tdxHandleToState fn_h3dDataGetInitialStateSO (HIE_tdxHandleToSuperObject hSuperObj)
{
	return fn_h3dDataGetInitialState (M_GetMSHandle(hSuperObj,3dData));
}
static __inline
void fn_v3dDataSetInitialState(MS_tdxHandleTo3dData h_3dData, tdxHandleToState h_InitialState)
{
	h_3dData->h_InitialState = h_InitialState;
}

static __inline
tdxHandleToState fn_h3dDataGetCurrentState(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->h_CurrentState);
}
static __inline
void fn_v3dDataSetCurrentState(MS_tdxHandleTo3dData h_3dData, tdxHandleToState h_CurrentState)
{
	h_3dData->h_CurrentState = h_CurrentState;
}

static __inline
tdxHandleToState fn_h3dDataGetFirstStateOfAction(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->h_FirstStateOfAction);
}
static __inline
void fn_v3dDataSetFirstStateOfAction(MS_tdxHandleTo3dData h_3dData, tdxHandleToState h_FirstStateOfAction)
{
	h_3dData->h_FirstStateOfAction = h_FirstStateOfAction;
}

static __inline
tdxHandleToObjectsTablesList fn_h3dDataGetCurrentObjectsTable(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->h_CurrentObjectsTable);
}
static __inline
void fn_v3dDataSetCurrentObjectsTable(MS_tdxHandleTo3dData h_3dData, tdxHandleToObjectsTablesList h_CurrentObjectsTable)
{
	h_3dData->h_CurrentObjectsTable = h_CurrentObjectsTable;
}

static __inline
tdxHandleToObjectsTablesList fn_h3dDataGetInitialObjectsTable(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->h_InitialObjectsTable);
}
static __inline
void fn_v3dDataSetInitialObjectsTable(MS_tdxHandleTo3dData h_3dData, tdxHandleToObjectsTablesList h_InitialObjectsTable)
{
	h_3dData->h_InitialObjectsTable = h_InitialObjectsTable;
}

static __inline
tdxHandleToFamilyList fn_h3dDataGetFamily(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->h_Family);
}
static __inline
void fn_v3dDataSetFamily(MS_tdxHandleTo3dData h_3dData,tdxHandleToFamilyList h_Family)
{
	h_3dData->h_Family = h_Family;
}

static __inline
POS_tdstCompletePosition *fn_p_st3dDataGetAbsoluteMatrix(MS_tdxHandleTo3dData _h_3dData)
{
	return((_h_3dData->p_stGLIObjectAbsoluteMatrix));
}
static __inline
void fn_v3dDataSetAbsoluteMatrix(MS_tdxHandleTo3dData _h_3dData,POS_tdstCompletePosition *_p_stMatrix)
{
	_h_3dData->p_stGLIObjectAbsoluteMatrix = _p_stMatrix;
}
static __inline
void fn_v3dDataCopyAbsoluteMatrix(MS_tdxHandleTo3dData _h_3dData,POS_tdstCompletePosition *_p_stMatrix)
{
	POS_fn_vCopyMatrix(_h_3dData->p_stGLIObjectAbsoluteMatrix,_p_stMatrix);
}

static __inline
POS_tdstCompletePosition *fn_p_st3dDataGetMatrix(MS_tdxHandleTo3dData h_3dData)
{
	return(&(h_3dData->stGLIObjectMatrix));
}

static __inline
void fn_v3dDataSetMatrix(MS_tdxHandleTo3dData h_3dData, POS_tdxHandleToPosition _hMatrix)
{
	POS_fn_vCopyMatrix(&(h_3dData->stGLIObjectMatrix), _hMatrix);
}

static __inline
unsigned short fn_uw3dDataGetCurrentFrame(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->uwCurrentFrame);
}
static __inline
void fn_v3dDataSetCurrentFrame(MS_tdxHandleTo3dData h_3dData,unsigned short uwCurrentFrame)
{
	h_3dData->uwCurrentFrame = uwCurrentFrame;
}

static __inline
tdstCouple *fn_p_st3dDataGetCurrentHieCouples(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->p_stCurrentHieCouples);
}
static __inline
void fn_v3dDataSetCurrentHieCouples(MS_tdxHandleTo3dData h_3dData,tdstCouple *_p_stCpl)
{
	h_3dData->p_stCurrentHieCouples = _p_stCpl;
}

static __inline
unsigned long fn_ul3dDataGetCurrentHieNbCouples(MS_tdxHandleTo3dData h_3dData)
{
	return((unsigned long)h_3dData->wCurrentHieNbCouples);
}
static __inline
void fn_v3dDataSetCurrentHieNbCouples(MS_tdxHandleTo3dData h_3dData,unsigned long _ulNbCpl)
{
	h_3dData->wCurrentHieNbCouples = (unsigned short)_ulNbCpl;
}

static __inline
unsigned short fn_w3dDataGetSizeOfArrayOfElts3d(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->wSizeOfArrayOfElts3d);
}
static __inline
void fn_v3dDataSetSizeOfArrayOfElts3d(MS_tdxHandleTo3dData h_3dData,unsigned short _wSize)
{
	h_3dData->wSizeOfArrayOfElts3d = _wSize;
}

static __inline
unsigned char fn_uc3dDataGetRepeatAnimation(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->ucRepeatAnimation);
}
static __inline
void fn_v3dDataSetRepeatAnimation(MS_tdxHandleTo3dData h_3dData,unsigned char ucRepeatAnimation)
{
	h_3dData->ucRepeatAnimation = ucRepeatAnimation;
}

static __inline
void fn_v3dDataDecRepeatAnimation(MS_tdxHandleTo3dData h_3dData)
{
	(h_3dData->ucRepeatAnimation)--;
}
static __inline
unsigned char fn_uc3dDataGetNextEvent(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->ucNextEvent);
}

static __inline
void fn_v3dDataSetNextEvent(MS_tdxHandleTo3dData h_3dData,unsigned char ucNextEvent)
{
	h_3dData->ucNextEvent = ucNextEvent;
}
static __inline
void fn_v3dDataAddNextEvent(MS_tdxHandleTo3dData h_3dData,char _cNextEvent)
{
	h_3dData->ucNextEvent = (unsigned char)((long)(h_3dData->ucNextEvent)+(long)_cNextEvent);
}
static __inline
void fn_v3dDataAllocateEventActivation(MS_tdxHandleTo3dData h_3dData,unsigned long ulNumber)
{
	h_3dData->d_ucEventActivation = ( unsigned char * )TMP_M_p_Malloc(sizeof( unsigned char ) * ulNumber );
}

static __inline
void fn_v3dDataFreeEventActivation(MS_tdxHandleTo3dData h_3dData)
{
	if (h_3dData->d_ucEventActivation)
		TMP_M_Free(h_3dData->d_ucEventActivation );
}
static __inline
void fn_v3dDataSetEventActivationByIndex(MS_tdxHandleTo3dData h_3dData,unsigned long ulIndex,unsigned char ucValue)
{
	h_3dData->d_ucEventActivation[ulIndex] = ucValue;
}

static __inline
unsigned char fn_uc3dDataGetEventActivationByIndex(MS_tdxHandleTo3dData h_3dData,unsigned long ulIndex)
{
	return(h_3dData->d_ucEventActivation[ulIndex]);
}
static __inline
void fn_v3dDataAddEventActivationByIndex(MS_tdxHandleTo3dData h_3dData,unsigned long ulIndex,char _cValue)
{
	h_3dData->d_ucEventActivation[ulIndex] = (unsigned char)((long)(h_3dData->d_ucEventActivation[ulIndex])+(long)_cValue);
}

static __inline
struct tdstFrame3d_ *fn_p_st3dDataGetCurrentFrame(MS_tdxHandleTo3dData h_3dData)
{
	return(&h_3dData->stFrame3d);
}

static __inline
tdxHandleToState fn_h3dDataGetWantedState(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->h_WantedState);
}
static __inline
void fn_v3dDataSetWantedState(MS_tdxHandleTo3dData h_3dData,tdxHandleToState h_WantedState)
{
	h_3dData->h_WantedState = h_WantedState;
}
static __inline
void fn_v3dDataSetStateInLastFrame(MS_tdxHandleTo3dData h_3dData,tdxHandleToState h_StateInLastFrame)
{
	h_3dData->h_StateInLastFrame = h_StateInLastFrame;
}

static __inline
unsigned char fn_uc3dDataGetFlagModifState(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->ucFlagModifState);
}
static __inline
void fn_v3dDataSetFlagModifState(MS_tdxHandleTo3dData h_3dData,unsigned char ucFlagModifState)
{
	h_3dData->ucFlagModifState = ucFlagModifState;
}

static __inline
void fn_v3dDataSetAnimMatrixHasChanged(MS_tdxHandleTo3dData h_3dData)
{
	h_3dData->bAnimMatrixChanged = TRUE;
}
static __inline
void fn_v3dDataResetAnimMatrixHasChanged(MS_tdxHandleTo3dData h_3dData)
{
	h_3dData->bAnimMatrixChanged = FALSE;
}

static __inline
BOOL fn_b3dDataHasAnimMatrixChanged(MS_tdxHandleTo3dData h_3dData)
{
	return h_3dData->bAnimMatrixChanged;
}

static __inline
unsigned char fn_uc3dDataGetFlagEndOfAnim(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->ucFlagEndOfAnim);
}
static __inline
void fn_v3dDataSetFlagEndOfAnim(MS_tdxHandleTo3dData h_3dData,unsigned char ucFlagEndOfAnim)
{
	h_3dData->ucFlagEndOfAnim = ucFlagEndOfAnim;
}

static __inline
unsigned short fn_uw3dDataGetForcedFrame(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->uwForcedFrame);
}
static __inline
void fn_v3dDataSetForcedFrame(MS_tdxHandleTo3dData h_3dData,unsigned short uwForcedFrame)
{
	h_3dData->uwForcedFrame = uwForcedFrame;
}

static __inline
unsigned char fn_uc3dDataGetFlagEndState(MS_tdxHandleTo3dData h_3dData)
{
	return(h_3dData->ucFlagEndState);
}
static __inline
void fn_v3dDataSetFlagEndState(MS_tdxHandleTo3dData h_3dData,unsigned char ucFlagEndState)
{
	h_3dData->ucFlagEndState = ucFlagEndState;
}

static __inline
CHN_tdxHandleToChannelArray fn_h3dDataGetChannelSOList(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->hArrayOfChannels);
}

static __inline
CHN_tdxHandleToMorphList fn_h3dDataGetMorphList(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->hMorphChannelList);
}

static __inline
unsigned long fn_ul3dDataGetNumberOfChannels(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->ulNumberOfChannels);
}

static __inline
void fn_v3dDataSetNumberOfChannels(MS_tdxHandleTo3dData h_3dData, unsigned long ulNum)
{
	h_3dData->ulNumberOfChannels = ulNum;
}

static __inline
void fn_v3dDataSetChannelSOList(MS_tdxHandleTo3dData h_3dData,CHN_tdxHandleToChannelArray hArray)
{
	h_3dData->hArrayOfChannels=hArray;
}

static __inline
void fn_v3dDataSetFirstActiveChannel(MS_tdxHandleTo3dData h_3dData, CHN_tdxHandleToChannel hFirstActiveChannel)
{
	h_3dData->hFirstActiveChannel = hFirstActiveChannel;
}

static __inline
CHN_tdxHandleToChannel fn_h3dDataGetFirstActiveChannel(MS_tdxHandleTo3dData h_3dData)
{
	return h_3dData->hFirstActiveChannel;
}

static __inline
unsigned long fn_ul3dDataGetStartTime(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->ulStartTime);
}

static __inline
void fn_v3dDataSetStartTime(MS_tdxHandleTo3dData h_3dData,unsigned long ulValue)
{
	h_3dData->ulStartTime=ulValue;
}

static __inline
BOOL fn_b3dDataGetSkipCurrentFrame(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->bSkipCurrentFrame);
}

static __inline
void fn_v3dDataSetSkipCurrentFrame(MS_tdxHandleTo3dData h_3dData,BOOL bValue)
{
	h_3dData->bSkipCurrentFrame=(unsigned char)bValue;
}

static __inline
unsigned long fn_ul3dDataGetTimeDelay(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->ulTimeDelay);
}

static __inline
void fn_v3dDataSetTimeDelay(MS_tdxHandleTo3dData h_3dData,unsigned long ulValue)
{
	h_3dData->ulTimeDelay=ulValue;
}

static __inline
unsigned long fn_ul3dDataGetTimePreviousFrame(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->ulTimePreviousFrame);
}

static __inline
void fn_v3dDataSetTimePreviousFrame(MS_tdxHandleTo3dData h_3dData,unsigned long ulValue)
{
	h_3dData->ulTimePreviousFrame=ulValue;
}

static __inline
short fn_s3dDataGetLastFrame(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->sLastFrame);
}

static __inline
void fn_v3dDataSetLastFrame(MS_tdxHandleTo3dData h_3dData,short sValue)
{
	h_3dData->sLastFrame=sValue;
}

static __inline
BOOL fn_b3dDataGetStateJustModified(MS_tdxHandleTo3dData h_3dData)
{
	return (h_3dData->bStateJustModified);
}

static __inline
void fn_v3dDataSetStateJustModified(MS_tdxHandleTo3dData h_3dData,BOOL bValue)
{
	h_3dData->bStateJustModified=(unsigned char)bValue;
}

static __inline
unsigned short fn_uw3dDataGetNbEngineFrameSinceLastMechEvent(MS_tdxHandleTo3dData h_3dData)
{
	return h_3dData->uwNbEngineFrameSinceLastMechEvent;
}

static __inline
void fn_v3dDataSetNbEngineFrameSinceLastMechEvent(MS_tdxHandleTo3dData h_3dData,unsigned short uwValue)
{
	h_3dData->uwNbEngineFrameSinceLastMechEvent=uwValue;
}

static __inline
unsigned char fn_uc3dDataGetFrameRate(MS_tdxHandleTo3dData h_3dData)
{
	return h_3dData->ucFrameRate;
}
static __inline
MTH_tdxReal fn_x3dDataGetShadowScaleX(MS_tdxHandleTo3dData _h3dData)
{
	return _h3dData->xShadowScaleX;
}
static __inline
void fn_v3dDataSetShadowScaleX(MS_tdxHandleTo3dData _h3dData, MTH_tdxReal _xScaleX)
{
	_h3dData->xShadowScaleX=_xScaleX;
}

static __inline
MTH_tdxReal fn_x3dDataGetShadowScaleY(MS_tdxHandleTo3dData _h3dData)
{
	return _h3dData->xShadowScaleY;
}
static __inline
void fn_v3dDataSetShadowScaleY(MS_tdxHandleTo3dData _h3dData, MTH_tdxReal _xScaleY)
{
	_h3dData->xShadowScaleY=_xScaleY;
}

static __inline
short fn_x3dDataGetShadowQuality(MS_tdxHandleTo3dData _h3dData)
{
	return _h3dData->xShadowQuality;
}
static __inline
void fn_v3dDataSetShadowQuality(MS_tdxHandleTo3dData _h3dData, short _xQuality)
{
	_h3dData->xShadowQuality=_xQuality;
}

static __inline
void fn_v3dDataSetShadowTexture(MS_tdxHandleTo3dData _h3dData,GLI_tdstTexture * _p_stShadowTexture)
{
	_h3dData->p_stShadowTexture = _p_stShadowTexture;
}

static __inline
void fn_v3dDataSetShadowMaterial(MS_tdxHandleTo3dData _h3dData,GMT_tdxHandleToGameMaterial _p_stShadowMaterial)
{
	_h3dData->p_stShadowMaterial = _p_stShadowMaterial;
}

static __inline
MTH_tdxReal fn_x3dDataGetShadowScaleXFromSO(HIE_tdxHandleToSuperObject _hSO)
{
	return M_GetMSHandle(_hSO,3dData)->xShadowScaleX;
}
static __inline
void fn_v3dDataSetShadowScaleXInSO(HIE_tdxHandleToSuperObject _hSO, MTH_tdxReal _xScaleX)
{
	M_GetMSHandle(_hSO,3dData)->xShadowScaleX=_xScaleX;
}

static __inline
MTH_tdxReal fn_x3dDataGetShadowScaleYFromSO(HIE_tdxHandleToSuperObject _hSO)
{
	return M_GetMSHandle(_hSO,3dData)->xShadowScaleY;
}
static __inline
void fn_v3dDataSetShadowScaleYInSO(HIE_tdxHandleToSuperObject _hSO, MTH_tdxReal _xScaleY)
{
	M_GetMSHandle(_hSO,3dData)->xShadowScaleY=_xScaleY;
}

static __inline
short fn_x3dDataGetShadowQualityFromSO(HIE_tdxHandleToSuperObject _hSO)
{
	return M_GetMSHandle(_hSO,3dData)->xShadowQuality;
}

static __inline
GMT_tdxHandleToGameMaterial fn_x3dDataGetShadowMaterialFromSO(HIE_tdxHandleToSuperObject _hSO)
{
	return M_GetMSHandle(_hSO,3dData)->p_stShadowMaterial;
}

static __inline
MTH3D_tdstVector	*fn_p_st3dDataGetSHWDeformationVector(MS_tdxHandleTo3dData _h3dData)
{
	return &(_h3dData->stSHWDeformationVector);
}

static __inline
MTH_tdxReal	*fn_p_x3dDataGetSHWHeight(MS_tdxHandleTo3dData _h3dData)
{
	return &(_h3dData->xSHWHeight);
}

static __inline
MTH3D_tdstVector	*fn_p_st3dDataGetSHWDeformationVectorFromSO(HIE_tdxHandleToSuperObject _hSO)
{
	return &(M_GetMSHandle(_hSO,3dData)->stSHWDeformationVector);
}

static __inline
MTH_tdxReal	*fn_p_x3dDataGetSHWHeightFromSO(HIE_tdxHandleToSuperObject _hSO)
{
	return &(M_GetMSHandle(_hSO,3dData)->xSHWHeight);
}

static __inline
void fn_v3dDataSetDrawMask(MS_tdxHandleTo3dData _h3dData,long _lDrawMask)
{
	_h3dData->lDrawMask = _lDrawMask;
}

static __inline
long fn_l3dDataGetDrawMask(MS_tdxHandleTo3dData _h3dData)
{
	return _h3dData->lDrawMask;
}

static __inline
unsigned char fn_uc3dDataGetBrainComputationFrequency(MS_tdxHandleTo3dData h_3dData)
{
	return(unsigned char)(h_3dData ? h_3dData->ucBrainComputationFrequency : 1);
}

static __inline
unsigned char fn_uc3dDataGetBrainComputationFrequencySO(HIE_tdxHandleToSuperObject _hCharacter)
{
	return(unsigned char)(_hCharacter ? fn_uc3dDataGetBrainComputationFrequency( M_GetMSHandle(_hCharacter,3dData) ) : 1);
}

static __inline
unsigned char fn_uc3dDataGetLightComputationFrequency(MS_tdxHandleTo3dData h_3dData)
{
	return(unsigned char)(h_3dData ? h_3dData->ucLightComputationFrequency : 1);
}

static __inline
unsigned char fn_uc3dDataGetLightComputationFrequencySO(HIE_tdxHandleToSuperObject _hCharacter)
{
	return(unsigned char)(_hCharacter ? fn_uc3dDataGetLightComputationFrequency( M_GetMSHandle(_hCharacter,3dData) ) : 1);
}

static __inline
void fn_vInitBubbleEffect()
{
}

static __inline
BOOL fn_l3dDataGetLastComputeEngineFrame(MS_tdxHandleTo3dData h_3dData)
{
	return h_3dData->lLastComputeFrame;
}

static __inline
void fn_v3dDataSetLastComputeEngineFrame(MS_tdxHandleTo3dData h_3dData,long lLastComputeFrame)
{
	h_3dData->lLastComputeFrame=lLastComputeFrame;
}

static __inline
unsigned char fn_uc3dDataGetUserEventFlags(MS_tdxHandleTo3dData h_3dData)
{
	return h_3dData->ucUserEventFlags;
}

static __inline
void fn_v3dDataSetUserEventFlags(MS_tdxHandleTo3dData h_3dData,unsigned char _ucFlags)
{
	h_3dData->ucUserEventFlags = _ucFlags;
}

static __inline
void fn_v3dDataUpdateMainBrainCounter(MS_tdxHandleTo3dData h_3dData)
{
	if(h_3dData) h_3dData->uwBrainMainCounter++;
}

static __inline
unsigned short fn_uw3dDataGetMainBrainCounter(MS_tdxHandleTo3dData h_3dData)
{
	return(unsigned short)(h_3dData ? h_3dData->uwBrainMainCounter : 0);
}

#endif
