#include "AI.h"
#include "AI/CFast.h"
#include "AI/EnumFunc.h"
#if defined(RAYMAN2_DREAMCAST_LEVELS)
#include "GAM/Specif/DCScript.h"
#endif /* RAYMAN2_DREAMCAST_LEVELS */

#include "AI/ProtFunc.h"

#define AI_M_FN(f, u)  { (tdp_fn_p_stFunctionFunctionPtr)(f), (u) }

#if defined(RAYMAN2_DREAMCAST_LEVELS)   /* Dreamcast mode: + the console rows the PC lacks */
tdstFunctionEntry a_stFunctionTable[eNbFunc + 1] =
#else
tdstFunctionEntry a_stFunctionTable[eNbFunc] =   /* 0x004A5460 */
#endif /* RAYMAN2_DREAMCAST_LEVELS */
{
      AI_M_FN(fn_p_stGetPersoAbsolutePosition, 1), AI_M_FN(fn_p_stGetMyAbsolutePosition, 0), AI_M_FN(fn_p_stDistanceFunction, 1),
      AI_M_FN(fn_p_stDistanceToPerso, 1), AI_M_FN(fn_p_stDistanceFunction, 1), AI_M_FN(fn_p_stDistanceFunction, 1),
      AI_M_FN(fn_p_stDistanceFunction, 1), AI_M_FN(fn_p_stDistanceFunction, 1), AI_M_FN(fn_p_stDistanceFunction, 1),
      AI_M_FN(fn_p_stDistanceFunction, 1), AI_M_FN(fn_p_stDistanceToPersoCenter, 1), AI_M_FN(fn_p_stDistanceFunction, 1),
      AI_M_FN(fn_p_stDistanceFunction, 1), AI_M_FN(fn_p_stDistanceFunction, 1), AI_M_FN(fn_p_stDistanceFunction, 1),
      AI_M_FN(fn_p_stDistanceFunction, 1), AI_M_FN(fn_p_stDistanceFunction, 1), AI_M_FN(fn_p_stDistanceFunction, 1),
      AI_M_FN(fn_p_stGetWpAbsolutePosition, 0), AI_M_FN(fn_p_stMathFunctionInt, 0), AI_M_FN(fn_p_stMathFunctionInt, 0),
      AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathFunctionReal, 0),
      AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathFunctionReal, 0),
      AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathFunctionReal, 0),
      AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathAbsoluteValue, 0), AI_M_FN(fn_p_stMathFunctionReal, 0),
      AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathFunctionReal, 0), AI_M_FN(fn_p_stMathFunctionReal, 0),
      AI_M_FN(fn_p_stMathTernarReal, 0), AI_M_FN(fn_p_stMathTernarReal, 0), AI_M_FN(fn_p_stMathTernarReal, 0),
      AI_M_FN(fn_p_stMathTernarReal, 0), AI_M_FN(fn_p_stMathTernarReal, 0), AI_M_FN(fn_p_stMathTernarReal, 0),
      AI_M_FN(fn_p_stRealFunction, 0), AI_M_FN(fn_p_stHitPointsAndHitPointsMaxFunction, 0), AI_M_FN(fn_p_stHitPointsAndHitPointsMaxFunction, 0),
      AI_M_FN(fn_p_stHitPointsAndHitPointsMaxFunction, 0), AI_M_FN(fn_p_stHitPointsAndHitPointsMaxFunction, 0), AI_M_FN(fn_p_stHitPointsAndHitPointsMaxFunction, 0),
      AI_M_FN(fn_p_stHitPointsAndHitPointsMaxFunction, 0), AI_M_FN(fn_p_stListFunction, 0), AI_M_FN(fn_p_stListFunction, 0),
      AI_M_FN(fn_p_stLocalToGlobal, 1), AI_M_FN(fn_p_stGlobalToLocal, 1), AI_M_FN(fn_p_stLocalToGlobal, 1),
      AI_M_FN(fn_p_stGlobalToLocal, 1), AI_M_FN(MGT_fn_p_stGetInfo, 1), AI_M_FN(MGT_fn_p_stGetInfo, 1),
      AI_M_FN(MGT_fn_p_stGetInfo, 1), AI_M_FN(MGT_fn_p_stGetInfo, 1), AI_M_FN(fn_p_st_SPO_GetDrawFlag, 0),
      AI_M_FN(fn_p_stTimeFunction, 0), AI_M_FN(fn_p_stTimeFunction, 0), AI_M_FN(fn_p_stGetDTFunction, 0),
      AI_M_FN(fn_p_stGetFrameLength, 0), AI_M_FN(fn_p_stInputFunction, 0), AI_M_FN(fn_p_stCode4VitessePadAnalogique, 1),
      AI_M_FN(fn_p_stMiscFunction, 0), AI_M_FN(fn_p_stMiscFunction, 0), AI_M_FN(fn_p_stMiscFunction, 0),
      AI_M_FN(fn_p_stMiscFunction, 0), AI_M_FN(fn_p_stColorFunction, 0), AI_M_FN(fn_p_stColorFunction, 0),
      AI_M_FN(fn_p_stColorFunction, 0), AI_M_FN(fn_p_stColorFunction, 0), AI_M_FN(fn_p_stColorFunction, 0),
      AI_M_FN(fn_p_stColorFunction, 0), AI_M_FN(fn_p_stColorFunction, 0), AI_M_FN(fn_p_stColorFunction, 0),
      AI_M_FN(fn_p_stColorFunction, 0), AI_M_FN(fn_p_stColorFunction, 0), AI_M_FN(fn_p_stColorFunction, 0),
      AI_M_FN(fn_p_stVisualGameMaterialFunction, 0), AI_M_FN(fn_p_stVisualGameMaterialFunction, 0), AI_M_FN(fn_p_stVisualGameMaterialFunction, 0),
      AI_M_FN(fn_p_stVisualGameMaterialFunction, 0), AI_M_FN(fn_p_stVisualGameMaterialFunction, 0), AI_M_FN(fn_p_stVisualGameMaterialFunction, 0),
      AI_M_FN(fn_p_stVisualGameMaterialFunction, 0), AI_M_FN(fn_p_stVisualGameMaterialFunction, 0), AI_M_FN(fn_p_stVisualGameMaterialFunction, 0),
      AI_M_FN(fn_p_stSaveGameFunction, 0), AI_M_FN(fn_p_stSaveGameFunction, 0), AI_M_FN(fn_p_stSaveGameFunction, 0),
      AI_M_FN(fn_p_stSaveGameFunction, 0), AI_M_FN(fn_p_stSaveGameFunction, 0), AI_M_FN(fn_p_stIsAValidSlotName, 0),
      AI_M_FN(fn_p_stCode4PointsDeMagie, 0), AI_M_FN(fn_p_stCode4PointsDeMagie, 0), AI_M_FN(fn_p_stCode4PointsDeMagie, 0),
      AI_M_FN(fn_p_stCode4PointsDeMagie, 0), AI_M_FN(fn_p_stCode4PointsDeMagie, 0), AI_M_FN(fn_p_stCode4PointsDeMagie, 0),
      AI_M_FN(fn_p_stCode4PointsDair, 0), AI_M_FN(fn_p_stCode4PointsDair, 0), AI_M_FN(fn_p_stCode4PointsDair, 0),
      AI_M_FN(fn_p_stCode4PointsDair, 0), AI_M_FN(fn_p_stCode4PointsDair, 0), AI_M_FN(fn_p_stCode4PointsDair, 0),
      AI_M_FN(fn_p_stCode4PersoLePlusProche, 1), AI_M_FN(fn_p_stGetNearestActorInCurrentSector, 1), AI_M_FN(fn_p_stCode4PersoLePlusProche, 1),
      AI_M_FN(fn_p_stGetNbActivePerso, 0), AI_M_FN(fn_p_stCode4PersoLePlusProche, 1), AI_M_FN(fn_p_stCode4PersoLePlusProche, 1),
      AI_M_FN(fn_p_stCloserWPInGraph, 1), AI_M_FN(fn_p_stCloserWPInGraph, 1), AI_M_FN(fn_p_stCloserWPInGraph, 1),
      AI_M_FN(fn_p_stCloserWPInGraph, 1), AI_M_FN(fn_p_stTravelOnAGraph, 0), AI_M_FN(fn_p_stTravelOnAGraph, 0),
      AI_M_FN(fn_p_stTravelOnAGraph, 0), AI_M_FN(fn_p_stGraphToWayFunction, 1), AI_M_FN(fn_p_stGraphToWayFunction, 1),
      AI_M_FN(fn_p_stGraphToWayFunction, 1), AI_M_FN(fn_p_stGraphToWayFunction, 1), AI_M_FN(fn_p_stGraphToWayFunction, 1),
      AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stWayFunction, 1),
      AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stWayFunction, 1),
      AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stWayFunction, 1),
      AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stWayFunction, 1),
      AI_M_FN(fn_p_stWayFunction, 1), AI_M_FN(fn_p_stGetSituationOnRail, 1), AI_M_FN(fn_p_stGraphFunction, 0),
      AI_M_FN(fn_p_stGraphFunction, 0), AI_M_FN(fn_p_stGraphFunction, 0), AI_M_FN(fn_p_stGraphFunction, 0),
      AI_M_FN(fn_p_stMiscFuncOnTypeOfWP, 0), AI_M_FN(fn_p_stPersoCapabilityFunction, 1), AI_M_FN(fn_p_stCapabilityFunction, 0),
      AI_M_FN(fn_p_stGetScrollSpeed, 0), AI_M_FN(fn_p_stGetNbFrame, 1), AI_M_FN(fn_p_stDotProduct, 0),
      AI_M_FN(fn_p_stVectorOperations, 0), AI_M_FN(fn_p_stVectorOperations, 0), AI_M_FN(fn_p_stGetSPOCoordinates, 0),
      AI_M_FN(fn_p_stTractionFactorFunction, 1), AI_M_FN(fn_p_stGetZDxCenter, 0), AI_M_FN(fn_p_stGetZDxCenter, 0),
      AI_M_FN(fn_p_stGetZDxCenter, 0), AI_M_FN(fn_p_stGetZDxCenter, 0), AI_M_FN(fn_p_stCode4TextAffiche, 0),
      AI_M_FN(fn_p_stGetCPUCounter, 0), AI_M_FN(fn_p_stCode4VitesseHorizontaleDuPerso, 1), AI_M_FN(fn_p_stCode4VitesseHorizontaleDuPerso, 1),
      AI_M_FN(fn_p_st3DFunc, 1), AI_M_FN(fn_p_stGetPersoSighting, 1), AI_M_FN(fn_p_st3DFunc, 1),
      AI_M_FN(fn_p_st3DFunc, 1), AI_M_FN(fn_p_stCode4LitPositionZDx, 1), AI_M_FN(fn_p_stCode4LitPositionZDx, 1),
      AI_M_FN(fn_p_stCode4LitPositionZDx, 1), AI_M_FN(fn_p_stCode4LitCentreZDx, 1), AI_M_FN(fn_p_stCode4LitCentreZDx, 1),
      AI_M_FN(fn_p_stCode4LitCentreZDx, 1), AI_M_FN(fn_p_stCode4LitAxeZDx, 1), AI_M_FN(fn_p_stCode4LitAxeZDx, 1),
      AI_M_FN(fn_p_stCode4LitAxeZDx, 1), AI_M_FN(fn_p_stCode4LitDimensionZDx, 1), AI_M_FN(fn_p_stCode4LitDimensionZDx, 1),
      AI_M_FN(fn_p_stCode4LitDimensionZDx, 1), AI_M_FN(fn_p_stCode4VecteurPointAxe, 0), AI_M_FN(fn_p_stCode4VecteurPointAxe, 0),
      AI_M_FN(fn_p_stVectorFunction, 0), AI_M_FN(fn_p_stVectorFunction, 0), AI_M_FN(fn_p_stVectorFunction, 0),
      AI_M_FN(fn_p_stVectorFunction, 0), AI_M_FN(fn_p_stVectorFunction, 0), AI_M_FN(fn_p_stVectorFunction, 0),
      AI_M_FN(fn_p_stVectorAndAngle, 0), AI_M_FN(fn_p_stVectorAndAngle, 0), AI_M_FN(fn_p_stVectorAndAngle, 0),
      AI_M_FN(fn_p_stGetNormalCollideVector, 1), AI_M_FN(fn_p_stGetNormalCollideVector, 1), AI_M_FN(fn_p_stGetCollidePoint, 1),
      AI_M_FN(fn_p_stGetCollidePoint, 1), AI_M_FN(fn_p_stGetCollidePoint, 1), AI_M_FN(fn_p_stGetCollidePoint, 1),
      AI_M_FN(fn_p_stGetCollidePoint, 1), AI_M_FN(fn_p_stGetCollidePoint, 1), AI_M_FN(fn_p_stGetCollidePoint, 1),
      AI_M_FN(fn_p_stGetCollision, 0), AI_M_FN(fn_p_stGetCollision, 0), AI_M_FN(fn_p_stGetCollision, 0),
      AI_M_FN(fn_p_stGetCollisionWithCollideMaterial, 0), AI_M_FN(fn_p_stGameMaterialFunction, 1), AI_M_FN(fn_p_stGameMaterialFunction, 1),
      AI_M_FN(fn_p_stGameMaterialFunction, 1), AI_M_FN(fn_p_stCollideCommunicationFunc, 1), AI_M_FN(fn_p_stCollideCommunicationFunc, 1),
      AI_M_FN(fn_p_stCollideCommunicationFunc, 1), AI_M_FN(fn_p_stGetLastCollisionActor, 0), AI_M_FN(fn_p_stComputeRebondVector, 0),
      AI_M_FN(fn_p_st3DFunc, 1), AI_M_FN(fn_p_st3DFunc, 1), AI_M_FN(fn_p_st3DFunc, 1),
      AI_M_FN(fn_p_st3DFunc, 1), AI_M_FN(fn_p_stMiscFunction, 0), AI_M_FN(fn_p_stNamesFunc, 0),
      AI_M_FN(fn_p_stNamesFunc, 0), AI_M_FN(fn_p_stNamesFunc, 0), AI_M_FN(fn_p_stNamesFunc, 0),
      AI_M_FN(fn_p_stNamesFunc, 0), AI_M_FN(fn_p_stNamesFunc, 0), AI_M_FN(fn_p_GetMechanicParameter, 1),
      AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1),
      AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1),
      AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1),
      AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1),
      AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_GetMechanicParameter, 1),
      AI_M_FN(fn_p_GetMechanicParameter, 1), AI_M_FN(fn_p_ComputeJumpImpulsion, 1), AI_M_FN(fn_p_GetMechanicParameter, 1),
      AI_M_FN(fn_p_GetHierarchyLink, 1), AI_M_FN(fn_p_GetPriviligedActivationZdx, 1), AI_M_FN(fn_p_GetPriviligedActivationZdx, 1),
      AI_M_FN(fn_p_GetPriviligedActivationZdx, 1), AI_M_FN(fn_p_GetPriviligedActivationZdx, 1), AI_M_FN(fn_p_GetComputationFrequency, 1),
      AI_M_FN(fn_p_GetComputationFrequency, 1), AI_M_FN(fn_p_GetComputationFrequency, 1), AI_M_FN(fn_p_GetBooleanInArray, 0),
      AI_M_FN(fn_p_GetBooleanInArray, 0), AI_M_FN(fn_p_stGetButtonName, 0), AI_M_FN(fn_p_stGetDriversAvailable, 0),
      AI_M_FN(fn_p_stGetCurrentLanguageId, 0), AI_M_FN(fn_p_stGetNbLanguages, 0), AI_M_FN(fn_p_stGetLanguageText, 0),
      AI_M_FN(fn_p_stTextToInt, 0), AI_M_FN(fn_p_stOptionRecupererFunc, 0), AI_M_FN(fn_p_stOptionRecupererFunc, 0),
      AI_M_FN(fn_p_stOptionSlotIsValid, 0), AI_M_FN(fn_p_stGetNbAvailableResolution, 0), AI_M_FN(fn_p_stGetCurrentResolution, 0),
      AI_M_FN(fn_p_stSaveCurrentResolution, 0), AI_M_FN(fn_p_stIsDisplayModeAvailable, 0), AI_M_FN(fn_p_stGetBrightness, 0),
      AI_M_FN(fn_p_stGetNameResolution, 0), AI_M_FN(fn_p_stGetNbSlotsAvailable, 0), AI_M_FN(fn_p_stGetVideoOptions, 0),
      AI_M_FN(fn_p_stGetVideoOptions, 0), AI_M_FN(fn_p_stGetMSSoundValues, 1), AI_M_FN(fn_p_stGetMSSoundValues, 1),
      AI_M_FN(fn_p_stGetStdGameLimit, 1), AI_M_FN(fn_p_stGetStdGameLimit, 1), AI_M_FN(fn_p_stGetStdGameLimit, 1),
      AI_M_FN(fn_p_ExecuteVariable, 0), AI_M_FN(fn_p_stComputeProtectKey, 1), AI_M_FN(fn_p_stComputeXor, 0),
      AI_M_FN(fn_p_stComputeXor, 0), AI_M_FN(fn_p_stComputeXor, 0), AI_M_FN(fn_p_stComputeNot, 0),
      AI_M_FN(fn_p_stComputeXor, 0), AI_M_FN(fn_p_stComputeXor, 0), AI_M_FN(fn_p_stComputeXor, 0),
      AI_M_FN(fn_p_stComputeXor, 0), AI_M_FN(fn_p_stComputeXor, 0), AI_M_FN(CAM_fn_p_stGetVectorParameter, 1),
      AI_M_FN(CAM_fn_p_stGetVectorParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1),
      AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1),
      AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1),
      AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1),
      AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1),
      AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1),
      AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1), AI_M_FN(CAM_fn_p_stGetRealParameter, 1),
      AI_M_FN(CAM_fn_p_stGetTargetedSuperObject, 1), AI_M_FN(CAM_fn_p_stGetTypeOfViewport, 1), AI_M_FN(CAM_fn_p_stGetCameraOfViewport, 0),
      AI_M_FN(CAM_fn_p_stGetCameraOfViewport, 0), AI_M_FN(CAM_fn_p_stComputeTargetWithTgtPerso, 1), AI_M_FN(CAM_fn_p_stComputeCurrentTarget, 1),
      AI_M_FN(CAM_fn_p_stGetSectorCameraType, 1), AI_M_FN(CAM_fn_p_stGetBestPos, 1)
#if defined(RAYMAN2_DREAMCAST_LEVELS)
    , AI_M_FN(fn_p_stDummyFunction, 0)
#endif /* RAYMAN2_DREAMCAST_LEVELS */
};
typedef char AI_PC_ac_CheckNbFunc[(eNbFunc == 314) ? 1 : -1];

/* 0x00487810 */
unsigned char __cdecl fn_ucGetFunctionUltraOperator(enum tdeFuncId_ eFuncId)
{
  return(a_stFunctionTable[eFuncId].bUltraFunctionFlag);
}
tdp_fn_p_stFunctionFunctionPtr __cdecl fn_p_fn_pGetFunctionFunctionPtr(enum tdeFuncId_ eFuncId)
{
  return(a_stFunctionTable[eFuncId].p_fn_p_stFunctionFunction);
}
