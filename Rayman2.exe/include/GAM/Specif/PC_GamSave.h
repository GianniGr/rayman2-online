#ifndef GAM_SPECIF_PC_GAMSAVE_H
#define GAM_SPECIF_PC_GAMSAVE_H

char *__cdecl GAM_PC_fn_szFormatSaveSlotDate(long lSlotId);

/* 0x004104A0 */
unsigned char __cdecl GAM_PC_fn_bDeleteSaveSlot(unsigned int uSlot);

/* 0x00410FF0 */
unsigned char __cdecl GAM_PC_fn_ucErasePrepSaveSlot(unsigned long ulSlotId);

unsigned long __cdecl GAM_PC_fn_ulEraseSaveSlotDir(long lSlotIndex);

#endif
