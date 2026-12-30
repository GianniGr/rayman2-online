#include "GAM/STRUCTUR/State.h"

tdxHandleToState __cdecl fn_hGetTargetStateInTransition(tdxHandleToTransition h_Transition);

unsigned char __cdecl fn_ucGetLinkingTypeInTransition(tdxHandleToTransition h_Transition)
{
    return (h_Transition->ucLinkingType);
}

tdxHandleToState __cdecl fn_hGetStateToGoInTransition(tdxHandleToTransition h_Transition)
{
    return (h_Transition->h_StateToGo);
}

tdxHandleToState __cdecl fn_hGetNextStateInState(tdxHandleToState h_State)
{
    return (h_State->h_NextState);
}

signed char __cdecl fn_scGetSpeedInState(tdxHandleToState h_State)
{
    return (h_State->scSpeedAnim);
}

/* 0x00419990 */
DNM_tdxHandleToMecIdentityCard __cdecl fn_hGetStateMechanicsIdCard(tdxHandleToState h_State)
{
 return(h_State->h_LinkedMechanicsIdCard);
}

/* 0x004199A0 */
unsigned char __cdecl fn_ucGetStateCustomBits(tdxHandleToState h_State)
{
    return (h_State->ucCustomBits);
}

/* 0x004199B0 */
tdxHandleToTransition __cdecl fn_hIfExistTransitionalWithTargetState(
    tdxHandleToState h_State, tdxHandleToState h_TargetState)
{
	int i;
  struct tdstTransition_ *p_stTransition;

	LST2_M_StaticForEachElementOf(&h_State->hForTransitionArray, p_stTransition, i)
	{
		if	(fn_hGetTargetStateInTransition(p_stTransition) == h_TargetState)
		{
			return	p_stTransition;
		}
	}
	return NULL;
}

long __cdecl fn_hIfExistProhibitedState(tdxHandleToState h_State, tdxHandleToState h_TargetState)
{
  struct tdstProhibit_ *p_stProhibit;
	int i,max;

  p_stProhibit =  (struct tdstProhibit_ *) LST2_M_StaticGetFirstElement(&h_State->hForProhibitArray);
	max=LST2_M_StaticGetNumberOfElements(&h_State->hForProhibitArray);
	i=0;
	while((p_stProhibit != NULL)&&(i<max))
  {
		if(p_stProhibit->h_ProhibitedState == h_TargetState)
		{
			return(1);
		}
    p_stProhibit =  (struct tdstProhibit_ *) LST2_M_StaticGetNextElement(p_stProhibit);
		++i;
	}

  return(0);
}

/* 0x00419970 */
struct tdstAnim3d_* fn_p_stGetAnimInState(tdxHandleToState h_State)
{
    return (h_State->p_stAnim);
}

tdxHandleToState __cdecl fn_hGetTargetStateInTransition(tdxHandleToTransition h_Transition)
{
    return (h_Transition->h_TargetState);
}
