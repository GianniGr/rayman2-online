#ifndef RAYMAN2_GAM_CINEINFO_H
#define RAYMAN2_GAM_CINEINFO_H

#include "MTH/MTH3D.h"
#include "MEC/DNMMth.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "GAM/GAMLst.h"

#include "SPO/HieHand.h"

typedef struct CAM_tdstCameraConstants_ {
    float xRayCameraSphereToGo1, xRayCameraSphereToGo2, xRayCameraSphereToSee1, xRayCameraSphereToSee2;
    float xBaseAngleComputePosNormal, xBaseAngleComputePosFailure;
    float xAverageForComputePos, xAverageForComputeLinearSpeed;
    float xMinLinearSpeedCamera, xMinLinearSpeedTgtPerso, xMinAngularSpeedTgtPerso;
    float xEpsilonDynTgtAngle, xEpsilonDynTgtFocalAngle, xEpsilonForEqualVectors;
    float xOffsetMinDistPerso, xDistanceForNoCut;
    short xNumRayCameraCanGo, xNumRayCameraCanSee;
    short xTickTestVisibility, xTickFindBetterPos, xTickFindBetterPosIfNoMove, xTickFailureCantSee;
    float xDynSpeed_LinearFactNorm, xDynSpeed_LinearMax, xDynSpeed_LinearMulPerso;
    float xDynSpeed_AngularFactNorm, xDynSpeed_AngularMax, xDynSpeed_AngularMulPerso;
    float xDynSpeed_TargetFactNorm, xDynSpeed_TargetMax, xDynSpeed_TargetMulPerso;
    float xBaseCutAngle, xCutAngleFactorPos, xCutAngleFactorTgt;
    short wFlags, wAlign;
} CAM_tdstCameraConstants;

extern CAM_tdstCameraConstants CAM_g_stCameraConstants;       /* 0x004FF660 */
extern CAM_tdstCameraConstants CAM_g_stCopyCameraConstants;   /* 0x004FF6E0 */

#define		CAM_C_xRayCameraSphereToGo1							(CAM_g_stCameraConstants.xRayCameraSphereToGo1)
#define		CAM_C_xRayCameraSphereToGo2							(CAM_g_stCameraConstants.xRayCameraSphereToGo2)
#define		CAM_C_xRayCameraSphereToSee1						(CAM_g_stCameraConstants.xRayCameraSphereToSee1)
#define		CAM_C_xRayCameraSphereToSee2						(CAM_g_stCameraConstants.xRayCameraSphereToSee2)

#define		CAM_C_xBaseAngleComputePosNormal					(CAM_g_stCameraConstants.xBaseAngleComputePosNormal)
#define		CAM_C_xBaseAngleComputePosFailure					(CAM_g_stCameraConstants.xBaseAngleComputePosFailure)
#define		CAM_C_xBaseCutAngle									(CAM_g_stCameraConstants.xBaseCutAngle)

#define		CAM_C_xAverageForComputePos							(CAM_g_stCameraConstants.xAverageForComputePos)
#define		CAM_C_xAverageForComputeLinearSpeed					(CAM_g_stCameraConstants.xAverageForComputeLinearSpeed)

#define		CAM_C_xMinLinearSpeedCamera							(CAM_g_stCameraConstants.xMinLinearSpeedCamera)
#define		CAM_C_xMinLinearSpeedTgtPerso 						(CAM_g_stCameraConstants.xMinLinearSpeedTgtPerso)
#define		CAM_C_xMinAngularSpeedTgtPerso 						(CAM_g_stCameraConstants.xMinAngularSpeedTgtPerso)

#define		CAM_C_xEpsilonDynTgtAngle							(CAM_g_stCameraConstants.xEpsilonDynTgtAngle)
#define		CAM_C_xEpsilonDynTgtFocalAngle						(CAM_g_stCameraConstants.xEpsilonDynTgtFocalAngle)
#define		CAM_C_xEpsilonForEqualVectors						(CAM_g_stCameraConstants.xEpsilonForEqualVectors)

#define		CAM_C_xMinDistPerso									(_p_stStruct->hCineinfoWork->xBoundDistMin)
#define		CAM_C_xMinDistPersoToComputePos						(MTH_M_xAdd(CAM_C_xMinDistPerso, CAM_g_stCameraConstants.xOffsetMinDistPerso))
#define		CAM_C_xDistanceForNoCut								(CAM_g_stCameraConstants.xDistanceForNoCut)

#define		CAM_C_xDynSpeed_LinearFactNorm						(CAM_g_stCameraConstants.xDynSpeed_LinearFactNorm)
#define		CAM_C_xDynSpeed_LinearMax							(CAM_g_stCameraConstants.xDynSpeed_LinearMax)
#define		CAM_C_xDynSpeed_LinearMulPerso						(CAM_g_stCameraConstants.xDynSpeed_LinearMulPerso)
#define		CAM_C_xDynSpeed_AngularFactNorm						(CAM_g_stCameraConstants.xDynSpeed_AngularFactNorm)
#define		CAM_C_xDynSpeed_AngularMax							(CAM_g_stCameraConstants.xDynSpeed_AngularMax)
#define		CAM_C_xDynSpeed_AngularMulPerso						(CAM_g_stCameraConstants.xDynSpeed_AngularMulPerso)
#define		CAM_C_xDynSpeed_TargetFactNorm						(CAM_g_stCameraConstants.xDynSpeed_TargetFactNorm)
#define		CAM_C_xDynSpeed_TargetMax							(CAM_g_stCameraConstants.xDynSpeed_TargetMax)
#define		CAM_C_xDynSpeed_TargetMulPerso						(CAM_g_stCameraConstants.xDynSpeed_TargetMulPerso)

#define		CAM_C_xNumRayCameraCanGo							(CAM_g_stCameraConstants.xNumRayCameraCanGo)
#define		CAM_C_xNumRayCameraCanSee							(CAM_g_stCameraConstants.xNumRayCameraCanSee)

#define		CAM_C_xTickTestVisibility							(CAM_g_stCameraConstants.xTickTestVisibility)
#define		CAM_C_xTickFindBetterPos							(CAM_g_stCameraConstants.xTickFindBetterPos)
#define		CAM_C_xTickFindBetterPosIfNoMove					(CAM_g_stCameraConstants.xTickFindBetterPosIfNoMove)
#define		CAM_C_xTickFailureCantSee    						(CAM_g_stCameraConstants.xTickFailureCantSee)

#define		CAM_C_xCutAngleFactorPos							(CAM_g_stCameraConstants.xCutAngleFactorPos)
#define		CAM_C_xCutAngleFactorTgt							(CAM_g_stCameraConstants.xCutAngleFactorTgt)

#define		CAM_C_xTickTimeTestVisibility						(MTH_M_xMul(MTH_M_xMul(MTH_M_xLongToReal(CAM_g_stCameraConstants.xTickTestVisibility),MTH_M_xConstFloatToReal(1000)),g_stEngineStructure.stEngineTimer.xFrameLength))
#define		CAM_C_xTickTimeFindBetterPos						(MTH_M_xMul(MTH_M_xMul(MTH_M_xLongToReal(CAM_g_stCameraConstants.xTickFindBetterPos),MTH_M_xConstFloatToReal(1000)),g_stEngineStructure.stEngineTimer.xFrameLength))
#define		CAM_C_xTickTimeFindBetterPosIfNoMove				(MTH_M_xMul(MTH_M_xMul(MTH_M_xLongToReal(CAM_g_stCameraConstants.xTickFindBetterPosIfNoMove),MTH_M_xConstFloatToReal(1000)),g_stEngineStructure.stEngineTimer.xFrameLength))
#define		CAM_C_xTickTimeFailureCantSee    					(MTH_M_xMul(MTH_M_xMul(MTH_M_xLongToReal(CAM_g_stCameraConstants.xTickFailureCantSee),MTH_M_xConstFloatToReal(1000)),g_stEngineStructure.stEngineTimer.xFrameLength))

#include "GAM/TYPECAM.H"

#define C_IAFlags_NoDynamicTarget                0x0001
#define C_IAFlags_NoAverageMoveTgtPerso          0x0002
#define C_IAFlags_NoParseCutAngle                0x0004
#define C_IAFlags_NoVisibility                   0x0008
#define C_IAFlags_NoVisibilityWithDynHie         0x0010
#define C_IAFlags_NoDynChangeTheta               0x0020
#define C_IAFlags_NoShiftUntilPosReached         0x0040
#define C_IAFlags_NoDynSpeed                     0x0080
#define C_IAFlags_User                           0x0FFF

#define C_IAFlags_TargetIsAlreadyComputed        0x1000
#define C_IAFlags_PositionIsAlreadyComputed      0x2000
#define C_IAFlags_RefAxisIsAlreadyComputed       0x4000
#define C_VolIAFlags_CurrentAlreadyCopiedInWork  0x01
#define C_VolIAFlags_InitJustCopiedInCurrent     0x02
#define C_VolIAFlags_CameraNotMove               0x04

#define C_PerIAFlags_ShowInfo                    0x01
#define C_PerIAFlags_VisibilityCopied            0x02
#define C_PerIAFlags_NoShift                     0x04
#define C_PerIAFlags_ConstraintMoveVisFailure    0x08
#define C_PerIAFlags_PosIsForced                 0x10

struct tdstInternalStructurCineinfo_
{
    MTH3D_tdstVector            stShiftTarget;
    MTH3D_tdstVector            stShiftPos;
    MTH_tdxReal                 xDistMin;
    MTH_tdxReal                 xDistMax;
    MTH_tdxReal                 xBoundDistMin;
    MTH_tdxReal                 xBoundDistMax;
    MTH_tdxReal                 xAngleAlpha;
    MTH_tdxReal                 xAngleShiftAlpha;
    MTH_tdxReal                 xAngleTheta;
    MTH_tdxReal                 xAngleShiftTheta;
    MTH_tdxReal                 xLinearSpeed;
    MTH_tdxReal                 xLinearIncreaseSpeed;
    MTH_tdxReal                 xLinearDecreaseSpeed;
    MTH_tdxReal                 xAngularSpeed;
    MTH_tdxReal                 xAngularIncreaseSpeed;
    MTH_tdxReal                 xAngularDecreaseSpeed;
    MTH_tdxReal                 xTargetSpeed;
    MTH_tdxReal                 xTargetIncreaseSpeed;
    MTH_tdxReal                 xTargetDecreaseSpeed;
    MTH_tdxReal                 xFocal;
    MTH_tdxReal                 xZMin;
    MTH_tdxReal                 xZMax;
    struct HIE_tdstSuperObject_ *hSuperObjectTargeted;
    struct HIE_tdstSuperObject_ *hSecondSuperObjectTargeted;
    unsigned short              uwDNMFlags;
    unsigned short              uwIAFlags;
    enum e_ucListViewport_      eTypeOfViewport;
    char                        cChannel;
    ACP_tdxBool                 bIsActive;
};

typedef struct tdstInternalStructurCineinfo_ *MS_tdxHandleToInternalCineinfo;

#define C_ucNbOfCheckedSpeeds 8
typedef struct tdstAveragePosition_
{
    MTH3D_tdstVector a_CheckedSpeed[C_ucNbOfCheckedSpeeds];
    MTH3D_tdstVector a_CheckedPos[C_ucNbOfCheckedSpeeds];
    MTH_tdxReal      a_CheckedTime[C_ucNbOfCheckedSpeeds];
} tdstAveragePosition;

typedef struct tdstSightAxisSystem_
{
    MTH3D_tdstVector SightAxis;
    MTH3D_tdstVector FirstComplementaryAxis;
    MTH3D_tdstVector SecondComplementaryAxis;
} tdstSightAxisSystem;

struct tdstCineinfo_
{
    struct tdstInternalStructurCineinfo_ *hInit;
    struct tdstInternalStructurCineinfo_ *hCurrent;
    struct tdstInternalStructurCineinfo_ *hVisibility;
    struct tdstInternalStructurCineinfo_ *hWork;

    MTH3D_tdstVector            stLastFailedOrigin;
    MTH3D_tdstVector            stLastFailedWanted;
    MTH3D_tdstVector            stForceTarget;
    MTH3D_tdstVector            stForcePosition;
    MTH3D_tdstVector            stForceRefAxisY;
    MTH3D_tdstVector            stForceRefAxisZ;
    MTH_tdxReal                 xApexRatio;
    MTH_tdxReal                 xLastDeltaCut;
    enum e_ucCameraStates_      eState;
    MTH_tdxReal                 xCounter1;
    MTH_tdxReal                 xCounter2;
    MTH_tdxReal                 xCounter3;
    MTH_tdxReal                 xCounter4;
    unsigned char               ucVolIAFlags;
    unsigned char               ucPerIAFlags;
    char                        cLastCutAngleSens;
    tdstAveragePosition         AveragePosition;
    tdstSightAxisSystem         stSightAxisSystem;
    ACP_tdxBool                 bCanDoBestPos;
};

typedef struct tdstCineinfo_ *MS_tdxHandleToCineinfo;

#define M_GetCineinfo(_p_stSuperObject_, _Name_)\
(\
	(MS_tdxHandleToInternalCineinfo)\
		(\
			(\
				M_GetMSHandle(_p_stSuperObject_,Cineinfo)\
			)\
			->h##_Name_\
		)\
)

void __cdecl CAM_fn_vInitCompleteCineinfo(MS_tdxHandleToCineinfo hCineinfo);       /* 0x00413DB0 */
void __cdecl CAM_fn_vUpdateTargetPosition(MS_tdxHandleToCineinfo hCineinfo);       /* 0x00413E30 */
void __cdecl CAM_fn_vSetCineinfoWorkFromCurrent(MS_tdxHandleToCineinfo hCineinfo); /* 0x004140A0 */
void __cdecl CAM_fn_vSetCineinfoCurrentFromVisibility(MS_tdxHandleToCineinfo hCineinfo); /* 0x00414100 */
void __cdecl CAM_fn_vSetCineinfoWorkFromVisibility(MS_tdxHandleToCineinfo hCineinfo);    /* 0x00414120 */
#include "GAM/InitEnum.h"
struct tdstEngineObject_;

extern unsigned long						CAM_fn_ulCineinfoSizeOf( void );
extern unsigned long						CAM_fn_ulCineinfoInternalSizeOf( void );
extern void								CAM_fn_vCineinfoAlloc(struct tdstEngineObject_ *_p_stObject);
extern MS_tdxHandleToCineinfo			CAM_fn_hCineinfoRealAlloc( void );
extern MS_tdxHandleToInternalCineinfo	CAM_fn_hCineinfoInternalRealAlloc( void );
extern void								CAM_fn_vCineinfoFree(struct tdstEngineObject_ *_p_stObject);
extern void								CAM_fn_vCineinfoInit(struct tdstEngineObject_ *_p_stObject,enum tdeObjectTreeInit_ _eObjectInit);
extern void								CAM_fn_vCineinfoDesinit(struct tdstEngineObject_ *_p_stObject,enum tdeObjectTreeInit_ _eObjectInit);
extern void								CAM_fn_vCineinfoCopyClone(struct tdstEngineObject_ *_p_stObjectDest,struct tdstEngineObject_ *_p_stObjectSrc);
extern void							CAM_fn_vSetCineinfoVisibilityFromCurrent(MS_tdxHandleToCineinfo _hCineinfo);
/* 0x00414260 */
extern void                              fn_vGetPersoSightAxisSystem(MS_tdxHandleToCineinfo _hCineinfo,MTH3D_tdstVector *_p_stSightAxis,MTH3D_tdstVector *_p_stFirstComplementaryAxis,MTH3D_tdstVector *_p_stSecondComplementaryAxis);
void __cdecl CAM_fn_vRemindSpeed(MS_tdxHandleToCineinfo hCineinfo, MTH_tdstMove *p_Speed); /* 0x00414370 */
void __cdecl CAM_fn_vRemindPos  (MS_tdxHandleToCineinfo hCineinfo, MTH_tdstMove *p_Pos);   /* 0x004143B0 */
void __cdecl CAM_fn_vRemindTime (MS_tdxHandleToCineinfo hCineinfo, MTH_tdxReal _dt);       /* 0x004143F0 */

/* 0x00414420 */
extern void CAM_fn_vAverageSpeed     (MS_tdxHandleToCineinfo _hCineinfo,MTH_tdxReal xTimeWindow,MTH3D_tdstVector *p_result);

/* 0x00414550 */
void __cdecl CAM_fn_vAveragePosition(MS_tdxHandleToCineinfo _hCineinfo, MTH_tdxReal xTimeWindow,
                                     MTH3D_tdstVector *p_result);                             /* 0x00414550 */

void __cdecl CAM_fn_vSetCineinfoCurrentFromInit(MS_tdxHandleToCineinfo hCineinfo);            /* 0x00414080 */
void __cdecl fn_vCineinfoSetSightAxis(MS_tdxHandleToCineinfo hCineinfo, MTH3D_tdstVector *p_stVector);              /* 0x004141B0 */
void __cdecl fn_vCineinfoSetFirstComplementaryAxis(MS_tdxHandleToCineinfo hCineinfo, MTH3D_tdstVector *p_stVector); /* 0x004141F0 */
void __cdecl fn_vCineinfoSetSecondComplementaryAxis(MS_tdxHandleToCineinfo hCineinfo, MTH3D_tdstVector *p_stVector);/* 0x00414230 */

/* 0x00414070 */
char __cdecl CAM_fn_cCineInfoGetChannel(MS_tdxHandleToInternalCineinfo _hIntCineinfo);

HIE_tdxHandleToSuperObject __cdecl CAM_fn_hCineInfoGetSuperObjectTargeted(
    MS_tdxHandleToInternalCineinfo _hIntCineinfo);                                         /* 0x00414060 */

#endif
