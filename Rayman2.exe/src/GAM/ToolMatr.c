#include "POS.h"
#include "MTH/MTH_flt.h"

#include "POS/PosProto.h"
#include "GAM/ToolMatr.h"

#define CAM_C_xAngleEpsilon  ((MTH_tdxReal)1.0e-4f)

void fn_vTurnMatrixX(POS_tdstCompletePosition *_p_stMatrix, MTH_tdxReal _xAngle)
{
    POS_tdstCompletePosition TmpMatrix;
    MTH3D_tdstVector I, J, K;
    MTH_tdxReal xCos, xSin;

    POS_fn_vSetIdentityMatrix(&TmpMatrix);
    xCos = MTH_M_xCos(_xAngle);
    xSin = MTH_M_xSin(_xAngle);
    if (MTH_M_bIsNullWithEpsilon(xCos, CAM_C_xAngleEpsilon))
        xCos = MTH_C_ZERO;
    if (MTH_M_bIsNullWithEpsilon(xSin, CAM_C_xAngleEpsilon))
        xSin = MTH_C_ZERO;
    MTH3D_M_vSetBaseIVector(&I);
    MTH3D_M_vSetVectorElements(&J, MTH_C_ZERO, xCos, xSin);
    MTH3D_M_vSetVectorElements(&K, MTH_C_ZERO, MTH_M_xNeg(xSin), xCos);
    POS_fn_vSetRotationMatrix(&TmpMatrix, &I, &J, &K);
    POS_fn_vMulMatrixMatrix(_p_stMatrix, &TmpMatrix, _p_stMatrix);
}

void fn_vTurnMatrixY(POS_tdstCompletePosition *_p_stMatrix, MTH_tdxReal _xAngle)
{
    POS_tdstCompletePosition TmpMatrix;
    MTH3D_tdstVector I, J, K;
    MTH_tdxReal xCos, xSin;

    POS_fn_vSetIdentityMatrix(&TmpMatrix);
    xCos = MTH_M_xCos(_xAngle);
    xSin = MTH_M_xSin(_xAngle);
    if (MTH_M_bIsNullWithEpsilon(xCos, CAM_C_xAngleEpsilon))
        xCos = MTH_C_ZERO;
    if (MTH_M_bIsNullWithEpsilon(xSin, CAM_C_xAngleEpsilon))
        xSin = MTH_C_ZERO;
    MTH3D_M_vSetVectorElements(&I, xCos, MTH_C_ZERO, MTH_M_xNeg(xSin));
    MTH3D_M_vSetBaseJVector(&J);
    MTH3D_M_vSetVectorElements(&K, xSin, MTH_C_ZERO, xCos);
    POS_fn_vSetRotationMatrix(&TmpMatrix, &I, &J, &K);
    POS_fn_vMulMatrixMatrix(_p_stMatrix, &TmpMatrix, _p_stMatrix);
}

void fn_vTurnMatrixZ(POS_tdstCompletePosition *_p_stMatrix, MTH_tdxReal _xAngle)
{
    POS_tdstCompletePosition TmpMatrix;
    MTH3D_tdstVector I, J, K;
    MTH_tdxReal xCos, xSin;

    POS_fn_vSetIdentityMatrix(&TmpMatrix);
    xCos = MTH_M_xCos(_xAngle);
    xSin = MTH_M_xSin(_xAngle);
    if (MTH_M_bIsNullWithEpsilon(xCos, CAM_C_xAngleEpsilon))
        xCos = MTH_C_ZERO;
    if (MTH_M_bIsNullWithEpsilon(xSin, CAM_C_xAngleEpsilon))
        xSin = MTH_C_ZERO;
    MTH3D_M_vSetVectorElements(&I, xCos, xSin, MTH_C_ZERO);
    MTH3D_M_vSetVectorElements(&J, MTH_M_xNeg(xSin), xCos, MTH_C_ZERO);
    MTH3D_M_vSetBaseKVector(&K);
    POS_fn_vSetRotationMatrix(&TmpMatrix, &I, &J, &K);
    POS_fn_vMulMatrixMatrix(_p_stMatrix, &TmpMatrix, _p_stMatrix);
}
