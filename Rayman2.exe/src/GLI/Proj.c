#include "GLI.h"
#include "GLI/polygon.h"
#include "GLI/Material.h"
#include "GLI/send.h"
#include "GLI/load.h"
#include "GLI/Camera.h"
#include "GLI/Texture.h"
#include "GLI/light.h"
#include "GLI/Vpt3D.h"
#include "GLI/Init_Gli.h"
#include "GLI/matstack.h"
#include "GLI/Proj.h"
#include "GLI/watrplan.h"
#include "GLI/ZBuffer.h"
#include "MTH/MTH_fopt.h"
#include "GLI/GLI_BigGlobals.h"

void __cdecl GLI_xSerialProjectionNoTrans  (	struct GLI_tdstCamera_ *p_stCam ,
								long lNbOfVertex ,
								struct GLI_tdstAligned3DVector_ *p_stSource ,
								struct GLI_tdstAligned2DVector_ *p_stDest )
{
    GLI_tdstAligned2DVector *p_stLast;
    MTH_tdxReal              xClip;
    MTH_tdxReal              xInter;

    p_stLast = p_stDest + lNbOfVertex;
    xClip = 8000.0f;
    for (; p_stDest < p_stLast; p_stDest++, p_stSource++)
    {
        if (MTH_M_lInterpretFloatAsLong(p_stSource->xZ) < MTH_M_lInterpretFloatAsLong(p_stCam->xNear))
        {
            MTH_M_ulInterpretFloatAsLong(p_stDest->xOoZ) |= 0x80000000;
            MTH_M_ulInterpretFloatAsLong(p_stDest->xX) = (~MTH_M_ulInterpretFloatAsLong(p_stSource->xX) & 0x80000000) | MTH_M_ulInterpretFloatAsLong(xClip);
            MTH_M_ulInterpretFloatAsLong(p_stDest->xY) = (~MTH_M_ulInterpretFloatAsLong(p_stSource->xY) & 0x80000000) | MTH_M_ulInterpretFloatAsLong(xClip);
        }
        else
        {
            p_stDest->xOoZ = MTH_M_xInvLow(p_stSource->xZ);
            xInter = p_stCam->xScreen * p_stDest->xOoZ;
            p_stDest->xOoZ = p_stDest->xOoZ * 0.25f;
            p_stDest->xX = p_stSource->xX * p_stCam->stScale.xX * xInter;
            p_stDest->xY = p_stSource->xY * p_stCam->stScale.xY * xInter;
        }
    }
}

void __cdecl GLI_xSerialProjection ( struct GLI_tdstCamera_ *p_stCam ,
                        long lNbOfVertex ,
                        struct GLI_tdstAligned3DVector_  *p_stSource ,
                        struct GLI_tdstAligned2DVector_  *p_stDest )
{
    GLI_tdstAligned2DVector *p_stLast;
    MTH_tdxReal              xClip;
    MTH_tdxReal              xInter;
    long                     lIndex;

    p_stLast = p_stDest + lNbOfVertex;
    xClip = 8000.0f;
    switch (p_stCam->lCameraMode)
    {
    case GLI_C_lPersCamWithDistorsion:
    case GLI_C_lPersCamWithoutDistorsion:
        for (; p_stDest < p_stLast; p_stDest++, p_stSource++)
        {
            if (MTH_M_lInterpretFloatAsLong(p_stSource->xZ) < MTH_M_lInterpretFloatAsLong(p_stCam->xNear))
            {
                MTH_M_ulInterpretFloatAsLong(p_stDest->xOoZ) |= 0x80000000;
                MTH_M_ulInterpretFloatAsLong(p_stDest->xX) = (~MTH_M_ulInterpretFloatAsLong(p_stSource->xX) & 0x80000000) | MTH_M_ulInterpretFloatAsLong(xClip);
                MTH_M_ulInterpretFloatAsLong(p_stDest->xY) = (~MTH_M_ulInterpretFloatAsLong(p_stSource->xY) & 0x80000000) | MTH_M_ulInterpretFloatAsLong(xClip);
            }
            else
            {
                p_stDest->xOoZ = MTH_M_xInvLow(p_stSource->xZ);
                xInter = p_stCam->xScreen * p_stDest->xOoZ;
                p_stDest->xOoZ = p_stDest->xOoZ * 0.25f;
                p_stDest->xX = p_stCam->stTrans.xX + p_stSource->xX * p_stCam->stScale.xX * xInter;
                p_stDest->xY = p_stCam->stTrans.xY + p_stSource->xY * p_stCam->stScale.xY * xInter;
            }
        }
        break;
    case GLI_C_lIsoCamWithDistorsion:
    case GLI_C_lIsoCamWithoutDistorsion:
        for (lIndex = 0; lIndex < lNbOfVertex; lIndex++)
        {
            if (p_stSource[lIndex].xZ < p_stCam->xNear)
                continue;
            p_stDest[lIndex].xOoZ = 1.0f;
            p_stDest[lIndex].xX = p_stCam->stScale.xX * p_stSource[lIndex].xX + p_stCam->stTrans.xX;
            p_stDest[lIndex].xY = p_stCam->stScale.xY * p_stSource[lIndex].xY + p_stCam->stTrans.xY;
        }
        break;
    }
}
