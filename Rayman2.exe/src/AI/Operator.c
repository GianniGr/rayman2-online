#include "AI.h"
#include "AI/ProtOper.h"
#include "AI/EnumType.h"
#include "GAM.h"
#include "AI/AI_Struc.h"
#include "AI/DsgMem.h"
#include "AI/ConvVar.h"

#include "AI/Getset.h"

#include <math.h>

/* 0x0049CD04 */
#define AI_OPER_xDivEpsilon  (*(const float *)&AI_OPER_xDivEpsilon_bits)
#define AI_OPER_xOne         (*(const float *)&AI_OPER_xOne_bits)

#include "AI/AITools.h"
#include "AI/StrIntel.h"

/* 0x00481CB0 */
extern void __cdecl fn_vOperatorGetDsgVar(unsigned char ucVarId, unsigned char ucIndex,
                                          HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stValue);
#include "AI/EnumFild.h"
/* 0x00481D70 */
extern void __cdecl fn_vOperatorGetField(enum tdeFieldId_ eFieldId, HIE_tdxHandleToSuperObject hSuperObjPerso,tdstGetSetParam *p_stValue);

/* 0x00482450 */
extern void __cdecl fn_vGetFieldOrDsgVarForAffectOperator(HIE_tdxHandleToSuperObject hSuperObjPerso,
        tdeTypeInterpret eTypeInterpret, unsigned char ucVarId, unsigned char ucIndex, tdeFieldId eFieldId,
        tdstGetSetParam *p_stValue);
/* 0x004824A0 */
extern void __cdecl fn_vSetFieldOrDsgVarForAffectOperator(HIE_tdxHandleToSuperObject hSuperObjPerso,
        tdeTypeInterpret eTypeInterpret, unsigned char ucVarId, unsigned char ucIndex, tdeFieldId eFieldId,
        tdstGetSetParam *p_stValue);
/* 0x00482420 */
extern void __cdecl fn_vOperatorSetDsgVar(unsigned char ucVarId, unsigned char ucIndex,
                                          HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stValue);
/* 0x00482520 */
extern void __cdecl fn_vSetVectorComponentForAffectOperator(unsigned char ucXYZflag, MTH3D_tdstVector *p_stVector, MTH_tdxReal xReal);
extern void __cdecl fn_vBuildVectorForAffectOperator(unsigned char ucXYZflag, tdstGetSetParam *p_stParam, MTH_tdxReal xReal);

/* 0x0049CD0C */
#define AI_OPER_xZero        (*(const float *)&AI_OPER_xZero_bits)

#include <stddef.h>

#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"

#include "AI/EnumOper.h"

#include "AI/ActConst.h"
#include "AI/AI_Erm.h"
#include "HIE/HieSpObj.h"

/* long is 64-bit on LP64 (x86_64): the AI's integers wrap at 32 bits as on the original's
   targets (level scripts rely on it, e.g. the generated checksum objects' sums of squares) */
#define AI_MTH_M_lAdd(A,B) ( (long)(int)((unsigned int)(A)+(unsigned int)(B)) )
#define AI_MTH_M_lSub(A,B) ( (long)(int)((unsigned int)(A)-(unsigned int)(B)) )
#define AI_MTH_M_lMul(A,B) ( (long)(int)((unsigned int)(A)*(unsigned int)(B)) )
#define AI_MTH_M_lDiv(A,B) ( (A)/(B) )
#define AI_MTH_M_xAdd(A,B) MTH_M_xAdd(A,B)
#define AI_MTH_M_xSub(A,B) MTH_M_xSub(A,B)
#define AI_MTH_M_xMul(A,B) MTH_M_xMul(A,B)
#define AI_MTH_M_xDiv(A,B) MTH_M_xDiv(A,B)
#define M_Operator_Arith(ucIsThereFloat,Func,p_stParam1,p_stParam2,p_stValue) \
if ((ucIsThereFloat)) \
{ \
    M_Full_GetSetParam_Float(p_stValue, \
      AI_MTH_M_x##Func( \
      M_GetSetParam_xValue(p_stParam1), \
      M_GetSetParam_xValue(p_stParam2)  \
      ) \
    ); \
} \
else \
{ \
    M_Full_GetSetParam_Integer(p_stValue, \
      AI_MTH_M_l##Func(  \
      M_GetSetParam_lValue(p_stParam1), \
      M_GetSetParam_lValue(p_stParam2)  \
      ) \
    ); \
}

void fn_vOperatorSetDsgVar(unsigned char ucVarId,unsigned char ucIndex,HIE_tdxHandleToSuperObject hSuperObjPerso,tdstGetSetParam *p_stValue);
void fn_vGetFieldOrDsgVarForAffectOperator(HIE_tdxHandleToSuperObject hSuperObjPerso,tdeTypeInterpret eTypeInterpret,unsigned char ucVarId,unsigned char ucIndex,tdeFieldId eFieldId,tdstGetSetParam *p_stValue);
void fn_vSetFieldOrDsgVarForAffectOperator(HIE_tdxHandleToSuperObject hSuperObjPerso,tdeTypeInterpret eTypeInterpret,unsigned char ucVarId,unsigned char ucIndex,tdeFieldId eFieldId,tdstGetSetParam *p_stValue);
void fn_vSetVectorComponentForAffectOperator(unsigned char ucXYZflag,MTH3D_tdstVector *p_stVector,MTH_tdxReal xReal);
void fn_vBuildVectorForAffectOperator(unsigned char ucXYZflag,tdstGetSetParam *p_stParam,MTH_tdxReal xReal);
void __cdecl fn_vOperatorSetField(enum tdeFieldId_ eFieldId,HIE_tdxHandleToSuperObject hSuperObjPerso,tdstGetSetParam *p_stValue);

tdstNodeInterpret *__cdecl fn_p_stScalarOperator(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstGetSetParam stParam2;
	tdeOperatorId eOperatorId = M_eOperatorIdInterpret(p_stTree-1);
	unsigned char ucIsThereFloat;

	if ( eOperatorId == eOperator_ScalarUnaryMinus)
	{
		M_Full_GetSetParam_Integer(p_stValue,0);
	}
	else
	{

		M_EvalNextParameter(p_stValue);

		if ( (eOperatorId == eOperator_ScalarMulScalar) || (eOperatorId == eOperator_ScalarDivScalar) )
		{

			if ( MTH_M_bIsNull(M_ReturnParam_xValue(p_stValue)) )
			{

				return fn_p_stSkipThisArgument(p_stTree);
			}
		}
	}

	M_EvalNextParameter(&stParam2);

	ucIsThereFloat = fn_ucAreThereFloatIfYesConvertThem(p_stValue, &stParam2);

	switch ( eOperatorId )
	{
	case eOperator_ScalarPlusScalar:
		M_Operator_Arith(ucIsThereFloat,Add,p_stValue,&stParam2,p_stValue);
		return(p_stTree);
		break;

	case eOperator_ScalarUnaryMinus:
	case eOperator_ScalarMinusScalar:
		M_Operator_Arith(ucIsThereFloat,Sub,p_stValue,&stParam2,p_stValue);
		return(p_stTree);
		break;

	case eOperator_ScalarMulScalar:
		M_Operator_Arith(ucIsThereFloat,Mul,p_stValue,&stParam2,p_stValue);
		return(p_stTree);
		break;

	case eOperator_ScalarDivScalar:
		if (((ucIsThereFloat) && (MTH_M_bDifferentWithEpsilon(M_GetSetParam_xValue(&stParam2),MTH_C_ZERO,MTH_C_EpsilonPlus)))
			|| ((!ucIsThereFloat) && ( M_GetSetParam_lValue(&stParam2)!=0)))
		{
			M_Operator_Arith(ucIsThereFloat, Div, p_stValue, &stParam2, p_stValue);
		}
		else
		{
			M_Full_GetSetParam_Integer(p_stValue,0);
		}
		return(p_stTree);

	default:
		break;
	}
	M_Full_GetSetParam_Integer(p_stValue,0);
	return(p_stTree);
}

/* 0x00481A60 */
tdstNodeInterpret *__cdecl fn_p_stVectorOperator(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  tdstGetSetParam stParam1, stParam2;
  tdeOperatorId eOperatorId=M_eOperatorIdInterpret(p_stTree-1);
  MTH3D_tdstVector *p_stVector,*p_stVector1,*p_stVector2=NULL;
  MTH_tdxReal xFactor=MTH_C_ONE;

  M_EvalNextParameter(&stParam1);
  p_stVector1=&M_GetSetParam_stVertexValue(&stParam1);

  if (eOperatorId!=eOperator_VectorUnaryMinus)
  {
	M_EvalNextParameter(&stParam2);
	if ( (eOperatorId==eOperator_VectorPlusVector) || (eOperatorId==eOperator_VectorMinusVector) )
	{
	  p_stVector2=&M_GetSetParam_stVertexValue(&stParam2);
	}
	else
	{
	  xFactor=M_ReturnParam_xValue(&stParam2);
	}
  }

  p_stVector=&M_GetSetParam_stVertexValue(p_stValue);
  M_GetSetParam_Type(p_stValue)=E_vt_Vector;

  switch(eOperatorId)
  {
	case eOperator_VectorPlusVector:
		MTH3D_M_vAddVector(p_stVector,p_stVector1,p_stVector2);
		return(p_stTree);
	case eOperator_VectorMinusVector:
		MTH3D_M_vSubVector(p_stVector,p_stVector1,p_stVector2);
		return(p_stTree);
	case eOperator_VectorMulScalar:
		MTH3D_M_vMulScalarVector(p_stVector,xFactor,p_stVector1);
		return(p_stTree);
	case eOperator_VectorDivScalar:
		if (MTH_M_bDifferentWithEpsilon(xFactor,MTH_C_ZERO,MTH_C_EpsilonPlus))
		{
		  MTH3D_M_vDivScalarVector(p_stVector,p_stVector1,xFactor);
		}
		else
		{
			MTH3D_M_vNullVector(p_stVector);
		}
		return(p_stTree);
	case eOperator_VectorUnaryMinus:
		MTH3D_M_vNegVector(p_stVector,p_stVector1);
		return(p_stTree);
		default:
		  break;
  }
  MTH3D_M_vNullVector(p_stVector);
  return(p_stTree);
}

/* 0x00481C10 */
tdstNodeInterpret *__cdecl fn_p_stOperatorGetPerso(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, HIE_tdxHandleToSuperObject *hSuperObjPersoFound)
{
  HIE_tdxHandleToSuperObject hSuperObjPerso;
  tdstGetSetParam stValue;
	M_EvalNextParameter(&stValue);

	/* FIX(BUGS.md#21) */
	/* no perso (Nobody): NULL, as the original's debug build reads it, instead of a read through NULL */
  hSuperObjPerso = M_GetSetParam_p_stEngineObjValue(&stValue) ? M_GetSetParam_p_stSupObjValue(&stValue) : NULL;

	*hSuperObjPersoFound=hSuperObjPerso;

	return(p_stTree);
}

/* 0x00481C50 */
tdstNodeInterpret *__cdecl fn_p_stArrayOperator(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	unsigned char ucVarId=0;
	unsigned char ucIndex=0;
	HIE_tdxHandleToSuperObject hSuperObjPerso=p_SuperObjPerso;
	tdeTypeInterpret eTypeInterpret = M_GetTypeInterpret(p_stTree);

	if (eTypeInterpret==E_ti_Operator)
	{
		p_stTree++;
		p_stTree=fn_p_stOperatorGetPerso(p_SuperObjPerso,p_stTree,&hSuperObjPerso);
	}

	ucVarId= (unsigned char) M_ucVarIdInterpret(p_stTree);
	p_stTree++;

	M_EvalNextParameter(p_stValue);
	ucIndex=(unsigned char) M_lValueInterpret(p_stValue);

	fn_vOperatorGetDsgVar(ucVarId,ucIndex,hSuperObjPerso,p_stValue);

	return(p_stTree);
}

/* 0x00481CB0 */
void __cdecl fn_vOperatorGetDsgVar(unsigned char ucVarId, unsigned char ucIndex,
                                   HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stValue)
{
   if (fn_ucGetDsgVar(ucVarId, ucIndex, AI_M_stGetMindOfSuperObj(hSuperObjPerso), p_stValue)==C_INVALID_GET)
   {
   }
}

/* 0x00481CE0 */
tdstNodeInterpret *fn_p_stDotOperator(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

	HIE_tdxHandleToSuperObject hSuperObjPerso;
	tdeTypeInterpret eTypeInterpret;
	unsigned char ucIndex=0;

    p_stTree=fn_p_stOperatorGetPerso(p_SuperObjPerso,p_stTree,&hSuperObjPerso);

	eTypeInterpret = M_GetTypeInterpret(p_stTree);

    if (eTypeInterpret==E_ti_DsgVarRef)
    {
       unsigned char ucVarId = (unsigned char) M_ucVarIdInterpret(p_stTree);
			 p_stTree ++;
       fn_vOperatorGetDsgVar(ucVarId,ucIndex,hSuperObjPerso,p_stValue);
    }
	else if (eTypeInterpret==E_ti_Field)
    {
       enum tdeFieldId_ eFieldId = M_eFieldIdInterpret(p_stTree);
			 p_stTree ++;
       fn_vOperatorGetField(eFieldId,hSuperObjPerso,p_stValue);
	}
	else if ( (eTypeInterpret==E_ti_Operator) && (M_eOperatorIdInterpret(p_stTree)==eOperator_ModelCast) )
	{

		p_stTree=fn_p_stEvalTree(p_SuperObjPerso,p_stTree,p_stValue);
	}
    return(p_stTree);
}

/* 0x00481D70 */
void __cdecl fn_vOperatorGetField(enum tdeFieldId_ eFieldId, HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stValue)
{
   if (fn_ucGetFieldValue(eFieldId, hSuperObjPerso, p_stValue) == C_INVALID_GET)
   {
	  M_AIFatalError(E_uwAIFatalInvalidAccessToField);
   }
}

/* 0x00481DA0 */
tdstNodeInterpret *__cdecl fn_p_stVectorDotOperator(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    tdeOperatorId eOperatorId=M_eOperatorIdInterpret(p_stTree-1);

    M_EvalNextParameter(p_stValue);
    if (M_IsVectorType(p_stValue))
	{
    	MTH3D_tdstVector *p_stVector=&M_GetSetParam_stVertexValue(p_stValue);

		switch(eOperatorId)
		{
			case eOperator_GetVectorX:
				M_Full_GetSetParam_Float(p_stValue,MTH3D_M_xGetXofVector(p_stVector) );
				return(p_stTree);

			case eOperator_GetVectorY:
				M_Full_GetSetParam_Float(p_stValue,MTH3D_M_xGetYofVector(p_stVector) );
				return(p_stTree);

			case eOperator_GetVectorZ:
				M_Full_GetSetParam_Float(p_stValue,MTH3D_M_xGetZofVector(p_stVector) );
				return(p_stTree);
		default:
		  break;
		}
	}
    return(p_stTree);
}

tdstNodeInterpret *fn_p_stAffectOperator(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  tdstGetSetParam stParam1, stParam2;
  tdeFieldId eFieldId=eNbField;
  unsigned char ucVarId=0xFF;
  unsigned char ucIndex=0;
  unsigned char ucXYZflag=0;
  unsigned char ucNbParam=0;

  HIE_tdxHandleToSuperObject hSuperObjPerso = p_SuperObjPerso;
  tdeOperatorId eOperatorId = M_eOperatorIdInterpret(p_stTree-1);
  tdeTypeInterpret eTypeInterpret = M_GetTypeInterpret(p_stTree);

  if ( eOperatorId == eOperator_AffectArray )
  {
		ucNbParam = fn_ucGetTreeNbParam(p_stTree)-1;
  }

  if ( eTypeInterpret == E_ti_Operator )
  {

		{
			register tdeOperatorId eOpId = M_eOperatorIdInterpret(p_stTree);
			if ( eOpId == eOperator_GetVectorX )
				ucXYZflag = 1;
			else if ( eOpId == eOperator_GetVectorY )
				ucXYZflag = 2;
			else if ( eOpId == eOperator_GetVectorZ )
				ucXYZflag = 3;
		}
		if ( ucXYZflag )
		{
			p_stTree ++;
			eTypeInterpret = M_GetTypeInterpret(p_stTree);
		}
  }

  if ( eTypeInterpret == E_ti_Operator )
  {

		if ( M_eOperatorIdInterpret(p_stTree) == eOperator_Dot )
		{

			p_stTree=fn_p_stOperatorGetPerso(p_SuperObjPerso,p_stTree + 1,&hSuperObjPerso);
			eTypeInterpret = M_GetTypeInterpret(p_stTree);
		}
		else
		{
			p_stTree ++;
			eTypeInterpret = M_GetTypeInterpret(p_stTree);
			if ( eTypeInterpret == E_ti_Operator )
			{
				if ( M_eOperatorIdInterpret(p_stTree) == eOperator_Dot )
				{

					p_stTree = fn_p_stOperatorGetPerso(p_SuperObjPerso, p_stTree + 1, &hSuperObjPerso);
				}
			}
			ucVarId = (unsigned char) M_ucVarIdInterpret(p_stTree);
			p_stTree ++;
			eTypeInterpret = E_ti_Operator;
		}
  }

  if ( eTypeInterpret == E_ti_DsgVarRef )
  {
	ucVarId = (unsigned char) M_ucVarIdInterpret(p_stTree);
		p_stTree ++;
  }
  else if ( eTypeInterpret == E_ti_Field )
  {
	eFieldId = M_eFieldIdInterpret(p_stTree);
		p_stTree ++;
  }
  else if ( eTypeInterpret == E_ti_Operator )
  {
		M_EvalNextParameter(p_stValue);
		ucIndex = (unsigned char) M_ReturnParam_lValue(p_stValue);
		eTypeInterpret = E_ti_DsgVarRef;
  }

  if ( eOperatorId == eOperator_Affect )
  {
		if ( ucXYZflag )
		{

			fn_vGetFieldOrDsgVarForAffectOperator(hSuperObjPerso,eTypeInterpret,ucVarId,ucIndex,eFieldId,p_stValue);

			M_EvalNextParameter(&stParam1);

			fn_vSetVectorComponentForAffectOperator(ucXYZflag,&M_GetSetParam_stVertexValue(p_stValue),M_ReturnParam_xValue(&stParam1));

		}
		else
		{

			M_EvalNextParameter(p_stValue);

		}
  }
  else if ( eOperatorId == eOperator_AffectArray )
  {
		if ( ucNbParam > 0 )
		{
			do
			{

				M_EvalNextParameter(p_stValue);
				fn_vOperatorSetDsgVar(ucVarId,ucIndex,hSuperObjPerso,p_stValue);
				ucIndex ++;
				ucNbParam --;
			}
			while ( ucNbParam );
	 }
	 M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_CONTINUE);
	 return(p_stTree);
  }
  else
  {
		unsigned char ucIsVector=0;

		fn_vGetFieldOrDsgVarForAffectOperator(hSuperObjPerso,eTypeInterpret,ucVarId,ucIndex,eFieldId,&stParam2);

		if ( (eOperatorId == eOperator_MinusMinusAffect) || (eOperatorId == eOperator_PlusPlusAffect) )
		{
			if (!ucXYZflag)
			{
				M_Full_GetSetParam_Integer(&stParam1,1);
			}
			else
			{

				fn_vBuildVectorForAffectOperator(ucXYZflag,&stParam1,MTH_C_ONE);
			}
		}
		else
		{
			M_EvalNextParameter(&stParam1);

			if (ucXYZflag)
			{

				fn_vBuildVectorForAffectOperator(ucXYZflag,&stParam1,M_ReturnParam_xValue(&stParam1));
			}
		}

		ucIsVector = (unsigned char) M_IsVectorType(&stParam2);
		if ( ucIsVector )
		{
			ucIsVector=2;
			if (!M_IsVectorType(&stParam1))
			{
				if
				(
					(eOperatorId==eOperator_SetVectorX)
					||(eOperatorId==eOperator_SetVectorY)
					||(eOperatorId==eOperator_SetVectorZ)
					||(eOperatorId==eOperator_MulAffect)
					||(eOperatorId==eOperator_DivAffect)
					||(ucXYZflag)
				)
				{
					ucIsVector=1;
				}
				else
				{
					MTH3D_M_vNullVector(&M_GetSetParam_stVertexValue(&stParam1));
				}
			}
		}
		else
		{
			if (M_IsVectorType(&stParam1))
			{
				M_Full_GetSetParam_Float(&stParam1,MTH_C_ZERO);
			}
		}

		if ( ucIsVector )
		{
			MTH3D_tdstVector *p_stVector1=NULL,*p_stVector2;
			MTH_tdxReal xReal = MTH_C_ZERO;
			MTH3D_tdstVector *p_stVector=&M_GetSetParam_stVertexValue(p_stValue);
			M_GetSetParam_Type(p_stValue)=E_vt_Vector;

			p_stVector2=&M_GetSetParam_stVertexValue(&stParam2);
			if ( ucIsVector == 1 )
			{
				xReal=M_ReturnParam_xValue(&stParam1);
				MTH3D_M_vCopyVector(p_stVector,p_stVector2);
			}
			else
			{
				p_stVector1 = &M_GetSetParam_stVertexValue(&stParam1);
			}

			switch(eOperatorId)
			{
			case eOperator_SetVectorX :
				MTH3D_M_vSetXofVector(p_stVector,xReal);
				break;

			case eOperator_SetVectorY :
				MTH3D_M_vSetYofVector(p_stVector,xReal);
				break;

			case eOperator_SetVectorZ :
				MTH3D_M_vSetZofVector(p_stVector,xReal);
				break;

			case eOperator_MulAffect:
				if (!ucXYZflag)
				{
					MTH3D_M_vMulScalarVector(p_stVector, xReal, p_stVector2);
				}
				else
				{
					MTH3D_M_vCopyVector(p_stVector,p_stVector2);
					switch ( ucXYZflag )
					{
					case 1:
						xReal = MTH3D_M_xGetXofVector(p_stVector1);
						MTH3D_M_vSetXofVector(p_stVector,MTH_M_xMul(MTH3D_M_xGetXofVector(p_stVector2),xReal));
						break;

					case 2:
						xReal = MTH3D_M_xGetYofVector(p_stVector1);
						MTH3D_M_vSetYofVector(p_stVector,MTH_M_xMul(MTH3D_M_xGetYofVector(p_stVector2),xReal));
						break;

					case 3:
						xReal = MTH3D_M_xGetZofVector(p_stVector1);
					MTH3D_M_vSetZofVector(p_stVector,MTH_M_xMul(MTH3D_M_xGetZofVector(p_stVector2),xReal));
						break;
					}
				}
				break;

			case eOperator_DivAffect:
				if ( !ucXYZflag )
				{
				MTH3D_M_vDivScalarVector(p_stVector,p_stVector2,xReal);
				}
				else
				{
					MTH3D_M_vCopyVector(p_stVector,p_stVector2);
					switch ( ucXYZflag )
					{
					case 1:
						xReal = MTH3D_M_xGetXofVector(p_stVector1);
						MTH3D_M_vSetXofVector(p_stVector,MTH_M_xDiv(MTH3D_M_xGetXofVector(p_stVector2),xReal));
						break;

					case 2:
						xReal = MTH3D_M_xGetYofVector(p_stVector1);
						MTH3D_M_vSetYofVector(p_stVector,MTH_M_xDiv(MTH3D_M_xGetYofVector(p_stVector2),xReal));
						break;

					case 3:
						xReal = MTH3D_M_xGetZofVector(p_stVector1);
					MTH3D_M_vSetZofVector(p_stVector,MTH_M_xDiv(MTH3D_M_xGetZofVector(p_stVector2),xReal));
						break;
					}
				}
				break;

			case eOperator_PlusAffect:
			case eOperator_PlusPlusAffect:
			MTH3D_M_vAddVector(p_stVector,p_stVector2,p_stVector1);
				break;

			case eOperator_MinusAffect:
			case eOperator_MinusMinusAffect:
				MTH3D_M_vSubVector(p_stVector,p_stVector2,p_stVector1);
				break;

			default:
			MTH3D_M_vNullVector(p_stVector);
				break;
			}
		}
		else
		{

			unsigned char ucIsThereFloat = fn_ucAreThereFloatIfYesConvertThem(&stParam1,&stParam2);

			M_Full_GetSetParam_Integer(p_stValue,0);

			switch(eOperatorId)
			{
			case eOperator_PlusAffect:
			case eOperator_PlusPlusAffect:
				M_Operator_Arith(ucIsThereFloat,Add,&stParam2,&stParam1,p_stValue);
				break;

			case eOperator_MinusAffect:
			case eOperator_MinusMinusAffect:
				M_Operator_Arith(ucIsThereFloat,Sub,&stParam2,&stParam1,p_stValue);
				break;

			case eOperator_MulAffect:
				M_Operator_Arith(ucIsThereFloat,Mul,&stParam2,&stParam1,p_stValue);
				break;
			case eOperator_DivAffect:
				if
				(
					((ucIsThereFloat) && (MTH_M_bDifferentWithEpsilon(M_GetSetParam_xValue(&stParam1),MTH_C_ZERO,MTH_C_EpsilonPlus)))
					||
					((!ucIsThereFloat) && ( M_GetSetParam_lValue(&stParam1) != 0))
				)
				{
					M_Operator_Arith(ucIsThereFloat,Div,&stParam2,&stParam1,p_stValue);
				}
				break;

			default:
				break;
			}
		}
  }

	fn_vSetFieldOrDsgVarForAffectOperator(hSuperObjPerso,eTypeInterpret,ucVarId,ucIndex,eFieldId,p_stValue);

  M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_CONTINUE);
  return(p_stTree);
}

/* 0x00482420 */
void __cdecl fn_vOperatorSetDsgVar(unsigned char ucVarId, unsigned char ucIndex,
                                   HIE_tdxHandleToSuperObject hSuperObjPerso, tdstGetSetParam *p_stValue)
{
   if (fn_ucSetDsgVar(ucVarId, ucIndex, AI_M_stGetMindOfSuperObj(hSuperObjPerso), p_stValue)==C_INVALID_SET)
   {

   }
}

/* 0x00482450 */
void __cdecl fn_vGetFieldOrDsgVarForAffectOperator(HIE_tdxHandleToSuperObject hSuperObjPerso,tdeTypeInterpret eTypeInterpret,unsigned char ucVarId,unsigned char ucIndex,tdeFieldId eFieldId,tdstGetSetParam *p_stValue)
{
	if (eTypeInterpret==E_ti_DsgVarRef)
	{

        fn_vOperatorGetDsgVar(ucVarId,ucIndex,hSuperObjPerso,p_stValue);
	}
	else if (eTypeInterpret==E_ti_Field)
	{

		fn_vOperatorGetField(eFieldId,hSuperObjPerso,p_stValue);
	}
}

/* 0x004824A0 */
void __cdecl fn_vSetFieldOrDsgVarForAffectOperator(HIE_tdxHandleToSuperObject hSuperObjPerso,tdeTypeInterpret eTypeInterpret,unsigned char ucVarId,unsigned char ucIndex,tdeFieldId eFieldId,tdstGetSetParam *p_stValue)
{
  if (eTypeInterpret==E_ti_DsgVarRef)
  {

    fn_vOperatorSetDsgVar(ucVarId,ucIndex,hSuperObjPerso,p_stValue);
  }
  else if (eTypeInterpret==E_ti_Field)
  {

	fn_vOperatorSetField(eFieldId,hSuperObjPerso,p_stValue);
  }
}

void __cdecl fn_vOperatorSetField(enum tdeFieldId_ eFieldId,HIE_tdxHandleToSuperObject hSuperObjPerso,tdstGetSetParam *p_stValue)
{
   if (fn_ucSetFieldValue(eFieldId, hSuperObjPerso, p_stValue) == C_INVALID_SET)
   {
	  M_AIFatalError(E_uwAIFatalInvalidAccessToField);
   }
}

/* 0x00482520 */
void __cdecl fn_vSetVectorComponentForAffectOperator(unsigned char ucXYZflag, MTH3D_tdstVector *p_stVector,
                                                     MTH_tdxReal xReal)
{
	switch(ucXYZflag)
	{
	  case 1:
		MTH3D_M_vSetXofVector(p_stVector,xReal);
		break;
	  case 2:
		MTH3D_M_vSetYofVector(p_stVector,xReal);
		break;
	  case 3:
  	    MTH3D_M_vSetZofVector(p_stVector,xReal);
	    break;
	}
}

/* 0x00482560 */
void __cdecl fn_vBuildVectorForAffectOperator(unsigned char ucXYZflag, tdstGetSetParam *p_stParam,
                                              MTH_tdxReal xReal)
{
	MTH3D_tdstVector *p_stVector=&M_GetSetParam_stVertexValue(p_stParam);
	MTH3D_M_vNullVector(p_stVector);
	fn_vSetVectorComponentForAffectOperator(ucXYZflag,p_stVector,xReal);
	M_GetSetParam_Type(p_stParam)=E_vt_Vector;
}

/* 0x4B9C28 */
HIE_tdstSuperObject *g_hCurrentSuperObjPerso=NULL;

/* 0x00482590 */
void __cdecl fn_vSetUltraOperatorPerso(HIE_tdxHandleToSuperObject hCurrentSuperObjPerso, HIE_tdxHandleToSuperObject hNewCurrentSuperObjPerso)
{
  if (hCurrentSuperObjPerso==hNewCurrentSuperObjPerso)
  {
    g_hCurrentSuperObjPerso=NULL;
  }
  else
  {
    g_hCurrentSuperObjPerso=hNewCurrentSuperObjPerso;
  }
}

void __cdecl fn_vGetUltraOperatorPerso(
    unsigned char         bYouHaveRightToUseThisFunction,
    HIE_tdxHandleToSuperObject hCurrentSuperObjPerso,
    HIE_tdxHandleToSuperObject *hNewSuperObjPerso)
{
    if (g_hCurrentSuperObjPerso  )
    {
        if (bYouHaveRightToUseThisFunction)
        {
            *hNewSuperObjPerso = g_hCurrentSuperObjPerso;
            g_hCurrentSuperObjPerso = NULL;
        }

    }
    else
        *hNewSuperObjPerso = hCurrentSuperObjPerso;
}

/* 0x004825E0 */
tdstNodeInterpret *__cdecl fn_p_stUltraOperator(HIE_tdxHandleToSuperObject hCurrentSuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	HIE_tdxHandleToSuperObject hNewCurrentSuperObjPerso;

	p_stTree=fn_p_stOperatorGetPerso(hCurrentSuperObjPerso,p_stTree,&hNewCurrentSuperObjPerso);

	/* FIX(BUGS.md#21) */
	/* an operator on no perso does nothing: its argument is skipped and gives 0 */
	if (hNewCurrentSuperObjPerso == NULL)
	{
		M_Full_GetSetParam_Integer(p_stValue, 0);
		return fn_p_stSkipThisArgument(p_stTree);
	}
	fn_vSetUltraOperatorPerso(hCurrentSuperObjPerso,hNewCurrentSuperObjPerso);
	M_EvalOneParameter(hCurrentSuperObjPerso,p_stTree,p_stTree,p_stValue);
	return(p_stTree);
}

/* 0x00482620 */
tdstNodeInterpret *__cdecl fn_p_stModelCastOperator(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	HIE_tdxHandleToSuperObject hSuperObjPersoToCast;
	AI_tdstAIModel *p_stCastedModel;

	M_EvalNextParameter(p_stValue);
	p_stCastedModel=M_GetSetParam_p_stModel(p_stValue);

	p_stTree=fn_p_stOperatorGetPerso(p_SuperObjPerso,p_stTree,&hSuperObjPersoToCast);
	M_Full_GetSetParam_Perso(p_stValue,hSuperObjPersoToCast);
	return(p_stTree);
}
