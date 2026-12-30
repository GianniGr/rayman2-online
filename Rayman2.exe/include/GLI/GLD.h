#pragma once

#include "GLD/GLD_Pub.h"

struct GLD_stDevice;
struct GLD_stViewport;

/* 0x004A7208 */
extern unsigned long GLD_RenderingCounter;

/* The flip waits for the vertical blank (1, the original) or not (0: the display runs as fast as
   it can; the logic keeps its fixed step). 2 (GLD_PC_C_lVerticalSyncLowLatency): waits, and a
   driver that can also waits until the frame is shown, so no frames queue up before the screen
   (the others take it as 1). */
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
/* The vertical sync the flip uses: always with the fixed step off. */
long __cdecl GLD_PC_lGetVerticalSyncInEffect(void);
/* The renderer's quality settings (GLI/DevQual.c, docs/PLAN.md "Vulkan renderer" VK3): the
   engine keeps them (ubi.ini, Port Options); a driver reads them (GLD_PC_lGetQuality) and gives
   the most it can do through GLD_PC_vSetQualityLimit. A driver that never gives a limit leaves it 0:
   the setting does nothing with it. */
#define GLD_PC_C_lQualityAnisotropy     0   /* texture filter: 1 (the original's), 2, 4, 8, 16 */
#define GLD_PC_C_lQualityRenderScale    1   /* picture drawn at % of the window: 100 (the original's), 50, 75, 150, 200 */
#define GLD_PC_C_lQualityAntiAliasing   2   /* samples per pixel: 1 (the original's), 2, 4, 8 */
#define GLD_PC_C_lQualityModern         3   /* the modern renderer (GliModern/): 0 the original's, 1 on */
/* the modern renderer's own, each 1 on (default), 0 off */
#define GLD_PC_C_lQualityShadows        4   /* the characters' shadows */
#define GLD_PC_C_lQualityGlows          5   /* the light of what glows */
#define GLD_PC_C_lQualityBloom          6   /* the halo of what is brighter than white */
#define GLD_PC_C_lNbQualities           7
void __cdecl GLD_PC_vSetQuality(long lQuality, long lValue);
long __cdecl GLD_PC_lGetQuality(long lQuality);
void __cdecl GLD_PC_vSetQualityLimit(long lQuality, long lLimit);
long __cdecl GLD_PC_lGetQualityLimit(long lQuality);
void __cdecl GLD_PC_vResetQualityLimits(void);
