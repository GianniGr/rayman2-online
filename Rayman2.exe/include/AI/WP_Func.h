#include "MTH/MTH3D.h"
#include "AI/WP_Handl.h"

#if !defined(ONLY_TYPES)

#ifdef _WP_D_DEFINE_WAYPOINTS_

#if !defined (__WP_WAYPOINTS_FUNCTIONS_PROTOS__)
#define __WP_WAYPOINTS_FUNCTIONS_PROTOS__

void WP_fnv_WayPoint_AddRef(WP_tdhWayPoint);
void WP_fnv_WayPoint_Release(WP_tdhWayPoint);

MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdhWayPoint);

void WP_fnv_WayPoint_ComputeLocation(WP_tdhWayPoint,MTH3D_tdstVector*);

#endif

#endif

#endif
