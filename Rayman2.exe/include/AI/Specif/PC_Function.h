#ifndef AI_SPECIF_PC_FUNCTION_H
#define AI_SPECIF_PC_FUNCTION_H

#include "AI.h"

/* 0x0047AC70 */
tdstNodeInterpret *__cdecl fn_p_stSaveCurrentResolution(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue);

/* 0x0047AC90 */
tdstNodeInterpret *__cdecl fn_p_stIsDisplayModeAvailable(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue);

extern char AI_PC_szSlotScoreBuf[16];

extern char AI_PC_szSlotDateBuf[16];

extern char AI_PC_szSlotNameBuf[8];

/* 0x004B9C10 */
extern unsigned long g_bReInitAllDynamicActors;

#endif
