#ifndef __SHW_FUNCT_H__
#define __SHW_FUNCT_H__

#include "SPO/HieHand.h"
#include "GLD/GLD_Pub.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"

/* 0x0044C570 */
extern void SHW_fn_vDrawShadow( struct GLD_tdstViewportAttributes_ *p_stVpt,
            HIE_tdxHandleToSuperObject hHandleOfCharacter,
            HIE_tdxHandleToSuperObject _hSprObjSector,
            long SectorDrawmask
            );

/* 0x0044C310 */
extern void SHW_fn_vInitShadow(GLD_tdhDevice _hGLDDevice);

/* 0x0044C440 */
extern void SHW_fn_vInitShadowCounter(void);

extern ACP_tdxBool SHW_fn_bIntersectShadowSuperObjectLevel1(
                  MTH3D_tdstVector           *p_stVertexA,
                  MTH3D_tdstVector           *p_stVertexB,
                  MTH3D_tdstVector           *p_ststVectAB,
                  HIE_tdxHandleToSuperObject _hSprObj,
                  MTH3D_tdstVector           *p_stPickedPoint,
                  HIE_tdxHandleToSuperObject *p_hPickedSprObj,
                  ACP_tdxHandleOfObject      *p_hPickedObject,
                  ACP_tdxIndex               *p_xPickedElement,
                  ACP_tdxIndex               *p_xPickedFace,
                  MTH3D_tdstVector           *pstGlobalNormalOfPickedFace,
                  HIE_tdxHandleToSuperObject hHandleOfCharacter);

void SHW_fn_vReInitShadowForMapChange(void);

#endif
