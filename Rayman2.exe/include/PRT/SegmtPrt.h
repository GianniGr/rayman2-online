
#ifndef PRT_SEGMTPRT_H
#define PRT_SEGMTPRT_H

 #define PRT_EXTERN

#include "PRT/PrtSyst.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtEnv.h"
#include "HDL/GmtHandl.h"
#include "GEO/color.h"

typedef struct PRT_tdstSegmentParticle_
{
  MTH_tdxReal xDeathDate;
  GEO_tdstColor stPointColor;
  GEO_tdstColor stLastPointColor;
}
  PRT_tdstSegmentParticle;

typedef struct PRT_tdstSegmentCommonData_
{
  GMT_tdxHandleToGameMaterial hMaterial;
  GEO_tdstColor stPointColor;
  GEO_tdstColor stLastPointColor;
}
  PRT_tdstSegmentCommonData;

extern void PRT_fn_vCreateSegmentParticles ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                      GMT_tdxHandleToGameMaterial _hMaterial );

extern void PRT_fn_vDestructSegmentParticles ( PRT_tdstParticlesSystem *_p_stParticlesSystem );

extern void PRT_fn_vSetGameMaterialSegmentParticles ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                               GMT_tdxHandleToGameMaterial _hGameMaterial );

extern void PRT_fn_vSetPointColorSegmentParticles ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                             GEO_tdstColor *_p_stColor );

extern void PRT_fn_vSetLastPointColorSegmentParticles ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                                 GEO_tdstColor *_p_stColor );

struct POS_stCompletePosition;
extern void PRT_fn_vGenerateSegmentParticle ( MTH3D_tdstVector *_p_stParticlePosition,
                                       MTH3D_tdstVector *_p_stParticleSpeed,
                                       PRT_tdstSegmentParticle *_p_stSegmentParticle,
                                       PRT_tdstSegmentCommonData *_p_stSegmentCommonData,
                                       PRT_tdstParticlesSource *_p_stParticlesSource,
                                       struct POS_stCompletePosition *_p_stSourceMatrix,
                                       MTH_tdxReal _xTimeT );

extern void PRT_fn_vMecaSegmentParticlesSystem ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                         PRT_tdstParticlesEnvironment *_p_stParticlesEnvironment,
                                         MTH_tdxReal _xTimeT,
                                         MTH_tdxReal _xDeltaT );

extern void PRT_fn_vSourceGenerateSegmentParticle ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                            PRT_tdstParticlesSource *_p_stParticlesSource,
                                            struct POS_stCompletePosition *_p_stSourceMatrix,
                                            MTH_tdxReal _xTimeT );

extern void PRT_fn_vPreDrawSegmentParticlesSystem ( PRT_tdstParticlesSystem *_p_stParticlesSystem );

#endif
