#ifndef __MATRIXPR_H__
#define __MATRIXPR_H__

#include <string.h>
#include "POS/PosPubSt.h"

 #define __POS_EXTERN

#ifndef M_CheckPointer
#define M_CheckPointer(a)
#endif

#define POS_C_ulInvalidHandle 0xcdcdcdcd

static __inline
ACP_tdxBool POS_M_xIsIdentity (POS_tdxHandleToPosition _hPosition)
{
	return (ACP_tdxBool)((_hPosition->ulType == POS_C_ulIdentityMatrixFlag) ? TRUE : FALSE);
}

static __inline
ACP_tdxBool POS_fn_ulIsNotScaledMatrix(POS_tdxHandleToPosition _hPosition)
{
	return (ACP_tdxBool)((_hPosition->ulType <= POS_C_ulRotationMatrixFlag ) ? TRUE : FALSE);
}

extern void POS_fn_vFirstInit();
extern void POS_fn_vInitPos();
extern void POS_fn_vInitPosMemory(unsigned long _ulMemorySize);

#define POS_M_GameFree		GEO_M_CPAFree

static __inline
void
POS_fn_vGetTransformMatrixCol0 (POS_tdxHandleToPosition _hMatrix ,
								MTH3D_tdstVector *_p_Vec)
{
	MTH3D_M_vGetColumn0InMatrix(_p_Vec,&(_hMatrix->stTransformMatrixPriv));
}

static __inline void
POS_fn_vGetTransformMatrixCol1 (POS_tdxHandleToPosition _hMatrix ,
								MTH3D_tdstVector *_p_Vec)
{
	MTH3D_M_vGetColumn1InMatrix(_p_Vec,&(_hMatrix->stTransformMatrixPriv));
}

static __inline void
POS_fn_vGetTransformMatrixCol2 (POS_tdxHandleToPosition _hMatrix ,
								MTH3D_tdstVector *_p_Vec)
{
	MTH3D_M_vGetColumn2InMatrix(_p_Vec,&(_hMatrix->stTransformMatrixPriv));
}

static __inline MTH3D_tdstVector *POS_fn_vGetTranslationVectorReadOnly(POS_tdxHandleToPosition _hMatrix)
{
	return &((_hMatrix)->stTranslationVectorPriv);
}

static __inline MTH3D_tdstMatrix *POS_fn_vGetRotationMatrixReadOnly(POS_tdxHandleToPosition _hMatrix)
{
	return &((_hMatrix)->stRotationMatrixPriv);
}

static __inline MTH3D_tdstMatrix *POS_fn_vGetTransformMatrixReadOnly(POS_tdxHandleToPosition _hMatrix)
{
	return &((_hMatrix)->stTransformMatrixPriv);
}

static __inline
void POS_fn_vCopyMatrix (POS_tdxHandleToPosition _hDst, POS_tdxHandleToPosition _hSrc)
{
	M_CheckPointer(_hDst);
	M_CheckPointer(_hSrc);
	memcpy (_hDst , _hSrc , sizeof (POS_tdstCompletePosition));
}

static __inline
ACP_tdxBool POS_M_b_lIsValid(POS_tdxHandleToPosition _hPosition)
{
	return (ACP_tdxBool)((_hPosition)!=(POS_tdxHandleToPosition)(uintptr_t)POS_C_ulInvalidHandle);
}

static __inline
unsigned long POS_fn_ulGetType(POS_tdxHandleToPosition _hMatrix)
{
	return (_hMatrix -> ulType);
}

extern void POS_fn_vSetMatrixToIdentityConst(POS_tdxHandleToPosition *_p_hMatrix);

extern ACP_tdxBool POS_fn_vIsMatrixIdentityConst(POS_tdxHandleToPosition _hMatrix);

extern POS_tdxHandleToPosition POS_fn_hGetMatrixIdentityConst();

extern void POS_fn_vResetScaleMatrix ( POS_tdxHandleToPosition _hMatrix );

extern void POS_fn_vSetIdentityMatrix ( POS_tdxHandleToPosition _hMatrix );

extern void
POS_fn_vMulMatrixVertex ( MTH3D_tdstVector *_p_stDest ,
                       POS_tdxHandleToPosition _hMatrix ,
                       MTH3D_tdstVector *_p_stSource ) ;

#define POS_M_vFastMulMatrixVertex( p_stDest, hMatrix, p_stSource) \
	MTH3D_M_vTransformVectorWithoutBuffer(p_stDest,&((hMatrix)->stTransformMatrixPriv),p_stSource, &((hMatrix)->stTranslationVectorPriv))

extern void POS_fn_vMulMatrixVector ( MTH3D_tdstVector *_p_stDest ,
												 POS_tdxHandleToPosition _hMatrix ,
												 MTH3D_tdstVector *_p_stSource );

extern void POS_fn_vRotateVector ( MTH3D_tdstVector *_p_stDest ,
											  POS_tdxHandleToPosition _hMatrix ,
											  MTH3D_tdstVector *_p_stSource );

extern void POS_fn_vMulInvMatrixMatrix ( POS_tdxHandleToPosition _hDest ,
													POS_tdxHandleToPosition _hA ,
													POS_tdxHandleToPosition _hB );

extern void
POS_fn_vInvertIsoMatrix ( POS_tdxHandleToPosition _hDest ,
                       POS_tdxHandleToPosition _hSource ) ;

extern void
POS_fn_vInvertMatrix ( POS_tdxHandleToPosition _hDest ,
				   POS_tdxHandleToPosition _hSource );

extern void
POS_fn_vNormalizeMatrix ( POS_tdxHandleToPosition _hMatrix ) ;

extern void
POS_fn_vMulMatrixMatrix ( POS_tdxHandleToPosition _hDest ,
                       POS_tdxHandleToPosition _hA ,
                       POS_tdxHandleToPosition _hB ) ;

#define POS_fn_ulIsIdentityMatrix(_hMatrix)		((unsigned long)POS_M_xIsIdentity(_hMatrix))

extern void POS_fn_vRotatePositionAroundAxis(POS_tdxHandleToPosition _hPos,
														MTH3D_tdstVector* _p_stAxisVector,
														MTH_tdxReal _xAngle);

extern void POS_fn_vRotatePositionAroundAxisNoTranslation(POS_tdxHandleToPosition _hPos,
									  MTH3D_tdstVector* _p_stAxisVector,
									  MTH_tdxReal _xAngle);

/* 0x00445BE0 */
extern void POS_fn_vRotateX(POS_tdxHandleToPosition hMatrix, MTH_tdxReal xXAngle);

extern void POS_fn_vRotateY(POS_tdxHandleToPosition hMatrix,MTH_tdxReal xYAngle);

/* 0x00445C70 */
extern void POS_fn_vRotateZ(POS_tdxHandleToPosition hMatrix,MTH_tdxReal xZAngle);

extern void POS_fn_vAddZRotation(POS_tdxHandleToPosition hMatrix, MTH_tdxReal xZAngle);

extern void
POS_fn_vSetRotationMatrix ( POS_tdxHandleToPosition _hMatrix ,
							MTH3D_tdstVector *_p_stI ,
							MTH3D_tdstVector *_p_stJ ,
							MTH3D_tdstVector *_p_stK );

extern void
POS_fn_vGetRotationMatrixCol2(POS_tdxHandleToPosition _hMatrix,
							  MTH3D_tdstVector *_p_stCol2);

extern void
POS_fn_vGetRotationMatrix ( POS_tdxHandleToPosition _hMatrix ,
                         MTH3D_tdstVector *_p_stI ,
                         MTH3D_tdstVector *_p_stJ ,
                         MTH3D_tdstVector *_p_stK );

extern void
POS_fn_vGetRotationVector ( POS_tdxHandleToPosition _hMatrix ,
                         MTH3D_tdstVector **_p_p_stI ,
                         MTH3D_tdstVector **_p_p_stJ ,
                         MTH3D_tdstVector **_p_p_stK );

extern MTH_tdxReal
POS_fn_xGetXScale( 	POS_tdxHandleToPosition _hMatrix );

extern MTH_tdxReal
POS_fn_xGetYScale( 	POS_tdxHandleToPosition _hMatrix );

extern MTH_tdxReal
POS_fn_xGetZScale( 	POS_tdxHandleToPosition _hMatrix );

extern void
POS_fn_vSetScaleMatrix ( POS_tdxHandleToPosition _hMatrix ,
                      MTH3D_tdstVector *_p_stI ,
                      MTH3D_tdstVector *_p_stJ ,
                      MTH3D_tdstVector *_p_stK );

extern void
POS_fn_vGetScaleMatrix ( POS_tdxHandleToPosition _hMatrix ,
                      MTH3D_tdstVector *_p_stI ,
                      MTH3D_tdstVector *_p_stJ ,
                      MTH3D_tdstVector *_p_stK );

extern void
POS_fn_vSetZoomMatrix( POS_tdxHandleToPosition _hMatrix , MTH_tdxReal _xZoom);

extern void
POS_fn_vGetTransformMatrix ( POS_tdxHandleToPosition _hMatrix ,
								MTH3D_tdstVector *_p_stI ,
								MTH3D_tdstVector *_p_stJ ,
								MTH3D_tdstVector *_p_stK );

extern void
POS_fn_vSetTransformMatrix ( POS_tdxHandleToPosition _hMatrix ,
							 MTH3D_tdstVector *_p_stI ,
							 MTH3D_tdstVector *_p_stJ ,
							 MTH3D_tdstVector *_p_stK );

extern void
POS_fn_vSetTranslationVector ( POS_tdxHandleToPosition _hMatrix ,
			                    MTH3D_tdstVector *_p_stTrs );

extern void
POS_fn_vGetTranslationVector( POS_tdxHandleToPosition _hMatrix ,
			                    MTH3D_tdstVector *_p_stTrs );

static __inline
MTH3D_tdstVector *POS_fn_p_stGetTranslationVector( POS_tdxHandleToPosition _hMatrix )
{
	return &(_hMatrix->stTranslationVectorPriv);
}

extern MTH_tdxReal POS_fn_xGetMaxScale(POS_tdxHandleToPosition _hMatrix );

extern void
POS_fn_vUpdateMatrixType(POS_tdxHandleToPosition _hMatrix);

extern void POS_fn_vPrintUsedStaticMemory();

extern void POS_fn_vQuatToMat(MTH3D_tdstMatrix* _p_stMatrix, MTH_tdxReal _xX,
										 MTH_tdxReal _xY,
										 MTH_tdxReal _xZ,
										 MTH_tdxReal _xW);

extern ACP_tdxBool POS_M_xTransformIsIdentity (POS_tdxHandleToPosition _hPosition);

extern void POS_fn_vGetTransposedRotationMatrix(POS_tdxHandleToPosition _hPosition, MTH3D_tdstMatrix *pMatrix);

extern void POS_fn_vForcedRotation(POS_tdxHandleToPosition _hPosition ,MTH3D_tdstMatrix *pRotation);

#define POS_fn_vHalfRotation(p_stDest)
#define POS_fn_vInterpolatePosition(_hDest,_hPrevPos,_hNextPos)
#define POS_fn_vSavePosition(_hPos,_p_xFile,_xMode)
#define POS_fn_vLoadRestOfPosition(_p_xFile, _hPos, _uwType)
#define POS_fn_vLoadRestOfPositionFromBuffer(_p_cBuffer, _hPos, _uwType)

#endif
