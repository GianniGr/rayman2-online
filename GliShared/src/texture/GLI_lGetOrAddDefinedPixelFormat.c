#include "GliDX6vf/GliDX6vf.h"

unsigned char __cdecl GLI_lGetOrAddDefinedPixelFormat(const DWORD *a8_ulPixelFormat)
{
    long lIndex = GLI_lFindDefinedPixelFormat(a8_ulPixelFormat);

    if (lIndex == -1) {
        GLD_tdstPixelFormat stFormat;

        GLI_vDerivePixelFormatRecord(&stFormat, a8_ulPixelFormat);
        lIndex = GLD_fn_lAddDefinedPixelFormat(&stFormat);
        if (lIndex == -1) {
            lIndex = 0;
        }
    }
    return (unsigned char)lIndex;
}
