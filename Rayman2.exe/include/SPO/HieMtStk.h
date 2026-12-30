#ifndef __HIEMTSTK_H__
#define __HIEMTSTK_H__

#include "acp_base.h"
#include "HDL/HDL.h"
#include "GEO.h"
#include "POS.h"

	#define HIE_C_lMaxMatrixInStack	50

#define HIE_C_lStackFull 200
#define HIE_C_lStackEmpty 201

#define OK 1
#define NOK 0

extern GEO_tdxHandleToMatrix HIE_g_hCurrentMatrix ;
extern long HIE_g_lNbMatrixInStack ;
extern long HIE_g_lNbMatrixInCameraStack;
extern POS_tdstCompletePosition HIE_g_a_stCameraMatrixStack[HIE_C_lMaxMatrixInStack + 1];

extern 
void HIE_fn_vCreateMatrixStack(void);

extern 
void HIE_fn_vDestroyMatrixStack(void);

extern void
HIE_fn_vInitMatrixStack(void) ;

extern ACP_tdxBool
HIE_fn_bLoadIdentity(void);

extern ACP_tdxBool
HIE_fn_bPopMatrix(void);

extern ACP_tdxBool
HIE_fn_bLoadMatrix(GEO_tdxHandleToMatrix _hMatrix);

extern void
HIE_fn_vResetMatrixStack(void);

extern GEO_tdxHandleToMatrix
GEO_fn_hCreateMatrix(void);

extern void
GEO_fn_vDestroyMatrix(GEO_tdxHandleToMatrix _hMatrix);

#define GEO_M_vCopyMatrix(a,b) {POS_fn_vCopyMatrix((a),(b));}

extern ACP_tdxBool
HIE_fn_bStoreMatrix( GEO_tdxHandleToMatrix _hMatrix );

extern ACP_tdxBool
HIE_fn_bInitCameraMatrixStack(GLD_tdxHandleToViewportAttributes _hVpt);

/* the matrix to world the object on top of the camera matrix stack is drawn with, and its push */
extern POS_tdstCompletePosition *HIE_fn_p_stGetDrawnMatrix(void);
extern void HIE_fn_vSetDrawnMatrix(long _lIndex, POS_tdstCompletePosition *_p_stLocalMatrix);

extern ACP_tdxBool
HIE_fn_bPushOnCameraMatrixStack(GEO_tdxHandleToMatrix _hMatrix);

extern ACP_tdxBool
HIE_fn_bStoreOnCameraMatrixStack(GEO_tdxHandleToMatrix _hMatrix);

extern ACP_tdxBool
HIE_fn_bPopOnCameraMatrixStack();

extern void HIE_fn_vSetCurrentInCamCoordsMatrix (POS_tdstCompletePosition  *p_stMatrix);

extern POS_tdstCompletePosition * HIE_fn_pGetCurrentInCamCoordsMatrix (void);

#endif
