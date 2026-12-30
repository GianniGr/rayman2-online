#include "AI.h"
#include "AI/ProtProc.h"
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
#include <string.h>
#include <stdlib.h>
#include "MMG/CpaMmg.h"
#include "AI/GSParam.h"
#include "GAM.h"
#include "GAM/Actions/StdGame.h"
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
#include "GLI/Proj.h"
#include "GLI/light.h"
#include "GLI/Specif/PC_Globals.h"
#include "GAM/Micros.h"
#include "MEC/MECPfm.h"
#include "AI/WPgraphe.h"
#include "GAM/Actions/MSlight.h"
#include "GEO/GeoObj.h"
#include "MEC/DNMSurSt.h"
#include "MEC/MECTools.h"
#include "GMT/GmtFunct.h"
#include "SCT/Sector.h"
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

#include "AI/AI_Struc.h"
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

#include "AI/CFast.h"
#define AI_M_ucGetProcedureUltra(eProcedureId)   (a_stProcedureTable[eProcedureId].bUltraProcedureFlag)

#define AI_MAGNET_ON           1
#define AI_MAGNET_GROWING      2
#define AI_MAGNET_RECOVERING   3

#include "MGT/MGTProto.h"
#include "AI/AI_Erm.h"
#include "AI/AIMacros.h"

#include "GLI/watrplan.h"

#define AI_C_ACTION_CHANGE_COMPORT            8

#include "GAM/PlayAnim/PlayAnim.h"
#include "MEC.h"

#include "GAM/Objinit.h"

#include "GAM/ia_dnm.h"

#include "GAM/ObjsTbls.h"

#include "GAM/ChanList.h"

#define AI_C_EM_ModeStoppingProgram  2

#include "AI/ActConst.h"
#define AI_C_VALID_GET  1
#include "AI/DsgMem.h"

#include "GLI/Material.h"

#include "AGO/AGO_pub.h"

#include "GAM/GamOpt.h"

#include "SND/sound3D.h"

#include "GAM/Basic.h"

#include "GAM/Actions/SectInfo.h"
#include "GLD/GLD_Pub.h"

#include "GEO/Element.h"

#include "AI/CAM_Base.h"

#include "ISI/ISI_Ext.h"
#include "GLI/VisuSet.h"
#include "GLI/Object.h"
#include "SPO/HieExt.h"

#include "GAM/TextFrmt.h"

#include "MOR/MOR.h"

#include "GAM/STRUCTUR/Engmode.h"

#include "MEC/dnmdynam.h"

#include "SND/sndldbin.h"

#define C_Pad_DefaultXMinCalibration -50
#define C_Pad_DefaultXMaxCalibration 50
#define C_Pad_DefaultYMinCalibration -50
#define C_Pad_DefaultYMaxCalibration 50

#include "MTH/MTH_Real.h"

#include "GAM/Specif/PC_SaveSlot.h"
#include "GLI/Memory.h"

/* 0x00487FD0 */
tdstNodeInterpret *__cdecl fn_p_stPrepareMorph(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	ACP_tdxIndex    xStartIndexInObjectTable;
	ACP_tdxIndex    xEndIndexInObjectTable;
	int             iNbMillisecond;
	unsigned char   ucMorphType;
	ACP_tdxIndex    xChannelIndex;
	tdstGetSetParam	stValue [5];

	enum tdeProcedureId_			eProcId=M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso (fn_ucGetProcedureUltraOperator(eProcId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stValue[0]);
	M_EvalNextParameter(&stValue[1]);
	M_EvalNextParameter(&stValue[2]);
	M_EvalNextParameter(&stValue[3]);
	M_EvalNextParameter(&stValue[4]);

	xStartIndexInObjectTable = M_GetSetParam_lValue(&stValue[0]);
	xEndIndexInObjectTable   = M_GetSetParam_lValue(&stValue[1]);
	iNbMillisecond           = M_GetSetParam_lValue(&stValue[2]);
	ucMorphType              = M_GetSetParam_lValue(&stValue[3]);
	xChannelIndex            = M_GetSetParam_lModuleValue(&stValue[4]);

	if (MOR_fn_xPrepareMorph (p_SuperObjPerso, xStartIndexInObjectTable, xEndIndexInObjectTable,
							  iNbMillisecond, 0, iNbMillisecond, ucMorphType, xChannelIndex) == -1)
	{

				M_AIWarningErrorAndNeverStopForDebug(E_uwAIWarningScriptError, C_ucErmOpenInfoWindow, "Morphing requires two objects with the same number of points")

	}

	return (p_stTree);
}

/* 0x004880B0 */
tdstNodeInterpret *__cdecl fn_p_stStopMorph(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	tdstGetSetParam					stValue;
	ACP_tdxIndex	                xChannelIndex;

	enum tdeProcedureId_			eProcId=M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso (fn_ucGetProcedureUltraOperator(eProcId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter (& stValue);
	xChannelIndex = M_GetSetParam_lModuleValue (& stValue);

	MOR_fn_xStopMorph(p_SuperObjPerso , xChannelIndex);

	return	(p_stTree);
}

/* 0x00488100 */
tdstNodeInterpret *__cdecl fn_p_stIsMorphing(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree, long *p_lValue)
{
	tdstGetSetParam					stValue;
	ACP_tdxIndex	                xChannelIndex;

	enum tdeCondId_ eCondId=M_eCondIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso (fn_ucGetConditionUltraOperator(eCondId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter (& stValue);
	xChannelIndex = M_GetSetParam_lModuleValue (& stValue);

	* p_lValue = MOR_fn_bIsChannelMorphed (p_SuperObjPerso, xChannelIndex);

	return(p_stTree);
}

/* 0x00488160 */
tdstNodeInterpret *__cdecl fn_p_stMorphing(
    HIE_tdxHandleToSuperObject p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
	ACP_tdxIndex    xStartIndexInObjectTable;
	ACP_tdxIndex    xEndIndexInObjectTable;
	ACP_tdxIndex    xRatio;
	ACP_tdxIndex    xChannelIndex;
	tdstGetSetParam	stValue [4];

	enum tdeProcedureId_			eProcId=M_eProcedureIdInterpret(p_stTree-1);

	HIE_tdxHandleToSuperObject hNewSuperObjPerso;
	fn_vGetUltraOperatorPerso (fn_ucGetProcedureUltraOperator(eProcId),p_SuperObjPerso,&hNewSuperObjPerso);

	M_EvalNextParameter(&stValue[0]);
	M_EvalNextParameter(&stValue[1]);
	M_EvalNextParameter(&stValue[2]);
	M_EvalNextParameter(&stValue[3]);

	xStartIndexInObjectTable = M_GetSetParam_lValue(&stValue[0]);
	xEndIndexInObjectTable   = M_GetSetParam_lValue(&stValue[1]);
	xRatio                   = M_GetSetParam_lValue(&stValue[2]);
	xChannelIndex            = M_GetSetParam_lModuleValue(&stValue[3]);

	if (MOR_fn_xMorphing (p_SuperObjPerso, (ACP_tdxIndex)(xStartIndexInObjectTable-1), (ACP_tdxIndex)(xEndIndexInObjectTable-1), xRatio, xChannelIndex) == -1)
	{

				M_AIWarningErrorAndNeverStopForDebug(E_uwAIWarningScriptError, C_ucErmOpenInfoWindow, "Morphing requires two objects with the same number of points")

	}

	return (p_stTree);
}

#include "IPO/IPOHandl.h"
#include "IPO/IPOFunct.h"
#include "PO/POProto.h"
