#ifndef __PCS_FUNCT_H__
#define __PCS_FUNCT_H__

#include "PCS/PCS_Hdl.h"
#include "HDL/HDL.h"

extern ACP_tdxHandleOfObject PCS_fn_hGetGeoObjOfPhysicalCollSet(
                                          unsigned char                   ucZoneType,
                                          PCS_tdxHandleToPhysicalCollSet  hPhyCollSet);

extern void PCS_fn_vSetGeoObjOfPhysicalCollSet(
                                          unsigned char                   ucZoneType,
                                          PCS_tdxHandleToPhysicalCollSet  hPhyCollSet,
                                          ACP_tdxHandleOfObject           hGeoObj);

extern void PCS_fn_vAddPhysicalCollSetToBoundingVolume(
                                          ACP_tdxHandleOfObject           _hBoundingVolume,
                                          PCS_tdxHandleToPhysicalCollSet  _hPhyCollSet);

#endif
