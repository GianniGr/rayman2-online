/*
 =======================================================================================
  Name        : PosBlend.c
  Description : A position between two others (fixed logic step)

  The display draws between the last two logic steps: each drawn position is taken
  between the one of the previous step and the one of the current step. Translation
  and the transformation (scale) are linear; the rotation is linear then orthonormalised
  as POS_fn_vNormalizeMatrix does, which is close to the shortest arc for the small
  turns of one step. A larger turn is no motion to show: the next rotation is taken.
 =======================================================================================
 */

#include "POS.h"
#include "MTH/MTH_flt.h"

/* Turns of more than 120 degrees in one step are taken whole (trace of the relative rotation
   below 0) */
#define POS_C_xBlendMinTrace    MTH_C_ZERO

extern POS_tdstCompletePosition *POS_g_p_stIdentityMatrix;

/*
 ----------------------------------------------------------------------------------------
  Description   : The rotation of a position, the identity for those that have none
 ----------------------------------------------------------------------------------------
 */
static MTH3D_tdstMatrix *POS_fn_p_stGetBlendRotation(POS_tdstCompletePosition *_hMatrix)
{
    if (_hMatrix->ulType < POS_C_ulRotationMatrixFlag)
        return &POS_g_p_stIdentityMatrix->stRotationMatrixPriv;
    return &_hMatrix->stRotationMatrixPriv;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The transformation of a position, its rotation for those without scale
 ----------------------------------------------------------------------------------------
 */
static MTH3D_tdstMatrix *POS_fn_p_stGetBlendTransform(POS_tdstCompletePosition *_hMatrix)
{
    if (_hMatrix->ulType < POS_C_ulCompleteMatrixFlag)
        return POS_fn_p_stGetBlendRotation(_hMatrix);
    return &_hMatrix->stTransformMatrixPriv;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The trace of the rotation from _hPrev to _hNext (3: no turn, 1 + 2 cos of
                  the angle for a turn about one axis)
 ----------------------------------------------------------------------------------------
 */
static MTH_tdxReal POS_fn_xGetBlendTrace(POS_tdstCompletePosition *_hPrev, POS_tdstCompletePosition *_hNext)
{
    MTH3D_tdstMatrix *p_stPrevRot = POS_fn_p_stGetBlendRotation(_hPrev);
    MTH3D_tdstMatrix *p_stNextRot = POS_fn_p_stGetBlendRotation(_hNext);

    return MTH_M_xAdd(MTH_M_xAdd(MTH3D_M_xDotProductVector(&p_stPrevRot->stCol_0, &p_stNextRot->stCol_0),
                                 MTH3D_M_xDotProductVector(&p_stPrevRot->stCol_1, &p_stNextRot->stCol_1)),
                      MTH3D_M_xDotProductVector(&p_stPrevRot->stCol_2, &p_stNextRot->stCol_2));
}

/*
 ----------------------------------------------------------------------------------------
  Description   : TRUE when going from _hPrev to _hNext is a jump, not a motion: a move
                  longer than the root of _xMaxSqrMove, or a turn whose trace is below
                  _xMinTrace. A jump is drawn whole, never blended.
 ----------------------------------------------------------------------------------------
 */
unsigned char POS_fn_bIsBlendJump(POS_tdstCompletePosition *_hPrev,
                                POS_tdstCompletePosition *_hNext,
                                MTH_tdxReal _xMaxSqrMove,
                                MTH_tdxReal _xMinTrace)
{
    MTH3D_tdstVector stMove;

    MTH3D_M_vSubVector(&stMove, &_hNext->stTranslationVectorPriv, &_hPrev->stTranslationVectorPriv);
    if (MTH_M_bGreater(MTH3D_M_xSqrVector(&stMove), _xMaxSqrMove))
        return 1;
    if (_hPrev->ulType < POS_C_ulRotationMatrixFlag && _hNext->ulType < POS_C_ulRotationMatrixFlag)
        return 0;
    return MTH_M_bLess(POS_fn_xGetBlendTrace(_hPrev, _hNext), _xMinTrace);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : _hDest = the position _xFactor of the way from _hPrev to _hNext
                  (0: _hPrev, 1: _hNext). _hDest may not be one of the two.
 ----------------------------------------------------------------------------------------
 */
void POS_fn_vBlendPosition(POS_tdstCompletePosition *_hDest,
                           POS_tdstCompletePosition *_hPrev,
                           POS_tdstCompletePosition *_hNext,
                           MTH_tdxReal _xFactor)
{
    MTH3D_tdstMatrix *p_stPrevRot, *p_stNextRot, *p_stPrevTrf, *p_stNextTrf;
    MTH_tdxReal xTrace;

    MTH3D_M_vLinearInterpolVector(&_hDest->stTranslationVectorPriv,
                                  &_hPrev->stTranslationVectorPriv, &_hNext->stTranslationVectorPriv, _xFactor);

    if (_hPrev->ulType < POS_C_ulRotationMatrixFlag && _hNext->ulType < POS_C_ulRotationMatrixFlag)
    {
        _hDest->stRotationMatrixPriv  = POS_g_p_stIdentityMatrix->stRotationMatrixPriv;
        _hDest->stTransformMatrixPriv = POS_g_p_stIdentityMatrix->stTransformMatrixPriv;
        _hDest->ulType = POS_C_ulTranslationMatrixFlag;
        return;
    }

    p_stPrevRot = POS_fn_p_stGetBlendRotation(_hPrev);
    p_stNextRot = POS_fn_p_stGetBlendRotation(_hNext);
    xTrace = POS_fn_xGetBlendTrace(_hPrev, _hNext);
    if (MTH_M_bLess(xTrace, POS_C_xBlendMinTrace))
    {
        _hDest->stRotationMatrixPriv  = _hNext->stRotationMatrixPriv;
        _hDest->stTransformMatrixPriv = _hNext->stTransformMatrixPriv;
        _hDest->ulType = _hNext->ulType;
        if (_hDest->ulType < POS_C_ulRotationMatrixFlag)
            _hDest->ulType = POS_C_ulTranslationMatrixFlag;
        return;
    }

    MTH3D_M_vLinearInterpolVector(&_hDest->stRotationMatrixPriv.stCol_0, &p_stPrevRot->stCol_0, &p_stNextRot->stCol_0, _xFactor);
    MTH3D_M_vLinearInterpolVector(&_hDest->stRotationMatrixPriv.stCol_1, &p_stPrevRot->stCol_1, &p_stNextRot->stCol_1, _xFactor);
    MTH3D_M_vLinearInterpolVector(&_hDest->stRotationMatrixPriv.stCol_2, &p_stPrevRot->stCol_2, &p_stNextRot->stCol_2, _xFactor);
    _hDest->ulType = POS_C_ulRotationMatrixFlag;
    POS_fn_vNormalizeMatrix(_hDest);

    if (_hPrev->ulType == POS_C_ulCompleteMatrixFlag || _hNext->ulType == POS_C_ulCompleteMatrixFlag)
    {
        p_stPrevTrf = POS_fn_p_stGetBlendTransform(_hPrev);
        p_stNextTrf = POS_fn_p_stGetBlendTransform(_hNext);
        MTH3D_M_vLinearInterpolVector(&_hDest->stTransformMatrixPriv.stCol_0, &p_stPrevTrf->stCol_0, &p_stNextTrf->stCol_0, _xFactor);
        MTH3D_M_vLinearInterpolVector(&_hDest->stTransformMatrixPriv.stCol_1, &p_stPrevTrf->stCol_1, &p_stNextTrf->stCol_1, _xFactor);
        MTH3D_M_vLinearInterpolVector(&_hDest->stTransformMatrixPriv.stCol_2, &p_stPrevTrf->stCol_2, &p_stNextTrf->stCol_2, _xFactor);
        _hDest->ulType = POS_C_ulCompleteMatrixFlag;
    }
}
