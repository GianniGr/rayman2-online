#pragma once

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "GEO.h"
#include "POS.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"

ACP_tdxBool INT_fn_bDetectIntersectSegmentWithFaceOfGeometricObject(
    MTH3D_tdstVector        *p_stVertexA,
    MTH3D_tdstVector        *p_stVectAB,
    GEO_tdstGeometricObject *p_stGeomObj);

/* 0x0048F3B0 */
ACP_tdxBool INT_fn_bGetInclusionPointInGeometricObject(
    MTH3D_tdstVector        *p_stPoint,
    GEO_tdstGeometricObject *p_stGeomObj);

/* 0x0048F610 */
ACP_tdxBool INT_fn_bDetectIntersectGeomObjWithGeomObj(
    GEO_tdstGeometricObject *p_stGeomObj1,
    POS_tdstCompletePosition *_p_stMatrix1,
    GEO_tdstGeometricObject *p_stGeomObj2,
    POS_tdstCompletePosition *_p_stMatrix2,
    GMT_tdxHandleToGameMaterial *_p_hMat1,
    GMT_tdxHandleToGameMaterial *_p_hMat2);

struct GLI_tdstDataOfElement_;
extern ACP_tdxBool INT_fn_bIntersectSegmentWithFaceOfGeometricObject ( MTH3D_tdstVector *p_stVertexA,
                                                         MTH3D_tdstVector *p_stVertexB,
                                                         MTH3D_tdstVector *p_stVectAB,
                                                         GEO_tdstGeometricObject *p_stGeomObj,
                                                         ACP_tdxIndex xNbMaxElements,
                                                         ACP_tdxIndex *p_xNbElements,
                                                         struct GLI_tdstDataOfElement_ *d_stDataOfElement );
