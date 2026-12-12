/*
 =======================================================================================
  Name        : SectMov.c
  Description : the moving lights (RAYMAN2_ADVANCED_SETTINGS, docs/PLAN.md "Lights" L1)

  What the player sees as a light source (the lums, fireballs, flames, the fairy, the shots)
  carries no light of its own in the levels' data (PLAN L0): the few actors that carry one
  (tdstEngineObject.h_MSLight) are props of the cinematics. With the setting on (ubi.ini key
  MovingLights, no menu entry yet), every frame each drawn actor of a luminous family gives a
  spherical light at its place, the nearest C_lMaxMovingLights to the camera; they go into
  the viewport's list beside the sector's dynamic lights, so the scenery and the characters
  near them are lit by the engine's light pipeline, as by any other light of the list. The
  family's colour and range come from a table (gs_a_stLuminousFamily).
 =======================================================================================
 */
#if defined(RAYMAN2_ADVANCED_SETTINGS)

#include <string.h>
#include "GLI/light.h"
#include "GLI/light_st.h"
#include "GLI/GLD.h"
#include "GLI/GLI_Defn.h"
#include "GLI/misc_trivial.h"
#include "MTH/MTH3D.h"
#include "GAM/GAM_types.h"
#include "GAM/ObjType.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/STRUCTUR/Objects.h"
#include "GAM/STRUCTUR/Engmode.h"
#include "SCT/Sector.h"
#include "SCT/SectExt.h"
#include "HIE/HIE_types.h"

extern tdstObjectType g_stObjectTypes;
extern int g_lActiveLightCount;

#define C_lMaxMovingLights      16      /* the lights sent per frame, the nearest to the camera */
#define C_lMaxFamilies          1024    /* the family types a level may have */

/* a luminous family: its name, its light's colour, and the distances where the light is full
   (near) and none (far) */
typedef struct SECT_tdstLuminousFamily_
{
	char		*szFamily;
	MTH_tdxReal	xR, xG, xB;
	MTH_tdxReal	xNear, xFar;
} SECT_tdstLuminousFamily;

static const SECT_tdstLuminousFamily gs_a_stLuminousFamily[] =
{
	{ "Lums",				1.00f, 0.80f, 0.35f,	1.0f, 8.0f },
	{ "boule_feu",			1.00f, 0.50f, 0.15f,	1.0f, 10.0f },
	{ "flamme",				1.00f, 0.55f, 0.20f,	1.0f, 10.0f },
	{ "flaque_plouf_lave",	1.00f, 0.40f, 0.10f,	1.0f, 6.0f },
	{ "ly",					0.60f, 0.80f, 1.00f,	1.0f, 8.0f },
	{ "megashoot",			0.60f, 0.80f, 1.00f,	0.5f, 4.0f },
	{ "gen_shoot_zde",		0.60f, 0.80f, 1.00f,	0.5f, 4.0f }
};
#define C_lNbLuminousFamilies	((long)(sizeof(gs_a_stLuminousFamily) / sizeof(gs_a_stLuminousFamily[0])))

/* per family type of the level: its entry in the table + 1, 0 none; made again at a level */
static unsigned char gs_a_ucFamilyEntry[C_lMaxFamilies];
static char gs_szFamiliesLevel[64];
static unsigned long gs_ulNbFamilies;

static struct GLI_tdstLight_ gs_a_stMovingLight[C_lMaxMovingLights];
static MTH_tdxReal gs_a_xMovingDistance[C_lMaxMovingLights];
/* where the lights sent sit in the viewport's list, for the scenery's draw */
static long gs_lFirstMovingLight, gs_lNbMovingLightsSent;

static void SECT_fn_vFindLuminousFamilies(void)
{
	tdhHandleToObjectTypeElement	hType;
	unsigned long					ulType = 0;
	long							lEntry;

	memset(gs_a_ucFamilyEntry, 0, sizeof(gs_a_ucFamilyEntry));
	gs_ulNbFamilies = LST2_M_DynamicGetNumberOfElements(&g_stObjectTypes.hFamilyType);
	for (hType = LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hFamilyType);
	     hType != NULL && ulType < C_lMaxFamilies;
	     hType = LST2_M_DynamicGetNextElement(hType), ulType++)
	{
		for (lEntry = 0; lEntry < C_lNbLuminousFamilies; lEntry++)
		{
			if (hType->szName != NULL && strcmp(hType->szName, gs_a_stLuminousFamily[lEntry].szFamily) == 0)
				gs_a_ucFamilyEntry[ulType] = (unsigned char)(lEntry + 1);
		}
	}
	strncpy(gs_szFamiliesLevel, g_stEngineStructure.szLevelName, sizeof(gs_szFamiliesLevel) - 1);
}

/* one sector's drawn luminous actors into the nearest lights */
static long SECT_fn_lFindMovingLights(SECT_tdxHandleOfSectorObject _hSectorObject, MTH3D_tdstVector *_p_stCamera,
                                      long _lNbLights)
{
	SECT_tdxHandleOfElementLstCharacter	hCharacter;
	HIE_tdstSuperObject					*hCharacterSO;
	tdstEngineObject					*p_stObject;
	const SECT_tdstLuminousFamily		*p_stFamily;
	MTH3D_tdstVector					*p_stPlace, stDiff;
	MTH_tdxReal							xDistance;
	ACP_tdxIndex						xI;
	long								lFamily, lSlot;
	struct GLI_tdstLight_				*p_stLight;

	LST2_M_DynamicForEachElementOf(&_hSectorObject->stListOfCharacters, hCharacter, xI)
	{
		hCharacterSO = hCharacter->hPointerOfCharacter;
		if (hCharacterSO == NULL || !(HIE_fn_lGetSuperObjectDrawMask(hCharacterSO) & GLI_C_lDrawNothing))
			continue;
		p_stObject = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(hCharacterSO);
		if (p_stObject == NULL || p_stObject->h_StandardGame == NULL)
			continue;
		lFamily = (long)M_ObjectGetFamilyType(p_stObject);
		if (lFamily < 0 || lFamily >= C_lMaxFamilies || gs_a_ucFamilyEntry[lFamily] == 0)
			continue;
		p_stFamily = &gs_a_stLuminousFamily[gs_a_ucFamilyEntry[lFamily] - 1];
		p_stPlace = &HIE_fn_hGetSuperObjectGlobalMatrix(hCharacterSO)->stTranslationVector;
		MTH3D_M_vSubVector(&stDiff, p_stPlace, _p_stCamera);
		xDistance = MTH3D_M_xSqrVector(&stDiff);

		/* kept sorted, the nearest first; a farther one than the last of a full list is left out */
		if (_lNbLights == C_lMaxMovingLights && xDistance >= gs_a_xMovingDistance[C_lMaxMovingLights - 1])
			continue;
		lSlot = (_lNbLights < C_lMaxMovingLights) ? _lNbLights++ : C_lMaxMovingLights - 1;
		while (lSlot > 0 && gs_a_xMovingDistance[lSlot - 1] > xDistance)
		{
			gs_a_stMovingLight[lSlot] = gs_a_stMovingLight[lSlot - 1];
			gs_a_xMovingDistance[lSlot] = gs_a_xMovingDistance[lSlot - 1];
			lSlot--;
		}
		p_stLight = &gs_a_stMovingLight[lSlot];
		memset(p_stLight, 0, sizeof(*p_stLight));
		p_stLight->b_lOnOff = 1;
		p_stLight->bValid = 1;
		p_stLight->lTypeOfLight = GLI_C_lSphericalLight;
		p_stLight->xNear = p_stFamily->xNear;
		p_stLight->xFar = p_stFamily->xFar;
		p_stLight->stColor.xR = p_stFamily->xR;
		p_stLight->stColor.xG = p_stFamily->xG;
		p_stLight->stColor.xB = p_stFamily->xB;
		p_stLight->stColor.xA = MTH_C_ONE;
		POS_fn_vSetIdentityMatrix(&p_stLight->stMatrix);
		POS_fn_vSetTranslationVector(&p_stLight->stMatrix, p_stPlace);
		GLI_vSetObjectLighted(p_stLight, 3);
		gs_a_xMovingDistance[lSlot] = xDistance;
	}
	return _lNbLights;
}

/* The moving lights of the sector where the camera is and of the sectors it sees, sent to the
   viewport (cleared with its list at the end of the sector's draw); nothing with the setting
   off */
void __cdecl SECT_fn_vSendMovingLightsToViewport(void *_p_stVpt, MTH3D_tdstVector *_p_stCamera,
                                                 HIE_tdstSuperObject *_hSprObjSector)
{
	SECT_tdxHandleOfSectorObject					hSectorObject;
	SECT_tdxHandleOfElementLstGraphicInteraction	hGraphicInteractionChild;
	ACP_tdxIndex									xI;
	long											lNbLights, lLight;

	gs_lNbMovingLightsSent = 0;
	if (GLD_PC_lGetQuality(GLD_PC_C_lQualityMovingLights) != 1 || _p_stCamera == NULL)
		return;
	if (strcmp(gs_szFamiliesLevel, g_stEngineStructure.szLevelName) != 0
	    || gs_ulNbFamilies != (unsigned long)LST2_M_DynamicGetNumberOfElements(&g_stObjectTypes.hFamilyType))
		SECT_fn_vFindLuminousFamilies();

	hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);
	lNbLights = SECT_fn_lFindMovingLights(hSectorObject, _p_stCamera, 0);
	LST2_M_StaticForEachElementOf(&hSectorObject->stListOfSectorsInGraphicInteraction, hGraphicInteractionChild, xI)
	{
		lNbLights = SECT_fn_lFindMovingLights(
			(SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hGraphicInteractionChild->hPointerOfSectorSO),
			_p_stCamera, lNbLights);
	}
	gs_lFirstMovingLight = g_lActiveLightCount;
	for (lLight = 0; lLight < lNbLights && g_lActiveLightCount < C_lMaxLightInViewport; lLight++)
		GLI_vAddLightToViewport((struct GLD_tdstViewportAttributes_ *)_p_stVpt, &gs_a_stMovingLight[lLight]);
	gs_lNbMovingLightsSent = g_lActiveLightCount - gs_lFirstMovingLight;
}

/* The moving lights active for the scenery drawn next: its draw keeps the activity the last
   character's draw left (HIE_fn_vSendCharacterToViewport); each light lights the objects its
   range meets (the light pipeline's own test) */
void __cdecl SECT_fn_vActivateMovingLights(void)
{
	long lLight;

	for (lLight = 0; lLight < gs_lNbMovingLightsSent; lLight++)
		GLI_vSetLightActivityForChar((int)(gs_lFirstMovingLight + lLight), 1);
}

#endif /* RAYMAN2_ADVANCED_SETTINGS */
