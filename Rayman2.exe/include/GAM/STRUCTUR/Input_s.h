#if !defined(__INPUT_S_H__)
#define __INPUT_S_H__

#pragma once

#include "GAM/Header.h"
#include "IPT/IPT_Hdl.h"

struct tdst_EntryActions_
{
 IPT_tdxHandleToEntryElement hScreenSnapShot;

 IPT_tdxHandleToEntryElement hDisplayModeToggle;

 IPT_tdxHandleToEntryElement hDisplayRaster;
 IPT_tdxHandleToEntryElement hDisplayRasterMode;
 IPT_tdxHandleToEntryElement hDisplayRasterPCU64;
 IPT_tdxHandleToEntryElement hReinitTheMap;

 IPT_tdxHandleToEntryElement hDisplayOnlyStatic;
 IPT_tdxHandleToEntryElement hDisplayLight;
 IPT_tdxHandleToEntryElement hDisplayZDC;
 IPT_tdxHandleToEntryElement hDisplaySectorInfos;
 IPT_tdxHandleToEntryElement hDisplayWaypoints;
 IPT_tdxHandleToEntryElement hDisplayBoundingVolumes;
 IPT_tdxHandleToEntryElement hDisplayRayTraceSegments;

IPT_tdxHandleToEntryElement hDisplayActivatedGendoors;

IPT_tdxHandleToEntryElement hClearOptionsDisplayed;

 IPT_tdxHandleToEntryElement hChooseLevel;
 IPT_tdxHandleToEntryElement hChooseLevelUp;
 IPT_tdxHandleToEntryElement hChooseLevelDown;
 IPT_tdxHandleToEntryElement hChooseLevelValidate;
 IPT_tdxHandleToEntryElement hChooseLevelInvalidate;

 IPT_tdxHandleToEntryElement hFlyingMode;
 IPT_tdxHandleToEntryElement hFlyingModeForward;
 IPT_tdxHandleToEntryElement hFlyingModeBackward;
 IPT_tdxHandleToEntryElement hFlyingModeUp;
 IPT_tdxHandleToEntryElement hFlyingModeDown;
 IPT_tdxHandleToEntryElement hFlyingModeLeft;
 IPT_tdxHandleToEntryElement hFlyingModeRight;
 IPT_tdxHandleToEntryElement hFlyingModeStrafeLeft;
 IPT_tdxHandleToEntryElement hFlyingModeStrafeRight;

 IPT_tdxHandleToEntryElement hFlyingModeDoubleSpeed;

 IPT_tdxHandleToEntryElement hEndPause;

 IPT_tdxHandleToEntryElement hSoftReset;

 IPT_tdxHandleToEntryElement hMemoryStackLog;

 IPT_tdxHandleToEntryElement hDisplayTextOverScanLimit ;
 IPT_tdxHandleToEntryElement hAltDisplayTextOverScanLimit ;

 IPT_tdxHandleToEntryElement hGliMenu_Activate ;
 IPT_tdxHandleToEntryElement hGliMenu_Next ;
 IPT_tdxHandleToEntryElement hGliMenu_Prev ;
 IPT_tdxHandleToEntryElement hGliMenu_Select ;
 IPT_tdxHandleToEntryElement hGliMenu_Zoom ;
 IPT_tdxHandleToEntryElement hGliMenu_Goto ;

 IPT_tdxHandleToEntryElement hStartStopStep ;
 IPT_tdxHandleToEntryElement hPulseStep ;

};

EXTERN struct tdst_EntryActions_ g_st_3DOS_EntryActions;

#endif
