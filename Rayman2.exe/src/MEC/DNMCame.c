#include "PCS/PCS_Prt.h"
#include <stddef.h>

#include "MEC/MecBase.h"
#include "MEC/MECTools.h"
#include "Safe.h"
#include "MEC.h"
#include "SPO.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH_fx19.h"
#include "MTH/MTH3D.h"
#include "POS.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"

#include "MEC/MECCol.h"
#include "GAM/Collisio.h"

#include "MEC/DNMMth.h"
#include "GAM.h"

#include "MEC/dnmcame.h"

#include "MEC/DNMSurSt.h"

#include "MEC/macdpid.h"
#include "MEC/ParsData.h"
#include "MEC/DNMRepor.h"
#include "MEC/dnmdynam.h"

#define	MYH_C_PiMinusPiBy6		   MTH_M_xSub(MTH_C_Pi, MTH_C_PiBy6)

#define CAM_C_MaxDNMNormals 5

MTH_tdxReal CAM_fn_xComputeHorizontalAngle(
	MTH3D_tdstVector	*_p_stOrgVector,
	MTH3D_tdstVector	*_p_stDestVector,
	MTH3D_tdstVector	*_p_stAxisZ)
{

	MTH3D_tdstVector	stVect1, stVect2, stAxisZ;
	MTH_tdstRotation	stRotation;
	MTH_tdxReal			xAngle;

	MTH3D_M_vCopyVector(&stVect1,_p_stOrgVector);
	MTH3D_M_vCopyVector(&stVect2,_p_stDestVector);
	MTH3D_M_vCopyVector(&stAxisZ,_p_stAxisZ);

	MTH_fn_vVectorPlaneProjection(&stVect1, &stVect1, &stAxisZ, &stAxisZ);

	if (!MEC_fn_bIsNullVector(&stVect1))
	{
		MTH3D_M_vNormalizeVector(&stVect1, &stVect1);
	}
	else
	{
		return(MTH_C_ZERO);
	}

	MTH_fn_vVectorPlaneProjection(&stVect2, &stVect2, &stAxisZ, &stAxisZ);

	if (!MEC_fn_bIsNullVector(&stVect2))
	{
		MTH3D_M_vNormalizeVector(&stVect2, &stVect2);
	}
	else
	{
		return(MTH_C_ZERO);
	}

	MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stVect1, &stVect2);

	xAngle = MTH_M_xRotationGetAngle(&stRotation);

	if(MTH_M_bLessZero(MTH3D_M_xDotProductVector(MTH_M_p_stRotationGetAxis(&stRotation), &stAxisZ)))
		xAngle = MTH_M_xNeg(xAngle);

	return (xAngle);
}

MTH_tdxReal CAM_fn_xComputeVerticalAngle(
	MTH3D_tdstVector	*_p_stOrgVector,
	MTH3D_tdstVector	*_p_stDestVector,
	MTH3D_tdstVector	*_p_stAxisZ)
{

	MTH3D_tdstVector	stVector, stAxisZ, stProj;
	MTH_tdxReal			xOrgAngle, xDestAngle;
	MTH_tdstRotation	stRotation;
	MTH_tdxReal			xAngle;

	MTH3D_M_vCopyVector(&stAxisZ,_p_stAxisZ);

	MTH3D_M_vCopyVector(&stVector, _p_stOrgVector);

	/* 0x0049C6F8 */
	if(MTH_M_bIsNullWithEpsilon(MTH3D_M_xDotProductVector(&stVector, &stAxisZ), MTH_M_xConstFloatToReal(0.001f)))
		xOrgAngle = MTH_C_ZERO;
	else
	{
		MTH_fn_vVectorPlaneProjection(&stProj, &stVector, &stAxisZ, &stAxisZ);

		if (!MEC_fn_bIsNullVector(&stProj))
		{
			MTH3D_M_vNormalizeVector(&stVector, &stVector);

			MTH3D_M_vNormalizeVector(&stProj, &stProj);

			MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stVector, &stProj);
			xOrgAngle = MTH_M_xRotationGetAngle(&stRotation);

			MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stVector, &stAxisZ);
			xAngle = MTH_M_xRotationGetAngle(&stRotation);
			if (MTH_M_bGreater(xAngle, MTH_C_PiBy2))
				xOrgAngle = MTH_M_xNeg(xOrgAngle);
		}
		else
		{
			xOrgAngle = MTH_C_ZERO;
		}
	}

	MTH3D_M_vCopyVector(&stVector,_p_stDestVector);

	if(MTH_M_bEqualZero(MTH3D_M_xDotProductVector(&stVector, &stAxisZ)))
		xDestAngle = MTH_C_ZERO;
	else
	{
		MTH_fn_vVectorPlaneProjection(&stProj, &stVector, &stAxisZ, &stAxisZ);

		if (!MEC_fn_bIsNullVector(&stProj))
		{
			MTH3D_M_vNormalizeVector(&stVector, &stVector);

			MTH3D_M_vNormalizeVector(&stProj, &stProj);

			MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stVector, &stProj);
			xDestAngle = MTH_M_xRotationGetAngle(&stRotation);

			MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stVector, &stAxisZ);
			xAngle = MTH_M_xRotationGetAngle(&stRotation);
			if (MTH_M_bGreater(xAngle, MTH_C_PiBy2))
				xDestAngle = MTH_M_xNeg(xDestAngle);
		}
		else
		{
			xDestAngle = MTH_C_ZERO;
		}
	}

	xAngle = MTH_M_xSub(xDestAngle, xOrgAngle);
	return (xAngle);
}

void __cdecl DNM_fn_vDynamicsTakeCareOfLastMove (MTH3D_tdstVector *_p_stShiftingResult, MTH3D_tdstVector *_p_stLastShifting, MTH_tdxReal _xCutAngleFactor)
{
	MTH3D_tdstVector stTempVector, stTempVector1;
	MTH_tdstRotation stRotation;
	MTH_tdxReal xNormShiftingResult, xNormLastShiftingResult;

	if(_xCutAngleFactor == MTH_C_ONE)
		return;

	xNormShiftingResult = MTH3D_M_xNormVector(_p_stShiftingResult);
	xNormLastShiftingResult = MTH3D_M_xNormVector(_p_stLastShifting);

	if ((MTH_M_bGreater(xNormShiftingResult, MTH_M_xConstFloatToReal(0.1f))) &&
	    (MTH_M_bGreater(xNormLastShiftingResult, MTH_M_xConstFloatToReal(0.1f))))
	{
		/* 0x4339EF */
		MTH3D_M_vDivScalarVector(&stTempVector, _p_stShiftingResult, xNormShiftingResult);
		MTH3D_M_vDivScalarVector(&stTempVector1, _p_stLastShifting, xNormLastShiftingResult);

		MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stTempVector1, &stTempVector);

		stRotation.m_xAngle = MTH_M_xDiv(stRotation.m_xAngle, _xCutAngleFactor);
		MTH_p_stRotationMulVector(&stRotation, &stTempVector1, &stTempVector);
		MTH3D_M_vNormalizeVector(&stTempVector, &stTempVector);

		MTH3D_M_vMulScalarVector(_p_stShiftingResult, xNormShiftingResult, &stTempVector);
	}
}

void __cdecl DNM_fn_vDynamicsCameraPositionParsing (
	MTH_tdxReal _xSpeed, MTH_tdxReal _xIncSpeed, MTH_tdxReal _xDecSpeed, MTH_tdxReal _xLastNorm,
	char _cIgnoreParsing, char _cIgnoreInertia,
	MTH3D_tdstVector *_p_stActualPos, MTH3D_tdstVector *_p_stShiftingSrc,
	MTH3D_tdstVector *_p_stDestPos, MTH3D_tdstVector *_p_stShiftingResult)
{
	MTH_tdxReal xNorm, xNormSrc;
	MTH_tdxReal xNormWanted;
	ACP_tdxBool bNormWantedIsModified = FALSE;

	xNormWanted = xNormSrc = MTH3D_M_xNormVector(_p_stShiftingSrc);

	/* 0x0049C6F8 */
	if((_cIgnoreParsing) || (MTH_M_bLessEqual(xNormSrc, MTH_M_xConstFloatToReal(0.001f))))
	{
		MTH3D_M_vAddVector(_p_stDestPos, _p_stActualPos, _p_stShiftingSrc);
		MTH3D_M_vCopyVector(_p_stShiftingResult, _p_stShiftingSrc);
		return;
	}

	if (MTH_M_bEqualZero(_xSpeed))
	{
		MTH3D_M_vCopyVector(_p_stDestPos, _p_stActualPos);
		MTH3D_M_vNullVector(_p_stShiftingSrc);
		return;
	}

	MTH3D_M_vCopyVector(_p_stShiftingResult, _p_stShiftingSrc);

	if (MTH_M_bGreater(xNormSrc, _xSpeed))
	{
		xNormWanted = _xSpeed;
		bNormWantedIsModified = TRUE;
	}

	if (!_cIgnoreInertia)
	{

		xNorm = xNormSrc;
		/* the retail compiler compares the unrounded product and quotient and the unrounded sum of
		 * the last norm and the acceleration step, and rounds them only when it stores the wanted
		 * norm (MTH/MTH_def.h; docs/DEVIATIONS.md 46) */
		if (!MTH_M_bIsNull(_xDecSpeed))
		{
			if ( (double)_xSpeed * _xDecSpeed > xNorm )
			{
				double dNorm = (double)xNorm / _xDecSpeed;
				if ( (dNorm > MTH_M_xConstFloatToReal(0.001f)) && (dNorm < xNormWanted) )
				{
					bNormWantedIsModified = TRUE;
					xNormWanted = (MTH_tdxReal)dNorm;
				}
			}
		}

		if (!MTH_M_bIsNull(_xIncSpeed))
		{
			double dTmpNorm = (double)_xSpeed / _xIncSpeed + _xLastNorm;
			if ( xNormWanted > dTmpNorm )
			{
				bNormWantedIsModified = TRUE;
				xNormWanted = (MTH_tdxReal)dTmpNorm;
			}
		}
	}

	if (bNormWantedIsModified)
	{

		/* the retail compiler keeps the scale on the x87 stack (53 bits) through the three products
		 * (MTH/MTH_def.h; docs/DEVIATIONS.md 46) */
		double dScale = (double)xNormWanted / xNormSrc;
		_p_stShiftingResult->xX = (MTH_tdxReal)( _p_stShiftingResult->xX * dScale );
		_p_stShiftingResult->xY = (MTH_tdxReal)( _p_stShiftingResult->xY * dScale );
		_p_stShiftingResult->xZ = (MTH_tdxReal)( _p_stShiftingResult->xZ * dScale );
	}

	MTH3D_M_vAddVector(_p_stDestPos, _p_stActualPos, _p_stShiftingResult);
}

MTH_tdxReal __cdecl DNM_fn_xDynamicsCameraAngleParsing (
	MTH_tdxReal _xSpeed, MTH_tdxReal _xIncSpeed, MTH_tdxReal _xDecSpeed,
	MTH_tdxReal _xRequestAngle, MTH_tdxReal _xLastAngle,
	char _cIgnoreParsing, char _cIgnoreInertia)
{
	MTH_tdxReal xRetAngle, xAngle;

	if (_cIgnoreParsing || MTH_M_bLess(_xRequestAngle, MTH_M_xConstFloatToReal(0.001f)))
		return _xRequestAngle;

	xRetAngle = _xRequestAngle;
	if (MTH_M_bGreater(xRetAngle, _xSpeed))
		xRetAngle = _xSpeed;

	if (!_cIgnoreInertia)
	{
		xAngle = _xRequestAngle;
		/* the retail compiler compares the angle with the unrounded product, and rounds the sum of
		 * the last angle and the acceleration step once (MTH/MTH_def.h; docs/DEVIATIONS.md 46) */
		if ( (double)xAngle < (double)_xSpeed * _xDecSpeed )
		{
			xAngle = MTH_M_xDiv(xAngle, _xDecSpeed);
			if (MTH_M_bGreater(xRetAngle, xAngle))
				xRetAngle = xAngle;
		}

		xAngle = (MTH_tdxReal)( (double)_xSpeed / _xIncSpeed + _xLastAngle );
		if (MTH_M_bGreater(xRetAngle, xAngle))
			xRetAngle = xAngle;
	}

	return xRetAngle;
}

DNM_tdstDynamics * __cdecl DNM_p_stDynamicsCameraParsing (
	DNM_tdstDynamics *_p_stDynamics,
	HIE_tdxHandleToSuperObject _h_SupObj,
	DNM_tdstParsingDatas *_p_stExternData,
	DNM_tdxHandleToMecIdentityCard _h_MecIdCard,
	MTH_tdxReal _xDT)
{
	tdstMACDPID					*p_stDNMMACDPID;
	DNM_tdstReport				*p_stReport;
	MTH3D_tdstVector			stPreviousPos;
	MTH3D_tdstVector			stShiftingSrc, stShiftingResult;

	MTH3D_tdstVector			stTempVector, stYVector;
	POS_tdstCompletePosition	*p_stGlobalMatrix;
	MTH_tdxReal					xSpeed, xAngle, xNorm;
	MTH3D_tdstVector			stTempVector1;
	MTH3D_tdstVector			stTempVector2;
	MTH_tdstRotation stRotation;
	MTH3D_tdstVector stDNMTempVector;

	p_stReport = DNM_M_p_stDynamicsGetReport(_p_stDynamics);
	p_stDNMMACDPID = DNM_M_p_stDynamicsGetExternalDatas(_p_stDynamics);

	p_stGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(_h_SupObj);
	POS_fn_vGetTranslationVector(p_stGlobalMatrix, &stPreviousPos);

	MTH3D_M_vCopyVector(&stShiftingSrc, M_p_stMACDPIDGetMovePos(p_stDNMMACDPID));

	xSpeed = M_xMACDPIDGetLinearSpeed(p_stDNMMACDPID);
	xSpeed = MTH_M_xMul(xSpeed, _xDT);

	MTH3D_M_vCopyVector(&stTempVector, DNM_M_p_stReportGetLastMove(p_stReport));
	MTH3D_M_vCopyVector(&stTempVector1, DNM_M_p_stCPDGetPosition(_p_stExternData));

	DNM_fn_vDynamicsCameraPositionParsing
	(
		xSpeed,
		M_xMACDPIDGetLinearIncreaseSpeed(p_stDNMMACDPID),
		M_xMACDPIDGetLinearDecreaseSpeed(p_stDNMMACDPID),

		MTH3D_M_xNormVector(&stTempVector),
		(char) (M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoLinearParsing),
		(char) (M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoLinearInertia),
		&stPreviousPos,
		&stShiftingSrc,
		&stTempVector1,
		&stShiftingResult
	);
	MTH3D_M_vCopyVector(DNM_M_p_stCPDGetPosition(_p_stExternData), &stTempVector1);

	if(!(M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoAngularParsing))
	{
		xSpeed = M_xMACDPIDGetAngularSpeed(p_stDNMMACDPID);
		xSpeed = MTH_M_xMul(xSpeed, _xDT);

		MTH3D_M_vSubVector(&stTempVector, M_p_stMACDPIDGetPosReferencePoint(p_stDNMMACDPID), &stPreviousPos);
		if (!MEC_fn_bIsNullVector(&stTempVector))
			MTH3D_M_vNormalizeVector(&stTempVector, &stTempVector);

		MTH3D_M_vCopyVector(&stTempVector1, M_p_stMACDPIDGetPosReferencePoint(p_stDNMMACDPID));
		MTH3D_M_vCopyVector(&stTempVector2, DNM_M_p_stCPDGetPosition(_p_stExternData));

		MTH3D_M_vSubVector(&stTempVector1, &stTempVector1, &stTempVector2);
		xNorm = MTH3D_M_xNormVector(&stTempVector1);

		if (!MTH_M_bEqualZero(xNorm))
			MTH3D_M_vDivScalarVector(&stTempVector1, &stTempVector1, xNorm);

		MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stTempVector, &stTempVector1);
		xAngle = MTH_M_xRotationGetAngle(&stRotation);

		DNM_M_xCPDGetLastAngleMoveCam(_p_stExternData) =
			DNM_fn_xDynamicsCameraAngleParsing
			(
				xSpeed,
				M_xMACDPIDGetAngularIncreaseSpeed(p_stDNMMACDPID),
				M_xMACDPIDGetAngularDecreaseSpeed(p_stDNMMACDPID),
				xAngle,
				DNM_M_xCPDGetLastAngleMoveCam(_p_stExternData),
				(char) (M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoAngularParsing),
				(char) (M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoAngularInertia)
			);

		if(DNM_M_xCPDGetLastAngleMoveCam(_p_stExternData))
		{
			stRotation.m_xAngle = DNM_M_xCPDGetLastAngleMoveCam(_p_stExternData);
			MTH_p_stRotationMulVector(&stRotation, &stTempVector, &stTempVector);
		}

		MTH3D_M_vMulScalarVector(&stTempVector, xNorm, &stTempVector);
		MTH3D_M_vNegVector(&stTempVector, &stTempVector);

		MTH3D_M_vAddVector(DNM_M_p_stCPDGetPosition(_p_stExternData), &stTempVector, M_p_stMACDPIDGetPosReferencePoint(p_stDNMMACDPID));
	}

	if
	(
		(!(M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoLinearParsing))
	||	(!(M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoAngularParsing))
	)
	{
		MTH3D_M_vSubVector(&stTempVector, DNM_M_p_stCPDGetPosition(_p_stExternData), &stPreviousPos);
		DNM_fn_vDynamicsTakeCareOfLastMove(&stTempVector, DNM_M_p_stReportGetLastMove(p_stReport), M_xMACDPIDGetCutAngleFactorPos(p_stDNMMACDPID));
		MTH3D_M_vAddVector(DNM_M_p_stCPDGetPosition(_p_stExternData), &stTempVector, &stPreviousPos);
	}

	if(M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_FixedOrientation)
	{

		POS_fn_vGetRotationMatrix(p_stGlobalMatrix, &stTempVector, &stYVector, &stTempVector);
		MTH3D_M_vNegVector(&stYVector, &stYVector);
		POS_fn_vGetTranslationVector(p_stGlobalMatrix, &stTempVector);

		MTH3D_M_vAddVector(DNM_M_p_stCPDGetTarget(_p_stExternData), &stYVector, &stTempVector);

		MTH3D_M_vNullVector(&stShiftingResult);
		MTH3D_M_vCopyVector(&stDNMTempVector, &stShiftingResult);
		DNM_M_vReportSetLastTgtMove(p_stReport, &stDNMTempVector);
	}

	else
	{

		MTH3D_M_vCopyVector(&stPreviousPos, DNM_M_p_stCPDGetTarget(_p_stExternData));

		MTH3D_M_vSubVector(&stShiftingSrc, M_p_stMACDPIDGetTarget(p_stDNMMACDPID), &stPreviousPos);

		xSpeed = M_xMACDPIDGetTargetSpeed(p_stDNMMACDPID);
		xSpeed = MTH_M_xMul(xSpeed, _xDT);

		MTH3D_M_vCopyVector(&stTempVector, DNM_M_p_stReportGetLastTgtMove(p_stReport));
		MTH3D_M_vCopyVector(&stTempVector1, DNM_M_p_stCPDGetTarget(_p_stExternData));
		DNM_fn_vDynamicsCameraPositionParsing
		(
			xSpeed,
			M_xMACDPIDGetTargetIncreaseSpeed(p_stDNMMACDPID),
			M_xMACDPIDGetTargetDecreaseSpeed(p_stDNMMACDPID),
			MTH3D_M_xNormVector(&stTempVector),
			(char) (M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoTargetParsing),
			(char) (M_uwMACDPIDGetFlags(p_stDNMMACDPID) & DNM_CAM_C_NoTargetInertia),
			&stPreviousPos,
			&stShiftingSrc,
			&stTempVector1,
			&stShiftingResult
		);

		DNM_fn_vDynamicsTakeCareOfLastMove(&stShiftingResult, DNM_M_p_stReportGetLastTgtMove(p_stReport), M_xMACDPIDGetCutAngleFactorTgt(p_stDNMMACDPID));
		MTH3D_M_vAddVector(DNM_M_p_stCPDGetTarget(_p_stExternData), &stShiftingResult, &stPreviousPos);
		DNM_M_vReportSetLastTgtMove(p_stReport, &stShiftingResult);
	}

	return _p_stDynamics;
}
long CAM_lHaveITakeSThgIntoTheMug(
	DNM_tdstMecObstacle			*_p_stResultObstacle,
	HIE_tdxHandleToSuperObject _p_stSupObj,
	POS_tdstCompletePosition	*_p_stStartPosition,
	POS_tdstCompletePosition	*_p_stEndPosition)
{
	long lCounter;
	long lCollision;
	DNM_tdstMecObstacle *p_stObstacle;
	DNM_tdstMecObstacle *p_stReturnObstacle = NULL;
	GMT_tdxHandleToGameMaterial hGameMat;
	GMT_tdxHandleToCollideMaterial hCollMat;
	GMT_tdxMask xCollMask;
	ACP_tdxBool bWater;
	char bLessDetected = 0;
	MTH3D_tdstVector stStartVec, stTempVec;

	POS_fn_vGetTranslationVector(_p_stStartPosition, &stStartVec);
	POS_fn_vGetTranslationVector(_p_stEndPosition, &stTempVec);

	lCollision = COL_lHaveITakeSThgIntoTheMug ( g_a_stObstacle, _p_stSupObj, _p_stStartPosition, _p_stEndPosition );

	for (lCounter=0; lCounter<lCollision; lCounter++)
	{
		bWater = FALSE;

		p_stObstacle = g_a_stObstacle+lCounter;

		hGameMat = DNM_M_hObstacleGetCollidedMaterial(p_stObstacle);
		if (GMT_fn_b_ulIsValid(hGameMat))
		{
			hCollMat = GMT_fn_hGetCollideMaterial(hGameMat);
			if (hCollMat != (GMT_tdxHandleToCollideMaterial)GMT_C_InvalidCollideMaterial)
			{
				xCollMask = GMT_fn_hGetCollideMaterialIdentifier(hCollMat);
				bWater = ((xCollMask & 0xC000) != 0);
			}
		}

		if (!bWater)
		{
			MTH3D_M_vSubVector(&stTempVec, DNM_M_p_stObstacleGetContact(p_stObstacle), &stStartVec);
			if(MTH_M_bLessEqual(MTH3D_M_xDotProductVector(&stTempVec, DNM_M_p_stObstacleGetNorm(p_stObstacle)), MTH_C_ZERO))
			{
				if(MTH_M_bGreaterEqual(DNM_M_xObstacleGetRate(p_stObstacle),MTH_C_ZERO))
				{
					if
					(

						MTH_M_bLessEqual(MTH3D_M_xDotProductVector(DNM_M_pObstacleGetZoneMove(p_stObstacle), DNM_M_p_stObstacleGetNorm(p_stObstacle)), MTH_M_xConstFloatToReal(-0.005f)
					))
					{
						*_p_stResultObstacle = *p_stObstacle;
						return 1;
					}
				}
				else
				{
					bLessDetected = 1;
					p_stReturnObstacle = p_stObstacle;
				}
			}
		}
	}

	if(bLessDetected)
	{
		*_p_stResultObstacle = *p_stReturnObstacle;
		return 1;
	}
	return 0;
}

/* 0x00434520 */
ACP_tdxBool __cdecl CAM_fn_bVectorIsNull (MTH3D_tdstVector *_p_stVector, MTH_tdxReal _xEpsilon)
{
	register MTH_tdxReal xX,xY,xZ,xVal;

	xX = MTH_M_xAbs(MTH3D_M_xGetXofVector(_p_stVector));
	xY = MTH_M_xAbs(MTH3D_M_xGetYofVector(_p_stVector));
	xZ = MTH_M_xAbs(MTH3D_M_xGetZofVector(_p_stVector));

	xVal = MTH_M_xAdd(xX,MTH_M_xAdd(xY,xZ));

	return (MTH_M_bIsNullWithEpsilon(xVal,_xEpsilon));
}

char __cdecl MTH_bCompareVectors (MTH3D_tdstVector *_p_stFirst, MTH3D_tdstVector *_p_stSecond, MTH_tdxReal _xEpsilon)
{
	MTH3D_tdstVector stTempPoint;

	MTH3D_M_vCopyVector(&stTempPoint, _p_stFirst);
	MTH3D_M_vSubVector(&stTempPoint, &stTempPoint, _p_stSecond);
	return CAM_fn_bVectorIsNull(&stTempPoint, _xEpsilon);
}

char __cdecl CAM_fn_cNormalHere (MTH3D_tdstVector *_p_stArray, MTH3D_tdstVector *_p_stVector, unsigned int uiNum)
{
	unsigned int uiIndex;

	for(uiIndex = 0; uiIndex < uiNum; uiIndex++)
	{
		if(MTH3D_M_bEqualVector(_p_stArray + uiIndex, _p_stVector))
			return 1;
	}
	return 0;
}
struct DNM_stMecObstacle * __cdecl DNM_p_stObstacleCameraObstacle (
	struct DNM_stMecObstacle *_p_stObstacle,
	struct DNM_stDynamics *_p_stDynamics,
	DNM_tdstParsingDatas *_p_stExternData,
	HIE_tdxHandleToSuperObject _hSupObj,
	MTH3D_tdstVector *_p_stWantedPosition,
	MTH3D_tdstVector *_p_stNewPosition,
	MTH_tdxReal _xDT)
{
	DNM_tdstReport *p_stReport;
	tdstMACDPID *p_stMACDPID;
	MTH_tdstRotation stRotation;
	long lNbCollisions;
	MTH_tdxReal xAngle, xNorm, xNormTempVector;
	MTH3D_tdstVector a_stNormals[CAM_C_MaxDNMNormals];
	MTH3D_tdstVector a_stCross[CAM_C_MaxDNMNormals];
	unsigned int uiNumNormals = 0, uiNumCross = 0;
	char cWantSecond, cNormalHere;

	MTH3D_tdstVector a_stVectors[11];
	MTH3D_tdstVector *p_stObstacleNorm = a_stVectors;
	MTH3D_tdstVector *p_stProjectionVector = a_stVectors + 1;
	MTH3D_tdstVector *p_stTempVector = a_stVectors + 2;
	MTH3D_tdstVector *p_stTempVector1 = a_stVectors + 3;
	MTH3D_tdstVector *p_stComputedCurrentPosition = a_stVectors + 4;
	MTH3D_tdstVector *p_stComputedWantedPosition = a_stVectors + 5;
	MTH3D_tdstVector *p_stLastMoveVector = a_stVectors + 6;
	MTH3D_tdstVector *p_stCurrentPosition = a_stVectors + 7;
	MTH3D_tdstVector *p_stImpactVector = a_stVectors + 8;
	MTH3D_tdstVector *p_stProjectedVector = a_stVectors + 9;
	MTH3D_tdstVector *p_stLastComputedCurrentPosition = a_stVectors + 10;

	POS_tdstCompletePosition stBeginMatrix;
	POS_tdstCompletePosition stEndMatrix;
	MTH3D_tdstVector stDNMTempVector;

	(void)_p_stExternData;

	p_stReport = DNM_M_p_stDynamicsGetReport(_p_stDynamics);
	p_stMACDPID = DNM_M_p_stDynamicsGetExternalDatas(_p_stDynamics);

	POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(_hSupObj), p_stCurrentPosition);

	MTH3D_M_vCopyVector(p_stComputedCurrentPosition, p_stCurrentPosition);
	MTH3D_M_vCopyVector(p_stComputedWantedPosition, _p_stWantedPosition);

	MTH3D_M_vCopyVector(p_stLastMoveVector, DNM_M_p_stReportGetLastMove(p_stReport));
	if (!MEC_fn_bIsNullVector(p_stLastMoveVector))
		MTH3D_M_vNormalizeVector(p_stLastMoveVector, p_stLastMoveVector);

	DNM_M_bReportSetCollisionFlagToFalse(p_stReport);
	DNM_M_ulReportSetSurfaceState(p_stReport, 0);
	cWantSecond = 0;

	if (M_uwMACDPIDGetFlags(p_stMACDPID) & DNM_CAM_C_NoObstacle)
	{
		MTH3D_M_vCopyVector(p_stComputedCurrentPosition, _p_stWantedPosition);
	}
	else
	{
		POS_fn_vSetIdentityMatrix(&stBeginMatrix);
		POS_fn_vSetIdentityMatrix(&stEndMatrix);

		if ( ! MTH_bCompareVectors(p_stComputedCurrentPosition, p_stComputedWantedPosition, MTH_M_xConstFloatToReal(0.02f)) ||
		     ! (M_uwMACDPIDGetFlags(p_stMACDPID) & DNM_CAM_C_NoCollisionWhenNotMoving) )
		{
			do
			{
				POS_fn_vSetTranslationVector(&stBeginMatrix, p_stComputedCurrentPosition);
				POS_fn_vSetTranslationVector(&stEndMatrix, p_stComputedWantedPosition);

				lNbCollisions = CAM_lHaveITakeSThgIntoTheMug(_p_stObstacle, _hSupObj, &stBeginMatrix, &stEndMatrix);

				if(lNbCollisions <= 0)
				{
					MTH3D_M_vCopyVector(p_stComputedCurrentPosition, p_stComputedWantedPosition);
					break;
				}

				DNM_M_ObstacleSetNorm(&p_stReport->m_stObstacle, DNM_M_p_stObstacleGetNorm(_p_stObstacle));
				MTH3D_M_vCopyVector(p_stObstacleNorm, DNM_M_p_stObstacleGetNorm(_p_stObstacle));

				MTH3D_M_vSubVector(p_stTempVector, _p_stWantedPosition, p_stCurrentPosition);
				xNormTempVector = MTH3D_M_xNormVector(p_stTempVector);

				if(!(DNM_M_bReportCollision(p_stReport)) && ! MTH_M_bIsNull(xNormTempVector))
				{
					DNM_M_bReportSetWallFlagToFalse(p_stReport);

					xAngle = MTH_M_xDiv(MTH3D_M_xDotProductVector(p_stTempVector, p_stObstacleNorm), xNormTempVector);
					if (MTH_M_bLess(xAngle, MTH_M_xConstFloatToReal(-0.7f)))
					{
						MTH3D_M_vSubVector(p_stTempVector1, M_p_stMACDPIDGetPosReferencePoint(p_stMACDPID), p_stCurrentPosition);
						MTH3D_M_vMulScalarVector(p_stTempVector, MTH_M_xInv(xNormTempVector), p_stTempVector);
						MTH3D_M_vNormalizeVector(p_stTempVector1, p_stTempVector1);
						xAngle = MTH3D_M_xDotProductVector(p_stTempVector, p_stTempVector1);
						if (MTH_M_bGreater(xAngle, MTH_M_xConstFloatToReal(0.7f)))
							DNM_M_bReportSetWallFlagToTrue(p_stReport);
					}
				}

				DNM_M_bReportSetCollisionFlagToTrue(p_stReport);
				DNM_M_ulReportSetSurfaceState(p_stReport, C_WOT_ulWall);

				if(MTH_M_bLess(DNM_M_xObstacleGetRate(_p_stObstacle), MTH_C_ZERO))
				{
					DNM_M_bReportSetCollisionFlagToTrue(p_stReport);
					xAngle = MTH3D_M_xNormVector(&_p_stObstacle->m_stTranslation);
					MTH3D_M_vMulScalarVector(&stDNMTempVector, MTH_M_xInv(xAngle), &_p_stObstacle->m_stTranslation);
					xAngle = MTH_M_xAdd(xAngle, MTH_M_xConstFloatToReal(0.02f));
					MTH3D_M_vMulScalarVector(&stDNMTempVector, xAngle, &stDNMTempVector);
					MTH3D_M_vAddVector(p_stComputedCurrentPosition, &stDNMTempVector, p_stComputedWantedPosition);
					break;
				}

				MTH3D_M_vSubVector(p_stImpactVector, p_stComputedWantedPosition, p_stComputedCurrentPosition);
				MTH3D_M_vMulScalarVector(p_stImpactVector, DNM_M_xObstacleGetRate(_p_stObstacle), p_stImpactVector);
				MTH3D_M_vAddVector(p_stImpactVector, p_stImpactVector, p_stComputedCurrentPosition);

				cNormalHere = CAM_fn_cNormalHere(a_stNormals, p_stObstacleNorm, uiNumNormals);
				if(!cNormalHere)
				{
					if(uiNumNormals == CAM_C_MaxDNMNormals)
					{
						MTH3D_M_vCopyVector(p_stComputedCurrentPosition, p_stCurrentPosition);
						break;
					}

					MTH3D_M_vCopyVector(&a_stNormals[uiNumNormals], p_stObstacleNorm);
					uiNumNormals++;

					MTH3D_M_vSubVector(p_stProjectionVector, p_stImpactVector, DNM_M_p_stObstacleGetContact(_p_stObstacle));
					MTH3D_M_vNormalizeVector(p_stProjectionVector, p_stProjectionVector);

					MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, p_stProjectionVector, p_stObstacleNorm);
					xAngle = MTH_M_xRotationGetAngle(&stRotation);
					if (MTH_M_bLess(xAngle, MTH_C_PiBy6))
						{
							MTH3D_M_vCopyVector(p_stProjectionVector, p_stObstacleNorm);
						}

					MTH3D_M_vSubVector(p_stTempVector, p_stImpactVector, p_stComputedCurrentPosition);
					if(!MEC_fn_bIsNullVector(p_stTempVector))
					{
						/* the retail compiler subtracts the margin from the unrounded norm and keeps the
						 * scale on the x87 stack (53 bits) through the three products
						 * (MTH/MTH_def.h; docs/DEVIATIONS.md 50) */
						{
							double dNorm = MTH3D_M_xNormVector(p_stTempVector);
							double dScale;

							xNormTempVector = (MTH_tdxReal)dNorm;
							xNorm = (MTH_tdxReal)(dNorm - (MTH_tdxReal)0.02f);
							if (MTH_M_bLessZero(xNorm))
							{	MTH3D_M_vNullVector(p_stTempVector);	}
							else
							{
								dScale = (double)xNorm / xNormTempVector;
								p_stTempVector->xX = (MTH_tdxReal)( p_stTempVector->xX * dScale );
								p_stTempVector->xY = (MTH_tdxReal)( p_stTempVector->xY * dScale );
								p_stTempVector->xZ = (MTH_tdxReal)( p_stTempVector->xZ * dScale );
							}
						}
						MTH3D_M_vCopyVector(p_stLastComputedCurrentPosition, p_stComputedCurrentPosition);
						MTH3D_M_vAddVector(p_stComputedCurrentPosition, p_stComputedCurrentPosition, p_stTempVector);
					}

					MTH3D_M_vSubVector(p_stProjectedVector, _p_stWantedPosition, p_stComputedCurrentPosition);
					MTH_fn_vVectorPlaneProjection(p_stProjectedVector, p_stProjectedVector, p_stProjectionVector, p_stProjectionVector);

					if((!MEC_fn_bIsNullVector(p_stLastMoveVector)) && (!MEC_fn_bIsNullVector(p_stProjectedVector)))
					{
						MTH3D_M_vNormalizeVector(p_stTempVector, p_stProjectedVector);
						MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, p_stTempVector, p_stLastMoveVector);
						xAngle = MTH_M_xRotationGetAngle(&stRotation);
						if (MTH_M_bGreater(xAngle, MYH_C_PiMinusPiBy6))
							cWantSecond = 1;
					}
				}

				if((cWantSecond) || (cNormalHere))
				{
					if ((uiNumNormals <= 1)
					||  (MTH3D_M_bEqualVector(p_stObstacleNorm, &a_stNormals[uiNumNormals - 1]))
					||  (uiNumCross == CAM_C_MaxDNMNormals))
					{
						DNM_M_bReportSetWallFlagToTrue(p_stReport);
						break;
					}

					MTH3D_M_vCopyVector(p_stProjectedVector, _p_stWantedPosition);
					MTH3D_M_vSubVector(p_stProjectedVector, p_stProjectedVector, p_stComputedCurrentPosition);

					MTH3D_M_vCrossProductVector(p_stTempVector, &a_stNormals[uiNumNormals - 1], p_stObstacleNorm);
					MTH3D_M_vNormalizeVector(p_stTempVector, p_stTempVector);

					if(CAM_fn_cNormalHere(a_stCross, p_stTempVector, uiNumCross))
						break;

					MTH3D_M_vCopyVector(&a_stCross[uiNumCross], p_stTempVector);
					uiNumCross++;

					MTH_fn_vVectorPlaneProjection(p_stTempVector1, p_stProjectedVector, p_stTempVector, p_stTempVector);
					MTH3D_M_vSubVector(p_stProjectedVector, p_stProjectedVector, p_stTempVector1);
				}

				if (MTH3D_M_bIsNullVector(p_stProjectedVector))
				{
					MTH3D_M_vNullVector(p_stLastMoveVector);
				}
				else
				{
					MTH3D_M_vAddVector(p_stComputedWantedPosition, p_stComputedCurrentPosition, p_stProjectedVector);
					MTH3D_M_vNormalizeVector(p_stLastMoveVector, p_stProjectedVector);
				}

				if (MTH_bCompareVectors(p_stComputedCurrentPosition, p_stComputedWantedPosition, MTH_M_xConstFloatToReal(0.02f)))
					break;

			} while(1);
		}
	}

	MTH3D_M_vSubVector(p_stTempVector, p_stComputedCurrentPosition, p_stCurrentPosition);
	DNM_M_vReportSetLastMove(p_stReport, p_stTempVector);

	xAngle = MTH_C_ZERO;
	MTH3D_M_vSubVector(p_stTempVector, M_p_stMACDPIDGetPosReferencePoint(p_stMACDPID), p_stCurrentPosition);
	if(!MEC_fn_bIsNullVector(p_stTempVector))
	{
		MTH3D_M_vNormalizeVector(p_stTempVector, p_stTempVector);
		MTH3D_M_vSubVector(p_stTempVector1, M_p_stMACDPIDGetPosReferencePoint(p_stMACDPID), p_stComputedCurrentPosition);
		if(!MEC_fn_bIsNullVector(p_stTempVector1))
		{
			MTH3D_M_vNormalizeVector(p_stTempVector1, p_stTempVector1);
			MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, p_stTempVector, p_stTempVector1);
			xAngle = MTH_M_xRotationGetAngle(&stRotation);
		}
	}
	DNM_M_xCPDGetLastAngleMoveCam(_p_stExternData) = xAngle;

	MTH3D_M_vCopyVector(_p_stNewPosition, p_stComputedCurrentPosition);

	return _p_stObstacle;
}

void __cdecl CAM_fn_vComputeCameraSystemAxis (struct DNM_stDynamics *_p_stDynamics, HIE_tdxHandleToSuperObject _h_SupObj, MTH3D_tdstVector *_p_stNewPosition, MTH3D_tdstVector *_p_stNewTarget, MTH3D_tdstVector *_p_stAxisX, MTH3D_tdstVector *_p_stAxisY, MTH3D_tdstVector *_p_stAxisZ)
{
	MTH3D_tdstVector stXVector, stYVector;

	MTH3D_M_vSubVector(_p_stAxisY, _p_stNewPosition, _p_stNewTarget);
	SAF_M_AssertWithMsg(!MEC_fn_bIsNullVector(_p_stAxisY), "Position = Target impossible !");

	MTH3D_M_vCopyVector(&stYVector,_p_stAxisY);

	if (!MEC_fn_bIsNullVector(_p_stAxisY))
		MTH3D_M_vNormalizeVector(_p_stAxisY, _p_stAxisY);

	MTH_fn_vVectorPlaneProjection(&stYVector, &stYVector, _p_stAxisZ, _p_stAxisZ);

	if (MTH_M_bLess(MTH3D_M_xNormVector(&stYVector), MTH_M_xConstFloatToReal(0.2f)))
		POS_fn_vGetRotationMatrix(HIE_fn_hGetSuperObjectGlobalMatrix(_h_SupObj), &stXVector, &stYVector, _p_stAxisZ);

	MTH3D_M_vCrossProductVectorWithoutBuffer(_p_stAxisX, _p_stAxisY, _p_stAxisZ);
	if (MTH3D_M_bIsNullVector(_p_stAxisX))
	{
		POS_fn_vGetRotationMatrix(HIE_fn_hGetSuperObjectGlobalMatrix(_h_SupObj), &stXVector, &stYVector, _p_stAxisZ);
		MTH3D_M_vCrossProductVectorWithoutBuffer(_p_stAxisX, _p_stAxisY, _p_stAxisZ);
	}
	MTH3D_M_vNormalizeVector(_p_stAxisX, _p_stAxisX);

	MTH3D_M_vCrossProductVectorWithoutBuffer(_p_stAxisZ, _p_stAxisX, _p_stAxisY);
	MTH3D_M_vNormalizeVector(_p_stAxisZ, _p_stAxisZ);
}

struct DNM_stDynamics * __cdecl DNM_p_stDynamicsCameraUpdate (
	struct DNM_stDynamics *_p_stDynamics,
	DNM_tdstParsingDatas *_p_stExternData,
	HIE_tdxHandleToSuperObject _h_SupObj,
	struct DNM_stMecObstacle *_p_stObstacle,
	MTH3D_tdstVector *_p_stNewPosition,
	MTH3D_tdstVector *_p_stNewTarget)
{

	DNM_tdstReport				*p_stReport;
	tdstMACDPID					*p_stMACDPID;
	MTH3D_tdstVector			stXVector, stYVector, stZVector;

	POS_tdxHandleToPosition		hMatrix;

	p_stMACDPID = DNM_M_p_stDynamicsGetExternalDatas(_p_stDynamics);
	p_stReport = DNM_M_p_stDynamicsGetReport(_p_stDynamics);

	hMatrix = HIE_fn_hGetSuperObjectMatrix(_h_SupObj);

	if(!(M_uwMACDPIDGetFlags(p_stMACDPID) & DNM_CAM_C_FixedOrientation))
	{
		MTH3D_M_vCopyVector(&stZVector, M_p_stMACDPIDGetRefAxisZ(p_stMACDPID));

		CAM_fn_vComputeCameraSystemAxis(
			_p_stDynamics,
			_h_SupObj,
			_p_stNewPosition,
			_p_stNewTarget,
			&stXVector,
			&stYVector,
			&stZVector
			);

		POS_fn_vSetRotationMatrix(hMatrix, &stXVector, &stYVector, &stZVector);
	}

	POS_fn_vSetTranslationVector(hMatrix, _p_stNewPosition);

	POS_fn_vCopyMatrix(HIE_fn_hGetSuperObjectGlobalMatrix(_h_SupObj), hMatrix);

	return _p_stDynamics;
}

DNM_tdstDynamics * __cdecl DNM_p_stDynamicsCameraMechanics(
    DNM_tdstDynamics *_p_stDynamics,
    HIE_tdxHandleToSuperObject _hSupObj,
    DNM_tdstParsingDatas *_p_stParsingDatas,
    DNM_tdxHandleToMecIdentityCard _h_MecIdCard,
    MTH_tdxReal _xDT)
{
	DNM_tdstMecObstacle		stObstacle;
	MTH3D_tdstVector		stPosition, stTarget, stPosition1;

	DNM_p_stDynamicsCameraParsing(
		_p_stDynamics,
		_hSupObj,
		_p_stParsingDatas,
		_h_MecIdCard,
		_xDT
	);

	MTH3D_M_vCopyVector(&stPosition1, DNM_M_p_stCPDGetPosition(_p_stParsingDatas));
	if (DNM_p_stObstacleCameraObstacle(
			&stObstacle,
			_p_stDynamics,
			_p_stParsingDatas,
			_hSupObj,
			&stPosition1,
			&stPosition,
			_xDT
			) == NULL)
		return NULL;

	MTH3D_M_vCopyVector(DNM_M_p_stCPDGetPosition(_p_stParsingDatas), &stPosition1);

	MTH3D_M_vCopyVector(&stTarget, DNM_M_p_stCPDGetTarget(_p_stParsingDatas));
	if (DNM_p_stDynamicsCameraUpdate(
			_p_stDynamics,
			_p_stParsingDatas,
			_hSupObj,
			&stObstacle,
			&stPosition,
			&stTarget
		) == NULL)
		return NULL;

	MTH3D_M_vCopyVector(DNM_M_p_stCPDGetTarget(_p_stParsingDatas), &stTarget);

	return _p_stDynamics;
}
