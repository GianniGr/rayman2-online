#if !defined(__SAI_struc_h__)
#define __SAI_struc_h__

#include "SAI/SAI_Enum.h"

#undef EXTERN
#if !defined(D_SAI_Input_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif

typedef __int64 tdLong64;

#pragma pack(push, 4)

typedef struct tdstPointerData_
{
 void *p_vPointer;
 unsigned short uwBlocAndModuleID;
} tdstPointerData;

typedef struct tdstArrayData_
{
 unsigned char *p_ucPointer;
 unsigned long ulArraySize;
} tdstArrayData;

typedef struct tdstBooleanData_
{
 unsigned char ucBitPosition;
 unsigned char ucCharData;
} tdstBooleanData;

union SAI_tduData_
{
 unsigned char           ucCharData;
 unsigned short          uwShortData;
 unsigned long           ulLongData;
 tdLong64                i64Long64Data;
 struct tdstPointerData_ stPointerData;
 struct tdstArrayData_   stArrayData;
 struct tdstBooleanData_ stBooleanData;
};

typedef struct SAI_tdstListEntry_
{
 struct SAI_tdstListEntry_ * p_stNextEntry;

 void *p_vDataPointer;

 union SAI_tduData_ uData;
 SAI_tdeFlags   eFlags;
 unsigned char  ucMemoryLevel;
 unsigned char  ucDummy;
} SAI_tdstListEntry;

#pragma pack(pop)

typedef SAI_tdstListEntry *SAI_tdxHandleToListEntry;

typedef struct SAI_tdstInternalStructure_
{
 struct SAI_tdstListEntry_ * p_stFirstEntry;
 struct SAI_tdstListEntry_ * p_stLastEntry;

} SAI_tdstInternalStructure;

EXTERN struct SAI_tdstInternalStructure_ SAI_g_stInternalStructure;

#undef EXTERN

#endif
