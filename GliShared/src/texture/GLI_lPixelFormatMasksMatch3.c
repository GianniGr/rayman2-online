#include "GliDX6vf/GliDX6vf.h"

int __cdecl GLI_lPixelFormatMasksMatch3(const struct GLD_stPixelFormat *p_stDefined, const DWORD *a8_ulPixelFormat)
{
    return p_stDefined->ulRedMask == a8_ulPixelFormat[4]
        && p_stDefined->ulGreenMask == a8_ulPixelFormat[5]
        && p_stDefined->ulBlueMask == a8_ulPixelFormat[6];
}
