#include "GliDX6vf/GliDX6vf.h"

int __cdecl GLI_lFindDefinedPixelFormat(const DWORD *a8_ulPixelFormat)
{
    GLD_tdstPixelFormat *p_stDefined;
    int iIndex;

    if ((a8_ulPixelFormat[1] & 0x40) == 0) {
        return -1;
    }
    for (iIndex = 0; (p_stDefined = GLD_fn_p_stGetDefinedPixelFormat(iIndex)) != NULL; iIndex++) {
        if (p_stDefined->lPixelNbBits != (long)a8_ulPixelFormat[3]) {
            continue;
        }
        if ((a8_ulPixelFormat[1] & 1) == 0) {
            if (p_stDefined->bAlpha == 0 && GLI_lPixelFormatMasksMatch3(p_stDefined, a8_ulPixelFormat)) {
                return iIndex;
            }
        } else if (p_stDefined->bAlpha != 0 && GLI_lPixelFormatMasksMatch4(p_stDefined, a8_ulPixelFormat)) {
            return iIndex;
        }
    }
    return -1;
}
