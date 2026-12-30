#pragma once

#include "POS.h"
#include "GLI/vertex.h"
#include "GLD/GLD_Pub.h"

typedef struct GLI_tdstCamera_
{
    long                     lSizeOfThis;
    long                     lTypeOfThis;
    long                     lCameraMode;
    POS_tdstCompletePosition stMatrix;
    MTH_tdxReal              xAlphaX;
    MTH_tdxReal              xAlphaY;
    MTH_tdxReal              xNear;
    MTH_tdxReal              xFar;
    MTH_tdxReal              xScreen;
    GLI_tdst2DVertex         stScale;
    GLI_tdst2DVertex         stTrans;
    MTH_tdxReal              xXProjectionRatio;
    MTH_tdxReal              xYProjectionRatio;
    MTH3D_tdstVector         stNormPlaneLeft;
    MTH_tdxReal              xDistPlaneLeft;
    MTH3D_tdstVector         stNormPlaneRight;
    MTH_tdxReal              xDistPlaneRight;
    MTH3D_tdstVector         stNormPlaneUp;
    MTH_tdxReal              xDistPlaneUp;
    MTH3D_tdstVector         stNormPlaneDown;
    MTH_tdxReal              xDistPlaneDown;
    MTH_tdxReal              xRatio;
}
GLI_tdstCamera;

#define GLI_C_lIsoCamWithDistorsion     100
#define GLI_C_lIsoCamWithoutDistorsion  101
#define GLI_C_lPersCamWithDistorsion    102
#define GLI_C_lPersCamWithoutDistorsion 103

#define GLI_C_xZClippingNear GLI_M_FloatToValue ( 0.25f )

struct POS_stCompletePosition;
void __cdecl GLI_xGetCameraMatrix(struct GLI_tdstCamera_ *p_stCam, struct POS_stCompletePosition *p_stMatrix);
void __cdecl GLI_xSetCameraMatrix(struct GLI_tdstCamera_ *p_stCam, struct POS_stCompletePosition *p_stMatrix);
void __cdecl GLI_xSetCameraAspectAndRatio(struct GLI_tdstCamera_ *p_stCam, MTH_tdxReal xAlphaX, MTH_tdxReal xRatio);
void __cdecl GLI_xGetCameraAspectAndRatio(struct GLI_tdstCamera_ *p_stCam, MTH_tdxReal *p_xAlphaX, MTH_tdxReal *p_xRatio);
void __cdecl GLI_xSetCameraRatio(struct GLI_tdstCamera_ *p_stCam, MTH_tdxReal xRatio);
void __cdecl GLI_xSetCameraNearFar(struct GLI_tdstCamera_ *p_stCam, MTH_tdxReal xNear, MTH_tdxReal xFar);

/* 0x00422750 */
void __cdecl GLI_xCreateCamera(GLI_tdstCamera **h_stCam, long lCameraMode);

/* 0x004226d0 */
void __cdecl GLI_xSetViewportCamera ( GLD_tdhDevice, GLD_tdhViewport,
                         struct GLI_tdstCamera_ * ) ;

/* 0x00422AB0 */
extern void
GLI_xAdjustCameraToViewport2 ( GLD_tdstDeviceAttributes *p_stDev,
                               GLD_tdstViewportAttributes *p_stVpt,
                               struct GLI_tdstCamera_ *p_stCam ) ;

/* 0x004225d0 */
void __cdecl GLI_vCopyCamera ( struct GLI_tdstCamera_ *p_stCamDest ,struct GLI_tdstCamera_ *p_stCamSource );

/* 0x00422720 */
void __cdecl GLI_xGetViewportCamera ( GLD_tdhDevice hDevice,
                         GLD_tdhViewport hViewport,
                         struct GLI_tdstCamera_ **p_stCam );

/* 0x004228d0 */
void GLI_xAdjustCameraToViewport ( GLD_tdhDevice hDevice,
                              GLD_tdhViewport hViewport,
                              struct GLI_tdstCamera_ *p_stCam ) ;

/* 0x00422940 */
extern void GLI_vGet3DVertexFromScreenPos ( GLD_tdstViewportAttributes *p_stVpt,MTH3D_tdstVector *p_stVertex,MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xSize ) ;
