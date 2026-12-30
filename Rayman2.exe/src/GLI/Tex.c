#include "GLI/Material.h"
#include "GLI/Cache.h"
#include "MTH/MTH3D.h"
#include "GLI/Texture.h"
#include "GLI/Specif/PC_Texture.h"
#include "FIL/FIL_Pub.h"
#include "GLI/Specif/PC_Globals.h"
#include "acp_opfi.h"
#include <string.h>
#include <stdio.h>

#include "ERM/CpaError.h"
#include "GLI/Init_Gli.h"
#include "GLI/Specif/PC_InitGli.h"
#include "GLI/Specif/GLI_Drivers.h"
#include "GAM/Specif/PC_GameITF.h"

long g_lTextureMode = 6;   /* 0x004a077c */

#include "GLI/Memory.h"
#include "GLI/load.h"
#include "GLI/GLD.h"
#include "GEO/MMGGEO.h"
#include "GEO/ErrGEO.h"

#include "GAM.h"
#include "MMG/Specif/PC_DscFile.h"

#define GLI_HALF_SUM_MASK_32 0x7f7f7f7fu

void                 *GLI_gs_p_ConvertBufferMipMapping;                  /* 0x00503D50 */
unsigned long         GLI_g_ulNumberOfLoadedTexture;                     /* 0x00502660 */
long                  GLI_gs_lNumberOfTextureToCreate;                   /* 0x00501644 */
struct GLI_tdstTexture_ *GLI_gs_aDEFTableOfTextureAlreadyRead[1024];     /* 0x00502680 */
unsigned long         GLI_gs_aDEFTableOfTextureMemoryChannels[1024];     /* 0x00501660 */
unsigned long         GLI_gsCurrentMemoryChannel;                        /* 0x00503D54 */

/* 0x4A7280 */
struct FIL_tdstConcatFile_ *GLI_g_hConcatTexturesFile = NULL;

void __cdecl GLI_PC_fn_vParseTexturesMemIni(char *szValue)
{
    if (!_stricmp(szValue, "Vram"))
        g_lTextureMode = 0;
    else if (!_stricmp(szValue, "Vram+"))
        g_lTextureMode = 1;
    else if (!_stricmp(szValue, "Vram4"))
        g_lTextureMode = 2;
    else if (!_stricmp(szValue, "Vram8"))
        g_lTextureMode = 3;
    else if (!_stricmp(szValue, "Agp"))
        g_lTextureMode = 6;
    else if (!_stricmp(szValue, "Agp4"))
        g_lTextureMode = 4;
    else if (!_stricmp(szValue, "Agp8"))
        g_lTextureMode = 5;
    else
        g_lTextureMode = 6;
}

long __cdecl GLI_lGetTextureMode(void)
{
    return g_lTextureMode;
}

/* 0x00424fe0 */
void __cdecl GLI_TEX_vSignalCurrentMemoryChannel(unsigned char ucChannel)
{
    GLI_gsCurrentMemoryChannel = ucChannel;
}

/* 0x00424FF0 */
void __cdecl GLI_TEX_vKillMemoryChannel(unsigned char ucChannel)
{
    GLI_vUnloadTexture();
    GLI_fn_vUnallocTextureInChannel(ucChannel);
}

long __cdecl GLI_lGetLog2n(long lSize)
{
    if (lSize > 0x2000)
        return 13;
    if (lSize > 0x1000)
        return 12;
    if (lSize > 0x800)
        return 11;
    if (lSize > 0x400)
        return 10;
    if (lSize > 0x200)
        return 9;
    if (lSize > 0x100)
        return 8;
    if (lSize > 0x80)
        return 7;
    if (lSize > 0x40)
        return 6;
    if (lSize > 0x20)
        return 5;
    if (lSize > 0x10)
        return 4;
    if (lSize > 0x8)
        return 3;
    if (lSize > 0x4)
        return 2;
    return (lSize > 2);
}

/* 0x004250c0 */
void GLI_vIniTextRead( void )
{
    GLI_fn_vUnallocAllTextures();
    GLI_gs_lNumberOfTextureToCreate = 0;
}
void __cdecl GLI_fn_vOpenBigFileTextures(char *p_szArchivePath)
{
    char szOriginalPath[256];

    GLI_g_hConcatTexturesFile = FIL_fn_vOpenConcatFile(p_szArchivePath);
    if (GLI_g_hConcatTexturesFile == NULL) {

        strcpy(szOriginalPath, p_szArchivePath);

        sprintf(p_szArchivePath, "%c\\\\%s",
                (int)g_cCDROM, szOriginalPath);

        GLI_g_hConcatTexturesFile = FIL_fn_vOpenConcatFile(p_szArchivePath);
        while (GLI_g_hConcatTexturesFile == NULL) {
            int iResult = Erm_fn_iMessageBox(
                "Please insert the CD",
                "Please insert the CD",
                MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL);
            if (iResult == 2) {
                GLI_FatalExitOrSleep();
            }
            GLI_g_hConcatTexturesFile = FIL_fn_vOpenConcatFile(p_szArchivePath);
        }

        strcpy(p_szArchivePath, szOriginalPath);
    }
}

/* 0x004251b0 */
void __cdecl GLI_fn_vCloseBigFileTextures(void)
{
    FIL_fn_vCloseConcatFile(&GLI_g_hConcatTexturesFile);  /* 0x00493590 */
}

static __inline uint32_t GLI_AveragePair32(uint32_t ulA, uint32_t ulB)
{
    return ((ulB >> 1) & GLI_HALF_SUM_MASK_32) +
           ((ulA >> 1) & GLI_HALF_SUM_MASK_32);
}

#define GLI_M_vAveragePair32Chroma(Dst, ulA, ulB, ulChroma)                 \
    if ((((ulA) ^ (ulChroma)) & 0x00ffffffu) != 0) {   \
        if ((((ulB) ^ (ulChroma)) & 0x00ffffffu) != 0) {   \
            (Dst) = GLI_AveragePair32((ulA), (ulB));                        \
            if ((((ulChroma) ^ (Dst)) & 0x00ffffffu) == 0) (Dst) ^= 0x100u;   \
        }                                                                   \
        else (Dst) = (ulA);                                                 \
    }                                                                       \
    else (Dst) = (ulB);

#define GLI_PC_C_ulColorMask  0x00ffffffUL
#define GLI_PC_C_ulAlphaMask  0xff000000UL
#define GLI_PC_C_ulRedMask    0x00ff0000UL
#define GLI_PC_C_ulGreenMask  0x0000ff00UL
#define GLI_PC_C_ulBlueMask   0x000000ffUL

#define GLI_PC_M_AddNeighbourColor(_ulPixel)                                    \
    if ((_ulPixel) & GLI_PC_C_ulAlphaMask)                                      \
    {                                                                           \
        xR += (float)(((_ulPixel) & GLI_PC_C_ulRedMask) >> 16) / 9.0f;          \
        xG += (float)(((_ulPixel) & GLI_PC_C_ulGreenMask) >> 8) / 9.0f;         \
        xB += (float)((_ulPixel) & GLI_PC_C_ulBlueMask) / 9.0f;                 \
    }

#include "GLI.h"
#include "GLI/Specif/PC_DevInfo.h"

#define GLI_PC_C_ulEvenChannelMask  0xfefefefeUL

#define GLI_PC_M_MixNeighbourColor(_ulPixel)                                    \
    if ((_ulPixel) & GLI_PC_C_ulAlphaMask)                                      \
        ulColor = (((_ulPixel) & GLI_PC_C_ulEvenChannelMask) >> 1) + ((ulColor & GLI_PC_C_ulEvenChannelMask) >> 1);

#include "GLI/PixFmt.h"
#include "GLI/Specif/PC_TextureFormat.h"
#include "TEX.H"
#include "GLI/Specif/PC_TextureCompression.h"

/* 0x00503D58 */
long GLI_gs_lConvertBufferMipMappingSizeInBytes;

#include "GLI/mater_st.h"
#ifdef RAYMAN2_DREAMCAST_LEVELS
#include "GLI/GLI_pvrtex.h"
#endif /* RAYMAN2_DREAMCAST_LEVELS */

void __cdecl GLI_vResetNZProperties(uint32_t *pPixels,
                              int lHeight,
                              int lWidth,
                              uint32_t ulReplacement)
{
    uint32_t *pEnd = pPixels + (lWidth * lHeight);

    while (pPixels < pEnd) {
        if ((*pPixels & 0xff000000u) < 0xc0000000u) {
            *pPixels = ulReplacement;
        }
        ++pPixels;
    }
}

void __cdecl GLI_vComputeAlphaChannelForNZ(uint32_t *pPixels,
                              int lHeight,
                              int lWidth,
                              uint32_t ulKey)
{
    uint32_t *pEnd = pPixels + (lWidth * lHeight);

    while (pPixels < pEnd) {
        uint32_t ulPixel = *pPixels;
        if ((ulPixel & 0x00ffffffu) == ulKey) {
            *pPixels = ulPixel & 0x00ffffffu;
        } else {
            *pPixels = ulPixel | 0xff000000u;
        }
        ++pPixels;
    }
}
void __cdecl GLI_vComputeNZFiltering(GLI_tdstTexture *p_stTexture, uint32_t *p_ulBuffer)
{
    long lNextY, lPrevY, lNextX, lPrevX;
    unsigned long ulCol, ulRow;
    GLI_tdxTexel *p_ulPix;
    unsigned long ulColor;
    unsigned long ulKey;

    ulKey = p_stTexture->ulChromakeyColorRGBA & GLI_PC_C_ulColorMask;
    p_ulPix = (GLI_tdxTexel *)p_ulBuffer;

    if ((p_stTexture->uwWidth == 1) && (p_stTexture->uwHeight == 1))
        return;

    for (ulRow = 0; ulRow < (unsigned long)(p_stTexture->uwWidth * p_stTexture->uwHeight); ulRow += p_stTexture->uwWidth)
    {
        for (ulCol = 0; ulCol < p_stTexture->uwWidth; ulCol++)
        {
            if ((*(p_ulPix + ulCol + ulRow) & GLI_PC_C_ulColorMask) == ulKey)
                *(p_ulPix + ulCol + ulRow) &= GLI_PC_C_ulColorMask;
            else
                *(p_ulPix + ulCol + ulRow) |= GLI_PC_C_ulAlphaMask;
        }
    }

    for (ulRow = 0; ulRow < (unsigned long)(p_stTexture->uwWidth * p_stTexture->uwHeight); ulRow += p_stTexture->uwWidth)
    {
        for (ulCol = 0; ulCol < p_stTexture->uwWidth; ulCol++)
        {

            lNextY = p_stTexture->uwWidth;
            lPrevY = -p_stTexture->uwWidth;
            lNextX = 1;
            lPrevX = -1;
            if (ulRow == 0)
                lPrevY = lNextY;
            if (ulRow == (unsigned long)((p_stTexture->uwHeight - 1) * p_stTexture->uwWidth))
                lNextY = lPrevY;
            if (ulCol == 0)
                lPrevX = lNextX;
            if (ulCol == (unsigned long)(p_stTexture->uwWidth - 1))
                lNextX = lPrevX;

            ulColor = 0;
            if (!(*(p_ulPix + ulCol + ulRow) & GLI_PC_C_ulAlphaMask))
            {
                GLI_PC_M_MixNeighbourColor(*(p_ulPix + lNextX + ulCol + ulRow))
                GLI_PC_M_MixNeighbourColor(*(p_ulPix + lPrevX + ulCol + ulRow))
                GLI_PC_M_MixNeighbourColor(*(p_ulPix + lNextY + ulCol + ulRow))
                GLI_PC_M_MixNeighbourColor(*(p_ulPix + lNextX + lNextY + ulCol + ulRow))
                GLI_PC_M_MixNeighbourColor(*(p_ulPix + lPrevX + lNextY + ulCol + ulRow))
                GLI_PC_M_MixNeighbourColor(*(p_ulPix + lPrevY + ulCol + ulRow))
                GLI_PC_M_MixNeighbourColor(*(p_ulPix + lNextX + lPrevY + ulCol + ulRow))
                GLI_PC_M_MixNeighbourColor(*(p_ulPix + lPrevX + lPrevY + ulCol + ulRow))
                *(p_ulPix + ulCol + ulRow) = ulColor & GLI_PC_C_ulColorMask;
            }
        }
    }
}

/* 0x004254b0 */
void __cdecl GLI_fn_vFilterNZForAlphaTest(uint32_t *pPixels,
                              uint32_t  ulWidth,
                              int       lHeight,
                              uint32_t  ulKey)
{
    uint32_t *p_ulCur, *p_ulEnd;
    uint32_t ulSize, ulRow, ulCol, ulColor;
    int lPrevY, lNextY, lPrevX, lNextX;
    float xR, xG, xB;
    char cNbKeyNeighbour;

    if ((ulWidth == 1) && (lHeight == 1))
        return;

    p_ulEnd = pPixels + ulWidth * lHeight;
    ulKey &= GLI_PC_C_ulColorMask;
    for (p_ulCur = pPixels; p_ulCur < p_ulEnd; p_ulCur++)
    {
        if ((*p_ulCur & GLI_PC_C_ulColorMask) == ulKey)
            *p_ulCur = *p_ulCur & GLI_PC_C_ulColorMask;
        else
            *p_ulCur = *p_ulCur | GLI_PC_C_ulAlphaMask;
    }

    ulSize = ulWidth * lHeight;
    for (ulRow = 0; ulRow < ulSize; ulRow += ulWidth)
    {

        lPrevY = ((ulRow == 0) ? 1 : -1) * ulWidth;
        lNextY = ((ulRow == (lHeight - 1) * ulWidth) ? -1 : 1) * ulWidth;
        for (ulCol = 0; ulCol < ulWidth; ulCol++)
        {
            lNextX = (ulCol == ulWidth - 1) ? -1 : 1;
            lPrevX = (ulCol == 0) ? 1 : -1;
            p_ulCur = pPixels + ulCol + ulRow;
            if (!(*p_ulCur & GLI_PC_C_ulAlphaMask))
            {

                xR = xB = xG = 0.0f;
                GLI_PC_M_AddNeighbourColor(p_ulCur[lNextX])
                GLI_PC_M_AddNeighbourColor(p_ulCur[lPrevX])
                GLI_PC_M_AddNeighbourColor(p_ulCur[lNextY])
                GLI_PC_M_AddNeighbourColor(p_ulCur[lNextX + lNextY])
                GLI_PC_M_AddNeighbourColor(p_ulCur[lPrevX + lNextY])
                GLI_PC_M_AddNeighbourColor(p_ulCur[lPrevY])
                GLI_PC_M_AddNeighbourColor(p_ulCur[lNextX + lPrevY])
                GLI_PC_M_AddNeighbourColor(p_ulCur[lPrevX + lPrevY])
                ulColor = (unsigned long)xR << 16;
                ulColor |= (unsigned long)xG << 8;
                ulColor |= (unsigned long)xB;
                *p_ulCur = ulColor & GLI_PC_C_ulColorMask;
            }
            else
            {

                cNbKeyNeighbour = 0;
                if (!(p_ulCur[lNextX] & GLI_PC_C_ulAlphaMask))
                    cNbKeyNeighbour++;
                if (!(p_ulCur[lPrevX] & GLI_PC_C_ulAlphaMask))
                    cNbKeyNeighbour++;
                if (!(p_ulCur[lNextY] & GLI_PC_C_ulAlphaMask))
                    cNbKeyNeighbour++;
                if (!(p_ulCur[lNextX + lNextY] & GLI_PC_C_ulAlphaMask))
                    cNbKeyNeighbour++;
                if (!(p_ulCur[lPrevX + lNextY] & GLI_PC_C_ulAlphaMask))
                    cNbKeyNeighbour++;
                if (!(p_ulCur[lPrevY] & GLI_PC_C_ulAlphaMask))
                    cNbKeyNeighbour++;
                if (!(p_ulCur[lNextX + lPrevY] & GLI_PC_C_ulAlphaMask))
                    cNbKeyNeighbour++;
                if (!(p_ulCur[lPrevX + lPrevY] & GLI_PC_C_ulAlphaMask))
                    cNbKeyNeighbour++;
                if (cNbKeyNeighbour >= 7)
                    *p_ulCur = *p_ulCur & GLI_PC_C_ulColorMask;
            }
        }
    }
}

/* 0x00425a90 */
void __cdecl GLI_vDivideBitmapBy2InX(GLI_tdxTexel *p_ulSrc, GLI_tdxSignedTexel *p_lDst, int lStride, int lSize)
{
    int lHalf = lSize >> 1;
    int lRowLen = lStride;
    GLI_tdxTexel *p_ulCur;
    GLI_tdxSignedTexel *p_lCur;
    GLI_tdxSignedTexel *p_lEnd;

    if (1 < lHalf)
    {
        p_ulCur = p_ulSrc;
        p_lCur = p_lDst;
        p_lEnd = p_lDst + lHalf * lRowLen;
        for (; p_lCur < p_lEnd; p_lCur++, p_ulCur += 2)
            *p_lCur = ((p_ulCur[0] & GLI_PC_C_ulEvenChannelMask) >> 1) + ((p_ulCur[1] & GLI_PC_C_ulEvenChannelMask) >> 1);
    }
}

/* 0x00425ae0 */
void __cdecl GLI_vDivideBitmapBy2InY(GLI_tdxTexel *p_ulSrc, GLI_tdxSignedTexel *p_lDst, int lSize, int lRowLen)
{
    int lCols = lRowLen;
    int lRows = lSize >> 1;
    int lCol, lRow;
    GLI_tdxTexel *p_ulCur;
    GLI_tdxSignedTexel *p_lCur;

    if (1 < lRows)
    {
        p_ulCur = p_ulSrc;
        p_lCur = p_lDst;
        for (lRow = 0; lRow < lRows; lRow++)
        {
            for (lCol = 0; lCol < lCols; lCol++)
            {
                *p_lCur = ((*p_ulCur & GLI_PC_C_ulEvenChannelMask) >> 1) + ((p_ulCur[lRowLen] & GLI_PC_C_ulEvenChannelMask) >> 1);
                p_lCur++;
                p_ulCur++;
            }
            p_ulCur += lRowLen;
        }
    }
}

void __cdecl GLI_vDivideBitmapBy2InXNonZero(uint32_t *pSrc,
                              uint32_t *pDst,
                              int lWidth,
                              int lHeight,
                              uint32_t ulChroma)
{
    int lHalfHeight = lHeight >> 1;
    uint32_t *pEnd;

    if (lHalfHeight <= 1) {
        return;
    }

    pEnd = pDst + (lHalfHeight * lWidth);
    while (pDst < pEnd) {
        uint32_t ulA = pSrc[0], ulB = pSrc[1];
        GLI_M_vAveragePair32Chroma(*pDst, ulA, ulB, ulChroma)
        pDst++;
        pSrc += 2;
    }
}

void __cdecl GLI_vDivideBitmapBy2InYNonZero(uint32_t *pSrc,
                              uint32_t *pDst,
                              int lWidth,
                              int lHeight,
                              uint32_t ulChroma)
{
    int lCols = lHeight;
    int lRows = lWidth >> 1;
    int lCol, lRow;
    uint32_t *pSrcCur;
    uint32_t *pDstCur;
    uint32_t ulA, ulB;

    if (1 < lRows)
    {
        pSrcCur = pSrc;
        pDstCur = pDst;
        for (lRow = 0; lRow < lRows; lRow++)
        {
            for (lCol = 0; lCol < lCols; lCol++)
            {
                ulA = *pSrcCur;
                ulB = pSrcCur[lHeight];
                GLI_M_vAveragePair32Chroma(*pDstCur, ulA, ulB, ulChroma)
                pDstCur++;
                pSrcCur++;
            }
            pSrcCur += lHeight;
        }
    }
}

void __cdecl GLI_vDivideBitmapSurfaceBy2(GLI_tdxTexel *p_ulSrc,
                                        GLI_tdxSignedTexel *p_lDst,
                                        int lWidth,
                                        int lHeight)
{
    GLI_vDivideBitmapBy2InX(p_ulSrc, p_lDst, lWidth, lHeight);
    GLI_vDivideBitmapBy2InY(p_ulSrc, p_lDst, lWidth >> 1, lHeight);
}

void __cdecl GLI_vDivideBitmapSurfaceBy2NonZero(uint32_t *pSrc,
                                               uint32_t *pDst,
                                               int lWidth,
                                               int lHeight,
                                               uint32_t ulChroma)
{
    GLI_vDivideBitmapBy2InXNonZero(pSrc, pDst, lWidth, lHeight, ulChroma);
    GLI_vDivideBitmapBy2InYNonZero(pSrc, pDst, lWidth >> 1, lHeight, ulChroma);
}

/* 0x00425d10 */
static __inline void GLI_PC_fn_vColorToYIQ(unsigned char *p_ucColor, float *p_xYIQ)
{
    *p_xYIQ++ = 0.587 * p_ucColor[1] + 0.299 * p_ucColor[2] + 0.114 * p_ucColor[0];
    *p_xYIQ++ = 0.596 * p_ucColor[2] - 0.274 * p_ucColor[1] - 0.322 * p_ucColor[0];
    *p_xYIQ = 0.211 * p_ucColor[2] - 0.522 * p_ucColor[1] + 0.311 * p_ucColor[0];
}

void __cdecl GLI_vDivideBitmapSurfaceBy2Palette(unsigned char *pIndexBuffer,
                                               unsigned char *pPalette,
                                               int            lStride,
                                               int            lHeight)
{
    float a_xPal[256][3];
    float a_xSum[3];
    unsigned long ulBest, ulIndex;
    float *p_xPal;
    unsigned char *p_ucCur, *p_ucNext, *p_ucDst, *p_ucEndRow, *p_ucEnd;
    float xDist, xDiff, xMin;

    p_xPal = &a_xPal[0][0];
    for (p_ucCur = pPalette; p_ucCur < pPalette + 256 * 4; p_ucCur += 4)
    {
        GLI_PC_fn_vColorToYIQ(p_ucCur, p_xPal);
        p_xPal += 3;
    }

    p_ucCur = pIndexBuffer;
    p_ucNext = pIndexBuffer + lStride;
    p_ucDst = pIndexBuffer;
    p_ucEnd = pIndexBuffer + lHeight * lStride;
    /* FIX(BUGS.md#25) */
    /* a first pixel with no palette entry near enough keeps its own index (retail: a register's
       leftover) */
    ulBest = *pIndexBuffer;
    while (p_ucCur < p_ucEnd)
    {
        p_ucEndRow = p_ucCur + lStride;
        while (p_ucCur < p_ucEndRow)
        {
            a_xSum[0] = a_xPal[*p_ucCur][0];
            a_xSum[1] = a_xPal[*p_ucCur][1];
            a_xSum[2] = a_xPal[*p_ucCur][2];
            p_ucCur++;
            a_xSum[0] += a_xPal[*p_ucCur][0];
            a_xSum[1] += a_xPal[*p_ucCur][1];
            a_xSum[2] += a_xPal[*p_ucCur][2];
            p_ucCur++;
            a_xSum[0] += a_xPal[*p_ucNext][0];
            a_xSum[1] += a_xPal[*p_ucNext][1];
            a_xSum[2] += a_xPal[*p_ucNext][2];
            p_ucNext++;
            a_xSum[0] = (a_xSum[0] + a_xPal[*p_ucNext][0]) / 4.0;
            a_xSum[1] = (a_xSum[1] + a_xPal[*p_ucNext][1]) / 4.0;
            a_xSum[2] = (a_xSum[2] + a_xPal[*p_ucNext][2]) / 4.0;
            p_ucNext++;

            xMin = 10000.0f;
            ulIndex = 0;
            for (p_xPal = &a_xPal[0][0]; p_xPal < &a_xPal[0][0] + 256 * 3; )
            {
                xDiff = a_xSum[0] - *p_xPal++;
                xDist = xDiff * xDiff;
                xDiff = a_xSum[1] - *p_xPal++;
                xDist += xDiff * xDiff;
                xDiff = a_xSum[2] - *p_xPal++;
                xDist += xDiff * xDiff;
                if (xDist < xMin)
                {
                    ulBest = ulIndex;
                    xMin = xDist;
                }
                ulIndex++;
            }
            *p_ucDst++ = (unsigned char)ulBest;
        }
        p_ucCur += lStride;
        p_ucNext += lStride;
    }
}

void __cdecl TEX_vMirrorX(uint32_t *pBuffer, int lHeight, int lWidth)
{
    uint32_t *pStart = pBuffer;
    uint32_t *pSrc = pBuffer + (lHeight * lWidth) - 1;
    uint32_t *pRowStart;
    uint32_t *pForwardDst;
    uint32_t *pDst = pBuffer + (lHeight * lWidth * 2) - lHeight - 1;

    while (pSrc > pStart)
    {
        pRowStart = pSrc - lHeight;
        pForwardDst = pDst + 1;
        while (pSrc > pRowStart)
        {
            *pForwardDst++ = *pSrc;
            *pDst-- = *pSrc;
            pSrc--;
        }
        pSrc = pRowStart;
        pDst -= lHeight;
    }
}

void __cdecl TEX_vMirrorY_WithInversion(uint32_t *pBuffer, int lHeight, int lWidth)
{
    uint32_t *pDst;
    uint32_t *pSrc;
    uint32_t *pRowEnd;
    uint32_t *pCur;
    uint32_t *pEnd = pBuffer + (lWidth * lHeight);

    pDst = pEnd;
    for (pSrc = pBuffer; pSrc < pEnd; pSrc++)
        *pDst++ = *pSrc;

    pRowEnd = pBuffer + (lWidth * lHeight * 2);
    pDst = pBuffer;
    for (pSrc = pRowEnd - lHeight; pSrc >= pEnd; pSrc -= lHeight)
    {
        for (pCur = pSrc; pCur < pRowEnd; pCur++)
            *pDst++ = *pCur;
        pRowEnd = pSrc;
    }
}

void __cdecl TEX_vMirrorY(uint32_t *pBuffer, int lHeight, int lWidth)
{
    uint32_t *pDst, *pRowEnd, *pRowStart, *pSrc;

    pDst = pBuffer + lHeight * lWidth;
    pRowEnd = pBuffer + lHeight * lWidth;
    for (pRowStart = pRowEnd - lHeight; pRowStart >= pBuffer; pRowStart -= lHeight)
    {
        for (pSrc = pRowStart; pSrc < pRowEnd; pSrc++)
            *pDst++ = *pSrc;
        pRowEnd = pRowStart;
    }
}

void __cdecl GLI_xLoadTextureTGA(struct GLI_tdstTexture_ *p_stTexture, char *p_szFileName, uint32_t *pBuffer)
{
    uint32_t *p_ulDst, *p_ulEnd;
    unsigned char *p_ucSrc;
    uint32_t i, ulAnd;
    char szFile[260];
    unsigned char *p_ucAlpha, *p_ucEndAlpha;
    unsigned char ucTmp;
    void *p_vPalette;
    FIL_tdstGF stGF;

    strcpy(szFile, p_szFileName);
    strcpy(strrchr(szFile, '.'), ".gf");

    FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(GLI_g_hConcatTexturesFile, GLI_fn_szGetPathOfTexture(), szFile, &stGF);
    if (stGF.stFileHeader.ucBpp != 0)
    {
        stGF.stFileHeader.ucBpp *= 8;
        p_stTexture->uwRealWidth = p_stTexture->uwWidth = (unsigned short)stGF.stFileHeader.ulWidth;
        p_stTexture->uwRealHeight = p_stTexture->uwHeight = (unsigned short)stGF.stFileHeader.ulHeight;

        if (stGF.stFileHeader.ucBpp == 32)
        {
            p_stTexture->ulTextureCaps |= GLI_C_lAlphaTexture;
            ulAnd = 0xffffffff;
            for (i = 0; i < (uint32_t)(p_stTexture->uwWidth * p_stTexture->uwHeight); i++)
            {
                pBuffer[i] = (((((stGF.p_ucBitMap[i * 4 + 3] << 8) | stGF.p_ucBitMap[i * 4]) << 8) | stGF.p_ucBitMap[i * 4 + 1]) << 8) | stGF.p_ucBitMap[i * 4 + 2];
                ulAnd &= pBuffer[i];
            }

            if ((ulAnd & 0xf0000000) == 0xf0000000)
                p_stTexture->ulTextureCaps &= ~GLI_C_lAlphaTexture;
            if ((p_stTexture->ulTextureCaps & GLI_C_lAlphaTexture) && (p_stTexture->ulTextureCaps & GLI_C_lAddTransparencyTexture))
                p_stTexture->ulTextureCaps &= ~GLI_C_lAddTransparencyTexture;
        }
        else if (stGF.stFileHeader.ucBpp == 24)
        {
            p_ulDst = pBuffer;
            p_ulEnd = pBuffer + p_stTexture->uwWidth * p_stTexture->uwHeight;
            for (p_ucSrc = stGF.p_ucBitMap; p_ulDst < p_ulEnd; p_ulDst++)
            {
                *p_ulDst = (((p_ucSrc[0] << 8) | p_ucSrc[1]) << 8) | p_ucSrc[2];
                p_ucSrc += 3;
            }
        }
        else if (stGF.stFileHeader.ucBpp == 8)
        {
            if (GLI_g_stCaps.ulTextureCaps & E_TEX_Support8P)
            {

                p_stTexture->p_vColorTable = stGF.p_ucPalette;
                p_ucAlpha = stGF.p_ucPalette + 3;
                p_ucEndAlpha = p_ucAlpha + 256 * 4;
                for (; p_ucAlpha < p_ucEndAlpha; p_ucAlpha += 4)
                    *p_ucAlpha = 0xff;
                memcpy(pBuffer, stGF.p_ucBitMap, p_stTexture->uwWidth * p_stTexture->uwHeight * stGF.stFileHeader.ucBpp / 8);
            }
            else
            {

                p_vPalette = p_stTexture->p_vColorTable;
                for (i = 0; i < 256; i++)
                {
                    ucTmp = ((unsigned char *)p_vPalette)[i * 4];
                    ((unsigned char *)p_vPalette)[i * 4] = ((unsigned char *)p_vPalette)[i * 4 + 2];
                    ((unsigned char *)p_vPalette)[i * 4 + 2] = ucTmp;
                }
                p_ucSrc = stGF.p_ucBitMap;
                for (i = 0; i < (uint32_t)(p_stTexture->uwWidth * p_stTexture->uwHeight); i++)
                    pBuffer[i] = ((uint32_t *)p_vPalette)[*p_ucSrc++];

                TMP_fn_vFree(&p_vPalette);
                /* FIX(BUGS.md#26) */
                /* the texture no longer points at the freed palette */
                p_stTexture->p_vColorTable = NULL;
            }
        }
        else
        {
            Erm_M_UpdateLastError(GEO, C_ucErmDefaultChannel, E_uwGEOCanNotloadBitmap, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, p_szFileName);
        }
        {
            /* the header is packed: its pointer may lie unaligned */
            unsigned char *p_ucBitMap = stGF.p_ucBitMap;

            FIL_fn_vFreeBMP(&p_ucBitMap);
        }
    }
}

void __cdecl GLI_xLoadTextureBMP(struct GLI_tdstTexture_ *p_stTexture, char *p_szFileName, uint32_t *pBuffer)
{
    char szFile[260];
    unsigned char *p_ucBitMap = NULL;
    uint32_t i, ulAnd;
    unsigned long ulHeight, ulWidth;
    unsigned char ucBpp;
    FIL_tdstGF stGF;

    strcpy(szFile, p_szFileName);
    strcpy(strrchr(szFile, '.'), ".gf");
    FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(GLI_g_hConcatTexturesFile, GLI_fn_szGetPathOfTexture(), szFile, &stGF);
    ucBpp = stGF.stFileHeader.ucBpp;
    ulWidth = stGF.stFileHeader.ulWidth;
    ulHeight = stGF.stFileHeader.ulHeight;
    p_ucBitMap = stGF.p_ucBitMap;
    if (p_ucBitMap != NULL)
    {
        ucBpp *= 8;
        p_stTexture->uwRealWidth = p_stTexture->uwWidth = (unsigned short)ulWidth;
        p_stTexture->uwRealHeight = p_stTexture->uwHeight = (unsigned short)ulHeight;

        if (ucBpp == 32)
        {
            p_stTexture->ulTextureCaps |= GLI_C_lAlphaTexture;
            ulAnd = 0xffffffff;
            for (i = 0; i < (uint32_t)(p_stTexture->uwWidth * p_stTexture->uwHeight); i++)
            {
                pBuffer[i] = (((((p_ucBitMap[i * 4 + 3] << 8) | p_ucBitMap[i * 4]) << 8) | p_ucBitMap[i * 4 + 1]) << 8) | p_ucBitMap[i * 4 + 2];
                ulAnd &= pBuffer[i];
            }

            if ((ulAnd & 0xf0000000) == 0xf0000000)
                p_stTexture->ulTextureCaps &= ~GLI_C_lAlphaTexture;
        }
        else if (ucBpp == 24)
        {
            for (i = 0; i < (uint32_t)(p_stTexture->uwWidth * p_stTexture->uwHeight); i++)
                pBuffer[i] = (((p_ucBitMap[i * 3] << 8) | p_ucBitMap[i * 3 + 1]) << 8) | p_ucBitMap[i * 3 + 2];
        }
        else if (ucBpp == 8)
        {

            p_stTexture->ulTextureCaps |= GLI_C_lPaletteTexture;
            p_stTexture->p_vColorTable = TMP_fnp_vMalloc(256 * 4);
            memcpy(p_stTexture->p_vColorTable, p_ucBitMap, 256 * 4);

            /* FIX(BUGS.md#27) */
            /* one byte per index (retail copied eight times as many) */
            memcpy(pBuffer, p_ucBitMap + 256 * 4, p_stTexture->uwWidth * p_stTexture->uwHeight);
        }
        else
        {
            Erm_M_UpdateLastError(GEO, C_ucErmDefaultChannel, E_uwGEOCanNotloadBitmap, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, p_szFileName);
        }
    }
    FIL_fn_vFreeBMP(&p_ucBitMap);
}

/* 0x00426550 */
void __cdecl GLI_xLoadTextureInTexelField(struct GLI_tdstTexture_ *p_stTexture, void *pBuffer, BOOL bHideProgress)
{
    unsigned short uwWidth, uwHeight;

    if (p_stTexture == NULL)
        return;

    GLI_g_ulNumberOfLoadedTexture++;
    if (!bHideProgress && (SNA_fn_ucGetLoadType() != 1) && (GLI_g_ulNumberOfLoadedTexture % 20 == 0))
        VIG_fn_vAddToProgressBar(1);

    uwWidth = p_stTexture->uwWidth;
    uwHeight = p_stTexture->uwHeight;
#ifdef RAYMAN2_DREAMCAST_LEVELS
    if (GLI_fn_bLoadPvrTexture(p_stTexture, pBuffer))
    {
        /* a Dreamcast texture: its PowerVR texture (GLI/GLI_pvrtex.c) */
    }
    else
#endif /* RAYMAN2_DREAMCAST_LEVELS */
    if (p_stTexture->ulTextureCaps & GLI_C_lTGATexture)
        GLI_xLoadTextureTGA(p_stTexture, p_stTexture->szFileName, pBuffer);
    else if (p_stTexture->ulTextureCaps & GLI_C_lBMPTexture)
        GLI_xLoadTextureBMP(p_stTexture, p_stTexture->szFileName, pBuffer);
    else
        return;

    p_stTexture->p_vBitMap = pBuffer;
    p_stTexture->uwHeight = uwHeight;
    p_stTexture->uwWidth = uwWidth;

    if (p_stTexture->ucCyclingMode & 0x10)
        p_stTexture->ucCyclingMode |= GLI_C_lMirrorUV;
    if ((p_stTexture->ucCyclingMode & GLI_C_lMirrorUV) && !(GLI_g_stCaps.ulTextureCaps & E_TEX_SupportMirror))
    {
        if (p_stTexture->ucCyclingMode & GLI_C_lMirrorU)
        {
            if (p_stTexture->ucCyclingMode & 0x10)
                p_stTexture->ucCyclingMode &= ~GLI_C_lMirrorU;
            p_stTexture->ucCyclingMode |= GLI_C_lCylingU;
            TEX_vMirrorX(pBuffer, p_stTexture->uwRealWidth, p_stTexture->uwRealHeight);
            p_stTexture->uwRealWidth = p_stTexture->uwRealWidth * 2;
        }
        if (p_stTexture->ucCyclingMode & GLI_C_lMirrorV)
        {
            p_stTexture->ucCyclingMode |= GLI_C_lCylingV;
            if (p_stTexture->ucCyclingMode & 0x10)
            {
                p_stTexture->ucCyclingMode &= ~GLI_C_lMirrorV;
                TEX_vMirrorY(pBuffer, p_stTexture->uwRealWidth, p_stTexture->uwRealHeight);
            }
            else
                TEX_vMirrorY_WithInversion(pBuffer, p_stTexture->uwRealWidth, p_stTexture->uwRealHeight);
            p_stTexture->uwRealHeight = p_stTexture->uwRealHeight * 2;
        }
    }

    if (p_stTexture->ulTextureCaps & GLI_C_lMAATexture)
    {
        p_stTexture->uwRealHeight >>= 1;
        memmove(pBuffer, (GLI_tdxTexel *)pBuffer + p_stTexture->uwRealHeight * p_stTexture->uwRealWidth, p_stTexture->uwRealHeight * p_stTexture->uwRealWidth * 4);
    }

    uwHeight = p_stTexture->uwRealHeight;
    uwWidth = p_stTexture->uwRealWidth;
    if ((p_stTexture->ulTextureCaps & GLI_C_lNZTexture) && !(p_stTexture->ulTextureCaps & GLI_C_lAlphaTexture))
    {
        for (; uwWidth > p_stTexture->uwWidth; uwWidth >>= 1)
            GLI_vDivideBitmapBy2InXNonZero(pBuffer, pBuffer, uwHeight, uwWidth, p_stTexture->ulChromakeyColorRGBA);
        for (; uwHeight > p_stTexture->uwHeight; uwHeight >>= 1)
            GLI_vDivideBitmapBy2InYNonZero(pBuffer, pBuffer, uwHeight, uwWidth, p_stTexture->ulChromakeyColorRGBA);
    }
    else
    {
        for (; uwWidth > p_stTexture->uwWidth; uwWidth >>= 1)
            GLI_vDivideBitmapBy2InX(pBuffer, pBuffer, uwHeight, uwWidth);
        for (; uwHeight > p_stTexture->uwHeight; uwHeight >>= 1)
            GLI_vDivideBitmapBy2InY(pBuffer, pBuffer, uwHeight, uwWidth);
    }

    if (p_stTexture->ulTextureCaps & (GLI_C_lNZTexture | GLI_C_lAlphaTest | GLI_C_lProceduralTexture))
    {
        if (GLI_g_stCaps.ulDriverCaps & E_DRV_SupportAlphaTest)
        {
            if (p_stTexture->ulTextureCaps & (GLI_C_lAlphaTexture | GLI_C_lProceduralTexture))
            {
                p_stTexture->ulTextureCaps &= ~(GLI_C_lNZFilteredTexture | GLI_C_lAlphaTexture | GLI_C_lNZTexture);
                p_stTexture->ulTextureCaps |= GLI_C_lProceduralTexture | GLI_C_lAlphaTest;
            }
            else
            {
                if (p_stTexture->ulTextureCaps & GLI_C_lNZFilteredTexture)
                    GLI_fn_vFilterNZForAlphaTest(pBuffer, p_stTexture->uwWidth, p_stTexture->uwHeight, p_stTexture->ulChromakeyColorRGBA);
                else
                    GLI_vComputeAlphaChannelForNZ(pBuffer, p_stTexture->uwWidth, p_stTexture->uwHeight, p_stTexture->ulChromakeyColorRGBA);
                p_stTexture->ulTextureCaps &= ~(GLI_C_lNZFilteredTexture | GLI_C_lNZTexture);
                p_stTexture->ulTextureCaps |= GLI_C_lAlphaTest;
            }
        }
        else
        {
            if (p_stTexture->ulTextureCaps & (GLI_C_lAlphaTexture | GLI_C_lProceduralTexture))
            {
                GLI_vResetNZProperties(pBuffer, p_stTexture->uwRealWidth, p_stTexture->uwRealHeight, p_stTexture->ulChromakeyColorRGBA);
                p_stTexture->ulTextureCaps &= ~(GLI_C_lNZFilteredTexture | GLI_C_lAlphaTexture);
                p_stTexture->ulTextureCaps |= GLI_C_lProceduralTexture;
            }
            else if (p_stTexture->ulTextureCaps & GLI_C_lNZFilteredTexture)
                GLI_vComputeNZFiltering(p_stTexture, pBuffer);
        }
    }
}

void __cdecl GLI_vRealyComputeLod(GLI_tdstTexture *p_stTexture)
{
    if ((p_stTexture->uwHeight > 1) && (p_stTexture->uwWidth > 1))
    {
        long lLodH = GLI_lGetLog2n(p_stTexture->uwHeight);
        long lLodW = GLI_lGetLog2n(p_stTexture->uwWidth);

        if (lLodH < lLodW)
            p_stTexture->lNumberOfLod = GLI_lGetLog2n(p_stTexture->uwHeight) + 1;
        else
            p_stTexture->lNumberOfLod = GLI_lGetLog2n(p_stTexture->uwWidth) + 1;
    }
}

/* 0x00426940 */
void __cdecl TEX_fn_vComputeLODForAllTextures(void)
{
    long lIdx;

    lIdx = 0;
    do {
        if (GLI_gs_aDEFTableOfTextureMemoryChannels[lIdx] != GLI_TEXIsUnallocated &&
            GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]->lNumberOfLod != 0) {
            GLI_vRealyComputeLod(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
        }
        lIdx++;
    } while (lIdx < 1024);
}

void __cdecl GLI_vComputeTextures(void)
{
    GLI_vUnloadTexture();       /* 0x004269a0 */
    GLI_vUnCompressExistantTexture();
    TEX_lComputeCompression(); /* 0x0042d270 */
    TEX_fn_vComputeLODForAllTextures();        /* 0x00426940 */
    GLI_vDownLoadTexture(0);       /* 0x00426a00 */
}

/* 0x004269A0 */
void __cdecl GLI_vUnloadTexture(void)
{
    GLI_DRV_g_vUnLoadTextures();
}

/* 0x004269B0 */
void __cdecl GLI_vAllocLoadingBloc(void)
{
    GLI_gs_lConvertBufferMipMappingSizeInBytes = GLI_lGetBigestSizeOfTexture();
    if (GLI_gs_lConvertBufferMipMappingSizeInBytes != 0) {
        GLI_gs_p_ConvertBufferMipMapping = TMP_fnp_vMalloc(GLI_gs_lConvertBufferMipMappingSizeInBytes);
    }
}

/* 0x004269E0 */
void __cdecl GLI_vUnAllocLoadingBloc(void)
{
    if (GLI_gs_lConvertBufferMipMappingSizeInBytes != 0)
        TMP_fn_vFree(&GLI_gs_p_ConvertBufferMipMapping);
    FIL_fn_vFreeGlobalHandleToFileInConcatFile();
}

/* 0x00426A00 */
void __cdecl GLI_vDownLoadTexture(int bReload)
{
    GLI_vAllocLoadingBloc();
    FIL_fn_vInitGlobalHandleToFileInConcatFile();
    GLI_g_ulNumberOfLoadedTexture = 0;
    GLI_DRV_g_vDownLoadTextures(0, GLI_lGetTextureMode(), bReload);
    GLI_vUnAllocLoadingBloc();
    FIL_fn_vFreeGlobalHandleToFileInConcatFile();
}

void __cdecl GLI_vReloadTextures(void)
{
    GLI_vDownLoadTexture(1);        /* 0x00426a00 */
}
