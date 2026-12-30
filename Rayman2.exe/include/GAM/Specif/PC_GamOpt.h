#ifndef GAM_SPECIF_PC_GAMOPT_H
#define GAM_SPECIF_PC_GAMOPT_H

long  __cdecl GAM_PC_fn_lGetSaveSlotId(long lSlotId);

int   __cdecl GAM_PC_fn_lEnsureDefaultSaveSlot(void);

/* 0x004083D0 */
unsigned long __cdecl GAM_PC_fn_ulRemoveSaveSlotNode(long lSlotIndex);

#endif
