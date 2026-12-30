#if !defined(__GAMEENG_H__)
#define __GAMEENG_H__

#pragma once

#include "GAM/Header.h"
#include "SPO/HieHand.h"
#include "acp_base.h"
#include "MTH/MTH_flt.h"

EXTERN HIE_tdxHandleToSuperObject gp_stActualWorld;          /* 0x005013C8 */

EXTERN HIE_tdxHandleToSuperObject gp_stDynamicWorld;         /* 0x00500FD0 */
EXTERN HIE_tdxHandleToSuperObject SECT_hFatherSector;        /* 0x00500FC0 */
EXTERN HIE_tdxHandleToSuperObject gp_stInactiveDynamicWorld; /* 0x00500FC4 */

EXTERN unsigned char g_ucIsEdInGhostMode;                    /* 0x00500370 */
EXTERN struct GLI_tdstLight_ *gp_stLight;                    /* 0x00500374 */

EXTERN HIE_tdxHandleToSuperObject g_hSOCurrentMainSector;    /* 0x00500FB0 */
EXTERN HIE_tdxHandleToSuperObject g_hSOPreviousMainSector;   /* 0x00500FC8 */

void fn_vDisplayAll();
void fn_vBuildWorldTree();
void fn_vEngine();

extern void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdxHandleToSuperObject h_SupObject);
extern void fn_vDestructAllFatherSonLinks(void);
extern ACP_tdxBool fn_bMoveCharacterAtPosition(HIE_tdxHandleToSuperObject _hCharacter,MTH_tdxReal _xX,MTH_tdxReal _xY,MTH_tdxReal _xZ);
extern ACP_tdxBool GAM_fn_bIsPersoUnderWater(HIE_tdxHandleToSuperObject _hCharacter);
extern void GAM_fn_vMoveCharacterOneAtCharacterTwoPosition(HIE_tdxHandleToSuperObject _hCharacterOne,HIE_tdxHandleToSuperObject _hCharacterTwo);

extern void fn_vTreatCameraHierarchy(HIE_tdxHandleToSuperObject hSuperObj,ACP_tdxBool bForcedActivity);

extern long GAM_fn_lGetNbPersoActive();
extern unsigned char GAM_fn_bIsCharacterActive(HIE_tdxHandleToSuperObject hSuperObj);

#if defined(USE_PROFILER)
extern void GAM_fn_vShowRasters();
#endif

#endif
