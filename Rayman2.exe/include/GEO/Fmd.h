#ifndef __GEO_FMD_H
#define __GEO_FMD_H

 #define __GEO_EXTERN

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "GEO/ErrGEO.h"
#include "GEO/MMGGEO.h"

typedef MTH_tdxReal GLI_tdxUVValue ;

typedef struct ACP_tdst2DUVValues_
{
	GLI_tdxUVValue xU;
	GLI_tdxUVValue xV;
}
ACP_tdst2DUVValues ;

typedef struct GEO_tdstFaceMapDescriptor_
{
    ACP_tdst2DUVValues stUVValues[3];
	GMT_tdxHandleToGameMaterial hMaterial;
} GEO_tdstFaceMapDescriptor ;

extern void
GEO_xCreateFaceMapDescriptor ( ACP_tdxHandleOfFMD  *hFmd ) ;

extern void
GEO_xSetFaceMapDescriptorUV ( ACP_tdxHandleOfFMD  hFmd ,
							  ACP_tdst2DUVValues *p_stUVA,
							  ACP_tdst2DUVValues *p_stUVB,
							  ACP_tdst2DUVValues *p_stUVC) ;

extern void
GEO_xGetFaceMapDescriptorUV ( ACP_tdxHandleOfFMD  hFmd ,
							  ACP_tdst2DUVValues *p_stUVA,
							  ACP_tdst2DUVValues *p_stUVB,
							  ACP_tdst2DUVValues *p_stUVC) ;

extern void
GEO_xSetFaceMapDescriptorGameMaterial ( ACP_tdxHandleOfFMD  hFmd ,
							        GMT_tdxHandleToGameMaterial  hMaterial);

extern void
GEO_xGetFaceMapDescriptorGameMaterial ( ACP_tdxHandleOfFMD  hFmd ,
							        GMT_tdxHandleToGameMaterial  *p_hMaterial);

extern void
GEO_xSetFaceMapDescriptorMaterial ( ACP_tdxHandleOfFMD  hFmd ,
							        ACP_tdxHandleOfMaterial  hMaterial);

extern void
GEO_xGetFaceMapDescriptorMaterial ( ACP_tdxHandleOfFMD  hFmd ,
							        ACP_tdxHandleOfMaterial  *p_hMaterial);

#endif
