#if !defined(__TmpMem_h__)
#define __TmpMem_h__

#undef EXTERN
#if !defined(D_TMP_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif

EXTERN unsigned char TMP_g_ucMemoryBlock;

#undef EXTERN

#endif
