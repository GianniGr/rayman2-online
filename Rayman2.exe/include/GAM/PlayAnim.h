#pragma once

#include <stddef.h>
#include "acp_base.h"
#include "HDL/HDL.h"
#include "GAM.h"
#include "GAM/STRUCTUR/State.h"
#include "GAM/ChanList.h"
#include "GAM/ObjsTbls.h"

#include "GAM/Actions/3dData.h"

#include "GAM/ia_dnm.h"

/* 0x0040FAA0 */
ACP_tdxBool __cdecl PLA_fn_bSetNewState(HIE_tdxHandleToSuperObject p_stSuperObject,
                                        tdxHandleToState h_WantedState,
                                        ACP_tdxBool _bForce,
                                        ACP_tdxBool _bHandleSkippedEventsIfRelevant,
                                        ACP_tdxBool _bPcSkipTransition);

/* 0x0040E9E0 */
ACP_tdxBool __cdecl PLA_fn_bDoAnimPlayerForCharacter(HIE_tdxHandleToSuperObject p_stSuperObject,
                                                     ACP_tdxBool bNoDisplay,
                                                     ACP_tdxBool _bHandleSkippedEventsIfRelevant);

/* 0x0040EDF0 */
void __cdecl PLA_fn_vComputeNextFrame(HIE_tdxHandleToSuperObject p_stSuperObject);

/* 0x0040F2C0 */
void __cdecl PLA_fn_vInitAllChildInHeapNewAnim(HIE_tdxHandleToSuperObject p_stSuperObject,
                                               tdstAnim3d *p_stCurrentAnim,
                                               unsigned short _uwFrameNumber);

/* 0x0040FA60 */
void __cdecl PLA_fn_vRefreshGlobalMatrixOfAnimsHierarchy(HIE_tdxHandleToSuperObject _hSprObj);

/* 0x0040FA30 */
void __cdecl PLA_fn_vRefreshGlobalMatrixUnderCharacter(HIE_tdxHandleToSuperObject _hSprObj);

/* 0x0040E0D0 */
void __cdecl PLA_fn_vDoFrame(tdstAnim3d *p_stCurrentAnim, unsigned short uwCurrentFrame,
                             HIE_tdxHandleToSuperObject p_stSuperObject);

void __cdecl PLA_fn_vInitMatrixHeap(void);      /* 0x0040EF60 */
void __cdecl PLA_fn_vCreateMatrixHeap(void);    /* 0x0040EF80 */
void __cdecl PLA_fn_vInitSupObjHeap(void);      /* 0x0040F090 */
void __cdecl PLA_fn_vCreateSupObjHeap(void);    /* 0x0040F0E0 */
void __cdecl PLA_fn_vInitHeaps(void);           /* 0x0040F100 */
void __cdecl PLA_fn_vCreateAndInitHeaps(void);  /* 0x0040F110 */
/* 0x0040FE50 */
unsigned short __cdecl PLA_fn_uwGetNbFrameInCurrAnim(HIE_tdxHandleToSuperObject p_stSuperObject);

/* PlaBlend.c: the animations drawn between two frames */
void PLA_fn_vKeepStepTime(void);
void PLA_fn_vBlendAnimations(HIE_tdstSuperObject *_hDynamicWorld, MTH_tdxReal _xFactor);

/* 0x0040F840 */
struct tdstEngineObject_;
void __cdecl PLA_fn_vDesInitAllChildOfCharacter(HIE_tdxHandleToSuperObject p_stSuperObject,
                                                struct tdstEngineObject_ *p_stObject);
