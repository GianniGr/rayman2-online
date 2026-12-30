#pragma once

#include <stddef.h>
#include "MTH/MTH3D.h"
#include "GAM/GAMLst.h"

#define C_ucAllowedState      0
#define C_ucProhibitedState   1
#define C_ucStandardLink      0
#define C_ucProportionalLink  1

#include "GAM/STRUCTUR/Anim_s.h"

typedef struct tdstTransition_
{
  LST2_M_StaticElementDeclaration(tdxHandleToTransition)
  tdxHandleToState h_TargetState;
  tdxHandleToState h_StateToGo;

  unsigned char ucLinkingType;

} tdstTransition;

typedef struct tdstProhibit_
{
  LST2_M_StaticElementDeclaration(tdxHandleToProhibit)
  tdxHandleToState h_ProhibitedState;
} tdstProhibit;

typedef struct tdstState_
{

	LST2_M_StaticElementDeclaration(tdxHandleToState)

	struct tdstAnim3d_ *p_stAnim;

	LST2_M_StaticAnchorDeclaration(tdxHandleToTransition) hForTransitionArray;

	LST2_M_StaticAnchorDeclaration(tdxHandleToProhibit) hForProhibitArray;

	tdxHandleToState h_NextState;

	void *h_LinkedMechanicsIdCard;

	unsigned char ucRepeatAnimation;

	signed char scSpeedAnim;

	unsigned char ucTransitionStatusFlag;

	unsigned char ucCustomBits;

} tdstState;

DNM_tdxHandleToMecIdentityCard __cdecl fn_hGetStateMechanicsIdCard(tdxHandleToState h_State);      /* 0x00419990 */
unsigned char    __cdecl fn_ucGetStateCustomBits(tdxHandleToState h_State);          /* 0x004199A0 */
signed char      __cdecl fn_scGetSpeedInState(tdxHandleToState h_State);            /* 0x00419980 */
tdxHandleToState __cdecl fn_hGetStateToGoInTransition(tdxHandleToTransition h_Transition); /* 0x004194B0 */
unsigned char    __cdecl fn_ucGetLinkingTypeInTransition(tdxHandleToTransition h_Transition); /* 0x00415210 */
tdxHandleToState __cdecl fn_hGetNextStateInState(tdxHandleToState h_State);                  /* 0x00419970 */
tdxHandleToTransition __cdecl fn_hIfExistTransitionalWithTargetState(
    tdxHandleToState h_State, tdxHandleToState h_TargetState);                       /* 0x004199B0 */
long             __cdecl fn_hIfExistProhibitedState(
    tdxHandleToState h_State, tdxHandleToState h_TargetState);                       /* 0x004199F0 */
/* 0x0042DE30 */
extern struct tdstAnim3d_* fn_p_stGetAnimInState(tdxHandleToState h_State);
