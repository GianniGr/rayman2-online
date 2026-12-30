#define D_GameGlobals

#include "ERM/CpaError.h"
#include "GAM.h"
#include "GAM/ZeMem.h"
#include "GAM/ObjType.h"
#include "GAM/STRUCTUR/Input_s.h"
#include "GAM/GameEng.h"
#include "GAM/Actions/3dData.h"
#include "GAM/ErrGame.h"
#include "GAM/Actions/Dynam.h"
#include "GAM/Actions/Brain.h"
#include "GAM/Actions/cineinfo.h"
#include "GAM/Actions/CollSet.h"
#include "GAM/Actions/MSWay.h"
#include "GAM/Actions/MSlight.h"
#include "GAM/Actions/SectInfo.h"
#include "GAM/Actions/MS_Micro.h"
#include "GAM/Actions/MSPrtSrc.h"
#include "GAM/Actions/MSSound.h"
#include "GAM/Actions/AnimFx.h"
#include "GAM/Actions/MSMag.h"

#undef D_GameGlobals

tdstStructureHandleFunction g_a_stStructureHandleFunction[]   /* 0x0049F4C8 */
=
{

 {fn_v3dDataCopyClone,fn_ul3dDataSizeOf,fn_v3dDataAlloc,fn_v3dDataFree,fn_v3dDataInit,fn_v3dDataDesinit},

 {fn_vStdGameCopyClone,fn_ulStdGameSizeOf,fn_vStdGameAlloc,fn_vStdGameFree,fn_vStdGameInit,fn_vStdGameDesinit},

 {fn_vDynamCopyClone,fn_ulBrainSizeOf,fn_vDynamAlloc,fn_vDynamFree,fn_vDynamInit,fn_vDynamDesinit},

 {fn_vBrainCopyClone,fn_ulBrainSizeOf,fn_vBrainAlloc,fn_vBrainFree,fn_vBrainInit,fn_vBrainDesinit},

 {CAM_fn_vCineinfoCopyClone,CAM_fn_ulCineinfoSizeOf,CAM_fn_vCineinfoAlloc,CAM_fn_vCineinfoFree,CAM_fn_vCineinfoInit,CAM_fn_vCineinfoDesinit},

 {fn_vCollSetCopyClone,fn_ulCollSetSizeOf,fn_vCollSetAlloc,fn_vCollSetFree,fn_vCollSetInit,fn_vCollSetDesinit},

 {fn_vMSWayCopyClone,fn_ulBrainSizeOf,fn_vMSWayAlloc,fn_vMSWayFree,fn_vMSWayInit,fn_vMSWayDesinit},

 {fn_vLightCopyClone,fn_ulLightSizeOf,fn_vLightAlloc,fn_vLightFree,fn_vLightInit,fn_vLightDesinit},
   /* 0x00403290 */
 {fn_vSectInfoCopyClone,fn_ulSectInfoSizeOf,fn_vSectInfoAlloc,fn_vSectInfoFree,fn_vSectInfoInit,fn_vSectInfoDesinit},

 {fn_vMicroCopyClone,fn_ulMicroSizeOf,fn_vMicroAlloc,fn_vMicroFree,fn_vMicroInit,fn_vMicroDesinit},

 {fn_vMSPrtSrcCopyClone,fn_ulMSPrtSrcSizeOf,fn_vMSPrtSrcAlloc,fn_vMSPrtSrcFree,fn_vMSPrtSrcInit,fn_vMSPrtSrcDesinit},

 {fn_vMSSoundCopyClone,fn_ulMSSoundSizeOf,fn_vMSSoundAlloc,fn_vMSSoundFree,fn_vMSSoundInit,fn_vMSSoundDesinit},

 {fn_vAnimEffectCopyClone,fn_ulAnimEffectSizeOf,fn_vAnimEffectAlloc,fn_vAnimEffectFree,fn_vAnimEffectDesinit,fn_vAnimEffectDesinit},

 {fn_vMSMagnetCopyClone,fn_ulMSMagnetSizeOf,fn_vMSMagnetAlloc,fn_vMSMagnetFree,fn_vMSMagnetInit,fn_vMSMagnetDesinit},

 {(tdfn_vCopyCloneMSFunction*)0x00000001,(tdfn_ulSizeofHandleFunction *)0x00000002,(tdfn_vAllocHandleFunction *)0x00000003,(tdfn_vAllocHandleFunction *)0x00000004,(tdfn_vInitHandleFunction *)0x00000005,(tdfn_vInitHandleFunction *)0x00000006}
};

/* 0x0049F630 */
unsigned char g_ucGameModuleId
= C_ucModuleNotInitialized;

#include "GAM/Always.h"
tdstAlways g_stAlways
	= {  0L, NULL, NULL, 0L, NULL, NULL, NULL}
;

#include "acp_base.h"
#ifdef ACP_PC_RETAIL_LAYOUT
typedef int _ErrGame_check[(E_uwGameMiniStructObjectNull == 0x0E && E_uwGameStartOfWarning == 0x30) ? 1 : -1];
#endif
