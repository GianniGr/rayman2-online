#include "GLI.h"
#include "GLI/Object.h"
#include "GLI/Camera.h"
#include "GLI/VisuSet.h"
#include "GLI/Proj.h"
#include "GLI/watrplan.h"
#include "MTH/MTH_fopt.h"
#include "GLI/GLI_BigGlobals.h"
#include "GLI/Specif/PC_Proj.h"
#include "GLI/Specif/PC_WatrPlan.h"

void __cdecl GLI_xSerialDotProductAligned(long lNbOfValues, GLI_tdstAligned3DVector *p_stSrc,
                                                 float *p_xDst, float *p_xVec, long lSizeOfDst)
{
    float *p_xEnd = p_xDst + lNbOfValues;
    if (p_xDst < p_xEnd) {
        do {
            *p_xDst++ = MTH_M_xAdd(MTH_M_xAdd(MTH_M_xMul(p_stSrc->xX, p_xVec[0]), MTH_M_xMul(p_stSrc->xY, p_xVec[1])),
                                   MTH_M_xMul(p_stSrc->xZ, p_xVec[2]));
            p_stSrc++;
        } while (p_xDst < p_xEnd);
    }
}

void GLI_xSerialLinearOp ( long lNbOfVertex , MTH3D_tdstVector *p_stSource , GLI_tdstAligned3DVector *p_stDest , POS_tdstCompletePosition *p_stMatrix )
{
    MTH3D_tdstVector stI, stJ, stK, stT;
    MTH_tdxReal xTemp;
    GLI_tdstAligned3DVector *p_stLast;

    POS_fn_vGetTransformMatrix(p_stMatrix, &stI, &stJ, &stK);
    xTemp = stI.xY; stI.xY = stJ.xX; stJ.xX = xTemp;
    xTemp = stI.xZ; stI.xZ = stK.xX; stK.xX = xTemp;
    xTemp = stJ.xZ; stJ.xZ = stK.xY; stK.xY = xTemp;
    POS_fn_vGetTranslationVector(p_stMatrix, &stT);

    p_stLast = p_stDest + lNbOfVertex;
    for ( ; p_stDest < p_stLast ; p_stDest++, p_stSource++ )
    {
        p_stDest->xX = MTH3D_M_xDotProductVector(p_stSource, &stI) + stT.xX;
        p_stDest->xY = MTH3D_M_xDotProductVector(p_stSource, &stJ) + stT.xY;
        p_stDest->xZ = MTH3D_M_xDotProductVector(p_stSource, &stK) + stT.xZ;
    }
}

void __cdecl GLI_xNewSerialLinearProjOpZClip(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    GLI_tdstAligned3DVector *p_stPoint, *p_stLast;
    GLI_tdstAligned2DVector *p_stScreen;
    MTH3D_tdstVector *p_stSrc;
    MTH3D_tdstVector stI, stJ, stK, stT;
    MTH_tdxReal xTemp;
    MTH_tdxReal xScaleX, xScaleY;
    MTH_tdxReal xInv;
    MTH_tdxReal xClip;

    xClip = 8000.0f;
    xScaleX = p_stGlobals->p_stCurrentCamera->stScale.xX * p_stGlobals->p_stCurrentCamera->xScreen;
    xScaleY = p_stGlobals->p_stCurrentCamera->stScale.xY * p_stGlobals->p_stCurrentCamera->xScreen;
    POS_fn_vGetTransformMatrix(&p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix, &stI, &stJ, &stK);
    xTemp = stI.xY; stI.xY = stJ.xX; stJ.xX = xTemp;
    xTemp = stI.xZ; stI.xZ = stK.xX; stK.xX = xTemp;
    xTemp = stJ.xZ; stJ.xZ = stK.xY; stK.xY = xTemp;
    POS_fn_vGetTranslationVector(&p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix, &stT);

    p_stPoint = p_stGlobals->GLI_TurnedScaledDisplecedPoint;
    p_stScreen = p_stGlobals->GLI_ScreenPoint;
    p_stSrc = p_stGlobals->p_stObj->d_stListOfPoints;
    p_stLast = p_stPoint + p_stGlobals->p_stObj->xNbPoints;
    for (; p_stPoint < p_stLast; p_stPoint++, p_stSrc++, p_stScreen++)
    {
        p_stPoint->xX = MTH3D_M_xDotProductVector(p_stSrc, &stI) + stT.xX;
        p_stPoint->xY = MTH3D_M_xDotProductVector(p_stSrc, &stJ) + stT.xY;
        p_stPoint->xZ = MTH3D_M_xDotProductVector(p_stSrc, &stK) + stT.xZ;
        if (MTH_M_lInterpretFloatAsLong(p_stPoint->xZ) < MTH_M_lInterpretFloatAsLong(p_stGlobals->p_stCurrentCamera->xNear))
        {
            MTH_M_ulInterpretFloatAsLong(p_stScreen->xOoZ) |= 0x80000000;
            MTH_M_ulInterpretFloatAsLong(p_stScreen->xX) = (~MTH_M_ulInterpretFloatAsLong(p_stPoint->xX) & 0x80000000) | MTH_M_ulInterpretFloatAsLong(xClip);
            MTH_M_ulInterpretFloatAsLong(p_stScreen->xY) = (~MTH_M_ulInterpretFloatAsLong(p_stPoint->xY) & 0x80000000) | MTH_M_ulInterpretFloatAsLong(xClip);
        }
        else
        {
            xInv = MTH_M_xInvLow(p_stPoint->xZ);
            p_stScreen->xX = p_stGlobals->p_stCurrentCamera->stTrans.xX + p_stPoint->xX * xScaleX * xInv;
            p_stScreen->xY = p_stGlobals->p_stCurrentCamera->stTrans.xY + p_stPoint->xY * xScaleY * xInv;
            p_stScreen->xOoZ = xInv * 0.25f;
        }
    }
}

void __cdecl GLI_PC_fn_vTransformObjectVerticesSinusClipped(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    GLI_tdstAligned3DVector *p_stPoint, *p_stLast;
    GLI_tdstAligned2DVector *p_stScreen;
    MTH3D_tdstVector *p_stSrc;
    MTH3D_tdstVector stI, stJ, stK, stT;
    MTH_tdxReal xTemp;
    MTH_tdxReal xScaleX, xScaleY;
    MTH_tdxReal xInv;
    MTH_tdxReal xClip;

    xClip = 8000.0f;
    xScaleX = p_stGlobals->p_stCurrentCamera->stScale.xX * p_stGlobals->p_stCurrentCamera->xScreen;
    xScaleY = p_stGlobals->p_stCurrentCamera->stScale.xY * p_stGlobals->p_stCurrentCamera->xScreen;
    POS_fn_vGetTransformMatrix(&p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix, &stI, &stJ, &stK);
    xTemp = stI.xY; stI.xY = stJ.xX; stJ.xX = xTemp;
    xTemp = stI.xZ; stI.xZ = stK.xX; stK.xX = xTemp;
    xTemp = stJ.xZ; stJ.xZ = stK.xY; stK.xY = xTemp;
    POS_fn_vGetTranslationVector(&p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix, &stT);

    p_stPoint = p_stGlobals->GLI_TurnedScaledDisplecedPoint;
    p_stScreen = p_stGlobals->GLI_ScreenPoint;
    p_stSrc = p_stGlobals->p_stObj->d_stListOfPoints;
    p_stLast = p_stPoint + p_stGlobals->p_stObj->xNbPoints;
    for (; p_stPoint < p_stLast; p_stPoint++, p_stSrc++, p_stScreen++)
    {
        p_stPoint->xX = MTH3D_M_xDotProductVector(p_stSrc, &stI) + stT.xX;
        p_stPoint->xY = MTH3D_M_xDotProductVector(p_stSrc, &stJ) + stT.xY;
        p_stPoint->xZ = MTH3D_M_xDotProductVector(p_stSrc, &stK) + stT.xZ;
        GLI_vSinusEffetOn3DVertex(&p_stPoint->xX);
        if (MTH_M_lInterpretFloatAsLong(p_stPoint->xZ) < MTH_M_lInterpretFloatAsLong(p_stGlobals->p_stCurrentCamera->xNear))
        {
            MTH_M_ulInterpretFloatAsLong(p_stScreen->xOoZ) |= 0x80000000;
            MTH_M_ulInterpretFloatAsLong(p_stScreen->xX) = (~MTH_M_ulInterpretFloatAsLong(p_stPoint->xX) & 0x80000000) | MTH_M_ulInterpretFloatAsLong(xClip);
            MTH_M_ulInterpretFloatAsLong(p_stScreen->xY) = (~MTH_M_ulInterpretFloatAsLong(p_stPoint->xY) & 0x80000000) | MTH_M_ulInterpretFloatAsLong(xClip);
        }
        else
        {
            xInv = MTH_M_xInvLow(p_stPoint->xZ);
            p_stScreen->xX = p_stGlobals->p_stCurrentCamera->stTrans.xX + p_stPoint->xX * xScaleX * xInv;
            p_stScreen->xY = p_stGlobals->p_stCurrentCamera->stTrans.xY + p_stPoint->xY * xScaleY * xInv;
            p_stScreen->xOoZ = xInv * 0.25f;
        }
    }
}

void __cdecl GLI_xNewSerialLinearProjOpNoZClip(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    GLI_tdstAligned3DVector *p_stPoint, *p_stLast;
    GLI_tdstAligned2DVector *p_stScreen;
    MTH3D_tdstVector *p_stSrc;
    MTH3D_tdstVector stI, stJ, stK, stT;
    MTH_tdxReal xTemp;
    MTH_tdxReal xScaleX, xScaleY;
    MTH_tdxReal xInv;

    xScaleX = p_stGlobals->p_stCurrentCamera->stScale.xX * p_stGlobals->p_stCurrentCamera->xScreen;
    xScaleY = p_stGlobals->p_stCurrentCamera->stScale.xY * p_stGlobals->p_stCurrentCamera->xScreen;
    POS_fn_vGetTransformMatrix(&p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix, &stI, &stJ, &stK);
    xTemp = stI.xY; stI.xY = stJ.xX; stJ.xX = xTemp;
    xTemp = stI.xZ; stI.xZ = stK.xX; stK.xX = xTemp;
    xTemp = stJ.xZ; stJ.xZ = stK.xY; stK.xY = xTemp;
    POS_fn_vGetTranslationVector(&p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix, &stT);

    p_stPoint = p_stGlobals->GLI_TurnedScaledDisplecedPoint;
    p_stScreen = p_stGlobals->GLI_ScreenPoint;
    p_stSrc = p_stGlobals->p_stObj->d_stListOfPoints;
    p_stLast = p_stPoint + p_stGlobals->p_stObj->xNbPoints;
    for (; p_stPoint < p_stLast; p_stPoint++, p_stSrc++, p_stScreen++)
    {
        p_stPoint->xZ = MTH3D_M_xDotProductVector(p_stSrc, &stK) + stT.xZ;
        p_stPoint->xX = MTH3D_M_xDotProductVector(p_stSrc, &stI) + stT.xX;
        p_stPoint->xY = MTH3D_M_xDotProductVector(p_stSrc, &stJ) + stT.xY;
        xInv = MTH_M_xInvLow(p_stPoint->xZ);
        p_stScreen->xX = p_stGlobals->p_stCurrentCamera->stTrans.xX + p_stPoint->xX * xScaleX * xInv;
        p_stScreen->xY = p_stGlobals->p_stCurrentCamera->stTrans.xY + p_stPoint->xY * xScaleY * xInv;
        p_stScreen->xOoZ = xInv * 0.25f;
    }
}

void __cdecl GLI_PC_fn_vTransformObjectVerticesSinus(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals)
{
    GLI_tdstAligned3DVector *p_stPoint, *p_stLast;
    GLI_tdstAligned2DVector *p_stScreen;
    MTH3D_tdstVector *p_stSrc;
    MTH3D_tdstVector stI, stJ, stK, stT;
    MTH_tdxReal xTemp;
    MTH_tdxReal xScaleX, xScaleY;
    MTH_tdxReal xInv;

    xScaleX = p_stGlobals->p_stCurrentCamera->stScale.xX * p_stGlobals->p_stCurrentCamera->xScreen;
    xScaleY = p_stGlobals->p_stCurrentCamera->stScale.xY * p_stGlobals->p_stCurrentCamera->xScreen;
    POS_fn_vGetTransformMatrix(&p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix, &stI, &stJ, &stK);
    xTemp = stI.xY; stI.xY = stJ.xX; stJ.xX = xTemp;
    xTemp = stI.xZ; stI.xZ = stK.xX; stK.xX = xTemp;
    xTemp = stJ.xZ; stJ.xZ = stK.xY; stK.xY = xTemp;
    POS_fn_vGetTranslationVector(&p_stGlobals->gs_st_CurrentMatrixMultiplyedWithCameraMatrix, &stT);

    p_stPoint = p_stGlobals->GLI_TurnedScaledDisplecedPoint;
    p_stScreen = p_stGlobals->GLI_ScreenPoint;
    p_stSrc = p_stGlobals->p_stObj->d_stListOfPoints;
    p_stLast = p_stPoint + p_stGlobals->p_stObj->xNbPoints;
    for (; p_stPoint < p_stLast; p_stPoint++, p_stSrc++, p_stScreen++)
    {
        p_stPoint->xZ = MTH3D_M_xDotProductVector(p_stSrc, &stK) + stT.xZ;
        p_stPoint->xX = MTH3D_M_xDotProductVector(p_stSrc, &stI) + stT.xX;
        p_stPoint->xY = MTH3D_M_xDotProductVector(p_stSrc, &stJ) + stT.xY;
        GLI_vSinusEffetOn3DVertex(&p_stPoint->xX);
        xInv = MTH_M_xInvLow(p_stPoint->xZ);
        p_stScreen->xX = p_stGlobals->p_stCurrentCamera->stTrans.xX + p_stPoint->xX * xScaleX * xInv;
        p_stScreen->xY = p_stGlobals->p_stCurrentCamera->stTrans.xY + p_stPoint->xY * xScaleY * xInv;
        p_stScreen->xOoZ = p_stGlobals->p_stCurrentCamera->xNear * xInv;
    }
}
