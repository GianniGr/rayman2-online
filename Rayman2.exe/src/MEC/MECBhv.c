#include "MEC/mbase.h"
#include "COL/COL.h"
#include "COL/Inters.h"
#include "COL/CollGOUt.h"
#include "COL/CsEltEdg.h"
#include "COL/CsSphElt.h"
#include "COL/CollGO.h"
#include "PCS/PCS_Hdl.h"
#include "PCS/PCS_Str.h"
#include "PCS/PCS_Mcr.h"
#include "PCS/PCS_Prt.h"
#include "PCS/PCS_Fct.h"
#include "SCT/SectHand.h"
#include "SCT/Sector.h"
#include "SCT/SectExt.h"
#include "FIL/FIL_Pub.h"
#include "PRT/PrtSyst.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtEnv.h"
#include "PRT/PrtMeca.h"
#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"
#include <string.h>
#include "acp_base.h"
#include "HDL/HDL.h"
#include "POS.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"
#include "MEC/MECOpt.h"
#include "MEC/MECTools.h"
#include "MEC/MECCol.h"
#include "MEC/MecBase.h"
#include "MEC/MECBhv.h"
#include "MEC.h"

#include "GAM/ChanList.h"
#include "GAM/ObjType.h"
#include "GAM/ZdxStuff.h"
#include "GAM/ZeMem.h"
#include "GAM/Actions/CollSet.h"

#include "COL/CollGOCo.h"
DNM_tdstMecObstacle *g_a_stObstacle = (DNM_tdstMecObstacle *)COL_g_stCollisionCase;

extern MTH_tdxReal g_xZWater;

#include "MEC/MECDef.h"
#include "MEC/DNMSurSt.h"

#include "GAM/Actions/StdGame.h"

/* 0x4B72CC */
long g_lCallCounter = 0;
extern long COL_g_lMaxNumberOfCollisions;
ACP_tdxBool g_bHighSpeed = FALSE;	/* 0x004B72D0 */

MTH3D_tdstVector g_stFirstMove;   /* 0x0050AC20 */

void __cdecl MEC_fn_vCollideBaseMechanic ( struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, long lObstacle, DNM_tdstMecObstacle *a_stObstacle, MTH_tdxReal xDT )
{
	POS_tdxHandleToPosition hCurrentMatrix, hPreviousMatrix, hAbsolutePreviousMatrix = NULL;
	MTH3D_tdstVector stIncidentVector, stResultantVector;
	MTH3D_tdstVector stNormalizeResultantVector;
	MTH3D_tdstVector stNormalizeIncidentVector;
	MTH3D_tdstVector stPosition;
	MTH3D_tdstVector *p_stPreviousPosition, *p_stCurrentPosition;

	MTH3D_tdstVector stBaseRebound, stBaseSlide;
	MTH3D_tdstVector stVector;
	MTH3D_tdstVector stExtremPosition;
	MTH3D_tdstVector stMoveVector;
	MTH3D_tdstVector stAdjustVector;
	MTH3D_tdstVector stNormalVector;
	MTH3D_tdstVector stMove;
	MTH3D_tdstVector* p_stNormal;
	MTH_tdxReal xDotProd;
	MTH_tdxReal xNorm;
	MTH_tdxReal xRate;
	MTH_tdxReal xZWater;
	MTH_tdxReal xRealTmp;
	ACP_tdxBool bWallObstacle, bGroundObstacle;
	ACP_tdxBool bOnlyEdge = TRUE;
	ACP_tdxBool bWater = FALSE;
	ACP_tdxBool bCollisionOk = TRUE;
	MTH_tdxReal xSlide, xRebound;
	MTH_tdxReal xResultantNorm;
	MTH_tdxReal xDotProdMax = MTH_C_MinusONE;
	ACP_tdxBool	bCantKeepWallSpeedZ = FALSE;
	ACP_tdxBool bWaterBlock = FALSE;

	MTH3D_tdstVector stVerticalVector;
	DNM_tdstMecObstacle *p_stObstacle, *p_stTmpObstacle, *p_stGroundObstacle, *p_stMobileObstacle;
	HIE_tdstSuperObject *hSupObjCol;
	long lCounter;

	long lObstacleCounter = 0;
	long lGroundObstacle = 0;
	long lWaterObstacle;

	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);
	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	if (DNM_M_bDynamicsIsComplexSize(p_stDynamic)) hAbsolutePreviousMatrix = DNM_M_p_stDynamicsGetAbsolutePreviousMatrix (p_stDynamic);
	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	p_stPreviousPosition = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );

	p_stObstacle = NULL;
	p_stGroundObstacle = NULL;
	p_stMobileObstacle = NULL;
	MTH3D_M_vNullVector (&stNormalVector);
	lWaterObstacle = 0;

	/* 0x00437E60 */
	g_lCallCounter++;
	if (g_lCallCounter==1)
	{
		for (lCounter=0; lCounter<lObstacle && !p_stMobileObstacle; lCounter++)
		{
			p_stTmpObstacle = a_stObstacle+lCounter;
			if ( MEC_fn_bIsObstacleValid(p_stTmpObstacle) && ((DNM_M_eObstacleGetType(p_stTmpObstacle)&DNM_ObsType_Mobile)==DNM_ObsType_Mobile) )
			{
				hSupObjCol = (HIE_tdstSuperObject *)DNM_M_p_stObstacleGetObject (p_stTmpObstacle);

				if (HIE_fn_bIsSuperObjectValid(hSupObjCol))
				{
					hSupObjCol = MEC_fn_hGetFatherActor (hSupObjCol);
					if ((fn_ulStandardGameGetCustomBitsSO(hSupObjCol) & C_ulDNM_CAN_PUSH_RAYMAN_CUSTOM_BIT) == C_ulDNM_CAN_PUSH_RAYMAN_CUSTOM_BIT)
						p_stMobileObstacle = p_stTmpObstacle;
				}
			}
		}

		if (p_stMobileObstacle)
		{
			p_stMobileObstacle = NULL;
			if (MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,hPreviousMatrix,hPreviousMatrix,TRUE))
			{
				MEC_fn_vDeleteBaseBackFace ( lObstacle,g_a_stObstacle, p_stDynamic );
				MEC_fn_vDeleteNullTranslationObstacle ( lObstacle, g_a_stObstacle );

				for (lCounter=0; lCounter<lObstacle && !p_stMobileObstacle; lCounter++)
				{
					p_stTmpObstacle = g_a_stObstacle+lCounter;
					if ( MEC_fn_bIsObstacleValid(p_stTmpObstacle) && ((DNM_M_eObstacleGetType(p_stTmpObstacle)&DNM_ObsType_Mobile)==DNM_ObsType_Mobile) )
						p_stMobileObstacle = p_stTmpObstacle;
				}

				if (p_stMobileObstacle)
				{
					MTH3D_M_vSubVector ( &stMove, p_stCurrentPosition, p_stPreviousPosition );
					MTH3D_M_vCopyVector ( &stVector, DNM_M_xObstacleGetTranslation(p_stMobileObstacle) );
					MTH3D_M_vAddVector ( p_stCurrentPosition, p_stPreviousPosition, &stVector );

					if (MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,hPreviousMatrix,hCurrentMatrix,TRUE))
					{
						MEC_fn_vDeleteBaseBackFace ( lObstacle,g_a_stObstacle, p_stDynamic );
						MEC_fn_vDeleteNullTranslationObstacle ( lObstacle, g_a_stObstacle );
						MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lObstacle);
						MTH3D_M_vAddVector ( p_stPreviousPosition, p_stCurrentPosition, &stAdjustVector );
						MTH3D_M_vAddVector ( p_stCurrentPosition, p_stPreviousPosition, &stMove );
					}
					else
						MTH3D_M_vSubVector ( p_stPreviousPosition, p_stCurrentPosition, &stMove );
				}

				MEC_fn_vBaseObstacleManagement ( p_stDynamic, hSupObj, xDT );
				return;
			}
		}
	}

	if (DNM_M_bDynamicsIsCanFall(p_stDynamic))
	{
		for (lCounter=0; lCounter<lObstacle; lCounter++)
		{
			p_stTmpObstacle = a_stObstacle+lCounter;
			if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
			{
				if (MEC_fn_bGroundObstacle(p_stDynamic,p_stTmpObstacle) )
					MEC_fn_vInvalidateObstacle (p_stTmpObstacle);
			}
		}
	}
	else
	{

		for (lCounter=0; lCounter<lObstacle && !p_stGroundObstacle; lCounter++)
		{
			p_stTmpObstacle = a_stObstacle+lCounter;
			if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
			{
				if (!MEC_fn_bIsWater(p_stTmpObstacle) && MEC_fn_bGroundObstacle(p_stDynamic,p_stTmpObstacle) )
				{
					p_stGroundObstacle = p_stTmpObstacle;
					lGroundObstacle = lCounter;
				}
			}
		}
	}

	if (p_stGroundObstacle && DNM_M_bDynamicsIsSwim(p_stDynamic))
	{
		bWater = ( ( DNM_M_ulReportGetSurfaceState(&g_stReport) & C_WOT_ulWater ) == C_WOT_ulWater );

		if (!bWater)
		{
			MEC_fn_vGroundObstacleManagement ( p_stDynamic, hSupObj, xDT );
			DNM_M_ulReportSetSurfaceState (&g_stReport,DNM_M_ulReportGetSurfaceState(&g_stReport)&(~C_WOT_ulWater));
			return;
		}
	}

	/* 0x004382A5 */
	bOnlyEdge = TRUE;
	for (lCounter=0; lCounter<lObstacle && !p_stObstacle; lCounter++)
	{
		p_stTmpObstacle = a_stObstacle+lCounter;
		if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
		{
			p_stObstacle = p_stTmpObstacle;
			lObstacleCounter = lCounter;
		}
	}

	for (lCounter=0; lCounter<lObstacle; lCounter++)
	{
		p_stTmpObstacle = a_stObstacle+lCounter;

		if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
		{
			if ( MEC_fn_bIsWater(p_stTmpObstacle) && !lWaterObstacle )
				lWaterObstacle = lCounter;

			if (!MEC_fn_bIsEdge(p_stTmpObstacle))
				bOnlyEdge = FALSE;
		}
	}

	if (!p_stObstacle)
		return;

	if (p_stGroundObstacle && lGroundObstacle>lObstacleCounter)
		lObstacleCounter=lGroundObstacle;

	if (lWaterObstacle>lObstacleCounter)
		lObstacleCounter = lWaterObstacle;

	MEC_fn_vReportCollision (p_stDynamic,hSupObj,lObstacle,a_stObstacle,lObstacleCounter);

	if (!bOnlyEdge||DNM_M_bDynamicsIsCanFall(p_stDynamic))
		p_stNormal = DNM_M_p_stObstacleGetNorm (p_stObstacle);
	else
	{
		p_stNormal = &stNormalVector;
		for (lCounter=0; lCounter<lObstacle; lCounter++)
		{
			p_stTmpObstacle = a_stObstacle+lCounter;
			if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
				MTH3D_M_vAddVector ( p_stNormal, p_stNormal, DNM_M_p_stObstacleGetNorm(p_stTmpObstacle) );
		}

		if (!MTH3D_M_bIsNullVector(p_stNormal))
		{	MTH3D_M_vNormalizeVector ( p_stNormal, p_stNormal );	}
		else
			p_stNormal = DNM_M_p_stObstacleGetNorm(p_stObstacle);

		if (MEC_fn_bGroundNormal(p_stDynamic,p_stNormal) && (!p_stGroundObstacle ||  (p_stGroundObstacle&&MEC_fn_bIsEdge(p_stGroundObstacle)) ) )
		{

			for (lCounter=0; lCounter<lObstacle; lCounter++)
			{
				p_stTmpObstacle = a_stObstacle+lCounter;
				if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
				{
					MTH3D_M_vSubVector (&stVector,DNM_M_p_stObstacleGetContact(p_stTmpObstacle),DNM_M_pObstacleGetZonePosition(p_stTmpObstacle));
					MTH3D_M_vAddVector (&stVector, &stVector, DNM_M_pObstacleGetZoneMove(p_stTmpObstacle) );
					if (!MEC_fn_bIsNullVector(&stVector)) MTH3D_M_vNormalizeVector (&stVector,&stVector);
					xDotProd = MTH3D_M_xDotProductVector (&stVector,DNM_M_p_stObstacleGetNorm(p_stTmpObstacle));
					if (MTH_M_bGreater(xDotProd,xDotProdMax))
					{
						xDotProdMax = xDotProd;
						p_stNormal = DNM_M_p_stObstacleGetNorm(p_stTmpObstacle);
					}
				}
			}
		}
	}

	xSlide = MEC_fn_xGetSlide (p_stDynamic,p_stObstacle);
	xRebound = MEC_fn_xGetRebound (p_stDynamic,p_stObstacle);

	MTH3D_M_vNullVector (&stNormalizeResultantVector);
	MTH3D_M_vNullVector (&stAdjustVector);

	MTH3D_M_vSetVectorElements (&stVerticalVector, MTH_C_ZERO, MTH_C_ZERO, MTH_C_ONE);
	xDotProd = MTH3D_M_xDotProductVector ( p_stNormal, &stVerticalVector );
	bWallObstacle = MTH_M_bGreaterEqual (xDotProd,MEC_fn_xWallLimit(p_stDynamic)) && MTH_M_bLessEqual (xDotProd,MEC_fn_xGroundLimit(p_stDynamic));
	bGroundObstacle = MTH_M_bGreaterEqual (xDotProd,MEC_fn_xGroundLimit(p_stDynamic));

	MTH3D_M_vSubVector ( &stIncidentVector, p_stCurrentPosition, p_stPreviousPosition );
	xNorm = MTH3D_M_xNormVector ( &stIncidentVector );

	xDotProd = MTH3D_M_xDotProductVector ( &stIncidentVector, p_stNormal );
	MTH3D_M_vMulScalarVector ( &stVector, MTH_M_xNeg(xDotProd), p_stNormal );
	MTH3D_M_vAddVector ( &stBaseSlide, &stIncidentVector, &stVector);
	MTH3D_M_vAddVector ( &stBaseRebound, &stBaseSlide, &stVector);

	MTH3D_M_vMulScalarVector ( &stResultantVector, xSlide, &stBaseSlide );
	MTH3D_M_vMulScalarVector ( &stVector, xRebound, &stBaseRebound );
	MTH3D_M_vAddVector ( &stResultantVector, &stResultantVector, &stVector );
	xResultantNorm = MTH3D_M_xNormVector ( &stResultantVector );
	if ((!MEC_fn_bIsNullVector(&stResultantVector)) && (xResultantNorm != MTH_C_ZERO))
		MTH3D_M_vMulScalarVector(&stNormalizeResultantVector,MTH_M_xInv(xResultantNorm),&stResultantVector);
	/* 0x004389DB */
	/* FIX(BUGS.md#29) */
	/* a null move gives a null vector, as the resultant one (retail left it unset) */
	MTH3D_M_vNullVector (&stNormalizeIncidentVector);
	if (!MEC_fn_bIsNullVector(&stIncidentVector))
		MTH3D_M_vMulScalarVector(&stNormalizeIncidentVector,MTH_M_xInv(xNorm),&stIncidentVector);

	if (DNM_M_bDynamicsIsKeepWallSpeedZ(p_stDynamic) && bWallObstacle && !MTH_M_bEqual(MTH3D_M_xGetZofVector (&stResultantVector),MTH_C_ZERO))
	{
		MTH_tdxReal xZRate, xZResultantVector;

		xZRate = MTH3D_M_xGetZofVector (&stIncidentVector);
		xZResultantVector = MTH3D_M_xGetZofVector (&stResultantVector);
		if (!MTH_M_bEqual(xZResultantVector,MTH_C_ZERO))
		{
			xZRate = MTH_M_xDiv ( xZRate, xZResultantVector );
			if (MTH_M_bGreater(xZRate,MTH_C_MinusONE))
			{
				if ( MTH_M_bLessEqual(xZRate,MTH_C_ONE) )
				{

					MTH3D_M_vMulScalarVector ( &stResultantVector, xZRate, &stResultantVector );
				}
				else
				{

					MTH3D_tdstVector stU, stV, stN, stVector;
					MTH_tdxReal xU, xV, xN, xNorm2, xVExtrem, xVExtrem2;

					MTH3D_M_vCopyVector ( &stN, p_stNormal );
					MTH3D_M_vCrossProductVector ( &stU, &stVerticalVector, &stN );
					MTH3D_M_vCrossProductVector ( &stV, &stN, &stU );

					xU = MTH3D_M_xDotProductVector ( &stResultantVector, &stU );
					xV = MTH3D_M_xDotProductVector ( &stResultantVector, &stV );
					xN = MTH3D_M_xDotProductVector ( &stResultantVector, &stN );

					xVExtrem = MTH_M_xDiv ( MTH3D_M_xGetZofVector (&stIncidentVector), MTH3D_M_xGetZofVector (&stV) );

					xNorm2 = MTH_M_xAdd ( MTH_M_xMul(xU,xU), MTH_M_xMul(xV,xV) );
					xVExtrem2 = MTH_M_xMul( xVExtrem, xVExtrem );

					if ( MTH_M_bGreaterEqual (xNorm2, xVExtrem2) && MTH_M_bGreater ( MTH_M_xAbs(xU),C_xDNM_VERTICAL_FALL_LIMIT) )
					{

						xV = xVExtrem;
					}
					else
					{

						xV = xVExtrem;
					}
					/* the retail compiler keeps the dot product xU on the x87 stack (53 bits) for its
					 * product by stU: each component rounds once (MTH/MTH_def.h; docs/DEVIATIONS.md 84) */
					{
						double dU = (double)stResultantVector.xX * stU.xX + (double)stResultantVector.xY * stU.xY
						          + (double)stResultantVector.xZ * stU.xZ;

						stResultantVector.xX = (MTH_tdxReal)(dU * stU.xX);
						stResultantVector.xY = (MTH_tdxReal)(dU * stU.xY);
						stResultantVector.xZ = (MTH_tdxReal)(dU * stU.xZ);
					}
					MTH3D_M_vMulScalarVector ( &stVector, xV, &stV );
					MTH3D_M_vAddVector ( &stResultantVector, &stResultantVector, &stVector );
					MTH3D_M_vMulScalarVector ( &stVector, xN, &stN );
					MTH3D_M_vAddVector ( &stResultantVector, &stResultantVector, &stVector );
				}
			}
			else
				bCantKeepWallSpeedZ = TRUE;
		}
	}

	xRate = DNM_M_xObstacleGetRate (p_stObstacle);

	bCollisionOk = MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, a_stObstacle, lObstacleCounter);

	if (DNM_M_bDynamicsIsHanging(p_stDynamic))
		MTH3D_M_vSetZofVector (&stAdjustVector,MTH_C_ZERO);

	/* 0x00438D2F */
	if ( DNM_M_bDynamicsIsSwim(p_stDynamic) && MEC_fn_bIsEdge(p_stObstacle) && MEC_fn_bIsCollide(p_stObstacle)
	  && MTH_M_bLess(MTH3D_M_xDotProductVector(p_stNormal,&stNormalizeIncidentVector),MTH_M_xConstFloatToReal(-0.42f)) )
	{
		MTH3D_M_vCopyVector (&stPosition, p_stPreviousPosition);
	}
	else
	{
		MTH3D_M_vAddVector (&stPosition, p_stCurrentPosition, &stAdjustVector);
	}

	if (DNM_M_bDynamicsIsSwim(p_stDynamic))
	{
		xZWater = MTH_M_xSub ( g_xZWater, MTH_M_xConstFloatToReal(1.2f) );
		if (MTH_M_bGreater(MTH3D_M_xGetZofVector(&stPosition),xZWater))
		{
			MTH3D_M_vSetZofVector ( &stPosition, MTH3D_M_xGetZofVector(p_stPreviousPosition) );
			bWaterBlock = TRUE;
		}
	}
	/* the retail compiler keeps 1 - rate on the x87 stack (53 bits) for its products by the
	 * resultant, then the norm and its inverse for the clamp to the zone radius: each component
	 * is rounded once per store (MTH/MTH_def.h; docs/DEVIATIONS.md 88) */
	{
		double dOneMinusRate;
		double dNorm;
		double dInvNorm;

		if (MTH_M_bGreaterEqual (xRate, MTH_C_ZERO))
			dOneMinusRate = 1.0 - xRate;
		else
			dOneMinusRate = 0.0;

		stVector.xX = (MTH_tdxReal)(dOneMinusRate * stResultantVector.xX);
		stVector.xY = (MTH_tdxReal)(dOneMinusRate * stResultantVector.xY);
		stVector.xZ = (MTH_tdxReal)(dOneMinusRate * stResultantVector.xZ);

		dNorm = MTH3D_M_xNormVector(&stVector);
		if ( dNorm > DNM_M_xObstacleGetZoneRadius(p_stObstacle) )
		{
			dInvNorm = 1.0 / dNorm;
			stVector.xX = (MTH_tdxReal)(dInvNorm * stVector.xX * DNM_M_xObstacleGetZoneRadius(p_stObstacle));
			stVector.xY = (MTH_tdxReal)(dInvNorm * stVector.xY * DNM_M_xObstacleGetZoneRadius(p_stObstacle));
			stVector.xZ = (MTH_tdxReal)(dInvNorm * stVector.xZ * DNM_M_xObstacleGetZoneRadius(p_stObstacle));
		}
	}

	if (bWaterBlock)
	{
		xRealTmp = MTH3D_M_xNormVector (&stVector);
		MTH3D_M_vSetZofVector ( &stVector, MTH_C_ZERO );
		if (!MEC_fn_bIsNullVector(&stVector))
		{
			MTH3D_M_vNormalizeVector (&stVector,&stVector);
			MTH3D_M_vMulScalarVector (&stVector,xRealTmp,&stVector);
		}
	}

	MTH3D_M_vAddVector (&stExtremPosition, &stPosition, &stVector);

	MTH3D_M_vSubVector (&stMoveVector, &stExtremPosition, p_stPreviousPosition);
	xDotProd = MTH3D_M_xDotProductVector (p_stNormal,&stMoveVector);

	/* 0x00438E6D */
	if ( ( ( ((MTH_M_bGreater(xDotProd,C_xDNM_MTH_EPSILON) && bGroundObstacle && MTH_M_bGreaterZero(xRebound)) || ( p_stGroundObstacle && !MEC_fn_bGroundObstacle(p_stDynamic,p_stObstacle) ) ) && !DNM_M_bDynamicsIsCanFall(p_stDynamic) ) ) )
	{
		MTH3D_M_vCopyVector (p_stCurrentPosition,&stPosition);
		MTH3D_M_vSubVector (p_stPreviousPosition, p_stCurrentPosition, &stResultantVector);
	}
	else
	{
		MTH3D_M_vCopyVector (p_stCurrentPosition,&stExtremPosition);
		MTH3D_M_vSubVector (p_stPreviousPosition, p_stCurrentPosition, &stResultantVector);
	}

	if (DNM_M_bDynamicsIsComplexSize(p_stDynamic)) POS_fn_vSetTranslationVector ( hAbsolutePreviousMatrix, p_stPreviousPosition );

	MEC_fn_vComputeSpeed (p_stDynamic,xDT);
}

void __cdecl MEC_fn_vWallObstacleManagement
(
	MTH3D_tdstVector* pstResultMove,
	struct DNM_stDynamics *p_stDynamic,
	MTH3D_tdstVector* pstMove,
	MTH3D_tdstVector* pstGroundNormal,
	MTH3D_tdstVector* pstWallNormal,
	MTH_tdxReal xDT,
	ACP_tdxBool bAngleLimit
)
{
	MTH3D_tdstVector stDirection;
	MTH3D_tdstVector stWallNormalAdjust;
	MTH3D_tdstVector stVector;
	POS_tdxHandleToPosition hCurrentMatrix;
	MTH3D_tdstVector *p_stCurrentTranslation;
	MTH_tdxReal xDotProd1, xDotProd2, xFactor;

	if ( MEC_fn_bIsNullVector(pstMove) )
	{
		MTH3D_M_vNullVector (pstResultMove);
		return;
	}

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	p_stCurrentTranslation = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	MTH3D_M_vCrossProductVectorWithoutBuffer ( &stDirection, pstGroundNormal, pstWallNormal );

	if (MEC_fn_bIsNullVector(&stDirection))
	{
		MTH3D_M_vNullVector (pstResultMove);
		return;
	}

	MTH3D_M_vNormalizeVector (&stDirection,&stDirection);

	/* the retail compiler keeps the dot product, the factor and the last component of the result
	 * on the x87 stack (53 bits): the factor is never rounded, the norm of the result squares the
	 * unrounded z; in the angle limit the normalized move keeps its components unrounded, x
	 * scaled by the unrounded inverse norm, y and z by the stored one (MTH/MTH_def.h;
	 * docs/DEVIATIONS.md 43) */
	{
		double dDotProd1, dFactor, dResultZ, dAdjust;

		dDotProd1 = (double)stDirection.xX * pstMove->xX + (double)stDirection.xY * pstMove->xY
		          + (double)stDirection.xZ * pstMove->xZ;

		if (bAngleLimit && (g_lCallCounter==1))
		{
			double dVectorX, dVectorY, dVectorZ;

			if (!MEC_fn_bIsNullVector(pstMove))
			{
				double dInvNorm = 1.0 / sqrt( (double)pstMove->xX * pstMove->xX + (double)pstMove->xY * pstMove->xY
				                            + (double)pstMove->xZ * pstMove->xZ );
				MTH_tdxReal xInvNorm = (MTH_tdxReal)dInvNorm;

				dVectorX = pstMove->xX * dInvNorm;
				dVectorY = (double)pstMove->xY * xInvNorm;
				dVectorZ = (double)pstMove->xZ * xInvNorm;
			}
			else
				dVectorX = dVectorY = dVectorZ = 0.0;

			xDotProd2 = MTH_M_xNeg( (MTH_tdxReal)( dVectorX * pstWallNormal->xX + dVectorY * pstWallNormal->xY
			                                     + dVectorZ * pstWallNormal->xZ ) );
			xDotProd1 = (MTH_tdxReal)dDotProd1;

			dFactor = sqrt( (double)pstMove->xX * pstMove->xX + (double)pstMove->xY * pstMove->xY
			              + (double)pstMove->xZ * pstMove->xZ ) * MTH_M_xSign(xDotProd1);
			if (MTH_M_bGreater(xDotProd2,C_xDNM_CLIMB_COS_ANGLE_LIMIT))
				dFactor = dFactor * ( (MTH_C_ONE - (double)xDotProd2) * MTH_M_xConstFloatToReal(13.7324905f) );
		}
		else
			dFactor = dDotProd1;

		pstResultMove->xX = (MTH_tdxReal)( dFactor * stDirection.xX );
		pstResultMove->xY = (MTH_tdxReal)( dFactor * stDirection.xY );
		dResultZ = dFactor * stDirection.xZ;
		pstResultMove->xZ = (MTH_tdxReal)dResultZ;

		dAdjust = sqrt( (double)pstResultMove->xX * pstResultMove->xX + (double)pstResultMove->xY * pstResultMove->xY
		              + dResultZ * dResultZ ) * MTH_M_xConstFloatToReal(0.01f);
		stWallNormalAdjust.xX = (MTH_tdxReal)( dAdjust * pstWallNormal->xX );
		stWallNormalAdjust.xY = (MTH_tdxReal)( dAdjust * pstWallNormal->xY );
		stWallNormalAdjust.xZ = (MTH_tdxReal)( dAdjust * pstWallNormal->xZ );
		(void)stVector; (void)xFactor;
	}
	MTH3D_M_vAddVector ( pstResultMove, pstResultMove, &stWallNormalAdjust );

	MTH3D_M_vAddVector ( p_stCurrentTranslation, p_stCurrentTranslation, pstResultMove);
}

void __cdecl MEC_fn_vOrient( struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stNormal )
{
	POS_tdxHandleToPosition hCurrentMatrix;
	MTH3D_tdstVector stVerticalVector;
	MTH3D_tdstVector *p_stX, *p_stY, *p_stZ;
	MTH3D_tdstVector stOldZ, stDelta;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	MTH3D_M_vSetBaseKVector (&stVerticalVector);

	POS_fn_vGetRotationVector ( hCurrentMatrix, &p_stX, &p_stY, &p_stZ );

	MTH3D_M_vMulScalarVector ( &stOldZ, C_ulDNM_RAYMAN_ZDM_RADIUS, p_stZ );

	MTH3D_M_vCopyVector ( p_stY, p_stNormal );
	MTH3D_M_vCrossProductVectorWithoutBuffer (p_stX, p_stY, &stVerticalVector);
	MTH3D_M_vCrossProductVectorWithoutBuffer (p_stZ, p_stX, p_stY );

	MTH3D_M_vMulScalarVector ( &stDelta, C_ulDNM_RAYMAN_ZDM_RADIUS, p_stZ );
	MTH3D_M_vSubVector ( &stDelta, &stOldZ, &stDelta );
	MTH3D_M_vAddVector ( POS_fn_p_stGetTranslationVector ( hCurrentMatrix ), POS_fn_p_stGetTranslationVector ( hCurrentMatrix ), &stDelta );

	MEC_fn_vUpdateMatrix ( p_stDynamic, hCurrentMatrix );
}

void __cdecl MEC_fn_vBaseObstacleManagement ( struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, MTH_tdxReal xDT )
{
	long lObstacle;

	POS_tdxHandleToPosition hCurrentMatrix;
	POS_tdxHandleToPosition hInitialMatrix;
	POS_tdstCompletePosition stInitialMatrix;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);

	if (fn_ucCollSetGetCollComputeFrequencySO(hSupObj)>1)
	{
		hInitialMatrix = &stInitialMatrix;
		POS_fn_vCopyMatrix (hInitialMatrix,DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic));
		MEC_fn_vGetCollisionTranslation (p_stDynamic,hInitialMatrix);
	}
	else hInitialMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	if(MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,hInitialMatrix,hCurrentMatrix,(ACP_tdxBool)DNM_M_bDynamicsIsHanging(p_stDynamic)))
	{
		MEC_fn_vEdgeAnalysis (p_stDynamic, lObstacle, g_a_stObstacle, NULL );
		MEC_fn_vCollideBaseMechanic ( p_stDynamic, hSupObj, lObstacle, g_a_stObstacle, xDT);
	}
	else
		DNM_M_vDynamicsSetStop (p_stDynamic,FALSE);
}

void __cdecl MEC_fn_vGiObstacleManagement ( struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, MTH_tdxReal xDT )
{
	long lObstacle;
	long lCounter=0;
	long lCounter1=0;
	long lFace=0;
	ACP_tdxBool bGiFace = FALSE;

	MTH_tdxReal xNormalMove;
	MTH_tdxReal	xSlope;
	MTH_tdxReal	xDotProd;

	MTH3D_tdstVector *p_stCurrentTranslation;
	MTH3D_tdstVector *p_stPreviousTranslation;
	MTH3D_tdstVector *p_stDownTranslation;
	MTH3D_tdstVector *p_stUpTranslation;
	MTH3D_tdstVector *p_stGiNormal, *p_stGiContact;
	MTH3D_tdstVector stVector;
	MTH3D_tdstVector stNormalMove, stTangentMove, stMove, stSlideMove;
	MTH3D_tdstVector stVerticalVector;
	MTH3D_tdstVector stAdjustVector;

	DNM_tdstMecObstacle *p_stTmpObstacle;
	DNM_tdstMecObstacle *p_stGiObstacle, *p_stSlideObstacle;
	DNM_tdstObstacle *p_stPreviousCeilObstacle;

	POS_tdstCompletePosition a2_stPosition[2];
	POS_tdstCompletePosition *p_stPOS_DownPosition = a2_stPosition;
	POS_tdstCompletePosition *p_stPOS_UpPosition = a2_stPosition+1;
 	POS_tdxHandleToPosition hCurrentMatrix, hPreviousMatrix;

	xSlope = MEC_fn_xMaxSlope (p_stDynamic);

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);
	MTH3D_M_vSetVectorElements( &stVerticalVector, MTH_C_ZERO, MTH_C_ZERO, MTH_C_ONE );

	POS_fn_vCopyMatrix(p_stPOS_UpPosition, hCurrentMatrix);
	POS_fn_vCopyMatrix(p_stPOS_DownPosition, hCurrentMatrix);

	p_stCurrentTranslation = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	p_stPreviousTranslation = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	MTH3D_M_vSubVector (&stMove,p_stCurrentTranslation,p_stPreviousTranslation);

	g_lCallCounter++;
	if (g_lCallCounter>5)
	{

		MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);
		MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
		return;
	}

	xNormalMove = MTH_M_xMul ( xSlope, MTH3D_M_xNormVector(&stMove) );

	if (MTH_M_bLess (xNormalMove,C_xDNM_CLIMB_DEFAULT_NORMAL_MOVE)) xNormalMove = C_xDNM_GI_DEFAULT_NORMAL_MOVE;

	p_stGiNormal = NULL;
	p_stGiContact = NULL;
	p_stPreviousCeilObstacle = DNM_M_p_stReportGetCeil (DNM_M_p_stDynamicsGetReport(p_stDynamic));
	if (p_stPreviousCeilObstacle)
	{
		p_stGiNormal = DNM_M_p_stObstacleGetNorm(p_stPreviousCeilObstacle);
		p_stGiContact = DNM_M_p_stObstacleGetContact(p_stPreviousCeilObstacle);
	}
	else
	{
		p_stGiNormal = &stVerticalVector;
	}

	MTH3D_M_vMulScalarVector ( &stNormalMove, MTH3D_M_xDotProductVector( &stMove, p_stGiNormal ), p_stGiNormal);
	MTH3D_M_vSubVector ( &stTangentMove, &stMove, &stNormalMove );
	MTH3D_M_vMulScalarVector ( &stVector, xNormalMove, p_stGiNormal);

	p_stDownTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_DownPosition );
	MTH3D_M_vCopyVector ( p_stDownTranslation, p_stPreviousTranslation );
	MTH3D_M_vAddVector ( p_stDownTranslation, p_stDownTranslation, &stTangentMove );
	MTH3D_M_vAddVector ( p_stDownTranslation, p_stDownTranslation, &stVector );

	p_stUpTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_UpPosition );
	MTH3D_M_vCopyVector ( p_stUpTranslation, p_stPreviousTranslation );
	MTH3D_M_vAddVector ( p_stUpTranslation, p_stUpTranslation, &stTangentMove );
	MTH3D_M_vSubVector ( p_stUpTranslation, p_stUpTranslation, &stVector );

	p_stGiObstacle = NULL;
	p_stSlideObstacle = NULL;
	p_stPreviousCeilObstacle = NULL;

	if(MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,p_stPOS_DownPosition,p_stPOS_UpPosition,TRUE))
	{
		MEC_fn_vDeleteGiBackFace (lObstacle,g_a_stObstacle,p_stDynamic,&stMove);

		for (lCounter=0; lCounter<lObstacle && (!p_stGiObstacle || !bGiFace); lCounter++)
		{
			p_stTmpObstacle = g_a_stObstacle + lCounter;
			if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
			{
				if ( (MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle), C_xDNM_GI_TYPE_GAME_MATERIAL)) && !(MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle), C_xDNM_NO_COLLISION_TYPE_GAME_MATERIAL)) && (MEC_fn_bCeilObstacle (p_stDynamic,p_stTmpObstacle)) )
				{
					if (!p_stGiObstacle)
						p_stGiObstacle = p_stTmpObstacle;
					if (!MEC_fn_bIsEdge(p_stTmpObstacle))
						bGiFace = TRUE;
				}
			}
		}

		if (p_stGiObstacle)
		{
			p_stGiNormal = DNM_M_p_stObstacleGetNorm(p_stGiObstacle);
			p_stGiContact = DNM_M_p_stObstacleGetContact(p_stGiObstacle);
		}

		for (lCounter1=0; lCounter1<lObstacle && !p_stSlideObstacle; lCounter1++)
		{
			p_stTmpObstacle = g_a_stObstacle + lCounter1;
			if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
			{
				if
				(
					!MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle), C_xDNM_GI_TYPE_GAME_MATERIAL)
				||	MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle), C_xDNM_NO_COLLISION_TYPE_GAME_MATERIAL)
				)
				{
					xDotProd = MTH3D_M_xDotProductVector ( DNM_M_p_stObstacleGetNorm(p_stTmpObstacle), p_stGiNormal );
					if (MTH_M_bLess(xDotProd,MTH_M_xConstFloatToReal(0.707f)))
					{
						MTH3D_M_vSubVector ( &stVector, DNM_M_p_stObstacleGetContact(p_stTmpObstacle), p_stGiContact );
						xDotProd = MTH3D_M_xDotProductVector ( &stVector, p_stGiNormal );
						if (MTH_M_bGreater ( xDotProd, MTH_M_xConstFloatToReal(-0.01f) ))
							p_stSlideObstacle = p_stTmpObstacle;
					}
				}
			}
		}

		if (p_stSlideObstacle && lCounter1>lCounter) lCounter=lCounter1;

		MEC_fn_vReportCollision (p_stDynamic,hSupObj,lObstacle,g_a_stObstacle,lCounter-1);

		if (p_stGiObstacle && MEC_fn_bIsEdge(p_stGiObstacle) && !p_stSlideObstacle && !bGiFace)
		{
			for ( lCounter1=0; lCounter1<lObstacle; lCounter1++ )
			{
				p_stTmpObstacle = g_a_stObstacle+lCounter1;

				if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
				{
					MTH3D_M_vSubVector ( &stVector, p_stGiContact, DNM_M_p_stObstacleGetContact(p_stTmpObstacle) );
					if (MEC_fn_bIsNullVector(&stVector))
					{
						lFace++;
					}
				}
			}

			if (lFace==1 && !MEC_fn_bIsDoubleEdge(p_stGiObstacle))
			{

				if (!DNM_M_bDynamicsIsMechanicChange(p_stDynamic)) DNM_M_vDynamicsSetStop (p_stDynamic,TRUE);
				MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);
				MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );

				if (DNM_M_bDynamicsIsCollisionReport(p_stDynamic))
					DNM_M_ulReportSetSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic),DNM_M_ulReportGetPrevSurfaceState (DNM_M_p_stDynamicsGetReport(p_stDynamic)) );
				return;
			}
		}

		if (p_stGiObstacle)
		{
			if(!p_stSlideObstacle)
			{
				MTH3D_M_vAddVector (&stVector, p_stUpTranslation, DNM_M_xObstacleGetTranslation (p_stGiObstacle));
				POS_fn_vSetTranslationVector ( hCurrentMatrix, &stVector );
			}
			else
			{

				if ( p_stSlideObstacle && MEC_fn_bIsCollide(p_stSlideObstacle) && (g_lCallCounter>2) )
				{
					MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lCounter);
					MTH3D_M_vAddVector (p_stCurrentTranslation, p_stUpTranslation, &stAdjustVector);
					MTH3D_M_vSubVector (&stVector, p_stCurrentTranslation, p_stPreviousTranslation);
					MTH3D_M_vSubVector (&stMove,&stMove,&stVector);
					MTH3D_M_vCopyVector (p_stPreviousTranslation,p_stCurrentTranslation);
				}
				else

					MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);

				MEC_fn_vWallObstacleManagement ( &stSlideMove, p_stDynamic, &stMove, DNM_M_p_stObstacleGetNorm(p_stGiObstacle), DNM_M_p_stObstacleGetNorm(p_stSlideObstacle), xDT, FALSE );

				if (!MEC_fn_bIsNullVector(&stSlideMove))
				{
					MEC_fn_vGiObstacleManagement (p_stDynamic, hSupObj, xDT);
					MEC_fn_vComputeSpeed (p_stDynamic,xDT);
					return;
				}
				else MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);
			}
		}
		else
		{
			if (p_stSlideObstacle)
			{

				if ( p_stSlideObstacle && MEC_fn_bIsCollide(p_stSlideObstacle) )
				{
					MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lCounter);
					MTH3D_M_vAddVector (p_stCurrentTranslation, p_stUpTranslation, &stAdjustVector);
					MTH3D_M_vSubVector (&stVector, p_stCurrentTranslation, p_stPreviousTranslation);
					MTH3D_M_vSubVector (&stMove,&stMove,&stVector);
					MTH3D_M_vCopyVector (p_stPreviousTranslation,p_stCurrentTranslation);
				}
				else

					MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);

				MEC_fn_vWallObstacleManagement ( &stSlideMove, p_stDynamic, &stMove, p_stGiNormal, DNM_M_p_stObstacleGetNorm(p_stSlideObstacle), xDT, FALSE );

				if (!MEC_fn_bIsNullVector(&stSlideMove))
				{
					MEC_fn_vGiObstacleManagement ( p_stDynamic, hSupObj, xDT );
					MEC_fn_vComputeSpeed (p_stDynamic,xDT);
					return;
				}
				else MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);
			}
			else
			{
				POS_fn_vCopyMatrix ( hCurrentMatrix, hPreviousMatrix );
				MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
				if (!DNM_M_bDynamicsIsMechanicChange(p_stDynamic)) DNM_M_vDynamicsSetStop ( p_stDynamic, TRUE );

				if (DNM_M_bDynamicsIsCollisionReport(p_stDynamic))
					DNM_M_ulReportSetSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic),DNM_M_ulReportGetPrevSurfaceState (DNM_M_p_stDynamicsGetReport(p_stDynamic)) );
				return;
			}
		}

		MEC_fn_vComputeSpeed (p_stDynamic,xDT);
		return;
	}

	POS_fn_vCopyMatrix ( hCurrentMatrix, hPreviousMatrix );
	MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
	if (!DNM_M_bDynamicsIsMechanicChange(p_stDynamic)) DNM_M_vDynamicsSetStop (p_stDynamic,TRUE);

	if (DNM_M_bDynamicsIsCollisionReport(p_stDynamic))
		DNM_M_ulReportSetSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic),DNM_M_ulReportGetPrevSurfaceState (DNM_M_p_stDynamicsGetReport(p_stDynamic)) );

	return;
}

void __cdecl MEC_fn_vClimbObstacleManagement ( struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, MTH_tdxReal xDT )
{
	long lObstacle;
	long lCounter=0;
	long lCounter1=0;
	long lCounter2=0;

	ACP_tdxBool bStop = FALSE;

	MTH_tdxReal xNormalMove;
	MTH_tdxReal	xSlope;
	MTH_tdxReal	xDotProd;
	MTH_tdxReal	xDotProdMin = MTH_C_ZERO;

	MTH3D_tdstVector *p_stX, *p_stY, *p_stZ;
	MTH3D_tdstVector *p_stCurrentTranslation;
	MTH3D_tdstVector *p_stPreviousTranslation;
	MTH3D_tdstVector *p_stBackTranslation;
	MTH3D_tdstVector *p_stFrontTranslation;
	MTH3D_tdstVector *p_stNormal;

	MTH3D_tdstVector stVector;
	MTH3D_tdstVector stAdjustVector;
	MTH3D_tdstVector stMove, stNormalMove, stTangentMove, stSlideMove;
	MTH3D_tdstVector stVerticalVector;
	MTH3D_tdstVector stSafeTranslation;
	MTH3D_tdstVector stNormMove;
	MTH3D_tdstVector stNormTangentMove;

	DNM_tdstMecObstacle *p_stTmpObstacle;
	DNM_tdstMecObstacle *p_stClimbObstacle, *p_stSlideObstacle;
	DNM_tdstMecObstacle *p_stEdgeObstacle;
	DNM_tdstMecObstacle *p_stGroundObstacle;

	POS_tdstCompletePosition a2_stPosition[2];
	POS_tdstCompletePosition *p_stPOS_BackPosition = a2_stPosition;
	POS_tdstCompletePosition *p_stPOS_FrontPosition = a2_stPosition+1;
 	POS_tdxHandleToPosition hCurrentMatrix, hPreviousMatrix;

	xSlope = C_xDNM_CLIMB_SLOPE_LIMIT;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);
	MTH3D_M_vSetVectorElements( &stVerticalVector, MTH_C_ZERO, MTH_C_ZERO, MTH_C_ONE );

	if (DNM_M_bDynamicsIsMechanicChange	(p_stDynamic))
	{
		p_stNormal = DNM_M_pDynamicsGetWallNormal (p_stDynamic);
		if (!MTH3D_M_bIsNullVector(p_stNormal))
			MEC_fn_vOrient ( p_stDynamic, p_stNormal );
	}

	POS_fn_vCopyMatrix(p_stPOS_FrontPosition, hCurrentMatrix);
	POS_fn_vCopyMatrix(p_stPOS_BackPosition, hCurrentMatrix);

	p_stCurrentTranslation = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	p_stPreviousTranslation = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	MTH3D_M_vSubVector (&stMove,p_stCurrentTranslation,p_stPreviousTranslation);

	if (!MEC_fn_bIsNullVector(&stMove))
	{	MTH3D_M_vNormalizeVector(&stNormMove,&stMove);	}
	else
		MTH3D_M_vNullVector(&stNormMove);

	g_lCallCounter++;
	if (g_lCallCounter>5)
	{

		MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);
		MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
		return;
	}

	POS_fn_vGetRotationVector ( hCurrentMatrix, &p_stX, &p_stY, &p_stZ );
	MTH3D_M_vMulScalarVector ( &stNormalMove, MTH3D_M_xDotProductVector( &stMove, DNM_M_pDynamicsGetWallNormal (p_stDynamic)), DNM_M_pDynamicsGetWallNormal (p_stDynamic));
	MTH3D_M_vSubVector ( &stTangentMove, &stMove, &stNormalMove );

	if (g_lCallCounter==1)
		MTH3D_M_vCopyVector ( &g_stFirstMove, &stTangentMove );

	if (!MEC_fn_bIsNullVector(&stTangentMove))
	{	MTH3D_M_vNormalizeVector(&stNormTangentMove,&stTangentMove);	}
	else
		MTH3D_M_vNullVector(&stNormTangentMove);

	if (DNM_M_bDynamicsIsMechanicChange	(p_stDynamic)) xNormalMove = C_xDNM_CLIMB_FIRST_NORMAL_MOVE;
	else xNormalMove = MTH_M_xMul ( xSlope, MTH3D_M_xNormVector(&stTangentMove) );

	if (MTH_M_bLess (xNormalMove,C_xDNM_CLIMB_DEFAULT_NORMAL_MOVE)) xNormalMove = C_xDNM_CLIMB_DEFAULT_NORMAL_MOVE;

	p_stBackTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_BackPosition );
	MTH3D_M_vAddVector ( p_stBackTranslation, p_stPreviousTranslation, &stTangentMove );
	MTH3D_M_vMulScalarVector (&stVector, xNormalMove, DNM_M_pDynamicsGetWallNormal (p_stDynamic));
	MTH3D_M_vAddVector ( p_stBackTranslation, p_stBackTranslation, &stVector );

	p_stFrontTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_FrontPosition );
	MTH3D_M_vAddVector ( p_stFrontTranslation, p_stPreviousTranslation, &stTangentMove );
	MTH3D_M_vSubVector ( p_stFrontTranslation, p_stFrontTranslation, &stVector );

	p_stClimbObstacle = NULL;
	p_stSlideObstacle = NULL;
	p_stEdgeObstacle = NULL;
	p_stGroundObstacle = NULL;

	if(MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,p_stPOS_BackPosition,p_stPOS_FrontPosition,TRUE))
	{

		MEC_fn_vDeleteClimbBackFace (lObstacle,g_a_stObstacle,p_stDynamic,&stNormTangentMove);

		for (lCounter=0; lCounter<lObstacle && !p_stClimbObstacle; lCounter++)
		{
			p_stTmpObstacle = g_a_stObstacle + lCounter;
			if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
			{
				if ( (MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle), C_xDNM_CLIMB_TYPE_GAME_MATERIAL)) && !(MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle), C_xDNM_NO_COLLISION_TYPE_GAME_MATERIAL)) && (MEC_fn_bWallObstacle (p_stDynamic,p_stTmpObstacle)) )
					p_stClimbObstacle = p_stTmpObstacle;
			}
		}

		for (lCounter=0; lCounter<lObstacle && !p_stGroundObstacle; lCounter++)
		{
			p_stTmpObstacle = g_a_stObstacle + lCounter;
			if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
			{
				if (MEC_fn_bGroundObstacle(p_stDynamic,p_stTmpObstacle))
				{
					p_stGroundObstacle = p_stTmpObstacle;
					MEC_fn_vReportCollision (p_stDynamic,hSupObj,1,p_stGroundObstacle,0);
				}
			}
		}

		if (p_stClimbObstacle)
		{
			bStop = FALSE;
			for ( lCounter1=0; lCounter1<lObstacle && !bStop; lCounter1++)
			{
				p_stTmpObstacle = g_a_stObstacle + lCounter1;
				if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
				{
					xDotProd = MTH3D_M_xDotProductVector ( DNM_M_p_stObstacleGetNorm(p_stTmpObstacle), DNM_M_p_stObstacleGetNorm(p_stClimbObstacle) );
					if (MTH_M_bLess(xDotProd,MTH_M_xConstFloatToReal(0.707f)))
					{
						MTH3D_M_vSubVector ( &stVector, DNM_M_p_stObstacleGetContact(p_stTmpObstacle), DNM_M_p_stObstacleGetContact(p_stClimbObstacle) );
						xDotProd = MTH3D_M_xDotProductVector ( &stVector, DNM_M_p_stObstacleGetNorm(p_stClimbObstacle) );
						if (MTH_M_bGreater ( xDotProd, MTH_M_xConstFloatToReal(0.1f) ))
						{
							xDotProd = MTH3D_M_xDotProductVector ( &stNormTangentMove, DNM_M_p_stObstacleGetNorm(p_stTmpObstacle));

							if
							(
								MEC_fn_bTypeOfGameMaterial ( DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle), C_xDNM_CLIMB_TYPE_GAME_MATERIAL )
							&&	!MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle), C_xDNM_NO_COLLISION_TYPE_GAME_MATERIAL)
							)
							{
								p_stSlideObstacle=NULL;
								bStop = TRUE;

							}
							else if (MTH_M_bLess(xDotProd,xDotProdMin))
							{
								xDotProdMin = xDotProd;
								p_stSlideObstacle = p_stTmpObstacle;
							}
						}
					}
				}
			}
		}

		if
		(
			p_stSlideObstacle
		&&	MEC_fn_bTypeOfGameMaterial ( DNM_M_hObstacleGetCollidedMaterial(p_stSlideObstacle), C_xDNM_CLIMB_TYPE_GAME_MATERIAL )
		&&	!MEC_fn_bTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(p_stSlideObstacle), C_xDNM_NO_COLLISION_TYPE_GAME_MATERIAL)
		&&  MEC_fn_bWallObstacle (p_stDynamic,p_stSlideObstacle)
		)
		{
			xDotProd = MTH3D_M_xDotProductVector ( DNM_M_p_stObstacleGetNorm(p_stSlideObstacle), DNM_M_p_stObstacleGetNorm(p_stClimbObstacle) );
			if (!MTH_M_bEqual(xDotProd,MTH_C_ZERO))
				p_stSlideObstacle = NULL;
		}

		if
		(
			DNM_M_bDynamicsIsCollisionReport(p_stDynamic)
		&& ( (DNM_M_ulReportGetPrevSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic)) & C_WOT_ulGround) != C_WOT_ulGround )
		&& !DNM_M_bDynamicsIsMechanicChange(p_stDynamic)
		&& MTH_M_bLessZero (MTH3D_M_xGetZofVector(&stTangentMove))
		)
		{
			for (lCounter2=0; lCounter2<lObstacle; lCounter2++)
			{
				p_stTmpObstacle = g_a_stObstacle + lCounter2;
				if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
				{
					if
					(
						!MEC_fn_bTypeOfGameMaterial (DNM_M_hObstacleGetCollidedMaterial(p_stTmpObstacle),C_xDNM_NO_COLLISION_TYPE_GAME_MATERIAL)
						&&	MEC_fn_bGroundObstacle(p_stDynamic,p_stTmpObstacle)
					)
					{
						MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);
						MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
						DNM_M_vDynamicsSetStop (p_stDynamic,TRUE);
						MEC_fn_vReportCollision (p_stDynamic,hSupObj,lObstacle,g_a_stObstacle,lCounter1-1);
						return;
					}
				}
			}
		}

		if (p_stSlideObstacle && lCounter1>lCounter) lCounter=lCounter1;

		MEC_fn_vReportCollision (p_stDynamic,hSupObj,lObstacle,g_a_stObstacle,lCounter-1);

		if (p_stClimbObstacle)
		{
			DNM_M_vDynamicsSetWallNormal ( p_stDynamic, DNM_M_p_stObstacleGetNorm(p_stClimbObstacle) );

			if(!p_stSlideObstacle)
			{
				if (!MEC_fn_bIsEdge(p_stClimbObstacle))
				{
					MTH3D_M_vAddVector (&stVector, p_stFrontTranslation, DNM_M_xObstacleGetTranslation (p_stClimbObstacle));
					POS_fn_vSetTranslationVector ( hCurrentMatrix, &stVector );
				}
				else
				{

					for (lCounter=0; lCounter<lObstacle && !p_stSlideObstacle; lCounter++)
					{
						p_stTmpObstacle = g_a_stObstacle + lCounter;
						if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
						{
							if ( MEC_fn_bWallObstacle ( p_stDynamic, p_stTmpObstacle ) && !MEC_fn_bIsEdge( p_stTmpObstacle ) )
								p_stSlideObstacle = p_stTmpObstacle;
						}
					}

					if (p_stSlideObstacle)
					{
						MTH3D_M_vAddVector (&stVector, p_stFrontTranslation, DNM_M_xObstacleGetTranslation (p_stSlideObstacle));
						POS_fn_vSetTranslationVector ( hCurrentMatrix, &stVector );
						p_stSlideObstacle = NULL;
					}
					else
					{
						MTH3D_M_vAddVector (&stVector, p_stFrontTranslation, DNM_M_xObstacleGetTranslation (p_stClimbObstacle));
						POS_fn_vSetTranslationVector ( hCurrentMatrix, &stVector );
					}
				}
			}
			else
			{
				if ( p_stSlideObstacle && MEC_fn_bIsCollide(p_stSlideObstacle) && ( (g_lCallCounter>2) || DNM_M_bDynamicsIsMechanicChange(p_stDynamic) ) )
				{
					MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lCounter-1);

					xDotProd = MTH3D_M_xDotProductVector (&stAdjustVector,DNM_M_p_stObstacleGetNorm(p_stClimbObstacle));
					MTH3D_M_vMulScalarVector (&stVector,xDotProd,DNM_M_p_stObstacleGetNorm(p_stClimbObstacle));
					MTH3D_M_vSubVector (&stAdjustVector,&stAdjustVector,&stVector);
					MTH3D_M_vAddVector (&stAdjustVector,&stAdjustVector,DNM_M_xObstacleGetTranslation (p_stClimbObstacle));

					MTH3D_M_vAddVector (&stSafeTranslation, p_stFrontTranslation, &stAdjustVector);
					MTH3D_M_vSubVector (&stVector, &stSafeTranslation, p_stPreviousTranslation);
					MTH3D_M_vSubVector (&stMove,&stMove,&stVector);

				}
				else

					MTH3D_M_vCopyVector (&stSafeTranslation,p_stPreviousTranslation);

				MTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);

				MEC_fn_vWallObstacleManagement ( &stSlideMove, p_stDynamic, &stMove, DNM_M_p_stObstacleGetNorm(p_stClimbObstacle), DNM_M_p_stObstacleGetNorm(p_stSlideObstacle), xDT, TRUE );

				xDotProd = MTH3D_M_xDotProductVector (&g_stFirstMove,&stSlideMove);

				if (!MEC_fn_bIsNullVector(&stSlideMove)&&MTH_M_bGreaterEqualZero(xDotProd))
				{
					MEC_fn_vClimbObstacleManagement (p_stDynamic, hSupObj, xDT);
					MEC_fn_vComputeSpeed (p_stDynamic,xDT);
					return;
				}
				else
					MTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);
			}
		}
		else
		{
			if (p_stSlideObstacle)
			{
				{
					MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lCounter);

					MTH3D_M_vAddVector (&stSafeTranslation, p_stFrontTranslation, &stAdjustVector);
					MTH3D_M_vSubVector (&stVector, &stSafeTranslation, p_stPreviousTranslation);
					MTH3D_M_vSubVector (&stMove,&stMove,&stVector);

				}

				MTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);

				MEC_fn_vWallObstacleManagement ( &stSlideMove, p_stDynamic, &stMove, p_stY, DNM_M_p_stObstacleGetNorm(p_stSlideObstacle), xDT, TRUE );

				xDotProd = MTH3D_M_xDotProductVector (&g_stFirstMove,&stSlideMove);
				if (MTH_M_bLessZero(xDotProd))
				{

					MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);
					MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
					return;
				}

				if (!MEC_fn_bIsNullVector(&stSlideMove))
				{
					MEC_fn_vClimbObstacleManagement ( p_stDynamic, hSupObj, xDT );
					MEC_fn_vComputeSpeed (p_stDynamic,xDT);
					return;
				}
				else
					MTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);
			}
			else
			{
				POS_fn_vCopyMatrix ( hCurrentMatrix, hPreviousMatrix );
				MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
				DNM_M_vDynamicsSetStop ( p_stDynamic, TRUE );

				if (DNM_M_bDynamicsIsCollisionReport(p_stDynamic))
					DNM_M_ulReportSetSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic),DNM_M_ulReportGetPrevSurfaceState (DNM_M_p_stDynamicsGetReport(p_stDynamic)) );
				return;
			}
		}

		if ( p_stClimbObstacle && !MEC_fn_bIsEdge(p_stClimbObstacle) )
		{
			p_stNormal = DNM_M_p_stObstacleGetNorm (p_stClimbObstacle);
			MTH3D_M_vSubVector (&stVector,p_stNormal,p_stY);
			if (!MEC_fn_bIsNullVector(&stVector))
				MEC_fn_vOrient ( p_stDynamic, p_stNormal );
		}

		MEC_fn_vComputeSpeed (p_stDynamic,xDT);
		return;
	}

	POS_fn_vCopyMatrix ( hCurrentMatrix, hPreviousMatrix );
	MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
	DNM_M_vDynamicsSetStop (p_stDynamic,TRUE);

	if (DNM_M_bDynamicsIsCollisionReport(p_stDynamic))
		DNM_M_ulReportSetSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic),DNM_M_ulReportGetPrevSurfaceState (DNM_M_p_stDynamicsGetReport(p_stDynamic)) );

	return;
}

void __cdecl MEC_fn_vGroundObstacleManagement ( struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, MTH_tdxReal xDT )
{
	long lObstacle, lObstacle2;
	long lCounter, lObstacleCounter;

	MTH_tdxReal xSlide;
	MTH_tdxReal xFactor;
	MTH_tdxReal xSpeedZ;

	POS_tdstCompletePosition a2_stPosition[2];
	POS_tdstCompletePosition *p_stPOS_DownPosition = a2_stPosition;
	POS_tdstCompletePosition *p_stPOS_UpPosition = a2_stPosition+1;
	POS_tdstCompletePosition stPreviousMatrix;
	POS_tdxHandleToPosition hCurrentMatrix, hPreviousMatrix;

	MTH3D_tdstVector stVector;
	MTH3D_tdstVector stUpVector, stDownVector;
	MTH3D_tdstVector stMove;
	MTH3D_tdstVector stVertical;
	MTH3D_tdstVector stNormalMove;
	MTH3D_tdstVector stTangentMove;
	MTH3D_tdstVector stAbsoluteTangentMove;
	MTH3D_tdstVector stAdjustVector, stAdjustVector1;
	MTH3D_tdstVector stPushVector;
	MTH3D_tdstVector stWallMove;
	MTH3D_tdstVector stSafeTranslation;
	MTH3D_tdstVector stNormalizeTangentMove;
	MTH_tdxReal xAngle;

	MTH3D_tdstVector *p_stCurrentTranslation;
	MTH3D_tdstVector *p_stPreviousTranslation;
	MTH3D_tdstVector *p_stUpTranslation;
	MTH3D_tdstVector *p_stDownTranslation;
	MTH3D_tdstVector *p_stNormal;

	ACP_tdxBool bStep;
	ACP_tdxBool bAdjust;
	ACP_tdxBool bFirstGround;
	ACP_tdxBool bOk = TRUE;
	ACP_tdxBool bWallCheck = FALSE;

	MTH_tdxReal xMinSlope;
	MTH_tdxReal xMaxSlope;
	MTH_tdxReal xDotProduct;
	MTH_tdxReal xNormTangentMove;
	MTH_tdxReal xWallDistance = MTH_C_InfinitPlus;
	MTH_tdxReal xTmpReal;

	DNM_tdstMecObstacle *p_stGroundObstacle, *p_stWallObstacle, *p_stTmpObstacle, *p_stWallEdgeObstacle, *p_stMobileObstacle;
	DNM_tdstObstacle *p_stObstacle;
	HIE_tdxHandleToSuperObject hSupObjCol;

	xMinSlope = MEC_fn_xMinSlope ( p_stDynamic);
	xMaxSlope = MEC_fn_xMaxSlope ( p_stDynamic);
	MTH3D_M_vSetVectorElements( &stVertical, MTH_C_ZERO, MTH_C_ZERO, MTH_C_ONE);
	MTH3D_M_vNullVector (&stAdjustVector);
	MTH3D_M_vNullVector (&stPushVector);
	p_stGroundObstacle = NULL;
	p_stWallObstacle = NULL;
	p_stWallEdgeObstacle = NULL;
	p_stObstacle = NULL;
	bAdjust =(g_lCallCounter==0);

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	if (DNM_M_bDynamicsIsCollisionReport(p_stDynamic))
		p_stObstacle = DNM_M_p_stReportGetGround (DNM_M_p_stDynamicsGetReport (p_stDynamic));

	POS_fn_vCopyMatrix(p_stPOS_DownPosition, hCurrentMatrix);
	POS_fn_vCopyMatrix(p_stPOS_UpPosition, hPreviousMatrix);

	if (fn_ucCollSetGetCollComputeFrequencySO(hSupObj)>1)
	{
		hPreviousMatrix = &stPreviousMatrix;
		POS_fn_vCopyMatrix (hPreviousMatrix,DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic));
		MEC_fn_vGetCollisionTranslation (p_stDynamic,hPreviousMatrix);
	}

	p_stCurrentTranslation = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	p_stPreviousTranslation = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	MTH3D_M_vSubVector (&stMove,p_stCurrentTranslation,p_stPreviousTranslation);

	if (DNM_M_bDynamicsIsMechanicChange(p_stDynamic) && !g_lCallCounter)
	{
		if (MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,hPreviousMatrix,hPreviousMatrix,TRUE))
		{
			MEC_fn_vDeleteBaseBackFace ( lObstacle,g_a_stObstacle, p_stDynamic );
			MEC_fn_vDeleteNullTranslationObstacle ( lObstacle, g_a_stObstacle );
			MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lObstacle);
			MTH3D_M_vAddVector (p_stPreviousTranslation,p_stPreviousTranslation,&stAdjustVector);
		}
	}

	g_lCallCounter++;
	if (g_lCallCounter>5)
	{
		DNM_M_vDynamicsSetForceSafeWalk (p_stDynamic,TRUE);

		if (MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,hPreviousMatrix,hPreviousMatrix,TRUE))
		{
			MEC_fn_vDeleteBaseBackFace ( lObstacle,g_a_stObstacle, p_stDynamic );
			MEC_fn_vDeleteNullTranslationObstacle ( lObstacle, g_a_stObstacle );
			MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lObstacle);
			MTH3D_M_vAddVector (p_stPreviousTranslation,p_stPreviousTranslation,&stAdjustVector);
		}

		MTH3D_M_vCopyVector (p_stCurrentTranslation,p_stPreviousTranslation);
		MTH3D_M_vNullVector ( DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic) );
		return;
	}

	p_stNormal = &stVertical;

	if (p_stObstacle && !DNM_M_bDynamicsIsMechanicChange(p_stDynamic))
	{
		p_stNormal = DNM_M_p_stObstacleGetNorm (p_stObstacle);
		if (MTH3D_M_bIsNullVector(p_stNormal))
		{
			p_stNormal = &stVertical;
		}
	}
	/* the retail compiler keeps the dot product on the x87 stack (53 bits): only its products
	 * by the normal are rounded, at their store (MTH/MTH_def.h; docs/DEVIATIONS.md 66) */
	{
		double dDotProduct = (double)stMove.xX * p_stNormal->xX + (double)stMove.xY * p_stNormal->xY
		                   + (double)stMove.xZ * p_stNormal->xZ;

		stNormalMove.xX = (MTH_tdxReal)(dDotProduct * p_stNormal->xX);
		stNormalMove.xY = (MTH_tdxReal)(dDotProduct * p_stNormal->xY);
		stNormalMove.xZ = (MTH_tdxReal)(dDotProduct * p_stNormal->xZ);
	}
	MTH3D_M_vSubVector (&stTangentMove,&stMove,&stNormalMove);

	xNormTangentMove = MTH3D_M_xNormVector(&stTangentMove);

	if (MTH_M_bGreater(xNormTangentMove,MTH_C_EpsilonPlus))
		MTH3D_M_vDivScalarVector ( &stNormalizeTangentMove, &stTangentMove, xNormTangentMove )
	else
		MTH3D_M_vNullVector ( &stNormalizeTangentMove );

	if (g_lCallCounter==1)
	{
		g_bHighSpeed = MTH_M_bGreater(xNormTangentMove,C_ulDNM_RAYMAN_ZDM_RADIUS) || DNM_M_bDynamicsIsForceSafeWalk(p_stDynamic) || DNM_M_bDynamicsIsMechanicChange(p_stDynamic);
		DNM_M_vDynamicsSetForceSafeWalk ( p_stDynamic, FALSE );
	}
	else if (!g_bHighSpeed)
	{
		if (DNM_M_bDynamicsIsForceSafeWalk(p_stDynamic))
			g_bHighSpeed = TRUE;
	}

	if (DNM_M_bDynamicsIsComplexSize(p_stDynamic) && MEC_fn_bIsPlatform(p_stDynamic))
	{
		MTH3D_M_vSubVector (&stAbsoluteTangentMove,p_stCurrentTranslation,POS_fn_p_stGetTranslationVector(DNM_M_p_stDynamicsGetAbsolutePreviousMatrix(p_stDynamic)));
		/* x87 stack, as above (docs/DEVIATIONS.md 66) */
		{
			double dDotProduct = (double)stAbsoluteTangentMove.xX * p_stNormal->xX + (double)stAbsoluteTangentMove.xY * p_stNormal->xY
			                   + (double)stAbsoluteTangentMove.xZ * p_stNormal->xZ;

			stVector.xX = (MTH_tdxReal)(dDotProduct * p_stNormal->xX);
			stVector.xY = (MTH_tdxReal)(dDotProduct * p_stNormal->xY);
			stVector.xZ = (MTH_tdxReal)(dDotProduct * p_stNormal->xZ);
		}
		MTH3D_M_vSubVector (&stAbsoluteTangentMove,&stAbsoluteTangentMove,&stVector);
	}
	else
		MTH3D_M_vCopyVector ( &stAbsoluteTangentMove, &stTangentMove );

	if ( MTH_M_bLess(xNormTangentMove,C_xDNM_NUL_MOVE) && MTH_M_bGreater(MTH3D_M_xNormVector(&stNormalMove),C_xDNM_NUL_MOVE) && ( !DNM_M_bDynamicsIsComplexSize(p_stDynamic) || !MEC_fn_bIsPlatform(p_stDynamic) ) && !DNM_M_bDynamicsIsMechanicChange(p_stDynamic) )
	{
		MEC_fn_vBaseObstacleManagement ( p_stDynamic, hSupObj, xDT );

		if (DNM_M_ulReportGetSurfaceState(&g_stReport)&C_WOT_ulGround)
		{
			p_stGroundObstacle = DNM_M_p_stReportGetGround (&g_stReport);
			xSlide = MEC_fn_xGetSlide (p_stDynamic,p_stGroundObstacle);
			if (MTH_M_bEqual(xSlide,MTH_C_ZERO)) DNM_M_vDynamicsSetNoGravity (p_stDynamic,TRUE);
		}

		return;
	}

	xSpeedZ = MTH_M_xMul ( MTH3D_M_xGetZofVector (DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic)), xDT );

	xFactor = MTH_M_xMul (xMinSlope, xNormTangentMove);
	if (MTH_M_bGreater (xFactor,MTH_M_xNeg(C_xDNM_ON_GROUND_DEFAULT_NORMAL_MOVE))) xFactor = MTH_M_xNeg(C_xDNM_ON_GROUND_DEFAULT_NORMAL_MOVE);

	if (DNM_M_bDynamicsIsMechanicChange(p_stDynamic))
		if (MTH_M_bGreater (xFactor,xSpeedZ)) xFactor = xSpeedZ;

	p_stDownTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_DownPosition );
	MTH3D_M_vCopyVector ( p_stDownTranslation, p_stPreviousTranslation);
	MTH3D_M_vAddVector (p_stDownTranslation,p_stDownTranslation,&stTangentMove);
	MTH3D_M_vMulScalarVector (&stDownVector,xFactor,p_stNormal);
	MTH3D_M_vAddVector (p_stDownTranslation,p_stDownTranslation,&stDownVector);

	lObstacle2 = 0;
	if (g_bHighSpeed)
	{
		p_stUpTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_UpPosition );
		MTH3D_M_vCopyVector ( p_stUpTranslation, p_stPreviousTranslation);
		MTH3D_M_vAddVector (p_stUpTranslation,p_stUpTranslation,&stTangentMove);

		if (MEC_fn_bCollision(&lObstacle2,g_a_stObstacle,p_stDynamic,hSupObj,hPreviousMatrix,p_stPOS_UpPosition,TRUE))
		{
			for (lCounter=0; lCounter<lObstacle2; lCounter++)
			{
				p_stTmpObstacle = g_a_stObstacle+lCounter;
				if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
				{
					if (!MEC_fn_bWallObstacle(p_stDynamic,p_stTmpObstacle))
						MEC_fn_vInvalidateObstacle (p_stTmpObstacle);
				}
			}
		}
	}

	xFactor = MTH_M_xMul (xMaxSlope, xNormTangentMove);
	if (MTH_M_bLess (xFactor,C_xDNM_ON_GROUND_DEFAULT_NORMAL_MOVE)) xFactor = C_xDNM_ON_GROUND_DEFAULT_NORMAL_MOVE;

	p_stUpTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_UpPosition );
	MTH3D_M_vCopyVector ( p_stUpTranslation, p_stPreviousTranslation);
	MTH3D_M_vAddVector (p_stUpTranslation,p_stUpTranslation,&stTangentMove);
	MTH3D_M_vMulScalarVector (&stUpVector,xFactor,p_stNormal);
	MTH3D_M_vAddVector (p_stUpTranslation,p_stUpTranslation,&stUpVector);

	COL_g_lMaxNumberOfCollisions = COL_C_xMaxNumberOfCollisions - lObstacle2;
	MEC_fn_bCollision(&lObstacle,g_a_stObstacle+lObstacle2,p_stDynamic,hSupObj,p_stPOS_UpPosition,p_stPOS_DownPosition,TRUE);
	lObstacle += lObstacle2;
	COL_g_lMaxNumberOfCollisions = COL_C_xMaxNumberOfCollisions;

	if (lObstacle)
	{
		/* 0x436610 */
		p_stGroundObstacle = MEC_fn_pSelectGround (p_stDynamic,lObstacle-lObstacle2,g_a_stObstacle+lObstacle2,&stTangentMove,&bFirstGround);

		if (p_stGroundObstacle)
			{

				bStep = MEC_fn_bDetectStep (p_stDynamic, lObstacle-lObstacle2, g_a_stObstacle+lObstacle2, p_stGroundObstacle, &stAbsoluteTangentMove );
			}
			else
				bStep = FALSE;

			if (!bStep && (g_lCallCounter==1)) MEC_fn_vEdgeAnalysis (p_stDynamic, lObstacle-lObstacle2, g_a_stObstacle+lObstacle2, p_stGroundObstacle);

			if (bFirstGround) MEC_fn_vDeleteWallEdge (lObstacle, g_a_stObstacle, p_stDynamic);
			MEC_fn_vDeleteUnderGroundWall (lObstacle, g_a_stObstacle, p_stDynamic,p_stGroundObstacle);

			MEC_fn_vDeleteOnGroundBackFace (lObstacle, g_a_stObstacle, p_stDynamic, &stAbsoluteTangentMove, p_stGroundObstacle );

			if (MEC_fn_bMainActor(hSupObj) && (g_lCallCounter==1))
				MEC_fn_vCrashAnalysis ( p_stDynamic,lObstacle, g_a_stObstacle );

			p_stWallObstacle = NULL;
			p_stMobileObstacle = NULL;
			lObstacleCounter = 0;

			if (lObstacle2)
			{
				for (lCounter=0; lCounter<lObstacle2; lCounter++)
				{
					p_stTmpObstacle = g_a_stObstacle+lCounter;
					if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
					{
						if ( MEC_fn_bIsCollide(p_stTmpObstacle) && !MEC_fn_bGroundObstacle(p_stDynamic,p_stTmpObstacle) )
							bWallCheck = TRUE;
					}
				}
			}

			for (lCounter=0; lCounter<lObstacle; lCounter++)
			{
				p_stTmpObstacle = g_a_stObstacle+lCounter;
				if (MEC_fn_bIsObstacleValid(p_stTmpObstacle))
				{
					if (MEC_fn_bGroundObstacle (p_stDynamic,p_stTmpObstacle))
					{
						if (p_stGroundObstacle==p_stTmpObstacle)
							lObstacleCounter = lCounter;
					}
					else
					{
						if ( ((DNM_M_eObstacleGetType(p_stTmpObstacle)&DNM_ObsType_Mobile)==DNM_ObsType_Mobile) && !p_stMobileObstacle )
						{
							hSupObjCol = DNM_M_p_stObstacleGetObject (p_stTmpObstacle);

						if (HIE_fn_bIsSuperObjectValid(hSupObjCol))
						{
							hSupObjCol = MEC_fn_hGetFatherActor (hSupObjCol);

							if ((fn_ulStandardGameGetCustomBitsSO(hSupObjCol) & C_ulDNM_CAN_PUSH_RAYMAN_CUSTOM_BIT) == C_ulDNM_CAN_PUSH_RAYMAN_CUSTOM_BIT)
							{
								if (!MEC_fn_bGroundObstacle(p_stDynamic,p_stTmpObstacle))
									p_stMobileObstacle = p_stTmpObstacle;
								if (MEC_fn_bCeilObstacle(p_stDynamic,p_stTmpObstacle) && (g_lCallCounter==1))
									MEC_fn_vInvalidateObstacle (p_stTmpObstacle);
							}
						}
					}

					if (MEC_fn_bWallObstacle (p_stDynamic,p_stTmpObstacle))
					{
						MTH3D_M_vSubVector ( &stVector, DNM_M_p_stObstacleGetContact(p_stTmpObstacle), p_stPreviousTranslation );
						/* the retail compiler compares the square distance on the x87 stack (53 bits)
						 * with the stored (rounded) nearest one and rounds it only at the store: of two walls
						 * at the same contact the later one can win (MTH/MTH_def.h; docs/DEVIATIONS.md 42) */
						{
							double dWallDistance = (double)MTH3D_M_xGetXofVector(&stVector) * MTH3D_M_xGetXofVector(&stVector)
							                     + (double)MTH3D_M_xGetYofVector(&stVector) * MTH3D_M_xGetYofVector(&stVector);

							if (dWallDistance < xWallDistance)
							{
								p_stWallObstacle = p_stTmpObstacle;
								lObstacleCounter = lCounter;
								xWallDistance = (MTH_tdxReal)dWallDistance;
							}
						}
					}
					else
					{

						if (!p_stWallObstacle)
						{
							p_stWallObstacle = p_stTmpObstacle;
							lObstacleCounter = lCounter;
						}
					}
				}
			}
		}

		MEC_fn_vReportCollision (p_stDynamic,hSupObj,lObstacle,g_a_stObstacle,lObstacleCounter);

		if (DNM_M_bDynamicsIsCanFall(p_stDynamic) && DNM_M_bDynamicsIsNeverFall(p_stDynamic) && !p_stWallObstacle)
		{
			MTH3D_M_vAddVector (p_stCurrentTranslation,p_stPreviousTranslation,&stTangentMove);
			MEC_fn_vComputeSpeed (p_stDynamic,xDT);
			return;
		}

		if (p_stGroundObstacle)
		{
			xSlide = MEC_fn_xGetSlide (p_stDynamic,p_stGroundObstacle);
			if (MTH_M_bEqual(xSlide,MTH_C_ZERO)) DNM_M_vDynamicsSetNoGravity (p_stDynamic,TRUE);

			if(!p_stWallObstacle)
			{

				MTH3D_M_vAddVector (&stVector, p_stDownTranslation, DNM_M_xObstacleGetTranslation (p_stGroundObstacle));
				POS_fn_vSetTranslationVector ( hCurrentMatrix, &stVector );

				if ( (g_lCallCounter==1) && ( DNM_M_bDynamicsIsCollisionReport(p_stDynamic) && ((DNM_M_ulReportGetPrevSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic))&C_WOT_ulWall)!=C_WOT_ulWall) ))
					DNM_M_vDynamicsSetWallAdjust(p_stDynamic,TRUE);
			}
			else
			{
				if ( p_stMobileObstacle && (g_lCallCounter==1) )
				{

					MTH3D_tdstVector stGroundNormal;

					DNM_M_vDynamicsSetForceSafeWalk (p_stDynamic,TRUE);
					MTH3D_M_vCopyVector (&stGroundNormal, DNM_M_p_stObstacleGetNorm(p_stGroundObstacle));
					p_stMobileObstacle = NULL;

					if(MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,hPreviousMatrix,hPreviousMatrix,TRUE))
					{
						MEC_fn_vDeleteBaseBackFace ( lObstacle,g_a_stObstacle, p_stDynamic );
						MEC_fn_vDeleteNullTranslationObstacle ( lObstacle, g_a_stObstacle );

						for (lCounter=0; lCounter<lObstacle && !p_stMobileObstacle; lCounter++)
						{
							p_stTmpObstacle = g_a_stObstacle + lCounter;
							if ( MEC_fn_bIsObstacleValid(p_stTmpObstacle) && ((DNM_M_eObstacleGetType(p_stTmpObstacle)&DNM_ObsType_Mobile)==DNM_ObsType_Mobile) )
								p_stMobileObstacle = p_stTmpObstacle;
						}

						if (p_stMobileObstacle)
						{
							xDotProduct = MTH_M_xSub ( MTH3D_M_xDotProductVector (DNM_M_xObstacleGetTranslation(p_stMobileObstacle),&stGroundNormal), MTH_M_xConstFloatToReal(0.001f) );
							MTH3D_M_vMulScalarVector (&stVector,xDotProduct,&stGroundNormal);
							MTH3D_M_vSubVector (&stVector,DNM_M_xObstacleGetTranslation(p_stMobileObstacle),&stVector);
							MTH3D_M_vAddVector ( p_stCurrentTranslation, p_stPreviousTranslation, &stVector );

							if(MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,hPreviousMatrix,hCurrentMatrix,TRUE))
							{
								MEC_fn_vDeleteBaseBackFace ( lObstacle,g_a_stObstacle, p_stDynamic );
								MEC_fn_vDeleteNullTranslationObstacle ( lObstacle, g_a_stObstacle );
								MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lObstacle);
								MTH3D_M_vAddVector ( p_stPreviousTranslation, p_stCurrentTranslation, &stAdjustVector );
								MTH3D_M_vAddVector ( p_stCurrentTranslation, p_stPreviousTranslation, &stMove );
							}
						}
					}

					if (!MEC_fn_bIsNullVector(&stMove))
						MEC_fn_vGroundObstacleManagement ( p_stDynamic, hSupObj, xDT );
				}
				else
				{
					if (DNM_M_bDynamicsIsWallAdjust(p_stDynamic) && ( DNM_M_bDynamicsIsCollisionReport(p_stDynamic) && ((DNM_M_ulReportGetPrevSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic))&C_WOT_ulWall)!=C_WOT_ulWall) ) )
					{
						bWallCheck=TRUE;
						DNM_M_vDynamicsSetWallAdjust(p_stDynamic,FALSE);
					}

					DNM_M_vDynamicsSetForceSafeWalk (p_stDynamic,TRUE);

					if ( p_stWallObstacle && ( DNM_M_bDynamicsIsMechanicChange(p_stDynamic) || (DNM_M_bDynamicsIsComplexSize(p_stDynamic) && MEC_fn_bIsPlatform(p_stDynamic)) || bWallCheck ) && MEC_fn_bIsCollide(p_stWallObstacle) && MTH_M_bEqualZero(xSlide) )
					{
						bOk = MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle-lObstacle2, g_a_stObstacle+lObstacle2, lObstacle-lObstacle2);
						if (lObstacle2)
						{
							bOk |= MEC_fn_vComputeAdjustVector (&stAdjustVector1, p_stDynamic, lObstacle2, g_a_stObstacle, lObstacle2);
						}
						else
						{
							MTH3D_M_vNullVector (&stAdjustVector1);
						}

						if ( !lObstacle2 || MEC_fn_bIsNullVector(&stAdjustVector) || MEC_fn_bIsNullVector(&stAdjustVector1) )
						{
							MTH3D_M_vAddVector ( &stAdjustVector, &stAdjustVector, &stAdjustVector1 );
						}
						else
						{
							MTH3D_M_vNormalizeVector ( &stVector, &stAdjustVector1 );
							xDotProduct = MTH3D_M_xDotProductVector (&stAdjustVector,&stVector);
							if (MTH_M_bLess(xDotProduct,MTH3D_M_xNormVector(&stAdjustVector1)))
							{
								MTH3D_M_vMulScalarVector (&stVector,xDotProduct,&stVector);
								MTH3D_M_vSubVector (&stAdjustVector,&stAdjustVector,&stVector);
								MTH3D_M_vAddVector (&stAdjustVector,&stAdjustVector,&stAdjustVector1);
							}
						}

						/* 0x0043C6BD */
						if (!DNM_M_bDynamicsIsSwim(p_stDynamic) && !DNM_M_bDynamicsIsMechanicChange(p_stDynamic))
						{
							xDotProduct = MTH3D_M_xDotProductVector (&stAdjustVector,DNM_M_p_stObstacleGetNorm(p_stGroundObstacle));
							MTH3D_M_vMulScalarVector (&stVector,xDotProduct,DNM_M_p_stObstacleGetNorm(p_stGroundObstacle));
							MTH3D_M_vSubVector (&stAdjustVector,&stAdjustVector,&stVector);
							MTH3D_M_vAddVector (&stAdjustVector,&stAdjustVector,DNM_M_xObstacleGetTranslation (p_stGroundObstacle));

							if (MTH_M_bGreater(MTH3D_M_xGetZofVector(DNM_M_p_stObstacleGetNorm(p_stWallObstacle)),MTH_M_xConstFloatToReal(0.5f)))
							{
								MTH3D_tdstVector stContactVector;

								MTH3D_M_vSubVector (&stContactVector,DNM_M_p_stObstacleGetContact(p_stWallObstacle),DNM_M_p_stObstacleGetContact(p_stGroundObstacle));
								xAngle = MTH_M_xACos(MTH3D_M_xDotProductVector (DNM_M_p_stObstacleGetNorm(p_stWallObstacle),DNM_M_p_stObstacleGetNorm(p_stGroundObstacle)));
								xTmpReal = MTH_M_xDiv ( MTH3D_M_xDotProductVector (DNM_M_p_stObstacleGetNorm(p_stGroundObstacle),&stContactVector), MTH_M_xTan(xAngle) );
								xDotProduct = MTH3D_M_xDotProductVector (DNM_M_p_stObstacleGetNorm(p_stWallObstacle),DNM_M_p_stObstacleGetNorm(p_stGroundObstacle));
								MTH3D_M_vMulScalarVector (&stVector,xDotProduct,DNM_M_p_stObstacleGetNorm(p_stGroundObstacle));
								MTH3D_M_vSubVector (&stVector,DNM_M_p_stObstacleGetNorm(p_stWallObstacle),&stVector);
								if (!MEC_fn_bIsNullVector(&stVector))
								{	MTH3D_M_vNormalizeVector (&stVector,&stVector);	}
								else
									MTH3D_M_vNullVector (&stVector);
								MTH3D_M_vMulScalarVector (&stVector,xTmpReal,&stVector);
								MTH3D_M_vAddVector (&stAdjustVector,&stAdjustVector,&stVector);
							}
						}

						MTH3D_M_vAddVector (&stSafeTranslation,  p_stDownTranslation, &stAdjustVector);
						MTH3D_M_vSubVector (&stVector, &stSafeTranslation, p_stPreviousTranslation);
						MTH3D_M_vSubVector (&stMove,&stMove,&stVector);
					}
					else

						MTH3D_M_vCopyVector (&stSafeTranslation,p_stPreviousTranslation);

					MTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);

					MEC_fn_vWallObstacleManagement ( &stWallMove, p_stDynamic, &stMove, DNM_M_p_stObstacleGetNorm(p_stGroundObstacle), DNM_M_p_stObstacleGetNorm(p_stWallObstacle), xDT, FALSE );

					if (bOk && !(DNM_M_bDynamicsIsComplexSize(p_stDynamic) && MEC_fn_bIsPlatform(p_stDynamic)))
					{
						MTH3D_M_vSubVector ( &stVector, &stMove, &stWallMove );
						{
							if (!MEC_fn_bIsNullVector(&stWallMove))
								MEC_fn_vGroundObstacleManagement (p_stDynamic, hSupObj, xDT);
							else
							{

								MTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);
							}
						}
					}
					else
					{
						if (MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,hCurrentMatrix,hCurrentMatrix,TRUE))
						{
							MEC_fn_vDeleteBaseBackFace ( lObstacle,g_a_stObstacle, p_stDynamic );
							MEC_fn_vDeleteNullTranslationObstacle ( lObstacle, g_a_stObstacle );

							for (lCounter=0; lCounter<lObstacle; lCounter++)
							{
								p_stTmpObstacle = g_a_stObstacle + lCounter;
								if ( MEC_fn_bIsObstacleValid(p_stTmpObstacle) && ((DNM_M_eObstacleGetType(p_stTmpObstacle)&DNM_ObsType_Mobile)==DNM_ObsType_Mobile) && !p_stMobileObstacle && DNM_M_p_stObstacleGetObject(p_stTmpObstacle) )
								{
									hSupObjCol = MEC_fn_hGetFatherActor ((HIE_tdstSuperObject *)DNM_M_p_stObstacleGetObject (p_stTmpObstacle));
									if ( ((fn_ulStandardGameGetCustomBitsSO(hSupObjCol) & C_ulDNM_CAN_PUSH_RAYMAN_CUSTOM_BIT) == C_ulDNM_CAN_PUSH_RAYMAN_CUSTOM_BIT) && MEC_fn_bCeilObstacle(p_stDynamic,p_stTmpObstacle) )
										MEC_fn_vInvalidateObstacle (p_stTmpObstacle);
								}
							}
							MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle, g_a_stObstacle, lObstacle);
							MTH3D_M_vAddVector (p_stCurrentTranslation,p_stCurrentTranslation,&stAdjustVector);
						}

						MEC_fn_vComputeSpeed (p_stDynamic,xDT);
						return;
					}
				}
			}
		}
		else
		{
			if ( p_stWallObstacle )
			{
				if ( DNM_M_bDynamicsIsCollisionReport(p_stDynamic) && ((DNM_M_ulReportGetPrevSurfaceState(DNM_M_p_stDynamicsGetReport(p_stDynamic))&C_WOT_ulWall)!=C_WOT_ulWall) )
					bWallCheck=TRUE;

				MEC_fn_vComputeAdjustVector (&stAdjustVector, p_stDynamic, lObstacle-lObstacle2, g_a_stObstacle+lObstacle2, lObstacle-lObstacle2);
				if (lObstacle2)
					MEC_fn_vComputeAdjustVector (&stAdjustVector1, p_stDynamic, lObstacle2, g_a_stObstacle, lObstacle2);
				else
					MTH3D_M_vNullVector (&stAdjustVector1);

				if ( !lObstacle2 || MEC_fn_bIsNullVector(&stAdjustVector) || MEC_fn_bIsNullVector(&stAdjustVector1) )
				{
					MTH3D_M_vAddVector ( &stAdjustVector, &stAdjustVector, &stAdjustVector1 );
				}
				else
				{
					MTH3D_M_vNormalizeVector ( &stVector, &stAdjustVector1 );
					xDotProduct = MTH3D_M_xDotProductVector (&stAdjustVector,&stVector);
					if (MTH_M_bLess(xDotProduct,MTH3D_M_xNormVector(&stAdjustVector1)))
					{
						MTH3D_M_vMulScalarVector (&stVector,xDotProduct,&stVector);
						MTH3D_M_vSubVector (&stAdjustVector,&stAdjustVector,&stVector);
						MTH3D_M_vAddVector (&stAdjustVector,&stAdjustVector,&stAdjustVector1);
					}
				}

				MTH3D_M_vAddVector (&stSafeTranslation,  p_stDownTranslation, &stAdjustVector);

				MTH3D_M_vSubVector (&stVector, &stSafeTranslation, p_stPreviousTranslation);
				MTH3D_M_vSubVector (&stMove,&stMove,&stVector);

				DNM_M_vDynamicsSetForceSafeWalk (p_stDynamic,TRUE);

				MTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);

				MEC_fn_vWallObstacleManagement ( &stWallMove, p_stDynamic, &stMove, p_stNormal, DNM_M_p_stObstacleGetNorm(p_stWallObstacle), xDT, FALSE );

				if (!MEC_fn_bIsNullVector(&stWallMove)) MEC_fn_vGroundObstacleManagement ( p_stDynamic, hSupObj, xDT );
				else
					MTH3D_M_vCopyVector (p_stCurrentTranslation,&stSafeTranslation);
			}
			else
			{
				DNM_M_vDynamicsSetForceSafeWalk (p_stDynamic,TRUE);

				if ( MTH_M_bGreater(MTH3D_M_xNormVector(&stNormalMove),C_ulDNM_RAYMAN_ZDM_RADIUS) && MTH_M_bLessZero(MTH3D_M_xGetZofVector(&stNormalMove)) )
					POS_fn_vCopyMatrix ( hCurrentMatrix, p_stPOS_DownPosition );

				if (DNM_M_bDynamicsIsNeverFall(p_stDynamic))
					MTH3D_M_vAddVector (p_stCurrentTranslation,p_stPreviousTranslation,&stTangentMove);

				if (g_lCallCounter>1)
					POS_fn_vCopyMatrix ( hCurrentMatrix, hPreviousMatrix );

				DNM_M_vDynamicsSetStop (p_stDynamic,FALSE);
			}
		}

		MEC_fn_vComputeSpeed (p_stDynamic,xDT);
		return;
	}
	DNM_M_vDynamicsSetForceSafeWalk (p_stDynamic,TRUE);

	if ( MTH_M_bGreater(MTH3D_M_xNormVector(&stNormalMove),C_ulDNM_RAYMAN_ZDM_RADIUS) && MTH_M_bLessZero(MTH3D_M_xGetZofVector(&stNormalMove)) )
		POS_fn_vCopyMatrix ( hCurrentMatrix, p_stPOS_DownPosition );

	if (DNM_M_bDynamicsIsNeverFall(p_stDynamic))
		MTH3D_M_vAddVector (p_stCurrentTranslation,p_stPreviousTranslation,&stTangentMove);

	if (g_lCallCounter>1)
		POS_fn_vCopyMatrix ( hCurrentMatrix, hPreviousMatrix );

	DNM_M_vDynamicsSetStop (p_stDynamic,FALSE);
	MEC_fn_vComputeSpeed (p_stDynamic,xDT);
	return;
}

void __cdecl MEC_fn_vGroundGuess (DNM_tdstDynamics *p_stDynamic, MTH_tdxReal xDT)
{
	POS_tdxHandleToPosition hCurrentMatrix, hPreviousMatrix;
	MTH3D_tdstVector* p_stNormal;
	MTH3D_tdstVector *p_stCurrentTranslation, *p_stPreviousTranslation;
	MTH3D_tdstVector stMove, stVector;
	MTH_tdxReal xDotProd;

	p_stNormal = DNM_M_pDynamicsGetGroundNormal (p_stDynamic);
	if (MTH3D_M_bIsNullVector(p_stNormal)) return;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	p_stCurrentTranslation = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	p_stPreviousTranslation = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	MTH3D_M_vSubVector (&stMove,p_stCurrentTranslation,p_stPreviousTranslation);

	xDotProd = MTH3D_M_xDotProductVector (&stMove,p_stNormal);
	MTH3D_M_vNormalizeVector (&stVector,p_stNormal);
	MTH3D_M_vMulScalarVector (&stVector,xDotProd,&stVector);
	MTH3D_M_vSubVector (&stMove,&stMove,&stVector);

	MTH3D_M_vAddVector (p_stCurrentTranslation,p_stPreviousTranslation,&stMove);
	MEC_fn_vComputeSpeed (p_stDynamic,xDT);
}

void __cdecl MEC_fn_vSpiderObstacleManagement( struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, MTH_tdxReal xDT )
{
	long lObstacle;
	long lCounter;
	DNM_tdstMecObstacle *p_stObstacle, *p_stTmpObstacle;
	MTH_tdxReal xNormalMove;
	MTH3D_tdstVector stVector;

	POS_tdstCompletePosition a2_stPosition[2];
	POS_tdstCompletePosition *p_stPOS_StartPosition = a2_stPosition;
	POS_tdstCompletePosition *p_stPOS_EndPosition = a2_stPosition+1;
 	POS_tdxHandleToPosition hCurrentMatrix, hPreviousMatrix;
	MTH3D_tdstVector *p_stCurrentTranslation;
	MTH3D_tdstVector *p_stPreviousTranslation;
	MTH3D_tdstVector *p_stStartTranslation;
	MTH3D_tdstVector *p_stEndTranslation;
	MTH3D_tdstVector stMove;
	MTH3D_tdstVector *p_stX, *p_stY, *p_stZ;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	POS_fn_vCopyMatrix(p_stPOS_StartPosition, hCurrentMatrix);
	POS_fn_vCopyMatrix(p_stPOS_EndPosition, hCurrentMatrix);

	p_stCurrentTranslation = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	p_stPreviousTranslation = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	MTH3D_M_vSubVector (&stMove,p_stCurrentTranslation,p_stPreviousTranslation);

	POS_fn_vGetRotationVector ( hCurrentMatrix, &p_stX, &p_stY, &p_stZ );
	xNormalMove = MTH_M_xMul ( C_xDNM_SPIDER_SLOPE_LIMIT, MTH3D_M_xNormVector(&stMove) );
	if (MTH_M_bLess (xNormalMove,C_xDNM_SPIDER_DEFAULT_NORMAL_MOVE))
		xNormalMove = C_xDNM_SPIDER_DEFAULT_NORMAL_MOVE;

	p_stStartTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_StartPosition );
	MTH3D_M_vMulScalarVector (&stVector, xNormalMove, p_stZ);
	MTH3D_M_vAddVector ( p_stStartTranslation, p_stCurrentTranslation, &stVector );

	p_stEndTranslation = POS_fn_p_stGetTranslationVector ( p_stPOS_EndPosition );
	MTH3D_M_vMulScalarVector (&stVector, xNormalMove, p_stZ);
	MTH3D_M_vSubVector ( p_stEndTranslation, p_stCurrentTranslation, &stVector );

	if(MEC_fn_bCollision(&lObstacle,g_a_stObstacle,p_stDynamic,hSupObj,p_stPOS_StartPosition,p_stPOS_EndPosition,TRUE))
	{
		MTH3D_tdstVector* p_stNormal;
		MTH3D_tdstVector stRotationAxis;

		MEC_fn_vComputeAdjustVector (&stVector, p_stDynamic, lObstacle, g_a_stObstacle, lObstacle);
		MTH3D_M_vAddVector (p_stCurrentTranslation,p_stEndTranslation,&stVector);

		p_stObstacle = NULL;
		for (lCounter=0; lCounter<lObstacle && !p_stObstacle; lCounter++)
		{
			p_stTmpObstacle = g_a_stObstacle + lCounter;
			if (MEC_fn_bIsObstacleValid(p_stTmpObstacle)) p_stObstacle = p_stTmpObstacle;
		}

		POS_fn_vGetRotationVector ( hCurrentMatrix, &p_stX, &p_stY, &p_stZ );
		p_stNormal = DNM_M_p_stObstacleGetNorm (p_stObstacle);

		MTH3D_M_vCrossProductVectorWithoutBuffer (&stRotationAxis, p_stY, p_stZ);
		MTH3D_M_vCopyVector ( p_stZ, p_stNormal );
		MTH3D_M_vCrossProductVectorWithoutBuffer (p_stY, p_stZ, &stRotationAxis);
		MTH3D_M_vCrossProductVectorWithoutBuffer (p_stX, p_stY, p_stZ);
		MEC_fn_vUpdateMatrix ( p_stDynamic, hCurrentMatrix );

		MEC_fn_vReportCollision (p_stDynamic,hSupObj,lObstacle,g_a_stObstacle,lObstacle-1);
		MEC_fn_vComputeSpeed (p_stDynamic,xDT);
		return;
	}

	MEC_fn_vComputeSpeed (p_stDynamic,xDT);
}

#include "MEC/DNMObsta.h"
#include "MEC/DNMRepor.h"
