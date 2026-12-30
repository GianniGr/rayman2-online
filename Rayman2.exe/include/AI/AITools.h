#ifndef RAYMAN2_AI_AITOOLS_H
#define RAYMAN2_AI_AITOOLS_H

#define DISTANCE_TO_ORIGIN                    0x00
#define DISTANCE_TO_CENTER_OF_BOUNDING_VOLUME 0x80

#define C_DISTANCE_X   1
#define C_DISTANCE_Y   2
#define C_DISTANCE_Z   4
#define C_DISTANCE_XY  3
#define C_DISTANCE_XZ  5
#define C_DISTANCE_YZ  6
#define C_DISTANCE_XYZ 7

#define C_DISTANCE_MASK C_DISTANCE_XYZ

struct tdstGetSetParam_;
struct GEO_tdstColor_;
struct DNM_stReport;
struct HIE_tdstSuperObject_;
struct MTH3D_tdstVector_;
struct WP_tdstWayPoint_;

MTH_tdxReal fn_xComputeDirectionAngle(struct MTH3D_tdstVector_ *p_stVector);

/* the difference unrounded, as the retail compiler leaves it on the x87 stack (docs/DEVIATIONS.md 87) */
double __cdecl fn_dComputeBestEcartDirectionAngle(float xAngleFollowed, float xAngleToFollow);

MTH_tdxReal fn_xDistanceBetweenPersoAndWP(HIE_tdxHandleToSuperObject p_SuperObjPerso, struct WP_tdstWayPoint_ *hWP);

MTH_tdxReal fn_xExtendedDistanceBetweenPerso(HIE_tdxHandleToSuperObject p_SuperObjPerso1, HIE_tdxHandleToSuperObject p_SuperObjPerso2, unsigned char ucFlags);

MTH_tdxReal fn_xRealModuloAround(MTH_tdxReal xFrom,MTH_tdxReal xModulus,MTH_tdxReal xValue);

struct DNM_stReport *fn_pstGetDNMReport(HIE_tdxHandleToSuperObject p_SuperObjPerso);

unsigned char fn_ucIsThereFloatIfYesConvertItToInteger(struct tdstGetSetParam_ *p_stParam);
/* 0x00482F10 */
unsigned char fn_ucAreThereFloatIfYesConvertThem(struct tdstGetSetParam_ *p_stParam1,struct tdstGetSetParam_ *p_stParam2);

/* 0x00482A00 */
void fn_vGetCenterOfBoundingVolume(HIE_tdxHandleToSuperObject hPerso,struct MTH3D_tdstVector_ *p_stVertex);

/* 0x00482F50 */
unsigned char fn_ucInternalTurn(HIE_tdxHandleToSuperObject p_SuperObjPerso,MTH_tdxReal  xAngle);

void fn_vConvertParamToColor(struct tdstGetSetParam_ *p_stParam,struct GEO_tdstColor_ *p_stColor);
void fn_vConvertColorToParam(struct GEO_tdstColor_ *p_stColor,struct tdstGetSetParam_ *p_stParam);

/* 0x004829D0 */
char *__cdecl fn_szGetStringFromTextOrStringParam(struct tdstGetSetParam_ *p_stValue);

/* the width that superimposed objects are scaled to (width / 640) */
/* that of the 4:3 band */
#include "GLI/GLI_ratio.h"
#define AI_TA_dwScreenWidth \
    ((unsigned long)MTH_M_xRealToLong(MTH_M_xMul(GLI_g_xSafeAreaRatio, MTH_M_xLongToReal( \
        g_stEngineStructure.stFixViewportAttr.dwWidth))))

#endif
