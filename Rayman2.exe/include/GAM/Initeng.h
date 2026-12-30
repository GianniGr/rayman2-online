#if !defined(__INITENG_H__)
#define __INITENG_H__

#pragma once

#include "GAM/Header.h"
#include "SND/sndtype.h"

extern SND_tduRefEvt g_stBeginMapSoundEvent;

extern ACP_tdxBool g_bBeginMapSoundEventFlag;

void fn_vInitEngineWhenInitApplication(void);
void fn_vDesinitEngineWhenLeaveApplication(void);

void fn_vFirstInitEngine(void);
void fn_vLastDesinitEngine(void);

void fn_vInitGameLoop(void);
void fn_vDesInitGameLoop(void);
void fn_vInitLevelLoop(void);
void fn_vDesInitLevelLoop(void);
void fn_vInitDeadLoop(void);
void fn_vDesInitDeadLoop(void);

void fn_vInitAllLinkTables(void);

void fn_vReinitTheMap(void);
void fn_vReinitTheStaticHierarchie(HIE_tdxHandleToSuperObject hSuperObject);

void fn_vVerifySomeProgramVariables(void);

unsigned char GetCurrentLanguage();

#endif
