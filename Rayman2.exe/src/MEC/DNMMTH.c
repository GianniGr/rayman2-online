#include <stdio.h>
#include <math.h>
#include "MEC/DNMMth.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"

void __cdecl MTH_fn_vVectorPlaneProjection (MTH3D_tdstVector *_p_stResult, MTH3D_tdstVector *_p_stSource, MTH3D_tdstVector *_p_stPlaneNorm, MTH3D_tdstVector *_p_stProjDirection)
{
	MTH3D_tdstVector a_stVector[1];
	MTH3D_tdstVector *p_stTmp = a_stVector;

	MTH_tdxReal xAlpha;
	MTH_tdxReal xDotProduct;

	if (_p_stProjDirection != _p_stPlaneNorm)
		xDotProduct = MTH3D_M_xDotProductVector(_p_stProjDirection, _p_stPlaneNorm);
	else
		xDotProduct = MTH_C_ONE;

	/* 0x4406EB */
	if (!MTH_M_bEqualZero(xDotProduct))
	{
		xAlpha = MTH_M_xNeg(MTH3D_M_xDotProductVector(_p_stSource, _p_stPlaneNorm));

		xAlpha = MTH_M_xDiv(xAlpha, xDotProduct);

		MTH3D_M_vCopyVector(p_stTmp, _p_stProjDirection);
		MTH3D_M_vMulScalarVector(p_stTmp, xAlpha, p_stTmp);

		if (_p_stResult != _p_stSource)
			MTH3D_M_vCopyVector(_p_stResult, _p_stSource);

		MTH3D_M_vAddVector(_p_stResult, _p_stResult, p_stTmp);
	}
}

MTH_tdstRotation * __cdecl MTH_p_stRotationComputeRotationWith2Vectors (MTH_tdstRotation *_p_stResult, MTH3D_tdstVector *_p_stSrcUnitVector, MTH3D_tdstVector *_p_stImaUnitVector)
{
	MTH3D_tdstVector *p_stAxis;
	MTH_tdxReal xCos;
	MTH_tdxReal xEpsilon = MTH_M_xConstFloatToReal(1.0e-5f);

	p_stAxis = MTH_M_p_stRotationGetAxis(_p_stResult);
	MTH3D_M_vCrossProductVectorWithoutBuffer(p_stAxis, _p_stSrcUnitVector, _p_stImaUnitVector);

	if (MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetXofVector(p_stAxis), xEpsilon) &&
	    MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetYofVector(p_stAxis), xEpsilon) &&
	    MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetZofVector(p_stAxis), xEpsilon))
	{
		if (MTH_M_bEqualWithEpsilon(MTH3D_M_xGetXofVector(_p_stSrcUnitVector), MTH3D_M_xGetXofVector(_p_stImaUnitVector), xEpsilon) &&
		    MTH_M_bEqualWithEpsilon(MTH3D_M_xGetYofVector(_p_stSrcUnitVector), MTH3D_M_xGetYofVector(_p_stImaUnitVector), xEpsilon) &&
		    MTH_M_bEqualWithEpsilon(MTH3D_M_xGetZofVector(_p_stSrcUnitVector), MTH3D_M_xGetZofVector(_p_stImaUnitVector), xEpsilon))
			{ MTH_M_RotationSetNull(_p_stResult); }
		else
			{

				MTH_M_xRotationSetAngle(_p_stResult, MTH_C_Pi);

			}
	}
	else
	{
		MTH3D_M_vNormalizeVector(p_stAxis, p_stAxis);

		xCos = MTH3D_M_xDotProductVector(_p_stSrcUnitVector, _p_stImaUnitVector);
		if (MTH_M_bLessEqual(xCos, MTH_C_MinusONE))
			{
				MTH_M_xRotationSetAngle(_p_stResult,MTH_C_Pi);
			}
		else if (MTH_M_bGreaterEqual(xCos, MTH_C_ONE))
			{ MTH_M_RotationSetNull(_p_stResult); }
		else
			{
				MTH_M_xRotationSetAngle(_p_stResult,MTH_M_xACos(xCos));
			}
	}

	return _p_stResult;
}

MTH3D_tdstVector * __cdecl MTH_p_stRotationMulVector (MTH_tdstRotation *_p_stRotation, MTH3D_tdstVector *_p_stSource, MTH3D_tdstVector *_p_stResult)
{
	MTH3D_tdstVector stTmp0, stTmp1;
	MTH3D_tdstVector *p_stAxis;
	MTH_tdxReal xCos, xSin, xAngle;

	xAngle = MTH_M_xRotationGetAngle(_p_stRotation);
	xCos = MTH_M_xCos(xAngle);
	xSin = MTH_M_xSin(xAngle);
	p_stAxis = MTH_M_p_stRotationGetAxis(_p_stRotation);

	/* the retail compiler keeps the sine, and the dot product times (1 - cos), on the x87 stack
	 * (53 bits): each component of the two terms is rounded once, at its store (MTH/MTH_def.h;
	 * docs/DEVIATIONS.md 58) */
	{
		double dSin = sin((double)xAngle);
		double dValue = ((double)MTH3D_M_xGetXofVector(p_stAxis) * MTH3D_M_xGetXofVector(_p_stSource)
		               + (double)MTH3D_M_xGetYofVector(p_stAxis) * MTH3D_M_xGetYofVector(_p_stSource)
		               + (double)MTH3D_M_xGetZofVector(p_stAxis) * MTH3D_M_xGetZofVector(_p_stSource))
		              * (1.0 - (double)xCos);

		MTH3D_M_vCrossProductVector(&stTmp0, p_stAxis, _p_stSource);
		MTH3D_M_vSetXofVector(&stTmp0, (MTH_tdxReal)(dSin * MTH3D_M_xGetXofVector(&stTmp0)));
		MTH3D_M_vSetYofVector(&stTmp0, (MTH_tdxReal)(dSin * MTH3D_M_xGetYofVector(&stTmp0)));
		MTH3D_M_vSetZofVector(&stTmp0, (MTH_tdxReal)(dSin * MTH3D_M_xGetZofVector(&stTmp0)));

		MTH3D_M_vSetXofVector(&stTmp1, (MTH_tdxReal)(dValue * MTH3D_M_xGetXofVector(p_stAxis)));
		MTH3D_M_vSetYofVector(&stTmp1, (MTH_tdxReal)(dValue * MTH3D_M_xGetYofVector(p_stAxis)));
		MTH3D_M_vSetZofVector(&stTmp1, (MTH_tdxReal)(dValue * MTH3D_M_xGetZofVector(p_stAxis)));
	}

	if(_p_stSource != _p_stResult)
		MTH3D_M_vCopyVector(_p_stResult, _p_stSource);
	MTH3D_M_vMulScalarVector(_p_stResult, xCos, _p_stResult);

	MTH3D_M_vAddVector(_p_stResult, _p_stResult, &stTmp1);
	MTH3D_M_vAddVector(_p_stResult, _p_stResult, &stTmp0);

	return _p_stResult;
}
