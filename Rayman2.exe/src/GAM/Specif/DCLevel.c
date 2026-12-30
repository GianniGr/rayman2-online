/*
 =======================================================================================
  Name        : DCLevel.c
  Description : Dreamcast levels: the engine's two calls (RAYMAN2_DREAMCAST_LEVELS,
                docs/PLAN.md "Dreamcast loading", 4.3c)

  GAM/Initeng.c calls fn_vDCLoadFix after the PC's fix reader and fn_vDCLoadLevel after
  the PC's level reader. In Dreamcast mode the level call loads the images (fix, level,
  texts), walks them, rebuilds the structures whose layout differs, relocates, then fills
  the globals the PC reader filled from the level header's map. The PC's fix stays (input,
  fonts), and the PC level's data stays loaded beside the Dreamcast one.
 =======================================================================================
 */

#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AI.h"
#include "AI/DsgMem.h"
#include "GAM/Always.h"
#include "GAM/Specif/PC_Session.h"
#include "FON/fonfont.h"
#include "GAM/PlayAnim/Interpol/a3x_mem.h"
#include "GAM/Family.h"
#include "GAM.h"
#include "GAM/Specif/PC_Init.h"
#include "GAM/ObjType.h"
#include "GAM/GAM_advset.h"
#include "GAM/STRUCTUR/Engmode.h"
#include "GLI/Cache.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/GLI_pvr.h"
#include "GLI/GLI_pvrtex.h"
#include "GLI.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/mater_st.h"
#include "GLI/Specif/PC_Texture.h"
#include "GLI/Specif/PC_TextureCompression.h"
#include "SPO.h"
#include "MMG/Specif/PC_SnaFile.h"
#include "GAM/Specif/DCLoad.h"
#include "GAM/Specif/DCWalk.h"
#include "GAM/Specif/DCConv.h"
#include "GAM/Specif/DCInput.h"

/* the data folder in the game folder, as on the disc; the ubi.ini section of the setting */
#define C_szDCFolder        "DCDATA"
#define C_szDCIniSection    "RAYMAN2"

/* the PC reader's globals the Dreamcast level replaces (GAM/Initeng.c) */
#include "MMG/Specif/PC_SNAReloc.h"
#include "GAM/Actions/Dynam.h"

/* Dreamcast mode: chosen at start (the setting takes effect at the next start) */
static unsigned char gs_bDCMode;
/* the PC reader's first level load clears a flag of the fix characters; later ones init
   their dynamics: the same for the Dreamcast's */
static unsigned char gs_bDCFirstLevelDone;

/* The animation bank (level header dwords 0-9 and 12, the PC's stack order). The next
   level's PC reader writes its own part through these pointers (up to the stack's maximum),
   so they get buffers of their own, as large as the Dreamcast array and the PC's stack. */
typedef struct tdstDCAnimArray_
{
    long lDword;            /* level header dword */
    long lStack;            /* tdstStacks index */
    unsigned long ulSize;   /* element size (the PC's; the Dreamcast's is the same, measured) */
    void **p_p_vGlobal;
} tdstDCAnimArray;

static const tdstDCAnimArray gs_a_stDCAnimArray[] =
{
    { 0, eStackA3dGENERAL, sizeof(tdstA3dGENERAL), (void **)&p_stA3dGENERAL },
    { 1, eStackVertexes, sizeof(MTH3D_tdstVector), (void **)&p_a3_xVectors },
    { 2, eStackQuaternions, 8, (void **)&p_a4_xQuaternions },
    { 3, eStackHierarchies, sizeof(tdstCouple), (void **)&p_stHierarchies },
    { 4, eStackNTTO, sizeof(tdstNTTO), (void **)&p_stNTTO },
    { 5, eStackOnlyFrames, sizeof(tdstOnlyFrame), (void **)&p_stOnlyFrames },
    { 6, eStackChannels, sizeof(tdstChannel), (void **)&p_stChannels },
    { 7, eStackFrames, sizeof(tdstFrame), (void **)&p_stFrames },
    { 8, eStackFramesKF, sizeof(int), (void **)&p_stFramesKF },
    { 9, eStackKeyFrames, sizeof(tdstKeyFrame), (void **)&p_stKeyFrames },
    { 12, eStackMorphData, 8, (void **)&p_stMorphData }
};
#define C_lDCNbAnimArrays ((long)(sizeof(gs_a_stDCAnimArray) / sizeof(gs_a_stDCAnimArray[0])))

static void *gs_a_p_vDCAnimArray[C_lDCNbAnimArrays];

/* A header dword after the relocation: a pointer in host memory */
static void *fn_p_vDCHeader(long lImage, long lDword)
{
    void *p_vValue;

    memcpy(&p_vValue, GAM_g_a_stDCImage[lImage].p_ucData + 4 * lDword, sizeof(void *));
    return p_vValue;
}

static unsigned long fn_ulDCHeaderValue(long lImage, long lDword)
{
    const unsigned char *p_ucData = GAM_g_a_stDCImage[lImage].p_ucData + 4 * lDword;

    return (unsigned long)p_ucData[0] | ((unsigned long)p_ucData[1] << 8)
         | ((unsigned long)p_ucData[2] << 16) | ((unsigned long)p_ucData[3] << 24);
}

/* Before the relocation: the bytes of each animation array, up to the next structure the
   level header names (the arrays follow one another in the image) or the image's end */
static unsigned char fn_bDCCopyAnimArrays(void)
{
    GAM_tdstDCImage *p_stLevel = &GAM_g_a_stDCImage[GAM_C_lDCLevel];
    unsigned long ulStart;
    unsigned long ulEnd;
    unsigned long ulOther;
    unsigned long ulCount;
    unsigned long ulMax;
    long lArray;
    long lDword;

    for (lArray = 0; lArray < C_lDCNbAnimArrays; lArray++)
    {
        fn_vDCFree(gs_a_p_vDCAnimArray[lArray]);
        gs_a_p_vDCAnimArray[lArray] = NULL;
    }
    for (lArray = 0; lArray < C_lDCNbAnimArrays; lArray++)
    {
        ulStart = fn_ulDCHeaderValue(GAM_C_lDCLevel, gs_a_stDCAnimArray[lArray].lDword);
        if (ulStart < p_stLevel->ulBase || ulStart - p_stLevel->ulBase >= p_stLevel->ulSize)
            return 0;
        ulEnd = p_stLevel->ulBase + p_stLevel->ulSize;
        for (lDword = 0; lDword < 44; lDword++)
        {
            ulOther = fn_ulDCHeaderValue(GAM_C_lDCLevel, lDword);
            if (ulOther > ulStart && ulOther < ulEnd)
                ulEnd = ulOther;
        }
        ulCount = (ulEnd - ulStart) / gs_a_stDCAnimArray[lArray].ulSize;
        ulMax = tdstStacks[gs_a_stDCAnimArray[lArray].lStack].ulMaxPos;
        gs_a_p_vDCAnimArray[lArray] = fn_p_vDCAlloc((ulCount > ulMax ? ulCount : ulMax) * gs_a_stDCAnimArray[lArray].ulSize);
        if (gs_a_p_vDCAnimArray[lArray] == NULL)
            return 0;
        memcpy(gs_a_p_vDCAnimArray[lArray], fn_p_ucDCAddress(ulStart), ulCount * gs_a_stDCAnimArray[lArray].ulSize);
    }
    return 1;
}

/* The fix characters of the level (the walk's records, in table order): the PC reader's
   fix object table and, for those with a super-object in the level, its record (super-
   object, the 3D data's matrix, flags, transparency, links) */
static void fn_vDCFixCharacters(void)
{
    GAM_tdstDCVisit *d_stEntry;
    unsigned long ulNbEntries;
    unsigned long ulEntry;
    unsigned char *p_ucEntry;
    struct tdstEngineObject_ *p_stPerso;
    HIE_tdstSuperObject *p_stSuperObject;
    MS_tdxHandleToStandardGame h_StdGame;

    ulNbEntries = fn_ulDCWalkVisits(eVisitFixCharacter, &d_stEntry);
    if (ulNbEntries > sizeof(SNA_g_stFixInfo.a_ulFixObject) / sizeof(SNA_g_stFixInfo.a_ulFixObject[0]))
        ulNbEntries = sizeof(SNA_g_stFixInfo.a_ulFixObject) / sizeof(SNA_g_stFixInfo.a_ulFixObject[0]);
    SNA_g_stFixInfo.ulNbFixObject = ulNbEntries;
    for (ulEntry = 0; ulEntry < ulNbEntries; ulEntry++)
    {
        p_ucEntry = fn_p_ucDCAddress(d_stEntry[ulEntry].ulAddress);
        memcpy(&p_stPerso, p_ucEntry, sizeof(void *));
        SNA_g_stFixInfo.a_ulFixObject[ulEntry] = (size_t)p_stPerso;
        if (d_stEntry[ulEntry].ulCount != 0x84 || p_stPerso == NULL)
            continue;
        memcpy(&p_stSuperObject, p_ucEntry + 4, sizeof(void *));
        h_StdGame = p_stPerso->h_StandardGame;
        fn_vStandardGameSetSuperObject(h_StdGame, p_stSuperObject);
        fn_vDCConvertMatrix(p_ucEntry + 0xC, (unsigned char *)p_stPerso->h_3dData + 0x18);
        memcpy(&p_stSuperObject->fTransparenceLevel, p_ucEntry + 8, 4);
        memcpy(&p_stSuperObject->ulFlags, p_ucEntry + 0x74, 4);
        memcpy(&p_stSuperObject->hNextBrotherDyn, p_ucEntry + 0x78, sizeof(void *));
        memcpy(&p_stSuperObject->hPrevBrotherDyn, p_ucEntry + 0x7C, sizeof(void *));
        memcpy(&p_stSuperObject->hFatherDyn, p_ucEntry + 0x80, sizeof(void *));
        if (!gs_bDCFirstLevelDone)
            h_StdGame->ucMiscFlags &= 0xF7;
        else if (p_stPerso->h_Dynam != NULL)
            fn_vDynamInit(p_stPerso, 0);
    }
    gs_bDCFirstLevelDone = 1;
}

/* The lists the PC reader completes after reading them: next brothers and fathers from the
   tail */
#define M_DCLinkObjectTypes(hAnchor)                                                          hTypeNext = NULL;                                                                        for (hType = g_stObjectTypes.hAnchor.hLastElementDyn; hType != NULL; hType = hType->hPrevBrotherDyn)     {                                                                                            hType->hNextBrotherDyn = hTypeNext;                                                      hType->hFatherDyn = &g_stObjectTypes.hAnchor;                                            hTypeNext = hType;                                                                   }

static void fn_vDCLinkLists(void)
{
    tdxHandleToFamilyList p_stFamilyNext;
    tdxHandleToFamilyList p_stFamily;
    ALW_tdxHandleToModelList hModelNext;
    ALW_tdxHandleToModelList hModel;
    tdhHandleToObjectTypeElement hTypeNext;
    tdhHandleToObjectTypeElement hType;

    p_stFamilyNext = NULL;
    for (p_stFamily = g_stEngineStructure.hFamilyList.hLastElementDyn; p_stFamily != NULL;
         p_stFamily = p_stFamily->hPrevBrotherDyn)
    {
        p_stFamily->hNextBrotherDyn = p_stFamilyNext;
        p_stFamily->hFatherDyn = &g_stEngineStructure.hFamilyList;
        p_stFamilyNext = p_stFamily;
    }
    hModelNext = NULL;
    for (hModel = g_stAlways.ALW_h_LstAlwaysModel.hLastElementDyn; hModel != NULL;
         hModel = hModel->hPrevBrotherDyn)
    {
        hModel->hNextBrotherDyn = hModelNext;
        hModel->hFatherDyn = &g_stAlways.ALW_h_LstAlwaysModel;
        hModelNext = hModel;
    }
    M_DCLinkObjectTypes(hFamilyType);
    M_DCLinkObjectTypes(hModelType);
    M_DCLinkObjectTypes(hPersonalType);
}

/* Copies the initial design variable buffer of every mind into its current one (the
   Dreamcast's current buffers hold only the fill byte) */
static void fn_vDCDesignVariables(void)
{
    GAM_tdstDCVisit *d_stDsgMem;
    unsigned long ulNbDsgMem;
    unsigned long ulDsgMem;
    tdstDsgMem *p_stDsgMem;

    ulNbDsgMem = fn_ulDCWalkVisits(eVisitDsgMem, &d_stDsgMem);
    for (ulDsgMem = 0; ulDsgMem < ulNbDsgMem; ulDsgMem++)
    {
        p_stDsgMem = (tdstDsgMem *)fn_p_ucDCAddress(d_stDsgMem[ulDsgMem].ulAddress);
        if (p_stDsgMem->p_p_stDsgVar == NULL || *p_stDsgMem->p_p_stDsgVar == NULL
            || p_stDsgMem->p_cDsgMemBufferInit == NULL || p_stDsgMem->p_cDsgMemBuffer == NULL)
            continue;
        memcpy(p_stDsgMem->p_cDsgMemBuffer, p_stDsgMem->p_cDsgMemBufferInit,
               (*p_stDsgMem->p_p_stDsgVar)->ulSize);
    }
}

/* The textures (docs/PLAN.md, Dreamcast loading, 4.3c3). The fix's and the level's texture
   lists (fix header dwords 37, 38; level header dwords 35, 36) name the textures in the order
   of the containers FIX.TEX and LEVEL/LEVEL.TEX (measured: all 78 levels, as TEXTURE_*.LOG
   lists them). Each texture, rebuilt as the PC's (GAM/Specif/DCConv.c), gets its PowerVR
   texture (GLI/GLI_pvrtex.c); the table of textures to create holds the fix's then the
   level's, in the memory channels the PC reader gives them (measured, Menu: fix 1, level 2).
   The PC level's textures were created before this call: they are created again. */
#define C_lDCMaxPvrSize     0x100000    /* an unpacked texture (measured, every container: at most 0x2AACC) */
#define C_ulDCFixChannel    1
#define C_ulDCLevelChannel  2
#define C_lDCNbTextureSlots 1024        /* GLI_gs_aDEFTableOfTextureAlreadyRead */

static unsigned char *gs_a_p_ucDCTextures[2];  /* the unpacked textures of the fix, the level */

/* the rebuilt texture is the PC's (GAM/Specif/DCConv.c: 0xC8 bytes, caps at 0x14, cycling
   mode at 0x45) */
typedef char tdDCTextureLayout[(sizeof(GLI_tdstTexture) == 0xC8 && offsetof(GLI_tdstTexture, ulTextureCaps) == 0x14
                                && offsetof(GLI_tdstTexture, ucCyclingMode) == 0x45) ? 1 : -1];

static void fn_vDCFreeTextures(void)
{
    GLI_fn_vUnallocAllTextures();
    GLI_fn_vResetPvrTextures();
    fn_vDCFree(gs_a_p_ucDCTextures[0]);
    fn_vDCFree(gs_a_p_ucDCTextures[1]);
    gs_a_p_ucDCTextures[0] = NULL;
    gs_a_p_ucDCTextures[1] = NULL;
}

/* Unpacks the container szPath (its textures dword aligned one after the other, into
   *p_p_ucData) and gives the list's ulCount textures their PowerVR textures, in order, each
   added to the table of textures from slot *p_lSlot on */
static unsigned char fn_bDCLoadTextures(const char *szPath, GLI_tdstTexture **d_p_stTexture, unsigned long ulCount,
                                        unsigned long ulChannel, unsigned char **p_p_ucData, long *p_lSlot)
{
    unsigned char *p_ucContainer;
    unsigned char *p_ucTemp;
    unsigned char *p_ucData = NULL;
    unsigned long ulContainerSize;
    unsigned long ulIndex = 0;
    long lPos = 4;
    long lSize = -1;
    long lTotal = 0;
    long lDone;
    unsigned char bOk = 0;

    p_ucContainer = fn_p_ucDCReadFile(szPath, 4, &ulContainerSize);
    if (p_ucContainer == NULL)
        return 0;
    p_ucTemp = (unsigned char *)fn_p_vDCAlloc(C_lDCMaxPvrSize);
    if (p_ucTemp != NULL && d_p_stTexture != NULL && memcmp(p_ucContainer, "LZSS", 4) == 0)
    {
        while ((lSize = GLI_fn_lUnpackNextPvr(p_ucContainer, (long)ulContainerSize, &lPos, p_ucTemp,
                                              C_lDCMaxPvrSize)) > 0)
        {
            lTotal += (lSize + 3) & ~3L;
            ulIndex++;
        }
    }
    if (lSize == 0 && ulIndex == ulCount && lTotal > 0)
        p_ucData = (unsigned char *)fn_p_vDCAlloc((unsigned long)lTotal);
    if (p_ucData != NULL)
    {
        bOk = 1;
        lPos = 4;
        lDone = 0;
        for (ulIndex = 0; bOk && ulIndex < ulCount; ulIndex++)
        {
            lSize = GLI_fn_lUnpackNextPvr(p_ucContainer, (long)ulContainerSize, &lPos, p_ucData + lDone,
                                          lTotal - lDone);
            bOk = lSize > 0 && *p_lSlot < C_lDCNbTextureSlots && d_p_stTexture[ulIndex] != NULL
                  && GLI_fn_bAddPvrTexture(d_p_stTexture[ulIndex], p_ucData + lDone, lSize);
            if (bOk)
            {
                GLI_gs_aDEFTableOfTextureAlreadyRead[*p_lSlot] = d_p_stTexture[ulIndex];
                GLI_gs_aDEFTableOfTextureMemoryChannels[*p_lSlot] = ulChannel;
                (*p_lSlot)++;
                lDone += (lSize + 3) & ~3L;
            }
        }
    }
    *p_p_ucData = p_ucData;
    fn_vDCFree(p_ucTemp);
    fn_vDCFree(p_ucContainer);
    return bOk;
}

static void fn_vDCTextures(const char *szLevel)
{
    char szPath[2 * _MAX_NAME_LEVEL + 16];
    long lSlot = 0;
    unsigned char bOk;

    bOk = fn_bDCLoadTextures(C_szDCFolder "/FIX.TEX", (GLI_tdstTexture **)fn_p_vDCHeader(GAM_C_lDCFix, 38),
                             fn_ulDCHeaderValue(GAM_C_lDCFix, 37), C_ulDCFixChannel, &gs_a_p_ucDCTextures[0], &lSlot);
    sprintf(szPath, C_szDCFolder "/%s/%s.TEX", szLevel, szLevel);
    bOk = fn_bDCLoadTextures(szPath, (GLI_tdstTexture **)fn_p_vDCHeader(GAM_C_lDCLevel, 36),
                             fn_ulDCHeaderValue(GAM_C_lDCLevel, 35), C_ulDCLevelChannel, &gs_a_p_ucDCTextures[1],
                             &lSlot) && bOk;
    fprintf(stderr, "DCLoad: %s: %ld textures%s\n", szLevel, lSlot, bOk ? "" : " (not all)");
    GLI_gs_lNumberOfTextureToCreate = lSlot;
    GLI_vComputeTextures();
}

/* The texts (docs/PLAN.md, Dreamcast loading, 4.3c4). The Dreamcast scripts' text handles
number the console's tables, not the PC's: the language's (the text table at the start of
the language's .LNG, fix header dword 0 its console address, dword 2 its count; the five
files share the numbering) and the common one (the localisation, fix header dword 5, names
it at +0xC as the original tdstLanguage). The console loads the current language's file
only; here each language entry of the font module gets its own file, named by the engine's
language table (the codes the ini and the language page use), so the engine's current
language picks its texts at any time, as on the PC. */
#define C_lDCMaxLanguages   8

static tdstLanguage gs_a_stDCLanguage[C_lDCMaxLanguages];
static unsigned char *gs_a_p_ucDCLanguageFile[C_lDCMaxLanguages];
static char **gs_a_d_szDCLanguageTexts[C_lDCMaxLanguages];

static void fn_vDCFreeTexts(void)
{
    long lLanguage;

    for (lLanguage = 0; lLanguage < C_lDCMaxLanguages; lLanguage++)
    {
        fn_vDCFree(gs_a_p_ucDCLanguageFile[lLanguage]);
        fn_vDCFree(gs_a_d_szDCLanguageTexts[lLanguage]);
        gs_a_p_ucDCLanguageFile[lLanguage] = NULL;
        gs_a_d_szDCLanguageTexts[lLanguage] = NULL;
    }
}

/* The folder names on the disc: upper case */
static void fn_vDCUpper(char *szName)
{
    for (; *szName; szName++)
        *szName = (char)toupper((unsigned char)*szName);
}

/* Language lLanguage's code in the engine's language table, upper case (its file's name) */
static void fn_vDCLanguageName(long lLanguage, char *szName, unsigned long ulSize)
{
    strncpy(szName, ((tdstLanguageStructure *)g_stEngineStructure.p_stLanguageTable)[lLanguage].szLanguageCode,
            ulSize - 1);
    szName[ulSize - 1] = '\0';
    fn_vDCUpper(szName);
}

/* TEXTS/szLanguage.LNG with its text table (ulCount console addresses from ulBase on) as host
   pointers into it; 0 when the file is missing or a text lies outside it */
static unsigned char fn_bDCLoadLanguage(long lLanguage, const char *szLanguage, unsigned long ulBase,
                                        unsigned long ulCount)
{
    char szPath[64];
    unsigned char *p_ucData;
    char **d_szTexts;
    unsigned long ulSize;
    unsigned long ulText;
    unsigned long ulOffset;

    if (strlen(szLanguage) + sizeof(C_szDCFolder "/TEXTS/.LNG") > sizeof(szPath))
        return 0;
    sprintf(szPath, C_szDCFolder "/TEXTS/%s.LNG", szLanguage);
    p_ucData = fn_p_ucDCReadFile(szPath, 4 * ulCount, &ulSize);
    d_szTexts = (char **)fn_p_vDCAlloc(ulCount * sizeof(char *));
    gs_a_p_ucDCLanguageFile[lLanguage] = p_ucData;
    gs_a_d_szDCLanguageTexts[lLanguage] = d_szTexts;
    if (p_ucData == NULL || d_szTexts == NULL)
        return 0;
    for (ulText = 0; ulText < ulCount; ulText++)
    {
        ulOffset = ((unsigned long)p_ucData[4 * ulText] | ((unsigned long)p_ucData[4 * ulText + 1] << 8)
                    | ((unsigned long)p_ucData[4 * ulText + 2] << 16) | ((unsigned long)p_ucData[4 * ulText + 3] << 24))
                   - ulBase;
        if (ulOffset < 4 * ulCount || ulOffset >= ulSize || memchr(p_ucData + ulOffset, 0, ulSize - ulOffset) == NULL)
            return 0;
        d_szTexts[ulText] = (char *)p_ucData + ulOffset;
    }
    gs_a_stDCLanguage[lLanguage].d_pTextsArray = d_szTexts;
    return 1;
}

static void fn_vDCTexts(void)
{
    unsigned char *p_ucLocalisation = (unsigned char *)fn_p_vDCHeader(GAM_C_lDCFix, 5);
    unsigned long ulCount = fn_ulDCHeaderValue(GAM_C_lDCFix, 2);
    tdstLanguage *p_stCommon;
    char szLanguage[32];
    long lLanguage;
    long lLoaded = 0;

    fn_vDCFreeTexts();
    if (p_ucLocalisation == NULL || ulCount == 0 || ulCount > 0xFFFF
        || FON_g_stGeneral.uwNumberOfLanguages > C_lDCMaxLanguages
        || FON_g_stGeneral.uwNumberOfLanguages > g_stEngineStructure.ucNbLanguages)
    {
        fprintf(stderr, "DCLoad: texts not loaded\n");
        return;
    }
    memcpy(&p_stCommon, p_ucLocalisation + 0xC, sizeof(p_stCommon));
    for (lLanguage = 0; lLanguage < FON_g_stGeneral.uwNumberOfLanguages; lLanguage++)
    {
        /* a language without its file keeps the image's table (the current language's) */
        gs_a_stDCLanguage[lLanguage].d_pTextsArray = (char **)fn_p_vDCHeader(GAM_C_lDCFix, 0);
        gs_a_stDCLanguage[lLanguage].uwMaxNumberOfTexts = (unsigned short)ulCount;
        gs_a_stDCLanguage[lLanguage].uwNumberOfTexts = (unsigned short)ulCount;
        fn_vDCLanguageName(lLanguage, szLanguage, sizeof(szLanguage));
        if (fn_bDCLoadLanguage(lLanguage, szLanguage, GAM_g_a_stDCImage[GAM_C_lDCTexts].ulBase, ulCount))
            lLoaded++;
        else
            fprintf(stderr, "DCLoad: no texts for %s\n", szLanguage);
    }
    FON_g_stGeneral.d_sLanguageArray = gs_a_stDCLanguage;
    FON_g_stGeneral.p_stCommonLanguage = p_stCommon;
    fprintf(stderr, "DCLoad: texts %lu in %ld of %u languages, common %u\n", ulCount, lLoaded,
            FON_g_stGeneral.uwNumberOfLanguages, p_stCommon ? p_stCommon->uwNumberOfTexts : 0);
}

void fn_vDCLoadFix(void)
{
    char szValue[8];
    SNA_PC_tdhFile hFile;

    szValue[0] = '\0';
    GAM_fn_vReadStringInUbiIniFile(C_szDCIniSection, GAM_C_szIniDreamcastLevels, sizeof(szValue), szValue);
    gs_bDCMode = 0;
    if (strcmp(szValue, "1") != 0)
        return;
    hFile = SNA_fn_hOpenFile(C_szDCFolder "/FIX.DAT", SNA_PC_C_ulAccessRead);
    if (hFile == SNA_PC_C_hInvalidFile)
        return;
    SNA_fn_bCloseFile(hFile);
    gs_bDCMode = 1;
}

void fn_vDCLoadLevel(void)
{
    char szLevel[_MAX_NAME_LEVEL];
    char szLanguage[32];
    GAM_tdstDCWalkResult stWalk;
    GAM_tdstDCConvResult stConv;
    long lWrong;
    long lArray;

    if (!gs_bDCMode)
        return;
    fn_vDCFreeTextures();

    strncpy(szLevel, fn_p_szGetLevelName(), sizeof(szLevel) - 1);
    szLevel[sizeof(szLevel) - 1] = '\0';
    fn_vDCUpper(szLevel);
    /* the image's .LNG: the engine's current language (fn_vDCTexts gives each language its own) */
    fn_vDCLanguageName(g_stEngineStructure.ucCurrentLanguage < g_stEngineStructure.ucNbLanguages ? g_stEngineStructure.ucCurrentLanguage : 0,
                       szLanguage, sizeof(szLanguage));

    fn_vDCWalkFree();
    fn_vDCConvFree();
    if (!fn_bDCLoadImages(C_szDCFolder, szLevel, szLanguage))
    {
        fprintf(stderr, "DCLoad: %s: no Dreamcast data (%s)\n", szLevel, szLanguage);
        return;
    }
    if (!fn_bDCWalk(&stWalk) || !fn_bDCConvert(&stConv) || !fn_bDCCopyAnimArrays())
    {
        fprintf(stderr, "DCLoad: %s: out of memory\n", szLevel);
        fn_vDCFreeImages();
        return;
    }
    lWrong = fn_lDCRelocateSlots();
    fprintf(stderr, "DCLoad: %s: %lu slots, %lu anomalies, %lu unaligned; %lu rebuilt, %lu unmapped; relocation %ld\n",
            szLevel, stWalk.ulSlots, stWalk.ulAnomalies, stWalk.ulUnaligned, stConv.ulElements,
            stConv.ulUnmapped, lWrong);
    if (lWrong != 0)
    {
        fn_vDCFreeImages();
        return;
    }

    /* the PC level's AI models, for the input map, while the PC reader's globals stand */
    fn_vDCInputNotePCModels();

    /* level header (docs/PLAN.md, 4.3c1 header map) */
    for (lArray = 0; lArray < C_lDCNbAnimArrays; lArray++)
        *gs_a_stDCAnimArray[lArray].p_p_vGlobal = gs_a_p_vDCAnimArray[lArray];
    gp_stActualWorld = (HIE_tdstSuperObject *)fn_p_vDCHeader(GAM_C_lDCLevel, 13);
    gp_stDynamicWorld = (HIE_tdstSuperObject *)fn_p_vDCHeader(GAM_C_lDCLevel, 14);
    gp_stInactiveDynamicWorld = (HIE_tdstSuperObject *)fn_p_vDCHeader(GAM_C_lDCLevel, 15);
    SECT_hFatherSector = (HIE_tdstSuperObject *)fn_p_vDCHeader(GAM_C_lDCLevel, 16);
    g_hLoadedSuperObjectRoot = SECT_hFatherSector;
    gs_hFirstSubMapPosition = (GAM_PC_tdstMapLinkPos *)(size_t)fn_ulDCHeaderValue(GAM_C_lDCLevel, 17);
    memcpy(&g_stAlways, fn_p_vDCHeader(GAM_C_lDCLevel, 18), 0x1C);
    SNA_g_stFixInfo.p_ulFixInfo = (unsigned int *)fn_p_vDCHeader(GAM_C_lDCFix, 29);
    if (SNA_g_stFixInfo.p_ulFixInfo != NULL)
    {
        *SNA_g_stFixInfo.p_ulFixInfo = (unsigned int)(size_t)fn_p_vDCHeader(GAM_C_lDCLevel, 19);
        if (*SNA_g_stFixInfo.p_ulFixInfo != 0)
            *(unsigned int **)((size_t)*SNA_g_stFixInfo.p_ulFixInfo + 4) = SNA_g_stFixInfo.p_ulFixInfo;
    }
    memcpy(&g_stObjectTypes, fn_p_vDCHeader(GAM_C_lDCLevel, 20), sizeof(tdstObjectType));
    g_stEngineStructure.a_hViewportArray = fn_p_vDCHeader(GAM_C_lDCLevel, 26);
    memcpy(&g_stEngineStructure.hFamilyList, fn_p_vDCHeader(GAM_C_lDCLevel, 28), 0xC);
    memcpy(&g_stEngineStructure.hAlwaysActiveCharactersList,
           fn_p_vDCHeader(GAM_C_lDCLevel, 29), 0xC);
    g_stEngineStructure.g_hMainActor = (HIE_tdstSuperObject *)fn_p_vDCHeader(GAM_C_lDCLevel, 30);
    g_stEngineStructure.g_hNextMainActor = (HIE_tdstSuperObject *)fn_p_vDCHeader(GAM_C_lDCLevel, 31);
    g_stEngineStructure.h_StdCamCaracter = (HIE_tdstSuperObject *)fn_p_vDCHeader(GAM_C_lDCLevel, 32);
    g_stEngineStructure.lSubMapNumber = (long)fn_ulDCHeaderValue(GAM_C_lDCLevel, 33);
    fn_vDCLinkLists();
    fn_vDCFixCharacters();
    fn_vDCDesignVariables();
    fn_vDCInputMapButtons();
    fn_vDCTexts();
    fn_vDCTextures(szLevel);
}
