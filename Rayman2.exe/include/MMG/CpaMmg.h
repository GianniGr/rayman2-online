#ifndef __MMG_CpaMmg_h__
#define __MMG_CpaMmg_h__

#define C_ucMmgDefaultChannel (0)

#define C_ucMmgDefaultGroup (0)

#define C_ulDefaultMaxNbStaticMalloc (100000)

#define C_ucTrue (0xFF)
#define C_ucFalse (0)


#if defined(WIDE_POINTERS)
/* alignment 64 bits: the allocation unit holds a pointer of the 64-bit targets, as the
   original's 64-bit console branch takes 8 bytes */
#define C_uwAllocSize (8)
#define C_uwShiftAllocSize (3)

#define unitAlloc unsigned long long

#define C_p_cBlockNotValidKey ((char *)(~(unitAlloc)0))

#define Mmg_M_BigBoundSize(ulSize, ucAlignment) \
                if ( (ulSize) & (unitAlloc)(ucAlignment-1)) {\
                (ulSize) = ((ulSize) & (~((unitAlloc)(ucAlignment-1)))) + ucAlignment;\
                }
#else /* WIDE_POINTERS */
#define C_uwAllocSize (4)
#define C_uwShiftAllocSize (2)

#define unitAlloc unsigned long

#define C_p_cBlockNotValidKey ((char *)(0XFFFFFFFF))

#define Mmg_M_BigBoundSize(ulSize, ucAlignment) \
 \
        \
				 \
                if ( (ulSize) & (unsigned long)(ucAlignment-1)) {\
				 \
                  \
                  \
                (ulSize) = ((ulSize) & (~((unsigned long)(ucAlignment-1)))) + ucAlignment;\
                }
#endif /* WIDE_POINTERS */

#define C_ulDefaultMaxNbDynamicMalloc (100000)

#define E_ucDynamic (0xFF)

#define C_NoAlignement							1

#define C_BlockWithFreeFlag 0
#define C_BlockWithoutFreeFlag 1
#define C_FillTheBlockWithCleanKeyFlag 2
#define C_Check_AlignementFlag 4
#define C_Check_OverflowFlag 8

#define Mmg_M_SetModeAlloc4Ch(ModuleAbreviation, ucNewMode, C_ucMmgDefaultChannel) Mmg_fn_v_SetModeAlloc(g_uc##ModuleAbreviation##ModuleId, ucNewMode, C_ucMmgDefaultChannel)

#define Mmg_fn_p_vAlloc4Ch(ulSize, ucChannel) fn_p_vGenAlloc((ulSize), (ucChannel))

#define Mmg_fn_vFree4Ch(p_vMmgBlock, ucChannel) fn_vGenFree (p_vMmgBlock, ucChannel)

#define Mmg_fn_p_vRealloc4Ch(p_vMmgBlock, ulSize, ucChannel) fn_p_vGenRealloc (p_vMmgBlock, ulSize, ucChannel)

#define Mmg_M_UpdateLastError(uwMyErr, szPersonalTxt) Erm_M_UpdateLastError (Mmg, C_ucErmDefaultChannel, uwMyErr, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, szPersonalTxt);

#define Mmg_M_UpdateLastErrorWithCurrentModeInfo(uwMyErr, szPersonalTxt, ucChannel) Erm_M_UpdateLastError (Mmg, C_ucErmDefaultChannel, uwMyErr, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, szPersonalTxt);

/* The MMG lock: an SDL mutex in g_csMmg (MMG/sdl_mmg.c) */
void __cdecl MMG_fn_vCreateCriticalSection(void);
void __cdecl MMG_fn_vEnterCriticalSection(void);
void __cdecl MMG_fn_vLeaveCriticalSection(void);
void __cdecl MMG_fn_vDeleteCriticalSection(void);
#define Mmg_MCreateCriticalSection() MMG_fn_vCreateCriticalSection()
#define Mmg_MEnterCriticalSection() MMG_fn_vEnterCriticalSection()
#define Mmg_MLeaveCriticalSection() MMG_fn_vLeaveCriticalSection()
#define Mmg_MDeleteCriticalSection() MMG_fn_vDeleteCriticalSection()

#define Mmg_M_InitMmg(ModuleName) Mmg_M_InitMmgV5_1_0(ModuleName, C_ulDefaultMaxNbDynamicMalloc)
#define Mmg_M_InitMmgV5_1_0(ModuleName, ulMaxNbDynamicMalloc) Mmg_fn_v_InitMmg(g_uc##ModuleName##ModuleId, E_uc##ModuleName##MaxBlocksNb, ulMaxNbDynamicMalloc)

#define Mmg_M_InitBlock(ModuleAbreviation, ucBlockId, ulSize) Mmg_M_InitBlockV5_1_0(ModuleAbreviation, ucBlockId, ulSize, C_ulDefaultMaxNbStaticMalloc)
#define Mmg_M_InitBlockV5_1_0(ModuleAbreviation, ucBlockId, ulSize, ulMaxNbStaticMalloc) Mmg_fn_vInitSpecificBlock (ucBlockId, g_uc##ModuleAbreviation##ModuleId, g_a_p_stMmgModuleBlocksInfo[g_uc##ModuleAbreviation##ModuleId], ulSize, ulMaxNbStaticMalloc, C_NoAlignement, C_BlockWithFreeFlag)

#define Mmg_M_InitSpecificBlock(ModuleAbreviation, ucBlockId, ulSize, ulMaxNbStaticMalloc, ucAlignment, ucMode) Mmg_fn_vInitSpecificBlock (ucBlockId, g_uc##ModuleAbreviation##ModuleId, g_a_p_stMmgModuleBlocksInfo[g_uc##ModuleAbreviation##ModuleId], ulSize, ulMaxNbStaticMalloc, ucAlignment, ucMode)

#define Mmg_M_FreeBlock(ModuleAbreviation, ucBlockId) Mmg_fn_vFreeBlock (ucBlockId, g_uc##ModuleAbreviation##ModuleId, g_a_p_stMmgModuleBlocksInfo[g_uc##ModuleAbreviation##ModuleId])

#define Mmg_M_DeleteBlock(ModuleAbreviation, ucBlockId) Mmg_fn_vDeleteBlock (ucBlockId, g_uc##ModuleAbreviation##ModuleId, g_a_p_stMmgModuleBlocksInfo[g_uc##ModuleAbreviation##ModuleId])

#define Mmg_M_ucIsStaticMode(ucChannel) ((g_d_stCurrentModeInfo[ucChannel]).ucMode!= E_ucDynamic)

struct tdstBlockInfoPriv_;

typedef struct tdstChannelInfo_{
	unsigned long ulThreadId;
	unsigned char ucGroupId;
}tdstChannelInfo;

typedef struct tdstGeneralChannelsInfo_{
	unsigned char ucNbchannelUsed;
	unsigned char ucMAxNbChannel;
	tdstChannelInfo * d_stTabChannelInfo;
}tdstGeneralChannelInfo;

typedef struct tdstCurrentModeInfo_{
        unsigned char ucModuleId;
        unsigned char ucMode;
        void *p_vTdstBlockInfoOrTdstDynInfo;
}tdstCurrentModeInfo;

typedef struct tdstBlockInfo_{
	char * p_cBeginBlock;
	char * p_cEndBlock;
	char * p_cFirstFree;
	char * p_cMaxMem;
}tdstBlockInfo;

#include "ERM/CpaError.h"
#include "MMG/Specif/PC_CpaMmg.h"

#undef __CPAMMG_EXTERN
#ifdef __DeclareGlobalVariableInCpaMmg_h__
#define __CPAMMG_EXTERN
#else
#define __CPAMMG_EXTERN extern
#endif

__CPAMMG_EXTERN struct tdstBlockInfoPriv_ *g_a_p_stMmgModuleBlocksInfo[C_ucNbOfMaxModule];   /* 0x0050ACC0 */
__CPAMMG_EXTERN unsigned char g_a_ucBlocksNbInModule[C_ucNbOfMaxModule];   /* 0x0050B0E0 */

__CPAMMG_EXTERN struct tdstCurrentModeInfo_ * g_d_stCurrentModeInfo;   /* 0x0050B1E8 */

__CPAMMG_EXTERN tdstGeneralChannelInfo g_stGeneralChannelInfo;   /* 0x0050B1E0 */

/* 0x00403290 */
extern void Mmg_fn_cCheckAlignmentValidity (void);
/* 0x00403290 */
extern void Mmg_fn_vTestMallocIntegrityAt(void *p_vMemBlock);

extern void Mmg_fn_vInitSpecificBlock (unsigned char ucBlockId, unsigned char ucModuleId, struct tdstBlockInfoPriv_ *p_stMyBlocksInfo, unsigned long ulSize, unsigned long ulMaxNbStaticMalloc, unsigned char ucAlignment, unsigned char ucMode);

extern void Mmg_fn_vFreeBlock (unsigned char ucBlockId, unsigned char ucModuleId, struct tdstBlockInfoPriv_ *p_stMyBlocksInfo);

extern void Mmg_fn_vDeleteBlock (unsigned char ucBlockId, unsigned char ucModuleId, struct tdstBlockInfoPriv_ *p_stMyBlocksInfo);

extern void * fn_p_vStaAlloc (unsigned long ulSize, unsigned char ucChannel);
extern void fn_vStaFree (void *p_vMmgBlock, unsigned char ucChannel);
extern void * fn_p_vStaRealloc (void *p_vMmgBlock, unsigned long ulSize, unsigned char ucChannel);
extern void * fn_p_vGenAlloc (unsigned long ulSize, unsigned char ucChannel);
extern void fn_vGenFree (void *p_vMmgBlock, unsigned char ucChannel);
extern void * fn_p_vGenRealloc (void *p_vMmgBlock, unsigned long ulSize, unsigned char ucChannel);

extern void Mmg_fn_vWhereIs (void * p_vPtr, unsigned short *p_uwModuleBlockId, void ** pp_vBeginAdr);

extern void * Mmg_fn_p_vGiveTheBeginingAddress (unsigned short uwModuleBlockId);

extern unsigned char Mmg_fn_ucGiveChannelId(unsigned long ulThreadId, unsigned char ucGroupId);
/* 0x00443340 */
extern void Mmg_fn_vReleaseChannelId(unsigned char ucChannelId);

extern void Mmg_fn_vFirstInitMmgModule (unsigned char ucMAxNbChannel);
/* 0x00443490 */
extern void Mmg_fn_v_InitMmg(unsigned char ucModuleId, unsigned char ucMaxBlocksNb, unsigned long ulMaxNbDynamicMalloc);

extern void Mmg_fn_vStopMmgModule();

extern void Mmg_fn_v_SetModeAlloc(unsigned char ucModuleId, unsigned char ucNewMode, unsigned char ucChannel);
/* 0x004434E0 */
extern void Mmg_fn_v_StopMmg(unsigned char ucModuleId);

extern void Mmg_fn_vGiveInformationBlock(unsigned char ucModuleId, unsigned char ucBlockId, struct tdstBlockInfo_ *p_stMyBlockInfo);

extern void Mmg_fn_vSaveInformationBlock(unsigned char ucModuleId, unsigned char ucBlockId, struct tdstBlockInfo_ *p_stMyBlockInfo);

#endif
