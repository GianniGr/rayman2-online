#include "acp_base.h"
#include "MEC.h"
#include "POS.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"
#include "MEC/MecBase.h"
#include "MEC/MECTools.h"
#include "GMT/GmtFunct.h"

#define MEC_M_hGetMechanicsMaterial(_hGameMat) \
    GMT_fn_hGetMechanicsMaterial((GMT_tdxHandleToGameMaterial)(_hGameMat))

#include "MEC/MECDef.h"
#include "HIE/HieSpObj.h"
#include "GAM.h"

#include "GAM/Actions/StdGame.h"

#include <string.h>
DNM_tdstReport *__cdecl DNM_p_stReportDefaultInit(DNM_tdstReport *_p_stReport)
{
    memset ( _p_stReport, 0, sizeof(DNM_tdstReport) );

    return _p_stReport;
}

#include "MEC/dnmdynam.h"

#include "MEC/mbase.h"

#include "HDL/HDL.h"

#include "MEC/DNMRepor.h"
#ifdef ACP_PC_RETAIL_LAYOUT
typedef char DNM_ct_assert_report_size[(sizeof(DNM_tdstReport) == 0x16C) ? 1 : -1];
#endif
