/*
 =======================================================================================
  Name        : GAM_advset.h
  Description : "Advanced Settings" page in place of the main menu's website entry
                (RAYMAN2_ADVANCED_SETTINGS, GAM/GAM_advset.c)
 =======================================================================================
 */
#ifndef __GAM_ADVSET_H__
#define __GAM_ADVSET_H__

#ifdef RAYMAN2_ADVANCED_SETTINGS

#include "AI/AI_types.h"

/* The fork's texts: handles in the language range (below FON_C_HandleOffsetForCommonLanguage)
   that no language table reaches (each holds at most 1090) */
#define GAM_C_hFirstAdvancedSettingsText    19000
#define GAM_C_hAdvancedSettingsTitle        19000   /* main menu entry and page title */
#define GAM_C_hAdvancedSettingsDreamcast    19001   /* "Use Dreamcast levels" with its value */
#define GAM_C_hAdvancedSettingsVSync        19002   /* "VSync" with its value (RAYMAN2_HIGH_FRAMERATE) */
#define GAM_C_hAdvancedSettingsFrameLimit   19003   /* "FPS limit" with its value (RAYMAN2_HIGH_FRAMERATE) */
#define GAM_C_hAdvancedSettingsHighFps      19004   /* "High FPS" with its value (RAYMAN2_HIGH_FRAMERATE) */
#define GAM_C_hAdvancedSettingsInterpolation 19005  /* "Interpolation" with its value (RAYMAN2_HIGH_FRAMERATE) */
#define GAM_C_hAdvancedSettingsWidescreen   19006   /* "Widescreen" with its value (RAYMAN2_WIDESCREEN) */
#define GAM_C_hAdvancedSettingsRumble       19007   /* "Rumble" with its value (RAYMAN2_RUMBLE) */
#define GAM_C_hPadButtonsTitle              19008   /* control page entry and page title (USE_SDL) */
#define GAM_C_hFirstPadButton               19009   /* the pad page's actions with their buttons, */
#define GAM_C_lNbPadButtonLines             7       /* bindable actions 0 to 6 (USE_SDL) */
#define GAM_C_hGraphicsTitle                19016   /* Port Options entry and page title: the picture's settings */
#define GAM_C_hGraphicsAnisotropy           19017   /* "Anisotropy" with its value (GLI/DevQual.c) */
#define GAM_C_hGraphicsRenderScale          19018   /* "Render scale" with its value (GLI/DevQual.c) */
#define GAM_C_hGraphicsAntiAliasing         19019   /* "Anti-aliasing" with its value (GLI/DevQual.c) */
#define GAM_C_hGraphicsToneMap              19020   /* "HDR" with its value (GLI/DevQual.c) */
#define GAM_C_hGraphicsPixelLighting        19021   /* "Per-pixel lighting" with its value (GLI/DevQual.c) */
#define GAM_C_hLightingTitle                19022   /* Graphics entry and page title: the lighting's settings */
#define GAM_C_hLightingSceneryLights        19023   /* "Dynamic lighting" with its value (GLI/DevQual.c) */
#define GAM_C_hLightingShadows              19024   /* "Shadows" with its value (GLI/DevQual.c) */
#define GAM_C_hLightingAmbientOcclusion     19025   /* "Ambient occlusion" with its value (GLI/DevQual.c) */
#define GAM_C_hLightingGlobalIllumination   19026   /* "Global illumination" with its value (GLI/DevQual.c) */
#define GAM_C_lNbAdvancedSettingsTexts      27

/* ubi.ini key beside the original's Language, in its section: 0 or 1 */
#define GAM_C_szIniDreamcastLevels          "DreamcastLevels"
#if defined(RAYMAN2_WIDESCREEN)
/* ubi.ini key in the same section: 1 (default) Hor+ view and 4:3 2D at wide modes, 0 not */
#define GAM_C_szIniWidescreen               "Widescreen"
#endif /* RAYMAN2_WIDESCREEN */
#if defined(RAYMAN2_RUMBLE)
/* ubi.ini key in the same section: 1 (default) gamepad rumble, 0 none */
#define GAM_C_szIniRumble                   "Rumble"
#endif /* RAYMAN2_RUMBLE */
#if defined(RAYMAN2_HIGH_FRAMERATE)
/* ubi.ini key in the same section: 1 (default) the flip waits for the vertical blank, 0 not */
#define GAM_C_szIniVSync                    "VSync"
/* ubi.ini key in the same section: frames per second, 0 (default) no limit */
#define GAM_C_szIniFrameLimit               "FrameLimit"
/* ubi.ini key in the same section: 1 (default) the fixed 60 Hz step, 0 the original's timing */
#define GAM_C_szIniHighFrameRate            "HighFrameRate"
/* ubi.ini key in the same section: 1 (default) draws between two steps blended, 0 not */
#define GAM_C_szIniInterpolation            "Interpolation"
#endif /* RAYMAN2_HIGH_FRAMERATE */
/* ubi.ini key in the same section: the texture filter's anisotropy, 1 (default, the
   original's), 2, 4, 8 or 16; the bound driver clamps it to what the device can (GLI/DevQual.c) */
#define GAM_C_szIniAnisotropy               "Anisotropy"
#define GAM_C_szIniRenderScale              "RenderScale"
#define GAM_C_szIniAntiAliasing             "AntiAliasing"
#define GAM_C_szIniToneMap                  "HDR"
#define GAM_C_szIniPixelLighting            "PixelLighting"
/* ubi.ini key in the same section: 1 ray-traced shadows of the per-pixel lights, 0 (default)
   none (docs/PLAN.md "VKL" L3); the Lighting page's "Shadows" */
#define GAM_C_szIniShadows                  "Shadows"
/* ubi.ini key in the same section: 1 the per-pixel lit colour darkened by ray-traced
   occlusion, 0 (default) none (docs/PLAN.md "VKL" L4); the Lighting page's "Ambient occlusion" */
#define GAM_C_szIniAmbientOcclusion         "AmbientOcclusion"
/* ubi.ini key in the same section: 1 the per-pixel lit colour plus one bounce of light off the
   surfaces nearby, ray traced; 0 (default) none (docs/PLAN.md "VKL" L4); the Lighting page's
   "Global illumination" */
#define GAM_C_szIniGlobalIllumination       "GlobalIllumination"
/* ubi.ini key in the same section: 1 the scenery lit by its sector's lights in place of its
   RLI, 0 (default) the RLI (docs/PLAN.md "VKL" L1); the Lighting page's "Dynamic lighting" */
#define GAM_C_szIniSceneryLights            "SceneryLights"
/* ubi.ini key in the same section: 1 the luminous actors (lums, fires) light what is near them,
   0 (default) not (docs/PLAN.md "Lights" L1); no menu entry yet */
#define GAM_C_szIniMovingLights             "MovingLights"
/* ubi.ini key in the same section: 1 what is drawn above white (lums, beams, magic) glows, with
   the tone map; 0 (default) not (docs/PLAN.md "Lights" G1); no menu entry yet */
#define GAM_C_szIniBloom                    "Bloom"

/* The text of a fork handle in the current language (FON_fn_szGetTextPointerForHandle) */
extern char *GAM_fn_szGetAdvancedSettingsText(long hText);

/* Procedure 0x171 (the website entry's procedure): the page's on/off action; any other
   string as the original (Windows: opened by the shell; other targets: nothing) */
extern AI_tdstNodeInterpret *__cdecl fn_p_stAdvancedSettingsProcedure(
    HIE_tdstSuperObject *p_SuperObjPerso, AI_tdstNodeInterpret *p_stTree);

/* End of a level load: in the Menu level, the website entry becomes the page's entry */
extern void GAM_fn_vAdvancedSettingsAfterLoad(void);

#endif /* RAYMAN2_ADVANCED_SETTINGS */

#endif /* __GAM_ADVSET_H__ */
