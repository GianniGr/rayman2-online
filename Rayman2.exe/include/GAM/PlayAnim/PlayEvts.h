#ifndef RAYMAN2_GAM_PLAYANIM_PLAYEVTS_H
#define RAYMAN2_GAM_PLAYANIM_PLAYEVTS_H

#define C_ucNormal  0
#define C_ucReverse 1
#define C_ucStopEvent 2

#include "GAM/STRUCTUR/State.h"

struct HIE_tdstSuperObject_;
void fn_vInitAllEvents(HIE_tdxHandleToSuperObject p_stSuperObject,unsigned short uwFirstFrame);

void fn_vDesInitAllEvents(HIE_tdxHandleToSuperObject p_stSuperObject,tdxHandleToState hNextState,int bStopEvents);
void fn_vPlayEventsSinceLastOneNoLoop(HIE_tdxHandleToSuperObject p_stSuperObject );

void fn_vPlayLastEventsBeforeRestart(HIE_tdxHandleToSuperObject p_stSuperObject );

struct tdstEvent_;
void fn_vPlayEvent( struct tdstEvent_ * p_stEvent, unsigned char ucMode ,HIE_tdxHandleToSuperObject p_stSuperObject);

unsigned short fn_uwGetNbEngineFrameSinceLastMechEvent(HIE_tdxHandleToSuperObject p_stSuperObject);

/* 0x0041B0D0 */
unsigned char GAM_fn_ucGetTypeOfEvent(tdstEvent* _p_stEvent);

struct tdstAnim3d_;
struct tdstObjectsTablesList_;
tdstEvent *fn_p_GetEventsAddress(struct tdstAnim3d_ *_p_stAnim3d,
								 unsigned long	_ulFrame,
								 struct tdstObjectsTablesList_ * _h_ObjectsTablesListElement);

void* GAM_fn_p_xGetEventOfEvent(tdstEvent* _p_stEvent);
/* 0x0041B0F0 */
unsigned char GAM_fn_ucGetFirstCallOfEvent(tdstEvent* _p_stEvent);

unsigned char GAM_fn_ucGetPeriodOfEvent(tdstEvent* _p_stEvent);

#endif
