#include <stddef.h>

#include "HDL/GmtHandl.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtVProt.h"
#include "GMT/GmtFunct.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "ERM/CpaError.h"

#include "GLI/Material.h"

#include "MMG/CpaMmg.h"
#include "GEO/MMGGEO.h"
#include "GEO/GeoMem.h"
#include "MMG/ErrMmg.h"

#include "MEC/hMecMatC.h"

GMT_tdxHandleToGameMaterial __cdecl GMT_fn_hCreateFor3DOS(void)
{
    GMT_tdxHandleToGameMaterial hNewGameMaterial = NULL;

    GEO_M_CPAMalloc(hNewGameMaterial, GMT_tdxHandleToGameMaterial, sizeof(struct GMT_tdstGameMaterial_), E_uwGEONotEnoughtMemory);

    if (hNewGameMaterial != NULL)
    {

        DNM_fn_vInvalidateMatCharacteristics(&(hNewGameMaterial->hMechanicsMaterial));
        hNewGameMaterial->hVisualMaterial = (ACP_tdxHandleOfMaterial)NULL;
        hNewGameMaterial->hSoundMaterial = (SND_tdxHandleToSoundMaterial)GMT_C_InvalidSoundMaterial;
        hNewGameMaterial->hCollideMaterial = (GMT_tdxHandleToCollideMaterial)GMT_C_InvalidCollideMaterial;
        return hNewGameMaterial;
    }
    return NULL;
}

/* 0x0042DCD0 */
void __cdecl GMT_fn_vCopyFor3DOS(GMT_tdxHandleToGameMaterial _hDst,
                                  GMT_tdxHandleToGameMaterial _hSrc)
{
	ACP_tdxHandleOfMaterial hVisual,hCopyOfVisual;

	hVisual=GMT_fn_hGetVisualMaterial(_hSrc);
	GLI_xDuplicateMaterial (&hCopyOfVisual,hVisual);
	GMT_M_vSetVisualMaterial(_hDst,hCopyOfVisual);

	GMT_M_vSetSoundMaterial(_hDst,GMT_M_hGetSoundMaterial(_hSrc));
	GMT_M_vSetCollideMaterial(_hDst,GMT_M_hGetCollideMaterial(_hSrc));
	GMT_M_vSetMechanicsMaterial(_hDst,GMT_M_hGetMechanicsMaterial(_hSrc));

}

/* 0x0042DD10 */
void __cdecl GMT_fn_vDestroyFor3DOS(GMT_tdxHandleToGameMaterial _hOld)
{
    GEO_M_CPAFree(_hOld);
}
