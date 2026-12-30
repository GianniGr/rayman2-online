/*
 =======================================================================================
  Name        : WideSct.c
  Description : level data for targets with wide pointers: the sectors and their lists,
                built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data";
                the original engine's console loader: SCT/Specif/Sectload.c, fn_h_LoadSector)

  The lists are built as the original's loader builds them, through the list macros of the
  target's list system: elements added one by one (LST2_M_StaticAddTail,
  LST2_M_DynamicAddTail), or one table for optimised static lists. The PC's image holds every
  list linked element by element (anchor: first, last, number of elements). An element of the
  character or DNM light list reached from outside (a perso's sector info, a perso's light)
  loads its sector, which builds it in its list; one in no list keeps its links as stored.
  The GLI lights and the sky material through their loaders (GLI/Specif/WideLight.c,
  WideVmt.c); the sound events stay deferred with the sound events.
 =======================================================================================
 */

#include <stddef.h>
#include <string.h>

#include "MTH/MTH3D.h"
#include "SCT/Sector.h"
#include "GAM/Specif/WideLoad.h"

/* SECT_tdstSector, retail layout (0x184 bytes; the declared fields end at +84, the rest is
   zero in every image: docs/PLAN.md "64-bit data", step 14) */
#define C_ulSectorCharacters            0x00    /* dynamic anchor */
#define C_ulSectorStaticLights          0x0C    /* static anchors */
#define C_ulSectorDNMLights             0x18    /* dynamic anchor */
#define C_ulSectorGraphicInteraction    0x24
#define C_ulSectorCollisionInteraction  0x30
#define C_ulSectorActivityInteraction   0x3C
#define C_ulSectorSoundInteraction      0x48
#define C_ulSectorSoundEvent            0x54
#define C_ulSectorMinMaxPoints          0x60
#define C_ulSectorZFar                  0x78
#define C_ulSectorVirtual               0x7C
#define C_ulSectorCameraType            0x7D
#define C_ulSectorCounter               0x7E
#define C_ulSectorPriority              0x7F
#define C_ulSectorSkyVisualMaterial     0x80
#define C_ulSectorFogIntensity          0x84

/* an anchor, retail layout (0x0C bytes, static and dynamic alike) */
#define C_ulAnchorFirst                 0x00
#define C_ulAnchorLast                  0x04
#define C_ulAnchorNumberOfElements      0x08

/* SECT_tdstListOfSOCharacters and SECT_tdstListOfDNMLights, retail layout (0x10 bytes): the
   character's super-object or the GLI light, next, previous, father (the anchor) */
#define C_ulDynamicNodeObject           0x00
#define C_ulDynamicNodeNext             0x04
#define C_ulDynamicNodePrev             0x08
#define C_ulDynamicNodeFather           0x0C

/* SECT_tdstListOfStaticLights, retail layout (0x08 bytes) */
#define C_ulStaticLightLight            0x00
#define C_ulStaticLightNext             0x04

/* SECT_tdstListOfSOSectorsInGraphicInteraction, retail layout (0x0C bytes) */
#define C_ulGraphicLevelOfDetail        0x00
#define C_ulGraphicDisplayMode          0x02
#define C_ulGraphicSector               0x04
#define C_ulGraphicNext                 0x08

/* SECT_tdstListOfSOSectorsInCollisionInteraction and ..ActivityInteraction, retail layout
   (0x08 bytes) */
#define C_ulInteractionSector           0x00
#define C_ulInteractionNext             0x04

/* SECT_tdstListOfSOSectorsInSoundInteraction, retail layout (0x0C bytes) */
#define C_ulSoundIntSector              0x00
#define C_ulSoundIntVolume              0x04
#define C_ulSoundIntNext                0x08

/* SCT_tdstListOfSoundEvent, retail layout (0x0C bytes) */
#define C_ulSoundEventSector            0x00
#define C_ulSoundEventEvent             0x04
#define C_ulSoundEventNext              0x08

/* a list longer than this is not a list (the retail lists hold far fewer) */
#define C_lMaxElements                  0x10000

/* an element of a list, built once per source address (its fields set by its list) */
static void *fn_p_vCreateElement(SNA_tdxWideAddress _xElement, unsigned long _ulKind, unsigned long _ulSize)
{
    void *p_vElement;

    p_vElement = SNA_fn_p_vWideFind(_xElement, _ulKind);
    if (p_vElement != NULL)
        return p_vElement;
    p_vElement = SNA_fn_p_vWideAlloc(_xElement, _ulSize);
    if (p_vElement != NULL)
        SNA_fn_bWideRemember(_xElement, _ulKind, p_vElement);
    return p_vElement;
}

/*----------------------------------------------------------------------------------------*/
/* the lists                                                                               */
/*----------------------------------------------------------------------------------------*/

/* A dynamic list (characters, DNM lights): its elements created and added in their order,
   before any of them loads what it points to, so that an element reached from outside (a
   perso's sector info, a perso's light) finds itself linked. */
#define M_vCreateDynamicList(_hSector, _xSector, _Anchor, _ulAnchor, _tdxHandle, _eKind) \
{ \
    _tdxHandle hElement; \
    SNA_tdxWideAddress xElement = SNA_fn_xWideReadPointer((_xSector) + (_ulAnchor) + C_ulAnchorFirst); \
    long lNbElements = SNA_fn_lWideReadLong((_xSector) + (_ulAnchor) + C_ulAnchorNumberOfElements); \
    long lElement; \
    for (lElement = 0; lElement < lNbElements && lElement < C_lMaxElements && xElement != 0; lElement++) \
    { \
        hElement = (_tdxHandle)fn_p_vCreateElement(xElement, (_eKind), sizeof(*hElement)); \
        if (hElement == NULL) \
            break; \
        LST2_M_DynamicAddTail(&(_hSector)->_Anchor, hElement); \
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulDynamicNodeNext); \
    } \
}

/* A static list: each element created, added and filled (_fn_vFill) in its order. */
#ifndef LST2_StaticIsOptimised
/* linked element by element, as the PC's image holds them */
#define M_vLoadStaticList(_hSector, _xSector, _Anchor, _ulAnchor, _tdxHandle, _eKind, _ulNext, _fn_vFill) \
{ \
    _tdxHandle hElement; \
    SNA_tdxWideAddress xElement = SNA_fn_xWideReadPointer((_xSector) + (_ulAnchor) + C_ulAnchorFirst); \
    long lNbElements = SNA_fn_lWideReadLong((_xSector) + (_ulAnchor) + C_ulAnchorNumberOfElements); \
    long lElement; \
    for (lElement = 0; lElement < lNbElements && lElement < C_lMaxElements && xElement != 0; lElement++) \
    { \
        hElement = (_tdxHandle)fn_p_vCreateElement(xElement, (_eKind), sizeof(*hElement)); \
        if (hElement == NULL) \
            break; \
        LST2_M_StaticAddTail(&(_hSector)->_Anchor, hElement); \
        _fn_vFill(hElement, xElement); \
        xElement = SNA_fn_xWideReadPointer(xElement + (_ulNext)); \
    } \
}
#else
/* optimised static lists: one table of the list's elements, each remembered at the source
   address of the image's element it is built from */
#define M_vLoadStaticList(_hSector, _xSector, _Anchor, _ulAnchor, _tdxHandle, _eKind, _ulNext, _fn_vFill) \
{ \
    _tdxHandle hElement; \
    SNA_tdxWideAddress xElement = SNA_fn_xWideReadPointer((_xSector) + (_ulAnchor) + C_ulAnchorFirst); \
    long lNbElements = SNA_fn_lWideReadLong((_xSector) + (_ulAnchor) + C_ulAnchorNumberOfElements); \
    long lElement; \
    if (lNbElements > 0 && lNbElements < C_lMaxElements && xElement != 0) \
    { \
        hElement = (_tdxHandle)SNA_fn_p_vWideAlloc(xElement, (unsigned long)lNbElements * sizeof(*hElement)); \
        if (hElement != NULL) \
        { \
            LST2_M_StaticSetFirstElement(&(_hSector)->_Anchor, hElement) \
            LST2_M_StaticSetNumberOfElements(&(_hSector)->_Anchor, lNbElements) \
            for (lElement = 0; lElement < lNbElements && xElement != 0; \
                 lElement++, hElement = LST2_M_StaticGetNextElement(hElement)) \
            { \
                SNA_fn_bWideRemember(xElement, (_eKind), hElement); \
                _fn_vFill(hElement, xElement); \
                xElement = SNA_fn_xWideReadPointer(xElement + (_ulNext)); \
            } \
        } \
    } \
}
#endif /* LST2_StaticIsOptimised */

/* the elements' fields (the original's setters: SECT_fn_vSetSectorPointedElementLSTGraphicInt,
   SECT_fn_vSetLevelElementLSTGraphicInt, ...) */
static void fn_vFillStaticLight(SECT_tdxHandleOfElementLstStaticLights _hElement, SNA_tdxWideAddress _xElement)
{
    _hElement->hStaticLights = fn_p_stLoadStaticLight(SNA_fn_xWideReadPointer(_xElement + C_ulStaticLightLight));
}

static void fn_vFillGraphicInteraction(SECT_tdxHandleOfElementLstGraphicInteraction _hElement,
                                       SNA_tdxWideAddress _xElement)
{
    _hElement->hPointerOfSectorSO = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xElement + C_ulGraphicSector));
    _hElement->wLevelOfDetail = (short)SNA_fn_uwWideReadWord(_xElement + C_ulGraphicLevelOfDetail);
    _hElement->cDisplayMode = (char)SNA_fn_ucWideReadByte(_xElement + C_ulGraphicDisplayMode);
}

static void fn_vFillCollisionInteraction(SECT_tdxHandleOfElementLstCollisionInteraction _hElement,
                                         SNA_tdxWideAddress _xElement)
{
    _hElement->hPointerOfSectorSO = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xElement + C_ulInteractionSector));
}

static void fn_vFillActivityInteraction(SECT_tdxHandleOfElementLstActivityInteraction _hElement,
                                        SNA_tdxWideAddress _xElement)
{
    _hElement->hPointerOfSectorSO = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xElement + C_ulInteractionSector));
}

static void fn_vFillSoundInteraction(SECT_tdxHandleOfElementLstSoundInteraction _hElement, SNA_tdxWideAddress _xElement)
{
    _hElement->hPointerOfSectorSO = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xElement + C_ulSoundIntSector));
    _hElement->lVolume = SNA_fn_lWideReadLong(_xElement + C_ulSoundIntVolume);
}

static void fn_vFillSoundEvent(SCT_tdxHandleOfLstSoundEvent _hElement, SNA_tdxWideAddress _xElement)
{
    _hElement->hPointerOfSectorSO = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xElement + C_ulSoundEventSector));
    /* the sound table's (.snd), as the engine's sound load writes it */
    SNA_fn_vWideLoadSoundEvent(&_hElement->uSoundEvent, _xElement + C_ulSoundEventEvent);
}

/*----------------------------------------------------------------------------------------*/
/* the elements reached from outside their list                                            */
/*----------------------------------------------------------------------------------------*/

/* the anchor a dynamic element's father names: the sector's list at _ulAnchor (retail) and
   _xNativeAnchor (native) */
static void *fn_p_vLoadFather(SNA_tdxWideAddress _xFather, unsigned long _ulAnchor, size_t _xNativeAnchor)
{
    SECT_tdxHandleOfSectorObject hSector;

    if (_xFather == 0)
        return NULL;
    hSector = fn_h_LoadSector(_xFather - _ulAnchor);
    return hSector == NULL ? NULL : (char *)hSector + _xNativeAnchor;
}

/* the sector its father names builds it in its list; an element in no list keeps its links
   as stored */
SECT_tdxHandleOfElementLstCharacter SECT_fn_hWideLoadCharacterNode(SNA_tdxWideAddress _xNode)
{
    SECT_tdxHandleOfElementLstCharacter hNode;
    SNA_tdxWideAddress xFather;

    if (_xNode == 0)
        return NULL;
    xFather = SNA_fn_xWideReadPointer(_xNode + C_ulDynamicNodeFather);
    if (xFather != 0)
        fn_h_LoadSector(xFather - C_ulSectorCharacters);
    hNode = (SECT_tdxHandleOfElementLstCharacter)SNA_fn_p_vWideFind(_xNode, eWideKindSectCharacterNode);
    if (hNode != NULL)
        return hNode;
    hNode = (SECT_tdxHandleOfElementLstCharacter)fn_p_vCreateElement(_xNode, eWideKindSectCharacterNode,
                                                                     sizeof(struct SECT_tdstListOfSOCharacters_));
    if (hNode == NULL)
        return NULL;
    hNode->hPointerOfCharacter = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xNode + C_ulDynamicNodeObject));
    hNode->hNextBrotherDyn = SECT_fn_hWideLoadCharacterNode(SNA_fn_xWideReadPointer(_xNode + C_ulDynamicNodeNext));
    hNode->hPrevBrotherDyn = SECT_fn_hWideLoadCharacterNode(SNA_fn_xWideReadPointer(_xNode + C_ulDynamicNodePrev));
    hNode->hFatherDyn = fn_p_vLoadFather(xFather, C_ulSectorCharacters, offsetof(SECT_tdstSector, stListOfCharacters));
    return hNode;
}

SECT_tdxHandleOfElementLstDNMLights SECT_fn_hWideLoadDNMLightNode(SNA_tdxWideAddress _xNode)
{
    SECT_tdxHandleOfElementLstDNMLights hNode;
    SNA_tdxWideAddress xFather;

    if (_xNode == 0)
        return NULL;
    xFather = SNA_fn_xWideReadPointer(_xNode + C_ulDynamicNodeFather);
    if (xFather != 0)
        fn_h_LoadSector(xFather - C_ulSectorDNMLights);
    hNode = (SECT_tdxHandleOfElementLstDNMLights)SNA_fn_p_vWideFind(_xNode, eWideKindSectDNMLightNode);
    if (hNode != NULL)
        return hNode;
    hNode = (SECT_tdxHandleOfElementLstDNMLights)fn_p_vCreateElement(_xNode, eWideKindSectDNMLightNode,
                                                                    sizeof(struct SECT_tdstListOfDNMLights_));
    if (hNode == NULL)
        return NULL;
    hNode->hDNMLights = fn_p_stLoadStaticLight(SNA_fn_xWideReadPointer(_xNode + C_ulDynamicNodeObject));
    hNode->hNextBrotherDyn = SECT_fn_hWideLoadDNMLightNode(SNA_fn_xWideReadPointer(_xNode + C_ulDynamicNodeNext));
    hNode->hPrevBrotherDyn = SECT_fn_hWideLoadDNMLightNode(SNA_fn_xWideReadPointer(_xNode + C_ulDynamicNodePrev));
    hNode->hFatherDyn = fn_p_vLoadFather(xFather, C_ulSectorDNMLights, offsetof(SECT_tdstSector, stListOfDNMLights));
    return hNode;
}

/*----------------------------------------------------------------------------------------*/
/* the sector                                                                              */
/*----------------------------------------------------------------------------------------*/

static void fn_vReadVector(MTH3D_tdstVector *p_stVector, SNA_tdxWideAddress xAddress)
{
    p_stVector->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVector->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVector->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

SECT_tdxHandleOfSectorObject fn_h_LoadSector(SNA_tdxWideAddress _xSector)
{
    SECT_tdxHandleOfSectorObject hSector;
    SECT_tdxHandleOfElementLstCharacter hCharacterElement;
    SECT_tdxHandleOfElementLstDNMLights hDNMLightElement;
    SNA_tdxWideAddress xElement;

    if (_xSector == 0)
        return NULL;
    hSector = (SECT_tdxHandleOfSectorObject)SNA_fn_p_vWideFind(_xSector, eWideKindSector);
    if (hSector != NULL)
        return hSector;
    hSector = (SECT_tdxHandleOfSectorObject)SNA_fn_p_vWideAlloc(_xSector, sizeof(SECT_tdstSector));
    if (hSector == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xSector, eWideKindSector, hSector);

    fn_vReadVector(&hSector->stMinMaxPoints[0], _xSector + C_ulSectorMinMaxPoints);
    fn_vReadVector(&hSector->stMinMaxPoints[1], _xSector + C_ulSectorMinMaxPoints + 0x0C);
    hSector->xZFar = SNA_fn_fWideReadFloat(_xSector + C_ulSectorZFar);
    hSector->xVirtual = SNA_fn_ucWideReadByte(_xSector + C_ulSectorVirtual);
    hSector->cCameraType = (char)SNA_fn_ucWideReadByte(_xSector + C_ulSectorCameraType);
    hSector->cCounter = (char)SNA_fn_ucWideReadByte(_xSector + C_ulSectorCounter);
    hSector->cPriority = (char)SNA_fn_ucWideReadByte(_xSector + C_ulSectorPriority);
    hSector->pSkyVisualMaterial = fn_h_LoadVisualMaterial(
        SNA_fn_xWideReadPointer(_xSector + C_ulSectorSkyVisualMaterial));
    hSector->FogIntensity = SNA_fn_ucWideReadByte(_xSector + C_ulSectorFogIntensity);

    M_vCreateDynamicList(hSector, _xSector, stListOfCharacters, C_ulSectorCharacters,
                         SECT_tdxHandleOfElementLstCharacter, eWideKindSectCharacterNode);
    M_vCreateDynamicList(hSector, _xSector, stListOfDNMLights, C_ulSectorDNMLights,
                         SECT_tdxHandleOfElementLstDNMLights, eWideKindSectDNMLightNode);

    M_vLoadStaticList(hSector, _xSector, stListOfStaticLights, C_ulSectorStaticLights,
                      SECT_tdxHandleOfElementLstStaticLights, eWideKindSectStaticLight,
                      C_ulStaticLightNext, fn_vFillStaticLight);
    M_vLoadStaticList(hSector, _xSector, stListOfSectorsInGraphicInteraction, C_ulSectorGraphicInteraction,
                      SECT_tdxHandleOfElementLstGraphicInteraction, eWideKindSectGraphicInteraction,
                      C_ulGraphicNext, fn_vFillGraphicInteraction);
    M_vLoadStaticList(hSector, _xSector, stListOfSectorsInCollisionInteraction, C_ulSectorCollisionInteraction,
                      SECT_tdxHandleOfElementLstCollisionInteraction, eWideKindSectCollisionInteraction,
                      C_ulInteractionNext, fn_vFillCollisionInteraction);
    M_vLoadStaticList(hSector, _xSector, stListOfSectorsInActivityInteraction, C_ulSectorActivityInteraction,
                      SECT_tdxHandleOfElementLstActivityInteraction, eWideKindSectActivityInteraction,
                      C_ulInteractionNext, fn_vFillActivityInteraction);
    M_vLoadStaticList(hSector, _xSector, stListOfSectorsInSoundInteraction, C_ulSectorSoundInteraction,
                      SECT_tdxHandleOfElementLstSoundInteraction, eWideKindSectSoundInteraction,
                      C_ulSoundIntNext, fn_vFillSoundInteraction);
    M_vLoadStaticList(hSector, _xSector, stListOfSoundEvent, C_ulSectorSoundEvent,
                      SCT_tdxHandleOfLstSoundEvent, eWideKindSectSoundEvent,
                      C_ulSoundEventNext, fn_vFillSoundEvent);

    /* the characters (the original's SECT_fn_vSetCharacterPointerInCharacterList), once every
       list is built; then the DNM lights' GLI lights */
    xElement = SNA_fn_xWideReadPointer(_xSector + C_ulSectorCharacters + C_ulAnchorFirst);
    for (hCharacterElement = LST2_M_DynamicGetFirstElement(&hSector->stListOfCharacters);
         hCharacterElement != NULL && xElement != 0;
         hCharacterElement = LST2_M_DynamicGetNextElement(hCharacterElement))
    {
        hCharacterElement->hPointerOfCharacter =
            fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xElement + C_ulDynamicNodeObject));
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulDynamicNodeNext);
    }
    xElement = SNA_fn_xWideReadPointer(_xSector + C_ulSectorDNMLights + C_ulAnchorFirst);
    for (hDNMLightElement = LST2_M_DynamicGetFirstElement(&hSector->stListOfDNMLights);
         hDNMLightElement != NULL && xElement != 0;
         hDNMLightElement = LST2_M_DynamicGetNextElement(hDNMLightElement))
    {
        hDNMLightElement->hDNMLights = fn_p_stLoadStaticLight(SNA_fn_xWideReadPointer(xElement + C_ulDynamicNodeObject));
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulDynamicNodeNext);
    }
    return hSector;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

/* a dynamic element's father: the native sector's anchor of the engine's father's sector */
static void fn_vCheckFather(void *_p_vNative, void *_p_vEngine, unsigned long _ulAnchor, size_t _xNativeAnchor,
                            const char *_szField)
{
    void *p_vSector;
    SNA_tdxWideAddress xFather;

    if (_p_vEngine == NULL)
    {
        GAM_fn_vWideCheckField((unsigned char)(_p_vNative == NULL), _szField);
        return;
    }
    xFather = SNA_fn_xWideSource(_p_vEngine);
    p_vSector = xFather == 0 ? NULL : SNA_fn_p_vWideFind(xFather - _ulAnchor, eWideKindSector);
    GAM_fn_vWideCheckField((unsigned char)(p_vSector != NULL && (char *)p_vSector + _xNativeAnchor == (char *)_p_vNative),
                           _szField);
}

#define M_vCheckAnchor(_p_N, _p_E, _Anchor, _n, _eKind) \
    GAM_M_vWideCheckPointer(_p_N, _p_E, _Anchor.hFirstElement##_n, _eKind); \
    GAM_M_vWideCheckPointer(_p_N, _p_E, _Anchor.hLastElement##_n, _eKind); \
    GAM_M_vWideCheckValue(_p_N, _p_E, _Anchor.lNumberOfElements##_n)

void SECT_fn_vWideCheckSector(void *_p_vNative, void *_p_vEngine)
{
    SECT_tdxHandleOfSectorObject p_stN = (SECT_tdxHandleOfSectorObject)_p_vNative;
    SECT_tdxHandleOfSectorObject p_stE = (SECT_tdxHandleOfSectorObject)_p_vEngine;

    M_vCheckAnchor(p_stN, p_stE, stListOfCharacters, Dyn, eWideKindSectCharacterNode);
    M_vCheckAnchor(p_stN, p_stE, stListOfStaticLights, SLk, eWideKindSectStaticLight);
    M_vCheckAnchor(p_stN, p_stE, stListOfDNMLights, Dyn, eWideKindSectDNMLightNode);
    M_vCheckAnchor(p_stN, p_stE, stListOfSectorsInGraphicInteraction, SLk, eWideKindSectGraphicInteraction);
    M_vCheckAnchor(p_stN, p_stE, stListOfSectorsInCollisionInteraction, SLk, eWideKindSectCollisionInteraction);
    M_vCheckAnchor(p_stN, p_stE, stListOfSectorsInActivityInteraction, SLk, eWideKindSectActivityInteraction);
    M_vCheckAnchor(p_stN, p_stE, stListOfSectorsInSoundInteraction, SLk, eWideKindSectSoundInteraction);
    M_vCheckAnchor(p_stN, p_stE, stListOfSoundEvent, SLk, eWideKindSectSoundEvent);
    GAM_M_vWideCheckValue(p_stN, p_stE, stMinMaxPoints);
    GAM_M_vWideCheckValue(p_stN, p_stE, xZFar);
    GAM_M_vWideCheckValue(p_stN, p_stE, xVirtual);
    GAM_M_vWideCheckValue(p_stN, p_stE, cCameraType);
    GAM_M_vWideCheckValue(p_stN, p_stE, cCounter);
    GAM_M_vWideCheckValue(p_stN, p_stE, cPriority);
    GAM_M_vWideCheckPointer(p_stN, p_stE, pSkyVisualMaterial, eWideKindVisualMaterial);
    GAM_M_vWideCheckValue(p_stN, p_stE, FogIntensity);
}

void SECT_fn_vWideCheckCharacterNode(void *_p_vNative, void *_p_vEngine)
{
    SECT_tdxHandleOfElementLstCharacter p_stN = (SECT_tdxHandleOfElementLstCharacter)_p_vNative;
    SECT_tdxHandleOfElementLstCharacter p_stE = (SECT_tdxHandleOfElementLstCharacter)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hPointerOfCharacter, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindSectCharacterNode);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindSectCharacterNode);
    fn_vCheckFather(p_stN->hFatherDyn, p_stE->hFatherDyn, C_ulSectorCharacters,
                    offsetof(SECT_tdstSector, stListOfCharacters), "hFatherDyn");
}

void SECT_fn_vWideCheckDNMLightNode(void *_p_vNative, void *_p_vEngine)
{
    SECT_tdxHandleOfElementLstDNMLights p_stN = (SECT_tdxHandleOfElementLstDNMLights)_p_vNative;
    SECT_tdxHandleOfElementLstDNMLights p_stE = (SECT_tdxHandleOfElementLstDNMLights)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hDNMLights, eWideKindLight);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindSectDNMLightNode);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindSectDNMLightNode);
    fn_vCheckFather(p_stN->hFatherDyn, p_stE->hFatherDyn, C_ulSectorDNMLights,
                    offsetof(SECT_tdstSector, stListOfDNMLights), "hFatherDyn");
}

void SECT_fn_vWideCheckStaticLight(void *_p_vNative, void *_p_vEngine)
{
    SECT_tdxHandleOfElementLstStaticLights p_stN = (SECT_tdxHandleOfElementLstStaticLights)_p_vNative;
    SECT_tdxHandleOfElementLstStaticLights p_stE = (SECT_tdxHandleOfElementLstStaticLights)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hStaticLights, eWideKindLight);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindSectStaticLight);
}

void SECT_fn_vWideCheckGraphicInteraction(void *_p_vNative, void *_p_vEngine)
{
    SECT_tdxHandleOfElementLstGraphicInteraction p_stN = (SECT_tdxHandleOfElementLstGraphicInteraction)_p_vNative;
    SECT_tdxHandleOfElementLstGraphicInteraction p_stE = (SECT_tdxHandleOfElementLstGraphicInteraction)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, wLevelOfDetail);
    GAM_M_vWideCheckValue(p_stN, p_stE, cDisplayMode);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPointerOfSectorSO, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindSectGraphicInteraction);
}

void SECT_fn_vWideCheckCollisionInteraction(void *_p_vNative, void *_p_vEngine)
{
    SECT_tdxHandleOfElementLstCollisionInteraction p_stN = (SECT_tdxHandleOfElementLstCollisionInteraction)_p_vNative;
    SECT_tdxHandleOfElementLstCollisionInteraction p_stE = (SECT_tdxHandleOfElementLstCollisionInteraction)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hPointerOfSectorSO, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindSectCollisionInteraction);
}

void SECT_fn_vWideCheckActivityInteraction(void *_p_vNative, void *_p_vEngine)
{
    SECT_tdxHandleOfElementLstActivityInteraction p_stN = (SECT_tdxHandleOfElementLstActivityInteraction)_p_vNative;
    SECT_tdxHandleOfElementLstActivityInteraction p_stE = (SECT_tdxHandleOfElementLstActivityInteraction)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hPointerOfSectorSO, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindSectActivityInteraction);
}

void SECT_fn_vWideCheckSoundInteraction(void *_p_vNative, void *_p_vEngine)
{
    SECT_tdxHandleOfElementLstSoundInteraction p_stN = (SECT_tdxHandleOfElementLstSoundInteraction)_p_vNative;
    SECT_tdxHandleOfElementLstSoundInteraction p_stE = (SECT_tdxHandleOfElementLstSoundInteraction)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hPointerOfSectorSO, eWideKindSuperObject);
    GAM_M_vWideCheckValue(p_stN, p_stE, lVolume);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindSectSoundInteraction);
}

void SECT_fn_vWideCheckSoundEvent(void *_p_vNative, void *_p_vEngine)
{
    SCT_tdxHandleOfLstSoundEvent p_stN = (SCT_tdxHandleOfLstSoundEvent)_p_vNative;
    SCT_tdxHandleOfLstSoundEvent p_stE = (SCT_tdxHandleOfLstSoundEvent)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hPointerOfSectorSO, eWideKindSuperObject);
    /* the sound event: checked after the engine's .snd load (GAM_fn_vWideCheckSoundEvents) */
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindSectSoundEvent);
}
