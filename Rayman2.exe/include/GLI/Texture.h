#pragma once

#define GLI_C_lTiledTexture             0x00000001
#define GLI_C_lNZTexture                0x00000002
#define GLI_C_lMipMapTexture            0x00000004
#define GLI_C_lAlphaTexture             0x00000008
#define GLI_C_lNZFilteredTexture        0x00000010
#define GLI_C_lAddTransparencyTexture   0x00000020
#define GLI_C_lNoZBufferWriteTexture    0x00000040
#define GLI_C_lPaletteTexture           0x00000080
#define GLI_C_lAlphaTest                0x00000100
#define GLI_C_lAAATexture				0x00000200
#define GLI_C_lMAATexture               0x00000400

#define GLI_C_lProceduralTexture        0x00000800

#define GLI_C_lTGATexture               0x80000000
#define GLI_C_lBMPTexture               0x40000000

#include "MTH/MTH3D.h"
/* 0x004250D0 */
extern void GLI_fn_vOpenBigFileTextures(char *p_szFileName);
extern void GLI_fn_vCloseBigFileTextures(void);

void __cdecl GLI_vRefreshAllCyclingTextures(MTH_tdxReal fCoefOfMultiplication);   /* 0x00424BD0 */

#include "TEX.H"

/* 0x00426550 */
struct GLI_tdstTexture_;
void __cdecl GLI_xLoadTextureInTexelField(struct GLI_tdstTexture_ *p_stTexture, void *pBuffer, BOOL bHideProgress);
