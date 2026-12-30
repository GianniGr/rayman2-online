/*
 =======================================================================================
  Name        : WideFml.c
  Description : level data for targets with wide pointers: the families, their state lists,
                states, transitions and prohibited states, built from the 32-bit images
                (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original engine's
                console loader: GAM/Specif/LoadFml.c, fn_h_LoadFamily, fn_vLoadStateList,
                fn_h_LoadState, fn_hLoadBoundingVolume)

  The lists are built as the original's loader builds them, through the list macros of the
  target's list system: the family list, the family's states, each state's transitions and
  prohibited states added in their order (LST2_M_DynamicAddTail, LST2_M_StaticAddTail); a
  state's transitions and prohibitions in one table for optimised static lists. The family's
  objects tables keep the image's links (fn_vLoadObjectsTablesList).
 =======================================================================================
 */

#include <string.h>

#include "GAM.h"
#include "GAM/Family.h"
#include "GAM/STRUCTUR/State.h"
#include "GEO.h"
#include "GAM/Specif/WideLoad.h"

/* tdstFamily, retail layout (0x38 bytes) */
#define C_ulFamilyPrevBrother           0x04
#define C_ulFamilyObjectFamilyType      0x0C
#define C_ulFamilyStateArrayFirst       0x10
#define C_ulFamilyStateArrayCount       0x18
#define C_ulFamilyDefaultObjectsTable   0x1C
#define C_ulFamilyObjectsTablesFirst    0x20
#define C_ulFamilyObjectsTablesLast     0x24
#define C_ulFamilyObjectsTablesCount    0x28
#define C_ulFamilyBoundingSphere        0x2C
#define C_ulFamilyNumberOfChannels      0x30
#define C_ulFamilyPriority              0x34
#define C_ulFamilyOptimized             0x35

/* tdstState, retail layout (0x2C bytes) */
#define C_ulStateNextBrother            0x00    /* the family's state list (single link) */
#define C_ulStateAnim                   0x04
#define C_ulStateTransitionArray        0x08    /* static anchor (first, last, count) */
#define C_ulStateProhibitArray          0x14
#define C_ulStateNextState              0x20
#define C_ulStateLinkedMechanicsIdCard  0x24
#define C_ulStateRepeatAnimation        0x28
#define C_ulStateSpeedAnim              0x29
#define C_ulStateTransitionStatusFlag   0x2A
#define C_ulStateCustomBits             0x2B

/* a static anchor, retail layout (0x0C bytes) */
#define C_ulAnchorFirst                 0x00
#define C_ulAnchorCount                 0x08

/* tdstTransition, retail layout (0x10 bytes) */
#define C_ulTransitionNextElement       0x00
#define C_ulTransitionTargetState       0x04
#define C_ulTransitionStateToGo         0x08
#define C_ulTransitionLinkingType       0x0C

/* tdstObjectsTablesList, retail layout: the family's list (single link) */
#define C_ulObjectsTableNextBrother     0x00

/* tdstProhibit, retail layout (0x08 bytes) */
#define C_ulProhibitNextElement         0x00
#define C_ulProhibitProhibitedState     0x04

/* a family list longer than this is not a list (the retail lists hold far fewer) */
#define C_lMaxFamilies                  0x1000

/* GEO_tdstBoundingSphere, retail layout (0x10 bytes) */
#define C_ulBoundingSphereCenter        0x00
#define C_ulBoundingSphereRadius        0x0C

void *fn_hLoadBoundingVolume(SNA_tdxWideAddress _xSphere)
{
    GEO_tdstBoundingSphere *hSphere;

    if (_xSphere == 0)
        return NULL;
    hSphere = (GEO_tdstBoundingSphere *)SNA_fn_p_vWideFind(_xSphere, eWideKindBoundingSphere);
    if (hSphere != NULL)
        return hSphere;
    hSphere = (GEO_tdstBoundingSphere *)SNA_fn_p_vWideAlloc(_xSphere, sizeof(GEO_tdstBoundingSphere));
    if (hSphere == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xSphere, eWideKindBoundingSphere, hSphere);
    hSphere->stCenterPoint.xX = SNA_fn_fWideReadFloat(_xSphere + C_ulBoundingSphereCenter);
    hSphere->stCenterPoint.xY = SNA_fn_fWideReadFloat(_xSphere + C_ulBoundingSphereCenter + 4);
    hSphere->stCenterPoint.xZ = SNA_fn_fWideReadFloat(_xSphere + C_ulBoundingSphereCenter + 8);
    hSphere->xRadius = SNA_fn_fWideReadFloat(_xSphere + C_ulBoundingSphereRadius);
    return hSphere;
}

/* a transition's and a prohibition's fields (the list adds them) */
static void fn_vLoadTransition(tdxHandleToTransition _h_Transition, SNA_tdxWideAddress _xTransition)
{
    SNA_fn_bWideRemember(_xTransition, eWideKindTransition, _h_Transition);
    _h_Transition->h_TargetState = fn_h_LoadState(SNA_fn_xWideReadPointer(_xTransition + C_ulTransitionTargetState));
    _h_Transition->h_StateToGo = fn_h_LoadState(SNA_fn_xWideReadPointer(_xTransition + C_ulTransitionStateToGo));
    _h_Transition->ucLinkingType = SNA_fn_ucWideReadByte(_xTransition + C_ulTransitionLinkingType);
}

static void fn_vLoadProhibit(tdxHandleToProhibit _h_Prohibit, SNA_tdxWideAddress _xProhibit)
{
    SNA_fn_bWideRemember(_xProhibit, eWideKindProhibit, _h_Prohibit);
    _h_Prohibit->h_ProhibitedState = fn_h_LoadState(SNA_fn_xWideReadPointer(_xProhibit + C_ulProhibitProhibitedState));
}

tdxHandleToState fn_h_LoadState(SNA_tdxWideAddress _xState)
{
    tdxHandleToState h_State;
    tdxHandleToTransition h_Transition;
    tdxHandleToProhibit h_Prohibit;
    SNA_tdxWideAddress xElement;
    long lNbElements;
    long lElement;

    if (_xState == 0)
        return NULL;
    h_State = (tdxHandleToState)SNA_fn_p_vWideFind(_xState, eWideKindState);
    if (h_State != NULL)
        return h_State;
    h_State = (tdxHandleToState)SNA_fn_p_vWideAlloc(_xState, sizeof(tdstState));
    if (h_State == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xState, eWideKindState, h_State);

    /* the next state of the family's list: set by the list (fn_vLoadStateList) */
    h_State->p_stAnim = fn_p_stLoadAnim(SNA_fn_xWideReadPointer(_xState + C_ulStateAnim));

    /* the transitions in their order: the anchor's count of them, through each element's next */
    lNbElements = SNA_fn_lWideReadLong(_xState + C_ulStateTransitionArray + C_ulAnchorCount);
    xElement = SNA_fn_xWideReadPointer(_xState + C_ulStateTransitionArray + C_ulAnchorFirst);
#ifdef LST2_StaticIsOptimised
    if (lNbElements > 0 && xElement != 0)
    {
        h_Transition = (tdxHandleToTransition)SNA_fn_p_vWideAlloc(xElement, (unsigned long)lNbElements * sizeof(tdstTransition));
        if (h_Transition != NULL)
        {
            LST2_M_StaticSetFirstElement(&h_State->hForTransitionArray, h_Transition)
            LST2_M_StaticSetNumberOfElements(&h_State->hForTransitionArray, lNbElements)
            for (lElement = 0; lElement < lNbElements && xElement != 0;
                 lElement++, h_Transition = LST2_M_StaticGetNextElement(h_Transition))
            {
                fn_vLoadTransition(h_Transition, xElement);
                xElement = SNA_fn_xWideReadPointer(xElement + C_ulTransitionNextElement);
            }
        }
    }
#else
    for (lElement = 0; lElement < lNbElements && xElement != 0; lElement++)
    {
        h_Transition = (tdxHandleToTransition)SNA_fn_p_vWideAlloc(xElement, sizeof(tdstTransition));
        if (h_Transition == NULL)
            break;
        fn_vLoadTransition(h_Transition, xElement);
        LST2_M_StaticAddTail(&h_State->hForTransitionArray, h_Transition);
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulTransitionNextElement);
    }
#endif /* LST2_StaticIsOptimised */

    /* the prohibited states, likewise */
    lNbElements = SNA_fn_lWideReadLong(_xState + C_ulStateProhibitArray + C_ulAnchorCount);
    xElement = SNA_fn_xWideReadPointer(_xState + C_ulStateProhibitArray + C_ulAnchorFirst);
#ifdef LST2_StaticIsOptimised
    if (lNbElements > 0 && xElement != 0)
    {
        h_Prohibit = (tdxHandleToProhibit)SNA_fn_p_vWideAlloc(xElement, (unsigned long)lNbElements * sizeof(tdstProhibit));
        if (h_Prohibit != NULL)
        {
            LST2_M_StaticSetFirstElement(&h_State->hForProhibitArray, h_Prohibit)
            LST2_M_StaticSetNumberOfElements(&h_State->hForProhibitArray, lNbElements)
            for (lElement = 0; lElement < lNbElements && xElement != 0;
                 lElement++, h_Prohibit = LST2_M_StaticGetNextElement(h_Prohibit))
            {
                fn_vLoadProhibit(h_Prohibit, xElement);
                xElement = SNA_fn_xWideReadPointer(xElement + C_ulProhibitNextElement);
            }
        }
    }
#else
    for (lElement = 0; lElement < lNbElements && xElement != 0; lElement++)
    {
        h_Prohibit = (tdxHandleToProhibit)SNA_fn_p_vWideAlloc(xElement, sizeof(tdstProhibit));
        if (h_Prohibit == NULL)
            break;
        fn_vLoadProhibit(h_Prohibit, xElement);
        LST2_M_StaticAddTail(&h_State->hForProhibitArray, h_Prohibit);
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulProhibitNextElement);
    }
#endif /* LST2_StaticIsOptimised */

    h_State->h_NextState = fn_h_LoadState(SNA_fn_xWideReadPointer(_xState + C_ulStateNextState));
    h_State->h_LinkedMechanicsIdCard = fn_hLoadMecIdCard(SNA_fn_xWideReadPointer(_xState + C_ulStateLinkedMechanicsIdCard));
    h_State->ucRepeatAnimation = SNA_fn_ucWideReadByte(_xState + C_ulStateRepeatAnimation);
    h_State->scSpeedAnim = (signed char)SNA_fn_ucWideReadByte(_xState + C_ulStateSpeedAnim);
    h_State->ucTransitionStatusFlag = SNA_fn_ucWideReadByte(_xState + C_ulStateTransitionStatusFlag);
    h_State->ucCustomBits = SNA_fn_ucWideReadByte(_xState + C_ulStateCustomBits);
    return h_State;
}

#ifdef LST2_StaticIsOptimised
/* The original builds the optimised state table from its console data with its reference
   stack (fn_vMarkRefStack, fn_vResolveUndefinedReferences: a state is built in its family's
   table, references to it before then pushed), and holds one objects table per family. No
   fork target uses optimised lists; not written. */
#error "RAYMAN2_WIDE_LEVELS: the family's lists for LST2_StaticIsOptimised are not written"
#endif /* LST2_StaticIsOptimised */

/* the family's states in their order (the anchor's count of them, through each next) */
static void fn_vLoadStateList(SNA_tdxWideAddress _xFamily, tdxHandleToFamilyList _hFamily)
{
    SNA_tdxWideAddress xState;
    tdxHandleToState h_State;
    long lNbStates;
    long lState;

    lNbStates = SNA_fn_lWideReadLong(_xFamily + C_ulFamilyStateArrayCount);
    xState = SNA_fn_xWideReadPointer(_xFamily + C_ulFamilyStateArrayFirst);
    for (lState = 0; lState < lNbStates && xState != 0; lState++)
    {
        h_State = fn_h_LoadState(xState);
        if (h_State == NULL)
            break;
        LST2_M_StaticAddTail(&_hFamily->hForStateArray, h_State);
        xState = SNA_fn_xWideReadPointer(xState + C_ulStateNextBrother);
    }
}

/* The family's objects tables: the anchor and each table's next as the image holds them, not
   added again. The retail lists are not all well formed (measured, docs/PLAN.md "64-bit data"
   step 14: anchors counting past the chain, last tables with a next, a table that is its own
   next), which the list macros cannot give; the engine reads them as they are. */
static void fn_vLoadObjectsTablesList(SNA_tdxWideAddress _xFamily, tdxHandleToFamilyList _hFamily)
{
    SNA_tdxWideAddress xTable;
    long lTable;

    _hFamily->hForObjectsTablesList.lNumberOfElementsSLk = SNA_fn_lWideReadLong(_xFamily + C_ulFamilyObjectsTablesCount);
    xTable = SNA_fn_xWideReadPointer(_xFamily + C_ulFamilyObjectsTablesFirst);
    _hFamily->hForObjectsTablesList.hFirstElementSLk = fn_h_LoadObjectsTable(xTable);
    for (lTable = 0; lTable < _hFamily->hForObjectsTablesList.lNumberOfElementsSLk && xTable != 0; lTable++)
    {
        fn_h_LoadObjectsTable(xTable);
        xTable = SNA_fn_xWideReadPointer(xTable + C_ulObjectsTableNextBrother);
    }
    _hFamily->hForObjectsTablesList.hLastElementSLk =
        fn_h_LoadObjectsTable(SNA_fn_xWideReadPointer(_xFamily + C_ulFamilyObjectsTablesLast));
}

tdxHandleToFamilyList fn_h_LoadFamily(SNA_tdxWideAddress _xFamily)
{
    tdxHandleToFamilyList hFamily;

    if (_xFamily == 0)
        return NULL;
    hFamily = (tdxHandleToFamilyList)SNA_fn_p_vWideFind(_xFamily, eWideKindFamily);
    if (hFamily != NULL)
        return hFamily;
    hFamily = (tdxHandleToFamilyList)SNA_fn_p_vWideAlloc(_xFamily, sizeof(tdstFamily));
    if (hFamily == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xFamily, eWideKindFamily, hFamily);

    /* brothers and father: set by the family list (GAM_fn_vWideLoadFamilyList) */
    hFamily->otObjectFamilyType = SNA_fn_lWideReadLong(_xFamily + C_ulFamilyObjectFamilyType);
    hFamily->h_DefaultObjectsTable = fn_h_LoadObjectsTable(SNA_fn_xWideReadPointer(_xFamily + C_ulFamilyDefaultObjectsTable));
    fn_vLoadObjectsTablesList(_xFamily, hFamily);
    fn_vLoadStateList(_xFamily, hFamily);
    hFamily->hBoundingSphere = fn_hLoadBoundingVolume(SNA_fn_xWideReadPointer(_xFamily + C_ulFamilyBoundingSphere));
    hFamily->ulNumberOfChannels = SNA_fn_ulWideReadDword(_xFamily + C_ulFamilyNumberOfChannels);
    hFamily->ucPriority = SNA_fn_ucWideReadByte(_xFamily + C_ulFamilyPriority);
    hFamily->ucOptimized = SNA_fn_ucWideReadByte(_xFamily + C_ulFamilyOptimized);
    return hFamily;
}

/* the families from the first: each one's previous brothers added before it */
static void fn_vAddFamilyAndPrevious(LST2_M_DynamicAnchorDeclaration(tdxHandleToFamilyList) *_p_stList,
                                     SNA_tdxWideAddress _xFamily, long _lDepth)
{
    tdxHandleToFamilyList hFamily;

    if (_xFamily == 0 || _lDepth > C_lMaxFamilies)
        return;
    fn_vAddFamilyAndPrevious(_p_stList, SNA_fn_xWideReadPointer(_xFamily + C_ulFamilyPrevBrother), _lDepth + 1);
    hFamily = fn_h_LoadFamily(_xFamily);
    if (hFamily == NULL)
        return;
    /* a fix family is in the previous level's list: the whole list is built again */
    LST2_M_DynamicInitElement(hFamily);
    LST2_M_DynamicAddTail(_p_stList, hFamily);
}

/* The engine's family list (GAM/Initeng.c, after the engine structure's read): the families
   added in their order from its last element back through the previous brothers (the next
   brothers in the image are not the engine's). Built in a list of its own: on x86 the engine's
   anchor is the engine's read; each family's father is the engine's anchor. */
void GAM_fn_vWideLoadFamilyList(SNA_tdxWideAddress _xLastFamily)
{
    LST2_M_DynamicAnchorDeclaration(tdxHandleToFamilyList) stList;
    tdxHandleToFamilyList hFamily;

    memset(&stList, 0, sizeof(stList));
    fn_vAddFamilyAndPrevious(&stList, _xLastFamily, 0);
    for (hFamily = LST2_M_DynamicGetFirstElement(&stList); hFamily != NULL;
         hFamily = LST2_M_DynamicGetNextElement(hFamily))
        hFamily->hFatherDyn = &g_stEngineStructure.hFamilyList;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckFamily(void *_p_vNative, void *_p_vEngine)
{
    tdstFamily *p_stN = (tdstFamily *)_p_vNative;
    tdstFamily *p_stE = (tdstFamily *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindFamily);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindFamily);
    GAM_M_vWideCheckValue(p_stN, p_stE, hFatherDyn);
    GAM_M_vWideCheckValue(p_stN, p_stE, otObjectFamilyType);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hForStateArray.hFirstElementSLk, eWideKindState);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hForStateArray.hLastElementSLk, eWideKindState);
    GAM_M_vWideCheckValue(p_stN, p_stE, hForStateArray.lNumberOfElementsSLk);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_DefaultObjectsTable, eWideKindObjectsTable);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hForObjectsTablesList.hFirstElementSLk, eWideKindObjectsTable);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hForObjectsTablesList.hLastElementSLk, eWideKindObjectsTable);
    GAM_M_vWideCheckValue(p_stN, p_stE, hForObjectsTablesList.lNumberOfElementsSLk);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hBoundingSphere, eWideKindBoundingSphere);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulNumberOfChannels);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucPriority);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucOptimized);
}

void GAM_fn_vWideCheckBoundingSphere(void *_p_vNative, void *_p_vEngine)
{
    GEO_tdstBoundingSphere *p_stN = (GEO_tdstBoundingSphere *)_p_vNative;
    GEO_tdstBoundingSphere *p_stE = (GEO_tdstBoundingSphere *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, stCenterPoint);
    GAM_M_vWideCheckValue(p_stN, p_stE, xRadius);
}

void GAM_fn_vWideCheckState(void *_p_vNative, void *_p_vEngine)
{
    tdstState *p_stN = (tdstState *)_p_vNative;
    tdstState *p_stE = (tdstState *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindState);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stAnim, eWideKindAnim);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hForTransitionArray.hFirstElementSLk, eWideKindTransition);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hForTransitionArray.hLastElementSLk, eWideKindTransition);
    GAM_M_vWideCheckValue(p_stN, p_stE, hForTransitionArray.lNumberOfElementsSLk);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hForProhibitArray.hFirstElementSLk, eWideKindProhibit);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hForProhibitArray.hLastElementSLk, eWideKindProhibit);
    GAM_M_vWideCheckValue(p_stN, p_stE, hForProhibitArray.lNumberOfElementsSLk);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_NextState, eWideKindState);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_LinkedMechanicsIdCard, eWideKindMecIdCard);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucRepeatAnimation);
    GAM_M_vWideCheckValue(p_stN, p_stE, scSpeedAnim);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucTransitionStatusFlag);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucCustomBits);
}

void GAM_fn_vWideCheckTransition(void *_p_vNative, void *_p_vEngine)
{
    tdstTransition *p_stN = (tdstTransition *)_p_vNative;
    tdstTransition *p_stE = (tdstTransition *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindTransition);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_TargetState, eWideKindState);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_StateToGo, eWideKindState);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucLinkingType);
}

void GAM_fn_vWideCheckProhibit(void *_p_vNative, void *_p_vEngine)
{
    tdstProhibit *p_stN = (tdstProhibit *)_p_vNative;
    tdstProhibit *p_stE = (tdstProhibit *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindProhibit);
    GAM_M_vWideCheckPointer(p_stN, p_stE, h_ProhibitedState, eWideKindState);
}
