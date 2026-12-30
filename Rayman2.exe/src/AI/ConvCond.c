#include "AI.h"
#include "AI/EnumCond.h"
#include "AI/ConvCst.h"
#include "AI/ProtCond.h"
#if defined(RAYMAN2_DREAMCAST_LEVELS)
#include "GAM/Specif/DCScript.h"
#endif
#include "AI/CFast.h"

#if defined(RAYMAN2_DREAMCAST_LEVELS)
tdstConditionEntry a_stConditionTable[eNbCond + 1]
#else
tdstConditionEntry a_stConditionTable[eNbCond]
#endif
=
{

		#define M_DEFINE_CONDITION(a,b,english,c,d,e,f) { d,f },
	#include "AI/DefCond.h"
	#undef M_DEFINE_CONDITION
#if defined(RAYMAN2_DREAMCAST_LEVELS)
	{ fn_p_stDummyCondition, NOT_ULTRA_ABLE }
#endif
}
;
typedef char AI_PC_ac_CheckNbCond[(eNbCond == 149) ? 1 : -1];

/* 0x00487D60 */
unsigned char fn_ucGetConditionUltraOperator(enum tdeCondId_ eCondId)
{
  return(a_stConditionTable[eCondId].bUltraCondtionFlag);
}

/* 0x00487D70 */
tdp_fn_p_stConditionFunctionPtr fn_p_fn_pGetConditionFunctionPtr(enum tdeCondId_ eCondId)
{
  return(a_stConditionTable[eCondId].p_fn_p_stConditionFunction);
}
