#include "cpa_std.h"
#include "MMG/CpaMmg.h"
#include "POS.h"
#include "MTH/MTH_flt.h"

#include "POS/PosProto.h"

#define CAM_C_xAngleEpsilon  ((MTH_tdxReal)1.0e-4f)

/* 0x00510BA0 */
extern POS_tdstCompletePosition *POS_g_p_stIdentityMatrix;

static __inline void fn_vSetMatrixAsIdentity(MTH3D_tdstMatrix *_hMatrix)
{
	*_hMatrix = POS_g_p_stIdentityMatrix->stRotationMatrixPriv;
}

void POS_fn_vSetIdentityMatrix(POS_tdxHandleToPosition _hMatrix)
{

	POS_fn_vCopyMatrix(_hMatrix, (POS_tdstCompletePosition *) POS_g_p_stIdentityMatrix);
}

void POS_fn_vMulMatrixVertex(MTH3D_tdstVector *_p_stDest,
                             POS_tdxHandleToPosition _hMatrix,
                             MTH3D_tdstVector *_p_stSource)
{
    switch (_hMatrix->ulType) {
    case POS_C_ulIdentityMatrixFlag:
        if (_p_stDest != _p_stSource) {
            MTH3D_M_vCopyVector(_p_stDest, _p_stSource);
        }
        break;

    case POS_C_ulTranslationMatrixFlag:
        {
            MTH3D_M_vAddVector(_p_stDest, &_hMatrix->stTranslationVectorPriv, _p_stSource);
        }
        break;

    case POS_C_ulRotationMatrixFlag:

        MTH3D_M_vMulMatrixVector(_p_stDest, &_hMatrix->stRotationMatrixPriv, _p_stSource);
        MTH3D_M_vAddVector(_p_stDest, &_hMatrix->stTranslationVectorPriv, _p_stDest);
        break;

    case POS_C_ulCompleteMatrixFlag:
        MTH3D_M_vMulMatrixVector(_p_stDest, &_hMatrix->stTransformMatrixPriv, _p_stSource);
        MTH3D_M_vAddVector(_p_stDest, &_hMatrix->stTranslationVectorPriv, _p_stDest);
        break;

    default:
        *(volatile long *)0x00000000 = 5;  /* no such matrix type: stops here, as the original */
        break;
    }
}

void POS_fn_vMulMatrixVector(MTH3D_tdstVector *_p_stDest,
                             POS_tdxHandleToPosition _hMatrix,
                             MTH3D_tdstVector *_p_stSource)
{
    M_CheckPointer(_p_stDest);
    M_CheckPointer(_hMatrix);
    M_CheckPointer(_p_stSource);

    switch ( _hMatrix->ulType )
    {
    case POS_C_ulIdentityMatrixFlag:
    case POS_C_ulTranslationMatrixFlag:

        if ( _p_stDest != _p_stSource )
        {
            MTH3D_M_vCopyVector(_p_stDest, _p_stSource);
        }
        break;

    case POS_C_ulRotationMatrixFlag:
        MTH3D_M_vMulMatrixVector(_p_stDest, &_hMatrix->stRotationMatrixPriv, _p_stSource);
        break;

    case POS_C_ulCompleteMatrixFlag:
        MTH3D_M_vMulMatrixVector(_p_stDest, &_hMatrix->stTransformMatrixPriv, _p_stSource);
        break;

    default:
        *(volatile long *)0x00000000 = 5;  /* no such matrix type: stops here, as the original */
        break;
    }
}

void POS_fn_vRotateVector(MTH3D_tdstVector *_p_stDest,
                          POS_tdxHandleToPosition _hMatrix,
                          MTH3D_tdstVector *_p_stSource)
{
    switch (_hMatrix->ulType) {
    case POS_C_ulIdentityMatrixFlag:
    case POS_C_ulTranslationMatrixFlag:
        if (_p_stDest != _p_stSource) {
            MTH3D_M_vCopyVector(_p_stDest,_p_stSource);
        }
        break;

    case POS_C_ulRotationMatrixFlag:
    case POS_C_ulCompleteMatrixFlag:
        MTH3D_M_vMulMatrixVector(_p_stDest, &_hMatrix->stRotationMatrixPriv, _p_stSource);
        break;

    default:
        *(volatile long *)0x00000000 = 5;  /* no such matrix type: stops here, as the original */
        break;
    }
}
void POS_fn_vInvertIsoMatrix(POS_tdxHandleToPosition _hDest, POS_tdxHandleToPosition _hSource)
{
	switch ( _hSource->ulType )
	{
	case POS_C_ulIdentityMatrixFlag:
		if ( _hDest != _hSource )
	    {
			POS_fn_vSetIdentityMatrix( _hDest );
    	}
		break;

	case POS_C_ulTranslationMatrixFlag:
		MTH3D_M_vNegVector(&_hDest->stTranslationVectorPriv, &_hSource->stTranslationVectorPriv);
		if ( _hDest != _hSource )
		{
			fn_vSetMatrixAsIdentity(&_hDest->stTransformMatrixPriv);
			fn_vSetMatrixAsIdentity(&_hDest->stRotationMatrixPriv);

			_hDest->ulType = POS_C_ulTranslationMatrixFlag;
		}
		break;

	default:
	    {
			MTH3D_tdstVector stVertex;

			if ( _hDest != _hSource )
			{
				MTH3D_M_vTranspMatrixWithoutBuffer(&_hDest->stRotationMatrixPriv, &_hSource->stRotationMatrixPriv);
			}
			else
			{
				MTH3D_M_vTranspMatrix(&_hDest->stRotationMatrixPriv, &_hSource->stRotationMatrixPriv);
			}

			MTH3D_M_vCopyMatrix(&_hDest->stTransformMatrixPriv, &_hDest->stRotationMatrixPriv);

			MTH3D_M_vNegVector(&stVertex, &_hSource->stTranslationVectorPriv);

  			MTH3D_M_vMulMatrixVector(&_hDest->stTranslationVectorPriv, &_hDest->stTransformMatrixPriv, &stVertex);

	 		_hDest->ulType = POS_C_ulRotationMatrixFlag;
	    }
		break;
	}
}

void POS_fn_vInvertMatrix(POS_tdxHandleToPosition _hDest, POS_tdxHandleToPosition _hSource)
{
	if(_hSource->ulType <= POS_C_ulRotationMatrixFlag )
	{
		POS_fn_vInvertIsoMatrix(_hDest, _hSource);
	}
	else
	{
	   	MTH3D_tdstVector stVertex;

		if ( _hDest != _hSource )
		{
			MTH3D_M_vTranspMatrixWithoutBuffer(&_hDest->stRotationMatrixPriv, &_hSource->stRotationMatrixPriv);
		}
		else
		{
			MTH3D_M_vTranspMatrix(&_hDest->stRotationMatrixPriv, &_hSource->stRotationMatrixPriv);
		}

		MTH3D_M_vInverMatrix(&_hDest->stTransformMatrixPriv, &_hSource->stTransformMatrixPriv);

		MTH3D_M_vNegVector(&stVertex, &_hSource->stTranslationVectorPriv);
		MTH3D_M_vMulMatrixVector(&_hDest->stTranslationVectorPriv, &_hDest->stTransformMatrixPriv, &stVertex);

		_hDest->ulType = POS_C_ulCompleteMatrixFlag;
	}
}

void POS_fn_vNormalizeMatrix(POS_tdxHandleToPosition _hMatrix)
{
	if ( _hMatrix->ulType >= POS_C_ulRotationMatrixFlag )
	{
		MTH3D_tdstVector *p_stI , *p_stJ , *p_stK ;

		POS_fn_vGetRotationVector( _hMatrix , &p_stI , &p_stJ , &p_stK ) ;

		MTH3D_M_vCrossProductVectorWithoutBuffer( p_stJ , p_stK , p_stI ) ;

		MTH3D_M_vNormalizeVector( p_stI,p_stI ) ;
		MTH3D_M_vNormalizeVector( p_stJ,p_stJ ) ;
		MTH3D_M_vCrossProductVectorWithoutBuffer( p_stK , p_stI , p_stJ ) ;

		MTH3D_M_vCopyMatrix( &_hMatrix->stTransformMatrixPriv, &_hMatrix->stRotationMatrixPriv);
		_hMatrix->ulType = POS_C_ulRotationMatrixFlag;
	}
}

void POS_fn_vMulMatrixMatrix(POS_tdxHandleToPosition _hDest,
                             POS_tdxHandleToPosition _hA,
                             POS_tdxHandleToPosition _hB)
{

	POS_tdstCompletePosition stTempMatrix , *p_stResult;
	unsigned long ulResultType;
	M_CheckPointer(_hDest);
	M_CheckPointer(_hA);
	M_CheckPointer(_hB);

	if (_hA->ulType == POS_C_ulIdentityMatrixFlag )
	{
		if ( _hB != _hDest )
			POS_fn_vCopyMatrix(_hDest, _hB);
		return;
	}

	if ( _hB->ulType == POS_C_ulIdentityMatrixFlag )
	{
		if ( _hA != _hDest )
			POS_fn_vCopyMatrix(_hDest, _hA);
		return;
	}

	if ( (_hDest == _hA) || (_hDest == _hB) )
		p_stResult = &stTempMatrix;
	else
		p_stResult = _hDest;

	ulResultType = (_hA->ulType > _hB->ulType) ? _hA->ulType : _hB->ulType;

	MTH3D_M_vTransformVectorWithoutBuffer(&p_stResult->stTranslationVectorPriv, &_hA->stTransformMatrixPriv, &_hB->stTranslationVectorPriv, &_hA->stTranslationVectorPriv);

	MTH3D_M_vMulMatrixMatrixWithoutBuffer(&p_stResult->stRotationMatrixPriv, &_hA->stRotationMatrixPriv, &_hB->stRotationMatrixPriv);

	if ( ulResultType <= POS_C_ulRotationMatrixFlag )
	{
		MTH3D_M_vCopyMatrix( &p_stResult->stTransformMatrixPriv, &p_stResult->stRotationMatrixPriv );
	}
	else
	{
		MTH3D_M_vMulMatrixMatrixWithoutBuffer(&p_stResult->stTransformMatrixPriv, &_hA->stTransformMatrixPriv, &_hB->stTransformMatrixPriv );
	}

	if( _hDest != p_stResult )
		POS_fn_vCopyMatrix(_hDest, p_stResult);

	_hDest->ulType = ulResultType;
}

void POS_fn_vRotatePositionAroundAxis(POS_tdxHandleToPosition _hPos,
                                      MTH3D_tdstVector *_p_stAxisVector,
                                      MTH_tdxReal _xAngle)
{
    MTH3D_tdstMatrix stMatrix;
    MTH3D_tdstVector stAxis;
    MTH_tdxReal xSinAngle;

    _xAngle   = MTH_M_xMul(_xAngle, MTH_C_Inv2);
    xSinAngle = MTH_M_xSin(_xAngle);
    _xAngle   = MTH_M_xCos(_xAngle);

    MTH3D_M_vMulScalarVector(&stAxis, xSinAngle, _p_stAxisVector);

    POS_fn_vQuatToMat(&stMatrix, stAxis.xX, stAxis.xY, stAxis.xZ, _xAngle);

    if (_hPos->ulType <= POS_C_ulTranslationMatrixFlag)
    {   MTH3D_M_vCopyMatrix(&_hPos->stRotationMatrixPriv, &stMatrix);   }
    else
        {
            MTH3D_M_vMulMatrixMatrix(&_hPos->stRotationMatrixPriv, &_hPos->stRotationMatrixPriv, &stMatrix);
        }

    if (_hPos->ulType <= POS_C_ulRotationMatrixFlag)
    {   MTH3D_M_vCopyMatrix(&_hPos->stTransformMatrixPriv, &_hPos->stRotationMatrixPriv);   }
    else
        MTH3D_M_vMulMatrixMatrix(&_hPos->stTransformMatrixPriv, &_hPos->stTransformMatrixPriv, &stMatrix);

    MTH3D_M_vMulMatrixVector(&_hPos->stTranslationVectorPriv, &stMatrix, &_hPos->stTranslationVectorPriv);

    _hPos->ulType = (_hPos->ulType > POS_C_ulRotationMatrixFlag) ? _hPos->ulType : POS_C_ulRotationMatrixFlag;
}

void POS_fn_vRotatePositionAroundAxisNoTranslation(POS_tdxHandleToPosition _hPos,
                                                    MTH3D_tdstVector *_p_stAxisVector,
                                                    MTH_tdxReal _xAngle)
{
	MTH3D_tdstMatrix stMatrix;
	MTH3D_tdstVector stAxis ;
	MTH_tdxReal xSinAngle;

	_xAngle		= MTH_M_xMul(_xAngle,MTH_C_Inv2);
	xSinAngle	= MTH_M_xSin(_xAngle);
	_xAngle		= MTH_M_xCos(_xAngle);

	MTH3D_M_vMulScalarVector ( & stAxis , xSinAngle , _p_stAxisVector ) ;

	POS_fn_vQuatToMat ( & stMatrix , stAxis . xX , stAxis . xY , stAxis . xZ , _xAngle ) ;

	if ( _hPos->ulType <= POS_C_ulTranslationMatrixFlag )
	{

		MTH3D_M_vCopyMatrix(&_hPos->stRotationMatrixPriv, &stMatrix);
	}
	else
	{
		MTH3D_M_vMulMatrixMatrix(&_hPos->stRotationMatrixPriv, &_hPos->stRotationMatrixPriv, &stMatrix);
	}

	if ( _hPos->ulType <= POS_C_ulRotationMatrixFlag )
	{
		MTH3D_M_vCopyMatrix(&_hPos->stTransformMatrixPriv, &_hPos->stRotationMatrixPriv);
	}
	else
	{
		MTH3D_M_vMulMatrixMatrix(&_hPos->stTransformMatrixPriv, &_hPos->stTransformMatrixPriv, &stMatrix);
	}

	_hPos->ulType = (_hPos->ulType > POS_C_ulRotationMatrixFlag) ? _hPos->ulType : POS_C_ulRotationMatrixFlag;
}

/* 0x00445BE0 */
void POS_fn_vRotateX(POS_tdxHandleToPosition hMatrix, MTH_tdxReal xXAngle)
{
    MTH3D_tdstVector stI;
    MTH3D_tdstVector stJ;
    MTH3D_tdstVector stK;
    MTH_tdxReal xSin = MTH_M_xSin(xXAngle);
    MTH_tdxReal xCos = MTH_M_xCos(xXAngle);

    MTH3D_M_vSetVectorElements(&stI, MTH_C_ONE, MTH_C_ZERO, MTH_C_ZERO);
    MTH3D_M_vSetVectorElements(&stJ, MTH_C_ZERO, xCos, xSin);
    MTH3D_M_vSetVectorElements(&stK, MTH_C_ZERO, MTH_M_xNeg(xSin), xCos);

    POS_fn_vSetRotationMatrix(hMatrix, &stI, &stJ, &stK);
}

/* 0x00445C70 */
void POS_fn_vRotateZ(POS_tdxHandleToPosition hMatrix, MTH_tdxReal xZAngle)
{
    MTH3D_tdstVector stI;
    MTH3D_tdstVector stJ;
    MTH3D_tdstVector stK;
    MTH_tdxReal xSin = MTH_M_xSin(xZAngle);
    MTH_tdxReal xCos = MTH_M_xCos(xZAngle);

    MTH3D_M_vSetVectorElements(&stI, xCos, xSin, MTH_C_ZERO);
    MTH3D_M_vSetVectorElements(&stJ, MTH_M_xNeg(xSin), xCos, MTH_C_ZERO);
    MTH3D_M_vSetVectorElements(&stK, MTH_C_ZERO, MTH_C_ZERO, MTH_C_ONE);

    POS_fn_vSetRotationMatrix(hMatrix, &stI, &stJ, &stK);
}

void POS_fn_vSetRotationMatrix(POS_tdxHandleToPosition _hMatrix,
                               MTH3D_tdstVector *_p_stI,
                               MTH3D_tdstVector *_p_stJ,
                               MTH3D_tdstVector *_p_stK)
{
	/* 0x00445D00 */
	switch(_hMatrix->ulType)
	{
	case POS_C_ulIdentityMatrixFlag:
	case POS_C_ulTranslationMatrixFlag:
	case POS_C_ulRotationMatrixFlag:
		MTH3D_M_vSetVectorsInMatrix( &_hMatrix->stRotationMatrixPriv, _p_stI, _p_stJ, _p_stK );
		MTH3D_M_vCopyMatrix(&_hMatrix->stTransformMatrixPriv, &_hMatrix->stRotationMatrixPriv);
		_hMatrix->ulType = POS_C_ulRotationMatrixFlag;
		break;

	default:
	    {
			MTH3D_tdstMatrix stScaleMatrix;

			POS_fn_vGetScaleMatrix(_hMatrix, &stScaleMatrix.stCol_0, &stScaleMatrix.stCol_1, &stScaleMatrix.stCol_2);

			MTH3D_M_vSetVectorsInMatrix( &_hMatrix->stRotationMatrixPriv, _p_stI, _p_stJ, _p_stK );

			MTH3D_M_vMulMatrixMatrixWithoutBuffer(&_hMatrix->stTransformMatrixPriv, &_hMatrix->stRotationMatrixPriv, &stScaleMatrix);
	    }
		break;
	}
}

void POS_fn_vGetRotationMatrixCol2(POS_tdxHandleToPosition _hMatrix, MTH3D_tdstVector *_p_stCol2)
{
    MTH3D_M_vGetColumnInMatrix(_p_stCol2, &_hMatrix->stRotationMatrixPriv, 2);
}

/* 0x00445F20 */
void POS_fn_vGetRotationMatrix(POS_tdxHandleToPosition _hMatrix,
                               MTH3D_tdstVector *_p_stI,
                               MTH3D_tdstVector *_p_stJ,
                               MTH3D_tdstVector *_p_stK)
{
    /* 0x00445F20 */
    MTH3D_M_vGetVectorsInMatrix( _p_stI, _p_stJ, _p_stK, &_hMatrix->stRotationMatrixPriv );
}

void POS_fn_vGetRotationVector(POS_tdxHandleToPosition _hMatrix,
                               MTH3D_tdstVector **_p_p_stI,
                               MTH3D_tdstVector **_p_p_stJ,
                               MTH3D_tdstVector **_p_p_stK)
{
    *_p_p_stI = &_hMatrix->stRotationMatrixPriv.stCol_0;
    *_p_p_stJ = &_hMatrix->stRotationMatrixPriv.stCol_1;
    *_p_p_stK = &_hMatrix->stRotationMatrixPriv.stCol_2;
}

void POS_fn_vSetScaleMatrix(POS_tdxHandleToPosition _hMatrix,
                            MTH3D_tdstVector *_p_stI,
                            MTH3D_tdstVector *_p_stJ,
                            MTH3D_tdstVector *_p_stK)
{

	if (MTH_M_bEqualWithEpsilon(_p_stI->xX, MTH_C_ONE, 0.01) &&
		MTH_M_bEqualWithEpsilon(_p_stJ->xY, MTH_C_ONE, 0.01) &&
		MTH_M_bEqualWithEpsilon(_p_stK->xZ, MTH_C_ONE, 0.01))
	{

		MTH3D_M_vCopyMatrix(&_hMatrix->stTransformMatrixPriv,&_hMatrix->stRotationMatrixPriv);

    	_hMatrix->ulType = POS_C_ulRotationMatrixFlag;
		return;
	}

	switch ( _hMatrix->ulType )
	{
	case POS_C_ulIdentityMatrixFlag:
	case POS_C_ulTranslationMatrixFlag:
		MTH3D_M_vSetVectorsInMatrix(&_hMatrix->stTransformMatrixPriv, _p_stI, _p_stJ, _p_stK);
		_hMatrix->ulType = POS_C_ulCompleteMatrixFlag;
		break;

	default:
	    {
	    	MTH3D_tdstMatrix stScaleMatrix;
			MTH3D_M_vSetVectorsInMatrix( &stScaleMatrix, _p_stI, _p_stJ, _p_stK );
			MTH3D_M_vMulMatrixMatrixWithoutBuffer( &_hMatrix->stTransformMatrixPriv, &_hMatrix->stRotationMatrixPriv, &stScaleMatrix);
			_hMatrix->ulType = POS_C_ulCompleteMatrixFlag;
	    }
		break;
	}
}

MTH_tdxReal POS_fn_xGetXScale(POS_tdstCompletePosition *_hMatrix)
{

    MTH_tdxReal xResult = MTH_C_ONE;
    if (_hMatrix->ulType > POS_C_ulRotationMatrixFlag)
    {
        MTH_tdxReal xX = _hMatrix->stTransformMatrixPriv.stCol_0.xX;
        MTH_tdxReal xY = _hMatrix->stTransformMatrixPriv.stCol_1.xX;
        MTH_tdxReal xZ = _hMatrix->stTransformMatrixPriv.stCol_2.xX;
        xResult = MTH_M_xSqrt(xX * xX + xY * xY + xZ * xZ);
    }
    return xResult;
}

MTH_tdxReal POS_fn_xGetYScale(POS_tdstCompletePosition *_hMatrix)
{

    MTH_tdxReal xResult = MTH_C_ONE;
    if (_hMatrix->ulType > POS_C_ulRotationMatrixFlag)
    {
        MTH_tdxReal xX = _hMatrix->stTransformMatrixPriv.stCol_0.xY;
        MTH_tdxReal xY = _hMatrix->stTransformMatrixPriv.stCol_1.xY;
        MTH_tdxReal xZ = _hMatrix->stTransformMatrixPriv.stCol_2.xY;
        xResult = MTH_M_xSqrt(xX * xX + xY * xY + xZ * xZ);
    }
    return xResult;
}

void POS_fn_vGetScaleMatrix(POS_tdxHandleToPosition _hMatrix,
                            MTH3D_tdstVector *_p_stI,
                            MTH3D_tdstVector *_p_stJ,
                            MTH3D_tdstVector *_p_stK)
{
	MTH3D_M_vSetBaseIVector(_p_stI);
	MTH3D_M_vSetBaseJVector(_p_stJ);
	MTH3D_M_vSetBaseKVector(_p_stK);

	if ( _hMatrix->ulType > POS_C_ulRotationMatrixFlag )
	{
	  	MTH3D_tdstMatrix stScaleMatrix;
		MTH3D_M_vMulTranspMatrixMatrixWithoutBuffer(&stScaleMatrix,
													&_hMatrix->stRotationMatrixPriv,
													&_hMatrix->stTransformMatrixPriv);
		MTH3D_M_vGetVectorsInMatrix(_p_stI,_p_stJ,_p_stK,&stScaleMatrix);
	}
}

void POS_fn_vSetZoomMatrix(POS_tdxHandleToPosition _hMatrix, MTH_tdxReal _xZoom)
{

    MTH3D_M_vMulScalarMatrix(&_hMatrix->stTransformMatrixPriv, _xZoom, &_hMatrix->stRotationMatrixPriv);
    _hMatrix->ulType = POS_C_ulCompleteMatrixFlag;
}

void POS_fn_vGetTransformMatrix(POS_tdxHandleToPosition _hMatrix,
                                MTH3D_tdstVector *_p_stI,
                                MTH3D_tdstVector *_p_stJ,
                                MTH3D_tdstVector *_p_stK)
{
    /* 0x004464F0 */
    _p_stI->xX = _hMatrix->stTransformMatrixPriv.stCol_0.xX;
    _p_stI->xY = _hMatrix->stTransformMatrixPriv.stCol_0.xY;
    _p_stI->xZ = _hMatrix->stTransformMatrixPriv.stCol_0.xZ;
    _p_stJ->xX = _hMatrix->stTransformMatrixPriv.stCol_1.xX;
    _p_stJ->xY = _hMatrix->stTransformMatrixPriv.stCol_1.xY;
    _p_stJ->xZ = _hMatrix->stTransformMatrixPriv.stCol_1.xZ;
    _p_stK->xX = _hMatrix->stTransformMatrixPriv.stCol_2.xX;
    _p_stK->xY = _hMatrix->stTransformMatrixPriv.stCol_2.xY;
    _p_stK->xZ = _hMatrix->stTransformMatrixPriv.stCol_2.xZ;
}

void POS_fn_vSetTransformMatrix(POS_tdxHandleToPosition _hMatrix,
                                MTH3D_tdstVector *_p_stI,
                                MTH3D_tdstVector *_p_stJ,
                                MTH3D_tdstVector *_p_stK)
{

    MTH3D_M_vSetVectorsInMatrix(&_hMatrix->stTransformMatrixPriv, _p_stI, _p_stJ, _p_stK);
    _hMatrix->ulType = POS_C_ulCompleteMatrixFlag;
}

void POS_fn_vSetTranslationVector(POS_tdxHandleToPosition _hMatrix, MTH3D_tdstVector *_p_stTrs)
{

    MTH3D_M_vCopyVector( &_hMatrix->stTranslationVectorPriv, _p_stTrs );
    if (_hMatrix->ulType == POS_C_ulIdentityMatrixFlag)
        _hMatrix->ulType = POS_C_ulTranslationMatrixFlag;
}

void POS_fn_vGetTranslationVector(POS_tdxHandleToPosition _hMatrix, MTH3D_tdstVector *_p_stTrs)
{

    MTH3D_M_vCopyVector( _p_stTrs, &_hMatrix->stTranslationVectorPriv );
}

MTH_tdxReal POS_fn_xGetMaxScale(POS_tdxHandleToPosition _hMatrix)
/* The retail code's precision (MTH/MTH_def.h; docs/DEVIATIONS.md 82): the retail compiler keeps
 * the first column's square length on the x87 stack (53 bits) and stores the two others to float
 * locals, each rounded once; the larger value goes unrounded into the square root, which is
 * rounded once, at the caller's store. */
{
	double dRet;
	MTH_tdxReal xL2,xL3;

	if ( _hMatrix->ulType <= POS_C_ulRotationMatrixFlag )
		return MTH_C_ONE;

	dRet = (double)_hMatrix->stTransformMatrixPriv.stCol_0.xX * _hMatrix->stTransformMatrixPriv.stCol_0.xX
	     + (double)_hMatrix->stTransformMatrixPriv.stCol_0.xY * _hMatrix->stTransformMatrixPriv.stCol_0.xY
	     + (double)_hMatrix->stTransformMatrixPriv.stCol_0.xZ * _hMatrix->stTransformMatrixPriv.stCol_0.xZ;
	xL2 = (MTH_tdxReal)( (double)_hMatrix->stTransformMatrixPriv.stCol_1.xX * _hMatrix->stTransformMatrixPriv.stCol_1.xX
	                   + (double)_hMatrix->stTransformMatrixPriv.stCol_1.xY * _hMatrix->stTransformMatrixPriv.stCol_1.xY
	                   + (double)_hMatrix->stTransformMatrixPriv.stCol_1.xZ * _hMatrix->stTransformMatrixPriv.stCol_1.xZ );
	xL3 = (MTH_tdxReal)( (double)_hMatrix->stTransformMatrixPriv.stCol_2.xX * _hMatrix->stTransformMatrixPriv.stCol_2.xX
	                   + (double)_hMatrix->stTransformMatrixPriv.stCol_2.xY * _hMatrix->stTransformMatrixPriv.stCol_2.xY
	                   + (double)_hMatrix->stTransformMatrixPriv.stCol_2.xZ * _hMatrix->stTransformMatrixPriv.stCol_2.xZ );
	dRet = MTH_M_xMax(dRet, (double)xL2);
	dRet = MTH_M_xMax(dRet, (double)xL3);
	return (MTH_tdxReal)sqrt(dRet);
}

void POS_fn_vQuatToMat(MTH3D_tdstMatrix *_p_stMatrix,
                       MTH_tdxReal _xX, MTH_tdxReal _xY, MTH_tdxReal _xZ, MTH_tdxReal _xW)
/* The retail code's precision (MTH/MTH_def.h; docs/DEVIATIONS.md 36): the retail compiler keeps
 * xWx, and xXy, xXz, xYz for one element each, on the x87 stack at 53 bits and stores the other
 * products to float locals; sums and differences at 53 bits, rounded at each element's store. */
{
	MTH_tdxReal xXs,xYs,xZs,xWy,xWz,xXx,xYy,xZz;
	double dWx,dXy,dXz,dYz;

	xXs = MTH_M_xAdd(_xX,_xX);
	xYs = MTH_M_xAdd(_xY,_xY);
	xZs = MTH_M_xAdd(_xZ,_xZ);

	dWx = (double)_xW * xXs;
	xWy = MTH_M_xMul(_xW,xYs);
	xWz = MTH_M_xMul(_xW,xZs);
	xXx = MTH_M_xMul(_xX,xXs);
	dXy = (double)_xX * xYs;
	dXz = (double)_xX * xZs;
	xYy = MTH_M_xMul(_xY,xYs);
	dYz = (double)_xY * xZs;
	xZz = MTH_M_xMul(_xZ,xZs);

	(_p_stMatrix->stCol_0).xX = (MTH_tdxReal)( 1.0 - ( (double)xZz + xYy ) );
	(_p_stMatrix->stCol_1).xX = (MTH_tdxReal)( dXy + xWz );
	(_p_stMatrix->stCol_2).xX = (MTH_tdxReal)( dXz - xWy );

	(_p_stMatrix->stCol_0).xY = (MTH_tdxReal)( (double)(MTH_tdxReal)dXy - xWz );
	(_p_stMatrix->stCol_1).xY = (MTH_tdxReal)( 1.0 - ( (double)xZz + xXx ) );
	(_p_stMatrix->stCol_2).xY = (MTH_tdxReal)( dYz + dWx );

	(_p_stMatrix->stCol_0).xZ = (MTH_tdxReal)( (double)(MTH_tdxReal)dXz + xWy );
	(_p_stMatrix->stCol_1).xZ = (MTH_tdxReal)( (double)(MTH_tdxReal)dYz - dWx );
	(_p_stMatrix->stCol_2).xZ = (MTH_tdxReal)( 1.0 - ( (double)xYy + xXx ) );
}
