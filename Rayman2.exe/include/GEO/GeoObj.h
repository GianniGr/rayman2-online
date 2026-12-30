#pragma once

#include "GEO/color.h"
#include "GEO/Fmd.h"
#include "GEO/Element.h"
#include "POS.h"

#include "HDL/HDL.h"

#define C_IndexedTrianglesObject            0xC0DE0001

#define C_lDuplicable                       1
#define C_lMobile                           2
#define C_lMorphable                        4

#define C_lMaxVertexPerObject               2500

#define GEO_C_lDuplicateVertices            1
#define GEO_C_lDuplicateVerticesNormals     2
#define GEO_C_lDuplicateVerticesColors      4
#define GEO_C_lDuplicateColideInformation   8
#define GEO_C_lDuplicateAll                 0xff

#define GEO_C_xNoParallelBox	((ACP_tdxIndex)-1)

#define GEO_C_NotALookAt      0
#define GEO_C_LookAt          1
#define GEO_C_SemiLookAt      2

typedef struct GEO_tdstParallelBox_
{
    MTH3D_tdstVector  stMinPoint;
    MTH3D_tdstVector  stMaxPoint;
} GEO_tdstParallelBox;

typedef GEO_tdstParallelBox *GEO_tdxHandleToParallelBox;

typedef struct GEO_tdstBoundingSphere_
{
	MTH3D_tdstVector	stCenterPoint;
	MTH_tdxReal			xRadius;
} GEO_tdstBoundingSphere;

typedef GEO_tdstBoundingSphere	*GEO_tdxHandleToBoundingSphere;

typedef struct GEO_tdstGeometricObject_
{

    MTH3D_tdstVector                *d_stListOfPoints;
    MTH3D_tdstVector                *d_stListOfPointsNormals;
    GMT_tdxHandleToGameMaterial	    *d_hListOfPointsMaterial;
    GEO_tdstColor					*d_stListOfPointsReceivedLightIntensity;

    ACP_tdxIndex                    *d_xListOfElementsTypes;
    void                            **d_stListOfElements;

    struct COL_tdstOctree_          *p_stOctree;

    GEO_tdstDoubledIndex            *d_stListOfEdges;
    GMT_tdxHandleToGameMaterial     *d_hListOfEdgesMaterial;

    GEO_tdstParallelBox             *d_stListOfParallelBoxes;

    unsigned long                   ulType ;

    ACP_tdxIndex                    xNbPoints;
    ACP_tdxIndex                    xNbElements;
    ACP_tdxIndex                    xNbEdges;
    ACP_tdxIndex                    xNbParallelBoxes;

    float                           xBoudingSphereRadius;
    MTH3D_tdstVector                xBoudingSphereCenter;

} GEO_tdstGeometricObject ;

GEO_tdxHandleToParallelBox GEO_hGetParallelBox(
    ACP_tdxHandleOfObject hObject,
    ACP_tdxIndex          xParallelBox);

ACP_tdxIndex GEO_xGetParallelBoxIndexOfElement(
    ACP_tdxHandleOfObject hObject,
    ACP_tdxIndex          xIndexElement);

void GEO_vComputeObjectParallelBox(
    ACP_tdxHandleOfObject hObject,
    ACP_tdxIndex          xParallelBox);

/* 0x41cd60 */
void GEO_vCreateTMPGeometricObject(
    ACP_tdxHandleOfObject *p_hObject,
    ACP_tdxIndex           xNbPoints,
    ACP_tdxIndex           xNbElements);

/* 0x41cd30 */
void GEO_vCreateGeometricObject(
    ACP_tdxHandleOfObject *p_hObject,
    ACP_tdxIndex           xNbPoints,
    ACP_tdxIndex           xNbElements);

/* 0x41d1f0 */
void GEO_vEndModifyObject2(ACP_tdxHandleOfObject hObject);

/* 0x41d1a0 */
void GEO_vEndModifyObject(ACP_tdxHandleOfObject hObject);

void GEO_vSetPointOfObject(ACP_tdxHandleOfObject hObject,           /* 0x41cda0 */
    MTH3D_tdstVector *p_stPoint, ACP_tdxIndex xIndexOfPoint);
void GEO_vGetPointOfObject(ACP_tdxHandleOfObject hObject,           /* 0x41cdd0 */
    MTH3D_tdstVector *p_stPoint, ACP_tdxIndex xIndexOfPoint);

/* 0x41cd90 */
ACP_tdxIndex GEO_xGetGeometricObjectNumberOfPoints(ACP_tdxHandleOfObject hObject);

/* 0x41d2d0 */
ACP_tdxHandleOfObject GEO_fn_hTransformTableOfObjectInOneObjectForGAM(
    ACP_tdxHandleOfObject  _hGeoObj,
    ACP_tdxHandleOfObject *a_hTableOfGeoObj,
    ACP_tdxIndex           xNbOfgEOoBJ);

/* 0x0041CE00 */
ACP_tdxIndex
GEO_xGetElementType
(
     ACP_tdxHandleOfObject hObject ,
     ACP_tdxIndex xElement
);

ACP_tdxIndex
GEO_xGetGeometricObjectNumberOfElementsMax
(
     ACP_tdxHandleOfObject hObject
);

void GEO_vCreateObjectListOfPointsMaterial(ACP_tdxHandleOfObject hObject);   /* 0x41ce30 */
void GEO_vComputeObjectListOfPointsMaterial(ACP_tdxHandleOfObject hObject);  /* 0x41cf60 */

extern void
GEO_vGetNormalOfGeometricObjectElement
(
        ACP_tdxHandleOfObject hObject,
        ACP_tdxIndex xElementIndex,
        ACP_tdxIndex xDataElementIndex,
        MTH3D_tdstVector *p_stNormal
);

void GEO_xComputeNormalWeightedBySurf(
    MTH3D_tdstVector *p_stPResult,
    MTH3D_tdstVector *p_stPA,
    MTH3D_tdstVector *p_stPB,
    MTH3D_tdstVector *p_stPC);

void GEO_xComputeObjectNormals(GEO_tdstGeometricObject *p_stObj);   /* 0x41bdd0 */
void GEO_xComputeObjectNormals2(GEO_tdstGeometricObject *p_stObj);  /* 0x41c3f0 */

/* 0x41ba30 */
void GEO_fn_vAddObjectToSphere(
    GEO_tdstGeometricObject *p_stObj,
    MTH3D_tdstVector        *p_stCenter,
    MTH_tdxReal             *p_xRadius);

/* 0x0041D5E0 */
extern void GEO_vGetFaceSurfaceSpeed(
	ACP_tdxHandleOfObject hObject,
	ACP_tdxIndex xElement,
	ACP_tdxIndex xFace,
	MTH3D_tdstVector * p_vSpeed);

extern void
GEO_vCreateObjectListOfParallelBox
(
        ACP_tdxHandleOfObject hObject,
		ACP_tdxIndex xNumberOfParallelBoxes
);

extern void
GEO_vComputeObjectListOfParallelBox
(
        ACP_tdxHandleOfObject hObject
);

/* 0x0041DAD0 */
struct POS_stCompletePosition;
extern void GEO_vTurnLookAt ( GEO_tdstGeometricObject *p_stObj,
                                         GLD_tdxHandleToViewportAttributes hVpt,
                                         struct POS_stCompletePosition * p_stCurrentMatrix) ;

ACP_tdxBool GEO_bIsLookAt (GEO_tdstGeometricObject *p_stObj) ;             /* 0x41dac0 */
