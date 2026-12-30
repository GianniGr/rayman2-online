#ifndef __HIEFUNC_H__
#define __HIEFUNC_H__

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "SPO/HieHand.h"

extern void SPO_ReinitSuperimposedArray(void) ;

extern HIE_tdxHandleToSuperObject HIE_fn_hGetElementFormFixViewport ( ACP_tdxIndex xIndex ) ;

extern GEO_tdxHandleToMatrix HIE_fn_hGetSuperObjectGlobalMatrixAtT0(HIE_tdxHandleToSuperObject _hSprObj);

extern GLI_tdxHandleToLight HIE_fn_hGetSuperObjectLight(HIE_tdxHandleToSuperObject _hSprObj);
extern void HIE_fn_vSetSuperObjectLight(HIE_tdxHandleToSuperObject _hSprObj, GLI_tdxHandleToLight _hLight);

extern void HIE_fn_vSetSuperObjectExcluLight(HIE_tdxHandleToSuperObject _hSprObj, unsigned char _bExcluLight);

extern void SPO_ReinitSuperimposedArray(void);

extern void  HIE_fn_SO_vSetSuperimposedFlag (HIE_tdxHandleToSuperObject _hSO) ;
extern void HIE_fn_SO_vClearSuperimposedFlag(HIE_tdxHandleToSuperObject _hSO) ;

extern void HIE_fn_v_TurnSemiLookAt ( GLD_tdxHandleToViewportAttributes	hVpt, HIE_tdxHandleToSuperObject hSprObj ) ;
extern void HIE_fn_v_TurnLookAt ( GLD_tdxHandleToViewportAttributes	hVpt, HIE_tdxHandleToSuperObject hSprObj ) ;
extern MTH3D_tdstVector *HIE_fn_xGetSemiLookAtVector (HIE_tdxHandleToSuperObject _hSprObj) ;

extern void HIE_fn_vGetParallelBoxFromBoundingVolume(MTH3D_tdstVector * _p_stMaxBoxPoint,
																MTH3D_tdstVector * _p_stMinBoxpoint,
																ACP_tdxHandleOfObject _hBoundingVolume);

extern void HIE_fn_vSetMagnetModification(HIE_tdxHandleToSuperObject _hSprObj, ACP_tdxBool xModified);
extern ACP_tdxBool HIE_fn_bGetMagnetModification(HIE_tdxHandleToSuperObject _hSprObj);

extern void HIE_fn_SO_vSetVisible( HIE_tdxHandleToSuperObject _hSO );
extern void HIE_fn_SO_vSetInvisible( HIE_tdxHandleToSuperObject _hSO );
extern ACP_tdxBool HIE_fn_SO_bIsVisible( HIE_tdxHandleToSuperObject _hSO );

#endif
