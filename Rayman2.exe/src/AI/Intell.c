#define __DeclareGlobalVariableIntell_h__
#include "AI/Intell.h"
#undef __DeclareGlobalVariableIntell_h__

#include "AI.h"
#include "AI/ProtCond.h"
#include "AI/AI_Erm.h"
#include "GAM.h"
#include "AI/ActConst.h"
#include "AI/CFast.h"
#include "AI/ConvAct.h"
#include "AI/ProtAct.h"
#include "AI/StrIntel.h"
#include "AI/AI_Struc.h"
#include "AI/ActTable.h"
#if defined(RAYMAN2_DREAMCAST_LEVELS)
#include "GAM/Specif/DCScript.h"
#endif /* RAYMAN2_DREAMCAST_LEVELS */

unsigned char g_ucAIModuleId = 0xFF;

#include "AI/Action.h"

#include "AI/Getset.h"

#include "AI/DsgMem.h"

/* 0x4B9C18 */
unsigned char ucIsInSchedule = FALSE;

unsigned char g_ucIsInMacro = 0;
tdstNodeInterpret *g_p_stTreeMacro = NULL;

/* 0x00480220 */
tdstNodeInterpret *__cdecl fn_p_stEvalMacro(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	unsigned char ucActionReturn;
	tdstNodeInterpret *p_stTreeMacro, *p_stTreeSave;
	tdstMacro *p_stMacro = M_p_stMacroInterpret(p_stTree);
	unsigned char ucIndTabAction;

	p_stTreeSave=g_p_stTreeMacro;
	g_p_stTreeMacro=p_stTree;
	g_ucIsInMacro++;

	ucIndTabAction = fn_ucIsRuleInActionTable(g_p_stIntelligence, g_ucNRule);
	if (ucIndTabAction >= M_ActionTableNbEntries(g_p_stIntelligence))
	{

		M_GetNodeInterpret(M_GetMacroCurrentTree(p_stMacro)) = M_GetNodeInterpret(M_GetMacroInitTree(p_stMacro));
	}
	else
	{
		tdstNodeInterpret *p_stTreeTmp;
		p_stTreeTmp = fn_p_stGetTableAction(g_p_stIntelligence, ucIndTabAction);
		if (p_stTreeTmp != g_p_stTreeMacro)

			M_GetNodeInterpret(M_GetMacroCurrentTree(p_stMacro)) = M_GetNodeInterpret(M_GetMacroInitTree(p_stMacro));
	}

	p_stTreeMacro = M_GetNodeInterpret(M_GetMacroCurrentTree(p_stMacro));
	fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTreeMacro, p_stValue);

	ucActionReturn = (unsigned char) M_GetSetParam_ActionReturnValue(p_stValue);

	g_ucIsInMacro--;
	if (M_TestActionReturn(ucActionReturn,C_TREE_FINISHED))
	{

		M_GetNodeInterpret(M_GetMacroCurrentTree(p_stMacro)) = M_GetNodeInterpret(M_GetMacroInitTree(p_stMacro));
		M_Full_GetSetParam_ActionReturn(p_stValue, C_ACTION_ENGINE_CONTINUE);

		g_p_stTreeMacro=p_stTreeSave;
		return (++p_stTree);
	}
	else
		if (M_TestActionReturn(ucActionReturn,C_ACTION_CHANGE_COMPORT))
		{
			M_GetNodeInterpret(M_GetMacroCurrentTree(p_stMacro)) = M_GetNodeInterpret(M_GetMacroInitTree(p_stMacro));
			g_p_stTreeMacro=p_stTreeSave;
			return (++p_stTree);
		}
		else
		{
			ucIndTabAction = fn_ucIsRuleInActionTable(g_p_stIntelligence, g_ucNRule);
			if (ucIndTabAction < M_ActionTableNbEntries(g_p_stIntelligence))
			{
				tdstNodeInterpret *p_stTreeTmp;
				p_stTreeTmp = fn_p_stGetTableAction(g_p_stIntelligence, ucIndTabAction);
				if (M_GetTypeInterpret(p_stTreeTmp) != E_ti_MacroRef)
				{

					M_GetNodeInterpret(M_GetMacroCurrentTree(p_stMacro)) = p_stTreeTmp;

					fn_vUnuseCurrentActionTableEntry(g_p_stIntelligence);

					fn_vUseCurrentActionTableEntry(g_p_stIntelligence, g_ucNRule, g_p_stTreeMacro);

				}
				g_p_stTreeMacro=p_stTreeSave;
			}
		}
	return(p_stTree);
}

/* 0x00480390 */
tdstNodeInterpret *__cdecl fn_p_stEvalColor(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_ColorValue(p_stValue,M_ColorValueInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004803B0 */
tdstNodeInterpret *__cdecl fn_p_stEvalModelRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_p_stModel(p_stValue,M_p_stModelInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004803D0 */
tdstNodeInterpret *__cdecl fn_p_stEvalField(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{

  if (fn_ucGetFieldValue(M_eFieldIdInterpret(p_stTree), p_SuperObjPerso, p_stValue) == C_INVALID_GET)
  {
     M_AIFatalError(E_uwAIFatalNotValidField);
  }
  return(++p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stEvalDsgVarRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  unsigned char ucId=(unsigned char) M_ucVarIdInterpret(p_stTree);

  if (fn_ucGetDsgVar(ucId,0,AI_M_stGetMindOfSuperObj(p_SuperObjPerso),p_stValue) == C_INVALID_GET)
  {
  }

  return(++p_stTree);
}

/* 0x00480430 */
tdstNodeInterpret *__cdecl fn_p_stEvalConstant(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Integer(p_stValue,M_lValueInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480450 */
tdstNodeInterpret *__cdecl fn_p_stEvalButton(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Button(p_stValue,M_hInputHandleIdInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480470 */
tdstNodeInterpret *__cdecl fn_p_stEvalSuperObjectRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_GetSetParam_SuperObjectValue(p_stValue) = M_SuperObjectInterpret(p_stTree);
  M_GetSetParam_Type(p_stValue) = E_vt_SuperObject;
  return(++p_stTree);
}

/* 0x00480490 */
tdstNodeInterpret *__cdecl fn_p_stEvalObjectTableRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_GetSetParam_hObjectTable(p_stValue) = M_ObjectTableInterpret(p_stTree);
  M_GetSetParam_Type(p_stValue) = E_vt_ObjectTable;
  return(++p_stTree);
}

/* 0x004804B0 */
tdstNodeInterpret *__cdecl fn_p_stEvalPersoRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_GetSetParam_p_stEngineObjValue(p_stValue) = M_p_stPersoRefInterpret(p_stTree);
  M_GetSetParam_Type(p_stValue) = E_vt_Perso;
  return(++p_stTree);
}

/* 0x004804D0 */
tdstNodeInterpret *__cdecl fn_p_stEvalActionRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_GetSetParam_ActionValue(p_stValue) = M_ActionInterpret(p_stTree);
  M_GetSetParam_Type(p_stValue) = E_vt_Action;
  return(++p_stTree);
}

/* 0x004804F0 */
tdstNodeInterpret *__cdecl fn_p_stEvalReal(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Float(p_stValue,M_xValueInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480510 */
tdstNodeInterpret *__cdecl fn_p_stEvalVector(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  MTH_tdxReal xX,xY,xZ;

  p_stTree++;

  M_EvalNextParameter(p_stValue);
  xX=M_ReturnParam_xValue(p_stValue);

  M_EvalNextParameter(p_stValue);
  xY=M_ReturnParam_xValue(p_stValue);

  M_EvalNextParameter(p_stValue);
  xZ=M_ReturnParam_xValue(p_stValue);

  MTH3D_M_vSetVectorElements (&M_GetSetParam_stVertexValue(p_stValue), xX, xY, xZ);
  M_GetSetParam_Type(p_stValue)=E_vt_Vector;

  return(p_stTree);
}

/* 0x004805A0 */
tdstNodeInterpret *__cdecl fn_p_stEvalConstantVector(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_p_stVertex(p_stValue,M_p_stVectorInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004805D0 */
tdstNodeInterpret *__cdecl fn_p_stEvalWayPointRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_WayPoint(p_stValue,M_lWayPointInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004805F0 */
tdstNodeInterpret *__cdecl fn_p_stEvalModuleRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Module(p_stValue,M_lModuleInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480610 */
tdstNodeInterpret *__cdecl fn_p_stEvalDsgVarId(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_DsgVarId(p_stValue,M_lDsgVarIdInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480630 */
tdstNodeInterpret *__cdecl fn_p_stEvalMask(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Mask(p_stValue,M_xMaskInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480650 */
tdstNodeInterpret *__cdecl fn_p_stEvalString(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_String(p_stValue, M_szStringInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480670 */
tdstNodeInterpret *__cdecl fn_p_stEvalLipsSynchroRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_hLipsSynchro(p_stValue, M_hLipSynchroHandleIdInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480690 */
tdstNodeInterpret *__cdecl fn_p_stEvalSoundEventRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_SoundEvent(p_stValue, M_SoundEventInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004806B0 */
tdstNodeInterpret *__cdecl fn_p_stEvalFamilyRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_hFamily(p_stValue, M_hFamilyHandleIdInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004806D0 */
tdstNodeInterpret *__cdecl fn_p_stEvalEndOfTree(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam   *p_stValue)
{
  M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
  return(p_stTree);
}

#define M_DEFINE_TYPE_INTERPRET(a,bbbb,c,d) tdstNodeInterpret * bbbb(HIE_tdxHandleToSuperObject , tdstNodeInterpret *, tdstGetSetParam *);
#include "AI/DefType.h"
#undef M_DEFINE_TYPE_INTERPRET

#define AI_M_TY(f)  { (tdp_fn_p_stEvalTypePtr)(f) }

tdstTypeEntry a_stTypeTable[41] =
{
      AI_M_TY(fn_p_stEvalKeyWord), AI_M_TY(fn_p_stEvalCondition), AI_M_TY(fn_p_stEvalOperator), AI_M_TY(fn_p_stEvalFunction),
      AI_M_TY(fn_p_stEvalProcedure), AI_M_TY(fn_p_stEvalMetaAction), AI_M_TY(fn_p_stEvalBeginMacro), AI_M_TY(fn_p_stEvalBeginMacro),
      AI_M_TY(fn_p_stEvalEndOfTree), AI_M_TY(fn_p_stEvalField), AI_M_TY(fn_p_stEvalDsgVarRef), AI_M_TY(fn_p_stEvalDsgVarRef),
      AI_M_TY(fn_p_stEvalConstant), AI_M_TY(fn_p_stEvalReal), AI_M_TY(fn_p_stEvalButton), AI_M_TY(fn_p_stEvalConstantVector),
      AI_M_TY(fn_p_stEvalVector), AI_M_TY(fn_p_stEvalMask), AI_M_TY(fn_p_stEvalModuleRef), AI_M_TY(fn_p_stEvalDsgVarId),
      AI_M_TY(fn_p_stEvalString), AI_M_TY(fn_p_stEvalLipsSynchroRef), AI_M_TY(fn_p_stEvalFamilyRef), AI_M_TY(fn_p_stEvalPersoRef),
      AI_M_TY(fn_p_stEvalActionRef), AI_M_TY(fn_p_stEvalSuperObjectRef), AI_M_TY(fn_p_stEvalWayPointRef), AI_M_TY(fn_p_stEvalTextRef),
      AI_M_TY(fn_p_stEvalComportRef), AI_M_TY(fn_p_stEvalModuleRef), AI_M_TY(fn_p_stEvalSoundEventRef), AI_M_TY(fn_p_stEvalObjectTableRef),
      AI_M_TY(fn_p_stEvalGameMaterialRef), AI_M_TY(fn_p_stEvalParticleGenerator), AI_M_TY(fn_p_stEvalColor), AI_M_TY(fn_p_stEvalModelRef),
      AI_M_TY(fn_p_stEvalLight), AI_M_TY(fn_p_stEvalCaps), AI_M_TY(fn_p_stEvalGraph), AI_M_TY(fn_p_stEvalMacro),
      AI_M_TY(fn_p_stEvalNULL)
};

/* 0x004806F0 */
tdstNodeInterpret *__cdecl fn_p_stEvalBeginMacro(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam   *p_stValue)
{
  M_Full_GetSetParam_ActionReturn(p_stValue, C_ACTION_ENGINE_CONTINUE);

  return(++p_stTree);
}

/* 0x00480710 */
tdstNodeInterpret *__cdecl fn_p_stEvalComportRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_pComport(p_stValue, M_ComportInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480730 */
tdstNodeInterpret *__cdecl fn_p_stEvalTextRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_hText(p_stValue, M_TextInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480750 */
tdstNodeInterpret *__cdecl fn_p_stEvalParticleGenerator(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_hParticleGenerator(p_stValue, M_ParticleGeneratorInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480770 */
tdstNodeInterpret *__cdecl fn_p_stEvalGameMaterialRef(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_hGameMaterial(p_stValue, M_GameMaterialInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x00480790 */
tdstNodeInterpret *__cdecl fn_p_stEvalLight(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Light(p_stValue,M_p_stLightInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004807B0 */
tdstNodeInterpret *__cdecl fn_p_stEvalCaps(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Caps(p_stValue, M_ulCapsInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004807D0 */
tdstNodeInterpret *__cdecl fn_p_stEvalGraph(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Graph(p_stValue,M_p_stGraphInterpret(p_stTree));
  return(++p_stTree);
}

/* 0x004807F0 */
tdstNodeInterpret *__cdecl fn_p_stEvalNULL(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  return(++p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stEvalKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam   *p_stValue)
{

  enum tdeKeyWordId_ eKeyWordId=M_eKeyWordIdInterpret(p_stTree++);
  tdp_fn_p_stKeyWordFunctionPtr p_fn_p_stKeyWordFunctionPtr=fn_p_fn_pGetKeyWordFunctionPtr(eKeyWordId);

  return(p_fn_p_stKeyWordFunctionPtr(p_SuperObjPerso,p_stTree,p_stValue));

}

tdstNodeInterpret *__cdecl fn_p_stEvalCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam   *p_stValue)
{
  long lValue=(long) FALSE;
  enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree++);
   tdp_fn_p_stConditionFunctionPtr p_fn_p_stConditionFunctionPtr=fn_p_fn_pGetConditionFunctionPtr(eCondId);

  p_stTree = p_fn_p_stConditionFunctionPtr(p_SuperObjPerso,p_stTree,&lValue);

  M_Full_GetSetParam_Integer(p_stValue, ((lValue !=FALSE)?TRUE:FALSE) );

  return(p_stTree);
}

/* 0x00480880 */
tdstNodeInterpret *__cdecl fn_p_stEvalFunction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam   *p_stValue)
{

    tdeFuncId eFuncId = M_eFuncIdInterpret(p_stTree++);
    tdp_fn_p_stFunctionFunctionPtr p_fn_p_stFunctionFunctionPtr =
        fn_p_fn_pGetFunctionFunctionPtr(eFuncId);

    return p_fn_p_stFunctionFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);
}

/* 0x004808B0 */
tdstNodeInterpret *__cdecl fn_p_stEvalOperator(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam   *p_stValue)
{

  tdeOperatorId eOperatorId=M_eOperatorIdInterpret(p_stTree++);
  tdp_fn_p_stOperatorFunctionPtr p_fn_p_stOperatorFunctionPtr=fn_p_fn_pGetOperatorFunctionPtr(eOperatorId);

  return(p_fn_p_stOperatorFunctionPtr(p_SuperObjPerso,p_stTree,p_stValue));

}

/* 0x004808E0 */
tducActionReturn ucProcedureActionReturn=C_ACTION_ENGINE_CONTINUE;
void fn_vSetProcedureActionReturn(tducActionReturn ucActionReturn)
{
    ucProcedureActionReturn = ucActionReturn;
}
tducActionReturn fn_ucGetProcedureActionReturn(void)
{
  return(ucProcedureActionReturn);
}

/* 0x00480900 */
tdstNodeInterpret *__cdecl fn_p_stEvalProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam   *p_stValue)
{
	tdeProcedureId eProcedureId=M_eProcedureIdInterpret(p_stTree);
	tdp_fn_p_stProcedureFunctionPtr p_fn_p_stProcedureFunctionPtr;

   p_fn_p_stProcedureFunctionPtr=fn_p_fn_pGetProcedureFunctionPtr(eProcedureId);

   fn_vSetProcedureActionReturn(C_ACTION_ENGINE_CONTINUE);

   p_stTree=p_fn_p_stProcedureFunctionPtr(p_SuperObjPerso,++p_stTree);

   M_Full_GetSetParam_ActionReturn(p_stValue, fn_ucGetProcedureActionReturn() & ~C_ACTION_FINISHED);

   return(p_stTree);
}

/* 0x00480950 */
tdstNodeInterpret *__cdecl fn_p_stSwapNextParameter(tdstNodeInterpret *p_stTree)
{
    unsigned char ucDepth = M_DepthInterpret(p_stTree);

    p_stTree++;
    while ((M_DepthInterpret(p_stTree) >= ucDepth) && (!M_IsTheEndOfTree(p_stTree)))
        p_stTree++;
    return p_stTree;
}

/* 0x00480980 */
tdstNodeInterpret *fn_p_stSwapNextParameter2(tdstNodeInterpret *p_stTree)
{

	unsigned char ucDepth  = M_DepthInterpret(p_stTree-1);

	 while (    (M_DepthInterpret(p_stTree) > ucDepth)
			&& (!M_IsTheEndOfTree(p_stTree)))
	p_stTree++;
	return(p_stTree);
}

/* 0x004809B0 */
tdstNodeInterpret *__cdecl fn_p_stSkipThisArgument(tdstNodeInterpret *p_stTree)
{

	unsigned char ucDepth  = M_DepthInterpret(p_stTree);

	p_stTree ++;

  while ( (M_DepthInterpret(p_stTree) > ucDepth) && (!M_IsTheEndOfTree(p_stTree)))
	p_stTree++;

  return(p_stTree);
}

static tducActionReturn fn_ucComputeActionNextPerso(HIE_tdxHandleToSuperObject p_SuperObjPerso, enum tdeMetaActionId_ eMetaActionId);

/* 0x004809E0 */
tdstNodeInterpret *fn_p_stComputeActionStartPerso(HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                                     tdstNodeInterpret *p_stTree,
                                                     enum tdeMetaActionId_ eMetaActionId,
                                                     tdstGetSetParam *p_stValue)
{
    tdp_fn_p_stMetaActionInitFunctionPtr p_fn_ucMetaActionInitFunctionPtr = fn_p_fn_pGetMetaActionInitFunctionPtr(eMetaActionId);
    p_stTree = p_fn_ucMetaActionInitFunctionPtr(p_SuperObjPerso, p_stTree);

    M_Full_GetSetParam_ActionReturn(p_stValue, (long) fn_ucComputeActionNextPerso(p_SuperObjPerso, eMetaActionId));
    return p_stTree;
}

static tducActionReturn fn_ucComputeActionNextPerso(HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                                 enum tdeMetaActionId_ eMetaActionId)
{
    tdp_fn_ucMetaActionFunctionPtr p_fn_ucMetaActionFunctionPtr = fn_p_fn_pGetMetaActionFunctionPtr(eMetaActionId);
    return(p_fn_ucMetaActionFunctionPtr(p_SuperObjPerso));
}

/* 0x00480A50 */
tdstNodeInterpret *__cdecl fn_p_stEvalMetaAction(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
    tdstNodeInterpret *p_stTreeForActionTable = (g_ucIsInMacro != 0)?g_p_stTreeMacro:p_stTree;
    enum tdeMetaActionId_ eMetaActionId;

    if ((M_ActionTableCurrentEntry(g_p_stIntelligence)
        =
        fn_ucIsRuleAndNodeInActionTable(g_p_stIntelligence, g_ucNRule, p_stTreeForActionTable))<M_ActionTableNbEntries(g_p_stIntelligence))
    {
        eMetaActionId = M_eMetaActionIdInterpret(p_stTree);

     	if(M_NodeToSkip(p_stTree))
		{
		  p_stTree+=M_NodeToSkip(p_stTree);
		}
		else
		{
		  tdstNodeInterpret *p_stTreeInit=p_stTree;
		  p_stTree = fn_p_stSwapNextParameter2(p_stTree+1);
   		  M_NodeToSkip(p_stTreeInit)=(unsigned short) (p_stTree-p_stTreeInit);
		}

        M_Full_GetSetParam_ActionReturn(p_stValue, (long) fn_ucComputeActionNextPerso(p_SuperObjPerso, eMetaActionId) );
        bSomethingDone = TRUE;
        return p_stTree;
    }
    else
    {

        fn_vUnuseAllRulesWhichHaveGreaterNumRule(g_p_stIntelligence, g_ucNRule);

        if ((M_ActionTableCurrentEntry(g_p_stIntelligence)
            =fn_ucFindPlaceInActionTable(g_p_stIntelligence))<M_ActionTableNbEntries(g_p_stIntelligence))
        {

            fn_vUseCurrentActionTableEntry(g_p_stIntelligence, g_ucNRule, p_stTree);

            eMetaActionId = M_eMetaActionIdInterpret(p_stTree);
            p_stTree++;

            bSomethingDone = TRUE;
            return(fn_p_stComputeActionStartPerso(p_SuperObjPerso, p_stTree, eMetaActionId, p_stValue));
        }
        else
        {

            M_AIFatalError(E_uwAIActionTableTooSmall);
            M_Full_GetSetParam_ActionReturn(p_stValue, 0);
            return 0;
        }
    }
}

tdstNodeInterpret *__cdecl fn_p_stEvalTree(
    HIE_tdxHandleToSuperObject p_SuperObjPerso,
    tdstNodeInterpret *p_stTree,
    tdstGetSetParam   *p_stValue)
{
    return(a_stTypeTable[M_GetTypeInterpret(p_stTree)].p_fn_p_stEvalTypePtr(p_SuperObjPerso,p_stTree,p_stValue));
}

/* 0x480BB0 */
unsigned char __cdecl fn_ucIsThereAnotherCommand(tdstNodeInterpret *p_stTree, unsigned char ucDepth)
{
	return (M_DepthInterpret(p_stTree) == ucDepth);
}

unsigned char __cdecl fn_ucIntelligenceRulesEngine(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstIntelligence *p_stIntelligence);

unsigned char __cdecl fn_ucIntelligenceScheduleEngine(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstIntelligence *p_stIntelligence);

void          __cdecl fn_vComputeScheduleInterrupt(tdstIntelligence *p_stIntelligence);

unsigned char __cdecl fn_ucGetActionReturn(tdstGetSetParam *p_stValue, tdstNodeInterpret *p_stTree, unsigned char ucDepth);

tdstNodeInterpret *__cdecl fn_p_stIntelligenceEvalTreeEngine(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree,
    tdstGetSetParam *p_stValue)
{

	tducActionReturn ucActionReturn;
	unsigned char ucDepthInit;

ComputeActionReturn :

	ucDepthInit = M_DepthInterpret(p_stTree);
	M_EvalNextParameter(p_stValue);
	ucActionReturn = fn_ucGetActionReturn(p_stValue, p_stTree, ucDepthInit);

	if (   (M_TestActionReturn(ucActionReturn,C_TREE_FINISHED))
		|| (M_TestActionReturn(ucActionReturn,C_ACTION_CHANGE_COMPORT))
	   )
	{
		M_Full_GetSetParam_ActionReturn(p_stValue, ucActionReturn);
		return p_stTree;
	}

	if (M_TestActionReturn(ucActionReturn,C_ACTION_FINISHED))
	{

		fn_vUnuseCurrentActionTableEntry(g_p_stIntelligence);
	}

	if (M_TestActionReturn(ucActionReturn,C_ACTION_ENGINE_STOP))
	{
		fn_vUnuseAllRulesWhichHaveGreaterNumRule(g_p_stIntelligence,g_ucNRule);
	}
	else
	{

		if (M_IsTheEndOfTree(p_stTree))
		{
			ucActionReturn = C_TREE_FINISHED;
		}
		else
			if (!M_TestActionReturn(ucActionReturn,C_ACTION_ENGINE_STOP_RULE))
			{

				if (ucIsInSchedule)
					M_GetCurrentSchedule(g_p_stIntelligence) = p_stTree;
				goto ComputeActionReturn;
			}

	}

	M_Full_GetSetParam_ActionReturn(p_stValue, ucActionReturn);
	return p_stTree;
}

/* 0x480D10 */
unsigned char __cdecl fn_ucGetActionReturn(tdstGetSetParam *p_stValue,
                                           tdstNodeInterpret *p_stTree, unsigned char ucDepth)
{
    unsigned char ucActionReturn = (unsigned char)M_GetSetParam_ActionReturnValue(p_stValue);

    if (!M_TestActionReturn(g_ucNewActionReturn, C_ACTION_ENGINE_NOTDEFINED))
    {
        if (!g_ucUseDefaultActionReturn)
        {

            if (!(M_TestActionReturn(ucActionReturn, C_ACTION_FINISHED)
                  && fn_ucIsThereAnotherCommand(p_stTree, ucDepth)))
            {
                ucActionReturn &= (C_ACTION_CHANGE_COMPORT | C_TREE_FINISHED | C_ACTION_FINISHED);
                ucActionReturn |= g_ucNewActionReturn;
            }
            g_ucNewActionReturn = C_ACTION_ENGINE_NOTDEFINED;
            g_ucUseDefaultActionReturn = TRUE;
        }
        else
            g_ucUseDefaultActionReturn = FALSE;
    }
    return ucActionReturn;
}

ACP_tdxBool __cdecl fn_bIntelligenceEngine(HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                           tdstIntelligence *p_stIntelligence)
{
    ACP_tdxBool   ReturnValue = FALSE;
    unsigned char ucReturn;

    do
    {

        bSomethingDone = FALSE;
        ucReturn = fn_ucIntelligenceRulesEngine(p_SuperObjPerso, p_stIntelligence);
        if (!M_TestActionReturn(ucReturn, C_ACTION_CHANGE_COMPORT))
        {

            if (M_TestActionReturn(ucReturn, C_ACTION_ENGINE_STOP) || bSomethingDone)
                fn_vComputeScheduleInterrupt(p_stIntelligence);
            else

                ucReturn = fn_ucIntelligenceScheduleEngine(p_SuperObjPerso, p_stIntelligence);
        }
        ReturnValue |= bSomethingDone;
    }
    while (M_TestActionReturn(ucReturn, C_ACTION_CHANGE_COMPORT)
           && !M_TestActionReturn(ucReturn, C_ACTION_ENGINE_STOP));

    return ReturnValue;
}

/* 0x480E00 */
unsigned char __cdecl fn_ucIntelligenceRulesEngine(HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                                    tdstIntelligence *p_stIntelligence)
{
  char				cNRule;
	unsigned char		ucIndTabAction;
	tdstGetSetParam		stValue;
	unsigned char		ucReturn;
	tdstNodeInterpret	*p_stTree;
	char				cNIntelligenceRule;
	unsigned char		ucTableNbEntries;

	g_p_stIntelligence = p_stIntelligence;
	ucIsInSchedule = FALSE;

BeginComport :
	cNIntelligenceRule = (char) (M_GetNbRules(p_stIntelligence)-1);
	ucTableNbEntries = M_ActionTableNbEntries(p_stIntelligence);

	for (cNRule = 0; cNRule<= cNIntelligenceRule; cNRule++)
	{
		g_ucNRule = (unsigned char) (cNRule+1);

		ucIndTabAction = fn_ucIsRuleInActionTable(p_stIntelligence, g_ucNRule);
		if (ucIndTabAction < ucTableNbEntries)
			p_stTree = fn_p_stGetTableAction(p_stIntelligence, ucIndTabAction);
		else
			p_stTree = M_GetNodeInterpretN(M_GetRuleN(p_stIntelligence, cNRule), 0);

		p_stTree = fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTree, &stValue);
		ucReturn = (unsigned char) M_GetSetParam_ActionReturnValue(&stValue);

		if (M_TestActionReturn(ucReturn,C_ACTION_ENGINE_STOP))
		{
			return C_ACTION_ENGINE_STOP;
		}

		if (M_TestActionReturn(ucReturn,C_ACTION_CHANGE_COMPORT))
		{

			bSomethingDone = FALSE;
			goto BeginComport;
		}
		if (!M_TestActionReturn(ucReturn, C_TREE_FINISHED))
			return C_ACTION_ENGINE_CONTINUE;

	}
	return C_ACTION_ENGINE_CONTINUE;
}

/* 0x480ED0 */
unsigned char __cdecl fn_ucIntelligenceScheduleEngine(HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                                       tdstIntelligence *p_stIntelligence)
{

	tdstNodeInterpret *p_stTree;
	unsigned char ucIndTabAction;
	tdstGetSetParam stValue;
	unsigned char ucReturn;

	g_p_stIntelligence = p_stIntelligence;
	ucIsInSchedule = TRUE;

	p_stTree = M_GetCurrentSchedule(p_stIntelligence);

	if (p_stTree == NULL)

		return C_TREE_FINISHED;

	g_ucNRule = 0;

	ucIndTabAction = fn_ucIsRuleInActionTable(p_stIntelligence, g_ucNRule);
	if (ucIndTabAction < M_ActionTableNbEntries(p_stIntelligence))
	{
		p_stTree = fn_p_stGetTableAction(p_stIntelligence, ucIndTabAction);
	}

	if (M_IsTheEndOfTree(p_stTree))
	{
		p_stTree=M_GetTreeComportSchedule(M_GetCurrentComport(p_stIntelligence));
	}

	p_stTree = fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTree, &stValue);
	ucReturn = (unsigned char) M_GetSetParam_ActionReturnValue(&stValue);

	if (M_TestActionReturn(ucReturn,C_ACTION_CHANGE_COMPORT))
	{

	}

	if (   (!M_TestActionReturn(ucReturn,C_ACTION_CHANGE_COMPORT))
		&& (!M_TestActionReturn(ucReturn,C_ACTION_ENGINE_STOP_RULE))
		)
	{
		M_GetCurrentSchedule(p_stIntelligence) = p_stTree;
	}

	return ucReturn;
}

/* 0x480F70 */
void __cdecl fn_vComputeScheduleInterrupt(tdstIntelligence *p_stIntelligence)
{
    unsigned char ucIndTabAction = fn_ucIsRuleInActionTable(p_stIntelligence, 0);

    if (ucIndTabAction < M_ActionTableNbEntries(p_stIntelligence))
    {

        M_GetCurrentSchedule(p_stIntelligence) =
            fn_p_stGetTableAction(p_stIntelligence, ucIndTabAction);

        fn_vUnuseAllRulesFromSchedule(p_stIntelligence);
    }
}
