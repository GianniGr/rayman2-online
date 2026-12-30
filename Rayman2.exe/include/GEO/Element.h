#pragma once

#include "GEO/color.h"
#include "GEO/Fmd.h"
#include "MEC/hMecMatC.h"
#include "HDL/GmtHandl.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH2D.h"

#define GEO_C_xElementNULL								0
#define GEO_C_xElementIndexedTriangles		1
#define GEO_C_xElementFaceMapDescriptors  2
#define GEO_C_xElementSprites							3
#define GEO_C_xElementTMeshes							4
#define GEO_C_xElementPoints							5
#define GEO_C_xElementLines								6
#define GEO_C_xElementSpheres             7
#define GEO_C_xElementAlignedBoxes        8
#define GEO_C_xElementCones								9
#define GEO_C_xElementAltimap							11

typedef struct GEO_tdstTripledIndex_
{
        ACP_tdxIndex a3_xIndex[3];

}
GEO_tdstTripledIndex ;

typedef struct GEO_tdstDoubledIndex_
{
        ACP_tdxIndex a2_xIndex[2];
}
GEO_tdstDoubledIndex ;

typedef struct GEO_tdstIndexedSprite_
{
        ACP_tdxHandleOfSprite   hSprite;
        MTH2D_tdstVector        stSize;

				MTH3D_tdstVector				stAxe ;
				ACP_tdst2DUVValues			stUVpos ;
				ACP_tdst2DUVValues			stUVsize ;

        ACP_tdxIndex			xCenterPoint;
} GEO_tdstIndexedSprite;

typedef struct GEO_tdstElementSprite_
{
        GEO_tdstIndexedSprite   *d_stListOfSprites;

        ACP_tdxIndex            xNbSprites;
		ACP_tdxIndex			xIndexOfParallelBox;

		char					cFastDraw;

} GEO_tdstElementSprite;

typedef struct GEO_tdstElementIndexedTriangles_
{
  GMT_tdxHandleToGameMaterial	hMaterial;
  ACP_tdxIndex					xNbFaces;
  ACP_tdxIndex					xNbElementUV;
  GEO_tdstTripledIndex			*d_stListOfFacesTripled;
  GEO_tdstTripledIndex			*d_stListOfFacesTripledIndexUV;
  MTH3D_tdstVector				*d_stListOfFacesNormals;

  ACP_tdst2DUVValues			*d_stListOfElementUV;

  ACP_tdxIndex					*d_stListOfIndexUsedByThisElement;

  ACP_tdxIndex					xNumberOfIndexsUsed;
		ACP_tdxIndex			xIndexOfParallelBox;

} GEO_tdstElementIndexedTriangles ;

typedef struct GEO_tdstFaceMapTriangle_
{
        GEO_tdstTripledIndex stFaceTripled;
        ACP_tdxHandleOfFMD   hFaceMapDescriptor;
} GEO_tdstFaceMapTriangle;

typedef struct GEO_tdstElementFaceMapDescriptors_
{
        ACP_tdxIndex            xNbFaces;
        GEO_tdstFaceMapTriangle *d_stListOfFacesQuadrupled;
        MTH3D_tdstVector        *d_stListOfFacesNormals;

		ACP_tdxIndex			xIndexOfParallelBox;

} GEO_tdstElementFaceMapDescriptors;

typedef struct GEO_tdstElementTMeshes_
{

		GMT_tdxHandleToGameMaterial		hMaterial;
        ACP_tdxIndex                    xNbMeshAtoms;
        ACP_tdxIndex                    xNbFaces;
        ACP_tdxIndex                    xNbUV;
        ACP_tdxIndex                    *d_stListOfMeshAtoms;
        MTH3D_tdstVector                *d_stListOfFacesNormals;

		ACP_tdst2DUVValues				*d_stListOfElementUV;

		ACP_tdxIndex					xIndexOfParallelBox;

} GEO_tdstElementTMeshes;

typedef struct GEO_tdstElementPoints_
{
		MTH_tdxReal					xFatness;
		ACP_tdxIndex                *d_xListOfPointIndex;

		GMT_tdxHandleToGameMaterial	hMaterial;

		ACP_tdxIndex                xNbPoints;
		ACP_tdxIndex				xIndexOfParallelBox;

} GEO_tdstElementPoints;

typedef struct GEO_tdstElementLines_
{
  MTH_tdxReal					xThickness;
  GEO_tdstDoubledIndex			*d_stListOfLineIndex;

  GMT_tdxHandleToGameMaterial	*d_hListOfLinesMaterial;
  GEO_tdstColor					*d_stListOfLinesReceivedLightIntensity;

  ACP_tdxIndex					xNbLines;
  ACP_tdxIndex					xIndexOfParallelBox;

} GEO_tdstElementLines;

typedef struct GEO_tdstIndexedSphere_
{
        MTH_tdxReal                 xRadius;

		GMT_tdxHandleToGameMaterial hMaterial;
        ACP_tdxIndex				xCenterPoint;
} GEO_tdstIndexedSphere;

typedef struct GEO_tdstElementSpheres_
{
        GEO_tdstIndexedSphere   *d_stListOfSpheres;

        ACP_tdxIndex            xNbSpheres;
		ACP_tdxIndex			xIndexOfParallelBox;

} GEO_tdstElementSpheres;

typedef struct GEO_tdstIndexedAlignedBox_
{
        ACP_tdxIndex                xMinPoint;
        ACP_tdxIndex                xMaxPoint;

		GMT_tdxHandleToGameMaterial hMaterial;
} GEO_tdstIndexedAlignedBox;

typedef struct GEO_tdstElementAlignedBoxes_
{
        GEO_tdstIndexedAlignedBox   *d_stListOfAlignedBoxes;

        ACP_tdxIndex                xNbAlignedBoxes;
		ACP_tdxIndex				xIndexOfParallelBox;

} GEO_tdstElementAlignedBoxes;

typedef struct GEO_tdstIndexedCone_
{
        ACP_tdxIndex                xTopPoint;
        ACP_tdxIndex                xBasePoint;
        MTH_tdxReal                 xBaseRadius;

		GMT_tdxHandleToGameMaterial hMaterial;
} GEO_tdstIndexedCone;

typedef struct GEO_tdstElementCones_
{
        GEO_tdstIndexedCone	*d_stListOfCones;

        ACP_tdxIndex        xNbCones;
		ACP_tdxIndex		xIndexOfParallelBox;

} GEO_tdstElementCones;

void GEO_vSetHandleOfIndexedSprite(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xIndexOfSprite,
    ACP_tdxHandleOfSprite  hSprite);

void GEO_vCreateElementIndexedTriangles(
    ACP_tdxHandleOfObject   hObject,
    ACP_tdxHandleOfElement *p_hElement,
    ACP_tdxIndex            xNbFaces,
    ACP_tdxIndex            xNbElementUV);

void GEO_vSetFaceOfIndexedTriangles(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xIndexOfFace,
    ACP_tdxIndex           xPoint1,
    ACP_tdxIndex           xPoint2,
    ACP_tdxIndex           xPoint3);

void GEO_vSetIndexedUVOfFaceOfIndexedTriangles(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xIndexOfFace,
    ACP_tdxIndex           xUV1,
    ACP_tdxIndex           xUV2,
    ACP_tdxIndex           xUV3);

void GEO_vSetUVOfIndexedTriangles(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xIndexOfUV,
    ACP_tdst2DUVValues    *p_stUV);

void GEO_vSetGameMaterialOfIndexedTriangles(
    ACP_tdxHandleOfObject       hObject,
    ACP_tdxHandleOfElement      hElement,
    GMT_tdxHandleToGameMaterial hMaterial);

void GEO_vGetGameMaterialOfIndexedTriangles(
    ACP_tdxHandleOfObject        hObject,
    ACP_tdxHandleOfElement       hElement,
    GMT_tdxHandleToGameMaterial *p_hMaterial);

void GEO_vGetMaterialOfIndexedTriangles(
    ACP_tdxHandleOfObject   hObject,
    ACP_tdxHandleOfElement  hElement,
    ACP_tdxHandleOfMaterial *p_hMaterial);

void GEO_xCreateElementPoints(
    ACP_tdxHandleOfObject   hObject,
    ACP_tdxHandleOfElement *p_hElement,
    ACP_tdxIndex            xNumberOfPoints);

GMT_tdxHandleToGameMaterial GEO_xGetGameMaterialOfElementPoints(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement);

void GEO_vCreateElementSpheres(
    ACP_tdxHandleOfObject   hObject,
    ACP_tdxHandleOfElement *p_hElement,
    ACP_tdxIndex            xNbSpheres);

void GEO_vSetRadiusOfIndexedSphere(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfSphere,
    MTH_tdxReal            xRadius);

void GEO_vSetMaterialOfIndexedSphere(
    ACP_tdxHandleOfObject   hObject,
    ACP_tdxHandleOfElement  hElement,
    ACP_tdxIndex            xNumberOfSphere,
    ACP_tdxHandleOfMaterial hMaterial);

void GEO_vSetGameMaterialOfIndexedSphere(
    ACP_tdxHandleOfObject       hObject,
    ACP_tdxHandleOfElement      hElement,
    ACP_tdxIndex                xNumberOfSphere,
    GMT_tdxHandleToGameMaterial hMaterial);

ACP_tdxIndex GEO_lGetIndexedSphereNbSpheres(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement);

GMT_tdxHandleToGameMaterial GEO_hGetGameMaterialOfIndexedSphere(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfSphere);

void GEO_vSetCenterPointOfIndexedSphere(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfSphere,
    ACP_tdxIndex           xIndexOfPoint);

ACP_tdxIndex GEO_xGetCenterPointOfIndexedSphere(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfSphere);

void GEO_vCreateElementAlignedBoxes(
    ACP_tdxHandleOfObject   hObject,
    ACP_tdxHandleOfElement *p_hElement,
    ACP_tdxIndex            xNbAlignedBoxes);

/* 0x0041E770 */
ACP_tdxIndex GEO_lGetAlignedBoxNbBoxes(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement);

void GEO_vGetMinMaxPointOfIndexedAlignedBox(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfAlignedBox,
    ACP_tdxIndex          *p_xMinPoint,
    ACP_tdxIndex          *p_xMaxPoint);

GMT_tdxHandleToGameMaterial GEO_vGetGameMaterialOfIndexedAlignedBox(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfAlignedBox);

MTH_tdxReal GEO_xGetRadiusOfIndexedSphere(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfSphere);

void GEO_vCreateElementCones(
    ACP_tdxHandleOfObject   hObject,
    ACP_tdxHandleOfElement *p_hElement,
    ACP_tdxIndex            xNbCones);

/* 0x0041E770 */
ACP_tdxIndex GEO_lGetConeNbCones(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement);

void GEO_vSetPointsOfIndexedCone(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfCone,
    ACP_tdxIndex           xTopPoint,
    ACP_tdxIndex           xBasePoint);

void GEO_vGetPointsOfIndexedCone(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfCone,
    ACP_tdxIndex          *p_xTopPoint,
    ACP_tdxIndex          *p_xBasePoint);

void GEO_vSetRadiusOfIndexedCone(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfCone,
    MTH_tdxReal            xRadius);

void GEO_vSetMaterialOfIndexedCone(
    ACP_tdxHandleOfObject   hObject,
    ACP_tdxHandleOfElement  hElement,
    ACP_tdxIndex            xNumberOfCone,
    ACP_tdxHandleOfMaterial hMaterial);

void GEO_vSetGameMaterialOfIndexedCone(
    ACP_tdxHandleOfObject       hObject,
    ACP_tdxHandleOfElement      hElement,
    ACP_tdxIndex                xNumberOfCone,
    GMT_tdxHandleToGameMaterial hMaterial);

GMT_tdxHandleToGameMaterial GEO_vGetGameMaterialOfIndexedCone(
    ACP_tdxHandleOfObject  hObject,
    ACP_tdxHandleOfElement hElement,
    ACP_tdxIndex           xNumberOfCone);
