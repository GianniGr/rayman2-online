#include "GLI/Specif/PC_Globals.h"
#include "GLI/GLD.h"
#include "GLD/Specif/DevVpt.h"
#include "GLI/PixFmt.h"
#include <string.h>
#include <stdlib.h>

#include "cpa_std.h"

#define GLI_PC_C_lMaxDefinedPixelFormat 16
static GLD_tdstPixelFormat GLD_g_aDEFstDefinedPixelFormats[GLI_PC_C_lMaxDefinedPixelFormat] = {

    { 0x0, 0, 0x00, 0x00000000, 0, 0, 0x0, 0x00, 0, 0, 0x000, 0, 0x00, 0x0000, 0, 0x0, 0x00000000 },
    { 0x1, 0, 0x10, 0x0000ffff, 2, 5, 0x0, 0x1f, 5, 5, 0x3e0, 5, 0xa, 0x7c00, 0, 0x0, 0x00000000 },
    { 0x2, 1, 0x10, 0x0000ffff, 2, 5, 0x0, 0x1f, 5, 5, 0x3e0, 5, 0xa, 0x7c00, 1, 0xf, 0x00008000 },
    { 0x3, 0, 0x10, 0x0000ffff, 2, 5, 0xa, 0x7c00, 5, 5, 0x3e0, 5, 0x0, 0x1f, 0, 0x0, 0x00000000 },
    { 0x4, 1, 0x10, 0x0000ffff, 2, 4, 0x0, 0x0f, 4, 4, 0x0f0, 4, 0x8, 0x0f00, 4, 0xc, 0x0000f000 },
    { 0x5, 0, 0x18, 0x00ffffff, 3, 8, 0x0, 0xff, 8, 8, 0xff00, 8, 0x10, 0xff00, 0, 0x0, 0x00000000 },
    { 0x6, 1, 0x20, 0xffffffff, 4, 8, 0x0, 0xff, 8, 8, 0xff00, 8, 0x10, 0xff00, 8, 0x18, 0xff000000 },
    { 0x7, 0, 0x10, 0x0000ffff, 2, 5, 0x0, 0x1f, 6, 5, 0x7e0, 5, 0xb, 0xf800, 0, 0x0, 0x00000000 },
    { 0x8, 0, 0x10, 0x0000ffff, 2, 5, 0x0, 0x1f, 5, 5, 0x3e0, 6, 0xa, 0xfc00, 0, 0x0, 0x00000000 },
    { 0x9, 0, 0x10, 0x0000ffff, 2, 6, 0x0, 0x2f, 5, 6, 0x7c0, 5, 0xb, 0xf800, 0, 0x0, 0x00000000 },
    { 0xa, 1, 0x10, 0x0000ffff, 2, 5, 0x1, 0x3e, 5, 6, 0x7c0, 5, 0xb, 0xf800, 1, 0x0, 0x00000001 },
    { 0xb, 0, 0x10, 0x0000ffff, 2, 5, 0xb, 0xf800, 6, 5, 0x7e0, 5, 0x0, 0x1f, 0, 0x0, 0x00000000 },
    { 0xc, 0, 0x10, 0x0000ffff, 2, 6, 0xa, 0xfc00, 5, 5, 0x3e0, 5, 0x0, 0x1f, 0, 0x0, 0x00000000 },
    { 0xd, 0, 0x10, 0x0000ffff, 2, 5, 0xb, 0xf800, 5, 6, 0x7c0, 6, 0x0, 0x2f, 0, 0x0, 0x00000000 },
};
static short GLD_g_xNumberOfDefinedPixelFormats = 14;

#include "POS.h"
#include "GLI.h"

#include "GLI/Specif/PC_DevInfo.h"

void __cdecl GLD_vConvert16bColors2FloatColorMultipliedByFactorAndAddToDest(GLD_tdpstPixelFormat p_stFmt, unsigned short *p_usSrc,
                                                float *p_xDst, long lCount, float xScale)
{
    unsigned short *p_usEnd;
    unsigned long ulBitsR;
    unsigned long ulBitsG;
    unsigned long ulBitsB;

    ulBitsR = p_stFmt->lRedNbBits;
    ulBitsG = p_stFmt->lGreenNbBits;
    ulBitsB = p_stFmt->lBlueNbBits;

    p_usEnd = p_usSrc + lCount;
    ulBitsR = 8 - ulBitsR;
    ulBitsG = 8 - ulBitsG;
    ulBitsB = 8 - ulBitsB;
    for (; p_usSrc < p_usEnd; p_usSrc++) {
        p_xDst[1] = (float)((((unsigned long)*p_usSrc >> *(unsigned char *)&p_stFmt->lRedShift)
                             << ulBitsR) & 0xff) * xScale;
        p_xDst[2] = (float)((((unsigned long)*p_usSrc >> *(unsigned char *)&p_stFmt->lGreenShift)
                             << ulBitsG) & 0xff) * xScale;
        p_xDst[3] = (float)((((unsigned long)*p_usSrc >> *(unsigned char *)&p_stFmt->lBlueShift)
                             << ulBitsB) & 0xff) * xScale;
        p_xDst += 4;
    }
    *p_xDst = p_xDst[-4];
    p_xDst++;
    *p_xDst = p_xDst[-4];
    p_xDst++;
    *p_xDst = p_xDst[-4];
    p_xDst++;
    *p_xDst = p_xDst[-4];
}

void __cdecl GLD_vConvertFloatColors2ARGBColor(float *p_xSrc, unsigned char *p_ucDst, unsigned long ulCount)
{
    float *p_xEnd;

    p_xEnd = p_xSrc + ulCount * 4;
    for (; p_xSrc < p_xEnd; p_xSrc += 4) {
        /* 0x0042B430 */
        p_ucDst[0] = (unsigned char)(long)p_xSrc[3];
        p_ucDst++;
        p_ucDst[0] = (unsigned char)(long)p_xSrc[2];
        p_ucDst++;
        p_ucDst[0] = (unsigned char)(long)p_xSrc[1];
        p_ucDst++;
    }
}

void __cdecl GLD_vCompressLineAddToDestAA(float *p_xTable, float *p_xOut,
                                         unsigned long ulCountA, unsigned long ulCountB, float xWeight)
{
    float xStep;
    float xPos;
    float xPrevPos = 0.0f;
    float xFactor;
    float xRed, xGreen, xBlue;
    float xFrac;
    float *p_xPixel;
    unsigned long ulIndex;
    unsigned long ulPrevIndex;
    unsigned long ulLoop;

    if (ulCountA == ulCountB)
    {
        for (ulIndex = 0; ulIndex < ulCountA; ulIndex++, p_xTable += 4, p_xOut += 4)
        {
            p_xTable[0] = xWeight;
            p_xOut[1] += p_xTable[1] * xWeight;
            p_xOut[2] += p_xTable[2] * xWeight;
            p_xOut[3] += p_xTable[3] * xWeight;
        }
    }
    else if (ulCountA > ulCountB)
    {

        xStep = (float)ulCountB / (float)ulCountA;
        xPos = 0.0f;
        ulIndex = 0;
        ulPrevIndex = 0;
        for (ulLoop = 0; ulLoop < ulCountA; ulLoop++, p_xTable += 4, xPos += xStep)
        {
            ulIndex = (long)xPos;
            p_xPixel = p_xOut + ulIndex * 4;
            xFrac = xPos - (float)ulIndex;
            xRed = p_xTable[1];
            xGreen = p_xTable[2];
            xBlue = p_xTable[3];
            if (ulPrevIndex != ulIndex)
            {
                xFactor = ((float)ulIndex - xPrevPos) * xWeight;
                p_xPixel[-4] += xFactor;
                p_xPixel[-3] += xRed * xFactor;
                p_xPixel[-2] += xGreen * xFactor;
                p_xPixel[-1] += xBlue * xFactor;
                xFactor = (xPos - (float)ulIndex) * xWeight;
            }
            else
                xFactor = xStep * xWeight;
            ulPrevIndex = ulIndex;
            xPrevPos = xPos;
            p_xOut[ulIndex * 4] += xFactor;
            p_xPixel[1] += xRed * xFactor;
            p_xPixel[2] += xGreen * xFactor;
            p_xPixel[3] += xBlue * xFactor;
        }
    }
    else
    {

        xStep = (float)ulCountA / (float)ulCountB;
        xPos = 0.0f;
        for (ulLoop = 0; ulLoop < ulCountB; ulLoop++, p_xOut += 4, xPos += xStep)
        {
            ulIndex = (long)xPos;
            xFrac = xPos - (float)ulIndex;
            p_xPixel = p_xTable + ulIndex * 4;
            xRed = p_xPixel[1] * (1.0f - xFrac) + p_xPixel[5] * xFrac;
            xGreen = p_xPixel[2] * (1.0f - xFrac) + p_xPixel[6] * xFrac;
            xBlue = p_xPixel[3] * (1.0f - xFrac) + p_xPixel[7] * xFrac;
            p_xOut[0] += (xFactor = xWeight);
            p_xOut[1] += xRed * xFactor;
            p_xOut[2] += xGreen * xFactor;
            p_xOut[3] += xBlue * xFactor;
        }
    }
}

void GLD_vSetDefinedPixelFormat ( GLD_tdpstPixelFormat p_stPixelFormat, ACP_tdxIndex xPixelFormatNumber )
{
    *p_stPixelFormat = GLD_g_aDEFstDefinedPixelFormats[xPixelFormatNumber];
}

void GLD_vCopyPixelFormat ( GLD_tdpstPixelFormat p_stDstPixelFormat, GLD_tdpstPixelFormat p_stSrcPixelFormat )
{
    *p_stDstPixelFormat = *p_stSrcPixelFormat;
}

GLD_tdstPixelFormat *GLD_fn_p_stGetDefinedPixelFormat( long _lFormatIndex )
{
    if ((unsigned long)_lFormatIndex >= (unsigned long)(long)GLD_g_xNumberOfDefinedPixelFormats)
        return NULL;
    return &GLD_g_aDEFstDefinedPixelFormats[_lFormatIndex];
}

long GLD_fn_lAddDefinedPixelFormat( GLD_tdstPixelFormat *_p_stNewPF )
{
    short wCount = GLD_g_xNumberOfDefinedPixelFormats;

    if (wCount == GLI_PC_C_lMaxDefinedPixelFormat) {
        return -1;
    }
    _p_stNewPF->xFormatNumber = wCount;
    GLD_vCopyPixelFormat(&GLD_g_aDEFstDefinedPixelFormats[GLD_g_xNumberOfDefinedPixelFormats], _p_stNewPF);
    GLD_g_xNumberOfDefinedPixelFormats++;   /* 0x004A0C08 */
    return _p_stNewPF->xFormatNumber;
}

ACP_tdxBool __cdecl GLD_bGetPixelFormatOfDevice(GLD_tdpstPixelFormat p_stDstPixelFormat,
                                                short hDev, short hVP)
{
    (void)hVP;
    if (GLD_pGetDevice(hDev) == NULL) {
        return FALSE;
    }
    GLD_vSetDefinedPixelFormat(p_stDstPixelFormat, (ACP_tdxIndex)GLI_g_stCaps.ucPrimarySurfacePixelFormat);
    return TRUE;
}
void __cdecl GLD_vBitmapConvert16bPixelFormat(GLD_tdpstPixelFormat p_stDstPixelFormat,
                                              GLD_tdpstPixelFormat p_stSrcPixelFormat,
                                              unsigned short *p_usBuffer, long lBufferSize)
{
    unsigned short *p_usPixel;
    unsigned short *p_usEnd;
    unsigned short usRed, usGreen, usBlue;
    long lSrcRed, lSrcGreen, lSrcBlue;
    long lDstRed, lDstGreen, lDstBlue;

    if (p_stDstPixelFormat->xFormatNumber != p_stSrcPixelFormat->xFormatNumber)
    {
        lSrcRed   = 8 - p_stSrcPixelFormat->lRedNbBits;
        lSrcGreen = 8 - p_stSrcPixelFormat->lGreenNbBits;
        lSrcBlue  = 8 - p_stSrcPixelFormat->lBlueNbBits;
        lDstRed   = 8 - p_stDstPixelFormat->lRedNbBits;
        lDstGreen = 8 - p_stDstPixelFormat->lGreenNbBits;
        lDstBlue  = 8 - p_stDstPixelFormat->lBlueNbBits;
        p_usEnd = p_usBuffer + lBufferSize / 2;
        for (p_usPixel = p_usBuffer; p_usPixel < p_usEnd; p_usPixel++)
        {
            usRed = (unsigned short)((unsigned short)(*p_usPixel & p_stSrcPixelFormat->ulRedMask) >> p_stSrcPixelFormat->lRedShift);
            usRed = (unsigned short)(usRed << lSrcRed);
            usRed >>= lDstRed;
            usGreen = (unsigned short)((unsigned short)(*p_usPixel & p_stSrcPixelFormat->ulGreenMask) >> p_stSrcPixelFormat->lGreenShift);
            usGreen = (unsigned short)(usGreen << lSrcGreen);
            usGreen >>= lDstGreen;
            usBlue = (unsigned short)((unsigned short)(*p_usPixel & p_stSrcPixelFormat->ulBlueMask) >> p_stSrcPixelFormat->lBlueShift);
            usBlue = (unsigned short)(usBlue << lSrcBlue);
            usBlue >>= lDstBlue;
            *p_usPixel = (unsigned short)((usRed << p_stDstPixelFormat->lRedShift) | (usGreen << p_stDstPixelFormat->lGreenShift) | (usBlue << p_stDstPixelFormat->lBlueShift));
        }
    }
}

void __cdecl GLD_vYInvertBitmap24b(unsigned char *p_ucBuffer, long lWidth, long lHeight)
{
    unsigned char aucLine[0x1800];
    long lPitch = lWidth * 3;
    unsigned char *p_ucTop = p_ucBuffer;
    unsigned char *p_ucBottom = p_ucBuffer + (lHeight - 1) * lPitch;
    long lHalf = lHeight / 2;

    for (; lHalf > 0; lHalf--) {
        memcpy(aucLine, p_ucBottom, lPitch);
        memcpy(p_ucBottom, p_ucTop, lPitch);
        memcpy(p_ucTop, aucLine, lPitch);
        p_ucTop += lPitch;
        p_ucBottom -= lPitch;
    }
}

void __cdecl GLD_vBitmapConvert24bTo16bPixelFormat(unsigned short *p_usDstBuffer,
                                                   unsigned char *p_ucSrcBuffer,
                                                   long lWidth, long lHeight)
{
    long lX, lY;
    unsigned long ulRed, ulGreen, ulBlue;

    for (lY = 0; lY < lHeight; lY++)
    {
        for (lX = 0; lX < lWidth; lX++)
        {
            ulRed = *p_ucSrcBuffer;
            ulGreen = *++p_ucSrcBuffer;
            ulBlue = *++p_ucSrcBuffer;
            p_ucSrcBuffer++;
            p_usDstBuffer[lY * lWidth + lX] = (unsigned short)((((unsigned short)ulRed >> 3) << 11) | (((unsigned short)ulGreen >> 2) << 5) | (ulBlue >> 3));
        }
    }
}

void __cdecl GLD_vBitmapConvert24bTo16bPixelFormatAndFiltre(unsigned short *p_usDstBuffer,
                                                            long lWDst, long lHDst,
                                                            unsigned char *p_ucSrcBuffer,
                                                            long lWSrc, long lHSrc)
{
    long lX, lY;
    long lSrcX, lSrcY;
    float xStepX, xStepY;
    float xPosX, xPosY;
    float xFracX, xFracY;
    unsigned char *p_ucSrc;
    float xBlue, xGreen, xRed;
    float xBlue1, xGreen1, xRed1;
    float xBlue2, xGreen2, xRed2;
    float xBlue3, xGreen3, xRed3;
    float xBlue4, xGreen4, xRed4;
    float xBlueTop, xGreenTop, xRedTop;
    float xBlueBottom, xGreenBottom, xRedBottom;

    /* The source column lX * lWSrc / lWDst is the same for every row: it is kept as a quotient and
       a remainder that follow the product, so a row needs no division per pixel. Same integers, the
       float operations are unchanged (docs/PLAN.md Performance). */
    long lColQuot, lColRest;
    lWSrc--;
    lHSrc--;
    xStepX = MTH_M_xDiv((float)lWSrc, (float)lWDst);
    xStepY = MTH_M_xDiv((float)lHSrc, (float)lHDst);
    for (lY = 0, xPosY = 0.0f; lY < lHDst; lY++, xPosY += xStepY)
    {
        lColQuot = 0;
        lColRest = 0;
        for (lX = 0, xPosX = 0.0f; lX < lWDst; lX++, xPosX += xStepX)
        {
            lSrcX = lColQuot;
            for (lColRest += lWSrc; lColRest >= lWDst; lColRest -= lWDst)
                lColQuot++;
            lSrcY = lY * lHSrc / lHDst;
            xFracX = xPosX - (float)lSrcX;
            xFracY = xPosY - (float)lSrcY;
            p_ucSrc = p_ucSrcBuffer + ((lWSrc + 1) * lSrcY + lSrcX) * 3;
            xRed1 = (float)*p_ucSrc;
            xGreen1 = (float)*++p_ucSrc;
            xBlue1 = (float)*++p_ucSrc;
            xRed2 = (float)*++p_ucSrc;
            xGreen2 = (float)*++p_ucSrc;
            xBlue2 = (float)*++p_ucSrc;
            p_ucSrc += lWSrc * 3 - 2;
            xRed3 = (float)*p_ucSrc;
            xGreen3 = (float)*++p_ucSrc;
            xBlue3 = (float)*++p_ucSrc;
            xRed4 = (float)*++p_ucSrc;
            xGreen4 = (float)*++p_ucSrc;
            xBlue4 = (float)*++p_ucSrc;
            xBlueTop = (xBlue2 - xBlue1) * xFracX + xBlue1;
            xGreenTop = (xGreen2 - xGreen1) * xFracX + xGreen1;
            xRedTop = (xRed2 - xRed1) * xFracX + xRed1;
            xBlueBottom = (xBlue4 - xBlue3) * xFracX + xBlue3;
            xGreenBottom = (xGreen4 - xGreen3) * xFracX + xGreen3;
            xRedBottom = (xRed4 - xRed3) * xFracX + xRed3;
            xBlue = (xBlueBottom - xBlueTop) * xFracY + xBlueTop;
            xGreen = (xGreenBottom - xGreenTop) * xFracY + xGreenTop;
            xRed = (xRedBottom - xRedTop) * xFracY + xRedTop;
            *p_usDstBuffer = (unsigned short)((((unsigned short)xRed >> 3) << 11) | (((unsigned short)xGreen >> 2) << 5) | ((unsigned long)xBlue >> 3));
            p_usDstBuffer++;
        }
    }
}

/* 0x0042BC20 */
void __cdecl GLD_fn_vBlitStretched16b(long lWDst, long lHDst, unsigned short *pusBufferDst, long lPitch, long lWSrc, long lHSrc, unsigned short *pusBufferSrc)
{
    unsigned short *pusDst = pusBufferDst;
    /* FIX(BUGS.md#12) */
    long           *alYMap;
    long           *alXMap;
    long            lX;
    long            lY;

    /* FIX(BUGS.md#12) */
    /* One table entry per destination column and row, instead of 2048 of each on the stack. */
    if (lHDst <= 0)
        return;
    alYMap = (long *)malloc((size_t)(lHDst + (0 < lWDst ? lWDst : 0)) * sizeof(long));
    if (alYMap == NULL)
        return;
    alXMap = alYMap + lHDst;
    for (lX = 0; lX < lWDst; lX++)
        alXMap[lX] = (lX * lWSrc) / lWDst;
    for (lY = 0; lY < lHDst; lY++)
        alYMap[lY] = ((lY * lHSrc) / lHDst) * lWSrc;

    for (lY = 0; lY < lHDst; lY++)
    {
        for (lX = 0; lX < lWDst; lX++)
            *pusDst++ = pusBufferSrc[alYMap[lY] + alXMap[lX]];
        pusDst += lPitch - lWDst;
    }
    /* FIX(BUGS.md#12) */
    free(alYMap);
}

unsigned char GLD_PC_g_a_ucRgbScanline[0x8000] = { 0 };        /* 0x004A72B8 */
unsigned char GLD_PC_g_a_ucFloatRgbScanline[0x8000] = { 0 };   /* 0x004AF2B8 */

void __cdecl GLD_vGetFrontBufferIn24BitsAA(
    short hGLDDevice, short hGLDViewport,
    unsigned long lWidth, unsigned long lHeight,
    unsigned char *p_lBufferDst)
{
    GLD_tdstViewportAttributes stAttr;
    GLD_tdstPixelFormat stFmt;
    BOOL bCanWrite;
    unsigned short *p_usSrc;
    long lPitch;
    unsigned long ulSrcWidth, ulSrcHeight;
    unsigned long ulY, ulLoop;
    unsigned long ulMaxWidth;
    unsigned long ulX;
    unsigned long ulIndex, ulPrevIndex;
    float xStep;
    unsigned char *p_ucSrc;

    GLD_bGetPixelFormatOfDevice(&stFmt, hGLDDevice, hGLDViewport);
    if (GLD_bRequestWriteToViewport2D(hGLDDevice, hGLDViewport, &stAttr, &bCanWrite) && bCanWrite)
    {
        lPitch = stAttr.lPitch >> 1;
        ulSrcWidth = stAttr.dwWidth;
        ulSrcHeight = stAttr.dwHeight;
        if (stFmt.lPixelNbBits == 32)
        {

            if (ulSrcHeight != lHeight)
                return;
            p_ucSrc = (unsigned char *)stAttr.p_cVirtualScreen;
            for (ulY = 0; ulY < lHeight; ulY++)
            {
                for (ulX = 0; ulX < lWidth; ulX++)
                {
                    *p_lBufferDst++ = *p_ucSrc++;
                    *p_lBufferDst++ = *p_ucSrc++;
                    *p_lBufferDst++ = *p_ucSrc++;
                    p_ucSrc++;
                }
            }
        }
        else if (stFmt.lPixelNbBits == 16)
        {
            if (ulSrcWidth > lWidth)
                ulMaxWidth = ulSrcWidth;
            else
                ulMaxWidth = lWidth;
            p_usSrc = (unsigned short *)stAttr.p_cVirtualScreen;
            if (ulSrcHeight == lHeight)
            {
                for (ulY = 0; ulY < lHeight; ulY++)
                {
                    for (ulLoop = 0; ulLoop < ulMaxWidth * 4; ulLoop++)
                    {
                        ((float *)GLD_PC_g_a_ucFloatRgbScanline)[ulLoop] = 0.0f;
                        ((float *)GLD_PC_g_a_ucRgbScanline)[ulLoop] = 0.0f;
                    }
                    GLD_vConvert16bColors2FloatColorMultipliedByFactorAndAddToDest(&stFmt, p_usSrc, (float *)GLD_PC_g_a_ucFloatRgbScanline, ulMaxWidth, 1.0f);
                    GLD_vCompressLineAddToDestAA((float *)GLD_PC_g_a_ucFloatRgbScanline, (float *)GLD_PC_g_a_ucRgbScanline, ulSrcWidth, lWidth, 1.0f);
                    GLD_vConvertFloatColors2ARGBColor((float *)GLD_PC_g_a_ucRgbScanline, p_lBufferDst, lWidth);
                    p_lBufferDst += lWidth * 3;
                    p_usSrc += lPitch;
                }
            }
            else if (lHeight > ulSrcHeight)
            {

                float xPos;
                long lIndex;

                xStep = (float)ulSrcHeight / (float)lHeight;
                xPos = 0.0f;
                ulPrevIndex = 0;
                for (ulY = 0; ulY < lHeight; ulY++)
                {
                    lIndex = (long)xPos;
                    if ((unsigned long)lIndex != ulPrevIndex)
                    {
                        p_usSrc += lPitch;
                        ulPrevIndex = lIndex;
                    }
                    for (ulLoop = 0; ulLoop < ulMaxWidth * 4; ulLoop++)
                        ((float *)GLD_PC_g_a_ucRgbScanline)[ulLoop] = 0.0f;
                    GLD_vConvert16bColors2FloatColorMultipliedByFactorAndAddToDest(&stFmt, p_usSrc, (float *)GLD_PC_g_a_ucFloatRgbScanline, ulMaxWidth, 1.0f);
                    GLD_vCompressLineAddToDestAA((float *)GLD_PC_g_a_ucFloatRgbScanline, (float *)GLD_PC_g_a_ucRgbScanline, ulSrcWidth, lWidth, 1.0f - (xPos - (float)lIndex));
                    GLD_vConvert16bColors2FloatColorMultipliedByFactorAndAddToDest(&stFmt, p_usSrc + lPitch, (float *)GLD_PC_g_a_ucFloatRgbScanline, ulMaxWidth, 1.0f);
                    GLD_vCompressLineAddToDestAA((float *)GLD_PC_g_a_ucFloatRgbScanline, (float *)GLD_PC_g_a_ucRgbScanline, ulSrcWidth, lWidth, xPos - (float)lIndex);
                    GLD_vConvertFloatColors2ARGBColor((float *)GLD_PC_g_a_ucRgbScanline, p_lBufferDst, lWidth);
                    p_lBufferDst += lWidth * 3;
                    xPos += xStep;
                }
            }
            else if (lHeight < ulSrcHeight)
            {

                float xPos, xPrevPos, xFactor;

                ulPrevIndex = 0;
                xStep = (float)lHeight / (float)ulSrcHeight;
                xPos = 0.0f;
                xPrevPos = 0.0f;
                for (ulLoop = 0; ulLoop < ulMaxWidth * 4; ulLoop++)
                {
                    ((float *)GLD_PC_g_a_ucFloatRgbScanline)[ulLoop] = 0.0f;
                    ((float *)GLD_PC_g_a_ucRgbScanline)[ulLoop] = 0.0f;
                }
                for (ulY = 0; ulY < ulSrcHeight; ulY++)
                {
                    ulIndex = (long)xPos;
                    if (ulIndex != ulPrevIndex)
                    {
                        GLD_vCompressLineAddToDestAA((float *)GLD_PC_g_a_ucFloatRgbScanline, (float *)GLD_PC_g_a_ucRgbScanline, ulSrcWidth, lWidth, (float)ulIndex - xPrevPos);
                        GLD_vConvertFloatColors2ARGBColor((float *)GLD_PC_g_a_ucRgbScanline, p_lBufferDst, lWidth);
                        for (ulLoop = 0; ulLoop < ulMaxWidth * 4; ulLoop++)
                            ((float *)GLD_PC_g_a_ucRgbScanline)[ulLoop] = 0.0f;
                        p_lBufferDst += lWidth * 3;
                        xFactor = xPos - (float)ulIndex;
                    }
                    else
                        xFactor = xStep;
                    ulPrevIndex = ulIndex;
                    xPrevPos = xPos;
                    GLD_vConvert16bColors2FloatColorMultipliedByFactorAndAddToDest(&stFmt, p_usSrc, (float *)GLD_PC_g_a_ucFloatRgbScanline, ulMaxWidth, 1.0f);
                    GLD_vCompressLineAddToDestAA((float *)GLD_PC_g_a_ucFloatRgbScanline, (float *)GLD_PC_g_a_ucRgbScanline, ulSrcWidth, lWidth, xFactor);
                    p_usSrc += lPitch;
                    xPos += xStep;
                }
            }
        }
        GLD_bWriteToViewportFinished2D(hGLDDevice, hGLDViewport);
    }
}
