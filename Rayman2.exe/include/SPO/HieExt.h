#ifndef RAYMAN2_SPO_HIEEXT_H
#define RAYMAN2_SPO_HIEEXT_H

#include "HIE/HieSpObj.h"

void HIE_fn_vDestroySuperObject(HIE_tdxHandleToSuperObject hOldSuperObject);

HIE_tdxHandleToSuperObject HIE_fn_hForceGetSuperObjectNextBrother(HIE_tdxHandleToSuperObject _hSprObj);

HIE_tdxHandleToSuperObject HIE_fn_hForceGetSuperObjectPrevBrother(HIE_tdxHandleToSuperObject _hSprObj);

void HIE_fn_vInvalidateAllGlobalMatrices(void);

void HIE_fn_vPushMatrix(HIE_tdxHandleToSuperObject hSprObj);

/* 0x0045BFF0 */
extern void HIE_fn_vPopMatrix (void);

void HIE_fn_vPushOnCameraMatrixStack(HIE_tdxHandleToSuperObject _hSprObj);

extern void HIE_fn_vPopOnCameraMatrixStack();

void HIE_fn_vComputeNewRelativeMatrix(HIE_tdxHandleToSuperObject _hSprObj);

void HIE_fn_vComputeNewRelativeScaleMatrix(HIE_tdxHandleToSuperObject _hSprObj);

void HIE_fn_vChangeFather(HIE_tdxHandleToSuperObject _hSprObj, HIE_tdxHandleToSuperObject _hNewFather, ACP_tdxBool _bFirstChild);

void HIE_fn_vIsolate(HIE_tdxHandleToSuperObject _hSprObj);

void HIE_fn_vPseudoIsolate(HIE_tdxHandleToSuperObject _hSprObj);

HIE_tdxHandleToSuperObjectTab HIE_fn_p_stCreateSuperObjectTab(long _lSize);

extern HIE_tdxHandleToSuperObject HIE_fn_hGetChildNumber(HIE_tdxHandleToSuperObject _hParent, long _lNumber);

void HIE_fn_vInvalidateOneGlobalMatrix(HIE_tdxHandleToSuperObject _hSprObj);

void HIE_fn_vInitGlobalMatrixFrameCounter(long lValue);

void HIE_fn_vRefreshHierarchy(HIE_tdxHandleToSuperObject _hSprObj);

void HIE_fn_vInvalidateHierarchy(HIE_tdxHandleToSuperObject _hSprObj);

#define HIE_M_ForEachMovingChildOf(_hSprObj,_hChild,_hNextChild,_i) \
for														\
(														\
	(_i)=0,(_hChild)=HIE_fn_hGetSuperObjectFirstChild(_hSprObj),(_hNextChild)=HIE_fn_hForceGetSuperObjectNextBrother(_hChild);		\
	HIE_fn_bIsSuperObjectValid(_hChild);									\
	(_i)++,(_hChild)=(_hNextChild),(_hNextChild)=HIE_fn_hForceGetSuperObjectNextBrother(_hChild)			\
)

#define HIE_M_InvForEachMovingChildOf(_hSprObj,_hChild,_hPrevChild,_i) \
for														\
(														\
	(_i)=HIE_fn_lGetNumberOfChildren(_hSprObj),(_hChild)=HIE_fn_hGetSuperObjectLastChild(_hSprObj),(_hPrevChild)=HIE_fn_hForceGetSuperObjectPrevBrother(_hChild);		\
	HIE_fn_bIsSuperObjectValid(_hChild);									\
	(_i)--,(_hChild)=(_hPrevChild),(_hPrevChild)=HIE_fn_hForceGetSuperObjectPrevBrother(_hChild)			\
)

#endif
