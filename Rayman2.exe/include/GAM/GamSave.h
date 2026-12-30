#if !defined(__GAMSAVE_H__)
#define __GAMSAVE_H__

#pragma once

#include "GAM/Header.h"
#include "acp_base.h"
#include "HDL/HDL.h"

extern unsigned char fn_bPlayerSaveGameAll(void);
extern unsigned char fn_bLevelSaveGameAll(void);

extern unsigned char fn_bPlayerSaveGameGeneral(char *_szFileName);	/* 0x004103F0 */

extern unsigned char fn_bLevelSaveGameItSelf(char *_szFileName);	/* 0x00410400 */

extern unsigned char fn_bLoadPlayerSaveGameAfterLoadLevel(void);
extern unsigned char fn_bLoadLevelSaveGameAfterLoadLevel(void);

extern unsigned char fn_bDestroySavedGame(unsigned long _ulSlotId);
extern ACP_tdxBool fn_bRenameSaveGameSlot(char *_szOldName, char *_szNewName);
extern ACP_tdxBool fn_bSaveGameInSlot(unsigned long _ulSlotId);	/* 0x00410870 */
extern ACP_tdxBool fn_bLoadGameFromSlot(unsigned long _ulSlotId);	/* 0x00410F20 */
extern ACP_tdxBool fn_bEraseGameInSlot(unsigned long _ulSlotId);
extern ACP_tdxBool fn_bCopyGameInSlotFromSlot(unsigned long _ulDstSlotId, unsigned long _ulSrcSlotId);
extern ACP_tdxBool fb_bAreSlotsCorrupted();
extern ACP_tdxBool fn_b_RepairCorruptSlot();

extern ACP_tdxBool fn_bIsSlotOccupied(unsigned long _ulSlotId);

extern unsigned char GAM_g_ucSaveGameBeforeChangeLevel;	/* 0x0049F8D4 */

extern void GAM_fn_vSaveHiddenSlot(unsigned char * p_ucDestSlot);
extern void GAM_fn_vLoadHiddenSlot( unsigned char *p_ucDemoSlot);

char *__cdecl fn_szRecupSlotName(long lSlotId);

/* 0x004083B0 */
char *__cdecl fn_szRecupSlotName(long lSlotId);

#endif
