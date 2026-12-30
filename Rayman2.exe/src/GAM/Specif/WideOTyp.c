/*
 =======================================================================================
  Name        : WideOTyp.c
  Description : level data for targets with wide pointers: the object type lists (family,
                model and personal type names), built from the 32-bit images
                (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; no console loader: the
                original's consoles keep no type names)

  The level's .gpt holds the three anchors of g_stObjectTypes (GAM/Initeng.c reads them
  whole); the lists hold the fix's elements, then the level's. Each list is built as the family
  list is (GAM/Specif/WideFml.c): from its last element back through the previous elements,
  added through the list macros in a list of its own; on x86 the engine's anchor is the
  engine's read, so each element's father is the engine's anchor.
 =======================================================================================
 */

#include <stdlib.h>
#include <string.h>

#include "GAM/ObjType.h"
#include "GAM/Specif/WideLoad.h"

/* tdstObjectTypeElement, retail layout (0x14 bytes) */
#define C_ulObjectTypeNextElement       0x00
#define C_ulObjectTypePrevElement       0x04
#define C_ulObjectTypeName              0x0C
#define C_ulObjectTypeElementPriority   0x10

/* tdstObjectType, retail layout: three anchors (first, last, count) */
#define C_ulSizeofObjectTypeAnchor      0x0C
#define C_ulObjectTypeAnchorLast        0x04
#define C_lNbObjectTypeLists            3
#define C_lMaxObjectTypes               0x10000

static tdhHandleToObjectTypeElement fn_h_LoadObjectTypeElement(SNA_tdxWideAddress _xElement)
{
    tdhHandleToObjectTypeElement hElement;

    if (_xElement == 0)
        return NULL;
    hElement = (tdhHandleToObjectTypeElement)SNA_fn_p_vWideFind(_xElement, eWideKindObjectTypeElement);
    if (hElement != NULL)
        return hElement;
    hElement = (tdhHandleToObjectTypeElement)SNA_fn_p_vWideAlloc(_xElement, sizeof(tdstObjectTypeElement));
    if (hElement == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xElement, eWideKindObjectTypeElement, hElement);
    /* next, previous and father: set by the list */
    hElement->szName = GAM_fn_szWideLoadString(SNA_fn_xWideReadPointer(_xElement + C_ulObjectTypeName));
    hElement->ucElementPriority = SNA_fn_ucWideReadByte(_xElement + C_ulObjectTypeElementPriority);
    return hElement;
}

/* the elements from the first: the chain of previous elements read back from the last one,
   then each element added in order */
static void fn_vAddElementAndPrevious(LST2_M_DynamicAnchorDeclaration(tdhHandleToObjectTypeElement) *_p_stList,
                                      SNA_tdxWideAddress _xLastElement)
{
    tdhHandleToObjectTypeElement hElement;
    SNA_tdxWideAddress *d_xElement;
    SNA_tdxWideAddress xElement;
    long lNbElements = 0;

    for (xElement = _xLastElement; xElement != 0 && lNbElements < C_lMaxObjectTypes; lNbElements++)
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulObjectTypePrevElement);
    d_xElement = (SNA_tdxWideAddress *)malloc(lNbElements * sizeof(SNA_tdxWideAddress) + 1);
    if (d_xElement == NULL)
        return;
    xElement = _xLastElement;
    for (lNbElements = 0; xElement != 0 && lNbElements < C_lMaxObjectTypes; lNbElements++)
    {
        d_xElement[lNbElements] = xElement;
        xElement = SNA_fn_xWideReadPointer(xElement + C_ulObjectTypePrevElement);
    }
    while (lNbElements > 0)
    {
        hElement = fn_h_LoadObjectTypeElement(d_xElement[--lNbElements]);
        if (hElement == NULL)
            continue;
        LST2_M_DynamicInitElement(hElement);
        LST2_M_DynamicAddTail(_p_stList, hElement);
    }
    free(d_xElement);
}

/* one list of g_stObjectTypes, from the last element its anchor names (_lList: family, model,
   personal) */
void GAM_fn_vWideLoadObjectTypeList(long _lList, SNA_tdxWideAddress _xLastElement)
{
    LST2_M_DynamicAnchorDeclaration(tdhHandleToObjectTypeElement) stList;
    LST2_M_DynamicAnchorDeclaration(tdhHandleToObjectTypeElement) *p_stEngineAnchor;
    tdhHandleToObjectTypeElement hElement;

    if (_lList < 0 || _lList >= C_lNbObjectTypeLists)
        return;
    p_stEngineAnchor = _lList == 0 ? &g_stObjectTypes.hFamilyType
                     : _lList == 1 ? &g_stObjectTypes.hModelType : &g_stObjectTypes.hPersonalType;
    memset(&stList, 0, sizeof(stList));
    fn_vAddElementAndPrevious(&stList, _xLastElement);
    for (hElement = LST2_M_DynamicGetFirstElement(&stList); hElement != NULL;
         hElement = LST2_M_DynamicGetNextElement(hElement))
        hElement->hFatherDyn = (void *)p_stEngineAnchor;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckObjectTypeElement(void *_p_vNative, void *_p_vEngine)
{
    tdstObjectTypeElement *p_stN = (tdstObjectTypeElement *)_p_vNative;
    tdstObjectTypeElement *p_stE = (tdstObjectTypeElement *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindObjectTypeElement);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindObjectTypeElement);
    GAM_M_vWideCheckValue(p_stN, p_stE, hFatherDyn);
    GAM_M_vWideCheckPointer(p_stN, p_stE, szName, eWideKindString);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucElementPriority);
}
