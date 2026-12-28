#include "GLI/Camera.h"
#include "GLI/Vpt3D.h"
#include "GLI/VisuSet.h"
#include "PO/POStruc.h"
#include "GLI/Cache.h"
#include "GLI/Object.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/matstack.h"
#include "GLI/watrplan.h"
#include "GLI/Material.h"
#include "GLI/mater_st.h"
#include "GLI/Texture.h"
#include "GLI/Proj.h"
#include "GLI/Specif/PC_Proj.h"
#include "POS.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH_fopt.h"
#include "GLD/GLD_Pub.h"
#include "SCT/Sector.h"
#include "GLI/GLI_BigGlobals.h"
#include "GEO.h"
#include "GLI/light_st.h"
#ifdef RAYMAN2_WIDE_LEVELS
#include "GLI/GLI_hwdrv.h"
#endif /* RAYMAN2_WIDE_LEVELS */
#include "GLI/GLI_ratio.h"
#include "SCT/SctScene.h"

#include "GLI.h"
#include "GEO/GeoObj.h"

#include "GLI/light.h"
#include "GLI/Specif/PC_VertexColours.h"
#include "GLI/sprite.h"
void __cdecl GLI_PC_fn_vDrawSpriteQuadsOfElement(
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals, short sIndex);
void __cdecl GLI_PC_fn_vSendTriangleElement(
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals, short sIndex);

#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/Init_Gli.h"

/* 0x4A72B0 */
ISI_tdstColor *GLI_PC_g_p_stListOfRLI = NULL;

struct GLI_tdstMaterial_ *gs_hDefaultMaterial;

void __cdecl GLI_ComputeClippingMask(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stG); /* 0x0042A720 */

#include "SPO.h"
#include "SPO/HieDrw.h"

#define GLI_SPRITE_MATERIAL_MASK   (GLI_C_lAllIsEnable - GLI_C_lIsTestingBackface - GLI_C_lIsNotGrided)

#include "GLI/u_Draw.h"
#include "GLI/Specif/PC_Object.h"

void __cdecl GLI_vSetGlobalAlpha(MTH_tdxReal xAlpha)
{
    GLI_BIG_GLOBALS->xGlobalAlpha = xAlpha * (1.0f / 255.0f);
    if (GLI_BIG_GLOBALS->xGlobalAlpha > 1.0f) {
        GLI_BIG_GLOBALS->xGlobalAlpha = 1.0f;
    }
    if (GLI_BIG_GLOBALS->xGlobalAlpha < 0.0f) {
        GLI_BIG_GLOBALS->xGlobalAlpha = 0.0f;
    }
}

MTH_tdxReal GLI_vGetGlobalAlpha(void)
{
    return GLI_BIG_GLOBALS->xGlobalAlpha * 255.0f;
}

void __cdecl fn_vComputeChromeEffect(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    MTH3D_tdstVector   *p_stNormal;
    MTH3D_tdstVector   *p_stLastNormal;
    GLI_tdst2DUVValues *p_stUV;

    p_stLastNormal = p_stGlobals->p_stObj->d_stListOfPointsNormals + p_stGlobals->p_stObj->xNbPoints;
    p_stUV = p_stGlobals->GLI_aDEF_stEnvUV;
    for (p_stNormal = p_stGlobals->p_stObj->d_stListOfPointsNormals; p_stNormal < p_stLastNormal; p_stNormal++, p_stUV++)
    {
        p_stUV->xU = (MTH_M_xAdd(MTH_M_xAdd(
                          MTH_M_xMul(p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix.stRotationMatrixPriv.stCol_0.xX, p_stNormal->xX),
                          MTH_M_xMul(p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix.stRotationMatrixPriv.stCol_1.xX, p_stNormal->xY)),
                          MTH_M_xMul(p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix.stRotationMatrixPriv.stCol_2.xX, p_stNormal->xZ)) + 1.0f) * 0.5f;
        p_stUV->xV = (1.0f - MTH_M_xAdd(MTH_M_xAdd(
                          MTH_M_xMul(p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix.stRotationMatrixPriv.stCol_0.xY, p_stNormal->xX),
                          MTH_M_xMul(p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix.stRotationMatrixPriv.stCol_1.xY, p_stNormal->xY)),
                          MTH_M_xMul(p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix.stRotationMatrixPriv.stCol_2.xY, p_stNormal->xZ))) * 0.5f;
    }
}
void __cdecl GLI_vDoMaterialSelection(
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    struct GLI_tdstTexture_   *p_stTexture;
    unsigned long              ulColor;
    unsigned long              ulFlatMode;
    unsigned long              ulBits;
    float                      xVar11;
    float                      xTmp;
    long                       lR;
    long                       lG;
    long                       lB;

    if (((p_stGlobals->lHierachDrawMask & GLI_C_lIsNotForceDefaultMaterial) == 0) || (p_stGlobals->hCurrentMaterial == 0))
    {
        p_stGlobals->hCurrentMaterial = gs_hDefaultMaterial;
    }
    p_stGlobals->lCurrentDrawMask = p_stGlobals->lHierachDrawMask & (long)p_stGlobals->hCurrentMaterial->xMaterialType;
    GLI_xRefreshAnimatedTexture(p_stGlobals->hCurrentMaterial);
    p_stGlobals->p_stCurrentTexture = p_stGlobals->hCurrentMaterial->p_stTexture;
    GLI_DRV_g_vDoOpaqueTextureSelection(p_stGlobals);
    if ((p_stGlobals->lCurrentDrawMask & GLI_C_lIsNotChromed) == 0)
    {
        fn_vComputeChromeEffect(p_stGlobals);
    }

    ulFlatMode = p_stGlobals->lCurrentDrawMask & 8;
    if (ulFlatMode != 0)
    {
        xVar11 = 1.0f;
        ulColor = 0xffffffff;
    }
    else if (p_stGlobals->xGlobalAlpha == 1.0)
    {
        xVar11 = 0.5f;
        ulColor = 0xffffffff;
    }
    else
    {
        xTmp = p_stGlobals->xGlobalAlpha - (-49152.0f);
        ulBits = MTH_M_ulInterpretFloatAsLong(xTmp);
        /* FIX(BUGS.md#57): from 0.998 on it is rounded to 256, no longer a byte */
        if (ulBits & 0x100)
            ulBits = 0xff;
        lR = (long)(p_stGlobals->hCurrentMaterial->stAmbient.xR * 255.0f);
        lG = (long)(p_stGlobals->hCurrentMaterial->stAmbient.xG * 255.0f);
        lB = (long)(p_stGlobals->hCurrentMaterial->stAmbient.xB * 255.0f);
        ulColor = (((ulBits << 8) | ((unsigned long)lR & 0xff)) << 8 | ((unsigned long)lG & 0xff)) << 8
                | ((unsigned long)lB & 0xff);
        xVar11 = p_stGlobals->xGlobalAlpha * 0.5f;
    }

    p_stTexture = p_stGlobals->p_stCurrentTexture;
    if (p_stTexture != 0 && (p_stTexture->ulTextureCaps & GLI_C_lAAATexture) != 0)
    {
        lG = (long)(p_stGlobals->hCurrentMaterial->stAmbient.xG * 255.0f);
        lR = (long)(p_stGlobals->hCurrentMaterial->stAmbient.xR * 255.0f);
        lB = (long)(p_stGlobals->hCurrentMaterial->stAmbient.xB * 255.0f);
        ulColor = ((((unsigned long)lG & 0xff) | (((unsigned long)lR & 0xff) << 8)) << 8)
                | (ulColor & 0xff000000)
                | ((unsigned long)lB & 0xff);
    }

    p_stGlobals->ulColorInitForSprite = ulColor;
    p_stGlobals->GLI_stColorsAdd = p_stGlobals->hCurrentMaterial->stAmbient;
    p_stGlobals->GLI_stColorsMul = p_stGlobals->hCurrentMaterial->stDiffuse;
    p_stGlobals->GLI_stColorsAdd.xR = p_stGlobals->GLI_aDEF_stColorsRLIA.xR * p_stGlobals->GLI_stColorsMul.xR
                                    + p_stGlobals->GLI_stColorsAdd.xR;
    p_stGlobals->GLI_stColorsAdd.xG = p_stGlobals->GLI_aDEF_stColorsRLIA.xG * p_stGlobals->GLI_stColorsMul.xG
                                    + p_stGlobals->GLI_stColorsAdd.xG;
    p_stGlobals->GLI_stColorsAdd.xB = p_stGlobals->GLI_aDEF_stColorsRLIA.xB * p_stGlobals->GLI_stColorsMul.xB
                                    + p_stGlobals->GLI_stColorsAdd.xB;
    p_stGlobals->GLI_stColorsAdd.xA = p_stGlobals->GLI_aDEF_stColorsRLIA.xA * p_stGlobals->GLI_stColorsMul.xA
                                    + p_stGlobals->GLI_stColorsAdd.xA;

    if (ulFlatMode != 0)
    {
        p_stGlobals->GLI_stColorsMul.xA = 0.0f;
        p_stGlobals->GLI_stColorsAdd.xA = 1.0f;
    }
    else if ((p_stGlobals->lCurrentDrawMask & GLI_C_lIsNotLightAlphaSensitive) != 0)
    {
        p_stGlobals->GLI_stColorsAdd.xA = xVar11;
        p_stGlobals->GLI_stColorsMul.xA = 0.0f;
    }

    p_stTexture = p_stGlobals->p_stCurrentTexture;
    if (p_stTexture != (struct GLI_tdstTexture_ *)1 && p_stTexture != 0
        && (p_stTexture->ulTextureCaps & GLI_C_lAddTransparencyTexture) != 0
        && (p_stGlobals->lCurrentDrawMask & GLI_C_lIsNotLightAlphaSensitive) != 0)
    {
        p_stGlobals->GLI_stColorsAdd.xR = xVar11;
        p_stGlobals->GLI_stColorsMul.xR = 0.0f;
        p_stGlobals->GLI_stColorsAdd.xG = xVar11;
        p_stGlobals->GLI_stColorsMul.xG = 0.0f;
        p_stGlobals->GLI_stColorsAdd.xB = xVar11;
        p_stGlobals->GLI_stColorsMul.xB = 0.0f;
        p_stGlobals->GLI_stColorsAdd.xA = xVar11;
        p_stGlobals->GLI_stColorsMul.xA = 0.0f;
    }

    p_stGlobals->GLI_stColorsAdd.xR = (GLI_g_xBrightness - 0.5f) + p_stGlobals->GLI_stColorsAdd.xR;
    p_stGlobals->GLI_stColorsAdd.xG = (GLI_g_xBrightness - 0.5f) + p_stGlobals->GLI_stColorsAdd.xG;
    p_stGlobals->GLI_stColorsAdd.xB = (GLI_g_xBrightness - 0.5f) + p_stGlobals->GLI_stColorsAdd.xB;
    p_stGlobals->GLI_stColorsMul.xR = (GLI_g_xBrightness - 0.5f) + p_stGlobals->GLI_stColorsMul.xR;
    p_stGlobals->GLI_stColorsMul.xG = (GLI_g_xBrightness - 0.5f) + p_stGlobals->GLI_stColorsMul.xG;
    p_stGlobals->GLI_stColorsMul.xB = (GLI_g_xBrightness - 0.5f) + p_stGlobals->GLI_stColorsMul.xB;
}

void __cdecl GLI_ComputeClippingMask(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stG)
{
    MTH3D_tdstVector  stCentre;

    POS_fn_vMulMatrixVertex(&p_stG->stCenterOfCurrentBoundingSphere, p_stG->gs_st_CurrentMatrix,
                            &p_stG->p_stObj->xBoudingSphereCenter);
    p_stG->stRadiusOfCurrentBoundingSphere =
        p_stG->p_stObj->xBoudingSphereRadius * POS_fn_xGetMaxScale(p_stG->gs_st_CurrentMatrix);
    p_stG->lClippingModeMask = 0;
    if (p_stG->stRadiusOfCurrentBoundingSphere == 0.0f)
    {
        p_stG->lClippingModeMask = 0x10f;
        return;
    }
    POS_fn_vMulMatrixVertex(&stCentre, &p_stG->gs_st_CurrentMatrixMultiplyedWithCameraMatrix,
                            &p_stG->p_stObj->xBoudingSphereCenter);
    if (MTH_M_xSub(stCentre.xZ, p_stG->stRadiusOfCurrentBoundingSphere) <= GLI_BIG_GLOBALS->p_stCurrentCamera->xNear)
        p_stG->lClippingModeMask |= 0x100;
    if (MTH3D_M_xDotProductVector(&p_stG->p_stCurrentCamera->stNormPlaneLeft, &stCentre)
        >= p_stG->p_stCurrentCamera->xDistPlaneLeft - p_stG->stRadiusOfCurrentBoundingSphere)
        p_stG->lClippingModeMask |= 2;
    if (MTH3D_M_xDotProductVector(&p_stG->p_stCurrentCamera->stNormPlaneRight, &stCentre)
        >= GLI_BIG_GLOBALS->p_stCurrentCamera->xDistPlaneRight - p_stG->stRadiusOfCurrentBoundingSphere)
        p_stG->lClippingModeMask |= 1;
    if (MTH3D_M_xDotProductVector(&p_stG->p_stCurrentCamera->stNormPlaneUp, &stCentre)
        >= GLI_BIG_GLOBALS->p_stCurrentCamera->xDistPlaneUp - p_stG->stRadiusOfCurrentBoundingSphere)
        p_stG->lClippingModeMask |= 4;
    if (MTH3D_M_xDotProductVector(&p_stG->p_stCurrentCamera->stNormPlaneDown, &stCentre)
        >= p_stG->p_stCurrentCamera->xDistPlaneDown - p_stG->stRadiusOfCurrentBoundingSphere)
        p_stG->lClippingModeMask |= 8;
}

/* 0x0042A8C0 */
void __cdecl GLI_xSendObjectToViewport(
    GLD_tdstViewportAttributes        *p_stVpt,
    GEO_tdstGeometricObject   *p_stObj,
    GLI_tdstLight             *p_stLight,
    long                               lDrawModeMask)
{
    struct GLI_tdstLight_ stAmbientLight;
    float         xSavedAlpha;

    stAmbientLight.lTypeOfLight = GLI_C_lAmbientLight;
    stAmbientLight.b_lOnOff = 1;
    stAmbientLight.bValid = 1;
    stAmbientLight.stColor.xR = MTH_C_ZERO;
    stAmbientLight.stColor.xG = MTH_C_ZERO;
    stAmbientLight.stColor.xB = MTH_M_xConstFloatToReal(0.02f);

    xSavedAlpha = GLI_vGetGlobalAlpha();
    GLI_vSetGlobalAlpha(255.0f);
    GLI_vClearListOfLightInViewport(p_stVpt);
    GLI_vAddLightToViewport(p_stVpt, p_stLight);
    GLI_vAddLightToViewport(p_stVpt, &stAmbientLight);
    GLI_xSendObjectToViewportWithLights(p_stVpt, p_stObj, lDrawModeMask);
    GLI_vSetGlobalAlpha(xSavedAlpha);
    GLI_vClearListOfLightInViewport(p_stVpt);
}

/* 0x0042a980 */
void GLI_xSetRLIForNextObjectToDraw ( ISI_tdstColor *p_ListOfRLI,GEO_tdstGeometricObject *p_stObj)
{
    GLI_PC_g_p_stListOfRLI = p_ListOfRLI;
}

void __cdecl GLI_xSendObjectElement(
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{

    struct GEO_tdstGeometricObject_ *p_stSub = p_stGlobals->p_stObj;

    short sIndex = 0;

    /* 0x0042A990 */
    if (p_stSub->xNbElements <= sIndex) {
        return;
    }

    do {
        ACP_tdxIndex *p_aTypes = p_stSub->d_xListOfElementsTypes;

        int    iType    = p_aTypes[sIndex];

        if (iType == 1) {
            GLI_PC_fn_vSendTriangleElement(p_stGlobals, sIndex);
        } else if (iType == 3) {
            GLI_PC_fn_vDrawSpriteQuadsOfElement(p_stGlobals, sIndex);
        }

        p_stSub = p_stGlobals->p_stObj;
        sIndex++;

    } while (sIndex < p_stSub->xNbElements);
}

/* 0x0042A9E0 */
void __cdecl GLI_PC_fn_vDrawSpriteQuadsOfElement(
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals,
    short                                          sIndex)
{
    GEO_tdstElementSprite *p_stElem;
    int            iEntry;

    p_stElem = (GEO_tdstElementSprite *)((void **)p_stGlobals->p_stObj->d_stListOfElements)[sIndex];
    for (iEntry = 0; iEntry < p_stElem->xNbSprites; iEntry++)
        GLI_vDrawIndexedSprite(p_stGlobals->p_stVpt,
                                  p_stGlobals->p_stObj,
                                  &p_stElem->d_stListOfSprites[iEntry],
                                  p_stGlobals);
}

/* 0x0042AA30 */
void __cdecl GLI_PC_fn_vSendTriangleElement(
    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals,
    short                                          sIndex)
{
    struct GEO_tdstGeometricObject_ *p_stSub;
    GEO_tdstElementIndexedTriangles *p_stElem;

    p_stSub = p_stGlobals->p_stObj;
    GEO_vGetMaterialOfIndexedTriangles(p_stSub, sIndex, &p_stGlobals->hCurrentMaterial);
    GLI_vDoMaterialSelection(p_stGlobals);
#ifdef RAYMAN2_MODERN
    if (SCT_g_lSceneView != SCT_C_lSceneViewNone)
        SCT_fn_vSceneElementSent(p_stGlobals, sIndex, NULL);
#endif /* RAYMAN2_MODERN */

    p_stSub  = p_stGlobals->p_stObj;
    p_stElem = (GEO_tdstElementIndexedTriangles *)((void **)p_stSub->d_stListOfElements)[sIndex];
    if (p_stGlobals->lCurrentDrawMask & GLI_C_lIsNotLightAlphaSensitive) {
        if (p_stElem->d_stListOfIndexUsedByThisElement != 0) {
            GLI_vSerialComputeVertexColorIndexedNoAlpha(p_stGlobals,
                                            p_stElem->xNumberOfIndexsUsed,
                                            p_stElem->d_stListOfIndexUsedByThisElement);
        } else {
            /* 0x0042AA30 */
            GLI_vSerialComputeVertexColor2NoAlpha(p_stGlobals,
                                            p_stSub->xNbPoints);
        }
    } else {
        if (p_stElem->d_stListOfIndexUsedByThisElement != 0) {
            GLI_vSerialComputeVertexColorIndexedAlpha(p_stGlobals,
                                               p_stElem->xNumberOfIndexsUsed,
                                               p_stElem->d_stListOfIndexUsedByThisElement);
        } else {
            /* 0x0042AA30 */
            GLI_vSerialComputeVertexColor2Alpha(p_stGlobals,
                                               p_stSub->xNbPoints);
        }
    }
#ifdef RAYMAN2_WIDE_LEVELS
    /* the hardware branch: the element's GPU twin, when the driver draws it */
    if (GLI_fn_bHwSendElement(p_stGlobals, sIndex)) {
        return;
    }
#endif /* RAYMAN2_WIDE_LEVELS */

    GLI_DRV_g_xSendElementTIToClip_TRIANGLES(
        ((void **)p_stGlobals->p_stObj->d_stListOfElements)[sIndex],
        p_stGlobals);
}

extern MTH3D_tdstVector stSinEffectAmp;    /* 0x5040D0 */

extern struct GLI_tdstLight_ *gs_aDEF_p_CurrentListOfLight[C_lMaxLightInViewport];

extern long gs_CurrentNumberOfLightInViewport;   /* 0x00503D4C */

/* 0x0042AAE0 */
void __cdecl GLI_xSendObjectToViewportWithLights(
    GLD_tdstViewportAttributes        *p_stVpt,
    GEO_tdstGeometricObject           *p_stObj,
    long                               lDrawModeMask)
{
    GEO_tdstGeometricObject          *p_stGeo;
    GLI_tdstSpecificAttributesFor3D  *p_stSpecific;
    POS_tdstCompletePosition          stSavedMatrix = { 0 };
    MTH_tdxReal                       xSavedRadius;
    float                            *p_xColor, *p_xEndColor;
    GLI_tdstAligned2DVector          *p_stPoint, *p_stEndPoint;
#ifdef RAYMAN2_WIDE_LEVELS
    ISI_tdstColor                    *p_stHwRLI;
#endif /* RAYMAN2_WIDE_LEVELS */

    p_stGeo = (GEO_tdstGeometricObject *)p_stObj;
    if ((short)p_stGeo->xNbPoints > 2500)
        return;

    p_stSpecific = (GLI_tdstSpecificAttributesFor3D *)p_stVpt->p_vSpecificToXD;
    lDrawModeMask |= GLI_C_lNotHideWhatIsUnderWater;
    GLI_BIG_GLOBALS->p_stVpt = (struct GLD_tdstViewportAttributes_ *)p_stVpt;
    GLI_BIG_GLOBALS->lHierachDrawMask = lDrawModeMask;
    GLI_BIG_GLOBALS->lClippingModeMask = 0;
    GLI_BIG_GLOBALS->p_stObj = p_stGeo;
    GLI_BIG_GLOBALS->gs_st_CurrentMatrix = (POS_tdstCompletePosition *)g_p_stCurrentMatrix;
    GLI_BIG_GLOBALS->gs_st_CameraMatrix = &p_stSpecific->p_stCam->stMatrix;
    GLI_BIG_GLOBALS->p_stCurrentCamera = p_stSpecific->p_stCam;
    GLI_DRV_g_vSetZClip(GLI_BIG_GLOBALS->p_stCurrentCamera->xNear, GLI_BIG_GLOBALS);
    GLI_DRV_g_vSetClipWindow((float)p_stVpt->dwClipLeftInPix, (float)p_stVpt->dwClipRightInPix,
                                  (float)p_stVpt->dwClipTopInPix, (float)p_stVpt->dwClipBottomInPix,
                                  GLI_BIG_GLOBALS);

    if (GEO_bIsLookAt(p_stGeo))
    {
        stSavedMatrix = *g_p_stCurrentMatrix;
        /* FIX(BUGS.md#52): between two steps it stands where it is drawn, not where the step put it */
        if (HIE_fn_p_stGetStepCameraMatrix() != NULL)
            *g_p_stCurrentMatrix = *HIE_fn_p_stGetDrawnMatrix();
        GEO_vTurnLookAt(p_stGeo, p_stVpt, g_p_stCurrentMatrix);
        POS_fn_vMulMatrixMatrix(&GLI_BIG_GLOBALS->gs_st_CurrentMatrixMultiplyedWithCameraMatrix,
                                &p_stSpecific->p_stCam->stMatrix,
                                GLI_BIG_GLOBALS->gs_st_CurrentMatrix);
    }
    else
        GLI_BIG_GLOBALS->gs_st_CurrentMatrixMultiplyedWithCameraMatrix = *g_p_stCurrentInCamCoordsMatrix;

    if ((g_cSinusEffectState == 1 && !(lDrawModeMask & GLI_C_lHasNotSinusEffect))
        || (g_cSinusEffectState == 2 && (lDrawModeMask & GLI_C_lHasNotSinusEffect))
        || g_cSinusEffectState == 3)
    {

        xSavedRadius = GLI_BIG_GLOBALS->p_stObj->xBoudingSphereRadius;
        GLI_BIG_GLOBALS->p_stObj->xBoudingSphereRadius += (stSinEffectAmp.xX + stSinEffectAmp.xY + stSinEffectAmp.xZ) * 2.0f;
        GLI_ComputeClippingMask(GLI_BIG_GLOBALS);
        GLI_BIG_GLOBALS->p_stObj->xBoudingSphereRadius = xSavedRadius;
        if (GLI_BIG_GLOBALS->lClippingModeMask & 0x100)
            GLI_PC_fn_vTransformObjectVerticesSinusClipped(GLI_BIG_GLOBALS);
        else
            GLI_PC_fn_vTransformObjectVerticesSinus(GLI_BIG_GLOBALS);
    }
    else
    {
        GLI_ComputeClippingMask(GLI_BIG_GLOBALS);
        if (GLI_BIG_GLOBALS->lClippingModeMask & 0x100)
            GLI_xNewSerialLinearProjOpZClip(GLI_BIG_GLOBALS);
        else
            GLI_xNewSerialLinearProjOpNoZClip(GLI_BIG_GLOBALS);
    }

#ifdef RAYMAN2_WIDE_LEVELS
    /* the list this object is lit with: the copy below resets it */
    p_stHwRLI = (lDrawModeMask & GLI_C_lIsUseRLI) ? GLI_PC_g_p_stListOfRLI : NULL;
#endif /* RAYMAN2_WIDE_LEVELS */
    if (GLI_PC_g_p_stListOfRLI && (lDrawModeMask & GLI_C_lIsUseRLI))
    {
        GLI_vCopyRLI2ComputeBufferISI(GLI_BIG_GLOBALS, GLI_PC_g_p_stListOfRLI, 0, (short)GLI_BIG_GLOBALS->p_stObj->xNbPoints);
        if (!(lDrawModeMask & GLI_C_lIsNotSinusEffectOnRLI) || g_cSinusEffectState == 3)
            GLI_DoSinusEffetOnRLI(GLI_BIG_GLOBALS, 0, (short)GLI_BIG_GLOBALS->p_stObj->xNbPoints);
        GLI_PC_g_p_stListOfRLI = NULL;
    }
    else
    {
        p_xColor = (float *)GLI_BIG_GLOBALS->GLI_aDEF_stColorsRLID;
        p_xEndColor = p_xColor + (short)GLI_BIG_GLOBALS->p_stObj->xNbPoints * 4;
        for (; p_xColor < p_xEndColor; p_xColor++)
            *p_xColor = 0.0f;
    }
#ifdef RAYMAN2_WIDE_LEVELS
    GLI_fn_vHwSetObjectLighting(GLI_BIG_GLOBALS, p_stHwRLI,
        p_stHwRLI != NULL
        && ((lDrawModeMask & GLI_C_lIsNotSinusEffectOnRLI) == 0 || g_cSinusEffectState == 3));
#endif /* RAYMAN2_WIDE_LEVELS */

    GLI_vSendObjectToLights(gs_aDEF_p_CurrentListOfLight, GLI_BIG_GLOBALS->p_stObj,
                            GLI_BIG_GLOBALS->GLI_aDEF_stColorsRLID, GLI_BIG_GLOBALS->GLI_aDEF_stColorsRLIS,
                            &GLI_BIG_GLOBALS->GLI_aDEF_stColorsRLIA, gs_CurrentNumberOfLightInViewport,
                            GLI_BIG_GLOBALS);
    GLI_DRV_g_vComputeFogEffect(GLI_BIG_GLOBALS);

    if (!(GLI_BIG_GLOBALS->lHierachDrawMask & GLI_C_lNotForceZSorting))
    {
        p_stPoint = GLI_BIG_GLOBALS->GLI_ScreenPoint;
        p_stEndPoint = p_stPoint + (short)GLI_BIG_GLOBALS->p_stObj->xNbPoints;
        for (; p_stPoint < p_stEndPoint; p_stPoint++)
            p_stPoint->xOoZ += 0.0001f;
    }
    if (GLI_BIG_GLOBALS->lDisplayMenuIsDetected)
    {
        p_stPoint = GLI_BIG_GLOBALS->GLI_ScreenPoint;
        p_stEndPoint = p_stPoint + (short)GLI_BIG_GLOBALS->p_stObj->xNbPoints;
        for (; p_stPoint < p_stEndPoint; p_stPoint++)
            p_stPoint->xOoZ += 0.9f;
    }

    GLI_xSendObjectElement(GLI_BIG_GLOBALS);
    if (GEO_bIsLookAt(p_stGeo))
        *g_p_stCurrentMatrix = stSavedMatrix;
}

void GLI_xComputeLightForObject(GEO_tdstGeometricObject *p_stObj, GEO_tdstColor *Tab_stColor)
{
}

void GLI_vCreateObjectsReference()
{
}
