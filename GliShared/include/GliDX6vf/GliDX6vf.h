#pragma once

#include "cpa_std.h"

#include "GLI/PixFmt.h"
#include "GLI/Init_Gli.h"
#include "GLI/Specif/PC_DevInfo.h"

struct GLI_tdstTexture_;

struct GLD_tdstViewportAttributes_;

long __cdecl GLI_DRV_lGetSizeOfTexture(struct GLI_tdstTexture_ *p_stTexture);

void __cdecl GLI_DRV_vClearZBufferRegion(long x0, long x1, long y0, long y1);

struct GLI_tdstInternalGlobalValuesFor3dEngine_;
void __cdecl GLI_DRV_vSetZClip(float zClip, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
void __cdecl GLI_DRV_vSetClipWindow(float x0, float x1, float y0, float y1, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
void __cdecl GLI_DRV_vAddBlackPolygon(long left, long top, long right, long bottom);
void __cdecl GLI_DRV_vNoBlackPolygon(void);
void __cdecl GLI_DRV_vComputeFogEffect(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
void __cdecl GLI_DRV_vDoOpaqueTextureSelection(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);

/* the game's window (SDL's) fullscreen in the display mode closest to lWidth x lHeight */
struct SDL_Window;
long __cdecl GLI_fn_bSetFullscreenMode(struct SDL_Window *p_stWindow, long lWidth, long lHeight);
void __cdecl GLI_DRV_vActivateGli(void *hwnd, int active);
void __cdecl GLI_DRV_vGetStats(unsigned long *out0, unsigned long *out1);
void __cdecl GLI_DRV_vCloseDriver(void);
void __cdecl GLI_DRV_xClearViewingList(void);
void __cdecl GLI_DRV_xSendListToViewport(struct GLD_tdstViewportAttributes_ *pVpt);
void __cdecl GLI_DRV_xSendElementTIToClip_TRIANGLES(void *element, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
void __cdecl GLI_DRV_xSendSingleTriangleToClip_TRIANGLES(void *pVertices, void *pUVSrc, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
void __cdecl GLI_DRV_vSendSingleLineToClip(void *param_1, void *param_2, void *param_3, void *param_4, void *param_5, void *param_6, long param_7, void *param_8);
void __cdecl GLI_DRV_vSendSpriteToClip(float *param_1, float param_2, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);
void __cdecl GLI_DRV_vSendSpriteToClipWithColors(float *param_1, unsigned int *param_2, float param_3, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);
void __cdecl GLI_DRV_vSendSpriteToClipWithUV(float *param_1, float *param_2, float param_3, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);
void __cdecl GLI_DrawBlackPolygons(void);
void __cdecl GLI_UpdateFogParameters(float *fogParams);
void __cdecl GLI_EnsureZFuncGreaterequal(void);
void __cdecl GLI_EnsureZFuncAlways(void);
void __cdecl GLI_SetBeginSceneOpaqueTextureState(void);
void __cdecl GLI_EnsureZWriteEnabled(void);
void __cdecl GLI_DisableZWriteIfEnabled(void);

void __cdecl GLI_vGetSelectedTextureFormat(char formatIndex, void *pixelFormat); /* 0x10007fa0 */

long __cdecl GLI_lFindFirstSetBit(unsigned int mask);                      /* 0x10007750 */
int __cdecl GLI_lMakeBitMask(int bitCount);                                /* 0x100078d0 */
unsigned int __cdecl GLI_lBitRunLength(unsigned int mask);                 /* 0x10007a40 */
/* a8_ulPixelFormat: a DDPIXELFORMAT record (size, flags, code, bits, red, green, blue, alpha mask) */
int __cdecl GLI_lPixelFormatMasksMatch3(const struct GLD_stPixelFormat *p_stDefined, const DWORD *a8_ulPixelFormat); /* 0x10007be0 */
int __cdecl GLI_lPixelFormatMasksMatch4(const struct GLD_stPixelFormat *p_stDefined, const DWORD *a8_ulPixelFormat); /* 0x10007c20 */
void __cdecl GLI_vDerivePixelFormatRecord(struct GLD_stPixelFormat *p_stDerived, const DWORD *a8_ulPixelFormat); /* 0x10007c60 */
int __cdecl GLI_lFindDefinedPixelFormat(const DWORD *a8_ulPixelFormat);                /* 0x10007d50 */
unsigned char __cdecl GLI_lGetOrAddDefinedPixelFormat(const DWORD *a8_ulPixelFormat);  /* 0x10007dc0 */
unsigned long __cdecl GLI_ulGetTextureMemoryCost(char formatClass, char plane, unsigned int height, unsigned int width); /* 0x100082a0 */

void __cdecl GLI_vTextureLoadError(void *textureRecord, unsigned int hr, char const *errorString);     /* 0x10009f10 */
void __cdecl GLI_vAnalyzeColorMask(unsigned int mask, int *shiftOut, int *adjustOut);                  /* 0x10009d10 */
void __cdecl GLI_vSelectPixelFormatForTexture(unsigned int textureFlags, void *pixelFormat);           /* 0x10009d60 */
