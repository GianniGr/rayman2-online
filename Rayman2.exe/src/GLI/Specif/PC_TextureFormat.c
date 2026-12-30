#include "GLI/Specif/PC_TextureFormat.h"
#include "GLI/Specif/PC_DllInterface.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/GLD.h"
#include "GLI/PixFmt.h"
#include <string.h>

#include "cpa_std.h"

#define GLI_PC_C_lMaxDefinedPixelFormat 16

#define GLI_PC_M_ulPackTexel565(x) \
    ((((x) & 0xf80000) >> 3) + (((x) & 0xfc00) << 11) + (((x) & 0xf8) << 24))
#define GLI_PC_M_ulPackTexel4444(x) \
    (((x) & 0xf0000000) + (((x) & 0xf00000) >> 4) + (((x) & 0xf000) << 8) + (((x) & 0xf0) << 20))
#define GLI_PC_M_ulPackTexel1555(x) \
    (((x) & 0x80000000) + (((x) & 0xf80000) >> 3) + (((x) & 0xf800) << 10) + (((x) & 0xf8) << 23))

#include "GLI.h"
#include "GLI/Texture.h"

/* 0x0042c670 */
void __cdecl GLI_fn_vUnallocTextureInChannel(unsigned char ucChannel)
{
    int i;

    for (i = 0; i < C_lMaxNumberOfTexture; i++) {
        if (GLI_gs_aDEFTableOfTextureMemoryChannels[i] == ucChannel) {
            GLI_gs_aDEFTableOfTextureMemoryChannels[i] = GLI_TEXIsUnallocated;
            GLI_gs_aDEFTableOfTextureAlreadyRead[i] = NULL;
        }
    }
}

/* 0x0042c6b0 */
void __cdecl GLI_fn_vUnallocAllTextures(void)
{
    int i;

    for (i = 0; i < C_lMaxNumberOfTexture; i++) {
        GLI_gs_aDEFTableOfTextureAlreadyRead[i] = NULL;
    }
    for (i = 0; i < C_lMaxNumberOfTexture; i++) {
        GLI_gs_aDEFTableOfTextureMemoryChannels[i] = GLI_TEXIsUnallocated;
    }
}

int __cdecl GLI_lComputeTexturesSize(void)
{
    int   lTotal = 0;
    int   i;

    for (i = 0; i < C_lMaxNumberOfTexture; i++) {
        unsigned long ulKey = GLI_gs_aDEFTableOfTextureMemoryChannels[i];

        if (ulKey != GLI_TEXIsUnallocated) {

            GLI_tdstTexture *p_stTex = GLI_gs_aDEFTableOfTextureAlreadyRead[i];

            if (p_stTex != NULL) {
                /* 0x00504824 */
                lTotal += GLI_DRV_g_lGetSizeOfTexture(p_stTex);
            }
        }
    }
    return lTotal;
}
unsigned long __cdecl GLI_lGetBigestSizeOfTexture(void)
{
    int i;
    int lMax = 0;

    for (i = 0; i < C_lMaxNumberOfTexture; i++) {
        if (GLI_gs_aDEFTableOfTextureMemoryChannels[i] != GLI_TEXIsUnallocated &&
            GLI_gs_aDEFTableOfTextureAlreadyRead[i] != NULL) {
            int lPixels = (int)GLI_gs_aDEFTableOfTextureAlreadyRead[i]->uwRealHeight *
                          (int)GLI_gs_aDEFTableOfTextureAlreadyRead[i]->uwRealWidth;
            int lBytes = lPixels * 6;

            if ((GLI_gs_aDEFTableOfTextureAlreadyRead[i]->ulTextureCaps & GLI_C_lMAATexture) != 0) {
                lBytes += lBytes;
            }
            if (lMax < lBytes) {
                lMax = lBytes;
            }
        }
    }
    return (unsigned long)lMax;
}

void __cdecl GLI_vUnCompressExistantTexture(void)
{
    int i;
    for (i = 0; i < C_lMaxNumberOfTexture; i++) {
        unsigned long ulKey = GLI_gs_aDEFTableOfTextureMemoryChannels[i];
        GLI_tdstTexture *p_stTex;

        if (ulKey == GLI_TEXIsUnallocated) continue;

        p_stTex = GLI_gs_aDEFTableOfTextureAlreadyRead[i];
        if (p_stTex == NULL) continue;

        p_stTex->uwHeight = p_stTex->uwRealHeight;

        p_stTex = GLI_gs_aDEFTableOfTextureAlreadyRead[i];
        p_stTex->uwWidth = p_stTex->uwRealWidth;

        p_stTex = GLI_gs_aDEFTableOfTextureAlreadyRead[i];
        p_stTex->ulCompressionCounter = 0;
    }
}
