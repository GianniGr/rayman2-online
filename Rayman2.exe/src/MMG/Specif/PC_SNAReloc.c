#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "cpa_std.h"

#include "MMG/Specif/PC_SNAReloc.h"
#include "MMG/Specif/PC_SnaFile.h"
#include "MMG/CpaMmg.h"
#include "GAM.h"
#include "GAM/ErrGame.h"

#include "GLI/Specif/PC_Texture.h"
#include "FIL/Specif/PC_File.h"
#include "FIL/FIL_Pub.h"

#include "GLI/Init_Gli.h"
#include "GAM/Specif/PC_GameITF.h"

#include "GEO/MMGGEO.h"
#include "AI/AI_Erm.h"
#include "IPT/IPT.h"
#include "IPT/ErrIPT.h"
#include "TMP/ErmTmp.h"
#include "SNX/errSnd.h"
#include "FON/fonerm.h"
static tdstModuleBloc SNA_gs_aLoadList[10] = {
    { &g_ucGameModuleId,          1 },  /* 0x4A2028 */
    { &g_ucGEOModuleId,           2 },
    { &g_ucAIModuleId,            1 },
    { &g_ucGameModuleId,          0 },  /* 0x4A2040 */
    { &g_ucGEOModuleId,           1 },
    { &g_ucIPTModuleId,           0 },
    { &g_ucAIModuleId,            0 },
    { &g_ucFONModuleId,           0 },
    { &g_ucTMPModuleId,           0 },  /* 0x4A2068 */
    { &g_ucSndModuleId,           0 },
};
#define SNA_C_pLoadList0        (&SNA_gs_aLoadList[0])
#define SNA_C_pLoadList1        (&SNA_gs_aLoadList[3])
#define SNA_C_pLoadList2        (&SNA_gs_aLoadList[8])

#define SNA_p_vFreeAndNull(p)   TMP_fn_vFree((void **)(p))

#include "GLI/Memory.h"

#include "acp_opfi.h"
#include "MMG/Specif/PC_SNA.h"

#define SNA_C_szFmtFix     "%s\\Fix"
#define SNA_C_szFmtLevel   "%s\\%s\\%s"
#define SNA_C_szFmtCd      "%c\\\\%s"
#define SNA_C_szInsertCd   "Please insert the CD"
#define SNA_C_szExtRtb     ".rtb"
#define SNA_C_szExtRtp     ".rtp"
#define SNA_C_szExtRts     ".rts"
#define SNA_C_szExtRtt     ".rtt"
#define SNA_C_szExtRtl     ".rtl"
unsigned char __cdecl SNA_fn_bGetHandleToRelocationTableInBigFile(SNA_PC_tdstStream *_p_stFile);   /* 0x0044E8A0 */
#define SNA_p_iAskInsertCd(t, c, s) Erm_fn_iMessageBox((char *)(t), (char *)(c), (unsigned int)(s))

#define SNA_C_lRelocTableSize   2560
SNA_tdstFixInfo SNA_g_stFixInfo = { 0 };   /* 0x004B72F0 */
/* 0x4B7354 */
int SNA_g_bLoadListsSorted = 0;
SNA_PC_tdstGptTable *SNA_g_PTCRelocationTable = NULL;   /* 0x004B7358 */
/* 0x5121D6 */
unsigned char  g_bSaveLoadFix;
SNA_PC_tduLoadKey SNA_PC_g_uLoadKey;      /* 0x005116F0 */
unsigned long  SNA_g_dwNumberOfRelocationTableLoaded;         /* 0x005117C4 */
unsigned char g_a_bIsBlocRelocated[SNA_C_lRelocTableSize];    /* 0x005117E0 */
int           g_a_ulOffset[SNA_C_lRelocTableSize];    /* 0x005121E0 */

SNA_PC_tdhFile g_hPointersFile;   /* 0x005149BC */

static const char SNA_C_szModeRb[] = "rb";   /* 0x0049F75C */

#include "SND/sndtype.h"
#include "SND/snddef.h"
#include "SND/sndldbin.h"
FILE  *SNA_g_pSndFile;   /* 0x005149B8 */
#define SNA_p_pGetBinEvent(ulId) ((int)(intptr_t)SND_fn_pGetBinEvent((unsigned long)(ulId)))

extern char *SNA_PC_a_pszLevelFile[24];   /* 0x004A2090 */
char *SNA_PC_a_pszLevelFile[24] = {
    "LEVELS0.DAT", "MAP0.DAT", "TEXTURES0.DAT", "ANIMS0.DAT", "SOUNDS0.DAT", "MUSIC0.DAT",
    "GRAPHICS0.DAT", "MENU0.DAT", "LEVELS1.DAT", "MAP1.DAT", "TEXTURES1.DAT", "ANIMS1.DAT",
    "SOUNDS1.DAT", "MUSIC1.DAT", "GRAPHICS1.DAT", "MENU1.DAT", "LEVELS2.DAT", "MAP2.DAT",
    "TEXTURES2.DAT", "ANIMS2.DAT", "SOUNDS2.DAT", "MUSIC2.DAT", "GRAPHICS2.DAT", "MENU2.DAT"
};

unsigned long  SNA_PC_g_ulSelectorModulus;    /* 0x00511750 */
unsigned long  SNA_PC_g_ulCountModulus;       /* 0x005117B4 */
unsigned long  SNA_PC_g_ulUnitNumerator;      /* 0x005117B0 */
unsigned long  SNA_PC_g_ulUnitDenominator;    /* 0x005117C0 */
unsigned long  SNA_PC_g_ulOffsetMul;          /* 0x005117BC */
long           SNA_PC_g_lOffsetBase;          /* 0x00511754 */

struct SNA_PC_tdstRelocSlot_ * g_p_stNextPtrRelocInfo;
struct SNA_PC_tdstRelocSlot_ * g_p_stAfterLastPtrRelocInfo;

unsigned long g_ulChecksum;

HANDLE __cdecl SNA_fn_hGetOffSetInBigFileWithSinusHeader(DWORD *p_ulOffset);

/* 0x00492770 */
unsigned char __cdecl SNA_fn_bBigFileUsed(void)
{
    return 1;
}

/* 0x0044CD60 */
void __cdecl SNA_fn_xReadOpenGlobalPointersFile(char *_szPath)
{
    char a_cTemp[256];

    SNA_fn_vInitArrays();
    g_hPointersFile = SNA_fn_hOpenFile(_szPath, SNA_PC_C_ulAccessRead);
    if (g_hPointersFile == SNA_PC_C_hInvalidFile) {
        strcpy(a_cTemp, _szPath);
        sprintf(_szPath, SNA_C_szFmtCd, (int)g_cCDROM, a_cTemp);
        g_hPointersFile = SNA_fn_hOpenFile(_szPath, SNA_PC_C_ulAccessRead);
        while (g_hPointersFile == SNA_PC_C_hInvalidFile) {
            int iResponse = SNA_p_iAskInsertCd(SNA_C_szInsertCd,
                                               SNA_C_szInsertCd, MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL);
            if (iResponse == 2) {
                GLI_FatalExitOrSleep();
            }
            g_hPointersFile = SNA_fn_hOpenFile(_szPath, SNA_PC_C_ulAccessRead);
        }
        strcpy(_szPath, a_cTemp);
    }

    if (SNA_g_PTCRelocationTable != NULL) {
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    }
    SNA_g_PTCRelocationTable = NULL;
    SNA_g_PTCRelocationTable = SNA_fn_pLoadRelocationTable();

    g_p_stNextPtrRelocInfo    = SNA_g_PTCRelocationTable->d_stRecord[0].d_stSlot;
    g_p_stAfterLastPtrRelocInfo = SNA_g_PTCRelocationTable->d_stRecord[0].d_stSlot
                          + SNA_g_PTCRelocationTable->d_stRecord[0].ulNbSlots;

    VIG_fn_vAddToProgressBar(1);
}

/* 0x0044CEC0 */
void __cdecl SNA_fn_vCloseGlobalPointersFile(void)
{
    if (SNA_g_PTCRelocationTable != NULL) {
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    }
    SNA_g_PTCRelocationTable = NULL;
    SNA_fn_bCloseFile(g_hPointersFile);
    VIG_fn_vAddToProgressBar(1);
    g_p_stAfterLastPtrRelocInfo = NULL;
    g_p_stNextPtrRelocInfo    = NULL;
}

/* 0x0044CF10 */
void __cdecl SNA_fn_xReadOpenGlobalTextureFile(void)
{
    if (SNA_g_PTCRelocationTable != NULL) {
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    }
    SNA_g_PTCRelocationTable = NULL;
    SNA_g_PTCRelocationTable = SNA_fn_pLoadRelocationTable();

    g_p_stNextPtrRelocInfo    = SNA_g_PTCRelocationTable->d_stRecord[0].d_stSlot;
    g_p_stAfterLastPtrRelocInfo = SNA_g_PTCRelocationTable->d_stRecord[0].d_stSlot
                          + SNA_g_PTCRelocationTable->d_stRecord[0].ulNbSlots;
}

/* 0x0044CF60 */
void __cdecl SNA_fn_vCloseGlobalTextureFile(void)
{
    if (SNA_g_PTCRelocationTable != NULL) {
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    }
    SNA_g_PTCRelocationTable = NULL;
    g_p_stAfterLastPtrRelocInfo = NULL;
    g_p_stNextPtrRelocInfo    = NULL;
}

/* 0x0044CFA0 */
void __cdecl SNA_fn_vReadBlockInGlobalPointersFile(void *_p_vBuffer, unsigned long _dwBytes)
{
    SNA_fn_bReadFile(g_hPointersFile, _p_vBuffer, _dwBytes, &_dwBytes);
}

static __inline void SNA_PC_fn_vRelocatePointer(unsigned long *_p_ulPointer)
{
    unsigned char ucModule;
    unsigned char ucBlock;

    if (g_p_stNextPtrRelocInfo < g_p_stAfterLastPtrRelocInfo
        && *_p_ulPointer == g_p_stNextPtrRelocInfo->ulValue)
    {
        ucModule = g_p_stNextPtrRelocInfo->ucModule;
        ucBlock  = g_p_stNextPtrRelocInfo->ucBlock;
        if (g_a_bIsBlocRelocated[ucBlock + ucModule * 10])
            *_p_ulPointer += g_a_ulOffset[ucBlock + ucModule * 10];
        g_p_stNextPtrRelocInfo++;
    }
}

/* 0x0044CFC0 */
unsigned long __cdecl SNA_fn_vReadPointerFromGlobalPointersFile(void)
{
    unsigned long ulValue;

    SNA_fn_vReadBlockInGlobalPointersFile(&ulValue, 4);
    SNA_PC_fn_vRelocatePointer(&ulValue);
    return ulValue;
}

/* 0x0044D040 */
void __cdecl SNA_fn_vRelocateTexturePointer(unsigned long *_p_ulSlot)
{
    SNA_PC_fn_vRelocatePointer(_p_ulSlot);
}

/* 0x0044D0B0 */
void __cdecl SNA_fn_vReadStructureFromGlobalPointersFile(int *_p_iBuffer, unsigned int _uiBytes)
{
    unsigned long *p_ulCurrent;
    unsigned long *p_ulEnd;

    SNA_fn_vReadBlockInGlobalPointersFile(_p_iBuffer, _uiBytes);
    if (_uiBytes % 4 != 0)
    {
        char a_cPad[3];

        SNA_fn_vReadBlockInGlobalPointersFile(a_cPad, 4 - _uiBytes % 4);
    }
    p_ulEnd = (unsigned long *)_p_iBuffer + _uiBytes / 4;
    for (p_ulCurrent = (unsigned long *)_p_iBuffer; p_ulCurrent < p_ulEnd; p_ulCurrent++)
        SNA_PC_fn_vRelocatePointer(p_ulCurrent);
}

/* 0x0044D160 */
void __cdecl SNA_fn_vReadArrayFromGlobalPointersFile(int *_p_iBuffer, int _iCount,
                                          unsigned int _uiElemSize)
{
    if (_uiElemSize != 0 && _iCount != 0)
    {
        while (_iCount--)
        {
            SNA_fn_vReadStructureFromGlobalPointersFile(_p_iBuffer, _uiElemSize);
            _p_iBuffer = (int *)((char *)_p_iBuffer + _uiElemSize);
        }
    }
}

/* 0x0044D190 */
void __cdecl SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile(void *_p_vBuffer, int _iCount,
                                  unsigned int _uiElemSize)
{
    unsigned int  uiTotal = _uiElemSize * (unsigned int)_iCount;
    if (uiTotal != 0) {
        unsigned char a_ucPad[3];
        DWORD         dwPad;
        memset(a_ucPad, 0, 3);
        dwPad = uiTotal & 3;
        if (dwPad != 0)
            dwPad = 4 - dwPad;
        SNA_fn_vReadBlockInGlobalPointersFile(_p_vBuffer, uiTotal);
        SNA_fn_vReadBlockInGlobalPointersFile(a_ucPad, dwPad);
    }
}

/* 0x0044D1E0 */
void __cdecl SNA_fn_xReadOpenSoundTableFile(char *_szPath)
{
    char a_cTemp[256];

    SNA_fn_vInitArrays();
    SNA_g_pSndFile = fopen(_szPath, SNA_C_szModeRb);
    if (SNA_g_pSndFile == (FILE *)0) {
        strcpy(a_cTemp, _szPath);
        sprintf(_szPath, SNA_C_szFmtCd, (int)g_cCDROM, a_cTemp);
        SNA_g_pSndFile = fopen(_szPath, SNA_C_szModeRb);
        while (SNA_g_pSndFile == (FILE *)0) {
            int iResponse = SNA_p_iAskInsertCd(SNA_C_szInsertCd,
                                               SNA_C_szInsertCd, MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL);
            if (iResponse == 2) {
                GLI_FatalExitOrSleep();
            }
            SNA_g_pSndFile = fopen(_szPath, SNA_C_szModeRb);
        }
        strcpy(_szPath, a_cTemp);
    }

    if (SNA_g_PTCRelocationTable != NULL) {
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    }
    SNA_g_PTCRelocationTable = NULL;
    SNA_g_PTCRelocationTable = SNA_fn_pLoadRelocationTable();
}

/* 0x0044D2F0 */
void __cdecl SNA_fn_vReadAndUpdateSoundPointers(char *_szPath)
{
    SNA_PC_tdstRelocSlot *p_stSlot;
    int            iEvent;
    int           *p_iPtr;
    unsigned int   ulId;
    unsigned char  ucModule;
    unsigned char  ucBlock;

    p_stSlot = SNA_g_PTCRelocationTable->d_stRecord[0].d_stSlot;

    while (!feof(SNA_g_pSndFile)) {
        if (fread(&ulId, 4, 1, SNA_g_pSndFile) == 0
            || fread(&p_iPtr, 4, 1, SNA_g_pSndFile) == 0)
            break;
        iEvent = SNA_p_pGetBinEvent(ulId);
        ucModule = p_stSlot->ucModule;
        ucBlock  = p_stSlot->ucBlock;
        p_iPtr = (int *)((char *)p_iPtr + g_a_ulOffset[ucBlock + ucModule * 10]);
        p_stSlot++;
        *p_iPtr = iEvent;
    }
    fclose(SNA_g_pSndFile);
}

/* 0x0044D3A0 */
void __cdecl SNA_fn_vSortAnArray(tdstModuleBloc *_p_stArray, unsigned long _ulSize)
{
    tdstModuleBloc *p_stLast = _p_stArray + _ulSize - 1;
    tdstModuleBloc *p_stEnd = p_stLast + 1;
    tdstModuleBloc *p_stJ;
    tdstModuleBloc stTmp;

    for (; _p_stArray < p_stLast; _p_stArray++) {
        for (p_stJ = _p_stArray + 1; p_stJ < p_stEnd; p_stJ++) {
            if (*_p_stArray->p_ucModuleId > *p_stJ->p_ucModuleId ||
                (*_p_stArray->p_ucModuleId == *p_stJ->p_ucModuleId && _p_stArray->ucBlockId > p_stJ->ucBlockId)) {
                stTmp = *_p_stArray;
                *_p_stArray = *p_stJ;
                *p_stJ = stTmp;
            }
        }
    }
}

/* 0x0044D410 */
void SNA_fn_vSetSaveLoadFix(void)
{
    g_bSaveLoadFix = 1;
}

void __cdecl SNA_fn_vSetSaveLoadLevel(void)
{
    g_bSaveLoadFix = 0;
}

/* 0x0044D430 */
unsigned long __cdecl SNA_fn_bLoadThisModuleBloc(unsigned char _ucModuleId,
                                                unsigned char _ucBlockId)
{
    tdstModuleBloc *p_stBegin;
    tdstModuleBloc *p_stEnd;

    if (g_bSaveLoadFix != 0) {
        p_stBegin = SNA_C_pLoadList1;
        p_stEnd   = SNA_C_pLoadList2;
    } else {
        p_stBegin = SNA_C_pLoadList0;
        p_stEnd   = SNA_C_pLoadList1;
    }

    while (p_stBegin < p_stEnd && _ucModuleId > *p_stBegin->p_ucModuleId)
        p_stBegin++;
    while (p_stBegin < p_stEnd && _ucModuleId == *p_stBegin->p_ucModuleId) {
        if (_ucBlockId == p_stBegin->ucBlockId)
            return 1;
        p_stBegin++;
    }
    return 0;
}

/* 0x0044D4A0 */
void __cdecl SNA_fn_vInitArrays(void)
{
    if (SNA_g_bLoadListsSorted == 0) {
        SNA_fn_vSortAnArray(SNA_C_pLoadList1, 5);
        SNA_fn_vSortAnArray(SNA_C_pLoadList0, 3);
        SNA_fn_vSortAnArray(SNA_C_pLoadList2, 2);
        SNA_g_bLoadListsSorted = 1;
    }
}

/* 0x0044D4F0 */
int __cdecl SNA_fn_bReadAllMemoryBlocks(char *_szFile)
{
    SNA_PC_tdstStream stStream;
    tdstBlockInfo     stBlockInfo;
    unsigned long     ulNbBytesRead;
    char              a_cTemp[256];
    unsigned char     ucOk;
    unsigned char     ucModule;
    unsigned char     ucBlock;
    unsigned char     ucTargetBlock;
    unsigned char     ucTargetModule;
    unsigned long     ulRead;
    unsigned long     i;
    unsigned long     j;
    /* the file's 4-byte values, addresses among them (a pointer has 8 bytes on the 64-bit
       targets, long as well on x86_64 Linux) */
    unsigned int      ulBeginBlock;
    unsigned int      ulEndBlock;
    unsigned int      ulFirstFree;
    unsigned int      ulMaxMem;
    unsigned int      ulSize;
    unsigned int     *p_ulPointer;

    SNA_fn_vInitArrays();

    ucOk = SNA_fn_bFOpen(_szFile, 2, 3, &stStream);
    if (ucOk == 0) {
        strcpy(a_cTemp, _szFile);
        sprintf(_szFile, SNA_C_szFmtCd, (int)g_cCDROM, a_cTemp);
        ucOk = SNA_fn_bFOpen(_szFile, 2, 3, &stStream);
        while (ucOk == 0) {
            int iResponse = SNA_p_iAskInsertCd(SNA_C_szInsertCd,
                                               SNA_C_szInsertCd, MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL);
            if (iResponse == 2) {
                GLI_FatalExitOrSleep();
            }
            ucOk = SNA_fn_bFOpen(_szFile, 2, 3, &stStream);
        }
        strcpy(_szFile, a_cTemp);
    }
    if (!ucOk)
        return 0;

    stStream.ulValid = SNA_fn_bReadFile(stStream.hFile, &stStream.uKey.ulState, 4, &ulNbBytesRead);

    if (SNA_g_PTCRelocationTable != NULL) {
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    }
    SNA_g_PTCRelocationTable = NULL;
    SNA_g_PTCRelocationTable = SNA_fn_pLoadRelocationTable();
    VIG_fn_vAddToProgressBar(1);

    while (stStream.ulValid)
    {
        ulRead = SNA_fn_ulFRead(&ucModule, 1, 1, &stStream);
        if (ulRead == 0)
            break;
        SNA_fn_ulFRead(&ucBlock, 1, 1, &stStream);
        SNA_fn_ulFRead(&ulRead, 1, 1, &stStream);
        Mmg_fn_vGiveInformationBlock(ucModule, ucBlock, &stBlockInfo);
        g_a_bIsBlocRelocated[ucBlock + ucModule * 10] = 0;
        SNA_fn_ulFRead(&ulBeginBlock, 4, 1, &stStream);
        if ((unsigned int)(size_t)stBlockInfo.p_cBeginBlock != ulBeginBlock)
        {
            g_a_bIsBlocRelocated[ucBlock + ucModule * 10] = 1;
            g_a_ulOffset[ucBlock + ucModule * 10] = (unsigned int)(size_t)stBlockInfo.p_cBeginBlock - ulBeginBlock;
        }
        else
            g_a_ulOffset[ucBlock + ucModule * 10] = 0;

        if (ulBeginBlock != (unsigned int)(size_t)C_p_cBlockNotValidKey)
        {

            SNA_fn_ulFRead(&ulEndBlock, 4, 1, &stStream);
            SNA_fn_ulFRead(&ulFirstFree, 4, 1, &stStream);
            SNA_fn_ulFRead(&ulMaxMem, 4, 1, &stStream);
            SNA_fn_ulFRead(&ulSize, 4, 1, &stStream);

            if (SNA_fn_bLoadThisModuleBloc(ucModule, ucBlock) && ulSize > 0)
            {
                stBlockInfo.p_cMaxMem = (char *)(size_t)ulMaxMem + g_a_ulOffset[ucBlock + ucModule * 10];
                if (ulFirstFree != 0xFFFFFFFF)
                    stBlockInfo.p_cFirstFree = (char *)(size_t)ulFirstFree + g_a_ulOffset[ucBlock + ucModule * 10];
                SNA_fn_ulFRead(stBlockInfo.p_cBeginBlock, 1, ulSize, &stStream);
                Mmg_fn_vSaveInformationBlock(ucModule, ucBlock, &stBlockInfo);
                VIG_fn_vAddToProgressBar(1);

                i = 0;
                while (i < SNA_g_PTCRelocationTable->ucNbRecords
                       && (SNA_g_PTCRelocationTable->d_stRecord[i].ucModule != ucModule
                           || SNA_g_PTCRelocationTable->d_stRecord[i].ucBlock != ucBlock))
                    i++;
                if (i < SNA_g_PTCRelocationTable->ucNbRecords)
                {
                    for (j = 0; j < SNA_g_PTCRelocationTable->d_stRecord[i].ulNbSlots; j++)
                    {
                        ucTargetModule = SNA_g_PTCRelocationTable->d_stRecord[i].d_stSlot[j].ucModule;
                        ucTargetBlock = SNA_g_PTCRelocationTable->d_stRecord[i].d_stSlot[j].ucBlock;
                        p_ulPointer = (unsigned int *)(size_t)(unsigned int)(g_a_bIsBlocRelocated[ucBlock + ucModule * 10]
                            ? SNA_g_PTCRelocationTable->d_stRecord[i].d_stSlot[j].ulValue
                              + g_a_ulOffset[ucBlock + ucModule * 10]
                            : SNA_g_PTCRelocationTable->d_stRecord[i].d_stSlot[j].ulValue);
                        if (ucTargetModule == g_ucTMPModuleId)
                            *p_ulPointer = 0;
                        else if (ucTargetModule != 0xFF)
                            *p_ulPointer += g_a_ulOffset[ucTargetBlock + ucTargetModule * 10];
                    }
                    VIG_fn_vAddToProgressBar(1);
                }
            }
            else if (ulSize > 0)
                SNA_fn_bFseek(&stStream, ulSize, 1);
        }
    }

    if (SNA_g_PTCRelocationTable != NULL) {
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    }
    SNA_g_PTCRelocationTable = NULL;

    SNA_fn_bFClose(&stStream);
    return 1;
}

/* 0x0044D990 */
unsigned char __cdecl SNA_fn_bGetHandleToRelocationTable(void *_p_stFile)
{
    char        a_cPath[256];
    char        a_cTemp[256];
    char       *p_cName;
    char       *p_cDollar;
    BOOL        bOk;

    if (SNA_g_ucNextRelocationTableToLoad == 0xFFu) {
        sprintf(a_cPath, SNA_C_szFmtFix, fn_szGetLevelsDataPath());
    } else {
        if (SNA_fn_bBigFileUsed() && SNA_fn_bGetHandleToRelocationTableInBigFile(_p_stFile)) {
            return 1;
        }
        p_cName   = g_stEngineStructure.a_szLevelName[SNA_g_ucNextRelocationTableToLoad];
        p_cDollar = strchr(p_cName, '$');
        if (p_cDollar != (char *)0) {
            *p_cDollar = '\0';
        }
        sprintf(a_cPath, SNA_C_szFmtLevel, fn_szGetLevelsDataPath(), p_cName, p_cName);
        if (p_cDollar != (char *)0) {
            *p_cDollar = '$';
        }
    }

    /* 0x44DBCC */
    switch (SNA_PC_g_ucNextRelocationTableKind) {
    case 0: strcat(a_cPath, SNA_C_szExtRtb); break;
    case 1: strcat(a_cPath, SNA_C_szExtRtp); break;
    case 3: strcat(a_cPath, SNA_C_szExtRtt); break;
    case 2: strcat(a_cPath, SNA_C_szExtRts); break;
    case 4: strcat(a_cPath, SNA_C_szExtRtl); break;
    }

    bOk = SNA_fn_bFOpen(a_cPath, 2, 0, _p_stFile);
    if (bOk == 0) {
        strcpy(a_cTemp, a_cPath);
        sprintf(a_cPath, SNA_C_szFmtCd, (int)g_cCDROM, a_cTemp);
        bOk = SNA_fn_bFOpen(a_cPath, 2, 0, _p_stFile);
        while (bOk == 0) {
            int iResponse = SNA_p_iAskInsertCd(SNA_C_szInsertCd,
                                               SNA_C_szInsertCd, MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL);
            if (iResponse == 2) {
                GLI_FatalExitOrSleep();
            }
            bOk = SNA_fn_bFOpen(a_cPath, 2, 0, _p_stFile);
        }
        strcpy(a_cPath, a_cTemp);
    }

    return (unsigned char)bOk;
}

/* 0x0044DBE0 */
unsigned char __cdecl SNA_fn_ucGetLevelID(char *szName)
{
    unsigned int uLen;
    unsigned int uIdx;

    uIdx = g_stEngineStructure.ucNumberOfLevels;
    uLen = strlen(szName);
    while (uIdx--)
    {
        if (_strnicmp(szName, g_stEngineStructure.a_szLevelName[uIdx], uLen) == 0)
            return (unsigned char)uIdx;
    }
    return 0xff;
}

/* 0x0044DC40 */
SNA_PC_tdstGptTable *__cdecl SNA_fn_pLoadRelocationTable(void)
{
    SNA_PC_tdstStream stStream;
    SNA_PC_tdstGptTable  *p_stHead;
    SNA_PC_tdstGptRecord *d_stRecords;
    SNA_PC_tdstRelocSlot *d_stSlots;
    unsigned char  ucCount;
    unsigned char  ucModule     = 0xF0;
    unsigned char  ucBlock      = 0xF0;
    unsigned char  ucModulePrev;
    unsigned char  ucBlockPrev;
    unsigned char  ucCounter;
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    unsigned int   ulPtrCount;

    SNA_fn_vInitArrays();
    if (SNA_fn_bGetHandleToRelocationTable(&stStream) == 0) {
        return NULL;
    }

    SNA_fn_ulFRead(&ucCount, 1, 1, &stStream);

    p_stHead              = (SNA_PC_tdstGptTable *)TMP_fnp_vMalloc(sizeof(SNA_PC_tdstGptTable));
    p_stHead->ucNbRecords = ucCount;
    d_stRecords = (SNA_PC_tdstGptRecord *)TMP_fnp_vMalloc((ucCount & 0xFFu) * sizeof(SNA_PC_tdstGptRecord));
    p_stHead->d_stRecord  = d_stRecords;

    SNA_fn_ulFRead(&g_ulChecksum, 4, 1, &stStream);

    ucCounter = 0;
    while (ucCounter < ucCount) {
        ucModulePrev = ucModule;
        ucBlockPrev  = ucBlock;
        SNA_fn_ulFRead(&ucModule, 1, 1, &stStream);
        SNA_fn_ulFRead(&ucBlock, 1, 1, &stStream);
        if (ucModule == ucModulePrev && ucBlock == ucBlockPrev) {
            p_stHead->ucNbRecords -= 1;
            break;
        }
        SNA_fn_ulFRead(&ulPtrCount, 4, 1, &stStream);
        if (ulPtrCount != 0) {
            d_stSlots = (SNA_PC_tdstRelocSlot *)TMP_fnp_vMalloc(ulPtrCount * sizeof(SNA_PC_tdstRelocSlot));
            SNA_fn_ulFRead(d_stSlots, ulPtrCount * sizeof(SNA_PC_tdstRelocSlot), 1, &stStream);
        } else {
            d_stSlots = NULL;
        }
        d_stRecords[ucCounter].ucModule  = ucModule;
        d_stRecords[ucCounter].ucBlock   = ucBlock;
        d_stRecords[ucCounter].ulNbSlots = ulPtrCount;
        d_stRecords[ucCounter].d_stSlot  = d_stSlots;
        ucCounter++;
    }

    SNA_fn_bFClose(&stStream);
    return p_stHead;
}

/* 0x0044DDE0 */
void __cdecl SNA_fn_pFreeRelocationTable(SNA_PC_tdstGptTable *_p_stGpt)
{
    SNA_PC_tdstGptRecord *d_stRecArray;
    unsigned char ucI;

    if (_p_stGpt != NULL) {
        d_stRecArray = _p_stGpt->d_stRecord;
        ucI      = 0;
        if (_p_stGpt->ucNbRecords > 0) {
            do {

                SNA_PC_tdstRelocSlot **p_d_stSlots = &d_stRecArray[ucI].d_stSlot;
                if (*p_d_stSlots != NULL) {
                    SNA_p_vFreeAndNull(p_d_stSlots);
                }
                ucI++;
            } while (ucI < _p_stGpt->ucNbRecords);
        }
        SNA_p_vFreeAndNull(&d_stRecArray);
        SNA_p_vFreeAndNull(&_p_stGpt);
    }
}

/* Copy protection removed: LEVELS0.DAT is read from the data directory (no CD drive letter, no
   code-pool stubs). Its header carries the selector math of the embedded relocation tables. */
static const char C_szFmtLevels[] = "%s\\%s";

void __cdecl SNA_PC_vVerifyCdLevelsFile(void)
{
    char           a_cPath[0x108];
    SNA_PC_tdhFile hFile;
    unsigned long  ulRead;
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    unsigned int   ulWord;
    unsigned int   a_ulHdr[4];
    unsigned int   a_ulValue[8];
    long           i;

    if (SNA_fn_bBigFileUsed() == 0) {
        return;
    }
    sprintf(a_cPath, C_szFmtLevels, fn_szGetLevelsDataPath(), SNA_PC_a_pszLevelFile[0]);
    hFile = SNA_fn_hOpenFile(a_cPath, SNA_PC_C_ulAccessRead);
    if (hFile == SNA_PC_C_hInvalidFile) {
        return;
    }

    /* eight header words, each (word - a) ^ b with a += c, b += d after every word */
    SNA_fn_bReadFile(hFile, a_ulHdr, 0x10, &ulRead);
    for (i = 0; i < 8; i++) {
        SNA_fn_bReadFile(hFile, &ulWord, 4, &ulRead);
        a_ulValue[i] = (ulWord - a_ulHdr[0]) ^ a_ulHdr[1];
        a_ulHdr[0] += a_ulHdr[2];
        a_ulHdr[1] += a_ulHdr[3];
    }
    SNA_PC_g_ulUnitNumerator   = a_ulValue[1];
    SNA_PC_g_ulSelectorModulus = a_ulValue[2] >> 2;
    SNA_PC_g_ulCountModulus    = a_ulValue[4];
    SNA_PC_g_ulUnitDenominator = a_ulValue[5];
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    SNA_PC_g_lOffsetBase       = (long)(int)a_ulValue[6];
    SNA_PC_g_ulOffsetMul       = a_ulValue[7];
    SNA_fn_bCloseFile(hFile);
}

unsigned char __cdecl SNA_fn_bGetHandleToRelocationTableInBigFile(SNA_PC_tdstStream *_p_stFile)
{
    SNA_PC_tdhFile hFile;
    DWORD          ulOffset;   /* the declaration's type (SNA_fn_hGetOffSetInBigFileWithSinusHeader) */
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    unsigned int   ulWord;
    unsigned int   ulX;
    unsigned int   ulPos;

    hFile = SNA_fn_hGetOffSetInBigFileWithSinusHeader(&ulOffset);
    if (hFile == SNA_PC_C_hInvalidFile) {
        return 0;
    }
    SNA_fn_ulSeekFile(hFile, (long)ulOffset, SNA_PC_C_ulSeekBegin);

    SNA_fn_vInitFile(6, _p_stFile);
    SNA_PC_g_uLoadKey.a_ucByte[3] = (unsigned char)~SNA_PC_g_uLoadKey.a_ucByte[2];
    ulX   = SNA_PC_g_uLoadKey.ulKey ^ 0x75bd924u;
    ulPos = ulX * 0x41a7u - 0x7fffffffu * (ulX / 0x1f31du);
    _p_stFile->uKey.ulState = ulPos;
    _p_stFile->hFile = hFile;
    _p_stFile->ulValid = 1;
    SNA_fn_ulFRead(&ulWord, 4, 1, _p_stFile);   /* table state word: only the protection actors read it */
    return 1;
}

HANDLE __cdecl SNA_fn_hGetOffSetInBigFileWithSinusHeader(DWORD *p_ulOffset)
{
    char           a_cPath[0x104];
    SNA_PC_tdhFile hFile;
    unsigned long  ulRead;
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    unsigned int   ulWord;
    unsigned int   a_ulHdr[4];
    unsigned long  ulCount;
    unsigned long  ulKind;
    unsigned long  ulN;
    __int64        i64Ival;
    unsigned long  i;
    long           lPos;
    double         dAcc;
    double         dSin;
    double         dIp;
    double         dFrac;
    double         dFloor1;
    double         dFloor2;

    sprintf(a_cPath, C_szFmtLevels, fn_szGetLevelsDataPath(), SNA_PC_a_pszLevelFile[0]);
    hFile = SNA_fn_hOpenFile(a_cPath, SNA_PC_C_ulAccessRead);
    if (hFile == SNA_PC_C_hInvalidFile) {
        return hFile;
    }

    /* load key: [0] level, [1] table kind, [2] copy selector (always 0: first copy) */
    ulN = (unsigned long)SNA_PC_g_uLoadKey.a_ucByte[0] % SNA_PC_g_ulSelectorModulus;
    ulKind = (unsigned long)SNA_PC_g_uLoadKey.a_ucByte[1] & 3;
    SNA_PC_g_uLoadKey.a_ucByte[0] = (unsigned char)ulN;
    SNA_PC_g_uLoadKey.a_ucByte[1] = (unsigned char)ulKind;
    ulCount = ulN * 4 + ulKind;

    ulN = (unsigned long)SNA_PC_g_uLoadKey.a_ucByte[2] % SNA_PC_g_ulCountModulus;
    SNA_PC_g_uLoadKey.a_ucByte[2] = (unsigned char)ulN;
    dAcc = 1.06913;
    for (i = 0; i < ulN; i++) {
        dSin = sin((double)i * (double)i * 1.69314);
        dAcc = (dAcc - fabs(dSin) * -0.69314) - -0.52658;
    }
    dFrac = modf(dAcc, &dIp);
    dFloor1 = floor(dFrac * 1000000.0);
    i64Ival = (__int64)SNA_PC_g_ulUnitNumerator;
    dFloor2 = floor((double)i64Ival * (dFloor1 * 1e-6));
    lPos = (long)dFloor2 * (long)SNA_PC_g_ulOffsetMul + SNA_PC_g_lOffsetBase;

    SNA_fn_ulSeekFile(hFile, lPos, SNA_PC_C_ulSeekBegin);
    SNA_fn_bReadFile(hFile, a_ulHdr, 0x10, &ulRead);
    a_ulHdr[0] += a_ulHdr[2] * ulCount;
    a_ulHdr[1] += a_ulHdr[3] * ulCount;
    SNA_fn_ulSeekFile(hFile, (long)(ulCount * 4), SNA_PC_C_ulSeekCurrent);
    SNA_fn_bReadFile(hFile, &ulWord, 4, &ulRead);
    *p_ulOffset = (ulWord - a_ulHdr[0]) ^ a_ulHdr[1];

    /* The CD split this stream into files of (ulUnitNumerator / ulUnitDenominator) << 11 bytes
       (SNA_PC_a_pszLevelFile) and read the table from a randomly chosen one of them. LEVELS0.DAT
       holds the whole stream, so the table is read there at its full offset. */
    return hFile;
}
