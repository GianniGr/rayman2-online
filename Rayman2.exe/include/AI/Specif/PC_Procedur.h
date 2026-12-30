#ifndef AI_SPECIF_PC_PROCEDUR_H
#define AI_SPECIF_PC_PROCEDUR_H

#include "HIE/HieSpObj.h"
#include "AI/StrIntel.h"

/* 0x004730E0 */
tdstNodeInterpret *__cdecl AI_fn_p_stSetPcEngineFlags(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree);

/* 0x0046FEC0 */
tdstNodeInterpret *__cdecl AI_fn_p_stPcSetSoundGlobal(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree);

extern long AI_PAD_lCurYValue;

/* 0x4B9B68 */
extern long AI_PAD_lCurXValue;

#endif
