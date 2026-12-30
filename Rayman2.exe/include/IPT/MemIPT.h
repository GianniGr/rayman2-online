#ifndef __IPT_MEM_H__
#define __IPT_MEM_H__

#pragma once

enum e_ucIPTStaticBlocks
{
	E_ucIPTMemoryBlock,
	E_ucIPTMaxBlocksNb
};

#undef EXTERN
#if !defined(D_IPT_Input_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif

EXTERN tdstBlockInfo g_a_stIPTBlocksInfo[E_ucIPTMaxBlocksNb];

#undef EXTERN

#endif
