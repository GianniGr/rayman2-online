
#ifndef PRT_PRTSYST_H
#define PRT_PRTSYST_H

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"

 #define PRT_EXTERN

#define PRT_C_xNullParticles      0
#define PRT_C_xBubbleParticles    1
#define PRT_C_xPointParticles     2
#define PRT_C_xSegmentParticles   3
#define PRT_C_xSpriteParticles    4
#define PRT_C_xTriangleParticles  5
#define PRT_C_xRectangleParticles 6

typedef struct PRT_tdstParticlesSystem_
{
  ACP_tdxIndex xNbParticles;
  ACP_tdxIndex xNbActiveParticles;
  MTH3D_tdstVector *d_stSpeed;

  ACP_tdxHandleOfObject hParticlesSystemObject;

  ACP_tdxIndex xParticlesType;
  void *d_stListOfParticles;
  void *p_stCommonData;
}
  PRT_tdstParticlesSystem;

#define PRT_M_vCopyParticlesSystem( _p_stDstParticlesSystem, _p_stSrcParticlesSystem )\
  memcpy ( _p_stDstParticlesSystem, _p_stSrcParticlesSystem, sizeof ( PRT_tdstParticlesSystem ) )

extern void PRT_fn_vCreateParticlesSystem ( PRT_tdstParticlesSystem **_p_pstParticlesSystem,
                                     ACP_tdxIndex _xNbParticles );

extern void PRT_fn_vInitParticlesSystem ( PRT_tdstParticlesSystem *_p_stParticlesSystem );

extern void PRT_fn_vSetObjectParticlesSystem ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                        ACP_tdxHandleOfObject _hParticlesSystemObject );

#endif
