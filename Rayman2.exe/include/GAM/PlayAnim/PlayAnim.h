#ifndef GAM_PLAYANIM_PLAYANIM_MIRROR_H
#define GAM_PLAYANIM_PLAYANIM_MIRROR_H

#define PLA_C_wRandomFrame	 -32768

#define __PLA_NB_MAX_SUPOBJ__		512L
#define __PLA_LIM_SUPOBJ_ALLOC__	512L

#include "acp_base.h"
#include "SPO/HieHand.h"
#include "GAM/GAMHandl.h"
#include "cpa_std.h"

extern ACP_tdxBool PLA_fn_bSetNewStateWithRandom(HIE_tdxHandleToSuperObject p_stSuperObject,tdxHandleToState  h_WantedState);

extern void PLA_fn_vSetCurrFrame(HIE_tdxHandleToSuperObject p_stSuperObject,short _wFrame);

extern BOOL PLA_fn_vInitNewState(HIE_tdxHandleToSuperObject p_stSuperObject,tdxHandleToState  h_State);
/* 0x0040FF10 */
extern BOOL PLA_fn_bTestNewState(HIE_tdxHandleToSuperObject p_stSuperObject,tdxHandleToState  h_WantedState);
/* 0x0040FF70 */
extern BOOL PLA_fn_bTestCurrentAction(HIE_tdxHandleToSuperObject p_stSuperObject,tdxHandleToState  h_FirsStateOfAction);
/* 0x00410310 */
extern BOOL PLA_fn_bTestIfEndOfAction(HIE_tdxHandleToSuperObject p_stSuperObject);
/* 0x00410340 */
BOOL PLA_fn_bTestIfEndOfAnim(HIE_tdxHandleToSuperObject p_stSuperObject);

struct MTH3D_tdstVector_ * PLA_fn_stGetLinearSpeedVector(HIE_tdxHandleToSuperObject p_stSuperObject,short sLastFrame);
struct MTH3D_tdstMatrix_ * PLA_fn_stGetAngularSpeedMatrix(HIE_tdxHandleToSuperObject p_stSuperObject,short sLastFrame);
/* 0x0040E800 */
ACP_tdxBool PLA_fn_bSkipCurrentFrame(HIE_tdxHandleToSuperObject p_stSuperObject);

extern void PLA_fn_vUpdateTransparencyForModules(HIE_tdxHandleToSuperObject p_stSuperObject) ;

#endif
