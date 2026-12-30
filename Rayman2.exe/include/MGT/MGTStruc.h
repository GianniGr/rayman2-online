#pragma once

#include "acp_base.h"
#include "HDL/HDL.h"

struct GEO_tdstGeometricObject_;
struct MTH3D_tdstVector_;
struct COL_tdstOctree_;
struct HIE_tdstSuperObject_;

#define MGT_MAX_NUMBEROF_MAGNETS         5
#define MGT_MAX_NUMBEROF_MODIFIEDOBJECTS 20

typedef struct MGT_tdstMagnetModification_
{
    ACP_tdxIndex                  xIndexOfModifiedObject;
    ACP_tdxIndex                  xNbPoints;
    struct HIE_tdstSuperObject_   *h_SuperObject;
    char                         *d_cFieldBitsModifiedPoints;
    char                         *d_cFieldBitsInfluencedPoints;
    unsigned long                *d_ulCurrentDuration;
    ACP_tdxIndex                  xIndexOfActivatedMagnet;
    ACP_tdxBool                   bUsed;
} MGT_tdstMagnetModification;

typedef MGT_tdstMagnetModification *MGT_tdxHandleToMagnetModification;

typedef struct MGT_tdstModifiedObject_
{
    struct GEO_tdstGeometricObject_ *p_stMorphedObject;
    MGT_tdstMagnetModification      *aDEF_hMagnet[MGT_MAX_NUMBEROF_MAGNETS];
    char                            *d_cFieldBitsAlreadyInfluencedPoints;
    struct MTH3D_tdstVector_        *d_stOriginalPosition;
    struct COL_tdstOctree_          *p_stOctree;
    struct HIE_tdstSuperObject_      *h_SuperObject;
} MGT_tdstModifiedObject;

typedef MGT_tdstModifiedObject *MGT_tdxHandleToModifiedObject;
