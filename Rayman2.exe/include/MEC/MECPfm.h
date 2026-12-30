#ifndef _MEC_MECPFM_H_
#define _MEC_MECPFM_H_

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MEC.h"
#include "POS.h"
#include "SPO.h"

void __cdecl MEC_fn_vUpdatePlatform (DNM_tdstDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, POS_tdxHandleToPosition hPreviousReferenceMatrix, POS_tdxHandleToPosition hInvPreviousReferenceMatrix);

void __cdecl MEC_fn_vDynamicComputeAbsoluteMatrix (struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, POS_tdxHandleToPosition hPreviousMatrix, POS_tdxHandleToPosition hInvPreviousMatrix, POS_tdxHandleToPosition hCurrentMatrix);

void __cdecl MEC_fn_vSetPlatformLink (struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, HIE_tdxHandleToSuperObject hFatherSupObj);

void __cdecl MEC_fn_vCutPlatformLink (struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj);
/* 0x0043DA30 */
void __cdecl MEC_fn_vForcePlatformLink (struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj, HIE_tdxHandleToSuperObject hFatherSupObj);
void __cdecl MEC_fn_vFreePlatformLink (struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj);

ACP_tdxBool __cdecl MEC_fn_vBasePlatformManagement (struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj);

#endif
