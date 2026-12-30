/*
 =======================================================================================
  Name        : WideMicr.c
  Description : level data for targets with wide pointers: the micro of a perso (a matrix
                and its activation), built from the 32-bit images (RAYMAN2_WIDE_LEVELS,
                docs/PLAN.md "64-bit data"; the original engine's console loader:
                GAM/Specif/u_LdMicr.c, fn_h_LoadMicro)
 =======================================================================================
 */

#include <string.h>

#include "GAM.h"
#include "GAM/Actions/MS_Micro.h"
#include "GAM/Specif/WideLoad.h"

/* tdstMicro, retail layout (0x08 bytes) */
#define C_ulMicroMatrix                 0x00
#define C_ulMicroIsActive               0x04

MS_tdxHandleToMicro fn_h_LoadMicro(SNA_tdxWideAddress _xMicro)
{
    MS_tdxHandleToMicro hMicro;

    if (_xMicro == 0)
        return NULL;
    hMicro = (MS_tdxHandleToMicro)SNA_fn_p_vWideFind(_xMicro, eWideKindMicro);
    if (hMicro != NULL)
        return hMicro;
    hMicro = (MS_tdxHandleToMicro)SNA_fn_p_vWideAlloc(_xMicro, sizeof(struct tdstMicro_));
    if (hMicro == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xMicro, eWideKindMicro, hMicro);
    hMicro->hMicroMatrix = fn_p_stLoadMatrix(SNA_fn_xWideReadPointer(_xMicro + C_ulMicroMatrix));
    hMicro->bIsActive = SNA_fn_ucWideReadByte(_xMicro + C_ulMicroIsActive);
    return hMicro;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckMicro(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToMicro p_stN = (MS_tdxHandleToMicro)_p_vNative;
    MS_tdxHandleToMicro p_stE = (MS_tdxHandleToMicro)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hMicroMatrix, eWideKindMatrix);
    GAM_M_vWideCheckValue(p_stN, p_stE, bIsActive);
}
