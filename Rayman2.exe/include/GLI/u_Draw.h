#pragma once

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"

struct GLD_tdstViewportAttributes_;

/* 0x0042CA40 */
struct MTH3D_tdstVector_;

int GLI_vDrawWorldPlanarSprite(MTH3D_tdstVector *pPosition,
                               void *pVisualMaterial,
                               MTH_tdxReal fscaleX,
                               MTH_tdxReal fscaleY,
                               GLD_tdstViewportAttributes *_p_stViewport,
                               unsigned long AnimTime);
int GLI_vDrawWorldOrthoPlanarSprite(MTH3D_tdstVector *pPosition,
                                    void *pVisualMaterial,
                                    MTH_tdxReal fscaleX,
                                    MTH_tdxReal fscaleY,
                                    GLD_tdstViewportAttributes *_p_stViewport,
                                    unsigned long AnimTime,
                                    MTH3D_tdstVector *p_stV1,
                                    MTH3D_tdstVector *p_stV2,
                                    int FollowZ);

/* 0x00429820 */
void GLI_vDisplayFrame(MTH3D_tdstVector *pPosition,
                       MTH3D_tdstVector *pDirection,
                       MTH_tdxReal Transparency,
                       GLD_tdstViewportAttributes *_p_stViewport);

/* 0x00429890 */
int __cdecl GLI_vDrawWorldSprite(
    MTH3D_tdstVector                  *pPosition,
    void                              *pVisualMaterial,
    MTH_tdxReal                        fscaleX,
    MTH_tdxReal                        fscaleY,
    GLD_tdstViewportAttributes        *_p_stViewport,
    unsigned long                      AnimTime);
