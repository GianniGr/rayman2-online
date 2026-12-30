#ifndef RAYMAN2_MEC_DNMCAME_H
#define RAYMAN2_MEC_DNMCAME_H

#include "MTH/MTH3D.h"
#include "SPO/HieHand.h"

#define	DNM_CAM_C_NoLinearParsing				0x0001
#define DNM_CAM_C_NoLinearInertia				0x0002
#define DNM_CAM_C_NoAngularParsing				0x0004
#define DNM_CAM_C_NoAngularInertia				0x0008
#define DNM_CAM_C_NoTargetParsing				0x0010
#define DNM_CAM_C_NoTargetInertia				0x0020
#define	DNM_CAM_C_NoObstacle					0x0040
#define DNM_CAM_C_FixedOrientation				0x0080
#define DNM_CAM_C_NoCollisionWhenNotMoving		0x0100

/* 0x00435640 */
struct DNM_stDynamics;
void CAM_fn_vComputeCameraSystemAxis
(
	struct DNM_stDynamics		*_p_stDynamics,
	HIE_tdxHandleToSuperObject	_h_SupObj,
	MTH3D_tdstVector			*_p_stNewPosition,
	MTH3D_tdstVector			*_p_stNewTarget,
	MTH3D_tdstVector			*_p_stAxisX,
	MTH3D_tdstVector			*_p_stAxisY,
	MTH3D_tdstVector			*_p_stAxisZ
);

DNM_tdstDynamics * __cdecl DNM_p_stDynamicsCameraMechanics(
    DNM_tdstDynamics *_p_stDynamics,
    HIE_tdxHandleToSuperObject _hSupObj,
    DNM_tdstParsingDatas *_p_stParsingDatas,
    DNM_tdxHandleToMecIdentityCard _h_MecIdCard,
    MTH_tdxReal _xDT);

/* 0x00433390 */
extern MTH_tdxReal	CAM_fn_xComputeHorizontalAngle(MTH3D_tdstVector *, MTH3D_tdstVector *, MTH3D_tdstVector *);
extern MTH_tdxReal	CAM_fn_xComputeVerticalAngle(MTH3D_tdstVector *, MTH3D_tdstVector *, MTH3D_tdstVector *);

#endif
