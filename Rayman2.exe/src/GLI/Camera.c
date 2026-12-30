#include "GLI/Camera.h"
#include "GLI/GLI_ratio.h"
#include "GLI/util.h"
#include "MTH/MTH_flt.h"
#include "GEO/GeoMem.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/GLD.h"

/* 0x004225d0 */
void __cdecl GLI_vCopyCamera ( struct GLI_tdstCamera_ *p_stCamDest ,struct GLI_tdstCamera_ *p_stCamSource )
{
    memcpy(p_stCamDest, p_stCamSource, sizeof(struct GLI_tdstCamera_));
}

void __cdecl GLI_xSetCameraNearFar( GLI_tdstCamera *p_stCam, GLI_tdxValue xNear , GLI_tdxValue xFar )
{
    p_stCam->xNear = GLI_C_xZClippingNear;

    if ( xFar == GLI_M_FloatToValue( 0.0f ) )
        p_stCam -> xFar = GLI_M_FloatToValue( 100000.0 );
    else
        p_stCam -> xFar = xFar;
}

void __cdecl GLI_xGetCameraMatrix(GLI_tdstCamera *p_stCam, POS_tdstCompletePosition *p_stMatrix)
{

    *p_stMatrix = p_stCam -> stMatrix ;
}

void __cdecl GLI_xSetCameraMatrix(GLI_tdstCamera *p_stCam, POS_tdstCompletePosition *p_stMatrix)
{

    p_stCam -> stMatrix = *p_stMatrix ;
}

void __cdecl GLI_xSetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal xAlphaX, GLI_tdxValue xRatio)
{
    p_stCam->xAlphaX = xAlphaX ;
    p_stCam->xRatio  = xRatio ;
    p_stCam->xAlphaY = GLI_M_Mul ( xAlphaX , xRatio ) ;
}

void __cdecl GLI_xGetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal *p_xAlphaX, GLI_tdxValue *p_xRatio)
{
    *p_xAlphaX = p_stCam -> xAlphaX ;
    *p_xRatio  = p_stCam -> xRatio ;
}

void __cdecl GLI_xSetCameraRatio(GLI_tdstCamera *p_stCam, GLI_tdxValue xRatio)
{
    p_stCam->xRatio = xRatio ;
    p_stCam->xAlphaY = GLI_M_Mul ( p_stCam->xAlphaX , xRatio ) ;
}

#include "GLD/GLD_Pub.h"
#include "GLI/Vpt3D.h"
#include "GLI/watrplan.h"
#include "GLI/Specif/PC_WatrPlan.h"
void __cdecl GLI_xSetViewportCamera ( GLD_tdhDevice hDevice, GLD_tdhViewport hViewport, GLI_tdstCamera *p_stCam )
{
    GLD_tdstViewportAttributes      stViewAttrib;
    GLI_tdstSpecificAttributesFor3D *p_stSpecAttrib3D;

    if ( !GLD_bGetViewportAttributes( hDevice, hViewport, &stViewAttrib ) )
        return;
    p_stSpecAttrib3D = (GLI_tdstSpecificAttributesFor3D *)stViewAttrib.p_vSpecificToXD;

    if ( p_stCam != p_stSpecAttrib3D->p_stCam )
    {
        p_stSpecAttrib3D->p_stCam = p_stCam;
        GLI_xAdjustCameraToViewport ( hDevice, hViewport, p_stCam );
    }
}

void __cdecl GLI_xGetViewportCamera(GLD_tdhDevice hDevice, GLD_tdhViewport hViewport, GLI_tdstCamera **p_stCam)
{
    GLD_tdstViewportAttributes      stViewAttrib;
    GLI_tdstSpecificAttributesFor3D *p_stSpecAttrib3D;

    if ( !GLD_bGetViewportAttributes( hDevice, hViewport, &stViewAttrib ) )
      return ;

    p_stSpecAttrib3D = (GLI_tdstSpecificAttributesFor3D *)stViewAttrib.p_vSpecificToXD;
    (*p_stCam) = p_stSpecAttrib3D->p_stCam ;
}

void __cdecl GLI_xCreateCamera(GLI_tdstCamera **h_stCam, long lCameraMode)
{
	GEO_M_CPAMalloc( *h_stCam, GLI_tdstCamera *, sizeof(GLI_tdstCamera), E_uwGEONotEnoughtMemory );

	if( (*h_stCam) == NULL )
		return;

	(*h_stCam)->lCameraMode = lCameraMode;
	switch( (*h_stCam)->lCameraMode )
	{
	case GLI_C_lIsoCamWithDistorsion :
	case GLI_C_lIsoCamWithoutDistorsion :
		(*h_stCam)->xAlphaX = GLI_M_LongToValue( 1 ) ;
		(*h_stCam)->xAlphaY = GLI_M_LongToValue( 1 ) ;
		break ;

	case GLI_C_lPersCamWithDistorsion :
	case GLI_C_lPersCamWithoutDistorsion :
		(*h_stCam)->xAlphaX = GLI_M_PIO4 ;
		(*h_stCam)->xAlphaY = GLI_M_PIO4 ;
		break;
	default:
		break;
	}

	(*h_stCam)->xNear = GLI_C_xZClippingNear;

	(*h_stCam)->xFar = GLI_M_FloatToValue( 10000.0f );
	(*h_stCam)->xRatio = GLI_M_Div ((*h_stCam)->xAlphaY , (*h_stCam)->xAlphaX );
}

static struct GLI_tdstCamera_ *p_stCamAntiBug;   /* 0x004A723C */

void GLI_xAdjustCameraToViewport( GLD_tdhDevice hDevice, GLD_tdhViewport hViewport, struct GLI_tdstCamera_ *p_stCam )
{
	GLD_tdstDeviceAttributes        stDevAttrib;
	struct GLD_tdstViewportAttributes_ stViewAttrib;

	if ( !GLD_bGetDeviceAttributes( hDevice, &stDevAttrib ) )
		return;

	if ( !GLD_bGetViewportAttributes( hDevice, hViewport, &stViewAttrib ) )
		return;

	if( p_stCam == NULL )
		p_stCam = p_stCamAntiBug;
	else
		p_stCamAntiBug = p_stCam;

	GLI_xAdjustCameraToViewport2( &stDevAttrib, &stViewAttrib, p_stCam );
}

void __cdecl GLI_vGet3DVertexFromScreenPos(
			GLD_tdstViewportAttributes	*p_stVpt,
			MTH3D_tdstVector			*p_stPos3D,
			MTH_tdxReal					xRatioX,
			MTH_tdxReal					xRatioY,
			MTH_tdxReal					xSize)
{

	GLI_tdst2DVertex					stPos2D, stTrans ;
	GLI_tdstSpecificAttributesFor3D		*p_stSpecAttrib3D;
	GLI_tdstCamera						*p_stCam;
	MTH_tdxReal							xScreen;
	MTH3D_tdstVector					stTemp ;
	POS_tdstCompletePosition			stMatrix, stInvMatrix ;
	double								dRatioX;

	/* screen positions of superimposed objects are in the 4:3 band */
	/* the MSVC 5.0 build keeps the mapped ratio on the x87 stack (53 bits) for the product
	 * (docs/DEVIATIONS.md 60) */
	dRatioX = xRatioX;
	if ( GLI_g_xSafeAreaRatio < MTH_C_ONE )
		dRatioX = GLI_fn_dToSafeArea(xRatioX, MTH_C_ONE);
	stPos2D.xX = (MTH_tdxReal)( MTH_M_xLongToReal(p_stVpt->dwWidth) * dRatioX );
	stPos2D.xY = MTH_M_xLongToReal(p_stVpt->dwHeight) * xRatioY;

	p_stSpecAttrib3D = (GLI_tdstSpecificAttributesFor3D *)p_stVpt->p_vSpecificToXD;
	p_stCam = p_stSpecAttrib3D->p_stCam ;

	switch(p_stCam->lCameraMode)
	{
		case GLI_C_lIsoCamWithDistorsion :
		case GLI_C_lIsoCamWithoutDistorsion :
			xScreen = MTH_M_xConstFloatToReal(0.1f);
			break;

		case GLI_C_lPersCamWithDistorsion :
		case GLI_C_lPersCamWithoutDistorsion :
			xScreen = p_stCam->xScreen;
			break ;

		default:
			p_stPos3D->xX = p_stPos3D->xY = p_stPos3D->xZ = MTH_C_ZERO;
			return;
	}
	stTrans.xX = p_stCam->stTrans.xX;
	stTrans.xY = p_stCam->stTrans.xY;

	/* the retail compiler keeps each chain on the x87 stack (53 bits): every component is
	 * rounded once, at its store (MTH/MTH_def.h; docs/DEVIATIONS.md 61) */
	if ( xSize != 0.0 )
	{
		stTemp.xX = (MTH_tdxReal)( ( (double)stPos2D.xX - stTrans.xX ) / p_stCam->stScale.xX / xSize );
		stTemp.xY = (MTH_tdxReal)( ( (double)stPos2D.xY - stTrans.xY ) / p_stCam->stScale.xY / xSize );
		stTemp.xZ = (MTH_tdxReal)( ( (double)xSize + 1.0 ) / xSize * xScreen );
	}
	else
	{
		stTemp.xX = (MTH_tdxReal)( ( (double)stPos2D.xX - stTrans.xX ) / p_stCam->stScale.xX );
		stTemp.xY = (MTH_tdxReal)( ( (double)stPos2D.xY - stTrans.xY ) / p_stCam->stScale.xY );
		stTemp.xZ = MTH_C_ZERO;
	}

	GLI_xGetCameraMatrix ( p_stCam , &stMatrix );
	POS_fn_vInvertMatrix ( &stInvMatrix , &stMatrix );
	POS_fn_vMulMatrixVertex ( p_stPos3D , &stInvMatrix , &stTemp );
}

void GLI_xAdjustCameraToViewport2 ( GLD_tdstDeviceAttributes *p_stDev,
                               GLD_tdstViewportAttributes *p_stVpt,
                               struct GLI_tdstCamera_ *p_stCam )
{
    MTH_tdxReal xHeightForAlphaY;
    MTH_tdxReal xVptWidthInPix, xVptHeightInPix;
    MTH_tdxReal xVptWidthInMeters, xVptHeightInMeters;
    MTH_tdxReal xVptRatio, xOOScale;
    MTH_tdxReal xSafeAreaRatio;
    GLI_tdstSpecificAttributesFor3D *p_stSpecAttrib3D;

    p_stSpecAttrib3D = (GLI_tdstSpecificAttributesFor3D *)p_stVpt->p_vSpecificToXD;

    xVptWidthInPix = MTH_M_xLongToReal(p_stVpt->dwWidth);
    xVptWidthInMeters = MTH_M_xMul(xVptWidthInPix, p_stDev->xInvPixelDimensionX);
    xVptHeightInPix = MTH_M_xLongToReal(p_stVpt->dwHeight);
    xVptHeightInMeters = MTH_M_xMul(xVptHeightInPix, p_stDev->xInvPixelDimensionY);

    /* screen ratio for the 2D safe area */
    GLI_g_xSafeAreaRatio = GLI_fn_xComputeSafeAreaRatio(
        MTH_M_xMul( p_stDev->xInvPixelDimensionX, MTH_M_xLongToReal(p_stDev->dwWidth) ),
        MTH_M_xMul( p_stDev->xInvPixelDimensionY, MTH_M_xLongToReal(p_stDev->dwHeight) ) );

    xVptRatio = MTH_M_xDiv(xVptHeightInMeters, xVptWidthInMeters);
    p_stCam->stTrans.xX = p_stVpt->iOffsetPosX + MTH_M_xMul(xVptWidthInPix, MTH_C_Inv2);
    p_stCam->stTrans.xY = p_stVpt->iOffsetPosY + MTH_M_xMul(xVptHeightInPix, MTH_C_Inv2);

    switch (p_stCam->lCameraMode)
    {
        case GLI_C_lIsoCamWithoutDistorsion :
            p_stCam->xScreen = MTH_C_ZERO;
            p_stCam->xAlphaY = p_stCam->xAlphaX;
            p_stCam->stScale.xX = MTH_M_xNeg(MTH_M_xInv(MTH_M_xMul(MTH_M_xStack(p_stCam->xAlphaX), p_stDev->xInvPixelDimensionX)));
            p_stCam->stScale.xY = MTH_M_xNeg(MTH_M_xInv(MTH_M_xMul(MTH_M_xStack(p_stCam->xAlphaY), p_stDev->xInvPixelDimensionY)));

            p_stCam->stNormPlaneUp.xX = p_stCam->stNormPlaneDown.xX =
                p_stCam->stNormPlaneRight.xY = p_stCam->stNormPlaneLeft.xY =
                p_stCam->stNormPlaneRight.xZ = p_stCam->stNormPlaneLeft.xZ =
                p_stCam->stNormPlaneDown.xZ = p_stCam->stNormPlaneUp.xZ = MTH_C_ZERO;
            p_stCam->stNormPlaneLeft.xX = MTH_C_MinusONE;
            p_stCam->stNormPlaneRight.xX = MTH_C_ONE;
            p_stCam->stNormPlaneUp.xY = MTH_C_MinusONE;
            p_stCam->stNormPlaneDown.xY = MTH_C_ONE;
            xOOScale = -MTH_M_xDiv(xVptWidthInPix, p_stCam->stScale.xX);
            xOOScale = MTH_M_xMul(xOOScale, MTH_C_Inv2);
            p_stCam->xDistPlaneRight = xOOScale;
            p_stCam->xDistPlaneLeft = xOOScale;
            xOOScale = -MTH_M_xDiv(xVptHeightInPix, p_stCam->stScale.xY);
            xOOScale = MTH_M_xMul(xOOScale, MTH_C_Inv2);
            p_stCam->xDistPlaneUp = xOOScale;
            p_stCam->xDistPlaneDown = xOOScale;
            break;

        case GLI_C_lIsoCamWithDistorsion :
            p_stCam->xScreen = MTH_C_ZERO;
            p_stCam->stScale.xX = MTH_M_xNeg(MTH_M_xDiv(xVptWidthInPix,
                MTH_M_xMul(MTH_M_xMul(MTH_M_xStack(p_stCam->xAlphaX), MTH_M_xLongToReal(p_stVpt->dwWidth)), p_stDev->xInvPixelDimensionX)));
            p_stCam->stScale.xY = MTH_M_xNeg(MTH_M_xDiv(xVptHeightInPix,
                MTH_M_xMul(MTH_M_xMul(MTH_M_xStack(p_stCam->xAlphaY), MTH_M_xLongToReal(p_stVpt->dwHeight)), p_stDev->xInvPixelDimensionY)));

            p_stCam->stNormPlaneUp.xX = p_stCam->stNormPlaneDown.xX =
                p_stCam->stNormPlaneRight.xY = p_stCam->stNormPlaneLeft.xY =
                p_stCam->stNormPlaneRight.xZ = p_stCam->stNormPlaneLeft.xZ =
                p_stCam->stNormPlaneDown.xZ = p_stCam->stNormPlaneUp.xZ = MTH_C_ZERO;
            p_stCam->stNormPlaneLeft.xX = MTH_C_MinusONE;
            p_stCam->stNormPlaneRight.xX = MTH_C_ONE;
            p_stCam->stNormPlaneUp.xY = MTH_C_MinusONE;
            p_stCam->stNormPlaneDown.xY = MTH_C_ONE;
            xOOScale = -MTH_M_xDiv(xVptWidthInPix, p_stCam->stScale.xX);
            xOOScale = MTH_M_xMul(xOOScale, MTH_C_Inv2);
            p_stCam->xDistPlaneRight = xOOScale;
            p_stCam->xDistPlaneLeft = xOOScale;
            xOOScale = -MTH_M_xDiv(xVptHeightInPix, p_stCam->stScale.xY);
            xOOScale = MTH_M_xMul(xOOScale, MTH_C_Inv2);
            p_stCam->xDistPlaneUp = xOOScale;
            p_stCam->xDistPlaneDown = xOOScale;
            break;

        case GLI_C_lPersCamWithoutDistorsion :
        {

            MTH_tdxStackReal xDist, xNorm;
            MTH_tdxReal xPos;
            MTH_tdxReal xSqrDist;

            /* the retail compiler keeps the cotangent on the x87 stack (docs/DEVIATIONS.md 62) */
            p_stCam->xScreen = (MTH_tdxReal)( MTH_M_xStack(MTH_M_xLongToReal(p_stVpt->dwWidth)) * p_stDev->xInvPixelDimensionX * MTH_C_Inv2
                                            * ( MTH_C_ONE / tan( MTH_M_xStack(p_stCam->xAlphaX) * MTH_C_Inv2 ) ) );
            /* Hor+ : the camera keeps its 4:3 angles, a wider viewport sees more on the sides */
            xSafeAreaRatio = GLI_fn_xComputeSafeAreaRatio(xVptWidthInMeters, xVptHeightInMeters);
            if ( xSafeAreaRatio < MTH_C_ONE )
                p_stCam->xScreen = MTH_M_xMul(p_stCam->xScreen, xSafeAreaRatio);
            p_stCam->stScale.xX = MTH_M_xMul(MTH_M_xNeg(MTH_M_xInv(p_stDev->xInvPixelDimensionX)),
                (MTH_M_xDiv(xVptWidthInPix, MTH_M_xLongToReal(p_stVpt->dwWidth))));
            /* the retail compiler stores the tangent, then keeps the chain on the x87 stack (53 bits):
             * the scale is rounded once, at its store (MTH/MTH_def.h; docs/DEVIATIONS.md 62) */
            xHeightForAlphaY = MTH_M_xTan(MTH_M_xMul(p_stCam->xAlphaY, MTH_C_Inv2));
            p_stCam->stScale.xY = MTH_M_xNeg((MTH_tdxReal)( (double)xVptHeightInPix
                                             / ( ( (double)p_stCam->xScreen + p_stCam->xScreen ) * xHeightForAlphaY ) ));

            xPos = MTH_M_xLongToReal((long)(p_stVpt->dwClipRightInPix - p_stVpt->iOffsetPosX - p_stVpt->dwWidth / 2));
            /* the retail compiler keeps this tangent, the distance and the norms on the x87 stack; it
             * rounds the norm for the second component of the right plane only (docs/DEVIATIONS.md 62) */
            xDist = MTH_M_xLongToReal(p_stVpt->dwWidth / 2) / tan( MTH_M_xStack(p_stCam->xAlphaX) * MTH_C_Inv2 );
            if ( xSafeAreaRatio < MTH_C_ONE )
                xDist = MTH_M_xMul(xDist, xSafeAreaRatio);
            xNorm = MTH_M_xSqrAddSqr(MTH_M_xStack(xPos), xDist);
            xNorm = MTH_C_ONE / MTH_M_xStackSqrt(xNorm);
            p_stCam->stNormPlaneLeft.xX = -xDist * xNorm;
            p_stCam->stNormPlaneLeft.xY = MTH_C_ZERO;
            p_stCam->stNormPlaneLeft.xZ = -xPos * xNorm;

            xPos = MTH_M_xLongToReal((long)(p_stVpt->dwWidth / 2 - (p_stVpt->dwClipLeftInPix - p_stVpt->iOffsetPosY)));
            xNorm = MTH_M_xSqrAddSqr(MTH_M_xStack(xPos), xDist);
            xNorm = MTH_C_ONE / MTH_M_xStackSqrt(xNorm);
            p_stCam->stNormPlaneRight.xX = MTH_M_xMul(xDist, xNorm);
            p_stCam->stNormPlaneRight.xY = MTH_C_ZERO;
            p_stCam->stNormPlaneRight.xZ = -xPos * (MTH_tdxReal)xNorm;

            xPos = MTH_M_xLongToReal((long)(p_stVpt->dwClipBottomInPix - p_stVpt->iOffsetPosY - p_stVpt->dwHeight / 2));
            /* the square is the product of the unrounded and the rounded distance (docs/DEVIATIONS.md 62) */
            xDist = MTH_M_xLongToReal(p_stVpt->dwHeight / 2) / MTH_M_xStack(xHeightForAlphaY);
            xSqrDist = (MTH_tdxReal)( xDist * (MTH_tdxReal)xDist );
            xDist = (MTH_tdxReal)xDist;
            xNorm = MTH_M_xStack(xPos) * xPos + xSqrDist;
            xNorm = MTH_C_ONE / MTH_M_xStackSqrt(xNorm);
            p_stCam->stNormPlaneDown.xX = MTH_C_ZERO;
            p_stCam->stNormPlaneDown.xY = -xDist * xNorm;
            p_stCam->stNormPlaneDown.xZ = -xPos * xNorm;

            xPos = MTH_M_xLongToReal((long)(p_stVpt->dwHeight / 2 - (p_stVpt->dwClipTopInPix - p_stVpt->iOffsetPosY)));
            xNorm = MTH_M_xStack(xPos) * xPos + xSqrDist;
            xNorm = MTH_C_ONE / MTH_M_xStackSqrt(xNorm);
            p_stCam->stNormPlaneUp.xX = MTH_C_ZERO;
            p_stCam->stNormPlaneUp.xY = MTH_M_xMul(xDist, xNorm);
            p_stCam->stNormPlaneUp.xZ = -xPos * xNorm;

            p_stCam->xDistPlaneUp = MTH_C_ZERO;
            p_stCam->xDistPlaneDown = MTH_C_ZERO;
            p_stCam->xDistPlaneRight = MTH_C_ZERO;
            p_stCam->xDistPlaneLeft = MTH_C_ZERO;
            break;
        }

        case GLI_C_lPersCamWithDistorsion :
        {
            MTH_tdxReal xNorm;

            /* the retail compiler keeps the screen distance on the x87 stack up to the arc tangent and
             * the cosine of the upper plane up to the norm (docs/DEVIATIONS.md 62) */
            MTH_tdxStackReal xStack;

            xStack = MTH_C_ONE / tan( MTH_M_xStack(p_stCam->xAlphaX) * MTH_C_Inv2 ) * ( xVptWidthInMeters * MTH_C_Inv2 );
            p_stCam->xScreen = (MTH_tdxReal)xStack;
            p_stCam->xAlphaY = (MTH_tdxReal)( atan( xVptHeightInMeters / ( xStack + xStack ) ) * MTH_C_2 );
            p_stCam->stScale.xX = MTH_M_xNeg(MTH_M_xInv(p_stDev->xInvPixelDimensionX));
            p_stCam->stScale.xY = MTH_M_xNeg(MTH_M_xInv(p_stDev->xInvPixelDimensionY));

            p_stCam->stNormPlaneLeft.xZ = -MTH_M_xSin(MTH_M_xMul(p_stCam->xAlphaX, MTH_C_Inv2));
            p_stCam->stNormPlaneRight.xZ = p_stCam->stNormPlaneLeft.xZ;
            p_stCam->stNormPlaneLeft.xX = -MTH_M_xCos(MTH_M_xMul(p_stCam->xAlphaX, MTH_C_Inv2));
            p_stCam->stNormPlaneRight.xX = -p_stCam->stNormPlaneLeft.xX;
            p_stCam->stNormPlaneRight.xY = p_stCam->stNormPlaneLeft.xY = MTH_C_ZERO;

            p_stCam->stNormPlaneUp.xZ = -MTH_M_xSin(MTH_M_xMul(MTH_M_xStack(p_stCam->xAlphaY), 0.65f));
            p_stCam->stNormPlaneDown.xZ = p_stCam->stNormPlaneUp.xZ;
            p_stCam->stNormPlaneUp.xY = MTH_M_xCos(MTH_M_xMul(MTH_M_xStack(p_stCam->xAlphaY), 0.65f));
            p_stCam->stNormPlaneDown.xY = -p_stCam->stNormPlaneUp.xY;
            p_stCam->stNormPlaneUp.xX = p_stCam->stNormPlaneDown.xX = MTH_C_ZERO;

            xStack = -MTH_M_xStackCos( MTH_M_xStack(p_stCam->xAlphaY) * 0.65f );
            xNorm = (MTH_tdxReal)( MTH_C_ONE / sqrt( xStack * xStack + MTH_M_xStack(p_stCam->stNormPlaneDown.xZ) * p_stCam->stNormPlaneDown.xZ ) );
            p_stCam->stNormPlaneDown.xY = (MTH_tdxReal)( xStack * xNorm );
            p_stCam->stNormPlaneDown.xZ = MTH_M_xMul(p_stCam->stNormPlaneDown.xZ, xNorm);

            p_stCam->xDistPlaneUp = MTH_C_ZERO;
            p_stCam->xDistPlaneDown = MTH_C_ZERO;
            p_stCam->xDistPlaneRight = MTH_C_ZERO;
            p_stCam->xDistPlaneLeft = MTH_C_ZERO;
            break;
        }
    }
}
#include "GEO/GeoObj.h"
#include "GLI/Object.h"
#include "GLI/mater_st.h"
#include "GLI/u_Draw.h"
#include "SCT/Sector.h"
#include "GLI/Proj.h"
#include "GLI/Specif/PC_Proj.h"
#include "GLI/GLI_BigGlobals.h"

ACP_tdxBool GLI_vAdjustCameraToMirror(
                        ACP_tdxHandleOfObject hHandleOfGometricMirror,
                        GEO_tdxHandleToMatrix hGlobalMatrixOfMirror,
                        GEO_tdxHandleToMatrix hGlobalMatrixOfCamera,
                        struct GLI_tdstCamera_ *pstCamera,
                        GLD_tdstViewportAttributes *p_stVpt,
                        long lDrawModeMask)
{
    MTH3D_tdstVector         a4_stPoint[4];
    GLI_tdstAligned3DVector  a4_stCamPoint[4];
    GLI_tdstAligned3DVector  a5_stClipPoint[5];
    GLI_tdstAligned2DVector  a5_stProjPoint[5];
    POS_tdstCompletePosition stMatrix;
    char                     a4_cIsBehind[4];
    ACP_tdxBool              bAllInFront;
    MTH_tdxReal              xClipLeft, xClipRight, xClipTop, xClipBottom;
    MTH_tdxReal              xMinX, xMaxX, xMinY, xMaxY;
    MTH_tdxReal              xZMin, xNear, xRatio;
    short                    xPointIndex, xNbPoints, i, j;

    bAllInFront = TRUE;
    xClipLeft   = (MTH_tdxReal)p_stVpt->dwClipLeftInPix;
    xClipRight  = (MTH_tdxReal)p_stVpt->dwClipRightInPix;
    xClipTop    = (MTH_tdxReal)p_stVpt->dwClipTopInPix;
    xClipBottom = (MTH_tdxReal)p_stVpt->dwClipBottomInPix;

    /* 0x00423050 */
    xPointIndex = hHandleOfGometricMirror->xNbPoints;
    for ( i = 0 ; i < 4 ; i++ )
    {
        xPointIndex--;
        GEO_vGetPointOfObject(hHandleOfGometricMirror, &a4_stPoint[i], xPointIndex);
    }
    POS_fn_vSetIdentityMatrix(&stMatrix);
    POS_fn_vMulMatrixMatrix(&stMatrix, hGlobalMatrixOfCamera, hGlobalMatrixOfMirror);
    GLI_xSerialLinearOp(4, a4_stPoint, a4_stCamPoint, &stMatrix);

    xZMin = pstCamera->xFar;
    for ( i = 0 ; i < 4 ; i++ )
    {
        if ( ( (g_cSinusEffectState == 1) && !(lDrawModeMask & GLI_C_lHasNotSinusEffect) ) ||
             ( (g_cSinusEffectState == 2) && (lDrawModeMask & GLI_C_lHasNotSinusEffect) ) ||
             (g_cSinusEffectState == 3) )
            GLI_vSinusEffetOn3DVertex(&a4_stCamPoint[i].xX);
        xZMin = MTH_M_xMin(xZMin, a4_stCamPoint[i].xZ);
        if ( MTH_M_bLess(a4_stCamPoint[i].xZ, pstCamera->xNear) )
            a4_cIsBehind[i] = 1;
        else
            a4_cIsBehind[i] = 0;
    }
    pstCamera->xNear = MTH_M_xMax(xZMin, pstCamera->xNear);
    xNear = pstCamera->xNear;

    if ( a4_cIsBehind[0] || a4_cIsBehind[1] || a4_cIsBehind[2] || a4_cIsBehind[3] )
        bAllInFront = FALSE;

    if ( bAllInFront )
    {
        GLI_xSerialProjection(pstCamera, 4, a4_stCamPoint, a5_stProjPoint);
        xMinX = xClipRight;
        xMaxX = xClipLeft;
        xMinY = xClipBottom;
        /* FIX(BUGS.md#24) */
        /* the y maximum starts from the top edge (retail: the left edge) */
        xMaxY = xClipTop;
        for ( i = 0 ; i < 4 ; i++ )
        {
            if ( MTH_M_bLess(a5_stProjPoint[i].xX, xMinX) )    xMinX = a5_stProjPoint[i].xX;
            if ( MTH_M_bGreater(a5_stProjPoint[i].xX, xMaxX) ) xMaxX = a5_stProjPoint[i].xX;
            if ( MTH_M_bLess(a5_stProjPoint[i].xY, xMinY) )    xMinY = a5_stProjPoint[i].xY;
            if ( MTH_M_bGreater(a5_stProjPoint[i].xY, xMaxY) ) xMaxY = a5_stProjPoint[i].xY;
        }
        if ( MTH_M_bGreater(xMinX, xMaxX) )
            return FALSE;
        if ( MTH_M_bGreater(xMinY, xMaxY) )
            return FALSE;
        xMinX = MTH_M_xSub(xMinX, MTH_C_ONE);
        xMaxX = MTH_M_xAdd(xMaxX, MTH_C_ONE);
        xMinY = MTH_M_xSub(xMinY, MTH_C_ONE);
        xMaxY = MTH_M_xAdd(xMaxY, MTH_C_ONE);
        if ( MTH_M_bLess(xMinX, xClipLeft) )      xMinX = xClipLeft;
        if ( MTH_M_bGreater(xMaxX, xClipRight) )  xMaxX = xClipRight;
        if ( MTH_M_bLess(xMinY, xClipTop) )       xMinY = xClipTop;
        if ( MTH_M_bGreater(xMaxY, xClipBottom) ) xMaxY = xClipBottom;
        p_stVpt->dwClipLeftInPix   = (long)xMinX;
        p_stVpt->dwClipRightInPix  = (long)xMaxX;
        p_stVpt->dwClipTopInPix    = (long)xMinY;
        p_stVpt->dwClipBottomInPix = (long)xMaxY;
        return TRUE;
    }
    else
    {
        if ( a4_cIsBehind[0] && a4_cIsBehind[1] && a4_cIsBehind[2] && a4_cIsBehind[3] )
            return FALSE;

        xNbPoints = 0;
        for ( i = 0 ; i < 4 ; i++ )
        {
            if ( !a4_cIsBehind[i] )
            {
                a5_stClipPoint[xNbPoints].xX = a4_stCamPoint[i].xX;
                a5_stClipPoint[xNbPoints].xY = a4_stCamPoint[i].xY;
                a5_stClipPoint[xNbPoints].xZ = a4_stCamPoint[i].xZ;
                xNbPoints++;
            }
            else
            {
                j = (short)((i + 1) % 4);
                if ( !a4_cIsBehind[j] )
                {
                    xRatio = MTH_M_xDiv(MTH_M_xSub(xNear, a4_stCamPoint[i].xZ), a4_stCamPoint[j].xZ);
                    a5_stClipPoint[xNbPoints].xX = a4_stCamPoint[j].xX * xRatio + a4_stCamPoint[i].xX;
                    a5_stClipPoint[xNbPoints].xY = a4_stCamPoint[j].xY * xRatio + a4_stCamPoint[i].xY;
                    a5_stClipPoint[xNbPoints].xZ = xNear;
                    xNbPoints++;
                }
                j = (short)((i + 3) % 4);
                if ( !a4_cIsBehind[j] )
                {
                    xRatio = MTH_M_xDiv(MTH_M_xSub(xNear, a4_stCamPoint[i].xZ), a4_stCamPoint[j].xZ);
                    a5_stClipPoint[xNbPoints].xX = a4_stCamPoint[j].xX * xRatio + a4_stCamPoint[i].xX;
                    a5_stClipPoint[xNbPoints].xY = a4_stCamPoint[j].xY * xRatio + a4_stCamPoint[i].xY;
                    a5_stClipPoint[xNbPoints].xZ = xNear;
                    xNbPoints++;
                }
            }
        }
        GLI_xSerialProjection(pstCamera, xNbPoints, a5_stClipPoint, a5_stProjPoint);
        xMinX = xClipRight;
        xMaxX = xClipLeft;
        xMinY = xClipBottom;
        /* FIX(BUGS.md#24) */
        /* the y maximum starts from the top edge (retail: the left edge) */
        xMaxY = xClipTop;
        for ( i = 0 ; i < xNbPoints ; i++ )
        {
            if ( MTH_M_bLess(a5_stProjPoint[i].xX, xMinX) )    xMinX = a5_stProjPoint[i].xX;
            if ( MTH_M_bGreater(a5_stProjPoint[i].xX, xMaxX) ) xMaxX = a5_stProjPoint[i].xX;
            if ( MTH_M_bLess(a5_stProjPoint[i].xY, xMinY) )    xMinY = a5_stProjPoint[i].xY;
            if ( MTH_M_bGreater(a5_stProjPoint[i].xY, xMaxY) ) xMaxY = a5_stProjPoint[i].xY;
        }
        if ( MTH_M_bGreater(xMinX, xMaxX) )
            return FALSE;
        if ( MTH_M_bGreater(xMinY, xMaxY) )
            return FALSE;
        xMinX = MTH_M_xSub(xMinX, MTH_C_ONE);
        xMaxX = MTH_M_xAdd(xMaxX, MTH_C_ONE);
        xMinY = MTH_M_xSub(xMinY, MTH_C_ONE);
        xMaxY = MTH_M_xAdd(xMaxY, MTH_C_ONE);
        if ( MTH_M_bLess(xMinX, xClipLeft) )      xMinX = xClipLeft;
        if ( MTH_M_bGreater(xMaxX, xClipRight) )  xMaxX = xClipRight;
        if ( MTH_M_bLess(xMinY, xClipTop) )       xMinY = xClipTop;
        if ( MTH_M_bGreater(xMaxY, xClipBottom) ) xMaxY = xClipBottom;
        p_stVpt->dwClipLeftInPix   = (long)xMinX;
        p_stVpt->dwClipRightInPix  = (long)xMaxX;
        p_stVpt->dwClipTopInPix    = (long)xMinY;
        p_stVpt->dwClipBottomInPix = (long)xMaxY;
        return TRUE;
    }
}
