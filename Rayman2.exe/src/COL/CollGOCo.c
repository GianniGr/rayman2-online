#include <math.h>
#include <string.h>
#include <stddef.h>
#include "COL/CollGOCo.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH_flt.h"
#include "MEC.h"
#include "GAM.h"
#include "MEC/MECTools.h"
#include "GMT/GmtFunct.h"

#define COL_M_hGetMechanicsMaterial(_hGameMat) \
    GMT_fn_hGetMechanicsMaterial((GMT_tdxHandleToGameMaterial)(_hGameMat))

COL_tdstCollisionCase COL_g_stCollisionCase[COL_C_xMaxNumberOfCollisions + 1]; /* 0x004F8C40 */
COL_tdstCollisionCase *COL_g_stCollisionCaseReal = COL_g_stCollisionCase;

COL_tdstGVForCollision COL_g_stGVForCol;   /* 0x004F6F80 */
long COL_g_lNbElementsInTable = 75;

extern long COL_g_lMaxNumberOfCollisions;

#define C_wDoubleEdge 2

#define COL_C_xEdgeTimeEpsilon  0.001   /* 0x49CE00 */
#define COL_C_xEdgePosEpsilon   0.005   /* 0x49CE08 */
#define COL_C_xSortTimeEpsilon  0.0001f

#define M_bEqEps(a, b, eps)  MTH_M_bEqualWithEpsilon((a), (b), (eps))

#define M_bVecEqEps(pV, x, y, z, eps) \
    ( M_bEqEps((pV)->xX, (x), (eps)) && \
      M_bEqEps((pV)->xY, (y), (eps)) && \
      M_bEqEps((pV)->xZ, (z), (eps)) )

/* 0x0048FCA0 */
void __cdecl
COL_fn_vAddInStaticCollisionTable(MTH_tdxReal       _xT,
                                  MTH3D_tdstVector *_p_stTranslation,
                                  MTH3D_tdstVector *_p_stHit,
                                  MTH3D_tdstVector *_p_stNormal,
                                  GMT_tdxHandleToGameMaterial _hDynMat,
                                  GMT_tdxHandleToGameMaterial _hStatMat,
                                  ACP_tdxIndex      _xDynamicGeomEntity,
                                  ACP_tdxIndex      _xStaticGeomEntity,
                                  void             *_p_vParameter1,
                                  short             _sParameter2,
                                  MTH3D_tdstVector *_p_stMovement,
                                  MTH_tdxReal       _xSphereRadius,
                                  MTH3D_tdstVector *_p_stEndPosition)
{
    long                   i;
    COL_tdstCollisionCase *p_stCollisionCase;
    GMT_tdxHandleToCollideMaterial hCollideMaterial;

    hCollideMaterial = GMT_fn_hGetCollideMaterial(_hDynMat);
    if ((hCollideMaterial != GMT_C_InvalidCollideMaterial) &&
        (GMT_fn_hGetCollideMaterialIdentifier(hCollideMaterial) & (1 << 3)))
    {
        hCollideMaterial = GMT_fn_hGetCollideMaterial(_hStatMat);
        if ((hCollideMaterial == GMT_C_InvalidCollideMaterial) ||
            ((GMT_fn_hGetCollideMaterialIdentifier(hCollideMaterial) & 4) != 4))
            return;
    }

    if (_xStaticGeomEntity == COL_C_xHighEdgeEntity ||
        _xStaticGeomEntity == COL_C_xLowEdgeEntity)
    {
        p_stCollisionCase = COL_g_stCollisionCaseReal;
        for (i = 0; i < COL_g_lNbElementsInTable; i++)
        {
            if (p_stCollisionCase->xStaticGeomEntity == _xStaticGeomEntity &&
                p_stCollisionCase->p_vParameter1 == _p_vParameter1 &&
                M_bEqEps(p_stCollisionCase->xCollisionTime, _xT, COL_C_xEdgeTimeEpsilon) &&
                M_bVecEqEps(&p_stCollisionCase->stCollisionPoint,
                            _p_stHit->xX, _p_stHit->xY, _p_stHit->xZ, COL_C_xEdgePosEpsilon) &&
                M_bVecEqEps(&p_stCollisionCase->stCollisionNormal,
                            _p_stNormal->xX, _p_stNormal->xY, _p_stNormal->xZ, COL_C_xEdgePosEpsilon))
            {
                p_stCollisionCase->sParameter2 |= C_wDoubleEdge;
                return;
            }
            p_stCollisionCase++;
        }
    }

    p_stCollisionCase = COL_g_stCollisionCaseReal;
    for (i = 0; i < COL_g_lNbElementsInTable; i++)
    {
        if (M_bEqEps(_xT, p_stCollisionCase->xCollisionTime, COL_C_xSortTimeEpsilon))
        {
            if (_p_stNormal->xX < p_stCollisionCase->stCollisionNormal.xX)
            {
                int                    iNumberOfElementToCopy = 0;
                COL_tdstCollisionCase *p   = p_stCollisionCase;
                COL_tdstCollisionCase *end = COL_g_stCollisionCaseReal + COL_g_lNbElementsInTable;

                while (p++ < end) iNumberOfElementToCopy++;
                if (p == (COL_g_stCollisionCase + (COL_C_xMaxNumberOfCollisions + 1)))
                    iNumberOfElementToCopy--;
                if (iNumberOfElementToCopy)
                    memmove(p_stCollisionCase + 1, p_stCollisionCase,
                            iNumberOfElementToCopy * sizeof(COL_g_stCollisionCase[0]));
                break;
            }
        }
        else if (_xT < p_stCollisionCase->xCollisionTime)
        {
            int                    iNumberOfElementToCopy = 0;
            COL_tdstCollisionCase *p   = p_stCollisionCase;
            COL_tdstCollisionCase *end = COL_g_stCollisionCaseReal + COL_g_lNbElementsInTable;

            while (p++ < end) iNumberOfElementToCopy++;
            if (p == (COL_g_stCollisionCase + (COL_C_xMaxNumberOfCollisions + 1)))
                iNumberOfElementToCopy--;
            if (iNumberOfElementToCopy)
                memmove(p_stCollisionCase + 1, p_stCollisionCase,
                        iNumberOfElementToCopy * sizeof(COL_g_stCollisionCase[0]));
            break;
        }
        p_stCollisionCase++;
    }

    if (i == COL_g_lMaxNumberOfCollisions)
        return;

    p_stCollisionCase->xCollisionTime = _xT;
    MTH3D_M_vCopyVector(&p_stCollisionCase->stTranslation,     _p_stTranslation);
    MTH3D_M_vCopyVector(&p_stCollisionCase->stCollisionPoint,  _p_stHit);
    MTH3D_M_vCopyVector(&p_stCollisionCase->stCollisionNormal, _p_stNormal);
    MTH3D_M_vCopyVector(&p_stCollisionCase->stMovement,        _p_stMovement);
    MTH3D_M_vCopyVector(&p_stCollisionCase->stEndPosition,     _p_stEndPosition);
    p_stCollisionCase->hDynamicMaterial   = _hDynMat;
    p_stCollisionCase->hStaticMaterial    = _hStatMat;
    p_stCollisionCase->xDynamicGeomEntity = _xDynamicGeomEntity;
    p_stCollisionCase->xStaticGeomEntity  = _xStaticGeomEntity;
    p_stCollisionCase->xSphereRadius      = _xSphereRadius;
    p_stCollisionCase->p_vParameter1      = _p_vParameter1;
    p_stCollisionCase->sParameter2        = _sParameter2;

    if (COL_g_lNbElementsInTable == COL_g_lMaxNumberOfCollisions)
        return;
    COL_g_lNbElementsInTable++;
}

#include "GAM/Actions/CollSet.h"
#include "GAM/Actions/SectInfo.h"
#include "GAM/Collisio.h"
