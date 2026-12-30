#ifndef SND_SPECIF_PC_SNDTHRD_H
#define SND_SPECIF_PC_SNDTHRD_H

void __stdcall SND_fn_vInitThreadSnd(void);                        /* 0x00454A00 */

void __stdcall SND_fn_vDesInitThreadSnd(void);                     /* 0x00454A40 */

void __stdcall SND_fn_vMouchardThreadsnd(char *szFile, long lLine);/* 0x00454A70 */

void __stdcall SND_PC_fn_vMouchardErrorDisplay(char *szFile, long lLine); /* 0x00454AA0 */

void __stdcall SND_fn_vEnterCriticalSectionThreadSnd_(void);       /* 0x00454AD0 */

int  __stdcall SND_fn_bEnterCriticalSectionForDriverThreadSnd(void); /* 0x00454D30 */

void __stdcall SND_fn_vQuitCriticalSectionThreadSnd(void);         /* 0x00454C20 */

void __cdecl   SND_PC_fn_vInitErrorDisplayCs(void);                /* 0x00454C80 */

void __cdecl   SND_PC_fn_vDesInitErrorDisplayCs(void);             /* 0x00454CA0 */

void __stdcall SND_fn_vEnterCriticalSectionForErrorDisplay(void);  /* 0x00454CE0 */

void __stdcall SND_fn_vQuitCriticalSectionForErrorDisplay(void);   /* 0x00454D10 */

#endif
