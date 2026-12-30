#ifndef GLI_MATERIAL_ST_H
#define GLI_MATERIAL_ST_H

#include "MTH/MTH3D.h"
#include "GEO.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH2D.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "POS.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtSyst.h"
#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"
#include "GLI.h"
#include "GLI/Specif/PC_Material.h"

typedef struct GLI_tdstMaterial_
{
    unsigned long xMaterialType;
    GEO_tdstColor stAmbient;
    GEO_tdstColor stDiffuse;
    GEO_tdstColor stSpecular;
    GEO_tdstColor stColor;
    long lSpecularExponent;
    struct GLI_tdstTexture_ *p_stTexture;
    MTH_tdxReal fAddU;
    MTH_tdxReal fAddV;
    MTH_tdxReal fConstantAddU;
    MTH_tdxReal fConstantAddV;
    long lIncrementIsEnable;
    unsigned long dwActualRefreshNumber;
    GLI_tdstAnimatedTextureNode *p_stFistAnimatedTExtureNode;
    GLI_tdstAnimatedTextureNode *p_stActualAnimatedTExtureNode;
    long lNumberOfDisplayNode;
    MTH_tdxReal xActualDisplayTimeSinceStartOfLastTexture;
    ACP_tdxBool xIsLocked;
} GLI_tdstMaterial;

#endif
