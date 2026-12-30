#include "AI.h"
#include "AI/EnumOper.h"
#include "AI/ProtOper.h"
#include "AI/CFast.h"

tdstOperatorEntry a_stOperatorTable[eNbOperator]
=
{

		#define M_DEFINE_OPERATOR(a,b,c,d,e,f) { d },
	#include "AI/DefOper.h"
	#undef M_DEFINE_OPERATOR
}
;

tdp_fn_p_stOperatorFunctionPtr fn_p_fn_pGetOperatorFunctionPtr(enum tdeOperatorId_ eOperatorId)
{
  return(a_stOperatorTable[eOperatorId].p_fn_p_stOperatorFunction);
}
