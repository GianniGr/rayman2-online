#include "SPO.h"
#include "HIE/Specif/PC_HieSpObj.h"
#include "POS.h"
#include <string.h>

#include "MMG/CpaMmg.h"

#include "GEO/GeoMem.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/matstack.h"
#include "GLD/GLD_Pub.h"
#include "SPO/HieMtStk.h"
#include "GLI/Vpt3D.h"

#define HIE_g_a_hMatrixStack (HIE_g_a_hMatrixStack_backing + 1)
/* 0x004B98D4 */
GEO_tdxHandleToMatrix HIE_g_hCurrentMatrix;
long HIE_g_lNbMatrixInStack = 0;
long HIE_g_lNbMatrixInCameraStack;   /* 0x0051606C */

GEO_tdxHandleToMatrix GEO_fn_hCreateMatrix(void)
{
	GEO_tdxHandleToMatrix hReturn = NULL;

	GEO_M_CPAMalloc(hReturn, GEO_tdxHandleToMatrix, sizeof(POS_tdstCompletePosition), E_uwGEONotEnoughtMemory);
		POS_fn_vSetIdentityMatrix(hReturn);
	return hReturn;
}

void HIE_fn_vCreateMatrixStack(void)
{
    HIE_g_a_hMatrixStack[0] = GEO_fn_hCreateMatrix();
    HIE_g_lNbMatrixInStack  = 1;
}

#define HIE_M_vUpdateStack()\
{\
	g_p_stCurrentMatrix=HIE_g_hCurrentMatrix=HIE_g_a_hMatrixStack[HIE_g_lNbMatrixInStack-1];\
}

void HIE_fn_vInitMatrixStack(void)
{
	HIE_g_lNbMatrixInStack=0;
	POS_fn_vSetIdentityMatrix(HIE_g_a_hMatrixStack[HIE_g_lNbMatrixInStack]);
	HIE_g_lNbMatrixInStack++;
	HIE_M_vUpdateStack();
}

ACP_tdxBool HIE_fn_bLoadIdentity(void)
{
	if( HIE_g_lNbMatrixInStack == HIE_C_lMaxMatrixInStack )
		return FALSE;

	HIE_g_a_hMatrixStack[HIE_g_lNbMatrixInStack] = HIE_g_a_hMatrixStack[0];
	HIE_g_lNbMatrixInStack++;
	HIE_M_vUpdateStack();
	return OK;
}

ACP_tdxBool HIE_fn_bPopMatrix(void)
{
	if( HIE_g_lNbMatrixInStack == 0 )
		return FALSE;

	HIE_g_lNbMatrixInStack--;
	HIE_M_vUpdateStack();
	return OK;
}

ACP_tdxBool HIE_fn_bStoreMatrix( GEO_tdxHandleToMatrix _hMatrix )
{
	if( HIE_g_lNbMatrixInStack == HIE_C_lMaxMatrixInStack )
		return FALSE;

	HIE_g_a_hMatrixStack[HIE_g_lNbMatrixInStack] = _hMatrix;

	HIE_g_lNbMatrixInStack++;
	HIE_M_vUpdateStack();
	return OK;
}

extern POS_tdstCompletePosition  *g_p_stCurrentInCamCoordsMatrix;   /* 0x00514D64 */

extern POS_tdstCompletePosition HIE_g_a_stCameraMatrixStack[HIE_C_lMaxMatrixInStack + 1];

#define HIE_M_vUpdateCameraMatrixStack()	\
{\
	g_p_stCurrentInCamCoordsMatrix = &HIE_g_a_stCameraMatrixStack[HIE_g_lNbMatrixInCameraStack-1];	\
}

/* The camera matrix stack without the camera: the matrix to world each object is drawn with. The
   hierarchy's global matrix is not always that one: it is the step's while the draw is blended
   (HIE/HieBlend.c), and one computed earlier in the frame stays */
static POS_tdstCompletePosition HIE_gs_a_stDrawnMatrixStack[HIE_C_lMaxMatrixInStack + 1];

void HIE_fn_vSetDrawnMatrix(long _lIndex, POS_tdstCompletePosition *_p_stLocalMatrix)
{
	POS_fn_vMulMatrixMatrix(&HIE_gs_a_stDrawnMatrixStack[_lIndex], &HIE_gs_a_stDrawnMatrixStack[_lIndex-1], _p_stLocalMatrix);
}

POS_tdstCompletePosition *HIE_fn_p_stGetDrawnMatrix(void)
{
	return &HIE_gs_a_stDrawnMatrixStack[HIE_g_lNbMatrixInCameraStack-1];
}

ACP_tdxBool HIE_fn_bInitCameraMatrixStack(GLD_tdxHandleToViewportAttributes _hVpt)
{
	HIE_g_lNbMatrixInCameraStack=0;
	POS_fn_vSetIdentityMatrix(&HIE_gs_a_stDrawnMatrixStack[0]);
	POS_fn_vCopyMatrix(&HIE_g_a_stCameraMatrixStack[HIE_g_lNbMatrixInCameraStack] , &((( GLI_tdstSpecificAttributesFor3D *)_hVpt->p_vSpecificToXD)->p_stCam)->stMatrix);
	HIE_fn_vInitBlendedCameraMatrixStack(&HIE_g_a_stCameraMatrixStack[HIE_g_lNbMatrixInCameraStack]);
	HIE_g_lNbMatrixInCameraStack++;
	HIE_M_vUpdateCameraMatrixStack();
	return OK;
}

ACP_tdxBool HIE_fn_bPushOnCameraMatrixStack( GEO_tdxHandleToMatrix _hMatrix )
{
	if( !HIE_g_lNbMatrixInCameraStack || HIE_g_lNbMatrixInCameraStack == HIE_C_lMaxMatrixInStack )
		return FALSE;

	POS_fn_vMulMatrixMatrix( &HIE_g_a_stCameraMatrixStack[HIE_g_lNbMatrixInCameraStack] , &HIE_g_a_stCameraMatrixStack[HIE_g_lNbMatrixInCameraStack-1]
																						,  _hMatrix );
	HIE_fn_vSetDrawnMatrix(HIE_g_lNbMatrixInCameraStack, _hMatrix);
	HIE_g_lNbMatrixInCameraStack++;
	HIE_M_vUpdateCameraMatrixStack();

	return OK;
}

ACP_tdxBool HIE_fn_bPopOnCameraMatrixStack(void)
{
	if( HIE_g_lNbMatrixInCameraStack == 0 )
		return FALSE;

	HIE_g_lNbMatrixInCameraStack--;
	HIE_M_vUpdateCameraMatrixStack();

	return OK;
}
