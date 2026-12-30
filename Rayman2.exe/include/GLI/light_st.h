#ifndef GLI_LIGHT_ST_H
#define GLI_LIGHT_ST_H

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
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
#include "GEO.h"
#include "GLI/Specif/PC_Light.h"

typedef struct GLI_tdstLight_
{
    long b_lOnOff;
    long bThisLightIsZBuffered;
    long lTypeOfLight;
    MTH_tdxReal xFar;
    MTH_tdxReal xNear;
    MTH_tdxReal xLittleAlpha;
    MTH_tdxReal xBigAlpha;
    MTH_tdxReal xLittleTangent;
    MTH_tdxReal xBigTangent;
    POS_tdstCompletePosition stMatrix;
    GLI_tdstZBufferForLight stZBuffer;
    GEO_tdstColor stColor;
    unsigned char bValid;
    unsigned char ucObjectLighted;
    unsigned char bIsPainting;
    unsigned char ucIsAlpha;
    MTH3D_tdstVector xInter_Min_Pos;
    MTH3D_tdstVector xExter_Min_Pos;
    MTH3D_tdstVector xInter_Max_Pos;
    MTH3D_tdstVector xExter_Max_Pos;
    MTH3D_tdstVector xCenterBox;
    MTH_tdxReal xRadius;
    MTH_tdxReal xIntensity_Min;
    MTH_tdxReal xIntensity_Max;
    GEO_tdstColor stBackgroundColor;
}
GLI_tdstLight;

#endif
