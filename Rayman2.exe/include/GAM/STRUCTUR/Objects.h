#if !defined(__OBJECTS_H__)
#define __OBJECTS_H__

#pragma once

#include "GAM/Actions/StdGame.h"

#include "GAM/Actions/AnimFx.h"
#include "GAM/Actions/Brain.h"
#include "GAM/Actions/Dynam.h"
#include "GAM/Actions/cineinfo.h"
#include "GAM/Actions/CollSet.h"
#include "GAM/Actions/MSWay.h"
#include "GAM/Actions/MSlight.h"
#include "GAM/Actions/SectInfo.h"
#include "GAM/Actions/MS_Micro.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH2D.h"
#include "GEO.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "POS.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtSyst.h"
#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"
#include "GAM/Actions/MSPrtSrc.h"
#include "GAM/Actions/MSSound.h"
#include "GAM/Actions/MSMag.h"

typedef struct tdstEngineObject_
{

 struct tdst3dData_ *h_3dData;

 MS_tdxHandleToStandardGame h_StandardGame;

 MS_tdxHandleToDynam h_Dynam;

 MS_tdxHandleToBrain h_Brain;

 MS_tdxHandleToCineinfo h_Cineinfo;

 MS_tdxHandleToCollSet h_CollSet;

 MS_tdxHandleToMSWay h_MSWay;

 MS_tdxHandleToMSLight h_MSLight;

 MS_tdxHandleToSectInfo h_SectInfo;

 MS_tdxHandleToMicro h_Micro;

 MS_tdxHandleToMSPrtSrc h_MSPrtSrc;

 MS_tdxHandleToMSSound h_MSSound;

 MS_tdxHandleToAnimEffect h_AnimEffect;

 MS_tdxHandleToMSMagnet h_MSMagnet;

} tdstEngineObject;

typedef void (tdfn_vCopyCloneMSFunction)(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

typedef unsigned long (tdfn_ulSizeofHandleFunction)();

typedef void (tdfn_vAllocHandleFunction)(struct tdstEngineObject_ *p_stObject);

enum tdeObjectTreeInit_;
typedef void (tdfn_vInitHandleFunction)(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);

unsigned long fn_ulEmptySizeOf();
void fn_vEmptyAlloc(struct tdstEngineObject_ *p_stObject);
void fn_vEmptyFree(struct tdstEngineObject_ *p_stObject);
void fn_vEmptyInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
void fn_vEmptyDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
void fn_vEmptyCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

typedef struct tdstStructureHandleFunction_
{
 tdfn_vCopyCloneMSFunction          *p_fn_vCopyCloneMSFunction;
 tdfn_ulSizeofHandleFunction        *p_fn_ulSizeOfFunction;
 tdfn_vAllocHandleFunction          *p_fn_vAllocFunction;
 tdfn_vAllocHandleFunction          *p_fn_vFreeFunction;
 tdfn_vInitHandleFunction           *p_fn_vInitFunction;
 tdfn_vInitHandleFunction           *p_fn_vDesinitFunction;
} tdstStructureHandleFunction;

extern tdstStructureHandleFunction g_a_stStructureHandleFunction[];

#endif
