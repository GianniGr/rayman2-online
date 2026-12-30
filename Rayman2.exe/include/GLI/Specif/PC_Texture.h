#ifndef GLI_SPECIF_PC_TEXTURE_H
#define GLI_SPECIF_PC_TEXTURE_H

#include <stdint.h>
#include "FIL/FIL_Pub.h"
#include "GLI/Specif/PC_Globals.h"

extern struct FIL_tdstConcatFile_ *GLI_g_hConcatTexturesFile;

/* 0x00426A00 */
void __cdecl GLI_vDownLoadTexture(int bReload);

/* a 32-bit texel */
/* 4-byte integers (long has 8 bytes on x86_64 Linux) */
typedef unsigned int    GLI_tdxTexel;
typedef int             GLI_tdxSignedTexel;

/* 0x00425C90 */
void __cdecl GLI_vDivideBitmapSurfaceBy2(GLI_tdxTexel *p_ulSrc,
                                        GLI_tdxSignedTexel *p_lDst,
                                        int lWidth,
                                        int lHeight);

void __cdecl GLI_vDivideBitmapSurfaceBy2NonZero(uint32_t *pSrc,
                                               uint32_t *pDst,
                                               int lWidth,
                                               int lHeight,
                                               uint32_t ulChroma);

/* 0x00425b50 */
void __cdecl GLI_vDivideBitmapBy2InXNonZero(uint32_t *pSrc,
                              uint32_t *pDst,
                              int lWidth,
                              int lHeight,
                              uint32_t ulChroma);

/* 0x00425be0 */
void __cdecl GLI_vDivideBitmapBy2InYNonZero(uint32_t *pSrc,
                              uint32_t *pDst,
                              int lWidth,
                              int lHeight,
                              uint32_t ulChroma);

/* 0x00425f40 */
void __cdecl TEX_vMirrorX(uint32_t *pBuffer, int lHeight, int lWidth);

/* 0x00425fa0 */
void __cdecl TEX_vMirrorY_WithInversion(uint32_t *pBuffer, int lHeight, int lWidth);

/* 0x00426000 */
void __cdecl TEX_vMirrorY(uint32_t *pBuffer, int lHeight, int lWidth);

/* 0x004251c0 */
void __cdecl GLI_vResetNZProperties(uint32_t *pPixels,
                              int lHeight,
                              int lWidth,
                              uint32_t ulReplacement);

/* 0x00425200 */
void __cdecl GLI_vComputeAlphaChannelForNZ(uint32_t *pPixels,
                              int lHeight,
                              int lWidth,
                              uint32_t ulKey);

/* 0x004254b0 */
void __cdecl GLI_fn_vFilterNZForAlphaTest(uint32_t *pPixels,
                              uint32_t  ulWidth,
                              int       lHeight,
                              uint32_t  ulKey);

/* 0x00425240 */
struct GLI_tdstTexture_;
void __cdecl GLI_vComputeNZFiltering(struct GLI_tdstTexture_ *p_stTexture, uint32_t *p_ulBuffer);

/* 0x00426050 */
void __cdecl GLI_xLoadTextureTGA(struct GLI_tdstTexture_ *p_stTexture, char *p_szFileName, uint32_t *pBuffer);

/* 0x00426320 */
void __cdecl GLI_xLoadTextureBMP(struct GLI_tdstTexture_ *p_stTexture, char *p_szFileName, uint32_t *pBuffer);

/* 0x00425d10 */
void __cdecl GLI_vDivideBitmapSurfaceBy2Palette(unsigned char *pIndexBuffer,
                                               unsigned char *pPalette,
                                               int            lStride,
                                               int            lHeight);

/* 0x00424EF0 */
void __cdecl GLI_PC_fn_vParseTexturesMemIni(char *szValue);

extern long g_lTextureMode;

long __cdecl GLI_lGetLog2n(long lSize);  /* 0x00425010 */

void __cdecl GLI_vReloadTextures(void);    /* 0x00426A40 */

/* 0x0045f7e0 */
void __cdecl VIG_fn_vAddToProgressBar(long lIncrement);

#endif
