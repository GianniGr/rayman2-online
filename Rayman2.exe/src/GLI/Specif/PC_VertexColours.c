#include "POS.h"
#include "GLI/GLI_BigGlobals.h"
#include "GLI/light.h"
#include "GLI/Specif/PC_VertexColours.h"

#define GLI_M_ulBits(x)  MTH_M_ulInterpretFloatAsLong(x)

#define GLI_M_ulClampToByte(x, s)                                                                \
    ((GLI_M_ulBits(x) & 0x400000)                                                                \
        ? ((GLI_M_ulBits(x) & 0xff00) ? (0xffUL << (s)) : ((GLI_M_ulBits(x) & 0xff) << (s)))     \
        : 0)

#define GLI_M_vAddClampedByte(ulColor, x, s)                                                     \
    if (GLI_M_ulBits(x) & 0x400000)                                                              \
    {                                                                                            \
        if (GLI_M_ulBits(x) & 0xff00)                                                            \
            (ulColor) |= 0xffUL << (s);                                                          \
        else                                                                                     \
            (ulColor) |= (GLI_M_ulBits(x) & 0xff) << (s);                                        \
    }

void __cdecl GLI_vSerialComputeVertexColorIndexedNoAlpha(GLI_tdstInternalGlobalValuesFor3dEngine *p_stThis, short sCount, short *psIdx)
{
    short                   *p_sEnd;
    GLI_tdstAligned2DVector *p_stOut;
    GEO_tdstColor           *p_stCol;
    GEO_tdstColor            stBase, stColor;
    unsigned long            ulAlpha, ulR, ulG, ulB;

    p_sEnd = psIdx + sCount;
    stBase.xR = p_stThis->GLI_stColorsAdd.xR + 24576.0f;
    stBase.xG = p_stThis->GLI_stColorsAdd.xG + 24576.0f;
    stBase.xB = p_stThis->GLI_stColorsAdd.xB + 24576.0f;
    stBase.xA = p_stThis->GLI_stColorsAdd.xA + 24576.0f;
    p_stOut = p_stThis->GLI_ScreenPoint;
    ulAlpha = GLI_M_ulClampToByte(stBase.xA, 0);
    ulAlpha <<= 24;

    for (; psIdx < p_sEnd; psIdx++)
    {
        p_stCol = &p_stThis->GLI_aDEF_stColorsRLID[*psIdx];
        stColor.xR = p_stCol->xR * p_stThis->GLI_stColorsMul.xR + stBase.xR;
        stColor.xG = p_stCol->xG * p_stThis->GLI_stColorsMul.xG + stBase.xG;
        stColor.xB = p_stCol->xB * p_stThis->GLI_stColorsMul.xB + stBase.xB;
        ulR = GLI_M_ulClampToByte(stColor.xR, 16);
        ulG = GLI_M_ulClampToByte(stColor.xG, 8);
        ulB = GLI_M_ulClampToByte(stColor.xB, 0);
        p_stOut[*psIdx].ulPackedColor = ulAlpha | ulR | ulG | ulB;
    }
}

void __cdecl GLI_vSerialComputeVertexColor2NoAlpha(GLI_tdstInternalGlobalValuesFor3dEngine *p_stThis, short sCount)
{
    GLI_tdstAligned2DVector *p_stOut;
    GEO_tdstColor           *p_stCol;
    GEO_tdstColor            stBase, stColor;
    unsigned long            ulR, ulG, ulB, ulAlpha;

    stBase.xR = p_stThis->GLI_stColorsAdd.xR + 24576.0f;
    stBase.xG = p_stThis->GLI_stColorsAdd.xG + 24576.0f;
    stBase.xB = p_stThis->GLI_stColorsAdd.xB + 24576.0f;
    stBase.xA = p_stThis->GLI_stColorsAdd.xA + 24576.0f;
    p_stOut = p_stThis->GLI_ScreenPoint;
    p_stCol = p_stThis->GLI_aDEF_stColorsRLID;
    ulAlpha = GLI_M_ulClampToByte(stBase.xA, 0);
    ulAlpha <<= 24;

    while (sCount--)
    {
        stColor.xR = p_stCol->xR * p_stThis->GLI_stColorsMul.xR + stBase.xR;
        stColor.xG = p_stCol->xG * p_stThis->GLI_stColorsMul.xG + stBase.xG;
        stColor.xB = p_stCol->xB * p_stThis->GLI_stColorsMul.xB + stBase.xB;
        ulB = GLI_M_ulClampToByte(stColor.xB, 0);
        ulR = GLI_M_ulClampToByte(stColor.xR, 16);
        ulG = GLI_M_ulClampToByte(stColor.xG, 8);
        p_stOut->ulPackedColor = ulAlpha | ulR | ulG | ulB;
        p_stOut++;
        p_stCol++;
    }
}

void __cdecl GLI_vSerialComputeVertexColorIndexedAlpha(GLI_tdstInternalGlobalValuesFor3dEngine *p_stThis, short sCount, short *psIdx)
{
    GEO_tdstColor  stBase, stColor;
    unsigned long  ulColor;

    stBase.xR = p_stThis->GLI_stColorsAdd.xR + 24576.0f;
    stBase.xG = p_stThis->GLI_stColorsAdd.xG + 24576.0f;
    stBase.xB = p_stThis->GLI_stColorsAdd.xB + 24576.0f;
    stBase.xA = p_stThis->GLI_stColorsAdd.xA + 24576.0f;

    while (sCount--)
    {
        stColor.xR = p_stThis->GLI_aDEF_stColorsRLID[*psIdx].xR * p_stThis->GLI_stColorsMul.xR + stBase.xR;
        stColor.xG = p_stThis->GLI_aDEF_stColorsRLID[*psIdx].xG * p_stThis->GLI_stColorsMul.xG + stBase.xG;
        stColor.xB = p_stThis->GLI_aDEF_stColorsRLID[*psIdx].xB * p_stThis->GLI_stColorsMul.xB + stBase.xB;
        stColor.xA = p_stThis->GLI_aDEF_stColorsRLID[*psIdx].xA * p_stThis->GLI_stColorsMul.xA + stBase.xA;
        ulColor = 0;
        GLI_M_vAddClampedByte(ulColor, stColor.xR, 16);
        GLI_M_vAddClampedByte(ulColor, stColor.xG, 8);
        GLI_M_vAddClampedByte(ulColor, stColor.xB, 0);
        GLI_M_vAddClampedByte(ulColor, stColor.xA, 24);
        p_stThis->GLI_ScreenPoint[*psIdx].ulPackedColor = ulColor;
        psIdx++;
    }
}

void __cdecl GLI_vSerialComputeVertexColor2Alpha(GLI_tdstInternalGlobalValuesFor3dEngine *p_stThis, short sCount)
{
    GLI_tdstAligned2DVector *p_stOut;
    GEO_tdstColor           *p_stCol;
    GEO_tdstColor            stBase, stColor;

    stBase.xR = p_stThis->GLI_stColorsAdd.xR + 24576.0f;
    stBase.xG = p_stThis->GLI_stColorsAdd.xG + 24576.0f;
    stBase.xB = p_stThis->GLI_stColorsAdd.xB + 24576.0f;
    stBase.xA = p_stThis->GLI_stColorsAdd.xA + 24576.0f;
    p_stOut = p_stThis->GLI_ScreenPoint;
    p_stCol = p_stThis->GLI_aDEF_stColorsRLID;

    while (sCount--)
    {
        p_stOut->ulPackedColor = 0;
        stColor.xR = p_stCol->xR * p_stThis->GLI_stColorsMul.xR + stBase.xR;
        stColor.xG = p_stCol->xG * p_stThis->GLI_stColorsMul.xG + stBase.xG;
        stColor.xB = p_stCol->xB * p_stThis->GLI_stColorsMul.xB + stBase.xB;
        stColor.xA = p_stCol->xA * p_stThis->GLI_stColorsMul.xA + stBase.xA;
        p_stCol++;
        GLI_M_vAddClampedByte(p_stOut->ulPackedColor, stColor.xR, 16);
        GLI_M_vAddClampedByte(p_stOut->ulPackedColor, stColor.xG, 8);
        GLI_M_vAddClampedByte(p_stOut->ulPackedColor, stColor.xB, 0);
        GLI_M_vAddClampedByte(p_stOut->ulPackedColor, stColor.xA, 24);
        p_stOut++;
    }
}
