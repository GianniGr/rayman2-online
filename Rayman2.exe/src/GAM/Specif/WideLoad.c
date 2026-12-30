/*
 =======================================================================================
  Name        : WideLoad.c
  Description : level loading for targets with wide pointers: the roots of the fix and level
                structures, read from the .gpt streams (RAYMAN2_WIDE_LEVELS, docs/PLAN.md
                "64-bit data")

  The .gpt streams hold the engine's globals that point into the fix and level images
  (worlds, fix objects, always list, engine structure, animation stacks, ...). They are read
  here in the order of the engine's own reads (GAM/Initeng.c: the fix's after Fix.gpt is
  opened, the level's in fn_vInitLevelLoop), with the retail sizes of the blocks the engine
  reads whole; every pointer is a root of the per-module loaders' walk. Where the engine's
  order depends on the data (the fix objects that have a super-object in the level), the data
  are the engine's: a fix object has a record when its perso has a super-object, which the
  previous level set (the fix image does not hold it).
  On x86 the engine has read the same streams before (the check compares the two); the
  stream must end where the file ends, with every slot of its table met.
  The level's objects are then built from the roots by the per-module loaders
  (GAM_fn_vWideLoadLevel), and on x86 checked against the engine's (GAM_fn_vWideCheck).
 =======================================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "GAM.h"
#include "GAM/PlayAnim.h"
#include "SPO.h"
#include "GAM/Specif/WideLoad.h"

/* the engine's fix objects: the persos the fix keeps from level to level (GAM/Initeng.c) */
#include "MMG/Specif/PC_SNAReloc.h"

/* retail sizes of what the engine reads from the .gpt streams */
#define C_ulSizeofFixBlock          0xAC    /* GAM/Initeng.c: aucFixBlock5002C0 */
#define C_ulSizeofInput             0xB20   /* IPT_tdstInput */
#define C_ulSizeofFontGeneral       0x14    /* FON_tdstGeneral */
#define C_ulFontNumberOfLanguages   0x08
#define C_ulFontLanguageArray       0x0C
#define C_ulFontCommonLanguage      0x10
#define C_ulSizeofMatrix            0x58    /* POS_tdstCompletePosition */
#define C_ulSizeofAlways            0x1C    /* g_stAlways */
#define C_ulSizeofObjectTypes       0x24    /* tdstObjectType: three anchors */
#define C_ulSizeofObjectTypeAnchor  0x0C
#define C_ulObjectTypeAnchorLast    0x04
#define C_ulSizeofEngineStructure   0xC30   /* tdstEngineStructure */
#define C_ulNbMatrixStack           50
#define C_ulNbAnimStacks            13      /* p_stA3dGENERAL ... SNA_g_stFixInfo */
#define C_ulNbTextGeoObjects        10
/* tdstStackInfos (ulPosAlloc, ulStackPos, ulMaxPos, ulResetPos), eStackNbMax of them */
#define C_ulNbStacks                12
#define C_ulStackEvents             10      /* eStackEvents */
#define C_ulStackMorphData          11      /* eStackMorphData */
#define C_ulStackMaxPos             8       /* tdstStackInfos: ulMaxPos */
/* elements of the stacks read raw (GAM/A3d.h), in eStack order; the events (0xC) are relocated */
static const unsigned long gs_a_ulStackElementSize[C_ulNbStacks] =
{
    0x38, 12, 8, 4, 6, 10, 0x10, 2, 4, 0x24, 0x0C, 8
};

/* retail offsets read from the images */
#define C_ulPersoStandardGame       0x04    /* the perso's standard game */
#define C_ulStdGameSuperObject      0x0C    /* the standard game's super-object */
#define C_ulSuperObjectType         0x00    /* HIE_tdstSuperObject: type, then the linked object */
#define C_ulSuperObjectLinked       0x04
#define C_ulSuperObjectTypeActor    2
#define C_ulPerso3dData             0x00
#define C_ul3dDataMatrix            0x18
#define C_ulGeoObjectElements       0x14    /* GEO_tdstGeometricObject: d_stListOfElements */
#define C_ulEngineFamilyListLast    0x1E4   /* tdstEngineStructure: hFamilyList.hLastElementDyn */
#define C_ulEngineAlwaysActiveFirst 0x1EC   /* tdstEngineStructure: hAlwaysActiveCharactersList.hFirstElementDyn */
#define C_ulEngineGameViewportCamera 0x148  /* tdstEngineStructure: p_stGameViewportCamera */
#define C_ulEngineFixAttributesCamera 0x1C4 /* tdstEngineStructure: stFixAttributes3D's p_stCam */
#define C_ulEngineFixCamera         0x1CC   /* tdstEngineStructure: p_stFixCamera */
#define C_ulEngineViewportArray     0x1D0   /* tdstEngineStructure: a_hViewportArray */
#define C_ulEngineLanguageTable     0x204   /* tdstEngineStructure: p_stLanguageTable */
#define C_ulEngineNbLanguages       0xC29   /* tdstEngineStructure: ucNbLanguages */
#define C_ulInputNbEntryElement     0x700   /* IPT_tdstInput: ulNumberOfEntryElement */

/* What the level's .gpt patches into a fix object that has a super-object in the level
   (GAM/Initeng.c): the super-object's matrix in the perso's 3D data, its flags, brothers,
   father and transparence. */
typedef struct tdstFixPatch_
{
    SNA_tdxWideAddress xCharacter;
    SNA_tdxWideAddress xEntry;              /* the super-object in the level, 0 for none */
    unsigned long      a_ulMatrix[C_ulSizeofMatrix / 4];
    unsigned long      ulFlags;
    unsigned long      ulTransparence;
    SNA_tdxWideAddress xNextBrother;
    SNA_tdxWideAddress xPrevBrother;
    SNA_tdxWideAddress xFather;
} tdstFixPatch;

#define C_ulMaxFixObjects           20      /* SNA_g_stFixInfo.a_ulFixObject */
#define C_ulMiscFlagFirstLevel      0xF7    /* the engine clears bit 3 at the first level */
#define C_lMaxDifferences           32

static tdstFixPatch gs_a_stFixPatch[C_ulMaxFixObjects];
static unsigned long gs_ulNbFixPatches;
static unsigned char gs_bFirstLevelDone;

/* the check: per kind */
typedef struct tdstCheckCount_
{
    unsigned long ulBuilt;
    unsigned long ulChecked;
    unsigned long ulSkipped;        /* fix objects after the first level (changed by play), or not in an image */
    unsigned long ulFields;
    unsigned long ulDifferences;
    unsigned long ulDeferred;       /* deferred fields the engine has set */
} tdstCheckCount;

typedef void (*tdfn_vWideCheck)(void *_p_vNative, void *_p_vEngine);

static const tdfn_vWideCheck gs_a_fn_vCheck[eWideKindNbKinds] =
{
    NULL, HIE_fn_vWideCheckSuperObject, HIE_fn_vWideCheckMatrix, GAM_fn_vWideCheckCharacter,
    GAM_fn_vWideCheckStandardGame, GAM_fn_vWideCheck3dData, GAM_fn_vWideCheckBrain, AI_fn_vWideCheckMind,
    AI_fn_vWideCheckAIModel, AI_fn_vWideCheckScriptAI, AI_fn_vWideCheckComport, AI_fn_vWideCheckTree,
    AI_fn_vWideCheckNode, AI_fn_vWideCheckMacro, AI_fn_vWideCheckIntelligence, AI_fn_vWideCheckActionTable,
    AI_fn_vWideCheckActionEntry, AI_fn_vWideCheckDsgVar, AI_fn_vWideCheckDsgMem, NULL,
    GAM_fn_vWideCheckFamily, GAM_fn_vWideCheckState, GAM_fn_vWideCheckTransition, GAM_fn_vWideCheckProhibit,
    GAM_fn_vWideCheckObjectsTable, GAM_fn_vWideCheckObjectsTableElement, GAM_fn_vWideCheckEventInTable,
    GAM_fn_vWideCheckVector, GAM_fn_vWideCheckBoundingSphere, HIE_fn_vWideCheckParallelBox,
    DNM_fn_vWideCheckMecIdCard, GMT_fn_vWideCheckGameMaterial, GMT_fn_vWideCheckCollideMaterial,
    DNM_fn_vWideCheckMecMatCharacteristics, GAM_fn_vWideCheckAnim, PO_fn_vWideCheckPhysicalObject,
    IPO_fn_vWideCheckInstanciatedPhysicalObject, ISI_fn_vWideCheckRLI, NULL, NULL,
    GEO_fn_vWideCheckVisualSet, PCS_fn_vWideCheckCollideSet, GEO_fn_vWideCheckGeometricObject,
    GEO_fn_vWideCheckElementIndexedTriangles, GEO_fn_vWideCheckElementSprites, GEO_fn_vWideCheckSprite,
    GEO_fn_vWideCheckElementSpheres, GEO_fn_vWideCheckElementCones, GEO_fn_vWideCheckElementAlignedBoxes,
    GEO_fn_vWideCheckElementPoints, COL_fn_vWideCheckOctree,
    COL_fn_vWideCheckOctreeNode, DNM_fn_vWideCheckDynam, DNM_fn_vWideCheckDynamics, DNM_fn_vWideCheckReport,
    DNM_fn_vWideCheckParsingDatas, CAM_fn_vWideCheckCineinfo, CAM_fn_vWideCheckInternalCineinfo,
    GAM_fn_vWideCheckMicro, GAM_fn_vWideCheckWay, GAM_fn_vWideCheckCollSet, GAM_fn_vWideCheckZdxList,
    GAM_fn_vWideCheckGeoZdxElement, GAM_fn_vWideCheckCsaList, GAM_fn_vWideCheckZoneSetEncapsulation,
    GAM_fn_vWideCheckZoneSetList, GAM_fn_vWideCheckZdxIndexElement, GAM_fn_vWideCheckSound,
    GAM_fn_vWideCheckMSLight, GAM_fn_vWideCheckSectInfo, SECT_fn_vWideCheckSector,
    SECT_fn_vWideCheckCharacterNode, SECT_fn_vWideCheckStaticLight, SECT_fn_vWideCheckDNMLightNode,
    SECT_fn_vWideCheckGraphicInteraction, SECT_fn_vWideCheckCollisionInteraction,
    SECT_fn_vWideCheckActivityInteraction, SECT_fn_vWideCheckSoundInteraction, SECT_fn_vWideCheckSoundEvent,
    GLI_fn_vWideCheckLight, WP_fn_vWideCheckWayPoint, WP_fn_vWideCheckGraph, WP_fn_vWideCheckGraphNode,
    WP_fn_vWideCheckListOfArc, WP_fn_vWideCheckArc, AI_fn_vWideCheckString,
    GLI_fn_vWideCheckVisualMaterial, GLI_fn_vWideCheckAnimatedTextureNode, GLI_fn_vWideCheckTexture,
    IPT_fn_vWideCheckEntryElement, FON_fn_vWideCheckLanguage,
    GAM_fn_vWideCheckObjectTypeElement, GAM_fn_vWideCheckAlwaysModel,
    GAM_fn_vWideCheckAlwaysMind, IPT_fn_vWideCheckKeyAndPadDefine, GAM_fn_vWideCheckAlwaysActiveCharacter, AI_fn_vWideCheckListOfMacro,
    GLI_fn_vWideCheckCamera, GAM_fn_vWideCheckViewportArray, GAM_fn_vWideCheckLanguageTable, COL_fn_vWideCheckTaggedFaces, GAM_fn_vWideCheckMapLinkPos, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL
};
static const char *gs_a_szKind[eWideKindNbKinds] =
{
    "none", "superobject", "matrix", "character", "stdgame", "3ddata", "brain", "mind",
    "aimodel", "scriptai", "comport", "tree", "node", "macro", "intelligence", "actiontable",
    "actionentry", "dsgvar", "dsgmem", "dsgbuffer", "family", "state", "transition", "prohibit",
    "objectstable", "otelement", "eventintable", "vector", "sphere", "box", "idcard", "gamemat",
    "collidemat", "mecmat", "anim", "po", "ipo", "rli", "lodrli", "colors", "vs", "cs", "geo",
    "it", "sprites", "sprite", "spheres", "cones", "aboxes", "points", "octree", "onode", "dynam", "dynamics", "report",
    "parsing", "cineinfo", "icineinfo", "micro", "way", "collset", "zdxlist", "geozdx", "csalist",
    "zse", "zonesetlist", "zdxindex", "sound", "mslight", "sectinfo", "sector", "charnode", "slight",
    "dnmnode", "graphicint", "collint", "actint", "soundint", "soundevt", "light", "waypoint", "graph", "gnode", "arclist", "arc", "string",
    "vmat", "atexnode", "texture", "entry", "language", "otype", "alwmodel", "alwmind", "keypad", "alwact", "macrolist",
    "camera", "viewports", "langtable", "tagged", "maplink",
    "reals", "indices",
    "facelist", "pointers", "isprites", "ispheres", "icones", "iaboxes", "keywords"
};

/* the kinds the fix's loaders build at its load (the input actions): checked then, before the
   game changes the engine's (the pad layout, the options), not with the levels */
#define M_bWideFixLoadKind(_ulKind) ((unsigned char)((_ulKind) == eWideKindEntryElement || (_ulKind) == eWideKindLanguage \
                                                     || (_ulKind) == eWideKindKeyAndPadDefine))

static tdstCheckCount gs_a_stCheck[eWideKindNbKinds];
static unsigned char gs_bCheckFix;
/* the magic mirror's geometric object (fix memory): on x86 the PC's fix and game cameras made
   at the device's creation lie at its address and in its points, and the engine adjusts them
   to the viewports (GLI_xAdjustCameraToViewport2 writes their translation) before the first
   level: changed by the game like the fix data after the first level, so not checked */
static SNA_tdxWideAddress gs_xMagicMirrorObject;
static unsigned long gs_ulCheckKind;
static SNA_tdxWideAddress gs_xCheckAddress;
static char gs_a_szDifference[C_lMaxDifferences][160];
static char gs_szPointerDetail[128];     /* the targets of the last pointer compared */
static long gs_lNbDifferences;

static void fn_vCheck(unsigned char _bFixLoad);
static void fn_vReportCheck(const char *_szWhat);

static unsigned long gs_ulRefsPushed;     /* references resolved after the level's loaders */
static unsigned long gs_ulRefsLeft;

static GAM_tdstWideRoot *gs_d_stRoot;
static unsigned long gs_a_ulAlways[GAM_C_ulWideAlwaysNbDwords];  /* g_stAlways as the level's .gpt holds it */
static unsigned long gs_a_ulEngineStructure[C_ulSizeofEngineStructure / 4]; /* the engine structure, likewise */
static SNA_tdxWideAddress gs_xTaggedFacesTable;                 /* COL_g_d_lTaggedFacesTable's root */
static SNA_tdxWideAddress gs_xAlwaysModelLast;
static unsigned long gs_ulNbRoots;
static unsigned long gs_ulNbFixRoots;
static unsigned long gs_ulMaxRoots;
static unsigned char gs_bNoMemory;
/* every long of the .gpt streams, pointer or not (kind, index, value): the fill of the engine's
   globals without its reads (WideSwap.c) */
static GAM_tdstWideRoot *gs_d_stValue;
static unsigned long gs_ulNbValues;
static unsigned long gs_ulNbFixValues;
static unsigned long gs_ulMaxValues;
static unsigned char gs_a_ucFixStacks[C_ulNbStacks * 16];       /* the fix's tdstStacks, raw */
static unsigned char gs_a_ucLevelStacks[C_ulNbStacks * 16];     /* the level's, raw */
static unsigned char *gs_a_d_ucLevelStackData[C_ulNbStacks];    /* the level's part of each stack, raw */
static unsigned long gs_ulNbFixObjectsRead;                     /* the level's count of fix objects */

static void fn_vRoot(GAM_tdeWideRoot eKind, unsigned long ulIndex, SNA_tdxWideAddress xAddress)
{
    GAM_tdstWideRoot *d_stNew;

    if (gs_ulNbRoots == gs_ulMaxRoots)
    {
        d_stNew = (GAM_tdstWideRoot *)realloc(gs_d_stRoot, (gs_ulMaxRoots + 256) * sizeof(GAM_tdstWideRoot));
        if (d_stNew == NULL)
        {
            gs_bNoMemory = 1;
            return;
        }
        gs_d_stRoot = d_stNew;
        gs_ulMaxRoots += 256;
    }
    gs_d_stRoot[gs_ulNbRoots].ulKind = (unsigned long)eKind;
    gs_d_stRoot[gs_ulNbRoots].ulIndex = ulIndex;
    gs_d_stRoot[gs_ulNbRoots].xAddress = xAddress;
    gs_ulNbRoots++;
}

static void fn_vValue(GAM_tdeWideRoot eKind, unsigned long ulIndex, unsigned long ulValue)
{
    GAM_tdstWideRoot *d_stNew;
    unsigned long ulMax;

    if (gs_ulNbValues == gs_ulMaxValues)
    {
        ulMax = gs_ulMaxValues != 0 ? 2 * gs_ulMaxValues : 1024;
        d_stNew = (GAM_tdstWideRoot *)realloc(gs_d_stValue, ulMax * sizeof(GAM_tdstWideRoot));
        if (d_stNew == NULL)
        {
            gs_bNoMemory = 1;
            return;
        }
        gs_d_stValue = d_stNew;
        gs_ulMaxValues = ulMax;
    }
    gs_d_stValue[gs_ulNbValues].ulKind = (unsigned long)eKind;
    gs_d_stValue[gs_ulNbValues].ulIndex = ulIndex;
    gs_d_stValue[gs_ulNbValues].xAddress = (SNA_tdxWideAddress)ulValue;
    gs_ulNbValues++;
}

/* SNA_fn_vReadPointerFromGlobalPointersFile: a root when the stream's table names it a pointer */
static unsigned long fn_ulLong(GAM_tdeWideRoot eKind, unsigned long ulIndex)
{
    unsigned char bPointer;
    unsigned long ulValue = SNA_fn_ulWideGptLong(&bPointer);

    if (bPointer && ulValue != 0)
        fn_vRoot(eKind, ulIndex, (SNA_tdxWideAddress)ulValue);
    fn_vValue(eKind, ulIndex, ulValue);
    return ulValue;
}

/* SNA_fn_vReadStructureFromGlobalPointersFile: each dword a long; the bytes kept in a buffer when wanted */
static void fn_vBlock(GAM_tdeWideRoot eKind, unsigned long ulIndexBase, unsigned long ulBytes,
                      unsigned long *d_ulKeep)
{
    unsigned long ulDword;
    unsigned long ulValue;

    for (ulDword = 0; ulDword < (ulBytes + 3) / 4; ulDword++)
    {
        ulValue = fn_ulLong(eKind, ulIndexBase + ulDword);
        if (d_ulKeep != NULL)
            d_ulKeep[ulDword] = ulValue;
    }
}

static unsigned long fn_ulGet32(const unsigned char *p_ucData)
{
    return (unsigned long)p_ucData[0] | ((unsigned long)p_ucData[1] << 8)
         | ((unsigned long)p_ucData[2] << 16) | ((unsigned long)p_ucData[3] << 24);
}

/* the sound table of a .gpt's file (same path, .snd: GAM/Initeng.c's formats), with the
   engine's key */
static unsigned char fn_bLoadSoundTable(const char *_szGptFile)
{
    char szFile[0x200];
    size_t xLength = strlen(_szGptFile);

    if (xLength < 4 || xLength >= sizeof(szFile))
        return 0;
    strcpy(szFile, _szGptFile);
    strcpy(szFile + xLength - 4, ".snd");
    return SNA_fn_bWideLoadSoundTable(szFile);
}

unsigned char GAM_fn_bWideLoadFixRoots(char *_szGptFile)
{
    unsigned long ulIndex;
    unsigned long ulValue;
    SNA_tdxWideAddress xAnimEvents = 0, xMorphData = 0;
    SNA_tdxWideAddress xEntryElementArray;
    SNA_tdxWideAddress xKeyAndPadDefine;
    unsigned long a_ulFont[C_ulSizeofFontGeneral / 4];
    unsigned char a_ucStacks[C_ulNbStacks * 16];
    unsigned long a_ulInput[C_ulSizeofInput / 4];

    gs_ulNbRoots = 0;
    gs_ulNbValues = 0;
    gs_bNoMemory = 0;
    if (!SNA_fn_bWideOpenGpt(_szGptFile))
        return 0;
    fn_ulLong(eWideRootIdentityMatrix, 0);
    for (ulIndex = 0; ulIndex < C_ulNbMatrixStack; ulIndex++)
        fn_ulLong(eWideRootMatrixStack, ulIndex + 1);
    fn_vBlock(eWideRootMatrixCount, 0, 4, NULL);
    fn_ulLong(eWideRootCollisionGeoObj, 0);
    fn_ulLong(eWideRootStaticCollisionGeoObj, 0);
    fn_vBlock(eWideRootFixBlock, 0, C_ulSizeofFixBlock, NULL);
    xKeyAndPadDefine = (SNA_tdxWideAddress)fn_ulLong(eWideRootKeyAndPadDefine, 0);
    fn_vBlock(eWideRootInputStructure, 0, C_ulSizeofInput, a_ulInput);
    xEntryElementArray = (SNA_tdxWideAddress)fn_ulLong(eWideRootEntryElementArray, 0);
    fn_vBlock(eWideRootFontGeneral, 0, C_ulSizeofFontGeneral, a_ulFont);
    SNA_fn_vWideGptRaw(a_ucStacks, sizeof(a_ucStacks));
    memcpy(gs_a_ucFixStacks, a_ucStacks, sizeof(gs_a_ucFixStacks));
    /* the stacks' addresses (in the fix's image), in eStack order */
    for (ulIndex = 0; ulIndex < C_ulNbAnimStacks; ulIndex++)
    {
        ulValue = fn_ulLong(eWideRootAnimStack, ulIndex);
        if (ulIndex == C_ulStackEvents)
            xAnimEvents = (SNA_tdxWideAddress)ulValue;
        else if (ulIndex == C_ulStackMorphData)
            xMorphData = (SNA_tdxWideAddress)ulValue;
    }
    if (!GAM_fn_bWideInitAnimStacks(xAnimEvents, fn_ulGet32(a_ucStacks + 16 * C_ulStackEvents + C_ulStackMaxPos),
                                    xMorphData, fn_ulGet32(a_ucStacks + 16 * C_ulStackMorphData + C_ulStackMaxPos)))
        gs_bNoMemory = 1;
    gs_ulNbFixRoots = gs_ulNbRoots;
    gs_ulNbFixValues = gs_ulNbValues;
    if (!SNA_fn_bWideCloseGpt() || gs_bNoMemory || !fn_bLoadSoundTable(_szGptFile))
        return 0;
    /* the fix's input actions (the original loads them with the fix, IPT_fn_vLoadAllKeyActions),
       checked now: the game changes the engine's before the first level (the pad layout, the
       options) */
    IPT_fn_vLoadAllKeyActions(xEntryElementArray, a_ulInput[C_ulInputNbEntryElement / 4]);
    IPT_fn_hWideLoadKeyAndPadDefine(xKeyAndPadDefine);
    FON_fn_vWideLoadLanguages((SNA_tdxWideAddress)a_ulFont[C_ulFontLanguageArray / 4],
                              a_ulFont[C_ulFontNumberOfLanguages / 4] & 0xFFFF,
                              (SNA_tdxWideAddress)a_ulFont[C_ulFontCommonLanguage / 4]);
    /* the fix's matrices and the collision module's geometric objects (also loaded with the
       level: the memo gives the same) */
    for (ulIndex = 0; ulIndex < gs_ulNbFixRoots; ulIndex++)
        switch (gs_d_stRoot[ulIndex].ulKind)
        {
        case eWideRootIdentityMatrix:
        case eWideRootMatrixStack:
            fn_p_stLoadMatrix(gs_d_stRoot[ulIndex].xAddress);
            break;
        case eWideRootCollisionGeoObj:
        case eWideRootStaticCollisionGeoObj:
            fn_h_LoadGeometricObject(gs_d_stRoot[ulIndex].xAddress);
            break;
        }
    fn_vCheck(1);
    fn_vReportCheck("fix load");
    return 1;
}

/* the engine's test before it sets a fix object's super-object in this level: the character's
   standard game has one */
static unsigned char fn_bFixObjectHasSuperObject(SNA_tdxWideAddress _xCharacter)
{
    tdstEngineObject *p_stCharacter;
    SNA_tdxWideAddress xStandardGame;

    p_stCharacter = (tdstEngineObject *)SNA_fn_p_vWideFind(_xCharacter, eWideKindCharacter);
    if (p_stCharacter != NULL)
        return (unsigned char)(p_stCharacter->h_StandardGame != NULL
                               && fn_h_StandardGameGetSuperObject(p_stCharacter->h_StandardGame) != NULL);
    xStandardGame = _xCharacter != 0 ? SNA_fn_xWideReadPointer(_xCharacter + C_ulPersoStandardGame) : 0;
    return (unsigned char)(xStandardGame != 0 && SNA_fn_xWideReadPointer(xStandardGame + C_ulStdGameSuperObject) != 0);
}

unsigned char GAM_fn_bWideLoadLevelRoots(char *_szGptFile)
{
    unsigned long ulNbFixObjects;
    unsigned long ulObject;
    unsigned long ulIndex;
    unsigned long ulStack;
    unsigned long ulCount;
    unsigned long ulPos;
    unsigned long ulReset;
    unsigned long ulValue;
    SNA_tdxWideAddress xEntry, xLinked;
    tdstEngineObject *p_stFixObject;
    tdstFixPatch *p_stPatch;
    unsigned long *p_ulEvents;
    unsigned char a_ucStacks[C_ulNbStacks * 16];

    /* the level's roots follow the fix's */
    gs_ulNbRoots = gs_ulNbFixRoots;
    gs_ulNbValues = gs_ulNbFixValues;
    gs_bNoMemory = 0;
    if (!SNA_fn_bWideOpenGpt(_szGptFile))
        return 0;

    /* the fix objects, patched with their super-object in this level */
    ulNbFixObjects = SNA_fn_ulWideGptLong(NULL);
    gs_ulNbFixObjectsRead = ulNbFixObjects;
    gs_ulNbFixPatches = 0;
    for (ulObject = 0; ulObject < ulNbFixObjects; ulObject++)
    {
        p_stPatch = ulObject < C_ulMaxFixObjects ? &gs_a_stFixPatch[gs_ulNbFixPatches++] : NULL;
        if (p_stPatch != NULL)
            memset(p_stPatch, 0, sizeof(tdstFixPatch));
        xEntry = (SNA_tdxWideAddress)fn_ulLong(eWideRootFixObject, ulObject);
        if (p_stPatch != NULL)
            p_stPatch->xCharacter = xEntry;
        /* The engine tests the perso's super-object before it sets this level's. On x86 the
           engine has read the stream already: it set a super-object only where there was one,
           so the test gives the same answer after. */
        if (GAM_fn_ucWideNativeMode() == 3)
        {
            /* no read of the engine's: the fix object's native (the image's before the first
               level), as the engine holds it */
            if (!fn_bFixObjectHasSuperObject(xEntry))
                continue;
        }
        else
        {
            p_stFixObject = ulObject < SNA_g_stFixInfo.ulNbFixObject ? (tdstEngineObject *)SNA_g_stFixInfo.a_ulFixObject[ulObject] : NULL;
            if (p_stFixObject == NULL || fn_h_StandardGameGetSuperObject(p_stFixObject->h_StandardGame) == NULL)
                continue;
        }
        xEntry = (SNA_tdxWideAddress)fn_ulLong(eWideRootFixObjectSuperObject, ulObject);
        xLinked = 0;
        if (SNA_fn_ulWideReadDword(xEntry + C_ulSuperObjectType) == C_ulSuperObjectTypeActor)
            xLinked = SNA_fn_xWideReadPointer(xEntry + C_ulSuperObjectLinked);
        SNA_fn_xWideReadPointer(xLinked + C_ulPerso3dData);
        SNA_fn_xWideReadPointer(xLinked + C_ulPersoStandardGame);
        if (p_stPatch == NULL)
            p_stPatch = &gs_a_stFixPatch[0];    /* more fix objects than the engine's table: not kept */
        p_stPatch->xEntry = xEntry;
        fn_vBlock(eWideRootFixObjectMatrix, ulObject * 0x100, C_ulSizeofMatrix, p_stPatch->a_ulMatrix);
        p_stPatch->ulFlags = fn_ulLong(eWideRootFixObjectLink, ulObject * 0x100 + 0xC);
        fn_vBlock(eWideRootFixObjectLink, ulObject * 0x100 + 0xE, 4, &p_stPatch->ulTransparence);
        p_stPatch->xNextBrother = fn_ulLong(eWideRootFixObjectLink, ulObject * 0x100 + 5);
        p_stPatch->xPrevBrother = fn_ulLong(eWideRootFixObjectLink, ulObject * 0x100 + 6);
        p_stPatch->xFather = fn_ulLong(eWideRootFixObjectLink, ulObject * 0x100 + 7);
    }

    fn_ulLong(eWideRootActualWorld, 0);
    fn_ulLong(eWideRootDynamicWorld, 0);
    fn_ulLong(eWideRootInactiveDynamicWorld, 0);
    fn_ulLong(eWideRootFatherSector, 0);
    fn_ulLong(eWideRootMapLinkPosList, 0);
    fn_vBlock(eWideRootAlways, 0, C_ulSizeofAlways, gs_a_ulAlways);
    fn_ulLong(eWideRootAlwaysModelFirst, 0);
    gs_xAlwaysModelLast = (SNA_tdxWideAddress)fn_ulLong(eWideRootAlwaysModelLast, 0);
    for (ulIndex = 0; ulIndex < 4; ulIndex++)
        fn_ulLong(eWideRootFixLink, ulIndex);
    fn_vBlock(eWideRootObjectTypes, 0, C_ulSizeofObjectTypes, NULL);
    fn_vBlock(eWideRootEngineStructure, 0, C_ulSizeofEngineStructure, gs_a_ulEngineStructure);
    fn_ulLong(eWideRootLight, 0);
    fn_ulLong(eWideRootMainCharacter, 0);
    fn_ulLong(eWideRootCharacterLaunchingSoundEvents, 0);
    fn_ulLong(eWideRootShadowVisualMaterial, 0);
    fn_ulLong(eWideRootShadowGameMaterialInit, 0);
    fn_ulLong(eWideRootShadowGameMaterial, 0);
    fn_ulLong(eWideRootShadowTexture, 0);
    fn_ulLong(eWideRootTaggedFacesTable, 0);
    for (ulIndex = 0; ulIndex < C_ulNbTextGeoObjects; ulIndex++)
    {
        fn_ulLong(eWideRootShadowGeoObject, 2 * ulIndex);
        fn_ulLong(eWideRootShadowGeoObject, 2 * ulIndex + 1);
    }
    fn_ulLong(eWideRootUnused, 0);

    /* the animation stacks: the level's part of each (from its reset position) */
    SNA_fn_vWideGptRaw(a_ucStacks, sizeof(a_ucStacks));
    memcpy(gs_a_ucLevelStacks, a_ucStacks, sizeof(gs_a_ucLevelStacks));
    for (ulStack = 0; ulStack < C_ulNbStacks; ulStack++)
    {
        ulPos = fn_ulGet32(a_ucStacks + 16 * ulStack + 4);
        ulReset = fn_ulGet32(a_ucStacks + 16 * ulStack + 12);
        ulCount = ulPos - ulReset;
        if (ulStack == C_ulStackEvents)
        {
            /* kept for the animations' loader (GAM/Specif/WideAni.c) */
            p_ulEvents = GAM_fn_d_ulWideLevelAnimEvents(ulReset, ulCount);
            if (p_ulEvents == NULL && ulCount != 0)
                gs_bNoMemory = 1;
            fn_vBlock(eWideRootAnimEvent, 0, ulCount * gs_a_ulStackElementSize[ulStack], p_ulEvents);
        }
        else
        {
            free(gs_a_d_ucLevelStackData[ulStack]);
            gs_a_d_ucLevelStackData[ulStack] = ulCount != 0 ? (unsigned char *)malloc(ulCount * gs_a_ulStackElementSize[ulStack]) : NULL;
            if (gs_a_d_ucLevelStackData[ulStack] == NULL && ulCount != 0)
                gs_bNoMemory = 1;
            SNA_fn_vWideGptRaw(gs_a_d_ucLevelStackData[ulStack], ulCount * gs_a_ulStackElementSize[ulStack]);
        }
    }

    fn_ulLong(eWideRootAlphabet, 0);
    ulValue = fn_ulLong(eWideRootMagicMirrorObject, 0);
    SNA_fn_ulWideReadDword(SNA_fn_xWideReadPointer((SNA_tdxWideAddress)ulValue + C_ulGeoObjectElements));
    fn_ulLong(eWideRootMapMusic, 0);
    fn_ulLong(eWideRootMapMusic, 1);
    if (!SNA_fn_bWideCloseGpt() || gs_bNoMemory)
        return 0;
    if (!fn_bLoadSoundTable(_szGptFile))
        return 0;
    GAM_fn_vWideLoadLevel();
    GAM_fn_vWideCheck();
    return 1;
}

/*----------------------------------------------------------------------------------------*/
/* the level's objects                                                                     */
/*----------------------------------------------------------------------------------------*/

static float fn_fFloatOf(unsigned long ulBits)
{
    unsigned int uiBits = (unsigned int)ulBits;
    float fValue;

    memcpy(&fValue, &uiBits, sizeof(fValue));
    return fValue;
}

unsigned char GAM_fn_bWideFixLinks(SNA_tdxWideAddress _xSuperObject, SNA_tdxWideAddress *_p_xNextBrother)
{
    unsigned long ulPatch;

    for (ulPatch = 0; _xSuperObject != 0 && ulPatch < gs_ulNbFixPatches; ulPatch++)
    {
        if (gs_a_stFixPatch[ulPatch].xEntry == _xSuperObject)
        {
            *_p_xNextBrother = gs_a_stFixPatch[ulPatch].xNextBrother;
            return 1;
        }
    }
    return 0;
}

void GAM_fn_vWideLoadLevel(void)
{
    unsigned long ulRoot;
    unsigned long ulPatch;
    tdstFixPatch *p_stPatch;
    HIE_tdstSuperObject *hEntry;
    tdstEngineObject *p_stCharacter;

    /* the always structure first (the hierarchy may hold a generated always), the fix
       objects, then the hierarchy from the level's roots */
    GAM_fn_vWideLoadAlways(gs_a_ulAlways, gs_xAlwaysModelLast);
    /* the collision module's two geometric objects (fix roots: g_hCollisionGeoObj,
       g_hStaticCollisionGeoObj) */
    for (ulRoot = 0; ulRoot < gs_ulNbFixRoots; ulRoot++)
        if (gs_d_stRoot[ulRoot].ulKind == eWideRootCollisionGeoObj || gs_d_stRoot[ulRoot].ulKind == eWideRootStaticCollisionGeoObj)
            fn_h_LoadGeometricObject(gs_d_stRoot[ulRoot].xAddress);
    for (ulPatch = 0; ulPatch < gs_ulNbFixPatches; ulPatch++)
        fn_p_stLoadCharacter(gs_a_stFixPatch[ulPatch].xCharacter);
    for (ulRoot = gs_ulNbFixRoots; ulRoot < gs_ulNbRoots; ulRoot++)
    {
        switch (gs_d_stRoot[ulRoot].ulKind)
        {
        case eWideRootActualWorld:
        case eWideRootDynamicWorld:
        case eWideRootInactiveDynamicWorld:
        case eWideRootFatherSector:
        case eWideRootMainCharacter:
            fn_h_LoadSuperObject(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootAlphabet:
            /* g_AlphabetCharacterPointer: the character whose objects table holds the letters
               (GLI/Material.c) */
            fn_p_stLoadCharacter(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootShadowVisualMaterial:
            fn_h_LoadVisualMaterial(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootShadowGameMaterialInit:
        case eWideRootShadowGameMaterial:
            fn_h_LoadGameMaterial(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootShadowTexture:
            fn_p_stLoadTexture(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootMagicMirrorObject:
            gs_xMagicMirrorObject = gs_d_stRoot[ulRoot].xAddress;
            fn_h_LoadGeometricObject(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootShadowGeoObject:
            /* p_hHandleOfGeometricShadowObject (odd indices; even: g_p_hHandleOfElementForShadow's index) */
            if (gs_d_stRoot[ulRoot].ulIndex % 2 == 1)
                fn_h_LoadGeometricObject(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootObjectTypes:
            /* each list from its anchor's last element */
            if (gs_d_stRoot[ulRoot].ulIndex % (C_ulSizeofObjectTypeAnchor / 4) == C_ulObjectTypeAnchorLast / 4)
                GAM_fn_vWideLoadObjectTypeList((long)(gs_d_stRoot[ulRoot].ulIndex / (C_ulSizeofObjectTypeAnchor / 4)),
                                               gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootEngineStructure:
            /* the family list, from its last element (GAM/Initeng.c) */
            if (gs_d_stRoot[ulRoot].ulIndex == C_ulEngineFamilyListLast / 4)
                GAM_fn_vWideLoadFamilyList(gs_d_stRoot[ulRoot].xAddress);
            /* the always-active characters, from the first element (GAM/AlwAct.c) */
            else if (gs_d_stRoot[ulRoot].ulIndex == C_ulEngineAlwaysActiveFirst / 4)
                GAM_fn_vWideLoadAlwaysActiveCharacters(gs_d_stRoot[ulRoot].xAddress);
            /* the cameras, the viewport array, the language table */
            else if (gs_d_stRoot[ulRoot].ulIndex == C_ulEngineGameViewportCamera / 4
                     || gs_d_stRoot[ulRoot].ulIndex == C_ulEngineFixAttributesCamera / 4
                     || gs_d_stRoot[ulRoot].ulIndex == C_ulEngineFixCamera / 4)
                GLI_fn_p_stWideLoadCamera(gs_d_stRoot[ulRoot].xAddress);
            else if (gs_d_stRoot[ulRoot].ulIndex == C_ulEngineViewportArray / 4)
                GAM_fn_d_stWideLoadViewportArray(gs_d_stRoot[ulRoot].xAddress);
            else if (gs_d_stRoot[ulRoot].ulIndex == C_ulEngineLanguageTable / 4)
                GAM_fn_d_stWideLoadLanguageTable(gs_d_stRoot[ulRoot].xAddress,
                    (gs_a_ulEngineStructure[C_ulEngineNbLanguages / 4] >> (8 * (C_ulEngineNbLanguages % 4))) & 0xFF);
            break;
        case eWideRootMapLinkPosList:
            GAM_fn_p_stWideLoadMapLinkPosList(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootLight:
            /* gp_stLight: the light the zone and magnetic displays send with their objects */
            fn_p_stLoadStaticLight(gs_d_stRoot[ulRoot].xAddress);
            break;
        case eWideRootTaggedFacesTable:
            /* after the hierarchy: its size is the octrees' */
            gs_xTaggedFacesTable = gs_d_stRoot[ulRoot].xAddress;
            break;
        default:
            break;
        }
    }

    /* the .gpt's patches, as the engine applies them (GAM/Initeng.c), last: the hierarchy's
       child lists would set the brothers again */
    gs_bCheckFix = (unsigned char)!gs_bFirstLevelDone;
    for (ulPatch = 0; ulPatch < gs_ulNbFixPatches; ulPatch++)
    {
        p_stPatch = &gs_a_stFixPatch[ulPatch];
        if (p_stPatch->xEntry == 0)
            continue;
        hEntry = fn_h_LoadSuperObject(p_stPatch->xEntry);
        if (hEntry == NULL || hEntry->ulTypeOfLinkedObject != HIE_C_ulActor)
            continue;
        p_stCharacter = (tdstEngineObject *)hEntry->hLinkedObject.p_Void;
        if (p_stCharacter == NULL || p_stCharacter->h_StandardGame == NULL || p_stCharacter->h_3dData == NULL)
            continue;
        fn_vStandardGameSetSuperObject(p_stCharacter->h_StandardGame, hEntry);
        HIE_fn_vWideMatrixFromDwords(&((tdst3dData *)p_stCharacter->h_3dData)->stGLIObjectMatrix, p_stPatch->a_ulMatrix);
        hEntry->ulFlags = p_stPatch->ulFlags;
        hEntry->hNextBrotherDyn = fn_h_LoadSuperObject(p_stPatch->xNextBrother);
        hEntry->hPrevBrotherDyn = fn_h_LoadSuperObject(p_stPatch->xPrevBrother);
        hEntry->hFatherDyn = fn_h_LoadSuperObject(p_stPatch->xFather);
        hEntry->fTransparenceLevel = fn_fFloatOf(p_stPatch->ulTransparence);
        if (!gs_bFirstLevelDone)
            p_stCharacter->h_StandardGame->ucMiscFlags &= C_ulMiscFlagFirstLevel;
        /* the dynamics' init of the later levels (fn_vDynamInit): with the dynamics' loader */
    }
    gs_bFirstLevelDone = 1;
    /* the references to objects built after the field that names them (behaviours) */
    gs_ulRefsLeft = SNA_fn_ulWideResolveRefs(&gs_ulRefsPushed);
    /* the tagged faces table, sized by every octree loaded */
    COL_fn_d_lWideLoadTaggedFacesTable(gs_xTaggedFacesTable);
    gs_xTaggedFacesTable = 0;
}

/*----------------------------------------------------------------------------------------*/
/* arrays                                                                                  */
/*----------------------------------------------------------------------------------------*/

/* the native array of a source address and kind, new (zeroed) or built before */
static void *fn_p_vArray(SNA_tdxWideAddress xArray, unsigned long ulBytes, unsigned long ulKind, unsigned char *p_bNew)
{
    void *p_vArray;

    *p_bNew = 0;
    if (xArray == 0)
        return NULL;
    p_vArray = SNA_fn_p_vWideFind(xArray, ulKind);
    if (p_vArray != NULL)
        return p_vArray;
    p_vArray = SNA_fn_p_vWideAlloc(xArray, ulBytes);
    if (p_vArray == NULL)
        return NULL;
    SNA_fn_bWideRemember(xArray, ulKind, p_vArray);
    *p_bNew = 1;
    return p_vArray;
}

float *GAM_fn_d_fWideLoadReals(SNA_tdxWideAddress _xArray, unsigned long _ulNbReals)
{
    unsigned char bNew;
    unsigned long ulReal;
    float *d_fArray = (float *)fn_p_vArray(_xArray, _ulNbReals * sizeof(float), eWideKindReals, &bNew);

    for (ulReal = 0; bNew && ulReal < _ulNbReals; ulReal++)
        d_fArray[ulReal] = SNA_fn_fWideReadFloat(_xArray + 4 * ulReal);
    return d_fArray;
}

short *GAM_fn_d_wWideLoadIndices(SNA_tdxWideAddress _xArray, unsigned long _ulNbIndices)
{
    unsigned char bNew;
    unsigned long ulIndex;
    short *d_wArray = (short *)fn_p_vArray(_xArray, _ulNbIndices * sizeof(short), eWideKindIndices, &bNew);

    for (ulIndex = 0; bNew && ulIndex < _ulNbIndices; ulIndex++)
        d_wArray[ulIndex] = (short)SNA_fn_uwWideReadWord(_xArray + 2 * ulIndex);
    return d_wArray;
}

char *GAM_fn_szWideLoadString(SNA_tdxWideAddress _xString)
{
    char *szString;
    unsigned long ulLength;
    unsigned long ulChar;

    if (_xString == 0)
        return NULL;
    szString = (char *)SNA_fn_p_vWideFind(_xString, eWideKindString);
    if (szString != NULL)
        return szString;
    for (ulLength = 0; SNA_fn_ucWideReadByte(_xString + ulLength) != 0; ulLength++)
        ;
    szString = (char *)SNA_fn_p_vWideAlloc(_xString, ulLength + 1);
    if (szString == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xString, eWideKindString, szString);
    for (ulChar = 0; ulChar < ulLength; ulChar++)
        szString[ulChar] = (char)SNA_fn_ucWideReadByte(_xString + ulChar);
    szString[ulLength] = 0;
    return szString;
}

unsigned char *GAM_fn_d_ucWideLoadBytes(SNA_tdxWideAddress _xArray, unsigned long _ulNbBytes, unsigned long _ulKind)
{
    unsigned char bNew;
    unsigned long ulByte;
    unsigned char *d_ucArray = (unsigned char *)fn_p_vArray(_xArray, _ulNbBytes, _ulKind, &bNew);

    for (ulByte = 0; bNew && ulByte < _ulNbBytes; ulByte++)
        d_ucArray[ulByte] = SNA_fn_ucWideReadByte(_xArray + ulByte);
    return d_ucArray;
}

void **GAM_fn_d_p_vWideNewPointers(SNA_tdxWideAddress _xArray, unsigned long _ulNb, void ***_ppp_vOld)
{
    unsigned char bNew;
    void **d_p_vArray = (void **)fn_p_vArray(_xArray, _ulNb * sizeof(void *), eWideKindPointerList, &bNew);

    *_ppp_vOld = bNew ? NULL : d_p_vArray;
    return bNew ? d_p_vArray : NULL;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckField(unsigned char _bSame, const char *_szField)
{
    gs_a_stCheck[gs_ulCheckKind].ulFields++;
    if (_bSame)
    {
        gs_szPointerDetail[0] = 0;
        return;
    }
    gs_a_stCheck[gs_ulCheckKind].ulDifferences++;
    if (gs_lNbDifferences < C_lMaxDifferences)
    {
        sprintf(gs_a_szDifference[gs_lNbDifferences], "%s %08lx %s%s%s", gs_a_szKind[gs_ulCheckKind],
                gs_xCheckAddress, _szField, SNA_fn_bWideIsFix(gs_xCheckAddress) ? " (fix)" : "",
                gs_szPointerDetail);
        gs_lNbDifferences++;
    }
    gs_szPointerDetail[0] = 0;
}

unsigned char GAM_fn_bWideSamePointer(void *_p_vNative, void *_p_vEngine, unsigned long _ulKind)
{
    SNA_tdxWideAddress xTarget;
    SNA_tdxWideAddress xNative = 0;
    SNA_tdxWideAddress xAddress;
    unsigned long ulCursor = 0;
    unsigned long ulKind;
    void *p_vFound;

    xTarget = _p_vEngine == NULL ? 0 : SNA_fn_xWideSource(_p_vEngine);
    if (_p_vEngine == NULL ? _p_vNative == NULL
        : xTarget != 0 && _p_vNative != NULL && SNA_fn_p_vWideFind(xTarget, _ulKind) == _p_vNative)
        return 1;
    /* a difference: the engine's target (its source address, or the pointer when it is in no
       image) and the source address of the native target */
    while (_p_vNative != NULL && SNA_fn_bWideNextMemo(&ulCursor, &xAddress, &ulKind, &p_vFound))
    {
        if (p_vFound == _p_vNative)
        {
            xNative = xAddress;
            break;
        }
    }
    sprintf(gs_szPointerDetail, " engine %08lx%s native %08lx", xTarget ? xTarget : (unsigned long)(size_t)_p_vEngine,
            xTarget || _p_vEngine == NULL ? "" : " (no image)", xNative);
    /* what the memo knows at the engine's target and 0x18 before it (a 3D data's matrix) */
    for (ulCursor = 0; xTarget != 0 && SNA_fn_bWideNextMemo(&ulCursor, &xAddress, &ulKind, &p_vFound);)
    {
        if ((xAddress == xTarget || xAddress + 0x18 == xTarget) && strlen(gs_szPointerDetail) < sizeof(gs_szPointerDetail) - 24)
            sprintf(gs_szPointerDetail + strlen(gs_szPointerDetail), " %s%s", xAddress == xTarget ? "" : "-18:",
                    ulKind < eWideKindNbKinds ? gs_a_szKind[ulKind] : "?");
    }
    return 0;
}

void GAM_fn_vWideCheckDeferred(void *_p_vEngine, const char *_szField)
{
    (void)_szField;
    if (_p_vEngine != NULL)
        gs_a_stCheck[gs_ulCheckKind].ulDeferred++;
}

void GAM_fn_vWideCheckArray(void *_p_vNative, void *_p_vEngine, unsigned long _ulBytes, unsigned long _ulKind,
                            const char *_szField)
{
    char szElements[64];
    unsigned char bSame = GAM_fn_bWideSamePointer(_p_vNative, _p_vEngine, _ulKind);

    GAM_fn_vWideCheckField(bSame, _szField);
    if (!bSame || _p_vEngine == NULL || _ulBytes == 0)
        return;
    sprintf(szElements, "%.60s[]", _szField);
    GAM_fn_vWideCheckField((unsigned char)(memcmp(_p_vNative, _p_vEngine, _ulBytes) == 0), szElements);
}

void GAM_fn_vWideCheckPointers(void **_d_p_vNative, void **_d_p_vEngine, unsigned long _ulNb, unsigned long _ulKind,
                               const char *_szField)
{
    char szElements[64];
    unsigned char bSame = GAM_fn_bWideSamePointer((void *)_d_p_vNative, (void *)_d_p_vEngine, eWideKindPointerList);
    unsigned long ulElement;

    GAM_fn_vWideCheckField(bSame, _szField);
    if (!bSame || _d_p_vEngine == NULL)
        return;
    sprintf(szElements, "%.60s[]", _szField);
    for (ulElement = 0; ulElement < _ulNb; ulElement++)
        GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(_d_p_vNative[ulElement], _d_p_vEngine[ulElement], _ulKind),
                               szElements);
}

/* every native object against the engine's: at the fix's load the kinds its loaders build
   there, at a level the others */
static void fn_vCheck(unsigned char _bFixLoad)
{
    unsigned long ulCursor = 0;
    SNA_tdxWideAddress xAddress;
    unsigned long ulKind;
    void *p_vNative;
    void *p_vEngine;

    memset(gs_a_stCheck, 0, sizeof(gs_a_stCheck));
    gs_lNbDifferences = 0;
    while (SNA_fn_bWideNextMemo(&ulCursor, &xAddress, &ulKind, &p_vNative))
    {
        if (ulKind >= eWideKindNbKinds)
            continue;
        gs_a_stCheck[ulKind].ulBuilt++;
        if (!GAM_M_bWideRetailLayout() || gs_a_fn_vCheck[ulKind] == NULL)
            continue;
        p_vEngine = SNA_fn_p_vWideEngine(xAddress);
        if (p_vEngine == NULL || M_bWideFixLoadKind(ulKind) != _bFixLoad
            || (SNA_fn_bWideIsFix(xAddress) && !gs_bCheckFix && !_bFixLoad)
            || (xAddress == gs_xMagicMirrorObject && ulKind == eWideKindGeometricObject))
        {
            gs_a_stCheck[ulKind].ulSkipped++;
            continue;
        }
        gs_ulCheckKind = ulKind;
        gs_xCheckAddress = xAddress;
        gs_a_stCheck[ulKind].ulChecked++;
        gs_a_fn_vCheck[ulKind](p_vNative, p_vEngine);
    }
}

void GAM_fn_vWideCheck(void)
{
    fn_vCheck(0);
}

void GAM_fn_vWideCheckSoundEvents(void)
{
    unsigned long ulCursor = 0;
    unsigned long ulChecked = 0;
    unsigned long ulDifferences = 0;
    unsigned long a_ulFix[3], a_ulLevel[3], ulNotSlot;
    void *p_vField;
    void *p_vEngine;
    void *p_vNativeEvent;
    void *p_vEngineEvent;
    SNA_tdxWideAddress xSlot;
    SNA_tdxWideAddress a_xDifference[C_lMaxDifferences];
    const char *szFile = getenv("R2_WIDE_REPORT");
    FILE *p_stFile;
    long lDifference;

    while (SNA_fn_bWideNextSoundField(&ulCursor, &p_vField, &xSlot))
    {
        p_vEngine = SNA_fn_p_vWideEngine(xSlot);
        if (!GAM_M_bWideRetailLayout() || p_vEngine == NULL)
            continue;
        memcpy(&p_vNativeEvent, p_vField, sizeof(void *));
        memcpy(&p_vEngineEvent, p_vEngine, sizeof(void *));
        ulChecked++;
        if (p_vNativeEvent != p_vEngineEvent)
        {
            if (ulDifferences < C_lMaxDifferences)
                a_xDifference[ulDifferences] = xSlot;
            ulDifferences++;
        }
    }
    SNA_fn_vWideSoundCounts(a_ulFix, a_ulLevel, &ulNotSlot);
    if (szFile == NULL || *szFile == 0)
        return;
    p_stFile = fopen(szFile, "a");
    if (p_stFile == NULL)
        return;
    fprintf(p_stFile, "snd fix slots %lu reached %lu bad %lu level slots %lu reached %lu bad %lu notslot %lu"
            " checked %lu differences %lu\n", a_ulFix[0], a_ulFix[1], a_ulFix[2], a_ulLevel[0], a_ulLevel[1],
            a_ulLevel[2], ulNotSlot, ulChecked, ulDifferences);
    for (lDifference = 0; lDifference < (long)ulDifferences && lDifference < C_lMaxDifferences; lDifference++)
        fprintf(p_stFile, "difference sndevent %08lx%s\n", a_xDifference[lDifference],
                SNA_fn_bWideIsFix(a_xDifference[lDifference]) ? " (fix)" : "");
    fclose(p_stFile);
}

unsigned long GAM_fn_ulWideRoots(GAM_tdstWideRoot **_pp_stFirst)
{
    *_pp_stFirst = gs_d_stRoot;
    return gs_ulNbRoots;
}

unsigned char GAM_fn_bWideValue(GAM_tdeWideRoot _eKind, unsigned long _ulIndex, unsigned long *_p_ulValue)
{
    unsigned long ulValue;

    for (ulValue = 0; ulValue < gs_ulNbValues; ulValue++)
        if (gs_d_stValue[ulValue].ulKind == (unsigned long)_eKind && gs_d_stValue[ulValue].ulIndex == _ulIndex)
        {
            *_p_ulValue = (unsigned long)gs_d_stValue[ulValue].xAddress;
            return 1;
        }
    return 0;
}

const unsigned char *GAM_fn_p_ucWideFixStacks(void)
{
    return gs_a_ucFixStacks;
}

const unsigned char *GAM_fn_p_ucWideLevelStacks(void)
{
    return gs_a_ucLevelStacks;
}

const unsigned char *GAM_fn_p_ucWideLevelStackData(unsigned long _ulStack)
{
    return _ulStack < C_ulNbStacks ? gs_a_d_ucLevelStackData[_ulStack] : NULL;
}

unsigned long GAM_fn_ulWideNbFixObjects(void)
{
    return gs_ulNbFixObjectsRead;
}

static void fn_vWriteKinds(FILE *p_stFile)
{
    unsigned long ulKind;

    for (ulKind = 1; ulKind < eWideKindNbKinds; ulKind++)
        fprintf(p_stFile, "kind %s built %lu checked %lu skipped %lu fields %lu differences %lu deferred %lu\n",
                gs_a_szKind[ulKind], gs_a_stCheck[ulKind].ulBuilt, gs_a_stCheck[ulKind].ulChecked,
                gs_a_stCheck[ulKind].ulSkipped, gs_a_stCheck[ulKind].ulFields,
                gs_a_stCheck[ulKind].ulDifferences, gs_a_stCheck[ulKind].ulDeferred);
}

static void fn_vWriteDifferences(FILE *p_stFile)
{
    long lDifference;

    for (lDifference = 0; lDifference < gs_lNbDifferences; lDifference++)
        fprintf(p_stFile, "difference %s\n", gs_a_szDifference[lDifference]);
}

/* the check's counts outside a level's report (the fix's load) */
static void fn_vReportCheck(const char *_szWhat)
{
    const char *szFile = getenv("R2_WIDE_REPORT");
    FILE *p_stFile;

    if (szFile == NULL || *szFile == 0)
        return;
    p_stFile = fopen(szFile, "a");
    if (p_stFile == NULL)
        return;
    fprintf(p_stFile, "%s\n", _szWhat);
    fn_vWriteKinds(p_stFile);
    fn_vWriteDifferences(p_stFile);
    fclose(p_stFile);
}

void GAM_fn_vWideReport(const char *_szLevel)
{
    SNA_tdstWideCount a_stCount[16];
    unsigned long a_ulRoots[eWideRootNbKinds];
    unsigned long ulSlots, ulReached, ulStreams, ulBad;
    unsigned long ulRoot;
    const char *szFile = getenv("R2_WIDE_REPORT");
    FILE *p_stFile;
    long lCount;
    long lBlock;

    SNA_fn_vWideGptCounts(&ulSlots, &ulReached, &ulStreams, &ulBad);
    if (szFile == NULL || *szFile == 0)
        return;
    p_stFile = fopen(szFile, "a");
    if (p_stFile == NULL)
        return;
    fprintf(p_stFile, "level %s\n", _szLevel);
    fprintf(p_stFile, "gpt streams %lu bad %lu slots %lu reached %lu\n", ulStreams, ulBad, ulSlots, ulReached);
    lCount = SNA_fn_lWideCounts(a_stCount, 16);
    for (lBlock = 0; lBlock < lCount; lBlock++)
        fprintf(p_stFile, "block %u/%u base %08lx size %lu slots %lu reached %lu notslot %lu wrongtarget %lu\n",
                a_stCount[lBlock].ucModule, a_stCount[lBlock].ucBlock, a_stCount[lBlock].ulBase,
                a_stCount[lBlock].ulSize, a_stCount[lBlock].ulSlots, a_stCount[lBlock].ulReached,
                a_stCount[lBlock].ulNotSlot, a_stCount[lBlock].ulWrongTarget);
    memset(a_ulRoots, 0, sizeof(a_ulRoots));
    for (ulRoot = 0; ulRoot < gs_ulNbRoots; ulRoot++)
        a_ulRoots[gs_d_stRoot[ulRoot].ulKind]++;
    fprintf(p_stFile, "roots %lu:", gs_ulNbRoots);
    for (ulRoot = 1; ulRoot < eWideRootNbKinds; ulRoot++)
        fprintf(p_stFile, " %lu", a_ulRoots[ulRoot]);
    fprintf(p_stFile, "\n");
    fn_vWriteKinds(p_stFile);
    AI_fn_vWideCounts(&ulSlots, &ulReached);
    fprintf(p_stFile, "refs pushed %lu unresolved %lu; ai node type/slot mismatches %lu, action parameter slots %lu\n",
            gs_ulRefsPushed, gs_ulRefsLeft, ulSlots, ulReached);
    fprintf(p_stFile, "dsgvar layout overflows %lu\n", AI_fn_ulWideDsgOverflows());
    GAM_fn_vWideAnimCounts(&ulSlots, &ulReached);
    fprintf(p_stFile, "anim events written %lu, outside the stacks %lu\n", ulSlots, ulReached);
    fn_vWriteDifferences(p_stFile);
    fclose(p_stFile);
}
