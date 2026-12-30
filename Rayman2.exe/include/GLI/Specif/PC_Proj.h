#ifndef GLI_SPECIF_PC_PROJ_H
#define GLI_SPECIF_PC_PROJ_H
#include "GLI/Specif/PC_BigGlobals.h"

struct GLI_tdstAligned3DVector_;
void __cdecl GLI_xSerialDotProductAligned(long lNbOfValues, struct GLI_tdstAligned3DVector_ *p_stSrc, float *p_xDst, float *p_xVec, long lSizeOfDst);

struct MTH3D_tdstVector_;
struct POS_stCompletePosition;
void GLI_xSerialLinearOp ( long lNbOfVertex , struct MTH3D_tdstVector_ *p_stSource , struct GLI_tdstAligned3DVector_ *p_stDest , struct POS_stCompletePosition *p_stMatrix );

struct GLI_tdstInternalGlobalValuesFor3dEngine_;
void __cdecl GLI_xNewSerialLinearProjOpZClip(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);

void __cdecl GLI_PC_fn_vTransformObjectVerticesSinusClipped(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);

void __cdecl GLI_xNewSerialLinearProjOpNoZClip(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);

void __cdecl GLI_PC_fn_vTransformObjectVerticesSinus(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals);

#endif
