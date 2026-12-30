/*
 =======================================================================================
  Name        : WideCS.c
  Description : level data for targets with wide pointers: the collide sets, built from the
                32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original
                engine's console loader: PO/Specif/CSLoad.c, fn_h_LoadCollideSet)

  The console loader creates the collide set and sets the geometric object of the zone its
  record names (and builds the ZDR's octree). The PC's image holds the collide set itself: one
  geometric object per zone type or none; a ZDR's octree is in its geometric object.
 =======================================================================================
 */

#include <string.h>

#include "GEO.h"
#define PCS_MAIN
#include "PCS/PCS_Str.h"
#include "GAM/Specif/WideLoad.h"

/* tdstPhysicalCollSet, retail layout (0x10 bytes) */
#define C_ulPhysicalCollSetZdm          0x00
#define C_ulPhysicalCollSetZdd          0x04
#define C_ulPhysicalCollSetZde          0x08
#define C_ulPhysicalCollSetZdr          0x0C

tdstPhysicalCollSet *fn_h_LoadCollideSet(SNA_tdxWideAddress _xCollideSet)
{
    tdstPhysicalCollSet *hCollideSet;

    if (_xCollideSet == 0)
        return NULL;
    hCollideSet = (tdstPhysicalCollSet *)SNA_fn_p_vWideFind(_xCollideSet, eWideKindCollideSet);
    if (hCollideSet != NULL)
        return hCollideSet;
    hCollideSet = (tdstPhysicalCollSet *)SNA_fn_p_vWideAlloc(_xCollideSet, sizeof(tdstPhysicalCollSet));
    if (hCollideSet == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xCollideSet, eWideKindCollideSet, hCollideSet);
    hCollideSet->hZdm = fn_h_LoadGeometricObject(SNA_fn_xWideReadPointer(_xCollideSet + C_ulPhysicalCollSetZdm));
    hCollideSet->hZdd = fn_h_LoadGeometricObject(SNA_fn_xWideReadPointer(_xCollideSet + C_ulPhysicalCollSetZdd));
    hCollideSet->hZde = fn_h_LoadGeometricObject(SNA_fn_xWideReadPointer(_xCollideSet + C_ulPhysicalCollSetZde));
    hCollideSet->hZdr = fn_h_LoadGeometricObject(SNA_fn_xWideReadPointer(_xCollideSet + C_ulPhysicalCollSetZdr));
    return hCollideSet;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void PCS_fn_vWideCheckCollideSet(void *_p_vNative, void *_p_vEngine)
{
    tdstPhysicalCollSet *p_stN = (tdstPhysicalCollSet *)_p_vNative;
    tdstPhysicalCollSet *p_stE = (tdstPhysicalCollSet *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdm, eWideKindGeometricObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdd, eWideKindGeometricObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZde, eWideKindGeometricObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hZdr, eWideKindGeometricObject);
}
