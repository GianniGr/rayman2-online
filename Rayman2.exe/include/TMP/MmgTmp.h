#ifndef __MmgTMP_h__
#define __MmgTMP_h__

#pragma once

#undef EXTERN
#if !defined(D_TMP_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif

enum e_ucGameStaticBlocks{
	E_ucTMPFixMemory,

	E_ucTMPLevelMemory,

	E_ucTMPMaxBlocksNb
};

#define C_ucTMPFirstBlockMemory E_ucTMPMemory

EXTERN tdstBlockInfo g_a_stTMPBlocksInfo[E_ucTMPMaxBlocksNb];

#endif
