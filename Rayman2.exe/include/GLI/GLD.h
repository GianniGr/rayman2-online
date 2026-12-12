#pragma once

#include "GLD/GLD_Pub.h"

struct GLD_stDevice;
struct GLD_stViewport;

/* 0x420430 */
struct GLD_stViewport * __cdecl GLD_pGetViewport(GLD_tdhDevice hDev, GLD_tdhViewport hOldVP);

/* 0x420450 */
struct GLD_stDevice * __cdecl GLD_PC_pGetDevice(GLD_tdhDevice hDev);

/* 0x004211C0 */
long __cdecl GLD_PC_bRecreateDevice(GLD_tdhDevice hDev, struct GLD_stDevice *p_stDev);

/* 0x00420630 */
long __cdecl GLD_PC_lFindFreeDeviceHandle(short *p_hDev);

/* 0x00420d90 */
void __cdecl GLD_PC_fn_vRestartFrameTimer(void);

long __cdecl GLD_PC_lComputeWaitFrameForSmoothSynchro(long lMode);
void __cdecl GLD_vSimulateFlipSynchroWithoutVSync(long lFrameCount);
#if defined(RAYMAN2_HIGH_FRAMERATE)
/* The flip waits for the vertical blank (1, the original) or not (0: the display runs as fast as
   it can; the logic keeps its fixed step). 2 (GLD_PC_C_lVerticalSyncLowLatency): waits, and a
   driver that can also waits until the frame is shown, so no frames queue up before the screen
   (the others take it as 1). Given to the driver as "GetVerticalSync". */
#define GLD_PC_C_lVerticalSyncLowLatency    2
void __cdecl GLD_PC_vSetVerticalSync(long lVerticalSync);
long __cdecl GLD_PC_lGetVerticalSync(void);
/* Frame limiter (GLI/DevLimit.c): the flip waits until 1/N second after the previous one;
   0: no limit */
void __cdecl GLD_PC_vSetFrameLimit(long lFramesPerSecond);
long __cdecl GLD_PC_lGetFrameLimit(void);
void __cdecl GLD_PC_vWaitFrameLimit(void);
/* The fixed 60 Hz step on (1, the default) or off (0: the original's timing, the logic steps
   once per display frame at the display's rate, the flip waits for the vertical blank, no frame
   limit, nothing blended). Changes the frame length at once (GLI/Init_Gli.c). */
void __cdecl GLI_PC_fn_vSetHighFrameRate(long lHighFrameRate);
long __cdecl GLI_PC_fn_lGetHighFrameRate(void);
/* The vertical sync the flip uses: always with the fixed step off. Given to the driver as
   "GetVerticalSync". */
long __cdecl GLD_PC_lGetVerticalSyncInEffect(void);
#endif /* RAYMAN2_HIGH_FRAMERATE */
#if defined(RAYMAN2_ADVANCED_SETTINGS)
/* The renderer's quality settings (GLI/DevQual.c, docs/PLAN.md "Vulkan renderer" VK3): the
   engine keeps them (ubi.ini, Port Options); a driver reads them through "GetQuality" and gives
   the most it can do through "SetQualityLimit". A driver that never gives a limit leaves it 0:
   the setting does nothing with it. */
#define GLD_PC_C_lQualityAnisotropy     0   /* texture filter: 1 (the original's), 2, 4, 8, 16 */
#define GLD_PC_C_lQualityRenderScale    1   /* picture drawn at % of the window: 100 (the original's), 50, 75, 150, 200 */
#define GLD_PC_C_lQualityAntiAliasing   2   /* samples per pixel: 1 (the original's), 2, 4, 8 */
#define GLD_PC_C_lQualityToneMap        3   /* 0 (the original's), 1: drawn with more range, tone mapped */
#define GLD_PC_C_lQualityPixelLighting  4   /* 0 (the original's: per point), 1: the hardware branch's lights per pixel */
#define GLD_PC_C_lQualityShadows        5   /* 0 (the original's), 1: the drawn actors cast a shadow (SHW/ShwLevel.h); the
                                               driver's limit 1: it draws them now (Vulkan: ray queries, per-pixel lighting on) */
#define GLD_PC_C_lQualitySceneryLights  6   /* 0 (the original's: the RLI), 1: the scenery lit by its sector's lights (SCT/Specif/SectLgt.c), every driver */
#define GLD_PC_C_lQualityAmbientOcclusion 7 /* 0 (the original's), 1: the per-pixel lit colour darkened by ray-traced occlusion */
#define GLD_PC_C_lQualityGlobalIllumination 8 /* 0 (the original's), 1: the per-pixel lit colour plus one bounce of light, ray traced */
#define GLD_PC_C_lQualityMovingLights   9   /* 0 (the original's), 1: the luminous actors light what is near (SCT/Specif/SectMov.c), every driver */
#define GLD_PC_C_lQualityBloom          10  /* 0 (the original's), 1: what is drawn above white glows (the tone map's pass) */
#define GLD_PC_C_lNbQualities           11
void __cdecl GLD_PC_vSetQuality(long lQuality, long lValue);
long __cdecl GLD_PC_lGetQuality(long lQuality);
void __cdecl GLD_PC_vSetQualityLimit(long lQuality, long lLimit);
long __cdecl GLD_PC_lGetQualityLimit(long lQuality);
#endif /* RAYMAN2_ADVANCED_SETTINGS */

/* 0x00420360 */
long __cdecl GLD_fn_bInitGLD(void);

void __cdecl GLD_vGetFrontBufferIn24BitsAA(short hGLDDevice,
                                            short hGLDViewport,
                                            unsigned long lWidth,
                                            unsigned long lHeight,
                                            unsigned char *p_lBufferDst);

void __cdecl fn_vChangeViewPortPercent(unsigned long _ulMode,
                                            unsigned long _ulWhat,
                                            unsigned long _ulWidth,
                                            unsigned long _ulHeight,
                                            unsigned long _ulClipTop,
                                            unsigned long _ulClipLeft,
                                            unsigned long _ulClipBottom,
                                            unsigned long _ulClipRight,
                                            int           _iPosX,
                                            int           _iPosY);
