#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include "cpa_std.h"
#include <time.h>
#include <sys/stat.h>
#include <stdint.h>

#include "GAM/Specif/PC_SaveSlot.h"
#include "GAM/Micros.h"
#include "GAM/GamOpt.h"
#include "CMP/Specif/PC_Codec.h"
#include "GLI/Memory.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/Init_Gli.h"
#include "GLI/Specif/InitRast.h"
#include "IPT/IPT_Save.h"
#include "FIL/FIL_Pub.h"
#include "FIL/Specif/PC_File.h"
#include "FIL/Specif/PC_Ini.h"

/* 0x00408460 */
extern unsigned char __cdecl GAM_PC_fn_ucSortSaveSlotsByDate(void);

#define GAM_SS_pszEmptyPrefix  ("")

tdstGameOptions g_stGameOptions;   /* 0x00500020 */

#include "AI/Procedur.h"

/* 0x49F734 */
static char GAM_SS_szOptionsVersion[] = "V1";

#include "GAM/GamSave.h"

void __cdecl fn_vSetDefaultGameOptionsFileName(char *pszSrc)
{
    strcpy(g_stGameOptions.szDefaultFileName, pszSrc);
}

void __cdecl fn_vSetCurrentGameOptionsFileName(char *pszSrc)
{
    strcpy(g_stGameOptions.szCurrentFileName, pszSrc);
}

extern signed char g_cJoystickXmin;
extern signed char g_cJoystickXmax;
extern signed char g_cJoystickYmin;
extern signed char g_cJoystickYmax;

unsigned char __cdecl fn_bSaveCurrentGameOptions(void)
{
    unsigned char     bResult = TRUE;
    char              szTmpPath[0x104];
    char              szOptPath[0x104];
    FILE             *p_stFile;
    long              lTemp;
    long              lNb;
    GAM_tdstSaveSlot *p_stSlot;

    sprintf(szTmpPath, "%s/TT.tmp", FIL_PC_fn_szGetTempPath());
    sprintf(szOptPath, "%s/%s", FIL_PC_fn_szGetDirectoryOfOptions(), g_stGameOptions.szCurrentFileName);
    FIL_fn_bValidatePath(".", szOptPath);
    remove(szTmpPath);
    p_stFile = fopen(szTmpPath, "wb");
    if (p_stFile != NULL)
    {
        lTemp = strlen(GAM_SS_szOptionsVersion);
        fwrite(&lTemp, 1, 4, p_stFile);
        fwrite(GAM_SS_szOptionsVersion, 1, lTemp + 1, p_stFile);
        lNb = GAM_PC_g_lNbSaveSlots;
        fwrite(&lNb, 1, 4, p_stFile);
        p_stSlot = GAM_PC_g_p_stSaveSlotHead;
        lTemp = 0;
        if (0 < lNb)
        {
            do {
                fwrite(&p_stSlot->szNameScore[0], 1, sizeof(p_stSlot->szNameScore), p_stFile);
                fwrite(&p_stSlot->lSlotId, 1, 4, p_stFile);
                p_stSlot = p_stSlot->pNext;
                lTemp++;
            } while (lTemp < lNb);
        }
        fwrite(&g_stGameOptions.ulDetails, 1, 4, p_stFile);
        fwrite(&g_stGameOptions.ulScreenSize, 1, 4, p_stFile);
        lTemp = GLI_fn_lGetBrightness();
        fwrite(&lTemp, 1, 4, p_stFile);
        fwrite(&g_stGameOptions.ulFxVolume, 1, 4, p_stFile);
        fwrite(&g_stGameOptions.ulMusicVolume, 1, 4, p_stFile);
        fwrite(&g_stGameOptions.ulVoiceVolume, 1, 4, p_stFile);
        fwrite(&g_cJoystickXmin, 1, 1, p_stFile);
        fwrite(&g_cJoystickXmax, 1, 1, p_stFile);
        fwrite(&g_cJoystickYmin, 1, 1, p_stFile);
        fwrite(&g_cJoystickYmax, 1, 1, p_stFile);
        fwrite(&g_cJoystickXcenter, 1, 1, p_stFile);
        fwrite(&g_cJoystickYcenter, 1, 1, p_stFile);
        IPT_fn_bSaveOptionsInFile(p_stFile);
        fclose(p_stFile);
        CMP_PC_fn_vEncodeFile(szTmpPath, szOptPath, 2);
    }
    else
    {
        bResult = FALSE;
    }
    remove(szTmpPath);
    return bResult;
}

/* 0x00407DD0 */
unsigned char fn_bLoadCurrentGameOptions(void)
{
    unsigned char ucReturn = TRUE;
    int i;

    if (!fn_bLoadGameOptions(g_stGameOptions.szCurrentFileName))
    {
        if (!fn_bLoadDefaultGameOptions())
        {
            ucReturn = FALSE;
        }
    }
    if (!ucReturn)
    {
        g_stGameOptions.ulDetails = 0;
        g_stGameOptions.ulFxVolume = 127;
        g_stGameOptions.ulVoiceVolume = 127;
        g_stGameOptions.ulMusicVolume = 127;
        g_stGameOptions.ulScreenSize = 0;
        for (i = 0; i < C_ucNbSaveGameSlots; i++)
        {
            memset(g_stGameOptions.a_szSlotNames[i], ' ', C_ucSaveGameSlotNameLength);
            g_stGameOptions.a_szSlotNames[i][C_ucSaveGameSlotNameLength] = '\0';
        }
    }
    return ucReturn;
}

/* 0x00407E50 */
unsigned char __cdecl fn_bLoadDefaultGameOptions(void)
{
    return fn_bLoadGameOptions(g_stGameOptions.szDefaultFileName);
}

/* 0x00407E60 */
unsigned char __cdecl fn_bLoadGameOptions(char *pszFileName)
{
    unsigned char     bResult = 0;
    char              szTmpPath[0x104];
    char              szOptPath[0x104];
    char              szDiscard[0xb];
    FILE             *p_stFile;
    unsigned long    ulCount;
    char             *pszVersionBuf;
    int               lFileNb;
    long              lAvail;
    int               lSlotId;
    long              lChanged;
    int               lValue;   /* the file's 4-byte fields are read into it: long has 8 bytes on x86_64 Linux */
    GAM_tdstSaveSlot *p_stNode;
    GAM_tdstSaveSlot *p_stScan;
    unsigned char     bDecoded;
    char             *pszDefaultNameScore;

    lChanged = 0;
    sprintf(szTmpPath, "%s/TT.tmp", FIL_PC_fn_szGetTempPath());
    /* 0x408063 */
    pszDefaultNameScore = "007 100";
    sprintf(szOptPath, "%s/%s", FIL_PC_fn_szGetDirectoryOfOptions(), pszFileName);
    remove(szTmpPath);
    bDecoded = CMP_PC_fn_bDecodeFile(szOptPath, szTmpPath, 2);
    if (bDecoded && (p_stFile = fopen(szTmpPath, "rb")) != NULL)
    {

        fread(&lValue, 1, 4, p_stFile);
        ulCount = (unsigned long)lValue + 1;
        pszVersionBuf = (char *)_alloca(ulCount);   /* 0x407F18 */
        fread(pszVersionBuf, 1, ulCount, p_stFile);
        if (strcmp(GAM_SS_szOptionsVersion, pszVersionBuf) == 0)
        {
            if (GAM_PC_g_lNbSaveSlots != 0)
            {
                lAvail = GAM_PC_g_lNbSaveSlots;
            }
            else
            {
                lAvail = fn_lGetNbAvailableSlots();
            }
            fread(&lFileNb, 1, 4, p_stFile);
            lValue = 0;
            p_stNode = GAM_PC_g_p_stSaveSlotHead;
            if (0 < lFileNb)
            {
                do {
                    if (lValue < lAvail)
                    {
                        fread(p_stNode->szNameScore, 1, sizeof(p_stNode->szNameScore), p_stFile);
                        fread(&lSlotId, 1, 4, p_stFile);
                        if ((char)GAM_PC_fn_bBuildSaveSlotPath(szTmpPath, lSlotId) != 0 &&
                            FIL_fn_bIsValidPath(szTmpPath))
                        {
                            p_stScan = GAM_PC_g_p_stSaveSlotHead;
                            while (p_stScan->lSlotId != lSlotId && p_stScan->pNext != NULL)
                            {
                                p_stScan = p_stScan->pNext;
                            }
                            if (p_stScan != p_stNode)
                            {
                                lChanged = 1;
                                p_stScan->lSlotId = p_stNode->lSlotId;
                                p_stNode->lSlotId = lSlotId;
                            }
                        }
                        p_stNode = p_stNode->pNext;
                    }
                    else
                    {
                        fread(szDiscard, 1, sizeof(szDiscard), p_stFile);
                        fread(&lSlotId, 1, 4, p_stFile);
                    }
                    lValue++;
                } while (lValue < lFileNb);
            }
            if (lValue < lAvail)
            {
                do {
                    strcpy(p_stNode->szNameScore, pszDefaultNameScore);
                    p_stNode = p_stNode->pNext;
                    lValue++;
                } while (lValue < lAvail);
            }
            if (lChanged != 0)
            {
                GAM_PC_fn_ucSortSaveSlotsByDate();
            }
            g_stGameOptions.ulCurrentSlot = 0;
            fread(&g_stGameOptions.ulDetails, 1, 4, p_stFile);
            fread(&g_stGameOptions.ulScreenSize, 1, 4, p_stFile);
            fread(&lValue, 1, 4, p_stFile);
            GLI_fn_vSetBrightness(lValue);
            fread(&g_stGameOptions.ulFxVolume, 1, 4, p_stFile);
            fread(&g_stGameOptions.ulMusicVolume, 1, 4, p_stFile);
            fread(&g_stGameOptions.ulVoiceVolume, 1, 4, p_stFile);
            fread(&g_cJoystickXmin, 1, 1, p_stFile);
            fread(&g_cJoystickXmax, 1, 1, p_stFile);
            fread(&g_cJoystickYmin, 1, 1, p_stFile);
            fread(&g_cJoystickYmax, 1, 1, p_stFile);
            fread(&g_cJoystickXcenter, 1, 1, p_stFile);
            fread(&g_cJoystickYcenter, 1, 1, p_stFile);
            IPT_fn_bLoadOptionsFromFile(p_stFile);
            fclose(p_stFile);
            fn_vValidateAllOption();
            bResult = 1;
        }
    }
    remove(szTmpPath);
    return bResult;
}

/* 0x004081D0 */
long __cdecl GAM_PC_fn_lGetSaveSlotId(long lSlotId)
{
    GAM_tdstSaveSlot *p_stSlot = GAM_PC_g_p_stSaveSlotHead;
    GAM_tdstSaveSlot *p_stNext;
    long lIndex;

    for (lIndex = 1; lIndex != lSlotId; lIndex++) {
        p_stNext = p_stSlot->pNext;
        if (p_stNext == NULL)
            break;
        p_stSlot = p_stNext;
    }
    return p_stSlot->lSlotId;
}

long __cdecl GAM_PC_fn_lCountSaveSlotDirs(char *pszPath)
{
    struct _finddata_t stFind;
    long               lCount = 0;
    intptr_t           hFind;

    if (_chdir(pszPath) != 0)
        return 0;

    hFind = _findfirst("*.*", &stFind);
    if (hFind != -1) {
        do {
            if (stFind.attrib & _A_SUBDIR) {
                if (stFind.name[0] != '.' && strncmp(stFind.name, "Slot", 4) == 0)
                    lCount++;
            }
        } while (_findnext(hFind, &stFind) == 0);
        _findclose(hFind);
    }
    return lCount;
}

/* 0x00408290 */
long __cdecl fn_lGetNbAvailableSlots(void)
{
    char szCwd[0x100];
    long lNbSlots;

    FIL_fn_ulGetCurrentDirectory(sizeof(szCwd), szCwd);
    lNbSlots = GAM_PC_fn_lCountSaveSlotDirs(FIL_PC_fn_szGetDirectoryOfSaveGame());
    (void)FIL_PC_M_bSetCurrentDirectory(szCwd);
    GAM_PC_fn_ucGrowSaveSlotList(lNbSlots);
    return lNbSlots;
}

/* 0x004082E0 */
int __cdecl GAM_PC_fn_lEnsureDefaultSaveSlot(void)
{
    GAM_tdstSaveSlot *p_stNode;
    char              szPath[260];
    int               bResult = 0;

    strcpy(GAM_g_szSlotNameWork, "007");

    p_stNode = GAM_PC_g_p_stSaveSlotHead;
    if (1 > GAM_PC_g_lNbSaveSlots) {
        GAM_PC_g_p_stSaveSlotHead = (GAM_tdstSaveSlot *)TMP_fnp_vMalloc(sizeof(GAM_tdstSaveSlot));
        GAM_PC_g_p_stSaveSlotHead->pNext = p_stNode;
        GAM_PC_g_lNbSaveSlots++;
        GAM_PC_g_p_stSaveSlotHead->lSlotId = GAM_PC_g_lNbSaveSlots;
        p_stNode = GAM_PC_g_p_stSaveSlotHead;
    }

    g_stGameOptions.ulCurrentSlot = 1;

    strcpy(p_stNode->szScoreTail, p_stNode->szNameScore);

    sprintf(p_stNode->szNameScore, "%3s 0%2.1f", GAM_g_szSlotNameWork, 0.0);

    if (GAM_PC_fn_bBuildSaveSlotPath(szPath, GAM_PC_g_p_stSaveSlotHead->lSlotId))
        bResult = GAM_PC_fn_bDeleteDirectoryTree(szPath);

    return bResult;
}

/* 0x004083B0 */
char *__cdecl fn_szRecupSlotName(long lSlotId)
{
    GAM_tdstSaveSlot *p_stSlot = GAM_PC_g_p_stSaveSlotHead;

    if (lSlotId != 1) {
        long lCount = lSlotId - 1;
        do {
            p_stSlot = p_stSlot->pNext;
            lCount--;
        } while (lCount != 0);
    }
    return p_stSlot->szNameScore;
}

/* 0x004083D0 */
unsigned long __cdecl GAM_PC_fn_ulRemoveSaveSlotNode(long lSlotIndex)
{
    GAM_tdstSaveSlot *p_stHead;
    GAM_tdstSaveSlot *p_stPrev;
    GAM_tdstSaveSlot *p_stCursor;
    long              lWalk;
    long              lLast;

    lWalk = 0;
    if (lSlotIndex > 1)
    {
        p_stCursor = GAM_PC_g_p_stSaveSlotHead;
        lLast = lSlotIndex - 1;
        p_stPrev = p_stCursor;
        while (lWalk != lLast)
        {
            if (p_stCursor == NULL)
            {
                break;
            }
            p_stPrev = p_stCursor;
            p_stCursor = p_stPrev->pNext;
            lWalk = lWalk + 1;
        }

        /* FIX(BUGS.md#50) */
        if (p_stCursor == NULL)
            return 0;
        p_stPrev->pNext = p_stCursor->pNext;
        TMP_fn_vFree((void **)&p_stCursor);
        GAM_PC_g_lNbSaveSlots = GAM_PC_g_lNbSaveSlots - 1;
        return 1;
    }

    /* FIX(BUGS.md#50): the next slot is read before the first one is freed */
    p_stHead = GAM_PC_g_p_stSaveSlotHead;
    if (p_stHead == NULL)
        return 0;
    GAM_PC_g_p_stSaveSlotHead = p_stHead->pNext;   /* 0x408438 */
    TMP_fn_vFree((void **)&p_stHead);
    GAM_PC_g_lNbSaveSlots = GAM_PC_g_lNbSaveSlots - 1;
    return 1;
}

/* 0x408460 */
unsigned char __cdecl GAM_PC_fn_ucGrowSaveSlotList(long lCount)
{
    long lNbSlots = GAM_PC_g_lNbSaveSlots;
    int iRet = 0;

    if (lCount != lNbSlots) {
    if (lCount > lNbSlots) {
        do {
            GAM_tdstSaveSlot *p_stOldHead = GAM_PC_g_p_stSaveSlotHead;

            GAM_PC_g_p_stSaveSlotHead = (GAM_tdstSaveSlot *)TMP_fnp_vMalloc(sizeof(GAM_tdstSaveSlot));
            GAM_PC_g_p_stSaveSlotHead->pNext = p_stOldHead;
            GAM_PC_g_lNbSaveSlots = GAM_PC_g_lNbSaveSlots + 1;
            GAM_PC_g_p_stSaveSlotHead->lSlotId = GAM_PC_g_lNbSaveSlots;
            strncpy(GAM_PC_g_p_stSaveSlotHead->szNameScore, GAM_g_szSlotNameWork, 3);
            strcpy(GAM_PC_g_p_stSaveSlotHead->szScoreTail, "\\");
        } while (lCount > GAM_PC_g_lNbSaveSlots);
    }

    iRet = GAM_PC_fn_ucSortSaveSlotsByDate();
    }

    return iRet;
}

/* 0x4084e0 */
void fn_vValidateAllOption(void)
{
    fn_vChangeDetailsValue(g_stGameOptions.ulDetails);
    fn_vChangeMusicVolumeValue(g_stGameOptions.ulMusicVolume);
    fn_vChangeFxVolumeValue(g_stGameOptions.ulFxVolume);
}

void __cdecl fn_vChangeDetailsValue(unsigned long _ulValue)
{
 g_stGameOptions.ulDetails = _ulValue;
}
#include "SND/sound3D.h"

void __cdecl fn_vChangeMusicVolumeValue(unsigned long _ulValue)
{
    _ulValue = min(127,_ulValue);
    g_stGameOptions.ulMusicVolume = _ulValue;
    SND_fn_vSetVolumeLineSound(g_lSoundVolumeLineMusic,g_stGameOptions.ulMusicVolume);
}

/* 0x00408550 */
void __cdecl fn_vChangeFxVolumeValue(unsigned long _ulValue)
{
    _ulValue = min(127,_ulValue);
    g_stGameOptions.ulFxVolume = _ulValue;
    SND_fn_vSetVolumeLineSound(g_lSoundVolumeLineSound, _ulValue);
}
#include "GAM.h"

/* 0x00408580 */
unsigned long __cdecl fn_ulGetTrameNumber(void)
{
    return g_stEngineStructure.stEngineTimer.ulTrameNumber;
}
