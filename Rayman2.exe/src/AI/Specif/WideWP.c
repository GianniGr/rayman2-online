/*
 =======================================================================================
  Name        : WideWP.c
  Description : level data for targets with wide pointers: the waypoints, built from the
                32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original
                engine's console loader: AI/AIBase/Specif/u_LdWP.c, fn_h_LoadWaypoint)

  The console loader creates the waypoint from its record (vertex, radius, father
  super-object); the PC's image holds the waypoint itself.
 =======================================================================================
 */

#include <string.h>

#define _WP_D_WAYPOINT_FRIEND_

#include "AI.h"
#include "AI/WPWayPt.h"
#include "GAM/Specif/WideLoad.h"

/* WP_tdstWayPoint, retail layout (0x14 bytes) */
#define C_ulWayPointVertex          0x00
#define C_ulWayPointRadius          0x0C
#define C_ulWayPointSuperObject     0x10

WP_tdhWayPoint fn_h_LoadWaypoint(SNA_tdxWideAddress _xWayPoint)
{
    WP_tdhWayPoint hWayPoint;

    if (_xWayPoint == 0)
        return NULL;
    hWayPoint = (WP_tdhWayPoint)SNA_fn_p_vWideFind(_xWayPoint, eWideKindWayPoint);
    if (hWayPoint != NULL)
        return hWayPoint;
    hWayPoint = (WP_tdhWayPoint)SNA_fn_p_vWideAlloc(_xWayPoint, sizeof(struct WP_tdstWayPoint_));
    if (hWayPoint == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xWayPoint, eWideKindWayPoint, hWayPoint);
    hWayPoint->m_stVertex.xX = SNA_fn_fWideReadFloat(_xWayPoint + C_ulWayPointVertex);
    hWayPoint->m_stVertex.xY = SNA_fn_fWideReadFloat(_xWayPoint + C_ulWayPointVertex + 4);
    hWayPoint->m_stVertex.xZ = SNA_fn_fWideReadFloat(_xWayPoint + C_ulWayPointVertex + 8);
    hWayPoint->m_xRadius = SNA_fn_fWideReadFloat(_xWayPoint + C_ulWayPointRadius);
    hWayPoint->m_hSuperObject = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xWayPoint + C_ulWayPointSuperObject));
    return hWayPoint;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void WP_fn_vWideCheckWayPoint(void *_p_vNative, void *_p_vEngine)
{
    WP_tdhWayPoint p_stN = (WP_tdhWayPoint)_p_vNative;
    WP_tdhWayPoint p_stE = (WP_tdhWayPoint)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, m_stVertex);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xRadius);
    GAM_M_vWideCheckPointer(p_stN, p_stE, m_hSuperObject, eWideKindSuperObject);
}
