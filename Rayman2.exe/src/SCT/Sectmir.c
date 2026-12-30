#include "SND/SND.h"
#include "GLI/light.h"
#include "SPO.h"
#include "HIE/HieSpObj.h"

extern void  __cdecl SECT_fn_vSendFogToViewport(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdxHandleToSuperObject _hSprObjSector);
#include "GLI.h"
#include "GLI/send.h"
#include "GLI/watrplan.h"
#include "GLI/GLD.h"
#include "GLI/Camera.h"
#include "GLI/Object.h"
#include "POS.h"
#include "AGO/AGO.h"
#include "SPO/HieMtStk.h"

void fn_vSendOneModuleToViewPort(GLD_tdxHandleToViewportAttributes _hVpt,HIE_tdxHandleToSuperObject   _hSprObj,long _lDrawMask);
#include "SPO/HieExt.h"
extern ACP_tdxBool	bViewingInMirror;

#include "GLD/GLD_Pub.h"
#include "SPO/HieDraw.h"
#include "GEO.h"
#include "SCT/Sector.h"
#include "SCT/Specif/PC_Sectmir.h"
#include "SCT/SectExt.h"
#include "MTH/MTH3D.h"
#include "PRF.h"

#define SCT_C_xNbMaxOfMirrorsInVisibleSectors 6

#include "GEO/GeoObj.h"
#include "GEO/Culling.h"
#include "SCT/SctScene.h"

/* 0x0044B410 */
void __cdecl SCT_fn_vGetSymMatrixOfCameraInMirror(POS_tdstCompletePosition *_p_stSourceMatrix,
                                            POS_tdstCompletePosition *_p_stMirrorMatrix,
                                            MTH3D_tdstVector         *_p_stReflectedPoint,
                                            MTH3D_tdstVector         *_p_stPlaneNormal,
                                            MTH3D_tdstVector         *_p_stPlanePoint)
{
    POS_tdstCompletePosition stInvSource;
    POS_tdstCompletePosition stReflection;
    POS_tdstCompletePosition stTmp;
    MTH3D_tdstVector         stReflected;
    MTH_tdxReal              t;
    MTH3D_tdstVector         stTrans;
    MTH3D_tdstMatrix         stSymmetry;
    MTH_tdxReal              xXX, xYY, xZZ, xXY, xXZ, xYZ;

    POS_fn_vSetIdentityMatrix(&stInvSource);
    POS_fn_vInvertMatrix(&stInvSource, _p_stSourceMatrix);
    POS_fn_vSetIdentityMatrix(&stReflection);

    /* 0x0044B48C */
    xXX = MTH_M_xSub(MTH_C_ONE, MTH_M_xMul(MTH_C_2, MTH_M_xMul(_p_stPlaneNormal->xX, _p_stPlaneNormal->xX)));
    xYY = MTH_M_xSub(MTH_C_ONE, MTH_M_xMul(MTH_C_2, MTH_M_xMul(_p_stPlaneNormal->xY, _p_stPlaneNormal->xY)));
    xZZ = MTH_M_xSub(MTH_C_ONE, MTH_M_xMul(MTH_C_2, MTH_M_xMul(_p_stPlaneNormal->xZ, _p_stPlaneNormal->xZ)));
    xXY = MTH_M_xMul(MTH_M_xMul(_p_stPlaneNormal->xX, _p_stPlaneNormal->xY), -2.0f);
    xXZ = MTH_M_xMul(MTH_M_xMul(_p_stPlaneNormal->xX, _p_stPlaneNormal->xZ), -2.0f);
    xYZ = MTH_M_xMul(MTH_M_xMul(_p_stPlaneNormal->xY, _p_stPlaneNormal->xZ), -2.0f);
    MTH3D_M_vSetVectorElements(&stSymmetry.stCol_0, xXX, xXY, xXZ);
    MTH3D_M_vSetVectorElements(&stSymmetry.stCol_1, xXY, xYY, xYZ);
    MTH3D_M_vSetVectorElements(&stSymmetry.stCol_2, xXZ, xYZ, xZZ);
    POS_fn_vSetRotationMatrix(&stReflection, &stSymmetry.stCol_0, &stSymmetry.stCol_1, &stSymmetry.stCol_2);

    POS_fn_vGetTranslationVector(&stInvSource, &stTrans);
    MTH3D_M_vSubVector(&stReflected, &stTrans, _p_stPlanePoint);
    t = MTH_M_xMul(MTH3D_M_xDotProductVector(&stReflected, _p_stPlaneNormal), -2.0f);
    MTH3D_M_vMulScalarVector(&stReflected, t, _p_stPlaneNormal);
    MTH3D_M_vAddVector(&stReflected, &stReflected, &stTrans);

    stTmp = stInvSource;
    POS_fn_vMulMatrixMatrix(&stInvSource, &stReflection, &stTmp);
    POS_fn_vSetTranslationVector(&stInvSource, &stReflected);
    MTH3D_M_vCopyVector(_p_stReflectedPoint, &stReflected);

    POS_fn_vSetIdentityMatrix(_p_stMirrorMatrix);
    POS_fn_vInvertMatrix(_p_stMirrorMatrix, &stInvSource);
}

/* 0x0044B610 */
void __cdecl SCT_fn_vFindAllMirrorsInVisibleSector(void *_hVpt, HIE_tdstSuperObject *_hSprObjSector,
                                                HIE_tdstSuperObject **_p_hHandleOfMirror,
                                                ACP_tdxHandleOfObject *_p_hHandleOfGeometricMirror,
                                                HIE_tdstSuperObject **_p_hSectorList,
                                                short *_p_shNbOfSectors)
{
    SECT_tdxHandleOfSectorObject                 hSectorObject;
    SECT_tdxHandleOfElementLstCharacter          hCharacter;
    SECT_tdxHandleOfElementLstGraphicInteraction hGraphicList;
    short wI;
    short wJ;
    short wIndex;
    short wOldNbOfSectors;

    *_p_shNbOfSectors = 0;
    hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);
    if (!(HIE_fn_lGetSuperObjectDrawMask(_hSprObjSector) & GLI_C_lHasNoMirror))
        HIE_fn_hFindAllMirrorsInHierarchy(_hVpt, _hSprObjSector, _p_hHandleOfMirror, _p_hHandleOfGeometricMirror, _p_shNbOfSectors, SCT_C_xNbMaxOfMirrorsInVisibleSectors);
    LST2_M_DynamicForEachElementOf(&(hSectorObject->stListOfCharacters), hCharacter, wI)
    {
        if (!(HIE_fn_lGetSuperObjectDrawMask(hCharacter->hPointerOfCharacter) & GLI_C_lHasNoMirror))
            HIE_fn_hFindAllMirrorsInHierarchy(_hVpt, hCharacter->hPointerOfCharacter, _p_hHandleOfMirror, _p_hHandleOfGeometricMirror, _p_shNbOfSectors, SCT_C_xNbMaxOfMirrorsInVisibleSectors);
    }
    for (wIndex = 0; wIndex < *_p_shNbOfSectors; wIndex++)
        _p_hSectorList[wIndex] = _hSprObjSector;

    SECT_M_ForEachGraphicNodeInGraphicInteractionList(_hSprObjSector, hGraphicList, wI)
    {
        wOldNbOfSectors = *_p_shNbOfSectors;
        if (!(HIE_fn_lGetSuperObjectDrawMask(SECT_GetSectorInGraphicList(hGraphicList)) & GLI_C_lHasNoMirror))
            HIE_fn_hFindAllMirrorsInHierarchy(_hVpt, SECT_GetSectorInGraphicList(hGraphicList), _p_hHandleOfMirror, _p_hHandleOfGeometricMirror, _p_shNbOfSectors, SCT_C_xNbMaxOfMirrorsInVisibleSectors);
        hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(SECT_GetSectorInGraphicList(hGraphicList));
        LST2_M_DynamicForEachElementOf(&(hSectorObject->stListOfCharacters), hCharacter, wJ)
        {
            if (!(HIE_fn_lGetSuperObjectDrawMask(hCharacter->hPointerOfCharacter) & GLI_C_lHasNoMirror))
                HIE_fn_hFindAllMirrorsInHierarchy(_hVpt, hCharacter->hPointerOfCharacter, _p_hHandleOfMirror, _p_hHandleOfGeometricMirror, _p_shNbOfSectors, SCT_C_xNbMaxOfMirrorsInVisibleSectors);
        }
        for (wIndex = wOldNbOfSectors; wIndex < *_p_shNbOfSectors; wIndex++)
            _p_hSectorList[wIndex] = SECT_GetSectorInGraphicList(hGraphicList);
    }
}

/* 0x0044B740 */
void SCT_fn_vSendSectorWhereIAmToViewportWithMirror(MTH3D_tdstVector *_p_stAbsolutePositionOfCamera,
                                                    GLD_tdhDevice _hDevice,
                                                    GLD_tdhViewport _hViewport,
                                                    struct GLD_tdstViewportAttributes_ *_p_stVpt,
                                                    HIE_tdxHandleToSuperObject _hSprObjSector,
                                                    long _lDrawMask)
{

    HIE_tdstSuperObject         *a_hMirror[SCT_C_xNbMaxOfMirrorsInVisibleSectors];
    HIE_tdstSuperObject         *a_hSector[SCT_C_xNbMaxOfMirrorsInVisibleSectors];
    short                        wNbOfMirrors;
    char                         a_cVisible[SCT_C_xNbMaxOfMirrorsInVisibleSectors];
    short                        wI;
    ACP_tdxHandleOfObject        a_hGeometricMirror[SCT_C_xNbMaxOfMirrorsInVisibleSectors];
    MTH3D_tdstVector             stNormal;
    MTH3D_tdstVector             stWorldPoint;
    POS_tdstCompletePosition    *a_hMirrorMatrix[SCT_C_xNbMaxOfMirrorsInVisibleSectors];
    MTH3D_tdstVector             stAxisX, stAxisY, stAxisZ;
    MTH3D_tdstVector             stReflectedCamera;
    POS_tdstCompletePosition     stMatrix;
    GLI_tdstCamera               stMirrorCamera;
    GLI_tdstCamera              *p_stCamera;
    unsigned long                ulClipLeft, ulClipRight, ulClipTop, ulClipBottom;
    unsigned long                ulMinLeft, ulMaxRight, ulMinTop, ulMaxBottom;
    GLD_tdstDeviceAttributes     stDeviceAttributes;
    MTH3D_tdstVector             stLocalPoint;
    SECT_tdxHandleOfSectorObject hSectorObject;

#ifdef RAYMAN2_MODERN
    SCT_fn_vBuildScene(_p_stVpt, _hSprObjSector, _lDrawMask);
    SCT_fn_vSetSceneView(SCT_C_lSceneViewMirror);
#endif /* RAYMAN2_MODERN */
    GEO_fn_vComputeCameraParametersForCulling(_p_stVpt, fn_xGetSectorZFar(_hSprObjSector));
    SCT_fn_vFindAllMirrorsInVisibleSector(_p_stVpt, _hSprObjSector, a_hMirror, a_hGeometricMirror, a_hSector, &wNbOfMirrors);

    if (GLI_cGlobalFogIsOn)
    {
        GLI_vSetFog2(GLI_xFogBlendNear, GLI_xFogNear, GLI_xFogBlendFar, GLI_xFogFar, GLI_xFogInfinite, &GLI_stFogColor);
        GLI_vFogOn();
    }

    if (wNbOfMirrors)
    {
        ulClipLeft = _p_stVpt->dwClipLeftInPix;
        ulClipRight = _p_stVpt->dwClipRightInPix;
        ulClipTop = _p_stVpt->dwClipTopInPix;
        ulClipBottom = _p_stVpt->dwClipBottomInPix;
        ulMinLeft = 65536;
        ulMaxRight = 0;
        ulMinTop = 65536;
        ulMaxBottom = 0;
        GLD_bGetDeviceAttributes(_hDevice, &stDeviceAttributes);

        for (wI = 0; wI < wNbOfMirrors; wI++)
        {
            a_cVisible[wI] = 1;

            a_hMirrorMatrix[wI] = HIE_fn_hGetSuperObjectGlobalMatrix(a_hMirror[wI]);
            GEO_vGetPointOfObject(a_hGeometricMirror[wI], &stLocalPoint, 0);
            POS_fn_vMulMatrixVertex(&stWorldPoint, a_hMirrorMatrix[wI], &stLocalPoint);
            GEO_vGetNormalOfGeometricObjectElement(a_hGeometricMirror[wI], 0, 0, &stLocalPoint);
            POS_fn_vGetRotationMatrix(a_hMirrorMatrix[wI], &stAxisX, &stAxisY, &stAxisZ);
            POS_fn_vSetIdentityMatrix(&stMatrix);
            POS_fn_vSetRotationMatrix(&stMatrix, &stAxisX, &stAxisY, &stAxisZ);
            POS_fn_vMulMatrixVector(&stNormal, &stMatrix, &stLocalPoint);

            MTH3D_M_vSubVector(&stAxisX, _p_stAbsolutePositionOfCamera, &stWorldPoint);
            if (MTH3D_M_xDotProductVector(&stAxisX, &stNormal) < MTH_C_ZERO)
                a_cVisible[wI] = 0;

            if (a_cVisible[wI])
            {
                GLI_xGetViewportCamera(_hDevice, _hViewport, &p_stCamera);
                GLI_vCopyCamera(&stMirrorCamera, p_stCamera);
                GLI_xGetCameraMatrix(&stMirrorCamera, &stMatrix);
                SCT_fn_vGetSymMatrixOfCameraInMirror(&stMatrix, &stMatrix, &stReflectedCamera, &stNormal, &stWorldPoint);
                GLI_xSetCameraMatrix(&stMirrorCamera, &stMatrix);
                GLI_xSetViewportCamera(_hDevice, _hViewport, &stMirrorCamera);
                if (!GLI_vAdjustCameraToMirror(a_hGeometricMirror[wI], a_hMirrorMatrix[wI], &stMatrix, &stMirrorCamera, _p_stVpt, _lDrawMask))
                    a_cVisible[wI] = 0;
                GLI_xAdjustCameraToViewport2(&stDeviceAttributes, _p_stVpt, &stMirrorCamera);
                GEO_fn_vComputeCameraParametersForCulling(_p_stVpt, fn_xGetSectorZFar(_hSprObjSector));

                if (a_cVisible[wI])
                {
                    hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(a_hSector[wI]);
                    if (a_hGeometricMirror[wI]->xNbElements != 1)
                        GLI_vSetWaterplaneOff();
                    else
                        GLI_vSetWaterplane(_p_stVpt, &stNormal, MTH3D_M_xDotProductVector(&stWorldPoint, &stNormal));

                    if (hSectorObject->xVirtual)
                        SCT_fn_vSendSectorWhereIAmToViewport(&stReflectedCamera, _p_stVpt, _hSprObjSector, _lDrawMask - GLI_C_lIsNotDrawingInMirror - GLI_C_lNotHideWhatIsUnderWater);
                    else
                        SCT_fn_vSendSectorWhereIAmToViewport(&stReflectedCamera, _p_stVpt, a_hSector[wI], _lDrawMask - GLI_C_lIsNotDrawingInMirror - GLI_C_lNotHideWhatIsUnderWater);

                    if (ulMinLeft > _p_stVpt->dwClipLeftInPix)
                        ulMinLeft = _p_stVpt->dwClipLeftInPix;
                    if (ulMinTop > _p_stVpt->dwClipTopInPix)
                        ulMinTop = _p_stVpt->dwClipTopInPix;
                    if (ulMaxRight < _p_stVpt->dwClipRightInPix)
                        ulMaxRight = _p_stVpt->dwClipRightInPix;
                    if (ulMaxBottom < _p_stVpt->dwClipBottomInPix)
                        ulMaxBottom = _p_stVpt->dwClipBottomInPix;
                    _p_stVpt->dwClipLeftInPix = ulClipLeft;
                    _p_stVpt->dwClipRightInPix = ulClipRight;
                    _p_stVpt->dwClipTopInPix = ulClipTop;
                    _p_stVpt->dwClipBottomInPix = ulClipBottom;

                    if (a_hGeometricMirror[wI]->xNbElements != 1)
                        GLI_vSetWaterplaneOn();
                    GLI_xSendListToViewport(_p_stVpt);
                    GLI_xClearViewingList();
                    GLI_xSetViewportCamera(_hDevice, _hViewport, p_stCamera);

                    bViewingInMirror = 1;
                    GLI_vWaterplaneDisable2DSinus();
                    HIE_fn_bInitCameraMatrixStack(_p_stVpt);
                    HIE_fn_vPushMatrix(a_hMirror[wI]);
                    HIE_fn_vPushOnCameraMatrixStack(a_hMirror[wI]);
                    SECT_fn_vSendDynamicLightsFromWhereIAmToViewport(_p_stVpt, a_hSector[wI]);
                    SECT_fn_vSendFogToViewport(_p_stVpt, a_hSector[wI]);
                    fn_vSendOneModuleToViewPort(_p_stVpt, a_hMirror[wI], _lDrawMask);
                    GLI_vClearListOfLightInViewport(_p_stVpt);
                    HIE_fn_vPopMatrix();
                    HIE_fn_vPopOnCameraMatrixStack();
                    bViewingInMirror = 0;
                }
            }
        }
    }

    GEO_fn_vComputeCameraParametersForCulling(_p_stVpt, fn_xGetSectorZFar(_hSprObjSector));
#ifdef RAYMAN2_MODERN
    SCT_fn_vSetSceneView(SCT_C_lSceneViewMain);
#endif /* RAYMAN2_MODERN */
    SCT_fn_vSendSectorWhereIAmToViewport(_p_stAbsolutePositionOfCamera, _p_stVpt, _hSprObjSector, _lDrawMask);
#ifdef RAYMAN2_MODERN
    SCT_fn_vSetSceneView(SCT_C_lSceneViewNone);
#endif /* RAYMAN2_MODERN */
    PRF_fn_vStartChrono(PRF_C_ulFctAGO, PRF_C_pvMisc);
    AGO_vProcessAllParts(_p_stVpt);
    PRF_fn_vStopChrono(PRF_C_ulFctAGO, PRF_C_pvMisc);
}
