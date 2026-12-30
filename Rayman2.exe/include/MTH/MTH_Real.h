#ifndef MTH_MTH_REAL_MIRROR_H
#define MTH_MTH_REAL_MIRROR_H

#include "MTH/MTH_def.h"

typedef signed long	MTH_tdxFixed19_12;
typedef long    MTH_tdxFixed16_16;
typedef float   MTH_tdxFloat;
typedef double  MTH_tdxDouble;

typedef MTH_tdxFloat            MTH_tdxReal;
#include "MTH/MTH_flt.h"

#define MTH_M_xConstFloatToReal(_x) ((MTH_tdxReal)(_x))

#define MTH_M_xFloatToFixed16_16( X )       (long)( (X) * 65536.0F )

#define MTH_M_xFloatToFloat( X )            (X)
#define MTH_M_xFloatToDouble( X )           (double) (X)
#define MTH_M_xFloatToLong MTH_M_xRealToLongOpt

#define MTH_M_xDoubleToFloat( X )           (float) (X)

#define MTH_M_xLongToFloat( X )             (float) (X)

#define MTH_M_xRealToFixed16_16         MTH_M_xFloatToFixed16_16
#define MTH_M_xRealToFloat              MTH_M_xFloatToFloat
#define MTH_M_xRealToDouble             MTH_M_xFloatToDouble
#define MTH_M_xFloatToReal              MTH_M_xFloatToFloat
#define MTH_M_xDoubleToReal             MTH_M_xDoubleToFloat
#define MTH_M_xLongToReal               MTH_M_xLongToFloat
#define MTH_M_xRealToLong               MTH_M_xFloatToLong

#endif
