#include "cpa_std.h"
#include <stdio.h>
#include <string.h>

#include "GAM.h"
#include "GAM/ErrGame.h"
#include "GAM/Specif/PC_GameITF.h"
#include "GAM/ZeMem.h"
#include "MMG/Specif/PC_DscFile.h"
#include "GAM/STRUCTUR/MemGame.h"
#include "acp_opfi.h"
#include "GLI/Specif/PC_Globals.h"
#include "VIG/Specif/PC_Vignette.h"
#include "GAM/Specif/PC_Session.h"
#include "AI.h"
#include "SAI/Sai_main.h"
#include "ERM/CpaError.h"
#include "GEO/MMGGEO.h"
#include "MMG/Specif/PC_SNAReloc.h"
#include "MMG/Specif/PC_SnaFile.h"
#include "MMG/Specif/PC_SNA.h"
#include "FIL/Specif/PC_Ini.h"
#include "FIL/FIL_Pub.h"
#include "FIL/Specif/PC_File.h"
#include "IPT/IPT.h"
#include "IPT/Specif/PC_Main.h"
#include "IPT/Specif/PC_Anal.h"
#define D_RND_Input_StructureDefine
#include "RND/RND_Str.h"
#include "RND/ErrRND.h"
#include "RND/MemRND.h"
#include "MMG/CpaMmg.h"
#undef D_RND_Input_StructureDefine
#include "TMP/ErmTmp.h"
#include "GAM/GAM_userdir.h"

#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"

#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI.h"

/* 0x4B7464 */
unsigned char g_ucMemDescSnapshot = 0;
unsigned long SNA_g_eFileCurrentlyOpened = 0;

SNA_PC_tdstStream g_stDscFile;       /* 0x005116C0 */
unsigned char g_ucMemorySnapshot;    /* 0x005116EC */

#include "GEO/GeoMem.h"
#include "IPT/IPT_Main.h"
#include "RND/RND_Main.h"

/* 0x00501420 */
static char GAM_PC_szDirTail[16];
#include "SND/sndtype.h"
#include "SND/sndfile.h"

/* 0x004A22A4 */
unsigned char GAM_PC_g_ucLevelMemInitPasses = 2;

#include "GLI/Memory.h"
#include "FON/FonPub.h"

#include "GLI/Init_Gli.h"

void __cdecl SNA_fn_vReadLevelDescLevelSoundBanks(void);

#include "GAM/GamOpt.h"
#include "GLD/GLD_Pu1.h"
#include "GLI/Texture.h"

#include "INO/INO.h"

#include "SND/sound3D.h"
#include "SND/Specif/PC_Snderr.h"

#include "SND/SND.h"
#include "SND/sndres.h"
#include "SND/sndevent.h"
#include "SND/sndldbin.h"

#include "GAM/Specif/PC_WinMain.h"

#include "GAM/ObjType.h"

#include "GAM/PlayAnim/Interpol/a3x_mem.h"

/* 0x0044f4d0 */
void __cdecl SNA_fn_vSetLoadType(unsigned char ucValue)
{
    g_ucMemorySnapshot = ucValue;
}

/* 0x005116ec */
unsigned char SNA_fn_ucGetLoadType(void)
{
    return g_ucMemorySnapshot;
}

/* 0x0044f4f0 */
unsigned char __cdecl SNA_fn_ucGetLoadDscType(void)
{
    return g_ucMemDescSnapshot;
}

/* 0x0044f500 */
void __cdecl SNA_fn_vSetLoadDscType(unsigned char ucValue)
{
    g_ucMemDescSnapshot = ucValue;
}

/* 0x0044f510 */
void __cdecl SNA_fn_vCloseDscFile(void)
{
    if (g_stDscFile.hFile != SNA_PC_C_hInvalidFile)
        SNA_fn_bFClose(&g_stDscFile);
}
void __cdecl SNA_fn_vOpenDscFile(int lMode, const char *szOpenMode)
{
    /* 0x00404da0 */
    char szPath[256];
    char szOrig[256];
    char cMode;

    if (g_stDscFile.hFile != SNA_PC_C_hInvalidFile)
    {
        SNA_fn_vCloseDscFile();
    }
    switch (lMode)
    {
    case 0:
        break;
    case 1:
        strcpy(szPath, fn_szGetGameDataPath());
        strcat(szPath, "\\");
        strcat(szPath, "Game.dsb");
        break;
    case 2:
        strcpy(szPath, fn_szGetLevelsDataPath());
        strcat(szPath, "\\");
        strcat(szPath, fn_p_szGetLevelName());
        strcat(szPath, "\\");
        strcat(szPath, fn_p_szGetLevelName());
        strcat(szPath, ".");
        strcat(szPath, "d");
        strcat(szPath, "s");
        strcat(szPath, "b");
        break;
    default:
        return;
    }

    cMode = (szOpenMode[0] == 'w') ? 1 : 2;
    if (SNA_fn_bFOpen(szPath, cMode, 2, &g_stDscFile) == 0)
    {
        strcpy(szOrig, szPath);
        sprintf(szPath, "%c\\\\%s", g_cCDROM, szOrig);   /* 0x004A06D8 */
        while (SNA_fn_bFOpen(szPath, cMode, 2, &g_stDscFile) == 0)
        {
            if (Erm_fn_iMessageBox("Please insert the CD",
                                   "Please insert the CD", MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL) == 2)
            {
                GLI_FatalExitOrSleep();
            }
        }
        strcpy(szPath, szOrig);
    }
}

/* 0x0044f870 */
void SNA_fn_vOpenDscFileForReading(unsigned long ulArg)
{
    /* 0x0044f530 */
    SNA_fn_vOpenDscFile((int)ulArg, "rb");
    g_stDscFile.ulValid =
        (unsigned long)SNA_fn_bReadFile(g_stDscFile.hFile,
                                          &g_stDscFile.uKey.ulState,
                                          4, &ulArg);
}

/* 0x0044f8b0 */
void __cdecl SNA_fn_vReadLongFromFile(unsigned int *_p_uDst)
{
    SNA_fn_ulFRead(_p_uDst, 4, 1, &g_stDscFile);
}

/* 0x0044f8d0 */
unsigned int __cdecl SNA_fn_lReadLongFromFile(void)
{
    unsigned int uC;
    SNA_fn_ulFRead(&uC, 4, 1, &g_stDscFile);
    return uC;
}

/* 0x0044f8f0 */
void __cdecl SNA_fn_vReadStringFromFile(void *_p_vBuffer)
{
    unsigned int uwLength;

    SNA_fn_ulFRead(&uwLength, 2, 1, &g_stDscFile);
    SNA_fn_ulFRead(_p_vBuffer, 1, uwLength & 0xffffu, &g_stDscFile);
}

/* 0x0044f930 */
void __cdecl SNA_fn_vReadBlockFromFile(void *_p_vBuffer, size_t _ulBytes)
{
    SNA_fn_ulFRead(_p_vBuffer, 1, _ulBytes, &g_stDscFile);
}

/* 0x0044f950 */
unsigned long __cdecl SNA_fn_ulTellWitchSectionInDscFile(void)
{
    unsigned int ulWord;
    if (g_stDscFile.hFile == SNA_PC_C_hInvalidFile)
        return 0xffffffff;
    if (g_stDscFile.ulValid == 0)
        return 0xffff;
    if (SNA_fn_ulFRead(&ulWord, 4, 1, &g_stDscFile) < 1)
        return 0xffff;
    return ulWord;
}

/* 0x0044f9a0 */
void __cdecl SNA_fn_vReadLevelNameFromFile(void)
{
    unsigned char ucFirstWord[4];
    unsigned int  ulTag;
    char          szName[52];
    unsigned int  ulIndex;

    SNA_fn_vReadLongFromFile((unsigned int *)ucFirstWord);
    g_stEngineStructure.ucNumberOfLevels = 0;
    g_stEngineStructure.ucCurrentLevel = ucFirstWord[0];
    SNA_fn_vReadLongFromFile(&ulTag);
    while (ulTag != 0xffff)
    {
        if (ulTag == 0x1f)
        {
            SNA_fn_vReadStringFromFile(szName);
            if (g_cIsLevelOk == 0 &&
                (g_stEngineStructure.ucNumberOfLevels == g_stEngineStructure.ucCurrentLevel ||
                 g_stEngineStructure.ucNumberOfLevels == 0))
            {
                fn_vSetFirstLevelName(szName);
            }
            ulIndex = g_stEngineStructure.ucNumberOfLevels;
            g_stEngineStructure.ucNumberOfLevels = (unsigned char)(g_stEngineStructure.ucNumberOfLevels + 1);
            strcpy(g_stEngineStructure.a_szLevelName[ulIndex], szName);
        }
        SNA_fn_vReadLongFromFile(&ulTag);
    }
}
void __cdecl SNA_fn_vReadRandomDescFromFile(void)
{
    unsigned int ulTag;
    unsigned int ulSize;

    SNA_fn_vReadLongFromFile(&ulSize);
    RND_g_stRandomStructure.ulSizeOfTable = ulSize;

    Mmg_M_InitSpecificBlock(RND,E_ucRNDMemoryBlock, ulSize*sizeof(unsigned long)+4, C_ulDefaultMaxNbStaticMalloc, C_NoAlignement, C_BlockWithFreeFlag);
    Mmg_M_SetModeAlloc4Ch(RND,E_ucRNDMemoryBlock,C_ucMmgDefaultChannel);
    RND_g_stRandomStructure.p_ulTable = Mmg_fn_p_vAlloc4Ch(RND_g_stRandomStructure.ulSizeOfTable*sizeof(unsigned long),C_ucMmgDefaultChannel);

    SNA_fn_vReadLongFromFile(&ulTag);
    while (ulTag != 0xffff)
    {
        switch (ulTag)
        {
        case 0x21:
            RND_fn_vComputeRandomTable();
            RND_fn_vRemapRandomTable();
            break;
        case 0x22:
        {
#ifdef ACP_PC_RETAIL_LAYOUT
            SNA_fn_vReadBlockFromFile(RND_g_stRandomStructure.p_ulTable, RND_g_stRandomStructure.ulSizeOfTable * sizeof(unsigned long));
#else
            unsigned long ulIndex;
            for (ulIndex = 0; ulIndex < RND_g_stRandomStructure.ulSizeOfTable; ulIndex++)
            {
                SNA_fn_vReadLongFromFile(&ulSize);
                RND_g_stRandomStructure.p_ulTable[ulIndex] = ulSize;
            }
#endif
            RND_fn_vRemapRandomTable();
            break;
        }
        }
        SNA_fn_vReadLongFromFile(&ulTag);
    }
}

/* 0x0044fb60 */
void __cdecl SNA_fn_vReadDirectoriesDescFromFile(void)
{
    unsigned int ulTag;
    char         szName[52];
    char         szPath0[256];
    char         szPath1[256];
    char         szPath2[256];

    SNA_fn_vReadLongFromFile(&ulTag);
    while (ulTag != 0xffff)
    {
        switch (ulTag)
        {
        case 0x29:
            SNA_fn_vReadStringFromFile(szName);
            fn_vSetEngineDLLPath(szName);
            break;
        case 0x2a:
            SNA_fn_vReadStringFromFile(szName);
            break;
        case 0x2b:
            SNA_fn_vReadStringFromFile(szName);
            strcpy(szPath0, fn_szGetGameDataPath());
            strcat(szPath0, szName);
            fn_vSetWorldDataPath(szPath0);
            break;
        case 0x2c:
            SNA_fn_vReadStringFromFile(szName);
            strcpy(szPath0, fn_szGetGameDataPath());
            strcat(szPath0, szName);
            fn_vSetLevelsDataPath(szPath0);
            break;
        case 0x2d:
            SNA_fn_vReadStringFromFile(szName);
            strcpy(szPath0, fn_szGetGameDataPath());
            strcat(szPath0, szName);
            fn_vSetGraphicsClassesDataPath(szPath0);
            strcpy(szPath1, fn_szGetGameDataPath());
            strcat(szPath1, szName);
            fn_vSetSoundDataPath(szPath1);
            strcat(szPath1, "\\");
            SND_fn_vAddDataDirectory(szPath1);
            strcpy(szPath2, szPath1);
            strcat(szPath2, GAM_PC_szDirTail);
            strcat(szPath2, "\\");
            SND_fn_vAddDataDirectory(szPath2);
            break;
        case 0x2e:
            SNA_fn_vReadStringFromFile(szName);
            GAM_fn_vGetUserPath(GAM_C_lUserSave, szName, szPath0);
            fn_vSetSaveGameDataPath(szPath0);
            break;
        case 0x30:
            SNA_fn_vReadStringFromFile(szName);
            strcpy(szPath0, fn_szGetGameDataPath());
            strcat(szPath0, szName);
            fn_vSetVignettesDataPath(szPath0);
            break;
        case 0x31:
            SNA_fn_vReadStringFromFile(szName);
            GAM_fn_vGetUserPath(GAM_C_lUserOptions, szName, szPath0);
            fn_vSetOptionsDataPath(szPath0);
            break;
        default:
            break;
        }
        SNA_fn_vReadLongFromFile(&ulTag);
    }
}

/* 0x00450000 */
void __cdecl SNA_fn_vReadMemoryDescFromFile(void)
{
    unsigned int uCmd;

    SNA_fn_vReadLongFromFile(&uCmd);
    while (uCmd != 0xffff)
    {
        switch (uCmd)
        {
        case 1:
            Mmg_M_InitSpecificBlock(Game,E_ucGameFixMemory, SNA_fn_lReadLongFromFile(), C_ulDefaultMaxNbStaticMalloc, C_NoAlignement, C_BlockWithFreeFlag);
            GAM_fn_vSetGameMemoryInFix();
            break;
        case 2:
            GEO_xCreateMemoryChannel(ACP_FixMemoryChannel, SNA_fn_lReadLongFromFile());
            GEO_xSelectMemoryChannel(ACP_FixMemoryChannel);
            break;
        case 3:
            GEO_xCreateMemoryChannel(ACP_TextMemoryChannel, SNA_fn_lReadLongFromFile());
            break;
        case 4:
            fn_vInitAIFixMemory(SNA_fn_lReadLongFromFile());
            AI_fn_vAIUseFixMemory();
            break;
        case 5:
            TMP_fn_vCreateFixMemory(SNA_fn_lReadLongFromFile());
            break;
        case 15:
            TMP_fn_vCreateLevelMemory(SNA_fn_lReadLongFromFile());
            break;
        case 7:
            SAI_fn_vInitFixMemory(SNA_fn_lReadLongFromFile());
            SAI_fn_vSAIUseFixMemory();
            break;
        case 6:
            IPT_fn_vInitMemory(SNA_fn_lReadLongFromFile());
            break;
        case 8:
            FON_fn_vFirstInitFONMemory(SNA_fn_lReadLongFromFile());
            break;
        case 16:
            SNA_fn_lReadLongFromFile();
            SNA_fn_lReadLongFromFile();
            break;
        case 11:
            {
                unsigned int uSize = SNA_fn_lReadLongFromFile();
                if (GAM_PC_g_ucLevelMemInitPasses)
                    Mmg_M_InitSpecificBlock(Game,E_ucGameLevelMemory,uSize, C_ulDefaultMaxNbStaticMalloc, C_NoAlignement, C_BlockWithFreeFlag);
            }
            GAM_fn_vSetGameMemoryInLevel();
            break;
        case 12:
            {
                unsigned int uSize = SNA_fn_lReadLongFromFile();
                if (GAM_PC_g_ucLevelMemInitPasses)
                    fn_vInitAILevelMemory(uSize);
            }
            AI_fn_vAIUseLevelMemory();
            break;
        case 13:
            {
                unsigned int uSize = SNA_fn_lReadLongFromFile();
                if (GAM_PC_g_ucLevelMemInitPasses)
                    GEO_xCreateMemoryChannel(ACP_LevelMemoryChannel, uSize);
            }
            GEO_xSelectMemoryChannel(ACP_LevelMemoryChannel);
            break;
        case 14:
            {
                unsigned int uSize = SNA_fn_lReadLongFromFile();
                if (GAM_PC_g_ucLevelMemInitPasses)
                    SAI_fn_vInitLevelMemory(uSize);
            }
            SAI_fn_vSAIUseLevelMemory();
            break;
        }
        SNA_fn_vReadLongFromFile(&uCmd);
    }
    if (GAM_PC_g_ucLevelMemInitPasses)
        GAM_PC_g_ucLevelMemInitPasses--;
}

void __cdecl SNA_fn_vReadVignetteDescFromFile(void)
{
    unsigned int ulTag;
    char         szName[152];

    SNA_fn_vReadLongFromFile(&ulTag);
    while (ulTag != 0xffff)
    {
        switch (ulTag)
        {
        case 0x48:
            SNA_fn_vReadStringFromFile(szName);
            strcpy(VIG_g_stActualVignette.szName + 0x104, szName);
            VIG_fn_vLoadVignetteInStructure(&VIG_g_stActualVignette, szName, 2);
            break;
        case 0x47:
            SNA_fn_vReadStringFromFile(szName);
            VIG_fn_vFreeVignette(&VIG_g_stActualVignette);
            VIG_fn_vLoadVignetteInStructure(&VIG_g_stActualVignette, szName, 2);
            break;
        case 0x49:
            VIG_fn_vInitVignette();
            break;
        case 0x4b:
            VIG_fn_vDisplayVignette(&VIG_g_stActualVignette);
            VIG_fn_vDisplayVignette(&VIG_g_stActualVignette);
            break;
        case 0x4c:
            SNA_fn_vReadBlockFromFile(VIG_g_stActualVignette.a_xBorderBlend, sizeof(VIG_g_stActualVignette.a_xBorderBlend));
            break;
        case 0x4d:
            SNA_fn_vReadBlockFromFile(VIG_g_stActualVignette.a_xBackgroundBlend, sizeof(VIG_g_stActualVignette.a_xBackgroundBlend));
            break;
        case 0x4e:
            SNA_fn_vReadBlockFromFile(VIG_g_stActualVignette.a_xCornerBlend[0], sizeof(VIG_g_stActualVignette.a_xCornerBlend[0]));
            SNA_fn_vReadBlockFromFile(VIG_g_stActualVignette.a_xCornerBlend[1], sizeof(VIG_g_stActualVignette.a_xCornerBlend[1]));
            SNA_fn_vReadBlockFromFile(VIG_g_stActualVignette.a_xCornerBlend[2], sizeof(VIG_g_stActualVignette.a_xCornerBlend[2]));
            SNA_fn_vReadBlockFromFile(VIG_g_stActualVignette.a_xCornerBlend[3], sizeof(VIG_g_stActualVignette.a_xCornerBlend[3]));
            break;
        case 0x4f:
            VIG_g_stActualVignette.ulProgressBarLastPos = 0;
            VIG_g_stActualVignette.ulProgressBarCurPos = 0;

            VIG_g_stActualVignette.lBarXStart =
                (long)(SNA_fn_lReadLongFromFile() * (unsigned long)VIG_g_stActualVignette.lBufferDimC / 0x280);
            VIG_g_stActualVignette.lBarYStart =
                (long)(SNA_fn_lReadLongFromFile() * (unsigned long)VIG_g_stActualVignette.lBufferDim8 / 0x1e0);
            VIG_g_stActualVignette.lBarXEnd =
                (long)(SNA_fn_lReadLongFromFile() * (unsigned long)VIG_g_stActualVignette.lBufferDimC / 0x280);
            VIG_g_stActualVignette.lBarYEnd =
                (long)(SNA_fn_lReadLongFromFile() * (unsigned long)VIG_g_stActualVignette.lBufferDim8 / 0x1e0);
            break;
        case 0x50:
            VIG_fn_vAddBarToVignette(&VIG_g_stActualVignette);
            VIG_g_stActualVignette.ucProgressBarEnabled = 1;
            break;
        case 0x51:
            SNA_fn_lReadLongFromFile();
            VIG_g_stActualVignette.ulProgressBarDivisor = SNA_fn_ulGetMaxVignetteValueForLevel();
            VIG_g_stActualVignette.ulProgressBarAccum = 0;
            break;
        default:
            break;
        }
        SNA_fn_vReadLongFromFile(&ulTag);
    }
}
void __cdecl SNA_fn_vReadBigFileDescFromFile(void)
{
    char szPath[256];
    unsigned int uaName[38];
    unsigned int uCmd;

    SNA_fn_vReadLongFromFile(&uCmd);
    while (uCmd != 0xffff)
    {
        switch (uCmd)
        {
        case 0x41:
            SNA_fn_vReadStringFromFile(uaName);
            VIG_fn_vCloseBigFileVignette();
            strcpy(szPath, fn_szGetGameDataPath());
            strcat(szPath, (char *)uaName);
            VIG_fn_vOpenBigFileVignette(szPath);
            break;
        case 0x42:
            SNA_fn_vReadStringFromFile(uaName);
            GLI_fn_vCloseBigFileTextures();
            strcpy(szPath, fn_szGetGameDataPath());
            strcat(szPath, (char *)uaName);
            GLI_fn_vOpenBigFileTextures(szPath);
            break;
        default:
            break;
        }
        SNA_fn_vReadLongFromFile(&uCmd);
    }
}

/* 0x004505e0 */
void __cdecl SNA_fn_vReadDescGameOption(void)
{
    unsigned int uaKey[38];
    unsigned int uaValue[5];
    unsigned int uaPercent[5];
    unsigned int uCmd;

    SNA_fn_vReadLongFromFile(&uCmd);
    while (uCmd != 0xffff)
    {
        switch (uCmd)
        {
        case 0x65:
            SNA_fn_vReadStringFromFile(uaKey);
            fn_vSetDefaultGameOptionsFileName((char *)uaKey);
            break;
        case 0x66:
            SNA_fn_vReadStringFromFile(uaKey);
            fn_vSetCurrentGameOptionsFileName((char *)uaKey);
            break;
        case 0x67:
            SNA_fn_vReadStringFromFile(uaKey);
            SNA_fn_vReadStringFromFile(uaValue);
            SNA_fn_vReadStringFromFile(uaPercent);
            GLD_vSetFrameSynchro((char *)uaKey, (char *)uaValue, (char *)uaPercent);
            break;
        default:
            break;
        }
        SNA_fn_vReadLongFromFile(&uCmd);
    }
}

/* 0x004506b0 */
void __cdecl GAM_PC_fn_vReadExternalCtrlInputDevices(void)
{
    unsigned int uCmd;
    unsigned int uDevice;

    SNA_fn_vReadLongFromFile(&uCmd);
    while (uCmd != 0xffff)
    {
        switch (uCmd)
        {
        case 0x79:
            uDevice = SNA_fn_lReadLongFromFile();
            if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent + uDevice] == IPT_C_ValideDevice)
            {
                INO_fn_wActivateDevice(IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent + uDevice]);
                IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent + uDevice] = IPT_C_ActivatePadDevice;
                IPT_g_hInputStructure.ucOnePadActivate = IPT_C_ActivateDevice;
            }
            break;
        case 0x7a:
            uDevice = SNA_fn_lReadLongFromFile();
            if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent + uDevice] == IPT_C_ValideDevice)
            {
                INO_fn_wActivateDevice(IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent + uDevice]);
                IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent + uDevice] = IPT_C_ActivateJoystickDevice;
                IPT_g_hInputStructure.ucOnePadActivate = IPT_C_ActivateDevice;
            }
            break;
        case 0x7b:
            if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_KeyboardDeviceEvent] == IPT_C_ValideDevice)
            {
                IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_KeyboardDeviceEvent] = IPT_C_ActivateDevice;
            }
            break;
        case 0x7c:
            IPT_PC_g_bMouseEnabled = 1;
            IPT_PC_fn_vCreateMouseDevice(0);
            if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_MouseDeviceEvent] == IPT_C_ValideDevice)
            {
                IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_MouseDeviceEvent] = IPT_C_ActivateMouseDevice;
            }
            break;
        }
        SNA_fn_vReadLongFromFile(&uCmd);
    }
}

void __cdecl SNA_fn_vReadLevelDescLevelSoundBanks(void)
{
    unsigned int ulCmd;
    unsigned int ulCount;
    unsigned int ulBanks[500];
    unsigned int *p_ulBank;

    SND_fn_bStartLoadBanks();
    SNA_fn_vReadLongFromFile(&ulCmd);
    while (ulCmd != 0xffff)
    {
        switch (ulCmd)
        {
        case 0x5d:
            ulCount = SNA_fn_lReadLongFromFile();
            SNA_fn_vReadBlockFromFile(ulBanks, ulCount * 4);
            if ((int)ulCount > 0)
            {
                p_ulBank = ulBanks;
                do
                {
                    SND_fn_bInitBank((int)*p_ulBank);
                    p_ulBank = p_ulBank + 1;
                    ulCount = ulCount - 1;
                } while (ulCount != 0);
            }
            break;
        case 0x5e:
            ulCount = SNA_fn_lReadLongFromFile();
            SND_fn_bInitBank((int)ulCount);
            break;
        }
        SNA_fn_vReadLongFromFile(&ulCmd);
    }
    SND_fn_bEndLoadBanks();
}

/* 0x00450850 */
void __cdecl SNA_fn_vReadLevelDescFromFile(void)
{
    unsigned int uCmd;

    SNA_fn_vReadLongFromFile(&uCmd);
    while (uCmd != 0xffff)
    {
        switch (uCmd)
        {
        case 0x5b:
            g_stAlways.ulMaxNumberOfAlways = SNA_fn_lReadLongFromFile();
            break;
        case 0x5c:
            SNA_fn_vReadLevelDescLevelSoundBanks();
            break;
        default:
            break;
        }
        SNA_fn_vReadLongFromFile(&uCmd);
    }
}
void __cdecl SNA_fn_vReadSectionFromDscFile(unsigned short nCount)
{
    while (nCount--)
    {
        switch (SNA_fn_ulTellWitchSectionInDscFile())
        {
        case 0x00:   SNA_fn_vReadMemoryDescFromFile(); break;
        case 0x1e:   SNA_fn_vReadLevelNameFromFile(); break;
        /* 0x4508D4 */
        case 0x28:   SNA_fn_vReadDirectoriesDescFromFile(); break;
        case 0x20:   SNA_fn_vReadRandomDescFromFile(); break;
        case 0x46: SNA_fn_vReadVignetteDescFromFile(); break;          /* 0x00450230 */
        case 0x40: SNA_fn_vReadBigFileDescFromFile(); break;       /* 0x00450480 */
        case 0x5a: SNA_fn_vReadLevelDescFromFile(); break;   /* 0x00450850 */
        case 0x64: SNA_fn_vReadDescGameOption(); break;   /* 0x004505e0 */
        case 0x5c: SNA_fn_vReadLevelDescLevelSoundBanks(); break;          /* 0x004507b0 */
        case 0x6e: {

            /* 0x450913 */
            IPT_PC_fn_vInitInputDevices((short)SNA_fn_lReadLongFromFile(),
                                        GAM_PC_fn_hGetAppInstance(),
                                        (HWND)GAM_fn_hGetWindowHandle(), 0);
            break;
        }
        case 0x78: GAM_PC_fn_vReadExternalCtrlInputDevices(); break;        /* 0x004506b0 */
        default: return;
        }
    }
}
