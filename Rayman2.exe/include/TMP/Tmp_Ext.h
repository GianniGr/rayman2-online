#if !defined(__Tmp_Ext_h__)
#define __Tmp_Ext_h__

extern void TMP_fn_vFirstInit(void);
extern void TMP_fn_vCreateFixMemory(unsigned long _ulSize);
extern void TMP_fn_vFreeFixMemory(void);

extern void TMP_fn_vCreateLevelMemory(unsigned long _ulSize);
extern void TMP_fn_vFreeLevelMemory(void);

extern void TMP_PrintUsedStaticMemory(void);

#define TMP_M_p_Malloc(ulSize) TMP_fnp_vMalloc(ulSize)
#define TMP_M_Free(p_vPointer) TMP_fn_vFree((void**)&p_vPointer)

extern void *TMP_fnp_vMalloc(unsigned long ulSize);
extern void TMP_fn_vFree(void **p_vPointer);

#endif
