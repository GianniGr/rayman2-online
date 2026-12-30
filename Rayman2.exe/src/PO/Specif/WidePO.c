/*
 =======================================================================================
  Name        : WidePO.c
  Description : level data for targets with wide pointers: the physical objects, built from
                the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the
                original engine's console loader: PO/Specif/POLoad.c, fn_h_LoadPhysicalObject)

  The console loader loads the visual set and the collide set when the record names them; the
  PC's image holds the physical object itself, each part a pointer (a slot) or none, loaded
  through PO/Specif/WideVS.c and WideCS.c. The PC holds the bounding sphere too (the console has
  no such field).
 =======================================================================================
 */

#include <string.h>

#include "PO/POStruc.h"
#include "GAM/Specif/WideLoad.h"

/* PO_tdstPhysicalObject, retail layout (0x0C bytes) */
#define C_ulPhysicalObjectVisualSet         0x00
#define C_ulPhysicalObjectCollideSet        0x04
#define C_ulPhysicalObjectBoundingVolume    0x08

PO_tdstPhysicalObject *fn_h_LoadPhysicalObject(SNA_tdxWideAddress _xPhysicalObject)
{
    PO_tdstPhysicalObject *hPhysicalObject;

    if (_xPhysicalObject == 0)
        return NULL;
    hPhysicalObject = (PO_tdstPhysicalObject *)SNA_fn_p_vWideFind(_xPhysicalObject, eWideKindPhysicalObject);
    if (hPhysicalObject != NULL)
        return hPhysicalObject;
    hPhysicalObject = (PO_tdstPhysicalObject *)SNA_fn_p_vWideAlloc(_xPhysicalObject, sizeof(PO_tdstPhysicalObject));
    if (hPhysicalObject == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xPhysicalObject, eWideKindPhysicalObject, hPhysicalObject);
    hPhysicalObject->_hVisualSet =
        fn_h_LoadVisualSet(SNA_fn_xWideReadPointer(_xPhysicalObject + C_ulPhysicalObjectVisualSet));
    hPhysicalObject->_hCollideSet =
        fn_h_LoadCollideSet(SNA_fn_xWideReadPointer(_xPhysicalObject + C_ulPhysicalObjectCollideSet));
    hPhysicalObject->_hBoundingVolume =
        fn_hLoadBoundingVolume(SNA_fn_xWideReadPointer(_xPhysicalObject + C_ulPhysicalObjectBoundingVolume));
    return hPhysicalObject;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void PO_fn_vWideCheckPhysicalObject(void *_p_vNative, void *_p_vEngine)
{
    PO_tdstPhysicalObject *p_stN = (PO_tdstPhysicalObject *)_p_vNative;
    PO_tdstPhysicalObject *p_stE = (PO_tdstPhysicalObject *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, _hVisualSet, eWideKindVisualSet);
    GAM_M_vWideCheckPointer(p_stN, p_stE, _hCollideSet, eWideKindCollideSet);
    GAM_M_vWideCheckPointer(p_stN, p_stE, _hBoundingVolume, eWideKindBoundingSphere);
}
