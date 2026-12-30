#pragma once

#include "acp_base.h"
#include "HDL/HDL.h"
#include "GAM/GAMLst.h"
#include "GAM/ObjsTbls.h"
#include "GEO.h"

typedef struct tdstFamilyList_
{
 LST2_M_DynamicElementDeclaration(tdxHandleToFamilyList)

 long otObjectFamilyType;

 LST2_M_StaticAnchorDeclaration(tdxHandleToState) hForStateArray;

 tdxHandleToObjectsTablesList h_DefaultObjectsTable;

 LST2_M_StaticAnchorDeclaration(tdxHandleToObjectsTablesList) hForObjectsTablesList;

 GEO_tdxHandleToBoundingSphere hBoundingSphere;

 unsigned long ulNumberOfChannels;

 unsigned char ucPriority;

 unsigned char ucOptimized;

} tdstFamily;

#include "GAM/STRUCTUR/StdObjSt.h"

extern void fn_vLastDesinitFamilyStructure();
extern void fn_vDesinitFamilyStructureForPriority(unsigned char ucPriority);
extern tdxHandleToFamilyList fn_hFindOrAddFAmily(tdObjectType otFamilyType);
extern tdxHandleToFamilyList fn_hFindFamily(tdObjectType otFamilyType);

extern GEO_tdxHandleToBoundingSphere fn_vGetBoundingVolumeOfFamily(tdxHandleToFamilyList h_Family);
extern void fn_vSetBoundingVolumeOfFamily(tdxHandleToFamilyList h_Family,GEO_tdxHandleToBoundingSphere hBV);

extern tdxHandleToObjectsTablesList  fn_vGetDefaultObjectsTableOfFamily(tdxHandleToFamilyList h_Family);
extern void fn_vSetDefaultObjectsTableOfFamily(tdxHandleToFamilyList h_Family,tdxHandleToObjectsTablesList h_DefaultObjectsTable);

extern tdxHandleToObjectsTablesList fn_hGetObjectsTableOfFamilyByIndex(tdxHandleToFamilyList _hFamily, ACP_tdxIndex _xIndex);
