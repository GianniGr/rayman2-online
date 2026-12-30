#include "SPO/HieExt.h"
#include <malloc.h>
#include "GLI/light.h"
#include "GLI/Specif/PC_Light.h"
#include "GEO/Culling.h"
#include "GEO/GeoBdVol.h"
#include "MTH/MTH3D.h"
#include "GAM.h"
#include "GAM/Actions/StdGame.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "SCT/Sector.h"
#include "SCT/SectExt.h"
#include "GAM/STRUCTUR/Engmode.h"
#include "HIE/HieSpObj.h"
#include "SPO/HieDraw.h"
#include "PRF.h"
#include "GLI/Object.h"
#include "SPO/HieMtStk.h"

#define GEO_C_lCullingOut_PC 0x00

/* 0x004A1FB4 */
static BOOL bNotCreateDefaultMaterial = TRUE;

/* 0x0044ADB0 */
void SCT_fn_vInitMaterialForGoThrough(void)
{
	bNotCreateDefaultMaterial = TRUE;
}

/* 0x0044ADC0 */
void SECT_fn_vSendDynamicLightsOfASector(
	struct GLD_tdstViewportAttributes_	*_p_stVpt,
	SECT_tdxHandleOfSectorObject _hSectorObject,
	long _lCullingResult)
{
	SECT_tdxHandleOfElementLstDNMLights hDNMLightsElement, hPrevDNMLightsElement = NULL;
	ACP_tdxIndex						xI;

	LST2_M_DynamicForEachElementOf(
		&(_hSectorObject->stListOfDNMLights),
		hDNMLightsElement,
		xI)
	{
		if (hDNMLightsElement == hPrevDNMLightsElement)
			break;

		GLI_vAddLightToViewport(_p_stVpt, hDNMLightsElement->hDNMLights);
		hPrevDNMLightsElement = hDNMLightsElement;
	}
}

/* 0x0044ADF0 */
void SECT_fn_vSendDynamicLightsFromWhereIAmToViewport(
	struct GLD_tdstViewportAttributes_ *_p_stVpt,
	HIE_tdxHandleToSuperObject _hSprObjSector)
{
	SECT_tdxHandleOfSectorObject					hSectorObject;
	SECT_tdxHandleOfElementLstGraphicInteraction	hGraphicInteractionChild;
	ACP_tdxIndex									xI;

	hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);

	SECT_fn_vSendDynamicLightsOfASector(_p_stVpt, hSectorObject, GEO_C_lCullingOut);

	LST2_M_StaticForEachElementOf(&hSectorObject->stListOfSectorsInGraphicInteraction, hGraphicInteractionChild, xI)
	{
		SECT_fn_vSendDynamicLightsOfASector(_p_stVpt,
			(SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(hGraphicInteractionChild->hPointerOfSectorSO),
			GEO_C_lCullingOut);
	}
}

/* 0x0044AE30 */
ACP_tdxIndex __cdecl SECT_fn_xSendStaticLightsToViewportForChar(
	struct GLD_tdstViewportAttributes_	*_p_stVpt, HIE_tdxHandleToSuperObject _hSprObjSector,
	long _lCullingResult)
{
	ACP_tdxIndex							xI, xNotAdd = 0;
	SECT_tdxHandleOfSectorObject			hSectorObject;
	SECT_tdxHandleOfElementLstStaticLights	hStaticLightsElement;
	struct GLI_tdstLight_					*hStaticLight;

	hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);

	LST2_M_StaticForEachElementOf(&hSectorObject->stListOfStaticLights, hStaticLightsElement, xI)
	{
		hStaticLight = hStaticLightsElement->hStaticLights;
		if (GLI_ucGetObjectLighted(hStaticLight) & GLI_C_LightPerso)
		{
			GLI_vAddLightToViewport(_p_stVpt, hStaticLight);
			xNotAdd++;
		}
	}

	return xNotAdd;
}

/* 0x0044AE80 */
void __cdecl SECT_fn_vSendFogToViewport(
		struct GLD_tdstViewportAttributes_ *_p_stVpt,
		HIE_tdxHandleToSuperObject _hSprObjSector)
{
	if (GLI_cGlobalFogIsOn)
	{
        GLI_vFogOn();
        return;
	}
	else
	{
		ACP_tdxIndex							xI;
		SECT_tdxHandleOfSectorObject			hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);
		SECT_tdxHandleOfElementLstStaticLights	hStaticLightsElement;
		struct GEO_tdstColor_ stColor;
		struct GLI_tdstLight_ *hStaticLight;

		LST2_M_StaticForEachElementOf(&hSectorObject->stListOfStaticLights, hStaticLightsElement, xI)
		{
			hStaticLight = hStaticLightsElement->hStaticLights;
			if ( GLI_lGetLightType(hStaticLight) == GLI_C_lFogLight )
			{
				GLI_xGetLightColor(hStaticLight, &stColor);

				GLI_vSetFog2(
					GLI_fn_xFogGetBlendNear(hStaticLight),
					GLI_fn_xFogGetNear(hStaticLight),
					GLI_fn_xFogGetBlendFar(hStaticLight),
					GLI_fn_xFogGetFar(hStaticLight),
					GLI_fn_xFogGetInfinite(hStaticLight),
					&stColor);

		        GLI_vFogOn();
		        return;
			}
		}
	}
	GLI_vFogOff();
}

#define SCT_PC_C_xBorderEpsilon 0.01f

/* 0x0044AF30 */
long SCT_fn_lSendSectorToViewportStatic(
		MTH3D_tdstVector					*_p_stAbsolutePositionOfCamera,
		struct GLD_tdstViewportAttributes_	*_p_stVpt,
		HIE_tdxHandleToSuperObject			_hSprObjSector ,
		long								_lDrawMask)
{
	SECT_tdxHandleOfSectorObject			hSectorObject;
	MTH3D_tdstVector						*p_stBdvMinPoint;
	MTH3D_tdstVector						*p_stBdvMaxPoint;
	MTH3D_tdstVector						*p_stBorderMinPoint;
	MTH3D_tdstVector						*p_stBorderMaxPoint;
	long									lCullingResult = GEO_C_lCullingOut;
	MTH3D_tdstVector						stDeltaMin, stDeltaMax;

	hSectorObject =(SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);

	/* FIX(BUGS.md#55): every moving light may reach the scenery, not those that reached the last actor drawn */
	GLI_vResetTableOfActiveLightsForChar(1);

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
	PRF_fn_vStopChrono( PRF_C_ulFctDisplay , PRF_C_pvMisc);
	PRF_fn_vStartChrono( PRF_C_ulFctDisplaySpecific , PRF_C_pvMisc);

	SECT_fn_vSendFogToViewport(_p_stVpt, _hSprObjSector);

	PRF_fn_vStopChrono( PRF_C_ulFctDisplaySpecific , PRF_C_pvMisc);
	PRF_fn_vStartChrono( PRF_C_ulFctDisplay , PRF_C_pvMisc);

	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );

	{
		GEO_tdxHandleToParallelBox hParallelBox = (GEO_tdxHandleToParallelBox) HIE_fn_hGetSuperObjectBoundingVolume(_hSprObjSector);

		PRF_fn_vSetIndependantVariable( PRF_C_ulIdpDynOrSta, PRF_C_ulStatic );
		PRF_fn_vSetIndependantVariable( PRF_C_ulIdpDisplayedObjects, 0 );

		p_stBorderMinPoint = SECT_fn_p_stGetMinPointInBorder(hSectorObject);
		p_stBorderMaxPoint = SECT_fn_p_stGetMaxPointInBorder(hSectorObject);

		if ( hParallelBox )
		{

			p_stBdvMinPoint = GEO_fn_pGetMinPointOfParallelBox(hParallelBox);
			p_stBdvMaxPoint = GEO_fn_pGetMaxPointOfParallelBox(hParallelBox);

			lCullingResult = GEO_lCullingBox(_p_stVpt, p_stBdvMinPoint, p_stBdvMaxPoint, GEO_C_lCullingOut);
			if ( (lCullingResult != GEO_C_lCullingOut) || HIE_fn_SO_bCheckChildren(_hSprObjSector) )
			{

				PRF_fn_vStartChrono(PRF_C_ulFctStaticWorld, _hSprObjSector);
				HIE_fn_vSendStaticWorldToViewport(_p_stVpt, _hSprObjSector, _lDrawMask, lCullingResult);
				PRF_fn_vStopChrono(PRF_C_ulFctStaticWorld, _hSprObjSector);
			}

			MTH3D_M_vSubVector(&stDeltaMin, p_stBorderMinPoint, p_stBdvMinPoint);
			MTH3D_M_vSubVector(&stDeltaMax, p_stBorderMaxPoint, p_stBdvMaxPoint);

			if (!(MTH_M_bIsNullWithEpsilon(MTH3D_M_xNorm1Vector(&stDeltaMin), SCT_PC_C_xBorderEpsilon) &&
				  MTH_M_bIsNullWithEpsilon(MTH3D_M_xNorm1Vector(&stDeltaMax), SCT_PC_C_xBorderEpsilon)))
			{
				long lMinInOut, lMaxInOut;

				lMinInOut = (MTH_M_bLessZero(stDeltaMin.xX) ? 1 : -1) + (MTH_M_bLessZero(stDeltaMin.xY) ? 1 : -1) + (MTH_M_bLessZero(stDeltaMin.xZ) ? 1 : -1);
				if ( (lMinInOut == -3) || (lMinInOut == 3) )
				{

					lMaxInOut = (MTH_M_bLessZero(stDeltaMax.xX) ? -1 : 1) + (MTH_M_bLessZero(stDeltaMax.xY) ? -1 : 1) + (MTH_M_bLessZero(stDeltaMax.xZ) ? -1 : 1);
				}
				else
				{
					lMaxInOut = 0;
				}

				if ( lMinInOut != lMaxInOut )
				{
					lCullingResult = GEO_lCullingBox(_p_stVpt, p_stBorderMinPoint, p_stBorderMaxPoint, GEO_C_lCullingOut);
				}
				else
				{
					if ( lMinInOut > 0 )
					{
							lCullingResult = GEO_lCullingBox(_p_stVpt, p_stBorderMinPoint, p_stBorderMaxPoint, GEO_C_lCullingOut);
					}
					else
					{
						if (!(lCullingResult != GEO_C_lCullingIn) && (lCullingResult != GEO_C_lCullingOut) )
						{
							lCullingResult = GEO_lCullingBox(_p_stVpt, p_stBorderMinPoint, p_stBorderMaxPoint, GEO_C_lCullingOut);
						}
					}
				}
			}
		}
		else
		{

			lCullingResult = GEO_lCullingBox(_p_stVpt, p_stBorderMinPoint, p_stBorderMaxPoint, GEO_C_lCullingOut);
		}
	}
	return lCullingResult;
}

#include "SHW/ShwFunct.h"

#include "GLI/GLI_Defn.h"

extern ACP_tdxBool g_bInGameMenu;

void __cdecl SCT_fn_vSendSectorToViewportDynamic(MTH3D_tdstVector *_p_stAbsolutePositionOfCamera, struct GLD_tdstViewportAttributes_ *_p_stVpt,
                                                 HIE_tdxHandleToSuperObject _hSprObjSector, long _lDrawMask,
                                                 long _lCullingResult)
{
	ACP_tdxIndex xI, xNbLights;
	SECT_tdxHandleOfSectorObject hSectorObject = (SECT_tdxHandleOfSectorObject) HIE_fn_hGetSuperObjectObject(_hSprObjSector);
	SECT_tdxHandleOfElementLstCharacter		hCharacter;
	HIE_tdstSuperObject *hCharacterSO;
	long lDrawmaskOfCharacter;
	unsigned long ulCustomBits ;

	if (_lCullingResult == GEO_C_lCullingOut && !g_bInGameMenu) {

		LST2_M_DynamicForEachElementOf(&(hSectorObject->stListOfCharacters), hCharacter, xI)
		{
		}
		return;
	}

	GLI_vResetTableOfActiveLightsForChar(1);

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );
	xNbLights = 0;
	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );

	PRF_fn_vStopChrono( PRF_C_ulFctDisplay , PRF_C_pvMisc);
	PRF_fn_vStartChrono( PRF_C_ulFctDisplaySpecific , PRF_C_pvMisc);

	SECT_fn_vSendFogToViewport(_p_stVpt, _hSprObjSector);

	PRF_fn_vStopChrono( PRF_C_ulFctDisplaySpecific , PRF_C_pvMisc);
	PRF_fn_vStartChrono( PRF_C_ulFctDisplay , PRF_C_pvMisc);

	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );

	if ((_lDrawMask & GLI_C_lIsUseStaticLights) && (HIE_fn_lGetSuperObjectDrawMask(_hSprObjSector) & GLI_C_lIsUseStaticLights))
	{
		xNbLights=SECT_fn_xSendStaticLightsToViewportForChar(_p_stVpt, _hSprObjSector, _lCullingResult);
	}

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
	GEO_vSetZFar( fn_xGetSectorZFar( _hSprObjSector ) );
	GEO_vSetZFarTransparencyZone( MTH_C_ZERO );

	LST2_M_DynamicForEachElementOf(&(hSectorObject->stListOfCharacters), hCharacter, xI)
	{
		hCharacterSO = hCharacter->hPointerOfCharacter;
		lDrawmaskOfCharacter = HIE_fn_lGetSuperObjectDrawMask(hCharacterSO);
		ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hCharacterSO) ;

		if ((!g_bInGameMenu) || (ulCustomBits & GAM_C_CustBitUnfreezable))

		if ( lDrawmaskOfCharacter & GLI_C_lDrawNothing )
		{
			PRF_fn_vStartChrono(PRF_C_ulFctCharacters, hCharacterSO);
			HIE_fn_vSendCharacterToViewport(
				_p_stVpt,
				hCharacterSO,
				lDrawmaskOfCharacter & _lDrawMask,
				_lCullingResult
				);
			PRF_fn_vStopChrono(PRF_C_ulFctCharacters, hCharacterSO);

			PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
			PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvShadow );

			if ( ulCustomBits & GAM_C_CustBitActorHasShadow )
			{
				PRF_fn_vStartChrono(PRF_C_ulFctShadow, hCharacterSO);
				SHW_fn_vDrawShadow(_p_stVpt,hCharacterSO,_hSprObjSector,_lDrawMask);
				PRF_fn_vStopChrono(PRF_C_ulFctShadow, hCharacterSO);
			}
			PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvShadow );
			PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
		}
	}

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );

	if(xNbLights)
		GLI_vPopLightsInViewport(_p_stVpt,(unsigned long) xNbLights);

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
}

/* 0x0044B2E0 */
void SCT_fn_vSendSectorWhereIAmToViewport(
	MTH3D_tdstVector *_p_stAbsolutePositionOfCamera,
  struct GLD_tdstViewportAttributes_ *_p_stVpt,
  HIE_tdxHandleToSuperObject _hSprObjSector ,
  long _lDrawMask
)
{
	ACP_tdxIndex									xI;
	SECT_tdxHandleOfSectorObject					hSectorObject;
	SECT_tdxHandleOfElementLstGraphicInteraction	hGraphicInteractionChild;
	long											*a_lCullingResultArray;

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );

	PRF_fn_vStartChrono( PRF_C_ulFctDisplay, PRF_C_pvDisplaySendSector );

	hSectorObject = (SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);

	a_lCullingResultArray = alloca(sizeof(long) * (LST2_M_StaticGetNumberOfElements(&(hSectorObject->stListOfSectorsInGraphicInteraction)) +1 ));

	SECT_fn_vSendDynamicLightsFromWhereIAmToViewport(_p_stVpt, _hSprObjSector);
	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );
	HIE_fn_bInitCameraMatrixStack(_p_stVpt);

	/* FIX(BUGS.md#43): the in-game menu sends no static sector: its results were left to chance */
	for (xI = 0; xI <= LST2_M_StaticGetNumberOfElements(&(hSectorObject->stListOfSectorsInGraphicInteraction)); xI++)
		a_lCullingResultArray[xI] = GEO_C_lCullingIntersect;

	if (!g_bInGameMenu)
	{

		a_lCullingResultArray[0] = SCT_fn_lSendSectorToViewportStatic(_p_stAbsolutePositionOfCamera,_p_stVpt,_hSprObjSector,_lDrawMask);

	}

	if (!g_bInGameMenu)
	{

	LST2_M_StaticForEachElementOf(&(hSectorObject->stListOfSectorsInGraphicInteraction),hGraphicInteractionChild,xI)
	{

		if ( !( (g_stEngineStructure.cCameraMode != C_CamModeLook) && (hGraphicInteractionChild->cDisplayMode == C_SECT_ModeLookOnly) ) )
		{

				a_lCullingResultArray[xI+1] = SCT_fn_lSendSectorToViewportStatic(_p_stAbsolutePositionOfCamera,_p_stVpt,hGraphicInteractionChild->hPointerOfSectorSO,_lDrawMask);
		}
	}
	}

	SCT_fn_vSendSectorToViewportDynamic(_p_stAbsolutePositionOfCamera,_p_stVpt,_hSprObjSector,_lDrawMask,a_lCullingResultArray[0]);

	LST2_M_StaticForEachElementOf(&(hSectorObject->stListOfSectorsInGraphicInteraction),hGraphicInteractionChild,xI)
	{

		if ((g_bInGameMenu) || ( !( (g_stEngineStructure.cCameraMode != C_CamModeLook) && (hGraphicInteractionChild->cDisplayMode == C_SECT_ModeLookOnly) ) ))
		{
				SCT_fn_vSendSectorToViewportDynamic(_p_stAbsolutePositionOfCamera,
													_p_stVpt,
													hGraphicInteractionChild->hPointerOfSectorSO,
													_lDrawMask,
													a_lCullingResultArray[xI+1]);
		}
	}

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );

	GLI_vClearListOfLightInViewport (_p_stVpt);

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvLight );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendToViewPort );

  PRF_fn_vStopChrono( PRF_C_ulFctDisplay, PRF_C_pvDisplaySendSector );
}
