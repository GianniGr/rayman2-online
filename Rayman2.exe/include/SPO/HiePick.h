#ifndef __HIEPICK_H__
#define __HIEPICK_H__

#define HIE_C_DepthPickingObjects 3

typedef struct HIE_tdstPickInfo_
{
  HIE_tdxHandleToSuperObject hSprObject;
  ACP_tdxHandleOfObject hGeoObject;
  GLI_tdstPickedObject stPickedObject;
} HIE_tdstPickInfo;

typedef HIE_tdstPickInfo HIE_aDEF_stTabOfPickInfo[HIE_C_DepthPickingObjects];

extern ACP_tdxIndex HIE_bIntersectSegmentWithSuperObject(MTH3D_tdstVector *p_stVertexA,
                                                  MTH3D_tdstVector *p_stVectAB,
                                                  HIE_tdxHandleToSuperObject hSprObj,
                                                  HIE_tdstPickInfo *p_stPickInfo );

extern ACP_tdxBool HIE_bDetectIntersectSegmentWithSuperObject ( MTH3D_tdstVector *p_stVertexA,
                                                         MTH3D_tdstVector *p_stVectAB,
                                                         HIE_tdxHandleToSuperObject hSprObj );

extern ACP_tdxBool fn_bDetectIntersectSegmentWithBoundingSphere(GEO_tdxHandleToMatrix _p_stCurrentMatrix, MTH3D_tdstVector *_p_stVertexA,
																		   MTH3D_tdstVector *_p_stVectAB, GEO_tdxHandleToBoundingSphere	_hBoundingSphere);

extern ACP_tdxBool HIE_bIntersectSegmentWithFirstSuperObject ( MTH3D_tdstVector *_p_stVertexA,
                                             MTH3D_tdstVector *_p_stVectAB,
                                             HIE_tdxHandleToSuperObject hSprObj,
                                             MTH3D_tdstVector *_p_stHit,
                                             MTH3D_tdstVector *_p_stNormal,
											 HIE_tdxHandleToSuperObject *_p_hSprObjHit);

/* 0x0045D150 */
extern ACP_tdxBool HIE_fn_bIsSegmentIntersectedInCameraSector(POS_tdstCompletePosition *p_stMatA,
                                                              POS_tdstCompletePosition *p_stMatB);

#endif
