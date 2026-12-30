#include <math.h>
#include "acp_base.h"
#include "MTH/MTH_def.h"
#include "MTH/MTH_flt.h"

unsigned long MTH_g_a2048_fInvSquareRootTable[2048];   /* 0x0050BB60 */
unsigned long MTH_g_a2048_fSquareRootTable[1024*2];    /* 0x0050DB80 */
unsigned long MTH_g_a1024_fInverse[1024];              /* 0x0050FBA0 */
double MTH_gs_dDecal;

/* 0x4B72D8 */
unsigned char MTH_g_bTablesInitialised = 0;

/* 0x004445E0 */
void MTH_PC_vBuildSquareRootTable(void)
{
    float xTmp;
    int   i;
    for (i = 0; i < 1024; i++) {
        xTmp = (float)sqrt(i * (1.0f / 1024.0f) - -1.0);
        MTH_g_a2048_fSquareRootTable[i + 1024] = MTH_M_lInterpretFloatAsLong(xTmp) & 0x7FFFFF;
        xTmp = (float)(sqrt(2.0) * sqrt(i * (1.0f / 1024.0f) - -1.0));
        MTH_g_a2048_fSquareRootTable[i] = MTH_M_lInterpretFloatAsLong(xTmp) & 0x7FFFFF;
    }
}

/* 0x00444660 */
void MTH_PC_vBuildInverseTable(void)
{
    long  i;
    float xValue;
    float xInverse;

    for (i = 0; i < 1024; i++) {
        xValue = i / 1024.0f;
        xInverse = 1.0f / (xValue + 1.0f);
        MTH_g_a1024_fInverse[i] = MTH_M_ulInterpretFloatAsLong(xInverse) & 0x7FFFFF;
    }
    MTH_g_a1024_fInverse[0] = 0x800000;
}

/* 0x0050bb60 */
void MTH_PC_vBuildInvSquareRootTable(void)
{
    float xTmp;
    int   i;
    for (i = 0; i < 1024; i++) {
        xTmp = (float)(2.0 / sqrt(i * (1.0f / 1024.0f) - -1.0));
        MTH_g_a2048_fInvSquareRootTable[i + 1024] = MTH_M_ulInterpretFloatAsLong(xTmp) & 0x7FFFFF;
        xTmp = (float)(sqrt(2.0) / sqrt(i * (1.0f / 1024.0f) - -1.0));
        MTH_g_a2048_fInvSquareRootTable[i] = (MTH_M_ulInterpretFloatAsLong(xTmp) & 0x7FFFFF) + 0x800000;
    }
    MTH_g_a2048_fInvSquareRootTable[1024] = 0x800000;
}

/* 0x004b72d8 */
void MTH_fn_vInit(void)
{

    MTH_gs_dDecal = pow(2.0, 51.0) * 3.0;

    if (MTH_g_bTablesInitialised == 0) {
        MTH_PC_vBuildSquareRootTable();      /* 0x004445e0 */
        MTH_PC_vBuildInverseTable();         /* 0x00444660 */
        MTH_PC_vBuildInvSquareRootTable();   /* 0x004446c0 */
        MTH_g_bTablesInitialised = 1;
    }
}
