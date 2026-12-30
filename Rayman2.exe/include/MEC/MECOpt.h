#ifndef _MEC_MECOPT_H_
#define _MEC_MECOPT_H_

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MEC.h"
#include "POS.h"
#include "MTH/MTH3D.h"

void __cdecl MEC_fn_vGravitySpeed (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT);                  /* 0x0043DF40 */
void __cdecl MEC_fn_vInertia (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT, POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix); /* 0x0043DF70 */
void __cdecl MEC_fn_vAddTiltSpeed (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDt);                                   /* 0x0043E0A0 */

void __cdecl MEC_fn_vCancelTilt(struct DNM_stDynamics *p_stDynamic);
void __cdecl MEC_fn_vPositionLimit (struct DNM_stDynamics *p_stDynamic, MTH3D_tdstVector *p_stSafePreviousPosition); /* 0x0043E940 */
void __cdecl MEC_fn_vSpeedLimit (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT, POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix); /* 0x0043EAC0 */
void __cdecl MEC_fn_vImposeSpeed (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT, POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix);  /* 0x0043E350 */
void __cdecl MEC_fn_vAddSpeed (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT, POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix);     /* 0x0043E4E0 */
void __cdecl MEC_fn_vProposeSpeed (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT, POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix); /* 0x0043E680 */
void __cdecl MEC_fn_vAdjustScaleData (struct DNM_stDynamics *p_stDynamic, POS_tdxHandleToPosition hMatrix, POS_tdxHandleToPosition hInvMatrix); /* 0x0043ECA0 */
void __cdecl MEC_fn_vAddStream (struct DNM_stDynamics *p_stDynamic, MTH_tdxReal xDT, ACP_tdxBool bSlide); /* 0x0043E810 */
void __cdecl MEC_fn_vImposeRotation (struct DNM_stDynamics *p_stDynamic);                                 /* 0x0043E870 */
void __cdecl MEC_fn_vAdditionnalTranslation (struct DNM_stDynamics *p_stDynamic);                         /* 0x0043E900 */

#endif
