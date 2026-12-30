#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpa_std.h"
#include <time.h>
#include <sys/stat.h>
#include <stdint.h>

#include "GAM/Specif/PC_SaveSlot.h"
#include "GAM/GamOpt.h"
#include "GLI/Memory.h"
#include "IPT/IPT_Save.h"
#include "FIL/FIL_Pub.h"
#include "FIL/Specif/PC_File.h"
#include "FIL/Specif/PC_Ini.h"

/* 0x4A7068 */
long              GAM_PC_g_lNbSaveSlots = 0;
unsigned long     GAM_PC_g_ulSaveSlotCount2 = 0;
GAM_tdstSaveSlot *GAM_PC_g_p_stSaveSlotHead = NULL;

/* 0x0049F8C0 */
char *GAM_PC_g_a_szSlotDirName[4] = { "HiddenSlot", "Slot1", "Slot2", "Slot3" };
char GAM_g_szSlotNameWork[4] = "\\";
unsigned char GAM_g_ucSaveGameBeforeChangeLevel = 1;

unsigned char __cdecl GAM_PC_fn_ucSortSaveSlotsByDate(void);

#define GAM_SS_pszEmptyPrefix  ("")

#include "GAM/Macros.h"
#include "GAM/GamSave.h"

unsigned char fn_bPlayerSaveGameAll(void)
{
    char  szPath[260];

    sprintf(szPath, "%s\\%s\\General.sav", FIL_PC_fn_szGetDirectoryOfSaveGame(), GAM_PC_g_a_szSlotDirName[0]);
    /* 0x004103f0 */
    return fn_bPlayerSaveGameGeneral(szPath);
}

#include "GAM.h"

unsigned char fn_bLevelSaveGameAll(void)
{
    /* 0x00404db0 */
    char  szPath[260];

    sprintf(szPath, "%s\\%s\\%s_%d.sav", FIL_PC_fn_szGetDirectoryOfSaveGame(), GAM_PC_g_a_szSlotDirName[0],
            fn_p_szGetLevelName(), (int)GAM_M_GetSubMap(fn_lGetSubMapNumber()));
    /* 0x00410400 */
    return fn_bLevelSaveGameItSelf(szPath);
}
#include "SAI/SAI.h"

/* 0x004103f0 */
unsigned char __cdecl fn_bPlayerSaveGameGeneral(char *szPath)
{
    return SAI_fn_ucPlayerSaveValues(szPath);
}

unsigned char __cdecl fn_bLevelSaveGameItSelf(char *szPath)
{
    return SAI_fn_ucLevelSaveValues(szPath);
}

/* 0x00410410 */
unsigned char fn_bLoadPlayerSaveGameAfterLoadLevel(void)
{
    char  szPath[260];

    sprintf(szPath, "%s\\%s\\General.sav", FIL_PC_fn_szGetDirectoryOfSaveGame(), GAM_PC_g_a_szSlotDirName[0]);
    /* 0x00410410 */
    return SAI_fn_ucLoadPlayerValues(szPath);
}

/* 0x00410450 */
unsigned char fn_bLoadLevelSaveGameAfterLoadLevel(void)
{
    char  szPath[260];

    sprintf(szPath, "%s\\%s\\%s_%d.sav", FIL_PC_fn_szGetDirectoryOfSaveGame(), GAM_PC_g_a_szSlotDirName[0],
            fn_p_szGetLevelName(), (int)GAM_M_GetSubMap(fn_lGetSubMapNumber()));
    return SAI_fn_ucLoadPlayerValues(szPath);
}

/* 0x4928f0 */
unsigned char __cdecl GAM_PC_fn_bDeleteSaveSlot(unsigned int uiSlot)
{
    char szPath[260];
    if (uiSlot == 0) {
        sprintf(szPath, "%s\\%s", FIL_PC_fn_szGetDirectoryOfSaveGame(),
                GAM_PC_g_a_szSlotDirName[0]);
    } else if (uiSlot < 1 || uiSlot > (unsigned long)GAM_PC_g_lNbSaveSlots ||
               (char)GAM_PC_fn_bBuildSaveSlotPath(szPath, (long)uiSlot) == 0) {
        return 0;
    }
    return FIL_fn_bDestroyFileOrDirectory(szPath);
}

/* The first copy of save files in this run of the game; 0: none yet. A file older than that has not been written since. */
static time_t gs_tFirstCopy = 0;
#define C_tCopyMargin   10      /* seconds: file systems keep times as coarse as 2 s */

/* 0x410510 */
int __cdecl GAM_PC_fn_bCopyDirectoryTree(char *pszSrc, char *pszDst)
{
    char             szSrc[256];
    char             szDst[256];
    FIL_PC_tdstFindData stFind;
    FIL_PC_tdhFind      hFind;
    char            *pSrcEnd;
    char            *pDstEnd;

    if (gs_tFirstCopy == 0)
        gs_tFirstCopy = time(NULL);
    strcpy(szSrc, pszSrc);
    strcpy(szDst, pszDst);
    pSrcEnd = &szSrc[strlen(szSrc)];
    pDstEnd = &szDst[strlen(szDst)];
    strcpy(pSrcEnd, "\\*.*");   /* 0x0049F928 */

    hFind = _findfirst(szSrc, &stFind);
    if (hFind == FIL_PC_C_hInvalidFind)
        return 0;
    do {
        *pSrcEnd = '\\';
        *pDstEnd = '\\';
        if (!FIL_PC_M_bFindIsDirectory(&stFind)) {
            strcpy(pSrcEnd + 1, FIL_PC_M_szFindName(&stFind));
            strcpy(pDstEnd + 1, FIL_PC_M_szFindName(&stFind));
            if (!FIL_fn_bCopyFile(szSrc, szDst, FALSE))
                return 0;
        }
        *pDstEnd = '\0';
        *pSrcEnd = '\0';
    } while (FIL_PC_M_bFindNextFile(hFind, &stFind));
    (void)FIL_PC_M_bFindClose(hFind);
    return 1;
}

/* 0x004106A0 */
int __cdecl GAM_PC_fn_bDeleteDirectoryTree(char *pszDir)
{
    char             szPattern[256];
    FIL_PC_tdstFindData stFind;
    FIL_PC_tdhFind      hFind;
    size_t           ulLen;
    char            *pSuffix;

    strcpy(szPattern, pszDir);
    ulLen = strlen(szPattern);
    pSuffix = &szPattern[ulLen];

    if (pSuffix[-1] == '\\')
        pSuffix[-1] = '\0';
    strcpy(pSuffix, "\\*.*");   /* 0x0049F928 */

    hFind = _findfirst(szPattern, &stFind);
    if (hFind != FIL_PC_C_hInvalidFind) {
        do {
            if (!FIL_PC_M_bFindIsDirectory(&stFind)) {

                strcpy(pSuffix + 1, FIL_PC_M_szFindName(&stFind));
                if (!FIL_PC_M_bDeleteFile(szPattern))
                    return 0;
            } else if (strcmp(FIL_PC_M_szFindName(&stFind), ".") != 0 &&
                       strcmp(FIL_PC_M_szFindName(&stFind), "..") != 0) {

                strcpy(pSuffix + 1, FIL_PC_M_szFindName(&stFind));
                if (!GAM_PC_fn_bDeleteDirectoryTree(szPattern))
                    return 0;
                (void)FIL_PC_M_bRemoveDirectory(szPattern);
            }
        } while (FIL_PC_M_bFindNextFile(hFind, &stFind));
        (void)FIL_PC_M_bFindClose(hFind);
    }
    return 1;
}

/* The files of a folder; NULL: no folder, a folder in it or no memory. *p_lNb = 0: none */
static FIL_PC_tdstFindData *fn_d_stListFiles(const char *pszDir, long *p_lNb)
{
    char                 szPattern[256];
    FIL_PC_tdstFindData  stFind;
    FIL_PC_tdstFindData *d_stFile = NULL;
    FIL_PC_tdstFindData *d_stGrown;
    FIL_PC_tdhFind       hFind;
    long                 lNb = 0;
    long                 lCapacity = 0;
    int                  bOk = 1;

    sprintf(szPattern, "%s\\*.*", pszDir);
    hFind = _findfirst(szPattern, &stFind);
    if (hFind == FIL_PC_C_hInvalidFind)
        return NULL;
    do {
        if (lNb == lCapacity) {
            lCapacity += 128;
            d_stGrown = (FIL_PC_tdstFindData *)realloc(d_stFile, (size_t)lCapacity * sizeof(*d_stFile));
            if (d_stGrown == NULL) {
                bOk = 0;
                break;
            }
            d_stFile = d_stGrown;
        }
        if (!FIL_PC_M_bFindIsDirectory(&stFind))
            d_stFile[lNb++] = stFind;
        else if (strcmp(FIL_PC_M_szFindName(&stFind), ".") != 0 && strcmp(FIL_PC_M_szFindName(&stFind), "..") != 0)
            bOk = 0;
    } while (bOk && FIL_PC_M_bFindNextFile(hFind, &stFind));
    (void)FIL_PC_M_bFindClose(hFind);
    if (!bOk) {
        free(d_stFile);
        return NULL;
    }
    *p_lNb = lNb;
    return d_stFile;
}

static FIL_PC_tdstFindData *fn_p_stFindFile(FIL_PC_tdstFindData *p_stFile, long lNb, const char *szName)
{
    long i;

    for (i = 0; i < lNb; i++) {
        if (_stricmp(FIL_PC_M_szFindName(&p_stFile[i]), szName) == 0)
            return &p_stFile[i];
    }
    return NULL;
}

/* The files of pszDst become those of pszSrc, as after GAM_PC_fn_bDeleteDirectoryTree and
   GAM_PC_fn_bCopyDirectoryTree, but a file pszDst already has is left alone (docs/DEVIATIONS.md 111): the
   copies keep their times, so the same size and time is the same file, unless it was written since
   the game started (twice in one second): such a file is always copied. */
static int fn_bUpdateDirectory(char *pszSrc, char *pszDst)
{
    char                 szSrc[512];
    char                 szDst[512];
    FIL_PC_tdstFindData *d_stSrc;
    FIL_PC_tdstFindData *d_stDst;
    FIL_PC_tdstFindData *p_stOld;
    long                 lNbSrc = 0;
    long                 lNbDst = 0;
    long                 i;
    int                  bOk = 1;

    d_stSrc = fn_d_stListFiles(pszSrc, &lNbSrc);
    d_stDst = fn_d_stListFiles(pszDst, &lNbDst);
    if (d_stSrc == NULL || d_stDst == NULL) {
        free(d_stSrc);
        free(d_stDst);
        if (!GAM_PC_fn_bDeleteDirectoryTree(pszDst))
            return 0;
        if (!FIL_fn_bValidatePath(pszDst, GAM_SS_pszEmptyPrefix))
            return 0;
        return GAM_PC_fn_bCopyDirectoryTree(pszSrc, pszDst);
    }
    if (gs_tFirstCopy == 0)
        gs_tFirstCopy = time(NULL);
    for (i = 0; bOk && i < lNbDst; i++) {
        if (fn_p_stFindFile(d_stSrc, lNbSrc, FIL_PC_M_szFindName(&d_stDst[i])) == NULL) {
            snprintf(szDst, sizeof(szDst), "%s\\%s", pszDst, FIL_PC_M_szFindName(&d_stDst[i]));
            bOk = FIL_PC_M_bDeleteFile(szDst);
        }
    }
    for (i = 0; bOk && i < lNbSrc; i++) {
        p_stOld = fn_p_stFindFile(d_stDst, lNbDst, FIL_PC_M_szFindName(&d_stSrc[i]));
        if (p_stOld != NULL && p_stOld->size == d_stSrc[i].size && p_stOld->time_write == d_stSrc[i].time_write
            && d_stSrc[i].time_write + C_tCopyMargin < gs_tFirstCopy)
            continue;
        snprintf(szSrc, sizeof(szSrc), "%s\\%s", pszSrc, FIL_PC_M_szFindName(&d_stSrc[i]));
        snprintf(szDst, sizeof(szDst), "%s\\%s", pszDst, FIL_PC_M_szFindName(&d_stSrc[i]));
        /* deleted first, as the original: a write-protected file does not open for writing */
        bOk = (p_stOld == NULL || FIL_PC_M_bDeleteFile(szDst)) && FIL_fn_bCopyFile(szSrc, szDst, FALSE);
    }
    free(d_stSrc);
    free(d_stDst);
    return bOk;
}

unsigned char __cdecl GAM_PC_fn_ucUpdateSaveSlotList(void *unused, unsigned long lSlotId);

ACP_tdxBool __cdecl fn_bSaveGameInSlot(unsigned long ulSlotId)
{
    char              szSlotPath[0x104];
    char              szHiddenPath[0x104];
    GAM_tdstSaveSlot *p_stSlot;
    long              lSlotId;
    unsigned long     i = 1;

    if (ulSlotId < 1 || ulSlotId > (unsigned long)GAM_PC_g_lNbSaveSlots)
        return FALSE;

    sprintf(szHiddenPath, "%s\\%s", FIL_PC_fn_szGetDirectoryOfSaveGame(), GAM_PC_g_a_szSlotDirName[0]);
    /* 0x4108CB */
    if (FIL_fn_bIsValidPath(szHiddenPath))
    {
        p_stSlot = GAM_PC_g_p_stSaveSlotHead;
        /* 0x4108D6 */
        while (i != ulSlotId)
        {
            if (GAM_PC_g_ulSaveSlotCount2 == 0)
                break;
            p_stSlot = p_stSlot->pNext;
            i++;
        }
        lSlotId = p_stSlot->lSlotId;

        if (!GAM_PC_fn_bBuildSaveSlotPath(szSlotPath, lSlotId))
            return FALSE;
        if (!fn_bUpdateDirectory(szHiddenPath, szSlotPath))
            return FALSE;
        if (!GAM_PC_fn_ucUpdateSaveSlotList(szSlotPath, lSlotId))
            return FALSE;
        if (!fn_bSaveCurrentGameOptions())
            return FALSE;
    }
    return TRUE;
}

/* 0x00410980 */
unsigned char __cdecl GAM_PC_fn_bBuildSaveSlotPath(char *pszOut, long lSlotId)
{
    char szPath[128];

    sprintf(szPath, "%s\\%s%i", FIL_PC_fn_szGetDirectoryOfSaveGame(), "Slot", (int)lSlotId);
    if (strlen(szPath) > sizeof(szPath))
        return 0;
    strcpy(pszOut, szPath);
    return 1;
}

/* 0x00410A00 */
unsigned char __cdecl GAM_PC_fn_ucUpdateSaveSlotList(void *unused, unsigned long lSlotId)
{
    GAM_tdstSaveSlot *p_stOldHead;

    if (lSlotId >= 1 && lSlotId <= (unsigned long)GAM_PC_g_lNbSaveSlots)
    {
        GAM_PC_fn_ucSortSaveSlotsByDate();
    }
    else
    {
        p_stOldHead = GAM_PC_g_p_stSaveSlotHead;
        if (p_stOldHead != NULL)
        {
            GAM_PC_g_p_stSaveSlotHead          = (GAM_tdstSaveSlot *)TMP_fnp_vMalloc(sizeof(GAM_tdstSaveSlot));
            GAM_PC_g_p_stSaveSlotHead->pNext   = p_stOldHead;
            GAM_PC_g_lNbSaveSlots              = GAM_PC_g_lNbSaveSlots + 1;
            GAM_PC_g_p_stSaveSlotHead->lSlotId = GAM_PC_g_lNbSaveSlots;
        }
    }

    strncpy(GAM_PC_g_p_stSaveSlotHead->szNameScore, GAM_g_szSlotNameWork, 3);
    memcpy(GAM_PC_g_p_stSaveSlotHead->szScoreTail, "\\", 2);
    return 1;
}

long __cdecl GAM_PC_fn_lCompareSaveSlotDates(char *pszDirA, char *pszDirB);

/* 0x4A7064 */
unsigned char __cdecl GAM_PC_fn_ucSortSaveSlotsByDate(void)
{
    char              szPathA[128];
    char              szPathB[128];
    char              szTmpName[12];
    char              szTmpScore[12];
    long              lPass;
    long              lIdx;
    long              lSlotId;
    GAM_tdstSaveSlot *p_stNodeB = NULL;
    GAM_tdstSaveSlot *p_stNodeA = NULL;
    int               bSwapped = 1;

    /* 0x410A8F */
    for (lPass = 0; lPass < GAM_PC_g_lNbSaveSlots && bSwapped; lPass++)
    {
        bSwapped = 0;
        for (lIdx = GAM_PC_g_lNbSaveSlots - 1; lIdx > lPass; lIdx--)
        {
            if (lIdx == GAM_PC_g_lNbSaveSlots - 1)
            {
                p_stNodeB = GAM_PC_g_p_stSaveSlotHead;
                p_stNodeA = p_stNodeB->pNext;
            }
            else
            {
                p_stNodeB = p_stNodeA;
                p_stNodeA = p_stNodeA->pNext;
            }
            sprintf(szPathA, "%s\\%s%i", FIL_PC_fn_szGetDirectoryOfSaveGame(), "Slot", (int)p_stNodeA->lSlotId);
            sprintf(szPathB, "%s\\%s%i", FIL_PC_fn_szGetDirectoryOfSaveGame(), "Slot", (int)p_stNodeB->lSlotId);
            if (GAM_PC_fn_lCompareSaveSlotDates(szPathA, szPathB) != 0)
            {
                bSwapped = 1;
                lSlotId = p_stNodeA->lSlotId;
                strcpy(szTmpName, p_stNodeA->szNameScore);
                strcpy(szTmpScore, p_stNodeA->szScoreTail);
                p_stNodeA->lSlotId = p_stNodeB->lSlotId;
                strcpy(p_stNodeA->szNameScore, p_stNodeB->szNameScore);
                p_stNodeB->lSlotId = lSlotId;
                strcpy(p_stNodeB->szNameScore, szTmpName);
                strcpy(p_stNodeB->szScoreTail, szTmpScore);
            }
        }
    }
    return 1;
}

/* 0x410C50 */
long __cdecl GAM_PC_fn_lCompareSaveSlotDates(char *pszDirA, char *pszDirB)
{
    struct _finddata_t stFindA;
    struct _finddata_t stFindB;
    char               szFileA[260];
    char               szFileB[260];
    intptr_t           hFindA;
    intptr_t           hFindB;
    long               lResult = 1;

    sprintf(szFileA, "%s\\General.sav", pszDirA);
    sprintf(szFileB, "%s\\General.sav", pszDirB);

    if (_access(szFileA, 0) == 0) {
        hFindA = _findfirst(szFileA, &stFindA);
    } else {
        hFindA = _findfirst(pszDirA, &stFindA);
        if (hFindA == -1)
            return -1;
        if ((stFindA.attrib & _A_RDONLY) == _A_RDONLY)
            _chmod(pszDirA, _S_IREAD | _S_IWRITE);
    }

    if (_access(szFileB, 0) == 0) {
        hFindB = _findfirst(szFileB, &stFindB);
    } else {
        hFindB = _findfirst(pszDirB, &stFindB);
        if (hFindB == -1) {
            _findclose(hFindA);
            return hFindB;
        }
    }

    if (!(difftime(stFindA.time_write, stFindB.time_write) > 0.0))
        lResult = 0;
    _findclose(hFindA);
    _findclose(hFindB);
    return lResult;
}

/* 0x00410DB0 */
char *__cdecl GAM_PC_fn_szFormatSaveSlotDate(long lSlotId)
{

    /* FIX(BUGS.md#20) */
    /* the date text is returned in it: static, not on the stack */
    static char        szDir[128];
    char               szFile[128];
    struct _finddata_t stFind;
    intptr_t           hFind;
    struct tm         *p_stTime;

    if (!(unsigned char)GAM_PC_fn_bBuildSaveSlotPath(szDir, lSlotId))
        return NULL;

    sprintf(szFile, "%s\\%s", szDir, "general.sav");
    hFind = _findfirst(szFile, &stFind);
    if (hFind == -1) {
        hFind = _findfirst(szDir, &stFind);
        if (hFind == -1)
            return NULL;
        if ((stFind.attrib & _A_RDONLY) == _A_RDONLY)
            _chmod(szDir, _S_IREAD | _S_IWRITE);
        p_stTime = localtime(&stFind.time_write);
    }
    else {
        if ((stFind.attrib & _A_RDONLY) == _A_RDONLY)
            _chmod(szDir, _S_IREAD | _S_IWRITE);
        p_stTime = localtime(&stFind.time_write);
    }

    sprintf(szDir, "%02i;%02i %i=%02i",
            p_stTime->tm_mday, p_stTime->tm_mon + 1,
            p_stTime->tm_hour, p_stTime->tm_min);
    _findclose(hFind);
    return szDir;
}

/* 0x00410EC0 */
unsigned char __cdecl GAM_PC_fn_ucIsSaveSlotPathValid(unsigned long ulSlotId)
{
    char szSlotPath[260];
    long lSlotNum;

    if ((ulSlotId >= 1) && (ulSlotId <= (unsigned long)GAM_PC_g_lNbSaveSlots)) {
        lSlotNum = GAM_PC_fn_lGetSaveSlotId((long)ulSlotId);
        sprintf(szSlotPath, "%s\\Slot%i", FIL_PC_fn_szGetDirectoryOfSaveGame(), (int)lSlotNum);
        return FIL_fn_bIsValidPath(szSlotPath);
    }
    return 0;
}

/* 0x00410F20 */
ACP_tdxBool __cdecl fn_bLoadGameFromSlot(unsigned long ulSlotId)
{
    char szHiddenPath[260];
    char szSlotPath[260];
    long lSlotNum;
    unsigned char ucResult;

    ucResult = 0;
    if (GAM_PC_fn_ucIsSaveSlotPathValid(ulSlotId)) {
        lSlotNum = GAM_PC_fn_lGetSaveSlotId((long)ulSlotId);
        sprintf(szSlotPath, "%s\\Slot%i", FIL_PC_fn_szGetDirectoryOfSaveGame(), (int)lSlotNum);
        strncpy(GAM_g_szSlotNameWork, fn_szRecupSlotName((long)ulSlotId), 3);
        sprintf(szHiddenPath, "%s\\%s", FIL_PC_fn_szGetDirectoryOfSaveGame(), GAM_PC_g_a_szSlotDirName[0]);
        if (GAM_PC_fn_bDeleteDirectoryTree(szHiddenPath)) {
            FIL_fn_bValidatePath(szHiddenPath, GAM_SS_pszEmptyPrefix);
            ucResult = (unsigned char)GAM_PC_fn_bCopyDirectoryTree(szSlotPath, szHiddenPath);
        }
    }
    GAM_g_ucSaveGameBeforeChangeLevel = 0;
    return ucResult;
}

/* 0x00410FF0 */
unsigned char __cdecl GAM_PC_fn_ucErasePrepSaveSlot(unsigned long ulSlotId)
{
    char szSlotPath[260];
    char szLastPath[260];
    GAM_tdstSaveSlot *p_stPrev;
    unsigned char ucResult;

    ucResult = 1;
    if (GAM_PC_fn_ucIsSaveSlotPathValid(ulSlotId)) {
        sprintf(szLastPath, "%s\\Slot%i", FIL_PC_fn_szGetDirectoryOfSaveGame(), (int)GAM_PC_g_lNbSaveSlots);
        if (GAM_PC_g_lNbSaveSlots != GAM_PC_fn_lGetSaveSlotId((long)ulSlotId)) {
            sprintf(szSlotPath, "%s\\Slot%i", FIL_PC_fn_szGetDirectoryOfSaveGame(),
                    (int)GAM_PC_fn_lGetSaveSlotId((long)ulSlotId));
            if (FIL_fn_bValidatePath(szSlotPath, GAM_SS_pszEmptyPrefix)) {
                GAM_PC_fn_bCopyDirectoryTree(szLastPath, szSlotPath);
            }
            p_stPrev = GAM_PC_g_p_stSaveSlotHead;
            while ((p_stPrev->pNext != NULL) && (p_stPrev->lSlotId != GAM_PC_g_lNbSaveSlots)) {
                p_stPrev = p_stPrev->pNext;
            }
            p_stPrev->lSlotId = GAM_PC_fn_lGetSaveSlotId((long)ulSlotId);
        }
        ucResult = FIL_fn_bDestroyFileOrDirectory(szLastPath);
    }
    return ucResult;
}

/* 0x004110E0 */
unsigned long __cdecl GAM_PC_fn_ulEraseSaveSlotDir(long lSlotIndex)
{
    long                 lWalk;
    GAM_tdstSaveSlot    *p_stNode;
    char                 szPath[260];
    unsigned long        ulResult;
    unsigned char        ucResult;

    p_stNode = GAM_PC_g_p_stSaveSlotHead;
    /* 0x4110FF */
    for (lWalk = 1; lWalk != lSlotIndex; lWalk++)
    {
        if (GAM_PC_g_ulSaveSlotCount2 == 0)
        {
            break;
        }
        p_stNode = p_stNode->pNext;
    }
    if ((unsigned char)GAM_PC_fn_bBuildSaveSlotPath(szPath, p_stNode->lSlotId) == 0)
    {
        return 0;
    }
    if (GAM_PC_fn_bDeleteDirectoryTree(szPath) == 0)
    {
        return 0;
    }
    if (FIL_fn_bValidatePath(szPath, GAM_SS_pszEmptyPrefix) == 0)
    {
        return 0;
    }
    ucResult = GAM_PC_fn_bDeleteSaveSlot(0);
    ulResult = ucResult;
    return ulResult;
}
