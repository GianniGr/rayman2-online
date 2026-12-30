#include <stddef.h>
#include "acp_base.h"
#include "MTH/MTH_flt.h"

#include "AI.h"
#include "FON/fontext.h"
#include "GAM.h"
#include "MEC.h"
#include "MEC/MecBase.h"

#include "AI/AITools.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH2D.h"
#include "GEO.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "POS.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtSyst.h"
#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"

#define _WP_D_WAYPOINT_FRIEND_
#include "AI/WPWayPt.h"
#undef _WP_D_WAYPOINT_FRIEND_

#include "GAM/Actions/cineinfo.h"

char *__cdecl fn_szGetStringFromTextOrStringParam(tdstGetSetParam *p_stValue)
{
  char *pszString = NULL;

  if ( M_GetSetParam_Type(p_stValue) == E_vt_String )
  {
  	pszString = M_GetSetParam_szString(p_stValue);
  }
  else if ( M_GetSetParam_Type(p_stValue) == E_vt_Text )
  {

  	pszString = FON_fn_szGetTextPointerForHandle(M_GetSetParam_hText(p_stValue));

  }
  return pszString;
}

/* 0x00482A00 */
void __cdecl fn_vGetCenterOfBoundingVolume(HIE_tdxHandleToSuperObject hPerso, struct MTH3D_tdstVector_ *p_stVertex)
{
    GEO_tdxHandleToBoundingSphere hBoundingSphere;

    hBoundingSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(hPerso);

    if (hBoundingSphere != NULL)
    {

        MTH3D_M_vMulMatrixVector(p_stVertex, &HIE_fn_hGetSuperObjectGlobalMatrix(hPerso)->stRotationMatrixPriv,
                                 &(hBoundingSphere->stCenterPoint));
        MTH3D_M_vAddVector(p_stVertex, p_stVertex, &HIE_fn_hGetSuperObjectGlobalMatrix(hPerso)->stTranslationVectorPriv);
    }
    else
    {

        MTH3D_M_vCopyVector(p_stVertex, &HIE_fn_hGetSuperObjectGlobalMatrix(hPerso)->stTranslationVectorPriv);
    }
}

/* 0x00482AD0 */
MTH_tdxReal __cdecl fn_xDistanceBetweenPersoAndWP(HIE_tdxHandleToSuperObject p_SuperObjPerso, WP_tdhWayPoint hWP)
{
    MTH3D_tdstVector stVertex1, stVertex2;

    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso), &stVertex1);
    WP_fnv_WayPoint_ComputeLocation(hWP, &stVertex2);

    MTH3D_M_vSubVector(&stVertex1, &stVertex1, &stVertex2);
    return (MTH3D_M_xNormVector(&stVertex1));
}

/* 0x00482B50 */
MTH_tdxReal fn_xInternalDistance(MTH3D_tdstVector *p_stVector, unsigned char ucFlags)
{
    MTH_tdxReal xX, xY, xZ;

    xX = MTH3D_M_xGetXofVector(p_stVector);
    xY = MTH3D_M_xGetYofVector(p_stVector);
    xZ = MTH3D_M_xGetZofVector(p_stVector);

    switch (ucFlags)
    {

        case C_DISTANCE_X:
            return (xX);
        case C_DISTANCE_Y:
            return (xY);
        case C_DISTANCE_Z:
            return (xZ);

        /* the retail code keeps the sum of squares and its square root on the x87 stack (53 bits):
         * one rounding, at the return (MTH/MTH_def.h; docs/DEVIATIONS.md 45) */
        case C_DISTANCE_XY:
            return (MTH_tdxReal)sqrt( (double)xX * xX + (double)xY * xY );
        case C_DISTANCE_XZ:
            return (MTH_tdxReal)sqrt( (double)xX * xX + (double)xZ * xZ );
        case C_DISTANCE_YZ:
            return (MTH_tdxReal)sqrt( (double)xY * xY + (double)xZ * xZ );
        case C_DISTANCE_XYZ:
            return (MTH3D_M_xNormVector(p_stVector));
        default:
            return 0;
            break;
    }
}

/* 0x00482C50 */
MTH_tdxReal __cdecl fn_xExtendedDistanceBetweenPerso(HIE_tdxHandleToSuperObject p_SuperObjPerso1, HIE_tdxHandleToSuperObject p_SuperObjPerso2, unsigned char ucFlags)
{
    MTH3D_tdstVector stVertex1, stVertex2;
    POS_tdstCompletePosition stMatrix;

    if (ucFlags & DISTANCE_TO_CENTER_OF_BOUNDING_VOLUME)
    {
        fn_vGetCenterOfBoundingVolume(p_SuperObjPerso1, &stVertex1);
        fn_vGetCenterOfBoundingVolume(p_SuperObjPerso2, &stVertex2);
    }
    else
    {
        POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso1), &stVertex1);
        POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso2), &stVertex2);
    }

    MTH3D_M_vSubVector(&stVertex1, &stVertex1, &stVertex2);

    ucFlags &= C_DISTANCE_MASK;
    if (ucFlags != C_DISTANCE_MASK)
    {

        POS_fn_vInvertIsoMatrix(&stMatrix, HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso2));
        POS_fn_vMulMatrixVector(&stVertex1, &stMatrix, &stVertex1);
    }
    return (fn_xInternalDistance(&stVertex1, ucFlags));
}

/* 0x00482D20 */
MTH_tdxReal __cdecl fn_xComputeDirectionAngle(MTH3D_tdstVector *p_stVector)
{
    /* the retail compiler keeps the quotient, its arc tangent and the angle's sums on the x87
     * stack (53 bits) and returns the angle unrounded: the caller rounds it once, at its store
     * (MTH/MTH_def.h; docs/DEVIATIONS.md 87) */
    MTH_tdxReal xRealX, xRealY;
    double      xAngle;

    xRealX = MTH3D_M_xGetXofVector(p_stVector);
    xRealY = MTH3D_M_xGetYofVector(p_stVector);

    if (xRealX) xAngle = atan((double)xRealY / xRealX);
    else if (MTH_M_bLess(xRealY, MTH_C_ZERO)) xAngle = MTH_M_xNeg(MTH_C_PiBy2);
    else xAngle = MTH_C_PiBy2;

    if (MTH_M_bLess(xRealX, MTH_C_ZERO)) xAngle = MTH_M_xAdd(xAngle, MTH_C_Pi);
    if (MTH_M_bLess(xAngle, MTH_C_ZERO))  xAngle = MTH_M_xAdd(xAngle, MTH_C_2Pi);

    xAngle = MTH_M_xAdd(xAngle, MTH_C_PiBy2);
    if (MTH_M_bGreater(xAngle, MTH_C_2Pi)) xAngle = MTH_M_xSub(xAngle, MTH_C_2Pi);

    return ((MTH_tdxReal)xAngle);
}

/* 0x00482DC0 */
/* the retail compiler returns the difference unrounded on the x87 stack (53 bits): the caller
 * rounds it once, at its store or in its own expression (MTH/MTH_def.h; docs/DEVIATIONS.md 87) */
double __cdecl fn_dComputeBestEcartDirectionAngle(MTH_tdxReal xAngleFollowed, MTH_tdxReal xAngleToFollow);

double __cdecl fn_dComputeBestEcartDirectionAngle(MTH_tdxReal xAngleFollowed, MTH_tdxReal xAngleToFollow)
{
    double xDeltaAngle = MTH_M_xSub((double)xAngleToFollow, xAngleFollowed);

    if (MTH_M_bGreater(xDeltaAngle, MTH_C_ZERO))
    {
        if (MTH_M_bGreater(xDeltaAngle, MTH_C_Pi))
        {
            xDeltaAngle = MTH_M_xSub(xDeltaAngle, MTH_C_2Pi);
        }
    }
    else
    {
        if (MTH_M_bLess(xDeltaAngle, MTH_M_xNeg(MTH_C_Pi)))
        {
            xDeltaAngle = MTH_M_xAdd(xDeltaAngle, MTH_C_2Pi);
        }
    }
    return (xDeltaAngle);
}

/* 0x00482E20 */
DNM_tdstReport *fn_pstGetDNMReport(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
	MS_tdxHandleToDynam h_Dynam;
	DNM_tdstDynamics *p_stDynamics;

	if((h_Dynam = M_GetMSHandle(p_SuperObjPerso,Dynam)) == NULL )
		return NULL;
	if((p_stDynamics = fn_p_stDynamGetDynamics(h_Dynam)) == NULL)
		return NULL;
	return DNM_M_p_stDynamicsGetReport(p_stDynamics);
}

/* 0x00482E50 */
MTH_tdxReal fn_xRealModuloAround(MTH_tdxReal xFrom,MTH_tdxReal xModulus,MTH_tdxReal xValue)
{

    /* the retail compiler keeps the value on the x87 stack (53 bits) through every step and
     * returns it unrounded: the caller rounds it once, at its store (docs/DEVIATIONS.md 87) */
    double dValue = (double)xValue - xFrom;
    while (dValue < 0.0f)
        dValue = dValue + xModulus;
    while (dValue >= xModulus)
        dValue = dValue - xModulus;
    dValue = dValue + xFrom;
    return (float)dValue;
}

/* 0x00482EA0 */
unsigned char fn_ucIsThereFloatIfYesConvertItToInteger(tdstGetSetParam *p_stParam)
{
	unsigned char ucIsThereFloat = (unsigned char) M_IsFloatType(p_stParam);

	if (ucIsThereFloat)
	{
		long lValue;

		if ((M_GetSetParam_xValue(p_stParam) < (MTH_tdxReal)MTH_C_MAX_LONG) &&
			(M_GetSetParam_xValue(p_stParam) > (MTH_tdxReal)(-MTH_C_MAX_LONG)))
			lValue = MTH_M_xRealToLong(M_GetSetParam_xValue(p_stParam));
		else if (M_GetSetParam_xValue(p_stParam) > 0)
			lValue = MTH_C_MAX_LONG;
		else
			lValue =- MTH_C_MAX_LONG;

		M_Full_GetSetParam_Integer(p_stParam, lValue);
	}
	return(ucIsThereFloat);
}

/* 0x00482F10 */
unsigned char __cdecl fn_ucAreThereFloatIfYesConvertThem(tdstGetSetParam *p_stParam1,
                                                         tdstGetSetParam *p_stParam2)
{
	unsigned char ucIsThereFloat = (unsigned char) M_IsFloatType(p_stParam1);
	if (ucIsThereFloat)
	{
		if (!M_IsFloatType(p_stParam2))
		{
			M_GetSetParam_xValue(p_stParam2) = MTH_M_xLongToReal(M_GetSetParam_lValue(p_stParam2)) ;
		}
	}
	else
	{
		ucIsThereFloat = (unsigned char) M_IsFloatType(p_stParam2);
		if (ucIsThereFloat)
		{
			M_GetSetParam_xValue(p_stParam1) = MTH_M_xLongToReal(M_GetSetParam_lValue(p_stParam1));
		}
	}
	return(ucIsThereFloat);
}

/* 0x00482F50 */
unsigned char __cdecl fn_ucInternalTurn(HIE_tdxHandleToSuperObject p_SuperObjPerso, MTH_tdxReal xAngle)
{
    struct DNM_stDynamics* pstDynamic;
    MS_tdxHandleToDynam h_Dynam;

    h_Dynam = M_GetMSHandle(p_SuperObjPerso,Dynam);

    if (h_Dynam)
    {
        pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

        if (pstDynamic)
        {
            MEC_vTurnAroundZAxis ( pstDynamic, xAngle );
            return TRUE;
        }
    }
    return FALSE;
}

/* 0x00482F80 */
void fn_vConvertParamToColor(struct tdstGetSetParam_ *p_stParam,struct GEO_tdstColor_ *p_stColor)
{
	MTH_tdxReal lValue, fValue, fFactor = MTH_M_xConstFloatToReal(0.01f);

	lValue = MTH_M_xLongToReal(M_GetSetParam_RedValue(p_stParam));
	if (MTH_M_bLess(lValue, MTH_C_ZERO))
		fValue = MTH_C_ZERO;
	else if (MTH_M_bGreater(lValue, MTH_M_xLongToReal(100)))
		fValue = MTH_C_ONE;
	else
		fValue = MTH_M_xMul(lValue, fFactor);
	p_stColor->xR = fValue;

	lValue = MTH_M_xLongToReal(M_GetSetParam_GreenValue(p_stParam));
	if (MTH_M_bLess(lValue, MTH_C_ZERO))
		fValue = MTH_C_ZERO;
	else if (MTH_M_bGreater(lValue, MTH_M_xLongToReal(100)))
		fValue = MTH_C_ONE;
	else
		fValue = MTH_M_xMul(lValue, fFactor);
	p_stColor->xG = fValue;

	lValue = MTH_M_xLongToReal(M_GetSetParam_BlueValue(p_stParam));
	if (MTH_M_bLess(lValue, MTH_C_ZERO))
		fValue = MTH_C_ZERO;
	else if (MTH_M_bGreater(lValue, MTH_M_xLongToReal(100)))
		fValue = MTH_C_ONE;
	else
		fValue = MTH_M_xMul(lValue, fFactor);
	p_stColor->xB = fValue;

	lValue = MTH_M_xLongToReal(M_GetSetParam_AlphaValue(p_stParam));
	if (MTH_M_bLess(lValue, MTH_C_ZERO))
		fValue = MTH_C_ZERO;
	else if (MTH_M_bGreater(lValue, MTH_M_xLongToReal(100)))
		fValue = MTH_C_ONE;
	else
		fValue = MTH_M_xMul(lValue, fFactor);
	p_stColor->xA = fValue;
}

/* 0x004830C0 */
void fn_vConvertColorToParam(struct GEO_tdstColor_ *p_stColor,struct tdstGetSetParam_ *p_stParam)
{
	M_GetSetParam_RedValue(p_stParam)	=(unsigned char) (100*p_stColor->xR);
	M_GetSetParam_GreenValue(p_stParam)	=(unsigned char) (100*p_stColor->xG);
	M_GetSetParam_BlueValue(p_stParam)	=(unsigned char) (100*p_stColor->xB);
	M_GetSetParam_AlphaValue(p_stParam)	=(unsigned char) (100*p_stColor->xA);
	M_GetSetParam_Type(p_stParam)=E_vt_Color;
}
