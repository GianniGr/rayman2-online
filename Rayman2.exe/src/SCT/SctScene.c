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
#include "SCT/Sector.h"
#include "GLI/Specif/PC_Light.h"
#include "GAM/Actions/MSlight.h"
#include "ISI/ISI_Ext.h"
#include "ISI/ISI_Func.h"
#include "ISI/Specif/PC_Func.h"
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
#include "GEO/GeoSprit.h"
#include "GMT/GmtFunct.h"
#include "GLI/Camera.h"
#include "MTH/MTH_fopt.h"
#include "GLI/sprite.h"
#include "GLI/watrplan.h"
#include "GLI/Object.h"
#include "GLI/GLI_BigGlobals.h"
#include "GLI/GLI_Defn.h"
#include "GLI/GLI_ratio.h"
#include "GLI/Vpt3D.h"
#include "GLI/matstack.h"
#include "GLI/VisuSet.h"
#include "GLI/VisuS_st.h"
#include "IPO/IPOFunct.h"
#include "PO/POProto.h"
#include "POS.h"
#include "POS/PosProto.h"
#include "GliModern/GliModern.h"
#include <SDL3/SDL_timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCT_C_lSceneMaxPoints	2500	/* GLI_xSendObjectToViewportWithLights draws no larger object */

extern ACP_tdxBool g_bInGameMenu;

static SCT_tdstScene					SCT_gs_a_stScene[2];
static SCT_tdstScene					*SCT_gs_p_stScene = &SCT_gs_a_stScene[0];
static SCT_tdstScene					*SCT_gs_p_stPrevious = &SCT_gs_a_stScene[1];	/* its superobjects are only compared, never read */
static long								*SCT_gs_d_lSlot;		/* the previous scene's objects by superobject, -1: free */
static long								SCT_gs_lNbSlots;		/* a power of two */
static ACP_tdxBool						SCT_gs_bForget = TRUE;
static const POS_tdstCompletePosition	*SCT_gs_p_stSceneCamera;
static struct GLD_tdstViewportAttributes_	*SCT_gs_p_stSceneVpt;
static MTH3D_tdstVector					SCT_gs_a2_stCameraAxis[2];	/* its x and y in the world */
static MTH_tdxReal						SCT_gs_xSceneFade = 1.0f;	/* of the actor walked, by its distance */

/* the sector and the actor walked: what lights them */
static struct
{
	long							lSector;
	long							lNbMoving;		/* the dynamic lights, the first in d_lObjectLight */
	long							lFirstActors, lNbActors;	/* the sector's static lights for its actors */
	long							lOwn;			/* the actor's own light, -1: none */
	ACP_tdxBool						bActor;
	ACP_tdxBool						bOff, bOwnOff;	/* taken from it (HIE_C_Flag_ExcluLight, its own start colours) */
	GEO_tdxHandleToBoundingSphere	hSphere;		/* NULL: every light reaches it */
	MTH3D_tdstVector				stCenter;
	MTH_tdxReal						xRadius;
	long							lFirstLight, lNbLights;	/* what is left for its parts */
	unsigned char					ucNbRLI, ucIndex1, ucIndex2;	/* HIE_vSetCharactereRLI */
	MTH_tdxReal						xPercent;
} SCT_gs_stWalk;

static void SCT_fn_vReportScene(unsigned long long ullTime);

/* why objects had no previous matrix, for the report */
static unsigned long					SCT_gs_ulSky;
static unsigned long					SCT_gs_ulFirstSeen, SCT_gs_ulOther, SCT_gs_ulJump, SCT_gs_ulMorph;

const SCT_tdstScene *SCT_fn_p_stGetScene(void)
{
	return SCT_gs_p_stScene;
}

/* the report's file, NULL: no report */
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

/* the scene is made: the modern renderer draws it, or a report compares it */
static long SCT_fn_bSceneFeed(void)
{
	return GLM_fn_bIsOn() || SCT_fn_szSceneReport() != NULL;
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

static long SCT_fn_lSceneSlot(const HIE_tdstSuperObject *_hSprObj)
{
	size_t	ulValue = (size_t)_hSprObj;

	return (long)((((ulValue >> 4) ^ (ulValue >> 14)) * 40503u) & (size_t)(SCT_gs_lNbSlots - 1));
}

/* the previous scene's objects into the table; without room for it the scene has no previous one */
static void SCT_fn_vIndexPreviousScene(void)
{
	long	i, lSlot, lSize = SCT_gs_lNbSlots != 0 ? SCT_gs_lNbSlots : 1024;

	while (lSize < SCT_gs_p_stPrevious->lNbObjects * 2)
		lSize *= 2;
	if (lSize != SCT_gs_lNbSlots)
	{
		free(SCT_gs_d_lSlot);
		SCT_gs_d_lSlot = (long *)malloc((size_t)lSize * sizeof(long));
		SCT_gs_lNbSlots = SCT_gs_d_lSlot != NULL ? lSize : 0;
	}
	for (i = 0; i < SCT_gs_lNbSlots; i++)
		SCT_gs_d_lSlot[i] = -1;
	for (i = 0; i < SCT_gs_p_stPrevious->lNbObjects && SCT_gs_lNbSlots != 0; i++)
	{
		lSlot = SCT_fn_lSceneSlot(SCT_gs_p_stPrevious->d_stObject[i].hSprObj);
		while (SCT_gs_d_lSlot[lSlot] != -1)
			lSlot = (lSlot + 1) & (SCT_gs_lNbSlots - 1);
		SCT_gs_d_lSlot[lSlot] = i;
	}
}

static const SCT_tdstSceneObject *SCT_fn_p_stFindPrevious(const HIE_tdstSuperObject *_hSprObj)
{
	long	lSlot;

	if (SCT_gs_lNbSlots == 0)
		return NULL;
	for (lSlot = SCT_fn_lSceneSlot(_hSprObj); SCT_gs_d_lSlot[lSlot] != -1; lSlot = (lSlot + 1) & (SCT_gs_lNbSlots - 1))
	{
		if (SCT_gs_p_stPrevious->d_stObject[SCT_gs_d_lSlot[lSlot]].hSprObj == _hSprObj)
			return &SCT_gs_p_stPrevious->d_stObject[SCT_gs_d_lSlot[lSlot]];
	}
	return NULL;
}

/* POS_fn_bIsBlendJump for an object in the world: its axes may be scaled */
static long SCT_fn_bIsSceneJump(const GLI_tdstHwMatrix *_p_stPrevious, const GLI_tdstHwMatrix *_p_stMatrix)
{
	const MTH_tdxReal	*p_xA = _p_stPrevious->a16_xValue, *p_xB = _p_stMatrix->a16_xValue;
	MTH_tdxReal			xMove = 0.0f, xTrace = 0.0f;
	long				i, j;

	for (i = 0; i < 3; i++)
	{
		MTH_tdxReal	xDot = 0.0f, xSqrA = 0.0f, xSqrB = 0.0f;

		xMove += (p_xB[12 + i] - p_xA[12 + i]) * (p_xB[12 + i] - p_xA[12 + i]);
		for (j = 0; j < 3; j++)
		{
			xDot += p_xA[i * 4 + j] * p_xB[i * 4 + j];
			xSqrA += p_xA[i * 4 + j] * p_xA[i * 4 + j];
			xSqrB += p_xB[i * 4 + j] * p_xB[i * 4 + j];
		}
		if (xSqrA > 0.0f && xSqrB > 0.0f)
			xTrace += xDot / MTH_M_xSqrt(xSqrA * xSqrB);
		else
			xTrace += 1.0f;		/* flat: no direction to turn */
	}
	return xMove > HIE_C_xBlendMaxSqrMove || xTrace < HIE_C_xBlendActorMinTrace;
}

/*----------------------------------------------------------------------------------------*/
/* Lights, fog, start colours                                                             */
/*----------------------------------------------------------------------------------------*/

/* the light's index in the scene's list, -1: it lights nothing (fog) */
static long SCT_fn_lAddSceneLight(const GLI_tdstLight *_p_stLight, HIE_tdstSuperObject *_hOwner, unsigned long _ulFlags)
{
	SCT_tdstScene	*p_stScene = SCT_gs_p_stScene;
	long			i;

	if (_p_stLight == NULL || _p_stLight->lTypeOfLight < GLI_C_lParallelLight || _p_stLight->lTypeOfLight > GLI_C_lParallelLight_With_Limit)
		return -1;
	for (i = 0; i < p_stScene->lNbLights && p_stScene->d_stLight[i].p_stLight != _p_stLight; i++)
		;
	if (i == p_stScene->lNbLights)
	{
		if (!SCT_fn_bSceneRoom((void **)&p_stScene->d_stLight, &p_stScene->lMaxLights, p_stScene->lNbLights, sizeof(SCT_tdstSceneLight)))
			return -1;
		p_stScene->lNbLights++;
		p_stScene->d_stLight[i].p_stLight = _p_stLight;
		p_stScene->d_stLight[i].hOwner = NULL;
		p_stScene->d_stLight[i].ulFlags = 0;
	}
	if (_hOwner != NULL)
		p_stScene->d_stLight[i].hOwner = _hOwner;
	p_stScene->d_stLight[i].ulFlags |= _ulFlags;
	return i;
}

static void SCT_fn_vAddObjectLight(long _lLight)
{
	SCT_tdstScene	*p_stScene = SCT_gs_p_stScene;

	if (_lLight >= 0
	 && SCT_fn_bSceneRoom((void **)&p_stScene->d_lObjectLight, &p_stScene->lMaxObjectLights, p_stScene->lNbObjectLights, sizeof(long)))
		p_stScene->d_lObjectLight[p_stScene->lNbObjectLights++] = _lLight;
}

/* as SECT_fn_vSendDynamicLightsOfASector */
static void SCT_fn_vAddMovingLights(HIE_tdstSuperObject *_hSprObjSector)
{
	SECT_tdxHandleOfSectorObject		hSector = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);
	SECT_tdxHandleOfElementLstDNMLights	hElement, hLast = NULL;
	ACP_tdxIndex						i;

	LST2_M_DynamicForEachElementOf(&hSector->stListOfDNMLights, hElement, i)
	{
		if (hElement == hLast)
			break;
		SCT_fn_vAddObjectLight(SCT_fn_lAddSceneLight(hElement->hDNMLights, NULL, SCT_C_ulSceneLightMoving));
		hLast = hElement;
	}
}

/* the values GLI_vSetFog2 keeps, as they are drawn */
static void SCT_fn_vSetSceneFog(SCT_tdstSceneSector *_p_stSector, MTH_tdxReal _xBlendStart, MTH_tdxReal _xDepthStart, MTH_tdxReal _xBlendEnd,
                                MTH_tdxReal _xDepthEnd, MTH_tdxReal _xInfinite, const GEO_tdstColor *_p_stColor)
{
	tdstFogParams	*p_stFog = &_p_stSector->stFog;

	_p_stSector->bFog = TRUE;
	p_stFog->xDepthStart = _xDepthEnd < _xDepthStart ? _xDepthEnd : _xDepthStart;
	p_stFog->xDepthEnd = _xDepthEnd < _xDepthStart ? _xDepthStart : _xDepthEnd;
	p_stFog->xInfinite = _xInfinite < p_stFog->xDepthEnd ? _xDepthEnd : _xInfinite;
	p_stFog->xBlendStart = _xBlendStart < 0.0f ? 0.0f : _xBlendStart > 255.0f ? 255.0f : _xBlendStart;
	p_stFog->xBlendEnd = _xBlendEnd < 0.0f ? 0.0f : _xBlendEnd > 255.0f ? 255.0f : _xBlendEnd;
	p_stFog->stColor = *_p_stColor;
	/* the driver keeps its colour between 0 and 1 (GLI_UpdateFogParameters): Nave_15 has -1 */
	p_stFog->stColor.xR = MTH_M_xMin(MTH_M_xMax(p_stFog->stColor.xR, 0.0f), 1.0f);
	p_stFog->stColor.xG = MTH_M_xMin(MTH_M_xMax(p_stFog->stColor.xG, 0.0f), 1.0f);
	p_stFog->stColor.xB = MTH_M_xMin(MTH_M_xMax(p_stFog->stColor.xB, 0.0f), 1.0f);
}

/* A sector into the scene: its static lights, its fog (SECT_fn_vSendFogToViewport) and the lights of
   its actors (SCT_fn_vSendSectorToViewportDynamic) */
static void SCT_fn_vAddSceneSector(HIE_tdstSuperObject *_hSprObjSector, long _lDrawMask)
{
	SCT_tdstScene							*p_stScene = SCT_gs_p_stScene;
	SECT_tdxHandleOfSectorObject			hSector = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);
	SECT_tdxHandleOfElementLstStaticLights	hElement;
	SCT_tdstSceneSector						stSector;
	ACP_tdxIndex							i;
	long									lLight;

	memset(&stSector, 0, sizeof(stSector));
	stSector.hSprObj = _hSprObjSector;
	stSector.xFar = fn_xGetSectorZFar(_hSprObjSector);
	if (GLI_cGlobalFogIsOn)
		SCT_fn_vSetSceneFog(&stSector, GLI_xFogBlendNear, GLI_xFogNear, GLI_xFogBlendFar, GLI_xFogFar, GLI_xFogInfinite, &GLI_stFogColor);
	SCT_gs_stWalk.lFirstActors = p_stScene->lNbObjectLights;
	LST2_M_StaticForEachElementOf(&hSector->stListOfStaticLights, hElement, i)
	{
		struct GLI_tdstLight_	*p_stLight = hElement->hStaticLights;
		long					bActors = (GLI_ucGetObjectLighted(p_stLight) & GLI_C_LightPerso) != 0;

		if (p_stLight->lTypeOfLight == GLI_C_lFogLight && !stSector.bFog)
			SCT_fn_vSetSceneFog(&stSector, GLI_fn_xFogGetBlendNear(p_stLight), GLI_fn_xFogGetNear(p_stLight), GLI_fn_xFogGetBlendFar(p_stLight),
			                    GLI_fn_xFogGetFar(p_stLight), GLI_fn_xFogGetInfinite(p_stLight), &p_stLight->stColor);
		lLight = SCT_fn_lAddSceneLight(p_stLight, NULL, SCT_C_ulSceneLightStatic | (bActors ? SCT_C_ulSceneLightActors : 0));
		if (bActors && (_lDrawMask & GLI_C_lIsUseStaticLights) && (HIE_fn_lGetSuperObjectDrawMask(_hSprObjSector) & GLI_C_lIsUseStaticLights))
			SCT_fn_vAddObjectLight(lLight);
	}
	SCT_gs_stWalk.lNbActors = p_stScene->lNbObjectLights - SCT_gs_stWalk.lFirstActors;
	stSector.lFirstMapLight = p_stScene->lNbObjectLights;
	LST2_M_StaticForEachElementOf(&hSector->stListOfStaticLights, hElement, i)
	{
		if (GLI_ucGetObjectLighted(hElement->hStaticLights) & GLI_C_LightMap)
			SCT_fn_vAddObjectLight(SCT_fn_lAddSceneLight(hElement->hStaticLights, NULL, SCT_C_ulSceneLightStatic));
	}
	stSector.lNbMapLights = p_stScene->lNbObjectLights - stSector.lFirstMapLight;
	SCT_gs_stWalk.lSector = p_stScene->lNbSectors;
	if (SCT_fn_bSceneRoom((void **)&p_stScene->d_stSector, &p_stScene->lMaxSectors, p_stScene->lNbSectors, sizeof(SCT_tdstSceneSector)))
		p_stScene->d_stSector[p_stScene->lNbSectors++] = stSector;
}

static void SCT_fn_vAddWalkLight(long _lLight)
{
	GLI_tdstLight	*p_stLight = (GLI_tdstLight *)SCT_gs_p_stScene->d_stLight[_lLight].p_stLight;

	if (p_stLight->b_lOnOff
	 && (SCT_gs_stWalk.hSphere == NULL || GLI_bDoesLightAffectBV(p_stLight, &SCT_gs_stWalk.stCenter, SCT_gs_stWalk.xRadius)))
		SCT_fn_vAddObjectLight(_lLight);
}

/* the lights of the objects walked from here on, in the order the original sums them */
static void SCT_fn_vSetWalkLights(void)
{
	SCT_tdstScene	*p_stScene = SCT_gs_p_stScene;
	long			i;

	SCT_gs_stWalk.lFirstLight = p_stScene->lNbObjectLights;
	for (i = 0; i < SCT_gs_stWalk.lNbMoving && !SCT_gs_stWalk.bOff; i++)
		SCT_fn_vAddWalkLight(p_stScene->d_lObjectLight[i]);
	for (i = 0; i < SCT_gs_stWalk.lNbActors && SCT_gs_stWalk.bActor && !SCT_gs_stWalk.bOff; i++)
		SCT_fn_vAddWalkLight(p_stScene->d_lObjectLight[SCT_gs_stWalk.lFirstActors + i]);
	if (SCT_gs_stWalk.lOwn >= 0 && !SCT_gs_stWalk.bOwnOff)
		SCT_fn_vAddWalkLight(SCT_gs_stWalk.lOwn);
	SCT_gs_stWalk.lNbLights = p_stScene->lNbObjectLights - SCT_gs_stWalk.lFirstLight;
}

/* scenery: the moving lights only */
static void SCT_fn_vWalkScenery(void)
{
	SCT_gs_stWalk.bActor = FALSE;
	SCT_gs_stWalk.lOwn = -1;
	SCT_gs_stWalk.bOff = SCT_gs_stWalk.bOwnOff = FALSE;
	SCT_gs_stWalk.hSphere = NULL;
	SCT_gs_stWalk.ucNbRLI = 0;
	SCT_fn_vSetWalkLights();
}

/* an actor, as HIE_fn_vSendCharacterToViewport: with start colours of its own no light, else none but
   its own when it excludes them; and only those that reach its sphere */
static void SCT_fn_vWalkActorLights(HIE_tdstSuperObject *_hSprObj, const POS_tdstCompletePosition *_p_stMatrix)
{
	SCT_gs_stWalk.ucIndex1 = SCT_gs_stWalk.ucIndex2 = 0;
	SCT_gs_stWalk.xPercent = 0.0f;
	SCT_gs_stWalk.ucNbRLI = fn_ucGetNumberOfRLIFromCharacter(_hSprObj, &SCT_gs_stWalk.ucIndex1, &SCT_gs_stWalk.ucIndex2, &SCT_gs_stWalk.xPercent);
	SCT_gs_stWalk.bActor = TRUE;
	SCT_gs_stWalk.lOwn = -1;
	SCT_gs_stWalk.bOwnOff = FALSE;
	SCT_gs_stWalk.bOff = SCT_gs_stWalk.ucNbRLI > 0 || HIE_fn_bGetSuperObjectExcluLight(_hSprObj);
	if (SCT_gs_stWalk.ucNbRLI == 0)
		SCT_gs_stWalk.lOwn = SCT_fn_lAddSceneLight(HIE_fn_hGetSuperObjectLight(_hSprObj), _hSprObj, SCT_C_ulSceneLightOwn);
	SCT_gs_stWalk.hSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_hSprObj);
	if (SCT_gs_stWalk.hSphere != NULL)
	{
		SCT_gs_stWalk.xRadius = POS_fn_xGetMaxScale((POS_tdstCompletePosition *)_p_stMatrix) * GEO_fn_xGetRadiusOfBoundingSphere(SCT_gs_stWalk.hSphere);
		POS_fn_vMulMatrixVertex(&SCT_gs_stWalk.stCenter, (POS_tdstCompletePosition *)_p_stMatrix, GEO_fn_pGetCenterPointOfBoundingSphere(SCT_gs_stWalk.hSphere));
	}
	SCT_fn_vSetWalkLights();
}

/* The list an object's points start from, as fn_vSendOneModuleToViewPort and
   GLI_lSendVisualSetToViewportWithRLI2 choose it */
static void SCT_fn_vSetSceneStartColors(SCT_tdstSceneObject *_p_stObject, long _lDrawMask)
{
	unsigned long				ulType = HIE_fn_ulGetSuperObjectType(_p_stObject->hSprObj);
	ACP_tdxHandleToRadiosity	hRLI = NULL, hEnd = NULL;
	GEO_tdstVisualSet			*hVS;
	ACP_tdxIndex				xLOD;

	_p_stObject->d_stStartColor = _p_stObject->d_stEndColor = NULL;
	_p_stObject->xColorRatio = 0.0f;
	_p_stObject->lNbStartColors = 0;
	if (!(_lDrawMask & GLI_C_lIsUseRLI))
		return;
	if (ulType == HIE_C_ulPO)
	{
		unsigned char	ucIndex1 = (unsigned char)(SCT_gs_stWalk.ucIndex1 - 1), ucIndex2 = (unsigned char)(SCT_gs_stWalk.ucIndex2 - 1);

		hVS = PO_fn_hGetVisualSet((PO_tdxHandleToPhysicalObject)_p_stObject->hLinkedObject);
		if (SCT_gs_stWalk.ucNbRLI == 0 && hVS->xNbLodDefinitions == 1)
			hRLI = GLI_hGetRLI(hVS, 0);
		else if (SCT_gs_stWalk.ucNbRLI == 1)
			hRLI = GLI_hGetRLI(hVS, ucIndex1);
		else if (SCT_gs_stWalk.ucNbRLI == 2)
		{
			hEnd = GLI_hGetRLI(hVS, ucIndex2);
			hRLI = hEnd != NULL ? GLI_hGetRLI(hVS, ucIndex1) : NULL;
		}
	}
	else if (ulType == HIE_C_ulIPO || ulType == HIE_C_ulIPO_Mirror)
	{
		hVS = PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(_p_stObject->hLinkedObject));
		hRLI = IPO_fn_hGetRadiosity(_p_stObject->hLinkedObject);
	}
	else
		return;
	if (hRLI == NULL)
		return;
	for (xLOD = 0; xLOD < hVS->xNbLodDefinitions && hVS->d_p_stLodDefinitions[xLOD] != _p_stObject->p_stGeo; xLOD++)
		;
	if (xLOD >= ISI_fn_xGetNbLOD(hRLI) || (hEnd != NULL && xLOD != 0))	/* only the first level is blended */
		return;
	_p_stObject->d_stStartColor = ISI_fn_dGetVertexRLILOD(hRLI, xLOD);
	_p_stObject->lNbStartColors = ISI_fn_xGetNbVertexRLILOD(hRLI, xLOD);
	if (hEnd != NULL)
	{
		_p_stObject->d_stEndColor = ISI_fn_dGetVertexRLILOD(hEnd, xLOD);
		_p_stObject->xColorRatio = SCT_gs_stWalk.xPercent;
	}
}

long SCT_fn_bGetSceneStartColors(const SCT_tdstSceneObject *_p_stObject, ISI_tdstColor *_d_stColor)
{
	static ISI_tdstColor	s_a_stBlended[SCT_C_lSceneMaxPoints];
	const ISI_tdstColor		*d_stFrom = _p_stObject->d_stStartColor, *d_stTo = _p_stObject->d_stEndColor;
	MTH_tdxReal				xTo = _p_stObject->xColorRatio, xFrom = 1.0f - xTo;
	long					i, lNb = _p_stObject->lNbStartColors;

	if (d_stFrom == NULL)
		return 0;
	if (d_stTo != NULL)
	{
		lNb = lNb < SCT_C_lSceneMaxPoints ? lNb : SCT_C_lSceneMaxPoints;
		for (i = 0; i < lNb; i++)
		{
			s_a_stBlended[i].xRed = (ISI_tdxColorComp)(d_stFrom[i].xRed * xFrom + d_stTo[i].xRed * xTo);
			s_a_stBlended[i].xGreen = (ISI_tdxColorComp)(d_stFrom[i].xGreen * xFrom + d_stTo[i].xGreen * xTo);
			s_a_stBlended[i].xBlue = (ISI_tdxColorComp)(d_stFrom[i].xBlue * xFrom + d_stTo[i].xBlue * xTo);
			s_a_stBlended[i].xAlpha = (ISI_tdxColorComp)(d_stFrom[i].xAlpha * xFrom + d_stTo[i].xAlpha * xTo);
		}
		d_stFrom = s_a_stBlended;
	}
	GLI_fn_vCompleteRLI(_d_stColor, d_stFrom, lNb, _p_stObject->p_stGeo);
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

static SCT_tdstSceneSprite *SCT_fn_p_stNewSceneSprite(void)
{
	SCT_tdstScene	*p_stScene = SCT_gs_p_stScene;

	if (!SCT_fn_bSceneRoom((void **)&p_stScene->d_stSprite, &p_stScene->lMaxSprites, p_stScene->lNbSprites, sizeof(SCT_tdstSceneSprite)))
		return NULL;
	return &p_stScene->d_stSprite[p_stScene->lNbSprites++];
}

static void SCT_fn_vSetFacingAxes(SCT_tdstSceneSprite *_p_stSprite, MTH_tdxReal _xScaleX, MTH_tdxReal _xScaleY)
{
	_p_stSprite->ulFlags |= SCT_C_ulSceneFacing;
	MTH3D_M_vMulScalarVector(&_p_stSprite->stAxisX, _xScaleX, &SCT_gs_a2_stCameraAxis[0]);
	MTH3D_M_vMulScalarVector(&_p_stSprite->stAxisY, _xScaleY, &SCT_gs_a2_stCameraAxis[1]);
}

/* The sprites of an element of the object added last, as GLI_vDrawIndexedSprite draws them. Left out:
   lens flares and sprites of a size on the screen; no level of the game was seen with one */
static void SCT_fn_vAddSceneSprites(const GEO_tdstElementSprite *_p_stElement, const POS_tdstCompletePosition *_p_stMatrix, long _lDrawMask, MTH_tdxReal _xAlpha)
{
	SCT_tdstScene				*p_stScene = SCT_gs_p_stScene;
	GEO_tdstGeometricObject		*p_stGeo = p_stScene->d_stObject[p_stScene->lNbObjects - 1].p_stGeo;
	ACP_tdxBool					bWave = (p_stScene->d_stObject[p_stScene->lNbObjects - 1].ulFlags & SCT_C_ulSceneWave) != 0;
	POS_tdstCompletePosition	stWorld, stInCamera, stCameraInWorld;
	MTH3D_tdstVector			stCenter;
	long						i;

	if (bWave)
		POS_fn_vInvertIsoMatrix(&stCameraInWorld, (POS_tdstCompletePosition *)SCT_gs_p_stSceneCamera);
	POS_fn_vCopyMatrix(&stWorld, (POS_tdstCompletePosition *)_p_stMatrix);
	if (GEO_bIsLookAt(p_stGeo))
		GEO_vTurnLookAt(p_stGeo, SCT_gs_p_stSceneVpt, &stWorld);
	POS_fn_vMulMatrixMatrix(&stInCamera, (POS_tdstCompletePosition *)SCT_gs_p_stSceneCamera, &stWorld);
	for (i = 0; i < _p_stElement->xNbSprites; i++)
	{
		const GEO_tdstIndexedSprite	*p_stIndexed = &_p_stElement->d_stListOfSprites[i];
		GEO_tdstSprite				*p_stGeoSprite = (GEO_tdstSprite *)p_stIndexed->hSprite;
		SCT_tdstSceneSprite			*p_stSprite;
		MTH_tdxReal					xScaleX = 1.0f, xScaleY = 1.0f;

		if (p_stGeoSprite == NULL || (*p_stGeoSprite->d_xSpriteDrawMode & (GEO_C_lSpriteDrawDisable | GEO_C_lSpriteDrawModeLensFlare))
		 || !(*p_stGeoSprite->d_xSpriteDrawMode & GEO_C_lSpriteDrawMode2DScaled) || (p_stSprite = SCT_fn_p_stNewSceneSprite()) == NULL)
			continue;
		p_stSprite->p_vId = p_stIndexed;
		p_stSprite->lObject = p_stScene->lNbObjects - 1;
		p_stSprite->ulFlags = 0;
		if (bWave)
		{
			POS_fn_vMulMatrixVertex(&stCenter, &stInCamera, &p_stGeo->d_stListOfPoints[p_stIndexed->xCenterPoint]);
			GLI_vSinusEffetOn3DVertex(&stCenter.xX);
			POS_fn_vMulMatrixVertex(&p_stSprite->stCenter, &stCameraInWorld, &stCenter);
		}
		else
			POS_fn_vMulMatrixVertex(&p_stSprite->stCenter, &stWorld, &p_stGeo->d_stListOfPoints[p_stIndexed->xCenterPoint]);
		if (!POS_fn_ulIsNotScaledMatrix(&stInCamera))
		{
			xScaleX = POS_fn_xGetXScale(&stInCamera);
			xScaleY = POS_fn_xGetYScale(&stInCamera);
		}
		SCT_fn_vSetFacingAxes(p_stSprite, p_stGeoSprite->d_xSizeOfSprite->xX * xScaleX, p_stGeoSprite->d_xSizeOfSprite->xY * xScaleY);
		GLI_fn_vGetSceneMaterial(&p_stSprite->stMaterial, GMT_fn_hGetVisualMaterial(*p_stGeoSprite->d_hMaterial), _lDrawMask & ~GLI_C_lIsTestingBackface, _xAlpha);
	}
}

static void SCT_fn_vAddSceneObject(HIE_tdstSuperObject *_hSprObj, HIE_tdstSuperObject *_hOwner, const POS_tdstCompletePosition *_p_stMatrix, unsigned long _ulFlags,
                                  long _lDrawMask)
{
	SCT_tdstScene			*p_stScene = SCT_gs_p_stScene;
	SCT_tdstSceneObject		*p_stObject;
	const SCT_tdstSceneObject	*p_stPrevious;
	GEO_tdstGeometricObject	*p_stGeo = SCT_fn_p_stSceneGeometry(_hSprObj, _p_stMatrix);
	MTH_tdxReal				xAlpha;
	short					wIndex;

	if (p_stGeo == NULL || (short)p_stGeo->xNbPoints > SCT_C_lSceneMaxPoints
	 || !SCT_fn_bSceneRoom((void **)&p_stScene->d_stObject, &p_stScene->lMaxObjects, p_stScene->lNbObjects, sizeof(SCT_tdstSceneObject)))
		return;
	p_stObject = &p_stScene->d_stObject[p_stScene->lNbObjects++];
	p_stObject->hSprObj = _hSprObj;
	p_stObject->hOwner = _hOwner;
	p_stObject->hLinkedObject = HIE_fn_hGetSuperObjectObject(_hSprObj);
	p_stObject->p_stGeo = p_stGeo;
	p_stObject->ulFlags = _ulFlags;
	if (GEO_bIsLookAt(p_stGeo))
		p_stObject->ulFlags |= SCT_C_ulSceneLookAt;
	if (HIE_fn_ulGetSuperObjectType(_hSprObj) == HIE_C_ulIPO_Mirror)
		p_stObject->ulFlags |= SCT_C_ulSceneMirror;
	/* as GLI_xSendObjectToViewportWithLights */
	if ((g_cSinusEffectState == 1 && !(_lDrawMask & GLI_C_lHasNotSinusEffect))
	 || (g_cSinusEffectState == 2 && (_lDrawMask & GLI_C_lHasNotSinusEffect)) || g_cSinusEffectState == 3)
		p_stObject->ulFlags |= SCT_C_ulSceneWave;
	if (!(_lDrawMask & GLI_C_lIsNotSinusEffectOnRLI) || g_cSinusEffectState == 3)
		p_stObject->ulFlags |= SCT_C_ulSceneWaveColors;
	GLI_fn_vHwMatrixOfPosition(&p_stObject->stMatrix, (POS_tdstCompletePosition *)_p_stMatrix);
	p_stPrevious = SCT_fn_p_stFindPrevious(_hSprObj);
	if (p_stPrevious == NULL)
		SCT_gs_ulFirstSeen++;
	else if (p_stPrevious->hOwner != _hOwner || p_stPrevious->hLinkedObject != p_stObject->hLinkedObject)
	{
		SCT_gs_ulOther++;
		p_stPrevious = NULL;
	}
	else if (SCT_fn_bIsSceneJump(&p_stPrevious->stMatrix, &p_stObject->stMatrix))
	{
		SCT_gs_ulJump++;
		p_stPrevious = NULL;
	}
	p_stObject->stPreviousMatrix = p_stPrevious != NULL ? p_stPrevious->stMatrix : p_stObject->stMatrix;
	if (p_stPrevious == NULL)
		p_stObject->ulFlags |= SCT_C_ulSceneNoPrevious;
	else if (p_stPrevious->p_stGeo != p_stGeo)
		p_stPrevious = NULL;	/* another level of detail: it moves on, but its elements are others */
	p_stObject->lSector = SCT_gs_stWalk.lSector;
	p_stObject->lFirstLight = SCT_gs_stWalk.lFirstLight;
	p_stObject->lNbLights = SCT_gs_stWalk.lNbLights;
	SCT_fn_vSetSceneStartColors(p_stObject, _lDrawMask);
	/* as fn_vSendOneModuleToViewPort and GLI_xSendObjectToViewportWithLights */
	xAlpha = SCT_gs_xSceneFade * HIE_fn_fGetSuperObjectTransparenceLevel(_hSprObj);
	_lDrawMask |= GLI_C_lNotHideWhatIsUnderWater;
	p_stObject->lFirstElement = p_stScene->lNbElements;
	for (wIndex = 0; wIndex < p_stGeo->xNbElements; wIndex++)
	{
		SCT_tdstSceneElement	*p_stElement;

		if (!SCT_fn_bSceneRoom((void **)&p_stScene->d_stElement, &p_stScene->lMaxElements, p_stScene->lNbElements, sizeof(SCT_tdstSceneElement)))
			break;
		p_stElement = &p_stScene->d_stElement[p_stScene->lNbElements++];
		p_stElement->wIndex = wIndex;
		memset(&p_stElement->stMaterial, 0, sizeof(p_stElement->stMaterial));
		if (p_stGeo->d_xListOfElementsTypes[wIndex] == GEO_C_xElementIndexedTriangles)
		{
			ACP_tdxHandleOfMaterial	hMaterial;

			GEO_vGetMaterialOfIndexedTriangles(p_stGeo, wIndex, &hMaterial);
			GLI_fn_vGetSceneMaterial(&p_stElement->stMaterial, hMaterial, _lDrawMask, xAlpha);
		}
		else if (p_stGeo->d_xListOfElementsTypes[wIndex] == GEO_C_xElementSprites)
			SCT_fn_vAddSceneSprites((GEO_tdstElementSprite *)p_stGeo->d_stListOfElements[wIndex], _p_stMatrix, _lDrawMask, xAlpha);
		p_stElement->hHwElement = GLI_fn_hHwElementOfObject(p_stGeo, wIndex, TRUE, &p_stElement->hHwEnd, &p_stElement->xRatio);
		p_stElement->hPreviousElement = p_stElement->hHwElement;
		p_stElement->hPreviousEnd = p_stElement->hHwEnd;
		p_stElement->xPreviousRatio = p_stElement->xRatio;
		if (p_stPrevious != NULL && wIndex < p_stPrevious->lNbElements)
		{
			const SCT_tdstSceneElement	*p_stLast = &SCT_gs_p_stPrevious->d_stElement[p_stPrevious->lFirstElement + wIndex];

			/* the elements of a morph have the same vertices, so one in common makes all of them fit: another
			   morph's copy may have got the memory of a freed one */
			if (p_stElement->hHwElement != NULL
			 && (p_stLast->hHwElement == p_stElement->hHwElement || p_stLast->hHwElement == p_stElement->hHwEnd
			  || p_stLast->hHwEnd == p_stElement->hHwElement || (p_stLast->hHwEnd != NULL && p_stLast->hHwEnd == p_stElement->hHwEnd)))
			{
				p_stElement->hPreviousElement = p_stLast->hHwElement;
				p_stElement->hPreviousEnd = p_stLast->hHwEnd;
				p_stElement->xPreviousRatio = p_stLast->xRatio;
				SCT_gs_ulMorph += p_stLast->xRatio != p_stElement->xRatio || p_stLast->hHwElement != p_stElement->hHwElement
				               || p_stLast->hHwEnd != p_stElement->hHwEnd;
			}
		}
	}
	p_stObject->lNbElements = p_stScene->lNbElements - p_stObject->lFirstElement;
}

/* A superobject and its children, as HIE_fn_vSendStaticWorldToViewport and
   HIE_fn_vSendCharacterModulesToViewPort (_hOwner: the actor) */
static void SCT_fn_vWalkSceneObjects(HIE_tdstSuperObject *_hSprObj, HIE_tdstSuperObject *_hOwner, const POS_tdstCompletePosition *_p_stFather, long _lDrawMask)
{
	POS_tdstCompletePosition	stMatrix, stBuffer;
	HIE_tdstSuperObject			*hChild;
	ACP_tdxIndex				i;

	if (_hSprObj->hLocalMatrix == NULL || (_hOwner != NULL && HIE_fn_SO_bIsSuperimposed(_hSprObj)))
		return;
	POS_fn_vMulMatrixMatrix(&stMatrix, (POS_tdstCompletePosition *)_p_stFather, HIE_fn_p_stGetDrawnLocalMatrix(_hSprObj, &stBuffer));
	if (_hOwner != NULL && HIE_fn_bGetSuperObjectExcluLight(_hSprObj))
	{
		SCT_gs_stWalk.bOff = SCT_gs_stWalk.bOwnOff = TRUE;
		SCT_fn_vSetWalkLights();
	}
	_lDrawMask &= HIE_fn_lGetSuperObjectDrawMask(_hSprObj);
	if (HIE_M_MustBeDisplayed(_lDrawMask) && !HIE_fn_SO_bIsHidden(_hSprObj))
		SCT_fn_vAddSceneObject(_hSprObj, _hOwner, &stMatrix, _hOwner != NULL ? SCT_C_ulSceneCharacter : 0, _lDrawMask);

	HIE_M_ForEachChildOf(_hSprObj, hChild, i)
	{
		if (_hOwner == NULL || HIE_fn_ulGetSuperObjectType(hChild) != HIE_C_ulActor)
			SCT_fn_vWalkSceneObjects(hChild, _hOwner, &stMatrix, _lDrawMask);
	}
	if (_hOwner != NULL && HIE_fn_bGetSuperObjectExcluLight(_hSprObj))
	{
		/* the original gives all lights back, also those the actor had none of */
		SCT_gs_stWalk.bOff = SCT_gs_stWalk.bOwnOff = FALSE;
		SCT_fn_vSetWalkLights();
	}
}

/* How far an actor with a transparency zone has faded, as HIE_fn_vSendCharacterToViewport sets the
   far plane and GEO_lMainCullingSphere the level: 0 past the far plane, 1 before the zone */
static MTH_tdxReal SCT_fn_xSceneFade(HIE_tdstSuperObject *_hSprObj, HIE_tdstSuperObject *_hSprObjSector, const POS_tdstCompletePosition *_p_stMatrix)
{
	GEO_tdxHandleToBoundingSphere	hSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_hSprObj);
	POS_tdstCompletePosition		stInCamera;
	MTH3D_tdstVector				stCenter;
	MTH_tdxReal						xFar, xZone = 0.0f, xMax, xMin, xRadius, xNearest;

	if (hSphere == NULL)
		return 1.0f;
	xFar = fn_xGetSectorZFar(_hSprObjSector);
	xMax = MTH_M_xLongToReal(fn_ucStandardGameGetTransparencyZoneMaxSO(_hSprObj));
	xMin = MTH_M_xLongToReal(fn_ucStandardGameGetTransparencyZoneMinSO(_hSprObj));
	if (MTH_M_bIsNull(xFar))
	{
		xFar = xMax;
		xZone = xMax - xMin;
	}
	else if (xMin < xFar)
	{
		xFar = MTH_M_xMin(xFar, xMax);
		xZone = xFar - xMin;
	}
	if (!MTH_M_bDifferentZero(xFar))
		return 1.0f;
	POS_fn_vMulMatrixMatrix(&stInCamera, (POS_tdstCompletePosition *)SCT_gs_p_stSceneCamera, (POS_tdstCompletePosition *)_p_stMatrix);
	POS_fn_vMulMatrixVertex(&stCenter, &stInCamera, GEO_fn_pGetCenterPointOfBoundingSphere(hSphere));
	xRadius = GEO_fn_xGetRadiusOfBoundingSphere(hSphere) * POS_fn_xGetMaxScale(&stInCamera);
	xNearest = stCenter.xZ - xRadius;
	if (xNearest > xFar)
		return 0.0f;
	if (xZone != 0.0f && xNearest > xFar - xZone)
		return 1.0f - (xNearest - xFar + xZone) * MTH_M_xInv(xZone);
	return 1.0f;
}

/* An actor, as HIE_fn_vSendCharacterToViewport: its matrix goes through the platform it stands on */
static void SCT_fn_vWalkSceneCharacter(HIE_tdstSuperObject *_hSprObj, HIE_tdstSuperObject *_hSprObjSector, long _lDrawMask)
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

	if (fn_ulStandardGameGetCustomBitsSO(_hSprObj) & GAM_C_CustBitUsesTransparencyZone)
	{
		SCT_gs_xSceneFade = SCT_fn_xSceneFade(_hSprObj, _hSprObjSector, &stMatrix);
		_lDrawMask &= ~GLI_C_lIsNotGrided;	/* else its transparency would not show */
	}
	SCT_fn_vWalkActorLights(_hSprObj, &stMatrix);
	HIE_M_ForEachChildOf(_hSprObj, hChild, i)
	{
		if (HIE_fn_ulGetSuperObjectType(hChild) != HIE_C_ulActor)
			SCT_fn_vWalkSceneObjects(hChild, _hSprObj, &stMatrix, _lDrawMask);
	}
	SCT_gs_xSceneFade = 1.0f;
}

/* A sector: its scenery, then its actors. In the in-game menu the original sends no scenery and
   only the actors that are not frozen */
static void SCT_fn_vWalkSceneSector(HIE_tdstSuperObject *_hSprObjSector, long _lDrawMask)
{
	SECT_tdxHandleOfElementLstCharacter	hCharacter;
	POS_tdstCompletePosition			stIdentity;
	ACP_tdxIndex						i;

	SCT_fn_vAddSceneSector(_hSprObjSector, _lDrawMask);
	if (!g_bInGameMenu && HIE_fn_hGetSuperObjectBoundingVolume(_hSprObjSector) != NULL)
	{
		SCT_fn_vWalkScenery();
		POS_fn_vSetIdentityMatrix(&stIdentity);
		SCT_fn_vWalkSceneObjects(_hSprObjSector, NULL, &stIdentity, _lDrawMask);
	}
	SECT_M_ForEachCharListInSector(_hSprObjSector, hCharacter, i)
	{
		HIE_tdstSuperObject	*hCharacterSO = SECT_GetCharacterInList(hCharacter);
		long				lMask = HIE_fn_lGetSuperObjectDrawMask(hCharacterSO);

		if ((lMask & GLI_C_lDrawNothing)
		 && (!g_bInGameMenu || (fn_ulStandardGameGetCustomBitsSO(hCharacterSO) & GAM_C_CustBitUnfreezable)))
			SCT_fn_vWalkSceneCharacter(hCharacterSO, _hSprObjSector, lMask & _lDrawMask);
	}
}

void SCT_fn_vForgetScene(void)
{
	SCT_gs_bForget = TRUE;
}

/* the scene's camera and the previous one; a cut as HIE_fn_bBeginBlend finds it */
static void SCT_fn_vSetSceneCamera(POS_tdstCompletePosition *_p_stCamera)
{
	POS_tdstCompletePosition	stWorld, stPreviousWorld;
	MTH3D_tdstVector			stForward;

	POS_fn_vCopyMatrix(&SCT_gs_p_stScene->stCamera, _p_stCamera);
	SCT_gs_p_stScene->bCameraCut = SCT_gs_bForget;
	if (!SCT_gs_bForget)
	{
		POS_fn_vInvertIsoMatrix(&stWorld, &SCT_gs_p_stScene->stCamera);
		POS_fn_vInvertIsoMatrix(&stPreviousWorld, &SCT_gs_p_stPrevious->stCamera);
		SCT_gs_p_stScene->bCameraCut = POS_fn_bIsBlendJump(&stPreviousWorld, &stWorld, HIE_C_xBlendMaxSqrMove, HIE_C_xBlendCameraMinTrace);
	}
	POS_fn_vCopyMatrix(&SCT_gs_p_stScene->stPreviousCamera,
	                   SCT_gs_p_stScene->bCameraCut ? &SCT_gs_p_stScene->stCamera : &SCT_gs_p_stPrevious->stCamera);
	SCT_gs_p_stSceneCamera = &SCT_gs_p_stScene->stCamera;
	POS_fn_vInvertIsoMatrix(&stWorld, &SCT_gs_p_stScene->stCamera);
	POS_fn_vGetRotationMatrix(&stWorld, &SCT_gs_a2_stCameraAxis[0], &SCT_gs_a2_stCameraAxis[1], &stForward);
}

void SCT_fn_vBuildScene(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdstSuperObject *_hSprObjSector, long _lDrawMask)
{
	SECT_tdxHandleOfElementLstGraphicInteraction	hGraphicList;
	ACP_tdxIndex									i;
	SCT_tdstScene									*p_stScene;
	Uint64											ullStart;

	if (!SCT_fn_bSceneFeed())
	{
		SCT_gs_bForget = TRUE;		/* switched on again: what was drawn before is long gone */
		return;
	}
	ullStart = SDL_GetTicksNS();
	p_stScene = SCT_gs_p_stPrevious;
	SCT_gs_p_stPrevious = SCT_gs_p_stScene;
	SCT_gs_p_stScene = p_stScene;
	if (SCT_gs_bForget)
		SCT_gs_p_stPrevious->lNbObjects = SCT_gs_p_stPrevious->lNbElements = 0;
	p_stScene->lNbObjects = 0;
	p_stScene->lNbElements = 0;
	p_stScene->lNbSectors = 0;
	p_stScene->lNbLights = 0;
	p_stScene->lNbObjectLights = 0;
	p_stScene->lNbSprites = 0;
	p_stScene->stSky.bSky = FALSE;
	p_stScene->hMainActor = g_stEngineStructure.g_hMainActor;
	p_stScene->ulTime = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
	SCT_gs_p_stSceneVpt = _p_stVpt;
	SCT_fn_vIndexPreviousScene();
	SCT_fn_vSetSceneCamera(&((GLI_tdstSpecificAttributesFor3D *)_p_stVpt->p_vSpecificToXD)->p_stCam->stMatrix);
	/* as SECT_fn_vSendDynamicLightsFromWhereIAmToViewport: also of the sectors only a look mode shows */
	SCT_fn_vAddMovingLights(_hSprObjSector);
	SECT_M_ForEachGraphicNodeInGraphicInteractionList(_hSprObjSector, hGraphicList, i)
		SCT_fn_vAddMovingLights(SECT_GetSectorInGraphicList(hGraphicList));
	SCT_gs_stWalk.lNbMoving = p_stScene->lNbObjectLights;
	SCT_fn_vWalkSceneSector(_hSprObjSector, _lDrawMask);
	SECT_M_ForEachGraphicNodeInGraphicInteractionList(_hSprObjSector, hGraphicList, i)
	{
		if (g_bInGameMenu || g_stEngineStructure.cCameraMode == C_CamModeLook
		 || SCT_fn_wGetModeInGraphicList(hGraphicList) != C_SECT_ModeLookOnly)
			SCT_fn_vWalkSceneSector(SECT_GetSectorInGraphicList(hGraphicList), _lDrawMask);
	}
	if (SCT_fn_szSceneReport() != NULL)
		SCT_fn_vReportScene(SDL_GetTicksNS() - ullStart);
	SCT_gs_bForget = FALSE;
}

/* what the draw has selected, with its own animation time */
static void SCT_fn_vGetSelectedMaterial(GLI_tdstSceneMaterial *_p_stMaterial, const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals)
{
	GLI_fn_vGetSceneMaterial(_p_stMaterial, _p_stGlobals->hCurrentMaterial, _p_stGlobals->lHierachDrawMask, GLI_vGetGlobalAlpha());
	GLI_fn_vSetSceneSelectedTexture(_p_stMaterial, _p_stGlobals->p_stCurrentTexture);
}

void SCT_fn_vAddSceneParticle(const MTH3D_tdstVector *_p_stCenter, const MTH3D_tdstVector *_p_stAxisX, const MTH3D_tdstVector *_p_stAxisY,
                              MTH_tdxReal _xScaleX, MTH_tdxReal _xScaleY, const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals)
{
	SCT_tdstSceneSprite	*p_stSprite;

	if (!SCT_fn_bSceneFeed() || (p_stSprite = SCT_fn_p_stNewSceneSprite()) == NULL)
		return;
	p_stSprite->p_vId = NULL;
	p_stSprite->lObject = -1;
	p_stSprite->ulFlags = SCT_C_ulSceneParticle;
	p_stSprite->stCenter = *_p_stCenter;
	if (_p_stAxisX == NULL)
		SCT_fn_vSetFacingAxes(p_stSprite, _xScaleX, _xScaleY);
	else
	{
		MTH3D_M_vMulScalarVector(&p_stSprite->stAxisX, _xScaleX, _p_stAxisX);
		MTH3D_M_vMulScalarVector(&p_stSprite->stAxisY, _xScaleY, _p_stAxisY);
	}
	SCT_fn_vGetSelectedMaterial(&p_stSprite->stMaterial, _p_stGlobals);
	p_stSprite->stMaterial.ulFlags |= GLI_C_ulSceneNoFog;	/* the draw sets xTextureDontAcceptFog */
}

void SCT_fn_vAddSceneTint(const MTH3D_tdstVector *_p_stMin, const MTH3D_tdstVector *_p_stMax, MTH_tdxReal _xAlpha,
                          const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals)
{
	SCT_tdstSceneSprite	*p_stSprite;
	MTH_tdxReal			xLeft = _p_stMin->xX, xRight = _p_stMax->xX;

	if (!SCT_fn_bSceneFeed() || (p_stSprite = SCT_fn_p_stNewSceneSprite()) == NULL)
		return;
	/* a text's box: in the 4:3 band, as GLI_vDraw2DSpriteWithPercent */
	if (GLI_g_xSafeAreaRatio < 1.0f && !(xLeft <= 0.0f && xRight >= 100.0f))
	{
		xLeft = GLI_fn_xToSafeArea(xLeft, 100.0f);
		xRight = GLI_fn_xToSafeArea(xRight, 100.0f);
	}
	memset(p_stSprite, 0, sizeof(*p_stSprite));
	p_stSprite->lObject = -1;
	p_stSprite->ulFlags = SCT_C_ulSceneScreen;
	p_stSprite->stCenter.xX = (xLeft + xRight) * 0.5f;
	p_stSprite->stCenter.xY = (_p_stMin->xY + _p_stMax->xY) * 0.5f;
	p_stSprite->stAxisX.xX = (xRight - xLeft) * 0.5f;
	p_stSprite->stAxisY.xY = (_p_stMax->xY - _p_stMin->xY) * 0.5f;
	GLI_fn_vGetSceneMaterial(&p_stSprite->stMaterial, _p_stGlobals->hCurrentMaterial, _p_stGlobals->lHierachDrawMask, _xAlpha);
	p_stSprite->stMaterial.ulFlags |= GLI_C_ulSceneNoFog;
}

void SCT_fn_vSetSceneSky(MTH_tdxReal _xU, MTH_tdxReal _xV, MTH_tdxReal _xFog, const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals)
{
	SCT_tdstSceneSky	*p_stSky = &SCT_gs_p_stScene->stSky;

	if (!SCT_fn_bSceneFeed())
		return;
	p_stSky->bSky = TRUE;
	p_stSky->a2_xUV[0] = _xU;
	p_stSky->a2_xUV[1] = _xV;
	p_stSky->xFog = _xFog;
	p_stSky->bFog = _p_stGlobals->p_stActiveFog != NULL;
	if (p_stSky->bFog)
		p_stSky->stFogColor = ((const tdstFogParams *)_p_stGlobals->p_stActiveFog)->stColor;
	SCT_fn_vGetSelectedMaterial(&p_stSky->stMaterial, _p_stGlobals);
	/* GLI_DRV_vSendSpriteToClipWithUV moves it by the texture's own scroll */
	if (p_stSky->stMaterial.p_stTexture != NULL && p_stSky->stMaterial.p_stTexture->lIncrementIsEnable)
	{
		p_stSky->a2_xUV[0] += p_stSky->stMaterial.p_stTexture->xAddU;
		p_stSky->a2_xUV[1] += p_stSky->stMaterial.p_stTexture->xAddV;
	}
	SCT_gs_ulSky++;
}

/*----------------------------------------------------------------------------------------*/
/* The report                                                                             */
/*----------------------------------------------------------------------------------------*/

#define SCT_C_lSceneReportDraws	50		/* the draws of a line */
#define SCT_C_xSceneMaxError	0.00001f	/* of a matrix's element in camera space, against its largest term */

long SCT_g_lSceneView = SCT_C_lSceneViewNone;

/* what the main view of this draw and of the one before really drew: the camera matrix stack at each
   send, and the camera. Kept apart from the feed, whose previous matrices are checked against it */
#define SCT_C_lSceneMaxSent		4096
typedef struct SCT_tdstSceneSent_
{
	long				lNb;
	GLI_tdstHwMatrix	stCamera;
	struct { HIE_tdstSuperObject *hSprObj; GLI_tdstHwMatrix stDrawn; } a_stObject[SCT_C_lSceneMaxSent];
} SCT_tdstSceneSent;
static SCT_tdstSceneSent	SCT_gs_a_stSent[2];
static long					SCT_gs_lSent;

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
	unsigned long		ulStack;		/* main view: GLI_fn_bHwSendElement's matrix is not the one drawn */
	MTH_tdxReal			xMaxMatrix, xMaxStack;	/* their largest errors */
	unsigned long		ulForget, ulCut;		/* scenes without a previous one, camera cuts beside them */
	unsigned long		ulPrevious, ulPreviousWrong;	/* previous matrices checked, not what the last draw drew */
	unsigned long		ulGap;			/* has a previous matrix, but the last draw did not send it */
	MTH_tdxReal			xMaxPrevious;
	unsigned long		ulMaterial;		/* main view: triangle elements after the material selection */
	unsigned long		ulNoMaterial;	/* of them, their object is not in the feed */
	unsigned long		ulTexture, ulOpacity, ulColor, ulState;	/* of them, another one than fed */
	unsigned long		ulGpu, ulGpuUV, ulGpuCull, ulGpuDepth;	/* on the GPU path, and what differs there */
	unsigned long		ulBlended, ulAdditive, ulCutOut, ulScrolled, ulAnimated, ulFaded, ulChrome;	/* kinds met */
	MTH_tdxReal			xMaxOpacity;	/* the largest error */
	unsigned long		ulLit;			/* main view: objects whose lights were compared */
	unsigned long		ulActorLight, ulSceneryLight, ulFog, ulStart;	/* of them, others than fed */
	unsigned long		ulLights, ulFed, ulFogged, ulStarted, ulBlendedStart, ulShortStart, ulOwn, ulMoving, ulSceneryLit;	/* what was met */
	unsigned long		ulSprites;		/* fed with objects */
	unsigned long		ulSprSent, ulSprMissing;	/* sent, not in the feed */
	unsigned long		ulSprPlace, ulSprLook;	/* at another place on the screen, drawn with other colours or states */
	unsigned long		ulParticles, ulPartPlace, ulPartLook, ulPartBehind;	/* the same; of both, with a corner before the near plane, not compared */
	MTH_tdxReal			xMaxPlace;		/* the largest error of a corner, in pixels */
	unsigned long long	ullTime, ullMaxTime;
} SCT_gs_stReport;

static void SCT_fn_vWriteReport(void)
{
	FILE	*p_stFile;

	if (SCT_gs_stReport.ulDraws != 0 && (p_stFile = fopen(SCT_fn_szSceneReport(), "a")) != NULL)
	{
		fprintf(p_stFile, "%s draws %lu objects %lu elements %lu notwin %lu double %lu sent %lu missing %lu mirror %lu mirrormissing %lu "
		        "geometry %lu matrix %lu stack %lu maxmatrix %.4f maxstack %.4f forget %lu cut %lu first %lu other %lu jump %lu morph %lu prev %lu prevwrong %lu unsent %lu maxprev %.4f ns %llu maxns %llu "
		        "material %lu nomaterial %lu texture %lu opacity %lu color %lu state %lu gpu %lu uv %lu cull %lu depth %lu "
		        "blended %lu additive %lu cutout %lu scrolled %lu animated %lu faded %lu chrome %lu maxopacity %.6f "
		        "lit %lu actorlight %lu scenerylight %lu fog %lu start %lu lights %lu objectlights %lu fogged %lu started %lu blendedstart %lu shortstart %lu own %lu "
		        "moving %lu scenerylit %lu sprites %lu spritesent %lu spritemissing %lu spriteplace %lu spritelook %lu "
		        "particles %lu partplace %lu partlook %lu partbehind %lu maxplace %.4f sky %lu\n", SCT_gs_stReport.szLevel, SCT_gs_stReport.ulDraws,
		        SCT_gs_stReport.ulObjects, SCT_gs_stReport.ulElements, SCT_gs_stReport.ulNoTwin, SCT_gs_stReport.ulDouble,
		        SCT_gs_stReport.a3_ulSent[SCT_C_lSceneViewMain], SCT_gs_stReport.a3_ulMissing[SCT_C_lSceneViewMain],
		        SCT_gs_stReport.a3_ulSent[SCT_C_lSceneViewMirror], SCT_gs_stReport.a3_ulMissing[SCT_C_lSceneViewMirror],
		        SCT_gs_stReport.ulGeometry, SCT_gs_stReport.ulMatrix, SCT_gs_stReport.ulStack,
		        SCT_gs_stReport.xMaxMatrix, SCT_gs_stReport.xMaxStack,
		        SCT_gs_stReport.ulForget, SCT_gs_stReport.ulCut, SCT_gs_ulFirstSeen, SCT_gs_ulOther, SCT_gs_ulJump, SCT_gs_ulMorph,
		        SCT_gs_stReport.ulPrevious, SCT_gs_stReport.ulPreviousWrong, SCT_gs_stReport.ulGap, SCT_gs_stReport.xMaxPrevious,
		        SCT_gs_stReport.ullTime, SCT_gs_stReport.ullMaxTime,
		        SCT_gs_stReport.ulMaterial, SCT_gs_stReport.ulNoMaterial, SCT_gs_stReport.ulTexture, SCT_gs_stReport.ulOpacity,
		        SCT_gs_stReport.ulColor, SCT_gs_stReport.ulState, SCT_gs_stReport.ulGpu, SCT_gs_stReport.ulGpuUV,
		        SCT_gs_stReport.ulGpuCull, SCT_gs_stReport.ulGpuDepth, SCT_gs_stReport.ulBlended, SCT_gs_stReport.ulAdditive,
		        SCT_gs_stReport.ulCutOut, SCT_gs_stReport.ulScrolled, SCT_gs_stReport.ulAnimated, SCT_gs_stReport.ulFaded,
		        SCT_gs_stReport.ulChrome, SCT_gs_stReport.xMaxOpacity,
		        SCT_gs_stReport.ulLit, SCT_gs_stReport.ulActorLight, SCT_gs_stReport.ulSceneryLight, SCT_gs_stReport.ulFog,
		        SCT_gs_stReport.ulStart, SCT_gs_stReport.ulLights, SCT_gs_stReport.ulFed, SCT_gs_stReport.ulFogged, SCT_gs_stReport.ulStarted,
		        SCT_gs_stReport.ulBlendedStart, SCT_gs_stReport.ulShortStart, SCT_gs_stReport.ulOwn,
		        SCT_gs_stReport.ulMoving, SCT_gs_stReport.ulSceneryLit, SCT_gs_stReport.ulSprites, SCT_gs_stReport.ulSprSent,
		        SCT_gs_stReport.ulSprMissing, SCT_gs_stReport.ulSprPlace, SCT_gs_stReport.ulSprLook, SCT_gs_stReport.ulParticles,
		        SCT_gs_stReport.ulPartPlace, SCT_gs_stReport.ulPartLook, SCT_gs_stReport.ulPartBehind, SCT_gs_stReport.xMaxPlace, SCT_gs_ulSky);
		fclose(p_stFile);
	}
	memset(&SCT_gs_stReport, 0, sizeof(SCT_gs_stReport));
	SCT_gs_ulFirstSeen = SCT_gs_ulOther = SCT_gs_ulJump = SCT_gs_ulMorph = SCT_gs_ulSky = 0;
}

static void SCT_fn_vReportScene(unsigned long long ullTime)
{
	const SCT_tdstScene	*p_stScene = SCT_gs_p_stScene;
	const char			*szLevel = fn_p_szGetLevelName();
	long				i, j;

	if (SCT_gs_stReport.ulDraws >= SCT_C_lSceneReportDraws || strncmp(SCT_gs_stReport.szLevel, szLevel, sizeof(SCT_gs_stReport.szLevel) - 1) != 0)
		SCT_fn_vWriteReport();
	strncpy(SCT_gs_stReport.szLevel, szLevel, sizeof(SCT_gs_stReport.szLevel) - 1);
	SCT_gs_stReport.ulDraws++;
	SCT_gs_stReport.ulForget += SCT_gs_bForget != FALSE;
	SCT_gs_stReport.ulCut += p_stScene->bCameraCut && !SCT_gs_bForget;
	SCT_gs_lSent ^= 1;
	SCT_gs_a_stSent[SCT_gs_lSent].lNb = 0;
	GLI_fn_vHwMatrixOfPosition(&SCT_gs_a_stSent[SCT_gs_lSent].stCamera, (POS_tdstCompletePosition *)&p_stScene->stCamera);
	SCT_gs_stReport.ulObjects += p_stScene->lNbObjects;
	SCT_gs_stReport.ulElements += p_stScene->lNbElements;
	SCT_gs_stReport.ulLights += p_stScene->lNbLights;
	SCT_gs_stReport.ulSprites += p_stScene->lNbSprites;
	SCT_gs_stReport.ulMoving += SCT_gs_stWalk.lNbMoving;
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

/* the camera's view of _p_stWorld against a matrix the draw drew with: 1 when it is another one,
   its largest error kept in *_p_xMax */
static long SCT_fn_bOtherMatrix(const GLI_tdstHwMatrix *_p_stCamera, const GLI_tdstHwMatrix *_p_stWorld,
                                const GLI_tdstHwMatrix *_p_stDrawn, MTH_tdxReal *_p_xMax)
{
	long				i, j, bOther = 0;

	for (i = 0; i < 16; i++)
	{
		MTH_tdxReal	xSum = 0.0f, xLargest = 1.0f, xError;

		for (j = 0; j < 4; j++)
		{
			MTH_tdxReal	xTerm = _p_stCamera->a16_xValue[j * 4 + i % 4] * _p_stWorld->a16_xValue[i / 4 * 4 + j];

			xSum += xTerm;
			xLargest = MTH_M_xMax(xLargest, MTH_M_xAbs(xTerm));
		}
		xError = MTH_M_xAbs(xSum - _p_stDrawn->a16_xValue[i]);
		if (xError > SCT_C_xSceneMaxError * xLargest)
		{
			bOther = 1;
			*_p_xMax = MTH_M_xMax(*_p_xMax, xError);
		}
	}
	return bOther;
}

/* the object being sent, NULL: none (the original's shadows are sent beside the hierarchy) */
static const SCT_tdstSceneObject	*SCT_gs_p_stSending;
static ACP_tdxBool					SCT_gs_bSending = FALSE;
static ACP_tdxBool					SCT_gs_bLit, SCT_gs_bStarted;	/* already compared for this object */

void SCT_fn_vSceneObjectBegin(HIE_tdstSuperObject *_hSprObj)
{
	long	i;

	SCT_gs_p_stSending = NULL;
	SCT_gs_bSending = SCT_g_lSceneView == SCT_C_lSceneViewMain;
	SCT_gs_bLit = SCT_gs_bStarted = FALSE;
	for (i = 0; i < SCT_gs_p_stScene->lNbObjects && SCT_gs_p_stSending == NULL; i++)
		if (SCT_gs_p_stScene->d_stObject[i].hSprObj == _hSprObj)
			SCT_gs_p_stSending = &SCT_gs_p_stScene->d_stObject[i];
}

/* has the draw's selection the flag as fed? */
static long SCT_fn_bOtherFlag(const GLI_tdstSceneMaterial *_p_stMaterial, unsigned long _ulFlag, long _bDrawn)
{
	return ((_p_stMaterial->ulFlags & _ulFlag) != 0) != (_bDrawn != 0);
}

extern struct GLI_tdstLight_	*gs_aDEF_p_CurrentListOfLight[];
extern long						gs_CurrentNumberOfLightInViewport;

/* the lights GLI_vSendObjectToLights uses for the object being sent, and its fog, against the feed's */
static void SCT_fn_vCheckSceneLights(const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals)
{
	const SCT_tdstScene			*p_stScene = SCT_gs_p_stScene;
	const SCT_tdstSceneObject	*p_stObject = SCT_gs_p_stSending;
	const SCT_tdstSceneSector	*p_stSector = &p_stScene->d_stSector[p_stObject->lSector];
	long						i, lNb = 0, bOther = 0;

	for (i = 0; i < gs_CurrentNumberOfLightInViewport; i++)
	{
		const GLI_tdstLight	*p_stLight = gs_aDEF_p_CurrentListOfLight[i];

		if (!p_stLight->b_lOnOff || !p_stLight->bValid || !g_ucTableOfActiveLightsForChar[i]
		 || p_stLight->lTypeOfLight < GLI_C_lParallelLight || p_stLight->lTypeOfLight > GLI_C_lParallelLight_With_Limit)
			continue;
		bOther |= lNb >= p_stObject->lNbLights
		       || p_stScene->d_stLight[p_stScene->d_lObjectLight[p_stObject->lFirstLight + lNb]].p_stLight != p_stLight;
		lNb++;
	}
	bOther |= lNb != p_stObject->lNbLights;
	SCT_gs_stReport.ulLit++;
	if (p_stObject->hOwner != NULL)
		SCT_gs_stReport.ulActorLight += bOther;
	else
		SCT_gs_stReport.ulSceneryLight += bOther;
	SCT_gs_stReport.ulFed += p_stObject->lNbLights;
	SCT_gs_stReport.ulSceneryLit += p_stObject->hOwner == NULL && p_stObject->lNbLights != 0;
	for (i = 0; i < p_stObject->lNbLights; i++)
		SCT_gs_stReport.ulOwn += (p_stScene->d_stLight[p_stScene->d_lObjectLight[p_stObject->lFirstLight + i]].ulFlags & SCT_C_ulSceneLightOwn) != 0;
	SCT_gs_stReport.ulFogged += p_stSector->bFog != FALSE;
	SCT_gs_stReport.ulFog += (p_stSector->bFog != FALSE) != (_p_stGlobals->xFogIsOn != 0)
	                      || (p_stSector->bFog && memcmp(&p_stSector->stFog, _p_stGlobals->p_stActiveFog, sizeof(tdstFogParams)) != 0);
}

/* the start colours the GPU path gives the driver against the feed's */
static void SCT_fn_vCheckSceneStart(const short *_d_wStartColor)
{
	static ISI_tdstColor		s_a_stColor[SCT_C_lSceneMaxPoints];
	const SCT_tdstSceneObject	*p_stObject = SCT_gs_p_stSending;
	long						bStart = SCT_fn_bGetSceneStartColors(p_stObject, s_a_stColor);

	SCT_gs_stReport.ulStarted += bStart;
	SCT_gs_stReport.ulBlendedStart += p_stObject->d_stEndColor != NULL;
	SCT_gs_stReport.ulShortStart += bStart && p_stObject->lNbStartColors < p_stObject->p_stGeo->xNbPoints;
	SCT_gs_stReport.ulStart += bStart != (_d_wStartColor != NULL)
	                        || (bStart && memcmp(s_a_stColor, _d_wStartColor, p_stObject->p_stGeo->xNbPoints * sizeof(ISI_tdstColor)) != 0);
}

void SCT_fn_vSceneElementSent(const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals, short _wIndex, const GLI_tdstHwDraw *_p_stDraw)
{
	const GLI_tdstSceneMaterial	*p_stMaterial;
	const GLI_tdstTexture		*p_stTexture = _p_stGlobals->p_stCurrentTexture;
	GEO_tdstColor				stMul, stAdd;
	long						lMask = _p_stGlobals->lCurrentDrawMask;

	if (!SCT_gs_bSending)
		return;
	SCT_gs_stReport.ulMaterial += _p_stDraw == NULL;
	if (SCT_gs_p_stSending == NULL || SCT_gs_p_stSending->p_stGeo != _p_stGlobals->p_stObj || _wIndex >= SCT_gs_p_stSending->lNbElements)
	{
		SCT_gs_stReport.ulNoMaterial += _p_stDraw == NULL;
		return;
	}
	p_stMaterial = &SCT_gs_p_stScene->d_stElement[SCT_gs_p_stSending->lFirstElement + _wIndex].stMaterial;
	if (!SCT_gs_bLit)
		SCT_fn_vCheckSceneLights(_p_stGlobals);
	SCT_gs_bLit = TRUE;
	if (_p_stDraw != NULL)
	{
		if (!SCT_gs_bStarted)
			SCT_fn_vCheckSceneStart(_p_stDraw->d_wStartColor);
		SCT_gs_bStarted = TRUE;
		SCT_gs_stReport.ulGpu++;
		SCT_gs_stReport.ulGpuUV += p_stMaterial->p_stTexture != NULL
		                        && (memcmp(p_stMaterial->a2_xAddUV, _p_stDraw->a2_xAddUV, sizeof(_p_stDraw->a2_xAddUV)) != 0
		                         || memcmp(p_stMaterial->a2_xScaleUV, _p_stDraw->a2_xScaleUV, sizeof(_p_stDraw->a2_xScaleUV)) != 0);
		SCT_gs_stReport.ulGpuCull += p_stMaterial->lCull != _p_stDraw->lCull;
		SCT_gs_stReport.ulGpuDepth += SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneInFront, _p_stDraw->xDepthOffset != 0.0f)
		                           || SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneAlphaOfPoints, _p_stDraw->bAlphaPerPoint);
		return;
	}
	if (p_stTexture != NULL && !p_stTexture->bIsAvailable)
		p_stTexture = NULL;
	SCT_gs_stReport.ulTexture += p_stMaterial->p_stTexture != p_stTexture || p_stMaterial->hMaterial != _p_stGlobals->hCurrentMaterial;
	if (p_stMaterial->xOpacity != _p_stGlobals->xGlobalAlpha)
	{
		SCT_gs_stReport.ulOpacity++;
		SCT_gs_stReport.xMaxOpacity = MTH_M_xMax(SCT_gs_stReport.xMaxOpacity, MTH_M_xAbs(p_stMaterial->xOpacity - _p_stGlobals->xGlobalAlpha));
	}
	GLI_fn_vGetSceneMaterialColors(p_stMaterial, &_p_stGlobals->GLI_aDEF_stColorsRLIA, &stMul, &stAdd);
	SCT_gs_stReport.ulColor += memcmp(&stMul, &_p_stGlobals->GLI_stColorsMul, sizeof(stMul)) != 0
	                        || memcmp(&stAdd, &_p_stGlobals->GLI_stColorsAdd, sizeof(stAdd)) != 0;
	SCT_gs_stReport.ulState += SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneBlended, _p_stGlobals->lClippingModeMask & 0x8000)
	                        || (!(p_stMaterial->ulFlags & GLI_C_ulSceneAdditive)
	                         && SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneNoFog, _p_stGlobals->xTextureDontAcceptFog))
	                        || SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneNoZWrite, !(lMask & GLI_C_lIsWriteZBuffer))
	                        || SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneNoZTest, !(lMask & 0x40000000l))
	                        || SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneChrome, !(lMask & GLI_C_lIsNotChromed))
	                        || SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneUnderWater, !(lMask & GLI_C_lNotHideWhatIsUnderWater));
	SCT_gs_stReport.ulBlended += (p_stMaterial->ulFlags & GLI_C_ulSceneBlended) != 0;
	SCT_gs_stReport.ulAdditive += (p_stMaterial->ulFlags & GLI_C_ulSceneAdditive) != 0;
	SCT_gs_stReport.ulCutOut += (p_stMaterial->ulFlags & GLI_C_ulSceneAlphaTest) != 0;
	SCT_gs_stReport.ulScrolled += p_stMaterial->a2_xAddUV[0] != 0.0f || p_stMaterial->a2_xAddUV[1] != 0.0f;
	SCT_gs_stReport.ulAnimated += p_stMaterial->hMaterial->lNumberOfDisplayNode > 1;
	SCT_gs_stReport.ulFaded += p_stMaterial->xOpacity != 1.0f;
	SCT_gs_stReport.ulChrome += (p_stMaterial->ulFlags & GLI_C_ulSceneChrome) != 0;
}

/* how far _xValue is outside of what lies between two others */
static MTH_tdxReal SCT_fn_xOutside(MTH_tdxReal _xValue, MTH_tdxReal _xOne, MTH_tdxReal _xOther)
{
	return MTH_M_xMax(0.0f, MTH_M_xMax(MTH_M_xMin(_xOne, _xOther) - _xValue, _xValue - MTH_M_xMax(_xOne, _xOther)));
}

/* Projects the fed corners as GLI_xSerialProjection and compares them with those sent, in pixels. The
   depth is only known to the rounding of the world's coordinates, and the draw's quick inverse comes
   from a table: a corner is right between the projections at both ends of that rounding.
   -1: a corner is behind the near plane */
static long SCT_fn_bOtherPlace(const SCT_tdstSceneSprite *_p_stSprite, const GLI_tdstAligned2DVector *_a4_stCorner, const struct GLI_tdstCamera_ *_p_stCam)
{
	static const MTH_tdxReal	s_a4_xX[4] = { -1.0f, 1.0f, 1.0f, -1.0f }, s_a4_xY[4] = { 1.0f, 1.0f, -1.0f, -1.0f };
	MTH_tdxReal	xScaleX = _p_stCam->stScale.xX * _p_stCam->xScreen, xScaleY = _p_stCam->stScale.xY * _p_stCam->xScreen;
	long		i, bOther = 0;

	for (i = 0; i < 4; i++)
	{
		MTH3D_tdstVector	stWorld, stCamera;
		MTH_tdxReal			xRounding, xNearZ, xFarZ, xX, xY, xNearInv, xFarInv, xError;

		stWorld.xX = _p_stSprite->stCenter.xX + s_a4_xX[i] * _p_stSprite->stAxisX.xX + s_a4_xY[i] * _p_stSprite->stAxisY.xX;
		stWorld.xY = _p_stSprite->stCenter.xY + s_a4_xX[i] * _p_stSprite->stAxisX.xY + s_a4_xY[i] * _p_stSprite->stAxisY.xY;
		stWorld.xZ = _p_stSprite->stCenter.xZ + s_a4_xX[i] * _p_stSprite->stAxisX.xZ + s_a4_xY[i] * _p_stSprite->stAxisY.xZ;
		POS_fn_vMulMatrixVertex(&stCamera, (POS_tdstCompletePosition *)&_p_stCam->stMatrix, &stWorld);
		xRounding = SCT_C_xSceneMaxError * MTH_M_xMax(1.0f, MTH_M_xMax(MTH_M_xAbs(stWorld.xX), MTH_M_xMax(MTH_M_xAbs(stWorld.xY), MTH_M_xAbs(stWorld.xZ))));
		xNearZ = stCamera.xZ - xRounding;
		xFarZ = stCamera.xZ + xRounding;
		if (stCamera.xZ < _p_stCam->xNear || xNearZ <= 0.0f)
			return -1;
		xNearInv = MTH_M_xInvLow(xNearZ);
		xFarInv = MTH_M_xInvLow(xFarZ);
		xX = _a4_stCorner[i].xX - _p_stCam->stTrans.xX;
		xY = _a4_stCorner[i].xY - _p_stCam->stTrans.xY;
		xError = MTH_M_xMax(SCT_fn_xOutside(xX, stCamera.xX * xScaleX * xNearInv, stCamera.xX * xScaleX * xFarInv),
		                    SCT_fn_xOutside(xY, stCamera.xY * xScaleY * xNearInv, stCamera.xY * xScaleY * xFarInv));
		if (xError > 0.02f + xRounding * xNearInv * MTH_M_xMax(MTH_M_xAbs(xScaleX), MTH_M_xAbs(xScaleY)))
		{
			bOther = 1;
			SCT_gs_stReport.xMaxPlace = MTH_M_xMax(SCT_gs_stReport.xMaxPlace, xError);
		}
	}
	return bOther;
}

void SCT_fn_vSceneSpriteSent(const void *_p_vId, const GLI_tdstAligned2DVector *_a4_stCorner, const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals)
{
	const SCT_tdstScene			*p_stScene = SCT_gs_p_stScene;
	const SCT_tdstSceneSprite	*p_stSprite = NULL;
	const GLI_tdstSceneMaterial	*p_stMaterial;
	const GLI_tdstTexture		*p_stTexture = _p_stGlobals->p_stCurrentTexture;
	long						i, bPlace, bLook, lMask = _p_stGlobals->lCurrentDrawMask;

	if (SCT_fn_szSceneReport() == NULL || (_p_vId != NULL && !SCT_gs_bSending))
		return;
	if (_p_vId == NULL)
		p_stSprite = &p_stScene->d_stSprite[p_stScene->lNbSprites - 1];
	else
	{
		SCT_gs_stReport.ulSprSent++;
		for (i = 0; i < p_stScene->lNbSprites && p_stSprite == NULL; i++)
			if (p_stScene->d_stSprite[i].p_vId == _p_vId && &p_stScene->d_stObject[p_stScene->d_stSprite[i].lObject] == SCT_gs_p_stSending)
				p_stSprite = &p_stScene->d_stSprite[i];
		if (p_stSprite == NULL)
		{
			SCT_gs_stReport.ulSprMissing++;
			return;
		}
	}
	if (p_stTexture != NULL && !p_stTexture->bIsAvailable)
		p_stTexture = NULL;
	p_stMaterial = &p_stSprite->stMaterial;
	bPlace = SCT_fn_bOtherPlace(p_stSprite, _a4_stCorner, ((GLI_tdstSpecificAttributesFor3D *)SCT_gs_p_stSceneVpt->p_vSpecificToXD)->p_stCam);
	bLook = p_stMaterial->p_stTexture != p_stTexture || p_stMaterial->hMaterial != _p_stGlobals->hCurrentMaterial
	     || GLI_fn_uiGetSceneSpriteColor(p_stMaterial) != (unsigned int)_p_stGlobals->ulColorInitForSprite
	     || SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneBlended, _p_stGlobals->lClippingModeMask & 0x8000)
	     || (!(p_stMaterial->ulFlags & GLI_C_ulSceneAdditive)
	      && SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneNoFog, _p_stGlobals->xTextureDontAcceptFog))
	     || SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneNoZWrite, !(lMask & GLI_C_lIsWriteZBuffer))
	     || SCT_fn_bOtherFlag(p_stMaterial, GLI_C_ulSceneNoZTest, !(lMask & 0x40000000l));
	SCT_gs_stReport.ulPartBehind += bPlace < 0;
	if (_p_vId != NULL)
	{
		SCT_gs_stReport.ulSprPlace += bPlace > 0;
		SCT_gs_stReport.ulSprLook += bLook;
	}
	else
	{
		SCT_gs_stReport.ulParticles++;
		SCT_gs_stReport.ulPartPlace += bPlace > 0;
		SCT_gs_stReport.ulPartLook += bLook;
	}
}

void SCT_fn_vSceneObjectSent(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdstSuperObject *_hSprObj, GEO_tdstGeometricObject *_p_stGeo)
{
	const SCT_tdstScene	*p_stScene = SCT_gs_p_stScene;
	const SCT_tdstSceneObject	*p_stObject;
	SCT_tdstSceneSent	*p_stSent = &SCT_gs_a_stSent[SCT_gs_lSent], *p_stLast = &SCT_gs_a_stSent[SCT_gs_lSent ^ 1];
	GLI_tdstHwMatrix	stGlobal, stDrawn;
	long				i;

	SCT_gs_bSending = FALSE;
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
	p_stObject = &p_stScene->d_stObject[i];
	GLI_fn_vHwMatrixOfPosition(&p_stSent->stCamera, &((GLI_tdstSpecificAttributesFor3D *)_p_stVpt->p_vSpecificToXD)->p_stCam->stMatrix);
	GLI_fn_vHwMatrixOfPosition(&stDrawn, g_p_stCurrentInCamCoordsMatrix);
	GLI_fn_vHwMatrixOfPosition(&stGlobal, HIE_fn_p_stGetDrawnMatrix());
	SCT_gs_stReport.ulMatrix += SCT_fn_bOtherMatrix(&p_stSent->stCamera, &p_stObject->stMatrix, &stDrawn, &SCT_gs_stReport.xMaxMatrix);
	SCT_gs_stReport.ulStack += SCT_fn_bOtherMatrix(&p_stSent->stCamera, &stGlobal, &stDrawn, &SCT_gs_stReport.xMaxStack);
	if (p_stSent->lNb < SCT_C_lSceneMaxSent)
	{
		p_stSent->a_stObject[p_stSent->lNb].hSprObj = _hSprObj;
		p_stSent->a_stObject[p_stSent->lNb++].stDrawn = stDrawn;
	}
	if (p_stObject->ulFlags & SCT_C_ulSceneNoPrevious)
		return;
	for (i = 0; i < p_stLast->lNb && p_stLast->a_stObject[i].hSprObj != _hSprObj; i++)
		;
	if (i == p_stLast->lNb)
	{
		SCT_gs_stReport.ulGap++;
		return;
	}
	SCT_gs_stReport.ulPrevious++;
	SCT_gs_stReport.ulPreviousWrong += SCT_fn_bOtherMatrix(&p_stLast->stCamera, &p_stObject->stPreviousMatrix,
	                                                       &p_stLast->a_stObject[i].stDrawn, &SCT_gs_stReport.xMaxPrevious);
}
