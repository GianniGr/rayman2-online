#ifndef RAYMAN2_GAM_MSSOUND_H
#define RAYMAN2_GAM_MSSOUND_H

#include "SND/sndtype.h"

#if defined(D_MSSound_StructureDefine)
struct tdstMSSound_
{
    RollOffParam stRollOff;

};
#endif

typedef struct tdstMSSound_ * MS_tdxHandleToMSSound;

#include "GAM/InitEnum.h"
struct tdstEngineObject_;

extern unsigned long fn_ulMSSoundSizeOf();
extern void fn_vMSSoundAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToMSSound fn_h_MSSoundRealAlloc();
extern void fn_vMSSoundFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vMSSoundInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vMSSoundDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vMSSoundCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

extern SndReal fn_xMSSoundGetSaturationDistance(MS_tdxHandleToMSSound h_MSSound);
extern void fn_vMSSoundSetSaturationDistance(MS_tdxHandleToMSSound h_MSSound,SndReal _xSaturationDistance);    /* 0x0042DB20 */
extern SndReal fn_xMSSoundGetBackGroundDistance(MS_tdxHandleToMSSound h_MSSound);
extern void fn_vMSSoundSetBackGroundDistance(MS_tdxHandleToMSSound h_MSSound,SndReal _xBackGroundDistance);    /* 0x0042DE40 */
/* 0x00415930 */
struct _RollOffParam;
/* the sound object (a super-object) as the sound module's handle (SND/sndtype.h, docs/DEVIATIONS.md 75) */
#define SND_tdxHandle intptr_t
int __cdecl fn_bRetRollOffFactor(SND_tdxHandle _lObj, struct _RollOffParam *_p_stRolloff);

#endif
