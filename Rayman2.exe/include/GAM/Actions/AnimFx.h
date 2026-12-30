#ifndef RAYMAN2_GAM_ANIMFX_H
#define RAYMAN2_GAM_ANIMFX_H

#include "MTH/MTH3D.h"

struct tdstAnimEffect_
{

  MTH3D_tdstVector stShiftPhase, stShiftMax;

  MTH3D_tdstVector stShiftPlus;
};

typedef struct tdstAnimEffect_ * MS_tdxHandleToAnimEffect;

#include "GAM/InitEnum.h"
struct tdstEngineObject_;

extern unsigned long fn_ulAnimEffectSizeOf();
extern void fn_vAnimEffectAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToAnimEffect fn_h_AnimEffectRealAlloc();
extern void fn_vAnimEffectFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vAnimEffectInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vAnimEffectDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vAnimEffectCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

#endif
