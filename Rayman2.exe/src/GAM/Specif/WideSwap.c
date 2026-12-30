/*
 =======================================================================================
  Name        : WideSwap.c
  Description : level data for targets with wide pointers: the engine's globals filled with the
                native objects (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data", step 30)

  The fix's and the level's .gpt fill the engine's globals (GAM/Initeng.c): pointers, and whole
  blocks (the engine structure, g_stAlways, the object types, the input structure, the font's
  general block). On the 64-bit targets the native objects are the only ones, and these
  globals take them. On x86 they are the default too (mode 3, GAM_fn_ucWideNativeMode); the same
  fill is also a test of the native objects (R2_WIDE_NATIVE=1):
  after the level's load and its check, each global takes the native object built from the
  source its root names (the .gpt's pointer, recorded by the wide roots' read); the engine then
  runs on the native objects (the relocated ones stay allocated, unused), and its regression
  states must equal the relocated load's. Where the engine's own field holds another object,
  the engine changed it after its read: counted, so that the fill without the engine's read
  follows each such change.
  On x86 a block keeps the retail layout: every dword with a root is a pointer field.
 =======================================================================================
 */

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "GAM.h"
#include "GLD/GLD_Pub.h"
#include "GAM/ObjType.h"
#include "GAM/Always.h"
#include "GAM/Specif/PC_Session.h"
#include "GAM/Specif/PC_Init.h"
#include "FON/fonfont.h"
#include "IPT/IPT_Str.h"
#include "COL/COL.h"
#include "GEO.h"
#include "GAM/PlayAnim/Interpol/a3x_mem.h"
#include "GAM/Family.h"
#include "SHW/ShwConst.h"
#include "GAM/Actions/Dynam.h"
#include "GLD/GLD_Pub.h"
#include "GLI/Vpt3D.h"
#include "GAM/Specif/WideLoad.h"

/* the engine's globals the .gpt fills (GAM/Initeng.c) */
extern POS_tdstCompletePosition *POS_g_p_stIdentityMatrix;
extern void *HIE_g_a_hMatrixStack_backing[];
extern ACP_tdxHandleOfObject g_hCollisionGeoObj;
extern ACP_tdxHandleOfObject g_hStaticCollisionGeoObj;
#include "GAM/STRUCTUR/Input_s.h"
#include "MMG/Specif/PC_SNAReloc.h"
extern HIE_tdstSuperObject *gp_stDynamicWorld;
extern HIE_tdstSuperObject *gp_stInactiveDynamicWorld;
extern HIE_tdstSuperObject *SECT_hFatherSector;
extern HIE_tdstSuperObject *g_hCharacterLauchingSoundEvents;
extern ACP_tdxHandleOfMaterial g_hShadowPolygonVisualMaterial;
extern GMT_tdxHandleToGameMaterial g_hShadowPolygonGameMaterialInit;
extern GMT_tdxHandleToGameMaterial g_hShadowPolygonGameMaterial;
extern GLI_tdstTexture *g_p_stTextureOfTextureShadow;
extern ACP_tdxHandleOfObject p_hHandleOfGeometricShadowObject[SHW_C_xNbMaxOfShadows];
extern ACP_tdxHandleOfElement g_p_hHandleOfElementForShadow[SHW_C_xNbMaxOfShadows];
extern void *g_AlphabetCharacterPointer;
extern struct GEO_tdstGeometricObject_ *GLI_g_hMenuBackgroundObject;
extern void *GLI_gp_stMenuBackgroundElement;
/* the PC's texture table (the texture archive file, GLI/misc_trivial.c) */
extern struct GLI_tdstTexture_ *GLI_gs_aDEFTableOfTextureAlreadyRead[];
extern long HIE_g_lNbMatrixInStack;
extern void *__stdcall SND_fn_pGetBinEvent(unsigned long ulBinId);

/* the fix viewport's 3D attributes in the engine structure (as GAM/Initeng.c) */
#define GAM_M_stFixViewportAttr (g_stEngineStructure.stFixViewportAttr)
#define GAM_M_stFixAttributes3D (g_stEngineStructure.stFixAttributes3D)

#define C_lNbMatrixStack                50
#define C_lNbFixObjects                 20
#define C_lNbTextureSlots               1024

static unsigned char gs_bTestRead;
static unsigned char gs_ucMode;
static unsigned char gs_bTest;
static unsigned char gs_bPoison;
static unsigned long gs_ulPoisoned;
static unsigned long gs_ulSwapped;
static unsigned long gs_ulUnresolved;
static unsigned long gs_ulAmbiguous;
static unsigned long gs_ulMismatch;
static unsigned long gs_ulFillEngine;   /* roots the fill found no native for (the engine's object taken) */
static unsigned long gs_ulLayout;       /* members whose retail and native offsets or pointers disagree */
static char gs_szUnresolved[512];
static char gs_szMismatch[1024];

/* the native objects by default: mode 3 (the fix's globals filled in place of the engine's
   read of the fix's .gpt, then as 2), as on the 64-bit targets, so that the x86 build draws
   them with the hardware branch (docs/PLAN.md "Vulkan renderer"); the x86 test of the relocated
   load: R2_WIDE_NATIVE=0 (relocated), 1 (swap), 2 (swap + poison) */
unsigned char GAM_fn_ucWideNativeMode(void)
{
    const char *szValue;

    if (!gs_bTestRead)
    {
        szValue = getenv("R2_WIDE_NATIVE");
        gs_ucMode = (unsigned char)(szValue != NULL && szValue[0] >= '0' && szValue[0] <= '3' ? szValue[0] - '0' : 3);
        gs_bTest = (unsigned char)(gs_ucMode != 0);
        gs_bPoison = (unsigned char)(gs_ucMode >= 2);
        /* away from the retail layout the engine cannot read the images: the natives only */
        if (!GAM_M_bWideRetailLayout())
        {
            gs_ucMode = 3;
            gs_bTest = 1;
            gs_bPoison = 0;
        }
        gs_bTestRead = 1;
    }
    return gs_ucMode;
}

static unsigned char fn_bTest(void)
{
    GAM_fn_ucWideNativeMode();
    return gs_bTest;
}

/* the native object built from the source of an object of the relocated load, whatever its
   kind (one object per address; several kinds at one address name the same object or are
   counted ambiguous) */
static void *fn_p_vNative(SNA_tdxWideAddress _xSource)
{
    unsigned long ulKind;
    void *p_vNative;
    void *p_vFound = NULL;

    for (ulKind = 1; ulKind < eWideKindNbKinds; ulKind++)
    {
        p_vNative = SNA_fn_p_vWideFind(_xSource, ulKind);
        if (p_vNative == NULL)
            continue;
        if (p_vFound == NULL)
            p_vFound = p_vNative;
        else if (p_vNative != p_vFound)
            gs_ulAmbiguous++;
    }
    return p_vFound;
}

/* a name appended to a report list */
static void fn_vNote(char *_szList, unsigned long _ulSize, const char *_szField, long _lIndex)
{
    size_t lLength = strlen(_szList);

    if (lLength + 64 < _ulSize)
        sprintf(_szList + lLength, " %.40s[%ld]", _szField, _lIndex);
}

/* the source address the .gpt gave a root (GAM_fn_bWideLoadFixRoots, ..LevelRoots); 0 where
   the .gpt held no pointer */
static SNA_tdxWideAddress fn_xRoot(GAM_tdeWideRoot _eKind, unsigned long _ulIndex)
{
    GAM_tdstWideRoot *d_stRoot;
    unsigned long ulNbRoots;
    unsigned long ulRoot;

    ulNbRoots = GAM_fn_ulWideRoots(&d_stRoot);
    for (ulRoot = 0; ulRoot < ulNbRoots; ulRoot++)
        if (d_stRoot[ulRoot].ulKind == (unsigned long)_eKind && d_stRoot[ulRoot].ulIndex == _ulIndex)
            return d_stRoot[ulRoot].xAddress;
    return 0;
}

/* a field takes the native object built from its root's source. On x86 the engine has read
   the .gpt too: where its field holds another object of the relocated load (or none), the
   engine changed the field after its read, and the engine's object is kept (counted
   mismatched: each one is a rule the fill without the engine's read must follow). */
static void fn_vFillNamed(void **_p_p_vField, GAM_tdeWideRoot _eKind, unsigned long _ulIndex, const char *_szField,
                          long _lIndex)
{
    SNA_tdxWideAddress xRoot;
    SNA_tdxWideAddress xEngine;
    void *p_vNative;

    xRoot = fn_xRoot(_eKind, _ulIndex);
    p_vNative = xRoot != 0 ? fn_p_vNative(xRoot) : NULL;
    /* a fix global the fill of an earlier level gave its native already */
    if (p_vNative != NULL && *_p_p_vField == p_vNative)
        return;
    xEngine = *_p_p_vField != NULL ? SNA_fn_xWideSource(*_p_p_vField) : 0;
    if (xEngine != xRoot)
    {
        gs_ulMismatch++;
        fn_vNote(gs_szMismatch, sizeof(gs_szMismatch), _szField, _lIndex);
        fn_vNote(gs_szMismatch, sizeof(gs_szMismatch), xEngine == 0 ? (*_p_p_vField == NULL ? "=null" : "=outside") : "=other", 0);
        xRoot = xEngine;
        p_vNative = xRoot != 0 ? fn_p_vNative(xRoot) : NULL;
    }
    if (xRoot == 0)
        return;
    if (p_vNative == NULL)
    {
        gs_ulUnresolved++;
        fn_vNote(gs_szUnresolved, sizeof(gs_szUnresolved), _szField, _lIndex);
        return;
    }
    *_p_p_vField = p_vNative;
    gs_ulSwapped++;
}

#define fn_vFill(_p_p_vField, _eKind, _ulIndex) \
    fn_vFillNamed((void **)(_p_p_vField), (_eKind), (_ulIndex), #_p_p_vField, (long)(_ulIndex))

/* a dword of a block the engine reads again on its own, from another root */
typedef struct tdstOverride_
{
    unsigned long   ulDword;
    GAM_tdeWideRoot eKind;
    unsigned long   ulIndex;
} tdstOverride;

/* a block at the retail layout: each dword from its root (index: the dword) */
static void fn_vFillBlockNamed(void *_p_vBlock, unsigned long _ulBytes, GAM_tdeWideRoot _eKind,
                               const tdstOverride *_a_stOverride, unsigned long _ulNbOverrides, const char *_szBlock)
{
    GAM_tdeWideRoot eKind;
    unsigned long ulDword;
    unsigned long ulIndex;
    unsigned long ulOverride;

    /* away from the retail layout the block's dwords are not its members: mode 3 has filled
       the block by named members already (GAM_fn_vWideFillFix, ..Level) */
    if (!GAM_M_bWideRetailLayout())
        return;
    for (ulDword = 0; ulDword < _ulBytes / 4; ulDword++)
    {
        eKind = _eKind;
        ulIndex = ulDword;
        for (ulOverride = 0; ulOverride < _ulNbOverrides; ulOverride++)
            if (_a_stOverride[ulOverride].ulDword == ulDword)
            {
                eKind = _a_stOverride[ulOverride].eKind;
                ulIndex = _a_stOverride[ulOverride].ulIndex;
            }
        fn_vFillNamed((void **)_p_vBlock + ulDword, eKind, ulIndex, _szBlock, (long)ulDword);
    }
}

#define fn_vFillBlock(_p_vBlock, _ulBytes, _eKind, _a_stOverride, _ulNbOverrides) \
    fn_vFillBlockNamed((_p_vBlock), (_ulBytes), (_eKind), (_a_stOverride), (_ulNbOverrides), #_p_vBlock)

/* a field that holds an object of a load without roots (the texture archive file) takes the
   native object built from the same source */
static void fn_vSwapNamed(void **_p_p_vField, const char *_szField, long _lIndex)
{
    SNA_tdxWideAddress xSource;
    void *p_vNative;

    if (*_p_p_vField == NULL)
        return;
    xSource = SNA_fn_xWideSource(*_p_p_vField);
    if (xSource == 0)
        return;
    p_vNative = fn_p_vNative(xSource);
    if (p_vNative == NULL)
    {
        gs_ulUnresolved++;
        fn_vNote(gs_szUnresolved, sizeof(gs_szUnresolved), _szField, _lIndex);
        return;
    }
    *_p_p_vField = p_vNative;
    gs_ulSwapped++;
}

/* the engine's reads of a block's dword from another root (GAM/Initeng.c) */
static const tdstOverride gs_a_stAlwaysOverride[] =
{
    { offsetof(tdstAlways, ALW_h_LstAlwaysModel.hFirstElementDyn) / 4, eWideRootAlwaysModelFirst, 0 },
    { offsetof(tdstAlways, ALW_h_LstAlwaysModel.hLastElementDyn) / 4, eWideRootAlwaysModelLast, 0 },
};
static const tdstOverride gs_a_stEngineOverride[] =
{
    { offsetof(tdstEngineStructure, g_hMainActor) / 4, eWideRootMainCharacter, 0 },
};
static const tdstOverride gs_a_stInputOverride[] =
{
    { offsetof(IPT_tdstInput, d_stEntryElementArray) / 4, eWideRootEntryElementArray, 0 },
};

#define M_ulNbOverrides(_a_stOverride) (sizeof(_a_stOverride) / sizeof((_a_stOverride)[0]))

/* the native object of a root (NULL: the .gpt held none there) */
static void *fn_p_vRootNative(GAM_tdeWideRoot _eKind, unsigned long _ulIndex)
{
    SNA_tdxWideAddress xRoot = fn_xRoot(_eKind, _ulIndex);

    return xRoot != 0 ? fn_p_vNative(xRoot) : NULL;
}

/* the long a root kind and index held (0 when not read) */
static unsigned long fn_ulValue(GAM_tdeWideRoot _eKind, unsigned long _ulIndex)
{
    unsigned long ulValue;

    return GAM_fn_bWideValue(_eKind, _ulIndex, &ulValue) ? ulValue : 0;
}


/* A block's members as the .gpt holds them, at the retail layout (each dword a long of the
   stream, GAM_fn_bWideValue), and where this target holds them: a dword the .gpt gave a pointer
   takes its native, whatever the member's type (the engine relocates it so); the others their
   value, a long widened to the target's long. */
typedef struct tdstMember_
{
    unsigned short uwRetail;    /* the member's offset at the retail layout */
    unsigned short uwNative;    /* its offset at this target */
    unsigned short uwCount;     /* bytes (C_ucMemberBytes) or elements */
    unsigned char  ucKind;
} tdstMember;

#define C_ucMemberBytes     0   /* bytes as read */
#define C_ucMemberULong     1   /* unsigned longs, 4 bytes each at the retail layout */
#define C_ucMemberLong      2   /* longs */
#define C_ucMemberPointer   3   /* pointers */

#define M_stMember(_Type, _Member, _uwRetail, _ucKind, _uwCount) \
    { (_uwRetail), (unsigned short)offsetof(_Type, _Member), (_uwCount), (_ucKind) }
#define M_stAnchor(_Type, _Anchor, _uwRetail) \
    M_stMember(_Type, _Anchor.hFirstElementDyn, (_uwRetail), C_ucMemberPointer, 1), \
    M_stMember(_Type, _Anchor.hLastElementDyn, (_uwRetail) + 4, C_ucMemberPointer, 1), \
    M_stMember(_Type, _Anchor.lNumberOfElementsDyn, (_uwRetail) + 8, C_ucMemberLong, 1)
#define M_stPosition(_Type, _Position, _uwRetail) \
    M_stMember(_Type, _Position.ulType, (_uwRetail), C_ucMemberULong, 1), \
    M_stMember(_Type, _Position.stTranslationVectorPriv, (_uwRetail) + 0x04, C_ucMemberBytes, 0x0C), \
    M_stMember(_Type, _Position.stRotationMatrixPriv, (_uwRetail) + 0x10, C_ucMemberBytes, 0x24), \
    M_stMember(_Type, _Position.stTransformMatrixPriv, (_uwRetail) + 0x34, C_ucMemberBytes, 0x24)
/* a GLD_tdstViewportAttributes of the engine structure, field by field */
#define M_stViewportField(_Type, _Attr, _Field, _uwRetail, _ucKind, _uwCount) \
    { (_uwRetail), (unsigned short)(offsetof(_Type, _Attr) + offsetof(GLD_tdstViewportAttributes, _Field)), \
      (_uwCount), (_ucKind) }
#define M_stViewportAttr(_Type, _Attr, _uwRetail) \
    M_stViewportField(_Type, _Attr, dwInitialHeight, (_uwRetail), C_ucMemberULong, 22), \
    M_stViewportField(_Type, _Attr, iOffsetPosX, (_uwRetail) + 0x58, C_ucMemberBytes, 8), \
    M_stViewportField(_Type, _Attr, p_cVirtualScreen, (_uwRetail) + 0x60, C_ucMemberPointer, 1), \
    M_stViewportField(_Type, _Attr, lPitch, (_uwRetail) + 0x64, C_ucMemberLong, 1), \
    M_stViewportField(_Type, _Attr, p_vSpecificToXD, (_uwRetail) + 0x68, C_ucMemberPointer, 1), \
    M_stViewportField(_Type, _Attr, hDevice, (_uwRetail) + 0x6C, C_ucMemberBytes, 4)

static const tdstMember gs_a_stInputMember[] =
{
    M_stMember(IPT_tdstInput, ucOnePadActivate, 0x000, C_ucMemberBytes, 1),
    M_stMember(IPT_tdstInput, p_ucValideAndActiveDevice, 0x001, C_ucMemberBytes, IPT_E_NumberOfDeviceEvent),
    M_stMember(IPT_tdstInput, a_hINODevice, 0x014, C_ucMemberPointer, IPT_E_NumberOfDeviceEvent),
    M_stMember(IPT_tdstInput, p_ucKeyboardCounter, 0x060, C_ucMemberBytes, 256),
    M_stMember(IPT_tdstInput, p_ucPadAndJoyCounter, 0x160, C_ucMemberBytes, IPT_E_NumberOfDeviceEvent * IPT_E_NumberOfPadAndJoyAction),
    M_stMember(IPT_tdstInput, ucKeyboardType, 0x6DE, C_ucMemberBytes, 1),
    M_stMember(IPT_tdstInput, a_ucMouseButtonsCounter, 0x6DF, C_ucMemberBytes, 9),
    M_stMember(IPT_tdstInput, a_ucGap06E8, 0x6E8, C_ucMemberBytes, 24),
    M_stMember(IPT_tdstInput, ulNumberOfEntryElement, 0x700, C_ucMemberULong, 1),
    M_stMember(IPT_tdstInput, d_stEntryElementArray, 0x704, C_ucMemberPointer, 1),
    M_stAnchor(IPT_tdstInput, hEntryElement, 0x708),
    M_stMember(IPT_tdstInput, sEventHistoricSize, 0x714, C_ucMemberBytes, 2),
    M_stMember(IPT_tdstInput, hEventHistoric, 0x718, C_ucMemberPointer, 1),
    M_stMember(IPT_tdstInput, aucPcTail, 0x71C, C_ucMemberBytes, 0xB20 - 0x71C),
};

static const tdstMember gs_a_stFontMember[] =
{
    M_stMember(FON_tdstGeneral, ulElapsedTime, 0x00, C_ucMemberULong, 1),
    M_stMember(FON_tdstGeneral, hRandomHandle, 0x04, C_ucMemberULong, 1),
    M_stMember(FON_tdstGeneral, uwNumberOfLanguages, 0x08, C_ucMemberBytes, 2),
    M_stMember(FON_tdstGeneral, d_sLanguageArray, 0x0C, C_ucMemberPointer, 1),
    M_stMember(FON_tdstGeneral, p_stCommonLanguage, 0x10, C_ucMemberPointer, 1),
};

static const tdstMember gs_a_stAlwaysMember[] =
{
    M_stMember(tdstAlways, ulMaxNumberOfAlways, 0x00, C_ucMemberULong, 1),
    M_stAnchor(tdstAlways, ALW_h_LstAlwaysModel, 0x04),
    M_stMember(tdstAlways, d_stAlwaysSuperObject, 0x10, C_ucMemberPointer, 1),
    M_stMember(tdstAlways, d_stAlwaysEngineObjectInit, 0x14, C_ucMemberPointer, 1),
    M_stMember(tdstAlways, d_hAlwaysGenerator, 0x18, C_ucMemberPointer, 1),
};

static const tdstMember gs_a_stObjectTypeMember[] =
{
    M_stAnchor(tdstObjectType, hFamilyType, 0x00),
    M_stAnchor(tdstObjectType, hModelType, 0x0C),
    M_stAnchor(tdstObjectType, hPersonalType, 0x18),
};

static const tdstMember gs_a_stEngineMember[] =
{
    M_stMember(tdstEngineStructure, eEngineMode, 0x000, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, szLevelName, 0x001, C_ucMemberBytes, _MAX_NAME_LEVEL),
    M_stMember(tdstEngineStructure, szNextLevelName, 0x01F, C_ucMemberBytes, _MAX_NAME_LEVEL),
    M_stMember(tdstEngineStructure, szFirstLevelName, 0x03D, C_ucMemberBytes, _MAX_NAME_LEVEL),
    M_stMember(tdstEngineStructure, eInputMode, 0x05B, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, eDisplayFixMode, 0x05C, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, ulDisplayMode, 0x060, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.ulTrameNumber, 0x064, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.sTimerHandle, 0x068, C_ucMemberBytes, 2),
    M_stMember(tdstEngineStructure, stEngineTimer.ulCurrentTimerCount, 0x06C, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.ulDeltaTimerCount, 0x070, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.a_ulCounter, 0x074, C_ucMemberULong, C_NumberOfCounter),
    M_stMember(tdstEngineStructure, stEngineTimer.ulUsefulDeltaTime, 0x0B4, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.ulPauseTime, 0x0B8, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.xFrameLength, 0x0BC, C_ucMemberBytes, 4),
    M_stMember(tdstEngineStructure, stEngineTimer.stRealTimeCount.m_ulLowPart, 0x0C0, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.stRealTimeCount.m_ulHighPart, 0x0C4, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.stPauseTime.m_ulLowPart, 0x0C8, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.stPauseTime.m_ulHighPart, 0x0CC, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, stEngineTimer.ulTickPerMS, 0x0D0, C_ucMemberULong, 1),
    M_stMember(tdstEngineStructure, hGLDDevice, 0x0D4, C_ucMemberBytes, 2),
    M_stMember(tdstEngineStructure, hGLDViewport, 0x0D6, C_ucMemberBytes, 2),
    M_stViewportAttr(tdstEngineStructure, stViewportAttr, 0x0D8),
    M_stMember(tdstEngineStructure, p_stGameViewportCamera, 0x148, C_ucMemberPointer, 1),
    M_stMember(tdstEngineStructure, hDrawSem, 0x14C, C_ucMemberPointer, 1),
    M_stMember(tdstEngineStructure, hGLDFixViewport, 0x150, C_ucMemberBytes, 2),
    M_stViewportAttr(tdstEngineStructure, stFixViewportAttr, 0x154),
    M_stMember(tdstEngineStructure, stFixAttributes3D, 0x1C4, C_ucMemberBytes, 8),
    M_stMember(tdstEngineStructure, p_stFixCamera, 0x1CC, C_ucMemberPointer, 1),
    M_stMember(tdstEngineStructure, a_hViewportArray, 0x1D0, C_ucMemberPointer, 1),
    M_stAnchor(tdstEngineStructure, hCameraList, 0x1D4),
    M_stAnchor(tdstEngineStructure, hFamilyList, 0x1E0),
    M_stAnchor(tdstEngineStructure, hAlwaysActiveCharactersList, 0x1EC),
    M_stMember(tdstEngineStructure, g_hMainActor, 0x1F8, C_ucMemberPointer, 1),
    M_stMember(tdstEngineStructure, g_hNextMainActor, 0x1FC, C_ucMemberPointer, 1),
    M_stMember(tdstEngineStructure, h_StdCamCaracter, 0x200, C_ucMemberPointer, 1),
    M_stMember(tdstEngineStructure, p_stLanguageTable, 0x204, C_ucMemberPointer, 1),
    M_stMember(tdstEngineStructure, hLevelNameList, 0x208, C_ucMemberPointer, 1),
    M_stPosition(tdstEngineStructure, stMainCharacterPosition, 0x20C),
    M_stPosition(tdstEngineStructure, stMainCameraPosition, 0x264),
    M_stMember(tdstEngineStructure, lSubMapNumber, 0x2BC, C_ucMemberLong, 1),
    M_stMember(tdstEngineStructure, bEngineIsInPaused, 0x2C0, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, bEngineHasInPaused, 0x2C1, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, a_szLevelName, 0x2C2, C_ucMemberBytes, 80 * _MAX_NAME_LEVEL),
    M_stMember(tdstEngineStructure, ucNumberOfLevels, 0xC22, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, ucCurrentLevel, 0xC23, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, ucPreviousLevel, 0xC24, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, ucExitIdToQuitPrevLevel, 0xC25, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, ucLevelGlobalCounter, 0xC26, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, xDemoMode, 0xC27, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, ucCurrentLanguage, 0xC28, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, ucNbLanguages, 0xC29, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, bEngineFrozen, 0xC2A, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, bResurection, 0xC2B, C_ucMemberBytes, 1),
    M_stMember(tdstEngineStructure, cCameraMode, 0xC2C, C_ucMemberBytes, 1),
};

#define M_ulNbMembers(_a_stMember) (sizeof(_a_stMember) / sizeof((_a_stMember)[0]))

/* a dword's root's native, where a member element of this target holds a pointer */
static unsigned char fn_bRootPointer(unsigned char *_p_ucNative, unsigned long _ulNativeSize, GAM_tdeWideRoot _eKind,
                                     unsigned long _ulDword)
{
    SNA_tdxWideAddress xRoot = fn_xRoot(_eKind, _ulDword);
    void *p_vNative;

    if (xRoot == 0)
        return 0;
    if (_ulNativeSize < sizeof(void *))
    {
        gs_ulLayout++;  /* a pointer the member cannot hold at this target */
        return 1;
    }
    p_vNative = fn_p_vNative(xRoot);
    memcpy(_p_ucNative, &p_vNative, sizeof(void *));
    return 1;
}

static void fn_vFillMembers(void *_p_vBlock, GAM_tdeWideRoot _eKind, const tdstMember *_a_stMember,
                            unsigned long _ulNbMembers)
{
    const tdstMember *p_stMember;
    unsigned char *p_ucNative;
    unsigned long ulMember;
    unsigned long ulElement;
    unsigned long ulRetail;
    unsigned long ulValue;
    unsigned long ulULong;
    long lLong;
    void *p_vValue;

    for (ulMember = 0; ulMember < _ulNbMembers; ulMember++)
    {
        p_stMember = &_a_stMember[ulMember];
        /* at the retail layout the table's offsets are the compiler's */
        if (GAM_M_bWideRetailLayout() && p_stMember->uwRetail != p_stMember->uwNative)
            gs_ulLayout++;
        p_ucNative = (unsigned char *)_p_vBlock + p_stMember->uwNative;
        for (ulElement = 0; ulElement < p_stMember->uwCount; ulElement++)
        {
            switch (p_stMember->ucKind)
            {
            case C_ucMemberBytes:
                ulRetail = p_stMember->uwRetail + ulElement;
                /* a pointer among the bytes: placed only where the layouts agree */
                if ((ulRetail & 3) == 0 && ulElement + 4 <= p_stMember->uwCount
                    && fn_bRootPointer(p_ucNative + ulElement, GAM_M_bWideRetailLayout() ? 4 : 0, _eKind, ulRetail / 4))
                {
                    ulElement += 3;
                    break;
                }
                if (fn_xRoot(_eKind, ulRetail / 4) != 0)
                    gs_ulLayout++;  /* a pointer dword the member splits */
                ulValue = fn_ulValue(_eKind, ulRetail / 4);
                p_ucNative[ulElement] = (unsigned char)(ulValue >> (8 * (ulRetail & 3)));
                break;
            case C_ucMemberULong:
                ulRetail = p_stMember->uwRetail / 4 + ulElement;
                if (fn_bRootPointer(p_ucNative + ulElement * sizeof(unsigned long), sizeof(unsigned long), _eKind, ulRetail))
                    break;
                ulULong = fn_ulValue(_eKind, ulRetail) & 0xFFFFFFFFUL;
                memcpy(p_ucNative + ulElement * sizeof(unsigned long), &ulULong, sizeof(unsigned long));
                break;
            case C_ucMemberLong:
                ulRetail = p_stMember->uwRetail / 4 + ulElement;
                if (fn_bRootPointer(p_ucNative + ulElement * sizeof(long), sizeof(long), _eKind, ulRetail))
                    break;
                lLong = (long)(int)(fn_ulValue(_eKind, ulRetail) & 0xFFFFFFFFUL);
                memcpy(p_ucNative + ulElement * sizeof(long), &lLong, sizeof(long));
                break;
            default:
                ulRetail = p_stMember->uwRetail / 4 + ulElement;
                if (fn_bRootPointer(p_ucNative + ulElement * sizeof(void *), sizeof(void *), _eKind, ulRetail))
                    break;
                /* no pointer read there: the value as the engine keeps it (0 in the data) */
                p_vValue = (void *)(size_t)fn_ulValue(_eKind, ulRetail);
                memcpy(p_ucNative + ulElement * sizeof(void *), &p_vValue, sizeof(void *));
                break;
            }
        }
    }
}

/* a little-endian dword of a raw record */
static unsigned long fn_ulGet32(const unsigned char *_p_ucData)
{
    return (unsigned long)_p_ucData[0] | ((unsigned long)_p_ucData[1] << 8) | ((unsigned long)_p_ucData[2] << 16)
           | ((unsigned long)_p_ucData[3] << 24);
}

/* the animation stacks' infos as the .gpt holds them (four longs each) */
static void fn_vStackInfosFromRetail(const unsigned char *_p_ucRetail)
{
    long lStack;
    const unsigned char *p_ucInfo;

    for (lStack = 0; lStack < eStackNbMax; lStack++)
    {
        p_ucInfo = _p_ucRetail + lStack * 16;
        tdstStacks[lStack].ulPosAlloc = fn_ulGet32(p_ucInfo);
        tdstStacks[lStack].ulStackPos = fn_ulGet32(p_ucInfo + 4);
        tdstStacks[lStack].ulMaxPos = fn_ulGet32(p_ucInfo + 8);
        tdstStacks[lStack].ulResetPos = fn_ulGet32(p_ucInfo + 12);
    }
}



/* R2_WIDE_NATIVE=3, in place of the engine's read of the fix's .gpt (GAM/Initeng.c), after the
   fix's roots: the fix's globals from the roots, the natives and the values, with the engine's
   own changes (the identity template, the input structure's runtime fields kept). */
void GAM_fn_vWideFillFix(void)
{
    struct IPT_tdstHistoricElement_ *hSavedEventHistoric;
    struct stDevice *a_hSavedDevice[sizeof(IPT_g_hInputStructure.a_hINODevice) / sizeof(IPT_g_hInputStructure.a_hINODevice[0])];
    unsigned char a_ucSavedDeviceFlag[sizeof(IPT_g_hInputStructure.p_ucValideAndActiveDevice)];
    unsigned char ucSavedOnePad;
    unsigned char ucSavedKeyboardType;
    SNA_tdxWideAddress a_xStack[eStackNbMax];
    SNA_tdxWideAddress xFixModel;
    long lIndex;

    POS_g_p_stIdentityMatrix = (POS_tdstCompletePosition *)fn_p_vRootNative(eWideRootIdentityMatrix, 0);
    if (POS_g_p_stIdentityMatrix != NULL)
    {
        POS_g_p_stIdentityMatrix->ulType = 1;
        MTH3D_M_vNullVector(&POS_g_p_stIdentityMatrix->stTranslationVectorPriv);
        MTH3D_M_vSetIdentityMatrix(&POS_g_p_stIdentityMatrix->stRotationMatrixPriv);
        MTH3D_M_vSetIdentityMatrix(&POS_g_p_stIdentityMatrix->stTransformMatrixPriv);
    }
    for (lIndex = 1; lIndex <= C_lNbMatrixStack; lIndex++)
        HIE_g_a_hMatrixStack_backing[lIndex] = fn_p_vRootNative(eWideRootMatrixStack, (unsigned long)lIndex);
    HIE_g_lNbMatrixInStack = (long)fn_ulValue(eWideRootMatrixCount, 0);
    g_hCollisionGeoObj = (ACP_tdxHandleOfObject)fn_p_vRootNative(eWideRootCollisionGeoObj, 0);
    g_hStaticCollisionGeoObj = (ACP_tdxHandleOfObject)fn_p_vRootNative(eWideRootStaticCollisionGeoObj, 0);
    /* the 0xAC block: the engine's entry actions, one handle per dword */
    for (lIndex = 0; lIndex < (long)(sizeof(g_st_3DOS_EntryActions) / sizeof(IPT_tdxHandleToEntryElement)); lIndex++)
        ((IPT_tdxHandleToEntryElement *)&g_st_3DOS_EntryActions)[lIndex] =
            (IPT_tdxHandleToEntryElement)fn_p_vRootNative(eWideRootFixBlock, (unsigned long)lIndex);

    hSavedEventHistoric = IPT_g_hInputStructure.hEventHistoric;
    ucSavedKeyboardType = IPT_g_hInputStructure.ucKeyboardType;
    ucSavedOnePad = IPT_g_hInputStructure.ucOnePadActivate;
    memcpy(a_ucSavedDeviceFlag, IPT_g_hInputStructure.p_ucValideAndActiveDevice, sizeof(a_ucSavedDeviceFlag));
    memcpy(a_hSavedDevice, IPT_g_hInputStructure.a_hINODevice, sizeof(a_hSavedDevice));
    IPT_gd_hKeyAndPadDefine = (struct IPT_tdstKeyAndPadDefine_ *)fn_p_vRootNative(eWideRootKeyAndPadDefine, 0);
    fn_vFillMembers(&IPT_g_hInputStructure, eWideRootInputStructure, gs_a_stInputMember, M_ulNbMembers(gs_a_stInputMember));
    IPT_g_hInputStructure.d_stEntryElementArray = (struct IPT_tdstEntryElement_ *)fn_p_vRootNative(eWideRootEntryElementArray, 0);
    IPT_g_hInputStructure.hEventHistoric = hSavedEventHistoric;
    memcpy(IPT_g_hInputStructure.a_hINODevice, a_hSavedDevice, sizeof(a_hSavedDevice));
    memcpy(IPT_g_hInputStructure.p_ucValideAndActiveDevice, a_ucSavedDeviceFlag, sizeof(a_ucSavedDeviceFlag));
    IPT_g_hInputStructure.ucOnePadActivate = ucSavedOnePad;
    IPT_g_hInputStructure.ucKeyboardType = ucSavedKeyboardType;
    fn_vFillMembers(&FON_g_stGeneral, eWideRootFontGeneral, gs_a_stFontMember, M_ulNbMembers(gs_a_stFontMember));

    /* the animation stacks: the engine's own, the fix's part from its image */
    fn_vStackInfosFromRetail(GAM_fn_p_ucWideFixStacks());
    for (lIndex = 0; lIndex < eStackNbMax; lIndex++)
        a_xStack[lIndex] = (SNA_tdxWideAddress)fn_ulValue(eWideRootAnimStack, (unsigned long)lIndex);
    GAM_fn_bWideLoadAnimStacks(a_xStack);
    /* the fix's .gpt's last pointer: the fix's always model the level's models are linked behind */
    xFixModel = (SNA_tdxWideAddress)fn_ulValue(eWideRootAnimStack, eStackNbMax);
    SNA_g_stFixInfo.p_ulFixInfo = xFixModel != 0 ? (unsigned int *)fn_p_vNative(xFixModel) : NULL;
}

/* a root's native, else (x86) the engine's object at its source */
static void *fn_p_vRootObject(GAM_tdeWideRoot _eKind, unsigned long _ulIndex)
{
    SNA_tdxWideAddress xRoot = fn_xRoot(_eKind, _ulIndex);
    void *p_vNative;

    if (xRoot == 0)
        return NULL;
    p_vNative = fn_p_vNative(xRoot);
    if (p_vNative != NULL)
        return p_vNative;
    gs_ulFillEngine++;
    return SNA_fn_p_vWideEngine(xRoot);
}


/* R2_WIDE_NATIVE=3, in place of the engine's read of the level's .gpt (GAM/Initeng.c), after the
   level's roots and loaders: the level's globals from the roots, the natives and the values,
   with the engine's own changes (the fix objects' table and dynamics, the lists' links, the
   engine structure's runtime fields kept). */
void GAM_fn_vWideFillLevel(unsigned char _bFirstLevelDone)
{
    tdstEngineObject *p_stActor;
    HIE_tdstSuperObject *p_stSuperObject;
    ALW_tdxHandleToModelList hModel, hPreviousModel, hFixModel;
    tdhHandleToObjectTypeElement hElement, hPreviousElement;
    LST2_M_DynamicAnchorDeclaration(tdhHandleToObjectTypeElement) *a_p_stTypeList[3];
    tdstFamily *p_stFamily, *p_stPreviousFamily;
    unsigned int *p_uiLink;
    char szSaveFirstName[260];
    char szSaveNextName[260];
    tdstEngineTimerStructure stSaveTimer;
    tdeEngineMode eSaveMode;
    void *p_vSaveLevelNameList;
    void *p_vSaveDrawSem;
    MTH_tdxReal xSaveNear;
    unsigned char ucSavePreviousLevel, ucSaveExitId;
    const int *a_p_lFixLink[3];
    const tdstStackInfos *p_stStack;
    const unsigned char *p_ucData;
    unsigned long ulCount;
    long lIndex;

    gs_ulFillEngine = 0;
    SNA_g_stFixInfo.ulNbFixObject = GAM_fn_ulWideNbFixObjects();
    for (lIndex = 0; lIndex < (long)SNA_g_stFixInfo.ulNbFixObject && lIndex < C_lNbFixObjects; lIndex++)
    {
        p_stActor = (tdstEngineObject *)fn_p_vRootObject(eWideRootFixObject, (unsigned long)lIndex);
        p_stSuperObject = (HIE_tdstSuperObject *)fn_p_vRootObject(eWideRootFixObjectSuperObject, (unsigned long)lIndex);
        if (p_stSuperObject != NULL)
        {
            /* the actor of the fix object's super-object in this level (patched by the loaders) */
            p_stActor = p_stSuperObject->ulTypeOfLinkedObject == HIE_C_ulActor
                ? (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(p_stSuperObject) : NULL;
            if (_bFirstLevelDone && p_stActor != NULL && p_stActor->h_Dynam != NULL)
                fn_vDynamInit(p_stActor, (tdeObjectTreeInit)0);
        }
        SNA_g_stFixInfo.a_ulFixObject[lIndex] = (size_t)p_stActor;
    }

    gp_stActualWorld = (HIE_tdstSuperObject *)fn_p_vRootObject(eWideRootActualWorld, 0);
    gp_stDynamicWorld = (HIE_tdstSuperObject *)fn_p_vRootObject(eWideRootDynamicWorld, 0);
    gp_stInactiveDynamicWorld = (HIE_tdstSuperObject *)fn_p_vRootObject(eWideRootInactiveDynamicWorld, 0);
    SECT_hFatherSector = (HIE_tdstSuperObject *)fn_p_vRootObject(eWideRootFatherSector, 0);
    g_hLoadedSuperObjectRoot = SECT_hFatherSector;
    gs_hFirstSubMapPosition = (GAM_PC_tdstMapLinkPos *)fn_p_vRootObject(eWideRootMapLinkPosList, 0);

    /* the always structure, its model list, the four fix links, the models' links */
    fn_vFillMembers(&g_stAlways, eWideRootAlways, gs_a_stAlwaysMember, M_ulNbMembers(gs_a_stAlwaysMember));
    g_stAlways.ALW_h_LstAlwaysModel.hFirstElementDyn = (ALW_tdxHandleToModelList)fn_p_vRootObject(eWideRootAlwaysModelFirst, 0);
    g_stAlways.ALW_h_LstAlwaysModel.hLastElementDyn = (ALW_tdxHandleToModelList)fn_p_vRootObject(eWideRootAlwaysModelLast, 0);
    /* the engine's dword writes, as the models' links: the level's first model behind the fix's */
    hModel = (ALW_tdxHandleToModelList)fn_p_vRootObject(eWideRootFixLink, 0);
    if (SNA_g_stFixInfo.p_ulFixInfo != NULL)
    {
        hFixModel = (ALW_tdxHandleToModelList)SNA_g_stFixInfo.p_ulFixInfo;
        hFixModel->hNextBrotherDyn = hModel;
        if (hModel != NULL)
            hModel->hPrevBrotherDyn = hFixModel;
    }
    hPreviousModel = NULL;
    for (hModel = g_stAlways.ALW_h_LstAlwaysModel.hLastElementDyn; hModel != NULL; hModel = hModel->hPrevBrotherDyn)
    {
        hModel->hNextBrotherDyn = hPreviousModel;
        hModel->hFatherDyn = &g_stAlways.ALW_h_LstAlwaysModel;
        hPreviousModel = hModel;
    }
    a_p_lFixLink[0] = &SNA_g_stFixInfo.lFixInfoAnchor1;
    a_p_lFixLink[1] = &SNA_g_stFixInfo.lFixInfoAnchor2;
    a_p_lFixLink[2] = &SNA_g_stFixInfo.lFixInfoAnchor3;
    for (lIndex = 0; lIndex < 3; lIndex++)
    {
        p_uiLink = (unsigned int *)fn_p_vRootObject(eWideRootFixLink, (unsigned long)lIndex + 1);
        if (*a_p_lFixLink[lIndex] != 0 && p_uiLink != NULL)
            *(int *)(p_uiLink + 1) = *a_p_lFixLink[lIndex];
    }

    /* the object types: three lists, each relinked from its last element */
    fn_vFillMembers(&g_stObjectTypes, eWideRootObjectTypes, gs_a_stObjectTypeMember, M_ulNbMembers(gs_a_stObjectTypeMember));
    a_p_stTypeList[0] = (void *)&g_stObjectTypes.hFamilyType;
    a_p_stTypeList[1] = (void *)&g_stObjectTypes.hModelType;
    a_p_stTypeList[2] = (void *)&g_stObjectTypes.hPersonalType;
    for (lIndex = 0; lIndex < 3; lIndex++)
    {
        hPreviousElement = NULL;
        for (hElement = a_p_stTypeList[lIndex]->hLastElementDyn; hElement != NULL; hElement = hElement->hPrevBrotherDyn)
        {
            hElement->hNextBrotherDyn = hPreviousElement;
            hElement->hFatherDyn = (void *)a_p_stTypeList[lIndex];
            hPreviousElement = hElement;
        }
    }

    /* the engine structure, its runtime fields kept */
    eSaveMode = g_stEngineStructure.eEngineMode;
    p_vSaveLevelNameList = g_stEngineStructure.hLevelNameList;
    ucSavePreviousLevel = g_stEngineStructure.ucPreviousLevel;
    ucSaveExitId = g_stEngineStructure.ucExitIdToQuitPrevLevel;
    strcpy(szSaveFirstName, g_stEngineStructure.szFirstLevelName);
    strcpy(szSaveNextName, g_stEngineStructure.szNextLevelName);
    xSaveNear = ((GLI_tdstSpecificAttributesFor3D *)GAM_M_stFixViewportAttr.p_vSpecificToXD)->xNear;
    stSaveTimer = g_stEngineStructure.stEngineTimer;
    p_vSaveDrawSem = g_stEngineStructure.hDrawSem;
    fn_vFillMembers(&g_stEngineStructure, eWideRootEngineStructure, gs_a_stEngineMember, M_ulNbMembers(gs_a_stEngineMember));
    GAM_M_stFixAttributes3D.p_stCam = (GLI_tdstCamera *)g_stEngineStructure.p_stFixCamera;
    GAM_M_stFixAttributes3D.xNear = xSaveNear;
    GAM_M_stFixViewportAttr.p_vSpecificToXD = &GAM_M_stFixAttributes3D;
    /* the names as strings: the bytes after each name's end stay the .gpt's */
    strcpy(g_stEngineStructure.szFirstLevelName, szSaveFirstName);
    strcpy(g_stEngineStructure.szNextLevelName, szSaveNextName);
    g_stEngineStructure.ucPreviousLevel = ucSavePreviousLevel;
    g_stEngineStructure.ucExitIdToQuitPrevLevel = ucSaveExitId;
    g_stEngineStructure.hDrawSem = p_vSaveDrawSem;
    g_stEngineStructure.stEngineTimer = stSaveTimer;
    g_stEngineStructure.hLevelNameList = p_vSaveLevelNameList;
    g_stEngineStructure.eEngineMode = eSaveMode;
    p_stPreviousFamily = NULL;
    for (p_stFamily = g_stEngineStructure.hFamilyList.hLastElementDyn; p_stFamily != NULL; p_stFamily = p_stFamily->hPrevBrotherDyn)
    {
        p_stFamily->hNextBrotherDyn = p_stPreviousFamily;
        p_stFamily->hFatherDyn = &g_stEngineStructure.hFamilyList;
        p_stPreviousFamily = p_stFamily;
    }

    gp_stLight = fn_p_vRootObject(eWideRootLight, 0);
    g_stEngineStructure.g_hMainActor = (HIE_tdstSuperObject *)fn_p_vRootObject(eWideRootMainCharacter, 0);
    g_stEngineStructure.g_hNextMainActor = NULL;
    g_hCharacterLauchingSoundEvents = (HIE_tdstSuperObject *)fn_p_vRootObject(eWideRootCharacterLaunchingSoundEvents, 0);
    g_hShadowPolygonVisualMaterial = (ACP_tdxHandleOfMaterial)fn_p_vRootObject(eWideRootShadowVisualMaterial, 0);
    g_hShadowPolygonGameMaterialInit = (GMT_tdxHandleToGameMaterial)fn_p_vRootObject(eWideRootShadowGameMaterialInit, 0);
    g_hShadowPolygonGameMaterial = (GMT_tdxHandleToGameMaterial)fn_p_vRootObject(eWideRootShadowGameMaterial, 0);
    g_p_stTextureOfTextureShadow = (GLI_tdstTexture *)fn_p_vRootObject(eWideRootShadowTexture, 0);
    COL_g_d_lTaggedFacesTable = (long *)fn_p_vRootObject(eWideRootTaggedFacesTable, 0);
    for (lIndex = 0; lIndex < SHW_C_xNbMaxOfShadows; lIndex++)
    {
        g_p_hHandleOfElementForShadow[lIndex] = (ACP_tdxHandleOfElement)(unsigned short)fn_ulValue(eWideRootShadowGeoObject, 2 * (unsigned long)lIndex);
        p_hHandleOfGeometricShadowObject[lIndex] = (ACP_tdxHandleOfObject)fn_p_vRootObject(eWideRootShadowGeoObject, 2 * (unsigned long)lIndex + 1);
    }

    /* the level's part of the animation stacks, into the fix's arrays */
    fn_vStackInfosFromRetail(GAM_fn_p_ucWideLevelStacks());
    for (lIndex = 0; lIndex < eStackNbMax; lIndex++)
    {
        p_stStack = &tdstStacks[lIndex];
        ulCount = p_stStack->ulStackPos - p_stStack->ulResetPos;
        if (ulCount == 0)
            continue;
        /* the events: the native event stack, written by the animations' loader */
        if (lIndex != eStackEvents && (p_ucData = GAM_fn_p_ucWideLevelStackData((unsigned long)lIndex)) != NULL)
            GAM_fn_vWideCopyStackPart(lIndex, p_stStack->ulResetPos, p_ucData, ulCount);
    }

    g_AlphabetCharacterPointer = fn_p_vRootObject(eWideRootAlphabet, 0);
    GLI_g_hMenuBackgroundObject = (struct GEO_tdstGeometricObject_ *)fn_p_vRootObject(eWideRootMagicMirrorObject, 0);
    GLI_gp_stMenuBackgroundElement = GLI_g_hMenuBackgroundObject->d_stListOfElements[0];
    g_bBeginMapSoundEventFlag = (ACP_tdxBool)fn_ulValue(eWideRootMapMusic, 0);
    g_stBeginMapSoundEvent.Id = (tdxId)fn_ulValue(eWideRootMapMusic, 1);
    g_stBeginMapSoundEvent.pstPtr = (SND_tdstBlockEvent *)SND_fn_pGetBinEvent(g_stBeginMapSoundEvent.Id);
}

/* After the level's load and its check (GAM/Initeng.c): the fix's and the level's globals. */
void GAM_fn_vWideSwapLevel(const char *_szLevel)
{
    const char *szReport;
    FILE *p_stFile;
    long lIndex;

    if (!fn_bTest())
        return;
    gs_ulSwapped = gs_ulUnresolved = gs_ulAmbiguous = gs_ulMismatch = 0;
    gs_szUnresolved[0] = 0;
    gs_szMismatch[0] = 0;

    /* the fix's .gpt */
    fn_vFill(&POS_g_p_stIdentityMatrix, eWideRootIdentityMatrix, 0);
    for (lIndex = 1; lIndex <= C_lNbMatrixStack; lIndex++)
        fn_vFill(&HIE_g_a_hMatrixStack_backing[lIndex], eWideRootMatrixStack, lIndex);
    fn_vFill(&g_hCollisionGeoObj, eWideRootCollisionGeoObj, 0);
    fn_vFill(&g_hStaticCollisionGeoObj, eWideRootStaticCollisionGeoObj, 0);
    for (lIndex = 0; lIndex < (long)(sizeof(g_st_3DOS_EntryActions) / sizeof(IPT_tdxHandleToEntryElement)); lIndex++)
        fn_vFill(&((IPT_tdxHandleToEntryElement *)&g_st_3DOS_EntryActions)[lIndex], eWideRootFixBlock, lIndex);
    fn_vFill(&IPT_gd_hKeyAndPadDefine, eWideRootKeyAndPadDefine, 0);
    fn_vFillBlock(&IPT_g_hInputStructure, sizeof(IPT_g_hInputStructure), eWideRootInputStructure,
                  gs_a_stInputOverride, M_ulNbOverrides(gs_a_stInputOverride));
    fn_vFillBlock(&FON_g_stGeneral, sizeof(FON_g_stGeneral), eWideRootFontGeneral, NULL, 0);

    /* the level's .gpt */
    for (lIndex = 0; lIndex < (long)SNA_g_stFixInfo.ulNbFixObject && lIndex < C_lNbFixObjects; lIndex++)
        fn_vFill(&SNA_g_stFixInfo.a_ulFixObject[lIndex], eWideRootFixObject, lIndex);
    fn_vFill(&gp_stActualWorld, eWideRootActualWorld, 0);
    fn_vFill(&gp_stDynamicWorld, eWideRootDynamicWorld, 0);
    fn_vFill(&gp_stInactiveDynamicWorld, eWideRootInactiveDynamicWorld, 0);
    fn_vFill(&SECT_hFatherSector, eWideRootFatherSector, 0);
    fn_vFill(&g_hLoadedSuperObjectRoot, eWideRootFatherSector, 0);
    fn_vFill(&gs_hFirstSubMapPosition, eWideRootMapLinkPosList, 0);
    fn_vFillBlock(&g_stAlways, sizeof(g_stAlways), eWideRootAlways,
                  gs_a_stAlwaysOverride, M_ulNbOverrides(gs_a_stAlwaysOverride));
    fn_vFillBlock(&g_stObjectTypes, sizeof(g_stObjectTypes), eWideRootObjectTypes, NULL, 0);
    fn_vFillBlock(&g_stEngineStructure, sizeof(g_stEngineStructure), eWideRootEngineStructure,
                  gs_a_stEngineOverride, M_ulNbOverrides(gs_a_stEngineOverride));
    fn_vFill(&gp_stLight, eWideRootLight, 0);
    fn_vFill(&g_hCharacterLauchingSoundEvents, eWideRootCharacterLaunchingSoundEvents, 0);
    fn_vFill(&g_hShadowPolygonVisualMaterial, eWideRootShadowVisualMaterial, 0);
    fn_vFill(&g_hShadowPolygonGameMaterialInit, eWideRootShadowGameMaterialInit, 0);
    fn_vFill(&g_hShadowPolygonGameMaterial, eWideRootShadowGameMaterial, 0);
    fn_vFill(&g_p_stTextureOfTextureShadow, eWideRootShadowTexture, 0);
    fn_vFill(&COL_g_d_lTaggedFacesTable, eWideRootTaggedFacesTable, 0);
    for (lIndex = 0; lIndex < SHW_C_xNbMaxOfShadows; lIndex++)
        fn_vFill(&p_hHandleOfGeometricShadowObject[lIndex], eWideRootShadowGeoObject, 2 * lIndex + 1);
    fn_vFill(&g_AlphabetCharacterPointer, eWideRootAlphabet, 0);
    fn_vFill(&GLI_g_hMenuBackgroundObject, eWideRootMagicMirrorObject, 0);
    if (GLI_g_hMenuBackgroundObject != NULL)
        GLI_gp_stMenuBackgroundElement = GLI_g_hMenuBackgroundObject->d_stListOfElements[0];

    /* the texture archive file's table (no roots) */
    for (lIndex = 0; lIndex < C_lNbTextureSlots; lIndex++)
        fn_vSwapNamed((void **)&GLI_gs_aDEFTableOfTextureAlreadyRead[lIndex], "GLI_gs_aDEFTableOfTextureAlreadyRead", lIndex);

    /* R2_WIDE_NATIVE=2: the level's relocated objects the natives replace overwritten, so that
       a use left of one crashes or changes the regression states (not the fix's: the engine's
       load of the next level reads the fix objects) */
    gs_ulPoisoned = gs_bPoison ? SNA_fn_ulWidePoison(0xCC, 0) : 0;

    szReport = getenv("R2_WIDE_REPORT");
    if (szReport != NULL && (p_stFile = fopen(szReport, "a")) != NULL)
    {
        fprintf(p_stFile, "swap %s swapped %lu unresolved %lu ambiguous %lu mismatched %lu poisoned %lu fillengine %lu layout %lu%s |%s\n",
                _szLevel != NULL ? _szLevel : "?", gs_ulSwapped, gs_ulUnresolved, gs_ulAmbiguous, gs_ulMismatch,
                gs_ulPoisoned, gs_ulFillEngine, gs_ulLayout, gs_szUnresolved, gs_szMismatch);
        fclose(p_stFile);
    }
}
