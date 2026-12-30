/*
 =======================================================================================
  Name        : WideHie.c
  Description : level data for targets with wide pointers: the super-objects and their
                matrices, built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md
                "64-bit data"; the original engine's console loader: SPO/Specif/HieLoad.c)

  A super-object is loaded with its children (the original's fn_h_LoadSuperObject); one
  reached from elsewhere first (a standard game's, the main character) loads its father, so
  that the brothers of a child list are all built when their links are set.
 =======================================================================================
 */

#include <string.h>

#include "SPO.h"
#include "POS.h"
#include "GAM/Specif/WideLoad.h"

/* HIE_tdstSuperObject, retail layout (0x48 bytes) */
#define C_ulSizeofSuperObject           0x48
#define C_ulSuperObjectType             0x00
#define C_ulSuperObjectLinkedObject     0x04
#define C_ulSuperObjectFirstChild       0x08
#define C_ulSuperObjectLastChild        0x0C
#define C_ulSuperObjectNumberOfChildren 0x10
#define C_ulSuperObjectNextBrother      0x14
#define C_ulSuperObjectPrevBrother      0x18
#define C_ulSuperObjectFather           0x1C
#define C_ulSuperObjectLocalMatrix      0x20
#define C_ulSuperObjectGlobalMatrix     0x24
#define C_ulSuperObjectLastComputeFrame 0x28
#define C_ulSuperObjectDrawModeMask     0x2C
#define C_ulSuperObjectFlags            0x30
#define C_ulSuperObjectBoundingVolume   0x34
#define C_ulSuperObjectTransparence     0x38
#define C_ulSuperObjectSemiLookAt       0x3C

/* POS_tdstCompletePosition, retail layout (0x58 bytes): type, translation, rotation 3x3,
   transform 3x3 (columns of three floats) */
#define C_ulSizeofMatrix                0x58
#define C_ulMatrixDwords                (C_ulSizeofMatrix / 4)

/* GEO_tdstParallelBox, retail layout (0x18 bytes) */
#define C_ulParallelBoxMinPoint         0x00
#define C_ulParallelBoxMaxPoint         0x0C

/* a child list longer than this is not a list (the original's lists hold far fewer) */
#define C_lMaxChildren                  0x10000

static float fn_fFloatOf(unsigned long ulBits)
{
    unsigned int uiBits = (unsigned int)ulBits;
    float fValue;

    memcpy(&fValue, &uiBits, sizeof(fValue));
    return fValue;
}

static void fn_vVectorFromDwords(MTH3D_tdstVector *p_stVector, const unsigned long *a_ulDword)
{
    p_stVector->xX = fn_fFloatOf(a_ulDword[0]);
    p_stVector->xY = fn_fFloatOf(a_ulDword[1]);
    p_stVector->xZ = fn_fFloatOf(a_ulDword[2]);
}

void HIE_fn_vWideMatrixFromDwords(POS_tdstCompletePosition *_p_stMatrix, const unsigned long *_a_ulDword)
{
    _p_stMatrix->ulType = _a_ulDword[0];
    fn_vVectorFromDwords(&_p_stMatrix->stTranslationVectorPriv, _a_ulDword + 1);
    fn_vVectorFromDwords(&_p_stMatrix->stRotationMatrixPriv.stCol_0, _a_ulDword + 4);
    fn_vVectorFromDwords(&_p_stMatrix->stRotationMatrixPriv.stCol_1, _a_ulDword + 7);
    fn_vVectorFromDwords(&_p_stMatrix->stRotationMatrixPriv.stCol_2, _a_ulDword + 10);
    fn_vVectorFromDwords(&_p_stMatrix->stTransformMatrixPriv.stCol_0, _a_ulDword + 13);
    fn_vVectorFromDwords(&_p_stMatrix->stTransformMatrixPriv.stCol_1, _a_ulDword + 16);
    fn_vVectorFromDwords(&_p_stMatrix->stTransformMatrixPriv.stCol_2, _a_ulDword + 19);
}

POS_tdstCompletePosition *fn_p_stLoadMatrix(SNA_tdxWideAddress _xMatrix)
{
    POS_tdstCompletePosition *p_stMatrix;
    unsigned long a_ulDword[C_ulMatrixDwords];
    unsigned long ulDword;

    if (_xMatrix == 0)
        return NULL;
    p_stMatrix = (POS_tdstCompletePosition *)SNA_fn_p_vWideFind(_xMatrix, eWideKindMatrix);
    if (p_stMatrix != NULL)
        return p_stMatrix;
    p_stMatrix = (POS_tdstCompletePosition *)SNA_fn_p_vWideAlloc(_xMatrix, sizeof(POS_tdstCompletePosition));
    if (p_stMatrix == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xMatrix, eWideKindMatrix, p_stMatrix);
    for (ulDword = 0; ulDword < C_ulMatrixDwords; ulDword++)
        a_ulDword[ulDword] = SNA_fn_ulWideReadDword(_xMatrix + 4 * ulDword);
    HIE_fn_vWideMatrixFromDwords(p_stMatrix, a_ulDword);
    return p_stMatrix;
}

static void fn_vLoadVector(MTH3D_tdstVector *p_stVector, SNA_tdxWideAddress xVector)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xVector);
    p_stVector->xY = SNA_fn_fWideReadFloat(xVector + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xVector + 8);
}

/* the bounding volume: a box when the flags say so (the original's loader builds a box for
   every super-object), else a sphere */
static void *fn_hLoadSuperObjectBoundingVolume(unsigned long ulFlags, SNA_tdxWideAddress xVolume)
{
    GEO_tdstParallelBox *hBox;

    if (xVolume == 0)
        return NULL;
    if (!(ulFlags & HIE_C_Flag_ulTypeOfBoundingVolume))
        return fn_hLoadBoundingVolume(xVolume);
    hBox = (GEO_tdstParallelBox *)SNA_fn_p_vWideFind(xVolume, eWideKindParallelBox);
    if (hBox != NULL)
        return hBox;
    hBox = (GEO_tdstParallelBox *)SNA_fn_p_vWideAlloc(xVolume, sizeof(GEO_tdstParallelBox));
    if (hBox == NULL)
        return NULL;
    SNA_fn_bWideRemember(xVolume, eWideKindParallelBox, hBox);
    fn_vLoadVector(&hBox->stMinPoint, xVolume + C_ulParallelBoxMinPoint);
    fn_vLoadVector(&hBox->stMaxPoint, xVolume + C_ulParallelBoxMaxPoint);
    return hBox;
}

/* the next element of a child list: a fix object's super-object is linked into the level's
   lists by the level's .gpt (GAM_fn_bWideFixLinks), the image holds the fix's old links */
static SNA_tdxWideAddress fn_xNextBrother(SNA_tdxWideAddress xChild)
{
    SNA_tdxWideAddress xNext;

    if (GAM_fn_bWideFixLinks(xChild, &xNext))
        return xNext;
    return SNA_fn_ulWideReadDword(xChild + C_ulSuperObjectNextBrother);
}

/* the linked object, by the super-object's type */
static void *fn_p_vLoadLinkedObject(unsigned long ulType, SNA_tdxWideAddress xSlot)
{
    if (ulType == HIE_C_ulActor)
        return fn_p_stLoadCharacter(SNA_fn_xWideReadPointer(xSlot));
    if (ulType == HIE_C_ulIPO || ulType == HIE_C_ulIPO_Mirror)
        return fn_h_LoadInstanciatedPhysicalObject(SNA_fn_xWideReadPointer(xSlot));
    if (ulType == HIE_C_ulSector)
        return fn_h_LoadSector(SNA_fn_xWideReadPointer(xSlot));
    /* other types: deferred (later families) */
    return NULL;
}

static void fn_vFillSuperObject(HIE_tdstSuperObject *hSuperObject, SNA_tdxWideAddress _xSuperObject);

HIE_tdstSuperObject *fn_h_LoadSuperObject(SNA_tdxWideAddress _xSuperObject)
{
    HIE_tdstSuperObject *hSuperObject;
    SNA_tdxWideAddress xFather;

    if (_xSuperObject == 0)
        return NULL;
    hSuperObject = (HIE_tdstSuperObject *)SNA_fn_p_vWideFind(_xSuperObject, eWideKindSuperObject);
    if (hSuperObject != NULL)
        return hSuperObject;

    /* reached from outside the hierarchy: the father loads its children, this one among them */
    xFather = SNA_fn_ulWideReadDword(_xSuperObject + C_ulSuperObjectFather);
    if (xFather != 0 && SNA_fn_p_vWideFind(xFather, eWideKindSuperObject) == NULL)
    {
        fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectFather));
        hSuperObject = (HIE_tdstSuperObject *)SNA_fn_p_vWideFind(_xSuperObject, eWideKindSuperObject);
        if (hSuperObject != NULL)
            return hSuperObject;
    }

    hSuperObject = (HIE_tdstSuperObject *)SNA_fn_p_vWideAlloc(_xSuperObject, sizeof(HIE_tdstSuperObject));
    if (hSuperObject == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xSuperObject, eWideKindSuperObject, hSuperObject);
    fn_vFillSuperObject(hSuperObject, _xSuperObject);
    return hSuperObject;
}

/* The always' super-objects (HIE_fn_p_stCreateSuperObjectTab in the original's
   fn_vFirstInitAlwaysStructure): the PC's image holds the array, which the engine walks as
   one (GAM/GameEng.c). Every element is remembered before anything may reach one through its
   links (the always models' characters), then filled: NULL when the array is already built
   (nothing to fill). */
HIE_tdstSuperObject *HIE_fn_p_stWideReserveSuperObjectTab(SNA_tdxWideAddress _xArray, unsigned long _ulNb)
{
    HIE_tdstSuperObject *d_stSuperObject;
    unsigned long ulIndex;

    if (_xArray == 0 || _ulNb == 0 || SNA_fn_p_vWideFind(_xArray, eWideKindSuperObject) != NULL)
        return NULL;
    d_stSuperObject = (HIE_tdstSuperObject *)SNA_fn_p_vWideAlloc(_xArray, _ulNb * sizeof(HIE_tdstSuperObject));
    if (d_stSuperObject == NULL)
        return NULL;
    for (ulIndex = 0; ulIndex < _ulNb; ulIndex++)
        SNA_fn_bWideRemember(_xArray + C_ulSizeofSuperObject * ulIndex, eWideKindSuperObject, &d_stSuperObject[ulIndex]);
    return d_stSuperObject;
}

void HIE_fn_vWideFillSuperObjectTab(HIE_tdstSuperObject *_d_stSuperObject, SNA_tdxWideAddress _xArray, unsigned long _ulNb)
{
    unsigned long ulIndex;

    for (ulIndex = 0; _d_stSuperObject != NULL && ulIndex < _ulNb; ulIndex++)
        fn_vFillSuperObject(&_d_stSuperObject[ulIndex], _xArray + C_ulSizeofSuperObject * ulIndex);
}

static void fn_vFillSuperObject(HIE_tdstSuperObject *hSuperObject, SNA_tdxWideAddress _xSuperObject)
{
    HIE_tdstSuperObject *hChild;
    SNA_tdxWideAddress xFather;
    SNA_tdxWideAddress xChild;
    SNA_tdxWideAddress xNext;
    long lChild;

    xFather = SNA_fn_ulWideReadDword(_xSuperObject + C_ulSuperObjectFather);
    hSuperObject->ulTypeOfLinkedObject = SNA_fn_ulWideReadDword(_xSuperObject + C_ulSuperObjectType);
    hSuperObject->lNumberOfElementsDyn = SNA_fn_lWideReadLong(_xSuperObject + C_ulSuperObjectNumberOfChildren);
    hSuperObject->lLastComputeFrame = SNA_fn_lWideReadLong(_xSuperObject + C_ulSuperObjectLastComputeFrame);
    hSuperObject->lDrawModeMask = SNA_fn_lWideReadLong(_xSuperObject + C_ulSuperObjectDrawModeMask);
    hSuperObject->ulFlags = SNA_fn_ulWideReadDword(_xSuperObject + C_ulSuperObjectFlags);
    hSuperObject->fTransparenceLevel = SNA_fn_fWideReadFloat(_xSuperObject + C_ulSuperObjectTransparence);
    hSuperObject->stSemiLookAtVector.xX = SNA_fn_fWideReadFloat(_xSuperObject + C_ulSuperObjectSemiLookAt);
    hSuperObject->stSemiLookAtVector.xY = SNA_fn_fWideReadFloat(_xSuperObject + C_ulSuperObjectSemiLookAt + 4);
    hSuperObject->stSemiLookAtVector.xZ = SNA_fn_fWideReadFloat(_xSuperObject + C_ulSuperObjectSemiLookAt + 8);
    hSuperObject->hBoundingVolume =
        fn_hLoadSuperObjectBoundingVolume(hSuperObject->ulFlags, SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectBoundingVolume));

    hSuperObject->hFatherDyn = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectFather));
    /* the linked object before the matrices: an actor's global matrix lies in its 3D data */
    hSuperObject->hLinkedObject.p_Void =
        fn_p_vLoadLinkedObject(hSuperObject->ulTypeOfLinkedObject, _xSuperObject + C_ulSuperObjectLinkedObject);
    hSuperObject->hLocalMatrix = fn_p_stLoadMatrix(SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectLocalMatrix));
    hSuperObject->hGlobalMatrix = fn_p_stLoadMatrix(SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectGlobalMatrix));

    /* the children, then their links (every brother is built by then) */
    xChild = SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectFirstChild);
    for (lChild = 0; xChild != 0 && lChild < C_lMaxChildren; lChild++)
    {
        fn_h_LoadSuperObject(xChild);
        xChild = fn_xNextBrother(xChild);
    }
    xChild = SNA_fn_ulWideReadDword(_xSuperObject + C_ulSuperObjectFirstChild);
    for (lChild = 0; xChild != 0 && lChild < C_lMaxChildren; lChild++)
    {
        hChild = (HIE_tdstSuperObject *)SNA_fn_p_vWideFind(xChild, eWideKindSuperObject);
        /* a fix object's links: from the .gpt (GAM_fn_vWideLoadLevel) */
        if (hChild != NULL && !GAM_fn_bWideFixLinks(xChild, &xNext))
        {
            hChild->hNextBrotherDyn = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xChild + C_ulSuperObjectNextBrother));
            hChild->hPrevBrotherDyn = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xChild + C_ulSuperObjectPrevBrother));
        }
        xChild = fn_xNextBrother(xChild);
    }
    hSuperObject->hFirstElementDyn = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectFirstChild));
    hSuperObject->hLastElementDyn = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectLastChild));
    /* a root of the hierarchy has no list; its brother fields as stored */
    if (xFather == 0)
    {
        hSuperObject->hNextBrotherDyn = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectNextBrother));
        hSuperObject->hPrevBrotherDyn = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xSuperObject + C_ulSuperObjectPrevBrother));
    }
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void HIE_fn_vWideCheckSuperObject(void *_p_vNative, void *_p_vEngine)
{
    HIE_tdstSuperObject *p_stN = (HIE_tdstSuperObject *)_p_vNative;
    HIE_tdstSuperObject *p_stE = (HIE_tdstSuperObject *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, ulTypeOfLinkedObject);
    if (p_stN->ulTypeOfLinkedObject == HIE_C_ulActor)
        GAM_M_vWideCheckPointer(p_stN, p_stE, hLinkedObject.p_Void, eWideKindCharacter);
    else if (p_stN->ulTypeOfLinkedObject == HIE_C_ulIPO || p_stN->ulTypeOfLinkedObject == HIE_C_ulIPO_Mirror)
        GAM_M_vWideCheckPointer(p_stN, p_stE, hLinkedObject.p_Void, eWideKindInstanciatedPhysicalObject);
    else if (p_stN->ulTypeOfLinkedObject == HIE_C_ulSector)
        GAM_M_vWideCheckPointer(p_stN, p_stE, hLinkedObject.p_Void, eWideKindSector);
    else
        GAM_M_vWideCheckDeferred(p_stE, hLinkedObject.p_Void);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hFirstElementDyn, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hLastElementDyn, eWideKindSuperObject);
    GAM_M_vWideCheckValue(p_stN, p_stE, lNumberOfElementsDyn);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hFatherDyn, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hLocalMatrix, eWideKindMatrix);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hGlobalMatrix, eWideKindMatrix);
    GAM_M_vWideCheckValue(p_stN, p_stE, lLastComputeFrame);
    GAM_M_vWideCheckValue(p_stN, p_stE, lDrawModeMask);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulFlags);
    if (p_stE->ulFlags & HIE_C_Flag_ulTypeOfBoundingVolume)
        GAM_M_vWideCheckPointer(p_stN, p_stE, hBoundingVolume, eWideKindParallelBox);
    else
        GAM_M_vWideCheckPointer(p_stN, p_stE, hBoundingVolume, eWideKindBoundingSphere);
    GAM_M_vWideCheckValue(p_stN, p_stE, fTransparenceLevel);
    GAM_M_vWideCheckValue(p_stN, p_stE, stSemiLookAtVector);
}

void HIE_fn_vWideCheckMatrix(void *_p_vNative, void *_p_vEngine)
{
    POS_tdstCompletePosition *p_stN = (POS_tdstCompletePosition *)_p_vNative;
    POS_tdstCompletePosition *p_stE = (POS_tdstCompletePosition *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, ulType);
    GAM_M_vWideCheckValue(p_stN, p_stE, stTranslationVectorPriv);
    GAM_M_vWideCheckValue(p_stN, p_stE, stRotationMatrixPriv);
    GAM_M_vWideCheckValue(p_stN, p_stE, stTransformMatrixPriv);
}

void HIE_fn_vWideCheckParallelBox(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstParallelBox *p_stN = (GEO_tdstParallelBox *)_p_vNative;
    GEO_tdstParallelBox *p_stE = (GEO_tdstParallelBox *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, stMinPoint);
    GAM_M_vWideCheckValue(p_stN, p_stE, stMaxPoint);
}
