#include "GAM.h"
#include "MMG/Specif/PC_DscFile.h"
#include "SCT/Specif/PC_Sector.h"
#include "SHW/ShwFunct.h"
#include "GLI/Material.h"
#include "GEO/color.h"
#include "GEO/Culling.h"
#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "GEO/GeoObj.h"
#include "GEO/Element.h"

#include "GLI/GLD.h"
#include "SHW/ShwConst.h"

/* 0x005115CC */
GLD_tdstDeviceAttributes    g_stDevAttrib;
ACP_tdxHandleOfMaterial     g_hShadowPolygonVisualMaterial;
GMT_tdxHandleToGameMaterial g_hShadowPolygonGameMaterial;
GMT_tdxHandleToGameMaterial g_hShadowPolygonGameMaterialInit;
short                       g_xIndexOfShadow;

ACP_tdxHandleOfObject       p_hHandleOfGeometricShadowObject[SHW_C_xNbMaxOfShadows];
ACP_tdxHandleOfElement      g_p_hHandleOfElementForShadow[SHW_C_xNbMaxOfShadows];

/* 0x005116A4 */
GLI_tdstTexture             *g_p_stTextureOfTextureShadow;

/* 0x0044C310 */
void SHW_fn_vInitShadow(GLD_tdhDevice _hGLDDevice)
{
	ACP_tdxIndex                 xNbMaxOfPoints=SHW_C_xNbMaxOfPointsPerShadow;
	ACP_tdxIndex                 xNbMaxOfFaces=SHW_C_xNbMaxOfFacesPerShadow;
	ACP_tdxIndex                 i;
	ACP_tdxHandleOfObject		 *p_hHandleGeoShwObj;
	ACP_tdxHandleOfElement		 *p_hHandleOfElementForShadow;
	GEO_tdstColor                stColor;

	if (SNA_fn_ucGetLoadType() != 1)
	{
		GLI_xCreateMaterial(&g_hShadowPolygonVisualMaterial);
		stColor.xR = 0.0f;
		stColor.xG = 0.0f;
		stColor.xB = 0.0f;
		stColor.xA = 0.0f;
		GLI_xSetMaterialAmbientCoef(g_hShadowPolygonVisualMaterial, &stColor);
		GLI_xSetMaterialDiffuseCoef(g_hShadowPolygonVisualMaterial, &stColor);
		GLI_xSetMaterialSpecularCoef(g_hShadowPolygonVisualMaterial, 2, &stColor);
		/* 0x00426F40 */
		GLI_xSetMaterialType(g_hShadowPolygonVisualMaterial, 0xFFFFFFFF);
	}

	GLD_bGetDeviceAttributes(_hGLDDevice,&g_stDevAttrib);

	if (SNA_fn_ucGetLoadType() != 1)
	{
		GLI_xSetMaterialTexture(g_hShadowPolygonVisualMaterial, g_p_stTextureOfTextureShadow);
		g_hShadowPolygonGameMaterial = GMT_fn_hCreateGameMaterial();
		GMT_fn_vSetVisualMaterial(g_hShadowPolygonGameMaterial, g_hShadowPolygonVisualMaterial);

		p_hHandleGeoShwObj = p_hHandleOfGeometricShadowObject;
		p_hHandleOfElementForShadow = g_p_hHandleOfElementForShadow;

		for (i=0;i<SHW_C_xNbMaxOfShadows;i++, p_hHandleGeoShwObj++,	p_hHandleOfElementForShadow++)
		{
			GEO_vCreateGeometricObject(p_hHandleGeoShwObj,xNbMaxOfPoints,1);
			GEO_vCreateElementIndexedTriangles(*p_hHandleGeoShwObj,p_hHandleOfElementForShadow,xNbMaxOfFaces,xNbMaxOfPoints);
			GEO_vSetGameMaterialOfIndexedTriangles(*p_hHandleGeoShwObj,*p_hHandleOfElementForShadow,g_hShadowPolygonGameMaterial);
		}
	}

	g_hShadowPolygonGameMaterialInit = g_hShadowPolygonGameMaterial;
}

#include "SCT/Sector.h"
#include "SCT/SectExt.h"
#include "GLI/watrplan.h"
#include "POS.h"
#include "MTH/MTH3D.h"
#include "HIE/HieSpObj.h"
#include "GAM/Actions/StdGame.h"
#include "GLI/Object.h"
#include "GLI/GLI_Defn.h"
#include "GAM/PlayAnim.h"
#include "SPO/HieExt.h"
#include "COL/Inters.h"

#define SHW_C_xMinZValueForShadowedFace  MTH_M_xConstFloatToReal(0.5f)

#include "AI.h"

/* 0x0044C440 */
void SHW_fn_vInitShadowCounter(void)
{
	g_xIndexOfShadow=0;
}

/* 0x0044C450 */
void __cdecl SHW_fn_vSentToViewPort(struct GLD_tdstViewportAttributes_ *_p_stVpt,
                                                    HIE_tdxHandleToSuperObject _hHandleOfCharacter,
                                                    HIE_tdxHandleToSuperObject _hSprObjSector,
                                                    long _lSectorDrawmask,
                                                    ACP_tdxHandleOfObject _hHandleOfGeometricShadowObject)
{
	register long							lAdditionnalDrawMask = 0;
	register ACP_tdxBool					bTransparenceSetting = FALSE;
	register MTH_tdxReal					fGlobalAlphaTemp = 0.0f;
    MTH_tdxReal xTransparence;

    g_hShadowPolygonGameMaterial = fn_x3dDataGetShadowMaterialFromSO(_hHandleOfCharacter);
    GEO_vSetGameMaterialOfIndexedTriangles(_hHandleOfGeometricShadowObject, g_p_hHandleOfElementForShadow[g_xIndexOfShadow], g_hShadowPolygonGameMaterial);
    HIE_fn_bLoadIdentity();

    if (fn_ulStandardGameGetCustomBitsSO(_hHandleOfCharacter) & GAM_C_CustBitUsesTransparencyZone) {
        fGlobalAlphaTemp = GLI_vGetGlobalAlpha();
        xTransparence = HIE_fn_fGetSuperObjectTransparenceLevel(_hHandleOfCharacter);
        GLI_vSetGlobalAlpha(GEO_xGetZFarTransparencyLevel() * xTransparence);
        _lSectorDrawmask &= ~(GLI_C_lNotForceZSorting | GLI_C_lIsNotGrided);
        bTransparenceSetting = TRUE;
    } else if ((HIE_fn_lGetSuperObjectDrawMask(_hHandleOfCharacter) & GLI_C_lIsNotGrided) == 0) {
        _lSectorDrawmask &= ~(GLI_C_lNotForceZSorting | GLI_C_lIsNotGrided);
        fGlobalAlphaTemp = GLI_vGetGlobalAlpha();
        xTransparence = HIE_fn_fGetSuperObjectTransparenceLevel(_hHandleOfCharacter);
        GLI_vSetGlobalAlpha(xTransparence);
        bTransparenceSetting = TRUE;
    } else {
        lAdditionnalDrawMask = - GLI_C_lNotForceZSorting - GLI_C_lIsWriteZBuffer;
    }

    GLI_xSendObjectToViewportWithLights(_p_stVpt, _hHandleOfGeometricShadowObject, lAdditionnalDrawMask | _lSectorDrawmask);

	if (bTransparenceSetting)
		GLI_vSetGlobalAlpha(fGlobalAlphaTemp);
    HIE_fn_vPopMatrix();
}

/* 0x0044C540 */
MTH_tdxReal SHW_fn_vComputeZofShadowPoint (MTH3D_tdstVector	*_p_stPickedPoint,
										   MTH3D_tdstVector	*_p_stGlobalNormalOfPickedFace,
										   MTH_tdxReal		_xInvGlobalNormalxZ,
										   MTH_tdxReal		_xOffsetX,
										   MTH_tdxReal		_xOffsetY)
{
	return (MTH_M_xSub (_p_stPickedPoint->xZ,
		MTH_M_xMul(_xInvGlobalNormalxZ,
			   MTH_M_xAdd(
				  MTH_M_xMul(_p_stGlobalNormalOfPickedFace->xX, MTH_M_xSub(_xOffsetX, _p_stPickedPoint->xX)),
				  MTH_M_xMul(_p_stGlobalNormalOfPickedFace->xY, MTH_M_xSub(_xOffsetY, _p_stPickedPoint->xY))
											 )
								  )
						)
		   );
}

extern unsigned long g_ulSpoMask;

/* 0x0044C570 */
void SHW_fn_vDrawShadow (	struct GLD_tdstViewportAttributes_ *_p_stVpt,
							HIE_tdxHandleToSuperObject			_hHandleOfCharacter,
							HIE_tdxHandleToSuperObject			_hSprObjSector,
							long								_lSectorDrawmask)
{
	MTH3D_tdstVector                stGlobalNormalOfPickedFace = { 0 },stStartPicking,stVertexAB,stPickedPoint = { 0 };
	GEO_tdxHandleToMatrix           hGlobalMatrixOfCharacter;
	MTH_tdxReal                     xCoefAltitude;
	MTH_tdxReal                     xScaleX;
	MTH_tdxReal                     xScaleY;
	ACP_tdxHandleOfObject			hHandleOfGeometricShadowObject = NULL;
	HIE_tdxHandleToSuperObject		hTest = NULL;

	if (fn_x3dDataGetShadowMaterialFromSO(_hHandleOfCharacter) == 0)
		return;

	if( HIE_fn_SO_bIsSuperimposed(_hHandleOfCharacter) ||
		!fn_bf1StandardGameGetIsActive(M_GetMSHandle(_hHandleOfCharacter,StandardGame)))
		return;

	if( ( fn_ulStandardGameGetCustomBitsSO(_hHandleOfCharacter) & GAM_C_CustBitUsesTransparencyZone )
	    && ( GEO_xGetZFarTransparencyLevel() == MTH_C_ZERO ) )
		return;

	if (fn_x3dDataGetShadowQualityFromSO(_hHandleOfCharacter) == 0)
		return;

	if (g_xIndexOfShadow < SHW_C_xNbMaxOfShadows)
	{
		HIE_tdxHandleToSuperObject						hCurrentPerso,hHandleOfFather;
		SECT_tdxHandleOfElementLstCharacter				hCharacterList;
		SECT_tdxHandleOfElementLstCollisionInteraction	hCollisionElement;
		SECT_tdxHandleOfElementLstActivityInteraction	hInteractionElement;
		long											i,j;
		BOOL											bFound = FALSE;
		POS_tdstCompletePosition						stBlendedMatrix;

		/* under the body drawn, between two steps (HIE/HieBlend.c) */
		hGlobalMatrixOfCharacter=HIE_fn_p_stGetBlendedCharacterMatrix(_hHandleOfCharacter, &stBlendedMatrix);
		if (hGlobalMatrixOfCharacter == NULL)
		hGlobalMatrixOfCharacter=HIE_fn_hGetSuperObjectGlobalMatrix(_hHandleOfCharacter);
		POS_fn_vGetTranslationVector(hGlobalMatrixOfCharacter, &stStartPicking ) ;
		hHandleOfGeometricShadowObject = p_hHandleOfGeometricShadowObject[g_xIndexOfShadow];
		xScaleX = MTH_M_xAbs(fn_x3dDataGetShadowScaleXFromSO(_hHandleOfCharacter));
		xScaleY = MTH_M_xAbs(fn_x3dDataGetShadowScaleYFromSO(_hHandleOfCharacter));

		stStartPicking.xZ = MTH_M_xAdd(stStartPicking.xZ, MTH_M_xConstFloatToReal(1.8f));

		MTH3D_M_vSetVectorElements(&stVertexAB, MTH_C_ZERO, MTH_C_ZERO, MTH_M_xConstFloatToReal(-14.5f));

		g_ulSpoMask = 0;

		hHandleOfFather = HIE_fn_hGetSuperObjectFather(_hHandleOfCharacter);
		if (HIE_fn_ulGetSuperObjectType(hHandleOfFather) & HIE_C_ulActor)
		{

			if ( (fn_ulStandardGameGetCustomBitsSO(hHandleOfFather) & GAM_C_CustBitShadowOnMe) &&
				(fn_bf1StandardGameGetIsActive(M_GetMSHandle(hHandleOfFather,StandardGame))) )
			{
				if (HIE_bIntersectSegmentWithFirstSuperObject(&stStartPicking,&stVertexAB,hHandleOfFather,&stPickedPoint,&stGlobalNormalOfPickedFace,&hTest))
				{

					bFound |= MTH_M_bGreater(stGlobalNormalOfPickedFace.xZ, SHW_C_xMinZValueForShadowedFace);
				}
			}
		}
		else
		{

			SECT_M_ForEachCharListInSector(_hSprObjSector,hCharacterList,i)
			{
				hCurrentPerso = SECT_GetCharacterInList(hCharacterList);
				if (hCurrentPerso != _hHandleOfCharacter)
				{
					if ( (fn_ulStandardGameGetCustomBitsSO(hCurrentPerso) & GAM_C_CustBitShadowOnMe) &&
						(fn_bf1StandardGameGetIsActive(M_GetMSHandle(hCurrentPerso,StandardGame))) )
					{
						if (HIE_bIntersectSegmentWithFirstSuperObject(&stStartPicking,&stVertexAB,hCurrentPerso,&stPickedPoint,&stGlobalNormalOfPickedFace,&hTest))
						{

							bFound |= MTH_M_bGreater(stGlobalNormalOfPickedFace.xZ, SHW_C_xMinZValueForShadowedFace);
						}
					}
				}
			}

			g_ulSpoMask = HIE_C_Flag_ulNoShadowOnMe;

			if (HIE_bIntersectSegmentWithFirstSuperObject(&stStartPicking,&stVertexAB,_hSprObjSector,&stPickedPoint,&stGlobalNormalOfPickedFace,&hTest))
			{
				bFound |= (MTH_M_bGreater(stGlobalNormalOfPickedFace.xZ, SHW_C_xMinZValueForShadowedFace));
			}

			g_ulSpoMask = 0;

			SECT_M_ForEachActivityNodeInActivityInteractionList(_hSprObjSector,hInteractionElement,i)
			{
				MTH3D_tdstVector				stMin, stMax;
				HIE_tdxHandleToSuperObject		hSector;
				SECT_tdxHandleOfSectorObject	hSectorObject;

				hSector = SECT_GetSectorInActivityList(hInteractionElement);
				hSectorObject = (SECT_tdxHandleOfSectorObject) HIE_fn_hGetSuperObjectObject(hSector);

				SECT_fn_vGetMinPointInBorder(hSectorObject, &stMin);
				SECT_fn_vGetMaxPointInBorder(hSectorObject, &stMax);
				if (INT_fn_bDetectIntersectSegmentWithBox (&stStartPicking, &stVertexAB, &stMin, &stMax, NULL))
				{

					SECT_M_ForEachCharListInSector(hSector,hCharacterList,j)
					{

						hCurrentPerso = SECT_GetCharacterInList(hCharacterList);
						if ((fn_ulStandardGameGetCustomBitsSO(hCurrentPerso) & GAM_C_CustBitShadowOnMe) &&
							(fn_bf1StandardGameGetIsActive(M_GetMSHandle(hCurrentPerso,StandardGame))))
						{
							if( HIE_bIntersectSegmentWithFirstSuperObject(&stStartPicking,&stVertexAB,hCurrentPerso,&stPickedPoint,&stGlobalNormalOfPickedFace,&hTest) )
							{

								bFound |= MTH_M_bGreater(stGlobalNormalOfPickedFace.xZ, SHW_C_xMinZValueForShadowedFace);
							}
						}
					}
				}
			}

			g_ulSpoMask = HIE_C_Flag_ulNoShadowOnMe;
			SECT_M_ForEachCollisionNodeInCollisionInteractionList(_hSprObjSector,hCollisionElement,i)
			{
				HIE_tdxHandleToSuperObject hSector;
				hSector = SECT_GetSectorInCollisionList(hCollisionElement);
				if (HIE_bIntersectSegmentWithFirstSuperObject(&stStartPicking, &stVertexAB, hSector, &stPickedPoint, &stGlobalNormalOfPickedFace, &hTest))
				{

					bFound |= MTH_M_bGreater(stGlobalNormalOfPickedFace.xZ, SHW_C_xMinZValueForShadowedFace);
				}
			}
		}

		if (bFound && MTH_M_bGreater(stGlobalNormalOfPickedFace.xZ, SHW_C_xMinZValueForShadowedFace) )
		{

			MTH3D_tdstVector		stPointOfShadowRectangle;

			MTH3D_tdstVector		stCharacterRotation;

			MTH3D_tdstVector		stDblPicked;
			ACP_tdst2DUVValues		stUV;
			GEO_tdstElementIndexedTriangles	*p_stElement;
			MTH_tdxReal				xAX, xBX, xAY, xBY;

			MTH_tdxReal xInvGlobalNormalxZ = MTH_M_xInv(stGlobalNormalOfPickedFace.xZ);

			POS_fn_vGetRotationMatrix(hGlobalMatrixOfCharacter ,&stCharacterRotation, &stPointOfShadowRectangle,&stPointOfShadowRectangle) ;

			stCharacterRotation.xZ = MTH_C_ZERO;
			if (MTH_M_bLess(MTH_M_xAbs(stCharacterRotation.xX), MTH_M_xConstFloatToReal(0.1f)) &&
				MTH_M_bLess(MTH_M_xAbs(stCharacterRotation.xY), MTH_M_xConstFloatToReal(0.1f)))
			{
				stCharacterRotation.xX = MTH_M_xConstFloatToReal(0.70710677f);
				stCharacterRotation.xY = MTH_M_xConstFloatToReal(0.70710677f);
			}
			MTH3D_M_vNormalizeVector(&stCharacterRotation, &stCharacterRotation);

			xCoefAltitude = MTH_M_xInv(MTH_M_xAdd(MTH_C_ONE, MTH_M_xMul(MTH_M_xConstFloatToReal(0.3f), MTH_M_xSub(stStartPicking.xZ, stPickedPoint.xZ))));
			xScaleX = MTH_M_xMul(xScaleX, xCoefAltitude);
			xScaleY = MTH_M_xMul(xScaleY, xCoefAltitude);

			xAX = MTH_M_xMul(stCharacterRotation.xX, xScaleX);
			xBX = MTH_M_xMul(stCharacterRotation.xX, xScaleY);
			xAY = MTH_M_xMul(stCharacterRotation.xY, xScaleX);
			xBY = MTH_M_xMul(stCharacterRotation.xY, xScaleY);

			if (((g_cSinusEffectState == 1) && ((HIE_fn_lGetSuperObjectDrawMask(hTest) & GLI_C_lHasNotSinusEffect) == 0)) ||
				((g_cSinusEffectState == 2) && ((HIE_fn_lGetSuperObjectDrawMask(hTest) & GLI_C_lHasNotSinusEffect) != 0)) ||
				(g_cSinusEffectState == 3))
			{
				stPickedPoint.xZ = MTH_M_xAdd(stPickedPoint.xZ, SCT_PC_g_xMirrorHeightOffset);
				if ((stStartPicking.xZ - stPickedPoint.xZ) < 0.3)
					stPickedPoint.xZ = MTH_M_xSub(stStartPicking.xZ, MTH_M_xConstFloatToReal(0.3f));
			}
			stPickedPoint.xZ = MTH_M_xAdd(stPickedPoint.xZ, MTH_M_xConstFloatToReal(0.03f));

			stPointOfShadowRectangle.xX = MTH_M_xAdd(stPickedPoint.xX, MTH_M_xSub(xAX, xBY));
			stPointOfShadowRectangle.xY = MTH_M_xAdd(stPickedPoint.xY, MTH_M_xAdd(xAY, xBX));
			stPointOfShadowRectangle.xZ = SHW_fn_vComputeZofShadowPoint(&stPickedPoint, &stGlobalNormalOfPickedFace, xInvGlobalNormalxZ, stPointOfShadowRectangle.xX, stPointOfShadowRectangle.xY);
			GEO_vSetPointOfObject(hHandleOfGeometricShadowObject, &stPointOfShadowRectangle, 0);
			stUV.xU = MTH_C_ZERO;
			stUV.xV = MTH_C_ZERO;
			GEO_vSetUVOfIndexedTriangles(hHandleOfGeometricShadowObject, 0, 0, &stUV);

			MTH3D_M_vMulScalarVector(&stDblPicked,MTH_M_xConstFloatToReal(2.0f),&stPickedPoint);
			stPointOfShadowRectangle.xX = MTH_M_xSub(stDblPicked.xX,stPointOfShadowRectangle.xX);
			stPointOfShadowRectangle.xY = MTH_M_xSub(stDblPicked.xY,stPointOfShadowRectangle.xY);
			stPointOfShadowRectangle.xZ = MTH_M_xSub(stDblPicked.xZ,stPointOfShadowRectangle.xZ);
			GEO_vSetPointOfObject(hHandleOfGeometricShadowObject, &stPointOfShadowRectangle, 2);
			stUV.xU = MTH_C_ONE;
			stUV.xV = MTH_C_ONE;
			GEO_vSetUVOfIndexedTriangles(hHandleOfGeometricShadowObject, 0, 2, &stUV);

			stPointOfShadowRectangle.xX = MTH_M_xAdd(stPickedPoint.xX, MTH_M_xAdd(xAX, xBY));
			stPointOfShadowRectangle.xY = MTH_M_xAdd(stPickedPoint.xY, MTH_M_xSub(xAY, xBX));
			stPointOfShadowRectangle.xZ = SHW_fn_vComputeZofShadowPoint(&stPickedPoint, &stGlobalNormalOfPickedFace, xInvGlobalNormalxZ, stPointOfShadowRectangle.xX, stPointOfShadowRectangle.xY);
			GEO_vSetPointOfObject(hHandleOfGeometricShadowObject, &stPointOfShadowRectangle, 1);
			stUV.xU = MTH_C_ONE;
			stUV.xV = MTH_C_ZERO;
			GEO_vSetUVOfIndexedTriangles(hHandleOfGeometricShadowObject, 0, 1, &stUV);

			stPointOfShadowRectangle.xX = MTH_M_xSub(stDblPicked.xX, stPointOfShadowRectangle.xX);
			stPointOfShadowRectangle.xY = MTH_M_xSub(stDblPicked.xY, stPointOfShadowRectangle.xY);
			stPointOfShadowRectangle.xZ = MTH_M_xSub(stDblPicked.xZ, stPointOfShadowRectangle.xZ);
			GEO_vSetPointOfObject(hHandleOfGeometricShadowObject, &stPointOfShadowRectangle, 3);
			stUV.xU = MTH_C_ZERO;
			stUV.xV = MTH_C_ONE;
			GEO_vSetUVOfIndexedTriangles(hHandleOfGeometricShadowObject, 0, 3, &stUV);

			GEO_vSetFaceOfIndexedTriangles(hHandleOfGeometricShadowObject, 0, 0, 0, 3, 1);
			GEO_vSetIndexedUVOfFaceOfIndexedTriangles(hHandleOfGeometricShadowObject, 0, 0, 0, 3, 1);
			GEO_vSetFaceOfIndexedTriangles(hHandleOfGeometricShadowObject, 0, 1, 1, 3, 2);
			GEO_vSetIndexedUVOfFaceOfIndexedTriangles(hHandleOfGeometricShadowObject, 0, 1, 1, 3, 2);

			hHandleOfGeometricShadowObject->xNbPoints = 4;
			p_stElement = (GEO_tdstElementIndexedTriangles *)(hHandleOfGeometricShadowObject->d_stListOfElements[0]);
			p_stElement->xNbFaces = 2;

			SHW_fn_vSentToViewPort(_p_stVpt, _hHandleOfCharacter, _hSprObjSector, _lSectorDrawmask, hHandleOfGeometricShadowObject);
			g_xIndexOfShadow++;
		}
	}
}
