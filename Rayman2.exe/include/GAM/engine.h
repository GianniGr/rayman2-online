#if !defined(___Engine_h__)
#define ___Engine_h__

#pragma once

#include "GAM/Header.h"
#include "MTH/MTH3D.h"

extern void fn_vChooseTheGoodInit(void);
extern void fn_vChooseTheGoodDesInit(void);
extern void fn_vOneTrame(void);
extern unsigned char fn_bEndOfGame(void);
extern unsigned char fn_bEndOfOneStep(void);

extern void HUD_SetPlayerHealth(MTH_tdxReal xHealth, MTH_tdxReal xHealthMax, MTH_tdxReal xTransparency);
extern void HUD_SetPlayerBreath(MTH_tdxReal xBreath, MTH_tdxReal xTransparency);
extern void HUD_SetEnemyHealth(MTH_tdxReal xHealth, MTH_tdxReal xTransparency, int iIconIndex);

void fn_uiEngineMainLoop(void);

#endif
