#ifndef IPO_IPOFUNCT_H
#define IPO_IPOFUNCT_H

#include "HDL/HDL.h"
#include "PO/POHandl.h"
#include "IPO/IPOHandl.h"

PO_tdxHandleToPhysicalObject IPO_fn_hGetPhysicalObject(IPO_tdxHandleToInstanciatedPhysicalObject _hInstanciatedPhysicalObject);

ACP_tdxHandleToRadiosity IPO_fn_hGetRadiosity(IPO_tdxHandleToInstanciatedPhysicalObject _hInstanciatedPhysicalObject);
void IPO_fn_vSetRadiosity(IPO_tdxHandleToInstanciatedPhysicalObject _hInstanciatedPhysicalObject, ACP_tdxHandleToRadiosity _hRadiosity);

#endif
