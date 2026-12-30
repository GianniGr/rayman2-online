#define D_SAI_Input_VariableDefine

#include "SAI/SAI.h"
#include "ERM/CpaError.h"
#include "MMG/CpaMmg.h"
#include "SAI/ErmSai.h"
#include "SAI/MmgSai.h"

/* the sizes in the description files are for 4-byte pointers: a list entry takes 24 bytes there, 36
   with wide pointers (docs/DEVIATIONS.md 106) */
#if defined(WIDE_POINTERS)
#define SAI_M_ulMemSize(_ulMemSize) (2 * (_ulMemSize))
#else /* WIDE_POINTERS */
#define SAI_M_ulMemSize(_ulMemSize) (_ulMemSize)
#endif /* WIDE_POINTERS */

/* 0x00449f00 */
void __cdecl SAI_fn_vFirstInit(void)
{
    Erm_M_InitErrMsg(SAI);
    Mmg_M_InitMmg(SAI);
    /* 0x403290 */
    Mmg_fn_cCheckAlignmentValidity();

    SAI_g_stInternalStructure . p_stFirstEntry = NULL;
    SAI_g_stInternalStructure . p_stLastEntry = NULL;
}

/* 0x00449f40 */
void __cdecl SAI_fn_vInitFixMemory(unsigned long _ulMemSize)
{
    Mmg_M_InitSpecificBlock(SAI,E_ucSAIFixMemory, SAI_M_ulMemSize(_ulMemSize), C_ulDefaultMaxNbStaticMalloc, 4, C_BlockWithoutFreeFlag | C_Check_AlignementFlag | C_Check_OverflowFlag);

}

/* 0x00449f70 */
void __cdecl SAI_fn_vInitLevelMemory(unsigned long _ulMemSize)
{
    Mmg_M_InitSpecificBlock(SAI,E_ucSAILevelMemory, SAI_M_ulMemSize(_ulMemSize), C_ulDefaultMaxNbStaticMalloc, 4, C_BlockWithoutFreeFlag | C_Check_AlignementFlag | C_Check_OverflowFlag);
}

/* 0x00449fa0 */
void __cdecl SAI_fn_vDeleteLevelMemory(void)
{
    SAI_fn_vIsolateAllListEntryByMemoryLevel(&SAI_g_stInternalStructure,E_ucSAILevelMemory);
    Mmg_M_DeleteBlock(SAI,E_ucSAILevelMemory);
}

/* 0x00449fd0 */
void __cdecl SAI_fn_vFreeLevelMemory(void)
{
    SAI_fn_vIsolateAllListEntryByMemoryLevel(&SAI_g_stInternalStructure,E_ucSAILevelMemory);
}

/* 0x00449ff0 */
void __cdecl SAI_fn_vSAIUseFixMemory(void)
{
    SAI_g_ucMemoryBlockUsed = E_ucSAIFixMemory;
}

void __cdecl SAI_fn_vSAIUseLevelMemory(void)
{
    SAI_g_ucMemoryBlockUsed = E_ucSAILevelMemory;
}
