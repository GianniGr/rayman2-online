#include <string.h>
#include "POS.h"
#include "GLI/light.h"
#include "GLI/Specif/PC_Light.h"

GEO_tdstColor GLI_stFogColor;   /* 0x00504000 */
MTH_tdxReal GLI_xFogNear;   /* 0x00503D74 */
MTH_tdxReal GLI_xFogFar;   /* 0x00503D70 */
MTH_tdxReal GLI_xFogInfinite;   /* 0x00503DA4 */
MTH_tdxReal GLI_xFogBlendNear;   /* 0x00503D6C */
MTH_tdxReal GLI_xFogBlendFar;   /* 0x00503D64 */
ACP_tdxBool	GLI_g_bSaveFog;   /* 0x00503D68 */
tdstFogParams	GLI_g_stSaveFog;   /* 0x00503D80 */

#include "GLI/light_st.h"
#include "GLI/GLD.h"

#include <math.h>
#include "GLI.h"
#include "GAM.h"
#include "SAI/SAI.h"
#include "GEO/GeoMem.h"

struct GLI_tdstLight_ *gs_aDEF_p_CurrentListOfLight[C_lMaxLightInViewport];
long gs_CurrentNumberOfLightInViewport;   /* 0x00503D4C */

unsigned char g_ucTableOfActiveLightsForChar[C_lMaxLightInViewport];

#include "GLI/Object.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/GLI_BigGlobals.h"

void        (*GLI_PC_g_pfnBlendLightColour)(void) = NULL;    /* 0x004A7288 */
MTH3D_tdstVector GLI_PC_g_stLocalOrigin = { 0 };             /* 0x004A7290 */
float        *GLI_PC_g_pxLightColour = NULL;                 /* 0x004A729C */
float        *GLI_PC_g_pxAccumCursor = NULL;                 /* 0x004A72A0 */
float         GLI_PC_g_xLightFactor = 0.0f;                  /* 0x004A72A4 */

#include "MTH/MTH_fopt.h"

void __cdecl GLI_PC_fn_vBlendLightColorRGBA(void);

void __cdecl GLI_PC_fn_vBlendLightColorRGB(void);

void __cdecl GLI_PC_fn_vBlendLightAlpha(void);

#include "GLI/Proj.h"
#include "GLI/Specif/PC_Proj.h"

#include "GLI/watrplan.h"
#include "GLI/Texture.h"
#include "ISI/ISI_Ext.h"
#include "ISI/Specif/PC_Func.h"

/* 0x00487850 */
MTH_tdxReal	GLI_fn_xFogGetFar(GLI_tdstLight *p_stLight)
{
	return p_stLight->xFar;
}

long __cdecl GLI_lGetLightType(GLI_tdstLight *p_stLight)
{
  return( p_stLight->lTypeOfLight );
}

/* 0x0044AE80 */
void __cdecl GLI_vResetTableOfActiveLightsForChar(char _cValue)
{
    memset((void *)g_ucTableOfActiveLightsForChar, (int)_cValue, C_lMaxLightInViewport);
}

void __cdecl GLI_vSetLightActivityForChar(int iNum, unsigned char ucState)
{
    g_ucTableOfActiveLightsForChar[iNum] = ucState;
}

unsigned char __cdecl GLI_bDoesLightAffectBV(struct GLI_tdstLight_ *p_stLight, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius)
{
    switch (p_stLight->lTypeOfLight)
    {
    case GLI_C_lParallelLight:
    case GLI_C_lAmbientLight:
        return TRUE;

    case GLI_C_lSphericalLight:
    case GLI_C_lHotSpotLight:
        {
            MTH3D_tdstVector stDist;
            MTH3D_tdstVector *p_stPos;
            MTH_tdxReal xReach;

            p_stPos = POS_fn_p_stGetTranslationVector(&p_stLight->stMatrix);
            xReach = MTH_M_xAdd(p_stLight->xFar, xRadius);
            MTH3D_M_vSubVector(&stDist, p_stCenter, p_stPos);
            return MTH_M_bLess(MTH3D_M_xSqrVector(&stDist), MTH_M_xSqr(xReach));
        }

    case GLI_C_lParallelLight_With_Limit:
        {
            MTH3D_tdstVector stDist;
            MTH3D_tdstVector *p_stPos;
            MTH_tdxReal xReach;

            p_stPos = POS_fn_p_stGetTranslationVector(&p_stLight->stMatrix);
            xReach = MTH_M_xAdd(p_stLight->xRadius, xRadius);
            MTH3D_M_vSubVector(&stDist, p_stCenter, p_stPos);
            return MTH_M_bLess(MTH3D_M_xSqrVector(&stDist), MTH_M_xSqr(xReach));
        }

    default:
        return TRUE;
    }
}

void __cdecl GLI_vAddLightToViewport(struct GLD_tdstViewportAttributes_ *p_stVpt,
                                     GLI_tdstLight *p_stLight)
{
	if( gs_CurrentNumberOfLightInViewport == C_lMaxLightInViewport )
	{

		return;
	}
	gs_aDEF_p_CurrentListOfLight[gs_CurrentNumberOfLightInViewport++] = p_stLight;
}

void GLI_vPopLightsInViewport(struct GLD_tdstViewportAttributes_ *p_stVpt , unsigned long lNbLightsToPop)
{

    gs_CurrentNumberOfLightInViewport -= lNbLightsToPop;
    if (gs_CurrentNumberOfLightInViewport < 0)
        gs_CurrentNumberOfLightInViewport = 0;
}

void __cdecl GLI_vClearListOfLightInViewport(struct GLD_tdstViewportAttributes_ *p_stVpt)
{
    gs_CurrentNumberOfLightInViewport = 0;

}

void __cdecl GLI_xSetViewportLightsOnOff(unsigned char bOnOff)
{
    int i;
    for (i = 0; i < gs_CurrentNumberOfLightInViewport; i++)
    {
        gs_aDEF_p_CurrentListOfLight[i]->bValid = bOnOff;
    }
}

void __cdecl GLI_xCreateLight(GLI_tdstLight **h_stLight, long lTypeOfLight)
{
	GEO_M_CPAMalloc(*h_stLight,struct GLI_tdstLight_ *,sizeof ( struct GLI_tdstLight_) ,E_uwGEONotEnoughtMemory );

    if (*h_stLight != NULL) {
        (*h_stLight)->lTypeOfLight = lTypeOfLight;
        (*h_stLight)->b_lOnOff = 1;
        (*h_stLight)->stColor.xR = MTH_M_xConstFloatToReal(0.8f);
        (*h_stLight)->stColor.xG = MTH_M_xConstFloatToReal(0.8f);
        (*h_stLight)->stColor.xB = MTH_M_xConstFloatToReal(0.8f);
        (*h_stLight)->stColor.xA = MTH_M_xConstFloatToReal(0.8f);
        (*h_stLight)->stZBuffer.p_xZBufferMap = NULL;
        (*h_stLight)->bValid = 1;
        (*h_stLight)->bIsPainting = 0;
        GLI_vSetObjectLighted(*h_stLight, 3);
        (*h_stLight)->stBackgroundColor.xR = MTH_C_ZERO;
        (*h_stLight)->stBackgroundColor.xG = MTH_C_ZERO;
        (*h_stLight)->stBackgroundColor.xB = MTH_C_ZERO;
        (*h_stLight)->stBackgroundColor.xA = MTH_C_ZERO;
    }
}

void __cdecl GLI_vCopyLight(struct GLI_tdstLight_ *p_stLightDst, struct GLI_tdstLight_ *p_stLightSrc)
{
    memcpy(p_stLightDst, p_stLightSrc, sizeof(struct GLI_tdstLight_));
}

void __cdecl GLI_vStoreLightForInit(struct GLI_tdstLight_ *p_stLight, SAI_tdeFlags eUserFlags)
{
    SAI_fn_bInsertLongInTable((char *)&p_stLight->b_lOnOff, eUserFlags);
    SAI_fn_bInsertLongInTable((char *)&p_stLight->lTypeOfLight, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->xFar, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->xNear, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->xLittleAlpha, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->xBigAlpha, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->xLittleTangent, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->xBigTangent, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->stColor.xR, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->stColor.xG, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->stColor.xB, eUserFlags);
    SAI_fn_bInsertMTHRealInTable((char *)&p_stLight->stColor.xA, eUserFlags);
    SAI_fn_bInsertCharInTable((char *)&p_stLight->ucObjectLighted, eUserFlags);
}

void __cdecl GLI_vRemoveLightForInit(struct GLI_tdstLight_ *p_stLight, SAI_tdeFlags eUserFlags)
{
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->b_lOnOff, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->lTypeOfLight, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->xFar, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->xNear, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->xLittleAlpha, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->xBigAlpha, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->xLittleTangent, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->xBigTangent, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->stColor.xR, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->stColor.xG, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->stColor.xB, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->stColor.xA, eUserFlags);
    SAI_fn_bRemoveValueFromTable((char *)&p_stLight->ucObjectLighted, eUserFlags);
}

void GLI_vSpecularOff()
{
}

void __cdecl GLI_xSetLightState(GLI_tdstLight *p_stLight, long b_lOnOff)   /* 0x00426F40 */
{
    p_stLight->b_lOnOff = b_lOnOff;
}

void __cdecl GLI_xGetLightState(GLI_tdstLight *p_stLight, long *pb_lOnOff) /* 0x00426F50 */
{
    *pb_lOnOff = p_stLight->b_lOnOff;
}

void __cdecl GLI_xSetLightColor(GLI_tdstLight *p_stLight, struct GEO_tdstColor_ *p_stColor) /* 0x00426F60 */
{
    p_stLight->stColor = *p_stColor;
}

void __cdecl GLI_xGetLightColor(GLI_tdstLight *p_stLight, struct GEO_tdstColor_ *p_stColor)
{

    *p_stColor = p_stLight->stColor;
}

void __cdecl GLI_xSetLightMatrix(GLI_tdstLight *p_stLight, POS_tdstCompletePosition *p_stMatrix) /* 0x00426FC0 */
{

    p_stLight->stMatrix = *p_stMatrix;
}

void __cdecl GLI_vSetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal xNear, MTH_tdxReal xFar) /* 0x00426FE0 */
{
    p_stLight->xNear = xNear;
    p_stLight->xFar = xFar;
}

void __cdecl GLI_vGetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal *p_xNear, MTH_tdxReal *p_xFar) /* 0x00427000 */
{
    *p_xNear = p_stLight->xNear;
    *p_xFar  = p_stLight->xFar;
}

void __cdecl GLI_vSetLightAlphas(GLI_tdstLight *p_stLight, MTH_tdxReal xLittleAlpha, MTH_tdxReal xBigAlpha) /* 0x00427020 */
{
    p_stLight->xLittleAlpha = xLittleAlpha;
    p_stLight->xBigAlpha = xBigAlpha;
    p_stLight->xLittleTangent = (float)tan(xLittleAlpha * 0.5);
    p_stLight->xBigTangent = (float)tan(xBigAlpha    * 0.5);
}

void __cdecl GLI_vGetLightAlphas(struct GLI_tdstLight_ *p_stLight, MTH_tdxReal *p_xLittleAlpha, MTH_tdxReal *p_xBigAlpha) /* 0x00427060 */
{
    *p_xLittleAlpha = p_stLight->xLittleAlpha;
    *p_xBigAlpha    = p_stLight->xBigAlpha;
}

void __cdecl GLI_vSetLightType(GLI_tdstLight *p_stLight, long lNewType) /* 0x00427080 */
{

    p_stLight->lTypeOfLight = lNewType;
}

void __cdecl GLI_xGetLightBackgroundColor(GLI_tdstLight *p_stLight, struct GEO_tdstColor_ *p_stColor)
{
	*p_stColor = p_stLight->stBackgroundColor;
	return;
}

unsigned char __cdecl GLI_ucGetObjectLighted(struct GLI_tdstLight_ *p_stLight)
{
    return p_stLight->ucObjectLighted;
}

void __cdecl GLI_vSetObjectLighted(struct GLI_tdstLight_ *p_stLight, unsigned char ucObjectLighted)
{
    p_stLight->ucObjectLighted = ucObjectLighted;
}

MTH_tdxReal __cdecl GLI_fn_xFogGetNear(GLI_tdstLight *p_stLight)       /* 0x004270E0 */
{
    return p_stLight->xNear;
}

MTH_tdxReal __cdecl GLI_fn_xFogGetInfinite(GLI_tdstLight *p_stLight)   /* 0x004270F0 */
{
    return p_stLight->xLittleAlpha;
}

MTH_tdxReal __cdecl GLI_fn_xFogGetBlendNear(GLI_tdstLight *p_stLight)  /* 0x00427100 */
{
    return p_stLight->xBigAlpha;
}

MTH_tdxReal __cdecl GLI_fn_xFogGetBlendFar(GLI_tdstLight *p_stLight)   /* 0x00427110 */
{
    return p_stLight->xIntensity_Min;
}

unsigned long __fastcall GLI_bIsObjectIntersectWithSphericalLight(struct GLI_tdstLight_ *p_stLight,
                                                          GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobals)
{
    unsigned long ulResult = 0xFUL;
    MTH3D_tdstVector stDiff;
    MTH_tdxReal xDist, xReach;

    if (p_stGlobals->stRadiusOfCurrentBoundingSphere == 0.0f)
        return 0xFUL;

    MTH3D_M_vSubVector(&stDiff, &p_stLight->stMatrix.stTranslationVectorPriv,
                       &p_stGlobals->stCenterOfCurrentBoundingSphere);
    xDist = MTH3D_M_xQuickNormVector(&stDiff);

    xReach = xDist - p_stGlobals->stRadiusOfCurrentBoundingSphere;
    if (p_stLight->xFar < xReach)
        return 0;

    xReach = p_stGlobals->stRadiusOfCurrentBoundingSphere + xDist;
    if (p_stLight->xNear > xReach)
        ulResult = 3UL;

    return ulResult;
}

void __cdecl GLI_vSendObjectToSphericalLightNoScale(struct GLI_tdstLight_ *p_stLight, GEO_tdstGeometricObject *p_stVtxBlk,
                                                   float *p_xUnused, GLI_tdstInternalGlobalValuesFor3dEngine *p_stEngine)
{

    float  xNear2;
    float  xFar2;
    float  xInvSpan;
    MTH3D_tdstVector stDiff;
    MTH3D_tdstVector *p_xVtx;
    MTH3D_tdstVector *p_xNrm;
    MTH3D_tdstVector *p_xVtxEnd;
    float  xRsq;
    float  xInv;

    xNear2 = p_stLight->xNear * p_stLight->xNear;
    xFar2  = p_stLight->xFar * p_stLight->xFar;
    if (xNear2 != xFar2) {
        xInvSpan = 1.0f / (xFar2 - xNear2);
    } else {
        xInvSpan = 1.0f;
    }
    p_xVtx    = p_stVtxBlk->d_stListOfPoints;
    /* 0x00427200 */
    p_xVtxEnd = p_xVtx + p_stVtxBlk->xNbPoints;
    p_xNrm    = p_stVtxBlk->d_stListOfPointsNormals;

    while (p_xVtx < p_xVtxEnd) {
        MTH3D_M_vSubVector(&stDiff, p_xVtx, &GLI_PC_g_stLocalOrigin);
        if (((xRsq = MTH_M_xSqr(stDiff.xX)) < xFar2)
            && ((xRsq += MTH_M_xSqr(stDiff.xY)) < xFar2)) {
            xRsq += MTH_M_xSqr(stDiff.xZ);
            if (xRsq < xNear2) {
                GLI_PC_g_xLightFactor = MTH3D_M_xDotProductVector(p_xNrm, &stDiff);
                if (GLI_PC_g_xLightFactor < 0.0) {
                    xInv = MTH_fn_fInvSquareRootOpt(xRsq);
                    GLI_PC_g_xLightFactor = -(xInv * GLI_PC_g_xLightFactor);
                    (*GLI_PC_g_pfnBlendLightColour)();
                }
            } else if (xRsq < xFar2) {
                GLI_PC_g_xLightFactor = MTH3D_M_xDotProductVector(p_xNrm, &stDiff);
                if (GLI_PC_g_xLightFactor < 0.0) {
                    xInv = MTH_fn_fInvSquareRootOpt(xRsq);
                    GLI_PC_g_xLightFactor = (xRsq - xFar2) * xInv * xInvSpan * GLI_PC_g_xLightFactor;
                    (*GLI_PC_g_pfnBlendLightColour)();
                }
            }
        }
        GLI_PC_g_pxAccumCursor += 4;
        p_xVtx++;
        p_xNrm++;
    }
}

void __cdecl GLI_vSendObjectToSphericalLight(struct GLI_tdstLight_ *p_stLight, GEO_tdstGeometricObject *p_stVtxBlk,
                                                         float *p_xUnused, GLI_tdstInternalGlobalValuesFor3dEngine *p_stEngine)
{
    POS_tdstCompletePosition stCombined;
    MTH3D_tdstVector         stOrigin;
    float                    xMaxScale;
    float                    xScaleDev;
    float                    xNear2;
    float                    xFar2;
    float                    xScale;
    MTH3D_tdstVector         stDiff;
    float                    xRsq;
    float                    xInv;
    MTH3D_tdstVector        *p_xNrm;
    GLI_tdstAligned3DVector *p_xEng;
    GLI_tdstAligned3DVector *p_xEngEnd;
    MTH3D_tdstVector        *p_xVtx;

    (void)p_xUnused;
    xMaxScale = POS_fn_xGetMaxScale(p_stEngine->gs_st_CurrentMatrix);
    xScaleDev = MTH_M_xAbs(xMaxScale - 1.0f);
    if (xScaleDev < 0.05) {   /* 0x49C5F8 */
        GLI_vSendObjectToSphericalLightNoScale(p_stLight, p_stVtxBlk, p_xUnused, p_stEngine);
        return;
    }
    {
        xNear2 = p_stLight->xNear * p_stLight->xNear;
        xFar2  = p_stLight->xFar * p_stLight->xFar;
        if (xNear2 != xFar2) {
            xScale = xMaxScale / (xFar2 - xNear2);
        } else {
            xScale = xMaxScale;
        }
        POS_fn_vMulMatrixMatrix(&stCombined, p_stEngine->gs_st_CameraMatrix, &p_stLight->stMatrix);
        POS_fn_vGetTranslationVector(&stCombined, &stOrigin);

        p_xEng    = p_stEngine->GLI_TurnedScaledDisplecedPoint;
        p_xEngEnd = p_xEng + p_stVtxBlk->xNbPoints;
        p_xVtx    = p_stVtxBlk->d_stListOfPoints;
        p_xNrm    = p_stVtxBlk->d_stListOfPointsNormals;

        while (p_xEng < p_xEngEnd) {

            MTH3D_M_vSubVector(&stDiff, &stOrigin, (MTH3D_tdstVector *)p_xEng);
            if (((xRsq = MTH_M_xSqr(stDiff.xX)) < xFar2)
                && ((xRsq += MTH_M_xSqr(stDiff.xY)) < xFar2)) {
                xRsq += MTH_M_xSqr(stDiff.xZ);
                if (xRsq < xNear2) {
                    if (xRsq != 0.0f) {
                        MTH3D_M_vSubVector(&stDiff, p_xVtx, &GLI_PC_g_stLocalOrigin);
                        GLI_PC_g_xLightFactor = MTH3D_M_xDotProductVector(p_xNrm, &stDiff);
                        if (GLI_PC_g_xLightFactor < 0.0) {
                            xInv = MTH_fn_fInvSquareRootOpt(xRsq);
                            GLI_PC_g_xLightFactor = -(xInv * xMaxScale * GLI_PC_g_xLightFactor);
                            (*GLI_PC_g_pfnBlendLightColour)();
                        }
                    } else {
                        GLI_PC_g_xLightFactor = 1.0f;
                        (*GLI_PC_g_pfnBlendLightColour)();
                    }
                } else if (xRsq < xFar2) {
                    MTH3D_M_vSubVector(&stDiff, p_xVtx, &GLI_PC_g_stLocalOrigin);
                    GLI_PC_g_xLightFactor = MTH3D_M_xDotProductVector(p_xNrm, &stDiff);
                    if (GLI_PC_g_xLightFactor < 0.0) {
                        xInv = MTH_fn_fInvSquareRootOpt(xRsq);
                        GLI_PC_g_xLightFactor = (xRsq - xFar2) * xInv * xScale * GLI_PC_g_xLightFactor;
                        (*GLI_PC_g_pfnBlendLightColour)();
                    }
                }
            }
            p_xEng++;
            GLI_PC_g_pxAccumCursor += 4;
            p_xVtx++;
            p_xNrm++;
        }
    }
}

void __cdecl GLI_vSendObjectToSphericalPaintingLight(struct GLI_tdstLight_ *p_stLight, GEO_tdstGeometricObject *p_stObj,
                                                       float *p_xAccum, GLI_tdstInternalGlobalValuesFor3dEngine *p_stEngine)
{
    POS_tdstCompletePosition stCombined;
    MTH3D_tdstVector         stOrigin;
    float                    xNear2;
    float                    xFar2;
    float                    xInvSpan;
    float                    xMaxScale;
    MTH3D_tdstVector         stDiff;
    float                    xDist2;
    float                    xFactor;
    GLI_tdstAligned3DVector *p_stVtx;
    GLI_tdstAligned3DVector *p_stVtxEnd;

    /* 0x42772F */
    xNear2 = MTH_M_xSqr(p_stLight->xNear);
    xFar2  = MTH_M_xSqr(p_stLight->xFar);
    if (xNear2 != xFar2) {
        xInvSpan = 1.0f / (xFar2 - xNear2);
    } else {
        xInvSpan = 1.0f;
    }
    xMaxScale = POS_fn_xGetMaxScale(p_stEngine->gs_st_CurrentMatrix);
    POS_fn_vMulMatrixMatrix(&stCombined, p_stEngine->gs_st_CameraMatrix, &p_stLight->stMatrix);
    POS_fn_vGetTranslationVector(&stCombined, &stOrigin);

    p_stVtx    = p_stEngine->GLI_TurnedScaledDisplecedPoint;
    /* 0x00427720 */
    p_stVtxEnd = p_stVtx + p_stObj->xNbPoints;
    for (; p_stVtx < p_stVtxEnd; p_stVtx++, p_xAccum += 4) {
        /* 0x4277DA */
        MTH3D_M_vSubVector(&stDiff, &stOrigin, (MTH3D_tdstVector *)p_stVtx);
        if (((xDist2 = stDiff.xX * stDiff.xX) < xFar2)
            && ((xDist2 = stDiff.xY * stDiff.xY + xDist2) < xFar2)) {
            xDist2 = stDiff.xZ * stDiff.xZ + xDist2;
            /* 0x427833 */
            if (xDist2 < xNear2) {
                if (xDist2 != 0.0f)
                    xFactor = xMaxScale;
                else
                    xFactor = 1.0f;
            } else if (xDist2 < xFar2) {
                xFactor = (xFar2 - xDist2) * xMaxScale * xInvSpan;
            } else {
                continue;
            }
            if (p_stLight->ucIsAlpha != 1) {
                p_xAccum[0] = p_stLight->stColor.xR * xFactor + p_xAccum[0];
                p_xAccum[1] = p_stLight->stColor.xG * xFactor + p_xAccum[1];
                p_xAccum[2] = p_stLight->stColor.xB * xFactor + p_xAccum[2];
                if (p_stLight->ucIsAlpha != 0)
                    continue;
            }
            p_xAccum[3] = p_stLight->stColor.xA * xFactor + p_xAccum[3];
        }
    }
}

void __cdecl GLI_vSendObjectToSphericalLightMain(struct GLI_tdstLight_ *p_stLight, GEO_tdstGeometricObject *p_stVtxBlk,
                                                  float *p_xOut, GLI_tdstInternalGlobalValuesFor3dEngine *p_stEngine)
{
    unsigned char ucColourMode;

    if (GLI_bIsObjectIntersectWithSphericalLight(p_stLight, p_stEngine) != 0) {
        if (p_stLight->bIsPainting != 0) {
            GLI_vSendObjectToSphericalPaintingLight(p_stLight, p_stVtxBlk, p_xOut, p_stEngine);
            return;
        }
        ucColourMode = p_stLight->ucIsAlpha;
        if (ucColourMode == 1) {
            GLI_PC_g_pfnBlendLightColour = GLI_PC_fn_vBlendLightAlpha;
        } else {
            GLI_PC_g_pfnBlendLightColour = GLI_PC_fn_vBlendLightColorRGB;
            if (ucColourMode != 2) {
                GLI_PC_g_pfnBlendLightColour = GLI_PC_fn_vBlendLightColorRGBA;
            }
        }
        GLI_PC_g_pxAccumCursor = p_xOut;
        GLI_PC_g_pxLightColour = &p_stLight->stColor.xR;

        if ((p_stEngine->lClippingModeMask & 0x800L) == 0) {
            POS_fn_vInvertMatrix(&p_stEngine->gs_st_CurrentMatrixInverted, p_stEngine->gs_st_CurrentMatrix);
            p_stEngine->lClippingModeMask = p_stEngine->lClippingModeMask | 0x800L;
        }

        MTH3D_M_vMulMatrixVector(&GLI_PC_g_stLocalOrigin,
                                 &p_stEngine->gs_st_CurrentMatrixInverted.stTransformMatrixPriv,
                                 &p_stLight->stMatrix.stTranslationVectorPriv);
        MTH3D_M_vAddVector(&GLI_PC_g_stLocalOrigin,
                           &p_stEngine->gs_st_CurrentMatrixInverted.stTranslationVectorPriv,
                           &GLI_PC_g_stLocalOrigin);
        GLI_vSendObjectToSphericalLight(p_stLight, p_stVtxBlk, p_xOut, p_stEngine);
    }
}

/* 0x004A729C */
void __cdecl GLI_PC_fn_vBlendLightColorRGBA(void)
{
    GLI_PC_g_pxAccumCursor[0] = GLI_PC_g_pxLightColour[0] * GLI_PC_g_xLightFactor + GLI_PC_g_pxAccumCursor[0];
    GLI_PC_g_pxAccumCursor[1] = GLI_PC_g_pxLightColour[1] * GLI_PC_g_xLightFactor + GLI_PC_g_pxAccumCursor[1];
    GLI_PC_g_pxAccumCursor[2] = GLI_PC_g_pxLightColour[2] * GLI_PC_g_xLightFactor + GLI_PC_g_pxAccumCursor[2];
    GLI_PC_g_pxAccumCursor[3] = GLI_PC_g_pxLightColour[3] * GLI_PC_g_xLightFactor + GLI_PC_g_pxAccumCursor[3];
}

void __cdecl GLI_PC_fn_vBlendLightColorRGB(void)
{
    GLI_PC_g_pxAccumCursor[0] = GLI_PC_g_pxLightColour[0] * GLI_PC_g_xLightFactor + GLI_PC_g_pxAccumCursor[0];
    GLI_PC_g_pxAccumCursor[1] = GLI_PC_g_pxLightColour[1] * GLI_PC_g_xLightFactor + GLI_PC_g_pxAccumCursor[1];
    GLI_PC_g_pxAccumCursor[2] = GLI_PC_g_pxLightColour[2] * GLI_PC_g_xLightFactor + GLI_PC_g_pxAccumCursor[2];
}

void __cdecl GLI_PC_fn_vBlendLightAlpha(void)
{
    float *p_xColour = GLI_PC_g_pxLightColour;
    float *p_xAccum  = GLI_PC_g_pxAccumCursor;
    p_xAccum[3] = p_xColour[3] * GLI_PC_g_xLightFactor + p_xAccum[3];
}

unsigned long __fastcall GLI_bIsObjectIntersectWithHotSpotLight(struct GLI_tdstLight_ *p_stLight,
                                                           GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobals)
{
    MTH3D_tdstVector stTrs;

    if (p_stGlobals->stRadiusOfCurrentBoundingSphere == 0.0f)
        return TRUE;

    POS_fn_vGetTranslationVector(&p_stLight->stMatrix, &stTrs);
    MTH3D_M_vSubVector(&stTrs, &stTrs, &p_stGlobals->stCenterOfCurrentBoundingSphere);
    if (MTH_M_bLess(MTH3D_M_xQuickNormVector(&stTrs),
                    MTH_M_xAdd(p_stLight->xFar, p_stGlobals->stRadiusOfCurrentBoundingSphere)))
        return TRUE;
    return FALSE;
}

void __cdecl GLI_vSendObjectToHotSpotLight(struct GLI_tdstLight_ *p_stLight, GEO_tdstGeometricObject *p_stVtxBlk,
                                                     float *p_xOut, GLI_tdstInternalGlobalValuesFor3dEngine *p_stEngine)
{
    float axDepth[2500];
    POS_tdstCompletePosition stMat;
    MTH3D_tdstVector stColT, stColP, stColQ, stColR, stColS;
    float xAtt;
    float xFarSq, xNearSq, xInvFarNear, xInvRange;
    float xProjX, xProjY, xProjZ;
    float xDx, xDy, xDz;
    float xSqrX, xSqrY, xSqrZ;
    float xRatio, xDist2;
    long  lX, lY;
    long  i;

    xFarSq = MTH_M_xSqr(p_stLight->xFar);
    xNearSq = MTH_M_xSqr(p_stLight->xNear);
    if (p_stLight->xFar - p_stLight->xNear != 0.0f)
        xInvFarNear = 1.0f / (xFarSq - xNearSq);
    else
        xInvFarNear = 1.0f;
    if (p_stLight->xBigTangent - p_stLight->xLittleTangent != 0.0f)
        xInvRange = 1.0f / (p_stLight->xBigTangent - p_stLight->xLittleTangent);
    else
        xInvRange = 1.0f;

    POS_fn_vInvertIsoMatrix(&stMat, p_stEngine->gs_st_CurrentMatrix);
    POS_fn_vMulMatrixMatrix(&stMat, &stMat, &p_stLight->stMatrix);
    POS_fn_vGetRotationMatrix(&stMat, &stColP, &stColQ, &stColR);
    POS_fn_vMulMatrixMatrix(&stMat, p_stEngine->gs_st_CameraMatrix, &p_stLight->stMatrix);
    POS_fn_vGetTranslationVector(&stMat, &stColT);
    POS_fn_vGetRotationMatrix(&stMat, &stColR, &stColQ, &stColS);

    GLI_xSerialDotProductAligned(p_stVtxBlk->xNbPoints, p_stEngine->GLI_TurnedScaledDisplecedPoint,
                                 axDepth, &stColR.xX, sizeof(float));

    xProjX = MTH3D_M_xDotProductVector(&stColR, &stColT);
    xProjY = MTH3D_M_xDotProductVector(&stColQ, &stColT);
    xProjZ = MTH3D_M_xDotProductVector(&stColS, &stColT);

    if (p_stLight->stZBuffer.p_xZBufferMap != NULL) {
        for (i = 0; i < p_stVtxBlk->xNbPoints; i++, p_xOut += 4) {
            xSqrX = xProjX - axDepth[i];
            xDx = xSqrX;
            axDepth[i] = 0.0f;
            if (xSqrX < p_stLight->xFar && xSqrX > 0.0) {
                xSqrY = xProjY - MTH3D_M_xDotProductVector(
                    (MTH3D_tdstVector *)&p_stEngine->GLI_TurnedScaledDisplecedPoint[i], &stColQ);
                xDy = xSqrY;
                if (xSqrY < p_stLight->xFar && xSqrY > -p_stLight->xFar) {
                    xSqrZ = xProjZ - MTH3D_M_xDotProductVector(
                        (MTH3D_tdstVector *)&p_stEngine->GLI_TurnedScaledDisplecedPoint[i], &stColS);
                    xDz = xSqrZ;
                    if (xSqrZ < p_stLight->xFar && xSqrZ > -p_stLight->xFar) {
                        xSqrX *= xSqrX;
                        xSqrY *= xSqrY;
                        xSqrZ *= xSqrZ;
                        if (xSqrX != 0.0f) {
                            xRatio = (xSqrZ + xSqrY) * MTH_M_xInvLow(xSqrX);
                            if (xRatio < p_stLight->xBigTangent) {
                                xSqrX = xSqrZ + xSqrY + xSqrX;
                                xDist2 = xSqrX;
                                if (xSqrX <= xFarSq) {
                                    if (xSqrX < xNearSq)
                                        xAtt = 1.0f;
                                    else
                                        xAtt = -((xSqrX - xFarSq) * xInvFarNear);
                                    if (xRatio > p_stLight->xLittleTangent)
                                        xAtt = -((xRatio - p_stLight->xBigTangent) * xInvRange) * xAtt;
                                    if (p_stLight->bIsPainting) {
                                        if (xSqrX != 0.0f) {
                                            xSqrX = (xSqrX < 0.0) ? -xSqrX : xSqrX;
                                            xSqrX = MTH3D_M_xQuickNormVector(&stColP) * xSqrX;
                                        } else {
                                            xSqrX = 1.0f;
                                        }
                                    } else {
                                        if (xSqrX != 0.0f)
                                            xSqrX = (MTH3D_M_xDotProductVector(&p_stVtxBlk->d_stListOfPointsNormals[i], &stColP) + 1.0f) * 0.5f;
                                        else
                                            xSqrX = 1.0f;
                                    }
                                    if (xSqrX > 0.0f) {
                                        xAtt = xSqrX * xAtt;
                                        xDx = MTH_M_xInvLow(xDx);
                                        lX = (long)(p_stLight->stZBuffer.xCoefX * xDy * xDx);
                                        lY = (long)(p_stLight->stZBuffer.xCoefY * xDz * xDx);
                                        if (lX > -(p_stLight->stZBuffer.lSizeX >> 1) && lX < (p_stLight->stZBuffer.lSizeX >> 1)
                                            && lY > -(p_stLight->stZBuffer.lSizeY >> 1) && lY < (p_stLight->stZBuffer.lSizeY >> 1)
                                            && p_stLight->stZBuffer.p_xMiddleZBufferMap[p_stLight->stZBuffer.lSizeX * lY + lX] <= xDx) {
                                            axDepth[i] = xDist2;
                                            xSqrX = xSqrX * xAtt;
                                            if (p_stLight->ucIsAlpha == 1) {
                                                p_xOut[3] += p_stLight->stColor.xA * xSqrX;
                                            } else {
                                                p_xOut[0] += p_stLight->stColor.xR * xSqrX;
                                                p_xOut[1] += p_stLight->stColor.xG * xSqrX;
                                                p_xOut[2] += p_stLight->stColor.xB * xSqrX;
                                                if (p_stLight->ucIsAlpha == 0)
                                                    p_xOut[3] += p_stLight->stColor.xA * xSqrX;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    } else {
        for (i = 0; i < p_stVtxBlk->xNbPoints; i++, p_xOut += 4) {
            xSqrX = xProjX - axDepth[i];
            axDepth[i] = 0.0f;
            if (xSqrX < p_stLight->xFar && xSqrX > 0.0) {
                xSqrY = xProjY - MTH3D_M_xDotProductVector(
                    (MTH3D_tdstVector *)&p_stEngine->GLI_TurnedScaledDisplecedPoint[i], &stColQ);
                if (xSqrY < p_stLight->xFar && xSqrY > -p_stLight->xFar) {
                    xSqrZ = xProjZ - MTH3D_M_xDotProductVector(
                        (MTH3D_tdstVector *)&p_stEngine->GLI_TurnedScaledDisplecedPoint[i], &stColS);
                    if (xSqrZ < p_stLight->xFar && xSqrZ > -p_stLight->xFar) {
                        xSqrX *= xSqrX;
                        xSqrY *= xSqrY;
                        xSqrZ *= xSqrZ;
                        if (xSqrX != 0.0f) {
                            xRatio = (xSqrZ + xSqrY) * MTH_M_xInvLow(xSqrX);
                            if (xRatio < p_stLight->xBigTangent) {
                                xSqrX = xSqrZ + xSqrY + xSqrX;
                                xDist2 = xSqrX;
                                if (xSqrX <= xFarSq) {
                                    if (xSqrX < xNearSq)
                                        xAtt = 1.0f;
                                    else
                                        xAtt = -((xSqrX - xFarSq) * xInvFarNear);
                                    if (xRatio > p_stLight->xLittleTangent)
                                        xAtt = -((xRatio - p_stLight->xBigTangent) * xInvRange) * xAtt;
                                    if (p_stLight->bIsPainting) {
                                        if (xSqrX != 0.0f) {
                                            xSqrX = (xSqrX < 0.0) ? -xSqrX : xSqrX;
                                            xSqrX = MTH3D_M_xQuickNormVector(&stColP) * xSqrX;
                                        } else {
                                            xSqrX = 1.0f;
                                        }
                                    } else {
                                        if (xSqrX != 0.0f)
                                            xSqrX = (MTH3D_M_xDotProductVector(&p_stVtxBlk->d_stListOfPointsNormals[i], &stColP) + 1.0f) * 0.5f;
                                        else
                                            xSqrX = 1.0f;
                                    }
                                    if (xSqrX > 0.0f) {
                                        axDepth[i] = xDist2;
                                        xAtt = xAtt * xSqrX;
                                        if (p_stLight->ucIsAlpha == 1) {
                                            p_xOut[3] += p_stLight->stColor.xA * xAtt;
                                        } else {
                                            p_xOut[0] += p_stLight->stColor.xR * xAtt;
                                            p_xOut[1] += p_stLight->stColor.xG * xAtt;
                                            p_xOut[2] += p_stLight->stColor.xB * xAtt;
                                            if (p_stLight->ucIsAlpha == 0)
                                                p_xOut[3] += p_stLight->stColor.xA * xAtt;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void __cdecl GLI_vSendObjectToAmbientLight(struct GLI_tdstLight_ *p_stLight, GEO_tdstGeometricObject *p_stObject,
                                           float *p_xAccum, GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobaleMT)
{
    unsigned char ucMode = p_stLight->ucIsAlpha;

    if (ucMode == 1) {
        p_xAccum[3] = p_stLight->stColor.xA + p_xAccum[3];
        return;
    }
    p_xAccum[0] = p_stLight->stColor.xR + p_xAccum[0];
    p_xAccum[1] = p_stLight->stColor.xG + p_xAccum[1];
    p_xAccum[2] = p_stLight->stColor.xB + p_xAccum[2];
    if (p_stLight->ucIsAlpha == 0) {
        p_xAccum[3] = p_stLight->stColor.xA + p_xAccum[3];
    }
}

void __cdecl GLI_vSendObjectToParallelLight(struct GLI_tdstLight_ *p_stLight, GEO_tdstGeometricObject *p_stVtxBlock,
                                                        float *p_xOut, GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobals)
{
    float axProj[2500];
    MTH3D_tdstVector stLine;
    MTH3D_tdstVector stDir;
    float *p_xCurrent;
    float *p_xNormal;
    float *p_xEnd;
    float *p_xWrite;

    p_xCurrent = &p_stLight->stMatrix.stRotationMatrixPriv.stCol_0.xZ;
    MTH3D_M_vSetVectorElements(&stLine, *p_xCurrent, *(p_xCurrent + 3), *(p_xCurrent + 6));

    p_xCurrent = &p_stGlobals->gs_st_CurrentMatrix->stRotationMatrixPriv.stCol_0.xX;
    stDir.xX = stLine.xX * *p_xCurrent++;
    stDir.xX += stLine.xY * *p_xCurrent++;
    stDir.xX += stLine.xZ * *p_xCurrent++;
    stDir.xY = stLine.xX * *p_xCurrent++;
    stDir.xY += stLine.xY * *p_xCurrent++;
    stDir.xY += stLine.xZ * *p_xCurrent++;
    stDir.xZ = stLine.xX * *p_xCurrent++;
    stDir.xZ += stLine.xY * *p_xCurrent++;
    stDir.xZ += stLine.xZ * *p_xCurrent++;

    p_xCurrent = axProj;
    p_xEnd = p_xCurrent + p_stVtxBlock->xNbPoints;
    p_xNormal = &p_stVtxBlock->d_stListOfPointsNormals->xX;
    while (p_xCurrent < p_xEnd) {
        *p_xCurrent = stDir.xX * *p_xNormal++;
        *p_xCurrent += stDir.xY * *p_xNormal++;
        *p_xCurrent += stDir.xZ * *p_xNormal++;
        p_xCurrent++;
    }

    p_xWrite = p_xOut;
    p_xEnd = p_xWrite + p_stVtxBlock->xNbPoints * 4;
    p_xCurrent = axProj;
    if (p_stLight->ucIsAlpha == 0) {
        for (; p_xWrite < p_xEnd; p_xWrite += 4, p_xCurrent++) {
            if (MTH_M_ulInterpretFloatAsLong(*p_xCurrent) & 0x80000000UL) {
                p_xWrite[0] -= *p_xCurrent * p_stLight->stColor.xR;
                p_xWrite[1] -= *p_xCurrent * p_stLight->stColor.xG;
                p_xWrite[2] -= *p_xCurrent * p_stLight->stColor.xB;
                p_xWrite[3] -= *p_xCurrent * p_stLight->stColor.xA;
            }
        }
    } else if (p_stLight->ucIsAlpha == 1) {
        for (; p_xWrite < p_xEnd; p_xWrite += 4, p_xCurrent++) {
            if (MTH_M_ulInterpretFloatAsLong(*p_xCurrent) & 0x80000000UL) {
                p_xWrite[3] -= *p_xCurrent * p_stLight->stColor.xA;
            }
        }
    } else {
        for (; p_xWrite < p_xEnd; p_xWrite += 4, p_xCurrent++) {
            if (MTH_M_ulInterpretFloatAsLong(*p_xCurrent) & 0x80000000UL) {
                p_xWrite[0] -= *p_xCurrent * p_stLight->stColor.xR;
                p_xWrite[1] -= *p_xCurrent * p_stLight->stColor.xG;
                p_xWrite[2] -= *p_xCurrent * p_stLight->stColor.xB;
            }
        }
    }
}

float __cdecl GLI_xGetParallelBoxCoefficient(float xValue, float xOuterLo, float xInnerLo,
                                         float xInnerHi, float xOuterHi)
{
    float xDenom;
    float xRes;

    xRes = MTH_C_ONE;
    if ((xValue < xOuterLo) || (xValue > xOuterHi)) {
        xRes = MTH_C_ZERO;
    }
    else if (xValue < xInnerLo) {
        xDenom = xInnerLo - xOuterLo;
        if (MTH_M_bDifferentZero(xDenom)) {
            /* 0x4286B0 */
            xRes = (xValue - xOuterLo) * MTH_fn_fInverseOpt(xDenom);
        }
    }
    else if (xValue > xInnerHi) {
        xDenom = xInnerHi - xOuterHi;
        if (MTH_M_bDifferentZero(xDenom)) {
            xRes = (xValue - xOuterHi) * MTH_fn_fInverseOpt(xDenom);
        }
    }
    return xRes;
}

float __cdecl GLI_xGetParallelBoxAlpha(struct GLI_tdstLight_ *p_stLight, MTH3D_tdstVector *p_stPos,
                                             MTH3D_tdstVector *p_stRef)
{
    float xSgnA;
    float xSgnB;
    float xF1;
    float xF2;
    float xF3;
    float xRes;

    /* 0x4287C6 */
    xSgnA = p_stPos->xZ;
    xSgnB = p_stRef->xZ;
    if (p_stLight->bIsPainting == 0) {
        /* 0x4287E1 */
        xSgnA = MTH_M_xSign(xSgnA);
        xSgnB = MTH_M_xSign(xSgnB);
        if (xSgnA == xSgnB) {
            return 0.0f;
        }
    }

    /* 0x428873 */
    xF1 = GLI_xGetParallelBoxCoefficient(p_stPos->xX, p_stLight->xExter_Min_Pos.xX, p_stLight->xInter_Min_Pos.xX,
                                  p_stLight->xInter_Max_Pos.xX, p_stLight->xExter_Max_Pos.xX);
    if (MTH_M_bEqualZero(xF1)) {
        return 0.0f;
    }
    xF2 = GLI_xGetParallelBoxCoefficient(p_stPos->xY, p_stLight->xExter_Min_Pos.xY, p_stLight->xInter_Min_Pos.xY,
                                  p_stLight->xInter_Max_Pos.xY, p_stLight->xExter_Max_Pos.xY);
    if (MTH_M_bEqualZero(xF2)) {
        return 0.0f;
    }
    xF3 = GLI_xGetParallelBoxCoefficient(p_stPos->xZ, p_stLight->xExter_Min_Pos.xZ, p_stLight->xInter_Min_Pos.xZ,
                                  p_stLight->xInter_Max_Pos.xZ, p_stLight->xExter_Max_Pos.xZ);
    if (MTH_M_bEqualZero(xF3)) {
        return 0.0f;
    }
    xRes = MTH_M_xMax(xF1, xF2);
    xRes = ((1.0f - xRes) * p_stLight->xIntensity_Min + p_stLight->xIntensity_Max * xRes) * xF3
           + (1.0f - xF3) * p_stLight->xIntensity_Min;
    return xRes;
}

void __cdecl GLI_vSendObjectToParallelLightOtherType(struct GLI_tdstLight_ *p_stLight, GEO_tdstGeometricObject *p_stVtxBlk,
                                                             float *p_xOut, GLI_tdstInternalGlobalValuesFor3dEngine *p_stEngine)
{
    POS_tdstCompletePosition stLightMatrix;
    POS_tdstCompletePosition stInvLightMatrix;
    POS_tdstCompletePosition stInverseLight;
    POS_tdstCompletePosition stResMatrix;
    MTH3D_tdstVector         stVertex;
    MTH3D_tdstVector         stNormal;
    MTH3D_tdstVector         stVertexInLight;
    MTH3D_tdstVector         stObjCenter;
    MTH3D_tdstVector         stLightCenter;
    MTH3D_tdstVector         stDiff;
    float                    xSqrRadius;
    float                    xMaxScale;
    float                    xAlpha;
    float                    xDist;
    float                    xReach;
    long                     bInit = 0;
    long                     lVtx;

    POS_fn_vMulMatrixMatrix(&stLightMatrix, p_stEngine->gs_st_CameraMatrix, &p_stLight->stMatrix);
    POS_fn_vMulMatrixVertex(&stLightCenter, &stLightMatrix, &p_stLight->xCenterBox);
    POS_fn_vMulMatrixVertex(&stObjCenter, p_stEngine->gs_st_CameraMatrix,
                            &p_stEngine->stCenterOfCurrentBoundingSphere);
    xMaxScale = POS_fn_xGetMaxScale(p_stEngine->gs_st_CurrentMatrix);
    xSqrRadius = MTH_M_xSqr(p_stLight->xRadius);

    if (MTH_M_bDifferentZero(p_stEngine->stRadiusOfCurrentBoundingSphere)) {
        MTH3D_M_vSubVector(&stDiff, &stLightCenter, &stObjCenter);
        xDist = MTH3D_M_xQuickNormVector(&stDiff);
        xReach = p_stEngine->stRadiusOfCurrentBoundingSphere + p_stLight->xRadius;
        if (xReach > xDist) {
            return;
        }
    }

    for (lVtx = 0; lVtx < p_stVtxBlk->xNbPoints; lVtx++, p_xOut += 4) {
        MTH3D_M_vSubVector(&stDiff, &stLightCenter,
                           (MTH3D_tdstVector *)&p_stEngine->GLI_TurnedScaledDisplecedPoint[lVtx]);
        xReach = MTH_M_xSqr(stDiff.xX);
        if (xReach < xSqrRadius) {
            xReach += MTH_M_xSqr(stDiff.xY);
            if (xReach < xSqrRadius) {
                xReach += MTH_M_xSqr(stDiff.xZ);
                if (xReach < xSqrRadius) {
                    if (!bInit) {
                        POS_fn_vInvertMatrix(&stInvLightMatrix, &stLightMatrix);
                        POS_fn_vInvertMatrix(&stInverseLight, &p_stLight->stMatrix);
                        POS_fn_vMulMatrixMatrix(&stResMatrix, p_stEngine->gs_st_CurrentMatrix, &stInverseLight);
                        bInit = 1;
                    }
                    MTH3D_M_vSetVectorElements(&stVertex,
                                               p_stEngine->GLI_TurnedScaledDisplecedPoint[lVtx].xX,
                                               p_stEngine->GLI_TurnedScaledDisplecedPoint[lVtx].xY,
                                               p_stEngine->GLI_TurnedScaledDisplecedPoint[lVtx].xZ);
                    POS_fn_vMulMatrixVertex(&stVertexInLight, &stInvLightMatrix, &stVertex);
                    POS_fn_vMulMatrixVector(&stNormal, &stResMatrix, &p_stVtxBlk->d_stListOfPointsNormals[lVtx]);
                    xAlpha = GLI_xGetParallelBoxAlpha(p_stLight, &stVertexInLight, &stNormal);
                    if (p_stLight->bIsPainting) {
                        xAlpha = MTH_M_bLessZero(xAlpha) ? MTH_M_xNeg(xAlpha) : xAlpha;
                    } else {
                        xAlpha = MTH_M_xMul(MTH_M_xAbs(stNormal.xZ), xAlpha);
                    }
                    if (MTH_M_bGreaterZero(xAlpha)) {
                        p_xOut[0] += p_stLight->stColor.xR * xAlpha;
                        p_xOut[1] += p_stLight->stColor.xG * xAlpha;
                        p_xOut[2] += p_stLight->stColor.xB * xAlpha;
                        p_xOut[3] += p_stLight->stColor.xA * xAlpha;
                    }
                }
            }
        }
    }
}

void __cdecl GLI_vSendObjectToLights(struct GLI_tdstLight_ **p_stLight, GEO_tdstGeometricObject *p_stObject,
                                     GEO_tdstColor *p_stColorRLID, GEO_tdstColor *p_stColorRLIS,
                                     GEO_tdstColor *p_stColorRLIA, long lNumberOfLights, GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobaleMT)
{
    int lLight;

    p_stColorRLIA->xR = MTH_C_ZERO;
    p_stColorRLIA->xG = MTH_C_ZERO;
    p_stColorRLIA->xB = MTH_C_ZERO;
    p_stColorRLIA->xA = MTH_C_ZERO;

    /* 0x428CEC */
    for (lLight = 0; lLight < lNumberOfLights; lLight++) {
        if (p_stLight[lLight]->b_lOnOff && p_stLight[lLight]->bValid && g_ucTableOfActiveLightsForChar[lLight]) {
            if (p_stLight[lLight]->lTypeOfLight == GLI_C_lAmbientLight)
                GLI_vSendObjectToAmbientLight(p_stLight[lLight], p_stObject, &p_stColorRLIA->xR, p_stGlobaleMT);
            else if (p_stLight[lLight]->lTypeOfLight == GLI_C_lSphericalLight)
                GLI_vSendObjectToSphericalLightMain(p_stLight[lLight], p_stObject, &p_stColorRLID->xR, p_stGlobaleMT);
            else if (p_stLight[lLight]->lTypeOfLight == GLI_C_lParallelLight)
                GLI_vSendObjectToParallelLight(p_stLight[lLight], p_stObject, &p_stColorRLID->xR, p_stGlobaleMT);
            else if (p_stLight[lLight]->lTypeOfLight == GLI_C_lParallelLight_With_Limit)
                GLI_vSendObjectToParallelLightOtherType(p_stLight[lLight], p_stObject, &p_stColorRLID->xR, p_stGlobaleMT);
            else if (p_stLight[lLight]->lTypeOfLight == GLI_C_lHotSpotLight)
            {
                if (GLI_bIsObjectIntersectWithHotSpotLight(p_stLight[lLight], p_stGlobaleMT))
                    GLI_vSendObjectToHotSpotLight(p_stLight[lLight], p_stObject, &p_stColorRLID->xR, p_stGlobaleMT);
            }
        }
    }

    GLI_vFogWaterPlaneEffect(p_stGlobaleMT, 0L, (long)p_stObject->xNbPoints);
}

/* 0x00428da0 */
void __cdecl GLI_vCopyRLI2ComputeBufferISI(GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobals,
                                       ISI_tdstColor *d_stColor, long lIndex, long lCount)
{
    ISI_ColISIToGEO((float *)&p_stGlobals->GLI_aDEF_stColorsRLID[lIndex],
                                      (short *)d_stColor, lCount);
}
