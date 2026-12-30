#include "GAM.h"
#include "GAM/PlayAnim.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "GAM/STRUCTUR/State.h"
#include "GAM/Actions/3dData.h"
#include "GAM/Family.h"
#include "SAI/SAI.h"
#include "ERM/CpaError.h"
#include "RND/RND.h"

#ifdef ACP_PC_RETAIL_LAYOUT
typedef char GAM_PC_ct_3dData_lDrawMask[(offsetof(tdst3dData, lDrawMask) == 0xE8) ? 1 : -1];
typedef char GAM_PC_ct_3dData_xSHWHeight[(offsetof(tdst3dData, xSHWHeight) == 0x114) ? 1 : -1];
typedef char GAM_PC_ct_3dData_sizeof[(sizeof(tdst3dData) == 0x118) ? 1 : -1];
#endif
#include <string.h>
#include "TMP/Tmp_Ext.h"
#include "GAM/InitEnum.h"

#include "GAM/ErrGame.h"
#include "GAM/Macros.h"
#include "GAM/ZeMem.h"
#include "HIE/HieSpObj.h"

#define C3D_M_h3dData(p) ((MS_tdxHandleTo3dData)(p)->h_3dData)

/* 0x004194B0 */
tdxHandleToObjectsTableElement fn_d_hGetInitObjectsTable(tdxHandleToObjectsTablesList h_ObjectsTablesListElement)
{
    return h_ObjectsTablesListElement->d_stInitObjectsTable;
}

/* 0x00403290 */
void __cdecl fn_v3dDataSavedValueSAI(MS_tdxHandleTo3dData h_3dData)
{
}

#include "GAM/ChanList.h"
#include "GAM/PlayAnim/PlayAnim.h"

/* 0x004180F0 */
void __cdecl fn_v3dDataAlloc(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_3dData != NULL)
        M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

    p_stObject->h_3dData = fn_h_3dDataRealAlloc();
    fn_v3dDataInitValueSAI(p_stObject->h_3dData);
}

/* 0x00418170 */
MS_tdxHandleTo3dData __cdecl fn_h_3dDataRealAlloc(void)
{
    MS_tdxHandleTo3dData h_3dData;

    h_3dData = (MS_tdxHandleTo3dData)M_p_GameMallocInHLM(fn_ul3dDataSizeOf());
    POS_fn_vSetIdentityMatrix(fn_p_st3dDataGetMatrix(h_3dData));

    fn_v3dDataSetFlagEndState(h_3dData,FALSE);
    fn_v3dDataSetFlagEndOfAnim(h_3dData,FALSE);
    fn_v3dDataSetFlagModifState(h_3dData,FALSE);
    fn_v3dDataSetForcedFrame(h_3dData,0);

    fn_p_st3dDataGetCurrentFrame (h_3dData) -> p_stArrayOfElts3d = NULL;
    fn_v3dDataSetSizeOfArrayOfElts3d (h_3dData , 0);
    h_3dData->hMorphChannelList = NULL;

    fn_v3dDataSetStateInLastFrame(h_3dData,NULL);
    fn_v3dDataSetWantedState(h_3dData,NULL);
    fn_v3dDataSetCurrentState(h_3dData,NULL);

    fn_v3dDataSetCurrentObjectsTable(h_3dData,NULL);
    fn_v3dDataSetInitialObjectsTable(h_3dData,NULL);

    h_3dData->ulStartTime=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    h_3dData->bSkipCurrentFrame=FALSE;
    h_3dData->ulTimeDelay=0;
    h_3dData->sLastFrame=-1;
    h_3dData->bStateJustModified=FALSE;
    h_3dData->uwNbEngineFrameSinceLastMechEvent = LME_INVALID;
    h_3dData->ucFrameRate = 0;

    h_3dData->lDrawMask = GLI_C_lAllIsEnable;
    h_3dData->lDrawMaskInit = GLI_C_lAllIsEnable;

    fn_v3dDataSetShadowScaleX(h_3dData, MTH_C_ONE);
    fn_v3dDataSetShadowScaleY(h_3dData, MTH_C_ONE);

    fn_v3dDataSetShadowQuality(h_3dData, 2);
    fn_v3dDataSetShadowTexture(h_3dData, NULL);
    fn_v3dDataSetShadowMaterial(h_3dData, NULL);
    MTH3D_M_vNullVector(fn_p_st3dDataGetSHWDeformationVector(h_3dData));
    *fn_p_x3dDataGetSHWHeight(h_3dData) = 0.2f;

    fn_v3dDataSetBrainComputationFrequency(h_3dData, 1);
    h_3dData->cBrainCounter = -1;

    h_3dData->uwBrainMainCounter = (unsigned short)RND_fn_lGetLongRandomValue(0, 1, 0x11);

    fn_v3dDataSetLightComputationFrequency(h_3dData, 1);
    h_3dData->cLightCounter = -1;

    h_3dData->ucTransparency = 255;

    return(h_3dData);
}

/* 0x004182A0 */
void __cdecl fn_v3dDataFree(struct tdstEngineObject_ *p_stObject)
{
	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_3dData==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	fn_v3dDataFreeInitValueSAI(p_stObject->h_3dData);

	PLA_fn_vDesInitAllChildOfCharacter(NULL,p_stObject);
	fn_vFreeMorphList(&(p_stObject->h_3dData->hMorphChannelList));

	M_GameFreeInHLM(p_stObject->h_3dData);
}

/* 0x00418340 */
void __cdecl fn_v3dDataInit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
    tdxHandleToObjectsTablesList hOTLE;

    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_3dData == NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    if ((eObjectInit == OTI_LoadSavedGame) || (eObjectInit == OTI_Always))
    {
        HIE_tdxHandleToSuperObject hFather,hCharacter;

        fn_v3dDataSetMatrix(p_stObject->h_3dData,fn_p_st3dDataGetMatrixInit(p_stObject->h_3dData));

        hCharacter = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);

        if ( hCharacter && (hFather = HIE_fn_hGetSuperObjectFather(hCharacter)) != NULL )
        {

            POS_fn_vMulMatrixMatrix(
                fn_p_st3dDataGetAbsoluteMatrix(p_stObject->h_3dData),
                HIE_fn_hGetSuperObjectGlobalMatrix(hFather),
                fn_p_st3dDataGetMatrix(p_stObject->h_3dData)
                );

        }
    }

    {
        HIE_tdxHandleToSuperObject   h_SupObject;

        h_SupObject = M_GetSuperObject(p_stObject);
        if (h_SupObject)
        {
            h_SupObject->fTransparenceLevel = MTH_M_xLongToReal(p_stObject->h_3dData->ucTransparency);
        }
    }

    switch(eObjectInit)
    {
    case OTI_WhenGameStart:
        break;
    case OTI_MapLoaded:
        fn_v3dDataInitValueSAI(p_stObject->h_3dData);
        fn_v3dDataSavedValueSAI(p_stObject->h_3dData);
        p_stObject->h_3dData->hArrayOfChannels = NULL;
        p_stObject->h_3dData->ulNumberOfChannels = p_stObject->h_3dData->h_Family->ulNumberOfChannels;

    case OTI_LoadSavedGame:
    case OTI_PlayerDead:
    case OTI_ReinitTheMap:
        p_stObject->h_3dData->bAnimMatrixChanged = TRUE;
        fn_vTakeControlOfChannel(p_stObject, (unsigned short)-1, FALSE);
        fn_v3dDataSetStartTime(p_stObject->h_3dData,0);
        fn_v3dDataSetTimeDelay(p_stObject->h_3dData,0);
        fn_v3dDataSetTimePreviousFrame(p_stObject->h_3dData,0);

        PLA_fn_vDesInitAllChildOfCharacter(M_GetSuperObject(p_stObject), p_stObject);

        memset(&p_stObject->h_3dData->stFrame3d,0,sizeof(struct tdstFrame3d_));

        fn_v3dDataSetCurrentHieCouples(p_stObject->h_3dData,NULL);
        fn_v3dDataSetCurrentHieNbCouples(p_stObject->h_3dData,0);
        fn_v3dDataSetSizeOfArrayOfElts3d(p_stObject->h_3dData,0);

        p_stObject->h_3dData->lLastComputeFrame=0;

        p_stObject->h_3dData->bStateJustModified=FALSE;
        fn_v3dDataSetFrameRate(p_stObject->h_3dData,0);

        fn_v3dDataSetCurrentState(p_stObject->h_3dData,NULL);

        p_stObject->h_3dData->stFrame3d.p_stArrayOfElts3d = NULL;
        p_stObject->h_3dData->stFrame3d.p_stAnim = NULL;

        p_stObject->h_3dData->lDrawMask = p_stObject->h_3dData->lDrawMaskInit;
        p_stObject->h_3dData->cBrainCounter = -1;
        p_stObject->h_3dData->bSkipCurrentFrame = FALSE;
        C3D_M_h3dData(p_stObject)->cLightCounter = -1;

    case OTI_AlwaysCreated:
        fn_vInitMorphList(&(p_stObject->h_3dData->hMorphChannelList));

        hOTLE=fn_h3dDataGetInitialObjectsTable(p_stObject->h_3dData);
        if (hOTLE != NULL && fn_d_hGetInitObjectsTable(hOTLE) != NULL)
            fn_vReInitObjectTable(hOTLE);

        C3D_M_h3dData(p_stObject)->uwBrainMainCounter = (unsigned short)RND_fn_lGetLongRandomValue(0, 1, 0x11);

        fn_v3dDataSetBrainComputationFrequency(p_stObject->h_3dData,1);
        break;
    }

    if (M_GetSuperObject(p_stObject) != NULL)
    {
        PLA_fn_vInitNewState(M_GetSuperObject(p_stObject),fn_h3dDataGetInitialState(p_stObject->h_3dData));
        HIE_fn_vSetSuperObjectDrawMask(M_GetSuperObject(p_stObject),p_stObject->h_3dData->lDrawMask);
    }
}

/* 0x00418600 */
void __cdecl fn_v3dDataDesinit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_3dData==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	switch(eObjectInit)
	{
	case OTI_ReinitTheMap:
		break;
	case OTI_MapLoaded:
		PLA_fn_vDesInitAllChildOfCharacter(M_GetSuperObject(p_stObject),p_stObject);
		fn_vFreeMorphList(&(p_stObject->h_3dData->hMorphChannelList));
		break;
	case OTI_PlayerDead:
		break;
	default:
		break;
	}
}

unsigned long __cdecl fn_ul3dDataSizeOf(void)
{
	return(sizeof(struct tdst3dData_));
}

/* 0x004186B0 */
void __cdecl fn_v3dDataInitValueSAI(MS_tdxHandleTo3dData h_3dData)
{
    SAI_fn_bInsertArrayInTable((void *)&h_3dData->stGLIObjectMatrix,
                               sizeof(POS_tdstCompletePosition), M_3dData_SAIFlags);
}

/* 0x004186D0 */
void __cdecl fn_v3dDataFreeInitValueSAI(MS_tdxHandleTo3dData h_3dData)
{
    SAI_fn_bRemoveValueFromTable((void *)&h_3dData->stGLIObjectMatrix, M_3dData_SAIFlags);
}

/* 0x004186F0 */
void __cdecl fn_v3dDataCopyClone(struct tdstEngineObject_ *_p_stObjectDest,
                                 struct tdstEngineObject_ *_p_stObjectSrc)
{
	void *			pv_tmp1 = _p_stObjectDest->h_3dData->hArrayOfChannels;
	void *			pv_tmp2 = _p_stObjectDest->h_3dData->stFrame3d.p_stArrayOfElts3d;
	void *			pv_tmp3 = _p_stObjectDest->h_3dData->hFirstActiveChannel;
	void *			pv_tmp4 = _p_stObjectDest->h_3dData->hMorphChannelList;
	unsigned short	wSize	= fn_w3dDataGetSizeOfArrayOfElts3d(_p_stObjectDest->h_3dData);

	memcpy(_p_stObjectDest->h_3dData,_p_stObjectSrc->h_3dData,fn_ul3dDataSizeOf());

	_p_stObjectDest->h_3dData->hArrayOfChannels = pv_tmp1;
	_p_stObjectDest->h_3dData->stFrame3d.p_stArrayOfElts3d = pv_tmp2;
	_p_stObjectDest->h_3dData->hFirstActiveChannel = pv_tmp3;
	_p_stObjectDest->h_3dData->hMorphChannelList = pv_tmp4;
	fn_v3dDataSetSizeOfArrayOfElts3d(_p_stObjectDest->h_3dData,wSize);
}

/* 0x00418790 */
void __cdecl fn_v3dDataSetFrameRate(MS_tdxHandleTo3dData h_3dData, unsigned char ucFrameRate)
{
    unsigned long ulNbFrames;

    if (ucFrameRate > 1)
    {
        ulNbFrames = (g_stEngineStructure.stEngineTimer.ulCurrentTimerCount - h_3dData->ulStartTime) * h_3dData->ucFrameRate;
        h_3dData->ulStartTime = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount - ulNbFrames / ucFrameRate;
    }
    h_3dData->ucFrameRate = ucFrameRate;
}

/* 0x004187E0 */
void __cdecl fn_v3dDataFactorFrameRate(MS_tdxHandleTo3dData _h3dData, unsigned long _ulFactor100)
{
    unsigned long ulNbFrames;
    unsigned char ucFrameRate =
        (unsigned char)(fn_scGetSpeedInState(fn_h3dDataGetCurrentState(_h3dData)) * _ulFactor100 / 100L);

    if (ucFrameRate > 1)
    {
        ulNbFrames = (g_stEngineStructure.stEngineTimer.ulCurrentTimerCount - _h3dData->ulStartTime) * _h3dData->ucFrameRate;
        _h3dData->ulStartTime = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount - ulNbFrames / ucFrameRate;
        _h3dData->ucFrameRate = ucFrameRate;
    }
}

/* 0x00418850 */
void __cdecl fn_v3dDataSetBrainComputationFrequency(MS_tdxHandleTo3dData h_3dData, unsigned char _ucFrequency)
{
    h_3dData->ucBrainComputationFrequency = _ucFrequency;
    if (h_3dData->cBrainCounter >= h_3dData->ucBrainComputationFrequency)
        h_3dData->cBrainCounter = 0;
}

/* 0x00418880 */
void __cdecl fn_v3dDataUpdateBrainCounter(HIE_tdxHandleToSuperObject _hCharacter)
{
    if (_hCharacter && M_GetMSHandle(_hCharacter, 3dData))
    {
        MS_tdxHandleTo3dData h_3dData = M_GetMSHandle(_hCharacter, 3dData);

        h_3dData->cBrainCounter++;
        if (h_3dData->cBrainCounter >= h_3dData->ucBrainComputationFrequency)
            h_3dData->cBrainCounter = 0;
    }
}

ACP_tdxBool __cdecl fn_b3dDataCanComputeBrain(HIE_tdxHandleToSuperObject _hCharacter)
{
    if (_hCharacter && M_GetMSHandle(_hCharacter, 3dData))
    {
        MS_tdxHandleTo3dData h_3dData = M_GetMSHandle(_hCharacter, 3dData);

        return (ACP_tdxBool)(h_3dData->cBrainCounter == 0);
    }
    return TRUE;
}

/* 0x004188F0 */
void __cdecl fn_v3dDataSetLightComputationFrequency(MS_tdxHandleTo3dData h_3dData, unsigned char _ucFrequency)
{
    h_3dData->ucLightComputationFrequency = _ucFrequency;
    if (h_3dData->cLightCounter >= h_3dData->ucLightComputationFrequency)
        h_3dData->cLightCounter = 0;
}

/* 0x00418920 */
void fn_v3dDataUpdateLightCounter(HIE_tdxHandleToSuperObject hSprObj)
{
    MS_tdxHandleTo3dData h_3dData;

    if (hSprObj != NULL) {
        h_3dData = M_GetMSHandle(hSprObj, 3dData);
        if (h_3dData != NULL) {
            if (++h_3dData->cLightCounter == h_3dData->ucLightComputationFrequency) {
                h_3dData->cLightCounter = 0;
            }
        }
    }
}

/* 0x00418960 */
ACP_tdxBool fn_b3dDataCanComputeLight(HIE_tdxHandleToSuperObject _hCharacter)
{
    return TRUE;
}

/* 0x00418970 */
BOOL fn_b3dDataGetUserEventFlag(MS_tdxHandleTo3dData h_3dData, unsigned char _ucFlagIndex, MTH3D_tdstVector *_p_stPosition  )
{
    unsigned char ucMask = (unsigned char) (1 << _ucFlagIndex);
    if ( _p_stPosition )
        *_p_stPosition = h_3dData->stLastEventGlobalPosition;
    return (h_3dData->ucUserEventFlags & ucMask);
}

void fn_v3dDataSetUserEventFlag( MS_tdxHandleTo3dData h_3dData,unsigned char _ucFlagIndex, BOOL _bSet, MTH3D_tdstVector *_p_stPosition )
{
    unsigned char ucMask = (unsigned char) (1 << _ucFlagIndex);
    if (_bSet)
        h_3dData->ucUserEventFlags |= ucMask;
    else
        h_3dData->ucUserEventFlags &= ~ucMask;
    if ( _p_stPosition )
        h_3dData->stLastEventGlobalPosition = *_p_stPosition;
}

/* 0x00418A20 */
void fn_vAllocArrayOfElts3d(MS_tdxHandleTo3dData h_3dData, unsigned short _wNumberOfElts3d)
{
	unsigned short wCurrentSize = fn_w3dDataGetSizeOfArrayOfElts3d (h_3dData);

	if(_wNumberOfElts3d > wCurrentSize)
	{
		if(fn_p_st3dDataGetCurrentFrame (h_3dData) -> p_stArrayOfElts3d)
		{
			TMP_M_Free (fn_p_st3dDataGetCurrentFrame (h_3dData) -> p_stArrayOfElts3d);
		}
		fn_p_st3dDataGetCurrentFrame (h_3dData) -> p_stArrayOfElts3d = (tdstElement3d*)TMP_M_p_Malloc (sizeof (tdstElement3d) * _wNumberOfElts3d);

		fn_v3dDataSetSizeOfArrayOfElts3d (h_3dData , _wNumberOfElts3d);
	}
}

/* 0x00418A70 */
void __cdecl fn_vFreeArrayOfElts3d(MS_tdxHandleTo3dData h_3dData)
{
	tdstElement3d* p_stElts3d = fn_p_st3dDataGetCurrentFrame (h_3dData) -> p_stArrayOfElts3d;

	if (p_stElts3d)
	{
		TMP_M_Free (p_stElts3d);
	}
	fn_p_st3dDataGetCurrentFrame (h_3dData) -> p_stArrayOfElts3d = NULL;
	fn_v3dDataSetSizeOfArrayOfElts3d (h_3dData , 0);
}
