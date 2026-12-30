/*
 =======================================================================================
  Name        : SNA_wide.c
  Description : level data for targets with wide pointers: the 32-bit images of the level
                data blocks and their pointer slots, read at their retail layout
                (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data")

  The .sna files hold the blocks of the modules' memory as the game was saved, with 32-bit
  pointers; their relocation tables (SNA_fn_pLoadRelocationTable) name every pointer slot of a block
  and the block its target lies in. SNA_fn_bReadAllMemoryBlocks copies the blocks into the
  modules' memory and moves each slot by its target block's delta. Here the blocks stay as the
  file holds them: a pointer is read as the address it was written for (its source address),
  and the per-module loaders build their native objects from the source addresses, as the
  original engine's non-PC targets build theirs from their own data. Each slot read is marked,
  so the coverage check counts the slots no loader reached yet.
  The .gpt streams are read the same way: the engine reads them in its own order, a dword at a
  time, and a dword is a pointer when it equals the next value of the stream's table.
  A file names the base it was written for of every block, its own and the fix's; the engine
  moves a pointer by the delta of its target block from the last file's header (a level may
  have been written with the fix's blocks elsewhere). Here such a pointer is moved to the
  address of the image kept (gs_a_a_lAlias).
  Memory: the C runtime's heap, from one load of a block to the next (the fix's for the run).
 =======================================================================================
 */

#include <stdlib.h>
#include <string.h>

#include "MMG/Specif/PC_SNA.h"
#include "MMG/Specif/PC_SnaFile.h"
#include "MMG/Specif/PC_SNAReloc.h"
#include "MMG/SNA_wide.h"
#include "GLI/GLI_hwdrv.h"
#include "MMG/Specif/PC_Init.h"
#include "SND/snddef.h"
#include "SND/SND.h"
#include "SND/sndres.h"
#include "SND/sndevent.h"
#include "SND/sndldbin.h"

extern void __cdecl Mmg_fn_vGiveInformationBlock(unsigned char ucModuleId, unsigned char ucBlockId,
                                                 tdstBlockInfo *p_stMyBlockInfo);

/* the module whose slots relocate to NULL (SNA_reloc.c, SNA_g_ucRelocNull) */
extern unsigned char g_ucTMPModuleId;

#define C_lMaxBlocks        16      /* fix 5, level 3 */
#define C_ucNoTarget        0xFF    /* a slot the engine leaves as it is (SNA_fn_bReadAllMemoryBlocks) */
#define C_lNbBlockIds       (0x100 * 10)    /* module * 10 + block, as SNA_C_pRelocDelta */
#define C_lAliasFix         0
#define C_lAliasLevel       1
/* a native object's header: the list link, the source and the size, rounded to 16 bytes (the C
   runtime's alignment) */
#define C_ulNativeHeader    ((sizeof(void *) + 2 * sizeof(unsigned long) + 15) & ~(size_t)15)

/* A slot of a block: its address and its target's block */
typedef struct tdstSlot_
{
    unsigned long ulAddress;
    unsigned char ucModule;
    unsigned char ucBlock;
} tdstSlot;

typedef struct tdstBlock_
{
    unsigned char  ucModule;
    unsigned char  ucBlock;
    unsigned long  ulBase;
    unsigned long  ulSize;
    unsigned char *d_ucData;
    tdstSlot      *d_stSlot;        /* sorted by address */
    unsigned long  ulNbSlots;
    unsigned char *d_ucReached;     /* a bit per slot */
    unsigned long  ulNotSlot;
    unsigned long  ulWrongTarget;
    unsigned char  bFix;            /* loaded with the fix's key */
    unsigned char *p_ucEngine;      /* where SNA_fn_bReadAllMemoryBlocks put the block */
    void          *p_vNatives;      /* the native objects built from it: a list of allocations */
} tdstBlock;

typedef struct tdstMemo_
{
    SNA_tdxWideAddress xAddress;
    unsigned long      ulKind;      /* 0: free */
    void              *p_vNative;
} tdstMemo;

static tdstBlock gs_a_stBlock[C_lMaxBlocks];
static long gs_lNbBlocks;

/* per file (the fix's, the level's): for a target block, the image's base minus the base the
   file was written for */
static long gs_a_a_lAlias[2][C_lNbBlockIds];

static tdstMemo *gs_d_stMemo;       /* open addressing */
static unsigned long gs_ulMemoSize; /* a power of 2 */
static unsigned long gs_ulMemoCount;

/* the .gpt stream */
static unsigned char *gs_d_ucGpt;
static unsigned long gs_ulGptSize;
static unsigned long gs_ulGptPos;
static SNA_PC_tdstGptTable *gs_p_stGptTable;
static SNA_PC_tdstRelocSlot *gs_p_stGptCursor;
static SNA_PC_tdstRelocSlot *gs_p_stGptEnd;
static unsigned long gs_ulGptSlots;
static unsigned long gs_ulGptReached;
static unsigned long gs_ulGptStreams;
static unsigned long gs_ulGptBad;
static unsigned char gs_bGptFix;

/* the sound tables (.snd, key kind 2), the fix's and the level's (C_lAliasFix, C_lAliasLevel):
   the slots a sound event is written to, with its bank id */
typedef struct tdstSoundSlot_
{
    unsigned long ulAddress;
    unsigned long ulBinId;
} tdstSoundSlot;

typedef struct tdstSoundTable_
{
    tdstSoundSlot *d_stSlot;        /* sorted by address */
    unsigned long  ulNbSlots;
    unsigned char *d_ucReached;     /* a bit per slot */
    unsigned long  ulBad;           /* pairs the .rts table does not name */
} tdstSoundTable;

/* a native field set from a sound slot, for the x86 check after the engine's .snd */
typedef struct tdstSoundField_
{
    void              *p_vField;
    SNA_tdxWideAddress xSlot;
} tdstSoundField;

static tdstSoundTable gs_a_stSound[2];
static unsigned long gs_ulSoundNotSlot;
static tdstSoundField *gs_d_stSoundField;
static unsigned long gs_ulNbSoundFields;
static unsigned long gs_ulMaxSoundFields;

static unsigned long fn_ulGet32(const unsigned char *p_ucData)
{
    return (unsigned long)p_ucData[0] | ((unsigned long)p_ucData[1] << 8)
         | ((unsigned long)p_ucData[2] << 16) | ((unsigned long)p_ucData[3] << 24);
}

/*----------------------------------------------------------------------------------------*/
/* blocks                                                                                  */
/*----------------------------------------------------------------------------------------*/

static int fn_iCompareSlots(const void *p_vA, const void *p_vB)
{
    unsigned long ulA = ((const tdstSlot *)p_vA)->ulAddress;
    unsigned long ulB = ((const tdstSlot *)p_vB)->ulAddress;

    return ulA < ulB ? -1 : ulA > ulB;
}

static tdstBlock *fn_p_stBlockOf(SNA_tdxWideAddress xAddress)
{
    long lBlock;

    for (lBlock = 0; lBlock < gs_lNbBlocks; lBlock++)
    {
        if (xAddress - gs_a_stBlock[lBlock].ulBase < gs_a_stBlock[lBlock].ulSize)
            return &gs_a_stBlock[lBlock];
    }
    return NULL;
}

static tdstBlock *fn_p_stFindBlock(unsigned char ucModule, unsigned char ucBlock)
{
    long lBlock;

    for (lBlock = 0; lBlock < gs_lNbBlocks; lBlock++)
    {
        if (gs_a_stBlock[lBlock].ucModule == ucModule && gs_a_stBlock[lBlock].ucBlock == ucBlock)
            return &gs_a_stBlock[lBlock];
    }
    return NULL;
}

/* a pointer value as the engine relocates it: moved by its target block's alias */
static unsigned long fn_ulAliased(unsigned long ulValue, unsigned char ucModule, unsigned char ucBlock,
                                  unsigned char bFix)
{
    if (ulValue == 0 || ucModule == C_ucNoTarget)
        return ulValue;
    return (ulValue + (unsigned long)gs_a_a_lAlias[bFix ? C_lAliasFix : C_lAliasLevel][ucModule * 10 + ucBlock])
           & 0xFFFFFFFFUL;
}

static void fn_vFreeBlock(tdstBlock *p_stBlock)
{
    void *p_vNext;

    /* the GPU twins of the block's elements go with them (GLI/GLI_hwdrv.c) */
    if (p_stBlock->ulSize != 0)
        GLI_fn_vHwForgetRange(p_stBlock->ulBase, p_stBlock->ulSize);
    while (p_stBlock->p_vNatives != NULL)
    {
        p_vNext = *(void **)p_stBlock->p_vNatives;
        free(p_stBlock->p_vNatives);
        p_stBlock->p_vNatives = p_vNext;
    }
    free(p_stBlock->d_ucData);
    free(p_stBlock->d_stSlot);
    free(p_stBlock->d_ucReached);
    memset(p_stBlock, 0, sizeof(tdstBlock));
}

/* the memo's objects built from a block's range are the block's no more */
static void fn_vForgetRange(unsigned long ulBase, unsigned long ulSize)
{
    unsigned long ulIndex;
    tdstMemo *d_stOld = gs_d_stMemo;
    unsigned long ulOldSize = gs_ulMemoSize;

    if (d_stOld == NULL)
        return;
    gs_d_stMemo = NULL;
    gs_ulMemoSize = 0;
    gs_ulMemoCount = 0;
    for (ulIndex = 0; ulIndex < ulOldSize; ulIndex++)
    {
        if (d_stOld[ulIndex].ulKind != 0 && d_stOld[ulIndex].xAddress - ulBase >= ulSize)
            SNA_fn_bWideRemember(d_stOld[ulIndex].xAddress, d_stOld[ulIndex].ulKind, d_stOld[ulIndex].p_vNative);
    }
    free(d_stOld);
}

static tdstBlock *fn_p_stNewBlock(unsigned char ucModule, unsigned char ucBlock)
{
    long lBlock;
    tdstBlock *p_stBlock;

    for (lBlock = 0; lBlock < gs_lNbBlocks; lBlock++)
    {
        p_stBlock = &gs_a_stBlock[lBlock];
        if (p_stBlock->ucModule == ucModule && p_stBlock->ucBlock == ucBlock)
        {
            fn_vForgetRange(p_stBlock->ulBase, p_stBlock->ulSize);
            fn_vFreeBlock(p_stBlock);
            p_stBlock->ucModule = ucModule;
            p_stBlock->ucBlock = ucBlock;
            return p_stBlock;
        }
    }
    if (gs_lNbBlocks == C_lMaxBlocks)
        return NULL;
    p_stBlock = &gs_a_stBlock[gs_lNbBlocks++];
    p_stBlock->ucModule = ucModule;
    p_stBlock->ucBlock = ucBlock;
    return p_stBlock;
}

/* the block's slots from its table record (none when the table has no record for it) */
static unsigned char fn_bTakeSlots(tdstBlock *p_stBlock, SNA_PC_tdstGptTable *p_stTable)
{
    SNA_PC_tdstGptRecord *p_stRecord = NULL;
    unsigned long ulSlot;
    unsigned int uiRecord;

    for (uiRecord = 0; p_stTable != NULL && uiRecord < p_stTable->ucNbRecords; uiRecord++)
    {
        if (p_stTable->d_stRecord[uiRecord].ucModule == p_stBlock->ucModule
            && p_stTable->d_stRecord[uiRecord].ucBlock == p_stBlock->ucBlock)
        {
            p_stRecord = &p_stTable->d_stRecord[uiRecord];
            break;
        }
    }
    if (p_stRecord == NULL || p_stRecord->ulNbSlots == 0)
        return 1;
    p_stBlock->ulNbSlots = p_stRecord->ulNbSlots;
    p_stBlock->d_stSlot = (tdstSlot *)malloc(p_stBlock->ulNbSlots * sizeof(tdstSlot));
    p_stBlock->d_ucReached = (unsigned char *)calloc(p_stBlock->ulNbSlots / 8 + 1, 1);
    if (p_stBlock->d_stSlot == NULL || p_stBlock->d_ucReached == NULL)
        return 0;
    for (ulSlot = 0; ulSlot < p_stBlock->ulNbSlots; ulSlot++)
    {
        p_stBlock->d_stSlot[ulSlot].ulAddress = p_stRecord->d_stSlot[ulSlot].ulValue;
        p_stBlock->d_stSlot[ulSlot].ucModule = p_stRecord->d_stSlot[ulSlot].ucModule;
        p_stBlock->d_stSlot[ulSlot].ucBlock = p_stRecord->d_stSlot[ulSlot].ucBlock;
    }
    qsort(p_stBlock->d_stSlot, p_stBlock->ulNbSlots, sizeof(tdstSlot), fn_iCompareSlots);
    return 1;
}

unsigned char SNA_fn_bWideLoadFile(char *_szFile, unsigned char _bEngineImage)
{
    SNA_PC_tdstStream stStream;
    SNA_PC_tdstGptTable *p_stTable;
    tdstBlock *p_stBlock;
    unsigned long ulHeader;
    unsigned long ulRead = 0;
    unsigned long ulBase, ulFirstFree, ulUnused, ulMaxPos, ulSize;
    unsigned char ucModule, ucBlock, ucThird;
    unsigned char bOk = 1;
    unsigned char bFix = (unsigned char)(SNA_g_ucNextRelocationTableToLoad == 0xFF);
    tdstBlockInfo stInfo;
    long *a_lAlias = gs_a_a_lAlias[bFix ? C_lAliasFix : C_lAliasLevel];
    tdstBlock *p_stKept;

    SNA_fn_vInitArrays();
    memset(a_lAlias, 0, sizeof(gs_a_a_lAlias[0]));
    memset(&stStream, 0, sizeof(stStream));
    if (!SNA_fn_bFOpen(_szFile, 2, 3, &stStream))
        return 0;
    p_stTable = SNA_fn_pLoadRelocationTable();
    if (p_stTable == NULL)
        bOk = 0;
    /* the file's layout, as SNA_fn_bReadAllMemoryBlocks reads it */
    if (bOk && SNA_fn_bReadFile(stStream.hFile, &ulHeader, 4, &ulRead))
    {
        while (SNA_fn_ulFRead(&ucModule, 1, 1, &stStream) != 0)
        {
            SNA_fn_ulFRead(&ucBlock, 1, 1, &stStream);
            SNA_fn_ulFRead(&ucThird, 1, 1, &stStream);
            ulBase = 0;
            SNA_fn_ulFRead(&ulBase, 4, 1, &stStream);
            if (ulBase == 0xFFFFFFFFUL)
                continue;
            /* a block of another file kept (the fix's, for a level): its alias */
            p_stKept = fn_p_stFindBlock(ucModule, ucBlock);
            if (p_stKept != NULL && p_stKept->bFix != bFix)
                a_lAlias[ucModule * 10 + ucBlock] = (long)(p_stKept->ulBase - ulBase);
            SNA_fn_ulFRead(&ulFirstFree, 4, 1, &stStream);
            SNA_fn_ulFRead(&ulUnused, 4, 1, &stStream);
            SNA_fn_ulFRead(&ulMaxPos, 4, 1, &stStream);
            ulSize = 0;
            SNA_fn_ulFRead(&ulSize, 4, 1, &stStream);
            if (ulSize == 0)
                continue;
            if (!SNA_fn_bLoadThisModuleBloc(ucModule, (char)ucBlock))
            {
                SNA_fn_bFseek(&stStream, (long)ulSize, 1);
                continue;
            }
            p_stBlock = fn_p_stNewBlock(ucModule, ucBlock);
            if (p_stBlock == NULL)
            {
                bOk = 0;
                break;
            }
            p_stBlock->ulBase = ulBase;
            p_stBlock->ulSize = ulSize;
            p_stBlock->bFix = bFix;
            Mmg_fn_vGiveInformationBlock(ucModule, ucBlock, &stInfo);
            p_stBlock->p_ucEngine = _bEngineImage ? (unsigned char *)stInfo.p_cBeginBlock : NULL;
            p_stBlock->d_ucData = (unsigned char *)malloc(ulSize + 4);
            if (p_stBlock->d_ucData == NULL || !fn_bTakeSlots(p_stBlock, p_stTable))
            {
                fn_vFreeBlock(p_stBlock);
                bOk = 0;
                break;
            }
            SNA_fn_ulFRead(p_stBlock->d_ucData, 1, ulSize, &stStream);
        }
    }
    SNA_fn_pFreeRelocationTable(p_stTable);
    SNA_fn_bFClose(&stStream);
    return bOk;
}

/*----------------------------------------------------------------------------------------*/
/* readers                                                                                 */
/*----------------------------------------------------------------------------------------*/

unsigned long SNA_fn_ulWideReadDword(SNA_tdxWideAddress _xAddress)
{
    tdstBlock *p_stBlock = fn_p_stBlockOf(_xAddress);

    if (p_stBlock == NULL || _xAddress - p_stBlock->ulBase + 4 > p_stBlock->ulSize)
        return 0;
    return fn_ulGet32(p_stBlock->d_ucData + (_xAddress - p_stBlock->ulBase));
}

long SNA_fn_lWideReadLong(SNA_tdxWideAddress _xAddress)
{
    unsigned long ulValue = SNA_fn_ulWideReadDword(_xAddress);

    /* 4 bytes, sign-extended where long is wider */
    return (ulValue & 0x80000000UL) ? -(long)(0xFFFFFFFFUL - ulValue) - 1 : (long)ulValue;
}

unsigned short SNA_fn_uwWideReadWord(SNA_tdxWideAddress _xAddress)
{
    tdstBlock *p_stBlock = fn_p_stBlockOf(_xAddress);
    unsigned char *p_ucData;

    if (p_stBlock == NULL || _xAddress - p_stBlock->ulBase + 2 > p_stBlock->ulSize)
        return 0;
    p_ucData = p_stBlock->d_ucData + (_xAddress - p_stBlock->ulBase);
    return (unsigned short)(p_ucData[0] | (p_ucData[1] << 8));
}

unsigned char SNA_fn_ucWideReadByte(SNA_tdxWideAddress _xAddress)
{
    tdstBlock *p_stBlock = fn_p_stBlockOf(_xAddress);

    if (p_stBlock == NULL)
        return 0;
    return p_stBlock->d_ucData[_xAddress - p_stBlock->ulBase];
}

float SNA_fn_fWideReadFloat(SNA_tdxWideAddress _xAddress)
{
    unsigned int uiBits = (unsigned int)SNA_fn_ulWideReadDword(_xAddress);  /* 32 bits on every target */
    float fValue;

    memcpy(&fValue, &uiBits, sizeof(fValue));
    return fValue;
}

unsigned char SNA_fn_bWideIsFix(SNA_tdxWideAddress _xAddress)
{
    tdstBlock *p_stBlock = fn_p_stBlockOf(_xAddress);

    return (unsigned char)(p_stBlock != NULL && p_stBlock->bFix);
}

void *SNA_fn_p_vWideAlloc(SNA_tdxWideAddress _xSource, unsigned long _ulSize)
{
    tdstBlock *p_stBlock = fn_p_stBlockOf(_xSource);
    void **p_pvAlloc;

    if (p_stBlock == NULL)
        return NULL;
    /* the list link, the source and the size first, the object after them at the C runtime's
       alignment */
    p_pvAlloc = (void **)calloc(1, C_ulNativeHeader + _ulSize);
    if (p_pvAlloc == NULL)
        return NULL;
    *p_pvAlloc = p_stBlock->p_vNatives;
    ((unsigned long *)(p_pvAlloc + 1))[0] = _xSource;
    ((unsigned long *)(p_pvAlloc + 1))[1] = _ulSize;
    p_stBlock->p_vNatives = p_pvAlloc;
    return (unsigned char *)p_pvAlloc + C_ulNativeHeader;
}

unsigned long SNA_fn_ulWidePoison(unsigned char _ucPattern, unsigned char _bFix)
{
    long lBlock;
    tdstBlock *p_stBlock;
    void **p_pvAlloc;
    unsigned long ulSource;
    unsigned long ulSize;
    unsigned long ulBytes = 0;

    for (lBlock = 0; lBlock < gs_lNbBlocks; lBlock++)
    {
        p_stBlock = &gs_a_stBlock[lBlock];
        if (p_stBlock->p_ucEngine == NULL || (unsigned char)(p_stBlock->bFix != 0) != _bFix)
            continue;
        for (p_pvAlloc = (void **)p_stBlock->p_vNatives; p_pvAlloc != NULL; p_pvAlloc = (void **)*p_pvAlloc)
        {
            ulSource = ((unsigned long *)(p_pvAlloc + 1))[0];
            ulSize = ((unsigned long *)(p_pvAlloc + 1))[1];
            if (ulSource < p_stBlock->ulBase || ulSource - p_stBlock->ulBase >= p_stBlock->ulSize)
                continue;
            if (ulSize > p_stBlock->ulSize - (ulSource - p_stBlock->ulBase))
                ulSize = p_stBlock->ulSize - (ulSource - p_stBlock->ulBase);
            memset(p_stBlock->p_ucEngine + (ulSource - p_stBlock->ulBase), _ucPattern, ulSize);
            ulBytes += ulSize;
        }
    }
    return ulBytes;
}

void *SNA_fn_p_vWideEngine(SNA_tdxWideAddress _xAddress)
{
    tdstBlock *p_stBlock = fn_p_stBlockOf(_xAddress);

    if (p_stBlock == NULL || p_stBlock->p_ucEngine == NULL)
        return NULL;
    return p_stBlock->p_ucEngine + (_xAddress - p_stBlock->ulBase);
}

SNA_tdxWideAddress SNA_fn_xWideSource(void *_p_vEngine)
{
    long lBlock;
    tdstBlock *p_stBlock;
    unsigned char *p_ucEngine = (unsigned char *)_p_vEngine;

    for (lBlock = 0; lBlock < gs_lNbBlocks; lBlock++)
    {
        p_stBlock = &gs_a_stBlock[lBlock];
        if (p_stBlock->p_ucEngine != NULL && p_ucEngine >= p_stBlock->p_ucEngine
            && (unsigned long)(p_ucEngine - p_stBlock->p_ucEngine) < p_stBlock->ulSize)
            return p_stBlock->ulBase + (unsigned long)(p_ucEngine - p_stBlock->p_ucEngine);
    }
    return 0;
}

/* the index of the slot at an address, or the block's slot count when there is none */
static unsigned long fn_ulSlotIndex(tdstBlock *p_stBlock, SNA_tdxWideAddress xSlot)
{
    unsigned long ulLow, ulHigh, ulMiddle;

    ulLow = 0;
    ulHigh = p_stBlock->ulNbSlots;
    while (ulLow < ulHigh)
    {
        ulMiddle = (ulLow + ulHigh) / 2;
        if (p_stBlock->d_stSlot[ulMiddle].ulAddress < xSlot)
            ulLow = ulMiddle + 1;
        else
            ulHigh = ulMiddle;
    }
    if (ulLow < p_stBlock->ulNbSlots && p_stBlock->d_stSlot[ulLow].ulAddress != xSlot)
        return p_stBlock->ulNbSlots;
    return ulLow;
}

unsigned char SNA_fn_bWideIsSlot(SNA_tdxWideAddress _xAddress)
{
    tdstBlock *p_stBlock = fn_p_stBlockOf(_xAddress);

    return (unsigned char)(p_stBlock != NULL && fn_ulSlotIndex(p_stBlock, _xAddress) < p_stBlock->ulNbSlots);
}

SNA_tdxWideAddress SNA_fn_xWideReadPointer(SNA_tdxWideAddress _xSlot)
{
    tdstBlock *p_stBlock = fn_p_stBlockOf(_xSlot);
    tdstBlock *p_stTarget;
    unsigned long ulLow;
    unsigned long ulValue;
    tdstSlot *p_stSlot;

    if (p_stBlock == NULL)
        return 0;
    ulValue = SNA_fn_ulWideReadDword(_xSlot);
    ulLow = fn_ulSlotIndex(p_stBlock, _xSlot);
    if (ulLow == p_stBlock->ulNbSlots)
    {
        if (ulValue != 0)
            p_stBlock->ulNotSlot++;
        return 0;
    }
    p_stSlot = &p_stBlock->d_stSlot[ulLow];
    ulValue = fn_ulAliased(ulValue, p_stSlot->ucModule, p_stSlot->ucBlock, p_stBlock->bFix);
    if (!((p_stBlock->d_ucReached[ulLow >> 3] >> (ulLow & 7)) & 1))
    {
        p_stBlock->d_ucReached[ulLow >> 3] |= (unsigned char)(1 << (ulLow & 7));
        p_stTarget = fn_p_stBlockOf(ulValue);
        if (p_stSlot->ucModule != g_ucTMPModuleId && p_stSlot->ucModule != C_ucNoTarget
            && p_stTarget != NULL
            && (p_stTarget->ucModule != p_stSlot->ucModule || p_stTarget->ucBlock != p_stSlot->ucBlock))
            p_stBlock->ulWrongTarget++;
    }
    if (p_stSlot->ucModule == g_ucTMPModuleId)
        return 0;
    return ulValue;
}

/*----------------------------------------------------------------------------------------*/
/* the .gpt stream                                                                         */
/*----------------------------------------------------------------------------------------*/

unsigned char SNA_fn_bWideOpenGpt(char *_szFile)
{
    SNA_PC_tdhFile hFile;
    unsigned long ulRead = 0;

    SNA_fn_vInitArrays();
    gs_bGptFix = (unsigned char)(SNA_g_ucNextRelocationTableToLoad == 0xFF);
    free(gs_d_ucGpt);
    gs_d_ucGpt = NULL;
    gs_ulGptSize = gs_ulGptPos = 0;
    hFile = SNA_fn_hOpenFile(_szFile, SNA_PC_C_ulAccessRead);
    if (hFile == SNA_PC_C_hInvalidFile)
        return 0;
    gs_ulGptSize = SNA_fn_ulSeekFile(hFile, 0, SNA_PC_C_ulSeekEnd);
    SNA_fn_ulSeekFile(hFile, 0, SNA_PC_C_ulSeekBegin);
    gs_d_ucGpt = (unsigned char *)malloc(gs_ulGptSize + 4);
    if (gs_d_ucGpt == NULL || !SNA_fn_bReadFile(hFile, gs_d_ucGpt, gs_ulGptSize, &ulRead) || ulRead != gs_ulGptSize)
    {
        SNA_fn_bCloseFile(hFile);
        free(gs_d_ucGpt);
        gs_d_ucGpt = NULL;
        return 0;
    }
    SNA_fn_bCloseFile(hFile);
    gs_p_stGptTable = SNA_fn_pLoadRelocationTable();
    gs_p_stGptCursor = gs_p_stGptEnd = NULL;
    if (gs_p_stGptTable != NULL && gs_p_stGptTable->ucNbRecords != 0)
    {
        gs_p_stGptCursor = gs_p_stGptTable->d_stRecord[0].d_stSlot;
        gs_p_stGptEnd = gs_p_stGptCursor + gs_p_stGptTable->d_stRecord[0].ulNbSlots;
        gs_ulGptSlots += gs_p_stGptTable->d_stRecord[0].ulNbSlots;
    }
    gs_ulGptStreams++;
    return 1;
}

static unsigned long fn_ulGptDword(void)
{
    unsigned long ulValue = 0;

    if (gs_ulGptPos + 4 <= gs_ulGptSize)
        ulValue = fn_ulGet32(gs_d_ucGpt + gs_ulGptPos);
    gs_ulGptPos += 4;
    return ulValue;
}

unsigned long SNA_fn_ulWideGptLong(unsigned char *_p_bPointer)
{
    unsigned long ulValue = fn_ulGptDword();
    unsigned char bPointer = 0;

    /* as SNA_fn_vReadPointerFromGlobalPointersFile: the next slot of the table, when its value is this one */
    if (gs_p_stGptCursor < gs_p_stGptEnd && ulValue == gs_p_stGptCursor->ulValue)
    {
        ulValue = fn_ulAliased(ulValue, gs_p_stGptCursor->ucModule, gs_p_stGptCursor->ucBlock, gs_bGptFix);
        bPointer = 1;
        gs_p_stGptCursor++;
        gs_ulGptReached++;
    }
    if (_p_bPointer != NULL)
        *_p_bPointer = bPointer;
    return ulValue;
}

void SNA_fn_vWideGptRaw(void *_p_vBuffer, unsigned long _ulBytes)
{
    unsigned long ulCopy = _ulBytes;

    if (gs_ulGptPos >= gs_ulGptSize)
        ulCopy = 0;
    else if (ulCopy > gs_ulGptSize - gs_ulGptPos)
        ulCopy = gs_ulGptSize - gs_ulGptPos;
    if (_p_vBuffer != NULL)
    {
        memcpy(_p_vBuffer, gs_d_ucGpt + gs_ulGptPos, ulCopy);
        memset((unsigned char *)_p_vBuffer + ulCopy, 0, _ulBytes - ulCopy);
    }
    gs_ulGptPos += (_ulBytes + 3) & ~3UL;
}

unsigned char SNA_fn_bWideCloseGpt(void)
{
    unsigned char bOk = (unsigned char)(gs_ulGptPos == gs_ulGptSize && gs_p_stGptCursor == gs_p_stGptEnd);

    if (!bOk)
        gs_ulGptBad++;
    SNA_fn_pFreeRelocationTable(gs_p_stGptTable);
    gs_p_stGptTable = NULL;
    gs_p_stGptCursor = gs_p_stGptEnd = NULL;
    free(gs_d_ucGpt);
    gs_d_ucGpt = NULL;
    gs_ulGptSize = gs_ulGptPos = 0;
    return bOk;
}

/*----------------------------------------------------------------------------------------*/
/* the sound tables                                                                        */
/*----------------------------------------------------------------------------------------*/

static int fn_iCompareSoundSlots(const void *p_vA, const void *p_vB)
{
    unsigned long ulA = ((const tdstSoundSlot *)p_vA)->ulAddress;
    unsigned long ulB = ((const tdstSoundSlot *)p_vB)->ulAddress;

    return ulA < ulB ? -1 : ulA > ulB;
}

unsigned char SNA_fn_bWideLoadSoundTable(char *_szFile)
{
    SNA_PC_tdhFile hFile;
    SNA_PC_tdstGptTable *p_stTable;
    SNA_PC_tdstRelocSlot *p_stSlot;
    tdstSoundTable *p_stSound;
    unsigned char *d_ucFile;
    unsigned long ulSize;
    unsigned long ulRead = 0;
    unsigned long ulPair;
    unsigned long ulNbTableSlots = 0;
    unsigned long ulAddress;
    unsigned char ucKind;
    unsigned char bFix = (unsigned char)(SNA_g_ucNextRelocationTableToLoad == 0xFF);

    p_stSound = &gs_a_stSound[bFix ? C_lAliasFix : C_lAliasLevel];
    free(p_stSound->d_stSlot);
    free(p_stSound->d_ucReached);
    memset(p_stSound, 0, sizeof(tdstSoundTable));
    hFile = SNA_fn_hOpenFile(_szFile, SNA_PC_C_ulAccessRead);
    if (hFile == SNA_PC_C_hInvalidFile)
        return 0;
    ulSize = SNA_fn_ulSeekFile(hFile, 0, SNA_PC_C_ulSeekEnd);
    SNA_fn_ulSeekFile(hFile, 0, SNA_PC_C_ulSeekBegin);
    d_ucFile = (unsigned char *)malloc(ulSize + 8);
    if (d_ucFile == NULL || !SNA_fn_bReadFile(hFile, d_ucFile, ulSize, &ulRead) || ulRead != ulSize)
    {
        SNA_fn_bCloseFile(hFile);
        free(d_ucFile);
        return 0;
    }
    SNA_fn_bCloseFile(hFile);
    /* the table as SNA_fn_xReadOpenSoundTableFile reads it: the engine's key with the sound table's kind
       (read before the engine's, as the loaders need it; the read changes no load state
       without the protection) */
    ucKind = SNA_PC_g_ucNextRelocationTableKind;
    SNA_PC_g_ucNextRelocationTableKind = 2;
    p_stTable = SNA_fn_pLoadRelocationTable();
    SNA_PC_g_ucNextRelocationTableKind = ucKind;
    p_stSlot = NULL;
    if (p_stTable != NULL && p_stTable->ucNbRecords != 0)
    {
        p_stSlot = p_stTable->d_stRecord[0].d_stSlot;
        ulNbTableSlots = p_stTable->d_stRecord[0].ulNbSlots;
    }
    /* the file: (bank id, slot) pairs; each slot moved by the delta of the block the table's
       next slot names (SNA_fn_vReadAndUpdateSoundPointers) */
    p_stSound->ulNbSlots = ulSize / 8;
    p_stSound->d_stSlot = (tdstSoundSlot *)malloc(p_stSound->ulNbSlots * sizeof(tdstSoundSlot) + 1);
    p_stSound->d_ucReached = (unsigned char *)calloc(p_stSound->ulNbSlots / 8 + 1, 1);
    if (p_stSound->d_stSlot == NULL || p_stSound->d_ucReached == NULL)
    {
        SNA_fn_pFreeRelocationTable(p_stTable);
        free(d_ucFile);
        p_stSound->ulNbSlots = 0;
        return 0;
    }
    for (ulPair = 0; ulPair < p_stSound->ulNbSlots; ulPair++)
    {
        ulAddress = fn_ulGet32(d_ucFile + 8 * ulPair + 4);
        if (ulPair < ulNbTableSlots && p_stSlot[ulPair].ulValue == ulAddress)
            ulAddress = fn_ulAliased(ulAddress, p_stSlot[ulPair].ucModule, p_stSlot[ulPair].ucBlock, bFix);
        else
            p_stSound->ulBad++;
        p_stSound->d_stSlot[ulPair].ulAddress = ulAddress;
        p_stSound->d_stSlot[ulPair].ulBinId = fn_ulGet32(d_ucFile + 8 * ulPair);
    }
    if (ulNbTableSlots != p_stSound->ulNbSlots)
        p_stSound->ulBad++;
    qsort(p_stSound->d_stSlot, p_stSound->ulNbSlots, sizeof(tdstSoundSlot), fn_iCompareSoundSlots);
    SNA_fn_pFreeRelocationTable(p_stTable);
    free(d_ucFile);
    return (unsigned char)(p_stSound->ulBad == 0);
}

void SNA_fn_vWideLoadSoundEvent(void *_p_vField, SNA_tdxWideAddress _xSlot)
{
    tdstSoundTable *p_stSound;
    tdstSoundField *d_stGrown;
    unsigned long ulLow, ulHigh, ulMiddle;
    void *p_vEvent = NULL;

    p_stSound = &gs_a_stSound[SNA_fn_bWideIsFix(_xSlot) ? C_lAliasFix : C_lAliasLevel];
    ulLow = 0;
    ulHigh = p_stSound->ulNbSlots;
    while (ulLow < ulHigh)
    {
        ulMiddle = (ulLow + ulHigh) / 2;
        if (p_stSound->d_stSlot[ulMiddle].ulAddress < _xSlot)
            ulLow = ulMiddle + 1;
        else
            ulHigh = ulMiddle;
    }
    if (ulLow < p_stSound->ulNbSlots && p_stSound->d_stSlot[ulLow].ulAddress == _xSlot)
    {
        p_stSound->d_ucReached[ulLow >> 3] |= (unsigned char)(1 << (ulLow & 7));
        p_vEvent = (void *)SND_fn_pGetBinEvent(p_stSound->d_stSlot[ulLow].ulBinId);
    }
    else if (SNA_fn_ulWideReadDword(_xSlot) != 0)
        gs_ulSoundNotSlot++;
    memcpy(_p_vField, &p_vEvent, sizeof(void *));
    if (gs_ulNbSoundFields == gs_ulMaxSoundFields)
    {
        d_stGrown = (tdstSoundField *)realloc(gs_d_stSoundField,
                                              (gs_ulMaxSoundFields * 2 + 256) * sizeof(tdstSoundField));
        if (d_stGrown == NULL)
            return;
        gs_d_stSoundField = d_stGrown;
        gs_ulMaxSoundFields = gs_ulMaxSoundFields * 2 + 256;
    }
    gs_d_stSoundField[gs_ulNbSoundFields].p_vField = _p_vField;
    gs_d_stSoundField[gs_ulNbSoundFields].xSlot = _xSlot;
    gs_ulNbSoundFields++;
}

unsigned char SNA_fn_bWideNextSoundField(unsigned long *_p_ulCursor, void **_pp_vField, SNA_tdxWideAddress *_p_xSlot)
{
    if (*_p_ulCursor >= gs_ulNbSoundFields)
    {
        gs_ulNbSoundFields = 0;
        return 0;
    }
    *_pp_vField = gs_d_stSoundField[*_p_ulCursor].p_vField;
    *_p_xSlot = gs_d_stSoundField[*_p_ulCursor].xSlot;
    (*_p_ulCursor)++;
    return 1;
}

void SNA_fn_vWideSoundCounts(unsigned long *_a3_ulFix, unsigned long *_a3_ulLevel, unsigned long *_p_ulNotSlot)
{
    unsigned long *a_ulCount;
    tdstSoundTable *p_stSound;
    unsigned long ulSlot;
    long lTable;

    for (lTable = 0; lTable < 2; lTable++)
    {
        p_stSound = &gs_a_stSound[lTable];
        a_ulCount = lTable == C_lAliasFix ? _a3_ulFix : _a3_ulLevel;
        a_ulCount[0] = p_stSound->ulNbSlots;
        a_ulCount[1] = 0;
        for (ulSlot = 0; ulSlot < p_stSound->ulNbSlots; ulSlot++)
            a_ulCount[1] += (p_stSound->d_ucReached[ulSlot >> 3] >> (ulSlot & 7)) & 1;
        a_ulCount[2] = p_stSound->ulBad;
    }
    *_p_ulNotSlot = gs_ulSoundNotSlot;
}

/*----------------------------------------------------------------------------------------*/
/* the memo                                                                                */
/*----------------------------------------------------------------------------------------*/

static unsigned long fn_ulHash(SNA_tdxWideAddress xAddress, unsigned long ulKind)
{
    unsigned long ulHash = ((xAddress ^ (ulKind << 24) ^ (xAddress >> 13)) * 2654435761UL) & 0xFFFFFFFFUL;

    return (ulHash ^ (ulHash >> 16)) & (gs_ulMemoSize - 1);
}

void *SNA_fn_p_vWideFind(SNA_tdxWideAddress _xAddress, unsigned long _ulKind)
{
    unsigned long ulSlot;

    if (gs_ulMemoSize == 0 || _ulKind == 0)
        return NULL;
    for (ulSlot = fn_ulHash(_xAddress, _ulKind); gs_d_stMemo[ulSlot].ulKind != 0;
         ulSlot = (ulSlot + 1) & (gs_ulMemoSize - 1))
    {
        if (gs_d_stMemo[ulSlot].xAddress == _xAddress && gs_d_stMemo[ulSlot].ulKind == _ulKind)
            return gs_d_stMemo[ulSlot].p_vNative;
    }
    return NULL;
}

unsigned char SNA_fn_bWideRemember(SNA_tdxWideAddress _xAddress, unsigned long _ulKind, void *_p_vNative)
{
    tdstMemo *d_stOld = gs_d_stMemo;
    unsigned long ulOldSize = gs_ulMemoSize;
    unsigned long ulIndex;
    unsigned long ulSlot;

    if (_ulKind == 0)
        return 0;
    if (2 * (gs_ulMemoCount + 1) > gs_ulMemoSize)
    {
        gs_ulMemoSize = ulOldSize ? 2 * ulOldSize : 0x1000;
        gs_d_stMemo = (tdstMemo *)calloc(gs_ulMemoSize, sizeof(tdstMemo));
        if (gs_d_stMemo == NULL)
        {
            gs_d_stMemo = d_stOld;
            gs_ulMemoSize = ulOldSize;
            return 0;
        }
        for (ulIndex = 0; ulIndex < ulOldSize; ulIndex++)
        {
            if (d_stOld[ulIndex].ulKind == 0)
                continue;
            ulSlot = fn_ulHash(d_stOld[ulIndex].xAddress, d_stOld[ulIndex].ulKind);
            while (gs_d_stMemo[ulSlot].ulKind != 0)
                ulSlot = (ulSlot + 1) & (gs_ulMemoSize - 1);
            gs_d_stMemo[ulSlot] = d_stOld[ulIndex];
        }
        free(d_stOld);
    }
    for (ulSlot = fn_ulHash(_xAddress, _ulKind); gs_d_stMemo[ulSlot].ulKind != 0;
         ulSlot = (ulSlot + 1) & (gs_ulMemoSize - 1))
    {
        if (gs_d_stMemo[ulSlot].xAddress == _xAddress && gs_d_stMemo[ulSlot].ulKind == _ulKind)
        {
            gs_d_stMemo[ulSlot].p_vNative = _p_vNative;
            return 1;
        }
    }
    gs_d_stMemo[ulSlot].xAddress = _xAddress;
    gs_d_stMemo[ulSlot].ulKind = _ulKind;
    gs_d_stMemo[ulSlot].p_vNative = _p_vNative;
    gs_ulMemoCount++;
    return 1;
}

unsigned char SNA_fn_bWideNextMemo(unsigned long *_p_ulCursor, SNA_tdxWideAddress *_p_xAddress,
                                   unsigned long *_p_ulKind, void **_pp_vNative)
{
    unsigned long ulSlot;

    for (ulSlot = *_p_ulCursor; ulSlot < gs_ulMemoSize; ulSlot++)
    {
        if (gs_d_stMemo[ulSlot].ulKind == 0)
            continue;
        *_p_xAddress = gs_d_stMemo[ulSlot].xAddress;
        *_p_ulKind = gs_d_stMemo[ulSlot].ulKind;
        *_pp_vNative = gs_d_stMemo[ulSlot].p_vNative;
        *_p_ulCursor = ulSlot + 1;
        return 1;
    }
    *_p_ulCursor = ulSlot;
    return 0;
}

/*----------------------------------------------------------------------------------------*/
/* references to objects built later                                                       */
/*----------------------------------------------------------------------------------------*/

typedef struct tdstRef_
{
    void              *p_vField;
    unsigned char      ucSize;
    SNA_tdxWideAddress xTarget;
    unsigned long      ulKind;
} tdstRef;

static tdstRef *gs_d_stRef;
static unsigned long gs_ulNbRefs;
static unsigned long gs_ulMaxRefs;
static unsigned long gs_ulRefsLost;     /* no memory for the list */

static void fn_vWriteRef(void *p_vField, unsigned char ucSize, void *p_vNative)
{
    if (ucSize == sizeof(void *))
        *(void **)p_vField = p_vNative;
    else
        *(unsigned long *)p_vField = (unsigned long)(size_t)p_vNative;
}

void SNA_fn_vWideLoadRef(void *_p_vField, unsigned char _ucSize, SNA_tdxWideAddress _xTarget, unsigned long _ulKind)
{
    tdstRef *d_stNew;
    void *p_vNative;

    if (_xTarget == 0)
    {
        fn_vWriteRef(_p_vField, _ucSize, NULL);
        return;
    }
    p_vNative = SNA_fn_p_vWideFind(_xTarget, _ulKind);
    fn_vWriteRef(_p_vField, _ucSize, p_vNative);
    if (p_vNative != NULL)
        return;
    if (gs_ulNbRefs == gs_ulMaxRefs)
    {
        d_stNew = (tdstRef *)realloc(gs_d_stRef, (gs_ulMaxRefs + 1024) * sizeof(tdstRef));
        if (d_stNew == NULL)
        {
            gs_ulRefsLost++;
            return;
        }
        gs_d_stRef = d_stNew;
        gs_ulMaxRefs += 1024;
    }
    gs_d_stRef[gs_ulNbRefs].p_vField = _p_vField;
    gs_d_stRef[gs_ulNbRefs].ucSize = _ucSize;
    gs_d_stRef[gs_ulNbRefs].xTarget = _xTarget;
    gs_d_stRef[gs_ulNbRefs].ulKind = _ulKind;
    gs_ulNbRefs++;
}

unsigned long SNA_fn_ulWideResolveRefs(unsigned long *_p_ulPushed)
{
    unsigned long ulRef;
    unsigned long ulLeft = gs_ulRefsLost;
    void *p_vNative;

    for (ulRef = 0; ulRef < gs_ulNbRefs; ulRef++)
    {
        p_vNative = SNA_fn_p_vWideFind(gs_d_stRef[ulRef].xTarget, gs_d_stRef[ulRef].ulKind);
        if (p_vNative == NULL)
            ulLeft++;
        else
            fn_vWriteRef(gs_d_stRef[ulRef].p_vField, gs_d_stRef[ulRef].ucSize, p_vNative);
    }
    *_p_ulPushed = gs_ulNbRefs + gs_ulRefsLost;
    gs_ulNbRefs = 0;
    gs_ulRefsLost = 0;
    return ulLeft;
}

/*----------------------------------------------------------------------------------------*/
/* the coverage check                                                                      */
/*----------------------------------------------------------------------------------------*/

long SNA_fn_lWideCounts(SNA_tdstWideCount *_d_stCount, long _lMax)
{
    long lBlock;
    unsigned long ulSlot;
    tdstBlock *p_stBlock;
    SNA_tdstWideCount *p_stCount;

    for (lBlock = 0; lBlock < gs_lNbBlocks && lBlock < _lMax; lBlock++)
    {
        p_stBlock = &gs_a_stBlock[lBlock];
        p_stCount = &_d_stCount[lBlock];
        p_stCount->ucModule = p_stBlock->ucModule;
        p_stCount->ucBlock = p_stBlock->ucBlock;
        p_stCount->ulBase = p_stBlock->ulBase;
        p_stCount->ulSize = p_stBlock->ulSize;
        p_stCount->ulSlots = p_stBlock->ulNbSlots;
        p_stCount->ulReached = 0;
        for (ulSlot = 0; ulSlot < p_stBlock->ulNbSlots; ulSlot++)
            p_stCount->ulReached += (p_stBlock->d_ucReached[ulSlot >> 3] >> (ulSlot & 7)) & 1;
        p_stCount->ulNotSlot = p_stBlock->ulNotSlot;
        p_stCount->ulWrongTarget = p_stBlock->ulWrongTarget;
    }
    return lBlock;
}

void SNA_fn_vWideGptCounts(unsigned long *_p_ulSlots, unsigned long *_p_ulReached,
                           unsigned long *_p_ulStreams, unsigned long *_p_ulBad)
{
    *_p_ulSlots = gs_ulGptSlots;
    *_p_ulReached = gs_ulGptReached;
    *_p_ulStreams = gs_ulGptStreams;
    *_p_ulBad = gs_ulGptBad;
    gs_ulGptSlots = gs_ulGptReached = gs_ulGptStreams = gs_ulGptBad = 0;
}
