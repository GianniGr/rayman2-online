/*
 =======================================================================================
  Name        : GAM_advset.h
  Description : "Advanced Settings" page in place of the main menu's website entry
                (GAM/GAM_advset.c)
 =======================================================================================
 */
#ifndef __GAM_ADVSET_H__
#define __GAM_ADVSET_H__

#include "AI.h"

/* The fork's texts: handles in the language range (below FON_C_HandleOffsetForCommonLanguage)
   that no language table reaches (each holds at most 1090) */
#define GAM_C_hFirstAdvancedSettingsText    19000
#define GAM_C_hAdvancedSettingsTitle        19000   /* main menu entry and page title */
#define GAM_C_hAdvancedSettingsDreamcast    19001   /* "Use Dreamcast levels" with its value */
#define GAM_C_hAdvancedSettingsVSync        19002   /* "VSync" with its value */
#define GAM_C_hAdvancedSettingsFrameLimit   19003   /* "FPS limit" with its value */
#define GAM_C_hAdvancedSettingsHighFps      19004   /* "High FPS" with its value */
#define GAM_C_hAdvancedSettingsInterpolation 19005  /* "Interpolation" with its value */
#define GAM_C_hAdvancedSettingsWidescreen   19006   /* "Widescreen" with its value */
#define GAM_C_hAdvancedSettingsRumble       19007   /* "Rumble" with its value */
#define GAM_C_hPadButtonsTitle              19008   /* control page entry and page title */
#define GAM_C_hFirstPadButton               19009   /* the pad page's actions with their buttons, */
#define GAM_C_lNbPadButtonLines             7       /* bindable actions 0 to 6 */
#define GAM_C_hGraphicsTitle                19016   /* Port Options entry and page title: the picture's settings */
#define GAM_C_hGraphicsAnisotropy           19017   /* "Anisotropy" with its value (GLI/DevQual.c) */
#define GAM_C_hGraphicsRenderScale          19018   /* "Render scale" with its value (GLI/DevQual.c) */
#define GAM_C_hGraphicsAntiAliasing         19019   /* "Anti-aliasing" with its value (GLI/DevQual.c) */
#define GAM_C_hGraphicsModern               19020   /* "Modern graphics" with its value (GliModern/) */
#define GAM_C_hModernTitle                  19021   /* Port Options entry and page title: the modern renderer's settings */
#define GAM_C_hModernQuality                19022   /* "Quality" with its value: several settings at once */
#define GAM_C_hModernShadows                19023   /* "Shadows" with its value */
#define GAM_C_hModernGlows                  19024   /* "Glow light" with its value */
#define GAM_C_hModernBloom                  19025   /* "Bloom" with its value */
/* 19026, 19028 to 19030: free */
#define GAM_C_hDisplayTitle                 19027   /* Port Options entry and page title: the frames and the view */
#define GAM_C_hGraphicsRenderer             19031   /* "Renderer" with its value (GLI/Specif/GLI_Drivers.h) */
#define GAM_C_lNbAdvancedSettingsTexts      32

/* ubi.ini key beside the original's Language, in its section: 0 or 1 */
#define GAM_C_szIniDreamcastLevels          "DreamcastLevels"
/* ubi.ini key in the same section: 1 (default) Hor+ view and 4:3 2D at wide modes, 0 not */
#define GAM_C_szIniWidescreen               "Widescreen"
/* ubi.ini key in the same section: 1 (default) gamepad rumble, 0 none */
#define GAM_C_szIniRumble                   "Rumble"
/* ubi.ini key in the same section: 1 (default) the flip waits for the vertical blank, 0 not */
#define GAM_C_szIniVSync                    "VSync"
/* ubi.ini key in the same section: frames per second, 0 (default) no limit */
#define GAM_C_szIniFrameLimit               "FrameLimit"
/* ubi.ini key in the same section: 1 (default) the fixed 60 Hz step, 0 the original's timing */
#define GAM_C_szIniHighFrameRate            "HighFrameRate"
/* ubi.ini key in the same section: 1 (default) draws between two steps blended, 0 not */
#define GAM_C_szIniInterpolation            "Interpolation"
/* ubi.ini key in the same section: the texture filter's anisotropy, 1 (default, the
   original's), 2, 4, 8 or 16; the bound driver clamps it to what the device can (GLI/DevQual.c) */
#define GAM_C_szIniAnisotropy               "Anisotropy"
#define GAM_C_szIniRenderScale              "RenderScale"
#define GAM_C_szIniAntiAliasing             "AntiAliasing"
/* ubi.ini key in the same section: 1 the modern renderer (64-bit, Vulkan), 0 (default) the original's */
#define GAM_C_szIniModern                   "ModernGraphics"
/* ubi.ini keys in the same section: the modern renderer's effects, 1 (default) on, 0 off */
#define GAM_C_szIniModernShadows            "ModernShadows"
#define GAM_C_szIniModernGlows              "ModernGlows"
#define GAM_C_szIniModernBloom              "ModernBloom"

/* The text of a fork handle in the current language (FON_fn_szGetTextPointerForHandle) */
extern char *GAM_fn_szGetAdvancedSettingsText(long hText);

/* Procedure 0x171 (the website entry's procedure): the page's on/off action; any other
   string as the original (Windows: opened by the shell; other targets: nothing) */
extern tdstNodeInterpret *__cdecl fn_p_stAdvancedSettingsProcedure(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree);

/* End of a level load: in the Menu level, the website entry becomes the page's entry */
extern void GAM_fn_vAdvancedSettingsAfterLoad(void);

/* Start of a level's end, its memory still there: the menu models get their own scripts back */
extern void GAM_fn_vAdvancedSettingsBeforeUnload(void);

#endif /* __GAM_ADVSET_H__ */
