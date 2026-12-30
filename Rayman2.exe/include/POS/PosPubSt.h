#ifndef __POSPUBST_H__
#define __POSPUBST_H__

#include "MTH/MTH3D.h"

#define POS_C_ulIdentityMatrixFlag		1
#define POS_C_ulTranslationMatrixFlag	2
#define POS_C_ulRotationMatrixFlag		3

#define POS_C_ulCompleteMatrixFlag		4

typedef struct POS_stCompletePosition
{
	unsigned long		ulType;
	MTH3D_tdstVector	stTranslationVectorPriv;
	MTH3D_tdstMatrix	stRotationMatrixPriv;
	MTH3D_tdstMatrix	stTransformMatrixPriv;
} POS_tdstCompletePosition;

typedef struct POS_stCompletePosition * POS_tdxHandleToPosition ;

#endif
