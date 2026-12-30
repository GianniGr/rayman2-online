#if !defined(__HitPts_h__)
#define __HitPts_h__

#pragma once

#include "GAM/Header.h"
struct tdstEngineObject_;

extern unsigned char fn_ucGetHitPoints(struct tdstEngineObject_ *_p_stObject);
extern void fn_vSetHitPoints(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue);
extern void fn_vSetHitPointsInit(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue);
extern void fn_vSetHitPointsToMaxValue(struct tdstEngineObject_ *_p_stObject);
extern void fn_vAddHitPoints(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue);
extern unsigned char fn_ucSubHitPoints(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue);

extern unsigned char fn_ucGetHitPointsMax(struct tdstEngineObject_ *_p_stObject);
extern void fn_vSetHitPointsMax(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue);
extern void fn_vSetHitPointsMaxToMaxValue(struct tdstEngineObject_ *_p_stObject);
extern void fn_vAddHitPointsMax(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue);
extern unsigned char fn_ucSubHitPointsMax(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue);

#endif
