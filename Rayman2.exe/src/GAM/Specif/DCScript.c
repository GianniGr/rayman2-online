/*
 =======================================================================================
  Name        : DCScript.c
  Description : Dreamcast levels: the handlers of the script rows the console has and the
                PC lacks (RAYMAN2_DREAMCAST_LEVELS, GAM/Specif/DCScript.h)

  The original engine's dummies (condition, function, procedure), with two differences
  (docs/DEVIATIONS.md): they skip their node's parameters, so the rule goes on with the
  next command (the original's return at the first parameter, which on the PC would end the
  rule there), and the function's value is the integer 0 (the original leaves it unset).
  The condition is true, as the original's.
 =======================================================================================
 */

#include "AI.h"
#include "AI/GSParam.h"
#include "GAM/Specif/DCScript.h"

/* the node after the parameters of the node before p_stTree */
extern tdstNodeInterpret *__cdecl fn_p_stSwapNextParameter2(tdstNodeInterpret *p_stTree);

tdstNodeInterpret *__cdecl fn_p_stDummyCondition(HIE_tdstSuperObject *p_SuperObjPerso,
                                                    tdstNodeInterpret *p_stTree, long *p_lValue)
{
    (void)p_SuperObjPerso;
    *p_lValue = 1;
    return fn_p_stSwapNextParameter2(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stDummyFunction(HIE_tdstSuperObject *p_SuperObjPerso,
                                                   tdstNodeInterpret *p_stTree,
                                                   tdstGetSetParam *p_stValue)
{
    (void)p_SuperObjPerso;
    M_Full_GetSetParam_Integer(p_stValue, 0);
    return fn_p_stSwapNextParameter2(p_stTree);
}

tdstNodeInterpret *__cdecl fn_p_stDummy(HIE_tdstSuperObject *p_SuperObjPerso, tdstNodeInterpret *p_stTree)
{
    (void)p_SuperObjPerso;
    return fn_p_stSwapNextParameter2(p_stTree);
}
