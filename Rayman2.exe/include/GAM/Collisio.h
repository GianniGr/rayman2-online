#ifndef _COLLISIO_H_
#define _COLLISIO_H_

#pragma once

#include "GAM/Header.h"
#include "MEC/DNMObsta.h"
#include "POS.h"
#include "GEO.h"
#include "MTH/MTH3D.h"

#define C_ucZdmTypePied       0
#define C_ucZdmTypeTronc      1
#define C_ucZdmTypetete       2

#define C_lCompleteCollision        0xFFFFFFFF
#define C_lHandsCollisionIsOn       1
#define C_lFixedCollisionIsOn       2
#define C_lTruncCollisionIsOn       4
#define C_lFeetCollisionIsOn        8
#define C_lHeadCollisionIsOn        16

extern long COL_lHaveITakeSThgIntoTheMug (DNM_tdstMecObstacle           _p_stResultObstacle [] ,
                                                     HIE_tdxHandleToSuperObject _p_stSupObj,
	                                                 POS_tdstCompletePosition * _p_stStartPosition,
	                                                 POS_tdstCompletePosition * _p_stEndPosition);

extern void COL_fn_vNewStaticCollisionForCharacter (HIE_tdxHandleToSuperObject _hCharacter,
                                                               HIE_tdxHandleToSuperObject _hSector,
                                                               POS_tdstCompletePosition * _p_stStartMatrix,
                                                               POS_tdstCompletePosition * _p_stEndMatrix);

extern void COL_fn_vStaticCollisionWithPartOfTreeForSector (HIE_tdxHandleToSuperObject _p_stEngineObj,
                                                                       HIE_tdxHandleToSuperObject _p_stSuperObj,
                                                                       GEO_tdstGeometricObject * _p_stDynamicGeoColl,
                                                                       POS_tdstCompletePosition * _p_stStartMatrix,
                                                                       POS_tdstCompletePosition * _p_stEndMatrix);

extern long COL_fn_lFindNormal (HIE_tdxHandleToSuperObject _hSuperObject,
                                           MTH3D_tdstVector *         _p_stPoint,
                                           MTH3D_tdstVector *         _p_a2_stNormal);

#endif
