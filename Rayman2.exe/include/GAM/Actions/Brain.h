#ifndef GAM_ACTIONS_BRAIN_H
#define GAM_ACTIONS_BRAIN_H

#include "acp_base.h"
#include "HDL/GmtHandl.h"
#include "GAM/InitEnum.h"
struct tdstEngineObject_;

struct tdstBrain_
{
	struct AI_tdstMind_				*p_stMind;
	GMT_tdxHandleToGameMaterial		hLastCollidedGoThroughMaterial;
	ACP_tdxBool						bWarnMechanicsFlag;
};

typedef struct tdstBrain_ * MS_tdxHandleToBrain;

#define M_pstGetMindOfBrain(h_Brain) fn_p_stBrainGetMind(h_Brain)
#define M_SetMindOfBrain(h_Brain, p_stM) fn_vBrainSetMind((h_Brain),(p_stM))

#define M_hGetLastCollidedGoThroughMaterialOfBrain(h_Brain) fn_hBrainGetLastCollidedGoThroughMaterial(h_Brain)
#define M_vSetLastCollidedGoThroughMaterialOfBrain(h_Brain, hGameMaterial) fn_vBrainSetLastCollidedGoThroughMaterial((h_Brain),(hGameMaterial))

#define M_vSetWarnMechanicsFlagOfBrain(h_Brain, bFlag) fn_vBrainSetWarnMechanicsFlag((h_Brain),(bFlag))

#define AI_M_stGetMindOfSuperObj(hSupObj) ((AI_tdstMind *)fn_p_stBrainGetMind(M_GetMSHandle((hSupObj), Brain)))

/* 0x00417E80 */
extern unsigned long fn_ulBrainSizeOf();
extern void fn_vBrainAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToBrain fn_h_BrainRealAlloc();
extern void fn_vBrainFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vBrainInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vBrainDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vBrainCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

#define fn_bBrainWaterCollideSO(hSupObj)	fn_bBrainGetWarnMechanicsFlag(M_GetMSHandle(hSupObj,Brain));

static __inline
struct AI_tdstMind_ *fn_p_stBrainGetMind(MS_tdxHandleToBrain h_Brain)
{
	return(h_Brain->p_stMind);
}
static __inline
void fn_vBrainSetMind(MS_tdxHandleToBrain h_Brain,struct AI_tdstMind_ *p_stMind)
{
	h_Brain->p_stMind=p_stMind;
}

static __inline
GMT_tdxHandleToGameMaterial fn_hBrainGetLastCollidedGoThroughMaterial(MS_tdxHandleToBrain h_Brain)
{
	return h_Brain->hLastCollidedGoThroughMaterial;
}
static __inline
void fn_vBrainSetLastCollidedGoThroughMaterial(MS_tdxHandleToBrain h_Brain, GMT_tdxHandleToGameMaterial _hGameMaterial)
{
	h_Brain->hLastCollidedGoThroughMaterial = _hGameMaterial;
}
static __inline
ACP_tdxBool fn_bBrainGetWarnMechanicsFlag(MS_tdxHandleToBrain h_Brain)
{
	return h_Brain->bWarnMechanicsFlag;
}
static __inline
void fn_vBrainSetWarnMechanicsFlag(MS_tdxHandleToBrain h_Brain, ACP_tdxBool _bFlag)
{
	h_Brain->bWarnMechanicsFlag = _bFlag;
}

#endif
