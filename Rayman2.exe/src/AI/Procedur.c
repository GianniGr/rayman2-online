#include "COL/COL.h"
#include <string.h>
#include "MMG/Specif/PC_SNAReloc.h"
#include "AI.h"
#include "AI/Specif/PC_Procedur.h"
#include "AI/Action.h"
#include "AI/ProtProc.h"
#include "AI/AI_Struc.h"
#include "AI/DsgMem.h"
#include "GAM.h"
#include "GAM/ZdxStuff.h"
#include "GAM/Actions/StdGame.h"
#include "acp_opfi.h"
#include "GLI/Specif/PC_Globals.h"

#include "AI/ProtVar.h"

#include "GAM/GameEng.h"
#include "AI/StrIntel.h"
#include "AI/EnumType.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GAM/Actions/CollSet.h"
#include "ERM/CpaError.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "AI/DataRay2.h"
#include "AI/Procedur.h"
#include "AI/GSParam.h"
#include "GAM/PlayAnim.h"
#include "GAM/Actions/cineinfo.h"
#include "GAM/ToolCam.h"
#include "AI/CAM_Tool.h"
#include "GAM/TYPECAM.H"
#include "SPO.h"
#include "GAM/Actions/MSMag.h"
#include "GAM/Actions/MSWay.h"
#include "GAM/Actions/MSPrtSrc.h"
#include "GAM/effect.h"
#include "GAM/Actions/MSSound.h"
#include "SND/sndtype.h"
#include "SND/sndreal.h"
#include "GAM/HitPts.h"
#include "GAM/Caps.h"
#include "GLI/Camera.h"
#include "GLI/light.h"
#include "GAM/Micros.h"
#include "MEC/MECPfm.h"
#include "AI/WPgraphe.h"
#include "GAM/Actions/MSlight.h"
#include "GEO/GeoObj.h"
#include "MEC/DNMSurSt.h"
#include "MEC/MECTools.h"
#include "GMT/GmtFunct.h"
#include "SCT/Sector.h"
#include "SCT/SectExt.h"
#include "MTH/MTH_flt.h"
#include "GAM/GAM_langonce.h"

#include "AI/ActTable.h"
#include "AI/Intell.h"

#include "MEC/MecBase.h"

#include "GAM/Clock.h"

#include "IPT/IPT_Main.h"

#include "IPT/IPT_Def.h"
#include "GAM/STRUCTUR/State.h"
#include "GAM/PlayAnim/Anim.h"

tdstNodeInterpret *__cdecl fn_p_stSetHitPoints( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject);
tdstNodeInterpret *__cdecl fn_p_stAddHitPoints( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject);
tdstNodeInterpret *__cdecl fn_p_stSubHitPoints( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject);
tdstNodeInterpret *__cdecl fn_p_stSetHitPointsMax( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject);
tdstNodeInterpret *__cdecl fn_p_stAddHitPointsMax( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject);
tdstNodeInterpret *__cdecl fn_p_stSubHitPointsMax( HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject);

#include "cpa_std.h"
#include "GAM/GAM_system.h"

#include "AI/List.h"
#include "HIE/HieSpObj.h"
#include "SPO/HieDef.h"
#include "GAM/Actions/3dData.h"

#include "AI/AITools.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH2D.h"
#include "GEO.h"
#include "POS.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtSyst.h"
#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"

#define TEXT_MAX_PARAMETERS 10
int		TEXT_gai_IntParameters[TEXT_MAX_PARAMETERS];
float	TEXT_gaf_FloatParameters[TEXT_MAX_PARAMETERS];

long AI_PAD_lCurXValue;

long AI_PAD_lCurYValue;

#include "AI/CFast.h"
#define AI_M_ucGetProcedureUltra(eProcedureId)   (a_stProcedureTable[eProcedureId].bUltraProcedureFlag)

#define AI_MAGNET_ON           1
#define AI_MAGNET_GROWING      2
#define AI_MAGNET_RECOVERING   3

#include "MGT/MGTProto.h"
#include "AI/AI_Erm.h"
#include "AI/AIMacros.h"

extern HIE_tdstSuperObject *g_hCurrentSuperObjPerso;

extern unsigned long g_ulOverRideRayTraceSpoMask;

#include "GLI/watrplan.h"

#include "GAM/PlayAnim/PlayAnim.h"
#include "MEC.h"

#define GlobalLoopMax	50
tdstNodeInterpret *GlobalLoopInit[GlobalLoopMax];
long                  GlobalLoopCpt[GlobalLoopMax];
tdstNodeInterpret *GlobalLoopTree[GlobalLoopMax];

#include "GAM/Objinit.h"

#include "GAM/ia_dnm.h"

#include "GAM/ObjsTbls.h"

#include "GAM/ChanList.h"

#define AI_C_EM_ModeStoppingProgram  2

/* 0x00472450 */
extern void fn_vAskToDisplayVignette(char *szName);

#include "AI/ActConst.h"
#define AI_C_VALID_GET  1

#include "GLI/Material.h"

#include "AGO/AGO_pub.h"

#include "GAM/GamOpt.h"

#include "SND/sound3D.h"

#include "GAM/Basic.h"

#include "GAM/Actions/SectInfo.h"
#include "GLD/GLD_Pub.h"

#include "GEO/Element.h"

#include "AI/CAM_Base.h"

#include "RAY/Specif/PC_Light.h"
#include "SPO/HieExt.h"

#include "GAM/TextFrmt.h"

#include "MOR/MOR.h"

#include "GLI/Specif/PC_DisplayMode.h"
#include "GLI/Specif/InitRast.h"

#include "GAM/STRUCTUR/Engmode.h"

#include "MEC/dnmdynam.h"

#include "SND/sndldbin.h"
#include "SND/Specif/PC_Sndldbin.h"

/* 0x0046FE00 */
IPT_tdxHandleToEntryElement g_xJoystickAxeX=0;
IPT_tdxHandleToEntryElement g_xJoystickAxeY=0;

signed char g_cJoystickXcenter = 0;
signed char g_cJoystickYcenter = 0;

#define C_Pad_DefaultXMinCalibration -50
#define C_Pad_DefaultXMaxCalibration 50
#define C_Pad_DefaultYMinCalibration -50
#define C_Pad_DefaultYMaxCalibration 50
signed char g_cJoystickXmin = C_Pad_DefaultXMinCalibration;   /* 0x4A40A4 */
signed char g_cJoystickXmax = C_Pad_DefaultXMaxCalibration;   /* 0x4A40A8 */
signed char g_cJoystickYmin = C_Pad_DefaultYMinCalibration;   /* 0x4A40AC */
signed char g_cJoystickYmax = C_Pad_DefaultYMaxCalibration;   /* 0x4A40B0 */

struct stPadOutput_ g_stPadOutput = { { MTH_C_ZERO, MTH_C_ZERO, MTH_C_ZERO }, 0, 0, MTH_C_ZERO, MTH_C_ZERO, MTH_C_ZERO, 0 };

IPT_tdxHandleToEntryElement g_xKeyUp = 0;
IPT_tdxHandleToEntryElement g_xKeyDown = 0;
IPT_tdxHandleToEntryElement g_xKeyLeft = 0;
IPT_tdxHandleToEntryElement g_xKeyRight = 0;
IPT_tdxHandleToEntryElement g_xKeySpeedUp = 0;
unsigned char g_bCancelKeyboardInertia = 0;

#ifndef CHEAT_CODE_DELTA_TIME
	 #define	CHEAT_CODE_DELTA_TIME	1
#endif
#ifndef PRF_C_lMaxNbCheatCodeVariable
	 #define	PRF_C_lMaxNbCheatCodeVariable 4
#endif
#ifndef CHEAT_CODE_INVERT_PAD
	 #define	CHEAT_CODE_INVERT_PAD	2
#endif
#ifndef CHEAT_CODE_RANDOM_PAD
	 #define	CHEAT_CODE_RANDOM_PAD	3
#endif
		extern	void (*a_p_fnCheatCodeFonction[PRF_C_lMaxNbCheatCodeVariable] )(void);
		extern	BOOL a_lCheatCodeVariable[PRF_C_lMaxNbCheatCodeVariable];

#include "MTH/MTH_Real.h"

/* 0x004A40B4 */
char	TEXT_gc_ViewportFixed = 1;

#include "GAM/Specif/PC_SaveSlot.h"
#include "GLI/Memory.h"

/* 0x004675A0 */
tdstNodeInterpret *__cdecl fn_p_stMiscUltraProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

    enum tdeProcedureId_  eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
    tdstGetSetParam    stParam;

    HIE_tdxHandleToSuperObject hNewSuperObjPerso;
    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

    switch(eProcedureId)
    {
    case eProc_SetCharacterPriority :
        {
            M_EvalNextParameter(&stParam);
            SAF_M_AssertWithMsg(M_GetMSHandle(hNewSuperObjPerso, CollSet), "la MS CollSet est necessaire pour cet appel" ) ;
            CS_fn_vSetCharacterPriority(M_GetMSHandle(hNewSuperObjPerso, CollSet), (unsigned char) M_ReturnParam_lValue(&stParam));
        }
        return(p_stTree);
        break;

    case eProc_EraseLastGoThroughMaterial:
        M_vSetLastCollidedGoThroughMaterialOfBrain(M_GetMSHandle(hNewSuperObjPerso,Brain), GMT_C_ulInvalidHandle);
        return p_stTree;
        break;

    case eProc_FactorAnimationFrameRate:
        M_EvalNextParameter(&stParam);
        SAF_M_AssertWithMsg(M_ReturnParam_lValue(&stParam) >= 0, "Une vitesse d'animation ne peut etre negative!");
        fn_v3dDataFactorFrameRate(((struct tdstEngineObject_ *)(HIE_fn_hGetSuperObjectObject(hNewSuperObjPerso)))->h_3dData,M_ReturnParam_lValue(&stParam));
        return(p_stTree);
        break;

    case eProc_SetGoThroughMechanicsHandling:
        {
            ACP_tdxBool bFlag;
            M_EvalNextParameter(&stParam);
            bFlag = M_GetSetParam_lValue(&stParam);
            M_vSetWarnMechanicsFlagOfBrain(M_GetMSHandle(hNewSuperObjPerso,Brain), bFlag);
        }
        return(p_stTree);
        break;

    default:
        break;
    }
    return(p_stTree);
}

extern int iNumLoop;

/* 0x00467770 */
tdstNodeInterpret *__cdecl fn_p_stMiscNoProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	switch(eProcedureId)
	{
	case eProc_IgnoreTraceFlagForNextPicking:
		g_ulOverRideRayTraceSpoMask = 0;
		return p_stTree;
		break;

	case eProc_BreakAI:
		{

			tdstIntelligence *p_stIntelligence = M_GetIntellOrReflex(AI_M_stGetMindOfSuperObj(p_SuperObjPerso));
			tdstComport *p_stComport = M_GetCurrentComport(p_stIntelligence);

			fn_vInitActionTable(p_stIntelligence);
			if (M_GetComportSchedule(p_stComport) == NULL)
			{
				M_GetCurrentSchedule(p_stIntelligence) = NULL;
			}
			else
			{
				M_GetCurrentSchedule(p_stIntelligence) = M_GetTreeComportSchedule(p_stComport);
			}

			iNumLoop = 0;

			fn_vSetProcedureActionReturn(C_ACTION_ENGINE_STOP | C_ACTION_ENGINE_STOP_RULE | C_ACTION_CHANGE_COMPORT);
		}
		return p_stTree;
		break;

	case eProc_ResetDynamicsWithCard:
		{
			MS_tdxHandleToDynam h_Dynam = M_GetMSHandle(p_SuperObjPerso,Dynam);
			if ( h_Dynam )
			{
				struct DNM_stDynamics *p_stDynamics = fn_p_stDynamGetDynamics(h_Dynam);

				if (p_stDynamics)
				{

					DNM_tdxHandleToMecIdentityCard hMecIdCard = fn_h_GetCurrentDNMIdCard(p_SuperObjPerso);
					if ( hMecIdCard )
					{
						DNM_fn_vChangeIdCard(p_stDynamics, hMecIdCard);
					}
				}
			}
		}
		return(p_stTree);
		break;

	case eProc_PlayerIsDead:
		fn_vSnifThePlayerIsDead();
		return(p_stTree);
		break;

	default:
		break;
	}
	return(p_stTree);
}

/* 0x00467850 */
tdstNodeInterpret *__cdecl fn_p_stKillPersoAndClearVariableProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	tdstEngineObject * hKilledObject ;
	tdstGetSetParam stParam ;
	AI_tdstMind * p_stMind ;
	unsigned char ucVarId ;

	switch ( eProcedureId )
	{
	case eProc_KillPersoAndClearVariable :
		M_vEvalNextVarId ( p_stMind , ucVarId ) ;
		SAF_M_AssertWithMsg ( ( fn_GetDsgVarType ( M_GetDsgVarType ( p_stMind , ucVarId ) ) == E_vt_Perso ) , "La variable designer n'est pas un perso" ) ;
		if ( fn_ucGetDsgVar ( ucVarId , ( unsigned char ) 0 , p_stMind , & stParam ) == C_VALID_GET )
		{

			hKilledObject = M_GetSetParam_p_stEngineObjValue ( & stParam ) ;

			SAF_M_AssertWithMsg ( hKilledObject && hKilledObject -> h_StandardGame , "Tentative de destruction d'un acteur non valide (probablement un always deja detruit)!" ) ;

			fn_vKillEngineObjectOrAlwaysByPointer ( hKilledObject ) ;

			if ( hKilledObject == M_GetEngineObject ( p_SuperObjPerso ) )
			{
				fn_vSetProcedureActionReturn(C_ACTION_ENGINE_STOP | C_ACTION_ENGINE_STOP_RULE);
			}

			M_GetSetParam_p_stEngineObjValue ( & stParam ) = NULL ;
			ucVarId = fn_ucSetDsgVar(ucVarId, 0, p_stMind, &stParam ) ;
			SAF_M_AssertWithMsg ( ucVarId != C_INVALID_SET , "erreur interne ? l'annulation de la reference s'est mal passee");
		}
		return p_stTree ;
		break ;

	case eProc_KillPerso:
		{
			M_EvalNextParameter ( & stParam ) ;

			hKilledObject = M_GetSetParam_p_stEngineObjValue ( & stParam ) ;

			SAF_M_AssertWithMsg ( hKilledObject && hKilledObject->h_StandardGame, "Tentative de destruction d'un acteur non valide (probablement un always deja detruit)!" ) ;

			fn_vKillEngineObjectOrAlwaysByPointer(hKilledObject);

			if ( hKilledObject == M_GetEngineObject ( p_SuperObjPerso ) )
			{
				fn_vSetProcedureActionReturn ( C_ACTION_ENGINE_STOP | C_ACTION_ENGINE_STOP_RULE ) ;
			}
		}
		return ( p_stTree ) ;
		break ;

	default :
		break ;
	}

	return(p_stTree);
}

/* 0x00467970 */
tdstNodeInterpret *__cdecl fn_p_stMiscProcedure(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam stValue;
    enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

    M_EvalNextParameter(&stValue);

    switch ( eProcedureId )
    {
    case eProc_ForcePersoHandling:
        {
            tdstEngineObject *p_stObj = M_GetSetParam_p_stEngineObjValue(&stValue);

            if ( M_ObjectIsAlreadyTreated(p_stObj) )
            {

                fn_vStandardGameSetLastTrame ( p_stObj->h_StandardGame , g_stEngineStructure . stEngineTimer . ulTrameNumber - 1 ) ;

                HIE_fn_vInvalidateHierarchy(M_GetSuperObject(p_stObj));
            }
        }
        return p_stTree;
        break;

    case eProc_HierFreezeEngine:
        {
            ACP_tdxBool bFreeze = M_GetSetParam_lValue(&stValue);

            if ( bFreeze )
            {
                fn_vSaveEngineClock();
                SAF_M_AssertWithMsg(
                    (fn_ulStandardGameGetCustomBits(M_GetMSHandle(p_SuperObjPerso,StandardGame)) & GAM_C_CustBitUnfreezable) != 0,
                    "Gel du moteur par acteur non protege avec le CustomBit 21"
                    );
            }
            else if ( g_stEngineStructure.bEngineFrozen )   /* 0x467A0D */
            {
                fn_vLoadEngineClock();
            }

            g_stEngineStructure.bEngineFrozen = bFreeze;
        }
        return p_stTree;
        break;

    case eProc_HierSetPlatformType:
        {
            MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(p_SuperObjPerso,StandardGame);
            ACP_tdxBool bPlatform = (ACP_tdxBool) M_GetSetParam_lValue(&stValue), bPrevPlatform = fn_ucStandardGameGetPlatFormType(hStdGame);

            if ( bPrevPlatform != bPlatform )
            {

                if ( bPrevPlatform )
                {
                    int i;
                    HIE_tdxHandleToSuperObject hChild;

                    HIE_M_ForEachChildOf(p_SuperObjPerso,hChild,i)
                    {
                        if ( HIE_fn_ulGetSuperObjectType(hChild) == HIE_C_ulActor )
                        {
                            MS_tdxHandleToDynam hDynam = M_GetMSHandle(hChild, Dynam);
                            if ( hDynam )
                            {
                                struct DNM_stDynamics *p_stDynamic = fn_p_stDynamGetDynamics(hDynam);
                                if ( p_stDynamic && MEC_fn_bIsBaseMechanic(p_stDynamic) )
                                {

                                    MEC_fn_vFreePlatformLink(p_stDynamic, hChild);
                                }
                            }

                            fn_vReputCharacterSuperObjectAtTheWorld(hChild);
                        }
                    }
                }

                fn_ucStandardGameSetPlatFormType(hStdGame, bPlatform);

                HIE_fn_vChangeFather(p_SuperObjPerso, HIE_M_hGetSuperObjectFather(p_SuperObjPerso), bPlatform);
            }
        }
        return p_stTree;
        break;

    case eProc_SetMainActor:
        g_stEngineStructure.g_hNextMainActor = M_GetSetParam_p_stSupObjValue(&stValue);
        return p_stTree;
        break;

    case eProc_ActivateObject:
        {
            tdstEngineObject *p_stActivateObject;
            p_stActivateObject = M_GetSetParam_p_stEngineObjValue(&stValue);
            fn_vForceActiveAnObject(p_stActivateObject);
        }
        return p_stTree;
        break;

    case eProc_DesactivateObject:
        fn_vDesactiveAnObject(M_GetSetParam_p_stEngineObjValue(&stValue));
        return p_stTree;
        break;

    case eProc_ChangeMapNoAutosave :
    case eProc_ChangeMap :
        GAM_fn_vAskToChangeLevel(fn_szGetStringFromTextOrStringParam(&stValue), ( ACP_tdxBool ) ( eProcedureId == eProc_ChangeMap ) );
        return p_stTree;
        break;

    case eProc_SetActionReturn :

        g_ucNewActionReturn = (unsigned char) M_GetSetParam_lValue(&stValue);
        g_ucUseDefaultActionReturn = TRUE;/* 0x467B45 */
        return p_stTree;
        break;

    default:
        break;
    }
    return(p_stTree);
}

/* 0x00467C60 */
tdstNodeInterpret *__cdecl fn_p_stMiscMoreProcedure(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam1, stParam2;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	M_EvalNextTwoParameter();

	switch(eProcedureId)
	{
	case eProc_PlayerIsDeadWithPlacement:
		fn_vSnifThePlayerIsDeadWithResurrectionAt(
			M_GetSetParam_p_stEngineObjValue(&stParam1) ? M_GetSetParam_p_stSupObjValue(&stParam1) : NULL,
			M_GetSetParam_p_stEngineObjValue(&stParam2) ? M_GetSetParam_p_stSupObjValue(&stParam2) : NULL
		);
		return(p_stTree);
		break;

	default:
		break;
	}
	return(p_stTree);
}

/* 0x00467CF0 */
tdstNodeInterpret *__cdecl fn_p_stDynamProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch(eProcedureId)
	{
	case eProc_ForcePersoAveragePosition:
		{

			if(g_stEngineStructure.h_StdCamCaracter)
			{
				MS_tdxHandleToCineinfo hCineinfo = M_GetMSHandle(g_stEngineStructure.h_StdCamCaracter, Cineinfo);

				if(CAM_fn_hCineInfoGetSuperObjectTargeted(hCineinfo->hCurrent) == hNewSuperObjPerso)
				{
					unsigned long ulIndex;
					MTH_tdxReal xBaseTime;
					MTH3D_tdstVector *p_stVectorPos;

					p_stVectorPos = POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso));

					xBaseTime = MTH_M_xConstFloatToReal(0.03f);
					for ( ulIndex = 0; ulIndex < C_ucNbOfCheckedSpeeds; ulIndex ++ )
					{
						hCineinfo->AveragePosition.a_CheckedTime[ulIndex] = xBaseTime;

						MTH3D_M_vNullVector(&(hCineinfo ->AveragePosition.a_CheckedSpeed[ulIndex]));
						MTH3D_M_vCopyVector(&(hCineinfo ->AveragePosition.a_CheckedPos[ulIndex]),p_stVectorPos);
					}
				}
			}

		}
		return p_stTree;
		break;

	default:
		break;
	}
	return p_stTree;
}

/* 0x00467D90 */
tdstNodeInterpret *__cdecl fn_p_stHitPointsProcedure(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	M_EvalNextParameter(&stParam);

	switch ( eProcedureId )
	{
	case eProc_SetHitPoints :
		return(fn_p_stSetHitPoints(p_SuperObjPerso, p_stTree, M_GetSetParam_p_stEngineObjValue(&stParam)));
		break;

	case eProc_SetHitPointsInit :
		{
			tdstEngineObject * hPerso = M_GetSetParam_p_stEngineObjValue(&stParam) ;
			M_EvalNextParameter(&stParam);
			fn_vSetHitPointsInit ( hPerso, ( unsigned char ) M_GetSetParam_lValue(&stParam)) ;
		}
		return p_stTree;
		break;

	case eProc_SetHitPointsToInitValue :
		fn_vSetHitPointsToInitValue(M_GetSetParam_p_stEngineObjValue(&stParam));
		return p_stTree;
		break;

	case eProc_SetHitPointsToMaxValue :
		fn_vSetHitPointsToMaxValue(M_GetSetParam_p_stEngineObjValue(&stParam));
		return p_stTree;
		break;

	case eProc_AddHitPoints :
		return(fn_p_stAddHitPoints(p_SuperObjPerso, p_stTree, M_GetSetParam_p_stEngineObjValue(&stParam)));
		break;

	case eProc_SubHitPoints :
		return(fn_p_stSubHitPoints(p_SuperObjPerso, p_stTree, M_GetSetParam_p_stEngineObjValue(&stParam)));
		break;

	default:
		break;
	}
	return(p_stTree);
}

/* 0x00467E80 */
tdstNodeInterpret *__cdecl fn_p_stSetHitPoints(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject)
{
	tdstGetSetParam stParam;
	unsigned char ucValue;

	M_EvalNextParameter(&stParam);
	SAF_M_AssertWithMsg(M_ReturnParam_lValue(&stParam) >= 0, "Un perso ne peut avoir un nombre negatif de points de vie!");
	ucValue = (unsigned char) M_ReturnParam_lValue(&stParam);
	fn_vSetHitPoints(p_stObject,ucValue);
	return p_stTree;
}

/* 0x00467EE0 */
tdstNodeInterpret *__cdecl fn_p_stAddHitPoints(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject)
{
	tdstGetSetParam stParam;
	unsigned char ucValue;

	M_EvalNextParameter(&stParam);
	SAF_M_AssertWithMsg(M_ReturnParam_lValue(&stParam) >= 0, "Il est interdit d'ajouter une nombre de points de vie negatif!");
	ucValue = (unsigned char) M_ReturnParam_lValue(&stParam);
	fn_vAddHitPoints(p_stObject,ucValue);

	return p_stTree;
}

/* 0x00467F40 */
tdstNodeInterpret *__cdecl fn_p_stSubHitPoints(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject)
{
	tdstGetSetParam stParam;
	unsigned char ucValue;

	M_EvalNextParameter(&stParam);
	SAF_M_AssertWithMsg(M_ReturnParam_lValue(&stParam) >= 0, "Il est interdit de retirer une nombre de points de vie negatif!");
	ucValue = (unsigned char) M_ReturnParam_lValue(&stParam);
	(void) fn_ucSubHitPoints(p_stObject,ucValue);

	return p_stTree;
}

/* 0x00467FA0 */
tdstNodeInterpret *__cdecl fn_p_stHitPointsMaxProcedure(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
    enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	M_EvalNextParameter(&stParam);

	switch(eProcedureId)
	{
	case eProc_SetHitPointsMax :
		return(fn_p_stSetHitPointsMax(p_SuperObjPerso, p_stTree, M_GetSetParam_p_stEngineObjValue(&stParam)));
		break;

	case eProc_SetHitPointsMaxToInitValue :
		fn_vSetHitPointsMaxToInitValue(M_GetSetParam_p_stEngineObjValue(&stParam));
		return p_stTree;
		break;

	case eProc_SetHitPointsMaxToMaxValue :
		fn_vSetHitPointsMaxToMaxValue(M_GetSetParam_p_stEngineObjValue(&stParam));
		return p_stTree;
		break;

	case eProc_AddHitPointsMax :
		return(fn_p_stAddHitPointsMax(p_SuperObjPerso, p_stTree, M_GetSetParam_p_stEngineObjValue(&stParam)));
		break;

	case eProc_SubHitPointsMax :
		return(fn_p_stSubHitPointsMax(p_SuperObjPerso, p_stTree, M_GetSetParam_p_stEngineObjValue(&stParam)));
		break;

	default:
		break;
	}

	return(p_stTree);
}

/* 0x00468060 */
tdstNodeInterpret *__cdecl fn_p_stSetHitPointsMax(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject)
{
	tdstGetSetParam stParam;
	unsigned char ucValue;

	M_EvalNextParameter(&stParam);
	SAF_M_AssertWithMsg(M_ReturnParam_lValue(&stParam) >= 0, "Un perso ne peut avoir un nombre negatif de points de vie max!");
	ucValue = (unsigned char) M_ReturnParam_lValue(&stParam);
	fn_vSetHitPointsMax(p_stObject,ucValue);
	return p_stTree;
}

/* 0x004680C0 */
tdstNodeInterpret *__cdecl fn_p_stAddHitPointsMax(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject)
{
	tdstGetSetParam stParam;
	unsigned char ucValue;

	M_EvalNextParameter(&stParam);
	SAF_M_AssertWithMsg(M_ReturnParam_lValue(&stParam) >= 0, "Il est interdit d'ajouter une nombre de points de vie max negatif!");
	ucValue = (unsigned char) M_ReturnParam_lValue(&stParam);

	fn_vAddHitPointsMax(p_stObject,ucValue);

	return p_stTree;
}

/* 0x00468120 */
tdstNodeInterpret *__cdecl fn_p_stSubHitPointsMax(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, tdstEngineObject *p_stObject)
{
	tdstGetSetParam stParam;
	unsigned char ucValue;

	M_EvalNextParameter(&stParam);
	SAF_M_AssertWithMsg(M_ReturnParam_lValue(&stParam) >= 0, "Il est interdit de retirer une nombre de points de vie max negatif!");
	ucValue = (unsigned char) M_ReturnParam_lValue(&stParam);

	(void) fn_ucSubHitPointsMax(p_stObject,ucValue);

	return p_stTree;
}

/* 0x00468180 */
tdstNodeInterpret *__cdecl fn_p_stListZDDZDEProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	tdstList *p_stList=NULL;

	M_EvalNextParameter(&stValue);
	p_stList=(tdstList *) M_GetSetParam_Dsg_List(&stValue);

	if (eProcedureId==eProc_ListAffectTypeZDEWithTypeZDE)
	{
		GMT_tdxMask xPersoMask,xOthersMask;

		M_EvalNextParameter(&stValue);
		xPersoMask=M_GetSetParam_xMaskValue(&stValue);

		M_EvalNextParameter(&stValue);
		xOthersMask=M_GetSetParam_xMaskValue(&stValue);

		fn_vAffectTypeZdeWithTypeZdeInList(p_stList,p_SuperObjPerso,xPersoMask,xOthersMask);
	}
	else
	{
		ACP_tdxIndex xIndex;

		M_EvalNextParameter(&stValue);
		xIndex=(ACP_tdxIndex) M_GetSetParam_lValue(&stValue);

		if (eProcedureId==eProc_ListAffectPersoZDD)
		{
			fn_vAffectZddInList(p_stList,p_SuperObjPerso, AI_ZDX_CHARACTER,xIndex);
		}
		else
		if (eProcedureId==eProc_ListAffectModuleZDD)
		{
			fn_vAffectZddInList(p_stList,p_SuperObjPerso, AI_ZDX_MODULE, xIndex);
		}
		else
		{
			GMT_tdxMask xMask;

			if ( (eProcedureId==eProc_ListAffectPersoZDE)
				 ||
				 (eProcedureId==eProc_ListAffectModuleZDE)
			   )
			{
				GMT_fn_vResetEntireMask(&xMask);
			}
			else
			{
				M_EvalNextParameter(&stValue);
				xMask=M_GetSetParam_xMaskValue(&stValue);
			}

			if (
					(eProcedureId==eProc_ListAffectPersoZDE)
					||
					(eProcedureId==eProc_ListAffectPersoTypeZDE)
				)
			{
				fn_vAffectZdeInList(p_stList, p_SuperObjPerso, AI_ZDX_CHARACTER, xIndex, xMask);
			}
			else
			if ( (eProcedureId==eProc_ListAffectModuleZDE)
				 ||
				 (eProcedureId==eProc_ListAffectModuleTypeZDE)
			   )
			{
				fn_vAffectZdeInList(p_stList, p_SuperObjPerso, AI_ZDX_MODULE, xIndex, xMask);
			}
		}
	}
	return(p_stTree);
}

/* 0x004682B0 */
tdstNodeInterpret *__cdecl fn_p_stListProcedure(HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam stParam1,stParam2;
    enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
    tdstList *p_stList;

    M_EvalNextParameter(&stParam1);
    p_stList=(tdstList *) M_GetSetParam_Dsg_List(&stParam1);

    switch(eProcedureId)
    {
    case eProc_AddPersoInList:
        M_EvalNextParameter(&stParam1);
        SAF_M_AssertWithMsg(M_GetSetParam_p_stSupObjValue(&stParam1), "l'acteur specifie est nul");
        fn_vPutInList(p_stList, M_GetSetParam_p_stSupObjValue(&stParam1));
        return(p_stTree);
        break;

    case eProc_AddPersoInListAt :
        M_EvalNextTwoParameter();
        SAF_M_AssertWithMsg(M_GetSetParam_p_stSupObjValue(&stParam1), "l'acteur specifie est nul");
        fn_vInsertPersoAtPositionInList(p_stList,M_GetSetParam_p_stSupObjValue(&stParam1),(unsigned char) M_GetSetParam_lValue(&stParam2));
        return(p_stTree);
        break;
    case eProc_DeletePersoAtInList:
        M_EvalNextParameter(&stParam1);
        fn_vDeletePersoAtPositionInList(p_stList,(unsigned char)M_GetSetParam_lValue(&stParam1));
        return(p_stTree);
        break;

    case eProc_FindPersoAndDeleteInList:
        M_EvalNextParameter(&stParam1);
        SAF_M_AssertWithMsg(M_GetSetParam_p_stSupObjValue(&stParam1), "l'acteur specifie est nul");
        (void)fn_bFindPersoAndDeleteInList(p_stList,M_GetSetParam_p_stSupObjValue(&stParam1));
        return(p_stTree);
        break;

    case eProc_ListSelect:
        return(fn_p_stListSelect(p_stList,0, p_stTree));
        break;

    case eProc_ListUnSelect:
        return(fn_p_stListSelect(p_stList,1, p_stTree));
        break;

    case eProc_ListSort:
        M_EvalNextTwoParameter();
        return( fn_p_stListSort(p_stList,(unsigned char)M_GetSetParam_lValue(&stParam1),(char)M_GetSetParam_lValue(&stParam2),p_stTree) );
        break;

    case eProc_ListSortByFamily:
        M_EvalNextParameter(&stParam1);
        fn_vSortListByFamily(p_stList, M_GetSetParam_hFamily(&stParam1));
        return p_stTree;
        break;

    case eProc_ListSortByModel:
        M_EvalNextParameter(&stParam1);
        fn_vSortListByModel(p_stList, M_GetSetParam_p_stModel(&stParam1));
        return p_stTree;
        break;

    case eProc_FillListWithAllPersoOfAFamily:
        {
            HIE_tdxHandleToSuperObject hChild, hBrother;
            tdxHandleToFamilyList hFamily;

            M_ClearList(p_stList);

            M_EvalNextParameter(&stParam2);
            hFamily=M_GetSetParam_hFamily(&stParam2);

            for ( hChild = HIE_fn_hGetSuperObjectFirstChild(gp_stDynamicWorld); HIE_fn_bIsSuperObjectValid(hChild); hChild = HIE_fn_hGetSuperObjectFirstChild(hChild) )
            {

                for ( hBrother = hChild; HIE_fn_bIsSuperObjectValid(hBrother); hBrother = HIE_fn_hGetSuperObjectNextBrother(hBrother) )
                {
                    if
                    (
                        (HIE_fn_ulGetSuperObjectType(hBrother) == HIE_C_ulActor)
                        && (fn_h3dDataGetFamily(M_GetMSHandle(hBrother,3dData)) == hFamily)
                    )
                    {

                        if (M_ucNbEltInList(p_stList)<M_ucGetMaxSizeOfList(p_stList))
                            fn_vPutInList(p_stList, hBrother);
                        else
                            break;
                    }
                }
            }
        }
        return(p_stTree);
        break;

    case eProc_FillListWithAllPersoOfAModel:
        {
            HIE_tdxHandleToSuperObject	hChild, hBrother;
            AI_tdstAIModel      *p_stModel;

            M_ClearList(p_stList);

            M_EvalNextParameter(&stParam2);
            p_stModel=M_GetSetParam_p_stModel(&stParam2);

            for ( hChild = HIE_fn_hGetSuperObjectFirstChild(gp_stDynamicWorld); HIE_fn_bIsSuperObjectValid(hChild); hChild = HIE_fn_hGetSuperObjectFirstChild(hChild) )
            {

                for ( hBrother = hChild; HIE_fn_bIsSuperObjectValid(hBrother); hBrother = HIE_fn_hGetSuperObjectNextBrother(hBrother) )
                {
                    MS_tdxHandleToBrain hBrain;
                    if
                    (
                        (HIE_fn_ulGetSuperObjectType(hBrother) == HIE_C_ulActor)
                        &&	((hBrain = M_GetMSHandle(hBrother,Brain)) != 0)
                        &&	(AI_M_p_stGetAIModel(M_pstGetMindOfBrain(hBrain)) == p_stModel)
                    )
                    {

                        if (M_ucNbEltInList(p_stList)<M_ucGetMaxSizeOfList(p_stList))
                            fn_vPutInList(p_stList, hBrother);
                        else
                            break;
                    }
                }
            }
        }
        return(p_stTree);
        break;

    case eProc_DeleteFamilyInList:
        {
            HIE_tdxHandleToSuperObject	hPerso;
            tdxHandleToFamilyList		hFamily;
            unsigned char				ucPos = 0;

            M_EvalNextParameter(&stParam2);
            hFamily=M_GetSetParam_hFamily(&stParam2);

            hPerso = fn_p_stGetPersoInList(p_stList, ucPos);
            while(hPerso)
            {
                if(fn_h3dDataGetFamily(M_GetMSHandle(hPerso,3dData)) == hFamily)
                    fn_vDeletePersoAtPositionInList(p_stList, ucPos);
                else
                    ucPos++;
                hPerso = fn_p_stGetPersoInList(p_stList, ucPos);
            }
        }
        return(p_stTree);
        break;

    case eProc_DeleteModelInList:
        {
            HIE_tdxHandleToSuperObject	hPerso;
            AI_tdstAIModel      *p_stModel;
            unsigned char        ucPos = 0;

            M_EvalNextParameter(&stParam2);
            p_stModel=M_GetSetParam_p_stModel(&stParam2);

            hPerso = fn_p_stGetPersoInList(p_stList, ucPos);
            while(hPerso)
            {
                MS_tdxHandleToBrain hBrain;
                if
                (
                    ((hBrain = M_GetMSHandle(hPerso,Brain)) != 0)
                &&	(AI_M_p_stGetAIModel(M_pstGetMindOfBrain(hBrain)) == p_stModel)
                )
                    fn_vDeletePersoAtPositionInList(p_stList, ucPos);
                else
                    ucPos++;
                hPerso = fn_p_stGetPersoInList(p_stList, ucPos);
            }
        }
        return(p_stTree);
        break;

    default:
        break;
    }
    return(p_stTree);
}

/* 0x00468660 */
tdstNodeInterpret *__cdecl fn_p_stListEnsembleProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam stValue;
    enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
    tdstList *p_stListA,*p_stListB,*p_stListC;

    M_EvalNextParameter(&stValue);
    p_stListA=(tdstList *) M_GetSetParam_Dsg_List(&stValue);

    M_EvalNextParameter(&stValue);
    p_stListB=(tdstList *) M_GetSetParam_Dsg_List(&stValue);

    if (eProcedureId==eProc_ListAdd)
    {
        fn_vAddList(p_stListA,p_stListB);
    }
    else
    {
        M_EvalNextParameter(&stValue);
        p_stListC=(tdstList *) M_GetSetParam_Dsg_List(&stValue);

        switch(eProcedureId)
        {
        case eProc_ListUnion :
            fn_vUnionList(p_stListA,p_stListB,p_stListC);
            return(p_stTree);
            break;

        case eProc_ListInter :
            fn_vInterList(p_stListA,p_stListB,p_stListC);
            return(p_stTree);
            break;

        case eProc_ListDiff :
            fn_vDiffList(p_stListA,p_stListB,p_stListC);
            return(p_stTree);
            break;

        default:
            break;
        }
    }
    return(p_stTree);
}

/* 0x00468730 */
tdstNodeInterpret *__cdecl fn_p_stLinkTableProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	unsigned char ucObj1;

	M_EvalNextParameter(&stParam);

	switch(eProcedureId)
	{
	case eProc_SwapLinkTableObjects :
		ucObj1=M_GetSetParam_ucValue(&stParam);
		M_EvalNextParameter(&stParam);
		fn_vExchangeTwoObjectsInCurrentObjectsTable(p_SuperObjPerso,ucObj1,M_GetSetParam_ucValue(&stParam));
		return(p_stTree);
		break;

	case eProc_ChangeCurrentObjectTable :
		fn_v3dDataSetCurrentObjectsTable(M_GetMSHandle(p_SuperObjPerso,3dData),M_GetSetParam_hObjectTable(&stParam));
		return(p_stTree);
		break;

	default:
		break;
	}

	return(p_stTree);
}

/* 0x004687B0 */
tdstNodeInterpret *__cdecl fn_p_stBuildObjectTableFromTableAndStringProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	char *pszChar;

	M_EvalNextParameter(&stParam);
	switch ( eProcedureId )
	{
	case eProc_BuildObjectTableFromFormattedString:
		{
			MTH_tdxReal xScreenWidth;
			long lStart, lEnd;
			tdstTfmtStatus stStatus;

			pszChar = fn_szGetStringFromTextOrStringParam(&stParam);
			M_EvalNextParameter(&stParam);
			xScreenWidth = M_ReturnParam_xValue(&stParam);
			M_EvalNextParameter(&stParam);
			lStart = M_ReturnParam_lValue(&stParam);
			M_EvalNextParameter(&stParam);
			lEnd = M_ReturnParam_lValue(&stParam);

			if (lStart < 0 )
				lStart = 0;

			(void) TFMT_wPositionModulesAccordingToText(&stStatus, p_SuperObjPerso, pszChar, lStart, lEnd, xScreenWidth, NULL, -1);
		}
		return p_stTree;
		break;

	case eProc_BuildObjectTableFromTableAndString:
		{
			short wNbObjectsInTargetTable = 0, wNbObjectsInSourceTable = 0;
			short wTargetObject = 0;

			tdxHandleToObjectsTablesList hSourceObjectTable = M_GetSetParam_hObjectTable(&stParam);

			tdxHandleToObjectsTablesList hTargetObjectTable = fn_h3dDataGetCurrentObjectsTable(M_GetMSHandle(p_SuperObjPerso,3dData));
			wNbObjectsInTargetTable = fn_uwGetObjectTableNumberOfelements(hTargetObjectTable);
			wNbObjectsInSourceTable = fn_uwGetObjectTableNumberOfelements(hSourceObjectTable);

			M_EvalNextParameter(&stParam);
			pszChar = fn_szGetStringFromTextOrStringParam(&stParam);

			while ( (*pszChar) && (wTargetObject < wNbObjectsInTargetTable) )
			{

				short wSourceObject = toupper(*pszChar) - ' ';
				if ( wSourceObject < 0 || wSourceObject >= wNbObjectsInSourceTable )
					wSourceObject = 0;

				fn_vCopyObjectFromObjectTabletoAnother(hTargetObjectTable, hSourceObjectTable, wTargetObject, wSourceObject);

				pszChar ++;
				wTargetObject ++;
			}

			while ( wTargetObject < wNbObjectsInTargetTable )
			{

				fn_vCopyObjectFromObjectTabletoAnother(hTargetObjectTable, hSourceObjectTable, wTargetObject, 0);

				wTargetObject ++;
			}
		}
		return p_stTree;
		break;

	default:
		break;
	}
	return(p_stTree);
}

/* 0x00468970 */
tdstNodeInterpret *__cdecl fn_p_stModuleControlProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam1 = { 0 };
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	long lModuleId;

	if ( eProcedureId != eProc_ReleaseAllModulesControl )
		M_EvalNextParameter(&stParam1);

	switch(eProcedureId)
	{
	case eProc_TakeManyModulesControl:
		lModuleId = M_GetSetParam_lValue(&stParam1);
		for ( lModuleId --; lModuleId >= 0; lModuleId -- )
		{

			fn_vTakeControlOfChannel((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(p_SuperObjPerso), (unsigned short) lModuleId, TRUE);
		}
		return(p_stTree);
		break;

	case eProc_TakeModuleControl:
		lModuleId = M_GetSetParam_lModuleValue(&stParam1);
		fn_vTakeControlOfChannel((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(p_SuperObjPerso), (unsigned short)lModuleId, TRUE);
		return(p_stTree);
		break;

	case eProc_ReleaseModuleControl:
		lModuleId = M_GetSetParam_lModuleValue(&stParam1);
		fn_vTakeControlOfChannel((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(p_SuperObjPerso), (unsigned short)lModuleId, FALSE);
		return(p_stTree);
		break;

	case eProc_ReleaseAllModulesControl:
		fn_vTakeControlOfChannel((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(p_SuperObjPerso), (unsigned short) -1, FALSE);
		return(p_stTree);
		break;

	default:
		break;
	}
    return(p_stTree);
}

/* 0x00468AB0 */
tdstNodeInterpret *__cdecl fn_p_stSaveGameProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    switch ( eProcedureId )
    {
    case eProc_QuitGame:
        fn_vChangeEngineMode(EM_ModeStoppingProgram);

        fn_vSetProcedureActionReturn(C_ACTION_ENGINE_STOP | C_ACTION_ENGINE_STOP_RULE);

        break;

    case eProc_CopyGame:
        {
            long lSrcSlotId, lDstSlotId;
            tdstGetSetParam stParam;
            M_EvalNextParameter(&stParam);
            lDstSlotId = M_GetSetParam_lValue(&stParam);
            SAF_M_AssertWithMsg(( lDstSlotId >= 1 && lDstSlotId <= (long) fn_lGetNbAvailableSlots() ),"Slot de sauvegarde inexistant");

            M_EvalNextParameter(&stParam);
            lSrcSlotId = M_GetSetParam_lValue(&stParam);
        }
        break;
    default:
        break;
    }
    return(p_stTree);
}

/* 0x00468B10 */
tdstNodeInterpret *__cdecl fn_p_stChangeActivationChannelProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	unsigned short uwChannelNumber;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter ( & stParam ) ;
	uwChannelNumber = ( unsigned short ) M_GetSetParam_lModuleValue ( & stParam ) ;

	switch ( eProcedureId )
	{
	case eProc_ActivateChannel:
		fn_vActivateChannel ( hNewSuperObjPerso , uwChannelNumber , TRUE ) ;
		return p_stTree ;
		break ;

	case eProc_DeactivateChannel :
		fn_vActivateChannel ( hNewSuperObjPerso , uwChannelNumber , FALSE ) ;
		return p_stTree ;
		break ;

	default :
		break ;
	}
	return ( p_stTree ) ;
}

/* 0x00468B90 */
tdstNodeInterpret *__cdecl fn_p_stFogProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam			stParam;
    enum tdeProcedureId_	eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

    static char           cGlobalFogIsOn;   /* 0x004B9B50 */

    switch(eProcedureId)
    {
    case eProc_FogActivate:
        {
            unsigned char ucValue;
            M_EvalNextParameter(&stParam);
            ucValue = (unsigned char) M_ReturnParam_lValue(&stParam);
            if (ucValue)
                GLI_cGlobalFogIsOn=1;
            else
                GLI_cGlobalFogIsOn=0;
        }
        return(p_stTree);
        break;

    case eProc_SetFogColor:
        {
            GEO_tdstColor stColor;
            M_EvalNextParameter(&stParam);
            fn_vConvertParamToColor(&stParam,&stColor);

            memcpy(&GLI_stFogColor, &stColor, sizeof(GEO_tdstColor));

        }
        return(p_stTree);
        break;

    case eProc_SetFogNearFarInf:
        {
            MTH_tdxReal xDist;

            M_EvalNextParameter(&stParam);
            xDist=M_ReturnParam_xValue(&stParam);

            GLI_xFogNear = xDist;

            M_EvalNextParameter(&stParam);
            xDist=M_ReturnParam_xValue(&stParam);

            GLI_xFogFar = xDist;

            M_EvalNextParameter(&stParam);
            xDist=M_ReturnParam_xValue(&stParam);

            /* 0x00468CC2 */
            GLI_xFogInfinite = xDist;
        }
        return(p_stTree);
        break;

    case eProc_SetFogBlend:
        {
            MTH_tdxReal xDist;

            M_EvalNextParameter(&stParam);
            xDist=M_ReturnParam_xValue(&stParam);

            GLI_xFogBlendNear = xDist;

            M_EvalNextParameter(&stParam);
            xDist=M_ReturnParam_xValue(&stParam);

            GLI_xFogBlendFar = xDist;
        }
        return(p_stTree);
        break;

    case eProc_RestoreFog:
        {

            if (GLI_g_bSaveFog)
            {
                GLI_stFogColor.xR = GLI_g_stSaveFog.stColor.xR;
                GLI_stFogColor.xG = GLI_g_stSaveFog.stColor.xG;
                GLI_stFogColor.xB = GLI_g_stSaveFog.stColor.xB;
                GLI_stFogColor.xA = GLI_g_stSaveFog.stColor.xA;
                GLI_xFogNear      = GLI_g_stSaveFog.xDepthStart;
                GLI_xFogFar       = GLI_g_stSaveFog.xDepthEnd;
                GLI_xFogInfinite  = GLI_g_stSaveFog.xInfinite;
                GLI_xFogBlendNear = GLI_g_stSaveFog.xBlendStart;
                GLI_xFogBlendFar  = GLI_g_stSaveFog.xBlendEnd;
                GLI_g_bSaveFog = FALSE;
                GLI_cGlobalFogIsOn = cGlobalFogIsOn;
            }
        }
        return(p_stTree);
        break;

    case eProc_SaveFog:
        {

            if (!GLI_g_bSaveFog)
            {
                GLI_g_stSaveFog.stColor.xR  = GLI_stFogColor.xR;
                GLI_g_stSaveFog.stColor.xG  = GLI_stFogColor.xG;
                GLI_g_stSaveFog.stColor.xB  = GLI_stFogColor.xB;
                GLI_g_stSaveFog.stColor.xA  = GLI_stFogColor.xA;
                GLI_g_stSaveFog.xDepthStart = GLI_xFogNear;
                GLI_g_stSaveFog.xDepthEnd   = GLI_xFogFar;
                GLI_g_stSaveFog.xInfinite   = GLI_xFogInfinite;
                GLI_g_stSaveFog.xBlendStart = GLI_xFogBlendNear;
                GLI_g_stSaveFog.xBlendEnd   = GLI_xFogBlendFar;
                GLI_g_bSaveFog = TRUE;
                cGlobalFogIsOn = GLI_cGlobalFogIsOn;
            }
        }
        return(p_stTree);
        break;

    default:
        break;
    }
    return(p_stTree);
}

/* 0x00468E90 */
tdstNodeInterpret *__cdecl fn_p_stPersoLightProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    MS_tdxHandleToMSLight h_MSLight = NULL;

    HIE_tdxHandleToSuperObject hNewSuperObjPerso;
    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId), p_SuperObjPerso, &hNewSuperObjPerso);

    h_MSLight = M_GetEngineObject(hNewSuperObjPerso)->h_MSLight;

    if (h_MSLight == NULL)
    {
        return(fn_p_stSwapNextParameter2(p_stTree));
    }
    else
    {
        tdstGetSetParam stParam;

        switch(eProcedureId)
        {
        case eProc_PersoLightOn:
            fn_vMSLightSetOnOff(h_MSLight,1);
            return(p_stTree);
            break;

        case eProc_PersoLightOff:
            fn_vMSLightSetOnOff(h_MSLight,0);
            return(p_stTree);
            break;

        case eProc_SetPersoLightNearFar:
            {
                MTH_tdxReal xNear,xFar;

                M_EvalNextParameter(&stParam);
                xNear=M_ReturnParam_xValue(&stParam);

                M_EvalNextParameter(&stParam);
                xFar=M_ReturnParam_xValue(&stParam);

                fn_vMSLightSetNearFar(h_MSLight,xNear,xFar);
            }
            return(p_stTree);
            break;

        case eProc_SetPersoLightColor:
            {
                GEO_tdstColor stColor;
                M_EvalNextParameter(&stParam);
                fn_vConvertParamToColor(&stParam,&stColor);
                fn_vMSLightSetColorRGBA(h_MSLight,stColor.xR,stColor.xG,stColor.xB,stColor.xA);
            }
            return(p_stTree);
            break;

        case eProc_SetPersoLightLittleBigAlpha:
            {
                MTH_tdxReal xAlpha;

                M_EvalNextParameter(&stParam);
                xAlpha=M_ReturnParam_xValue(&stParam);
                fn_vMSLightSetLittleAlpha(h_MSLight,xAlpha);

                M_EvalNextParameter(&stParam);
                xAlpha=M_ReturnParam_xValue(&stParam);
                fn_vMSLightSetBigAlpha(h_MSLight,xAlpha);
            }
            return(p_stTree);
            break;

        case eProc_SetPersoLightGyrophare:
            {
                MTH_tdxReal xStep;
                ACP_tdxBool bOnOff;

                M_EvalNextParameter(&stParam);
                bOnOff=(ACP_tdxBool) M_GetSetParam_lValue(&stParam)?TRUE:FALSE;

                M_EvalNextParameter(&stParam);
                xStep=M_ReturnParam_xValue(&stParam);

                fn_vMSLightSetGiroPhare(h_MSLight,(unsigned char) bOnOff,xStep);
            }
            return(p_stTree);
            break;

        case eProc_SetPersoLightPulse:
            {
                MTH_tdxReal xStep,xMaxRange;
                ACP_tdxBool bOnOff;

                M_EvalNextParameter(&stParam);
                bOnOff=(ACP_tdxBool) M_GetSetParam_lValue(&stParam)?TRUE:FALSE;

                M_EvalNextParameter(&stParam);
                xStep=M_ReturnParam_xValue(&stParam);

                M_EvalNextParameter(&stParam);
                xMaxRange=M_ReturnParam_xValue(&stParam);

                fn_vMSLightSetPulse(h_MSLight,(unsigned char) bOnOff,xStep,xMaxRange);
            }
            return(p_stTree);
            break;

        case eProc_SetPersoLightParalleleType:
            fn_vMSLightSetTypeOfLight(h_MSLight,1);
            return(p_stTree);
            break;

        case eProc_SetPersoLightSphericalType:
            fn_vMSLightSetTypeOfLight(h_MSLight,2);
            return(p_stTree);
            break;

        case eProc_SetPersoLightHotSpotType:
            fn_vMSLightSetTypeOfLight(h_MSLight,3);
            return(p_stTree);
            break;

        case eProc_SetPersoLightAmbientType:
            fn_vMSLightSetTypeOfLight(h_MSLight,4);
            return(p_stTree);
            break;

        default:
            break;
        }
        return(p_stTree);
    }
}

/* 0x004691E0 */
tdstNodeInterpret *__cdecl fn_p_stSoundProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam;
	SND_tduRefEvt uRefEvt;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	uRefEvt.pstPtr=M_GetSetParam_SoundEvent(&stParam);

	switch(eProcedureId)
	{
	case eProc_SendSoundRequest:

		SND_fn_lSendRequestSound((SND_tdxHandle) hNewSuperObjPerso,g_lSoundObjectTypeAnim,uRefEvt,0,NULL);
		return(p_stTree);
		break;

	case eProc_SendMusicRequest:
		SND_fn_lSendRequestSound((long) SND_C_OBJET_FANTOME,g_lSoundObjectTypeMusic,uRefEvt,0,NULL);
		return(p_stTree);
		break;

	case eProc_SendAmbianceRequest:
		SND_fn_lSendRequestSound((long) SND_C_OBJET_FANTOME,g_lSoundObjectTypeAnim,uRefEvt,0,NULL);
		return(p_stTree);
		break;

	case eProc_SendMenuSndRequest:
		SND_fn_lSendRequestSound((long) SND_C_OBJET_FANTOME,g_lSoundObjectTypeMenu,uRefEvt,0,NULL);
		return(p_stTree);
		break;

	default:
		break;
	}
	return(p_stTree);
}

/* 0x004692D0 */
tdstNodeInterpret *__cdecl fn_p_stParticleGeneratorProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

	enum tdeProcedureId_			eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam					stParam;
	tdxHandleToParticleGenerator	hPrtGen;
	MS_tdxHandleToMSPrtSrc			hMSPrtSrc;
	MTH_tdxReal						xReal;
	ACP_tdxIndex					xIndex;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	if ( (hMSPrtSrc = M_GetMSHandle(hNewSuperObjPerso,MSPrtSrc)) == NULL )
		return (p_stTree);

	switch(eProcedureId)
	{

	case eProc_PRT_SetGeneratorOn:
		fn_vMSPrtSrcSetGeneratorActivation(hMSPrtSrc,1);
		return(p_stTree);
		break;

	case eProc_PRT_SetGeneratorOff:
		fn_vMSPrtSrcSetGeneratorActivation(hMSPrtSrc,0);
		return(p_stTree);
		break;

	case eProc_PRT_SetGenerator:
		M_EvalNextParameter(&stParam);
		hPrtGen = M_GetSetParam_hParticleGenerator(&stParam);
		fn_p_stMSPrtSrcSetGenerator(hMSPrtSrc,hPrtGen);
		return(p_stTree);
		break;

	case eProc_PRT_SetModeNone:
		fn_vMSPrtSrcSetGenerationModeNone(hMSPrtSrc);
		return(p_stTree);
		break;

	case eProc_PRT_SetModeContinuous:
		fn_vMSPrtSrcSetGenerationModeContinuous(hMSPrtSrc);
		return(p_stTree);
		break;

	case eProc_PRT_SetModeCrenel:
		M_EvalNextParameter(&stParam);
		xIndex = (ACP_tdxIndex)M_GetSetParam_lValue(&stParam);
		M_EvalNextParameter(&stParam);
		fn_vMSPrtSrcSetGenerationModeCrenel(hMSPrtSrc, xIndex, (ACP_tdxIndex)M_GetSetParam_lValue(&stParam) );
		return(p_stTree);
		break;

	case eProc_PRT_SetModeProbability:
		M_EvalNextParameter(&stParam);
		fn_vMSPrtSrcSetGenerationModeProbability(hMSPrtSrc, M_GetSetParam_xValue(&stParam));
		return(p_stTree);
		break;

	case eProc_PRT_SetNumberConstant:
		M_EvalNextParameter(&stParam);
		fn_vMSPrtSrcSetGenerationNumberConstant(hMSPrtSrc,(ACP_tdxIndex) M_GetSetParam_lValue(&stParam));
		return(p_stTree);
		break;

	case eProc_PRT_SetNumberProbabilist:
		M_EvalNextParameter(&stParam);
		xIndex = (ACP_tdxIndex)M_GetSetParam_lValue(&stParam);
		M_EvalNextParameter(&stParam);
		fn_vMSPrtSrcSetGenerationNumberProbabilist(hMSPrtSrc,xIndex, (ACP_tdxIndex)M_GetSetParam_lValue(&stParam));
		return(p_stTree);
		break;

	case eProc_PRT_SetInfiniteLifeTime:
		fn_vMSPrtSrcSetParticlesInfiniteLifeTime(hMSPrtSrc);
		return(p_stTree);
		break;

	case eProc_PRT_SetConstantLifeTime:
		M_EvalNextParameter(&stParam);
		fn_vMSPrtSrcSetParticlesConstantLifeTime(hMSPrtSrc,M_GetSetParam_xValue(&stParam));
		return(p_stTree);
		break;

	case eProc_PRT_SetPobabilistLifeTime:
		M_EvalNextParameter(&stParam);
		xReal = M_GetSetParam_xValue(&stParam);
		M_EvalNextParameter(&stParam);
		fn_vMSPrtSrcSetParticlesProbabilistLifeTime(hMSPrtSrc,xReal,M_GetSetParam_xValue(&stParam));
		return(p_stTree);
		break;

	default:
		break;
	}

	return(p_stTree);
}

/* 0x00469520 */
tdstNodeInterpret *__cdecl fn_p_stKeyboardProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
  tdstGetSetParam stValue;
  IPT_tdxHandleToEntryElement IPT_xHandle;
  enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

  M_EvalNextParameter(&stValue);
  IPT_xHandle=(IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stValue);

  switch(eProcedureId)
  {
  case eProc_DeactivateBut :
	  IPT_fn_vDesactivateEntryElement(IPT_xHandle);
	  break;
  case eProc_ActivateBut :
	  IPT_fn_vActivateEntryElement(IPT_xHandle);
	  break;
	default:
break;
  }
  return p_stTree;
}

static void fn_vInternalChangeComportProcedure(tdstIntelligence *p_stAimedPersoIntelligenceOrReflex, tdstComport *p_stComport, ACP_tdxBool _bContinueExecution);

/* 0x00469580 */
tdstNodeInterpret *__cdecl fn_p_stChangeComportIntelligenceProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	HIE_tdxHandleToSuperObject p_stAimedObject;
	ACP_tdxBool bTest;
	AI_tdstMind *p_stMind ;

	M_EvalNextParameter(&stParam);
	p_stAimedObject=M_GetSetParam_p_stSupObjValue(&stParam);
	SAF_M_AssertWithMsg(p_stAimedObject, "l'acteur specifie est nul");
	p_stMind = AI_M_stGetMindOfSuperObj(p_stAimedObject) ;

	M_EvalNextParameter(&stParam);

	bTest = (p_stAimedObject != p_SuperObjPerso) || !AI_M_bGetDoingIntel(p_stMind);

	fn_vInternalChangeComportProcedure(AI_M_p_stGetIntelligence(p_stMind),M_GetSetParam_pComport(&stParam),bTest);

    return(p_stTree);
}

/* 0x00469600 */
static void fn_vInternalChangeComportProcedure(
	tdstIntelligence *p_stAimedPersoIntelligenceOrReflex,
	tdstComport *p_stComport,
	ACP_tdxBool _bContinueExecution
)
{

	if ( M_GetCurrentComport(p_stAimedPersoIntelligenceOrReflex) == p_stComport )
	{
		return;
	}

	if ( !fn_ucChangeComportIntell(p_stAimedPersoIntelligenceOrReflex, p_stComport) )
		return;

	if ( !_bContinueExecution )
	{

		iNumLoop = 0;

		fn_vSetProcedureActionReturn(C_ACTION_CHANGE_COMPORT);
	}
}

/* 0x00469640 */
tdstNodeInterpret *__cdecl fn_p_stChangeComportReflexProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	HIE_tdxHandleToSuperObject p_stAimedObject;
	ACP_tdxBool bTest;
	AI_tdstMind *p_stMind ;

	M_EvalNextParameter(&stParam);
	p_stAimedObject = M_GetSetParam_p_stSupObjValue(&stParam);
	SAF_M_AssertWithMsg(p_stAimedObject, "l'acteur specifie est nul");
	p_stMind = AI_M_stGetMindOfSuperObj(p_stAimedObject) ;

	M_EvalNextParameter(&stParam);

	bTest = (p_stAimedObject != p_SuperObjPerso) || AI_M_bGetDoingIntel(p_stMind);

	fn_vInternalChangeComportProcedure(AI_M_p_stGetReflex(p_stMind),M_GetSetParam_pComport(&stParam),bTest);

    return(p_stTree);
}

/* 0x004696C0 */
tdstNodeInterpret *__cdecl fn_p_stChangeMyComportIntelligenceProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	AI_tdstMind *p_stMind = AI_M_stGetMindOfSuperObj(p_SuperObjPerso);

	M_EvalNextParameter(&stParam);

	fn_vInternalChangeComportProcedure(AI_M_p_stGetIntelligence(p_stMind),M_GetSetParam_pComport(&stParam),(ACP_tdxBool)!AI_M_bGetDoingIntel(p_stMind));

	return(p_stTree);
}

/* 0x00469710 */
tdstNodeInterpret *__cdecl fn_p_stChangeMyComportReflexProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	AI_tdstMind *p_stMind=AI_M_stGetMindOfSuperObj(p_SuperObjPerso);

	M_EvalNextParameter(&stParam);

	fn_vInternalChangeComportProcedure(AI_M_p_stGetReflex(p_stMind),M_GetSetParam_pComport(&stParam),AI_M_bGetDoingIntel(p_stMind));

	return(p_stTree);
}

/* 0x00469760 */
tdstNodeInterpret *__cdecl fn_p_stChangeMyComportIntelligenceAndReflexProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	AI_tdstMind *p_stMind=AI_M_stGetMindOfSuperObj(p_SuperObjPerso);
	tdstComport **pp_stComport = &M_GetSetParam_pComport(&stParam), *p_stIntell, *p_stReflex;

	M_EvalNextParameter(&stParam);
	p_stIntell = *pp_stComport;

	M_EvalNextParameter(&stParam);
	p_stReflex = *pp_stComport;

	fn_vInternalChangeComportProcedure(AI_M_p_stGetIntelligence(p_stMind), p_stIntell, FALSE);
 	fn_vInternalChangeComportProcedure(AI_M_p_stGetReflex(p_stMind), p_stReflex, FALSE);

	return(p_stTree);
}

/* 0x004697D0 */
tdstNodeInterpret *__cdecl fn_p_stTurnProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	MTH_tdxReal xAngle;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	struct DNM_stDynamics *p_stDynamics;
	MS_tdxHandleToDynam hDynam;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	xAngle=M_ReturnParam_xValue(&stParam);

	hDynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
	if (hDynam)
	{
		p_stDynamics = fn_p_stDynamGetDynamics(hDynam);
		if (p_stDynamics)
		{

			switch(eProcedureId)
			{
				case eProc_Turn:
					xAngle=MTH_M_xDegToRad(xAngle);
					xAngle =MTH_M_xMul(xAngle,MTH_M_xMul(MTH_M_xLongToReal(g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime),MTH_M_xConstFloatToReal(0.001f)));
					MEC_vTurnAroundZAxis ( p_stDynamics,xAngle );
				break;
				case eProc_Turn2:
					xAngle=MTH_M_xDegToRad(xAngle);
					MEC_vTurnAroundZAxis ( p_stDynamics,xAngle );
				break;
			default:
				break;
			}
		}
	}

	return(p_stTree);
}

/* 0x004698A0 */
tdstNodeInterpret *__cdecl fn_p_stCustomBitsProc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
  HIE_tdxHandleToSuperObject hNewSuperObjPerso;
  unsigned long ulCurrentBits;
	MS_tdxHandleToStandardGame hStdGame;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hStdGame = M_GetMSHandle(hNewSuperObjPerso,StandardGame);

  ulCurrentBits = fn_ulStandardGameGetCustomBits(hStdGame);

  M_EvalNextParameter(&stParam);
  switch ( eProcedureId )
  {
  case eProc_ChangeOneCustomBit:
	{
	  unsigned long ulMask = (1 << (M_GetSetParam_lValue(&stParam) - 1));
	  SAF_M_AssertWithMsg((ulMask & C_ulUnchangableCustomBits) == 0, "Tentative de modification d'un CustomBit en lecture seule");

	  M_EvalNextParameter(&stParam);
	  if ( M_GetSetParam_lValue(&stParam) )
		ulCurrentBits |= ulMask;
	  else
		ulCurrentBits &= ~ulMask;

	  fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);
	}
	break;

  case eProc_ChangeManyCustomBits:
	{
	  unsigned long ulBitMask, ulNewBits;

	  ulBitMask = M_GetSetParam_lValue(&stParam);
	  SAF_M_AssertWithMsg((ulBitMask & C_ulUnchangableCustomBits) == 0, "Tentative de modification d'un CustomBit en lecture seule");

	  M_EvalNextParameter(&stParam);
	  ulNewBits = M_GetSetParam_lValue(&stParam);

	  ulCurrentBits &= ~ulBitMask;

	  ulNewBits &= ulBitMask;

	  ulCurrentBits |= ulNewBits;

	  fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);
	}
	break;

	default:
		break;
  }
  return p_stTree;
}

extern void GAM_fn_vWriteStringInUbiIniFile( char *_szKey, char *_szID, char *_szBuffer );

/* 0x00469960 */
tdstNodeInterpret *__cdecl fn_p_stStringProc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam stParam;
    enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
    char                 *pszString     = NULL;
    short                 wStringLength  = 0;
    short                 wAffectedPos;

    M_EvalNextParameter(&stParam);

    if (eProcedureId != eProc_ChangeLanguage)
    {
        pszString = (char *)fn_szGetStringFromTextOrStringParam(&stParam);

        if(pszString)
            wStringLength = strlen(pszString);

        M_EvalNextParameter(&stParam);
    }
    wAffectedPos = M_GetSetParam_lValue(&stParam);

    switch (eProcedureId)
    {
    case eProc_ChangeLanguage:
        SAF_M_AssertWithMsg(wAffectedPos >= 0 && wAffectedPos < FON_fn_uwGetNumberOfAvailableLanguages(), "Langue non disponible");
        g_stEngineStructure.ucCurrentLanguage = (unsigned char) wAffectedPos;
        GAM_fn_vWriteStringInUbiIniFile(
            "RAYMAN2", "Language",
            ((tdstLanguageStructure *)g_stEngineStructure.p_stLanguageTable)[M_GetSetParam_ucValue(&stParam)].szLanguageCode);
        GAM_fn_vLanguageChosen();
        break;

    case eProc_StringAddChar:
    case eProc_StringReplaceChar:
        if (wAffectedPos >= 0 && wAffectedPos < wStringLength)
        {
            short wNewCharacter;

            M_EvalNextParameter(&stParam);
            wNewCharacter =  M_GetSetParam_lValue(&stParam);
            pszString += wAffectedPos;
            if (eProcedureId == eProc_StringAddChar)
                memmove(pszString + 1, pszString,
                        (size_t)(wStringLength - wAffectedPos) + 1);
            *pszString = (char)wNewCharacter;
        }
        break;

    case eProc_StringRemoveChar:
        if (wAffectedPos >= 0 && wAffectedPos < wStringLength)
        {
            pszString += wAffectedPos;

            memmove(pszString, pszString + 1, wStringLength - wAffectedPos);
        }
        break;

    default:
        break;
    }
    return p_stTree;
}

/* 0x00469AC0 */
tdstNodeInterpret *__cdecl fn_p_stIntToText(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	char* pszString;
	int iValue;

	M_EvalNextParameter(&stParam);
	pszString = (char *)fn_szGetStringFromTextOrStringParam(&stParam);

	M_EvalNextParameter(&stParam);
	iValue = M_ReturnParam_lValue (&stParam);

	sprintf(pszString, "%d", iValue);

	return(p_stTree);
}

/* 0x00469B30 */
tdstNodeInterpret *__cdecl fn_p_stCollideCommunicationProc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
  HIE_tdxHandleToSuperObject hNewSuperObjPerso = p_SuperObjPerso;
  MS_tdxHandleToCollSet hCollSet;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	unsigned char ucPriority;
	short wIndex = -1;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);
  hCollSet = M_GetMSHandle(hNewSuperObjPerso,CollSet);

  M_EvalNextParameter(&stParam);
	ucPriority = M_GetSetParam_lValue(&stParam);

  M_EvalNextParameter(&stParam);
	switch ( eProcedureId )
	{
	case eProc_SetColliderType:

		break;

	case eProc_SetColliderVector:
	case eProc_SetColliderReal:

		wIndex = M_GetSetParam_wValue(&stParam);
		M_EvalNextParameter(&stParam);
		break;

	default:
		return p_stTree;
		break;
	}

	if ( hCollSet && ucPriority >= fn_ucCollSetGetColliderPriority(hCollSet) )
	{

		fn_vCollSetSetColliderPriority(hCollSet, ucPriority);
		switch ( eProcedureId )
		{
		case eProc_SetColliderType:
			fn_vCollSetSetColliderType(hCollSet, M_GetSetParam_cValue(&stParam));
			break;

		case eProc_SetColliderVector:
			SAF_M_AssertWithMsg((wIndex >= 0) && (wIndex < C_wCollsetNbCollisionVectors), "L'index du vecteur specifie n'existe pas!");
			fn_vCollSetSetColliderVector(hCollSet, wIndex, &M_GetSetParam_stVertexValue(&stParam));
			break;

		case eProc_SetColliderReal:
			SAF_M_AssertWithMsg((wIndex >= 0) && (wIndex < C_wCollsetNbCollisionReals), "L'index du reel specifie n'existe pas!");

			fn_vCollSetSetColliderReal(hCollSet, wIndex, M_ReturnParam_xValue(&stParam));
			break;

		default:
			break;
		}
	}
	return p_stTree;
}

/* 0x00469C70 */
void __cdecl fn_vUpdateSuperObjectAfter3DChanges(
    HIE_tdxHandleToSuperObject _p_SuperObj, POS_tdstCompletePosition *_hGLobalMovedMatrix,
    MTH3D_tdstVector *_p_stNewPosition, ACP_tdxBool _bIsAnActor)
{

    HIE_fn_vComputeNewRelativeMatrix(_p_SuperObj);

    if (_bIsAnActor)
    {

        if ( _hGLobalMovedMatrix && M_GetMSHandle(_p_SuperObj, Dynam) )
        {
            MEC_vImposeRotationMatrix(
                fn_p_stDynamGetDynamics(M_GetMSHandle(_p_SuperObj, Dynam)),
                _hGLobalMovedMatrix
            );
        }
    }
}
/* 0x00469CB0 */
tdstNodeInterpret *__cdecl fn_p_st3DProc_ForReorientation(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	HIE_tdxHandleToSuperObject hNewSuperObjPerso = p_SuperObjPerso, hChannelSuperObject = NULL, hCharSO = p_SuperObjPerso;
	POS_tdstCompletePosition *hGLobalMovedMatrix;
	unsigned char uwChannel = C_ucUnknownChannel, uwSecondaryMode = 0;
	MTH3D_tdstVector stImposedAxis, stProposedAxis, stGlobalTranslation, stInducedTranslation = { 0 };
	ACP_tdxBool bTranslationChanged = 0, bGlobalVectors = 1;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);
	hCharSO = hNewSuperObjPerso;

	switch ( eProcedureId )
	{
	case eProc_SetFullModuleOrientation:
	case eProc_SetFullModuleOrientationWithOffset:

		M_EvalNextParameter(&stParam);
		uwChannel = M_GetSetParam_lModuleValue(&stParam);
		if ( uwChannel == C_ucUnknownChannel )
		{

			return fn_p_stSwapNextParameter(p_stTree);
			break;
		}
		hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso,3dData)), uwChannel);

		M_EvalNextParameter(&stParam);
		bGlobalVectors = M_GetSetParam_lValue(&stParam);

		bTranslationChanged |= (eProcedureId == eProc_SetFullModuleOrientationWithOffset);

	case eProc_SetFullPersoOrientation:
	case eProc_SetFullPersoOrientationWithOffset:

		M_EvalNextParameter(&stParam);
		stImposedAxis = M_GetSetParam_stVectorValue(&stParam);
		M_EvalNextParameter(&stParam);
		stProposedAxis = M_GetSetParam_stVectorValue(&stParam);

		M_EvalNextParameter(&stParam);
		uwSecondaryMode = M_GetSetParam_uwValue(&stParam);

		bTranslationChanged |= (eProcedureId == eProc_SetFullPersoOrientationWithOffset);
		if ( bTranslationChanged )
		{
			M_EvalNextParameter(&stParam);
			stGlobalTranslation = M_GetSetParam_stVectorValue(&stParam);
		}
		break;

	default:
		return p_stTree;
		break;
	}

	if ( uwChannel != C_ucUnknownChannel )
	{
		if ( !bGlobalVectors )
		{

			POS_tdstCompletePosition *hPersoGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);

			POS_fn_vMulMatrixVector(&stImposedAxis, hPersoGlobalMatrix, &stImposedAxis);
			POS_fn_vMulMatrixVector(&stProposedAxis, hPersoGlobalMatrix, &stProposedAxis);
		}

		if ( hChannelSuperObject )
		{

		SAF_M_AssertWithMsg( (fn_ulStandardGameGetCustomBitsSO(hNewSuperObjPerso) & GAM_C_CustBitNeedModuleMatrices) &&
							HIE_fn_bIsGlobalMatrixValid(hNewSuperObjPerso)
							,"Use of Module Global Matrix without the custom bit 2 (need module matrice)\n"
							"You must set this CustomBit to TRUE if you want to use this function");

			hNewSuperObjPerso = hChannelSuperObject;
		}

	}

	hGLobalMovedMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);

	if ( bTranslationChanged )
	{

		POS_fn_vMulMatrixVector(&stInducedTranslation, hGLobalMovedMatrix, &stGlobalTranslation);
	}

	{
		MTH3D_tdstVector stI, stJ, stK, stTmp;

		POS_fn_vGetRotationMatrix(hGLobalMovedMatrix, &stI, &stJ, &stK);
		if ( MTH3D_M_bIsNullVector(&stImposedAxis) )
		{
			switch ( uwSecondaryMode )
			{
			default:
				break;

			case 0:
			case 1:
				stImposedAxis = stJ;
				break;

			case 2:
			case 3:
				stImposedAxis = stK;
				break;

			case 4:
			case 5:
				stImposedAxis = stI;
				break;
			}
		}
		else
		{
			MTH3D_M_vNormalizeVector(&stImposedAxis, &stImposedAxis);
			if  ( (uwSecondaryMode == 0) || (uwSecondaryMode == 1) )
			{

				MTH3D_M_vNegVector(&stImposedAxis, &stImposedAxis);
			}
		}

		if ( MTH3D_M_bIsNullVector(&stProposedAxis) )
		{
			switch ( uwSecondaryMode )
			{
			default:
				break;

			case 0:
			case 4:
				stProposedAxis = stK;
				break;

			case 1:
			case 3:
				stProposedAxis = stI;
				break;

			case 2:
			case 5:
				stProposedAxis = stJ;
				break;
			}
		}
		else
		{
			MTH3D_M_vNormalizeVector(&stProposedAxis, &stProposedAxis);
			if  ( (uwSecondaryMode == 2) || (uwSecondaryMode == 5) )
			{

				MTH3D_M_vNegVector(&stProposedAxis, &stProposedAxis);
			}
		}

		switch ( uwSecondaryMode )
		{
		default:
			break;

		case 5:

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stTmp, &stImposedAxis, &stProposedAxis);
			if ( !MTH3D_M_bIsNullVector(&stTmp) )
			{
				MTH3D_M_vNormalizeVector(&stK, &stTmp);
			}

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stJ, &stK, &stImposedAxis);

			break;

		case 4:

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stTmp, &stProposedAxis, &stImposedAxis);
			if ( !MTH3D_M_bIsNullVector(&stTmp) )
			{
				MTH3D_M_vNormalizeVector(&stJ, &stTmp);
			}

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stK, &stImposedAxis, &stJ);

			break;

		case 3:

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stTmp, &stImposedAxis, &stProposedAxis);
			if ( !MTH3D_M_bIsNullVector(&stTmp) )
			{
				MTH3D_M_vNormalizeVector(&stJ, &stTmp);
			}

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stI, &stJ, &stImposedAxis);

			break;

		case 2:

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stTmp, &stProposedAxis, &stImposedAxis);
			if ( !MTH3D_M_bIsNullVector(&stTmp) )
			{
				MTH3D_M_vNormalizeVector(&stI, &stTmp);
			}

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stJ, &stImposedAxis, &stI);

			break;

		case 1:

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stTmp, &stProposedAxis, &stImposedAxis);
			if ( !MTH3D_M_bIsNullVector(&stTmp) )
			{
				MTH3D_M_vNormalizeVector(&stK, &stTmp);
			}

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stI, &stImposedAxis, &stK);

			break;

		case 0:

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stTmp, &stImposedAxis, &stProposedAxis);
			if ( !MTH3D_M_bIsNullVector(&stTmp) )
			{
				MTH3D_M_vNormalizeVector(&stI, &stTmp);
			}

			MTH3D_M_vCrossProductVectorWithoutBuffer(&stK, &stI, &stImposedAxis);

			break;
		}

		if ( uwSecondaryMode < 2 )
		{
			POS_fn_vSetRotationMatrix(hGLobalMovedMatrix, &stI, &stImposedAxis, &stK);
		}
		else if ( uwSecondaryMode < 4 )
		{
			POS_fn_vSetRotationMatrix(hGLobalMovedMatrix, &stI, &stJ, &stImposedAxis);
		}
		else
		{
			POS_fn_vSetRotationMatrix(hGLobalMovedMatrix, &stImposedAxis, &stJ, &stK);
		}
		if ( bTranslationChanged )
		{

			POS_fn_vMulMatrixVector(&stTmp, hGLobalMovedMatrix, &stGlobalTranslation);

			MTH3D_M_vSubVector(&stInducedTranslation, &stInducedTranslation, &stTmp);

			POS_fn_vGetTranslationVector(hGLobalMovedMatrix, &stGlobalTranslation);
			MTH3D_M_vAddVector(&stGlobalTranslation, &stGlobalTranslation, &stInducedTranslation);
			POS_fn_vSetTranslationVector(hGLobalMovedMatrix, &stGlobalTranslation);
		}
	}
	fn_vUpdateSuperObjectAfter3DChanges(
		hNewSuperObjPerso,
		hGLobalMovedMatrix,
		bTranslationChanged ? &stGlobalTranslation : NULL,
		(ACP_tdxBool) (uwChannel == C_ucUnknownChannel)
		);

	if (uwChannel != C_ucUnknownChannel)
	{

		fn_v3dDataSetAnimMatrixHasChanged(M_GetMSHandle(hCharSO,3dData));
	}

	return p_stTree;
}

tdstNodeInterpret *__cdecl fn_p_stChangePersoHorizSighting(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam				stParam;
    MTH3D_tdstVector			stSightVector;
    MTH3D_tdstVector			stXvect,stZvect;
    MTH3D_tdstVector			*p_stTmpV0,*p_stTmpV1,*p_stTmpV2;
    POS_tdxHandleToPosition		hGlobalMatrix,hLocalMatrix;
    MS_tdxHandleToDynam hDynam;

    enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
    unsigned long ulCustomBits ;

    HIE_tdxHandleToSuperObject hNewSuperObjPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId), p_SuperObjPerso, &hNewSuperObjPerso);

    M_EvalNextParameter(&stParam);
    stSightVector = M_GetSetParam_stVectorValue(&stParam);

    hGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);
    hLocalMatrix  = HIE_fn_hGetSuperObjectMatrix(hNewSuperObjPerso);
    hDynam        = M_GetMSHandle(hNewSuperObjPerso,Dynam);

    stSightVector.xZ = MTH_C_ZERO;

    if ( MTH3D_M_bIsNullVector ( & stSightVector ) )
    {

        POS_fn_vGetRotationVector ( HIE_fn_hGetSuperObjectGlobalMatrix ( hNewSuperObjPerso ) , & p_stTmpV0 , & p_stTmpV1 , & p_stTmpV2 );
        MTH3D_M_vNegVector ( &stSightVector , p_stTmpV1 ) ;
        stSightVector.xZ = MTH_C_ZERO ;

        if ( MTH3D_M_bIsNullVector ( & stSightVector ) )
        {
            stSightVector = *p_stTmpV2;
        }
    }

        /* the retail compiler keeps the sum of squares on the x87 stack (53 bits) and rounds it
         * once, at the float argument of the table function (MTH/MTH_def.h; docs/DEVIATIONS.md 54) */
        MTH3D_M_vMulScalarVector(&stSightVector, MTH_fn_fInvSquareRootOpt((MTH_tdxReal)( (double)stSightVector.xX * stSightVector.xX
            + (double)stSightVector.xY * stSightVector.xY + (double)stSightVector.xZ * stSightVector.xZ )), &stSightVector);

    stXvect.xZ = MTH_C_ZERO;
    MTH3D_M_vSetBaseKVector(&stZvect);

    stXvect.xY = stSightVector.xX;
    stSightVector.xX = MTH_M_xNeg(stSightVector.xX);
    stSightVector.xY = MTH_M_xNeg(stSightVector.xY);
    stXvect.xX = stSightVector.xY;

    POS_fn_vSetRotationMatrix(hGlobalMatrix, &stXvect, &stSightVector, &stZvect);

    HIE_fn_vValidateGlobalMatrix(hNewSuperObjPerso);

    if (HIE_M_xGetSuperObjectMember(HIE_M_hGetSuperObjectFather(hNewSuperObjPerso), ulTypeOfLinkedObject) & HIE_C_ulActor)
        {

            HIE_fn_vComputeNewRelativeMatrix ( hNewSuperObjPerso ) ;
        }
    else
        POS_fn_vSetRotationMatrix(hLocalMatrix, &stXvect, &stSightVector, &stZvect);

    if (((ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hNewSuperObjPerso)) & GAM_C_CustBitNeedModuleMatrices)
        && (!hDynam || (ulCustomBits & GAM_C_CustBitNoMechanic)))
        {

            HIE_fn_vRefreshHierarchy ( hNewSuperObjPerso ) ;
        }
        if ( hDynam )
        {
            MEC_vImposeRotationVector ( fn_p_stDynamGetDynamics ( hDynam ) ,&stXvect , &stSightVector , &stZvect ) ;
        }
    return p_stTree;
}

/* 0x0046AB20 */
tdstNodeInterpret *__cdecl fn_p_st3DProc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	HIE_tdxHandleToSuperObject hNewSuperObjPerso = p_SuperObjPerso, hChannelSuperObject = NULL, hCharSO = p_SuperObjPerso;

	POS_tdstCompletePosition stPersoToWorldMatrix, *hGLobalMovedMatrix, *hPersoGlobalMatrix = NULL;
	MTH3D_tdstVector stPositionToReach, stTempVector = { 0 }, stGlobalTranslation;
	ACP_tdxBool bGlobalAxis = 0, bTranslationChanged = 0, bRotationChanged = 0, bScaleChanged = 0;
	unsigned char ucChannel = C_ucUnknownChannel;
	MTH_tdxReal xAngle = MTH_C_ZERO;
	MS_tdxHandleToDynam hDynam;
	unsigned long ulCustomBits;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hCharSO = hNewSuperObjPerso;

	hPersoGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);
	hDynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

	M_EvalNextParameter(&stParam);

	switch ( eProcedureId )
	{
	case eProc_RotateModuleAroundVectorWithOffset:
		ucChannel = M_GetSetParam_lModuleValue(&stParam);
		if ( ucChannel == C_ucUnknownChannel )
		{
			return fn_p_stSwapNextParameter(p_stTree);
			break;
		}
		hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso,3dData)), ucChannel);

		M_EvalNextParameter(&stParam);

	case eProc_RotatePersoAroundVectorWithOffset:

		stPositionToReach = M_GetSetParam_stVectorValue(&stParam);

		M_EvalNextParameter(&stParam);
		xAngle = M_ReturnParam_xValue(&stParam);
		xAngle = MTH_M_xNeg(MTH_M_xDegToRad(xAngle));

		M_EvalNextParameter(&stParam);
		stGlobalTranslation = M_GetSetParam_stVectorValue(&stParam);

		bRotationChanged = 1;
		bGlobalAxis = 1;
		bTranslationChanged = 1;
		break;

	case eProc_RotateModuleAroundVector:
		ucChannel = M_GetSetParam_lModuleValue(&stParam);
		if ( ucChannel == C_ucUnknownChannel )
		{
			return fn_p_stSwapNextParameter(p_stTree);
			break;
		}
		hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso,3dData)), ucChannel);

		M_EvalNextParameter(&stParam);

	case eProc_RotatePersoAroundVector:

		stPositionToReach = M_GetSetParam_stVectorValue(&stParam);

		M_EvalNextParameter(&stParam);
		xAngle = M_ReturnParam_xValue(&stParam);
		xAngle = -MTH_M_xDegToRad(xAngle);

		bRotationChanged = 1;
		bGlobalAxis = 1;
		break;

	case eProc_SetPersoAtModulePosition:
		{

			p_SuperObjPerso	= M_GetSetParam_p_stSupObjValue(&stParam);
			SAF_M_AssertWithMsg(p_SuperObjPerso, "l'acteur specifie est nul");

			if ( p_SuperObjPerso == hNewSuperObjPerso )
			{
				return fn_p_stSwapNextParameter(p_stTree);
				break;
			}

			M_EvalNextParameter(&stParam);
			ucChannel = M_GetSetParam_lModuleValue(&stParam);
			if ( ucChannel == C_ucUnknownChannel )
			{
				return fn_p_stSwapNextParameter(p_stTree);
				break;
			}

			hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(p_SuperObjPerso,3dData)), ucChannel);

			if ( !hChannelSuperObject )
			{
				return fn_p_stSwapNextParameter(p_stTree);
				break;
			}

			ucChannel = C_ucUnknownChannel;

			bTranslationChanged = 1;
			bRotationChanged = 1;
			bGlobalAxis = 1;
		}
		break;

	case eProc_ZoomModule:

		ucChannel = M_GetSetParam_lModuleValue(&stParam);
		if ( ucChannel == C_ucUnknownChannel )
		{
			return fn_p_stSwapNextParameter(p_stTree);
			break;
		}

		hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso,3dData)), ucChannel);

		M_EvalNextParameter(&stParam);

	case eProc_ZoomPerso:

		stPositionToReach = M_GetSetParam_stVectorValue(&stParam);

		bGlobalAxis = 1;
		break;

	case eProc_RotateModuleAroundXwithOffset:
	case eProc_RotateModuleAroundYwithOffset:
	case eProc_RotateModuleAroundZwithOffset:

		ucChannel = M_GetSetParam_lModuleValue(&stParam);
		if ( ucChannel == C_ucUnknownChannel )
		{
			return fn_p_stSwapNextParameter(p_stTree);
			break;
		}

		hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso,3dData)), ucChannel);

		M_EvalNextParameter(&stParam);

	case eProc_RotatePersoAroundXwithOffset:
	case eProc_RotatePersoAroundYwithOffset:
	case eProc_RotatePersoAroundZwithOffset:

		xAngle = M_ReturnParam_xValue(&stParam);
		xAngle = MTH_M_xDegToRad(xAngle);

		M_EvalNextParameter(&stParam);
		stPositionToReach = M_GetSetParam_stVectorValue(&stParam);

		bTranslationChanged = 1;
		bRotationChanged = 1;

		bGlobalAxis = 1;
		break;

	case eProc_RotateModuleAroundX:
	case eProc_RotateModuleAroundY:
	case eProc_RotateModuleAroundZ:

		ucChannel = M_GetSetParam_lModuleValue(&stParam);
		if ( ucChannel == C_ucUnknownChannel )
		{
			return fn_p_stSwapNextParameter(p_stTree);
			break;
		}

		hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso,3dData)), ucChannel);

		M_EvalNextParameter(&stParam);

	case eProc_RotatePersoAroundX:
	case eProc_RotatePersoAroundY:
	case eProc_RotatePersoAroundZ:

		xAngle = M_ReturnParam_xValue(&stParam);
		xAngle = MTH_M_xDegToRad(xAngle);

		bRotationChanged = 1;

		bGlobalAxis = 1;
		break;

	case eProc_SetPersoAbsolutePosition:
		stPositionToReach = M_GetSetParam_stVectorValue(&stParam);
		bTranslationChanged = 1;
		bGlobalAxis = 1;
		break;

	case eProc_ChangePersoSightingWithOffset:
	case eProc_ChangePersoAnySighting:
		stPositionToReach = M_GetSetParam_stVectorValue(&stParam);
		if ( eProcedureId == eProc_ChangePersoSightingWithOffset )
		{
			M_EvalNextParameter(&stParam);
			stGlobalTranslation = M_GetSetParam_stVectorValue(&stParam);
			bTranslationChanged = 1;
		}
		bGlobalAxis = 1;
		bRotationChanged = 1;
		break;

	case eProc_RelativeMovePerso:
		stPositionToReach = M_GetSetParam_stVectorValue(&stParam);

		M_EvalNextParameter(&stParam);
		bGlobalAxis = M_GetSetParam_lValue(&stParam);
		bTranslationChanged = 1;
		break;

	case eProc_ChangeModuleSightingWithOffset:
	case eProc_ChangeModuleSighting:
	case eProc_RelativeMoveModule:
	case eProc_SetModuleAbsolutePosition:
		{

			stPositionToReach = M_GetSetParam_stVectorValue(&stParam);

			M_EvalNextParameter(&stParam);
			ucChannel = M_GetSetParam_lModuleValue(&stParam);
			if ( ucChannel == C_ucUnknownChannel )
			{
				return fn_p_stSwapNextParameter(p_stTree);
				break;
			}

			hChannelSuperObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso,3dData)), ucChannel);

			M_EvalNextParameter(&stParam);
			bGlobalAxis = M_GetSetParam_lValue(&stParam);

			if ( eProcedureId == eProc_ChangeModuleSightingWithOffset )
			{
				M_EvalNextParameter(&stParam);
				stGlobalTranslation = M_GetSetParam_stVectorValue(&stParam);
				bTranslationChanged = 1;
			}
		}
		break;

	default:
		return p_stTree;
		break;
	}

	if ( ucChannel != C_ucUnknownChannel )
	{

		if ( !hChannelSuperObject )
			return p_stTree;

		hNewSuperObjPerso = hChannelSuperObject;
	}

	hGLobalMovedMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);

	if ( !bGlobalAxis )
	{

		POS_fn_vCopyMatrix(&stPersoToWorldMatrix, hPersoGlobalMatrix);
	}

	switch ( eProcedureId )
	{
	default:
		break;

		case eProc_RotateModuleAroundVectorWithOffset:

		case eProc_RotatePersoAroundVectorWithOffset:

			POS_fn_vMulMatrixVector(&stTempVector, hGLobalMovedMatrix, &stGlobalTranslation);

		case eProc_RotateModuleAroundVector:
		case eProc_RotatePersoAroundVector:
			SAF_M_AssertWithMsg((! MTH3D_M_bIsNullVector(&stPositionToReach)), "Vecteur NUL pour Rotation")
				MTH3D_M_vNormalizeVector(&stPositionToReach, &stPositionToReach);
			POS_fn_vRotatePositionAroundAxisNoTranslation(hGLobalMovedMatrix, &stPositionToReach, xAngle);

			if ( bTranslationChanged )
			{

				POS_fn_vMulMatrixVector(&stPositionToReach, hGLobalMovedMatrix, &stGlobalTranslation);

				MTH3D_M_vSubVector(&stPositionToReach, &stTempVector, &stPositionToReach);

				goto label_RelativeMovePerso;
			}

			goto label_UpdateRelativeMatrix;

		case eProc_SetPersoAtModulePosition:

			POS_fn_vCopyMatrix(hGLobalMovedMatrix, HIE_fn_hGetSuperObjectGlobalMatrix(hChannelSuperObject));

			goto label_UpdateRelativeMatrix;

		case eProc_ZoomPerso:

			bScaleChanged = 1;

		case eProc_ZoomModule:

			if ( HIE_fn_SO_bHasNoTransformationMatrix(hNewSuperObjPerso) )
			{
				return p_stTree;
				break;
			}

			if ( HIE_fn_SO_bHasZoomInsteadOfScale(hNewSuperObjPerso) )
			{

				MTH3D_M_vSetYofVector(&stPositionToReach, MTH3D_M_xGetXofVector(&stPositionToReach));
				MTH3D_M_vSetZofVector(&stPositionToReach, MTH3D_M_xGetXofVector(&stPositionToReach));
			}
			SAF_M_AssertWithMsg(
				(MTH_M_bDifferentZero(stPositionToReach.xX) && MTH_M_bDifferentZero(stPositionToReach.xY) && MTH_M_bDifferentZero(stPositionToReach.xZ)),
				"un facteur de zoom nul n'est pas autorise"
				);

			if ( (ucChannel != C_ucUnknownChannel) || !hDynam )
			{
				MTH3D_tdstVector stV1, stV2, stV3;

				MTH3D_M_vSetVectorElements(&stV1, MTH3D_M_xGetXofVector(&stPositionToReach), MTH_C_ZERO, MTH_C_ZERO);
				MTH3D_M_vSetVectorElements(&stV2, MTH_C_ZERO, MTH3D_M_xGetYofVector(&stPositionToReach), MTH_C_ZERO);
				MTH3D_M_vSetVectorElements(&stV3, MTH_C_ZERO, MTH_C_ZERO, MTH3D_M_xGetZofVector(&stPositionToReach));

				POS_fn_vSetScaleMatrix(hGLobalMovedMatrix, &stV1, &stV2, &stV3);
			}

			goto label_UpdateRelativeMatrix;

		case eProc_RotateModuleAroundXwithOffset:
		case eProc_RotateModuleAroundYwithOffset:
		case eProc_RotateModuleAroundZwithOffset:
		case eProc_RotatePersoAroundXwithOffset:
		case eProc_RotatePersoAroundYwithOffset:
		case eProc_RotatePersoAroundZwithOffset:

			POS_fn_vMulMatrixVector(&stTempVector, hGLobalMovedMatrix, &stPositionToReach);

		case eProc_RotateModuleAroundX:
		case eProc_RotateModuleAroundY:
		case eProc_RotateModuleAroundZ:
		case eProc_RotatePersoAroundX:
		case eProc_RotatePersoAroundY:
		case eProc_RotatePersoAroundZ:
			{

				MTH3D_tdstVector stV1, stV2, stV3;
				MTH_tdxReal xCos = MTH_M_xCos(xAngle);
				MTH_tdxReal xSin = MTH_M_xSin(xAngle);

				switch ( eProcedureId )
				{
				case eProc_RotateModuleAroundXwithOffset:
				case eProc_RotatePersoAroundXwithOffset:
				case eProc_RotateModuleAroundX:
				case eProc_RotatePersoAroundX:
					MTH3D_M_vSetVectorElements(&stV1, MTH_C_ONE, MTH_C_ZERO, MTH_C_ZERO);
					MTH3D_M_vSetVectorElements(&stV2, MTH_C_ZERO, xCos, xSin);
					MTH3D_M_vSetVectorElements(&stV3, MTH_C_ZERO, -xSin, xCos);
					break;

				case eProc_RotateModuleAroundY:
				case eProc_RotatePersoAroundY:
				case eProc_RotateModuleAroundYwithOffset:
				case eProc_RotatePersoAroundYwithOffset:
					MTH3D_M_vSetVectorElements(&stV1, xCos, MTH_C_ZERO, xSin);
					MTH3D_M_vSetVectorElements(&stV2, MTH_C_ZERO, MTH_C_ONE, MTH_C_ZERO);
					MTH3D_M_vSetVectorElements(&stV3, -xSin, MTH_C_ZERO, xCos);
					break;

				case eProc_RotateModuleAroundZ:
				case eProc_RotatePersoAroundZ:
				case eProc_RotateModuleAroundZwithOffset:
				case eProc_RotatePersoAroundZwithOffset:
					MTH3D_M_vSetVectorElements(&stV1, xCos, xSin, MTH_C_ZERO);
					MTH3D_M_vSetVectorElements(&stV2, -xSin, xCos, MTH_C_ZERO);
					MTH3D_M_vSetVectorElements(&stV3, MTH_C_ZERO, MTH_C_ZERO, MTH_C_ONE);
					break;

				default:
					break;
				}

				POS_fn_vRotateVector(&stV1, hGLobalMovedMatrix, &stV1);
				POS_fn_vRotateVector(&stV2, hGLobalMovedMatrix, &stV2);
				POS_fn_vRotateVector(&stV3, hGLobalMovedMatrix, &stV3);

				POS_fn_vSetRotationMatrix(hGLobalMovedMatrix, &stV1, &stV2, &stV3);

				if ( bTranslationChanged )
				{

					POS_fn_vMulMatrixVector(&stPositionToReach, hGLobalMovedMatrix, &stPositionToReach);

					MTH3D_M_vSubVector(&stPositionToReach, &stTempVector, &stPositionToReach);

					goto label_RelativeMovePerso;
				}
			}

			goto label_UpdateRelativeMatrix;

		case eProc_ChangePersoSightingWithOffset:
		case eProc_ChangeModuleSightingWithOffset:

			POS_fn_vMulMatrixVector(&M_GetSetParam_stVertexValue(&stParam), hGLobalMovedMatrix, &stGlobalTranslation);

		case eProc_ChangePersoAnySighting:
		case eProc_ChangeModuleSighting:
			{
				MTH3D_tdstVector stI, stJ, stK;
				unsigned char b_ucKisUp, b_ucIisLeft;
				POS_fn_vGetRotationMatrix(hGLobalMovedMatrix, &stI, &stTempVector, &stK);

				if ( MTH3D_M_bIsNullVector(&stPositionToReach) )
					stJ = stTempVector;
				else
				{

					MTH3D_M_vNegVector(&stPositionToReach, &stPositionToReach);

					if ( !bGlobalAxis )
						POS_fn_vMulMatrixVector(&stPositionToReach, &stPersoToWorldMatrix, &stPositionToReach);

					MTH3D_M_vNormalizeVector(&stJ, &stPositionToReach);
				}

				/* 0x0049CBF4 */
				if (MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetXofVector(&stJ), MTH_M_xConstFloatToReal(0.001f)) &&
					MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetYofVector(&stJ), MTH_M_xConstFloatToReal(0.001f)))
				{

					if (MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetXofVector(&stTempVector), MTH_M_xConstFloatToReal(0.001f)) &&
						MTH_M_bIsNullWithEpsilon(MTH3D_M_xGetYofVector(&stTempVector), MTH_M_xConstFloatToReal(0.001f)))

						stTempVector = stK;

				}
				else
				{

					MTH3D_M_vSetVectorElements(&stTempVector, MTH_M_xNeg(MTH3D_M_xGetXofVector(&stJ)), MTH_M_xNeg(MTH3D_M_xGetYofVector(&stJ)), MTH_M_xSub(MTH3D_M_xGetZofVector(&stJ), MTH_M_xLongToReal(-2)));
				}

				b_ucKisUp = MTH_M_bGreater(MTH_M_xSign(MTH3D_M_xGetZofVector(&stK)), MTH_C_ZERO);
				b_ucIisLeft = MTH_M_bGreater(MTH_M_xSign(MTH3D_M_xGetXofVector(&stI)), MTH_C_ZERO);

				MTH3D_M_vCrossProductVectorWithoutBuffer(&stI, &stTempVector, &stJ);
				MTH3D_M_vSetZofVector(&stI, MTH_C_ZERO)

				MTH3D_M_vCrossProductVectorWithoutBuffer(&stK, &stI, &stJ);

				if ( MTH_M_bGreater(MTH_M_xSign(MTH3D_M_xGetZofVector(&stK)), MTH_C_ZERO) != b_ucKisUp )
					MTH3D_M_vNegVector(&stK, &stK);

				/* 0x0046B6C0 */
				MTH3D_M_vCrossProductVectorWithoutBuffer(&stI, &stJ, &stK);
				MTH3D_M_vNormalizeVector(&stI, &stI);
				MTH3D_M_vNormalizeVector(&stK, &stK);

				POS_fn_vSetRotationMatrix(hGLobalMovedMatrix, &stI, &stJ, &stK);

				if ( bTranslationChanged )
				{

					POS_fn_vMulMatrixVector(&stGlobalTranslation, hGLobalMovedMatrix, &stGlobalTranslation);

					MTH3D_M_vSubVector(&stPositionToReach, &M_GetSetParam_stVertexValue(&stParam), &stGlobalTranslation);

					goto label_RelativeMovePerso;
				}
			}

			goto label_UpdateRelativeMatrix;

		case eProc_RelativeMoveModule:
		case eProc_RelativeMovePerso:
label_RelativeMovePerso:

			if ( !bGlobalAxis )
				POS_fn_vMulMatrixVector(&stPositionToReach, &stPersoToWorldMatrix, &stPositionToReach);

			POS_fn_vGetTranslationVector(hGLobalMovedMatrix, &stTempVector);
			MTH3D_M_vAddVector(&stPositionToReach, &stPositionToReach, &stTempVector);

			goto label_SetPersoAbsolutePosition;

		case eProc_SetModuleAbsolutePosition:

			if (!bGlobalAxis)

				POS_fn_vMulMatrixVertex(&stPositionToReach, &stPersoToWorldMatrix, &stPositionToReach);

		case eProc_SetPersoAbsolutePosition:
label_SetPersoAbsolutePosition:

			POS_fn_vGetTranslationVector(hGLobalMovedMatrix, &stGlobalTranslation);

			POS_fn_vSetTranslationVector(hGLobalMovedMatrix, &stPositionToReach);

			if
				(
				( (eProcedureId == eProc_SetPersoAbsolutePosition) || (eProcedureId == eProc_RelativeMovePerso) )
				&& hDynam
				)
				MEC_vImposeTranslation(fn_p_stDynamGetDynamics(hDynam),&stPositionToReach);

label_UpdateRelativeMatrix:

		HIE_fn_vValidateGlobalMatrix(hNewSuperObjPerso);

		HIE_fn_vComputeNewRelativeMatrix(hNewSuperObjPerso);

		if ((HIE_fn_ulGetSuperObjectType(hNewSuperObjPerso) != HIE_C_ulActor) ||
			(
				((ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hNewSuperObjPerso)) & GAM_C_CustBitNeedModuleMatrices)
				&&
				(!hDynam || (ulCustomBits & GAM_C_CustBitNoMechanic))
			)
			)
		{
			HIE_fn_vRefreshHierarchy ( hNewSuperObjPerso ) ;
		}

		if ( ( ucChannel == C_ucUnknownChannel ) && hDynam )
		{
			if ( bScaleChanged )
			{
				struct DNM_stDynamics * pstDynamic = fn_p_stDynamGetDynamics ( hDynam ) ;
				if ( pstDynamic )
				{
						DNM_M_vDynamicsSetScale (
							pstDynamic ,
							MTH3D_M_xGetXofVector ( & stPositionToReach ) ,
							MTH3D_M_xGetYofVector ( & stPositionToReach ) ,
							MTH3D_M_xGetZofVector ( & stPositionToReach)
						);
					DNM_M_vDynamicsSetChangeScale ( pstDynamic , TRUE ) ;
				}
			}
			MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(hDynam), hGLobalMovedMatrix);
		}
	}

	if (ucChannel != C_ucUnknownChannel)
	{

		fn_v3dDataSetAnimMatrixHasChanged(M_GetMSHandle(hCharSO,3dData));
	}

	return p_stTree;
}

/* 0x0046BB10 */
tdstNodeInterpret *__cdecl fn_p_stWorldMapProc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	switch ( eProcedureId )
	{
  case eProc_SetGlobalCounter:
		M_EvalNextParameter(&stParam);
		g_stEngineStructure.ucLevelGlobalCounter = M_GetSetParam_ucValue(&stParam);
	break;

	case eProc_GetUsedExitIdentifier:
		{

			unsigned char ucVarId = M_ucVarIdInterpret(p_stTree);
			p_stTree ++;

			if(g_stEngineStructure.xDemoMode)
			{
				g_stEngineStructure.ucPreviousLevel=0;
				M_Full_GetSetParam_Integer(&stParam, g_stEngineStructure.ucPreviousLevel);
			}
			else

			M_Full_GetSetParam_Integer(&stParam, g_stEngineStructure.ucPreviousLevel);

			ucVarId = fn_ucSetDsgVar(ucVarId, 0, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), &stParam);
			ucVarId = M_ucVarIdInterpret(p_stTree);
			p_stTree ++;

			if(g_stEngineStructure.xDemoMode)
			{
				g_stEngineStructure.ucExitIdToQuitPrevLevel=0;
				M_Full_GetSetParam_Integer(&stParam, g_stEngineStructure.ucExitIdToQuitPrevLevel);
			}
			else
			M_Full_GetSetParam_Integer(&stParam, g_stEngineStructure.ucExitIdToQuitPrevLevel);

			ucVarId = fn_ucSetDsgVar(ucVarId, 0, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), &stParam);
		}
		break;

	case eProc_SetUsedExitIdentifier:
		M_EvalNextParameter(&stParam);
		if(!g_stEngineStructure.xDemoMode)
			g_stEngineStructure.ucPreviousLevel = M_GetSetParam_ucValue(&stParam);

		M_EvalNextParameter(&stParam);
		if(!g_stEngineStructure.xDemoMode)
			g_stEngineStructure.ucExitIdToQuitPrevLevel = M_GetSetParam_ucValue(&stParam);
		break;

	default:
		break;
	}
	return p_stTree;
}

/* 0x0046BC60 */
tdstNodeInterpret *__cdecl fn_p_stOptionChangerProc(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);

    M_EvalNextParameter(&stParam);

    switch (eProcedureId)
    {
    case eProc_OptionConfigureKey:
        {
            IPT_tdxHandleToEntryElement IPT_xHandleToChange , IPT_xHandle ;

            IPT_xHandleToChange = ( IPT_tdxHandleToEntryElement ) M_GetSetParam_lValue ( & stParam ) ;
            M_EvalNextParameter ( & stParam ) ;
            IPT_xHandle = ( IPT_tdxHandleToEntryElement ) M_GetSetParam_lValue ( & stParam ) ;
            if ( IPT_fn_bModifyIPTAction ( IPT_xHandleToChange , IPT_xHandle ) != IPT_C_TRUE )
            {
                SAF_M_AssertWithMsg(IPT_C_FALSE, "Input handle non modifiable");
            }
        }
        break;

    case eProc_OptionChangeActionKey:
        {

            IPT_tdxHandleToEntryElement IPT_xHandle = (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam);
            if (IPT_fn_bChangeIPTValue(IPT_xHandle, IPT_C_Exchange) != IPT_C_TRUE)
            {
                SAF_M_AssertWithMsg(IPT_C_FALSE, "Input handle non modifiable");
            }
        }
        break;

    case eProc_OptionChangeDetailsValue:
        fn_vChangeDetailsValue(M_GetSetParam_lValue(&stParam));
        break;

    case eProc_OptionChangeMusicVolume:
        fn_vChangeMusicVolumeValue(M_GetSetParam_lValue(&stParam));
        break;

    case eProc_OptionChangeSfxVolume:
        fn_vChangeFxVolumeValue(M_GetSetParam_lValue(&stParam));
        break;

    default:
        break;
    }
    return p_stTree;
}

/* 0x0046BD40 */
tdstNodeInterpret *__cdecl fn_p_stChangeScreen(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam			stParam;
	unsigned long				ulMode;
	long						lVal1, lVal2, lVal3, lVal4;
	enum tdeProcedureId_		eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	unsigned long				ulChangeScreenPositionInPercent = 0;

	M_EvalNextParameter(&stParam);
	ulMode = M_GetSetParam_lValue(&stParam);

	switch ( eProcedureId )
	{
	case eProc_ChangeScreenClip:
		M_EvalNextParameter(&stParam);
		lVal1 = M_GetSetParam_lValue(&stParam);
		M_EvalNextParameter(&stParam);
		lVal2 = M_GetSetParam_lValue(&stParam);
		M_EvalNextParameter(&stParam);
		lVal3 = M_GetSetParam_lValue(&stParam);
		M_EvalNextParameter(&stParam);
		lVal4 = M_GetSetParam_lValue(&stParam);
		fn_vChangeViewPortPercent(ulMode, 2, 0, 0, lVal1, lVal2, lVal3, lVal4, 0, 0);
		break;

	case eProc_ChangeScreenSize:
		M_EvalNextParameter(&stParam);
		lVal1 = M_GetSetParam_lValue(&stParam);
		M_EvalNextParameter(&stParam);
		lVal2 = M_GetSetParam_lValue(&stParam);

		if(lVal1 < 0) lVal1 = 0;
		if(lVal1 > 100) lVal1 = 100;
		if(lVal2 < 0) lVal2 = 0;
		if(lVal2 > 100) lVal2 = 100;
		fn_vChangeViewPortPercent(ulMode, 1, lVal1, lVal2, 0, 0, 0, 0, 0, 0);
		break;

	case eProc_ChangeScreenPosPercent:
		ulChangeScreenPositionInPercent = 1;

	case eProc_ChangeScreenPos:
		M_EvalNextParameter(&stParam);
		lVal1 = (int) M_GetSetParam_lValue(&stParam);
		M_EvalNextParameter(&stParam);
		lVal2 = (int) M_GetSetParam_lValue(&stParam);
		fn_vChangeViewPortPercent(ulMode, 3 + ulChangeScreenPositionInPercent, 0, 0, 0, 0, 0, 0, (int) lVal1, (int) lVal2);
		break;

	case eProc_ChangeScreenRatio:
		M_EvalNextParameter(&stParam);
		fn_vChangeViewportRatio(ulMode,M_ReturnParam_xValue(&stParam));
		break;

	default:
		break;
	}
	return p_stTree;
}

tdstNodeInterpret *__cdecl fn_p_stFixePositionPerso(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
  tdstGetSetParam				stParam;
  HIE_tdxHandleToSuperObject	hPerso;
  MTH3D_tdstVector				*p_stVector;
  MS_tdxHandleToDynam h_Dynam;
  DNM_tdstDynamics *p_stDynamics ;
  GEO_tdxHandleToMatrix hGlobalMatrix;

  enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

  M_EvalNextParameter( &stParam );
  hPerso = (HIE_tdxHandleToSuperObject) M_GetSetParam_p_stSupObjValue( &stParam );

	SAF_M_AssertWithMsg(hPerso, "le perso specifie est invalide");

  M_EvalNextParameter( &stParam );
  p_stVector = &M_GetSetParam_stVertexValue( &stParam );

  switch(eProcedureId)
  {
	case eProc_FixePositionPerso:
		{
		  h_Dynam = M_GetMSHandle(hPerso,Dynam);

		  if ( h_Dynam )
		  {
			p_stDynamics=fn_p_stDynamGetDynamics(h_Dynam);
			MEC_vInitTranslation( p_stDynamics, hPerso, p_stVector ) ;
		  }
		  else
		  {
			hGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix (hPerso);
			POS_fn_vSetTranslationVector ( hGlobalMatrix, p_stVector );
			HIE_fn_vComputeNewRelativeMatrix (hPerso);
		  }

		  return p_stTree;
			break;
		}

	default:
		{

		  M_AIFatalError(E_uwAIFatalNotValidProcedure);
		  return(p_stTree);
		  break;
		}
  }
}

/* 0x0046BFE0 */
tdstNodeInterpret *__cdecl fn_p_stFixePositionZDx(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;
    HIE_tdxHandleToSuperObject	hPerso;
    MTH3D_tdstVector				*p_stVector,
                                  stVectorMin,
                                  stVectorMax,
                                  stTmpVector;
    ACP_tdxIndex					xMaxPoint,
                                  xMinPoint;
    ACP_tdxHandleOfObject hGeoObj;
    long                  lZoneNumber;
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);

    M_EvalNextParameter(&stParam);
    hPerso = (HIE_tdxHandleToSuperObject) M_GetSetParam_p_stSupObjValue( &stParam );

    M_EvalNextParameter(&stParam);
    lZoneNumber = (long) M_GetSetParam_lZDMIdValue(&stParam);

    M_EvalNextParameter( &stParam );
    p_stVector = &M_GetSetParam_stVertexValue( &stParam );

    switch(eProcedureId)
    {
      case eProc_FixePositionZDM:
            hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdm, (unsigned short)(lZoneNumber-1), hPerso );
            break;

      case eProc_FixePositionZDD:
            hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdd, (unsigned short)(lZoneNumber-1), hPerso );
        break;

    case eProc_FixePositionZDE:
        hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZde, (unsigned short)(lZoneNumber-1), hPerso );
        break;

  default:
      {

        M_AIFatalError(E_uwAIFatalNotValidProcedure);
        return(p_stTree);
        break;
      }
    }

    if (hGeoObj)
    {
        switch (*hGeoObj->d_xListOfElementsTypes)
        {
        case GEO_C_xElementPoints:
        case GEO_C_xElementSpheres:
            {

              GEO_vSetPointOfObject( hGeoObj, p_stVector, 0 );
              GEO_vEndModifyObject2( hGeoObj );
            }
            break;

        case GEO_C_xElementAlignedBoxes:
        case GEO_C_xElementCones:
            {

              GEO_vGetMinMaxPointOfIndexedAlignedBox ( hGeoObj, 0, 0, &xMinPoint, &xMaxPoint );

              GEO_vGetPointOfObject( hGeoObj, &stVectorMin, xMinPoint );
              GEO_vGetPointOfObject( hGeoObj, &stVectorMax, xMaxPoint );

              MTH3D_M_vSubVector( &stTmpVector, p_stVector, &stVectorMin );

              MTH3D_M_vAddVector( &stVectorMin, &stVectorMin, &stTmpVector );
              MTH3D_M_vAddVector( &stVectorMax, &stVectorMax, &stTmpVector );

              GEO_vSetPointOfObject( hGeoObj, &stVectorMin, xMinPoint );
              GEO_vSetPointOfObject( hGeoObj, &stVectorMax, xMaxPoint );

              GEO_vEndModifyObject2( hGeoObj );
            }
            break;
        }
    }
    return p_stTree;
}

/* 0x0046C1D0 */
tdstNodeInterpret *__cdecl fn_p_SetMechanicOption(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stValue);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

	if (!h_Dynam)
	{
		return(p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

	switch (eProcedureId)
	{

	case eProc_SetMechanicAnimation :
		DNM_M_vDynamicsSetAnimation (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicCollide :
		DNM_M_vDynamicsSetCollide (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);

		if (M_GetSetParam_lValue(&stValue))
			DNM_M_vDynamicsSetCollisionTranslation ( pstDynamic, POS_fn_p_stGetTranslationVector(DNM_M_p_stDynamicsGetCurrentMatrix(pstDynamic)) );
		break;

	case eProc_SetMechanicGravity :
		DNM_M_vDynamicsSetGravity (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicTilt :
		DNM_M_vDynamicsSetTilt (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicGi :
		DNM_M_vDynamicsSetGi (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicClimb :
		DNM_M_vDynamicsSetClimb (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicOnGround :
		DNM_M_vDynamicsSetOnGround (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicSpider :
		DNM_M_vDynamicsSetSpider (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicShoot :
		DNM_M_vDynamicsSetShoot (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicSwim :
		DNM_M_vDynamicsSetSwim (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicNeverFall :
		DNM_M_vDynamicsSetNeverFall (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicCollisionControl :
		DNM_M_vDynamicsSetCollisionControl (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicKeepSpeedZ :
		DNM_M_vDynamicsSetKeepWallSpeedZ (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicSpeedLimit :
		DNM_M_vDynamicsSetSpeedLimit (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicInertia :
		DNM_M_vDynamicsSetInertia (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicStream :
		DNM_M_vDynamicsSetStream (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicStickOnPlatform :
		DNM_M_vDynamicsSetStickOnPlatform (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicScale :
		DNM_M_vDynamicsSetScaleOption (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	case eProc_SetMechanicNewMechanic :
		DNM_M_vDynamicsSetDontUseNewMechanic (pstDynamic,(BOOL) M_GetSetParam_lValue(&stValue)?TRUE:FALSE);
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046C640 */
tdstNodeInterpret *__cdecl fn_p_stChangeLigthIntensity(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstEngineObject *hPerso;
	tdstGetSetParam stParam;
	MS_tdxHandleToMSLight h_MSLight = NULL;

	float xStep ;
	GEO_tdxColorValue xR,xG,xB;

	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	M_EvalNextParameter(&stParam);
	hPerso = M_GetSetParam_p_stEngineObjValue(&stParam) ;
	h_MSLight=hPerso->h_MSLight;
	if ( h_MSLight==NULL )
		return(p_stTree);

	if (eProcedureId == eProc_ChangeLightIntensity ) {
			M_EvalNextParameter(&stParam);
			xR = M_GetSetParam_xValue(&stParam) ;
			M_EvalNextParameter(&stParam);
			xG = M_GetSetParam_xValue(&stParam) ;
			M_EvalNextParameter(&stParam);
			xB = M_GetSetParam_xValue(&stParam) ;
			M_EvalNextParameter(&stParam);
			xStep = M_GetSetParam_xValue(&stParam) ;
			fn_vMSLightSetColorRGBA(h_MSLight,(xR*xStep),(xG*xStep),(xB*xStep), MTH_C_ZERO);
	}

	return(p_stTree);
}

extern MTH_tdxReal MEC_g_xBaseCoeff;   /* 0x004B72C4 */

extern MTH_tdxReal MEC_g_xWalkCoeff;   /* 0x004B72C8 */

/* 0x0046C710 */
tdstNodeInterpret *__cdecl fn_p_SetMechanicRealParameter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stValue;
    MTH_tdxReal xValue;
    struct DNM_stDynamics* pstDynamic;
    MS_tdxHandleToDynam h_Dynam;
    HIE_tdxHandleToSuperObject hNewSuperObjPerso;
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

    M_EvalNextParameter(&stValue);
    xValue = M_GetSetParam_xValue (&stValue);

    h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

    if (!h_Dynam)
    {

        return(p_stTree);
    }

    pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

    switch (eProcedureId)
    {

    case eProc_SetMechanicGravityFactor :
        DNM_M_vDynamicsSetGravityFactor (pstDynamic,xValue);
        break;

    case eProc_SetMechanicSlide :
        DNM_M_vDynamicsSetSlide (pstDynamic,xValue);
        break;

    case eProc_SetMechanicRebound :
        DNM_M_vDynamicsSetRebound (pstDynamic,xValue);
        break;

    case eProc_SetMechanicSlopeLimit :
        DNM_M_vDynamicsSetSlopeLimit ( pstDynamic, MTH_M_xTan (MTH_M_xDegToRad (xValue)) );
        break;

    case eProc_SetMechanicInertiaX :
        DNM_M_vDynamicsSetInertiaFactorX (pstDynamic,xValue);
        break;

    case eProc_SetMechanicInertiaY :
        DNM_M_vDynamicsSetInertiaFactorY (pstDynamic,xValue);
        break;

    case eProc_SetMechanicInertiaZ :
        DNM_M_vDynamicsSetInertiaFactorZ (pstDynamic,xValue);
        break;

    case eProc_SetMechanicTiltIntensity :
        DNM_M_vDynamicsSetTiltIntensity (pstDynamic,xValue);
        break;

    case eProc_SetMechanicTiltInertia :
        DNM_M_vDynamicsSetTiltInertia (pstDynamic,xValue);
        break;

    case eProc_SetMechanicTiltOrigin :
        DNM_M_vDynamicsSetTiltOrigin (pstDynamic,xValue);
        break;

    case eProc_SetMechanicStreamPriority :
        DNM_M_vDynamicsSetStreamPriority (pstDynamic,xValue);
        break;

    case eProc_SetMechanicStreamFactor :
        DNM_M_vDynamicsSetStreamFactor (pstDynamic,xValue);
        break;

    case eProc_MecSetSlideFactorX :
        DNM_M_vDynamicsSetSlideFactorX (pstDynamic,xValue);
        break;

    case eProc_MecSetSlideFactorY :
        DNM_M_vDynamicsSetSlideFactorY (pstDynamic,xValue);
        break;

    case eProc_MecSetSlideFactorZ :
        DNM_M_vDynamicsSetSlideFactorZ (pstDynamic,xValue);
        break;

    case eProc_MecSetHangingLimit :
        DNM_M_vDynamicsSetHanging(pstDynamic, TRUE);
        DNM_M_vDynamicsSetCollide (pstDynamic,TRUE);
        DNM_M_vDynamicsSetKeepWallSpeedZ (pstDynamic,TRUE);
        DNM_M_vDynamicsSetCollisionControl (pstDynamic,TRUE);
        DNM_M_vDynamicsSetSlide (pstDynamic,MTH_C_ONE);
        DNM_M_vDynamicsSetRebound (pstDynamic,MTH_C_ZERO);

        DNM_fn_vSetHangingLimit (pstDynamic,xValue);
        break;

    case AI_PC_C_MecSetBaseCoeff : MEC_g_xBaseCoeff = xValue; break;
    case AI_PC_C_MecSetWalkCoeff : MEC_g_xWalkCoeff = xValue; break;

    default:
        break;
    }
    return p_stTree;
}

/* 0x0046C980 */
tdstNodeInterpret *__cdecl fn_p_SetMechanic3RealParameter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	MTH_tdxReal xValue1, xValue2, xValue3;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stValue);
	xValue1 = M_GetSetParam_xValue (&stValue);

	M_EvalNextParameter(&stValue);
	xValue2 = M_GetSetParam_xValue (&stValue);

	M_EvalNextParameter(&stValue);
	xValue3 = M_GetSetParam_xValue (&stValue);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

	if (!h_Dynam)
	{
		return(p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

	switch (eProcedureId)
	{
	case eProc_SetMechanicInertiaXYZ :
		DNM_M_vDynamicsSetInertiaFactorX (pstDynamic,xValue1);
		DNM_M_vDynamicsSetInertiaFactorY (pstDynamic,xValue2);
		DNM_M_vDynamicsSetInertiaFactorZ (pstDynamic,xValue3);
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046CA40 */
tdstNodeInterpret *__cdecl fn_p_SetMechanicVectorParameter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	MTH3D_tdstVector *p_stVector, stVector;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stValue);
	p_stVector = &M_GetSetParam_stVertexValue(&stValue);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

	if (!h_Dynam)
	{
		return(p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

	switch (eProcedureId)
	{
	case eProc_SetMechanicSpeedMax :
		{
			MTH_tdxReal xTmp;

			stVector = *DNM_M_pDynamicsGetMaxSpeed(pstDynamic);

			xTmp = MTH3D_M_xGetXofVector(p_stVector);
			if ( MTH_M_bGreaterZero(xTmp) )
				MTH3D_M_vSetXofVector(&stVector, xTmp);
			xTmp = MTH3D_M_xGetYofVector(p_stVector);
			if ( MTH_M_bGreaterZero(xTmp) )
				MTH3D_M_vSetYofVector(&stVector, xTmp);
			xTmp = MTH3D_M_xGetZofVector(p_stVector);
			if ( MTH_M_bGreaterZero(xTmp) )
				MTH3D_M_vSetZofVector(&stVector, xTmp);

			DNM_M_vDynamicsSetMaxSpeed (pstDynamic,&stVector);
		}
		break;

	case eProc_SetMechanicStreamSpeed :
		DNM_M_vDynamicsSetStreamSpeed (pstDynamic,p_stVector);
		break;

	case eProc_AddMechanicStreamSpeed :
		MTH3D_M_vAddVector ( &stVector, DNM_M_pDynamicsGetStreamSpeed (pstDynamic), p_stVector );
		DNM_M_vDynamicsSetStreamSpeed (pstDynamic,&stVector);
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046CBD0 */
tdstNodeInterpret *__cdecl fn_p_SetMechanicSpeedVector(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	MTH3D_tdstVector *p_stVector;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stValue);
	p_stVector = &M_GetSetParam_stVertexValue(&stValue);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

	if (!h_Dynam)
	{
		return(p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

	switch (eProcedureId)
	{

	case eProc_ProposeSpeed :
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetProposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedZ (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeed (pstDynamic,p_stVector);
		break;

	case eProc_ImposeSpeed :
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetImposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedZ (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeed (pstDynamic,p_stVector);
		break;

	case eProc_AddSpeed :
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetAddSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedZ (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeed (pstDynamic,p_stVector);
		break;

	case eProc_ProposeAbsoluteSpeed :
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetProposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedZ (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeed (pstDynamic,p_stVector);
		break;

	case eProc_ImposeAbsoluteSpeed :
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetImposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedZ (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeed (pstDynamic,p_stVector);
		break;

	case eProc_AddAbsoluteSpeed :
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetAddSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedZ (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeed (pstDynamic,p_stVector);
		break;

	case eProc_MoveLimit :
		DNM_M_vDynamicsSetLimitX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetLimitY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetLimitZ (pstDynamic,TRUE);
		DNM_M_vDynamicsSetLimit (pstDynamic,p_stVector);
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046CE00 */
tdstNodeInterpret *__cdecl fn_p_SetMechanicSpeedReal(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	MTH_tdxReal xValueX, xValueY, xValueZ;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	xValueX = MTH_C_ZERO;
	xValueY = MTH_C_ZERO;
	xValueZ = MTH_C_ZERO;

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

	if (!h_Dynam)
	{
		return(p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

	switch (eProcedureId)
	{

	case eProc_ImposeSpeedX :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetImposeSpeedX (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		break;

	case eProc_ImposeSpeedY :

		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetImposeSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_ImposeSpeedZ :

		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetImposeSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_ImposeSpeedXY :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetImposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_ImposeSpeedXYZ :
		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetImposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_ProposeSpeedX :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetProposeSpeedX (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueX);
		break;

	case eProc_ProposeSpeedY :

		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetProposeSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_ProposeSpeedZ :

		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetProposeSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_ProposeSpeedXY :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetProposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_ProposeSpeedXYZ :
		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetProposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueY);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_ImposeAbsoluteSpeedX :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetImposeSpeedX (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		break;

	case eProc_ImposeAbsoluteSpeedY :

		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetImposeSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_ImposeAbsoluteSpeedZ :

		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetImposeSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_ImposeAbsoluteSpeedXY :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetImposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_ImposeAbsoluteSpeedXYZ :
		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteImposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetImposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetImposeSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_ProposeAbsoluteSpeedX :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetProposeSpeedX (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueX);
		break;

	case eProc_ProposeAbsoluteSpeedY :

		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetProposeSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_ProposeAbsoluteSpeedZ :

		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetProposeSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_ProposeAbsoluteSpeedXY :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetProposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_ProposeAbsoluteSpeedXYZ :
		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteProposeSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetProposeSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetProposeSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueY);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetProposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_AddSpeedX :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetAddSpeedX (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetAddSpeed (pstDynamic),xValueX);
		break;

	case eProc_AddSpeedY :

		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetAddSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetAddSpeed (pstDynamic),xValueY);
		break;

	case eProc_AddSpeedZ :

		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetAddSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetAddSpeed (pstDynamic),xValueZ);
		break;

	case eProc_AddSpeedXY :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetAddSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetAddSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetAddSpeed (pstDynamic),xValueY);
		break;

	case eProc_AddSpeedXYZ :
		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, FALSE );
		DNM_M_vDynamicsSetAddSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetAddSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetAddSpeed (pstDynamic),xValueY);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetAddSpeed (pstDynamic),xValueZ);
		break;

	case eProc_AddAbsoluteSpeedX :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetAddSpeedX (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		break;

	case eProc_AddAbsoluteSpeedY :

		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetAddSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_AddAbsoluteSpeedZ :

		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetAddSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_AddAbsoluteSpeedXY :

		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetAddSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedY (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		break;

	case eProc_AddAbsoluteSpeedXYZ :
		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_bDynamicsSetAbsoluteAddSpeed (pstDynamic, TRUE );
		DNM_M_vDynamicsSetAddSpeedX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetAddSpeedZ (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueY);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetImposeSpeed (pstDynamic),xValueZ);
		break;

	case eProc_MoveLimitX :
		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		DNM_M_vDynamicsSetLimitX (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetLimit (pstDynamic),xValueX);
		break;

	case eProc_MoveLimitY :
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		DNM_M_vDynamicsSetLimitY (pstDynamic,TRUE);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetLimit (pstDynamic),xValueY);
		break;

	case eProc_MoveLimitXYZ :
		M_EvalNextParameter(&stValue);
		xValueX = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueY = M_GetSetParam_xValue (&stValue);
		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_vDynamicsSetLimitX (pstDynamic,TRUE);
		DNM_M_vDynamicsSetLimitY (pstDynamic,TRUE);
		DNM_M_vDynamicsSetLimitZ (pstDynamic,TRUE);
		MTH3D_M_vSetXofVector (DNM_M_pDynamicsGetLimit (pstDynamic),xValueX);
		MTH3D_M_vSetYofVector (DNM_M_pDynamicsGetLimit (pstDynamic),xValueY);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetLimit (pstDynamic),xValueZ);
		break;

	case eProc_MoveLimitZ :
		M_EvalNextParameter(&stValue);
		xValueZ = M_GetSetParam_xValue (&stValue);
		DNM_M_vDynamicsSetLimitZ (pstDynamic,TRUE);
		MTH3D_M_vSetZofVector (DNM_M_pDynamicsGetLimit (pstDynamic),xValueZ);
		break;

	case eProc_StopMoveLimitX:
		DNM_M_vDynamicsSetLimitX (pstDynamic,FALSE);
		break;

	case eProc_StopMoveLimitY:
		DNM_M_vDynamicsSetLimitY (pstDynamic,FALSE);
		break;

	case eProc_StopMoveLimitZ:
		DNM_M_vDynamicsSetLimitZ (pstDynamic,FALSE);
		break;

	case eProc_StopMoveLimitXYZ:
		DNM_M_vDynamicsSetLimitX (pstDynamic,FALSE);
		DNM_M_vDynamicsSetLimitY (pstDynamic,FALSE);
		DNM_M_vDynamicsSetLimitZ (pstDynamic,FALSE);
		break;

	case eProc_MecSetHangingOff:
		DNM_M_vDynamicsSetHanging (pstDynamic,FALSE);
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046D8A0 */
tdstNodeInterpret *__cdecl fn_SPO_p_stChangeFlag(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

	tdstGetSetParam				stValue;
	HIE_tdxHandleToSuperObject	hSPO;
	long						lFlag;
	long						lSet;
	unsigned long				ulFlags;
	unsigned long				ulMask;

	M_EvalNextParameter(&stValue);
	hSPO = M_GetSetParam_SuperObjectValue( &stValue );
	M_EvalNextParameter(&stValue);
	lFlag = M_GetSetParam_lValue( &stValue );
	M_EvalNextParameter(&stValue);
	lSet = M_GetSetParam_lValue( &stValue );

	ulFlags = HIE_fn_SO_ulGetFlags( hSPO );
	ulMask = 1 << lFlag;
	if (lSet)
		ulFlags |= ulMask;
	else
		ulFlags &= ~ulMask;
	HIE_fn_SO_vSetFlags( hSPO, ulFlags);

	return p_stTree;
}

/* 0x0046D920 */
tdstNodeInterpret *__cdecl fn_p_stChangeActorSpoFlag(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

	tdstGetSetParam				stValue;
	long						lFlag;
	long						lSet;
	unsigned long				ulFlags;
	unsigned long				ulMask;
	HIE_tdxHandleToSuperObject  hNewSuperObjPerso;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stValue);
	lFlag = M_GetSetParam_lValue( &stValue );
	M_EvalNextParameter(&stValue);
	lSet = M_GetSetParam_lValue( &stValue );

	ulFlags = HIE_fn_SO_ulGetFlags( hNewSuperObjPerso );
	ulMask = 1 << lFlag;
	if (lSet)
		ulFlags |= ulMask;
	else
		ulFlags &= ~ulMask;
	HIE_fn_SO_vSetFlags( hNewSuperObjPerso, ulFlags);

	return p_stTree;
}

/* 0x0046D9A0 */
tdstNodeInterpret *__cdecl fn_p_PlatformLink(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	HIE_tdxHandleToSuperObject hPlatform;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

	if (!h_Dynam)
	{
		return(p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

	switch (eProcedureId)
	{
	case eProc_SetPlatformLink :
		M_EvalNextParameter( &stValue );
		hPlatform = (HIE_tdxHandleToSuperObject) M_GetSetParam_p_stSupObjValue( &stValue );
		SAF_M_AssertWithMsg(hPlatform, "l'acteur specifie est nul");
		MEC_fn_vForcePlatformLink (pstDynamic,hNewSuperObjPerso,hPlatform);
		break;

	case eProc_FreePlatformLink :
		MEC_fn_vFreePlatformLink (pstDynamic,hNewSuperObjPerso);
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046DA50 */
tdstNodeInterpret *__cdecl fn_p_HierFatherLink(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	HIE_tdxHandleToSuperObject hChildSuperObject;
	HIE_tdxHandleToSuperObject hPlatform;
	tdstList* p_stList;
	int i;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
	if ( h_Dynam )
		pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);
	else
		pstDynamic = NULL;

	switch (eProcedureId)
	{
	case eProc_HierSetFather :
		M_EvalNextParameter( &stValue );

		if ( !M_GetSetParam_p_stEngineObjValue(&stValue) )
		{
			HIE_fn_vChangeFather(hNewSuperObjPerso, HIE_M_hGetSuperObjectFather(hNewSuperObjPerso), fn_bStandardGameIsAPlatform(hNewSuperObjPerso));
		}
		else
		{

			SAF_M_AssertWithMsg(
				!fn_bStandardGameIsAPlatform(hNewSuperObjPerso),
				"Une plateforme ne peut devenir fille d'un autre acteur!"
			);

			hPlatform = (HIE_tdxHandleToSuperObject) M_GetSetParam_p_stSupObjValue( &stValue );
			SAF_M_AssertWithMsg(hPlatform, "l'acteur specifie est nul");

			if ( pstDynamic && MEC_fn_bIsBaseMechanic(pstDynamic) )
			{
				MEC_fn_vForcePlatformLink(pstDynamic,hNewSuperObjPerso,hPlatform);
			}
			else
			{

				HIE_fn_vChangeFather(hNewSuperObjPerso, hPlatform, FALSE);
			}
		}
		break;

	case eProc_HierFreeFather:
		if ( pstDynamic && MEC_fn_bIsBaseMechanic(pstDynamic) )
			MEC_fn_vFreePlatformLink(pstDynamic, hNewSuperObjPerso);
		else
			fn_vReputCharacterSuperObjectAtTheWorld(hNewSuperObjPerso);
		break;

	case eProc_HierListOfSon:
		M_EvalNextParameter(&stValue);
		p_stList=(tdstList *) M_GetSetParam_Dsg_List(&stValue);
		M_ClearList(p_stList);

		if ( M_ucGetMaxSizeOfList(p_stList) > 0 )
		{

			HIE_M_ForEachChildOf (hNewSuperObjPerso,hChildSuperObject,i)
			{
				if (HIE_fn_bIsSuperObjectValid(hChildSuperObject))
				{
					if (HIE_fn_ulGetSuperObjectType(hChildSuperObject) == HIE_C_ulActor)
					{
						fn_vPutInList(p_stList, hChildSuperObject);

						if ( M_ucNbEltInList(p_stList)==M_ucGetMaxSizeOfList(p_stList) )
						{
							return p_stTree;
							break;
						}
					}
				}
			}
		}
		break;

	default:
		break;
	}
	return p_stTree;
}
/* 0x0046DC00 */
tdstNodeInterpret *__cdecl fn_p_SetMechanicListParameter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	tdstList* p_stList;
	MTH3D_tdstVector* p_stVector;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	unsigned long ulMaxList, ulCounter;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	M_EvalNextParameter(&stValue);
	p_stList=(tdstList *) M_GetSetParam_Dsg_List(&stValue);

	M_EvalNextParameter(&stValue);
	p_stVector = &M_GetSetParam_stVertexValue(&stValue);

	switch (eProcedureId)
	{
	case eProc_AddMechanicStreamSpeedList :
		ulMaxList = M_ucNbEltInList (p_stList);
		for (ulCounter = 0; ulCounter < ulMaxList; ulCounter ++)
		{
			HIE_tdxHandleToSuperObject hSuperObject;
			MTH3D_tdstVector stVector;

			hSuperObject = fn_p_stGetPersoInList (p_stList,(unsigned char)ulCounter);
			h_Dynam = M_GetMSHandle(hSuperObject,Dynam);

			if (!h_Dynam)
			{
				return(p_stTree);
				break;
			}

			pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);

			MTH3D_M_vAddVector ( &stVector, DNM_M_pDynamicsGetStreamSpeed (pstDynamic), p_stVector );
			DNM_M_vDynamicsSetStreamSpeed (pstDynamic,&stVector);
		}
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046DCE0 */
tdstNodeInterpret *__cdecl fn_p_stResetLastCollisionActor(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	DNM_tdstReport *p_stDynamReport;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch ( eProcedureId )
	{
	case eProc_ResetLastCollisionActor :
		if (M_GetMSHandle(hNewSuperObjPerso,StandardGame))
			fn_vSuperObjectSetLastCollidedCharacter(hNewSuperObjPerso,NULL);
		break;

	case eProc_ClearCollisionReport :
		if ((p_stDynamReport = fn_pstGetDNMReport(hNewSuperObjPerso)) != NULL )
		{
			DNM_M_ulReportSetSurfaceState ( p_stDynamReport , C_WOT_ulNoObstacle ) ;
		}

	default:
		break;

	}

	return p_stTree;
}

/* 0x0046DD50 */
tdstNodeInterpret *__cdecl fn_p_SetMechanic3Real(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	struct DNM_stDynamics* pstDynamic;
	MS_tdxHandleToDynam h_Dynam;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	MTH_tdxReal xValue1, xValue2, xValue3;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
	if (!h_Dynam)
	{
		return(p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);
	if (!pstDynamic) return p_stTree;

	M_EvalNextParameter(&stValue);
	xValue1 = M_GetSetParam_xValue (&stValue);
	M_EvalNextParameter(&stValue);
	xValue2 = M_GetSetParam_xValue (&stValue);
	M_EvalNextParameter(&stValue);
	xValue3 = M_GetSetParam_xValue (&stValue);

	switch (eProcedureId)
	{

	case eProc_MecSetScale :
		DNM_M_vDynamicsSetScale ( pstDynamic, xValue1, xValue2, xValue3 );
		DNM_M_vDynamicsSetChangeScale ( pstDynamic, TRUE );
		break;

	case eProc_MecSetSlideFactorXYZ :
		DNM_M_vDynamicsSetSlideFactorX ( pstDynamic, xValue1 );
		DNM_M_vDynamicsSetSlideFactorY ( pstDynamic, xValue2 );
		DNM_M_vDynamicsSetSlideFactorZ ( pstDynamic, xValue3 );
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046DE50 */
tdstNodeInterpret *__cdecl fn_p_SetMechanicClimbSpeedLimit(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	MTH_tdxReal xValue;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stValue);
	xValue = M_GetSetParam_xValue (&stValue);

	MEC_fn_vSetClimbSpeedLimit (xValue);
	return p_stTree;
}

/* 0x0046DEA0 */
tdstNodeInterpret *__cdecl fn_p_stShadow(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stValue;
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	long  lValue;
	unsigned long lCustomBits;
	MS_tdxHandleToStandardGame hStdGame;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch (eProcedureId)
	{
	case eProc_DisplayShadow:
		{
			hStdGame = M_GetMSHandle(hNewSuperObjPerso,StandardGame);
			lCustomBits = fn_ulStandardGameGetCustomBits(hStdGame);
			M_EvalNextParameter(&stValue);
			lValue = M_GetSetParam_lValue (&stValue);
			if (lValue)
			{

				lCustomBits |= GAM_C_CustBitActorHasShadow;
			}
			else
			{

				lCustomBits &= ~GAM_C_CustBitActorHasShadow;
			}
			fn_vStandardGameSetCustomBits(hStdGame,lCustomBits);
			break;
		}

	case eProc_ChangeShadowHeight:
		M_EvalNextParameter(&stValue);
		*fn_p_x3dDataGetSHWHeightFromSO(hNewSuperObjPerso) = M_GetSetParam_xValue(&stValue);
		break;
	case eProc_ChangeShadowVector:
		M_EvalNextParameter(&stValue);
		MTH3D_M_vCopyVector(fn_p_st3dDataGetSHWDeformationVectorFromSO(hNewSuperObjPerso), &M_GetSetParam_stVectorValue(&stValue));
		break;

	default :
		{
			return p_stTree;
		}
		break;
	}

	return p_stTree;
}

/* 0x0046DFB0 */
tdstNodeInterpret *__cdecl fn_p_stSetPrivilegeActivationZDx(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hPerso;
	long							lZoneNumber;
	enum tdeProcedureId_			eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	MS_tdxHandleToCollSet hCollSet;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hPerso);

	hCollSet = M_GetMSHandle(hPerso,CollSet);

	SAF_M_AssertWithMsg(hCollSet, "You need a CollSet ministructure to operate on zone activations!");

	M_EvalNextParameter( &stParam );
	lZoneNumber = (long) M_GetSetParam_lZDMIdValue(&stParam);
	lZoneNumber--;

	switch(eProcedureId)
	{

	case eProc_ForceActivationZDD:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdd, hCollSet, (short)lZoneNumber, edmPriviligedActivated );
		break;

	case eProc_ForceActivationZDM:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdm, hCollSet, (short)lZoneNumber, edmPriviligedActivated );
		break;

	case eProc_ForceActivationZDR:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdr, hCollSet, (short)lZoneNumber, edmPriviligedActivated );
		break;

	case eProc_ForceActivationZDE:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZde, hCollSet, (short)lZoneNumber, edmPriviligedActivated );
		break;

	case eProc_ForceDesactivationZDE:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZde, hCollSet, (short)lZoneNumber, edmPriviligedDisactivated );
		break;

	case eProc_ForceDesactivationZDD:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdd, hCollSet, (short)lZoneNumber, edmPriviligedDisactivated );
		break;

	case eProc_ForceDesactivationZDM:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdm, hCollSet, (short)lZoneNumber, edmPriviligedDisactivated );
		break;

	case eProc_ForceDesactivationZDR:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdr, hCollSet, (short)lZoneNumber, edmPriviligedDisactivated );
		break;

	case eProc_LibereActivationZDD:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdd, hCollSet, (short)lZoneNumber, edmPriviligedDefault );
		break;

	case eProc_LibereActivationZDR:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdr, hCollSet, (short)lZoneNumber, edmPriviligedDefault );
		break;

	case eProc_LibereActivationZDM:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZdm, hCollSet, (short)lZoneNumber, edmPriviligedDefault );
		break;

	case eProc_LibereActivationZDE:
		CS_fn_vSetPrivilegedActivationZone( C_ucTypeZde, hCollSet, (short)lZoneNumber, edmPriviligedDefault );
		break;

	default:

		M_AIFatalError(E_uwAIFatalNotValidProcedure);
		return(p_stTree);
		break;
  }
  return p_stTree;
}

/* 0x0046E180 */
tdstNodeInterpret *__cdecl fn_p_stSetCollSetCollisionFlag(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hPerso;
	ACP_tdxBool                 bValue;
	enum tdeProcedureId_        eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	MS_tdxHandleToCollSet hCollSet;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hPerso);

	hCollSet = M_GetMSHandle(hPerso,CollSet);

	M_EvalNextParameter( &stParam );
	bValue = M_GetSetParam_lValue( &stParam );

	switch(eProcedureId)
	{
	case eProc_SetNoCollisionWithMap:
		fn_vCollSetSetCharacterNoCollisionWithMap( hCollSet, bValue );
		break;

	case eProc_SetNoCollisionWithSecondCharact:
		fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter( hCollSet, bValue );
		break;

	case eProc_SetNoCollisionWithMainCharact:
		fn_vCollSetSetCharacterNoCollisionWithMainCharacter( hCollSet, bValue );
		break;

	case eProc_SetNoCollisionWithOtherSectors:
		fn_vCollSetSetCharacterNoCollisionWithOtherSectors( hCollSet, bValue );
		break;

	case eProc_SetNoCollisionWithProjectile:
		fn_vCollSetSetCharacterNoCollisionWithProjectile( hCollSet, bValue );
		break;

	case eProc_SetNoCollisionZdeWithProjectile:
		fn_vCollSetSetCharacterNoCollisionZdeWithProjectile( hCollSet, bValue );
		break;

	default:

		M_AIFatalError(E_uwAIFatalNotValidProcedure);
		return(p_stTree);
		break;
	}
	return p_stTree;
}

/* 0x0046E2A0 */
tdstNodeInterpret *__cdecl fn_p_stSetComputationFrequency(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam				stParam;
    HIE_tdxHandleToSuperObject	hPerso;
    unsigned char               ucFrequency;
    enum tdeProcedureId_        eProcedureId = M_eProcedureIdInterpret(p_stTree-1);

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId), p_SuperObjPerso, &hPerso);

    M_EvalNextParameter(&stParam);
    ucFrequency = M_GetSetParam_lValue( &stParam );

    switch (eProcedureId)
    {
    case eProc_SetBrainComputeFrequency:
        fn_v3dDataSetBrainComputationFrequency( M_GetMSHandle(hPerso,3dData), ucFrequency );
        break;

    case eProc_SetCollComputeFrequency:
        fn_vCollSetSetCollComputeFrequency( M_GetMSHandle(hPerso,CollSet), ucFrequency );
        break;
    case eProc_SetLightComputeFrequency:
        fn_v3dDataSetLightComputationFrequency(M_GetMSHandle(hPerso,3dData), ucFrequency);
        break;
    default:
        M_AIFatalError(E_uwAIFatalNotValidProcedure);
        return(p_stTree);
        break;
    }
    return p_stTree;
}

/* 0x0046E360 */
tdstNodeInterpret *__cdecl fn_p_stActivationZDR(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hPerso;
	enum tdeProcedureId_        eProcedureId = M_eProcedureIdInterpret(p_stTree-1);

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hPerso);

	M_EvalNextParameter( &stParam );

	if (M_GetSetParam_lValue( &stParam ))
		HIE_fn_SO_vSetFlags( hPerso, HIE_fn_SO_ulGetFlags(hPerso) & (~HIE_C_Flag_ulNotPickable) );
	else
		HIE_fn_SO_vSetFlags( hPerso, HIE_fn_SO_ulGetFlags(hPerso) | HIE_C_Flag_ulNotPickable );

	return p_stTree;
}

/* 0x0046E3C0 */
tdstNodeInterpret *__cdecl fn_p_LinkControl(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hPerso;
	enum tdeProcedureId_        eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	ACP_tdxBool                 bValue;
	struct DNM_stDynamics		*pstDynamic;
	MS_tdxHandleToDynam			h_Dynam;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hPerso);

	M_EvalNextParameter( &stParam );
	bValue = M_GetSetParam_lValue( &stParam );

	h_Dynam = M_GetMSHandle(hPerso,Dynam);
	if (!h_Dynam)
	{
		return(p_stTree);
	}

	pstDynamic = fn_p_stDynamGetDynamics(h_Dynam);
	if (!pstDynamic)
		return p_stTree;

	DNM_M_bDynamicsSetLockPlatform (pstDynamic,bValue);

	return p_stTree;
}

/* 0x0046E450 */
tdstNodeInterpret *__cdecl fn_p_stReadAnalogJoystickMario(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam             stParam;
    enum tdeProcedureId_        eProcedureId = M_eProcedureIdInterpret(p_stTree-1);

    HIE_tdxHandleToSuperObject  hCamera;
    MTH_tdxReal                 xAnalogForce = MTH_C_ZERO;
    MTH_tdxReal                 xTrueAnalogForce;
    MTH_tdxReal                 xOldAnalogForce = MTH_C_ZERO;
    MTH_tdxReal                 xAngleRotation = MTH_C_ZERO;
    MTH_tdxReal                 xCenterValue;
    MTH_tdxReal                 xMinimumAngle;
    MTH_tdxReal                 xRotationSpeed;
    MTH_tdxReal                 xTmp;
    MTH_tdxReal                 xJoystickInertia;
    MTH_tdxReal                 xDt;
    MTH3D_tdstVector            stJoyVector;
    MTH3D_tdstVector            stSightVector;
    MTH3D_tdstVector            *p_stTmpV0,*p_stTmpV1,*p_stTmpV2;
    int                         iXValue = 0, iYValue = 0;
    int                         iDt, iDeltaFrame;

    int                         iRotationAsked, iMovementPlane, iComputeStrafeSector;

    char                        bKeyboardUsed = 0;
    MTH_tdxReal                 xCoeff;
    MTH_tdxReal                 xKbdX = MTH_C_ZERO, xKbdY = MTH_C_ZERO;

    static MTH_tdxReal xPrevKeyXValue = MTH_C_ZERO;	/* 0x004B9BA0 */
    static MTH_tdxReal xPrevKeyYValue = MTH_C_ZERO;	/* 0x004B9BA4 */

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId), p_SuperObjPerso, &hCamera);
    M_EvalNextParameter(&stParam);
    xCenterValue = M_ReturnParam_xValue(&stParam);
    M_EvalNextParameter(&stParam);
    xMinimumAngle = MTH_M_xDegToRad(M_ReturnParam_xValue(&stParam));
    M_EvalNextParameter(&stParam);
    xRotationSpeed = M_ReturnParam_xValue(&stParam);
    M_EvalNextParameter(&stParam);
    xJoystickInertia = M_ReturnParam_xValue(&stParam);
    M_EvalNextParameter(&stParam);
    iMovementPlane = M_ReturnParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    iRotationAsked = M_GetSetParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    iComputeStrafeSector = M_GetSetParam_lValue(&stParam);
    SAF_M_AssertWithMsg(MTH_M_bGreaterEqual(xCenterValue, MTH_C_ZERO), "la zone centrale doit etre positive ou nulle");
    SAF_M_AssertWithMsg((iMovementPlane >= 0) && (iMovementPlane <= 2), "le plan de deplacement doit etre entre 0, 1 ou 2");
    SAF_M_AssertWithMsg(MTH_M_bGreaterEqual(xJoystickInertia, MTH_C_ZERO) && MTH_M_bLess(xJoystickInertia, MTH_C_ONE), "l'inertie du pad doit etre entre 0 et 1 exclus")
    SAF_M_AssertWithMsg(MTH_M_bGreaterEqual(xMinimumAngle, MTH_C_ZERO), "l'angle de rotation doit etre positif ou nul");

    if (iMovementPlane)
    {

        iDt = g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime;
        iDeltaFrame = MTH_M_xRealToLong(
            MTH_M_xAdd(
                MTH_M_xDiv(
                    MTH_M_xLongToReal(iDt),
                    MTH_M_xMul(M_xGetFrameLength(g_stEngineStructure.stEngineTimer), MTH_M_xLongToReal(1000))
                ),
                MTH_C_Inv2
            )
        );

        if (g_xKeyUp    && IPT_fn_bIsValidated(g_xKeyUp))    { bKeyboardUsed = 1; xKbdY = -100.0f; }
        if (g_xKeyDown  && IPT_fn_bIsValidated(g_xKeyDown))  { bKeyboardUsed = 1; xKbdY += 100.0f; }
        if (g_xKeyRight && IPT_fn_bIsValidated(g_xKeyRight)) { bKeyboardUsed = 1; xKbdX = 100.0f; }
        if (g_xKeyLeft  && IPT_fn_bIsValidated(g_xKeyLeft))  { bKeyboardUsed = 1; xKbdX -= 100.0f; }

        if (bKeyboardUsed)
        {
            if (g_xKeySpeedUp && IPT_fn_bIsValidated(g_xKeySpeedUp))
            {
                xCoeff = 0.95f;
                xKbdX *= 0.5f;
                xKbdY *= 0.5f;
            }
            else
                xCoeff = 0.6f;
            if (xKbdX != 0.0f && xKbdY != 0.0f)
            {
                xKbdX *= 0.70710677f;
                xKbdY *= 0.70710677f;
            }
            if (g_bCancelKeyboardInertia)
            {
                g_bCancelKeyboardInertia = 0;
            }
            else
            {
                /* the retail compiler keeps the power and the blends on the x87 stack (53 bits) and
                 * rounds at each store (MTH/MTH_def.h; docs/DEVIATIONS.md 37) */
                double dPow;
                switch (iDeltaFrame)
                {
                case 1:
                    dPow = xCoeff;
                    break;
                case 2:
                    dPow = (double)xCoeff * xCoeff;
                    break;
                case 3:
                    dPow = (double)xCoeff * xCoeff * xCoeff;
                    break;
                default:
                    dPow = (double)xCoeff * xCoeff;
                    dPow = dPow * dPow;
                    break;
                }
                xKbdX = (float)( ((double)xPrevKeyXValue - xKbdX) * dPow + xKbdX );
                xKbdY = (float)( ((double)xPrevKeyYValue - xKbdY) * dPow + xKbdY );
            }
            iXValue = (int)xKbdX;
            iYValue = (int)xKbdY;
        }
        else
        {

            if (g_xJoystickAxeX)
                iXValue = IPT_fn_lGetAnalogicValue(g_xJoystickAxeX);
            else
                iXValue = 0;
            if (g_xJoystickAxeY)
                iYValue = IPT_fn_lGetAnalogicValue(g_xJoystickAxeY);
            else
                iYValue = 0;
        }
        xPrevKeyXValue = xKbdX;
        xPrevKeyYValue = xKbdY;

        if (iMovementPlane == 2)
        {
            xRotationSpeed = MTH_C_ZERO;
            iRotationAsked = 0;
        }

        if (!bKeyboardUsed)
        {
            MTH_tdxReal xSquare;

            if ( (short) iYValue > g_cJoystickYmax )
                g_cJoystickYmax = (signed char) iYValue;
            else if ( (short) iYValue < g_cJoystickYmin )
                g_cJoystickYmin = (signed char) iYValue;

            if ( (short) iXValue > g_cJoystickXmax)      g_cJoystickXmax = (signed char)iXValue;
            else if ( (short) iXValue < g_cJoystickXmin ) g_cJoystickXmin = (signed char)iXValue;

            /* 0x0046E826 */
            iXValue -= g_cJoystickXcenter;
            iYValue -= g_cJoystickYcenter;
            if (iXValue > 0)      iXValue = (iXValue * 100)  / ((int)g_cJoystickXmax - g_cJoystickXcenter);
            else if (iXValue < 0) iXValue = (iXValue * -100) / ((int)g_cJoystickXmin - g_cJoystickXcenter);
            if (iYValue > 0)      iYValue = (iYValue * 100)  / ((int)g_cJoystickYmax - g_cJoystickYcenter);
            else if (iYValue < 0) iYValue = (iYValue * -100) / ((int)g_cJoystickYmin - g_cJoystickYcenter);

            AI_PAD_lCurXValue = iXValue;
            AI_PAD_lCurYValue = iYValue;

            if (a_lCheatCodeVariable[CHEAT_CODE_RANDOM_PAD]) (*a_p_fnCheatCodeFonction[CHEAT_CODE_RANDOM_PAD])();
            /* 0x46E8C9 */
            /* FIX(BUGS.md#22) */
            /* the invert-pad cheat inverts the pad (retail ran the random-pad entry again) */
            if (a_lCheatCodeVariable[CHEAT_CODE_INVERT_PAD]) (*a_p_fnCheatCodeFonction[CHEAT_CODE_INVERT_PAD])();
            if (AI_PAD_lCurXValue != iXValue) iXValue = AI_PAD_lCurXValue;
            if (AI_PAD_lCurYValue != iYValue) iYValue = AI_PAD_lCurYValue;

            xSquare = MTH_M_xLongToReal(iXValue * iXValue + iYValue * iYValue);
            if (MTH_M_bGreater(xSquare, MTH_M_xLongToReal(8100)))
            {

                xSquare = MTH_M_xSqrt(xSquare);
                iXValue = MTH_M_xRealToLong(MTH_M_xDiv(MTH_M_xLongToReal(iXValue * 100), xSquare));
                iYValue = MTH_M_xRealToLong(MTH_M_xDiv(MTH_M_xLongToReal(iYValue * 100), xSquare));
            }
        }

        stJoyVector.xX = MTH_M_xLongToReal(-iXValue);
        if ( iMovementPlane == 2 )
        {
            stJoyVector.xY = MTH_C_ZERO;
            stJoyVector.xZ = MTH_M_xLongToReal(-iYValue);
        }
        else
        {
            stJoyVector.xY = MTH_M_xLongToReal(iYValue);
            stJoyVector.xZ = MTH_C_ZERO;
        }

        xTrueAnalogForce = MTH3D_M_xNormVector(&stJoyVector);

        xOldAnalogForce = g_stPadOutput.xAnalogForce;

        if ( MTH_M_bLessEqual(xTrueAnalogForce, xCenterValue) )
        {
            xTrueAnalogForce = MTH_C_ZERO;
            iRotationAsked = 0;
            stJoyVector.xX = stJoyVector.xY = stJoyVector.xZ = MTH_C_ZERO;
        }

        if ( MTH_M_bGreaterZero(xJoystickInertia) )
        {
        /* the retail compiler keeps the power and the blend on the x87 stack (53 bits) and
         * rounds once (MTH/MTH_def.h; docs/DEVIATIONS.md 37) */
        double dPow;
        switch (iDeltaFrame)
        {
        case 1:
            dPow = xJoystickInertia;
            break;
        case 2:
            dPow = (double)xJoystickInertia * xJoystickInertia;
            break;
        case 3:
            dPow = (double)xJoystickInertia * xJoystickInertia * xJoystickInertia;
            break;
        default:
            dPow = (double)xJoystickInertia * xJoystickInertia;
            dPow = dPow * dPow;
            break;
        }
        xAnalogForce = (MTH_tdxReal)( ((double)xOldAnalogForce - xTrueAnalogForce) * dPow + xTrueAnalogForce );

            if ( MTH_M_bGreater(MTH_M_xSub(xAnalogForce, xTrueAnalogForce), xCenterValue) )
            {
                iRotationAsked = 0;
                stJoyVector.xX = stJoyVector.xY = stJoyVector.xZ = MTH_C_ZERO;
            }
        }
        else

            xAnalogForce = xTrueAnalogForce;

        if ( MTH_M_bGreaterEqual(xAnalogForce, xCenterValue) )
        {
            if (iMovementPlane == 2)
            {

                MTH3D_tdstVector stV1, stV2;
                MTH_tdxReal xDotX, xDotZ;
                MTH3D_tdstVector *p_stCamV0,*p_stCamV1,*p_stCamV2;

                if ( ! MTH3D_M_bIsNullVector(&stJoyVector) )
                {
                    MTH3D_M_vNormalizeVector(&stJoyVector, &stJoyVector);
                    MTH3D_M_vMulScalarVector(&stJoyVector, xAnalogForce, &stJoyVector);
                }

                POS_fn_vGetRotationVector(HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso),&p_stTmpV0, &p_stTmpV1, &p_stTmpV2);
                POS_fn_vGetRotationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hCamera), &p_stCamV0, &p_stCamV1, &p_stCamV2);
                xDotX = MTH3D_M_xDotProductVector(p_stTmpV0, p_stCamV0);
                xDotX = MTH_M_xMul(
                    MTH_M_xSign(xDotX),
                    MTH_M_xMin(
                        MTH_C_ONE,
                        MTH_M_xMul(
                            MTH_M_xFloatToReal(1.5f),
                            MTH_M_xDoubleToReal(pow(
                                MTH_M_xRealToDouble(MTH_M_xAbs(xDotX)),
                                0.3
                            )
                        )
                    )
                ));
                xDotZ = MTH3D_M_xDotProductVector(p_stTmpV2, p_stCamV2);
                xDotZ = MTH_M_xMul(
                    MTH_M_xSign(xDotZ),
                    MTH_M_xMin(
                        MTH_C_ONE,
                        MTH_M_xMul(
                            MTH_M_xFloatToReal(1.5f),
                            MTH_M_xDoubleToReal(pow(
                                MTH_M_xRealToDouble(MTH_M_xAbs(xDotZ)),
                                0.3
                            )
                        )
                    )
                ));

                MTH3D_M_vMulScalarVector(&stV1, MTH_M_xMul(xDotX, stJoyVector.xX), p_stTmpV0);
                MTH3D_M_vMulScalarVector(&stV2, MTH_M_xMul(xDotZ, stJoyVector.xZ), p_stTmpV2);
                MTH3D_M_vAddVector(&stJoyVector, &stV1, &stV2);

                xAngleRotation = MTH_C_ZERO ;
            }
            else
            {

                MTH3D_tdstVector stI, stJ, stK = { MTH_C_ZERO, MTH_C_ZERO, MTH_C_ONE };
                MTH3D_tdstMatrix stSystem;
                ACP_tdxBool bVectorToTargetIsNull;

                POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hCamera), &stI);
                POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso), &stJ);

                MTH3D_M_vSubVector(&stJ, &stI, &stJ);
                if (MTH3D_M_bIsNullVector(&stJ))
                {
                    bVectorToTargetIsNull = TRUE;
                }
                else
                {
                    bVectorToTargetIsNull = FALSE;
                    MTH3D_M_vNormalizeVector(&stJ, &stJ);
                }

                if (bVectorToTargetIsNull || (iYValue < 0) || MTH_M_bGreater(MTH_M_xAbs(stJ.xZ), MTH_M_xFloatToReal(0.8f)))
                {

                    POS_fn_vGetRotationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hCamera), &p_stTmpV0, &p_stTmpV1, &p_stTmpV2);
                    stJ = *p_stTmpV1;
                    stJ.xZ = MTH_C_ZERO;
                    if (MTH3D_M_bIsNullVector(&stJ))
                    {
                        stJ = *p_stTmpV2;
                        stJ.xZ = MTH_C_ZERO;
                    }
                    MTH3D_M_vNormalizeVector(&stJ, &stJ);

                    MTH3D_M_vCrossProductVector(&stI, &stJ, &stK);
                    MTH3D_M_vSetVectorsInMatrix(&stSystem, &stI, &stJ, &stK);
                    MTH3D_M_vMulMatrixVector(&stJoyVector, &stSystem, &stJoyVector);
                }
                else
                {
                    stJ.xZ = MTH_C_ZERO;

                    if (MTH3D_M_bIsNullVector(&stJ))
                    {
                        POS_fn_vGetRotationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hCamera), &p_stTmpV0, &p_stTmpV1, &p_stTmpV2);
                        stJ = *p_stTmpV2;
                        stJ.xZ = MTH_C_ZERO;
                        if (MTH3D_M_bIsNullVector(&stJ))
                        {
                            goto fin;
                        }
                    }
                    MTH3D_M_vNormalizeVector(&stJ, &stJ);
                    MTH3D_M_vCrossProductVector(&stI, &stJ, &stK);
                    MTH3D_M_vSetVectorsInMatrix(&stSystem, &stI, &stJ, &stK);
                    MTH3D_M_vMulMatrixVector(&stJoyVector, &stSystem, &stJoyVector);
                }

                if (MTH3D_M_bIsNullVector(&stJoyVector))
                {
                    goto fin;
                }
                MTH3D_M_vNormalizeVector(&stJoyVector, &stJoyVector);

                POS_fn_vGetRotationVector(HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso), &p_stTmpV0, &p_stTmpV1, &p_stTmpV2);
                MTH3D_M_vNegVector(&stSightVector, p_stTmpV1);
                stSightVector.xZ = MTH_C_ZERO;
                if (MTH3D_M_bIsNullVector(&stSightVector))
                {
                    goto fin;
                }
                MTH3D_M_vNormalizeVector(&stSightVector, &stSightVector);

                xTmp = MTH3D_M_xDotProductVector(&stSightVector, &stJoyVector);
                if (MTH_M_bGreater(xTmp, MTH_C_ONE))
                    xTmp = MTH_C_ONE;
                else if (MTH_M_bLess(xTmp, MTH_C_MinusONE))
                    xTmp = MTH_C_MinusONE;
                xAngleRotation = MTH_M_xACos(xTmp);

                xTmp = MTH_M_xSub(MTH_M_xMul(stSightVector.xX, stJoyVector.xY), MTH_M_xMul(stSightVector.xY, stJoyVector.xX));
                if (MTH_M_bLessZero(xTmp))
                    xAngleRotation = MTH_M_xNeg(xAngleRotation);

                MTH3D_M_vMulScalarVector(&stJoyVector, xAnalogForce, &stJoyVector);

                if ( iRotationAsked && MTH_M_bDifferentZero(xRotationSpeed) )
                {
                    MTH_tdxReal xDynamicRotation = xAngleRotation;

                    /* 0x0049CC3C */
                    xDt = MTH_M_xMul(MTH_M_xLongToReal(iDt), MTH_M_xConstFloatToReal(0.0001f));
                    xTmp = xDynamicRotation;

                    /* the retail code keeps xDt and the products on the x87 stack at 53 bits and rounds
                     * once (MTH/MTH_def.h; docs/DEVIATIONS.md 37) */
                    xDynamicRotation = (MTH_tdxReal)( (double)MTH_M_xLongToReal(iDt) * MTH_M_xConstFloatToReal(0.0001f)
                                                      * xRotationSpeed * xDynamicRotation * xAnalogForce );
                    if ( MTH_M_bGreater(MTH_M_xAbs(xDynamicRotation),MTH_M_xAbs(xTmp)) )
                        xDynamicRotation = xTmp;

                    if ( MTH_M_bLessEqual(MTH_M_xAbs(xDynamicRotation), xMinimumAngle) )
                    {
                        xDynamicRotation = MTH_C_ZERO;
                    }
                    else
                    {

                        if MTH_M_bDifferentZero(xTrueAnalogForce)
                        {
                            if ( iRotationAsked == 1 )
                            {
                                MS_tdxHandleToDynam hDynam = M_GetMSHandle(p_SuperObjPerso,Dynam);

                                POS_tdxHandleToPosition hGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(p_SuperObjPerso);

                                if ( hGlobalMatrix )
                                {
                                    MTH3D_tdstMatrix stRotMatrix;
                                    MTH_tdxReal xCos = MTH_M_xCos(xDynamicRotation);
                                    MTH_tdxReal xSin = MTH_M_xSin(xDynamicRotation);

                                    MTH3D_M_vSetVectorElements(&stRotMatrix.stCol_0, xCos, xSin, MTH_C_ZERO);
                                    MTH3D_M_vSetVectorElements(&stRotMatrix.stCol_1, MTH_M_xNeg(xSin), xCos, MTH_C_ZERO);
                                    MTH3D_M_vSetBaseKVector(&stRotMatrix.stCol_2);

                                    MTH3D_M_vMulMatrixMatrix(&stRotMatrix, &stRotMatrix, POS_fn_vGetRotationMatrixReadOnly(hGlobalMatrix));

                                    POS_fn_vSetRotationMatrix(hGlobalMatrix, &stRotMatrix.stCol_0, &stRotMatrix.stCol_1, &stRotMatrix.stCol_2);

                                    HIE_fn_vComputeNewRelativeMatrix(p_SuperObjPerso);
                                    if ( hDynam )
                                    {

                                        MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(hDynam), hGlobalMatrix);
                                    }
                                }
                            }
                        }
                    }
                }
                xAngleRotation = MTH_M_xRadToDeg(xAngleRotation);
            }

            if ( iComputeStrafeSector )
            {
                if (iMovementPlane == 2)
                {
                    if ( iXValue > iYValue )
                    {
                        if ( iXValue > -iYValue )
                            iComputeStrafeSector = 2;
                        else
                            iComputeStrafeSector = 1;
                    }
                    else
                    {
                        if ( iXValue > -iYValue )
                            iComputeStrafeSector = 3;
                        else
                            iComputeStrafeSector = 4;
                    }
                }
                else
                {
                    MTH_tdxReal xAbsAngle = MTH_M_xAbs(xAngleRotation);
                    if ( MTH_M_bLessEqual(xAbsAngle, MTH_M_xConstFloatToReal(45.0f)) )
                    {
                        iComputeStrafeSector = 1;
                    }
                    else if ( MTH_M_bGreaterEqual(xAbsAngle, MTH_M_xConstFloatToReal(135.0f)) )
                    {
                        iComputeStrafeSector = 3;
                    }
                    else if ( MTH_M_bGreaterZero(xAngleRotation) )
                    {
                        iComputeStrafeSector = 4;
                    }
                    else
                    {
                        iComputeStrafeSector = 2;
                    }
                }
            }
        }
        else
        {
            iXValue = 0;
            iYValue = 0;
            stJoyVector.xX = stJoyVector.xY = stJoyVector.xZ = MTH_C_ZERO;
            xAngleRotation = MTH_C_ZERO;
            iComputeStrafeSector = 0;
        }
    }
    else
    {
        iXValue = 0;
        iYValue = 0;
        stJoyVector.xX = stJoyVector.xY = stJoyVector.xZ = MTH_C_ZERO;
        xAnalogForce = MTH_C_ZERO;
        xTrueAnalogForce = MTH_C_ZERO;
        xAngleRotation = MTH_C_ZERO;
        iComputeStrafeSector = 0;
    }

fin:

    g_stPadOutput.wAxisValueX = iXValue;

    g_stPadOutput.wAxisValueY = iYValue;

    g_stPadOutput.stPadVector = stJoyVector;

    g_stPadOutput.xAnalogForce = xAnalogForce;

    g_stPadOutput.xTrueAnalogForce = xTrueAnalogForce;

    g_stPadOutput.xRotationAngle = xAngleRotation;

    g_stPadOutput.lDirectionSector = iComputeStrafeSector;
    return p_stTree;
}

/* 0x0046F830 */
tdstNodeInterpret *__cdecl fn_p_stSetAnalogJoystickAxes(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_        eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam			stParam;

	switch ( eProcedureId )
	{
	case eProc_CancelKeyboardInertia:
		g_bCancelKeyboardInertia = 1;
		break;

	case eProc_GetPadCalibration:
		{
			AI_tdstMind *               p_stMind;
			unsigned char               ucVarId;
			unsigned short uwCenter;
			unsigned long ulBounds;

			M_vEvalNextVarId(p_stMind, ucVarId);

			uwCenter = ((unsigned short)g_cJoystickYcenter << 8) + (unsigned short)g_cJoystickXcenter;
			M_Full_GetSetParam_Integer(&stParam, uwCenter);
			ucVarId = fn_ucSetDsgVar(ucVarId, 0, p_stMind, &stParam);

			M_vEvalNextVarId(p_stMind, ucVarId);
			ulBounds = g_cJoystickXmin + (g_cJoystickXmax << 8) + (g_cJoystickYmin << 16) + (g_cJoystickYmax << 24);
			M_Full_GetSetParam_Integer(&stParam, ulBounds);
			ucVarId = fn_ucSetDsgVar(ucVarId, 0, p_stMind, &stParam);
		}
		break;

	case eProc_SetPadCalibration:
		{
			unsigned long ulBounds;
			unsigned short uwCenter;

			M_EvalNextParameter(&stParam);
			/* 0x4B9B5C */
			uwCenter = (unsigned short)M_GetSetParam_ulValue(&stParam);
			g_cJoystickXcenter = uwCenter & 0xFF;
			g_cJoystickYcenter = uwCenter >> 8;

			M_EvalNextParameter( &stParam );
			ulBounds = M_GetSetParam_ulValue(&stParam);
			g_cJoystickXmin = ulBounds & 0xFF;
			if ( g_cJoystickXmin == 0 )
				g_cJoystickXmin = C_Pad_DefaultXMinCalibration;
			g_cJoystickXmax = (ulBounds >> 8) & 0xFF;
			if ( g_cJoystickXmax == 0 )
				g_cJoystickXmax = C_Pad_DefaultXMaxCalibration;
			g_cJoystickYmin = (ulBounds >> 16) & 0xFF;
			if ( g_cJoystickYmin == 0 )
				g_cJoystickYmin = C_Pad_DefaultYMinCalibration;
			g_cJoystickYmax = (ulBounds >> 24) & 0xFF;
			if ( g_cJoystickYmax == 0 )
				g_cJoystickYmax = C_Pad_DefaultYMaxCalibration;

			if ( g_cJoystickXcenter <= g_cJoystickXmin )
				g_cJoystickXcenter = g_cJoystickXmin + 1;
			if ( g_cJoystickXcenter >= g_cJoystickXmax )
				g_cJoystickXcenter = g_cJoystickXmax - 1;
			if ( g_cJoystickYcenter <= g_cJoystickYmin )
				g_cJoystickYcenter = g_cJoystickYmin + 1;
			if ( g_cJoystickYcenter >= g_cJoystickYmax )
				g_cJoystickYcenter = g_cJoystickYmax - 1;
		}
		break;

	case eProc_SetAnalogJoystickAxes:

		M_EvalNextParameter( &stParam );
		g_xJoystickAxeX =(IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam );

		M_EvalNextParameter( &stParam );
		g_xJoystickAxeY= (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam );
		break;

	default:
		break;
	}

	return p_stTree;
}

/* 0x0046FAA0 */
tdstNodeInterpret *__cdecl fn_p_stInitKeyBoardDirections(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;

    M_EvalNextParameter(&stParam);
    g_xKeyUp    = (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    g_xKeyDown  = (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    g_xKeyLeft  = (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    g_xKeyRight = (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    g_xKeySpeedUp  = (IPT_tdxHandleToEntryElement) M_GetSetParam_lValue(&stParam);
    return(p_stTree);
}

/* 0x0046FB30 */
tdstNodeInterpret *__cdecl fn_p_stSetCenterPosition(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    long lX = (g_xJoystickAxeX != NULL)
              ? (long)IPT_fn_lGetAnalogicValue(g_xJoystickAxeX) : 0;
    long lY = (g_xJoystickAxeY != NULL)
              ? (long)IPT_fn_lGetAnalogicValue(g_xJoystickAxeY) : 0;
    char cX = (char)lX;
    char cY = (char)lY;
    (void)p_SuperObjPerso;

    g_cJoystickXcenter = cX;
    g_cJoystickYcenter = cY;
    if (cX >= g_cJoystickXmax) g_cJoystickXmax = (char)(cX + 1);
    if (cX <= g_cJoystickXmin) g_cJoystickXmin = (char)(cX - 1);
    if (cY >= g_cJoystickYmax) g_cJoystickYmax = (char)(cY + 1);
    if (cY <= g_cJoystickYmin) g_cJoystickYmin = (char)(cY - 1);
    return p_stTree;
}

/* 0x0046FBC0 */
tdstNodeInterpret *__cdecl fn_p_stSetMaximalValues(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    short sX = (g_xJoystickAxeX != NULL)
               ? (short)(long)IPT_fn_lGetAnalogicValue(g_xJoystickAxeX) : 0;
    short sY = (g_xJoystickAxeY != NULL)
               ? (short)(long)IPT_fn_lGetAnalogicValue(g_xJoystickAxeY) : 0;
    (void)p_SuperObjPerso;

    if (sY > g_cJoystickYmax)
    {
        g_cJoystickYmax = (char)sY;
    }
    else if (sY < g_cJoystickYmin)
    {
        g_cJoystickYmin = (char)sY;
    }

    if (sX > g_cJoystickXmax)
    {
        g_cJoystickXmax = (char)sX;
    }
    else if (sX < g_cJoystickXmin)
    {
        g_cJoystickXmin = (char)sX;
    }
    return p_stTree;
}

/* 0x0046FC60 */
tdstNodeInterpret *__cdecl fn_p_stSetBooleanInArray(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam				stParam;
	enum tdeProcedureId_		eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	unsigned char				ucArrayId;
	unsigned long				ulIndex;
	ACP_tdxBool					bState;
	AI_tdstMind *				p_stMind;

  M_vEvalNextVarId(p_stMind, ucArrayId);

	M_EvalNextParameter(&stParam);
	ulIndex = M_GetSetParam_lValue(&stParam);
	SAF_M_AssertWithMsg(ulIndex, "L'index doit etre > 0")
	ulIndex--;

	M_EvalNextParameter(&stParam);
	bState = (M_GetSetParam_lValue(&stParam) ? TRUE : FALSE);

	switch(eProcedureId)
	{
	case eProc_SetBooleanInArray:
		{
			unsigned long	ulPos		= (ulIndex >> 5);
			unsigned long	ulBit		= (ulIndex & 31);

			if( fn_ucGetDsgVar(ucArrayId , (unsigned char)ulPos , p_stMind , &stParam) == C_VALID_GET )
			{
				unsigned ulValue = M_GetSetParam_lValue(&stParam);
				if(bState)
				{
					ulValue |= (1 << ulBit);
				}
				else
				{
					ulValue &= ~(1 << ulBit);
				}

				M_Full_GetSetParam_Integer(&stParam , ulValue);

				ucArrayId = fn_ucSetDsgVar(ucArrayId , (unsigned char)ulPos , p_stMind , &stParam);
			}
			break;
		}

	default:

		M_AIFatalError(E_uwAIFatalNotValidProcedure);
		break;
	}
	return p_stTree;
}

/* 0x0046FD70 */
tdstNodeInterpret *__cdecl fn_p_stSetDefaultFormatCharacter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam		stParam;
	MTH_tdxReal			xCharWidth;
	MTH_tdxReal			xLineHeight;
	MTH_tdxReal			xCharZoom;

	M_EvalNextParameter( &stParam );
	xCharWidth = M_GetSetParam_xValue(&stParam );

	M_EvalNextParameter( &stParam );
	xLineHeight = M_GetSetParam_xValue(&stParam );

	M_EvalNextParameter( &stParam );
	xCharZoom = M_GetSetParam_xValue(&stParam );

	TFMT_vSetDefaultValuesCharacter(xCharWidth, xLineHeight,  xCharZoom);

	return p_stTree;
}

/* 0x0046FDE0 */
tdstNodeInterpret *__cdecl fn_p_stSelectDriver(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam		stParam;
	long				lDriver;

	M_EvalNextParameter( &stParam );
	lDriver = M_GetSetParam_lValue(&stParam );

	return p_stTree;
}
/* 0x0046FE00 */
tdstNodeInterpret *__cdecl fn_p_stSelectResolution(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam stParam;
    long               lResolution;

    M_EvalNextParameter(&stParam);
    lResolution = M_GetSetParam_lValue(&stParam);

    GLI_fn_lRequestNewDisplayMode(lResolution);

    return p_stTree;
}

/* 0x0046FE40 */
tdstNodeInterpret *__cdecl fn_p_stChangeBrightness(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam		stParam;
	long                lBrightness;

	M_EvalNextParameter( &stParam );
	lBrightness = M_GetSetParam_lValue(&stParam );

    GLI_fn_vSetBrightness( lBrightness );

	return p_stTree;
}
tdstNodeInterpret *__cdecl fn_p_stSetInStereoMode(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam				stParam;

	M_EvalNextParameter( &stParam );
	SND_fn_vSetStereoSound((ACP_tdxBool)M_GetSetParam_lValue(&stParam ));
	return(p_stTree);
}

/* 0x0046FEC0 */
tdstNodeInterpret *__cdecl AI_fn_p_stPcSetSoundGlobal(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;

    M_EvalNextParameter(&stParam);
    SND_fn_vSetMusicFadeOut((double)M_GetSetParam_xValue(&stParam));
    return(p_stTree);
}

/* 0x0046FF00 */
tdstNodeInterpret *__cdecl fn_p_stSetaturationAndBackgroundDistance(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	MS_tdxHandleToMSSound hMSSound;

	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hMSSound = M_GetMSHandle(hNewSuperObjPerso,MSSound);

	if (hMSSound)
	{
		unsigned long ulValue;
		SndReal		xSndValue;

		M_EvalNextParameter( &stParam );
		ulValue = M_GetSetParam_lValue(&stParam);
		xSndValue = M_IntToRealSnd(ulValue);
		fn_vMSSoundSetSaturationDistance (hMSSound , xSndValue);

		M_EvalNextParameter( &stParam );
		ulValue = M_GetSetParam_lValue(&stParam);
		xSndValue = M_IntToRealSnd(ulValue);
		fn_vMSSoundSetBackGroundDistance(hMSSound , xSndValue);
	}
	else
	{
		SAF_M_AssertWithMsg((hMSSound!=NULL), "La MSSound de l'acteur n'est pas allouee")
	}
	return(p_stTree);
}

/* 0x0046FF90 */
tdstNodeInterpret *__cdecl fn_p_stSaveCurrentSoundRequest(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);
	unsigned long ulIndex;
	SND_tdstBlockEvent *p_stBlockEvent;

	M_EvalNextParameter( &stParam );
	ulIndex = M_GetSetParam_lValue(&stParam);

	switch(eProcedureId)
	{
	case eProc_SaveSoundEventInSlotMemory:
		p_stBlockEvent = SND_fn_pstGetLastEventForObjectTypeSound(g_lSoundObjectTypeMusic);
		GAM_fn_lSaveBlockEventSlotMemory (p_stBlockEvent , 0);
		break;

	case eProc_RestoreSoundEventInSlotMemory:

		break;

	default:
		M_AIFatalError(E_uwAIFatalNotValidProcedure);
		break;
	}
	return(p_stTree);
}

void __cdecl AI_fn_vSetProtectionActor(HIE_tdstSuperObject *p_SuperObjPerso);   /* Function.c */

/* 0x00470000 */
tdstNodeInterpret *__cdecl fn_p_stMiscProtectProcedure(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    AI_tdstMind          *p_stMind;
    unsigned char         ucVarId;
    tdstGetSetParam    stParam;

    AI_fn_vSetProtectionActor(p_SuperObjPerso);   /* see Function.c */

    if (eProcedureId != eProc_UpdateChecksum)
    {
        M_AIFatalError(E_uwAIFatalNotValidProcedure);
        return p_stTree;
    }

    M_vEvalNextVarId(p_stMind, ucVarId);

    if (fn_ucGetDsgVar(ucVarId, 0, p_stMind, &stParam) == 1)
    {
        M_EvalNextParameter(&stParam);
    }
    return p_stTree;
}

tdstNodeInterpret *__cdecl fn_p_stShellExecuteProcedure(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;
    char                 *szFile;

    if (M_eProcedureIdInterpret(p_stTree-1) != eProc_ShellExecute)
    {
        M_AIFatalError(E_uwAIFatalNotValidProcedure);
        return(p_stTree);
    }
    M_EvalNextParameter(&stParam);
    szFile = fn_szGetStringFromTextOrStringParam(&stParam);
    GAM_fn_vShellExecute(szFile);
    return(p_stTree);
}

/* 0x00470270 */
tdstNodeInterpret *__cdecl fn_p_stTextSuperImposed(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
  tdstGetSetParam stParam;
  M_EvalNextParameter(&stParam);
  TEXT_gc_ViewportFixed = (char) M_GetSetParam_lValue(&stParam);
  return p_stTree;
}
tdstNodeInterpret *__cdecl fn_p_stCode4ValideNomDuSlot(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    tdstGetSetParam    stParam;
    long                  lSlot;
    long                  lScore;
    long                  lWalk;
    char                 *pName;
    GAM_tdstSaveSlot     *pNode;

    M_EvalNextParameter(&stParam);
    lSlot = M_GetSetParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    pName = fn_szGetStringFromTextOrStringParam(&stParam);
    M_EvalNextParameter(&stParam);
    lScore = M_GetSetParam_lValue(&stParam);
    if (lScore < 0)
    {
        lScore = 0;
    }
    if (lScore > 1000)
    {
        lScore = 1000;
    }

    if (pName == NULL)
    {
        g_stGameOptions.a_szSlotNames[lSlot - 1][C_ucSaveGameSlotNameLength] = 0;
    }
    else if (eProcedureId == eProc_ValideNomDuSlot)
    {
        if (lSlot == 0)
        {
            GAM_PC_fn_lEnsureDefaultSaveSlot();
        }
        else
        {
            /* 0x00470362 */
            while (*pName++ == '/')
                while (*pName++ != ':')
                    ;
            pName[2] = '\0';

            pNode = GAM_PC_g_p_stSaveSlotHead;
            if (lSlot > GAM_PC_g_lNbSaveSlots)
            {
                GAM_PC_g_p_stSaveSlotHead = (GAM_tdstSaveSlot *)TMP_fnp_vMalloc(sizeof(GAM_tdstSaveSlot));
                GAM_PC_g_p_stSaveSlotHead->pNext = pNode;
                GAM_PC_g_lNbSaveSlots++;
                GAM_PC_g_p_stSaveSlotHead->lSlotId = GAM_PC_g_lNbSaveSlots;
                pNode = GAM_PC_g_p_stSaveSlotHead;
                GAM_PC_g_ulSaveSlotCount2 = 0;
            }
            else
            {
                GAM_PC_g_ulSaveSlotCount2 = 1;
                for (lWalk = 1 ; lWalk < lSlot ; lWalk++)
                    pNode = pNode->pNext;
            }

            strcpy(pNode->szScoreTail, pNode->szNameScore);

            if (lScore < 100)
                sprintf(pNode->szNameScore, "%3s 0%2.1f", GAM_g_szSlotNameWork, (float)lScore * 0.1f);
            else
                sprintf(pNode->szNameScore, "%3s %2.1f", GAM_g_szSlotNameWork, (float)lScore * 0.1f);
        }
    }
    return p_stTree;
}
tdstNodeInterpret *__cdecl fn_p_stCode4RestoreNomDuSlot(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
  tdstGetSetParam stParam;
  enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);

  long lSlotId      = 0;

  M_EvalNextParameter(&stParam);
  lSlotId = M_GetSetParam_lValue(&stParam);

  switch ( eProcedureId )
  {
    case eProc_RestoreNomDuSlot:
        {

			GAM_tdstSaveSlot *pHead;

			if (lSlotId == 0)
			{
				GAM_PC_fn_lEnsureDefaultSaveSlot();
			}
			pHead = GAM_PC_g_p_stSaveSlotHead;
			strcpy(pHead->szNameScore, pHead->szScoreTail);
        }
        break;

	default:
		{
		}
		break;
  }

  return p_stTree;
}

/* 0x004704C0 */
tdstNodeInterpret *__cdecl fn_p_stTextIntegerParameter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	long			l_NumInt, l_ValInt;

	M_EvalNextParameter(&stParam);
	l_NumInt = M_GetSetParam_lValue(&stParam);

	M_EvalNextParameter(&stParam);
	l_ValInt = M_GetSetParam_lValue(&stParam);

	if(l_NumInt >= TEXT_MAX_PARAMETERS)
		l_NumInt = TEXT_MAX_PARAMETERS - 1;

	TEXT_gai_IntParameters[l_NumInt] = l_ValInt;

	return p_stTree;
}

/* 0x00470510 */
tdstNodeInterpret *__cdecl fn_p_stTextRealParameter(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	long			l_NumInt;
	MTH_tdxReal		x_ValInt;

	M_EvalNextParameter(&stParam);
	l_NumInt = M_GetSetParam_lValue(&stParam);

	M_EvalNextParameter(&stParam);
	x_ValInt = M_GetSetParam_xValue(&stParam);

	if(l_NumInt >= TEXT_MAX_PARAMETERS)
		l_NumInt = TEXT_MAX_PARAMETERS - 1;

	TEXT_gaf_FloatParameters[l_NumInt] = MTH_M_xRealToFloat(x_ValInt);

	return p_stTree;
}

/* 0x00470560 */
tdstNodeInterpret *__cdecl fn_p_stCode4FormateTexte(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret ( p_stTree - 1 ) ;
	char * pszStringFormat = NULL , * pszStringSource = NULL , * pszStringDestination = NULL ;

	M_EvalNextParameter ( & stParam ) ;
	pszStringFormat = ( char * ) fn_szGetStringFromTextOrStringParam ( & stParam ) ;

	M_EvalNextParameter ( & stParam ) ;
	pszStringSource = ( char * ) fn_szGetStringFromTextOrStringParam ( & stParam ) ;

	M_EvalNextParameter ( & stParam ) ;
	pszStringDestination = ( char * ) fn_szGetStringFromTextOrStringParam ( & stParam ) ;

	switch ( eProcedureId )
	{
		case eProc_FormateTexte:
		{

			char szTmpString [ 255 ] ;

			strcpy ( szTmpString , pszStringFormat ) ;
			strcat ( szTmpString , pszStringSource ) ;

			strcpy ( pszStringDestination , szTmpString ) ;
        }
        break;

	default:
		{
		}
		break;
  }

  return p_stTree;
}

/* 0x00470660 */
tdstNodeInterpret *__cdecl fn_p_stCode4ChangeCaractere(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
  tdstGetSetParam stParam;
  tdstEngineObject *p_stEngineObject = NULL;

  enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree - 1);

  unsigned char ucPosLetter = 0 , ucLetter = 0 ;
  char          *pszString = NULL ;

  M_EvalNextParameter(&stParam);
  p_stEngineObject = M_GetSetParam_p_stEngineObjValue(&stParam);

  M_EvalNextParameter(&stParam);
  pszString = (char *)fn_szGetStringFromTextOrStringParam(&stParam);

  M_EvalNextParameter(&stParam);
  ucPosLetter = M_GetSetParam_ucValue(&stParam);

  M_EvalNextParameter(&stParam);
  ucLetter = M_GetSetParam_ucValue(&stParam);

  switch ( eProcedureId )
  {
	case eProc_ChangeCaractere:
		{
					if  ( pszString )
					{
			register int iCpt = 0;
						int iStrLen = strlen(pszString), iTrueLetterPos;

			while( pszString[iCpt++] == '/')
			{
				while( pszString[iCpt++] != ':' )
				{}
			}

						iTrueLetterPos = ucPosLetter + iCpt - 1;

			if ( iTrueLetterPos > iStrLen )
			{
				pszString[iStrLen - 1] = ucLetter;
			}
			else
			{
				pszString[iTrueLetterPos] = ucLetter;
			}

			TFMT_vChangeLetter( M_GetSuperObject(p_stEngineObject), ucPosLetter, ucLetter );
		}
		}
		break;

	default:
		{
		}
		break;
  }

  return p_stTree;
}

/* 0x00470770 */
tdstNodeInterpret *__cdecl fn_p_stCode4AirPointsProcedures(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    MTH_tdxReal           xAirPoints;
    MTH_tdxReal           xSign = MTH_C_ONE;

    M_EvalNextParameter(&stParam);
    xAirPoints = M_GetSetParam_xValue(&stParam);

    switch(eProcedureId)
    {
        case eProc_InitPointsDair:
        case eProc_FixePointsDair:
            /* 0x4E9308 */
            stExtendDatas4Ray.xAirPoints4Ray = xAirPoints;
            return(p_stTree);
            break;

        case eProc_InitPointsDairMax:
        case eProc_FixePointsDairMax:
            /* 0x4E930C */
            stExtendDatas4Ray.xAirPointsMax4Ray = xAirPoints;
            return(p_stTree);
            break;

        case eProc_EnlevePointsDair:
            xSign = MTH_C_MinusONE;

        case eProc_AjoutePointsDair:
            stExtendDatas4Ray.xAirPoints4Ray = MTH_M_xAdd(stExtendDatas4Ray.xAirPoints4Ray, MTH_M_xMul(xSign, xAirPoints));

            if ( stExtendDatas4Ray.xAirPoints4Ray > stExtendDatas4Ray.xAirPointsMax4Ray )
                stExtendDatas4Ray.xAirPoints4Ray = stExtendDatas4Ray.xAirPointsMax4Ray;
            else if ( stExtendDatas4Ray.xAirPoints4Ray < 0 )
                stExtendDatas4Ray.xAirPoints4Ray = 0;
            return(p_stTree);
            break;

        case eProc_EnlevePointsDairMax:
            xSign = MTH_C_MinusONE;

        case eProc_AjoutePointsDairMax:

            stExtendDatas4Ray.xAirPointsMax4Ray = MTH_M_xAdd(stExtendDatas4Ray.xAirPointsMax4Ray, MTH_M_xMul(xSign, xAirPoints));

            if ( stExtendDatas4Ray.xAirPointsMax4Ray < 0 )
                stExtendDatas4Ray.xAirPointsMax4Ray = 0;
            if ( stExtendDatas4Ray.xAirPoints4Ray > stExtendDatas4Ray.xAirPointsMax4Ray )
                stExtendDatas4Ray.xAirPoints4Ray = stExtendDatas4Ray.xAirPointsMax4Ray;
            return(p_stTree);
            break;

        default:
            break;
    }

    return(p_stTree);
}

/* 0x004708B0 */
tdstNodeInterpret *__cdecl fn_p_stCode4MagicPointsProcedures(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam stParam;
    enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    unsigned char       iMagicPoints;

    M_EvalNextParameter(&stParam);
    iMagicPoints = M_GetSetParam_ucValue(&stParam);

    switch (eProcedureId)
    {
    case eProc_InitPointsDeMagie:
    case eProc_FixePointsDeMagie:
        {
          stExtendDatas4Ray.iMagicPoints4Ray = iMagicPoints;
          return(p_stTree);
          break;
        }

    case eProc_InitPointsDeMagieMax:
    case eProc_FixePointsDeMagieMax:
        {
          stExtendDatas4Ray.iMagicPointsMax4Ray = iMagicPoints;
          return(p_stTree);
          break;
        }
    case eProc_AjoutePointsDeMagie:
        {
          stExtendDatas4Ray.iMagicPoints4Ray += iMagicPoints;

          if ( stExtendDatas4Ray.iMagicPoints4Ray > stExtendDatas4Ray.iMagicPointsMax4Ray )
          {
            stExtendDatas4Ray.iMagicPoints4Ray = stExtendDatas4Ray.iMagicPointsMax4Ray;
          }
          return(p_stTree);
          break;
        }
    case eProc_EnlevePointsDeMagie:
        {
          stExtendDatas4Ray.iMagicPoints4Ray -= iMagicPoints;

          if ( stExtendDatas4Ray.iMagicPoints4Ray < 0 )
          {
            stExtendDatas4Ray.iMagicPoints4Ray = 0;
          }
          return(p_stTree);
          break;
        }
    case eProc_AjoutePointsDeMagieMax:
        {
          stExtendDatas4Ray.iMagicPointsMax4Ray += iMagicPoints;

          return(p_stTree);
          break;
        }
    case eProc_EnlevePointsDeMagieMax:
        {
          stExtendDatas4Ray.iMagicPointsMax4Ray -= iMagicPoints;

          if ( stExtendDatas4Ray.iMagicPointsMax4Ray < 0 )
          {
            stExtendDatas4Ray.iMagicPointsMax4Ray = 0;
          }
          return(p_stTree);
          break;
        }
    default:
        break;
    }
    return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSetLocalLight(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	MS_tdxHandleToMSLight hMSLight;

	if(eProcedureId == eProc_FixeLumierePersoLocal) {
		HIE_tdxHandleToSuperObject p_SuperObjPersoTreated;
		unsigned char bLocalLight;
		unsigned char bOnlyLocalLight;

		M_EvalNextParameter(&stParam);
		p_SuperObjPersoTreated=M_GetSetParam_p_stSupObjValue(&stParam);
		SAF_M_AssertWithMsg(p_SuperObjPersoTreated, "l'acteur specifie est nul");

		M_EvalNextParameter(&stParam);
		bLocalLight = M_GetSetParam_ucValue(&stParam);

		M_EvalNextParameter(&stParam);
		bOnlyLocalLight = M_GetSetParam_ucValue(&stParam);

		hMSLight = M_GetMSHandle(p_SuperObjPersoTreated,MSLight);

		if (!hMSLight)
			return(p_stTree);

		if (bLocalLight) {

			SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(hMSLight));

			if (bOnlyLocalLight) { p_SuperObjPersoTreated->ulFlags |= HIE_C_Flag_ExcluLight; }
			else { p_SuperObjPersoTreated->ulFlags &= ~HIE_C_Flag_ExcluLight; }

			fn_vMSLightSetLocalLight(hMSLight,TRUE);
			fn_vMSLightSetOnlyLocalLight(hMSLight,bOnlyLocalLight);
		}
		else {
			HIE_tdxHandleToSuperObject hSector = GAM_fn_hGetCurrentSector(p_SuperObjPersoTreated);

			if (bOnlyLocalLight) { p_SuperObjPersoTreated->ulFlags |= HIE_C_Flag_ExcluLight; }
			else { p_SuperObjPersoTreated->ulFlags &= ~HIE_C_Flag_ExcluLight; }

			if (hSector) {
				SECT_fn_vIsolateDNMLightsListNode(fn_hMSLightGetLightNodeInSector(hMSLight));
				SECT_fn_vAddTailDNMLightsListNode(hSector,fn_hMSLightGetLightNodeInSector(hMSLight));
			}

			fn_vMSLightSetLocalLight(hMSLight,FALSE);
			fn_vMSLightSetOnlyLocalLight(hMSLight, bOnlyLocalLight);
		}

		return(p_stTree);
	}

	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSetLight(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	GLI_tdxHandleToLight hLight = NULL;

	if (eProcedureId != eProc_CalculeLumiereEffet) {
		M_EvalNextParameter(&stParam);
		hLight = M_GetSetParam_LightValue(&stParam);
	}

	switch(eProcedureId) {
		case eProc_FixeLumiereStaticOnOff:
		{
			unsigned char bOnOff;

			M_EvalNextParameter(&stParam);
			bOnOff = M_GetSetParam_ucValue(&stParam);

			GLI_xSetLightState(hLight,bOnOff);
			return(p_stTree);
			break;
		}
		case eProc_FixeLumiereStaticNearFar:
		{
			MTH_tdxReal xNear,xFar;

			M_EvalNextParameter(&stParam);
			xNear = M_GetSetParam_xValue(&stParam);

			M_EvalNextParameter(&stParam);
			xFar = M_GetSetParam_xValue(&stParam);

			GLI_vSetLightNearFar(hLight,xNear,xFar);
			return(p_stTree);
			break;
		}
		case eProc_FixeLumiereStaticColor:
		{
			GEO_tdstColor stColor;

			M_EvalNextParameter(&stParam);
			stColor.xR=M_GetSetParam_xValue(&stParam);

			M_EvalNextParameter(&stParam);
			stColor.xG=M_GetSetParam_xValue(&stParam);

			M_EvalNextParameter(&stParam);
			stColor.xB=M_GetSetParam_xValue(&stParam);

			M_EvalNextParameter(&stParam);
			stColor.xA=M_GetSetParam_xValue(&stParam);

			GLI_xSetLightColor(hLight,&stColor);
			return(p_stTree);
			break;
		}
		case eProc_CalculeLumiereEffet:
		{

			RAY_vComputeAllSector(SECT_hFatherSector);

			return(p_stTree);
			break;
		}
		default:
		break;
	}

	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stCapabilityProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	unsigned long ubf32Capabilities;
  long lValue;
	struct tdstEngineObject_ * hEngineObj;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hEngineObj = M_GetEngineObject(hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	ubf32Capabilities = (unsigned long) M_GetSetParam_CapsValue(&stParam);

	switch(eProcedureId)
	{
	case eProc_SetCapabilities :
		fn_vSetCapabilities(hEngineObj, ubf32Capabilities);
		return(p_stTree);
		break;

	case eProc_AddCapabilities :
		fn_vAddCapabilities(hEngineObj, ubf32Capabilities);
		return(p_stTree);
		break;

	case eProc_SubCapabilities :
		fn_vSubCapabilities(hEngineObj, ubf32Capabilities);
		return(p_stTree);
		break;

	case eProc_ChangeCapabilities :
		M_EvalNextParameter(&stParam);
		lValue = M_GetSetParam_lValue(&stParam) ;
		fn_vChangeCapabilities(hEngineObj, ubf32Capabilities, lValue);
		return(p_stTree);
		break;

  default:
		break;
	}
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stReinitGraphProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    WP_tdHandleOfGraph    hGraph;
    tdstGetSetParam    stParam;

    M_EvalNextParameter(&stParam);
    hGraph = M_GetSetParam_GraphValue(&stParam);

    WPG_fn_vReinitGraph(hGraph);
    return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSetScrollSpeed(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    tdstGetSetParam stParam		;
	GMT_tdxHandleToGameMaterial hMaterial;

	M_EvalNextParameter(&stParam);
	hMaterial=M_GetSetParam_hGameMaterial(&stParam);

	if (eProcedureId==eProc_FixeVitesseTexture)
	{
		MTH_tdxReal xU,xV;

		M_EvalNextParameter(&stParam);
		xU=M_GetSetParam_xValue(&stParam);
		xU=MTH_M_xMul(xU,0.01f);
		M_EvalNextParameter(&stParam);
		xV=M_GetSetParam_xValue(&stParam);
		xV=MTH_M_xMul(xV,0.01f);

		GLI_xSetMaterialTextureScrollingCoef(GMT_fn_hGetVisualMaterial(hMaterial),0,1,xU,xV);

		return (p_stTree);
	}
	else if (eProcedureId==eProc_ScrollingOnOff) {
		unsigned char bOn;

		M_EvalNextParameter(&stParam);
		bOn=M_GetSetParam_ucValue(&stParam);

		GLI_xSetMaterialTextureScrollingOnOff(GMT_fn_hGetVisualMaterial(hMaterial),bOn);

		return (p_stTree);
	}
  else if (eProcedureId==eProc_FixeDecalageTexture)
	{
		MTH_tdxReal xU,xV;

		M_EvalNextParameter(&stParam);
		xU=M_GetSetParam_xValue(&stParam);
		xU=MTH_M_xMul(xU,0.01f);
		M_EvalNextParameter(&stParam);
		xV=M_GetSetParam_xValue(&stParam);
		xV=MTH_M_xMul(xV,0.01f);

    GLI_xSetMaterialTextureDecalage(GMT_fn_hGetVisualMaterial(hMaterial),0,2,xU,xV);

		return (p_stTree);
	}
	else if (eProcedureId==eProc_ScrollingPause) {
		unsigned char bOn;

		M_EvalNextParameter(&stParam);
		bOn=M_GetSetParam_ucValue(&stParam);

    GLI_xSetMaterialTextureScrollingOnOff(GMT_fn_hGetVisualMaterial(hMaterial), bOn?3:1);

		return (p_stTree);
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stRLIProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	MS_tdxHandleToMSLight hMSLight ;
	tdstGetSetParam stParam;
	long lIndex1 = -1;
	long lIndex2 = -1;
	long lNbRLI = -1;
	long lPercent = -1;

  HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hMSLight = M_GetMSHandle(hNewSuperObjPerso,MSLight);

	switch(eProcedureId) {
		case eProc_NoRLI :
			lNbRLI   = 0 ;
			lIndex1  = 0 ;
			lIndex2  = 0 ;
			lPercent = 0 ;
			break ;
		case eProc_FixeRLI :
			lNbRLI   = 1 ;
			M_EvalNextParameter(&stParam);
			lIndex1  = M_GetSetParam_lValue(&stParam);
			lIndex2  = 0 ;
			lPercent = 0 ;
			break ;
		case eProc_BlendRLI :
			lNbRLI   = 2 ;
			M_EvalNextParameter(&stParam);
			lIndex1  = M_GetSetParam_lValue(&stParam);
			M_EvalNextParameter(&stParam);
			lIndex2  = M_GetSetParam_lValue(&stParam) ;
			M_EvalNextParameter(&stParam);
			lPercent = M_GetSetParam_lValue(&stParam) ;
			break ;
	default:
break;
	}
	fn_vMSLightSetRLIParameter ( hMSLight, lNbRLI, lIndex1, lIndex2, lPercent) ;
	return p_stTree;
}

tdstNodeInterpret *__cdecl fn_p_stManageFrame(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam		;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch(eProcedureId) {

	case eProc_ChangeCurrFrame :
		{
			short wFrame;

			M_EvalNextParameter(&stParam);
			wFrame = M_GetSetParam_wValue(&stParam);
			;

			PLA_fn_vSetCurrFrame(hNewSuperObjPerso, (short) ((wFrame == PLA_C_wRandomFrame) ? -1 : wFrame));
		}
		return(p_stTree);
		break;

	case eProc_ChangeRandomFrame :
		PLA_fn_vSetCurrFrame(hNewSuperObjPerso,PLA_C_wRandomFrame);
		return(p_stTree);
		break;

	default:
		break;
	}
	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSPOSuperimpoed(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch ( eProcedureId )
	{
	case eProc_ReleaseSuperimposed:
		HIE_fn_SO_vClearSuperimposedFlag(hNewSuperObjPerso);

		fn_vSectInfoSetCurrentSector(
			M_GetMSHandle(hNewSuperObjPerso,SectInfo),
			fn_h_SectInfoGetCurrentSector(M_GetMSHandle(g_stEngineStructure.g_hMainActor,SectInfo))
		);
		fn_vInsertObjectInSectorList(fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hNewSuperObjPerso,SectInfo)),hNewSuperObjPerso);
		return p_stTree;
		break;

	case eProc_SetSuperimposed:
		{
			POS_tdstCompletePosition *hPersoGlobalMatrix ;
			long lX, lY, lZ ;
			MTH_tdxReal xX, xY, xZ ;
			MTH3D_tdstVector stVertex;
			MS_tdxHandleToDynam h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
			HIE_fn_SO_vSetSuperimposedFlag(hNewSuperObjPerso);

			fn_vRemoveObjectInSectorList(hNewSuperObjPerso);

			hPersoGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);

			M_EvalNextParameter(&stParam);
			lX = M_GetSetParam_lValue(&stParam);
			M_EvalNextParameter(&stParam);
			lY = M_GetSetParam_lValue(&stParam);
			M_EvalNextParameter(&stParam);
			lZ = M_GetSetParam_lValue(&stParam);

			xX = MTH_M_xMul( MTH_M_xLongToReal(lX), MTH_M_xConstFloatToReal(0.001f) ) ;
			xY = MTH_M_xMul( MTH_M_xLongToReal(lY), MTH_M_xConstFloatToReal(0.001f) ) ;
			xZ = MTH_M_xMul( MTH_M_xLongToReal(lZ), MTH_M_xConstFloatToReal(0.001f) ) ;

			GLI_vGet3DVertexFromScreenPos(&g_stEngineStructure.stFixViewportAttr, &stVertex, xX, xY, xZ);
			POS_fn_vSetTranslationVector(hPersoGlobalMatrix,&stVertex);

			hPersoGlobalMatrix->ulType = 4;
			hPersoGlobalMatrix->stTransformMatrixPriv.stCol_2.xZ = hPersoGlobalMatrix->stTransformMatrixPriv.stCol_0.xX =
				MTH_M_xMul(MTH_M_xLongToReal(AI_TA_dwScreenWidth), MTH_M_xConstFloatToReal(1.0f/640.0f));

			if ( h_Dynam )
			{
				DNM_tdstDynamics *p_stDynamics = fn_p_stDynamGetDynamics(h_Dynam);
				MEC_vInitTranslation( p_stDynamics, hNewSuperObjPerso, &stVertex ) ;
			}
			HIE_fn_vComputeNewRelativeMatrix(hNewSuperObjPerso);
		}
		return p_stTree;
		break;

	case eProc_SetSuperimposed2:
		{
			POS_tdstCompletePosition *hPersoGlobalMatrix ;
			MTH3D_tdstVector stVertex;
			MS_tdxHandleToDynam h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
			HIE_fn_SO_vSetSuperimposedFlag(hNewSuperObjPerso);

			fn_vRemoveObjectInSectorList(hNewSuperObjPerso);

			hPersoGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso);

			M_EvalNextParameter(&stParam);
			stVertex.xX = M_GetSetParam_xValue(&stParam);
			M_EvalNextParameter(&stParam);
			stVertex.xY = M_GetSetParam_xValue(&stParam);
			M_EvalNextParameter(&stParam);
			stVertex.xZ = M_GetSetParam_xValue(&stParam);

			POS_fn_vSetTranslationVector(hPersoGlobalMatrix,&stVertex);

			if ( h_Dynam )
			{
				DNM_tdstDynamics *p_stDynamics = fn_p_stDynamGetDynamics(h_Dynam);
				MEC_vInitTranslation( p_stDynamics, hNewSuperObjPerso, &stVertex ) ;
			}
			HIE_fn_vComputeNewRelativeMatrix(hNewSuperObjPerso);
		}
		return p_stTree ;
		break;

	case eProc_SwitchSuperimposedTab:
		{
		  long lParam ;

		  M_EvalNextParameter(&stParam);
		  lParam = M_GetSetParam_lValue(&stParam);
		  HIE_fn_SO_SwitchSuperImposedTab(lParam) ;
		}
		return (p_stTree) ;
		break;

	default:
		break;
	}
	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x00471370 */
tdstNodeInterpret *__cdecl fn_p_stSetSPOCoordinates(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam		;
	HIE_tdxHandleToSuperObject hSpo;
	MTH3D_tdstVector * p_stCoordinates;

	M_EvalNextParameter(&stParam);
	hSpo=M_GetSetParam_SuperObjectValue(&stParam);

	M_EvalNextParameter(&stParam);
	p_stCoordinates=&M_GetSetParam_stVectorValue(&stParam);

	if (eProcId == eProc_SetSPOCoordinates) {

		if (HIE_fn_bIsSuperObjectValid(hSpo))
			POS_fn_vSetTranslationVector(HIE_fn_hGetSuperObjectMatrix(hSpo),p_stCoordinates);

		return (p_stTree);
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x004713E0 */
tdstNodeInterpret *__cdecl fn_p_stMiscProcOnTypeOfWP(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	long                       lTypeOfWP, lIndex;
	WP_tdHandleOfGraph         hGraph;
	WP_tdhWayPoint		         hWayPoint;
	WP_tdhGraphNode            hCurrentNode, hTheNode;
	long lValue;

	M_EvalNextParameter(&stParam);
	hGraph = M_GetSetParam_GraphValue(&stParam) ;

	M_EvalNextParameter( &stParam );
	hWayPoint = M_GetSetParam_WayPointValue(&stParam) ;

	lTypeOfWP = 0L;

	M_EvalNextParameter( &stParam );
	lTypeOfWP = (long)M_GetSetParam_CapsValue(&stParam);

	M_EvalNextParameter(&stParam);
	lValue = (unsigned char) M_GetSetParam_lValue(&stParam);

	lIndex = -1;
	hTheNode = (WP_tdhGraphNode)NULL;

	LST2_M_DynamicForEachElementOf(&hGraph->m_hListOfNode, hCurrentNode, lIndex)
	{
		if ( hCurrentNode->m_hWayPoint == hWayPoint )
		{
			hTheNode = hCurrentNode;
			break ;
		}
	}

	if (lValue == 2)
	{
		LST2_M_DynamicForEachElementOf(&hGraph->m_hListOfNode, hCurrentNode, lIndex)
		{
			hCurrentNode->m_lTypeOfWP &= ~lTypeOfWP;
		}
	}
	if (lValue == 3)
	{
		LST2_M_DynamicForEachElementOf(&hGraph->m_hListOfNode, hCurrentNode, lIndex)
		{
			hCurrentNode->m_lTypeOfWP = 0;
		}
	}

	if ( !hTheNode )
		return(p_stTree);

	switch (lValue)
	{
	case 0:
	case 2:
		hTheNode->m_lTypeOfWP |= lTypeOfWP;
		break;

	case 1:
	case 3:
		hTheNode->m_lTypeOfWP = lTypeOfWP;
		break;

	case 4:
		hTheNode->m_lTypeOfWP &= ~lTypeOfWP;;

	case 5:
		hTheNode->m_lTypeOfWP = 0;
		break;
	}
	return(p_stTree);
}

/* 0x00471500 */
tdstNodeInterpret *__cdecl fn_p_stTractionFactorProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	unsigned char ucTractionFactor;
	struct tdstEngineObject_ * hEngineObj;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hEngineObj = M_GetEngineObject(hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	ucTractionFactor = (unsigned char) M_GetSetParam_ucValue(&stParam);

	switch(eProcedureId)
	{
	case eProc_SetTractionFactor :
		fn_vStandardGameSetTractionFactor(hEngineObj->h_StandardGame, ucTractionFactor);
		return(p_stTree);
		break;

	default:
		break;
	}
	return(p_stTree);
}

/* 0x00471570 */
tdstNodeInterpret *__cdecl fn_p_stTurnToPosition(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam		;
	MTH3D_tdstVector stPosition,stLocalPosition,stPersoDirection,stCrossProd;
	MTH_tdxReal xMaxAngle,xAngle;
	POS_tdstCompletePosition mGlobalToPerso;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	stPosition=M_GetSetParam_stVectorValue(&stParam);

	M_EvalNextParameter(&stParam);

	xMaxAngle=M_ReturnParam_xValue(&stParam);
	xMaxAngle=MTH_M_xDegToRad(MTH_M_xAbs(xMaxAngle));

	POS_fn_vInvertMatrix(&mGlobalToPerso,HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso));

	POS_fn_vMulMatrixVertex(&stLocalPosition,&mGlobalToPerso,&stPosition);

	if (MTH3D_M_bIsNullVector(&stLocalPosition))
		return (p_stTree);
	MTH3D_M_vSetVectorElements(&stPersoDirection,MTH_C_ZERO,MTH_C_MinusONE,MTH_C_ZERO);
	MTH3D_M_vSetZofVector(&stLocalPosition,MTH_C_ZERO);

	xAngle=MTH3D_M_xDotProductVector(&stPersoDirection,&stLocalPosition);
	xAngle=MTH_M_xDiv(xAngle, MTH3D_M_xNormVector(&stLocalPosition));
	xAngle=MTH_M_xACos(xAngle);

	if (eProcId == eProc_TurnToPositionSpeed) {
		xMaxAngle=MTH_M_xMul(xMaxAngle,MTH_M_xMul(MTH_M_xLongToReal(g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime),MTH_M_xConstFloatToReal(0.001f)));
	}

	xAngle=MTH_M_xMin(xAngle,xMaxAngle);

	MTH3D_M_vCrossProductVectorWithoutBuffer(&stCrossProd,&stPersoDirection,&stLocalPosition);
	if (MTH_M_bLess(MTH3D_M_xGetZofVector(&stCrossProd),MTH_C_ZERO))
		xAngle=MTH_M_xNeg(xAngle);

	if (!fn_ucInternalTurn(hNewSuperObjPerso,xAngle)) {
		fn_vSetProcedureActionReturn(C_ACTION_ENGINE_STOP);
	}

	return(p_stTree);
}

/* 0x00471780 */
tdstNodeInterpret *__cdecl fn_p_stFreezeAnim(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcId=M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch(eProcId)
	{

	case eProc_FreezeAnim :
		ANI_fn_vFreeze(hNewSuperObjPerso);
		return(p_stTree);
		break;

	case eProc_UnFreezeAnim :
		ANI_fn_vUnFreeze(hNewSuperObjPerso);
		return(p_stTree);
		break;

	default:
		break;
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

/* 0x004717F0 */
tdstNodeInterpret *__cdecl fn_p_stFixePositionFade(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
  tdstGetSetParam				stParam;
  HIE_tdxHandleToSuperObject	hSpo;
  MTH3D_tdstVector stVertex ;
  MTH_tdxReal xX, xY, xZ ;
  long lX, lY, lZ ;
  POS_tdstCompletePosition *hPersoGlobalMatrix ;

  M_EvalNextParameter(&stParam);
  hSpo=M_GetSetParam_SuperObjectValue(&stParam);

  HIE_fn_SO_vSetSuperimposedFlag(hSpo) ;

  fn_vRemoveObjectInSectorList(hSpo);

  hPersoGlobalMatrix = HIE_fn_hGetSuperObjectMatrix(hSpo);

  M_EvalNextParameter(&stParam);
  lX = M_GetSetParam_lValue(&stParam);
  M_EvalNextParameter(&stParam);
  lY = M_GetSetParam_lValue(&stParam);
  M_EvalNextParameter(&stParam);
  lZ = M_GetSetParam_lValue(&stParam);

  xX = MTH_M_xMul( MTH_M_xLongToReal(lX), 0.01f ) ;
  xY = MTH_M_xMul( MTH_M_xLongToReal(lY), 0.01f ) ;
  xZ = MTH_M_xMul( MTH_M_xLongToReal(lZ), 0.001f ) ;

  GLI_vGet3DVertexFromScreenPos ( &g_stEngineStructure.stFixViewportAttr, &stVertex, xX, xY, xZ ) ;
  POS_fn_vSetTranslationVector(hPersoGlobalMatrix,&stVertex);

  hPersoGlobalMatrix->ulType = 4;
  hPersoGlobalMatrix->stTransformMatrixPriv.stCol_2.xZ = hPersoGlobalMatrix->stTransformMatrixPriv.stCol_0.xX = AI_TA_dwScreenWidth * (1.0f/640.0f);

  return p_stTree;
}

int fni_CompareIntegerLess(const void *_pv_Elem1, const void *_pv_Elem2)
{
    long *p_lElement1 = (long *)_pv_Elem1;
    long *p_lElement2 = (long *)_pv_Elem2;

    return (*p_lElement2 < *p_lElement1) ? -1 : (*p_lElement2 == *p_lElement1) ? 0 : 1;
}

int fni_CompareIntegerGreater(const void *_pv_Elem1, const void *_pv_Elem2)
{
    long *p_lElement1 = (long *)_pv_Elem1;
    long *p_lElement2 = (long *)_pv_Elem2;

    return (*p_lElement2 > *p_lElement1) ? -1 : (*p_lElement2 == *p_lElement1) ? 0 : 1;
}

int fni_CompareFloatGreater(const void *_pv_Elem1, const void *_pv_Elem2)
{
    MTH_tdxReal *p_xElement1 = (MTH_tdxReal *)_pv_Elem1;
    MTH_tdxReal *p_xElement2 = (MTH_tdxReal *)_pv_Elem2;

    return (MTH_M_bGreater(*p_xElement2, *p_xElement1)) ? -1 : (MTH_M_bEqual(*p_xElement2, *p_xElement1)) ? 0 : 1;
}

int fni_CompareFloatLess(const void *_pv_Elem1, const void *_pv_Elem2)
{
    MTH_tdxReal *p_xElement1 = (MTH_tdxReal *)_pv_Elem1;
    MTH_tdxReal *p_xElement2 = (MTH_tdxReal *)_pv_Elem2;

    return (MTH_M_bLess(*p_xElement2, *p_xElement1)) ? -1 : (MTH_M_bEqual(*p_xElement2, *p_xElement1)) ? 0 : 1;
}

tdstNodeInterpret *__cdecl fn_p_stSortArray(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
  tdstGetSetParam			stParam;
  tdstArray					*p_stArray;
  unsigned char				ucVarId;
  long						lNbElements;
  long						lType;
  int (*p_fnCompare)(const void *, const void *);

  ucVarId = (unsigned char) M_ucVarIdInterpret(p_stTree);
  p_stTree ++;
  p_stArray = (tdstArray*) M_GetDsgVarAddr(AI_M_stGetMindOfSuperObj(p_SuperObjPerso),ucVarId);

  M_EvalNextParameter(&stParam);
  lNbElements = M_GetSetParam_lValue(&stParam);

  M_EvalNextParameter(&stParam);
  lType = M_GetSetParam_lValue(&stParam);

  if (lNbElements > (long)p_stArray->ucMaxSize)
	lNbElements = (long)p_stArray->ucMaxSize;

  switch(p_stArray->eType)
  {
  case eDsgVarType_Integer:
	  {

		  if (lType)
			p_fnCompare = fni_CompareIntegerGreater;
		  else
			p_fnCompare = fni_CompareIntegerLess;
		  break;
	  }
  case eDsgVarType_Float:
	  {

		  if (lType)
			p_fnCompare = fni_CompareFloatGreater;
		  else
			p_fnCompare = fni_CompareFloatLess;
		  break;
	  }
  default :
	  {
		  return p_stTree;
		  break;
	  }
  }

  qsort((void *)p_stArray->d_ArrayElement, (int)lNbElements, C_SizeOfArrayElement, p_fnCompare);
  return p_stTree;
}

tdstNodeInterpret *__cdecl fn_p_stActiveJoystickAnal(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcId=M_eProcedureIdInterpret(p_stTree-1);

	switch(eProcId)
	{

	case eProc_ActiveJoystickAnal :
		IPT_fn_vDesactiveJoystickAndPadControl();

		IPT_fn_vActiveJoystickControl();

		return(p_stTree);
		break;

	case eProc_UnActiveJoystickAnal :
		IPT_fn_vDesactiveJoystickAndPadControl();
		return(p_stTree);
		break;

	default:
		break;
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSetZDxSize(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam				stParam;
	long						lZoneNumber;
	ACP_tdxHandleOfObject		hGeoObj;
	enum tdeProcedureId_		eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter( &stParam );
	lZoneNumber = (long) M_GetSetParam_lZDMIdValue(&stParam);

	switch(eProcedureId) {

	case eProc_SetZDMSizeSphere:
		hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdm, (unsigned short)(lZoneNumber-1),hNewSuperObjPerso);
		break;

	case eProc_SetZDDSizeCone:
		hGeoObj = fn_hGetGeometricZdxOfTypeAtIndex( C_ucTypeZdd, (unsigned short)(lZoneNumber-1),hNewSuperObjPerso);
		break;

	default:

		M_AIFatalError(E_uwAIFatalNotValidProcedure);
		return(p_stTree);
		break;
	}

	if( hGeoObj )
	{
		switch(eProcedureId)
		{

		case eProc_SetZDMSizeSphere:
			if (*hGeoObj->d_xListOfElementsTypes == GEO_C_xElementSpheres)
			{
				MTH_tdxReal xRadius;

				M_EvalNextParameter( &stParam );
				xRadius=M_GetSetParam_xValue(&stParam);
				M_AI_DEBUG_ASSERT(MTH_M_bGreater(xRadius,MTH_C_ZERO),E_uwAIFatalInvalidParameter);

				GEO_vSetRadiusOfIndexedSphere (hGeoObj,0,0,xRadius);
			}
			return p_stTree;
			break;

		case eProc_SetZDDSizeCone:
			if (*hGeoObj->d_xListOfElementsTypes == GEO_C_xElementCones)
			{
				MTH_tdxReal xAngle,xHeight,xRadius;
				MTH3D_tdstVector stBasePoint,stTopPoint,stVector;
				ACP_tdxIndex xBasePoint,xTopPoint;

				M_EvalNextParameter( &stParam );
				xAngle=M_GetSetParam_xValue(&stParam);
				M_AI_DEBUG_ASSERT(MTH_M_bGreater(xAngle,MTH_C_ZERO)&&MTH_M_bLess(xAngle,MTH_M_xConstFloatToReal(90.0f)),E_uwAIFatalInvalidParameter);

				M_EvalNextParameter( &stParam );
				xHeight=M_GetSetParam_xValue(&stParam);
				M_AI_DEBUG_ASSERT(!MTH_M_bIsNull(xHeight),E_uwAIFatalInvalidParameter);

				GEO_vGetPointsOfIndexedCone(hGeoObj,0,0,&xBasePoint,&xTopPoint);
				GEO_vGetPointOfObject(hGeoObj,&stBasePoint,xBasePoint);
				GEO_vGetPointOfObject(hGeoObj,&stTopPoint,xTopPoint);

				MTH3D_M_vSubVector(&stVector,&stBasePoint,&stTopPoint);
				MTH3D_M_vNormalizeVector(&stVector,&stVector);
				MTH3D_M_vMulScalarVector(&stVector,xHeight,&stVector);

				if (MTH_M_bGreater(xHeight,MTH_C_ZERO))
				{
					MTH3D_M_vAddVector(&stBasePoint,&stTopPoint,&stVector);
					GEO_vSetPointOfObject(hGeoObj,&stBasePoint,xBasePoint);
				}

				else
				{
					MTH3D_M_vAddVector(&stTopPoint,&stBasePoint,&stVector);
					GEO_vSetPointOfObject(hGeoObj,&stTopPoint,xTopPoint );
				}

				xRadius=MTH_M_xMul(MTH_M_xAbs(xHeight),MTH_M_xTan(MTH_M_xDegToRad(xAngle)));
				GEO_vSetRadiusOfIndexedCone(hGeoObj,0,0,xRadius);
			}
			return p_stTree;
			break;
		default:
			break;
		}
	}

	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSetSoundVolume(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcId = M_eProcedureIdInterpret(p_stTree-1);
	long lVolume;
	tdstGetSetParam	stParam;

	switch ( eProcId )
	{

	case eProc_SetSoundVolumeAnim :
		{

			HIE_tdxHandleToSuperObject hNewSuperObjPerso;
			fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId),p_SuperObjPerso,&hNewSuperObjPerso);

			M_EvalNextParameter(&stParam);
			lVolume = M_GetSetParam_lValue(&stParam);

			M_AI_DEBUG_ASSERT((lVolume>=0) && (lVolume<128),E_uwAIFatalInvalidParameter);

			SND_fn_vChangeVolumeSound((SND_tdxHandle)hNewSuperObjPerso,g_lSoundObjectTypeAnim,lVolume);
		}
		return(p_stTree);
		break;

	case eProc_SetSoundVolumeMusic :

		M_EvalNextParameter(&stParam);
		lVolume = M_GetSetParam_lValue(&stParam);

		M_AI_DEBUG_ASSERT((lVolume>=0) && (lVolume<128),E_uwAIFatalInvalidParameter);

		SND_fn_vChangeVolumeSound((long)SND_C_OBJET_FANTOME,g_lSoundObjectTypeMusic,lVolume);
		return(p_stTree);
		break;

	case eProc_SetSoundVolumeAmbiance :

		M_EvalNextParameter(&stParam);
		lVolume = M_GetSetParam_lValue(&stParam);

		M_AI_DEBUG_ASSERT((lVolume>=0) && (lVolume<128),E_uwAIFatalInvalidParameter);

		SND_fn_vChangeVolumeSound((long)SND_C_OBJET_FANTOME,g_lSoundObjectTypeAnim,lVolume);

		return(p_stTree);
		break;

	default:
		break;
	}

	M_AIFatalError(E_uwAIFatalNotValidFunction);
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSetDopplerEffect(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

	tdstGetSetParam	stParam;
	MTH_tdxReal xDoppler;

	M_EvalNextParameter(&stParam);
	xDoppler = M_GetSetParam_xValue(&stParam);

	SND_fn_vSetDopplerFactorSound(M_DoubleToRealSnd(xDoppler));
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stPauseSound(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcId = M_eProcedureIdInterpret(p_stTree-1);

	switch(eProcId)
	{
	case eProc_PauseSound :
		SND_fn_vPauseSound();
		break;
	case eProc_ResumeSound :
		SND_fn_vResumeSound();
		break;
	case eProc_StopMenuSound :
		SND_fn_vKillAllObjectTypeSound(g_lSoundObjectTypeMenu);
		break;

	default:
		break;

	}

	return(p_stTree);
}
tdstNodeInterpret *__cdecl fn_p_stPlayDemo(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam stParam;
    char               szMapName[40];
    char              *p_cMapName;
    char              *p_cDollar;

    M_EvalNextParameter(&stParam);
    p_cMapName = fn_szGetStringFromTextOrStringParam(&stParam);
    fn_lGetSubMapNumber();
    if (*p_cMapName == '*')
    {
        strcpy(szMapName, fn_p_szGetLevelName());
        p_cDollar = strchr(p_cMapName, '$');
    }
    else
    {
        strcpy(szMapName, p_cMapName);
        p_cDollar = strchr(szMapName, '$');
        if (p_cDollar != NULL)
        {
            *p_cDollar = '\0';
        }
    }

    M_EvalNextParameter(&stParam);
    fn_szGetStringFromTextOrStringParam(&stParam);

    M_EvalNextParameter(&stParam);

    M_EvalNextParameter(&stParam);
    fn_szGetStringFromTextOrStringParam(&stParam);
    return p_stTree;
}

/* 0x00471FB0 */
tdstNodeInterpret *__cdecl fn_p_stSetTooFarLimit(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	long lValue;
	struct tdstEngineObject_ * hEngineObj;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hEngineObj = M_GetEngineObject(hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	lValue = M_GetSetParam_lValue(&stParam);

	if(hEngineObj && hEngineObj->h_StandardGame)
	{
		fn_vStandardGameSetTooFarLimit(hEngineObj->h_StandardGame,(unsigned char)lValue);
	}
	return(p_stTree);
}

/* 0x00472020 */
tdstNodeInterpret *__cdecl fn_p_stSetTransparencyZone(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	long lValueMin,lValueMax;
	struct tdstEngineObject_ * hEngineObj;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	hEngineObj = M_GetEngineObject(hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	lValueMin = M_GetSetParam_lValue(&stParam);

	M_EvalNextParameter(&stParam);
	lValueMax = M_GetSetParam_lValue(&stParam);

	if(hEngineObj && hEngineObj->h_StandardGame)
	{
		fn_vStandardGameSetTransparencyZoneMin(hEngineObj->h_StandardGame,(unsigned char)lValueMin);
		fn_vStandardGameSetTransparencyZoneMax(hEngineObj->h_StandardGame,(unsigned char)lValueMax);
	}
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stBaseFrequenceForMenu(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;

    M_EvalNextParameter(&stParam);
    GLI_vSetSinEffetBase(M_GetSetParam_xValue(&stParam));
    return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stSaveSinusEffectContext(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

  if ( eProcedureId == eProc_SaveSinusContext) {
	GLI_vSaveSinusContext () ;
  }
  else {
	GLI_vRestoreSinusContext () ;
  }

	return(p_stTree);
}

/* 0x00472100 */
tdstNodeInterpret *__cdecl fn_p_stTurnPersoProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;

	MS_tdxHandleToDynam h_Dynam;
	struct DNM_stDynamics *p_stDynamic;
	HIE_tdxHandleToSuperObject p_stAimedObject;
	MTH3D_tdstVector stVertexDirection,stVertex1;
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);

	p_stAimedObject=M_GetSetParam_p_stSupObjValue(&stParam);

	SAF_M_AssertWithMsg(p_stAimedObject, "l'acteur specifie est nul");

	h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);
	if (h_Dynam)
	{
		p_stDynamic = fn_p_stDynamGetDynamics(h_Dynam);
		if (p_stDynamic)
		{

			POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso),&stVertex1);

			switch(eProcedureId)
			{

				case eProc_DeltaTurnPerso:
				{
					MTH_tdxReal xDX,xDY,xDZ;

					M_EvalNextParameter(&stParam);
					xDX=M_ReturnParam_xValue(&stParam);

					M_EvalNextParameter(&stParam);
					xDY=M_ReturnParam_xValue(&stParam);

					M_EvalNextParameter(&stParam);
					xDZ=M_ReturnParam_xValue(&stParam);

					MTH3D_M_vSetVectorElements(&stVertexDirection, xDX, xDY, xDZ);
					POS_fn_vMulMatrixVertex(&stVertexDirection,HIE_fn_hGetSuperObjectGlobalMatrix(p_stAimedObject),&stVertexDirection);
				}
				break;

				case eProc_TurnPerso:
					POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(p_stAimedObject),&stVertexDirection);
					break;
				default:
					return(p_stTree);
				}

			MTH3D_M_vSubVector(&stVertexDirection, &stVertexDirection, &stVertex1);
			MEC_vTurnAbsolute (p_stDynamic,&stVertexDirection);
		}
	}

	return (p_stTree);
}

/* 0x00472290 */
tdstNodeInterpret *__cdecl fn_p_stChangeActionProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam stParam;
	tdxHandleToState h_WantedState;
	ACP_tdxBool bHandleSkippedEventsIfRelevant ;

	enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);
	h_WantedState=M_GetSetParam_ActionValue(&stParam);

	if ( eProcedureId == eProc_ChangeActionWithEvents )
	{
		M_EvalNextParameter ( & stParam ) ;
		bHandleSkippedEventsIfRelevant = M_GetSetParam_lValue ( & stParam ) ;
	}
	else
		bHandleSkippedEventsIfRelevant = FALSE ;

	if ( PLA_fn_bSetNewState ( hNewSuperObjPerso , h_WantedState , ( ACP_tdxBool ) ( eProcedureId == eProc_ChangeActionForce ) , bHandleSkippedEventsIfRelevant , FALSE ) )
	{
		MS_tdxHandleToDynam h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);

		if ( h_Dynam )
		{
			struct DNM_stDynamics *p_stDynamics = fn_p_stDynamGetDynamics(h_Dynam);
			if ( p_stDynamics )
			{
				DNM_tdxHandleToMecIdentityCard hIdCard = fn_hGetStateMechanicsIdCard (h_WantedState);
				if ( DNM_M_pDynamicsGetCurrentIdCard(p_stDynamics) != hIdCard )
				{
					DNM_fn_vChangeIdCard(p_stDynamics, hIdCard);
				}
			}
		}
	}
	else
	{
		fn_vSetProcedureActionReturn(C_ACTION_ENGINE_STOP_RULE);
	}

	return(p_stTree);
}

/* 0x00472370 */
tdstNodeInterpret *__cdecl fn_p_stChangeActionRandomProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;
	tdxHandleToState h_WantedState;

	M_EvalNextParameter(&stParam);
	h_WantedState=M_GetSetParam_ActionValue(&stParam);

  if ( PLA_fn_bSetNewStateWithRandom(p_SuperObjPerso, h_WantedState) )
	{
		MS_tdxHandleToDynam h_Dynam = M_GetMSHandle(p_SuperObjPerso,Dynam);

		if ( h_Dynam )
		{
			struct DNM_stDynamics *p_stDynamics = fn_p_stDynamGetDynamics(h_Dynam);
			if ( p_stDynamics )
			{
				DNM_tdxHandleToMecIdentityCard hIdCard = fn_hGetStateMechanicsIdCard (h_WantedState);
				if ( DNM_M_pDynamicsGetCurrentIdCard(p_stDynamics) != hIdCard )
				{
					DNM_fn_vChangeIdCard(p_stDynamics, hIdCard);
				}
			}
		}
	}
	else
	{
		fn_vSetProcedureActionReturn(C_ACTION_ENGINE_STOP_RULE);
	}
	return(p_stTree);
}

/* 0x00472400 */
tdstNodeInterpret *__cdecl fn_p_stDisplayProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);

	long lValue;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	switch(eProcedureId)
	{
	case eProc_DefaultDisplay :
		lValue = HIE_fn_lGetSuperObjectDrawMask(hNewSuperObjPerso);
		lValue = (lValue | GLI_C_lIsNotGrided);
		fn_v3dDataSetDrawMask(M_GetMSHandle(hNewSuperObjPerso,3dData), lValue);
		HIE_fn_vSetSuperObjectDrawMask(hNewSuperObjPerso, lValue);
		break;

	default:
		break;
	}
	return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stTransparenceProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_		eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam				stParam;
	MTH_tdxReal					xValue;
	long						lValue;
	long						lMode;
	ACP_tdxBool					bModule= FALSE;

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	HIE_tdxHandleToSuperObject hModule = NULL;
	fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stParam);

	switch(eProcedureId)
	{
	case eProc_SetModuleTransparency:
	case eProc_SetModuleTransparency2:
		{
			CHN_tdxHandleToChannelArray hChannelArray;
			unsigned short			uwChannelNumber;

			if ( eProcedureId == eProc_SetModuleTransparency )
			{
				uwChannelNumber = (unsigned short) M_GetSetParam_lModuleValue(&stParam);
			}
			else
			{
				uwChannelNumber = (unsigned short) M_GetSetParam_lValue(&stParam);
			}
			M_EvalNextParameter(&stParam);

			hChannelArray = fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso, 3dData));
			if (hChannelArray == NULL)
				break;
			else
			{
				hNewSuperObjPerso = fn_hGetSuperObjectInChannel(hChannelArray,uwChannelNumber);
				if (hNewSuperObjPerso==NULL)
					break;
			}
			HIE_fn_SO_vSetFlags(hNewSuperObjPerso, HIE_fn_SO_ulGetFlags(hNewSuperObjPerso) | HIE_C_Flag_ModuleTransparency);
		}
	case eProc_SetTransparency :
		{
			xValue = M_ReturnParam_xValue(&stParam);
			if (MTH_M_bLessZero(xValue))
				xValue = MTH_C_ZERO;
			else
				if (MTH_M_bGreater(xValue, MTH_M_xLongToReal(255)))
					xValue = MTH_M_xLongToReal(255);
			HIE_fn_vSetSuperObjectTransparenceLevel(hNewSuperObjPerso, xValue);

			if (eProcedureId== eProc_SetTransparency)
			{

					PLA_fn_vUpdateTransparencyForModules(hNewSuperObjPerso);
			}
		}
		break;

	case eProc_ModuleTransparentDisplay:
	case eProc_ModuleTransparentDisplay2:
		{
			CHN_tdxHandleToChannelArray	hChannelArray;
			unsigned short			uwChannelNumber;

			if ( eProcedureId == eProc_ModuleTransparentDisplay )
			{
				uwChannelNumber = (unsigned short) M_GetSetParam_lModuleValue(&stParam);
			}
			else
			{
				uwChannelNumber = (unsigned short) M_GetSetParam_lValue(&stParam);
			}
			M_EvalNextParameter(&stParam);

			hChannelArray = fn_h3dDataGetChannelSOList(M_GetMSHandle(hNewSuperObjPerso, 3dData));
			if (hChannelArray == NULL)
				break;
			else
			{
				hModule = fn_hGetSuperObjectInChannel(hChannelArray,uwChannelNumber);
				if (hModule==NULL)
					break;
			}
			bModule = TRUE;
		}
	case eProc_TransparentDisplay :
		{
			lValue = HIE_fn_lGetSuperObjectDrawMask(hNewSuperObjPerso);
			lMode = M_GetSetParam_lValue(&stParam);
			if (lMode)
			{
				lValue = (lValue & ~GLI_C_lIsNotGrided);
			}
			else
			{
				lValue = (lValue | GLI_C_lIsNotGrided);
				if (bModule)
					HIE_fn_SO_vSetFlags(hModule, HIE_fn_SO_ulGetFlags(hModule) & ~HIE_C_Flag_ModuleTransparency);
			}
			if (!bModule)
			{
				fn_v3dDataSetDrawMask(M_GetMSHandle(hNewSuperObjPerso,3dData), lValue);
				HIE_fn_vSetSuperObjectDrawMask(hNewSuperObjPerso, lValue);

			}
			else
			{
				HIE_fn_vSetSuperObjectDrawMask(hModule, lValue);
			}

		}
		break;

	default:
		break;
	}
	return(p_stTree);
}

/* 0x00472600 */
tdstNodeInterpret *__cdecl fn_p_stVisualGameMaterialProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam;
	GMT_tdxHandleToGameMaterial	hGameMaterial;
	ACP_tdxHandleOfMaterial		hVisualMaterial=NULL;
	tdstNodeInterpret *p_stTreeOrg=p_stTree;

	GEO_tdstColor stColor;
	long lValue=0;

	M_EvalNextParameter(&stParam);
	hGameMaterial=M_GetSetParam_hGameMaterial(&stParam);

	if (hGameMaterial!=NULL)
	{
		hVisualMaterial=GMT_fn_hGetVisualMaterial(hGameMaterial);
	}

	if (hVisualMaterial==NULL)
	{
	  return(fn_p_stSwapNextParameter2(p_stTreeOrg));
	}

	switch(eProcedureId)
	{
	case eProc_SetVisualGMTColor:
		M_EvalNextParameter(&stParam);
		fn_vConvertParamToColor(&stParam,&stColor);
		GLI_xSetMaterialColor(hVisualMaterial,&stColor);
		return(p_stTree);
		break;

	case eProc_SetVisualGMTSpecularExponent:
		M_EvalNextParameter(&stParam);
		GLI_xGetMaterialSpecularCoef(hVisualMaterial,&lValue,&stColor);
		lValue=M_ReturnParam_lValue(&stParam);
		GLI_xSetMaterialSpecularCoef(hVisualMaterial,lValue,&stColor) ;
		return(p_stTree);
		break;

	case eProc_SetVisualGMTSpecularCoef:
		M_EvalNextParameter(&stParam);
		GLI_xGetMaterialSpecularCoef(hVisualMaterial,&lValue,&stColor);
		fn_vConvertParamToColor(&stParam,&stColor);
		GLI_xSetMaterialSpecularCoef(hVisualMaterial,lValue,&stColor) ;
		return(p_stTree);
		break;

	case eProc_SetVisualGMTDiffuseCoef:
		M_EvalNextParameter(&stParam);
		fn_vConvertParamToColor(&stParam,&stColor);
		GLI_xSetMaterialDiffuseCoef(hVisualMaterial,&stColor) ;
		return(p_stTree);
		break;

	case eProc_SetVisualGMTAmbientCoef:
		M_EvalNextParameter(&stParam);
		fn_vConvertParamToColor(&stParam,&stColor);
		GLI_xSetMaterialAmbientCoef(hVisualMaterial, &stColor) ;
		return(p_stTree);
		break;

	case eProc_SetVisualGMTAsChromed:
		M_EvalNextParameter(&stParam);
		GLI_vSetMaterialAsChromed(hVisualMaterial, M_GetSetParam_lValue(&stParam));
		return(p_stTree);
		break;

	case eProc_SetVisualGMTTextureScrollingCoef:
		{
			MTH_tdxReal fUSpeed,fVSpeed;
			M_EvalNextParameter(&stParam);
			fUSpeed=M_ReturnParam_xValue(&stParam);
			M_EvalNextParameter(&stParam);
			fVSpeed=M_ReturnParam_xValue(&stParam);
			GLI_xSetMaterialTextureScrollingCoef(hVisualMaterial, 0   , 1 , fUSpeed , fVSpeed) ;
		}
		return(p_stTree);
		break;

	case eProc_LockVisualGMT:
		M_EvalNextParameter(&stParam);
		GLI_vLockAnimatedTexture(hVisualMaterial);
		return(p_stTree);
		break;

	case eProc_UnlockVisualGMT:
		GLI_vUnLockAnimatedTexture(hVisualMaterial);
		return(p_stTree);
		break;

	case eProc_SetVisualGMTFrame:
		M_EvalNextParameter(&stParam);

		GLI_vSetCurrentAnimatedTextureNumber(hVisualMaterial,M_ReturnParam_lValue(&stParam));
		return(p_stTree);
		break;

	default:
		break;
	}

	return(p_stTree);
}

/* 0x00472930 */
tdstNodeInterpret *__cdecl fn_p_stMenuAndVignetteProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    enum tdeProcedureId_ eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    tdstGetSetParam stParam;

    char *p_szString;

    switch (eProcedureId)
    {
    case eProc_DisplayVignette:
        M_EvalNextParameter(&stParam);
        p_szString = fn_szGetStringFromTextOrStringParam(&stParam);
        fn_vAskToDisplayVignette(p_szString);
        return(p_stTree);
    break ;

    case eProc_DeleteVignette:
        fn_vAskToDisplayVignette(NULL);
        return(p_stTree);
    break ;

    default:
        break;
    }
    return(p_stTree);
}

/* 0x00472990 */
tdstNodeInterpret *__cdecl fn_p_st_FootPath_AddFootPrint(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;

    M_EvalNextParameter(&stParam);
    fn_v_FootPath_Add(p_SuperObjPerso, M_GetSetParam_wValue(&stParam));
    return(p_stTree);
}

/* 0x004729D0 */
tdstNodeInterpret *__cdecl fn_p_st_FootPath_Clear(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

	MS_tdxHandleToMSPrtSrc			hMSPrtSrc;
	GAM_tdxHandleToFootPathEffect	hFootPath;

	hMSPrtSrc = M_GetMSHandle(p_SuperObjPerso,MSPrtSrc);
	if (hMSPrtSrc != NULL)
	{
		hFootPath = fn_hMSPrtSrcGetFootPath( hMSPrtSrc );
		if (hFootPath != NULL)
			fn_v_FootPath_ReInit( hFootPath );
	}
	return(p_stTree);
}

/* 0x00472A00 */
tdstNodeInterpret *__cdecl fn_p_st_SinusEffect_SetFreq(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

  enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam;
	long			lXFreq, lYFreq, lZFreq;

	M_EvalNextParameter(&stParam);
	lXFreq = (ACP_tdxIndex) M_GetSetParam_lValue(&stParam);
	M_EvalNextParameter(&stParam);
	lYFreq = (ACP_tdxIndex) M_GetSetParam_lValue(&stParam);
  lZFreq = 0 ;
  if ( eProcedureId == eProc_SinEffect_SetFreq3D ) {
    M_EvalNextParameter(&stParam);
    lZFreq = (ACP_tdxIndex) M_GetSetParam_lValue(&stParam);
  }

	GLI_fn_SinusEffect_vSetFreq( lXFreq, lYFreq, lZFreq );
	return(p_stTree);
}

/* 0x00472A80 */
tdstNodeInterpret *__cdecl fn_p_st_SinusEffect_SetAmplitude(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stParam;
    MTH3D_tdstVector      p_stAmp;

    M_EvalNextParameter(&stParam);
    p_stAmp = M_GetSetParam_stVertexValue(&stParam);
    p_stAmp.xX = MTH_M_xMul(p_stAmp.xX, MTH_M_xConstFloatToReal(0.1f));
    p_stAmp.xY = MTH_M_xMul(p_stAmp.xY, MTH_M_xConstFloatToReal(0.1f));
    p_stAmp.xZ = MTH_M_xMul(p_stAmp.xZ, MTH_M_xConstFloatToReal(0.1f));
    GLI_fn_SinusEffect_vSetAmplitude(&p_stAmp);
    return(p_stTree);
}

/* 0x00472B00 */
tdstNodeInterpret *__cdecl fn_p_st_SinusEffect_SetRLIParams(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

  enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam;
  MTH_tdxReal xRed, xGreen, xBlue ;

  M_EvalNextParameter(&stParam) ;
  xRed = M_GetSetParam_xValue(&stParam) ;
  M_EvalNextParameter(&stParam) ;
  xGreen = M_GetSetParam_xValue(&stParam) ;
  M_EvalNextParameter(&stParam) ;
  xBlue = M_GetSetParam_xValue(&stParam) ;

  if ( eProcedureId == eProc_SinEffect_SetRLIBase ) {
    GLI_vSetSinusEffectOnRLIBase(xRed, xGreen, xBlue) ;
  }
  else if ( eProcedureId == eProc_SinEffect_SetRLIAmplitude) {
    GLI_vSetSinusEffectOnRLIAmp(xRed, xGreen, xBlue) ;
  }
	return(p_stTree);
}

/* 0x00472BA0 */
tdstNodeInterpret *__cdecl fn_p_st_SinusEffect_SetState(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

	tdstGetSetParam stParam;
	char			cState;
	char			cFlag;

	M_EvalNextParameter(&stParam);
	cState = (ACP_tdxIndex) M_GetSetParam_lValue(&stParam);

	if (cState < 64)
		GLI_fn_SinusEffect_vSetState( cState );
	else
	{
		cFlag = GLI_fn_SinusEffect_vGetFlag();
		switch (cState)
		{
			case 64: cFlag &=  ~C_SinusEffect_cAffectSecondViewPort;	break;
			case 65: cFlag |=  C_SinusEffect_cAffectSecondViewPort;		break;
			case 66: cFlag &=  ~C_SinusEffect_cUseZFactor;				break;
			case 67: cFlag |=  C_SinusEffect_cUseZFactor;				break;
		}
		GLI_fn_SinusEffect_vSetFlag( cFlag );
	}

	return(p_stTree);
}

/* 0x00472C40 */
tdstNodeInterpret *__cdecl fn_p_st_SPO_SetDrawFlag(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hSpo;
	long						lBit;
	long						lMask;
	long						lType;
	long						lDrawMask;

	M_EvalNextParameter(&stParam);
	hSpo=M_GetSetParam_SuperObjectValue(&stParam);
	M_EvalNextParameter(&stParam);
	lBit = M_GetSetParam_lValue(&stParam);
	M_EvalNextParameter(&stParam);
	lType = M_GetSetParam_lValue(&stParam);

	if ( (hSpo != NULL) && (lBit >= 0) && (lBit <= 31 ) )
	{
		lMask = 1 << lBit;

		lDrawMask = HIE_fn_lGetSuperObjectDrawMask( hSpo );

		if (lType == 2)
			lType = (lDrawMask & lMask) ? 0 : 1;

		switch (lType )
		{
			case 0:
				lDrawMask &= ~lMask;
				break;
			case 1:
				lDrawMask |= lMask;
				break;
			default:
				break;
		}
		HIE_fn_vSetSuperObjectDrawMask( hSpo, lDrawMask );
	}
	return(p_stTree);
}

/* 0x00472CD0 */
tdstNodeInterpret *__cdecl fn_p_st_SPO_SetEngineDisplayModeFlag(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

    tdstGetSetParam				stParam;
	long						lBit;
	long						lMask;
	long						lType;

	M_EvalNextParameter(&stParam);
	lBit = M_GetSetParam_lValue(&stParam);
	M_EvalNextParameter(&stParam);
	lType = M_GetSetParam_lValue(&stParam);

	if ( (lBit >= 0) && (lBit <= 31 ) )
	{
		lMask = 1 << lBit;

		if (lType == 2)
			lType = (g_stEngineStructure.ulDisplayMode & lMask) ? 0 : 1;

		switch (lType )
		{
			case 0:
				g_stEngineStructure.ulDisplayMode &= ~lMask;
				break;
			case 1:
				g_stEngineStructure.ulDisplayMode |= lMask;
				break;
			default:
				break;
		}
	}
	return(p_stTree);
}

/* 0x00472D60 */
tdstNodeInterpret *__cdecl fn_p_st_ACT_SetDrawFlag(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

	tdstGetSetParam				stParam;
	HIE_tdxHandleToSuperObject	hCharact;
	long						lBit;
	long						lMask;
	long						lType;
	long						lDrawMask;
	MS_tdxHandleTo3dData h3dData;

	M_EvalNextParameter(&stParam);
	hCharact = M_GetSetParam_p_stSupObjValue(&stParam);
	M_EvalNextParameter(&stParam);
	lBit = M_GetSetParam_lValue(&stParam);
	M_EvalNextParameter(&stParam);
	lType = M_GetSetParam_lValue(&stParam);

	if ( (hCharact != NULL) && (lBit >= 0) && (lBit <= 31 ) )
	{
		h3dData = M_GetMSHandle(hCharact,3dData);
		lMask = 1 << lBit;

		lDrawMask = fn_l3dDataGetDrawMask( h3dData );

		if (lType == 2)
			lType = (lDrawMask & lMask) ? 0 : 1;

		switch (lType )
		{
			case 0:
				lDrawMask &= ~lMask;
				break;
			case 1:
				lDrawMask |= lMask;
				break;
			default:
				break;
		}
		HIE_fn_vSetSuperObjectDrawMask( hCharact, lDrawMask );
		fn_v3dDataSetDrawMask(h3dData, lDrawMask );
	}
	return(p_stTree);
}

/* 0x4B9BC4 */
int iNumLoop = 0;

/* 0x00472E20 */
tdstNodeInterpret *__cdecl fn_p_stSkipLoop(tdstNodeInterpret *p_stTreeInit)
{
    register int iLevel = 0;
    register tdstNodeInterpret *p_stTree = p_stTreeInit;

    if (M_NodeToSkip(p_stTreeInit))
        return p_stTreeInit + M_NodeToSkip(p_stTreeInit);

    while( !M_IsTheEndOfTree(p_stTree) )
    {
        if ( M_GetTypeInterpret(p_stTree) == E_ti_Procedure )
        {
            if (M_eProcedureIdInterpret(p_stTree) == eKeyWord_Boucle)
            {
                iLevel++;
            }
            else if (M_eProcedureIdInterpret(p_stTree) == eKeyWord_FinBoucle)
            {
                iLevel--;
                if (iLevel <= 0)
                {
                    p_stTree++;
                    break;
                }
            }
        }
        p_stTree++;
    }
    M_NodeToSkip(p_stTreeInit) = (unsigned short)(p_stTree - p_stTreeInit);
    return p_stTree;
}

/* 0x00472E90 */
tdstNodeInterpret *__cdecl fn_p_stLoopKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstNodeInterpret *p_stTreeInit = p_stTree - 1;
    tdstGetSetParam    stValue;

	SAF_M_AssertWithMsg(iNumLoop < GlobalLoopMax," vous avez plus de 50 boucles imbriquees dans l'IA...\nle moteur a ete limite a 50 !");
    GlobalLoopInit[iNumLoop] = p_stTreeInit;

    M_EvalNextParameter(&stValue);
    GlobalLoopCpt[iNumLoop] = M_GetSetParam_lValue(&stValue);
    if (GlobalLoopCpt[iNumLoop] == 0)
        return fn_p_stSkipLoop(p_stTreeInit);

    GlobalLoopTree[iNumLoop] = p_stTree;
    iNumLoop++;
    return p_stTree;
}

/* 0x00472F00 */
tdstNodeInterpret *__cdecl fn_p_stEndLoopKeyWord(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{

    if (iNumLoop == 0)
        return p_stTree;

    GlobalLoopCpt[iNumLoop - 1]--;
    if (GlobalLoopCpt[iNumLoop - 1] > 0)
        return GlobalLoopTree[iNumLoop - 1];

    iNumLoop--;
    return p_stTree;
}

/* 0x00472F30 */
tdstNodeInterpret *__cdecl fn_p_stBreakKeyword(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam    stValue;
    long                  lValue;

    M_EvalNextParameter(&stValue);
    lValue = M_GetSetParam_lValue(&stValue);
    if (lValue > iNumLoop - 1)
        lValue = iNumLoop - 1;
    p_stTree = fn_p_stSkipLoop(GlobalLoopInit[iNumLoop - lValue - 1]);
    iNumLoop -= (lValue + 1);
    return p_stTree;
}

/* 0x00472F90 */
tdstNodeInterpret *__cdecl fn_p_stNoneProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
  return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stAGOProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    tdstGetSetParam    stParam;
    GMT_tdxHandleToGameMaterial hGameMaterial;
    ACP_tdxHandleOfMaterial hVisualMaterial=NULL;
    MTH3D_tdstVector     *p_stPosition, *p_stDirection;
    MTH3D_tdstVector      stPosition, stDirection;
    unsigned long         PartType;
    MTH_tdxReal           xParameter;

    switch(eProcedureId)
    {
    case eProc_LaunchAGO:

        M_EvalNextParameter(&stParam);
        PartType=M_GetSetParam_ulValue(&stParam);

        M_EvalNextParameter(&stParam);
        p_stPosition = &M_GetSetParam_stVertexValue(&stParam);
        stPosition.xX=p_stPosition->xX;
        stPosition.xY=p_stPosition->xY;
        stPosition.xZ=p_stPosition->xZ;

        M_EvalNextParameter(&stParam);
        p_stDirection = &M_GetSetParam_stVertexValue(&stParam);
        stDirection.xX=p_stDirection->xX;
        stDirection.xY=p_stDirection->xY;
        stDirection.xZ=p_stDirection->xZ;

        M_EvalNextParameter(&stParam);
        hGameMaterial=M_GetSetParam_hGameMaterial(&stParam);
        hVisualMaterial=NULL;
        if (hGameMaterial!=NULL)
        {
        hVisualMaterial=GMT_fn_hGetVisualMaterial(hGameMaterial);
        }

        M_EvalNextParameter(&stParam);
        xParameter = M_ReturnParam_xValue(&stParam);

        AGO_vAddParticle(PartType,&stPosition,&stDirection,hVisualMaterial,xParameter);

        return(p_stTree);
        break ;

    default:
        break;
    }
    return(p_stTree);
}

/* 0x4B9BC8 */
ACP_tdxBool  g_bInGameMenu=FALSE;

/* 0x004730A0 */
tdstNodeInterpret *__cdecl fn_p_stInGameMenuProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam;

	switch(eProcedureId)
	{
		case eProc_SetInGameMenu:
			M_EvalNextParameter(&stParam);
			if (M_GetSetParam_ulValue(&stParam)) g_bInGameMenu=TRUE; else g_bInGameMenu=FALSE;
			return(p_stTree);
		break ;

	default:
		break;
	}
	return(p_stTree);
}
tdstNodeInterpret *__cdecl AI_fn_p_stSetPcEngineFlags(
    HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);
    tdstGetSetParam    stParam;
    switch (eProcedureId)
    {
    case AI_PC_C_SetActualizeClockHookGate:
        M_EvalNextParameter(&stParam);
        a_lCheatCodeVariable[CHEAT_CODE_DELTA_TIME] = (M_GetSetParam_lValue(&stParam) != 0);
        return(p_stTree);
    case AI_PC_C_SetCheat2Enable:
        M_EvalNextParameter(&stParam);
        a_lCheatCodeVariable[CHEAT_CODE_INVERT_PAD] = (M_GetSetParam_lValue(&stParam) != 0);
        return(p_stTree);
    case AI_PC_C_SetCheat1Enable:
        M_EvalNextParameter(&stParam);
        a_lCheatCodeVariable[CHEAT_CODE_RANDOM_PAD] = (M_GetSetParam_lValue(&stParam) != 0);
        return(p_stTree);
    case AI_PC_C_SetRandomPickEnabled:
        M_EvalNextParameter(&stParam);
        VIG_g_bExtendedVignettesEnabled = M_GetSetParam_ucValue(&stParam);
        return(p_stTree);
    default:
        break;
    }
    return(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stJFFTXTProcedure(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-1);
	tdstGetSetParam stParam;

	int StringNumber;
	MTH3D_tdstVector *p_stPosition;
	MTH3D_tdstVector stPosition;
	MTH_tdxReal xParameter;
	int ID;
	char *pszString;

	switch(eProcedureId)
	{
	case eProc_JffTxt_Affiche:

		M_EvalNextParameter(&stParam);
		StringNumber=M_GetSetParam_ulValue(&stParam);

		M_EvalNextParameter(&stParam);
		p_stPosition = &M_GetSetParam_stVertexValue(&stParam);
		stPosition.xX=p_stPosition->xX;
		stPosition.xY=p_stPosition->xY;
		stPosition.xZ=p_stPosition->xZ;

		M_EvalNextParameter(&stParam);
		pszString = (char *)fn_szGetStringFromTextOrStringParam(&stParam);

		M_EvalNextParameter(&stParam);
		xParameter = M_ReturnParam_xValue(&stParam);

		JFFTXT_vAddText(	StringNumber, &stPosition, (unsigned char *)pszString, xParameter);

			return(p_stTree);
		break ;

	case eProc_JffTxt_Extend:

		M_EvalNextParameter(&stParam);
		StringNumber=M_GetSetParam_ulValue(&stParam);

		M_EvalNextParameter(&stParam);
		ID=M_GetSetParam_ulValue(&stParam);

		M_EvalNextParameter(&stParam);
		xParameter = M_ReturnParam_xValue(&stParam);

		JFFTXT_vExtendText(	StringNumber, ID, xParameter);

		return(p_stTree);
		break ;

	case eProc_JffTxt_Modify:
		{
			int Position;
			int NewCar;

			M_EvalNextParameter(&stParam);
			StringNumber=M_GetSetParam_ulValue(&stParam);

			M_EvalNextParameter(&stParam);
			Position=M_GetSetParam_ulValue(&stParam);

			M_EvalNextParameter(&stParam);
			NewCar=M_GetSetParam_ulValue(&stParam);

			JFFTXT_vModifyCaracter(StringNumber,Position,NewCar);
		}
		return(p_stTree);
		break;

	default:
		break;
	}
	return(p_stTree);
}

#include "IPO/IPOHandl.h"
#include "IPO/IPOFunct.h"
#include "PO/POProto.h"
