#define PCS_MAIN
#include "PCS/PCS_Str.h"
#include "PCS/PCS_Hdl.h"
#include "PCS/PCS_Mcr.h"
#include "PCS/PCS_Prt.h"

ACP_tdxHandleOfObject PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(PCS_tdxHandleToPhysicalCollSet _hPhyCollSet)
{
  return( PCS_M_hGetZdrGeoObjOfPhysicalCollSet(_hPhyCollSet) );
}

ACP_tdxHandleOfObject PCS_fn_hGetZddGeoObjOfPhysicalCollSet(PCS_tdxHandleToPhysicalCollSet _hPhyCollSet)
{
  return( PCS_M_hGetZddGeoObjOfPhysicalCollSet(_hPhyCollSet) );
}

ACP_tdxHandleOfObject PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(PCS_tdxHandleToPhysicalCollSet _hPhyCollSet)
{
  return( PCS_M_hGetZdeGeoObjOfPhysicalCollSet(_hPhyCollSet) );
}

ACP_tdxHandleOfObject PCS_fn_hGetZdmGeoObjOfPhysicalCollSet(PCS_tdxHandleToPhysicalCollSet _hPhyCollSet)
{
  return( PCS_M_hGetZdmGeoObjOfPhysicalCollSet(_hPhyCollSet) );
}
#include "GAM/ZdxStuff.h"
#include "GAM.h"

ACP_tdxHandleOfObject PCS_fn_hGetGeoObjOfPhysicalCollSet(unsigned char ucZoneType,PCS_tdxHandleToPhysicalCollSet _hPhyCollSet)
{
   switch( ucZoneType )
   {
   case C_ucTypeZdd:
     return( PCS_M_hGetZddGeoObjOfPhysicalCollSet(_hPhyCollSet) );
     break;
   case C_ucTypeZdm:
     return( PCS_M_hGetZdmGeoObjOfPhysicalCollSet(_hPhyCollSet) );
     break;
   case C_ucTypeZdr:
     return( PCS_M_hGetZdrGeoObjOfPhysicalCollSet(_hPhyCollSet) );
     break;
   case C_ucTypeZde:
     return( PCS_M_hGetZdeGeoObjOfPhysicalCollSet(_hPhyCollSet) );
     break;
   default:
       return NULL;
       break;
   }
}
