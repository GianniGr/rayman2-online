#if !defined(__RND_Str_H__)
#define __RND_Str_H__

#pragma once

#include "MTH/MTH3D.h"
#include "RND/RND_Main.h"

#define RND_C_MaxIndex 50

#if defined(D_RND_Input_StructureDefine)
struct RND_tdstRandom_
{
 unsigned long ulSizeOfTable;
 unsigned long a_ulIndex[RND_C_MaxIndex];
 RND_tdxHandleToRandomIndex hLastUsedIndex;
 unsigned long ulMaxValueInTable;

 MTH_tdxReal xInverseMaxValueInTable;
 unsigned long *p_ulTable;
};
#endif

#undef EXTERN
#if !defined(D_RND_Input_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif

EXTERN struct RND_tdstRandom_ RND_g_stRandomStructure;

#undef EXTERN

#endif
