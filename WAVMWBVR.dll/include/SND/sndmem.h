#ifndef _SNDMEM_H_
#define _SNDMEM_H_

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

	void SND_PrintUsedStaticMemory(void);

#define MEMORY_ACCES_MANAGEMENT_FLAG 0
#define MEMORY_ACCES_MANAGEMENT_BLOCK(i) 0
#define SND_fn_vLockMemoryWriteSnd(a)
#define SND_fn_vLockMemoryReadSnd(a)
#define SND_fn_vUnLockMemoryWriteSnd(a)
#define SND_fn_vUnLockMemoryReadSnd(a)

#endif
