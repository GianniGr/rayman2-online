#ifndef IPT_SPECIF_PC_MAIN_H
#define IPT_SPECIF_PC_MAIN_H

#include "cpa_std.h"
#include "IPT/IPT_Str.h"

#define IPT_C_JoyKeywordDeviceActive   4

void __cdecl IPT_PC_fn_vInitInputDevices(short sHistoricSize, HINSTANCE hInstance, HWND hWindow, long lParam);

/* 0x0042E040 */
void __cdecl IPT_PC_fn_vCreateMouseDevice(long _lParam);

/* 0x0042E0C0 */
IPT_tdxHandleToEntryElement __cdecl IPT_PC_fn_p_stFindEntryByName(char *szName);

void __cdecl IPT_PC_fn_vDesactivateAllEntryElements(void);   /* 0x0042E150 */

#endif
