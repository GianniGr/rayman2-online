#include "GLI.h"
#include <stddef.h>
#include "COL/CsEltEdg.h"
#include "COL/CsSphElt.h"
#include "COL/Inters.h"
#include "POS.h"
#include "GEO.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"

#define C_xTwoEpsilon         (MTH_M_xConstFloatToReal (0.002f))
#define C_xOneMinusTwoEpsilon (MTH_M_xConstFloatToReal (0.998f))

/* the retail code's precision: the expressions stay on the x87 stack (53 bits) and round at
 * their store (MTH/MTH_def.h; docs/DEVIATIONS.md 40) */
#define COL_M_xEdgeRatioLikeX87(p_stA, p_stEdge)                                            \
    ( (MTH_tdxReal)( ( (double)(p_stA)->xX * (p_stEdge)->xX + (double)(p_stA)->xY * (p_stEdge)->xY \
                     + (double)(p_stA)->xZ * (p_stEdge)->xZ )                                \
                   / ( (double)(p_stEdge)->xX * (p_stEdge)->xX + (double)(p_stEdge)->xY * (p_stEdge)->xY \
                     + (double)(p_stEdge)->xZ * (p_stEdge)->xZ ) ) )
#define COL_M_vEdgeHitLikeX87(p_stDest, xK, p_stEdge, p_stStart)                            \
    {   (p_stDest)->xX = (MTH_tdxReal)( (double)(xK) * (p_stEdge)->xX + (p_stStart)->xX );    \
        (p_stDest)->xY = (MTH_tdxReal)( (double)(xK) * (p_stEdge)->xY + (p_stStart)->xY );    \
        (p_stDest)->xZ = (MTH_tdxReal)( (double)(xK) * (p_stEdge)->xZ + (p_stStart)->xZ ); }

#ifdef ACP_PC_RETAIL_LAYOUT
#define COL_CT_ASSERT(tag, cond) typedef char tag[(cond) ? 1 : -1]
COL_CT_ASSERT(ee_off_vertex1, offsetof(COL_tdstGVForCollision, p_stVertex1)  == 0x298);
COL_CT_ASSERT(ee_off_vertex2, offsetof(COL_tdstGVForCollision, p_stVertex2)  == 0x29C);
COL_CT_ASSERT(ee_off_edgevec, offsetof(COL_tdstGVForCollision, stEdgeVector) == 0x2A0);
COL_CT_ASSERT(ee_off_staticscale, offsetof(COL_tdstGVForCollision, xStaticScale) == 0x1DC);
#endif

/* 0x0049AA20 */
void __cdecl
COL_fn_vCollideStaticSphereWithStaticEdge(COL_tdstGVForCollision *p_stGV,
                                          MTH3D_tdstVector       *p_stNormal)
{
    COL_fn_vUseEnlargeSphere(p_stGV);

    if (INT_fn_bDetectIntersectSegmentWithSphere(p_stGV->p_stVertex1, &p_stGV->stEdgeVector,
                                                 &p_stGV->stDinST0Point, p_stGV->xDynamicRadius))
    {
        MTH3D_tdstVector stMovementVector;

        MTH3D_M_vNegVector(&stMovementVector, &p_stGV->stDinST01Vector);

        COL_fn_vUseInitialSphere(p_stGV);

        if (INT_fn_bDetectIntersectSegmentWithSphere(p_stGV->p_stVertex1, &p_stGV->stEdgeVector,
                                                     &p_stGV->stDinST1Point, p_stGV->xDynamicRadius))
        {

            MTH3D_tdstVector stVertex1ToCenter;
            MTH_tdxReal      xDotProduct;
            MTH3D_tdstVector stTempHit;
            MTH3D_tdstVector stTempNormal;
            MTH3D_tdstVector stTempDistance;
            MTH3D_tdstVector stEndPosition;
            ACP_tdxIndex     xEdgeEntity;

            MTH3D_M_vSubVector(&stVertex1ToCenter, &p_stGV->stDinST0Point, p_stGV->p_stVertex1);
            /* the retail compiler divides the dot product by the square length on the x87 stack
             * (53 bits) and rounds once (MTH/MTH_def.h; docs/DEVIATIONS.md 40) */
            xDotProduct = COL_M_xEdgeRatioLikeX87(&stVertex1ToCenter, &p_stGV->stEdgeVector);

            if (MTH_M_bLess(xDotProduct, C_xTwoEpsilon))
                xDotProduct = C_xTwoEpsilon;
            else if (MTH_M_bGreater(xDotProduct, C_xOneMinusTwoEpsilon))
                xDotProduct = C_xOneMinusTwoEpsilon;

            COL_M_vEdgeHitLikeX87(&stTempHit, xDotProduct, &p_stGV->stEdgeVector, p_stGV->p_stVertex1);

            MTH3D_M_vSubVector(&stTempDistance, &p_stGV->stDinST0Point, &stTempHit);
            POS_fn_vMulMatrixVector(&stTempDistance, p_stGV->p_stStaticGeomObjMatrix, &stTempDistance);

            MTH3D_M_vMulMatrixVector(&stTempNormal, &p_stGV->p_stStaticGeomObjMatrix->stRotationMatrixPriv, p_stNormal);

            /* the retail compiler keeps the penetration depth on the x87 stack (53 bits) and
             * rounds each component of the push once (MTH/MTH_def.h; docs/DEVIATIONS.md 40) */
            {
                double dDepth = (double)p_stGV->xDynamicRadius * p_stGV->xStaticScale
                              - ( (double)stTempDistance.xX * stTempNormal.xX
                                + (double)stTempDistance.xY * stTempNormal.xY
                                + (double)stTempDistance.xZ * stTempNormal.xZ );
                stTempDistance.xX = (MTH_tdxReal)( dDepth * stTempNormal.xX );
                stTempDistance.xY = (MTH_tdxReal)( dDepth * stTempNormal.xY );
                stTempDistance.xZ = (MTH_tdxReal)( dDepth * stTempNormal.xZ );
            }

            if (MTH_M_bGreaterEqual(MTH3D_M_xGetZofVector(p_stGV->p_stVertex2),
                                    MTH3D_M_xGetZofVector(&stTempHit)))
                xEdgeEntity = COL_C_xHighEdgeEntity;
            else
                xEdgeEntity = COL_C_xLowEdgeEntity;

            POS_fn_vMulMatrixVertex(&stTempHit, p_stGV->p_stStaticGeomObjMatrix, &stTempHit);
            POS_fn_vMulMatrixVector(&stMovementVector, p_stGV->p_stStaticGeomObjMatrix, &stMovementVector);
            POS_fn_vMulMatrixVertex(&stEndPosition, p_stGV->p_stStaticGeomObjMatrix, &p_stGV->stDinST0Point);

            COL_fn_vAddInStaticCollisionTable(MTH_C_MinusONE, &stTempDistance, &stTempHit, &stTempNormal,
                                              p_stGV->hDynamicMaterial, p_stGV->hStaticMaterial,
                                              COL_C_xSphereEntity, xEdgeEntity,
                                              p_stGV->p_vParameter1, p_stGV->sParameter2,
                                              &stMovementVector, p_stGV->p_stDynamicIndexedSphere->xRadius, &stEndPosition);
        }
        else
        {

            MTH_tdxReal      xT;
            MTH3D_tdstVector stTempVector;
            MTH3D_tdstVector stHit;
            MTH3D_tdstVector stNormal;
            MTH3D_tdstVector stTempHit;
            MTH3D_tdstVector stTempDistance;
            MTH3D_tdstVector stTempNormal;
            MTH3D_tdstVector stEndPosition;
            ACP_tdxIndex     xEdgeEntity;

            if (INT_fn_bIntersectSegmentWithCylinder(&p_stGV->stDinST1Point, &stMovementVector,
                                                     p_stGV->p_stVertex1, &p_stGV->stEdgeVector,
                                                     p_stGV->xDynamicRadius, &xT, &stHit, &stNormal))
            {

                if (MTH_M_bGreaterEqual(MTH3D_M_xGetZofVector(p_stGV->p_stVertex2),
                                        MTH3D_M_xGetZofVector(&stNormal)))
                    xEdgeEntity = COL_C_xHighEdgeEntity;
                else
                    xEdgeEntity = COL_C_xLowEdgeEntity;

                POS_fn_vMulMatrixVertex(&stTempHit, p_stGV->p_stStaticGeomObjMatrix, &stNormal);

                MTH3D_M_vSubVector(&stTempVector, &stHit, &stNormal);
                MTH3D_M_vDivScalarVector(&stTempVector, &stTempVector, p_stGV->xDynamicRadius);

                MTH3D_M_vMulMatrixVector(&stTempNormal, &p_stGV->p_stStaticGeomObjMatrix->stRotationMatrixPriv, p_stNormal);

                MTH3D_M_vNullVector(&stTempDistance);

                POS_fn_vMulMatrixVector(&stMovementVector, p_stGV->p_stStaticGeomObjMatrix, &stMovementVector);
                POS_fn_vMulMatrixVertex(&stEndPosition, p_stGV->p_stStaticGeomObjMatrix, &p_stGV->stDinST0Point);

                COL_fn_vAddInStaticCollisionTable(xT, &stTempDistance, &stTempHit, &stTempNormal,
                                                  p_stGV->hDynamicMaterial, p_stGV->hStaticMaterial,
                                                  COL_C_xSphereEntity, xEdgeEntity,
                                                  p_stGV->p_vParameter1, p_stGV->sParameter2,
                                                  &stMovementVector, p_stGV->p_stDynamicIndexedSphere->xRadius, &stEndPosition);
            }
            else
            {

                if (INT_fn_bDetectIntersectSegmentWithSphere(p_stGV->p_stVertex1, &p_stGV->stEdgeVector,
                                                             &p_stGV->stDinST0Point, p_stGV->xDynamicRadius))
                {
                    MTH3D_tdstVector stVertex1ToCenter;
                    MTH_tdxReal      xDotProduct;

                    MTH3D_M_vSubVector(&stVertex1ToCenter, &p_stGV->stDinST0Point, p_stGV->p_stVertex1);
                    xDotProduct = COL_M_xEdgeRatioLikeX87(&stVertex1ToCenter, &p_stGV->stEdgeVector);
                    COL_M_vEdgeHitLikeX87(&stTempHit, xDotProduct, &p_stGV->stEdgeVector, p_stGV->p_stVertex1);

                    MTH3D_M_vSubVector(&stTempDistance, &p_stGV->stDinST0Point, &stTempHit);
                    POS_fn_vMulMatrixVector(&stTempDistance, p_stGV->p_stStaticGeomObjMatrix, &stTempDistance);
                    MTH3D_M_vNormalizeVector(&stTempNormal, &stTempDistance);

                    MTH3D_M_vNegVector(&stTempDistance, &stTempDistance);
                    MTH3D_M_vMulAddVector(&stTempDistance, p_stGV->xDynamicRadius, &stTempNormal, &stTempDistance);

                    POS_fn_vMulMatrixVertex(&stTempHit, p_stGV->p_stStaticGeomObjMatrix, &stTempHit);

                    MTH3D_M_vMulMatrixVector(&stTempNormal, &p_stGV->p_stStaticGeomObjMatrix->stRotationMatrixPriv, p_stNormal);
                    POS_fn_vMulMatrixVector(&stMovementVector, p_stGV->p_stStaticGeomObjMatrix, &stMovementVector);
                    POS_fn_vMulMatrixVertex(&stEndPosition, p_stGV->p_stStaticGeomObjMatrix, &p_stGV->stDinST0Point);

                    COL_fn_vAddInStaticCollisionTable(MTH_M_xConstFloatToReal(1.5f), &stTempDistance, &stTempHit, &stTempNormal,
                                                      p_stGV->hDynamicMaterial, p_stGV->hStaticMaterial,
                                                      COL_C_xSphereEntity, COL_C_xLowEdgeEntity,
                                                      p_stGV->p_vParameter1, p_stGV->sParameter2,
                                                      &stMovementVector, p_stGV->p_stDynamicIndexedSphere->xRadius, &stEndPosition);
                }
            }
        }
    }
}
