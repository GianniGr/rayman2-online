#include "GLI/Memory.h"
#include "MMG/CpaMmg.h"

#include <string.h>

#include "ERM/CpaError.h"

#include "TMP/ErmTmp.h"
#include "TMP/MmgTmp.h"
#include "TMP/TmpMem.h"

void TMP_fn_vCreateFixMemory(unsigned long _ulSize)
{
 Mmg_M_InitBlock(TMP,E_ucTMPFixMemory,_ulSize);
 TMP_g_ucMemoryBlock = E_ucTMPFixMemory;
}

void TMP_fn_vCreateLevelMemory(unsigned long _ulSize)
{
 Mmg_M_InitBlock(TMP,E_ucTMPLevelMemory,_ulSize);
 TMP_g_ucMemoryBlock = E_ucTMPLevelMemory;
}

/* 0x4B9A98 */
static __inline void *TMP_fnp_vRealMalloc(unsigned long ulSize)
{
 void *p_vPointer = NULL;
 static unsigned char ucDynamicAlloc = FALSE;

 Mmg_M_SetModeAlloc4Ch(TMP,(unsigned char)TMP_g_ucMemoryBlock,C_ucMmgDefaultChannel);

 if (ucDynamicAlloc||(p_vPointer = Mmg_fn_p_vAlloc4Ch(ulSize,C_ucMmgDefaultChannel))==NULL)
 {
  M_TMPWarningError(E_uwTMPMallocFailed);
 }

 memset(p_vPointer,0,ulSize);

 return (p_vPointer);
}

void *TMP_fnp_vMalloc(unsigned long ulSize)
{
 void *Var;

 Var = TMP_fnp_vRealMalloc(ulSize);

 return(Var);
}

void TMP_fn_vFree(void **p_vPointer)
{
 if (*p_vPointer==NULL)
 {
  M_TMPInformationError(E_uwTMPFreeNullPointer);
 }

 Mmg_M_SetModeAlloc4Ch(TMP,(unsigned char)TMP_g_ucMemoryBlock,C_ucMmgDefaultChannel);

 Mmg_fn_vFree4Ch(*p_vPointer,C_ucMmgDefaultChannel);
 *p_vPointer = NULL;
}
