/*
 =======================================================================================
  Name        : WideWLst.c
  Description : level data for targets with wide pointers: the way of a perso (its path and
                the index in it), built from the 32-bit images (RAYMAN2_WIDE_LEVELS,
                docs/PLAN.md "64-bit data"; the original engine's console loader:
                GAM/Specif/u_LdWLst.c, fn_h_LoadCharacterWay)
 =======================================================================================
 */

#include <string.h>

#include "AI/WP_Handl.h"
#define D_MSWay_StructureDefine

#include "GAM.h"
#include "GAM/Actions/MSWay.h"
#include "GAM/Specif/WideLoad.h"

/* tdstMSWay, retail layout (0x0C bytes) */
#define C_ulWayPath                     0x00
#define C_ulWayIndex                    0x04
#define C_ulWayIsCircular               0x08

MS_tdxHandleToMSWay fn_h_LoadCharacterWay(SNA_tdxWideAddress _xWay)
{
    MS_tdxHandleToMSWay hWay;

    if (_xWay == 0)
        return NULL;
    hWay = (MS_tdxHandleToMSWay)SNA_fn_p_vWideFind(_xWay, eWideKindWay);
    if (hWay != NULL)
        return hWay;
    hWay = (MS_tdxHandleToMSWay)SNA_fn_p_vWideAlloc(_xWay, sizeof(tdstMSWay));
    if (hWay == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xWay, eWideKindWay, hWay);
    /* the path (a graph): deferred with the graphs */
    hWay->m_lIndex = SNA_fn_lWideReadLong(_xWay + C_ulWayIndex);
    hWay->m_bIsCircular = (char)SNA_fn_ucWideReadByte(_xWay + C_ulWayIsCircular);
    return hWay;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckWay(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToMSWay p_stN = (MS_tdxHandleToMSWay)_p_vNative;
    MS_tdxHandleToMSWay p_stE = (MS_tdxHandleToMSWay)_p_vEngine;

    GAM_M_vWideCheckDeferred(p_stE, m_hPath);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_lIndex);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_bIsCircular);
}
