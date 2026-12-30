#include "AI.h"
#include "AI/ActConst.h"
#include "AI/CFast.h"
#include "AI/ConvAct.h"
#include "AI/Action.h"
#include "AI/ProtAct.h"
#include "AI/ActParam.h"
#include "GAM.h"
#include "GAM/PlayAnim.h"

#include "GAM/PlayAnim/PlayAnim.h"

/* 0x0048CCC0 */
tdstNodeInterpret *__cdecl fn_p_stExecuteActionInit(HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                                       tdstNodeInterpret *p_stTree)
{
    tdxHandleToState	h_WantedState;

    p_stTree = fn_p_stDefaultActionInit(p_SuperObjPerso, p_stTree);
    h_WantedState = fn_xGetActionParamStateValue(0, p_SuperObjPerso);

    fn_v3dDataSetFirstStateOfAction(M_GetMSHandle(p_SuperObjPerso, 3dData), NULL);

    fn_vSetActionParamlValue(0, p_SuperObjPerso,
        (long)(PLA_fn_bSetNewState(p_SuperObjPerso, h_WantedState, 0, 0, 0)));

    fn_vSetActionParamStateValue(1, p_SuperObjPerso, h_WantedState);

    return(p_stTree);
}

/* 0x0048CD30 */
tducActionReturn __cdecl fn_ucExecuteAction(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
	tdxHandleToState h_WantedState = fn_xGetActionParamStateValue(1, p_SuperObjPerso);

	if (fn_lGetActionParamlValue(0, p_SuperObjPerso) == 0)
		return C_DefaultMetaActionFinished;

	if (!PLA_fn_bTestCurrentAction(p_SuperObjPerso, h_WantedState))
	{
		return C_DefaultMetaActionFinished;
	}

	if (PLA_fn_bTestIfEndOfAction(p_SuperObjPerso))
		return C_DefaultMetaActionFinished;
	return C_DefaultMetaActionNotFinished;
}

/* 0x0048CD80 */
tducActionReturn __cdecl fn_ucWaitEndOfAction(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
    if (PLA_fn_bTestIfEndOfAction(p_SuperObjPerso))
        return C_DefaultMetaActionFinished;
    return C_DefaultMetaActionNotFinished;
}

/* 0x0048CDA0 */
tducActionReturn __cdecl fn_ucWaitEndOfAnim(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
    if (PLA_fn_bTestIfEndOfAnim(p_SuperObjPerso))
        return C_DefaultMetaActionFinished;
    return C_DefaultMetaActionNotFinished;
}

/* 0x0048CDC0 */
tdstNodeInterpret *__cdecl fn_p_stFrozenWaitInit(HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                                    tdstNodeInterpret *p_stTree)
{

    p_stTree = fn_p_stDefaultActionInit(p_SuperObjPerso, p_stTree);

    fn_vSetActionParamlValue(0, p_SuperObjPerso,
        g_stEngineStructure.stEngineTimer.ulCurrentTimerCount + fn_lGetActionParamlValue(0, p_SuperObjPerso));

    return p_stTree;
}

/* 0x0048CE00 */
tducActionReturn __cdecl fn_ucFrozenWait(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
	tducActionReturn ucReturn ;

	ucReturn = (g_stEngineStructure.stEngineTimer.ulCurrentTimerCount < (unsigned long) fn_lGetActionParamlValue(0, p_SuperObjPerso))
		? C_DefaultMetaActionNotFinished
		: C_DefaultMetaActionFinished ;
	return 	ucReturn ;
}
