#include "GliDX6vf/GliDX6vf.h"

int __cdecl GLI_lPixelFormatMasksMatch4(const struct GLD_stPixelFormat *p_stDefined, const DWORD *a8_ulPixelFormat)
{
    return GLI_lPixelFormatMasksMatch3(p_stDefined, a8_ulPixelFormat)
        && p_stDefined->ulAlphaMask == a8_ulPixelFormat[7];
}
