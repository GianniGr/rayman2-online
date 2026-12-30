#ifndef _SNDDEF_H_
#define _SNDDEF_H_

#include "cpa_std.h"
#include <stdint.h>
#include <memory.h>


#define NB_MICRO_MAX 2


#define SND_C_RES_FANTOME_PTR NULL
#define SND_C_RES_FANTOME_ID -1

typedef struct _SND_tdstInitStruct
{
        HINSTANCE hProcessInstance;
        HWND hMainWindow;
        HANDLE hMutexDX;

} SND_tdstInitStruct;

#define SND_CALL __stdcall

typedef unsigned long tdxId;

/* a handle the sound module hands out (volume line, micro, voice, sound object): an address in
   a long on the original's 32-bit targets; pointer-wide on WIN64, where long keeps 4 bytes
   (docs/DEVIATIONS.md 75) */
#define SND_tdxHandle intptr_t
typedef void (SND_CALL *SND_td_pfn_vSoundCallback)(SND_tdxHandle par);

#define UNINITIALIZED_VALUE 0x12345678

#define SndBool_field_decl(x) SndBool x

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

typedef int SndBool;

#define SND_ENUM_ALIGNEMENT (long)0x13245678

#ifndef max
#define max(a,b)            (((a) > (b)) ? (a) : (b))
#endif

#ifndef min
#define min(a,b)            (((a) < (b)) ? (a) : (b))
#endif

#endif
