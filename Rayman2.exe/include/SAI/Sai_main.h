#if !defined(__SAI_Main_h__)
#define __SAI_Main_h__

extern void SAI_fn_vFirstInit();
extern void SAI_fn_vInitFixMemory(unsigned long _ulMemSize);
extern void SAI_fn_vInitLevelMemory(unsigned long _ulMemSize);

extern void SAI_fn_vDeleteLevelMemory(void);

extern void SAI_fn_vSAIUseFixMemory(void);
extern void SAI_fn_vSAIUseLevelMemory(void);

extern void SAI_fn_vFreeLevelMemory();

#endif
