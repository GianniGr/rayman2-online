#include "PO/POStruc.h"
#include "PO/POProto.h"

GEO_tdxHandleToVisualSet PO_fn_hGetVisualSet(PO_tdxHandleToPhysicalObject _hPhysicalObject)
{
  return(_hPhysicalObject->_hVisualSet);
}

GEO_tdxHandleToBoundingSphere PO_fn_hGetBoundingVolume(PO_tdxHandleToPhysicalObject _hPhysicalObject)
{
  return(_hPhysicalObject->_hBoundingVolume);
}
