#ifndef SND_SNDMEM_H
#define SND_SNDMEM_H

#include "SND/snddef.h"

typedef enum e_ucSndStaticBlocks_{
	E_ucSndBlockMain,
	E_ucSndBlockMap,
	E_ucSndMaxBlocksNb
} e_ucSndStaticBlocks;

void  SND_CALL SND_fn_vInitMallocSnd();
void  SND_CALL SND_fn_vDesInitMallocSnd();

void* SND_CALL SND_fn_pvMallocSnd(unsigned long nb_octets);

void  SND_CALL SND_fn_vFreeSnd(void* ptr);

void* SND_CALL SND_fn_pvMallocSndEx(unsigned char id,unsigned long nb_octets);

void* SND_CALL SND_fn_pvReAllocSndEx(unsigned char id,void* ptr,unsigned long nb_octets);

void  SND_CALL SND_fn_vFreeSndEx(unsigned char id,void* ptr);

/* 0x00403290 */
void __cdecl SND_PrintUsedStaticMemory(void);

#endif
