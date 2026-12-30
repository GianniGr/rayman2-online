#ifndef RAYMAN2_GAM_ZEMEM_H
#define RAYMAN2_GAM_ZEMEM_H

#include "GAM/Header.h"

#define ACP_TextMemoryChannel          0
#define ACP_FixMemoryChannel           1
#define ACP_LevelMemoryChannel         2

void fn_vFirstInitGameMemory(void);
void fn_vLastDesinitGameMemory(void);

void GAM_fn_vSetGameMemoryInFix(void);
void GAM_fn_vSetGameMemoryInLevel(void);

/* 0x004077E0 */
void *fnp_vGameMallocInHLM(unsigned long ulSize);
void __cdecl fn_vGameFreeInHLM(void *p_vPointer);

void fn_vFreeLevelAllowedMemory(void);

#define GAM_C_ActionMalloc  0
#define GAM_C_ActionRealloc 1
#define GAM_C_ActionFree    2

#define M_p_GameMallocInHLM(ulSize) \
 fnp_vGameMallocInHLM(ulSize)

#define M_GameFreeInHLM(p_vPointer) \
{ \
 fn_vGameFreeInHLM((void*)p_vPointer); \
 p_vPointer = NULL; \
}

/* 0x00500FCC */
EXTERN unsigned char GAM_g_ucHLMMemoryBlock;

#endif
