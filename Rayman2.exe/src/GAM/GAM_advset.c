/*
 =======================================================================================
  Name        : GAM_advset.c
  Description : "Port Options" page (the fork's settings; first named "Advanced Settings")
                in place of the main menu's website entry
                (RAYMAN2_ADVANCED_SETTINGS, docs/PLAN.md "Advanced settings and Dreamcast
                levels")

  The front end is the Menu level's menu actor: its behaviours fill the page arrays of its
  design variables (texts, positions, entry states, number of entries, selected entry),
  draw them and change to the page's behaviour; one reflex moves the cursor over any page.
  Its main menu's entry 4 (text 0x16A) calls procedure 0x171 with the game's web address.
  After the Menu level is loaded, its trees are changed here, never the data on disk:
  - text 0x16A becomes the fork's "Advanced Settings" text;
  - the call of procedure 0x171 with the web address becomes a copy of the control page's
    setup (title + one entry, the page model with that shape), with the fork's texts, the
    entry inactive (state 1, as the original's empty LOAD entry) when DCDATA/ is missing,
    and the page behaviour built here;
  - the page behaviour: the options page's back rules (to the main menu, the cursor put
    back on entry 4) and a confirm rule that calls procedure 0x171 with the page's action
    string, then draws the page again.
  The page's entries are a table (gs_a_stEntries), one row per feature the defines keep: the
  setup's entry 1 statements repeated for the others, their lines spread over the room the
  original's pages use, and the confirm rule chooses the action by the selected entry, as the
  options page's own confirm rule chooses its page ("If dsgvar = n Then"). An entry whose
  parent setting is off is inactive (state 1): the copied setups' state constants are
  written again after each action (fn_vWriteEntryStates), before the setup draws the page.
  The Menu level has two models of the menu actor whose design variables are numbered
  differently: the selected entry is read from the setup's choice in the options page's
  confirm rule ("If dsgvar = 2 Then"), the entry states from the setup (the array whose line 0
  is the title).
  Trees are copied, never moved: depth alone delimits a node's arguments
  (fn_p_stSkipThisArgument). Without the expected nodes nothing is changed and the entry
  stays the website.
 =======================================================================================
 */
#ifdef RAYMAN2_ADVANCED_SETTINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AI/AI_types.h"
#include "AI/AI_Struc.h"
#include "AI/EnumType.h"
#include "AI/EnumKey.h"
#include "AI/StrIntel.h"
#include "GAM/GAM_types.h"
#include "GAM/GAM_advset.h"
#include "GLI/Init_Gli_helpers.h"
#if defined(RAYMAN2_HIGH_FRAMERATE)
#include "GLI/GLD.h"
#include "GLI/GLI_hwdrv.h"
#include "HIE/HIE_types.h"
#endif /* RAYMAN2_HIGH_FRAMERATE */
#if defined(RAYMAN2_WIDESCREEN)
#include "GLI/GLI_ratio.h"
#include "GAM/Basic.h"
#endif /* RAYMAN2_WIDESCREEN */
#if defined(RAYMAN2_RUMBLE)
#include "GAM/Specif/Rumble.h"
#endif /* RAYMAN2_RUMBLE */
#include "SHW/ShwLevel.h"
#if defined(USE_SDL)
#include "IPT/Specif/sdl_ipt.h"
#endif /* USE_SDL */
#ifdef RAYMAN2_REGRESS
#include "app/regress.h"
#endif /* RAYMAN2_REGRESS */

/* ubi.ini section of the original's Language key */
#define C_szIniSection          "RAYMAN2"
/* the Dreamcast data folder in the game folder, as on the disc */
#define C_szDreamcastFix        "DCDATA/FIX.DAT"
/* the page's action, the string parameter of procedure 0x171 in the page's confirm rule */
#define C_szActionDreamcast     "R2:AdvancedSettings:DreamcastLevels"
#if defined(RAYMAN2_WIDESCREEN)
#define C_szActionWidescreen    "R2:AdvancedSettings:Widescreen"
#endif /* RAYMAN2_WIDESCREEN */
#if defined(RAYMAN2_RUMBLE)
#define C_szActionRumble        "R2:AdvancedSettings:Rumble"
#endif /* RAYMAN2_RUMBLE */
#if defined(RAYMAN2_HIGH_FRAMERATE)
#define C_szActionVSync         "R2:AdvancedSettings:VSync"
#define C_szActionFrameLimit    "R2:AdvancedSettings:FrameLimit"
#define C_szActionHighFps       "R2:AdvancedSettings:HighFps"
#define C_szActionInterpolation "R2:AdvancedSettings:Interpolation"
#endif /* RAYMAN2_HIGH_FRAMERATE */
#define C_szActionGraphics      "R2:AdvancedSettings:Graphics"
#define C_szActionLighting      "R2:AdvancedSettings:Lighting"
#define C_szActionAnisotropy    "R2:AdvancedSettings:Anisotropy"
#define C_szActionRenderScale   "R2:AdvancedSettings:RenderScale"
#define C_szActionAntiAliasing  "R2:AdvancedSettings:AntiAliasing"
#define C_szActionToneMap       "R2:AdvancedSettings:HDR"
#define C_szActionPixelLighting "R2:AdvancedSettings:PixelLighting"
#define C_szActionSceneryLights "R2:AdvancedSettings:SceneryLights"
#define C_szActionShadows       "R2:AdvancedSettings:Shadows"
#define C_szActionAmbientOcclusion "R2:AdvancedSettings:AmbientOcclusion"
#define C_szActionGlobalIllumination "R2:AdvancedSettings:GlobalIllumination"

/* the Menu level's data (measured, PLAN "Advanced settings and Dreamcast levels") */
#define C_ulProcShellExecute    0x171   /* procedure: open a file with the shell */
#define C_ulOperatorAffect      0x0B    /* operator := */
#define C_hTextWebsite          0x16A   /* main menu entry 4 */
#define C_hTextControl          0x175   /* control page title */
#define C_hTextCalibration      0x176   /* control page entry */
#define C_hTextCalibrationHelp  0x177   /* calibration screen's text */
#define C_lEntryOptions         3       /* main menu entry the options page returns to */
#define C_lEntryWebsite         4       /* main menu entry of the website */
#define C_lStateInactive        1       /* entry states: 1 inactive, 2 normal, 4 title */
#define C_lStateTitle           4
#define C_lStateNormal          2

/* the entries' lines (measured, PLAN "Port Options entries"): the title on 150; up to three
   entries from 350 every 150 (the sound page's spacing); more every 100 (the video page's)
   ending at most on 850 (its last line), starting at least on 250 (the save page's first) */
#define C_lEntry1Line           350
#define C_lEntryLineStep        150
#define C_lEntryLineStepDense   100
#define C_lEntryFirstLine       250
#define C_lEntryLastLine        850
#define C_lMaxEntries           (1 + (C_lEntryLastLine - C_lEntryFirstLine) / C_lEntryLineStepDense)

#define C_lMaxPatchedTrees      8
#define C_lMaxPageRules         8
#define C_lMaxCameraRules       16      /* the camera target's behaviour, the page's rule included */

/*----------------------------------------------------------------------------------------*/
/* Texts: drafts, to be checked by a speaker of each language. Index: the language number
   of the fix (0 English, 1 French, 2 Spanish, 3 Italian, 4 German). Accented letters as the
   game's texts write them: lower case (code page 1252), also inside capitals. */
static char *const gs_a_szTitle[] =
{
    "/C:PORT OPTIONS",
    "/C:OPTIONS DU PORTAGE",
    "/C:OPCIONES DEL PORT",
    "/C:OPZIONI DEL PORT",
    "/C:PORT-OPTIONEN"
};
static char *const gs_a_szDreamcastOn[] =
{
    "/C:DREAMCAST LEVELS - ON",
    "/C:NIVEAUX DREAMCAST - OUI",
    "/C:NIVELES DE DREAMCAST - S\xED",
    "/C:LIVELLI DREAMCAST - S\xEC",
    "/C:DREAMCAST-LEVELS - AN"
};
static char *const gs_a_szDreamcastOff[] =
{
    "/C:DREAMCAST LEVELS - OFF",
    "/C:NIVEAUX DREAMCAST - NON",
    "/C:NIVELES DE DREAMCAST - NO",
    "/C:LIVELLI DREAMCAST - NO",
    "/C:DREAMCAST-LEVELS - AUS"
};
#define C_lNbLanguages  ((long)(sizeof(gs_a_szTitle) / sizeof(gs_a_szTitle[0])))

static ACP_tdxBool gs_bDreamcastLevels;

/* the menu model's design variables (fn_bReadPageLayout) */
static unsigned long gs_ulDsgSelected;      /* selected entry */
static unsigned long gs_ulDsgEntryState;    /* entry states */
static unsigned long gs_ulDsgNbLines;       /* number of lines, the title included */
static unsigned long gs_a_ulDsgLine[2];     /* the lines of the entries and of the cursor */
static long gs_lNbDsgLine;
static unsigned long gs_ulDsgLastLine;      /* the cursor's last line (first model only) */
static ACP_tdxBool gs_bDsgLastLine;

static char gs_szActionDreamcast[] = C_szActionDreamcast;
#if defined(RAYMAN2_WIDESCREEN)
static char gs_szActionWidescreen[] = C_szActionWidescreen;
static char *const gs_a_szWidescreenOn[] =
{
    "/C:WIDESCREEN - ON",
    "/C:\xE9" "CRAN LARGE - OUI",
    "/C:PANTALLA ANCHA - S\xED",
    "/C:WIDESCREEN - S\xEC",
    "/C:BREITBILD - AN"
};
static char *const gs_a_szWidescreenOff[] =
{
    "/C:WIDESCREEN - OFF",
    "/C:\xE9" "CRAN LARGE - NON",
    "/C:PANTALLA ANCHA - NO",
    "/C:WIDESCREEN - NO",
    "/C:BREITBILD - AUS"
};
#endif /* RAYMAN2_WIDESCREEN */
#if defined(RAYMAN2_RUMBLE)
static char gs_szActionRumble[] = C_szActionRumble;
static char *const gs_a_szRumbleOn[] =
{
    "/C:RUMBLE - ON",
    "/C:VIBRATIONS - OUI",
    "/C:VIBRACI\xF3N - S\xED",
    "/C:VIBRAZIONE - S\xEC",
    "/C:VIBRATION - AN"
};
static char *const gs_a_szRumbleOff[] =
{
    "/C:RUMBLE - OFF",
    "/C:VIBRATIONS - NON",
    "/C:VIBRACI\xF3N - NO",
    "/C:VIBRAZIONE - NO",
    "/C:VIBRATION - AUS"
};
#endif /* RAYMAN2_RUMBLE */
/* the Graphics page: its entry on the Port Options page and its title, the renderer's quality
   settings (GLI/DevQual.c) */
static char gs_szActionGraphics[] = C_szActionGraphics;
static char *const gs_a_szGraphicsTitle[] =
{
    "/C:GRAPHICS",
    "/C:GRAPHISMES",
    "/C:GR\xE1" "FICOS",
    "/C:GRAFICA",
    "/C:GRAFIK"
};
static char gs_szActionAnisotropy[] = C_szActionAnisotropy;
static char *const gs_a_szAnisotropy[] =
{
    "/C:ANISOTROPY - %s",
    "/C:ANISOTROPIE - %s",
    "/C:ANISOTROP\xED" "A - %s",
    "/C:ANISOTROPIA - %s",
    "/C:ANISOTROPIE - %s"
};
static char *const gs_a_szFactorOff[] =
{
    "OFF",
    "NON",
    "NO",
    "NO",
    "AUS"
};
static char gs_szAnisotropyText[64];
static char gs_szActionRenderScale[] = C_szActionRenderScale;
static char *const gs_a_szRenderScale[] =
{
    "/C:RENDER SCALE - %s",
    "/C:ECHELLE DE RENDU - %s",
    "/C:ESCALA DE RENDERIZADO - %s",
    "/C:SCALA DI RENDERING - %s",
    "/C:RENDERSKALIERUNG - %s"
};
static char gs_szRenderScaleText[64];
static char gs_szActionAntiAliasing[] = C_szActionAntiAliasing;
static char *const gs_a_szAntiAliasing[] =
{
    "/C:ANTI-ALIASING - %s",
    "/C:ANTICRENELAGE - %s",
    "/C:ANTIALIASING - %s",
    "/C:ANTIALIASING - %s",
    "/C:KANTENGLAETTUNG - %s"
};
static char gs_szAntiAliasingText[64];
static char gs_szActionToneMap[] = C_szActionToneMap;
static char *const gs_a_szToneMap[] =
{
    "/C:HDR - %s",
    "/C:HDR - %s",
    "/C:HDR - %s",
    "/C:HDR - %s",
    "/C:HDR - %s"
};
static char *const gs_a_szSettingOn[] =
{
    "ON",
    "OUI",
    "S\xED",
    "S\xEC",
    "AN"
};
static char gs_szToneMapText[64];
static char gs_szActionPixelLighting[] = C_szActionPixelLighting;
static char *const gs_a_szPixelLighting[] =
{
    "/C:PER-PIXEL LIGHTING - %s",
    "/C:ECLAIRAGE PAR PIXEL - %s",
    "/C:ILUMINACION POR PIXEL - %s",
    "/C:ILLUMINAZIONE PER PIXEL - %s",
    "/C:PIXELBELEUCHTUNG - %s"
};
static char gs_szPixelLightingText[64];
static char gs_szActionSceneryLights[] = C_szActionSceneryLights;
static char *const gs_a_szSceneryLights[] =
{
    "/C:DYNAMIC LIGHTING - %s",
    "/C:ECLAIRAGE DYNAMIQUE - %s",
    "/C:ILUMINACION DINAMICA - %s",
    "/C:ILLUMINAZIONE DINAMICA - %s",
    "/C:DYNAMISCHE BELEUCHTUNG - %s"
};
static char gs_szSceneryLightsText[64];
static char gs_szActionShadows[] = C_szActionShadows;
static char gs_szActionAmbientOcclusion[] = C_szActionAmbientOcclusion;
static char gs_szActionGlobalIllumination[] = C_szActionGlobalIllumination;
/* the Lighting page's ray-traced settings: on only where the bound driver casts the rays
   (per-pixel lighting on, ray queries); each a quality on and off, kept in ubi.ini */
typedef struct tdstRayTracedSetting_
{
    long            hText;
    char            *szAction;
    long            lQuality;
    char            *szIniKey;
    char            *a_szText[5];   /* per language, with the value */
    char            szText[64];
} tdstRayTracedSetting;
static tdstRayTracedSetting gs_a_stRayTraced[] =
{
    { GAM_C_hLightingShadows, gs_szActionShadows, GLD_PC_C_lQualityShadows, GAM_C_szIniShadows,
      { "/C:SHADOWS - %s", "/C:OMBRES - %s", "/C:SOMBRAS - %s", "/C:OMBRE - %s", "/C:SCHATTEN - %s" } },
    { GAM_C_hLightingAmbientOcclusion, gs_szActionAmbientOcclusion, GLD_PC_C_lQualityAmbientOcclusion,
      GAM_C_szIniAmbientOcclusion,
      { "/C:AMBIENT OCCLUSION - %s", "/C:OCCLUSION AMBIANTE - %s", "/C:OCLUSION AMBIENTAL - %s",
        "/C:OCCLUSIONE AMBIENTALE - %s", "/C:UMGEBUNGSVERDECKUNG - %s" } },
    { GAM_C_hLightingGlobalIllumination, gs_szActionGlobalIllumination, GLD_PC_C_lQualityGlobalIllumination,
      GAM_C_szIniGlobalIllumination,
      { "/C:GLOBAL ILLUMINATION - %s", "/C:ILLUMINATION GLOBALE - %s", "/C:ILUMINACION GLOBAL - %s",
        "/C:ILLUMINAZIONE GLOBALE - %s", "/C:GLOBALE BELEUCHTUNG - %s" } }
};
#define C_lNbRayTraced  ((long)(sizeof(gs_a_stRayTraced) / sizeof(gs_a_stRayTraced[0])))
/* the Lighting page: its entry on the Graphics page and its title, the lighting's settings */
static char gs_szActionLighting[] = C_szActionLighting;
static char *const gs_a_szLightingTitle[] =
{
    "/C:LIGHTING",
    "/C:ECLAIRAGE",
    "/C:ILUMINACION",
    "/C:ILLUMINAZIONE",
    "/C:BELEUCHTUNG"
};
#if defined(RAYMAN2_HIGH_FRAMERATE)
static char gs_szActionHighFps[] = C_szActionHighFps;
static char *const gs_a_szHighFpsOn[] =
{
    "/C:HIGH FPS - ON",
    "/C:FPS \xE9LEV\xE9S - OUI",
    "/C:FPS ALTOS - S\xED",
    "/C:FPS ALTI - S\xEC",
    "/C:HOHE FPS - AN"
};
static char *const gs_a_szHighFpsOff[] =
{
    "/C:HIGH FPS - OFF",
    "/C:FPS \xE9LEV\xE9S - NON",
    "/C:FPS ALTOS - NO",
    "/C:FPS ALTI - NO",
    "/C:HOHE FPS - AUS"
};
static char gs_szActionInterpolation[] = C_szActionInterpolation;
static char *const gs_a_szInterpolationOn[] =
{
    "/C:INTERPOLATION - ON",
    "/C:INTERPOLATION - OUI",
    "/C:INTERPOLACI\xF3N - S\xED",
    "/C:INTERPOLAZIONE - S\xEC",
    "/C:INTERPOLATION - AN"
};
static char *const gs_a_szInterpolationOff[] =
{
    "/C:INTERPOLATION - OFF",
    "/C:INTERPOLATION - NON",
    "/C:INTERPOLACI\xF3N - NO",
    "/C:INTERPOLAZIONE - NO",
    "/C:INTERPOLATION - AUS"
};
static char gs_szActionVSync[] = C_szActionVSync;
static char *const gs_a_szVSyncOn[] =
{
    "/C:VSYNC - ON",
    "/C:VSYNC - OUI",
    "/C:VSYNC - S\xED",
    "/C:VSYNC - S\xEC",
    "/C:VSYNC - AN"
};
static char *const gs_a_szVSyncOff[] =
{
    "/C:VSYNC - OFF",
    "/C:VSYNC - NON",
    "/C:VSYNC - NO",
    "/C:VSYNC - NO",
    "/C:VSYNC - AUS"
};
static char *const gs_a_szVSyncLowLatency[] =
{
    "/C:VSYNC - LOW LATENCY",
    "/C:VSYNC - FAIBLE LATENCE",
    "/C:VSYNC - BAJA LATENCIA",
    "/C:VSYNC - BASSA LATENZA",
    "/C:VSYNC - NIEDRIGE LATENZ"
};
static char gs_szActionFrameLimit[] = C_szActionFrameLimit;
static char *const gs_a_szFrameLimit[] =
{
    "/C:FPS LIMIT - %s",
    "/C:LIMITE FPS - %s",
    "/C:L\xEDMITE FPS - %s",
    "/C:LIMITE FPS - %s",
    "/C:FPS-LIMIT - %s"
};
static char *const gs_a_szUnlimited[] =
{
    "UNLIMITED",
    "ILLIMIT\xE9",
    "SIN L\xEDMITE",
    "ILLIMITATO",
    "UNBEGRENZT"
};
/* the entry's values in turn, 0: no limit */
static const long gs_a_lFrameLimits[] = { 0, 30, 60, 90, 120, 144 };
#define C_lNbFrameLimits ((long)(sizeof(gs_a_lFrameLimits) / sizeof(gs_a_lFrameLimits[0])))
static char gs_szFrameLimitText[64];
#endif /* RAYMAN2_HIGH_FRAMERATE */
#if defined(USE_SDL)
static char *const gs_a_szPadButtonsTitle[] =
{
    "/C:GAMEPAD BUTTONS",
    "/C:BOUTONS DE LA MANETTE",
    "/C:BOTONES DEL MANDO",
    "/C:PULSANTI DEL GAMEPAD",
    "/C:GAMEPAD-TASTEN"
};
/* the pad page's lines: the bindable actions 0 to 6 of IPT/Specif/sdl_ipt.c, their button */
static char *const gs_a_a_szPadAction[GAM_C_lNbPadButtonLines][5] =
{
    { "/C:JUMP - %s", "/C:SAUT - %s", "/C:SALTO - %s", "/C:SALTO - %s", "/C:SPRINGEN - %s" },
    { "/C:SHOOT - %s", "/C:TIR - %s", "/C:DISPARO - %s", "/C:SPARO - %s", "/C:SCHIESSEN - %s" },
    { "/C:LOOK - %s", "/C:REGARDER - %s", "/C:MIRAR - %s", "/C:GUARDA - %s", "/C:UMSEHEN - %s" },
    { "/C:CAMERA LEFT - %s", "/C:CAM\xE9RA GAUCHE - %s", "/C:C\xE1MARA IZQUIERDA - %s",
      "/C:TELECAMERA SINISTRA - %s", "/C:KAMERA LINKS - %s" },
    { "/C:CAMERA RIGHT - %s", "/C:CAM\xE9RA DROITE - %s", "/C:C\xE1MARA DERECHA - %s",
      "/C:TELECAMERA DESTRA - %s", "/C:KAMERA RECHTS - %s" },
    { "/C:STRAFE - %s", "/C:PAS DE C\xF4T\xE9 - %s", "/C:PASO LATERAL - %s", "/C:PASSO LATERALE - %s",
      "/C:SEITW\xE4RTS - %s" },
    { "/C:MENU - %s", "/C:MENU - %s", "/C:MEN\xFA - %s", "/C:MEN\xF9 - %s", "/C:MEN\xFC - %s" }
};
/* a line while it waits for its button */
static char *const gs_a_szPressButton[] =
{
    "/C:PRESS A BUTTON",
    "/C:APPUYEZ SUR UN BOUTON",
    "/C:PULSA UN BOT\xF3N",
    "/C:PREMI UN PULSANTE",
    "/C:TASTE DR\xFC" "CKEN"
};
/* one text per line: the menu may ask for every line's text before it draws them */
static char gs_a_szPadButtonText[GAM_C_lNbPadButtonLines][64];
/* the page's actions (procedure 0x171): the prefix, then the line, which waits for a button */
#define C_szActionPadButton     "R2:PadButtons:"
static char gs_a_szActionPadButton[GAM_C_lNbPadButtonLines][16] =
{
    C_szActionPadButton "0", C_szActionPadButton "1", C_szActionPadButton "2", C_szActionPadButton "3",
    C_szActionPadButton "4", C_szActionPadButton "5", C_szActionPadButton "6"
};
/* the page's rule without condition (each frame): drawn again when a wait is over */
#define C_szActionPadRefresh    "R2:PadRefresh"
static long gs_lPadBindWaitSeen = -1;
#endif /* USE_SDL */

typedef struct tdstPage_ tdstPage;

/* An entry of the page: its text (with its value), its action (the string of procedure 0x171),
   the test of its parent setting (NULL: always active) and the page it opens (NULL: none; the
   page stays) */
typedef struct tdstPageEntry_
{
    long hText;
    char *szAction;
    ACP_tdxBool (*p_fn_bActive)(void);
    tdstPage *p_stSubPage;
} tdstPageEntry;

/* A page made from the control page's setup: its entries, its title (in place of the
   control page's), whether it has its own behaviour (else the setup keeps the control
   page's), that behaviour and the camera target's rules with the page's one added */
struct tdstPage_
{
    const tdstPageEntry *a_stEntries;
    long                 lNbEntries;
    long                 hTitle;
    ACP_tdxBool          bOwnBehaviour;
    AI_tdstComport       stComport;
    AI_tdstTreeInterpret a_stRules[C_lMaxPageRules];
    AI_tdstTreeInterpret a_stCameraRules[C_lMaxCameraRules];
};

static ACP_tdxBool fn_bDreamcastDataPresent(void);
static ACP_tdxBool fn_bAnisotropy(void);
static ACP_tdxBool fn_bAntiAliasing(void);
static ACP_tdxBool fn_bToneMap(void);
static ACP_tdxBool fn_bPixelLighting(void);
static ACP_tdxBool fn_bShadows(void);
static ACP_tdxBool fn_bAmbientOcclusion(void);
static ACP_tdxBool fn_bGlobalIllumination(void);
static ACP_tdxBool fn_bRayTraced(long lQuality);
static long fn_lFactorInEffect(long lQuality);
static ACP_tdxBool fn_bRenderScale(void);
static long fn_lRenderScaleInEffect(void);
#if defined(RAYMAN2_HIGH_FRAMERATE)
static ACP_tdxBool fn_bHighFrameRate(void);
#endif /* RAYMAN2_HIGH_FRAMERATE */

/* The Lighting page (docs/PLAN.md "Vulkan renderer" V4d, VKL), opened from the Graphics
   page: the scenery lit by its lights (every driver), the hardware branch's lighting and its
   ray-traced shadows (inactive while the bound driver cannot draw them) */
static const tdstPageEntry gs_a_stLightingEntries[] =
{
    { GAM_C_hLightingSceneryLights, gs_szActionSceneryLights, NULL, NULL },
    { GAM_C_hGraphicsPixelLighting, gs_szActionPixelLighting, fn_bPixelLighting, NULL },
    { GAM_C_hLightingShadows, gs_szActionShadows, fn_bShadows, NULL },
    { GAM_C_hLightingAmbientOcclusion, gs_szActionAmbientOcclusion, fn_bAmbientOcclusion, NULL },
    { GAM_C_hLightingGlobalIllumination, gs_szActionGlobalIllumination, fn_bGlobalIllumination, NULL }
};
#define C_lNbLightingEntries    ((long)(sizeof(gs_a_stLightingEntries) / sizeof(gs_a_stLightingEntries[0])))
static tdstPage gs_stLighting = { gs_a_stLightingEntries, C_lNbLightingEntries, GAM_C_hLightingTitle, TRUE };

/* The Graphics page (docs/PLAN.md "Vulkan renderer" VK3), opened from the Port Options page:
   the picture's settings; the renderer's own inactive while the bound driver cannot do them */
static const tdstPageEntry gs_a_stGraphicsEntries[] =
{
#if defined(RAYMAN2_WIDESCREEN)
    { GAM_C_hAdvancedSettingsWidescreen, gs_szActionWidescreen, NULL, NULL },
#endif /* RAYMAN2_WIDESCREEN */
    { GAM_C_hGraphicsAnisotropy, gs_szActionAnisotropy, fn_bAnisotropy, NULL },
    { GAM_C_hGraphicsRenderScale, gs_szActionRenderScale, fn_bRenderScale, NULL },
    { GAM_C_hGraphicsAntiAliasing, gs_szActionAntiAliasing, fn_bAntiAliasing, NULL },
    { GAM_C_hGraphicsToneMap, gs_szActionToneMap, fn_bToneMap, NULL },
    { GAM_C_hLightingTitle, gs_szActionLighting, NULL, &gs_stLighting }
};
#define C_lNbGraphicsEntries    ((long)(sizeof(gs_a_stGraphicsEntries) / sizeof(gs_a_stGraphicsEntries[0])))
static tdstPage gs_stGraphics = { gs_a_stGraphicsEntries, C_lNbGraphicsEntries, GAM_C_hGraphicsTitle, TRUE };

/* Children right after their parent; the Dreamcast levels last (inactive without DCDATA/) */
static const tdstPageEntry gs_a_stEntries[] =
{
#if defined(RAYMAN2_HIGH_FRAMERATE)
    { GAM_C_hAdvancedSettingsHighFps, gs_szActionHighFps, NULL },
    { GAM_C_hAdvancedSettingsVSync, gs_szActionVSync, fn_bHighFrameRate },
    { GAM_C_hAdvancedSettingsFrameLimit, gs_szActionFrameLimit, fn_bHighFrameRate },
    { GAM_C_hAdvancedSettingsInterpolation, gs_szActionInterpolation, fn_bHighFrameRate },
#endif /* RAYMAN2_HIGH_FRAMERATE */
    { GAM_C_hGraphicsTitle, gs_szActionGraphics, NULL, &gs_stGraphics },
#if defined(RAYMAN2_RUMBLE)
    { GAM_C_hAdvancedSettingsRumble, gs_szActionRumble, NULL },
#endif /* RAYMAN2_RUMBLE */
    { GAM_C_hAdvancedSettingsDreamcast, gs_szActionDreamcast, fn_bDreamcastDataPresent }
};
#define C_lNbEntries    ((long)(sizeof(gs_a_stEntries) / sizeof(gs_a_stEntries[0])))

static tdstPage gs_stPortOptions = { gs_a_stEntries, C_lNbEntries, GAM_C_hAdvancedSettingsTitle, TRUE };

#if defined(USE_SDL)
/* The control page itself: Calibration, then the pad page's entry */
static const tdstPageEntry gs_a_stControlEntries[] =
{
    { C_hTextCalibration, NULL, NULL },
    { GAM_C_hPadButtonsTitle, NULL, NULL }
};
static tdstPage gs_stControl = { gs_a_stControlEntries, 2, C_hTextControl, FALSE };

/* The pad page: one line per bindable action shown (the J key's action: ubi.ini only) */
static const tdstPageEntry gs_a_stPadEntries[GAM_C_lNbPadButtonLines] =
{
    { GAM_C_hFirstPadButton + 0, gs_a_szActionPadButton[0], NULL },
    { GAM_C_hFirstPadButton + 1, gs_a_szActionPadButton[1], NULL },
    { GAM_C_hFirstPadButton + 2, gs_a_szActionPadButton[2], NULL },
    { GAM_C_hFirstPadButton + 3, gs_a_szActionPadButton[3], NULL },
    { GAM_C_hFirstPadButton + 4, gs_a_szActionPadButton[4], NULL },
    { GAM_C_hFirstPadButton + 5, gs_a_szActionPadButton[5], NULL },
    { GAM_C_hFirstPadButton + 6, gs_a_szActionPadButton[6], NULL }
};
static tdstPage gs_stPadButtons = { gs_a_stPadEntries, GAM_C_lNbPadButtonLines, GAM_C_hPadButtonsTitle, TRUE };
#endif /* USE_SDL */

/* nodes added to a copied setup: one "dsgvar [n] := value" per entry array (six) and entry */
#define M_lPageExtraNodes(p_stPage)     (5 * 6 * ((p_stPage)->lNbEntries - 1))

/* the entry state constants of the copied setups (one per entry and copy) */
#define C_lMaxStateNodes        (4 * (C_lMaxPatchedTrees + C_lMaxEntries) * C_lMaxEntries)
static AI_tdstNodeInterpret *gs_a_p_stStateNode[C_lMaxStateNodes];
static const tdstPage *gs_a_p_stStatePage[C_lMaxStateNodes];
static long gs_a_lStateEntry[C_lMaxStateNodes];
static long gs_lNbStateNodes;

/*----------------------------------------------------------------------------------------*/
char *GAM_fn_szGetAdvancedSettingsText(long hText)
{
    long lLanguage = (long)(GAM_g_ucCurrentLanguage & 0xFF);

    if (lLanguage >= C_lNbLanguages)
        lLanguage = 0;
#if defined(RAYMAN2_WIDESCREEN)
    if (hText == GAM_C_hAdvancedSettingsWidescreen)
        return GLI_fn_lGetWidescreen() ? gs_a_szWidescreenOn[lLanguage] : gs_a_szWidescreenOff[lLanguage];
#endif /* RAYMAN2_WIDESCREEN */
#if defined(RAYMAN2_RUMBLE)
    if (hText == GAM_C_hAdvancedSettingsRumble)
        return GAM_fn_lGetRumble() ? gs_a_szRumbleOn[lLanguage] : gs_a_szRumbleOff[lLanguage];
#endif /* RAYMAN2_RUMBLE */
    if (hText == GAM_C_hAdvancedSettingsDreamcast)
        return gs_bDreamcastLevels ? gs_a_szDreamcastOn[lLanguage] : gs_a_szDreamcastOff[lLanguage];
    if (hText == GAM_C_hGraphicsTitle)
        return gs_a_szGraphicsTitle[lLanguage];
    if (hText == GAM_C_hLightingTitle)
        return gs_a_szLightingTitle[lLanguage];
    if (hText == GAM_C_hGraphicsAnisotropy || hText == GAM_C_hGraphicsAntiAliasing)
    {
        char szValue[16];
        char *szText = (hText == GAM_C_hGraphicsAnisotropy) ? gs_szAnisotropyText : gs_szAntiAliasingText;
        char *szFormat = (hText == GAM_C_hGraphicsAnisotropy) ? gs_a_szAnisotropy[lLanguage]
                                                              : gs_a_szAntiAliasing[lLanguage];
        long lValue = fn_lFactorInEffect((hText == GAM_C_hGraphicsAnisotropy) ? GLD_PC_C_lQualityAnisotropy
                                                                               : GLD_PC_C_lQualityAntiAliasing);

        if (lValue <= 1)
            sprintf(szText, szFormat, gs_a_szFactorOff[lLanguage]);
        else
        {
            sprintf(szValue, "%ldX", lValue);
            sprintf(szText, szFormat, szValue);
        }
        return szText;
    }
    if (hText == GAM_C_hGraphicsToneMap || hText == GAM_C_hGraphicsPixelLighting)
    {
        /* the on/off settings (HDR, per-pixel lighting): on only where the bound driver can
           draw it */
        ACP_tdxBool bToneMap = (ACP_tdxBool)(hText == GAM_C_hGraphicsToneMap);
        char *szText = bToneMap ? gs_szToneMapText : gs_szPixelLightingText;
        ACP_tdxBool bOn = (bToneMap ? fn_bToneMap() : fn_bPixelLighting())
                          && GLD_PC_lGetQuality(bToneMap ? GLD_PC_C_lQualityToneMap : GLD_PC_C_lQualityPixelLighting) == 1;

        sprintf(szText, bToneMap ? gs_a_szToneMap[lLanguage] : gs_a_szPixelLighting[lLanguage],
                bOn ? gs_a_szSettingOn[lLanguage] : gs_a_szFactorOff[lLanguage]);
        return szText;
    }
    {
        long lSetting;

        for (lSetting = 0; lSetting < C_lNbRayTraced; lSetting++)
        {
            tdstRayTracedSetting *p_stSetting = &gs_a_stRayTraced[lSetting];

            if (hText == p_stSetting->hText)
            {
                ACP_tdxBool bOn = (p_stSetting->lQuality == GLD_PC_C_lQualityShadows ? fn_bShadows()
                                                                                      : fn_bRayTraced(p_stSetting->lQuality))
                                  && GLD_PC_lGetQuality(p_stSetting->lQuality) == 1;

                sprintf(p_stSetting->szText, p_stSetting->a_szText[lLanguage],
                        bOn ? gs_a_szSettingOn[lLanguage] : gs_a_szFactorOff[lLanguage]);
                return p_stSetting->szText;
            }
        }
    }
    if (hText == GAM_C_hLightingSceneryLights)
    {
        /* every driver: the scenery's lights go through the engine's light pipeline */
        sprintf(gs_szSceneryLightsText, gs_a_szSceneryLights[lLanguage],
                GLD_PC_lGetQuality(GLD_PC_C_lQualitySceneryLights) == 1 ? gs_a_szSettingOn[lLanguage]
                                                                         : gs_a_szFactorOff[lLanguage]);
        return gs_szSceneryLightsText;
    }
    if (hText == GAM_C_hGraphicsRenderScale)
    {
        char szValue[16];
        long lValue = fn_lRenderScaleInEffect();

        /* a factor of the window's size, as the anisotropy's: 0.5X ... 2X */
        if (lValue % 100 == 0)
            sprintf(szValue, "%ldX", lValue / 100);
        else
            sprintf(szValue, "%ld.%ldX", lValue / 100, (lValue % 100) % 10 == 0 ? (lValue % 100) / 10 : lValue % 100);
        sprintf(gs_szRenderScaleText, gs_a_szRenderScale[lLanguage], szValue);
        return gs_szRenderScaleText;
    }
#if defined(USE_SDL)
    if (hText == GAM_C_hPadButtonsTitle)
        return gs_a_szPadButtonsTitle[lLanguage];
    if (hText >= GAM_C_hFirstPadButton && hText < GAM_C_hFirstPadButton + GAM_C_lNbPadButtonLines)
    {
        long lLine = hText - GAM_C_hFirstPadButton;

        if (IPT_fn_lGetPadBindWait() == lLine)
            return gs_a_szPressButton[lLanguage];
        sprintf(gs_a_szPadButtonText[lLine], gs_a_a_szPadAction[lLine][lLanguage], IPT_fn_szGetPadBindName(lLine));
        return gs_a_szPadButtonText[lLine];
    }
#endif /* USE_SDL */
#if defined(RAYMAN2_HIGH_FRAMERATE)
    if (hText == GAM_C_hAdvancedSettingsHighFps)
        return GLI_PC_fn_lGetHighFrameRate() ? gs_a_szHighFpsOn[lLanguage] : gs_a_szHighFpsOff[lLanguage];
    if (hText == GAM_C_hAdvancedSettingsInterpolation)
        return HIE_fn_bIsBlendOn() ? gs_a_szInterpolationOn[lLanguage] : gs_a_szInterpolationOff[lLanguage];
    if (hText == GAM_C_hAdvancedSettingsVSync)
    {
        if (GLD_PC_lGetVerticalSync() == GLD_PC_C_lVerticalSyncLowLatency)
            return gs_a_szVSyncLowLatency[lLanguage];
        return GLD_PC_lGetVerticalSync() ? gs_a_szVSyncOn[lLanguage] : gs_a_szVSyncOff[lLanguage];
    }
    if (hText == GAM_C_hAdvancedSettingsFrameLimit)
    {
        char szValue[16];

        if (GLD_PC_lGetFrameLimit() == 0)
            sprintf(gs_szFrameLimitText, gs_a_szFrameLimit[lLanguage], gs_a_szUnlimited[lLanguage]);
        else
        {
            sprintf(szValue, "%ld", GLD_PC_lGetFrameLimit());
            sprintf(gs_szFrameLimitText, gs_a_szFrameLimit[lLanguage], szValue);
        }
        return gs_szFrameLimitText;
    }
#endif /* RAYMAN2_HIGH_FRAMERATE */
    return gs_a_szTitle[lLanguage];
}

/*----------------------------------------------------------------------------------------*/
static ACP_tdxBool fn_bDreamcastDataPresent(void)
{
    FILE *p_stFile = fopen(C_szDreamcastFix, "rb");

    if (p_stFile == NULL)
        return FALSE;
    fclose(p_stFile);
    return TRUE;
}

static void fn_vReadDreamcastLevels(void)
{
    char szValue[8];

    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniDreamcastLevels, sizeof(szValue), szValue);
    gs_bDreamcastLevels = (ACP_tdxBool)(strcmp(szValue, "1") == 0);
}

#if defined(RAYMAN2_WIDESCREEN)
/* The ratio is taken when a viewport's camera is adjusted: every frame for the cameras the
   camera management drives, only at their creation for the main and fix viewports of a level
   without them (the Menu). A change adjusts those two again, as a change of the viewport size
   does (GAM_fn_vActualizeAllGameViewportSize). */
static void fn_vSetWidescreen(long lWidescreen)
{
    if ((lWidescreen != 0) == (GLI_fn_lGetWidescreen() != 0))
        return;
    GLI_fn_vSetWidescreen(lWidescreen);
    GAM_fn_vActualizeAllGameViewportSize();
}

static void fn_vReadWidescreen(void)
{
    char szValue[8];

    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniWidescreen, sizeof(szValue), szValue);
    fn_vSetWidescreen(strcmp(szValue, "0") != 0);
}
#endif /* RAYMAN2_WIDESCREEN */

#if defined(RAYMAN2_RUMBLE)
static void fn_vReadRumble(void)
{
    char szValue[8];

    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniRumble, sizeof(szValue), szValue);
    GAM_fn_vSetRumble(strcmp(szValue, "0") != 0);
}
#endif /* RAYMAN2_RUMBLE */

/* The renderer's quality settings (GLI/DevQual.c): a value the key does not hold keeps the
   original's */
static void fn_vReadQuality(void)
{
    char szValue[8];
    long lValue;

    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniAnisotropy, sizeof(szValue), szValue);
    lValue = atol(szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityAnisotropy,
                       (lValue == 2 || lValue == 4 || lValue == 8 || lValue == 16) ? lValue : 1);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniRenderScale, sizeof(szValue), szValue);
    lValue = atol(szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityRenderScale,
                       (lValue == 50 || lValue == 75 || lValue == 150 || lValue == 200) ? lValue : 100);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniAntiAliasing, sizeof(szValue), szValue);
    lValue = atol(szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityAntiAliasing, (lValue == 2 || lValue == 4 || lValue == 8) ? lValue : 1);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniToneMap, sizeof(szValue), szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityToneMap, (atol(szValue) == 1) ? 1 : 0);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniPixelLighting, sizeof(szValue), szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityPixelLighting, (atol(szValue) == 1) ? 1 : 0);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniShadows, sizeof(szValue), szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityShadows, (atol(szValue) == 1) ? 1 : 0);
    SHW_fn_vSetLevelOfQualityOfShadows((atol(szValue) == 1) ? SHW_C_xHighQualityShadow : SHW_C_xLowQualityShadow);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniAmbientOcclusion, sizeof(szValue), szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityAmbientOcclusion, (atol(szValue) == 1) ? 1 : 0);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniGlobalIllumination, sizeof(szValue), szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityGlobalIllumination, (atol(szValue) == 1) ? 1 : 0);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniSceneryLights, sizeof(szValue), szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualitySceneryLights, (atol(szValue) == 1) ? 1 : 0);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniMovingLights, sizeof(szValue), szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityMovingLights, (atol(szValue) == 1) ? 1 : 0);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniBloom, sizeof(szValue), szValue);
    GLD_PC_vSetQuality(GLD_PC_C_lQualityBloom, (atol(szValue) == 1) ? 1 : 0);
}

/* The render scale the bound driver draws with: the setting, at most the driver's limit */
static long fn_lRenderScaleInEffect(void)
{
    long lValue = GLD_PC_lGetQuality(GLD_PC_C_lQualityRenderScale);
    long lLimit = GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityRenderScale);

    return (lLimit <= 100) ? 100 : (lValue > lLimit) ? lLimit : lValue;
}

/* The render scale entry: active while the bound driver draws at another size than the
   window's */
static ACP_tdxBool fn_bRenderScale(void)
{
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityRenderScale) > 100);
}

/* A factor setting (anisotropy, anti-aliasing) the bound driver works with: the setting, at
   most the driver's limit */
static long fn_lFactorInEffect(long lQuality)
{
    long lValue = GLD_PC_lGetQuality(lQuality);
    long lLimit = GLD_PC_lGetQualityLimit(lQuality);

    return (lValue > lLimit) ? ((lLimit > 1) ? lLimit : 1) : lValue;
}

/* The anisotropy entry: active while the bound driver filters with more than 1 */
static ACP_tdxBool fn_bAnisotropy(void)
{
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityAnisotropy) > 1);
}

/* The HDR entry: active while the bound driver can draw with more range and tone map */
static ACP_tdxBool fn_bToneMap(void)
{
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityToneMap) >= 1);
}

/* The per-pixel lighting entry: active while the bound driver lights in its hardware branch
   (GLI/GLI_hwdrv.c: built with the wide level loader, bound from a driver that offers it) */
static ACP_tdxBool fn_bPixelLighting(void)
{
#if defined(USE_GLI_HW) && defined(RAYMAN2_WIDE_LEVELS)
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityPixelLighting) >= 1 && GLI_fn_lIsHardwareDriver());
#else /* USE_GLI_HW && RAYMAN2_WIDE_LEVELS */
    return FALSE;
#endif /* USE_GLI_HW && RAYMAN2_WIDE_LEVELS */
}

/* A ray-traced setting's entry (gs_a_stRayTraced): active while the bound driver lights per
   pixel (the setting on) and casts rays (its limit: it made the ray-traced shader) */
static ACP_tdxBool fn_bRayTraced(long lQuality)
{
    return (ACP_tdxBool)(fn_bPixelLighting() && GLD_PC_lGetQuality(GLD_PC_C_lQualityPixelLighting) == 1
                         && GLD_PC_lGetQualityLimit(lQuality) >= 1);
}

/* The shadows entry: active while the bound driver draws them (its limit, which it gives again
   as what it can draw changes: the Vulkan driver's ray-traced shadows need per-pixel lighting) */
static ACP_tdxBool fn_bShadows(void)
{
#if defined(USE_GLI_HW) && defined(RAYMAN2_WIDE_LEVELS)
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityShadows) >= 1 && GLI_fn_lIsHardwareDriver());
#else /* USE_GLI_HW && RAYMAN2_WIDE_LEVELS */
    return FALSE;
#endif /* USE_GLI_HW && RAYMAN2_WIDE_LEVELS */
}

/* The ambient occlusion entry */
static ACP_tdxBool fn_bAmbientOcclusion(void)
{
    return fn_bRayTraced(GLD_PC_C_lQualityAmbientOcclusion);
}

/* The global illumination entry */
static ACP_tdxBool fn_bGlobalIllumination(void)
{
    return fn_bRayTraced(GLD_PC_C_lQualityGlobalIllumination);
}

/* The anti-aliasing entry: active while the bound driver draws with more than 1 sample */
static ACP_tdxBool fn_bAntiAliasing(void)
{
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityAntiAliasing) > 1);
}

#if defined(RAYMAN2_HIGH_FRAMERATE)
static void fn_vReadVSync(void)
{
    char szValue[8];

    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniHighFrameRate, sizeof(szValue), szValue);
    GLI_PC_fn_vSetHighFrameRate(strcmp(szValue, "0") != 0);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniInterpolation, sizeof(szValue), szValue);
    HIE_fn_vSetBlendOn((ACP_tdxBool)(strcmp(szValue, "0") != 0));
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniVSync, sizeof(szValue), szValue);
    GLD_PC_vSetVerticalSync((strcmp(szValue, "0") == 0) ? 0
                            : (atol(szValue) == GLD_PC_C_lVerticalSyncLowLatency) ? GLD_PC_C_lVerticalSyncLowLatency : 1);
    szValue[0] = '\0';
    GLI_PC_fn_vReadIniString(C_szIniSection, GAM_C_szIniFrameLimit, sizeof(szValue), szValue);
    GLD_PC_vSetFrameLimit(atol(szValue));
}

/* The parent of the vertical sync and the frame limit: they act only with the fixed step on */
static ACP_tdxBool fn_bHighFrameRate(void)
{
    return (ACP_tdxBool)(GLI_PC_fn_lGetHighFrameRate() != 0);
}

/* The next value of the frame limit entry: the first listed above the current one, after
   the last no limit */
static long fn_lNextFrameLimit(long lCurrent)
{
    long l;

    for (l = 1; l < C_lNbFrameLimits; l++)
    {
        if (gs_a_lFrameLimits[l] > lCurrent)
            return gs_a_lFrameLimits[l];
    }
    return 0;
}
#endif /* RAYMAN2_HIGH_FRAMERATE */

/* Entry lEntry's line (1 the first) on a page of lNbEntries */
static long fn_lEntryLine(long lNbEntries, long lEntry)
{
    long lFirst;

    if (lNbEntries <= 3)
        return C_lEntry1Line + (lEntry - 1) * C_lEntryLineStep;
    lFirst = C_lEntryLastLine - (lNbEntries - 1) * C_lEntryLineStepDense;
    if (lFirst > C_lEntry1Line)
        lFirst = C_lEntry1Line;
    return lFirst + (lEntry - 1) * C_lEntryLineStepDense;
}

/* Entry lEntry's state: inactive while its parent setting is off */
static long fn_lEntryState(const tdstPage *p_stPage, long lEntry)
{
    const tdstPageEntry *p_stEntry = &p_stPage->a_stEntries[lEntry - 1];

    if (p_stEntry->p_fn_bActive != NULL && !p_stEntry->p_fn_bActive())
        return C_lStateInactive;
    return C_lStateNormal;
}

/* The entry states of every copied setup, from the settings as they are now */
static void fn_vWriteEntryStates(void)
{
    long l;

    for (l = 0; l < gs_lNbStateNodes; l++)
        gs_a_p_stStateNode[l]->uParam.lValue = fn_lEntryState(gs_a_p_stStatePage[l], gs_a_lStateEntry[l]);
}

/*----------------------------------------------------------------------------------------*/
#ifdef WIN32
extern AI_tdstNodeInterpret *__cdecl fn_p_stShellExecuteProcedure(
    HIE_tdstSuperObject *p_SuperObjPerso, AI_tdstNodeInterpret *p_stTree);
#endif /* WIN32 */

AI_tdstNodeInterpret *__cdecl fn_p_stAdvancedSettingsProcedure(
    HIE_tdstSuperObject *p_SuperObjPerso, AI_tdstNodeInterpret *p_stTree)
{
    AI_tdstGetSetParam    stParam;
    AI_tdstNodeInterpret *p_stNext = fn_p_stEvalTree(p_SuperObjPerso, p_stTree, &stParam);
    char                 *szString = fn_szGetStringFromTextOrStringParam(&stParam);

    if (szString != NULL && (strcmp(szString, C_szActionGraphics) == 0 || strcmp(szString, C_szActionLighting) == 0))
    {
        /* the page opens in the confirm rule's setup */
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL
        && (strcmp(szString, C_szActionAnisotropy) == 0 || strcmp(szString, C_szActionAntiAliasing) == 0))
    {
        long lQuality = (strcmp(szString, C_szActionAnisotropy) == 0) ? GLD_PC_C_lQualityAnisotropy
                                                                       : GLD_PC_C_lQualityAntiAliasing;
        char szValue[16];
        long lValue = fn_lFactorInEffect(lQuality) * 2;

        /* 2x, 4x up to the driver's limit, then off; the driver takes it at its next frame */
        if (lValue > GLD_PC_lGetQualityLimit(lQuality))
            lValue = 1;
        GLD_PC_vSetQuality(lQuality, lValue);
        sprintf(szValue, "%ld", lValue);
        GLI_PC_fn_vWriteIniString(C_szIniSection, (lQuality == GLD_PC_C_lQualityAnisotropy) ? GAM_C_szIniAnisotropy
                                                                                            : GAM_C_szIniAntiAliasing,
                                  szValue);
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL
        && (strcmp(szString, C_szActionToneMap) == 0 || strcmp(szString, C_szActionPixelLighting) == 0))
    {
        ACP_tdxBool bToneMap = (ACP_tdxBool)(strcmp(szString, C_szActionToneMap) == 0);
        long lQuality = bToneMap ? GLD_PC_C_lQualityToneMap : GLD_PC_C_lQualityPixelLighting;
        long lValue = (GLD_PC_lGetQuality(lQuality) == 1) ? 0 : 1;

        /* on and off; the driver takes it at its next frame */
        GLD_PC_vSetQuality(lQuality, lValue);
        GLI_PC_fn_vWriteIniString(C_szIniSection, bToneMap ? GAM_C_szIniToneMap : GAM_C_szIniPixelLighting,
                                  lValue ? "1" : "0");
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL)
    {
        long lSetting;

        for (lSetting = 0; lSetting < C_lNbRayTraced; lSetting++)
        {
            tdstRayTracedSetting *p_stSetting = &gs_a_stRayTraced[lSetting];

            if (strcmp(szString, p_stSetting->szAction) == 0)
            {
                long lValue = (GLD_PC_lGetQuality(p_stSetting->lQuality) == 1) ? 0 : 1;

                /* on and off; the driver takes it at its next frame */
                GLD_PC_vSetQuality(p_stSetting->lQuality, lValue);
                if (p_stSetting->lQuality == GLD_PC_C_lQualityShadows)
                {
                    SHW_fn_vSetLevelOfQualityOfShadows(lValue ? SHW_C_xHighQualityShadow : SHW_C_xLowQualityShadow);
                }
                GLI_PC_fn_vWriteIniString(C_szIniSection, p_stSetting->szIniKey, lValue ? "1" : "0");
                fn_vWriteEntryStates();
                return p_stNext;
            }
        }
    }
    if (szString != NULL && strcmp(szString, C_szActionSceneryLights) == 0)
    {
        long lValue = (GLD_PC_lGetQuality(GLD_PC_C_lQualitySceneryLights) == 1) ? 0 : 1;

        /* on and off; the sectors take it at their next draw (SCT/Specif/SectLgt.c) */
        GLD_PC_vSetQuality(GLD_PC_C_lQualitySceneryLights, lValue);
        GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniSceneryLights, lValue ? "1" : "0");
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL && strcmp(szString, C_szActionRenderScale) == 0)
    {
        static const long a_lScale[] = { 100, 150, 200, 50, 75 };
        char szValue[16];
        long lValue = fn_lRenderScaleInEffect(), i;

        /* 1X, 1.5X, 2X up to the driver's limit, then 0.5X, 0.75X; the driver takes it at its
           next frame */
        for (i = 0; i < 5 && a_lScale[i] != lValue; i++)
            ;
        do
            i = (i + 1) % 5;
        while (a_lScale[i] > GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityRenderScale));
        GLD_PC_vSetQuality(GLD_PC_C_lQualityRenderScale, a_lScale[i]);
        sprintf(szValue, "%ld", a_lScale[i]);
        GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniRenderScale, szValue);
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL && strcmp(szString, C_szActionDreamcast) == 0)
    {
        if (fn_bDreamcastDataPresent())
        {
            gs_bDreamcastLevels = (ACP_tdxBool)!gs_bDreamcastLevels;
            GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniDreamcastLevels, gs_bDreamcastLevels ? "1" : "0");
        }
        fn_vWriteEntryStates();
        return p_stNext;
    }
#if defined(RAYMAN2_WIDESCREEN)
    if (szString != NULL && strcmp(szString, C_szActionWidescreen) == 0)
    {
        fn_vSetWidescreen(!GLI_fn_lGetWidescreen());
        GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniWidescreen, GLI_fn_lGetWidescreen() ? "1" : "0");
        fn_vWriteEntryStates();
        return p_stNext;
    }
#endif /* RAYMAN2_WIDESCREEN */
#if defined(RAYMAN2_RUMBLE)
    if (szString != NULL && strcmp(szString, C_szActionRumble) == 0)
    {
        GAM_fn_vSetRumble(!GAM_fn_lGetRumble());
        GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniRumble, GAM_fn_lGetRumble() ? "1" : "0");
        fn_vWriteEntryStates();
        return p_stNext;
    }
#endif /* RAYMAN2_RUMBLE */
#if defined(RAYMAN2_HIGH_FRAMERATE)
    if (szString != NULL && strcmp(szString, C_szActionHighFps) == 0)
    {
        /* the frame length changes at once (GLI/Init_Gli.c) */
        GLI_PC_fn_vSetHighFrameRate(!GLI_PC_fn_lGetHighFrameRate());
        GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniHighFrameRate, GLI_PC_fn_lGetHighFrameRate() ? "1" : "0");
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL && strcmp(szString, C_szActionInterpolation) == 0)
    {
        HIE_fn_vSetBlendOn((ACP_tdxBool)!HIE_fn_bIsBlendOn());
        GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniInterpolation, HIE_fn_bIsBlendOn() ? "1" : "0");
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL && strcmp(szString, C_szActionVSync) == 0)
    {
        char szValue[16];

        /* on, low latency, off, on: the driver asks at each flip, the change holds from the
           next frame on */
        if (GLD_PC_lGetVerticalSync() == 0)
            GLD_PC_vSetVerticalSync(1);
        else if (GLD_PC_lGetVerticalSync() == 1)
            GLD_PC_vSetVerticalSync(GLD_PC_C_lVerticalSyncLowLatency);
        else
            GLD_PC_vSetVerticalSync(0);
        sprintf(szValue, "%ld", GLD_PC_lGetVerticalSync());
        GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniVSync, szValue);
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL && strcmp(szString, C_szActionFrameLimit) == 0)
    {
        char szValue[16];

        GLD_PC_vSetFrameLimit(fn_lNextFrameLimit(GLD_PC_lGetFrameLimit()));
        sprintf(szValue, "%ld", GLD_PC_lGetFrameLimit());
        GLI_PC_fn_vWriteIniString(C_szIniSection, GAM_C_szIniFrameLimit, szValue);
        fn_vWriteEntryStates();
        return p_stNext;
    }
#endif /* RAYMAN2_HIGH_FRAMERATE */
#if defined(USE_SDL)
    if (szString != NULL && strcmp(szString, C_szActionPadRefresh) == 0)
    {
        long lWas = gs_lPadBindWaitSeen;

        gs_lPadBindWaitSeen = IPT_fn_lGetPadBindWait();
        /* the wait is over: the page's setup after the call draws the new button */
        if (lWas >= 0 && gs_lPadBindWaitSeen < 0)
            return p_stNext;
        return fn_p_stSwapNextParameter(p_stNext);
    }
    if (szString != NULL && strncmp(szString, C_szActionPadButton, sizeof(C_szActionPadButton) - 1) == 0)
    {
        /* the line waits for its button (IPT/Specif/sdl_ipt.c); no pad, no wait */
        IPT_fn_bStartPadBindWait(atol(szString + sizeof(C_szActionPadButton) - 1));
        return p_stNext;
    }
#endif /* USE_SDL */
#ifdef WIN32
    return fn_p_stShellExecuteProcedure(p_SuperObjPerso, p_stTree);
#else
    return p_stNext;
#endif /* WIN32 */
}

/*----------------------------------------------------------------------------------------*/
/* Trees */

/* four pages with their behaviours and camera rules, the trees they are entered from */
static AI_tdstNodeInterpret *gs_a_p_stAllocated[4 * (C_lMaxPatchedTrees + C_lMaxPageRules + 1)];
static long gs_lNbAllocated;

static AI_tdstNodeInterpret *fn_p_stNewTree(long lNbNodes)
{
    AI_tdstNodeInterpret *p_stTree;

    if (gs_lNbAllocated >= (long)(sizeof(gs_a_p_stAllocated) / sizeof(gs_a_p_stAllocated[0])))
        return NULL;
    p_stTree = (AI_tdstNodeInterpret *)malloc((size_t)lNbNodes * sizeof(AI_tdstNodeInterpret));
    if (p_stTree != NULL)
        gs_a_p_stAllocated[gs_lNbAllocated++] = p_stTree;
    return p_stTree;
}

static void fn_vFreeTrees(void)
{
    while (gs_lNbAllocated > 0)
        free(gs_a_p_stAllocated[--gs_lNbAllocated]);
    gs_lNbStateNodes = 0;
}

/* Number of nodes, the end of tree included */
static long fn_lTreeLength(AI_tdstNodeInterpret *p_stTree)
{
    long l = 0;

    while (!M_IsTheEndOfTree(p_stTree + l))
        l++;
    return l + 1;
}

/* Index of the first node at or after lFrom whose depth is not greater than ucDepth */
static long fn_lEndOfArgument(AI_tdstNodeInterpret *p_stTree, long lFrom, unsigned char ucDepth)
{
    while (!M_IsTheEndOfTree(p_stTree + lFrom) && p_stTree[lFrom].ucDepth > ucDepth)
        lFrom++;
    return lFrom;
}

/* The number a procedure or text node names */
static unsigned long fn_ulNodeId(AI_tdstNodeInterpret *p_stNode)
{
    if (p_stNode->eType == E_ti_TextRef)
        return (unsigned long)p_stNode->uParam.hText;
    return (unsigned long)M_eProcedureIdInterpret(p_stNode);
}

static long fn_lFindNode(AI_tdstNodeInterpret *p_stTree, long lFrom, unsigned char eType, unsigned long ulId)
{
    for (; !M_IsTheEndOfTree(p_stTree + lFrom); lFrom++)
    {
        if (p_stTree[lFrom].eType == eType && fn_ulNodeId(&p_stTree[lFrom]) == ulId)
            return lFrom;
    }
    return -1;
}

/* The website call: procedure 0x171 whose only argument is a string node */
static long fn_lFindWebsiteCall(AI_tdstNodeInterpret *p_stTree)
{
    long l = 0;

    while ((l = fn_lFindNode(p_stTree, l, E_ti_Procedure, C_ulProcShellExecute)) >= 0)
    {
        AI_tdstNodeInterpret *p_stArg = p_stTree + l + 1;
        if (p_stArg->eType == E_ti_String && p_stArg->ucDepth == p_stTree[l].ucDepth + 1
            && fn_lEndOfArgument(p_stTree, l + 2, p_stTree[l].ucDepth) == l + 2
            && p_stArg->uParam.szString != NULL && strncmp(p_stArg->uParam.szString, "http", 4) == 0)
            return l;
        l++;
    }
    return -1;
}

/* The statements of the Then block around node lNode: [*p_lBegin, *p_lEnd) */
static ACP_tdxBool fn_bFindThenBlock(AI_tdstNodeInterpret *p_stTree, long lNode, long *p_lBegin, long *p_lEnd)
{
    unsigned char ucMin = p_stTree[lNode].ucDepth;
    long l;

    for (l = lNode - 1; l >= 0; l--)
    {
        if (p_stTree[l].ucDepth < ucMin)
        {
            ucMin = p_stTree[l].ucDepth;
            if (p_stTree[l].eType == E_ti_KeyWord && M_eKeyWordIdInterpret(&p_stTree[l]) == eKeyWord_Then)
            {
                *p_lBegin = l + 1;
                *p_lEnd = fn_lEndOfArgument(p_stTree, l + 1, p_stTree[l].ucDepth);
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* Copy of lNb nodes, depths moved by cShift */
static void fn_vCopyNodes(AI_tdstNodeInterpret *p_stDst, AI_tdstNodeInterpret *p_stSrc, long lNb, int iShift)
{
    long l;

    for (l = 0; l < lNb; l++)
    {
        p_stDst[l] = p_stSrc[l];
        p_stDst[l].ucDepth = (unsigned char)(p_stSrc[l].ucDepth + iShift);
    }
}

/* A copied statement "dsgvar := constant": the constant set to lNew when it is lOld */
static void fn_vPatchAffectConstant(AI_tdstNodeInterpret *p_stNodes, long lNb, unsigned long ulDsg, long lOld, long lNew)
{
    long l;

    for (l = 0; l + 2 < lNb; l++)
    {
        if (p_stNodes[l].eType == E_ti_Operator && M_eOperatorIdInterpret(&p_stNodes[l]) == C_ulOperatorAffect
            && p_stNodes[l + 1].eType == E_ti_DsgVarRef && (unsigned long)M_lDsgVarIdInterpret(&p_stNodes[l + 1]) == ulDsg
            && p_stNodes[l + 2].eType == E_ti_Constant && p_stNodes[l + 2].uParam.lValue == lOld
            && p_stNodes[l + 1].ucDepth == p_stNodes[l].ucDepth + 1 && p_stNodes[l + 2].ucDepth == p_stNodes[l].ucDepth + 1)
            p_stNodes[l + 2].uParam.lValue = lNew;
    }
}

/* A statement "dsgvar [constant] := value" at lNode, the value one node */
static ACP_tdxBool fn_bIsArrayAffect(AI_tdstNodeInterpret *p_stNodes, long lNode, long lNb)
{
    AI_tdstNodeInterpret *p_stNode = p_stNodes + lNode;

    return (ACP_tdxBool)(lNode + 4 < lNb
        && p_stNode->eType == E_ti_Operator && M_eOperatorIdInterpret(p_stNode) == C_ulOperatorAffect
        && p_stNode[1].eType == E_ti_Operator && p_stNode[2].eType == E_ti_DsgVarRef && p_stNode[3].eType == E_ti_Constant
        && p_stNode[4].ucDepth == p_stNode->ucDepth + 1
        && (lNode + 5 >= lNb || p_stNode[5].ucDepth <= p_stNode->ucDepth));
}

/* The model's design variables, from the control page setup [lBegin, lEnd) in the options
   page's confirm rule: the selected entry from the setup's choice before it (If, Cond_Equal,
   dsgvar, constant, Then), the entry states from the statement "dsgvar [0] := 4" (the title) */
static ACP_tdxBool fn_bReadPageLayout(const tdstPage *p_stPage, AI_tdstNodeInterpret *p_stConfirm, long lBegin, long lEnd)
{
    long l;

    if (lBegin < 4 + 5 || p_stConfirm[lBegin - 5].eType != E_ti_KeyWord || M_eKeyWordIdInterpret(&p_stConfirm[lBegin - 5]) != eKeyWord_If
        || p_stConfirm[lBegin - 4].eType != E_ti_Condition || p_stConfirm[lBegin - 3].eType != E_ti_DsgVarRef
        || p_stConfirm[lBegin - 2].eType != E_ti_Constant
        || p_stConfirm[lBegin - 1].eType != E_ti_KeyWord || M_eKeyWordIdInterpret(&p_stConfirm[lBegin - 1]) != eKeyWord_Then)
        return FALSE;
    gs_ulDsgSelected = (unsigned long)M_lDsgVarIdInterpret(&p_stConfirm[lBegin - 3]);
    for (l = lBegin; l < lEnd; l++)
    {
        if (fn_bIsArrayAffect(p_stConfirm, l, lEnd) && p_stConfirm[l + 3].uParam.lValue == 0
            && p_stConfirm[l + 4].eType == E_ti_Constant && p_stConfirm[l + 4].uParam.lValue == C_lStateTitle)
        {
            gs_ulDsgEntryState = (unsigned long)M_lDsgVarIdInterpret(&p_stConfirm[l + 2]);
            break;
        }
    }
    if (l >= lEnd)
        return FALSE;
    /* the lines of the entries and the cursor: "dsgvar [1] := n" whose line 0 differs (the
       title above); the number of lines: "dsgvar := 2"; the first model only sets the
       cursor's first and last lines after the selected entry: "dsgvar := 1" twice */
    gs_lNbDsgLine = 0;
    gs_ulDsgNbLines = 0;
    gs_bDsgLastLine = FALSE;
    for (l = lBegin; l < lEnd; l++)
    {
        AI_tdstNodeInterpret *p_stNode = p_stConfirm + l;

        if (fn_bIsArrayAffect(p_stConfirm, l, lEnd) && p_stNode[3].uParam.lValue == 1 && p_stNode[4].eType == E_ti_Constant
            && (unsigned long)M_lDsgVarIdInterpret(&p_stNode[2]) != gs_ulDsgEntryState && gs_lNbDsgLine < 2)
        {
            long k;
            for (k = lBegin; k < l; k++)
            {
                if (fn_bIsArrayAffect(p_stConfirm, k, lEnd) && p_stConfirm[k + 3].uParam.lValue == 0
                    && M_lDsgVarIdInterpret(&p_stConfirm[k + 2]) == M_lDsgVarIdInterpret(&p_stNode[2])
                    && p_stConfirm[k + 4].eType == E_ti_Constant && p_stConfirm[k + 4].uParam.lValue != p_stNode[4].uParam.lValue)
                {
                    gs_a_ulDsgLine[gs_lNbDsgLine++] = (unsigned long)M_lDsgVarIdInterpret(&p_stNode[2]);
                    break;
                }
            }
        }
        else if (l + 2 < lEnd && p_stNode->eType == E_ti_Operator && M_eOperatorIdInterpret(p_stNode) == C_ulOperatorAffect
                 && p_stNode[1].eType == E_ti_DsgVarRef && p_stNode[2].eType == E_ti_Constant
                 && p_stNode[1].ucDepth == p_stNode->ucDepth + 1 && p_stNode[2].ucDepth == p_stNode->ucDepth + 1)
        {
            if (p_stNode[2].uParam.lValue == 2 && gs_ulDsgNbLines == 0)
                gs_ulDsgNbLines = (unsigned long)M_lDsgVarIdInterpret(&p_stNode[1]);
            else if (p_stNode[2].uParam.lValue == 1 && (unsigned long)M_lDsgVarIdInterpret(&p_stNode[1]) == gs_ulDsgSelected
                     && l + 8 < lEnd
                     && p_stNode[3].eType == E_ti_Operator && p_stNode[4].eType == E_ti_DsgVarRef
                     && p_stNode[5].eType == E_ti_Constant && p_stNode[5].uParam.lValue == 1
                     && p_stNode[6].eType == E_ti_Operator && p_stNode[7].eType == E_ti_DsgVarRef
                     && p_stNode[8].eType == E_ti_Constant && p_stNode[8].uParam.lValue == 1)
            {
                gs_ulDsgLastLine = (unsigned long)M_lDsgVarIdInterpret(&p_stNode[7]);
                gs_bDsgLastLine = TRUE;
            }
        }
    }
    /* one entry keeps the setup's own line */
    if (p_stPage->lNbEntries > 1 && (gs_lNbDsgLine != 2 || gs_ulDsgNbLines == 0))
        return FALSE;
    return TRUE;
}

/* The copied control page setup made the page's */
static void fn_vPatchPageSetup(tdstPage *p_stPage, AI_tdstNodeInterpret *p_stNodes, long lNb, AI_tdstScriptAI *p_stIntell)
{
    AI_tdstComport *p_stFirst = (AI_tdstComport *)p_stIntell->p_stComport;
    long l;

    /* the control page itself keeps its texts and behaviour */
    if (!p_stPage->bOwnBehaviour)
        return;
    for (l = 0; l < lNb; l++)
    {
        AI_tdstNodeInterpret *p_stNode = p_stNodes + l;

        if (p_stNode->eType == E_ti_TextRef && p_stNode->uParam.hText == C_hTextControl)
            p_stNode->uParam.hText = p_stPage->hTitle;
        else if (p_stNode->eType == E_ti_TextRef && p_stNode->uParam.hText == C_hTextCalibration)
            p_stNode->uParam.hText = p_stPage->a_stEntries[0].hText;
        else if (p_stNode->eType == E_ti_ComportRef && p_stNode->uParam.pComport >= p_stFirst
                 && p_stNode->uParam.pComport < p_stFirst + p_stIntell->ulNbComport)
            p_stNode->uParam.pComport = &p_stPage->stComport;   /* the control page's behaviour */
    }
}

/* The entry states "<entry states> [n] := constant" of a copied setup kept for
   fn_vWriteEntryStates (the nodes stay where they are until the trees are freed) */
static void fn_vKeepEntryStates(const tdstPage *p_stPage, AI_tdstNodeInterpret *p_stNodes, long lNb)
{
    long l;

    for (l = 0; l < lNb; l++)
    {
        if (fn_bIsArrayAffect(p_stNodes, l, lNb)
            && (unsigned long)M_lDsgVarIdInterpret(&p_stNodes[l + 2]) == gs_ulDsgEntryState
            && p_stNodes[l + 3].uParam.lValue >= 1 && p_stNodes[l + 3].uParam.lValue <= p_stPage->lNbEntries
            && p_stNodes[l + 4].eType == E_ti_Constant && gs_lNbStateNodes < C_lMaxStateNodes)
        {
            gs_a_p_stStateNode[gs_lNbStateNodes] = &p_stNodes[l + 4];
            gs_a_p_stStatePage[gs_lNbStateNodes] = p_stPage;
            gs_a_lStateEntry[gs_lNbStateNodes++] = p_stNodes[l + 3].uParam.lValue;
        }
    }
}

/* The patched setup's entry 1 statements "dsgvar [1] := value" repeated for the page's
   entries 2 to n (room for M_lPageExtraNodes more nodes after the lNb): their texts, their
   lines, normal state; the number of lines and the cursor's last line as many more. Returns
   the new number of nodes. */
static long fn_lAddEntries(const tdstPage *p_stPage, AI_tdstNodeInterpret *p_stNodes, long lNb)
{
    long lNbEntries = p_stPage->lNbEntries;
    long l = 0, lAdded = 0, lMore = lNbEntries - 1, e;

    while (l < lNb)
    {
        unsigned long ulDsg;

        /* the entry arrays come before the number of lines */
        if (l + 1 < lNb && p_stNodes[l].eType == E_ti_Operator && M_eOperatorIdInterpret(&p_stNodes[l]) == C_ulOperatorAffect
            && p_stNodes[l + 1].eType == E_ti_DsgVarRef && (unsigned long)M_lDsgVarIdInterpret(&p_stNodes[l + 1]) == gs_ulDsgNbLines)
            break;
        if (!(fn_bIsArrayAffect(p_stNodes, l, lNb) && p_stNodes[l + 3].uParam.lValue == 1
              && p_stNodes[l + 4].ucDepth == p_stNodes[l].ucDepth + 1 && lAdded + 5 * lMore <= M_lPageExtraNodes(p_stPage)))
        {
            l++;
            continue;
        }
        ulDsg = (unsigned long)M_lDsgVarIdInterpret(&p_stNodes[l + 2]);
        memmove(p_stNodes + l + 5 + 5 * lMore, p_stNodes + l + 5, (size_t)(lNb - l - 5) * sizeof(AI_tdstNodeInterpret));
        if (ulDsg == gs_a_ulDsgLine[0] || ulDsg == gs_a_ulDsgLine[1])
            p_stNodes[l + 4].uParam.lValue = fn_lEntryLine(lNbEntries, 1);
        for (e = 2; e <= lNbEntries; e++)
        {
            AI_tdstNodeInterpret *p_stCopy = p_stNodes + l + 5 * (e - 1);

            memcpy(p_stCopy, p_stNodes + l, 5 * sizeof(AI_tdstNodeInterpret));
            p_stCopy[3].uParam.lValue = e;
            if (p_stCopy[4].eType == E_ti_TextRef)
                p_stCopy[4].uParam.hText = p_stPage->a_stEntries[e - 1].hText;
            else if (ulDsg == gs_ulDsgEntryState)
                p_stCopy[4].uParam.lValue = C_lStateNormal;
            else if (ulDsg == gs_a_ulDsgLine[0] || ulDsg == gs_a_ulDsgLine[1])
                p_stCopy[4].uParam.lValue = fn_lEntryLine(lNbEntries, e);
        }
        lNb += 5 * lMore;
        lAdded += 5 * lMore;
        l += 5 + 5 * lMore;
    }
    fn_vPatchAffectConstant(p_stNodes, lNb, gs_ulDsgNbLines, 2, 1 + lNbEntries);
    if (gs_bDsgLastLine)
        fn_vPatchAffectConstant(p_stNodes, lNb, gs_ulDsgLastLine, 1, lNbEntries);
    return lNb;
}

/* The control page setup copied to p_stDst (room for lSetup + M_lPageExtraNodes nodes), its
   first node at depth ucDepth, made the page's with the cursor on entry lSelected. Returns
   the number of nodes. */
static long fn_lCopyPageSetup(tdstPage *p_stPage, AI_tdstNodeInterpret *p_stDst, AI_tdstNodeInterpret *p_stSetup,
                              long lSetup, unsigned char ucDepth, AI_tdstScriptAI *p_stIntell, long lSelected)
{
    fn_vCopyNodes(p_stDst, p_stSetup, lSetup, (int)ucDepth - (int)p_stSetup[0].ucDepth);
    fn_vPatchPageSetup(p_stPage, p_stDst, lSetup, p_stIntell);
    if (p_stPage->lNbEntries > 1)
        lSetup = fn_lAddEntries(p_stPage, p_stDst, lSetup);
    fn_vKeepEntryStates(p_stPage, p_stDst, lSetup);
    fn_vPatchAffectConstant(p_stDst, lSetup, gs_ulDsgSelected, 1, lSelected);
    return lSetup;
}

static void fn_vPatchTexts(AI_tdstNodeInterpret *p_stTree)
{
    long l = 0;

    while ((l = fn_lFindNode(p_stTree, l, E_ti_TextRef, C_hTextWebsite)) >= 0)
        p_stTree[l++].uParam.hText = GAM_C_hAdvancedSettingsTitle;
}

/*----------------------------------------------------------------------------------------*/
/* The camera: the Menu level's camera target goes to one waypoint per page, by rules
   "If IsInComport(<menu actor>, <page behaviour>) Then <waypoint>" of its behaviour, and the
   camera of the waypoint's zone takes over. The page takes the options page's view (as the
   control page, which has no rule of its own): a copy of that rule for the page's behaviour,
   right after it. */

/* The node of the behaviour tested by a condition IsInComport at lNode (its second argument) */
static long fn_lTestedComport(AI_tdstNodeInterpret *p_stTree, long lNode)
{
    long lArg = fn_lEndOfArgument(p_stTree, lNode + 2, (unsigned char)(p_stTree[lNode].ucDepth + 1));

    if (M_IsTheEndOfTree(p_stTree + lArg) || p_stTree[lArg].ucDepth != p_stTree[lNode].ucDepth + 1
        || p_stTree[lArg].eType != E_ti_ComportRef)
        return -1;
    return lArg;
}

/* The comport test of p_stOptions in the tree, -1 if none */
static long fn_lFindComportTest(AI_tdstNodeInterpret *p_stTree, AI_tdstComport *p_stOptions)
{
    long l, lArg;

    for (l = 0; !M_IsTheEndOfTree(p_stTree + l); l++)
    {
        if (p_stTree[l].eType == E_ti_Condition && M_eCondIdInterpret(&p_stTree[l]) == eCond_IsInComport
            && (lArg = fn_lTestedComport(p_stTree, l)) >= 0 && p_stTree[lArg].uParam.pComport == p_stOptions)
            return lArg;
    }
    return -1;
}

/* TRUE once the rule is in the behaviour of the actor that tests p_stOptions */
static ACP_tdxBool fn_bPatchCameraTarget(tdstPage *p_stPage, HIE_tdstSuperObject *p_stSO, AI_tdstComport *p_stOptions)
{
    HIE_tdstSuperObject *p_stChild;

    if (p_stSO == NULL)
        return FALSE;
    if (p_stSO->ulTypeOfLinkedObject == HIE_C_ulActor && p_stSO->hLinkedObject.p_Void != NULL)
    {
        tdstEngineObject *p_stObject = (tdstEngineObject *)p_stSO->hLinkedObject.p_Void;
        AI_tdstBrain *p_stBrain = (AI_tdstBrain *)p_stObject->h_Brain;

        if (p_stBrain != NULL && p_stBrain->p_stMind != NULL && p_stBrain->p_stMind->p_stAIModel != NULL
            && p_stBrain->p_stMind->p_stAIModel->p_stScriptAIIntell != NULL)
        {
            AI_tdstScriptAI *p_stIntell = p_stBrain->p_stMind->p_stAIModel->p_stScriptAIIntell;
            unsigned long c;
            unsigned char r;

            for (c = 0; c < p_stIntell->ulNbComport; c++)
            {
                AI_tdstComport *p_stComport = (AI_tdstComport *)p_stIntell->p_stComport + c;

                for (r = 0; r < p_stComport->ucNbRules; r++)
                {
                    AI_tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret, *p_stCopy;
                    long lArg = fn_lFindComportTest(p_stTree, p_stOptions), lNb;

                    if (lArg < 0)
                        continue;
                    if (p_stComport->ucNbRules >= C_lMaxCameraRules)
                        return TRUE;
                    lNb = fn_lTreeLength(p_stTree);
                    if ((p_stCopy = fn_p_stNewTree(lNb)) == NULL)
                        return TRUE;
                    fn_vCopyNodes(p_stCopy, p_stTree, lNb, 0);
                    p_stCopy[lArg].uParam.pComport = &p_stPage->stComport;
                    memcpy(p_stPage->a_stCameraRules, p_stComport->p_stRules, (size_t)(r + 1) * sizeof(AI_tdstTreeInterpret));
                    p_stPage->a_stCameraRules[r + 1].p_stNodeInterpret = p_stCopy;
                    memcpy(p_stPage->a_stCameraRules + r + 2, p_stComport->p_stRules + r + 1,
                           (size_t)(p_stComport->ucNbRules - r - 1) * sizeof(AI_tdstTreeInterpret));
                    p_stComport->p_stRules = p_stPage->a_stCameraRules;
                    p_stComport->ucNbRules++;
                    return TRUE;
                }
            }
        }
    }
    for (p_stChild = p_stSO->hFirstElementDyn; p_stChild != NULL; p_stChild = p_stChild->hNextBrotherDyn)
    {
        if (fn_bPatchCameraTarget(p_stPage, p_stChild, p_stOptions))
            return TRUE;
    }
    return FALSE;
}

/*----------------------------------------------------------------------------------------*/
/* The control page setup: the Then block holding texts 0x175 and 0x176 */
static ACP_tdxBool fn_bFindPageSetup(AI_tdstScriptAI *p_stIntell, AI_tdstComport **p_p_stComport, unsigned char *p_ucRule,
                                     long *p_lBegin, long *p_lEnd)
{
    unsigned long c;
    unsigned char r;

    for (c = 0; c < p_stIntell->ulNbComport; c++)
    {
        AI_tdstComport *p_stComport = (AI_tdstComport *)p_stIntell->p_stComport + c;
        for (r = 0; r < p_stComport->ucNbRules; r++)
        {
            AI_tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret;
            long l = fn_lFindNode(p_stTree, 0, E_ti_TextRef, C_hTextCalibration);
            long lBegin, lEnd, k;

            if (l < 0 || !fn_bFindThenBlock(p_stTree, l, &lBegin, &lEnd))
                continue;
            k = fn_lFindNode(p_stTree, lBegin, E_ti_TextRef, C_hTextControl);
            if (k < 0 || k >= lEnd)
                continue;
            *p_p_stComport = p_stComport;
            *p_ucRule = r;
            *p_lBegin = lBegin;
            *p_lEnd = lEnd;
            return TRUE;
        }
    }
    return FALSE;
}

static ACP_tdxBool fn_bAddConfirmRule(tdstPage *p_stPage, AI_tdstNodeInterpret *p_stConfirm, long lBegin,
                                      AI_tdstNodeInterpret *p_stSetup, long lSetup, AI_tdstScriptAI *p_stIntell,
                                      char *szRefresh);

/* The rule's frozen wait (meta action TIME_FrozenWait), -1 if none */
static long fn_lFindFrozenWait(AI_tdstNodeInterpret *p_stTree)
{
    long l;

    for (l = 0; !M_IsTheEndOfTree(p_stTree + l); l++)
    {
        if (p_stTree[l].eType == E_ti_MetaAction && M_eMetaActionIdInterpret(&p_stTree[l]) == eMetaAction_FrozenWait)
            return l;
    }
    return -1;
}

/* Whether the statements before lCall in its block wait (frozen wait) */
static ACP_tdxBool fn_bWaitsBefore(AI_tdstNodeInterpret *p_stTree, long lCall)
{
    long l;

    for (l = lCall - 1; l >= 0 && p_stTree[l].ucDepth >= p_stTree[lCall].ucDepth; l--)
    {
        if (p_stTree[l].ucDepth == p_stTree[lCall].ucDepth && p_stTree[l].eType == E_ti_MetaAction
            && M_eMetaActionIdInterpret(&p_stTree[l]) == eMetaAction_FrozenWait)
            return TRUE;
    }
    return FALSE;
}

/* A page's way back, made from the back rule p_stRule of the page it was copied from:
   If <back> Then { <its frozen wait>; <the setup of p_stTo, cursor on entry lSelected> }.
   The wait runs over the frames of the press, as in the original's way back, so the page gone
   back to does not take the same press. NULL without the expected nodes or memory. */
static AI_tdstNodeInterpret *fn_p_stNewBackRule(AI_tdstNodeInterpret *p_stRule, tdstPage *p_stTo, long lSelected,
                                                AI_tdstNodeInterpret *p_stSetup, long lSetup, AI_tdstScriptAI *p_stIntell)
{
    long lWait = fn_lFindFrozenWait(p_stRule), lWaitEnd, l;
    AI_tdstNodeInterpret *p_stNew;

    if (lWait < 4 || p_stRule[0].eType != E_ti_KeyWord || M_eKeyWordIdInterpret(&p_stRule[0]) != eKeyWord_If
        || p_stRule[3].eType != E_ti_KeyWord || M_eKeyWordIdInterpret(&p_stRule[3]) != eKeyWord_Then)
        return NULL;
    lWaitEnd = fn_lEndOfArgument(p_stRule, lWait + 1, p_stRule[lWait].ucDepth);
    if ((p_stNew = fn_p_stNewTree(4 + (lWaitEnd - lWait) + lSetup + M_lPageExtraNodes(p_stTo) + 1)) == NULL)
        return NULL;
    fn_vCopyNodes(p_stNew, p_stRule, 4, 0);
    fn_vCopyNodes(p_stNew + 4, p_stRule + lWait, lWaitEnd - lWait, (int)p_stRule[3].ucDepth + 1 - (int)p_stRule[lWait].ucDepth);
    l = 4 + (lWaitEnd - lWait);
    l += fn_lCopyPageSetup(p_stTo, p_stNew + l, p_stSetup, lSetup, (unsigned char)(p_stRule[3].ucDepth + 1), p_stIntell, lSelected);
    p_stNew[l] = p_stRule[fn_lTreeLength(p_stRule) - 1];   /* end of tree */
    return p_stNew;
}

/* A way out of page p_stFrom: a rule that waits (frozen wait) and changes to another
   behaviour of the actor (the options page has two, one per back key: to the main menu with
   its setup, and to the behaviour that leaves the options) */
static ACP_tdxBool fn_bIsWayOut(AI_tdstNodeInterpret *p_stTree, AI_tdstComport *p_stFrom, AI_tdstScriptAI *p_stIntell)
{
    AI_tdstComport *p_stFirst = (AI_tdstComport *)p_stIntell->p_stComport;
    long l;

    if (fn_lFindFrozenWait(p_stTree) < 0)
        return FALSE;
    for (l = 0; !M_IsTheEndOfTree(p_stTree + l); l++)
    {
        if (p_stTree[l].eType == E_ti_ComportRef && p_stTree[l].uParam.pComport != p_stFrom
            && p_stTree[l].uParam.pComport >= p_stFirst && p_stTree[l].uParam.pComport < p_stFirst + p_stIntell->ulNbComport)
            return TRUE;
    }
    return FALSE;
}

/*----------------------------------------------------------------------------------------*/
/* A page opened by its entry on page p_stParent (the Graphics page from the Port Options
   page, docs/PLAN.md "Vulkan renderer" VK3; the Lighting page from the Graphics page, V4d):
   the options page's rules, its ways out (fn_bIsWayOut) made ways back to p_stParent with the
   cursor on the page's entry, and the page's confirm rule. Made before p_stParent's confirm
   rule: without the expected nodes the page has no behaviour, and its entry keeps
   p_stParent (fn_bAddConfirmRule). */
static void fn_vPatchSubPage(tdstPage *p_stPage, tdstPage *p_stParent, AI_tdstScriptAI *p_stIntell,
                             AI_tdstComport *p_stOptions, unsigned char ucConfirmRule, AI_tdstNodeInterpret *p_stConfirm,
                             long lBegin, AI_tdstNodeInterpret *p_stSetup, long lSetup)
{
    AI_tdstNodeInterpret *p_stNew;
    unsigned char r, ucNbRules = 0;
    long lEntry, lNb;

    p_stPage->stComport.ucNbRules = 0;
    for (lEntry = 1; lEntry <= p_stParent->lNbEntries; lEntry++)
    {
        if (p_stParent->a_stEntries[lEntry - 1].p_stSubPage == p_stPage)
            break;
    }
    if (lEntry > p_stParent->lNbEntries || p_stOptions->ucNbRules > C_lMaxPageRules)
        return;
    p_stPage->stComport.p_stRules = p_stPage->a_stRules;
    p_stPage->stComport.p_stSchedule = NULL;
    for (r = 0; r < p_stOptions->ucNbRules; r++)
    {
        AI_tdstNodeInterpret *p_stRule = p_stOptions->p_stRules[r].p_stNodeInterpret;

        if (r == ucConfirmRule)
            continue;
        if (fn_bIsWayOut(p_stRule, p_stOptions, p_stIntell))
        {
            if ((p_stNew = fn_p_stNewBackRule(p_stRule, p_stParent, lEntry, p_stSetup, lSetup, p_stIntell)) == NULL)
                return;
        }
        else
        {
            lNb = fn_lTreeLength(p_stRule);
            if ((p_stNew = fn_p_stNewTree(lNb)) == NULL)
                return;
            fn_vCopyNodes(p_stNew, p_stRule, lNb, 0);
            fn_vPatchTexts(p_stNew);
        }
        p_stPage->a_stRules[ucNbRules++].p_stNodeInterpret = p_stNew;
    }
    p_stPage->stComport.ucNbRules = ucNbRules;
    if (!fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, NULL))
    {
        p_stPage->stComport.ucNbRules = 0;
        return;
    }
    fn_bPatchCameraTarget(p_stPage, gp_stDynamicWorld, p_stOptions);
}

#if defined(USE_SDL)
/*----------------------------------------------------------------------------------------*/
/* The pad page (docs/PLAN.md "Pad customisation"). The control page's behaviour (the menu
   actor's behaviour the options page's control setup changes to) chooses in its confirm
   rule "If <selected entry> = 1 Then <calibration screen setup>". The control page gets a
   second entry, the pad page's (both control setups: from the options page and back from
   the calibration screen), and its confirm rule "If <selected entry> = 2 Then <pad page
   setup>". The pad page's behaviour: the control page's rules, its way back to the options
   page made a way back to the control page (cursor on the pad page's entry), and the
   page's confirm rule. */

/* "If <selected entry> = lValue Then" with its Then at lThen */
static ACP_tdxBool fn_bIsChoice(AI_tdstNodeInterpret *p_stTree, long lThen, long lValue)
{
    return (ACP_tdxBool)(lThen >= 4
        && p_stTree[lThen - 4].eType == E_ti_KeyWord && M_eKeyWordIdInterpret(&p_stTree[lThen - 4]) == eKeyWord_If
        && p_stTree[lThen - 3].eType == E_ti_Condition
        && p_stTree[lThen - 2].eType == E_ti_DsgVarRef
        && (unsigned long)M_lDsgVarIdInterpret(&p_stTree[lThen - 2]) == gs_ulDsgSelected
        && p_stTree[lThen - 1].eType == E_ti_Constant && p_stTree[lThen - 1].uParam.lValue == lValue
        && p_stTree[lThen].eType == E_ti_KeyWord && M_eKeyWordIdInterpret(&p_stTree[lThen]) == eKeyWord_Then);
}

/* The control page's confirm rule: the rule with the calibration screen's text in a block
   "If <selected entry> = 1 Then"; *p_lChoice its If */
static ACP_tdxBool fn_bFindControlConfirm(AI_tdstScriptAI *p_stIntell, AI_tdstComport **p_p_stControl,
                                          unsigned char *p_ucRule, long *p_lChoice)
{
    unsigned long c;
    unsigned char r;

    for (c = 0; c < p_stIntell->ulNbComport; c++)
    {
        AI_tdstComport *p_stComport = (AI_tdstComport *)p_stIntell->p_stComport + c;

        for (r = 0; r < p_stComport->ucNbRules; r++)
        {
            AI_tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret;
            long l = fn_lFindNode(p_stTree, 0, E_ti_TextRef, C_hTextCalibrationHelp);
            long lBegin, lEnd;

            while (l > 0 && fn_bFindThenBlock(p_stTree, l, &lBegin, &lEnd))
            {
                if (fn_bIsChoice(p_stTree, lBegin - 1, 1))
                {
                    *p_p_stControl = p_stComport;
                    *p_ucRule = r;
                    *p_lChoice = lBegin - 5;
                    return TRUE;
                }
                l = lBegin - 1;
            }
        }
    }
    return FALSE;
}

/* The rule of the comport whose tree changes to behaviour p_stTo, -1 if none */
static long fn_lFindRuleTo(AI_tdstComport *p_stComport, AI_tdstComport *p_stTo)
{
    unsigned char r;
    long l;

    for (r = 0; r < p_stComport->ucNbRules; r++)
    {
        AI_tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret;

        for (l = 0; !M_IsTheEndOfTree(p_stTree + l); l++)
        {
            if (p_stTree[l].eType == E_ti_ComportRef && p_stTree[l].uParam.pComport == p_stTo)
                return r;
        }
    }
    return -1;
}

/* Every control page setup (a Then block with texts 0x175 and 0x176) gets the pad page's
   entry */
static void fn_vAddControlEntry(AI_tdstScriptAI *p_stIntell)
{
    unsigned long c;
    unsigned char r;

    for (c = 0; c < p_stIntell->ulNbComport; c++)
    {
        AI_tdstComport *p_stComport = (AI_tdstComport *)p_stIntell->p_stComport + c;

        for (r = 0; r < p_stComport->ucNbRules; r++)
        {
            AI_tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret, *p_stNew;
            long l = fn_lFindNode(p_stTree, 0, E_ti_TextRef, C_hTextCalibration);
            long lBegin, lEnd, lNb, lNew, k;

            if (l < 0 || !fn_bFindThenBlock(p_stTree, l, &lBegin, &lEnd))
                continue;
            k = fn_lFindNode(p_stTree, lBegin, E_ti_TextRef, C_hTextControl);
            if (k < 0 || k >= lEnd)
                continue;
            lNb = fn_lTreeLength(p_stTree);
            if ((p_stNew = fn_p_stNewTree(lNb + M_lPageExtraNodes(&gs_stControl))) == NULL)
                return;
            fn_vCopyNodes(p_stNew, p_stTree, lBegin, 0);
            lNew = fn_lCopyPageSetup(&gs_stControl, p_stNew + lBegin, p_stTree + lBegin, lEnd - lBegin,
                                     p_stTree[lBegin].ucDepth, p_stIntell, 1);
            fn_vCopyNodes(p_stNew + lBegin + lNew, p_stTree + lEnd, lNb - lEnd, 0);
            p_stComport->p_stRules[r].p_stNodeInterpret = p_stNew;
        }
    }
}

/* p_stConfirm, lBegin, p_stSetup, lSetup: the options page's confirm rule and its control
   setup, as fn_vPatchMenuModel found them */
static void fn_vPatchPadPage(AI_tdstScriptAI *p_stIntell, AI_tdstComport *p_stOptions, AI_tdstNodeInterpret *p_stConfirm,
                             long lBegin, AI_tdstNodeInterpret *p_stSetup, long lSetup)
{
    tdstPage *p_stPage = &gs_stPadButtons;
    AI_tdstComport *p_stControl;
    AI_tdstNodeInterpret *p_stControlConfirm, *p_stBranch, *p_stNew;
    unsigned char ucConfirmRule, r;
    long lChoice, lBack, lNb, l;

    if (!fn_bFindControlConfirm(p_stIntell, &p_stControl, &ucConfirmRule, &lChoice)
        || (lBack = fn_lFindRuleTo(p_stControl, p_stOptions)) < 0 || p_stControl->ucNbRules > C_lMaxPageRules)
        return;

    /* the control page's two setups first: the trees made below have their own */
    fn_vAddControlEntry(p_stIntell);

    /* the pad page's behaviour */
    p_stPage->stComport.p_stRules = p_stPage->a_stRules;
    p_stPage->stComport.p_stSchedule = NULL;
    p_stPage->stComport.ucNbRules = 0;
    for (r = 0; r < p_stControl->ucNbRules; r++)
    {
        AI_tdstNodeInterpret *p_stRule = p_stControl->p_stRules[r].p_stNodeInterpret;

        if (r == ucConfirmRule)
            continue;
        if (r == (unsigned char)lBack)
        {
            /* back to the control page, the cursor on the pad page's entry */
            if ((p_stNew = fn_p_stNewBackRule(p_stRule, &gs_stControl, 2, p_stSetup, lSetup, p_stIntell)) == NULL)
                return;
        }
        else
        {
            lNb = fn_lTreeLength(p_stRule);
            if ((p_stNew = fn_p_stNewTree(lNb)) == NULL)
                return;
            fn_vCopyNodes(p_stNew, p_stRule, lNb, 0);
        }
        p_stPage->a_stRules[p_stPage->stComport.ucNbRules++].p_stNodeInterpret = p_stNew;
    }
    /* the confirm rule starts a line's wait for its button; the rule without condition after
       it draws the page again when the wait is over */
    if (!fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, NULL)
        || !fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, C_szActionPadRefresh))
        return;
    fn_bPatchCameraTarget(p_stPage, gp_stDynamicWorld, p_stOptions);

    /* the control page's confirm rule: "If <selected entry> = 2 Then <pad page setup>" last */
    p_stControlConfirm = p_stControl->p_stRules[ucConfirmRule].p_stNodeInterpret;
    lNb = fn_lTreeLength(p_stControlConfirm);
    if ((p_stNew = fn_p_stNewTree(lNb + 5 + lSetup + M_lPageExtraNodes(p_stPage))) == NULL)
        return;
    fn_vCopyNodes(p_stNew, p_stControlConfirm, lNb - 1, 0);
    p_stBranch = p_stNew + lNb - 1;
    fn_vCopyNodes(p_stBranch, p_stControlConfirm + lChoice, 5, 0);
    p_stBranch[3].uParam.lValue = 2;
    l = 5 + fn_lCopyPageSetup(p_stPage, p_stBranch + 5, p_stSetup, lSetup,
                              (unsigned char)(p_stControlConfirm[lChoice].ucDepth + 1), p_stIntell, 1);
    p_stBranch[l] = p_stControlConfirm[lNb - 1];   /* end of tree */
    p_stControl->p_stRules[ucConfirmRule].p_stNodeInterpret = p_stNew;
}
#endif /* USE_SDL */

/* The page's confirm rule, made from the options page's p_stConfirm (its first nodes: If,
   the button condition and its button, Then; the control page setup's choice at lBegin - 5):
   one entry: If <confirm> Then { 0x171 <action>; <page setup> }; more: each in the setup's
   choice "If <selected entry> = n Then", with the cursor on that entry; an entry that opens a
   page waits first with the options page's frozen wait (its node after Then), as the
   original's pages do when they change, so the page opened does not take the same press. With szRefresh, the
   same without the button test (every frame), 0x171 called with szRefresh: the procedure
   skips the setup unless the page is to be drawn again */
static ACP_tdxBool fn_bAddConfirmRule(tdstPage *p_stPage, AI_tdstNodeInterpret *p_stConfirm, long lBegin,
                                      AI_tdstNodeInterpret *p_stSetup, long lSetup, AI_tdstScriptAI *p_stIntell,
                                      char *szRefresh)
{
    long lChoice = (p_stPage->lNbEntries > 1) ? 5 : 0;
    long lExtra = M_lPageExtraNodes(p_stPage), lEntry;
    long lWait = fn_lFindFrozenWait(p_stConfirm), lNbWait = 0;
    AI_tdstNodeInterpret *p_stRule;
    unsigned char ucStatement = (unsigned char)(szRefresh != NULL ? p_stConfirm[0].ucDepth : p_stConfirm[3].ucDepth + 1);
    long l = (szRefresh != NULL) ? 0 : 4;

    /* room for the largest page set up: the page's own or one an entry opens */
    for (lEntry = 0; lEntry < p_stPage->lNbEntries; lEntry++)
    {
        if (p_stPage->a_stEntries[lEntry].p_stSubPage != NULL && M_lPageExtraNodes(p_stPage->a_stEntries[lEntry].p_stSubPage) > lExtra)
            lExtra = M_lPageExtraNodes(p_stPage->a_stEntries[lEntry].p_stSubPage);
    }
    if (lWait >= 4 && lWait < lBegin)
        lNbWait = fn_lEndOfArgument(p_stConfirm, lWait + 1, p_stConfirm[lWait].ucDepth) - lWait;
    p_stRule = fn_p_stNewTree(4 + p_stPage->lNbEntries * (lChoice + 2 + lNbWait + lSetup + lExtra) + 1);
    if (p_stRule == NULL || p_stPage->stComport.ucNbRules >= C_lMaxPageRules)
        return FALSE;
    fn_vCopyNodes(p_stRule, p_stConfirm, l, 0);
    for (lEntry = 1; lEntry <= p_stPage->lNbEntries; lEntry++)
    {
        unsigned char ucDepth = ucStatement;
        tdstPage *p_stTarget = p_stPage->a_stEntries[lEntry - 1].p_stSubPage;
        long lSelected = 1;

        /* a page whose behaviour could not be made: the entry keeps its own page */
        if (szRefresh != NULL || p_stTarget == NULL || p_stTarget->stComport.ucNbRules == 0)
        {
            p_stTarget = p_stPage;
            lSelected = lEntry;
        }

        if (lChoice > 0)
        {
            fn_vCopyNodes(p_stRule + l, p_stConfirm + lBegin - 5, 5, (int)ucStatement - (int)p_stConfirm[lBegin - 5].ucDepth);
            p_stRule[l + 3].uParam.lValue = lEntry;
            l += 5;
            ucDepth = (unsigned char)(ucStatement + 1);
        }
        p_stRule[l] = p_stSetup[0];
        p_stRule[l].eType = E_ti_Procedure;
        M_eProcedureIdInterpret(&p_stRule[l]) = C_ulProcShellExecute;
        p_stRule[l].ucDepth = ucDepth;
        p_stRule[l + 1] = p_stRule[l];
        p_stRule[l + 1].eType = E_ti_String;
        p_stRule[l + 1].uParam.szString = (szRefresh != NULL) ? szRefresh : p_stPage->a_stEntries[lEntry - 1].szAction;
        p_stRule[l + 1].ucDepth = (unsigned char)(ucDepth + 1);
        l += 2;
        if (p_stTarget != p_stPage && lNbWait > 0)
        {
            fn_vCopyNodes(p_stRule + l, p_stConfirm + lWait, lNbWait, (int)ucDepth - (int)p_stConfirm[lWait].ucDepth);
            l += lNbWait;
        }
        l += fn_lCopyPageSetup(p_stTarget, p_stRule + l, p_stSetup, lSetup, ucDepth, p_stIntell, lSelected);
    }
    p_stRule[l] = p_stConfirm[fn_lTreeLength(p_stConfirm) - 1];   /* end of tree */
    p_stPage->a_stRules[p_stPage->stComport.ucNbRules++].p_stNodeInterpret = p_stRule;
    return TRUE;
}

static void fn_vPatchMenuModel(AI_tdstScriptAI *p_stIntell)
{
    tdstPage *p_stPage = &gs_stPortOptions;
    AI_tdstComport *p_stOptions;
    AI_tdstNodeInterpret *p_stConfirm, *p_stSetup;
    unsigned char ucConfirmRule, r;
    long lBegin, lEnd, lSetup, lNb, lWait, lNbWait;
    unsigned long c;

    /* more entries than the original's pages have room for: the entry stays the website */
    if (p_stPage->lNbEntries > C_lMaxEntries)
        return;

    /* the page setup to copy, in the options page's confirm rule (its first nodes: If, the
       button condition and its button, Then) */
    if (!fn_bFindPageSetup(p_stIntell, &p_stOptions, &ucConfirmRule, &lBegin, &lEnd))
        return;
    p_stConfirm = p_stOptions->p_stRules[ucConfirmRule].p_stNodeInterpret;
    if (p_stConfirm[0].eType != E_ti_KeyWord || M_eKeyWordIdInterpret(&p_stConfirm[0]) != eKeyWord_If
        || p_stConfirm[3].eType != E_ti_KeyWord || M_eKeyWordIdInterpret(&p_stConfirm[3]) != eKeyWord_Then
        || p_stOptions->ucNbRules > C_lMaxPageRules)
        return;
    if (!fn_bReadPageLayout(p_stPage, p_stConfirm, lBegin, lEnd))
        return;
    p_stSetup = p_stConfirm + lBegin;
    lSetup = lEnd - lBegin;
    /* the pages opened from others, each before the page it is opened from */
    fn_vPatchSubPage(&gs_stLighting, &gs_stGraphics, p_stIntell, p_stOptions, ucConfirmRule, p_stConfirm, lBegin,
                     p_stSetup, lSetup);
    fn_vPatchSubPage(&gs_stGraphics, &gs_stPortOptions, p_stIntell, p_stOptions, ucConfirmRule, p_stConfirm, lBegin,
                     p_stSetup, lSetup);

    /* the page behaviour: the options page's other rules (its way back to the main menu),
       then: If <confirm> Then { 0x171 <action>; <page setup> } */
    p_stPage->stComport.p_stRules = p_stPage->a_stRules;
    p_stPage->stComport.p_stSchedule = NULL;
    p_stPage->stComport.ucNbRules = 0;
    for (r = 0; r < p_stOptions->ucNbRules; r++)
    {
        AI_tdstNodeInterpret *p_stRule = p_stOptions->p_stRules[r].p_stNodeInterpret, *p_stCopy;

        if (r == ucConfirmRule)
            continue;
        lNb = fn_lTreeLength(p_stRule);
        if ((p_stCopy = fn_p_stNewTree(lNb)) == NULL)
            return;
        fn_vCopyNodes(p_stCopy, p_stRule, lNb, 0);
        fn_vPatchAffectConstant(p_stCopy, lNb, gs_ulDsgSelected, C_lEntryOptions, C_lEntryWebsite);
        fn_vPatchTexts(p_stCopy);
        p_stPage->a_stRules[p_stPage->stComport.ucNbRules++].p_stNodeInterpret = p_stCopy;
    }
    if (!fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, NULL))
        return;
    fn_bPatchCameraTarget(p_stPage, gp_stDynamicWorld, p_stOptions);

    /* the website calls: the page setup instead. FIX(BUGS.md#18): a call whose branch does
       not wait (the pause menu's) gets the options page's frozen wait first, as the entries
       that open a page (fn_bAddConfirmRule): else the same press reaches the page's entry 1 */
    lWait = fn_lFindFrozenWait(p_stConfirm);
    lNbWait = (lWait >= 4 && lWait < lBegin) ? fn_lEndOfArgument(p_stConfirm, lWait + 1, p_stConfirm[lWait].ucDepth) - lWait : 0;
    for (c = 0; c < p_stIntell->ulNbComport; c++)
    {
        AI_tdstComport *p_stComport = (AI_tdstComport *)p_stIntell->p_stComport + c;
        for (r = 0; r < p_stComport->ucNbRules; r++)
        {
            AI_tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret, *p_stNew;
            long lCall = fn_lFindWebsiteCall(p_stTree);

            if (lCall >= 0)
            {
                lNb = fn_lTreeLength(p_stTree);
                long lNew = fn_bWaitsBefore(p_stTree, lCall) ? 0 : lNbWait;

                if ((p_stNew = fn_p_stNewTree(lNb - 2 + lNew + lSetup + M_lPageExtraNodes(p_stPage))) == NULL)
                    return;
                fn_vCopyNodes(p_stNew, p_stTree, lCall, 0);
                if (lNew > 0)
                    fn_vCopyNodes(p_stNew + lCall, p_stConfirm + lWait, lNew, (int)p_stTree[lCall].ucDepth - (int)p_stConfirm[lWait].ucDepth);
                lNew += fn_lCopyPageSetup(p_stPage, p_stNew + lCall + lNew, p_stSetup, lSetup, p_stTree[lCall].ucDepth, p_stIntell, 1);
                fn_vCopyNodes(p_stNew + lCall + lNew, p_stTree + lCall + 2, lNb - lCall - 2, 0);
                p_stComport->p_stRules[r].p_stNodeInterpret = p_stNew;
            }
            fn_vPatchTexts(p_stComport->p_stRules[r].p_stNodeInterpret);
        }
        if (p_stComport->p_stSchedule != NULL)
            fn_vPatchTexts(p_stComport->p_stSchedule->p_stNodeInterpret);
    }
#if defined(USE_SDL)
    fn_vPatchPadPage(p_stIntell, p_stOptions, p_stConfirm, lBegin, p_stSetup, lSetup);
#endif /* USE_SDL */
    fn_vWriteEntryStates();
}

/*----------------------------------------------------------------------------------------*/
/* The menu actor: the one whose behaviours call procedure 0x171 with a web address */
static AI_tdstScriptAI *fn_p_stFindMenuModel(HIE_tdstSuperObject *p_stSO)
{
    HIE_tdstSuperObject *p_stChild;
    AI_tdstScriptAI *p_stFound;

    if (p_stSO == NULL)
        return NULL;
    if (p_stSO->ulTypeOfLinkedObject == HIE_C_ulActor && p_stSO->hLinkedObject.p_Void != NULL)
    {
        tdstEngineObject *p_stObject = (tdstEngineObject *)p_stSO->hLinkedObject.p_Void;
        AI_tdstBrain *p_stBrain = (AI_tdstBrain *)p_stObject->h_Brain;

        if (p_stBrain != NULL && p_stBrain->p_stMind != NULL && p_stBrain->p_stMind->p_stAIModel != NULL)
        {
            AI_tdstScriptAI *p_stIntell = p_stBrain->p_stMind->p_stAIModel->p_stScriptAIIntell;
            unsigned long c;
            unsigned char r;

            for (c = 0; p_stIntell != NULL && c < p_stIntell->ulNbComport; c++)
            {
                AI_tdstComport *p_stComport = (AI_tdstComport *)p_stIntell->p_stComport + c;
                for (r = 0; r < p_stComport->ucNbRules; r++)
                {
                    if (fn_lFindWebsiteCall(p_stComport->p_stRules[r].p_stNodeInterpret) >= 0)
                        return p_stIntell;
                }
            }
        }
    }
    for (p_stChild = p_stSO->hFirstElementDyn; p_stChild != NULL; p_stChild = p_stChild->hNextBrotherDyn)
    {
        if ((p_stFound = fn_p_stFindMenuModel(p_stChild)) != NULL)
            return p_stFound;
    }
    return NULL;
}

void GAM_fn_vAdvancedSettingsAfterLoad(void)
{
    AI_tdstScriptAI *p_stIntell;

    fn_vReadDreamcastLevels();
#if defined(RAYMAN2_WIDESCREEN)
    fn_vReadWidescreen();
#endif /* RAYMAN2_WIDESCREEN */
#if defined(RAYMAN2_RUMBLE)
    fn_vReadRumble();
#endif /* RAYMAN2_RUMBLE */
#if defined(RAYMAN2_HIGH_FRAMERATE)
    fn_vReadVSync();
#endif /* RAYMAN2_HIGH_FRAMERATE */
    fn_vReadQuality();
    /* the trees of the previous Menu level went with its memory */
    fn_vFreeTrees();
#ifdef RAYMAN2_REGRESS
    /* the regression scenarios keep the original menu; R2_REGRESS_ADVSET=1 tests the page */
    if (REGRESS_fn_bActive() && (getenv("R2_REGRESS_ADVSET") == NULL || strcmp(getenv("R2_REGRESS_ADVSET"), "1") != 0))
        return;
#endif /* RAYMAN2_REGRESS */
    if ((p_stIntell = fn_p_stFindMenuModel(gp_stDynamicWorld)) != NULL)
        fn_vPatchMenuModel(p_stIntell);
}

#endif /* RAYMAN2_ADVANCED_SETTINGS */
