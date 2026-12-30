
#if !defined(__WPWAYPT_TYPES__)
#define __WPWAYPT_TYPES__

#if !defined(ONLY_TYPES)
#define WPWAYPT_UNDEF
#define ONLY_TYPES
#endif

#include "acp_base.h"
#include "SPO/HieHand.h"

#include "MTH/MTH3D.h"

#define _WP_D_DEFINE_WAYPOINTS_
#include "AI/WP_Handl.h"
#include "AI/WP_Func.h"

#if defined(WPWAYPT_UNDEF)
#undef ONLY_TYPES
#undef WPWAYPT_UNDEF
#endif

#ifdef _WP_D_WAYPOINT_FRIEND_
typedef struct WP_tdstWayPoint_
{
	MTH3D_tdstVector		m_stVertex;
	MTH_tdxReal				m_xRadius;
	HIE_tdxHandleToSuperObject m_hSuperObject;
}WP_tdstWayPoint;
#endif

#endif

#if !defined(ONLY_TYPES)

#if !defined(__WPWAYPT_VARS__)
#define __WPWAYPT_VARS__

#undef WP_WAYPOINT_EXTERN
#define WP_WAYPOINT_EXTERN extern

#endif

#if !defined (__WPWAYPT_PROTOS__)
#define __WPWAYPT_PROTOS__

#if defined(_WP_D_WAYPOINT_FRIEND_)

#define WP_M_vWayPointGetStructureField(_hWayPt,_pxPointer,_SlotName)\
 (*(_pxPointer) = (_hWayPt)->m_st##_SlotName)
#define WP_M_xWayPointGetScalarField(_hWayPt,_Prefix,_SlotName)\
 ((_hWayPt)->m_##_Prefix ##_SlotName)
#define WP_M_vWayPointSetStructureField(_hWayPt,_pxPointer,_SlotName)\
 ((_hWayPt)->m_st##_SlotName = *(_pxPointer))
#define WP_M_vWayPointSetScalarField(_hWayPt,_xScalar,_Prefix,_SlotName)\
 ((_hWayPt)->m_##_Prefix ##_SlotName = (_xScalar))

#define WP_M_uwWayPointSizeOf()\
 ((unsigned short)(sizeof(struct WP_tdstWayPoint_)))

#else

#define WP_M_vWayPointGetStructureField(_hWayPt,_pxPointer,_SlotName)\
 (WP_fnv_WayPoint_Get##_SlotName(_hWayPt,_pxPointer))
#define WP_M_xWayPointGetScalarField(_hWayPt,_Prefix,_SlotName)\
 (WP_fn##_Prefix_WayPoint_Get##_SlotName(_hWayPt))
#define WP_M_vWayPointSetStructureField(_hWayPt,_pxPointer,_SlotName)\
 (WP_fnv_WayPoint_Set##_SlotName(_hWayPt,_pxPointer))
#define WP_M_vWayPointSetScalarField(_hWayPt,_xScalar,_Prefix,_SlotName)\
 (WP_fnv_WayPoint_Set##_SlotName(_hWayPt,_xScalar))

#define WP_M_uwWayPointSizeOf()\
 WP_fnuw_WayPoint_SizeOf()
#endif

#define WP_M_vWayPointGetVertex(_hWayPt,_pstVertex)\
 WP_M_vWayPointGetStructureField(_hWayPt,_pstVertex,Vertex)
#define WP_M_vWayPointSetVertex(_hWayPt,_pstNuevoVertex)\
 WP_M_vWayPointSetStructureField(_hWayPt,_pstNuevoVertex,Vertex)

#define WP_M_xWayPointGetRadius(_hWayPt)\
 WP_M_xWayPointGetScalarField(_hWayPt,x,Radius)
#define WP_M_vWayPointSetRadius(_hWayPt,_xNuevoRadius)\
 WP_M_vWayPointSetScalarField(_hWayPt,_xNuevoRadius,x,Radius)

#define WP_M_hWayPointGetSuperObject(_hWayPt)\
 WP_M_xWayPointGetScalarField(_hWayPt,h,SuperObject)
#define WP_M_vWayPointSetSuperObject(_hWayPt,_hNuevoSuperObj)\
 WP_M_vWayPointSetScalarField(_hWayPt,_hNuevoSuperObj,h,SuperObject)

#define WP_M_ucWayPointGetUsedCount(_hWayPt)\
 WP_M_xWayPointGetScalarField(_hWayPt,uc,UsedCount)
#define WP_M_vWayPointSetUsedCount(_hWayPt,_ucNuevoUsedCount)\
 WP_M_vWayPointSetScalarField(_hWayPt,_ucNuevoUsedCount,uc,UsedCount)

void fn_vDrawWayPoint(struct WP_tdstWayPoint_ *p_stWayPt);

WP_tdhWayPoint WP_fnh_WayPoint_Create(void);

void WP_fnv_WayPoint_Destroy(WP_tdhWayPoint);

void WP_fnv_WayPoint_AddRef(WP_tdhWayPoint);
void WP_fnv_WayPoint_Release(WP_tdhWayPoint);

WP_tdhWayPoint WP_fnh_WayPoint_Build(MTH3D_tdstVector*,MTH_tdxReal,HIE_tdxHandleToSuperObject);

WP_tdhWayPoint WP_fnh_WayPoint_Duplicate(WP_tdhWayPoint);

void WP_fnv_WayPoint_Copy(WP_tdhWayPoint,WP_tdhWayPoint);

unsigned short WP_fnuw_WayPoint_SizeOf(void);

void WP_fnv_WayPoint_GetVertex(WP_tdhWayPoint,MTH3D_tdstVector*);
void WP_fnv_WayPoint_SetVertex(WP_tdhWayPoint,MTH3D_tdstVector*);

MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdhWayPoint);
void WP_fnv_WayPoint_SetRadius(WP_tdhWayPoint,MTH_tdxReal);

HIE_tdxHandleToSuperObject WP_fnh_WayPoint_GetSuperObject(WP_tdhWayPoint);
void WP_fnv_WayPoint_SetSuperObject(WP_tdhWayPoint,HIE_tdxHandleToSuperObject);

unsigned char WP_fnuc_WayPoint_GetUsedCount(WP_tdhWayPoint);
void WP_fnv_WayPoint_SetUsedCount(WP_tdhWayPoint,unsigned char);

void WP_fnv_WayPoint_Invalidate(WP_tdhWayPoint*);
ACP_tdxBool WP_fnb_WayPoint_IsValid(WP_tdhWayPoint);
ACP_tdxBool WP_fnb_WayPoint_IsInvalid(WP_tdhWayPoint);

ACP_tdxBool WP_fnb_WayPoint_IsDynamic(WP_tdhWayPoint);
ACP_tdxBool WP_fnb_WayPoint_IsStatic(WP_tdhWayPoint);

void WP_fn_vReloadWPGraph(char* szNameOfGraph);

struct SCR_tdst_Link_Table_ *WP_fnp_WayPoint_GetLinkTable (void);

void WP_fnv_WayPoint_ComputeLocation(WP_tdhWayPoint,MTH3D_tdstVector*);

#endif

#endif
