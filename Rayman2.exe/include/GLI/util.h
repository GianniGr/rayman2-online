#ifndef GLI_UTIL_H
#define GLI_UTIL_H

#include "MTH/MTH3D.h"

typedef MTH_tdxReal  GLI_tdxValue ;

#define GLI_M_FloatToValue(A)   MTH_M_xFloatToReal(A)

#define GLI_M_LongToValue(A)    MTH_M_xLongToReal( A )

#define GLI_M_Mul(A,B)          MTH_M_xMul(A, B)
#define GLI_M_Sub(A,B)          MTH_M_xSub(A, B)
#define GLI_M_Add(A,B)          MTH_M_xAdd(A, B)
#define GLI_M_Div(A,B)          MTH_M_xDiv(A, B)

#define GLI_M_PIO4            MTH_C_PiBy4

#endif
