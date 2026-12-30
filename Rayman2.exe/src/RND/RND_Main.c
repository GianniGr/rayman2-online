#include "cpa_std.h"
#include <stdlib.h>
#include <string.h>

#include "ERM/CpaError.h"

#define D_RND_Input_StructureDefine
#define D_RND_Input_VariableDefine
#include "RND/RND.h"
#undef D_RND_Input_StructureDefine
#undef D_RND_Input_VariableDefine
#include "MTH/MTH_flt.h"
#include "app/regress.h"
#include "TMR/sdl_timer.h"   /* GetTickCount from the SDL timer */

#include "MMG/CpaMmg.h"

#include "RND/MemRND.h"

#define RND_M_vIncIndex(_lIndexNumber) \
{\
 RND_g_stRandomStructure.a_ulIndex[_lIndexNumber]++;\
 if (RND_g_stRandomStructure.a_ulIndex[_lIndexNumber]>=RND_g_stRandomStructure.ulSizeOfTable)\
  RND_g_stRandomStructure.a_ulIndex[_lIndexNumber] = 0;\
}

#define RND_M_ulGetRandomValue(_lIndexNumber)\
 (RND_g_stRandomStructure.p_ulTable[RND_g_stRandomStructure.a_ulIndex[_lIndexNumber]])

#include "GAM.h"
#include "MMG/Specif/PC_DscFile.h"

/* 0x00449A50 */
void __cdecl RND_fn_vFirstInitRandom(void)
{
    Erm_M_InitErrMsg(RND);
    Mmg_M_InitMmg(RND);
    Mmg_fn_cCheckAlignmentValidity();
    RND_g_stRandomStructure.hLastUsedIndex = 0;
}

/* 0x004a1f4c */
RND_tdxHandleToRandomIndex __cdecl RND_fn_hReserveANewHandleIndex(void)
{
    if (RND_g_stRandomStructure.hLastUsedIndex > RND_C_MaxIndex)
        M_RNDFatalError(E_uwRNDIncreaseRND_C_MaxIndex);
    RND_g_stRandomStructure.hLastUsedIndex++;
    return (RND_g_stRandomStructure.hLastUsedIndex - 1);
}

/* 0x00449AE0 */
void __cdecl RND_fn_vComputeRandomTable(void)
{
    unsigned long i;

    if (SNA_fn_ucGetLoadType() == 2)
        srand(0xDEADBEEFu);
    else
#ifdef RAYMAN2_REGRESS
        srand(REGRESS_fn_bActive() ? REGRESS_C_ulRandSeed : GetTickCount());
#else
        srand(GetTickCount());
#endif /* RAYMAN2_REGRESS */

    RND_g_stRandomStructure.ulMaxValueInTable = 0;
    for (i = 0; i < RND_g_stRandomStructure.ulSizeOfTable; i++) {
        RND_g_stRandomStructure.p_ulTable[i] = (unsigned long)rand();
    }

    RND_fn_vRemapRandomTable();
}

/* 0x00449B40 */
void __cdecl RND_fn_vRemapRandomTable(void)
{
    unsigned long  i;
    unsigned long  ulMinValueInTable;

    ulMinValueInTable = RND_g_stRandomStructure.p_ulTable[0];
    RND_g_stRandomStructure.ulMaxValueInTable = 0;
    for (i = 0; i < RND_g_stRandomStructure.ulSizeOfTable; i++) {
        if (RND_g_stRandomStructure.p_ulTable[i] < ulMinValueInTable)
            ulMinValueInTable = RND_g_stRandomStructure.p_ulTable[i];
    }

    for (i = 0; i < RND_g_stRandomStructure.ulSizeOfTable; i++) {
        RND_g_stRandomStructure.p_ulTable[i] -= ulMinValueInTable;
        if (RND_g_stRandomStructure.p_ulTable[i] > RND_g_stRandomStructure.ulMaxValueInTable)
            RND_g_stRandomStructure.ulMaxValueInTable = RND_g_stRandomStructure.p_ulTable[i];
    }

    RND_g_stRandomStructure.ulMaxValueInTable ++;
    RND_g_stRandomStructure.xInverseMaxValueInTable = MTH_M_xDiv(MTH_C_ONE * MTH_C_ONE, MTH_M_xLongToReal(RND_g_stRandomStructure.ulMaxValueInTable));

       memset( RND_g_stRandomStructure.a_ulIndex, 0, RND_C_MaxIndex*sizeof(unsigned long) );
}

/* 0x00449BE0 */
void RDN_fn_vSetRandomSeed(RND_tdxHandleToRandomIndex _lIndexNumber, long _lNewSeed)
{
    unsigned long ulValue;

    if (_lNewSeed < 0)
        ulValue = 0;
    else
        ulValue = (unsigned long)_lNewSeed % RND_g_stRandomStructure.ulSizeOfTable;
    RND_g_stRandomStructure.a_ulIndex[_lIndexNumber] = ulValue;
}

/* 0x00449C10 */
unsigned long RND_fn_ulGetUnsignedLongRandomValue(RND_tdxHandleToRandomIndex _lIndexNumber,unsigned long _ulMin,unsigned long _ulMax)
{
 unsigned long ulValue;

 ulValue = (_ulMin + ((1+_ulMax-_ulMin)*RND_M_ulGetRandomValue(_lIndexNumber))/(RND_g_stRandomStructure.ulMaxValueInTable+1));

 RND_M_vIncIndex(_lIndexNumber);
 return (ulValue);
}

long RND_fn_lGetLongRandomValue(RND_tdxHandleToRandomIndex _lIndexNumber,long _lMin,long _lMax)
{
 long lValue;
 lValue = (_lMin + ((_lMax+1-_lMin)*(long)RND_M_ulGetRandomValue(_lIndexNumber))/(RND_g_stRandomStructure.ulMaxValueInTable+1));

 RND_M_vIncIndex(_lIndexNumber);
 return (lValue);
}

/* 0x00449C70 */
MTH_tdxReal __cdecl RND_fn_xGetRealRandomValue(RND_tdxHandleToRandomIndex _lIndexNumber,
                                               MTH_tdxReal _xMin, MTH_tdxReal _xMax)
{
 MTH_tdxReal xValue;

    /* the retail compiler loads the table value exactly and keeps the whole expression on the
     * x87 stack (53 bits), rounding once at the return (MTH/MTH_def.h; docs/DEVIATIONS.md 39) */
    xValue = (MTH_tdxReal)( ((double)_xMax - _xMin)
             * (double)RND_M_ulGetRandomValue(_lIndexNumber)
             * RND_g_stRandomStructure.xInverseMaxValueInTable + _xMin );
 RND_M_vIncIndex(_lIndexNumber);
 return (xValue);
}
