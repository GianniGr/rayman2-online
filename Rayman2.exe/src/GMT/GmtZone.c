#include "GEO.h"
#include <stddef.h>

#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "acp_base.h"
#include "HDL/HDL.h"

/* 0x0042DDD0 */
GMT_tdxMask __cdecl GMT_fn_hGetCollideMaterialIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat)
{
    return GMT_M_wGetCollideMaterialIdentifier(_hCollideMat);
}

/* 0x0042DDE0 */
ACP_tdxBool __cdecl GMT_fn_xTestCollideMaterialTypeOfIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat,
                                                                unsigned short _uwType)
{
    unsigned short uwMask;
    unsigned short uwIdentifier;

    uwMask = 0x0001;
    uwMask = (unsigned short)(uwMask << _uwType);

    uwIdentifier = (unsigned short)GMT_fn_hGetCollideMaterialIdentifier(_hCollideMat);
    uwMask = (unsigned short)(uwMask & uwIdentifier);

    if (uwMask == 0)
        return FALSE;
    else
        return TRUE;
}

/* 0x0042DE00 */
ACP_tdxBool __cdecl GMT_fn_xMultipleTestCollideIdentifier(GMT_tdxHandleToCollideMaterial _hCollideMat,
                                                          GMT_tdxMask _xType)
{
    GMT_tdxMask xIdentifier;

    xIdentifier = GMT_fn_hGetCollideMaterialIdentifier(_hCollideMat);
    xIdentifier = (GMT_tdxMask)(xIdentifier & _xType);

    if (xIdentifier == _xType)
        return TRUE;
    else
        return FALSE;
}

/* 0x0042DE20 */
void __cdecl GMT_fn_vResetEntireMask(GMT_tdxMask *_p_xMask)
{
    *_p_xMask = 0x0000;
}
