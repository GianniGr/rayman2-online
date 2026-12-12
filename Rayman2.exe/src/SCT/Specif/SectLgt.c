/*
 =======================================================================================
  Name        : SectLgt.c
  Description : the scenery lit by its sector's lights (RAYMAN2_ADVANCED_SETTINGS,
                docs/PLAN.md "VKL" L1)

  A level's received light intensities (the scenery's RLI) are the sum of its sector's static
  lights flagged for the map (GLI_C_LightMap), unshadowed, by the PC light pipeline's formulas
  (measured on every level, PLAN "VKL0"). With the setting on, the sector's static draw sends
  those lights to the viewport, as its dynamic draw sends the ones flagged for the characters
  (SECT_fn_xSendStaticLightsToViewportForChar), and draws the scenery without its RLI: the same
  colours, computed every frame, so the lights the scripts change light the scenery as well.
  A light switched off (GLI_xSetLightState) is left out: the RLI holds none of the lights off
  when it was made (Learn_10), and the light pipeline itself never reads the switch, so a
  script's switch (Rhop_10) shows only here.

  SECT_fn_ulLightClassSlot numbers the lights for the ray-traced shadows' class: the levels'
  lights are placed for the look, and a group of them sits behind walls or ceilings of what
  they light. The driver measures, per slot, how many of a light's shadow rays the drawn
  world stops, and leaves a light whose rays are mostly stopped unshadowed (a fill light).
 =======================================================================================
 */
#if defined(RAYMAN2_ADVANCED_SETTINGS)

#include "GLI/light.h"
#include "GLI/misc_trivial.h"
#include "GLI/GLI_Defn.h"
#include "GLI/GLD.h"
#include "SCT/Sector.h"
#include "SCT/SectExt.h"
#include "HIE/HIE_types.h"
#include "GLI/hwdrv_st.h"

extern HIE_tdstSuperObject *SECT_hFatherSector;

/* the viewport's light count (GLI/Light.c) */
extern int g_lActiveLightCount;

/* The sector's lights for the map sent to the viewport, each active for the objects drawn next
   (the character draw sets the table again: GLI_vResetTableOfActiveLightsForChar); the draw
   mask without the RLI. Returns the number of lights to pop after the draw, 0 with the setting
   off (nothing changed). */
short __cdecl SECT_fn_xSendStaticLightsToViewportForMap(void *_p_stVpt, HIE_tdstSuperObject *_hSprObjSector,
                                                        long *_p_lDrawMask)
{
	ACP_tdxIndex							xI, xNbAdded = 0;
	long									bOnOff;
	SECT_tdxHandleOfSectorObject			hSectorObject;
	SECT_tdxHandleOfElementLstStaticLights	hStaticLightsElement;
	struct GLI_tdstLight_					*hStaticLight;
	long									lIndex;

	if (GLD_PC_lGetQuality(GLD_PC_C_lQualitySceneryLights) != 1)
		return 0;

	hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);

	LST2_M_StaticForEachElementOf(&hSectorObject->stListOfStaticLights, hStaticLightsElement, xI)
	{
		hStaticLight = hStaticLightsElement->hStaticLights;
		GLI_xGetLightState(hStaticLight, &bOnOff);
		if ((GLI_ucGetObjectLighted(hStaticLight) & GLI_C_LightMap) && bOnOff)
		{
			lIndex = g_lActiveLightCount;
			if (lIndex == C_lMaxLightInViewport)
				break;
			GLI_vAddLightToViewport((struct GLD_tdstViewportAttributes_ *)_p_stVpt, hStaticLight);
			GLI_vSetLightActivityForChar((int)lIndex, 1);
			xNbAdded++;
		}
	}

	*_p_lDrawMask &= ~GLI_C_lIsUseRLI;
	return xNbAdded;
}

/* The lights' slots for the shadow class (GLI_M_ulHwClassSlot): numbered in the order the
   hardware branch first sends them, again from 0 when the father sector changes (a level) */
typedef struct SECT_tdstLightClassSlot_
{
	struct GLI_tdstLight_	*hLight;
} SECT_tdstLightClassSlot;

static SECT_tdstLightClassSlot	SECT_g_a_stLightClassSlot[GLI_C_lHwMaxClassSlots];
static long						SECT_g_lNbLightClassSlots;
static long						SECT_g_lLightClassLevel;
static HIE_tdstSuperObject		*SECT_g_hClassFather;
static void						*SECT_g_hClassFirstSector;

unsigned long __cdecl SECT_fn_ulLightClassSlot(struct GLI_tdstLight_ *hLight)
{
	long lSlot;

	lSlot = SECT_fn_lMovingLightIndex(hLight);
	if (lSlot >= 0)
		return GLI_M_ulHwClassMoving(lSlot);
	if (SECT_hFatherSector == NULL)
		return 0;
	if (SECT_g_hClassFather != SECT_hFatherSector || SECT_g_hClassFirstSector != (void *)SECT_hFatherSector->hFirstElementDyn)
	{
		SECT_g_hClassFather = SECT_hFatherSector;
		SECT_g_hClassFirstSector = (void *)SECT_hFatherSector->hFirstElementDyn;
		SECT_g_lNbLightClassSlots = 0;
		SECT_g_lLightClassLevel++;
	}
	for (lSlot = 0; lSlot < SECT_g_lNbLightClassSlots; lSlot++)
		if (SECT_g_a_stLightClassSlot[lSlot].hLight == hLight)
			return GLI_M_ulHwClassSlot(SECT_g_lLightClassLevel, lSlot);
	if (SECT_g_lNbLightClassSlots == GLI_C_lHwMaxClassSlots)
		return 0;
	SECT_g_a_stLightClassSlot[SECT_g_lNbLightClassSlots].hLight = hLight;
	return GLI_M_ulHwClassSlot(SECT_g_lLightClassLevel, SECT_g_lNbLightClassSlots++);
}

#endif /* RAYMAN2_ADVANCED_SETTINGS */
