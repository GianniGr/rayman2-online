#ifndef GLI_SPECIF_PC_DISPLAYMODE_H
#define GLI_SPECIF_PC_DISPLAYMODE_H

/* 0x004A7238 */
extern unsigned long GLI_gs_lNumberOfDisplayModes;

long __cdecl GLI_PC_lFindDisplayMode(unsigned long ulWidth, unsigned long ulHeight, unsigned long ulBpp);

long          __cdecl GLI_PC_fn_bApplyDeferredMode(void);

long          __cdecl GLI_PC_bInitDisplayModes(void);

/* 0x004220A0 */
long __cdecl GLI_fn_lAddDisplayMode(long lModeId, long lWidth, long lHeight, long lBpp);

unsigned long __cdecl GLI_fn_lDisplayModeBPP(void);

long          __cdecl GLI_lIsDisplayModeAvailable(long lSlot);                     /* 0x004221D0 */
long          __cdecl GLI_fn_lGetNumberOfDisplayModes(void);                       /* 0x004221F0 */
long          __cdecl GLI_fn_lGetCurrentDisplayMode(void);                         /* 0x00422200 */
long          __cdecl GLI_fn_lGetDisplayModeDescription(long lMode, char *szName); /* 0x00422270 */
long          __cdecl GLI_fn_iSaveCurrentDisplayMode(void);                        /* 0x00422360 */

long __cdecl GLI_fn_lChooseDisplayMode(void);
unsigned long __cdecl GLI_fn_lDisplayModeWidth(void);
unsigned long __cdecl GLI_fn_lDisplayModeHeight(void);
unsigned long __cdecl GLI_fn_lIsFullScreenMode(void);

#endif
