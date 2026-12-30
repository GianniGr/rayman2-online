
#ifndef PRT_POINTPRT_H
#define PRT_POINTPRT_H

 #define PRT_EXTERN

#include "PRT/PrtSyst.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtEnv.h"
#include "HDL/GmtHandl.h"

typedef struct PRT_tdstPointParticle_
{
  MTH_tdxReal xBirthDate;
}
  PRT_tdstPointParticle;

typedef struct PRT_tdstPointCommonData_
{
  GMT_tdxHandleToGameMaterial hMaterial;
}
  PRT_tdstPointCommonData;

extern void PRT_fn_vCreatePointParticles ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                    GMT_tdxHandleToGameMaterial _hMaterial );

extern void PRT_fn_vDestructPointParticles ( PRT_tdstParticlesSystem *_p_stParticlesSystem );

extern void PRT_fn_vSetGameMaterialPointParticles ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                             GMT_tdxHandleToGameMaterial _hGameMaterial );

struct POS_stCompletePosition;
extern void PRT_fn_vGeneratePointParticle ( MTH3D_tdstVector *_p_stParticlePosition,
                                     MTH3D_tdstVector *_p_stParticleSpeed,
                                     PRT_tdstPointParticle *_p_stPointParticle,
                                     PRT_tdstPointCommonData *_p_stPointCommonData,
                                     PRT_tdstParticlesSource *_p_stParticlesSource,
                                     struct POS_stCompletePosition *_p_stSourceMatrix,
                                     MTH_tdxReal _xTimeT );

extern void PRT_fn_vMecaPointParticlesSystem ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                         PRT_tdstParticlesEnvironment *_p_stParticlesEnvironment,
                                         MTH_tdxReal _xTimeT,
                                         MTH_tdxReal _xDeltaT );

extern void PRT_fn_vSourceGeneratePointParticle ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                            PRT_tdstParticlesSource *_p_stParticlesSource,
                                            struct POS_stCompletePosition *_p_stSourceMatrix,
                                            MTH_tdxReal _xTimeT );

extern void PRT_fn_vPreDrawPointParticlesSystem ( PRT_tdstParticlesSystem *_p_stParticlesSystem );

#endif
