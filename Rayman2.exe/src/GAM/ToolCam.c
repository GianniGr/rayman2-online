#include "GAM.h"
#include <string.h>
#include "GAM/Specif/PC_WinMain.h"
#include "GAM/Actions/cineinfo.h"

#include "SPO.h"
#include "POS.h"

#include "MTH/MTH_flt.h"
#include "GLI/Camera.h"
#include "GLI/Specif/PC_DisplayMode.h"
#include "GAM/Specif/PC_DrawLock.h"

#include "GAM/ToolCam.h"

#include "GAM/ZeMem.h"
#define CAM_p_pGameMallocInHLM(sz)   fnp_vGameMallocInHLM((unsigned int)(sz))

void CAM_fn_vLoadCameraConstants(void);

/* 0x5004CC */
tdxHandleToViewportManagement CAM_fn_p_stGetViewPortManagement(long _lViewportNumber)
{
	if
	(
		(_lViewportNumber > CAM_Nb_Viewport)
	||	(_lViewportNumber == (long) CAM_e_NoViewport)
	)
		return NULL;
	else
		return(&g_stEngineStructure.a_hViewportArray[_lViewportNumber - 1]);
}

HIE_tdxHandleToSuperObject __cdecl CAM_fn_hGetActiveCamera(long _lViewportNumber)
{
	tdxHandleToViewportManagement	hViewport;

	hViewport = CAM_fn_p_stGetViewPortManagement(_lViewportNumber);
	return (hViewport->hCamera);
}

/* 0x0040B840 */
void CAM_fn_vAssignCameraToAViewport(long _lViewportNumber, HIE_tdxHandleToSuperObject _hCamera)
{
	tdxHandleToViewportManagement	hViewport;

	hViewport = CAM_fn_p_stGetViewPortManagement(_lViewportNumber);
	hViewport->hCamera = _hCamera;
	hViewport->bValid = TRUE;
}

void __cdecl CAM_fn_vReInitCameras(void)
{

	long							i;
	tdstNodeCamera					*p_stTempNodeCamera;
	tdstNodeCamera					*p_stNextNodeCamera;
	HIE_tdxHandleToSuperObject		hSuperObject ;
	tdxHandleToViewportManagement	hViewport;
	MS_tdxHandleToInternalCineinfo	hIntCineinfo;

	for (i = 1; i <= CAM_Nb_Viewport; i++)
	{
		hViewport = CAM_fn_p_stGetViewPortManagement(i);
		hViewport->hTempCamera = NULL;
		hViewport->bValid = FALSE;
	}

	LST2_M_DynamicForEachMovingElementOf(&g_stEngineStructure.hCameraList,p_stTempNodeCamera, p_stNextNodeCamera, i)
	{
	   if (p_stTempNodeCamera != NULL)
	   {

			hSuperObject=p_stTempNodeCamera->p_stSuperObjectCamera;
			hIntCineinfo = M_GetCineinfo(hSuperObject,Init);
			if
			(
				(hIntCineinfo -> bIsActive)
			&&	(hIntCineinfo -> eTypeOfViewport != CAM_e_NoViewport)
			)
			{
				CAM_fn_vAssignCameraToAViewport
				(
					hIntCineinfo -> eTypeOfViewport,
					hSuperObject
				);
			}
		}
	}
}

/* 0x0040B8D0 */
void __cdecl CAM_fn_vInitCameras(void)
{

	long							lSize;
	long							i;
	tdxHandleToViewportManagement	hViewport;

	lSize = sizeof(struct tdstViewportManagement_) * CAM_Nb_Viewport;
	g_stEngineStructure.a_hViewportArray = (tdxHandleToViewportManagement)M_p_GameMallocInHLM(lSize);

	CAM_fn_vReInitCameras();

	for (i = 1; i <= CAM_Nb_Viewport; i++)
	{
		hViewport = CAM_fn_p_stGetViewPortManagement(i);
		GLI_xCreateCamera(&hViewport->p_stCamera,GLI_C_lPersCamWithoutDistorsion);

	GLI_xSetCameraAspectAndRatio(hViewport->p_stCamera, MTH_M_xConstFloatToReal(1.5f), MTH_M_xConstFloatToReal(0.75f));
	}

	CAM_fn_vLoadCameraConstants();
}

ACP_tdxBool __cdecl CAM_fn_bSuperObjectIsACamera(HIE_tdxHandleToSuperObject _h_SprObj)
{

	MS_tdxHandleToCineinfo	h_Cineinfo;

	if(HIE_fn_ulGetSuperObjectType(_h_SprObj) != HIE_C_ulActor)
	   return FALSE;
	else
	{

		h_Cineinfo = M_GetMSHandle(_h_SprObj,Cineinfo);
		if ((struct tdstCineinfo_ *) h_Cineinfo == NULL)
			return FALSE;
		else
			return TRUE;
	}
}

void __cdecl CAM_fn_vActualizeAViewport(long _lViewport)
{
    tdxHandleToViewportManagement hViewport;
    struct GLI_tdstCamera_			*p_Camera;
    POS_tdstCompletePosition		stMatrix;
    MTH_tdxReal						xAngle,xRatio, xFocal;
    MTH3D_tdstVector				I,J,K;
    POS_tdstCompletePosition		*p_stCamera;
    HIE_tdxHandleToSuperObject		hCamera;

    hViewport = CAM_fn_p_stGetViewPortManagement(_lViewport);
    hCamera   = hViewport->hCamera;

    p_stCamera = HIE_fn_hGetSuperObjectGlobalMatrix(hCamera);

    POS_fn_vGetRotationMatrix( p_stCamera, &I, &J, &K );

    POS_fn_vCopyMatrix( &stMatrix, p_stCamera );

    MTH3D_M_vNegVector( &J, &J );
    POS_fn_vSetRotationMatrix( &stMatrix, &I, &K, &J );
    POS_fn_vInvertIsoMatrix( &stMatrix, &stMatrix );

    GAM_PC_M_ulWaitDrawSemaphore(g_stEngineStructure.hDrawSem);

    p_Camera = hViewport->p_stCamera;
    GLI_xSetCameraMatrix(p_Camera, &stMatrix);
    GLI_xGetCameraAspectAndRatio(p_Camera, &xAngle, &xRatio);
    xFocal = M_GetMSHandle(hCamera, Cineinfo)->hWork->xFocal;

    if (MTH_M_bIsNull(xFocal))
        xFocal = M_GetMSHandle(hCamera, Cineinfo)->hCurrent->xFocal;

    if (!MTH_M_bEqual(xFocal, xAngle))
    {
		GLI_xSetCameraAspectAndRatio(p_Camera, xFocal, xRatio);
		GLI_xSetViewportCamera(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDViewport, p_Camera);
		GLI_xAdjustCameraToViewport(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDViewport, p_Camera);
    }
    else
		GLI_xSetViewportCamera(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDViewport, p_Camera);

    GAM_PC_M_bReleaseDrawSemaphore(g_stEngineStructure.hDrawSem);
}

void __cdecl CAM_fn_vCameraManagement(void)
{

	tdxHandleToNodeCamera			p_stNodeCamera;
	long							i;
	tdxHandleToViewportManagement	hViewport;
	HIE_tdxHandleToSuperObject		hCamera;
	MS_tdxHandleToInternalCineinfo	hIntCineinfo;

	{
		LST2_M_DynamicForEachElementOf(&g_stEngineStructure.hCameraList, p_stNodeCamera, i)
		{
			if (p_stNodeCamera != NULL)
			{
				hCamera = p_stNodeCamera->p_stSuperObjectCamera;
				if(M_GetMSHandle(hCamera, Cineinfo)->ucVolIAFlags & C_VolIAFlags_CurrentAlreadyCopiedInWork)
				{
					hIntCineinfo = M_GetCineinfo(hCamera, Work);
				}
				else
				{
					hIntCineinfo = M_GetCineinfo(hCamera, Current);
				}
				if((hIntCineinfo->bIsActive) || (hIntCineinfo->eTypeOfViewport != CAM_e_NoViewport))
				{
					if(hIntCineinfo->eTypeOfViewport != CAM_e_NoViewport)
						fn_vTreatCameraHierarchy(p_stNodeCamera->p_stSuperObjectCamera, TRUE);
					else
						fn_vTreatCameraHierarchy(p_stNodeCamera->p_stSuperObjectCamera, FALSE);
				}
			}
		}
	}

	 for(i = CAM_Nb_Viewport; i > 0; i--)
	 {
		hViewport = CAM_fn_p_stGetViewPortManagement(i);
		if(hViewport->bValid)
			CAM_fn_vActualizeAViewport(i);
	 }
}

void __cdecl CAM_vDisplayInfo(void)
{
}
