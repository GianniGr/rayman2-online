#include "GEO.h"
#include "GEO/GeoObj.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"
#include "POS.h"
#include "SPO.h"
#include "SPO/HieDraw.h"
#include "MMG/CpaMmg.h"
#include "GEO/GeoMem.h"
#include "GEO/MMGGEO.h"
#include "GLD/GLD_Pub.h"
#include "GEO/Culling.h"
#include "GEO/GeoBdVol.h"
#include "GLI/Vpt3D.h"
#include "POS/PosProto.h"
#include "HDL/HDL.h"

static MTH_tdxReal				        GEO_g_xZFar;
static MTH_tdxReal				        GEO_g_xZFarTransparencyZone = MTH_M_xLongToReal(10);
static MTH_tdxReal                     GEO_g_xOoZFarTransparencyZone = MTH_M_xConstFloatToReal(0.1f);

float GEO_g_xZFarTransparencyLevel;

/* 0x4a71a8 */
static MTH3D_tdstVector gs_stGlobalNormPlaneLeft;
static MTH3D_tdstVector gs_stGlobalNormPlaneRight;
static MTH3D_tdstVector gs_stGlobalNormPlaneUp;
static MTH3D_tdstVector gs_stGlobalNormPlaneDown;
static MTH3D_tdstVector gs_stGlobalNormPlaneNear;
static MTH3D_tdstVector gs_stCameraPosInGlobal;

MTH_tdxReal GEO_xGetZFar(void)
{
    return GEO_g_xZFar;
}

void GEO_vSetZFar(MTH_tdxReal _xZ)
{
    GEO_g_xZFar = _xZ;
}

MTH_tdxReal GEO_xGetZFarTransparencyZone(void)
{
    return GEO_g_xZFarTransparencyZone;
}

void GEO_vSetZFarTransparencyZone(MTH_tdxReal _xZ)
{
    GEO_g_xZFarTransparencyZone = _xZ;
    if (_xZ)
        GEO_g_xOoZFarTransparencyZone = MTH_M_xInv( _xZ );
}

MTH_tdxReal GEO_xGetZFarTransparencyLevel(void)
{
    return GEO_g_xZFarTransparencyLevel;
}

long GEO_lMainCullingSphere
(
	GLD_tdstViewportAttributes	*p_stVpt ,
	MTH3D_tdstVector			*p_stShereCenter ,
	MTH_tdxReal					xRadius,
	POS_tdstCompletePosition	*p_stMatrix,
	POS_tdstCompletePosition	*p_stMatrixW,
	long _lCullingResult
)
{

  GLI_tdstSpecificAttributesFor3D	*p_stSpecifAttrib3D;
	MTH3D_tdstVector				stCenter;
	GLI_tdxHandleToCamera			hCamera;
	/* FIX(BUGS.md#2) */
	/* only set below when the near result is not known yet, read by the far test either way;
	   retail then reads the bits of p_stMatrix, a tiny positive float: not beyond the far plane */
	MTH_tdxReal						xDotProduct = MTH_C_EpsilonPlus;

	if (!POS_fn_ulIsNotScaledMatrix ( p_stMatrix ))
	{

		xRadius = MTH_M_xMul(xRadius,POS_fn_xGetMaxScale(p_stMatrix));
	}

	p_stSpecifAttrib3D = (GLI_tdstSpecificAttributesFor3D *) p_stVpt -> p_vSpecificToXD;
	hCamera = p_stSpecifAttrib3D->p_stCam;

	POS_fn_vMulMatrixVertex (&stCenter,p_stMatrix,p_stShereCenter);

	_lCullingResult |= GEO_C_lCullingIntersect;

	if ( !(_lCullingResult & GEO_C_lCullingNear) )
	{
		if (MTH_M_bLess(MTH_M_xAdd(stCenter.xZ, xRadius), hCamera->xNear ))
		{
			return GEO_C_lCullingOut;
		}

		xDotProduct = MTH_M_xSub(stCenter.xZ, xRadius);

		if ( MTH_M_bGreater(xDotProduct, hCamera->xNear) )
		{
			_lCullingResult |= GEO_C_lCullingNear;
		}
	}

	if ( !(_lCullingResult & GEO_C_lCullingFar) )
	{
		if ( MTH_M_bDifferentZero(GEO_g_xZFar) )
		{
			if ( xDotProduct > GEO_g_xZFar )
			{
				GEO_g_xZFarTransparencyLevel = MTH_C_ZERO;
				return GEO_C_lCullingOut;
			}

			if ( MTH_M_bGreater(xDotProduct, MTH_M_xSub(GEO_g_xZFar, GEO_g_xZFarTransparencyZone )))
			{
				GEO_g_xZFarTransparencyLevel = MTH_M_xSub(MTH_C_ONE, (MTH_M_xMul(MTH_M_xAdd(MTH_M_xSub(MTH_M_xSub(stCenter.xZ, xRadius), GEO_g_xZFar), GEO_g_xZFarTransparencyZone), GEO_g_xOoZFarTransparencyZone)));
			}
			else
			{
				GEO_g_xZFarTransparencyLevel = MTH_C_ONE;

				_lCullingResult |= GEO_C_lCullingFar;
			}
		}
		else
		{
			GEO_g_xZFarTransparencyLevel = MTH_C_ONE;

			_lCullingResult |= GEO_C_lCullingFar;
		}
	}
	else
	{
		GEO_g_xZFarTransparencyLevel = MTH_C_ONE;
	}

	if ( !(_lCullingResult & GEO_C_lCullingLeft) )
	{
		xDotProduct = MTH3D_M_xDotProductVector(&stCenter, &hCamera->stNormPlaneRight);
		/* 0x41EFC9 */
		if (MTH_M_bGreater(xDotProduct, MTH_M_xAdd(xRadius, hCamera->xDistPlaneLeft)))
		{
			return GEO_C_lCullingOut;
		}
		if (MTH_M_bLess(xDotProduct, MTH_M_xSub(hCamera->xDistPlaneLeft, xRadius)))
		{
			_lCullingResult |= GEO_C_lCullingLeft;
		}
	}

	if ( !(_lCullingResult & GEO_C_lCullingRight) )
	{
		xDotProduct = MTH3D_M_xDotProductVector(&stCenter, &hCamera->stNormPlaneLeft);
		if (MTH_M_bGreater(xDotProduct, MTH_M_xAdd(xRadius, hCamera->xDistPlaneRight)))
		{
			return GEO_C_lCullingOut;
		}
		if (MTH_M_bLess(xDotProduct, MTH_M_xSub(hCamera->xDistPlaneRight, xRadius)))
		{
			_lCullingResult |= GEO_C_lCullingRight;
		}
	}

	if ( !(_lCullingResult & GEO_C_lCullingUp) )
	{
		xDotProduct = MTH3D_M_xDotProductVector(&stCenter, &hCamera->stNormPlaneUp);
		if (MTH_M_bGreater(xDotProduct, MTH_M_xAdd(xRadius, hCamera->xDistPlaneUp)))
		{
			return GEO_C_lCullingOut;
		}
		if (MTH_M_bLess(xDotProduct, MTH_M_xSub(hCamera->xDistPlaneUp, xRadius)))
		{
			_lCullingResult |= GEO_C_lCullingUp;
		}
	}

	if ( !(_lCullingResult & GEO_C_lCullingDown) )
	{
		xDotProduct = MTH3D_M_xDotProductVector(&stCenter, &hCamera->stNormPlaneDown);
		if (MTH_M_bGreater(xDotProduct, MTH_M_xAdd(xRadius, hCamera->xDistPlaneDown)))
		{
			return GEO_C_lCullingOut;
		}
		if (MTH_M_bLess(xDotProduct, MTH_M_xSub(hCamera->xDistPlaneDown, xRadius)))
		{
			_lCullingResult |= GEO_C_lCullingDown;
		}
	}

	return _lCullingResult;
}

void GEO_fn_vComputeCameraParametersForCulling(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal _xZFar)
{
    POS_tdstCompletePosition stMatrixInverse;
    GLI_tdxHandleToCamera   hCamera;
    MTH3D_tdstMatrix        *p_stMatrix;

    hCamera = ((GLI_tdstSpecificAttributesFor3D *) p_stVpt->p_vSpecificToXD)->p_stCam;

    /* the culling sees the step's camera, not the blended one drawn (HIE/HieBlend.c) */
    if (HIE_fn_p_stGetStepViewCameraMatrix() != NULL)
        POS_fn_vInvertIsoMatrix(&stMatrixInverse, HIE_fn_p_stGetStepViewCameraMatrix());
    else
    POS_fn_vInvertIsoMatrix(&stMatrixInverse, &hCamera->stMatrix);
    p_stMatrix = &stMatrixInverse.stTransformMatrixPriv;

    MTH3D_M_vSetVectorElements(&gs_stCameraPosInGlobal, MTH_C_ZERO, MTH_C_ZERO, MTH_C_MinusONE);
    MTH3D_M_vMulMatrixVector(&gs_stGlobalNormPlaneNear, p_stMatrix, &gs_stCameraPosInGlobal);

    MTH3D_M_vCopyVector(&gs_stCameraPosInGlobal, &stMatrixInverse.stTranslationVectorPriv);

    MTH3D_M_vMulMatrixVector(&gs_stGlobalNormPlaneLeft, p_stMatrix, &hCamera->stNormPlaneRight);

    MTH3D_M_vMulMatrixVector(&gs_stGlobalNormPlaneRight, p_stMatrix, &hCamera->stNormPlaneLeft);

    MTH3D_M_vMulMatrixVector(&gs_stGlobalNormPlaneUp, p_stMatrix, &hCamera->stNormPlaneUp);

    MTH3D_M_vMulMatrixVector(&gs_stGlobalNormPlaneDown, p_stMatrix, &hCamera->stNormPlaneDown);

    GEO_g_xZFar = _xZFar;
}

long GEO_lCullingSphere(
    GLD_tdstViewportAttributes *p_stVpt,
    MTH3D_tdstVector        *p_stSphereCenter,
    MTH_tdxReal              xRadius,
    POS_tdstCompletePosition *p_stMatrix,
    long                     _lCullingresult)
{
    POS_tdstCompletePosition stCombined;
    /* the culling sees the step's camera, not the blended one drawn (HIE/HieBlend.c) */
    if (HIE_fn_p_stGetStepViewCameraMatrix() != NULL)
        POS_fn_vMulMatrixMatrix(&stCombined, HIE_fn_p_stGetStepViewCameraMatrix(), p_stMatrix);
    else
    POS_fn_vMulMatrixMatrix(
        &stCombined,
        &((GLI_tdstSpecificAttributesFor3D *) p_stVpt->p_vSpecificToXD)->p_stCam->stMatrix,
        p_stMatrix);
    return GEO_lMainCullingSphere(
        p_stVpt, p_stSphereCenter, xRadius,
        &stCombined, p_stMatrix, _lCullingresult);
}

long GEO_lCullingSphereNoMMM(
    GLD_tdstViewportAttributes *p_stVpt,
    MTH3D_tdstVector        *p_stSphereCenter,
    MTH_tdxReal              xRadius,
    POS_tdstCompletePosition *p_stMatrix,
    long                     _lCullingResult)
{
	return GEO_lMainCullingSphere(p_stVpt,p_stSphereCenter,xRadius,HIE_hRetrieveCurrentMatrix(),p_stMatrix,_lCullingResult);
}

long GEO_lCullingBox(
	GLD_tdstViewportAttributes	*p_stVpt,
	MTH3D_tdstVector			*p_stMin,
	MTH3D_tdstVector			*p_stMax,
	long						_lCullingResult)
{

	MTH3D_tdstVector				stMinWithCamera, stMaxWithCamera;
	MTH_tdxReal						xCompute = 0.0f, xValue0, xValue1, xValue2, xValue3, xValue4, xValue5;
	GLI_tdxHandleToCamera			hCamera;
	ACP_tdxBool						bComputed = FALSE;

	hCamera = ((GLI_tdstSpecificAttributesFor3D *) p_stVpt->p_vSpecificToXD)->p_stCam;

	MTH3D_M_vSubVector( &stMinWithCamera, p_stMin, &gs_stCameraPosInGlobal );
	MTH3D_M_vSubVector( &stMaxWithCamera, p_stMax, &gs_stCameraPosInGlobal );

	_lCullingResult |= GEO_C_lCullingIntersect;

	if ( !(_lCullingResult & GEO_C_lCullingNear) )
	{
		xValue0 = MTH_M_xMul(stMinWithCamera.xX, gs_stGlobalNormPlaneNear.xX);
		xValue1 = MTH_M_xMul(stMinWithCamera.xY, gs_stGlobalNormPlaneNear.xY);
		xValue2 = MTH_M_xMul(stMinWithCamera.xZ, gs_stGlobalNormPlaneNear.xZ);
		xValue3 = MTH_M_xMul(stMaxWithCamera.xX, gs_stGlobalNormPlaneNear.xX);
		xValue4 = MTH_M_xMul(stMaxWithCamera.xY, gs_stGlobalNormPlaneNear.xY);
		xValue5 = MTH_M_xMul(stMaxWithCamera.xZ, gs_stGlobalNormPlaneNear.xZ);

		xCompute = MTH_M_xMin(xValue0, xValue3) + MTH_M_xMin(xValue1, xValue4) + MTH_M_xMin(xValue2, xValue5);

		if ( MTH_M_bGreater(xCompute, (-(hCamera->xNear))))
		{
			return GEO_C_lCullingOut;
		}

		xCompute = MTH_M_xMax(xValue0, xValue3) + MTH_M_xMax(xValue1, xValue4) + MTH_M_xMax(xValue2, xValue5);
		if ( MTH_M_bLess(xCompute, (-(hCamera->xNear))))
		{
			_lCullingResult |= GEO_C_lCullingNear;
		}
		bComputed = TRUE;
	}

	if ( !(_lCullingResult & GEO_C_lCullingFar) )
	{
		if ( MTH_M_bDifferentZero(GEO_g_xZFar) )
		{
			if ( !bComputed )
			{
				xValue0 = MTH_M_xMul(stMinWithCamera.xX, gs_stGlobalNormPlaneNear.xX);
				xValue1 = MTH_M_xMul(stMinWithCamera.xY, gs_stGlobalNormPlaneNear.xY);
				xValue2 = MTH_M_xMul(stMinWithCamera.xZ, gs_stGlobalNormPlaneNear.xZ);
				xValue3 = MTH_M_xMul(stMaxWithCamera.xX, gs_stGlobalNormPlaneNear.xX);
				xValue4 = MTH_M_xMul(stMaxWithCamera.xY, gs_stGlobalNormPlaneNear.xY);
				xValue5 = MTH_M_xMul(stMaxWithCamera.xZ, gs_stGlobalNormPlaneNear.xZ);

				xCompute = -(MTH_M_xMax(xValue0, xValue3) + MTH_M_xMax(xValue1, xValue4) + MTH_M_xMax(xValue2, xValue5));
			}
			else
			{
				xCompute = -(xCompute);
			}

			if ( MTH_M_bGreater(xCompute, GEO_g_xZFar ))
			{
				return GEO_C_lCullingOut;
			}

			GEO_g_xZFarTransparencyLevel = MTH_M_xSub(GEO_g_xZFar, GEO_g_xZFarTransparencyZone);
			if ( MTH_M_bGreater(xCompute, GEO_g_xZFarTransparencyLevel ))
				GEO_g_xZFarTransparencyLevel = MTH_M_xSub(MTH_C_ONE, (MTH_M_xMul(MTH_M_xSub(xCompute, GEO_g_xZFarTransparencyLevel), GEO_g_xOoZFarTransparencyZone)));
			else
			{
				GEO_g_xZFarTransparencyLevel = MTH_C_ONE;

				_lCullingResult |= GEO_C_lCullingFar;
			}
		}
		else
		{
			GEO_g_xZFarTransparencyLevel = MTH_C_ONE;

			_lCullingResult |= GEO_C_lCullingFar;
		}
	}
	else
	{
		GEO_g_xZFarTransparencyLevel = MTH_C_ONE;
	}

	if ( !(_lCullingResult & GEO_C_lCullingLeft) )
	{
		xValue0 = MTH_M_xMul(stMinWithCamera.xX, gs_stGlobalNormPlaneLeft.xX);
		xValue1 = MTH_M_xMul(stMinWithCamera.xY, gs_stGlobalNormPlaneLeft.xY);
		xValue2 = MTH_M_xMul(stMinWithCamera.xZ, gs_stGlobalNormPlaneLeft.xZ);
		xValue3 = MTH_M_xMul(stMaxWithCamera.xX, gs_stGlobalNormPlaneLeft.xX);
		xValue4 = MTH_M_xMul(stMaxWithCamera.xY, gs_stGlobalNormPlaneLeft.xY);
		xValue5 = MTH_M_xMul(stMaxWithCamera.xZ, gs_stGlobalNormPlaneLeft.xZ);

		xCompute = MTH_M_xMin(xValue0, xValue3) + MTH_M_xMin(xValue1, xValue4) + MTH_M_xMin(xValue2, xValue5);
		/* 0x41F72A */
		if (MTH_M_bGreater(xCompute, hCamera->xDistPlaneLeft ))
		{
			return GEO_C_lCullingOut;
		}

		xCompute = MTH_M_xMax(xValue0, xValue3) + MTH_M_xMax(xValue1, xValue4) + MTH_M_xMax(xValue2, xValue5);
		if (MTH_M_bLess(xCompute, hCamera->xDistPlaneLeft ))
		{
			_lCullingResult |= GEO_C_lCullingLeft;
		}
	}

	if ( !(_lCullingResult & GEO_C_lCullingRight) )
	{
		xValue0 = MTH_M_xMul(stMinWithCamera.xX, gs_stGlobalNormPlaneRight.xX);
		xValue1 = MTH_M_xMul(stMinWithCamera.xY, gs_stGlobalNormPlaneRight.xY);
		xValue2 = MTH_M_xMul(stMinWithCamera.xZ, gs_stGlobalNormPlaneRight.xZ);
		xValue3 = MTH_M_xMul(stMaxWithCamera.xX, gs_stGlobalNormPlaneRight.xX);
		xValue4 = MTH_M_xMul(stMaxWithCamera.xY, gs_stGlobalNormPlaneRight.xY);
		xValue5 = MTH_M_xMul(stMaxWithCamera.xZ, gs_stGlobalNormPlaneRight.xZ);

		xCompute = MTH_M_xMin(xValue0, xValue3) + MTH_M_xMin(xValue1, xValue4) + MTH_M_xMin(xValue2, xValue5);
		if (MTH_M_bGreater(xCompute, hCamera->xDistPlaneRight ))
		{
			return GEO_C_lCullingOut;
		}

		xCompute = MTH_M_xMax(xValue0, xValue3) + MTH_M_xMax(xValue1, xValue4) + MTH_M_xMax(xValue2, xValue5);
		if (MTH_M_bLess(xCompute, hCamera->xDistPlaneRight ))
		{
			_lCullingResult |= GEO_C_lCullingRight;
		}
	}

	if ( !(_lCullingResult & GEO_C_lCullingUp) )
	{
		xValue0 = MTH_M_xMul(stMinWithCamera.xX, gs_stGlobalNormPlaneUp.xX);
		xValue1 = MTH_M_xMul(stMinWithCamera.xY, gs_stGlobalNormPlaneUp.xY);
		xValue2 = MTH_M_xMul(stMinWithCamera.xZ, gs_stGlobalNormPlaneUp.xZ);
		xValue3 = MTH_M_xMul(stMaxWithCamera.xX, gs_stGlobalNormPlaneUp.xX);
		xValue4 = MTH_M_xMul(stMaxWithCamera.xY, gs_stGlobalNormPlaneUp.xY);
		xValue5 = MTH_M_xMul(stMaxWithCamera.xZ, gs_stGlobalNormPlaneUp.xZ);

		xCompute = MTH_M_xMin(xValue0, xValue3) + MTH_M_xMin(xValue1, xValue4) + MTH_M_xMin(xValue2, xValue5);
		if (MTH_M_bGreater(xCompute, hCamera->xDistPlaneUp ))
		{
			return GEO_C_lCullingOut;
		}

		xCompute = MTH_M_xMax(xValue0, xValue3) + MTH_M_xMax(xValue1, xValue4) + MTH_M_xMax(xValue2, xValue5);
		if (MTH_M_bLess(xCompute, hCamera->xDistPlaneUp ))
		{
			_lCullingResult |= GEO_C_lCullingUp;
		}
	}

	if ( !(_lCullingResult & GEO_C_lCullingDown) )
	{
		xValue0 = MTH_M_xMul(stMinWithCamera.xX, gs_stGlobalNormPlaneDown.xX);
		xValue1 = MTH_M_xMul(stMinWithCamera.xY, gs_stGlobalNormPlaneDown.xY);
		xValue2 = MTH_M_xMul(stMinWithCamera.xZ, gs_stGlobalNormPlaneDown.xZ);
		xValue3 = MTH_M_xMul(stMaxWithCamera.xX, gs_stGlobalNormPlaneDown.xX);
		xValue4 = MTH_M_xMul(stMaxWithCamera.xY, gs_stGlobalNormPlaneDown.xY);
		xValue5 = MTH_M_xMul(stMaxWithCamera.xZ, gs_stGlobalNormPlaneDown.xZ);

		xCompute = MTH_M_xMin(xValue0, xValue3) + MTH_M_xMin(xValue1, xValue4) + MTH_M_xMin(xValue2, xValue5);
		if (MTH_M_bGreater(xCompute, hCamera->xDistPlaneDown ))
		{
			return GEO_C_lCullingOut;
		}

		xCompute = MTH_M_xMax(xValue0, xValue3) + MTH_M_xMax(xValue1, xValue4) + MTH_M_xMax(xValue2, xValue5);
		if (MTH_M_bLess(xCompute, hCamera->xDistPlaneDown ))
		{
			_lCullingResult |= GEO_C_lCullingDown;
		}
	}

	return _lCullingResult;
}
