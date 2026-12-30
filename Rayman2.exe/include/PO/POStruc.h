#ifndef __IPOSTRUC_H__
#define __IPOSTRUC_H__

#include "GLI/VisuSet.h"
#include "PCS/PCS_Hdl.h"
#include "GEO/GeoObj.h"

typedef struct PO_tdstPhysicalObject_
{
  GEO_tdxHandleToVisualSet        _hVisualSet;
  PCS_tdxHandleToPhysicalCollSet      _hCollideSet;
  GEO_tdxHandleToBoundingSphere		_hBoundingVolume;
} PO_tdstPhysicalObject;

#endif
