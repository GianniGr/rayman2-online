#ifndef GLI_SPECIF_PC_BIGGLOBALS_H
#define GLI_SPECIF_PC_BIGGLOBALS_H
#include "MTH/MTH3D.h"

#define GLI_C_lMaxVertexPerObject 2500

typedef struct GLI_tdstAligned3DVector_
{
    MTH_tdxReal xX;
    MTH_tdxReal xY;
    MTH_tdxReal xZ;
    MTH_tdxReal ALIGN;
}
GLI_tdstAligned3DVector;

typedef struct GLI_tdstAligned2DVector_
{
    MTH_tdxReal   xX;
    MTH_tdxReal   xY;
    MTH_tdxReal   xOoZ;
    /* 4-byte integers (long has 8 bytes on x86_64 Linux) */
    unsigned int  ulPackedColor;
}
GLI_tdstAligned2DVector;

typedef struct GLI_tdst2DUVValues_
{
    MTH_tdxReal xU;
    MTH_tdxReal xV;
}
GLI_tdst2DUVValues;

#endif
