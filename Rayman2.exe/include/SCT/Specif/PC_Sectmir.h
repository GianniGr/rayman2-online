#ifndef SCT_SPECIF_PC_SECTMIR_H
#define SCT_SPECIF_PC_SECTMIR_H

struct POS_stCompletePosition;
struct MTH3D_tdstVector_;
void __cdecl SCT_fn_vGetSymMatrixOfCameraInMirror(struct POS_stCompletePosition *_p_stSourceMatrix,
                                            struct POS_stCompletePosition *_p_stMirrorMatrix,
                                            struct MTH3D_tdstVector_         *_p_stReflectedPoint,
                                            struct MTH3D_tdstVector_         *_p_stPlaneNormal,
                                            struct MTH3D_tdstVector_         *_p_stPlanePoint);

#endif
