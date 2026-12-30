/*
 =======================================================================================
  Name        : DCScript.h
  Description : Dreamcast levels: the handlers of the script rows the console has and the
                PC lacks (RAYMAN2_DREAMCAST_LEVELS, GAM/Specif/DCScript.c)

  In Dreamcast mode each PC table (conditions, functions, procedures) gets one row past its
  own, with the handler below; GAM/Specif/DCConv.c renumbers the console's rows the PC has
  no handler for to it (GAM_C_uwDCConditionDummy ...). The original engine's form for a
  function a platform lacks: the dummy.
 =======================================================================================
 */
#ifndef __DCSCRIPT_H__
#define __DCSCRIPT_H__

extern tdstNodeInterpret *__cdecl fn_p_stDummyCondition(HIE_tdstSuperObject *p_SuperObjPerso,
                                                           tdstNodeInterpret *p_stTree, long *p_lValue);
extern tdstNodeInterpret *__cdecl fn_p_stDummyFunction(HIE_tdstSuperObject *p_SuperObjPerso,
                                                          tdstNodeInterpret *p_stTree,
                                                          tdstGetSetParam *p_stValue);
extern tdstNodeInterpret *__cdecl fn_p_stDummy(HIE_tdstSuperObject *p_SuperObjPerso,
                                                  tdstNodeInterpret *p_stTree);

#endif /* __DCSCRIPT_H__ */
