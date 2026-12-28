/*
 =======================================================================================
  Name        : SctScene.c
  Description : The scene feed of the modern renderer (SCT/SctScene.h)

  Walks the sectors as SCT_fn_vSendSectorWhereIAmToViewport and the hierarchy as HieDraw.c do,
  with the same tests except the culling. HIE_fn_vPushMatrix would write the objects' global
  matrices, so the walk multiplies the local matrices itself, as the camera matrix stack does.
 =======================================================================================
 */

#include "SCT/SctScene.h"
#include "HIE/HieSpObj.h"
#include "SPO/HieExt.h"
#include "SPO/HieDraw.h"
#include "SPO/HieDrw.h"
#include "SCT/SectExt.h"
#include "GAM.h"
#include "GAM/Basic.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/STRUCTUR/Engmode.h"
#include "GEO/GeoBdVol.h"
#include "GLI/GLI_BigGlobals.h"
#include "GLI/GLI_Defn.h"
#include "GLI/Vpt3D.h"
#include "GLI/matstack.h"
#include "GLI/VisuSet.h"
#include "GLI/VisuS_st.h"
#include "IPO/IPOFunct.h"
#include "PO/POProto.h"
#include "POS.h"
#include "POS/PosProto.h"
#include <SDL3/SDL_timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCT_C_lSceneMaxPoints	2500	/* GLI_xSendObjectToViewportWithLights draws no larger object */

extern ACP_tdxBool g_bInGameMenu;

static SCT_tdstScene					SCT_gs_stScene;
static const POS_tdstCompletePosition	*SCT_gs_p_stSceneCamera;

static void SCT_fn_vReportScene(unsigned long long ullTime);

const SCT_tdstScene *SCT_fn_p_stGetScene(void)
{
	return &SCT_gs_stScene;
}

/* the report's file, NULL: no report, and the feed is off */
static const char *SCT_fn_szSceneReport(void)
{
	static const char	*s_szFile = NULL;
	static long			s_bRead = 0;

	if (!s_bRead)
	{
		s_szFile = getenv("R2_SCENE_REPORT");
		s_bRead = 1;
	}
	return s_szFile;
}

/* room for one more entry of a list */
static long SCT_fn_bSceneRoom(void **_p_d_vList, long *_p_lMax, long _lNb, size_t _ulSize)
{
	void	*d_vNew;
	long	lMax = *_p_lMax != 0 ? *_p_lMax * 2 : 512;

	if (_lNb < *_p_lMax)
		return 1;
	d_vNew = realloc(*_p_d_vList, (size_t)lMax * _ulSize);
	if (d_vNew == NULL)
		return 0;
	*_p_d_vList = d_vNew;
	*_p_lMax = lMax;
	return 1;
}

/* the geometry of a superobject, as fn_vSendOneModuleToViewPort chooses it; NULL: it draws none */
static GEO_tdstGeometricObject *SCT_fn_p_stSceneGeometry(HIE_tdstSuperObject *_hSprObj, const POS_tdstCompletePosition *_p_stMatrix)
{
	unsigned long					ulType = HIE_fn_ulGetSuperObjectType(_hSprObj);
	void							*hObject = HIE_fn_hGetSuperObjectObject(_hSprObj);
	PO_tdxHandleToPhysicalObject	hPO;
	GEO_tdstVisualSet				*hVS;
	GEO_tdxHandleToBoundingSphere	hSphere;
	MTH3D_tdstVector				stCenter;

	if (hObject == NULL)
		return NULL;
	if (ulType & (HIE_C_ulEDT_Geometric | HIE_C_ulSpecialEffect))
		return (GEO_tdstGeometricObject *)hObject;
	if (ulType == HIE_C_ulPO)
		hPO = (PO_tdxHandleToPhysicalObject)hObject;
	else if (ulType == HIE_C_ulIPO || ulType == HIE_C_ulIPO_Mirror)
		hPO = IPO_fn_hGetPhysicalObject(hObject);
	else
		return NULL;
	hVS = hPO != NULL ? PO_fn_hGetVisualSet(hPO) : NULL;
	if (hVS == NULL || hVS->xNbLodDefinitions <= 0)
		return NULL;
	hSphere = PO_fn_hGetBoundingVolume(hPO);
	if (hVS->xNbLodDefinitions == 1 || hSphere == NULL)
		return hVS->d_p_stLodDefinitions[0];
	POS_fn_vMulMatrixVertex(&stCenter, (POS_tdstCompletePosition *)_p_stMatrix, GEO_fn_pGetCenterPointOfBoundingSphere(hSphere));
	POS_fn_vMulMatrixVertex(&stCenter, (POS_tdstCompletePosition *)SCT_gs_p_stSceneCamera, &stCenter);
	return GLI_hGetVisualSetGeometricForADistance(hVS, MTH3D_M_xNormVector(&stCenter));
}

static void SCT_fn_vAddSceneObject(HIE_tdstSuperObject *_hSprObj, const POS_tdstCompletePosition *_p_stMatrix, unsigned long _ulFlags)
{
	SCT_tdstScene			*p_stScene = &SCT_gs_stScene;
	SCT_tdstSceneObject		*p_stObject;
	GEO_tdstGeometricObject	*p_stGeo = SCT_fn_p_stSceneGeometry(_hSprObj, _p_stMatrix);
	short					wIndex;

	if (p_stGeo == NULL || (short)p_stGeo->xNbPoints > SCT_C_lSceneMaxPoints
	 || !SCT_fn_bSceneRoom((void **)&p_stScene->d_stObject, &p_stScene->lMaxObjects, p_stScene->lNbObjects, sizeof(SCT_tdstSceneObject)))
		return;
	p_stObject = &p_stScene->d_stObject[p_stScene->lNbObjects++];
	p_stObject->hSprObj = _hSprObj;
	p_stObject->p_stGeo = p_stGeo;
	p_stObject->ulFlags = _ulFlags;
	if (GEO_bIsLookAt(p_stGeo))
		p_stObject->ulFlags |= SCT_C_ulSceneLookAt;
	if (HIE_fn_ulGetSuperObjectType(_hSprObj) == HIE_C_ulIPO_Mirror)
		p_stObject->ulFlags |= SCT_C_ulSceneMirror;
	GLI_fn_vHwMatrixOfPosition(&p_stObject->stMatrix, (POS_tdstCompletePosition *)_p_stMatrix);
	p_stObject->lFirstElement = p_stScene->lNbElements;
	for (wIndex = 0; wIndex < p_stGeo->xNbElements; wIndex++)
	{
		SCT_tdstSceneElement	*p_stElement;

		if (!SCT_fn_bSceneRoom((void **)&p_stScene->d_stElement, &p_stScene->lMaxElements, p_stScene->lNbElements, sizeof(SCT_tdstSceneElement)))
			break;
		p_stElement = &p_stScene->d_stElement[p_stScene->lNbElements++];
		p_stElement->wIndex = wIndex;
		p_stElement->hHwElement = GLI_fn_hHwElementOfObject(p_stGeo, wIndex, &p_stElement->hHwEnd, &p_stElement->xRatio);
	}
	p_stObject->lNbElements = p_stScene->lNbElements - p_stObject->lFirstElement;
}

/* A superobject and its children, as HIE_fn_vSendStaticWorldToViewport and
   HIE_fn_vSendCharacterModulesToViewPort (_ulFlags: SCT_C_ulSceneCharacter) */
static void SCT_fn_vWalkSceneObjects(HIE_tdstSuperObject *_hSprObj, const POS_tdstCompletePosition *_p_stFather, long _lDrawMask, unsigned long _ulFlags)
{
	POS_tdstCompletePosition	stMatrix, stBuffer;
	HIE_tdstSuperObject			*hChild;
	ACP_tdxIndex				i;

	if (_hSprObj->hLocalMatrix == NULL || ((_ulFlags & SCT_C_ulSceneCharacter) && HIE_fn_SO_bIsSuperimposed(_hSprObj)))
		return;
	POS_fn_vMulMatrixMatrix(&stMatrix, (POS_tdstCompletePosition *)_p_stFather, HIE_fn_p_stGetDrawnLocalMatrix(_hSprObj, &stBuffer));
	_lDrawMask &= HIE_fn_lGetSuperObjectDrawMask(_hSprObj);
	if (HIE_M_MustBeDisplayed(_lDrawMask) && !HIE_fn_SO_bIsHidden(_hSprObj))
		SCT_fn_vAddSceneObject(_hSprObj, &stMatrix, _ulFlags);

	HIE_M_ForEachChildOf(_hSprObj, hChild, i)
	{
		if (!(_ulFlags & SCT_C_ulSceneCharacter) || HIE_fn_ulGetSuperObjectType(hChild) != HIE_C_ulActor)
			SCT_fn_vWalkSceneObjects(hChild, &stMatrix, _lDrawMask, _ulFlags);
	}
}

/* An actor, as HIE_fn_vSendCharacterToViewport: its matrix goes through the platform it stands on */
static void SCT_fn_vWalkSceneCharacter(HIE_tdstSuperObject *_hSprObj, long _lDrawMask)
{
	POS_tdstCompletePosition	stMatrix, stFather, stBuffer;
	POS_tdstCompletePosition	*p_stDrawn;
	HIE_tdstSuperObject			*hFather, *hChild;
	ACP_tdxIndex				i;

	if (_hSprObj->hLocalMatrix == NULL || HIE_fn_SO_bIsSuperimposed(_hSprObj) || HIE_fn_SO_bIsHidden(_hSprObj)
	 || !M_ObjectIsActive((struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(_hSprObj)))
		return;
	_lDrawMask |= ~HIE_C_InheritableFlags;
	_lDrawMask &= HIE_fn_lGetSuperObjectDrawMask(_hSprObj);
	if (!HIE_M_MustBeDisplayed(_lDrawMask))
		return;

	p_stDrawn = HIE_fn_p_stGetDrawnLocalMatrix(_hSprObj, &stBuffer);
	hFather = HIE_M_hGetSuperObjectFather(_hSprObj);
	if (hFather && (HIE_fn_ulGetSuperObjectType(hFather) == HIE_C_ulActor)
	 && (fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hFather, StandardGame)) != 0))
		POS_fn_vMulMatrixMatrix(&stMatrix, HIE_fn_p_stGetDrawnLocalMatrix(hFather, &stFather), p_stDrawn);
	else
		POS_fn_vCopyMatrix(&stMatrix, p_stDrawn);

	HIE_M_ForEachChildOf(_hSprObj, hChild, i)
	{
		if (HIE_fn_ulGetSuperObjectType(hChild) != HIE_C_ulActor)
			SCT_fn_vWalkSceneObjects(hChild, &stMatrix, _lDrawMask, SCT_C_ulSceneCharacter);
	}
}

/* A sector: its scenery, then its actors. In the in-game menu the original sends no scenery and
   only the actors that are not frozen */
static void SCT_fn_vWalkSceneSector(HIE_tdstSuperObject *_hSprObjSector, long _lDrawMask)
{
	SECT_tdxHandleOfElementLstCharacter	hCharacter;
	POS_tdstCompletePosition			stIdentity;
	ACP_tdxIndex						i;

	if (!g_bInGameMenu && HIE_fn_hGetSuperObjectBoundingVolume(_hSprObjSector) != NULL)
	{
		POS_fn_vSetIdentityMatrix(&stIdentity);
		SCT_fn_vWalkSceneObjects(_hSprObjSector, &stIdentity, _lDrawMask, 0);
	}
	SECT_M_ForEachCharListInSector(_hSprObjSector, hCharacter, i)
	{
		HIE_tdstSuperObject	*hCharacterSO = SECT_GetCharacterInList(hCharacter);
		long				lMask = HIE_fn_lGetSuperObjectDrawMask(hCharacterSO);

		if ((lMask & GLI_C_lDrawNothing)
		 && (!g_bInGameMenu || (fn_ulStandardGameGetCustomBitsSO(hCharacterSO) & GAM_C_CustBitUnfreezable)))
			SCT_fn_vWalkSceneCharacter(hCharacterSO, lMask & _lDrawMask);
	}
}

void SCT_fn_vBuildScene(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdstSuperObject *_hSprObjSector, long _lDrawMask)
{
	SECT_tdxHandleOfElementLstGraphicInteraction	hGraphicList;
	ACP_tdxIndex									i;
	Uint64											ullStart;

	if (SCT_fn_szSceneReport() == NULL)
		return;
	ullStart = SDL_GetTicksNS();
	SCT_gs_stScene.lNbObjects = 0;
	SCT_gs_stScene.lNbElements = 0;
	SCT_gs_p_stSceneCamera = &((GLI_tdstSpecificAttributesFor3D *)_p_stVpt->p_vSpecificToXD)->p_stCam->stMatrix;
	SCT_fn_vWalkSceneSector(_hSprObjSector, _lDrawMask);
	SECT_M_ForEachGraphicNodeInGraphicInteractionList(_hSprObjSector, hGraphicList, i)
	{
		if (g_bInGameMenu || g_stEngineStructure.cCameraMode == C_CamModeLook
		 || SCT_fn_wGetModeInGraphicList(hGraphicList) != C_SECT_ModeLookOnly)
			SCT_fn_vWalkSceneSector(SECT_GetSectorInGraphicList(hGraphicList), _lDrawMask);
	}
	SCT_fn_vReportScene(SDL_GetTicksNS() - ullStart);
}

/*----------------------------------------------------------------------------------------*/
/* The report                                                                             */
/*----------------------------------------------------------------------------------------*/

#define SCT_C_lSceneReportDraws	50		/* the draws of a line */
#define SCT_C_xSceneMaxError	0.00001f	/* of a matrix's element in camera space, against its largest term */

long SCT_g_lSceneView = SCT_C_lSceneViewNone;

static struct
{
	char				szLevel[32];
	unsigned long		ulDraws;
	unsigned long		ulObjects, ulElements, ulNoTwin;	/* fed */
	unsigned long		ulDouble;		/* fed twice */
	unsigned long		a3_ulSent[3];	/* sent by the draw, by view */
	unsigned long		a3_ulMissing[3];/* of them, not in the feed */
	unsigned long		ulGeometry;		/* main view: another level of detail than fed */
	unsigned long		ulMatrix;		/* main view: another matrix than fed */
	unsigned long		ulStack;		/* main view: the engine's global matrix (GLI_fn_bHwSendElement's) is not the one drawn */
	MTH_tdxReal			xMaxMatrix, xMaxStack;	/* their largest errors */
	unsigned long long	ullTime, ullMaxTime;
} SCT_gs_stReport;

static void SCT_fn_vWriteReport(void)
{
	FILE	*p_stFile;

	if (SCT_gs_stReport.ulDraws != 0 && (p_stFile = fopen(SCT_fn_szSceneReport(), "a")) != NULL)
	{
		fprintf(p_stFile, "%s draws %lu objects %lu elements %lu notwin %lu double %lu sent %lu missing %lu mirror %lu mirrormissing %lu "
		        "geometry %lu matrix %lu stack %lu maxmatrix %.4f maxstack %.4f ns %llu maxns %llu\n", SCT_gs_stReport.szLevel, SCT_gs_stReport.ulDraws,
		        SCT_gs_stReport.ulObjects, SCT_gs_stReport.ulElements, SCT_gs_stReport.ulNoTwin, SCT_gs_stReport.ulDouble,
		        SCT_gs_stReport.a3_ulSent[SCT_C_lSceneViewMain], SCT_gs_stReport.a3_ulMissing[SCT_C_lSceneViewMain],
		        SCT_gs_stReport.a3_ulSent[SCT_C_lSceneViewMirror], SCT_gs_stReport.a3_ulMissing[SCT_C_lSceneViewMirror],
		        SCT_gs_stReport.ulGeometry, SCT_gs_stReport.ulMatrix, SCT_gs_stReport.ulStack,
		        SCT_gs_stReport.xMaxMatrix, SCT_gs_stReport.xMaxStack,
		        SCT_gs_stReport.ullTime, SCT_gs_stReport.ullMaxTime);
		fclose(p_stFile);
	}
	memset(&SCT_gs_stReport, 0, sizeof(SCT_gs_stReport));
}

static void SCT_fn_vReportScene(unsigned long long ullTime)
{
	const SCT_tdstScene	*p_stScene = &SCT_gs_stScene;
	const char			*szLevel = fn_p_szGetLevelName();
	long				i, j;

	if (SCT_gs_stReport.ulDraws >= SCT_C_lSceneReportDraws || strncmp(SCT_gs_stReport.szLevel, szLevel, sizeof(SCT_gs_stReport.szLevel) - 1) != 0)
		SCT_fn_vWriteReport();
	strncpy(SCT_gs_stReport.szLevel, szLevel, sizeof(SCT_gs_stReport.szLevel) - 1);
	SCT_gs_stReport.ulDraws++;
	SCT_gs_stReport.ulObjects += p_stScene->lNbObjects;
	SCT_gs_stReport.ulElements += p_stScene->lNbElements;
	for (i = 0; i < p_stScene->lNbElements; i++)
		SCT_gs_stReport.ulNoTwin += p_stScene->d_stElement[i].hHwElement == NULL;
	for (i = 0; i < p_stScene->lNbObjects; i++)
	{
		for (j = 0; j < i && p_stScene->d_stObject[j].hSprObj != p_stScene->d_stObject[i].hSprObj; j++)
			;
		SCT_gs_stReport.ulDouble += j < i;
	}
	SCT_gs_stReport.ullTime += ullTime;
	if (ullTime > SCT_gs_stReport.ullMaxTime)
		SCT_gs_stReport.ullMaxTime = ullTime;
}

void SCT_fn_vSetSceneView(long _lView)
{
	SCT_g_lSceneView = SCT_fn_szSceneReport() != NULL ? _lView : SCT_C_lSceneViewNone;
}

/* the camera's view of _p_stWorld against the matrix on the camera matrix stack: 1 when it is another
   one, its largest error kept in *_p_xMax */
static long SCT_fn_bOtherMatrix(const GLI_tdstHwMatrix *_p_stCamera, const GLI_tdstHwMatrix *_p_stWorld, MTH_tdxReal *_p_xMax)
{
	GLI_tdstHwMatrix	stDrawn;
	long				i, j, bOther = 0;

	GLI_fn_vHwMatrixOfPosition(&stDrawn, g_p_stCurrentInCamCoordsMatrix);
	for (i = 0; i < 16; i++)
	{
		MTH_tdxReal	xSum = 0.0f, xLargest = 1.0f, xError;

		for (j = 0; j < 4; j++)
		{
			MTH_tdxReal	xTerm = _p_stCamera->a16_xValue[j * 4 + i % 4] * _p_stWorld->a16_xValue[i / 4 * 4 + j];

			xSum += xTerm;
			xLargest = MTH_M_xMax(xLargest, MTH_M_xAbs(xTerm));
		}
		xError = MTH_M_xAbs(xSum - stDrawn.a16_xValue[i]);
		if (xError > SCT_C_xSceneMaxError * xLargest)
		{
			bOther = 1;
			*_p_xMax = MTH_M_xMax(*_p_xMax, xError);
		}
	}
	return bOther;
}

void SCT_fn_vSceneObjectSent(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdstSuperObject *_hSprObj, GEO_tdstGeometricObject *_p_stGeo)
{
	const SCT_tdstScene	*p_stScene = &SCT_gs_stScene;
	GLI_tdstHwMatrix	stCamera, stGlobal;
	long				i;

	if (_p_stGeo == NULL)
		return;
	SCT_gs_stReport.a3_ulSent[SCT_g_lSceneView]++;
	for (i = 0; i < p_stScene->lNbObjects && p_stScene->d_stObject[i].hSprObj != _hSprObj; i++)
		;
	if (i == p_stScene->lNbObjects)
	{
		SCT_gs_stReport.a3_ulMissing[SCT_g_lSceneView]++;
		return;
	}
	if (SCT_g_lSceneView != SCT_C_lSceneViewMain)
		return;
	SCT_gs_stReport.ulGeometry += p_stScene->d_stObject[i].p_stGeo != _p_stGeo;
	GLI_fn_vHwMatrixOfPosition(&stCamera, &((GLI_tdstSpecificAttributesFor3D *)_p_stVpt->p_vSpecificToXD)->p_stCam->stMatrix);
	GLI_fn_vHwMatrixOfPosition(&stGlobal, g_p_stCurrentMatrix);
	SCT_gs_stReport.ulMatrix += SCT_fn_bOtherMatrix(&stCamera, &p_stScene->d_stObject[i].stMatrix, &SCT_gs_stReport.xMaxMatrix);
	SCT_gs_stReport.ulStack += SCT_fn_bOtherMatrix(&stCamera, &stGlobal, &SCT_gs_stReport.xMaxStack);
}
