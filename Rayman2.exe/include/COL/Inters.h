#ifndef COL_INTERS_H
#define COL_INTERS_H

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"

#define INT_C_xNoSolution   0
#define INT_C_xOneSolution  1
#define INT_C_xTwoSolutions 2

#define MTH_M_xMulAdd( A, T, B ) ( MTH_M_xAdd(MTH_M_xMul((A),(T)),(B)) )

extern ACP_tdxIndex INT_fn_xTrinomeResolution ( MTH_tdxReal xA,
                                         MTH_tdxReal xB,
                                         MTH_tdxReal xC,
                                         MTH_tdxReal *p_xT1,
                                         MTH_tdxReal *p_xT2 );

extern ACP_tdxBool INT_fn_bIntersectBoxWithBox ( MTH3D_tdstVector *p_stMinPoint1,
                                          MTH3D_tdstVector *p_stMaxPoint1,
                                          MTH3D_tdstVector *p_stMinPoint2,
                                          MTH3D_tdstVector *p_stMaxPoint2 );

extern ACP_tdxBool INT_fn_bIntersectSphereWithBox ( MTH3D_tdstVector *p_stCenter,
                                             MTH_tdxReal xRadius,
                                             MTH3D_tdstVector *p_stMinPoint,
                                             MTH3D_tdstVector *p_stMaxPoint );

extern ACP_tdxBool INT_fn_bIntersectSphereWithSphere ( MTH3D_tdstVector *p_stCenter1,
                                                MTH_tdxReal xRadius1,
                                                MTH3D_tdstVector *p_stCenter2,
                                                MTH_tdxReal xRadius2 );

extern unsigned long INT_fn_ulGetPositionPointWithBox ( MTH3D_tdstVector *p_stPoint,
                                                 MTH3D_tdstVector *p_stMinPoint,
                                                 MTH3D_tdstVector *p_stMaxPoint );

extern ACP_tdxBool INT_fn_bGetInclusionPointInBox ( MTH3D_tdstVector *p_stPoint,
                                      MTH3D_tdstVector *p_stMinPoint,
                                      MTH3D_tdstVector *p_stMaxPoint );

extern ACP_tdxBool INT_fn_bIntersectSegmentWithBox ( MTH3D_tdstVector *p_stVertex1,
                                       MTH3D_tdstVector *p_stVertex2,
                                       MTH3D_tdstVector *p_stVect12,
                                       MTH3D_tdstVector *p_stMinPoint,
                                       MTH3D_tdstVector *p_stMaxPoint,
                                       MTH_tdxReal *p_xT,
                                       MTH3D_tdstVector *p_stHit,
                                       MTH3D_tdstVector *p_stNormal );

extern ACP_tdxBool INT_fn_bDetectIntersectSegmentWithBox ( MTH3D_tdstVector *p_stVertex1,
                                                    MTH3D_tdstVector *p_stVect12,
                                                    MTH3D_tdstVector *p_stMinPoint,
                                                    MTH3D_tdstVector *p_stMaxPoint,
                                                    MTH_tdxReal *_p_xT);

extern ACP_tdxBool INT_fn_bGetPointInTriangle ( MTH3D_tdstVector *p_stPoint,
                                  MTH3D_tdstVector *p_stVertex0,
                                  MTH3D_tdstVector *p_stVertex1,
                                  MTH3D_tdstVector *p_stVertex2,
                                  MTH3D_tdstVector *p_stNormal );

extern ACP_tdxBool INT_fn_bIntersectSegmentWithTriangle ( MTH3D_tdstVector *p_stVertexA,
                                            MTH3D_tdstVector *p_stVectAB,
                                            MTH3D_tdstVector *p_stVertex1,
                                            MTH3D_tdstVector *p_stVertex2,
                                            MTH3D_tdstVector *p_stVertex3,
                                            MTH3D_tdstVector *p_stNormal,
                                            MTH_tdxReal xDPlan,
                                            MTH_tdxReal *p_xT,
                                            MTH3D_tdstVector *p_stHit );

extern ACP_tdxBool INT_fn_bIntersectSegmentWithTriangle2 ( MTH3D_tdstVector *p_stVertexA,
                                                   MTH3D_tdstVector *p_stVectAB,
                                                   MTH3D_tdstVector *p_stVertex1,
                                                   MTH3D_tdstVector *p_stVertex2,
                                                   MTH3D_tdstVector *p_stVertex3,
                                                   MTH3D_tdstVector *p_stNormal,
                                                   MTH_tdxReal xDPlan,
                                                   MTH_tdxReal xDotProduct,
                                                   MTH_tdxReal *p_xT,
                                                   MTH3D_tdstVector *p_stHit );

extern ACP_tdxBool INT_fn_bDetectIntersectSegmentWithTriangle ( MTH3D_tdstVector *p_stVertexA,
                                                         MTH3D_tdstVector *p_stVectAB,
                                                         MTH3D_tdstVector *p_stVertex1,
                                                         MTH3D_tdstVector *p_stVertex2,
                                                         MTH3D_tdstVector *p_stVertex3,
                                                         MTH3D_tdstVector *p_stNormal,
                                                         MTH_tdxReal xDPlan );

extern ACP_tdxBool INT_fn_bGetInclusionPointInSphere ( MTH3D_tdstVector *p_stPoint,
                                                MTH3D_tdstVector *p_stSphereCenter,
                                                MTH_tdxReal xSphereRadius );

extern ACP_tdxBool INT_fn_bIntersectSegmentWithSphere ( MTH3D_tdstVector *p_stVertex1,
                                          MTH3D_tdstVector *p_stVect12,
                                          MTH3D_tdstVector *p_stSphereCenter,
                                          MTH_tdxReal xSphereRadius,
                                          MTH_tdxReal *p_xT,
                                          MTH3D_tdstVector *p_stHit,
                                          MTH3D_tdstVector *p_stNormal );

extern ACP_tdxBool INT_fn_bDetectIntersectSegmentWithSphere ( MTH3D_tdstVector *p_stVertex1,
                                                       MTH3D_tdstVector *p_stVect12,
                                                       MTH3D_tdstVector *p_stSphereCenter,
                                                       MTH_tdxReal xSphereRadius );

extern ACP_tdxBool INT_fn_bIntersectSegmentWithCylinder ( MTH3D_tdstVector *p_stVertex1,
                                            MTH3D_tdstVector *p_stVect12,
                                            MTH3D_tdstVector *p_stVertexA,
                                            MTH3D_tdstVector *p_stVectAB,
                                            MTH_tdxReal xCylinderRadius,
                                            MTH_tdxReal *p_xTSegment,
                                            MTH3D_tdstVector *p_stHitSegment,
                                            MTH3D_tdstVector *p_stHitLine );

extern ACP_tdxBool INT_fn_bGetInclusionPointInCone ( MTH3D_tdstVector *p_stPoint,
                                              MTH3D_tdstVector *p_stTopPoint,
                                              MTH3D_tdstVector *p_stBasePoint,
                                              MTH_tdxReal xBaseRadius );

extern MTH_tdxReal INT_fn_xDistancePointToLine ( MTH3D_tdstVector *p_stPoint,
                                          MTH3D_tdstVector *p_stVertexA,
                                          MTH3D_tdstVector *p_stVectAB,
                                          MTH_tdxReal *p_xT,
                                          MTH3D_tdstVector *p_stHit );

#endif
