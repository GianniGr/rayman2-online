#ifndef RAYMAN2_GAM_MSWAY_H
#define RAYMAN2_GAM_MSWAY_H

typedef struct tdstMSWay_ * MS_tdxHandleToMSWay;

#ifdef D_MSWay_StructureDefine
typedef struct tdstMSWay_
{
 WP_tdHandleOfGraph m_hPath ;
 long m_lIndex ;
 char m_bIsCircular;
} tdstMSWay;
#endif

#define MSWAY_M_hInvalidMsWayHandle ((MS_tdxHandleToMSWay)NULL)

#define MSWAY_M_hGetMSWayFromEngineObject(_EngineObject)\
 ((_EngineObject)->h_MSWay)

struct WP_tdstWayPoint_;
long __cdecl MSWay_fn_lGetNumberWayPointInPath(MS_tdxHandleToMSWay hWay);            /* 0x004170B0 */
long __cdecl MSWay_fn_lGetCurrentIndexInPath(MS_tdxHandleToMSWay hWay);             /* 0x004170D0 */
long __cdecl MSWay_fn_lGetLastIndexInPath(MS_tdxHandleToMSWay hWay);               /* 0x004170F0 */
long __cdecl MSWay_fn_lGetFirstIndexInPath(MS_tdxHandleToMSWay hWay);              /* 0x00417110 */
long __cdecl MSWay_fn_lSetCurrentIndexInPath(MS_tdxHandleToMSWay hWay, long _lIndex);        /* 0x00417130 */
long __cdecl MSWay_fn_lIncrementCurrentIndexInPath(MS_tdxHandleToMSWay hWay, int iStep);   /* 0x004171B0 */
struct WP_tdstWayPoint_ * __cdecl MSWay_fn_hGetWayPointOfPath(MS_tdxHandleToMSWay hWay, int iIndex);            /* 0x00417210 */
long  __cdecl MSWay_fn_lLookForWPInMSWay(MS_tdxHandleToMSWay _hWay, struct WP_tdstWayPoint_ *_hWayPoint);        /* 0x00417170 */
unsigned long __cdecl MSWay_fn_ulGetCapsForNextWayPointOfPath(MS_tdxHandleToMSWay hWay, int iIndex); /* 0x00417260 */
long __cdecl MSWay_fn_lGetWeightForNextWayPointOfPath(MS_tdxHandleToMSWay hWay, int iIndex);  /* 0x00417360 */
long __cdecl MSWay_fn_lChangeWeightForNextWayPointOfPath(MS_tdxHandleToMSWay hWay, int iIndex, long lWeight); /* 0x004173E0 */
long __cdecl MSWay_fn_lChangeCapsForNextWayPointOfPath(MS_tdxHandleToMSWay hWay, int iIndex, unsigned long ulNewCaps, long lValue); /* 0x004172E0 */

#include "GAM/InitEnum.h"
struct WP_tdstGraph_;   /* file scope: the prototypes below name it */
struct tdstEngineObject_;
/* 0x00412BD0 */
extern unsigned long fn_ulMSWaySizeOf();
extern void fn_vMSWayAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToMSWay fn_h_MSWayRealAlloc();
extern void fn_vMSWayFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vMSWayInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vMSWayDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vMSWayCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

/* 0x00417040 */
void MSWay_fn_vDesinitPath(MS_tdxHandleToMSWay hWay) ;

void MSWay_fn_vSetPath(MS_tdxHandleToMSWay hWay, struct WP_tdstGraph_ *hPath, char _bIsCircular);

#endif
