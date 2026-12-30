#include "GEO.h"
#include "GEO/Specif/PC_GeoBdVol.h"
#include "GEO/GeoObj.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"
#include "POS.h"
#include "SPO.h"
#include "MMG/CpaMmg.h"
#include "GEO/GeoMem.h"
#include "GEO/MMGGEO.h"
#include "GLD/GLD_Pub.h"
#include "GEO/Culling.h"
#include "GEO/GeoBdVol.h"
#include "GLI/Vpt3D.h"
#include "POS/PosProto.h"
#include "HDL/HDL.h"
#include "GEO/GeoSprit.h"
/* 0x004A71A4 */
GMT_tdxHandleToGameMaterial gs_hMaterial = NULL;

/* 0x0041B4E0 */
void __cdecl GEO_fn_vInitBoundingVolumeMaterial(void)
{
    gs_hMaterial = GMT_fn_hCreateGameMaterial();
}

/* 0x0041B4F0 */
void __cdecl GEO_fn_vAddObjectToBox(GEO_tdstGeometricObject *p_stObj, POS_tdstCompletePosition *p_stMatrix,
                                                     MTH3D_tdstVector *p_stMax, MTH3D_tdstVector *p_stMin)
{

    MTH3D_tdstVector      *p_stPoint;
    MTH3D_tdstVector       stVertex;
    long                   lIndex;
    long                   lElement;

    p_stPoint = p_stObj->d_stListOfPoints;
    for (lIndex = 0; lIndex < p_stObj->xNbPoints; lIndex++, p_stPoint++)
    {
        MTH3D_M_vMulMatrixVector(&stVertex, &p_stMatrix->stTransformMatrixPriv, p_stPoint);
        /* 0x41B588 */
        if (stVertex.xX < p_stMin->xX) p_stMin->xX = stVertex.xX;
        if (stVertex.xX > p_stMax->xX) p_stMax->xX = stVertex.xX;
        if (p_stMin->xY > stVertex.xY) p_stMin->xY = stVertex.xY;
        if (p_stMax->xY < stVertex.xY) p_stMax->xY = stVertex.xY;
        if (p_stMin->xZ > stVertex.xZ) p_stMin->xZ = stVertex.xZ;
        if (p_stMax->xZ < stVertex.xZ) p_stMax->xZ = stVertex.xZ;
    }

    for (lElement = 0; lElement < p_stObj->xNbElements; lElement++)
    {
        if (p_stObj->d_xListOfElementsTypes[lElement] == GEO_C_xElementSprites)
        {
            GEO_tdstElementSprite *p_stElementSprite;

            p_stElementSprite = (GEO_tdstElementSprite *)p_stObj->d_stListOfElements[lElement];
            for (lIndex = 0; lIndex < p_stElementSprite->xNbSprites; lIndex++)
            {

                MTH_tdxReal       xRadius;
                MTH2D_tdstVector *p_stSize;
                MTH3D_tdstVector  stCenter;

                p_stSize =p_stElementSprite->d_stListOfSprites[lIndex].hSprite->d_xSizeOfSprite;
                xRadius = MTH_M_xMul(MTH_M_xSqrt(MTH_M_xSqr(p_stSize->xX) + MTH_M_xSqr(p_stSize->xY)), MTH_C_Inv2);
                xRadius = MTH_M_xMul(POS_fn_xGetMaxScale(p_stMatrix), xRadius);
                MTH3D_M_vMulMatrixVector(&stCenter, &p_stMatrix->stTransformMatrixPriv,
                                         &p_stObj->d_stListOfPoints[p_stElementSprite->d_stListOfSprites[lIndex].xCenterPoint]);
                p_stMin->xX = MTH_M_xMin(p_stMin->xX, stCenter.xX - xRadius);
                p_stMin->xY = MTH_M_xMin(p_stMin->xY, stCenter.xY - xRadius);
                p_stMin->xZ = MTH_M_xMin(p_stMin->xZ, stCenter.xZ - xRadius);
                p_stMax->xX = MTH_M_xMax(p_stMax->xX, stCenter.xX + xRadius);
                p_stMax->xY = MTH_M_xMax(p_stMax->xY, stCenter.xY + xRadius);
                p_stMax->xZ = MTH_M_xMax(p_stMax->xZ, stCenter.xZ + xRadius);
            }
        }
    }
}

/* 0x0041b7c0 */
void GEO_fn_vComputeBoundingSphereOfTwoSpheres(
    MTH3D_tdstVector *p_stOutCenter, MTH_tdxReal *p_xOutRadius,
    MTH3D_tdstVector *p_stCenterA,   MTH_tdxReal  xRadiusA,
    MTH3D_tdstVector *p_stCenterB,   MTH_tdxReal  xRadiusB)
{
    MTH3D_tdstVector stDiff;
    MTH_tdxReal xDist, xT;

    MTH3D_M_vSubVector(&stDiff, p_stCenterA, p_stCenterB);
    xDist = MTH_M_xSqrt(MTH3D_M_xDotProductVector(&stDiff, &stDiff));

    if (xDist + xRadiusA <= xRadiusB) {
        MTH3D_M_vCopyVector(p_stOutCenter, p_stCenterB);
        *p_xOutRadius = xRadiusB;
        return;
    }
    if (xDist + xRadiusB < xRadiusA) {
        MTH3D_M_vCopyVector(p_stOutCenter, p_stCenterA);
        *p_xOutRadius = xRadiusA;
        return;
    }

    xT = (1.0f - (xRadiusA - xRadiusB) / xDist) * 0.5f;
    MTH3D_M_vLinearInterpolVector(p_stOutCenter, p_stCenterA, p_stCenterB, xT);
    *p_xOutRadius = (xRadiusA + xDist + xRadiusB) * 0.5f;
}

/* 0x0041b8f0 */
void GEO_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(
    MTH3D_tdstVector *p_stOutCenter, MTH_tdxReal *p_xOutRadius,
    MTH3D_tdstVector *p_stInCenter,  MTH_tdxReal  xInRadius,
    MTH3D_tdstVector *p_stPoint)
{
    MTH3D_tdstVector stDiff;
    MTH_tdxReal xDist, xT;

    MTH3D_M_vSubVector(&stDiff, p_stInCenter, p_stPoint);
    xDist = MTH_M_xSqrt(MTH3D_M_xDotProductVector(&stDiff, &stDiff));

    if (xDist <= xInRadius) {
        MTH3D_M_vCopyVector(p_stOutCenter, p_stInCenter);
        *p_xOutRadius = xInRadius;
        return;
    }

    xT = (1.0f - xInRadius / xDist) * 0.5f;
    MTH3D_M_vLinearInterpolVector(p_stOutCenter, p_stInCenter, p_stPoint, xT);
    *p_xOutRadius = (xDist + xInRadius) * 0.5f;
}

/* 0x0041b9e0 */
void GEO_fn_vComputeBoundingSphereOfSprite(GEO_tdstIndexedSprite *p_stSprite, MTH_tdxReal *p_xOutRadius)
{

    MTH_tdxReal xW = p_stSprite->stSize.xX * (p_stSprite->hSprite->d_xSizeOfSprite->xX + p_stSprite->hSprite->d_xDisplacementOfSprite->xX);
    MTH_tdxReal xH = p_stSprite->stSize.xY * (p_stSprite->hSprite->d_xSizeOfSprite->xY + p_stSprite->hSprite->d_xDisplacementOfSprite->xY);

    *p_xOutRadius = MTH_M_xSqrt(xW * xW + xH * xH);
}

void GEO_fn_vAddObjectToSphere(
    GEO_tdstGeometricObject *p_stObj,
    MTH3D_tdstVector        *p_stCenter,
    MTH_tdxReal             *p_xRadius)
{
    long              lPoint, lElement, lSub;
    MTH3D_tdstVector *p_stPoint;
    MTH3D_tdstVector  stElCenter;
    MTH_tdxReal       xElRadius;

    p_stPoint = p_stObj->d_stListOfPoints;
    for (lPoint = 0; lPoint < p_stObj->xNbPoints; lPoint++, p_stPoint++)
        GEO_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(p_stCenter, p_xRadius, p_stCenter, *p_xRadius, p_stPoint);

    for (lElement = 0; lElement < p_stObj->xNbElements; lElement++)
    {
        switch (p_stObj->d_xListOfElementsTypes[lElement])
        {
        case GEO_C_xElementSprites:
            {
                GEO_tdstElementSprite *p_stEl = (GEO_tdstElementSprite *)p_stObj->d_stListOfElements[lElement];
                for (lSub = 0; lSub < p_stEl->xNbSprites; lSub++)
                {
                    GEO_fn_vComputeBoundingSphereOfSprite(&p_stEl->d_stListOfSprites[lSub], &xElRadius);
                    stElCenter = p_stObj->d_stListOfPoints[p_stEl->d_stListOfSprites[lSub].xCenterPoint];
                    GEO_fn_vComputeBoundingSphereOfTwoSpheres(p_stCenter, p_xRadius, p_stCenter, *p_xRadius, &stElCenter, xElRadius);
                }
            }
            break;
        case GEO_C_xElementSpheres:
            {
                GEO_tdstElementSpheres *p_stEl = (GEO_tdstElementSpheres *)p_stObj->d_stListOfElements[lElement];
                for (lSub = 0; lSub < p_stEl->xNbSpheres; lSub++)
                {
                    stElCenter = p_stObj->d_stListOfPoints[p_stEl->d_stListOfSpheres[lSub].xCenterPoint];
                    xElRadius  = p_stEl->d_stListOfSpheres[lSub].xRadius;
                    GEO_fn_vComputeBoundingSphereOfTwoSpheres(p_stCenter, p_xRadius, p_stCenter, *p_xRadius, &stElCenter, xElRadius);
                }
            }
            break;
        }
    }
}
