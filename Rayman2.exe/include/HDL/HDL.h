#ifndef RAYMAN2_HDL_HDL_H
#define RAYMAN2_HDL_HDL_H

#include "acp_base.h"

typedef struct GEO_tdstGeometricObject_		*ACP_tdxHandleOfObject;
typedef struct GEO_tdstFaceMapDescriptor_	*ACP_tdxHandleOfFMD;
typedef struct GLI_tdstMaterial_			*ACP_tdxHandleOfMaterial;
typedef ACP_tdxIndex						ACP_tdxHandleOfElement;
typedef struct GEO_tdstSprite_				*ACP_tdxHandleOfSprite;

typedef void 								*ACP_tdxHandleToRadiosity;

typedef struct VET_tdstVisualEnvironment_	*ACP_tdxHandleToVisualEnvironment;
typedef struct GLI_tdstTexture_				*ACP_tdxHandleOfTexture;

#include "MEC/hMecMatC.h"

typedef struct GLD_tdstViewportAttributes_* GLD_tdxHandleToViewportAttributes;

typedef void * HIE_tdxHandleToVoid;
#define GEO_tdxHandleToMatrix POS_tdxHandleToPosition

typedef struct GLI_tdstLight_                           *GLI_tdxHandleToLight;
typedef struct GLI_tdstCamera_                          *GLI_tdxHandleToCamera;

typedef void* DNM_tdxHandleToMecIdentityCard;

#endif
