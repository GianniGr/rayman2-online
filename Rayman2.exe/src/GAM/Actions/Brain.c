#include <stddef.h>

#include "acp_base.h"
#include "HDL/HDL.h"
#include "SPO.h"
#include "AI.h"
#include "AI/AI_Proto.h"
#include "GAM/Actions/Brain.h"
#include "GAM.h"
#include "MMG/Specif/PC_DscFile.h"
#include "GAM/Actions/StdGame.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"

#include "ERM/CpaError.h"
#include "GAM/ErrGame.h"
#include "GAM/Macros.h"
#include "GAM/ZeMem.h"
#include "GAM/InitEnum.h"

extern ACP_tdxBool  fn_bIsInFix(struct tdstEngineObject_ *p_stObject);

unsigned long __cdecl fn_ulBrainSizeOf(void)
{
    return(sizeof(struct tdstBrain_));
}

void __cdecl fn_vBrainAlloc(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_Brain != NULL)
        M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

    p_stObject->h_Brain = fn_h_BrainRealAlloc();
}

void __cdecl fn_vFirstInitBrain(MS_tdxHandleToBrain h_Brain);

MS_tdxHandleToBrain __cdecl fn_h_BrainRealAlloc(void)
{
    MS_tdxHandleToBrain h_Brain;

    h_Brain = (MS_tdxHandleToBrain)M_p_GameMallocInHLM(fn_ulBrainSizeOf());
    fn_vFirstInitBrain(h_Brain);

    return(h_Brain);
}

void __cdecl fn_vBrainFree(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_Brain == NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    M_GameFreeInHLM(p_stObject->h_Brain);
}

void __cdecl fn_vFirstInitBrain(MS_tdxHandleToBrain h_Brain)
{
	AI_tdstMind *p_stMind =	fn_pstAllocMind();
	M_SetMindOfBrain(h_Brain, p_stMind);
	M_vSetLastCollidedGoThroughMaterialOfBrain(h_Brain, GMT_C_ulInvalidHandle);
	M_vSetWarnMechanicsFlagOfBrain(h_Brain, 0);
}

void fn_vBrainInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit)
{
    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_Brain == NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    M_vSetLastCollidedGoThroughMaterialOfBrain(p_stObject->h_Brain, GMT_C_ulInvalidHandle);
    M_vSetWarnMechanicsFlagOfBrain(p_stObject->h_Brain, 0);

    switch (eObjectInit)
    {
    case OTI_AlwaysCreated:
        break;
    case OTI_PlayerDead:
    case OTI_ReinitTheMap:
    case OTI_LoadSavedGame:
        fn_vReinitAIWithFlags(M_pstGetMindOfBrain(p_stObject->h_Brain), eObjectInit);
        break;
    case OTI_MapLoaded:
    case OTI_WhenGameStart:
        if (!fn_bIsAllSecondPassDone(p_stObject->h_StandardGame)
            && SNA_fn_ucGetLoadType() != 1 && SNA_fn_ucGetLoadType() != 4)
            fn_vSecondPassOfMindLoading(M_pstGetMindOfBrain(p_stObject->h_Brain),
                                        fn_bIsInFix(p_stObject), eObjectInit);
        else
            fn_vReinitAI(M_pstGetMindOfBrain(p_stObject->h_Brain));
        AI_fn_vInsertDsgVarInSAI(M_pstGetMindOfBrain(p_stObject->h_Brain));
        break;
    }
}

void __cdecl fn_vBrainDesinit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_Brain==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	switch(eObjectInit)
	{
	case OTI_ReinitTheMap:
		break;
	case OTI_MapLoaded:
		break;
	case OTI_AlwaysCreated:
	case OTI_PlayerDead:
		break;
	default:
		break;
	}
}

void __cdecl fn_vBrainCopyClone(struct tdstEngineObject_ *_p_stObjectDest,
                                   struct tdstEngineObject_ *_p_stObjectSrc)
{
	AI_tdxHandleToMind hMindSrc,hMindDest;
	hMindSrc = M_pstGetMindOfBrain(_p_stObjectSrc->h_Brain);
	hMindDest = M_pstGetMindOfBrain(_p_stObjectDest->h_Brain);
	fn_vSimulateMindAllocationFromAnotherMind(
		hMindSrc,hMindDest);
}
