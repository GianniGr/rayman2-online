#ifndef __MemSnd_H__
#define __MemSnd_H__

#undef __MEMSND_EXTERN
#ifdef __DeclareGlobalVariableMmgSnd_h__
#define __MEMSND_EXTERN
#else
#define __MEMSND_EXTERN extern
#endif

__MEMSND_EXTERN struct tdstBlockInfo_ g_a_stSndBlocksInfo[E_ucSndMaxBlocksNb];

#endif
