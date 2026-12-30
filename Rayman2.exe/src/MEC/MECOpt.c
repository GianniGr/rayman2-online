#include "GAM/PlayAnim.h"
#include "COL/Inters.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "MEC.h"
#include "POS.h"
#include <math.h>
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"
#include "GAM.h"

#include "MEC/MECTools.h"
#include "MEC/MECOpt.h"

/* 0x0043DDA0 */
void MEC_fn_vInertiaCoeff(struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT,
	MTH_tdxReal xInertiaX, MTH_tdxReal xInertiaY, MTH_tdxReal xInertiaZ,
	POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix)
{
	MTH3D_tdstVector stTranslation, stPreviousTranslation, stMove;
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH3D_tdstVector *p_stCurrentPosition, *p_stPreviousPosition;
	MTH3D_tdstVector *p_stSpeed;

	MTH_tdxReal Ux, Uy, Uz;
	MTH_tdxReal Vx, Vy, Vz;
	MTH_tdxReal xEpsilon, xFps;

	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);
	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);

	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	p_stPreviousPosition = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );

	MTH3D_M_vSubVector (&stTranslation, p_stCurrentPosition, p_stPreviousPosition);

	MEC_fn_vInvertMatrix (p_stDynamic, hInvMatrix, hMatrix);

	p_stSpeed = DNM_M_pDynamicsGetPreviousSpeed ( p_stDynamic );
	MTH3D_M_vMulScalarVector (&stPreviousTranslation, xDT, p_stSpeed);

	if (!DNM_M_bDynamicsIsMechanicChange(p_stDynamic))
		MTH3D_M_vSubVector (&stPreviousTranslation, &stPreviousTranslation, DNM_M_pDynamicsGetInertiaTranslation(p_stDynamic));

	POS_fn_vRotateVector ( &stTranslation, hInvMatrix, &stTranslation );
	POS_fn_vRotateVector ( &stPreviousTranslation, hInvMatrix, &stPreviousTranslation );

	MTH3D_M_vGetVectorElements ( &Ux, &Uy, &Uz, &stTranslation );
	MTH3D_M_vGetVectorElements ( &Vx, &Vy, &Vz, &stPreviousTranslation );

	/* the retail compiler keeps each blend on the x87 stack (53 bits) and rounds at its store
	 * (MTH/MTH_def.h; docs/DEVIATIONS.md 38) */
	Vx = (MTH_tdxReal)( ((double)Vx - Ux) * xInertiaX + Ux );
	Vy = (MTH_tdxReal)( ((double)Vy - Uy) * xInertiaY + Uy );
	Vz = (MTH_tdxReal)( ((double)Vz - Uz) * xInertiaZ + Uz );

	MTH3D_M_vSetVectorElements ( &stMove, Vx, Vy, Vz );

	/* 0x43DECD */
	xFps = MTH_M_xDiv ( MTH_C_ONE, xDT );
	/* the retail compiler divides by 140 with its rounded inverse */
	xEpsilon = (MTH_tdxReal)( ((double)xFps - 60.0f) * 0.000001f * 0.0071428571f
							  + ((double)200.0f - xFps) * 0.0001f * 0.0071428571f );

	POS_fn_vRotateVector ( &stMove, hMatrix, &stMove );

	MEC_fn_vRoundVector (&stMove, xEpsilon);

	MTH3D_M_vAddVector ( p_stCurrentPosition, p_stPreviousPosition, &stMove );
}

void __cdecl MEC_fn_vGravitySpeed(struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT)
{
	MTH_tdxReal xGravity = DNM_M_xDynamicsGetGravityFactor(p_stDynamic);
	MTH3D_tdstVector *p_stPreviousTranslation, *p_stCurrentTranslation;
	MTH3D_tdstVector *p_stSpeed;
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH_tdxReal xZ;

	if (DNM_M_bDynamicsIsNoGravity(p_stDynamic))
		return;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	p_stPreviousTranslation = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	p_stCurrentTranslation = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );

	p_stSpeed = DNM_M_pDynamicsGetPreviousSpeed ( p_stDynamic );

	/* 0x0043DF40 */
	/* the retail compiler keeps the whole sum on the x87 stack (53 bits) and rounds once at
	 * the store (MTH/MTH_def.h; docs/DEVIATIONS.md 38) */
	xZ = (MTH_tdxReal)( ((double)xGravity * MTH_C_MinusONE * xDT + MTH3D_M_xGetZofVector(p_stSpeed)) * xDT
	                   + MTH3D_M_xGetZofVector(p_stPreviousTranslation) );

	MTH3D_M_vSetZofVector ( p_stCurrentTranslation, xZ );
}

/* 0x0043DF70 */
void __cdecl MEC_fn_vInertia(struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT,
	POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix)
{
	if (DNM_M_bDynamicsIsInertia(p_stDynamic))
	{
		MTH_tdxReal xInertiaX = MEC_fn_xConvertScale(DNM_M_xDynamicsGetInertiaFactorX(p_stDynamic), 1);
		MTH_tdxReal xInertiaY = MEC_fn_xConvertScale(DNM_M_xDynamicsGetInertiaFactorY(p_stDynamic), 1);
		MTH_tdxReal xInertiaZ = MEC_fn_xConvertScale(DNM_M_xDynamicsGetInertiaFactorZ(p_stDynamic), 1);
		MEC_fn_vInertiaCoeff(p_stDynamic, xDT, xInertiaX, xInertiaY, xInertiaZ, hMatrix, hInvMatrix);
	}

	if ((DNM_M_bDynamicsIsOnGround (p_stDynamic)) && (DNM_M_bDynamicsIsSlidingGround(p_stDynamic)))
	{
		MTH_tdxReal xSlide = MEC_fn_xConvertScale(DNM_M_xDynamicsGetPreviousSlide(p_stDynamic), 1);
		MTH_tdxReal xSildeFactorX = MTH_M_xMul(MEC_fn_xConvertScale(DNM_M_xDynamicsGetSlideFactorX(p_stDynamic), 0), xSlide);
		MTH_tdxReal xSildeFactorY = MTH_M_xMul(MEC_fn_xConvertScale(DNM_M_xDynamicsGetSlideFactorY(p_stDynamic), 0), xSlide);
		MTH_tdxReal xSildeFactorZ = MTH_M_xMul(MEC_fn_xConvertScale(DNM_M_xDynamicsGetSlideFactorZ(p_stDynamic), 0), xSlide);
		MEC_fn_vInertiaCoeff(p_stDynamic, xDT, xSildeFactorX, xSildeFactorY, xSildeFactorZ, hMatrix, hInvMatrix);
	}
}

/* 0x0043E0A0 */
void __cdecl MEC_fn_vAddTiltSpeed ( struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDt )
{
	MTH3D_tdstVector *p_stPreviousI, *p_stPreviousJ, *p_stPreviousK;
	MTH3D_tdstVector *p_stCurrentI, *p_stCurrentJ, *p_stCurrentK;
	MTH3D_tdstVector stInitialTranslation, stVector;
	MTH3D_tdstVector stOriginTranslation;
	MTH3D_tdstVector *p_stCurrentTranslation;
	MTH3D_tdstVector *p_stPreviousTranslation;
	MTH_tdxReal xDotProd, xAngle;
	MTH_tdxReal xTiltAngle, xInitTiltAngle;
	MTH_tdxReal xInertia;

	POS_tdxHandleToPosition hCurrentMatrix;
	POS_tdxHandleToPosition hPreviousMatrix;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	xInertia = DNM_M_xDynamicsGetTiltInertia ( p_stDynamic );

	POS_fn_vGetRotationVector ( hPreviousMatrix, &p_stPreviousI, &p_stPreviousJ, &p_stPreviousK);
	POS_fn_vGetRotationVector ( hCurrentMatrix, &p_stCurrentI, &p_stCurrentJ, &p_stCurrentK);

	xDotProd = MTH3D_M_xDotProductVector ( p_stPreviousI, p_stCurrentJ );
	xAngle = MTH_M_xMul ( MTH_M_xMul ( xDotProd, DNM_M_xDynamicsGetTiltIntensity(p_stDynamic)) , MTH3D_M_xNormVector(DNM_M_pDynamicsGetPreviousSpeed(p_stDynamic)) );
	xAngle = MTH_M_xDiv ( xAngle, MTH_M_xLongToReal(10) );

	xTiltAngle = DNM_M_xDynamicsGetTiltAngle(p_stDynamic);
	xInitTiltAngle = xTiltAngle;

	xTiltAngle = MTH_M_xAdd ( MTH_M_xMul(xTiltAngle,xInertia), MTH_M_xMul(xAngle,MTH_M_xSub(MTH_C_ONE,xInertia)) );
	xAngle = MTH_M_xSub ( xTiltAngle, xInitTiltAngle );

	if (MTH_M_bDifferent ( xAngle, MTH_C_ZERO ) )
	{
		DNM_M_vDynamicsSetTiltAngle ( p_stDynamic, xTiltAngle );

		MTH3D_M_vSetBaseJVector ( &stVector );

		MTH3D_M_vMulScalarVector ( &stOriginTranslation, DNM_M_xDynamicsGetTiltOrigin(p_stDynamic), p_stCurrentK );

		p_stCurrentTranslation = POS_fn_p_stGetTranslationVector (hCurrentMatrix);
		p_stPreviousTranslation = POS_fn_p_stGetTranslationVector (hPreviousMatrix);
		MTH3D_M_vCopyVector (&stInitialTranslation,p_stCurrentTranslation);

		MTH3D_M_vCopyVector (p_stCurrentTranslation,&stOriginTranslation);
		POS_fn_vRotatePositionAroundAxis (hCurrentMatrix, &stVector, xAngle);
		MTH3D_M_vSubVector (&stVector, p_stCurrentTranslation, &stOriginTranslation);

		MTH3D_M_vAddVector (p_stCurrentTranslation, &stInitialTranslation, &stVector);
	}
}

/* 0x0043E250 */
void __cdecl MEC_fn_vCancelTilt(struct DNM_stDynamics *p_stDynamic)
{
    MTH3D_tdstVector stInitialTranslation, stVector;
    MTH3D_tdstVector *p_stCurrentI, *p_stCurrentJ, *p_stCurrentK;
    MTH3D_tdstVector stOriginTranslation;
    MTH3D_tdstVector *p_stTranslation;
    POS_tdxHandleToPosition hCurrentMatrix;
    MTH_tdxReal xAngle;

    xAngle = DNM_M_xDynamicsGetTiltAngle(p_stDynamic);
    if (MTH_M_bEqual(xAngle,MTH_C_ZERO)) return;

    hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix(p_stDynamic);
    POS_fn_vGetRotationVector(hCurrentMatrix, &p_stCurrentI, &p_stCurrentJ, &p_stCurrentK);
    p_stTranslation = POS_fn_p_stGetTranslationVector(hCurrentMatrix);
    MTH3D_M_vSetBaseJVector(&stVector);

    MTH3D_M_vMulScalarVector(&stOriginTranslation,
                              DNM_M_xDynamicsGetTiltOrigin(p_stDynamic),
                              p_stCurrentK);
    MTH3D_M_vCopyVector(&stInitialTranslation, p_stTranslation);
    MTH3D_M_vSubVector(p_stTranslation, p_stTranslation, &stOriginTranslation);
    POS_fn_vRotatePositionAroundAxis(hCurrentMatrix, &stVector, MTH_M_xNeg(xAngle));
    POS_fn_vSetTranslationVector(hCurrentMatrix, &stInitialTranslation);

    DNM_M_vDynamicsSetTiltAngle(p_stDynamic, MTH_C_ZERO);
}

void __cdecl MEC_fn_vImposeSpeed
(
	struct DNM_stDynamics *p_stDynamic,
	MTH_tdxReal xDT,
	POS_tdxHandleToPosition hMatrix,
	POS_tdxHandleToPosition hInvMatrix
)
{
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH3D_tdstVector *p_stPreviousPosition, *p_stCurrentPosition;
	MTH3D_tdstVector stTranslation;
	MTH3D_tdstVector* pstImposeSpeed;
	MTH3D_tdstVector stImposeMove;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	pstImposeSpeed = DNM_M_pDynamicsGetImposeSpeed ( p_stDynamic );
	MTH3D_M_vMulScalarVector ( &stImposeMove, xDT, pstImposeSpeed );

	p_stPreviousPosition = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	MTH3D_M_vSubVector ( &stTranslation, p_stCurrentPosition, p_stPreviousPosition);

	if (DNM_M_bDynamicsIsRelativeImposeSpeed(p_stDynamic) && !MTH3D_M_bIsNullVector(&stTranslation))
	{
		MEC_fn_vInvertMatrix (p_stDynamic,hInvMatrix,hMatrix);
		POS_fn_vRotateVector ( &stTranslation, hInvMatrix, &stTranslation );
	}

	if (DNM_M_bDynamicsIsImposeSpeedX(p_stDynamic)) MTH3D_M_vSetXofVector (&stTranslation,MTH3D_M_xGetXofVector(&stImposeMove));
	if (DNM_M_bDynamicsIsImposeSpeedY(p_stDynamic)) MTH3D_M_vSetYofVector (&stTranslation,MTH3D_M_xGetYofVector(&stImposeMove));
	if (DNM_M_bDynamicsIsImposeSpeedZ(p_stDynamic)) MTH3D_M_vSetZofVector (&stTranslation,MTH3D_M_xGetZofVector(&stImposeMove));

	if (DNM_M_bDynamicsIsRelativeImposeSpeed(p_stDynamic) && !MTH3D_M_bIsNullVector(&stTranslation)) POS_fn_vRotateVector ( &stTranslation, hMatrix, &stTranslation );

	MTH3D_M_vAddVector ( p_stCurrentPosition, p_stPreviousPosition, &stTranslation );
}

void __cdecl MEC_fn_vAddSpeed
(
	struct DNM_stDynamics *p_stDynamic,
	MTH_tdxReal xDT,
	POS_tdxHandleToPosition hMatrix,
	POS_tdxHandleToPosition hInvMatrix
)
{
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH3D_tdstVector *p_stPreviousPosition, *p_stCurrentPosition;
	MTH3D_tdstVector stTranslation;
	MTH3D_tdstVector* pstAddSpeed;
	MTH3D_tdstVector stAddMove;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix =  DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	pstAddSpeed = DNM_M_pDynamicsGetAddSpeed ( p_stDynamic );
	MTH3D_M_vMulScalarVector ( &stAddMove, xDT, pstAddSpeed );

	p_stPreviousPosition = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	MTH3D_M_vSubVector ( &stTranslation, p_stCurrentPosition, p_stPreviousPosition);

	if (DNM_M_bDynamicsIsRelativeAddSpeed(p_stDynamic) && !MTH3D_M_bIsNullVector(&stTranslation))
	{
		MEC_fn_vInvertMatrix (p_stDynamic,hInvMatrix,hMatrix);
		POS_fn_vRotateVector ( &stTranslation, hInvMatrix, &stTranslation );
	}

	if (DNM_M_bDynamicsIsAddSpeedX(p_stDynamic)) MTH3D_M_vSetXofVector (&stTranslation,MTH_M_xAdd(MTH3D_M_xGetXofVector(&stTranslation),MTH3D_M_xGetXofVector(&stAddMove)));
	if (DNM_M_bDynamicsIsAddSpeedY(p_stDynamic)) MTH3D_M_vSetYofVector (&stTranslation,MTH_M_xAdd(MTH3D_M_xGetYofVector(&stTranslation),MTH3D_M_xGetYofVector(&stAddMove)));
	if (DNM_M_bDynamicsIsAddSpeedZ(p_stDynamic)) MTH3D_M_vSetZofVector (&stTranslation,MTH_M_xAdd(MTH3D_M_xGetZofVector(&stTranslation),MTH3D_M_xGetZofVector(&stAddMove)));

	if (DNM_M_bDynamicsIsRelativeAddSpeed(p_stDynamic) && !MTH3D_M_bIsNullVector(&stTranslation)) POS_fn_vRotateVector ( &stTranslation, hMatrix, &stTranslation );

	MTH3D_M_vAddVector ( p_stCurrentPosition, p_stPreviousPosition, &stTranslation );
}

void __cdecl MEC_fn_vProposeSpeed(struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT,
	POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix)
{
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH3D_tdstVector *p_stPreviousPosition, *p_stCurrentPosition;
	MTH3D_tdstVector stTranslation;
	MTH3D_tdstVector* pstProposeSpeed;
	MTH3D_tdstVector stProposeMove;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	pstProposeSpeed = DNM_M_pDynamicsGetProposeSpeed ( p_stDynamic );

	MTH3D_M_vMulScalarVector ( &stProposeMove, xDT, pstProposeSpeed );

	p_stPreviousPosition = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );

	MTH3D_M_vSubVector ( &stTranslation, p_stCurrentPosition, p_stPreviousPosition);

	if (DNM_M_bDynamicsIsRelativeProposeSpeed(p_stDynamic) && !MTH3D_M_bIsNullVector(&stTranslation))
	{
		MEC_fn_vInvertMatrix (p_stDynamic,hInvMatrix,hMatrix);
		POS_fn_vRotateVector ( &stTranslation, hInvMatrix, &stTranslation );
	}

	if (DNM_M_bDynamicsIsProposeSpeedX(p_stDynamic)) MTH3D_M_vSetXofVector (&stTranslation, MTH3D_M_xGetXofVector(&stProposeMove));
	if (DNM_M_bDynamicsIsProposeSpeedY(p_stDynamic)) MTH3D_M_vSetYofVector (&stTranslation, MTH3D_M_xGetYofVector(&stProposeMove));
	if (DNM_M_bDynamicsIsProposeSpeedZ(p_stDynamic)) MTH3D_M_vSetZofVector (&stTranslation, MTH3D_M_xGetZofVector(&stProposeMove));

	if (DNM_M_bDynamicsIsRelativeProposeSpeed(p_stDynamic) && !MTH3D_M_bIsNullVector(&stTranslation))
		POS_fn_vRotateVector ( &stTranslation, hMatrix, &stTranslation );

	MTH3D_M_vAddVector ( p_stCurrentPosition, p_stPreviousPosition, &stTranslation );
}

void __cdecl MEC_fn_vAddStream (
	struct DNM_stDynamics *p_stDynamic,
	MTH_tdxReal xDT,
	ACP_tdxBool bSlide
)
{
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH3D_tdstVector *p_stCurrentPosition;
	MTH3D_tdstVector stTranslation;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	MEC_fn_vComputeStream ( &stTranslation, p_stDynamic, xDT, bSlide);

	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	MTH3D_M_vAddVector ( p_stCurrentPosition, p_stCurrentPosition, &stTranslation );
}

void __cdecl MEC_fn_vImposeRotation	( struct DNM_stDynamics *p_stDynamic )
{
	MTH3D_tdstMatrix* p_stImposeRotationMatrix;
	POS_tdxHandleToPosition hCurrentMatrix;
	MTH3D_tdstVector stI, stJ, stK;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	p_stImposeRotationMatrix = DNM_M_p_stDynamicsGetImposeRotationMatrix (p_stDynamic);

	MTH3D_M_vGetVectorsInMatrix ( &stI, &stJ, &stK, p_stImposeRotationMatrix );
	POS_fn_vSetRotationMatrix ( hCurrentMatrix, &stI, &stJ, &stK );
}

void __cdecl MEC_fn_vAdditionnalTranslation ( struct DNM_stDynamics *p_stDynamic )
{
	POS_tdxHandleToPosition hCurrentMatrix;
	MTH3D_tdstVector *p_stTranslation;
	MTH3D_tdstVector* p_stAdditionnalTranslation;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	p_stAdditionnalTranslation = DNM_M_pDynamicsGetAddTranslation (p_stDynamic);

	p_stTranslation = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	MTH3D_M_vAddVector ( p_stTranslation, p_stTranslation, p_stAdditionnalTranslation);
}

void __cdecl MEC_fn_vPositionLimit ( struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stSafePreviousPosition )
{
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH3D_tdstVector *p_stPreviousPosition, *p_stCurrentPosition;

	if (!DNM_M_bDynamicsIsLimit(p_stDynamic)) return;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);
	p_stPreviousPosition = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );

	if (DNM_M_bDynamicsIsLimitX(p_stDynamic))
	{
		MTH_tdxReal	xXMin, xXMax, xX;
		xXMin = MTH_M_xMin ( MTH3D_M_xGetXofVector (p_stPreviousPosition), MTH3D_M_xGetXofVector (p_stCurrentPosition) );
		xXMax = MTH_M_xMax ( MTH3D_M_xGetXofVector (p_stPreviousPosition), MTH3D_M_xGetXofVector (p_stCurrentPosition) );
		xX = MTH3D_M_xGetXofVector ( DNM_M_pDynamicsGetLimit(p_stDynamic) );

		if ( MTH_M_bLessEqual(xXMin,xX)  && MTH_M_bLess(xX,xXMax) )
		{
			MTH3D_M_vSetXofVector (p_stCurrentPosition,MTH3D_M_xGetXofVector(p_stSafePreviousPosition));
		}
	}

	if (DNM_M_bDynamicsIsLimitY(p_stDynamic))
	{
		MTH_tdxReal	xYMin, xYMax, xY;
		xYMin = MTH_M_xMin ( MTH3D_M_xGetYofVector (p_stPreviousPosition), MTH3D_M_xGetYofVector (p_stCurrentPosition) );
		xYMax = MTH_M_xMax ( MTH3D_M_xGetYofVector (p_stPreviousPosition), MTH3D_M_xGetYofVector (p_stCurrentPosition) );
		xY = MTH3D_M_xGetYofVector ( DNM_M_pDynamicsGetLimit(p_stDynamic) );

		if ( MTH_M_bLessEqual (xYMin,xY)  && MTH_M_bLess (xY,xYMax) )
		{
			MTH3D_M_vSetYofVector (p_stCurrentPosition,MTH3D_M_xGetYofVector(p_stSafePreviousPosition));
		}
	}

	if (DNM_M_bDynamicsIsLimitZ(p_stDynamic))
	{
		MTH_tdxReal	xZMin, xZMax, xZ;
		xZMin = MTH_M_xMin ( MTH3D_M_xGetZofVector (p_stPreviousPosition), MTH3D_M_xGetZofVector (p_stCurrentPosition) );
		xZMax = MTH_M_xMax ( MTH3D_M_xGetZofVector (p_stPreviousPosition), MTH3D_M_xGetZofVector (p_stCurrentPosition) );
		xZ = MTH3D_M_xGetZofVector ( DNM_M_pDynamicsGetLimit(p_stDynamic) );

		if ( MTH_M_bLessEqual(xZMin,xZ)  && MTH_M_bLess(xZ,xZMax) )
		{
			MTH3D_M_vSetZofVector (p_stCurrentPosition,MTH3D_M_xGetZofVector(p_stSafePreviousPosition));
		}
	}
}

void __cdecl MEC_fn_vSpeedLimit
(
	struct DNM_stDynamics *p_stDynamic,
	MTH_tdxReal xDT,
	POS_tdxHandleToPosition hMatrix,
	POS_tdxHandleToPosition hInvMatrix
)
{
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH3D_tdstVector *p_stPreviousPosition, *p_stCurrentPosition;
	MTH3D_tdstVector stMove;
	MTH3D_tdstVector stCorrectMove;
	MTH3D_tdstVector stMaxMove;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	p_stPreviousPosition = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	MTH3D_M_vSubVector ( &stMove, p_stCurrentPosition, p_stPreviousPosition );

	MEC_fn_vInvertMatrix (p_stDynamic,hInvMatrix,hMatrix);
	POS_fn_vRotateVector ( &stMove, hInvMatrix, &stMove );

	MTH3D_M_vCopyVector ( &stMaxMove, DNM_M_pDynamicsGetMaxSpeed(p_stDynamic) );
	MTH3D_M_vMulScalarVector ( &stMaxMove, xDT, &stMaxMove );
	MTH3D_M_vCopyVector ( &stCorrectMove, &stMove );

	if (MTH_M_bGreater(MTH_M_xAbs(MTH3D_M_xGetXofVector(&stMove)),MTH3D_M_xGetXofVector(&stMaxMove)))
		MTH3D_M_vSetXofVector ( &stCorrectMove, MTH_M_xMul ( MTH3D_M_xGetXofVector(&stMaxMove), MTH_M_xSign(MTH3D_M_xGetXofVector(&stMove))) );

	if (MTH_M_bGreater(MTH_M_xAbs(MTH3D_M_xGetYofVector(&stMove)),MTH3D_M_xGetYofVector(&stMaxMove)))
		MTH3D_M_vSetYofVector ( &stCorrectMove, MTH_M_xMul ( MTH3D_M_xGetYofVector(&stMaxMove), MTH_M_xSign(MTH3D_M_xGetYofVector(&stMove))) );

	if (MTH_M_bGreater(MTH_M_xAbs(MTH3D_M_xGetZofVector(&stMove)),MTH3D_M_xGetZofVector(&stMaxMove)))
		MTH3D_M_vSetZofVector ( &stCorrectMove, MTH_M_xMul ( MTH3D_M_xGetZofVector(&stMaxMove), MTH_M_xSign(MTH3D_M_xGetZofVector(&stMove))) );

	POS_fn_vRotateVector ( &stCorrectMove, hMatrix, &stCorrectMove );

	MTH3D_M_vAddVector ( p_stCurrentPosition, p_stPreviousPosition, &stCorrectMove );
}

void __cdecl MEC_fn_vAdjustScaleData
(
	struct DNM_stDynamics *p_stDynamic,
	POS_tdxHandleToPosition hMatrix,
	POS_tdxHandleToPosition hInvMatrix
)
{
	POS_tdxHandleToPosition hPreviousMatrix, hCurrentMatrix;
	MTH3D_tdstVector *p_stPreviousPosition, *p_stCurrentPosition;
	MTH3D_tdstVector stTranslation;

	hCurrentMatrix = DNM_M_p_stDynamicsGetCurrentMatrix (p_stDynamic);
	hPreviousMatrix = DNM_M_p_stDynamicsGetPreviousMatrix (p_stDynamic);

	MEC_fn_vInvertMatrix (p_stDynamic,hInvMatrix,hMatrix);

	p_stPreviousPosition = POS_fn_p_stGetTranslationVector ( hPreviousMatrix );
	p_stCurrentPosition = POS_fn_p_stGetTranslationVector ( hCurrentMatrix );
	MTH3D_M_vSubVector ( &stTranslation, p_stCurrentPosition, p_stPreviousPosition);

	POS_fn_vRotateVector ( &stTranslation, hInvMatrix, &stTranslation );
	MEC_fn_vAdjustScaleVector ( p_stDynamic, &stTranslation );
	POS_fn_vRotateVector ( &stTranslation, hMatrix, &stTranslation );

	MTH3D_M_vAddVector ( p_stCurrentPosition, p_stPreviousPosition, &stTranslation );

	MTH3D_M_vCopyVector ( &stTranslation, DNM_M_pDynamicsGetImposeSpeed(p_stDynamic) );
	if (!DNM_M_bDynamicsIsRelativeImposeSpeed(p_stDynamic)) POS_fn_vRotateVector ( &stTranslation, hInvMatrix, &stTranslation );
	MEC_fn_vAdjustScaleVector ( p_stDynamic, &stTranslation );
	if (!DNM_M_bDynamicsIsRelativeImposeSpeed(p_stDynamic)) POS_fn_vRotateVector ( &stTranslation, hMatrix, &stTranslation );
	DNM_M_vDynamicsSetImposeSpeed (p_stDynamic,&stTranslation)

	MTH3D_M_vCopyVector ( &stTranslation, DNM_M_pDynamicsGetProposeSpeed(p_stDynamic) );
	if (!DNM_M_bDynamicsIsRelativeProposeSpeed(p_stDynamic)) POS_fn_vRotateVector ( &stTranslation, hInvMatrix, &stTranslation );
	MEC_fn_vAdjustScaleVector ( p_stDynamic, &stTranslation );
	if (!DNM_M_bDynamicsIsRelativeImposeSpeed(p_stDynamic)) POS_fn_vRotateVector ( &stTranslation, hMatrix, &stTranslation );
	DNM_M_vDynamicsSetProposeSpeed (p_stDynamic,&stTranslation)

	MTH3D_M_vCopyVector ( &stTranslation, DNM_M_pDynamicsGetAddSpeed(p_stDynamic) );
	if (!DNM_M_bDynamicsIsRelativeAddSpeed(p_stDynamic)) POS_fn_vRotateVector ( &stTranslation, hInvMatrix, &stTranslation );
	MEC_fn_vAdjustScaleVector ( p_stDynamic, &stTranslation );
	if (!DNM_M_bDynamicsIsRelativeImposeSpeed(p_stDynamic)) POS_fn_vRotateVector ( &stTranslation, hMatrix, &stTranslation );
	DNM_M_vDynamicsSetAddSpeed (p_stDynamic,&stTranslation)
}
