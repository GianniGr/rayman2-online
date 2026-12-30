#define IPO_FRIEND
#include "IPO/IPOFunct.h"
#include "IPO/IPOStruc.h"

PO_tdxHandleToPhysicalObject IPO_fn_hGetPhysicalObject(IPO_tdxHandleToInstanciatedPhysicalObject _hInstanciatedPhysicalObject)
{
    return _hInstanciatedPhysicalObject->hPhysicalObject;
}

/* 0x0042DE30 */
ACP_tdxHandleToRadiosity IPO_fn_hGetRadiosity(IPO_tdxHandleToInstanciatedPhysicalObject _hInstanciatedPhysicalObject)
{
    return _hInstanciatedPhysicalObject->hReceivedLightIntensity;
}

/* 0x0042DE40 */
void IPO_fn_vSetRadiosity(IPO_tdxHandleToInstanciatedPhysicalObject _hInstanciatedPhysicalObject, ACP_tdxHandleToRadiosity _hRadiosity)
{
    _hInstanciatedPhysicalObject->hReceivedLightIntensity = _hRadiosity;
}
