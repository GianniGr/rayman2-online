#include <stddef.h>

#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"

#define __DeclareGlobalFunctionPointersVariableGmt_h__
#include "GMT/GmtStruc.h"
#undef __DeclareGlobalFunctionPointersVariableGmt_h__
#include "GMT/GmtFunct.h"
#include "GMT/GmtProto.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtVProt.h"
#include "ERM/CpaError.h"

/* 0x0042DAA0 */
void __cdecl GMT_fn_vInitFor3DOS(void)
{
    GMT_p_fn_hVirtualCreate = &GMT_fn_hCreateFor3DOS;
    GMT_p_fn_vVirtualCopy   = &GMT_fn_vCopyFor3DOS;

    GMT_p_fn_vVirtualDestroy = &GMT_fn_vDestroyFor3DOS;
    GMT_fn_vInitGameMaterialErrorAndMemory();
}
