#include "GAM.h"
#include "GAM/Actions/cineinfo.h"
#include "GAM/ToolCam.h"
#include "SPO.h"
#include "POS.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH_fx19.h"
#include "ERM/CpaError.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"
#include "GAM/InitEnum.h"
#include "GAM/ZeMem.h"

extern HIE_tdxHandleToSuperObject	g_hOldTargetedPerso;

CAM_tdstCameraConstants CAM_g_stCameraConstants;       /* 0x004FF660 */
CAM_tdstCameraConstants CAM_g_stCopyCameraConstants;   /* 0x004FF6E0 */

void CAM_fn_vLoadCameraConstants(void)
{
	CAM_g_stCameraConstants.xRayCameraSphereToGo1 = MTH_M_xConstFloatToReal(0.35f);
	CAM_g_stCameraConstants.xRayCameraSphereToGo2 = MTH_M_xConstFloatToReal(0.35f);
	CAM_g_stCameraConstants.xRayCameraSphereToSee1 = MTH_M_xConstFloatToReal(0.10f);
	CAM_g_stCameraConstants.xRayCameraSphereToSee2 = MTH_M_xConstFloatToReal(0.10f);

	CAM_g_stCameraConstants.xBaseAngleComputePosNormal = MTH_C_PiBy4;
	CAM_g_stCameraConstants.xBaseAngleComputePosFailure = MTH_C_PiBy4;
	CAM_g_stCameraConstants.xBaseCutAngle = MTH_C_PiBy8;

	CAM_g_stCameraConstants.xAverageForComputePos = MTH_M_xConstFloatToReal(0.40f);
	CAM_g_stCameraConstants.xAverageForComputeLinearSpeed = MTH_M_xConstFloatToReal(0.40f);

	CAM_g_stCameraConstants.xMinLinearSpeedCamera = MTH_M_xConstFloatToReal(0.005f);
	CAM_g_stCameraConstants.xMinLinearSpeedTgtPerso = MTH_M_xConstFloatToReal(0.01f);
	CAM_g_stCameraConstants.xMinAngularSpeedTgtPerso = MTH_M_xConstFloatToReal(0.01f);

	CAM_g_stCameraConstants.xEpsilonDynTgtAngle = MTH_C_PiBy4;
	CAM_g_stCameraConstants.xEpsilonDynTgtFocalAngle = MTH_C_PiBy16;
	CAM_g_stCameraConstants.xEpsilonForEqualVectors = MTH_M_xConstFloatToReal(0.5f);

	CAM_g_stCameraConstants.xOffsetMinDistPerso = MTH_M_xConstFloatToReal(0.05f);
	CAM_g_stCameraConstants.xDistanceForNoCut = MTH_C_5;

	CAM_g_stCameraConstants.xNumRayCameraCanGo = 3;
	CAM_g_stCameraConstants.xNumRayCameraCanSee = 1;

	CAM_g_stCameraConstants.xTickTestVisibility = 4;
	CAM_g_stCameraConstants.xTickFindBetterPos = 20;
	CAM_g_stCameraConstants.xTickFindBetterPosIfNoMove = 60;
	CAM_g_stCameraConstants.xTickFailureCantSee = 60;

	CAM_g_stCameraConstants.xDynSpeed_LinearFactNorm = MTH_C_3;
	CAM_g_stCameraConstants.xDynSpeed_LinearMax = MTH_M_xLongToReal(10);
	CAM_g_stCameraConstants.xDynSpeed_LinearMulPerso = MTH_M_xConstFloatToReal(1.5f);
	CAM_g_stCameraConstants.xDynSpeed_AngularFactNorm = MTH_C_3;
	CAM_g_stCameraConstants.xDynSpeed_AngularMax = MTH_C_3;
	CAM_g_stCameraConstants.xDynSpeed_AngularMulPerso = MTH_C_ZERO;
	CAM_g_stCameraConstants.xDynSpeed_TargetFactNorm = MTH_C_4;
	CAM_g_stCameraConstants.xDynSpeed_TargetMax = MTH_M_xLongToReal(10);
	CAM_g_stCameraConstants.xDynSpeed_TargetMulPerso = MTH_C_ONE;

	CAM_g_stCameraConstants.xCutAngleFactorPos = MTH_C_ONE;
	CAM_g_stCameraConstants.xCutAngleFactorTgt = MTH_C_ONE;

	CAM_g_stCameraConstants.wFlags = 0;
}

unsigned long CAM_fn_ulCineinfoSizeOf( void )
{
	return(sizeof(struct tdstCineinfo_));
}

unsigned long CAM_fn_ulCineinfoInternalSizeOf( void )
{
	return(sizeof(struct tdstInternalStructurCineinfo_));
}

void CAM_fn_vCineinfoAlloc(struct tdstEngineObject_ *_p_stObject)
{
	if (_p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (_p_stObject->h_Cineinfo!=NULL)
		M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

	 _p_stObject->h_Cineinfo = CAM_fn_hCineinfoRealAlloc();
	 _p_stObject->h_Cineinfo->hInit = CAM_fn_hCineinfoInternalRealAlloc();
	 _p_stObject->h_Cineinfo->hCurrent = CAM_fn_hCineinfoInternalRealAlloc();
	 _p_stObject->h_Cineinfo->hVisibility = CAM_fn_hCineinfoInternalRealAlloc();
	 _p_stObject->h_Cineinfo->hWork = CAM_fn_hCineinfoInternalRealAlloc();

	MTH3D_M_vNullVector(&_p_stObject->h_Cineinfo->hInit->stShiftTarget);
	MTH3D_M_vNullVector(&_p_stObject->h_Cineinfo->hInit->stShiftPos);

	_p_stObject->h_Cineinfo->hInit->xDistMin = MTH_M_xConstFloatToReal(6.0f);
	_p_stObject->h_Cineinfo->hInit->xDistMax = MTH_M_xConstFloatToReal(6.0f);
	_p_stObject->h_Cineinfo->hInit->xBoundDistMin = MTH_M_xConstFloatToReal(2.0f);
	_p_stObject->h_Cineinfo->hInit->xBoundDistMax = MTH_M_xConstFloatToReal(10.0f);

	_p_stObject->h_Cineinfo->hInit->xAngleAlpha = MTH_C_ZERO;
	_p_stObject->h_Cineinfo->hInit->xAngleShiftAlpha = MTH_C_ZERO;
	_p_stObject->h_Cineinfo->hInit->xAngleTheta = MTH_C_ZERO;
	_p_stObject->h_Cineinfo->hInit->xAngleShiftTheta = MTH_C_ZERO;

	_p_stObject->h_Cineinfo->hInit->xLinearSpeed = MTH_M_xConstFloatToReal(200.0f);
	_p_stObject->h_Cineinfo->hInit->xLinearIncreaseSpeed = MTH_M_xConstFloatToReal(1.0f);
	_p_stObject->h_Cineinfo->hInit->xLinearDecreaseSpeed = MTH_C_ZERO;

	_p_stObject->h_Cineinfo->hInit->xAngularSpeed = MTH_M_xConstFloatToReal(3.14f);
	_p_stObject->h_Cineinfo->hInit->xAngularIncreaseSpeed = MTH_M_xConstFloatToReal(1.0f);
	_p_stObject->h_Cineinfo->hInit->xAngularDecreaseSpeed = MTH_C_ZERO;

	_p_stObject->h_Cineinfo->hInit->xTargetSpeed = MTH_M_xConstFloatToReal(200.0f);
	_p_stObject->h_Cineinfo->hInit->xTargetIncreaseSpeed = MTH_M_xConstFloatToReal(1.0f);
	_p_stObject->h_Cineinfo->hInit->xTargetDecreaseSpeed = MTH_C_ZERO;

	_p_stObject->h_Cineinfo->hInit->xFocal = MTH_M_xConstFloatToReal(1.5f);

	_p_stObject->h_Cineinfo->hInit->xZMin = MTH_C_InfinitMinus;
	_p_stObject->h_Cineinfo->hInit->xZMax = MTH_C_InfinitPlus;

	_p_stObject->h_Cineinfo->hInit->hSuperObjectTargeted = NULL;
	_p_stObject->h_Cineinfo->hInit->hSecondSuperObjectTargeted = NULL;

	_p_stObject->h_Cineinfo->hInit->uwDNMFlags = 0;
	_p_stObject->h_Cineinfo->hInit->uwIAFlags = 0;

	_p_stObject->h_Cineinfo->hInit->eTypeOfViewport = CAM_e_NoViewport;
	_p_stObject->h_Cineinfo->hInit->cChannel = -1;
	_p_stObject->h_Cineinfo->hInit->bIsActive = FALSE;
}

MS_tdxHandleToCineinfo CAM_fn_hCineinfoRealAlloc( void )
{
	MS_tdxHandleToCineinfo hCineinfo;
	hCineinfo = (MS_tdxHandleToCineinfo) M_p_GameMallocInHLM(CAM_fn_ulCineinfoSizeOf());
	return(hCineinfo);
}

MS_tdxHandleToInternalCineinfo CAM_fn_hCineinfoInternalRealAlloc()
{
	MS_tdxHandleToInternalCineinfo hCineinfoInternal;
	hCineinfoInternal = (MS_tdxHandleToInternalCineinfo) M_p_GameMallocInHLM (CAM_fn_ulCineinfoInternalSizeOf());
	return(hCineinfoInternal);
}

void CAM_fn_vCineinfoFree(struct tdstEngineObject_ *_p_stObject)
{
	if (_p_stObject == NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (_p_stObject->h_Cineinfo == NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	if (_p_stObject->h_Cineinfo->hInit == NULL)
		M_GameFatalError(E_uwGameMiniStructNull);
	M_GameFreeInHLM(_p_stObject->h_Cineinfo->hInit);

	if (_p_stObject->h_Cineinfo->hCurrent == NULL)
		M_GameFatalError(E_uwGameMiniStructNull);
	M_GameFreeInHLM(_p_stObject->h_Cineinfo->hCurrent);

	if (_p_stObject->h_Cineinfo->hVisibility == NULL)
		M_GameFatalError(E_uwGameMiniStructNull);
	M_GameFreeInHLM(_p_stObject->h_Cineinfo->hVisibility);

	if (_p_stObject->h_Cineinfo->hWork == NULL)
		M_GameFatalError(E_uwGameMiniStructNull);
	M_GameFreeInHLM(_p_stObject->h_Cineinfo->hWork);

	M_GameFreeInHLM(_p_stObject->h_Cineinfo);
}

/* 0x00413DB0 */
void __cdecl CAM_fn_vInitCompleteCineinfo(MS_tdxHandleToCineinfo _hCineinfo)
{

    MTH3D_M_vNullVector(&_hCineinfo->stLastFailedOrigin);
    MTH3D_M_vNullVector(&_hCineinfo->stLastFailedWanted);

    MTH3D_M_vNullVector(&_hCineinfo->stForceTarget);
    MTH3D_M_vNullVector(&_hCineinfo->stForcePosition);
    MTH3D_M_vNullVector(&_hCineinfo->stForceRefAxisY);
    MTH3D_M_vNullVector(&_hCineinfo->stForceRefAxisZ);

    _hCineinfo->xApexRatio = MTH_C_ZERO;
    _hCineinfo->xLastDeltaCut = MTH_C_ZERO;

    _hCineinfo->eState = CAM_e_State_GoToOptimal;

    _hCineinfo->xCounter1 = MTH_C_ZERO;
    _hCineinfo->xCounter2 = MTH_C_ZERO;
    _hCineinfo->xCounter3 = MTH_C_ZERO;
    _hCineinfo->xCounter4 = MTH_C_ZERO;

    _hCineinfo->ucVolIAFlags = 0;
    _hCineinfo->ucPerIAFlags = 0;

    _hCineinfo->cLastCutAngleSens = 0;

    _hCineinfo->bCanDoBestPos = TRUE;

    CAM_fn_vUpdateTargetPosition(_hCineinfo);
    g_hOldTargetedPerso = NULL;

    CAM_fn_vSetCineinfoCurrentFromInit(_hCineinfo);
}

/* 0x00413E30 */
void __cdecl CAM_fn_vUpdateTargetPosition(MS_tdxHandleToCineinfo _hCineinfo)
{
    HIE_tdxHandleToSuperObject hSuperObj;
    MTH3D_tdstVector Axis;

    hSuperObj = _hCineinfo->hWork->hSuperObjectTargeted;
    if (hSuperObj != NULL)
    {

        memset( _hCineinfo->AveragePosition.a_CheckedSpeed , 0 , C_ucNbOfCheckedSpeeds * sizeof(MTH3D_tdstVector) );
        memset( _hCineinfo->AveragePosition.a_CheckedPos   , 0 , C_ucNbOfCheckedSpeeds * sizeof(MTH3D_tdstVector) );
        memset( _hCineinfo->AveragePosition.a_CheckedTime  , 0 , C_ucNbOfCheckedSpeeds * sizeof(MTH_tdxReal) );

        MTH3D_M_vSetVectorElements( &Axis, MTH_C_ZERO, MTH_C_MinusONE, MTH_C_ZERO);
        fn_vCineinfoSetSightAxis(_hCineinfo,&Axis);
        MTH3D_M_vSetVectorElements( &Axis, MTH_C_MinusONE, MTH_C_ZERO, MTH_C_ZERO);
        fn_vCineinfoSetFirstComplementaryAxis(_hCineinfo,&Axis);
        MTH3D_M_vSetVectorElements( &Axis, MTH_C_ZERO,MTH_C_ZERO,MTH_C_MinusONE);
        fn_vCineinfoSetSecondComplementaryAxis(_hCineinfo,&Axis);
    }
}

void CAM_fn_vSetCameraInList(HIE_tdxHandleToSuperObject _hSupObjectCamera);

void CAM_fn_vCineinfoInit(struct tdstEngineObject_ *_p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
	MS_tdxHandleToCineinfo	hCineinfo;
	HIE_tdxHandleToSuperObject	hTarget;
	HIE_tdxHandleToSuperObject	hSupObjectCamera;

	if (_p_stObject == NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	hCineinfo = _p_stObject->h_Cineinfo;

	if (_p_stObject->h_Cineinfo == NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	switch(eObjectInit)
	{
		case OTI_AlwaysCreated:
		case OTI_PlayerDead:
		case OTI_ReinitTheMap:

		case OTI_LoadSavedGame:

			/* 0x00500578 */
			hTarget = g_stEngineStructure.g_hMainActor;
			hCineinfo->hInit->hSuperObjectTargeted = hTarget;
			CAM_fn_vInitCompleteCineinfo(hCineinfo);
			break;

		case OTI_WhenGameStart:
			break;

		case OTI_MapLoaded:

		    hSupObjectCamera = M_GetSuperObject(_p_stObject);
		 	if (hSupObjectCamera==NULL)
			   M_GameFatalError(E_uwGameCineInfoSuperObjectNull);

	 		CAM_fn_vSetCameraInList(hSupObjectCamera);

			hTarget = g_stEngineStructure.g_hMainActor;
			hCineinfo->hInit->hSuperObjectTargeted = hTarget;
			CAM_fn_vInitCompleteCineinfo(hCineinfo);
			break;
	}
}

void CAM_fn_vCineinfoDesinit(struct tdstEngineObject_ *_p_stObject, enum tdeObjectTreeInit_ _eObjectInit)
{
	if (_p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);
	if (_p_stObject->h_Cineinfo==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);
}

/* 0x00414040 */
void __cdecl CAM_fn_vCineinfoCopyClone(struct tdstEngineObject_ *_p_stObjectDest, struct tdstEngineObject_ *_p_stObjectSrc)
{
    memcpy(_p_stObjectDest->h_Cineinfo->hInit,
           _p_stObjectSrc->h_Cineinfo->hInit,
           sizeof(struct tdstInternalStructurCineinfo_));
}

/* 0x00414060 */
HIE_tdxHandleToSuperObject __cdecl CAM_fn_hCineInfoGetSuperObjectTargeted(
    MS_tdxHandleToInternalCineinfo _hIntCineinfo)
{
	return(_hIntCineinfo->hSuperObjectTargeted);
}

/* 0x00414070 */
char __cdecl CAM_fn_cCineInfoGetChannel(MS_tdxHandleToInternalCineinfo _hIntCineinfo)
{
	return (_hIntCineinfo -> cChannel);
}

#define CAM_memcpy memcpy

/* 0x00414080 */
void CAM_fn_vSetCineinfoCurrentFromInit(MS_tdxHandleToCineinfo _hCineinfo)
{
	CAM_memcpy(_hCineinfo->hCurrent, _hCineinfo->hInit, sizeof(struct tdstInternalStructurCineinfo_));
	_hCineinfo->ucVolIAFlags |= C_VolIAFlags_InitJustCopiedInCurrent;
}

/* 0x004140A0 */
void CAM_fn_vSetCineinfoWorkFromCurrent(MS_tdxHandleToCineinfo _hCineinfo)
{
	if (!(_hCineinfo->ucVolIAFlags & C_VolIAFlags_CurrentAlreadyCopiedInWork))
	{
		_hCineinfo->ucVolIAFlags |= C_VolIAFlags_CurrentAlreadyCopiedInWork;
		CAM_memcpy(_hCineinfo->hWork, _hCineinfo->hCurrent, sizeof(struct tdstInternalStructurCineinfo_));
	}
}

void CAM_fn_vSetCineinfoVisibilityFromCurrent(MS_tdxHandleToCineinfo _hCineinfo)
{
	if(!(_hCineinfo->ucPerIAFlags & C_PerIAFlags_VisibilityCopied))
	{
		CAM_memcpy(_hCineinfo->hVisibility, _hCineinfo->hCurrent, sizeof(struct tdstInternalStructurCineinfo_));
		_hCineinfo->ucPerIAFlags |= C_PerIAFlags_VisibilityCopied;
	}
}

/* 0x00414100 */
void CAM_fn_vSetCineinfoCurrentFromVisibility(MS_tdxHandleToCineinfo _hCineinfo)
{
	CAM_memcpy(_hCineinfo->hCurrent, _hCineinfo->hVisibility, sizeof(struct tdstInternalStructurCineinfo_));
	_hCineinfo->ucPerIAFlags &= ~C_PerIAFlags_VisibilityCopied;
}

/* 0x00414120 */
void CAM_fn_vSetCineinfoWorkFromVisibility(MS_tdxHandleToCineinfo _hCineinfo)
{
	CAM_memcpy(_hCineinfo->hWork, _hCineinfo->hVisibility, sizeof(struct tdstInternalStructurCineinfo_));
}

void CAM_fn_vSetCameraInList(HIE_tdxHandleToSuperObject _hSupObjectCamera)
{
	tdstNodeCamera	*p_stTempNodeCamera;

	p_stTempNodeCamera=(tdstNodeCamera *)M_p_GameMallocInHLM(sizeof(tdstNodeCamera));
	p_stTempNodeCamera->p_stSuperObjectCamera = _hSupObjectCamera;
	LST2_M_DynamicInitElement(p_stTempNodeCamera);
	LST2_M_DynamicAddTail(&g_stEngineStructure.hCameraList,p_stTempNodeCamera);
}

MTH3D_tdstVector *fn_p_CineinfoGetSightAxis(MS_tdxHandleToCineinfo _hCineinfo)
{
	return (&(_hCineinfo->stSightAxisSystem.SightAxis));
}

/* 0x004141B0 */
void fn_vCineinfoSetSightAxis(MS_tdxHandleToCineinfo _hCineinfo,MTH3D_tdstVector *p_stVector)
{
	MTH3D_M_vCopyVector(&(_hCineinfo->stSightAxisSystem.SightAxis), p_stVector);
}

MTH3D_tdstVector *fn_p_CineinfoGetFirstComplementaryAxis(MS_tdxHandleToCineinfo _hCineinfo)
{
	return (&(_hCineinfo->stSightAxisSystem.FirstComplementaryAxis));
}

/* 0x004141F0 */
void fn_vCineinfoSetFirstComplementaryAxis(MS_tdxHandleToCineinfo _hCineinfo,MTH3D_tdstVector *p_stVector)
{
	MTH3D_M_vCopyVector(&(_hCineinfo->stSightAxisSystem.FirstComplementaryAxis), p_stVector);
}

MTH3D_tdstVector *fn_p_CineinfoGetSecondComplementaryAxis(MS_tdxHandleToCineinfo _hCineinfo)
{
	return (&(_hCineinfo->stSightAxisSystem.SecondComplementaryAxis));
}

/* 0x00414230 */
void fn_vCineinfoSetSecondComplementaryAxis(MS_tdxHandleToCineinfo _hCineinfo,MTH3D_tdstVector *p_stVector)
{
	MTH3D_M_vCopyVector(&(_hCineinfo->stSightAxisSystem.SecondComplementaryAxis), p_stVector);
}

void fn_vGetPersoSightAxisSystem
(
	MS_tdxHandleToCineinfo		_hCineinfo,
	MTH3D_tdstVector			*_p_stSightAxis,
	MTH3D_tdstVector			*_p_stFirstComplementaryAxis,
	MTH3D_tdstVector			*_p_stSecondComplementaryAxis
)
{
	MTH3D_M_vCopyVector(_p_stSightAxis , fn_p_CineinfoGetSightAxis(_hCineinfo));
	MTH3D_M_vCopyVector(_p_stFirstComplementaryAxis , fn_p_CineinfoGetFirstComplementaryAxis(_hCineinfo));
	MTH3D_M_vCopyVector(_p_stSecondComplementaryAxis , fn_p_CineinfoGetSecondComplementaryAxis(_hCineinfo));
}

void fn_vInitAveragePositionDatasIfNecessary(MS_tdxHandleToCineinfo	_hCineinfo)
{
	unsigned long			ulIndex;
	MTH_tdxReal             xBaseTime;
	MTH3D_tdstVector        *p_stVectorPos;

	for ( ulIndex = 0; ulIndex < C_ucNbOfCheckedSpeeds; ulIndex ++ )
		if(_hCineinfo ->AveragePosition.a_CheckedTime[ulIndex])
			break;

	if(ulIndex < C_ucNbOfCheckedSpeeds)
		return;

	p_stVectorPos = POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(_hCineinfo->hWork->hSuperObjectTargeted));
	xBaseTime     = MTH_M_xConstFloatToReal(0.03f);

	for ( ulIndex = 0; ulIndex < C_ucNbOfCheckedSpeeds; ulIndex ++ )
	{
		_hCineinfo->AveragePosition.a_CheckedTime[ulIndex] = xBaseTime;
		MTH3D_M_vNullVector(&(_hCineinfo ->AveragePosition.a_CheckedSpeed[ulIndex]));
		MTH3D_M_vCopyVector(&(_hCineinfo ->AveragePosition.a_CheckedPos[ulIndex]),p_stVectorPos);
	}
}

/* 0x00414370 */
void CAM_fn_vRemindSpeed(MS_tdxHandleToCineinfo	_hCineinfo,MTH_tdstMove *_p_Speed)
{

    /* FIX(BUGS.md#9) */
    /* shift down by one element: source and destination overlap */
    memmove (_hCineinfo->AveragePosition.a_CheckedSpeed, &_hCineinfo -> AveragePosition.a_CheckedSpeed[1], (C_ucNbOfCheckedSpeeds - 1) * sizeof (MTH3D_tdstVector) );

    MTH3D_M_vCopyVector (&_hCineinfo->AveragePosition.a_CheckedSpeed[C_ucNbOfCheckedSpeeds - 1], MTH_M_p_stMoveGetLinear(_p_Speed));
}

/* 0x004143B0 */
void CAM_fn_vRemindPos(MS_tdxHandleToCineinfo _hCineinfo,MTH_tdstMove *_p_Pos)
{

    /* FIX(BUGS.md#9) */
    /* shift down by one element: source and destination overlap */
    memmove (_hCineinfo->AveragePosition.a_CheckedPos, &_hCineinfo->AveragePosition.a_CheckedPos[1], (C_ucNbOfCheckedSpeeds - 1) * sizeof (MTH3D_tdstVector) );

    MTH3D_M_vCopyVector (&_hCineinfo->AveragePosition.a_CheckedPos[C_ucNbOfCheckedSpeeds - 1], MTH_M_p_stMoveGetLinear (_p_Pos));
}

/* 0x004143F0 */
void CAM_fn_vRemindTime(MS_tdxHandleToCineinfo _hCineinfo,MTH_tdxReal _dt)
{

    /* FIX(BUGS.md#9) */
    /* shift down by one element: source and destination overlap */
    memmove (_hCineinfo->AveragePosition.a_CheckedTime, &_hCineinfo->AveragePosition.a_CheckedTime[1] , (C_ucNbOfCheckedSpeeds - 1) * sizeof (MTH_tdxReal));

    _hCineinfo->AveragePosition.a_CheckedTime[C_ucNbOfCheckedSpeeds - 1] = _dt;
}

void CAM_fn_vAverageSpeed(MS_tdxHandleToCineinfo _hCineinfo,MTH_tdxReal xTimeWindow,MTH3D_tdstVector *p_result)
{
	MTH_tdxReal				xCurrentTime,tmpTime;
	unsigned long			ulIndex;
	MTH3D_tdstVector		*p_stTmp;

	fn_vInitAveragePositionDatasIfNecessary(_hCineinfo);

	xCurrentTime = 0;
	MTH3D_M_vNullVector(p_result);

	for ( ulIndex = 0; ulIndex < C_ucNbOfCheckedSpeeds; ulIndex ++ )
	{
		tmpTime = _hCineinfo ->AveragePosition.a_CheckedTime[ulIndex];

		p_stTmp = &(_hCineinfo ->AveragePosition.a_CheckedSpeed[ulIndex]);

		if(tmpTime && !MTH3D_M_bIsNullVector(p_stTmp))
		{
			xCurrentTime += tmpTime;
			MTH3D_M_vMulAddVector( p_result, tmpTime , p_stTmp , p_result );

			if(xCurrentTime >= xTimeWindow)
				break;
		}
	}
	if ( xCurrentTime )
		MTH3D_M_vDivScalarVector( p_result , p_result , xCurrentTime);
}

void CAM_fn_vAveragePosition(MS_tdxHandleToCineinfo _hCineinfo,MTH_tdxReal xTimeWindow,MTH3D_tdstVector *p_result)
{
	MTH_tdxReal				xCurrentTime,tmpTime;
	unsigned long			ulIndex;
	MTH3D_tdstVector		*p_stTmp;

	fn_vInitAveragePositionDatasIfNecessary(_hCineinfo);

	xCurrentTime = 0;
    MTH3D_M_vNullVector(p_result);

	for ( ulIndex = 0; ulIndex < C_ucNbOfCheckedSpeeds; ulIndex ++ )
	{
		tmpTime = _hCineinfo ->AveragePosition.a_CheckedTime[ulIndex];
			p_stTmp = &(_hCineinfo ->AveragePosition.a_CheckedPos[ulIndex]);

			if(tmpTime && !MTH3D_M_bIsNullVector(p_stTmp))
			{
				xCurrentTime += tmpTime;

				MTH3D_M_vMulAddVector( p_result, tmpTime , p_stTmp , p_result );

				if(xCurrentTime >= xTimeWindow)
					break;
			}
	}
	if(xCurrentTime)
        MTH3D_M_vDivScalarVector( p_result, p_result, xCurrentTime);
}

#include "acp_base.h"
#ifdef ACP_PC_RETAIL_LAYOUT
typedef char CAM_ct_assert_constants_size[(sizeof(CAM_tdstCameraConstants) == 0x80) ? 1 : -1];
#endif
