#if !defined(__OBJINIT_H__)
#define __OBJINIT_H__

#pragma once

#include <stdio.h>
#include "SPO/HieHand.h"
#include "GAM/STRUCTUR/StdObjSt.h"
#include "GAM/InitEnum.h"
struct tdstEngineObject_;

void fn_vDestroyAllHierarchy(HIE_tdxHandleToSuperObject p_stSuperObject);

HIE_tdxHandleToSuperObject fn_p_stAllocateEngineSuperObject(FILE *p_stHandle,tdObjectType otObjectFamilyType,tdObjectType otObjectModelType,tdObjectType otObjectPersonalType);
HIE_tdxHandleToSuperObject fn_p_stFreeEngineSuperObject(HIE_tdxHandleToSuperObject p_stSuperObject);

struct tdstEngineObject_ *fn_p_stAllocateEngineObject(FILE *p_stHandle,tdObjectType otObjectFamilyType,tdObjectType otObjectModelType,tdObjectType otObjectPersonalType);
struct tdstEngineObject_ *fn_p_stFreeEngineObject(struct tdstEngineObject_ *p_stTempObject);

void fn_vDesinitOneObject(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjIniType);

void fn_vForceActiveAnObject(struct tdstEngineObject_ *p_stObject);
void fn_vActiveAnObject(struct tdstEngineObject_ *p_stObject);
void fn_vDesactiveAnObject(struct tdstEngineObject_ *p_stObject);

void fn_vKillEngineObjectNotAlways(struct tdstEngineObject_ *p_stObject);
void fn_vKillEngineObjectOrAlwaysByPointer(struct tdstEngineObject_ *p_stObject);
void fn_vKillEngineObjectOrAlwaysByPersonalType(tdObjectType otPersonalType);

void fn_vInitAllObjectsWhenNewGameStart(void);
void fn_vInitAllObjectsWhenMapJustLoaded(void);
void fn_vInitAllObjectsWhenSavedGameJustLoaded(void);
void fn_vInitObjectsWhenPlayerChangeSector(HIE_tdxHandleToSuperObject hCharacter,HIE_tdxHandleToSuperObject hCurrentSector,HIE_tdxHandleToSuperObject hPreviousSector);
void fn_vForceReinitAllObjects(void);
void fn_vSnifThePlayerIsDead(void);

void fn_vSnifThePlayerIsDeadWithResurrectionAt(HIE_tdxHandleToSuperObject _hCharacterPositionOne,HIE_tdxHandleToSuperObject _hCharacterPositionTwo);
void fn_vInitAllObjectsWhenPlayerDead(void);

void fn_vInitAllObjectTree(enum tdeObjectTreeInit_ eObjIniType,HIE_tdxHandleToSuperObject p_stSupObject);

extern void fn_vAddChildToSuperObject(HIE_tdxHandleToSuperObject hChild,char *szFamily,char *szModel,char *szPersonal);
extern void fn_vInitOneObject(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjIniType);

#endif
