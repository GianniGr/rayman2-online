#include <stddef.h>

#include "HDL/GmtHandl.h"
#include "GMT/GmtProto.h"
#include "GMT/ErmGmt.h"
#include "GMT/GmtFunct.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "ERM/CpaError.h"

#include "GMT/GmtStruc.h"

/* 0x004A0CBC */
unsigned char g_ucGmtModuleId = 0xFF;

#include "MEC/hMecMatC.h"

/* 0x0042DAD0 */
void __cdecl GMT_fn_vInitGameMaterialErrorAndMemory(void)
{
    if (g_ucGmtModuleId == C_ucModuleNotInitialized)
        g_ucGmtModuleId = Erm_fn_ucInitErrMsg();
}

/* 0x0042DAF0 */
GMT_tdxHandleToGameMaterial __cdecl GMT_fn_hCreateGameMaterial(void)
{
    if (GMT_p_fn_hVirtualCreate)
        return GMT_p_fn_hVirtualCreate();
    else
        return NULL;
}

/* 0x0042DB00 */
unsigned long __cdecl GMT_fn_b_ulIsValid(GMT_tdxHandleToGameMaterial _hMaterial)
{
    return (_hMaterial != (GMT_tdxHandleToGameMaterial)GMT_C_ulInvalidHandle) &&
           (_hMaterial != NULL);
}

/* 0x0042DB20 */
void __cdecl GMT_fn_vSetVisualMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
                                       ACP_tdxHandleOfMaterial _hVisualMat)
{
    GMT_M_vSetVisualMaterial(_hGameMat, _hVisualMat);
}

/* 0x0042DB30 */
GMT_tdxHandleToCollideMaterial __cdecl GMT_fn_hGetCollideMaterial(GMT_tdxHandleToGameMaterial _hGameMat)
{
    return GMT_M_hGetCollideMaterial(_hGameMat);
}

/* 0x0042DB40 */
ACP_tdxBool __cdecl GMT_fn_xTestCollideIdentifierTypeOfGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
                                                                    unsigned short _uwType)
{
    GMT_tdxHandleToCollideMaterial hCollideMat;

    hCollideMat = GMT_fn_hGetCollideMaterial(_hGameMat);
    if (hCollideMat == (GMT_tdxHandleToCollideMaterial)GMT_C_InvalidCollideMaterial)
        return FALSE;
    return GMT_fn_xTestCollideMaterialTypeOfIdentifier(hCollideMat, _uwType);
}

/* 0x0042DB70 */
ACP_tdxBool __cdecl GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(GMT_tdxHandleToGameMaterial _hGameMat,
                                                                          GMT_tdxMask _xType)
{
    GMT_tdxHandleToCollideMaterial hCollideMat;

    if (_xType == 0)
        return TRUE;

    hCollideMat = GMT_fn_hGetCollideMaterial(_hGameMat);
    if (!hCollideMat || hCollideMat == GMT_C_InvalidCollideMaterial)
        return FALSE;
    return GMT_fn_xMultipleTestCollideIdentifier(hCollideMat, _xType);
}

/* 0x0042DE30 */
DNM_tdxHandleToMecMatCharacteristics __cdecl GMT_fn_hGetMechanicsMaterial(GMT_tdxHandleToGameMaterial _hGameMat)
{
    return GMT_M_hGetMechanicsMaterial(_hGameMat);
}

/* 0x004194B0 */
SND_tdxHandleToSoundMaterial __cdecl GMT_fn_hGetSoundMaterial(GMT_tdxHandleToGameMaterial _hGameMat)
{
    return GMT_M_hGetSoundMaterial(_hGameMat);
}

/* 0x00419B90 */
ACP_tdxHandleOfMaterial __cdecl GMT_fn_hGetVisualMaterial(GMT_tdxHandleToGameMaterial _hGameMat)
{
    return GMT_M_hGetVisualMaterial(_hGameMat);
}
