/*
 =======================================================================================
  Name        : GAM_advset.c
  Description : "Port Options" page (the fork's settings; first named "Advanced Settings")
                in place of the main menu's website entry
                (docs/PLAN.md "Advanced settings and Dreamcast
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
  The settings are a table (gs_a_stSettings): text, ubi.ini key, values, get and set. A page's
  entries are a table too (gs_a_stEntries), one row per setting and page it opens: the setup's
  entry 1 statements repeated for the others, their lines spread over the room the original's
  pages use, and the confirm rule chooses the action by the selected entry, as the options
  page's own confirm rule chooses its page ("If dsgvar = n Then"). An entry whose setting
  cannot be used now is inactive (state 1): the copied setups' state constants are written
  again after each action (fn_vWriteEntryStates), before the setup draws the page.
  The Menu level has two models of the menu actor whose design variables are numbered
  differently: the selected entry is read from the setup's choice in the options page's
  confirm rule ("If dsgvar = 2 Then"), the entry states from the setup (the array whose line 0
  is the title).
  Trees are copied, never moved: depth alone delimits a node's arguments
  (fn_p_stSkipThisArgument). Without the expected nodes nothing is changed and the entry
  stays the website.
 =======================================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AI.h"
#include "AI/AITools.h"
#include "AI/AI_Struc.h"
#include "AI/EnumType.h"
#include "AI/EnumKey.h"
#include "AI/StrIntel.h"
#include "GAM.h"
#include "GAM/GAM_advset.h"
#include "GLI/Specif/PC_DisplayMode.h"
#ifdef USE_GLI_VK
#include "GLI/Specif/GLI_Drivers.h"
#endif /* USE_GLI_VK */
#include "GLI/GLD.h"
#include "SPO.h"
#include "GLI/GLI_ratio.h"
#include "GAM/Basic.h"
#include "GAM/Specif/Rumble.h"
#include "IPT/Specif/sdl_ipt.h"
#ifdef RAYMAN2_REGRESS
#include "app/regress.h"
#endif /* RAYMAN2_REGRESS */

/* ubi.ini section of the original's Language key */
#define C_szIniSection          "RAYMAN2"
/* the Dreamcast data folder in the game folder, as on the disc */
#define C_szDreamcastFix        "DCDATA/FIX.DAT"
/* strings of procedure 0x171 in the pages' confirm rules that open a page (the settings' own:
   gs_a_stSettings) */
#define C_szActionDisplay       "R2:AdvancedSettings:Display"
#ifdef USE_GLI_VK
#define C_szActionGraphics      "R2:AdvancedSettings:Graphics"
/* the Graphics page's rule without condition (each frame): drawn again once the renderer has changed */
#define C_szActionRendererRefresh "R2:AdvancedSettings:RendererRefresh"
#ifdef RAYMAN2_MODERN
#define C_szActionModernPage    "R2:AdvancedSettings:ModernPage"
#endif /* RAYMAN2_MODERN */
/* the renderers' names in ubi.ini (GLI/Specif/GLI_Drivers.h) */
#define C_szDllFileGL3          "GliGL3"
#define C_szDllFileVK           "GliVK"
#endif /* USE_GLI_VK */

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

#define C_lNbPages              5       /* the pages with a behaviour of their own */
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
#define C_lNbLanguages  ((long)(sizeof(gs_a_szTitle) / sizeof(gs_a_szTitle[0])))

/* the menu model's design variables (fn_bReadPageLayout) */
static unsigned long gs_ulDsgSelected;      /* selected entry */
static unsigned long gs_ulDsgEntryState;    /* entry states */
static unsigned long gs_ulDsgNbLines;       /* number of lines, the title included */
static unsigned long gs_a_ulDsgLine[2];     /* the lines of the entries and of the cursor */
static long gs_lNbDsgLine;
static unsigned long gs_ulDsgLastLine;      /* the cursor's last line (first model only) */
static ACP_tdxBool gs_bDsgLastLine;

/* the Display page: its entry on the Port Options page and its title */
static char gs_szActionDisplay[] = C_szActionDisplay;
static char *const gs_a_szDisplayTitle[] =
{
    "/C:DISPLAY",
    "/C:AFFICHAGE",
    "/C:PANTALLA",
    "/C:SCHERMO",
    "/C:ANZEIGE"
};
#ifdef USE_GLI_VK
/* the Graphics page: its entry on the Port Options page and its title */
static char gs_szActionGraphics[] = C_szActionGraphics;
static char *const gs_a_szGraphicsTitle[] =
{
    "/C:GRAPHICS",
    "/C:GRAPHISMES",
    "/C:GR\xE1" "FICOS",
    "/C:GRAFICA",
    "/C:GRAFIK"
};
#ifdef RAYMAN2_MODERN
/* the Modern graphics page: its entry on the Port Options page and its title */
static char gs_szActionModernPage[] = C_szActionModernPage;
static char *const gs_a_szModernTitle[] =
{
    "/C:MODERN GRAPHICS",
    "/C:GRAPHISMES MODERNES",
    "/C:GR\xE1" "FICOS MODERNOS",
    "/C:GRAFICA MODERNA",
    "/C:MODERNE GRAFIK"
};
#endif /* RAYMAN2_MODERN */
#endif /* USE_GLI_VK */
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

/*----------------------------------------------------------------------------------------*/
/* Settings: one row per ubi.ini setting of the page (gs_a_stSettings). The text shown, the
   reading at a level's load and a press in the menu all work from the row. */

typedef struct tdstSetting_ tdstSetting;
typedef struct tdstSettingKind_ tdstSettingKind;

/* What the settings of one kind have in common: the values a press takes in turn (after the
   last the first again), the original's value, whether a press skips what is above the bound
   driver's limit, how ubi.ini's text is read, the next value where the list alone does not give
   it (NULL: it does) and the value's text */
struct tdstSettingKind_
{
    const long  *a_lValues;
    long        lNbValues;
    long        lDefault;
    ACP_tdxBool bUpToLimit;
    long        (*p_fn_lRead)(const tdstSettingKind *p_stKind, const char *szValue);
    long        (*p_fn_lNext)(long lCurrent);
    void        (*p_fn_vValueText)(char *szValue, long lValue, long lLanguage);
};

/* A setting: its text's handle and its action, the string of procedure 0x171, its ubi.ini key
   (NULL: its own set keeps it), its kind, whether it can be used now (NULL: always; else its
   entry is inactive), the renderer's quality it is (GLI/DevQual.c) or C_lNoQuality, its own get
   and set (NULL: the quality's), its text per language (%s: the value), the text shown last: one
   per setting, the menu may ask for every line's text before it draws them, and whether its entry
   was last written inactive (fn_vWriteEntryStates) */
struct tdstSetting_
{
    long                  hText;
    char                  *szAction;
    char                  *szIniKey;
    const tdstSettingKind *p_stKind;
    ACP_tdxBool           (*p_fn_bAvailable)(void);
    long                  lQuality;
    long                  (*p_fn_lGet)(void);
    void                  (*p_fn_vSet)(long lValue);
    char                  *a_szText[C_lNbLanguages];
    char                  szText[64];
    ACP_tdxBool           bInactive;
};
#define C_lNoQuality    (-1)

#define M_lNbOf(a)      ((long)(sizeof(a) / sizeof((a)[0])))

/*----------------------------------------------------------------------------------------*/
/* Kinds: ubi.ini's text to the value; an empty text: the key is not there */

/* on unless the key says 0 */
static long fn_lReadOnUnlessZero(const tdstSettingKind *p_stKind, const char *szValue)
{
    return (strcmp(szValue, "0") != 0) ? 1 : 0;
}

/* on only if the key's text is 1, as the level loader reads it (GAM/Specif/DCLevel.c) */
static long fn_lReadDreamcast(const tdstSettingKind *p_stKind, const char *szValue)
{
    return (strcmp(szValue, "1") == 0) ? 1 : 0;
}

static long fn_lReadVSync(const tdstSettingKind *p_stKind, const char *szValue)
{
    if (strcmp(szValue, "0") == 0)
        return 0;
    return (atol(szValue) == GLD_PC_C_lVerticalSyncLowLatency) ? GLD_PC_C_lVerticalSyncLowLatency : 1;
}

/* any number, listed or not */
static long fn_lReadNumber(const tdstSettingKind *p_stKind, const char *szValue)
{
    return atol(szValue);
}

/* a listed number; any other keeps the original's */
static long fn_lReadListed(const tdstSettingKind *p_stKind, const char *szValue)
{
    long lValue = atol(szValue);
    long l;

    for (l = 0; l < p_stKind->lNbValues; l++)
    {
        if (p_stKind->a_lValues[l] == lValue)
            return lValue;
    }
    return p_stKind->lDefault;
}

/* the values' texts */
static char *const gs_a_szSettingOn[] =
{
    "ON",
    "OUI",
    "S\xED",
    "S\xEC",
    "AN"
};
static char *const gs_a_szSettingOff[] =
{
    "OFF",
    "NON",
    "NO",
    "NO",
    "AUS"
};
static char *const gs_a_szLowLatency[] =
{
    "LOW LATENCY",
    "FAIBLE LATENCE",
    "BAJA LATENCIA",
    "BASSA LATENZA",
    "NIEDRIGE LATENZ"
};
static char *const gs_a_szUnlimited[] =
{
    "UNLIMITED",
    "ILLIMIT\xE9",
    "SIN L\xEDMITE",
    "ILLIMITATO",
    "UNBEGRENZT"
};

static void fn_vOnOffText(char *szValue, long lValue, long lLanguage)
{
    strcpy(szValue, lValue ? gs_a_szSettingOn[lLanguage] : gs_a_szSettingOff[lLanguage]);
}

static void fn_vVSyncText(char *szValue, long lValue, long lLanguage)
{
    if (lValue == GLD_PC_C_lVerticalSyncLowLatency)
        strcpy(szValue, gs_a_szLowLatency[lLanguage]);
    else
        fn_vOnOffText(szValue, lValue, lLanguage);
}

static void fn_vFrameLimitText(char *szValue, long lValue, long lLanguage)
{
    if (lValue == 0)
        strcpy(szValue, gs_a_szUnlimited[lLanguage]);
    else
        sprintf(szValue, "%ld", lValue);
}

/* 1: off */
static void fn_vFactorText(char *szValue, long lValue, long lLanguage)
{
    if (lValue <= 1)
        strcpy(szValue, gs_a_szSettingOff[lLanguage]);
    else
        sprintf(szValue, "%ldX", lValue);
}

/* a factor of the window's size, as the anisotropy's: 0.5X ... 2X */
static void fn_vRenderScaleText(char *szValue, long lValue, long lLanguage)
{
    if (lValue % 100 == 0)
        sprintf(szValue, "%ldX", lValue / 100);
    else
        sprintf(szValue, "%ld.%ldX", lValue / 100, (lValue % 100) % 10 == 0 ? (lValue % 100) / 10 : lValue % 100);
}

#ifdef USE_GLI_VK
static void fn_vRendererText(char *szValue, long lValue, long lLanguage)
{
    (void)lLanguage;
    strcpy(szValue, lValue ? "VULKAN" : "OPENGL");
}
#endif /* USE_GLI_VK */

#ifdef RAYMAN2_MODERN
#define C_lNbPresets    4
#define C_lNoPreset     C_lNbPresets    /* the settings are none of them */
static char *const gs_a_a_szPreset[C_lNbPresets + 1][C_lNbLanguages] =
{
    { "LOW", "BASSE", "BAJA", "BASSA", "NIEDRIG" },
    { "MEDIUM", "MOYENNE", "MEDIA", "MEDIA", "MITTEL" },
    { "HIGH", "HAUTE", "ALTA", "ALTA", "HOCH" },
    { "ULTRA", "ULTRA", "ULTRA", "ULTRA", "ULTRA" },
    { "CUSTOM", "PERSONNALIS\xE9" "E", "PERSONALIZADA", "PERSONALIZZATA", "EIGENE" }
};

static void fn_vPresetText(char *szValue, long lValue, long lLanguage)
{
    strcpy(szValue, gs_a_a_szPreset[lValue][lLanguage]);
}
static const long gs_a_lPresets[] = { 0, 1, 2, 3 };
#endif /* RAYMAN2_MODERN */

static const long gs_a_lOnOff[] = { 0, 1 };
static const long gs_a_lVSyncs[] = { 1, GLD_PC_C_lVerticalSyncLowLatency, 0 };
static const long gs_a_lFrameLimits[] = { 0, 30, 60, 90, 120, 144 };    /* 0: no limit */
static const long gs_a_lAnisotropies[] = { 1, 2, 4, 8, 16 };
static const long gs_a_lRenderScales[] = { 100, 150, 200, 50, 75 };
static const long gs_a_lAntiAliasings[] = { 1, 2, 4, 8 };

/* The next frame limit: the first listed above the current one, which may be any number; after
   the last no limit */
static long fn_lNextFrameLimit(long lCurrent)
{
    long l;

    for (l = 1; l < M_lNbOf(gs_a_lFrameLimits); l++)
    {
        if (gs_a_lFrameLimits[l] > lCurrent)
            return gs_a_lFrameLimits[l];
    }
    return 0;
}

static const tdstSettingKind gs_stKindOn =
    { gs_a_lOnOff, M_lNbOf(gs_a_lOnOff), 1, FALSE, fn_lReadOnUnlessZero, NULL, fn_vOnOffText };
#ifdef USE_GLI_VK
static const tdstSettingKind gs_stKindRenderer =
    { gs_a_lOnOff, M_lNbOf(gs_a_lOnOff), 0, FALSE, NULL, NULL, fn_vRendererText };
#endif /* USE_GLI_VK */
static const tdstSettingKind gs_stKindDreamcast =
    { gs_a_lOnOff, M_lNbOf(gs_a_lOnOff), 0, FALSE, fn_lReadDreamcast, NULL, fn_vOnOffText };
static const tdstSettingKind gs_stKindVSync =
    { gs_a_lVSyncs, M_lNbOf(gs_a_lVSyncs), 1, FALSE, fn_lReadVSync, NULL, fn_vVSyncText };
static const tdstSettingKind gs_stKindFrameLimit =
    { gs_a_lFrameLimits, M_lNbOf(gs_a_lFrameLimits), 0, FALSE, fn_lReadNumber, fn_lNextFrameLimit, fn_vFrameLimitText };
#ifdef RAYMAN2_MODERN
static const tdstSettingKind gs_stKindModern =
    { gs_a_lOnOff, M_lNbOf(gs_a_lOnOff), 0, TRUE, fn_lReadListed, NULL, fn_vOnOffText };
static const tdstSettingKind gs_stKindPreset =
    { gs_a_lPresets, M_lNbOf(gs_a_lPresets), 1, FALSE, NULL, NULL, fn_vPresetText };
#endif /* RAYMAN2_MODERN */
static const tdstSettingKind gs_stKindAnisotropy =
    { gs_a_lAnisotropies, M_lNbOf(gs_a_lAnisotropies), 1, TRUE, fn_lReadListed, NULL, fn_vFactorText };
static const tdstSettingKind gs_stKindRenderScale =
    { gs_a_lRenderScales, M_lNbOf(gs_a_lRenderScales), 100, TRUE, fn_lReadListed, NULL, fn_vRenderScaleText };
static const tdstSettingKind gs_stKindAntiAliasing =
    { gs_a_lAntiAliasings, M_lNbOf(gs_a_lAntiAliasings), 1, TRUE, fn_lReadListed, NULL, fn_vFactorText };

/*----------------------------------------------------------------------------------------*/
/* Whether a setting can be used now */

static ACP_tdxBool fn_bDreamcastDataPresent(void)
{
    FILE *p_stFile = fopen(C_szDreamcastFix, "rb");

    if (p_stFile == NULL)
        return FALSE;
    fclose(p_stFile);
    return TRUE;
}

/* The parent of the vertical sync, the frame limit and the interpolation: they act only with
   the fixed step on */
static ACP_tdxBool fn_bHighFrameRate(void)
{
    return (ACP_tdxBool)(GLI_PC_fn_lGetHighFrameRate() != 0);
}

#ifdef RAYMAN2_MODERN
/* The bound driver's device has what the modern renderer needs */
static ACP_tdxBool fn_bModern(void)
{
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityModern) > 0);
}

/* The parent of the modern renderer's effects and of the presets */
static ACP_tdxBool fn_bModernOn(void)
{
    return (ACP_tdxBool)(fn_bModern() && GLD_PC_lGetQuality(GLD_PC_C_lQualityModern) != 0);
}
#endif /* RAYMAN2_MODERN */

/* The bound driver filters with more than 1 */
static ACP_tdxBool fn_bAnisotropy(void)
{
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityAnisotropy) > 1);
}

/* The bound driver draws at another size than the window's */
static ACP_tdxBool fn_bRenderScale(void)
{
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityRenderScale) > 100);
}

/* The bound driver draws with more than 1 sample */
static ACP_tdxBool fn_bAntiAliasing(void)
{
    return (ACP_tdxBool)(GLD_PC_lGetQualityLimit(GLD_PC_C_lQualityAntiAliasing) > 1);
}

/*----------------------------------------------------------------------------------------*/
/* The settings' own get and set */

#ifdef USE_GLI_VK
/* The renderer (0 OpenGL, 1 Vulkan). A press asks for the other driver, which is bound before the
   next frame (GLI_PC_fn_bApplyDeferredMode); the Graphics page's rule C_szActionRendererRefresh
   then keeps it in ubi.ini, never before: a driver that ends the game as it starts is not the
   next start's. ubi.ini is not read here, the engine binds its driver at the start. */
static long gs_lRendererAsked = -1;             /* -1: no change waits */
static ACP_tdxBool gs_bVulkanUsable = TRUE;     /* until fn_vTestVulkan */

static const GLI_tdstDriver *fn_p_stRendererDriver(long lRenderer)
{
    return GLI_fn_p_stFindDriver(lRenderer ? C_szDllFileVK : C_szDllFileGL3, "");
}

static ACP_tdxBool fn_bVulkanBound(void)
{
    return (ACP_tdxBool)(GLI_g_p_stDriver == fn_p_stRendererDriver(1));
}

/* Whether the computer can run the Vulkan driver, once, when the Graphics page is opened: a
   player who never does loads no Vulkan */
static void fn_vTestVulkan(void)
{
    static ACP_tdxBool s_bTested = FALSE;

    if (s_bTested || fn_bVulkanBound())
        return;
    s_bTested = TRUE;
    gs_bVulkanUsable = (ACP_tdxBool)(fn_p_stRendererDriver(1)->bCanStart() != 0);
}

static ACP_tdxBool fn_bRenderer(void)
{
    return (ACP_tdxBool)(gs_bVulkanUsable || fn_bVulkanBound());
}

static long fn_lGetRenderer(void)
{
    return (gs_lRendererAsked >= 0) ? gs_lRendererAsked : (long)fn_bVulkanBound();
}

static void fn_vSetRenderer(long lRenderer)
{
    if (GLI_fn_lRequestNewDriver(fn_p_stRendererDriver(lRenderer)))
        gs_lRendererAsked = lRenderer;
}

/* TRUE once after a change asked for: the bound driver (the old one, if there was no window for
   the new) is kept in ubi.ini */
static ACP_tdxBool fn_bRendererChanged(void)
{
    if (gs_lRendererAsked < 0 || GLI_fn_lIsNewDriverRequested())
        return FALSE;
    gs_lRendererAsked = -1;
    GAM_fn_vWriteStringInUbiIniFile(C_szIniSection, "GLI_DllFile", (char *)GLI_g_p_stDriver->szDllFile);
    GAM_fn_vWriteStringInUbiIniFile(C_szIniSection, "GLI_Dll", (char *)GLI_g_p_stDriver->szName);
    return TRUE;
}
#endif /* USE_GLI_VK */

static ACP_tdxBool gs_bDreamcastLevels;

static long fn_lGetDreamcastLevels(void)
{
    return gs_bDreamcastLevels;
}

static void fn_vSetDreamcastLevels(long lDreamcastLevels)
{
    gs_bDreamcastLevels = (ACP_tdxBool)(lDreamcastLevels != 0);
}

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

static long fn_lGetInterpolation(void)
{
    return HIE_fn_bIsBlendOn();
}

static void fn_vSetInterpolation(long lInterpolation)
{
    HIE_fn_vSetBlendOn((ACP_tdxBool)(lInterpolation != 0));
}

#ifdef RAYMAN2_MODERN
/* The presets: no setting of their own, the values of these. What they are is seen by the
   settings, so one changed by hand shows as none of them (times: docs/PLAN.md "Modern renderer") */
static tdstSetting *fn_p_stSettingOfText(long hText);
static long fn_lGetSetting(const tdstSetting *p_stSetting);
static void fn_vChangeSetting(const tdstSetting *p_stSetting, long lValue);

static const struct { long hText; long a_lValue[C_lNbPresets]; } gs_a_stPresetSettings[] =
{
    { GAM_C_hModernShadows,        {   1,   1,   1,   1 } },   /* a jump needs one to see where it ends */
    { GAM_C_hModernGlows,          {   0,   1,   1,   1 } },
    { GAM_C_hModernBloom,          {   0,   1,   1,   1 } },
    { GAM_C_hGraphicsAnisotropy,   {   1,   1,   8,  16 } },
    { GAM_C_hGraphicsRenderScale,  { 100, 100, 100, 150 } },
    { GAM_C_hGraphicsAntiAliasing, {   1,   1,   4,   8 } }
};

static long fn_lGetPreset(void)
{
    long lPreset, l;

    for (lPreset = 0; lPreset < C_lNbPresets; lPreset++)
    {
        for (l = 0; l < M_lNbOf(gs_a_stPresetSettings); l++)
        {
            if (fn_lGetSetting(fn_p_stSettingOfText(gs_a_stPresetSettings[l].hText)) != gs_a_stPresetSettings[l].a_lValue[lPreset])
                break;
        }
        if (l == M_lNbOf(gs_a_stPresetSettings))
            return lPreset;
    }
    return C_lNoPreset;
}

static void fn_vSetPreset(long lPreset)
{
    long l;

    for (l = 0; l < M_lNbOf(gs_a_stPresetSettings); l++)
        fn_vChangeSetting(fn_p_stSettingOfText(gs_a_stPresetSettings[l].hText), gs_a_stPresetSettings[l].a_lValue[lPreset]);
}
#endif /* RAYMAN2_MODERN */

/*----------------------------------------------------------------------------------------*/
/* The settings, in the order they are read */
static tdstSetting gs_a_stSettings[] =
{
    { GAM_C_hAdvancedSettingsDreamcast, "R2:AdvancedSettings:DreamcastLevels", GAM_C_szIniDreamcastLevels,
      &gs_stKindDreamcast, fn_bDreamcastDataPresent, C_lNoQuality, fn_lGetDreamcastLevels, fn_vSetDreamcastLevels,
      { "/C:DREAMCAST LEVELS - %s", "/C:NIVEAUX DREAMCAST - %s", "/C:NIVELES DE DREAMCAST - %s",
        "/C:LIVELLI DREAMCAST - %s", "/C:DREAMCAST-LEVELS - %s" } },
    { GAM_C_hAdvancedSettingsWidescreen, "R2:AdvancedSettings:Widescreen", GAM_C_szIniWidescreen,
      &gs_stKindOn, NULL, C_lNoQuality, GLI_fn_lGetWidescreen, fn_vSetWidescreen,
      { "/C:WIDESCREEN - %s", "/C:\xE9" "CRAN LARGE - %s", "/C:PANTALLA ANCHA - %s", "/C:WIDESCREEN - %s",
        "/C:BREITBILD - %s" } },
    { GAM_C_hAdvancedSettingsRumble, "R2:AdvancedSettings:Rumble", GAM_C_szIniRumble,
      &gs_stKindOn, NULL, C_lNoQuality, GAM_fn_lGetRumble, GAM_fn_vSetRumble,
      { "/C:RUMBLE - %s", "/C:VIBRATIONS - %s", "/C:VIBRACI\xF3N - %s", "/C:VIBRAZIONE - %s", "/C:VIBRATION - %s" } },
    /* the frame length changes at once (GLI/Init_Gli.c) */
    { GAM_C_hAdvancedSettingsHighFps, "R2:AdvancedSettings:HighFps", GAM_C_szIniHighFrameRate,
      &gs_stKindOn, NULL, C_lNoQuality, GLI_PC_fn_lGetHighFrameRate, GLI_PC_fn_vSetHighFrameRate,
      { "/C:HIGH FPS - %s", "/C:FPS \xE9LEV\xE9S - %s", "/C:FPS ALTOS - %s", "/C:FPS ALTI - %s", "/C:HOHE FPS - %s" } },
    { GAM_C_hAdvancedSettingsInterpolation, "R2:AdvancedSettings:Interpolation", GAM_C_szIniInterpolation,
      &gs_stKindOn, fn_bHighFrameRate, C_lNoQuality, fn_lGetInterpolation, fn_vSetInterpolation,
      { "/C:INTERPOLATION - %s", "/C:INTERPOLATION - %s", "/C:INTERPOLACI\xF3N - %s", "/C:INTERPOLAZIONE - %s",
        "/C:INTERPOLATION - %s" } },
    /* the driver asks at each flip: a change holds from the next frame on */
    { GAM_C_hAdvancedSettingsVSync, "R2:AdvancedSettings:VSync", GAM_C_szIniVSync,
      &gs_stKindVSync, fn_bHighFrameRate, C_lNoQuality, GLD_PC_lGetVerticalSync, GLD_PC_vSetVerticalSync,
      { "/C:VSYNC - %s", "/C:VSYNC - %s", "/C:VSYNC - %s", "/C:VSYNC - %s", "/C:VSYNC - %s" } },
    { GAM_C_hAdvancedSettingsFrameLimit, "R2:AdvancedSettings:FrameLimit", GAM_C_szIniFrameLimit,
      &gs_stKindFrameLimit, fn_bHighFrameRate, C_lNoQuality, GLD_PC_lGetFrameLimit, GLD_PC_vSetFrameLimit,
      { "/C:FPS LIMIT - %s", "/C:LIMITE FPS - %s", "/C:L\xEDMITE FPS - %s", "/C:LIMITE FPS - %s", "/C:FPS-LIMIT - %s" } },
#ifdef USE_GLI_VK
    { GAM_C_hGraphicsRenderer, "R2:AdvancedSettings:Renderer", NULL,
      &gs_stKindRenderer, fn_bRenderer, C_lNoQuality, fn_lGetRenderer, fn_vSetRenderer,
      { "/C:RENDERER - %s", "/C:RENDU - %s", "/C:RENDERIZADOR - %s", "/C:RENDERER - %s", "/C:RENDERER - %s" } },
#endif /* USE_GLI_VK */
    /* the renderer's: the driver takes a change at its next frame */
#ifdef RAYMAN2_MODERN
    { GAM_C_hGraphicsModern, "R2:AdvancedSettings:Modern", GAM_C_szIniModern,
      &gs_stKindModern, fn_bModern, GLD_PC_C_lQualityModern, NULL, NULL,
      { "/C:MODERN GRAPHICS - %s", "/C:GRAPHISMES MODERNES - %s", "/C:GR\xE1" "FICOS MODERNOS - %s", "/C:GRAFICA MODERNA - %s",
        "/C:MODERNE GRAFIK - %s" } },
    { GAM_C_hModernQuality, "R2:AdvancedSettings:ModernQuality", NULL,
      &gs_stKindPreset, fn_bModernOn, C_lNoQuality, fn_lGetPreset, fn_vSetPreset,
      { "/C:QUALITY - %s", "/C:QUALIT\xE9 - %s", "/C:CALIDAD - %s", "/C:QUALIT\xE0 - %s", "/C:QUALIT\xE4T - %s" } },
    { GAM_C_hModernShadows, "R2:AdvancedSettings:ModernShadows", GAM_C_szIniModernShadows,
      &gs_stKindOn, fn_bModernOn, GLD_PC_C_lQualityShadows, NULL, NULL,
      { "/C:SHADOWS - %s", "/C:OMBRES - %s", "/C:SOMBRAS - %s", "/C:OMBRE - %s", "/C:SCHATTEN - %s" } },
    { GAM_C_hModernGlows, "R2:AdvancedSettings:ModernGlows", GAM_C_szIniModernGlows,
      &gs_stKindOn, fn_bModernOn, GLD_PC_C_lQualityGlows, NULL, NULL,
      { "/C:GLOW LIGHT - %s", "/C:LUEURS - %s", "/C:RESPLANDOR - %s", "/C:BAGLIORI - %s", "/C:LICHTSCHEIN - %s" } },
    { GAM_C_hModernBloom, "R2:AdvancedSettings:ModernBloom", GAM_C_szIniModernBloom,
      &gs_stKindOn, fn_bModernOn, GLD_PC_C_lQualityBloom, NULL, NULL,
      { "/C:BLOOM - %s", "/C:BLOOM - %s", "/C:BLOOM - %s", "/C:BLOOM - %s", "/C:BLOOM - %s" } },
#endif /* RAYMAN2_MODERN */
    { GAM_C_hGraphicsAnisotropy, "R2:AdvancedSettings:Anisotropy", GAM_C_szIniAnisotropy,
      &gs_stKindAnisotropy, fn_bAnisotropy, GLD_PC_C_lQualityAnisotropy, NULL, NULL,
      { "/C:ANISOTROPY - %s", "/C:ANISOTROPIE - %s", "/C:ANISOTROP\xED" "A - %s", "/C:ANISOTROPIA - %s",
        "/C:ANISOTROPIE - %s" } },
    { GAM_C_hGraphicsRenderScale, "R2:AdvancedSettings:RenderScale", GAM_C_szIniRenderScale,
      &gs_stKindRenderScale, fn_bRenderScale, GLD_PC_C_lQualityRenderScale, NULL, NULL,
      { "/C:RENDER SCALE - %s", "/C:ECHELLE DE RENDU - %s", "/C:ESCALA DE IMAGEN - %s", "/C:SCALA DI RENDERING - %s",
        "/C:RENDERSKALIERUNG - %s" } },
    { GAM_C_hGraphicsAntiAliasing, "R2:AdvancedSettings:AntiAliasing", GAM_C_szIniAntiAliasing,
      &gs_stKindAntiAliasing, fn_bAntiAliasing, GLD_PC_C_lQualityAntiAliasing, NULL, NULL,
      { "/C:ANTI-ALIASING - %s", "/C:ANTICRENELAGE - %s", "/C:ANTIALIASING - %s", "/C:ANTIALIASING - %s",
        "/C:KANTENGLAETTUNG - %s" } }
};
#define C_lNbSettings   M_lNbOf(gs_a_stSettings)

/*----------------------------------------------------------------------------------------*/
/* The setting of a text, NULL: the text is none's */
static tdstSetting *fn_p_stSettingOfText(long hText)
{
    long l;

    for (l = 0; l < C_lNbSettings; l++)
    {
        if (gs_a_stSettings[l].hText == hText)
            return &gs_a_stSettings[l];
    }
    return NULL;
}

/* The setting of an action, NULL: the string is none's */
static tdstSetting *fn_p_stSettingOfAction(const char *szAction)
{
    long l;

    for (l = 0; l < C_lNbSettings; l++)
    {
        if (strcmp(gs_a_stSettings[l].szAction, szAction) == 0)
            return &gs_a_stSettings[l];
    }
    return NULL;
}

static ACP_tdxBool fn_bSettingAvailable(const tdstSetting *p_stSetting)
{
    return (ACP_tdxBool)(p_stSetting->p_fn_bAvailable == NULL || p_stSetting->p_fn_bAvailable());
}

static long fn_lGetSetting(const tdstSetting *p_stSetting)
{
    return (p_stSetting->p_fn_lGet != NULL) ? p_stSetting->p_fn_lGet() : GLD_PC_lGetQuality(p_stSetting->lQuality);
}

static void fn_vSetSetting(const tdstSetting *p_stSetting, long lValue)
{
    if (p_stSetting->p_fn_vSet != NULL)
        p_stSetting->p_fn_vSet(lValue);
    else
        GLD_PC_vSetQuality(p_stSetting->lQuality, lValue);
}

/* The value shown: the setting; of a quality with a limit of the bound driver what it works
   with, at most its limit and the original's value while it cannot do it */
static long fn_lSettingInEffect(const tdstSetting *p_stSetting)
{
    long lValue = fn_lGetSetting(p_stSetting);
    long lLimit;

    if (!p_stSetting->p_stKind->bUpToLimit || p_stSetting->p_fn_bAvailable == NULL)
        return lValue;
    if (!p_stSetting->p_fn_bAvailable())
        return p_stSetting->p_stKind->lDefault;
    lLimit = GLD_PC_lGetQualityLimit(p_stSetting->lQuality);
    return (lValue > lLimit) ? lLimit : lValue;
}

static char *fn_szSettingText(tdstSetting *p_stSetting, long lLanguage)
{
    char szValue[32];

    p_stSetting->p_stKind->p_fn_vValueText(szValue, fn_lSettingInEffect(p_stSetting), lLanguage);
    sprintf(p_stSetting->szText, p_stSetting->a_szText[lLanguage], szValue);
    return p_stSetting->szText;
}

/* Every setting from ubi.ini */
static void fn_vReadSettings(void)
{
    char szValue[8];
    long l;

    for (l = 0; l < C_lNbSettings; l++)
    {
        const tdstSetting *p_stSetting = &gs_a_stSettings[l];

        if (p_stSetting->szIniKey == NULL)
            continue;
        szValue[0] = '\0';
        GAM_fn_vReadStringInUbiIniFile(C_szIniSection, p_stSetting->szIniKey, sizeof(szValue), szValue);
        fn_vSetSetting(p_stSetting, p_stSetting->p_stKind->p_fn_lRead(p_stSetting->p_stKind, szValue));
    }
}

/* The value after the current one: the kind's list in turn, from an unlisted value as from the
   first */
static long fn_lNextValue(const tdstSetting *p_stSetting)
{
    const tdstSettingKind *p_stKind = p_stSetting->p_stKind;
    long lCurrent = fn_lGetSetting(p_stSetting);
    long lIndex = 0, l;

    if (p_stKind->p_fn_lNext != NULL)
        return p_stKind->p_fn_lNext(lCurrent);
    for (l = 0; l < p_stKind->lNbValues; l++)
    {
        if (p_stKind->a_lValues[l] == lCurrent)
            lIndex = l;
    }
    for (l = 0; l < p_stKind->lNbValues; l++)
    {
        lIndex = (lIndex + 1) % p_stKind->lNbValues;
        if (!p_stKind->bUpToLimit || p_stKind->a_lValues[lIndex] <= GLD_PC_lGetQualityLimit(p_stSetting->lQuality))
            return p_stKind->a_lValues[lIndex];
    }
    return p_stKind->lDefault;
}

/* A new value, kept in ubi.ini */
static void fn_vChangeSetting(const tdstSetting *p_stSetting, long lValue)
{
    char szValue[16];

    fn_vSetSetting(p_stSetting, lValue);
    if (p_stSetting->szIniKey == NULL)
        return;
    sprintf(szValue, "%ld", fn_lGetSetting(p_stSetting));
    GAM_fn_vWriteStringInUbiIniFile(C_szIniSection, p_stSetting->szIniKey, szValue);
}

/* A press on the setting's entry: the next value. On an inactive entry, without
   its files or its parent nothing; a driver's limit may change a frame after the entry was
   drawn, that press still counts. */
static void fn_vPressSetting(const tdstSetting *p_stSetting)
{
    if (p_stSetting->bInactive || (!p_stSetting->p_stKind->bUpToLimit && !fn_bSettingAvailable(p_stSetting)))
        return;
    fn_vChangeSetting(p_stSetting, fn_lNextValue(p_stSetting));
}

/*----------------------------------------------------------------------------------------*/
typedef struct tdstPage_ tdstPage;

/* An entry of a page: its text; for all but a setting (whose row in gs_a_stSettings has them) its
   action (the string of procedure 0x171) and the page it opens (NULL: none; the page stays) */
typedef struct tdstPageEntry_
{
    long hText;
    char *szAction;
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
    tdstComport       stComport;
    tdstTreeInterpret a_stRules[C_lMaxPageRules];
    tdstTreeInterpret a_stCameraRules[C_lMaxCameraRules];
};

/* An entry this build can never do is not on its page; one it cannot do now is inactive */

/* The Display page: the frames and the view; children right after their parent */
static const tdstPageEntry gs_a_stDisplayEntries[] =
{
    { GAM_C_hAdvancedSettingsHighFps, NULL, NULL },
    { GAM_C_hAdvancedSettingsVSync, NULL, NULL },
    { GAM_C_hAdvancedSettingsFrameLimit, NULL, NULL },
    { GAM_C_hAdvancedSettingsInterpolation, NULL, NULL },
    { GAM_C_hAdvancedSettingsWidescreen, NULL, NULL }
};
static tdstPage gs_stDisplay = { gs_a_stDisplayEntries, M_lNbOf(gs_a_stDisplayEntries), GAM_C_hDisplayTitle, TRUE };

#ifdef USE_GLI_VK
/* The Graphics page (docs/PLAN.md "Vulkan renderer" VK3): the renderer and the picture's
   settings, which only the Vulkan driver has: a build without it has no such page */
static const tdstPageEntry gs_a_stGraphicsEntries[] =
{
    { GAM_C_hGraphicsRenderer, NULL, NULL },
    { GAM_C_hGraphicsAnisotropy, NULL, NULL },
    { GAM_C_hGraphicsRenderScale, NULL, NULL },
    { GAM_C_hGraphicsAntiAliasing, NULL, NULL }
};
static tdstPage gs_stGraphics = { gs_a_stGraphicsEntries, M_lNbOf(gs_a_stGraphicsEntries), GAM_C_hGraphicsTitle, TRUE };
#endif /* USE_GLI_VK */

#ifdef RAYMAN2_MODERN
/* The Modern graphics page: the modern renderer (docs/PLAN.md "Modern renderer"), its children after it */
static const tdstPageEntry gs_a_stModernEntries[] =
{
    { GAM_C_hGraphicsModern, NULL, NULL },
    { GAM_C_hModernQuality, NULL, NULL },
    { GAM_C_hModernShadows, NULL, NULL },
    { GAM_C_hModernGlows, NULL, NULL },
    { GAM_C_hModernBloom, NULL, NULL }
};
static tdstPage gs_stModern = { gs_a_stModernEntries, M_lNbOf(gs_a_stModernEntries), GAM_C_hModernTitle, TRUE };
#endif /* RAYMAN2_MODERN */

/* The Port Options page: the pages it opens, then its own settings; the Dreamcast levels last
   (inactive without DCDATA/) */
static const tdstPageEntry gs_a_stEntries[] =
{
    { GAM_C_hDisplayTitle, gs_szActionDisplay, &gs_stDisplay },
#ifdef USE_GLI_VK
    { GAM_C_hGraphicsTitle, gs_szActionGraphics, &gs_stGraphics },
#endif /* USE_GLI_VK */
#ifdef RAYMAN2_MODERN
    { GAM_C_hModernTitle, gs_szActionModernPage, &gs_stModern },
#endif /* RAYMAN2_MODERN */
    { GAM_C_hAdvancedSettingsRumble, NULL, NULL },
    { GAM_C_hAdvancedSettingsDreamcast, NULL, NULL }
};
static tdstPage gs_stPortOptions = { gs_a_stEntries, M_lNbOf(gs_a_stEntries), GAM_C_hAdvancedSettingsTitle, TRUE };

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

/* nodes added to a copied setup: one "dsgvar [n] := value" per entry array (six) and entry */
#define M_lPageExtraNodes(p_stPage)     (5 * 6 * ((p_stPage)->lNbEntries - 1))

/* the entry state constants of the copied setups (one per entry and copy) */
#define C_lMaxStateNodes        (C_lNbPages * (C_lMaxPatchedTrees + C_lMaxEntries) * C_lMaxEntries)
static tdstNodeInterpret *gs_a_p_stStateNode[C_lMaxStateNodes];
static const tdstPage *gs_a_p_stStatePage[C_lMaxStateNodes];
static long gs_a_lStateEntry[C_lMaxStateNodes];
static long gs_lNbStateNodes;

/* the cursor's constants of the setups that open a page (one or two per setup) */
#define C_lMaxCursorNodes       (2 * C_lNbPages)
static tdstNodeInterpret *gs_a_p_stCursorNode[C_lMaxCursorNodes];
static const tdstPage *gs_a_p_stCursorPage[C_lMaxCursorNodes];
static long gs_lNbCursorNodes;

/*----------------------------------------------------------------------------------------*/
char *GAM_fn_szGetAdvancedSettingsText(long hText)
{
    long lLanguage = (long)(g_stEngineStructure.ucCurrentLanguage & 0xFF);
    tdstSetting *p_stSetting;

    if (lLanguage >= C_lNbLanguages)
        lLanguage = 0;
    if ((p_stSetting = fn_p_stSettingOfText(hText)) != NULL)
        return fn_szSettingText(p_stSetting, lLanguage);
    if (hText == GAM_C_hDisplayTitle)
        return gs_a_szDisplayTitle[lLanguage];
#ifdef USE_GLI_VK
    if (hText == GAM_C_hGraphicsTitle)
        return gs_a_szGraphicsTitle[lLanguage];
#endif /* USE_GLI_VK */
#ifdef RAYMAN2_MODERN
    if (hText == GAM_C_hModernTitle)
        return gs_a_szModernTitle[lLanguage];
#endif /* RAYMAN2_MODERN */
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
    return gs_a_szTitle[lLanguage];
}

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

/* Entry lEntry's state: a setting's inactive while it cannot be used, a page's while none of its entries can */
static long fn_lEntryState(const tdstPage *p_stPage, long lEntry)
{
    const tdstSetting *p_stSetting = fn_p_stSettingOfText(p_stPage->a_stEntries[lEntry - 1].hText);
    const tdstPage *p_stSubPage = p_stPage->a_stEntries[lEntry - 1].p_stSubPage;

    if (p_stSubPage != NULL)
    {
        long lSub;

        for (lSub = 1; lSub <= p_stSubPage->lNbEntries; lSub++)
        {
            if (fn_lEntryState(p_stSubPage, lSub) != C_lStateInactive)
                return C_lStateNormal;
        }
        return C_lStateInactive;
    }
    if (p_stSetting != NULL && !fn_bSettingAvailable(p_stSetting))
        return C_lStateInactive;
    return C_lStateNormal;
}

/* Entry lEntry's action */
static char *fn_szEntryAction(const tdstPage *p_stPage, long lEntry)
{
    const tdstPageEntry *p_stEntry = &p_stPage->a_stEntries[lEntry - 1];
    const tdstSetting *p_stSetting = fn_p_stSettingOfText(p_stEntry->hText);

    return (p_stSetting != NULL) ? p_stSetting->szAction : p_stEntry->szAction;
}

/* The entry a page opens on: the first that is not inactive */
static long fn_lFirstActiveEntry(const tdstPage *p_stPage)
{
    long lEntry;

    for (lEntry = 1; lEntry <= p_stPage->lNbEntries; lEntry++)
    {
        if (fn_lEntryState(p_stPage, lEntry) != C_lStateInactive)
            return lEntry;
    }
    return 1;
}

/* The entry states of every copied setup and the entries the pages open on, from the settings
   as they are now */
static void fn_vWriteEntryStates(void)
{
    long l;

    for (l = 0; l < C_lNbSettings; l++)
        gs_a_stSettings[l].bInactive = (ACP_tdxBool)!fn_bSettingAvailable(&gs_a_stSettings[l]);
    for (l = 0; l < gs_lNbCursorNodes; l++)
        gs_a_p_stCursorNode[l]->uParam.lValue = fn_lFirstActiveEntry(gs_a_p_stCursorPage[l]);
    for (l = 0; l < gs_lNbStateNodes; l++)
        gs_a_p_stStateNode[l]->uParam.lValue = fn_lEntryState(gs_a_p_stStatePage[l], gs_a_lStateEntry[l]);
}

/* Whether the action opens a page from the Port Options page */
static ACP_tdxBool fn_bOpensPage(const char *szAction)
{
    long lEntry;

    for (lEntry = 0; lEntry < gs_stPortOptions.lNbEntries; lEntry++)
    {
        const tdstPageEntry *p_stEntry = &gs_stPortOptions.a_stEntries[lEntry];

        if (p_stEntry->p_stSubPage != NULL && strcmp(p_stEntry->szAction, szAction) == 0)
            return TRUE;
    }
    return FALSE;
}

/*----------------------------------------------------------------------------------------*/
extern tdstNodeInterpret *__cdecl fn_p_stShellExecuteProcedure(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree);

tdstNodeInterpret *__cdecl fn_p_stAdvancedSettingsProcedure(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(p_SuperObjPerso, p_stTree, &stParam);
    char                 *szString = fn_szGetStringFromTextOrStringParam(&stParam);
    const tdstSetting    *p_stSetting;

    if (szString != NULL && fn_bOpensPage(szString))
    {
#ifdef USE_GLI_VK
        if (strcmp(szString, C_szActionGraphics) == 0)
            fn_vTestVulkan();
#endif /* USE_GLI_VK */
        /* the page opens in the confirm rule's setup */
        fn_vWriteEntryStates();
        return p_stNext;
    }
    if (szString != NULL && (p_stSetting = fn_p_stSettingOfAction(szString)) != NULL)
    {
        fn_vPressSetting(p_stSetting);
        fn_vWriteEntryStates();
        return p_stNext;
    }
#ifdef USE_GLI_VK
    if (szString != NULL && strcmp(szString, C_szActionRendererRefresh) == 0)
    {
        if (!fn_bRendererChanged())
            return fn_p_stSwapNextParameter(p_stNext);
        /* the new driver has given its limits: the page's setup after the call draws them */
        fn_vWriteEntryStates();
        return p_stNext;
    }
#endif /* USE_GLI_VK */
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
    return fn_p_stShellExecuteProcedure(p_SuperObjPerso, p_stTree);
}

/*----------------------------------------------------------------------------------------*/
/* Trees */

/* the pages with their behaviours and camera rules, the trees they are entered from */
static tdstNodeInterpret *gs_a_p_stAllocated[C_lNbPages * (C_lMaxPatchedTrees + C_lMaxPageRules + 1)];
static long gs_lNbAllocated;

static tdstNodeInterpret *fn_p_stNewTree(long lNbNodes)
{
    tdstNodeInterpret *p_stTree;

    if (gs_lNbAllocated >= (long)(sizeof(gs_a_p_stAllocated) / sizeof(gs_a_p_stAllocated[0])))
        return NULL;
    p_stTree = (tdstNodeInterpret *)malloc((size_t)lNbNodes * sizeof(tdstNodeInterpret));
    if (p_stTree != NULL)
        gs_a_p_stAllocated[gs_lNbAllocated++] = p_stTree;
    return p_stTree;
}

static void fn_vFreeTrees(void)
{
    while (gs_lNbAllocated > 0)
        free(gs_a_p_stAllocated[--gs_lNbAllocated]);
    gs_lNbStateNodes = 0;
    gs_lNbCursorNodes = 0;
}

/* FIX(BUGS.md#48): what the patch replaces in the models, put back when the level ends
   (GAM_fn_vAdvancedSettingsBeforeUnload). The pause menu's actor belongs to the fix: its model
   stays in memory from level to level and must not keep the trees made for one level. */
typedef struct tdstPatchedRule_
{
    tdstTreeInterpret *p_stRule;
    tdstNodeInterpret *p_stOriginal;
} tdstPatchedRule;

typedef struct tdstPatchedComport_
{
    tdstComport       *p_stComport;
    tdstTreeInterpret *p_stRules;
    unsigned char      ucNbRules;
} tdstPatchedComport;

/* a replaced rule has a tree of its own; one camera rule per page with a behaviour */
static tdstPatchedRule gs_a_stPatchedRule[sizeof(gs_a_p_stAllocated) / sizeof(gs_a_p_stAllocated[0])];
static long gs_lNbPatchedRules;
static tdstPatchedComport gs_a_stPatchedComport[C_lNbPages];
static long gs_lNbPatchedComports;

/* The model's rule gets the tree p_stNew; without room to note the original it keeps its own */
static void fn_vReplaceRule(tdstTreeInterpret *p_stRule, tdstNodeInterpret *p_stNew)
{
    if (gs_lNbPatchedRules >= (long)(sizeof(gs_a_stPatchedRule) / sizeof(gs_a_stPatchedRule[0])))
        return;
    gs_a_stPatchedRule[gs_lNbPatchedRules].p_stRule = p_stRule;
    gs_a_stPatchedRule[gs_lNbPatchedRules++].p_stOriginal = p_stRule->p_stNodeInterpret;
    p_stRule->p_stNodeInterpret = p_stNew;
}

/* Last change first: a rule or a behaviour may have been changed twice */
static void fn_vRestoreModels(void)
{
    while (gs_lNbPatchedRules > 0)
    {
        gs_lNbPatchedRules--;
        gs_a_stPatchedRule[gs_lNbPatchedRules].p_stRule->p_stNodeInterpret = gs_a_stPatchedRule[gs_lNbPatchedRules].p_stOriginal;
    }
    while (gs_lNbPatchedComports > 0)
    {
        tdstPatchedComport *p_stPatched = &gs_a_stPatchedComport[--gs_lNbPatchedComports];

        p_stPatched->p_stComport->p_stRules = p_stPatched->p_stRules;
        p_stPatched->p_stComport->ucNbRules = p_stPatched->ucNbRules;
    }
}

/* Number of nodes, the end of tree included */
static long fn_lTreeLength(tdstNodeInterpret *p_stTree)
{
    long l = 0;

    while (!M_IsTheEndOfTree(p_stTree + l))
        l++;
    return l + 1;
}

/* Index of the first node at or after lFrom whose depth is not greater than ucDepth */
static long fn_lEndOfArgument(tdstNodeInterpret *p_stTree, long lFrom, unsigned char ucDepth)
{
    while (!M_IsTheEndOfTree(p_stTree + lFrom) && p_stTree[lFrom].ucDepth > ucDepth)
        lFrom++;
    return lFrom;
}

/* The number a procedure or text node names */
static unsigned long fn_ulNodeId(tdstNodeInterpret *p_stNode)
{
    if (p_stNode->eType == E_ti_TextRef)
        return (unsigned long)p_stNode->uParam.hText;
    return (unsigned long)M_eProcedureIdInterpret(p_stNode);
}

static long fn_lFindNode(tdstNodeInterpret *p_stTree, long lFrom, unsigned char eType, unsigned long ulId)
{
    for (; !M_IsTheEndOfTree(p_stTree + lFrom); lFrom++)
    {
        if (p_stTree[lFrom].eType == eType && fn_ulNodeId(&p_stTree[lFrom]) == ulId)
            return lFrom;
    }
    return -1;
}

/* The website call: procedure 0x171 whose only argument is a string node */
static long fn_lFindWebsiteCall(tdstNodeInterpret *p_stTree)
{
    long l = 0;

    while ((l = fn_lFindNode(p_stTree, l, E_ti_Procedure, C_ulProcShellExecute)) >= 0)
    {
        tdstNodeInterpret *p_stArg = p_stTree + l + 1;
        if (p_stArg->eType == E_ti_String && p_stArg->ucDepth == p_stTree[l].ucDepth + 1
            && fn_lEndOfArgument(p_stTree, l + 2, p_stTree[l].ucDepth) == l + 2
            && p_stArg->uParam.szString != NULL && strncmp(p_stArg->uParam.szString, "http", 4) == 0)
            return l;
        l++;
    }
    return -1;
}

/* The statements of the Then block around node lNode: [*p_lBegin, *p_lEnd) */
static ACP_tdxBool fn_bFindThenBlock(tdstNodeInterpret *p_stTree, long lNode, long *p_lBegin, long *p_lEnd)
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
static void fn_vCopyNodes(tdstNodeInterpret *p_stDst, tdstNodeInterpret *p_stSrc, long lNb, int iShift)
{
    long l;

    for (l = 0; l < lNb; l++)
    {
        p_stDst[l] = p_stSrc[l];
        p_stDst[l].ucDepth = (unsigned char)(p_stSrc[l].ucDepth + iShift);
    }
}

/* A copied statement "dsgvar := constant": the constant set to lNew when it is lOld */
static void fn_vPatchAffectConstant(tdstNodeInterpret *p_stNodes, long lNb, unsigned long ulDsg, long lOld, long lNew)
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
static ACP_tdxBool fn_bIsArrayAffect(tdstNodeInterpret *p_stNodes, long lNode, long lNb)
{
    tdstNodeInterpret *p_stNode = p_stNodes + lNode;

    return (ACP_tdxBool)(lNode + 4 < lNb
        && p_stNode->eType == E_ti_Operator && M_eOperatorIdInterpret(p_stNode) == C_ulOperatorAffect
        && p_stNode[1].eType == E_ti_Operator && p_stNode[2].eType == E_ti_DsgVarRef && p_stNode[3].eType == E_ti_Constant
        && p_stNode[4].ucDepth == p_stNode->ucDepth + 1
        && (lNode + 5 >= lNb || p_stNode[5].ucDepth <= p_stNode->ucDepth));
}

/* The model's design variables, from the control page setup [lBegin, lEnd) in the options
   page's confirm rule: the selected entry from the setup's choice before it (If, Cond_Equal,
   dsgvar, constant, Then), the entry states from the statement "dsgvar [0] := 4" (the title) */
static ACP_tdxBool fn_bReadPageLayout(const tdstPage *p_stPage, tdstNodeInterpret *p_stConfirm, long lBegin, long lEnd)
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
        tdstNodeInterpret *p_stNode = p_stConfirm + l;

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
static void fn_vPatchPageSetup(tdstPage *p_stPage, tdstNodeInterpret *p_stNodes, long lNb, tdstScriptAI *p_stIntell)
{
    tdstComport *p_stFirst = (tdstComport *)p_stIntell->p_stComport;
    long l;

    /* the control page itself keeps its texts and behaviour */
    if (!p_stPage->bOwnBehaviour)
        return;
    for (l = 0; l < lNb; l++)
    {
        tdstNodeInterpret *p_stNode = p_stNodes + l;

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
static void fn_vKeepEntryStates(const tdstPage *p_stPage, tdstNodeInterpret *p_stNodes, long lNb)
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

/* The statements "<selected entry> := constant" of a setup that opens a page, kept the same way */
static void fn_vKeepCursor(const tdstPage *p_stPage, tdstNodeInterpret *p_stNodes, long lNb)
{
    long l;

    for (l = 0; l + 2 < lNb && gs_lNbCursorNodes < C_lMaxCursorNodes; l++)
    {
        if (p_stNodes[l].eType == E_ti_Operator && M_eOperatorIdInterpret(&p_stNodes[l]) == C_ulOperatorAffect
            && p_stNodes[l + 1].eType == E_ti_DsgVarRef && (unsigned long)M_lDsgVarIdInterpret(&p_stNodes[l + 1]) == gs_ulDsgSelected
            && p_stNodes[l + 2].eType == E_ti_Constant
            && p_stNodes[l + 1].ucDepth == p_stNodes[l].ucDepth + 1 && p_stNodes[l + 2].ucDepth == p_stNodes[l].ucDepth + 1)
        {
            gs_a_p_stCursorNode[gs_lNbCursorNodes] = &p_stNodes[l + 2];
            gs_a_p_stCursorPage[gs_lNbCursorNodes++] = p_stPage;
        }
    }
}

/* The patched setup's entry 1 statements "dsgvar [1] := value" repeated for the page's
   entries 2 to n (room for M_lPageExtraNodes more nodes after the lNb): their texts, their
   lines, normal state; the number of lines and the cursor's last line as many more. Returns
   the new number of nodes. */
static long fn_lAddEntries(const tdstPage *p_stPage, tdstNodeInterpret *p_stNodes, long lNb)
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
        memmove(p_stNodes + l + 5 + 5 * lMore, p_stNodes + l + 5, (size_t)(lNb - l - 5) * sizeof(tdstNodeInterpret));
        if (ulDsg == gs_a_ulDsgLine[0] || ulDsg == gs_a_ulDsgLine[1])
            p_stNodes[l + 4].uParam.lValue = fn_lEntryLine(lNbEntries, 1);
        for (e = 2; e <= lNbEntries; e++)
        {
            tdstNodeInterpret *p_stCopy = p_stNodes + l + 5 * (e - 1);

            memcpy(p_stCopy, p_stNodes + l, 5 * sizeof(tdstNodeInterpret));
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
static long fn_lCopyPageSetup(tdstPage *p_stPage, tdstNodeInterpret *p_stDst, tdstNodeInterpret *p_stSetup,
                              long lSetup, unsigned char ucDepth, tdstScriptAI *p_stIntell, long lSelected)
{
    fn_vCopyNodes(p_stDst, p_stSetup, lSetup, (int)ucDepth - (int)p_stSetup[0].ucDepth);
    fn_vPatchPageSetup(p_stPage, p_stDst, lSetup, p_stIntell);
    if (p_stPage->lNbEntries > 1)
        lSetup = fn_lAddEntries(p_stPage, p_stDst, lSetup);
    fn_vKeepEntryStates(p_stPage, p_stDst, lSetup);
    fn_vPatchAffectConstant(p_stDst, lSetup, gs_ulDsgSelected, 1, lSelected);
    return lSetup;
}

static void fn_vPatchTexts(tdstNodeInterpret *p_stTree)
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
static long fn_lTestedComport(tdstNodeInterpret *p_stTree, long lNode)
{
    long lArg = fn_lEndOfArgument(p_stTree, lNode + 2, (unsigned char)(p_stTree[lNode].ucDepth + 1));

    if (M_IsTheEndOfTree(p_stTree + lArg) || p_stTree[lArg].ucDepth != p_stTree[lNode].ucDepth + 1
        || p_stTree[lArg].eType != E_ti_ComportRef)
        return -1;
    return lArg;
}

/* The comport test of p_stOptions in the tree, -1 if none */
static long fn_lFindComportTest(tdstNodeInterpret *p_stTree, tdstComport *p_stOptions)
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
static ACP_tdxBool fn_bPatchCameraTarget(tdstPage *p_stPage, HIE_tdstSuperObject *p_stSO, tdstComport *p_stOptions)
{
    HIE_tdstSuperObject *p_stChild;

    if (p_stSO == NULL)
        return FALSE;
    if (p_stSO->ulTypeOfLinkedObject == HIE_C_ulActor && p_stSO->hLinkedObject.p_Void != NULL)
    {
        tdstEngineObject *p_stObject = (tdstEngineObject *)p_stSO->hLinkedObject.p_Void;
        struct tdstBrain_ *p_stBrain = (struct tdstBrain_ *)p_stObject->h_Brain;

        if (p_stBrain != NULL && p_stBrain->p_stMind != NULL && p_stBrain->p_stMind->p_stAIModel != NULL
            && p_stBrain->p_stMind->p_stAIModel->p_stScriptAIIntell != NULL)
        {
            tdstScriptAI *p_stIntell = p_stBrain->p_stMind->p_stAIModel->p_stScriptAIIntell;
            unsigned long c;
            unsigned char r;

            for (c = 0; c < p_stIntell->ulNbComport; c++)
            {
                tdstComport *p_stComport = (tdstComport *)p_stIntell->p_stComport + c;

                for (r = 0; r < p_stComport->ucNbRules; r++)
                {
                    tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret, *p_stCopy;
                    long lArg = fn_lFindComportTest(p_stTree, p_stOptions), lNb;

                    if (lArg < 0)
                        continue;
                    if (p_stComport->ucNbRules >= C_lMaxCameraRules
                        || gs_lNbPatchedComports >= (long)(sizeof(gs_a_stPatchedComport) / sizeof(gs_a_stPatchedComport[0])))
                        return TRUE;
                    lNb = fn_lTreeLength(p_stTree);
                    if ((p_stCopy = fn_p_stNewTree(lNb)) == NULL)
                        return TRUE;
                    fn_vCopyNodes(p_stCopy, p_stTree, lNb, 0);
                    p_stCopy[lArg].uParam.pComport = &p_stPage->stComport;
                    memcpy(p_stPage->a_stCameraRules, p_stComport->p_stRules, (size_t)(r + 1) * sizeof(tdstTreeInterpret));
                    p_stPage->a_stCameraRules[r + 1].p_stNodeInterpret = p_stCopy;
                    memcpy(p_stPage->a_stCameraRules + r + 2, p_stComport->p_stRules + r + 1,
                           (size_t)(p_stComport->ucNbRules - r - 1) * sizeof(tdstTreeInterpret));
                    gs_a_stPatchedComport[gs_lNbPatchedComports].p_stComport = p_stComport;
                    gs_a_stPatchedComport[gs_lNbPatchedComports].p_stRules = p_stComport->p_stRules;
                    gs_a_stPatchedComport[gs_lNbPatchedComports++].ucNbRules = p_stComport->ucNbRules;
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
static ACP_tdxBool fn_bFindPageSetup(tdstScriptAI *p_stIntell, tdstComport **p_p_stComport, unsigned char *p_ucRule,
                                     long *p_lBegin, long *p_lEnd)
{
    unsigned long c;
    unsigned char r;

    for (c = 0; c < p_stIntell->ulNbComport; c++)
    {
        tdstComport *p_stComport = (tdstComport *)p_stIntell->p_stComport + c;
        for (r = 0; r < p_stComport->ucNbRules; r++)
        {
            tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret;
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

static ACP_tdxBool fn_bAddConfirmRule(tdstPage *p_stPage, tdstNodeInterpret *p_stConfirm, long lBegin,
                                      tdstNodeInterpret *p_stSetup, long lSetup, tdstScriptAI *p_stIntell,
                                      char *szRefresh);

/* The rule's frozen wait (meta action TIME_FrozenWait), -1 if none */
static long fn_lFindFrozenWait(tdstNodeInterpret *p_stTree)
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
static ACP_tdxBool fn_bWaitsBefore(tdstNodeInterpret *p_stTree, long lCall)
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
static tdstNodeInterpret *fn_p_stNewBackRule(tdstNodeInterpret *p_stRule, tdstPage *p_stTo, long lSelected,
                                                tdstNodeInterpret *p_stSetup, long lSetup, tdstScriptAI *p_stIntell)
{
    long lWait = fn_lFindFrozenWait(p_stRule), lWaitEnd, l;
    tdstNodeInterpret *p_stNew;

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
static ACP_tdxBool fn_bIsWayOut(tdstNodeInterpret *p_stTree, tdstComport *p_stFrom, tdstScriptAI *p_stIntell)
{
    tdstComport *p_stFirst = (tdstComport *)p_stIntell->p_stComport;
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
/* The page opened by entry lEntry of page p_stParent (docs/PLAN.md "Vulkan renderer" VK3): the
   options page's rules, its ways out (fn_bIsWayOut) made ways back to p_stParent with the
   cursor on that entry, and the page's confirm rule. Made before p_stParent's confirm
   rule: without the expected nodes the page has no behaviour, and its entry keeps
   p_stParent (fn_bAddConfirmRule). */
static void fn_vPatchSubPage(tdstPage *p_stParent, long lEntry, tdstScriptAI *p_stIntell,
                             tdstComport *p_stOptions, unsigned char ucConfirmRule, tdstNodeInterpret *p_stConfirm,
                             long lBegin, tdstNodeInterpret *p_stSetup, long lSetup)
{
    tdstPage *p_stPage = p_stParent->a_stEntries[lEntry - 1].p_stSubPage;
    tdstNodeInterpret *p_stNew;
    unsigned char r, ucNbRules = 0;
    long lNb;

    p_stPage->stComport.ucNbRules = 0;
    p_stPage->stComport.p_stRules = p_stPage->a_stRules;
    p_stPage->stComport.p_stSchedule = NULL;
    for (r = 0; r < p_stOptions->ucNbRules; r++)
    {
        tdstNodeInterpret *p_stRule = p_stOptions->p_stRules[r].p_stNodeInterpret;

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
#ifdef USE_GLI_VK
    if (p_stPage == &gs_stGraphics)
        fn_bAddConfirmRule(p_stPage, p_stConfirm, lBegin, p_stSetup, lSetup, p_stIntell, C_szActionRendererRefresh);
#endif /* USE_GLI_VK */
    fn_bPatchCameraTarget(p_stPage, gp_stDynamicWorld, p_stOptions);
}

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
static ACP_tdxBool fn_bIsChoice(tdstNodeInterpret *p_stTree, long lThen, long lValue)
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
static ACP_tdxBool fn_bFindControlConfirm(tdstScriptAI *p_stIntell, tdstComport **p_p_stControl,
                                          unsigned char *p_ucRule, long *p_lChoice)
{
    unsigned long c;
    unsigned char r;

    for (c = 0; c < p_stIntell->ulNbComport; c++)
    {
        tdstComport *p_stComport = (tdstComport *)p_stIntell->p_stComport + c;

        for (r = 0; r < p_stComport->ucNbRules; r++)
        {
            tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret;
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
static long fn_lFindRuleTo(tdstComport *p_stComport, tdstComport *p_stTo)
{
    unsigned char r;
    long l;

    for (r = 0; r < p_stComport->ucNbRules; r++)
    {
        tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret;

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
static void fn_vAddControlEntry(tdstScriptAI *p_stIntell)
{
    unsigned long c;
    unsigned char r;

    for (c = 0; c < p_stIntell->ulNbComport; c++)
    {
        tdstComport *p_stComport = (tdstComport *)p_stIntell->p_stComport + c;

        for (r = 0; r < p_stComport->ucNbRules; r++)
        {
            tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret, *p_stNew;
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
            fn_vReplaceRule(&p_stComport->p_stRules[r], p_stNew);
        }
    }
}

/* p_stConfirm, lBegin, p_stSetup, lSetup: the options page's confirm rule and its control
   setup, as fn_vPatchMenuModel found them */
static void fn_vPatchPadPage(tdstScriptAI *p_stIntell, tdstComport *p_stOptions, tdstNodeInterpret *p_stConfirm,
                             long lBegin, tdstNodeInterpret *p_stSetup, long lSetup)
{
    tdstPage *p_stPage = &gs_stPadButtons;
    tdstComport *p_stControl;
    tdstNodeInterpret *p_stControlConfirm, *p_stBranch, *p_stNew;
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
        tdstNodeInterpret *p_stRule = p_stControl->p_stRules[r].p_stNodeInterpret;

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
    fn_vReplaceRule(&p_stControl->p_stRules[ucConfirmRule], p_stNew);
}

/* The page's confirm rule, made from the options page's p_stConfirm (its first nodes: If,
   the button condition and its button, Then; the control page setup's choice at lBegin - 5):
   one entry: If <confirm> Then { 0x171 <action>; <page setup> }; more: each in the setup's
   choice "If <selected entry> = n Then", with the cursor on that entry; an entry that opens a
   page waits first with the options page's frozen wait (its node after Then), as the
   original's pages do when they change, so the page opened does not take the same press. With szRefresh, the
   same without the button test (every frame), 0x171 called with szRefresh: the procedure
   skips the setup unless the page is to be drawn again */
static ACP_tdxBool fn_bAddConfirmRule(tdstPage *p_stPage, tdstNodeInterpret *p_stConfirm, long lBegin,
                                      tdstNodeInterpret *p_stSetup, long lSetup, tdstScriptAI *p_stIntell,
                                      char *szRefresh)
{
    long lChoice = (p_stPage->lNbEntries > 1) ? 5 : 0;
    long lExtra = M_lPageExtraNodes(p_stPage), lEntry, lNb;
    long lWait = fn_lFindFrozenWait(p_stConfirm), lNbWait = 0;
    tdstNodeInterpret *p_stRule;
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
        p_stRule[l + 1].uParam.szString = (szRefresh != NULL) ? szRefresh : fn_szEntryAction(p_stPage, lEntry);
        p_stRule[l + 1].ucDepth = (unsigned char)(ucDepth + 1);
        l += 2;
        if (p_stTarget != p_stPage && lNbWait > 0)
        {
            fn_vCopyNodes(p_stRule + l, p_stConfirm + lWait, lNbWait, (int)ucDepth - (int)p_stConfirm[lWait].ucDepth);
            l += lNbWait;
        }
        lNb = fn_lCopyPageSetup(p_stTarget, p_stRule + l, p_stSetup, lSetup, ucDepth, p_stIntell, lSelected);
        if (p_stTarget != p_stPage)
            fn_vKeepCursor(p_stTarget, p_stRule + l, lNb);
        l += lNb;
    }
    p_stRule[l] = p_stConfirm[fn_lTreeLength(p_stConfirm) - 1];   /* end of tree */
    p_stPage->a_stRules[p_stPage->stComport.ucNbRules++].p_stNodeInterpret = p_stRule;
    return TRUE;
}

static void fn_vPatchMenuModel(tdstScriptAI *p_stIntell)
{
    tdstPage *p_stPage = &gs_stPortOptions;
    tdstComport *p_stOptions;
    tdstNodeInterpret *p_stConfirm, *p_stSetup;
    unsigned char ucConfirmRule, r;
    long lBegin, lEnd, lSetup, lNb, lWait, lNbWait, lEntry;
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
    /* the pages opened from this one, before its confirm rule */
    for (lEntry = 1; lEntry <= p_stPage->lNbEntries; lEntry++)
    {
        if (p_stPage->a_stEntries[lEntry - 1].p_stSubPage != NULL)
            fn_vPatchSubPage(p_stPage, lEntry, p_stIntell, p_stOptions, ucConfirmRule, p_stConfirm, lBegin, p_stSetup, lSetup);
    }

    /* the page behaviour: the options page's other rules (its way back to the main menu),
       then: If <confirm> Then { 0x171 <action>; <page setup> } */
    p_stPage->stComport.p_stRules = p_stPage->a_stRules;
    p_stPage->stComport.p_stSchedule = NULL;
    p_stPage->stComport.ucNbRules = 0;
    for (r = 0; r < p_stOptions->ucNbRules; r++)
    {
        tdstNodeInterpret *p_stRule = p_stOptions->p_stRules[r].p_stNodeInterpret, *p_stCopy;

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
        tdstComport *p_stComport = (tdstComport *)p_stIntell->p_stComport + c;
        for (r = 0; r < p_stComport->ucNbRules; r++)
        {
            tdstNodeInterpret *p_stTree = p_stComport->p_stRules[r].p_stNodeInterpret, *p_stNew;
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
                fn_vReplaceRule(&p_stComport->p_stRules[r], p_stNew);
            }
            fn_vPatchTexts(p_stComport->p_stRules[r].p_stNodeInterpret);
        }
        if (p_stComport->p_stSchedule != NULL)
            fn_vPatchTexts(p_stComport->p_stSchedule->p_stNodeInterpret);
    }
    fn_vPatchPadPage(p_stIntell, p_stOptions, p_stConfirm, lBegin, p_stSetup, lSetup);
    fn_vWriteEntryStates();
}

/*----------------------------------------------------------------------------------------*/
/* The menu actor: the one whose behaviours call procedure 0x171 with a web address */
static tdstScriptAI *fn_p_stFindMenuModel(HIE_tdstSuperObject *p_stSO)
{
    HIE_tdstSuperObject *p_stChild;
    tdstScriptAI *p_stFound;

    if (p_stSO == NULL)
        return NULL;
    if (p_stSO->ulTypeOfLinkedObject == HIE_C_ulActor && p_stSO->hLinkedObject.p_Void != NULL)
    {
        tdstEngineObject *p_stObject = (tdstEngineObject *)p_stSO->hLinkedObject.p_Void;
        struct tdstBrain_ *p_stBrain = (struct tdstBrain_ *)p_stObject->h_Brain;

        if (p_stBrain != NULL && p_stBrain->p_stMind != NULL && p_stBrain->p_stMind->p_stAIModel != NULL)
        {
            tdstScriptAI *p_stIntell = p_stBrain->p_stMind->p_stAIModel->p_stScriptAIIntell;
            unsigned long c;
            unsigned char r;

            for (c = 0; p_stIntell != NULL && c < p_stIntell->ulNbComport; c++)
            {
                tdstComport *p_stComport = (tdstComport *)p_stIntell->p_stComport + c;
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
    tdstScriptAI *p_stIntell;

    fn_vReadSettings();
#ifdef RAYMAN2_REGRESS
    /* the regression scenarios keep the original menu; R2_REGRESS_ADVSET=1 tests the page */
    if (REGRESS_fn_bActive() && (getenv("R2_REGRESS_ADVSET") == NULL || strcmp(getenv("R2_REGRESS_ADVSET"), "1") != 0))
        return;
#endif /* RAYMAN2_REGRESS */
    if ((p_stIntell = fn_p_stFindMenuModel(gp_stDynamicWorld)) != NULL)
        fn_vPatchMenuModel(p_stIntell);
}

void GAM_fn_vAdvancedSettingsBeforeUnload(void)
{
    long lEntry;

    fn_vRestoreModels();
    /* an actor still in one of the pages finds no rule there until its behaviour is reset */
    gs_stPortOptions.stComport.ucNbRules = 0;
    for (lEntry = 0; lEntry < gs_stPortOptions.lNbEntries; lEntry++)
    {
        if (gs_stPortOptions.a_stEntries[lEntry].p_stSubPage != NULL)
            gs_stPortOptions.a_stEntries[lEntry].p_stSubPage->stComport.ucNbRules = 0;
    }
    gs_stPadButtons.stComport.ucNbRules = 0;
    fn_vFreeTrees();
}
