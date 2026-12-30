#ifndef _MEC_MECTOOLS_H_
#define _MEC_MECTOOLS_H_

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MEC.h"
#include "POS.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "SPO.h"
#include "MEC/MECDef.h"
#include "COL/CollGOCo.h"

void __cdecl MEC_fn_vComputeSpeed (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT);                  /* 0x00436A30 */

void __cdecl MEC_fn_vInitMatrix (DNM_tdstDynamics *p_stDynamic);                                     /* 0x00436AB0 */
void __cdecl MEC_fn_vCorrectMatrix (struct DNM_stDynamics *p_stDynamic, POS_tdxHandleToPosition hMatrix); /* 0x00436B00 */
void __cdecl MEC_fn_vTranslateMatrixOn (struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stMatrixTranslation); /* 0x00436DA0 */
ACP_tdxBool __cdecl MEC_fn_bIsEqualMatrix (POS_tdxHandleToPosition hMatrix1, POS_tdxHandleToPosition hMatrix2);          /* 0x00436B80 */
ACP_tdxBool __cdecl MEC_fn_bIsEqualTransformMatrix (POS_tdxHandleToPosition hMatrix1, POS_tdxHandleToPosition hMatrix2); /* 0x00436CC0 */

void __cdecl MEC_fn_vComputeStream (MTH3D_tdstVector *p_stStream, struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT, ACP_tdxBool bSlide); /* 0x00437A80 */
void __cdecl MEC_fn_vComputeInertiaTranslation (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT);     /* 0x00437AF0 */

void __cdecl MEC_fn_vAdjustScaleVector (struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stVector);/* 0x00436EB0 */

MTH_tdxReal __cdecl MEC_fn_vRoundReal (MTH_tdxReal xReal, MTH_tdxReal xEpsilon);                     /* 0x00437040 */
void        __cdecl MEC_fn_vRoundVector (MTH3D_tdstVector *p_stVector, MTH_tdxReal xEpsilon);        /* 0x00437060 */

static __inline ACP_tdxBool MEC_fn_bIsScale (struct DNM_stDynamics *p_stDynamic)
{
	return (ACP_tdxBool)(!MTH_M_bEqualWithEpsilon (DNM_M_p_stDynamicsGetScaleX(p_stDynamic), MTH_C_ONE, C_xDNM_MTH_EPSILON)
		|| !MTH_M_bEqualWithEpsilon (DNM_M_p_stDynamicsGetScaleY(p_stDynamic), MTH_C_ONE, C_xDNM_MTH_EPSILON)
		|| !MTH_M_bEqualWithEpsilon (DNM_M_p_stDynamicsGetScaleZ(p_stDynamic), MTH_C_ONE, C_xDNM_MTH_EPSILON));
}

#include "MEC/dnmdynam.h"

struct DNM_stDynamics;
static __inline
void MEC_fn_vComputeSlopeLimit (struct DNM_stDynamics *p_stDynamic)
{
	register MTH_tdxReal xSlopeLimit = MTH_M_xSqrt (MTH_M_xDiv (MTH_C_ONE,MTH_M_xAdd(MTH_C_ONE,MTH_M_xSqr(DNM_M_xDynamicsGetSlopeLimit(p_stDynamic)))));
	DNM_M_vDynamicsSetCosSlope ( p_stDynamic, xSlopeLimit );
}

static __inline
void MEC_fn_vRegisterCollisionTranslation (struct DNM_stDynamics *p_stDynamic, POS_tdxHandleToPosition hMatrix)
{
	DNM_M_vDynamicsSetCollisionTranslation ( p_stDynamic, POS_fn_p_stGetTranslationVector ( hMatrix ) );
}

static __inline ACP_tdxBool MEC_fn_bTypeOfGameMaterial(GMT_tdxHandleToGameMaterial hGameMat, GMT_tdxMask xTestMask)
{
    register GMT_tdxHandleToCollideMaterial hCollMat;
    return (ACP_tdxBool)( ((hCollMat=hGameMat->hCollideMaterial)!=(GMT_tdxHandleToCollideMaterial)GMT_C_InvalidCollideMaterial) && (hCollMat->xIdentifier&xTestMask)==xTestMask );
}

static __inline ACP_tdxBool MEC_fn_bIsNullVector (MTH3D_tdstVector *p_stVector)
{
    return (ACP_tdxBool)(
           MTH_M_bEqualWithEpsilon(MTH3D_M_xGetXofVector(p_stVector), MTH_C_ZERO, (MTH_tdxReal)1.0e-3)
        && MTH_M_bEqualWithEpsilon(MTH3D_M_xGetYofVector(p_stVector), MTH_C_ZERO, (MTH_tdxReal)1.0e-3)
        && MTH_M_bEqualWithEpsilon(MTH3D_M_xGetZofVector(p_stVector), MTH_C_ZERO, (MTH_tdxReal)1.0e-3));
}

void __cdecl MEC_fn_vTranslateMatrixOff (struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stMatrixTranslation); /* 0x00437A40 */

void __cdecl MEC_fn_vUpdateMatrix(struct DNM_stDynamics *p_stDynamic,
                                  POS_tdxHandleToPosition _hMatrix);
void __cdecl MEC_fn_vAdjustSpeed (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT);                   /* 0x00436EE0 */

static __inline ACP_tdxBool MEC_fn_bTestMaskGameMaterial(GMT_tdxHandleToGameMaterial hGameMat, GMT_tdxMask xTestMask)
{
    GMT_tdxHandleToCollideMaterial hCollMat;
    return (ACP_tdxBool)( ((hCollMat=hGameMat->hCollideMaterial)!=(GMT_tdxHandleToCollideMaterial)GMT_C_InvalidCollideMaterial) && (hCollMat->xIdentifier&xTestMask)!=MTH_C_ZERO );
}

static __inline ACP_tdxBool MEC_fn_bIsWater (DNM_tdstMecObstacle *o)
{
    return (ACP_tdxBool)(
           MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(o), C_xDNM_WATER_TYPE_GAME_MATERIAL)
        && MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetMyMaterial(o), C_xDNM_WATER_TYPE_GAME_MATERIAL));
}

/* 0x435EA0 */
static __inline MTH_tdxReal MEC_fn_xGroundLimit (struct DNM_stDynamics *p_stDynamic)
{ return DNM_M_xDynamicsGetCosSlope(p_stDynamic); }
static __inline MTH_tdxReal MEC_fn_xWallLimit (struct DNM_stDynamics *p_stDynamic)
{ return MTH_M_xNeg(DNM_M_xDynamicsGetCosSlope(p_stDynamic)); }

static __inline ACP_tdxBool MEC_fn_bIsPlatform(struct DNM_stDynamics *p_stDynamic)
{
    return (unsigned char)(DNM_M_hDynamicsGetPlatformSO(p_stDynamic) != NULL);
}

static __inline MTH_tdxReal MEC_fn_xMaxSlope (struct DNM_stDynamics *p_stDynamic)
{ return DNM_M_xDynamicsGetSlopeLimit(p_stDynamic); }

static __inline MTH_tdxReal MEC_fn_xMinSlope (struct DNM_stDynamics *p_stDynamic)
{ return MTH_M_xNeg(DNM_M_xDynamicsGetSlopeLimit(p_stDynamic)); }

static __inline ACP_tdxBool MEC_fn_bIsBaseMechanic (struct DNM_stDynamics *p_stDynamic)
{
	void *hIdCard = DNM_M_pDynamicsGetCurrentIdCard (p_stDynamic);
	return (ACP_tdxBool)((hIdCard != 0) && (DNM_fn_eIdentityCardGetType(hIdCard) == DNM_eBase));
}

ACP_tdxBool __cdecl MEC_fn_bWallNormal (struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stNormal);   /* 0x00435EA0 */
ACP_tdxBool __cdecl MEC_fn_bGroundNormal (struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stNormal); /* 0x00435EF0 */
ACP_tdxBool __cdecl MEC_fn_bCeilObstacle (struct DNM_stDynamics *p_stDynamic, DNM_tdstMecObstacle *p_stObstacle); /* 0x00435F10 */
void __cdecl MEC_fn_vDeleteNoCollidedGroundFace (long lObstacle, DNM_tdstMecObstacle *p_stObstacle, struct DNM_stDynamics *p_stDynamic); /* 0x00437780 */
void __cdecl MEC_fn_vComputeCollisionTranslation (long lObstacle, DNM_tdstMecObstacle *p_stObstacle, MTH3D_tdstVector *p_stMove); /* 0x004361B0 */
void __cdecl MEC_fn_vDeleteHangingObstacle (long lObstacle, DNM_tdstMecObstacle *p_stObstacle, struct DNM_stDynamics *p_stDynamic); /* 0x004377F0 */
void __cdecl MEC_fn_vDeleteClimbBackFace (long lObstacle, DNM_tdstMecObstacle *p_stObstacle, struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stVector); /* 0x004373F0 */
void __cdecl MEC_fn_vDeleteNullTranslationObstacle (long lObstacle, DNM_tdstMecObstacle *a_stObstacle); /* 0x00437970 */
void __cdecl MEC_fn_vDeleteUnderGroundWall (long lObstacle, DNM_tdstMecObstacle *p_stObstacle, DNM_tdstDynamics *p_stDynamic, DNM_tdstMecObstacle *p_stGroundObstacle); /* 0x004364A0 */
void __cdecl MEC_fn_vDeleteOnGroundBackFace (long lObstacle, DNM_tdstMecObstacle *p_stObstacle, struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stVector, DNM_tdstMecObstacle *p_stGroundObstacle); /* 0x00437140 */

void __cdecl MEC_fn_vDeleteGiBackFace (long lObstacle, DNM_tdstMecObstacle *p_stObstacle,
                                       struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stVector); /* 0x004372F0 */
void __cdecl MEC_fn_vDeleteWallEdge (long lObstacle, DNM_tdstMecObstacle *p_stObstacle, DNM_tdstDynamics *p_stDynamic); /* 0x004362E0 */
ACP_tdxBool __cdecl MEC_fn_bDetectStep (struct DNM_stDynamics *p_stDynamic, long lObstacle, DNM_tdstMecObstacle *p_stObstacle, DNM_tdstMecObstacle *p_stGroundObstacle, MTH3D_tdstVector *p_stMoveDirection); /* 0x00436820 */

DNM_tdstMecObstacle * __cdecl MEC_fn_pSelectGround (DNM_tdstDynamics *p_stDynamic, long lObstacle, DNM_tdstMecObstacle *p_stObstacle, MTH3D_tdstVector *p_stMove, ACP_tdxBool *bFirstGround); /* 0x00436610 */
ACP_tdxBool __cdecl MEC_fn_bIsEqualRotationMatrix (POS_tdxHandleToPosition hMatrix1, POS_tdxHandleToPosition hMatrix2); /* 0x00436BD0 */

static __inline ACP_tdxBool MEC_fn_bIsEdge (DNM_tdstMecObstacle *o)
{ return (ACP_tdxBool)((DNM_M_xObstacleGetCollidedEntity(o)==COL_C_xHighEdgeEntity) || (DNM_M_xObstacleGetCollidedEntity(o)==COL_C_xLowEdgeEntity)); }
static __inline ACP_tdxBool MEC_fn_bIsHighEdge (DNM_tdstMecObstacle *o)
{ return (ACP_tdxBool)(DNM_M_xObstacleGetCollidedEntity(o)==COL_C_xHighEdgeEntity); }
static __inline ACP_tdxBool MEC_fn_bIsLowEdge (DNM_tdstMecObstacle *o)
{ return (ACP_tdxBool)(DNM_M_xObstacleGetCollidedEntity(o)==COL_C_xLowEdgeEntity); }
static __inline ACP_tdxBool MEC_fn_bIsCollide (DNM_tdstMecObstacle *o)
{ return (ACP_tdxBool)MTH_M_bLess(DNM_M_xObstacleGetRate(o), MTH_C_ZERO); }
static __inline ACP_tdxBool MEC_fn_bIsDoubleEdge (DNM_tdstMecObstacle *o)
{ return (ACP_tdxBool)((DNM_M_eObstacleGetType(o) & DNM_ObsType_DoubleEdge) == DNM_ObsType_DoubleEdge); }
static __inline void MEC_fn_vInvalidateObstacle (DNM_tdstMecObstacle *o)
{ DNM_M_xObstacleSetCollidedEntity(o, COL_C_xNoEntity); }
static __inline ACP_tdxBool MEC_fn_bIsObstacleValid (DNM_tdstMecObstacle *o)
{ return (ACP_tdxBool)(DNM_M_xObstacleGetCollidedEntity(o) != COL_C_xNoEntity); }
static __inline ACP_tdxBool MEC_fn_bWallObstacle (struct DNM_stDynamics *p_stDynamic, DNM_tdstMecObstacle *o)
{ return MEC_fn_bWallNormal(p_stDynamic, DNM_M_p_stObstacleGetNorm(o)); }
static __inline ACP_tdxBool MEC_fn_bGroundObstacle (struct DNM_stDynamics *p_stDynamic, DNM_tdstMecObstacle *o)
{ return MEC_fn_bGroundNormal(p_stDynamic, DNM_M_p_stObstacleGetNorm(o)); }

static __inline void MEC_fn_vGetCollisionTranslation (struct DNM_stDynamics *p_stDynamic, POS_tdxHandleToPosition hMatrix)
{ POS_fn_vSetTranslationVector (hMatrix, DNM_M_pDynamicsGetCollisionTranslation(p_stDynamic)); }

HIE_tdxHandleToSuperObject __cdecl MEC_fn_hGetFatherActor (HIE_tdxHandleToSuperObject hSupObj);                  /* 0x00437A20 */
ACP_tdxBool __cdecl MEC_fn_bMainActor (HIE_tdxHandleToSuperObject hSupObj);                                /* 0x00437B90 */
ACP_tdxBool __cdecl MEC_fn_bCanCrashActor (DNM_tdstMecObstacle *p_stCollideObstacle);                /* 0x00435F50 */
/* 0x004370A0 */
MTH_tdxReal MEC_fn_xConvertScale(MTH_tdxReal xValue, ACP_tdxBool _bFrameComp);

void __cdecl MEC_fn_vDeleteBaseBackFace (long lObstacle, DNM_tdstMecObstacle *p_stObstacle, struct DNM_stDynamics *p_stDynamic); /* 0x00437520 */

BOOL __cdecl MEC_fn_bDynamicsNeedCollide (struct DNM_stDynamics *p_stDynamic);                     /* 0x00435F80 */
MTH_tdxReal __cdecl MEC_fn_xGetSlide (struct DNM_stDynamics *p_stDynamic, DNM_tdstMecObstacle *p_stObstacle); /* 0x004360B0 */
MTH_tdxReal __cdecl MEC_fn_xGetRebound (struct DNM_stDynamics *p_stDynamic, DNM_tdstMecObstacle *p_stObstacle); /* 0x00436130 */

ACP_tdxBool __cdecl MEC_fn_bNoMove (struct DNM_stDynamics *p_stDynamic);                                  /* 0x00437BB0 */

void __cdecl MEC_fn_vRepeatMove (struct DNM_stDynamics *p_stDynamic);                                     /* 0x00437DD0 */

void __cdecl MEC_fn_vSetInitialFrameTranslation (struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stVector); /* 0x00437A40 */

void __cdecl MEC_fn_vSlowMode (struct DNM_stDynamics *p_stDynamic, long lMode);                           /* 0x00437C60 */
void __cdecl MEC_fn_vNormalMode (struct DNM_stDynamics *p_stDynamic, long lMode);                         /* 0x00437D20 */

static __inline void MEC_fn_vInvertMatrix (struct DNM_stDynamics *p_stDynamic,
                                           POS_tdxHandleToPosition hInvMatrix,
                                           POS_tdxHandleToPosition hMatrix)
{
    if (DNM_M_bDynamicsIsComputeInvertMatrix(p_stDynamic))
    {
        POS_fn_vInvertMatrix ( hInvMatrix, hMatrix );
        DNM_M_vDynamicsSetComputeInvertMatrix ( p_stDynamic, FALSE );
    }
}

#endif
