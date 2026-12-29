/* Regression harness (fork-only; compiled with RAYMAN2_REGRESS, active when R2_REGRESS_OUT is set).
 *
 * Same input -> same engine state per frame, in any build. While a run is active:
 *   - time is virtual: every timer channel reads frame * frequency / 60, so each frame lasts
 *     exactly 1/60 s whatever the machine does (REGRESS_fn_bGetCounter);
 *   - the LCG pool and the random table use fixed seeds (REGRESS_C_ulLcgSeed / ulRandSeed);
 *   - input comes from a script (R2_REGRESS_INPUT) through the keyboard device's read method;
 *     mouse and joystick read nothing, so the devices plugged in do not matter. With
 *     R2_REGRESS_RECORD the real keyboard is read instead and written in the script format;
 *   - once the menu has played REGRESS_C_lSettleFrames frames, the level R2_REGRESS_LEVEL is
 *     requested the way GAM_fn_vAskToChangeLevel requests one; R2_REGRESS_FRAMES frames after
 *     it plays, the process exits. With R2_REGRESS_SLOT=N the save folder SlotN is loaded first,
 *     the way the menu's load does, so the level plays with that game's progress (powers, lums);
 *   - R2_REGRESS_LEVEL may be a list "A,B,C" (a sweep): when a level has played R2_REGRESS_FRAMES
 *     frames, the next one is requested in the same run, with the random indices the table's init
 *     gives (each level starts as if it were the first, whatever the levels before it drew); a level
 *     that does not start within REGRESS_C_lStartTimeout frames of its request is skipped. Every
 *     request (also of a single level) writes the line "# level NAME" (and "# skipped NAME")
 *     before the frames that follow; tools/regress.py skips '#' lines;
 *   - R2_REGRESS_PRESENT=N: the driver presents every Nth frame only (0: never), so the run is
 *     not held to the display's refresh (fn_vFlip);
 *   - a frame is one logic step; R2_REGRESS_DRAWS=N draws N times per
 *     step (REGRESS_fn_lStepsToDo), which must leave every line unchanged; R2_REGRESS_BLEND=t
 *     draws t of the way from the previous step (default 1, REGRESS_fn_bGetBlendFactor);
 *     R2_REGRESS_STEPS=N runs N steps in every display frame (as a display slower than the
 *     step), which must leave every line unchanged as well;
 *   - R2_REGRESS_MODE="FRAME:SLOT[,FRAME:SLOT...]" asks for the display mode SLOT (0: 640 x 480,
 *     1: 800 x 600, 2: 1024 x 768) at that frame of every level, as the options menu's script does
 *     (GLI_fn_lRequestNewDisplayMode): the driver is closed and opened again;
 *   - R2_REGRESS_DRIVER="FRAME:NAME[,FRAME:NAME...]" changes to the renderer driver NAME (ubi.ini's
 *     GLI_DllFile: GliGL3, GliVK) at that frame of every level (GLI_fn_lRequestNewDriver);
 *   - R2_REGRESS_SHOT=DIR writes the picture of the frames R2_REGRESS_SHOT_FRAMES="A,B,C-D,..." of
 *     every level (the menu's without a level) as DIR/LEVEL_FRAME.bmp, with several draws per step
 *     DIR/LEVEL_FRAME_DRAW.bmp (fn_vTakePicture). It needs R2_REGRESS_PRESENT=1.
 *
 * Output (R2_REGRESS_OUT): one line per frame, "frame hash field=value ...", the state the previous
 * frame left: engine structure fields (no pointers, handles or real-time counts), main actor
 * global matrix, number and global matrices of the dynamic world's actors, random indices and
 * table (not the MMG LCG: protection state only), and how many sprites, single triangles and single
 * lines the frame sent to the display driver (the 2D objects; the same count can be taken on retail
 * at the driver entry points), and how many 3D elements it sent. Per actor of the dynamic world:
 * the standard game values (types, capabilities, hit points, custom bits, flags) and the designer
 * variables of the scalar types (no pointers, no arrays), as one digest each.
 * tools/regress.py compares two files.
 *
 * Input script: lines "FIRST LAST KEY[,KEY...]", frames counted from the level start (frame 0 =
 * first frame the level plays), KEY a DirectInput scan code (0x1E) or a name from s_a_stKeyName.
 * '#' starts a comment.
 */

#include "cpa_std.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL_video.h>

#include "app/regress.h"
#include "GAM/GamSave.h"
#include "GAM.h"
#include "GAM/GamOpt.h"
#include "SPO.h"
#include "POS.h"
#include "MMG/Specif/PC_Init.h"
#define D_RND_Input_StructureDefine   /* the table and indices are read, as MMG/Specif/PC_DscFile.c */
#include "RND/RND.h"
#include "TMR/TimerPrv.h"
#include "TMR/Timer.h"
#include "INO/INO.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/Specif/InitRast.h"
#include "GLI/Specif/GLI_Drivers.h"
#include "AI.h"
#include "AI/AI_Struc.h"
#include "AI/DsgMem.h"

extern INO_tdhDevice INO_PC_g_a_hDevices[INO_C_wNbMaxDevice];   /* INO/INO.c */
extern unsigned char GAM_g_ucSaveGameBeforeChangeLevel;                /* GAM/GAM_engine.c */
extern unsigned char __cdecl fn_bLoadGameFromSlot(unsigned long ulSlotId); /* GAM/GamSave.c */
extern unsigned char __cdecl SAI_fn_bInitAllWhen(unsigned short eUserFlags); /* SAI/SAI_Pub.c */
extern unsigned char __cdecl GAM_PC_fn_ucIsSaveSlotPathValid(unsigned long ulSlotId); /* GAM/GamSave.c */
extern long __cdecl GAM_PC_fn_lGetSaveSlotId(long lSlotId);           /* GAM/GamSave.c */

#define REGRESS_C_ulFps            60
#define REGRESS_C_lSettleFrames    60
#define REGRESS_C_ulCounterRate    10000000ul   /* channels 1 and 2: the performance counter's rate on Windows */
#define REGRESS_C_ulMaxScriptLines 65536   /* a recorded script has one line per frame with a key down */
#define REGRESS_C_lMaxPath         260   /* a path from the environment (MAX_PATH on Windows) */
#define REGRESS_C_lMaxLevels       128   /* names in a sweep's R2_REGRESS_LEVEL */
#define REGRESS_C_lMaxLevelList    (REGRESS_C_lMaxLevels * _MAX_NAME_LEVEL)
#define REGRESS_C_lMaxModes        16    /* display modes in R2_REGRESS_MODE */
#define REGRESS_C_lMaxShots        32    /* frames or ranges in R2_REGRESS_SHOT_FRAMES */
#define REGRESS_C_lStartTimeout    3600  /* frames from a request to the level's first frame */

typedef struct REGRESS_tdstScriptLine_
{
    long          lFirst;
    long          lLast;
    unsigned char a_ucKey[8];
    int           iNbKeys;
} REGRESS_tdstScriptLine;

static int            gs_iActive = -1;            /* -1 = environment not read yet */
static FILE          *gs_p_stOut;
static FILE          *gs_p_stRecord;
static char           gs_szLevel[_MAX_NAME_LEVEL];   /* the level of the list being played */
static char           gs_a_szLevel[REGRESS_C_lMaxLevels][_MAX_NAME_LEVEL];
static int            gs_iNbLevel;
static int            gs_iLevel;                  /* index of gs_szLevel in gs_a_szLevel */
static unsigned long  gs_ulRequestFrame;          /* gs_ulFrame of the last request */
static unsigned long  gs_ulPresentEvery = 1;      /* R2_REGRESS_PRESENT (fn_vFlip) */
static unsigned long  gs_ulDrawsPerStep = 1;      /* R2_REGRESS_DRAWS (REGRESS_fn_lStepsToDo) */
static unsigned long  gs_ulStepsPerDraw = 1;      /* R2_REGRESS_STEPS (REGRESS_fn_lStepsToDo) */
static float          gs_xBlendFactor = 1.0f;     /* R2_REGRESS_BLEND (REGRESS_fn_bGetBlendFactor) */
static unsigned long  gs_ulDraw;                  /* display frames started so far */
static unsigned long  gs_ulSlot;   /* R2_REGRESS_SLOT: save folder loaded before the level (0 = none) */
static long           gs_lFrames = 1800;
static unsigned long  gs_ulFrame;                 /* frames started so far (virtual clock) */
static long           gs_lPlayingFrames;          /* menu frames played before the request */
static int            gs_bRequested;
static long           gs_lLevelStart = -1;        /* gs_ulFrame of the level's first frame */
static REGRESS_tdstScriptLine gs_a_stScript[REGRESS_C_ulMaxScriptLines];
static int            gs_iNbScript;
static struct { long lFrame; long lSlot; } gs_a_stMode[REGRESS_C_lMaxModes];   /* R2_REGRESS_MODE */
static int            gs_iNbMode;
static struct { long lFrame; char szName[16]; } gs_a_stDriver[REGRESS_C_lMaxModes];  /* R2_REGRESS_DRIVER */
static int            gs_iNbDriver;
static char           gs_szShotFolder[REGRESS_C_lMaxPath];   /* R2_REGRESS_SHOT */
static struct { long lFirst; long lLast; } gs_a_stShot[REGRESS_C_lMaxShots];   /* R2_REGRESS_SHOT_FRAMES */
static int            gs_iNbShot;
static INO_fn_wMethod gs_a_pfnRealRead[INO_C_wNbMaxDevice];

static const struct { const char *szName; unsigned char ucCode; } s_a_stKeyName[] = {
    { "ESC", 0x01 }, { "ENTER", 0x1C }, { "SPACE", 0x39 }, { "A", 0x1E }, { "Q", 0x10 },
    { "LCTRL", 0x1D }, { "LSHIFT", 0x2A }, { "UP", 0xC8 }, { "DOWN", 0xD0 }, { "LEFT", 0xCB },
    { "RIGHT", 0xCD }, { "NUM0", 0x52 }, { "J", 0x24 }, { "F1", 0x3B }
};

/* ---- environment and files ---------------------------------------------------------------- */

static int fn_bEnv(const char *szName, char *szOut, unsigned long ulSize)
{
    const char   *szValue = getenv(szName);
    unsigned long ulLen   = szValue != NULL ? (unsigned long)strlen(szValue) : 0;
    if (ulLen != 0 && ulLen < ulSize) {
        memcpy(szOut, szValue, ulLen + 1);
    }

    return ulLen != 0 && ulLen < ulSize;
}

static int fn_iParseKey(const char *szTok, unsigned char *p_ucOut)
{
    int i;
    if (szTok[0] == '0' && (szTok[1] == 'x' || szTok[1] == 'X')) {
        *p_ucOut = (unsigned char)strtoul(szTok, NULL, 16);
        return 1;
    }
    for (i = 0; i < (int)(sizeof(s_a_stKeyName) / sizeof(s_a_stKeyName[0])); i++) {
        if (_stricmp(szTok, s_a_stKeyName[i].szName) == 0) {
            *p_ucOut = s_a_stKeyName[i].ucCode;
            return 1;
        }
    }
    return 0;
}

static void fn_vLoadScript(const char *szPath)
{
    FILE *p_stFile = fopen(szPath, "rt");
    char  szLine[256];
    if (p_stFile == NULL) {
        return;
    }
    while (fgets(szLine, sizeof(szLine), p_stFile) != NULL) {
        REGRESS_tdstScriptLine *p_stLine;
        char *p_cHash = strchr(szLine, '#');
        char  szKeys[200];
        char *szTok;
        if (gs_iNbScript >= REGRESS_C_ulMaxScriptLines) {
            fprintf(stderr, "regress: %s has more than %d lines, the rest is ignored\n", szPath,
                    (int)REGRESS_C_ulMaxScriptLines);
            break;
        }
        p_stLine = &gs_a_stScript[gs_iNbScript];
        if (p_cHash != NULL) {
            *p_cHash = 0;
        }
        if (sscanf(szLine, "%ld %ld %199s", &p_stLine->lFirst, &p_stLine->lLast, szKeys) != 3) {
            continue;
        }
        p_stLine->iNbKeys = 0;
        for (szTok = strtok(szKeys, ","); szTok != NULL && p_stLine->iNbKeys < 8; szTok = strtok(NULL, ",")) {
            if (fn_iParseKey(szTok, &p_stLine->a_ucKey[p_stLine->iNbKeys])) {
                p_stLine->iNbKeys++;
            }
        }
        gs_iNbScript++;
    }
    fclose(p_stFile);
}

/* R2_REGRESS_LEVEL: names separated by commas. */
static void fn_vReadLevels(void)
{
    static char s_szList[REGRESS_C_lMaxLevelList];
    char *szTok;
    if (!fn_bEnv("R2_REGRESS_LEVEL", s_szList, sizeof(s_szList))) {
        return;
    }
    for (szTok = strtok(s_szList, ","); szTok != NULL; szTok = strtok(NULL, ",")) {
        if (gs_iNbLevel >= REGRESS_C_lMaxLevels) {
            fprintf(stderr, "regress: more than %d levels, the rest is ignored\n", (int)REGRESS_C_lMaxLevels);
            break;
        }
        if (szTok[0] != 0) {
            strncpy(gs_a_szLevel[gs_iNbLevel], szTok, _MAX_NAME_LEVEL - 1);
            gs_iNbLevel++;
        }
    }
    if (gs_iNbLevel > 0) {
        strcpy(gs_szLevel, gs_a_szLevel[0]);
    }
}

/* R2_REGRESS_MODE: FRAME:SLOT pairs separated by commas. */
static void fn_vReadModes(void)
{
    char  szList[REGRESS_C_lMaxPath];
    char *szTok;
    if (!fn_bEnv("R2_REGRESS_MODE", szList, sizeof(szList))) {
        return;
    }
    for (szTok = strtok(szList, ","); szTok != NULL && gs_iNbMode < REGRESS_C_lMaxModes; szTok = strtok(NULL, ",")) {
        if (sscanf(szTok, "%ld:%ld", &gs_a_stMode[gs_iNbMode].lFrame, &gs_a_stMode[gs_iNbMode].lSlot) == 2
            && gs_a_stMode[gs_iNbMode].lSlot >= 0 && gs_a_stMode[gs_iNbMode].lSlot <= 2) {
            gs_iNbMode++;
        }
    }
}

/* R2_REGRESS_DRIVER: FRAME:NAME pairs separated by commas. */
static void fn_vReadDrivers(void)
{
    char  szList[REGRESS_C_lMaxPath];
    char *szTok;
    if (!fn_bEnv("R2_REGRESS_DRIVER", szList, sizeof(szList))) {
        return;
    }
    for (szTok = strtok(szList, ","); szTok != NULL && gs_iNbDriver < REGRESS_C_lMaxModes; szTok = strtok(NULL, ",")) {
        if (sscanf(szTok, "%ld:%15s", &gs_a_stDriver[gs_iNbDriver].lFrame, gs_a_stDriver[gs_iNbDriver].szName) == 2) {
            gs_iNbDriver++;
        }
    }
}

/* ---- pictures ----------------------------------------------------------------------------- */

/* The draw the next flip shows: the flip comes at the start of a display frame and shows what the
 * one before it drew (fn_vEngine). Kept as that frame ends (REGRESS_fn_lStepsToDo), used once: the
 * loading screens flip too. */
static struct { long lFrame; unsigned long ulDraw; char szLevel[_MAX_NAME_LEVEL]; } gs_stShown = { -1, 0, "" };

static void fn_vKeepShown(void)
{
    gs_stShown.lFrame = gs_lLevelStart >= 0 ? (long)gs_ulFrame - 1 - gs_lLevelStart : -1;
    gs_stShown.ulDraw = (gs_ulDraw - 1) % gs_ulDrawsPerStep;
    strcpy(gs_stShown.szLevel, gs_iNbLevel > 0 ? gs_szLevel : "Menu");
}

static long __cdecl fn_bPictureWanted(void)
{
    long lFrame = gs_stShown.lFrame;
    int  i;
    gs_stShown.lFrame = -1;
    for (i = 0; lFrame >= 0 && i < gs_iNbShot; i++) {
        if (lFrame >= gs_a_stShot[i].lFirst && lFrame <= gs_a_stShot[i].lLast) {
            gs_stShown.lFrame = lFrame;
            return 1;
        }
    }
    return 0;
}

static void fn_vPut32(unsigned char *p_ucOut, unsigned long ulValue)
{
    int i;
    for (i = 0; i < 4; i++) {
        p_ucOut[i] = (unsigned char)(ulValue >> (8 * i));
    }
}

/* A 32-bit BMP, its rows bottom up */
static void __cdecl fn_vTakePicture(const unsigned char *p_ucTopRow, long lPitch, long lWidth, long lHeight)
{
    char          szPath[REGRESS_C_lMaxPath + _MAX_NAME_LEVEL + 32];
    char          szDraw[16] = "";
    unsigned char a_ucHeader[54] = { 'B', 'M' };
    unsigned long ulSize = (unsigned long)(lWidth * lHeight * 4);
    FILE         *p_stFile;
    long          l;
    if (gs_ulDrawsPerStep > 1) {
        sprintf(szDraw, "_%lu", gs_stShown.ulDraw);
    }
    sprintf(szPath, "%s/%s_%05ld%s.bmp", gs_szShotFolder, gs_stShown.szLevel, gs_stShown.lFrame, szDraw);
    gs_stShown.lFrame = -1;
    p_stFile = fopen(szPath, "wb");
    if (p_stFile == NULL) {
        return;
    }
    fn_vPut32(a_ucHeader + 2, 54 + ulSize);
    fn_vPut32(a_ucHeader + 10, 54);
    fn_vPut32(a_ucHeader + 14, 40);
    fn_vPut32(a_ucHeader + 18, (unsigned long)lWidth);
    fn_vPut32(a_ucHeader + 22, (unsigned long)lHeight);
    fn_vPut32(a_ucHeader + 26, 1ul | (32ul << 16));
    fn_vPut32(a_ucHeader + 34, ulSize);
    fwrite(a_ucHeader, 1, sizeof(a_ucHeader), p_stFile);
    for (l = lHeight - 1; l >= 0; l--) {
        fwrite(p_ucTopRow + l * lPitch, 1, (size_t)lWidth * 4, p_stFile);
    }
    fclose(p_stFile);
}

/* R2_REGRESS_SHOT, R2_REGRESS_SHOT_FRAMES: frames or FIRST-LAST ranges separated by commas. */
static void fn_vReadShots(void)
{
    char  szList[REGRESS_C_lMaxPath];
    char *szTok;
    if (!fn_bEnv("R2_REGRESS_SHOT", gs_szShotFolder, sizeof(gs_szShotFolder))
        || !fn_bEnv("R2_REGRESS_SHOT_FRAMES", szList, sizeof(szList))) {
        return;
    }
    for (szTok = strtok(szList, ","); szTok != NULL && gs_iNbShot < REGRESS_C_lMaxShots; szTok = strtok(NULL, ",")) {
        int iRead = sscanf(szTok, "%ld-%ld", &gs_a_stShot[gs_iNbShot].lFirst, &gs_a_stShot[gs_iNbShot].lLast);
        if (iRead == 1) {
            gs_a_stShot[gs_iNbShot].lLast = gs_a_stShot[gs_iNbShot].lFirst;
        }
        if (iRead >= 1) {
            gs_iNbShot++;
        }
    }
    GLI_g_p_fn_vTakePicture = fn_vTakePicture;
    GLI_g_p_fn_bPictureWanted = fn_bPictureWanted;
}

int __cdecl REGRESS_fn_bActive(void)
{
    char szBuf[REGRESS_C_lMaxPath];
    if (gs_iActive >= 0) {
        return gs_iActive;
    }
    gs_iActive = 0;
    if (!fn_bEnv("R2_REGRESS_OUT", szBuf, sizeof(szBuf))) {
        return 0;
    }
    gs_p_stOut = fopen(szBuf, "wt");
    if (gs_p_stOut == NULL) {
        return 0;
    }
    fn_vReadLevels();
    fn_vReadModes();
    fn_vReadDrivers();
    fn_vReadShots();
    if (fn_bEnv("R2_REGRESS_SLOT", szBuf, sizeof(szBuf))) {
        gs_ulSlot = (unsigned long)atol(szBuf);
    }
    if (fn_bEnv("R2_REGRESS_FRAMES", szBuf, sizeof(szBuf))) {
        gs_lFrames = atol(szBuf);
    }
    if (fn_bEnv("R2_REGRESS_PRESENT", szBuf, sizeof(szBuf))) {
        gs_ulPresentEvery = (unsigned long)atol(szBuf);
    }
    if (fn_bEnv("R2_REGRESS_DRAWS", szBuf, sizeof(szBuf)) && atol(szBuf) > 0) {
        gs_ulDrawsPerStep = (unsigned long)atol(szBuf);
    }
    if (fn_bEnv("R2_REGRESS_STEPS", szBuf, sizeof(szBuf)) && atol(szBuf) > 0) {
        gs_ulStepsPerDraw = (unsigned long)atol(szBuf);
    }
    if (fn_bEnv("R2_REGRESS_BLEND", szBuf, sizeof(szBuf))) {
        gs_xBlendFactor = (float)atof(szBuf);
    }
    if (fn_bEnv("R2_REGRESS_RECORD", szBuf, sizeof(szBuf))) {
        gs_p_stRecord = fopen(szBuf, "wt");
    } else if (fn_bEnv("R2_REGRESS_INPUT", szBuf, sizeof(szBuf))) {
        fn_vLoadScript(szBuf);
    }
    gs_iActive = 1;
    return 1;
}

/* ---- virtual clock ------------------------------------------------------------------------ */

int __cdecl REGRESS_fn_bGetCounter(short channel, void *p_vTarget)
{
    stTimerCount *p_stCount = (stTimerCount *)p_vTarget;
    unsigned __int64 ullTicks;
    if (!REGRESS_fn_bActive() || channel < 0 || channel > 2) {
        return 0;
    }
    ullTicks = (unsigned __int64)gs_ulFrame * a3_ulTimerFrequency[channel] / REGRESS_C_ulFps;
    p_stCount->m_ulLowPart  = (unsigned long)ullTicks;
    p_stCount->m_ulHighPart = (unsigned long)(ullTicks >> 32);
    return 1;
}

int __cdecl REGRESS_fn_bGetTickPerSecond(short channel, unsigned long *p_ulTicks)
{
    if (!REGRESS_fn_bActive() || channel < 0 || channel > 2) {
        return 0;
    }
    *p_ulTicks = channel == 0 ? 1000ul : REGRESS_C_ulCounterRate;
    return 1;
}

/* ---- input -------------------------------------------------------------------------------- */

static short fn_wReadNothing(INO_tdstDevice *hDevice)
{
    (void)hDevice;
    return 0;
}

static int fn_iDeviceIndex(INO_tdstDevice *hDevice)
{
    int i;
    for (i = 0; i < INO_C_wNbMaxDevice; i++) {
        if (INO_PC_g_a_hDevices[i] == hDevice) {
            return i;
        }
    }
    return -1;
}

static long fn_lScriptFrame(void)
{
    return gs_lLevelStart < 0 ? -1 : (long)(gs_ulFrame - 1) - gs_lLevelStart;
}

/* What a successful INO_fn_wReadKeyboard does, with the key buffer from the script. */
static short fn_wReadKeyboardScript(INO_tdstDevice *hDevice)
{
    INO_tdstKeyboardState *p_stState = (INO_tdstKeyboardState *)hDevice->m_p_stState;
    unsigned char *p_ucBuf;
    long lFrame = fn_lScriptFrame();
    int  i, k;

    if ((p_stState->m_ucStatus & INO_C_ucConnected) == 0) {
        return 0;
    }
    hDevice->m_ulLastTimeCount += 1;
    p_stState->wCurrentTab = (unsigned short)(1 - (short)p_stState->wCurrentTab);
    p_stState->m_ucStatus |= INO_C_ucAcquired;
    p_stState->m_ucStatus &= (unsigned char)~INO_C_ucAccessError;
    p_ucBuf = p_stState->a_ucTabKey[p_stState->wCurrentTab];
    memset(p_ucBuf, 0, 256);
    for (i = 0; i < gs_iNbScript; i++) {
        if (lFrame >= gs_a_stScript[i].lFirst && lFrame <= gs_a_stScript[i].lLast) {
            for (k = 0; k < gs_a_stScript[i].iNbKeys; k++) {
                p_ucBuf[gs_a_stScript[i].a_ucKey[k]] = INO_C_ucKeyDown;
            }
        }
    }
    return 1;
}

/* The real read, its key buffer written as script lines. */
static short fn_wReadKeyboardRecord(INO_tdstDevice *hDevice)
{
    INO_tdstKeyboardState *p_stState = (INO_tdstKeyboardState *)hDevice->m_p_stState;
    int   iIndex = fn_iDeviceIndex(hDevice);
    short wRet = (iIndex >= 0 && gs_a_pfnRealRead[iIndex] != NULL) ? gs_a_pfnRealRead[iIndex](hDevice) : 0;
    long  lFrame = fn_lScriptFrame();
    unsigned char *p_ucBuf = p_stState->a_ucTabKey[p_stState->wCurrentTab];
    int   i, bFirst = 1;

    if (lFrame < 0 || gs_p_stRecord == NULL) {
        return wRet;
    }
    for (i = 0; i < 256; i++) {
        if (p_ucBuf[i] & INO_C_ucKeyDown) {
            if (bFirst) {
                fprintf(gs_p_stRecord, "%ld %ld 0x%02X", lFrame, lFrame, i);
                bFirst = 0;
            } else {
                fprintf(gs_p_stRecord, ",0x%02X", i);
            }
        }
    }
    if (!bFirst) {
        fputc('\n', gs_p_stRecord);
        fflush(gs_p_stRecord); /* a run that crashes keeps every key up to the crash */
    }
    return wRet;
}

static void fn_vHookDevices(void)
{
    int i;
    for (i = 0; i < INO_C_wNbMaxDevice; i++) {
        INO_tdstDevice *hDevice = INO_PC_g_a_hDevices[i];
        INO_fn_wMethod pfnOurs;
        if (hDevice == NULL) {
            continue;
        }
        if (INO_M_uwType(hDevice) == INO_C_uwKeyboard) {
            pfnOurs = gs_p_stRecord ? fn_wReadKeyboardRecord : fn_wReadKeyboardScript;
        } else {
            pfnOurs = fn_wReadNothing;
        }
        if (hDevice->m_pfnRead != pfnOurs) {
            gs_a_pfnRealRead[i] = hDevice->m_pfnRead;
            hDevice->m_pfnRead = pfnOurs;
        }
    }
}

/* ---- 2D sends to the display driver ------------------------------------------------------- */

/* Sprites, single triangles and single lines reach the driver only through these GLI_DRV_g_*
 * pointers. They are wrapped as the input devices' read methods are; each frame line carries how
 * many calls went through each one during the frame. */
#define REGRESS_C_lSendSprite     0
#define REGRESS_C_lSendSpriteUV   1
#define REGRESS_C_lSendSpriteCol  2
#define REGRESS_C_lSendTriangles  3
#define REGRESS_C_lSendLine       4
#define REGRESS_C_lNbSend         5

/* 1 while the sends are counted: always without the fixed step; with it, from a step through the
   draw that follows it (further draws of the same step are not counted: REGRESS_fn_vBeforeDraw) */
static unsigned long gs_ulCountSend = 1;
static unsigned long gs_ulNbSendElement;   /* 3D elements: GLI_DRV_g_xSendElementTIToClip_TRIANGLES calls */
static void (*gs_pfnRealSendElement)(void *, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);

static unsigned long gs_a_ulNbSend[REGRESS_C_lNbSend];

/* the driver's sprite colours: 4 bytes (GLI/GLI_globals.h) */
typedef unsigned int REGRESS_tdxSpriteColor;

static void (*gs_pfnRealSendSprite)(struct GLI_tdstAligned2DVector_ *, MTH_tdxReal,
                                    struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);
static void (*gs_pfnRealSendSpriteUV)(struct GLI_tdstAligned2DVector_ *, MTH_tdxReal *, MTH_tdxReal,
                                      struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);
static void (*gs_pfnRealSendSpriteCol)(struct GLI_tdstAligned2DVector_ *, REGRESS_tdxSpriteColor *, MTH_tdxReal,
                                       struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);
static void (*gs_pfnRealSendTriangles)(struct GLI_tdstAligned2DVector_ *, struct GLI_tdst2DUVValues_ *,
                                       struct GLI_tdstInternalGlobalValuesFor3dEngine_ *);
static void (*gs_pfnRealSendLine)(struct GLD_tdstViewportAttributes_ *, struct GLI_tdstAligned3DVector_ *,
                                  struct GLI_tdstAligned2DVector_ *, struct GLI_tdstAligned3DVector_ *,
                                  struct GLI_tdstAligned2DVector_ *,
                                  struct GLI_tdstInternalGlobalValuesFor3dEngine_ *, long, struct GEO_tdstColor *);

static void fn_vSendSprite(struct GLI_tdstAligned2DVector_ *p_stVertex, MTH_tdxReal xZ,
                           struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    gs_a_ulNbSend[REGRESS_C_lSendSprite] += gs_ulCountSend;
    gs_pfnRealSendSprite(p_stVertex, xZ, p_stGlobals);
}

static void fn_vSendSpriteUV(struct GLI_tdstAligned2DVector_ *p_stVertex, MTH_tdxReal *p_xUV, MTH_tdxReal xZ,
                             struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    gs_a_ulNbSend[REGRESS_C_lSendSpriteUV] += gs_ulCountSend;
    gs_pfnRealSendSpriteUV(p_stVertex, p_xUV, xZ, p_stGlobals);
}

static void fn_vSendSpriteCol(struct GLI_tdstAligned2DVector_ *p_stVertex, REGRESS_tdxSpriteColor *p_ulColors,
                              MTH_tdxReal xZ, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    gs_a_ulNbSend[REGRESS_C_lSendSpriteCol] += gs_ulCountSend;
    gs_pfnRealSendSpriteCol(p_stVertex, p_ulColors, xZ, p_stGlobals);
}

static void fn_vSendTriangles(struct GLI_tdstAligned2DVector_ *p_stVertex, struct GLI_tdst2DUVValues_ *p_stUV,
                              struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    gs_a_ulNbSend[REGRESS_C_lSendTriangles] += gs_ulCountSend;
    gs_pfnRealSendTriangles(p_stVertex, p_stUV, p_stGlobals);
}

static void fn_vSendLine(struct GLD_tdstViewportAttributes_ *p_stVpt, struct GLI_tdstAligned3DVector_ *p_stVertex1,
                         struct GLI_tdstAligned2DVector_ *p_st2DVertex1, struct GLI_tdstAligned3DVector_ *p_stVertex2,
                         struct GLI_tdstAligned2DVector_ *p_st2DVertex2,
                         struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals, long lDrawModeMask,
                         struct GEO_tdstColor *p_stColor)
{
    gs_a_ulNbSend[REGRESS_C_lSendLine] += gs_ulCountSend;
    gs_pfnRealSendLine(p_stVpt, p_stVertex1, p_st2DVertex1, p_stVertex2, p_st2DVertex2, p_stGlobals, lDrawModeMask,
                       p_stColor);
}

/* Both callers pass two arguments (the element or a count, the globals): passed on as they come. */
static void fn_vSendElement(void *p_vElement, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_vGlobals)
{
    gs_ulNbSendElement += gs_ulCountSend;
    gs_pfnRealSendElement(p_vElement, p_vGlobals);
}

/* The present: the driver's flip waits for the display's refresh, the only real-time wait left in
 * a run (GLD_vSimulateFlipSynchroWithoutVSync returns at once). R2_REGRESS_PRESENT=N presents
 * every Nth frame, 0 never (default 1: every frame). The state the harness hashes is the engine's,
 * up to the driver calls: presenting less changes no field. A run that never presents does not
 * fill its pixels either: with OpenGL in software that is nearly all of its time. */
static void (*gs_pfnRealFlip)(void);

#define REGRESS_C_ulRasterizerDiscard   0x8C89      /* GL_RASTERIZER_DISCARD */
#ifdef WIN32
#define REGRESS_M_OpenGL                __stdcall   /* how its functions are called */
#else /* WIN32 */
#define REGRESS_M_OpenGL
#endif /* WIN32 */

/* At each flip: a driver bound since has a new context */
static void fn_vFillNothing(void)
{
    void (REGRESS_M_OpenGL *pfnEnable)(unsigned int) = SDL_GL_GetCurrentContext() == NULL ? NULL
        : (void (REGRESS_M_OpenGL *)(unsigned int))SDL_GL_GetProcAddress("glEnable");

    if (pfnEnable != NULL) {
        pfnEnable(REGRESS_C_ulRasterizerDiscard);
    }
}

static void fn_vFlip(void)
{
    if (gs_ulPresentEvery != 0 && gs_ulFrame % gs_ulPresentEvery == 0) {
        gs_pfnRealFlip();
    }
    if (gs_ulPresentEvery == 0) {
        fn_vFillNothing();
    }
}

/* The driver fills the pointers when it loads (and again if it is reloaded): wrap whatever is new. */
#define REGRESS_M_HookSend(pfnDrv, pfnReal, pfnOurs) \
    if ((pfnDrv) != NULL && (pfnDrv) != (pfnOurs)) { (pfnReal) = (pfnDrv); (pfnDrv) = (pfnOurs); }

static void fn_vHookDriver(void)
{
    REGRESS_M_HookSend(GLI_DRV_g_vSendSpriteToClip, gs_pfnRealSendSprite, fn_vSendSprite);
    REGRESS_M_HookSend(GLI_DRV_g_vSendSpriteToClipWithUV, gs_pfnRealSendSpriteUV, fn_vSendSpriteUV);
    REGRESS_M_HookSend(GLI_DRV_g_vSendSpriteToClipWithColors, gs_pfnRealSendSpriteCol, fn_vSendSpriteCol);
    REGRESS_M_HookSend(GLI_DRV_g_vSendSingleTrianglesToClip, gs_pfnRealSendTriangles, fn_vSendTriangles);
    REGRESS_M_HookSend(GLI_DRV_g_vSendSingleLineToClip, gs_pfnRealSendLine, fn_vSendLine);
    if (gs_ulPresentEvery != 1) {
        REGRESS_M_HookSend(GLI_DRV_g_vFlipDeviceWithSyncro, gs_pfnRealFlip, fn_vFlip);
    }
    if (GLI_DRV_g_xSendElementTIToClip_TRIANGLES != NULL
        && GLI_DRV_g_xSendElementTIToClip_TRIANGLES != fn_vSendElement) {
        gs_pfnRealSendElement = GLI_DRV_g_xSendElementTIToClip_TRIANGLES;
        GLI_DRV_g_xSendElementTIToClip_TRIANGLES = fn_vSendElement;
    }
}

/* ---- state hash --------------------------------------------------------------------------- */

/* FNV-1a 64 offset basis and prime, from 32-bit halves: no 64-bit literal suffix, which
 * differs per compiler (MSVC ui64, others ULL) */
#define REGRESS_C_ullFnvOffset  (((unsigned __int64)0xCBF29CE4UL << 32) | 0x84222325UL)
#define REGRESS_C_ullFnvPrime   (((unsigned __int64)0x00000100UL << 32) | 0x000001B3UL)

static unsigned __int64 gs_ullHash;
static char             gs_szLine[2048];
static int              gs_iLineLen;

static unsigned long fn_ulFnv32(const void *p_vData, unsigned long ulSize)
{
    const unsigned char *p_ucData = (const unsigned char *)p_vData;
    unsigned long ulHash = 0x811C9DC5u;
    while (ulSize--) {
        ulHash = ((ulHash ^ *p_ucData++) * 0x01000193u) & 0xFFFFFFFFu;
    }
    return ulHash;
}

static void fn_vAddText(const char *szName, const char *szValue)
{
    gs_iLineLen += _snprintf(gs_szLine + gs_iLineLen, sizeof(gs_szLine) - gs_iLineLen, " %s=%s", szName, szValue);
}

/* A field: into the frame hash, and onto the line as its own 32-bit digest. */
static void fn_vAddField(const char *szName, const void *p_vData, unsigned long ulSize)
{
    const unsigned char *p_ucData = (const unsigned char *)p_vData;
    unsigned long ulDigest = fn_ulFnv32(p_vData, ulSize);
    char szValue[16];
    unsigned long i;
    for (i = 0; i < ulSize; i++) {
        gs_ullHash = (gs_ullHash ^ p_ucData[i]) * REGRESS_C_ullFnvPrime;
    }
    sprintf(szValue, "%08lx", ulDigest);
    fn_vAddText(szName, szValue);
}

#define REGRESS_M_Field(name, lvalue) fn_vAddField(name, &(lvalue), sizeof(lvalue))

/* Bytes into a field's running 32-bit digest and into the frame hash. */
static void fn_vDigest(unsigned long *p_ulDigest, const void *p_vData, unsigned long ulSize)
{
    const unsigned char *p_ucData = (const unsigned char *)p_vData;
    unsigned long i;
    for (i = 0; i < ulSize; i++) {
        *p_ulDigest = ((*p_ulDigest ^ p_ucData[i]) * 0x01000193u) & 0xFFFFFFFFu;
        gs_ullHash = (gs_ullHash ^ p_ucData[i]) * REGRESS_C_ullFnvPrime;
    }
}

static void fn_vAddDigest(const char *szName, unsigned long ulDigest)
{
    char szValue[16];
    sprintf(szValue, "%08lx", ulDigest);
    fn_vAddText(szName, szValue);
}

#define REGRESS_M_Digest(p_ulDigest, lvalue) fn_vDigest(p_ulDigest, &(lvalue), sizeof(lvalue))

/* The engine's 32-bit integers (long, unsigned long; 8 bytes where long has 8 bytes): their four
 * low bytes, least significant first, as the 32-bit builds hold them, so every target hashes the
 * same bytes. */
static void fn_vDigestLongs(unsigned long *p_ulDigest, const void *p_vData, unsigned long ulCount)
{
    const unsigned long *p_ulData = (const unsigned long *)p_vData;
    unsigned char a_ucValue[4];
    unsigned long i;
    for (i = 0; i < ulCount; i++) {
        a_ucValue[0] = (unsigned char)(p_ulData[i] & 0xFFu);
        a_ucValue[1] = (unsigned char)((p_ulData[i] >> 8) & 0xFFu);
        a_ucValue[2] = (unsigned char)((p_ulData[i] >> 16) & 0xFFu);
        a_ucValue[3] = (unsigned char)((p_ulData[i] >> 24) & 0xFFu);
        fn_vDigest(p_ulDigest, a_ucValue, sizeof(a_ucValue));
    }
}

/* A position by member: its type as a 32-bit integer, then its vector and matrices (the 32-bit
 * layout has no padding, so these are the bytes of the whole record there). */
static void fn_vDigestPosition(unsigned long *p_ulDigest, const POS_tdstCompletePosition *p_stPosition)
{
    fn_vDigestLongs(p_ulDigest, &p_stPosition->ulType, 1);
    REGRESS_M_Digest(p_ulDigest, p_stPosition->stTranslationVectorPriv);
    REGRESS_M_Digest(p_ulDigest, p_stPosition->stRotationMatrixPriv);
    REGRESS_M_Digest(p_ulDigest, p_stPosition->stTransformMatrixPriv);
}

static void fn_vAddFieldLongs(const char *szName, const void *p_vData, unsigned long ulCount)
{
    unsigned long ulDigest = 0x811C9DC5u;
    fn_vDigestLongs(&ulDigest, p_vData, ulCount);
    fn_vAddDigest(szName, ulDigest);
}

static void fn_vAddFieldPosition(const char *szName, const POS_tdstCompletePosition *p_stPosition)
{
    unsigned long ulDigest = 0x811C9DC5u;
    fn_vDigestPosition(&ulDigest, p_stPosition);
    fn_vAddDigest(szName, ulDigest);
}

/* a long, an unsigned long, or an array of them */
#define REGRESS_M_FieldLongs(name, lvalue) fn_vAddFieldLongs(name, &(lvalue), sizeof(lvalue) / sizeof(long))
#define REGRESS_M_DigestLongs(p_ulDigest, lvalue) fn_vDigestLongs(p_ulDigest, &(lvalue), sizeof(lvalue) / sizeof(long))

/* Size of a designer variable whose value holds no pointer (DsgMem.h C_SizeOf*), 0 for the others:
 * pointers differ per run and per target, arrays carry a header. */
static unsigned long fn_ulDsgScalarSize(tdeDsgVarTypeId eType)
{
    switch (eType) {
    case eDsgVarType_Boolean:         return C_SizeOfBoolean;
    case eDsgVarType__128To127:       return C_SizeOf_128To127;
    case eDsgVarType_0To255:          return C_SizeOf0To255;
    case eDsgVarType__32768To32767:   return C_SizeOf_32768To32767;
    case eDsgVarType_0To65535:        return C_SizeOf0To65535;
    case eDsgVarType_Integer:         return C_SizeOfInteger;
    case eDsgVarType_PositiveInteger: return C_SizeOfPositiveInteger;
    case eDsgVarType_Float:           return C_SizeOfFloat;
    case eDsgVarType_Vector:          return C_SizeOfVector;
    case eDsgVarType_Text:            return C_SizeOfText;
    case eDsgVarType_Caps:            return C_SizeOfCaps;
    default:                          return 0;
    }
}

/* One actor's standard game values and scalar designer variables. */
static void fn_vAddActorGame(HIE_tdstSuperObject *p_stActor, unsigned long *p_ulGame,
                             unsigned long *p_ulDsg, long *p_lHitPoints)
{
    tdstEngineObject *p_stObject;
    MS_tdxHandleToStandardGame h_StdGame;
    MS_tdxHandleToBrain h_Brain;
    AI_tdstMind *p_stMind;
    unsigned char ucId;

    if (p_stActor->ulTypeOfLinkedObject != HIE_C_ulActor || p_stActor->hLinkedObject.p_Void == NULL) {
        return;
    }
    p_stObject = (tdstEngineObject *)p_stActor->hLinkedObject.p_Void;
    h_StdGame = p_stObject->h_StandardGame;
    if (h_StdGame != NULL) {
        REGRESS_M_DigestLongs(p_ulGame, h_StdGame->otObjectFamilyType);
        REGRESS_M_DigestLongs(p_ulGame, h_StdGame->otObjectModelType);
        REGRESS_M_DigestLongs(p_ulGame, h_StdGame->otObjectPersonalType);
        REGRESS_M_DigestLongs(p_ulGame, h_StdGame->ubf32Capabilities);
        REGRESS_M_Digest(p_ulGame, h_StdGame->ucHitPoints);
        REGRESS_M_Digest(p_ulGame, h_StdGame->ucHitPointsMax);
        REGRESS_M_Digest(p_ulGame, h_StdGame->ucHitPointsMaxMax);
        REGRESS_M_DigestLongs(p_ulGame, h_StdGame->ulCustomBits);
        REGRESS_M_Digest(p_ulGame, h_StdGame->ucPlatFormType);
        REGRESS_M_Digest(p_ulGame, h_StdGame->ucMiscFlags);
        *p_lHitPoints += h_StdGame->ucHitPoints;
    }
    h_Brain = (MS_tdxHandleToBrain)p_stObject->h_Brain;
    p_stMind = h_Brain != NULL ? h_Brain->p_stMind : NULL;
    if (p_stMind == NULL || M_GetDsgMem(p_stMind) == NULL || M_GetDsgMem(p_stMind)->p_p_stDsgVar == NULL
        || M_GetDsgVar(p_stMind) == NULL || M_GetDsgMemBuffer(p_stMind) == NULL) {
        return;
    }
    for (ucId = 0; ucId < M_GetDsgVar(p_stMind)->ucNbDsgVar; ucId++) {
        tdeDsgVarTypeId eType = M_GetDsgVarType(p_stMind, ucId);
        unsigned long ulSize = fn_ulDsgScalarSize(eType);
        if (eType == eDsgVarType_Integer || eType == eDsgVarType_PositiveInteger || eType == eDsgVarType_Text
            || eType == eDsgVarType_Caps) {
            fn_vDigestLongs(p_ulDsg, M_GetDsgVarAddr(p_stMind, ucId), 1);  /* long, unsigned long */
        } else if (ulSize != 0) {
            fn_vDigest(p_ulDsg, M_GetDsgVarAddr(p_stMind, ucId), ulSize);
        }
    }
}

/* Every actor of the dynamic world: their number, their global matrices in tree order (one
 * digest; covers what the main actor's matrix does not: enemies, AI, scripted objects), their game
 * values and designer variables (one digest each) and the sum of their hit points. Only while a
 * level plays: during a level change the tree is being rebuilt. */
static void fn_vAddWorld(void)
{
    HIE_tdstSuperObject *p_stChild;
    unsigned long ulMatrix = 0x811C9DC5u, ulGame = 0x811C9DC5u, ulDsg = 0x811C9DC5u;
    long  lNbActors = 0, lHitPoints = 0;
    char  szValue[16];

    if (g_stEngineStructure.eEngineMode != EM_ModePlaying || gp_stDynamicWorld == NULL) {
        fn_vAddText("world.nb", "-");
        fn_vAddText("world.matrix", "-");
        fn_vAddText("world.game", "-");
        fn_vAddText("world.dsg", "-");
        fn_vAddText("world.hp", "-");
        return;
    }
    for (p_stChild = gp_stDynamicWorld->hFirstElementDyn; p_stChild != NULL; p_stChild = p_stChild->hNextBrotherDyn) {
        if (p_stChild->hGlobalMatrix != NULL) {
            fn_vDigestPosition(&ulMatrix, p_stChild->hGlobalMatrix);
        }
        lNbActors++;
    }
    REGRESS_M_FieldLongs("world.nb", lNbActors);
    fn_vAddDigest("world.matrix", ulMatrix);
    for (p_stChild = gp_stDynamicWorld->hFirstElementDyn; p_stChild != NULL; p_stChild = p_stChild->hNextBrotherDyn) {
        fn_vAddActorGame(p_stChild, &ulGame, &ulDsg, &lHitPoints);
    }
    fn_vAddDigest("world.game", ulGame);
    fn_vAddDigest("world.dsg", ulDsg);
    sprintf(szValue, "%ld", lHitPoints);
    fn_vAddText("world.hp", szValue);
}

/* The 2D sends of the frame, as counts "sprite,uv,colors,triangles,lines" (readable: a missing
 * object shows as a lower count); then the counts restart for the next frame. */
static void fn_vAddSends(void)
{
    char szValue[64];
    {
        unsigned long ulDummy = 0;   /* the counts go into the frame hash; the line shows them as numbers */
        REGRESS_M_DigestLongs(&ulDummy, gs_a_ulNbSend);
    }
    sprintf(szValue, "%lu,%lu,%lu,%lu,%lu", gs_a_ulNbSend[REGRESS_C_lSendSprite], gs_a_ulNbSend[REGRESS_C_lSendSpriteUV],
            gs_a_ulNbSend[REGRESS_C_lSendSpriteCol], gs_a_ulNbSend[REGRESS_C_lSendTriangles],
            gs_a_ulNbSend[REGRESS_C_lSendLine]);
    fn_vAddText("drv.2d", szValue);
    memset(gs_a_ulNbSend, 0, sizeof(gs_a_ulNbSend));
    {
        unsigned long ulDummy = 0;   /* the count goes into the frame hash; the line shows it as a number */
        REGRESS_M_DigestLongs(&ulDummy, gs_ulNbSendElement);
    }
    sprintf(szValue, "%lu", gs_ulNbSendElement);
    fn_vAddText("drv.3d", szValue);
    gs_ulNbSendElement = 0;
}

static void fn_vHashFrame(void)
{
    tdstEngineStructure *p_stEng = &g_stEngineStructure;
    tdstEngineTimerStructure *p_stTimer = &p_stEng->stEngineTimer;
    char szValue[64];

    gs_ullHash = REGRESS_C_ullFnvOffset;
    gs_iLineLen = 0;

    sprintf(szValue, "%u", (unsigned)p_stEng->eEngineMode);
    fn_vAddText("mode", szValue);
    fn_vAddText("lvl", p_stEng->szLevelName[0] ? p_stEng->szLevelName : "-");
    REGRESS_M_Field("eng.mode", p_stEng->eEngineMode);
    REGRESS_M_Field("eng.level", p_stEng->szLevelName);
    REGRESS_M_Field("eng.next", p_stEng->szNextLevelName);
    REGRESS_M_Field("eng.input", p_stEng->eInputMode);
    REGRESS_M_Field("eng.fixmode", p_stEng->eDisplayFixMode);
    REGRESS_M_FieldLongs("eng.dispmode", p_stEng->ulDisplayMode);
    REGRESS_M_FieldLongs("tmr.trame", p_stTimer->ulTrameNumber);
    REGRESS_M_FieldLongs("tmr.delta", p_stTimer->ulDeltaTimerCount);
    REGRESS_M_FieldLongs("tmr.counter", p_stTimer->a_ulCounter);
    REGRESS_M_FieldLongs("tmr.useful", p_stTimer->ulUsefulDeltaTime);
    REGRESS_M_Field("tmr.framelen", p_stTimer->xFrameLength);
    fn_vAddFieldPosition("eng.mainpos", &p_stEng->stMainCharacterPosition);
    fn_vAddFieldPosition("eng.campos", &p_stEng->stMainCameraPosition);
    REGRESS_M_FieldLongs("eng.submap", p_stEng->lSubMapNumber);
    REGRESS_M_Field("eng.paused", p_stEng->bEngineIsInPaused);
    REGRESS_M_Field("eng.haspaused", p_stEng->bEngineHasInPaused);
    REGRESS_M_Field("eng.curlevel", p_stEng->ucCurrentLevel);
    REGRESS_M_Field("eng.prevlevel", p_stEng->ucPreviousLevel);
    REGRESS_M_Field("eng.exitid", p_stEng->ucExitIdToQuitPrevLevel);
    REGRESS_M_Field("eng.lvlcounter", p_stEng->ucLevelGlobalCounter);
    REGRESS_M_Field("eng.demo", p_stEng->xDemoMode);
    REGRESS_M_Field("eng.frozen", p_stEng->bEngineFrozen);
    REGRESS_M_Field("eng.resurect", p_stEng->bResurection);
    REGRESS_M_Field("eng.cammode", p_stEng->cCameraMode);
    if (p_stEng->g_hMainActor != NULL && p_stEng->g_hMainActor->hGlobalMatrix != NULL) {
        fn_vAddFieldPosition("actor.matrix", p_stEng->g_hMainActor->hGlobalMatrix);
    } else {
        fn_vAddText("actor.matrix", "-");
    }
    fn_vAddWorld();
    REGRESS_M_FieldLongs("rnd.index", RND_g_stRandomStructure.a_ulIndex);
    REGRESS_M_FieldLongs("rnd.max", RND_g_stRandomStructure.ulMaxValueInTable);
    if (RND_g_stRandomStructure.p_ulTable != NULL) {
        fn_vAddFieldLongs("rnd.table", RND_g_stRandomStructure.p_ulTable, RND_g_stRandomStructure.ulSizeOfTable);
    }
    fn_vAddSends();
}

/* ---- per frame ---------------------------------------------------------------------------- */

static void fn_vFinish(void)
{
    fclose(gs_p_stOut);
    if (gs_p_stRecord != NULL) {
        fclose(gs_p_stRecord);
    }
    exit(0);
}

/* The request GAM_fn_vAskToChangeLevel makes, for gs_szLevel. */
static void fn_vRequestLevel(void)
{
    tdstEngineStructure *p_stEng = &g_stEngineStructure;
    if (gs_iLevel > 0) {
        /* a sweep's later level: the indices RND_fn_vRemapRandomTable leaves */
        memset(RND_g_stRandomStructure.a_ulIndex, 0, sizeof(RND_g_stRandomStructure.a_ulIndex));
    }
    fprintf(gs_p_stOut, "# level %s\n", gs_szLevel);
    fflush(gs_p_stOut);   /* a run that crashes keeps every level up to the crash */
    strcpy(p_stEng->szNextLevelName, gs_szLevel);
    GAM_g_ucSaveGameBeforeChangeLevel = 0;
    p_stEng->eEngineMode = EM_ModeChangeLevel;
    gs_bRequested = 1;
    gs_ulRequestFrame = gs_ulFrame;
}

/* The level after gs_szLevel, requested at the next playing frame; the run ends after the last. */
static void fn_vNextLevel(void)
{
    if (++gs_iLevel >= gs_iNbLevel) {
        fn_vFinish();
    }
    strcpy(gs_szLevel, gs_a_szLevel[gs_iLevel]);
    gs_bRequested = 0;
    gs_lLevelStart = -1;
    gs_lPlayingFrames = 0;
}

static void fn_vScenario(void)
{
    tdstEngineStructure *p_stEng = &g_stEngineStructure;
    if (gs_szLevel[0] == 0) {
        if (gs_lLevelStart < 0 && p_stEng->eEngineMode == EM_ModePlaying) {
            gs_lLevelStart = (long)gs_ulFrame;           /* no level asked: script from the menu */
        }
        return;
    }
    if (!gs_bRequested) {
        if (p_stEng->eEngineMode != EM_ModePlaying) {
            gs_lPlayingFrames = 0;
        } else if (++gs_lPlayingFrames >= (gs_iLevel == 0 ? REGRESS_C_lSettleFrames : 1)) {
            if (gs_ulSlot != 0 && gs_iLevel == 0) {
                /* the menu's load (AI function 0x5b): slot -> HiddenSlot, player values read.
                   R2_REGRESS_SLOT names the folder (SlotN); the menu lists the folders by date */
                unsigned long ulEntry = 1;
                unsigned char bLoaded;
                while (GAM_PC_fn_ucIsSaveSlotPathValid(ulEntry)
                       && GAM_PC_fn_lGetSaveSlotId((long)ulEntry) != (long)gs_ulSlot) {
                    ulEntry++;
                }
                bLoaded = fn_bLoadGameFromSlot(ulEntry);
                g_stGameOptions.ulCurrentSlot = ulEntry;
                if (fn_bLoadPlayerSaveGameAfterLoadLevel() && bLoaded) {
                    SAI_fn_bInitAllWhen(4);
                }
            }
            fn_vRequestLevel();
        }
    } else if (gs_lLevelStart < 0 && p_stEng->eEngineMode == EM_ModePlaying
               && _stricmp(p_stEng->szLevelName, gs_szLevel) == 0) {
        gs_lLevelStart = (long)gs_ulFrame;
    } else if (gs_lLevelStart < 0 && gs_iNbLevel > 1
               && gs_ulFrame - gs_ulRequestFrame >= (unsigned long)REGRESS_C_lStartTimeout) {
        fprintf(gs_p_stOut, "# skipped %s\n", gs_szLevel);
        fn_vNextLevel();
    }
}

/* The display modes and drivers of R2_REGRESS_MODE and R2_REGRESS_DRIVER due at this frame of the level */
static void fn_vRequestMode(void)
{
    int i;
    for (i = 0; gs_lLevelStart >= 0 && i < gs_iNbMode; i++) {
        if ((long)gs_ulFrame - gs_lLevelStart == gs_a_stMode[i].lFrame) {
            GLI_fn_lRequestNewDisplayMode(gs_a_stMode[i].lSlot);
        }
    }
    for (i = 0; gs_lLevelStart >= 0 && i < gs_iNbDriver; i++) {
        if ((long)gs_ulFrame - gs_lLevelStart == gs_a_stDriver[i].lFrame) {
            GLI_fn_lRequestNewDriver(GLI_fn_p_stFindDriver(gs_a_stDriver[i].szName, ""));
        }
    }
}

void __cdecl REGRESS_fn_vBeforeFrame(void)
{
    if (!REGRESS_fn_bActive()) {
        return;
    }
    if (gs_ulFrame > 0) {
        fn_vHashFrame();
        /* two 32-bit halves: the text of %016I64x, in a form every C runtime takes */
        fprintf(gs_p_stOut, "%lu %08lx%08lx%s\n", gs_ulFrame - 1,
                (unsigned long)(gs_ullHash >> 32), (unsigned long)(gs_ullHash & 0xFFFFFFFFu), gs_szLine);
    }
    if (gs_lLevelStart >= 0 && (long)gs_ulFrame - gs_lLevelStart >= gs_lFrames) {
        if (gs_iNbLevel > 1) {
            fn_vNextLevel();
        } else {
            fn_vFinish();
        }
    }
    fn_vScenario();
    fn_vRequestMode();
    fn_vHookDevices();
    fn_vHookDriver();
    gs_ulFrame++;
    gs_ulCountSend = 1;
}

/* With the fixed step a frame of the run is a logic step: the virtual clock, the hash line and the
 * input script advance per step (REGRESS_fn_vBeforeFrame before each one). R2_REGRESS_DRAWS=N
 * draws N times per step (default 1): one display frame with the step, N-1 without. The draw path
 * changes no logic state, so every N gives the same lines (drv.* counts the first draw only).
 * R2_REGRESS_STEPS=N: N steps in every display frame instead (drv.* then counts the frame's draw
 * on its last step's line). */
long __cdecl REGRESS_fn_lStepsToDo(void)
{
    if (!REGRESS_fn_bActive()) {
        return -1;
    }
    fn_vKeepShown();
    if (gs_ulStepsPerDraw > 1) {
        return (long)gs_ulStepsPerDraw;
    }
    return gs_ulDraw++ % gs_ulDrawsPerStep == 0 ? 1 : 0;
}

void __cdecl REGRESS_fn_vBeforeDraw(void)
{
    if (!REGRESS_fn_bActive()) {
        return;
    }
    gs_ulCountSend = 0;
}

/* R2_REGRESS_BLEND=t: every draw stands t of the way from the previous step to the current one
 * (default 1: on the step, as the original draws). The blend is display only: every t gives the
 * same lines but the drawn counts. */
int __cdecl REGRESS_fn_bGetBlendFactor(float *p_xFactor)
{
    if (!REGRESS_fn_bActive()) {
        return 0;
    }
    *p_xFactor = gs_xBlendFactor;
    return 1;
}
