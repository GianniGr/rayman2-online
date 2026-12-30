#ifndef _MEC_MECCOL_H_
#define _MEC_MECCOL_H_

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MEC.h"
#include "MTH/MTH3D.h"

#include "SPO.h"
#include "POS.h"

extern DNM_tdstMecObstacle *g_a_stObstacle;

ACP_tdxBool __cdecl MEC_fn_bCollision (long *p_lObstacle, DNM_tdstMecObstacle *p_stObstacle, struct DNM_stDynamics *p_stDynamic,
                                       HIE_tdxHandleToSuperObject p_stSupObj, POS_tdstCompletePosition *p_stStartPosition,
                                       POS_tdstCompletePosition *p_stEndPosition, ACP_tdxBool bBackFace); /* 0x0043EEC0 */
ACP_tdxBool __cdecl MEC_fn_vComputeAdjustVector (MTH3D_tdstVector *p_stAdjustVector, struct DNM_stDynamics *p_stDynamic,
                                                 long lObstacle, DNM_tdstMecObstacle *p_stObstacle, long lObstacleMin); /* 0x0043FA40 */
void __cdecl MEC_fn_vReportCollideActor (HIE_tdxHandleToSuperObject hCollideSupObj, DNM_tdstMecObstacle *p_stCollideObstacle); /* 0x0043F470 */
void __cdecl MEC_fn_vReportCollision (struct DNM_stDynamics *p_stDynamic, HIE_tdxHandleToSuperObject hSupObj,
                                      long lNbObstacle, DNM_tdstMecObstacle *a_stObstacle, long lObstacle); /* 0x0043F510 */

void __cdecl MEC_fn_vFillCollisionReport (struct DNM_stDynamics *p_stDynamic);                            /* 0x0043F940 */
void __cdecl MEC_fn_vEdgeAnalysis (struct DNM_stDynamics *p_stDynamic, long lObstacle,
                                   DNM_tdstMecObstacle *p_stObstacle, DNM_tdstMecObstacle *p_stGround); /* 0x0043FF20 */
void __cdecl MEC_fn_vCrashAnalysis (struct DNM_stDynamics *p_stDynamic, long lObstacle, DNM_tdstMecObstacle *p_stObstacle); /* 0x004405D0 */

#endif
