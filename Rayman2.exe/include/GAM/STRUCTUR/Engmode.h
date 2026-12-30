#if !defined(__ENGMODE_H__)
#define __ENGMODE_H__

#pragma once

#include "TMR/TMR.h"

#include "GAM/Header.h"
#include "GAM/GAMHandl.h"

#define C_NumberOfCounter 16

M_BeginDeclareEnumerate(tdeEngineMode)
 EM_ModeInvalid = 0,
 EM_ModeStartingProgram,
 EM_ModeStoppingProgram,
 EM_ModeEnterGame,
 EM_ModeQuitGame,
 EM_ModeEnterLevel,
 EM_ModeChangeLevel,
 EM_ModeDeadLoop,
 EM_ModePlayerDead,
 EM_ModePlaying,

 NbTotalEngineMode
M_EndDeclareEnumerate(tdeEngineMode, unsigned char)

M_BeginDeclareEnumerate(tdeInputMode)
 IM_Normal,
 IM_Commands,
 IM_NumberOfMode
M_EndDeclareEnumerate(tdeInputMode, unsigned char)

M_BeginDeclareEnumerate(tdeDisplayFixMode)
 DFM_DisplayAll       = 0xff,
 DFM_DisplayHitPoints = 0x01,
 DFM_DisplayGameSave  = 0x02,
 DFM_DisplayNothing   = 0x00,
 DFM_NumberOfMode
M_EndDeclareEnumerate(tdeDisplayFixMode, unsigned char)

typedef struct tdstEngineTimerStructure_
{
 unsigned long ulTrameNumber;
 short sTimerHandle;
 unsigned long ulCurrentTimerCount;
 unsigned long ulDeltaTimerCount;
 unsigned long a_ulCounter[C_NumberOfCounter];
 unsigned long ulUsefulDeltaTime;
 unsigned long ulPauseTime;
 MTH_tdxReal xFrameLength;
 struct _stTimerCount stRealTimeCount;
 struct _stTimerCount stPauseTime;
 unsigned long ulTickPerMS;
} tdstEngineTimerStructure;

typedef struct tdstLanguageStructure_
{
	char	szLanguageCode[20];
	char	szLanguageText[20];
}tdstLanguageStructure;

#define M_ulGetUsefulDeltaTimeInMilliSeconds(stTimer) ((stTimer).ulUsefulDeltaTime)
#define M_xGetUsefulDeltaTimeInSeconds(stTimer)\
	(MTH_M_xDiv(MTH_M_xLongToReal(stTimer.ulUsefulDeltaTime),\
				MTH_M_xLongToReal(1000)))
#define M_xGetFrameLength(stTimer) ((stTimer).xFrameLength)

#define _MAX_NAME_LEVEL		30
typedef struct tdstEngineStructure_
{
	tdeEngineMode eEngineMode;
	char szLevelName[_MAX_NAME_LEVEL];
	char szNextLevelName[_MAX_NAME_LEVEL];
	char szFirstLevelName[_MAX_NAME_LEVEL];

	tdeInputMode eInputMode;
	tdeDisplayFixMode eDisplayFixMode;
	unsigned long ulDisplayMode;

	tdstEngineTimerStructure stEngineTimer;

	GLD_tdhDevice    hGLDDevice;
	GLD_tdhViewport  hGLDViewport;

	GLD_tdstViewportAttributes stViewportAttr;
	struct GLI_tdstCamera_	*p_stGameViewportCamera;

	void *           hDrawSem;

	GLD_tdhViewport  hGLDFixViewport;
	GLD_tdstViewportAttributes stFixViewportAttr;

	GLI_tdstSpecificAttributesFor3D stFixAttributes3D;
	struct GLI_tdstCamera_	*p_stFixCamera;

	tdxHandleToViewportManagement	a_hViewportArray;

	LST2_M_DynamicAnchorDeclaration(tdxHandleToNodeCamera) hCameraList;

	LST2_M_DynamicAnchorDeclaration(tdxHandleToFamilyList) hFamilyList;

	LST2_M_DynamicAnchorDeclaration(tdxHandleToAlwaysActiveCharacterNode) hAlwaysActiveCharactersList;

	HIE_tdxHandleToSuperObject	g_hMainActor;
	HIE_tdxHandleToSuperObject	g_hNextMainActor;

	HIE_tdxHandleToSuperObject	h_StdCamCaracter;

	tdstLanguageStructure		*p_stLanguageTable;

	FIL_tdxHandleToFileNameList hLevelNameList;

	POS_tdstCompletePosition	stMainCharacterPosition;
	POS_tdstCompletePosition	stMainCameraPosition;

	long						lSubMapNumber;

	unsigned char				bEngineIsInPaused;
	unsigned char				bEngineHasInPaused;

	char						a_szLevelName[80][_MAX_NAME_LEVEL];
	unsigned char				ucNumberOfLevels;
	unsigned char				ucCurrentLevel;

	unsigned char				ucPreviousLevel;
	unsigned char				ucExitIdToQuitPrevLevel;
	unsigned char				ucLevelGlobalCounter;

	ACP_tdxBool					xDemoMode;
	unsigned char				ucCurrentLanguage;
	unsigned char				ucNbLanguages;

	ACP_tdxBool					bEngineFrozen;

	ACP_tdxBool					bResurection;

	char						cCameraMode;

} tdstEngineStructure;

#define C_CamModeNormal 0
#define C_CamModeLook	1

EXTERN struct tdstEngineStructure_ g_stEngineStructure;	/* 0x00500380 */

EXTERN char	g_cIsLevelOk;		/* 0x00500371 */

#endif
