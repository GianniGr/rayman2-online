#include "GliDX6vf/GliDX6vf.h"

/* FIX(BUGS.md#38) */
void __cdecl GLI_vDerivePixelFormatRecord(struct GLD_stPixelFormat *p_stDerived, const DWORD *a8_ulPixelFormat)
{
    p_stDerived->xFormatNumber = 0;
    p_stDerived->bAlpha = (ACP_tdxBool)(a8_ulPixelFormat[1] & 1u);

    p_stDerived->lPixelNbBits = (long)a8_ulPixelFormat[3];
    p_stDerived->ulPixelMask = (unsigned int)GLI_lMakeBitMask((int)p_stDerived->lPixelNbBits);
    p_stDerived->lPixelNbBytes = p_stDerived->lPixelNbBits / 8;

    p_stDerived->ulRedMask = a8_ulPixelFormat[4];
    p_stDerived->lRedShift = GLI_lFindFirstSetBit(a8_ulPixelFormat[4]);
    p_stDerived->lRedNbBits = (long)GLI_lBitRunLength(a8_ulPixelFormat[4] >> p_stDerived->lRedShift);

    p_stDerived->ulGreenMask = a8_ulPixelFormat[5];
    p_stDerived->lGreenShift = GLI_lFindFirstSetBit(a8_ulPixelFormat[5]);
    p_stDerived->lGreenNbBits = (long)GLI_lBitRunLength(a8_ulPixelFormat[5] >> p_stDerived->lGreenShift);

    p_stDerived->ulBlueMask = a8_ulPixelFormat[6];
    p_stDerived->lBlueShift = GLI_lFindFirstSetBit(a8_ulPixelFormat[6]);
    p_stDerived->lBlueNbBits = (long)GLI_lBitRunLength(a8_ulPixelFormat[6] >> p_stDerived->lBlueShift);

    if (p_stDerived->bAlpha != 0) {
        p_stDerived->ulAlphaMask = a8_ulPixelFormat[7];
        p_stDerived->lAlphaShift = GLI_lFindFirstSetBit(a8_ulPixelFormat[7]);
        p_stDerived->lAlphaNbBits = (long)GLI_lBitRunLength(a8_ulPixelFormat[7] >> p_stDerived->lAlphaShift);
    } else {
        p_stDerived->ulAlphaMask = 0;
        p_stDerived->lAlphaShift = 0;
        p_stDerived->lAlphaNbBits = 0;
    }
}
