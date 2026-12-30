#include "AI.h"
#include "AI/DsgMem.h"
#include "AI/ProtCond.h"
#include "AI/StrIntel.h"
#include "AI/AI_Struc.h"
#include "AI/EnumType.h"
#include "GAM.h"
#include "GAM/Actions/CollSet.h"
#include "GAM/Actions/cineinfo.h"
#include "GAM/Caps.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "AI/List.h"
#include "GAM/GameEng.h"
#include "GAM/Always.h"
#include "GAM/STRUCTUR/State.h"
#include "MOR/MOR.h"
#include "IPT/IPT.h"
#include "GAM/Actions/MSMag.h"
#include "MEC/MECTools.h"

#include "AI/EnumCond.h"

#include "GAM/Macros.h"

#include "AI/AITools.h"

ACP_tdxBool __cdecl fn_bTestTypeOfGameMaterial(GMT_tdxHandleToGameMaterial hGameMat, GMT_tdxMask xTestMask);

#include "MEC/DNMSurSt.h"

#include "AI/GSParam.h"

#include "GAM/ZdxStuff.h"

/* 0x0042DE20 */
typedef unsigned short AI_GMT_tdxMask;

/* 0x00500380 */
ACP_tdxBool __cdecl fn_bIsTypeOfGMT(HIE_tdxHandleToSuperObject p_SuperObjPerso, GMT_tdxMask xTestMask);

#include "GAM/PlayAnim/PlayAnim.h"
#include "GAM/PlayAnim/PlayEvts.h"

#define AI_LME_INVALID  0xffff

#include "AI/AI_Erm.h"

#include "GAM/Actions/MSlight.h"

#include "GAM/Actions/SectInfo.h"

#include "SCT/SectExt.h"

#include "MEC.h"

#define AI_MTH_C_EpsilonPlus  1.0e-5f

#include "GAM/PlayAnim.h"

#define _WP_D_WAYPOINT_FRIEND_
#include "AI/WPWayPt.h"
#include "FON/FonPub.h"
#include "SPO/HieExt.h"
#undef _WP_D_WAYPOINT_FRIEND_

#include "GAM/Actions/3dData.h"

#include "SND/sound3D.h"

#include "MEC/dnmcame.h"

/* 0x004897B0 */
ACP_tdxBool __cdecl fn_bTestTypeOfGameMaterial(GMT_tdxHandleToGameMaterial hGameMat,
                                               GMT_tdxMask xTestMask)
{
    GMT_tdxHandleToCollideMaterial hCollMat;
    GMT_tdxMask                    xCollMask;

    if (!GMT_fn_b_ulIsValid(hGameMat))
        return FALSE;
    hCollMat = GMT_fn_hGetCollideMaterial(hGameMat);
    if (hCollMat == (GMT_tdxHandleToCollideMaterial)GMT_C_InvalidCollideMaterial)
        return FALSE;
    xCollMask = GMT_fn_hGetCollideMaterialIdentifier(hCollMat);
    return ((xCollMask & xTestMask) == xTestMask);
}

/* 0x00489800 */
ACP_tdxBool __cdecl fn_bIsTypeOfGMT(HIE_tdxHandleToSuperObject p_SuperObjPerso, GMT_tdxMask xTestMask)
{
	DNM_tdstReport *p_stDynamReport;

	if ((p_stDynamReport = fn_pstGetDNMReport(p_SuperObjPerso)) == NULL)
		return FALSE;
	return fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(DNM_M_p_stReportGetGround(p_stDynamReport)), xTestMask);
}

/* 0x00489830 */
tdstNodeInterpret *__cdecl fn_p_stComparisonCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
    tdstGetSetParam stParam1, stParam2;
    enum tdeCondId_    eCondId = M_eCondIdInterpret(p_stTree - 1);
    long               lIsFloat;
    MTH_tdxReal        xParam1, xParam2;

    M_EvalNextTwoParameter();

    lIsFloat = (long)M_GetSetParam_Type(&stParam1);
    if (lIsFloat == (long)M_GetSetParam_Type(&stParam2))
    {
        if (lIsFloat == E_vt_Float)
        {

            xParam1 = M_GetSetParam_xValue(&stParam1);
            xParam2 = M_GetSetParam_xValue(&stParam2);
        }
        else if (lIsFloat == E_vt_Vector)
        {
            switch (eCondId)
            {
            case eCond_Equal :
                *p_lValue = MTH3D_M_bEqualVector(&M_GetSetParam_stVectorValue(&stParam1) , &M_GetSetParam_stVectorValue(&stParam2));
                break;

            case eCond_Different :
                *p_lValue = !MTH3D_M_bEqualVector(&M_GetSetParam_stVectorValue(&stParam1) , &M_GetSetParam_stVectorValue(&stParam2));
                break;

            default:
                /* 0x00489830 */
                *p_lValue=(long) FALSE;
                break;
            }
            return(p_stTree);
        }
        else
        {

            switch (eCondId)
            {
            case eCond_Equal :
                *p_lValue = (M_GetSetParam_lValue(&stParam1) == M_GetSetParam_lValue(&stParam2));
                break;

            case eCond_Different :
                *p_lValue = (M_GetSetParam_lValue(&stParam1) != M_GetSetParam_lValue(&stParam2));
                break;

            case eCond_Lesser :
                *p_lValue = (M_GetSetParam_lValue(&stParam1) < M_GetSetParam_lValue(&stParam2));
                break;

            case eCond_Greater :
                *p_lValue = (M_GetSetParam_lValue(&stParam1) > M_GetSetParam_lValue(&stParam2));
                break;

            case eCond_LesserOrEqual :
                *p_lValue = (M_GetSetParam_lValue(&stParam1) <= M_GetSetParam_lValue(&stParam2));
                break;

            case eCond_GreaterOrEqual:
                *p_lValue = (M_GetSetParam_lValue(&stParam1) >= M_GetSetParam_lValue(&stParam2));
                break;

            default:
                *p_lValue=(long) FALSE;
                break;
            }
            return(p_stTree);
        }
    }
    else
    {

        if (lIsFloat == E_vt_Float)
        {
            xParam1 = M_ReturnParam_xValue(&stParam1);
            xParam2 = MTH_M_xLongToReal(M_GetSetParam_lValue(&stParam2));
        }
        else
        {
            xParam1 = MTH_M_xLongToReal(M_GetSetParam_lValue(&stParam1));
            xParam2 = M_ReturnParam_xValue(&stParam2);
        }
    }

    switch (eCondId)
    {
    case eCond_Equal :
        *p_lValue = MTH_M_bEqual(xParam1, xParam2);
        break;

    case eCond_Different :
        *p_lValue = MTH_M_bDifferent(xParam1, xParam2);
        break;

    case eCond_Lesser :
        *p_lValue = MTH_M_bLess(xParam1, xParam2);
        break;

    case eCond_Greater :
        *p_lValue = MTH_M_bGreater(xParam1, xParam2);
        break;

    case eCond_LesserOrEqual :
        *p_lValue = MTH_M_bLessEqual(xParam1, xParam2);
        break;

    case eCond_GreaterOrEqual:
        *p_lValue = MTH_M_bGreaterEqual(xParam1, xParam2);
        break;

    default:
        *p_lValue=(long) FALSE;
        break;
    }
    return(p_stTree);
}

/* 0x00489B40 */
tdstNodeInterpret *__cdecl fn_p_stBooleanCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stValue;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	M_EvalNextParameter(&stValue);
	*p_lValue=M_GetSetParam_lValue(&stValue);

	switch (eCondId)
	{
	case eCond_Et :
        if (*p_lValue==FALSE)
        {
			if(M_NodeToSkip(p_stTree))
			{
				p_stTree+=M_NodeToSkip(p_stTree);
			}
			else
			{
				tdstNodeInterpret *p_stTreeInit=p_stTree;
				p_stTree = fn_p_stSwapNextParameter(p_stTree);
				M_NodeToSkip(p_stTreeInit)=(unsigned short) (p_stTree-p_stTreeInit);
			}
        }
        else
        {

			M_EvalNextParameter(&stValue);
            *p_lValue= M_GetSetParam_lValue(&stValue);
        }
        return(p_stTree);
		break;

    case eCond_Ou :
        if (*p_lValue!=FALSE)
        {

			if(M_NodeToSkip(p_stTree))
			{
				p_stTree+=M_NodeToSkip(p_stTree);
			}
			else
			{
				tdstNodeInterpret *p_stTreeInit=p_stTree;
				p_stTree = fn_p_stSwapNextParameter(p_stTree);
				M_NodeToSkip(p_stTreeInit)=(unsigned short) (p_stTree-p_stTreeInit);
			}
        }
        else
        {

			M_EvalNextParameter(&stValue);
            *p_lValue= M_GetSetParam_lValue(&stValue);
        }
        return(p_stTree);
		break;

    case eCond_Not :
        *p_lValue = (long) ((*p_lValue==FALSE) ? TRUE : FALSE);
        return(p_stTree);
		break;

	case eCond_XOr:
		{
			long l1 = *p_lValue;
			M_EvalNextParameter(&stValue);
			*p_lValue = (l1 ^ *p_lValue) ? TRUE : FALSE;
			return(p_stTree);
		}
		break;

	default:
		break;

	}

	*p_lValue=(long) FALSE;
	return(p_stTree);
}

/* 0x00489C80 */
tdstNodeInterpret *__cdecl fn_p_stButtonCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stValue;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);
	IPT_tdxHandleToEntryElement IPT_xHandle;

	M_EvalNextParameter(&stValue);
	IPT_xHandle=(IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stValue);

	switch (eCondId)
	{

    case eCond_PressedBut:
        *p_lValue = (long) (IPT_fn_bIsValidated(IPT_xHandle));
        return(p_stTree);
		break;

    case eCond_JustPressedBut:
        *p_lValue = (long) (IPT_fn_bIsJustValidated(IPT_xHandle));
        return(p_stTree);
		break;

    case eCond_ReleasedBut:
        *p_lValue = (long) (IPT_fn_bIsInvalidated(IPT_xHandle));
        return(p_stTree);
		break;

    case eCond_JustReleasedBut:
        *p_lValue = (long) (IPT_fn_bIsJustInvalidated(IPT_xHandle));
        return(p_stTree);
		break;

	default:
		break;
	}

	*p_lValue=(long) FALSE;
	return(p_stTree);
}

/* 0x00489D60 */
tdstNodeInterpret *__cdecl fn_p_stZDDCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam;
	HIE_tdxHandleToSuperObject hCharacter1=NULL;
	HIE_tdxHandleToSuperObject hCharacter2=NULL;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	M_EvalNextParameter(&stParam);
	hCharacter1=M_GetSetParam_p_stSupObjValue(&stParam);

	M_EvalNextParameter(&stParam);

	switch (eCondId)
	{
	case eCond_CollidePersoZDDNoWithPerso:

	case eCond_CollideModuleZDDNoWithPerso:

		{
			unsigned char ucModuleOrCharacter=(eCondId==eCond_CollidePersoZDDNoWithPerso)?AI_ZDX_CHARACTER:AI_ZDX_MODULE;
			unsigned char ucChannelNumber=(unsigned char) M_GetSetParam_lModuleValue(&stParam);

			M_EvalNextParameter(&stParam);
			hCharacter2=M_GetSetParam_p_stSupObjValue(&stParam);

			if (hCharacter1)
				*p_lValue=(long) fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(hCharacter1,ucModuleOrCharacter,ucChannelNumber,hCharacter2);
			else
				*p_lValue=(long) FALSE;
		};
		return(p_stTree);
		break;

	case eCond_CollidePersoAllZDDWithPerso:

		{
			hCharacter2=M_GetSetParam_p_stSupObjValue(&stParam);
			if( hCharacter1 && hCharacter2)
				*p_lValue=(long) fn_bIsCharacterTWODetectedByCharacterOne(hCharacter1,hCharacter2);
			else
				*p_lValue=(long) FALSE;
        }
		return(p_stTree);
		break;

	case eCond_CollidePersoZDDWithAnyPerso:

	case eCond_CollideModuleZDDWithAnyPerso:
		{
			unsigned char ucChannelNumber=0;
			unsigned char ucModuleOrCharacter=(eCondId==eCond_CollidePersoZDDWithAnyPerso)?AI_ZDX_CHARACTER:AI_ZDX_MODULE;

			ucChannelNumber=(unsigned char) M_GetSetParam_lModuleValue(&stParam);

			if (hCharacter1)
				*p_lValue=(long) fn_ucAtLeastOnePersoInZdd(hCharacter1, ucModuleOrCharacter, ucChannelNumber);
			else
				*p_lValue=(long) FALSE;
		}
		return(p_stTree);
		break;

	default:
		break;

	}

	*p_lValue=(long) FALSE;
	return(p_stTree);
}

/* 0x00489EE0 */
tdstNodeInterpret *__cdecl fn_p_stZDECondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam;
	HIE_tdxHandleToSuperObject hCharacter1=NULL;
	HIE_tdxHandleToSuperObject hCharacter2=NULL;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	switch (eCondId)
	{
	case eCond_CollidePersoZDENoWithPersoZDENo:

	case eCond_CollideModuleZDENoWithPersoZDENo:

	case eCond_CollidePersoZDENoWithModuleZDENo:

	case eCond_CollideModuleZDENoWithModuleZDENo:

		{
			unsigned char ucChannelNumber1=0,ucChannelNumber2=0;
			unsigned char ucModuleOrCharacter1=0,ucModuleOrCharacter2=0;

			M_EvalNextParameter(&stParam);
			hCharacter1= M_GetSetParam_p_stSupObjValue(&stParam);

			M_EvalNextParameter(&stParam);
			ucChannelNumber1=(unsigned char) M_GetSetParam_lModuleValue(&stParam);

			M_EvalNextParameter(&stParam);
			hCharacter2=M_GetSetParam_p_stSupObjValue(&stParam);

			M_EvalNextParameter(&stParam);
			ucChannelNumber2=(unsigned char) M_GetSetParam_lModuleValue(&stParam);

			if (eCondId==eCond_CollidePersoZDENoWithPersoZDENo)
			{
				ucModuleOrCharacter1=AI_ZDX_CHARACTER;
				ucModuleOrCharacter2=AI_ZDX_CHARACTER;
			}
			else if (eCondId==eCond_CollideModuleZDENoWithPersoZDENo)
			{
				ucModuleOrCharacter1=AI_ZDX_MODULE;
				ucModuleOrCharacter2=AI_ZDX_CHARACTER;
			}
			else if (eCondId==eCond_CollidePersoZDENoWithModuleZDENo)
			{
				ucModuleOrCharacter1=AI_ZDX_CHARACTER;
				ucModuleOrCharacter2=AI_ZDX_MODULE;
			}
			else if (eCondId==eCond_CollideModuleZDENoWithModuleZDENo)
			{
				ucModuleOrCharacter1=AI_ZDX_MODULE;
				ucModuleOrCharacter2=AI_ZDX_MODULE;
			}
			if (hCharacter1 && hCharacter2)
				*p_lValue=(long) fn_bThisZdeFromOneVsThisZdeFromTwo(hCharacter1,ucModuleOrCharacter1,ucChannelNumber1,hCharacter2,ucModuleOrCharacter2,ucChannelNumber2);
			else
				*p_lValue=(long) FALSE;
		}
		return(p_stTree);
		break;

	case eCond_CollidePersoZDENoWithPersoTypeZDE:

	case eCond_CollideModuleZDENoWithPersoTypeZDE:

		{
			unsigned char ucChannelNumber;
			unsigned char ucModuleOrCharacter=0;
			GMT_tdxMask xMask;

			M_EvalNextParameter(&stParam);
			hCharacter1= M_GetSetParam_p_stSupObjValue(&stParam);

			M_EvalNextParameter(&stParam);
			ucChannelNumber=(unsigned char) M_GetSetParam_lModuleValue(&stParam);

			M_EvalNextParameter(&stParam);
			hCharacter2=M_GetSetParam_p_stSupObjValue(&stParam);

			M_EvalNextParameter(&stParam);
			xMask=(GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);

			if (eCondId==eCond_CollidePersoZDENoWithPersoTypeZDE)
			{
				ucModuleOrCharacter=AI_ZDX_CHARACTER;
			}
			else if (eCondId==eCond_CollideModuleZDENoWithPersoTypeZDE)
			{
				ucModuleOrCharacter=AI_ZDX_MODULE;
			}
			if (hCharacter1 && hCharacter2)
				*p_lValue=(long) fn_bThisZdeFromOneVsAllZdeFromTwo(hCharacter1,ucModuleOrCharacter,ucChannelNumber,hCharacter2,xMask);
			else
				*p_lValue=(long) FALSE;
		}
		return(p_stTree);
		break;

	case eCond_CollidePersoTypeZDEWithPersoTypeZDE:

	case eCond_CollidePersoTypeZDEWithPersoAllZDE:

	case eCond_CollidePersoAllZDEWithPersoAllZDE:

	case eCond_CollidePersoAllZDEWithPersoTypeZDE:

		{
			GMT_tdxMask xMask1;
			GMT_tdxMask xMask2;

			GMT_fn_vResetEntireMask(&xMask1);
			GMT_fn_vResetEntireMask(&xMask2);

			M_EvalNextParameter(&stParam);
			hCharacter1=M_GetSetParam_p_stSupObjValue(&stParam);

			M_EvalNextParameter(&stParam);
			if (eCondId==eCond_CollidePersoAllZDEWithPersoAllZDE)
			{
				hCharacter2=M_GetSetParam_p_stSupObjValue(&stParam);
			}
			else
			if (eCondId==eCond_CollidePersoAllZDEWithPersoTypeZDE)
			{
				hCharacter2=M_GetSetParam_p_stSupObjValue(&stParam);

				M_EvalNextParameter(&stParam);
				xMask2=(GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);
			}
			else
			if (eCondId==eCond_CollidePersoTypeZDEWithPersoAllZDE)
			{
				xMask1=(GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);

				M_EvalNextParameter(&stParam);
				hCharacter2=M_GetSetParam_p_stSupObjValue(&stParam);
			}
			else
			if (eCondId==eCond_CollidePersoTypeZDEWithPersoTypeZDE)
			{
				xMask1=(GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);

				M_EvalNextParameter(&stParam);
				hCharacter2=M_GetSetParam_p_stSupObjValue(&stParam);

				M_EvalNextParameter(&stParam);
				xMask2=(GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);
			}

			if (hCharacter1 && hCharacter2)
				*p_lValue=(long) fn_bThisTypeFromOneVsThisTypeFromTwo(hCharacter1,xMask1,hCharacter2,xMask2);
			else
				*p_lValue=(long) FALSE;
		}
		return(p_stTree);
		break;

	case eCond_CollidePersoZDENoWithTypeZDE:

	case eCond_CollideModuleZDENoWithTypeZDE:
		{
			unsigned char ucModuleOrCharacter=(eCondId==eCond_CollidePersoZDENoWithTypeZDE)?AI_ZDX_CHARACTER:AI_ZDX_MODULE;
			unsigned char ucChannelNumber=0;
			GMT_tdxMask xMask;

			M_EvalNextParameter(&stParam);
			hCharacter1= M_GetSetParam_p_stSupObjValue(&stParam);

			M_EvalNextParameter(&stParam);
			ucChannelNumber=(unsigned char) M_GetSetParam_lModuleValue(&stParam);

			M_EvalNextParameter(&stParam);
			xMask=(GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);

			if (hCharacter1)
				*p_lValue=(long) fn_ucAtLeastOnePersoInZde(hCharacter1, ucModuleOrCharacter, ucChannelNumber, xMask);
			else
				*p_lValue=(long) FALSE;
		}
		return(p_stTree);
		break;

	default:
		break;
	}
  *p_lValue=(long) FALSE;
  return(p_stTree);
}

/* 0x0048A330 */
tdstNodeInterpret *__cdecl fn_p_stReportOnSurfaceCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	DNM_tdstReport *p_stDynamReport;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

	if ((p_stDynamReport=fn_pstGetDNMReport(hNewSuperObjPerso))==NULL)
	{
		*p_lValue = (long)FALSE;
		return p_stTree;
	}
	else
	{
		unsigned long ulSurfState = DNM_M_ulReportGetSurfaceState(p_stDynamReport);
		switch (eCondId)
		{
		case eCond_CollideWithGround:
			*p_lValue = (long)((ulSurfState & C_WOT_ulGround) == C_WOT_ulGround);
			return p_stTree;
			break;

		case eCond_CollideWithWall:
			*p_lValue = (long)((ulSurfState & C_WOT_ulWall) == C_WOT_ulWall);
			return p_stTree;
			break;

		case eCond_CollideWithNothing:
			*p_lValue = (long)(ulSurfState == C_WOT_ulNoObstacle);
			return p_stTree;
			break;

		case eCond_CollideWithCeiling:
			*p_lValue = (long)((ulSurfState & C_WOT_ulCeiling) == C_WOT_ulCeiling);
			return p_stTree;
			break;

		case eCond_CollideWithPerso:
			*p_lValue = (long)((ulSurfState & C_WOT_ulMobile) == C_WOT_ulMobile);
			return p_stTree;
			break;

		case eCond_CollideWithWater:
			*p_lValue = (long)((ulSurfState & C_WOT_ulWater) == C_WOT_ulWater);
			return p_stTree;
			break;

		default:
			break;
		}
	}

	*p_lValue = (long)FALSE;
	return p_stTree;
}

/* 0x0048A430 */
tdstNodeInterpret *__cdecl fn_p_stReportThisPerso(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	DNM_tdstReport *p_stDynamReport;
	tdstGetSetParam stParam;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);
	DNM_tdstObstacle* p_stCharacterObstacle;
	HIE_tdxHandleToSuperObject hPersoSupObj;
	HIE_tdxHandleToSuperObject hSupObj;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	hPersoSupObj=M_GetSetParam_p_stSupObjValue(&stParam);

	if ((p_stDynamReport=fn_pstGetDNMReport(hNewSuperObjPerso))==NULL)
	{
		*p_lValue = (long)FALSE;
		return p_stTree;
	}

	if ( (DNM_M_ulReportGetSurfaceState(p_stDynamReport)&C_WOT_ulMobile) == C_WOT_ulMobile )
	{
		p_stCharacterObstacle = DNM_M_p_stReportGetCharacter(p_stDynamReport);

		hSupObj = DNM_M_p_stObstacleGetObject (p_stCharacterObstacle);
		if (HIE_fn_bIsSuperObjectValid(hSupObj))
		{
			*p_lValue = ( MEC_fn_hGetFatherActor (hSupObj) == hPersoSupObj );
			return p_stTree;
		}
	}

	*p_lValue = (long)FALSE;
	return p_stTree;
}

/* 0x0048A4F0 */
tdstNodeInterpret *__cdecl fn_p_stReportOnZDMSurfaceCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
    tdstGetSetParam   stParam;
    DNM_tdstReport      *p_stDynamReport;
    unsigned long        ulSurfState;
    GMT_tdxMask          xTestMask;
    enum tdeCondId_      eCondId = M_eCondIdInterpret(p_stTree - 1);

    HIE_tdxHandleToSuperObject hNewSuperObjPerso;
    fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId), p_SuperObjPerso, &hNewSuperObjPerso);

    if ((p_stDynamReport = fn_pstGetDNMReport(hNewSuperObjPerso)) == NULL)
    {
        *p_lValue = (long)FALSE;
        return p_stTree;
    }

    ulSurfState = DNM_M_ulReportGetSurfaceState(p_stDynamReport);

    M_EvalNextParameter(&stParam);
    xTestMask = (GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);

    switch (eCondId)
    {
    case eCond_ZDMCollideWithGround:
        if ((ulSurfState & C_WOT_ulGround) == C_WOT_ulGround)
            *p_lValue = (long)fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetMyMaterial(DNM_M_p_stReportGetGround(p_stDynamReport)), xTestMask);
        else
            *p_lValue = (long)FALSE;
        return p_stTree;
        break;

    case eCond_ZDMCollideWithWall:
        if ((ulSurfState & C_WOT_ulWall) == C_WOT_ulWall)
            *p_lValue = (long)fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetMyMaterial(DNM_M_p_stReportGetWall(p_stDynamReport)), xTestMask);
        else
            *p_lValue = (long)FALSE;
        return p_stTree;
        break;

    case eCond_ZDMCollideWithNothing:
        if (ulSurfState != C_WOT_ulNoObstacle)
        {
            if (   ((ulSurfState & C_WOT_ulGround) == C_WOT_ulGround)
                  )
                *p_lValue = (long)!fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetMyMaterial(DNM_M_p_stReportGetGround(p_stDynamReport)), xTestMask);
            else if (   ((ulSurfState & C_WOT_ulWall) == C_WOT_ulWall)   )
                *p_lValue = (long)!fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetMyMaterial(DNM_M_p_stReportGetWall(p_stDynamReport)), xTestMask);
      else if ((ulSurfState & C_WOT_ulCeiling) == C_WOT_ulCeiling)
                *p_lValue = (long)!fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetMyMaterial(DNM_M_p_stReportGetCeil(p_stDynamReport)), xTestMask);
            else
                *p_lValue = (long)TRUE;
        }
        else
            *p_lValue = (long)TRUE;
        return p_stTree;
        break;

    case eCond_ZDMCollideWithCeiling:
        if ((ulSurfState & C_WOT_ulCeiling) == C_WOT_ulCeiling)
            *p_lValue = (long)fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetMyMaterial(DNM_M_p_stReportGetCeil(p_stDynamReport)), xTestMask);
        else
            *p_lValue = (long)FALSE;
        return p_stTree;
        break;

    default:
        break;
    }
    *p_lValue = (long) FALSE;
    return p_stTree;
}

/* 0x0048A6F0 */
tdstNodeInterpret *__cdecl fn_p_stListCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam1, stParam2;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	switch(eCondId)
	{

    case eCond_IsPersoInList :
		M_EvalNextTwoParameter();
		*p_lValue = (long)fn_bFindPersoInList((tdstList *)M_GetSetParam_Dsg_List(&stParam1),M_GetSetParam_p_stSupObjValue(&stParam2));
		return(p_stTree);
		break;

    case eCond_IsModelInList :
		M_EvalNextTwoParameter();
		*p_lValue = (long)fn_bFindModelInList((tdstList *)M_GetSetParam_Dsg_List(&stParam1),M_GetSetParam_p_stModel(&stParam2));
		return(p_stTree);
		break;

    case eCond_IsFamilyInList :
		M_EvalNextTwoParameter();
		*p_lValue = (long)fn_bFindFamilyInList((tdstList *)M_GetSetParam_Dsg_List(&stParam1),M_GetSetParam_hFamily(&stParam2));
		return(p_stTree);
		break;

    case eCond_ListEmptyTest :
		M_EvalNextParameter(&stParam1);
		*p_lValue = (long)M_bListEmptyTest((tdstList *) M_GetSetParam_Dsg_List(&stParam1)) ;
		return(p_stTree);
		break;

    default:
		break;
	}
	*p_lValue = (long) FALSE;
	return(p_stTree);
}

/* 0x0048A840 */
tdstNodeInterpret *__cdecl fn_p_stTimeCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam;
	unsigned long ulSavedTime,ulDeltaTime,ulLimitDeltaTime;

	unsigned long ulCurrentTime = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;

	M_EvalNextParameter(&stParam);
	ulSavedTime = M_GetSetParam_ulTimeValue(&stParam);

	M_EvalNextParameter(&stParam);
	ulLimitDeltaTime = M_GetSetParam_ulTimeValue(&stParam);

	if (ulCurrentTime >= ulSavedTime)
	{
		ulDeltaTime = ulCurrentTime - ulSavedTime;
	}
	else
	{
		ulDeltaTime = (unsigned long)(-(long)(ulCurrentTime - ulSavedTime));
	}

	*p_lValue = (ulDeltaTime >= ulLimitDeltaTime);

	return(p_stTree);
}

/* 0x0048A8A0 */
tdstNodeInterpret *__cdecl fn_p_stValidityCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	M_EvalNextParameter(&stParam);

	switch(eCondId)
	{
  case eCond_IsValidText:
	*p_lValue = (long) ( M_GetSetParam_hText(&stParam) != FON_C_xInvalidTextHandle );
		return(p_stTree);
		break;

	case eCond_IsValidObject:
	{
	  MS_tdxHandleToStandardGame hStdGame;
	  tdstEngineObject *hObject = M_GetSetParam_p_stEngineObjValue(&stParam);
		  *p_lValue = (long) (	( hObject != NULL )
								&& ( (hStdGame = hObject->h_StandardGame) != NULL )
								&& !fn_bf1StandardGameGetIsDesactivateAtAll(hStdGame)
							 );
	}
		return(p_stTree);
		break;

	case eCond_IsValidWayPoint:
		*p_lValue=(long) ((M_GetSetParam_WayPointValue(&stParam))!=WP_C_hWayPointInvalid);
		return(p_stTree);
		break;

	case eCond_IsValidGMT:
		*p_lValue=(long) ((M_GetSetParam_hGameMaterial(&stParam))!=NULL);
		return(p_stTree);
		break;

	case eCond_IsValidAction:
		*p_lValue=(long) ((M_GetSetParam_ActionValue(&stParam))!=NULL);
		return(p_stTree);
		break;

	default:
		break;
	}
	*p_lValue=(long) FALSE;
	return(p_stTree);
}

/* 0x0048A950 */
tdstNodeInterpret *__cdecl fn_p_stMiscCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	switch ( eCondId )
	{
	case eCond_EngineReinitRequested :

		*p_lValue = (long) ( g_stEngineStructure . eEngineMode != EM_ModePlaying ) ;
		return p_stTree;
		break;

	case eCond_CmtIdentifierContainsMask:
		{
			GMT_tdxMask xTestedMask, xBits;

			M_EvalNextParameter(&stParam);
			xTestedMask = (GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);

			M_EvalNextParameter(&stParam);
			xBits = (GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);

			*p_lValue = (long) (( xTestedMask & xBits ) ? TRUE : FALSE);

		}
		return p_stTree;
		break;

	case eCond_HitByCollider:
		{
			MS_tdxHandleToCollSet hCollSet = M_GetMSHandle(p_SuperObjPerso,CollSet);
			if ( (*p_lValue = ((hCollSet && fn_ucCollSetGetColliderPriority(hCollSet)) ? TRUE : FALSE)) )

				fn_vCollSetSetColliderPriority(hCollSet, 0);
		}
		return p_stTree;
		break;

	case eCond_IsTypeOfGMTCollide:
		{
			GMT_tdxMask xTestMask;
			unsigned long ulSurfState;
			DNM_tdstReport *p_stDynamReport;

			M_EvalNextParameter(&stParam);

			if ((p_stDynamReport=fn_pstGetDNMReport(p_SuperObjPerso))==NULL)
			{
				*p_lValue = (long)FALSE;
				return p_stTree;
				break;
			}

			ulSurfState = DNM_M_ulReportGetSurfaceState(p_stDynamReport);
			if (ulSurfState != C_WOT_ulNoObstacle)
			{
				xTestMask = (GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);

				*p_lValue = fn_bIsTypeOfGMT(p_SuperObjPerso, xTestMask);
			}
			else
				*p_lValue = FALSE;
		}
		return(p_stTree);
		break;

	case eCond_IsInReflexComport:
	case eCond_IsInComport:
		{
			HIE_tdxHandleToSuperObject hTempPerso;
			tdstIntelligence *p_stIntelligence;

			M_EvalNextParameter(&stParam);
			hTempPerso=M_GetSetParam_p_stSupObjValue(&stParam);

			SAF_M_AssertWithMsg(hTempPerso, "l'acteur specifie est nul");

			M_EvalNextParameter(&stParam);
			p_stIntelligence = (eCondId == eCond_IsInComport) ? AI_M_p_stGetIntelligence(AI_M_stGetMindOfSuperObj(hTempPerso))
															  : AI_M_p_stGetReflex(AI_M_stGetMindOfSuperObj(hTempPerso));

			if (p_stIntelligence!=NULL)
				*p_lValue = (long) (M_GetCurrentComport(p_stIntelligence) == M_GetSetParam_pComport(&stParam) );
			else
				*p_lValue =(long) FALSE;
		}
		return(p_stTree);
		break;

	case eCond_ChangeActionEnable:
		M_EvalNextParameter(&stParam);
		*p_lValue = (unsigned long)PLA_fn_bTestNewState(p_SuperObjPerso, M_GetSetParam_ActionValue(&stParam));
		return(p_stTree);
		break;

	case eCond_IsThereMechEvent:
		{
			unsigned char ucVarId;
			unsigned short uwNbFrame;
			ucVarId = (unsigned char) M_ucVarIdInterpret(p_stTree);
			p_stTree++;
			uwNbFrame = fn_uwGetNbEngineFrameSinceLastMechEvent(p_SuperObjPerso);
			if (uwNbFrame != LME_INVALID)
			{
				M_Full_GetSetParam_Integer(&stParam, uwNbFrame);
				if (fn_ucSetDsgVar(ucVarId, 0,AI_M_stGetMindOfSuperObj(p_SuperObjPerso), &stParam) == C_INVALID_SET)
				{

					*p_lValue = (long) FALSE;
				}
				else
					*p_lValue = (long) TRUE;
			}
			else
				*p_lValue = (long) FALSE;
		}
		return(p_stTree);
		break;

	default:
		break;
  }

  *p_lValue=(long) FALSE;
  return(p_stTree);
}

unsigned char fn_bPerso1Point1IntersectPerso2Point2(
    HIE_tdxHandleToSuperObject hPerso1, MTH3D_tdstVector *p_stVertex1,
    HIE_tdxHandleToSuperObject hPerso2, MTH3D_tdstVector *p_stVertex2)
{
	MTH3D_tdstVector		stTempVector;
	HIE_tdxHandleToSuperObject hSector1,hSector2,hSector;
	int						i;
	SECT_tdxHandleOfElementLstGraphicInteraction	hList;

	hSector1=GAM_fn_hGetCurrentSector(hPerso1);
	if (hSector1==NULL) return FALSE;

	hSector2=GAM_fn_hGetCurrentSector(hPerso2);
	if (hSector2==NULL) return FALSE;

	MTH3D_M_vSubVector(&stTempVector, p_stVertex2, p_stVertex1);

	if(HIE_bDetectIntersectSegmentWithSuperObject(p_stVertex1 ,	&stTempVector, hSector1))
		return TRUE;

	if(hSector1 != hSector2)
	{
		if( HIE_bDetectIntersectSegmentWithSuperObject(p_stVertex1 , &stTempVector,	hSector2))
			return TRUE;
	}

	SECT_M_ForEachGraphicNodeInGraphicInteractionList(hSector1, hList, i)
	{
		hSector = SECT_GetSectorInGraphicList(hList);

		if( (hSector != hSector2) && HIE_bDetectIntersectSegmentWithSuperObject(p_stVertex1 ,
																				&stTempVector,hSector))
		{
			return TRUE;
		}
	}
	return FALSE;
}

/* 0x0048ACE0 */
tdstNodeInterpret *__cdecl fn_p_stSectorCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

    HIE_tdxHandleToSuperObject hNewSuperObjPerso;
    fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

    switch (eCondId)
    {
    case eCond_SeePerso:
        {
            HIE_tdxHandleToSuperObject pPerso1=hNewSuperObjPerso;
            HIE_tdxHandleToSuperObject pPerso2;
            MTH3D_tdstVector stVertex1,stVertex2;

            M_EvalNextParameter(&stParam);
            pPerso2=M_GetSetParam_p_stSupObjValue(&stParam);

            SAF_M_AssertWithMsg(pPerso2, "l'acteur specifie est nul");

			fn_vGetCenterOfBoundingVolume(pPerso1,&stVertex1);
			fn_vGetCenterOfBoundingVolume(pPerso2,&stVertex2);

			*p_lValue = (long) (!fn_bPerso1Point1IntersectPerso2Point2(pPerso1,&stVertex1,pPerso2,&stVertex2));
			return(p_stTree);
			break;
		}

	default:
		break;
	}
	*p_lValue = (long) FALSE;

	return p_stTree;
}

/* 0x0048AD90 */
tdstNodeInterpret *__cdecl fn_p_stLightCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);
	MS_tdxHandleToMSLight h_MSLight;
	long lValue=FALSE;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

	h_MSLight=M_GetEngineObject(hNewSuperObjPerso)->h_MSLight;
	if (h_MSLight!=NULL)
	{
		switch(eCondId)
		{
		case eCond_IsPersoLightOn:
			lValue=(long) fn_ucMSLightGetOnOff(h_MSLight);
			break;
		case eCond_IsPersoLightPulseOn:
			lValue=(long) fn_bMSLightGetPulse(h_MSLight);
			break;
		case eCond_IsPersoLightGyroPhareOn:
			lValue=(long) fn_bMSLightGetGiroPhare(h_MSLight);
			break;
		default:
			break;
		}
	}

	*p_lValue=lValue;
	return(p_stTree);
}

/* 0x0048AE10 */
tdstNodeInterpret *__cdecl fn_p_st_ActivationCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

	*p_lValue=(long) M_ObjectIsActivable(M_GetEngineObject(hNewSuperObjPerso));
	return (p_stTree);
}

/* 0x0048AE60 */
tdstNodeInterpret *__cdecl fn_p_st_HandledCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam		stParam;

	M_EvalNextParameter( &stParam );

	SAF_M_AssertWithMsg(M_GetSetParam_p_stEngineObjValue(&stParam), "l'acteur specifie est nul");
	SAF_M_AssertWithMsg(M_GetSetParam_p_stEngineObjValue(&stParam) != HIE_fn_hGetSuperObjectObject(p_SuperObjPerso), "cette condition ne doit pas etre appelee sur soi-meme");
	SAF_M_AssertWithMsg(M_GetSetParam_p_stEngineObjValue(&stParam)->h_StandardGame, "l'acteur specifie n'existe plus (always detruit ?)");

	*p_lValue = (long) M_ObjectIsAlreadyTreated(M_GetSetParam_p_stEngineObjValue(&stParam));
	return (p_stTree);
}

/* 0x0048AEA0 */
tdstNodeInterpret *__cdecl fn_p_st_UserEvent_IsSet(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *_p_lValue)
{

	tdstGetSetParam		stParam;
	unsigned char		ucEventIndex, ucVarId = 0;
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	switch ( eCondId )
	{
	default:
		return (p_stTree);
		break;

	case eCond_UserEvent_IsSet:
	case eCond_UserEvent_IsSet2:
		M_EvalNextParameter( &stParam );
		ucEventIndex = (unsigned char) M_GetSetParam_lValue( &stParam );
		if ( eCondId == eCond_UserEvent_IsSet2 )
		{
			ucVarId = (unsigned char) M_ucVarIdInterpret(p_stTree);
			p_stTree ++;
		}
	}

	if ( ucEventIndex <= (C_ucEvent_User7 - C_ucEvent_User0) )
	{
		MTH3D_tdstVector stPosition;
		*_p_lValue = fn_b3dDataGetUserEventFlag( M_GetMSHandle( p_SuperObjPerso, 3dData), ucEventIndex, &stPosition );

		if ( (*_p_lValue) && (eCondId == eCond_UserEvent_IsSet2) )
		{

			M_Full_GetSetParam_p_stVertex(&stParam, &stPosition);
			if ( fn_ucSetDsgVar(ucVarId, 0, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), &stParam) == C_INVALID_SET )
				*_p_lValue = FALSE;
		}
	}
	else
		*_p_lValue = FALSE;

	return(p_stTree);
}

/* 0x0048AF80 */
tdstNodeInterpret *__cdecl fn_p_stAlw_IsMine(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{

	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hNewSuperObjPerso;
	tdstEngineObject *hAlwaysObject;

	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCond_Alw_IsMine),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);

	hAlwaysObject = M_GetSetParam_p_stEngineObjValue(&stParam);

	*p_lValue = (hAlwaysObject && hAlwaysObject->h_StandardGame)
	? (long) fn_ucIsAlwaysGeneratedByMe( M_GetSetParam_p_stSupObjValue(&stParam), hNewSuperObjPerso)
	: 0;
	return(p_stTree);
}

/* 0x0048B000 */
tdstNodeInterpret *__cdecl fn_p_stZDMCollideWithObstacle(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
    tdstGetSetParam stParam;
    GMT_tdxMask xTestMask;
    unsigned long ulSurfState;
    DNM_tdstReport *p_stDynamReport;

    enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

    M_EvalNextParameter(&stParam);

    if ((p_stDynamReport=fn_pstGetDNMReport(p_SuperObjPerso))==NULL)
    {
        *p_lValue = (long)FALSE;
        return p_stTree;
    }

    ulSurfState = DNM_M_ulReportGetSurfaceState(p_stDynamReport);

    xTestMask = (GMT_tdxMask) M_GetSetParam_xMaskValue(&stParam);
    *p_lValue = FALSE;

    switch (eCondId)
    {
    case eCond_IsZDMCollideWithObstacle :
        if (ulSurfState!=C_WOT_ulNoObstacle)
            *p_lValue = (long)fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(DNM_M_p_stReportGetObstacle(p_stDynamReport)), xTestMask);
        break;

    case eCond_IsZDMCollideWithWall :
        if (ulSurfState & C_WOT_ulWall)
            *p_lValue = (long)fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(DNM_M_p_stReportGetWall(p_stDynamReport)), xTestMask);
        break;

    case eCond_IsZDMCollideWithGround :
        if (ulSurfState & (C_WOT_ulGround ))
            *p_lValue = (long)fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(DNM_M_p_stReportGetGround(p_stDynamReport)), xTestMask);
        break;

    case eCond_IsZDMCollideWithCeiling :
        if (ulSurfState & ( C_WOT_ulCeiling))
            *p_lValue = (long)fn_bTestTypeOfGameMaterial(DNM_M_hObstacleGetCollidedMaterial(DNM_M_p_stReportGetCeil(p_stDynamReport)), xTestMask);
        break;
    default:
        break;
    }
    return(p_stTree);
}

/* 0x0048B0C0 */
tdstNodeInterpret *__cdecl fn_p_stCustomBitsCond(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	enum tdeCondId_ eCondId = M_eCondIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);

	switch ( eCondId )
	{
	case eCond_IsCustomBitSet:
		{
			unsigned long ulMask = (1 << (M_GetSetParam_lValue(&stParam) - 1));
			*p_lValue = (fn_ulStandardGameGetCustomBits(M_GetMSHandle(hNewSuperObjPerso,StandardGame)) & ulMask) ? TRUE : FALSE;
		}
		break;

	case eCond_IsCurrentStateCustomBitSet:
		{
			unsigned long		ulMask;
			tdxHandleToState	h_State;

			ulMask  = (unsigned long)M_GetSetParam_CapsValue(&stParam);

			h_State = fn_h3dDataGetCurrentState(M_GetMSHandle(hNewSuperObjPerso,3dData));
			*p_lValue = ( (h_State && (fn_ucGetStateCustomBits(h_State) & ulMask)) ? TRUE : FALSE);
		}
		break;

	default:
		*p_lValue = FALSE;
		break;
	}

	return p_stTree;
}
tdstNodeInterpret *__cdecl fn_p_stCollisionWP(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hPerso;
	WP_tdhWayPoint				hWP;
	MTH3D_tdstVector			stPosWP;

	M_EvalNextParameter( &stParam );
	hPerso = (HIE_tdxHandleToSuperObject) M_GetSetParam_p_stSupObjValue( &stParam );

	M_EvalNextParameter( &stParam );
	hWP = M_GetSetParam_WayPointValue( &stParam );

	if ((hPerso==0) || (hWP==0))
	{
		*p_lValue=FALSE;
		return(p_stTree);
	}

	if (hWP->m_hSuperObject)
	{
		WP_fnv_WayPoint_ComputeLocation(hWP,&stPosWP);

		MTH3D_M_vSubVector(&stPosWP,&stPosWP,POS_fn_vGetTranslationVectorReadOnly(hPerso->hGlobalMatrix));
	}
	else

		MTH3D_M_vSubVector(&stPosWP,&hWP->m_stVertex, POS_fn_vGetTranslationVectorReadOnly(hPerso->hGlobalMatrix));

	if MTH_M_bGreaterZero(MTH_M_xSub(MTH3D_M_xSqrVector(&stPosWP),MTH_M_xSqr(hWP->m_xRadius)))
		*p_lValue=FALSE;
	else
		*p_lValue=TRUE;

	return(p_stTree);
}

/* 0x0048B2D0 */
tdstNodeInterpret *__cdecl fn_p_stNullVector(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
  tdstGetSetParam stParam;
			MTH3D_tdstVector *p_stVector;

			M_EvalNextParameter(&stParam);
			p_stVector=&M_GetSetParam_stVectorValue(&stParam);

			*p_lValue = ( MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetXofVector(p_stVector), AI_MTH_C_EpsilonPlus) && MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetYofVector(p_stVector), AI_MTH_C_EpsilonPlus) && MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetZofVector(p_stVector), AI_MTH_C_EpsilonPlus) )
			? TRUE
			: FALSE;
  return(p_stTree);
}

/* 0x0048B380 */
tdstNodeInterpret *__cdecl fn_p_stMechanicOption(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
    struct DNM_stDynamics* pstDynamic;
    MS_tdxHandleToDynam h_Dynam;

    BOOL bOption;
    HIE_tdxHandleToSuperObject hNewSuperObjPerso;
    enum tdeCondId_ eCondId = M_eCondIdInterpret(p_stTree-1);

    fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

    h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
    if (!h_Dynam) { *p_lValue = FALSE;
    return(p_stTree); }

    pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

    switch (eCondId)
    {
    case eCond_IsMechanicAnimation:               bOption = DNM_M_bDynamicsIsAnimation (pstDynamic); break;
    case eCond_IsMechanicCollide:                 bOption = DNM_M_bDynamicsIsCollide (pstDynamic); break;
    case eCond_IsMechanicGravity:                 bOption = DNM_M_bDynamicsIsGravity (pstDynamic); break;
    case eCond_IsMechanicTilt:                    bOption = DNM_M_bDynamicsIsTilt (pstDynamic); break;
    case eCond_IsMechanicGi:                      bOption = DNM_M_bDynamicsIsGi (pstDynamic); break;
    case eCond_IsMechanicClimb:                   bOption = DNM_M_bDynamicsIsClimb (pstDynamic); break;
    case eCond_IsMechanicOnGround:                bOption = DNM_M_bDynamicsIsOnGround (pstDynamic); break;
    case eCond_IsMechanicSpider:                  bOption = DNM_M_bDynamicsIsSpider (pstDynamic); break;
    case eCond_IsMechanicShoot:                   bOption = DNM_M_bDynamicsIsShoot (pstDynamic); break;
    case eCond_IsMechanicSwim:                    bOption = DNM_M_bDynamicsIsShoot (pstDynamic); break;
    case eCond_IsMechanicNeverFall:               bOption = DNM_M_bDynamicsIsNeverFall (pstDynamic); break;
    case eCond_IsMechanicCollisionControl:        bOption = DNM_M_bDynamicsIsCollisionControl (pstDynamic); break;
    case eCond_IsMechanicKeepSpeedZ:              bOption = DNM_M_bDynamicsIsKeepWallSpeedZ (pstDynamic); break;
    case eCond_IsMechanicSpeedLimit:              bOption = DNM_M_bDynamicsIsSpeedLimit (pstDynamic); break;
    case eCond_IsMechanicInertia:                 bOption = DNM_M_bDynamicsIsInertia (pstDynamic); break;
    case eCond_IsMechanicStream:                  bOption = DNM_M_bDynamicsIsStream (pstDynamic); break;
    case eCond_IsMechanicStickOnPlatform:         bOption = DNM_M_bDynamicsIsStickOnPlatform (pstDynamic); break;
    case eCond_IsMechanicPatformCrash:            bOption = DNM_M_bDynamicsIsPlatformCrash (pstDynamic); break;

    case eCond_CanFall:
        if ( (bOption = DNM_M_bDynamicsIsCanFall (pstDynamic)) != 0 )
        {
            tdstGetSetParam stParam;
            AI_tdstMind *p_stMind;
            unsigned char ucVectorId;

            M_vEvalNextVarId(p_stMind, ucVectorId);

			M_GetSetParam_stVertexValue(&stParam) = *DNM_M_pDynamicsGetFallTranslation(pstDynamic);
			M_GetSetParam_Type(&stParam) = E_vt_Vector;
            ucVectorId = fn_ucSetDsgVar(ucVectorId, 0, p_stMind, &stParam);
        SAF_M_AssertWithMsg(ucVectorId != C_INVALID_SET, "L'argument n'est pas de type vecteur!");
    }
    else
        p_stTree = fn_p_stSkipThisArgument(p_stTree);
    break;

case eCond_IsGiBlock:
case eCond_IsMechanicBlock:
    bOption=DNM_M_bDynamicsIsStop (pstDynamic);
    DNM_M_vDynamicsSetStop (pstDynamic,FALSE);
    break;

case eCond_IsMechanicScale:
    bOption = DNM_M_bDynamicsIsScale (pstDynamic);
    break;

case eCond_IsMechanicExec:
    bOption = DNM_M_bDynamicsIsExec (pstDynamic);
    DNM_M_vDynamicsSetExec (pstDynamic,FALSE);
    break;

case eCond_IsMechanicCrash:
    bOption = DNM_M_bDynamicsIsCrash (pstDynamic);
    break;

default:
    bOption = FALSE;
    break;
}

*p_lValue = bOption ? TRUE : FALSE;

return(p_stTree);
}

/* 0x0048B620 */
tdstNodeInterpret *__cdecl fn_p_stCheckAnimEnd(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
    enum tdeCondId_      eCondId = M_eCondIdInterpret(p_stTree - 1);
    HIE_tdstSuperObject *hNewSuperObjPerso;
    tdstGetSetParam   stParam;

    fn_vGetUltraOperatorPerso(
        fn_ucGetConditionUltraOperator(eCondId), p_SuperObjPerso, &hNewSuperObjPerso);

    switch (eCondId)
    {
    case eCond_IsInAction:

        M_EvalNextParameter(&stParam);
        *p_lValue = (long)PLA_fn_bTestCurrentAction(
                               hNewSuperObjPerso, (void *)M_GetSetParam_lValue(&stParam));
        return (p_stTree);
    case eCond_CheckActionEnd:
        *p_lValue=PLA_fn_bTestIfEndOfAction(hNewSuperObjPerso);
        return (p_stTree);
    case eCond_CheckAnimEnd:
        *p_lValue = (long)PLA_fn_bTestIfEndOfAnim(hNewSuperObjPerso);
        return p_stTree;
    default:

        M_AIFatalError(E_uwAIFatalNotValidCondition);
        return(p_stTree);
    }
}

/* 0x0048B6E0 */
tdstNodeInterpret *__cdecl fn_p_stHierarchySon(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam stParam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	HIE_tdxHandleToSuperObject hFather;
	HIE_tdxHandleToSuperObject hChild;
	int i;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	enum tdeCondId_ eCondId = M_eCondIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);
	*p_lValue = FALSE;

	M_EvalNextParameter( &stParam );
	hFather = (HIE_tdxHandleToSuperObject) M_GetSetParam_p_stSupObjValue( &stParam );

	SAF_M_AssertWithMsg(hFather, "l'acteur specifie est nul");

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
	if (h_Dynam)
	{
		pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);
		if (DNM_M_bDynamicsIsComplexSize(pstDynamic))
		{
			if (DNM_M_hDynamicsGetPlatformSO(pstDynamic)==hFather)  *p_lValue = TRUE;
			return p_stTree;
		}
	}

	HIE_M_ForEachChildOf (hFather,hChild,i)
	{
		if (hChild==hNewSuperObjPerso)
		{
			*p_lValue = TRUE;
			return p_stTree;
		}
	}

	return(p_stTree);
}

/* 0x0048B7A0 */
tdstNodeInterpret *__cdecl fn_p_stCheckCapabilities(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	enum tdeCondId_ eCondId = M_eCondIdInterpret(p_stTree-1);
  tdstGetSetParam stParam;

  unsigned long ubf32CapabilityToTest = 0;
  unsigned long  ubf32BitOfCapability = 0;
  unsigned char ucBitNumber;
  struct tdstEngineObject_ * hEngineObj;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

  *p_lValue = FALSE;

  switch(eCondId)
  {
	case eCond_HasTheCapability:
	case eCond_HasOneOfTheCapabilities:
	{
		  M_EvalNextParameter(&stParam);
			ubf32CapabilityToTest = M_GetSetParam_CapsValue(&stParam);

		  M_EvalNextParameter(&stParam);
			ubf32BitOfCapability = M_GetSetParam_CapsValue(&stParam);
	  break;
	}
	case eCond_HasTheCapabilityNumber:
	{
		  M_EvalNextParameter(&stParam);
			ubf32CapabilityToTest = M_GetSetParam_CapsValue(&stParam);

		  M_EvalNextParameter(&stParam);
	  ucBitNumber = (unsigned char) M_GetSetParam_lValue(&stParam);

	  if (ucBitNumber >= 32)
	  {
		return(p_stTree);
		break;
	  }
	  ubf32BitOfCapability = 1<<ucBitNumber;
	  break;
	}
	case eCond_PersoHasTheCapability:
	case eCond_PersoHasOneOfTheCapabilities:
	{

	  hEngineObj = M_GetEngineObject(hNewSuperObjPerso);
	  ubf32CapabilityToTest = fn_ulGetCapabilities(hEngineObj);

		  M_EvalNextParameter(&stParam);
			ubf32BitOfCapability = M_GetSetParam_CapsValue(&stParam);
	  break;
	}
	case eCond_PersoHasTheCapabilityNumber:
	{

	  hEngineObj = M_GetEngineObject(hNewSuperObjPerso);
	  ubf32CapabilityToTest = fn_ulGetCapabilities(hEngineObj);

		  M_EvalNextParameter(&stParam);
	  ucBitNumber = (unsigned char) M_GetSetParam_lValue(&stParam);

	  if (ucBitNumber >= 32)
	  {
		return(p_stTree);
		break;
	  }
	  ubf32BitOfCapability = 1<<ucBitNumber;
	  break;
	}
	default:
	  break;
  }

  if ( (eCondId == eCond_HasOneOfTheCapabilities) || (eCondId == eCond_PersoHasOneOfTheCapabilities) )
	*p_lValue = ((ubf32CapabilityToTest & ubf32BitOfCapability) != 0);
  else
	*p_lValue = ((ubf32CapabilityToTest & ubf32BitOfCapability) == ubf32BitOfCapability);

	return(p_stTree);
}

/* 0x0048B920 */
tdstNodeInterpret *__cdecl fn_p_stIsPersoActive(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{

	  tdstGetSetParam stParam;
		M_EvalNextParameter(&stParam);

		if ( M_GetSetParam_p_stEngineObjValue(&stParam)->h_StandardGame )
		{
			p_SuperObjPerso	= M_GetSetParam_p_stSupObjValue(&stParam);
			SAF_M_AssertWithMsg(p_SuperObjPerso, "l'acteur specifie est nul");
			*p_lValue = GAM_fn_bIsCharacterActive(p_SuperObjPerso);
		}
		else
			*p_lValue = 0;
		return (p_stTree);

}

/* 0x0048B980 */
tdstNodeInterpret *__cdecl fn_p_stIsCollisionFlag(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
    HIE_tdxHandleToSuperObject	hNewSuperObjPerso;
    enum tdeCondId_				eCondId = M_eCondIdInterpret(p_stTree-1);
    MS_tdxHandleToCollSet hCollSet;

    fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

    hCollSet = M_GetMSHandle(hNewSuperObjPerso,CollSet);
    switch( eCondId )
    {
    case eCond_NEstPasEnCollisionAvecMap:
        *p_lValue = fn_bCollSetGetCharacterNoCollisionWithMap( hCollSet );
        break;

    case eCond_NEstPasEnCollisionAvecProjectile:
        *p_lValue = fn_bCollSetGetCharacterNoCollisionWithProjectile( hCollSet );
        break;

    case eCond_NEstPasEnCollisionAvecSecondCharact:
        *p_lValue = fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter( hCollSet );
        break;

    case eCond_NEstPasEnCollisionAvecMainCharact:
        *p_lValue = fn_bCollSetGetCharacterNoCollisionWithMainCharacter( hCollSet );
        break;

    case eCond_NEstPasEnCollisionAvecAutresSecteurs:
        *p_lValue = fn_bCollSetGetCharacterNoCollisionWithOtherSectors( hCollSet );
        break;

    default:
        break;
    }

    return(p_stTree);
}

/* 0x0048BA50 */
tdstNodeInterpret *__cdecl fn_p_stIsOf(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	tdstGetSetParam stParam;

	fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	switch( eCondId )
	{
	case  eCond_IsInFamily:
	{
		*p_lValue=(fn_h3dDataGetFamily(M_GetMSHandle(hNewSuperObjPerso,3dData)) == M_GetSetParam_hFamily(&stParam));
		return (p_stTree);
		break;
	}
	case  eCond_IsInModel:
	{
		MS_tdxHandleToBrain hBrain = M_GetMSHandle(hNewSuperObjPerso,Brain);
		*p_lValue=(
					hBrain
					&&	(AI_M_p_stGetAIModel(M_pstGetMindOfBrain(hBrain)) == M_GetSetParam_p_stModel(&stParam))
				  );

		return (p_stTree);
		break;
	}

	default:
		break;
	}

	M_AIFatalError(E_uwAIFatalNotValidCondition);
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stAJoypadIsConnected(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	*p_lValue= IPT_fn_bAJoypadConnected();
	return(p_stTree);
}

/* 0x0048BB30 */
tdstNodeInterpret *__cdecl fn_p_stAKeyJustPressed(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	/* 0x0048BB30 */
	*p_lValue= IPT_fn_bAKeyJustPressed();
	return(p_stTree);
}

/* 0x0048BB50 */
tdstNodeInterpret *__cdecl fn_p_stAButtonPadJustPressed(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	*p_lValue= IPT_fn_bAButtonPadJustPressed();
	return(p_stTree);
}

/* 0x0048BB70 */
tdstNodeInterpret *__cdecl fn_p_stDemoCondition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	*p_lValue=g_stEngineStructure.xDemoMode;
	return(p_stTree);
}

/* 0x0048BB90 */
tdstNodeInterpret *__cdecl fn_p_stIsInStereoMode(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	*p_lValue = SND_fn_bGetStereoSound();
	return(p_stTree);
}

/* 0x0048BBA0 */
tdstNodeInterpret *__cdecl fn_p_stIsMusicPlaying(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	*p_lValue = SND_fn_bIsMusicPlayingSound();
	return(p_stTree);
}

/* 0x0048BBB0 */
tdstNodeInterpret *__cdecl fn_p_stIsIsShapnessMax(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	*p_lValue = 1;
	return(p_stTree);
}

#include "AI/ActParam.h"
#include "AI/CAM_Tool.h"
#include "MEC/DNMMth.h"
