#ifndef __POPROTO_H__
#define __POPROTO_H__

#include "PO/POHandl.h"
#include "GLI/VisuSet.h"
#include "PCS/PCS_Hdl.h"
#include "GEO/GeoObj.h"
#include "SPO/HieHand.h"
#include "MTH/MTH_flt.h"

extern void PO_fn_vFirstInit(void);

extern PO_tdxHandleToPhysicalObject PO_fn_hAllocPhysicalObject(void);
extern void PO_fn_vFreePhysicalObject(PO_tdxHandleToPhysicalObject _hPhysicalObject);

extern GEO_tdxHandleToVisualSet PO_fn_hGetVisualSet(PO_tdxHandleToPhysicalObject _hPhysicalObject);
extern void PO_fn_vSetVisualSet(PO_tdxHandleToPhysicalObject _hPhysicalObject
                                          ,GEO_tdxHandleToVisualSet _hNewVisualSet);

extern PCS_tdxHandleToPhysicalCollSet PO_fn_hGetCollideSet(PO_tdxHandleToPhysicalObject _hPhysicalObject);
extern void PO_fn_vSetCollideSet(PO_tdxHandleToPhysicalObject _hPhysicalObject
                         ,PCS_tdxHandleToPhysicalCollSet _hNewCollideSet);

extern GEO_tdxHandleToBoundingSphere PO_fn_hGetBoundingVolume(PO_tdxHandleToPhysicalObject _hPhysicalObject);
extern void PO_fn_vSetBoundingVolume(PO_tdxHandleToPhysicalObject _hPhysicalObject,
												GEO_tdxHandleToBoundingSphere _hNewBoundingVolume);

extern void HIE_fn_vComputeOnePoBoundingVolume(PO_tdxHandleToPhysicalObject _hPhysicalObject);

extern unsigned char PO_ucGetNumberOfRLIFromCharacter (HIE_tdxHandleToSuperObject hSprObj, unsigned char *ucIndex1, unsigned char *ucIndex2, MTH_tdxReal *p_xPercent) ;

#endif
