/*
 =======================================================================================
  Name        : WideGmt.c
  Description : level data for targets with wide pointers: the game materials and their
                collide materials, built from the 32-bit images (RAYMAN2_WIDE_LEVELS,
                docs/PLAN.md "64-bit data"; the original engine's console loader:
                GMT/Specif/GmtLoad.c fn_h_LoadGameMaterial, GmtZnLod.c fn_h_LoadCollideMaterial)

  The console loader leaves a part at the value GMT_fn_hCreateGameMaterial gives it when the
  binary record names none; the PC's image holds the game material itself, a part's field
  either a pointer (a slot of the block's table) or the value the engine created it with.
 =======================================================================================
 */

#include <string.h>

#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GAM/Specif/WideLoad.h"

/* GMT_tdstGameMaterial, retail layout (0x10 bytes) */
#define C_ulGameMaterialVisualMaterial      0x00
#define C_ulGameMaterialMechanicsMaterial   0x04
#define C_ulGameMaterialSoundMaterial       0x08
#define C_ulGameMaterialCollideMaterial     0x0C

/* GMT_tdstCollideMaterial, retail layout (0x04 bytes) */
#define C_ulCollideMaterialTypeOfZone       0x00
#define C_ulCollideMaterialIdentifier       0x02

/* the invalid collide material as the image holds it */
#define C_ulInvalidCollideMaterial          0xFFFFFFFF

GMT_tdxHandleToCollideMaterial fn_h_LoadCollideMaterial(SNA_tdxWideAddress _xCollideMaterial)
{
    GMT_tdxHandleToCollideMaterial h_CollideMaterial;

    if (_xCollideMaterial == 0)
        return NULL;
    h_CollideMaterial = (GMT_tdxHandleToCollideMaterial)SNA_fn_p_vWideFind(_xCollideMaterial, eWideKindCollideMaterial);
    if (h_CollideMaterial != NULL)
        return h_CollideMaterial;
    h_CollideMaterial = (GMT_tdxHandleToCollideMaterial)SNA_fn_p_vWideAlloc(_xCollideMaterial, sizeof(GMT_tdstCollideMaterial));
    if (h_CollideMaterial == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xCollideMaterial, eWideKindCollideMaterial, h_CollideMaterial);
    h_CollideMaterial->wTypeOfZone = (short)SNA_fn_uwWideReadWord(_xCollideMaterial + C_ulCollideMaterialTypeOfZone);
    h_CollideMaterial->xIdentifier = (GMT_tdxMask)SNA_fn_uwWideReadWord(_xCollideMaterial + C_ulCollideMaterialIdentifier);
    return h_CollideMaterial;
}

GMT_tdxHandleToGameMaterial fn_h_LoadGameMaterial(SNA_tdxWideAddress _xGameMaterial)
{
    GMT_tdxHandleToGameMaterial h_GameMaterial;
    SNA_tdxWideAddress xField;

    if (_xGameMaterial == 0)
        return NULL;
    h_GameMaterial = (GMT_tdxHandleToGameMaterial)SNA_fn_p_vWideFind(_xGameMaterial, eWideKindGameMaterial);
    if (h_GameMaterial != NULL)
        return h_GameMaterial;
    h_GameMaterial = (GMT_tdxHandleToGameMaterial)SNA_fn_p_vWideAlloc(_xGameMaterial, sizeof(GMT_tdstGameMaterial));
    if (h_GameMaterial == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xGameMaterial, eWideKindGameMaterial, h_GameMaterial);

    GMT_M_vSetVisualMaterial(h_GameMaterial, fn_h_LoadVisualMaterial(
        SNA_fn_xWideReadPointer(_xGameMaterial + C_ulGameMaterialVisualMaterial)));
    GMT_M_vSetMechanicsMaterial(h_GameMaterial, fn_h_LoadMecMatCharacteristics(
        SNA_fn_xWideReadPointer(_xGameMaterial + C_ulGameMaterialMechanicsMaterial)));
    GMT_M_vSetSoundMaterial(h_GameMaterial, SNA_fn_lWideReadLong(_xGameMaterial + C_ulGameMaterialSoundMaterial));
    xField = _xGameMaterial + C_ulGameMaterialCollideMaterial;
    if (!SNA_fn_bWideIsSlot(xField) && SNA_fn_ulWideReadDword(xField) == C_ulInvalidCollideMaterial)
    {
        GMT_M_vSetCollideMaterial(h_GameMaterial, GMT_C_InvalidCollideMaterial);
    }
    else
    {
        GMT_M_vSetCollideMaterial(h_GameMaterial, fn_h_LoadCollideMaterial(SNA_fn_xWideReadPointer(xField)));
    }
    return h_GameMaterial;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GMT_fn_vWideCheckGameMaterial(void *_p_vNative, void *_p_vEngine)
{
    GMT_tdstGameMaterial *p_stN = (GMT_tdstGameMaterial *)_p_vNative;
    GMT_tdstGameMaterial *p_stE = (GMT_tdstGameMaterial *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hVisualMaterial, eWideKindVisualMaterial);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hMechanicsMaterial, eWideKindMecMatCharacteristics);
    GAM_M_vWideCheckValue(p_stN, p_stE, hSoundMaterial);
    if (p_stE->hCollideMaterial == GMT_C_InvalidCollideMaterial)
        GAM_M_vWideCheckValue(p_stN, p_stE, hCollideMaterial);
    else
        GAM_M_vWideCheckPointer(p_stN, p_stE, hCollideMaterial, eWideKindCollideMaterial);
}

void GMT_fn_vWideCheckCollideMaterial(void *_p_vNative, void *_p_vEngine)
{
    GMT_tdstCollideMaterial *p_stN = (GMT_tdstCollideMaterial *)_p_vNative;
    GMT_tdstCollideMaterial *p_stE = (GMT_tdstCollideMaterial *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, wTypeOfZone);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIdentifier);
}
