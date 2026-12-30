#include <string.h>
#include "acp_base.h"
#include "MTH/MTH_flt.h"
#include "AI.h"
#include "AI/AI_Struc.h"
#include "GAM/PlayAnim.h"
#include "AI/ConvFild.h"
#include "AI/Getset.h"
#include "POS.h"

#include "AI/AITools.h"

#include "MEC.h"

#include "MTH/MTH3D.h"
#include "AI/Procedur.h"

#include "AI/ProtFild.h"

void __cdecl fn_vGetFieldTypeVector(struct tdstGetSetParam_ *p_stGetSetParam)
{
}

/* 0x00455060 */
unsigned char __cdecl fn_ucSetFieldDefaultFunction(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                                   tdstGetSetParam *p_stGetSetParam)
{
    return(C_INVALID_SET);
}

/* 0x0048CE20 */
unsigned char __cdecl fn_ucGetFieldPrevComportIntell(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                                     tdstGetSetParam *p_stGetSetParam)
{
	tdstComport *p_stComport;

	p_stComport = M_GetPrevComport(AI_M_p_stGetIntelligence(AI_M_stGetMindOfSuperObj(hSuperObjPerso)));
	M_Full_GetSetParam_pComport(p_stGetSetParam, p_stComport);
	return(C_VALID_GET);
}

/* 0x0048CE50 */
unsigned char __cdecl fn_ucGetFieldPrevComportReflex(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                                     tdstGetSetParam *p_stGetSetParam)
{
	tdstComport *p_stComport;

	p_stComport = M_GetPrevComport(AI_M_p_stGetReflex(AI_M_stGetMindOfSuperObj(hSuperObjPerso)));
	M_Full_GetSetParam_pComport(p_stGetSetParam, p_stComport);
	return(C_VALID_GET);
}

#include "GAM/Actions/3dData.h"

/* 0x0048CE80 */
unsigned char fn_ucGetFieldShadowScaleX(HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stGetSetParam)
{
	M_Full_GetSetParam_Float(p_stGetSetParam, fn_x3dDataGetShadowScaleXFromSO(hSuperObjPerso));

    return(C_VALID_GET);
}

/* 0x0048CEA0 */
unsigned char fn_ucSetFieldShadowScaleX(HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stGetSetParam)
{
	fn_v3dDataSetShadowScaleXInSO(hSuperObjPerso, M_GetSetParam_xValue(p_stGetSetParam));

    return(C_VALID_SET);
}

/* 0x0048CEC0 */
unsigned char fn_ucGetFieldShadowScaleY(HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stGetSetParam)
{
	M_Full_GetSetParam_Float(p_stGetSetParam, fn_x3dDataGetShadowScaleYFromSO(hSuperObjPerso));

    return(C_VALID_GET);
}

/* 0x0048CEE0 */
unsigned char fn_ucSetFieldShadowScaleY(HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stGetSetParam)
{
	fn_v3dDataSetShadowScaleYInSO(hSuperObjPerso, M_GetSetParam_xValue(p_stGetSetParam));

    return(C_VALID_SET);
}

/* 0x0048CF00 */
unsigned char __cdecl fn_ucGetFieldPosition(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                            tdstGetSetParam *p_stGetSetParam)
{

	M_Full_GetSetParam_p_stVertex(p_stGetSetParam,POS_fn_vGetTranslationVectorReadOnly(hSuperObjPerso->hGlobalMatrix));
	return(C_VALID_GET);
}

unsigned char fn_ucSetFieldOrientation(HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stGetSetParam)
{
    return(C_INVALID_SET);
}

unsigned char __cdecl fn_ucGetFieldOrientation(HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stGetSetParam)
{

	MTH3D_tdstVector stVertexDirection, stVertex;

	MTH3D_M_vSetVectorElements(&stVertexDirection, MTH_C_ZERO, MTH_C_MinusONE, MTH_C_ZERO);
	POS_fn_vMulMatrixVertex(&stVertexDirection,HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObjPerso),&stVertexDirection);

	POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObjPerso),&stVertex);

	MTH3D_M_vSubVector(&stVertexDirection, &stVertexDirection, &stVertex);
	MTH3D_M_vNormalizeVector(&stVertexDirection,&stVertexDirection);

	M_Full_GetSetParam_p_stVertex(p_stGetSetParam,&stVertexDirection);
    return(C_VALID_GET);
}

/* 0x0048D000 */
unsigned char __cdecl fn_ucGetFieldSpeed(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                         tdstGetSetParam *p_stGetSetParam)
{
	MS_tdxHandleToDynam h_Dynam;

	MTH3D_tdstVector *p_stDest = &(M_GetSetParam_stVertexValue(p_stGetSetParam));
	h_Dynam = M_GetMSHandle(hSuperObjPerso,Dynam);

	M_GetSetParam_Type(p_stGetSetParam) = E_vt_Vector;
	if ( h_Dynam )
	{
		struct DNM_stDynamics *p_stDynamic;
	  p_stDynamic = fn_p_stDynamGetDynamics(h_Dynam);
		if ( p_stDynamic )
		{

			*p_stDest = *DNM_M_pDynamicsGetPreviousSpeed (p_stDynamic);

			return(C_VALID_GET);
		}
	}
	MTH3D_M_vNullVector(p_stDest);

	return(C_VALID_GET);
}

/* 0x0048D060 */
unsigned char __cdecl fn_ucGetFieldNormSpeed(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                             tdstGetSetParam *p_stGetSetParam)
{
	MS_tdxHandleToDynam h_Dynam;

	h_Dynam = M_GetMSHandle(hSuperObjPerso,Dynam);

	M_GetSetParam_Type(p_stGetSetParam) = E_vt_Float;

	if (h_Dynam!=NULL)
	{
		struct DNM_stDynamics* pstDynamic;
	  pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);
		if ( pstDynamic )
		{
			MTH3D_tdstVector *p_stCurrSpeed = DNM_M_pDynamicsGetPreviousSpeed (pstDynamic);
			M_GetSetParam_xValue(p_stGetSetParam) = MTH3D_M_xNormVector(p_stCurrSpeed);
			M_GetSetParam_FillCell(p_stGetSetParam);
			return(C_VALID_GET);
		}
	}

	M_GetSetParam_xValue(p_stGetSetParam) = MTH_C_ZERO;
	M_GetSetParam_FillCell(p_stGetSetParam);

	return(C_VALID_GET);
}

/* 0x0048D0D0 */
unsigned char __cdecl fn_ucGetFieldAbsoluteAxisX(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                                 tdstGetSetParam *p_stGetSetParam)
{
	POS_tdstCompletePosition *p_stAbsolutePosition = NULL;
	/* FIX(BUGS.md#4) */
	/* the axes were fetched through NULL (crash) */
	MTH3D_tdstVector stI, stJ, stK;
	MTH3D_tdstVector *p_stI = &stI,*p_stJ = &stJ,*p_stK = &stK;

	p_stAbsolutePosition  =  HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObjPerso);
	POS_fn_vGetRotationMatrix(p_stAbsolutePosition ,p_stI,p_stJ,p_stK);
	M_Full_GetSetParam_p_stVertex(p_stGetSetParam,p_stI);

    return(C_VALID_GET);
}
#include "IPT/IPT.h"

/* 0x0048D110 */
unsigned char fn_ucGetFieldPadGlobalVector(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    M_Full_GetSetParam_p_stVertex(p_stValue, &g_stPadOutput.stPadVector);
    return C_VALID_GET;
}

/* 0x0048D140 */
unsigned char fn_ucSetFieldPadGlobalVector(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    g_stPadOutput.stPadVector = M_GetSetParam_stVectorValue(p_stValue);
    return C_VALID_SET;
}

/* 0x0048D160 */
unsigned char fn_ucGetFieldPadHorizontalAxis(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue, g_stPadOutput.wAxisValueX);
    return C_VALID_GET;
}

/* 0x0048D180 */
unsigned char fn_ucSetFieldPadHorizontalAxis(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    g_stPadOutput.wAxisValueX = M_GetSetParam_wValue(p_stValue);
    return C_VALID_SET;
}

/* 0x0048D1A0 */
unsigned char fn_ucGetFieldPadVerticalAxis(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue, g_stPadOutput.wAxisValueY);
    return C_VALID_GET;
}

/* 0x0048D1C0 */
unsigned char fn_ucSetFieldPadVerticalAxis(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    g_stPadOutput.wAxisValueY = M_GetSetParam_wValue(p_stValue);
    return C_VALID_SET;
}

/* 0x0048D1E0 */
unsigned char fn_ucGetFieldPadAnalogForce(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    M_Full_GetSetParam_Float(p_stValue, g_stPadOutput.xAnalogForce);
    return C_VALID_GET;
}

/* 0x0048D200 */
unsigned char fn_ucSetFieldPadAnalogForce(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    g_stPadOutput.xAnalogForce = M_GetSetParam_xValue(p_stValue);
    return C_VALID_SET;
}

/* 0x0048D210 */
unsigned char fn_ucGetFieldPadTrueAnalogForce(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    M_Full_GetSetParam_Float(p_stValue, g_stPadOutput.xTrueAnalogForce);
    return C_VALID_GET;
}

/* 0x0048D230 */
unsigned char fn_ucSetFieldPadTrueAnalogForce(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    g_stPadOutput.xTrueAnalogForce = M_GetSetParam_xValue(p_stValue);
    return C_VALID_SET;
}

/* 0x0048D240 */
unsigned char fn_ucGetFieldPadRotationAngle(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    M_Full_GetSetParam_Float(p_stValue, g_stPadOutput.xRotationAngle);
    return C_VALID_GET;
}

/* 0x0048D260 */
unsigned char fn_ucSetFieldPadRotationAngle(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    g_stPadOutput.xRotationAngle = M_GetSetParam_xValue(p_stValue);
    return C_VALID_SET;
}

/* 0x0048D270 */
unsigned char fn_ucGetFieldPadSector(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    M_Full_GetSetParam_Integer(p_stValue, g_stPadOutput.lDirectionSector);
    return C_VALID_GET;
}

/* 0x0048D290 */
unsigned char fn_ucSetFieldPadSector(HIE_tdxHandleToSuperObject hSuperObject, struct tdstGetSetParam_ *p_stValue)
{
    g_stPadOutput.lDirectionSector = M_GetSetParam_lValue(p_stValue);
    return C_VALID_SET;
}

unsigned char __cdecl fn_ucGetFieldAbsoluteAxisY(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                                 tdstGetSetParam *p_stGetSetParam)
{
	POS_tdstCompletePosition *p_stAbsolutePosition = NULL;
	/* FIX(BUGS.md#4) */
	/* the axes were fetched through NULL (crash) */
	MTH3D_tdstVector stI, stJ, stK;
	MTH3D_tdstVector *p_stI = &stI,*p_stJ = &stJ,*p_stK = &stK;

	p_stAbsolutePosition  =  HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObjPerso);
	POS_fn_vGetRotationMatrix(p_stAbsolutePosition ,p_stI,p_stJ,p_stK);
	/* FIX(BUGS.md#4) */
	/* the Y and Z getters returned the X axis */
	M_Full_GetSetParam_p_stVertex(p_stGetSetParam,p_stJ);

    return(C_VALID_GET);
}

unsigned char __cdecl fn_ucGetFieldAbsoluteAxisZ(HIE_tdxHandleToSuperObject hSuperObjPerso,
                                                 tdstGetSetParam *p_stGetSetParam)
{
	POS_tdstCompletePosition *p_stAbsolutePosition = NULL;
	/* FIX(BUGS.md#4) */
	/* the axes were fetched through NULL (crash) */
	MTH3D_tdstVector stI, stJ, stK;
	MTH3D_tdstVector *p_stI = &stI,*p_stJ = &stJ,*p_stK = &stK;

	p_stAbsolutePosition  =  HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObjPerso);
	POS_fn_vGetRotationMatrix(p_stAbsolutePosition ,p_stI,p_stJ,p_stK);
	/* FIX(BUGS.md#4) */
	/* the Y and Z getters returned the X axis */
	M_Full_GetSetParam_p_stVertex(p_stGetSetParam,p_stK);

    return(C_VALID_GET);
}
