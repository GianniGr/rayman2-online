#include <string.h>
#include "acp_base.h"
#include "MTH/MTH_flt.h"
#include "AI.h"
#include "AI/ConvFild.h"
#include "AI/Getset.h"
#include "AI/AITools.h"
#include "AI/ProtFild.h"

#define M_INIT_TRUNCATED_FIELD()
#define M_TEST_TRUNCATED_FIELD(p_stGetSetParam,expression,a,b) (void) fn_ucIsThereFloatIfYesConvertItToInteger(p_stGetSetParam);
#define M_CHECK_TRUNCATED_FIELD(eFieldId,p_stPerso)

/* 0x00487C60 */
void __cdecl fn_vSetFieldTypeInteger(struct tdstGetSetParam_ *p_stGetSetParam)
{
  fn_ucIsThereFloatIfYesConvertItToInteger(p_stGetSetParam);
}

/* 0x00487C70 */
unsigned char fn_ucSetFieldValue(enum tdeFieldId_ eFieldId, HIE_tdxHandleToSuperObject hSuperObjPerso, struct tdstGetSetParam_ *p_stGetSetParam)
{
	enum tdeFieldTypeId_ eFieldType=fn_eGetEngineFieldType(eFieldId);
	tdp_fn_cSetFunctionPtr p_fn_cSetFieldFunction=fn_p_fn_pGetFieldSetFunctionPtr(eFieldId);
	tdp_fn_vSetTypeFunctionPtr p_fn_vSetFieldTypeFunction=fn_p_fn_pGetFieldTypeSetFunctionPtr(eFieldType);

	M_INIT_TRUNCATED_FIELD();

	p_fn_vSetFieldTypeFunction(p_stGetSetParam);

	M_CHECK_TRUNCATED_FIELD(eFieldId,hSuperObjPerso);

	return(p_fn_cSetFieldFunction(hSuperObjPerso,p_stGetSetParam));
}

/* 0x00487CB0 */
void __cdecl fn_vGetFieldTypeFloat(struct tdstGetSetParam_ *p_stGetSetParam)
{
  if (!M_IsFloatType(p_stGetSetParam))
  {
	M_Full_GetSetParam_Float(p_stGetSetParam,MTH_M_xLongToReal(M_GetSetParam_lValue(p_stGetSetParam)));
  }
}

/* 0x00487CD0 */
void __cdecl fn_vGetFieldTypeInteger(struct tdstGetSetParam_ *p_stGetSetParam)
{
  if (M_IsFloatType(p_stGetSetParam))
  {
	M_Full_GetSetParam_Integer(p_stGetSetParam,MTH_M_xRealToLong(M_GetSetParam_xValue(p_stGetSetParam)));
  }
}

/* 0x00487CF0 */
unsigned char fn_ucGetFieldValue(enum tdeFieldId_ eFieldId, HIE_tdxHandleToSuperObject hSuperObjPerso, struct tdstGetSetParam_ *p_stGetSetParam)
{
    enum tdeFieldTypeId_ eFieldType=fn_eGetEngineFieldType(eFieldId);
	tdp_fn_cGetFunctionPtr p_fn_cGetFieldFunction=fn_p_fn_pGetFieldGetFunctionPtr(eFieldId);
    tdp_fn_vGetTypeFunctionPtr p_fn_vGetFieldTypeFunction=fn_p_fn_pGetFieldTypeGetFunctionPtr(eFieldType);
    char                  ret                        = C_INVALID_SET;

    M_GetSetParam_Clear(p_stGetSetParam);

    ret = p_fn_cGetFieldFunction(hSuperObjPerso,p_stGetSetParam);

    if (ret == C_VALID_GET)
    {

        p_fn_vGetFieldTypeFunction(p_stGetSetParam);
    }
    return(ret);
}
