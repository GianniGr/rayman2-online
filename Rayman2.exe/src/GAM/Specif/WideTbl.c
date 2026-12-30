/*
 =======================================================================================
  Name        : WideTbl.c
  Description : level data for targets with wide pointers: the objects tables, their elements,
                events and custom zooms, built from the 32-bit images (RAYMAN2_WIDE_LEVELS,
                docs/PLAN.md "64-bit data"; the original engine's console loader:
                GAM/Specif/TBLLoad.c, fn_h_LoadObjectsTable, fn_vLoadCustomZoomObject)
 =======================================================================================
 */

#include <string.h>

#include "GAM.h"
#include "GAM/ObjsTbls.h"
#include "GAM/STRUCTUR/State.h"
#include "GAM/Specif/WideLoad.h"

/* tdstObjectsTablesList, retail layout (0x10 bytes) */
#define C_ulObjectsTableNextBrother     0x00    /* the family's list (single link) */
#define C_ulObjectsTableObjectsTable    0x04
#define C_ulObjectsTableInitObjectsTable 0x08
#define C_ulObjectsTableNumberOfElement 0x0C
#define C_ulObjectsTableZDxUsed         0x0E

/* tdstObjectsTableElement, retail layout (0x14 bytes, the stride of a table's array) */
#define C_ulElementCustomZoom           0x00
#define C_ulElementTarget               0x04
#define C_ulElementChannelNumber        0x08
#define C_ulElementTypeOfTarget         0x0C
#define C_ulElementPhoneme              0x0E
#define C_ulElementIntensity            0x0F
#define C_ulElementExpression           0x10
#define C_ulElementPad                  0x11
#define C_ulSizeofElement               0x14

/* tdstEventInTable, retail layout (0x08 bytes) */
#define C_ulEventEvent                  0x00
#define C_ulEventTypeOfEvent            0x04
#define C_ulEventPriority               0x05
#define C_ulEventFirstCall              0x06
#define C_ulEventPeriod                 0x07

static MTH3D_tdstVector *fn_p_stLoadCustomZoom(SNA_tdxWideAddress _xZoom)
{
    MTH3D_tdstVector *p_stZoom;

    if (_xZoom == 0)
        return NULL;
    p_stZoom = (MTH3D_tdstVector *)SNA_fn_p_vWideFind(_xZoom, eWideKindVector);
    if (p_stZoom != NULL)
        return p_stZoom;
    p_stZoom = (MTH3D_tdstVector *)SNA_fn_p_vWideAlloc(_xZoom, sizeof(MTH3D_tdstVector));
    if (p_stZoom == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xZoom, eWideKindVector, p_stZoom);
    p_stZoom->xX = SNA_fn_fWideReadFloat(_xZoom);
    p_stZoom->xY = SNA_fn_fWideReadFloat(_xZoom + 4);
    p_stZoom->xZ = SNA_fn_fWideReadFloat(_xZoom + 8);
    return p_stZoom;
}

tdstEventInTable *fn_p_stLoadEventInTable(SNA_tdxWideAddress _xEvent)
{
    tdstEventInTable *p_stEvent;

    if (_xEvent == 0)
        return NULL;
    p_stEvent = (tdstEventInTable *)SNA_fn_p_vWideFind(_xEvent, eWideKindEventInTable);
    if (p_stEvent != NULL)
        return p_stEvent;
    p_stEvent = (tdstEventInTable *)SNA_fn_p_vWideAlloc(_xEvent, sizeof(tdstEventInTable));
    if (p_stEvent == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xEvent, eWideKindEventInTable, p_stEvent);
    p_stEvent->ucTypeOfEvent = SNA_fn_ucWideReadByte(_xEvent + C_ulEventTypeOfEvent);
    p_stEvent->ucPriority = SNA_fn_ucWideReadByte(_xEvent + C_ulEventPriority);
    p_stEvent->ucFirstCall = SNA_fn_ucWideReadByte(_xEvent + C_ulEventFirstCall);
    p_stEvent->ucPeriod = SNA_fn_ucWideReadByte(_xEvent + C_ulEventPeriod);
    /* a sound event: the sound table's (.snd), as the engine's sound load writes it; a generic
       event: its value */
    if (p_stEvent->ucTypeOfEvent == C_ucSOUND_EVENT)
        SNA_fn_vWideLoadSoundEvent(&p_stEvent->p_xEvent, _xEvent + C_ulEventEvent);
    else
        p_stEvent->p_xEvent = (void *)(size_t)SNA_fn_ulWideReadDword(_xEvent + C_ulEventEvent);
    return p_stEvent;
}

static void fn_vLoadObjectsTableElement(tdstObjectsTableElement *p_stObject, SNA_tdxWideAddress xObject)
{
    unsigned long ulPad;

    p_stObject->p_stCustomZoom = fn_p_stLoadCustomZoom(SNA_fn_xWideReadPointer(xObject + C_ulElementCustomZoom));
    p_stObject->uwChannelNumber = SNA_fn_ulWideReadDword(xObject + C_ulElementChannelNumber);
    p_stObject->wTypeOfTarget = SNA_fn_uwWideReadWord(xObject + C_ulElementTypeOfTarget);
    /* the target by its type: events and physical objects loaded; animations, lights, cameras,
       mirrors deferred (their loaders) */
    if (p_stObject->wTypeOfTarget == C_wTdO_Event)
        p_stObject->h_Target = fn_p_stLoadEventInTable(SNA_fn_xWideReadPointer(xObject + C_ulElementTarget));
    else if (p_stObject->wTypeOfTarget == C_wTdO_PhysicalObject)
        p_stObject->h_Target = fn_h_LoadPhysicalObject(SNA_fn_xWideReadPointer(xObject + C_ulElementTarget));
    p_stObject->ucPhoneme = SNA_fn_ucWideReadByte(xObject + C_ulElementPhoneme);
    p_stObject->ucIntensity = SNA_fn_ucWideReadByte(xObject + C_ulElementIntensity);
    p_stObject->ucExpression = SNA_fn_ucWideReadByte(xObject + C_ulElementExpression);
    for (ulPad = 0; ulPad < sizeof(p_stObject->_pad11); ulPad++)
        p_stObject->_pad11[ulPad] = SNA_fn_ucWideReadByte(xObject + C_ulElementPad + ulPad);
}

/* a table's array of elements; every element is remembered, as an array may be named by
   both of the table's fields */
static tdstObjectsTableElement *fn_d_stLoadObjectsTableArray(SNA_tdxWideAddress _xArray, unsigned short _uwNbElements)
{
    tdstObjectsTableElement *d_stArray;
    unsigned short uwElement;

    if (_xArray == 0)
        return NULL;
    d_stArray = (tdstObjectsTableElement *)SNA_fn_p_vWideFind(_xArray, eWideKindObjectsTableElement);
    if (d_stArray != NULL)
        return d_stArray;
    d_stArray = (tdstObjectsTableElement *)SNA_fn_p_vWideAlloc(
        _xArray, (unsigned long)(_uwNbElements ? _uwNbElements : 1) * sizeof(tdstObjectsTableElement));
    if (d_stArray == NULL)
        return NULL;
    for (uwElement = 0; uwElement < _uwNbElements; uwElement++)
        SNA_fn_bWideRemember(_xArray + C_ulSizeofElement * uwElement, eWideKindObjectsTableElement, &d_stArray[uwElement]);
    for (uwElement = 0; uwElement < _uwNbElements; uwElement++)
        fn_vLoadObjectsTableElement(&d_stArray[uwElement], _xArray + C_ulSizeofElement * uwElement);
    return d_stArray;
}

tdxHandleToObjectsTablesList fn_h_LoadObjectsTable(SNA_tdxWideAddress _xTable)
{
    tdxHandleToObjectsTablesList h_Table;

    if (_xTable == 0)
        return NULL;
    h_Table = (tdxHandleToObjectsTablesList)SNA_fn_p_vWideFind(_xTable, eWideKindObjectsTable);
    if (h_Table != NULL)
        return h_Table;
    h_Table = (tdxHandleToObjectsTablesList)SNA_fn_p_vWideAlloc(_xTable, sizeof(tdstObjectsTablesList));
    if (h_Table == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xTable, eWideKindObjectsTable, h_Table);

    /* the family's list as the image holds it (WideFml.c, fn_vLoadObjectsTablesList) */
    SNA_fn_vWideLoadRef(&h_Table->hNextBrotherSLk, sizeof(void *),
                        SNA_fn_xWideReadPointer(_xTable + C_ulObjectsTableNextBrother), eWideKindObjectsTable);
    h_Table->wNumberOfElement = SNA_fn_uwWideReadWord(_xTable + C_ulObjectsTableNumberOfElement);
    h_Table->wZDxUsed = SNA_fn_uwWideReadWord(_xTable + C_ulObjectsTableZDxUsed);
    h_Table->d_stObjectsTable = fn_d_stLoadObjectsTableArray(
        SNA_fn_xWideReadPointer(_xTable + C_ulObjectsTableObjectsTable), h_Table->wNumberOfElement);
    h_Table->d_stInitObjectsTable = fn_d_stLoadObjectsTableArray(
        SNA_fn_xWideReadPointer(_xTable + C_ulObjectsTableInitObjectsTable), h_Table->wNumberOfElement);
    return h_Table;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckObjectsTable(void *_p_vNative, void *_p_vEngine)
{
    tdstObjectsTablesList *p_stN = (tdstObjectsTablesList *)_p_vNative;
    tdstObjectsTablesList *p_stE = (tdstObjectsTablesList *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherSLk, eWideKindObjectsTable);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_stObjectsTable, eWideKindObjectsTableElement);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_stInitObjectsTable, eWideKindObjectsTableElement);
    GAM_M_vWideCheckValue(p_stN, p_stE, wNumberOfElement);
    GAM_M_vWideCheckValue(p_stN, p_stE, wZDxUsed);
}

void GAM_fn_vWideCheckObjectsTableElement(void *_p_vNative, void *_p_vEngine)
{
    tdstObjectsTableElement *p_stN = (tdstObjectsTableElement *)_p_vNative;
    tdstObjectsTableElement *p_stE = (tdstObjectsTableElement *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stCustomZoom, eWideKindVector);
    if (p_stE->wTypeOfTarget == C_wTdO_Event)
        GAM_M_vWideCheckPointer(p_stN, p_stE, h_Target, eWideKindEventInTable);
    else if (p_stE->wTypeOfTarget == C_wTdO_PhysicalObject)
        GAM_M_vWideCheckPointer(p_stN, p_stE, h_Target, eWideKindPhysicalObject);
    else
        GAM_M_vWideCheckDeferred(p_stE, h_Target);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwChannelNumber);
    GAM_M_vWideCheckValue(p_stN, p_stE, wTypeOfTarget);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucPhoneme);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucIntensity);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucExpression);
    GAM_M_vWideCheckValue(p_stN, p_stE, _pad11);
}

void GAM_fn_vWideCheckEventInTable(void *_p_vNative, void *_p_vEngine)
{
    tdstEventInTable *p_stN = (tdstEventInTable *)_p_vNative;
    tdstEventInTable *p_stE = (tdstEventInTable *)_p_vEngine;

    /* a sound event: checked after the engine's .snd load (GAM_fn_vWideCheckSoundEvents) */
    if (p_stE->ucTypeOfEvent != C_ucSOUND_EVENT)
        GAM_M_vWideCheckValue(p_stN, p_stE, p_xEvent);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucTypeOfEvent);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucPriority);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucFirstCall);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucPeriod);
}

void GAM_fn_vWideCheckVector(void *_p_vNative, void *_p_vEngine)
{
    MTH3D_tdstVector *p_stN = (MTH3D_tdstVector *)_p_vNative;
    MTH3D_tdstVector *p_stE = (MTH3D_tdstVector *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, xX);
    GAM_M_vWideCheckValue(p_stN, p_stE, xY);
    GAM_M_vWideCheckValue(p_stN, p_stE, xZ);
}
