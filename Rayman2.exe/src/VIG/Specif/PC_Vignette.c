#include "GLI/GLI_fastload.h"
#include "cpa_std.h"
#include "GAM/Specif/PC_DrawLock.h"
#include "TMP/Tmp_Ext.h"
#include "ERM/CpaError.h"
#include "FIL/FIL_Pub.h"
#include "FIL/Specif/PC_File.h"
#include "GLD/GLD_Pub.h"
#include "GLI/GLD.h"
#include <string.h>
#include "GLI.h"
#include "GLI/Specif/PC_DllInterface.h"

#include "GEO/color.h"
#include "GLI/PixFmt.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/Memory.h"
#include "GLI/Specif/PC_Texture.h"
#include "GLI/Gli_Vig.h"
#include "VIG/Specif/PC_Vignette.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "GLI/Specif/PC_Globals.h"
#include "acp_opfi.h"
#include "GLI/Init_Gli.h"
#include "GAM/Specif/PC_GameITF.h"

/* FIX(BUGS.md#11) */
static unsigned long gs_ulOverlayBufferCapacity = 0;

/* 0x004A4024 */
unsigned char g_ucVIGModuleId = C_ucModuleNotInitialized;

GLI_PC_tdstProgressUi VIG_g_stActualVignette;        /* 0x005163E0 */
unsigned char VIG_g_bExtendedVignettesEnabled;       /* 0x005166C0 */

unsigned short VIG_g_hGLDDevice = 0;
unsigned short VIG_g_hGLDViewport = 0;
void          *GLI_PC_g_hOverlaySemaphore = NULL;
unsigned char *VIG_g_p_ucTmpBuffer = NULL;
struct FIL_tdstConcatFile_ *VIG_g_hConcatVignetteFile = NULL;

void __cdecl VIG_fn_vFirstInit(void)
{
    VIG_g_bExtendedVignettesEnabled = 0;

    if (g_ucVIGModuleId == C_ucModuleNotInitialized) {
        g_ucVIGModuleId = Erm_fn_ucInitErrMsg();
    }
}

void __cdecl VIG_fn_vInitVignette(void)
{

    GLD_tdstViewportAttributes stViewAttrib;
    unsigned long ulSize;

    GAM_PC_M_ulWaitDrawSemaphore((HANDLE)GLI_PC_g_hOverlaySemaphore);

    FIL_fn_vInitGlobalHandleToFileInConcatFile();

    GLD_bGetViewportAttributes(VIG_g_hGLDDevice,
                               VIG_g_hGLDViewport,
                               &stViewAttrib);

    ulSize = stViewAttrib.dwWidth * stViewAttrib.dwHeight * 2;
    /* FIX(BUGS.md#11) */
    /* The GLI memory block cannot hold the buffer above about 2 M pixels: take it from the C
       heap. Kept while it is large enough, since UI objects copy the pointer; a smaller one is
       left allocated, as retail leaves every buffer. Zeroed like a GLI block allocation. */
    if (ulSize > gs_ulOverlayBufferCapacity) {
        VIG_g_stActualVignette.p_vBuffer = calloc(1, ulSize);
        gs_ulOverlayBufferCapacity = (VIG_g_stActualVignette.p_vBuffer != NULL) ? ulSize : 0;
    }
    else if (ulSize != 0)
        memset(VIG_g_stActualVignette.p_vBuffer, 0, ulSize);
    if (VIG_g_stActualVignette.p_vBuffer == NULL) {
        /* No buffer: a 0 x 0 overlay instead of retail's write through NULL. */
        ulSize = 0;
        stViewAttrib.dwHeight = 0;
        stViewAttrib.dwWidth = 0;
    }
    VIG_g_stActualVignette.lBufferSize = (long)ulSize;
    VIG_g_stActualVignette.lBufferDimC = (long)stViewAttrib.dwWidth;
    VIG_g_stActualVignette.lBufferDim8 = (long)stViewAttrib.dwHeight;

    GAM_PC_M_bReleaseDrawSemaphore((HANDLE)GLI_PC_g_hOverlaySemaphore);
}

void __cdecl VIG_fn_vOpenBigFileVignette(char *path)
{
    char  szSaved[256];
    void *pHandle;

    pHandle = FIL_fn_vOpenConcatFile(path);
    VIG_g_hConcatVignetteFile = pHandle;

    if (pHandle == NULL) {
        strcpy(szSaved, path);
        sprintf(path,
                "%c\\\\%s",
                (int)g_cCDROM,
                szSaved);
        pHandle = FIL_fn_vOpenConcatFile(path);
        VIG_g_hConcatVignetteFile = pHandle;

        while (pHandle == NULL) {
            int iRc = Erm_fn_iMessageBox(
                "Please insert the CD",
                "Please insert the CD",
                MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL);
            if (iRc == 2) {
                GLI_FatalExitOrSleep();
            }
            pHandle = FIL_fn_vOpenConcatFile(path);
            VIG_g_hConcatVignetteFile = pHandle;
        }

        strcpy(path, szSaved);
    }
}
void __cdecl VIG_fn_vCloseBigFileVignette(void)
{
    FIL_fn_vCloseConcatFile(&VIG_g_hConcatVignetteFile);
    FIL_fn_vFreeGlobalHandleToFileInConcatFile();
}

void __cdecl GLI_PC_fn_vSetOverlayDevice(unsigned short p_uArg1, unsigned short p_uArg2, void *h_pGdiHandle)
{
    VIG_g_hGLDDevice   = p_uArg1;
    VIG_g_hGLDViewport = p_uArg2;
    GLI_PC_g_hOverlaySemaphore = h_pGdiHandle;
}

/* 0x0045edf0 */
void __cdecl VIG_fn_vRefreshActualVignette(void)
{
    if (VIG_g_stActualVignette.p_vBuffer != (void *)0) {
        VIG_fn_vDisplayVignette(&VIG_g_stActualVignette);
    }
}

/* 0x0045ee10 */
void __cdecl VIG_fn_vDisplayVignette(struct GLI_PC_stProgressUi *p_stUiObject)
{
    GLD_tdstViewportAttributes stViewAttrib;

    if (_stricmp(p_stUiObject->szName, VIG_g_stActualVignette.szName) != 0) {
        VIG_fn_vLoadVignetteInStructure(p_stUiObject, p_stUiObject->szName, p_stUiObject->lFormatKind);
    }
    GAM_PC_M_ulWaitDrawSemaphore((HANDLE)GLI_PC_g_hOverlaySemaphore);
    GLD_bGetViewportAttributes(VIG_g_hGLDDevice, VIG_g_hGLDViewport, &stViewAttrib);
    GLI_vWrite16bBitmapToBackBuffer(p_stUiObject->p_vBuffer,
                                          p_stUiObject->lBufferDimC,
                                          p_stUiObject->lBufferDim8,
                                          stViewAttrib.dwLeftInPixForClip, stViewAttrib.dwTopInPixForClip,
                                          stViewAttrib.dwRightInPixForClip, stViewAttrib.dwBottomInPixForClip);
    GLD_bFlipDeviceWithSynchro(VIG_g_hGLDDevice, C_NoSynchro);
    GAM_PC_M_bReleaseDrawSemaphore((HANDLE)GLI_PC_g_hOverlaySemaphore);
}

/* 0x0045eed0 */
void __cdecl VIG_fn_vDisplayBarToVignette(GLI_PC_tdstProgressUi *p_stUi)
{
    GLD_tdstViewportAttributes stViewAttr;
    unsigned long ulCurPos;
    unsigned long ulLastPos;

    if (_stricmp(p_stUi->szName, VIG_g_stActualVignette.szName) != 0) {
        VIG_fn_vLoadVignetteInStructure(p_stUi, p_stUi->szName, p_stUi->lFormatKind);
    }
    if (p_stUi->ucProgressBarEnabled == 0) {
        return;
    }
    ulCurPos = p_stUi->ulProgressBarCurPos;
    ulLastPos = p_stUi->ulProgressBarLastPos;
    if (ulCurPos <= ulLastPos) {
        return;
    }
    GAM_PC_M_ulWaitDrawSemaphore(GLI_PC_g_hOverlaySemaphore);
    GLD_bGetViewportAttributes(VIG_g_hGLDDevice, VIG_g_hGLDViewport, &stViewAttr);
    GLI_vWrite16bBitmapToBackBuffer(p_stUi->p_vBuffer, p_stUi->lBufferDimC, p_stUi->lBufferDim8,
                                          stViewAttr.dwLeftInPixForClip, stViewAttr.dwTopInPixForClip,
                                          stViewAttr.dwRightInPixForClip, stViewAttr.dwBottomInPixForClip);
    GLD_bFlipDeviceWithSynchro(VIG_g_hGLDDevice, C_NoSynchro);
    GAM_PC_M_bReleaseDrawSemaphore(GLI_PC_g_hOverlaySemaphore);
}

/* 0x0045efb0 */
void __cdecl GLI_RefreshUiSurfaceUnsynchronized(GLI_PC_tdstProgressUi *p_stUi)
{
    GLD_tdstViewportAttributes stViewAttr;

    if (_stricmp(p_stUi->szName, VIG_g_stActualVignette.szName) != 0) {
        VIG_fn_vLoadVignetteInStructure(p_stUi, p_stUi->szName, p_stUi->lFormatKind);
    }
    GLD_bGetViewportAttributes(VIG_g_hGLDDevice, VIG_g_hGLDViewport, &stViewAttr);
    GLI_vWrite16bBitmapToBackBuffer(p_stUi->p_vBuffer, p_stUi->lBufferDimC, p_stUi->lBufferDim8,
                                          stViewAttr.dwLeftInPixForClip, stViewAttr.dwTopInPixForClip,
                                          stViewAttr.dwRightInPixForClip, stViewAttr.dwBottomInPixForClip);
}
void __cdecl VIG_fn_vSetPointToMemoryBuffer(GLI_PC_tdstProgressUi *p_stUi,
                                         int x,
                                         int y,
                                         float *p_xBlendDesc)
{

    if (x >= 0 && x < p_stUi->lBufferDimC && y >= 0 && y < p_stUi->lBufferDim8)
    {
        if (p_stUi->lFormatKind == GLI_EVF_BGRA8888_UL)
        {
            GEO_tdstColor  stColor;

            stColor.xR = (float)(p_xBlendDesc[0] * (1.0f - p_xBlendDesc[3]) + (((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 4]     / 255.0) * p_xBlendDesc[3]);
            stColor.xG = (float)(p_xBlendDesc[1] * (1.0f - p_xBlendDesc[3]) + (((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 4 + 1] / 255.0) * p_xBlendDesc[3]);
            stColor.xB = (float)(p_xBlendDesc[2] * (1.0f - p_xBlendDesc[3]) + (((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 4 + 2] / 255.0) * p_xBlendDesc[3]);
            ((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 4]     = (unsigned char)(stColor.xR * 255.0f);
            ((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 4 + 1] = (unsigned char)(stColor.xG * 255.0f);
            ((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 4 + 2] = (unsigned char)(stColor.xB * 255.0f);
        }
        else if (p_stUi->lFormatKind == GLI_EVF_BGR565_UL)
        {
            GEO_tdstColor  stColor;
            unsigned short usPixel;
            long           lRedLoss, lGreenLoss, lBlueLoss;
            unsigned short usRed, usGreen, usBlue;

            lRedLoss  = 8 - p_stUi->stPixelFormat.lRedNbBits;
            lGreenLoss = 8 - p_stUi->stPixelFormat.lGreenNbBits;
            lBlueLoss  = 8 - p_stUi->stPixelFormat.lBlueNbBits;
            usPixel = ((unsigned short *)p_stUi->p_vBuffer)[p_stUi->lBufferDimC * y + x];
            stColor.xB = (unsigned short)(((usPixel & (unsigned short)p_stUi->stPixelFormat.ulBlueMask) >> p_stUi->stPixelFormat.lBlueShift) << lBlueLoss);
            stColor.xG = (unsigned short)(((usPixel & (unsigned short)p_stUi->stPixelFormat.ulGreenMask) >> p_stUi->stPixelFormat.lGreenShift) << lGreenLoss);
            stColor.xR = (unsigned short)(((usPixel & (unsigned short)p_stUi->stPixelFormat.ulRedMask) >> p_stUi->stPixelFormat.lRedShift) << lRedLoss);
            usBlue  = (unsigned char)(stColor.xB * p_xBlendDesc[3] + p_xBlendDesc[2] * 255.0 * (1.0 - p_xBlendDesc[3]));
            usGreen = (unsigned char)(stColor.xG * p_xBlendDesc[3] + p_xBlendDesc[1] * 255.0 * (1.0 - p_xBlendDesc[3]));
            usRed   = (unsigned char)(stColor.xR * p_xBlendDesc[3] + p_xBlendDesc[0] * 255.0 * (1.0 - p_xBlendDesc[3]));
            ((unsigned short *)p_stUi->p_vBuffer)[p_stUi->lBufferDimC * y + x] =
                  ((usRed   >> lRedLoss)   << p_stUi->stPixelFormat.lRedShift)
                | ((usGreen >> lGreenLoss) << p_stUi->stPixelFormat.lGreenShift)
                | ((usBlue  >> lBlueLoss)  << p_stUi->stPixelFormat.lBlueShift);
        }
        else if (p_stUi->lFormatKind == GLI_EVF_BGR1555_UL)
        {
            GEO_tdstColor  stColor;
            unsigned char  a_ucPixel[2];

            a_ucPixel[0] = ((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 2];
            a_ucPixel[1] = ((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 2 + 1];
            stColor.xR = (float)(((*(unsigned short *)a_ucPixel & 0x001f) << 3) / 255.0);
            stColor.xG = (float)(((*(unsigned short *)a_ucPixel & 0x03e0) >> 3) / 255.0);
            stColor.xB = (float)(((*(unsigned short *)a_ucPixel & 0x7c00) >> 7) / 255.0);
            stColor.xR = stColor.xR * p_xBlendDesc[3] + p_xBlendDesc[0] * (1.0f - p_xBlendDesc[3]);
            stColor.xG = stColor.xG * p_xBlendDesc[3] + p_xBlendDesc[1] * (1.0f - p_xBlendDesc[3]);
            stColor.xB = stColor.xB * p_xBlendDesc[3] + p_xBlendDesc[2] * (1.0f - p_xBlendDesc[3]);
            *(unsigned short *)a_ucPixel = (((unsigned char)(stColor.xB * 255.0f) & 0xf8) << 7)
                                         + (((unsigned char)(stColor.xG * 255.0f) & 0xf8) << 2)
                                         + ((unsigned char)(stColor.xR * 255.0f) >> 3);
            ((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 2]     = a_ucPixel[0];
            ((unsigned char *)p_stUi->p_vBuffer)[(p_stUi->lBufferDimC * y + x) * 2 + 1] = a_ucPixel[1];
        }
    }
}

/* 0x0045f420 */
void __cdecl VIG_fn_vAddBarToVignette(GLI_PC_tdstProgressUi *p_stUi)
{
    float *p_xBlend;
    unsigned long ulX;
    unsigned long ulY;
    unsigned long ulXEnd;
    unsigned long ulYEnd;
    long lYTop;
    long lYBottom;

    if (VIG_g_stActualVignette.ulProgressBarDivisor == 0) {
        VIG_g_stActualVignette.ulProgressBarDivisor = 100;
    }
    ulY = (unsigned long)p_stUi->lBarYStart;
    ulYEnd = (unsigned long)p_stUi->lBarYEnd;
    if (ulY <= ulYEnd) {
        do {
            ulX = (unsigned long)p_stUi->lBarXStart;
            ulXEnd = (unsigned long)p_stUi->lBarXEnd;
            if (ulX <= ulXEnd) {
                p_xBlend = p_stUi->a_xBackgroundBlend;
                do {
                    VIG_fn_vSetPointToMemoryBuffer(p_stUi, (int)ulX, (int)ulY, p_xBlend);
                    ulXEnd = (unsigned long)p_stUi->lBarXEnd;
                    ulX++;
                } while (ulX <= ulXEnd);
            }
            ulYEnd = (unsigned long)p_stUi->lBarYEnd;
            ulY++;
        } while (ulY <= ulYEnd);
    }
    ulX = (unsigned long)p_stUi->lBarXStart + 1;
    ulXEnd = (unsigned long)p_stUi->lBarXEnd - 1;
    if (ulX <= ulXEnd) {
        p_xBlend = p_stUi->a_xBorderBlend;
        do {
            lYTop = p_stUi->lBarYStart;
            VIG_fn_vSetPointToMemoryBuffer(p_stUi, (int)ulX, lYTop, p_xBlend);
            lYBottom = p_stUi->lBarYEnd;
            VIG_fn_vSetPointToMemoryBuffer(p_stUi, (int)ulX, lYBottom, p_xBlend);
            ulXEnd = (unsigned long)p_stUi->lBarXEnd - 1;
            ulX++;
        } while (ulX <= ulXEnd);
    }
    ulY = (unsigned long)p_stUi->lBarYStart;
    ulYEnd = (unsigned long)p_stUi->lBarYEnd;
    if (ulY <= ulYEnd) {
        p_xBlend = p_stUi->a_xBorderBlend;
        do {
            lYTop = p_stUi->lBarXStart;
            VIG_fn_vSetPointToMemoryBuffer(p_stUi, lYTop, (int)ulY, p_xBlend);
            lYBottom = p_stUi->lBarXEnd;
            VIG_fn_vSetPointToMemoryBuffer(p_stUi, lYBottom, (int)ulY, p_xBlend);
            ulYEnd = (unsigned long)p_stUi->lBarYEnd;
            ulY++;
        } while (ulY <= ulYEnd);
    }
    VIG_fn_vRefreshBarToVignette(&VIG_g_stActualVignette, 0, VIG_g_stActualVignette.ulProgressBarCurPos);
}

/* 0x0045f530 */
void __cdecl VIG_fn_vRefreshBarToVignette(GLI_PC_tdstProgressUi *p_stUi,
                                     unsigned int old_progress,
                                     unsigned int new_progress)
{
    unsigned long ulWidth, ulHeight;
    unsigned long ulX, ulY;
    unsigned long ulYUp, ulYDown, ulXLeft, ulXRight;
    float         a_xColor[4];

    if (old_progress < new_progress)
    {
        ulWidth  = p_stUi->lBarXEnd - p_stUi->lBarXStart;
        ulHeight = p_stUi->lBarYEnd - p_stUi->lBarYStart;
        for (ulY = p_stUi->lBarYStart + 2; ulY <= (unsigned long)p_stUi->lBarYEnd - 2; ulY++)
        {
            ulYUp   = ulY - p_stUi->lBarYStart;
            ulYDown = p_stUi->lBarYEnd - ulY;
            for (ulX = p_stUi->lBarXStart + old_progress + 2; ulX <= (unsigned long)(p_stUi->lBarXStart + new_progress + 1); ulX++)
            {
                ulXLeft  = ulX - p_stUi->lBarXStart;
                ulXRight = p_stUi->lBarXEnd - ulX;
                a_xColor[0] = p_stUi->a_xCornerBlend[0][0] * (float)((ulWidth - ulXLeft) * (ulHeight - ulYUp)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[1][0] * (float)((ulWidth - ulXRight) * (ulHeight - ulYUp)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[2][0] * (float)((ulWidth - ulXLeft) * (ulHeight - ulYDown)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[3][0] * (float)((ulWidth - ulXRight) * (ulHeight - ulYDown)) / (float)(ulWidth * ulHeight);
                a_xColor[1] = p_stUi->a_xCornerBlend[0][1] * (float)((ulWidth - ulXLeft) * (ulHeight - ulYUp)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[1][1] * (float)((ulWidth - ulXRight) * (ulHeight - ulYUp)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[2][1] * (float)((ulWidth - ulXLeft) * (ulHeight - ulYDown)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[3][1] * (float)((ulWidth - ulXRight) * (ulHeight - ulYDown)) / (float)(ulWidth * ulHeight);
                a_xColor[2] = p_stUi->a_xCornerBlend[0][2] * (float)((ulWidth - ulXLeft) * (ulHeight - ulYUp)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[1][2] * (float)((ulWidth - ulXRight) * (ulHeight - ulYUp)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[2][2] * (float)((ulWidth - ulXLeft) * (ulHeight - ulYDown)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[3][2] * (float)((ulWidth - ulXRight) * (ulHeight - ulYDown)) / (float)(ulWidth * ulHeight);
                a_xColor[3] = p_stUi->a_xCornerBlend[0][3] * (float)((ulWidth - ulXLeft) * (ulHeight - ulYUp)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[1][3] * (float)((ulWidth - ulXRight) * (ulHeight - ulYUp)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[2][3] * (float)((ulWidth - ulXLeft) * (ulHeight - ulYDown)) / (float)(ulWidth * ulHeight)
                            + p_stUi->a_xCornerBlend[3][3] * (float)((ulWidth - ulXRight) * (ulHeight - ulYDown)) / (float)(ulWidth * ulHeight);
                if (ulX <= (unsigned long)p_stUi->lBarXEnd - 2)
                    VIG_fn_vSetPointToMemoryBuffer(p_stUi, ulX, ulY, a_xColor);
            }
        }
    }
}

/* 0x0045f7e0 */
void __cdecl VIG_fn_vAddToProgressBar(long lIncrement)
{
    unsigned long ulSpan;

    ulSpan = VIG_g_stActualVignette.lBarXEnd - VIG_g_stActualVignette.lBarXStart - 3;
    if (VIG_g_stActualVignette.ucProgressBarEnabled)
    {
        VIG_g_stActualVignette.ulProgressBarAccum += lIncrement;
        VIG_g_stActualVignette.ulProgressBarCurPos = ulSpan * VIG_g_stActualVignette.ulProgressBarAccum / VIG_g_stActualVignette.ulProgressBarDivisor;
        if ((VIG_g_stActualVignette.ulProgressBarCurPos > VIG_g_stActualVignette.ulProgressBarLastPos)
        &&  (VIG_g_stActualVignette.ulProgressBarCurPos - VIG_g_stActualVignette.ulProgressBarLastPos > ulSpan / 10 / 5))
        {
            VIG_fn_vRefreshBarToVignette(&VIG_g_stActualVignette, VIG_g_stActualVignette.ulProgressBarLastPos, VIG_g_stActualVignette.ulProgressBarCurPos);
            GLI_fn_vRefreshProgressUiIfDue(&VIG_g_stActualVignette); /* bounded rate, the bar is in the buffer */
            VIG_g_stActualVignette.ulProgressBarLastPos = VIG_g_stActualVignette.ulProgressBarCurPos;
        }
    }
}

void __cdecl VIG_fn_vLoadBMPVignette(struct GLI_PC_stProgressUi *p_stUiObject, char *p_szName, int iFmt)
{
    char                  szFile[260];
    char                  szFile2[260];
    char                 *p_szOut;
    short                 sLo;
    short                 sHi;
    short                 sLo2;
    short                 sHi2;
    short                 sPick;
    GLD_tdstPixelFormat   stDevFmt;
    FIL_tdstGF            stGF;
    char                 *p_szDot;

    p_szOut = szFile;
    if (iFmt != 1 && iFmt != 2 && iFmt != 3)
    {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(10, g_ucVIGModuleId, 0, 6, -1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, NULL);
    }
    if (GLI_PC_fn_szStristr(p_szName, "Random") != NULL)
    {
        sscanf(p_szName, "Random<%[^,],%hi,%hi,%[^,],%hi,%hi>",
               szFile, &sLo, &sHi, szFile2, &sLo2, &sHi2);
        if (VIG_g_bExtendedVignettesEnabled != 0)
        {
            sHi = sHi2;
            sLo = sLo2;
            p_szOut = szFile2;
        }
        sPick = sHi;
        if (sHi != sLo)
        {
            srand((unsigned int)time(NULL));
            sPick = (short)((rand() * (sHi - sLo)) / RAND_MAX + sLo);
        }
        sprintf(p_szOut, "%s%02d.gf", p_szOut, sPick);
    }
    else
    {
        strcpy(szFile, p_szName);
        p_szDot = strrchr(szFile, '.');
        strcpy(p_szDot, ".gf");
    }
    FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(VIG_g_hConcatVignetteFile, fn_szGetVignettesDataPath(), p_szOut, &stGF);
    if (stGF.p_ucBitMap != NULL)
        VIG_g_p_ucTmpBuffer = stGF.p_ucBitMap;
    p_stUiObject->p_vBuffer = VIG_g_stActualVignette.p_vBuffer;
    strcpy(VIG_g_stActualVignette.szName, p_szOut);
    GLD_vYInvertBitmap24b(VIG_g_p_ucTmpBuffer, VIG_PC_C_lVignetteWidth, VIG_PC_C_lVignetteHeight);
    GLD_bGetPixelFormatOfDevice(&stDevFmt, (short)VIG_g_hGLDDevice, (short)VIG_g_hGLDViewport);
    if (stDevFmt.lPixelNbBits == 0x20)
    {
        VIG_g_stActualVignette.lFormatKind = 0;
        GLD_vSetDefinedPixelFormat(&VIG_g_stActualVignette.stPixelFormat, 5);
        memcpy(VIG_g_stActualVignette.p_vBuffer, VIG_g_p_ucTmpBuffer,
               (size_t)VIG_g_stActualVignette.lBufferSize);
    }
    else if (stDevFmt.lPixelNbBits == 0x10)
    {
        if (VIG_g_stActualVignette.lBufferDimC == VIG_PC_C_lVignetteWidth && VIG_g_stActualVignette.lBufferDim8 == VIG_PC_C_lVignetteHeight)
            GLD_vBitmapConvert24bTo16bPixelFormat((unsigned short *)VIG_g_stActualVignette.p_vBuffer,
                                                  VIG_g_p_ucTmpBuffer, VIG_PC_C_lVignetteWidth, VIG_PC_C_lVignetteHeight);
        else
            GLD_vBitmapConvert24bTo16bPixelFormatAndFiltre((unsigned short *)VIG_g_stActualVignette.p_vBuffer,
                                                           VIG_g_stActualVignette.lBufferDimC,
                                                           VIG_g_stActualVignette.lBufferDim8,
                                                           VIG_g_p_ucTmpBuffer, VIG_PC_C_lVignetteWidth, VIG_PC_C_lVignetteHeight);
        VIG_g_stActualVignette.lFormatKind = 2;
        GLD_vSetDefinedPixelFormat(&VIG_g_stActualVignette.stPixelFormat, 7);
        GLD_vBitmapConvert16bPixelFormat(&stDevFmt, &VIG_g_stActualVignette.stPixelFormat,
                                         (unsigned short *)VIG_g_stActualVignette.p_vBuffer,
                                         VIG_g_stActualVignette.lBufferSize);
    }
    GLD_vCopyPixelFormat(&VIG_g_stActualVignette.stPixelFormat, &stDevFmt);
    *p_stUiObject = VIG_g_stActualVignette;
    FIL_fn_vFreeBMP(&VIG_g_p_ucTmpBuffer);
}

/* 0x0045fb90 */
char * __cdecl GLI_PC_fn_szStristr(char *szHaystack, char *szNeedle)
{
    char *p_szScan      = szHaystack;
    char *p_szMatch     = szHaystack;

    char *p_szNeedle    = szNeedle;

    while (*p_szScan != '\0') {
        if (*p_szNeedle == '\0') {
            break;
        }
        {
            if (tolower(*p_szScan) ==
                tolower(*p_szNeedle)) {

                if (p_szMatch == NULL) {
                    p_szMatch = p_szScan;
                }
                p_szNeedle++;
            } else {

                p_szNeedle = szNeedle;
                p_szMatch  = NULL;
            }
            p_szScan++;
        }
    }

    return (*p_szNeedle == '\0') ? p_szMatch : NULL;
}

void __cdecl VIG_fn_vLoadVignetteInStructure(struct GLI_PC_stProgressUi *p_stUiObject, char *p_szName, int iFmt)
{
    VIG_fn_vFreeVignette(p_stUiObject);
    VIG_fn_vLoadBMPVignette(p_stUiObject, p_szName, iFmt);
}

void __cdecl VIG_fn_vPreLoadVignetteInStructure(struct GLI_PC_stProgressUi *p_stUiObject, char *p_szName, long lMode)
{
    if (_stricmp(p_stUiObject->szName, p_szName) != 0)
    {
        VIG_fn_vFreeVignette(p_stUiObject);
        strcpy(p_stUiObject->szName, p_szName);
        p_stUiObject->lFormatKind = lMode;
    }
}

void __cdecl VIG_fn_vFreeVignette(struct GLI_PC_stProgressUi *p_stUiObject)
{
    p_stUiObject->ucProgressBarEnabled = 0;
    VIG_g_stActualVignette.szName[0] = 0;
}
