#include <stddef.h>
#include "acp_base.h"
#include "MTH/MTH_flt.h"

#include "AI.h"
#include "FON/fontext.h"
#include "GAM.h"
#include "MEC.h"
#include "MEC/MecBase.h"

#include "AI/AITools.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH2D.h"
#include "GEO.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "POS.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtSyst.h"
#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"

#define _WP_D_WAYPOINT_FRIEND_
#include "AI/WPWayPt.h"
#undef _WP_D_WAYPOINT_FRIEND_

#include "GAM/Actions/cineinfo.h"

#define WP_M_vWayPointAssert(_Expr,_Error) M_AI_DEBUG_ASSERT(_Expr,_Error)

/* 0x00487830 */
void WP_fnv_WayPoint_GetVertex
(
 WP_tdhWayPoint _hWayPoint,
 MTH3D_tdstVector*_pstVector
)
{
 WP_M_vWayPointAssert
 (
    (_hWayPoint!=WP_C_hWayPointInvalid)
  &&(_pstVector),
  E_uwAIFatalInvalidParameter
 );

 WP_M_vWayPointGetVertex(_hWayPoint,_pstVector);
}

/* 0x00487850 */
MTH_tdxReal WP_fnx_WayPoint_GetRadius
(WP_tdhWayPoint _hWayPoint)
{
 WP_M_vWayPointAssert(_hWayPoint!=WP_C_hWayPointInvalid,E_uwAIFatalInvalidParameter);

 return WP_M_xWayPointGetRadius(_hWayPoint);
}

/* 0x00487860 */
void WP_fnv_WayPoint_ComputeLocation( WP_tdhWayPoint _hWayPoint, MTH3D_tdstVector*_p_stVertex)
{
	MTH3D_tdstVector stWPVertex;
	POS_tdxHandleToPosition hGlobalMatrix;

	WP_M_vWayPointAssert ( (_hWayPoint!=WP_C_hWayPointInvalid) && (_p_stVertex), E_uwAIFatalInvalidParameter );

	if (WP_M_hWayPointGetSuperObject(_hWayPoint))
	{
		WP_M_vWayPointGetVertex(_hWayPoint,&stWPVertex);
		hGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix (WP_M_hWayPointGetSuperObject(_hWayPoint));
		POS_fn_vMulMatrixVertex( _p_stVertex, HIE_fn_hGetSuperObjectGlobalMatrix (WP_M_hWayPointGetSuperObject(_hWayPoint)), &stWPVertex );
	}
	else
		WP_M_vWayPointGetVertex(_hWayPoint,_p_stVertex);
}
