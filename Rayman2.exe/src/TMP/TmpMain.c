#define D_TMP_VariableDefine

#include "ERM/CpaError.h"

#include "TMP/Tmp_Ext.h"
#include "TMP/ErmTmp.h"
#include "MMG/CpaMmg.h"

#undef D_TMP_VariableDefine
#include "TMP/MmgTmp.h"

/* 0x0045dbb0 */
void TMP_fn_vFirstInit(void)
{
    Erm_M_InitErrMsg(TMP);
    Mmg_M_InitMmg(TMP);
    Mmg_fn_cCheckAlignmentValidity();
}
