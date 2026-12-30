#ifndef GAM_SPECIF_PC_GAMEITF_H
#define GAM_SPECIF_PC_GAMEITF_H

#include "GLD/GLD_Pub.h"

extern unsigned long GAM_g_ulQuitFlag;

void                GAM_PC_fn_vInitModulesWhenInitApplication(void);  /* 0x00401000 */

void *GAM_fn_hGetWindowHandle(void);
/* another window for the bound renderer driver, with no driver open (GAM/sdl_main.c); 0: the old one stays */
int GAM_PC_fn_bReplaceMainWindow(void);

/* 0x004011c0 */
void __cdecl GLI_FatalExitOrSleep(void);

int __cdecl GAM_PC_fn_bAreBothEventsIdle(void);

#define GAM_g_szCmdLine (GAM_g_aszCmdLine)

extern char GAM_g_aszCmdLine[260];

void __cdecl MAIN_fn_vSetDeviceWidth(unsigned long ulWidth, unsigned long ulHeight);
GLD_tdhDevice fn_hGetGLDDevice(unsigned long _ulValue);
GLD_tdhViewport fn_hGetGLDViewport(unsigned long _ulValue);

#endif
