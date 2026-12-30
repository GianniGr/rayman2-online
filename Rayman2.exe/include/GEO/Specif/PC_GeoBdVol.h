#ifndef GEO_SPECIF_PC_GEOBDVOL_H
#define GEO_SPECIF_PC_GEOBDVOL_H

void GEO_fn_vComputeBoundingSphereOfOneSphereAndOnePoint(          /* 0x41b8f0 */
    MTH3D_tdstVector *p_stOutCenter, MTH_tdxReal *p_xOutRadius,
    MTH3D_tdstVector *p_stInCenter,  MTH_tdxReal  xInRadius,
    MTH3D_tdstVector *p_stPoint);

void GEO_fn_vComputeBoundingSphereOfSprite(GEO_tdstIndexedSprite *p_stSprite,    /* 0x41b9e0 */
    MTH_tdxReal *p_xOutRadius);

#endif
