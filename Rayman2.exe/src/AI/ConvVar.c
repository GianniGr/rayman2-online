#include "AI.h"
#include "AI/AI_Struc.h"
#include "AI/ConvVar.h"
#include "AI/DsgMem.h"
#include "SAI/SAI_Enum.h"
#include "GAM/InitEnum.h"

#define fn_ucSetDsgVarSuperObject       fn_ucSetDsgVarPerso

#include "AI/ProtVar.h"

typedef struct tdstDsgVarTypeTableEntry_
{

  enum tdeVariableType_ eVariableType;
  tdp_fn_ucGetDsgVarFunctionPtr p_fn_ucGetDsgVarFunction;
  tdp_fn_ucSetDsgVarFunctionPtr p_fn_ucSetDsgVarFunction;
} tdstDsgVarTypeTableEntry;

/* 0x004A4278 */
tdstDsgVarTypeTableEntry a_stDsgVarTypeTable[eNbDsgVarType]=
{
			#define M_DEFINE_DSGVAR_TYPE(a,b,c,d,e,f,g,h,i,j) {d,g,h},
	#include "AI/DefVar.h"
	#undef M_DEFINE_DSGVAR_TYPE
};

/* 0x00481850 */
tdp_fn_ucGetDsgVarFunctionPtr fn_p_fn_pGetDsgVarGetFunctionPtr(enum tdeDsgVarTypeId_ eDsgVarTypeId)
{
	return(a_stDsgVarTypeTable[eDsgVarTypeId].p_fn_ucGetDsgVarFunction);
}

/* 0x00481860 */
tdp_fn_ucSetDsgVarFunctionPtr fn_p_fn_pGetDsgVarSetFunctionPtr(enum tdeDsgVarTypeId_ eDsgVarTypeId)
{
	return(a_stDsgVarTypeTable[eDsgVarTypeId].p_fn_ucSetDsgVarFunction);
}

/* 0x00481870 */
enum tdeVariableType_ fn_GetDsgVarType(enum tdeDsgVarTypeId_ eDsgVarTypeId)
{
   return(a_stDsgVarTypeTable[eDsgVarTypeId].eVariableType);
}
