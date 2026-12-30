#pragma once

long __cdecl GLI_xIsGliInit(void);

/* 0x00421800 */
void __cdecl GLI_vCloseGli(void);

/* 0x00421800 */
void __cdecl GLI_vEndofGeometricLoad(void);
void __cdecl GLI_vSignalCurrentMemoryChannel(unsigned char CurrentChannel);
void __cdecl GLI_vKillMemoryChannel(unsigned char CurrentChannel);

/* 0x00422020 */

/* 0x00421670 */
void __cdecl GLI_xInitGli(void);

long __cdecl GLI_fn_lGetBrightness(void);

/* 0x004A0488 */
extern float GLI_g_xBrightness;
