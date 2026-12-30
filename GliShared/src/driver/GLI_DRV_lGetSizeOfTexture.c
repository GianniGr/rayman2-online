#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"

#include <string.h>
#include "GLI.h"

long __cdecl GLI_DRV_lGetSizeOfTexture(struct GLI_tdstTexture_ *p_stTexture)
{
    unsigned long flags;
    char formatClass;
    char plane;
    unsigned int uwHeight;
    unsigned int uwWidth;

    if (GLI_g_SavedBpp == 0x20) {
        flags = p_stTexture->ulTextureCaps;
        if ((flags & 0x80) != 0) {
            formatClass = 3;
        } else if ((flags & 0x118) != 0) {
            formatClass = 5;
        } else {
            formatClass = 4;
        }
    } else if (GLI_g_SavedBpp == 0x10) {
        flags = p_stTexture->ulTextureCaps;
        if ((flags & 0x80) != 0) {
            formatClass = 3;
        } else if ((flags & 0x8) != 0) {
            formatClass = 0;
        } else if ((flags & 0x110) != 0) {
            formatClass = 1;
        } else {
            formatClass = 2;
        }
    } else {
        formatClass = 2;
    }
    plane = p_stTexture->lNumberOfLod != 0;
    uwHeight = p_stTexture->uwHeight;
    uwWidth = p_stTexture->uwWidth;
    return (long)GLI_ulGetTextureMemoryCost(formatClass, plane, uwWidth, uwHeight);
}
