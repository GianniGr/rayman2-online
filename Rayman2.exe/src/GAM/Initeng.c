#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include "GAM/GameEng.h"
#include "MMG/Specif/PC_SNAReloc.h"
#include "AI/Specif/PC_Procedur.h"
#include "MMG/Specif/PC_Init.h"
#include "AI.h"
#include "SPO/HieExt.h"
#include "HIE/Specif/PC_HieSpObj.h"
#include "GAM/Specif/PC_Init.h"
#include "GLI/Specif/PC_Globals.h"
#include "VIG/Specif/PC_Vignette.h"
#include "MMG/Specif/PC_DscFile.h"
#include "GAM/Micros.h"
#include "GAM/GamOpt.h"
#include "GAM/Specif/PC_Session.h"
#include "MGT/Specif/PC_MGT.h"
#include "GAM.h"

#include "GLI/Specif/PC_DevVpt.h"
#include "GAM/ToolCam.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/effect.h"
#include "GAM/TextFrmt.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "GEO/GeoBdVol.h"
#include "ERM/CpaError.h"

#include "GAM/ErrGame.h"
#include "GAM/Specif/PC_WinMain.h"

#include "GAM/GAM_langonce.h"
#include "GAM/GAM_advset.h"
#include "GAM/Specif/Rumble.h"
#if defined(RAYMAN2_DREAMCAST_LEVELS)
#include "GAM/Specif/DCLoad.h"
#endif
#if defined(RAYMAN2_WIDE_LEVELS)
#include "GAM/Specif/WideLoad.h"
#endif
#include "IPT/Specif/sdl_ipt.h"
#include "SPO.h"

#include "POS.h"
#include "GAM/PlayAnim.h"
#include "SAI/SAI.h"
#include "GLI/Init_Gli.h"
#include "SHW/ShwFunct.h"
#include "GLI/watrplan.h"
#include "GLI/light.h"
#include "GLI/Camera.h"
#include "FON/fonfont.h"

#include "GAM/Always.h"
#include "GAM/ZeMem.h"
#include "SND/sndtype.h"
#include "SND/sndfile.h"
#include "GAM/PlayAnim/Interpol/a3x_mem.h"
#include "GLD/GLD_Pub.h"
#include "GLI/Vpt3D.h"
#include "GAM/Family.h"
#include "GAM/ObjType.h"
#include "GAM/STRUCTUR/Engmode.h"
#include "MTH/MTH3D.h"
#include "COL/OctreeGO.h"
#include "FIL/FIL_Pub.h"
#include "FIL/Specif/PC_File.h"
#include "GLI.h"
#include "GAM/Basic.h"
#include "SND/SND.h"
#include "AGO/AGO_pub.h"
#include "GEO/GeoMem.h"
#include "TMP/Tmp_Ext.h"
#ifdef RAYMAN2_MODERN
#include "GliModern/GliModern.h"
#endif /* RAYMAN2_MODERN */
#include "GAM/Actions/Dynam.h"
#include "MOR/MOR.h"
#include "GAM/ZdxStuff.h"
#include "GAM/Actions/MS_Micro.h"
#include "MGT/MGTProto.h"
#include "GLI/Object.h"
#include "PRF.h"

HIE_tdxHandleToSuperObject g_hLoadedSuperObjectRoot = NULL;

ACP_tdxBool g_bBeginMapSoundEventFlag=FALSE;

SND_tduRefEvt g_stBeginMapSoundEvent;   /* 0x005013CC */

#include "AI/AI_Proto.h"
#include "GAM/GamSave.h"
#include "GAM/Specif/PC_GamSave.h"

#include "IPT/IPT_Str.h"
#include "IPT/IPT.h"
#include "GAM/STRUCTUR/Input_s.h"

#include "FON/FonPub.h"

#include "SND/sound3D.h"
#include "SND/sndldbin.h"

#include "GLI/GLI_Defn.h"

#include "IPT/IPT_Main.h"

/* 0x00510BA0 */
extern POS_tdstCompletePosition *POS_g_p_stIdentityMatrix;

/* 0x0045EDA0 */
void __cdecl fn_vLoadFix(void)
{
    extern POS_tdstCompletePosition *POS_g_p_stIdentityMatrix; /* 0x510BA0 */
    extern long HIE_g_lNbMatrixInStack;                     /* 0x4B98D4 */

    char szFixSnaPath[_MAX_PATH];
    char szFixGptPath[_MAX_PATH];
    FIL_tdxHandleToFileNameList hSavedLevelNameList;
    struct IPT_tdstHistoricElement_ *hSavedEventHistoric;   /* 0x50A578 */
    struct stDevice **a_hSavedINODevice;     /* 0x509E74 */
    unsigned char *aucSavedFlagsB;           /* 0x509E61 */
    unsigned char ucSavedOnePadActivate;     /* 0x509E60 */
    unsigned char ucSavedKeyboardType;       /* 0x50A53E */
    long          lIdx;

    hSavedLevelNameList = g_stEngineStructure.hLevelNameList;
    SNA_PC_vVerifyCdLevelsFile();

    sprintf(szFixSnaPath, "%s\\Fix.sna", fn_szGetLevelsDataPath());
    SNA_g_ucNextRelocationTableToLoad = 0xff;
    SNA_PC_g_ucNextRelocationTableKind = 0;
#ifdef RAYMAN2_WIDE_LEVELS
    /* R2_WIDE_NATIVE=3: no relocated image; the natives are built from the wide one */
    if (GAM_fn_ucWideNativeMode() != 3)
#endif /* RAYMAN2_WIDE_LEVELS */
    SNA_fn_bReadAllMemoryBlocks(szFixSnaPath);
#ifdef RAYMAN2_WIDE_LEVELS
    SNA_fn_bWideLoadFile(szFixSnaPath, (unsigned char)(GAM_fn_ucWideNativeMode() != 3));
#endif /* RAYMAN2_WIDE_LEVELS */

#ifdef RAYMAN2_WIDE_LEVELS
    /* R2_WIDE_NATIVE=3: the fix's globals from the native objects, without the relocated read */
    if (GAM_fn_ucWideNativeMode() == 3)
    {
        sprintf(szFixGptPath, "%s\\Fix.gpt", fn_szGetLevelsDataPath());
        SNA_g_ucNextRelocationTableToLoad = 0xff;
        SNA_PC_g_ucNextRelocationTableKind = 1;
        GAM_fn_bWideLoadFixRoots(szFixGptPath);
        GAM_fn_vWideFillFix();
    }
    else
    {
#endif /* RAYMAN2_WIDE_LEVELS */
    SNA_g_ucNextRelocationTableToLoad = 0xff;
    SNA_PC_g_ucNextRelocationTableKind = 1;
    sprintf(szFixGptPath, "%s\\Fix.gpt", fn_szGetLevelsDataPath());
    SNA_fn_xReadOpenGlobalPointersFile(szFixGptPath);
    /* 0x402B78 */
    POS_g_p_stIdentityMatrix = (POS_tdstCompletePosition *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
    POS_g_p_stIdentityMatrix->ulType = POS_C_ulIdentityMatrixFlag;
    POS_g_p_stIdentityMatrix->stTranslationVectorPriv.xX = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stTranslationVectorPriv.xY = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stTranslationVectorPriv.xZ = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_0.xX = MTH_C_ONE;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_0.xY = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_0.xZ = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_1.xX = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_1.xY = MTH_C_ONE;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_1.xZ = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_2.xX = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_2.xY = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stRotationMatrixPriv.stCol_2.xZ = MTH_C_ONE;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_0.xX = MTH_C_ONE;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_0.xY = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_0.xZ = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_1.xX = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_1.xY = MTH_C_ONE;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_1.xZ = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_2.xX = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_2.xY = MTH_C_ZERO;
    POS_g_p_stIdentityMatrix->stTransformMatrixPriv.stCol_2.xZ = MTH_C_ONE;

    /* 0x402C4C */
    for (lIdx = 0; lIdx < HIE_C_lMaxMatrixInStack; lIdx++)
        HIE_g_a_hMatrixStack_backing[1 + lIdx] = (void *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();

    SNA_fn_vReadStructureFromGlobalPointersFile((int *)&HIE_g_lNbMatrixInStack, 4);
    g_hCollisionGeoObj = (ACP_tdxHandleOfObject)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
    g_hStaticCollisionGeoObj = (ACP_tdxHandleOfObject)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
    SNA_fn_vReadStructureFromGlobalPointersFile((int *)&g_st_3DOS_EntryActions, sizeof(struct tdst_EntryActions_));

    hSavedEventHistoric = IPT_g_hInputStructure.hEventHistoric;
    a_hSavedINODevice = (struct stDevice **)_alloca(sizeof(IPT_g_hInputStructure.a_hINODevice));
    aucSavedFlagsB = (unsigned char *)_alloca(sizeof(IPT_g_hInputStructure.p_ucValideAndActiveDevice));
    ucSavedKeyboardType = IPT_g_hInputStructure.ucKeyboardType;
    ucSavedOnePadActivate = IPT_g_hInputStructure.ucOnePadActivate;
    memcpy(a_hSavedINODevice, IPT_g_hInputStructure.a_hINODevice, sizeof(IPT_g_hInputStructure.a_hINODevice));
    memcpy(aucSavedFlagsB, IPT_g_hInputStructure.p_ucValideAndActiveDevice, sizeof(IPT_g_hInputStructure.p_ucValideAndActiveDevice));

    IPT_gd_hKeyAndPadDefine = (struct IPT_tdstKeyAndPadDefine_ *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
    SNA_fn_vReadStructureFromGlobalPointersFile((int *)&IPT_g_hInputStructure, sizeof(IPT_g_hInputStructure));

    IPT_g_hInputStructure.d_stEntryElementArray = (struct IPT_tdstEntryElement_ *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
    IPT_g_hInputStructure.hEventHistoric = hSavedEventHistoric;
    memcpy(IPT_g_hInputStructure.a_hINODevice, a_hSavedINODevice, sizeof(IPT_g_hInputStructure.a_hINODevice));
    memcpy(IPT_g_hInputStructure.p_ucValideAndActiveDevice, aucSavedFlagsB, sizeof(IPT_g_hInputStructure.p_ucValideAndActiveDevice));
    IPT_g_hInputStructure.ucKeyboardType = ucSavedKeyboardType;
    IPT_g_hInputStructure.ucOnePadActivate = ucSavedOnePadActivate;
    SNA_fn_vReadStructureFromGlobalPointersFile((int *)&FON_g_stGeneral, sizeof(FON_g_stGeneral));

    SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(tdstStacks, eStackNbMax, sizeof(tdstStackInfos));

    p_stA3dGENERAL = (tdstA3dGENERAL *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();      /* 0x500278 */
    p_a3_xVectors = (tdxVector3 *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();           /* 0x500294 */
    p_a4_xQuaternions = (tdxSShortQuater4 *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile(); /* 0x5002A0 */
    p_stHierarchies = (tdstHierarchy *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();      /* 0x500284 */
    p_stNTTO = (tdstNTTO *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();                  /* 0x50029C */
    p_stOnlyFrames = (tdstOnlyFrame *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();       /* 0x500290 */
    p_stChannels = (tdstChannel *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();        /* 0x50027C */
    p_stFrames = (tdstFrame *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();            /* 0x500280 */
    p_stFramesKF = (tdstFrameKF *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();           /* 0x500274 */
    p_stKeyFrames = (tdstKeyFrame *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();         /* 0x50028C */
    p_stEvents = (tdstEvent *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();               /* 0x500298 */
    p_stMorphData = (tdstMorphData *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();        /* 0x500288 */
    SNA_g_stFixInfo.p_ulFixInfo = (unsigned int *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile(); /* 0x4B72F0 */

    SNA_fn_vCloseGlobalPointersFile();
#ifdef RAYMAN2_WIDE_LEVELS
    SNA_g_ucNextRelocationTableToLoad = 0xff;
    SNA_PC_g_ucNextRelocationTableKind = 1;
    GAM_fn_bWideLoadFixRoots(szFixGptPath);
    }
#endif /* RAYMAN2_WIDE_LEVELS */

    sprintf(szFixSnaPath, "%s\\Fix.ptx", fn_szGetLevelsDataPath());
    TEX_SetNameOfBinaryFile((unsigned char *)szFixSnaPath);
    SNA_g_ucNextRelocationTableToLoad = 0xff;
    SNA_PC_g_ucNextRelocationTableKind = 3;
#ifdef RAYMAN2_WIDE_LEVELS
    /* R2_WIDE_NATIVE=3: the texture archive's table of native textures */
    if (GAM_fn_ucWideNativeMode() == 3)
        GLI_fn_vWideLoadTextureArchive();
    else
#endif /* RAYMAN2_WIDE_LEVELS */
    GLI_vEndofGeometricLoad();
    g_stEngineStructure.hLevelNameList = hSavedLevelNameList;
    SNA_g_ucNextRelocationTableToLoad = 0xff;
    SNA_PC_g_ucNextRelocationTableKind = 2;

    sprintf(szFixGptPath, "%s\\Fix.snd", fn_szGetLevelsDataPath());
#ifdef RAYMAN2_WIDE_LEVELS
    /* R2_WIDE_NATIVE=3: the natives' sound events come with the wide sound table
       (GAM_fn_bWideLoadFixRoots); the relocated image takes none */
    if (GAM_fn_ucWideNativeMode() != 3)
    {
#endif /* RAYMAN2_WIDE_LEVELS */
    SNA_fn_xReadOpenSoundTableFile(szFixGptPath);
    SNA_fn_vReadAndUpdateSoundPointers(szFixGptPath);
#ifdef RAYMAN2_WIDE_LEVELS
    }
#endif /* RAYMAN2_WIDE_LEVELS */
#ifdef RAYMAN2_DREAMCAST_LEVELS
    fn_vDCLoadFix();
#endif
    IPT_fn_vInitPadMapping();
}

/* 0x0042E010 */
void fn_vLastDesinitEngine(void)
{
    GAM_fn_vSetEngineInFixMode();
    fn_bSaveCurrentGameOptions();
    GAM_fn_vDestroyGameDeviceAndViewPorts();
    GLI_vCloseGli();
    if (SNA_fn_ucGetLoadType() == 1)
        IPT_fn_vDesinitInputWhenLoadSnapshot();
    else
        IPT_fn_vDesinitInput();
    if (SNA_fn_ucGetLoadType() == 2)
        GAM_fn_vSetEngineInFixMode();
    VIG_fn_vCloseBigFileVignette();
    SND_fn_vDesInitSound();
    fn_vLastDesinitObjectTypeStructure();   /* 0x403290 */
    if (SNA_fn_ucGetLoadType() != 1)
        fn_vLastDesinitFamilyStructure();
    fn_vLastDesinitGameMemory();            /* 0x403290 */
    FON_fn_vDesInitFonts();
}

void fn_vInitGameLoop(void)
{

    /* 0x00449e80 */
    tdeEngineMode eCallingMode = g_stEngineStructure.eEngineMode;
    GAM_fn_vSetEngineInLevelMode();

    fn_bSaveCurrentGameOptions();

    fn_vReinitEngineClock();
    HIE_fn_vInitGlobalMatrixFrameCounter(0);

    if (fn_bIsNextLevelNameValid())
    {
        fn_vSetLevelName(fn_p_szGetNextLevelName());
        fn_vFreeNextLevelName();
    }
    else
        fn_vSetLevelName(fn_p_szGetFirstLevelName());

    fn_vInitAllObjectsWhenNewGameStart();
    SAI_fn_bInitAllWhen(SAI_eInitWhenNewGameStart);   /* 0x449e80 */
    fn_vChangeEngineMode(EM_ModeEnterLevel);
    fn_vInitLevelLoop();                         /* 0x403730 */
    fn_vChangeEngineMode(eCallingMode);
    fn_vTestUnusedComport();
    TFMT_vInitTextAfficheStructure();
}

void fn_vReinitTheStaticHierarchie(HIE_tdxHandleToSuperObject hSuperObject);
void fn_vInitDeadLoop(void)
{

    /* 0x00423ab0 */
    SND_tduRefEvt uSoundEvent;

    g_stEngineStructure.stEngineTimer.ulTrameNumber = 0;
    g_stEngineStructure.bEngineFrozen = 0;
    g_stEngineStructure.cCameraMode = C_CamModeNormal;
    fn_vStartEngineClock();
    fn_vReinitTheStaticHierarchie(SECT_hFatherSector);
    CAM_fn_vActualizeAViewport(CAM_e_MainViewport);   /* 0x0040b950 */

    if (g_stEngineStructure.eEngineMode != EM_ModeEnterLevel && g_stEngineStructure.eEngineMode != EM_ModeEnterGame)
    {
        HIE_tdstSuperObject *hMaincharacter = g_stEngineStructure.g_hMainActor;

        if ( fn_ucStandardGameGetHitPoints ( M_GetMSHandle(hMaincharacter, StandardGame) ) > 0 )
        {
            SAI_fn_bInitAllWhen(SAI_eInitWhenPlayerDead);   /* 0x449e80 */
            fn_vInitAllObjectsWhenPlayerDead();
            IPT_fn_vActivateAllEntryElements();
        }
        else
        {
            fn_vReinitTheMap();
        }
        if(g_stEngineStructure.bResurection)
        {

            if(hMaincharacter)
            {
                POS_fn_vCopyMatrix
                (
                    fn_p_st3dDataGetMatrixInit(M_GetMSHandle(hMaincharacter,3dData)),
                    &g_stEngineStructure.stMainCharacterPosition
                );
            }
            if(g_stEngineStructure.h_StdCamCaracter)
            {
                POS_fn_vCopyMatrix
                (
                    fn_p_st3dDataGetMatrixInit(M_GetMSHandle(g_stEngineStructure.h_StdCamCaracter,3dData)),
                    &g_stEngineStructure.stMainCameraPosition
                );
            }
        }
        g_stEngineStructure.bResurection = FALSE;
        g_hSOCurrentMainSector = NULL;
        GLI_cGlobalFogIsOn = 0;
        GLI_vInitWaterplaneModule();
    }

    /* 0x40b040 */
    fn_vReputCharacterSuperObjectAtTheWorld(g_stEngineStructure.g_hMainActor);

    if (g_stEngineStructure.eEngineMode == EM_ModeDeadLoop && g_bBeginMapSoundEventFlag)
    {
        uSoundEvent.pstPtr = GAM_p_stGetBlockEventSlotMemory(0);
        SND_fn_lSendRequestSound(SND_C_OBJET_FANTOME, g_lSoundObjectTypeMusic, uSoundEvent, 0, NULL);
    }
}

/* 0x00403280 */
void fn_vDesInitDeadLoop(void)
{
    fn_vDestructAllFatherSonLinks();  /* 0x0040b0e0 */
    fn_vKillAllAlways();              /* 0x0040c200 */
    AGO_vInit();                      /* 0x0045ffa0 */
}

extern int iNumLoop;

/* 0x004013c0 */
void fn_vInitSoundStruct(void *SndInit);

/* 0x004013e0 */
void *fn_hGetDrawSemaphore(void);

GLD_tdhDevice fn_hGetGLDDevice(unsigned long _ulValue);

GLD_tdhViewport fn_hGetGLDViewport(unsigned long _ulValue);
void fn_vReinitTheMap(void)
{

    GLD_bSetBackgroundColorForDevice((unsigned long)fn_hGetGLDDevice(0), 0);
    SND_fn_vKillAllObjectTypeSound(g_lSoundObjectTypeAnim);
    POS_fn_vSetIdentityMatrix(&g_stEngineStructure.stMainCharacterPosition);
    POS_fn_vSetIdentityMatrix(&g_stEngineStructure.stMainCameraPosition);
    g_stEngineStructure.bResurection = FALSE;
    fn_vKillAllAlways();
    fn_vDestructAllFatherSonLinks();  /* 0x0040b0e0 */
    SAI_fn_bInitAllWhen(SAI_eInitWhenReinitTheMap);   /* 0x449e80 */
    fn_vForceReinitAllObjects();
    fn_vReinitTheStaticHierarchie(SECT_hFatherSector);
    CAM_fn_vActualizeAViewport(CAM_e_MainViewport);
    GLI_vInitWaterplaneModule();
    if (g_bBeginMapSoundEventFlag)
        GAM_fn_lSaveBlockEventSlotMemory(g_stBeginMapSoundEvent.pstPtr, 0);
    MOR_fn_vRemoveAllMorphedObjects();
    MGT_fn_vLastDesInitMagnet();
    GLI_cGlobalFogIsOn = 0;
    SPO_ReinitSuperimposedArray();
    PRF_fn_vReinitAllChrono ();
    g_hSOCurrentMainSector = NULL;
    iNumLoop = 0;
    IPT_fn_vActivateAllEntryElements();
    TFMT_vInitTextAfficheStructure();
    AGO_vInit();   /* 0x0045ffa0 */
    GLD_bClearViewportWithChoice(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDViewport, TRUE);
    fn_vStartEngineClock();
}
void fn_vReinitTheStaticHierarchie(HIE_tdxHandleToSuperObject hSuperObject)
{
	HIE_tdxHandleToSuperObject hChild;
	unsigned long i;

	HIE_fn_vSetSuperObjectDrawMask(hSuperObject,HIE_fn_lGetSuperObjectDrawMask(hSuperObject) |  ~GLI_C_lHasNoMirror );
	HIE_M_ForEachChildOf(hSuperObject,hChild,i)
	{
		fn_vReinitTheStaticHierarchie(hChild);
	}

}

void fn_vVerifySomeProgramVariables()
{

	if (  (g_a_stStructureHandleFunction[(long)(sizeof(tdstEngineObject)/sizeof(void*))].p_fn_vCopyCloneMSFunction!=(tdfn_vCopyCloneMSFunction *)0x00000001)
		||(g_a_stStructureHandleFunction[(long)(sizeof(tdstEngineObject)/sizeof(void*))].p_fn_ulSizeOfFunction!=(tdfn_ulSizeofHandleFunction *)0x00000002)
		||(g_a_stStructureHandleFunction[(long)(sizeof(tdstEngineObject)/sizeof(void*))].p_fn_vAllocFunction!=(tdfn_vAllocHandleFunction *)0x00000003)
		||(g_a_stStructureHandleFunction[(long)(sizeof(tdstEngineObject)/sizeof(void*))].p_fn_vFreeFunction!=(tdfn_vAllocHandleFunction *)0x00000004)
		||(g_a_stStructureHandleFunction[(long)(sizeof(tdstEngineObject)/sizeof(void*))].p_fn_vInitFunction!=(tdfn_vInitHandleFunction *)0x00000005)
		||(g_a_stStructureHandleFunction[(long)(sizeof(tdstEngineObject)/sizeof(void*))].p_fn_vDesinitFunction!=(tdfn_vInitHandleFunction *)0x00000006)
		)
	{
		M_GameFatalError(E_uwGameVerifySomeProgramVariableHandleFunction);
	}
}

void fn_vInitAllLinkTables(void)
{
}

void fn_vFirstInitEngine(void)
{

    /* 0x00408590 */
    char szPath[256];

    SND_tdstInitStruct SndInit;

    /* 0x423610 */
    strcpy(szPath, fn_szGetGameDataPath());
    strcat(szPath, "\\world\\levels\\fix.ptx");
    TEX_SetNameOfBinaryFile((unsigned char *)szPath);

    g_stEngineStructure.hGLDDevice = fn_hGetGLDDevice(0);
    g_stEngineStructure.hGLDViewport = fn_hGetGLDViewport(0);
    g_stEngineStructure.hDrawSem = fn_hGetDrawSemaphore();
    g_stEngineStructure.eInputMode = IM_Normal;
    g_stEngineStructure.eDisplayFixMode = DFM_DisplayAll;
	LST2_M_DynamicInitAnchor(&g_stEngineStructure.hCameraList);
    g_stEngineStructure.g_hMainActor = 0;
    g_stEngineStructure.g_hNextMainActor = NULL;
	LST2_M_DynamicInitAnchor(&g_stEngineStructure.hAlwaysActiveCharactersList);
    g_stEngineStructure.ucPreviousLevel = 0;
    g_stEngineStructure.ucExitIdToQuitPrevLevel = 0;
    g_stEngineStructure.ucLevelGlobalCounter = 0;
    MTH_fn_vInit();
    g_ucIsEdInGhostMode = 0;
    fn_vFirstInitEngineClock();
    fn_vVerifySomeProgramVariables();
    GLI_xInitGli();
    fn_vInitFrameLenght();
    GAM_fn_vCreateGameDeviceAndViewPorts();
    GLI_PC_fn_vSetOverlayDevice(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDFixViewport,
                 g_stEngineStructure.hDrawSem);
    VIG_fn_vInitVignette();
    FON_fn_vInitFonts();
    if (SNA_fn_ucGetLoadDscType() == 1)
        SNA_fn_vReadSectionFromDscFile(1);
    fn_v_InitInterpol();   /* 0x00406820 */
    if (SNA_fn_ucGetLoadType() != 1)
        fn_vInitAI(FALSE);
    SND_fn_vSetSoftDirectory(fn_szGetEngineDLLPath());
    fn_vInitSoundStruct((void*)&SndInit);
    SND_fn_iInitSound(&SndInit);
    SND_fn_vSetDopplerFactorSound(0);   /* 0x452a90 */
    SND_fn_bInitDataLoadSnd("Rayman2");
    if (SNA_fn_ucGetLoadDscType() == 1)
    {
        SNA_fn_vReadSectionFromDscFile(0xffff);
        SNA_fn_vCloseDscFile();
        SNA_g_eFileCurrentlyOpened = 0;
    }
    fn_lInitSoundForAnim();          /* 0x0040a3e0 */
    fn_vInitMicrosFunction();        /* 0x00411c20 */
    GAM_PC_fn_bDeleteSaveSlot(0);
    fn_vInitAllLinkTables();         /* 0x403290 */
    GAM_fn_vCreateListOfLevel();
    fn_vFirstInitObjectTypeStructure();
    fn_v_UnclearPreviousLoadedAnims();
    fn_vLoadFix();   /* 0x00402960 */
    fn_bLoadCurrentGameOptions();
    PLA_fn_vCreateAndInitHeaps();   /* 0x0040f110 */
    fn_vFirstTimeInitCollisionGeometricObject();   /* 0x0040dd40 */
    POS_fn_vSetIdentityMatrix(&g_stEngineStructure.stMainCharacterPosition);  /* 0x004447e0 */
    POS_fn_vSetIdentityMatrix(&g_stEngineStructure.stMainCameraPosition);  /* 0x004447e0 */
    g_stEngineStructure.bResurection = 0;
    fn_vInitWaterStreakEffect();   /* 0x403290 */
    SHW_fn_vInitShadow(g_stEngineStructure.hGLDDevice);
    HIE_fn_vCreateMatrixStack();   /* 0x0045b740 */
    GEO_fn_vInitBoundingVolumeMaterial();
    SNA_fn_vSetSaveLoadLevel();
    TFMT_vSetDefaultValuesCharacter(1.0f, 2.0f, 0.0f);   /* 0x00408590 */
}
#include "CMP/Specif/PC_Codec.h"

void fn_vInitEngineWhenInitApplication(void)
{
    /* 0x004508a0 */
    unsigned char ucCond;

    if (g_ucGameModuleId == C_ucModuleNotInitialized)
        g_ucGameModuleId = Erm_fn_ucInitErrMsg();

    fn_vComputeTempDataPath();
    GAM_fn_vReadUbiIniFileForGame();
    GAM_fn_vTreatExeParameters();

    g_stEngineStructure.eEngineMode = EM_ModeStartingProgram;

    GEO_xInitGEOError();
    IPT_fn_vFirstInitInput();
    RND_fn_vFirstInitRandom();
    CMP_fn_vFirstInit();
    SAI_fn_vFirstInit();
    TMP_fn_vFirstInit();
    FIL_fn_vFirstInit();
    VIG_fn_vFirstInit();
    fn_vFirstInitAIMemory();
    fn_vFirstInitGameMemory();
    fn_vInitAndRegisterAllScriptSections();   /* 0x403290 */
    SNA_fn_vSetSaveLoadFix();

    ucCond = SNA_fn_ucGetLoadDscType();
    if (ucCond == 1)
    {
        SNA_fn_vOpenDscFileForReading(1);
        SNA_g_eFileCurrentlyOpened = 1;
        SNA_fn_vReadSectionFromDscFile(1);
    }
    else
    {
        SNA_fn_vSetLoadType(0);
    }

    GAM_fn_vSetEngineInFixMode();
}

static unsigned char GAM_PC_g_ucFirstLevelLoadDone = 0;	/* 0x004A6AD4 */

static unsigned long GAM_PC_g_ulBeforeFirstInitLevelLoop = 1;	/* 0x0049F2B4 */

/* 0x004A727C */
extern tdstEngineObject *g_AlphabetCharacterPointer;
#include "GAM/Objinit.h"
#include "GAM/Macros.h"
#include "GAM/Initeng.h"
#include "SCT/SectExt.h"
#include "GAM/Actions/SectInfo.h"
#include "SHW/ShwConst.h"

extern ACP_tdxHandleOfMaterial     g_hShadowPolygonVisualMaterial;
extern GMT_tdxHandleToGameMaterial g_hShadowPolygonGameMaterialInit;
extern GMT_tdxHandleToGameMaterial g_hShadowPolygonGameMaterial;
extern GLI_tdstTexture             *g_p_stTextureOfTextureShadow;

extern ACP_tdxHandleOfElement      g_p_hHandleOfElementForShadow[SHW_C_xNbMaxOfShadows];
extern ACP_tdxHandleOfObject       p_hHandleOfGeometricShadowObject[SHW_C_xNbMaxOfShadows];
#include "GLI/Specif/PC_Texture.h"
void __cdecl GAM_fn_vPassProtectionCodeChecks(void);

extern ACP_tdxBool g_bInGameMenu;

void fn_vInitLevelLoop(void)
{

    char  szFileName[260];
    char  szSnaFileName[260];
    char  szSaveFirstName[260];
    char  szSaveNextName[260];
    tdstEngineTimerStructure stSaveEngineTimer;
    int   iIndex;
    unsigned long ulResetPos;
    void *hSaveDrawSem;
    GLI_tdstCamera *p_stCam;
    char  cTableId;

    SCT_fn_vInitMaterialForGoThrough();
    fn_v_ClearLoadedAnims(FALSE);
    GLI_g_bSaveFog = 0;
    GLD_bSetBackgroundColorForDevice((unsigned long)fn_hGetGLDDevice(0), 0);
    g_AlphabetCharacterPointer = 0;
    g_bInGameMenu = 0;

    if (SNA_fn_ucGetLoadDscType() == 1)
    {
        SNA_fn_vOpenDscFileForReading(2);
        SNA_g_eFileCurrentlyOpened = 2;
        SNA_fn_vReadSectionFromDscFile(1);
    }
    if (SNA_fn_ucGetLoadDscType() == 1)
    {
        SNA_fn_vReadSectionFromDscFile(1);
        SNA_fn_vReadSectionFromDscFile(0xffff);   /* 0x4037ab */
        SNA_fn_vCloseDscFile();
        SNA_g_eFileCurrentlyOpened = 0;
    }

    sprintf(szFileName, "%s\\%s\\%s.ptx",fn_szGetLevelsDataPath(), fn_p_szGetLevelName(), fn_p_szGetLevelName());   /* 0x4037c3 */
    TEX_SetNameOfBinaryFile((unsigned char *)szFileName);

    sprintf(szSnaFileName,"%s\\%s\\%s.sna",fn_szGetLevelsDataPath(), fn_p_szGetLevelName(), fn_p_szGetLevelName());   /* 0x4037f4 */

    if (SNA_fn_ucGetLoadType() == 1)
    {
        unsigned int  uIdx;

        cTableId = (char)SNA_fn_ucGetLevelID(fn_p_szGetLevelName());

        /* 0x500456 */
        GLI_xGetViewportCamera(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDViewport, &p_stCam);
        if (p_stCam == NULL)
        {
            GLI_xCreateCamera(&p_stCam, GLI_C_lPersCamWithoutDistorsion);
            GLI_xSetCameraAspectAndRatio(p_stCam, 1.5f, 0.75f);
            GLI_xSetViewportCamera(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDViewport, p_stCam);
        }

        SNA_fn_vSetSaveLoadLevel();
        SNA_g_dwNumberOfRelocationTableLoaded = 0;

        SNA_g_ucNextRelocationTableToLoad = (unsigned char)cTableId;
        SNA_PC_g_ucNextRelocationTableKind = 0;
#ifdef RAYMAN2_WIDE_LEVELS
        /* R2_WIDE_NATIVE=3: no relocated image; the natives are built from the wide one */
        if (GAM_fn_ucWideNativeMode() != 3)
#endif /* RAYMAN2_WIDE_LEVELS */
        SNA_fn_bReadAllMemoryBlocks(szSnaFileName);
#ifdef RAYMAN2_WIDE_LEVELS
        SNA_fn_bWideLoadFile(szSnaFileName, (unsigned char)(GAM_fn_ucWideNativeMode() != 3));
#endif /* RAYMAN2_WIDE_LEVELS */

        SNA_g_ucNextRelocationTableToLoad = (unsigned char)cTableId;
        SNA_PC_g_ucNextRelocationTableKind = 1;
        sprintf(szFileName, "%s\\%s\\%s.gpt",fn_szGetLevelsDataPath(), fn_p_szGetLevelName(), fn_p_szGetLevelName());
#ifdef RAYMAN2_WIDE_LEVELS
        /* R2_WIDE_NATIVE=3: the level's globals from the native objects, without the relocated read */
        if (GAM_fn_ucWideNativeMode() == 3)
        {
            GAM_fn_bWideLoadLevelRoots(szFileName);
            GAM_fn_vWideFillLevel(GAM_PC_g_ucFirstLevelLoadDone);
            GAM_PC_g_ucFirstLevelLoadDone = 1;
        }
        else
        {
#endif /* RAYMAN2_WIDE_LEVELS */
        SNA_fn_xReadOpenGlobalPointersFile(szFileName);

        SNA_g_stFixInfo.ulNbFixObject = SNA_fn_vReadPointerFromGlobalPointersFile();
        {
            /* 0x403a97 */
            for (uIdx = 0; uIdx < SNA_g_stFixInfo.ulNbFixObject; uIdx++)
            {
                struct tdstEngineObject_ *p_stObject = (struct tdstEngineObject_ *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
                SNA_g_stFixInfo.a_ulFixObject[uIdx] = (uintptr_t)p_stObject;
                if (fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame) != 0)
                {
                    int iSaveBlock488;
                    HIE_tdstSuperObject *p_stSuperObj = (HIE_tdstSuperObject *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
                    struct tdstEngineObject_ *p_stActor = M_GetEngineObject(p_stSuperObj);

                    fn_vStandardGameSetSuperObject(p_stActor->h_StandardGame, p_stSuperObj);
                    SNA_g_stFixInfo.a_ulFixObject[uIdx] = (uintptr_t)p_stActor;
                    SNA_fn_vReadStructureFromGlobalPointersFile((int *)&p_stActor->h_3dData->stGLIObjectMatrix, sizeof(POS_tdstCompletePosition));
                    p_stSuperObj->ulFlags = SNA_fn_vReadPointerFromGlobalPointersFile();
                    SNA_fn_vReadStructureFromGlobalPointersFile(&iSaveBlock488, 4);
                    p_stSuperObj->hNextBrotherDyn = (HIE_tdstSuperObject *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
                    p_stSuperObj->hPrevBrotherDyn = (HIE_tdstSuperObject *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
                    p_stSuperObj->hFatherDyn      = (HIE_tdstSuperObject *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
                    *(int *)&p_stSuperObj->fTransparenceLevel = iSaveBlock488;
                    if (GAM_PC_g_ucFirstLevelLoadDone == 0)
                        p_stActor->h_StandardGame->ucMiscFlags &= ~GAM_C_AllSecondPassDone;
                    else if (((struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(p_stSuperObj))->h_Dynam != NULL)
                        fn_vDynamInit(p_stActor, 0);
                }
            }
        }
        GAM_PC_g_ucFirstLevelLoadDone = 1;

        gp_stActualWorld = (HIE_tdxHandleToSuperObject)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        gp_stDynamicWorld = (HIE_tdstSuperObject *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        gp_stInactiveDynamicWorld = (HIE_tdstSuperObject *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        {
            uintptr_t v = SNA_fn_vReadPointerFromGlobalPointersFile();
            SECT_hFatherSector = (HIE_tdstSuperObject *)v;               /* 0x403B89 */
            g_hLoadedSuperObjectRoot = (HIE_tdxHandleToSuperObject)v;
        }
        gs_hFirstSubMapPosition = (GAM_PC_tdstMapLinkPos *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        SNA_fn_vReadStructureFromGlobalPointersFile((void *)&g_stAlways, sizeof(g_stAlways));   /* 0x004a6b18 */
        g_stAlways.ALW_h_LstAlwaysModel.hFirstElementDyn = (ALW_tdxHandleToModelList)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();  /* 0x004a6b1c */
        g_stAlways.ALW_h_LstAlwaysModel.hLastElementDyn = (ALW_tdxHandleToModelList)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();   /* 0x004a6b20 */

        {
            uintptr_t v = SNA_fn_vReadPointerFromGlobalPointersFile();
            if (SNA_g_stFixInfo.p_ulFixInfo != (unsigned int *)0)
            {
                *SNA_g_stFixInfo.p_ulFixInfo = (unsigned int)v;
                if (v != 0)
                    *(unsigned int **)(v + 4) = SNA_g_stFixInfo.p_ulFixInfo;
            }
        }
        {
            ALW_tdxHandleToModelList prev = NULL;
            ALW_tdxHandleToModelList hModel;
            for (hModel = g_stAlways.ALW_h_LstAlwaysModel.hLastElementDyn; hModel != NULL;
                 hModel = hModel->hPrevBrotherDyn)
            {
                hModel->hNextBrotherDyn = prev;
                hModel->hFatherDyn = &g_stAlways.ALW_h_LstAlwaysModel;   /* 0x004a6b1c */
                prev = hModel;
            }
        }
        {
            uintptr_t v = SNA_fn_vReadPointerFromGlobalPointersFile();
            if (SNA_g_stFixInfo.lFixInfoAnchor1 != 0 && v != 0)
                *(int *)(v + 4) = SNA_g_stFixInfo.lFixInfoAnchor1;
        }
        {
            uintptr_t v = SNA_fn_vReadPointerFromGlobalPointersFile();
            if (SNA_g_stFixInfo.lFixInfoAnchor2 != 0 && v != 0)
                *(int *)(v + 4) = SNA_g_stFixInfo.lFixInfoAnchor2;
        }
        {
            uintptr_t v = SNA_fn_vReadPointerFromGlobalPointersFile();
            if (SNA_g_stFixInfo.lFixInfoAnchor3 != 0 && v != 0)
                *(int *)(v + 4) = SNA_g_stFixInfo.lFixInfoAnchor3;
        }

        SNA_fn_vReadStructureFromGlobalPointersFile((void *)&g_stObjectTypes, sizeof(tdstObjectType));

        {
            tdhHandleToObjectTypeElement prev = NULL;
            tdhHandleToObjectTypeElement hElement;
            for (hElement = g_stObjectTypes.hFamilyType.hLastElementDyn; hElement != NULL;
                 hElement = hElement->hPrevBrotherDyn)
            {
                hElement->hNextBrotherDyn = prev;
                hElement->hFatherDyn = &g_stObjectTypes.hFamilyType;
                prev = hElement;
            }
        }
        {
            tdhHandleToObjectTypeElement prev = NULL;
            tdhHandleToObjectTypeElement hElement;
            for (hElement = g_stObjectTypes.hModelType.hLastElementDyn; hElement != NULL;
                 hElement = hElement->hPrevBrotherDyn)
            {
                hElement->hNextBrotherDyn = prev;
                hElement->hFatherDyn = &g_stObjectTypes.hModelType;
                prev = hElement;
            }
        }
        {
            tdhHandleToObjectTypeElement prev = NULL;
            tdhHandleToObjectTypeElement hElement;
            for (hElement = g_stObjectTypes.hPersonalType.hLastElementDyn; hElement != NULL;
                 hElement = hElement->hPrevBrotherDyn)
            {
                hElement->hNextBrotherDyn = prev;
                hElement->hFatherDyn = &g_stObjectTypes.hPersonalType;
                prev = hElement;
            }
        }

        {
            unsigned char ucSaveMode;
            FIL_tdxHandleToFileNameList hSaveLevelNameList;
            unsigned char ucSaveFa4;
            unsigned char ucSaveFa5;
            MTH_tdxReal xSaveNear;

            hSaveLevelNameList = g_stEngineStructure.hLevelNameList;
            ucSaveMode = g_stEngineStructure.eEngineMode;
            strcpy(szSaveFirstName, g_stEngineStructure.szFirstLevelName);
            strcpy(szSaveNextName,  g_stEngineStructure.szNextLevelName);
            hSaveDrawSem = g_stEngineStructure.hDrawSem;
            ucSaveFa4  = g_stEngineStructure.ucPreviousLevel;
            ucSaveFa5  = g_stEngineStructure.ucExitIdToQuitPrevLevel;
            xSaveNear = ((GLI_tdstSpecificAttributesFor3D *)g_stEngineStructure.stFixViewportAttr.p_vSpecificToXD)->xNear;
            memcpy(&stSaveEngineTimer, &g_stEngineStructure.stEngineTimer, sizeof(g_stEngineStructure.stEngineTimer));

            SNA_fn_vReadStructureFromGlobalPointersFile((void *)&g_stEngineStructure, sizeof(g_stEngineStructure));

            g_stEngineStructure.stFixAttributes3D.p_stCam = g_stEngineStructure.p_stFixCamera;
            g_stEngineStructure.stFixAttributes3D.xNear = xSaveNear;
            g_stEngineStructure.stFixViewportAttr.p_vSpecificToXD = &g_stEngineStructure.stFixAttributes3D;
            strcpy(g_stEngineStructure.szFirstLevelName, szSaveFirstName);
            strcpy(g_stEngineStructure.szNextLevelName, szSaveNextName);
            g_stEngineStructure.ucPreviousLevel = ucSaveFa4;
            g_stEngineStructure.ucExitIdToQuitPrevLevel = ucSaveFa5;
            g_stEngineStructure.hDrawSem = hSaveDrawSem;
            memcpy(&g_stEngineStructure.stEngineTimer, &stSaveEngineTimer, sizeof(g_stEngineStructure.stEngineTimer));
            g_stEngineStructure.hLevelNameList = hSaveLevelNameList;
            g_stEngineStructure.eEngineMode = ucSaveMode;
        }

        {
            tdstFamily *prev = NULL;
            tdstFamily *p_stFamily;
            for (p_stFamily = g_stEngineStructure.hFamilyList.hLastElementDyn; p_stFamily != NULL;
                 p_stFamily = p_stFamily->hPrevBrotherDyn)
            {
                p_stFamily->hNextBrotherDyn = prev;
                p_stFamily->hFatherDyn = &g_stEngineStructure.hFamilyList;
                prev = p_stFamily;
            }
        }

        gp_stLight = (struct GLI_tdstLight_ *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        g_stEngineStructure.g_hMainActor = (struct HIE_tdstSuperObject_ *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        g_stEngineStructure.g_hNextMainActor = NULL;
        g_hCharacterLauchingSoundEvents = (HIE_tdstSuperObject *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        g_hShadowPolygonVisualMaterial = (ACP_tdxHandleOfMaterial)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        g_hShadowPolygonGameMaterialInit = (GMT_tdxHandleToGameMaterial)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        g_hShadowPolygonGameMaterial = (GMT_tdxHandleToGameMaterial)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        g_p_stTextureOfTextureShadow = (GLI_tdstTexture *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        COL_g_d_lTaggedFacesTable = (long *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        {
            unsigned int   *p_ulDst = (unsigned int *)p_hHandleOfGeometricShadowObject;
            unsigned short *p_uwDst = (unsigned short *)g_p_hHandleOfElementForShadow;
            do
            {
                *p_uwDst = (unsigned short)SNA_fn_vReadPointerFromGlobalPointersFile();
                *p_ulDst = SNA_fn_vReadPointerFromGlobalPointersFile();
                p_uwDst++;
                p_ulDst++;
            } while (p_uwDst < (unsigned short *)&g_p_hHandleOfElementForShadow[SHW_C_xNbMaxOfShadows]);
        }
        SNA_fn_vReadPointerFromGlobalPointersFile();

        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(tdstStacks, eStackNbMax, sizeof(tdstStackInfos));
        ulResetPos = tdstStacks[eStackA3dGENERAL].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stA3dGENERAL[ulResetPos],
                          (int)(tdstStacks[eStackA3dGENERAL].ulStackPos - ulResetPos), sizeof(tdstA3dGENERAL));
        ulResetPos = tdstStacks[eStackVertexes].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_a3_xVectors[ulResetPos],
                          (int)(tdstStacks[eStackVertexes].ulStackPos - ulResetPos), sizeof(tdxVector3));
        ulResetPos = tdstStacks[eStackQuaternions].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_a4_xQuaternions[ulResetPos],
                          (int)(tdstStacks[eStackQuaternions].ulStackPos - ulResetPos), sizeof(tdxSShortQuater4));
        ulResetPos = tdstStacks[eStackHierarchies].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stHierarchies[ulResetPos],
                          (int)(tdstStacks[eStackHierarchies].ulStackPos - ulResetPos), sizeof(tdstHierarchy));
        ulResetPos = tdstStacks[eStackNTTO].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stNTTO[ulResetPos],
                          (int)(tdstStacks[eStackNTTO].ulStackPos - ulResetPos), sizeof(tdstNTTO));
        ulResetPos = tdstStacks[eStackOnlyFrames].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stOnlyFrames[ulResetPos],
                          (int)(tdstStacks[eStackOnlyFrames].ulStackPos - ulResetPos), sizeof(tdstOnlyFrame));
        ulResetPos = tdstStacks[eStackChannels].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stChannels[ulResetPos],
                          (int)(tdstStacks[eStackChannels].ulStackPos - ulResetPos), sizeof(tdstChannel));
        ulResetPos = tdstStacks[eStackFrames].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stFrames[ulResetPos],
                          (int)(tdstStacks[eStackFrames].ulStackPos - ulResetPos), sizeof(tdstFrame));
        ulResetPos = tdstStacks[eStackFramesKF].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stFramesKF[ulResetPos],
                          (int)(tdstStacks[eStackFramesKF].ulStackPos - ulResetPos), sizeof(tdstFrameKF));
        ulResetPos = tdstStacks[eStackKeyFrames].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stKeyFrames[ulResetPos],
                          (int)(tdstStacks[eStackKeyFrames].ulStackPos - ulResetPos), sizeof(tdstKeyFrame));
        ulResetPos = tdstStacks[eStackEvents].ulResetPos;
        SNA_fn_vReadArrayFromGlobalPointersFile((int *)&p_stEvents[ulResetPos],
                          (int)(tdstStacks[eStackEvents].ulStackPos - ulResetPos), sizeof(tdstEvent));
        ulResetPos = tdstStacks[eStackMorphData].ulResetPos;
        SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(&p_stMorphData[ulResetPos],
                          (int)(tdstStacks[eStackMorphData].ulStackPos - ulResetPos), sizeof(tdstMorphData));

        g_AlphabetCharacterPointer = (void *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        GLI_g_hMenuBackgroundObject = (struct GEO_tdstGeometricObject_ *)(uintptr_t)SNA_fn_vReadPointerFromGlobalPointersFile();
        GLI_gp_stMenuBackgroundElement = GLI_g_hMenuBackgroundObject->d_stListOfElements[0];
        g_bBeginMapSoundEventFlag = (ACP_tdxBool)SNA_fn_vReadPointerFromGlobalPointersFile();
        g_stBeginMapSoundEvent.Id = (tdxId)SNA_fn_vReadPointerFromGlobalPointersFile();
        g_stBeginMapSoundEvent.pstPtr = (SND_tdstBlockEvent *)SND_fn_pGetBinEvent(g_stBeginMapSoundEvent.Id);
        SNA_fn_vCloseGlobalPointersFile();
#ifdef RAYMAN2_WIDE_LEVELS
        SNA_g_ucNextRelocationTableToLoad = (unsigned char)cTableId;
        SNA_PC_g_ucNextRelocationTableKind = 1;
        GAM_fn_bWideLoadLevelRoots(szFileName);
        }
        GAM_fn_vWideReport(fn_p_szGetLevelName());
#endif /* RAYMAN2_WIDE_LEVELS */
        LST2_M_DynamicInitAnchor(&g_stEngineStructure.hCameraList);

        SNA_g_ucNextRelocationTableToLoad = (unsigned char)cTableId;
        SNA_PC_g_ucNextRelocationTableKind = 3;
        GAM_fn_vActualizeAllGameViewportSize();
#ifdef RAYMAN2_WIDE_LEVELS
        /* R2_WIDE_NATIVE=3: the texture archive's table of native textures */
        if (GAM_fn_ucWideNativeMode() == 3)
            GLI_fn_vWideLoadTextureArchive();
        else
#endif /* RAYMAN2_WIDE_LEVELS */
        GLI_vEndofGeometricLoad();
        VIG_fn_vAddToProgressBar(1);

        SNA_g_ucNextRelocationTableToLoad = (unsigned char)cTableId;
        SNA_PC_g_ucNextRelocationTableKind = 2;
        sprintf(szFileName, "%s\\%s\\%s.snd",fn_szGetLevelsDataPath(), fn_p_szGetLevelName(), fn_p_szGetLevelName());
#ifdef RAYMAN2_WIDE_LEVELS
        /* R2_WIDE_NATIVE=3: the natives' sound events come with the wide sound table
           (GAM_fn_bWideLoadLevelRoots); the relocated image takes none */
        if (GAM_fn_ucWideNativeMode() != 3)
        {
#endif /* RAYMAN2_WIDE_LEVELS */
        SNA_fn_xReadOpenSoundTableFile(szFileName);
        SNA_fn_vReadAndUpdateSoundPointers(szFileName);
#ifdef RAYMAN2_WIDE_LEVELS
        }
#endif /* RAYMAN2_WIDE_LEVELS */
#ifdef RAYMAN2_WIDE_LEVELS
        GAM_fn_vWideCheckSoundEvents();
        GAM_fn_vWideSwapLevel(fn_p_szGetLevelName());
#endif /* RAYMAN2_WIDE_LEVELS */

#ifdef RAYMAN2_DREAMCAST_LEVELS
        fn_vDCLoadLevel();
#endif

        SNA_fn_vSetLoadType(4);
        GAM_fn_vPassProtectionCodeChecks();
        fn_vInitAllObjectsWhenMapJustLoaded();   /* 0x4062f0 */
        VIG_fn_vAddToProgressBar(1);
        CAM_fn_vInitCameras();                        /* 0x40b8d0 */

        fn_vInitDeadLoop();                       /* 0x403150 */

        if ( g_stEngineStructure.eEngineMode==EM_ModeEnterLevel )
        {
            char cDoInit = 0;
            if( fn_bLoadLevelSaveGameAfterLoadLevel() )
            {
                SAI_fn_bInitAllWhen(SAI_eInitWhenLevelGameSavedLoaded);
                cDoInit = 1;
            }
            if( fn_bLoadPlayerSaveGameAfterLoadLevel() )
            {
                SAI_fn_bInitAllWhen(SAI_eInitWhenPlayerGameSavedLoaded);
                cDoInit = 1;
            }

            if( cDoInit )
                fn_vInitAllObjectsWhenSavedGameJustLoaded();
        }
        SNA_fn_vSetLoadType(1);
    }

    if (g_stEngineStructure.eEngineMode == EM_ModeEnterLevel || g_stEngineStructure.eEngineMode == EM_ModeEnterGame)
    {
        if (g_bBeginMapSoundEventFlag)
        {
            GAM_fn_lSaveBlockEventSlotMemory(g_stBeginMapSoundEvent.pstPtr, 0);
            SND_fn_lSendRequestSound(SND_C_OBJET_FANTOME, g_lSoundObjectTypeMusic, g_stBeginMapSoundEvent, 0, NULL);
        }
    }

    InitArrayOfDynamicFunction(g_a_pfnDynamicFunction);
    IPT_fn_vResetInputEntry();      /* 0x42e090 */
    PLA_fn_vInitHeaps();
    GAM_PC_g_ulBeforeFirstInitLevelLoop = 0;
    VIG_fn_vAddToProgressBar(1);
    VIG_fn_vRefreshActualVignette();
    VIG_fn_vFreeVignette(&VIG_g_stActualVignette);
    GLI_cGlobalFogIsOn = 0;
    GLI_vInitWaterplaneModule();
    IPT_fn_vActivateAllEntryElements();
    IPT_fn_vSetPadMenuLevel((unsigned char)(_stricmp(fn_p_szGetLevelName(), "Menu") == 0));
    IPT_fn_vReadInput();
    IPT_fn_vReadInput();
    g_hSOCurrentMainSector = NULL;
    g_hSOPreviousMainSector = NULL;
    AGO_vInit();
    GAM_fn_vLanguageOnceAfterLoad();
    GAM_fn_vAdvancedSettingsAfterLoad();
    GAM_fn_vRumbleAfterLoad();
#ifdef RAYMAN2_MODERN
    GLM_fn_vLevelLoaded();
#endif /* RAYMAN2_MODERN */

    szSaveFirstName[0] = '\0';
    GAM_fn_vReadStringInUbiIniFile("RAYMAN2", "Language",sizeof(szSaveFirstName), szSaveFirstName);
    for (iIndex = 0, g_stEngineStructure.ucCurrentLanguage = 0; iIndex < g_stEngineStructure.ucNbLanguages; iIndex++)
    {
        if (_stricmp(szSaveFirstName, ((tdstLanguageStructure *)g_stEngineStructure.p_stLanguageTable)[iIndex].szLanguageCode) == 0)
        {
            g_stEngineStructure.ucCurrentLanguage = (unsigned char)iIndex;
            break;
        }
    }
    GLD_PC_fn_vRestartFrameTimer();
}

/* 0x00443EF0 */
void  fn_vLastDeinitMorphTaskList();

void fn_vDesInitLevelLoop(void)
{
    /* FIX(BUGS.md#48) */
    GAM_fn_vAdvancedSettingsBeforeUnload();

    /* 0x0040bb50 */
    SND_fn_vKillAllObjectSound();
    SND_fn_vSetDopplerFactorSound(0);    /* 0x452a90 */
    fn_vDesInitDeadLoop();           /* 0x00403280 */
    fn_vStopEngineClock();           /* 0x00409dc0 */
    SPO_ReinitSuperimposedArray();
    fn_vKillAllAlwaysModel();
    fn_vLastDesinitAlwaysStructure();
    MGT_fn_vLastDesInitMagnet();
    fn_vDesinitFamilyStructureForPriority(1);
    fn_vDestroyAllHierarchy(gp_stActualWorld);
    fn_vLastDeinitMorphTaskList();
    g_hLoadedSuperObjectRoot = NULL;
    fn_vRemoveAllMicros();
    fn_vFreeLevelAllowedMemory();
	LST2_M_DynamicInitAnchor(&g_stEngineStructure.hCameraList);
    g_stEngineStructure.g_hMainActor = NULL;
    g_stEngineStructure.g_hNextMainActor = NULL;
	LST2_M_DynamicInitAnchor(&g_stEngineStructure.hAlwaysActiveCharactersList);
    fn_vReputGameViewportCamera();
}

/* 0x00404540 */
void fn_vDesinitEngineWhenLeaveApplication(void)
{
    Mmg_fn_vStopMmgModule();
}

#include "AI/AI_Struc.h"
#include "AI/DsgMem.h"

/*
 ----------------------------------------------------------------------------------------
  Description   : Copy protection removed, level-load part. A protection actor whose DsgVar 0
                  is 2 is a code check: the original's tamper pass (GAM_PC_fn_vProtectFlaggedObjects)
                  runs the x86 code held in its DsgVars and stores the result in DsgVar 4; its
                  script compares it with DsgVar 2 and only on equality enables level content
                  (for example the planks of Learn_40), else it punishes. The game data requires
                  the check to pass: DsgVar 4 gets DsgVar 2, the result of an untampered
                  original, and the actor loses its protection bit so it thinks
                  (fn_vMakeCharacterReact). Other protection actors are left as they are.
                  Called on every level load, as the original's tamper pass; an object of
                  the fix was handled at the first load already (its bit is cleared).
 ----------------------------------------------------------------------------------------
 */
static void fn_vPassProtectionCodeCheck(struct tdstEngineObject_ *p_stObj)
{
    MS_tdxHandleToStandardGame hStdGame = p_stObj->h_StandardGame;
    MS_tdxHandleToBrain        hBrain;
    AI_tdstMind               *p_stMind;

    if (hStdGame == NULL || (hStdGame->ulCustomBits & GAM_C_CustBitProtection) == 0)
        return;
    hBrain = (MS_tdxHandleToBrain)p_stObj->h_Brain;
    if (hBrain == NULL || (p_stMind = hBrain->p_stMind) == NULL || M_GetDsgMemBufferInit(p_stMind) == NULL
        || M_GetNbDsgVar(p_stMind) <= 4
        || M_GetDsgVarType(p_stMind, 0) != eDsgVarType_Integer
        || M_GetDsgVarType(p_stMind, 2) != eDsgVarType_Integer
        || M_GetDsgVarType(p_stMind, 4) != eDsgVarType_Integer
        || *(long *)M_GetDsgVarAddrInit(p_stMind, 0) != 2)
        return;
    *(long *)M_GetDsgVarAddrInit(p_stMind, 4) = *(long *)M_GetDsgVarAddrInit(p_stMind, 2);
    /* both copies: objects of the fix get their bits back from the saved ones at map load */
    hStdGame->ulCustomBits &= ~GAM_C_CustBitProtection;
    hStdGame->ulSaveCustomBits &= ~GAM_C_CustBitProtection;
}

void __cdecl GAM_fn_vPassProtectionCodeChecks(void)
{
    ALW_tdxHandleToModelList hModel;
    HIE_tdstSuperObject     *p_stChild;

    hModel = LST2_M_DynamicGetFirstElement(&g_stAlways.ALW_h_LstAlwaysModel);
    while (hModel != NULL)
    {
        fn_vPassProtectionCodeCheck(hModel->p_stAlwaysObject);
        hModel = LST2_M_DynamicGetNextElement(hModel);
    }
    p_stChild = gp_stDynamicWorld->hFirstElementDyn;
    while (p_stChild != NULL)
    {
        fn_vPassProtectionCodeCheck((struct tdstEngineObject_ *)p_stChild->hLinkedObject.p_Void);
        p_stChild = p_stChild->hNextBrotherDyn;
    }
}

#include <stddef.h>
#ifdef ACP_PC_RETAIL_LAYOUT
#define GAM_M_AssertEngineOffset(field, off) \
    typedef char GAM_ct_assert_eng_##field[(offsetof(tdstEngineStructure, field) == (off)) ? 1 : -1]
GAM_M_AssertEngineOffset(eEngineMode,        0x000);
GAM_M_AssertEngineOffset(eInputMode,         0x05b);
GAM_M_AssertEngineOffset(eDisplayFixMode,    0x05c);
GAM_M_AssertEngineOffset(ulDisplayMode,      0x060);
GAM_M_AssertEngineOffset(stEngineTimer,      0x064);
GAM_M_AssertEngineOffset(hGLDDevice,         0x0d4);
GAM_M_AssertEngineOffset(hGLDViewport,       0x0d6);
GAM_M_AssertEngineOffset(stViewportAttr,     0x0d8);
GAM_M_AssertEngineOffset(hGLDFixViewport,    0x150);
GAM_M_AssertEngineOffset(stFixViewportAttr,  0x154);
GAM_M_AssertEngineOffset(stFixAttributes3D,  0x1c4);
GAM_M_AssertEngineOffset(p_stFixCamera,      0x1cc);
GAM_M_AssertEngineOffset(lSubMapNumber,      0x2bc);
GAM_M_AssertEngineOffset(bEngineIsInPaused,  0x2c0);
GAM_M_AssertEngineOffset(a_szLevelName,      0x2c2);
GAM_M_AssertEngineOffset(ucNumberOfLevels,   0xc22);
GAM_M_AssertEngineOffset(ucCurrentLanguage,  0xc28);
GAM_M_AssertEngineOffset(cCameraMode,        0xc2c);
typedef char GAM_ct_assert_eng_sizeof[(sizeof(tdstEngineStructure) == 0xc30) ? 1 : -1];
typedef char GAM_ct_assert_timer_delta[(offsetof(tdstEngineTimerStructure, ulDeltaTimerCount) == 0x0c) ? 1 : -1];
typedef char GAM_ct_assert_timer_useful[(offsetof(tdstEngineTimerStructure, ulUsefulDeltaTime) == 0x50) ? 1 : -1];
typedef char GAM_ct_assert_timer_tick[(offsetof(tdstEngineTimerStructure, ulTickPerMS) == 0x6c) ? 1 : -1];
typedef char GAM_ct_assert_timer_sizeof[(sizeof(tdstEngineTimerStructure) == 0x70) ? 1 : -1];
#undef GAM_M_AssertEngineOffset
#endif
