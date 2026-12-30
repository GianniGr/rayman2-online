#ifndef  __GEO_GEOBDVOL_H
#define __GEO_GEOBDVOL_H

#define __GEO_EXTERN

#include "GEO/GeoObj.h"
#include "MTH/MTH3D.h"

extern ACP_tdxHandleOfObject GEO_fn_hCreateGeometricSphere
			(
				void
			);

extern void GEO_fn_vGetInfoFromGeometricSphere
							(
								MTH3D_tdstVector		*_p_stSphereCenter,
								MTH_tdxReal				*_p_xSphereRadius,
								ACP_tdxHandleOfObject	_hBoundingVolume
							);

extern void GEO_fn_vSetGeometricSphere
							(
								MTH3D_tdstVector		*_p_stSphereCenter,
								MTH_tdxReal				_xSphereRadius,
								ACP_tdxHandleOfObject	_hBoundingSphere
							);

extern void GEO_fn_vUpdateBoundingSphere
							(
								ACP_tdxHandleOfObject			_hGeometricSphere,
								GEO_tdxHandleToBoundingSphere	_hBoundingSphere
							);

extern void GEO_fn_vUpdateGeometricSphere
							(
								ACP_tdxHandleOfObject			_hGeometricSphere,
								GEO_tdxHandleToBoundingSphere	_hBoundingSphere
							);

extern ACP_tdxHandleOfObject GEO_fn_hCreateSphereGeometricObject
							(
									void
							);

extern void GEO_fn_vCreateParallelBox
							(
								GEO_tdxHandleToParallelBox * _p_hNewBox
							);

extern void GEO_vDeleteParallelBox
							(
								GEO_tdxHandleToParallelBox _hParallelBox
							);

extern void GEO_fn_vCreateAndInitBoxBoundingVolume
							(
								GEO_tdxHandleToParallelBox *	_p_hNewBox,
								MTH3D_tdstVector*				_p_stMaxBoxPoint,
								MTH3D_tdstVector*				_p_stMinBoxPoint
							);

extern void GEO_fn_vGetSphereFromParallelBox
							(
								MTH3D_tdstVector *	_p_stCenter,
								MTH_tdxReal *		_p_xRadius,
								MTH3D_tdstVector *	_p_stMaxBoxPoint,
								MTH3D_tdstVector *	_p_stMinBoxPoint
							);

extern void GEO_fn_vComputeParallelBoxOfSphere
							(
								MTH3D_tdstVector *	_p_stMaxBoxPoint,
								MTH3D_tdstVector *	_p_stMinBoxPoint,
								MTH3D_tdstVector *	_p_stCenter,
								MTH_tdxReal			_p_xSphereRadius
							);

extern void GEO_fn_vComputeParallelBoxOfTwoBoxes
							(
								MTH3D_tdstVector * _p_stMaxReturnedBoxPoint,
								MTH3D_tdstVector * _p_stMinReturnedBoxPoint,
								MTH3D_tdstVector * _p_stMaxFirstBoxPoint,
								MTH3D_tdstVector * _p_stMinFirstBoxPoint,
								MTH3D_tdstVector * _p_stMaxSecondBoxPoint,
								MTH3D_tdstVector * _p_stMinSecondBoxPoint
							);

extern void GEO_fn_vAddObjectToBox
							(
								ACP_tdxHandleOfObject			_hGeometricObject,
								POS_tdstCompletePosition*		_p_stGlobalMatrix,
								MTH3D_tdstVector*				_p_stMax,
								MTH3D_tdstVector*				_p_stMin
							);

extern void GEO_fn_vAddObjectToSphere
							(
								ACP_tdxHandleOfObject	_hGeometricObject,
								MTH3D_tdstVector		*_p_stSphereCenter,
								MTH_tdxReal				*_p_xSphereRadius
							);

extern void GEO_fn_vComputeBoundingSphereOfTwoSpheres
							(
								MTH3D_tdstVector	*_p_stReturnedSphereCenter,
								MTH_tdxReal			*_p_xReturnedSphereRadius,
								MTH3D_tdstVector	*_p_stFirstSphereCenter,
								MTH_tdxReal			_xFirstSphereRadius,
								MTH3D_tdstVector	*_p_stSecondSphereCenter,
								MTH_tdxReal			_xSecondSphereRadius
							);

extern void GEO_fn_vCreateBoundingSphere
							(
								GEO_tdxHandleToBoundingSphere *_p_hNewSphere
							);

extern void GEO_fn_vSetBoundingSphere
							(
								GEO_tdxHandleToBoundingSphere	_hBoundingSphere,
								MTH3D_tdstVector*				_p_stCenterPoint,
								MTH_tdxReal						_xRadius
							);

extern void GEO_fn_vCreateAndInitBoundingSphere
							(
								GEO_tdxHandleToBoundingSphere	*_p_hNewSphere,
								MTH3D_tdstVector				*_p_stCenter,
								MTH_tdxReal						_xRadius
							);

extern void GEO_fn_vInitBoundingVolumeMaterial
							(
								void
							);

extern void GEO_fn_vAddObjectToBox2
			(
				ACP_tdxHandleOfObject			_hGeometricObject,
				POS_tdstCompletePosition	*_p_stGlobalMatrix,
				MTH3D_tdstVector				*_p_stMax,
				MTH3D_tdstVector				*_p_stMin
			);

static __inline
void GEO_fn_vSetMaxPointOfParallelBox( GEO_tdxHandleToParallelBox _hParallelBox, MTH3D_tdstVector* _p_stPoint)
{
	MTH3D_M_vCopyVector( &(_hParallelBox->stMaxPoint), _p_stPoint);
}

static __inline
void GEO_fn_vSetMinPointOfParallelBox(GEO_tdxHandleToParallelBox _hParallelBox,MTH3D_tdstVector* _p_stPoint)
{
	MTH3D_M_vCopyVector( & (_hParallelBox -> stMinPoint ), _p_stPoint );
}

static __inline
MTH3D_tdstVector * GEO_fn_pGetMaxPointOfParallelBox( GEO_tdxHandleToParallelBox _hParallelBox)
{
	return &(_hParallelBox->stMaxPoint);
}

static __inline
MTH3D_tdstVector * GEO_fn_pGetMinPointOfParallelBox( GEO_tdxHandleToParallelBox _hParallelBox)
{
    return &(_hParallelBox->stMinPoint);
}

static __inline
MTH3D_tdstVector *GEO_fn_pGetCenterPointOfBoundingSphere( GEO_tdxHandleToBoundingSphere _hBoundingSphere)
{
	return &(_hBoundingSphere->stCenterPoint);
}

static __inline
MTH_tdxReal GEO_fn_xGetRadiusOfBoundingSphere(GEO_tdxHandleToBoundingSphere _hBoundingSphere)
{
	return(_hBoundingSphere->xRadius);
}

#endif
