/*
 =======================================================================================
  Name        : WideOct.c
  Description : level data for targets with wide pointers: the geometric objects' octrees,
                built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data")

  The original engine's console builds a ZDR's octree when it loads the collide set
  (COL_fn_bCreateOctree); the PC's image holds it, so it is copied: the octree, its nodes, their
  child lists (8 nodes) and face index lists, and the element bases (one index per element of
  the geometric object). A face index list is a count (2 bytes), then per face an element index
  and a face index, each one byte below 0x80 or two bytes (big-endian, top bit set); its length
  is decoded, the bytes copied as they are.
 =======================================================================================
 */

#include <string.h>

#include "GEO.h"
#include "COL/COL.h"
#include "GAM/Specif/WideLoad.h"

/* COL_tdstOctree, retail layout (0x24 bytes) */
#define C_ulOctreeRoot                  0x00
#define C_ulOctreeNbFaces               0x04
#define C_ulOctreeElementBasesTable     0x08
#define C_ulOctreeMinBoundingBox        0x0C
#define C_ulOctreeMaxBoundingBox        0x18

/* COL_tdstOctreeNode, retail layout (0x20 bytes) */
#define C_ulOctreeNodeMinPart           0x00
#define C_ulOctreeNodeMaxPart           0x0C
#define C_ulOctreeNodeChildList         0x18
#define C_ulOctreeNodeFaceIndexList     0x1C

/* a node's child list */
#define C_ulOctreeNbChildren            8

/* a face index list: the count, then the indices */
#define C_ulFaceIndexListCount          2
#define C_ucFaceIndexTwoBytes           0x80

static void fn_vReadVector(SNA_tdxWideAddress xAddress, MTH3D_tdstVector *p_stVector)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVector->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

/* the length of a face index list in the image */
static unsigned long fn_ulFaceIndexListLength(SNA_tdxWideAddress xList)
{
    unsigned long ulNbIndices = 2 * (unsigned long)SNA_fn_uwWideReadWord(xList);
    unsigned long ulLength = C_ulFaceIndexListCount;
    unsigned long ulIndex;

    for (ulIndex = 0; ulIndex < ulNbIndices; ulIndex++)
        ulLength += (SNA_fn_ucWideReadByte(xList + ulLength) & C_ucFaceIndexTwoBytes) ? 2 : 1;
    return ulLength;
}

/* the same, of a copied list */
static unsigned long fn_ulFaceIndexListBytes(const COL_tdxFaceIndex *d_xList)
{
    unsigned long ulNbIndices = 2 * ((unsigned long)d_xList[0] | ((unsigned long)d_xList[1] << 8));
    unsigned long ulLength = C_ulFaceIndexListCount;
    unsigned long ulIndex;

    for (ulIndex = 0; ulIndex < ulNbIndices; ulIndex++)
        ulLength += (d_xList[ulLength] & C_ucFaceIndexTwoBytes) ? 2 : 1;
    return ulLength;
}

static COL_tdstOctreeNode *fn_p_stLoadOctreeNode(SNA_tdxWideAddress xNode)
{
    COL_tdstOctreeNode *p_stNode;
    COL_tdstOctreeNode **d_p_stChild;
    void **d_p_vOld;
    SNA_tdxWideAddress xList;
    unsigned long ulChild;

    if (xNode == 0)
        return NULL;
    p_stNode = (COL_tdstOctreeNode *)SNA_fn_p_vWideFind(xNode, eWideKindOctreeNode);
    if (p_stNode != NULL)
        return p_stNode;
    p_stNode = (COL_tdstOctreeNode *)SNA_fn_p_vWideAlloc(xNode, sizeof(COL_tdstOctreeNode));
    if (p_stNode == NULL)
        return NULL;
    SNA_fn_bWideRemember(xNode, eWideKindOctreeNode, p_stNode);
    fn_vReadVector(xNode + C_ulOctreeNodeMinPart, &p_stNode->stMinPart);
    fn_vReadVector(xNode + C_ulOctreeNodeMaxPart, &p_stNode->stMaxPart);
    xList = SNA_fn_xWideReadPointer(xNode + C_ulOctreeNodeFaceIndexList);
    if (xList != 0)
        p_stNode->d_xFaceIndexList = GAM_fn_d_ucWideLoadBytes(xList, fn_ulFaceIndexListLength(xList), eWideKindFaceIndexList);
    xList = SNA_fn_xWideReadPointer(xNode + C_ulOctreeNodeChildList);
    d_p_stChild = (COL_tdstOctreeNode **)GAM_fn_d_p_vWideNewPointers(xList, C_ulOctreeNbChildren, &d_p_vOld);
    p_stNode->p_pstChildList = d_p_stChild != NULL ? d_p_stChild : (COL_tdstOctreeNode **)d_p_vOld;
    for (ulChild = 0; d_p_stChild != NULL && ulChild < C_ulOctreeNbChildren; ulChild++)
        d_p_stChild[ulChild] = fn_p_stLoadOctreeNode(SNA_fn_xWideReadPointer(xList + 4 * ulChild));
    return p_stNode;
}

struct COL_tdstOctree_ *COL_fn_p_stWideLoadOctree(SNA_tdxWideAddress _xOctree, long _lNbElements)
{
    struct COL_tdstOctree_ *p_stOctree;

    if (_xOctree == 0)
        return NULL;
    p_stOctree = (struct COL_tdstOctree_ *)SNA_fn_p_vWideFind(_xOctree, eWideKindOctree);
    if (p_stOctree != NULL)
        return p_stOctree;
    p_stOctree = (struct COL_tdstOctree_ *)SNA_fn_p_vWideAlloc(_xOctree, sizeof(struct COL_tdstOctree_));
    if (p_stOctree == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xOctree, eWideKindOctree, p_stOctree);
    p_stOctree->xNbFaces = (short)SNA_fn_uwWideReadWord(_xOctree + C_ulOctreeNbFaces);
    p_stOctree->d_xElementBasesTable = (COL_tdxFaceIndexDouble *)GAM_fn_d_wWideLoadIndices(
        SNA_fn_xWideReadPointer(_xOctree + C_ulOctreeElementBasesTable), _lNbElements > 0 ? (unsigned long)_lNbElements : 0);
    fn_vReadVector(_xOctree + C_ulOctreeMinBoundingBox, &p_stOctree->stMinBoundingBox);
    fn_vReadVector(_xOctree + C_ulOctreeMaxBoundingBox, &p_stOctree->stMaxBoundingBox);
    p_stOctree->p_stOctreeRoot = fn_p_stLoadOctreeNode(SNA_fn_xWideReadPointer(_xOctree + C_ulOctreeRoot));
    return p_stOctree;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check (the element bases' contents with the geometric object, which counts them) */
/*----------------------------------------------------------------------------------------*/

void COL_fn_vWideCheckOctree(void *_p_vNative, void *_p_vEngine)
{
    struct COL_tdstOctree_ *p_stN = (struct COL_tdstOctree_ *)_p_vNative;
    struct COL_tdstOctree_ *p_stE = (struct COL_tdstOctree_ *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stOctreeRoot, eWideKindOctreeNode);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNbFaces);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_xElementBasesTable, eWideKindIndices);
    GAM_M_vWideCheckValue(p_stN, p_stE, stMinBoundingBox);
    GAM_M_vWideCheckValue(p_stN, p_stE, stMaxBoundingBox);
}

void COL_fn_vWideCheckOctreeNode(void *_p_vNative, void *_p_vEngine)
{
    COL_tdstOctreeNode *p_stN = (COL_tdstOctreeNode *)_p_vNative;
    COL_tdstOctreeNode *p_stE = (COL_tdstOctreeNode *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, stMinPart);
    GAM_M_vWideCheckValue(p_stN, p_stE, stMaxPart);
    GAM_M_vWideCheckPointers(p_stN, p_stE, p_pstChildList, C_ulOctreeNbChildren, eWideKindOctreeNode);
    GAM_fn_vWideCheckArray(p_stN->d_xFaceIndexList, p_stE->d_xFaceIndexList,
                           p_stE->d_xFaceIndexList != NULL ? fn_ulFaceIndexListBytes(p_stE->d_xFaceIndexList) : 0,
                           eWideKindFaceIndexList, "d_xFaceIndexList");
}


/*----------------------------------------------------------------------------------------*/
/* the tagged faces table (the original's COL/OctreeGO.c: COL_fn_vOctreeGlobalsCompute)      */
/*----------------------------------------------------------------------------------------*/

/* COL_g_lMaxNumberOfTaggedFaces: the most faces of one octree, over the octrees loaded (the
   fix's and the level's) */
static long gs_lMaxNumberOfTaggedFaces;

static long fn_lMaxNumberOfTaggedFaces(void)
{
    unsigned long ulCursor = 0;
    SNA_tdxWideAddress xAddress;
    unsigned long ulKind;
    void *p_vNative;
    long lMax = 0;

    while (SNA_fn_bWideNextMemo(&ulCursor, &xAddress, &ulKind, &p_vNative))
        if (ulKind == eWideKindOctree && ((struct COL_tdstOctree_ *)p_vNative)->xNbFaces > lMax)
            lMax = ((struct COL_tdstOctree_ *)p_vNative)->xNbFaces;
    return lMax;
}

/* the PC's image holds the table (one tag per face, the engine's): copied */
long *COL_fn_d_lWideLoadTaggedFacesTable(SNA_tdxWideAddress _xTable)
{
    long *d_lTable;
    long lFace;

    if (_xTable == 0)
        return NULL;
    d_lTable = (long *)SNA_fn_p_vWideFind(_xTable, eWideKindTaggedFaces);
    if (d_lTable != NULL)
        return d_lTable;
    gs_lMaxNumberOfTaggedFaces = fn_lMaxNumberOfTaggedFaces();
    if (gs_lMaxNumberOfTaggedFaces == 0)
        return NULL;
    d_lTable = (long *)SNA_fn_p_vWideAlloc(_xTable, gs_lMaxNumberOfTaggedFaces * sizeof(long));
    if (d_lTable == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xTable, eWideKindTaggedFaces, d_lTable);
    for (lFace = 0; lFace < gs_lMaxNumberOfTaggedFaces; lFace++)
        d_lTable[lFace] = SNA_fn_lWideReadLong(_xTable + 4 * lFace);
    return d_lTable;
}

void COL_fn_vWideCheckTaggedFaces(void *_p_vNative, void *_p_vEngine)
{
    GAM_fn_vWideCheckField((unsigned char)(memcmp(_p_vNative, _p_vEngine, gs_lMaxNumberOfTaggedFaces * sizeof(long)) == 0),
                           "COL_g_d_lTaggedFacesTable");
}
