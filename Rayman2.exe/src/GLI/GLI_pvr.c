/*
 =======================================================================================
  Name        : GLI_pvr.c
  Description : Dreamcast textures (RAYMAN2_DREAMCAST_LEVELS, docs/PLAN.md "Advanced settings
                and Dreamcast levels", Textures)

  The Dreamcast data keeps the textures of the fix and of each level in one container
  (FIX.TEX, NAME.TEX): "LZSS", then per texture its packed size + 4 and the packed bytes.
  Unpacked, a texture is a PowerVR texture: an optional GBIX chunk, then PVRT (size, pixel
  format, data format, width, height) and its data. The formats are the ones measured on
  the disc: 16-bit texels ARGB1555, RGB565 or ARGB4444, stored twiddled (Morton order: y in
  the even bits, x in the odd ones; a rectangle is a row of twiddled squares of its short
  side), with or without mipmaps, or vector quantised (a codebook of 256 2x2 blocks, then
  twiddled block indices) with mipmaps. With mipmaps the full-size level is the data's last
  block. Checked texture by texture on the whole disc by tools/dc_tex_check.py.
 =======================================================================================
 */

#include <string.h>

#include "GLI/GLI_pvr.h"

#define C_lPvrtHeaderSize   16      /* "PVRT", size, pixel and data format, 2 bytes, width, height */

static unsigned long fn_ulRead32(const unsigned char *p_uc)
{
    return (unsigned long)p_uc[0] | ((unsigned long)p_uc[1] << 8) | ((unsigned long)p_uc[2] << 16)
           | ((unsigned long)p_uc[3] << 24);
}

static unsigned long fn_ulRead16(const unsigned char *p_uc)
{
    return (unsigned long)p_uc[0] | ((unsigned long)p_uc[1] << 8);
}

/*----------------------------------------------------------------------------------------*/
/* Container: control byte 0 = 4 bytes as they are; odd = a copy of the output so far
   (distance (next word << 7) + (control >> 1), length the byte after it); even = one byte
   as it is per remaining bit of the control byte above bit 1. */
long GLI_fn_lUnpackNextPvr(const unsigned char *p_ucContainer, long lContainerSize, long *p_lPos,
                           unsigned char *p_ucDst, long lDstMax)
{
    long lPos = *p_lPos, lEnd, lOut = 0;

    if (lPos + 4 > lContainerSize)
        return 0;
    lEnd = lPos + (long)fn_ulRead32(p_ucContainer + lPos);
    lPos += 4;
    if (lEnd < lPos || lEnd > lContainerSize)
        return -1;
    while (lPos < lEnd)
    {
        unsigned long ulControl = p_ucContainer[lPos++];

        if (ulControl == 0)
        {
            if (lPos + 4 > lEnd || lOut + 4 > lDstMax)
                return -1;
            memcpy(p_ucDst + lOut, p_ucContainer + lPos, 4);
            lOut += 4;
            lPos += 4;
        }
        else if (ulControl & 1)
        {
            long lFrom, lLength;

            if (lPos + 3 > lEnd)
                return -1;
            lFrom = lOut - (long)((fn_ulRead16(p_ucContainer + lPos) << 7) + (ulControl >> 1));
            lLength = p_ucContainer[lPos + 2];
            lPos += 3;
            if (lFrom < 0 || lOut + lLength > lDstMax)
                return -1;
            while (lLength-- > 0)   /* overlapping copies repeat what they just wrote */
                p_ucDst[lOut++] = p_ucDst[lFrom++];
        }
        else
        {
            for (; ulControl > 2; ulControl >>= 1)
            {
                if (lPos >= lEnd || lOut >= lDstMax)
                    return -1;
                p_ucDst[lOut++] = p_ucContainer[lPos++];
            }
        }
    }
    *p_lPos = lEnd;
    return lOut;
}

/*----------------------------------------------------------------------------------------*/
int GLI_fn_bGetPvrInfo(const unsigned char *p_ucTexture, long lSize, GLI_tdstPvrInfo *p_stInfo)
{
    long lOffset = 0, lNeed, n;

    if (lSize >= 8 && memcmp(p_ucTexture, "GBIX", 4) == 0)
        lOffset = 8 + (long)fn_ulRead32(p_ucTexture + 4);
    if (lOffset + C_lPvrtHeaderSize > lSize || memcmp(p_ucTexture + lOffset, "PVRT", 4) != 0)
        return 0;
    p_stInfo->lPixelFormat = p_ucTexture[lOffset + 8];
    p_stInfo->lDataFormat = p_ucTexture[lOffset + 9];
    p_stInfo->lWidth = (long)fn_ulRead16(p_ucTexture + lOffset + 12);
    p_stInfo->lHeight = (long)fn_ulRead16(p_ucTexture + lOffset + 14);
    p_stInfo->lDataOffset = lOffset + C_lPvrtHeaderSize;
    p_stInfo->lDataSize = (long)fn_ulRead32(p_ucTexture + lOffset + 4) - 8;
    if (p_stInfo->lPixelFormat > GLI_C_lPvrARGB4444 || p_stInfo->lWidth < 1 || p_stInfo->lHeight < 1
        || p_stInfo->lWidth > 1024 || p_stInfo->lHeight > 1024
        || p_stInfo->lDataSize < 0 || p_stInfo->lDataOffset + p_stInfo->lDataSize > lSize)
        return 0;

    switch (p_stInfo->lDataFormat)
    {
    case GLI_C_lPvrTwiddled:
    case GLI_C_lPvrTwiddledMipmap:
        if (p_stInfo->lWidth != p_stInfo->lHeight)
            return 0;
        lNeed = 2 * p_stInfo->lWidth * p_stInfo->lHeight;
        break;
    case GLI_C_lPvrRectangleTwiddled:
        n = p_stInfo->lWidth < p_stInfo->lHeight ? p_stInfo->lWidth : p_stInfo->lHeight;
        if ((p_stInfo->lWidth % n) != 0 || (p_stInfo->lHeight % n) != 0)
            return 0;
        lNeed = 2 * p_stInfo->lWidth * p_stInfo->lHeight;
        break;
    case GLI_C_lPvrVQMipmap:
        if (p_stInfo->lWidth != p_stInfo->lHeight || p_stInfo->lWidth < 2)
            return 0;
        lNeed = GLI_C_lPvrCodebookSize + (p_stInfo->lWidth / 2) * (p_stInfo->lHeight / 2);
        break;
    default:
        return 0;
    }
    /* twiddling needs powers of two */
    if ((p_stInfo->lWidth & (p_stInfo->lWidth - 1)) != 0 || (p_stInfo->lHeight & (p_stInfo->lHeight - 1)) != 0)
        return 0;
    return p_stInfo->lDataSize >= lNeed;
}

/*----------------------------------------------------------------------------------------*/
/* Morton order: y's bits in the even positions, x's in the odd ones */
static unsigned long fn_ulTwiddle(unsigned long x, unsigned long y)
{
    unsigned long ulIndex = 0, ulBit;

    for (ulBit = 0; (x >> ulBit) != 0 || (y >> ulBit) != 0; ulBit++)
        ulIndex |= (((y >> ulBit) & 1) << (2 * ulBit)) | (((x >> ulBit) & 1) << (2 * ulBit + 1));
    return ulIndex;
}

static unsigned long fn_ulTexel(unsigned long ulValue, long lPixelFormat)
{
    unsigned long a, r, g, b;

    switch (lPixelFormat)
    {
    case GLI_C_lPvrARGB1555:
        a = (ulValue & 0x8000) ? 255 : 0;
        r = ((ulValue >> 10) & 31) * 255 / 31;
        g = ((ulValue >> 5) & 31) * 255 / 31;
        b = (ulValue & 31) * 255 / 31;
        break;
    case GLI_C_lPvrRGB565:
        a = 255;
        r = ((ulValue >> 11) & 31) * 255 / 31;
        g = ((ulValue >> 5) & 63) * 255 / 63;
        b = (ulValue & 31) * 255 / 31;
        break;
    default:   /* ARGB4444 */
        a = ((ulValue >> 12) & 15) * 17;
        r = ((ulValue >> 8) & 15) * 17;
        g = ((ulValue >> 4) & 15) * 17;
        b = (ulValue & 15) * 17;
        break;
    }
    return (a << 24) | (r << 16) | (g << 8) | b;
}

int GLI_fn_bDecodePvr(const unsigned char *p_ucTexture, long lSize, unsigned long *p_ulTexels)
{
    GLI_tdstPvrInfo stInfo;
    const unsigned char *p_ucData;
    long x, y, w, h;

    if (!GLI_fn_bGetPvrInfo(p_ucTexture, lSize, &stInfo))
        return 0;
    w = stInfo.lWidth;
    h = stInfo.lHeight;
    p_ucData = p_ucTexture + stInfo.lDataOffset;

    if (stInfo.lDataFormat == GLI_C_lPvrVQMipmap)
    {
        const unsigned char *p_ucCodebook = p_ucData;
        const unsigned char *p_ucIndices = p_ucData + stInfo.lDataSize - (w / 2) * (h / 2);

        for (y = 0; y < h; y++)
        {
            for (x = 0; x < w; x++)
            {
                unsigned long ulEntry = p_ucIndices[fn_ulTwiddle((unsigned long)x >> 1, (unsigned long)y >> 1)];
                unsigned long ulTexel = fn_ulTwiddle((unsigned long)x & 1, (unsigned long)y & 1);
                p_ulTexels[y * w + x] = fn_ulTexel(fn_ulRead16(p_ucCodebook + 8 * ulEntry + 2 * ulTexel), stInfo.lPixelFormat);
            }
        }
    }
    else
    {
        const unsigned char *p_ucLevel = p_ucData + stInfo.lDataSize - 2 * w * h;
        long lSide = w < h ? w : h;

        for (y = 0; y < h; y++)
        {
            for (x = 0; x < w; x++)
            {
                unsigned long ulIndex = (unsigned long)((x / lSide) + (y / lSide)) * (unsigned long)(lSide * lSide)
                                        + fn_ulTwiddle((unsigned long)(x % lSide), (unsigned long)(y % lSide));
                p_ulTexels[y * w + x] = fn_ulTexel(fn_ulRead16(p_ucLevel + 2 * ulIndex), stInfo.lPixelFormat);
            }
        }
    }
    return 1;
}
