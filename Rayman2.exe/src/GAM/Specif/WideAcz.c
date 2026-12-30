/*
 =======================================================================================
  Name        : WideAcz.c
  Description : level data for targets with wide pointers: a collision set's activation lists
                (zone set encapsulations) and zone set lists (zone indices), built from the
                32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original
                engine's console loader: GAM/Specif/u_AczLd.c, fn_h_LoadArrayOfZoneSet,
                fn_p_stLoadZoneSetList, fn_p_stLoadActivationZone)

  The lists are built as the original's loader builds them, through the list macros of the
  target's list system: the zone indices in one table for optimised static lists, else added
  one by one (LST2_M_StaticAddTail); the zone set encapsulations at their state's number in a
  table of the family's states, else inserted in the order of their state's number
  (fn_vInsertZSEInZoneSetList). The PC's image holds the lists linked (single link: each
  element its next), in that order.
 =======================================================================================
 */

#include <string.h>

#define D_ZdxStuff_StructureDefine

#include "GAM.h"
#include "GAM/PlayAnim.h"
#include "GAM/Family.h"
#include "GAM/ZdxStuff.h"
#include "GAM/Specif/WideLoad.h"

/* a static anchor (tdstCsaList, tdstZoneSetList), retail layout (0x0C bytes) */
#define C_ulAnchorFirst                 0x00
#define C_ulAnchorLast                  0x04
#define C_ulAnchorNumberOfElements      0x08

/* tdstZoneSetEncapsulation, retail layout (0x0C bytes) */
#define C_ulZoneSetEncapsulationNext    0x00
#define C_ulZoneSetEncapsulationList    0x04
#define C_ulZoneSetEncapsulationIndex   0x08

/* tdstZdxIndexList, retail layout (0x08 bytes) */
#define C_ulZdxIndexNext                0x00
#define C_ulZdxIndexIndex               0x04

ZDX_tdxHandleToZoneSetList fn_p_stLoadActivationZone(SNA_tdxWideAddress _xZoneSetList)
{
    tdstZoneSetList *p_stZoneSetList;
    tdstZdxIndexList *p_stZdxIndexList;
    SNA_tdxWideAddress xElement;
    long lNbElements;
    long lElement;

    if (_xZoneSetList == 0)
        return NULL;
    p_stZoneSetList = (tdstZoneSetList *)SNA_fn_p_vWideFind(_xZoneSetList, eWideKindZoneSetList);
    if (p_stZoneSetList != NULL)
        return p_stZoneSetList;
    p_stZoneSetList = (tdstZoneSetList *)SNA_fn_p_vWideAlloc(_xZoneSetList, sizeof(tdstZoneSetList));
    if (p_stZoneSetList == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xZoneSetList, eWideKindZoneSetList, p_stZoneSetList);

    /* the zone indices in their order: the anchor's count of them, through each element's next */
    lNbElements = SNA_fn_lWideReadLong(_xZoneSetList + C_ulAnchorNumberOfElements);
    xElement = SNA_fn_xWideReadPointer(_xZoneSetList + C_ulAnchorFirst);
#ifdef LST2_StaticIsOptimised
    if (lNbElements > 0 && xElement != 0)
    {
        p_stZdxIndexList = (tdstZdxIndexList *)SNA_fn_p_vWideAlloc(xElement, (unsigned long)lNbElements * sizeof(tdstZdxIndexList));
        if (p_stZdxIndexList == NULL)
            return p_stZoneSetList;
        LST2_M_StaticSetFirstElement(&p_stZoneSetList->hZdxIndexList, p_stZdxIndexList)
        LST2_M_StaticSetNumberOfElements(&p_stZoneSetList->hZdxIndexList, lNbElements)
        for (lElement = 0; lElement < lNbElements && xElement != 0;
             lElement++, p_stZdxIndexList = LST2_M_StaticGetNextElement(p_stZdxIndexList))
        {
            SNA_fn_bWideRemember(xElement, eWideKindZdxIndexElement, p_stZdxIndexList);
            p_stZdxIndexList->uwZdxIndex = SNA_fn_uwWideReadWord(xElement + C_ulZdxIndexIndex);
            xElement = SNA_fn_xWideReadPointer(xElement + C_ulZdxIndexNext);
        }
    }
#else
    for (lElement = 0; lElement < lNbElements && xElement != 0; lElement++)
    {
        p_stZdxIndexList = (tdstZdxIndexList *)SNA_fn_p_vWideAlloc(xElement, sizeof(tdstZdxIndexList));
        if (p_stZdxIndexList == NULL)
            break;
        SNA_fn_bWideRemember(xElement, eWideKindZdxIndexElement, p_stZdxIndexList);
        p_stZdxIndexList->uwZdxIndex = SNA_fn_uwWideReadWord(xElement + C_ulZdxIndexIndex);
        LST2_M_StaticAddTail(&p_stZoneSetList->hZdxIndexList, p_stZdxIndexList);
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulZdxIndexNext);
    }
#endif /* LST2_StaticIsOptimised */
    return p_stZoneSetList;
}

/* a zone set encapsulation's fields (into _p_stZSE: the table's element, or a new one); its
   state's number as the image holds it (the console finds it from the state) */
static tdstZoneSetEncapsulation *fn_p_stLoadZoneSetList(tdstZoneSetEncapsulation *_p_stZSE, SNA_tdxWideAddress _xElement)
{
    tdstZoneSetEncapsulation *p_stZSE;

#ifndef LST2_StaticIsOptimised
    p_stZSE = (tdstZoneSetEncapsulation *)SNA_fn_p_vWideAlloc(_xElement, sizeof(tdstZoneSetEncapsulation));
    if (p_stZSE == NULL)
        return NULL;
    (void)_p_stZSE;
#else
    p_stZSE = _p_stZSE;
#endif /* LST2_StaticIsOptimised */
    SNA_fn_bWideRemember(_xElement, eWideKindZoneSetEncapsulation, p_stZSE);
    p_stZSE->uwIndex = SNA_fn_uwWideReadWord(_xElement + C_ulZoneSetEncapsulationIndex);
    p_stZSE->p_stZoneSetList = fn_p_stLoadActivationZone(SNA_fn_xWideReadPointer(_xElement + C_ulZoneSetEncapsulationList));
    return p_stZSE;
}

#ifndef LST2_StaticIsOptimised
/* the original engine's insertion in the order of the state's number (GAM/ZdxStuff.c; the PC's
   engine reads the list linked and has no copy of it) */
static void fn_vInsertZSEInZoneSetList(tdstCsaList *p_stCsaList, tdstZoneSetEncapsulation *p_stZSE)
{
    tdstZoneSetEncapsulation *p_stZSECurrent;
    tdstZoneSetEncapsulation *p_stZSENext;

    if (LST2_M_StaticGetNumberOfElements(&p_stCsaList->hZoneSetEncapsulationList) == 0)
    {
        LST2_M_StaticAddTail(&p_stCsaList->hZoneSetEncapsulationList, p_stZSE);
    }
    else
    {
        /* add on tail */
        p_stZSECurrent = LST2_M_StaticGetLastElement(&p_stCsaList->hZoneSetEncapsulationList);
        if (p_stZSE->uwIndex > p_stZSECurrent->uwIndex)
        {
            LST2_M_StaticAddTail(&p_stCsaList->hZoneSetEncapsulationList, p_stZSE);
        }
        else
        {
            /* add on head */
            p_stZSECurrent = LST2_M_StaticGetFirstElement(&p_stCsaList->hZoneSetEncapsulationList);
            if (p_stZSE->uwIndex < p_stZSECurrent->uwIndex)
            {
                LST2_M_StaticAddHead(&p_stCsaList->hZoneSetEncapsulationList, p_stZSE);
            }
            else
            {
                /* insert on list */
                p_stZSENext = LST2_M_StaticGetNextElement(p_stZSECurrent);
                while ((p_stZSENext != LST2_C_StaticInvalid) && (p_stZSENext->uwIndex < p_stZSE->uwIndex))
                {
                    p_stZSECurrent = p_stZSENext;
                    p_stZSENext = LST2_M_StaticGetNextElement(p_stZSENext);
                }
                LST3_M_StaticInsertBetween(&p_stCsaList->hZoneSetEncapsulationList, p_stZSE, p_stZSECurrent, p_stZSENext);
            }
        }
    }
}
#endif /* LST2_StaticIsOptimised */

ZDX_tdxHandleToCsaList fn_h_LoadArrayOfZoneSet(SNA_tdxWideAddress _xCsaList, tdstEngineObject *p_stCharacter)
{
    tdstCsaList *p_stCsaList;
    tdstZoneSetEncapsulation *p_stZSE;
    SNA_tdxWideAddress xElement;
    long lNbElements;
    long lElement;
#ifdef LST2_StaticIsOptimised
    tdxHandleToFamilyList hFamily;
    long lNumberOfState;
    ACP_tdxIndex xI;
#endif /* LST2_StaticIsOptimised */

    if (_xCsaList == 0)
        return NULL;
    p_stCsaList = (tdstCsaList *)SNA_fn_p_vWideFind(_xCsaList, eWideKindCsaList);
    if (p_stCsaList != NULL)
        return p_stCsaList;
    p_stCsaList = (tdstCsaList *)SNA_fn_p_vWideAlloc(_xCsaList, sizeof(tdstCsaList));
    if (p_stCsaList == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xCsaList, eWideKindCsaList, p_stCsaList);

    /* the elements as the image holds them: the anchor's count of them, through each next */
    lNbElements = SNA_fn_lWideReadLong(_xCsaList + C_ulAnchorNumberOfElements);
    xElement = SNA_fn_xWideReadPointer(_xCsaList + C_ulAnchorFirst);
#ifdef LST2_StaticIsOptimised
    /* as many elements as the family has states, each at its state's number */
    hFamily = (tdxHandleToFamilyList)((MS_tdxHandleTo3dData)p_stCharacter->h_3dData)->h_Family;
    lNumberOfState = LST2_M_StaticGetNumberOfElements(&hFamily->hForStateArray);
    if (lNumberOfState > 0 && xElement != 0)
    {
        p_stZSE = (tdstZoneSetEncapsulation *)SNA_fn_p_vWideAlloc(xElement, (unsigned long)lNumberOfState * sizeof(tdstZoneSetEncapsulation));
        if (p_stZSE == NULL)
            return p_stCsaList;
        LST2_M_StaticSetFirstElement(&p_stCsaList->hZoneSetEncapsulationList, p_stZSE)
        LST2_M_StaticSetNumberOfElements(&p_stCsaList->hZoneSetEncapsulationList, lNumberOfState)
        for (lElement = 0; lElement < lNbElements && xElement != 0; lElement++)
        {
            LST2_M_StaticGetElementNumber(&p_stCsaList->hZoneSetEncapsulationList, p_stZSE,
                                          SNA_fn_uwWideReadWord(xElement + C_ulZoneSetEncapsulationIndex), xI);
            fn_p_stLoadZoneSetList(p_stZSE, xElement);
            xElement = SNA_fn_xWideReadPointer(xElement + C_ulZoneSetEncapsulationNext);
        }
    }
#else
    (void)p_stCharacter;
    for (lElement = 0; lElement < lNbElements && xElement != 0; lElement++)
    {
        p_stZSE = fn_p_stLoadZoneSetList(NULL, xElement);
        if (p_stZSE == NULL)
            break;
        fn_vInsertZSEInZoneSetList(p_stCsaList, p_stZSE);
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulZoneSetEncapsulationNext);
    }
#endif /* LST2_StaticIsOptimised */
    return p_stCsaList;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckCsaList(void *_p_vNative, void *_p_vEngine)
{
    tdstCsaList *p_stN = (tdstCsaList *)_p_vNative;
    tdstCsaList *p_stE = (tdstCsaList *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hZoneSetEncapsulationList.hFirstElementSLk, eWideKindZoneSetEncapsulation);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZoneSetEncapsulationList.hLastElementSLk, eWideKindZoneSetEncapsulation);
    GAM_M_vWideCheckValue(p_stN, p_stE, hZoneSetEncapsulationList.lNumberOfElementsSLk);
}

void GAM_fn_vWideCheckZoneSetEncapsulation(void *_p_vNative, void *_p_vEngine)
{
    tdstZoneSetEncapsulation *p_stN = (tdstZoneSetEncapsulation *)_p_vNative;
    tdstZoneSetEncapsulation *p_stE = (tdstZoneSetEncapsulation *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindZoneSetEncapsulation);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stZoneSetList, eWideKindZoneSetList);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwIndex);
}

void GAM_fn_vWideCheckZoneSetList(void *_p_vNative, void *_p_vEngine)
{
    tdstZoneSetList *p_stN = (tdstZoneSetList *)_p_vNative;
    tdstZoneSetList *p_stE = (tdstZoneSetList *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdxIndexList.hFirstElementSLk, eWideKindZdxIndexElement);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdxIndexList.hLastElementSLk, eWideKindZdxIndexElement);
    GAM_M_vWideCheckValue(p_stN, p_stE, hZdxIndexList.lNumberOfElementsSLk);
}

void GAM_fn_vWideCheckZdxIndexElement(void *_p_vNative, void *_p_vEngine)
{
    tdstZdxIndexList *p_stN = (tdstZdxIndexList *)_p_vNative;
    tdstZdxIndexList *p_stE = (tdstZdxIndexList *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindZdxIndexElement);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwZdxIndex);
}
