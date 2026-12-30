#ifndef __MmgSai_h__
#define __MmgSai_h__










#undef EXTERN
#if !defined(D_SAI_Input_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif


enum e_ucGameStaticBlocks{
	E_ucSAIFixMemory,
	E_ucSAILevelMemory,
	E_ucSAIMaxBlocksNb
};

#define C_ucSAIFirstBlockMemory E_ucSAIFixMemory


void SAI_fn_vMemoryLogFile(void *p_vPointer,unsigned char ucAction,char *szFile,unsigned long ulLine);


#define SAI_C_ActionMalloc  0
#define SAI_C_ActionRealloc 1
#define SAI_C_ActionFree    2


EXTERN unsigned char SAI_g_ucMemoryBlockUsed;


#define M_SAIChooseMemoryBlock() Mmg_M_SetModeAlloc4Ch(SAI,(unsigned char)SAI_g_ucMemoryBlockUsed,C_ucMmgDefaultChannel)

#define M_SAIAlloc(Var, cast, ucSize)\
{\
	M_SAIChooseMemoryBlock();\
	Var = (cast) Mmg_fn_p_vAlloc4Ch(ucSize,C_ucMmgDefaultChannel);\
 SAI_fn_vMemoryLogFile(Var,SAI_C_ActionMalloc,__FILE__,__LINE__); \
}

#define M_SAIReAlloc(Var,AdrScr,cast, ucSize)\
{\
	M_SAIChooseMemoryBlock();\
	Var = (cast) Mmg_fn_p_vRealloc4Ch(AdrScr,ucSize,C_ucMmgDefaultChannel);\
 SAI_fn_vMemoryLogFile(Var,SAI_C_ActionRealloc,__FILE__,__LINE__); \
}

#define M_SAIFree(p_cAdr) \
{\
 SAI_fn_vMemoryLogFile(p_cAdr,SAI_C_ActionFree,__FILE__,__LINE__); \
	M_SAIChooseMemoryBlock();\
 Mmg_fn_vFree4Ch(p_cAdr,C_ucMmgDefaultChannel);\
 p_cAdr=NULL; \
}

#endif
