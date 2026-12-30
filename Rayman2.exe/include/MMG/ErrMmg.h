#ifndef __MMG_ERRMMG_H__
#define __MMG_ERRMMG_H__

#include "ERM/CpaError.h"

typedef enum e_uwMmgErrNumber_{
	E_uwMmgFatalErr,

	E_uwMmgPbInvalidMallocInfo,
	E_uwMmgPbAlignmentBlock,
	E_uwMmgPbDynAllacationAlignment,
	E_uwMmgPbDynOverflowBefore,
	E_uwMmgPbDynOverflowAfter,
	E_uwMmgPbStaOverflowBefore,
	E_uwMmgPbStaOverflowAfter,
	E_uwMmgPbOverflowBefore,
	E_uwMmgPbOverflowAfter,
	E_uwMmgPbTooManyAllacation,
	E_uwMmgPbVirtualAlloc,
	E_uwMmgPbInvalidBlock,
	E_uwMmgPbInvalidStaticAddress,
	E_uwMmgPbInvalidModuleId,
	E_uwMmgPbInvalidBlockId,
	E_uwMmgPbNoStaticMemory,
	E_uwMmgPbAccessMemoryDenied,
	E_uwMmgPbInvalNbOfChannel,
	E_uwMmgPbTooManyChannel,
	E_uwMmgPbInFirstInitMmgModule,
	E_uwMmgPbInInitMmg,
	E_uwMmgPbInInitBlock,

	E_uwMmgPbCanNotInitMmg,
	E_uwMmgPbCanNotUseDynMode,
	E_uwMmgPbBagMode,

	E_uwMmgPbAlignmentAllocationRequested,
	E_uwMmgPbOverFlowBeforeOnTheRemainTag,
	E_uwMmgPbNoAvailableFunctionForBlockWithoutFree,

	E_uwMmgStartOfWarning,

	E_uwMmgPbDynamicFree,

	E_uwMmgPbAllocateBlock,
	E_uwMmgPbDynAllacateMemory,
	E_uwMmgPbDynAddressNotValid,
	E_uwMmgPbStaAddressNotValid,
	E_uwMmgPbBLockFull,
	E_uwMmgPbSpaceForDebugInformationIsFull,
	E_uwMmgPbDeleteBlock,
	E_uwMmgPbSizeOfAllocIs0,
	E_uwMmgPbFreeofNULL,
	E_uwMmgPbBbFree,
	E_uwMmgPbDftChannelCannotBeFree,
	E_uwMmgPbInvalChannel,
	E_uwMmgInvalidGroup,
	E_uwMmgErrNumber
} e_uwMmgErrNumber;

#undef __ERRMMG_EXTERN
#ifndef __DeclareGlobalVariableErrMmg_h__
#define __ERRMMG_EXTERN extern
#else
#define __ERRMMG_EXTERN
#endif

__ERRMMG_EXTERN unsigned char g_ucMmgModuleId
#if defined(__DeclareGlobalVariableErrMmg_h__)
= C_ucModuleNotInitialized
#endif
;

#endif
