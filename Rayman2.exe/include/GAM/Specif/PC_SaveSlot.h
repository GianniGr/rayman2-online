#pragma once

/* 0x004081D0 */
long  __cdecl GAM_PC_fn_lGetSaveSlotId(long lSlotId);

/* 0x004082E0 */
int   __cdecl GAM_PC_fn_lEnsureDefaultSaveSlot(void);

/* 0x00410DB0 */
char *__cdecl GAM_PC_fn_szFormatSaveSlotDate(long lSlotId);

#include "GAM/GamOpt.h"
#include "GAM/Specif/PC_GamOpt.h"
#include "GAM/GamSave.h"
#include "GAM/Specif/PC_GamSave.h"

/* 0x00410980 */
unsigned char __cdecl GAM_PC_fn_bBuildSaveSlotPath(char *pszOut, long lSlotId);

/* 0x00408200 */
long  __cdecl GAM_PC_fn_lCountSaveSlotDirs(char *pszPath);

/* 0x00408460 */
unsigned char __cdecl GAM_PC_fn_ucGrowSaveSlotList(long lCount);

typedef struct GAM_tdstSaveSlot_ {
    long                       lSlotId;
    struct GAM_tdstSaveSlot_  *pNext;
    char                       szNameScore[0xB];
    char                       szScoreTail[0xD];
} GAM_tdstSaveSlot;

extern long              GAM_PC_g_lNbSaveSlots;
extern unsigned long     GAM_PC_g_ulSaveSlotCount2;
extern GAM_tdstSaveSlot *GAM_PC_g_p_stSaveSlotHead;

/* 0x0049F8C0 */
extern char *GAM_PC_g_a_szSlotDirName[4];

/* 0x0049F8D0 */
extern char GAM_g_szSlotNameWork[4];

/* 0x004106A0 */
int   __cdecl GAM_PC_fn_bDeleteDirectoryTree(char *pszDir);
