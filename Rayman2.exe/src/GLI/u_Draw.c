#include "GLI.h"
#include "GLI/VisuSet.h"
#include "GLI/watrplan.h"
#include "GLI/Camera.h"
#include "GLI/Texture.h"
#include "FIL/FIL_Pub.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "MMG/Specif/PC_SNAReloc.h"
#include "TEX.H"
#include "GLI/Init_Gli.h"
#include "MTH/MTH3D.h"
#include "GAM.h"
#include "GLI/Specif/PC_Globals.h"
#include "POS.h"
#include "GLI/Object.h"
#include "GLI/Proj.h"
#include "GLI/Specif/PC_Proj.h"
#include "GLI/sprite.h"
#ifdef RAYMAN2_MODERN
#include "SCT/SctScene.h"
#endif /* RAYMAN2_MODERN */

tdstLensFlareTab g_stLensFlare;   /* 0x005036C0 */

static void *gp_vLensFlareRef;   /* 0x004A72A8 */

char g_GLI_bForceAAAColor=0;	/* 0x004A72AC */
unsigned char g_GLI_ForcedAAAColor[3];	/* 0x00503748 */

#include "ISI/ISI_Ext.h"
#include "GLI/Cache.h"
#include "ERM/CpaError.h"

#include "GLI/GLI_BigGlobals.h"


#include "GLI/VisuS_st.h"

#include "GAM/GamOpt.h"

#include "GLI/Vpt3D.h"
#include "GLI/mater_st.h"
#include "GLI/u_Draw.h"
#include "GLD/GLD_Pub.h"
#include "GLI/GLI_ratio.h"

#include "GLI/Material.h"
#include "GEO/color.h"
#include "GLI/GLI_Defn.h"

/* 0x00428dd0 */
void __cdecl GLI_vSetLensFlareRef ( void *p_vRef )
{
    gp_vLensFlareRef = p_vRef;
}

/* 0x00428de0 */
char __cdecl GLI_cRegisterLensFlare (void *p_vRef)
{
    long i;
    long lNb;

    if (p_vRef != NULL) {
        lNb = g_stLensFlare.lNumberOfLensFlare;
        for (i = 0; i < lNb; i++) {
            if (g_stLensFlare.p_vReference[i] == p_vRef) return (char)i;
        }

        if (lNb < GLI_C_MaxLensFlare) {
            g_stLensFlare.p_vReference[lNb] = p_vRef;
            g_stLensFlare.lApparitionTrame[g_stLensFlare.lNumberOfLensFlare] =
                (long)fn_ulGetTrameNumber();
            g_stLensFlare.lCounter[g_stLensFlare.lNumberOfLensFlare] = 0;
            g_stLensFlare.bIntersect[g_stLensFlare.lNumberOfLensFlare] = 0;
            return (char)(++g_stLensFlare.lNumberOfLensFlare - 1);
        }
    }
    return -1;
}

/* 0x00428e60 */
void __cdecl GLI_vUnregisterLensFlare(void *p_vRef)
{
    long i;
    long lNb;

    if (p_vRef != NULL) {
        lNb = g_stLensFlare.lNumberOfLensFlare;
        for (i = 0; i < lNb; i++) {
            if (g_stLensFlare.p_vReference[i] == p_vRef) {
                /* FIX(BUGS.md#49): the whole entry moves down, not only its reference */
                for (; i + 1 < lNb; i++) {
                    g_stLensFlare.p_vReference[i]     = g_stLensFlare.p_vReference[i + 1];
                    g_stLensFlare.lApparitionTrame[i] = g_stLensFlare.lApparitionTrame[i + 1];
                    g_stLensFlare.lCounter[i]         = g_stLensFlare.lCounter[i + 1];
                    g_stLensFlare.bIntersect[i]       = g_stLensFlare.bIntersect[i + 1];
                }
                g_stLensFlare.lNumberOfLensFlare--;
                return;
            }
        }
    }
}

/* 0x00428ed0 */
long __cdecl GLI_lLensFlareExist(void *p_vRef)
{
    long i;

    if (p_vRef != NULL) {
        for (i = 0; i < g_stLensFlare.lNumberOfLensFlare; i++) {
            if (g_stLensFlare.p_vReference[i] == p_vRef) {
                return i;
            }
        }
    }
    return -1;
}
void __cdecl GLI_vInitLensFlare (void)
{
    g_stLensFlare.lNumberOfLensFlare = 0;
}

#include "GEO/GeoSprit.h"
#include "GMT/GmtFunct.h"

/* 0x00428F10 */
void __cdecl GLI_vDrawLensFlare(struct GLD_tdstViewportAttributes_ *p_stVpt,
                                struct GEO_tdstGeometricObject_ *p_stObj,
                                GEO_tdstIndexedSprite *p_stISpr,
                                struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT)
{
    GLI_tdstAligned2DVector a4_st2DVertex[4];
    MTH_tdxReal xX0, xY0, xX1, xY1;
    MTH_tdxReal xScaleX, xScaleY;
    MTH_tdxReal xScale;
    unsigned long ulTrame;
    long lSavedDrawMode;
    char cIndex;
    ACP_tdxBool bIntersect;
    ACP_tdxBool bNewTrame;

    cIndex = (char)GLI_lLensFlareExist(gp_vLensFlareRef);
    ulTrame = fn_ulGetTrameNumber();

    if ((ulTrame & 1) != (unsigned long)(cIndex & 1))
    {
        bIntersect = HIE_fn_bIsSegmentIntersectedInCameraSector(p_stGlobaleMT->gs_st_CameraMatrix, p_stGlobaleMT->gs_st_CurrentMatrix);
        if (cIndex >= 0)
        {
            if (g_stLensFlare.bIntersect[cIndex] != bIntersect)
                g_stLensFlare.lCounter[cIndex] = 0;
            g_stLensFlare.bIntersect[cIndex] = bIntersect;
        }
    }
    else
    {
        if (cIndex < 0)
            return;
        if (ulTrame - g_stLensFlare.lApparitionTrame[cIndex] < GLI_C_lMaxTimeForLensFlare)
            bIntersect = g_stLensFlare.bIntersect[cIndex];
        else
        {
            bIntersect = HIE_fn_bIsSegmentIntersectedInCameraSector(p_stGlobaleMT->gs_st_CameraMatrix, p_stGlobaleMT->gs_st_CurrentMatrix);
            if (g_stLensFlare.bIntersect[cIndex] != bIntersect)
                g_stLensFlare.lCounter[cIndex] = 0;
            g_stLensFlare.bIntersect[cIndex] = bIntersect;
        }
    }

    xScale = 1.0f;
    if (bIntersect)
    {

        if (cIndex < 0)
            return;
        ulTrame -= g_stLensFlare.lApparitionTrame[cIndex];
        if (ulTrame < GLI_C_lMaxTimeForLensFlare)
            xScale = (float)(GLI_C_lMaxTimeForLensFlare - ulTrame) / 8.0f;
        else
        {
            GLI_vUnregisterLensFlare(gp_vLensFlareRef);
            return;
        }
    }
    else
    {
        cIndex = GLI_cRegisterLensFlare(gp_vLensFlareRef);
        /* FIX(BUGS.md#33) */
        /* the table is full: no entry to write, the flare keeps its full size (as retail draws it) */
        if (cIndex >= 0)
        {
        /* the fade in counts engine frames, as the fade out: not the draws between two steps */
        bNewTrame = (g_stLensFlare.lApparitionTrame[cIndex] != (long)ulTrame);
        g_stLensFlare.lApparitionTrame[cIndex] = ulTrame;
        if (g_stLensFlare.lCounter[cIndex] < 4)
        {
            xScale = (float)g_stLensFlare.lCounter[cIndex] / 8.0f;
            if (bNewTrame)
            g_stLensFlare.lCounter[cIndex]++;
        }
        }
    }

    xX0 = p_stISpr->hSprite->d_xSizeOfSprite->xX;
    xY0 = 0.0f;
    xX1 = 0.0f;
    xY1 = -p_stISpr->hSprite->d_xSizeOfSprite->xY;
    if (!POS_fn_ulIsNotScaledMatrix(&p_stGlobaleMT->gs_st_CurrentMatrixMultiplyedWithCameraMatrix))
    {
        xScaleX = POS_fn_xGetXScale(&p_stGlobaleMT->gs_st_CurrentMatrixMultiplyedWithCameraMatrix);
        xScaleY = POS_fn_xGetYScale(&p_stGlobaleMT->gs_st_CurrentMatrixMultiplyedWithCameraMatrix);
        xX0 = p_stISpr->hSprite->d_xSizeOfSprite->xX * xScaleX;
        xY1 = MTH_M_xMul(-p_stISpr->hSprite->d_xSizeOfSprite->xY, xScaleY);
    }

    a4_st2DVertex[0].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX + (xX0 + xX1) * xScale;
    a4_st2DVertex[0].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY + (xY0 + xY1) * xScale;
    a4_st2DVertex[1].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX + (xX1 - xX0) * xScale;
    a4_st2DVertex[1].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY + (xY1 - xY0) * xScale;
    a4_st2DVertex[2].xX = MTH_M_xAdd(p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX, MTH_M_xMul(MTH_M_xSub(-xX0, xX1), xScale));
    a4_st2DVertex[2].xY = MTH_M_xAdd(p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY, MTH_M_xMul(MTH_M_xSub(-xY0, xY1), xScale));
    a4_st2DVertex[3].xX = MTH_M_xAdd(p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX, MTH_M_xMul(MTH_M_xSub(xX0, xX1), xScale));
    a4_st2DVertex[3].xY = MTH_M_xAdd(p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY, MTH_M_xMul(MTH_M_xSub(xY0, xY1), xScale));

    if (xScale < 100.0f)
    {
        xScale = GLI_vGetGlobalAlpha() * xScale;
        GLI_vSetGlobalAlpha(xScale);
    }

    p_stGlobaleMT->hCurrentMaterial = GMT_fn_hGetVisualMaterial(*p_stISpr->hSprite->d_hMaterial);
    lSavedDrawMode = p_stGlobaleMT->lHierachDrawMask;
    p_stGlobaleMT->lHierachDrawMask = lSavedDrawMode & ~GLI_C_lIsTestingBackface;
    /* FIX(BUGS.md#56): GLI_DRV_vComputeFogEffect writes 32 bits a point */
    p_stGlobaleMT->ulSpecularColorForSprite = ((unsigned int *)p_stGlobaleMT->GLI_aDEF_stColorsRLIS)[p_stISpr->xCenterPoint];
    GLI_vDoMaterialSelection(p_stGlobaleMT);
    GLI_DRV_g_vSendSpriteToClip(a4_st2DVertex, 1.0f, p_stGlobaleMT);
    gp_vLensFlareRef = NULL;
    p_stGlobaleMT->lHierachDrawMask = lSavedDrawMode;
}

/* 0x004291E0 */
void GLI_vDrawIndexedSprite(struct GLD_tdstViewportAttributes_ *p_stVpt,
                            struct GEO_tdstGeometricObject_ *p_stObj,
                            struct GEO_tdstIndexedSprite_ *p_stISpr,
                            struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT)
{
    GLI_tdstAligned3DVector a3_stAxis[3];
    GLI_tdstAligned2DVector a3_st2DAxis[3];
    GLI_tdstAligned2DVector a4_st2DVertex[4];
    MTH_tdxReal xScaleX, xScaleY;
    long lSavedDrawMode;

    if ((p_stISpr->hSprite != NULL)
        && (p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xOoZ >= 0.0f)
        && !(*p_stISpr->hSprite->d_xSpriteDrawMode & GEO_C_lSpriteDrawDisable))
    {
        a3_stAxis[0].xX = p_stISpr->hSprite->d_xSizeOfSprite->xX;
        a3_stAxis[0].xY = 0.0f;
        a3_stAxis[1].xX = 0.0f;
        a3_stAxis[1].xY = -p_stISpr->hSprite->d_xSizeOfSprite->xY;
        a3_stAxis[2].xX = 0.0f;
        a3_stAxis[2].xY = 0.0f;

        if (*p_stISpr->hSprite->d_xSpriteDrawMode & GEO_C_lSpriteDrawModeLensFlare)
        {
            GLI_vDrawLensFlare(p_stVpt, p_stObj, p_stISpr, p_stGlobaleMT);
            return;
        }

        if (!POS_fn_ulIsNotScaledMatrix(&p_stGlobaleMT->gs_st_CurrentMatrixMultiplyedWithCameraMatrix))
        {
            xScaleX = POS_fn_xGetXScale(&p_stGlobaleMT->gs_st_CurrentMatrixMultiplyedWithCameraMatrix);
            xScaleY = POS_fn_xGetYScale(&p_stGlobaleMT->gs_st_CurrentMatrixMultiplyedWithCameraMatrix);
            a3_stAxis[0].xX = p_stISpr->hSprite->d_xSizeOfSprite->xX * xScaleX;
            a3_stAxis[1].xY = MTH_M_xMul(-p_stISpr->hSprite->d_xSizeOfSprite->xY, xScaleY);
        }
        a3_stAxis[2].xZ = a3_stAxis[1].xZ = a3_stAxis[0].xZ = p_stGlobaleMT->GLI_TurnedScaledDisplecedPoint[p_stISpr->xCenterPoint].xZ;

        if (*p_stISpr->hSprite->d_xSpriteDrawMode & GEO_C_lSpriteDrawMode2DScaled)
        {
            GLI_xSerialProjectionNoTrans(((GLI_tdstSpecificAttributesFor3D *)p_stVpt->p_vSpecificToXD)->p_stCam, 3, a3_stAxis, a3_st2DAxis);
            a4_st2DVertex[0].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX - a3_st2DAxis[0].xX - a3_st2DAxis[1].xX + a3_st2DAxis[2].xX;
            a4_st2DVertex[0].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY - a3_st2DAxis[0].xY - a3_st2DAxis[1].xY + a3_st2DAxis[2].xY;
            a4_st2DVertex[1].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX + a3_st2DAxis[0].xX - a3_st2DAxis[1].xX + a3_st2DAxis[2].xX;
            a4_st2DVertex[1].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY + a3_st2DAxis[0].xY - a3_st2DAxis[1].xY + a3_st2DAxis[2].xY;
            a4_st2DVertex[2].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX + a3_st2DAxis[0].xX + a3_st2DAxis[1].xX + a3_st2DAxis[2].xX;
            a4_st2DVertex[2].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY + a3_st2DAxis[0].xY + a3_st2DAxis[1].xY + a3_st2DAxis[2].xY;
            a4_st2DVertex[3].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX - a3_st2DAxis[0].xX + a3_st2DAxis[1].xX + a3_st2DAxis[2].xX;
            a4_st2DVertex[3].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY - a3_st2DAxis[0].xY + a3_st2DAxis[1].xY + a3_st2DAxis[2].xY;
        }
        else
        {
            a4_st2DVertex[0].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX + a3_stAxis[0].xX + a3_stAxis[1].xX;
            a4_st2DVertex[0].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY + a3_stAxis[0].xY + a3_stAxis[1].xY;
            a4_st2DVertex[1].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX - a3_stAxis[0].xX + a3_stAxis[1].xX;
            a4_st2DVertex[1].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY - a3_stAxis[0].xY + a3_stAxis[1].xY;
            a4_st2DVertex[2].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX - a3_stAxis[0].xX - a3_stAxis[1].xX;
            a4_st2DVertex[2].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY - a3_stAxis[0].xY - a3_stAxis[1].xY;
            a4_st2DVertex[3].xX = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xX + a3_stAxis[0].xX - a3_stAxis[1].xX;
            a4_st2DVertex[3].xY = p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xY + a3_stAxis[0].xY - a3_stAxis[1].xY;
        }

        p_stGlobaleMT->hCurrentMaterial = GMT_fn_hGetVisualMaterial(*p_stISpr->hSprite->d_hMaterial);
        lSavedDrawMode = p_stGlobaleMT->lHierachDrawMask;
        p_stGlobaleMT->lHierachDrawMask = lSavedDrawMode & ~GLI_C_lIsTestingBackface;
        /* FIX(BUGS.md#56): GLI_DRV_vComputeFogEffect writes 32 bits a point */
        p_stGlobaleMT->ulSpecularColorForSprite = ((unsigned int *)p_stGlobaleMT->GLI_aDEF_stColorsRLIS)[p_stISpr->xCenterPoint];
        GLI_vDoMaterialSelection(p_stGlobaleMT);
#ifdef RAYMAN2_MODERN
        SCT_fn_vSceneSpriteSent(p_stISpr, a4_st2DVertex, p_stGlobaleMT);
#endif /* RAYMAN2_MODERN */
        GLI_DRV_g_vSendSpriteToClip(a4_st2DVertex, p_stGlobaleMT->GLI_ScreenPoint[p_stISpr->xCenterPoint].xOoZ, p_stGlobaleMT);
        p_stGlobaleMT->lHierachDrawMask = lSavedDrawMode;
    }
}

void GLI_vDraw2DSprite(struct GLD_tdstViewportAttributes_ *p_stVpt,
                       MTH_tdxReal xXPointA,
                       MTH_tdxReal xXPointB,
                       MTH_tdxReal xYPointA,
                       MTH_tdxReal xYPointB,
                       ACP_tdxHandleOfMaterial hMaterial)
{
    GLI_tdstAligned2DVector a4_st2DVertex[5];
    GEO_tdstColor stLocalColor;

    stLocalColor.xG = stLocalColor.xB = stLocalColor.xR = MTH_C_ZERO;
    GLI_xSetMaterialAmbientCoef(hMaterial, &stLocalColor);
    stLocalColor.xG = stLocalColor.xB = stLocalColor.xR = MTH_C_ONE;
    GLI_xSetMaterialDiffuseCoef(hMaterial, &stLocalColor);
    stLocalColor.xG = stLocalColor.xB = stLocalColor.xR = MTH_C_ZERO;
    GLI_xSetMaterialSpecularCoef(hMaterial, 0, &stLocalColor);

    /* in the 4:3 band, except full-width sprites */
    {
        MTH_tdxReal xWidth = MTH_M_xLongToReal(p_stVpt->dwWidth);
        if ( GLI_g_xSafeAreaRatio < MTH_C_ONE
          && !( xXPointB <= MTH_C_ZERO && xXPointA >= xWidth ) )
        {
            xXPointA = GLI_fn_xToSafeArea(xXPointA, xWidth);
            xXPointB = GLI_fn_xToSafeArea(xXPointB, xWidth);
        }
    }

    a4_st2DVertex[0].xX = (float)(long)xXPointA;
    a4_st2DVertex[0].xY = (float)(long)xYPointA;
    a4_st2DVertex[0].xOoZ = MTH_C_ONE;
    a4_st2DVertex[1].xX = (float)(long)xXPointB;
    a4_st2DVertex[1].xY = (float)(long)xYPointA;
    a4_st2DVertex[1].xOoZ = MTH_C_ONE;
    a4_st2DVertex[2].xX = (float)(long)xXPointB;
    a4_st2DVertex[2].xY = (float)(long)xYPointB;
    a4_st2DVertex[2].xOoZ = MTH_C_ONE;
    a4_st2DVertex[3].xX = (float)(long)xXPointA;
    a4_st2DVertex[3].xY = (float)(long)xYPointB;
    a4_st2DVertex[3].xOoZ = MTH_C_ONE;

    GLI_BIG_GLOBALS->hCurrentMaterial = hMaterial;
    GLI_BIG_GLOBALS->hCurrentMaterial->xMaterialType = GLI_C_lAllIsEnable - GLI_C_lIsTestingBackface;
    GLI_BIG_GLOBALS->lCurrentDrawMask = GLI_C_lAllIsEnable - GLI_C_lIsTestingBackface;
    GLI_BIG_GLOBALS->lHierachDrawMask = GLI_C_lAllIsEnable - GLI_C_lIsTestingBackface;

    GLI_vDoMaterialSelection(GLI_BIG_GLOBALS);
    GLI_BIG_GLOBALS->xTextureDontAcceptFog = 1;
    (*GLI_DRV_g_vSendSpriteToClip)(a4_st2DVertex, MTH_C_ONE, GLI_BIG_GLOBALS);
}

MTH_tdxReal GLI_g_fZValueForSprite = MTH_C_ONE;	/* 0x004A07D4 */
#define GLI_SPRITE_MATERIAL_MASK   (GLI_C_lAllIsEnable - GLI_C_lIsTestingBackface - GLI_C_lIsNotGrided)

/* 0x00429670 */
void __cdecl GLI_vDraw2DSpriteWithPercent(
    GLD_tdstViewportAttributes *p_stViewport,
    MTH_tdxReal XMin, MTH_tdxReal YMin,
    MTH_tdxReal XMax, MTH_tdxReal YMax,
    ACP_tdxHandleOfMaterial hMaterial)
{
    GLI_tdstAligned2DVector a4_st2DVertex[4];
    unsigned int a4_ulColor[4];     /* the driver reads 4-byte colours; long has 8 bytes on x86_64 Linux */
    unsigned long ulAlpha;
    unsigned long ulColor;
    MTH_tdxReal xLeft, xRight, xTop, xBottom;

    xLeft = MTH_M_xMul(MTH_M_xMul(XMin, 0.01f), MTH_M_xLongToReal(p_stViewport->dwWidth));
    xRight = MTH_M_xMul(MTH_M_xMul(XMax, 0.01f), MTH_M_xLongToReal(p_stViewport->dwWidth));
    xTop = MTH_M_xMul(MTH_M_xMul(YMin, 0.01f), MTH_M_xLongToReal(p_stViewport->dwHeight));
    xBottom = MTH_M_xMul(MTH_M_xMul(YMax, 0.01f), MTH_M_xLongToReal(p_stViewport->dwHeight));

    /* in the 4:3 band, except full-width sprites (backgrounds, fades) */
    if ( GLI_g_xSafeAreaRatio < MTH_C_ONE
      && !( XMin <= MTH_C_ZERO && XMax >= MTH_M_xConstFloatToReal(100.0f) ) )
    {
        xLeft = GLI_fn_xToSafeArea(xLeft, MTH_M_xLongToReal(p_stViewport->dwWidth));
        xRight = GLI_fn_xToSafeArea(xRight, MTH_M_xLongToReal(p_stViewport->dwWidth));
    }

    a4_st2DVertex[0].xX = xRight;
    a4_st2DVertex[0].xY = xTop;
    a4_st2DVertex[0].xOoZ = MTH_C_ONE;
    a4_st2DVertex[1].xX = xLeft;
    a4_st2DVertex[1].xY = xTop;
    a4_st2DVertex[1].xOoZ = MTH_C_ONE;
    a4_st2DVertex[2].xX = xLeft;
    a4_st2DVertex[2].xY = xBottom;
    a4_st2DVertex[2].xOoZ = MTH_C_ONE;
    a4_st2DVertex[3].xX = xRight;
    a4_st2DVertex[3].xY = xBottom;
    a4_st2DVertex[3].xOoZ = MTH_C_ONE;

    GLI_BIG_GLOBALS->hCurrentMaterial = hMaterial;
    GLI_BIG_GLOBALS->hCurrentMaterial->xMaterialType = GLI_SPRITE_MATERIAL_MASK;
    GLI_BIG_GLOBALS->lHierachDrawMask = GLI_SPRITE_MATERIAL_MASK;
    GLI_BIG_GLOBALS->lCurrentDrawMask = GLI_SPRITE_MATERIAL_MASK;

    GLI_vDoMaterialSelection(GLI_BIG_GLOBALS);
    GLI_BIG_GLOBALS->xTextureDontAcceptFog = 1;

    if (g_GLI_bForceAAAColor)
    {
        ulAlpha = GLI_BIG_GLOBALS->ulColorInitForSprite & 0xff000000;
        ulColor = ulAlpha | (g_GLI_ForcedAAAColor[0] << 16) | (g_GLI_ForcedAAAColor[1] << 8) | g_GLI_ForcedAAAColor[2];
        a4_ulColor[0] = a4_ulColor[1] = ulAlpha | 0x00ffffff;
        a4_ulColor[2] = a4_ulColor[3] = ulColor;
        GLI_DRV_g_vSendSpriteToClipWithColors(a4_st2DVertex, a4_ulColor, GLI_g_fZValueForSprite, GLI_BIG_GLOBALS);
    }
    else
        GLI_DRV_g_vSendSpriteToClip(a4_st2DVertex, GLI_g_fZValueForSprite, GLI_BIG_GLOBALS);
}

#include "GAM/Actions/3dData.h"

extern unsigned char g_bHasTextureAnimationFinished;
extern unsigned char g_bTakeCareOfAnimationCoordination;
extern unsigned char g_bOneShotAnim;
extern float g_BaseTimeForParticleAnimation;

/* 0x005036B0 */
extern struct GLI_tdstMaterial_ *gs_hDefaultMaterial;

void GLI_vDisplayFrame(MTH3D_tdstVector *pPosition,
                       MTH3D_tdstVector *pDirection,
                       MTH_tdxReal Transparency,
                       GLD_tdstViewportAttributes *_p_stViewport)
{
    MTH_tdxReal xSavedAlpha;

    xSavedAlpha = GLI_vGetGlobalAlpha();
    GLI_vSetGlobalAlpha(Transparency);

    gs_hDefaultMaterial->stAmbient.xB = 0.0f;
    gs_hDefaultMaterial->stAmbient.xG = 0.0f;
    gs_hDefaultMaterial->stAmbient.xR = 0.0f;

    GLI_vDraw2DSpriteWithPercent(
        _p_stViewport,
        pPosition->xX,  pPosition->xY,
        pDirection->xX, pDirection->xY,
        gs_hDefaultMaterial);

    GLI_vSetGlobalAlpha(xSavedAlpha);
}

int __cdecl GLI_vDrawWorldSprite(
    MTH3D_tdstVector           *pPosition,
    void                       *pVisualMaterial,
    MTH_tdxReal                 fscaleX,
    MTH_tdxReal                 fscaleY,
    GLD_tdstViewportAttributes *_p_stViewport,
    unsigned long               AnimTime)
{
    GLI_tdstCamera *p_stCam;
    MTH3D_tdstVector stSrc;
    MTH3D_tdstVector stDest;
    GLI_tdstAligned2DVector st2DDest;
    GLI_tdstAligned3DVector a3_stAxis[3];
    GLI_tdstAligned2DVector a3_st2DAxis[3];
    GLI_tdstAligned2DVector a4_st2DVertex[4];
    long lSavedDrawMode;

    p_stCam = ((GLI_tdstSpecificAttributesFor3D *)_p_stViewport->p_vSpecificToXD)->p_stCam;

    g_bTakeCareOfAnimationCoordination = 1;
    g_BaseTimeForParticleAnimation = MTH_M_xLongToReal(AnimTime);
    g_bOneShotAnim = 1;
    g_bHasTextureAnimationFinished = 0;

    MTH3D_M_vCopyVector(&stSrc, pPosition);
    POS_fn_vMulMatrixVertex(&stDest, &p_stCam->stMatrix, &stSrc);
    GLI_xSerialProjection(p_stCam, 1, (GLI_tdstAligned3DVector *)&stDest, &st2DDest);

    a3_stAxis[0].xX = fscaleX;
    a3_stAxis[0].xY = 0.0f;
    a3_stAxis[0].xZ = stDest.xZ;
    a3_stAxis[1].xX = 0.0f;
    a3_stAxis[1].xY = -fscaleY;
    a3_stAxis[1].xZ = stDest.xZ;
    a3_stAxis[2].xX = 0.0f;
    a3_stAxis[2].xY = 0.0f;
    a3_stAxis[2].xZ = stDest.xZ;
    GLI_xSerialProjectionNoTrans(p_stCam, 3, a3_stAxis, a3_st2DAxis);

    a4_st2DVertex[0].xX = st2DDest.xX - a3_st2DAxis[0].xX - a3_st2DAxis[1].xX + a3_st2DAxis[2].xX;
    a4_st2DVertex[0].xY = MTH_M_xAdd(MTH_M_xSub(MTH_M_xSub(st2DDest.xY, a3_st2DAxis[0].xY), a3_st2DAxis[1].xY), a3_st2DAxis[2].xY);
    a4_st2DVertex[1].xX = st2DDest.xX + a3_st2DAxis[0].xX - a3_st2DAxis[1].xX + a3_st2DAxis[2].xX;
    a4_st2DVertex[1].xY = st2DDest.xY + a3_st2DAxis[0].xY - a3_st2DAxis[1].xY + a3_st2DAxis[2].xY;
    a4_st2DVertex[2].xX = st2DDest.xX + a3_st2DAxis[0].xX + a3_st2DAxis[1].xX + a3_st2DAxis[2].xX;
    a4_st2DVertex[2].xY = st2DDest.xY + a3_st2DAxis[0].xY + a3_st2DAxis[1].xY + a3_st2DAxis[2].xY;
    a4_st2DVertex[3].xX = st2DDest.xX - a3_st2DAxis[0].xX + a3_st2DAxis[1].xX + a3_st2DAxis[2].xX;
    a4_st2DVertex[3].xY = st2DDest.xY - a3_st2DAxis[0].xY + a3_st2DAxis[1].xY + a3_st2DAxis[2].xY;

    g_bTakeCareOfAnimationCoordination = 1;
    g_BaseTimeForParticleAnimation = MTH_M_xLongToReal(AnimTime);
    g_bOneShotAnim = 1;
    g_bHasTextureAnimationFinished = 0;

    GLI_BIG_GLOBALS->hCurrentMaterial = pVisualMaterial;
    lSavedDrawMode = GLI_BIG_GLOBALS->lHierachDrawMask;
    GLI_BIG_GLOBALS->lHierachDrawMask = GLI_SPRITE_MATERIAL_MASK;
    GLI_vDoMaterialSelection(GLI_BIG_GLOBALS);
    GLI_BIG_GLOBALS->xTextureDontAcceptFog = 1;
    GLI_BIG_GLOBALS->xWaterPlaneDistance = 0;
#ifdef RAYMAN2_MODERN
    SCT_fn_vAddSceneParticle(&stSrc, NULL, NULL, fscaleX, fscaleY, GLI_BIG_GLOBALS);
#endif /* RAYMAN2_MODERN */
    if ((st2DDest.xOoZ > 0.0f) && (st2DDest.xOoZ <= 4.0f))
    {
#ifdef RAYMAN2_MODERN
        SCT_fn_vSceneSpriteSent(NULL, a4_st2DVertex, GLI_BIG_GLOBALS);
#endif /* RAYMAN2_MODERN */
        GLI_DRV_g_vSendSpriteToClip(a4_st2DVertex, st2DDest.xOoZ, GLI_BIG_GLOBALS);
    }
    GLI_BIG_GLOBALS->lHierachDrawMask = lSavedDrawMode;

    g_bTakeCareOfAnimationCoordination = 0;
    g_bOneShotAnim = 0;
    return g_bHasTextureAnimationFinished;
}

int GLI_vDrawWorldPlanarSprite(MTH3D_tdstVector *pPosition,
                               void *pVisualMaterial,
                               MTH_tdxReal fscaleX,
                               MTH_tdxReal fscaleY,
                               GLD_tdstViewportAttributes *_p_stViewport,
                               unsigned long AnimTime)
{
    GLI_tdstCamera *p_stCam;
    MTH3D_tdstVector aPts[5];
    GLI_tdstAligned2DVector aProj[5];
    GLI_tdstAligned3DVector a5_stSaved[5];
    long lSavedDrawMode;
#ifdef RAYMAN2_MODERN
    static const MTH3D_tdstVector stAxisX = { 1.0f, 0.0f, 0.0f }, stAxisY = { 0.0f, -1.0f, 0.0f };
#endif /* RAYMAN2_MODERN */

    p_stCam = ((GLI_tdstSpecificAttributesFor3D *)_p_stViewport->p_vSpecificToXD)->p_stCam;

    aPts[0].xX = pPosition->xX - fscaleX;
    aPts[0].xY = pPosition->xY - fscaleY;
    aPts[0].xZ = pPosition->xZ;
    aPts[1].xX = pPosition->xX + fscaleX;
    aPts[1].xY = pPosition->xY - fscaleY;
    aPts[1].xZ = pPosition->xZ;
    aPts[2].xX = pPosition->xX + fscaleX;
    aPts[2].xY = pPosition->xY + fscaleY;
    aPts[2].xZ = pPosition->xZ;
    aPts[3].xX = pPosition->xX - fscaleX;
    aPts[3].xY = pPosition->xY + fscaleY;
    aPts[3].xZ = pPosition->xZ;
    aPts[4].xX = pPosition->xX;
    aPts[4].xY = pPosition->xY;
    aPts[4].xZ = pPosition->xZ;

    memcpy(a5_stSaved, GLI_BIG_GLOBALS->GLI_TurnedScaledDisplecedPoint, 5);
    GLI_xSerialLinearOp(5, aPts, GLI_BIG_GLOBALS->GLI_TurnedScaledDisplecedPoint, &p_stCam->stMatrix);
    GLI_xSerialProjection(p_stCam, 5, GLI_BIG_GLOBALS->GLI_TurnedScaledDisplecedPoint, aProj);

    g_BaseTimeForParticleAnimation = (float)AnimTime;
    g_bTakeCareOfAnimationCoordination = 1;
    g_bOneShotAnim = 1;
    g_bHasTextureAnimationFinished = 0;

    GLI_BIG_GLOBALS->hCurrentMaterial = (struct GLI_tdstMaterial_ *)pVisualMaterial;
    lSavedDrawMode = GLI_BIG_GLOBALS->lHierachDrawMask;
    GLI_BIG_GLOBALS->lHierachDrawMask = lSavedDrawMode & ~(GLI_C_lIsTestingBackface | GLI_C_lIsNotGrided);
    GLI_BIG_GLOBALS->lCurrentDrawMask = GLI_BIG_GLOBALS->lHierachDrawMask;

    GLI_vDoMaterialSelection(GLI_BIG_GLOBALS);
    GLI_BIG_GLOBALS->xTextureDontAcceptFog = 1;
    GLI_BIG_GLOBALS->xWaterPlaneDistance = 1;
#ifdef RAYMAN2_MODERN
    SCT_fn_vAddSceneParticle(&aPts[4], &stAxisX, &stAxisY, fscaleX, fscaleY, GLI_BIG_GLOBALS);
    SCT_fn_vSceneSpriteSent(NULL, aProj, GLI_BIG_GLOBALS);
#endif /* RAYMAN2_MODERN */
    (*GLI_DRV_g_vSendSpriteToClip)(aProj,
                                   aProj[4].xOoZ,
                                   GLI_BIG_GLOBALS);
    GLI_BIG_GLOBALS->xWaterPlaneDistance = 0;

    memcpy(GLI_BIG_GLOBALS->GLI_TurnedScaledDisplecedPoint, a5_stSaved, 5);
    GLI_BIG_GLOBALS->lHierachDrawMask = lSavedDrawMode;

    g_bTakeCareOfAnimationCoordination = 0;
    g_bOneShotAnim = 0;
    return g_bHasTextureAnimationFinished;
}

int GLI_vDrawWorldOrthoPlanarSprite(MTH3D_tdstVector *pPosition,
                                    void *pVisualMaterial,
                                    MTH_tdxReal fscaleX,
                                    MTH_tdxReal fscaleY,
                                    GLD_tdstViewportAttributes *_p_stViewport,
                                    unsigned long AnimTime,
                                    MTH3D_tdstVector *p_stV1,
                                    MTH3D_tdstVector *p_stV2,
                                    int FollowZ)
{
    GLI_tdstCamera *p_stCam;
    MTH3D_tdstVector aPts[5];
    GLI_tdstAligned3DVector a5_stSaved[5];
    GLI_tdstAligned2DVector aProj[5];
    float x1, y1, z1;
    float x2, y2, z2;
    long lSavedDrawMode;

    p_stCam = ((GLI_tdstSpecificAttributesFor3D *)_p_stViewport->p_vSpecificToXD)->p_stCam;

    x1 = (fscaleX * p_stV1->xX);
    y1 = (fscaleX * p_stV1->xY);
    z1 = (fscaleX * p_stV1->xZ);
    x2 = (fscaleY * p_stV2->xX);
    y2 = (fscaleY * p_stV2->xY);
    z2 = (fscaleY * p_stV2->xZ);

    aPts[0].xX = pPosition->xX - x1 + x2;
    aPts[0].xY = pPosition->xY - y1 + y2;
    aPts[0].xZ = pPosition->xZ - z1 + z2;
    aPts[1].xX = pPosition->xX + x1 + x2;
    aPts[1].xY = pPosition->xY + y1 + y2;
    aPts[1].xZ = pPosition->xZ + z1 + z2;
    aPts[2].xX = pPosition->xX + x1 - x2;
    aPts[2].xY = pPosition->xY + y1 - y2;
    aPts[2].xZ = pPosition->xZ + z1 - z2;
    aPts[3].xX = pPosition->xX - x1 - x2;
    aPts[3].xY = pPosition->xY - y1 - y2;
    aPts[3].xZ = pPosition->xZ - z1 - z2;
    aPts[4].xX = pPosition->xX;
    aPts[4].xY = pPosition->xY;
    aPts[4].xZ = pPosition->xZ;

    memcpy(a5_stSaved, GLI_BIG_GLOBALS->GLI_TurnedScaledDisplecedPoint, sizeof(a5_stSaved));

    GLI_xSerialLinearOp(5, aPts, GLI_BIG_GLOBALS->GLI_TurnedScaledDisplecedPoint,
                                    &p_stCam->stMatrix);
    GLI_xSerialProjection(p_stCam, 5, GLI_BIG_GLOBALS->GLI_TurnedScaledDisplecedPoint, aProj);

    g_BaseTimeForParticleAnimation = (float)AnimTime;
    g_bTakeCareOfAnimationCoordination = 1;
    g_bOneShotAnim = 1;
    g_bHasTextureAnimationFinished = 0;

    GLI_BIG_GLOBALS->hCurrentMaterial = (struct GLI_tdstMaterial_ *)pVisualMaterial;
    lSavedDrawMode = GLI_BIG_GLOBALS->lHierachDrawMask;
    GLI_BIG_GLOBALS->lHierachDrawMask = lSavedDrawMode & ~(GLI_C_lIsTestingBackface | GLI_C_lIsNotGrided);
    GLI_BIG_GLOBALS->lCurrentDrawMask = GLI_BIG_GLOBALS->lHierachDrawMask;

    GLI_vDoMaterialSelection(GLI_BIG_GLOBALS);
    GLI_BIG_GLOBALS->xTextureDontAcceptFog = 1;
    GLI_BIG_GLOBALS->xWaterPlaneDistance = 1;
#ifdef RAYMAN2_MODERN
    SCT_fn_vAddSceneParticle(&aPts[4], p_stV1, p_stV2, fscaleX, fscaleY, GLI_BIG_GLOBALS);
    SCT_fn_vSceneSpriteSent(NULL, aProj, GLI_BIG_GLOBALS);
#endif /* RAYMAN2_MODERN */
    (*GLI_DRV_g_vSendSpriteToClip)(aProj,
                                   aProj[4].xOoZ,
                                   GLI_BIG_GLOBALS);
    GLI_BIG_GLOBALS->xWaterPlaneDistance = 0;

    memcpy(GLI_BIG_GLOBALS->GLI_TurnedScaledDisplecedPoint, a5_stSaved, sizeof(a5_stSaved));
    GLI_BIG_GLOBALS->lHierachDrawMask = lSavedDrawMode;

    g_bTakeCareOfAnimationCoordination = 0;
    g_bOneShotAnim = 0;
    return g_bHasTextureAnimationFinished;
}
#include "SCT/Sector.h"
#include "HIE/HieSpObj.h"
#include "GLI/Specif/PC_UDraw.h"

/* 0x00429F70 */
unsigned char __cdecl fn_bDisplaySky(void *hCamSector, void *hCamera, void *p_stVpt)
{
    struct GLD_tdstViewportAttributes_ *p_stVptAttr;
    SECT_tdxHandleOfSectorObject hSectorObject;
    MTH3D_tdstVector a3_stVector[3];
    GLI_tdstAligned2DVector a4_st2DVertex[4];
    GLI_tdst2DUVValues a4_stUV[4];
    float          dfAlpha;
    unsigned long  ulSavedMode;

    p_stVptAttr = (struct GLD_tdstViewportAttributes_ *)p_stVpt;

    hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)hCamSector);
    if (hSectorObject->pSkyVisualMaterial == NULL) {
        return 0;
    }

    POS_fn_vGetTransformMatrix(
        HIE_fn_hGetSuperObjectGlobalMatrix((HIE_tdstSuperObject *)hCamera),
        &a3_stVector[0], &a3_stVector[1], &a3_stVector[2]);

    if (MTH3D_M_xGetZofVector(&a3_stVector[0]) > 0.9f) {
        dfAlpha = 0.0f;
    } else {
        dfAlpha = (float)-(atan2(MTH3D_M_xGetYofVector(&a3_stVector[0]),
                                 MTH3D_M_xGetXofVector(&a3_stVector[0])) * 0.3183098861837907);
    }

    a4_st2DVertex[0].xX = (float)p_stVptAttr->dwClipLeftInPix;
    a4_st2DVertex[0].xY = (float)p_stVptAttr->dwClipTopInPix;
    a4_st2DVertex[1].xX = (float)p_stVptAttr->dwClipRightInPix;
    a4_st2DVertex[1].xY = (float)p_stVptAttr->dwClipTopInPix;
    a4_st2DVertex[2].xX = (float)p_stVptAttr->dwClipRightInPix;
    a4_st2DVertex[2].xY = (float)p_stVptAttr->dwClipBottomInPix;
    a4_st2DVertex[3].xX = (float)p_stVptAttr->dwClipLeftInPix;
    a4_st2DVertex[3].xY = (float)p_stVptAttr->dwClipBottomInPix;

    a4_stUV[0].xU = dfAlpha;
    a4_stUV[0].xV = MTH3D_M_xGetZofVector(&a3_stVector[2]);
    a4_stUV[1].xU = dfAlpha + 1.0f;
    a4_stUV[1].xV = MTH3D_M_xGetZofVector(&a3_stVector[2]);
    a4_stUV[2].xU = dfAlpha + 1.0f;
    a4_stUV[2].xV = MTH3D_M_xGetZofVector(&a3_stVector[2]) + 1.0f;
    a4_stUV[3].xU = dfAlpha;
    a4_stUV[3].xV = MTH3D_M_xGetZofVector(&a3_stVector[2]) + 1.0f;

    GLI_vSetGlobalAlpha(255.0f);

    GLI_BIG_GLOBALS->hCurrentMaterial = hSectorObject->pSkyVisualMaterial;
    GLI_BIG_GLOBALS->hCurrentMaterial->xMaterialType = (GLI_C_lAllIsEnable - GLI_C_lIsTestingBackface);
    GLI_BIG_GLOBALS->lHierachDrawMask = (GLI_C_lAllIsEnable - GLI_C_lIsTestingBackface);
    GLI_BIG_GLOBALS->lCurrentDrawMask = (GLI_C_lAllIsEnable - GLI_C_lIsTestingBackface);
    ulSavedMode = (unsigned long)GLI_BIG_GLOBALS->xFogIsOn;
    GLI_BIG_GLOBALS->xFogIsOn = 2;
    GLI_BIG_GLOBALS->ulSpecularColorForSprite =
        (unsigned long)hSectorObject->FogIntensity << 24;

    GLI_vDoMaterialSelection(GLI_BIG_GLOBALS);

    GLI_BIG_GLOBALS->ulColorInitForSprite =
        (GLI_BIG_GLOBALS->ulColorInitForSprite & 0xffffffUL)
        | ((unsigned long)hSectorObject->FogIntensity << 24);

#ifdef RAYMAN2_MODERN
    SCT_fn_vSetSceneSky(a4_stUV[0].xU, a4_stUV[0].xV, (float)hSectorObject->FogIntensity / 255.0f, GLI_BIG_GLOBALS);
#endif /* RAYMAN2_MODERN */
    GLI_DRV_g_vSetClipWindow(
        (float)p_stVptAttr->dwClipLeftInPix,
        (float)p_stVptAttr->dwClipRightInPix,
        (float)p_stVptAttr->dwClipTopInPix,
        (float)p_stVptAttr->dwClipBottomInPix,
        GLI_BIG_GLOBALS);

    GLI_DRV_g_vSendSpriteToClipWithUV(
        a4_st2DVertex,
        (MTH_tdxReal *)a4_stUV,
        0.00006103515625f,
        (struct GLI_tdstInternalGlobalValuesFor3dEngine_ *)GLI_BIG_GLOBALS);

    GLI_BIG_GLOBALS->xFogIsOn = ulSavedMode;
    return 1;
}

void GLI_vDisplayWorldTriangle(GLD_tdstViewportAttributes *_p_stViewport,
                               float c[3][3],
                               float uvs[3][2],
                               void *pVisualMaterial)
{
    GLI_tdstCamera *p_stCam;
    long lSavedDrawMode;
    MTH3D_tdstVector aSrc[3];
    GLI_tdstAligned3DVector aCam[3];
    GLI_tdstAligned2DVector aProj[3];
    GLI_tdst2DUVValues aUv[3];

    p_stCam = ((GLI_tdstSpecificAttributesFor3D *)_p_stViewport->p_vSpecificToXD)->p_stCam;

    MTH3D_M_vSetVectorElements(&aSrc[0], c[0][0], c[0][1], c[0][2]);
    MTH3D_M_vSetVectorElements(&aSrc[1], c[1][0], c[1][1], c[1][2]);
    MTH3D_M_vSetVectorElements(&aSrc[2], c[2][0], c[2][1], c[2][2]);
    aUv[0].xU = uvs[0][0];
    aUv[0].xV = uvs[0][1];
    aUv[1].xU = uvs[1][0];
    aUv[1].xV = uvs[1][1];
    aUv[2].xU = uvs[2][0];
    aUv[2].xV = uvs[2][1];

    GLI_xSerialLinearOp(3, aSrc, aCam, &p_stCam->stMatrix);
    GLI_xSerialProjection(p_stCam, 3, aCam, aProj);

    GLI_BIG_GLOBALS->hCurrentMaterial = (struct GLI_tdstMaterial_ *)pVisualMaterial;

    lSavedDrawMode = GLI_BIG_GLOBALS->lHierachDrawMask;
    GLI_BIG_GLOBALS->lHierachDrawMask = lSavedDrawMode & ~(GLI_C_lIsTestingBackface | GLI_C_lIsNotGrided);
    GLI_BIG_GLOBALS->lCurrentDrawMask = GLI_BIG_GLOBALS->lHierachDrawMask;

    GLI_vDoMaterialSelection(GLI_BIG_GLOBALS);
    GLI_DRV_g_vSendSingleTrianglesToClip(aProj,
                                         aUv,
                                         GLI_BIG_GLOBALS);

    GLI_BIG_GLOBALS->lHierachDrawMask = lSavedDrawMode;
}
