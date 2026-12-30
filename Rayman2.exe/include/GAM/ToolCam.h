#ifndef RAYMAN2_GAM_TOOLCAM_H
#define RAYMAN2_GAM_TOOLCAM_H

#include "acp_base.h"
#include "SPO/HieHand.h"
#include "GAM/GAMLst.h"

#define CAM_Nb_Viewport	2

typedef struct tdstViewportManagement_
{
	HIE_tdxHandleToSuperObject	hCamera;
	HIE_tdxHandleToSuperObject	hTempCamera;
	struct GLI_tdstCamera_		*p_stCamera;
	ACP_tdxBool					bValid;
}tdstViewportManagement;

typedef struct tdstNodeCamera_
{
	HIE_tdxHandleToSuperObject	p_stSuperObjectCamera;
	LST2_M_DynamicElementDeclaration(tdxHandleToNodeCamera)
} tdstNodeCamera;

/* 0x40BAD0 */
void __cdecl CAM_fn_vCameraManagement(void);

/* 0x40B950 */
void __cdecl CAM_fn_vActualizeAViewport(long _lViewport);

/* 0x0040B840 */
void		CAM_fn_vAssignCameraToAViewport(long, HIE_tdxHandleToSuperObject);

void		CAM_vDisplayInfo(void);

ACP_tdxBool __cdecl CAM_fn_bSuperObjectIsACamera(HIE_tdxHandleToSuperObject hSuperObj); /* 0x40b930 */

/* 0x40B8D0 */
void __cdecl CAM_fn_vInitCameras(void);

void		CAM_fn_vReInitCameras(void);

/* 0x40B830 */
HIE_tdxHandleToSuperObject __cdecl CAM_fn_hGetActiveCamera(long _lViewportNumber);

#endif
