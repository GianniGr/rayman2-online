#include "AI.h"
#include "AI/EnumFild.h"
#include "AI/VarType.h"
#include "AI/ConvFild.h"
#include "AI/ProtFild.h"

/* 0x00403290 */
void fn_vSetFieldTypeVector(struct tdstGetSetParam_ *p_stGetSetParam)
{
}

void fn_vGetFieldTypeComport(struct tdstGetSetParam_ *p_stGetSetParam)
{
}

void fn_vSetFieldTypeComport(struct tdstGetSetParam_ *p_stGetSetParam)
{
}

typedef struct tdstFieldEntry_
{
	enum tdeFieldTypeId_ eType;
    tdp_fn_cGetFunctionPtr p_fn_cGetFieldFunction;
    tdp_fn_cSetFunctionPtr p_fn_cSetFieldFunction;
} tdstFieldEntry;

tdstFieldEntry a_stFieldTable[eNbField]
=
{

			#define M_DEFINE_FIELD(a,b,english,c,d,e,f) { d,e,f },
	#include "AI/DefFild.h"
	#undef M_DEFINE_FIELD
}
;

typedef struct tdstFieldTypeEntry_
{
  enum tdeVariableType_ eType;
  tdp_fn_vGetTypeFunctionPtr fn_p_fn_vGetTypeFunction;
  tdp_fn_vSetTypeFunctionPtr fn_p_fn_vSetTypeFunction;
} tdstFieldTypeEntry;

tdstFieldTypeEntry a_stFieldTypeTable[eNbFieldType]=
{
	#define M_DEFINE_FIELD_TYPE(a,b,c,d) {b,c,d},
	#include "AI/FildType.h"
	#undef M_DEFINE_FIELD_TYPE
};

/* 0x00488FA0 */
tdp_fn_vGetTypeFunctionPtr fn_p_fn_pGetFieldTypeGetFunctionPtr(enum tdeFieldTypeId_ eFieldTypeId)
{
	return(a_stFieldTypeTable[eFieldTypeId].fn_p_fn_vGetTypeFunction);
}

/* 0x00488FB0 */
tdp_fn_vSetTypeFunctionPtr fn_p_fn_pGetFieldTypeSetFunctionPtr(enum tdeFieldTypeId_ eFieldTypeId)
{
	return(a_stFieldTypeTable[eFieldTypeId].fn_p_fn_vSetTypeFunction);
}

/* 0x00488FC0 */
enum tdeFieldTypeId_ fn_eGetEngineFieldType(enum tdeFieldId_ eFieldId)
{
    return(a_stFieldTable[eFieldId].eType);
}

/* 0x00488FD0 */
tdp_fn_cGetFunctionPtr fn_p_fn_pGetFieldGetFunctionPtr(enum tdeFieldId_ eFieldId)
{
  return(a_stFieldTable[eFieldId].p_fn_cGetFieldFunction);
}

/* 0x00488FE0 */
tdp_fn_cSetFunctionPtr fn_p_fn_pGetFieldSetFunctionPtr(enum tdeFieldId_ eFieldId)
{
  return(a_stFieldTable[eFieldId].p_fn_cSetFieldFunction);
}
