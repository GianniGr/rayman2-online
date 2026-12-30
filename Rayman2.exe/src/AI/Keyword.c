#include <stdio.h>
#include "AI.h"
#include "AI/CFast.h"
#include "AI/ProtKey.h"
#include "ERM/CpaError.h"
#include "AI/AI_Erm.h"
#include "AI/AIMacros.h"
#include "GAM.h"
#include "AI/ActConst.h"
#include "AI/StrIntel.h"
#include "AI/EnumKey.h"
#include "AI/WP_Handl.h"
#include "FON/FonPub.h"

#include "GAM/Macros.h"

/* 0x00488FF0 */
tdstNodeInterpret *__cdecl fn_p_stNoActionKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Action(p_stValue, NULL);
  return(p_stTree);
}

/* 0x00489010 */
tdstNodeInterpret *__cdecl fn_p_stMeKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_GetSetParam_p_stEngineObjValue(p_stValue) = M_GetEngineObject(p_SuperObjPerso);
  M_GetSetParam_Type(p_stValue) = E_vt_Perso;
  return(p_stTree);
}

/* 0x00489050 */
tdstNodeInterpret *__cdecl fn_p_stMainActorKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_GetSetParam_p_stEngineObjValue(p_stValue) = M_GetEngineObject(g_stEngineStructure.g_hMainActor);
  M_GetSetParam_Type(p_stValue) = E_vt_Perso;
  return(p_stTree);
}

/* 0x00489090 */
tdstNodeInterpret *__cdecl fn_p_stNoSuperObjectKeyWord(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_SuperObject(p_stValue, NULL);
  return(p_stTree);
}

/* 0x004890B0 */
tdstNodeInterpret *__cdecl fn_p_stNobodyKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_GetSetParam_p_stEngineObjValue(p_stValue) = NULL;
  M_GetSetParam_Type(p_stValue) = E_vt_Perso;
  return(p_stTree);
}

/* 0x004890D0 */
tdstNodeInterpret *__cdecl fn_p_stNowhereKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_WayPoint(p_stValue,WP_C_hWayPointInvalid);
  return(p_stTree);
}

/* 0x004890F0 */
tdstNodeInterpret *__cdecl fn_p_stEmptyTextKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_hText(p_stValue, FON_C_xInvalidTextHandle);
  return(p_stTree);
}

/* 0x00489110 */
tdstNodeInterpret *__cdecl fn_p_stCapsNullKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Caps(p_stValue, 0);
  return(p_stTree);
}

/* 0x00489130 */
tdstNodeInterpret *__cdecl fn_p_stNoGraphKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  M_Full_GetSetParam_Graph(p_stValue, NULL);
  return(p_stTree);
}

/* 0x00489150 */
tdstNodeInterpret *__cdecl fn_p_stThenKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
  return fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTree, p_stValue);
}

tdstNodeInterpret *__cdecl fn_p_stSkipThenElseParameter(
    tdstNodeInterpret *p_stTree, tdstNodeInterpret *p_stTreeInit);

/* 0x00489170 */
tdstNodeInterpret *__cdecl fn_p_stElseKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	p_stTree--;
	return fn_p_stSkipThenElseParameter(p_stTree, p_stTree);
}

/* 0x00489190 */
tdstNodeInterpret *__cdecl fn_p_stSkipThenElseParameter(tdstNodeInterpret *p_stTree, tdstNodeInterpret *p_stTreeInit)
{
	if(M_NodeToSkip(p_stTreeInit))
	{
		return (p_stTreeInit+M_NodeToSkip(p_stTreeInit));
	}
	else
	{
		p_stTree = fn_p_stSwapNextParameter(p_stTree + 1);
		M_NodeToSkip(p_stTreeInit)=(unsigned short) (p_stTree-p_stTreeInit);
	}
	return p_stTree;
}

char gcSimulateRelease = 1;   /* 0x004A66BC */
/* 0x4B9C34 */
char gcSimulateNotU64 = 0;

/* 0x004891D0 */
tdstNodeInterpret *__cdecl fn_p_stIfDebug(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeKeyWordId_	eKeyId=M_eKeyWordIdInterpret(p_stTree-1);
	if((eKeyId == eKeyWord_IfDebug) && (gcSimulateRelease))
	{
		p_stTree = fn_p_stSkipThenElseParameter(p_stTree-1, p_stTree-1);
	}
	M_Full_GetSetParam_ActionReturn(p_stValue, C_ACTION_ENGINE_CONTINUE);
    return(p_stTree);
}

/* 0x00489210 */
tdstNodeInterpret *__cdecl fn_p_stIfNotU64(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	enum tdeKeyWordId_	eKeyId=M_eKeyWordIdInterpret(p_stTree-1);
	if((eKeyId == eKeyWord_IfNotU64) && (gcSimulateNotU64))
	{
		p_stTree = fn_p_stSkipThenElseParameter(p_stTree-1, p_stTree-1);
	}
	M_Full_GetSetParam_ActionReturn(p_stValue, C_ACTION_ENGINE_CONTINUE);
    return(p_stTree);
}

/* 0x00489250 */
tdstNodeInterpret *__cdecl fn_p_stIfKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	tdstNodeInterpret	*p_stTreeInit=p_stTree-1;
	char				cMax = 0;

	if(M_eKeyWordIdInterpret(p_stTreeInit) == eKeyWord_If)
	{
		M_EvalNextParameter(p_stValue);
	}
	else
	{
		switch(M_eKeyWordIdInterpret(p_stTreeInit))
		{
		case eKeyWord_If2:
			cMax = gcGlobAleat & 0x01;
			goto ComIf;
		case eKeyWord_If4:
			cMax = gcGlobAleat & 0x03;
			goto ComIf;
		case eKeyWord_If8:
			cMax = gcGlobAleat & 0x07;
			goto ComIf;
		case eKeyWord_If16:
			cMax = gcGlobAleat & 0x0F;
			goto ComIf;

ComIf:
			if(cMax)
			{
				M_GetSetParam_lValue(p_stValue) = 0;
				p_stTree = fn_p_stSkipThenElseParameter(p_stTreeInit, p_stTree);
			}
			else
			{
				M_EvalNextParameter(p_stValue);
			}
			break;

		case eKeyWord_IfNot:
			M_EvalNextParameter(p_stValue);
			M_GetSetParam_lValue(p_stValue) = M_GetSetParam_lValue(p_stValue) != 0 ? 0 : 1;
			break;

		default:
			break;

		}
	}

	if (M_GetSetParam_lValue(p_stValue) != 0)
	{
		p_stTree++;
	}
	else
	{
		if (!M_IsTheEndOfTree(p_stTree))
			p_stTree = fn_p_stSkipThenElseParameter(p_stTree, p_stTreeInit);

		if (M_DepthInterpret(p_stTree) == M_DepthInterpret(p_stTreeInit))
		{
			if (   (M_GetTypeInterpret(p_stTree) == E_ti_KeyWord)
				&& (M_eKeyWordIdInterpret(p_stTree) == eKeyWord_Else))
			{
				p_stTree++;
			}
		}
	}
	M_Full_GetSetParam_ActionReturn(p_stValue, C_ACTION_ENGINE_CONTINUE);
	return(p_stTree);
}

#include "GAM/ObjType.h"
#include "AI/AI_Struc.h"

tdstNodeInterpret *__cdecl fn_p_stEngineGotoKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstGetSetParam *p_stValue)
{
	char szForErrorString[200];
	tdstNodeInterpret *p_stTempTree;
	long lValue;

	M_EvalNextParameter(p_stValue);
	lValue = M_ReturnParam_lValue(p_stValue);

	M_Full_GetSetParam_ActionReturn(p_stValue, C_ACTION_ENGINE_CONTINUE);

	if (lValue == 0)
	{
		sprintf(szForErrorString,"parameter zero in %s", AI_M_szGetSuperObjectName(p_SuperObjPerso));
		M_AIWarningErrorAndNeverStopForDebug(E_uwAIWarningEngineGoto,C_ucErmOpenInfoWindow,szForErrorString);
	}
	else
		if (lValue < 0)
		{
			tdstNodeInterpret *p_stBeginTree = M_GetNodeInterpret(M_GetRuleN(g_p_stIntelligence, g_ucNRule));
			p_stTempTree = p_stTree+lValue;
			if (p_stTempTree < p_stBeginTree)
			{
				sprintf(szForErrorString,"out of interpret tree (negative) in %s", AI_M_szGetSuperObjectName(p_SuperObjPerso));
				M_AIWarningErrorAndNeverStopForDebug(E_uwAIWarningEngineGoto,C_ucErmOpenInfoWindow,szForErrorString);
			}
			else
				return p_stTempTree;
		}
		else

		{
			long i;
			p_stTempTree = p_stTree;
			for (i = 0; i < lValue; i++)
			{
				if (M_IsTheEndOfTree(p_stTempTree))
				{
					sprintf(szForErrorString,"out of interpret tree (positive) in %s", AI_M_szGetSuperObjectName(p_SuperObjPerso));
					M_AIWarningErrorAndNeverStopForDebug(E_uwAIWarningEngineGoto,C_ucErmOpenInfoWindow,szForErrorString);
					return p_stTree;
				}
				else
					p_stTempTree++;
			}
			return p_stTempTree;

		}
		return(p_stTree);
}
