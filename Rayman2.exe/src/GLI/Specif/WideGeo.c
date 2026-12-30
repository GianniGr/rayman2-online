/*
 =======================================================================================
  Name        : WideGeo.c
  Description : level data for targets with wide pointers: the geometric objects, their
                elements and the sprites, built from the 32-bit images (RAYMAN2_WIDE_LEVELS,
                docs/PLAN.md "64-bit data"; the original engine's console loaders:
                GLI/Specif/load.c, fn_h_LoadGeometricObject, fn_h_LoadElementIndexedTriangles,
                fn_h_LoadElementSprites, fn_h_LoadSprite, fn_h_LoadElementSpheres,
                fn_h_LoadElementCones, fn_h_LoadElementAlignedBoxes, fn_h_LoadElementPoints)

  The console loaders create each object from its record; the PC's image holds the objects
  themselves. Arrays without pointers (points, normals, faces, UVs, index lists, thresholds,
  sprite arrays) are copied, arrays of pointers loaded element by element (the materials are
  game materials). The elements of the types the images hold are loaded (indexed triangles,
  sprites, spheres, cones, aligned boxes, points); the other types do not occur in the retail data and stay NULL
  (deferred, counted by the check). The points' received light intensities and the parallel
  boxes are null in every image: deferred likewise. The octree is the collision module's
  (COL/Specif/WideOct.c).
 =======================================================================================
 */

#include <string.h>

#include "GEO.h"
#include "GEO/GeoSprit.h"
#include "COL/COL.h"
#include "GAM/Specif/WideLoad.h"
#include "GLI/GLI_hwdrv.h"

/* GEO_tdstGeometricObject, retail layout (0x44 bytes) */
#define C_ulGeometricObjectPoints               0x00
#define C_ulGeometricObjectPointsNormals        0x04
#define C_ulGeometricObjectPointsMaterial       0x08
#define C_ulGeometricObjectPointsRLI            0x0C
#define C_ulGeometricObjectElementsTypes        0x10
#define C_ulGeometricObjectElements             0x14
#define C_ulGeometricObjectOctree               0x18
#define C_ulGeometricObjectEdges                0x1C
#define C_ulGeometricObjectEdgesMaterial        0x20
#define C_ulGeometricObjectParallelBoxes        0x24
#define C_ulGeometricObjectType                 0x28
#define C_ulGeometricObjectNbPoints             0x2C
#define C_ulGeometricObjectNbElements           0x2E
#define C_ulGeometricObjectNbEdges              0x30
#define C_ulGeometricObjectNbParallelBoxes      0x32
#define C_ulGeometricObjectSphereRadius         0x34
#define C_ulGeometricObjectSphereCenter         0x38

/* GEO_tdstElementIndexedTriangles, retail layout (0x20 bytes) */
#define C_ulIndexedTrianglesMaterial            0x00
#define C_ulIndexedTrianglesNbFaces             0x04
#define C_ulIndexedTrianglesNbElementUV         0x06
#define C_ulIndexedTrianglesFacesTripled        0x08
#define C_ulIndexedTrianglesFacesTripledIndexUV 0x0C
#define C_ulIndexedTrianglesFacesNormals        0x10
#define C_ulIndexedTrianglesElementUV           0x14
#define C_ulIndexedTrianglesIndexUsed           0x18
#define C_ulIndexedTrianglesNumberOfIndexsUsed  0x1C
#define C_ulIndexedTrianglesIndexOfParallelBox  0x1E

/* GEO_tdstElementSprite, retail layout (0x0C bytes) */
#define C_ulElementSpritesSprites               0x00
#define C_ulElementSpritesNbSprites             0x04
#define C_ulElementSpritesIndexOfParallelBox    0x06
#define C_ulElementSpritesFastDraw              0x08

/* GEO_tdstIndexedSprite, retail layout (0x2C bytes) */
#define C_ulSizeofIndexedSprite                 0x2C
#define C_ulIndexedSpriteSprite                 0x00
#define C_ulIndexedSpriteSize                   0x04
#define C_ulIndexedSpriteAxe                    0x0C
#define C_ulIndexedSpriteUVpos                  0x18
#define C_ulIndexedSpriteUVsize                 0x20
#define C_ulIndexedSpriteCenterPoint            0x28

/* GEO_tdstSprite, retail layout (0x18 bytes) */
#define C_ulSpriteNbSprites                     0x00
#define C_ulSpriteDrawMode                      0x04
#define C_ulSpriteThresholds                    0x08
#define C_ulSpriteSizeOfSprite                  0x0C
#define C_ulSpriteDisplacementOfSprite          0x10
#define C_ulSpriteMaterial                      0x14

/* GEO_tdstElementSpheres, GEO_tdstElementCones and GEO_tdstElementAlignedBoxes, retail layout
   (0x08 bytes each) */
#define C_ulElementSpheresSpheres               0x00
#define C_ulElementSpheresNbSpheres             0x04
#define C_ulElementSpheresIndexOfParallelBox    0x06
#define C_ulElementConesCones                   0x00
#define C_ulElementConesNbCones                 0x04
#define C_ulElementConesIndexOfParallelBox      0x06
#define C_ulElementAlignedBoxesAlignedBoxes     0x00
#define C_ulElementAlignedBoxesNbAlignedBoxes   0x04
#define C_ulElementAlignedBoxesIndexOfParallelBox 0x06

/* GEO_tdstIndexedSphere, retail layout (0x0C bytes) */
#define C_ulSizeofIndexedSphere                 0x0C
#define C_ulIndexedSphereRadius                 0x00
#define C_ulIndexedSphereMaterial               0x04
#define C_ulIndexedSphereCenterPoint            0x08

/* GEO_tdstIndexedCone, retail layout (0x0C bytes) */
#define C_ulSizeofIndexedCone                   0x0C
#define C_ulIndexedConeTopPoint                 0x00
#define C_ulIndexedConeBasePoint                0x02
#define C_ulIndexedConeBaseRadius               0x04
#define C_ulIndexedConeMaterial                 0x08

/* GEO_tdstElementPoints, retail layout (0x10 bytes) */
#define C_ulElementPointsFatness                0x00
#define C_ulElementPointsListOfPointIndex       0x04
#define C_ulElementPointsMaterial               0x08
#define C_ulElementPointsNbPoints               0x0C
#define C_ulElementPointsIndexOfParallelBox     0x0E

/* GEO_tdstIndexedAlignedBox, retail layout (0x08 bytes) */
#define C_ulSizeofIndexedAlignedBox             0x08
#define C_ulIndexedAlignedBoxMinPoint           0x00
#define C_ulIndexedAlignedBoxMaxPoint           0x02
#define C_ulIndexedAlignedBoxMaterial           0x04

/* GEO_tdstDoubledIndex, retail layout (an edge: 2 indices) */
#define C_ulNbIndicesPerEdge                    2

static ACP_tdxIndex fn_xReadIndex(SNA_tdxWideAddress xAddress)
{
    return (ACP_tdxIndex)SNA_fn_uwWideReadWord(xAddress);
}

static unsigned long fn_ulCount(ACP_tdxIndex xCount)
{
    return xCount > 0 ? (unsigned long)xCount : 0;
}

/* an array of game materials: _ulNb pointers */
static GMT_tdxHandleToGameMaterial *fn_d_hLoadGameMaterials(SNA_tdxWideAddress xList, unsigned long ulNb)
{
    GMT_tdxHandleToGameMaterial *d_hMaterial;
    void **d_p_vOld;
    unsigned long ulIndex;

    d_hMaterial = (GMT_tdxHandleToGameMaterial *)GAM_fn_d_p_vWideNewPointers(xList, ulNb, &d_p_vOld);
    if (d_hMaterial == NULL)
        return (GMT_tdxHandleToGameMaterial *)d_p_vOld;
    for (ulIndex = 0; ulIndex < ulNb; ulIndex++)
        d_hMaterial[ulIndex] = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(xList + 4 * ulIndex));
    return d_hMaterial;
}

/* an array of structures: new (zeroed) or built before (*p_bNew 0) */
static void *fn_p_vStructArray(SNA_tdxWideAddress xArray, unsigned long ulBytes, unsigned long ulKind, unsigned char *p_bNew)
{
    void *p_vArray;

    *p_bNew = 0;
    if (xArray == 0)
        return NULL;
    p_vArray = SNA_fn_p_vWideFind(xArray, ulKind);
    if (p_vArray != NULL)
        return p_vArray;
    p_vArray = SNA_fn_p_vWideAlloc(xArray, ulBytes);
    if (p_vArray == NULL)
        return NULL;
    SNA_fn_bWideRemember(xArray, ulKind, p_vArray);
    *p_bNew = 1;
    return p_vArray;
}

static void fn_vReadVector(SNA_tdxWideAddress xAddress, MTH3D_tdstVector *p_stVector)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVector->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

/*----------------------------------------------------------------------------------------*/
/* sprites                                                                                 */
/*----------------------------------------------------------------------------------------*/

ACP_tdxHandleOfSprite fn_h_LoadSprite(SNA_tdxWideAddress _xSprite)
{
    GEO_tdstSprite *hSprite;
    unsigned long ulNb;

    if (_xSprite == 0)
        return NULL;
    hSprite = (GEO_tdstSprite *)SNA_fn_p_vWideFind(_xSprite, eWideKindSprite);
    if (hSprite != NULL)
        return hSprite;
    hSprite = (GEO_tdstSprite *)SNA_fn_p_vWideAlloc(_xSprite, sizeof(GEO_tdstSprite));
    if (hSprite == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xSprite, eWideKindSprite, hSprite);
    hSprite->xNbSprites = fn_xReadIndex(_xSprite + C_ulSpriteNbSprites);
    ulNb = fn_ulCount(hSprite->xNbSprites);
    hSprite->d_xSpriteDrawMode = GAM_fn_d_wWideLoadIndices(SNA_fn_xWideReadPointer(_xSprite + C_ulSpriteDrawMode), ulNb);
    hSprite->d_xThresholds = GAM_fn_d_fWideLoadReals(SNA_fn_xWideReadPointer(_xSprite + C_ulSpriteThresholds), ulNb);
    hSprite->d_xSizeOfSprite = (MTH2D_tdstVector *)GAM_fn_d_fWideLoadReals(
        SNA_fn_xWideReadPointer(_xSprite + C_ulSpriteSizeOfSprite), 2 * ulNb);
    hSprite->d_xDisplacementOfSprite = (MTH2D_tdstVector *)GAM_fn_d_fWideLoadReals(
        SNA_fn_xWideReadPointer(_xSprite + C_ulSpriteDisplacementOfSprite), 2 * ulNb);
    hSprite->d_hMaterial = fn_d_hLoadGameMaterials(SNA_fn_xWideReadPointer(_xSprite + C_ulSpriteMaterial), ulNb);
    return hSprite;
}

static GEO_tdstIndexedSprite *fn_d_stLoadIndexedSprites(SNA_tdxWideAddress xList, unsigned long ulNb)
{
    GEO_tdstIndexedSprite *d_stSprite;
    SNA_tdxWideAddress xOne;
    unsigned char bNew;
    unsigned long ulIndex;

    d_stSprite = (GEO_tdstIndexedSprite *)fn_p_vStructArray(xList, ulNb * sizeof(GEO_tdstIndexedSprite),
                                                            eWideKindIndexedSprites, &bNew);
    for (ulIndex = 0; bNew && ulIndex < ulNb; ulIndex++)
    {
        xOne = xList + C_ulSizeofIndexedSprite * ulIndex;
        d_stSprite[ulIndex].hSprite = fn_h_LoadSprite(SNA_fn_xWideReadPointer(xOne + C_ulIndexedSpriteSprite));
        d_stSprite[ulIndex].stSize.xX = SNA_fn_fWideReadFloat(xOne + C_ulIndexedSpriteSize);
        d_stSprite[ulIndex].stSize.xY = SNA_fn_fWideReadFloat(xOne + C_ulIndexedSpriteSize + 4);
        fn_vReadVector(xOne + C_ulIndexedSpriteAxe, &d_stSprite[ulIndex].stAxe);
        d_stSprite[ulIndex].stUVpos.xU = SNA_fn_fWideReadFloat(xOne + C_ulIndexedSpriteUVpos);
        d_stSprite[ulIndex].stUVpos.xV = SNA_fn_fWideReadFloat(xOne + C_ulIndexedSpriteUVpos + 4);
        d_stSprite[ulIndex].stUVsize.xU = SNA_fn_fWideReadFloat(xOne + C_ulIndexedSpriteUVsize);
        d_stSprite[ulIndex].stUVsize.xV = SNA_fn_fWideReadFloat(xOne + C_ulIndexedSpriteUVsize + 4);
        d_stSprite[ulIndex].xCenterPoint = fn_xReadIndex(xOne + C_ulIndexedSpriteCenterPoint);
    }
    return d_stSprite;
}

static GEO_tdstElementSprite *fn_h_LoadElementSprites(SNA_tdxWideAddress _xElement)
{
    GEO_tdstElementSprite *p_stElement;

    p_stElement = (GEO_tdstElementSprite *)SNA_fn_p_vWideFind(_xElement, eWideKindElementSprites);
    if (p_stElement != NULL)
        return p_stElement;
    p_stElement = (GEO_tdstElementSprite *)SNA_fn_p_vWideAlloc(_xElement, sizeof(GEO_tdstElementSprite));
    if (p_stElement == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xElement, eWideKindElementSprites, p_stElement);
    p_stElement->xNbSprites = fn_xReadIndex(_xElement + C_ulElementSpritesNbSprites);
    p_stElement->xIndexOfParallelBox = fn_xReadIndex(_xElement + C_ulElementSpritesIndexOfParallelBox);
    p_stElement->cFastDraw = (signed char)SNA_fn_ucWideReadByte(_xElement + C_ulElementSpritesFastDraw);
    p_stElement->d_stListOfSprites = fn_d_stLoadIndexedSprites(
        SNA_fn_xWideReadPointer(_xElement + C_ulElementSpritesSprites), fn_ulCount(p_stElement->xNbSprites));
    return p_stElement;
}

/*----------------------------------------------------------------------------------------*/
/* indexed triangles, spheres, cones                                                       */
/*----------------------------------------------------------------------------------------*/

static GEO_tdstElementIndexedTriangles *fn_h_LoadElementIndexedTriangles(SNA_tdxWideAddress _xElement)
{
    GEO_tdstElementIndexedTriangles *p_stElement;
    unsigned long ulNbFaces;

    p_stElement = (GEO_tdstElementIndexedTriangles *)SNA_fn_p_vWideFind(_xElement, eWideKindElementIndexedTriangles);
    if (p_stElement != NULL)
        return p_stElement;
    p_stElement = (GEO_tdstElementIndexedTriangles *)SNA_fn_p_vWideAlloc(_xElement, sizeof(GEO_tdstElementIndexedTriangles));
    if (p_stElement == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xElement, eWideKindElementIndexedTriangles, p_stElement);
    p_stElement->hMaterial = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(_xElement + C_ulIndexedTrianglesMaterial));
    p_stElement->xNbFaces = fn_xReadIndex(_xElement + C_ulIndexedTrianglesNbFaces);
    p_stElement->xNbElementUV = fn_xReadIndex(_xElement + C_ulIndexedTrianglesNbElementUV);
    p_stElement->xNumberOfIndexsUsed = fn_xReadIndex(_xElement + C_ulIndexedTrianglesNumberOfIndexsUsed);
    p_stElement->xIndexOfParallelBox = fn_xReadIndex(_xElement + C_ulIndexedTrianglesIndexOfParallelBox);
    ulNbFaces = fn_ulCount(p_stElement->xNbFaces);
    p_stElement->d_stListOfFacesTripled = (GEO_tdstTripledIndex *)GAM_fn_d_wWideLoadIndices(
        SNA_fn_xWideReadPointer(_xElement + C_ulIndexedTrianglesFacesTripled), 3 * ulNbFaces);
    p_stElement->d_stListOfFacesTripledIndexUV = (GEO_tdstTripledIndex *)GAM_fn_d_wWideLoadIndices(
        SNA_fn_xWideReadPointer(_xElement + C_ulIndexedTrianglesFacesTripledIndexUV), 3 * ulNbFaces);
    p_stElement->d_stListOfFacesNormals = (MTH3D_tdstVector *)GAM_fn_d_fWideLoadReals(
        SNA_fn_xWideReadPointer(_xElement + C_ulIndexedTrianglesFacesNormals), 3 * ulNbFaces);
    p_stElement->d_stListOfElementUV = (ACP_tdst2DUVValues *)GAM_fn_d_fWideLoadReals(
        SNA_fn_xWideReadPointer(_xElement + C_ulIndexedTrianglesElementUV), 2 * fn_ulCount(p_stElement->xNbElementUV));
    p_stElement->d_stListOfIndexUsedByThisElement = GAM_fn_d_wWideLoadIndices(
        SNA_fn_xWideReadPointer(_xElement + C_ulIndexedTrianglesIndexUsed), fn_ulCount(p_stElement->xNumberOfIndexsUsed));
    return p_stElement;
}

static GEO_tdstElementSpheres *fn_h_LoadElementSpheres(SNA_tdxWideAddress _xElement)
{
    GEO_tdstElementSpheres *p_stElement;
    GEO_tdstIndexedSphere *d_stSphere;
    SNA_tdxWideAddress xList;
    SNA_tdxWideAddress xOne;
    unsigned char bNew;
    unsigned long ulIndex;

    p_stElement = (GEO_tdstElementSpheres *)SNA_fn_p_vWideFind(_xElement, eWideKindElementSpheres);
    if (p_stElement != NULL)
        return p_stElement;
    p_stElement = (GEO_tdstElementSpheres *)SNA_fn_p_vWideAlloc(_xElement, sizeof(GEO_tdstElementSpheres));
    if (p_stElement == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xElement, eWideKindElementSpheres, p_stElement);
    p_stElement->xNbSpheres = fn_xReadIndex(_xElement + C_ulElementSpheresNbSpheres);
    p_stElement->xIndexOfParallelBox = fn_xReadIndex(_xElement + C_ulElementSpheresIndexOfParallelBox);
    xList = SNA_fn_xWideReadPointer(_xElement + C_ulElementSpheresSpheres);
    d_stSphere = (GEO_tdstIndexedSphere *)fn_p_vStructArray(
        xList, fn_ulCount(p_stElement->xNbSpheres) * sizeof(GEO_tdstIndexedSphere), eWideKindIndexedSpheres, &bNew);
    p_stElement->d_stListOfSpheres = d_stSphere;
    for (ulIndex = 0; bNew && ulIndex < fn_ulCount(p_stElement->xNbSpheres); ulIndex++)
    {
        xOne = xList + C_ulSizeofIndexedSphere * ulIndex;
        d_stSphere[ulIndex].xRadius = SNA_fn_fWideReadFloat(xOne + C_ulIndexedSphereRadius);
        d_stSphere[ulIndex].hMaterial = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(xOne + C_ulIndexedSphereMaterial));
        d_stSphere[ulIndex].xCenterPoint = fn_xReadIndex(xOne + C_ulIndexedSphereCenterPoint);
    }
    return p_stElement;
}

static GEO_tdstElementCones *fn_h_LoadElementCones(SNA_tdxWideAddress _xElement)
{
    GEO_tdstElementCones *p_stElement;
    GEO_tdstIndexedCone *d_stCone;
    SNA_tdxWideAddress xList;
    SNA_tdxWideAddress xOne;
    unsigned char bNew;
    unsigned long ulIndex;

    p_stElement = (GEO_tdstElementCones *)SNA_fn_p_vWideFind(_xElement, eWideKindElementCones);
    if (p_stElement != NULL)
        return p_stElement;
    p_stElement = (GEO_tdstElementCones *)SNA_fn_p_vWideAlloc(_xElement, sizeof(GEO_tdstElementCones));
    if (p_stElement == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xElement, eWideKindElementCones, p_stElement);
    p_stElement->xNbCones = fn_xReadIndex(_xElement + C_ulElementConesNbCones);
    p_stElement->xIndexOfParallelBox = fn_xReadIndex(_xElement + C_ulElementConesIndexOfParallelBox);
    xList = SNA_fn_xWideReadPointer(_xElement + C_ulElementConesCones);
    d_stCone = (GEO_tdstIndexedCone *)fn_p_vStructArray(
        xList, fn_ulCount(p_stElement->xNbCones) * sizeof(GEO_tdstIndexedCone), eWideKindIndexedCones, &bNew);
    p_stElement->d_stListOfCones = d_stCone;
    for (ulIndex = 0; bNew && ulIndex < fn_ulCount(p_stElement->xNbCones); ulIndex++)
    {
        xOne = xList + C_ulSizeofIndexedCone * ulIndex;
        d_stCone[ulIndex].xTopPoint = fn_xReadIndex(xOne + C_ulIndexedConeTopPoint);
        d_stCone[ulIndex].xBasePoint = fn_xReadIndex(xOne + C_ulIndexedConeBasePoint);
        d_stCone[ulIndex].xBaseRadius = SNA_fn_fWideReadFloat(xOne + C_ulIndexedConeBaseRadius);
        d_stCone[ulIndex].hMaterial = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(xOne + C_ulIndexedConeMaterial));
    }
    return p_stElement;
}

static GEO_tdstElementAlignedBoxes *fn_h_LoadElementAlignedBoxes(SNA_tdxWideAddress _xElement)
{
    GEO_tdstElementAlignedBoxes *p_stElement;
    GEO_tdstIndexedAlignedBox *d_stAlignedBox;
    SNA_tdxWideAddress xList;
    SNA_tdxWideAddress xOne;
    unsigned char bNew;
    unsigned long ulIndex;

    p_stElement = (GEO_tdstElementAlignedBoxes *)SNA_fn_p_vWideFind(_xElement, eWideKindElementAlignedBoxes);
    if (p_stElement != NULL)
        return p_stElement;
    p_stElement = (GEO_tdstElementAlignedBoxes *)SNA_fn_p_vWideAlloc(_xElement, sizeof(GEO_tdstElementAlignedBoxes));
    if (p_stElement == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xElement, eWideKindElementAlignedBoxes, p_stElement);
    p_stElement->xNbAlignedBoxes = fn_xReadIndex(_xElement + C_ulElementAlignedBoxesNbAlignedBoxes);
    p_stElement->xIndexOfParallelBox = fn_xReadIndex(_xElement + C_ulElementAlignedBoxesIndexOfParallelBox);
    xList = SNA_fn_xWideReadPointer(_xElement + C_ulElementAlignedBoxesAlignedBoxes);
    d_stAlignedBox = (GEO_tdstIndexedAlignedBox *)fn_p_vStructArray(
        xList, fn_ulCount(p_stElement->xNbAlignedBoxes) * sizeof(GEO_tdstIndexedAlignedBox), eWideKindIndexedAlignedBoxes,
        &bNew);
    p_stElement->d_stListOfAlignedBoxes = d_stAlignedBox;
    for (ulIndex = 0; bNew && ulIndex < fn_ulCount(p_stElement->xNbAlignedBoxes); ulIndex++)
    {
        xOne = xList + C_ulSizeofIndexedAlignedBox * ulIndex;
        d_stAlignedBox[ulIndex].xMinPoint = fn_xReadIndex(xOne + C_ulIndexedAlignedBoxMinPoint);
        d_stAlignedBox[ulIndex].xMaxPoint = fn_xReadIndex(xOne + C_ulIndexedAlignedBoxMaxPoint);
        d_stAlignedBox[ulIndex].hMaterial =
            fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(xOne + C_ulIndexedAlignedBoxMaterial));
    }
    return p_stElement;
}

static GEO_tdstElementPoints *fn_h_LoadElementPoints(SNA_tdxWideAddress _xElement)
{
    GEO_tdstElementPoints *p_stElement;

    p_stElement = (GEO_tdstElementPoints *)SNA_fn_p_vWideFind(_xElement, eWideKindElementPoints);
    if (p_stElement != NULL)
        return p_stElement;
    p_stElement = (GEO_tdstElementPoints *)SNA_fn_p_vWideAlloc(_xElement, sizeof(GEO_tdstElementPoints));
    if (p_stElement == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xElement, eWideKindElementPoints, p_stElement);
    p_stElement->xFatness = SNA_fn_fWideReadFloat(_xElement + C_ulElementPointsFatness);
    p_stElement->hMaterial = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(_xElement + C_ulElementPointsMaterial));
    p_stElement->xNbPoints = fn_xReadIndex(_xElement + C_ulElementPointsNbPoints);
    p_stElement->xIndexOfParallelBox = fn_xReadIndex(_xElement + C_ulElementPointsIndexOfParallelBox);
    p_stElement->d_xListOfPointIndex = GAM_fn_d_wWideLoadIndices(
        SNA_fn_xWideReadPointer(_xElement + C_ulElementPointsListOfPointIndex), fn_ulCount(p_stElement->xNbPoints));
    return p_stElement;
}

/* an element by its type: the types the images hold; NULL for the others (deferred) */
static void *fn_p_vLoadElement(ACP_tdxIndex xType, SNA_tdxWideAddress xElement)
{
    if (xElement == 0)
        return NULL;
    switch (xType)
    {
    case GEO_C_xElementIndexedTriangles:
        return fn_h_LoadElementIndexedTriangles(xElement);
    case GEO_C_xElementSprites:
        return fn_h_LoadElementSprites(xElement);
    case GEO_C_xElementSpheres:
        return fn_h_LoadElementSpheres(xElement);
    case GEO_C_xElementCones:
        return fn_h_LoadElementCones(xElement);
    case GEO_C_xElementAlignedBoxes:
        return fn_h_LoadElementAlignedBoxes(xElement);
    case GEO_C_xElementPoints:
        return fn_h_LoadElementPoints(xElement);
    default:
        return NULL;
    }
}

/* the memo's kind of an element type, eWideKindNone for the deferred types */
static unsigned long fn_ulElementKind(ACP_tdxIndex xType)
{
    switch (xType)
    {
    case GEO_C_xElementIndexedTriangles:
        return eWideKindElementIndexedTriangles;
    case GEO_C_xElementSprites:
        return eWideKindElementSprites;
    case GEO_C_xElementSpheres:
        return eWideKindElementSpheres;
    case GEO_C_xElementCones:
        return eWideKindElementCones;
    case GEO_C_xElementAlignedBoxes:
        return eWideKindElementAlignedBoxes;
    case GEO_C_xElementPoints:
        return eWideKindElementPoints;
    default:
        return eWideKindNone;
    }
}

/*----------------------------------------------------------------------------------------*/
/* the geometric object                                                                    */
/*----------------------------------------------------------------------------------------*/

ACP_tdxHandleOfObject fn_h_LoadGeometricObject(SNA_tdxWideAddress _xGeometricObject)
{
    GEO_tdstGeometricObject *hObject;
    SNA_tdxWideAddress xList;
    void **d_p_vElement;
    void **d_p_vOld;
    unsigned long ulNbPoints;
    unsigned long ulNbElements;
    unsigned long ulNbEdges;
    unsigned long ulIndex;

    if (_xGeometricObject == 0)
        return NULL;
    hObject = (GEO_tdstGeometricObject *)SNA_fn_p_vWideFind(_xGeometricObject, eWideKindGeometricObject);
    if (hObject != NULL)
        return hObject;
    hObject = (GEO_tdstGeometricObject *)SNA_fn_p_vWideAlloc(_xGeometricObject, sizeof(GEO_tdstGeometricObject));
    if (hObject == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xGeometricObject, eWideKindGeometricObject, hObject);

    hObject->ulType = SNA_fn_ulWideReadDword(_xGeometricObject + C_ulGeometricObjectType);
    hObject->xNbPoints = fn_xReadIndex(_xGeometricObject + C_ulGeometricObjectNbPoints);
    hObject->xNbElements = fn_xReadIndex(_xGeometricObject + C_ulGeometricObjectNbElements);
    hObject->xNbEdges = fn_xReadIndex(_xGeometricObject + C_ulGeometricObjectNbEdges);
    hObject->xNbParallelBoxes = fn_xReadIndex(_xGeometricObject + C_ulGeometricObjectNbParallelBoxes);
    hObject->xBoudingSphereRadius = SNA_fn_fWideReadFloat(_xGeometricObject + C_ulGeometricObjectSphereRadius);
    fn_vReadVector(_xGeometricObject + C_ulGeometricObjectSphereCenter, &hObject->xBoudingSphereCenter);
    ulNbPoints = fn_ulCount(hObject->xNbPoints);
    ulNbElements = fn_ulCount(hObject->xNbElements);
    ulNbEdges = fn_ulCount(hObject->xNbEdges);

    /* the points */
    hObject->d_stListOfPoints = (MTH3D_tdstVector *)GAM_fn_d_fWideLoadReals(
        SNA_fn_xWideReadPointer(_xGeometricObject + C_ulGeometricObjectPoints), 3 * ulNbPoints);
    hObject->d_stListOfPointsNormals = (MTH3D_tdstVector *)GAM_fn_d_fWideLoadReals(
        SNA_fn_xWideReadPointer(_xGeometricObject + C_ulGeometricObjectPointsNormals), 3 * ulNbPoints);
    hObject->d_hListOfPointsMaterial = fn_d_hLoadGameMaterials(
        SNA_fn_xWideReadPointer(_xGeometricObject + C_ulGeometricObjectPointsMaterial), ulNbPoints);
    /* the points' received light intensities: deferred (null in every image) */

    /* the elements: the types copied, each element by its type */
    hObject->d_xListOfElementsTypes = GAM_fn_d_wWideLoadIndices(
        SNA_fn_xWideReadPointer(_xGeometricObject + C_ulGeometricObjectElementsTypes), ulNbElements);
    xList = SNA_fn_xWideReadPointer(_xGeometricObject + C_ulGeometricObjectElements);
    d_p_vElement = GAM_fn_d_p_vWideNewPointers(xList, ulNbElements, &d_p_vOld);
    hObject->d_stListOfElements = d_p_vElement != NULL ? d_p_vElement : d_p_vOld;
    for (ulIndex = 0; d_p_vElement != NULL && hObject->d_xListOfElementsTypes != NULL && ulIndex < ulNbElements; ulIndex++)
        d_p_vElement[ulIndex] = fn_p_vLoadElement(hObject->d_xListOfElementsTypes[ulIndex],
                                                  SNA_fn_xWideReadPointer(xList + 4 * ulIndex));
    hObject->p_stOctree = COL_fn_p_stWideLoadOctree(
        SNA_fn_xWideReadPointer(_xGeometricObject + C_ulGeometricObjectOctree), (long)ulNbElements);

    /* the edges */
    /* two indices per edge (GEO_tdstDoubledIndex) */
    hObject->d_stListOfEdges = (GEO_tdstDoubledIndex *)GAM_fn_d_wWideLoadIndices(
        SNA_fn_xWideReadPointer(_xGeometricObject + C_ulGeometricObjectEdges), C_ulNbIndicesPerEdge * ulNbEdges);
    hObject->d_hListOfEdgesMaterial = fn_d_hLoadGameMaterials(
        SNA_fn_xWideReadPointer(_xGeometricObject + C_ulGeometricObjectEdgesMaterial), ulNbEdges);
    /* the parallel boxes: deferred (null in every image) */
    /* the elements' GPU twins when the bound driver keeps them: the console's platform
       elements, made at load (GLI/GLI_hwdrv.c) */
    GLI_fn_vHwLoadGeometricObject(hObject, xList);
    return hObject;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GEO_fn_vWideCheckGeometricObject(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstGeometricObject *p_stN = (GEO_tdstGeometricObject *)_p_vNative;
    GEO_tdstGeometricObject *p_stE = (GEO_tdstGeometricObject *)_p_vEngine;
    unsigned long ulKind;
    ACP_tdxIndex xIndex;

    GAM_M_vWideCheckValue(p_stN, p_stE, ulType);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbPoints);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbElements);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbEdges);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbParallelBoxes);
    GAM_M_vWideCheckValue(p_stN, p_stE, xBoudingSphereRadius);
    GAM_M_vWideCheckValue(p_stN, p_stE, xBoudingSphereCenter);
    GAM_M_vWideCheckDeferred(p_stE, d_stListOfPointsReceivedLightIntensity);
    GAM_M_vWideCheckDeferred(p_stE, d_stListOfParallelBoxes);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stOctree, eWideKindOctree);
    if (p_stN->xNbPoints != p_stE->xNbPoints || p_stN->xNbElements != p_stE->xNbElements
        || p_stN->xNbEdges != p_stE->xNbEdges)
        return;
    GAM_M_vWideCheckArray(p_stN, p_stE, d_stListOfPoints, fn_ulCount(p_stE->xNbPoints), eWideKindReals);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_stListOfPointsNormals, fn_ulCount(p_stE->xNbPoints), eWideKindReals);
    GAM_M_vWideCheckPointers(p_stN, p_stE, d_hListOfPointsMaterial, fn_ulCount(p_stE->xNbPoints), eWideKindGameMaterial);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_xListOfElementsTypes, fn_ulCount(p_stE->xNbElements), eWideKindIndices);
    GAM_fn_vWideCheckArray(p_stN->d_stListOfEdges, p_stE->d_stListOfEdges,
                           fn_ulCount(p_stE->xNbEdges) * C_ulNbIndicesPerEdge * sizeof(ACP_tdxIndex), eWideKindIndices,
                           "d_stListOfEdges");
    GAM_M_vWideCheckPointers(p_stN, p_stE, d_hListOfEdgesMaterial, fn_ulCount(p_stE->xNbEdges), eWideKindGameMaterial);
    /* the octree's element bases: one per element (the octree checks their pointer) */
    if (p_stN->p_stOctree != NULL && p_stE->p_stOctree != NULL && p_stE->p_stOctree->d_xElementBasesTable != NULL
        && p_stN->p_stOctree->d_xElementBasesTable != NULL)
        GAM_fn_vWideCheckField((unsigned char)(memcmp(p_stN->p_stOctree->d_xElementBasesTable,
                                                      p_stE->p_stOctree->d_xElementBasesTable,
                                                      fn_ulCount(p_stE->xNbElements) * sizeof(COL_tdxFaceIndexDouble)) == 0),
                               "p_stOctree->d_xElementBasesTable[]");
    /* the elements: by the engine's types; the deferred types counted */
    GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer((void *)p_stN->d_stListOfElements, (void *)p_stE->d_stListOfElements,
                                                   eWideKindPointerList), "d_stListOfElements");
    if (p_stN->d_stListOfElements == NULL || p_stE->d_stListOfElements == NULL || p_stE->d_xListOfElementsTypes == NULL)
        return;
    for (xIndex = 0; xIndex < p_stE->xNbElements; xIndex++)
    {
        ulKind = fn_ulElementKind(p_stE->d_xListOfElementsTypes[xIndex]);
        if (ulKind == eWideKindNone)
            GAM_fn_vWideCheckDeferred(p_stE->d_stListOfElements[xIndex], "d_stListOfElements[]");
        else
            GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(p_stN->d_stListOfElements[xIndex],
                                                           p_stE->d_stListOfElements[xIndex], ulKind),
                                   "d_stListOfElements[]");
    }
}

void GEO_fn_vWideCheckElementIndexedTriangles(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstElementIndexedTriangles *p_stN = (GEO_tdstElementIndexedTriangles *)_p_vNative;
    GEO_tdstElementIndexedTriangles *p_stE = (GEO_tdstElementIndexedTriangles *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hMaterial, eWideKindGameMaterial);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbFaces);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbElementUV);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNumberOfIndexsUsed);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIndexOfParallelBox);
    if (p_stN->xNbFaces != p_stE->xNbFaces || p_stN->xNbElementUV != p_stE->xNbElementUV
        || p_stN->xNumberOfIndexsUsed != p_stE->xNumberOfIndexsUsed)
        return;
    GAM_M_vWideCheckArray(p_stN, p_stE, d_stListOfFacesTripled, fn_ulCount(p_stE->xNbFaces), eWideKindIndices);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_stListOfFacesTripledIndexUV, fn_ulCount(p_stE->xNbFaces), eWideKindIndices);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_stListOfFacesNormals, fn_ulCount(p_stE->xNbFaces), eWideKindReals);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_stListOfElementUV, fn_ulCount(p_stE->xNbElementUV), eWideKindReals);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_stListOfIndexUsedByThisElement, fn_ulCount(p_stE->xNumberOfIndexsUsed),
                          eWideKindIndices);
}

void GEO_fn_vWideCheckElementSprites(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstElementSprite *p_stN = (GEO_tdstElementSprite *)_p_vNative;
    GEO_tdstElementSprite *p_stE = (GEO_tdstElementSprite *)_p_vEngine;
    GEO_tdstIndexedSprite *p_stSpriteN;
    GEO_tdstIndexedSprite *p_stSpriteE;
    ACP_tdxIndex xIndex;

    GAM_M_vWideCheckValue(p_stN, p_stE, xNbSprites);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIndexOfParallelBox);
    GAM_M_vWideCheckValue(p_stN, p_stE, cFastDraw);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_stListOfSprites, eWideKindIndexedSprites);
    if (p_stN->xNbSprites != p_stE->xNbSprites || p_stN->d_stListOfSprites == NULL || p_stE->d_stListOfSprites == NULL)
        return;
    for (xIndex = 0; xIndex < p_stE->xNbSprites; xIndex++)
    {
        p_stSpriteN = p_stN->d_stListOfSprites + xIndex;
        p_stSpriteE = p_stE->d_stListOfSprites + xIndex;
        GAM_M_vWideCheckPointer(p_stSpriteN, p_stSpriteE, hSprite, eWideKindSprite);
        GAM_M_vWideCheckValue(p_stSpriteN, p_stSpriteE, stSize);
        GAM_M_vWideCheckValue(p_stSpriteN, p_stSpriteE, stAxe);
        GAM_M_vWideCheckValue(p_stSpriteN, p_stSpriteE, stUVpos);
        GAM_M_vWideCheckValue(p_stSpriteN, p_stSpriteE, stUVsize);
        GAM_M_vWideCheckValue(p_stSpriteN, p_stSpriteE, xCenterPoint);
    }
}

void GEO_fn_vWideCheckSprite(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstSprite *p_stN = (GEO_tdstSprite *)_p_vNative;
    GEO_tdstSprite *p_stE = (GEO_tdstSprite *)_p_vEngine;
    unsigned long ulNb;

    GAM_M_vWideCheckValue(p_stN, p_stE, xNbSprites);
    if (p_stN->xNbSprites != p_stE->xNbSprites)
        return;
    ulNb = fn_ulCount(p_stE->xNbSprites);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_xSpriteDrawMode, ulNb, eWideKindIndices);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_xThresholds, ulNb, eWideKindReals);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_xSizeOfSprite, ulNb, eWideKindReals);
    GAM_M_vWideCheckArray(p_stN, p_stE, d_xDisplacementOfSprite, ulNb, eWideKindReals);
    GAM_M_vWideCheckPointers(p_stN, p_stE, d_hMaterial, ulNb, eWideKindGameMaterial);
}

void GEO_fn_vWideCheckElementSpheres(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstElementSpheres *p_stN = (GEO_tdstElementSpheres *)_p_vNative;
    GEO_tdstElementSpheres *p_stE = (GEO_tdstElementSpheres *)_p_vEngine;
    GEO_tdstIndexedSphere *p_stSphereN;
    GEO_tdstIndexedSphere *p_stSphereE;
    ACP_tdxIndex xIndex;

    GAM_M_vWideCheckValue(p_stN, p_stE, xNbSpheres);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIndexOfParallelBox);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_stListOfSpheres, eWideKindIndexedSpheres);
    if (p_stN->xNbSpheres != p_stE->xNbSpheres || p_stN->d_stListOfSpheres == NULL || p_stE->d_stListOfSpheres == NULL)
        return;
    for (xIndex = 0; xIndex < p_stE->xNbSpheres; xIndex++)
    {
        p_stSphereN = p_stN->d_stListOfSpheres + xIndex;
        p_stSphereE = p_stE->d_stListOfSpheres + xIndex;
        GAM_M_vWideCheckValue(p_stSphereN, p_stSphereE, xRadius);
        GAM_M_vWideCheckPointer(p_stSphereN, p_stSphereE, hMaterial, eWideKindGameMaterial);
        GAM_M_vWideCheckValue(p_stSphereN, p_stSphereE, xCenterPoint);
    }
}

void GEO_fn_vWideCheckElementCones(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstElementCones *p_stN = (GEO_tdstElementCones *)_p_vNative;
    GEO_tdstElementCones *p_stE = (GEO_tdstElementCones *)_p_vEngine;
    GEO_tdstIndexedCone *p_stConeN;
    GEO_tdstIndexedCone *p_stConeE;
    ACP_tdxIndex xIndex;

    GAM_M_vWideCheckValue(p_stN, p_stE, xNbCones);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIndexOfParallelBox);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_stListOfCones, eWideKindIndexedCones);
    if (p_stN->xNbCones != p_stE->xNbCones || p_stN->d_stListOfCones == NULL || p_stE->d_stListOfCones == NULL)
        return;
    for (xIndex = 0; xIndex < p_stE->xNbCones; xIndex++)
    {
        p_stConeN = p_stN->d_stListOfCones + xIndex;
        p_stConeE = p_stE->d_stListOfCones + xIndex;
        GAM_M_vWideCheckValue(p_stConeN, p_stConeE, xTopPoint);
        GAM_M_vWideCheckValue(p_stConeN, p_stConeE, xBasePoint);
        GAM_M_vWideCheckValue(p_stConeN, p_stConeE, xBaseRadius);
        GAM_M_vWideCheckPointer(p_stConeN, p_stConeE, hMaterial, eWideKindGameMaterial);
    }
}

void GEO_fn_vWideCheckElementAlignedBoxes(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstElementAlignedBoxes *p_stN = (GEO_tdstElementAlignedBoxes *)_p_vNative;
    GEO_tdstElementAlignedBoxes *p_stE = (GEO_tdstElementAlignedBoxes *)_p_vEngine;
    GEO_tdstIndexedAlignedBox *p_stAlignedBoxN;
    GEO_tdstIndexedAlignedBox *p_stAlignedBoxE;
    ACP_tdxIndex xIndex;

    GAM_M_vWideCheckValue(p_stN, p_stE, xNbAlignedBoxes);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIndexOfParallelBox);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_stListOfAlignedBoxes, eWideKindIndexedAlignedBoxes);
    if (p_stN->xNbAlignedBoxes != p_stE->xNbAlignedBoxes || p_stN->d_stListOfAlignedBoxes == NULL
        || p_stE->d_stListOfAlignedBoxes == NULL)
        return;
    for (xIndex = 0; xIndex < p_stE->xNbAlignedBoxes; xIndex++)
    {
        p_stAlignedBoxN = p_stN->d_stListOfAlignedBoxes + xIndex;
        p_stAlignedBoxE = p_stE->d_stListOfAlignedBoxes + xIndex;
        GAM_M_vWideCheckValue(p_stAlignedBoxN, p_stAlignedBoxE, xMinPoint);
        GAM_M_vWideCheckValue(p_stAlignedBoxN, p_stAlignedBoxE, xMaxPoint);
        GAM_M_vWideCheckPointer(p_stAlignedBoxN, p_stAlignedBoxE, hMaterial, eWideKindGameMaterial);
    }
}

void GEO_fn_vWideCheckElementPoints(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstElementPoints *p_stN = (GEO_tdstElementPoints *)_p_vNative;
    GEO_tdstElementPoints *p_stE = (GEO_tdstElementPoints *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, xFatness);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hMaterial, eWideKindGameMaterial);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbPoints);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIndexOfParallelBox);
    GAM_fn_vWideCheckArray(p_stN->d_xListOfPointIndex, p_stE->d_xListOfPointIndex,
                           fn_ulCount(p_stE->xNbPoints) * sizeof(ACP_tdxIndex), eWideKindIndices, "d_xListOfPointIndex");
}
