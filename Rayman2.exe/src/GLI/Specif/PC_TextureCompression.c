#include "GLI/Specif/PC_TextureCompression.h"
#include "GLI/load.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI.h"

#include "TEX.H"
#include "GLI/Init_Gli.h"
#include "GLI/PixFmt.h"
#include "GLI/Specif/PC_TextureFormat.h"
#include "GLI/Cache.h"

#include "GLI/Memory.h"
#include "FIL/FIL_Pub.h"

#include "GLI/Specif/PC_DevInfo.h"
#include "GLI/Specif/PC_DllInterface.h"

/* 0x0042d1a0 */
unsigned char TEX_ucGetTextureQualityLevel(struct GLI_tdstTexture_ *p_stTexture)
{
   return( (unsigned char)p_stTexture->lTextureQuality );
}

#include "GAM/Actions/MS_Micro.h"
ACP_tdxBool fn_bMicroGetActivationFlag(MS_tdxHandleToMicro h_MS_Micro)
{
   return( h_MS_Micro->bIsActive );
}

/* 0x00501540 */
char szTexturePath[0x104];

char *__cdecl GLI_fn_szGetPathOfTexture(void)
{
    return szTexturePath;
}

/* 0x0042d1c0 */
int __cdecl GLI_lCompressTexturesSizeInX(struct GLI_tdstTexture_ *hTexture)
{
    int lSizeBefore;

    /* 0x00504824 */
    lSizeBefore = GLI_DRV_g_lGetSizeOfTexture(hTexture);
    hTexture->uwWidth >>= 1;
    return lSizeBefore - GLI_DRV_g_lGetSizeOfTexture(hTexture);
}

/* 0x0042d1f0 */
int __cdecl GLI_lCompressTexturesSizeInY(struct GLI_tdstTexture_ *hTexture)
{
    int lSizeBefore;

    /* 0x00504824 */
    lSizeBefore = GLI_DRV_g_lGetSizeOfTexture(hTexture);
    hTexture->uwHeight >>= 1;
    return lSizeBefore - GLI_DRV_g_lGetSizeOfTexture(hTexture);
}

/* 0x0042d220 */
int __cdecl GLI_lCompressTextureSize(struct GLI_tdstTexture_ *hTexture)
{
    int lSize;

    if (hTexture->uwHeight <= 4 || hTexture->uwWidth <= 4)
        return 0;

    lSize = GLI_DRV_g_lGetSizeOfTexture(hTexture);
    hTexture->ulCompressionCounter += 1;
    hTexture->uwHeight >>= 1;
    hTexture->uwWidth >>= 1;
    return lSize - GLI_DRV_g_lGetSizeOfTexture(hTexture);
}

/* 0x0042D270 */
long __cdecl TEX_lComputeCompression(void)
{
    long lSize;
    long lLimit;
    long lIdx;
    long lRound;
    long lCredit;
    unsigned long ulMaxSize;

    lSize = GLI_lComputeTexturesSize();
    lLimit = GLI_g_stCaps.ulTotalTextureMemory;
    if (GLI_g_stCaps.ulDriverCaps & GLI_PC_C_ulDrvCapsReserveTextureMemory)
        lLimit -= 0x8000;
    ulMaxSize = GLI_g_stCaps.ulTextureMaxSize;

    if (!(GLI_g_stCaps.ulTextureCaps & E_TEX_SupportNonSquare))
    {
        for (lIdx = 0; lIdx < 1024; lIdx++)
        {
            if (GLI_gs_aDEFTableOfTextureMemoryChannels[lIdx] != GLI_TEXIsUnallocated)
            {
                while (GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]->uwWidth > GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]->uwHeight)
                    lSize -= GLI_lCompressTexturesSizeInX(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
                while (GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]->uwWidth < GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]->uwHeight)
                    lSize -= GLI_lCompressTexturesSizeInY(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
                while (GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]->uwWidth > ulMaxSize)
                {
                    lSize -= GLI_lCompressTexturesSizeInX(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
                    lSize -= GLI_lCompressTexturesSizeInY(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
                }
            }
        }
    }
    else
    {
        for (lIdx = 0; lIdx < 1024; lIdx++)
        {
            if (GLI_gs_aDEFTableOfTextureMemoryChannels[lIdx] != GLI_TEXIsUnallocated)
                while (GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]->uwWidth > ulMaxSize)
                    lSize -= GLI_lCompressTexturesSizeInX(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
        }
        for (lIdx = 0; lIdx < 1024; lIdx++)
        {
            if (GLI_gs_aDEFTableOfTextureMemoryChannels[lIdx] != GLI_TEXIsUnallocated)
                while (GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]->uwHeight > ulMaxSize)
                    lSize -= GLI_lCompressTexturesSizeInY(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
        }
    }

    if (lLimit != -1)
    {
        lRound = 10;
        lCredit = 1;
        while (lSize > lLimit && lRound-- > 0)
        {
            if (lCredit)
            {
                lCredit--;
                for (lIdx = 1023; lIdx >= 0 && lSize > lLimit; lIdx--)
                {
                    if (GLI_gs_aDEFTableOfTextureMemoryChannels[lIdx] != GLI_TEXIsUnallocated
                        && TEX_ucGetTextureQualityLevel(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]) == TEX_C_QLOW)
                    {
                        lCredit++;
                        lSize -= GLI_lCompressTextureSize(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
                        if (lSize >= lLimit)
                            lSize -= GLI_lCompressTextureSize(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
                    }
                }
            }
            for (lIdx = 0; lIdx < 1024 && lSize > lLimit; lIdx++)
            {
                if (GLI_gs_aDEFTableOfTextureMemoryChannels[lIdx] != GLI_TEXIsUnallocated
                    && TEX_ucGetTextureQualityLevel(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]) != TEX_C_QLOW
                    && TEX_ucGetTextureQualityLevel(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]) != TEX_C_QHIGH)
                    lSize -= GLI_lCompressTextureSize(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
            }
            for (lIdx = 0; lIdx < 1024 && lSize > lLimit; lIdx++)
            {
                if (GLI_gs_aDEFTableOfTextureMemoryChannels[lIdx] != GLI_TEXIsUnallocated
                    && TEX_ucGetTextureQualityLevel(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]) == TEX_C_QHIGH)
                    lSize -= GLI_lCompressTextureSize(GLI_gs_aDEFTableOfTextureAlreadyRead[lIdx]);
            }
        }
    }
    return 0;
}
