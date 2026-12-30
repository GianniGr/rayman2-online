#ifndef RAYMAN2_AI_CAM_BASE_H
#define RAYMAN2_AI_CAM_BASE_H

#include "MTH/MTH3D.h"
#include "SPO.h"
#include "MEC.h"
#include "GAM/Actions/cineinfo.h"

extern char cJustBetterPos;

typedef struct CAM_tdstComputedPosition_
{
    MTH3D_tdstVector    stTarget;
    MTH3D_tdstVector    stMovePos;
    MTH3D_tdstVector    stRefAxisZ;
    MTH_tdxReal         xLinearSpeed;
    MTH_tdxReal         xAngularSpeed;
    MTH_tdxReal         xTargetSpeed;
} CAM_tdstComputedPosition;

typedef struct CAM_tdstUpdateCamera_
{
    DNM_tdstReport                  *p_stReport;
    DNM_tdstDynamics                *p_stDynamics;

    MS_tdxHandleToCineinfo           hCineinfo;
    MS_tdxHandleToInternalCineinfo   hCineinfoWork;
    MS_tdxHandleToInternalCineinfo   hCineinfoCurrent;
    MS_tdxHandleToInternalCineinfo   hCineinfoInit;
    MS_tdxHandleToInternalCineinfo   hCineinfoVisibility;

    HIE_tdstSuperObject             *hSuperObjCamera;

    MTH3D_tdstVector                 stCurrentCameraPos;
    MTH3D_tdstVector                 stWantedCameraPos;
    MTH3D_tdstVector                 stRealWantedCameraPos;

    MTH3D_tdstVector                 stTargetedPersoRealPos;
    MTH3D_tdstVector                 stTargetedPersoPos;
    MTH3D_tdstVector                 stSecondTargetedPersoRealPos;
    MTH3D_tdstVector                 stSecondTargetedPersoPos;

    char                             cHasCutAlpha;
    MTH_tdxReal                      xAngleAlphaCut;
    MTH_tdxReal                      xAngleDeltaAlphaCut;

    char                             cTgtPersoIsMovingAbsolute;
    MTH3D_tdstVector                 stTgtPersoMoveAbsolute;
    char                             cTgtPersoIsMovingRelative;
    MTH3D_tdstVector                 stTgtPersoMoveRelative;

    CAM_tdstComputedPosition         stCptPos;
} CAM_tdstUpdateCamera;

#define CONSTANT_CUT_COL		(CAM_g_stCameraConstants.wFlags & 0x0001)
#define CONSTANT_RESETTEMP		(CAM_g_stCameraConstants.wFlags & 0x0002)
#define CONSTANT_FORCEBESTPOS	(CAM_g_stCameraConstants.wFlags & 0x0004)
#define CONSTANT_NOVISPROJ		(CAM_g_stCameraConstants.wFlags & 0x0008)
#define CONSTANT_NORMALIFJOIN	(CAM_g_stCameraConstants.wFlags & 0x0010)
#define CONSTANT_NOBETTERPOS	(CAM_g_stCameraConstants.wFlags & 0x0020)
#define CONSTANT_NODISTVIS		(CAM_g_stCameraConstants.wFlags & 0x0040)

/* 0x00483BE0 */
extern void			CAM_fn_vComputeRefAxis(CAM_tdstUpdateCamera *, MTH3D_tdstVector *);

void CAM_fn_vComputeTarget(CAM_tdstUpdateCamera *_p_stStruct);   /* 0x004840A0 */
/* 0x00484540 */
extern void			CAM_fn_vComputeRealWantedPos(CAM_tdstUpdateCamera *);

extern void			CAM_fn_vComputeMovePos(CAM_tdstUpdateCamera *);
extern void			CAM_fn_vComputeMovePosWithDynTheta(CAM_tdstUpdateCamera *);

extern void			CAM_fn_vUpdateGeneralCamera(CAM_tdstUpdateCamera *);
void CAM_fn_vComputeReferencePoint(CAM_tdstUpdateCamera *_p_stStruct);   /* 0x00483F90 */

#include "MEC/dnmcame.h"

#endif
