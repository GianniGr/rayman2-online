#if !defined(__ALWAYS_H__)
#define __ALWAYS_H__

#pragma once

#include "SPO/HieHand.h"
#include "GAM/GAMLst.h"
#include "GAM/STRUCTUR/StdObjSt.h"
#include "GAM/InitEnum.h"
#include "POS.h"
struct tdstEngineObject_;

typedef struct tdstAlwaysModelList_
{
	LST2_M_DynamicElementDeclaration(ALW_tdxHandleToModelList)
	tdObjectType				otObjectModelType;
	struct tdstEngineObject_	*p_stAlwaysObject;
} tdstAlwaysModelList;

typedef struct tdstAlways_
{
	unsigned long				ulMaxNumberOfAlways;
	LST2_M_DynamicAnchorDeclaration(ALW_tdxHandleToModelList) ALW_h_LstAlwaysModel;
 	HIE_tdxHandleToSuperObject	d_stAlwaysSuperObject;
	struct tdstEngineObject_	*d_stAlwaysEngineObjectInit;
	HIE_tdxHandleToSuperObject	*d_hAlwaysGenerator;
} tdstAlways;

void fn_vFirstInitAlwaysStructure();
void fn_vLastDesinitAlwaysStructure();

extern void fn_vAddAnAlwaysModel(struct tdstEngineObject_ *p_stAlwaysObject);
void fn_vKillAllAlwaysModel();
void fn_vInitAlwaysModel(enum tdeObjectTreeInit_ eObjIniType);
extern unsigned char fn_ucIsAnAlwaysObject(struct tdstEngineObject_ *p_stEngineObject);
extern unsigned char fn_ucIsAnAlwaysModel(struct tdstEngineObject_ *p_stEngineObject);

HIE_tdxHandleToSuperObject fn_p_stAllocateAlways
							(
								tdObjectType otObjectModelType,
								HIE_tdxHandleToSuperObject p_stFatherSuperObject,
								HIE_tdxHandleToSuperObject _hGenerator,
								unsigned short uwAction,
								POS_tdstCompletePosition *p_stMatrix
							);
void fn_vKillAlwaysByPersonalType(tdObjectType otPersonalType);
void fn_vKillAlways(struct tdstEngineObject_ *p_stAlwaysObject);
void fn_vKillAllAlways();

void fn_vInitMindForAlways(void);
void fn_vKillAllAlwaysInNonActiveSectors(void);

extern unsigned char fn_ucIsAlwaysGeneratedByMe( HIE_tdxHandleToSuperObject _hAlways, HIE_tdxHandleToSuperObject _hGenerator );
extern unsigned long fn_ulGetNumberOfAlwaysBelongingToMe(HIE_tdxHandleToSuperObject	_hGenerator);

void fn_vClearUnusedAlwaysInDemoMode();

extern tdstAlways g_stAlways;

#endif
