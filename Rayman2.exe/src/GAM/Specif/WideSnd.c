/*
 =======================================================================================
  Name        : WideSnd.c
  Description : level data for targets with wide pointers: the sound of a perso (its
                roll-off), built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md
                "64-bit data"; the original engine's console loader: GAM/Specif/u_LdSnd.c,
                fn_h_LoadSound)
 =======================================================================================
 */

#include <string.h>

#define D_MSSound_StructureDefine

#include "GAM.h"
#include "SND/SND.h"
#include "GAM/Actions/MSSound.h"
#include "GAM/Specif/WideLoad.h"

/* tdstMSSound, retail layout (0x08 bytes) */
#define C_ulSoundDistSatur              0x00
#define C_ulSoundDistBackGround         0x04

MS_tdxHandleToMSSound fn_h_LoadSound(SNA_tdxWideAddress _xSound)
{
    MS_tdxHandleToMSSound h_Snd;

    if (_xSound == 0)
        return NULL;
    h_Snd = (MS_tdxHandleToMSSound)SNA_fn_p_vWideFind(_xSound, eWideKindSound);
    if (h_Snd != NULL)
        return h_Snd;
    h_Snd = (MS_tdxHandleToMSSound)SNA_fn_p_vWideAlloc(_xSound, sizeof(struct tdstMSSound_));
    if (h_Snd == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xSound, eWideKindSound, h_Snd);
    h_Snd->stRollOff.rDistSatur = (SndReal)SNA_fn_lWideReadLong(_xSound + C_ulSoundDistSatur);
    h_Snd->stRollOff.rDistBackGround = (SndReal)SNA_fn_lWideReadLong(_xSound + C_ulSoundDistBackGround);
    return h_Snd;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckSound(void *_p_vNative, void *_p_vEngine)
{
    MS_tdxHandleToMSSound p_stN = (MS_tdxHandleToMSSound)_p_vNative;
    MS_tdxHandleToMSSound p_stE = (MS_tdxHandleToMSSound)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, stRollOff.rDistSatur);
    GAM_M_vWideCheckValue(p_stN, p_stE, stRollOff.rDistBackGround);
}
